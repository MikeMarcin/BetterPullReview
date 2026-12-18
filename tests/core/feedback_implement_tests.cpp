/// \file
/// \brief [[BPR-2683]] without Qt, Git or an agent: when Implement may be
/// pressed, what a press does, and, when it may not be, the reason in words,
/// the items in the way and the one action that mends it.
///
/// The owner, 2026-12-18: "all eight are either fix or reply only And the
/// implement button is disabled, not clickable. So I'm stuck."

#include "bpr/core/feedback_implement.hpp"

#include "bpr/core/feedback_evaluation.hpp"
#include "bpr/core/local_draft_change_run.hpp"

#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr;
	using core::feedback_disposition;
	using core::feedback_implement_action;
	using core::feedback_implement_block;
	using core::feedback_verdict;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	[[nodiscard]] auto holds(const std::string& aText, const std::string_view aPart) -> bool { return aText.find(aPart) != std::string::npos; }

	/// Eight conversations, as the reviewer's eight points.
	auto eight() -> core::feedback_list
	{
		auto list = core::feedback_list{ .ThreadsRead = true };
		for (auto index = 1; index <= 8; ++index) {
			const auto id = std::to_string(index);
			list.Items.push_back({ .Kind = core::feedback_item_kind::conversation, .Id = "thread:T" + id, .RaisedBy = "reviewer", .Latest = "c" + id, .Source = static_cast<std::size_t>(index - 1), .Path = "src/parser.cpp" });
		}
		return list;
	}

	/// Proposals for all eight: T3, T5 and T7 need the author's answer.
	auto proposed() -> core::feedback_evaluation
	{
		auto evaluation = core::feedback_evaluation{ .Candidate = 1U, .Agent = "fixture", .AgentName = "Fixture agent" };
		for (auto index = 1; index <= 8; ++index) {
			const auto id      = "thread:T" + std::to_string(index);
			const auto verdict = index == 3 || index == 5 || index == 7 ? feedback_verdict::needs_your_answer : index % 2 == 1 ? feedback_verdict::fix
																															   : feedback_verdict::reply_only;
			evaluation.Asked.push_back({ .Item = id, .Seen = "c" + std::to_string(index) });
			evaluation.Proposals.push_back({ .Item = id, .Verdict = verdict, .Reason = "A reason." });
		}
		return evaluation;
	}

	/// Everything a run needs: an agent, a worktree, a branch level with its pull request.
	auto ready() -> core::feedback_implement_facts { return { .RepliesReady = true, .FixOffered = true, .RunAvailable = true }; }

	void decide(core::feedback_list& aList, const std::string_view aItem, const feedback_disposition aDisposition)
	{
		for (auto& item : aList.Items) {
			if (item.Id == aItem) {
				item.Disposition = aDisposition;
			}
		}
	}

	void test_names()
	{
		expect(core::stable_name(feedback_implement_block::none) == "none" && core::stable_name(feedback_implement_block::undecided) == "undecided"
				   && core::stable_name(feedback_implement_block::nothing_left) == "nothing_left" && core::stable_name(feedback_implement_block::asking) == "asking"
				   && core::stable_name(feedback_implement_block::fix_not_offered) == "fix_not_offered" && core::stable_name(feedback_implement_block::recovery) == "recovery"
				   && core::stable_name(feedback_implement_block::run_blocked) == "run_blocked" && core::stable_name(feedback_implement_block::no_reply_agent) == "no_reply_agent",
			   "the blocks' names");
		expect(core::stable_name(feedback_implement_action::none) == "none" && core::stable_name(feedback_implement_action::show_items) == "show_items"
				   && core::stable_name(feedback_implement_action::fetch_and_update) == "fetch_and_update",
			   "the actions' names");
	}

	/// The owner's report: every item decided Fix or Reply only, the yellow
	/// boxes answered.
	void test_every_item_decided()
	{
		auto list       = eight();
		auto evaluation = std::optional{ proposed() };
		for (const auto index : { 1, 4, 5, 8 }) {
			decide(list, "thread:T" + std::to_string(index), feedback_disposition::fix);
		}
		for (const auto index : { 2, 3, 6, 7 }) {
			decide(list, "thread:T" + std::to_string(index), feedback_disposition::reply_only);
		}
		evaluation->Answers = { { .Item = "thread:T3", .Text = "Keep it a constant." }, { .Item = "thread:T5", .Text = "Nothing calls it yet." }, { .Item = "thread:T7", .Text = "In tokens." } };
		const auto all      = core::decide_feedback_implement(list, evaluation, { }, ready());
		expect(all.enabled() && all.Why.empty() && all.Blocking.empty() && all.Action == feedback_implement_action::none, "every item decided: Implement may be pressed");
		expect(all.Accepts.empty() && all.Fixes == std::vector<std::string>{ "thread:T1", "thread:T4", "thread:T5", "thread:T8" } && all.Replies.size() == 8U,
			   "one fix run over the four to fix, then a reply for each of the eight");
		expect(core::feedback_implement_press_words(all) == "Have the agent fix the 4 items to fix in your worktree. It makes no commit and sends nothing.", "what the press does, said");

		// Every one of them Reply only, by hand: nothing is left to accept or
		// fix, and a press drafts the replies.
		auto replies = eight();
		for (auto& item : replies.Items) {
			item.Disposition = feedback_disposition::reply_only;
		}
		const auto only = core::decide_feedback_implement(replies, evaluation, { }, ready());
		expect(only.enabled() && only.Fixes.empty() && only.Accepts.empty() && only.Replies.size() == 8U, "all Reply only by hand: Implement drafts the replies");
		expect(core::feedback_implement_press_words(only) == "Have the agent draft a reply for each of the 8 items decided. Nothing is to fix, and nothing is sent.", "and says so");
		// No worktree is changed for replies, so what holds a fix run does not hold them.
		auto blocked         = ready();
		blocked.FixOffered   = false;
		blocked.RunAvailable = false;
		blocked.RunWhy       = "Check out feature/tokens first: it is this draft's branch.";
		blocked.Recovery     = { .Step = core::feedback_recovery_step::merge_by_hand, .BlocksRun = true };
		expect(core::decide_feedback_implement(replies, evaluation, { }, blocked).enabled(), "replies alone need no fix run");
		auto agentless         = ready();
		agentless.RepliesReady = false;
		const auto none        = core::decide_feedback_implement(replies, evaluation, { }, agentless);
		expect(none.Block == feedback_implement_block::no_reply_agent && holds(none.Why, "Choose an agent in the status bar") && none.Action == feedback_implement_action::none,
			   "with no agent to draft them it says which agent to choose");
	}

	void test_proposals_as_shown()
	{
		const auto list       = eight();
		const auto evaluation = std::optional{ proposed() };
		const auto shown      = core::decide_feedback_implement(list, evaluation, { }, ready());
		expect(shown.enabled() && shown.Accepts.size() == 5U && shown.Fixes == std::vector<std::string>{ "thread:T1" } && shown.Replies.size() == 5U,
			   "the proposal as shown: five taken, one to fix; the three that need my answer are left and hold nothing");
		expect(core::feedback_implement_press_words(shown) == "Take every proposal as shown and have the agent fix the 1 item to fix in your worktree. It makes no commit and sends nothing.",
			   "the press, said with one item");
	}

	void test_nothing_to_act_on()
	{
		// Three items, each needing my answer, none decided.
		auto list = core::feedback_list{ .ThreadsRead = true };
		auto all  = core::feedback_evaluation{ .Candidate = 1U };
		for (const auto* const id : { "thread:T3", "thread:T5", "thread:T7" }) {
			list.Items.push_back({ .Kind = core::feedback_item_kind::conversation, .Id = id, .RaisedBy = "reviewer", .Latest = "c" });
			all.Asked.push_back({ .Item = id, .Seen = "c" });
			all.Proposals.push_back({ .Item = id, .Verdict = feedback_verdict::needs_your_answer, .Reason = "Only you know." });
		}
		const auto waiting = core::decide_feedback_implement(list, std::optional{ all }, { }, ready());
		expect(waiting.Block == feedback_implement_block::undecided && waiting.Blocking == std::vector<std::string>{ "thread:T3", "thread:T5", "thread:T7" }
				   && waiting.Action == feedback_implement_action::show_items,
			   "nothing to act on: the undecided items are the ones in the way, in the list's order");
		expect(waiting.Why == "Nothing to implement yet: 3 items have no disposition. Choose Fix, Reply only or another answer on each, in its top right corner."
				   && core::feedback_implement_action_words(waiting) == "Go to the first" && core::feedback_implement_press_words(waiting).empty(),
			   "the reason, what to do and the way to them");
		list.Items.resize(1U);
		const auto one = core::decide_feedback_implement(list, std::optional{ all }, { }, ready());
		expect(one.Why == "Nothing to implement yet: 1 item has no disposition. Choose Fix, Reply only or another answer on it, in its top right corner."
				   && core::feedback_implement_action_words(one) == "Go to it",
			   "one item, said as one");
		// Decided, and its reply already drafted: nothing is left.
		list.Items.front().Disposition = feedback_disposition::reply_only;
		const auto answered            = std::vector<std::string>{ "thread:T3" };
		const auto done                = core::decide_feedback_implement(list, std::optional{ all }, answered, ready());
		expect(done.Block == feedback_implement_block::nothing_left && done.Blocking.empty() && done.Action == feedback_implement_action::none && holds(done.Why, "every item is decided and has its reply"),
			   "everything decided and answered: nothing is left, and it says so");
	}

	void test_what_holds_a_fix_run()
	{
		auto list = eight();
		decide(list, "thread:T1", feedback_disposition::fix);
		const auto evaluation = std::optional<core::feedback_evaluation>{ };

		auto asking     = ready();
		asking.Asking   = true;
		const auto busy = core::decide_feedback_implement(list, evaluation, { }, asking);
		expect(busy.Block == feedback_implement_block::asking && holds(busy.Why, "once the agent finishes"), "a question with the agent: it waits, and says for what");

		auto unoffered       = ready();
		unoffered.FixOffered = false;
		expect(core::decide_feedback_implement(list, evaluation, { }, unoffered).Block == feedback_implement_block::fix_not_offered, "no change run is offered here");

		// The branch behind its pull request: the report's own Fetch and Update mends it.
		auto behind     = ready();
		behind.Recovery = core::decide_feedback_recovery({ .State = core::feedback_head_state::behind }, true, false);
		const auto held = core::decide_feedback_implement(list, evaluation, { }, behind);
		expect(held.Block == feedback_implement_block::recovery && held.Action == feedback_implement_action::fetch_and_update && core::feedback_implement_action_words(held) == "Fetch and Update"
				   && held.Why.starts_with("Implement cannot start its fix run yet. The pull request has commits your branch does not"),
			   "a branch behind its pull request: why, and Fetch and Update");
		auto diverged     = ready();
		diverged.Recovery = core::decide_feedback_recovery({ .State = core::feedback_head_state::diverged }, true, false);
		const auto apart  = core::decide_feedback_implement(list, evaluation, { }, diverged);
		expect(apart.Block == feedback_implement_block::recovery && apart.Action == feedback_implement_action::none && holds(apart.Why, "Merge the pull request's branch into yours"),
			   "branches that diverged: a merge by hand, said, with no button for it");

		// The host's own reasons, each in its words.
		for (const auto reason : { core::change_run_block::no_worktree, core::change_run_block::no_agent, core::change_run_block::other_branch, core::change_run_block::unsaved_edits }) {
			auto facts         = ready();
			facts.RunAvailable = false;
			facts.RunWhy       = core::change_run_block_words(reason, "feature/tokens");
			const auto refused = core::decide_feedback_implement(list, evaluation, { }, facts);
			expect(refused.Block == feedback_implement_block::run_blocked && refused.Why == "Implement cannot start its fix run yet. " + facts.RunWhy && !refused.enabled(),
				   "what holds the fix run is said whole");
		}
		auto silent         = ready();
		silent.RunAvailable = false;
		expect(core::decide_feedback_implement(list, evaluation, { }, silent).Why == "Implement cannot start its fix run yet.", "a host that gives no reason still leaves a line");

		// The capture behind its worktree is not among them ([[BPR-2683]]).
		auto pending           = core::change_run_facts{ .Branch = "feature/tokens", .SourceBranch = "feature/tokens" };
		pending.RefreshPending = true;
		expect(core::decide_change_run(core::change_run_kind::fix_feedback, pending) == core::change_run_block::none, "a pending refresh holds no feedback fix");
	}
}

auto main() -> int
{
	test_names();
	test_every_item_decided();
	test_proposals_as_shown();
	test_nothing_to_act_on();
	test_what_holds_a_fix_run();
	std::cout << "feedback-implement-tests:pass\n";
	return EXIT_SUCCESS;
}
