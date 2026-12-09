// [[BPR-1844]]. Discuss, Threads and Review's Comments open with the profile's
// last choice; each window keeps its own filters; the stored row degrades
// view by view. [[BPR-2492]], [[BPR-2494]]. Discuss's Fold bots, Replies to
// you and Threads you're in are remembered with them, and [[BPR-2504]]
// Threads' Hide bot threads.
#include "bpr/core/view_filter_memory.hpp"

#include <cstdlib>
#include <iostream>
#include <string_view>

namespace {
	using namespace bpr::core;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	constexpr auto only_new = view_filter_choice{ .OnlyNew = true, .HideResolved = false };
	constexpr auto hide     = view_filter_choice{ .OnlyNew = false, .HideResolved = true };
	constexpr auto both     = view_filter_choice{ .OnlyNew = true, .HideResolved = true };
	constexpr auto bots     = view_filter_choice{ .FoldBots = true };
	constexpr auto all      = view_filter_choice{ .OnlyNew = true, .HideResolved = true, .FoldBots = true };

	void test_opening()
	{
		const auto fresh = open_view_filters({ }, { });
		expect(fresh == view_filter_state{ }, "with nothing remembered every view opens unfiltered");

		const auto first = open_view_filters({ }, hide);
		expect(first.ReviewComments == hide && first.Discuss == view_filter_choice{ } && first.Threads == view_filter_choice{ },
			   "Review's Comments falls back to the first-filter preference; the others to nothing");

		auto defaults           = view_filter_defaults{ };
		defaults.Discuss        = only_new;
		defaults.Threads        = both;
		defaults.ReviewComments = view_filter_choice{ };
		const auto remembered   = open_view_filters(defaults, hide);
		expect(remembered.Discuss == only_new && remembered.Threads == both && remembered.ReviewComments == view_filter_choice{ },
			   "a remembered choice wins over the preference, even a choice of nothing filtered");
	}

	void test_choosing()
	{
		const auto state  = open_view_filters({ }, { });
		const auto chosen = choose_view_filter(state, filter_view::threads, only_new);
		expect(chosen.State.Threads == only_new && chosen.State.Discuss == view_filter_choice{ } && chosen.State.ReviewComments == view_filter_choice{ },
			   "a choice changes only its own view");
		expect(chosen.Remember == view_filter_remember{ .View = filter_view::threads, .Choice = only_new }, "and is remembered for that view");
		expect(filters_of(chosen.State, filter_view::threads) == only_new && filters_of(chosen.State, filter_view::discuss) == view_filter_choice{ },
			   "filters_of reads one view");

		const auto again = choose_view_filter(chosen.State, filter_view::threads, only_new);
		expect(again.State == chosen.State && again.Remember.has_value(), "choosing what the window shows is still remembered: the last to choose decides");

		const auto shown = present_view_filter(chosen.State, filter_view::threads, view_filter_choice{ });
		expect(shown.Threads == view_filter_choice{ }, "a change the window makes by itself is shown");

		const auto unknown = choose_view_filter(state, static_cast<filter_view>(9), both);
		expect(unknown.State == state && !unknown.Remember, "an unknown view changes nothing and remembers nothing");
	}

	void test_memory_is_per_view_last_writer()
	{
		// Window A opens, then window B; both from the same memory.
		auto       memory = view_filter_defaults{ };
		const auto a0     = open_view_filters(memory, { });
		const auto b0     = open_view_filters(memory, { });

		// A chooses on Discuss; B, which never saw that, chooses on Threads.
		const auto a1 = choose_view_filter(a0, filter_view::discuss, hide);
		memory        = remember(memory, *a1.Remember);
		const auto b1 = choose_view_filter(b0, filter_view::threads, both);
		memory        = remember(memory, *b1.Remember);
		expect(memory.Discuss == hide && memory.Threads == both && !memory.ReviewComments, "B's Threads choice does not undo A's Discuss choice");

		// Neither window's filters moved because of the other.
		expect(a1.State.Threads == view_filter_choice{ } && b1.State.Discuss == view_filter_choice{ }, "open windows keep their own filters");

		// B then chooses Discuss too: the last writer wins for that view.
		const auto b2 = choose_view_filter(b1.State, filter_view::discuss, only_new);
		memory        = remember(memory, *b2.Remember);
		expect(memory.Discuss == only_new && a1.State.Discuss == hide, "the memory takes B's later choice; A still shows its own");

		// A new window, or a pull request opened in any window, takes the memory.
		const auto c = open_view_filters(memory, { });
		expect(c.Discuss == only_new && c.Threads == both && c.ReviewComments == view_filter_choice{ }, "the next pull request opens with the memory");
	}

