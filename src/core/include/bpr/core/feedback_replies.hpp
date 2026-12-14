#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_REPLIES_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_REPLIES_HPP

/// \file
/// \brief RFC-BPR-0123 ([[BPR-2110]]). Draft replies: one read-only question
/// that drafts a reply for each feedback item with a disposition and no reply
/// yet, read here into replies for their conversations and, for a review's
/// summary, a pull request comment; and the check that every commit a reply
/// names is on the draft's branch.
///
/// \details As amendment A8 (P26) has it, replies are drafted before the
/// commit exists and name none; the core adds the commit at posting. The
/// question's words are the same whatever the conversations say; the
/// reviewers' words, the author's dispositions and answers and the fix run's
/// report go after it as marked quoted data (AC02). An item whose proposal
/// needs the author's answer has no disposition and gets no draft, nor does a
/// failed check, which has no reply (AC05). Nothing here posts, resolves or
/// marks an item Done (AC08).

#include "bpr/core/feedback_evaluation_record.hpp"
#include "bpr/core/feedback_items.hpp"
#include "bpr/core/local_changes.hpp"
#include "bpr/core/local_draft.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace bpr::core {
	/// Output syntax shared by the request and its read-only preview.
	[[nodiscard]] auto feedback_reply_contract() noexcept -> std::string_view;
	/// \brief The control's name. It starts a run, so it wears the agent accent.
	inline constexpr std::string_view draft_replies_words = "Draft replies";
	/// \brief The longest reply kept: GitHub's comment body bound, less room
	/// for the commit the core adds at posting.
	inline constexpr std::size_t maximum_feedback_reply_bytes = 60000U;

	/// \brief The items Draft replies would draft for: each listed item with a
	/// disposition that takes a reply (a conversation or a review) and none of
	/// `aAnswered`, the items that already have a reply drafted or sent.
	[[nodiscard]] auto feedback_reply_candidates(const feedback_list& aList, std::span<const std::string> aAnswered) -> std::vector<std::string>;

	struct feedback_reply_brief
	{
		std::string                      Question;
		std::string                      Data;
		std::vector<feedback_asked_item> Asked;
		auto                             operator<=>(const feedback_reply_brief&) const = default;
	};
	/// \brief The brief for the candidates named in `aSelected` (every
	/// candidate when empty). None when no item is left.
	[[nodiscard]] auto brief_feedback_replies(const feedback_source& aSource, const feedback_list& aList, const local_draft& aDraft, std::span<const std::string> aAnswered,
											  std::span<const std::string> aSelected) -> std::optional<feedback_reply_brief>;
	/// \brief The run's details its turn keeps: the prompt's source and version.
	[[nodiscard]] auto feedback_reply_details(bool aBuiltIn, std::string_view aVersion) -> std::string;

	/// \brief Where one drafted reply goes.
	struct feedback_drafted_reply
	{
		std::string Item;
		/// A reply on this conversation (the provider's thread identity), or,
		/// when empty, a pull request comment answering a review's summary.
		std::string Thread;
		std::string Body;
		auto        operator<=>(const feedback_drafted_reply&) const = default;
	};
	/// \brief RFC-BPR-0145 ([[BPR-2572]]). The longest commit subject or
	/// description the drafting run's answer may fill the commit box with.
	inline constexpr std::size_t maximum_feedback_commit_bytes = 8192U;

	struct feedback_reply_answer
	{
		std::string                         Prose;
		std::vector<feedback_drafted_reply> Replies;
		bool                                Malformed = false;
		/// RFC-BPR-0145 ([[BPR-2572]]). The commit subject and description
		/// the agent drafted for the changes, when it was asked and gave one.
		std::optional<commit_message_suggestion> Commit;
		auto                                     operator<=>(const feedback_reply_answer&) const = default;
	};
	/// \brief The answer's `bpr-feedback-replies` block: one reply per asked
	/// item, in the order asked, each placed on its conversation
	/// (`thread:<id>`) or as a pull request comment (`review:<id>`). An
	/// unasked item, a check, a second reply, an empty or oversized body is
	/// dropped. Its `commit`, when it has a subject, is the commit's words;
	/// with changes not yet committed the brief asks for them.
	[[nodiscard]] auto read_feedback_replies(std::string_view aAnswer, std::span<const feedback_asked_item> aAsked) -> feedback_reply_answer;

	// --- The commit reference check (AC06) ---------------------------------------------

	/// \brief Every word of `aBody` that reads as a commit: 7 to 40
	/// hexadecimal digits, at least one a decimal digit and one a letter,
	/// standing alone. In order, each once.
	[[nodiscard]] auto commits_named(std::string_view aBody) -> std::vector<std::string>;

	enum class reply_commit_state : std::uint8_t {
		on_branch,
		/// The repository has it, and the branch does not.
		elsewhere,
		/// Nothing the repository has starts so.
		unknown,
	};
	[[nodiscard]] auto stable_name(reply_commit_state aState) noexcept -> std::string_view;
	struct reply_commit
	{
		std::string        Named;
		reply_commit_state State                                  = reply_commit_state::unknown;
		auto               operator<=>(const reply_commit&) const = default;
	};
	/// \brief Each commit `aBody` names, against the full identities of the
	/// commits on the draft's branch and of every commit the repository has.
	[[nodiscard]] auto check_reply_commits(std::string_view aBody, std::span<const std::string> aBranch, std::span<const std::string> aKnown) -> std::vector<reply_commit>;
	/// \brief Publication's refusal: the first commit named that is not on
	/// `aBranch`, said with its name. None when every one is.
	[[nodiscard]] auto reply_commit_refusal(std::span<const reply_commit> aChecked, std::string_view aBranch) -> std::optional<std::string>;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_REPLIES_HPP
