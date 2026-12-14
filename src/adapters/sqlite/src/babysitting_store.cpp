#include "bpr/adapters/sqlite/babysitting_store.hpp"

#include "bpr/core/feedback_disposition.hpp"
#include "sqlite_connection.hpp"
#include "storage_internal.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <sqlite3.h>
#include <string>
#include <utility>

namespace bpr::adapters::sqlite {
	namespace {
		/// 'BPBS'.
		constexpr std::int64_t ApplicationId = 0x42504253;
		/// RFC-BPR-0139 ([[BPR-2555]]): 2 adds the acts. A build that knows only
		/// 1 neither reads nor writes a store with them.
		/// RFC-BPR-0141 ([[BPR-2561]]): 3 adds preparation runs, Agent
		/// preparation and the budget. A build that knows only 2 neither reads
		/// nor writes a store with them.
		/// RFC-BPR-0144 ([[BPR-2567]]): 4 adds Ask again among the acts and the
		/// pressed log reasons. A build that knows only 3 neither reads nor
		/// writes a store with them.
		/// RFC-BPR-0140 ([[BPR-2559]]): 5 adds a pull request's role, its last
		/// update, the returning point and Babysit every pull request I
		/// review. A build that knows only 4 would leave those rows behind
		/// when it rewrites the store, so it neither reads nor writes it.
		/// RFC-BPR-0141 ([[BPR-2562]]): 6 adds each answered run's prepared
		/// answer. A build that knows only 5 would drop them when it rewrites
		/// the store, so it neither reads nor writes it.
		/// [[BPR-2563]]. Version 7 keeps the question's candidate and item
		/// revisions alongside its answer. Older writers cannot drop them.
		constexpr std::int64_t Version          = 7;
		constexpr std::int64_t last_kind        = static_cast<std::int64_t>(core::babysat_preparation_kind::was_addressed);
		constexpr std::int64_t last_preparation = static_cast<std::int64_t>(core::babysat_preparation_outcome::cancelled);

		// The largest stored value of each enumeration this build knows.
		constexpr std::int64_t last_conclusion    = static_cast<std::int64_t>(core::babysat_check_conclusion::did_not_finish);
		constexpr std::int64_t last_reason        = static_cast<std::int64_t>(core::babysat_reason::update_shown_as_new);
		constexpr std::int64_t last_role          = static_cast<std::int64_t>(core::babysat_role::reviewed);
		constexpr std::int64_t last_uninteresting = static_cast<std::int64_t>(core::uninteresting_reason::left_pull_request);
		constexpr std::int64_t last_rerun         = static_cast<std::int64_t>(core::babysat_rerun::any_failed);
		constexpr std::int64_t last_act_kind      = static_cast<std::int64_t>(core::babysat_act_kind::ask_again);
		constexpr std::int64_t last_outcome       = static_cast<std::int64_t>(core::babysat_act_outcome::lost);
		constexpr std::int64_t last_refusal       = static_cast<std::int64_t>(core::babysat_act_refusal::no_grant);
		constexpr std::int64_t last_end           = static_cast<std::int64_t>(core::babysat_end::lost_access);
		constexpr std::int64_t last_log_kind      = static_cast<std::int64_t>(core::babysat_log_kind::withdrawn);

		constexpr auto StoreFile = "babysitting.sqlite3";

		struct connection
		{
			detail::state_directory                               Directory;
			std::unique_ptr<sqlite3, decltype(&sqlite3_close_v2)> Database{ nullptr, sqlite3_close_v2 };
		};

