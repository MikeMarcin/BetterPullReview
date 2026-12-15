#include "bpr/core/address_feedback.hpp"

#include "bpr/core/review_role.hpp"

namespace bpr::core {
	auto waiting_after_response(const queue_waiting_facts& aFacts) noexcept -> bool
	{
		if (!changes_requested(aFacts) || !aFacts.ReviewsKnown || aFacts.ReviewsStale || aFacts.AssessmentStale || aFacts.RequestsStale || aFacts.ConversationsStale
			|| aFacts.MoreConversations || aFacts.AwaitingReply != 0U || aFacts.LatestReviews.size() > maximum_queue_reviewer_states) {
			return false;
		}
		bool requested = false;
		for (const auto& reviewer : aFacts.LatestReviews) {
			if (reviewer.State == my_review_verdict::changes_requested) {
				if (!reviewer.AskedAgain || reviewer.Login.empty()) {
					return false;
				}
				requested = true;
			}
		}
		return requested;
	}
	auto pull_request_returned(const queue_waiting_facts& aFacts) noexcept -> bool
	{
		// Unread conversations count only when they were read.
		return (changes_requested(aFacts) && !waiting_after_response(aFacts)) || aFacts.AwaitingReply.value_or(0U) > 0U;
	}

	auto conversations_awaiting(const std::span<const review_conversation_tail> aConversations, const std::string_view aViewer) noexcept -> std::uint32_t
	{
		auto count = std::uint32_t{ 0U };
		for (const auto& conversation : aConversations) {
			if (!conversation.Resolved && !conversation.LatestAuthor.empty() && !aViewer.empty() && !same_login(conversation.LatestAuthor, aViewer)) {
				++count;
			}
		}
		return count;
	}

	auto address_feedback_offered(const queue_item& aItem) noexcept -> bool
	{
		return !aItem.Ignored && next_move_for(aItem) == std::optional{ authored_next_move::returned };
	}

	auto address_feedback_offered(const std::optional<author_case> aCase, const queue_waiting_facts& aFacts) noexcept -> bool
	{
		const auto onGithub = aCase == std::optional{ author_case::draft_pull_request } || aCase == std::optional{ author_case::open_pull_request };
		return onGithub && pull_request_returned(aFacts);
	}

	auto stable_name(const address_feedback_step aStep) noexcept -> std::string_view
	{
		switch (aStep) {
		case address_feedback_step::wait:             return "wait";
		case address_feedback_step::open_feedback:    return "open_feedback";
		case address_feedback_step::ask_for_worktree: return "ask_for_worktree";
		}
		return "wait";
	}

	auto decide_address_feedback(const bool aPullRequestRead, const bool aAssociated) noexcept -> address_feedback_step
	{
		if (aAssociated) {
			return address_feedback_step::open_feedback;
		}
		return aPullRequestRead ? address_feedback_step::ask_for_worktree : address_feedback_step::wait;
	}

	auto stable_name(const feedback_head_state aState) noexcept -> std::string_view
	{
		switch (aState) {
		case feedback_head_state::unobserved:   return "unobserved";
		case feedback_head_state::same:         return "same";
		case feedback_head_state::ahead:        return "ahead";
		case feedback_head_state::behind:       return "behind";
		case feedback_head_state::diverged:     return "diverged";
		case feedback_head_state::head_missing: return "head_missing";
		}
		return "unobserved";
	}

	auto feedback_head_of(const head_relation aRelation, const std::optional<git_commit_oid>& aLocal, const std::optional<git_commit_oid>& aPullRequest) noexcept -> feedback_head
	{
		auto head        = feedback_head{ };
		head.Local       = aLocal;
		head.PullRequest = aPullRequest;
		if (!aLocal || !aPullRequest) {
			return head;
		}
		switch (aRelation) {
		case head_relation::same:     head.State = feedback_head_state::same; break;
		case head_relation::ahead:    head.State = feedback_head_state::ahead; break;
		case head_relation::behind:   head.State = feedback_head_state::behind; break;
		case head_relation::diverged: head.State = feedback_head_state::diverged; break;
		case head_relation::unknown:  head.State = feedback_head_state::head_missing; break;
		}
		return head;
	}

	auto feedback_head_of(const local_worktree_status& aStatus, const local_hosted_branch& aHosted) noexcept -> feedback_head
	{
		if (!aHosted.Observed || !aHosted.Tip || !aStatus.Head) {
			auto head        = feedback_head{ };
			head.Local       = aStatus.Head;
			head.PullRequest = aHosted.Tip;
			return head;
		}
		if (!aHosted.TipKnown) {
			return feedback_head_of(head_relation::unknown, aStatus.Head, aHosted.Tip);
		}
		auto head   = feedback_head_of(relate_counts(aHosted.Ahead, aHosted.Behind), aStatus.Head, aHosted.Tip);
		head.Ahead  = aHosted.Ahead;
		head.Behind = aHosted.Behind;
		return head;
	}
} // namespace bpr::core
