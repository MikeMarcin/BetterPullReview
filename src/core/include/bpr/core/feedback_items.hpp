#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_ITEMS_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_ITEMS_HPP

/// \file
/// \brief RFC-BPR-0122 ([[BPR-2106]]). Feedback items: what of a pull
/// request's review the author answers, where each item now sits on the
/// candidate, and the author's private disposition of it.
///
/// \details An item is one unresolved review conversation whose latest
/// comment is not the author's, one submitted review that requested changes
/// or commented with summary text, or one required check that failed on the
/// head (AC04 as amended, P27). Conversations whose latest comment is the
/// author's wait on the reviewer and are listed apart; resolved ones are only
/// counted. [[BPR-2665]] GitHub cannot resolve a review itself, so a review
/// whose conversations (those holding a comment it submitted) are all
/// resolved is settled and not an item; one with none of them keeps being
/// one by its summary alone. An item is named by its conversation, review or check, never by
/// its position, so a refresh keeps it. A conversation the author had dealt
/// with (replied in, or disposed of) that gains someone else's comment is an
/// item again, marked as having a new reply.
///
/// An item is placed on the candidate only when its lines, as the reviewer
/// saw them, are on the candidate unchanged (`correspond`, the local draft's
/// line mapping): the same bytes where they were, or at exactly one other
/// place. Otherwise it says why and shows the reviewer's lines; no place is
/// guessed. Choosing a disposition changes the local draft and nothing else.
/// Nothing here reads a file, runs Git or talks to GitHub.

