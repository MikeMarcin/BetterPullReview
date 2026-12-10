// [[BPR-1844]]. Two windows over one profile memory: each pull request opens
// with the last filters chosen in any window, and a choice never reaches a
// window that is already open. [[BPR-2492]], [[BPR-2494]]: Discuss's Fold
// bots, Replies to you and Threads you're in too.
#include "bpr/qt/conversation_cards_view.hpp"
#include "bpr/qt/conversation_finder.hpp"
#include "bpr/qt/discuss_quick_filters_editor.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/settings_window.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QAbstractButton>
#include <QApplication>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QToolButton>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <iostream>
#include <string_view>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	void process_events()
	{
		for (auto pass = 0; pass < 4; ++pass) {
			QApplication::processEvents();
		}
	}

	/// The profile's memory as the composition holds it, shared by windows.
	struct profile_memory
	{
		core::view_filter_defaults Defaults;
		int                        Told = 0;

		void attach(qt::workbench_window& aWindow)
		{
			aWindow.set_view_filter_memory([this] { return Defaults; },
										   [this](const core::view_filter_remember& aChoice) {
											   Defaults = core::remember(Defaults, aChoice);
											   ++Told;
										   });
			aWindow.publish(application::workbench_projection{ .Behaviour = application::review_behaviour_settings{ } });
		}
	};

	void open_pull_request(qt::workbench_window& aWindow)
	{
		aWindow.publish(application::github_presentation_update{
			.PullRequest = application::github_pull_request_projection{ .ReviewThreadsAvailable = true },
		});
		process_events();
	}

	/// RFC-BPR-0146. Discuss's List (Threads' page until then), by ⌘J: from
	/// elsewhere a look that leaves the remembered layout alone, in Discuss's
	/// Cards the switch (amended 2026-12-08).
	void show_list(qt::workbench_window& aWindow)
	{
		if (!aWindow.discuss_list_shown()) {
			// From Cards Command-J would switch and remember the layout;
			// from Review it is a look that remembers nothing.
			if (aWindow.current_modality() == qt::review_modality::discuss) {
				aWindow.choose_modality(qt::review_modality::review);
				QApplication::processEvents();
			}
			aWindow.show_threads_action()->trigger();
			QApplication::processEvents();
		}
		expect(aWindow.discuss_list_shown(), "Discuss's List shows");
	}

	[[nodiscard]] auto shows(const qt::github_conversation_panel& aPanel, const core::view_filter_choice aChoice) -> bool
	{
		return aPanel.filter_unread_button()->isChecked() == aChoice.OnlyNew && aPanel.filter_unresolved_button()->isChecked() == aChoice.HideResolved;
	}

	void test_two_windows_diverge_and_the_next_pull_request_opens_with_the_memory()
	{
		constexpr auto onlyNew = core::view_filter_choice{ .OnlyNew = true, .HideResolved = false };
		constexpr auto hide    = core::view_filter_choice{ .OnlyNew = false, .HideResolved = true };
		constexpr auto none    = core::view_filter_choice{ };

		auto                 memory = profile_memory{ };
		qt::workbench_window first;
		qt::workbench_window second;
		memory.attach(first);
		memory.attach(second);
		open_pull_request(first);
		open_pull_request(second);
		auto* const a = first.conversation_panel();
		auto* const b = second.conversation_panel();

		// Review's Comments, beside the code, in the first window.
		first.choose_modality(qt::review_modality::review);
		second.choose_modality(qt::review_modality::review);
		process_events();
		expect(shows(*a, none) && shows(*b, none), "a fresh profile opens unfiltered");
		a->filter_unread_button()->click();
		process_events();
		expect(memory.Defaults.ReviewComments == onlyNew && first.view_filters().ReviewComments == onlyNew, "a press in Review's Comments is remembered and is the window's own");
		expect(shows(*b, none) && second.view_filters() == core::view_filter_state{ }, "the second window, already open, keeps its own filters");

		// Discuss in the second window.
		second.choose_modality(qt::review_modality::discuss);
		process_events();
		b->filter_unresolved_button()->click();
		process_events();
		expect(memory.Defaults.Discuss == hide && shows(*b, hide), "a press in Discuss is remembered");
		first.choose_modality(qt::review_modality::discuss);
		process_events();
		expect(shows(*a, none), "the first window's Discuss is still its own");

		// Tree in the first window. RFC-BPR-0146, owner amendment of
		// 2026-12-09: Tree and Cards share Discuss's one bar, so Tree lists
		// with its chips and a press on them in Tree is remembered for both.
		show_list(first);
		process_events();
		expect(!first.finder()->filters().HideResolved, "the first window's Tree lists with its own Discuss filters");
		a->filter_unresolved_button()->click();
		process_events();
		expect(memory.Defaults.Discuss == hide && first.finder()->filters().HideResolved && shows(*a, hide),
			   "a press on the bar in Tree is remembered, and Tree lists with it");
		show_list(second);
		process_events();
		expect(second.finder()->filters().HideResolved && shows(*b, hide), "the second window's Tree lists with its own bar");

		// A window's own change, not the reviewer's, is not remembered.
		const auto told = memory.Told;
		b->filter_unread_button()->setChecked(true);
		process_events();
		expect(second.finder()->filters().OnlyNew && memory.Told == told && !memory.Defaults.Discuss->OnlyNew, "a filter the window sets changes the window and leaves the memory");
		b->filter_unread_button()->setChecked(false);
		process_events();

		// The second window opens another pull request: every view takes the memory.
		open_pull_request(second);
		show_list(second);
		process_events();
		expect(second.finder()->filters().HideResolved && !second.finder()->filters().OnlyNew, "Tree opens with the last Discuss choice");
		second.choose_modality(qt::review_modality::discuss);
		process_events();
		expect(shows(*b, hide), "Discuss opens with the last Discuss choice");
		second.choose_modality(qt::review_modality::review);
		process_events();
		expect(shows(*b, onlyNew), "Review's Comments opens with the last Review Comments choice, made in the other window");
		expect(second.view_filters() == core::view_filter_state{ .Discuss = hide, .ReviewComments = onlyNew }, "the window's state is the memory it opened with");

		// And the first window, never reopened, kept what it had.
		first.choose_modality(qt::review_modality::discuss);
		process_events();
		// Its Discuss has what was pressed on its own bar, in Tree.
		expect(shows(*a, hide) && first.view_filters().ReviewComments == onlyNew, "the first window was never pushed the memory");
	}

	void test_the_first_filter_preference_seeds_review_comments_and_a_settings_choice_is_remembered()
	{
		auto                 memory = profile_memory{ };
		qt::workbench_window window;
		window.set_view_filter_memory([&memory] { return memory.Defaults; },
									  [&memory](const core::view_filter_remember& aChoice) { memory.Defaults = core::remember(memory.Defaults, aChoice); });
		window.set_behaviour_dispatch([](const application::review_behaviour_settings&) { });
		window.publish(application::workbench_projection{ .Behaviour = application::review_behaviour_settings{ .CommentsFilter = application::review_comments_filter::unresolved } });
		open_pull_request(window);
		window.choose_modality(qt::review_modality::review);
		process_events();
		auto* const panel = window.conversation_panel();
		expect(shows(*panel, { .OnlyNew = false, .HideResolved = true }), "with nothing remembered, Review's Comments opens on the first-filter preference");

		auto* const unread = window.findChild<QToolButton*>(QStringLiteral("commentsFilterUnread"));
		expect(unread != nullptr, "Settings has the first-filter row");
		unread->click();
		expect(memory.Defaults.ReviewComments == core::view_filter_choice{ .OnlyNew = true, .HideResolved = false }, "choosing the first filter in Settings is remembered for Review's Comments");
	}

	/// \brief [[BPR-2492]]. The owner, 2026-12-03: Fold bots is remembered
	/// between pull requests, "same as all other filter options", and the
	/// next pull request's Discuss folds with it, entered while it loads too.
	void test_fold_bots_is_remembered_for_the_next_pull_request()
	{
		auto                 memory = profile_memory{ };
		qt::workbench_window window;
		qt::workbench_window other;
		memory.attach(window);
		memory.attach(other);
		open_pull_request(window);
		open_pull_request(other);
		window.choose_modality(qt::review_modality::discuss);
		process_events();
		auto* const panel = window.conversation_panel();
		auto* const bots  = panel->fold_bots_button();
		expect(!bots->isChecked(), "a fresh profile opens with Fold bots off");
		bots->click();
		process_events();
		expect(memory.Defaults.Discuss == core::view_filter_choice{ .HideBots = true } && window.view_filters().Discuss.HideBots, "pressing Fold bots is remembered as Discuss's choice");
		other.choose_modality(qt::review_modality::discuss);
		process_events();
		expect(!other.conversation_panel()->fold_bots_button()->isChecked(), "a window already open keeps its own");

		// The next pull request, Discuss shown as it opens.
		open_pull_request(window);
		process_events();
		expect(bots->isChecked() && panel->cards()->filters().FoldBots, "the next pull request opens with Fold bots on, the list folding with it");
		expect(window.view_filters().Discuss == core::view_filter_choice{ .HideBots = true }, "the window's state is the memory it opened with");

		// Review's Comments has no Fold bots: a press there leaves it remembered.
		window.choose_modality(qt::review_modality::review);
		process_events();
		panel->filter_unread_button()->click();
		process_events();
		expect(memory.Defaults.Discuss->HideBots && !memory.Defaults.ReviewComments->HideBots, "a Review's Comments choice holds no Fold bots and leaves Discuss's");

		// Another window chooses last: off. The first window's next pull
		// request takes that.
		open_pull_request(other);
		other.choose_modality(qt::review_modality::discuss);
		process_events();
		expect(other.conversation_panel()->fold_bots_button()->isChecked(), "the other window's next pull request opens with it on");
		other.conversation_panel()->fold_bots_button()->click();
		process_events();
		expect(!memory.Defaults.Discuss->HideBots, "turned off there, it is remembered off");
		window.choose_modality(qt::review_modality::discuss);
		open_pull_request(window);
		process_events();
		expect(!bots->isChecked() && !panel->cards()->filters().FoldBots, "and the first window's next pull request opens with it off");
	}

	/// \brief [[BPR-2494]]. Replies to you and Threads you're in are
	/// remembered as the other filters are (owner, 2026-12-03: "same as all
	/// other filter options").
	void test_replies_and_threads_youre_in_are_remembered_for_the_next_pull_request()
	{
		auto                 memory = profile_memory{ };
		qt::workbench_window window;
		memory.attach(window);
		open_pull_request(window);
		window.choose_modality(qt::review_modality::discuss);
		process_events();
		auto* const panel   = window.conversation_panel();
		auto* const mine    = panel->filter_mine_button();
		auto* const replies = panel->filter_replies_button();
		expect(!mine->isChecked() && !replies->isChecked(), "a fresh profile opens with both off");
		mine->click();
		replies->click();
		process_events();
		expect(memory.Defaults.Discuss == core::view_filter_choice{ .RepliesToMe = true, .Mine = true }, "pressing them is remembered as Discuss's choice");

		open_pull_request(window);
		process_events();
		expect(mine->isChecked() && replies->isChecked() && panel->cards()->filters().Mine && panel->cards()->filters().RepliesToMe,
			   "the next pull request opens with both on, the list filtered by them");
		replies->click();
		process_events();
		expect(memory.Defaults.Discuss == core::view_filter_choice{ .Mine = true }, "Replies to you turned off is remembered off");
		open_pull_request(window);
		process_events();
		expect(mine->isChecked() && !replies->isChecked() && !panel->cards()->filters().RepliesToMe, "and the next pull request opens so");
	}

	/// \brief [[BPR-2504]]. Threads' Hide bot threads is remembered as the
	/// other filters are, and a fresh profile shows bot threads.
	void test_hide_bot_threads_is_remembered_for_the_next_pull_request()
	{
		auto                 memory = profile_memory{ };
		qt::workbench_window window;
		memory.attach(window);
		open_pull_request(window);
		show_list(window);
		process_events();
		// RFC-BPR-0146, owner amendment of 2026-12-09: Tree's Hide bots is
		// Discuss's one bar's.
		auto* const chip = window.conversation_panel()->fold_bots_button();
		expect(window.discuss_bar()->isAncestorOf(chip) && !chip->isChecked() && !window.finder()->filters().HideBots, "a fresh profile shows bot threads");
		chip->click();
		process_events();
		// [[BPR-2577]]. One choice for Discuss, whichever layout shows.
		expect(memory.Defaults.Discuss == core::view_filter_choice{ .HideBots = true } && window.view_filters().Discuss.HideBots && !memory.Defaults.ReviewComments,
			   "a press is remembered as Discuss's choice, whose bar it is, and no other view's");
		open_pull_request(window);
		show_list(window);
		process_events();
		expect(chip->isChecked() && window.finder()->filters().HideBots, "the next pull request opens with it on");
		chip->click();
		process_events();
		expect(memory.Defaults.Discuss == core::view_filter_choice{ }, "turned off, it is remembered off");
		open_pull_request(window);
		show_list(window);
		process_events();
		expect(!chip->isChecked() && !window.finder()->filters().HideBots, "and the next pull request opens with it off");
	}

	/// \brief [[BPR-2504]]. The owner: Threads' Hide bot threads uses the rule
	/// Discuss folds bots by. Through one window, with the repository's marks
	/// the window hands both, Discuss and Threads call the same authors bots,
	/// before and after a mark.
	void test_discuss_and_threads_classify_the_same_authors()
	{
		auto                 memory = profile_memory{ };
		qt::workbench_window window;
		memory.attach(window);
		auto preferences = core::discuss_preferences{ };
		window.set_discuss_preferences([&preferences] { return preferences; },
									   [&preferences](const std::string& aRepository, const std::string& aLogin, const bool aBot) {
										   preferences = core::mark_author(std::move(preferences), aRepository, aLogin, aBot);
									   });
		auto pullRequest           = application::github_pull_request_projection{ .ReviewThreadsAvailable = true };
		pullRequest.Hostname       = "github.com";
		pullRequest.Owner          = "bpr-fixtures";
		pullRequest.RepositoryName = "conversations";
		window.publish(application::github_presentation_update{ .PullRequest = pullRequest });
		process_events();
		const auto  repository = core::repository_mark_key("github.com", "bpr-fixtures", "conversations");
		auto* const discuss    = window.conversation_panel()->cards();
		auto* const threads    = window.finder();
		const auto  agree      = [&](const std::string_view aWhen) {
			for (const auto login : { "github-actions[bot]", "Fixture-Lint[BOT]", "[bot]", "botanist", "jiayin", "ghost", "", "release-helper", "codecov[bot]" }) {
				expect(discuss->treats_as_bot(login) == threads->treats_as_bot(login), std::string{ "Discuss and Threads agree on " } + login + " " + std::string{ aWhen });
			}
		};
		agree("by GitHub alone");
		expect(threads->treats_as_bot("codecov[bot]") && !threads->treats_as_bot("release-helper") && !threads->treats_as_bot(""), "GitHub's Apps are bots, a person or a deleted account is not");
		preferences = core::mark_author(core::mark_author(std::move(preferences), repository, "release-helper", true), repository, "codecov[bot]", false);
		window.set_discuss_preferences([&preferences] { return preferences; }, { });
		process_events();
		agree("after the repository's marks");
		expect(threads->treats_as_bot("release-helper") && !threads->treats_as_bot("codecov[bot]"), "both take the marks");
	}

	/// \brief The profile's settings as the composition holds them: a record
	/// one window asks for is published to every window.
	struct profile_behaviour
	{
		application::review_behaviour_settings Record;
		std::vector<qt::workbench_window*>     Windows;

		void attach(qt::workbench_window& aWindow)
		{
			Windows.push_back(&aWindow);
			aWindow.set_behaviour_dispatch([this](const application::review_behaviour_settings& aAsked) {
				Record = aAsked;
				for (auto* const window : Windows) {
					window->publish(application::workbench_projection{ .Behaviour = Record });
				}
			});
			aWindow.publish(application::workbench_projection{ .Behaviour = Record });
		}
	};

	[[nodiscard]] auto quick_of(std::initializer_list<core::discuss_filter> aFilters) -> core::discuss_quick_filters
	{
		auto quick = core::discuss_quick_filters{ };
		for (const auto filter : aFilters) {
			quick = core::pin_quick_filter(quick, filter, true);
		}
		return quick;
	}

	/// \brief A pull request with one review thread, so Discuss shows its bar.
	void open_pull_request_with_a_thread(qt::workbench_window& aWindow)
	{
		aWindow.publish(application::github_presentation_update{
			.PullRequest = application::github_pull_request_projection{
				.ReviewThreadCount      = 1U,
				.ReviewThreadsAvailable = true,
				.Conversations          = {
					application::github_conversation_projection{
						.Id       = "bar-thread",
						.Kind     = application::github_conversation_kind::review_thread,
						.Body     = "a remark",
						.Path     = "src/file.cpp",
						.Line     = 3U,
						.DiffSide = application::github_conversation_diff_side::right,
						.AnchorAvailability
						= application::github_conversation_anchor_availability::current,
					},
				},
			},
		});
		process_events();
	}

	/// \brief The faces the bar shows, left to right.
	[[nodiscard]] auto bar_faces(qt::workbench_window& aWindow) -> std::vector<core::discuss_filter>
	{
		auto* const panel = aWindow.conversation_panel();
		auto        faces = std::vector<core::discuss_filter>{ };
		const auto  face  = [&](const core::discuss_filter aFilter) -> QWidget* {
			switch (aFilter) {
			case core::discuss_filter::only_new:
				return panel->filter_unread_button();
			case core::discuss_filter::replies_to_you:
				return panel->filter_replies_button();
			case core::discuss_filter::threads_you_are_in:
				return panel->filter_mine_button();
			case core::discuss_filter::hide_resolved:
				return panel->filter_unresolved_button();
			case core::discuss_filter::hide_bots:
				return panel->fold_bots_button();
			case core::discuss_filter::label:
				return aWindow.finder()->label_button();
			case core::discuss_filter::show:
				return aWindow.finder()->drafts_button();
			case core::discuss_filter::file:
				break;
			}
			return panel->only_this_file_button();
		};
		auto shown = std::vector<std::pair<int, core::discuss_filter>>{ };
		for (const auto filter : core::every_discuss_filter) {
			auto* const widget = face(filter);
			if (widget->isVisibleTo(&aWindow)) {
				shown.emplace_back(widget->mapTo(panel->discuss_controls(), QPoint{ 0, 0 }).x() + (widget->mapTo(panel->discuss_controls(), QPoint{ 0, 0 }).y() * 10000), filter);
			}
		}
		std::ranges::sort(shown);
		for (const auto& [at, filter] : shown) {
			faces.push_back(filter);
		}
		return faces;
	}

	/// \brief RFC-BPR-0146 AC11 ([[BPR-2577]]). Ticking, unticking and
	/// reordering in Settings changes the quick filters on the bar of every
	/// open window, in that order; a pin in the Filters menu is the same box;
	/// a filter that is on and not quick is a pill whose × turns it off; with
	/// no quick filter the bar is Find, Filters and the pills.
	void test_quick_filters_are_the_profiles_in_every_window()
	{
		auto                 memory    = profile_memory{ };
		auto                 behaviour = profile_behaviour{ };
		qt::workbench_window first;
		qt::workbench_window second;
		for (auto* const window : { &first, &second }) {
			memory.attach(*window);
			behaviour.attach(*window);
			window->resize(1500, 900);
			window->show();
			open_pull_request_with_a_thread(*window);
			window->choose_modality(qt::review_modality::discuss);
		}
		process_events();
		const auto fresh = std::vector{ core::discuss_filter::only_new, core::discuss_filter::replies_to_you, core::discuss_filter::threads_you_are_in, core::discuss_filter::hide_resolved };
		expect(bar_faces(first) == fresh && bar_faces(second) == fresh, "a fresh profile's bar: Only new, Replies to you, Threads you're in, Hide resolved");
		auto* const list = first.quick_filters_editor();
		expect(list != nullptr && list->quick_filters() == core::default_discuss_quick_filters() && first.settings()->page_widget(qt::settings_page::comments)->isAncestorOf(list),
			   "Settings › Comments holds the list, showing the profile's quick filters");
		expect(list->item(0)->data(qt::discuss_quick_filters_editor::filter_role).toInt() == static_cast<int>(core::discuss_filter::only_new) && list->item(4) == list->separator_item()
				   && !list->separator_item()->isHidden(),
			   "ticked rows first in the bar's order, then a rule, then the rest");

		// Tick in Settings: every window's bar gains it, at the end.
		list->item_of(core::discuss_filter::hide_bots)->setCheckState(Qt::Checked);
		process_events();
		const auto ticked = std::vector{ core::discuss_filter::only_new, core::discuss_filter::replies_to_you, core::discuss_filter::threads_you_are_in, core::discuss_filter::hide_resolved,
										 core::discuss_filter::hide_bots };
		expect(behaviour.Record.QuickFilters == quick_of({ core::discuss_filter::only_new, core::discuss_filter::replies_to_you, core::discuss_filter::threads_you_are_in, core::discuss_filter::hide_resolved, core::discuss_filter::hide_bots }),
			   "a tick asks the profile for the list with it at the end");
		expect(bar_faces(first) == ticked && bar_faces(second) == ticked, "both windows' bars gain Hide bots at the end");
		expect(second.quick_filters_editor()->quick_filters() == behaviour.Record.QuickFilters, "the other window's Settings list shows it too");

		// Reorder with Alt+Up: Hide bots before Hide resolved, everywhere.
		list->setCurrentItem(list->item_of(core::discuss_filter::hide_bots));
		QKeyEvent up{ QEvent::KeyPress, Qt::Key_Up, Qt::AltModifier };
		QApplication::sendEvent(list, &up);
		process_events();
		const auto moved = std::vector{ core::discuss_filter::only_new, core::discuss_filter::replies_to_you, core::discuss_filter::threads_you_are_in, core::discuss_filter::hide_bots,
										core::discuss_filter::hide_resolved };
		expect(bar_faces(first) == moved && bar_faces(second) == moved, "Alt+Up moves Hide bots before Hide resolved on both bars");

		// Untick in the other window's list.
		second.quick_filters_editor()->item_of(core::discuss_filter::only_new)->setCheckState(Qt::Unchecked);
		process_events();
		const auto unticked = std::vector{ core::discuss_filter::replies_to_you, core::discuss_filter::threads_you_are_in, core::discuss_filter::hide_bots, core::discuss_filter::hide_resolved };
		expect(bar_faces(first) == unticked && bar_faces(second) == unticked, "an untick in either window takes Only new off both bars");

		// A filter on and not quick is a pill whose × turns it off; only the
		// window it was chosen in filters.
		auto* const panel = first.conversation_panel();
		panel->filter_unread_button()->click();
		process_events();
		auto* const pill = panel->filter_pill(core::discuss_filter::only_new);
		expect(panel->filter_unread_button()->isChecked() && pill->isVisibleTo(&first) && !second.conversation_panel()->filter_pill(core::discuss_filter::only_new)->isVisibleTo(&second),
			   "Only new, on and not quick, shows as a pill in its window only");
		panel->filter_pill_off(core::discuss_filter::only_new)->click();
		process_events();
		expect(!panel->filter_unread_button()->isChecked() && !pill->isVisibleTo(&first) && !memory.Defaults.Discuss->OnlyNew, "its × turns Only new off, remembered off");

		// A pin in the Filters menu ticks the same box.
		panel->filters_button()->click();
		process_events();
		auto* const menu = panel->filters_menu();
		expect(menu != nullptr, "Filters opens its menu");
		const auto  pin = panel->filters_menu_pin(core::discuss_filter::only_new);
		QMouseEvent release{ QEvent::MouseButtonRelease, QPointF{ pin.center() }, menu->mapToGlobal(QPointF{ pin.center() }), Qt::LeftButton, Qt::NoButton, Qt::NoModifier };
		QApplication::sendEvent(menu, &release);
		process_events();
		expect(core::is_quick(behaviour.Record.QuickFilters, core::discuss_filter::only_new) && list->item_of(core::discuss_filter::only_new)->checkState() == Qt::Checked
				   && second.conversation_panel()->filter_unread_button()->isVisibleTo(&second),
			   "the pin asks the profile; Settings and the other window follow");
		menu->close();
		process_events();

		// No quick filter: Find, Filters and the pills.
		behaviour.Record.QuickFilters = core::discuss_quick_filters{ };
		for (auto* const window : behaviour.Windows) {
			window->publish(application::workbench_projection{ .Behaviour = behaviour.Record });
		}
		process_events();
		panel->filter_unresolved_button()->click();
		process_events();
		expect(bar_faces(first).empty() && first.finder()->search_box()->isVisibleTo(&first) && panel->filters_button()->isVisibleTo(&first)
				   && panel->filter_pill(core::discuss_filter::hide_resolved)->isVisibleTo(&first),
			   "with no quick filter the bar is Find, Filters and the pills");
		first.close();
		second.close();
	}

	/// \brief RFC-BPR-0146 AC07 ([[BPR-2577]]). The bar is one row when Find
	/// at its least width, the filters and the trailing items fit, and two
	/// otherwise: Find, the counts and the switch above; the filters below.
	/// No chip is clipped, shrunk or without its words.
	void test_the_bar_takes_two_rows_when_one_does_not_fit()
	{
		auto                 memory    = profile_memory{ };
		auto                 behaviour = profile_behaviour{ };
		qt::workbench_window window;
		memory.attach(window);
		behaviour.attach(window);
		window.resize(1600, 900);
		window.show();
		open_pull_request_with_a_thread(window);
		window.choose_modality(qt::review_modality::discuss);
		process_events();
		auto* const panel = window.conversation_panel();
		auto* const band  = panel->discuss_controls();
		auto* const find  = window.finder()->search_box();
		const auto  check = [&](const int aWidth) {
			window.resize(aWidth, 900);
			process_events();
			const auto chips = std::vector<QAbstractButton*>{ panel->filter_unread_button(), panel->filter_replies_button(), panel->filter_mine_button(),
															  panel->filter_unresolved_button(), panel->filters_button() };
			for (auto* const chip : chips) {
				const auto box = QRect{ chip->mapTo(band, QPoint{ 0, 0 }), chip->size() };
				expect(band->rect().contains(box) && chip->width() >= chip->sizeHint().width(), "every chip is whole, at its own width");
				expect(chip->accessibleName().endsWith(QStringLiteral(", off")) || chip == panel->filters_button(), "every chip's name says whether it is on");
			}
			const auto findRow = find->mapTo(band, QPoint{ 0, 0 }).y() + (find->height() / 2);
			const auto chipRow = panel->filter_unread_button()->mapTo(band, QPoint{ 0, 0 }).y() + (panel->filter_unread_button()->height() / 2);
			const auto counts  = panel->discuss_summary()->mapTo(band, QPoint{ 0, 0 }).y() + (panel->discuss_summary()->height() / 2);
			expect(std::abs(counts - findRow) <= 1, "the counts stand on Find's row");
			return std::pair{ panel->bar_rows(), chipRow > findRow + 4 };
		};
		const auto wide = check(1600);
		expect(wide.first == 1 && !wide.second, "wide, the bar is one row");
		const auto narrow = check(900);
		expect(narrow.first == 2 && narrow.second, "narrow, the filters take a second row under Find");
		// AC07: every width down to 640, each chip whole and named.
		for (const auto width : { 1440, 1280, 1100, 820, 760, 700, 640 }) {
			const auto rows = check(width);
			expect(rows.first == 1 || rows.second, "two rows put the filters under Find");
		}
		window.close();
	}
} // namespace

auto main(int argc, char** argv) -> int
{
	QApplication application{ argc, argv };
	test_two_windows_diverge_and_the_next_pull_request_opens_with_the_memory();
	test_the_first_filter_preference_seeds_review_comments_and_a_settings_choice_is_remembered();
	test_fold_bots_is_remembered_for_the_next_pull_request();
	test_replies_and_threads_youre_in_are_remembered_for_the_next_pull_request();
	test_hide_bot_threads_is_remembered_for_the_next_pull_request();
	test_discuss_and_threads_classify_the_same_authors();
	test_quick_filters_are_the_profiles_in_every_window();
	test_the_bar_takes_two_rows_when_one_does_not_fit();
	std::cout << "view-filter-memory-window:pass\n";
	return EXIT_SUCCESS;
}
