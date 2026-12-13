// RFC-BPR-0089 M4: where a comment on a commit-filtered diff goes (owner
// decision Q1, AC07) and which threads are marked on it, under core-only
// (AC08). The lines are BPR-Test #116's, where GitHub itself was measured: a
// 30-line file; C1 changes lines 5, 15 and 25; C2, the head, inserts two
// lines at the top and changes C1's line 5 again.
//
// [[BPR-1706]]. A line GitHub resolves nowhere as a line comment is placed as
// RFC-BPR-0022's file comment, its permalink naming the line at the diff's own
// commit on its side, as measured on BPR-Test #119.
#include "bpr/core/filtered_comment.hpp"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <vector>

namespace {
	using namespace bpr;
	using core::diff_side;
	using placement = core::filtered_comment_placement;
	using refusal   = core::filtered_comment_refusal;

	void expect(const bool aValue, const char* aMessage)
	{
		if (!aValue) {
			std::cerr << "FAIL: " << aMessage << '\n';
			std::exit(1);
		}
	}

	constexpr auto oid(const std::uint8_t aSeed) noexcept -> core::git_commit_oid
	{
		auto bytes = std::array<std::uint8_t, 32>{ };
		bytes[0]   = aSeed;
		bytes[19]  = 0x5AU;
		return core::git_commit_oid{ core::git_hash_algorithm::sha1, bytes };
	}

	constexpr auto base = oid(0x10);
	constexpr auto c1   = oid(0x01);
	constexpr auto c2   = oid(0x02);

	/// The merge base against C1: lines 5, 15 and 25 (zero-based 4, 14, 24) replaced.
	auto base_to_c1() -> core::line_correspondence
	{
		return { .LeftLines = 30U, .RightLines = 30U, .Unchanged = { { 0U, 0U, 4U }, { 5U, 5U, 9U }, { 15U, 15U, 9U }, { 25U, 25U, 5U } } };
	}

	/// C1 against the head: two lines inserted at the top, C1's line 5 replaced.
	auto c1_to_head() -> core::line_correspondence
	{
		return { .LeftLines = 30U, .RightLines = 32U, .Unchanged = { { 0U, 2U, 4U }, { 5U, 7U, 25U } } };
	}

	/// The merge base against the head: two lines inserted at the top, lines
	/// 5, 15 and 25 replaced. Its hunks are what GitHub resolves at the head.
	auto base_to_head() -> core::line_correspondence
	{
		return { .LeftLines = 30U, .RightLines = 32U, .Unchanged = { { 0U, 2U, 4U }, { 5U, 7U, 9U }, { 15U, 17U, 9U }, { 25U, 27U, 5U } } };
	}

	auto source(const core::filtered_diff_endpoints aDiff) -> core::filtered_comment_source
	{
		return { .Head = c2, .MergeBase = base, .Diff = aDiff, .Chain = { c1, c2 }, .Fork = base, .Lines = std::nullopt };
	}

	void test_later_file_placement()
	{
		auto       later = core::later_file_comment_source{ .Head = c2, .LineCount = 7U, .HeadHunks = std::vector<std::pair<std::uint32_t, std::uint32_t>>{ { 2U, 4U } } };
		const auto place = [&](const std::uint32_t aLine, const std::optional<std::uint32_t> aStart = std::nullopt) {
			return core::place_later_file_comment(later, diff_side::right, aLine, aStart);
		};
		const auto inlineTarget = place(3U, 1U);
		expect(inlineTarget.Placement == placement::head && inlineTarget.Commit == c2 && inlineTarget.Line == 3U, "a range inside the provider's head hunk uses the current head exactly");
		expect(place(3U, 0U).Refusal == refusal::range_outside_github_diff, "an outside range cannot become a file comment");
		const auto offHunk = place(5U);
		expect(offHunk.Placement == placement::file_comment && offHunk.Refusal == refusal::outside_github_diff && offHunk.Commit == c2 && offHunk.Line == 5U, "outside hunk links the same head line");
		expect(place(7U).Placement == placement::refused && core::place_later_file_comment(later, diff_side::left, 1U, std::nullopt).Placement == placement::refused,
			   "neither an out-of-bounds line nor a left line is admitted");
		later.RefusedLine = 3U;
		expect(place(3U).Refusal == refusal::server_refused_line && place(2U).Placement == placement::head, "a definite server refusal applies only at its line");
		later.HeadHunks.reset();
		expect(place(2U).Placement == placement::file_comment && place(2U).Refusal == refusal::patch_unavailable, "unread provider patch offers the explicit file-comment fallback");
	}

