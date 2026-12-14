#ifndef BPR_CORE_CONVERSATION_TIMELINE_HPP
#define BPR_CORE_CONVERSATION_TIMELINE_HPP

/// \file
/// \brief [[BPR-1779]]. The pull request's conversation, read as comments.
///
/// \details The owner, 2026-10-27: "to me the review is just a bundle of
/// comments posted together and what really matters is the comments
/// themselves on the files and lines". So the conversation views list
/// comments: each pull request comment, each review's overall body, and each
/// inline thread a review carried, in its own right. A review is attribution
/// only: one quiet line over the comments it bundled, naming who and when,
/// and its verdict only when it is Approved or Changes requested. A review
/// with no body that carried nothing shows only when its verdict matters for
/// merging, as a compact verdict line; a mere "Commented" one shows nothing.
///
/// Pure: equal items and filters give equal rows, in equal order.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace bpr::core {
	/// \brief What a conversation item is on GitHub.
	enum class timeline_item_kind : std::uint8_t {
		/// A comment on the pull request itself.
		pull_request_comment,
		/// A submitted review: its verdict and its overall body, if any.
		review,
		/// An inline comment thread, on a file and line.
		thread,
		/// RFC-BPR-0146 ([[BPR-2578]]). My draft or Local comment, which
		/// Discuss's Cards lists as a one-line note in its file's place. No
		/// filter here acts on it: Discuss lists the notes `discuss_lists`
		/// leaves, and they never fold.
		note,
	};

	/// \brief A review's verdict as GitHub states it.
	enum class timeline_verdict : std::uint8_t {
		none,
		commented,
		approved,
		changes_requested,
		dismissed,
	};

	/// \brief One root of the conversation, as the timeline needs it.
	struct timeline_item
	{
		/// The comment's, review's or thread's identity.
		std::string        Id;
		timeline_item_kind Kind = timeline_item_kind::pull_request_comment;
		/// A review's own identity; a thread's, the review its first comment
		/// was posted in; empty when not known or not posted in a review.
		std::string Review;
		std::string Author;
		/// GitHub's creation or submission time, ISO 8601; a thread's is its
		/// first comment's. Empty for legacy observations: they come first.
		std::string CreatedAt;
		/// A review's verdict; `none` otherwise.
		timeline_verdict Verdict = timeline_verdict::none;
		/// A review has an overall body; a comment or thread is always one.
		bool HasBody = true;
		/// A thread's file and one-based line, which order a bundle's threads.
		std::string                  Path;
		std::optional<std::uint32_t> Line;
		/// A post in it is newer than what I have read.
		bool Unread = false;
		/// A resolved thread.
		bool Resolved = false;
		/// It holds a reply to me that still waits (`decide_replies_to_me`).
		bool RepliesToMe = false;
		/// [[BPR-2471]]. I am in it: I posted in it (`decide_posted_in`).
		bool Mine = false;
		/// Never filtered out: the open thread, one holding my unsent reply.
		bool Kept = false;
		/// [[BPR-2171]]. Its author is a bot, as `author_is_bot` decided.
		bool Bot = false;

		auto operator==(const timeline_item&) const -> bool = default;
	};

	/// \brief The conversation views' filters, which act on comments.
	struct timeline_filters
	{
		bool UnreadOnly     = false;
		bool UnresolvedOnly = false;
		/// Only comments holding a reply to me that still waits. While it is
		/// on, no fold holds one of them.
		bool RepliesToMe = false;
		/// [[BPR-2471]]. Only the comments I am in, resolved or not; Hide
		/// resolved still hides the resolved ones. While it is on, no fold
		/// holds one of them: the list is what I asked for.
		bool Mine = false;
		/// [[BPR-1089]]. Exactly these comments, by identity.
		std::optional<std::set<std::string>> Listed;
		/// [[BPR-2171]]. Name each file once, on a `file` row over its
		/// threads, rather than leaving the file to each thread.
		bool Files = false;
		/// [[BPR-2171]]. With `Files`, a file's resolved threads fold into a
		/// count on its row. A thread with a post I have not read, a kept
		/// one, and one that `Mine` lists never fold.
		bool FoldResolved = false;
		/// [[BPR-2171]]. Runs of bot comments fold to one `bots` row. A kept
		/// comment never folds and ends the run.
		bool FoldBots = false;
		/// [[BPR-2171]]. The folds opened by hand, by their rows' `Fold` key.
		std::set<std::string> Unfolded;
		/// RFC-BPR-0146 ([[BPR-2578]]). File's Not on a file: only what is on
		/// no file, the pull request's comments and reviews' summaries. It
		/// narrows a kept comment too: it is where the list is, not a filter
		/// on what is in it.
		bool NotOnAFile = false;

		auto operator==(const timeline_filters&) const -> bool = default;
	};

	/// \brief What a row of the timeline is.
	enum class timeline_row_kind : std::uint8_t {
		/// The quiet line over a review's comments: who, when, and the
		/// verdict when it matters.
		bundle,
		/// A review that carried no comment, kept for its verdict: Approved
		/// or Changes requested, with whoever gave it.
		verdict,
		/// A comment in its own right: a pull request comment, a review's
		/// overall body, or an inline thread.
		comment,
		/// [[BPR-2171]]. A file, named once over its threads that follow, with
		/// how many resolved threads it folds.
		file,
		/// [[BPR-2171]]. A run of bot comments folded to one row: how many,
		/// and whose.
		bots,
		/// RFC-BPR-0146 ([[BPR-2578]]). My draft or Local comment, as a
		/// one-line note: after the last row on its file, or under a file row
		/// of its own after the conversation; one on no file last of all.
		note,
	};

	/// \brief One row of the timeline.
	struct timeline_row
	{
		timeline_row_kind Kind = timeline_row_kind::comment;
		/// A comment row's item; a bundle or verdict row's review.
		std::string Id;
		/// The review whose bundle the row belongs to; empty for a comment
		/// posted outside any review shown.
		std::string Review;
		/// A bundle or verdict row's reviewer and time.
		std::string Author;
		std::string CreatedAt;
		/// A bundle or verdict row's verdict, only when it is Approved or
		/// Changes requested; `none` otherwise.
		timeline_verdict Verdict = timeline_verdict::none;
		/// A comment row's item kind.
		timeline_item_kind Item = timeline_item_kind::pull_request_comment;
		/// [[BPR-2171]]. A file row's path; RFC-BPR-0146, a note's.
		std::string Path;
		/// [[BPR-2171]]. What a file or bots row folds: its key, the same
		/// across arrangements while its first member stays; empty when the
		/// row folds nothing and cannot.
		std::string Fold;
		/// [[BPR-2171]]. Whether the fold is open (its members are listed
		/// after it) or closed (they are not listed).
		bool Open = false;
		/// [[BPR-2171]]. The comments the fold holds, in order: listed after
		/// the row when it is open, left out when it is closed.
		std::vector<std::string> Members;
		/// [[BPR-2171]]. A bots row's authors, each once, in order.
		std::vector<std::string> Authors;

		auto operator==(const timeline_row&) const -> bool = default;
	};

	/// \brief The rows in reading order, and what they count.
	struct conversation_timeline
	{
		std::vector<timeline_row> Rows;
		/// Comment rows: comments, review bodies and threads. Reviews are not
		/// counted.
		std::size_t Comments = 0U;
		/// Of those, inline threads.
		std::size_t Threads = 0U;
		/// Of the comments, those with a post I have not read.
		std::size_t Unread = 0U;
		/// Verdict rows.
		std::size_t Verdicts = 0U;
		/// [[BPR-2171]]. Comments held in a closed fold: not listed and not
		/// counted in `Comments`.
		std::size_t Folded = 0U;
		/// RFC-BPR-0146 ([[BPR-2578]]). Note rows: not comments, and not
		/// counted in `Comments`.
		std::size_t Notes = 0U;

		auto operator==(const conversation_timeline&) const -> bool = default;
	};

	/// \brief Whether a review's overall body is a comment: it has a
	/// character other than spaces, tabs and line breaks.
	///
	/// \details A review whose body is not a comment is attribution only: it
	/// takes no comment row, next new never stops on it, and it is never
	/// unread content, so no count counts it and no read gesture is needed to
	/// clear it.
	[[nodiscard]] constexpr auto review_body_is_comment(const std::string_view aBody) noexcept -> bool
	{
		return aBody.find_first_not_of(" \t\r\n") != std::string_view::npos;
	}

	/// \brief Whether a review's verdict is named on its line: Approved and
	/// Changes requested matter for merging; Commented and the rest do not.
	[[nodiscard]] constexpr auto timeline_verdict_named(const timeline_verdict aVerdict) noexcept -> bool
	{
		return aVerdict == timeline_verdict::approved || aVerdict == timeline_verdict::changes_requested;
	}

	/// \brief Arranges the conversation's roots as the views list them.
	///
	/// \details Units in time order: each review's bundle at its submission
	/// time, each comment outside a bundle at its own. A bundle is its line,
	/// then the review's body, then its threads in file and line order. A
	/// thread whose review is not among the items stands alone. A review with
	/// no body that carried no comment adds a verdict row when its verdict is
	/// named and nothing otherwise. Equal times (legacy observations carry
	/// none) fall back to file and line order, what is not on a file first,
	/// then to the items' order.
	///
	/// Filters act on comment rows only; a kept item is never filtered out.
	/// While any filter is on, verdict rows are left out (they are not
	/// comments), and a bundle shows its line only over comments still shown.
	///
	/// [[BPR-2171]]. With `Files`, threads that follow one another on one
	/// file (in a bundle, or lone threads in a row) take one `file` row before
	/// them. With `FoldResolved`, that row holds the file's resolved threads
	/// and lists them only when its fold is in `Unfolded`; a file whose every
	/// thread is folded keeps its row. With `FoldBots`, units in a row whose
	/// author is a bot (a comment, a lone thread, or a bundle by its review's
	/// author) take one `bots` row and are listed only when it is unfolded.
	/// Folding never hides what a filter shows on its own: it acts after them.
	///
	/// RFC-BPR-0146 ([[BPR-2578]]). Notes are not units. Each is placed after
	/// the last row on its file (a file row or a thread's), after the notes
	/// already placed there; a note whose file has no row follows the
	/// conversation under a file row of its own (with `Files`), files in path
	/// order; a note on no file comes last. Notes on one file keep line
	/// order. With `NotOnAFile`, a note on a file is left out.
	[[nodiscard]] auto arrange_conversation_timeline(std::span<const timeline_item> aItems, const timeline_filters& aFilters = { })
		-> conversation_timeline;

	/// \brief [[BPR-1808]]. Why a filtered conversation lists nothing.
	enum class timeline_empty : std::uint8_t {
		/// Something is listed, or nothing is filtered.
		none,
		/// The conversation has comments, and none has a post I have not read.
		no_new,
		/// Every comment is a resolved thread.
		no_unresolved,
		/// The comments with new posts are all resolved threads.
		no_new_unresolved,
		/// The drill-down's list names no comment the conversation holds.
		no_match,
		/// No comment holds a reply to me that still waits.
		no_replies_to_me,
		/// [[BPR-2471]]. I am in no comment of the conversation.
		no_mine,
		/// [[BPR-2471]]. Every comment I am in is a resolved thread, and Hide
		/// resolved is on.
		no_mine_unresolved,
		/// [[BPR-2471]]. I am in comments, and Only new leaves none of them:
		/// I have read everything in them.
		no_mine_new,
	};

	/// \brief [[BPR-1808]]. What the conversation's filters leave, counted
	/// against the whole conversation.
	struct timeline_filter_summary
	{
		/// Comment rows with no filter on.
		std::size_t Comments = 0U;
		/// Of those, with a post I have not read.
		std::size_t Unread = 0U;
		/// Of those, resolved threads.
		std::size_t Resolved = 0U;
		/// [[BPR-2471]]. Of those, the ones I am in.
		std::size_t Mine = 0U;
		/// Comment rows the filters leave, kept items included.
		std::size_t Shown = 0U;
		/// Why nothing is listed; `none` when something is, or when the
		/// conversation itself has no comment.
		timeline_empty Empty = timeline_empty::none;

		auto operator==(const timeline_filter_summary&) const -> bool = default;
	};

	/// \brief [[BPR-1808]]. Counts the conversation the way
	/// `arrange_conversation_timeline` lists it, before and after `aFilters`,
	/// and says why a filtered list is empty.
	///
	/// \details A conversation with no comment is not a filter's doing:
	/// `Empty` stays `none` and the view says the conversation is empty.
	[[nodiscard]] auto summarize_conversation_timeline(std::span<const timeline_item> aItems, const timeline_filters& aFilters = { })
		-> timeline_filter_summary;
}

#endif