		auto open(const std::filesystem::path& aRoot) -> std::unique_ptr<connection>
		{
			if (!detail::sqlite_runtime_ready()) {
				return { };
			}
			auto directory = detail::open_state_directory(aRoot);
			if (!directory) {
				return { };
			}
			auto handle = detail::open_private_store_database(*directory, StoreFile,
															  SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_NOMUTEX | SQLITE_OPEN_EXRESCODE | SQLITE_OPEN_NOFOLLOW);
			if (!handle) {
				return { };
			}
			auto  result = std::make_unique<connection>(connection{ std::move(*directory), { *handle, sqlite3_close_v2 } });
			auto* db     = result->Database.get();
			if (!detail::configure_connection(db)) {
				return { };
			}
			const auto identity = detail::scalar_integer(db, "PRAGMA application_id");
			if (!identity || (*identity != 0 && *identity != ApplicationId)) {
				return { };
			}
			if (!detail::execute(db, "PRAGMA application_id=1112556115")
				|| !detail::execute(db, "CREATE TABLE IF NOT EXISTS babysitting(singleton INTEGER PRIMARY KEY CHECK(singleton=1), version INTEGER NOT NULL, paused INTEGER NOT NULL, raise_ready INTEGER NOT NULL, raise_still_waiting INTEGER NOT NULL, wait_seconds INTEGER NOT NULL) STRICT")
				|| !detail::execute(db, "CREATE TABLE IF NOT EXISTS babysat(id INTEGER PRIMARY KEY, host TEXT NOT NULL, account TEXT NOT NULL, repository TEXT NOT NULL, number INTEGER NOT NULL,"
										" raise_ready INTEGER NOT NULL, raise_still_waiting INTEGER NOT NULL, wait_seconds INTEGER NOT NULL, started_at INTEGER NOT NULL, ended_at INTEGER, end_kind INTEGER,"
										" last_looked_at INTEGER, base TEXT NOT NULL, baseline INTEGER NOT NULL, head TEXT NOT NULL, round_last_at INTEGER, round_raised INTEGER NOT NULL,"
										" last_movement_at INTEGER, wait_decided_for INTEGER, last_read_at INTEGER, unreadable_since INTEGER, not_watched_raised INTEGER NOT NULL) STRICT")
				|| !detail::execute(db, "CREATE TABLE IF NOT EXISTS babysat_check(babysat INTEGER NOT NULL, ordinal INTEGER NOT NULL, name TEXT NOT NULL, required INTEGER, conclusion INTEGER NOT NULL, on_base INTEGER, PRIMARY KEY(babysat, ordinal)) STRICT, WITHOUT ROWID")
				|| !detail::execute(db, "CREATE TABLE IF NOT EXISTS babysat_condition(babysat INTEGER NOT NULL, ordinal INTEGER NOT NULL, reason INTEGER NOT NULL, subject TEXT NOT NULL, PRIMARY KEY(babysat, ordinal)) STRICT, WITHOUT ROWID")
				|| !detail::execute(db, "CREATE TABLE IF NOT EXISTS babysat_seen(babysat INTEGER NOT NULL, id TEXT NOT NULL, PRIMARY KEY(babysat, id)) STRICT, WITHOUT ROWID")
				|| !detail::execute(db, "CREATE TABLE IF NOT EXISTS babysat_log(babysat INTEGER NOT NULL, ordinal INTEGER NOT NULL, at INTEGER NOT NULL, kind INTEGER NOT NULL, reason INTEGER NOT NULL, text TEXT NOT NULL, PRIMARY KEY(babysat, ordinal)) STRICT, WITHOUT ROWID")
				// [[BPR-2553]]. Its own table, so a store written before it opens.
				|| !detail::execute(db, "CREATE TABLE IF NOT EXISTS babysat_title(babysat INTEGER PRIMARY KEY, title TEXT NOT NULL) STRICT")
				// RFC-BPR-0139 ([[BPR-2555]]). The acts turned on, and the acts made.
				|| !detail::execute(db, "CREATE TABLE IF NOT EXISTS babysat_grant(babysat INTEGER PRIMARY KEY, rerun INTEGER NOT NULL, merge_base INTEGER NOT NULL, merge_blocked INTEGER NOT NULL) STRICT")
				|| !detail::execute(db, "CREATE TABLE IF NOT EXISTS babysat_act(babysat INTEGER NOT NULL, ordinal INTEGER NOT NULL, kind INTEGER NOT NULL, head TEXT NOT NULL, subject TEXT NOT NULL,"
										" outcome INTEGER NOT NULL, why INTEGER NOT NULL, at INTEGER NOT NULL, PRIMARY KEY(babysat, ordinal)) STRICT, WITHOUT ROWID")
				// RFC-BPR-0140 ([[BPR-2559]]). Babysitting a pull request I
				// reviewed: its role, its last update and the setting.
				|| !detail::execute(db, "CREATE TABLE IF NOT EXISTS babysat_role(babysat INTEGER PRIMARY KEY, role INTEGER NOT NULL) STRICT")
				|| !detail::execute(db, "CREATE TABLE IF NOT EXISTS babysat_update(babysat INTEGER PRIMARY KEY, head TEXT NOT NULL, returning_head TEXT NOT NULL, classified INTEGER NOT NULL, changed INTEGER NOT NULL,"
										" interesting INTEGER NOT NULL, commits INTEGER NOT NULL, only_merged_base INTEGER NOT NULL, seen INTEGER NOT NULL, prior_seen TEXT NOT NULL, shown_as_new INTEGER NOT NULL) STRICT")
				|| !detail::execute(db, "CREATE TABLE IF NOT EXISTS babysat_update_file(babysat INTEGER NOT NULL, ordinal INTEGER NOT NULL, path TEXT NOT NULL, reason INTEGER NOT NULL,"
										" PRIMARY KEY(babysat, ordinal)) STRICT, WITHOUT ROWID")
				|| !detail::execute(db, "CREATE TABLE IF NOT EXISTS babysat_returning(babysat INTEGER PRIMARY KEY, head TEXT NOT NULL, base TEXT NOT NULL) STRICT")
				|| !detail::execute(db, "CREATE TABLE IF NOT EXISTS babysitting_setting(singleton INTEGER PRIMARY KEY CHECK(singleton=1), babysit_reviewed INTEGER NOT NULL) STRICT")
				// RFC-BPR-0141 ([[BPR-2561]]). Agent preparation per pull request,
				// the profile's preparation settings, and every preparation run.
				|| !detail::execute(db, "CREATE TABLE IF NOT EXISTS babysat_prepare(babysat INTEGER PRIMARY KEY, prepare INTEGER NOT NULL) STRICT")
				|| !detail::execute(db, "CREATE TABLE IF NOT EXISTS babysitting_preparation(singleton INTEGER PRIMARY KEY CHECK(singleton=1), prepare INTEGER NOT NULL, stated INTEGER NOT NULL, next INTEGER NOT NULL,"
										" per_pull_request INTEGER NOT NULL, per_profile INTEGER NOT NULL, window_seconds INTEGER NOT NULL, spend INTEGER NOT NULL, timeout_seconds INTEGER NOT NULL) STRICT")
				|| !detail::execute(db, "CREATE TABLE IF NOT EXISTS preparation_run(id INTEGER PRIMARY KEY, host TEXT NOT NULL, account TEXT NOT NULL, repository TEXT NOT NULL, number INTEGER NOT NULL,"
										" kind INTEGER NOT NULL, subject TEXT NOT NULL, head TEXT NOT NULL, agent TEXT NOT NULL, started_at INTEGER NOT NULL, ended_at INTEGER, outcome INTEGER NOT NULL,"
										" cost INTEGER, cause INTEGER, discarded INTEGER NOT NULL) STRICT")
				// RFC-BPR-0141 ([[BPR-2562]]). Its own table, so a store written before it opens.
				|| !detail::execute(db, "CREATE TABLE IF NOT EXISTS preparation_answer(run INTEGER PRIMARY KEY, answer TEXT NOT NULL) STRICT")
				|| !detail::execute(db, "CREATE TABLE IF NOT EXISTS preparation_feedback(run INTEGER NOT NULL, draft TEXT NOT NULL, candidate INTEGER NOT NULL, item TEXT NOT NULL, seen TEXT NOT NULL, PRIMARY KEY(run,item)) STRICT")) {
				return { };
			}
			return result;
		}

