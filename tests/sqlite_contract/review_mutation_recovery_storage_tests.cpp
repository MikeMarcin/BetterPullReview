#include "platform_test_support.hpp"

#include "../support/scratch_directory.hpp"
#include "../support/test_expectation.hpp"
#include "bpr/adapters/sqlite/review_mutation_recovery_store.hpp"
#include "bpr/adapters/sqlite/review_submission_recovery_store.hpp"

#include <sqlite3.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#if !defined(_WIN32)
	#include <sys/stat.h>
#endif

namespace {
	using namespace bpr;

	namespace test_platform = bpr::tests::sqlite_contract;

	using bpr::tests::expect;

	class temporary_directory final
	{
	public:
		temporary_directory()
		{
			// [[BPR-1128]], [[BPR-1138]]. Made at a name nothing had, owner-private from creation.
			Path = bpr::tests::make_scratch_directory("bpr-mutation-recovery");
#if defined(_WIN32)
			// The store's own rule for the root's descriptor, written by the suite's
			// helper; `0700` has no Win32 equivalent that `chmod` can express.
			Private = test_platform::make_owner_private(Path, true);
#else
			Private = ::chmod(Path.c_str(), 0700) == 0;
#endif
		}

		~temporary_directory()
		{
			std::error_code ignored;
			std::filesystem::remove_all(Path, ignored);
		}

		std::filesystem::path Path;

		/// \brief Whether the root really became owner-private.
		///
		/// A root that did not is one these tests can say nothing about, so the
		/// result is kept rather than discarded.
		bool Private = false;
	};

	template <typename Identity>
	[[nodiscard]] auto opaque(const std::uint8_t aSeed) -> Identity
	{
		auto bytes = std::array<std::uint8_t, 32>{ };
		bytes.fill(aSeed);
		return Identity{ bytes };
	}

	[[nodiscard]] auto commit(const std::uint8_t aSeed) -> core::git_commit_oid
	{
		auto bytes = std::array<std::uint8_t, 32>{ };
		std::fill_n(bytes.begin(), 20U, aSeed);
		return core::git_commit_oid{ core::git_hash_algorithm::sha1, bytes };
	}

	[[nodiscard]] auto record()
		-> application::review_mutation_recovery_record
	{
		auto request   = std::array<std::uint8_t, 32>{ };
		auto authority = std::array<std::uint8_t, 32>{ };
		request.fill(0x11U);
		authority.fill(0x22U);
		return {
			.IdempotencyKey       = std::string(64U, 'a'),
			.RequestFingerprint   = request,
			.AuthorityFingerprint = authority,
			.Body                 = "Please rename this.",
			.Anchor               = {
				.Semantic = {
					.Comparison = opaque<core::file_comparison_digest>(0x33U),
					.Side       = core::diff_side::right,
					.Line       = 12U,
				},
				.Path   = "fixture/review.txt",
				.Commit = commit(0x44U),
			},
			.BaselineExactCommentIds = std::vector<std::string>{
				"PRRC_fixture_40",
				"PRRC_fixture_41",
			},
			.Transmission = application::review_mutation_recovery_transmission::prepared,
		};
	}

	[[nodiscard]] auto configuration(const temporary_directory& aDirectory)
		-> adapters::sqlite::review_mutation_recovery_configuration
	{
		return {
			.StorageRoot = aDirectory.Path,
			.Host        = "github.com",
			.Account     = "21",
			.Repository  = "MikeMarcin/BPR-Test",
			.PullRequest = 1,
		};
	}

	[[nodiscard]] auto database_path(const temporary_directory& aDirectory)
		-> std::filesystem::path
	{
		return aDirectory.Path / "state" / "v1"
			/ "review-mutation-recovery.sqlite3";
	}

	void execute_sql(const std::filesystem::path& aPath, const std::string& aSql)
	{
		::sqlite3* database = nullptr;
		expect(::sqlite3_open_v2(
				   aPath.string().c_str(),
				   &database,
				   SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE,
				   nullptr)
				   == SQLITE_OK,
			   "direct recovery fixture database opens");
		expect(::sqlite3_exec(database, aSql.c_str(), nullptr, nullptr, nullptr)
				   == SQLITE_OK,
			   "direct recovery fixture SQL succeeds");
		static_cast<void>(::sqlite3_close_v2(database));
	}

	[[nodiscard]] auto user_version(const std::filesystem::path& aPath)
		-> std::int64_t
	{
		::sqlite3* database = nullptr;
		expect(::sqlite3_open_v2(
				   aPath.string().c_str(),
				   &database,
				   SQLITE_OPEN_READONLY,
				   nullptr)
				   == SQLITE_OK,
			   "recovery schema version opens directly");
		auto statement = static_cast<::sqlite3_stmt*>(nullptr);
		expect(::sqlite3_prepare_v2(
				   database, "PRAGMA user_version", -1, &statement, nullptr)
					   == SQLITE_OK
				   && ::sqlite3_step(statement) == SQLITE_ROW,
			   "recovery schema version is readable");
		const auto result = ::sqlite3_column_int64(statement, 0);
		static_cast<void>(::sqlite3_finalize(statement));
		static_cast<void>(::sqlite3_close_v2(database));
		return result;
	}

	/// \brief One text value a query reads directly from the database.
	[[nodiscard]] auto query_text(const std::filesystem::path& aPath, const std::string& aSql) -> std::string
	{
		::sqlite3* database = nullptr;
		expect(::sqlite3_open_v2(aPath.string().c_str(), &database, SQLITE_OPEN_READONLY, nullptr) == SQLITE_OK, "recovery database opens directly");
		auto statement = static_cast<::sqlite3_stmt*>(nullptr);
		expect(::sqlite3_prepare_v2(database, aSql.c_str(), -1, &statement, nullptr) == SQLITE_OK && ::sqlite3_step(statement) == SQLITE_ROW,
			   "the direct query has a row");
		const auto* const text   = ::sqlite3_column_text(statement, 0);
		auto              result = text != nullptr ? std::string{ reinterpret_cast<const char*>(text) } : std::string{ };
		static_cast<void>(::sqlite3_finalize(statement));
		static_cast<void>(::sqlite3_close_v2(database));
		return result;
	}

	[[nodiscard]] auto repeated_hex(
		const std::string_view aByte,
		const std::size_t      aCount) -> std::string
	{
		auto result = std::string{ };
		result.reserve(aByte.size() * aCount);
		for (auto index = std::size_t{ }; index < aCount; ++index) {
			result += aByte;
		}
		return result;
	}

