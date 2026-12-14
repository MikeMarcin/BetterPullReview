#ifndef BPR_CORE_BABYSAT_AUTHOR_PREPARATION_HPP
#define BPR_CORE_BABYSAT_AUTHOR_PREPARATION_HPP

#include "bpr/core/babysitting_preparation.hpp"
#include "bpr/core/local_draft.hpp"

namespace bpr::core {
	struct babysat_feedback_preview
	{
		feedback_evaluation     Evaluation;
		babysat_preparation_run Run;
	};

	/// The Feedback tab shows the newest applicable answer without
	/// recording a local turn or changing the stored draft. Only an
	/// explicit feedback action can commit one of these proposals.
	[[nodiscard]] auto babysat_evaluation(const local_draft& aDraft, std::span<const babysat_preparation_run> aAnswers) -> std::optional<babysat_feedback_preview>;

	/// [[BPR-2563]]. The deadline is measured from the raise, including
	/// time spent waiting for a preparation slot.
	inline constexpr std::int64_t maximum_babysat_raise_wait = 180;

	/// A required check that is being raised now, never a quiet observation.
	[[nodiscard]] auto babysat_check_question(const babysat_pull_request& aPullRequest, const babysat_event& aEvent, std::int64_t aNow)
		-> std::optional<babysat_preparation_request>;

	/// A round that was raised and has since gone quiet. The host verifies
	/// the local draft association before admitting this request.
	[[nodiscard]] auto babysat_round_question(const babysat_pull_request& aPullRequest, std::int64_t aNow)
		-> std::optional<babysat_preparation_request>;

	/// The only part of an answer that can reach a notification. Returns
	/// constant text, never a view into an agent's response.
	[[nodiscard]] auto babysat_check_verdict(std::string_view aAnswer) noexcept -> std::string_view;
} // namespace bpr::core
#endif
