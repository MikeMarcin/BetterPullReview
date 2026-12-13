#include "bpr/core/feedback_workflow.hpp"

#include "bpr/core/feedback_evaluation.hpp"

#include <algorithm>

namespace bpr::core {
	auto stable_name(const feedback_stage aStage) noexcept -> std::string_view
	{
		switch (aStage) {
		case feedback_stage::feedback:            return "feedback";
		case feedback_stage::proposal:            return "proposal";
		case feedback_stage::changes_and_replies: return "changes_and_replies";
		case feedback_stage::published:           return "published";
		}
		return "feedback";
	}

	auto stage_words(const feedback_stage aStage) noexcept -> std::string_view
	{
		switch (aStage) {
		case feedback_stage::feedback:            return "The feedback";
		case feedback_stage::proposal:            return "The proposal";
		case feedback_stage::changes_and_replies: return "Changes and replies";
		case feedback_stage::published:           return "Published";
		}
		return "The feedback";
	}

	auto decide_feedback_stage(const feedback_stage_facts& aFacts) noexcept -> feedback_stage
	{
		if (aFacts.Unpushed || aFacts.Fixed || aFacts.ManualChanges || aFacts.UnsentReplies != 0U) {
			return feedback_stage::changes_and_replies;
		}
		if (aFacts.Evaluated) {
			return feedback_stage::proposal;
		}
		if (aFacts.Published) {
			return feedback_stage::published;
		}
		return feedback_stage::feedback;
	}

	auto fix_reported(const std::optional<feedback_fix_record>& aFix, const feedback_list& aList) -> bool
	{
		return aFix && std::ranges::any_of(aFix->Items, [&aList](const feedback_fix_item& aItem) {
				   return aItem.Outcome == feedback_fix_outcome::changed && std::ranges::find(aList.Items, aItem.Item, &feedback_item::Id) != aList.Items.end();
			   });
	}

	auto evaluation_current(const std::optional<feedback_evaluation>& aEvaluation, const feedback_list& aList) -> bool
	{
		return aEvaluation && std::ranges::any_of(aList.Items, [&aEvaluation](const feedback_item& aItem) {
				   const auto state = evaluation_of(aEvaluation, aItem);
				   return state.State != feedback_evaluation_state::not_asked && state.Current;
			   });
	}

	auto stable_name(const feedback_press aPress) noexcept -> std::string_view
	{
		switch (aPress) {
		case feedback_press::open:     return "open";
		case feedback_press::evaluate: return "evaluate";
		}
		return "open";
	}

	auto decide_feedback_press(const feedback_stage aStage, const bool aCurrent, const bool aAgentReady, const bool aItems, const bool aWithoutAgent) noexcept -> feedback_press
	{
		return aStage == feedback_stage::feedback && !aCurrent && aAgentReady && aItems && !aWithoutAgent ? feedback_press::evaluate : feedback_press::open;
	}

	auto fix_the_failure(const feedback_list& aList) noexcept -> bool
	{
		return !aList.Items.empty()
			&& std::ranges::all_of(aList.Items, [](const feedback_item& aItem) { return aItem.Kind == feedback_item_kind::failed_check; });
	}

	auto feedback_workflow_words(const feedback_list& aList) noexcept -> std::string_view
	{
		return fix_the_failure(aList) ? "Fix the failure" : "Address feedback";
	}
} // namespace bpr::core
