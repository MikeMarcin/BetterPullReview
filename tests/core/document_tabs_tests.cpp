#include "bpr/core/document_tabs.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {
	using namespace bpr::core;

	void expect(const bool aCondition, const char* const aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(1);
		}
	}

	template <typename T>
	auto identity(const std::uint8_t aByte, const std::uint8_t aSecond = 0U) -> T
	{
		auto bytes = std::array<std::uint8_t, 32>{ };
		bytes[0]   = aByte;
		bytes[1]   = aSecond;
		return T{ bytes };
	}

	auto file(const std::uint8_t aByte) -> file_identity
	{
		return identity<file_identity>(aByte, 0xF1U);
	}

	auto oid(const char aDigit) -> git_commit_oid
	{
		return *parse_git_commit_oid(std::string(40U, aDigit));
	}

	/// \brief An exact pair of one pull request: its base at `aBase` and its
	/// head at `aHead`, in epoch ordinals.
	auto pair(const std::int64_t aBase, const std::int64_t aHead, const std::uint8_t aAuthority = 1U) -> comparison_pair
	{
		const auto scope       = identity<pull_request_authority_scope_id>(aAuthority);
		const auto incarnation = identity<epoch_catalog_incarnation_id>(2U);
		return {
			.Left  = { { scope, incarnation, comparison_anchor_kind::epoch_base, epoch_ordinal{ aBase }, { } }, oid(static_cast<char>('0' + aBase)), anchor_availability::available },
			.Right = { { scope, incarnation, comparison_anchor_kind::epoch_head, epoch_ordinal{ aHead }, { } }, oid(static_cast<char>('a' + aHead)), anchor_availability::available },
		};
	}

	auto line(const std::uint8_t aComparison, const std::uint32_t aLine) -> semantic_selection
	{
		const auto comparison = identity<file_comparison_digest>(aComparison, 0xC0U);
		return { .Comparison    = comparison,
				 .Kind          = semantic_selection_kind::line,
				 .PreferredLine = { .Comparison = comparison, .Side = diff_side::right, .Line = aLine },
				 .Segment       = std::nullopt,
				 .Group         = std::nullopt };
	}

	auto open(document_tabs_state& aState, const document_tab_intent& aIntent) -> document_tabs_output
	{
		return transition(aState, aIntent);
	}

	/// \brief Completes the load in force as ready, as the host would.
	void present(document_tabs_state& aState, const document_tabs_output& aOutput)
	{
		expect(aOutput.Load.has_value(), "fixture: the gesture loaded a view");
		expect(complete_view(aState, aOutput.Load->Request, document_tab_view_outcome::ready).Reason == document_tab_reason::none,
			   "fixture: the load in force completes");
	}

	auto active(const document_tabs_state& aState) -> const document_tab&
	{
		const auto* const tab = find_tab(aState, *aState.Active);
		expect(tab != nullptr, "fixture: the active tab exists");
		return *tab;
	}

	auto ids(const document_tabs_state& aState) -> std::vector<std::uint64_t>
	{
		auto result = std::vector<std::uint64_t>{ };
		for (const auto& tab : aState.Tabs) {
			result.push_back(tab.Id.value());
		}
		return result;
	}

	void test_nothing_opens_before_the_window_has_a_comparison()
	{
		auto state = document_tabs_state{ };
		expect(open(state, open_in_active_tab_intent{ file(1) }).Reason == document_tab_reason::no_window_comparison
				   && state.Tabs.empty(),
			   "a file click before the pull request's first comparison opens no tab");
		expect(open(state, select_tab_comparison_intent{ pair(1, 2) }).Reason == document_tab_reason::no_window_comparison,
			   "no tab comparison exists before the window's");
		auto invalid               = pair(1, 2);
		invalid.Right.Availability = anchor_availability::unavailable;
		expect(open(state, set_window_comparison_intent{ invalid }).Reason == document_tab_reason::invalid_comparison
				   && !state.WindowComparison,
			   "an unavailable anchor is never the window's comparison");
		const auto accepted = open(state, set_window_comparison_intent{ pair(1, 2) });
		expect(accepted.Changed && !accepted.Load && state.WindowComparison == pair(1, 2),
			   "the first accepted comparison becomes the window's, and loads nothing");
		expect(open(state, set_window_comparison_intent{ pair(1, 2) }) == document_tabs_output{ },
			   "the same comparison again changes nothing");
	}

	void test_clicking_a_file_reuses_the_active_tab()
	{
		auto state = document_tabs_state{ };
		static_cast<void>(open(state, set_window_comparison_intent{ pair(1, 2) }));
		const auto first = open(state, open_in_active_tab_intent{ file(1) });
		expect(first.Changed && first.Load && state.Tabs.size() == 1U && state.Active == state.Tabs[0].Id
				   && first.Load->Tab == state.Tabs[0].Id && first.Load->View.File == file(1)
				   && first.Load->View.Comparison == pair(1, 2) && !first.Load->View.Selection,
			   "opening the first file creates the initial tab on the window's comparison and loads it");
		expect(open(state, open_in_active_tab_intent{ file_identity{ } }).Reason == document_tab_reason::invalid_file,
			   "an invalid file identity is refused");
		present(state, first);
		expect(observe_reading_position(state, first.Load->Request, line(1, 40)).Changed, "the presented view reports its reading");
		const auto second = open(state, open_in_active_tab_intent{ file(2) });
		expect(state.Tabs.size() == 1U && active(state).View.File == file(2) && !active(state).View.Selection
				   && active(state).View.Comparison == pair(1, 2) && second.Load && second.Load->View.File == file(2),
			   "clicking another file reuses the active tab, keeps its comparison and starts at the file's initial position");
		present(state, second);
		expect(open(state, open_in_active_tab_intent{ file(2) }) == document_tabs_output{ },
			   "clicking the shown file again changes nothing");
	}

	void test_open_in_new_tab_is_a_background_tab_on_the_window_comparison()
	{
		auto state = document_tabs_state{ };
		static_cast<void>(open(state, set_window_comparison_intent{ pair(1, 2) }));
		const auto first = open(state, open_in_active_tab_intent{ file(1) });
		present(state, first);
		static_cast<void>(open(state, select_tab_comparison_intent{ pair(1, 3) }));
		const auto shown = state.Active;
		static_cast<void>(open(state, open_in_new_tab_intent{ file(2) }));
		const auto background = open(state, open_in_new_tab_intent{ file(3) });
		expect(background.Changed && !background.Load && state.Active == shown && state.Tabs.size() == 3U,
			   "Open in New Tab adds a tab without changing or reloading the active one");
		expect(state.Tabs[1].View.File == file(3) && state.Tabs[2].View.File == file(2),
			   "each new background tab sits just after the active tab");
		expect(state.Tabs[1].View.Comparison == *state.WindowComparison && state.Tabs[1].State == document_tab_view_state::idle,
			   "a new tab takes the window's comparison and stays idle until it is shown");
		expect(ids(state) == std::vector<std::uint64_t>{ 1U, 3U, 2U }, "tab identities are never reused and never reorder");
	}

	void test_the_active_tab_carries_the_window_comparison_only_while_it_shares_it()
	{
		auto state = document_tabs_state{ };
		static_cast<void>(open(state, set_window_comparison_intent{ pair(1, 2) }));
		present(state, open(state, open_in_active_tab_intent{ file(1) }));
		static_cast<void>(open(state, open_in_new_tab_intent{ file(1) }));
		const auto sibling = state.Tabs[1].Id;
		const auto moved   = open(state, select_tab_comparison_intent{ pair(1, 3) });
		expect(moved.Load && state.WindowComparison == pair(1, 3) && active(state).View.Comparison == pair(1, 3)
				   && !has_own_comparison(state, active(state)),
			   "a tab on the window's comparison carries the window with it");
		expect(find_tab(state, sibling)->View.Comparison == pair(1, 2) && has_own_comparison(state, *find_tab(state, sibling)),
			   "a sibling keeps its exact pair, and now says it has its own");
		present(state, open(state, activate_tab_intent{ sibling }));
		static_cast<void>(open(state, select_tab_comparison_intent{ pair(2, 3) }));
		expect(state.WindowComparison == pair(1, 3) && active(state).View.Comparison == pair(2, 3),
			   "a tab with its own pair changes alone");
		expect(open(state, select_tab_comparison_intent{ pair(1, 2, 7U) }).Reason == document_tab_reason::invalid_comparison,
			   "a pair from another pull request is refused");
	}

	void test_two_tabs_on_one_file_stay_distinct_and_exact()
	{
		auto state = document_tabs_state{ };
		static_cast<void>(open(state, set_window_comparison_intent{ pair(1, 3) }));
		present(state, open(state, open_in_active_tab_intent{ file(4) }));
		const auto first = *state.Active;
		present(state, open(state, duplicate_tab_intent{ first }));
		const auto second = *state.Active;
		present(state, open(state, select_tab_comparison_intent{ pair(1, 2) }));
		expect(first != second && find_tab(state, first)->View.File == find_tab(state, second)->View.File,
			   "two tabs name one file");
		expect(find_tab(state, first)->View.Comparison == pair(1, 3) && find_tab(state, second)->View.Comparison == pair(1, 2),
			   "each keeps its own exact pair");
		const auto beforeRefresh = state.Tabs;
		const auto shown         = state.Pending ? state.Pending->Request : state.Presented->Request;
		const auto refreshed     = reload_active(state);
		expect(refreshed.Load && refreshed.Load->Tab == second && refreshed.Load->View == beforeRefresh[1].View
				   && state.Tabs[0].View == beforeRefresh[0].View && state.Tabs[1].View == beforeRefresh[1].View,
			   "a refresh reloads the active tab's exact view and changes no tab's pair or file");
		expect(complete_view(state, shown, document_tab_view_outcome::ready).Reason == document_tab_reason::stale_view,
			   "the view shown before the refresh can no longer complete");
		present(state, refreshed);
		const auto back = open(state, activate_tab_intent{ first });
		expect(back.Load && back.Load->Tab == first && back.Load->View.Comparison == pair(1, 3),
			   "switching loads exactly the tab's own pair");
		const auto saved     = persisted(state);
		auto       restarted = document_tabs_state{ };
		const auto restored  = restore(restarted, *saved);
		expect(restored.Load && restarted.Tabs.size() == 2U && restarted.Tabs[0].View.Comparison == pair(1, 3)
				   && restarted.Tabs[1].View.Comparison == pair(1, 2) && restarted.Tabs[0].View.File == file(4)
				   && restarted.Tabs[1].View.File == file(4) && restarted.Active == restarted.Tabs[0].Id,
			   "the two views of one file survive a restart distinct and exact");
	}

	/// [[BPR-1478]]. The reviewer chose another file in Review, and the
	/// refresh landed before the active tab took it.
	void test_a_refresh_presents_a_file_chosen_after_the_tab_took_its_view()
	{
		auto state = document_tabs_state{ };
		static_cast<void>(open(state, set_window_comparison_intent{ pair(1, 2) }));
		const auto first = open(state, open_in_active_tab_intent{ file(1) });
		present(state, first);
		static_cast<void>(observe_reading_position(state, first.Load->Request, line(1, 12)));
		static_cast<void>(open(state, open_in_new_tab_intent{ file(3) }));
		const auto before = state.Tabs;
		const auto saved  = persisted(state);
		expect(observe_file_choice(state, file(2)) == document_tabs_output{ } && state.Tabs == before && !state.Pending
				   && persisted(state) == saved,
			   "a chosen file changes no tab, loads nothing and is not persisted until the tab takes it");
		const auto refreshed = reload_active(state);
		expect(refreshed.Load && refreshed.Load->Tab == before[0].Id && refreshed.Load->View.File == file(2)
				   && !refreshed.Load->View.Selection && refreshed.Load->View.Comparison == pair(1, 2)
				   && active(state).View == refreshed.Load->View && state.Tabs[1].View == before[1].View,
			   "a refresh presents the later choice at its initial position on the tab's pair, and no other tab changes");
		present(state, refreshed);
		const auto again = reload_active(state);
		expect(again.Load && again.Load->View == active(state).View && again.Load->View.File == file(2),
			   "the choice is taken once: the next refresh reloads the tab's own view");
		present(state, again);
		expect(observe_file_choice(state, file_identity{ }).Reason == document_tab_reason::invalid_file && !state.Chosen,
			   "an invalid file is no choice");
		static_cast<void>(observe_file_choice(state, file(1)));
		static_cast<void>(observe_file_choice(state, file(2)));
		const auto shown = reload_active(state);
		expect(!state.Chosen && shown.Load && shown.Load->View.File == file(2),
			   "choosing the shown file last leaves the tab's own view the latest");
		present(state, shown);
	}

	/// [[BPR-1478]]. A choice is retired by the tab taking it or by a later
	/// tab gesture; only the reviewer's latest gesture is presented.
	void test_a_file_choice_gives_way_to_the_tab_taking_it_and_to_later_tab_gestures()
	{
		auto state = document_tabs_state{ };
		static_cast<void>(open(state, set_window_comparison_intent{ pair(1, 2) }));
		present(state, open(state, open_in_active_tab_intent{ file(1) }));
		static_cast<void>(observe_file_choice(state, file(2)));
		present(state, open(state, open_in_active_tab_intent{ file(2) }));
		expect(!state.Chosen && active(state).View.File == file(2), "the tab taking the chosen file retires the choice");
		static_cast<void>(open(state, open_in_new_tab_intent{ file(3) }));
		static_cast<void>(observe_file_choice(state, file(4)));
		present(state, open(state, activate_tab_intent{ state.Tabs[1].Id }));
		const auto switched = reload_active(state);
		expect(!state.Chosen && switched.Load && switched.Load->View.File == file(3) && state.Tabs[0].View.File == file(2),
			   "a tab switch after the choice is later: the refresh presents the switched-to tab, and no tab takes the choice");
		present(state, switched);
		static_cast<void>(observe_file_choice(state, file(4)));
		static_cast<void>(open(state, close_tab_intent{ *state.Active }));
		expect(!state.Chosen && active(state).View.File == file(2), "closing the active tab retires its choice");
		static_cast<void>(observe_file_choice(state, file(4)));
		static_cast<void>(open(state, close_tab_intent{ *state.Active }));
		expect(!state.Chosen && state.Tabs.empty() && reload_active(state).Reason == document_tab_reason::no_active_tab,
			   "with no tab left there is no choice to present");
	}

	/// [[BPR-1478]]. A refresh that moves the head reloads the active tab for
	/// its new comparison; that load presents the choice too, so the choice
	/// does not outlive it.
	void test_a_comparison_accepted_for_the_active_tab_presents_the_choice()
	{
		auto state = document_tabs_state{ };
		static_cast<void>(open(state, set_window_comparison_intent{ pair(1, 2) }));
		const auto first = open(state, open_in_active_tab_intent{ file(1) });
		present(state, first);
		static_cast<void>(observe_reading_position(state, first.Load->Request, line(1, 12)));
		static_cast<void>(observe_file_choice(state, file(2)));
		const auto moved = open(state, select_tab_comparison_intent{ pair(1, 3) });
		expect(moved.Load && moved.Load->View.File == file(2) && moved.Load->View.Comparison == pair(1, 3) && !moved.Load->View.Selection
				   && !state.Chosen,
			   "the comparison's load presents the chosen file on the new pair");
		present(state, moved);
		const auto refreshed = reload_active(state);
		expect(refreshed.Load && refreshed.Load->View == active(state).View && refreshed.Load->View.File == file(2),
			   "a later refresh reloads the tab's own view: the choice was taken");
	}

	void test_duplicate_copies_the_exact_view_and_activates_it()
	{
		auto state = document_tabs_state{ };
		static_cast<void>(open(state, set_window_comparison_intent{ pair(1, 2) }));
		const auto first = open(state, open_in_active_tab_intent{ file(5) });
		present(state, first);
		static_cast<void>(observe_reading_position(state, first.Load->Request, line(5, 120)));
		static_cast<void>(open(state, open_in_new_tab_intent{ file(6) }));
		const auto source    = *state.Active;
		const auto duplicate = open(state, duplicate_tab_intent{ source });
		expect(duplicate.Load && state.Tabs.size() == 3U && state.Tabs[1].Id == *state.Active && state.Active != source
				   && state.Tabs[1].View == find_tab(state, source)->View && duplicate.Load->View.Selection == line(5, 120),
			   "Duplicate Tab opens and activates the exact file, pair and reading position beside its source");
		expect(open(state, duplicate_tab_intent{ document_tab_id{ 99U } }).Reason == document_tab_reason::unknown_tab,
			   "an unknown tab cannot be duplicated");
	}

	void test_closing_follows_the_neighbour_rule()
	{
		auto state = document_tabs_state{ };
		static_cast<void>(open(state, set_window_comparison_intent{ pair(1, 2) }));
		present(state, open(state, open_in_active_tab_intent{ file(1) }));
		static_cast<void>(open(state, open_in_new_tab_intent{ file(4) }));
		static_cast<void>(open(state, open_in_new_tab_intent{ file(3) }));
		static_cast<void>(open(state, open_in_new_tab_intent{ file(2) }));
		// Order: 1, 2, 3, 4 by file.
		present(state, open(state, activate_tab_intent{ state.Tabs[1].Id }));
		const auto closed = open(state, close_tab_intent{ *state.Active });
		expect(closed.Load && state.Tabs.size() == 3U && active(state).View.File == file(3),
			   "closing the active tab selects its next neighbour");
		present(state, closed);
		present(state, open(state, activate_tab_intent{ state.Tabs[2].Id }));
		const auto last = open(state, close_tab_intent{ *state.Active });
		expect(last.Load && active(state).View.File == file(3), "closing the last tab selects its previous neighbour");
		present(state, last);
		const auto inactive = open(state, close_tab_intent{ state.Tabs[0].Id });
		expect(inactive.Changed && !inactive.Load && active(state).View.File == file(3),
			   "closing an inactive tab leaves the active one as it is");
		const auto final = open(state, close_tab_intent{ *state.Active });
		expect(reload_active(state).Reason == document_tab_reason::no_active_tab, "a refresh with no tab loads nothing");
		expect(final.Changed && !final.Load && state.Tabs.empty() && !state.Active && state.WindowComparison == pair(1, 2),
			   "closing the final tab leaves the pull request open, with its comparison and no tab");
		expect(persisted(state)->Tabs.empty() && !persisted(state)->Active, "an empty collection persists with no active tab");
		expect(open(state, close_tab_intent{ document_tab_id{ 1U } }).Reason == document_tab_reason::unknown_tab,
			   "a closed tab cannot be closed again");
	}

	void test_close_others_activate_and_adjacent()
	{
		auto state = document_tabs_state{ };
		static_cast<void>(open(state, set_window_comparison_intent{ pair(1, 2) }));
		present(state, open(state, open_in_active_tab_intent{ file(1) }));
		static_cast<void>(open(state, open_in_new_tab_intent{ file(3) }));
		static_cast<void>(open(state, open_in_new_tab_intent{ file(2) }));
		expect(open(state, activate_tab_intent{ *state.Active }) == document_tabs_output{ }, "activating the active tab changes nothing");
		const auto next = open(state, activate_adjacent_tab_intent{ change_navigation_direction::next });
		expect(next.Load && active(state).View.File == file(2), "Ctrl+Tab activates the next tab");
		static_cast<void>(open(state, activate_adjacent_tab_intent{ change_navigation_direction::next }));
		const auto wrapped = open(state, activate_adjacent_tab_intent{ change_navigation_direction::next });
		expect(wrapped.Load && active(state).View.File == file(1), "Ctrl+Tab wraps from the last tab to the first");
		static_cast<void>(open(state, activate_adjacent_tab_intent{ change_navigation_direction::previous }));
		expect(active(state).View.File == file(3), "Ctrl+Shift+Tab wraps from the first tab to the last");
		const auto kept   = state.Tabs[1].Id;
		const auto others = open(state, close_other_tabs_intent{ kept });
		expect(others.Load && state.Tabs.size() == 1U && state.Active == kept, "Close Others keeps and activates the named tab");
		expect(open(state, activate_adjacent_tab_intent{ change_navigation_direction::next }) == document_tabs_output{ },
			   "one tab has no neighbour to move to");
		expect(open(state, close_other_tabs_intent{ kept }) == document_tabs_output{ }, "Close Others with one tab changes nothing");
	}

	void test_the_tab_menu_moves_pairs_between_a_tab_and_the_window()
	{
		auto state = document_tabs_state{ };
		static_cast<void>(open(state, set_window_comparison_intent{ pair(1, 2) }));
		present(state, open(state, open_in_active_tab_intent{ file(1) }));
		static_cast<void>(open(state, open_in_new_tab_intent{ file(2) }));
		const auto other = state.Tabs[1].Id;
		present(state, open(state, activate_tab_intent{ other }));
		present(state, open(state, select_tab_comparison_intent{ pair(2, 3) }));
		expect(state.WindowComparison == pair(2, 3), "fixture: the active tab carried the window to 2..3");
		const auto first = state.Tabs[0].Id;
		expect(has_own_comparison(state, *find_tab(state, first)), "fixture: the first tab kept 1..2 and has its own pair");
		const auto made = open(state, make_tab_comparison_window_intent{ first });
		expect(made.Changed && !made.Load && state.WindowComparison == pair(1, 2)
				   && find_tab(state, other)->View.Comparison == pair(2, 3),
			   "making a tab's pair the window's changes only what new tabs take");
		static_cast<void>(open(state, open_in_new_tab_intent{ file(3) }));
		expect(state.Tabs[2].View.Comparison == pair(1, 2), "the next new tab takes the pair made the window's");
		const auto returned = open(state, return_tab_to_window_comparison_intent{ other });
		expect(returned.Load && active(state).View.Comparison == pair(1, 2) && !has_own_comparison(state, active(state)),
			   "returning the active tab to the window's comparison reloads it on that pair");
		expect(open(state, return_tab_to_window_comparison_intent{ other }) == document_tabs_output{ },
			   "a tab already on the window's comparison is unchanged");
	}

	void test_late_work_cannot_reach_another_tab()
	{
		auto state = document_tabs_state{ };
		static_cast<void>(open(state, set_window_comparison_intent{ pair(1, 2) }));
		const auto a = open(state, open_in_active_tab_intent{ file(1) });
		static_cast<void>(open(state, open_in_new_tab_intent{ file(2) }));
		const auto b = open(state, activate_tab_intent{ state.Tabs[1].Id });
		expect(complete_view(state, a.Load->Request, document_tab_view_outcome::ready).Reason == document_tab_reason::stale_view
				   && state.Tabs[0].State == document_tab_view_state::idle && state.Tabs[1].State == document_tab_view_state::loading,
			   "tab A's late completion is refused while B loads, and neither tab changes");
		expect(observe_reading_position(state, a.Load->Request, line(1, 9)).Reason == document_tab_reason::stale_view
				   && !state.Tabs[0].View.Selection && !state.Tabs[1].View.Selection,
			   "A's late reading reaches no tab");
		expect(observe_reading_position(state, b.Load->Request, line(2, 9)).Reason == document_tab_reason::stale_view,
			   "a reading before the load completes is refused");
		const auto again = open(state, activate_tab_intent{ state.Tabs[0].Id });
		expect(complete_view(state, b.Load->Request, document_tab_view_outcome::ready).Reason == document_tab_reason::stale_view,
			   "B's completion after switching back to A is refused");
		expect(complete_view(state, again.Load->Request, document_tab_view_outcome::ready).Reason == document_tab_reason::none
				   && state.Tabs[0].State == document_tab_view_state::ready,
			   "A's own newer load completes");
		expect(complete_view(state, again.Load->Request, document_tab_view_outcome::ready).Reason == document_tab_reason::stale_view,
			   "a duplicate completion is refused");
		const auto closing = open(state, activate_tab_intent{ state.Tabs[1].Id });
		static_cast<void>(open(state, close_tab_intent{ state.Tabs[1].Id }));
		expect(complete_view(state, closing.Load->Request, document_tab_view_outcome::ready).Reason == document_tab_reason::stale_view,
			   "a closed loading tab's completion reaches nothing");
	}

	void test_an_unavailable_view_says_so_and_is_never_retargeted()
	{
		auto state = document_tabs_state{ };
		static_cast<void>(open(state, set_window_comparison_intent{ pair(1, 2) }));
		const auto load   = open(state, open_in_active_tab_intent{ file(1) });
		const auto before = active(state).View;
		const auto result = complete_view(state, load.Load->Request, document_tab_view_outcome::unavailable);
		expect(result.Changed && active(state).State == document_tab_view_state::unavailable && active(state).View == before
				   && state.WindowComparison == pair(1, 2),
			   "an unavailable exact view stays on its tab with its pair and file");
		expect(observe_reading_position(state, load.Load->Request, line(1, 3)).Reason == document_tab_reason::stale_view,
			   "an unavailable view reports no reading");
		const auto retry = open(state, open_in_active_tab_intent{ file(1) });
		expect(retry.Load && retry.Load->View == before, "clicking the file again retries the same exact view");
	}

	void test_the_reading_position_is_the_presented_views()
	{
		auto state = document_tabs_state{ };
		static_cast<void>(open(state, set_window_comparison_intent{ pair(1, 2) }));
		const auto load = open(state, open_in_active_tab_intent{ file(1) });
		present(state, load);
		expect(observe_reading_position(state, load.Load->Request, line(1, 12)).Changed && active(state).View.Selection == line(1, 12),
			   "the presented tab adopts its reading position");
		expect(observe_reading_position(state, load.Load->Request, line(1, 12)) == document_tabs_output{ },
			   "the same reading changes nothing");
		auto broken                     = line(1, 13);
		broken.PreferredLine.Comparison = identity<file_comparison_digest>(9U, 9U);
		expect(observe_reading_position(state, load.Load->Request, broken).Reason == document_tab_reason::invalid_position
				   && active(state).View.Selection == line(1, 12),
			   "an incoherent reading is refused");
		expect(observe_reading_position(state, load.Load->Request, std::nullopt).Changed && !active(state).View.Selection,
			   "a cleared selection is a reading too");
	}

	void test_the_collection_is_bounded()
	{
		auto state = document_tabs_state{ };
		static_cast<void>(open(state, set_window_comparison_intent{ pair(1, 2) }));
		present(state, open(state, open_in_active_tab_intent{ file(1) }));
		for (std::uint8_t index = 2U; state.Tabs.size() < maximum_document_tabs; ++index) {
			expect(open(state, open_in_new_tab_intent{ file(index) }).Changed, "fixture: tabs open up to the bound");
		}
		expect(open(state, open_in_new_tab_intent{ file(200) }).Reason == document_tab_reason::tab_limit
				   && state.Tabs.size() == maximum_document_tabs,
			   "a tab past the bound is refused");
		expect(open(state, duplicate_tab_intent{ *state.Active }).Reason == document_tab_reason::tab_limit,
			   "a duplicate past the bound is refused");
		expect(open(state, open_in_active_tab_intent{ file(201) }).Load.has_value(), "the active tab still takes another file");
	}

	void test_restoration_keeps_order_active_pairs_positions_and_the_window()
	{
		auto state = document_tabs_state{ };
		static_cast<void>(open(state, set_window_comparison_intent{ pair(1, 2) }));
		const auto first = open(state, open_in_active_tab_intent{ file(1) });
		present(state, first);
		static_cast<void>(observe_reading_position(state, first.Load->Request, line(1, 30)));
		static_cast<void>(open(state, open_in_new_tab_intent{ file(3) }));
		static_cast<void>(open(state, open_in_new_tab_intent{ file(2) }));
		present(state, open(state, activate_tab_intent{ state.Tabs[2].Id }));
		present(state, open(state, select_tab_comparison_intent{ pair(2, 3) }));
		static_cast<void>(open(state, make_tab_comparison_window_intent{ state.Tabs[0].Id }));
		const auto saved = persisted(state);
		expect(saved && valid(*saved) && saved->Tabs.size() == 3U && saved->Active == 2U && saved->WindowComparison == pair(1, 2)
				   && saved->Tabs[0].Selection == line(1, 30) && saved->Tabs[2].Comparison == pair(2, 3),
			   "the persisted collection holds order, active tab, pairs, readings and the window's comparison");
		auto later          = document_tabs_state{ };
		later.LastTab       = 40U;
		later.LastRequest   = 70U;
		const auto restored = restore(later, *saved);
		expect(restored.Load && restored.Load->Tab == later.Tabs[2].Id && restored.Load->View == saved->Tabs[2]
				   && later.Tabs[0].View == saved->Tabs[0] && later.Tabs[1].View == saved->Tabs[1],
			   "restoration keeps the order and loads the active tab's exact view");
		expect(later.Tabs[0].Id.value() == 41U && restored.Load->Request.value() == 71U,
			   "restored tabs and their loads take fresh identities");
		expect(persisted(later) == saved, "a restored collection persists as it was saved");
		auto broken   = *saved;
		broken.Active = 3U;
		expect(restore(later, broken).Reason == document_tab_reason::invalid_restoration, "an active index past the tabs is refused");
		broken        = *saved;
		broken.Active = std::nullopt;
		expect(restore(later, broken).Reason == document_tab_reason::invalid_restoration, "tabs without an active one are refused");
		broken                    = *saved;
		broken.Tabs[1].Comparison = pair(1, 2, 8U);
		expect(restore(later, broken).Reason == document_tab_reason::invalid_restoration,
			   "a tab from another pull request is refused");
		broken              = *saved;
		broken.Tabs[1].File = std::nullopt;
		expect(restore(later, broken).Reason == document_tab_reason::invalid_restoration, "a tab without a file is refused");
		expect(later.Tabs.size() == 3U && later.Tabs[0].Id.value() == 41U, "a refused restoration leaves the state as it was");
		expect(!persisted(document_tabs_state{ }), "nothing persists before the window has a comparison");
	}
	/// \brief [[BPR-2324]]. Three remembered tabs: file 1 at line 30 on the
	/// window's pair, file 2 on its own pair (2, 3) at line 7, and file 3 on
	/// the window's pair, active in the middle.
	auto remembered_three() -> window_review_tabs
	{
		return { .WindowComparison = pair(1, 2),
				 .Tabs             = { { pair(1, 2), file(1), line(1, 30) }, { pair(2, 3), file(2), line(2, 7) }, { pair(1, 2), file(3), std::nullopt } },
				 .Active           = 1U };
	}

	void test_a_reopened_pull_request_keeps_order_active_pairs_and_readings()
	{
		const auto remembered = remembered_three();
		const auto same       = reopen_tabs(remembered, pair(1, 2), { true, true, true }, std::nullopt);
		expect(same && same->Restored == 3U && same->Dropped == 0U && same->Tabs == remembered,
			   "the same comparison brings every tab back as it was: order, active tab, pairs and readings");
		const auto moved = reopen_tabs(remembered, pair(1, 4), { true, true, true }, std::nullopt);
		expect(moved && valid(moved->Tabs) && moved->Tabs.WindowComparison == pair(1, 4) && moved->Tabs.Active == 1U,
			   "a newer accepted comparison becomes the window's, with the same tab active");
		expect(moved->Tabs.Tabs[0] == window_review_position{ pair(1, 4), file(1), std::nullopt } && moved->Tabs.Tabs[2].Comparison == pair(1, 4),
			   "a tab that followed the window takes the new comparison, and leaves its reading behind");
		expect(moved->Tabs.Tabs[1] == remembered.Tabs[1], "a tab with its own pair keeps the pair and its reading");
		auto otherCatalog                       = pair(1, 4);
		otherCatalog.Left.Identity.Incarnation  = identity<epoch_catalog_incarnation_id>(9U);
		otherCatalog.Right.Identity.Incarnation = otherCatalog.Left.Identity.Incarnation;
		const auto rebuilt                      = reopen_tabs(remembered, otherCatalog, { true, true, true }, std::nullopt);
		expect(rebuilt && valid(rebuilt->Tabs)
				   && std::ranges::all_of(rebuilt->Tabs.Tabs, [&](const window_review_position& aTab) { return aTab.Comparison == otherCatalog && !aTab.Selection; }),
			   "in a catalog made again, every tab takes the accepted comparison, its reading left behind");
	}

	void test_a_reopened_pull_request_drops_tabs_whose_file_is_gone()
	{
		const auto remembered = remembered_three();
		const auto dropped    = reopen_tabs(remembered, pair(1, 2), { true, false, true }, std::nullopt);
		expect(dropped && dropped->Restored == 2U && dropped->Dropped == 1U && dropped->Tabs.Tabs.size() == 2U
				   && dropped->Tabs.Tabs[0].File == file(1) && dropped->Tabs.Tabs[1].File == file(3),
			   "a tab whose file the pull request no longer has is dropped, the others keep their order");
		expect(dropped->Tabs.Active == 1U, "the dropped active tab's next neighbour becomes active");
		const auto last = reopen_tabs(remembered, pair(1, 2), { true, true, false }, std::nullopt);
		expect(last && last->Tabs.Active == 1U && last->Tabs.Tabs.size() == 2U, "a surviving active tab stays active");
		auto lastActive   = remembered;
		lastActive.Active = 2U;
		const auto before = reopen_tabs(lastActive, pair(1, 2), { true, true, false }, std::nullopt);
		expect(before && before->Tabs.Active == 1U && before->Tabs.Tabs[1].File == file(2),
			   "when the dropped active tab was last, the previous neighbour becomes active");
		const auto none = reopen_tabs(remembered, pair(1, 2), { false, false, false }, std::nullopt);
		expect(none && none->Restored == 0U && none->Dropped == 3U && none->Tabs.Tabs.empty() && !none->Tabs.Active && valid(none->Tabs),
			   "when no file is left, nothing comes back and every tab counts as dropped");
	}

	void test_a_file_chosen_first_becomes_the_active_tab()
	{
		const auto remembered = remembered_three();
		const auto shown      = reopen_tabs(remembered, pair(1, 2), { true, true, true }, file(3));
		expect(shown && shown->Tabs.Tabs.size() == 3U && shown->Tabs.Active == 2U && shown->Restored == 3U,
			   "a chosen file a returning tab already shows makes that tab active");
		const auto added = reopen_tabs(remembered, pair(1, 2), { true, true, true }, file(9));
		expect(added && added->Tabs.Tabs.size() == 4U && added->Tabs.Active == 2U
				   && added->Tabs.Tabs[2] == window_review_position{ pair(1, 2), file(9), std::nullopt } && added->Restored == 3U,
			   "another chosen file opens in a new tab after the remembered active one, and is active");
		const auto ownPair = reopen_tabs(remembered, pair(1, 2), { true, true, true }, file(2));
		expect(ownPair && ownPair->Tabs.Tabs.size() == 4U && ownPair->Tabs.Tabs[2].Comparison == pair(1, 2),
			   "a tab showing the file on its own pair is not the window's view of it");
		const auto alone = reopen_tabs(remembered, pair(1, 2), { false, false, false }, file(9));
		expect(alone && alone->Tabs.Tabs.size() == 1U && alone->Tabs.Active == 0U && alone->Restored == 0U && alone->Dropped == 3U,
			   "with nothing left to come back, the chosen file is the only tab");
		auto full = window_review_tabs{ .WindowComparison = pair(1, 2), .Tabs = { }, .Active = 4U };
		for (std::uint8_t index = 0U; index < maximum_document_tabs; ++index) {
			full.Tabs.push_back({ pair(1, 2), file(static_cast<std::uint8_t>(20U + index)), std::nullopt });
		}
		const auto bounded = reopen_tabs(full, pair(1, 2), std::vector<bool>(full.Tabs.size(), true), file(9));
		expect(bounded && bounded->Tabs.Tabs.size() == maximum_document_tabs && bounded->Tabs.Active == 4U && bounded->Tabs.Tabs[4].File == file(9),
			   "at the bound, the active tab shows the chosen file instead");
	}

	void test_a_reopen_refuses_what_it_cannot_trust()
	{
		const auto remembered = remembered_three();
		expect(!reopen_tabs(remembered, pair(1, 2), { true, true }, std::nullopt), "a presence list of another length is refused");
		auto unavailable               = pair(1, 2);
		unavailable.Right.Availability = anchor_availability::unavailable;
		expect(!reopen_tabs(remembered, unavailable, { true, true, true }, std::nullopt), "an accepted comparison that is not exact is refused");
		auto broken   = remembered;
		broken.Active = 5U;
		expect(!reopen_tabs(broken, pair(1, 2), { true, true, true }, std::nullopt), "an invalid remembered collection is refused");
		expect(!reopen_tabs(remembered, pair(1, 2), { true, true, true }, file_identity{ }), "an invalid chosen file is refused");
	}

	void test_reopened_tabs_load_only_where_a_tab_is_shown()
	{
		const auto remembered = remembered_three();
		auto       overview   = document_tabs_state{ };
		overview.LastTab      = 10U;
		const auto taken      = restore_reopened(overview, remembered, false);
		expect(taken.Changed && !taken.Load && !overview.Pending && overview.Tabs.size() == 3U && overview.Active == overview.Tabs[1].Id
				   && std::ranges::all_of(overview.Tabs, [](const document_tab& aTab) { return aTab.State == document_tab_view_state::idle; }),
			   "outside Review the tabs come back with the active one chosen and nothing loading");
		expect(persisted(overview) == remembered, "tabs taken without loading persist as they came back");
		const auto entered = reload_active(overview);
		expect(entered.Load && entered.Load->Tab == overview.Tabs[1].Id && entered.Load->View == remembered.Tabs[1],
			   "returning to Review loads the active tab's view");
		auto       review = document_tabs_state{ };
		const auto loaded = restore_reopened(review, remembered, true);
		expect(loaded.Load && loaded.Load->View == remembered.Tabs[1] && review.Pending == loaded.Load,
			   "in Review the active tab loads at once");
		auto       empty   = document_tabs_state{ };
		const auto nothing = restore_reopened(empty, window_review_tabs{ .WindowComparison = pair(1, 2), .Tabs = { }, .Active = std::nullopt }, true);
		expect(nothing.Changed && !nothing.Load && empty.Tabs.empty() && empty.WindowComparison == pair(1, 2),
			   "an empty reopening leaves the window's comparison and no tab");
	}

	void test_completion_and_reading_are_one_transition()
	{
		auto state = document_tabs_state{ };
		static_cast<void>(transition(state, set_window_comparison_intent{ pair(1, 2) }));
		const auto opened  = transition(state, open_in_active_tab_intent{ file(1) });
		const auto request = opened.Load->Request;
		const auto before  = state;
		expect(complete_view_with_reading_position(state, request_id{ request.value() + 1U }, line(1, 1)).Reason == document_tab_reason::stale_view && state == before, "stale combined completion changes nothing");
		auto invalid                     = line(1, 1);
		invalid.PreferredLine.Comparison = { };
		expect(complete_view_with_reading_position(state, request, invalid).Reason == document_tab_reason::invalid_position && state == before, "invalid reading cannot partly complete the load");
		const auto accepted = complete_view_with_reading_position(state, request, line(1, 1));
		expect(accepted.Changed && accepted.Reason == document_tab_reason::none && !state.Pending && state.Presented && active(state).View.Selection == line(1, 1), "ready completion includes the chosen reading");
		const auto refreshed = reload_active(state);
		expect(refreshed.Load && refreshed.Load->View.Selection == line(1, 1), "a following refresh inherits the chosen reading");
	}

	/// [[BPR-1713]]. A reread revalidates the kept tab under a fresh load. A
	/// line the reviewer chooses on the kept diff before it lands is the
	/// load's and the tab's reading; with no such line the tab's remembered
	/// line is the one the load presents.
	void test_a_reading_chosen_while_the_tab_revalidates_is_the_loads()
	{
		auto state = document_tabs_state{ };
		static_cast<void>(transition(state, set_window_comparison_intent{ pair(1, 2) }));
		const auto opened = transition(state, open_in_active_tab_intent{ file(1) });
		present(state, opened);
		static_cast<void>(observe_reading_position(state, opened.Load->Request, line(1, 10)));
		const auto kept = reload_active(state);
		expect(kept.Load && kept.Load->View.Selection == line(1, 10) && !state.Presented, "the revalidation loads the remembered line, and no load is presented");
		expect(observe_reading_position(state, opened.Load->Request, line(1, 5)).Reason == document_tab_reason::stale_view && active(state).View.Selection == line(1, 10),
			   "a reading reported against the earlier load is refused");
		const auto before = state;
		expect(observe_reading_position_for_load(state, opened.Load->Request, line(1, 5)).Reason == document_tab_reason::stale_view && state == before,
			   "a reading for a load that is no longer in force changes nothing");
		auto invalid                     = line(1, 5);
		invalid.PreferredLine.Comparison = { };
		expect(observe_reading_position_for_load(state, kept.Load->Request, invalid).Reason == document_tab_reason::invalid_position && state == before,
			   "an invalid reading changes nothing");
		const auto chosen = observe_reading_position_for_load(state, kept.Load->Request, line(1, 5));
		expect(chosen.Changed && !chosen.Load && chosen.Reason == document_tab_reason::none && state.Pending && state.Pending->Request == kept.Load->Request
				   && state.Pending->View.Selection == line(1, 5) && active(state).View.Selection == line(1, 5) && active(state).View.File == file(1)
				   && active(state).View.Comparison == pair(1, 2),
			   "the reviewer's line is the load's and the tab's, on the same file and pair, and nothing loads again");
		expect(observe_reading_position_for_load(state, kept.Load->Request, line(1, 5)) == document_tabs_output{ }, "the same line again changes nothing");
		expect(complete_view(state, kept.Load->Request, document_tab_view_outcome::ready).Changed && state.Presented && state.Presented->View.Selection == line(1, 5)
				   && active(state).View.Selection == line(1, 5),
			   "the revalidation lands with the reviewer's line");
		const auto again = reload_active(state);
		expect(again.Load && again.Load->View.Selection == line(1, 5), "with nothing chosen meanwhile the next revalidation presents the tab's line");
		expect(complete_view(state, again.Load->Request, document_tab_view_outcome::ready).Changed && active(state).View.Selection == line(1, 5),
			   "and lands with it");
	}

} // namespace

