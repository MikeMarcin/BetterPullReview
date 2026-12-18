#ifndef BPR_CORE_TOUR_LEFTOVER_REVIEW_HPP
#define BPR_CORE_TOUR_LEFTOVER_REVIEW_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief [[BPR-2680]]. A review of the account's own, left unsent on GitHub,
/// that keeps a tour from being published: what is said of it, what is
/// offered, what Discard asks first and what follows each answer.
/// \details GitHub keeps one pending review per person on a pull request, and
/// a tour is published as a review. The owner, 2026-12-18, of the banner that
/// only named it and opened GitHub: "It tells me a problem but not how to fix
/// it." The words here lead with what to do; the host submits or deletes the
/// review and the publication goes on from there.
namespace bpr::core {
	/// \brief The most comments of a leftover review that are quoted.
	inline constexpr std::size_t maximum_leftover_review_excerpts = 3U;

	/// \brief What was read of the leftover review.
	struct leftover_review
	{
		/// How many comments it holds; none when they could not be read.
		std::optional<std::uint32_t> Comments;
		/// Whether a summary is written in it.
		bool Summary = false;
		/// Its first comments, each as `leftover_review_excerpt` gives it, at
		/// most `maximum_leftover_review_excerpts`.
		std::vector<std::string> Excerpts;
		auto                     operator==(const leftover_review&) const -> bool = default;
	};

	/// \brief One comment in a line: its first line with text, at most 72
	/// bytes, cut at a character with an ellipsis. Empty for a blank comment.
	[[nodiscard]] auto leftover_review_excerpt(std::string_view aBody) -> std::string;

	/// \brief What the author may have done with the leftover review.
	enum class leftover_review_choice : std::uint8_t {
		/// Sent as a comment review: its comments become visible, with no
		/// approval and no request for changes.
		submit,
		/// Deleted, with every comment in it.
		discard,
	};

	/// \brief What the banner offers, in the order drawn; the first is primary.
	enum class leftover_review_offer : std::uint8_t {
		submit,
		discard,
		open_on_github,
	};

	/// \brief How one attempt at a choice ended.
	enum class leftover_review_outcome : std::uint8_t {
		submitted,
		discarded,
		/// It was no longer pending when read: sent or deleted elsewhere.
		gone,
		/// Still pending, but not as it was when the choice was made. Nothing
		/// was sent.
		changed,
		/// GitHub answered the request with a refusal; it is still pending.
		refused,
		/// The request may have reached GitHub and what it did could not be
		/// read.
		unknown,
		/// Nothing was sent: GitHub could not be read, or the account or the
		/// pull request is not the one the choice was made for.
		unavailable,
		/// Nothing was sent: the author stopped it first.
		stopped,
	};

	struct leftover_review_attempt
	{
		leftover_review_choice  Choice                                                   = leftover_review_choice::discard;
		leftover_review_outcome Outcome                                                  = leftover_review_outcome::unavailable;
		auto                    operator==(const leftover_review_attempt&) const -> bool = default;
	};

	/// \brief The banner: what to do, why, what each choice does, and what
	/// stands on GitHub.
	struct leftover_review_notice
	{
		/// What to do: "Submit or discard your unsent review to publish this tour".
		std::string Title;
		/// What the review is and holds, and why it is in the way; after an
		/// attempt that changed nothing, what happened to it first.
		std::string Why;
		/// What each offered choice does, and that the tour publishes next.
		std::string Choices;
		/// "Nothing of the tour was sent. Your tour draft is kept."
		std::string                        OnGitHub;
		std::vector<leftover_review_offer> Offers;
		auto                               operator==(const leftover_review_notice&) const -> bool = default;
	};

	/// \brief The banner for the leftover review `aReview`. Submit is offered
	/// only for a review GitHub takes: one with a comment or a summary, or one
	/// whose comments could not be read. `aLast` is the attempt that left it
	/// pending, when there was one.
	[[nodiscard]] auto decide_leftover_review(const leftover_review& aReview, std::optional<leftover_review_attempt> aLast = std::nullopt) -> leftover_review_notice;

	/// \brief An offer's button: "Submit review and publish",
	/// "Discard review and publish…" (it asks first), "Open my review on
	/// GitHub".
	[[nodiscard]] auto leftover_review_offer_label(leftover_review_offer aOffer) -> std::string;

	/// \brief What Discard asks before anything is deleted.
	struct leftover_review_question
	{
		/// "Discard your unsent review and its 3 comments?"
		std::string Question;
		/// The quoted comments, one a line, and a last line for the rest;
		/// empty when none were read.
		std::vector<std::string> Lost;
		/// What deleting does and what follows, ending "This cannot be undone."
		std::string Detail;
		/// The deleting button: "Discard review and publish".
		std::string Confirm;
		auto        operator==(const leftover_review_question&) const -> bool = default;
	};
	[[nodiscard]] auto plan_leftover_discard_question(const leftover_review& aReview) -> leftover_review_question;

	/// \brief What the waiting panel says while the host carries a choice
	/// out: "Discarding your unsent review…", and under it what follows.
	struct leftover_review_progress
	{
		std::string Title;
		std::string Status;
		auto        operator==(const leftover_review_progress&) const -> bool = default;
	};
	[[nodiscard]] auto leftover_review_working(leftover_review_choice aChoice) -> leftover_review_progress;

	/// \brief What follows an attempt.
	struct leftover_review_step
	{
		/// The previewed publication goes on now, with no further press.
		bool Publish = false;
		/// The status line.
		std::string Status;
		auto        operator==(const leftover_review_step&) const -> bool = default;
	};
	/// \brief Where the previewed publication stands when an attempt ends.
	enum class leftover_publication : std::uint8_t {
		/// The previewed plan is still the tour's.
		current,
		/// The tour changed while the review was dealt with.
		changed,
		/// The author pressed Stop while the review was dealt with.
		stopped,
	};
	/// \brief After `aAttempt`: the publication goes on when the review is out
	/// of the way and the previewed plan is `current`; with the review gone
	/// and the plan changed, or the author having stopped, it asks for a new
	/// preview and sends nothing; otherwise the banner returns.
	[[nodiscard]] auto decide_leftover_outcome(leftover_review_attempt aAttempt, leftover_publication aPublication) -> leftover_review_step;
}

#endif
