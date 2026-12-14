#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_EVALUATION_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_EVALUATION_HPP

/// \file
/// \brief RFC-BPR-0123 ([[BPR-2108]]). Evaluate feedback: the agent's
/// proposed disposition, reason and plan for each feedback item, kept with
/// the local draft as the agent's until the author accepts one.
///
/// \details Evaluate feedback is one read-only question of the draft, of the
/// kind RFC-BPR-0110 defines, on its own conversation (`local_feedback_thread`),
/// so a later Iterate… (RFC-BPR-0145) is a further turn of the same session:
/// resumed by the agent's handle, or, when it cannot be, replayed from that
/// conversation's turns. The reviewers' words go with the question as marked
/// quoted data, encoded as JSON strings inside one fenced block, so nothing a
/// reviewer wrote can close the block or reach the question; the question,
/// the instructions, the run's path and its grant are the same whatever the
/// conversations say (AC02).
///
/// The answer ends with one `bpr-feedback-evaluation` block. Each verdict
/// that names an item the question asked about, with a disposition offered
/// for that item's kind or Needs your answer, becomes a proposal; anything
/// else is dropped, and an asked item with no proposal shows as not
/// evaluated (AC01). Nothing here changes a disposition: only Accept does,
/// item by item or for every undecided item at once, and a disposition the
/// author set by hand is kept. Nothing here reads a file, runs an agent or
/// talks to GitHub.

