#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_UNATTACHABLE_COMMENT_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_UNATTACHABLE_COMMENT_HPP

#include "bpr/core/filtered_comment.hpp"

#include <compare>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/// \file
/// \brief A draft comment GitHub cannot attach to its line, and what the
/// reviewer can do about it.
///
/// The owner, 2026-12-01: the "GitHub can't attach a comment to this line"
/// warning "is not clearly a warning ... it should include the corrective
/// actions with it": move the comment to the nearest line GitHub takes one
/// on, ask the agent to place it where no line is near, or post it on its own
/// as a file comment that links to the line. The core decides why the line is
/// refused, which of those the reviewer is offered and where a move goes, from
/// the placement `place_filtered_comment` or `place_whole_diff_comment` made
/// and the merge base to the head's hunks. Nothing is chosen for the reviewer:
/// submitting never moves a comment or turns it into a file comment.
namespace bpr::core {
	/// \brief How far, in lines, "Move to nearest changed line" looks from the
	/// comment's own line. A line farther than this is not "near": the
	/// comment is probably about something else there.
	inline constexpr std::uint32_t nearest_commentable_line_distance = 8U;

	/// \brief Why GitHub takes no line comment on the draft's line.
	enum class unattachable_reason : std::uint8_t {
		/// The line is unchanged and more than `github_comment_context_lines`
		/// from any change of the pull request (`outside_github_diff`).
		outside_changes,
		/// A base line the merge base no longer has (`base_line_changed`).
		changed_after_merge_base,
		/// A later commit changed the line, and the commit it was written on
		/// shows no change near it (`not_on_commit`): the comment is outdated.
		changed_by_later_commit,
		/// Some lines of a range are outside every change
		/// (`range_outside_github_diff`). A range has no file comment.
		range_outside_changes,
		/// [[BPR-2457]]. A file comment pending in the review, where GitHub
		/// refused a file comment in a review: it is posted on its own.
		file_comment_refused_in_review,
		/// The provider did not supply a usable patch for this later file.
		patch_unavailable,
		/// GitHub gave a definite refusal to attach at the head line.
		server_refused_line,
	};

	/// \brief One corrective action, in the order the reviewer is offered them.
	enum class unattachable_action : std::uint8_t {
		/// Deterministic: the same words on `unattachable_comment_decision::MoveTo`.
		move_to_line,
		/// Agentic: the agent proposes a line, which the core checks
		/// (`decide_agent_placement`) before anything moves. Offered only
		/// when no line is near and the file has one GitHub takes.
		ask_agent,
		/// Explicit: posted on its own, on the file, with a permalink to the
		/// line the reviewer wrote it on.
		post_as_file_comment,
	};

	[[nodiscard]] auto stable_name(unattachable_reason aReason) noexcept -> std::string_view;
	[[nodiscard]] auto stable_name(unattachable_action aAction) noexcept -> std::string_view;

	/// \brief What the decision is made from.
	struct unattachable_comment_input
	{
		/// Where the core placed a line comment on the draft's line.
		filtered_comment_target Target;
		/// The draft's line and side, as shown, and its first line for a range.
		diff_side                    Side = diff_side::right;
		std::uint32_t                Line = 0U;
		std::optional<std::uint32_t> StartLine;
		/// The merge base to the head, when the shown side's document is the
		/// one GitHub counts the line in (the head on the right, the merge
		/// base on the left). None on a side that is an earlier commit's: no
		/// line there can be moved to by number, and the agent is not asked.
		std::optional<line_correspondence> OwnSideLines;
		/// An agent is set up and can be asked.
		bool AgentReady = false;
		/// Lines of the same side that hold another comment of the reviewer's:
		/// a move never lands on one, which would write over that comment.
		std::vector<std::uint32_t> Occupied;

		auto operator<=>(const unattachable_comment_input&) const = default;
	};

	/// \brief Why a draft cannot be attached, and the actions offered.
	struct unattachable_comment_decision
	{
		unattachable_reason Reason = unattachable_reason::outside_changes;
		/// The line the draft was written on, zero-based, and its side.
		diff_side     Side = diff_side::right;
		std::uint32_t Line = 0U;
		/// The nearest line GitHub takes a comment on, within
		/// `nearest_commentable_line_distance`, on the same side; the earlier
		/// of two at the same distance.
		std::optional<std::uint32_t> MoveTo;
		/// The actions, in the order they are shown; never empty for a single
		/// line, and possibly empty for a range with no line near and no agent.
		std::vector<unattachable_action> Actions;

