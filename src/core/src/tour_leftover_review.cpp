#include "bpr/core/tour_leftover_review.hpp"

#include <algorithm>

namespace bpr::core {
	namespace {
		constexpr std::size_t excerpt_bytes = 72U;

		[[nodiscard]] auto comments_of(const std::uint32_t aCount) -> std::string
		{
			return aCount == 1U ? std::string{ "1 comment" } : std::to_string(aCount) + " comments";
		}

		/// "its 3 comments", "its 1 comment and its summary", "its summary";
		/// empty for a review that holds nothing or whose comments are unread.
		[[nodiscard]] auto its_contents(const leftover_review& aReview) -> std::string
		{
			if (!aReview.Comments) {
				return { };
			}
			if (*aReview.Comments == 0U) {
				return aReview.Summary ? std::string{ "its summary" } : std::string{ };
			}
			return "its " + comments_of(*aReview.Comments) + (aReview.Summary ? " and its summary" : "");
		}

		[[nodiscard]] auto empty(const leftover_review& aReview) noexcept -> bool
		{
			return aReview.Comments && *aReview.Comments == 0U && !aReview.Summary;
		}

		/// What the review holds, as a sentence.
		[[nodiscard]] auto holds(const leftover_review& aReview) -> std::string
		{
			if (!aReview.Comments) {
				return aReview.Summary ? "It holds a summary, and may hold comments, that only you can see." : "It may hold comments that only you can see.";
			}
			if (*aReview.Comments == 0U) {
				return aReview.Summary ? "It holds a summary that only you can see, and no comments." : "It is empty: no comments and no summary.";
			}
			return "It holds " + comments_of(*aReview.Comments) + (aReview.Summary ? " and a summary" : "") + " that only you can see.";
		}

		/// What the last attempt did, when it left the review pending.
		[[nodiscard]] auto said_of(const leftover_review_attempt& aAttempt) -> std::string
		{
			const auto submit = aAttempt.Choice == leftover_review_choice::submit;
			switch (aAttempt.Outcome) {
			case leftover_review_outcome::changed:
				return "Your unsent review changed on GitHub after you chose, so nothing was done to it. Check what it holds now and choose again.";
			case leftover_review_outcome::refused:
				return submit ? "GitHub refused to submit your review. It is still unsent." : "GitHub refused to discard your review. It is still there.";
			case leftover_review_outcome::unknown:
				return std::string{ "GitHub's answer was lost, so it is not known whether your review was " } + (submit ? "submitted" : "discarded") + ". Choosing again is safe: nothing is done twice.";
			case leftover_review_outcome::unavailable:
				return std::string{ "GitHub could not be reached, so your review was not " } + (submit ? "submitted" : "discarded") + ".";
			case leftover_review_outcome::stopped:
				return std::string{ "Stopped before your review was " } + (submit ? "submitted" : "discarded") + ". It is still unsent.";
			case leftover_review_outcome::submitted:
			case leftover_review_outcome::discarded:
			case leftover_review_outcome::gone:
				break;
			}
			return { };
		}
	}

	auto leftover_review_excerpt(const std::string_view aBody) -> std::string
	{
		constexpr std::string_view space = " \t\r\n";
		auto                       from  = aBody.find_first_not_of(space);
		if (from == std::string_view::npos) {
			return { };
		}
		auto line = aBody.substr(from, aBody.find_first_of("\r\n", from) - from);
		line      = line.substr(0U, line.find_last_not_of(space) + 1U);
		if (line.size() <= excerpt_bytes) {
			return std::string{ line };
		}
		// Cut before a UTF-8 continuation byte, never inside a character.
		auto cut = excerpt_bytes;
		while (cut > 0U && (static_cast<unsigned char>(line[cut]) & 0xC0U) == 0x80U) {
			--cut;
		}
		auto result = std::string{ line.substr(0U, cut) };
		result.erase(result.find_last_not_of(space) + 1U);
		return result + "\xE2\x80\xA6";
	}

