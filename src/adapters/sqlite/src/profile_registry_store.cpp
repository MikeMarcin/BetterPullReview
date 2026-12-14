#include "bpr/adapters/sqlite/profile_registry_store.hpp"

#include "bpr/adapters/sqlite/prompt_check.hpp"
#include "bpr/application/profile_storage_authority.hpp"
#include "prompt_check_snapshot.hpp"
#include "sqlite_connection.hpp"
#include "state_directory.hpp"
#include "storage_internal.hpp"

#include <sqlite3.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <limits>
#include <optional>
#include <string_view>
#include <utility>

namespace bpr::adapters::sqlite {
	namespace {
		using application::profile_registry_failure;
		using application::profile_registry_result;
		using application::profile_registry_snapshot;
		constexpr std::int64_t     ApplicationId          = 0x42505250;
		constexpr std::string_view LegacyMetaSchema       = "CREATE TABLE profile_registry_meta(singleton INTEGER PRIMARY KEY CHECK(singleton=1),schema_format INTEGER NOT NULL CHECK(schema_format=1),revision TEXT NOT NULL,last_profile_id TEXT NOT NULL,default_adopted INTEGER NOT NULL CHECK(default_adopted=1)) STRICT";
		constexpr std::string_view MetaSchema             = "CREATE TABLE profile_registry_meta(singleton INTEGER PRIMARY KEY CHECK(singleton=1),schema_format INTEGER NOT NULL CHECK(schema_format=2),revision TEXT NOT NULL,last_profile_id TEXT NOT NULL,default_adopted INTEGER NOT NULL CHECK(default_adopted=1),last_window_id TEXT NOT NULL) STRICT";
		constexpr std::string_view WindowsSchema          = "CREATE TABLE profile_registry_windows(window_id TEXT PRIMARY KEY,profile_id TEXT NOT NULL REFERENCES profile_registry_profiles(profile_id),generation TEXT NOT NULL,ordinal INTEGER NOT NULL CHECK(ordinal>=0 AND ordinal<32),UNIQUE(profile_id,ordinal)) STRICT";
		constexpr auto             MaximumRetainedWindows = core::maximum_bpr_profiles * core::maximum_bpr_windows_per_profile;
		/// [[BPR-2318]]. Version 3 is version 2 with the list order: written
		/// only when profiles are first reordered, so a registry that never
		/// was stays readable by a build that predates the order. Its meta
		/// table keeps format 2.
		constexpr std::string_view OrderSchema = "CREATE TABLE profile_registry_order(position INTEGER PRIMARY KEY CHECK(position>=0 AND position<64),profile_id TEXT NOT NULL UNIQUE REFERENCES profile_registry_profiles(profile_id)) STRICT";

		constexpr std::string_view ProfilesSchema = "CREATE TABLE profile_registry_profiles(profile_id TEXT PRIMARY KEY,label TEXT NOT NULL,root_mode INTEGER NOT NULL CHECK(root_mode IN(0,1)),root_identity TEXT NOT NULL UNIQUE) STRICT";

