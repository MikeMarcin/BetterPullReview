#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "../support/window_system_keys.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/document_tab_strip.hpp"
#include "bpr/qt/epoch_comparison_control.hpp"
#include "bpr/qt/files_tree.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"
#include "bpr/qt/review_draft_editor.hpp"
#include "bpr/qt/workbench_drawer.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QPlainTextEdit>
#include <QStatusBar>
#include <QTabBar>
#include <QTemporaryDir>
#include <QThread>
#include <QToolBar>
#include <QToolButton>

#include <algorithm>
#include <array>
#include <functional>
#include <iostream>
#include <memory>
#include <string_view>

namespace {
	using namespace bpr;
	using tests::expect;
	using access = app::detail::github_application_fixture_access;

	using bpr::tests::wait_for_state;

	void settle()
	{
		auto elapsed = QElapsedTimer{ };
		elapsed.start();
		while (elapsed.elapsed() < 150) {
			QApplication::processEvents();
			QThread::msleep(1);
		}
	}

	auto shown(const qt::workbench_window& aWindow, const core::file_identity aFile) -> bool
	{
		const auto* surface = aWindow.comparison_surface();
		return surface->current_result() && surface->current_context()
			&& surface->current_context()->Key.File == aFile && !surface->geometry_pending();
	}

	void open(app::github_application& aApplication, const core::file_identity aFile)
	{
		auto& window = aApplication.window();
		window.choose_modality(qt::review_modality::review);
		wait_for_state([&] { return !access::epoch_refresh_identity(aApplication).TabPending; }, "Review restoration settles before explicit file gesture");
		const auto index = window.files_drawer()->contents()->index_for_file(aFile);
		expect(index.isValid(), "requested file belongs to accepted actionable catalogue");
		window.files_drawer()->contents_view()->setCurrentIndex(index);
		wait_for_state([&] { return shown(window, aFile) && !access::epoch_refresh_identity(aApplication).TabPending; }, "ordinary Git/cache comparison displays selected file");
	}

	auto group_ordinal(const qt::workbench_window& aWindow) -> std::size_t
	{
		const auto* surface  = aWindow.comparison_surface();
		const auto& selected = surface->selection();
		if (!selected || !selected->Group || !surface->current_result()) {
			return 0U;
		}
		const auto& groups = surface->current_result()->Alignment.Groups;
		const auto  found  = std::ranges::find(groups, *selected->Group, &core::change_group::Id);
		return found == groups.end() ? 0U : static_cast<std::size_t>(std::ranges::distance(groups.begin(), found) + 1);
	}

	void render(qt::workbench_window& aWindow, const QString& aName)
	{
		const auto root = qEnvironmentVariable("BPR_REVIEW_NAVIGATION_RENDER_ROOT");
		if (!root.isEmpty()) {
			expect(QDir{ }.mkpath(root) && aWindow.grab().save(root + QLatin1Char{ '/' } + aName + QStringLiteral(".png")), "full composed window rendered");
		}
	}