/// RFC-BPR-0128 ([[BPR-2166]]). A report opens as a tab in the strip, after
/// the active tab; it never loads and is never persisted (Q10); a code
/// reference read in it opens the file's tab and leaves it beside it.
void test_a_report_is_a_tab_beside_the_files()
{
	auto state = document_tabs_state{ };
	static_cast<void>(open(state, set_window_comparison_intent{ pair(1, 2) }));
	present(state, open(state, open_in_active_tab_intent{ file(1) }));
	const auto opened = open(state, open_report_tab_intent{ "turn:4" });
	expect(opened.Changed && !opened.Load && state.Tabs.size() == 2U && active(state).report() && active(state).Report == "turn:4" && active(state).State == document_tab_view_state::ready,
		   "a report's tab opens after the active tab, shown as it is: nothing loads");
	expect(!has_own_comparison(state, active(state)), "a report has no comparison of its own");
	expect(persisted(state)->Tabs.size() == 1U && persisted(state)->Active == 0U, "a report is not persisted; the file's tab is");
	expect(open(state, duplicate_tab_intent{ *state.Active }).Reason == document_tab_reason::report_tab, "a report is not duplicated");
	expect(open(state, open_report_tab_intent{ "" }).Reason == document_tab_reason::report_tab, "a report needs its key");
	const auto report = *state.Active;
	// A code reference: the file's own tab, the report's tab stays.
	const auto reference = open(state, open_in_active_tab_intent{ file(1) });
	expect(reference.Load && active(state).View.File == file(1) && !active(state).report() && state.Tabs.size() == 2U, "a reference to the file a tab shows activates that tab");
	present(state, reference);
	static_cast<void>(open(state, activate_tab_intent{ report }));
	expect(active(state).report() && !state.Pending, "the report's tab returns to the report");
	const auto other = open(state, open_in_active_tab_intent{ file(2) });
	expect(other.Load && active(state).View.File == file(2) && state.Tabs.size() == 2U && state.Tabs[1].report(), "another file is shown in the file tab before the report");
	present(state, other);
	expect(open(state, open_report_tab_intent{ "turn:4" }).Changed && active(state).Id == report, "opening an open report activates its tab");
	const auto closed = open(state, close_tab_intent{ report });
	expect(closed.Load && state.Tabs.size() == 1U && !active(state).report(), "closing the report shows the file again");
}

