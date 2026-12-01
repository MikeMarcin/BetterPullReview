#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_CHAT_EXPANSION_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_CHAT_EXPANSION_HPP

#include <cstdint>
#include <optional>

/// \file
/// \brief Expand and Restore of a chat with an agent: the one chat that covers
/// the code, up to the drawers on the left, and the way back.
/// \details Owner: "Add expand / restore (or whatever language is common) to
/// side chats and agent tabs. Let it take up all horizontal space up to the
/// left drawers area". The Agent tab, the Tour tab's chat and the side
/// chat about one review item each wear Expand in their header row. Expanded,
/// the chat covers the code (or the report) and stops at the drawers on the
/// left; Restore puts it back beside the code at the width it had. One chat
/// at a time is expanded, and only while it shows: a chat that leaves view
/// (its tab changed, its drawer closed, its column closed) is restored, and so
/// is any chat when something goes to the code it covers. The window keeps
/// this for itself and for the session it is open; nothing is persisted, so a
/// reopened review starts with the code in view. This decides; Qt lays out.
namespace bpr::core {
	/// \brief Where a chat with an agent stands in the window. Each can be
	/// expanded on its own.
	enum class chat_column : std::uint8_t {
		/// The Agent tab, in the right drawer.
		agent_tab,
		/// The Tour tab's chat, the page of the right drawer's Tour tab beside
		/// the tour's tab (RFC-BPR-0133): a tour part's chat, the whole
		/// tour's and a local draft's discussion.
		tour,
		/// The side chat about one review item, beside the code or report.
		review_item,
	};

	/// \brief Which chats the window shows where Expand can reach them, as it
	/// observed them when it last laid them out. A chat on a page of its own
	/// (the tour's page) is not one of them: it has nothing to cover.
	struct chat_columns_shown
	{
		bool AgentTab   = false;
		bool Tour       = false;
		bool ReviewItem = false;

		[[nodiscard]] auto shows(chat_column aColumn) const noexcept -> bool;
		auto               operator==(const chat_columns_shown&) const -> bool = default;
	};

	/// \brief The window's one expanded chat; none while every chat stands at
	/// its own width.
	struct chat_expansion
	{
		std::optional<chat_column> Expanded;

		[[nodiscard]] auto expanded(const chat_column aColumn) const noexcept -> bool { return Expanded == aColumn; }
		auto               operator==(const chat_expansion&) const -> bool = default;
	};

	/// \brief What a person does about a chat's width.
	enum class chat_expansion_gesture : std::uint8_t {
		/// Expand or Restore in the chat's header, its key, or View's item.
		toggle,
		/// Escape in the expanded chat.
		restore,
		/// Something goes to the code an expanded chat covers: Show in code,
		/// a reference in a reply, a file chosen in the drawers on the left.
		reveal_code,
	};

	/// \brief The state after `aGesture` in the chat at `aColumn`. A chat
	/// not shown is neither expanded nor restored by its own gesture; Expand
	/// in another chat restores the one expanded before it.
	[[nodiscard]] auto reduce_chat_expansion(const chat_expansion& aState, chat_column aColumn, chat_expansion_gesture aGesture, const chat_columns_shown& aShown) -> chat_expansion;

	/// \brief The state once the window shows the chats as `aShown` says: an
	/// expanded chat that no longer shows is restored.
	[[nodiscard]] auto settle_chat_expansion(const chat_expansion& aState, const chat_columns_shown& aShown) -> chat_expansion;

	/// \brief What a chat's header row offers for its width.
	enum class chat_expansion_offer : std::uint8_t {
		/// No tool: the chat does not show where Expand reaches it.
		none,
		expand,
		restore,
	};
	[[nodiscard]] auto chat_expansion_offer_for(const chat_expansion& aState, chat_column aColumn, const chat_columns_shown& aShown) -> chat_expansion_offer;

	/// \brief The chat View's Expand Chat item acts on: the expanded one,
	/// else the one the keyboard is in, else the drawer's, else the item's.
	/// None where no chat shows.
	[[nodiscard]] auto chat_expansion_target(const chat_expansion& aState, std::optional<chat_column> aKeyboard, const chat_columns_shown& aShown) -> std::optional<chat_column>;
}

#endif