	void materialize_version_one_database(const temporary_directory& aDirectory)
	{
		const auto state = aDirectory.Path / "state" / "v1";
		std::filesystem::create_directories(state);
#if defined(_WIN32)
		// The store creates these two through `ensure_private_child`, which
		// writes an owner-private descriptor. This fixture makes them directly,
		// so it has to match — there was no Windows arm here, and the store
		// refused the directories it was handed.
		expect(test_platform::make_owner_private(aDirectory.Path / "state", true),
			   "the fixture state directory becomes owner-private");
		expect(test_platform::make_owner_private(state, true),
			   "the fixture v1 directory becomes owner-private");
#else
		static_cast<void>(::chmod((aDirectory.Path / "state").c_str(), 0700));
		static_cast<void>(::chmod(state.c_str(), 0700));
#endif
		const auto keyA       = std::string(64U, 'a');
		const auto keyB       = std::string(64U, 'b');
		const auto request    = repeated_hex("11", 32U);
		const auto authority  = repeated_hex("22", 32U);
		const auto comparison = repeated_hex("33", 32U);
		const auto oid        = repeated_hex("44", 20U) + repeated_hex("00", 12U);
		execute_sql(
			database_path(aDirectory),
			"PRAGMA application_id = 1112560205;"
			"PRAGMA user_version = 1;"
			"CREATE TABLE recovery_meta(singleton INTEGER PRIMARY KEY "
			"CHECK(singleton = 1),schema_format INTEGER NOT NULL) STRICT;"
			"CREATE TABLE recovery_scope(scope_id INTEGER PRIMARY KEY,"
			"host TEXT NOT NULL,account TEXT NOT NULL,repository TEXT NOT NULL,"
			"pull_request INTEGER NOT NULL,"
			"UNIQUE(host,account,repository,pull_request)) STRICT;"
			"CREATE TABLE recovery_attempt("
			"scope_id INTEGER NOT NULL REFERENCES recovery_scope(scope_id) ON DELETE CASCADE,"
			"idempotency_key TEXT NOT NULL CHECK(length(idempotency_key) = 64),"
			"request_fingerprint BLOB NOT NULL CHECK(length(request_fingerprint) = 32),"
			"authority_fingerprint BLOB NOT NULL CHECK(length(authority_fingerprint) = 32),"
			"body TEXT NOT NULL CHECK(length(CAST(body AS BLOB)) BETWEEN 1 AND 65536),"
			"resolved_path TEXT NOT NULL CHECK(length(CAST(resolved_path AS BLOB)) BETWEEN 1 AND 4096),"
			"comparison BLOB NOT NULL CHECK(length(comparison) = 32),"
			"semantic_line INTEGER NOT NULL CHECK(semantic_line BETWEEN 0 AND 4294967295),"
			"commit_algorithm INTEGER NOT NULL CHECK(commit_algorithm BETWEEN 1 AND 2),"
			"commit_oid BLOB NOT NULL CHECK(length(commit_oid) = 32),"
			"state INTEGER NOT NULL CHECK(state BETWEEN 0 AND 1),"
			"server_comment_id TEXT CHECK(server_comment_id IS NULL OR "
			"length(CAST(server_comment_id AS BLOB)) BETWEEN 1 AND 256),"
			"CHECK((state = 0 AND server_comment_id IS NULL) OR "
			"(state = 1 AND server_comment_id IS NOT NULL)),"
			"PRIMARY KEY(scope_id,idempotency_key)) STRICT;"
			"INSERT INTO recovery_meta VALUES(1,1);"
			"INSERT INTO recovery_scope VALUES(1,'github.com','21','MikeMarcin/BPR-Test',1);"
			"INSERT INTO recovery_attempt VALUES(1,'"
				+ keyA + "',X'" + request
				+ "',X'" + authority
				+ "','Please rename this.','fixture/review.txt',X'" + comparison
				+ "',12,1,X'" + oid + "',0,NULL);"
									  "INSERT INTO recovery_attempt VALUES(1,'"
				+ keyB + "',X'" + request
				+ "',X'" + authority
				+ "','Please rename this.','fixture/review.txt',X'" + comparison
				+ "',12,1,X'" + oid + "',1,'PRRC_fixture_old');");
#if !defined(_WIN32)
		static_cast<void>(::chmod(database_path(aDirectory).c_str(), 0600));
#endif
	}

	[[nodiscard]] auto publication() -> application::review_publication_recovery_record
	{
		application::review_publication_recovery_record value{
			.Key = std::string(64U, 'b'), .LegacyKey = std::string(64U, 'c'), .Fingerprint = { 1 }, .State = core::review_publication_state::native_prepared, .Native = record()
		};
		value.Native->IdempotencyKey = application::review_publication_child_key(value.Key, core::review_publication_representation::native_line);
		return value;
	}
	[[nodiscard]] auto fallback_child(const application::review_publication_recovery_record& aParent) -> application::review_mutation_recovery_record
	{
		auto child           = record();
		child.IdempotencyKey = application::review_publication_child_key(aParent.Key, core::review_publication_representation::file_comment_with_permalink);
		child.Body           = "https://github.com/example/repository/blob/immutable/file#L13\n\nPlease rename this.";
		child.RequestFingerprint.fill(0x55U);
		return child;
	}
	void test_logical_publication_transitions_and_restart()
	{
		using state = core::review_publication_state;
		temporary_directory directory;
		auto                store = adapters::sqlite::make_review_mutation_recovery_store(configuration(directory));
		expect(store.has_value(), "logical journal opens");
		auto value = publication();
		expect((*store)->advance_publication(std::nullopt, value).has_value(), "native parent and child admitted atomically");
		expect(!(*store)->advance_publication(std::nullopt, value), "duplicate admission cannot grant a second POST");
		auto next     = value;
		next.State    = state::fallback_prepared;
		next.Fallback = fallback_child(value);
		expect(!(*store)->advance_publication(value, next), "prepared native cannot authorize fallback");
		next                      = value;
		next.State                = state::native_possibly_transmitted;
		next.Native->Transmission = application::review_mutation_recovery_transmission::possibly_transmitted;
		expect((*store)->advance_publication(value, next).has_value(), "native witness commits");
		value              = next;
		next.State         = state::fallback_prepared;
		next.Fallback      = fallback_child(value);
		next.Authorization = { .Source = application::review_fallback_authorization_source::scoped_evidence, .ContractDigest = { 1 }, .ScopeDigest = { 2 }, .Generation = 1, .ObservedAt = 100, .ExpiresAt = 400 };
		expect(!(*store)->advance_publication(value, next), "cached evidence cannot bypass indeterminate native");
		store->reset();
		store = adapters::sqlite::make_review_mutation_recovery_store(configuration(directory));
		expect((*store)->load_publication(value.Key).value() == value, "restart keeps exact native witness and baseline");
		next               = value;
		next.State         = state::native_definitively_unsupported;
		next.Authorization = { .Source = application::review_fallback_authorization_source::native_rejection, .ContractDigest = { 1 }, .ScopeDigest = { 2 } };
		expect((*store)->advance_publication(value, next).has_value(), "exact rejection resolves witness durably");
		value         = next;
		next.State    = state::fallback_prepared;
		next.Fallback = fallback_child(value);
		expect((*store)->advance_publication(value, next).has_value(), "authorized parent admits fallback child atomically");
		value = next;
		expect(!(*store)->advance_publication(value, publication()), "fallback never reopens native");
		next.State                  = state::fallback_possibly_transmitted;
		next.Fallback->Transmission = application::review_mutation_recovery_transmission::possibly_transmitted;
		expect((*store)->advance_publication(value, next).has_value(), "fallback witness commits");
		value                  = next;
		next.State             = state::succeeded_fallback;
		next.Fallback->State   = application::review_mutation_recovery_state::succeeded;
		next.Fallback->Receipt = application::review_mutation_receipt{ .ServerCommentId = "PRRC_fixture_40", .Representation = core::review_publication_representation::file_comment_with_permalink };
		expect(!(*store)->advance_publication(value, next), "baseline identity cannot become new receipt");
		next.Fallback->Receipt->ServerCommentId = "PRRC_new";
		expect((*store)->advance_publication(value, next).has_value(), "fallback success and receipt commit together");
		value = next;
		store->reset();
		store = adapters::sqlite::make_review_mutation_recovery_store(configuration(directory));
		expect((*store)->load_publication(value.Key).value() == value, "restart retains representation and canonical receipt");
		auto legacy           = record();
		legacy.IdempotencyKey = value.LegacyKey;
		expect(!(*store)->admit(legacy), "legacy alias cannot start another write");
		execute_sql(database_path(directory), "UPDATE logical_publication SET record_digest=zeroblob(32)");
		expect(!(*store)->load_publication(value.Key), "corruption refuses entire parent including child baselines");
	}
	// [[BPR-1212]] v002. A base-side comment's publication keeps its side
	// across a restart: its record is written as version 2, which carries each
	// child's side, while a head-side record keeps its version 1 bytes. The
	// side-less legacy table refuses a base-side anchor.
	void test_a_base_side_publication_keeps_its_side()
	{
		temporary_directory directory;
		auto                store = adapters::sqlite::make_review_mutation_recovery_store(configuration(directory));
		expect(store.has_value(), "logical journal opens");
		auto right = publication();
		expect((*store)->advance_publication(std::nullopt, right).has_value(), "a head-side parent is admitted");
		// The record's first eight bytes are its version, least significant first.
		const auto version = [&directory](const std::string& aKey) {
			return query_text(database_path(directory), "SELECT hex(substr(record,1,8)) FROM logical_publication WHERE publication_key='" + aKey + "'");
		};
		expect(version(right.Key) == "0100000000000000", "a head-side record keeps version 1");

		auto left                         = publication();
		left.Key                          = std::string(64U, 'd');
		left.LegacyKey                    = std::string(64U, 'e');
		left.Native->IdempotencyKey       = application::review_publication_child_key(left.Key, core::review_publication_representation::native_line);
		left.Native->Anchor.Semantic.Side = core::diff_side::left;
		expect((*store)->advance_publication(std::nullopt, left).has_value(), "a base-side parent is admitted");
		expect(version(left.Key) == "0200000000000000", "a base-side record is written as version 2");
		store->reset();
		store             = adapters::sqlite::make_review_mutation_recovery_store(configuration(directory));
		const auto loaded = (*store)->load_publication(left.Key);
		expect(loaded.has_value() && loaded->has_value() && **loaded == left && (*loaded)->Native->Anchor.Semantic.Side == core::diff_side::left,
			   "after a restart the base-side child is still on the left");
		expect((*store)->load_publication(right.Key).value() == right, "the head-side record reads back unchanged");

		auto legacy                 = record();
		legacy.IdempotencyKey       = std::string(64U, 'f');
		legacy.Anchor.Semantic.Side = core::diff_side::left;
		expect(!(*store)->admit(legacy), "the side-less legacy table refuses a base-side anchor");
	}

