#include "bpr/core/discuss_layout.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <set>
#include <string>
#include <string_view>

namespace {
	using namespace bpr::core;

	auto failures = 0;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAIL: " << aMessage << '\n';
			++failures;
		}
	}

	/// RFC-BPR-0146 Keys and entries: Command-3, the switch, the entries.
	void test_layout_gestures()
	{
		const auto away = discuss_layout_facts{ .Remembered = discuss_layout::list };
		expect(decide_discuss_layout(away, discuss_gesture::choose) == discuss_layout_step{ .Enter = true, .Layout = discuss_layout::list },
			   "Command-3 from elsewhere opens the remembered layout and remembers nothing");
		const auto cards = discuss_layout_facts{ .Shown = true, .Showing = discuss_layout::cards, .Remembered = discuss_layout::cards };
		expect(decide_discuss_layout(cards, discuss_gesture::choose) == discuss_layout_step{ .Layout = discuss_layout::cards },
			   "Command-3 while Discuss shows changes nothing: it is not the switch (owner amendment, 2026-12-08)");
		const auto list = discuss_layout_facts{ .Shown = true, .Showing = discuss_layout::list, .Remembered = discuss_layout::list };
		expect(decide_discuss_layout(list, discuss_gesture::choose) == discuss_layout_step{ .Layout = discuss_layout::list }, "in List either");
		expect(decide_discuss_layout(cards, discuss_gesture::switch_to_list) == discuss_layout_step{ .Enter = true, .Layout = discuss_layout::list, .Remember = true },
			   "the switch shows and remembers its layout");
		expect(!decide_discuss_layout(cards, discuss_gesture::switch_to_cards).Enter && !decide_discuss_layout(cards, discuss_gesture::switch_to_cards).Remember,
			   "the switch on the layout shown changes nothing");
		expect(decide_discuss_layout(list, discuss_gesture::cards_entry) == discuss_layout_step{ .Enter = true, .Layout = discuss_layout::cards },
			   "a Discuss entry lands in Cards without remembering it");
		const auto rostered = decide_discuss_layout(cards, discuss_gesture::list_entry);
		expect(rostered.Enter && rostered.Layout == discuss_layout::list && !rostered.Remember && rostered.Finding,
			   "a Threads entry lands in List, remembers nothing and goes back on Esc");
	}

	/// AC04 and AC13, as amended 2026-12-08. Command-J toggles List and
	/// Cards in Discuss; from elsewhere it finds, and Esc goes back.
	void test_find_and_toggle()
	{
		const auto find = decide_discuss_layout(discuss_layout_facts{ .Remembered = discuss_layout::cards }, discuss_gesture::find);
		expect(find == discuss_layout_step{ .Enter = true, .Layout = discuss_layout::list, .FocusSearch = true, .Finding = true },
			   "Command-J from elsewhere opens List with the search, for a look Esc ends, remembering nothing");
		const auto cards = discuss_layout_facts{ .Shown = true, .Showing = discuss_layout::cards, .Remembered = discuss_layout::cards };
		expect(decide_discuss_layout(cards, discuss_gesture::find) == discuss_layout_step{ .Enter = true, .Layout = discuss_layout::list, .Remember = true },
			   "Command-J in Cards switches to List and remembers it, the keyboard staying in the list");
		const auto chosenList = discuss_layout_facts{ .Shown = true, .Showing = discuss_layout::list, .Remembered = discuss_layout::list };
		expect(decide_discuss_layout(chosenList, discuss_gesture::find) == discuss_layout_step{ .Enter = true, .Layout = discuss_layout::cards, .Remember = true },
			   "and in List back to Cards, remembered");
		const auto finding = discuss_layout_facts{ .Shown = true, .Showing = discuss_layout::list, .Remembered = discuss_layout::cards, .Finding = true };
		const auto toggled = decide_discuss_layout(finding, discuss_gesture::find);
		expect(toggled == discuss_layout_step{ .Enter = true, .Layout = discuss_layout::cards, .Remember = true },
			   "Command-J during a look toggles too: Cards, remembered, and the look is over");
		expect(decide_discuss_layout(finding, discuss_gesture::leave).Return && !decide_discuss_layout(finding, discuss_gesture::leave).Remember,
			   "Esc on an empty search goes back from the look");
		expect(!decide_discuss_layout(chosenList, discuss_gesture::leave).Return && !decide_discuss_layout(chosenList, discuss_gesture::leave).Enter,
			   "and in a List the reviewer chose, Esc has nowhere to go back to");
		expect(decide_discuss_layout(finding, discuss_gesture::choose).Finding, "Command-3 during the look changes nothing");
	}

	/// AC12, as amended 2026-12-08. The row acted on stays where it is
	/// where the list can scroll; where it cannot, it moves up and no blank
	/// space is made above the first row.
	void test_the_row_stays()
	{
		constexpr auto viewport = 500;
		// Room to scroll: a 200-high post closes above; the list scrolls by it.
		const auto above = keep_list_row(600, -200, 2'000, viewport);
		expect(above == discuss_list_scroll{ .Value = 400 }, "a post closing above scrolls the list by its height");
		// No room: only 120 scrolled, so the row moves up by the other 80.
		const auto top = keep_list_row(120, -200, 2'000, viewport);
		expect(top == discuss_list_scroll{ .Value = 0 }, "what cannot be scrolled moves the row up: no space above the first row");
		expect(discuss_list_range(top.Space, 2'000, viewport) == std::pair{ 0, 1'500 }, "the list never scrolls above its first row");
		// A list that fits its page does not scroll at all.
		const auto fits = keep_list_row(0, -200, 300, viewport);
		expect(fits.Value == 0 && discuss_list_range(fits.Space, 300, viewport).first == 0, "a list that fits makes no space above and does not scroll");
		// Below: nothing moves; at the end, space under the last row holds it.
		expect(keep_list_row(600, 0, 2'000, viewport) == discuss_list_scroll{ .Value = 600 }, "a post closing below changes nothing above it");
		const auto end = keep_list_row(1'400, 0, 1'600, viewport);
		expect(end == discuss_list_scroll{ .Value = 1'400, .Space = { .Bottom = 300 } }, "at the end the list keeps space under its last row");
		expect(spend_list_space(1'000, end.Space, 1'600, viewport).Bottom == 0, "that space goes once out of sight");
		expect(spend_list_space(1'300, end.Space, 1'600, viewport).Bottom == 300, "and stays while in sight");
	}

	/// The owner, 2026-12-08: going back and forth between two posts near
	/// the top walked the whole list down. Alternating any number of times
	/// never lets the scroll value go below the first row.
	void test_no_walk()
	{
		auto value = 0;
		for (auto round = 0; round < 50; ++round) {
			const auto kept = keep_list_row(value, round % 2 == 0 ? -120 : 0, 900, 500);
			expect(kept.Value >= 0, "the list never stands below its top");
			value = kept.Value;
		}
		expect(value == 0, "and after fifty presses near the top nothing has walked");
	}

	/// Owner amendment, 2026-12-09: both layouts start expanded, with Expand
	/// all and Collapse all.
	void test_expansion()
	{
		auto expansion = discuss_expansion{ };
		expect(discuss_thread_open(expansion, "a") && discuss_thread_open(expansion, "later"), "every thread starts open, one that arrives too");
		expansion = turn_discuss_thread(expansion, "a", false);
		expect(!discuss_thread_open(expansion, "a") && discuss_thread_open(expansion, "b"), "closing one closes only it");
		expansion = turn_discuss_thread(expansion, "a", true);
		expect(expansion == discuss_expansion{ }, "opening it again forgets it was turned");
		const auto threads = std::set<std::string>{ "a", "b" };
		expect(offer_discuss_expansion(expansion, threads) == discuss_expansion_offer{ .CollapseAll = true }, "all open: only Collapse all");
		expansion = expand_all_discuss(false);
		expect(!discuss_thread_open(expansion, "a") && !discuss_thread_open(expansion, "new"), "Collapse all closes every thread, and one that arrives");
		expect(offer_discuss_expansion(expansion, threads) == discuss_expansion_offer{ .ExpandAll = true }, "all closed: only Expand all");
		expansion = turn_discuss_thread(expansion, "b", true);
		expect(offer_discuss_expansion(expansion, threads) == discuss_expansion_offer{ .ExpandAll = true, .CollapseAll = true }, "some of each: both");
		expect(expand_all_discuss(true) == discuss_expansion{ }, "Expand all is the start again");
		expect(offer_discuss_expansion(expansion, { }) == discuss_expansion_offer{ }, "nothing shown, nothing offered");
	}

	/// Owner amendment, 2026-12-09: Next and Previous file stay in Discuss.
	void test_file_step()
	{
		expect(step_discuss_file(3U, std::nullopt, true) == 0U && step_discuss_file(3U, std::nullopt, false) == 2U, "from none, the first or the last");
		expect(step_discuss_file(3U, 0U, true) == 1U && step_discuss_file(3U, 2U, false) == 1U, "the next and the previous");
		expect(!step_discuss_file(3U, 2U, true).has_value() && !step_discuss_file(3U, 0U, false).has_value(), "the step stops at either end");
		expect(!step_discuss_file(0U, std::nullopt, true).has_value(), "no files, no step");
		expect(step_discuss_file(3U, 9U, true) == 0U, "a place past the end is none");
	}
}

namespace {
	/// Owner, 2026-12-09: "the top bar im talking about is the one for cards
	/// and tree under discuss". One bar, one order, in both layouts.
	void test_one_bar()
	{
		const auto items = discuss_bar_items();
		expect(items.size() == 15U && items.front() == discuss_bar_item::find && items.back() == discuss_bar_item::layout, "Find first, the layout switch last");
		const auto at = [&items](const discuss_bar_item aItem) { return std::ranges::find(items, aItem) - items.begin(); };
		expect(at(discuss_bar_item::collapse_all) + 1 == at(discuss_bar_item::expand_all) && at(discuss_bar_item::expand_all) + 1 == at(discuss_bar_item::layout),
			   "Collapse all and Expand all stand just before the switch, as Overview has them");
		expect(at(discuss_bar_item::label) < at(discuss_bar_item::show) && at(discuss_bar_item::only_new) < at(discuss_bar_item::hide_resolved), "the filters in one order");
		expect(std::set<discuss_bar_item>{ items.begin(), items.end() }.size() == items.size(), "each item once");
	}

	/// Owner, 2026-12-09: "Looks like cmd+f is free here can probably use that."
	void test_find_key()
	{
		expect(decide_find_key(false, true) == find_key_owner::discuss, "Command-F finds a thread in Discuss");
		expect(decide_find_key(false, false) == find_key_owner::source, "and in the file elsewhere");
		expect(decide_find_key(true, false) == find_key_owner::home && decide_find_key(true, true) == find_key_owner::home, "Home's filter while Home shows");
	}
}

auto main() -> int
{
	test_one_bar();
	test_find_key();
	test_layout_gestures();
	test_find_and_toggle();
	test_the_row_stays();
	test_no_walk();
	test_expansion();
	test_file_step();
	if (failures != 0) {
		return EXIT_FAILURE;
	}
	std::cout << "DISCUSS_LAYOUT_OK\n";
	return EXIT_SUCCESS;
}