	/// [[BPR-1539]]. Opening another pull request from Home, pasted twice as
	/// the owner did, starts its tabs again. The previous pull request's tab
	/// named a comparison the core never admits for the next one, so every
	/// file and change arrow refused its press while the tree still chose files.
	void run_pull_request_switch_course()
	{
		QTemporaryDir temporary{ QDir::tempPath() + QStringLiteral("/bpr-review-navigation-switch-XXXXXX") };
		const auto    dataRoot = e2e::private_data_root(temporary);
		expect(dataRoot.has_value(), "private switch course root");
		auto options                   = app::detail::github_public_path_fixture_options{ };
		options.ApplicationDataRoot    = dataRoot;
		options.IndependentWindowReads = true;
		options.RepeatReadSessions     = true;
		std::unique_ptr<app::github_application> application;
		bool                                     terminal = false;
		auto                                     startup  = access::start(app::detail::github_public_path_fixture::github_com, options, [&](auto aResult) {
			terminal = true;
			if (aResult) {
				application = std::move(*aResult);
			}
		});
		wait_for_state([&] { return terminal && startup->is_quiescent(); }, "switch course startup terminal");
		expect(application != nullptr, "switch course composition starts");
		application->show();
		auto& window = application->window();
		window.resize(1280, 860);
		window.github_connect_action()->trigger();
		wait_for_state([&] { return window.github_open_action()->isEnabled(); }, "switch course account connects");
		const auto paste = [&](const QString& aText) {
			window.home_open_bar()->setText(aText);
			window.home_open_action()->trigger();
		};
		const auto settled = [&] { return !access::epoch_refresh_identity(*application).TabPending && window.comparison_surface()->current_result() != nullptr; };
		paste(QStringLiteral("octo-org/review-repository#17"));
		wait_for_state([&] { return !window.showing_home() && window.next_file_action()->isEnabled(); }, "first pull request opens");
		window.next_file_action()->trigger();
		wait_for_state([&] { return window.current_modality() == qt::review_modality::review && settled() && !window.document_tabs()->tabs().empty(); }, "first pull request reads a file in a Review tab");
		const auto first     = access::epoch_refresh_identity(*application);
		const auto firstFile = first.SelectedFile;
		expect(first.AcceptedComparison.has_value(), "first pull request has an accepted comparison");
		const auto firstAuthority = first.AcceptedComparison->Left.Identity.Authority;
		expect(firstFile.has_value(), "first pull request's file is selected");

		window.choose_home(true);
		settle();
		paste(QStringLiteral("octo-org/review-repository#18"));
		paste(QStringLiteral("octo-org/review-repository#18"));
		wait_for_state([&] { const auto identity = access::epoch_refresh_identity(*application); return !window.showing_home() && window.next_file_action()->isEnabled() && identity.AcceptedComparison && identity.AcceptedComparison->Left.Identity.Authority != firstAuthority; }, "second pull request opens after a repeated paste");
		settle();
		expect(window.document_tabs()->tabs().empty(), "another pull request starts without the previous pull request's tabs");

		window.choose_modality(qt::review_modality::review);
		settle();
		window.next_file_action()->trigger();
		wait_for_state([&] { const auto identity = access::epoch_refresh_identity(*application); return settled() && identity.SelectedFile.has_value() && identity.ActiveTab && identity.ActiveTab->View.File == identity.SelectedFile && identity.AcceptedComparison == std::optional{ identity.ActiveTab->View.Comparison } && identity.ActiveTab->State == core::document_tab_view_state::ready; }, "Next file opens the second pull request's first file in its own tab");
		// The synthetic pull request has one file, so the file arrows state
		// their bounds; the refused press of the defect stated nothing.
		const auto secondFile = access::epoch_refresh_identity(*application).SelectedFile;
		for (const auto& [action, bound] : { std::pair{ window.next_file_action(), QStringLiteral("Last file in this pull request.") }, std::pair{ window.previous_file_action(), QStringLiteral("First file in this pull request.") } }) {
			window.statusBar()->clearMessage();
			action->trigger();
			wait_for_state([&] { return window.statusBar()->currentMessage() == bound; }, "file arrow states its bound in the second pull request");
			expect(access::epoch_refresh_identity(*application).SelectedFile == secondFile, "bounded file arrow keeps the file");
		}
		auto* surface = window.comparison_surface();
		expect(surface->current_result() && !surface->current_result()->Alignment.Groups.empty(), "second pull request's file has changes");
		while (surface->navigate_change(core::change_navigation_direction::previous, core::change_navigation_policy::stop)) { }
		settle();
		const auto groups = surface->current_result()->Alignment.Groups.size();
		const auto start  = group_ordinal(window);
		window.statusBar()->clearMessage();
		window.next_change_action()->trigger();
		if (groups > 1U) {
			wait_for_state([&] { return group_ordinal(window) == start + 1U; }, "Next change steps within the second pull request");
			window.previous_change_action()->trigger();
			wait_for_state([&] { return group_ordinal(window) == start; }, "Previous change steps back within the second pull request");
		} else {
			wait_for_state([&] { return window.statusBar()->currentMessage() == QStringLiteral("Last change in this file."); }, "Next change states its bound in the second pull request");
		}
		application->begin_shutdown();
		wait_for_state([&] { return application->status().ShutdownComplete; }, "switch course drains all commands");
		application.reset();
		expect(e2e::remove_course_root(temporary), "switch course root removed");
		std::cout << "pull request switch course passed\n"
				  << std::flush;
	}
}

