#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_FILTERED_COMMENT_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_FILTERED_COMMENT_HPP

#include "bpr/core/diff_model.hpp"
#include "bpr/core/epoch_model.hpp"

#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

/// RFC-BPR-0089 M4. Comments and thread markers on a commit-filtered diff.
///
/// A filtered diff's sides are two commits of the pull request's first-parent
/// chain, not the merge base and the head GitHub's own diff has. The core
/// decides here, as pure functions of host-supplied facts, where GitHub is
/// told to put a comment written on such a diff (owner decision Q1) and which
/// review threads are marked on it. The host reads the blobs and computes the
/// diffs whose unchanged lines these decisions use; nothing here reads Git.
///
/// GitHub was measured on BPR-Test #116 (2026-10-21): a comment whose
/// `commit_id` is an earlier commit at a line a later commit changed is
/// accepted and outdated at once; a line no later commit changed is moved to
/// the head by GitHub itself; a `LEFT` line is counted in the merge base's
/// file whatever the commit; and a line outside every hunk of the merge base
/// to that commit is refused with 422.
namespace bpr::core {
	/// Lines of context GitHub's diff keeps around a change, as Git's does. A
	/// comment on a commit resolves only on a line within this distance of a
	/// line the merge base to that commit changes.
	inline constexpr std::uint32_t github_comment_context_lines = 3U;
	/// Unchanged runs one correspondence may hold: the diff engine's own
	/// segment bound.
	inline constexpr std::size_t maximum_correspondence_runs = 1'000'000U;

	/// \brief Lines one diff leaves unchanged: the left document's line
	/// `Left + i` is the right document's line `Right + i`, for `i < Length`.
	struct unchanged_run
	{
		std::uint32_t Left   = 0U;
		std::uint32_t Right  = 0U;
		std::uint32_t Length = 0U;

		auto operator<=>(const unchanged_run&) const = default;
	};

	/// \brief One text diff reduced to which lines it leaves unchanged.
	///
	/// \details `Unchanged` is in document order on both sides and the runs
	/// neither touch nor overlap on either side: every line outside them is a
	/// line the diff removes (left) or adds (right).
	struct line_correspondence
	{
		std::uint32_t              LeftLines  = 0U;
		std::uint32_t              RightLines = 0U;
		std::vector<unchanged_run> Unchanged;

		auto operator<=>(const line_correspondence&) const = default;
	};

	/// \brief Checks the runs are in order, within both documents and apart.
	[[nodiscard]] auto valid(const line_correspondence& aLines) noexcept -> bool;

	/// \brief The unchanged lines of a computed text alignment: its equal
	/// segments. None for a binary or invalid alignment.
	[[nodiscard]] auto correspondence_of(const file_alignment& aAlignment) -> std::optional<line_correspondence>;

	/// \brief The right document's line a left line is, when the diff leaves
	/// it unchanged; none when the diff removes it or it is out of range.
	[[nodiscard]] auto corresponding_right_line(const line_correspondence& aLines, std::uint32_t aLeftLine) noexcept
		-> std::optional<std::uint32_t>;

	/// \brief The left document's line a right line is, when the diff leaves
	/// it unchanged; none when the diff adds it or it is out of range.
	[[nodiscard]] auto corresponding_left_line(const line_correspondence& aLines, std::uint32_t aRightLine) noexcept
		-> std::optional<std::uint32_t>;

	/// \brief Whether a line of one side lies inside one of the diff's hunks:
	/// within `github_comment_context_lines` of a line that side changes, or of
	/// the place a change leaves no line on it. GitHub resolves a line comment
	/// only there.
	[[nodiscard]] auto line_in_change_context(const line_correspondence& aLines, diff_side aSide, std::uint32_t aLine) noexcept
		-> bool;

	/// \brief [[BPR-1735]]. Where GitHub resolves a line comment written at the
	/// head on the pull request's own diff, the merge base to the head.
	enum class github_diff_placement : std::uint8_t {
		/// The merge base to the head was not read or not compared: nothing is
		/// inferred, and the comment is published as it always was.
		unknown,
		/// Inside one of the diff's hunks on its side: a line comment.
		in_diff,
		/// Outside every hunk on its side: GitHub refuses a line comment there
		/// (422 on BPR-Test #117, #124 and, reported, GitHub Enterprise Server
		/// 3.20.8), so it is RFC-BPR-0022's file comment.
		outside_diff,
		/// A range not wholly inside one hunk: GitHub refuses it, and a range
		/// has no file comment.
		range_outside_diff,
	};