/// RFC-BPR-0133 ([[BPR-2445]]). The tour's tab is a document beside the
/// files' and the reports': one per collection, opened after the active tab,
/// never loaded, never persisted; a stop's place read in it opens the file's
/// tab and leaves the tour's beside it.
void test_the_tour_is_one_tab_beside_the_files()
{
	auto state = document_tabs_state{ };
	static_cast<void>(open(state, set_window_comparison_intent{ pair(1, 2) }));
	present(state, open(state, open_in_active_tab_intent{ file(1) }));
	const auto opened = open(state, open_tour_tab_intent{ });
	expect(opened.Changed && !opened.Load && state.Tabs.size() == 2U && active(state).Tour && active(state).document() && !active(state).report() && active(state).State == document_tab_view_state::ready,
		   "the tour's tab opens after the active tab, shown as it is: nothing loads");
	const auto tour = *state.Active;
	expect(open(state, open_tour_tab_intent{ }) == document_tabs_output{ } && state.Tabs.size() == 2U, "opening it again while it is in front changes nothing");
	expect(!has_own_comparison(state, active(state)), "the tour has no comparison of its own");
	expect(persisted(state)->Tabs.size() == 1U && persisted(state)->Active == 0U, "the tour's tab is not persisted; the file's is");
	expect(open(state, duplicate_tab_intent{ tour }).Reason == document_tab_reason::report_tab, "the tour's tab is not duplicated");
	expect(open(state, return_tab_to_window_comparison_intent{ tour }).Reason == document_tab_reason::report_tab
			   && open(state, make_tab_comparison_window_intent{ tour }).Reason == document_tab_reason::report_tab,
		   "and takes no comparison");
	// A report opened beside it, then the tour asked for again: the one tab.
	static_cast<void>(open(state, open_report_tab_intent{ "turn:4" }));
	expect(state.Tabs.size() == 3U && active(state).report(), "a report opens beside the tour");
	const auto again = open(state, open_tour_tab_intent{ });
	expect(again.Changed && !again.Load && active(state).Id == tour && state.Tabs.size() == 3U, "a second use brings the same tab in front");
	// A stop's place: the file's own tab, the tour's tab stays.
	const auto place = open(state, open_in_active_tab_intent{ file(1) });
	expect(place.Load && active(state).View.File == file(1) && !active(state).document() && state.Tabs.size() == 3U, "a stop's place activates the tab showing its file");
	present(state, place);
	static_cast<void>(open(state, activate_tab_intent{ tour }));
	const auto other = open(state, open_in_active_tab_intent{ file(2) });
	expect(other.Load && active(state).View.File == file(2) && state.Tabs.size() == 3U && state.Tabs[1].Tour, "another file is shown in the file tab before the tour");
	present(state, other);
	static_cast<void>(open(state, activate_tab_intent{ tour }));
	static_cast<void>(observe_file_choice(state, file(1)));
	expect(takes_selected_file(state, file(1), file(2)), "a file chosen while the tour shows is taken");
	const auto closed = open(state, close_tab_intent{ tour });
	expect(closed.Changed && state.Tabs.size() == 2U && std::ranges::none_of(state.Tabs, &document_tab::Tour), "closing the tour's tab leaves the others");
	// With no tab at all (a local draft before its first comparison).
	auto empty = document_tabs_state{ };
	expect(open(empty, open_tour_tab_intent{ }).Changed && empty.Tabs.size() == 1U && active(empty).Tour, "the tour's tab opens with no file tab and no comparison");
	expect(!persisted(empty).has_value(), "and nothing is persisted for it");
}