		// These connection-local limits perform no SQL and cannot change a refused file.
		void restrict_registry_reads(sqlite3* aDatabase)
		{
			static_cast<void>(sqlite3_limit(aDatabase, SQLITE_LIMIT_LENGTH, 4'096));
			static_cast<void>(sqlite3_limit(aDatabase, SQLITE_LIMIT_SQL_LENGTH, 8'192));
			static_cast<void>(sqlite3_limit(aDatabase, SQLITE_LIMIT_COLUMN, 16));
			static_cast<void>(sqlite3_limit(aDatabase, SQLITE_LIMIT_VDBE_OP, 10'000));
		}

		class registry_read_scope final
		{
		public:
			registry_read_scope(sqlite3* aDatabase, std::stop_token aStop)
				: Stop{ aStop }
				, Handler{ aDatabase, 100, progress, this }
			{
			}
			registry_read_scope(const registry_read_scope&)                    = delete;
			auto operator=(const registry_read_scope&) -> registry_read_scope& = delete;

		private:
			static auto progress(void* aContext) -> int
			{
				auto& scope = *static_cast<registry_read_scope*>(aContext);
				return scope.Stop.stop_requested() || ++scope.Steps >= MaximumRetainedWindows ? 1 : 0;
			}
			std::stop_token                Stop;
			std::size_t                    Steps = 0U;
			detail::progress_handler_scope Handler;
		};

		[[nodiscard]] auto translate(const detail::failure aFailure) -> profile_registry_failure
		{
			return aFailure == detail::failure::cancelled ? profile_registry_failure::cancelled : profile_registry_failure::unavailable;
		}
		[[nodiscard]] auto text_of(sqlite3_stmt* aStatement, const int aColumn) -> std::string_view
		{
			if (sqlite3_column_type(aStatement, aColumn) != SQLITE_TEXT) {
				return { };
			}
			const auto* text = reinterpret_cast<const char*>(sqlite3_column_text(aStatement, aColumn));
			return text == nullptr ? std::string_view{ } : std::string_view{ text, static_cast<std::size_t>(sqlite3_column_bytes(aStatement, aColumn)) };
		}
		[[nodiscard]] auto id_of(sqlite3_stmt* aStatement, const int aColumn) -> std::uint64_t
		{
			const auto text = text_of(aStatement, aColumn);
			if (text.empty() || text.size() > 20U || text.front() == '0') {
				return 0U;
			}
			std::uint64_t result = 0U;
			const auto    parsed = std::from_chars(text.data(), text.data() + text.size(), result);
			return parsed.ec == std::errc{ } && parsed.ptr == text.data() + text.size() ? result : 0U;
		}
		[[nodiscard]] auto bind_text(sqlite3_stmt* aStatement, const int aColumn, const std::string_view aText) -> bool
		{
			return sqlite3_bind_text(aStatement, aColumn, aText.data(), static_cast<int>(aText.size()), SQLITE_TRANSIENT) == SQLITE_OK;
		}
		[[nodiscard]] auto run(sqlite3* aDatabase, const std::string_view aSql, const std::stop_token aStop = { }) -> profile_registry_result<void>
		{
			const auto result = detail::execute(aDatabase, aSql, aStop);
			return result ? profile_registry_result<void>{ } : std::unexpected(translate(result.error()));
		}

		class registry_transaction final
		{
		public:
			explicit registry_transaction(sqlite3* aDatabase)
				: Database{ aDatabase }
			{ }
			~registry_transaction() { detail::rollback_open_transaction(Database); }
			registry_transaction(const registry_transaction&)                    = delete;
			auto operator=(const registry_transaction&) -> registry_transaction& = delete;

		private:
			sqlite3* Database;
		};

		[[nodiscard]] auto validate_schema(sqlite3* aDatabase) -> profile_registry_result<std::int64_t>
		{
			const auto version  = detail::scalar_integer(aDatabase, "PRAGMA user_version");
			const auto identity = detail::scalar_integer(aDatabase, "PRAGMA application_id");
			const auto count    = detail::scalar_integer(aDatabase, "SELECT count(*) FROM (SELECT 1 FROM sqlite_schema WHERE name NOT LIKE 'sqlite_%' LIMIT 5)");
			const auto meta     = detail::scalar_text(aDatabase, "SELECT sql FROM sqlite_schema WHERE type='table' AND name='profile_registry_meta'");
			const auto profiles = detail::scalar_text(aDatabase, "SELECT sql FROM sqlite_schema WHERE type='table' AND name='profile_registry_profiles'");
			if (!version || *version < 1 || *version > 3 || !identity || *identity != ApplicationId || !count || *count != *version + 1
				|| !meta || detail::canonical_sql(*meta) != detail::canonical_sql(*version == 1 ? LegacyMetaSchema : MetaSchema)
				|| !profiles || detail::canonical_sql(*profiles) != detail::canonical_sql(ProfilesSchema)) {
				return std::unexpected(profile_registry_failure::schema_mismatch);
			}
			if (*version >= 2) {
				const auto windows = detail::scalar_text(aDatabase, "SELECT sql FROM sqlite_schema WHERE type='table' AND name='profile_registry_windows'");
				if (!windows || detail::canonical_sql(*windows) != detail::canonical_sql(WindowsSchema)) {
					return std::unexpected(profile_registry_failure::schema_mismatch);
				}
			}
			if (*version == 3) {
				const auto order = detail::scalar_text(aDatabase, "SELECT sql FROM sqlite_schema WHERE type='table' AND name='profile_registry_order'");
				if (!order || detail::canonical_sql(*order) != detail::canonical_sql(OrderSchema)) {
					return std::unexpected(profile_registry_failure::schema_mismatch);
				}
			}
			return *version;
		}

		[[nodiscard]] auto read_profiles(sqlite3* aDatabase, const std::stop_token aStop,
										 profile_registry_snapshot& aSnapshot) -> profile_registry_result<void>
		{
			auto rows = detail::prepare(aDatabase, "SELECT profile_id,label,root_mode,root_identity FROM profile_registry_profiles LIMIT 65");
			if (!rows) {
				return std::unexpected(aStop.stop_requested() ? profile_registry_failure::cancelled : profile_registry_failure::corrupt);
			}
			aSnapshot.Profiles.clear();
			for (;;) {
				if (aStop.stop_requested()) {
					return std::unexpected(profile_registry_failure::cancelled);
				}
				const auto step = sqlite3_step(rows->Value);
				if (step == SQLITE_DONE) {
					std::ranges::sort(aSnapshot.Profiles, { }, [](const auto& aEntry) { return aEntry.Profile.Id; });
					return { };
				}
				if (step != SQLITE_ROW || aSnapshot.Profiles.size() >= core::maximum_bpr_profiles) {
					return std::unexpected(aStop.stop_requested() ? profile_registry_failure::cancelled : profile_registry_failure::corrupt);
				}
				const auto label = text_of(rows->Value, 1);
				const auto root  = text_of(rows->Value, 3);
				const auto mode  = sqlite3_column_int64(rows->Value, 2);
				if (label.size() > core::maximum_bpr_profile_label_bytes || root.size() > 28U
					|| sqlite3_column_type(rows->Value, 2) != SQLITE_INTEGER || mode < 0 || mode > 1) {
					return std::unexpected(aStop.stop_requested() ? profile_registry_failure::cancelled : profile_registry_failure::corrupt);
				}
				aSnapshot.Profiles.push_back({ { core::bpr_profile_id{ id_of(rows->Value, 0) }, std::string{ label } },
											   static_cast<application::profile_root_mode>(mode),
											   std::string{ root } });
			}
		}

		[[nodiscard]] auto read_windows(sqlite3* aDatabase, const std::stop_token aStop,
										profile_registry_snapshot& aSnapshot) -> profile_registry_result<void>
		{
			struct retained_row
			{
				core::bpr_window_record Window;
				core::bpr_profile_id    Profile;
				std::int64_t            Ordinal;
			};
			std::vector<retained_row> retained;
			auto                      rows = detail::prepare(aDatabase, "SELECT window_id,profile_id,generation,ordinal FROM profile_registry_windows LIMIT 2049");
			if (!rows) {
				return std::unexpected(profile_registry_failure::corrupt);
			}
			for (;;) {
				if (aStop.stop_requested()) {
					return std::unexpected(profile_registry_failure::cancelled);
				}
				const auto step = sqlite3_step(rows->Value);
				if (step == SQLITE_DONE) {
					break;
				}
				if (step != SQLITE_ROW || retained.size() >= MaximumRetainedWindows
					|| sqlite3_column_type(rows->Value, 3) != SQLITE_INTEGER) {
					return std::unexpected(profile_registry_failure::corrupt);
				}
				retained.push_back({ { core::bpr_window_id{ id_of(rows->Value, 0) }, core::bpr_window_generation{ id_of(rows->Value, 2) } },
									 core::bpr_profile_id{ id_of(rows->Value, 1) },
									 sqlite3_column_int64(rows->Value, 3) });
			}
			std::ranges::sort(retained, [](const auto& aLeft, const auto& aRight) {
				return std::pair{ aLeft.Profile, aLeft.Ordinal } < std::pair{ aRight.Profile, aRight.Ordinal };
			});
			for (const auto& row : retained) {
				auto profile = std::ranges::find(aSnapshot.Profiles, row.Profile, [](const auto& aEntry) { return aEntry.Profile.Id; });
				if (profile == aSnapshot.Profiles.end() || row.Ordinal < 0
					|| static_cast<std::uint64_t>(row.Ordinal) != profile->RetainedWindows.size()
					|| profile->RetainedWindows.size() >= core::maximum_bpr_windows_per_profile) {
					return std::unexpected(profile_registry_failure::corrupt);
				}
				profile->RetainedWindows.push_back(row.Window);
			}
			return { };
		}

		/// [[BPR-2318]]. The list order: positions from 0 with no gap.
		[[nodiscard]] auto read_order(sqlite3* aDatabase, const std::stop_token aStop,
									  profile_registry_snapshot& aSnapshot) -> profile_registry_result<void>
		{
			auto rows = detail::prepare(aDatabase, "SELECT position,profile_id FROM profile_registry_order ORDER BY position LIMIT 65");
			if (!rows) {
				return std::unexpected(profile_registry_failure::corrupt);
			}
			aSnapshot.Order.clear();
			for (;;) {
				if (aStop.stop_requested()) {
					return std::unexpected(profile_registry_failure::cancelled);
				}
				const auto step = sqlite3_step(rows->Value);
				if (step == SQLITE_DONE) {
					return { };
				}
				if (step != SQLITE_ROW || aSnapshot.Order.size() >= core::maximum_bpr_profiles || sqlite3_column_type(rows->Value, 0) != SQLITE_INTEGER
					|| sqlite3_column_int64(rows->Value, 0) != static_cast<std::int64_t>(aSnapshot.Order.size())) {
					return std::unexpected(profile_registry_failure::corrupt);
				}
				aSnapshot.Order.emplace_back(id_of(rows->Value, 1));
			}
		}

		[[nodiscard]] auto read_snapshot(sqlite3* aDatabase, const std::stop_token aStop) -> profile_registry_result<profile_registry_snapshot>
		{
			if (aStop.stop_requested()) {
				return std::unexpected(profile_registry_failure::cancelled);
			}
			const auto readScope = registry_read_scope{ aDatabase, aStop };
			const auto schema    = validate_schema(aDatabase);
			if (!schema) {
				return std::unexpected(aStop.stop_requested() ? profile_registry_failure::cancelled : schema.error());
			}
			auto meta = detail::prepare(aDatabase, *schema == 1 ? "SELECT singleton,schema_format,revision,last_profile_id,default_adopted FROM profile_registry_meta LIMIT 2" : "SELECT singleton,schema_format,revision,last_profile_id,default_adopted,last_window_id FROM profile_registry_meta LIMIT 2");
			if (!meta || sqlite3_step(meta->Value) != SQLITE_ROW || sqlite3_column_int64(meta->Value, 0) != 1
				|| sqlite3_column_int64(meta->Value, 1) != std::min<std::int64_t>(*schema, 2) || sqlite3_column_int64(meta->Value, 4) != 1) {
				return std::unexpected(aStop.stop_requested() ? profile_registry_failure::cancelled : profile_registry_failure::corrupt);
			}
			auto result          = profile_registry_snapshot{ };
			result.Revision      = id_of(meta->Value, 2);
			result.LastProfileId = id_of(meta->Value, 3);
			if (*schema >= 2) {
				result.LastWindowId = id_of(meta->Value, 5);
				if (result.LastWindowId == 0U && text_of(meta->Value, 5) != "0") {
					return std::unexpected(profile_registry_failure::corrupt);
				}
			}
			if (sqlite3_step(meta->Value) != SQLITE_DONE) {
				return std::unexpected(aStop.stop_requested() ? profile_registry_failure::cancelled : profile_registry_failure::corrupt);
			}
			if (auto rows = read_profiles(aDatabase, aStop, result); !rows) {
				return std::unexpected(rows.error());
			}
			if (*schema >= 2) {
				if (auto windows = read_windows(aDatabase, aStop, result); !windows) {
					return std::unexpected(aStop.stop_requested() ? profile_registry_failure::cancelled : windows.error());
				}
			}
			if (*schema == 3) {
				if (auto order = read_order(aDatabase, aStop, result); !order) {
					return std::unexpected(aStop.stop_requested() ? profile_registry_failure::cancelled : order.error());
				}
			}
			if (!application::valid(result)) {
				return std::unexpected(aStop.stop_requested() ? profile_registry_failure::cancelled : profile_registry_failure::corrupt);
			}
			if (aStop.stop_requested()) {
				return std::unexpected(profile_registry_failure::cancelled);
			}
			return result;
		}

		[[nodiscard]] auto insert_profiles(sqlite3* aDatabase, const profile_registry_snapshot& aSnapshot,
										   const std::stop_token aStop) -> profile_registry_result<void>
		{
			for (const auto& entry : aSnapshot.Profiles) {
				if (aStop.stop_requested()) {
					return std::unexpected(profile_registry_failure::cancelled);
				}
				auto row = detail::prepare(aDatabase, "INSERT INTO profile_registry_profiles(profile_id,label,root_mode,root_identity) VALUES(?1,?2,?3,?4)");
				if (!row || !bind_text(row->Value, 1, std::to_string(entry.Profile.Id.value()))
					|| !bind_text(row->Value, 2, entry.Profile.Label)
					|| sqlite3_bind_int(row->Value, 3, static_cast<int>(entry.RootMode)) != SQLITE_OK
					|| !bind_text(row->Value, 4, entry.RootIdentity) || sqlite3_step(row->Value) != SQLITE_DONE) {
					return std::unexpected(aStop.stop_requested() ? profile_registry_failure::cancelled : profile_registry_failure::unavailable);
				}
			}
			for (const auto& entry : aSnapshot.Profiles) {
				for (std::size_t index = 0; index < entry.RetainedWindows.size(); ++index) {
					if (aStop.stop_requested()) {
						return std::unexpected(profile_registry_failure::cancelled);
					}
					const auto& window = entry.RetainedWindows[index];
					auto        row    = detail::prepare(aDatabase, "INSERT INTO profile_registry_windows(window_id,profile_id,generation,ordinal) VALUES(?1,?2,?3,?4)");
					if (!row || !bind_text(row->Value, 1, std::to_string(window.Id.value()))
						|| !bind_text(row->Value, 2, std::to_string(entry.Profile.Id.value()))
						|| !bind_text(row->Value, 3, std::to_string(window.Generation.value()))
						|| sqlite3_bind_int64(row->Value, 4, static_cast<sqlite3_int64>(index)) != SQLITE_OK
						|| sqlite3_step(row->Value) != SQLITE_DONE) {
						return std::unexpected(aStop.stop_requested() ? profile_registry_failure::cancelled : profile_registry_failure::unavailable);
					}
				}
			}
			return { };
		}

		[[nodiscard]] auto insert_order(sqlite3* aDatabase, const profile_registry_snapshot& aSnapshot,
										const std::stop_token aStop) -> profile_registry_result<void>
		{
			for (std::size_t position = 0; position < aSnapshot.Order.size(); ++position) {
				auto row = detail::prepare(aDatabase, "INSERT INTO profile_registry_order(position,profile_id) VALUES(?1,?2)");
				if (aStop.stop_requested() || !row || sqlite3_bind_int64(row->Value, 1, static_cast<sqlite3_int64>(position)) != SQLITE_OK
					|| !bind_text(row->Value, 2, std::to_string(aSnapshot.Order[position].value())) || sqlite3_step(row->Value) != SQLITE_DONE) {
					return std::unexpected(aStop.stop_requested() ? profile_registry_failure::cancelled : profile_registry_failure::unavailable);
				}
			}
			return { };
		}

		[[nodiscard]] auto pristine(sqlite3* aDatabase, const std::stop_token aStop) -> bool
		{
			const auto readScope = registry_read_scope{ aDatabase, aStop };
			const auto version   = detail::scalar_integer(aDatabase, "PRAGMA user_version");
			const auto identity  = detail::scalar_integer(aDatabase, "PRAGMA application_id");
			const auto count     = detail::scalar_integer(aDatabase, "SELECT count(*) FROM (SELECT 1 FROM sqlite_schema LIMIT 1)");
			return version && *version == 0 && identity && *identity == 0 && count && *count == 0;
		}

		class sqlite_profile_registry_store final : public application::profile_registry_port
		{
		public:
			explicit sqlite_profile_registry_store(std::filesystem::path aRoot)
				: Root{ std::move(aRoot) }
			{ }
			~sqlite_profile_registry_store() override
			{
				if (Database != nullptr) {
					sqlite3_close_v2(Database);
				}
			}

			auto load(const std::stop_token aStop) -> profile_registry_result<profile_registry_snapshot> override
			{
				if (auto opened = ensure_open(aStop); !opened) {
					return std::unexpected(opened.error());
				}
				if (auto begin = run(Database, "BEGIN", aStop); !begin) {
					return std::unexpected(begin.error());
				}
				const auto transaction = registry_transaction{ Database };
				const auto progress    = detail::progress_scope{ Database, aStop };
				return read_snapshot(Database, aStop);
			}

			auto save(const profile_registry_snapshot& aCandidate, const std::uint64_t aExpectedRevision,
					  const std::stop_token aStop) -> profile_registry_result<profile_registry_snapshot> override
			{
				if (!application::valid(aCandidate)) {
					return std::unexpected(profile_registry_failure::corrupt);
				}
				if (auto opened = ensure_open(aStop); !opened) {
					return std::unexpected(opened.error());
				}
				restrict_registry_reads(Database);
				if (auto begin = run(Database, "BEGIN IMMEDIATE", aStop); !begin) {
					return std::unexpected(begin.error());
				}
				const auto transaction = registry_transaction{ Database };
				const auto progress    = detail::progress_scope{ Database, aStop };
				const auto current     = read_snapshot(Database, aStop);
				if (!current) {
					return std::unexpected(current.error());
				}
				if (current->Revision != aExpectedRevision) {
					return std::unexpected(profile_registry_failure::conflict);
				}
				if (!application::valid_profile_registry_update(*current, aCandidate)) {
					return std::unexpected(profile_registry_failure::corrupt);
				}
				// [[BPR-2318]]. The first order saved adds its table.
				const auto version = detail::scalar_integer(Database, "PRAGMA user_version");
				if (!version) {
					return std::unexpected(aStop.stop_requested() ? profile_registry_failure::cancelled : profile_registry_failure::unavailable);
				}
				if (*version == 3) {
					if (auto erased = run(Database, "DELETE FROM profile_registry_order", aStop); !erased) {
						return std::unexpected(erased.error());
					}
				} else if (!aCandidate.Order.empty()) {
					for (const auto sql : { OrderSchema, std::string_view{ "PRAGMA user_version=3" } }) {
						if (auto added = run(Database, sql, aStop); !added) {
							return std::unexpected(added.error());
						}
					}
				}
				if (auto erased = run(Database, "DELETE FROM profile_registry_windows", aStop); !erased) {
					return std::unexpected(erased.error());
				}
				if (auto erased = run(Database, "DELETE FROM profile_registry_profiles", aStop); !erased) {
					return std::unexpected(erased.error());
				}
				if (auto rows = insert_profiles(Database, aCandidate, aStop); !rows) {
					return std::unexpected(rows.error());
				}
				if (auto rows = insert_order(Database, aCandidate, aStop); !rows) {
					return std::unexpected(rows.error());
				}
				auto meta = detail::prepare(Database, "UPDATE profile_registry_meta SET revision=?1,last_profile_id=?2,last_window_id=?3 WHERE singleton=1");
				if (!meta || !bind_text(meta->Value, 1, std::to_string(aCandidate.Revision))
					|| !bind_text(meta->Value, 2, std::to_string(aCandidate.LastProfileId))
					|| !bind_text(meta->Value, 3, std::to_string(aCandidate.LastWindowId)) || sqlite3_step(meta->Value) != SQLITE_DONE) {
					return std::unexpected(aStop.stop_requested() ? profile_registry_failure::cancelled : profile_registry_failure::unavailable);
				}
				if (auto commit = run(Database, "COMMIT", aStop); !commit) {
					return std::unexpected(commit.error());
				}
				return aCandidate;
			}

		private:
			[[nodiscard]] auto establish(const std::stop_token aStop) -> profile_registry_result<void>
			{
				// Refuse stamped or populated incompatible files before connection setup can write.
				if (!pristine(Database, aStop)) {
					const auto existing = read_snapshot(Database, aStop);
					if (!existing) {
						return std::unexpected(existing.error());
					}
				}
				if (auto configured = detail::configure_connection(Database); !configured) {
					return std::unexpected(translate(configured.error()));
				}
				restrict_registry_reads(Database);
				if (auto begin = run(Database, "BEGIN IMMEDIATE", aStop); !begin) {
					return begin;
				}
				const auto transaction = registry_transaction{ Database };
				// Recheck under the write transaction: another opener may have adopted Default.
				if (!pristine(Database, aStop)) {
					const auto existing = read_snapshot(Database, aStop);
					if (!existing) {
						return std::unexpected(existing.error());
					}
					const auto version = detail::scalar_integer(Database, "PRAGMA user_version");
					if (!version || *version != 1) {
						return { };
					}
					for (const auto sql : { std::string_view{ "ALTER TABLE profile_registry_meta RENAME TO profile_registry_legacy_meta" },
											MetaSchema, WindowsSchema,
											std::string_view{ "INSERT INTO profile_registry_meta SELECT singleton,2,revision,last_profile_id,default_adopted,'0' FROM profile_registry_legacy_meta" },
											std::string_view{ "DROP TABLE profile_registry_legacy_meta" },
											std::string_view{ "PRAGMA user_version=2" }, std::string_view{ "COMMIT" } }) {
						if (auto migrated = run(Database, sql, aStop); !migrated) {
							return migrated;
						}
					}
					return { };
				}
				for (const auto schema : { MetaSchema, ProfilesSchema, WindowsSchema }) {
					if (auto created = run(Database, schema, aStop); !created) {
						return created;
					}
				}
				if (auto rows = insert_profiles(Database, profile_registry_snapshot{ }, aStop); !rows) {
					return rows;
				}
				for (const auto sql : { "INSERT INTO profile_registry_meta VALUES(1,2,'1','1',1,'0')",
										"PRAGMA application_id=1112560208", "PRAGMA user_version=2", "COMMIT" }) {
					if (auto stored = run(Database, sql, aStop); !stored) {
						return stored;
					}
				}
				return { };
			}

			[[nodiscard]] auto ensure_open(const std::stop_token aStop) -> profile_registry_result<void>
			{
				if (aStop.stop_requested()) {
					return std::unexpected(profile_registry_failure::cancelled);
				}
				if (Database != nullptr) {
					return { };
				}
				auto directory = detail::open_state_directory(Root);
				if (!directory || !detail::sqlite_runtime_ready()) {
					return std::unexpected(profile_registry_failure::unavailable);
				}
				Directory.emplace(std::move(*directory));
				auto opened = detail::open_private_store_database(*Directory, "profile-registry.sqlite3", SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_NOMUTEX | SQLITE_OPEN_NOFOLLOW);
				if (!opened) {
					return std::unexpected(profile_registry_failure::unavailable);
				}
				Database = *opened;
				restrict_registry_reads(Database);
				auto result = establish(aStop);
				if (!result) {
					sqlite3_close_v2(Database);
					Database = nullptr;
				}
				return result;
			}
			std::filesystem::path                  Root;
			std::optional<detail::state_directory> Directory;
			sqlite3*                               Database = nullptr;
		};
	}

	auto read_profile_prompts(const std::filesystem::path& aBase, const std::string_view aName) -> std::optional<prompt_check_settings>
	{
		try {
			if (aName.empty() || !detail::validate_private_storage_root(aBase) || !detail::validate_private_storage_root(aBase / "state")) {
				return std::nullopt;
			}
			auto       result = prompt_check_settings{ };
			const auto read   = [&](sqlite3* const aDatabase) {
				if (!aDatabase) {
					return false;
				}
				restrict_registry_reads(aDatabase);
				auto registry = read_snapshot(aDatabase, { });
				if (!registry) {
					return false;
				}
				const auto matches = [&](const auto& aEntry) {
					return aName == aEntry.Profile.Label || aName == std::to_string(aEntry.Profile.Id.value());
				};
				if (std::ranges::count_if(registry->Profiles, matches) != 1) {
					return false;
				}
				const auto entry     = std::ranges::find_if(registry->Profiles, matches);
				const auto authority = application::profile_storage_authority::select(*registry, entry->Profile.Id);
				if (!authority) {
					return false;
				}
				if (authority->root_mode() == application::profile_root_mode::legacy) {
					return detail::read_prompt_settings(aBase, result);
				}
				const auto profiles = aBase / "profiles";
				if (!detail::validate_private_storage_root(profiles)) {
					return false;
				}
				return detail::read_prompt_settings(profiles / authority->root_identity(), result);
			};
			if (detail::visit_store_snapshot(aBase / "state" / "v1" / "profile-registry.sqlite3", read)) {
				return result;
			}
		} catch (...) {
			return std::nullopt;
		}
		return std::nullopt;
	}

	auto make_profile_registry_store(std::filesystem::path aStorageRoot) -> std::unique_ptr<application::profile_registry_port>
	{
		return std::make_unique<sqlite_profile_registry_store>(std::move(aStorageRoot));
	}
}