	void test_correspondence()
	{
		const auto lines = c1_to_head();
		expect(core::valid(lines), "the measured correspondence is valid");
		expect(core::corresponding_right_line(lines, 14U) == std::optional{ 16U }, "C1's line 15 is the head's line 17");
		expect(!core::corresponding_right_line(lines, 4U), "C1's line 5 is not at the head");
		expect(core::corresponding_left_line(lines, 0U) == std::nullopt, "an inserted head line has no C1 line");
		expect(core::corresponding_left_line(lines, 16U) == std::optional{ 14U }, "and back");
		expect(!core::corresponding_right_line(lines, 30U), "a line past the document has none");

		// GitHub took C1's line 8 (a context line of the line-5 hunk) and
		// refused line 10 with 422: context is three lines.
		const auto commit = base_to_c1();
		expect(core::line_in_change_context(commit, diff_side::right, 4U), "a changed line is in its hunk");
		expect(core::line_in_change_context(commit, diff_side::right, 7U), "line 8 is in the line-5 hunk's context");
		expect(core::line_in_change_context(commit, diff_side::right, 1U), "line 2 is too");
		expect(!core::line_in_change_context(commit, diff_side::right, 0U), "line 1 is not");
		expect(!core::line_in_change_context(commit, diff_side::right, 9U), "line 10 is outside every hunk");
		expect(core::line_in_change_context(commit, diff_side::right, 11U), "line 12 is in the line-15 hunk");
		expect(!core::line_in_change_context(commit, diff_side::right, 30U), "a line past the document is in none");

		// A pure deletion still has a place on the side that keeps no line.
		const auto deleted = core::line_correspondence{ .LeftLines = 10U, .RightLines = 9U, .Unchanged = { { 0U, 0U, 5U }, { 6U, 5U, 4U } } };
		expect(core::valid(deleted), "a deletion's correspondence is valid");
		expect(core::line_in_change_context(deleted, diff_side::right, 2U) && core::line_in_change_context(deleted, diff_side::right, 7U),
			   "the right lines three either side of a deletion are in its hunk");
		expect(!core::line_in_change_context(deleted, diff_side::right, 1U) && !core::line_in_change_context(deleted, diff_side::right, 8U),
			   "and the fourth are not");
		// A new file: every line is a change.
		const auto added = core::line_correspondence{ .LeftLines = 0U, .RightLines = 40U, .Unchanged = { } };
		expect(core::line_in_change_context(added, diff_side::right, 39U), "every line of an added file is in its hunk");

		expect(!core::valid(core::line_correspondence{ .LeftLines = 3U, .RightLines = 3U, .Unchanged = { { 0U, 0U, 4U } } }), "a run past the document is invalid");
		expect(!core::valid(core::line_correspondence{ .LeftLines = 9U, .RightLines = 9U, .Unchanged = { { 2U, 2U, 2U }, { 1U, 5U, 1U } } }), "runs out of order are invalid");
		expect(!core::valid(core::line_correspondence{ .LeftLines = 9U, .RightLines = 9U, .Unchanged = { { 0U, 0U, 2U }, { 2U, 2U, 1U } } }), "runs touching on both sides are invalid");
		expect(!core::valid(core::line_correspondence{ .LeftLines = 9U, .RightLines = 9U, .Unchanged = { { 0U, 0U, 0U } } }), "an empty run is invalid");
	}

