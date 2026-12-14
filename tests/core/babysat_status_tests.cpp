/// \file
/// \brief RFC-BPR-0144 ([[BPR-2567]]). A babysat pull request's status and its
/// one button, decided by the core without Qt, a clock, a provider or an
/// agent run: one test per row of the button table, what the status says,
/// the count of raised and unseen pull requests, and the three pressed writes
/// confirmed on a fresh read and never sent twice after a lost answer.

#include "bpr/core/babysat_status.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr;
	using core::babysat_act_kind;
	using core::babysat_act_outcome;
	using core::babysat_act_refusal;
	using core::babysat_button;
	using core::babysat_check_conclusion;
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
		value.HeadPushedAt       = start - 60;
		value.Checks             = { check("build-linux", babysat_check_conclusion::passed) };
		value.Merge              = core::queue_merge_state::blocked;
		value.Decision           = core::queue_review_decision::review_required;
		value.AwaitingReply      = 0U;
		value.MayRerun           = true;
		value.DismissesApprovals = false;
		return value;
	}

	auto approval(std::string aLogin, const std::int64_t aAt) -> core::babysat_activity
	{
		return { .Id = "review-" + aLogin + std::to_string(aAt), .Login = std::move(aLogin), .Kind = core::babysat_activity_kind::approval, .Mine = false, .Bot = false, .At = aAt };
	}

	/// Approved by alice and green.
	auto approved() -> core::babysat_read
	{
		auto value     = read();
		value.Decision = core::queue_review_decision::approved;
		value.Activity = { approval("alice", start - 30) };
		value.Merge    = core::queue_merge_state::clean;
		return value;
	}

	auto observe(const std::int64_t aAt, core::babysat_read aRead) -> core::babysat_observation
	{
		return { .At = aAt, .Read = std::move(aRead) };
	}

	/// Babysat, with the baseline read of `aBaseline` taken.
	auto babysat(const core::babysat_read& aBaseline = read()) -> core::babysitting_state
	{
		auto state = core::start_babysitting({ }, ref, true, true, { }, start).State;
		return core::apply_babysat_observation(std::move(state), ref, observe(start + 10, aBaseline)).State;
	}

	/// Babysat, then `aRead` observed at `aAt`.
	auto after(const core::babysat_read& aRead, const std::int64_t aAt = start + 70, const core::babysat_read& aBaseline = read()) -> core::babysitting_state
	{
		return core::apply_babysat_observation(babysat(aBaseline), ref, observe(aAt, aRead)).State;
	}

	auto status(const core::babysitting_state& aState, const std::optional<core::babysat_read>& aRead, const std::vector<core::babysat_prepared_answer>& aAnswers = { },
				const core::babysat_response& aResponse = { }, const std::int64_t aNow = start + 80) -> core::babysat_status
	{
		return core::babysat_status_of(aState.PullRequests.front(), aRead, aAnswers, aResponse, std::nullopt, aNow);
	}

	auto failed(const babysat_check_conclusion aConclusion = babysat_check_conclusion::failed) -> core::babysat_read
	{
		auto value   = read();
		value.Checks = { check("build-linux", aConclusion) };
		return value;
	}

	auto verdict(const core::babysat_failure_verdict aVerdict) -> core::babysat_prepared_answer
	{
		return { .Kind = core::babysat_preparation_kind::check_failure, .Subject = "build-linux", .Head = head, .Verdict = aVerdict, .Summary = "the runner lost its network", .Text = "In full: the runner lost its network during npm ci." };
	}

	auto contains(const std::vector<std::string>& aLines, const std::string_view aText) -> bool
	{
		return std::ranges::any_of(aLines, [aText](const std::string& aLine) { return aLine.find(aText) != std::string::npos; });
	}

	auto wrong(const core::babysat_status& aStatus, const std::string_view aText) -> const core::babysat_status_line*
	{
		const auto found = std::ranges::find_if(aStatus.Wrong, [aText](const core::babysat_status_line& aLine) { return aLine.Text.find(aText) != std::string::npos; });
		return found == aStatus.Wrong.end() ? nullptr : &*found;
	}

	// --- The table, row by row (AC02) -----------------------------------------

	void test_a_check_that_did_not_finish_is_rerun()
	{
		const auto now   = failed(babysat_check_conclusion::did_not_finish);
		const auto shown = status(after(now), now);
		expect(shown.Raised && shown.Raise == babysat_reason::did_not_finish, "AC02: a required check that did not finish is raised");
		expect(shown.Button == babysat_button::rerun, "AC02: its button is Rerun");
		expect(shown.Act == core::babysat_act{ .Kind = babysat_act_kind::rerun_check, .Head = head, .Check = "build-linux", .Rerun = "4242", .Pressed = true }, "Rerun sends the rerun of that check, pressed");
		expect(shown.Will == "Reruns the failed jobs of build-linux on GitHub, once.", "what the button will do, in a line");
		expect(wrong(shown, "build-linux did not finish") != nullptr, "what is wrong names the check");
	}

	void test_a_failure_the_agent_says_is_flaky_or_unrelated_is_rerun()
	{
		const auto now = failed();
		for (const auto said : { core::babysat_failure_verdict::flaky, core::babysat_failure_verdict::unrelated }) {
			const auto shown = status(after(now), now, { verdict(said) });
			expect(shown.Button == babysat_button::rerun && shown.Act && shown.Act->Kind == babysat_act_kind::rerun_check, "AC02: the agent says flaky or unrelated: Rerun");
			const auto* claim = wrong(shown, "The agent says");
			expect(claim != nullptr && claim->Claim && claim->Full == "In full: the runner lost its network during npm ci.", "AC01: the prepared answer is shown as the agent's claim and opens in full");
		}
	}

	void test_a_failure_this_change_caused_or_with_no_answer_is_fixed()
	{
		const auto now      = failed();
		auto       prepared = after(now);
		prepared.Preparations.push_back({ .Ref = ref, .Kind = core::babysat_preparation_kind::check_failure, .Subject = "build-linux", .Head = head, .StartedAt = start + 30, .Outcome = core::babysat_preparation_outcome::answered, .Answer = "**Flaky.** Runner disconnected." });
		const auto selected = [&] { return core::babysat_status_with_workflow(prepared, prepared.PullRequests.front(), now, { }, std::nullopt, start + 80).Button; };
		expect(selected() == babysat_button::rerun, "the stored verdict on this head offers Rerun");
		prepared.Preparations.front().Discarded = true;
		expect(selected() == babysat_button::fix_failure, "discarded answers offer no write");
		const auto caused = status(after(now), now, { verdict(core::babysat_failure_verdict::caused) });
		expect(caused.Button == babysat_button::fix_failure && !caused.Act, "AC02: the agent says this change caused it: Fix the failure, which writes nothing");
		const auto* claim = wrong(caused, "The agent says this change caused it");
		expect(claim != nullptr && claim->Claim, "the diagnosis is the agent's claim");
		const auto none = status(after(now), now);
		expect(none.Button == babysat_button::fix_failure && none.Will == "Opens Fix the failure on build-linux in Address feedback.", "AC02: no answer: Fix the failure");
		auto other       = verdict(core::babysat_failure_verdict::flaky);
		other.Head       = base1;
		const auto stale = status(after(now), now, { other });
		expect(stale.Button == babysat_button::fix_failure, "an answer about another head does not decide the button");
	}

	void test_returned_is_addressed()
	{
		auto now          = read();
		now.Decision      = core::queue_review_decision::changes_requested;
		now.AwaitingReply = 2U;
		now.Activity      = { { .Id = "r1", .Login = "alice", .Kind = core::babysat_activity_kind::changes_requested, .Mine = false, .Bot = false, .At = start + 40 } };
		const auto shown  = status(after(now), now, { { .Kind = core::babysat_preparation_kind::evaluate_feedback, .Subject = { }, .Head = head, .Verdict = { }, .Summary = "fix 2, answer 1", .Text = "full" } });
		expect(shown.Raise == babysat_reason::returned && shown.Button == babysat_button::address_feedback && !shown.Act, "AC02: Returned: Address feedback");
		expect(wrong(shown, "Returned: alice requested changes; 2 conversations await your reply") != nullptr, "what is wrong says who returned it");
		const auto* proposal = wrong(shown, "The agent's proposal: fix 2, answer 1");
		expect(proposal != nullptr && proposal->Claim, "the prepared proposal is the agent's claim");
	}

	void test_the_workflow_raises_only_on_its_own_completion()
	{
		auto       state    = babysat();
		auto&      pull     = state.PullRequests.front();
		const auto running  = core::babysat_workflow{ .Ref = ref, .Head = head, .Running = true };
		auto       done     = running;
		done.Running        = false;
		done.Response.Stage = core::babysat_response_stage::proposal_ready;
		const auto count    = pull.Log.size();
		expect(core::finish_babysat_workflow(pull, running, done, true, start + 20).empty(), "a proposal already in front stays quiet");
		auto stale = done;
		stale.Head = base1;
		expect(core::finish_babysat_workflow(pull, running, stale, false, start + 20).empty(), "a different head cannot complete the run");
		stale = done;
		stale.Ref.Number += 1;
		expect(core::finish_babysat_workflow(pull, running, stale, false, start + 20).empty(), "another pull request cannot complete the run");
		expect(core::finish_babysat_workflow(pull, done, done, false, start + 20).empty(), "a projection is not a completion");
		expect(pull.Log.size() == count, "no quiet or unrelated completion changes the log");
		expect(core::finish_babysat_workflow(pull, running, done, false, start + 20).find("proposal") != std::string::npos && core::babysat_raised_unseen(pull), "an away proposal raises");
		const auto shown = core::babysat_status_with_workflow(state, pull, read(), std::span{ &done, 1U }, std::nullopt, start + 21);
		expect(shown.Raised && shown.Button == babysat_button::address_feedback && !shown.Act, "a pending decision offers no write");
		done.Response.Stage   = core::babysat_response_stage::result_ready;
		done.Response.Files   = 3U;
		done.Response.Replies = 7U;
		expect(core::finish_babysat_workflow(pull, running, done, false, start + 30).find("3 files changed and 7 replies drafted") != std::string::npos, "an away result raises with the actual counts");
		done.Response.Stage = core::babysat_response_stage::published;
		expect(core::finish_babysat_workflow(pull, running, done, false, start + 40).empty() && pull.Log.size() == count + 2U, "publication never raises");
	}

	void test_a_proposal_or_result_waiting_is_addressed()
	{
		const auto quiet    = babysat();
		const auto proposal = status(quiet, read(), { }, { .Stage = core::babysat_response_stage::proposal_ready, .Files = 0U, .Replies = 0U, .Questions = 2U });
		expect(proposal.Button == babysat_button::address_feedback && proposal.Will == "Opens Address feedback on the proposal.", "AC02: a proposal waiting: Address feedback, opening on it");
		expect(wrong(proposal, "A proposal is ready: 2 questions need your answer") != nullptr, "what is ready");
		const auto result = status(quiet, read(), { }, { .Stage = core::babysat_response_stage::result_ready, .Files = 3U, .Replies = 7U, .Questions = 0U });
		expect(result.Button == babysat_button::address_feedback && wrong(result, "3 files changed and 7 replies drafted, ready for you to publish") != nullptr, "AC02: a result waiting: Address feedback");
		expect(contains(result.Standing, "Response: 3 files changed and 7 replies drafted, ready to publish"), "AC01: where the response stands");
	}

	void test_behind_a_base_that_must_be_merged_in_is_merged()
	{
		auto now         = approved();
		now.Merge        = core::queue_merge_state::behind;
		const auto shown = status(after(now), now);
		expect(shown.Raise == babysat_reason::must_merge_base && shown.Button == babysat_button::merge_base, "AC02: Blocked behind the base: Merge the base in");
		expect(shown.Act == core::babysat_act{ .Kind = babysat_act_kind::merge_base, .Head = head, .BaseHead = base1, .Pressed = true }, "it merges that base head into that head");
		expect(shown.Will == "Merges main into the branch on GitHub, never a rebase. Checks run again; approvals stay.", "AC03: what it will cost, stated beforehand");
		auto dismissing               = now;
		dismissing.DismissesApprovals = true;
		expect(status(after(dismissing), dismissing).Will == "Merges main into the branch on GitHub, never a rebase. Checks run again, and alice's approval will be dismissed.",
			   "AC03: an approval dismissed, where the repository does that");
		auto unknown               = now;
		unknown.DismissesApprovals = std::nullopt;
		expect(status(after(unknown), unknown).Will.ends_with("alice's approval may be dismissed: whether the repository dismisses approvals cannot be read."), "an unreadable rule is said");
	}

	void test_a_conflict_is_opened()
	{
		auto now         = read();
		now.Merge        = core::queue_merge_state::conflicts;
		const auto shown = status(after(now), now);
		expect(shown.Raise == babysat_reason::conflicts && shown.Button == babysat_button::open_conflict && !shown.Act, "AC02: Blocked by a conflict: Open the conflict, which writes nothing");
		expect(contains(shown.Standing, "Branch: conflicts with main"), "where the branch stands");
	}

	void test_still_waiting_asks_again()
	{
		auto baseline             = read();
		baseline.AwaitedReviewers = { "carol", "bob" };
		const auto later          = start + 4 * day;
		const auto state          = after(baseline, later, baseline);
		const auto shown          = status(state, baseline, { }, { }, later + 60);
		expect(shown.Raise == babysat_reason::still_waiting && shown.Button == babysat_button::ask_again, "AC02: Still waiting: Ask again");
		expect(shown.Act == core::babysat_act{ .Kind = babysat_act_kind::ask_again, .Head = head, .Reviewers = { "bob", "carol" }, .Pressed = true }, "Ask again asks the awaited reviewers, sorted");
		expect(shown.Will == "Asks bob and carol again for their reviews.", "what it will do");
		expect(wrong(shown, "Waiting on carol and bob for 4 d 0 h") != nullptr, "who, and for how long");
	}

	void test_ready_opens_on_github()
	{
		const auto now   = approved();
		const auto shown = status(after(now), now);
		expect(shown.Raise == babysat_reason::ready && shown.Button == babysat_button::open_on_github && !shown.Act, "AC02: Ready: Open on GitHub; merging stays outside");
		expect(contains(shown.Standing, "Reviews: approved by alice"), "approvers");
		expect(contains(shown.Standing, "Checks: 1 passed"), "and checks");
	}

	void test_not_watched_checks_now()
	{
		auto state = babysat();
		for (const auto at : { start + 100, start + 100 + 31 * 60 }) {
			state = core::apply_babysat_observation(std::move(state), ref, { .At = at, .Read = std::nullopt, .Failure = core::babysat_read_failure::unreachable }).State;
		}
		const auto shown = status(state, std::nullopt, { }, { }, start + 100 + 32 * 60);
		expect(shown.Raise == babysat_reason::not_watched && shown.Button == babysat_button::check_now, "AC02: Not watched: Check now");
		expect(wrong(shown, "Not watched: GitHub could not be read for 32 min") != nullptr, "why");
	}

	void test_one_primary_button_and_the_order_of_rows()
	{
		// A conflict and a failure: the conflict first, one button only.
		auto now         = failed();
		now.Merge        = core::queue_merge_state::conflicts;
		const auto shown = status(after(now), now);
		expect(shown.Button == babysat_button::open_conflict && wrong(shown, "Conflicts with main") != nullptr && wrong(shown, "build-linux failed") != nullptr,
			   "AC01: what is wrong lists every raise and exactly one button answers the first");
		// Nothing raised: Check now is the button.
		const auto quiet = status(babysat(), read());
		expect(!quiet.Raised && quiet.Wrong.empty() && quiet.Button == babysat_button::check_now, "nothing raised: Check now");
		expect(contains(quiet.Standing, "Response: none started") && contains(quiet.Standing, "Branch: not behind main") && contains(quiet.Standing, "Reviews: none yet"),
			   "AC01: where it stands, with its response, from observed facts");
		const auto moved = core::babysat_status_of(babysat().PullRequests.front(), read(), { }, { }, core::authored_next_move::waiting, start + 80);
		expect(moved.Standing.front() == "Move: Waiting on reviewers", "its move first");
		// A write's button without a read reads first.
		const auto unread = status(after(failed(babysat_check_conclusion::did_not_finish)), std::nullopt);
		expect(unread.Button == babysat_button::check_now && !unread.Act && contains(unread.Standing, "Not read yet"), "a write is never offered on a read that is not there");
	}

	void test_deterministic()
	{
		const auto now = failed();
		expect(status(after(now), now, { verdict(core::babysat_failure_verdict::flaky) }) == status(after(now), now, { verdict(core::babysat_failure_verdict::flaky) }),
			   "equal inputs give equal statuses");
	}

	// --- Obvious (AC08) --------------------------------------------------------

	void test_the_count_of_raised_and_unseen()
	{
		auto state = after(failed());
		expect(core::babysat_raised_unseen_count(state) == 1U, "AC08: a raise not looked at counts");
		state = core::look_at_babysat(std::move(state), ref, start + 90);
		expect(core::babysat_raised_unseen_count(state) == 0U, "AC08: and clears when I look");
		auto other   = ref;
		other.Number = 18;
		state        = core::start_babysitting(std::move(state), other, true, true, { }, start + 91).State;
		state        = core::apply_babysat_observation(std::move(state), other, observe(start + 92, read())).State;
		state        = core::apply_babysat_observation(std::move(state), other, observe(start + 150, [] {
													auto value  = read();
													value.Merge = core::queue_merge_state::conflicts;
													return value;
													   }()))
						   .State;
		expect(core::babysat_raised_unseen_count(state) == 1U, "a second pull request raised later counts");
		state = core::apply_babysat_observation(std::move(state), other, observe(start + 210, read())).State;
		expect(core::babysat_raised_unseen_count(state) == 0U, "a raise withdrawn before I looked no longer counts");
		expect(core::babysat_raised_unseen_count(babysat()) == 0U, "the quiet baseline counts nothing");
	}

	// --- Pressed writes (AC03) -------------------------------------------------

	void test_a_pressed_rerun_is_confirmed_on_a_fresh_read_and_never_sent_twice_after_a_lost_answer()
	{
		const auto now   = failed();
		auto       state = after(now);
		const auto act   = *status(state, now, { verdict(core::babysat_failure_verdict::flaky) }).Act;
		expect(core::confirm_babysat_press(state, ref, act, now, core::babysat_local_commits::none) == babysat_act_refusal::none, "AC03: the fresh read confirms the press");
		expect(core::confirm_babysat_act(state, ref, act, now, core::babysat_local_commits::none, start + 90) == babysat_act_refusal::no_grant, "a press is never babysitting's own act");
		expect(core::confirm_babysat_press(state, ref, act, failed(babysat_check_conclusion::running), core::babysat_local_commits::none) == babysat_act_refusal::changed, "a check that is running again is not rerun");
		auto moved = now;
		moved.Head = base1;
		expect(core::confirm_babysat_press(state, ref, act, moved, core::babysat_local_commits::none) == babysat_act_refusal::changed, "a moved head declines it");
		auto forbidden     = now;
		forbidden.MayRerun = false;
		expect(core::confirm_babysat_press(state, ref, act, forbidden, core::babysat_local_commits::none) == babysat_act_refusal::not_permitted, "not permitted");
		state = core::begin_babysat_act(std::move(state), ref, act, start + 91).State;
		expect(state.PullRequests.front().Log.back().Text == "You pressed Rerun: build-linux", "the log says I pressed it");
		state = core::settle_babysat_act(std::move(state), ref, act, babysat_act_outcome::lost, babysat_act_refusal::unavailable, start + 92).State;
		expect(state.PullRequests.front().Log.back().Text == "GitHub's answer was lost: rerunning build-linux is not sent again", "a lost answer is said");
		expect(core::confirm_babysat_press(state, ref, act, now, core::babysat_local_commits::none) == babysat_act_refusal::already, "AC03: never sent twice after a lost answer");
	}

	void test_a_pressed_merge_is_sent_though_an_approval_will_be_dismissed()
	{
		auto now               = approved();
		now.Merge              = core::queue_merge_state::behind;
		now.DismissesApprovals = true;
		auto       state       = after(now);
		const auto shown       = status(state, now);
		expect(shown.Will.ends_with("alice's approval will be dismissed."), "the status said an approval would be dismissed");
		const auto act = *shown.Act;
		expect(core::confirm_babysat_press(state, ref, act, now, core::babysat_local_commits::none) == babysat_act_refusal::none, "AC03: a pressed merge whose status said so is sent");
		expect(core::confirm_babysat_press(state, ref, act, now, core::babysat_local_commits::unpushed) == babysat_act_refusal::local_commits, "a local draft's unpushed commits still hold it back");
		auto advanced     = now;
		advanced.BaseHead = std::string(40U, 'c');
		expect(core::confirm_babysat_press(state, ref, act, advanced, core::babysat_local_commits::none) == babysat_act_refusal::changed, "a base that moved declines it");
		for (auto index = 0; index < 8; ++index) {
			state = core::begin_babysat_act(std::move(state), ref, act, start + 100 + index).State;
			state = core::settle_babysat_act(std::move(state), ref, act, babysat_act_outcome::sent, babysat_act_refusal::none, start + 100 + index).State;
		}
		expect(core::confirm_babysat_press(state, ref, act, now, core::babysat_local_commits::none) == babysat_act_refusal::none, "a press has no daily limit");
		state = core::begin_babysat_act(std::move(state), ref, act, start + 120).State;
		state = core::settle_babysat_act(std::move(state), ref, act, babysat_act_outcome::lost, babysat_act_refusal::unavailable, start + 121).State;
		expect(core::confirm_babysat_press(state, ref, act, now, core::babysat_local_commits::none) == babysat_act_refusal::already, "AC03: never sent twice after a lost answer");
	}

	void test_a_pressed_ask_again()
	{
		auto baseline             = read();
		baseline.AwaitedReviewers = { "bob" };
		const auto later          = start + 4 * day;
		auto       state          = after(baseline, later, baseline);
		const auto act            = *status(state, baseline, { }, { }, later + 60).Act;
		expect(core::confirm_babysat_press(state, ref, act, baseline, core::babysat_local_commits::none) == babysat_act_refusal::none, "AC03: confirmed while bob is awaited");
		auto reviewed             = baseline;
		reviewed.AwaitedReviewers = { };
		expect(core::confirm_babysat_press(state, ref, act, reviewed, core::babysat_local_commits::none) == babysat_act_refusal::changed, "bob reviewed meanwhile: not sent");
		state = core::begin_babysat_act(std::move(state), ref, act, later + 70).State;
		expect(state.PullRequests.front().Log.back().Text == "You pressed Ask again: bob", "the log says I pressed it");
		state = core::settle_babysat_act(std::move(state), ref, act, babysat_act_outcome::refused, babysat_act_refusal::refused, later + 71).State;
		expect(state.PullRequests.front().Log.back().Text == "Ask again: bob not sent: GitHub refused it", "a refusal is said");
		expect(core::confirm_babysat_press(state, ref, act, baseline, core::babysat_local_commits::none) == babysat_act_refusal::none, "a refused press may be pressed again");
		state = core::begin_babysat_act(std::move(state), ref, act, later + 80).State;
		state = core::settle_babysat_act(std::move(state), ref, act, babysat_act_outcome::lost, babysat_act_refusal::unavailable, later + 81).State;
		expect(core::confirm_babysat_press(state, ref, act, baseline, core::babysat_local_commits::none) == babysat_act_refusal::already, "AC03: never sent twice after a lost answer");
		const auto declined = core::decline_babysat_press(state, ref, act, babysat_act_refusal::changed, later + 90).State;
		expect(declined.PullRequests.front().Log.back().Text == "Ask again: bob not sent: it changed just before" && declined.PullRequests.front().Memory.Acts == state.PullRequests.front().Memory.Acts,
			   "a declined press is logged and records nothing");
	}

	void test_a_declined_press_leaves_babysittings_own_rerun_alone()
	{
		auto options       = core::babysat_options{ };
		options.Rerun      = core::babysat_rerun::any_failed;
		auto state         = core::start_babysitting({ }, ref, true, true, { }, start).State;
		state              = core::set_babysat_options(std::move(state), ref, options, start);
		state              = core::apply_babysat_observation(std::move(state), ref, observe(start + 10, read())).State;
		const auto act     = core::babysat_act{ .Kind = babysat_act_kind::rerun_check, .Head = head, .Check = "build-linux", .Rerun = "4242", .Pressed = true };
		state              = core::decline_babysat_press(std::move(state), ref, act, babysat_act_refusal::changed, start + 20).State;
		const auto applied = core::apply_babysat_observation(std::move(state), ref, observe(start + 70, failed()));
		expect(applied.Acts.size() == 1U && !applied.Acts.front().Pressed, "babysitting's own rerun is still due");
	}
} // namespace

auto main() -> int
{
	test_a_check_that_did_not_finish_is_rerun();
	test_a_failure_the_agent_says_is_flaky_or_unrelated_is_rerun();
	test_a_failure_this_change_caused_or_with_no_answer_is_fixed();
	test_returned_is_addressed();
	test_the_workflow_raises_only_on_its_own_completion();
	test_a_proposal_or_result_waiting_is_addressed();
	test_behind_a_base_that_must_be_merged_in_is_merged();
	test_a_conflict_is_opened();
	test_still_waiting_asks_again();
	test_ready_opens_on_github();
	test_not_watched_checks_now();
	test_one_primary_button_and_the_order_of_rows();
	test_deterministic();
	test_the_count_of_raised_and_unseen();
	test_a_pressed_rerun_is_confirmed_on_a_fresh_read_and_never_sent_twice_after_a_lost_answer();
	test_a_pressed_merge_is_sent_though_an_approval_will_be_dismissed();
	test_a_pressed_ask_again();
	test_a_declined_press_leaves_babysittings_own_rerun_alone();
	std::cout << "babysat-status-tests:pass\n";
	return EXIT_SUCCESS;
}
