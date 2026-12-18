#include "bpr/core/feedback_implement.hpp"

#include "bpr/core/feedback_evaluation.hpp"
#include "bpr/core/feedback_fix.hpp"
#include "bpr/core/feedback_replies.hpp"
#include "bpr/core/feedback_report.hpp"

namespace bpr::core {
	namespace {
		/// "1 item" or "3 items".
		[[nodiscard]] auto items(const std::size_t aCount) -> std::string { return aCount == 1U ? std::string{ "1 item" } : std::to_string(aCount) + " items"; }

		[[nodiscard]] auto held_fix_words(const std::string& aReason) -> std::string
		{
			return aReason.empty() ? std::string{ "Implement cannot start its fix run yet." } : "Implement cannot start its fix run yet. " + aReason;
		}
	} // namespace

	auto stable_name(const feedback_implement_block aBlock) noexcept -> std::string_view
	{
		switch (aBlock) {
		case feedback_implement_block::none:            return "none";
		case feedback_implement_block::undecided:       return "undecided";
		case feedback_implement_block::nothing_left:    return "nothing_left";
		case feedback_implement_block::asking:          return "asking";
		case feedback_implement_block::fix_not_offered: return "fix_not_offered";
		case feedback_implement_block::recovery:        return "recovery";
		case feedback_implement_block::run_blocked:     return "run_blocked";
		case feedback_implement_block::no_reply_agent:  return "no_reply_agent";
		}
		return "none";
	}

	auto stable_name(const feedback_implement_action aAction) noexcept -> std::string_view
	{
		switch (aAction) {
		case feedback_implement_action::none:             return "none";
		case feedback_implement_action::show_items:       return "show_items";
		case feedback_implement_action::fetch_and_update: return "fetch_and_update";
		}
		return "none";
	}

	auto decide_feedback_implement(const feedback_list& aList, const std::optional<feedback_evaluation>& aEvaluation, const std::span<const std::string> aAnswered,
								   const feedback_implement_facts& aFacts) -> feedback_implement
	{
		auto       out      = feedback_implement{ };
		const auto accepted = with_proposals_accepted(aEvaluation, aList);
		out.Accepts         = accept_all_candidates(aEvaluation, aList);
		out.Fixes           = feedback_fix_candidates(accepted);
		out.Replies         = feedback_reply_candidates(accepted, aAnswered);
		const auto block    = [&out](const feedback_implement_block aBlock, std::string aWhy, const feedback_implement_action aAction = feedback_implement_action::none) {
			out.Block  = aBlock;
			out.Why    = std::move(aWhy);
			out.Action = aAction;
			return out;
		};
		if (out.Accepts.empty() && out.Fixes.empty() && out.Replies.empty()) {
			out.Blocking = undecided_feedback_items(accepted);
			if (out.Blocking.empty()) {
				return block(feedback_implement_block::nothing_left, "Nothing is left to implement: every item is decided and has its reply.");
			}
			const auto one = out.Blocking.size() == 1U;
			return block(feedback_implement_block::undecided,
						 "Nothing to implement yet: " + items(out.Blocking.size()) + (one ? " has" : " have") + " no disposition. Choose Fix, Reply only or another answer on "
							 + (one ? "it" : "each") + ", in its top right corner.",
						 feedback_implement_action::show_items);
		}
		if (aFacts.Asking) {
			return block(feedback_implement_block::asking, "Implement is available once the agent finishes what it is doing in this draft.");
		}
		if (out.Fixes.empty()) {
			if (!aFacts.RepliesReady) {
				return block(feedback_implement_block::no_reply_agent, "Nothing is to fix, so Implement drafts the replies, and no agent is set up for that. Choose an agent in the status bar.");
			}
			return out;
		}
		if (!aFacts.FixOffered) {
			return block(feedback_implement_block::fix_not_offered, "Implement needs an agent that can change your worktree, and none is offered here. Fix each item yourself.");
		}
		if (aFacts.Recovery.BlocksRun) {
			return block(feedback_implement_block::recovery, held_fix_words(feedback_recovery_words(aFacts.Recovery)),
						 aFacts.Recovery.Step == feedback_recovery_step::fetch_and_update ? feedback_implement_action::fetch_and_update : feedback_implement_action::none);
		}
		if (!aFacts.RunAvailable) {
			return block(feedback_implement_block::run_blocked, held_fix_words(aFacts.RunWhy));
		}
		return out;
	}

	auto feedback_implement_press_words(const feedback_implement& aImplement) -> std::string
	{
		if (!aImplement.enabled()) {
			return { };
		}
		const auto lead = aImplement.Accepts.empty() ? std::string{ "Have the agent " } : std::string{ "Take every proposal as shown and have the agent " };
		if (!aImplement.Fixes.empty()) {
			return lead + "fix the " + items(aImplement.Fixes.size()) + " to fix in your worktree. It makes no commit and sends nothing.";
		}
		if (aImplement.Replies.empty()) {
			return "Take every proposal as shown. Nothing is proposed to fix.";
		}
		return lead + "draft a reply for " + (aImplement.Replies.size() == 1U ? std::string{ "the 1 item" } : "each of the " + items(aImplement.Replies.size()))
			+ " decided. Nothing is to fix, and nothing is sent.";
	}

	auto feedback_implement_action_words(const feedback_implement& aImplement) -> std::string
	{
		switch (aImplement.Action) {
		case feedback_implement_action::none:             return { };
		case feedback_implement_action::show_items:       return aImplement.Blocking.size() == 1U ? "Go to it" : "Go to the first";
		case feedback_implement_action::fetch_and_update: return "Fetch and Update";
		}
		return { };
	}
} // namespace bpr::core