	/// \brief [[BPR-1735]]. The owner's rule (2026-10-22), measured by
	/// RFC-BPR-0089 on BPR-Test #116 to #119 and again on #124: a line is
	/// placeable as a line comment only within `github_comment_context_lines`
	/// of a change of the merge base to the head on its side.
	///
	/// \details `aBaseToHead` is that diff's correspondence, the merge base's
	/// document on the left and the head's on the right; absent, the answer is
	/// `unknown`. A line at exactly three lines from a change is inside, a line
	/// at four is outside. Hunks whose context touches or overlaps are one
	/// hunk, as Git's are, so a range is placeable only when every line of it
	/// is inside, which keeps its first and last line in one hunk. The rule
	/// reads no host name, version or server answer.
	[[nodiscard]] auto place_on_github_diff(const std::optional<line_correspondence>& aBaseToHead, diff_side aSide, std::uint32_t aLine,
											std::optional<std::uint32_t> aStartLine) noexcept -> github_diff_placement;

	/// \brief [[BPR-1735]]. Whether a comment pending in a review is held back
	/// from it: GitHub refuses a whole review that carries one comment it
	/// cannot place, and names no comment (BPR-Test #124).
	[[nodiscard]] constexpr auto holds_review_comment(const github_diff_placement aPlacement) noexcept -> bool
	{
		return aPlacement == github_diff_placement::outside_diff || aPlacement == github_diff_placement::range_outside_diff;
	}

	/// \brief What the host read about a filtered diff's lines.
	///
	/// \details Each correspondence is absent when its diff is not needed
	/// (its two documents are the same commit) or could not be computed (a
	/// side too large or not text).
	struct filtered_comment_lines
	{
		/// Left: the filtered diff's right document. Right: the head's.
		std::optional<line_correspondence> RightToHead;
		/// Left: the merge base's document. Right: the filtered diff's right
		/// document. Its hunks are the lines GitHub resolves on that commit.
		std::optional<line_correspondence> BaseToRight;
		/// Left: the filtered diff's left document. Right: the merge base's.
		std::optional<line_correspondence> LeftToBase;
		/// Left: the merge base's document. Right: the head's. Its hunks are
		/// the lines GitHub resolves at the head (measured on BPR-Test #117).
		std::optional<line_correspondence> BaseToHead;

		auto operator<=>(const filtered_comment_lines&) const = default;
	};

	/// \brief The facts one comment placement is decided from.
	struct filtered_comment_source
	{
		/// The accepted pull request's head.
		git_commit_oid Head;
		/// The merge base GitHub names; a `LEFT` line is counted in its file.
		git_commit_oid MergeBase;
		/// The two commits the filtered diff is between.
		filtered_diff_endpoints Diff;
		/// The accepted pull request's first-parent chain as GitHub listed
		/// it, oldest first and ending at the head, and the commit it grew from.
		std::vector<git_commit_oid> Chain;
		git_commit_oid              Fork;
		/// Absent while the host is still reading them.
		std::optional<filtered_comment_lines> Lines;

		auto operator<=>(const filtered_comment_source&) const = default;
	};

	/// \brief Whether a placement needs `Lines`: [[BPR-1735]] every valid
	/// filtered diff does, since even a diff whose sides are GitHub's own
	/// places a line only inside a hunk of the merge base to the head.
	[[nodiscard]] auto filtered_comment_needs_lines(const filtered_comment_source& aSource) noexcept -> bool;

