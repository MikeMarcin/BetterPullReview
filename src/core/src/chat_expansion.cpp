#include "bpr/core/chat_expansion.hpp"

namespace bpr::core {
	auto chat_columns_shown::shows(const chat_column aColumn) const noexcept -> bool
	{
		switch (aColumn) {
		case chat_column::agent_tab:   return AgentTab;
		case chat_column::tour:        return Tour;
		case chat_column::review_item: return ReviewItem;
		}
		return false;
	}

	auto reduce_chat_expansion(const chat_expansion& aState, const chat_column aColumn, const chat_expansion_gesture aGesture, const chat_columns_shown& aShown) -> chat_expansion
	{
		switch (aGesture) {
		case chat_expansion_gesture::toggle:
			if (aState.expanded(aColumn)) {
				return { };
			}
			// Expanding another chat restores the one expanded before it.
			return aShown.shows(aColumn) ? chat_expansion{ .Expanded = aColumn } : aState;
		case chat_expansion_gesture::restore:
			return aState.expanded(aColumn) ? chat_expansion{ } : aState;
		case chat_expansion_gesture::reveal_code:
			// The code is wanted: whichever chat covers it steps back.
			return { };
		}
		return aState;
	}

	auto settle_chat_expansion(const chat_expansion& aState, const chat_columns_shown& aShown) -> chat_expansion
	{
		return aState.Expanded && !aShown.shows(*aState.Expanded) ? chat_expansion{ } : aState;
	}

	auto chat_expansion_offer_for(const chat_expansion& aState, const chat_column aColumn, const chat_columns_shown& aShown) -> chat_expansion_offer
	{
		if (!aShown.shows(aColumn)) {
			return chat_expansion_offer::none;
		}
		return aState.expanded(aColumn) ? chat_expansion_offer::restore : chat_expansion_offer::expand;
	}

	auto chat_expansion_target(const chat_expansion& aState, const std::optional<chat_column> aKeyboard, const chat_columns_shown& aShown) -> std::optional<chat_column>
	{
		if (aState.Expanded && aShown.shows(*aState.Expanded)) {
			return aState.Expanded;
		}
		if (aKeyboard && aShown.shows(*aKeyboard)) {
			return aKeyboard;
		}
		for (const auto column : { chat_column::agent_tab, chat_column::tour, chat_column::review_item }) {
			if (aShown.shows(column)) {
				return column;
			}
		}
		return std::nullopt;
	}
}
