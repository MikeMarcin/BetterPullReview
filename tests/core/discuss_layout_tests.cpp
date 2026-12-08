#include "bpr/core/discuss_layout.hpp"

#include <cstdlib>
#include <iostream>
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

	/// AC12. The row acted on stays where it is.
	void test_the_row_stays()
	{
		constexpr auto viewport = 500;
		// Room to scroll: a 200-high thread closes above; the list scrolls by it.
		auto above = keep_list_row(600, -200, { }, 2'000, viewport);
		expect(above == discuss_list_scroll{ .Value = 400 }, "a thread closing above scrolls the list by its height");
		// No room: only 120 scrolled, so 80 becomes space above the first row.
		auto top = keep_list_row(120, -200, { }, 2'000, viewport);
		expect(top == discuss_list_scroll{ .Value = -80, .Space = { .Top = 80 } }, "what cannot be scrolled is space above the first row");
		expect(discuss_list_range(top.Space, 2'000, viewport) == std::pair{ -80, 1'500 }, "the list can scroll into that space");
		// A list that fits its page keeps the space: nothing scrolls.
		auto fits = keep_list_row(0, -200, { }, 300, viewport);
		expect(fits.Space.Top == 200 && discuss_list_range(fits.Space, 300, viewport) == std::pair{ -200, -200 }, "a list that fits keeps the space and does not scroll");
		expect(spend_list_space(-200, fits.Space, 300, viewport).Top == 200, "so the space stays");
		// Below: nothing moves; at the end, space under the last row holds it.
		expect(keep_list_row(600, 0, { }, 2'000, viewport) == discuss_list_scroll{ .Value = 600 }, "a thread closing below changes nothing above it");
		auto end = keep_list_row(1'400, 0, { }, 1'600, viewport);
		expect(end == discuss_list_scroll{ .Value = 1'400, .Space = { .Bottom = 300 } }, "at the end the list keeps space under its last row");
		expect(spend_list_space(1'000, end.Space, 1'600, viewport).Bottom == 0, "that space goes once out of sight");
		expect(spend_list_space(1'300, end.Space, 1'600, viewport).Bottom == 300, "and stays while in sight");
	}

	/// AC12. The space above only shrinks.
	void test_the_space_ratchets_down()
	{
		const auto space = discuss_list_space{ .Top = 80 };
		const auto down  = spend_list_space(-20, space, 2'000, 500);
		expect(down.Top == 20, "scrolling 60 down takes 60 off the space");
		expect(discuss_list_range(down, 2'000, 500).first == -20, "and scrolling back up stops short of it: it never comes back");
		expect(spend_list_space(300, down, 2'000, 500).Top == 0, "scrolling past it uses it all");
		expect(keep_list_row(-20, 0, down, 2'000, 500).Space.Top == 20, "a thread opening below leaves the space as it is");
	}
}

auto main() -> int
{
	test_layout_gestures();
	test_find_and_toggle();
	test_the_row_stays();
	test_the_space_ratchets_down();
	if (failures != 0) {
		return EXIT_FAILURE;
	}
	std::cout << "DISCUSS_LAYOUT_OK\n";
	return EXIT_SUCCESS;
}