	void test_alignment()
	{
		auto alignment           = core::file_alignment{ };
		alignment.LeftLineCount  = 6U;
		alignment.RightLineCount = 7U;
		alignment.Segments       = {
			{ .Kind = core::alignment_kind::equal, .Left = { 0U, 2U }, .Right = { 0U, 2U } },
			{ .Kind = core::alignment_kind::replacement, .Left = { 2U, 3U }, .Right = { 2U, 4U } },
			{ .Kind = core::alignment_kind::equal, .Left = { 3U, 6U }, .Right = { 4U, 7U } },
		};
		const auto lines = core::correspondence_of(alignment);
		expect(lines && lines->Unchanged == std::vector<core::unchanged_run>{ { 0U, 0U, 2U }, { 3U, 4U, 3U } }, "equal segments are the unchanged runs");
		alignment.Content = core::diff_content_state::binary;
		expect(!core::correspondence_of(alignment), "a binary alignment has no lines");
	}

	void test_right_side()
	{
		// Hide C2: the file's diff is the merge base to C1.
		auto hidden = source({ .Left = base, .Right = c1 });
		expect(core::filtered_comment_needs_lines(hidden), "a diff ending before the head needs its lines read");
		expect(core::place_filtered_comment(hidden, diff_side::right, 14U, std::nullopt).Refusal == refusal::lines_pending, "nothing is placed before the lines are read");
		hidden.Lines = core::filtered_comment_lines{ };
		expect(core::place_filtered_comment(hidden, diff_side::right, 14U, std::nullopt).Refusal == refusal::lines_unavailable, "lines that could not be read place nothing");
		hidden.Lines = core::filtered_comment_lines{ .RightToHead = c1_to_head(), .BaseToRight = base_to_c1(), .LeftToBase = std::nullopt, .BaseToHead = std::nullopt };
		expect(core::place_filtered_comment(hidden, diff_side::right, 14U, std::nullopt).Refusal == refusal::lines_unavailable, "without the head's hunks nothing moves there");
		hidden.Lines->BaseToHead = base_to_head();

		const auto unchanged = core::place_filtered_comment(hidden, diff_side::right, 14U, std::nullopt);
		expect(unchanged.Placement == placement::head && unchanged.Commit == c2 && unchanged.Side == diff_side::right && unchanged.Line == 16U,
			   "a line unchanged at the head goes to the head at the head's line");
		// GitHub refused head line 12 of this shape with 422 (BPR-Test #117):
		// unchanged, but outside every hunk of the merge base to the head.
		// [[BPR-1706]]. It goes as a file comment whose permalink names C1's line.
		const auto outside = core::place_filtered_comment(hidden, diff_side::right, 9U, std::nullopt);
		expect(outside.Placement == placement::file_comment && outside.Refusal == refusal::outside_github_diff && outside.Commit == c1
				   && outside.Side == diff_side::right && outside.Line == 9U,
			   "a line no change shows at the head goes as a file comment linking to C1's line, saying why");

		const auto changed = core::place_filtered_comment(hidden, diff_side::right, 4U, std::nullopt);
		expect(changed.Placement == placement::earlier_commit && changed.Commit == c1 && changed.Side == diff_side::right && changed.Line == 4U,
			   "a line the head changed goes to C1 at C1's line, outdated");

		// A line the head changed that no hunk of the merge base to C1 shows.
		hidden.Lines->RightToHead = core::line_correspondence{ .LeftLines = 30U, .RightLines = 30U, .Unchanged = { { 0U, 0U, 9U }, { 10U, 10U, 20U } } };
		const auto nowhere        = core::place_filtered_comment(hidden, diff_side::right, 9U, std::nullopt);
		expect(nowhere.Placement == placement::file_comment && nowhere.Refusal == refusal::not_on_commit && nowhere.Commit == c1
				   && nowhere.Side == diff_side::right && nowhere.Line == 9U,
			   "a changed line GitHub cannot resolve on C1 goes as a file comment linking to C1's line");
		expect(core::place_filtered_comment(hidden, diff_side::right, 8U, std::nullopt).Placement == placement::head, "its unchanged neighbour still goes to the head");
		hidden.Lines->BaseToRight.reset();
		const auto unread = core::place_filtered_comment(hidden, diff_side::right, 9U, std::nullopt);
		expect(unread.Placement == placement::refused && unread.Refusal == refusal::lines_unavailable, "without the commit's hunks nothing goes to C1, not even a file comment");

		expect(core::place_filtered_comment(hidden, diff_side::right, 14U, 12U).Refusal == refusal::range, "a range moves nowhere off the head");
		hidden.Lines->BaseToRight = base_to_c1();
		const auto range          = core::place_filtered_comment(hidden, diff_side::right, 9U, 8U);
		expect(range.Placement == placement::refused && range.Refusal == refusal::range, "nor does a range become a file comment");
		expect(core::place_filtered_comment(hidden, diff_side::right, 12U, 14U).Refusal == refusal::outside_pull_request, "a range ending before it starts is refused");

		// A diff whose right side is the head is the head's own document.
		const auto head   = source({ .Left = c1, .Right = c2 });
		const auto onHead = core::place_filtered_comment(head, diff_side::right, 20U, 18U);
		expect(onHead.Placement == placement::head && onHead.Commit == c2 && onHead.Line == 20U, "a right side that is the head keeps its lines, ranges too");
	}

