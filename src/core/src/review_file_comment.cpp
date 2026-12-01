#include "bpr/core/review_file_comment.hpp"

#include <algorithm>

namespace bpr::core {
	auto stable_name(const review_file_thread_capability aCapability) noexcept -> std::string_view
	{
		switch (aCapability) {
		case review_file_thread_capability::unknown:     return "unknown";
		case review_file_thread_capability::supported:   return "supported";
		case review_file_thread_capability::unsupported: return "unsupported";
		}
		return "unknown";
	}

	auto decide_file_comment_destination(const bool aReviewInProgress, const review_file_thread_capability aCapability) noexcept -> file_comment_destination
	{
		return aReviewInProgress && aCapability != review_file_thread_capability::unsupported ? file_comment_destination::in_review : file_comment_destination::on_its_own;
	}

	auto holds_review_file_comment(const review_file_thread_capability aCapability) noexcept -> bool
	{
		return aCapability == review_file_thread_capability::unsupported;
	}

	auto decide_held_file_comment(const diff_side aSide, const std::uint32_t aLine) -> unattachable_comment_decision
	{
		return { .Reason = unattachable_reason::file_comment_refused_in_review, .Side = aSide, .Line = aLine, .MoveTo = std::nullopt, .Actions = { unattachable_action::post_as_file_comment } };
	}

	auto route_review_submission(const std::span<const review_submission_comment> aComments) noexcept -> review_submission_route
	{
		return std::ranges::any_of(aComments, &review_submission_comment::FileSubject) ? review_submission_route::pending_review : review_submission_route::one_request;
	}

	auto plan_pending_review(const std::span<const review_submission_comment> aComments) -> std::vector<pending_review_write>
	{
		auto writes = std::vector<pending_review_write>{ };
		if (route_review_submission(aComments) != review_submission_route::pending_review) {
			return writes;
		}
		writes.push_back({ .Kind = pending_review_write_kind::create });
		for (auto index = std::size_t{ 0U }; index < aComments.size(); ++index) {
			if (aComments[index].FileSubject) {
				writes.push_back({ .Kind = pending_review_write_kind::add_file_thread, .Comment = index });
			}
		}
		writes.push_back({ .Kind = pending_review_write_kind::submit });
		return writes;
	}

	auto after_file_thread(const file_thread_answer aAnswer) noexcept -> pending_review_next
	{
		switch (aAnswer) {
		case file_thread_answer::added:   return pending_review_next::proceed;
		case file_thread_answer::refused: return pending_review_next::discard_refused;
		case file_thread_answer::unclear: return pending_review_next::discard_unclear;
		}
		return pending_review_next::discard_unclear;
	}

	auto settle_pending_review(const pending_review_reading& aReading) noexcept -> pending_review_settlement
	{
		if (aReading.Submitted) {
			return pending_review_settlement::published;
		}
		const auto submitIneffective = definitely_unpublished(aReading.Submit, aReading.NowUtcMs);
		if (aReading.Pending) {
			return submitIneffective ? pending_review_settlement::discard_pending : pending_review_settlement::unknown;
		}
		return submitIneffective && !aReading.Candidate ? pending_review_settlement::not_published : pending_review_settlement::unknown;
	}
} // namespace bpr::core
