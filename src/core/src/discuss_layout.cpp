#include "bpr/core/discuss_layout.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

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

	auto keep_list_row(const std::int32_t aValue, const std::int32_t aShift, const std::int32_t aContent, const std::int32_t aViewport) noexcept
		-> discuss_list_scroll
	{
		// Nothing left to scroll above: the row moves up rather than the
		// list making blank room above its first row (owner, 2026-12-08).
		const auto value = std::max(0, aValue + aShift);
		// Nothing left to scroll below: the end of the list stays put.
		const auto bottom = std::max(0, value + aViewport - aContent);
		return { .Value = value, .Space = { .Bottom = bottom } };
	}

	auto discuss_list_range(const discuss_list_space aSpace, const std::int32_t aContent, const std::int32_t aViewport) noexcept
		-> std::pair<std::int32_t, std::int32_t>
	{
		return { 0, std::max(0, aContent + aSpace.Bottom - aViewport) };
	}

	auto spend_list_space(const std::int32_t aValue, const discuss_list_space aSpace, const std::int32_t aContent, const std::int32_t aViewport) noexcept
		-> discuss_list_space
	{
		return {
			.Bottom = aValue + aViewport <= aContent ? 0 : aSpace.Bottom,
		};
	}

	auto discuss_thread_open(const discuss_expansion& aExpansion, const std::string_view aThread) -> bool
	{
		const auto turned = aExpansion.Turned.contains(std::string{ aThread });
		return aExpansion.AllOpen != turned;
	}

	auto turn_discuss_thread(discuss_expansion aExpansion, const std::string& aThread, const bool aOpen) -> discuss_expansion
	{
		if (aOpen == aExpansion.AllOpen) {
			aExpansion.Turned.erase(aThread);
		} else {
			aExpansion.Turned.insert(aThread);
		}
		return aExpansion;
	}

	auto expand_all_discuss(const bool aOpen) -> discuss_expansion
	{
		return discuss_expansion{ .AllOpen = aOpen, .Turned = { } };
	}

	auto offer_discuss_expansion(const discuss_expansion& aExpansion, const std::set<std::string>& aThreads) -> discuss_expansion_offer
	{
		auto offer = discuss_expansion_offer{ };
		for (const auto& thread : aThreads) {
			if (discuss_thread_open(aExpansion, thread)) {
				offer.CollapseAll = true;
			} else {
				offer.ExpandAll = true;
			}
		}
		return offer;
	}

	auto step_discuss_file(const std::size_t aCount, const std::optional<std::size_t> aAt, const bool aForward) noexcept -> std::optional<std::size_t>
	{
		if (aCount == 0U) {
			return std::nullopt;
		}
		if (!aAt.has_value() || *aAt >= aCount) {
			return aForward ? 0U : aCount - 1U;
		}
		if (aForward) {
			return *aAt + 1U < aCount ? std::optional{ *aAt + 1U } : std::nullopt;
		}
		return *aAt > 0U ? std::optional{ *aAt - 1U } : std::nullopt;
	}

	auto discuss_bar_items() -> std::vector<discuss_bar_item>
	{
		return {
			discuss_bar_item::find,
			discuss_bar_item::only_this_file,
			discuss_bar_item::only_new,
			discuss_bar_item::hide_resolved,
			discuss_bar_item::hide_bots,
			discuss_bar_item::threads_you_are_in,
			discuss_bar_item::replies_to_you,
			discuss_bar_item::label,
			discuss_bar_item::show,
			discuss_bar_item::listing,
			discuss_bar_item::counts,
			discuss_bar_item::clear_filters,
			discuss_bar_item::collapse_all,
			discuss_bar_item::expand_all,
			discuss_bar_item::layout,
		};
	}
}
