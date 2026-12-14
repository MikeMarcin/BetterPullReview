#ifndef BPR_CORE_DISCUSS_LISTING_HPP
#define BPR_CORE_DISCUSS_LISTING_HPP

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

/// \file
/// \brief RFC-BPR-0146 ([[BPR-2578]]). Which conversations Discuss lists under
/// its bar's filters: one rule, so Tree and Cards list the same ones.
/// \details Tree lists what `discuss_lists` leaves. Cards arranges its
/// published conversations with `arrange_conversation_timeline` under the same
/// bar, and places as one-line notes exactly the drafts and Local comments of
/// mine that `discuss_lists` leaves. Words, a label's members and Threads
/// you're in or Replies to you are facts the host has already decided for each
/// conversation: what is decided here is how the bar's filters combine.
namespace bpr::core {
	/// \brief Show: which state's conversations are listed (RFC-BPR-0127).
	enum class discuss_show : std::uint8_t {
		all,
		published,
		/// My drafts alone; no other filter hides one.
		draft,
		/// My Local comments alone; no other filter hides one.
		local,
	};

	/// \brief One conversation, as the bar's filters read it.
	struct discuss_listed
	{
		/// Its file; empty when it is not on a file (a pull request comment
		/// or a review's summary, or a Local comment on the pull request).
		std::string_view Path;
		/// My draft or my Local comment.
		bool Mine = false;
		/// With `Mine`, a Local comment rather than a draft.
		bool Local = false;
		/// A post in it is newer than what I have read.
		bool Unread   = false;
		bool Resolved = false;
		/// Only bots wrote in it (`bots_alone`).
		bool BotsAlone = false;
		/// Threads you're in or Replies to you lists it.
		bool Within = false;
		/// The label chosen is its label.
		bool Labelled = false;
		/// Find a thread's words find it.
		bool Found = false;

		auto operator==(const discuss_listed&) const -> bool = default;
	};

	/// \brief The bar's filters, as they narrow the list.
	struct discuss_listing
	{
		bool OnlyNew      = false;
		bool HideResolved = false;
		/// Tree leaves out a conversation only bots wrote in; Cards folds the
		/// runs instead.
		bool HideBots = false;
		/// Threads you're in or Replies to you is on: only what they list,
		/// and mine, which neither can hold.
		bool Within = false;
		/// A label is chosen.
		bool Label = false;
		/// Find a thread holds words.
		bool         Finding = false;
		discuss_show Show    = discuss_show::all;
		/// File: one file's path, or an empty path for Not on a file; none for
		/// the whole pull request.
		std::optional<std::string> File;

		auto operator==(const discuss_listing&) const -> bool = default;
	};

	/// \brief Whether Discuss lists \p aConversation under \p aListing.
	/// \details File and Threads you're in or Replies to you narrow first;
	/// mine is never left out by the latter. Under Show's Draft or Local
	/// nothing else hides one of mine of that state. Otherwise Published
	/// leaves mine out, and Only new, Hide resolved, Hide bots (a conversation
	/// only bots wrote in) and the label narrow. Find narrows last, under
	/// every Show.
	[[nodiscard]] auto discuss_lists(const discuss_listed& aConversation, const discuss_listing& aListing) noexcept -> bool;
}

#endif
