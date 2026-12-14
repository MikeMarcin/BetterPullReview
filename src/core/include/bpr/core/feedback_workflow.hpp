#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_WORKFLOW_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_WORKFLOW_HPP

/// \file
/// \brief RFC-BPR-0145 ([[BPR-2571]]). Addressing feedback as three decisions:
/// the stage the Feedback area stands at, what pressing Address feedback
/// does there, and the workflow's name.
///
/// \details The stage is decided from what exists (an evaluation current for
/// an item, changes not pushed, draft replies not sent, a response published),
/// never kept as a mode: the same facts give the same stage. Nothing here
/// starts a run, reads a file or talks to GitHub.

#include "bpr/core/feedback_evaluation_record.hpp"
#include "bpr/core/feedback_items.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace bpr::core {
	/// \brief The workflow's four stages, in order.
	enum class feedback_stage : std::uint8_t {
		/// The items, before anything is proposed: Address feedback.
		feedback,
		/// The agent's proposal: Implement and Iterate….
		proposal,
		/// What was done, waiting to be published: Push and post replies and Iterate….
		changes_and_replies,
		/// What reached GitHub: no decision left.
		published,
	};
	[[nodiscard]] auto stable_name(feedback_stage aStage) noexcept -> std::string_view;
	/// \brief The stage's name as the strip shows it.
	[[nodiscard]] auto stage_words(feedback_stage aStage) noexcept -> std::string_view;

	/// \brief What exists, as the host and the draft know it.
	struct feedback_stage_facts
	{
		/// The draft's evaluation is current for at least one listed item.
		bool Evaluated = false;
		/// The worktree's branch has commits GitHub does not.
		bool Unpushed = false;
		/// A fix run says it changed something for a listed item
		/// (`fix_reported`): changes in the worktree, not yet committed.
		bool Fixed = false;
		/// [[BPR-2574]] Files can also be committed without a change run.
		bool ManualChanges = false;
		/// Draft replies on the pull request not yet sent.
		std::size_t UnsentReplies = 0U;
		/// The last response was published and nothing new has come since.
		bool Published                                      = false;
		auto operator<=>(const feedback_stage_facts&) const = default;
	};
	/// \brief Changes or replies waiting to be published come first; then a
	/// current proposal; then a published response; otherwise the items.
	[[nodiscard]] auto decide_feedback_stage(const feedback_stage_facts& aFacts) noexcept -> feedback_stage;

	/// \brief [[BPR-2607]]. The draft's fix report says a run changed
	/// something for an item still listed. Feedback then stands at Changes
	/// and replies without waiting for a reply to be drafted or a commit to be
	/// made. An item that leaves the list (answered, resolved, a check that
	/// passes) takes its report's claim with it.
	[[nodiscard]] auto fix_reported(const std::optional<feedback_fix_record>& aFix, const feedback_list& aList) -> bool;
	/// \brief An evaluation is current when it was made for the latest comment
	/// of at least one listed item. Items that came since show as not yet
	/// evaluated, and the next round covers them.
	[[nodiscard]] auto evaluation_current(const std::optional<feedback_evaluation>& aEvaluation, const feedback_list& aList) -> bool;

	/// \brief What one press of Address feedback does.
	enum class feedback_press : std::uint8_t {
		/// Opens the workflow at its stage; starts nothing.
		open,
		/// Opens it and starts Evaluate feedback.
		evaluate,
	};
	[[nodiscard]] auto stable_name(feedback_press aPress) noexcept -> std::string_view;
	/// \brief AC01. Evaluate feedback starts only at the first stage, with no
	/// current evaluation, an agent set up, items to evaluate and Without an
	/// agent not chosen. A prepared evaluation is current, so it only opens.
	[[nodiscard]] auto decide_feedback_press(feedback_stage aStage, bool aCurrent, bool aAgentReady, bool aItems, bool aWithoutAgent) noexcept -> feedback_press;

	/// \brief AC10. Only failed required checks and no conversation or review:
	/// the workflow is offered as Fix the failure.
	[[nodiscard]] auto fix_the_failure(const feedback_list& aList) noexcept -> bool;
	/// \brief The first decision's name: Fix the failure or Address feedback.
	[[nodiscard]] auto feedback_workflow_words(const feedback_list& aList) noexcept -> std::string_view;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_WORKFLOW_HPP
