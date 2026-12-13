// RFC-BPR-0138 ([[BPR-2552]]). `babysitting.sqlite3`: babysat pull requests,
// what is remembered about each, their logs, Pause and the defaults
// round-trip through a relaunch; a row this build cannot read is left out,
// and a newer build's rows are left for it.
#include "../support/test_expectation.hpp"
#include "bpr/adapters/sqlite/babysitting_store.hpp"
#include "scratch_root.hpp"

#include <sqlite3.h>

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>

namespace {
	using namespace bpr;
	using tests::expect;

	void tamper(const std::filesystem::path& aRoot, const std::string_view aSql)
	{
		sqlite3*   raw    = nullptr;
		const auto path   = (aRoot / "state/v1/babysitting.sqlite3").string();
		const auto opened = sqlite3_open_v2(path.c_str(), &raw, SQLITE_OPEN_READWRITE, nullptr);
		auto       db     = std::unique_ptr<sqlite3, decltype(&sqlite3_close_v2)>{ raw, sqlite3_close_v2 };
		expect(opened == SQLITE_OK, "the store file opens for tampering");
		expect(sqlite3_exec(db.get(), std::string{ aSql }.c_str(), nullptr, nullptr, nullptr) == SQLITE_OK, "the tampering statement runs");
	}

	auto state() -> core::babysitting_state
	{
		auto value     = core::babysitting_state{ };
		value.Paused   = true;
		value.Defaults = { .RaiseReady = false, .RaiseStillWaiting = true, .WaitSeconds = 86'400 };
		auto first     = core::babysat_pull_request{ };
		first.Ref      = { .Host = "github.com", .Account = "me", .Repository = "octo/gears", .Number = 7 };
		// RFC-BPR-0139 ([[BPR-2555]]): the acts turned on and the acts made round-trip.
		first.Options           = { .RaiseReady = true, .RaiseStillWaiting = false, .WaitSeconds = 3'600, .Rerun = core::babysat_rerun::did_not_finish, .MergeBase = true };
		first.StartedAt         = 1'800'000'000;
		first.LastLookedAt      = 1'800'000'500;
		first.Base              = "main";
		first.Title             = "Fix the cache key on Windows";
		auto& memory            = first.Memory;
		memory.Baseline         = true;
		memory.Head             = "aaaaaaa1111111111111111111111111111111111";
		memory.Checks           = { { .Name = "build-linux", .Required = true, .Conclusion = core::babysat_check_conclusion::failed, .OnBase = core::babysat_check_conclusion::failed },
									{ .Name = "lint", .Required = std::nullopt, .Conclusion = core::babysat_check_conclusion::passed, .OnBase = std::nullopt } };
		memory.Conditions       = { { .Reason = core::babysat_reason::failing, .Subject = "build-linux" }, { .Reason = core::babysat_reason::returned, .Subject = { } } };
		memory.SeenActivity     = { "PRR_1", "RC_2" };
		memory.RoundLastAt      = 1'800'000'100;
		memory.RoundRaised      = true;
		memory.LastMovementAt   = 1'800'000'050;
		memory.WaitDecidedFor   = 1'800'000'050;
		memory.LastReadAt       = 1'800'000'600;
		memory.UnreadableSince  = std::nullopt;
		memory.NotWatchedRaised = false;
		memory.Acts             = { { .Kind = core::babysat_act_kind::rerun_check, .Head = memory.Head, .Subject = "build-linux", .Outcome = core::babysat_act_outcome::sent, .At = 1'800'000'610 },
									{ .Kind    = core::babysat_act_kind::merge_base,
									  .Head    = memory.Head,
									  .Subject = "bbbbbbb1111111111111111111111111111111111",
									  .Outcome = core::babysat_act_outcome::refused,
									  .Why     = core::babysat_act_refusal::head_moved,
									  .At      = 1'800'000'620 },
									// RFC-BPR-0144 ([[BPR-2567]]): a pressed Ask again.
									{ .Kind = core::babysat_act_kind::ask_again, .Head = memory.Head, .Subject = "bob,carol", .Outcome = core::babysat_act_outcome::lost, .At = 1'800'000'630 } };
		memory.MergeBlocked     = true;
		first.Log               = { { .At = 1'800'000'000, .Kind = core::babysat_log_kind::lifecycle, .Reason = core::babysat_reason::started, .Text = "Babysitting started" },
									{ .At = 1'800'000'600, .Kind = core::babysat_log_kind::raise, .Reason = core::babysat_reason::failing, .Text = "Failing: build-linux" },
									{ .At = 1'800'000'630, .Kind = core::babysat_log_kind::quiet, .Reason = core::babysat_reason::pressed, .Text = "You pressed Ask again: bob and carol" },
									{ .At = 1'800'000'640, .Kind = core::babysat_log_kind::quiet, .Reason = core::babysat_reason::press_not_sent, .Text = "Ask again: bob and carol not sent: it was done once already" } };
		auto ended              = core::babysat_pull_request{ };
		ended.Ref               = { .Host = "github.com", .Account = "me", .Repository = "octo/widgets", .Number = 12 };
		ended.StartedAt         = 1'799'000'000;
		ended.EndedAt           = 1'799'500'000;
		ended.End               = core::babysat_end::merged;
		ended.Log               = { { .At = 1'799'500'000, .Kind = core::babysat_log_kind::lifecycle, .Reason = core::babysat_reason::merged, .Text = "Merged; babysitting ended" } };
		// RFC-BPR-0140 ([[BPR-2559]]): a reviewed pull request, its last update
		// and the setting round-trip.
		auto reviewed          = core::babysat_pull_request{ };
		reviewed.Ref           = { .Host = "github.com", .Account = "me", .Repository = "octo/gears", .Number = 9 };
		reviewed.Role          = core::babysat_role::reviewed;
		reviewed.StartedAt     = 1'800'000'000;
		reviewed.Base          = "main";
		reviewed.Memory.Update = core::babysat_update{ .Head           = "ccccccc3333333333333333333333333333333333",
													   .Returning      = "bbbbbbb2222222222222222222222222222222222",
													   .Classified     = true,
													   .Changed        = 11U,
													   .Interesting    = 0U,
													   .Commits        = 3U,
													   .OnlyMergedBase = true,
													   .Seen           = true,
													   .PriorSeen      = "",
													   .ShownAsNew     = false,
													   .Uninteresting  = { { .Path = "lib/a.cpp", .Reason = core::uninteresting_reason::same_shown_change },
																		   { .Path = "lib/gen.pb.cc", .Reason = core::uninteresting_reason::generated } } };
		reviewed.ReturningHead = "bbbbbbb2222222222222222222222222222222222";
		reviewed.ReturningBase = "aaaaaaa1111111111111111111111111111111111";
		value.BabysitReviewed  = true;
		value.PullRequests     = { first, reviewed, ended };
		// RFC-BPR-0141 ([[BPR-2561]]): Agent preparation, its default, the
		// budget, the statement said once and every run round-trip.
		value.Defaults.Prepare                     = false;
		value.PullRequests.front().Options.Prepare = false;
		value.PreparationStated                    = true;
		value.Budget                               = { .PerPullRequest = 4U, .PerProfile = 12U, .WindowSeconds = 43'200, .Spend = 2'500'000'000ULL, .TimeoutSeconds = 240 };
		value.NextPreparation                      = 3U;
		auto answered                              = core::babysat_preparation_run{ };
		answered.Id                                = 1U;
		answered.Ref                               = first.Ref;
		answered.Kind                              = core::babysat_preparation_kind::check_failure;
		answered.Subject                           = "build-linux";
		answered.Head                              = memory.Head;
		answered.Agent                             = "Claude Code";
		answered.StartedAt                         = 1'800'000'601;
		answered.EndedAt                           = 1'800'000'640;
		answered.Outcome                           = core::babysat_preparation_outcome::answered;
		answered.Cost                              = core::agent_cost{ 123'456'789ULL };
		answered.Cause                             = 1'800'000'600;
		answered.Discarded                         = true;
		answered.Answer                            = "**Unrelated.** The failure is in a test this change does not touch.";
		auto running                               = core::babysat_preparation_run{ };
		running.Id                                 = 2U;
		running.Ref                                = first.Ref;
		running.Kind                               = core::babysat_preparation_kind::what_changed;
		running.Subject                            = "update";
		running.Head                               = memory.Head;
		running.Agent                              = "Codex";
		running.StartedAt                          = 1'800'000'650;
		value.Preparations                         = { answered, running };
		return value;
	}
} // namespace

int main()
try {
	tests::sqlite_contract::scratch_root scratch{ "babysitting" };
	const auto&                          root = scratch.path();

	expect(adapters::sqlite::load_babysitting(root) == core::babysitting_state{ }, "a profile with no store babysits nothing");
	expect(!std::filesystem::exists(root / "state/v1/babysitting.sqlite3"), "a first read does not create a database just to return defaults");
	const auto value = state();
	expect(adapters::sqlite::store_babysitting(root, value), "the state is written");
	expect(std::filesystem::exists(root / "state/v1/babysitting.sqlite3"), "into its own file under state/v1");
	expect(adapters::sqlite::load_babysitting(root) == value, "a relaunch reads it back whole: refs, options, memory, log, Pause and defaults");

	auto  prepared = value;
	auto& run      = prepared.Preparations.front();
	run.Kind       = core::babysat_preparation_kind::evaluate_feedback;
	run.Feedback   = core::babysat_prepared_feedback{ .Draft = "draft-four", .Candidate = 3U, .Asked = { { "a", "revision 1" }, { "b", "revision 2" } } };
	expect(adapters::sqlite::store_babysitting(root, prepared) && adapters::sqlite::load_babysitting(root) == prepared, "a prepared evaluation keeps its original candidate and item revisions");
	tamper(root, "DROP TABLE preparation_feedback");
	tamper(root, "UPDATE babysitting SET version=6");
	run.Feedback.reset();
	expect(adapters::sqlite::load_babysitting(root) == prepared, "a version six answer cannot manufacture a feedback binding");
	expect(adapters::sqlite::store_babysitting(root, value), "restore original runs");
	tamper(root, "DROP TABLE preparation_answer");
	auto unanswered = value;
	unanswered.Preparations.front().Answer.clear();
	expect(adapters::sqlite::load_babysitting(root) == unanswered, "a store written before prepared answers opens with none kept");
	expect(adapters::sqlite::store_babysitting(root, value) && adapters::sqlite::load_babysitting(root) == value, "a prepared answer is kept across a relaunch");

	tamper(root, "DELETE FROM babysat_prepare; DELETE FROM babysitting_preparation; DELETE FROM preparation_run");
	const auto earlier = adapters::sqlite::load_babysitting(root);
	expect(earlier.PullRequests.size() == 3U && earlier.PullRequests.front().Options.Prepare && earlier.Defaults.Prepare && earlier.Preparations.empty()
			   && earlier.Budget == core::babysat_preparation_budget{ },
		   "a store written before preparation reads with it on and the proposed budget");
	expect(adapters::sqlite::store_babysitting(root, value), "it is written again whole");

	auto fewer = value;
	fewer.PullRequests.pop_back();
	fewer.Paused = false;
	expect(adapters::sqlite::store_babysitting(root, fewer) && adapters::sqlite::load_babysitting(root) == fewer, "a write replaces the whole state");

	auto legacy = value;
	expect(adapters::sqlite::store_babysitting(root, legacy), "the reviewed state is written");
	tamper(root, "DROP TABLE babysat_role; DROP TABLE babysat_update; DROP TABLE babysat_returning; DROP TABLE babysitting_setting");
	const auto older = adapters::sqlite::load_babysitting(root);
	expect(older.PullRequests.size() == 3U && older.PullRequests[1].Role == core::babysat_role::authored && !older.PullRequests[1].Memory.Update && older.PullRequests[1].ReturningHead.empty() && !older.BabysitReviewed,
		   "a store written before RFC-BPR-0140 opens: every pull request authored, no update, the setting off");
	expect(adapters::sqlite::store_babysitting(root, fewer), "it is written again");
	tamper(root, "UPDATE babysat_role SET role=9");
	expect(adapters::sqlite::load_babysitting(root).PullRequests.empty(), "a role this build does not know is left out");
	expect(adapters::sqlite::store_babysitting(root, fewer), "and again");

	tamper(root, "UPDATE babysat_check SET conclusion=99 WHERE name='lint'");
	const auto tampered = adapters::sqlite::load_babysitting(root);
	expect(tampered.PullRequests.size() == 1U && tampered.PullRequests.front().Ref.Number == 9, "a pull request whose memory holds a value this build does not know is left out");

	expect(adapters::sqlite::store_babysitting(root, value), "it is written again");
	tamper(root, "UPDATE babysitting SET version=8");
	expect(adapters::sqlite::load_babysitting(root) == core::babysitting_state{ }, "a newer build's store reads as none babysat");
	expect(!adapters::sqlite::store_babysitting(root, value), "and is not overwritten");

	std::cout << "babysitting-store:pass\n";
	return EXIT_SUCCESS;
} catch (...) {
	std::cerr << "FAILED: unexpected exception\n";
	return EXIT_FAILURE;
}
