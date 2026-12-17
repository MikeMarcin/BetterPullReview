/// \file
/// \brief RFC-BPR-0122 ([[BPR-2106]]). Feedback items without Qt, Git or a
/// provider: which conversations, reviews and failed checks are items, which
/// wait on the reviewer and which are only counted; identity across
/// refreshes that add a comment, resolve a conversation and submit a review;
/// placement on the candidate only where the lines are unchanged; and the
/// private disposition, kept in the draft's stored form.

#include "bpr/core/feedback_items.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr;
	using core::feedback_disposition;
	using core::feedback_item_kind;
	using core::feedback_place_state;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	// A forty-character head commit.
	constexpr const char* head = "hhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhh";

	auto post(std::string aId, std::string aAuthor, std::string aBody = "text") -> core::feedback_post_input
	{
		return { .Id = std::move(aId), .Author = std::move(aAuthor), .Body = std::move(aBody) };
	}

	auto thread(std::string aId, std::vector<core::feedback_post_input> aPosts, const bool aResolved = false) -> core::feedback_thread_input
	{
		return { .Id = std::move(aId), .Path = "src/a.cpp", .Line = 3U, .OriginalLine = 3U, .Resolved = aResolved, .Posts = std::move(aPosts) };
	}

	/// My pull request: two conversations waiting on me (one I replied in
	/// already), one waiting on the reviewer, one resolved, and reviews and
	/// checks of each kind.
	auto source() -> core::feedback_source
	{
		auto read    = core::feedback_source{ .Host = "github.com", .Repository = "octo/app", .Number = 7U, .Viewer = "Me", .Head = head, .ThreadsRead = true };
		read.Threads = { thread("T1", { post("c1", "rev") }), thread("T2", { post("c2", "rev"), post("c3", "me"), post("c4", "rev") }),
						 thread("T3", { post("c5", "rev"), post("c6", "me") }), thread("T4", { post("c7", "rev") }, true) };
		read.Reviews = { { .Id = "R1", .Author = "rev", .Body = "Please split this.", .Kind = core::feedback_review_kind::changes_requested },
						 { .Id = "R2", .Author = "rev", .Body = "  \n", .Kind = core::feedback_review_kind::commented },
						 { .Id = "R3", .Author = "rev", .Body = "Looks good", .Kind = core::feedback_review_kind::other },
						 { .Id = "R4", .Author = "other", .Body = "A thought", .Kind = core::feedback_review_kind::commented },
						 { .Id = "R5", .Author = "me", .Body = "My own note", .Kind = core::feedback_review_kind::commented } };
		read.Checks  = { { .Name = "build", .Run = "run-1", .Commit = head, .Required = true, .Failed = true },
						 { .Name = "lint", .Run = "run-2", .Commit = head, .Required = false, .Failed = true },
						 { .Name = "test", .Run = "run-3", .Commit = head, .Required = true, .Failed = false },
						 { .Name = "docs", .Run = "run-4", .Commit = std::string(40U, 'o'), .Required = true, .Failed = true } };
		return read;
	}

	auto ids(const std::vector<core::feedback_item>& aItems) -> std::vector<std::string>
	{
		auto out = std::vector<std::string>{ };
		for (const auto& item : aItems) {
			out.push_back(item.Id);
		}
		return out;
	}

	auto find(const core::feedback_list& aList, const std::string_view aId) -> const core::feedback_item*
	{
		const auto found = std::ranges::find(aList.Items, aId, &core::feedback_item::Id);
		return found == aList.Items.end() ? nullptr : &*found;
	}

	void test_association()
	{
		const auto read = source();
		auto       pull = core::local_draft_association{ .Host = "GitHub.com", .Owner = "Octo", .Name = "App", .Number = 7U };
		expect(core::feedback_belongs_to(read, pull), "the association accepts the same server and repository regardless of case");
		pull.Host = "other.example";
		expect(!core::feedback_belongs_to(read, pull), "a duplicate owner, repository and number on another host are unrelated");
		pull.Host = read.Host;
		++pull.Number;
		expect(!core::feedback_belongs_to(read, pull), "the press cannot follow another pull request");
		pull.Number = read.Number;
		pull.Name   = "elsewhere";
		expect(!core::feedback_belongs_to(read, pull), "the press cannot follow another repository");
	}

	void test_selection()
	{
		const auto list = core::select_feedback_items(source(), { });
		expect(ids(list.Items) == std::vector<std::string>{ "thread:T1", "thread:T2", "review:R1", "review:R4", "check:build" },
			   "items: unresolved conversations ending with someone else's comment, reviews asking with text, the required check failed on the head");
		expect(ids(list.Awaiting) == std::vector<std::string>{ "thread:T3" }, "a conversation ending with my comment waits on the reviewer, listed apart");
		expect(list.Resolved == 1U && list.ThreadsRead, "a resolved conversation is only counted");
		const auto* t1 = find(list, "thread:T1");
		expect(t1->RaisedBy == "rev" && t1->Latest == "c1" && t1->Path == "src/a.cpp" && t1->Line == std::optional<std::uint32_t>{ 3U } && !t1->NewReply, "who raised it and where");
		expect(find(list, "thread:T2")->NewReply, "someone answered after my reply: a new reply");
		const auto* check = find(list, "check:build");
		expect(check->Kind == feedback_item_kind::failed_check && check->RaisedBy.empty() && check->Latest == "run-1", "a failed check is an item with its run");
		expect(core::dispositions_for(feedback_item_kind::failed_check).size() == 2U && core::dispositions_for(feedback_item_kind::failed_check)[1] == feedback_disposition::not_from_this_change,
			   "a failed check offers Fix and Not from this change");
		expect(core::dispositions_for(feedback_item_kind::conversation).size() == 4U && core::dispositions_for(feedback_item_kind::review).size() == 4U,
			   "a conversation and a review offer Fix, Reply only, Won't change, Already addressed");

		auto unread        = source();
		unread.ThreadsRead = false;
		const auto partial = core::select_feedback_items(unread, { });
		expect(partial.Items.size() == 3U && partial.Awaiting.empty() && partial.Resolved == 0U && !partial.ThreadsRead, "unread conversations are not claimed");

		auto deleted                        = source();
		deleted.Threads[2].Posts[1].Deleted = true;
		expect(find(core::select_feedback_items(deleted, { }), "thread:T3") != nullptr, "a deleted latest comment does not count: the last one standing decides");
	}

	void test_refreshes()
	{
		auto       read   = source();
		const auto before = core::select_feedback_items(read, { });
		// A refresh adds a comment to the conversation waiting on the reviewer.
		read.Threads[2].Posts.push_back(post("c8", "rev"));
		// One resolved on GitHub, and a new review submitted.
		read.Threads[0].Resolved = true;
		read.Reviews.push_back({ .Id = "R6", .Author = "rev", .Body = "One more thing", .Kind = core::feedback_review_kind::changes_requested });
		const auto after = core::select_feedback_items(read, { });
		expect(find(after, "thread:T1") == nullptr && after.Resolved == 2U, "a conversation resolved on GitHub leaves the list and is counted");
		const auto* returned = find(after, "thread:T3");
		expect(returned != nullptr && returned->NewReply && after.Awaiting.empty(), "the conversation I had answered returns, marked as having a new reply");
		expect(find(after, "review:R6") != nullptr, "the new review is an item");
		expect(find(after, "thread:T2")->Source == find(before, "thread:T2")->Source && find(after, "thread:T2")->Id == "thread:T2", "an item keeps its identity");

		// Reordered by the provider: identity, not position.
		auto reordered = source();
		std::ranges::reverse(reordered.Threads);
		const auto shuffled = core::select_feedback_items(reordered, { });
		expect(std::ranges::is_permutation(ids(shuffled.Items), ids(before.Items)), "the same items whatever the read's order");
	}

	/// [[BPR-NNNN]] The owner, 2026-12-17: "I'm getting reviews in address
	/// feedback even though everything underneath the review has been
	/// resolved. There's no to mark the review itself resolved so that comment
	/// should be treated as resolved if all it's children are resolved."
	void test_settled_reviews()
	{
		const auto from = [](std::string aId, std::string aAuthor, std::string aReview) {
			auto made   = post(std::move(aId), std::move(aAuthor));
			made.Review = std::move(aReview);
			return made;
		};
		auto read    = core::feedback_source{ .Host = "github.com", .Repository = "octo/app", .Number = 7U, .Viewer = "me", .Head = head, .ThreadsRead = true };
		read.Threads = {
			// R1 opened two conversations; the second holds my answer and a
			// reply the reviewer submitted with R2.
			thread("T1", { from("c1", "rev", "R1") }, true),
			thread("T2", { from("c2", "rev", "R1"), from("c3", "me", "RM"), from("c4", "rev", "R2") }, true),
			// R3's one conversation is open.
			thread("T3", { from("c5", "rev", "R3") }),
			// R4 replied in a conversation someone else opened, still open.
			thread("T4", { from("c6", "other", "RO"), from("c7", "rev", "R4") }),
			// R5's one conversation is outdated and open.
			thread("T5", { from("c8", "rev", "R5") }),
		};
		read.Threads[4].Outdated = true;
		read.Threads[4].Line     = std::nullopt;
		const auto review        = [](std::string aId, const core::feedback_review_kind aKind) {
			return core::feedback_review_input{ .Id = std::move(aId), .Author = "rev", .Body = "Summary.", .Kind = aKind };
		};
		read.Reviews = { review("R1", core::feedback_review_kind::changes_requested), review("R2", core::feedback_review_kind::commented),
						 review("R3", core::feedback_review_kind::commented), review("R4", core::feedback_review_kind::commented),
						 review("R5", core::feedback_review_kind::changes_requested), review("R6", core::feedback_review_kind::commented) };

		const auto list = core::select_feedback_items(read, { });
		expect(find(list, "review:R1") == nullptr, "a review whose conversations are all resolved is settled: GitHub cannot resolve the review itself");
		expect(find(list, "review:R2") == nullptr, "a review whose only comment was a reply in a resolved conversation is settled");
		expect(find(list, "review:R3") != nullptr, "a review with an open conversation stays");
		expect(find(list, "review:R4") != nullptr, "a reply in an open conversation keeps its review");
		expect(find(list, "review:R5") != nullptr, "an outdated conversation still open keeps its review: outdated is not resolved");
		expect(find(list, "review:R6") != nullptr, "a review with a summary and no conversation of its own stays an item, as before");
		expect(list.Resolved == 2U, "the resolved conversations are counted; a settled review adds nothing to the count");

		// One of R1's conversations reopened: R1 is an item again, by the same identity.
		auto reopened                = read;
		reopened.Threads[1].Resolved = false;
		const auto again             = core::select_feedback_items(reopened, { });
		expect(find(again, "review:R1") != nullptr && find(again, "review:R2") != nullptr, "a reopened conversation brings its reviews back");

		// With the conversations not read, nothing settles a review.
		auto unread        = read;
		unread.ThreadsRead = false;
		unread.Threads.clear();
		expect(core::select_feedback_items(unread, { }).Items.size() == 6U, "unread conversations settle no review");

		// A disposition chosen for a settled review is kept and not shown.
		const auto records = std::vector<core::feedback_disposition_record>{ { .Item = "review:R1", .Disposition = feedback_disposition::reply_only, .Seen = "R1" } };
		expect(find(core::select_feedback_items(read, records), "review:R1") == nullptr, "a settled review's disposition does not bring it back");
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

	void test_dispositions()
	{
		const auto start = draft();
		auto       fixed = core::set_feedback_disposition(start, start.Version, "thread:T1", feedback_disposition::fix, "c1", 200);
		expect(fixed && fixed->Feedback.size() == 1U && fixed->Version == start.Version + 1U, "a disposition is kept in the draft");
		expect(core::set_feedback_disposition(start, start.Version + 5U, "thread:T1", feedback_disposition::fix, "c1", 200).error() == core::draft_refusal::stale, "a stale write is refused");
		expect(core::set_feedback_disposition(start, start.Version, "check:build", feedback_disposition::reply_only, "run-1", 200).error() == core::draft_refusal::invalid,
			   "a failed check has no reply");
		expect(core::set_feedback_disposition(start, start.Version, "position:3", feedback_disposition::fix, "", 200).error() == core::draft_refusal::invalid, "an item is named by identity");
		auto two = core::set_feedback_disposition(*fixed, fixed->Version, "check:build", feedback_disposition::not_from_this_change, "run-1", 201);
		expect(two && two->Feedback.size() == 2U && two->Feedback.front().Item == "check:build", "kept in identity order");

		// Laid on the items: chosen, and a later comment is a new reply.
		const auto list = core::select_feedback_items(source(), two->Feedback);
		expect(find(list, "thread:T1")->Disposition == std::optional{ feedback_disposition::fix } && !find(list, "thread:T1")->NewReply, "the disposition shows on its item");
		expect(find(list, "check:build")->Disposition == std::optional{ feedback_disposition::not_from_this_change }, "and on the check");
		auto read = source();
		read.Threads[0].Posts.push_back(post("c9", "rev"));
		const auto later = core::select_feedback_items(read, two->Feedback);
		expect(find(later, "thread:T1")->NewReply && find(later, "thread:T1")->Disposition == std::optional{ feedback_disposition::fix },
			   "a comment after the disposition: the item is marked as having a new reply");

		// Cleared, and the stored form keeps exactly what was chosen.
		const auto cleared = core::set_feedback_disposition(*two, two->Version, "thread:T1", std::nullopt, "", 202);
		expect(cleared && cleared->Feedback.size() == 1U, "a disposition is cleared");
		const auto text    = core::encode_local_draft(*two);
		const auto decoded = core::decode_local_draft(text);
		expect(!text.empty() && decoded && decoded->Feedback == two->Feedback, "the stored form keeps the dispositions");
		expect(core::encode_local_draft(start).find("\"feedback\"") == std::string::npos, "a draft without one is stored as before");
		auto bad                    = *two;
		bad.Feedback[0].Disposition = feedback_disposition::reply_only;
		expect(!core::valid(bad), "a stored disposition not offered for its kind is not valid");
	}

	void test_placement()
	{
		const auto reviewer = std::string{ "one\ntwo\nthree\nfour\nfive\n" };
		auto       anchored = core::feedback_thread_input{ .Id = "T1", .Path = "src/a.cpp", .Line = 3U, .OriginalLine = 3U, .OriginalStartLine = 2U, .OriginalCommit = std::string(40U, 'r') };
		const auto anchor   = core::feedback_item_anchor_of(anchored, head);
		expect(anchor && anchor->Commit == std::string(40U, 'r') && anchor->First == 2U && anchor->Last == 3U && anchor->Item == "thread:T1", "the reviewer's commit and lines");

		const auto file = [](std::string aText) { return core::local_file_reading{ .Path = "src/a.cpp", .Text = std::move(aText) }; };
		const auto same = core::place_feedback(*anchor, reviewer, 4U, file(reviewer));
		expect(same.State == feedback_place_state::placed && same.First == 2U && same.Last == 3U && same.Candidate == 4U && same.ReviewerLines == "two\nthree\n", "unchanged: placed where it was");
		const auto moved = core::place_feedback(*anchor, reviewer, 4U, file("zero\none\ntwo\nthree\nfour\n"));
		expect(moved.State == feedback_place_state::placed && moved.First == 3U && moved.Last == 4U, "the same lines at exactly one other place");
		const auto changed = core::place_feedback(*anchor, reviewer, 4U, file("one\ntwo\nTHREE\nfour\n"));
		expect(changed.State == feedback_place_state::lines_changed && changed.First == 0U && changed.ReviewerLines == "two\nthree\n",
			   "lines changed since the comment: no place, the reviewer's lines shown");
		const auto removed = core::place_feedback(*anchor, reviewer, 4U, file("one\nfour\nfive\n"));
		expect(removed.State == feedback_place_state::lines_changed && removed.First == 0U, "lines removed since the comment: no place");
		const auto twice = core::place_feedback(*anchor, reviewer, 4U, file("two\nthree\nx\ntwo\nthree\n"));
		expect(twice.State == feedback_place_state::ambiguous && twice.First == 0U, "at two places: none is chosen");
		const auto gone = core::place_feedback(*anchor, reviewer, 4U, core::local_file_reading{ .Path = "src/a.cpp", .Deleted = true });
		expect(gone.State == feedback_place_state::file_removed, "the candidate deletes the file");
		const auto unread = core::place_feedback(*anchor, std::nullopt, 4U, file(reviewer));
		expect(unread.State == feedback_place_state::unread && unread.ReviewerLines.empty(), "the reviewer's file unread: no place");
		const auto past = core::place_feedback(core::feedback_item_anchor{ .Item = "thread:T1", .Commit = head, .Path = "src/a.cpp", .First = 40U, .Last = 40U }, reviewer, 4U, file(reviewer));
		expect(past.State == feedback_place_state::unread, "lines past the reviewer's file: no place");

		// Without the original commit: GitHub's line on the head, unless outdated.
		auto onHead = core::feedback_thread_input{ .Id = "T2", .Path = "src/a.cpp", .Line = 5U, .OriginalLine = 4U };
		expect(core::feedback_item_anchor_of(onHead, head) == std::optional{ core::feedback_item_anchor{ .Item = "thread:T2", .Commit = head, .Path = "src/a.cpp", .First = 5U, .Last = 5U } },
			   "the head's line when no commit is named");
		onHead.Outdated = true;
		onHead.Line.reset();
		expect(!core::feedback_item_anchor_of(onHead, head), "outdated with no commit named: no anchor is guessed");
		auto onFile      = anchored;
		onFile.FileLevel = true;
		auto onLeft      = anchored;
		onLeft.LeftSide  = true;
		expect(!core::feedback_item_anchor_of(onFile, head) && !core::feedback_item_anchor_of(onLeft, head), "a file's or a removed line's conversation has no candidate lines");
	}
} // namespace

int main()
{
	test_association();
	test_selection();
	test_refreshes();
	test_settled_reviews();
	test_dispositions();
	test_placement();
	std::cout << "feedback-items-tests:pass\n";
	return EXIT_SUCCESS;
}