	enum class filtered_comment_placement : std::uint8_t {
		/// Published at the head, as today, at `Line` on `Side`.
		head,
		/// Published on `Commit`, an earlier commit of the chain, at `Line` on
		/// the right: GitHub shows it outdated. The editor warns first.
		earlier_commit,
		/// Not published; `Refusal` says why.
		refused,
		/// [[BPR-1706]]. GitHub resolves the line nowhere as a line comment,
		/// so it is published as RFC-BPR-0022's file comment at the head, its
		/// permalink naming `Line` of `Commit`, the diff's own commit on
		/// `Side`. `Refusal` says why no line comment can go there. No line
		/// comment is attempted first (BPR-Test #119: GitHub takes a file
		/// comment at the head for a path the pull request changes and shows
		/// a permalink to any of its commits as that line's code).
		file_comment,
	};

	enum class filtered_comment_refusal : std::uint8_t {
		none,
		/// A side of the diff is not a commit of the accepted pull request's
		/// first-parent chain.
		outside_pull_request,
		/// The host has not read the lines yet.
		lines_pending,
		/// The lines could not be read or compared.
		lines_unavailable,
		/// A range on a diff whose side is not GitHub's own.
		range,
		/// The line changed after the diff's commit and lies outside every
		/// hunk of the merge base to that commit, so GitHub resolves it nowhere.
		not_on_commit,
		/// A left-side line the merge base does not have unchanged.
		base_line_changed,
		/// The line moves to the head, where it lies outside every hunk of the
		/// merge base to the head, so GitHub resolves it nowhere (422).
		outside_github_diff,
		/// [[BPR-1735]]. A range at the head not wholly inside one hunk of the
		/// merge base to the head: GitHub refuses it, and a range has no file
		/// comment.
		range_outside_github_diff,
		/// [[BPR-1732]]. Not a refusal: the reviewer converted the comment to
		/// a file comment, so it is one wherever its line is placed.
		file_subject,
		/// GitHub did not supply usable head hunks for this later file.
		patch_unavailable,
		/// GitHub refused the exact current-head line.
		server_refused_line,
	};

	/// \brief Where a comment on a filtered diff goes (owner decision Q1).
	///
	/// \details For `file_comment`, `Refusal` is the reason a line comment
	/// cannot go there (`not_on_commit`, `base_line_changed` or
	/// `outside_github_diff`) and `Commit`, `Side` and `Line` are what the
	/// permalink names.
	struct filtered_comment_target
	{
		filtered_comment_placement Placement = filtered_comment_placement::refused;
		filtered_comment_refusal   Refusal   = filtered_comment_refusal::lines_pending;
		git_commit_oid             Commit;
		diff_side                  Side = diff_side::right;
		std::uint32_t              Line = 0U;

		auto operator<=>(const filtered_comment_target&) const = default;
	};

	/// \brief Decides where GitHub is told to put a comment on a filtered
	/// diff's line.
	///
	/// \details A right-side line unchanged at the head goes to the head at
	/// the head's line. Otherwise it goes to the diff's right commit at the
	/// same line, when the line lies inside a hunk of the merge base to that
	/// commit; GitHub shows it outdated. A left-side line is counted in the
	/// merge base's file (`LEFT` at the head) when the merge base has it
	/// unchanged. A line moved to the head must lie
	/// inside a hunk of the merge base to the head, on its side, where GitHub
	/// resolves it; a line of a side that is GitHub's own is published as
	/// today. A line GitHub resolves nowhere as a line comment ([[BPR-1706]]:
	/// a right-side line outside those hunks at the head and on the diff's
	/// commit, a left-side line the merge base does not have unchanged or
	/// that lies outside them at the head) is a `file_comment` naming the
	/// line at the diff's commit on its side. A range is published only where
	/// no line moves: a right side that is the head, or a left side that is
	/// the merge base. Both commits must be of the chain (or its fork or the
	/// merge base on the left), so a commit outside the pull request is
	/// refused before anything is written.
	///
	/// [[BPR-1735]]. A side that is GitHub's own (a right side that is the
	/// head, a left side that is the merge base) is placed by
	/// `place_on_github_diff` once `BaseToHead` is read: a line outside every
	/// hunk is a `file_comment` naming the line at that side's commit, a range
	/// not wholly inside one is refused (`range_outside_github_diff`). Before
	/// the lines are read, or when they could not be, it goes to the head as
	/// it always did.
	[[nodiscard]] auto place_filtered_comment(const filtered_comment_source& aSource, diff_side aSide, std::uint32_t aLine,
											  std::optional<std::uint32_t> aStartLine) -> filtered_comment_target;

