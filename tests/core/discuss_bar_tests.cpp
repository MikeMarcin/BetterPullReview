#include "bpr/core/discuss_bar.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <set>
#include <string>
#include <string_view>
#include <vector>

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

	[[nodiscard]] auto quick_of(const std::vector<discuss_filter>& aFilters) -> discuss_quick_filters
	{
		auto quick = discuss_quick_filters{ };
		for (const auto filter : aFilters) {
			quick = pin_quick_filter(quick, filter, true);
		}
		return quick;
	}

	[[nodiscard]] auto shown(const discuss_quick_filters& aQuick) -> std::vector<discuss_filter>
	{
		const auto filters = filters_of(aQuick);
		return { filters.begin(), filters.end() };
	}

	/// RFC-BPR-0146 Q7: a fresh profile's quick filters.
	void test_fresh_profile()
	{
		const auto fresh = default_discuss_quick_filters();
		expect(valid(fresh), "the default is a selection");
		expect(shown(fresh) == std::vector{ discuss_filter::only_new, discuss_filter::replies_to_you, discuss_filter::threads_you_are_in, discuss_filter::hide_resolved },
			   "Only new, Replies to you, Threads you're in and Hide resolved, in that order");
		expect(discuss_quick_filters_text(fresh) == "only-new,replies-to-you,threads-you-are-in,hide-resolved", "stored as stable IDs");
		expect(!is_quick(fresh, discuss_filter::hide_bots) && !is_quick(fresh, discuss_filter::label), "the rest are in the Filters menu");
	}

	/// Ticking adds at the end, unticking keeps the others' order, ⌥↑ and ⌥↓
	/// move by one and stop at the ends.
	void test_editing()
	{
		auto quick = quick_of({ discuss_filter::only_new, discuss_filter::hide_resolved });
		quick      = pin_quick_filter(quick, discuss_filter::label, true);
		expect(shown(quick) == std::vector{ discuss_filter::only_new, discuss_filter::hide_resolved, discuss_filter::label }, "a tick goes last");
		expect(pin_quick_filter(quick, discuss_filter::label, true) == quick, "ticking a ticked filter changes nothing");
		quick = pin_quick_filter(quick, discuss_filter::only_new, false);
		expect(shown(quick) == std::vector{ discuss_filter::hide_resolved, discuss_filter::label }, "an untick keeps the others' order");
		expect(valid(quick), "unticking leaves canonical storage");
		quick = move_quick_filter(quick, discuss_filter::label, -1);
		expect(shown(quick) == std::vector{ discuss_filter::label, discuss_filter::hide_resolved }, "Option-Up moves one place");
		expect(move_quick_filter(quick, discuss_filter::label, -1) == quick, "and stops at the start");
		expect(move_quick_filter(quick, discuss_filter::hide_resolved, 5) == quick, "and at the end");
		expect(move_quick_filter(quick, discuss_filter::file, 1) == quick, "a filter that is not quick does not move");
		auto every = discuss_quick_filters{ };
		for (const auto filter : every_discuss_filter) {
			every = pin_quick_filter(every, filter, true);
		}
		expect(every.Count == discuss_filter_count && valid(every), "all eight can be quick");
		expect(move_quick_filter(every, discuss_filter::file, -7).Filters.front() == discuss_filter::file, "the last moves to the first");
		expect(pin_quick_filter(every, static_cast<discuss_filter>(42), false) == every, "an unknown filter changes nothing");
	}

	/// Reading never fails: unknown and repeated IDs are dropped and counted.
	void test_reading()
	{
		expect(read_discuss_quick_filters("") == discuss_quick_filters_reading{ }, "empty is no quick filter");
		const auto fresh = default_discuss_quick_filters();
		expect(read_discuss_quick_filters(discuss_quick_filters_text(fresh)) == discuss_quick_filters_reading{ .Quick = fresh }, "the stored text reads back");
		const auto messy = read_discuss_quick_filters("file,bogus,only-new,file,,Label");
		expect(shown(messy.Quick) == std::vector{ discuss_filter::file, discuss_filter::only_new }, "the known IDs keep their places");
		expect(messy.Unknown == 3U && messy.Repeated == 1U, "an unknown, an empty and a wrongly cased entry; one repeat");
		expect(valid(messy.Quick), "what is read is a selection");
		auto longText = std::string{ "label," };
		while (longText.size() <= maximum_discuss_quick_filters_text) {
			longText += "x,";
		}
		const auto bounded = read_discuss_quick_filters(longText);
		expect(shown(bounded.Quick) == std::vector{ discuss_filter::label } && bounded.Unknown >= 1U, "past the bound the rest is one unknown entry");
		auto invalid       = fresh;
		invalid.Filters[1] = discuss_filter::only_new;
		expect(!valid(invalid), "a repeated filter is not a selection");
		auto loose        = fresh;
		loose.Filters[6U] = discuss_filter::file;
		expect(!valid(loose), "storage past the count must be canonical");
	}

	/// The bar: Find, the quick filters, Filters, a pill for each filter on
	/// and not quick, Clear filters while anything narrows.
	void test_plan()
	{
		auto       facts = discuss_bar_facts{ .Quick = default_discuss_quick_filters() };
		const auto idle  = plan_discuss_bar(facts);
		expect(idle.Quick == shown(default_discuss_quick_filters()) && idle.Pills.empty() && !idle.ClearFilters, "nothing on: the quick filters alone");
		facts.On[static_cast<std::size_t>(discuss_filter::only_new)]  = true;
		facts.On[static_cast<std::size_t>(discuss_filter::file)]      = true;
		facts.On[static_cast<std::size_t>(discuss_filter::hide_bots)] = true;
		const auto busy                                               = plan_discuss_bar(facts);
		expect(busy.Pills == std::vector{ discuss_filter::hide_bots, discuss_filter::file }, "a pill for each filter on and not quick, in the menu's order");
		expect(busy.ClearFilters, "Clear filters shows");
		facts.Quick     = discuss_quick_filters{ };
		const auto none = plan_discuss_bar(facts);
		expect(none.Quick.empty() && none.Pills.size() == 3U, "with no quick filter the bar is Find, Filters and the pills");
		expect(plan_discuss_bar(discuss_bar_facts{ .Finding = true }).ClearFilters, "Find holding words is something to clear");
		expect(plan_discuss_bar(discuss_bar_facts{ .Listing = true }).ClearFilters, "and so is a count's listing");
		auto broken             = discuss_bar_facts{ .Quick = default_discuss_quick_filters() };
		broken.Quick.Filters[1] = discuss_filter::only_new;
		expect(plan_discuss_bar(broken).Quick == std::vector{ discuss_filter::only_new, discuss_filter::threads_you_are_in, discuss_filter::hide_resolved },
			   "a selection that repeats a filter shows it once");
	}

	/// One bar, one order; two rows only when one does not fit.
	void test_rows()
	{
		const auto items = discuss_bar_items();
		expect(items.front() == discuss_bar_item::find && items.back() == discuss_bar_item::layout, "Find first, the layout switch last");
		const auto at = [&items](const discuss_bar_item aItem) { return std::ranges::find(items, aItem) - items.begin(); };
		expect(at(discuss_bar_item::quick_filters) < at(discuss_bar_item::filters) && at(discuss_bar_item::filters) < at(discuss_bar_item::pills)
				   && at(discuss_bar_item::pills) < at(discuss_bar_item::clear_filters) && at(discuss_bar_item::clear_filters) < at(discuss_bar_item::counts),
			   "the quick filters, Filters, the pills, Clear filters, then the counts");
		expect(at(discuss_bar_item::collapse_all) + 1 == at(discuss_bar_item::expand_all) && at(discuss_bar_item::expand_all) + 1 == at(discuss_bar_item::layout),
			   "Collapse all and Expand all stand just before the switch, as Overview has them");
		expect(std::set<discuss_bar_item>{ items.begin(), items.end() }.size() == items.size(), "each item once");
		expect(on_first_row(discuss_bar_item::find) && on_first_row(discuss_bar_item::counts) && on_first_row(discuss_bar_item::layout), "above: Find, the counts and the switch");
		expect(!on_first_row(discuss_bar_item::quick_filters) && !on_first_row(discuss_bar_item::filters) && !on_first_row(discuss_bar_item::pills)
				   && !on_first_row(discuss_bar_item::clear_filters),
			   "below: the quick filters, Filters, the pills and Clear filters");
		const auto widths = discuss_bar_widths{ .Available = 1000, .FindLeast = 200, .Filters = 500, .Trailing = 284, .Gap = 8 };
		expect(discuss_bar_rows(widths) == 1, "exactly fitting is one row");
		auto wider = widths;
		wider.Filters += 1;
		expect(discuss_bar_rows(wider) == 2, "one point more is two");
		expect(discuss_bar_rows(discuss_bar_widths{ .Available = 300, .FindLeast = 200, .Trailing = 92, .Gap = 8 }) == 1, "no filters at all needs no gap for them");
	}
}

auto main() -> int
{
	test_fresh_profile();
	test_editing();
	test_reading();
	test_plan();
	test_rows();
	if (failures != 0) {
		return EXIT_FAILURE;
	}
	std::cout << "DISCUSS_BAR_OK\n";
	return EXIT_SUCCESS;
}