	/// [[BPR-2492]]. The owner, 2026-12-03: Fold bots is remembered between
	/// pull requests, "same as all other filter options".
	void test_fold_bots_is_remembered()
	{
		const auto chosen = choose_view_filter(open_view_filters({ }, { }), filter_view::discuss, view_filter_choice{ .HideResolved = true, .FoldBots = true });
		expect(chosen.State.Discuss.FoldBots && chosen.Remember && chosen.Remember->Choice.FoldBots, "choosing Fold bots in Discuss shows it and remembers it");
		const auto memory = remember({ }, *chosen.Remember);
		const auto next   = open_view_filters(memory, { });
		expect(next.Discuss == view_filter_choice{ .HideResolved = true, .FoldBots = true }, "the next pull request opens with Fold bots on");
		const auto read = read_view_filter_memory(stored_view_filter_memory(memory));
		expect(read.Defaults == memory && !read.Recovered, "and so does a relaunch");
		const auto off = remember(memory, *choose_view_filter(next, filter_view::discuss, view_filter_choice{ .HideResolved = true }).Remember);
		expect(!open_view_filters(off, { }).Discuss.FoldBots, "turned off, it is remembered off");
	}

	/// [[BPR-2494]]. Replies to you and Threads you're in, the same way.
	void test_replies_and_mine_are_remembered()
	{
		constexpr auto chosen = view_filter_choice{ .HideResolved = true, .RepliesToMe = true, .Mine = true };
		const auto     step   = choose_view_filter(open_view_filters({ }, { }), filter_view::discuss, chosen);
		expect(step.State.Discuss == chosen && step.Remember && step.Remember->Choice == chosen, "choosing them in Discuss shows them and remembers them");
		const auto memory = remember({ }, *step.Remember);
		expect(open_view_filters(memory, { }).Discuss == chosen, "the next pull request opens with them");
		expect(read_view_filter_memory(stored_view_filter_memory(memory)).Defaults == memory, "and so does a relaunch");
	}

	/// [[BPR-2504]]. Threads' Hide bot threads is remembered as the other
	/// filters are, for Threads alone.
	void test_hide_bot_threads_is_remembered()
	{
		constexpr auto chosen = view_filter_choice{ .HideResolved = true, .HideBots = true };
		const auto     step   = choose_view_filter(open_view_filters({ }, { }), filter_view::threads, chosen);
		expect(step.State.Threads == chosen && step.Remember && step.Remember->View == filter_view::threads && step.Remember->Choice == chosen,
			   "choosing it in Threads shows it and remembers it");
		expect(step.State.Discuss == view_filter_choice{ } && step.State.ReviewComments == view_filter_choice{ }, "and no other view takes it");
		const auto memory = remember({ }, *step.Remember);
		expect(open_view_filters(memory, { }).Threads == chosen, "the next pull request opens with it");
		expect(read_view_filter_memory(stored_view_filter_memory(memory)).Defaults == memory, "and so does a relaunch");
		const auto off = remember(memory, *choose_view_filter(open_view_filters(memory, { }), filter_view::threads, view_filter_choice{ .HideResolved = true }).Remember);
		expect(!open_view_filters(off, { }).Threads.HideBots, "turned off, it is remembered off");
		expect(!open_view_filters({ }, { }).Threads.HideBots, "a fresh profile shows bot threads");
	}

	void test_stored_form()
	{
		for (const auto choice : { view_filter_choice{ }, only_new, hide, both, bots, all, view_filter_choice{ .HideResolved = true, .FoldBots = true } }) {
			expect(read_stored_view_filter(stored_view_filter(choice)) == choice, "every choice round-trips through its stored value");
		}
		expect(stored_view_filter(both) == 3 && stored_view_filter(hide) == 2 && stored_view_filter(bots) == 4 && stored_view_filter(all) == 7, "the stored bits are fixed");
		expect(read_stored_view_filter(3) == both, "a value written before Fold bots was remembered reads with it off");
		constexpr auto replies = view_filter_choice{ .RepliesToMe = true };
		constexpr auto mine    = view_filter_choice{ .Mine = true };
		constexpr auto every   = view_filter_choice{ .OnlyNew = true, .HideResolved = true, .FoldBots = true, .RepliesToMe = true, .Mine = true };
		for (const auto choice : { replies, mine, every, view_filter_choice{ .HideResolved = true, .Mine = true } }) {
			expect(read_stored_view_filter(stored_view_filter(choice)) == choice, "Replies to you and Threads you're in round-trip too");
		}
		expect(stored_view_filter(replies) == 8 && stored_view_filter(mine) == 16 && stored_view_filter(every) == 31, "their bits are fixed");
		expect(read_stored_view_filter(7) == all, "a value written before they were remembered reads with them off");
		expect(read_stored_view_filter(31) == every, "a value written before Hide bot threads was remembered reads with it off");
		constexpr auto botsHidden = view_filter_choice{ .HideBots = true };
		constexpr auto threads    = view_filter_choice{ .OnlyNew = true, .HideResolved = true, .HideBots = true };
		for (const auto choice : { botsHidden, threads }) {
			expect(read_stored_view_filter(stored_view_filter(choice)) == choice, "Hide bot threads round-trips too");
		}
		expect(stored_view_filter(botsHidden) == 32 && stored_view_filter(threads) == 35, "its bit is fixed");
		expect(!read_stored_view_filter(128) && !read_stored_view_filter(-1), "a value no version wrote is unknown");

		auto defaults           = view_filter_defaults{ };
		defaults.Discuss        = both;
		defaults.ReviewComments = view_filter_choice{ };
		const auto row          = stored_view_filter_memory(defaults);
		expect(row.Version == view_filter_memory_version && row.Discuss == 3 && !row.Threads && row.ReviewComments == 0, "a view with nothing remembered is stored as none");
		const auto read = read_view_filter_memory(row);
		expect(read.Defaults == defaults && !read.Recovered && read.Writable, "the stored row reads back as the memory");
	}

