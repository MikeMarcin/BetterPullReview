#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_REVISIONED_REVIEW_DRAFT_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_REVISIONED_REVIEW_DRAFT_HPP
#include "bpr/core/private_review.hpp"
#include "bpr/core/review_round_trip.hpp"
#include "bpr/core/review_submission.hpp"
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
namespace bpr::core {
	using review_draft_scope_id                                   = strong_id<struct review_draft_scope_id_tag>;
	inline constexpr std::size_t maximum_shared_draft_body_bytes  = 64U * 1024U;
	inline constexpr std::size_t maximum_shared_draft_reply_bytes = 1024U;
	struct revisioned_review_draft
	{
		review_comment_draft                   Draft;
		std::uint64_t                          Revision                                                 = 1;
		review_draft_scope_id                  Scope                                                    = { };
		std::optional<review_composition_link> Composition                                              = { };
		auto                                   operator==(const revisioned_review_draft&) const -> bool = default;
	};
	/// \brief An automatically created placeholder with no accepted user edit or publication.
	[[nodiscard]] auto unused_review_draft(const revisioned_review_draft&) noexcept -> bool;
	struct revisioned_review_draft_command
	{
		review_draft_command       Command;
		std::uint64_t              ExpectedRevision  = 0;
		bool                       ChangeReplyTarget = false;
		std::optional<std::string> ReplyToThread     = { };
		review_draft_scope_id      Scope             = { };
		/// New immutable candidate correlation, required when editing linked prose.
		std::optional<review_composition_link> Composition = { };
		/// [[BPR-1212]]. With an edit, sets the draft's first line to
		/// `StartLine` (none makes it one line) in the same revision as the
		/// body. The anchor, its last line, never moves; a range GitHub would
		/// refuse is a policy refusal (`review_draft_rejection::invalid_range`).
		bool                         ChangeRange = false;
		std::optional<std::uint32_t> StartLine   = { };
		/// [[BPR-1345]]. Sets the draft's pending mark to `Pending` (none
		/// takes it out of the review) in the same revision as the command.
		/// \details With an edit, while the draft is written: Start a review
		/// sets a mark with no submission key, Discard review clears it. With
		/// begin_publish: Add single comment clears it, and a review's Submit
		/// gives the existing mark its submission key, which locks the draft
		/// to that review. With fail_publish: that review, definitely not
		/// published, takes its key off again and the draft stays pending.
		/// Anything else is a policy refusal (`invalid_review_mark`).
		bool                               ChangePending = false;
		std::optional<review_pending_mark> Pending       = { };
		/// [[BPR-2092]]. With an edit, records where the draft was written
		/// (`valid(review_draft_place)`); none forgets it. Anything else is an
		/// invalid command.
		bool                              ChangePlace = false;
		std::optional<review_draft_place> Place       = { };
		/// [[BPR-1732]]. With an edit, Convert's: the draft becomes a file
		/// comment (`review_comment_draft::FileSubject`) and leaves the review
		/// it was pending in, in the same revision as its new words.
		/// \details An invalid command with any other kind, a reply target or
		/// a range change. A policy refusal for a reply or a range
		/// (`invalid_range`) and for a draft a submitted review holds
		/// (`invalid_review_mark`).
		/// [[BPR-2457]]. With `ChangePending` it takes `Pending` as its mark
		/// instead of leaving the review: Post on file while a review is in
		/// progress makes the draft a file comment that review carries.
		bool ToFileSubject = false;
		/// [[BPR-2573]]. With an edit, holds the reply back (`HeldBack`) or
		/// lets it go with the rest, in the same revision as its words.
		/// \details An invalid command with any other kind or a reply target
		/// change, and for a draft that answers no thread.
		bool ChangeHeldBack = false;
		bool HeldBack       = false;
	};

	/// \brief [[BPR-1732]]. Whether a draft may be a file comment: a new
	/// comment on one line. [[BPR-2457]]: it may be pending in a review,
	/// which then carries it as a file comment.
	[[nodiscard]] constexpr auto valid_file_subject(const review_comment_draft& aDraft) noexcept -> bool
	{
		return !aDraft.FileSubject || (!aDraft.ReplyToThread && !aDraft.StartLine && !thread_bound_anchor(aDraft.Anchor));
	}
	/// \brief [[BPR-2573]]. Whether a draft may be held back: only a reply is.
	[[nodiscard]] constexpr auto valid_held_back(const review_comment_draft& aDraft) noexcept -> bool
	{
		return !aDraft.HeldBack || aDraft.ReplyToThread.has_value();
	}
	enum class revisioned_draft_refusal : std::uint8_t { none,
														 conflict,
														 invalid_identity,
														 invalid_command,
														 bounds,
														 exhausted,
														 policy };
	struct revisioned_draft_outcome
	{
		revisioned_review_draft  Accepted;
		revisioned_draft_refusal Refusal = revisioned_draft_refusal::none;
		review_draft_rejection   Policy  = review_draft_rejection::none;
		bool                     Changed = false;
	};
	/// \brief Copies one private item's text into the exact editable target.
	/// No source metadata or publication command can be produced by this seam.
	[[nodiscard]] auto promote_private_text(std::string_view                              aText,
											const std::optional<revisioned_review_draft>& aTarget)
		-> std::optional<revisioned_review_draft_command>;
	/// \brief [[BPR-2298]]. `promote_private_text`, and the draft's first line
	/// set to `aStartLine` (none: one line) in the same edit, so a suggested
	/// comment lands on every line its suggestion replaces at once.
	/// \details None when the range is one GitHub would refuse
	/// (`valid_comment_range`) or the target is a reply.
	[[nodiscard]] auto promote_private_text_on_lines(std::string_view                              aText,
													 const std::optional<revisioned_review_draft>& aTarget,
													 std::optional<std::uint32_t>                  aStartLine)
		-> std::optional<revisioned_review_draft_command>;
	/// Settles only the original held comment; a changed head never retargets its text.
	[[nodiscard]] auto settle_held_review_draft(const revisioned_review_draft&, std::string_view aKey, bool aPublished, const review_submission_proposal* aProposal) -> std::optional<revisioned_review_draft_command>;
	[[nodiscard]] auto apply(const revisioned_review_draft& aDraft, const revisioned_review_draft_command& aCommand) -> revisioned_draft_outcome;
}
#endif