#include "bpr/core/feedback_disposition.hpp"
#include "bpr/core/feedback_evaluation_record.hpp"
#include "bpr/core/feedback_items.hpp"
#include "bpr/core/local_draft.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bpr::core {
	/// \brief The draft conversation Evaluate feedback and its Iterate… use.
	inline constexpr std::string_view local_feedback_thread = "feedback";

	/// \brief The control's name. It starts a run, so it wears the agent accent.
	inline constexpr std::string_view evaluate_feedback_words = "Evaluate feedback";

	[[nodiscard]] auto stable_name(feedback_verdict aVerdict) noexcept -> std::string_view;
	[[nodiscard]] auto parse_feedback_verdict(std::string_view aName) noexcept -> std::optional<feedback_verdict>;
	/// \brief The disposition a verdict proposes; none for Needs your answer.
	[[nodiscard]] auto disposition_of(feedback_verdict aVerdict) noexcept -> std::optional<feedback_disposition>;
	/// \brief Whether the agent may propose `aVerdict` for an item of `aKind`:
	/// a disposition the item offers, or Needs your answer on a conversation
	/// or a review (a failed check has no one to answer).
	[[nodiscard]] auto verdict_offered(feedback_item_kind aKind, feedback_verdict aVerdict) noexcept -> bool;

	/// \brief Every bound held, every identity well formed and named once,
	/// in identity order, and every proposal one of an asked item.
	[[nodiscard]] auto valid(const feedback_evaluation& aEvaluation) -> bool;
	[[nodiscard]] auto encode_feedback_evaluation(const feedback_evaluation& aEvaluation) -> std::string;
	[[nodiscard]] auto decode_feedback_evaluation(std::string_view aText) -> std::optional<feedback_evaluation>;

	// --- The question -----------------------------------------------------------------

	/// \brief The items named in `aSelected` (every item when it is empty) as
	/// marked quoted data, and what was latest on each. With `aChosen`, each
	/// item carries the disposition the author chose ([[BPR-2109]],
	/// [[BPR-2110]]); otherwise what the agent may propose. None when no item
	/// is left.
	struct feedback_quoted_items
	{
		std::string                      Data;
		std::vector<feedback_asked_item> Asked;
		auto                             operator<=>(const feedback_quoted_items&) const = default;
	};
	[[nodiscard]] auto quote_feedback_items(const feedback_source& aSource, const feedback_list& aList, std::span<const std::string> aSelected, bool aChosen)
		-> std::optional<feedback_quoted_items>;

	/// \brief What Evaluate feedback asks, as the author's turn shows it, and
	/// the quoted data that goes with it but is not kept on the turn.
	struct feedback_evaluation_brief
	{
		std::string                      Question;
		std::string                      Data;
		std::vector<feedback_asked_item> Asked;
		/// RFC-BPR-0145 ([[BPR-2571]]). An Iterate… round's words, kept with
		/// the evaluation it leads to. Empty for a first evaluation.
		std::string Words;
		auto        operator<=>(const feedback_evaluation_brief&) const = default;
	};
	/// \brief The run's details its turn keeps: the prompt's source (built-in
	/// or the author's own) and version.
	[[nodiscard]] auto feedback_evaluation_details(bool aBuiltIn, std::string_view aVersion) -> std::string;
	/// \brief The brief for the items of `aList` named in `aSelected`, or for
	/// every item when it is empty. None when no item is left to ask about.
	[[nodiscard]] auto brief_feedback_evaluation(const feedback_source& aSource, const feedback_list& aList, std::span<const std::string> aSelected)
		-> std::optional<feedback_evaluation_brief>;

	/// \brief RFC-BPR-0145 ([[BPR-2571]]) AC03. Iterate… on the proposal: a
	/// further read-only turn of the evaluation's conversation that asks for a
	/// revision of `aEvaluation` with the author's words, about the items named
	/// in `aSelected` or the whole proposal. Every listed item is asked again,
	/// so items that arrived since are covered. The reviewers' words, the last
	/// proposal and the author's earlier rounds and answers go as marked quoted
	/// data; this round's words are the author's question. None when the words
	/// are empty or past their bound, or no item is left.
	[[nodiscard]] auto brief_feedback_iteration(const feedback_source& aSource, const feedback_list& aList, const feedback_evaluation& aEvaluation, std::string_view aWords,
												std::span<const std::string> aSelected) -> std::optional<feedback_evaluation_brief>;

	// --- The answer -------------------------------------------------------------------

	/// \brief An answer, read: its prose without the block, and the proposals
	/// it made for asked items, in identity order.
	struct feedback_evaluation_answer
	{
		std::string                    Prose;
		std::vector<feedback_proposal> Proposals;
		/// A block was there and could not be read.
		bool Malformed                                            = false;
		auto operator<=>(const feedback_evaluation_answer&) const = default;
	};
	[[nodiscard]] auto read_feedback_evaluation(std::string_view aAnswer, std::span<const feedback_asked_item> aAsked) -> feedback_evaluation_answer;

	/// \brief Keep an evaluation on the draft, in place of any earlier one.
	/// Refused as `invalid` when it is not `valid`, `stale` against another version.
	/// RFC-BPR-0145 ([[BPR-2571]]). A later round carries the earlier one on:
	/// its round is one more, the earlier proposals are kept as `Before`, the
	/// earlier words gain `aWords`, and answers to items still asked are kept.
	[[nodiscard]] auto record_feedback_evaluation(const local_draft& aDraft, std::uint64_t aExpectedVersion, feedback_evaluation aEvaluation, std::int64_t aNow,
												  std::string_view aWords = { }) -> std::expected<local_draft, draft_refusal>;

	/// \brief RFC-BPR-0145 ([[BPR-2571]]) AC02. The author's answer to an item
	/// the evaluation proposed Needs your answer; empty text takes it back.
	/// Refused as `invalid` for any other item or text past its bound, `stale`
	/// against another version.
	[[nodiscard]] auto set_feedback_answer(const local_draft& aDraft, std::uint64_t aExpectedVersion, std::string_view aItem, std::string_view aText, std::int64_t aNow)
		-> std::expected<local_draft, draft_refusal>;

	// --- Code references in the agent's words ----------------------------------------

	/// \brief [[BPR-2607]]. One `path:line` or `path:first-last` in a reason or
	/// a plan, at its byte offset and length, and the candidate's lines it
	/// names.
	struct feedback_text_reference
	{
		std::size_t             At     = 0U;
		std::size_t             Length = 0U;
		feedback_code_reference Lines;
		auto                    operator<=>(const feedback_text_reference&) const = default;
	};
	/// \brief The code references in `aText` that name a file `aCandidate`
	/// changes and still has, in text order. A path is one or more of
	/// `A-Z a-z 0-9 _ . / -` whose last part has an extension; a line is
	/// one-based, and a range's end before its start is its start. A path
	/// right after `:` (a URL's host and port) is no reference. At most
	/// `maximum_feedback_references` per text.
	[[nodiscard]] auto references_in(std::string_view aText, const local_draft_candidate& aCandidate) -> std::vector<feedback_text_reference>;

	// --- On an item -------------------------------------------------------------------

	enum class feedback_evaluation_state : std::uint8_t {
		/// No evaluation asked about it.
		not_asked,
		/// Asked about, and the answer proposed nothing for it.
		not_evaluated,
		proposed,
	};
	[[nodiscard]] auto stable_name(feedback_evaluation_state aState) noexcept -> std::string_view;

	/// \brief What the draft's evaluation says of one item.
	struct feedback_item_evaluation
	{
		feedback_evaluation_state        State = feedback_evaluation_state::not_asked;
		std::optional<feedback_proposal> Proposal;
		/// Nothing came on the item since it was asked about.
		bool Current = false;
		/// The item's disposition is the one proposed.
		bool Accepted = false;
		/// RFC-BPR-0145 ([[BPR-2571]]) AC03. A later round proposed something
		/// other than the round before it did for this item.
		bool Revised = false;
		/// The author's answer, for Needs your answer.
		std::string Answer;
		auto        operator<=>(const feedback_item_evaluation&) const = default;
	};
	[[nodiscard]] auto evaluation_of(const std::optional<feedback_evaluation>& aEvaluation, const feedback_item& aItem) -> feedback_item_evaluation;

	/// \brief The items Accept all would decide: each listed item with no
	/// disposition whose proposal is a disposition, in the list's order.
	[[nodiscard]] auto accept_all_candidates(const std::optional<feedback_evaluation>& aEvaluation, const feedback_list& aList) -> std::vector<std::string>;

	/// \brief Accept the proposals of the items named, as their dispositions,
	/// with what is latest on each now. An item not listed, with no proposal,
	/// or proposed Needs your answer is passed over. Returns the draft and how
	/// many were accepted; refused as `stale` against another version.
	[[nodiscard]] auto accept_feedback_proposals(const local_draft& aDraft, std::uint64_t aExpectedVersion, const feedback_list& aList, std::span<const std::string> aItems,
												 std::int64_t aNow) -> std::expected<std::pair<local_draft, std::size_t>, draft_refusal>;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_EVALUATION_HPP