	void test_left_side()
	{
		// The merge base on the left: GitHub's LEFT lines.
		const auto fromBase = core::place_filtered_comment(source({ .Left = base, .Right = c1 }), diff_side::left, 6U, 4U);
		expect(fromBase.Placement == placement::head && fromBase.Side == diff_side::left && fromBase.Line == 6U && fromBase.Commit == c2,
			   "a left side that is the merge base is LEFT at the head, ranges too");

		// Show only C2: the left side is C1.
		auto onlyHead = source({ .Left = c1, .Right = c2 });
		expect(core::filtered_comment_needs_lines(onlyHead), "a left side after the merge base needs its lines read");
		expect(core::place_filtered_comment(onlyHead, diff_side::left, 6U, std::nullopt).Refusal == refusal::lines_pending, "pending until read");
		onlyHead.Lines  = core::filtered_comment_lines{ .RightToHead = std::nullopt, .BaseToRight = std::nullopt, .LeftToBase = core::line_correspondence{ .LeftLines = 30U, .RightLines = 30U, .Unchanged = base_to_c1().Unchanged }, .BaseToHead = base_to_head() };
		const auto kept = core::place_filtered_comment(onlyHead, diff_side::left, 6U, std::nullopt);
		expect(kept.Placement == placement::head && kept.Side == diff_side::left && kept.Line == 6U, "a C1 line the merge base has unchanged is LEFT at its base line");
		// [[BPR-1706]]. AC1: a line C1 changed has no LEFT line, so it goes as a
		// file comment whose permalink names it at the diff's left commit.
		const auto changed = core::place_filtered_comment(onlyHead, diff_side::left, 4U, std::nullopt);
		expect(changed.Placement == placement::file_comment && changed.Refusal == refusal::base_line_changed && changed.Commit == c1
				   && changed.Side == diff_side::left && changed.Line == 4U,
			   "a line C1 changed has no LEFT line and goes as a file comment linking to C1's line");
		const auto far = core::place_filtered_comment(onlyHead, diff_side::left, 9U, std::nullopt);
		expect(far.Placement == placement::file_comment && far.Refusal == refusal::outside_github_diff && far.Commit == c1 && far.Side == diff_side::left
				   && far.Line == 9U,
			   "a base line no change shows at the head has no LEFT line GitHub resolves (BPR-Test #117): a file comment");
		onlyHead.Lines->LeftToBase.reset();
		expect(core::place_filtered_comment(onlyHead, diff_side::left, 4U, std::nullopt).Placement == placement::refused, "unread lines place no file comment");
		expect(core::place_filtered_comment(onlyHead, diff_side::left, 6U, 5U).Refusal == refusal::range, "nor does a range on it");
	}

	void test_outside_pull_request()
	{
		const auto stranger = oid(0x77);
		auto       outside  = source({ .Left = base, .Right = stranger });
		outside.Lines       = core::filtered_comment_lines{ .RightToHead = c1_to_head(), .BaseToRight = base_to_c1(), .LeftToBase = std::nullopt, .BaseToHead = base_to_head() };
		expect(core::place_filtered_comment(outside, diff_side::right, 4U, std::nullopt).Refusal == refusal::outside_pull_request,
			   "a right commit outside the pull request is refused before anything is written");
		expect(core::place_filtered_comment(source({ .Left = stranger, .Right = c1 }), diff_side::right, 4U, std::nullopt).Refusal == refusal::outside_pull_request,
			   "so is a left commit outside it");
		auto moved  = source({ .Left = base, .Right = c1 });
		moved.Chain = { c1 };
		expect(core::place_filtered_comment(moved, diff_side::right, 4U, std::nullopt).Refusal == refusal::outside_pull_request, "a chain that does not end at the head is refused");
		expect(core::place_filtered_comment(source({ .Left = c1, .Right = c1 }), diff_side::right, 4U, std::nullopt).Refusal == refusal::outside_pull_request,
			   "a diff of one commit with itself is refused");
	}