	auto decide_leftover_review(const leftover_review& aReview, const std::optional<leftover_review_attempt> aLast) -> leftover_review_notice
	{
		auto       result = leftover_review_notice{ .OnGitHub = "Nothing of the tour was sent. Your tour draft is kept." };
		const auto bare   = empty(aReview);
		result.Title      = bare ? "Discard your empty unsent review to publish this tour" : "Submit or discard your unsent review to publish this tour";
		if (aLast) {
			if (auto said = said_of(*aLast); !said.empty()) {
				result.Why = std::move(said) + " ";
			}
		}
		result.Why += "You started a review of this pull request on GitHub and have not sent it. " + holds(aReview) + " GitHub keeps one unsent review per person on a pull request, and a tour is published as a review.";
		if (bare) {
			result.Choices = "GitHub does not take an empty review, so it cannot be submitted. Discard removes it, and the tour is published straight after.";
			result.Offers  = { leftover_review_offer::discard, leftover_review_offer::open_on_github };
			return result;
		}
		const auto posted = !aReview.Comments ? std::string{ "what it holds" } : its_contents(aReview);
		const auto them   = aReview.Comments && *aReview.Comments + (aReview.Summary ? 1U : 0U) == 1U ? "it" : "them";
		result.Choices    = "Submit posts " + posted + " for everyone to see, as a comment review with no approval and no request for changes. Discard deletes " + (aReview.Comments ? them : "it") + ". Either way the tour is published straight after.";
		result.Offers     = { leftover_review_offer::submit, leftover_review_offer::discard, leftover_review_offer::open_on_github };
		return result;
	}

	auto leftover_review_offer_label(const leftover_review_offer aOffer) -> std::string
	{
		switch (aOffer) {
		case leftover_review_offer::submit:         return "Submit review and publish";
		case leftover_review_offer::discard:        return "Discard review and publish\xE2\x80\xA6";
		case leftover_review_offer::open_on_github: return "Open my review on GitHub";
		}
		return { };
	}

	auto plan_leftover_discard_question(const leftover_review& aReview) -> leftover_review_question
	{
		auto       result   = leftover_review_question{ .Confirm = "Discard review and publish" };
		const auto contents = its_contents(aReview);
		if (empty(aReview)) {
			result.Question = "Discard your empty unsent review?";
			result.Detail   = "Nothing is lost: it holds no comments and no summary. The tour is published straight after.";
			return result;
		}
		result.Question = !aReview.Comments ? "Discard your unsent review and everything in it?" : "Discard your unsent review and " + contents + "?";
		for (std::size_t i = 0U; i < std::min(aReview.Excerpts.size(), maximum_leftover_review_excerpts); ++i) {
			if (!aReview.Excerpts[i].empty()) {
				result.Lost.push_back("\xE2\x80\x9C" + aReview.Excerpts[i] + "\xE2\x80\x9D");
			}
		}
		if (aReview.Comments && !result.Lost.empty() && *aReview.Comments > result.Lost.size()) {
			const auto more = *aReview.Comments - static_cast<std::uint32_t>(result.Lost.size());
			result.Lost.push_back("and " + std::to_string(more) + " more");
		}
		const auto single = aReview.Comments && *aReview.Comments + (aReview.Summary ? 1U : 0U) == 1U;
		result.Detail     = !aReview.Comments ? std::string{ "Any comments in it are deleted from GitHub. Nobody else has seen them." }
											  : std::string{ single ? "It is" : "They are" } + " deleted from GitHub. Nobody else has seen " + (single ? "it" : "them") + ".";
		result.Detail += " The tour is published straight after. This cannot be undone.";
		return result;
	}

	auto leftover_review_working(const leftover_review_choice aChoice) -> leftover_review_progress
	{
		return { .Title  = aChoice == leftover_review_choice::submit ? "Submitting your unsent review\xE2\x80\xA6" : "Discarding your unsent review\xE2\x80\xA6",
				 .Status = "The tour is published straight after." };
	}

	auto decide_leftover_outcome(const leftover_review_attempt aAttempt, const leftover_publication aPublication) -> leftover_review_step
	{
		auto done = std::string{ };
		switch (aAttempt.Outcome) {
		case leftover_review_outcome::submitted: done = "Your review is submitted."; break;
		case leftover_review_outcome::discarded: done = "Your unsent review is discarded."; break;
		case leftover_review_outcome::gone:      done = "Your unsent review is no longer on GitHub."; break;
		case leftover_review_outcome::changed:
		case leftover_review_outcome::refused:
		case leftover_review_outcome::unknown:
		case leftover_review_outcome::unavailable:
		case leftover_review_outcome::stopped:
			return { .Publish = false, .Status = said_of(aAttempt) };
		}
		switch (aPublication) {
		case leftover_publication::current: return { .Publish = true, .Status = done + " Publishing the tour." };
		case leftover_publication::changed: return { .Publish = false, .Status = done + " The tour changed meanwhile: preview it again to publish." };
		case leftover_publication::stopped: break;
		}
		return { .Publish = false, .Status = done + " You stopped before the tour was sent: preview it again to publish." };
	}
}
