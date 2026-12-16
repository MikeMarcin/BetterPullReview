/// \file
/// \brief [[BPR-2634]] without Qt, a clock or an agent: what an ask for a
/// suggestion covers for one item and for all, what Ask for all passes over,
/// a request's identity and which answer is taken, the answer joining the
/// draft's evaluation without dropping the other items', what an item shows
/// of its suggestion, and an item's chat: its key, subject, rows and reply.

#include "bpr/core/feedback_report.hpp"
#include "bpr/core/feedback_workflow.hpp"
#include "bpr/core/local_draft_tour.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;
	using core::feedback_disposition;
	using core::feedback_suggestion_phase;
	using core::feedback_suggestion_refusal;
	using core::feedback_suggestion_scope;
	using core::feedback_suggestion_skip;
	using core::feedback_verdict;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	constexpr const char* head = "hhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhh";

	auto post(std::string aId, std::string aAuthor, std::string aBody = "text") -> core::feedback_post_input
	{
		return { .Id = std::move(aId), .Author = std::move(aAuthor), .Body = std::move(aBody) };
	}

	auto thread(std::string aId, std::vector<core::feedback_post_input> aPosts) -> core::feedback_thread_input
	{
		return { .Id = std::move(aId), .Path = "src/a.cpp", .Line = 3U, .OriginalLine = 3U, .Posts = std::move(aPosts) };
	}

	/// My pull request: two conversations, a review asking for changes and a
	/// required check failed on the head.
	auto source() -> core::feedback_source
	{
		auto read    = core::feedback_source{ .Repository = "octo/app", .Number = 7U, .Viewer = "me", .Head = head, .ThreadsRead = true };
		read.Threads = { thread("T1", { post("c1", "rev", "Rename this.\nIt reads badly.") }), thread("T2", { post("c2", "rev", "Why a loop here?") }) };
		read.Reviews = { { .Id = "R1", .Author = "rev", .Body = "Please split this.", .Kind = core::feedback_review_kind::changes_requested } };
		read.Checks  = { { .Name = "build", .Run = "run-1", .Commit = head, .Required = true, .Failed = true } };
		return read;
	}

	auto draft() -> core::local_draft
	{
		auto created = core::create_local_draft({ }, { std::string(32U, '1') }, { .Location = "/work/feature", .Repository = { .Volume = 1, .ObjectLow = 10 }, .Worktree = { .Volume = 1, .ObjectLow = 11 } },
												"feature/search", { .Target = { .Remote = "origin", .Repository = { .Host = "github.com", .Owner = "octo", .Name = "app" }, .Branch = "main" } }, { },
												{ .Head = *core::parse_git_commit_oid(std::string(40U, 'a')), .TargetTip = *core::parse_git_commit_oid(std::string(40U, 'b')), .Base = *core::parse_git_commit_oid(std::string(40U, 'c')), .Changes = { { .Path = "a.txt", .Change = core::draft_change::added, .Right = core::draft_side{ .Mode = 0100644, .Object = *core::parse_git_entry_oid(std::string(40U, '1')) } } } },
												100);
		expect(created.has_value(), "a draft is created");
		return *created;
	}

	auto find(const core::feedback_list& aList, const std::string_view aId) -> const core::feedback_item&
	{
		const auto found = std::ranges::find(aList.Items, aId, &core::feedback_item::Id);
		expect(found != aList.Items.end(), "the item is listed");
		return *found;
	}

	auto answer(const std::string& aItems) -> std::string { return "Summary.\n\n```bpr-feedback-evaluation\n{\"items\": [" + aItems + "]}\n```"; }

	/// The brief's asked items for a plan, as the window makes them.
	auto asked_for(const core::feedback_source& aSource, const core::feedback_list& aList, const core::feedback_suggestion_plan& aPlan) -> std::vector<core::feedback_asked_item>
	{
		const auto brief = core::brief_feedback_evaluation(aSource, aList, aPlan.Items);
		expect(brief.has_value(), "a plan with items has a brief");
		return brief->Asked;
	}

	/// One ask from plan to the draft: begun, answered, ended and recorded.
	auto ask(core::feedback_suggestion_state& aState, const core::local_draft& aDraft, const core::feedback_source& aSource, const core::feedback_list& aList,
			 const core::feedback_suggestion_plan& aPlan, const std::string& aAnswer) -> core::local_draft
	{
		const auto begun = core::begin_feedback_suggestions(aState, aPlan.Scope, asked_for(aSource, aList, aPlan));
		expect(begun.has_value(), "the request begins");
		const auto said  = core::read_feedback_evaluation(answer(aAnswer), begun->Asked);
		const auto ended = core::end_feedback_suggestions(aState, begun->Id);
		expect(ended.has_value() && *ended == *begun && !aState.Pending, "the request in force ends");
		const auto kept = core::record_feedback_suggestions(aDraft, aDraft.Version, *ended, said.Proposals, 1U, "fixture", "Fixture agent", 300);
		expect(kept.has_value(), "the suggestions are kept");
		return *kept;
	}

	void test_report_tab()
	{
		expect(core::is_feedback_report(core::feedback_report_key) && !core::is_feedback_report("12") && !core::is_feedback_report(""), "the report tab's key is Feedback's alone");
	}

	/// [[BPR-2639]]. The report's tab is Author's: it leaves the strip with
	/// the mode and is back with it, once, if it was open.
	void test_report_tab_is_authors()
	{
		using core::feedback_report_tab_decision;
		using step        = core::feedback_report_tab_step;
		const auto decide = [](const bool aAuthor, const bool aOffered, const bool aOpen, const bool aKept) {
			return core::decide_feedback_report_tab({ .Author = aAuthor, .Offered = aOffered, .Open = aOpen, .Kept = aKept });
		};
		// In Author the tab is the author's own: open stays open, closed stays closed.
		expect(decide(true, true, true, false) == feedback_report_tab_decision{ .Step = step::none, .Kept = false }, "in Author an open report stays");
		expect(decide(true, true, false, false) == feedback_report_tab_decision{ .Step = step::none, .Kept = false }, "in Author a report the author closed stays closed");
		// Leaving Author, to Review, Discuss or Overview alike: it closes and that it was open is kept.
		const auto left = decide(false, true, true, false);
		expect(left == feedback_report_tab_decision{ .Step = step::close, .Kept = true }, "leaving Author closes the report's tab and keeps that it was open");
		expect(decide(false, true, false, left.Kept) == feedback_report_tab_decision{ .Step = step::none, .Kept = true }, "outside Author it stays closed and stays kept");
		expect(decide(false, true, true, true) == feedback_report_tab_decision{ .Step = step::close, .Kept = true }, "a tab that shows up outside Author closes too");
		// Back in Author: opened again, once.
		const auto back = decide(true, true, false, true);
		expect(back == feedback_report_tab_decision{ .Step = step::open, .Kept = false }, "returning to Author opens it again");
		expect(decide(true, true, true, back.Kept) == feedback_report_tab_decision{ .Step = step::none, .Kept = false }, "and then it is the author's own again");
		expect(decide(true, true, true, true) == feedback_report_tab_decision{ .Step = step::none, .Kept = false }, "a report already open in Author owes nothing");
		// Left Author with no report open: nothing comes back.
		expect(decide(false, true, false, false) == feedback_report_tab_decision{ } && decide(true, true, false, false).Step == step::none, "a report that was not open does not open on return");
		// No draft on GitHub: no report, in any mode, and nothing kept.
		expect(decide(true, false, true, true) == feedback_report_tab_decision{ .Step = step::close, .Kept = false } && decide(false, false, true, true) == feedback_report_tab_decision{ .Step = step::close, .Kept = false }
				   && decide(false, false, false, true) == feedback_report_tab_decision{ },
			   "with no draft on GitHub the tab closes and nothing is kept");
		// The page stands in Author alone, with feedback to report and its tab in front.
		expect(core::feedback_report_stands(true, true, true) && !core::feedback_report_stands(false, true, true) && !core::feedback_report_stands(true, false, true)
				   && !core::feedback_report_stands(true, true, false),
			   "the report's page stands only in Author, offered, with its tab in front");
		expect(core::stable_name(step::none) == "none" && core::stable_name(step::close) == "close" && core::stable_name(step::open) == "open", "names");
	}

	/// [[BPR-2643]]. The owner: "It should not close the report it should
	/// stay open in author." A report left behind the code comes back behind
	/// it; one left in front comes back in front.
	void test_report_tab_returns_where_it_stood()
	{
		using core::feedback_report_tab_decision;
		using step = core::feedback_report_tab_step;
		// In Author, behind the code: it is the author's own, and stays.
		expect(core::decide_feedback_report_tab({ .Author = true, .Offered = true, .Open = true, .Behind = true }) == feedback_report_tab_decision{ }, "in Author a report behind the code stays in the strip");
		// Leaving with it behind the code keeps that.
		const auto left = core::decide_feedback_report_tab({ .Author = false, .Offered = true, .Open = true, .Behind = true });
		expect(left == feedback_report_tab_decision{ .Step = step::close, .Kept = true, .Behind = true }, "leaving Author with the report behind the code keeps where it stood");
		const auto away = core::decide_feedback_report_tab({ .Author = false, .Offered = true, .Open = false, .Kept = left.Kept, .KeptBehind = left.Behind });
		expect(away == feedback_report_tab_decision{ .Step = step::none, .Kept = true, .Behind = true }, "and it stays kept outside Author");
		const auto back = core::decide_feedback_report_tab({ .Author = true, .Offered = true, .Open = false, .Kept = away.Kept, .KeptBehind = away.Behind });
		expect(back == feedback_report_tab_decision{ .Step = step::open, .Kept = false, .Behind = true }, "returning opens it behind the tab in front");
		// Left in front: back in front, as before.
		const auto front = core::decide_feedback_report_tab({ .Author = false, .Offered = true, .Open = true });
		expect(front == feedback_report_tab_decision{ .Step = step::close, .Kept = true, .Behind = false }
				   && core::decide_feedback_report_tab({ .Author = true, .Offered = true, .Open = false, .Kept = true, .KeptBehind = false }) == feedback_report_tab_decision{ .Step = step::open },
			   "a report left in front comes back in front");
		// Nothing kept: where it stood means nothing.
		expect(core::decide_feedback_report_tab({ .Author = false, .Offered = true, .Open = false, .Kept = false, .KeptBehind = true }) == feedback_report_tab_decision{ }
				   && core::decide_feedback_report_tab({ .Author = true, .Offered = false, .Open = true, .Kept = true, .Behind = true, .KeptBehind = true }) == feedback_report_tab_decision{ .Step = step::close },
			   "with nothing kept, or no draft on GitHub, nothing stands behind anything");
	}

	/// [[BPR-2643]]. The owner: "I wish I could jump to next not decided.
	/// Right now it seems I have no way to even know that there is one that
	/// wants my answer still unless I'm looking at it."
	void test_undecided()
	{
		using core::feedback_undecided_step;
		const auto read = source();
		auto       made = draft();
		auto       list = core::select_feedback_items(read, made.Feedback);
		expect(list.Items.size() == 4U, "four items");
		const auto ids = std::vector<std::string>{ list.Items[0].Id, list.Items[1].Id, list.Items[2].Id, list.Items[3].Id };
		expect(core::undecided_feedback_items(list) == ids && core::undecided_feedback_words(list) == "4 undecided", "with no disposition every item is undecided, in the report's order");
		expect(core::next_undecided_feedback_item(list, "") == feedback_undecided_step{ .Item = ids[0] }, "from the top: the first");
		expect(core::next_undecided_feedback_item(list, ids[0]) == feedback_undecided_step{ .Item = ids[1] }, "after the first: the second");
		expect(core::next_undecided_feedback_item(list, ids[3]) == feedback_undecided_step{ .Item = ids[0], .Wrapped = true }, "after the last: the first again, wrapped");
		expect(core::next_undecided_feedback_item(list, "thread:gone") == feedback_undecided_step{ .Item = ids[0] }, "after an item no longer listed: the top");
		// Decide the second and the fourth.
		list.Items[1].Disposition = core::feedback_disposition::fix;
		list.Items[3].Disposition = core::feedback_disposition::wont_change;
		expect(core::undecided_feedback_items(list) == std::vector<std::string>{ ids[0], ids[2] } && core::undecided_feedback_words(list) == "2 undecided", "a disposition decides an item");
		expect(core::next_undecided_feedback_item(list, ids[0]) == feedback_undecided_step{ .Item = ids[2] }, "decided items are passed over");
		expect(core::next_undecided_feedback_item(list, ids[1]) == feedback_undecided_step{ .Item = ids[2] }, "from a decided item: the next undecided after it");
		expect(core::next_undecided_feedback_item(list, ids[2]) == feedback_undecided_step{ .Item = ids[0], .Wrapped = true }, "past the last undecided it wraps to the first");
		// One left: it is its own next.
		list.Items[0].Disposition = core::feedback_disposition::reply_only;
		expect(core::undecided_feedback_words(list) == "1 undecided" && core::next_undecided_feedback_item(list, ids[2]) == feedback_undecided_step{ .Item = ids[2], .Wrapped = true },
			   "the one undecided item is its own next");
		// None left.
		list.Items[2].Disposition = core::feedback_disposition::fix;
		expect(core::undecided_feedback_items(list).empty() && core::undecided_feedback_words(list) == "All decided" && core::next_undecided_feedback_item(list, ids[2]) == feedback_undecided_step{ }
				   && core::next_undecided_feedback_item(list, "") == feedback_undecided_step{ },
			   "with every item decided there is no next, and the head says so");
		expect(core::undecided_feedback_words(core::feedback_list{ }).empty() && core::next_undecided_feedback_item(core::feedback_list{ }, "") == feedback_undecided_step{ },
			   "a report with no items says nothing of them");
		expect(core::next_undecided_words == "Next undecided", "the control's name");
	}

	/// [[BPR-2643]]. Find's step among the page's matches wraps at both ends.
	void test_find_steps()
	{
		using core::report_find_step;
		expect(core::step_report_find(0U, std::nullopt, true) == report_find_step{ } && core::step_report_find(0U, 3U, false) == report_find_step{ }, "no matches: no step");
		expect(core::step_report_find(3U, std::nullopt, true) == report_find_step{ .At = 0U } && core::step_report_find(3U, std::nullopt, false) == report_find_step{ .At = 2U },
			   "with none in front, forward is the first and back the last");
		expect(core::step_report_find(3U, 0U, true) == report_find_step{ .At = 1U } && core::step_report_find(3U, 1U, false) == report_find_step{ .At = 0U }, "a step is the neighbour");
		expect(core::step_report_find(3U, 2U, true) == report_find_step{ .At = 0U, .Wrapped = true } && core::step_report_find(3U, 0U, false) == report_find_step{ .At = 2U, .Wrapped = true },
			   "past either end it wraps and says so");
		expect(core::step_report_find(1U, 0U, true) == report_find_step{ .At = 0U, .Wrapped = true }, "the one match is its own next");
		expect(core::step_report_find(2U, 7U, true) == report_find_step{ .At = 0U }, "a match no longer there starts again");
	}

	void test_plans()
	{
		const auto read  = source();
		const auto start = draft();
		auto       list  = core::select_feedback_items(read, start.Feedback);
		expect(list.Items.size() == 4U, "four items");

		// One item: asked whatever it has.
		const auto one = core::plan_feedback_suggestion(list, "thread:T2");
		expect(one && one->Scope == feedback_suggestion_scope::item && one->Items == std::vector<std::string>{ "thread:T2" } && one->Skipped.empty(), "one item, first asked");
		expect(core::plan_feedback_suggestion(list, "thread:T9") == std::unexpected{ feedback_suggestion_refusal::unknown_item }, "an item not listed is refused");

		// All: every open item, in the report's order.
		const auto all = core::plan_feedback_suggestions(list, std::nullopt);
		expect(all && all->Scope == feedback_suggestion_scope::all && all->Skipped.empty() && all->Items == std::vector<std::string>{ "thread:T1", "thread:T2", "review:R1", "check:build" },
			   "Address all covers every open item in the report's order");

		// A disposition set by hand, and a suggestion already made: both passed over.
		auto       state  = core::feedback_suggestion_state{ };
		const auto hand   = core::set_feedback_disposition(start, start.Version, "check:build", feedback_disposition::not_from_this_change, "run-1", 250);
		const auto first  = ask(state, *hand, read, list, *one, R"({"item": "thread:T2", "disposition": "reply_only", "reason": "It is deliberate."})");
		list              = core::select_feedback_items(read, first.Feedback);
		const auto second = core::plan_feedback_suggestions(list, first.Evaluation);
		expect(second && second->Items == std::vector<std::string>{ "thread:T1", "review:R1" }, "Address all leaves out what is resolved or suggested");
		expect(second->Skipped
				   == std::vector<core::feedback_suggestion_skipped>{ { .Item = "thread:T2", .Why = feedback_suggestion_skip::suggested }, { .Item = "check:build", .Why = feedback_suggestion_skip::resolved } },
			   "and says why each was passed over");
		// [[BPR-2639]]. There is no asking every item again; an item's own ask
		// still asks about it, whatever it has.
		expect(core::plan_feedback_suggestion(list, "thread:T2") == one && core::plan_feedback_suggestion(list, "check:build")->Items == std::vector<std::string>{ "check:build" },
			   "an item with a suggestion or a disposition is still asked by its own ask");

		// Everything resolved or suggested: nothing to ask.
		const auto rest = ask(state, first, read, list, *second,
							  R"({"item": "thread:T1", "disposition": "fix", "reason": "Rename.", "plan": "Rename it."}, {"item": "review:R1", "disposition": "wont_change", "reason": "One change."})");
		list            = core::select_feedback_items(read, rest.Feedback);
		expect(core::plan_feedback_suggestions(list, rest.Evaluation) == std::unexpected{ feedback_suggestion_refusal::nothing_to_ask }, "nothing left to ask");
		expect(core::plan_feedback_suggestion(list, "thread:T1").has_value(), "an item's own ask still asks");
		expect(core::plan_feedback_suggestions(core::feedback_list{ }, std::nullopt) == std::unexpected{ feedback_suggestion_refusal::nothing_to_ask }, "no item, nothing to ask");

		// A later comment makes a suggestion stale: Address all asks it again.
		auto later = read;
		later.Threads[1].Posts.push_back(post("c9", "rev", "Still unclear."));
		const auto moved = core::select_feedback_items(later, rest.Feedback);
		const auto stale = core::plan_feedback_suggestions(moved, rest.Evaluation);
		expect(stale && stale->Items == std::vector<std::string>{ "thread:T2" }, "a suggestion a later comment made stale is asked again");
	}

	void test_request_identity()
	{
		auto state = core::feedback_suggestion_state{ };
		expect(core::begin_feedback_suggestions(state, feedback_suggestion_scope::all, { }) == std::unexpected{ feedback_suggestion_refusal::nothing_to_ask } && state == core::feedback_suggestion_state{ },
			   "no item begins nothing");
		const auto first = core::begin_feedback_suggestions(state, feedback_suggestion_scope::all, { { .Item = "thread:T2", .Seen = "c2" }, { .Item = "thread:T1", .Seen = "c1" }, { .Item = "thread:T2", .Seen = "c2" } });
		expect(first && first->Id == 1U && first->Scope == feedback_suggestion_scope::all && first->Asked.size() == 2U && first->Asked.front().Item == "thread:T1", "a request: identity 1, its items once each in identity order");
		expect(state.Pending == std::optional{ *first }, "it is the request in force");
		auto       busyAsked = std::vector<core::feedback_asked_item>{ { .Item = "thread:T1", .Seen = "c1" } };
		const auto busy      = core::begin_feedback_suggestions(state, feedback_suggestion_scope::item, std::move(busyAsked));
		expect(busy == std::unexpected{ feedback_suggestion_refusal::busy } && state.Last == 1U,
			   "one request at a time");
		expect(core::end_feedback_suggestions(state, 7U) == std::unexpected{ feedback_suggestion_refusal::stale } && state.Pending.has_value(), "an answer for another request is stale and changes nothing");
		expect(core::end_feedback_suggestions(state, 0U) == std::unexpected{ feedback_suggestion_refusal::stale }, "no identity is no request");
		expect(core::end_feedback_suggestions(state, 1U).has_value() && !state.Pending, "the request in force ends");
		expect(core::end_feedback_suggestions(state, 1U) == std::unexpected{ feedback_suggestion_refusal::stale }, "it ends once");
		const auto second = core::begin_feedback_suggestions(state, feedback_suggestion_scope::item, { { .Item = "thread:T1", .Seen = "c1" } });
		expect(second && second->Id == 2U && second->Scope == feedback_suggestion_scope::item, "the next request has the next identity");
		expect(core::end_feedback_suggestions(state, 1U) == std::unexpected{ feedback_suggestion_refusal::stale } && state.Pending.has_value(), "a late answer of the first is not taken for the second");
		expect(core::stable_name(feedback_suggestion_scope::all) == "all" && core::stable_name(feedback_suggestion_refusal::busy) == "busy" && core::stable_name(feedback_suggestion_skip::suggested) == "suggested",
			   "names");
	}

	void test_merge()
	{
		const auto read  = source();
		const auto start = draft();
		auto       list  = core::select_feedback_items(read, start.Feedback);
		auto       state = core::feedback_suggestion_state{ };

		// The first suggestion is the first evaluation, for that item alone.
		const auto one   = *core::plan_feedback_suggestion(list, "thread:T1");
		const auto first = ask(state, start, read, list, one, R"({"item": "thread:T1", "disposition": "fix", "reason": "Rename.", "plan": "Rename it."}, {"item": "thread:T2", "disposition": "fix", "reason": "Not asked."})");
		expect(first.Version == start.Version + 1U && first.Evaluation && first.Evaluation->Round == 1U && first.Evaluation->Asked.size() == 1U && first.Evaluation->Proposals.size() == 1U
				   && first.Evaluation->Proposals.front().Verdict == feedback_verdict::fix && first.Evaluation->AgentName == "Fixture agent" && first.Evaluation->Before.empty(),
			   "one item's suggestion; a proposal for an item not asked about is dropped");
		expect(core::evaluation_current(first.Evaluation, list), "it is a current evaluation, so the workflow stands at the proposal");
		expect(core::suggestion_phase_of(first.Evaluation, std::nullopt, find(list, "thread:T1")) == feedback_suggestion_phase::suggested
				   && core::suggestion_phase_of(first.Evaluation, std::nullopt, find(list, "thread:T2")) == feedback_suggestion_phase::none,
			   "suggested, and the others never asked");

		// Address all brings the rest and keeps the first.
		const auto all    = *core::plan_feedback_suggestions(list, first.Evaluation);
		const auto second = ask(state, first, read, list, all,
								R"({"item": "thread:T2", "disposition": "needs_your_answer", "reason": "Only you know."}, {"item": "review:R1", "disposition": "wont_change", "reason": "One change."})");
		expect(second.Evaluation->Round == 2U && second.Evaluation->Asked.size() == 4U && second.Evaluation->Proposals.size() == 3U, "the answer joins the evaluation: every item asked, three proposed");
		const auto t1 = core::evaluation_of(second.Evaluation, find(list, "thread:T1"));
		const auto t2 = core::evaluation_of(second.Evaluation, find(list, "thread:T2"));
		const auto ck = core::evaluation_of(second.Evaluation, find(list, "check:build"));
		expect(t1.State == core::feedback_evaluation_state::proposed && t1.Proposal->Verdict == feedback_verdict::fix && t1.Proposal->Plan == "Rename it." && !t1.Revised, "the first item keeps its suggestion, unmarked");
		expect(t2.State == core::feedback_evaluation_state::proposed && t2.Proposal->Verdict == feedback_verdict::needs_your_answer && !t2.Revised, "a first suggestion arrived; it did not change");
		expect(ck.State == core::feedback_evaluation_state::not_evaluated && core::suggestion_phase_of(second.Evaluation, std::nullopt, find(list, "check:build")) == feedback_suggestion_phase::not_suggested,
			   "an asked item the answer said nothing of is not evaluated");

		// An answer stays with an item that still asks for one, and goes when it no longer does.
		const auto answered = core::set_feedback_answer(second, second.Version, "thread:T2", "It guards a retry.", 310);
		expect(answered.has_value(), "the author answers");
		const auto again = *core::plan_feedback_suggestion(list, "thread:T1");
		const auto third = ask(state, *answered, read, list, again, R"({"item": "thread:T1", "disposition": "reply_only", "reason": "The name is the API's."})");
		const auto t1b   = core::evaluation_of(third.Evaluation, find(list, "thread:T1"));
		expect(t1b.Proposal->Verdict == feedback_verdict::reply_only && t1b.Revised, "asked again with another verdict: marked as changed");
		expect(core::evaluation_of(third.Evaluation, find(list, "thread:T2")).Answer == "It guards a retry." && !core::evaluation_of(third.Evaluation, find(list, "thread:T2")).Revised,
			   "the other item keeps its suggestion and my answer");
		const auto settle = ask(state, third, read, list, *core::plan_feedback_suggestion(list, "thread:T2"), R"({"item": "thread:T2", "disposition": "reply_only", "reason": "Say why."})");
		expect(settle.Evaluation->Answers.empty(), "an item that no longer needs my answer drops it");

		// Accept takes a suggestion as the disposition; another choice by hand stands.
		const auto accepted = core::accept_feedback_proposals(settle, settle.Version, list, std::vector<std::string>{ "thread:T1" }, 320);
		expect(accepted && accepted->second == 1U, "Accept takes the suggestion");
		list = core::select_feedback_items(read, accepted->first.Feedback);
		expect(find(list, "thread:T1").Disposition == std::optional{ feedback_disposition::reply_only } && core::evaluation_of(accepted->first.Evaluation, find(list, "thread:T1")).Accepted, "as the item's disposition");
		const auto other = core::set_feedback_disposition(accepted->first, accepted->first.Version, "thread:T2", feedback_disposition::wont_change, "c2", 330);
		list             = core::select_feedback_items(read, other->Feedback);
		expect(find(list, "thread:T2").Disposition == std::optional{ feedback_disposition::wont_change } && !core::evaluation_of(other->Evaluation, find(list, "thread:T2")).Accepted,
			   "or I choose another, and the suggestion stays the agent's");

		// Refusals: another version, a request with no identity or no item.
		const auto request = core::feedback_suggestion_request{ .Id = 9U, .Asked = { { .Item = "thread:T1", .Seen = "c1" } } };
		expect(core::record_feedback_suggestions(start, start.Version + 1U, request, { }, 1U, "fixture", "Fixture agent", 1) == std::unexpected{ core::draft_refusal::stale }, "another version is stale");
		expect(core::record_feedback_suggestions(start, start.Version, core::feedback_suggestion_request{ .Asked = request.Asked }, { }, 1U, "fixture", "Fixture agent", 1) == std::unexpected{ core::draft_refusal::invalid },
			   "no identity is invalid");
		expect(core::record_feedback_suggestions(start, start.Version, core::feedback_suggestion_request{ .Id = 9U }, { }, 1U, "fixture", "Fixture agent", 1) == std::unexpected{ core::draft_refusal::invalid },
			   "no item is invalid");
		expect(core::record_feedback_suggestions(start, start.Version, request, { }, 1U, "", "Fixture agent", 1) == std::unexpected{ core::draft_refusal::invalid }, "no agent is invalid");
		const auto nothing = core::record_feedback_suggestions(start, start.Version, request, { }, 1U, "fixture", "Fixture agent", 1);
		expect(nothing && nothing->Evaluation->Proposals.empty() && nothing->Evaluation->Asked.size() == 1U, "an answer with no proposal is kept as asked and not evaluated");
	}

	void test_phases()
	{
		const auto read    = source();
		const auto start   = draft();
		const auto list    = core::select_feedback_items(read, start.Feedback);
		auto       state   = core::feedback_suggestion_state{ };
		const auto pending = core::begin_feedback_suggestions(state, feedback_suggestion_scope::item, { { .Item = "thread:T1", .Seen = "c1" } });
		expect(core::suggestion_phase_of(std::nullopt, state.Pending, find(list, "thread:T1")) == feedback_suggestion_phase::asking
				   && core::suggestion_phase_of(std::nullopt, state.Pending, find(list, "thread:T2")) == feedback_suggestion_phase::none,
			   "the request in force asks about its items alone");
		static_cast<void>(core::end_feedback_suggestions(state, pending->Id));
		const auto kept  = ask(state, start, read, list, *core::plan_feedback_suggestion(list, "thread:T1"), R"({"item": "thread:T1", "disposition": "fix", "reason": "Rename."})");
		auto       later = read;
		later.Threads[0].Posts.push_back(post("c8", "rev", "And the header."));
		const auto moved = core::select_feedback_items(later, kept.Feedback);
		expect(core::suggestion_phase_of(kept.Evaluation, std::nullopt, find(moved, "thread:T1")) == feedback_suggestion_phase::outdated, "a later comment: the suggestion is outdated");
		expect(core::suggestion_press_words(feedback_suggestion_phase::none) == core::suggest_answer_words && core::suggestion_press_words(feedback_suggestion_phase::suggested) == core::suggest_again_words
				   && core::suggestion_press_words(feedback_suggestion_phase::outdated) == core::suggest_again_words && core::suggestion_press_words(feedback_suggestion_phase::not_suggested) == core::suggest_again_words,
			   "the press: Suggest an answer, then Suggest an answer again");
		expect(core::suggest_answer_words == "Suggest an answer" && core::address_all_words == "Address all", "[[BPR-2639]]: the item's ask and the report's, by name");
		expect(core::stable_name(feedback_suggestion_phase::asking) == "asking" && core::stable_name(feedback_suggestion_phase::not_suggested) == "not_suggested", "names");
	}

	void test_chat()
	{
		const auto read = source();
		const auto list = core::select_feedback_items(read, { });
		expect(core::feedback_chat_key("thread:T1") == "feedback:thread:T1" && core::feedback_chat_item("feedback:thread:T1") == std::optional{ std::string_view{ "thread:T1" } }, "an item's chat key");
		expect(!core::feedback_chat_item("thread:T1") && !core::feedback_chat_item("feedback:") && !core::feedback_chat_item("feedback:finding:1:2") && !core::feedback_chat_item("report:1:2"),
			   "another chat's key names no item");

		const auto conversation = core::feedback_chat_subject(read, find(list, "thread:T1"));
		expect(conversation && core::valid(*conversation) && conversation->Kind == core::follow_up_subject_kind::thread && conversation->Key == "feedback:thread:T1" && conversation->Path == "src/a.cpp"
				   && conversation->First == 3U && conversation->Last == 3U && conversation->Title == "Rename this." && conversation->Thread.size() == 1U && conversation->Thread.front().Author == "rev"
				   && conversation->Replies,
			   "a conversation: its posts, its line, its first words, and a reply");
		expect(core::follow_up_offers(*conversation) == std::vector{ core::follow_up_apply::draft_reply }, "Draft reply is offered");
		const auto review = core::feedback_chat_subject(read, find(list, "review:R1"));
		expect(review && review->Path.empty() && review->First == 0U && review->Thread.front().Body == "Please split this." && review->Replies, "a review: its summary, and a reply");
		const auto check = core::feedback_chat_subject(read, find(list, "check:build"));
		expect(check && !check->Replies && check->Thread.front().Body.find("build") != std::string::npos && core::follow_up_offers(*check).empty(), "a failed check: named, with no reply");
		auto gone   = find(list, "thread:T1");
		gone.Source = 9U;
		expect(!core::feedback_chat_subject(read, gone), "an item out of the source's range has no subject");
		auto deleted                             = read;
		deleted.Threads[0].Posts.front().Deleted = true;
		expect(!core::feedback_chat_subject(deleted, find(list, "thread:T1")), "a conversation with nothing left to read has none");

		const auto rows = core::feedback_chat_findings(read, list);
		expect(rows.size() == 4U && rows[0].Key == "feedback:thread:T1" && rows[0].Title == "Rename this." && rows[0].Path == "src/a.cpp" && rows[0].First == 3U && rows[2].Key == "feedback:review:R1"
				   && rows[3].Key == "feedback:check:build",
			   "the drawer's rows: every item with its chat's key, in the report's order");
		const auto chats = std::vector<core::item_chat_summary>{ { .Key = "feedback:review:R1", .Rounds = 1U, .Excerpt = "Split it." }, { .Key = "thread:T1", .Rounds = 2U } };
		const auto shown = core::plan_report_chats(rows, chats);
		expect(shown.size() == 1U && shown.front().Key == "feedback:review:R1" && shown.front().Activity == core::item_chat_activity::unread, "only the report's own chats are listed beside it");

		const auto reply = core::feedback_chat_reply_of(read, list, "feedback:thread:T2", "It guards a retry.");
		expect(reply == std::optional{ core::feedback_chat_reply{ .Item = "thread:T2", .Thread = "T2", .Body = "It guards a retry." } }, "Use keeps the reply on the item's conversation");
		const auto summary = core::feedback_chat_reply_of(read, list, "feedback:review:R1", "It is one change.");
		expect(summary && summary->Thread.empty() && summary->Item == "review:R1", "a review's reply is the pull request's comment");
		expect(!core::feedback_chat_reply_of(read, list, "feedback:check:build", "x") && !core::feedback_chat_reply_of(read, list, "feedback:thread:T9", "x")
				   && !core::feedback_chat_reply_of(read, list, "thread:T2", "x") && !core::feedback_chat_reply_of(read, list, "feedback:thread:T2", " \n"),
			   "a check, an item not listed, another chat's key and empty words make no reply");
	}
} // namespace

int main()
{
	test_report_tab();
	test_report_tab_is_authors();
	test_report_tab_returns_where_it_stood();
	test_undecided();
	test_find_steps();
	test_plans();
	test_request_identity();
	test_merge();
	test_phases();
	test_chat();
	std::cout << "feedback-report-tests:pass\n";
	return EXIT_SUCCESS;
}