	// RFC-BPR-0089 M4. A commit-filtered diff's comment placed off its own
	// line keeps its remote line and commit across a restart: its record is
	// written as version 3, while every other record keeps its bytes. The
	// legacy table, which has no column for it, refuses it.
	void test_a_placed_publication_keeps_its_remote_line()
	{
		temporary_directory directory;
		auto                store = adapters::sqlite::make_review_mutation_recovery_store(configuration(directory));
		expect(store.has_value(), "logical journal opens");
		const auto version = [&directory](const std::string& aKey) {
			return query_text(database_path(directory), "SELECT hex(substr(record,1,8)) FROM logical_publication WHERE publication_key='" + aKey + "'");
		};
		auto placed                       = publication();
		placed.Key                        = std::string(64U, '7');
		placed.LegacyKey                  = std::string(64U, '8');
		placed.Native->IdempotencyKey     = application::review_publication_child_key(placed.Key, core::review_publication_representation::native_line);
		placed.Native->Anchor.RemoteLine  = 41U;
		auto earlier                      = placed;
		earlier.Key                       = std::string(64U, '9');
		earlier.LegacyKey                 = std::string(64U, 'a');
		earlier.Native->IdempotencyKey    = application::review_publication_child_key(earlier.Key, core::review_publication_representation::native_line);
		earlier.Native->Anchor.Commit     = core::git_commit_oid{ core::git_hash_algorithm::sha1, std::array<std::uint8_t, 32>{ 0x25U } };
		earlier.Native->Anchor.RemoteLine = earlier.Native->Anchor.Semantic.Line;
		expect((*store)->advance_publication(std::nullopt, placed).has_value() && (*store)->advance_publication(std::nullopt, earlier).has_value(),
			   "placed parents are admitted");
		expect(version(placed.Key) == "0300000000000000" && version(earlier.Key) == "0300000000000000", "a placed record is written as version 3");
		store->reset();
		store = adapters::sqlite::make_review_mutation_recovery_store(configuration(directory));
		expect((*store)->load_publication(placed.Key).value() == placed && (*store)->load_publication(earlier.Key).value() == earlier,
			   "after a restart each child keeps its remote line and commit");
		auto legacy              = record();
		legacy.IdempotencyKey    = std::string(64U, 'b');
		legacy.Anchor.RemoteLine = 3U;
		expect(!(*store)->admit(legacy), "the legacy table refuses a remote line");
	}

	void test_evidence_admission_and_legacy_conflicts()
	{
		using state = core::review_publication_state;
		temporary_directory directory;
		auto                store = adapters::sqlite::make_review_mutation_recovery_store(configuration(directory));
		auto                value = publication();
		value.Native.reset();
		value.State         = state::unsupported_evidence_admitted;
		value.Authorization = { .Source = application::review_fallback_authorization_source::scoped_evidence, .ContractDigest = { 1 }, .ScopeDigest = { 2 }, .Generation = 1, .ObservedAt = 100, .ExpiresAt = 400 };
		expect((*store)->advance_publication(std::nullopt, value).has_value(), "fresh scoped evidence admits parent with no invented native attempt");
		auto next     = value;
		next.State    = state::fallback_prepared;
		next.Fallback = fallback_child(value);
		expect((*store)->advance_publication(value, next).has_value(), "first attempt evidence permits fallback");
		auto conflict                   = next;
		conflict.Fingerprint[0]         = 9U;
		conflict.State                  = state::fallback_possibly_transmitted;
		conflict.Fallback->Transmission = application::review_mutation_recovery_transmission::possibly_transmitted;
		expect(!(*store)->advance_publication(next, conflict), "fingerprint cannot change mid-publication");
		auto legacy = record();
		expect((*store)->admit(legacy).has_value(), "legacy fixture admitted");
		value                        = publication();
		value.Key                    = std::string(64U, 'd');
		value.LegacyKey              = legacy.IdempotencyKey;
		value.Native->IdempotencyKey = application::review_publication_child_key(value.Key, core::review_publication_representation::native_line);
		expect(!(*store)->advance_publication(std::nullopt, value), "old unresolved native row bars a new parent");
	}
	/// [[BPR-1706]]. An unresolvable filtered line's admission is the parent's
	/// own first-attempt authorization: no native child before or after, no
	/// freshness window, and it survives a restart, left side and all.
	void test_an_unresolvable_line_admission_survives_a_restart()
	{
		using state  = core::review_publication_state;
		using source = application::review_fallback_authorization_source;
		temporary_directory directory;
		auto                store = adapters::sqlite::make_review_mutation_recovery_store(configuration(directory));
		auto                value = publication();
		value.Native.reset();
		value.State                       = state::unresolvable_line_admitted;
		value.Authorization               = { .Source = source::unresolvable_line, .ContractDigest = { 3 }, .ScopeDigest = { 4 } };
		auto windowed                     = value;
		windowed.Authorization.Generation = 1U;
		windowed.Authorization.ObservedAt = 100U;
		windowed.Authorization.ExpiresAt  = 400U;
		expect(!application::valid(windowed), "an unresolvable line's admission carries no freshness window");
		auto withNative                   = value;
		withNative.Native                 = record();
		withNative.Native->IdempotencyKey = application::review_publication_child_key(value.Key, core::review_publication_representation::native_line);
		expect(!application::valid(withNative), "it never has a native child");
		auto mislabelled                 = value;
		mislabelled.Authorization.Source = source::scoped_evidence;
		expect(!application::valid(mislabelled), "nor is it scoped evidence");
		expect((*store)->advance_publication(std::nullopt, value).has_value(), "the admission is a first attempt");
		auto next                           = value;
		next.State                          = state::fallback_prepared;
		next.Fallback                       = fallback_child(value);
		next.Fallback->Anchor.Semantic.Side = core::diff_side::left;
		expect((*store)->advance_publication(value, next).has_value(), "it permits exactly its file comment, here on a left line");
		auto native          = value;
		native.State         = state::native_prepared;
		native.Native        = withNative.Native;
		native.Authorization = { };
		expect(!(*store)->advance_publication(next, native), "a prepared file comment never turns native");
		store->reset();
		store = adapters::sqlite::make_review_mutation_recovery_store(configuration(directory));
		expect((*store)->load_publication(value.Key).value() == next, "after a restart the file comment and its admission are loaded exactly");
	}

