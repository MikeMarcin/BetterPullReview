/// \file
/// \brief RFC-BPR-0138 ([[BPR-2551]]). Babysitting's state and its
/// quiet-or-raise decision without Qt, a clock or a provider: one test per
/// row of the RFC's table, the precedence between rows, rounds, the wait,
/// the unreadable stretch, catch-up, the end, and the better facts a babysat
/// row's next move is decided from.

#include "bpr/core/babysitting.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr;
	using core::babysat_check_conclusion;
	using core::babysat_decision;
	using core::babysat_reason;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	constexpr std::int64_t start = 1'800'000'000;

	auto check(std::string aName, const babysat_check_conclusion aConclusion, const std::optional<bool> aRequired = true,
			   const std::optional<babysat_check_conclusion> aOnBase = std::nullopt) -> core::babysat_check
	{
		return { .Name = std::move(aName), .Required = aRequired, .Conclusion = aConclusion, .OnBase = aOnBase };
	}

	auto activity(std::string aId, std::string aLogin, const core::babysat_activity_kind aKind, const std::int64_t aAt) -> core::babysat_activity
	{
		return { .Id = std::move(aId), .Login = std::move(aLogin), .Kind = aKind, .At = aAt };
	}

	/// An open pull request of mine under review: checks passed, reviewers
	/// requested, nothing asked of me.
	auto quiet_read() -> core::babysat_read
	{
		auto read          = core::babysat_read{ };
		read.Head          = "aaaaaaa1111111111111111111111111111111111";
		read.Base          = "main";
		read.HeadPushedAt  = start;
		read.Checks        = { check("build-linux", babysat_check_conclusion::passed), check("lint", babysat_check_conclusion::passed, false) };
		read.Merge         = core::queue_merge_state::blocked;
		read.Decision      = core::queue_review_decision::review_required;
		read.AwaitingReply = 0U;
		return read;
	}

	auto at(const std::int64_t aAt, core::babysat_read aRead) -> core::babysat_observation
	{
		return { .At = aAt, .Read = std::move(aRead) };
	}

	/// Memory after the baseline read of `aRead`.
	auto baseline(const core::babysat_read& aRead = quiet_read(), const core::babysat_options& aOptions = { }) -> core::babysat_memory
	{
		const auto step = core::decide_babysat({ }, at(start, aRead), aOptions);
		return step.Memory;
	}

	auto count(const core::babysat_step& aStep, const babysat_decision aDecision, const babysat_reason aReason) -> std::size_t
	{
		return static_cast<std::size_t>(std::ranges::count_if(aStep.Events, [&](const core::babysat_event& aEvent) { return aEvent.Decision == aDecision && aEvent.Reason == aReason; }));
	}

	auto raises(const core::babysat_step& aStep) -> std::size_t
	{
		return static_cast<std::size_t>(std::ranges::count(aStep.Events, babysat_decision::raise, &core::babysat_event::Decision));
	}

	auto names_of(const core::babysat_step& aStep, const babysat_reason aReason) -> std::vector<std::string>
	{
		const auto found = std::ranges::find(aStep.Events, aReason, &core::babysat_event::Reason);
		return found == aStep.Events.end() ? std::vector<std::string>{ } : found->Names;
	}

	void test_baseline_raises_nothing()
	{
		auto read                 = quiet_read();
		read.Checks[0].Conclusion = babysat_check_conclusion::failed;
		read.Merge                = core::queue_merge_state::conflicts;
		read.Decision             = core::queue_review_decision::changes_requested;
		read.Activity             = { activity("r1", "alice", core::babysat_activity_kind::changes_requested, start - 60) };
		const auto step           = core::decide_babysat({ }, at(start, read), { });
		expect(raises(step) == 0U, "the first read raises nothing the owner was already looking at");
		expect(count(step, babysat_decision::quiet, babysat_reason::first_read) == 1U, "the first read is logged");
		expect(step.Memory.Baseline, "the first read is the baseline");
		const auto again = core::decide_babysat(step.Memory, at(start + 60, read), { });
		expect(again.Events.empty(), "what held at the baseline is not reported on the next read");
	}

	void test_checks_running_and_passing_are_quiet()
	{
		const auto memory  = baseline();
		auto       read    = quiet_read();
		read.Head          = "bbbbbbb2222222222222222222222222222222222";
		read.Checks        = { check("build-linux", babysat_check_conclusion::running), check("lint", babysat_check_conclusion::pending, false) };
		const auto running = core::decide_babysat(memory, at(start + 60, read), { });
		expect(raises(running) == 0U, "a check that started or runs raises nothing");
		expect(count(running, babysat_decision::quiet, babysat_reason::new_head) == 1U, "a new head is a quiet note");
		expect(count(running, babysat_decision::quiet, babysat_reason::checks_running) == 1U, "running checks are a quiet note");
		read.Checks[0].Conclusion = babysat_check_conclusion::passed;
		read.Checks[1].Conclusion = babysat_check_conclusion::passed;
		const auto passed         = core::decide_babysat(running.Memory, at(start + 120, read), { });
		expect(raises(passed) == 0U, "a required check that passed raises nothing");
		expect(count(passed, babysat_decision::quiet, babysat_reason::required_checks_passed) == 1U, "required checks passing is a quiet note");
	}

	void test_optional_failure_is_quiet()
	{
		auto read                 = quiet_read();
		read.Checks[1].Conclusion = babysat_check_conclusion::failed;
		const auto step           = core::decide_babysat(baseline(), at(start + 60, read), { });
		expect(raises(step) == 0U, "a check that is not required raises nothing when it fails");
		expect(count(step, babysat_decision::quiet, babysat_reason::optional_check_failed) == 1U, "it is a quiet note");
		expect(core::babysat_optional_failures(read.Checks) == 1U, "the row's sentence counts it");
	}

	void test_required_failure_raises_once_naming_the_check()
	{
		auto read                 = quiet_read();
		read.Checks[0].Conclusion = babysat_check_conclusion::failed;
		const auto step           = core::decide_babysat(baseline(), at(start + 60, read), { });
		expect(count(step, babysat_decision::raise, babysat_reason::failing) == 1U, "a required check that failed raises Failing");
		expect(names_of(step, babysat_reason::failing) == std::vector<std::string>{ "build-linux" }, "the raise names the check");
		expect(core::babysat_text(step.Events.front(), "main") == "Failing: build-linux", "the raise's words name the check");
		const auto again = core::decide_babysat(step.Memory, at(start + 120, read), { });
		expect(raises(again) == 0U, "the same standing reason does not raise again");

		auto unfinished                 = quiet_read();
		unfinished.Checks[0].Conclusion = babysat_check_conclusion::did_not_finish;
		const auto timedOut             = core::decide_babysat(baseline(), at(start + 60, unfinished), { });
		expect(count(timedOut, babysat_decision::raise, babysat_reason::did_not_finish) == 1U, "a required check that did not finish raises");
	}

	void test_failure_also_on_base_is_quiet_unless_last_in_way()
	{
		auto read        = quiet_read();
		read.Checks[0]   = check("build-linux", babysat_check_conclusion::failed, true, babysat_check_conclusion::failed);
		const auto quiet = core::decide_babysat(baseline(), at(start + 60, read), { });
		expect(raises(quiet) == 0U, "a required check that also fails on the base raises nothing");
		expect(count(quiet, babysat_decision::quiet, babysat_reason::failing_also_on_base) == 1U, "it is a quiet note");
		expect(core::babysat_text(quiet.Events.front(), "main") == "build-linux failed, also failing on main", "the note says the base fails too");

		read.Decision      = core::queue_review_decision::approved;
		read.Merge         = core::queue_merge_state::unstable;
		const auto lastOne = core::decide_babysat(quiet.Memory, at(start + 120, read), { });
		expect(count(lastOne, babysat_decision::raise, babysat_reason::failing_last_in_way) == 1U, "it is raised when it is the last thing in the way");
		expect(count(lastOne, babysat_decision::raise, babysat_reason::ready) == 0U, "a pull request with a failing required check is not Ready");
	}

	void test_recovered_check_withdraws_the_raise()
	{
		auto failing                 = quiet_read();
		failing.Checks[0].Conclusion = babysat_check_conclusion::failed;
		const auto raised            = core::decide_babysat(baseline(), at(start + 60, failing), { });
		auto       rerun             = failing;
		rerun.Checks[0].Conclusion   = babysat_check_conclusion::running;
		const auto running           = core::decide_babysat(raised.Memory, at(start + 120, rerun), { });
		expect(count(running, babysat_decision::withdrawn, babysat_reason::failing) == 0U, "a rerun does not withdraw the raise before it concludes");
		const auto failedAgain = core::decide_babysat(running.Memory, at(start + 180, failing), { });
		expect(raises(failedAgain) == 0U, "failing again on the same commit does not raise again");
		auto passed                 = failing;
		passed.Checks[0].Conclusion = babysat_check_conclusion::passed;
		const auto recovered        = core::decide_babysat(running.Memory, at(start + 180, passed), { });
		expect(count(recovered, babysat_decision::quiet, babysat_reason::check_recovered) == 1U, "a check that passes on a second run is a quiet note");
		expect(count(recovered, babysat_decision::withdrawn, babysat_reason::failing) == 1U, "the earlier raise is withdrawn");
		expect(core::babysat_text(recovered.Events.front(), "main") == "build-linux passed on a second run", "the note says so");
	}

	void test_new_head_starts_checks_again()
	{
		auto failing                 = quiet_read();
		failing.Checks[0].Conclusion = babysat_check_conclusion::failed;
		const auto raised            = core::decide_babysat(baseline(), at(start + 60, failing), { });
		auto       pushed            = failing;
		pushed.Head                  = "ccccccc3333333333333333333333333333333333";
		const auto again             = core::decide_babysat(raised.Memory, at(start + 120, pushed), { });
		expect(count(again, babysat_decision::quiet, babysat_reason::new_head) == 1U, "a new head is quiet");
		expect(names_of(again, babysat_reason::new_head) == std::vector<std::string>{ "ccccccc" }, "it is named by its short id");
		expect(count(again, babysat_decision::raise, babysat_reason::failing) == 1U, "the same failure on a new head is raised again");
		expect(count(again, babysat_decision::withdrawn, babysat_reason::failing) == 0U, "the old head's raise is dropped, not withdrawn");
	}

	void test_conflicts_and_base()
	{
		auto conflicting   = quiet_read();
		conflicting.Merge  = core::queue_merge_state::conflicts;
		const auto blocked = core::decide_babysat(baseline(), at(start + 60, conflicting), { });
		expect(count(blocked, babysat_decision::raise, babysat_reason::conflicts) == 1U, "a conflict with the base raises Blocked");
		expect(core::babysat_text(blocked.Events.front(), "main") == "Blocked: conflicts with main", "it names the base");

		auto behind      = quiet_read();
		behind.Merge     = core::queue_merge_state::behind;
		const auto quiet = core::decide_babysat(baseline(), at(start + 60, behind), { });
		expect(raises(quiet) == 0U, "behind the base with reviews outstanding is quiet");
		expect(count(quiet, babysat_decision::quiet, babysat_reason::behind) == 1U, "it is a quiet note");
		behind.Decision      = core::queue_review_decision::approved;
		const auto mustMerge = core::decide_babysat(quiet.Memory, at(start + 120, behind), { });
		expect(count(mustMerge, babysat_decision::raise, babysat_reason::must_merge_base) == 1U, "a base that must be merged in with nothing else in the way raises Blocked");
	}

	void test_round_raises_once()
	{
		auto read          = quiet_read();
		read.Decision      = core::queue_review_decision::changes_requested;
		read.AwaitingReply = 3U;
		read.Activity      = { activity("r1", "alice", core::babysat_activity_kind::changes_requested, start + 30) };
		const auto first   = core::decide_babysat(baseline(), at(start + 60, read), { });
		expect(count(first, babysat_decision::raise, babysat_reason::returned) == 1U, "a review that requests changes raises Returned");
		auto memory = first.Memory;
		for (int index = 0; index < 6; ++index) {
			read.Activity.push_back(activity("c" + std::to_string(index), index % 2 == 0 ? "alice" : "review-bot", core::babysat_activity_kind::conversation_comment, start + 90 + index * 30));
			read.Activity.back().Bot = index % 2 != 0;
			const auto step          = core::decide_babysat(memory, at(start + 100 + index * 30, read), { });
			expect(raises(step) == 0U, "comments in the same round do not raise again");
			expect(count(step, babysat_decision::quiet, babysat_reason::comments) == 1U, "they are quiet notes");
			memory = step.Memory;
		}
		read.Activity.push_back(activity("c9", "bob", core::babysat_activity_kind::conversation_comment, start + 90 + 5 * 30 + core::babysat_round_quiet_seconds + 1));
		const auto nextRound = core::decide_babysat(memory, at(start + 2'000, read), { });
		expect(count(nextRound, babysat_decision::raise, babysat_reason::returned) == 1U, "a comment after ten quiet minutes is a new round and raises once");
		expect(names_of(nextRound, babysat_reason::returned) == std::vector<std::string>{ "bob" }, "the raise names who left it");
	}

	void test_six_comments_in_one_read_raise_once()
	{
		auto read          = quiet_read();
		read.AwaitingReply = 2U;
		for (int index = 0; index < 6; ++index) {
			read.Activity.push_back(activity("c" + std::to_string(index), "alice", core::babysat_activity_kind::conversation_comment, start + 10 + index));
		}
		const auto step = core::decide_babysat(baseline(), at(start + 60, read), { });
		expect(raises(step) == 1U, "six comments in one round raise once");
		expect(step.Events.front().Count == 6U, "the raise counts them");
	}

	void test_quiet_activity()
	{
		auto read       = quiet_read();
		auto approval   = activity("a1", "alice", core::babysat_activity_kind::approval, start + 10);
		auto mine       = activity("m1", "me", core::babysat_activity_kind::comment, start + 11);
		mine.Mine       = true;
		auto bot        = activity("b1", "ci-bot", core::babysat_activity_kind::comment, start + 12);
		bot.Bot         = true;
		read.Activity   = { approval, mine, bot };
		const auto step = core::decide_babysat(baseline(), at(start + 60, read), { });
		expect(raises(step) == 0U, "an approval, my own comment and a bot's comment raise nothing");
		expect(count(step, babysat_decision::quiet, babysat_reason::approved) == 1U, "an approval is a quiet note");
		expect(count(step, babysat_decision::quiet, babysat_reason::bot_comments) == 1U, "a bot's comment outside a conversation is a quiet note");
		expect(count(step, babysat_decision::quiet, babysat_reason::comments) == 0U, "my own comment is not someone else's");
	}

	void test_ready()
	{
		auto read     = quiet_read();
		read.Decision = core::queue_review_decision::approved;
		read.Merge    = core::queue_merge_state::clean;
		read.AwaitedReviewers.clear();
		const auto ready = core::decide_babysat(baseline(), at(start + 60, read), { });
		expect(count(ready, babysat_decision::raise, babysat_reason::ready) == 1U, "approved, required checks passed and mergeable raises Ready");
		read.AutoMerge        = true;
		const auto autoMerged = core::decide_babysat(baseline(), at(start + 60, read), { });
		expect(raises(autoMerged) == 0U && count(autoMerged, babysat_decision::quiet, babysat_reason::ready_with_auto_merge) == 1U, "Ready is quiet when auto-merge is on");
		read.AutoMerge = false;
		const auto off = core::decide_babysat(baseline(), at(start + 60, read), { .RaiseReady = false });
		expect(raises(off) == 0U, "Ready is not raised when the owner turned it off");
		auto optional                 = read;
		optional.Merge                = core::queue_merge_state::unstable;
		optional.Checks[1].Conclusion = babysat_check_conclusion::failed;
		const auto withOptional       = core::decide_babysat(baseline(), at(start + 60, optional), { });
		expect(count(withOptional, babysat_decision::raise, babysat_reason::ready) == 1U, "a failed optional check does not stop Ready");
	}

	void test_still_waiting()
	{
		auto read             = quiet_read();
		read.AwaitedReviewers = { "alice", "bob" };
		const auto memory     = baseline(read);
		const auto early      = core::decide_babysat(memory, at(start + core::babysat_default_wait_seconds - 1, read), { });
		expect(raises(early) == 0U, "waiting less than the wait raises nothing");
		const auto waited = core::decide_babysat(early.Memory, at(start + core::babysat_default_wait_seconds, read), { });
		expect(count(waited, babysat_decision::raise, babysat_reason::still_waiting) == 1U, "reviewers awaited three days raise Still waiting");
		expect(names_of(waited, babysat_reason::still_waiting) == std::vector<std::string>{ "alice", "bob" }, "it names them");
		expect(core::babysat_text(waited.Events.front(), "main") == "Still waiting on alice and bob after 3 d 0 h", "its words name them and the wait");
		const auto later = core::decide_babysat(waited.Memory, at(start + 2 * core::babysat_default_wait_seconds, read), { });
		expect(raises(later) == 0U, "once per wait");
		read.Activity         = { activity("c1", "me", core::babysat_activity_kind::comment, start + 2 * core::babysat_default_wait_seconds) };
		read.Activity[0].Mine = true;
		const auto moved      = core::decide_babysat(later.Memory, at(start + 2 * core::babysat_default_wait_seconds + 60, read), { });
		const auto again      = core::decide_babysat(moved.Memory, at(start + 3 * core::babysat_default_wait_seconds, read), { });
		expect(count(again, babysat_decision::raise, babysat_reason::still_waiting) == 1U, "a new wait after a comment raises again");
		const auto off = core::decide_babysat(early.Memory, at(start + core::babysat_default_wait_seconds, read), { .RaiseStillWaiting = false });
		expect(raises(off) == 0U, "Still waiting is not raised when the owner turned it off");
	}

	void test_end()
	{
		auto merged     = quiet_read();
		merged.State    = core::babysat_pull_request_state::merged;
		const auto step = core::decide_babysat(baseline(), at(start + 60, merged), { });
		expect(step.End == core::babysat_end::merged, "a merged pull request ends babysitting");
		expect(count(step, babysat_decision::ended, babysat_reason::merged) == 1U, "the merge is said once");
		auto closed  = quiet_read();
		closed.State = core::babysat_pull_request_state::closed;
		expect(core::decide_babysat(baseline(), at(start + 60, closed), { }).End == core::babysat_end::closed, "a closed pull request ends babysitting");
		const auto gone = core::decide_babysat(baseline(), { .At = start + 60, .Failure = core::babysat_read_failure::no_access }, { });
		expect(gone.End == core::babysat_end::lost_access, "losing access ends babysitting");
	}

	void test_unreadable()
	{
		auto       memory  = baseline();
		const auto failure = [](const std::int64_t aAt) { return core::babysat_observation{ .At = aAt, .Failure = core::babysat_read_failure::unreachable }; };
		const auto first   = core::decide_babysat(memory, failure(start + 60), { });
		expect(raises(first) == 0U && count(first, babysat_decision::quiet, babysat_reason::read_failed) == 1U, "a failed read is a quiet note");
		const auto still = core::decide_babysat(first.Memory, failure(start + 60 + core::babysat_unreadable_raise_seconds - 1), { });
		expect(still.Events.empty(), "failing less than thirty minutes says nothing more");
		const auto raised = core::decide_babysat(still.Memory, failure(start + 60 + core::babysat_unreadable_raise_seconds), { });
		expect(count(raised, babysat_decision::raise, babysat_reason::not_watched) == 1U, "thirty minutes unreadable raises Not watched");
		const auto again = core::decide_babysat(raised.Memory, failure(start + 60 + 2 * core::babysat_unreadable_raise_seconds), { });
		expect(raises(again) == 0U, "once");
		const auto back = core::decide_babysat(again.Memory, at(start + 60 + 2 * core::babysat_unreadable_raise_seconds + 60, quiet_read()), { });
		expect(count(back, babysat_decision::withdrawn, babysat_reason::not_watched) == 1U, "reading again withdraws it");
	}

	void test_catch_up_after_the_application_was_not_running()
	{
		auto read                 = quiet_read();
		read.Checks[0].Conclusion = babysat_check_conclusion::failed;
		read.AwaitingReply        = 1U;
		read.Activity             = { activity("r1", "alice", core::babysat_activity_kind::review, start + 3'600) };
		const auto step           = core::decide_babysat(baseline(), at(start + 7'200, read), { });
		expect(count(step, babysat_decision::raise, babysat_reason::failing) == 1U, "the failure that happened meanwhile is raised once");
		expect(count(step, babysat_decision::raise, babysat_reason::returned) == 1U, "the review that arrived meanwhile is raised once");
		expect(count(step, babysat_decision::quiet, babysat_reason::unwatched) == 1U, "the log says for how long nothing was watched");
		expect(core::babysat_text(step.Events.front(), "main") == "Not watched for 2 h 0 min", "in hours and minutes");
	}

	void test_requirements_unknown_count_as_required()
	{
		auto read       = quiet_read();
		read.Checks[1]  = check("lint", babysat_check_conclusion::failed, std::nullopt);
		const auto step = core::decide_babysat(baseline(), at(start + 60, read), { });
		expect(count(step, babysat_decision::raise, babysat_reason::failing) == 1U, "with requirements unknown every failed check raises");
	}

	void test_deterministic_replay()
	{
		auto reads = std::vector<core::babysat_observation>{ };
		auto read  = quiet_read();
		reads.push_back(at(start, read));
		read.Checks[0].Conclusion = babysat_check_conclusion::failed;
		read.AwaitingReply        = 1U;
		read.Activity             = { activity("r1", "alice", core::babysat_activity_kind::review, start + 30) };
		reads.push_back(at(start + 60, read));
		reads.push_back({ .At = start + 120, .Failure = core::babysat_read_failure::rate_limited });
		read.Checks[0].Conclusion = babysat_check_conclusion::passed;
		reads.push_back(at(start + 180, read));
		const auto replay = [&reads]() {
			auto memory = core::babysat_memory{ };
			auto steps  = std::vector<core::babysat_step>{ };
			for (const auto& observation : reads) {
				steps.push_back(core::decide_babysat(memory, observation, { }));
				memory = steps.back().Memory;
			}
			return steps;
		};
		expect(replay() == replay(), "replaying the same observations gives the same decisions");
	}

	void test_better_facts_for_the_next_move()
	{
		auto item                = core::queue_item{ };
		item.Ref                 = { .Host = "github.com", .Account = "me", .Repository = "octo/app", .Number = 7 };
		item.Membership.Role     = core::github_role::author;
		item.Membership.Authored = true;
		item.Bucket              = core::attention_bucket::authored_awaiting_reviewer_action;
		item.Facts.Draft         = false;
		auto& facts              = item.Facts.Waiting;
		facts.Requests           = 1U;
		facts.NamesKnown         = true;
		facts.Decision           = core::queue_review_decision::review_required;
		facts.Merge              = core::queue_merge_state::unstable;
		facts.ChecksKnown        = true;
		facts.ReviewsKnown       = true;
		facts.AwaitingReply      = 0U;
		facts.FailedChecks       = { "lint", "e2e" };
		const auto checks        = std::vector{ check("lint", babysat_check_conclusion::failed, false),
												check("e2e", babysat_check_conclusion::failed, true, babysat_check_conclusion::failed),
												check("build", babysat_check_conclusion::passed) };
		expect(core::next_move_for(item) == core::authored_next_move::failing, "the same facts on a pull request that is not babysat read Failing");
		auto babysatItem          = item;
		babysatItem.Facts.Waiting = core::babysat_waiting_facts(facts, checks);
		expect(babysatItem.Facts.Waiting.FailedChecks.empty(), "an optional failure and one also failing on the base are not failures");
		expect(core::next_move_for(babysatItem) == core::authored_next_move::waiting, "the babysat row's move is unchanged by them");
		const auto unknown = std::vector{ check("lint", babysat_check_conclusion::failed, std::nullopt), check("e2e", babysat_check_conclusion::failed, std::nullopt) };
		expect(core::babysat_waiting_facts(facts, unknown).FailedChecks.size() == 2U, "with requirements unknown every failed check stays");

		// [[BPR-2553]]. Home's queue: the babysat row reads from better facts
		// and takes its place again; the others are untouched.
		auto other            = item;
		other.Ref.Number      = 8;
		auto state            = core::start_babysitting({ }, item.Ref, true, true, { }, start).State;
		state                 = core::title_babysat(std::move(state), item.Ref, "Fix the cache key");
		auto& babysat         = state.PullRequests.front();
		babysat.Memory.Checks = checks;
		expect(babysat.Title == "Fix the cache key", "the title Home shows is kept");
		const auto unread = core::babysat_queue(std::vector{ item, other }, state);
		expect(core::next_move_for(unread.front()) == core::authored_next_move::failing, "before its first read nothing is known better");
		babysat.Memory.Baseline = true;
		const auto queue        = core::babysat_queue(std::vector{ item, other }, state);
		expect(queue.size() == 2U && queue.front().Ref == other.Ref, "the babysat row moves after the Failing one, in RFC-BPR-0098's order");
		expect(core::next_move_for(queue.back()) == core::authored_next_move::waiting, "the babysat row is no longer Failing");
		expect(core::next_move_for(queue.front()) == core::authored_next_move::failing, "the same facts on a pull request that is not babysat still read Failing");
		expect(core::babysat_item(other, state) == other, "a row that is not babysat is unchanged");
	}

	void test_state()
	{
		auto       state = core::babysitting_state{ };
		const auto ref   = [](const std::int64_t aNumber) { return core::pull_request_ref{ .Host = "github.com", .Account = "me", .Repository = "octo/app", .Number = aNumber }; };
		expect(core::start_babysitting(state, ref(1), false, true, { }, start).Refusal == core::babysit_refusal::not_authored, "only my pull requests");
		expect(core::start_babysitting(state, ref(1), true, false, { }, start).Refusal == core::babysit_refusal::not_open, "only open ones");
		for (std::int64_t number = 1; number <= 8; ++number) {
			auto started = core::start_babysitting(state, ref(number), true, true, { }, start);
			expect(!started.Refusal, "up to eight are babysat");
			state = std::move(started.State);
		}
		expect(core::start_babysitting(state, ref(1), true, true, { }, start).Refusal == core::babysit_refusal::already_babysat, "twice is refused");
		const auto ninth = core::start_babysitting(state, ref(9), true, true, { }, start);
		expect(ninth.Refusal == core::babysit_refusal::limit_reached, "a ninth is refused");
		expect(core::explanation(*ninth.Refusal).find('8') != std::string_view::npos, "with the reason");
		expect(core::babysat_count(state) == 8U && core::babysat(state, ref(3)), "eight are babysat");
		expect(core::babysat_unseen_entry(state.PullRequests.front()) == nullptr, "starting is seen: I pressed it");

		auto failing                 = quiet_read();
		failing.Checks[0].Conclusion = babysat_check_conclusion::failed;
		state                        = core::apply_babysat_observation(state, ref(1), at(start + 1, quiet_read())).State;
		auto raised                  = core::apply_babysat_observation(state, ref(1), at(start + 60, failing));
		expect(raised.Events.size() == 1U && raised.Events.front().Decision == babysat_decision::raise, "applying records the raise");
		state              = std::move(raised.State);
		const auto& logged = state.PullRequests.front();
		expect(logged.Log.back().Kind == core::babysat_log_kind::raise && logged.Log.back().Text == "Failing: build-linux", "the raise is a log entry");
		expect(core::babysat_unseen_entry(logged) == &logged.Log.back(), "the row's sentence gives the newest entry I have not seen");
		state = core::look_at_babysat(state, ref(1), start + 61);
		expect(core::babysat_unseen_entry(state.PullRequests.front()) == nullptr, "opening it counts as looking");

		state = core::pause_babysitting(state, true, start + 70);
		expect(core::apply_babysat_observation(state, ref(1), at(start + 80, quiet_read())).Events.empty(), "nothing is decided while paused");
		state = core::pause_babysitting(state, false, start + 90);

		state = core::stop_babysitting(state, ref(1), start + 100);
		expect(!core::babysat(state, ref(1)) && core::babysat_count(state) == 7U, "Stop babysitting ends it");
		expect(core::start_babysitting(state, ref(9), true, true, { }, start + 100).Refusal == std::nullopt, "a ninth fits once one stopped");
		expect(core::prune_babysitting(state, start + 100 + core::babysat_log_retention_seconds - 1).PullRequests.size() == 8U, "its log is kept fourteen days");
		expect(core::prune_babysitting(state, start + 100 + core::babysat_log_retention_seconds).PullRequests.size() == 7U, "and then dropped");

		auto merged      = quiet_read();
		merged.State     = core::babysat_pull_request_state::merged;
		const auto ended = core::apply_babysat_observation(state, ref(2), at(start + 200, merged));
		expect(!core::babysat(ended.State, ref(2)), "a merge ends babysitting");
		expect(core::apply_babysat_observation(ended.State, ref(2), at(start + 260, merged)).Events.empty(), "a merge is said once");
	}

	// The owner, 2026-12-17: "I should be able to remove something from
	// babysitting once it's merged. Right now it seems that it's just stuck
	// there." A merged or closed pull request's babysitting ends by itself and
	// its line stays while its log is kept; Remove from Babysitting takes it,
	// and its log, off the profile now. A babysat one is stopped, not removed.
	void test_remove_an_ended_pull_request()
	{
		auto       state = core::babysitting_state{ };
		const auto ref   = [](const std::int64_t aNumber) { return core::pull_request_ref{ .Host = "github.com", .Account = "me", .Repository = "octo/app", .Number = aNumber }; };
		for (std::int64_t number = 1; number <= 4; ++number) {
			state = core::start_babysitting(state, ref(number), true, true, { }, start).State;
			state = core::apply_babysat_observation(state, ref(number), at(start + 1, quiet_read())).State;
		}
		expect(!core::babysitting_removable(state, ref(1)), "a babysat pull request is not removed: Stop babysitting ends it");
		expect(core::remove_babysitting(state, ref(1)) == state, "removing it changes nothing");
		expect(!core::babysitting_removable(state, ref(9)) && core::remove_babysitting(state, ref(9)) == state, "nor does removing one not held");

		auto merged  = quiet_read();
		merged.State = core::babysat_pull_request_state::merged;
		auto closed  = quiet_read();
		closed.State = core::babysat_pull_request_state::closed;
		state        = core::apply_babysat_observation(state, ref(1), at(start + 60, merged)).State;
		state        = core::apply_babysat_observation(state, ref(2), at(start + 60, closed)).State;
		state        = core::apply_babysat_observation(state, ref(3), { .At = start + 60, .Failure = core::babysat_read_failure::no_access }).State;
		state        = core::stop_babysitting(state, ref(4), start + 60);
		expect(core::babysat_count(state) == 0U && state.PullRequests.size() == 4U, "each ended, and each is held while its log is kept");
		const auto merge = std::ranges::find(state.PullRequests, ref(1), &core::babysat_pull_request::Ref);
		expect(merge->End == core::babysat_end::merged && !merge->Log.empty() && merge->Log.back().Reason == babysat_reason::merged, "the merge ended it by itself and is in its log");
		expect(core::prune_babysitting(state, start + 61).PullRequests.size() == 4U, "inside retention nothing is dropped by itself");

		for (std::int64_t number = 1; number <= 4; ++number) {
			expect(core::babysitting_removable(state, ref(number)), "an ended pull request is removable: merged, closed, unreadable or stopped");
		}
		state.Preparations.push_back({ .Id = 1U, .Ref = ref(1), .Outcome = core::babysat_preparation_outcome::answered });
		state.Preparations.push_back({ .Id = 2U, .Ref = ref(2), .Outcome = core::babysat_preparation_outcome::answered });
		auto removed = core::remove_babysitting(state, ref(1));
		expect(removed.Preparations.size() == 1U && removed.Preparations.front().Ref == ref(2), "its finished preparation runs go with it");
		expect(std::ranges::none_of(removed.PullRequests, [&](const core::babysat_pull_request& aPullRequest) { return aPullRequest.Ref == ref(1); }), "Remove takes the merged pull request and its log");
		expect(removed.PullRequests.size() == 3U && !core::babysitting_removable(removed, ref(1)), "the others stay");
		expect(core::remove_babysitting(removed, ref(1)) == removed, "removing it again changes nothing");
		removed = core::remove_babysitting(removed, ref(2));
		expect(removed.PullRequests.size() == 2U && std::ranges::none_of(removed.PullRequests, [&](const core::babysat_pull_request& aPullRequest) { return aPullRequest.Ref == ref(2); }),
			   "a closed one is removed the same way");
		expect(core::remove_babysitting(removed, ref(3)) == core::remove_babysitting(removed, ref(3)), "removal is deterministic");

		auto again = core::start_babysitting(removed, ref(1), true, true, { }, start + 120);
		expect(!again.Refusal && core::babysat(again.State, ref(1)) && again.State.PullRequests.front().Log.size() == 1U, "a removed pull request may be babysat again, with a new log");
	}

	void test_log_is_bounded()
	{
		auto log = std::vector<core::babysat_log_entry>{ };
		for (std::int64_t index = 0; index < 250; ++index) {
			const auto entry = core::babysat_log_entry{ .At = index, .Text = "entry" };
			core::append_babysat_log(log, std::span{ &entry, 1U });
		}
		expect(log.size() == core::maximum_babysat_log_entries, "the log never exceeds 200 entries");
		expect(log.front().At == 50 && log.back().At == 249, "it keeps the newest");
	}

	void test_cycle_and_rate_floor()
	{
		auto idle                 = quiet_read();
		idle.Merge                = core::queue_merge_state::clean;
		auto busy                 = idle;
		busy.Checks[0].Conclusion = babysat_check_conclusion::running;
		expect(core::babysat_cycle_seconds(std::vector{ idle }) == 300, "300 seconds with nothing running");
		expect(core::babysat_cycle_seconds(std::vector{ idle, busy }) == 60, "60 seconds while a check runs");
		auto computing  = idle;
		computing.Merge = core::queue_merge_state::unknown;
		expect(core::babysat_cycle_seconds(std::vector{ computing }) == 60, "60 seconds while a merge state is not computed");
		expect(!core::babysat_reads_allowed(499U) && core::babysat_reads_allowed(500U) && core::babysat_reads_allowed(std::nullopt), "no reads under 500 remaining");
	}
} // namespace

auto main() -> int
{
	test_baseline_raises_nothing();
	test_checks_running_and_passing_are_quiet();
	test_optional_failure_is_quiet();
	test_required_failure_raises_once_naming_the_check();
	test_failure_also_on_base_is_quiet_unless_last_in_way();
	test_recovered_check_withdraws_the_raise();
	test_new_head_starts_checks_again();
	test_conflicts_and_base();
	test_round_raises_once();
	test_six_comments_in_one_read_raise_once();
	test_quiet_activity();
	test_ready();
	test_still_waiting();
	test_end();
	test_unreadable();
	test_catch_up_after_the_application_was_not_running();
	test_requirements_unknown_count_as_required();
	test_deterministic_replay();
	test_better_facts_for_the_next_move();
	test_state();
	test_remove_an_ended_pull_request();
	test_log_is_bounded();
	test_cycle_and_rate_floor();
	std::cout << "babysitting-tests:pass\n";
	return EXIT_SUCCESS;
}