int main(int aArgc, char** aArgv)
{
	QApplication qtApplication{ aArgc, aArgv };
	run_pull_request_switch_course();
	const auto    cancellationOnly = QCoreApplication::arguments().contains(QStringLiteral("--cancellation-only"));
	QTemporaryDir temporary{ QDir::tempPath() + QStringLiteral("/bpr-review-navigation-XXXXXX") };
	const auto    dataRoot = e2e::private_data_root(temporary);
	expect(dataRoot.has_value(), "private course root");
	auto options                = app::detail::github_public_path_fixture_options{ };
	options.ApplicationDataRoot = dataRoot;
	std::unique_ptr<app::github_application> application;
	bool                                     terminal = false;
	auto                                     startup  = access::start(app::detail::github_public_path_fixture::inline_drawer_v1, options, [&](auto aResult) {
		terminal = true;
		if (aResult) {
			application = std::move(*aResult);
		}
	});
	wait_for_state([&] { return terminal && startup->is_quiescent(); }, "composed startup terminal");
	expect(application != nullptr, "composition starts");
	application->show();
	auto& window = application->window();
	window.resize(1280, 860);
	const auto actions = std::array{ window.previous_file_action(), window.next_file_action(), window.previous_change_action(), window.next_change_action() };
	expect(std::ranges::none_of(actions, [](const QAction* aAction) { return aAction->isEnabled(); }), "inactive workbench disables navigation");
	window.github_connect_action()->trigger();
	wait_for_state([&] { return window.github_open_action()->isEnabled(); }, "fixture account connects");
	window.home_open_bar()->setText(QStringLiteral("bpr-fixtures/inline-drawer#22"));
	window.home_open_action()->trigger();
	wait_for_state([&] { return window.showing_overview() && window.overview_page()->projection().has_value() && window.next_file_action()->isEnabled(); }, "PR opens on Overview with navigation");
	expect(window.document_tabs()->tabs().empty(), "Overview creates no source tab");
	for (const auto modality : { qt::review_modality::overview, qt::review_modality::discuss }) {
		for (const auto command : { 2U, 3U }) {
			window.choose_modality(modality);
			settle();
			actions[command]->trigger();
			wait_for_state([&] { return window.current_modality() == qt::review_modality::review && window.statusBar()->currentMessage() == QStringLiteral("No file comparison is open."); }, "empty change command enters Review with exact no-comparison bound");
			expect(window.document_tabs()->tabs().empty() && !window.comparison_surface()->current_result(), "entry alone creates no tab or source");
			expect(QApplication::focusWidget() == window.review_bar()->widgetForAction(actions[command]), "empty Review focuses visible originating arrow");
		}
	}
	window.choose_modality(qt::review_modality::overview);
	settle();
	window.next_file_action()->trigger();
	wait_for_state([&] { return window.current_modality() == qt::review_modality::review && window.comparison_surface()->current_result(); }, "shortest public path: Next file enters Review and opens first file");
	const auto* files = window.files_drawer()->contents();
	auto        order = std::vector<core::file_identity>{ };
	for (int row = 0; row < files->rowCount(); ++row) {
		if (const auto file = files->file_at(files->index(row))) {
			order.push_back(*file);
		}
	}
	expect(order.size() >= 3, "accepted actionable file order available");
	wait_for_state([&] { return shown(window, order.front()) && !access::epoch_refresh_identity(*application).TabPending; }, "no-tab Next file opens first actionable file exactly once");
	const auto longFile = core::file_identity_of("src/ui/conversation_cards_view.cpp");
	open(*application, longFile);
	expect(window.comparison_surface()->current_result()->Alignment.Groups.size() >= 3, "real Git-backed course has separated changes");
	const auto commands = std::array{ core::workbench_command_id::previous_file, core::workbench_command_id::next_file, core::workbench_command_id::previous_change, core::workbench_command_id::next_change };
	const auto longTab  = access::epoch_refresh_identity(*application).ActiveTab;
	expect(longTab.has_value(), "active source tab");

	// Owner amendment to RFC-BPR-0146 ([[BPR-2576]], 2026-12-09): "Next file
	// and previous file shouldn't take me out of discuss." While Discuss
	// shows, the file commands step Discuss's own files (its course is
	// application_discuss_one_page_public_path); the change commands still
	// enter Review.
	const auto stays_in_discuss = [](const qt::review_modality aModality, const std::size_t aCommand) {
		return aModality == qt::review_modality::discuss && aCommand < 2U;
	};
	if (!cancellationOnly) {
		// Each entry point shares the action. Physical keys traverse Qt's shortcut
		// map, while menu activation and toolbar clicks use the same QAction.
		for (const auto modality : { qt::review_modality::overview, qt::review_modality::discuss }) {
			for (std::size_t command = 0U; command < commands.size(); ++command) {
				for (int entry = 0; entry < 3; ++entry) {
					std::cout << "navigation modality=" << static_cast<int>(modality) << " command=" << command << " entry=" << entry << '\n'
							  << std::flush;

					open(*application, command < 2U ? order[1] : longFile);
					if (command >= 2U) {
						while (window.comparison_surface()->navigate_change(core::change_navigation_direction::previous, core::change_navigation_policy::stop)) { }
						settle();
					}
					if (command == 2U) {
						static_cast<void>(window.comparison_surface()->navigate_change(core::change_navigation_direction::next, core::change_navigation_policy::stop));
						wait_for_state([&] { return group_ordinal(window) == 2U; }, "previous-change case begins on second change");
					} else if (command == 3U) {
						while (group_ordinal(window) > 1U) {
							static_cast<void>(window.comparison_surface()->navigate_change(core::change_navigation_direction::previous, core::change_navigation_policy::stop));
						}
						settle();
					}
					const auto beforeGroup = group_ordinal(window);
					window.choose_modality(modality);
					settle();
					expect(window.current_modality() == modality, "originating modality visible");
					auto* action = actions[command];
					if (entry == 0) {
						auto* button = window.review_bar()->widgetForAction(action);
						expect(button && button->isVisible(), "real navigation button visible");
						qobject_cast<QToolButton*>(button)->click();
					} else if (entry == 1) {
						expect(window.view_menu()->actions().contains(action), "View menu owns navigation action");
						action->trigger();
					} else {
						window.modality()->setFocus();
						QApplication::processEvents();
						const auto key = action->shortcut()[0];
						tests::window_system_key(window, key.key(), key.keyboardModifiers());
					}
					if (stays_in_discuss(modality, command)) {
						settle();
						expect(window.current_modality() == qt::review_modality::discuss && shown(window, order[1]), "a file command in Discuss stays in Discuss and leaves Review's file as it was");
						continue;
					}
					wait_for_state([&] { return window.current_modality() == qt::review_modality::review && !access::epoch_refresh_identity(*application).TabPending
											 && (command < 2U ? shown(window, order[command == 0U ? 0U : 2U]) : shown(window, longFile) && group_ordinal(window) == (command == 2U ? beforeGroup - 1U : beforeGroup + 1U)); }, "each real action enters Review and performs exactly one ordinary step");
					expect(window.comparison_surface()->isAncestorOf(QApplication::focusWidget()), "navigation focuses visible Review content");
				}
			}
		}
		render(window, QStringLiteral("01-change-entry"));

		// Exact bounds still enter, retain reading and show the existing status.
		auto observedBound = QElapsedTimer{ };
		auto boundObserver = QObject{ };
		QObject::connect(window.statusBar(), &QStatusBar::messageChanged, &boundObserver, [&](const QString& aMessage) {
			if (aMessage == QStringLiteral("Last change in this file.") && !observedBound.isValid()) {
				observedBound.start();
			}
		});
		for (const auto modality : { qt::review_modality::overview, qt::review_modality::discuss }) {
			for (std::size_t command = 0U; command < commands.size(); ++command) {
				open(*application, command < 2U ? (command == 0U ? order.front() : order.back()) : longFile);
				if (command == 3U) {
					while (window.comparison_surface()->navigate_change(core::change_navigation_direction::next, core::change_navigation_policy::stop)) { }
					settle();
				} else if (command == 2U) {
					while (window.comparison_surface()->navigate_change(core::change_navigation_direction::previous, core::change_navigation_policy::stop)) { }
					settle();
				}
				const auto before    = access::epoch_refresh_identity(*application).ActiveTab;
				const auto selection = window.comparison_surface()->selection();
				window.choose_modality(modality);
				settle();
				window.statusBar()->clearMessage();
				std::cout << "bound modality=" << static_cast<int>(modality) << " command=" << command << '\n'
						  << std::flush;
				observedBound.invalidate();
				actions[command]->trigger();
				if (stays_in_discuss(modality, command)) {
					settle();
					const auto kept = access::epoch_refresh_identity(*application).ActiveTab;
					expect(window.current_modality() == qt::review_modality::discuss && kept && before && kept->Id == before->Id && kept->View.File == before->View.File,
						   "a file command at Review's bound in Discuss stays in Discuss and leaves Review's file as it was");
					continue;
				}
				const auto messages = std::array{ QStringLiteral("First file in this pull request."), QStringLiteral("Last file in this pull request."), QStringLiteral("First change in this file."), QStringLiteral("Last change in this file.") };
				wait_for_state([&] { return window.current_modality() == qt::review_modality::review && !access::epoch_refresh_identity(*application).TabPending && window.statusBar()->currentMessage() == messages[command]; }, "bound enters Review and displays exact existing explanation");
				const auto after = access::epoch_refresh_identity(*application).ActiveTab;
				expect(after && before && after->Id == before->Id && after->View.File == before->View.File && after->View.Comparison == before->View.Comparison && window.comparison_surface()->selection() == selection, "bound preserves file, pair and semantic reading position");
			}
		}
		const auto beforeRenderAge = observedBound.isValid() ? observedBound.elapsed() : -1;
		render(window, QStringLiteral("02-bounded-entry"));
		std::cout << "bound-lifetime before-render-ms=" << beforeRenderAge
				  << " after-render-ms=" << (observedBound.isValid() ? observedBound.elapsed() : -1) << '\n'
				  << std::flush;
		// The message owns its three seconds from emission. Rendering the
		// evidence image has already used part of that lifetime.
		expect(observedBound.isValid(), "the originating bound message was observed");
		const auto boundTimer = observedBound;
		while (boundTimer.elapsed() < 2600) {
			QApplication::processEvents();
			QThread::msleep(1);
		}
		std::cout << "bound-lifetime observation-ms=" << boundTimer.elapsed()
				  << " message-age-ms=" << (observedBound.isValid() ? observedBound.elapsed() : -1)
				  << " message-present=" << (window.statusBar()->currentMessage() == QStringLiteral("Last change in this file.")) << '\n'
				  << std::flush;
		expect(window.statusBar()->currentMessage() == QStringLiteral("Last change in this file."), "bound explanation remains for almost three seconds");
		wait_for_state([&] { return window.statusBar()->currentMessage().isEmpty(); }, "three-second bound message clears");
		expect(boundTimer.elapsed() < 3600, "bound message has existing three-second lifetime");

		// Hide Drawers is remembered on entry; subsequent presses do not reapply a preset.
		window.toggle_drawers_action()->trigger();
		settle();
		const auto drawersHidden = !window.files_drawer()->isVisible() && !window.conversations_drawer()->isVisible();
		expect(drawersHidden, "Review drawers hidden by ordinary command");
		window.choose_modality(qt::review_modality::discuss);
		settle();
		window.previous_change_action()->trigger();
		wait_for_state([&] { return window.current_modality() == qt::review_modality::review && !access::epoch_refresh_identity(*application).TabPending; }, "returns through navigation");
		expect(!window.files_drawer()->isVisible() && !window.conversations_drawer()->isVisible(), "entry restores hidden Review arrangement");
		window.next_change_action()->trigger();
		settle();
		expect(!window.files_drawer()->isVisible() && !window.conversations_drawer()->isVisible(), "navigation inside Review preserves hidden drawers");
		window.toggle_drawers_action()->trigger();
		settle();
	}

	// An older active tab and newer sibling/window are deliberately distinct.
	open(*application, longFile);
	settle();
	const auto siblingReading = window.comparison_surface()->selection();
	window.document_tabs()->new_tab_button()->click();
	wait_for_state([&] { return window.document_tabs()->tabs().size() == 2 && !access::epoch_refresh_identity(*application).TabPending; }, "sibling tab opens");
	const auto sibling  = window.document_tabs()->tabs().front();
	auto*      controls = window.epoch_selectors();
	int        baseRow  = -1;
	for (int row = 0; row < controls->history_model()->rowCount(); ++row) {
		const auto anchor = controls->history_model()->anchor_at(controls->history_model()->index(row, 0));
		if (anchor && anchor->Identity.Kind == core::comparison_anchor_kind::epoch_base) {
			baseRow = row;
			break;
		}
	}
	expect(baseRow >= 0, "retained base selectable");
	controls->right_selector()->setCurrentIndex(baseRow);
	wait_for_state([&] { const auto identity = access::epoch_refresh_identity(*application); return identity.ActiveTab && identity.ActiveTab->View.Comparison.Left.Commit == identity.ActiveTab->View.Comparison.Right.Commit && shown(window, longFile) && !identity.TabPending; }, "active tab retains exact base/base material");
	settle();
	const auto older          = access::epoch_refresh_identity(*application).ActiveTab;
	const auto olderSelection = window.comparison_surface()->selection();
	auto       siblingMenu    = std::unique_ptr<QMenu>{ window.document_tabs()->make_tab_menu(sibling.Id, &window) };
	siblingMenu->findChild<QAction*>(QStringLiteral("documentTabMakeWindow"))->trigger();
	siblingMenu.reset();
	wait_for_state([&] { return access::tab_comparison_evidence(*application).Window != std::optional{ older->View.Comparison }; }, "window default uses newer sibling pair");
	window.choose_modality(qt::review_modality::overview);
	wait_for_state([&] { return access::epoch_refresh_identity(*application).AcceptedComparison != std::optional{ older->View.Comparison }; }, "Overview loads newer window comparison");
	window.next_change_action()->trigger();
	expect(window.current_modality() == qt::review_modality::review, "Review visible before asynchronous older material completes");
	wait_for_state([&] { return !access::epoch_refresh_identity(*application).TabPending && access::epoch_refresh_identity(*application).AcceptedComparison == std::optional{ older->View.Comparison }
						 && window.statusBar()->currentMessage() == QStringLiteral("This comparison has no changes to navigate."); }, "change navigation evaluates older tab's no-changes bound after restoration");
	const auto restoredOlder = access::epoch_refresh_identity(*application).ActiveTab;

	expect(restoredOlder && restoredOlder->Id == older->Id && restoredOlder->View.File == older->View.File && restoredOlder->View.Comparison == older->View.Comparison && window.comparison_surface()->selection() == olderSelection && window.document_tabs()->tabs().front().Pair == sibling.Pair, "older reading and sibling pair preserved");
	render(window, QStringLiteral("03-older-no-changes"));

	// A reverse head/base tab has real changes and an older right side, while
	// the window remains base/head. Both delayed change directions step that tab.
	int headRow = -1;
	for (int row = 0; row < controls->history_model()->rowCount(); ++row) {
		const auto anchor = controls->history_model()->anchor_at(controls->history_model()->index(row, 0));
		if (anchor && anchor->Identity.Kind == core::comparison_anchor_kind::epoch_head) {
			headRow = row;
			break;
		}
	}
	expect(headRow >= 0, "retained head selectable");
	controls->left_selector()->setCurrentIndex(headRow);
	wait_for_state([&] { return shown(window, longFile) && !access::epoch_refresh_identity(*application).TabPending && group_ordinal(window) == 1U; }, "reverse head/base material opens");
	const auto reverse = access::epoch_refresh_identity(*application).AcceptedComparison;
	for (const auto command : { 3U, 2U }) {
		window.choose_modality(qt::review_modality::discuss);
		wait_for_state([&] { return access::epoch_refresh_identity(*application).AcceptedComparison != reverse; }, "Discuss uses distinct newer window pair");
		actions[command]->trigger();
		expect(window.current_modality() == qt::review_modality::review, "delayed change reveals Review immediately");
		wait_for_state([&] { return access::epoch_refresh_identity(*application).AcceptedComparison == reverse && !access::epoch_refresh_identity(*application).TabPending && group_ordinal(window) == (command == 3U ? 2U : 1U); }, "delayed change performs exactly one step on reverse active-tab material");
		expect(window.document_tabs()->tabs().front().Pair == sibling.Pair, "delayed change preserves sibling view");
	}
	render(window, QStringLiteral("04-delayed-change"));
	controls->left_selector()->setCurrentIndex(baseRow);
	wait_for_state([&] { return access::epoch_refresh_identity(*application).AcceptedComparison == std::optional{ older->View.Comparison } && shown(window, longFile) && !access::epoch_refresh_identity(*application).TabPending; }, "base/base comparison restored for file course");

	// A delayed file command steps once on the old pair; a later file gesture
	// wins. Entered from Overview: in Discuss the file commands step
	// Discuss's own files.
	open(*application, order[4]);
	const auto oldPair = access::epoch_refresh_identity(*application).AcceptedComparison;
	window.choose_modality(qt::review_modality::overview);
	wait_for_state([&] { return access::epoch_refresh_identity(*application).AcceptedComparison != oldPair; }, "Overview restores newer window context");
	window.next_file_action()->trigger();
	wait_for_state([&] { return shown(window, order[5]) && !access::epoch_refresh_identity(*application).TabPending; }, "delayed file navigation steps once after old pair restoration");
	expect(access::epoch_refresh_identity(*application).AcceptedComparison == oldPair && window.document_tabs()->tabs().front().Pair == sibling.Pair, "file step retains active older pair and sibling");
	open(*application, order[4]);
	window.choose_modality(qt::review_modality::overview);
	wait_for_state([&] { return access::epoch_refresh_identity(*application).AcceptedComparison != oldPair; }, "newer window context returns");
	window.next_file_action()->trigger();
	window.previous_file_action()->trigger();
	wait_for_state([&] { return shown(window, order[3]) && !access::epoch_refresh_identity(*application).TabPending; }, "later retained command supersedes earlier delayed step");

	// This added file exists at head and is absent from both sides of the
	// active base/base tab. The newer hidden material cannot lend a step.
	const auto missingFile = core::file_identity_of("docs/api/v2/endpoints.md");
	window.files_drawer()->contents_view()->setCurrentIndex(window.files_drawer()->contents()->index_for_file(missingFile));
	wait_for_state([&] { const auto identity = access::epoch_refresh_identity(*application); return identity.ActiveTab && identity.ActiveTab->View.File == missingFile && !identity.TabPending && !window.comparison_surface()->current_result(); }, "added file is unavailable at exact older pair");
	for (const auto command : { 1U, 3U }) {
		window.choose_modality(qt::review_modality::overview);
		wait_for_state([&] { return shown(window, missingFile) && access::epoch_refresh_identity(*application).AcceptedComparison != oldPair; }, "newer Overview can read added file");
		window.statusBar()->clearMessage();
		actions[command]->trigger();
		wait_for_state([&] { const auto identity = access::epoch_refresh_identity(*application); return identity.ActiveTab && identity.ActiveTab->View.File == missingFile && identity.AcceptedComparison == oldPair && !identity.TabPending && !window.comparison_surface()->current_result() && window.comparison_surface()->status_text() == QStringLiteral("The selected file is absent from both revisions."); }, "unavailable exact Review material refuses retained file/change step without newer fallback");
		wait_for_state([&] { return window.statusBar()->currentMessage() == QStringLiteral("This tab's file is unavailable. Choose another file or comparison."); }, "refused navigation press states why it took no step");
		expect(QApplication::focusWidget() == window.review_bar()->widgetForAction(actions[command]), "unavailable Review focuses originating visible control");
	}
	render(window, QStringLiteral("05-unavailable-exact-material"));

	// Once Review has returned to its exact pair, a source failure must not
	// trap the file arrows: the tree can still choose either adjacent file.
	for (const auto command : { 0U, 1U }) {
		window.files_drawer()->contents_view()->setCurrentIndex(window.files_drawer()->contents()->index_for_file(missingFile));
		wait_for_state([&] { const auto identity = access::epoch_refresh_identity(*application); return identity.SelectedFile == missingFile && identity.ActiveTab && identity.ActiveTab->View.File == missingFile && !identity.TabPending && !window.comparison_surface()->current_result(); }, "tree returns to unavailable file on exact older pair");
		expect(actions[command]->isEnabled() && actions[command]->statusTip() == (command == 0U ? QStringLiteral("Select the previous actionable file.") : QStringLiteral("Select the next actionable file.")), "adjacent file arrow is offered without a bound despite unavailable source");
		actions[command]->trigger();
		const auto adjacent = order[command == 0U ? 1U : 3U];
		wait_for_state([&] { const auto identity = access::epoch_refresh_identity(*application); return identity.SelectedFile == adjacent && identity.ActiveTab && identity.ActiveTab->View.File == adjacent && identity.AcceptedComparison == oldPair && shown(window, adjacent) && !identity.TabPending; }, "ordinary Review file arrow escapes unavailable source on the exact pair");
	}
	for (const auto command : { 0U, 1U }) {
		window.files_drawer()->contents_view()->setCurrentIndex(window.files_drawer()->contents()->index_for_file(missingFile));
		expect(access::epoch_refresh_identity(*application).SelectedFile == missingFile, "tree chooses unavailable file before its source terminal");
		actions[command]->trigger();
		const auto adjacent = order[command == 0U ? 1U : 3U];
		wait_for_state([&] { const auto identity = access::epoch_refresh_identity(*application); return identity.SelectedFile == adjacent && identity.ActiveTab && identity.ActiveTab->View.File == adjacent && identity.AcceptedComparison == oldPair && shown(window, adjacent) && !identity.TabPending; }, "source failure arriving after ordinary file press cannot discard the queued step");
	}
	for (const auto command : { 1U, 0U }) {
		window.files_drawer()->contents_view()->setCurrentIndex(window.files_drawer()->contents()->index_for_file(order[4]));
		expect(access::epoch_refresh_identity(*application).SelectedFile == order[4], "tree gesture chooses the file before queued tab reflection");
		actions[command]->trigger();
		const auto adjacent = order[command == 0U ? 3U : 5U];
		wait_for_state([&] { const auto identity = access::epoch_refresh_identity(*application); return identity.SelectedFile == adjacent && identity.ActiveTab && identity.ActiveTab->View.File == adjacent && identity.AcceptedComparison == oldPair && shown(window, adjacent) && !identity.TabPending; }, "file arrow pressed during tree load steps from the newly chosen file exactly once");
	}
	window.files_filter()->setText(QStringLiteral("renderer"));
	window.next_file_action()->trigger();
	wait_for_state([&] { return access::epoch_refresh_identity(*application).SelectedFile == order[4] && shown(window, order[4]) && !access::epoch_refresh_identity(*application).TabPending; }, "file navigation follows accepted order after filtering the tree");
	window.previous_file_action()->trigger();
	wait_for_state([&] { return access::epoch_refresh_identity(*application).SelectedFile == order[3] && shown(window, order[3]) && !access::epoch_refresh_identity(*application).TabPending; }, "previous file can reach an accepted file hidden by the tree filter");
	window.files_filter()->clear();
	const auto epochUpdates = controls->statistics().PublishedUpdates;
	controls->refresh_action()->trigger();
	wait_for_state([&] { return controls->statistics().PublishedUpdates > epochUpdates && controls->status() == core::epoch_status::ready && shown(window, order[3]) && !access::epoch_refresh_identity(*application).TabPending; }, "same-head epoch refresh restores the chosen file");
	window.next_file_action()->trigger();
	wait_for_state([&] { const auto identity = access::epoch_refresh_identity(*application); return identity.SelectedFile == order[4] && identity.AcceptedComparison == oldPair && shown(window, order[4]) && !identity.TabPending; }, "file navigation remains admitted after same-head refresh");
	render(window, QStringLiteral("06-file-navigation-recovery"));

	open(*application, order[4]);
	window.choose_modality(qt::review_modality::overview);
	wait_for_state([&] { return access::epoch_refresh_identity(*application).AcceptedComparison != oldPair; }, "replacement case begins in newer Overview");
	const auto originPath = window.document_tabs()->tabs().back().Path;
	window.next_file_action()->trigger();
	window.document_tabs()->tab_bar()->setCurrentIndex(0);
	wait_for_state([&] { return window.document_tabs()->tabs().front().Active && !access::epoch_refresh_identity(*application).TabPending; }, "tab replacement cancels old command");
	expect(window.document_tabs()->tabs().back().Path == originPath, "late command did not replace former active file");
	expect(window.comparison_surface()->selection() == siblingReading, "sibling tab restores its unchanged semantic reading position");

	// Other replacement gestures cancel before the old restoration completes.
	window.document_tabs()->tab_bar()->setCurrentIndex(1);
	wait_for_state([&] { return window.document_tabs()->tabs().back().Active && !access::epoch_refresh_identity(*application).TabPending; }, "older tab returns for cancellation courses");
	const auto beginDelayed = [&] {
		open(*application, order[4]);
		controls->right_selector()->setCurrentIndex(baseRow);
		wait_for_state([&] { return shown(window, order[4]) && !access::epoch_refresh_identity(*application).TabPending && access::epoch_refresh_identity(*application).AcceptedComparison == oldPair; }, "origin tab is reset to exact older pair before delayed command");
		auto menu = std::unique_ptr<QMenu>{ window.document_tabs()->make_tab_menu(sibling.Id, &window) };
		menu->findChild<QAction*>(QStringLiteral("documentTabMakeWindow"))->trigger();
		menu.reset();
		wait_for_state([&] { return access::tab_comparison_evidence(*application).Window != oldPair; }, "sibling restores newer window default without retargeting active tab");
		window.choose_modality(qt::review_modality::overview);
		wait_for_state([&] { return access::epoch_refresh_identity(*application).AcceptedComparison != oldPair; }, "cancellation begins on newer window pair");
		window.next_file_action()->trigger();
	};
	beginDelayed();
	window.files_drawer()->contents_view()->setCurrentIndex(window.files_drawer()->contents()->index_for_file(order[3]));
	wait_for_state([&] { return shown(window, order[3]) && !access::epoch_refresh_identity(*application).TabPending; }, "later explicit file gesture replaces retained step");
	settle();
	expect(shown(window, order[3]), "late material cannot overwrite later file choice");
	beginDelayed();
	std::cout << "comparison replacement offered=" << controls->whole_pr_action()->isEnabled() << " tabPending=" << access::epoch_refresh_identity(*application).TabPending << '\n'
			  << std::flush;
	controls->whole_pr_action()->trigger();
	wait_for_state([&] { return shown(window, order[4]) && !access::epoch_refresh_identity(*application).TabPending && access::epoch_refresh_identity(*application).AcceptedComparison != oldPair; }, "later comparison gesture rejects retained step");
	controls->right_selector()->setCurrentIndex(baseRow);
	wait_for_state([&] { return shown(window, order[4]) && !access::epoch_refresh_identity(*application).TabPending && access::epoch_refresh_identity(*application).AcceptedComparison == oldPair; }, "older pair reset after comparison cancellation");
	beginDelayed();
	window.choose_home(true);
	settle();
	expect(window.showing_home() && access::epoch_refresh_identity(*application).SelectedFile == order[4], "Home cancels pending navigation without changing retained file");
	window.choose_home(false);
	window.choose_modality(qt::review_modality::review);
	wait_for_state([&] { return shown(window, order[4]) && !access::epoch_refresh_identity(*application).TabPending; }, "return after Home retains origin file");

	// Real composer native arrow keys retain text/caret and do not change the
	// modality: [[BPR-1590]] the sheet opens over the surface it came from.
	const auto composedFrom = window.current_modality();
	window.compose_review_action()->trigger();
	auto* editor = window.review_submission_editor_view()->body_editor();
	wait_for_state([&] { return editor->isVisible() && !editor->isReadOnly(); }, "real summary composer visible");
	editor->setPlainText(QStringLiteral("unsent first paragraph\n\nsecond paragraph"));
	editor->setFocus();
	QApplication::processEvents();
	const auto body = editor->toPlainText();
	for (const auto key : { Qt::Key_Up, Qt::Key_Down }) {
		tests::window_system_key(window, key, Qt::AltModifier);
		expect(window.current_modality() == composedFrom && editor->toPlainText() == body, "editable multiline keys preserve native input and modality");
	}
	const auto composerTab = access::epoch_refresh_identity(*application).ActiveTab;
	window.next_file_action()->trigger();
	// Modality changes immediately. Finish this menu command's actual view
	// before reopening Compose and testing Home's unrelated shortcut below.
	wait_for_state([&] {
		const auto current = access::epoch_refresh_identity(*application);
		return window.current_modality() == qt::review_modality::review && shown(window, order[5])
			&& !current.TabPending && !current.ComparisonPending && composerTab && current.ActiveTab
			&& current.ActiveTab->Id == composerTab->Id && current.SelectedFile == order[5]
			&& current.ActiveTab->View.File == order[5]
			&& current.ActiveTab->View.Comparison == composerTab->View.Comparison;
	},
				   "menu navigation leaves composer and finishes the exact next-file view");
	// The sheet stays over the surface through the navigation, so Compose
	// review, a toggle, closes it and then brings it back.
	expect(window.review_sheet_open() && editor->isVisible() && window.compose_review_action()->isChecked(), "the composer stays open through menu navigation");
	window.compose_review_action()->trigger();
	wait_for_state([&] { return !editor->isVisible() && !window.review_sheet_open(); }, "Compose review closes the open composer");
	window.compose_review_action()->trigger();
	wait_for_state([&] { return editor->isVisible(); }, "composer returns");
	expect(editor->toPlainText() == body, "unsent review summary survives navigation round trip");

	window.choose_home(true);
	settle();
	const auto beforeHome = access::epoch_refresh_identity(*application).ActiveTab;
	tests::window_system_key(window, Qt::Key_Down, Qt::AltModifier);
	expect(window.showing_home() && access::epoch_refresh_identity(*application).ActiveTab == beforeHome, "Home shortcut retains existing behavior");
	application->begin_shutdown();
	wait_for_state([&] { return application->status().ShutdownComplete; }, "shutdown drains all commands");
	application.reset();
	expect(e2e::remove_course_root(temporary), "private root removed");
	std::cout << "REVIEW_NAVIGATION_ENTRY_OK qt=" << qVersion() << " platform=" << QApplication::platformName().toStdString() << " entry-matrix=" << (cancellationOnly ? "skipped" : "4x3x3") << " exact-tab=base/base\n";
}