	void test_logical_capacity_and_stale_compare_exchange()
	{
		temporary_directory directory;
		auto                store   = adapters::sqlite::make_review_mutation_recovery_store(configuration(directory));
		auto                sibling = adapters::sqlite::make_review_mutation_recovery_store(configuration(directory));
		const auto          value   = publication();
		expect((*store)->advance_publication(std::nullopt, value).has_value(), "parent admitted");
		auto next                 = value;
		next.State                = core::review_publication_state::native_possibly_transmitted;
		next.Native->Transmission = application::review_mutation_recovery_transmission::possibly_transmitted;
		expect((*store)->advance_publication(value, next).has_value() && !(*sibling)->advance_publication(value, next), "exact CAS grants only one transmission witness across connections");
		for (std::size_t index = 1; index < application::maximum_review_mutation_recovery_records; ++index) {
			auto candidate                   = publication();
			candidate.Key                    = application::review_publication_child_key(std::to_string(index), core::review_publication_representation::native_line);
			candidate.LegacyKey              = application::review_publication_child_key(std::to_string(index), core::review_publication_representation::file_comment_with_permalink);
			candidate.Native->IdempotencyKey = application::review_publication_child_key(candidate.Key, core::review_publication_representation::native_line);
			expect((*store)->advance_publication(std::nullopt, candidate).has_value(), "bounded logical rows admitted");
		}
		auto extra                   = publication();
		extra.Key                    = std::string(64U, 'e');
		extra.LegacyKey              = std::string(64U, 'f');
		extra.Native->IdempotencyKey = application::review_publication_child_key(extra.Key, core::review_publication_representation::native_line);
		const auto refused           = (*store)->advance_publication(std::nullopt, extra);
		expect(!refused && refused.error() == application::review_mutation_recovery_failure::capacity, "logical capacity refuses before publication");
		expect(!(*store)->admit(record()), "logical and legacy rows share one capacity bound");
	}

	void test_version_three_keeps_both_journals()
	{
		temporary_directory directory;
		auto                store = adapters::sqlite::make_review_mutation_recovery_store(configuration(directory));
		expect((*store)->admit(record()).has_value(), "v3 native input admitted");
		store->reset();
		execute_sql(database_path(directory), "DROP TABLE off_hunk_fact; DROP TABLE publication_post; DROP TABLE submission_post; DROP TABLE submission_unknown; DROP TABLE staged_publication; DROP TABLE logical_publication; PRAGMA user_version=3; UPDATE recovery_meta SET schema_format=3;");
		store = adapters::sqlite::make_review_mutation_recovery_store(configuration(directory));
		expect(store && user_version(database_path(directory)) == 9 && (*store)->load(record().IdempotencyKey).value() == record(), "v3 migrates transactionally without altering native row");
		auto submission = adapters::sqlite::make_review_submission_recovery_store(configuration(directory));
		expect(submission.has_value(), "whole-review journal remains compatible after migration");
	}

	// [[BPR-1715]]. Version 7 keeps a whole review's POST answer. A version 6
	// journal migrates without touching the source-line journal: a possibly
	// sent comment and a logical publication read back exactly, and no
	// source-line attempt gains a whole review's answer.
	void test_version_six_migration_keeps_the_source_line_journal()
	{
		temporary_directory directory;
		expect(directory.Private, "the recovery root becomes owner-private");
		auto store = adapters::sqlite::make_review_mutation_recovery_store(configuration(directory));
		expect(store.has_value(), "v6 fixture opens");
		const auto prepared = record();
		expect((*store)->admit(prepared).has_value(), "v6 source-line attempt admitted");
		const auto sent = (*store)->mark_possibly_transmitted(prepared.IdempotencyKey, prepared.RequestFingerprint);
		expect(sent.has_value() && sent->Transmission == application::review_mutation_recovery_transmission::possibly_transmitted,
			   "v6 source-line attempt is possibly sent");
		const auto value = publication();
		expect((*store)->advance_publication(std::nullopt, value).has_value(), "v6 logical publication admitted");
		store->reset();
		execute_sql(database_path(directory), "DROP TABLE off_hunk_fact; DROP TABLE publication_post; DROP TABLE submission_post; PRAGMA user_version = 6; UPDATE recovery_meta SET schema_format = 6;");
		store = adapters::sqlite::make_review_mutation_recovery_store(configuration(directory));
		expect(store.has_value() && user_version(database_path(directory)) == 9
				   && query_text(database_path(directory), "SELECT schema_format FROM recovery_meta WHERE singleton = 1") == "9",
			   "v6 migrates to the current version");
		expect((*store)->load(prepared.IdempotencyKey).value() == *sent, "v6 possibly sent source-line attempt is kept exactly");
		expect((*store)->load_publication(value.Key).value() == value, "v6 logical publication is kept exactly");
		expect(query_text(database_path(directory), "SELECT count(*) FROM submission_post") == "0",
			   "no source-line attempt gains a whole review's POST answer");
		expect(adapters::sqlite::make_review_submission_recovery_store(configuration(directory)).has_value(),
			   "the whole-review journal opens the migrated database");
	}

	/// [[BPR-1735]]. A refused child is retired as rejected, survives a
	/// restart, and starts again; its POST's answer is kept beside it; and a
	/// version 7 journal migrates every logical publication with an answer
	/// kept before answers were, at the time it is migrated.
	void test_rejection_answers_and_version_seven_migration()
	{
		using state  = core::review_publication_state;
		using answer = core::review_publication_answer;
		temporary_directory directory;
		auto                store = adapters::sqlite::make_review_mutation_recovery_store(configuration(directory));
		const auto          value = publication();
		expect((*store)->advance_publication(std::nullopt, value).has_value(), "native parent admitted");
		auto sent                 = value;
		sent.State                = state::native_possibly_transmitted;
		sent.Native->Transmission = application::review_mutation_recovery_transmission::possibly_transmitted;
		expect((*store)->advance_publication(value, sent).has_value(), "the witness is durable");
		expect((*store)->load_publication_post(value.Key).value() == std::nullopt, "no answer is kept until one is noted");
		expect((*store)->note_publication_post(value.Key, { .Answer = answer::no_answer, .StatusClass = 0U, .RecordedUtcMs = 1000 }).has_value(), "no answer yet is kept");
		expect((*store)->note_publication_post(value.Key, { .Answer = answer::error_status, .StatusClass = 4U, .RecordedUtcMs = 2000 }).has_value(), "and replaced by the answer");
		expect(!(*store)->note_publication_post(std::string(64U, 'd'), { .Answer = answer::no_answer, .StatusClass = 0U, .RecordedUtcMs = 1000 }), "an answer needs its publication");
		expect(!(*store)->note_publication_post(value.Key, { .Answer = answer::success, .StatusClass = 4U, .RecordedUtcMs = 1000 }), "an answer out of range is refused");

		auto rejected  = sent;
		rejected.State = state::rejected;
		expect(!(*store)->advance_publication(value, rejected), "a prepared child is never rejected");
		expect((*store)->advance_publication(sent, rejected).has_value(), "a sent child is rejected with nothing else changed");
		auto forged            = rejected;
		forged.Native->Receipt = application::review_mutation_receipt{ .ServerCommentId = "PRRC_forged" };
		forged.Native->State   = application::review_mutation_recovery_state::succeeded;
		expect(!application::valid(forged), "a rejected child holds no receipt");
		store->reset();
		store = adapters::sqlite::make_review_mutation_recovery_store(configuration(directory));
		expect((*store)->load_publication(value.Key).value() == rejected, "the rejection survives a restart exactly");
		expect((*store)->load_publication_post(value.Key).value() == core::review_publication_post{ .Answer = answer::error_status, .StatusClass = 4U, .RecordedUtcMs = 2000 }, "and so does its answer");

		auto again = value;
		expect((*store)->advance_publication(rejected, again).has_value(), "publishing again starts a new native attempt under the same key");
		auto backTo  = again;
		backTo.State = state::rejected;
		expect(!(*store)->advance_publication(again, backTo), "a new prepared attempt is not rejected before it is sent");
		auto admitted  = again;
		admitted.State = state::unresolvable_line_admitted;
		admitted.Native.reset();
		admitted.Authorization = { .Source = application::review_fallback_authorization_source::unresolvable_line, .ContractDigest = { 7 }, .ScopeDigest = { 8 } };
		expect(!(*store)->advance_publication(again, admitted), "a prepared native attempt is never admitted as unresolvable");

		// A file comment refused under its admission is rejected too.
		auto second      = publication();
		second.Key       = std::string(64U, 'e');
		second.LegacyKey = std::string(64U, 'f');
		second.State     = state::unresolvable_line_admitted;
		second.Native.reset();
		second.Authorization = admitted.Authorization;
		expect((*store)->advance_publication(std::nullopt, second).has_value(), "an unresolvable line admitted");
		auto prepared                   = second;
		prepared.State                  = state::fallback_prepared;
		prepared.Fallback               = fallback_child(second);
		prepared.Fallback->Transmission = application::review_mutation_recovery_transmission::prepared;
		expect((*store)->advance_publication(second, prepared).has_value(), "its file comment prepared");
		auto fileSent                   = prepared;
		fileSent.State                  = state::fallback_possibly_transmitted;
		fileSent.Fallback->Transmission = application::review_mutation_recovery_transmission::possibly_transmitted;
		expect((*store)->advance_publication(prepared, fileSent).has_value(), "and sent");
		auto fileRejected  = fileSent;
		fileRejected.State = state::rejected;
		expect((*store)->advance_publication(fileSent, fileRejected).has_value(), "a refused file comment is rejected");
		expect((*store)->advance_publication(fileRejected, second).has_value(), "and is admitted again to be published again");

		// Version 7: no answers were kept. Migration keeps one for every
		// logical publication, as kept before answers, at the migration time.
		store->reset();
		execute_sql(database_path(directory), "DROP TABLE off_hunk_fact; DROP TABLE publication_post; PRAGMA user_version = 7; UPDATE recovery_meta SET schema_format = 7;");
		const auto before = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
		store             = adapters::sqlite::make_review_mutation_recovery_store(configuration(directory));
		const auto after  = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
		expect(store.has_value() && user_version(database_path(directory)) == 9, "v7 migrates to the current version");
		for (const auto& key : { value.Key, second.Key }) {
			const auto kept = (*store)->load_publication_post(key);
			expect(kept && *kept && (**kept).Answer == answer::kept_before_answers && (**kept).StatusClass == 0U && (**kept).RecordedUtcMs >= before - 1000
					   && (**kept).RecordedUtcMs <= after + 1000,
				   "each migrated publication is kept as answered before answers were, from now");
		}
		expect((*store)->load_publication(value.Key).value() == again && (*store)->load_publication(second.Key).value() == second, "migration keeps every publication exactly");
	}

