// [[BPR-1844]]. Two windows over one profile memory: each pull request opens
// with the last filters chosen in any window, and a choice never reaches a
// window that is already open. [[BPR-2492]], [[BPR-2494]]: Discuss's Fold
// bots, Replies to you and Threads you're in too.
#include "bpr/qt/conversation_cards_view.hpp"
#include "bpr/qt/conversation_finder.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QAbstractButton>
#include <QApplication>
#include <QToolButton>

#include <cstdlib>
#include <iostream>
#include <string_view>
#include <utility>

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

	[[nodiscard]] auto threads_chip(qt::workbench_window& aWindow, const char* const aName) -> QAbstractButton*
	{
		auto* const chip = aWindow.finder()->findChild<QAbstractButton*>(QString::fromLatin1(aName));
		expect(chip != nullptr, "the Threads page has its filter chip");
		return chip;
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

		// Threads in the first window.
		first.choose_modality(qt::review_modality::threads);
		process_events();
		threads_chip(first, "threadFinderHideResolved")->click();
		process_events();
		expect(memory.Defaults.Threads == hide && first.finder()->filters().HideResolved, "a press on Threads is remembered");
		second.choose_modality(qt::review_modality::threads);
		process_events();
		expect(!second.finder()->filters().HideResolved, "the second window's Threads is still its own");

		// A window's own change, not the reviewer's, is not remembered.
		const auto told    = memory.Told;
		auto       filters = second.finder()->filters();
		filters.OnlyNew    = true;
		second.finder()->set_filters(std::move(filters));
		process_events();
		expect(second.finder()->filters().OnlyNew && memory.Told == told && !memory.Defaults.Threads->OnlyNew, "a filter the window sets changes the window and leaves the memory");

		// The second window opens another pull request: every view takes the memory.
		open_pull_request(second);
		second.choose_modality(qt::review_modality::threads);
		process_events();
		expect(second.finder()->filters().HideResolved && !second.finder()->filters().OnlyNew, "Threads opens with the last Threads choice, made in the other window");
		second.choose_modality(qt::review_modality::discuss);
		process_events();
		expect(shows(*b, hide), "Discuss opens with the last Discuss choice");
		second.choose_modality(qt::review_modality::review);
		process_events();
		expect(shows(*b, onlyNew), "Review's Comments opens with the last Review Comments choice, made in the other window");
		expect(second.view_filters() == core::view_filter_state{ .Discuss = hide, .Threads = hide, .ReviewComments = onlyNew }, "the window's state is the memory it opened with");

		// And the first window, never reopened, kept what it had.
		first.choose_modality(qt::review_modality::discuss);
		process_events();
		expect(shows(*a, none), "the first window was never pushed the memory");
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
		expect(memory.Defaults.Discuss == core::view_filter_choice{ .FoldBots = true } && window.view_filters().Discuss.FoldBots, "pressing Fold bots is remembered as Discuss's choice");
		other.choose_modality(qt::review_modality::discuss);
		process_events();
		expect(!other.conversation_panel()->fold_bots_button()->isChecked(), "a window already open keeps its own");

		// The next pull request, Discuss shown as it opens.
		open_pull_request(window);
		process_events();
		expect(bots->isChecked() && panel->cards()->filters().FoldBots, "the next pull request opens with Fold bots on, the list folding with it");
		expect(window.view_filters().Discuss == core::view_filter_choice{ .FoldBots = true }, "the window's state is the memory it opened with");

		// Review's Comments has no Fold bots: a press there leaves it remembered.
		window.choose_modality(qt::review_modality::review);
		process_events();
		panel->filter_unread_button()->click();
		process_events();
		expect(memory.Defaults.Discuss->FoldBots && !memory.Defaults.ReviewComments->FoldBots, "a Review's Comments choice holds no Fold bots and leaves Discuss's");

		// Another window chooses last: off. The first window's next pull
		// request takes that.
		open_pull_request(other);
		other.choose_modality(qt::review_modality::discuss);
		process_events();
		expect(other.conversation_panel()->fold_bots_button()->isChecked(), "the other window's next pull request opens with it on");
		other.conversation_panel()->fold_bots_button()->click();
		process_events();
		expect(!memory.Defaults.Discuss->FoldBots, "turned off there, it is remembered off");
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
}

auto main(int argc, char** argv) -> int
{
	QApplication application{ argc, argv };
	test_two_windows_diverge_and_the_next_pull_request_opens_with_the_memory();
	test_the_first_filter_preference_seeds_review_comments_and_a_settings_choice_is_remembered();
	test_fold_bots_is_remembered_for_the_next_pull_request();
	test_replies_and_threads_youre_in_are_remembered_for_the_next_pull_request();
	std::cout << "view-filter-memory-window:pass\n";
	return EXIT_SUCCESS;
}