/// [[BPR-2233]]. Go to draft from a report chooses a file; the report's row
/// pressed straight after opens the report again. Whichever order the file's
/// own open then settles in, the later gesture keeps the front.
void test_the_later_of_a_file_choice_and_a_report_keeps_the_front()
{
	auto state = document_tabs_state{ };
	static_cast<void>(open(state, set_window_comparison_intent{ pair(1, 2) }));
	present(state, open(state, open_in_active_tab_intent{ file(1) }));
	static_cast<void>(open(state, open_report_tab_intent{ "turn:4" }));
	const auto report = *state.Active;
	// The file is chosen, then the report's row is pressed before the
	// file's open settles: the report stays in front.
	static_cast<void>(observe_file_choice(state, file(2)));
	expect(takes_selected_file(state, file(2), file(1)), "a file chosen while the report shows is taken");
	static_cast<void>(open(state, activate_tab_intent{ report }));
	expect(!takes_selected_file(state, file(2), file(1)) && !takes_selected_file(state, file(2), file(2)), "after the report's row, the file's late open does not take the front back");
	// The file is chosen and taken, then the report's row: a second settling
	// of the same file leaves the report in front.
	static_cast<void>(observe_file_choice(state, file(2)));
	const auto taken = open(state, open_in_active_tab_intent{ file(2) });
	expect(taken.Load && active(state).View.File == file(2), "the chosen file is shown");
	present(state, taken);
	static_cast<void>(open(state, open_report_tab_intent{ "turn:4" }));
	expect(active(state).Id == report && !takes_selected_file(state, file(2), file(2)), "the report opened after the file keeps the front");
	// The report, then a file chosen: the file takes the front.
	static_cast<void>(observe_file_choice(state, file(3)));
	expect(takes_selected_file(state, file(3), file(2)), "a file chosen after the report is taken");
	// A refresh while the report shows keeps the choice to be taken.
	static_cast<void>(reload_active(state));
	expect(takes_selected_file(state, file(3), file(2)), "a refresh under the report keeps the choice");
	// File tabs and no tab keep their rule.
	present(state, open(state, open_in_active_tab_intent{ file(3) }));
	expect(!takes_selected_file(state, file(3), file(3)) && takes_selected_file(state, file(1), file(3)), "a file tab takes a selection it does not show");
	auto none = document_tabs_state{ };
	expect(takes_selected_file(none, file(1), std::nullopt) && !takes_selected_file(none, file(1), file(1)), "with no tab, a selection not yet reflected opens");
}