	/// [[BPR-1736]]. The learned off-hunk facts the journal keeps: a round
	/// trip through the store and a second connection, one entry per operation
	/// per repository replaced by the newest observation, an entry kept under
	/// another server version, profile revision, API version or classifier
	/// forgotten by the exact key and deleted once that server is seen, the
	/// core's lifetime of 14 days on GitHub.com and 30 on GitHub Enterprise
	/// Server, and a version 8 journal migrating with nothing learned.
	void test_learned_off_hunk_facts()
	{
		using operation          = core::off_hunk_fact_operation;
		using state              = core::off_hunk_creation_capability;
		constexpr auto day       = std::int64_t{ 24 } * 60 * 60 * 1000;
		auto           directory = temporary_directory{ };
		auto           store     = adapters::sqlite::make_review_mutation_recovery_store(configuration(directory));
		expect(store.has_value() && (*store)->off_hunk_facts() != nullptr, "the journal keeps learned facts");
		auto* const facts  = (*store)->off_hunk_facts();
		const auto  scope  = application::off_hunk_fact_scope{ .Profile = 2U, .Host = "ghe.example.com", .Account = 21U, .RepositoryDatabaseId = 1'328'277'631U };
		const auto  key    = application::off_hunk_fact_key{ .Scope = scope, .Operation = operation::single_comment, .ProfileRevision = 4U, .Product = core::github_server_product::github_enterprise_server, .ServerVersion = "3.20.8", .ApiVersion = 20221128U, .ClassifierRevision = 2U };
		const auto  taught = [](const state aState, const std::int64_t aAt) {
			return application::off_hunk_fact{ .Observation = *core::learn_off_hunk_fact(aState == state::supported ? core::off_hunk_answer::created : core::off_hunk_answer::refused_naming_line, aAt),
											   .Repository  = "octo-org/review-repository",
											   .PullRequest = 125U,
											   .Path        = "src/review.cpp",
											   .Line        = 13U };
		};
		expect(facts->load(key).value() == std::nullopt && application::presented_off_hunk_fact(facts, scope, 100 * day) == state::unknown, "nothing is learned at first");
		expect(facts->record(key, taught(state::unsupported, 100 * day)).has_value(), "a refusal is kept");
		expect(facts->load(key).value() == taught(state::unsupported, 100 * day), "and read back exactly");
		auto other = adapters::sqlite::make_off_hunk_fact_store(configuration(directory));
		expect(other.has_value() && (*other)->load(key).value() == taught(state::unsupported, 100 * day), "and through its own connection");
		const auto entry = (*other)->load_scope(scope, operation::single_comment).value();
		expect(entry && entry->Key == key && entry->Fact == taught(state::unsupported, 100 * day), "with the key it was kept under");
		expect((*other)->load_scope(scope, operation::review).value() == std::nullopt, "and for its operation only");

		// The core decides how long it holds: 30 days on GitHub Enterprise Server.
		expect(application::presented_off_hunk_fact(facts, scope, 100 * day + 29 * day) == state::unsupported, "a 29-day-old refusal holds");
		expect(application::presented_off_hunk_fact(facts, scope, 100 * day + 30 * day) == state::unknown, "a 30-day-old one is unknown");
		expect(application::presented_review_off_hunk_fact(facts, scope, 101 * day) == state::unsupported, "a review consults the single comment's (D3)");

		// The newest observation replaces it.
		expect(facts->record(key, taught(state::supported, 110 * day)).has_value() && facts->load(key).value() == taught(state::supported, 110 * day), "a later acceptance replaces it");

		// Another server version is another key: forgotten, never reused.
		auto upgraded          = key;
		upgraded.ServerVersion = "3.22.2";
		expect(facts->load(upgraded).value() == std::nullopt, "a new server version forgets the fact");
		auto revised                  = key;
		revised.ProfileRevision       = 5U;
		auto api                      = key;
		api.ApiVersion                = 20260310U;
		auto classifier               = key;
		classifier.ClassifierRevision = 3U;
		for (const auto& changed : { revised, api, classifier }) {
			expect(facts->load(changed).value() == std::nullopt, "as does a new profile revision, API version or classifier");
		}
		expect(facts->load_scope(scope, operation::single_comment).value().has_value(), "until that server is seen, a presentation still finds it");
		auto elsewhere                       = key;
		elsewhere.Scope.RepositoryDatabaseId = 7U;
		expect(facts->record(elsewhere, taught(state::unsupported, 111 * day)).has_value(), "another repository keeps its own");
		expect(facts->forget_other_servers(upgraded).has_value(), "the new server is seen");
		expect(facts->load_scope(scope, operation::single_comment).value() == std::nullopt && facts->load_scope(elsewhere.Scope, operation::single_comment).value() == std::nullopt,
			   "and every entry kept under the old one is gone");

		// GitHub.com has no version and keeps a fact 14 days.
		auto dotcom          = key;
		dotcom.Scope.Host    = "github.com";
		dotcom.Product       = core::github_server_product::github_com;
		dotcom.ServerVersion = "";
		expect(facts->record(dotcom, taught(state::unsupported, 200 * day)).has_value(), "GitHub.com's refusal is kept");
		expect(application::presented_off_hunk_fact(facts, dotcom.Scope, 213 * day) == state::unsupported && application::presented_off_hunk_fact(facts, dotcom.Scope, 214 * day) == state::unknown,
			   "for 14 days");
		auto keyed          = dotcom;
		keyed.ServerVersion = "3.20.8";
		expect(!facts->record(keyed, taught(state::unsupported, 200 * day)).has_value(), "GitHub.com is never keyed by a version");
		auto unparsable          = key;
		unparsable.ServerVersion = "3.20.8-rc1";
		expect(!facts->record(unparsable, taught(state::unsupported, 200 * day)).has_value() && !facts->load(unparsable).has_value(), "an unparsable version keys nothing");
		auto mismatched               = taught(state::supported, 200 * day);
		mismatched.Observation.Source = core::off_hunk_fact_source::observed_refusal;
		expect(!facts->record(dotcom, mismatched).has_value(), "support never comes from a refusal");

		// Demotion: a review refused for an unplaceable line under support.
		expect(facts->record(dotcom, taught(state::supported, 300 * day)).has_value(), "GitHub.com accepts, say");
		expect(application::presented_review_off_hunk_fact(facts, dotcom.Scope, 300 * day + 1) == state::supported, "so a review carries such a line");
		expect(application::demote_off_hunk_fact(facts, dotcom.Scope, taught(state::supported, 0), 301 * day), "a review refused for an unplaceable line demotes it");
		expect(application::presented_off_hunk_fact(facts, dotcom.Scope, 301 * day + 1) == state::unsupported && application::presented_review_off_hunk_fact(facts, dotcom.Scope, 301 * day + 1) == state::unsupported,
			   "for both operations");
		const auto demoted = facts->load_scope(dotcom.Scope, operation::review).value();
		expect(demoted && demoted->Key.ServerVersion.empty() && demoted->Fact.Observation.ObservedUtcMs == 301 * day, "under the supported entry's key, now");
		expect(!application::demote_off_hunk_fact(facts, dotcom.Scope, taught(state::supported, 0), 302 * day), "and nothing is demoted twice");

		// [[BPR-1739]]. A server card's read: the profile's entries on one
		// host in every repository, newest first, opened with no pull request
		// and decided current by the core.
		{
			auto empty = temporary_directory{ };
			expect(!adapters::sqlite::make_profile_off_hunk_fact_store(empty.Path).has_value() && !std::filesystem::exists(empty.Path / "state"),
				   "with no journal there is nothing to read, and reading creates none");
		}
		auto profile = adapters::sqlite::make_profile_off_hunk_fact_store(directory.Path);
		expect(profile.has_value(), "the profile's facts open with no pull request");
		auto other3                       = dotcom;
		other3.Scope.RepositoryDatabaseId = 9U;
		auto accepted                     = taught(state::supported, 305 * day);
		accepted.Repository               = "octo-org/other";
		expect(facts->record(other3, accepted).has_value(), "another repository on GitHub.com accepts later");
		auto foreign          = dotcom;
		foreign.Scope.Profile = 3U;
		expect(facts->record(foreign, taught(state::unsupported, 306 * day)).has_value(), "another profile refuses later still");
		const auto server = (*profile)->load_server(dotcom.Scope.Profile, "github.com");
		expect(server && server->size() == 3U && server->front().Key == other3 && server->front().Fact == accepted
				   && std::ranges::all_of(*server, [](const application::off_hunk_fact_entry& aEntry) { return aEntry.Key.Scope.Profile == 2U && aEntry.Key.Scope.Host == "github.com"; }),
			   "the read is this profile's on this host, newest first, across repositories and operations");
		const auto shown = application::presented_server_off_hunk_fact(profile->get(), 2U, "github.com", 305 * day + 1);
		expect(shown && shown->Key == other3 && shown->Fact == accepted, "the card shows the newest current entry, from the repository that taught it");
		const auto later = application::presented_server_off_hunk_fact(profile->get(), 2U, "github.com", 305 * day + 14 * day);
		expect(!later, "once the core finds every entry expired, nothing is known");
		expect(!application::presented_server_off_hunk_fact(profile->get(), 2U, "ghe.example.com", 305 * day + 1), "and another host has learned nothing");
		const auto future = application::presented_server_off_hunk_fact(profile->get(), 2U, "github.com", 302 * day);
		expect(future && future->Fact.Observation.State == state::unsupported && future->Fact.Observation.ObservedUtcMs == 301 * day,
			   "an entry observed after now is not current: the newest one that is, is shown");
		expect(!(*profile)->load_server(0U, "github.com").has_value() && !(*profile)->load_server(2U, "").has_value(), "a read names a profile and a host");
		profile->reset();

		// Version 8 had no facts: it migrates with nothing learned.
		other->reset();
		store->reset();
		execute_sql(database_path(directory), "DROP TABLE off_hunk_fact; PRAGMA user_version = 8; UPDATE recovery_meta SET schema_format = 8;");
		store = adapters::sqlite::make_review_mutation_recovery_store(configuration(directory));
		expect(store.has_value() && user_version(database_path(directory)) == 9, "v8 migrates to v9");
		expect((*store)->off_hunk_facts()->load_scope(dotcom.Scope, operation::single_comment).value() == std::nullopt, "with nothing learned: every key is unknown");
	}

	void test_durable_unresolved_and_success_reopen()
	{
		auto directory = temporary_directory{ };
		expect(directory.Private, "the recovery root becomes owner-private");
		auto first = adapters::sqlite::make_review_mutation_recovery_store(
			configuration(directory));
		expect(first.has_value(), "owner-private recovery store opens");
		const auto expected = record();
		const auto admitted = (*first)->admit(expected);
		expect(admitted.has_value() && admitted->Inserted
				   && admitted->Record == expected,
			   "unresolved attempt is durably admitted");
		const auto duplicateAdmission = (*first)->admit(expected);
		expect(duplicateAdmission.has_value() && !duplicateAdmission->Inserted
				   && duplicateAdmission->Record == expected,
			   "an existing exact attempt is distinguished from a new admission");
		const auto loaded = (*first)->load(expected.IdempotencyKey);
		expect(loaded.has_value() && loaded->has_value() && **loaded == expected,
			   "unresolved attempt reads back exactly");

		auto conflicting = expected;
		conflicting.RequestFingerprint[0] ^= 0xFFU;
		const auto refused = (*first)->admit(conflicting);
		expect(!refused.has_value()
				   && refused.error()
					   == application::review_mutation_recovery_failure::conflict,
			   "same key with another request fingerprint conflicts");

		const auto receipt = application::review_mutation_receipt{
			.ServerCommentId = "PRRC_fixture_44",
		};
		const auto marked = (*first)->mark_possibly_transmitted(
			expected.IdempotencyKey, expected.RequestFingerprint);
		expect(marked.has_value()
				   && marked->Transmission
					   == application::review_mutation_recovery_transmission::possibly_transmitted,
			   "POST creation witness is durably recorded before resolution");
		const auto markedAgain = (*first)->mark_possibly_transmitted(
			expected.IdempotencyKey, expected.RequestFingerprint);
		expect(markedAgain.has_value() && *markedAgain == *marked,
			   "the durable transmission witness is idempotent for one exact attempt");
		const auto baselineReceipt = (*first)->resolve(
			expected.IdempotencyKey,
			expected.RequestFingerprint,
			{ .ServerCommentId = "PRRC_fixture_40" });
		expect(!baselineReceipt.has_value()
				   && baselineReceipt.error()
					   == application::review_mutation_recovery_failure::conflict,
			   "the store cannot persist a direct receipt already present in baseline");
		const auto resolved = (*first)->resolve(
			expected.IdempotencyKey, expected.RequestFingerprint, receipt);
		expect(resolved.has_value()
				   && resolved->State
					   == application::review_mutation_recovery_state::succeeded
				   && resolved->Receipt.has_value()
				   && resolved->Receipt->ServerCommentId == receipt.ServerCommentId,
			   "only an exact receipt resolves the attempt");
		first->reset();

		auto reopened = adapters::sqlite::make_review_mutation_recovery_store(
			configuration(directory));
		expect(reopened.has_value(), "recovery store reopens after process boundary");
		const auto durable = (*reopened)->load(expected.IdempotencyKey);
		expect(durable.has_value() && durable->has_value()
				   && (**durable).State
					   == application::review_mutation_recovery_state::succeeded
				   && (**durable).Receipt == resolved->Receipt,
			   "server-confirmed receipt survives reopen");

#if !defined(_WIN32)
		struct stat status{ };
		const auto  path = directory.Path / "state" / "v1"
			/ "review-mutation-recovery.sqlite3";
		expect(::stat(path.c_str(), &status) == 0
				   && (status.st_mode & static_cast<mode_t>(0777)) == 0600,
			   "recovery database is owner-private");
#endif
	}

	void test_schema_identity_is_fail_closed_and_credential_free()
	{
		auto directory = temporary_directory{ };
		expect(directory.Private, "the recovery root becomes owner-private");
		auto store = adapters::sqlite::make_review_mutation_recovery_store(
			configuration(directory));
		expect(store.has_value(), "schema fixture opens");
		store->reset();
		const auto path = directory.Path / "state" / "v1"
			/ "review-mutation-recovery.sqlite3";
		::sqlite3* database = nullptr;
		expect(::sqlite3_open_v2(
				   path.string().c_str(),
				   &database,
				   SQLITE_OPEN_READWRITE,
				   nullptr)
				   == SQLITE_OK,
			   "schema inventory opens directly");
		auto statement = static_cast<::sqlite3_stmt*>(nullptr);
		expect(::sqlite3_prepare_v2(
				   database,
				   "PRAGMA table_info(recovery_attempt)",
				   -1,
				   &statement,
				   nullptr)
				   == SQLITE_OK,
			   "schema columns are inspectable");
		while (::sqlite3_step(statement) == SQLITE_ROW) {
			const auto* raw  = ::sqlite3_column_text(statement, 1);
			const auto  name = raw == nullptr
				? std::string{ }
				: std::string{ reinterpret_cast<const char*>(raw) };
			expect(name.find("credential") == std::string::npos
					   && name.find("token") == std::string::npos
					   && name.find("secret") == std::string::npos,
				   "recovery schema has no credential-bearing column");
		}
		static_cast<void>(::sqlite3_finalize(statement));
		expect(::sqlite3_exec(
				   database,
				   "PRAGMA user_version = 10",
				   nullptr,
				   nullptr,
				   nullptr)
				   == SQLITE_OK,
			   "future-version fixture is materialized");
		static_cast<void>(::sqlite3_close_v2(database));
		const auto refused = adapters::sqlite::make_review_mutation_recovery_store(
			configuration(directory));
		expect(!refused.has_value()
				   && refused.error()
					   == application::review_mutation_recovery_failure::integrity_failure,
			   "future recovery schema is refused without downgrade");
	}

	void test_version_one_migration_preserves_success_and_guards_unresolved()
	{
		auto directory = temporary_directory{ };
		expect(directory.Private, "the recovery root becomes owner-private");
		materialize_version_one_database(directory);
		auto migrated = adapters::sqlite::make_review_mutation_recovery_store(
			configuration(directory));
		expect(migrated.has_value(), "version-one recovery schema migrates forward");
		const auto unresolved = (*migrated)->load(std::string(64U, 'a'));
		const auto succeeded  = (*migrated)->load(std::string(64U, 'b'));
		expect(unresolved.has_value() && unresolved->has_value()
				   && !(**unresolved).BaselineExactCommentIds.has_value()
				   && (**unresolved).State
					   == application::review_mutation_recovery_state::unresolved,
			   "migrated unresolved rows are explicitly baseline-incomplete");
		expect(succeeded.has_value() && succeeded->has_value()
				   && (**succeeded).State
					   == application::review_mutation_recovery_state::succeeded
				   && (**succeeded).Receipt.has_value()
				   && (**succeeded).Receipt->ServerCommentId == "PRRC_fixture_old",
			   "migrated successful rows retain their exact receipt");
		const auto refused = (*migrated)->resolve(
			std::string(64U, 'a'),
			(**unresolved).RequestFingerprint,
			{ .ServerCommentId = "PRRC_fixture_new" });
		expect(!refused.has_value()
				   && refused.error()
					   == application::review_mutation_recovery_failure::conflict,
			   "baseline-incomplete migrated rows cannot be resolved");
		for (const char alias : { 'a', 'b' }) {
			auto candidate      = publication();
			candidate.LegacyKey = std::string(64U, alias);
			expect(!(*migrated)->advance_publication(std::nullopt, candidate), "migrated unresolved and succeeded aliases cannot admit another publication");
		}
		expect(user_version(database_path(directory)) == 9,
			   "version-one migration commits the current schema version");
	}

	void test_version_two_migration_preserves_anchored_rows()
	{
		temporary_directory directory;
		auto                anchored = adapters::sqlite::make_review_mutation_recovery_store(configuration(directory));
		expect(anchored.has_value(), "v2 fixture opens");
		const auto expected = record();
		expect((*anchored)->admit(expected).has_value(), "anchored row admitted before migration");
		anchored->reset();
		execute_sql(database_path(directory), "DROP TABLE off_hunk_fact; DROP TABLE publication_post; DROP TABLE submission_post; DROP TABLE submission_unknown; DROP TABLE staged_publication; DROP TABLE logical_publication; DROP TABLE submission_baseline; DROP TABLE submission_attempt; PRAGMA user_version = 2; UPDATE recovery_meta SET schema_format = 2;");
		auto sibling = adapters::sqlite::make_review_submission_recovery_store(configuration(directory));
		expect(sibling.has_value() && user_version(database_path(directory)) == 9, "submission factory migrates exact v2 database to the current version");
		anchored = adapters::sqlite::make_review_mutation_recovery_store(configuration(directory));
		expect(anchored.has_value(), "source-line factory opens the shared current schema");
		const auto loaded = (*anchored)->load(expected.IdempotencyKey);
		expect(loaded && *loaded && **loaded == expected, "v2 anchored data preserved through sibling migration");
	}

	void test_version_one_schema_drift_is_refused_without_migration()
	{
		auto directory = temporary_directory{ };
		expect(directory.Private, "the recovery root becomes owner-private");
		materialize_version_one_database(directory);
		execute_sql(
			database_path(directory),
			"CREATE TABLE unexpected(value INTEGER) STRICT;");
		const auto refused = adapters::sqlite::make_review_mutation_recovery_store(
			configuration(directory));
		expect(!refused.has_value()
				   && refused.error()
					   == application::review_mutation_recovery_failure::integrity_failure,
			   "version-one schema drift is refused before migration");
		expect(user_version(database_path(directory)) == 1,
			   "a refused version-one schema remains unmodified");
	}

	void test_baseline_capacity_and_integrity_fail_closed()
	{
		auto directory = temporary_directory{ };
		expect(directory.Private, "the recovery root becomes owner-private");
		auto store = adapters::sqlite::make_review_mutation_recovery_store(
			configuration(directory));
		expect(store.has_value(), "baseline integrity store opens");

		for (const auto& ids : {
				 std::vector<std::string>{ "b", "a" },
				 std::vector<std::string>{ "a", "a" },
				 std::vector<std::string>{ "" },
				 std::vector<std::string>{ std::string(257U, 'a') },
				 std::vector<std::string>{ std::string{ "a\n" } } }) {
			auto invalid                    = record();
			invalid.BaselineExactCommentIds = ids;
			const auto refused              = (*store)->admit(invalid);
			expect(!refused.has_value()
					   && refused.error()
						   == application::review_mutation_recovery_failure::conflict,
				   "unsorted or duplicate baseline IDs are refused before persistence");
		}
		auto oversized = record();
		oversized.BaselineExactCommentIds->clear();
		for (auto index = std::size_t{ }; index <= 100U; ++index) {
			oversized.BaselineExactCommentIds->push_back(
				"PRRC_" + std::to_string(1'000U + index));
		}
		const auto capacity = (*store)->admit(oversized);
		expect(!capacity.has_value()
				   && capacity.error()
					   == application::review_mutation_recovery_failure::conflict,
			   "more than 100 baseline identities are refused");

		const auto expected = record();
		expect((*store)->admit(expected).has_value(),
			   "integrity fixture persists a valid baseline");
		store->reset();
		execute_sql(
			database_path(directory),
			"UPDATE recovery_baseline SET baseline = CAST(substr(baseline,1,18) "
			"|| X'32' || substr(baseline,20) AS BLOB) WHERE idempotency_key = '"
				+ expected.IdempotencyKey + "';");
		auto substituted = adapters::sqlite::make_review_mutation_recovery_store(
			configuration(directory));
		expect(substituted.has_value(),
			   "valid-framing baseline substitution database opens");
		const auto substitutedLoad = (*substituted)->load(expected.IdempotencyKey);
		expect(!substitutedLoad.has_value()
				   && substitutedLoad.error()
					   == application::review_mutation_recovery_failure::integrity_failure,
			   "same-length valid-framing baseline substitution fails its SHA-256 binding");
		substituted->reset();

		for (const auto& [blob, digest] : {
				 std::pair{ std::string_view{ "000100036162" },
							std::string_view{ "71e97105ef78837004dde107f362ad2252ab420d0b6bf96ff9544ca5aa874c69" } },
				 std::pair{ std::string_view{ "0002000161000161" },
							std::string_view{ "fa3ef5d754da6fd4e44b39a21cf88b721af8bdfd8404b9c4f3198c64f3d684e0" } },
				 std::pair{ std::string_view{ "0002000162000161" },
							std::string_view{ "2c93fc9f31657beb46095f531ef1dbf86885d93c783de54d4a1ca5dbf938ee20" } } }) {
			execute_sql(
				database_path(directory),
				"UPDATE recovery_baseline SET baseline = X'" + std::string{ blob }
					+ "',baseline_digest = X'" + std::string{ digest }
					+ "' WHERE idempotency_key = '" + expected.IdempotencyKey + "';");
			auto reopened = adapters::sqlite::make_review_mutation_recovery_store(
				configuration(directory));
			expect(reopened.has_value(), "corrupt baseline database opens for typed read");
			const auto loaded = (*reopened)->load(expected.IdempotencyKey);
			expect(!loaded.has_value()
					   && loaded.error()
						   == application::review_mutation_recovery_failure::integrity_failure,
				   "malformed, duplicate, and out-of-order baseline blobs fail closed");
			reopened->reset();
		}
	}
} // namespace

namespace {
	/// [[BPR-2215]]. A review opens the mutation, off-hunk and submission
	/// journals, which share one file, from several threads at once. On
	/// Windows a review intermittently found its journal refused
	/// (invalid_permissions) in the full suite; every concurrent first open
	/// of a new journal must succeed.
	void test_concurrent_first_opens_of_one_journal()
	{
		for (auto round = 0; round < 40; ++round) {
			temporary_directory directory;
			expect(directory.Private, "concurrent opens: the root is owner-private");
			const auto config  = configuration(directory);
			auto       start   = std::atomic_bool{ false };
			auto       results = std::array<int, 3U>{ };
			auto       workers = std::vector<std::thread>{ };
			for (auto index = 0U; index < results.size(); ++index) {
				workers.emplace_back([&, index] {
					while (!start.load()) {
						std::this_thread::yield();
					}
					if (index == 0U) {
						const auto opened = adapters::sqlite::make_review_mutation_recovery_store(config);
						results[index]    = opened ? -1 : static_cast<int>(opened.error());
					} else if (index == 1U) {
						const auto opened = adapters::sqlite::make_off_hunk_fact_store(config);
						results[index]    = opened ? -1 : static_cast<int>(opened.error());
					} else {
						const auto opened = adapters::sqlite::make_review_submission_recovery_store(config);
						results[index]    = opened ? -1 : static_cast<int>(opened.error());
					}
				});
			}
			start = true;
			for (auto& worker : workers) {
				worker.join();
			}
			for (auto index = 0U; index < results.size(); ++index) {
				if (results[index] != -1) {
					std::cerr << "concurrent-journal-open: round " << round << " opener " << index << " failure " << results[index] << '\n';
				}
			}
			expect(std::ranges::all_of(results, [](const int aResult) { return aResult == -1; }), "every concurrent first open of one journal succeeds");
		}
	}

	/// [[BPR-2651]]. A journal already at this build's schema is opened by
	/// reading: no store's open commits a change to it. Each open used to
	/// restamp the version it had read, a write transaction and an fsync on
	/// every open, taken behind the journal's writers. SQLite's
	/// `PRAGMA data_version` moves on a connection only when another
	/// connection commits a change, so a connection held across the opens
	/// counts them.
	void test_reopening_a_current_journal_writes_nothing()
	{
		temporary_directory directory;
		const auto          config = configuration(directory);
		expect(adapters::sqlite::make_review_mutation_recovery_store(config).has_value(), "the first open establishes the journal and its scope");
		::sqlite3* watcher = nullptr;
		expect(::sqlite3_open_v2(database_path(directory).string().c_str(), &watcher, SQLITE_OPEN_READONLY, nullptr) == SQLITE_OK, "a watching connection opens the journal");
		const auto dataVersion = [watcher] {
			auto statement = static_cast<::sqlite3_stmt*>(nullptr);
			expect(::sqlite3_prepare_v2(watcher, "PRAGMA data_version", -1, &statement, nullptr) == SQLITE_OK && ::sqlite3_step(statement) == SQLITE_ROW, "the journal's data version reads");
			const auto version = ::sqlite3_column_int64(statement, 0);
			static_cast<void>(::sqlite3_finalize(statement));
			return version;
		};
		const auto established = dataVersion();
		{
			const auto profile    = adapters::sqlite::make_profile_off_hunk_fact_store(directory.Path);
			const auto facts      = adapters::sqlite::make_off_hunk_fact_store(config);
			const auto mutation   = adapters::sqlite::make_review_mutation_recovery_store(config);
			const auto submission = adapters::sqlite::make_review_submission_recovery_store(config);
			expect(profile.has_value() && facts.has_value() && mutation.has_value() && submission.has_value(), "every store reopens the current journal");
			expect(dataVersion() == established, "and none of the opens commits a change to it");
		}
		// The control: the same watcher does see a store's write.
		{
			const auto facts = adapters::sqlite::make_off_hunk_fact_store(config);
			// Built field by field: GCC 15 at -O3 reads the designated aggregate's host string as maybe uninitialised in its destructor.
			auto key                       = application::off_hunk_fact_key{ };
			key.Scope.Profile              = 2U;
			key.Scope.Host                 = "ghe.example.com";
			key.Scope.Account              = 21U;
			key.Scope.RepositoryDatabaseId = 7U;
			key.Operation                  = core::off_hunk_fact_operation::single_comment;
			key.ProfileRevision            = 4U;
			key.Product                    = core::github_server_product::github_enterprise_server;
			key.ServerVersion              = "3.20.8";
			key.ApiVersion                 = 20221128U;
			key.ClassifierRevision         = 2U;
			const auto fact                = application::off_hunk_fact{ .Observation = *core::learn_off_hunk_fact(core::off_hunk_answer::created, 1'000), .Repository = "octo-org/review-repository", .PullRequest = 125U, .Path = "src/review.cpp", .Line = 13U };
			expect(facts.has_value() && (*facts)->record(key, fact).has_value() && dataVersion() != established, "a recorded fact moves the journal's data version");
		}
		static_cast<void>(::sqlite3_close_v2(watcher));
	}
} // namespace

auto main() -> int
try {
	test_concurrent_first_opens_of_one_journal();
	test_reopening_a_current_journal_writes_nothing();
	test_logical_publication_transitions_and_restart();
	test_a_base_side_publication_keeps_its_side();
	test_a_placed_publication_keeps_its_remote_line();
	test_evidence_admission_and_legacy_conflicts();
	test_an_unresolvable_line_admission_survives_a_restart();
	test_version_three_keeps_both_journals();
	test_version_six_migration_keeps_the_source_line_journal();
	test_rejection_answers_and_version_seven_migration();
	test_learned_off_hunk_facts();
	test_logical_capacity_and_stale_compare_exchange();
	test_durable_unresolved_and_success_reopen();
	test_schema_identity_is_fail_closed_and_credential_free();
	test_version_one_migration_preserves_success_and_guards_unresolved();
	test_version_one_schema_drift_is_refused_without_migration();
	test_version_two_migration_preserves_anchored_rows();
	test_baseline_capacity_and_integrity_fail_closed();
	std::cout << "review-mutation-recovery-storage-tests:pass\n";
	return EXIT_SUCCESS;
} catch (...) {
	return bpr::tests::failing_exit();
}
