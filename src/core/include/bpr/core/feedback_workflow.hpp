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

#include "bpr/core/author_mode.hpp"
#include "bpr/core/feedback_evaluation_record.hpp"
#include "bpr/core/feedback_items.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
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

	// --- Feedback in Author's Workflow checklist --------------------------------

	/// \brief [[BPR-2653]]. Feedback's row of Author's Workflow checklist.
	///
	/// \details The owner, 2026-12-16, of Author's Tour and Feedback drawer
	/// tabs: "I'm not sure that the tour drawer tab or feedback drawer tab
	/// justify their existence anymore. Both could just be opened from a
	/// button in workflow I think." The Feedback tab held a summary (the
	/// stage, the counts, the branch's standing when it is a recovery task)
	/// and Open Feedback Report. This row holds the same in one line, and
	/// the report's own head says all of it in full.
	struct feedback_workflow_row
	{
		/// The row exists: the draft is on GitHub, so its report is offered.
		bool Shown = false;
		/// The pull request's feedback was read for this draft. Until then
		/// the row says so and counts nothing.
		bool Read = false;
		/// GitHub gave that read the review conversations.
		bool           Conversations = false;
		feedback_stage Stage         = feedback_stage::feedback;
		/// The items to answer, and how many of them have no disposition.
		std::size_t ToAnswer  = 0U;
		std::size_t Undecided = 0U;
		/// The worktree's branch and the pull request's must be brought
		/// together before anything is answered (`feedback_head::recovery`).
		bool Recovery = false;

		auto operator==(const feedback_workflow_row&) const -> bool = default;
	};

	/// \brief Decides the row.
	/// \param aOffered Feedback's report is offered: a draft on GitHub.
	/// \param aList The items as read for this draft; null until they are.
	/// \param aStage Where Feedback stands (`decide_feedback_stage`).
	/// \param aRecovery The branch's standing is a recovery task.
	[[nodiscard]] auto decide_feedback_workflow_row(bool aOffered, const feedback_list* aList, feedback_stage aStage, bool aRecovery) -> feedback_workflow_row;

	/// \brief What the row says, in one line: "Not read yet", "Nothing to
	/// answer", "The feedback, 4 to answer", "The proposal, 4 to answer, 3
	/// undecided", "Changes and replies, 4 to answer, all decided",
	/// "Published". Empty for a row not shown. What is undecided is said
	/// except at the first stage with nothing decided, where what is to
	/// answer already says it.
	[[nodiscard]] auto feedback_row_words(const feedback_workflow_row& aRow) -> std::string;

	/// \brief The checklist row's ID, and its one button's name.
	inline constexpr std::string_view feedback_checklist_row_id  = "feedback";
	inline constexpr std::string_view open_feedback_report_words = "Open Feedback Report";

	/// \brief `aChecklist` with Feedback's row at the head of what is on
	/// GitHub, before the update and the push that send what answering it
	/// makes (last, where the checklist has no such rows); the checklist as
	/// it was when the row is not shown.
	/// \details The row is the author's own and never required: it changes
	/// neither the checks not met nor whether the handoff is ready. Its mark
	/// is stopped for a recovery task, not yet run while items wait at the
	/// first stage or nothing was read, under way at the proposal and at
	/// changes and replies, and seen done once the response is published or
	/// the read found nothing to answer.
	[[nodiscard]] auto with_feedback_row(author_checklist aChecklist, const feedback_workflow_row& aFeedback) -> author_checklist;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_WORKFLOW_HPP
