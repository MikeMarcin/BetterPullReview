/// \file
/// \brief RFC-BPR-0139 ([[BPR-2555]], [[BPR-2556]]). Babysitting's two acts
/// decided by the core without Qt, a clock or a provider: the grant and its
/// end, when a rerun is due and its once-per-check-per-commit memory, when
/// merging the base in is due with one condition missing at a time, the
/// limits, and what a declined, refused or lost act leaves.

#include "bpr/core/babysitting.hpp"

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr;
	using core::babysat_act_kind;
	using core::babysat_act_outcome;
	using core::babysat_act_refusal;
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
	const auto             ref   = core::pull_request_ref{ .Host = "github.com", .Account = "octocat", .Repository = "octo-org/review-repository", .Number = 17 };
	const auto             head  = std::string{ "aaaaaaa1111111111111111111111111111111111" };
	const auto             base1 = std::string{ "bbbbbbb1111111111111111111111111111111111" };

	auto check(std::string aName, const babysat_check_conclusion aConclusion, std::string aRerun = "4242", const std::optional<babysat_check_conclusion> aOnBase = std::nullopt)
		-> core::babysat_check
	{
		return { .Name = std::move(aName), .Required = true, .Conclusion = aConclusion, .OnBase = aOnBase, .Rerun = std::move(aRerun) };
	}

	/// An open pull request of mine under review with build-linux passed.
	auto read() -> core::babysat_read
	{
		auto value               = core::babysat_read{ };
		value.Head               = head;
		value.Base               = "main";
		value.BaseHead           = base1;
		value.Checks             = { check("build-linux", babysat_check_conclusion::passed) };
		value.Merge              = core::queue_merge_state::blocked;
		value.Decision           = core::queue_review_decision::review_required;
		value.AwaitingReply      = 0U;
		value.MayRerun           = true;
		value.DismissesApprovals = false;
		return value;
	}

	/// Approved, green and behind its base: being behind is the last thing in the way.
	auto behind() -> core::babysat_read
	{
		auto value     = read();
		value.Merge    = core::queue_merge_state::behind;
		value.Decision = core::queue_review_decision::approved;
		return value;
	}

	auto observe(const std::int64_t aAt, core::babysat_read aRead) -> core::babysat_observation
	{
		return { .At = aAt, .Read = std::move(aRead) };
	}

	/// Babysat, with the baseline read of `aBaseline` taken and the options set.
	auto babysat(const core::babysat_options& aOptions, const core::babysat_read& aBaseline = read()) -> core::babysitting_state
	{
		auto state = core::start_babysitting({ }, ref, true, true, { }, start).State;
		state      = core::set_babysat_options(std::move(state), ref, aOptions, start);
		state      = core::apply_babysat_observation(std::move(state), ref, observe(start + 10, aBaseline)).State;
		return state;
	}

	auto rerun(const core::babysat_rerun aRerun) -> core::babysat_options
	{
		auto options  = core::babysat_options{ };
		options.Rerun = aRerun;
		return options;
	}

	auto merging() -> core::babysat_options
	{
		auto options      = core::babysat_options{ };
		options.MergeBase = true;
		return options;
	}

	auto count(const std::vector<core::babysat_event>& aEvents, const babysat_decision aDecision, const babysat_reason aReason) -> std::size_t
	{
		return static_cast<std::size_t>(std::ranges::count_if(aEvents, [&](const core::babysat_event& aEvent) { return aEvent.Decision == aDecision && aEvent.Reason == aReason; }));
	}

	auto raises(const std::vector<core::babysat_event>& aEvents) -> std::size_t
	{
		return static_cast<std::size_t>(std::ranges::count(aEvents, babysat_decision::raise, &core::babysat_event::Decision));
	}

	auto pull_request(const core::babysitting_state& aState) -> const core::babysat_pull_request&
	{
		return aState.PullRequests.front();
	}

	auto newest(const core::babysitting_state& aState) -> std::string
	{
		return pull_request(aState).Log.back().Text;
	}

	auto logged(const core::babysitting_state& aState, const std::string_view aText) -> bool
	{
		return std::ranges::any_of(pull_request(aState).Log, [aText](const core::babysat_log_entry& aEntry) { return aEntry.Text.find(aText) != std::string::npos; });
	}

	auto with_check(core::babysat_read aRead, core::babysat_check aCheck) -> core::babysat_read
	{
		aRead.Checks = { std::move(aCheck) };
		return aRead;
	}

	void test_acts_are_off_and_the_grant_is_given_by_turning_one_on()
	{
		auto defaults      = core::babysat_options{ };
		defaults.Rerun     = core::babysat_rerun::any_failed;
		defaults.MergeBase = true;
		auto state         = core::start_babysitting({ }, ref, true, true, defaults, start).State;
		expect(pull_request(state).Options.Rerun == core::babysat_rerun::never && !pull_request(state).Options.MergeBase, "AC01: both acts are off for a newly babysat pull request");
		expect(!core::babysat_act_granted(state, ref, babysat_act_kind::rerun_check) && !core::babysat_act_granted(state, ref, babysat_act_kind::merge_base), "no grant while off");
		auto options  = core::babysat_options{ };
		options.Rerun = core::babysat_rerun::did_not_finish;
		state         = core::set_babysat_options(std::move(state), ref, options, start + 1);
		expect(newest(state) == "Rerun checks: Checks that did not finish. " + core::babysat_grant_words(core::babysat_rerun::did_not_finish), "turning Rerun checks on logs the grant's words");
		expect(core::babysat_grant_words(core::babysat_rerun::any_failed) == "BPR may rerun a failed required check on this pull request, once per check per commit.", "the RFC's words");
		options.MergeBase = true;
		state             = core::set_babysat_options(std::move(state), ref, options, start + 2);
		expect(newest(state).starts_with("Merge the base in: on. BPR may merge the base branch into this pull request's branch"), "turning Merge the base in on logs its grant's words");
		expect(core::babysat_act_granted(state, ref, babysat_act_kind::rerun_check) && core::babysat_act_granted(state, ref, babysat_act_kind::merge_base), "granted once on");

		const auto paused = core::pause_babysitting(state, true, start + 3);
		expect(!core::babysat_act_granted(paused, ref, babysat_act_kind::rerun_check) && !core::babysat_act_granted(paused, ref, babysat_act_kind::merge_base), "paused babysitting acts on nothing");
		const auto stopped = core::stop_babysitting(state, ref, start + 3);
		expect(!core::babysat_act_granted(stopped, ref, babysat_act_kind::rerun_check), "stopped babysitting acts on nothing");
		auto ended = core::apply_babysat_observation(state, ref, observe(start + 20, [] {
														 auto value  = read();
														 value.State = core::babysat_pull_request_state::merged;
														 return value;
													 }()));
		expect(!core::babysat_act_granted(ended.State, ref, babysat_act_kind::merge_base) && ended.Acts.empty(), "ended babysitting acts on nothing");
		const auto again = core::start_babysitting(std::move(ended.State), ref, true, true, defaults, start + 30).State;
		expect(!core::babysat_act_granted(again, ref, babysat_act_kind::rerun_check), "babysitting again starts with the acts off: the grant ended");

		const auto same = core::end_babysat_grants(state, "github.com", "octocat", start + 4);
		expect(same == state, "the same account keeps the grant");
		const auto other = core::end_babysat_grants(state, "github.com", "someone-else", start + 4);
		expect(!core::babysat_act_granted(other, ref, babysat_act_kind::rerun_check) && !core::babysat_act_granted(other, ref, babysat_act_kind::merge_base), "AC01: the grant ends when the account changes");
		expect(newest(other) == "Rerun checks and Merge the base in turned off: the account changed", "and the log says so");
		options.Rerun     = core::babysat_rerun::never;
		options.MergeBase = false;
		const auto off    = core::set_babysat_options(state, ref, options, start + 5);
		expect(newest(off) == "Merge the base in turned off" && !core::babysat_act_granted(off, ref, babysat_act_kind::rerun_check), "turning an act off ends its grant");
	}

	void test_a_check_that_did_not_finish_is_rerun_once()
	{
		auto       state    = babysat(rerun(core::babysat_rerun::did_not_finish));
		const auto timedOut = with_check(read(), check("build-linux", babysat_check_conclusion::did_not_finish));
		auto       applied  = core::apply_babysat_observation(std::move(state), ref, observe(start + 70, timedOut));
		expect(raises(applied.Events) == 0U, "AC02: a required check that timed out is not raised");
		expect(applied.Acts.size() == 1U && applied.Acts[0].Kind == babysat_act_kind::rerun_check && applied.Acts[0].Check == "build-linux" && applied.Acts[0].Rerun == "4242"
				   && applied.Acts[0].Head == head,
			   "AC02: its rerun is due");
		state = std::move(applied.State);
		expect(core::confirm_babysat_act(state, ref, applied.Acts[0], timedOut, core::babysat_local_commits::none, start + 71) == babysat_act_refusal::none, "the read just before confirms it");
		auto begun = core::begin_babysat_act(std::move(state), ref, applied.Acts[0], start + 72);
		state      = std::move(begun.State);
		expect(newest(state) == "Rerunning build-linux: it did not finish", "AC09: the log says what was done and why");
		state = core::settle_babysat_act(std::move(state), ref, applied.Acts[0], babysat_act_outcome::sent, babysat_act_refusal::none, start + 73).State;
		expect(core::confirm_babysat_act(state, ref, applied.Acts[0], timedOut, core::babysat_local_commits::none, start + 74) == babysat_act_refusal::already, "never sent twice");

		auto running = core::apply_babysat_observation(std::move(state), ref, observe(start + 130, with_check(read(), check("build-linux", babysat_check_conclusion::running))));
		expect(raises(running.Events) == 0U && running.Acts.empty(), "AC02: not raised while the rerun runs");
		expect(std::ranges::any_of(pull_request(running.State).Memory.Conditions, [](const core::babysat_condition& aCondition) { return aCondition.Reason == babysat_reason::rerunning && aCondition.Subject == "build-linux"; }),
			   "the row's condition says which check is being rerun");
		auto passed = core::apply_babysat_observation(std::move(running.State), ref, observe(start + 190, read()));
		expect(raises(passed.Events) == 0U && count(passed.Events, babysat_decision::quiet, babysat_reason::check_recovered) == 1U, "a rerun that passes is quiet");
	}

	void test_a_failing_conclusion_and_never_are_not_rerun()
	{
		auto failed = core::apply_babysat_observation(babysat(rerun(core::babysat_rerun::did_not_finish)), ref, observe(start + 70, with_check(read(), check("build-linux", babysat_check_conclusion::failed))));
		expect(failed.Acts.empty() && count(failed.Events, babysat_decision::raise, babysat_reason::failing) == 1U, "AC02: a failing conclusion is raised and not rerun under Checks that did not finish");
		auto never = core::apply_babysat_observation(babysat({ }), ref, observe(start + 70, with_check(read(), check("build-linux", babysat_check_conclusion::did_not_finish))));
		expect(never.Acts.empty() && count(never.Events, babysat_decision::raise, babysat_reason::did_not_finish) == 1U, "AC02: with Never nothing is rerun");
		expect(newest(never.State) == "Failing: build-linux did not finish", "and the raise is RFC-BPR-0138's");
		auto any = core::apply_babysat_observation(babysat(rerun(core::babysat_rerun::any_failed)), ref, observe(start + 70, with_check(read(), check("build-linux", babysat_check_conclusion::failed))));
		expect(any.Acts.size() == 1U && raises(any.Events) == 0U, "Any failed check, once reruns a failing conclusion");
		auto optional               = with_check(read(), check("lint", babysat_check_conclusion::did_not_finish));
		optional.Checks[0].Required = false;
		auto notRequired            = core::apply_babysat_observation(babysat(rerun(core::babysat_rerun::any_failed)), ref, observe(start + 70, optional));
		expect(notRequired.Acts.empty(), "a check that is not required is never rerun");
	}

	void test_a_check_failing_again_is_raised_and_not_rerun_again()
	{
		auto       state    = babysat(rerun(core::babysat_rerun::did_not_finish));
		const auto timedOut = with_check(read(), check("build-linux", babysat_check_conclusion::did_not_finish));
		auto       applied  = core::apply_babysat_observation(std::move(state), ref, observe(start + 70, timedOut));
		state               = core::begin_babysat_act(std::move(applied.State), ref, applied.Acts.at(0), start + 72).State;
		state               = core::settle_babysat_act(std::move(state), ref, applied.Acts[0], babysat_act_outcome::sent, babysat_act_refusal::none, start + 73).State;
		auto again          = core::apply_babysat_observation(std::move(state), ref, observe(start + 200, timedOut));
		expect(again.Acts.empty(), "AC03: not rerun a second time on that commit");
		expect(count(again.Events, babysat_decision::raise, babysat_reason::failed_again) == 1U && newest(again.State) == "Failing: build-linux failed again after a rerun",
			   "AC03: raised as having failed again");
		auto same = core::apply_babysat_observation(std::move(again.State), ref, observe(start + 260, timedOut));
		expect(raises(same.Events) == 0U && same.Acts.empty(), "said once");

		auto pushed  = timedOut;
		pushed.Head  = "ccccccc1111111111111111111111111111111111";
		auto newHead = core::apply_babysat_observation(std::move(same.State), ref, observe(start + 320, pushed));
		expect(newHead.Acts.size() == 1U && newHead.Acts[0].Head == pushed.Head, "a new commit may be rerun once more");

		auto onBase = core::apply_babysat_observation(babysat(rerun(core::babysat_rerun::any_failed)), ref,
													  observe(start + 70, with_check(read(), check("build-linux", babysat_check_conclusion::did_not_finish, "4242", babysat_check_conclusion::failed))));
		expect(onBase.Acts.empty() && raises(onBase.Events) == 0U, "AC03: a check also failing on the base branch's head is never rerun");
	}

	void test_no_rerun_offered_or_not_permitted_is_raised_with_why()
	{
		auto status = core::apply_babysat_observation(babysat(rerun(core::babysat_rerun::did_not_finish)), ref,
													  observe(start + 70, with_check(read(), check("ci/status", babysat_check_conclusion::did_not_finish, ""))));
		expect(status.Acts.empty() && count(status.Events, babysat_decision::raise, babysat_reason::did_not_finish) == 1U, "AC04: nothing is sent where the host offers no rerun, and the failure is raised");
		expect(newest(status.State) == "Failing: ci/status did not finish; not rerun: GitHub offers no rerun for it", "AC04: the reason is recorded");

		auto forbidden     = with_check(read(), check("build-linux", babysat_check_conclusion::did_not_finish));
		forbidden.MayRerun = false;
		auto refusedRead   = core::apply_babysat_observation(babysat(rerun(core::babysat_rerun::did_not_finish)), ref, observe(start + 70, forbidden));
		expect(refusedRead.Acts.empty() && newest(refusedRead.State) == "Failing: build-linux did not finish; not rerun: the account may not rerun checks here",
			   "AC04: an account the host refuses sends nothing, says why and raises");

		const auto timedOut = with_check(read(), check("build-linux", babysat_check_conclusion::did_not_finish));
		auto       applied  = core::apply_babysat_observation(babysat(rerun(core::babysat_rerun::did_not_finish)), ref, observe(start + 70, timedOut));
		auto       state    = core::begin_babysat_act(std::move(applied.State), ref, applied.Acts.at(0), start + 72).State;
		state               = core::settle_babysat_act(std::move(state), ref, applied.Acts[0], babysat_act_outcome::refused, babysat_act_refusal::refused, start + 73).State;
		expect(newest(state) == "build-linux not rerun: GitHub refused it", "a refusal is recorded in words");
		auto after = core::apply_babysat_observation(std::move(state), ref, observe(start + 74, timedOut));
		expect(after.Acts.empty() && count(after.Events, babysat_decision::raise, babysat_reason::did_not_finish) == 1U
				   && newest(after.State) == "Failing: build-linux did not finish; not rerun: GitHub refused it",
			   "and raised on the read after; nothing is retried");

		auto declined = core::apply_babysat_observation(babysat(rerun(core::babysat_rerun::did_not_finish)), ref, observe(start + 70, timedOut));
		auto moved    = timedOut;
		moved.Checks  = { check("build-linux", babysat_check_conclusion::did_not_finish, "4343") };
		expect(core::confirm_babysat_act(declined.State, ref, declined.Acts.at(0), moved, core::babysat_local_commits::none, start + 71) == babysat_act_refusal::changed,
			   "a rerun GitHub now names differently is not sent");
	}

	void test_a_lost_answer_is_never_sent_again()
	{
		for (const auto kind : { babysat_act_kind::rerun_check, babysat_act_kind::merge_base }) {
			const auto rerunning = kind == babysat_act_kind::rerun_check;
			const auto due       = rerunning ? with_check(read(), check("build-linux", babysat_check_conclusion::did_not_finish)) : behind();
			auto       options   = rerunning ? rerun(core::babysat_rerun::did_not_finish) : merging();
			auto       applied   = core::apply_babysat_observation(babysat(options), ref, observe(start + 70, due));
			expect(applied.Acts.size() == 1U, "an act is due");
			auto state = core::begin_babysat_act(std::move(applied.State), ref, applied.Acts[0], start + 72).State;
			state      = core::settle_babysat_act(std::move(state), ref, applied.Acts[0], babysat_act_outcome::lost, babysat_act_refusal::unavailable, start + 73).State;
			expect(newest(state).starts_with("GitHub's answer was lost: "), "AC08: a lost answer is logged");
			expect(core::confirm_babysat_act(state, ref, applied.Acts[0], due, core::babysat_local_commits::none, start + 74) == babysat_act_refusal::already, "AC08: and never sent again");
			auto next = core::apply_babysat_observation(std::move(state), ref, observe(start + 75, due));
			expect(next.Acts.empty(), "AC08: no read makes it due again");
		}
	}

	void test_merge_the_base_in_when_it_is_the_last_thing_in_the_way()
	{
		auto applied = core::apply_babysat_observation(babysat(merging()), ref, observe(start + 70, behind()));
		expect(applied.Acts.size() == 1U && applied.Acts[0].Kind == babysat_act_kind::merge_base && applied.Acts[0].Head == head && applied.Acts[0].BaseHead == base1,
			   "AC05: with every condition holding the merge is due, naming the head it expects");
		expect(raises(applied.Events) == 0U, "and nothing is raised");
		expect(core::confirm_babysat_act(applied.State, ref, applied.Acts[0], behind(), core::babysat_local_commits::pushed, start + 71) == babysat_act_refusal::none, "a fresh read confirms it");
		auto moved = behind();
		moved.Head = "ddddddd1111111111111111111111111111111111";
		expect(core::confirm_babysat_act(applied.State, ref, applied.Acts[0], moved, core::babysat_local_commits::none, start + 71) == babysat_act_refusal::changed,
			   "AC06: a head that moved between the reads leaves the branch alone");
		expect(core::confirm_babysat_act(applied.State, ref, applied.Acts[0], behind(), core::babysat_local_commits::unpushed, start + 71) == babysat_act_refusal::local_commits,
			   "AC05: unpushed local commits");
		expect(core::confirm_babysat_act(applied.State, ref, applied.Acts[0], behind(), core::babysat_local_commits::unknown, start + 71) == babysat_act_refusal::local_commits,
			   "local commits that cannot be told");
		auto state = core::begin_babysat_act(std::move(applied.State), ref, applied.Acts[0], start + 72).State;
		expect(newest(state) == "Merging main in: being behind was the last thing in the way", "AC09: what was done and why");
		state        = core::settle_babysat_act(std::move(state), ref, applied.Acts[0], babysat_act_outcome::sent, babysat_act_refusal::none, start + 73).State;
		auto merged  = behind();
		merged.Head  = "eeeeeee1111111111111111111111111111111111";
		merged.Merge = core::queue_merge_state::blocked;
		auto after   = core::apply_babysat_observation(std::move(state), ref, observe(start + 130, merged));
		expect(raises(after.Events) == 0U && count(after.Events, babysat_decision::quiet, babysat_reason::merged_base) == 1U && newest(after.State) == "Merged main in: head eeeeeee",
			   "afterwards nothing is raised and the log names the merge commit");
	}

	void test_merge_the_base_in_one_condition_missing_at_a_time()
	{
		struct missing
		{
			std::string_view                         What;
			std::function<void(core::babysat_read&)> Change;
			std::string_view                         Raise;
		};
		const auto cases = std::vector<missing>{
			{ "a pending required check", [](core::babysat_read& aRead) { aRead.Checks                = { check("build-linux", babysat_check_conclusion::running) }; }, "" },
			{ "a failed required check", [](core::babysat_read& aRead) { aRead.Checks                 = { check("build-linux", babysat_check_conclusion::failed) }; }, "Failing: build-linux" },
			{ "no approval", [](core::babysat_read& aRead) { aRead.Decision                           = core::queue_review_decision::review_required; }, "" },
			{ "a draft", [](core::babysat_read& aRead) { aRead.Draft                                  = true; }, "Blocked: main must be merged in" },
			{ "approvals dismissed on push", [](core::babysat_read& aRead) { aRead.DismissesApprovals = true; },
			  "Blocked: main must be merged in; not merged in: approvals are dismissed on push" },
			{ "that rule unreadable", [](core::babysat_read& aRead) { aRead.DismissesApprovals = std::nullopt; },
			  "Blocked: main must be merged in; not merged in: whether approvals are dismissed on push cannot be read" },
		};
		for (const auto& item : cases) {
			auto value = behind();
			item.Change(value);
			auto applied = core::apply_babysat_observation(babysat(merging()), ref, observe(start + 70, value));
			expect(applied.Acts.empty(), std::string{ "AC05: nothing is sent with " } + std::string(item.What));
			expect(item.Raise.empty() || logged(applied.State, item.Raise), std::string{ "AC05: the reason is raised or noted with " } + std::string(item.What));
		}
		auto conflicting  = behind();
		conflicting.Merge = core::queue_merge_state::conflicts;
		auto conflict     = core::apply_babysat_observation(babysat(merging()), ref, observe(start + 70, conflicting));
		expect(conflict.Acts.empty() && count(conflict.Events, babysat_decision::raise, babysat_reason::conflicts) == 1U, "AC05: a conflict sends nothing and raises");
		auto none     = behind();
		none.Decision = core::queue_review_decision::none;
		expect(core::apply_babysat_observation(babysat(merging()), ref, observe(start + 70, none)).Acts.size() == 1U, "no review required counts as approved");
		auto off = core::apply_babysat_observation(babysat({ }), ref, observe(start + 70, behind()));
		expect(off.Acts.empty() && newest(off.State) == "Blocked: main must be merged in", "D05: by default it asks");
	}

	void test_once_per_base_head_and_six_in_a_day()
	{
		auto state = babysat(merging());
		auto when  = start + 100;
		auto heads = std::vector<std::string>{ };
		for (int index = 0; index < 6; ++index) {
			auto value     = behind();
			value.Head     = std::string(40U, static_cast<char>('a' + index));
			value.BaseHead = std::string(40U, static_cast<char>('m' + index));
			auto applied   = core::apply_babysat_observation(std::move(state), ref, observe(when, value));
			expect(applied.Acts.size() == 1U, "AC07: each new base head merges in once more");
			state     = core::begin_babysat_act(std::move(applied.State), ref, applied.Acts[0], when + 1).State;
			state     = core::settle_babysat_act(std::move(state), ref, applied.Acts[0], babysat_act_outcome::sent, babysat_act_refusal::none, when + 2).State;
			auto same = core::apply_babysat_observation(std::move(state), ref, observe(when + 60, value));
			expect(same.Acts.empty(), "AC07: the same base head never twice");
			state = std::move(same.State);
			when += 3600;
		}
		auto seventh     = behind();
		seventh.Head     = std::string(40U, 'z');
		seventh.BaseHead = std::string(40U, 'y');
		auto blocked     = core::apply_babysat_observation(std::move(state), ref, observe(when, seventh));
		expect(blocked.Acts.empty(), "AC07: a seventh update within 24 hours is not sent");
		expect(count(blocked.Events, babysat_decision::raise, babysat_reason::merge_limit) == 1U && newest(blocked.State) == "Blocked: main was merged in 6 times in 24 hours; not merging it again until you look",
			   "AC07: and raises Blocked");
		expect(pull_request(blocked.State).Memory.MergeBlocked, "it stops acting");
		auto later = core::apply_babysat_observation(std::move(blocked.State), ref, observe(when + core::babysat_merge_window_seconds, seventh));
		expect(later.Acts.empty(), "until I look, even a day later");
		auto looked = core::look_at_babysat(std::move(later.State), ref, when + core::babysat_merge_window_seconds + 1);
		auto resume = core::apply_babysat_observation(std::move(looked), ref, observe(when + core::babysat_merge_window_seconds + 60, seventh));
		expect(resume.Acts.size() == 1U, "after I look it acts again, within the limit");
	}

	void test_paused_or_another_account_decides_no_act()
	{
		auto state  = core::pause_babysitting(babysat(rerun(core::babysat_rerun::did_not_finish)), true, start + 20);
		auto paused = core::apply_babysat_observation(state, ref, observe(start + 70, with_check(read(), check("build-linux", babysat_check_conclusion::did_not_finish))));
		expect(paused.Acts.empty() && paused.Events.empty(), "AC01: paused babysitting decides no act");
		const auto act = core::babysat_act{ .Kind = babysat_act_kind::rerun_check, .Head = head, .Check = "build-linux", .Rerun = "4242" };
		expect(core::confirm_babysat_act(state, ref, act, with_check(read(), check("build-linux", babysat_check_conclusion::did_not_finish)), core::babysat_local_commits::none, start + 71)
				   == babysat_act_refusal::no_grant,
			   "AC01: nor confirms one");
	}

	void test_deterministic()
	{
		const auto run = [] {
			auto state   = babysat(rerun(core::babysat_rerun::any_failed));
			auto applied = core::apply_babysat_observation(std::move(state), ref, observe(start + 70, with_check(read(), check("build-linux", babysat_check_conclusion::failed))));
			return applied.State;
		};
		expect(run() == run(), "equal inputs give equal acts and logs");
	}
} // namespace

auto main() -> int
{
	test_acts_are_off_and_the_grant_is_given_by_turning_one_on();
	test_a_check_that_did_not_finish_is_rerun_once();
	test_a_failing_conclusion_and_never_are_not_rerun();
	test_a_check_failing_again_is_raised_and_not_rerun_again();
	test_no_rerun_offered_or_not_permitted_is_raised_with_why();
	test_a_lost_answer_is_never_sent_again();
	test_merge_the_base_in_when_it_is_the_last_thing_in_the_way();
	test_merge_the_base_in_one_condition_missing_at_a_time();
	test_once_per_base_head_and_six_in_a_day();
	test_paused_or_another_account_decides_no_act();
	test_deterministic();
	std::cout << "babysitting-acts-tests:pass\n";
	return EXIT_SUCCESS;
}