#include "bpr/core/feedback_disposition.hpp"
#include "bpr/core/local_draft.hpp"
#include "bpr/core/local_draft_tour.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace bpr::core {
	// --- What the read observed ---------------------------------------------

	/// \brief One comment of a review conversation, in the read's order.
	struct feedback_post_input
	{
		std::string Id;
		/// Its author's login; empty when unknown.
		std::string Author;
		std::string Body;
		bool        Deleted = false;
		/// [[BPR-2665]] The submitted review it was posted with, as GitHub
		/// names it (`feedback_review_input::Id`); empty when not read.
		std::string Review;
		auto        operator<=>(const feedback_post_input&) const = default;
	};

	/// \brief One review conversation as the read saw it.
	struct feedback_thread_input
	{
		std::string Id;
		std::string Path;
		/// GitHub's line on the pull request's head; absent when outdated.
		std::optional<std::uint32_t> Line;
		/// The lines the first comment was written on, in `OriginalCommit`.
		std::optional<std::uint32_t> OriginalLine;
		std::optional<std::uint32_t> OriginalStartLine;
		/// The full commit the first comment was written on; empty when the
		/// read did not name it.
		std::string OriginalCommit;
		/// On the left, the base's side: lines the pull request removes.
		bool                             LeftSide  = false;
		bool                             FileLevel = false;
		bool                             Resolved  = false;
		bool                             Outdated  = false;
		std::vector<feedback_post_input> Posts;
		auto                             operator<=>(const feedback_thread_input&) const = default;
	};

	enum class feedback_review_kind : std::uint8_t {
		changes_requested,
		commented,
		/// Approved, dismissed, pending: not feedback to answer.
		other,
	};

	/// \brief One submitted review and its summary. Its conversations are
	/// the threads holding a comment whose `Review` is its `Id`.
	struct feedback_review_input
	{
		std::string          Id;
		std::string          Author;
		std::string          Body;
		feedback_review_kind Kind                                            = feedback_review_kind::other;
		auto                 operator<=>(const feedback_review_input&) const = default;
	};

	/// \brief One check result on a commit, as the Overview's checks name it.
	struct feedback_check_input
	{
		std::string Name;
		/// The provider's identity for this run.
		std::string Run;
		/// The full commit it ran on.
		std::string Commit;
		bool        Required                                       = false;
		bool        Failed                                         = false;
		auto        operator<=>(const feedback_check_input&) const = default;
	};

	/// \brief One accepted read of the viewer's own pull request, as much of
	/// it as Feedback needs.
	struct feedback_source
	{
		/// An owner, repository and number can recur on another server.
		std::string Host;
		/// `owner/name`, and the pull request's number.
		std::string   Repository;
		std::uint64_t Number = 0U;
		/// The signed-in account's login: the author.
		std::string Viewer;
		/// The pull request's head, full hex.
		std::string Head;
		/// The review conversations were read; otherwise none is claimed.
		bool                               ThreadsRead = false;
		std::vector<feedback_thread_input> Threads;
		std::vector<feedback_review_input> Reviews;
		std::vector<feedback_check_input>  Checks;
		auto                               operator<=>(const feedback_source&) const = default;
	};

	/// \brief Only an accepted read from the draft's own server and pull request can supply its feedback.
	[[nodiscard]] auto feedback_belongs_to(const feedback_source& aSource, const local_draft_association& aPull) -> bool;

	// --- Items ----------------------------------------------------------------

	enum class feedback_item_kind : std::uint8_t {
		conversation,
		review,
		failed_check,
	};
	[[nodiscard]] auto stable_name(feedback_item_kind aKind) noexcept -> std::string_view;
	/// \brief The kind an identity names (`thread:`, `review:`, `check:`),
	/// or nothing for anything else.
	[[nodiscard]] auto feedback_item_kind_of(std::string_view aItem) noexcept -> std::optional<feedback_item_kind>;
	/// \brief The dispositions an item of `aKind` offers: a conversation or
	/// a review all four of Fix, Reply only, Won't change and Already
	/// addressed; a failed check Fix and Not from this change (it has no
	/// reply).
	[[nodiscard]] auto dispositions_for(feedback_item_kind aKind) noexcept -> std::span<const feedback_disposition>;

	/// \brief One item of Feedback.
	struct feedback_item
	{
		feedback_item_kind Kind = feedback_item_kind::conversation;
		/// `thread:<id>`, `review:<id>` or `check:<name>`.
		std::string Id;
		/// Who raised it: the conversation's first comment's author, the
		/// review's author; empty for a check.
		std::string RaisedBy;
		/// The latest comment, the review, or the check's run: what a
		/// disposition records as seen.
		std::string Latest;
		/// Its index in the source's threads, reviews or checks.
		std::size_t Source = 0U;
		/// A conversation's file and GitHub's line for it, as read.
		std::string                  Path;
		std::optional<std::uint32_t> Line;
		/// GitHub marks the conversation outdated.
		bool Outdated = false;
		/// Someone else commented after the author replied in it or chose a
		/// disposition; for a check, it failed again in a later run.
		bool                                NewReply = false;
		std::optional<feedback_disposition> Disposition;
		auto                                operator<=>(const feedback_item&) const = default;
	};

	/// \brief Feedback as the core decides it from one read.
	struct feedback_list
	{
		/// What the author answers, in the read's order: conversations, then
		/// reviews, then failed checks.
		std::vector<feedback_item> Items;
		/// Conversations whose latest comment is the author's: waiting on the
		/// reviewer, listed apart.
		std::vector<feedback_item> Awaiting;
		/// Resolved conversations, counted and not listed.
		std::uint32_t Resolved = 0U;
		/// RFC-BPR-0124 AC06 ([[BPR-2112]]). Items whose reply the last
		/// response posted, with nothing new since (`apply_feedback_response`).
		std::vector<feedback_item> Done;
		/// Whether the conversations were read at all.
		bool ThreadsRead                             = false;
		auto operator<=>(const feedback_list&) const = default;
	};

	/// \brief The items of one read, with the draft's dispositions laid on
	/// them. A disposition naming an item no longer listed is kept and not shown.
	[[nodiscard]] auto select_feedback_items(const feedback_source& aSource, std::span<const feedback_disposition_record> aDispositions) -> feedback_list;

	/// \brief Choose an item's disposition, or with none clear it. Only the
	/// draft changes. Refused as `invalid` when the identity names no item
	/// kind, the disposition is not offered for that kind, or a bound is
	/// passed; as `stale` against another version.
	[[nodiscard]] auto set_feedback_disposition(const local_draft& aDraft, std::uint64_t aExpectedVersion, std::string aItem, std::optional<feedback_disposition> aDisposition,
												std::string aSeen, std::int64_t aNow) -> std::expected<local_draft, draft_refusal>;
	/// \brief Every record within its bounds, of a known kind, offered for
	/// it, and named once, in identity order.
	[[nodiscard]] auto valid_feedback_dispositions(std::span<const feedback_disposition_record> aRecords) -> bool;

	// --- Placement --------------------------------------------------------------

	/// \brief The lines a conversation's first comment was written on: a
	/// commit, a file and an inclusive 1-based range of its lines.
	struct feedback_item_anchor
	{
		std::string   Item;
		std::string   Commit;
		std::string   Path;
		std::uint32_t First                                          = 0U;
		std::uint32_t Last                                           = 0U;
		auto          operator<=>(const feedback_item_anchor&) const = default;
	};

	/// \brief The anchor of a conversation: the original commit and lines
	/// when the read named them; otherwise, while GitHub does not call it
	/// outdated, its line on the pull request's head `aHead`. A conversation
	/// on the file, or on the base's side, has no lines on the candidate.
	[[nodiscard]] auto feedback_item_anchor_of(const feedback_thread_input& aThread, std::string_view aHead) -> std::optional<feedback_item_anchor>;

	enum class feedback_place_state : std::uint8_t {
		/// The reviewer's lines are on the candidate unchanged.
		placed,
		/// The file is there and the lines are not: changed since the comment.
		lines_changed,
		/// The lines are at more than one place; none is chosen.
		ambiguous,
		/// The candidate deletes the file.
		file_removed,
		/// The reviewer's lines or the candidate's file could not be read.
		unread,
	};
	[[nodiscard]] auto stable_name(feedback_place_state aState) noexcept -> std::string_view;

	/// \brief Where an item is on the candidate, with the reviewer's lines.
	struct feedback_placement
	{
		std::string          Item;
		feedback_place_state State = feedback_place_state::unread;
		/// The candidate it was placed on, by ordinal.
		std::uint64_t Candidate = 0U;
		/// Its lines on the candidate, when placed.
		std::uint32_t First = 0U;
		std::uint32_t Last  = 0U;
		/// The reviewer's lines: where they were and their bytes, when read.
		std::uint32_t ReviewerFirst = 0U;
		std::uint32_t ReviewerLast  = 0U;
		std::string   ReviewerLines;
		auto          operator<=>(const feedback_placement&) const = default;
	};

	/// \brief Place `aAnchor` on candidate `aCandidate`, given the file as
	/// the anchor's commit held it (`nullopt` when it could not be read) and
	/// the candidate's reading of the same path.
	[[nodiscard]] auto place_feedback(const feedback_item_anchor& aAnchor, const std::optional<std::string>& aReviewerFile, std::uint64_t aCandidate, const local_file_reading& aCandidateFile)
		-> feedback_placement;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_ITEMS_HPP