	/// RFC-BPR-0146 ([[BPR-2576]]). Discuss's layout is remembered with its
	/// filters, as bit 6; a fresh profile and one from before it open Cards,
	/// and choosing a filter never changes it.
	void test_discuss_layout_is_remembered()
	{
		expect(open_view_filters({ }, { }).Discuss.Layout == discuss_layout::cards, "a fresh profile opens Discuss in Cards");
		expect(read_stored_view_filter(31)->Layout == discuss_layout::cards, "a value written before the layout reads as Cards");
		const auto list = view_filter_choice{ .OnlyNew = true, .Layout = discuss_layout::list };
		expect(stored_view_filter(list) == 65 && read_stored_view_filter(65) == list, "the List layout is bit 6 and round-trips");

		auto       state  = open_view_filters({ }, { });
		const auto chosen = choose_discuss_layout(state, discuss_layout::list);
		expect(chosen.State.Discuss.Layout == discuss_layout::list && chosen.Remember
				   && chosen.Remember->View == filter_view::discuss && chosen.Remember->Choice.Layout == discuss_layout::list,
			   "choosing List shows it and remembers it with Discuss's filters");
		state           = chosen.State;
		const auto only = choose_view_filter(state, filter_view::discuss, view_filter_choice{ .OnlyNew = true });
		expect(only.State.Discuss.Layout == discuss_layout::list && only.Remember->Choice == list, "a Discuss filter keeps the layout shown");
		const auto other = choose_view_filter(state, filter_view::threads, view_filter_choice{ .Layout = discuss_layout::list });
		expect(other.State.Threads.Layout == discuss_layout::cards && other.State.Discuss.Layout == discuss_layout::list, "no other view holds a layout");
		const auto memory = remember({ }, *only.Remember);
		expect(read_view_filter_memory(stored_view_filter_memory(memory)).Defaults == memory && open_view_filters(memory, { }).Discuss.Layout == discuss_layout::list,
			   "the next window opens the remembered layout, across a relaunch");
	}

	void test_damaged_and_versioned_rows()
	{
		const auto none = read_view_filter_memory(std::nullopt);
		expect(none == view_filter_memory_read{ }, "nothing stored reads as nothing remembered, writable");

		auto damaged     = stored_view_filter_row{ };
		damaged.Discuss  = 128;
		damaged.Threads  = 1;
		const auto mixed = read_view_filter_memory(damaged);
		expect(!mixed.Defaults.Discuss && mixed.Defaults.Threads == only_new && mixed.Recovered && mixed.Writable,
			   "an unknown value leaves only its own view with nothing remembered, and is reported");

		auto       older = stored_view_filter_row{ .Version = 0, .Discuss = 3, .Threads = 3, .ReviewComments = 3 };
		const auto o     = read_view_filter_memory(older);
		expect(o.Defaults == view_filter_defaults{ } && o.Recovered && o.Writable, "a version older than any known reads as nothing remembered and is rewritten");

		auto       newer = stored_view_filter_row{ .Version = view_filter_memory_version + 1, .Discuss = 3 };
		const auto n     = read_view_filter_memory(newer);
		expect(n.Defaults == view_filter_defaults{ } && !n.Writable && !n.Recovered, "a newer build's row is read as nothing and kept for that build");
	}
}

auto main() -> int
{
	test_opening();
	test_choosing();
	test_memory_is_per_view_last_writer();
	test_fold_bots_is_remembered();
	test_replies_and_mine_are_remembered();
	test_hide_bot_threads_is_remembered();
	test_stored_form();
	test_discuss_layout_is_remembered();
	test_damaged_and_versioned_rows();
	std::cout << "view filter memory: ok\n";
	return EXIT_SUCCESS;
}
