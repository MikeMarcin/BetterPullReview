/// \file
/// \brief RFC-BPR-0141 ([[BPR-2561]]). Preparation runs decided by the core
/// without Qt, a clock or an agent: preparation on from Babysit, the option
/// and its default, admission behind a run I started and one at a time, the
/// once-per-subject memory, the budget's counts and spend with supplied
/// times, the time limit, cancellation on Stop, Pause and the option turned
/// off, the quiet note for a limit, the prepared mark and discard, and the
/// words the statement and the options say.

#include "bpr/core/babysat_author_preparation.hpp"
#include "bpr/core/babysitting.hpp"
#include "bpr/core/babysitting_preparation.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <ranges>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr;
	using core::babysat_preparation_kind;
	using core::babysat_preparation_outcome;
	using core::babysat_preparation_refusal;
	using core::babysat_preparation_wait;
	using core::babysat_reason;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	constexpr std::int64_t start = 1'800'000'000;
	constexpr std::int64_t day   = 24 * 60 * 60;
	const auto             head  = std::string{ "aaaaaaa1111111111111111111111111111111111" };
	const auto             moved = std::string{ "ccccccc2222222222222222222222222222222222" };

	auto ref(const std::int64_t aNumber) -> core::pull_request_ref
	{
		return { .Host = "github.com", .Account = "octocat", .Repository = "octo-org/review-repository", .Number = aNumber };
	}

	auto claude() -> core::babysat_preparation_facts
	{
		return { .Agent = core::babysat_preparation_agent{ .Name = "Claude Code", .ReportsCost = true }, .UserRunActive = false };
	}

	auto codex() -> core::babysat_preparation_facts
	{
		return { .Agent = core::babysat_preparation_agent{ .Name = "Codex", .ReportsCost = false }, .UserRunActive = false };
	}

	auto request(const std::int64_t aNumber, std::string aSubject, std::string aHead = head) -> core::babysat_preparation_request
	{
		return { .Ref = ref(aNumber), .Kind = babysat_preparation_kind::check_failure, .Subject = std::move(aSubject), .Head = std::move(aHead) };
	}

	/// Pull requests 1..aCount babysat at `start` with the given defaults.
	auto babysat(const std::int64_t aCount, const core::babysat_options& aDefaults = { }) -> core::babysitting_state
	{
		auto state     = core::babysitting_state{ };
		state.Defaults = aDefaults;
		for (auto number = std::int64_t{ 1 }; number <= aCount; ++number) {
			state = core::start_babysitting(std::move(state), ref(number), true, true, state.Defaults, start).State;
		}
		return state;
	}

	/// Begins and settles one run; returns its identity.
	auto run(core::babysitting_state& aState, const core::babysat_preparation_request& aRequest, const std::int64_t aAt, const babysat_preparation_outcome aOutcome = babysat_preparation_outcome::answered,
			 const std::optional<core::agent_cost> aCost = std::nullopt, const core::babysat_preparation_facts& aFacts = claude()) -> std::uint64_t
	{
		auto begun = core::begin_babysat_preparation(std::move(aState), aRequest, aFacts, aAt);
		aState     = core::settle_babysat_preparation(std::move(begun.State), begun.Id, aOutcome, aCost, aAt + 30);
		return begun.Id;
	}

	auto has_entry(const core::babysat_pull_request& aPullRequest, const babysat_reason aReason) -> std::size_t
	{
		return static_cast<std::size_t>(std::ranges::count(aPullRequest.Log, aReason, &core::babysat_log_entry::Reason));
	}

	void test_preparation_is_on_from_babysit_and_the_default_turns_it_off_for_new_ones()
	{
		auto state = babysat(1);
		expect(state.PullRequests.front().Options.Prepare, "AC01: a newly babysat pull request has preparation on");
		expect(core::admit_babysat_preparation(state, request(1, "build-linux"), claude(), start + 60).starts(), "AC01: and a run may start for it at once");
		auto off = babysat(1, core::babysat_options{ .Prepare = false });
		expect(!off.PullRequests.front().Options.Prepare, "AC01: the Settings default turns it off for new ones");
		expect(core::admit_babysat_preparation(off, request(1, "build-linux"), claude(), start + 60).Refusal == babysat_preparation_refusal::off, "AC01: and nothing starts for it");
		const auto none = core::babysat_preparation_facts{ };
		expect(core::admit_babysat_preparation(state, request(1, "build-linux"), none, start + 60).Refusal == babysat_preparation_refusal::no_agent, "AC01: with no agent set up nothing runs");
		expect(core::begin_babysat_preparation(state, request(1, "build-linux"), none, start + 60).Id == 0U, "AC01: and nothing is recorded");
		expect(core::admit_babysat_preparation(state, request(2, "build-linux"), claude(), start + 60).Refusal == babysat_preparation_refusal::not_babysat, "a pull request not babysat starts nothing");
	}

	void test_agent_preparation_off_starts_nothing_under_any_observation()
	{
		auto state = babysat(1);
		state      = core::set_babysat_options(std::move(state), ref(1), core::babysat_options{ .Prepare = false }, start + 10);
		expect(has_entry(state.PullRequests.front(), babysat_reason::preparation_off) == 1U, "AC01: turning it off is logged");
		for (const auto kind : { babysat_preparation_kind::check_failure, babysat_preparation_kind::evaluate_feedback, babysat_preparation_kind::what_changed, babysat_preparation_kind::was_addressed }) {
			auto asked = request(1, "subject");
			asked.Kind = kind;
			expect(core::begin_babysat_preparation(state, asked, claude(), start + 60).Id == 0U, "AC01: with Agent preparation off no kind starts");
		}
		state = core::set_babysat_options(std::move(state), ref(1), core::babysat_options{ .Prepare = true }, start + 20);
		expect(has_entry(state.PullRequests.front(), babysat_reason::preparation_on) == 1U && state.PullRequests.front().Log.back().Kind == core::babysat_log_kind::lifecycle,
			   "turning it on again is a lifecycle entry");
	}

	void test_paused_starts_nothing()
	{
		auto state = core::pause_babysitting(babysat(1), true, start + 5);
		expect(core::admit_babysat_preparation(state, request(1, "build-linux"), claude(), start + 60).Refusal == babysat_preparation_refusal::paused, "paused babysitting prepares nothing");
	}

	void test_a_run_I_started_holds_preparation_and_two_never_run_at_once()
	{
		auto state         = babysat(2);
		auto busy          = claude();
		busy.UserRunActive = true;
		const auto waiting = core::admit_babysat_preparation(state, request(1, "build-linux"), busy, start + 60);
		expect(waiting.Refusal == babysat_preparation_refusal::none && waiting.Wait == babysat_preparation_wait::user_run, "AC05: a preparation run waits while a run I started is active");
		expect(core::begin_babysat_preparation(state, request(1, "build-linux"), busy, start + 60).Id == 0U, "and is not begun");
		auto first = core::begin_babysat_preparation(std::move(state), request(1, "build-linux"), claude(), start + 60);
		expect(first.Id != 0U, "one starts");
		const auto second = core::admit_babysat_preparation(first.State, request(2, "build-linux"), claude(), start + 61);
		expect(second.Wait == babysat_preparation_wait::one_at_a_time, "AC05: a second waits for the first: one at a time per profile");
		expect(core::begin_babysat_preparation(first.State, request(2, "build-linux"), claude(), start + 61).Id == 0U, "AC05: two preparation runs never run at once");
		state = core::settle_babysat_preparation(std::move(first.State), first.Id, babysat_preparation_outcome::answered, std::nullopt, start + 90);
		expect(core::admit_babysat_preparation(state, request(2, "build-linux"), claude(), start + 91).starts(), "the next starts once the first ended");
	}

	void test_the_same_subject_on_the_same_commit_is_asked_once()
	{
		auto state = babysat(1);
		run(state, request(1, "build-linux"), start + 60);
		expect(core::admit_babysat_preparation(state, request(1, "build-linux"), claude(), start + 200).Refusal == babysat_preparation_refusal::asked, "AC05: the same check on the same commit is asked about once");
		expect(core::admit_babysat_preparation(state, request(1, "build-linux"), claude(), start + 3 * day).Refusal == babysat_preparation_refusal::asked, "and not again after the window");
		expect(core::admit_babysat_preparation(state, request(1, "build-linux", moved), claude(), start + 200).starts(), "the same check on a new commit is a new subject");
		expect(core::admit_babysat_preparation(state, request(1, "test-macos"), claude(), start + 200).starts(), "another check is a new subject");
		auto other = request(1, "build-linux");
		other.Kind = babysat_preparation_kind::what_changed;
		expect(core::admit_babysat_preparation(state, other, claude(), start + 200).starts(), "another kind is a new subject");
	}

	void test_failed_stopped_and_usage_limited_runs_are_not_retried()
	{
		for (const auto outcome : { babysat_preparation_outcome::failed, babysat_preparation_outcome::timed_out, babysat_preparation_outcome::usage_limited, babysat_preparation_outcome::cancelled }) {
			auto state = babysat(1);
			run(state, request(1, "build-linux"), start + 60, outcome);
			expect(core::admit_babysat_preparation(state, request(1, "build-linux"), claude(), start + 200).Refusal == babysat_preparation_refusal::asked, "AC07: a run that did not answer is not retried for that subject");
			expect(has_entry(state.PullRequests.front(), babysat_reason::not_prepared) == 1U, "AC07: and the log says it was not prepared");
			expect(state.PullRequests.front().Log.back().Kind == core::babysat_log_kind::quiet, "quietly");
		}
	}

	void test_six_per_pull_request_and_twenty_per_profile_in_a_day()
	{
		auto state = babysat(4);
		for (auto index = 0; index < 6; ++index) {
			run(state, request(1, "check-" + std::to_string(index)), start + 60 + index * 100);
		}
		expect(core::babysat_preparations_in_window(state, ref(1), start + 1000) == 6U, "six runs counted for the pull request");
		expect(core::admit_babysat_preparation(state, request(1, "check-6"), claude(), start + 1000).Refusal == babysat_preparation_refusal::pull_request_limit,
			   "AC05: a seventh run for one pull request within 24 hours does not start");
		expect(core::admit_babysat_preparation(state, request(1, "check-6"), claude(), start + 60 + day).starts(), "a run leaves the window 24 hours after it started");
		for (auto number = 2; number <= 4; ++number) {
			for (auto index = 0; index < 5 && core::babysat_preparations_in_window(state, std::nullopt, start + 2000) < 20U; ++index) {
				run(state, request(number, "check-" + std::to_string(index)), start + 1000 + number * 100 + index);
			}
		}
		expect(core::babysat_preparations_in_window(state, std::nullopt, start + 2000) == 20U, "twenty runs counted for the profile");
		expect(core::admit_babysat_preparation(state, request(4, "check-9"), claude(), start + 2000).Refusal == babysat_preparation_refusal::profile_limit,
			   "AC05: a twenty-first for the profile within 24 hours does not start");
	}

	void test_the_spend_limit_holds_only_where_cost_is_reported()
	{
		auto state = babysat(2);
		run(state, request(1, "a"), start + 60, babysat_preparation_outcome::answered, core::agent_cost{ 3'000'000'000ULL });
		expect(core::admit_babysat_preparation(state, request(1, "b"), claude(), start + 120).starts(), "under 5.00 dollars another run starts");
		run(state, request(1, "b"), start + 120, babysat_preparation_outcome::answered, core::agent_cost{ 2'000'000'000ULL });
		expect(core::babysat_preparation_spend(state, start + 200) == 5'000'000'000ULL, "the spend sums the runs' reported costs");
		expect(core::admit_babysat_preparation(state, request(2, "c"), claude(), start + 200).Refusal == babysat_preparation_refusal::spend_limit,
			   "AC06: with an agent that reports cost no run starts once 5.00 dollars is reached in 24 hours");
		expect(core::admit_babysat_preparation(state, request(2, "c"), claude(), start + 60 + day).starts(), "the spend leaves the window with its runs");
		expect(core::admit_babysat_preparation(state, request(2, "c"), codex(), start + 200).starts(), "AC06: with one that does not report cost only the counts apply");
		const auto words = core::babysat_preparation_budget_words(state.Budget, false);
		expect(words.find("The cost is not known") != std::string::npos, "AC06: and the options say the cost is not known");
		expect(core::babysat_preparation_budget_words(state.Budget, true).find("$5.00") != std::string::npos, "the budget names 5.00 dollars where cost is reported");
	}

	void test_the_budget_is_a_setting()
	{
		auto state = babysat(1);
		state      = core::set_babysat_preparation_budget(std::move(state), { .PerPullRequest = 2U, .PerProfile = 3U, .WindowSeconds = day, .Spend = 1'000'000'000ULL, .TimeoutSeconds = 120 });
		run(state, request(1, "a"), start + 60);
		run(state, request(1, "b"), start + 120);
		expect(core::admit_babysat_preparation(state, request(1, "c"), claude(), start + 200).Refusal == babysat_preparation_refusal::pull_request_limit, "a changed count applies");
		auto begun                        = core::begin_babysat_preparation(babysat(1), request(1, "a"), claude(), start);
		begun.State.Budget.TimeoutSeconds = 120;
		expect(!core::overdue_babysat_preparation(begun.State, start + 119) && core::overdue_babysat_preparation(begun.State, start + 120) == begun.Id, "a changed time limit applies");
		const auto floor = core::set_babysat_preparation_budget(babysat(1), { .PerPullRequest = 0U, .PerProfile = 0U, .WindowSeconds = 0, .TimeoutSeconds = 0 }).Budget;
		expect(floor.PerPullRequest == 1U && floor.PerProfile == 1U && floor.TimeoutSeconds == 30 && floor.WindowSeconds == 60, "a setting cannot make the budget meaningless");
	}

	void test_a_run_over_five_minutes_is_overdue()
	{
		auto begun = core::begin_babysat_preparation(babysat(1), request(1, "build-linux"), claude(), start);
		expect(core::babysat_preparation_deadline(begun.State) == start + 300, "the deadline is 5 minutes after it started");
		expect(!core::overdue_babysat_preparation(begun.State, start + 299), "under 5 minutes it runs");
		expect(core::overdue_babysat_preparation(begun.State, start + 300) == begun.Id, "AC07: a run still going after 5 minutes is stopped");
		auto state = core::settle_babysat_preparation(std::move(begun.State), begun.Id, babysat_preparation_outcome::timed_out, std::nullopt, start + 300);
		expect(!core::babysat_preparation_deadline(state), "nothing runs after");
		expect(core::babysat_preparation_outcome_words(babysat_preparation_outcome::timed_out, state.Budget) == "Stopped after 5 minutes", "the run list says it was stopped");
	}

	void test_stop_pause_and_off_cancel_a_run_in_flight()
	{
		const auto running = [] { return core::begin_babysat_preparation(babysat(2), request(1, "build-linux"), claude(), start + 60); };
		{
			auto begun = running();
			auto state = core::stop_babysitting(std::move(begun.State), ref(1), start + 70);
			expect(core::find_babysat_preparation(state, begun.Id)->Outcome == babysat_preparation_outcome::cancelled, "AC09: stopping cancels a run in flight");
			expect(core::running_babysat_preparation(state) == nullptr, "nothing runs after");
		}
		{
			auto begun = running();
			auto state = core::pause_babysitting(std::move(begun.State), true, start + 70);
			expect(core::find_babysat_preparation(state, begun.Id)->Outcome == babysat_preparation_outcome::cancelled, "AC09: pausing cancels a run in flight");
		}
		{
			auto begun = running();
			auto state = core::set_babysat_options(std::move(begun.State), ref(1), core::babysat_options{ .Prepare = false }, start + 70);
			expect(core::find_babysat_preparation(state, begun.Id)->Outcome == babysat_preparation_outcome::cancelled, "AC09: turning the option off cancels a run in flight");
		}
		{
			auto begun = running();
			auto state = core::stop_babysitting(std::move(begun.State), ref(2), start + 70);
			expect(core::find_babysat_preparation(state, begun.Id)->Outcome == babysat_preparation_outcome::running, "stopping another pull request leaves it running");
		}
	}

	void test_reaching_a_limit_is_one_quiet_note()
	{
		auto state = babysat(1);
		for (auto index = 0; index < 6; ++index) {
			run(state, request(1, "check-" + std::to_string(index)), start + 60 + index);
		}
		const auto before = state.PullRequests.front().Log.size();
		for (auto index = 0; index < 3; ++index) {
			const auto refusal = core::admit_babysat_preparation(state, request(1, "check-x" + std::to_string(index)), claude(), start + 500 + index).Refusal;
			state              = core::note_babysat_preparation_limit(std::move(state), ref(1), refusal, start + 500 + index);
		}
		const auto& log = state.PullRequests.front().Log;
		expect(log.size() == before + 1U && log.back().Reason == babysat_reason::preparation_limit, "AC05: reaching a limit is one note");
		expect(log.back().Kind == core::babysat_log_kind::quiet, "AC05: a quiet note, not a raise");
		expect(log.back().Text == "Agent preparation stopped for now: 6 runs for this pull request in 24 hours", "it says which limit");
		state = core::note_babysat_preparation_limit(std::move(state), ref(1), babysat_preparation_refusal::asked, start + 600);
		expect(state.PullRequests.front().Log.size() == before + 1U, "a subject asked once is no limit and notes nothing");
		state = core::note_babysat_preparation_limit(std::move(state), ref(1), babysat_preparation_refusal::pull_request_limit, start + 500 + day);
		expect(state.PullRequests.front().Log.size() == before + 2U, "the next window notes it again");
	}

	void test_the_prepared_mark_moved_head_and_discard()
	{
		auto        state    = babysat(1);
		const auto  id       = run(state, request(1, "build-linux"), start + 60);
		const auto* prepared = core::find_babysat_preparation(state, id);
		expect(core::babysat_prepared_mark(*prepared) == "Prepared by babysitting about aaaaaaa", "AC09: marked as prepared by babysitting with its commit");
		expect(prepared->StartedAt == start + 60 && prepared->EndedAt == start + 90, "AC09: and when");
		expect(core::babysat_prepared_moved(*prepared, head).empty(), "on the same head it says nothing more");
		expect(core::babysat_prepared_moved(*prepared, moved) == "The head has moved to ccccccc since. This answer is not replaced without a new run.", "AC09: it says when the head has moved");
		state = core::discard_babysat_preparation(std::move(state), id);
		expect(core::find_babysat_preparation(state, id)->Discarded, "AC09: one press discards it");
		expect(core::admit_babysat_preparation(state, request(1, "build-linux"), claude(), start + 200).Refusal == babysat_preparation_refusal::asked, "a discarded answer is not asked again");
	}

	void test_the_log_names_answers_for_a_raise_and_lists_runs()
	{
		auto state = babysat(1);
		auto ask   = request(1, "build-linux");
		ask.Cause  = start + 55;
		run(state, ask, start + 60, babysat_preparation_outcome::answered, core::agent_cost{ 120'000'000ULL });
		run(state, request(1, "test-macos"), start + 100, babysat_preparation_outcome::failed);
		const auto named = core::babysat_prepared_for(state, ref(1), start + 55);
		expect(named == std::vector<std::string>{ "Why the check failed" }, "AC10: the raise's entry names the answers prepared for it");
		const auto runs = core::babysat_preparations_of(state, state.PullRequests.front());
		expect(runs.size() == 2U && runs[0].Agent == "Claude Code" && runs[0].Cost == core::agent_cost{ 120'000'000ULL } && runs[0].EndedAt && *runs[0].EndedAt - runs[0].StartedAt == 30,
			   "AC10: each run is listed with its kind, agent, duration and reported cost");
		expect(!runs[1].Cost, "no cost where none was reported");
		expect(has_entry(state.PullRequests.front(), babysat_reason::prepared) == 1U && state.PullRequests.front().Log.back().Text == "Why the check failed (test-macos) not prepared: the run failed",
			   "the log says what was prepared and what was not");
		auto restarted = core::stop_babysitting(state, ref(1), start + 200);
		restarted      = core::start_babysitting(std::move(restarted), ref(1), true, true, { }, start + 300).State;
		expect(core::babysat_preparations_of(restarted, restarted.PullRequests.front()).empty(), "a new babysitting's log lists only its own runs");
		expect(core::babysat_preparations_in_window(restarted, ref(1), start + 400) == 2U, "but its runs still count against the budget");
	}

	void test_runs_are_pruned_with_their_babysitting()
	{
		auto state = babysat(1);
		run(state, request(1, "build-linux"), start + 60);
		state = core::stop_babysitting(std::move(state), ref(1), start + 100);
		state = core::prune_babysitting(std::move(state), start + 100 + core::babysat_log_retention_seconds);
		expect(state.PullRequests.empty() && state.Preparations.empty(), "runs go with their pull request's log");
	}

	void test_the_statement_and_the_entry_points()
	{
		const auto budget = core::babysat_preparation_budget{ };
		const auto said   = core::babysat_preparation_statement(core::babysat_preparation_agent{ .Name = "Claude Code", .ReportsCost = true }, budget);
		for (const auto* part : { "Claude Code", "Why the check failed", "Evaluate feedback", "What changed", "Was this addressed", "6 runs per pull request", "20 in 24 hours", "5 minutes", "$5.00",
								  "writes nothing to GitHub", "Turn this off" }) {
			expect(said.find(part) != std::string::npos, "AC01: the statement says which questions, which agent and the budget");
		}
		// [[BPR-2606]]. Check tools are gone: the statement names no tools.
		expect(said.find("can use") == std::string::npos, "the statement names no check tools");
		expect(core::babysat_preparation_statement(std::nullopt, budget).starts_with("No agent is set up"), "AC01: with no agent set up the options say why nothing runs");
		auto state = core::state_babysat_preparation(babysat(1));
		expect(state.PreparationStated, "said once per profile");
		expect(core::babysat_preparation_entry_point(babysat_preparation_kind::check_failure) == core::agent_entry_point::ask_about_check
				   && core::babysat_preparation_entry_point(babysat_preparation_kind::what_changed) == core::agent_entry_point::analyze_latest_upload
				   && core::babysat_preparation_entry_point(babysat_preparation_kind::was_addressed) == core::agent_entry_point::evaluate_proposed_fix,
			   "AC02: each kind is the pressed control of its kind");
		expect(core::setup_agent_reports_cost(core::setup_agent::claude_code) && !core::setup_agent_reports_cost(core::setup_agent::codex)
				   && !core::setup_agent_reports_cost(core::setup_agent::antigravity_cli) && !core::setup_agent_reports_cost(core::setup_agent::plain_text_harness),
			   "only Claude Code reports a cost");
	}

	/// RFC-BPR-0141 ([[BPR-2562]]). A reviewed pull request's update asks
	/// What changed only with an interesting file, and Was this addressed for
	/// at most five changed, unresolved conversations I commented in.
	void test_a_reviewed_update_asks_on_its_conditions_and_no_other()
	{
		auto state = core::start_babysitting(core::babysitting_state{ }, ref(1), false, true, { }, start, true).State;
		expect(state.PullRequests.size() == 1U && state.PullRequests.front().Role == core::babysat_role::reviewed, "babysat as reviewed");
		state.PullRequests.front().ReturningHead = head;
		const auto& reviewed                     = state.PullRequests.front();
		const auto  file                         = [](std::string aPath, const bool aChanged, std::optional<core::uninteresting_reason> aWhy = std::nullopt) {
			return core::update_file_decision{ .Path = std::move(aPath), .Changed = aChanged, .Uninteresting = aWhy };
		};
		auto       quiet         = core::update_classification{ .Files = { file("a.cpp", true, core::uninteresting_reason::same_shown_change), file("b.cpp", false) }, .Changed = 1U, .Interesting = 0U };
		const auto mine          = [](std::string aIdentity, std::string aPath) { return core::babysat_update_conversation{ .Identity = std::move(aIdentity), .Path = std::move(aPath), .Mine = true }; };
		auto       conversations = std::vector<core::babysat_update_conversation>{ mine("review-thread:1", "a.cpp") };
		expect(core::babysat_update_preparations(reviewed, quiet, moved, conversations).empty(), "AC04: an update whose files are all uninteresting starts nothing");

		auto update = core::update_classification{ .Files = { file("a.cpp", true, core::uninteresting_reason::generated), file("c.cpp", true), file("d.cpp", true) }, .Changed = 3U, .Interesting = 2U };
		expect(core::babysat_interesting_paths(update) == std::vector<std::string>{ "c.cpp", "d.cpp" }, "the brief is about the interesting files only");
		conversations.clear();
		for (const auto* identity : { "review-thread:7", "review-thread:6", "review-thread:5", "review-thread:4", "review-thread:3", "review-thread:2" }) {
			conversations.push_back(mine(identity, "c.cpp"));
		}
		conversations.push_back(mine("review-thread:on-uninteresting", "a.cpp"));
		auto resolved     = mine("review-thread:resolved", "d.cpp");
		resolved.Resolved = true;
		conversations.push_back(resolved);
		auto theirs = mine("review-thread:theirs", "d.cpp");
		theirs.Mine = false;
		conversations.push_back(theirs);
		auto untouched         = mine("review-thread:untouched", "d.cpp");
		untouched.LinesChanged = false;
		conversations.push_back(untouched);
		auto relined         = mine("review-thread:lines-changed-on-uninteresting", "a.cpp");
		relined.LinesChanged = true;
		conversations.push_back(relined);
		const auto asked = core::babysat_update_preparations(reviewed, update, head, conversations);
		expect(asked.size() == 6U && asked.front().Kind == babysat_preparation_kind::what_changed && asked.front().Subject == "since aaaaaaa" && asked.front().Head == head,
			   "What changed first, about the update since my returning point");
		auto subjects = std::vector<std::string>{ };
		for (const auto& each : asked | std::views::drop(1)) {
			expect(each.Kind == babysat_preparation_kind::was_addressed && each.Ref == ref(1) && each.Head == head, "then Was this addressed per conversation");
			subjects.push_back(each.Subject);
		}
		expect(subjects == std::vector<std::string>{ "review-thread:lines-changed-on-uninteresting", "review-thread:2", "review-thread:3", "review-thread:4", "review-thread:5" },
			   "AC04: five changed, unresolved conversations I commented in, by path; the sixth is not asked about");

		auto authored = babysat(1);
		expect(core::babysat_update_preparations(authored.PullRequests.front(), update, head, conversations).empty(), "a pull request of mine gets no reviewed runs");
		auto unknown = core::update_classification{ .Verdict = core::update_verdict::too_many_files, .Files = { file("e.cpp", true) }, .Changed = 1U, .Interesting = 1U };
		expect(core::babysat_update_preparations(reviewed, unknown, head, { }).size() == 1U, "an update that cannot be told is interesting");
	}

	/// [[BPR-2562]]. An answered run keeps its answer, cut at a character,
	/// and the answers that wait are the pull request's answered, kept ones.
	void test_a_prepared_answer_waits_with_its_run()
	{
		auto       state    = babysat(2);
		const auto answered = run(state, request(1, "a"), start + 60);
		const auto failed   = run(state, request(1, "b"), start + 120, babysat_preparation_outcome::failed);
		const auto other    = run(state, request(2, "c"), start + 180);
		state               = core::keep_babysat_prepared_answer(std::move(state), answered, "Unrelated: a flaky test.");
		state               = core::keep_babysat_prepared_answer(std::move(state), failed, "never kept");
		auto longAnswer     = std::string(core::maximum_babysat_prepared_answer_bytes - 1U, 'x') + "\xC3\xA9 more";
		state               = core::keep_babysat_prepared_answer(std::move(state), other, longAnswer);
		const auto waiting  = core::babysat_prepared_answers(state, ref(1));
		expect(waiting.size() == 1U && waiting.front().Id == answered && waiting.front().Answer == "Unrelated: a flaky test.", "only an answered run's answer is kept and waits");
		const auto cut = core::babysat_prepared_answers(state, ref(2));
		expect(cut.size() == 1U && cut.front().Answer.size() == core::maximum_babysat_prepared_answer_bytes - 1U, "a long answer is cut before a character it would split");
		state = core::discard_babysat_preparation(std::move(state), answered);
		expect(core::babysat_prepared_answers(state, ref(1)).empty(), "a discarded answer no longer waits");
	}

	void test_check_notification_words()
	{
		for (const std::string_view word : { "caused by this change", "unrelated", "flaky", "stale base", "cannot tell" }) {
			expect(core::babysat_check_verdict(std::string{ word } + ": details") == word, "only the verdict is taken");
		}
		for (const auto* const invalid : { "", "not unrelated", "flake", "flakyish", "unknown\nunrelated", "cannot tellx", "caused by this changeover" }) {
			expect(core::babysat_check_verdict(invalid).empty(), "no guessing a verdict from an open answer");
		}
		expect(core::babysat_check_verdict(" **Stale base**. private") == "stale base", "the emitted words are fixed");
	}

	void test_deterministic()
	{
		const auto replay = [] {
			auto state = babysat(2);
			run(state, request(1, "a"), start + 60, babysat_preparation_outcome::answered, core::agent_cost{ 10U });
			run(state, request(2, "b"), start + 90, babysat_preparation_outcome::usage_limited);
			state = core::note_babysat_preparation_limit(std::move(state), ref(1), babysat_preparation_refusal::spend_limit, start + 100);
			return state;
		};
		expect(replay() == replay(), "equal inputs give equal runs, notes and logs");
	}
} // namespace

auto main() -> int
{
	test_preparation_is_on_from_babysit_and_the_default_turns_it_off_for_new_ones();
	test_agent_preparation_off_starts_nothing_under_any_observation();
	test_paused_starts_nothing();
	test_a_run_I_started_holds_preparation_and_two_never_run_at_once();
	test_the_same_subject_on_the_same_commit_is_asked_once();
	test_failed_stopped_and_usage_limited_runs_are_not_retried();
	test_six_per_pull_request_and_twenty_per_profile_in_a_day();
	test_the_spend_limit_holds_only_where_cost_is_reported();
	test_the_budget_is_a_setting();
	test_a_run_over_five_minutes_is_overdue();
	test_stop_pause_and_off_cancel_a_run_in_flight();
	test_reaching_a_limit_is_one_quiet_note();
	test_the_prepared_mark_moved_head_and_discard();
	test_the_log_names_answers_for_a_raise_and_lists_runs();
	test_runs_are_pruned_with_their_babysitting();
	test_the_statement_and_the_entry_points();
	test_a_reviewed_update_asks_on_its_conditions_and_no_other();
	test_a_prepared_answer_waits_with_its_run();
	test_check_notification_words();
	test_deterministic();
	std::cout << "babysitting-preparation-tests:pass\n";
	return EXIT_SUCCESS;
}
