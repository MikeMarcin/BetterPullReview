#ifndef BPR_CORE_REPLIES_TO_ME_HPP
#define BPR_CORE_REPLIES_TO_ME_HPP

/// \file
/// \brief The replies to me that still wait for me.
///
/// \details The owner, 2026-12-01, of the Overview's "1 reply to you": "I
/// should be able to click on '1 reply to you' in the overview to see the
/// replies to me in discuss? Although more useful would be unread,
/// unresolved, and unresponded to (by me) replies to me."
///
/// So a reply to me waits while all three hold. It is a post someone else
/// wrote, in a conversation that is not resolved, that I have not read, and
/// that I have not answered: no post of mine follows it there. It is "to me"
/// when I wrote in the conversation before it, or when it mentions me as
/// GitHub links a mention (`mentions_login`).
///
/// The Overview counts these and Discuss's Replies to you lists the
/// conversations that hold them, from this one rule, so the count is what
/// the list shows. Reading a reply, answering it or resolving its thread
/// takes it out of both.
///
/// Pure: equal viewer, posts and resolution give equal answers.

#include "bpr/core/review_role.hpp"

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace bpr::core {
	/// \brief One post of a conversation, as the rule reads it.
	struct reply_post
	{
		/// Its author's login; empty when GitHub names none.
		std::string_view Author;
		/// Its Markdown as written, read for a mention of me.
		std::string_view Body;
		/// Newer than what I have read, as the ledger decided.
		bool Unread = false;
		/// [[BPR-2471]]. Not posted yet: a comment of a review still pending
		/// on GitHub, which only its author sees. `decide_posted_in` does not
		/// count it; `decide_replies_to_me` reads it as any other post.
		bool Pending = false;
	};

	/// \brief Which posts of one conversation are replies to me that wait.
	///
	/// \details \p aPosts are the conversation's posts, oldest first: a
	/// thread's comments, or the one post of a pull request comment or a
	/// review's summary. A deleted post is left out by the caller. The answer
	/// names posts by their place in \p aPosts, ascending.
	///
	/// - No viewer, or a resolved conversation: none.
	/// - I wrote in the conversation: every unread post by someone else after
	///   my last post. An outdated thread counts as any other: its line moved,
	///   its question did not.
	/// - I did not: every unread post by someone else that mentions me.
	///
	/// Logins compare as GitHub compares them (`same_login`). My own posts
	/// never wait, read or not.
	[[nodiscard]] auto decide_replies_to_me(std::string_view aViewer, bool aResolved, std::span<const reply_post> aPosts) -> std::vector<std::size_t>;

	/// \brief [[BPR-2471]]. Whether I am in the conversation: I posted in it.
	///
	/// \details The owner, 2026-12-02: "more commonly what I want to see is
	/// all threads i commented on, even if there are no new replies sometimes
	/// my comments get outdated because people make changes without posting
	/// replies and those are hard to find. Or sometimes I can't recall if I
	/// have open questions that havent been addressed."
	///
	/// So a conversation is mine when any post of \p aPosts is mine and is
	/// posted, read or not, answered or not, resolved or not: whether it is
	/// resolved is Hide resolved's to say. An outdated thread counts as any
	/// other. A pending post is not yet said to anyone, so it does not count;
	/// nor does a draft of mine, which is no post (the caller leaves drafts
	/// and deleted posts out). A mention of me alone does not make a
	/// conversation mine: I did not post in it. No viewer: none is mine.
	[[nodiscard]] auto decide_posted_in(std::string_view aViewer, std::span<const reply_post> aPosts) -> bool;

	/// \brief What the Overview says of a pull request's waiting replies.
	struct replies_to_me_tally
	{
		/// The replies that wait.
		std::size_t Replies = 0U;
		/// The conversations that hold them.
		std::size_t Conversations = 0U;
		/// Who wrote them: each login once, as first met.
		std::vector<std::string> From;

		auto operator<=>(const replies_to_me_tally&) const = default;
	};

	/// \brief Adds one conversation's waiting replies to the tally.
	/// \details \p aWaiting is `decide_replies_to_me`'s answer for \p aPosts;
	/// a conversation with none changes nothing.
	void tally_replies_to_me(replies_to_me_tally& aTally, std::span<const reply_post> aPosts, std::span<const std::size_t> aWaiting);

	/// \brief The attention list with the waiting replies laid over it.
	///
	/// \details `decide_status_attention` decides the list from the accepted
	/// read, which does not say what I have read; the conversation does. Any
	/// replies entry already in \p aAttention is replaced: with a tally of
	/// none the list has no such entry, otherwise it is the last one, as
	/// RFC-BPR-0085 orders the list. The entry's `Count` is the replies, its
	/// `Conversations` the conversations that hold them and its `Names` who
	/// wrote them.
	[[nodiscard]] auto attend_replies_to_me(std::vector<status_attention> aAttention, const replies_to_me_tally& aTally) -> std::vector<status_attention>;
} // namespace bpr::core

#endif
