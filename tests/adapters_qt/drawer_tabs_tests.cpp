/// \file
/// \brief [[BPR-2458]]. The right drawer's tabs follow the document tab in
/// front (owner, 2026-12-01: "I think the drawer's tabs need to get swapped
/// out depending on which document tab is active."; "there should be only
/// tour when the tour document is active."). In the window: beside a file's
/// tab the drawer has its mode's tabs, beside a report only its chats,
/// beside the tour's tab only Tour; each context comes back as it was left
/// (the tab in front, the chat open, a draft half typed); a tab turned to
/// that the context does not hold is the code's and never shows beside the
/// document; a gesture for it brings a file's tab in front; and no swap
/// changes the drawer's width.
#include "../support/review_tour_fixture.hpp"
#include "bpr/application/document_tabs_projection.hpp"
#include "bpr/application/review_tour_projection.hpp"
#include "bpr/core/drawer_tabs.hpp"
#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/agent_report_view.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/item_side_chat.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/local_draft_workflow_area.hpp"
#include "bpr/qt/report_chats_drawer.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/tour_side_chat.hpp"
#include "bpr/qt/workbench_drawer.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QEventLoop>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QTabBar>
#include <QTimer>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace {
	using namespace bpr;
	using context = core::drawer_context;
	using tab     = core::drawer_tab;

	void expect(const bool aCondition, const std::string& aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	void settle()
	{
		for (int pass = 0; pass < 6; ++pass) {
			QApplication::processEvents();
		}
	}

	void wait(const int aMilliseconds)
	{
		auto loop = QEventLoop{ };
		QTimer::singleShot(aMilliseconds, &loop, &QEventLoop::quit);
		loop.exec();
		settle();
	}

	/// With BPR_DRAWER_TABS_RENDER set to a folder, the window is saved there
	/// as `aName`.png.
	void render(QWidget& aWidget, const QString& aName)
	{
		if (const auto root = qEnvironmentVariable("BPR_DRAWER_TABS_RENDER"); !root.isEmpty()) {
			static_cast<void>(aWidget.grab().save(root + QStringLiteral("/") + aName + QStringLiteral(".png")));
		}
	}

	void publish_drawer(qt::workbench_window& aWindow)
	{
		auto opened   = application::workbench_projection{ };
		auto commands = core::workbench_command_delta{ };
		for (std::size_t index = 0U; index < core::workbench_command_count; ++index) {
			commands.Commands[index] = { .Id = static_cast<core::workbench_command_id>(index), .Enabled = true, .DisabledReason = core::workbench_reason_code::none };
		}
		opened.Commands = commands;
		opened.Drawers  = core::workbench_drawer_delta{ .Files = core::workbench_drawer_state::expanded, .Conversations = core::workbench_drawer_state::expanded };
		opened.Layout   = application::workbench_layout_delta{ .FilesWidth = 260U, .ConversationsWidth = 340U };
		aWindow.publish(opened);
		settle();
	}

	/// A shown window in Review with an agent chosen.
	void open_review(qt::workbench_window& aWindow, const int aWidth)
	{
		aWindow.resize(aWidth, 900);
		aWindow.show();
		publish_drawer(aWindow);
		aWindow.choose_modality(qt::review_modality::review);
		settle();
		auto profile        = core::agent_profile{ };
		profile.Id          = core::claude_stream_json_profile_id;
		profile.DisplayName = "Claude Code";
		profile.Executable  = "/usr/bin/true";
		profile.Protocol    = core::agent_protocol::claude_stream_json;
		aWindow.agent_panel()->offer_profiles(std::vector{ profile });
		settle();
		auto* const selector = aWindow.agent_panel()->profile_selector();
		selector->setCurrentIndex(selector->findData(QVariant::fromValue<qulonglong>(profile.Id.value())));
		settle();
		aWindow.agent_tab()->refresh();
		QT_WARNING_PUSH
		QT_WARNING_DISABLE_DEPRECATED
		QApplication::setActiveWindow(&aWindow);
		QT_WARNING_POP
		settle();
	}

	constexpr auto report_tab = std::uint64_t{ 1U };
	constexpr auto file_tab   = std::uint64_t{ 2U };
	constexpr auto tour_tab   = std::uint64_t{ 3U };

	/// The window's document tabs, as a host would keep them: a file's tab,
	/// a report's and, once asked for, the tour's.
	struct strip
	{
		qt::workbench_window&                        Window;
		std::vector<application::document_tab_entry> Tabs;
		std::vector<std::uint64_t>                   Activated;

		void publish()
		{
			auto tabs = application::document_tabs_projection{ };
			tabs.Tabs = Tabs;
			Window.publish(tabs);
			settle();
		}

		void front(const std::uint64_t aTab)
		{
			for (auto& entry : Tabs) {
				entry.Active = entry.Id == core::document_tab_id{ aTab };
			}
			publish();
		}

		void take(const core::document_tab_intent& aIntent)
		{
			if (std::holds_alternative<core::open_tour_tab_intent>(aIntent)) {
				if (std::ranges::none_of(Tabs, &application::document_tab_entry::Tour)) {
					Tabs.push_back({ .Id = core::document_tab_id{ tour_tab }, .State = core::document_tab_view_state::ready, .Tour = true });
				}
				front(tour_tab);
			} else if (const auto* const activate = std::get_if<core::activate_tab_intent>(&aIntent); activate != nullptr) {
				Activated.push_back(activate->Tab.value());
				front(activate->Tab.value());
			}
		}
	};

	auto suggestion() -> core::follow_up_subject
	{
		auto subject  = core::follow_up_subject{ };
		subject.Kind  = core::follow_up_subject_kind::suggested_comment;
		subject.Key   = "finding:1:0";
		subject.Path  = "src/a.cpp";
		subject.First = 12U;
		subject.Last  = 13U;
		subject.Title = "Placeholder claim.";
		subject.Text  = "issue: placeholder suggested comment.";
		return subject;
	}

	/// The tray tabs that show, by their place in the row.
	auto shown_tabs(const QTabBar& aTabs) -> std::vector<int>
	{
		auto shown = std::vector<int>{ };
		for (auto index = 0; index < aTabs.count(); ++index) {
			if (aTabs.isTabVisible(index)) {
				shown.push_back(index);
			}
		}
		return shown;
	}

	auto held(const core::drawer_tabs& aTabs) -> std::vector<tab>
	{
		return { aTabs.tabs().begin(), aTabs.tabs().end() };
	}

	/// The author's window in Review: a file's tab, a report's tab and the
	/// tour's tab, each in front in turn and back again.
	void test_the_tabs_follow_the_document_in_front(const int aWidth, const QString& aName)
	{
		qt::workbench_window window;
		open_review(window, aWidth);
		const auto where = "at " + std::to_string(aWidth) + ": ";
		window.set_pull_request_author_case(core::author_case::open_pull_request);
		auto tabs = strip{ .Window = window };
		tabs.Tabs.push_back({ .Id = core::document_tab_id{ file_tab }, .State = core::document_tab_view_state::ready, .Active = true });
		window.set_document_tab_dispatch([&tabs](const core::document_tab_intent& aIntent) { tabs.take(aIntent); });
		tabs.publish();
		auto* const tray       = window.tray_tabs();
		auto* const drawer     = window.conversations_drawer();
		auto* const trayHeader = window.findChild<QWidget*>(QStringLiteral("workbenchTrayHeader"));
		auto* const authorHead = window.findChild<QWidget*>(QStringLiteral("workbenchAuthorHeader"));
		auto* const agent      = window.agent_tab();
		expect(trayHeader != nullptr && authorHead != nullptr, where + "the drawer has the tray's header and Author's");

		// A file's tab in front: Review's own tabs. The author with no tour
		// is invited, so Tour is one of them.
		expect(window.drawer_tabs().Context == context::code && held(window.drawer_tabs()) == (std::vector{ tab::comments, tab::tour, tab::agent }), where + "beside a file the core gives Review Comments, Tour and Agent");
		expect(shown_tabs(*tray) == (std::vector{ 0, 1, 2 }) && tray->accessibleTabName(0).startsWith(QStringLiteral("Comments")), where + "and the row shows the three");
		const auto width = drawer->width();
		tray->setCurrentIndex(2);
		settle();
		expect(agent->isVisibleTo(&window) && window.code_drawer_tab() == tab::agent, where + "the Agent tab is in front beside the file");
		agent->question_editor()->setPlainText(QStringLiteral("A question half typed"));
		render(window, aName + QStringLiteral("-file"));

		// The report in front: its chats and nothing else, in a tab named
		// for what it holds. The Agent tab is not beside the report.
		auto report     = qt::agent_report_document{ };
		report.Turn     = 1U;
		report.Title    = QStringLiteral("Review of #21");
		report.Markdown = QStringLiteral("# Review of #21\n\nPlaceholder summary.\n");
		window.open_report("turn:1", report);
		tabs.Tabs.push_back({ .Id = core::document_tab_id{ report_tab }, .State = core::document_tab_view_state::ready, .Report = "turn:1" });
		tabs.front(report_tab);
		expect(window.report_shown() && window.drawer_tabs().Context == context::report && held(window.drawer_tabs()) == std::vector{ tab::chats }, where + "beside the report the core gives the drawer its chats alone");
		expect(shown_tabs(*tray) == std::vector{ 0 } && tray->currentIndex() == 0 && tray->accessibleTabName(0) == QStringLiteral("Chats") && tray->tabText(0) == QStringLiteral("Chats"),
			   where + "the row shows one tab, Chats: \"" + tray->tabText(0).toStdString() + "\"");
		expect(window.report_chats()->isVisibleTo(&window) && window.conversation_panel()->beside_report() && !agent->isVisibleTo(&window) && trayHeader->isVisibleTo(&window),
			   where + "the report's chats are the drawer's page and the Agent tab is not beside the report");
		expect(drawer->width() == width, where + "the swap leaves the drawer its width: " + std::to_string(drawer->width()) + " of " + std::to_string(width));
		render(window, aName + QStringLiteral("-report"));

		// A tab turned to by its place in the row, beside a document that
		// does not hold it, never shows there: it is the code's.
		tray->setCurrentIndex(1);
		settle();
		expect(tray->currentIndex() == 0 && shown_tabs(*tray) == std::vector{ 0 } && window.report_chats()->isVisibleTo(&window) && window.report_shown() && window.code_drawer_tab() == tab::tour,
			   where + "Tour turned to beside the report stays out of its drawer and is remembered for the code");
		tray->setCurrentIndex(2);
		settle();
		expect(tray->currentIndex() == 0 && !agent->isVisibleTo(&window) && window.report_shown() && window.code_drawer_tab() == tab::agent && tabs.Activated.empty(),
			   where + "so does Agent; nothing but a gesture leaves the report");

		// The report's chat, with words half typed in it.
		auto* const item = window.item_side_chat();
		item->present(core::open_follow_up(suggestion()), QStringLiteral("Fixture agent"), { });
		expect(window.open_item_side_chat(), where + "the report's finding's chat opens");
		wait(50);
		expect(item->in_drawer() && item->isVisibleTo(&window) && window.report_chats()->page() == core::report_chats_page::chat && tray->currentIndex() == 0, where + "the finding's chat is the report's drawer's page");
		item->composer()->setPlainText(QStringLiteral("A follow-up half typed"));
		expect(drawer->width() == width, where + "a chat opened leaves the drawer its width");
		render(window, aName + QStringLiteral("-report-chat"));

		// Author with the report still in front: the report's drawer, as in
		// Review, in the tray's header. Author's own left drawer may squeeze
		// a narrow window's drawers, so the swaps in Author are held to the
		// width the drawer has there.
		window.choose_modality(qt::review_modality::author);
		settle();
		expect(window.current_modality() == qt::review_modality::author && window.drawer_tabs().Context == context::report && shown_tabs(*tray) == std::vector{ 0 } && tray->tabText(0) == QStringLiteral("Chats")
				   && trayHeader->isVisibleTo(&window) && !authorHead->isVisibleTo(&window),
			   where + "in Author the report in front has its chats alone, in the tray's header");
		expect(item->isVisibleTo(&window) && item->in_drawer() && window.report_chats()->page() == core::report_chats_page::chat, where + "and its chat open as it was");
		const auto authorWidth = drawer->width();

		// The tour's tab in front: Tour alone, holding the tour's chats. The
		// entry point puts the window in Author, whose own header steps
		// aside for the document's one tab.
		window.open_tour_tab();
		settle();
		expect(window.tour_tab_shown() && window.current_modality() == qt::review_modality::author, where + "Prepare review tour brings the tour's tab in front, in Author");
		expect(window.drawer_tabs().Context == context::tour && held(window.drawer_tabs()) == std::vector{ tab::tour }, where + "beside the tour's tab the core gives the drawer Tour alone");
		expect(shown_tabs(*tray) == std::vector{ 1 } && tray->currentIndex() == 1 && tray->tabText(1) == QStringLiteral("Tour") && trayHeader->isVisibleTo(&window) && !authorHead->isVisibleTo(&window),
			   where + "the row shows one tab, Tour, in the tray's header: Author's Workflow and Agent are not beside the tour");
		expect(window.tour_drawer_content() == core::tour_drawer_content::chats && window.tour_chats()->isVisibleTo(&window) && window.tour_chats()->page() == core::report_chats_page::empty && !item->isVisibleTo(&window)
				   && !window.report_chats()->isVisibleTo(&window) && !agent->isVisibleTo(&window),
			   where + "Tour holds the tour's chats; the report's chat and the Agent are not beside it");
		expect(drawer->width() == authorWidth, where + "the swap to the tour leaves the drawer its width: " + std::to_string(drawer->width()) + " of " + std::to_string(authorWidth));
		render(window, aName + QStringLiteral("-tour"));
		auto* const chat = window.tour_editor()->side_chat();
		chat->open(core::tour_thread{ });
		wait(50);
		expect(chat->isVisibleTo(&window) && chat->column_open() && window.tour_chats()->page() == core::report_chats_page::chat && tray->currentIndex() == 1, where + "the whole tour's chat is Tour's page");
		chat->composer()->setPlainText(QStringLiteral("A tour question half typed"));
		expect(drawer->width() == authorWidth, where + "the tour's chat leaves the drawer its width");
		render(window, aName + QStringLiteral("-tour-chat"));
		tray->setCurrentIndex(0);
		settle();
		expect(tray->currentIndex() == 1 && shown_tabs(*tray) == std::vector{ 1 } && window.tour_tab_shown() && chat->isVisibleTo(&window), where + "Comments turned to beside the tour stays out of its drawer");
		window.request_drawer_tab(tab::agent, core::drawer_tab_ask::turn);
		settle();
		expect(tray->currentIndex() == 1 && window.tour_tab_shown() && window.code_drawer_tab() == tab::agent, where + "Agent asked for on its own account is remembered and the tour stays in front");

		// Back to the report: its chat is open as it was left, with its words.
		tabs.front(report_tab);
		expect(window.report_shown() && !window.tour_tab_shown() && window.drawer_tabs().Context == context::report && shown_tabs(*tray) == std::vector{ 0 } && tray->currentIndex() == 0,
			   where + "the report in front again has its one tab");
		expect(item->isVisibleTo(&window) && window.report_chats()->page() == core::report_chats_page::chat && item->composer()->toPlainText() == QStringLiteral("A follow-up half typed"),
			   where + "with its chat open and the words half typed in it");
		expect(!chat->isVisibleTo(&window) && !chat->column_open() && !window.tour_chats()->isVisibleTo(&window), where + "and nothing of the tour's beside it");
		expect(drawer->width() == authorWidth, where + "back at the report the drawer has its width");

		// Back to the tour's tab: its chat is open again, with its words.
		tabs.front(tour_tab);
		expect(window.tour_tab_shown() && window.drawer_tabs().Context == context::tour && shown_tabs(*tray) == std::vector{ 1 } && tray->currentIndex() == 1, where + "the tour's tab in front again has its one tab");
		expect(chat->isVisibleTo(&window) && chat->column_open() && chat->discussed() == std::optional{ core::tour_thread{ } } && window.tour_chats()->page() == core::report_chats_page::chat
				   && chat->composer()->toPlainText() == QStringLiteral("A tour question half typed"),
			   where + "with the whole tour's chat open as it was left and the words half typed in it");
		expect(drawer->width() == authorWidth, where + "back at the tour the drawer has its width");

		// The file in front again, in Author: Author's own header, on the
		// tab remembered for the code; then Review, on the Agent tab it was
		// left on, with the question half typed.
		tabs.front(file_tab);
		expect(!window.tour_tab_shown() && !window.report_shown() && window.drawer_tabs().Context == context::code && held(window.drawer_tabs()) == (std::vector{ tab::workflow, tab::agent }),
			   where + "beside the file Author has Workflow and Agent ([[BPR-2653]]: no Tour tab)");
		expect(authorHead->isVisibleTo(&window) && !trayHeader->isVisibleTo(&window) && window.author_tabs()->currentIndex() == 1 && agent->isVisibleTo(&window),
			   where + "in Author's own header, on the Agent tab that was asked for while the tour was in front: tab " + std::to_string(window.author_tabs()->currentIndex()));
		expect(drawer->width() == authorWidth, where + "back at the file the drawer has its width: " + std::to_string(drawer->width()) + " of " + std::to_string(authorWidth));
		window.choose_modality(qt::review_modality::review);
		settle();
		expect(window.drawer_tabs().Context == context::code && trayHeader->isVisibleTo(&window) && !authorHead->isVisibleTo(&window) && shown_tabs(*tray) == (std::vector{ 0, 1, 2 }) && tray->currentIndex() == 2,
			   where + "Review beside the file is back on the Agent tab it was left on: tab " + std::to_string(tray->currentIndex()));
		expect(agent->isVisibleTo(&window) && agent->question_editor()->toPlainText() == QStringLiteral("A question half typed") && tray->accessibleTabName(0).startsWith(QStringLiteral("Comments")),
			   where + "with the question half typed, and the first tab is Comments again");
		expect(drawer->width() == authorWidth, where + "and the drawer its width: " + std::to_string(drawer->width()) + " of " + std::to_string(authorWidth));

		// A gesture for a tab the document's drawer does not hold brings a
		// file's tab in front, with that tab beside it.
		tray->setCurrentIndex(0);
		settle();
		tabs.front(report_tab);
		expect(window.report_shown() && shown_tabs(*tray) == std::vector{ 0 } && window.code_drawer_tab() == tab::comments, where + "the report in front, the code left on Comments");
		window.open_agent_action()->trigger();
		settle();
		expect(tabs.Activated == std::vector{ file_tab } && !window.report_shown() && window.drawer_tabs().Context == context::code && tray->currentIndex() == 2 && agent->isVisibleTo(&window),
			   where + "Open Agent beside the report brings the file's tab in front with the Agent beside it");
		window.hide();
	}

	/// A reviewer who did not open the pull request. With no tour to follow
	/// there is no Tour tab beside the code; a tour its author published
	/// gives the drawer the follower, with nothing of the writer's; and
	/// beside a report the drawer has the report's chats alone either way.
	void test_a_reviewer(const int aWidth)
	{
		qt::workbench_window window;
		open_review(window, aWidth);
		const auto where = "a reviewer at " + std::to_string(aWidth) + ": ";
		auto       tabs  = strip{ .Window = window };
		tabs.Tabs.push_back({ .Id = core::document_tab_id{ file_tab }, .State = core::document_tab_view_state::ready, .Active = true });
		window.set_document_tab_dispatch([&tabs](const core::document_tab_intent& aIntent) { tabs.take(aIntent); });
		tabs.publish();
		auto* const tray   = window.tray_tabs();
		auto* const editor = window.tour_editor();
		editor->set_dispatch([](core::tour_command) { }, [](qt::tour_editor_action) { });
		// The pull request read, with no tour on it.
		editor->present({ .Draft = std::make_shared<const core::review_tour>(core::review_tour{ }) });
		settle();
		expect(window.tour_drawer_content() == core::tour_drawer_content::nothing && held(window.drawer_tabs()) == (std::vector{ tab::comments, tab::agent }) && shown_tabs(*tray) == (std::vector{ 0, 2 }),
			   where + "with no tour to follow there is no Tour tab beside a file");
		auto report     = qt::agent_report_document{ };
		report.Turn     = 1U;
		report.Title    = QStringLiteral("Review of #21");
		report.Markdown = QStringLiteral("# Review of #21\n\nPlaceholder summary.\n");
		window.open_report("turn:1", report);
		tabs.Tabs.push_back({ .Id = core::document_tab_id{ report_tab }, .State = core::document_tab_view_state::ready, .Report = "turn:1" });
		tabs.front(report_tab);
		expect(window.drawer_tabs().Context == context::report && shown_tabs(*tray) == std::vector{ 0 } && tray->tabText(0) == QStringLiteral("Chats"), where + "beside the report, its chats alone");
		// Discuss shows no document tab: the drawer behind it is the code's.
		window.choose_modality(qt::review_modality::discuss);
		settle();
		expect(window.drawer_tabs().Context == context::code && !window.conversation_panel()->beside_report(), where + "Discuss keeps the pull request's comments whatever tab is active");
		window.choose_modality(qt::review_modality::review);
		settle();
		expect(window.drawer_tabs().Context == context::report && window.conversation_panel()->beside_report() && shown_tabs(*tray) == std::vector{ 0 }, where + "and Review beside the report is the report's again");
		tabs.front(file_tab);
		expect(window.drawer_tabs().Context == context::code && shown_tabs(*tray) == (std::vector{ 0, 2 }) && tray->currentIndex() == 0 && !window.conversation_panel()->beside_report(),
			   where + "the file in front again has Comments and Agent, on Comments");

		// The pull request's author published a tour: the reviewer follows
		// it in the drawer's Tour tab, beside the code.
		auto published     = tests::review_tour_fixture();
		published.Remote   = core::tour_remote_binding{ .Entity = "IC_root", .Actor = "someone-else", .Own = false };
		published.ReadOnly = true;
		editor->present({ .Draft = std::make_shared<const core::review_tour>(published) });
		settle();
		expect(window.tour_drawer_content() == core::tour_drawer_content::follower && held(window.drawer_tabs()) == (std::vector{ tab::comments, tab::tour, tab::agent }) && shown_tabs(*tray) == (std::vector{ 0, 1, 2 }),
			   where + "a published tour gives the drawer its Tour tab, to follow");
		tray->setCurrentIndex(1);
		settle();
		expect(editor->isVisibleTo(&window) && editor->mode() == qt::tour_editor_mode::route && editor->next_button()->isVisibleTo(&window) && !editor->edit_tour_button()->isVisibleTo(&window)
				   && !editor->accept_button()->isVisibleTo(&window) && !window.tour_writing_offered(),
			   where + "the follower has the next stop and nothing of the writer's: no Edit tour, no Accept");
		render(window, QStringLiteral("reviewer-follower"));
		// [[BPR-1222]]. The author can import their own published bytes after
		// closure. Owning the post does not reopen the pull request.
		published.Remote->Own = true;
		published.ReadOnly    = false;
		editor->present({ .Draft = std::make_shared<const core::review_tour>(published) });
		settle();
		expect(!editor->writing_offered() && editor->isVisibleTo(&window) && !editor->edit_tour_button()->isVisibleTo(&window) && !editor->accept_button()->isVisibleTo(&window),
			   where + "on a closed pull request the author also follows without Edit tour or Accept");
		// The report in front: its chats alone, and no tour; the file again:
		// the follower, as it was left.
		tabs.front(report_tab);
		expect(window.drawer_tabs().Context == context::report && shown_tabs(*tray) == std::vector{ 0 } && !editor->isVisibleTo(&window) && window.report_chats()->isVisibleTo(&window), where + "beside the report the reviewer has its chats alone");
		tabs.front(file_tab);
		expect(window.drawer_tabs().Context == context::code && shown_tabs(*tray) == (std::vector{ 0, 1, 2 }) && tray->currentIndex() == 1 && editor->isVisibleTo(&window) && editor->mode() == qt::tour_editor_mode::route,
			   where + "and the file in front again has the follower it was left on");
		// No entry point of tour writing exists for a reviewer, so no tour's
		// tab can come in front.
		window.open_tour_tab();
		settle();
		expect(!window.tour_tab_shown() && window.drawer_tabs().Context == context::code, where + "Prepare review tour does nothing for a reviewer");
		window.hide();
	}

	/// Author's own header keeps its own tab: Workflow as it opens, or the
	/// tab it was left on, when the tour's tab gives the file back.
	void test_author_comes_back_as_it_was_left(const int aWidth)
	{
		qt::workbench_window window;
		open_review(window, aWidth);
		const auto where = "Author at " + std::to_string(aWidth) + ": ";
		window.set_pull_request_author_case(core::author_case::open_pull_request);
		auto tabs = strip{ .Window = window };
		tabs.Tabs.push_back({ .Id = core::document_tab_id{ file_tab }, .State = core::document_tab_view_state::ready, .Active = true });
		window.set_document_tab_dispatch([&tabs](const core::document_tab_intent& aIntent) { tabs.take(aIntent); });
		tabs.publish();
		window.choose_modality(qt::review_modality::author);
		settle();
		auto* const tray       = window.tray_tabs();
		auto* const author     = window.author_tabs();
		auto* const trayHeader = window.findChild<QWidget*>(QStringLiteral("workbenchTrayHeader"));
		auto* const authorHead = window.findChild<QWidget*>(QStringLiteral("workbenchAuthorHeader"));
		auto* const workflow   = window.findChild<QWidget*>(QStringLiteral("workbenchAuthorWorkflow"));
		expect(author != nullptr && authorHead->isVisibleTo(&window) && !trayHeader->isVisibleTo(&window) && author->currentIndex() == 0 && workflow != nullptr && workflow->isVisibleTo(&window),
			   where + "beside a file Author opens on Workflow, in its own header");
		// [[BPR-2653]]. The owner, 2026-12-16: "I'm not sure that the tour
		// drawer tab or feedback drawer tab justify their existence anymore.
		// Both could just be opened from a button in workflow I think."
		expect(held(window.drawer_tabs()) == (std::vector{ tab::workflow, tab::agent }), where + "with Workflow and Agent");
		const auto names = [author] {
			auto all = QStringList{ };
			for (auto index = 0; index < author->count(); ++index) {
				all << author->tabText(index);
			}
			return all;
		};
		expect(names() == (QStringList{ QStringLiteral("Workflow"), QStringLiteral("Agent") }), where + "Author's row has no Tour and no Feedback tab: " + names().join(QStringLiteral(", ")).toStdString());
		// The tray's Tour tab is asked for behind Author's row (a restored
		// window, a tour that arrives): nothing turns, and Workflow stays.
		window.request_drawer_tab(tab::tour, core::drawer_tab_ask::turn);
		settle();
		expect(author->currentIndex() == 0 && workflow->isVisibleTo(&window) && !window.tour_editor()->isVisibleTo(&window) && window.code_drawer_tab() == tab::tour,
			   where + "Tour asked for in Author is remembered for Review and Workflow stays in front");
		window.request_drawer_tab(tab::tour, core::drawer_tab_ask::gesture);
		settle();
		expect(author->currentIndex() == 0 && workflow->isVisibleTo(&window) && window.current_modality() == qt::review_modality::author, where + "also by a gesture: the drawer has no Tour tab to turn to");
		tray->setCurrentIndex(1);
		settle();
		expect(author->currentIndex() == 0 && workflow->isVisibleTo(&window) && !window.tour_editor()->isVisibleTo(&window) && !trayHeader->isVisibleTo(&window),
			   where + "and the tray's own Tour tab, turned to behind Author's row, does not take Workflow's place");
		// The Review tour row is the way to the tour's tab.
		auto* const prepare = window.local_draft()->workflow()->control(QStringLiteral("authorReviewTour"));
		expect(prepare != nullptr && prepare->isVisibleTo(&window) && prepare->text() == QStringLiteral("Prepare tour"), where + "Workflow's Review tour row offers Prepare tour");
		const auto width = window.conversations_drawer()->width();
		prepare->click();
		settle();
		expect(window.tour_tab_shown() && window.current_modality() == qt::review_modality::author && window.drawer_tabs().Context == context::tour, where + "which brings the tour's tab in front, in Author");
		tabs.front(file_tab);
		expect(!window.tour_tab_shown() && author->currentIndex() == 0 && workflow->isVisibleTo(&window), where + "and the file in front again is on Workflow");

		window.open_tour_tab();
		settle();
		expect(window.tour_tab_shown() && window.drawer_tabs().Context == context::tour && shown_tabs(*tray) == std::vector{ 1 } && trayHeader->isVisibleTo(&window) && !authorHead->isVisibleTo(&window)
				   && !workflow->isVisibleTo(&window) && window.tour_chats()->isVisibleTo(&window),
			   where + "beside the tour's tab the drawer has Tour alone, holding the tour's chats");
		expect(author->currentIndex() == 0, where + "and Author's own row is left on Workflow behind it");
		expect(window.conversations_drawer()->width() == width, where + "the swap leaves the drawer its width: " + std::to_string(window.conversations_drawer()->width()) + " of " + std::to_string(width));

		tabs.front(file_tab);
		expect(window.drawer_tabs().Context == context::code && authorHead->isVisibleTo(&window) && !trayHeader->isVisibleTo(&window) && author->currentIndex() == 0 && workflow->isVisibleTo(&window)
				   && !window.tour_chats()->isVisibleTo(&window),
			   where + "the file in front again is on Workflow, as it was left");
		expect(window.conversations_drawer()->width() == width, where + "and the drawer its width");

		// Left on Agent, it comes back on Agent.
		author->setCurrentIndex(1);
		settle();
		expect(window.agent_tab()->isVisibleTo(&window), where + "Author's Agent tab is in front");
		tabs.front(tour_tab);
		expect(window.drawer_tabs().Context == context::tour && shown_tabs(*tray) == std::vector{ 1 } && !window.agent_tab()->isVisibleTo(&window) && window.tour_chats()->isVisibleTo(&window), where + "the tour's tab has Tour alone again");
		tabs.front(file_tab);
		expect(authorHead->isVisibleTo(&window) && author->currentIndex() == 1 && window.agent_tab()->isVisibleTo(&window), where + "and the file comes back on the Agent tab");
		// [[BPR-2653]]. "in author that is, in review tour tab is still
		// fine": the author's Review keeps Comments, Tour and Agent, and the
		// Tour tab there holds the author's view of the tour. Author is left
		// on Workflow: its Agent tab is the tray's own, and would be Review's.
		author->setCurrentIndex(0);
		settle();
		window.choose_modality(qt::review_modality::review);
		settle();
		expect(window.current_modality() == qt::review_modality::review && held(window.drawer_tabs()) == (std::vector{ tab::comments, tab::tour, tab::agent }) && shown_tabs(*tray) == (std::vector{ 0, 1, 2 })
				   && tray->tabText(1) == QStringLiteral("Tour") && trayHeader->isVisibleTo(&window) && !authorHead->isVisibleTo(&window),
			   where + "the author's Review keeps its Tour tab");
		tray->setCurrentIndex(1);
		settle();
		expect(tray->currentIndex() == 1 && window.tour_drawer_content() != core::tour_drawer_content::nothing && window.tour_drawer_content() != core::tour_drawer_content::chats,
			   where + "which turns to the author's own view of the tour: " + std::string{ core::stable_name(window.tour_drawer_content()) });
		window.choose_modality(qt::review_modality::author);
		settle();
		// The tour's tab is Author's and comes back with it ([[BPR-2644]]);
		// Author's own row is the code's.
		tabs.front(file_tab);
		// Review was left on its Tour tab, which Author's row has not: no
		// page of the tray's shows through, and the row is on a tab of its own.
		expect(held(window.drawer_tabs()) == (std::vector{ tab::workflow, tab::agent }) && authorHead->isVisibleTo(&window) && !trayHeader->isVisibleTo(&window) && author->count() == 2
				   && author->currentIndex() == 0 && workflow->isVisibleTo(&window) && !window.tour_editor()->isVisibleTo(&window) && !window.tour_invitation()->isVisibleTo(&window),
			   where + "and Author beside the file is back on its own two tabs, with nothing of Review's Tour tab: tab " + std::to_string(author->currentIndex())
				   + (authorHead->isVisibleTo(&window) ? ", its header" : ", the tray's header"));
		window.choose_modality(qt::review_modality::review);
		settle();
		expect(tray->currentIndex() == 1 && shown_tabs(*tray) == (std::vector{ 0, 1, 2 }), where + "and Review comes back on the Tour tab it was left on: tab " + std::to_string(tray->currentIndex()));
		// A tour is followed in Review. From Author, Start tour, a tour's
		// link and Open in tour go there; a place the tour's own surface asks
		// for keeps Author, with no follower beside the code it opens.
		tray->setCurrentIndex(0);
		settle();
		window.choose_modality(qt::review_modality::author);
		settle();
		tabs.front(file_tab);
		window.follow_tour(true);
		settle();
		expect(window.current_modality() == qt::review_modality::author && authorHead->isVisibleTo(&window) && author->currentIndex() == 0 && workflow->isVisibleTo(&window) && !window.tour_editor()->isVisibleTo(&window),
			   where + "a stop's place asked for by the tour's own surface keeps Author, on Workflow");
		window.follow_tour();
		settle();
		expect(window.current_modality() == qt::review_modality::review && trayHeader->isVisibleTo(&window) && !authorHead->isVisibleTo(&window) && tray->currentIndex() == 1
				   && held(window.drawer_tabs()) == (std::vector{ tab::comments, tab::tour, tab::agent }),
			   where + "a tour followed from Author is followed in Review, on its Tour tab: tab " + std::to_string(tray->currentIndex()));
		window.hide();
	}

	/// [[BPR-2475]] (owner, 2026-12-02: "When we're in a review report and I
	/// click draft comment, it seems to do something with the drawer like
	/// it's scrolling a conversation [...] that conversation has nothing to do
	/// with the comment I just drafted"). Draft comment on a report makes its
	/// draft behind the report ([[BPR-2258]]): the host makes the finding's
	/// file the active tab under a held report and then the report again.
	/// Beside the held report its drawer stays as the reader left it: the
	/// finding's chat open there stays open, at every moment, and after.
	void test_a_held_report_keeps_its_drawer(const int aWidth)
	{
		qt::workbench_window window;
		open_review(window, aWidth);
		const auto where = "at " + std::to_string(aWidth) + ": ";
		auto       tabs  = strip{ .Window = window };
		tabs.Tabs.push_back({ .Id = core::document_tab_id{ file_tab }, .State = core::document_tab_view_state::ready, .Active = true });
		window.set_document_tab_dispatch([&tabs](const core::document_tab_intent& aIntent) { tabs.take(aIntent); });
		tabs.publish();
		auto report     = qt::agent_report_document{ };
		report.Turn     = 1U;
		report.Title    = QStringLiteral("Review of #21");
		report.Markdown = QStringLiteral("# Review of #21\n\nPlaceholder summary.\n");
		window.open_report("turn:1", report);
		tabs.Tabs.push_back({ .Id = core::document_tab_id{ report_tab }, .State = core::document_tab_view_state::ready, .Report = "turn:1" });
		tabs.front(report_tab);
		auto* const item = window.item_side_chat();
		item->present(core::open_follow_up(suggestion()), QStringLiteral("Fixture agent"), { });
		expect(window.open_item_side_chat(), where + "the report's finding's chat opens");
		wait(50);
		auto* const chats = window.report_chats();
		const auto  still = [&] { return window.report_shown() && item->in_drawer() && item->isVisibleTo(&window) && chats->page() == core::report_chats_page::chat && window.tray_tabs()->tabText(window.tray_tabs()->currentIndex()) == QStringLiteral("Chats"); };
		expect(still(), where + "the finding's chat is open beside the report");

		// Draft comment: the report held, a new tab for the finding's file
		// active under it, then the report again and the new tab closed.
		window.hold_report(true);
		constexpr auto behind = std::uint64_t{ 4U };
		tabs.Tabs.push_back({ .Id = core::document_tab_id{ behind }, .State = core::document_tab_view_state::ready });
		tabs.front(behind);
		expect(still(), where + "with the finding's file active under the held report, its chat stays open beside it; the drawer shows the " + std::string{ chats->page() == core::report_chats_page::chat ? "chat page" : "list of chats" } + ", the chat " + (item->isVisibleTo(&window) ? "shown" : "hidden"));
		tabs.front(report_tab);
		std::erase_if(tabs.Tabs, [](const application::document_tab_entry& aTab) { return aTab.Id == core::document_tab_id{ behind }; });
		tabs.publish();
		expect(still(), where + "the report active again, still held: its chat is open");
		window.hold_report(false);
		settle();
		expect(still(), where + "released: the finding's chat is open beside the report as it was");

		// The chat still belongs to the report's tab: it goes with it.
		tabs.front(file_tab);
		expect(!item->isVisibleTo(&window), where + "the file's tab in front: the report's chat is not beside it");
		tabs.front(report_tab);
		expect(still(), where + "the report in front again: its chat is open");
		window.hide();
	}
} // namespace

auto main(int argc, char** argv) -> int
{
	qputenv("QT_QPA_PLATFORM", qEnvironmentVariableIsSet("QT_QPA_PLATFORM") ? qgetenv("QT_QPA_PLATFORM") : QByteArray{ "offscreen" });
	QApplication application{ argc, argv };
	// Two windows with room for every drawer at the width it was given:
	// in a window too narrow for that the tour's document, whose page is
	// wider at its narrowest than the code's, squeezes the drawers beside it
	// whatever tabs they have (RFC-BPR-0133; the composed course judges that
	// window).
	test_the_tabs_follow_the_document_in_front(1280, QStringLiteral("narrow"));
	test_the_tabs_follow_the_document_in_front(1680, QStringLiteral("wide"));
	test_a_reviewer(1000);
	test_author_comes_back_as_it_was_left(1280);
	test_a_held_report_keeps_its_drawer(1280);
	std::cout << "drawer-tabs-tests:pass\n";
	return EXIT_SUCCESS;
}