		[[nodiscard]] auto offers(unattachable_action aAction) const noexcept -> bool;

		auto operator<=>(const unattachable_comment_decision&) const = default;
	};

	/// \brief The lines of one side GitHub takes a line comment on: each
	/// change of `aLines` widened by `github_comment_context_lines` and
	/// clipped to the document, touching spans merged, as half-open spans in
	/// document order.
	[[nodiscard]] auto commentable_spans(const line_correspondence& aLines, diff_side aSide)
		-> std::vector<std::pair<std::uint32_t, std::uint32_t>>;

	/// \brief The commentable line nearest to the lines `aFirst` to `aLast`
	/// (inclusive) on `aSide`, no farther than `aDistance` and not one of
	/// `aOccupied`, or none.
	///
	/// \details A line inside the range itself is at distance zero; the
	/// latest such line is chosen. Otherwise the nearer line above or below;
	/// at the same distance, the one above.
	[[nodiscard]] auto nearest_commentable_line(const line_correspondence& aLines, diff_side aSide, std::uint32_t aFirst, std::uint32_t aLast,
												std::uint32_t aDistance = nearest_commentable_line_distance, std::span<const std::uint32_t> aOccupied = { })
		-> std::optional<std::uint32_t>;

	/// \brief Why the draft's line takes no comment and what is offered, or
	/// none when it takes one (`head`, `earlier_commit`), the reviewer
	/// converted it to a file comment (`file_subject`), or the placement is
	/// not a refusal about the line (lines still being read, a diff outside
	/// the pull request).
	///
	/// \details Move is offered when a commentable line is near; Ask the agent
	/// when none is, the file has one, and the agent is ready; Post as a file
	/// comment for a single line the core placed as a file comment. A range
	/// has no file comment, and a move or a placement makes it one line.
	[[nodiscard]] auto decide_unattachable_comment(const unattachable_comment_input& aInput) -> std::optional<unattachable_comment_decision>;

	/// \brief The material an agent is asked to place a comment with.
	struct agent_placement_question
	{
		std::string                                          Path;
		diff_side                                            Side = diff_side::right;
		std::uint32_t                                        Line = 0U;
		std::optional<std::uint32_t>                         StartLine;
		std::string                                          Body;
		std::vector<std::pair<std::uint32_t, std::uint32_t>> Spans;
	};

	/// \brief The longest comment body sent to the agent; a longer one is cut
	/// at a character boundary and said to be cut.
	inline constexpr std::size_t maximum_placement_body_bytes = 4U * 1024U;

	/// \brief The question an agent is asked: the file, the line the comment
	/// was written on, the comment, the lines GitHub takes a comment on (one-
	/// based, as the reviewer reads them), and the one reply shape the core
	/// reads: `LINE: <number>`, or `LINE: none`.
	[[nodiscard]] auto compose_agent_placement_question(const agent_placement_question& aQuestion) -> std::string;

	/// \brief Why an agent's proposed line is not taken.
	enum class agent_placement_refusal : std::uint8_t {
		none,
		/// The answer named no line (`LINE: none`, or no `LINE:` at all).
		no_line,
		/// The line is outside the file or GitHub takes no comment there.
		not_commentable,
		/// The line is the one the comment is already on.
		same_line,
		/// Another comment of the reviewer's is on that line.
		occupied,
	};

	[[nodiscard]] auto stable_name(agent_placement_refusal aRefusal) noexcept -> std::string_view;

	/// \brief An agent's answer, checked.
	struct agent_placement
	{
		agent_placement_refusal Refusal = agent_placement_refusal::no_line;
		/// The zero-based line to move to, when `Refusal` is `none`; the line
		/// the agent named, one-based as it wrote it, when it is not taken.
		std::optional<std::uint32_t> Line;

		auto operator<=>(const agent_placement&) const = default;
	};

	/// \brief Reads the last `LINE: <number>` of `aAnswer` (one-based) and
	/// takes it only when GitHub takes a comment there on `aSide` and it is
	/// not `aCurrentLine`. The agent never moves a comment by itself.
	[[nodiscard]] auto decide_agent_placement(std::string_view aAnswer, const line_correspondence& aLines, diff_side aSide, std::uint32_t aCurrentLine,
											  std::span<const std::uint32_t> aOccupied = { }) -> agent_placement;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_UNATTACHABLE_COMMENT_HPP
