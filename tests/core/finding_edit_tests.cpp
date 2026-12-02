// [[BPR-2465]]. A finding's chat proposes changes to the finding and its
// comment; the core reads, judges, plans and applies them, and keeps what a
// person applied apart from the agent's own text. Without Qt, a host or an
// agent.
#include "bpr/core/agent_follow_up.hpp"
#include "bpr/core/chat_transcript.hpp"
#include "bpr/core/finding_edit.hpp"
#include "bpr/core/report_chats.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace {
	using namespace bpr;
	using core::finding_edit_refusal;
	using core::finding_edit_scope;
	using core::finding_place;
	using core::finding_target_standing;

	auto expect(const bool aCondition, const std::string_view aMessage) -> void
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	auto contains(const std::string& aText, const std::string_view aPart) -> bool { return aText.find(aPart) != std::string::npos; }

	/// A header of sixteen lines at the head whose changes begin at line 7:
	/// GitHub attaches a comment on lines 4 to 16 and not on lines 1 to 3.
	auto header_lines() -> core::line_correspondence
	{
		return { .LeftLines = 11U, .RightLines = 16U, .Unchanged = { { .Left = 0U, .Right = 0U, .Length = 6U }, { .Left = 6U, .Right = 7U, .Length = 3U }, { .Left = 9U, .Right = 11U, .Length = 1U }, { .Left = 10U, .Right = 15U, .Length = 1U } } };
	}

	auto read_facts() -> core::finding_target_facts { return { .FileInPullRequest = true, .Reading = false, .BaseToHead = header_lines() }; }

	auto finding() -> core::finding_content
	{
		auto content         = core::finding_content{ };
		content.Label        = "issue (non-blocking)";
		content.Title        = "Nothing says which thread owns the renderer";
		content.Body         = "The class has no word on its thread. `resize` on line 7 has the same gap.";
		content.Place        = { .Path = "src/engine/renderer.h", .First = 3U, .Last = 3U };
		content.Comment      = "issue (non-blocking): say which thread may call this.";
		content.CommentPlace = content.Place;
		return content;
	}

	auto subject() -> core::follow_up_subject
	{
		auto item             = core::follow_up_subject{ };
		item.Kind             = core::follow_up_subject_kind::suggested_comment;
		item.Key              = "report:4:2";
		item.Finding          = finding();
		item.Path             = item.Finding->Place.Path;
		item.First            = 3U;
		item.Last             = 3U;
		item.Title            = item.Finding->Title;
		item.Text             = item.Finding->Comment;
		item.Commentable      = { { 4U, 16U } };
		item.CommentableKnown = true;
		return item;
	}

	constexpr auto move_block = std::string_view{ "```bpr-finding-edit\n{\"schema\":\"bpr.finding-edit.v1\",\"first_line\":7}\n```" };

	void test_an_answer_is_read()
	{
		const auto plain = core::read_finding_edit_answer("  It reads the height as it arrives.  ");
		expect(plain.Block == core::finding_edit_block::absent && plain.Prose == "It reads the height as it arrives." && !plain.Request, "an answer with no block is its prose");

		const auto moved = core::read_finding_edit_answer("Line 7 is where `resize` is declared.\n\n" + std::string{ move_block } + "\n\nNothing changes until you apply it.");
		expect(moved.Block == core::finding_edit_block::complete && moved.Prose == "Line 7 is where `resize` is declared.\n\nNothing changes until you apply it.", "the block is taken out of what the chat shows");
		expect(moved.Request && moved.Request->Place == std::optional{ finding_place{ .Path = "", .First = 7U, .Last = 7U } } && !moved.Request->Label && !moved.Request->Comment && !moved.Request->Scope,
			   "a first line alone is one line of the same file, and nothing else changes");

		const auto whole = core::read_finding_edit_answer(
			"```bpr-finding-edit\n"
			R"({"schema":"bpr.finding-edit.v1","path":"src/engine/renderer.cpp","first_line":12,"last_line":13,"applies_to":"comment","label":"nitpick","title":" Clamp both ","explanation":"Two lines.\n\nSecond.","comment":"nitpick: clamp.\n\n```suggestion\nx\n```"})"
			"\n```\n");
		expect(whole.Block == core::finding_edit_block::complete && whole.Prose.empty() && whole.Request, "a block may be the whole answer");
		expect(whole.Request->Place == std::optional{ finding_place{ .Path = "src/engine/renderer.cpp", .First = 12U, .Last = 13U } } && whole.Request->Scope == std::optional{ finding_edit_scope::comment }
				   && whole.Request->Label == std::optional<std::string>{ "nitpick" } && whole.Request->Title == std::optional<std::string>{ "Clamp both" } && whole.Request->Body == std::optional<std::string>{ "Two lines.\n\nSecond." }
				   && whole.Request->Comment == std::optional<std::string>{ "nitpick: clamp.\n\n```suggestion\nx\n```" },
			   "every member is read, trimmed, and a fence inside a string is the string's");

		const auto file = core::read_finding_edit_answer("```bpr-finding-edit\n{\"schema\":\"bpr.finding-edit.v1\",\"path\":\"README.md\"}\n```");
		expect(file.Request && file.Request->Place == std::optional{ finding_place{ .Path = "README.md", .First = 0U, .Last = 0U } }, "a path alone names the file");

		const auto last = core::read_finding_edit_answer("First.\n\n```bpr-finding-edit\n{\"schema\":\"bpr.finding-edit.v1\",\"first_line\":2}\n```\n\nNo, rather:\n\n" + std::string{ move_block });
		expect(last.Request && last.Request->Place && last.Request->Place->First == 7U, "the last block is the proposal");

		for (const auto* const broken : { "```bpr-finding-edit\n{\"schema\":\"bpr.finding-edit.v2\",\"first_line\":7}\n```", "```bpr-finding-edit\n{\"schema\":\"bpr.finding-edit.v1\",\"last_line\":7}\n```",
										  "```bpr-finding-edit\n{\"schema\":\"bpr.finding-edit.v1\",\"first_line\":0}\n```", "```bpr-finding-edit\n{\"schema\":\"bpr.finding-edit.v1\",\"first_line\":\"7\"}\n```",
										  "```bpr-finding-edit\n{\"schema\":\"bpr.finding-edit.v1\",\"applies_to\":\"everything\"}\n```", "```bpr-finding-edit\n{\"schema\":\"bpr.finding-edit.v1\",\"first_line\":7\n```",
										  "```bpr-finding-edit\n[7]\n```", "```bpr-finding-edit\nmove it to line 7\n```" }) {
			const auto read = core::read_finding_edit_answer(std::string{ "I tried.\n\n" } + broken);
			expect(read.Block == core::finding_edit_block::unreadable && !read.Request && read.Prose == "I tried.", std::string{ "a block that is not the schema's object is unreadable and never shown as prose: " } + broken);
		}
		expect(core::read_finding_edit_answer(std::string{ move_block }) == core::read_finding_edit_answer(std::string{ move_block }), "equal answers, equal readings");
	}

	void test_a_place_is_judged()
	{
		const auto facts = read_facts();
		const auto at    = [](const std::uint32_t aFirst, const std::uint32_t aLast) { return finding_place{ .Path = "src/engine/renderer.h", .First = aFirst, .Last = aLast }; };
		const auto on    = core::judge_finding_target(at(7U, 7U), facts);
		expect(on.Standing == finding_target_standing::attachable && on.applies() && on.HeadLines == 16U && on.Placement == core::github_diff_placement::in_diff && !on.Nearest, "a line inside the changes is attachable");
		expect(core::judge_finding_target(at(4U, 4U), facts).Standing == finding_target_standing::attachable && core::judge_finding_target(at(4U, 16U), facts).Standing == finding_target_standing::attachable,
			   "the hunk's first line and a range inside it are attachable");
		const auto off = core::judge_finding_target(at(3U, 3U), facts);
		expect(off.Standing == finding_target_standing::unattachable && off.applies() && off.Refusal == core::finding_target_refusal::none && off.Placement == core::github_diff_placement::outside_diff
				   && off.Nearest == std::optional{ 4U },
			   "a line of the file outside the changes is not refused: it is unattachable, and the nearest line GitHub takes is named");
		const auto range = core::judge_finding_target(at(2U, 5U), facts);
		expect(range.Standing == finding_target_standing::unattachable && range.Placement == core::github_diff_placement::range_outside_diff, "a range partly outside the changes is unattachable");
		const auto gone = core::judge_finding_target(at(17U, 17U), facts);
		expect(gone.Standing == finding_target_standing::refused && gone.Refusal == core::finding_target_refusal::no_such_line && !gone.applies() && gone.HeadLines == 16U, "a line the head does not have is refused");
		expect(core::judge_finding_target(at(15U, 17U), facts).Refusal == core::finding_target_refusal::no_such_line, "and a range that runs past the file's end");
		auto elsewhere              = facts;
		elsewhere.FileInPullRequest = false;
		const auto outside          = core::judge_finding_target(at(7U, 7U), elsewhere);
		expect(outside.Standing == finding_target_standing::refused && outside.Refusal == core::finding_target_refusal::not_in_pull_request, "a file the pull request does not change is refused");
		expect(core::judge_finding_target(at(0U, 0U), facts).Standing == finding_target_standing::file, "a file with no line is the file's finding");
		const auto reading = core::judge_finding_target(at(7U, 7U), { .FileInPullRequest = true, .Reading = true, .BaseToHead = std::nullopt });
		expect(reading.Standing == finding_target_standing::reading && !reading.applies(), "while the file's lines are read, Apply waits");
		const auto unknown = core::judge_finding_target(at(7U, 7U), { .FileInPullRequest = true, .Reading = false, .BaseToHead = std::nullopt });
		expect(unknown.Standing == finding_target_standing::unverified && unknown.applies(), "lines that cannot be known do not stop a move: the draft checks its line");
		for (const auto& bad : { finding_place{ .Path = "", .First = 7U, .Last = 7U }, finding_place{ .Path = "a.h", .First = 7U, .Last = 6U }, finding_place{ .Path = "a.h", .First = 0U, .Last = 4U }, finding_place{ } }) {
			expect(core::judge_finding_target(bad, facts).Refusal == core::finding_target_refusal::bad_place, "a malformed place, or none, is refused");
		}
		expect(core::finding_place_text(at(12U, 13U)) == "src/engine/renderer.h:12-13" && core::finding_place_text(at(7U, 7U)) == "src/engine/renderer.h:7" && core::finding_place_text(at(0U, 0U)) == "src/engine/renderer.h",
			   "a place reads as a report writes it");
	}

	void test_a_proposal_is_planned()
	{
		const auto now    = finding();
		auto       ask    = core::finding_edit_request{ };
		ask.Place         = finding_place{ .Path = "", .First = 7U, .Last = 7U };
		const auto moved  = core::plan_finding_edit(now, ask, 9U, read_facts());
		const auto target = finding_place{ .Path = "src/engine/renderer.h", .First = 7U, .Last = 7U };
		expect(moved.Refusal == finding_edit_refusal::none && moved.Proposal && moved.Proposal->Id == 9U && moved.Proposal->Before == now, "a move makes a proposal of the finding as it stands");
		expect(moved.Proposal->After.Place == target && moved.Proposal->After.CommentPlace == target && moved.Proposal->After.Title == now.Title && moved.Proposal->After.Comment == now.Comment,
			   "the finding and its comment move together, in the same file, and nothing else changes");
		expect(moved.Proposal->Changes == core::finding_edit_changes{ .Place = true } && moved.Proposal->Suggested == finding_edit_scope::finding_and_comment
				   && core::finding_edit_scopes(moved.Proposal->Changes) == std::vector{ finding_edit_scope::finding_and_comment, finding_edit_scope::finding, finding_edit_scope::comment },
			   "a move is offered for both by default, or for either alone");
		expect(moved.Proposal->Target.Standing == finding_target_standing::attachable && !moved.Proposal->SuggestionMoves, "its place is judged");
		expect(core::plan_finding_edit(now, ask, 9U, read_facts()) == moved, "equal inputs, equal plans");

		ask.Scope = finding_edit_scope::comment;
		expect(core::plan_finding_edit(now, ask, 9U, read_facts()).Proposal->Suggested == finding_edit_scope::comment, "the agent's scope is the one first chosen");

		auto same  = core::finding_edit_request{ };
		same.Place = now.Place;
		same.Title = " " + now.Title + "\n";
		same.Label = "";
		expect(core::plan_finding_edit(now, same, 9U, read_facts()).Refusal == finding_edit_refusal::nothing_changes && !core::plan_finding_edit(now, same, 9U, read_facts()).Proposal,
			   "the finding as it stands, or a blank label, is no proposal");

		auto words        = core::finding_edit_request{ };
		words.Label       = "nitpick";
		words.Title       = "Say which thread owns it";
		words.Body        = "";
		words.Comment     = "nitpick: name the thread.";
		words.Scope       = finding_edit_scope::finding;
		const auto edited = core::plan_finding_edit(now, words, 3U, { });
		expect(edited.Proposal && edited.Proposal->Changes == core::finding_edit_changes{ .Place = false, .Label = true, .Title = true, .Body = true, .Comment = true }, "its label, title, explanation and comment change");
		expect(edited.Proposal->After.Body.empty() && edited.Proposal->After.Place == now.Place && edited.Proposal->Suggested == finding_edit_scope::finding, "an explanation may be emptied; its place stays");
		auto onlyComment    = core::finding_edit_request{ };
		onlyComment.Comment = "question: which thread?";
		onlyComment.Scope   = finding_edit_scope::finding;
		const auto comment  = core::plan_finding_edit(now, onlyComment, 3U, { });
		expect(comment.Proposal && core::finding_edit_scopes(comment.Proposal->Changes) == std::vector{ finding_edit_scope::comment } && comment.Proposal->Suggested == finding_edit_scope::comment,
			   "a change to the comment's words alone is the comment's, whatever scope the agent named");

		auto longTitle  = core::finding_edit_request{ };
		longTitle.Title = std::string(core::maximum_finding_edit_title_bytes + 1U, 'x');
		expect(core::plan_finding_edit(now, longTitle, 3U, { }).Refusal == finding_edit_refusal::too_long, "a part longer than a finding keeps is refused");
		auto badPlace  = core::finding_edit_request{ };
		badPlace.Place = finding_place{ .Path = "", .First = 9U, .Last = 4U };
		expect(core::plan_finding_edit(now, badPlace, 3U, { }).Refusal == finding_edit_refusal::bad_place, "a malformed place is refused");

		auto gone         = core::finding_edit_request{ };
		gone.Place        = finding_place{ .Path = "", .First = 40U, .Last = 40U };
		const auto refuse = core::plan_finding_edit(now, gone, 3U, read_facts());
		expect(refuse.Proposal && refuse.Proposal->Target.Refusal == core::finding_target_refusal::no_such_line, "a place the file does not have still makes a proposal, which says why it cannot be applied");

		auto suggested    = now;
		suggested.Comment = "issue: clamp.\n\n```suggestion\nint Height = 1;\n```";
		expect(core::plan_finding_edit(suggested, ask, 3U, read_facts()).Proposal->SuggestionMoves, "a suggested change moved with its comment, unrewritten, is said to be for other lines");
		auto rewritten    = ask;
		rewritten.Comment = "issue: clamp it here.";
		expect(!core::plan_finding_edit(suggested, rewritten, 3U, read_facts()).Proposal->SuggestionMoves, "one given again is not");
	}

	void test_an_apply_is_decided()
	{
		const auto now    = finding();
		auto       ask    = core::finding_edit_request{ };
		ask.Place         = finding_place{ .Path = "", .First = 7U, .Last = 7U };
		ask.Title         = "resize does not say which thread may call it";
		ask.Comment       = "issue (non-blocking): say which thread may call resize.";
		const auto plan   = *core::plan_finding_edit(now, ask, 4U, read_facts()).Proposal;
		const auto target = plan.After.Place;

		const auto both = core::apply_finding_edit(plan, finding_edit_scope::finding_and_comment, now, read_facts());
		expect(both.Refusal == finding_edit_refusal::none && both.Result == plan.After && both.FindingChanged && both.CommentMoved && both.CommentReworded && both.Target.Standing == finding_target_standing::attachable,
			   "both: the finding and its comment are the proposal's");
		const auto alone = core::apply_finding_edit(plan, finding_edit_scope::finding, now, read_facts());
		expect(alone.Refusal == finding_edit_refusal::none && alone.Result.Place == target && alone.Result.Title == *ask.Title && alone.Result.CommentPlace == now.CommentPlace && alone.Result.Comment == now.Comment
				   && alone.FindingChanged && !alone.CommentMoved && !alone.CommentReworded,
			   "the finding alone: its comment stays where and as it was");
		const auto comment = core::apply_finding_edit(plan, finding_edit_scope::comment, now, read_facts());
		expect(comment.Refusal == finding_edit_refusal::none && comment.Result.Place == now.Place && comment.Result.Title == now.Title && comment.Result.CommentPlace == target && comment.Result.Comment == *ask.Comment
				   && !comment.FindingChanged && comment.CommentMoved && comment.CommentReworded,
			   "the comment alone: the finding in the report stays");

		auto changed     = now;
		changed.Title    = "Someone changed it meanwhile";
		const auto stale = core::apply_finding_edit(plan, finding_edit_scope::finding_and_comment, changed, read_facts());
		expect(stale.Refusal == finding_edit_refusal::target_changed && stale.Result == changed, "a finding that changed since the proposal is not written over");

		auto words          = core::finding_edit_request{ };
		words.Comment       = "question: which thread?";
		const auto reworded = *core::plan_finding_edit(now, words, 5U, { }).Proposal;
		expect(core::apply_finding_edit(reworded, finding_edit_scope::finding, now, { }).Refusal == finding_edit_refusal::nothing_chosen, "a scope the proposal changes nothing of is refused");
		expect(core::apply_finding_edit(reworded, finding_edit_scope::comment, now, { }).Refusal == finding_edit_refusal::none, "words change with no facts about a place");

		expect(core::apply_finding_edit(plan, finding_edit_scope::finding_and_comment, now, { .FileInPullRequest = true, .Reading = true, .BaseToHead = std::nullopt }).Refusal == finding_edit_refusal::reading,
			   "a move waits while the file's lines are read");
		expect(core::apply_finding_edit(plan, finding_edit_scope::finding_and_comment, now, { .FileInPullRequest = false, .Reading = false, .BaseToHead = std::nullopt }).Refusal == finding_edit_refusal::not_in_pull_request,
			   "and is judged again when applied: a file no longer in the pull request is refused");
		auto shorter                   = read_facts();
		shorter.BaseToHead->RightLines = 16U;
		auto past                      = core::finding_edit_request{ };
		past.Place                     = finding_place{ .Path = "", .First = 17U, .Last = 17U };
		expect(core::apply_finding_edit(*core::plan_finding_edit(now, past, 6U, { .FileInPullRequest = true }).Proposal, finding_edit_scope::finding_and_comment, now, shorter).Refusal == finding_edit_refusal::no_such_line,
			   "a line found missing at Apply is refused");
		auto off         = core::finding_edit_request{ };
		off.Place        = finding_place{ .Path = "", .First = 2U, .Last = 2U };
		const auto still = core::apply_finding_edit(*core::plan_finding_edit(now, off, 7U, read_facts()).Proposal, finding_edit_scope::finding_and_comment, now, read_facts());
		expect(still.Refusal == finding_edit_refusal::none && still.Target.Standing == finding_target_standing::unattachable && still.Target.Nearest == std::optional{ 4U },
			   "a line GitHub cannot attach to is applied all the same, and said to be unattachable");
	}

	void test_edits_are_kept_apart_from_the_agents_text()
	{
		const auto original = finding();
		auto       digest   = core::agent_findings_digest{ };
		digest[0]           = 7U;
		auto now            = original;
		now.Place           = { .Path = original.Place.Path, .First = 7U, .Last = 7U };
		now.CommentPlace    = now.Place;
		const auto moved    = core::finding_edit_record_of(digest, 2U, original, now);
		expect(moved.Findings == digest && moved.Ordinal == 2U && moved.Place == std::optional{ now.Place } && moved.CommentPlace == std::optional{ now.Place } && !moved.Label && !moved.Title && !moved.Body && !moved.Comment
				   && !moved.empty() && core::valid(moved),
			   "a record holds only what differs from the agent's own");
		expect(core::edited_finding(original, moved) == now, "and gives the finding as it stands back");
		expect(core::finding_edit_record_of(digest, 2U, original, original).empty() && core::edited_finding(original, { }) == original, "a finding put back as written has no record: the original is always there");

		auto history = core::finding_history_of(original, moved);
		expect(history.Moved && history.From == original.Place && !history.Edited && !history.CommentApart && !history.CommentReworded && history.any(), "the history says it moved, and from where");
		expect(core::finding_history_words(history, now.Place) == "Moved from line 3 by you.", "in the same file, by its line");
		auto other         = now;
		other.Place        = { .Path = "src/engine/renderer.cpp", .First = 12U, .Last = 13U };
		other.CommentPlace = other.Place;
		other.Title        = "Clamp both";
		const auto across  = core::finding_edit_record_of(digest, 2U, original, other);
		expect(core::finding_history_words(core::finding_history_of(original, across), other.Place) == "Moved from `src/engine/renderer.h:3` and edited by you.", "from another file, by its whole place, and edited");
		auto reworded    = original;
		reworded.Label   = "nitpick";
		reworded.Comment = "nitpick: name the thread.";
		expect(core::finding_history_words(core::finding_history_of(original, core::finding_edit_record_of(digest, 2U, original, reworded)), original.Place) == "Edited by you. Its comment was changed by you.",
			   "an edit and a comment's change are each said");
		auto apart         = original;
		apart.CommentPlace = now.Place;
		expect(core::finding_history_words(core::finding_history_of(original, core::finding_edit_record_of(digest, 2U, original, apart)), original.Place) == "Its comment goes on line 7.", "a comment moved alone is said to go where it goes");
		auto left         = now;
		left.CommentPlace = original.Place;
		left.Comment      = "nitpick: name the thread.";
		expect(core::finding_history_words(core::finding_history_of(original, core::finding_edit_record_of(digest, 2U, original, left)), left.Place) == "Moved from line 3 by you. Its comment, changed by you, goes on line 3.",
			   "a finding moved alone says where its comment stayed");
		expect(core::finding_history_words({ }, original.Place).empty() && !core::finding_history_of(original, { }).any(), "no edit, no words");

		auto memory = core::finding_edit_memory{ };
		expect(memory.remember(moved) && !memory.remember(moved) && memory.size() == 1U && memory.recall(digest, 2U) == moved, "an edit is kept once");
		expect(memory.recall(digest, 3U).empty() && memory.recall(digest, 3U).Ordinal == 3U, "a finding never edited recalls nothing");
		auto invalid  = moved;
		invalid.Title = std::string(core::maximum_finding_edit_title_bytes + 1U, 'x');
		expect(!core::valid(invalid) && !memory.remember(invalid) && memory.recall(digest, 2U) == moved, "a record beyond its bounds is not kept");
		auto empty     = core::finding_edit_record{ };
		empty.Findings = digest;
		empty.Ordinal  = 2U;
		expect(memory.remember(empty) && memory.size() == 0U && !memory.remember(empty), "an empty record forgets the edit: the original is restored");

		// What a store read back is older than what was remembered meanwhile.
		auto later   = core::finding_edit_memory{ };
		auto touched = moved;
		touched.Body = std::string{ "Changed before the store answered." };
		expect(later.remember(touched), "an edit made before the store answered is kept");
		auto second    = moved;
		second.Ordinal = 5U;
		later.adopt({ moved, second });
		expect(later.recall(digest, 2U) == touched && later.recall(digest, 5U) == second && later.records() == std::vector{ second, touched }, "the store's records are adopted under it, oldest first");
		auto bounded = core::finding_edit_memory{ };
		for (auto ordinal = std::uint32_t{ 0U }; ordinal <= core::maximum_remembered_finding_edits; ++ordinal) {
			auto each    = moved;
			each.Ordinal = ordinal;
			static_cast<void>(bounded.remember(each));
		}
		expect(bounded.size() == core::maximum_remembered_finding_edits && bounded.recall(digest, 0U).empty() && !bounded.recall(digest, 1U).empty(), "the memory is bounded: the least recently changed goes first");
	}

	void test_the_report_shows_the_edit()
	{
		const auto report   = core::dress_report("# Review of #21\n\n**Verdict:** Ready with comments\n\nSmall things.\n\n## Worth a look\n\n"
												 "### issue (non-blocking): Nothing says which thread owns the renderer\n\n`src/engine/renderer.h:3`\n\n"
												 "The class has no word on its thread.\n\n```cpp\nclass Renderer\n```\n\nThe same goes for `resize` on line 7.\n\n"
												 "### nitpick: The comment says what, not why\n\n`src/engine/renderer.cpp:11`\n\nIt restates the code.\n");
		const auto findings = core::report_findings(report);
		expect(report.Sections.size() == 1U && report.Sections[0].Items.size() == 2U && findings.size() == 2U, "the report has two findings");
		const auto& item     = report.Sections[0].Items[0];
		const auto  original = core::finding_content_of(item, findings[0]);
		expect(original.Label == "issue (non-blocking)" && original.Title == "Nothing says which thread owns the renderer" && original.Body == "The class has no word on its thread.\n\nThe same goes for `resize` on line 7."
				   && original.Place == finding_place{ .Path = "src/engine/renderer.h", .First = 3U, .Last = 3U } && original.CommentPlace == original.Place && original.Comment == findings[0].Comment,
			   "a finding's content is its label, heading, paragraphs and place, with the comment its keep action starts from");
		expect(core::edit_report(report, { }) == report, "no edits, the report as written");
		expect(core::edit_report(report, { { .Outline = item.Outline, .Now = original, .History = { } } }) == report, "an edit that changes nothing leaves the report, its tally too, as written");

		auto now           = original;
		now.Place          = { .Path = "src/engine/renderer.h", .First = 7U, .Last = 7U };
		now.CommentPlace   = now.Place;
		now.Label          = "nitpick";
		now.Title          = "resize does not say which thread may call it";
		now.Body           = "Nothing names the render thread.";
		auto        digest = core::agent_findings_digest{ };
		const auto  record = core::finding_edit_record_of(digest, item.Outline, original, now);
		const auto  shown  = core::edit_report(report, { { .Outline = item.Outline, .Now = now, .History = core::finding_history_of(original, record) } });
		const auto& edited = shown.Sections[0].Items[0];
		expect(edited.Place == "src/engine/renderer.h:7" && edited.PlaceLink.empty() && edited.Label == "nitpick" && edited.Tone == core::report_tone_of("nitpick") && edited.Heading == now.Title, "the item wears its place, label, tone and title as they are now");
		expect(edited.Body.size() == 2U && edited.Body[0].Kind == core::dressed_block_kind::paragraph && edited.Body[0].Text == now.Body && edited.Body[1].Kind == core::dressed_block_kind::code && edited.Body[1] == item.Body[1],
			   "its explanation stands where its first paragraph stood, its quoted code kept");
		expect(shown.Sections[0].Items[1] == report.Sections[0].Items[1] && shown.Title == report.Title && shown.Summary == report.Summary, "everything else is as written");
		expect(report.Tally.size() == 2U && shown.Tally.size() == 1U && shown.Tally[0].Word == "nitpick" && shown.Tally[0].Count == 2U && shown.Tally[0].First == item.Outline, "the tally counts each finding under its label now");
		expect(core::report_findings(shown).size() == 2U && core::report_findings(shown)[0].Outline == findings[0].Outline, "and the findings still name the same items");
	}

	void test_the_chat_proposes_and_the_person_applies()
	{
		auto state = core::open_follow_up(subject());
		expect(core::valid(state.Subject), "a report's finding is an item");
		auto misplaced = subject();
		misplaced.Kind = core::follow_up_subject_kind::draft;
		expect(!core::valid(misplaced), "only a suggested comment is a report's finding");

		const auto asked = core::ask_follow_up(state, "retarget this to line 7");
		expect(asked.Request && contains(asked.Request->Message, "bpr.finding-edit.v1") && contains(asked.Request->Message, "```bpr-finding-edit") && contains(asked.Request->Message, "never say it cannot be done"),
			   "the message says what the agent can change and the block to answer with");
		expect(contains(asked.Request->Message, "- Label: issue (non-blocking)") && contains(asked.Request->Message, "- Title: Nothing says which thread owns the renderer") && contains(asked.Request->Message, "- Place: src/engine/renderer.h line 3")
				   && contains(asked.Request->Message, "`resize` on line 7 has the same gap."),
			   "and carries the finding's own parts");
		expect(contains(asked.Request->Message, "those are lines 4-16. The comment's place is outside them, so GitHub cannot attach it there."), "and where GitHub attaches a comment in the file");
		expect(contains(std::string{ core::follow_up_instructions }, "bpr-finding-edit") && contains(std::string{ core::follow_up_instructions }, "never refuse"), "the chat's instructions say a move is proposed, not refused");
		expect(core::settle_follow_up(state, asked.Request->Id, "Line 7 declares `resize`, which the finding is about.\n\n" + std::string{ move_block }) == core::follow_up_refusal::none, "the answer settles");
		expect(state.Rounds.size() == 1U && state.Rounds[0].Answer == "Line 7 declares `resize`, which the finding is about." && state.Edit && state.Edit->Id == asked.Request->Id && state.EditRefused == finding_edit_refusal::none,
			   "the round is the answer without its block, and the block is a proposal");
		expect(state.Edit->Changes.Place && state.Edit->Target.Standing == finding_target_standing::reading && state.Subject.First == 3U, "its place is not judged yet, and nothing moved");
		expect(core::summarize_item_chat(state).Proposal, "the chat in brief says a proposal waits");
		const auto transcript = core::project_follow_up(state, { .Agent = "Fixture agent", .Seconds = { } });
		expect(transcript.Turns.size() == 2U && transcript.Turns[1].Id == "report:4:2/edit/" + std::to_string(state.Edit->Id) && transcript.Turns[1].Attachments.size() == 1U, "the proposal is a turn of its own under the answer");
		const auto* const card = std::get_if<core::chat_finding_edit_proposal>(&transcript.Turns[1].Attachments[0].Payload);
		expect(card != nullptr && card->Proposal == *state.Edit && card->Usable, "drawn from the proposal, and usable while nothing runs");

		expect(core::apply_follow_up_edit(state, state.Edit->Id, finding_edit_scope::finding_and_comment, { .FileInPullRequest = true, .Reading = true, .BaseToHead = std::nullopt }).Refusal == finding_edit_refusal::reading && state.Edit
				   && state.EditRefused == finding_edit_refusal::reading,
			   "Apply waits for the file's lines");
		expect(core::judge_follow_up_edit(state, read_facts()) && state.Edit->Target.Standing == finding_target_standing::attachable && !core::judge_follow_up_edit(state, read_facts()), "the host's facts judge the place, once");
		expect(core::apply_follow_up_edit(state, state.Edit->Id + 1U, finding_edit_scope::finding_and_comment, read_facts()).Refusal == finding_edit_refusal::stale && state.Edit, "another proposal's Apply is stale");

		const auto id      = state.Edit->Id;
		const auto applied = core::apply_follow_up_edit(state, id, finding_edit_scope::finding_and_comment, read_facts());
		const auto target  = finding_place{ .Path = "src/engine/renderer.h", .First = 7U, .Last = 7U };
		expect(applied.Refusal == finding_edit_refusal::none && applied.Result.Place == target && applied.Result.CommentPlace == target && applied.FindingChanged && applied.CommentMoved, "Apply moves the finding and its comment");
		expect(!state.Edit && state.Applied == 1U && state.Subject.Finding == std::optional{ applied.Result } && state.Subject.First == 7U && state.Subject.Last == 7U && state.EditRefused == finding_edit_refusal::none,
			   "the item is the finding as it now stands, and the proposal is gone");
		expect(core::apply_follow_up_edit(state, id, finding_edit_scope::finding_and_comment, read_facts()).Refusal == finding_edit_refusal::no_proposal, "a second Apply finds no proposal");
		expect(core::project_follow_up(state, { }).Turns.size() == 1U, "and the chat shows the round alone");

		// A second proposal, discarded; then one a refresh makes stale.
		const auto again = core::ask_follow_up(state, "make it a nitpick");
		expect(core::settle_follow_up(state, again.Request->Id, "```bpr-finding-edit\n{\"schema\":\"bpr.finding-edit.v1\",\"label\":\"nitpick\"}\n```") == core::follow_up_refusal::none && state.Edit
				   && state.Rounds.back().Answer == "I propose the change below." && state.Edit->Target == core::finding_target_verdict{ },
			   "a block alone is still an answer, and a change of words judges no place");
		expect(!core::discard_follow_up_edit(state, state.Edit->Id + 1U) && core::discard_follow_up_edit(state, state.Edit->Id) && !state.Edit, "Discard drops the proposal shown, and nothing changes");
		const auto third = core::ask_follow_up(state, "make it a nitpick");
		expect(core::settle_follow_up(state, third.Request->Id, "```bpr-finding-edit\n{\"schema\":\"bpr.finding-edit.v1\",\"label\":\"nitpick\"}\n```") == core::follow_up_refusal::none && state.Edit, "proposed again");
		auto refreshed           = state.Subject;
		refreshed.Finding->Title = "Changed in the report meanwhile";
		expect(core::refresh_follow_up(state, refreshed) && !state.Edit, "a finding that changed under the proposal drops it");

		// Blocks that make no proposal say why; the round is kept.
		for (const auto& [answer, refusal] : { std::pair{ std::string{ "Trying.\n\n```bpr-finding-edit\nnot json\n```" }, finding_edit_refusal::unreadable },
											   std::pair{ std::string{ "Same.\n\n```bpr-finding-edit\n{\"schema\":\"bpr.finding-edit.v1\",\"first_line\":7}\n```" }, finding_edit_refusal::nothing_changes } }) {
			const auto step = core::ask_follow_up(state, "move it");
			expect(core::settle_follow_up(state, step.Request->Id, answer) == core::follow_up_refusal::none && !state.Edit && state.EditRefused == refusal, "a block that makes no proposal says why");
		}
		const auto plain = core::ask_follow_up(state, "why?");
		expect(core::settle_follow_up(state, plain.Request->Id, "Because.") == core::follow_up_refusal::none && state.EditRefused == finding_edit_refusal::none, "and an ordinary answer clears it");
		const auto before = core::ask_follow_up(state, "move it to line 9");
		expect(core::settle_follow_up(state, before.Request->Id, "```bpr-finding-edit\n{\"schema\":\"bpr.finding-edit.v1\",\"first_line\":9}\n```") == core::follow_up_refusal::none && state.Edit, "a proposal waits");
		expect(core::restore_follow_up(state, { }) == core::follow_up_refusal::none && !state.Edit && state.EditRefused == finding_edit_refusal::none, "another session opens with no proposal");

		// An item that is not a report's finding keeps its answer whole.
		auto bare        = subject();
		bare.Finding     = std::nullopt;
		auto       other = core::open_follow_up(bare);
		const auto q     = core::ask_follow_up(other, "move it to line 7");
		expect(q.Request && !contains(q.Request->Message, "bpr-finding-edit"), "a finding card with no report is told of no block");
		expect(core::settle_follow_up(other, q.Request->Id, "No.\n\n" + std::string{ move_block }) == core::follow_up_refusal::none && !other.Edit && contains(other.Rounds[0].Answer, "bpr-finding-edit"), "and its answer is shown as written");
	}
} // namespace

auto main() -> int
{
	test_an_answer_is_read();
	test_a_place_is_judged();
	test_a_proposal_is_planned();
	test_an_apply_is_decided();
	test_edits_are_kept_apart_from_the_agents_text();
	test_the_report_shows_the_edit();
	test_the_chat_proposes_and_the_person_applies();
	std::cout << "finding-edit-core-tests:pass\n";
	return EXIT_SUCCESS;
}