	/// [[BPR-1735]]. BPR-Test #124's shape: an 80-line file whose head changes
	/// line 10 (zero-based 9). GitHub refused line 60 there with 422, in a
	/// review and as a single comment.
	auto line_ten_changed() -> core::line_correspondence
	{
		return { .LeftLines = 80U, .RightLines = 80U, .Unchanged = { { 0U, 0U, 9U }, { 10U, 10U, 70U } } };
	}

	void test_github_diff_rule()
	{
		using diff       = core::github_diff_placement;
		const auto lines = std::optional{ line_ten_changed() };
		for (const auto side : { diff_side::right, diff_side::left }) {
			expect(core::place_on_github_diff(lines, side, 9U, std::nullopt) == diff::in_diff, "the changed line is in its hunk, on either side");
			expect(core::place_on_github_diff(lines, side, 6U, std::nullopt) == diff::in_diff, "exactly three lines before the change is in");
			expect(core::place_on_github_diff(lines, side, 12U, std::nullopt) == diff::in_diff, "exactly three lines after it is in");
			expect(core::place_on_github_diff(lines, side, 5U, std::nullopt) == diff::outside_diff, "four lines before it is outside");
			expect(core::place_on_github_diff(lines, side, 13U, std::nullopt) == diff::outside_diff, "four lines after it is outside");
			expect(core::place_on_github_diff(lines, side, 59U, std::nullopt) == diff::outside_diff, "#124's line 60 is outside every hunk");
			expect(core::place_on_github_diff(lines, side, 0U, std::nullopt) == diff::outside_diff, "so is the first line");
			expect(core::place_on_github_diff(lines, side, 80U, std::nullopt) == diff::unknown, "a line past the document is not placed");
			expect(core::place_on_github_diff(lines, side, 11U, 7U) == diff::in_diff, "a range inside the hunk is in");
			expect(core::place_on_github_diff(lines, side, 12U, 6U) == diff::in_diff, "a range of the whole hunk is in");
			expect(core::place_on_github_diff(lines, side, 12U, 5U) == diff::range_outside_diff, "a range starting outside it is not");
			expect(core::place_on_github_diff(lines, side, 13U, 10U) == diff::range_outside_diff, "nor one ending outside it");
			expect(core::place_on_github_diff(lines, side, 9U, 9U) == diff::unknown, "a range that does not end after it starts is not placed");
		}
		expect(core::place_on_github_diff(std::nullopt, diff_side::right, 59U, std::nullopt) == diff::unknown, "with no diff read nothing is inferred");
		expect(core::place_on_github_diff(core::line_correspondence{ .LeftLines = 3U, .RightLines = 3U, .Unchanged = { { 0U, 0U, 4U } } }, diff_side::right, 1U, std::nullopt) == diff::unknown,
			   "an invalid correspondence places nothing");

		// Two lines inserted after line 20: three right lines either side of
		// them, and on the left the place they go, are in.
		const auto inserted = std::optional{ core::line_correspondence{ .LeftLines = 80U, .RightLines = 82U, .Unchanged = { { 0U, 0U, 20U }, { 20U, 22U, 60U } } } };
		expect(core::place_on_github_diff(inserted, diff_side::right, 17U, std::nullopt) == diff::in_diff && core::place_on_github_diff(inserted, diff_side::right, 24U, std::nullopt) == diff::in_diff,
			   "the right lines three either side of an insertion are in");
		expect(core::place_on_github_diff(inserted, diff_side::right, 16U, std::nullopt) == diff::outside_diff && core::place_on_github_diff(inserted, diff_side::right, 25U, std::nullopt) == diff::outside_diff,
			   "and the fourth are not");
		expect(core::place_on_github_diff(inserted, diff_side::left, 17U, std::nullopt) == diff::in_diff && core::place_on_github_diff(inserted, diff_side::left, 22U, std::nullopt) == diff::in_diff,
			   "the left lines three either side of where it goes are in");
		expect(core::place_on_github_diff(inserted, diff_side::left, 16U, std::nullopt) == diff::outside_diff && core::place_on_github_diff(inserted, diff_side::left, 23U, std::nullopt) == diff::outside_diff,
			   "and the fourth are not");

		// Changes six lines apart share their context, as Git's hunks do;
		// seven apart leave the middle line outside both.
		const auto six = std::optional{ core::line_correspondence{ .LeftLines = 80U, .RightLines = 80U, .Unchanged = { { 0U, 0U, 9U }, { 10U, 10U, 6U }, { 17U, 17U, 63U } } } };
		expect(core::place_on_github_diff(six, diff_side::right, 19U, 6U) == diff::in_diff, "changes six lines apart are one hunk");
		const auto seven = std::optional{ core::line_correspondence{ .LeftLines = 80U, .RightLines = 80U, .Unchanged = { { 0U, 0U, 9U }, { 10U, 10U, 7U }, { 18U, 18U, 62U } } } };
		expect(core::place_on_github_diff(seven, diff_side::right, 13U, std::nullopt) == diff::outside_diff, "seven apart, the line four from both is outside");
		expect(core::place_on_github_diff(seven, diff_side::right, 12U, std::nullopt) == diff::in_diff && core::place_on_github_diff(seven, diff_side::right, 14U, std::nullopt) == diff::in_diff,
			   "while each change keeps its own three lines");
		expect(core::place_on_github_diff(seven, diff_side::right, 15U, 8U) == diff::range_outside_diff, "and a range across the gap is in no one hunk");

		expect(core::holds_review_comment(diff::outside_diff) && core::holds_review_comment(diff::range_outside_diff), "a comment GitHub cannot place is held from a review");
		expect(!core::holds_review_comment(diff::in_diff) && !core::holds_review_comment(diff::unknown), "a placeable or unknown one is not");
	}