/// [[BPR-2642]]. A local draft's file has a tab of its own: one, with no
/// comparison and nothing to load, so a report stands beside it. The owner,
/// 2026-12-15: "I have a file open without a document tab."
void test_a_local_drafts_file_is_a_tab()
{
	// A draft never read from GitHub has no window comparison, and its file
	// still has a tab.
	auto       state  = document_tabs_state{ };
	const auto opened = open(state, show_local_file_tab_intent{ .Path = "src/search.cpp" });
	expect(opened.Changed && !opened.Load && opened.Reason == document_tab_reason::none && state.Tabs.size() == 1U && active(state).local() && active(state).Local == "src/search.cpp"
			   && active(state).document() && !active(state).report() && !active(state).Tour && active(state).State == document_tab_view_state::ready && !state.Pending,
		   "a local draft's file opens as a tab that loads nothing, with no window comparison");
	const auto local = *state.Active;
	expect(open(state, show_local_file_tab_intent{ .Path = "" }).Reason == document_tab_reason::invalid_file && state.Tabs.size() == 1U, "a local file's tab needs its path");
	expect(open(state, show_local_file_tab_intent{ .Path = "src/search.cpp" }) == document_tabs_output{ }, "the file it shows, again, changes nothing");
	// Another file: the one tab takes it, where it stands.
	const auto other = open(state, show_local_file_tab_intent{ .Path = "src/rank.cpp" });
	expect(other.Changed && !other.Load && state.Tabs.size() == 1U && active(state).Id == local && active(state).Local == "src/rank.cpp", "another file is shown in the same tab");
	expect(open(state, duplicate_tab_intent{ local }).Reason == document_tab_reason::report_tab, "a local file's tab is not duplicated");
	expect(!has_own_comparison(state, active(state)) && !persisted(state), "it has no comparison, and nothing of it is persisted");
	// A report opens beside it and takes the front; the file's tab stays.
	const auto report = open(state, open_report_tab_intent{ "bpr-feedback" });
	expect(report.Changed && state.Tabs.size() == 2U && active(state).report() && state.Tabs[0].Id == local && state.Tabs[0].State == document_tab_view_state::idle,
		   "a report opens beside the local file's tab");
	const auto reportTab = *state.Active;
	// The draft's host changes the file on its own account: the tab is
	// renamed behind the report, and the reader stays in the report.
	const auto renamed = open(state, show_local_file_tab_intent{ .Path = "src/index.cpp", .Front = false });
	expect(renamed.Changed && !renamed.Load && state.Active == reportTab && state.Tabs[0].Local == "src/index.cpp" && state.Tabs.size() == 2U, "a file the host changed renames the tab behind the report");
	expect(open(state, show_local_file_tab_intent{ .Path = "src/index.cpp", .Front = false }) == document_tabs_output{ }, "and the same file again changes nothing");
	// A person asks for code (a cited line): the file's tab comes in front
	// and the report's tab stays in the strip.
	const auto cited = open(state, show_local_file_tab_intent{ .Path = "src/search.cpp" });
	expect(cited.Changed && !cited.Load && state.Active == local && active(state).Local == "src/search.cpp" && state.Tabs.size() == 2U && state.Tabs[1].Id == reportTab && state.Tabs[1].report(),
		   "a cited line brings the file's tab in front and keeps the report's tab");
	// Asked for again while in front: nothing changes.
	expect(open(state, show_local_file_tab_intent{ .Path = "src/search.cpp" }) == document_tabs_output{ }, "the file in front, asked for again, changes nothing");
	// The file's tab closes like any tab: the report is the neighbour.
	const auto closed = open(state, close_local_file_tab_intent{ });
	expect(closed.Changed && state.Tabs.size() == 1U && state.Active == reportTab && active(state).State == document_tab_view_state::ready, "the draft shows no file: its tab closes and the report is in front");
	expect(open(state, close_local_file_tab_intent{ }) == document_tabs_output{ }, "with no local tab there is nothing to close");
	// Opened from the report with no local tab: a new tab after the report.
	const auto again = open(state, show_local_file_tab_intent{ .Path = "src/rank.cpp" });
	expect(again.Changed && state.Tabs.size() == 2U && state.Tabs[0].Id == reportTab && active(state).local() && state.Tabs[1].Id == *state.Active, "a file asked for from the report opens after it, in front");
	// And opened behind it when no person asked.
	static_cast<void>(open(state, close_local_file_tab_intent{ }));
	const auto behind = open(state, show_local_file_tab_intent{ .Path = "src/rank.cpp", .Front = false });
	expect(behind.Changed && state.Tabs.size() == 2U && state.Active == reportTab && state.Tabs[1].local() && state.Tabs[1].State == document_tab_view_state::idle,
		   "a file the host shows opens its tab behind the report");
	// The pull request's own file gestures leave a local tab alone.
	auto mixed = document_tabs_state{ };
	static_cast<void>(open(mixed, set_window_comparison_intent{ pair(1, 2) }));
	static_cast<void>(open(mixed, show_local_file_tab_intent{ .Path = "src/search.cpp" }));
	const auto pull = open(mixed, open_in_active_tab_intent{ file(1) });
	expect(pull.Load && mixed.Tabs.size() == 2U && mixed.Tabs[0].local() && mixed.Tabs[0].Local == "src/search.cpp" && !active(mixed).document() && active(mixed).View.File == file(1),
		   "a pull request's file opens its own tab and never takes the local file's");
	expect(persisted(mixed)->Tabs.size() == 1U, "only the pull request's file is persisted");
	// A draft shown over a pull request whose file tab is in front: the
	// draft's file comes in front even when no person asked, because the
	// tab in front must name what the comparison shows.
	auto over = document_tabs_state{ };
	static_cast<void>(open(over, set_window_comparison_intent{ pair(1, 2) }));
	static_cast<void>(open(over, open_in_active_tab_intent{ file(1) }));
	const auto shown = open(over, show_local_file_tab_intent{ .Path = "src/search.cpp", .Front = false });
	expect(shown.Changed && over.Tabs.size() == 2U && active(over).local() && over.Tabs[1].Id == *over.Active, "behind is behind a document only: over a pull request's file the draft's file is in front");
}