		auto optional_integer(sqlite3_stmt* aRow, const int aColumn) -> std::optional<std::int64_t>
		{
			return sqlite3_column_type(aRow, aColumn) == SQLITE_INTEGER ? std::optional<std::int64_t>{ sqlite3_column_int64(aRow, aColumn) } : std::nullopt;
		}

		auto integer(sqlite3_stmt* aRow, const int aColumn) -> std::int64_t
		{
			return optional_integer(aRow, aColumn).value_or(0);
		}

		auto text(sqlite3_stmt* aRow, const int aColumn) -> std::string
		{
			if (sqlite3_column_type(aRow, aColumn) != SQLITE_TEXT) {
				return { };
			}
			const auto* bytes = reinterpret_cast<const char*>(sqlite3_column_text(aRow, aColumn));
			return bytes == nullptr ? std::string{ } : std::string{ bytes, static_cast<std::size_t>(sqlite3_column_bytes(aRow, aColumn)) };
		}

		void bind_text(sqlite3_stmt* aRow, const int aIndex, const std::string& aValue)
		{
			sqlite3_bind_text(aRow, aIndex, aValue.data(), static_cast<int>(aValue.size()), SQLITE_TRANSIENT);
		}

		void bind_optional(sqlite3_stmt* aRow, const int aIndex, const std::optional<std::int64_t>& aValue)
		{
			if (aValue) {
				sqlite3_bind_int64(aRow, aIndex, *aValue);
			} else {
				sqlite3_bind_null(aRow, aIndex);
			}
		}

		auto in_range(const std::int64_t aValue, const std::int64_t aLast) -> bool
		{
			return aValue >= 0 && aValue <= aLast;
		}

		/// Reads every row of one child table for one babysat pull request.
		template <class Read>
		auto each(sqlite3* aDb, const char* aSql, const std::int64_t aId, Read aRead) -> bool
		{
			auto row = detail::prepare(aDb, aSql);
			if (!row) {
				return false;
			}
			sqlite3_bind_int64(row->Value, 1, aId);
			while (sqlite3_step(row->Value) == SQLITE_ROW) {
				aRead(row->Value);
			}
			return true;
		}
	} // namespace