	void test_whole_diff()
	{
		// The Whole PR diff: the merge base on the left, the head on the right.
		auto whole = core::whole_diff_comment_source{ .Head = c2, .MergeBase = base, .BaseToHead = std::nullopt };
		expect(!core::place_whole_diff_comment(whole, diff_side::right, 59U, std::nullopt), "before the diff is read nothing is placed");
		whole.BaseToHead  = line_ten_changed();
		const auto inside = core::place_whole_diff_comment(whole, diff_side::right, 12U, std::nullopt);
		expect(inside && inside->Placement == placement::head && inside->Commit == c2 && inside->Side == diff_side::right && inside->Line == 12U,
			   "a line three from the change is a line comment at the head");
		const auto outside = core::place_whole_diff_comment(whole, diff_side::right, 59U, std::nullopt);
		expect(outside && outside->Placement == placement::file_comment && outside->Refusal == refusal::outside_github_diff && outside->Commit == c2
				   && outside->Side == diff_side::right && outside->Line == 59U,
			   "line 60 is a file comment whose permalink names the head's line");
		const auto left = core::place_whole_diff_comment(whole, diff_side::left, 13U, std::nullopt);
		expect(left && left->Placement == placement::file_comment && left->Commit == base && left->Side == diff_side::left && left->Line == 13U,
			   "a base line four from the change is a file comment naming the merge base's line");
		const auto leftInside = core::place_whole_diff_comment(whole, diff_side::left, 6U, std::nullopt);
		expect(leftInside && leftInside->Placement == placement::head && leftInside->Side == diff_side::left && leftInside->Line == 6U, "and three from it a LEFT line comment");
		const auto range = core::place_whole_diff_comment(whole, diff_side::right, 13U, 11U);
		expect(range && range->Placement == placement::refused && range->Refusal == refusal::range_outside_github_diff, "a range leaving the hunk is refused, never a file comment");
		whole.MergeBase = core::git_commit_oid{ };
		expect(!core::place_whole_diff_comment(whole, diff_side::right, 59U, std::nullopt), "without the merge base nothing is inferred");
	}

