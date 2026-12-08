#include "bpr/core/discuss_layout.hpp"

#include <algorithm>

namespace bpr::core {
	auto decide_discuss_layout(const discuss_layout_facts& aFacts, const discuss_gesture aGesture) noexcept -> discuss_layout_step
	{
		switch (aGesture) {
		case discuss_gesture::choose:
			// Command-3 opens Discuss in the remembered layout; while Discuss
			// shows it changes nothing (the owner, 2026-12-08: "get rid of
			// cmd3 as toggle and just have cmdj toggle").
			if (aFacts.Shown) {
				return { .Layout = aFacts.Showing, .Finding = aFacts.Finding };
			}
			return { .Enter = true, .Layout = aFacts.Remembered };
		case discuss_gesture::switch_to_list:
		case discuss_gesture::switch_to_cards: {
			const auto layout = aGesture == discuss_gesture::switch_to_list ? discuss_layout::list : discuss_layout::cards;
			if (aFacts.Shown && aFacts.Showing == layout) {
				return { .Enter = false, .Layout = layout, .Remember = layout != aFacts.Remembered, .Finding = aFacts.Finding };
			}
			return { .Enter = true, .Layout = layout, .Remember = true };
		}
		case discuss_gesture::find:
			// Command-J while Discuss shows is the switch: the other layout,
			// remembered, the keyboard staying in the list. From elsewhere
			// it is a look for a thread: List with its search, remembering
			// nothing, that Esc on the empty search ends.
			if (aFacts.Shown) {
				return { .Enter = true, .Layout = other_layout(aFacts.Showing), .Remember = true };
			}
			return { .Enter = true, .Layout = discuss_layout::list, .FocusSearch = true, .Finding = true };
		case discuss_gesture::leave:
			if (aFacts.Shown && aFacts.Showing == discuss_layout::list && aFacts.Finding) {
				return { .Layout = aFacts.Remembered, .Return = true };
			}
			return { .Layout = aFacts.Showing, .Finding = aFacts.Finding };
		case discuss_gesture::cards_entry:
			return { .Enter = true, .Layout = discuss_layout::cards };
		case discuss_gesture::list_entry: {
			const auto inList = aFacts.Shown && aFacts.Showing == discuss_layout::list;
			return { .Enter = true, .Layout = discuss_layout::list, .Finding = inList ? aFacts.Finding : true };
		}
		}
		return { .Layout = aFacts.Showing };
	}

	auto keep_list_row(const std::int32_t aValue, const std::int32_t aShift, const discuss_list_space aSpace, const std::int32_t aContent, const std::int32_t aViewport) noexcept
		-> discuss_list_scroll
	{
		const auto value = aValue + aShift;
		// Nothing left to scroll above: the list makes the room itself.
		const auto top = std::max(aSpace.Top, -value);
		// Nothing left to scroll below: the end of the list stays put.
		const auto bottom = std::max(0, value + aViewport - aContent);
		return { .Value = value, .Space = { .Top = top, .Bottom = bottom } };
	}

	auto discuss_list_range(const discuss_list_space aSpace, const std::int32_t aContent, const std::int32_t aViewport) noexcept
		-> std::pair<std::int32_t, std::int32_t>
	{
		const auto minimum = -aSpace.Top;
		return { minimum, std::max(minimum, aContent + aSpace.Bottom - aViewport) };
	}

	auto spend_list_space(const std::int32_t aValue, const discuss_list_space aSpace, const std::int32_t aContent, const std::int32_t aViewport) noexcept
		-> discuss_list_space
	{
		return {
			.Top    = std::min(aSpace.Top, std::max(0, -aValue)),
			.Bottom = aValue + aViewport <= aContent ? 0 : aSpace.Bottom,
		};
	}
}