/// [[BPR-2643]]. A report's tab can come back behind the tab in front:
/// Feedback's report on returning to Author, left behind the author's code.
void test_a_report_opens_behind_the_tab_in_front()
{
	auto state = document_tabs_state{ };
	static_cast<void>(open(state, show_local_file_tab_intent{ .Path = "src/search.cpp" }));
	const auto file   = *state.Active;
	const auto behind = open(state, open_report_tab_intent{ .Report = "bpr-feedback", .Front = false });
	expect(behind.Changed && !behind.Load && state.Tabs.size() == 2U && state.Active == file && state.Tabs[1].report() && state.Tabs[1].State == document_tab_view_state::idle,
		   "a report opened behind keeps the tab in front where it is");
	expect(open(state, open_report_tab_intent{ .Report = "bpr-feedback", .Front = false }).Changed == false && state.Active == file, "opening it behind again leaves it where it is");
	const auto front = open(state, open_report_tab_intent{ .Report = "bpr-feedback" });
	expect(front.Changed && active(state).report(), "opening it in front activates it");
	auto       empty = document_tabs_state{ };
	const auto alone = open(empty, open_report_tab_intent{ .Report = "bpr-feedback", .Front = false });
	expect(alone.Changed && empty.Tabs.size() == 1U && empty.Active == empty.Tabs[0].Id && active(empty).State == document_tab_view_state::ready, "with no tab in front the report is the one in front");
}