	void test_own_sides_of_a_filtered_diff()
	{
		// Only C2 shown: its right side is the head's own document. With the
		// merge base to the head read, a line outside its hunks is a file comment.
		auto onlyHead  = source({ .Left = c1, .Right = c2 });
		onlyHead.Lines = core::filtered_comment_lines{ .RightToHead = std::nullopt, .BaseToRight = std::nullopt, .LeftToBase = std::nullopt, .BaseToHead = base_to_head() };
		const auto in  = core::place_filtered_comment(onlyHead, diff_side::right, 19U, std::nullopt);
		expect(in.Placement == placement::head && in.Commit == c2 && in.Line == 19U, "a head line three after a change goes to the head");
		const auto out = core::place_filtered_comment(onlyHead, diff_side::right, 20U, std::nullopt);
		expect(out.Placement == placement::file_comment && out.Refusal == refusal::outside_github_diff && out.Commit == c2 && out.Side == diff_side::right && out.Line == 20U,
			   "a head line four after it is a file comment at the head");
		expect(core::place_filtered_comment(onlyHead, diff_side::right, 20U, 18U).Refusal == refusal::range_outside_github_diff, "a range leaving the hunk is refused");
		expect(core::place_filtered_comment(onlyHead, diff_side::right, 19U, 17U).Placement == placement::head, "a range inside it goes to the head");

		// The merge base on the left: its LEFT lines are placed the same way.
		auto fromBase  = source({ .Left = base, .Right = c1 });
		fromBase.Lines = core::filtered_comment_lines{ .RightToHead = c1_to_head(), .BaseToRight = base_to_c1(), .LeftToBase = std::nullopt, .BaseToHead = base_to_head() };
		expect(core::place_filtered_comment(fromBase, diff_side::left, 7U, std::nullopt).Placement == placement::head, "a base line three after a change is LEFT at the head");
		const auto far = core::place_filtered_comment(fromBase, diff_side::left, 8U, std::nullopt);
		expect(far.Placement == placement::file_comment && far.Refusal == refusal::outside_github_diff && far.Commit == base && far.Side == diff_side::left && far.Line == 8U,
			   "a base line four after it is a file comment naming the merge base's line");
		expect(core::filtered_comment_needs_lines(source({ .Left = base, .Right = c2 })), "even a diff of GitHub's own sides reads its lines");
	}

	void test_thread_lines()
	{
		const auto hidden = core::filtered_diff_endpoints{ .Left = base, .Right = c1 };
		// Written on C1 at line 5 and outdated: GitHub kept commit_id at C1.
		const auto outdated = core::filtered_thread_anchor{ .Side = diff_side::right, .Line = std::nullopt, .OriginalLine = 5U, .Commit = c1, .OriginalCommit = c1 };
		expect(core::filtered_thread_line(outdated, hidden, base) == std::optional{ 4U }, "a thread written on C1 is marked on C1's diff");
		// Written on C1 at line 15 and moved to the head by GitHub.
		const auto moved = core::filtered_thread_anchor{ .Side = diff_side::right, .Line = 17U, .OriginalLine = 15U, .Commit = c2, .OriginalCommit = c1 };
		expect(core::filtered_thread_line(moved, hidden, base) == std::optional{ 14U }, "a thread GitHub moved on is marked where it was written");
		expect(core::filtered_thread_line(moved, { .Left = c1, .Right = c2 }, base) == std::optional{ 16U }, "and at its current line on a diff ending at the head");
		// Written at the head.
		const auto head = core::filtered_thread_anchor{ .Side = diff_side::right, .Line = 17U, .OriginalLine = 17U, .Commit = c2, .OriginalCommit = c2 };
		expect(!core::filtered_thread_line(head, hidden, base), "a head thread stays in the drawer on C1's diff");
		// LEFT lines count in the merge base.
		const auto left = core::filtered_thread_anchor{ .Side = diff_side::left, .Line = 5U, .OriginalLine = 5U, .Commit = c2, .OriginalCommit = c1 };
		expect(core::filtered_thread_line(left, hidden, base) == std::optional{ 4U }, "a LEFT thread is marked when the left side is the merge base");
		expect(!core::filtered_thread_line(left, { .Left = c1, .Right = c2 }, base), "and not when it is a later commit");
		expect(!core::filtered_thread_line(core::filtered_thread_anchor{ .Side = diff_side::right, .Line = 0U, .OriginalLine = std::nullopt, .Commit = c1, .OriginalCommit = std::nullopt }, hidden, base),
			   "a line GitHub never numbers marks nothing");
	}

