#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_RESULT_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_RESULT_HPP

/// \file
/// \brief RFC-BPR-0145 ([[BPR-2572]]). Implement, the result and iterating
/// on it: which items one press of Implement carries out, the replies the
/// agent drafted (kept so a reply I edited is told from one it wrote), what
/// was not done, Iterate… on the result as a further turn of the Changes
/// session, which replies that round redrafts, and what changed since the
/// round before.
///
/// \details Pure decisions over the draft and the feedback list. Nothing here
/// starts a run, reads a file, commits or talks to GitHub: the result is a
/// page of what would be sent, and sending is the third decision's.

#include "bpr/core/feedback_evaluation_record.hpp"
#include "bpr/core/feedback_fix.hpp"
#include "bpr/core/feedback_items.hpp"
#include "bpr/core/feedback_replies.hpp"
#include "bpr/core/local_draft.hpp"

#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace bpr::core {
	// --- Implement ----------------------------------------------------------------------

	/// \brief The items Implement's change run is for: every item to fix once
	/// the proposal is accepted as shown, and every item proposed Needs your
	/// answer that I answered (it goes with my answer in the brief). An
	/// unanswered one is left open. In the list's order.
	[[nodiscard]] auto implement_items(const std::optional<feedback_evaluation>& aEvaluation, const feedback_list& aList) -> std::vector<std::string>;

	// --- The replies the agent drafted (AC06) -------------------------------------------

	[[nodiscard]] auto valid(const feedback_replies_record& aRecord) -> bool;
	[[nodiscard]] auto encode_feedback_replies(const feedback_replies_record& aRecord) -> std::string;
	[[nodiscard]] auto decode_feedback_replies(std::string_view aText) -> std::optional<feedback_replies_record>;

	/// \brief Keep a round of drafted replies on the draft: the round is one
	/// more, each reply replaces the item's earlier one (and says it did), and
	/// items not drafted this round keep theirs. Refused as `stale` against
	/// another version, `invalid` past a bound.
	[[nodiscard]] auto record_feedback_replies(const local_draft& aDraft, std::uint64_t aExpectedVersion, std::span<const feedback_drafted_reply> aReplies, std::int64_t aNow)
		-> std::expected<local_draft, draft_refusal>;
	/// \brief The reply the agent last drafted for an item, or none.
	[[nodiscard]] auto drafted_reply_of(const local_draft& aDraft, std::string_view aItem) -> const feedback_reply_drafted*;
	/// \brief A draft reply is the agent's while its words are still the ones
	/// the agent drafted for the item; once I edit them it is mine.
	[[nodiscard]] auto agent_drafted(const local_draft& aDraft, std::string_view aItem, std::string_view aBody) -> bool;

	// --- What was not done (AC04, AC05) -------------------------------------------------

	enum class feedback_not_done_kind : std::uint8_t {
		/// The run said it could not fix the item, and why.
		could_not,
		/// The item was to be fixed and the run said nothing of it.
		not_reported,
		/// The agent said only I can decide, and I have not answered.
		waiting_for_answer,
	};
	[[nodiscard]] auto stable_name(feedback_not_done_kind aKind) noexcept -> std::string_view;
	struct feedback_not_done
	{
		std::string            Item;
		feedback_not_done_kind Kind = feedback_not_done_kind::could_not;
		/// The run's reason, or the agent's question.
		std::string Why;
		auto        operator<=>(const feedback_not_done&) const = default;
	};
	/// \brief In the list's order. None asks anything: it is listed.
	[[nodiscard]] auto feedback_not_done_items(const local_draft& aDraft, const feedback_list& aList) -> std::vector<feedback_not_done>;

	// --- Iterate… on the result (AC05) --------------------------------------------------

	/// \brief The fence of the result so far, quoted in the round's brief.
	inline constexpr std::string_view feedback_result_fence = "```bpr-feedback-result";
	/// \brief The fence that names the files I edited by hand since the last
	/// round and did not select: the run is to leave them.
	inline constexpr std::string_view feedback_leave_fence = "```bpr-feedback-leave";

	/// \brief A further turn of the draft's Changes session over the changes
	/// already there: my words are the question; the items it is about (those
	/// I selected, or every item to fix), the reviewers' words, what each run
	/// reported so far and my earlier rounds follow as marked quoted data,
	/// with the same answer form as a fix run's. None with no words or no
	/// item. The brief's `Question` is my words.
	[[nodiscard]] auto brief_feedback_result_iteration(const feedback_source& aSource, const feedback_list& aList, const local_draft& aDraft, std::string_view aWords,
													   std::span<const std::string> aSelected) -> std::optional<feedback_fix_brief>;
	/// \brief The files a round may change though I edited them by hand: the
	/// files the selected items' reports name.
	[[nodiscard]] auto feedback_chosen_files(const local_draft& aDraft, std::span<const std::string> aSelected) -> std::vector<std::string>;
	/// \brief The quoted data that tells a round which files to leave as they
	/// are, sorted; empty for none.
	[[nodiscard]] auto feedback_leave_data(std::span<const std::string> aPaths) -> std::string;

	/// \brief One reply as it stands in the pull request's drafts.
	struct feedback_current_reply
	{
		std::string Item;
		std::string Body;
		auto        operator<=>(const feedback_current_reply&) const = default;
	};
	/// \brief The items a round's redraft drafts again, in the list's order:
	/// each item that takes a reply and that the round affected (its report
	/// came from the round) or that I selected, whose reply is missing, is
	/// still the agent's, or was selected. A reply I edited is left unless I
	/// selected its item.
	[[nodiscard]] auto feedback_redraft_items(const local_draft& aDraft, const feedback_list& aList, std::span<const feedback_current_reply> aCurrent,
											  std::span<const std::string> aSelected) -> std::vector<std::string>;

	/// \brief What changed since the round before, for one item: its report
	/// came from the latest Iterate… on the result, or the latest drafting
	/// round redrafted its reply.
	[[nodiscard]] auto feedback_changed_since(const local_draft& aDraft, std::string_view aItem) -> bool;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_RESULT_HPP