/// [[BPR-2644]]. An Author document's tab comes back where it stood among
/// the code's tabs: after the code tab to its left, past documents already
/// back there, first when it stood first, and after the active tab when that
/// code tab has closed since.
void test_an_author_document_comes_back_where_it_stood()
{
	auto state = document_tabs_state{ };
	static_cast<void>(open(state, set_window_comparison_intent{ pair(1, 2) }));
	present(state, open(state, open_in_active_tab_intent{ file(1) }));
	static_cast<void>(open(state, open_in_new_tab_intent{ file(2) }));
	static_cast<void>(open(state, open_in_new_tab_intent{ file(3) }));
	const auto first  = state.Tabs[0].Id;
	const auto second = state.Tabs[1].Id;
	const auto third  = state.Tabs[2].Id;
	// The tour after the first file, the report after the tour.
	static_cast<void>(open(state, activate_tab_intent{ first }));
	static_cast<void>(open(state, open_tour_tab_intent{ }));
	const auto tour = *state.Active;
	static_cast<void>(open(state, open_report_tab_intent{ "bpr-feedback" }));
	const auto report = *state.Active;
	const auto slots  = [&state]() {
		auto strip = std::vector<document_tab_slot>{ };
		for (const auto& tab : state.Tabs) {
			strip.push_back({ .Id = tab.Id, .Code = !tab.Tour && !tab.report() });
		}
		return strip;
	};
	const auto tourPlace   = document_tab_place_of(slots(), tour);
	const auto reportPlace = document_tab_place_of(slots(), report);
	expect(tourPlace == document_tab_place{ .After = first } && reportPlace == document_tab_place{ .After = first }, "both stand after the first file: a document between is no place");
	expect(!document_tab_place_of(slots(), document_tab_id{ 99U }).has_value(), "a tab the strip does not hold has no place");
	// Author is left: both close, and the third file is in front in Review.
	static_cast<void>(open(state, close_tab_intent{ report }));
	static_cast<void>(open(state, close_tab_intent{ tour }));
	present(state, open(state, activate_tab_intent{ third }));
	// Author again: the report comes back first, then the tour, each at its place.
	static_cast<void>(open(state, open_report_tab_intent{ .Report = "bpr-feedback", .Front = false, .Place = reportPlace }));
	const auto back = open(state, open_tour_tab_intent{ .Front = true, .Place = tourPlace });
	expect(back.Changed && active(state).Tour && state.Tabs.size() == 5U && state.Tabs[0].Id == first && state.Tabs[1].report() && state.Tabs[2].Tour && state.Tabs[3].Id == second && state.Tabs[4].Id == third,
		   "both are back after the first file, past each other, and the tour in front");
	// Stood first: back first, behind the tab in front.
	auto lead = document_tabs_state{ };
	static_cast<void>(open(lead, set_window_comparison_intent{ pair(1, 2) }));
	present(lead, open(lead, open_in_active_tab_intent{ file(1) }));
	const auto behind = open(lead, open_tour_tab_intent{ .Front = false, .Place = document_tab_place{ } });
	expect(behind.Changed && !behind.Load && lead.Tabs.size() == 2U && lead.Tabs[0].Tour && !active(lead).Tour, "a tour that stood first comes back first, behind the file in front");
	expect(open(lead, open_tour_tab_intent{ .Front = false }) == document_tabs_output{ }, "asked for behind again it is where it is");
	// Its code tab closed while away: after the active tab.
	auto gone = document_tabs_state{ };
	static_cast<void>(open(gone, set_window_comparison_intent{ pair(1, 2) }));
	present(gone, open(gone, open_in_active_tab_intent{ file(1) }));
	static_cast<void>(open(gone, open_in_new_tab_intent{ file(2) }));
	const auto closedFile = gone.Tabs[1].Id;
	static_cast<void>(open(gone, close_tab_intent{ closedFile }));
	static_cast<void>(open(gone, open_tour_tab_intent{ .Front = true, .Place = document_tab_place{ .After = closedFile } }));
	expect(gone.Tabs.size() == 2U && gone.Tabs[1].Tour && active(gone).Tour, "with its code tab gone it opens after the active tab");
}