	/// [[BPR-1732]]. A comment the reviewer converted is a file comment on
	/// every placement, its permalink naming the line at the diff's commit.
	void test_file_subject()
	{
		auto hidden     = source({ .Left = base, .Right = c1 });
		hidden.Lines    = core::filtered_comment_lines{ .RightToHead = c1_to_head(), .BaseToRight = base_to_c1(), .LeftToBase = std::nullopt, .BaseToHead = base_to_head() };
		const auto file = [](const core::filtered_comment_target& aTarget, const core::git_commit_oid& aCommit, const diff_side aSide, const std::uint32_t aLine) {
			return aTarget.Placement == placement::file_comment && aTarget.Refusal == refusal::file_subject && aTarget.Commit == aCommit && aTarget.Side == aSide && aTarget.Line == aLine;
		};
		// Line 5 changed after C1: a line comment would be outdated there.
		const auto earlier = core::place_filtered_comment(hidden, diff_side::right, 4U, std::nullopt);
		expect(earlier.Placement == placement::earlier_commit, "the line comment would go outdated on C1");
		expect(file(core::place_file_subject_comment(earlier, c1, diff_side::right, 4U, std::nullopt), c1, diff_side::right, 4U), "converted, it is a file comment linking to C1's line");
		const auto head = core::place_filtered_comment(hidden, diff_side::right, 14U, std::nullopt);
		expect(head.Placement == placement::head, "a line unchanged at the head would go there");
		expect(file(core::place_file_subject_comment(head, c1, diff_side::right, 14U, std::nullopt), c1, diff_side::right, 14U), "converted, it links to the line it was written on, not the head's");
		const auto nowhere = core::place_filtered_comment(hidden, diff_side::right, 9U, std::nullopt);
		expect(file(core::place_file_subject_comment(nowhere, c1, diff_side::right, 9U, std::nullopt), c1, diff_side::right, 9U), "a line GitHub resolves nowhere is one too");
		expect(file(core::place_file_subject_comment(std::nullopt, c2, diff_side::right, 3U, std::nullopt), c2, diff_side::right, 3U), "so is a Whole PR line whose diff is unread");
		expect(file(core::place_file_subject_comment(core::place_filtered_comment(source({ .Left = base, .Right = c1 }), diff_side::right, 4U, std::nullopt), c1, diff_side::right, 4U, std::nullopt), c1,
					diff_side::right, 4U),
			   "and a line whose lines are not read yet");
		expect(file(core::place_file_subject_comment(std::nullopt, base, diff_side::left, 4U, std::nullopt), base, diff_side::left, 4U), "a base line links to the base's line");

		auto       outside = source({ .Left = base, .Right = oid(0x77) });
		const auto no      = core::place_file_subject_comment(core::place_filtered_comment(outside, diff_side::right, 4U, std::nullopt), oid(0x77), diff_side::right, 4U, std::nullopt);
		expect(no.Placement == placement::refused && no.Refusal == refusal::outside_pull_request, "a diff outside the pull request stays refused");
		expect(core::place_file_subject_comment(head, c1, diff_side::right, 14U, 12U).Refusal == refusal::range, "a range is no file comment");
		expect(core::place_file_subject_comment(head, core::git_commit_oid{ }, diff_side::right, 14U, std::nullopt).Placement == placement::refused, "nor is a line without a commit");
	}
} // namespace

auto main() -> int
{
	test_later_file_placement();
	test_file_subject();
	test_correspondence();
	test_alignment();
	test_right_side();
	test_left_side();
	test_outside_pull_request();
	test_github_diff_rule();
	test_whole_diff();
	test_own_sides_of_a_filtered_diff();
	test_thread_lines();
	std::cout << "filtered comment decisions pass\n";
	return 0;
}