	auto load_babysitting(const std::filesystem::path& aRoot) noexcept -> core::babysitting_state
	{
		try {
			if (detail::private_store_absent(aRoot, StoreFile)) {
				return { };
			}
			auto connection = open(aRoot);
			if (!connection) {
				return { };
			}
			auto* const db    = connection->Database.get();
			auto        state = core::babysitting_state{ };
			auto        head  = detail::prepare(db, "SELECT version,paused,raise_ready,raise_still_waiting,wait_seconds FROM babysitting WHERE singleton=1");
			if (!head) {
				return { };
			}
			if (sqlite3_step(head->Value) == SQLITE_ROW) {
				if (integer(head->Value, 0) > Version) {
					return { };
				}
				state.Paused                     = integer(head->Value, 1) != 0;
				state.Defaults.RaiseReady        = integer(head->Value, 2) != 0;
				state.Defaults.RaiseStillWaiting = integer(head->Value, 3) != 0;
				state.Defaults.WaitSeconds       = integer(head->Value, 4);
			}
			if (auto setting = detail::prepare(db, "SELECT babysit_reviewed FROM babysitting_setting WHERE singleton=1"); setting && sqlite3_step(setting->Value) == SQLITE_ROW) {
				state.BabysitReviewed = integer(setting->Value, 0) != 0;
			}
			auto rows = detail::prepare(db, "SELECT id,host,account,repository,number,raise_ready,raise_still_waiting,wait_seconds,started_at,ended_at,end_kind,last_looked_at,base,baseline,head,"
											"round_last_at,round_raised,last_movement_at,wait_decided_for,last_read_at,unreadable_since,not_watched_raised FROM babysat ORDER BY id");
			if (!rows) {
				return { };
			}
			while (sqlite3_step(rows->Value) == SQLITE_ROW) {
				auto* const row         = rows->Value;
				const auto  id          = integer(row, 0);
				auto        pullRequest = core::babysat_pull_request{ };
				pullRequest.Ref         = { .Host = text(row, 1), .Account = text(row, 2), .Repository = text(row, 3), .Number = integer(row, 4) };
				pullRequest.Options     = { .RaiseReady = integer(row, 5) != 0, .RaiseStillWaiting = integer(row, 6) != 0, .WaitSeconds = integer(row, 7) };
				pullRequest.StartedAt   = integer(row, 8);
				pullRequest.EndedAt     = optional_integer(row, 9);
				if (const auto end = optional_integer(row, 10)) {
					if (!in_range(*end, last_end)) {
						continue;
					}
					pullRequest.End = static_cast<core::babysat_end>(*end);
				}
				pullRequest.LastLookedAt = optional_integer(row, 11);
				pullRequest.Base         = text(row, 12);
				auto& memory             = pullRequest.Memory;
				memory.Baseline          = integer(row, 13) != 0;
				memory.Head              = text(row, 14);
				memory.RoundLastAt       = optional_integer(row, 15);
				memory.RoundRaised       = integer(row, 16) != 0;
				memory.LastMovementAt    = optional_integer(row, 17);
				memory.WaitDecidedFor    = optional_integer(row, 18);
				memory.LastReadAt        = optional_integer(row, 19);
				memory.UnreadableSince   = optional_integer(row, 20);
				memory.NotWatchedRaised  = integer(row, 21) != 0;
				auto       known         = true;
				const auto checks        = each(db, "SELECT name,required,conclusion,on_base FROM babysat_check WHERE babysat=?1 ORDER BY ordinal", id, [&](sqlite3_stmt* aRow) {
					const auto conclusion = integer(aRow, 2);
					const auto onBase     = optional_integer(aRow, 3);
					if (!in_range(conclusion, last_conclusion) || (onBase && !in_range(*onBase, last_conclusion))) {
						known = false;
						return;
					}
					const auto required = optional_integer(aRow, 1);
					memory.Checks.push_back({
						.Name       = text(aRow, 0),
						.Required   = required ? std::optional<bool>{ *required != 0 } : std::nullopt,
						.Conclusion = static_cast<core::babysat_check_conclusion>(conclusion),
						.OnBase     = onBase ? std::optional{ static_cast<core::babysat_check_conclusion>(*onBase) } : std::nullopt,
					});
				});
				const auto conditions    = each(db, "SELECT reason,subject FROM babysat_condition WHERE babysat=?1 ORDER BY ordinal", id, [&](sqlite3_stmt* aRow) {
					const auto reason = integer(aRow, 0);
					if (!in_range(reason, last_reason)) {
						known = false;
						return;
					}
					memory.Conditions.push_back({ .Reason = static_cast<core::babysat_reason>(reason), .Subject = text(aRow, 1) });
				});
				const auto seen          = each(db, "SELECT id FROM babysat_seen WHERE babysat=?1 ORDER BY id", id, [&](sqlite3_stmt* aRow) {
					memory.SeenActivity.push_back(text(aRow, 0));
				});
				const auto log           = each(db, "SELECT at,kind,reason,text FROM babysat_log WHERE babysat=?1 ORDER BY ordinal", id, [&](sqlite3_stmt* aRow) {
					const auto kind   = integer(aRow, 1);
					const auto reason = integer(aRow, 2);
					if (!in_range(kind, last_log_kind) || !in_range(reason, last_reason)) {
						return;
					}
					pullRequest.Log.push_back({ .At = integer(aRow, 0), .Kind = static_cast<core::babysat_log_kind>(kind), .Reason = static_cast<core::babysat_reason>(reason), .Text = text(aRow, 3) });
				});
				const auto title         = each(db, "SELECT title FROM babysat_title WHERE babysat=?1", id, [&](sqlite3_stmt* aRow) {
					pullRequest.Title = text(aRow, 0);
				});
				const auto grant         = each(db, "SELECT rerun,merge_base,merge_blocked FROM babysat_grant WHERE babysat=?1", id, [&](sqlite3_stmt* aRow) {
					const auto rerun = integer(aRow, 0);
					if (!in_range(rerun, last_rerun)) {
						known = false;
						return;
					}
					pullRequest.Options.Rerun     = static_cast<core::babysat_rerun>(rerun);
					pullRequest.Options.MergeBase = integer(aRow, 1) != 0;
					memory.MergeBlocked           = integer(aRow, 2) != 0;
				});
				const auto acts          = each(db, "SELECT kind,head,subject,outcome,why,at FROM babysat_act WHERE babysat=?1 ORDER BY ordinal", id, [&](sqlite3_stmt* aRow) {
					const auto kind    = integer(aRow, 0);
					const auto outcome = integer(aRow, 3);
					const auto why     = integer(aRow, 4);
					if (!in_range(kind, last_act_kind) || !in_range(outcome, last_outcome) || !in_range(why, last_refusal)) {
						known = false;
						return;
					}
					memory.Acts.push_back({ .Kind    = static_cast<core::babysat_act_kind>(kind),
											.Head    = text(aRow, 1),
											.Subject = text(aRow, 2),
											.Outcome = static_cast<core::babysat_act_outcome>(outcome),
											.Why     = static_cast<core::babysat_act_refusal>(why),
											.At      = integer(aRow, 5) });
				});
				const auto role          = each(db, "SELECT role FROM babysat_role WHERE babysat=?1", id, [&](sqlite3_stmt* aRow) {
					const auto value = integer(aRow, 0);
					if (!in_range(value, last_role)) {
						known = false;
						return;
					}
					pullRequest.Role = static_cast<core::babysat_role>(value);
				});
				const auto update        = each(db, "SELECT head,returning_head,classified,changed,interesting,commits,only_merged_base,seen,prior_seen,shown_as_new FROM babysat_update WHERE babysat=?1", id,
												[&](sqlite3_stmt* aRow) {
											 const auto count = [aRow](const int aColumn) { return static_cast<std::uint32_t>(std::clamp<std::int64_t>(integer(aRow, aColumn), 0, UINT32_MAX)); };
											 memory.Update    = core::babysat_update{ .Head           = text(aRow, 0),
																					  .Returning      = text(aRow, 1),
																					  .Classified     = integer(aRow, 2) != 0,
																					  .Changed        = count(3),
																					  .Interesting    = count(4),
																					  .Commits        = count(5),
																					  .OnlyMergedBase = integer(aRow, 6) != 0,
																					  .Seen           = integer(aRow, 7) != 0,
																					  .PriorSeen      = text(aRow, 8),
																					  .ShownAsNew     = integer(aRow, 9) != 0 };
												});
				const auto updateFiles   = each(db, "SELECT path,reason FROM babysat_update_file WHERE babysat=?1 ORDER BY ordinal", id, [&](sqlite3_stmt* aRow) {
					const auto reason = integer(aRow, 1);
					// A file of an update this build does not read is left out.
					if (!memory.Update) {
						return;
					}
					if (reason < 1 || reason > last_uninteresting) {
						known = false;
						return;
					}
					memory.Update->Uninteresting.push_back({ .Path = text(aRow, 0), .Reason = static_cast<core::uninteresting_reason>(reason) });
				});
				const auto returning     = each(db, "SELECT head,base FROM babysat_returning WHERE babysat=?1", id, [&](sqlite3_stmt* aRow) {
					pullRequest.ReturningHead = text(aRow, 0);
					pullRequest.ReturningBase = text(aRow, 1);
				});
				const auto prepare       = each(db, "SELECT prepare FROM babysat_prepare WHERE babysat=?1", id, [&](sqlite3_stmt* aRow) {
					pullRequest.Options.Prepare = integer(aRow, 0) != 0;
				});
				if (!checks || !conditions || !seen || !log || !title || !grant || !acts || !role || !update || !updateFiles || !returning || !prepare || !known) {
					continue;
				}
				if (pullRequest.Log.size() > core::maximum_babysat_log_entries) {
					pullRequest.Log.erase(pullRequest.Log.begin(), pullRequest.Log.end() - static_cast<std::ptrdiff_t>(core::maximum_babysat_log_entries));
				}
				state.PullRequests.push_back(std::move(pullRequest));
			}
			std::ranges::sort(state.PullRequests, { }, &core::babysat_pull_request::Ref);
			// RFC-BPR-0141 ([[BPR-2561]]).
			auto settings = detail::prepare(db, "SELECT prepare,stated,next,per_pull_request,per_profile,window_seconds,spend,timeout_seconds FROM babysitting_preparation WHERE singleton=1");
			if (!settings) {
				return { };
			}
			if (sqlite3_step(settings->Value) == SQLITE_ROW) {
				auto* const row             = settings->Value;
				state.Defaults.Prepare      = integer(row, 0) != 0;
				state.PreparationStated     = integer(row, 1) != 0;
				state.NextPreparation       = static_cast<std::uint64_t>(std::max<std::int64_t>(integer(row, 2), 1));
				state.Budget.PerPullRequest = static_cast<std::uint32_t>(std::clamp<std::int64_t>(integer(row, 3), 1, 1000));
				state.Budget.PerProfile     = static_cast<std::uint32_t>(std::clamp<std::int64_t>(integer(row, 4), 1, 1000));
				state.Budget.WindowSeconds  = std::max<std::int64_t>(integer(row, 5), 60);
				state.Budget.Spend          = static_cast<core::agent_cost>(std::max<std::int64_t>(integer(row, 6), 0));
				state.Budget.TimeoutSeconds = std::max<std::int64_t>(integer(row, 7), 30);
			}
			auto runs = detail::prepare(db, "SELECT id,host,account,repository,number,kind,subject,head,agent,started_at,ended_at,outcome,cost,cause,discarded FROM preparation_run ORDER BY id");
			if (!runs) {
				return { };
			}
			while (sqlite3_step(runs->Value) == SQLITE_ROW) {
				auto* const row     = runs->Value;
				const auto  kind    = integer(row, 5);
				const auto  outcome = integer(row, 11);
				if (!in_range(kind, last_kind) || !in_range(outcome, last_preparation)) {
					continue;
				}
				const auto cost = optional_integer(row, 12);
				state.Preparations.push_back({
					.Id        = static_cast<std::uint64_t>(integer(row, 0)),
					.Ref       = { .Host = text(row, 1), .Account = text(row, 2), .Repository = text(row, 3), .Number = integer(row, 4) },
					.Kind      = static_cast<core::babysat_preparation_kind>(kind),
					.Subject   = text(row, 6),
					.Head      = text(row, 7),
					.Agent     = text(row, 8),
					.StartedAt = integer(row, 9),
					.EndedAt   = optional_integer(row, 10),
					.Outcome   = static_cast<core::babysat_preparation_outcome>(outcome),
					.Cost      = cost && *cost >= 0 ? std::optional<core::agent_cost>{ static_cast<core::agent_cost>(*cost) } : std::nullopt,
					.Cause     = optional_integer(row, 13),
					.Discarded = integer(row, 14) != 0,
				});
				state.NextPreparation = std::max(state.NextPreparation, state.Preparations.back().Id + 1U);
			}
			auto answers = detail::prepare(db, "SELECT run,answer FROM preparation_answer ORDER BY run");
			if (!answers) {
				return { };
			}
			while (sqlite3_step(answers->Value) == SQLITE_ROW) {
				const auto id    = static_cast<std::uint64_t>(integer(answers->Value, 0));
				const auto found = std::ranges::find(state.Preparations, id, &core::babysat_preparation_run::Id);
				if (found != state.Preparations.end()) {
					auto answer   = text(answers->Value, 1);
					found->Answer = answer.size() <= core::maximum_babysat_prepared_answer_bytes ? std::move(answer) : std::string{ };
				}
			}
			auto feedback = detail::prepare(db, "SELECT run,draft,candidate,item,seen FROM preparation_feedback ORDER BY run,item");
			if (!feedback) {
				return { };
			}
			while (sqlite3_step(feedback->Value) == SQLITE_ROW) {
				const auto id    = static_cast<std::uint64_t>(integer(feedback->Value, 0));
				const auto found = std::ranges::find(state.Preparations, id, &core::babysat_preparation_run::Id);
				if (found == state.Preparations.end() || found->Kind != core::babysat_preparation_kind::evaluate_feedback || found->Answer.empty()) {
					continue;
				}
				const auto draft   = text(feedback->Value, 1);
				const auto ordinal = integer(feedback->Value, 2);
				if (!found->Feedback) {
					found->Feedback = core::babysat_prepared_feedback{ .Draft = draft, .Candidate = static_cast<std::uint64_t>(ordinal) };
				}
				auto& binding = *found->Feedback;
				auto  asked   = core::feedback_asked_item{ .Item = text(feedback->Value, 3), .Seen = text(feedback->Value, 4) };
				if (ordinal <= 0 || draft.empty() || draft.size() > core::maximum_feedback_identity_bytes || binding.Draft != draft || binding.Candidate != static_cast<std::uint64_t>(ordinal) || binding.Asked.size() >= core::maximum_feedback_dispositions || asked.Item.empty() || asked.Item.size() > core::maximum_feedback_identity_bytes || asked.Seen.size() > core::maximum_feedback_identity_bytes) {
					return { };
				}
				binding.Asked.push_back(std::move(asked));
			}
			return state;
		} catch (...) {
			return { };
		}
	}