	/// \brief [[BPR-1735]]. The facts a comment on the pull request's whole
	/// diff is placed from: the accepted head, the merge base GitHub names,
	/// and, once the host has read and compared the file at both, the merge
	/// base to the head.
	struct whole_diff_comment_source
	{
		git_commit_oid                     Head;
		git_commit_oid                     MergeBase;
		std::optional<line_correspondence> BaseToHead;

		auto operator<=>(const whole_diff_comment_source&) const = default;
	};

	/// \brief [[BPR-1735]]. Where a comment written on the Whole PR diff goes,
	/// or none when that is not known.
	///
	/// \details None when either commit is invalid or `BaseToHead` is absent:
	/// the comment is published as it always was, with no inference. Otherwise
	/// `head` at the line itself, a `file_comment` (`outside_github_diff`)
	/// whose permalink names the line at the head on the right or at the merge
	/// base on the left, or `refused` (`range_outside_github_diff`) for a
	/// range. The left document must be the merge base's for a left line; the
	/// host asks only then.
	[[nodiscard]] auto place_whole_diff_comment(const whole_diff_comment_source& aSource, diff_side aSide, std::uint32_t aLine,
												std::optional<std::uint32_t> aStartLine) -> std::optional<filtered_comment_target>;

	/// \brief The current head and its real file lines, with GitHub's own
	/// one-based hunk extents when the accepted file read returned them.
	struct later_file_comment_source
	{
		git_commit_oid                                                      Head;
		std::uint32_t                                                       LineCount = 0U;
		std::optional<std::vector<std::pair<std::uint32_t, std::uint32_t>>> HeadHunks;
		std::optional<std::uint32_t>                                        RefusedLine;
	};

	/// \brief Places a plain comment on the verified later file. With no
	/// confirmed hunk, a single line can only be linked in a file comment.
	[[nodiscard]] auto place_later_file_comment(const later_file_comment_source& aSource, diff_side aSide, std::uint32_t aLine,
												std::optional<std::uint32_t> aStartLine) noexcept -> filtered_comment_target;

	/// \brief [[BPR-1732]]. Where a draft the reviewer converted to a file
	/// comment goes (`review_comment_draft::FileSubject`).
	///
	/// \details Wherever a line comment on its line would go (`aPlaced`: the
	/// head, an earlier commit, a file comment, or none while the diff's lines
	/// are unread), it is a `file_comment` (`file_subject`) whose permalink
	/// names `aLine` on `aSide` at `aSideCommit`, the diff's own commit on
	/// that side. A diff outside the pull request keeps its refusal, and an
	/// invalid commit, an unknown side or a range is refused: a file comment
	/// links to one line.
	[[nodiscard]] auto place_file_subject_comment(const std::optional<filtered_comment_target>& aPlaced, const git_commit_oid& aSideCommit, diff_side aSide,
												  std::uint32_t aLine, std::optional<std::uint32_t> aStartLine) -> filtered_comment_target;

	/// \brief One review thread's line facts, as GitHub reported them.
	struct filtered_thread_anchor
	{
		diff_side                     Side = diff_side::right;
		std::optional<std::uint32_t>  Line;
		std::optional<std::uint32_t>  OriginalLine;
		std::optional<git_commit_oid> Commit;
		std::optional<git_commit_oid> OriginalCommit;

		auto operator<=>(const filtered_thread_anchor&) const = default;
	};

	/// \brief The zero-based line a thread is marked at on a filtered diff, or
	/// none, when it stays in the conversation drawer.
	///
	/// \details A right-side thread is marked when its `commit_id` is the
	/// diff's right commit (at its current line) or its `original_commit_id`
	/// is (at its original line). A `LEFT` thread counts its line in the merge
	/// base, so it is marked only when the diff's left commit is the merge
	/// base, by the same rule. `aAnchor`'s lines are one-based, as GitHub's.
	[[nodiscard]] auto filtered_thread_line(const filtered_thread_anchor& aAnchor, const filtered_diff_endpoints& aDiff,
											const git_commit_oid& aMergeBase) noexcept -> std::optional<std::uint32_t>;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_FILTERED_COMMENT_HPP