auto main() -> int
{
	test_completion_and_reading_are_one_transition();
	test_a_reading_chosen_while_the_tab_revalidates_is_the_loads();
	test_nothing_opens_before_the_window_has_a_comparison();
	test_clicking_a_file_reuses_the_active_tab();
	test_open_in_new_tab_is_a_background_tab_on_the_window_comparison();
	test_the_active_tab_carries_the_window_comparison_only_while_it_shares_it();
	test_two_tabs_on_one_file_stay_distinct_and_exact();
	test_a_refresh_presents_a_file_chosen_after_the_tab_took_its_view();
	test_a_file_choice_gives_way_to_the_tab_taking_it_and_to_later_tab_gestures();
	test_a_comparison_accepted_for_the_active_tab_presents_the_choice();
	test_duplicate_copies_the_exact_view_and_activates_it();
	test_closing_follows_the_neighbour_rule();
	test_close_others_activate_and_adjacent();
	test_the_tab_menu_moves_pairs_between_a_tab_and_the_window();
	test_late_work_cannot_reach_another_tab();
	test_an_unavailable_view_says_so_and_is_never_retargeted();
	test_the_reading_position_is_the_presented_views();
	test_the_collection_is_bounded();
	test_restoration_keeps_order_active_pairs_positions_and_the_window();
	test_a_reopened_pull_request_keeps_order_active_pairs_and_readings();
	test_a_reopened_pull_request_drops_tabs_whose_file_is_gone();
	test_a_file_chosen_first_becomes_the_active_tab();
	test_a_reopen_refuses_what_it_cannot_trust();
	test_reopened_tabs_load_only_where_a_tab_is_shown();
	test_a_report_is_a_tab_beside_the_files();
	test_the_later_of_a_file_choice_and_a_report_keeps_the_front();
	test_the_tour_is_one_tab_beside_the_files();
	test_a_local_drafts_file_is_a_tab();
	test_a_report_opens_behind_the_tab_in_front();
	test_an_author_document_comes_back_where_it_stood();
	std::cout << "All document tab core tests passed\n";
	return 0;
}