	auto store_babysitting(const std::filesystem::path& aRoot, const core::babysitting_state& aState) noexcept -> bool
	{
		try {
			auto connection = open(aRoot);
			if (!connection) {
				return false;
			}
			auto* const db = connection->Database.get();
			if (!detail::execute(db, "BEGIN IMMEDIATE")) {
				return false;
			}
			const auto rollback = [db] {
				static_cast<void>(detail::execute(db, "ROLLBACK"));
				return false;
			};
			auto head = detail::prepare(db,
										"INSERT INTO babysitting VALUES(1,?1,?2,?3,?4,?5) ON CONFLICT(singleton) DO UPDATE SET "
										"version=excluded.version,paused=excluded.paused,raise_ready=excluded.raise_ready,raise_still_waiting=excluded.raise_still_waiting,wait_seconds=excluded.wait_seconds "
										"WHERE babysitting.version<=excluded.version");
			if (!head) {
				return rollback();
			}
			sqlite3_bind_int64(head->Value, 1, Version);
			sqlite3_bind_int64(head->Value, 2, aState.Paused ? 1 : 0);
			sqlite3_bind_int64(head->Value, 3, aState.Defaults.RaiseReady ? 1 : 0);
			sqlite3_bind_int64(head->Value, 4, aState.Defaults.RaiseStillWaiting ? 1 : 0);
			sqlite3_bind_int64(head->Value, 5, aState.Defaults.WaitSeconds);
			// A newer build's rows are left as they were.
			if (sqlite3_step(head->Value) != SQLITE_DONE || sqlite3_changes(db) != 1) {
				return rollback();
			}
			for (const auto* table : { "DELETE FROM babysat", "DELETE FROM babysat_check", "DELETE FROM babysat_condition", "DELETE FROM babysat_seen", "DELETE FROM babysat_log", "DELETE FROM babysat_title",
									   "DELETE FROM babysat_grant", "DELETE FROM babysat_act", "DELETE FROM babysat_role", "DELETE FROM babysat_update",
									   "DELETE FROM babysat_returning", "DELETE FROM babysat_update_file", "DELETE FROM babysat_prepare", "DELETE FROM preparation_run",
									   "DELETE FROM preparation_feedback", "DELETE FROM preparation_answer" }) {
				if (!detail::execute(db, table)) {
					return rollback();
				}
			}
			auto row        = detail::prepare(db, "INSERT INTO babysat VALUES(?1,?2,?3,?4,?5,?6,?7,?8,?9,?10,?11,?12,?13,?14,?15,?16,?17,?18,?19,?20,?21,?22)");
			auto check      = detail::prepare(db, "INSERT INTO babysat_check VALUES(?1,?2,?3,?4,?5,?6)");
			auto condition  = detail::prepare(db, "INSERT INTO babysat_condition VALUES(?1,?2,?3,?4)");
			auto seen       = detail::prepare(db, "INSERT OR IGNORE INTO babysat_seen VALUES(?1,?2)");
			auto log        = detail::prepare(db, "INSERT INTO babysat_log VALUES(?1,?2,?3,?4,?5,?6)");
			auto title      = detail::prepare(db, "INSERT INTO babysat_title VALUES(?1,?2)");
			auto grant      = detail::prepare(db, "INSERT INTO babysat_grant VALUES(?1,?2,?3,?4)");
			auto act        = detail::prepare(db, "INSERT INTO babysat_act VALUES(?1,?2,?3,?4,?5,?6,?7,?8)");
			auto role       = detail::prepare(db, "INSERT INTO babysat_role VALUES(?1,?2)");
			auto update     = detail::prepare(db, "INSERT INTO babysat_update VALUES(?1,?2,?3,?4,?5,?6,?7,?8,?9,?10,?11)");
			auto returning  = detail::prepare(db, "INSERT INTO babysat_returning VALUES(?1,?2,?3)");
			auto updateFile = detail::prepare(db, "INSERT INTO babysat_update_file VALUES(?1,?2,?3,?4)");
			auto prepare    = detail::prepare(db, "INSERT INTO babysat_prepare VALUES(?1,?2)");
			auto setting    = detail::prepare(db, "INSERT INTO babysitting_setting VALUES(1,?1) ON CONFLICT(singleton) DO UPDATE SET babysit_reviewed=excluded.babysit_reviewed");
			if (!row || !check || !condition || !seen || !log || !title || !grant || !act || !role || !update || !returning || !updateFile || !prepare || !setting) {
				return rollback();
			}
			sqlite3_bind_int64(setting->Value, 1, aState.BabysitReviewed ? 1 : 0);
			if (sqlite3_step(setting->Value) != SQLITE_DONE) {
				return rollback();
			}
			auto id = std::int64_t{ 0 };
			for (const auto& pullRequest : aState.PullRequests) {
				++id;
				const auto& memory = pullRequest.Memory;
				auto* const insert = row->Value;
				sqlite3_reset(insert);
				sqlite3_bind_int64(insert, 1, id);
				bind_text(insert, 2, pullRequest.Ref.Host);
				bind_text(insert, 3, pullRequest.Ref.Account);
				bind_text(insert, 4, pullRequest.Ref.Repository);
				sqlite3_bind_int64(insert, 5, pullRequest.Ref.Number);
				sqlite3_bind_int64(insert, 6, pullRequest.Options.RaiseReady ? 1 : 0);
				sqlite3_bind_int64(insert, 7, pullRequest.Options.RaiseStillWaiting ? 1 : 0);
				sqlite3_bind_int64(insert, 8, pullRequest.Options.WaitSeconds);
				sqlite3_bind_int64(insert, 9, pullRequest.StartedAt);
				bind_optional(insert, 10, pullRequest.EndedAt);
				bind_optional(insert, 11, pullRequest.End ? std::optional<std::int64_t>{ static_cast<std::int64_t>(*pullRequest.End) } : std::nullopt);
				bind_optional(insert, 12, pullRequest.LastLookedAt);
				bind_text(insert, 13, pullRequest.Base);
				sqlite3_bind_int64(insert, 14, memory.Baseline ? 1 : 0);
				bind_text(insert, 15, memory.Head);
				bind_optional(insert, 16, memory.RoundLastAt);
				sqlite3_bind_int64(insert, 17, memory.RoundRaised ? 1 : 0);
				bind_optional(insert, 18, memory.LastMovementAt);
				bind_optional(insert, 19, memory.WaitDecidedFor);
				bind_optional(insert, 20, memory.LastReadAt);
				bind_optional(insert, 21, memory.UnreadableSince);
				sqlite3_bind_int64(insert, 22, memory.NotWatchedRaised ? 1 : 0);
				if (sqlite3_step(insert) != SQLITE_DONE) {
					return rollback();
				}
				auto ordinal = std::int64_t{ 0 };
				for (const auto& item : memory.Checks) {
					auto* const value = check->Value;
					sqlite3_reset(value);
					sqlite3_bind_int64(value, 1, id);
					sqlite3_bind_int64(value, 2, ordinal++);
					bind_text(value, 3, item.Name);
					bind_optional(value, 4, item.Required ? std::optional<std::int64_t>{ *item.Required ? 1 : 0 } : std::nullopt);
					sqlite3_bind_int64(value, 5, static_cast<std::int64_t>(item.Conclusion));
					bind_optional(value, 6, item.OnBase ? std::optional<std::int64_t>{ static_cast<std::int64_t>(*item.OnBase) } : std::nullopt);
					if (sqlite3_step(value) != SQLITE_DONE) {
						return rollback();
					}
				}
				ordinal = 0;
				for (const auto& item : memory.Conditions) {
					auto* const value = condition->Value;
					sqlite3_reset(value);
					sqlite3_bind_int64(value, 1, id);
					sqlite3_bind_int64(value, 2, ordinal++);
					sqlite3_bind_int64(value, 3, static_cast<std::int64_t>(item.Reason));
					bind_text(value, 4, item.Subject);
					if (sqlite3_step(value) != SQLITE_DONE) {
						return rollback();
					}
				}
				for (const auto& item : memory.SeenActivity) {
					auto* const value = seen->Value;
					sqlite3_reset(value);
					sqlite3_bind_int64(value, 1, id);
					bind_text(value, 2, item);
					if (sqlite3_step(value) != SQLITE_DONE) {
						return rollback();
					}
				}
				ordinal = 0;
				for (const auto& item : pullRequest.Log) {
					auto* const value = log->Value;
					sqlite3_reset(value);
					sqlite3_bind_int64(value, 1, id);
					sqlite3_bind_int64(value, 2, ordinal++);
					sqlite3_bind_int64(value, 3, item.At);
					sqlite3_bind_int64(value, 4, static_cast<std::int64_t>(item.Kind));
					sqlite3_bind_int64(value, 5, static_cast<std::int64_t>(item.Reason));
					bind_text(value, 6, item.Text);
					if (sqlite3_step(value) != SQLITE_DONE) {
						return rollback();
					}
				}
				if (!pullRequest.Title.empty()) {
					auto* const value = title->Value;
					sqlite3_reset(value);
					sqlite3_bind_int64(value, 1, id);
					bind_text(value, 2, pullRequest.Title);
					if (sqlite3_step(value) != SQLITE_DONE) {
						return rollback();
					}
				}
				{
					auto* const value = grant->Value;
					sqlite3_reset(value);
					sqlite3_bind_int64(value, 1, id);
					sqlite3_bind_int64(value, 2, static_cast<std::int64_t>(pullRequest.Options.Rerun));
					sqlite3_bind_int64(value, 3, pullRequest.Options.MergeBase ? 1 : 0);
					sqlite3_bind_int64(value, 4, memory.MergeBlocked ? 1 : 0);
					if (sqlite3_step(value) != SQLITE_DONE) {
						return rollback();
					}
				}
				{
					auto* const value = role->Value;
					sqlite3_reset(value);
					sqlite3_bind_int64(value, 1, id);
					sqlite3_bind_int64(value, 2, static_cast<std::int64_t>(pullRequest.Role));
					if (sqlite3_step(value) != SQLITE_DONE) {
						return rollback();
					}
				}
				if (memory.Update) {
					const auto& item  = *memory.Update;
					auto* const value = update->Value;
					sqlite3_reset(value);
					sqlite3_bind_int64(value, 1, id);
					bind_text(value, 2, item.Head);
					bind_text(value, 3, item.Returning);
					sqlite3_bind_int64(value, 4, item.Classified ? 1 : 0);
					sqlite3_bind_int64(value, 5, item.Changed);
					sqlite3_bind_int64(value, 6, item.Interesting);
					sqlite3_bind_int64(value, 7, item.Commits);
					sqlite3_bind_int64(value, 8, item.OnlyMergedBase ? 1 : 0);
					sqlite3_bind_int64(value, 9, item.Seen ? 1 : 0);
					bind_text(value, 10, item.PriorSeen);
					sqlite3_bind_int64(value, 11, item.ShownAsNew ? 1 : 0);
					if (sqlite3_step(value) != SQLITE_DONE) {
						return rollback();
					}
					auto fileOrdinal = std::int64_t{ 0 };
					for (const auto& file : item.Uninteresting) {
						auto* const entry = updateFile->Value;
						sqlite3_reset(entry);
						sqlite3_bind_int64(entry, 1, id);
						sqlite3_bind_int64(entry, 2, fileOrdinal++);
						bind_text(entry, 3, file.Path);
						sqlite3_bind_int64(entry, 4, static_cast<std::int64_t>(file.Reason));
						if (sqlite3_step(entry) != SQLITE_DONE) {
							return rollback();
						}
					}
				}
				if (!pullRequest.ReturningHead.empty()) {
					auto* const value = returning->Value;
					sqlite3_reset(value);
					sqlite3_bind_int64(value, 1, id);
					bind_text(value, 2, pullRequest.ReturningHead);
					bind_text(value, 3, pullRequest.ReturningBase);
					if (sqlite3_step(value) != SQLITE_DONE) {
						return rollback();
					}
				}
				{
					auto* const value = prepare->Value;
					sqlite3_reset(value);
					sqlite3_bind_int64(value, 1, id);
					sqlite3_bind_int64(value, 2, pullRequest.Options.Prepare ? 1 : 0);
					if (sqlite3_step(value) != SQLITE_DONE) {
						return rollback();
					}
				}
				ordinal = 0;
				for (const auto& item : memory.Acts) {
					auto* const value = act->Value;
					sqlite3_reset(value);
					sqlite3_bind_int64(value, 1, id);
					sqlite3_bind_int64(value, 2, ordinal++);
					sqlite3_bind_int64(value, 3, static_cast<std::int64_t>(item.Kind));
					bind_text(value, 4, item.Head);
					bind_text(value, 5, item.Subject);
					sqlite3_bind_int64(value, 6, static_cast<std::int64_t>(item.Outcome));
					sqlite3_bind_int64(value, 7, static_cast<std::int64_t>(item.Why));
					sqlite3_bind_int64(value, 8, item.At);
					if (sqlite3_step(value) != SQLITE_DONE) {
						return rollback();
					}
				}
			}
			// RFC-BPR-0141 ([[BPR-2561]]).
			auto settings = detail::prepare(db, "INSERT OR REPLACE INTO babysitting_preparation VALUES(1,?1,?2,?3,?4,?5,?6,?7,?8)");
			auto run      = detail::prepare(db, "INSERT INTO preparation_run VALUES(?1,?2,?3,?4,?5,?6,?7,?8,?9,?10,?11,?12,?13,?14,?15)");
			auto answer   = detail::prepare(db, "INSERT INTO preparation_answer VALUES(?1,?2)");
			auto feedback = detail::prepare(db, "INSERT INTO preparation_feedback VALUES(?1,?2,?3,?4,?5)");
			if (!settings || !run || !answer || !feedback) {
				return rollback();
			}
			const auto& budget = aState.Budget;
			sqlite3_bind_int64(settings->Value, 1, aState.Defaults.Prepare ? 1 : 0);
			sqlite3_bind_int64(settings->Value, 2, aState.PreparationStated ? 1 : 0);
			sqlite3_bind_int64(settings->Value, 3, static_cast<std::int64_t>(std::min<std::uint64_t>(aState.NextPreparation, static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))));
			sqlite3_bind_int64(settings->Value, 4, budget.PerPullRequest);
			sqlite3_bind_int64(settings->Value, 5, budget.PerProfile);
			sqlite3_bind_int64(settings->Value, 6, budget.WindowSeconds);
			sqlite3_bind_int64(settings->Value, 7, static_cast<std::int64_t>(std::min<core::agent_cost>(budget.Spend, core::maximum_agent_cost)));
			sqlite3_bind_int64(settings->Value, 8, budget.TimeoutSeconds);
			if (sqlite3_step(settings->Value) != SQLITE_DONE) {
				return rollback();
			}
			for (const auto& item : aState.Preparations) {
				auto* const value = run->Value;
				sqlite3_reset(value);
				sqlite3_bind_int64(value, 1, static_cast<std::int64_t>(std::min<std::uint64_t>(item.Id, static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))));
				bind_text(value, 2, item.Ref.Host);
				bind_text(value, 3, item.Ref.Account);
				bind_text(value, 4, item.Ref.Repository);
				sqlite3_bind_int64(value, 5, item.Ref.Number);
				sqlite3_bind_int64(value, 6, static_cast<std::int64_t>(item.Kind));
				bind_text(value, 7, item.Subject);
				bind_text(value, 8, item.Head);
				bind_text(value, 9, item.Agent);
				sqlite3_bind_int64(value, 10, item.StartedAt);
				bind_optional(value, 11, item.EndedAt);
				sqlite3_bind_int64(value, 12, static_cast<std::int64_t>(item.Outcome));
				bind_optional(value, 13, item.Cost ? std::optional<std::int64_t>{ static_cast<std::int64_t>(std::min<core::agent_cost>(*item.Cost, core::maximum_agent_cost)) } : std::nullopt);
				bind_optional(value, 14, item.Cause);
				sqlite3_bind_int64(value, 15, item.Discarded ? 1 : 0);
				if (sqlite3_step(value) != SQLITE_DONE) {
					return rollback();
				}
				if (!item.Answer.empty()) {
					sqlite3_reset(answer->Value);
					sqlite3_bind_int64(answer->Value, 1, static_cast<std::int64_t>(std::min<std::uint64_t>(item.Id, static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max()))));
					bind_text(answer->Value, 2, item.Answer);
					if (item.Feedback) {
						for (const auto& asked : item.Feedback->Asked) {
							sqlite3_reset(feedback->Value);
							sqlite3_bind_int64(feedback->Value, 1, static_cast<std::int64_t>(item.Id));
							bind_text(feedback->Value, 2, item.Feedback->Draft);
							sqlite3_bind_int64(feedback->Value, 3, static_cast<std::int64_t>(item.Feedback->Candidate));
							bind_text(feedback->Value, 4, asked.Item);
							bind_text(feedback->Value, 5, asked.Seen);
							if (sqlite3_step(feedback->Value) != SQLITE_DONE) {
								return rollback();
							}
						}
					}
					if (sqlite3_step(answer->Value) != SQLITE_DONE) {
						return rollback();
					}
				}
			}
			return detail::execute(db, "COMMIT").has_value() || rollback();
		} catch (...) {
			return false;
		}
	}
}
