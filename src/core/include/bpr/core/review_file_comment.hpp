#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_REVIEW_FILE_COMMENT_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_REVIEW_FILE_COMMENT_HPP

#include "bpr/core/review_submission.hpp"
#include "bpr/core/review_submission_unknown.hpp"
#include "bpr/core/unattachable_comment.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

/// \file
/// \brief [[BPR-2457]]. A comment posted on the file while a review is in
/// progress rides that review, and how a review carrying one is sent and
/// settled.
///
/// The owner, 2026-12-01: "File comments should be allowed to be added to the
/// pending review instead of posted immediately." GitHub's REST review takes
/// line comments only: a comment with `subject_type: file` in it is refused
/// with 422 (BPR-Test #124, [[BPR-1735]]). A pending review takes a file
/// thread through GraphQL `addPullRequestReviewThread` with `subjectType:
/// FILE` and holds it beside the line comments. A review that carries a file
/// comment is therefore sent as a pending review: created with its summary
/// and line comments, each file comment added to it as a file thread, then
/// submitted with its verdict. Only the submit publishes. Until then the
/// pending review is the reviewer's own and nobody else sees it, so an attempt
/// that cannot finish discards it, and a recovery never submits one.
namespace bpr::core {
	/// \brief What GitHub answered the last time a review here carried a file
	/// comment as a file thread. Learned from GitHub's own answer, never from
	/// the host's name or version.
	enum class review_file_thread_capability : std::uint8_t {
		/// Nothing learned: a review may carry one, and GitHub's answer says.
		unknown,
		/// GitHub took a file thread into a pending review and published it.
		supported,
		/// GitHub refused a file thread (an older GitHub Enterprise Server).
		unsupported,
	};

	[[nodiscard]] auto stable_name(review_file_thread_capability aCapability) noexcept -> std::string_view;

	/// \brief Where Post on file sends a comment.
	enum class file_comment_destination : std::uint8_t {
		/// Into the review in progress, as a file comment published with it.
		in_review,
		/// Now, on its own, as RFC-BPR-0022's file comment.
		on_its_own,
	};

	/// \brief Post on file goes into the review while one is in progress
	/// (drafts held for Start a review or Finish your review) and GitHub has
	/// not refused a file thread here; otherwise it posts at once, on its own.
	[[nodiscard]] auto decide_file_comment_destination(bool aReviewInProgress, review_file_thread_capability aCapability) noexcept -> file_comment_destination;

	/// \brief Whether a file comment pending in a review is held out of it:
	/// only once GitHub refused a file thread here. Post on file alone is then
	/// what is offered.
	[[nodiscard]] auto holds_review_file_comment(review_file_thread_capability aCapability) noexcept -> bool;

	/// \brief What a held file comment says and offers: GitHub refused a file
	/// comment in a review here, and Post on file, on its own, is the one
	/// action. `aSide` and `aLine` are the line it links.
	[[nodiscard]] auto decide_held_file_comment(diff_side aSide, std::uint32_t aLine) -> unattachable_comment_decision;

	/// \brief How a review's carried comments are sent.
	enum class review_submission_route : std::uint8_t {
		/// One `POST /pulls/{n}/reviews` with its verdict and line comments
		/// ([[BPR-1345]]): created whole or not at all.
		one_request,
		/// A pending review, a file thread for each file comment, then the
		/// submit with its verdict.
		pending_review,
	};

	[[nodiscard]] auto route_review_submission(std::span<const review_submission_comment> aComments) noexcept -> review_submission_route;

	/// \brief One write of a pending-review submission, in the order it is made.
	enum class pending_review_write_kind : std::uint8_t {
		/// The pending review, with the summary and every line comment.
		create,
		/// One file comment, `Comment` its index in the request's comments.
		add_file_thread,
		/// The pending review submitted with the verdict: the one write that
		/// publishes.
		submit,
	};

	struct pending_review_write
	{
		pending_review_write_kind Kind    = pending_review_write_kind::create;
		std::size_t               Comment = 0U;

		auto operator<=>(const pending_review_write&) const = default;
	};

	/// \brief The writes of a pending-review submission: create, each file
	/// comment in the request's order, submit. Empty for a review sent as
	/// one request.
	[[nodiscard]] auto plan_pending_review(std::span<const review_submission_comment> aComments) -> std::vector<pending_review_write>;

	/// \brief GitHub's answer to adding one file thread to the pending review.
	enum class file_thread_answer : std::uint8_t {
		/// A thread on the file, with the body sent, in the pull request.
		added,
		/// A fully received answer with no thread (GitHub's silent refusal,
		/// BPR-Test #125) or a GraphQL error naming the input.
		refused,
		/// No answer, a server error, or an answer that is not GitHub's.
		unclear,
	};

	/// \brief What the attempt does after a file thread's answer.
	enum class pending_review_next : std::uint8_t {
		/// Go on to the next write.
		proceed,
		/// Discard the pending review; GitHub refuses a file comment in a
		/// review here, which the composition learns and the comment says.
		discard_refused,
		/// Discard the pending review; the outcome of the write is unknown,
		/// and a pending review that may hold a comment twice is never
		/// submitted.
		discard_unclear,
	};

	[[nodiscard]] auto after_file_thread(file_thread_answer aAnswer) noexcept -> pending_review_next;

	/// \brief What reading GitHub's reviews found for an unresolved
	/// pending-review attempt, and the submit's kept answer.
	struct pending_review_reading
	{
		/// One new submitted review of mine holds exactly the request.
		bool Submitted = false;
		/// A new pending review of mine is listed. GitHub keeps one pending
		/// review per reviewer and pull request, and the baseline held none.
		bool Pending = false;
		/// A new submitted review that could be this attempt's is listed,
		/// though it cannot be confirmed.
		bool Candidate = false;
		/// What GitHub answered the submit, kept from before it may leave;
		/// none when the submit never left.
		std::optional<review_submission_post_record> Submit;
		std::int64_t                                 NowUtcMs = 0;

		auto operator<=>(const pending_review_reading&) const = default;
	};

	/// \brief How an unresolved pending-review attempt settles.
	enum class pending_review_settlement : std::uint8_t {
		/// Published: its review is listed, submitted, with every comment.
		published,
		/// Its pending review is listed and the submit cannot have taken
		/// effect: the pending review is discarded, then the attempt is
		/// definitely not published.
		discard_pending,
		/// Nothing of it is listed and the submit cannot have taken effect.
		not_published,
		/// Still unknown: Check status later.
		unknown,
	};

	/// \brief Decides from `aReading`. The submit cannot have taken effect when
	/// it never left, GitHub refused it with 4xx, or it had no definite answer
	/// and `review_submission_settle_delay_ms` has passed
	/// (`definitely_unpublished`). Nothing is ever submitted by a recovery.
	[[nodiscard]] auto settle_pending_review(const pending_review_reading& aReading) noexcept -> pending_review_settlement;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_REVIEW_FILE_COMMENT_HPP
