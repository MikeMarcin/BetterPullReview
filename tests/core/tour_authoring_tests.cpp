// RFC-BPR-0133 ([[BPR-2445]]). Who may write a tour, where an entry point
// leads, what the drawer's Tour tab holds, the tour's chats in brief and the
// Workflow row, without Qt or a store.
#include "bpr/core/tour_authoring.hpp"

#include <array>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr;
	using namespace bpr::core;

	auto expect(const bool aCondition, const std::string_view aMessage) -> void
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	[[nodiscard]] auto oid(const char aDigit) -> git_commit_oid
	{
		return *parse_git_commit_oid(std::string(40U, aDigit));
	}

	[[nodiscard]] auto stop(const std::uint64_t aId, std::string aTitle, const std::uint32_t aFirst = 0U, const std::uint32_t aLast = 0U) -> tour_stop
	{
		auto value  = tour_stop{ };
		value.Id    = tour_stop_id{ aId };
		value.Title = std::move(aTitle);
		value.Body  = "Why this stop matters.";
		if (aLast != 0U) {
			auto range       = tour_source_range{ };
			range.Path       = "src/engine/renderer.cpp";
			range.Commit     = oid('a');
			range.First.Side = diff_side::right;
			range.First.Line = aFirst - 1U;
			range.Last.Side  = diff_side::right;
			range.Last.Line  = aLast - 1U;
			value.Original   = range;
			value.Mapped     = range;
			value.Mapping    = tour_mapping::exact_original;
		}
		return value;
	}

	[[nodiscard]] auto published(const bool aOwn) -> tour_remote_binding
	{
		auto binding   = tour_remote_binding{ };
		binding.Entity = "IC_root";
		binding.Own    = aOwn;
		return binding;
	}

	[[nodiscard]] auto turn(const std::uint64_t aId, const tour_thread& aThread, std::string aQuestion, std::string aReply, const tour_agent_run_state aState = tour_agent_run_state::answered) -> tour_agent_run
	{
		auto run     = tour_agent_run{ };
		run.Id       = tour_agent_run_id{ aId };
		run.Request  = tour_agent_request::ask;
		run.State    = aState;
		run.Thread   = aThread;
		run.Question = std::move(aQuestion);
		run.Reply    = std::move(aReply);
		return run;
	}

	[[nodiscard]] auto about(const std::uint64_t aStop) -> tour_thread
	{
		return { .Kind = tour_thread_kind::stop, .Stop = tour_stop_id{ aStop } };
	}

	void writing_is_the_authors()
	{
		expect(!tour_writing_offered(std::nullopt), "someone else's pull request, an anonymous read and a closed one offer no tour writing");
		for (const auto own : { author_case::local_draft, author_case::draft_pull_request, author_case::open_pull_request }) {
			expect(tour_writing_offered(own), "each of the author's cases offers it");
		}
		// The rule is Author's own: a closed pull request of mine has no case.
		expect(!tour_writing_offered(author_case_of({ .PullRequest = true, .Author = "me", .Viewer = "me", .Open = false })), "a closed pull request's tour is followed, not written");
		expect(tour_writing_offered(author_case_of({ .PullRequest = true, .Author = "Me", .Viewer = "me", .Open = true, .Draft = false })), "the signed-in login that opened an open pull request writes its tour");
		expect(!tour_writing_offered(author_case_of({ .PullRequest = true, .Author = "them", .Viewer = "me", .Open = true })), "a reviewer does not");
	}

	void every_entry_point_leads_to_the_tab_in_author()
	{
		const auto points = std::array{ tour_entry_point::prepare, tour_entry_point::workflow_row, tour_entry_point::overview, tour_entry_point::edit_tour, tour_entry_point::add_stop };
		for (const auto point : points) {
			expect(decide_tour_entry(point, std::nullopt) == tour_entry{ }, "nothing of tour writing exists for anyone but the author");
			const auto entry = decide_tour_entry(point, author_case::open_pull_request);
			expect(entry.Offered && entry.OpenTab && entry.EnterAuthor, "each entry point brings the tab in front in Author");
			expect(entry.AtCurrentStop == (point == tour_entry_point::edit_tour), "only Edit tour keeps the follower's stop");
			expect(entry.EditNewStop == (point == tour_entry_point::add_stop), "only Add tour stop opens the new stop's fields (question 6: B)");
			expect(!stable_name(point).empty() && stable_name(point) != "unknown", "each has a name");
		}
		expect(decide_tour_entry(tour_entry_point::add_stop, author_case::local_draft).Offered, "a local draft's author adds stops too");
	}

	void a_draft_on_anothers_pull_request_is_shown_nowhere()
	{
		auto draft  = review_tour{ };
		draft.Stops = { stop(1, "The cache") };
		expect(tour_draft_shown(draft, author_case::open_pull_request), "the author's draft is shown");
		expect(!tour_draft_shown(draft, std::nullopt), "question 7: a private draft on a pull request I did not open is shown nowhere");
		auto imported     = draft;
		imported.ReadOnly = true;
		imported.Remote   = published(false);
		expect(tour_draft_shown(imported, std::nullopt), "a tour imported to follow is not such a draft");
		auto mine   = draft;
		mine.Remote = published(true);
		expect(tour_draft_shown(mine, std::nullopt), "a tour I published is still what GitHub shows once I may not write it");
	}

	void the_drawers_tour_tab()
	{
		using kind    = overview_tour_kind;
		using content = tour_drawer_content;
		expect(decide_tour_drawer_content(kind::hidden, false, false) == content::nothing, "no tour and not the author: no Tour tab");
		expect(decide_tour_drawer_content(kind::prepare, false, true) == content::invitation, "the author with no tour is invited");
		expect(decide_tour_drawer_content(kind::hidden, false, true) == content::invitation, "and is invited whatever Overview's tab decided");
		expect(decide_tour_drawer_content(kind::prepare, false, false) == content::nothing, "an invitation is never a reviewer's");
		expect(decide_tour_drawer_content(kind::reader, false, false) == content::follower, "a published tour is followed by anyone");
		expect(decide_tour_drawer_content(kind::writer, false, true) == content::follower, "the author follows their own tour beside a file's tab");
		expect(decide_tour_drawer_content(kind::writer, true, true) == content::chats, "beside the tour's tab the drawer holds the tour's chats");
		expect(decide_tour_drawer_content(kind::prepare, true, true) == content::chats, "also before the tour has a stop");
		expect(decide_tour_drawer_content(kind::reader, true, false) == content::follower, "a tab left in front once writing is no longer offered does not bring the chats");
		expect(stable_name(content::chats) == "chats" && stable_name(content::nothing) == "nothing", "each has a name");
	}

	void the_tours_chats_in_brief()
	{
		auto tour    = review_tour{ };
		tour.Stops   = { stop(7, "Where the change starts", 3U, 8U), stop(4, "The new resize", 10U, 14U), stop(9, "No chat here") };
		auto session = tour_agent_session{ };
		expect(plan_tour_chats(tour, session, std::nullopt, { }).empty(), "no chat, no row");
		// Turns in the order they were asked: stop 4, the whole tour, stop 7.
		session.Runs.push_back(turn(1, about(4), "Should this stop say the height is not checked?", "", tour_agent_run_state::running));
		session.Runs.push_back(turn(2, tour_thread{ }, "Is the tour in a good order?", "## Yes\n\nIt **reads** `top` down."));
		session.Runs.push_back(turn(3, about(7), "Why does the renderer clear before it presents?", "It clears the last frame."));
		// A drafting run is not a chat's turn.
		auto draft    = tour_agent_run{ };
		draft.Id      = tour_agent_run_id{ 4 };
		draft.Request = tour_agent_request::draft_tour;
		session.Runs.push_back(draft);
		const auto seen = std::vector<tour_chat_seen>{ { .Thread = about(7), .Seen = 1U } };
		const auto rows = plan_tour_chats(tour, session, std::nullopt, seen);
		expect(rows.size() == 3U, "a row for each part that has a chat, and none for the stop without one");
		expect(rows[0].Thread == tour_thread{ } && rows[0].Number == 0U && rows[0].Title.empty() && rows[0].Path.empty(), "the whole tour first");
		expect(rows[0].Activity == item_chat_activity::unread && rows[0].Rounds == 1U && rows[0].Answered == 1U && rows[0].Excerpt == "Yes" && !rows[0].ExcerptAsked,
			   "an answer not seen is new, and its first line is what was last said");
		expect(rows[1].Thread == about(7) && rows[1].Number == 1U && rows[1].Title == "Where the change starts" && rows[1].Path == "src/engine/renderer.cpp" && rows[1].First == 3U && rows[1].Last == 8U,
			   "then the stops in the tour's order, each with its place");
		expect(rows[1].Activity == item_chat_activity::read && rows[1].Excerpt == "It clears the last frame.", "a chat seen whole is read");
		expect(rows[2].Thread == about(4) && rows[2].Number == 2U && rows[2].Activity == item_chat_activity::answering && rows[2].Answered == 0U && rows[2].ExcerptAsked
				   && rows[2].Excerpt == "Should this stop say the height is not checked?",
			   "a running turn says what was asked of it");
		// A proposal a stop's turn made waits on its row.
		auto proposal = tour_proposal{ };
		auto item     = tour_proposal_item{ };
		item.Part     = tour_proposal_part::stop_text;
		item.Run      = tour_agent_run_id{ 3 };
		proposal.Items.push_back(item);
		expect(plan_tour_chats(tour, session, proposal, seen)[1].Activity == item_chat_activity::proposal_waiting, "a proposed part still undecided waits on its part's row");
		proposal.Items.front().Decision = tour_proposal_decision::accepted;
		expect(plan_tour_chats(tour, session, proposal, seen)[1].Activity == item_chat_activity::read, "and no longer once decided");
		// A stop the tour no longer has keeps its chat's row, last.
		tour.Stops.erase(tour.Stops.begin());
		const auto after = plan_tour_chats(tour, session, std::nullopt, seen);
		expect(after.size() == 3U && after[1].Thread == about(4) && after[1].Number == 1U && after[2].Thread == about(7) && after[2].Number == 0U && after[2].Title.empty(),
			   "a removed stop's chat is listed after the tour's own");
		// A turn that failed says what was asked.
		session.Runs.push_back(turn(5, tour_thread{ }, "And the tests?", "", tour_agent_run_state::failed));
		const auto failed = plan_tour_chats(tour, session, std::nullopt, { });
		expect(failed[0].Rounds == 2U && failed[0].Answered == 1U && failed[0].ExcerptAsked && failed[0].Excerpt == "And the tests?", "a turn that did not answer says what was asked of it");
		const auto read = std::vector<tour_chat_seen>{ { .Thread = tour_thread{ }, .Seen = 1U } };
		expect(plan_tour_chats(tour, session, std::nullopt, read)[0].Activity == item_chat_activity::read, "and is no new answer");
	}

	void a_chats_key()
	{
		expect(tour_chat_key(tour_thread{ }) == "tour" && tour_chat_key(about(12)) == "stop:12", "the whole tour and a stop each have a key");
		expect(tour_thread_of_key("tour") == tour_thread{ } && tour_thread_of_key("stop:12") == about(12), "and a key names its part again");
		for (const auto* const bad : { "", "stop:", "stop:0", "stop:x", "stop:12x", "stop:-1", "turn:4", "Tour" }) {
			expect(!tour_thread_of_key(bad).has_value(), "any other text names no part");
		}
		expect(decide_tour_chats_page(true, 0U) == report_chats_page::chat && decide_tour_chats_page(false, 0U) == report_chats_page::empty && decide_tour_chats_page(false, 2U) == report_chats_page::list,
			   "the three pages are the report's chats' own decision");
	}

	/// [[BPR-2653]]. The owner, 2026-12-16: "I'm not sure that the tour
	/// drawer tab or feedback drawer tab justify their existence anymore",
	/// and "in author that is, in review tour tab is still fine." Author's
	/// drawer has no Tour tab, so a tour is followed in Review.
	void a_tour_is_followed_in_review()
	{
		for (const auto mode : { author_mode::overview, author_mode::review, author_mode::discuss, author_mode::author }) {
			expect(tour_follow_mode(mode, false) == author_mode::review, std::string{ stable_name(mode) } + ": Start tour, a link and Open in tour follow in Review");
		}
		expect(tour_follow_mode(author_mode::author, true) == author_mode::author, "a stop's place pressed in the tour's own tab keeps Author: the author is writing");
		for (const auto mode : { author_mode::overview, author_mode::review, author_mode::discuss }) {
			expect(tour_follow_mode(mode, true) == author_mode::review, std::string{ stable_name(mode) } + ": the tour's tab stands in Author alone, so a place pressed anywhere else is the follower's");
		}
	}

	void the_workflow_row()
	{
		expect(!decide_tour_workflow_row(nullptr, std::nullopt).Shown, "no Review tour row where tour writing is not offered");
		const auto none = decide_tour_workflow_row(nullptr, author_case::open_pull_request);
		expect(none.Shown && none.State == tour_workflow_state::not_started && none.Stops == 0U, "the author with nothing loaded: not started");
		auto draft = review_tour{ };
		expect(decide_tour_workflow_row(&draft, author_case::draft_pull_request).State == tour_workflow_state::not_started, "a draft with no stop is not started");
		draft.Head         = oid('b');
		draft.Stops        = { stop(1, "The cache", 3U, 8U), stop(2, "The key", 10U, 12U) };
		const auto writing = decide_tour_workflow_row(&draft, author_case::open_pull_request);
		expect(writing.State == tour_workflow_state::draft && writing.Stops == 2U && writing.ToAccept == 2U, "a private draft says its stops and how many are to accept");
		draft.Stops[0].Acceptance = accept_tour_stop(draft, draft.Stops[0], { });
		const auto accepted       = decide_tour_workflow_row(&draft, author_case::open_pull_request);
		expect(accepted.ToAccept == 1U, "an accepted stop is no longer to accept");
		draft.Remote = published(true);
		expect(decide_tour_workflow_row(&draft, author_case::open_pull_request).State == tour_workflow_state::published, "a tour on GitHub is published");
		expect(!decide_tour_workflow_row(&draft, std::nullopt).Shown, "and has no row for anyone else");
		// In the checklist: under Prepare, after the workflow's own rows.
		auto checklist          = author_checklist{ };
		checklist.Rows          = { { .Id = "context", .Task = "Gather context", .Section = checklist_section::prepare },
									{ .Id = "branch", .Task = "Branch is on GitHub", .Section = checklist_section::publish } };
		checklist.Ready         = true;
		checklist.RequiredUnmet = 0U;
		const auto listed       = with_tour_row(checklist, writing);
		expect(listed.Rows.size() == 3U && listed.Rows[1].Id == tour_checklist_row_id && listed.Rows[1].Task == "Review tour" && listed.Rows[1].Section == checklist_section::prepare
				   && listed.Rows[1].Runner == checklist_runner::author && listed.Rows[1].Mark == checklist_mark::in_hand && !listed.Rows[1].Required,
			   "the Review tour row stands under Prepare, after the workflow's rows, the author's own");
		expect(listed.Ready && listed.RequiredUnmet == 0U, "and holds nothing back");
		expect(with_tour_row(checklist, none).Rows[1].Mark == checklist_mark::not_yet, "not started is not yet run");
		expect(with_tour_row(checklist, decide_tour_workflow_row(&draft, author_case::open_pull_request)).Rows[1].Mark == checklist_mark::observed, "published is seen done");
		expect(with_tour_row(checklist, tour_workflow_row{ }) == checklist, "no row where it is not shown");
		auto bare = author_checklist{ };
		bare.Rows = { { .Id = "pull-request", .Task = "The pull request is on GitHub", .Section = checklist_section::publish } };
		expect(with_tour_row(bare, none).Rows.front().Id == tour_checklist_row_id, "with no preparation row it is the first");
	}
} // namespace

auto main() -> int
{
	writing_is_the_authors();
	every_entry_point_leads_to_the_tab_in_author();
	a_draft_on_anothers_pull_request_is_shown_nowhere();
	the_drawers_tour_tab();
	the_tours_chats_in_brief();
	a_chats_key();
	a_tour_is_followed_in_review();
	the_workflow_row();
	std::cout << "tour authoring core tests passed\n";
	return EXIT_SUCCESS;
}
