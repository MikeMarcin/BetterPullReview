// RFC-BPR-0145 AC07 ([[BPR-2573]]). The replies view: what it lists from a
// roster with replies of every disposition, its order, what it says of each
// conversation, the code from the patch, holding back kept with the draft,
// and the one command each gesture makes.

#include "bpr/core/replies_view.hpp"

#include <array>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
	using namespace bpr::core;

	void expect(const bool aValue, const std::string_view aWhy)
	{
		if (!aValue) {
			std::cerr << "replies view failure: " << aWhy << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	[[nodiscard]] auto digest(const std::uint8_t aSeed) -> file_comparison_digest
	{
		std::array<std::uint8_t, 32> bytes{ };
		bytes[0]  = aSeed;
		bytes[31] = 0x29U;
		return file_comparison_digest{ bytes };
	}

	// NOLINTBEGIN(bugprone-throwing-static-initialization): fixture values; a failure to build them ends the test.
	const auto head = *parse_git_commit_oid("3333333333333333333333333333333333333333");
	// NOLINTEND(bugprone-throwing-static-initialization)

	[[nodiscard]] auto reply(const std::uint64_t aId, std::string aThread, std::string aBody, const bool aHeldBack = false) -> revisioned_review_draft
	{
		auto draft = revisioned_review_draft{
			.Draft    = { .Id = review_draft_id{ aId }, .Anchor = thread_reply_anchor(digest(1)), .Body = std::move(aBody), .ReplyToThread = std::move(aThread) },
			.Revision = 7U,
			.Scope    = review_draft_scope_id{ 2 },
		};
		draft.Draft.HeldBack = aHeldBack;
		return draft;
	}

	[[nodiscard]] auto thread(std::string aId, std::string aPath, const std::optional<std::uint32_t> aLine, std::vector<feedback_post_input> aPosts) -> feedback_thread_input
	{
		return feedback_thread_input{ .Id = std::move(aId), .Path = std::move(aPath), .Line = aLine, .Outdated = !aLine.has_value(), .Posts = std::move(aPosts) };
	}

	// A patch of src/cache.cpp: lines 40 to 44 on the head, one added.
	constexpr std::string_view cache_patch = "@@ -40,4 +40,5 @@ auto cache::find()\n"
											 " \tauto it = cache_.find(key);\n"
											 "-\tconst auto& cfg = it->second;\n"
											 "+\tconst auto& parsed_config = it->second;\n"
											 "+\tif (!parsed_config.valid()) {\n"
											 " \t\treturn { };\n"
											 " \t}\n";

	void test_lists_every_reply_with_its_conversation_in_order()
	{
		// Replies of every disposition, one by hand, one held back, one to a
		// conversation the read does not hold, beside drafts that are not replies.
		auto newComment        = revisioned_review_draft{ .Draft = { .Id = review_draft_id{ 20 }, .Anchor = { .Comparison = digest(2), .Side = diff_side::right, .Line = 4U }, .Body = "a new comment" }, .Revision = 1U, .Scope = review_draft_scope_id{ 2 } };
		newComment.Draft.Place = review_draft_place{ .Path = "src/cache.cpp", .ReviewHead = head };
		auto published         = reply(21, "T1", "sent already");
		published.Draft.State  = review_draft_state::published;
		const auto drafts      = std::vector{
			reply(6, "T6", "Kept for consistency with diff_cache::fetch."),
			reply(1, "T1", "Renamed to parsed_config."),
			reply(4, "T4", "The arena is not merged yet."),
			reply(3, "T3", "Fixed in this push."),
			reply(5, "T5", "Reordered.", true),
			reply(2, "T2", "The lane is serial; the lock stays."),
			reply(9, "T-gone", "Answered a conversation the read lost."),
			reply(8, "T8", "   "),
			newComment,
			published,
		};
		const auto threads = std::vector{
			thread("T2", "src/cache.cpp", 22U, { { .Id = "c2", .Author = "priya", .Body = "Why a mutex here?" } }),
			thread("T1", "src/cache.cpp", 41U,
				   { { .Id = "c1", .Author = "dana", .Body = "cfg is a vague name." }, { .Id = "c1b", .Author = "Me", .Body = "Which name?" }, { .Id = "c1c", .Author = "dana", .Body = "parsed_config." } }),
			thread("T3", "docs/config.md", 14U, { { .Id = "c3", .Author = "dana", .Body = "typo" } }),
			thread("T4", "src/cache.cpp", std::nullopt, { { .Id = "c4", .Author = "dana", .Body = "Use the arena?" } }),
			thread("T5", "src/cache.cpp", 12U, { { .Id = "c5", .Author = "lint-bot", .Body = "include order" } }),
			thread("T6", "src/cache.cpp", 41U, { { .Id = "c6", .Author = "priya", .Body = "fetch reads oddly", .Deleted = false }, { .Id = "c6b", .Author = "me", .Body = "I'll look." } }),
		};
		const auto roster  = project_draft_roster(drafts, { .Head = head, .Shown = { }, .Threads = { } });
		const auto patches = std::vector<std::pair<std::string, std::string>>{ { "src/cache.cpp", std::string{ cache_patch } } };
		const auto chosen  = std::vector<feedback_disposition_record>{
			{ .Item = "thread:T1", .Disposition = feedback_disposition::fix, .Seen = "c1c" },
			{ .Item = "thread:T2", .Disposition = feedback_disposition::reply_only, .Seen = "c2" },
			{ .Item = "thread:T3", .Disposition = feedback_disposition::already_addressed, .Seen = "c3" },
			{ .Item = "thread:T4", .Disposition = feedback_disposition::wont_change, .Seen = "c4" },
			{ .Item = "thread:T5", .Disposition = feedback_disposition::fix, .Seen = "c5" },
		};
		const auto view = project_replies_view(roster, { .Viewer = "me", .Threads = threads, .Patches = patches, .Dispositions = chosen });

		auto ids = std::vector<std::uint64_t>{ };
		for (const auto& entry : view.Entries) {
			ids.push_back(entry.Id.value());
		}
		// docs/ before src/; in src/cache.cpp by line, T1 before T6 on the same
		// line by the read's order, the outdated T4 after the lines; the lost
		// conversation last. No blank, published or non-reply draft.
		expect(ids == std::vector<std::uint64_t>{ 3, 5, 2, 1, 6, 4, 9 }, "every unsent reply, in file and line order, the lost conversation last");
		expect(view.ToSend == 6U && view.HeldBack == 1U, "the counts of what is sent and what is held back");

		const auto& renamed = view.Entries[3];
		expect(renamed.ThreadRead && renamed.RaisedBy == "dana" && renamed.Path == "src/cache.cpp" && renamed.Line == std::optional{ 41U }, "who raised it and where");
		expect(renamed.AnsweredAuthor == "dana" && renamed.AnsweredBody == "parsed_config.", "the comment answered is the latest that is not mine");
		expect(renamed.Disposition == std::optional{ feedback_disposition::fix }, "the item's disposition");
		expect(renamed.Code.size() == 2U && renamed.Code[0].Number == 40U && renamed.Code[1].Number == 41U && renamed.Code[1].Commented
				   && renamed.Code[1].Text == "\tconst auto& parsed_config = it->second;" && !renamed.Code[0].Commented,
			   "the code on the head side ending at the commented line, within its hunk");
		const auto& mine = view.Entries[4];
		expect(mine.AnsweredAuthor == "priya" && mine.AnsweredBody == "fetch reads oddly", "a reply after mine still answers the reviewer");
		expect(!mine.Disposition, "no disposition when none was chosen");
		const auto& held = view.Entries[1];
		expect(held.HeldBack && held.Disposition == std::optional{ feedback_disposition::fix } && held.Code.empty(), "held back is kept; a line outside the patch has no code");
		const auto& outdated = view.Entries[5];
		expect(outdated.Outdated && !outdated.Line && outdated.Code.empty() && outdated.Disposition == std::optional{ feedback_disposition::wont_change }, "an outdated conversation, no code");
		const auto& lost = view.Entries[6];
		expect(!lost.ThreadRead && lost.RaisedBy.empty() && lost.AnsweredBody.empty() && lost.Body == "Answered a conversation the read lost.", "a conversation the read lost still lists its reply");

		// A pull request I review: no dispositions, the same replies.
		const auto reviewing = project_replies_view(roster, { .Viewer = "me", .Threads = threads, .Patches = patches, .Dispositions = { } });
		expect(reviewing.Entries.size() == view.Entries.size(), "on a pull request I review every reply is listed");
		for (const auto& entry : reviewing.Entries) {
			expect(!entry.Disposition, "a reviewer's replies carry no disposition");
		}
		// Equal inputs, equal view.
		expect(project_replies_view(roster, { .Viewer = "me", .Threads = threads, .Patches = patches, .Dispositions = chosen }) == view, "deterministic");
		// A login is compared without case: "Me" is the viewer.
		const auto upper = project_replies_view(roster, { .Viewer = "ME", .Threads = threads, .Patches = patches, .Dispositions = chosen });
		expect(upper.Entries[3].AnsweredBody == "parsed_config.", "the viewer's comments are found without case");
	}

	void test_patch_lines()
	{
		const auto left = patch_lines_at(cache_patch, true, 41U, 3U);
		expect(left.size() == 2U && left[1].Number == 41U && left[1].Text == "\tconst auto& cfg = it->second;" && left[1].Commented, "the base side reads removed lines");
		const auto right = patch_lines_at(cache_patch, false, 44U, 3U);
		expect(right.size() == 3U && right.front().Number == 42U && right.back().Number == 44U && right.back().Text == "\t}", "at most the count, ending at the line");
		expect(patch_lines_at(cache_patch, false, 45U, 3U).empty(), "a line past the hunk has no code");
		expect(patch_lines_at("not a patch", false, 1U, 3U).empty(), "an unreadable patch has no code");
		expect(patch_lines_at("@@ -x +1 @@\n+a\n", false, 1U, 3U).empty(), "a malformed hunk has no code");
		const auto crlf = patch_lines_at("@@ -1 +1,2 @@\r\n a\r\n+b\r\n\\ No newline at end of file\r\n", false, 2U, 3U);
		expect(crlf.size() == 2U && crlf[0].Text == "a" && crlf[1].Text == "b", "carriage returns and markers are not code");
	}

	void test_gestures_and_held_back()
	{
		const auto drafts = std::vector{ reply(1, "T1", "Renamed.") };
		const auto view   = project_replies_view(project_draft_roster(drafts, { .Head = head, .Shown = { }, .Threads = { } }), { .Viewer = "me" });
		expect(view.Entries.size() == 1U, "one reply");
		const auto& entry = view.Entries.front();

		expect(!plan_reply_edit(entry, "Renamed."), "unchanged words make no edit");
		expect(!plan_reply_edit(entry, std::string(maximum_shared_draft_body_bytes + 1U, 'a')), "words past the bound make no edit");
		expect(!plan_reply_edit(entry, " \n\t"), "blank words make no edit; Discard removes a reply");
		const auto edit = plan_reply_edit(entry, "Renamed to parsed_config.");
		expect(edit && edit->ExpectedRevision == 7U && edit->Scope == review_draft_scope_id{ 2 }, "an edit at the revision listed");
		const auto edited = apply(drafts.front(), *edit);
		expect(edited.Refusal == revisioned_draft_refusal::none && edited.Accepted.Draft.Body == "Renamed to parsed_config." && edited.Accepted.Draft.ReplyToThread == std::optional<std::string>{ "T1" },
			   "the reply's words change and it stays a reply");
		auto stale             = *edit;
		stale.ExpectedRevision = 6U;
		expect(apply(drafts.front(), stale).Refusal == revisioned_draft_refusal::conflict, "an edit at an older revision is refused");

		expect(!plan_reply_held_back(entry, false), "already sent with the rest");
		const auto hold = plan_reply_held_back(entry, true);
		expect(hold.has_value(), "hold back");
		const auto held = apply(drafts.front(), *hold);
		expect(held.Refusal == revisioned_draft_refusal::none && held.Accepted.Draft.HeldBack && held.Accepted.Draft.Body == "Renamed." && held.Accepted.Revision == 8U, "held back in a new revision, words kept");
		// Kept with the draft: an edit keeps it held back, and the roster and view say so.
		auto later             = *edit;
		later.ExpectedRevision = 8U;
		const auto kept        = apply(held.Accepted, later);
		expect(kept.Accepted.Draft.HeldBack, "an edit keeps it held back");
		const auto again = project_replies_view(project_draft_roster(std::vector{ kept.Accepted }, { .Head = head, .Shown = { }, .Threads = { } }), { .Viewer = "me" });
		expect(again.Entries.front().HeldBack && again.HeldBack == 1U && again.ToSend == 0U, "the view lists it held back");
		const auto release = plan_reply_held_back(again.Entries.front(), false);
		expect(release && !apply(kept.Accepted, *release).Accepted.Draft.HeldBack, "Send with the rest lets it go");

		// Only a reply is held back, only by an edit.
		auto comment = drafts.front();
		comment.Draft.ReplyToThread.reset();
		comment.Draft.Anchor = { .Comparison = digest(1), .Side = diff_side::right, .Line = 3U };
		expect(apply(comment, *hold).Refusal == revisioned_draft_refusal::invalid_command, "a new comment is not held back");
		auto discardHold         = *hold;
		discardHold.Command.Kind = review_draft_command_kind::discard;
		expect(apply(drafts.front(), discardHold).Refusal == revisioned_draft_refusal::invalid_command, "only an edit holds back");
		auto stray           = *hold;
		stray.ChangeHeldBack = false;
		expect(apply(drafts.front(), stray).Refusal == revisioned_draft_refusal::invalid_command, "HeldBack without ChangeHeldBack is refused");
		expect(!valid_held_back(comment.Draft) || !comment.Draft.HeldBack, "a draft that is not a reply is never held back");

		const auto discard = plan_reply_discard(entry);
		const auto gone    = apply(drafts.front(), discard);
		expect(gone.Refusal == revisioned_draft_refusal::none && gone.Accepted.Draft.State == review_draft_state::discarded, "Discard at the revision listed");
		expect(project_replies_view(project_draft_roster(std::vector{ gone.Accepted }, { .Head = head, .Shown = { }, .Threads = { } }), { .Viewer = "me" }).Entries.empty(), "a discarded reply leaves the view");
	}
} // namespace

int main()
{
	test_lists_every_reply_with_its_conversation_in_order();
	test_patch_lines();
	test_gestures_and_held_back();
	std::cout << "replies-view-tests:pass\n";
	return EXIT_SUCCESS;
}
