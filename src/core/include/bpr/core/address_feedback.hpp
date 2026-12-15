#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_ADDRESS_FEEDBACK_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_ADDRESS_FEEDBACK_HPP

/// \file
/// \brief RFC-BPR-0122 ([[BPR-2105]]). Address feedback: where it is offered,
/// what pressing it does, and how the author's worktree stands to the pull
/// request it answers.
///
/// \details This policy decides the entry into Feedback. The stage and
/// whether to start evaluation are decided separately in feedback_workflow.
/// Address feedback is offered on a Returned row of Home and on
/// the header of a pull request the signed-in account authored when the same
/// facts make it Returned. Pressing it opens the associated local draft on
/// Feedback, or asks for the worktree to associate one with
/// (`decide_worktree_choice` judges it). A local head equal to the pull
/// request's or ahead of it is accepted and labelled; one behind or diverged
/// is a recovery task naming both commits. Nothing here reads a file, runs
/// Git or moves a branch.

#include "bpr/core/author_mode.hpp"
#include "bpr/core/author_worktree.hpp"
#include "bpr/core/git_objects.hpp"
#include "bpr/core/local_changes.hpp"
#include "bpr/core/review_queue_attention.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace bpr::core {
	/// \brief [[BPR-2113]] A complete, current response hands the next
	/// move to the requesting reviewers, even while their verdict stands.
	[[nodiscard]] auto waiting_after_response(const queue_waiting_facts& aFacts) noexcept -> bool;

	/// \brief [[RFC-BPR-0098]]. The facts that make an authored pull request
	/// Returned: a change request still needs a response, or at least one
	/// unresolved review conversation's latest comment is not the author's.
	/// `next_move_for` decides Returned by exactly this.
	[[nodiscard]] auto pull_request_returned(const queue_waiting_facts& aFacts) noexcept -> bool;

	/// \brief One review conversation, as much as Returned needs of it.
	struct review_conversation_tail
	{
		bool Resolved = false;
		/// The login of its latest comment's author; empty when unknown.
		std::string_view LatestAuthor;
	};

	/// \brief How many unresolved conversations wait on `aViewer`: their
	/// latest comment is someone else's. A conversation whose latest author is
	/// unknown is not counted.
	[[nodiscard]] auto conversations_awaiting(std::span<const review_conversation_tail> aConversations, std::string_view aViewer) noexcept -> std::uint32_t;

	/// \brief Whether a Home row offers Address feedback: the viewer authored
	/// it, its next move is Returned, and it is not ignored.
	[[nodiscard]] auto address_feedback_offered(const queue_item& aItem) noexcept -> bool;

	/// \brief Whether a pull request's header offers Address feedback: the
	/// window shows the viewer's own open pull request (`author_case_of`, a
	/// draft or not) and its facts make it Returned. A local draft not yet on
	/// GitHub has nothing to answer.
	[[nodiscard]] auto address_feedback_offered(std::optional<author_case> aCase, const queue_waiting_facts& aFacts) noexcept -> bool;

	/// \brief What pressing Address feedback does.
	enum class address_feedback_step : std::uint8_t {
		/// The pull request's head is not read yet: wait for it, ask nothing.
		wait,
		/// Open the associated local draft, in Author, on Feedback.
		open_feedback,
		/// Open Author on its Workflow tab, where the worktree row and This
		/// update ask for the worktree. No folder chooser opens by itself
		/// ([[BPR-2632]]); a folder the author then gives is judged, and an
		/// accepted one opens on Feedback.
		ask_for_worktree,
	};
	[[nodiscard]] auto stable_name(address_feedback_step aStep) noexcept -> std::string_view;

	/// \brief The step for a press: an associated draft opens; otherwise
	/// Author asks for a worktree once the pull request's head is read.
	[[nodiscard]] auto decide_address_feedback(bool aPullRequestRead, bool aAssociated) noexcept -> address_feedback_step;

	/// \brief How the author's worktree stands to the pull request it answers.
	enum class feedback_head_state : std::uint8_t {
		/// Not read yet: nothing is claimed.
		unobserved,
		/// At the pull request's head: accepted.
		same,
		/// The pull request's head and commits after it: accepted.
		ahead,
		/// The pull request has commits the branch lacks: a recovery task.
		behind,
		/// Each has commits the other lacks: a recovery task.
		diverged,
		/// The pull request's head is not among the worktree's objects: a
		/// recovery task, since it may have commits the branch lacks.
		head_missing,
	};
	[[nodiscard]] auto stable_name(feedback_head_state aState) noexcept -> std::string_view;

	/// \brief The head state with both commits, for its label or its task.
	struct feedback_head
	{
		feedback_head_state           State = feedback_head_state::unobserved;
		std::optional<git_commit_oid> Local;
		std::optional<git_commit_oid> PullRequest;
		/// Commits on the branch the pull request lacks, and the reverse, when counted.
		std::uint32_t Ahead  = 0U;
		std::uint32_t Behind = 0U;

		/// Equal or ahead: the worktree answers the pull request as it is.
		[[nodiscard]] auto accepted() const noexcept -> bool { return State == feedback_head_state::same || State == feedback_head_state::ahead; }
		/// Behind, diverged or missing the head: the author brings them
		/// together; BetterPullReview moves no branch and fetches nothing.
		[[nodiscard]] auto recovery() const noexcept -> bool
		{
			return State == feedback_head_state::behind || State == feedback_head_state::diverged || State == feedback_head_state::head_missing;
		}
		auto operator<=>(const feedback_head&) const = default;
	};

	/// \brief The state from a relation the core already decided (a chosen
	/// worktree's verdict): `unknown` is a head the worktree lacks.
	[[nodiscard]] auto feedback_head_of(head_relation aRelation, const std::optional<git_commit_oid>& aLocal, const std::optional<git_commit_oid>& aPullRequest) noexcept
		-> feedback_head;

	/// \brief The state from the associated draft's worktree as read now:
	/// its head against the pull request's branch on GitHub, by the counts
	/// the host read. Unobserved until GitHub's tip and the head are both read.
	[[nodiscard]] auto feedback_head_of(const local_worktree_status& aStatus, const local_hosted_branch& aHosted) noexcept -> feedback_head;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_ADDRESS_FEEDBACK_HPP
