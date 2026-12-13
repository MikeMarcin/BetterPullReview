#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_FIX_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_FIX_HPP

/// \file
/// \brief RFC-BPR-0123 ([[BPR-2109]]). Fix accepted items: one change run,
/// under RFC-BPR-0115's grant and fix-run rules, over the feedback items
/// whose disposition is Fix; the agent's report per item; which items it
/// attributes each changed file to, shown as its claim; and Check the fix
/// per item and for every fixed item at once.
///
/// \details The run is briefed as RFC-BPR-0115's fix runs are, with words
/// that are the same whatever the conversations say; the reviewers' words,
/// the plans the evaluation proposed and the author's answers go after them
/// as marked quoted data (AC02). The answer ends with one `bpr-feedback-fix`
/// block, read here: an item the block does not name is "not reported", a
/// file the run changed that no item names is unattributed (AC04). Nothing
/// here starts a run, reads a file or talks to GitHub; nothing here commits,
/// resolves, posts or marks an item Done (AC03, AC08).

#include "bpr/core/feedback_evaluation_record.hpp"
#include "bpr/core/feedback_items.hpp"
#include "bpr/core/local_draft.hpp"
#include "bpr/core/local_draft_change_run.hpp"

#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace bpr::core {
	/// \brief The batch control's name. It starts a change run, so it wears the agent accent.
	inline constexpr std::string_view fix_accepted_words = "Fix accepted items";
	/// \brief An item's own control: the same run, for that item alone.
	inline constexpr std::string_view fix_item_words = "Fix";

	[[nodiscard]] auto stable_name(feedback_fix_outcome aOutcome) noexcept -> std::string_view;
	[[nodiscard]] auto stable_name(feedback_check_claim aClaim) noexcept -> std::string_view;
	[[nodiscard]] auto parse_feedback_check_claim(std::string_view aName) noexcept -> std::optional<feedback_check_claim>;
	/// \brief "Addressed", "Partly addressed", "Not addressed".
	[[nodiscard]] auto check_claim_words(feedback_check_claim aClaim) noexcept -> std::string_view;

	/// \brief Every bound held, items named once in identity order, each a
	/// feedback identity.
	[[nodiscard]] auto valid(const feedback_fix_record& aRecord) -> bool;
	[[nodiscard]] auto encode_feedback_fix(const feedback_fix_record& aRecord) -> std::string;
	[[nodiscard]] auto decode_feedback_fix(std::string_view aText) -> std::optional<feedback_fix_record>;

	/// \brief An answer split at its last block fenced `aFence`: the prose
	/// around it, the block's body, and whether a block was opened and not
	/// closed.
	struct fenced_answer
	{
		std::string                Prose;
		std::optional<std::string> Block;
		bool                       Malformed                               = false;
		auto                       operator<=>(const fenced_answer&) const = default;
	};
	[[nodiscard]] auto split_fenced_answer(std::string_view aAnswer, std::string_view aFence) -> fenced_answer;

	// --- The run ------------------------------------------------------------------------

	/// \brief The items Fix accepted items would fix: each listed item whose
	/// disposition is Fix, in the list's order.
	[[nodiscard]] auto feedback_fix_candidates(const feedback_list& aList) -> std::vector<std::string>;

	/// \brief RFC-BPR-0145 ([[BPR-2571]], [[BPR-2109]]). The list as Implement
	/// takes it: every item with no disposition takes the one its proposal
	/// names, as `accept_feedback_proposals` would; a disposition set by hand
	/// and an item proposed Needs your answer are left as they are.
	[[nodiscard]] auto with_proposals_accepted(const std::optional<feedback_evaluation>& aEvaluation, feedback_list aList) -> feedback_list;

	/// \brief What the fix run is asked: the author's turn as the Changes
	/// session keeps it, the quoted data and the answer's form, and the items.
	struct feedback_fix_brief
	{
		/// The same words whatever the conversations say.
		std::string Question;
		/// The answer's form, then the marked quoted data.
		std::string                      Data;
		std::vector<feedback_asked_item> Asked;
		/// RFC-BPR-0145 ([[BPR-2572]]). Iterate… on the result: my words,
		/// kept with the report, and the files I chose by selecting their
		/// items, which the round may change though I edited them by hand.
		/// None for Implement, Fix accepted items and an item's own Fix.
		std::optional<std::string> Words;
		std::vector<std::string>   Chosen;
		auto                       operator<=>(const feedback_fix_brief&) const = default;
	};
	/// \brief The brief for the items named in `aItems` whose disposition is
	/// Fix, or for every such item when it is empty: the reviewers' words,
	/// the plan the evaluation proposed for each and the author's answers.
	/// None when no item is left. RFC-BPR-0145 ([[BPR-2572]]): an item named
	/// in `aItems` that has no disposition and that I answered goes too.
	[[nodiscard]] auto brief_feedback_fix(const feedback_source& aSource, const feedback_list& aList, const std::optional<feedback_evaluation>& aEvaluation,
										  std::span<const std::string> aItems) -> std::optional<feedback_fix_brief>;

	/// \brief An answer, read: the prose without the block, and one report per
	/// asked item, in identity order (`not_reported` where it said nothing).
	struct feedback_fix_answer
	{
		std::string                    Prose;
		std::vector<feedback_fix_item> Items;
		bool                           Malformed                                     = false;
		auto                           operator<=>(const feedback_fix_answer&) const = default;
	};
	[[nodiscard]] auto read_feedback_fix(std::string_view aAnswer, std::span<const feedback_asked_item> aAsked) -> feedback_fix_answer;

	/// \brief Keep a run's report on the draft: the record's run is one more,
	/// each item reported replaces its earlier report (and its last check),
	/// and items not asked this time keep theirs. `aAfter` is the latest
	/// candidate's ordinal now. Refused as `stale` against another version,
	/// `invalid` past a bound.
	/// RFC-BPR-0145 ([[BPR-2572]]). With `aWords`, the run was Iterate… on the
	/// result: the words are kept as the latest round's, and an item the run
	/// did not report on keeps its earlier report.
	[[nodiscard]] auto record_feedback_fix(const local_draft& aDraft, std::uint64_t aExpectedVersion, std::span<const feedback_fix_item> aItems, std::uint64_t aAfter,
										   std::string_view aAgent, std::string_view aAgentName, std::int64_t aNow, std::optional<std::string_view> aWords = std::nullopt, const feedback_observed_files& aObserved = { })
		-> std::expected<local_draft, draft_refusal>;

	/// \brief Only known differences from the before image belong to a run.
	/// Leave out hand edits the run was told to leave alone.
	[[nodiscard]] auto observed_feedback_files(std::string_view aHead, std::span<const run_change> aChanges, std::span<const std::string> aLeft) -> feedback_observed_files;

	/// \brief A successful Revert withdraws that path across reopen as well.
	[[nodiscard]] auto revert_feedback_file(const local_draft& aDraft, std::string_view aPath, std::int64_t aNow) -> std::optional<local_draft>;

	/// \brief Files the workflow changed on this local tip, across all rounds.
	[[nodiscard]] auto feedback_files_on_head(const std::optional<feedback_fix_record>& aFix, std::string_view aHead) -> std::vector<std::string>;

	/// \brief What the draft's fix report says of one item, or none.
	[[nodiscard]] auto fix_of(const local_draft& aDraft, std::string_view aItem) -> const feedback_fix_item*;

	// --- Attribution (AC04) -------------------------------------------------------------

	/// \brief One changed file of the latest run, with the items the agent
	/// attributes it to; none is the unattributed mark.
	struct feedback_file_attribution
	{
		std::string              Path;
		std::vector<std::string> Items;
		auto                     operator<=>(const feedback_file_attribution&) const = default;
	};
	/// \brief One entry per change, in the changes' order, naming the items of
	/// the record's latest run whose report names that path.
	[[nodiscard]] auto attribute_feedback_fix(std::span<const run_change> aChanges, const std::optional<feedback_fix_record>& aRecord) -> std::vector<feedback_file_attribution>;

	// --- Check the fix ------------------------------------------------------------------

	enum class feedback_check_block : std::uint8_t {
		none,
		/// No item named was reported fixed.
		no_fix,
		/// No candidate after the fix was captured yet: refresh first.
		not_captured,
		/// A question is with the agent.
		asking,
	};
	[[nodiscard]] auto stable_name(feedback_check_block aBlock) noexcept -> std::string_view;
	[[nodiscard]] auto feedback_check_block_words(feedback_check_block aBlock) -> std::string;

	/// \brief The read-only question Check the fix asks on the latest
	/// candidate, which must come after the fix.
	struct feedback_check_question
	{
		std::string              Question;
		std::string              Data;
		std::vector<std::string> Items;
		auto                     operator<=>(const feedback_check_question&) const = default;
	};
	/// \brief For the items named (every item reported changed when empty).
	[[nodiscard]] auto decide_feedback_check(const local_draft& aDraft, const feedback_source& aSource, const feedback_list& aList, std::span<const std::string> aItems, bool aAsking)
		-> std::expected<feedback_check_question, feedback_check_block>;
	/// \brief Whether Check the fix is offered for an item, or for all (empty).
	[[nodiscard]] auto feedback_check_offered(const local_draft& aDraft, std::span<const std::string> aItems) -> feedback_check_block;

	/// \brief One claim read from Check the fix's answer.
	struct feedback_check_answer_item
	{
		std::string          Item;
		feedback_check_claim Claim = feedback_check_claim::addressed;
		std::string          Evidence;
		auto                 operator<=>(const feedback_check_answer_item&) const = default;
	};
	struct feedback_check_answer
	{
		std::string                             Prose;
		std::vector<feedback_check_answer_item> Items;
		auto                                    operator<=>(const feedback_check_answer&) const = default;
	};
	[[nodiscard]] auto read_feedback_check(std::string_view aAnswer, std::span<const std::string> aItems) -> feedback_check_answer;
	/// \brief Keep each claim on its item's report, as the agent's, with the
	/// candidate read. Resolves nothing.
	[[nodiscard]] auto record_feedback_check(const local_draft& aDraft, std::uint64_t aExpectedVersion, std::span<const feedback_check_answer_item> aClaims, std::uint64_t aCandidate,
											 std::int64_t aNow) -> std::expected<local_draft, draft_refusal>;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_FIX_HPP
