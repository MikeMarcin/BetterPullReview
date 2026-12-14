#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_REPLIES_VIEW_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_REPLIES_VIEW_HPP

/// \file
/// \brief RFC-BPR-0145 AC07 ([[BPR-2573]]). The replies view: every unsent
/// draft reply of a pull request, read together in one pass.
///
/// \details The owner chose it in the design round (a sheet in the Feedback
/// area, `docs/design/address-feedback-v1`): each reply with who raised the
/// conversation, the comment it answers, the code that comment is on and the
/// item's disposition, the draft beneath, editable where it stands, with
/// Discard and Hold back. It is a presentation of the draft roster
/// (`project_draft_roster`), never a second store: what it lists, in which
/// order, and the one command each gesture makes are decided here from the
/// roster and what the read observed. Holding back is kept with the draft
/// (`review_comment_draft::HeldBack`). No reply needs a press of its own to
/// be sent. Pure: nothing here reads a store, a file or GitHub.

#include "bpr/core/draft_roster.hpp"
#include "bpr/core/feedback_disposition.hpp"
#include "bpr/core/feedback_items.hpp"
#include "bpr/core/revisioned_review_draft.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bpr::core {
	/// \brief The most lines of code one reply shows: the commented line and
	/// the lines above it.
	inline constexpr std::uint32_t reply_code_lines = 3U;

	/// \brief One line of the code a conversation is on.
	struct reply_code_line
	{
		/// One-based, on the conversation's side.
		std::uint32_t Number = 0U;
		std::string   Text;
		/// The line the comment is on.
		bool Commented = false;

		auto operator<=>(const reply_code_line&) const = default;
	};

	/// \brief What the view knows besides the roster.
	struct replies_view_facts
	{
		/// The signed-in account's login: whose comments a reply does not answer.
		std::string_view Viewer;
		/// The review conversations as read, in the read's order.
		std::span<const feedback_thread_input> Threads;
		/// Each file's patch as GitHub sent it, by its path at the head.
		std::span<const std::pair<std::string, std::string>> Patches;
		/// The author's dispositions (`local_draft::Feedback`); empty on a
		/// pull request I review.
		std::span<const feedback_disposition_record> Dispositions;
	};

	/// \brief One unsent reply, as the view shows it.
	struct reply_view_entry
	{
		review_draft_id       Id;
		std::uint64_t         Revision = 0U;
		review_draft_scope_id Scope;
		/// The conversation it answers, by the provider's thread identity.
		std::string Thread;
		std::string Body;
		bool        HeldBack = false;
		/// The conversation is in the read: what follows was observed.
		bool ThreadRead = false;
		/// Who raised it: the conversation's first comment's author.
		std::string RaisedBy;
		/// The comment answered: the latest comment that is not mine, or the
		/// latest when every comment is mine.
		std::string AnsweredAuthor;
		std::string AnsweredBody;
		/// Where the conversation is: its file and GitHub's line, as read.
		std::string                  Path;
		std::optional<std::uint32_t> Line;
		bool                         LeftSide  = false;
		bool                         FileLevel = false;
		bool                         Outdated  = false;
		/// The code the comment is on, from the file's patch; empty when the
		/// conversation has no current line or the patch does not hold it.
		std::vector<reply_code_line> Code;
		/// The item's disposition, when the author chose one.
		std::optional<feedback_disposition> Disposition;

		auto operator==(const reply_view_entry&) const -> bool = default;
	};

	/// \brief The view and its counts.
	struct replies_view
	{
		/// Conversations in the read first, in file order, by line (lines
		/// before conversations with none), then the read's order; then
		/// replies to conversations the read does not hold. Draft identity
		/// breaks every tie.
		std::vector<reply_view_entry> Entries;
		/// Replies sent with the rest, and replies held back.
		std::size_t ToSend   = 0U;
		std::size_t HeldBack = 0U;

		auto operator==(const replies_view&) const -> bool = default;
	};

	/// \brief Every unsent reply of the roster, whoever wrote it, with what
	/// the read says of its conversation.
	/// \details A reply a submitted review holds, a published or discarded
	/// draft and a blank one are not in the roster and so not here.
	[[nodiscard]] auto project_replies_view(const draft_roster& aRoster, const replies_view_facts& aFacts) -> replies_view;

	/// \brief The lines of a unified patch ending at one-based `aLine` on one
	/// side, at most `aCount`, within the hunk that holds it; empty when no
	/// hunk holds it or the patch cannot be read.
	[[nodiscard]] auto patch_lines_at(std::string_view aPatch, bool aLeftSide, std::uint32_t aLine, std::uint32_t aCount) -> std::vector<reply_code_line>;

	/// \brief Edit in place: the reply's new words at the revision listed;
	/// none when the words are unchanged, blank (Discard removes a reply) or
	/// too long.
	[[nodiscard]] auto plan_reply_edit(const reply_view_entry& aEntry, std::string aBody) -> std::optional<revisioned_review_draft_command>;
	/// \brief Hold back, or Send with the rest: none when it already is.
	[[nodiscard]] auto plan_reply_held_back(const reply_view_entry& aEntry, bool aHeldBack) -> std::optional<revisioned_review_draft_command>;
	/// \brief Discard, at the revision listed.
	[[nodiscard]] auto plan_reply_discard(const reply_view_entry& aEntry) -> revisioned_review_draft_command;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_REPLIES_VIEW_HPP
