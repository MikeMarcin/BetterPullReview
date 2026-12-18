/// \file
/// \brief Expand and Restore of a chat with an agent (owner: "Add expand /
/// restore (or whatever language is common) to side chats and agent tabs. Let
/// it take up all horizontal space up to the left drawers area"). In the
/// window: the Agent tab and the Tour tab's chat widen the right drawer over
/// the code up to the drawers on the left, the item's chat covers the
/// document column beside it; the drawers on the left keep their widths; the
/// header row keeps its width while the body is held to a readable measure;
/// Restore, Command-Shift-M and Escape put the splitter back exactly; a chat
/// that leaves view is restored; no drag while expanded becomes the drawer's
/// width; View's item follows; one chat at a time.
#include "../support/window_system_keys.hpp"
#include "bpr/application/document_tabs_projection.hpp"
#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/agent_report_view.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/chat_header_view.hpp"
#include "bpr/qt/item_side_chat.hpp"
#include "bpr/qt/quiet_tool_button.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/tour_side_chat.hpp"
#include "bpr/qt/workbench_drawer.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QEventLoop>
#include <QLayout>
#include <QPlainTextEdit>
#include <QShortcut>
#include <QSplitter>
#include <QSplitterHandle>
#include <QTabBar>
#include <QTimer>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;
	using offer = core::chat_expansion_offer;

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

	[[nodiscard]] auto words(const QList<int>& aSizes) -> std::string
	{
		auto out = std::ostringstream{ };
		for (const auto size : aSizes) {
			out << size << ' ';
		}
		return out.str();
	}

	/// With BPR_CHAT_EXPANSION_RENDER set to a folder, the window is saved
	/// there as `aName`.png.
	void render(QWidget& aWidget, const QString& aName)
	{
		if (const auto root = qEnvironmentVariable("BPR_CHAT_EXPANSION_RENDER"); !root.isEmpty()) {
			static_cast<void>(aWidget.grab().save(root + QStringLiteral("/") + aName + QStringLiteral(".png")));
		}
	}

	void make_active(qt::workbench_window& aWindow)
	{
		QT_WARNING_PUSH
		QT_WARNING_DISABLE_DEPRECATED
		QApplication::setActiveWindow(&aWindow);
		QT_WARNING_POP
		settle();
	}

	/// A key as the window system reports it, through the shortcut map and
	/// the focus; answers true so a check can read it in line.
	auto press(qt::workbench_window& aWindow, const int aKey, const Qt::KeyboardModifiers aModifiers) -> bool
	{
		tests::window_system_key(aWindow, aKey, aModifiers);
		settle();
		return true;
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

	/// A shown window in review, its Agent tab in front with an agent chosen.
	void open_review(qt::workbench_window& aWindow, const int aWidth)
	{
		aWindow.resize(aWidth, 900);
		aWindow.show();
		publish_drawer(aWindow);
		aWindow.choose_modality(qt::review_modality::review);
		settle();
		aWindow.tray_tabs()->setCurrentIndex(2);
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
		make_active(aWindow);
	}

	void publish_tabs(qt::workbench_window& aWindow, const std::vector<std::uint64_t>& aFiles, const std::uint64_t aActive)
	{
		auto tabs = application::document_tabs_projection{ };
		{
			auto entry   = application::document_tab_entry{ };
			entry.Id     = core::document_tab_id{ 1U };
			entry.Report = "turn:1";
			entry.Active = aActive == 1U;
			tabs.Tabs.push_back(entry);
		}
		for (const auto file : aFiles) {
			auto entry   = application::document_tab_entry{ };
			entry.Id     = core::document_tab_id{ file };
			entry.Active = aActive == file;
			tabs.Tabs.push_back(entry);
		}
		aWindow.publish(tabs);
		settle();
	}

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

	auto left_edge(const QWidget& aWidget, const QWidget& aWindow) -> int { return aWidget.mapTo(&aWindow, QPoint{ 0, 0 }).x(); }
	auto right_edge(const QWidget& aWidget, const QWidget& aWindow) -> int { return left_edge(aWidget, aWindow) + aWidget.width(); }

	/// The chat's body margins: wider than the column's own while expanded
	/// and the column is wider than the measure, its own otherwise.
	auto body_side(const QWidget& aBody) -> int { return aBody.layout()->contentsMargins().left(); }

	/// The drawer's chat covers the centre up to the drawers on the left,
	/// which keep their widths.
	void expect_drawer_covers(qt::workbench_window& aWindow, const QList<int>& aBefore, const std::string& aWhere)
	{
		auto* const splitter = aWindow.central_splitter();
		auto* const drawer   = aWindow.conversations_drawer();
		auto* const files    = aWindow.files_drawer();
		const auto  sizes    = splitter->sizes();
		expect(!splitter->widget(2)->isVisible(), aWhere + ": the code is covered");
		expect(sizes.at(0) == aBefore.at(0) && sizes.at(1) == aBefore.at(1), aWhere + ": the drawers on the left keep their widths: " + words(aBefore) + "-> " + words(sizes));
		expect(left_edge(*drawer, aWindow) - right_edge(*files, aWindow) <= splitter->handleWidth(), aWhere + ": the chat starts where the drawers on the left end: " + std::to_string(left_edge(*drawer, aWindow)) + " after " + std::to_string(right_edge(*files, aWindow)));
		expect(right_edge(*drawer, aWindow) == right_edge(*splitter, aWindow), aWhere + ": and reaches the window's right edge");
	}

	void test_the_agent_tab(const int aWidth, const QString& aName)
	{
		qt::workbench_window window;
		open_review(window, aWidth);
		auto* const tab      = window.agent_tab();
		auto* const header   = tab->header();
		auto* const tool     = header->expand_tool();
		auto* const splitter = window.central_splitter();
		auto* const body     = tab->findChild<QWidget*>(QStringLiteral("agentChatBody"));
		const auto  where    = "Agent tab at " + std::to_string(aWidth);
		expect(body != nullptr && tool != nullptr && tool->isVisible() && tab->expansion() == offer::expand, where + ": the header offers Expand");
		expect(tool->accessibleName() == QStringLiteral("Expand the chat") && tool->toolTip().startsWith(QStringLiteral("Expand the chat over the code")), where + ": named Expand, its key in its tooltip");
		expect(!tool->icon().isNull() && tool->objectName() == QStringLiteral("agentExpandChat"), where + ": the app's Expand glyph");
		expect(window.expand_chat_action()->isEnabled() && window.expand_chat_action()->text() == QStringLiteral("Expand Chat"), where + ": View offers Expand Chat");
		expect(body_side(*body) == 0, where + ": the body has its own margins beside the code");
		const auto before    = splitter->sizes();
		const auto drawerWas = window.conversations_drawer()->width();
		auto       persisted = std::vector<std::pair<core::workbench_drawer, std::uint32_t>>{ };
		window.set_width_dispatch([&persisted](const core::workbench_drawer aDrawer, const std::uint32_t aGiven) { persisted.emplace_back(aDrawer, aGiven); });
		render(window, aName + QStringLiteral("-agent-restored"));

		tool->click();
		settle();
		expect(window.chat_expansion().expanded(core::chat_column::agent_tab), where + ": Expand expands the Agent tab");
		expect_drawer_covers(window, before, where);
		expect(window.conversations_drawer()->width() > drawerWas, where + ": the drawer is wider");
		expect(tab->expansion() == offer::restore && tool->accessibleName() == QStringLiteral("Restore the chat") && tool->toolTip().contains(QStringLiteral("Esc")), where + ": the same tool is Restore");
		expect(window.expand_chat_action()->text() == QStringLiteral("Restore Chat"), where + ": View offers Restore Chat");
		expect(header->width() == tab->width(), where + ": the header row keeps the chat's whole width");
		const auto measure = qt::chat_header_view::readable_measure(*body);
		if (body->width() > measure + 40) {
			expect(body_side(*body) > 0 && body->width() - 2 * body_side(*body) <= measure + 1, where + ": the transcript and the question field keep a readable measure, centred: side " + std::to_string(body_side(*body)) + " in " + std::to_string(body->width()));
		}
		render(window, aName + QStringLiteral("-agent-expanded"));

		// A drag while expanded is not the drawer's width.
		const auto handle = splitter->indexOf(window.conversations_drawer());
		splitter->move_handle(handle, splitter->handle(handle)->x() + 40);
		settle();
		expect(std::ranges::none_of(persisted, [](const auto& aKept) { return aKept.first == core::workbench_drawer::conversations; }), where + ": a drag while expanded is not kept as the drawer's width");
		persisted.clear();

		// Restore puts the splitter back as it was.
		tool->click();
		settle();
		expect(!window.chat_expansion().Expanded && splitter->widget(2)->isVisible(), where + ": Restore shows the code again");
		expect(splitter->sizes().at(0) == before.at(0) && splitter->sizes().at(1) == before.at(1) && splitter->sizes().at(3) == before.at(3), where + ": Restore puts the drawers back: " + words(before) + "-> " + words(splitter->sizes()));
		expect(body_side(*body) == 0 && tab->expansion() == offer::expand, where + ": the body has its own margins again, and Expand is offered");

		// The keys, from the question field.
		tab->question_editor()->setFocus(Qt::OtherFocusReason);
		settle();
		expect(press(window, Qt::Key_Escape, Qt::NoModifier) && !window.chat_expansion().Expanded, where + ": Escape does nothing to a chat at its own width");
		expect(press(window, Qt::Key_M, Qt::ControlModifier | Qt::ShiftModifier) && window.chat_expansion().expanded(core::chat_column::agent_tab), where + ": Command-Shift-M in the chat expands it");
		expect(press(window, Qt::Key_M, Qt::ControlModifier | Qt::ShiftModifier) && !window.chat_expansion().Expanded, where + ": and restores it");
		static_cast<void>(press(window, Qt::Key_M, Qt::ControlModifier | Qt::ShiftModifier));
		tab->question_editor()->setFocus(Qt::OtherFocusReason);
		expect(press(window, Qt::Key_Escape, Qt::NoModifier) && !window.chat_expansion().Expanded, where + ": Escape in the expanded chat restores it");
		expect(splitter->sizes().at(0) == before.at(0) && splitter->sizes().at(1) == before.at(1) && splitter->sizes().at(3) == before.at(3), where + ": as it was: " + words(before) + "-> " + words(splitter->sizes()));

		// View's item.
		window.expand_chat_action()->trigger();
		settle();
		expect(window.chat_expansion().expanded(core::chat_column::agent_tab), where + ": View's Expand Chat expands the chat that shows");
		// A narrower window keeps the chat over the code and the drawers on
		// the left as they are.
		const auto size = window.size();
		window.resize(std::max(window.minimumWidth(), window.minimumSizeHint().width()), size.height());
		settle();
		expect_drawer_covers(window, before, where + ", narrowed");
		window.resize(size);
		settle();

		// The tab leaves view: the chat is restored, and the window is what
		// the same tab change makes of it unexpanded.
		window.expand_chat_action()->trigger();
		settle();
		window.tray_tabs()->setCurrentIndex(0);
		settle();
		const auto comments = splitter->sizes();
		window.tray_tabs()->setCurrentIndex(2);
		settle();
		window.expand_chat_action()->trigger();
		settle();
		window.tray_tabs()->setCurrentIndex(0);
		settle();
		expect(!window.chat_expansion().Expanded && splitter->widget(2)->isVisible(), where + ": another drawer tab restores the chat");
		expect(splitter->sizes() == comments, where + ": and the window is as that tab shows it: " + words(comments) + "-> " + words(splitter->sizes()));
		expect(tab->expansion() == offer::none && !tool->isVisibleTo(tab), where + ": a tab not shown offers nothing");
		window.tray_tabs()->setCurrentIndex(2);
		settle();
		expect(tab->expansion() == offer::expand && !window.chat_expansion().Expanded, where + ": back on the Agent tab the chat is at its own width, Expand offered");
		window.hide();
	}

	void test_the_item_chat(const int aWidth, const QString& aName)
	{
		qt::workbench_window window;
		open_review(window, aWidth);
		auto report     = qt::agent_report_document{ };
		report.Turn     = 1U;
		report.Title    = QStringLiteral("Review of #21");
		report.Markdown = QStringLiteral("# Review of #21\n\nPlaceholder summary.\n");
		window.open_report("turn:1", report);
		// The column beside the code: a file's tab is in front. Beside a
		// report the chat is the drawer's ([[BPR-2443]]) and the drawer has
		// no Agent tab ([[BPR-2458]]).
		publish_tabs(window, { 2U }, 2U);
		auto* const chat    = window.item_side_chat();
		auto        reveals = 0;
		chat->set_intents({ .Reveal = [&reveals](const core::follow_up_subject&) { ++reveals; } });
		chat->present(core::open_follow_up(suggestion()), QStringLiteral("Fixture agent"), { });
		chat->set_column_open(true);
		wait(50);
		const auto where  = "item chat at " + std::to_string(aWidth);
		auto*      tool   = chat->header()->expand_tool();
		auto*      column = window.document_column();
		auto*      page   = column->parentWidget();
		expect(chat->isVisible() && tool->isVisible() && chat->expansion() == offer::expand && tool->objectName() == QStringLiteral("itemSideChatExpand"), where + ": the item's chat offers Expand");
		const auto width  = chat->width();
		const auto drawer = window.conversations_drawer()->width();
		const auto sizes  = window.central_splitter()->sizes();
		auto*      handle = chat->findChild<QWidget*>(QStringLiteral("itemSideChatResizeHandle"));
		auto*      body   = chat->findChild<QWidget*>(QStringLiteral("itemSideChatBody"));
		render(window, aName + QStringLiteral("-item-restored"));

		tool->click();
		settle();
		expect(window.chat_expansion().expanded(core::chat_column::review_item) && !column->isVisible(), where + ": Expand covers the document column");
		expect(left_edge(*chat, window) == left_edge(*page, window) && right_edge(*chat, window) == right_edge(*page, window), where + ": the chat takes the page's whole width, up to the drawers on the left");
		expect(window.conversations_drawer()->width() == drawer && window.central_splitter()->sizes() == sizes, where + ": the drawers keep their widths: " + words(sizes) + "-> " + words(window.central_splitter()->sizes()));
		expect(handle != nullptr && !handle->isVisible(), where + ": no width to drag while expanded");
		expect(body != nullptr && chat->header()->width() + 20 == chat->width(), where + ": the header row keeps the column's width");
		if (body->width() > qt::chat_header_view::readable_measure(*body) + 40) {
			expect(body_side(*body) > 0, where + ": the body keeps a readable measure");
		}
		render(window, aName + QStringLiteral("-item-expanded"));
		tool->click();
		settle();
		expect(!window.chat_expansion().Expanded && column->isVisible() && chat->width() == width && handle->isVisible(), where + ": Restore puts the column back at its width: " + std::to_string(chat->width()) + " for " + std::to_string(width));

		// Show goes to the code: the expanded chat steps back first.
		tool->click();
		settle();
		auto* const show = chat->header()->show_button();
		expect(show->isVisible(), where + ": Show is offered");
		show->click();
		settle();
		expect(!window.chat_expansion().Expanded && column->isVisible() && reveals == 1, where + ": Show restores the chat and shows the item");

		// Another tab hides the chat: it is restored, and comes back at its width.
		tool->click();
		settle();
		publish_tabs(window, { 2U }, 1U);
		expect(!chat->isVisible() && !window.chat_expansion().Expanded && column->isVisible(), where + ": another tab restores the chat");
		publish_tabs(window, { 2U }, 2U);
		wait(50);
		expect(chat->isVisible() && chat->expansion() == offer::expand && chat->width() == width, where + ": its own tab shows it at its width");

		// One chat at a time: the Agent tab's Expand restores the item's.
		tool->click();
		settle();
		window.agent_tab()->header()->expand_tool()->click();
		settle();
		expect(window.chat_expansion().expanded(core::chat_column::agent_tab) && !column->isHidden() && chat->expansion() == offer::expand, where + ": expanding the Agent tab restores the item's chat");
		// The keyboard decides what View acts on.
		window.agent_tab()->header()->expand_tool()->click();
		settle();
		chat->composer()->setFocus(Qt::OtherFocusReason);
		settle();
		window.expand_chat_action()->trigger();
		settle();
		expect(window.chat_expansion().expanded(core::chat_column::review_item), where + ": View's item expands the chat the keyboard is in");
		expect(press(window, Qt::Key_Escape, Qt::NoModifier) && !window.chat_expansion().Expanded, where + ": Escape restores it");
		chat->close_button()->click();
		settle();
		expect(!chat->isVisible() && chat->expansion() == offer::none, where + ": a closed chat offers nothing");
		window.hide();
	}

	/// Beside a report the item's chat is the Comments drawer's: expanded, it
	/// widens the drawer over the report as the Agent tab does.
	void test_the_item_chat_in_the_drawer(const int aWidth, const QString& aName)
	{
		qt::workbench_window window;
		open_review(window, aWidth);
		auto report     = qt::agent_report_document{ };
		report.Turn     = 1U;
		report.Title    = QStringLiteral("Review of #21");
		report.Markdown = QStringLiteral("# Review of #21\n\nPlaceholder summary.\n");
		window.open_report("turn:1", report);
		publish_tabs(window, { 2U }, 1U);
		auto* const chat = window.item_side_chat();
		chat->present(core::open_follow_up(suggestion()), QStringLiteral("Fixture agent"), { });
		expect(window.open_item_side_chat(), "the report's finding's chat opens");
		wait(50);
		const auto where = "item chat in the drawer at " + std::to_string(aWidth);
		expect(chat->in_drawer() && chat->isVisible() && window.tray_tabs()->currentIndex() == 0, where + ": beside the report the chat is the Comments drawer's");
		auto* const tool = chat->header()->expand_tool();
		expect(tool->isVisible() && chat->expansion() == offer::expand, where + ": it offers Expand");
		auto* const splitter = window.central_splitter();
		const auto  before   = splitter->sizes();
		const auto  wide     = window.report_view()->width();
		render(window, aName + QStringLiteral("-item-drawer-restored"));

		tool->click();
		settle();
		expect(window.chat_expansion().expanded(core::chat_column::review_item), where + ": Expand expands it");
		expect_drawer_covers(window, before, where);
		expect(!chat->resize_handle()->isVisible() && !window.document_column()->isHidden(), where + ": the drawer widens; the document column is not what it hides");
		render(window, aName + QStringLiteral("-item-drawer-expanded"));
		tool->click();
		settle();
		expect(!window.chat_expansion().Expanded && splitter->widget(2)->isVisible() && splitter->sizes() == before && window.report_view()->width() == wide,
			   where + ": Restore puts the window and the report back: " + words(before) + "-> " + words(splitter->sizes()));

		// [[BPR-2458]]. The report's drawer has no other tab to turn to: a
		// tab of the code's turned to by its place leaves the chat expanded
		// beside the report, and a file's tab in front restores it.
		tool->click();
		settle();
		window.tray_tabs()->setCurrentIndex(2);
		settle();
		expect(window.chat_expansion().expanded(core::chat_column::review_item) && window.tray_tabs()->currentIndex() == 0 && chat->isVisible(), where + ": the Agent tab is not beside the report, and the chat stays expanded");
		publish_tabs(window, { 2U }, 2U);
		expect(!window.chat_expansion().Expanded && splitter->widget(2)->isVisible() && !chat->isVisible(), where + ": a file's tab in front restores the chat");
		window.hide();
	}

	void test_the_tour_chat(const int aWidth, const QString& aName)
	{
		qt::workbench_window window;
		open_review(window, aWidth);
		// RFC-BPR-0133. A tour's chat is its author's, the page of the
		// drawer's Tour tab beside the tour's tab: there is no route beside
		// it to keep a width.
		window.set_pull_request_author_case(core::author_case::open_pull_request);
		window.set_document_tab_dispatch([&window](const core::document_tab_intent& aIntent) {
			auto tabs = application::document_tabs_projection{ };
			if (std::holds_alternative<core::open_tour_tab_intent>(aIntent)) {
				tabs.Tabs.push_back({ .Id = core::document_tab_id{ 1 }, .State = core::document_tab_view_state::ready, .Active = true, .Tour = true });
			}
			window.publish(tabs);
		});
		window.open_tour_tab();
		settle();
		auto* const chat = window.tour_editor()->side_chat();
		chat->open(core::tour_thread{ });
		wait(50);
		const auto where = "tour chat at " + std::to_string(aWidth);
		expect(window.tour_tab_shown() && chat->isVisible() && chat->in_drawer() && window.tray_tabs()->currentIndex() == 1 && window.findChild<QSplitter*>(QStringLiteral("workbenchTourChatSplit")) == nullptr,
			   where + ": the whole tour's chat is the drawer's Tour tab's page, beside the tour's tab");
		auto* const tool = chat->header()->expand_tool();
		expect(tool->isVisible() && chat->expansion() == offer::expand && tool->objectName() == QStringLiteral("tourSideChatExpand"), where + ": the tour's chat offers Expand");
		auto* const splitter = window.central_splitter();
		const auto  before   = splitter->sizes();
		render(window, aName + QStringLiteral("-tour-restored"));

		tool->click();
		wait(50);
		expect(window.chat_expansion().expanded(core::chat_column::tour), where + ": Expand expands the tour's chat");
		expect_drawer_covers(window, before, where);
		render(window, aName + QStringLiteral("-tour-expanded"));
		tool->click();
		wait(50);
		expect(!window.chat_expansion().Expanded && splitter->widget(2)->isVisible() && window.tour_tab_shown(), where + ": Restore shows the tour's tab again");
		expect(splitter->sizes().at(0) == before.at(0) && splitter->sizes().at(1) == before.at(1) && splitter->sizes().at(3) == before.at(3), where + ": and the drawer as it was: " + words(before) + "-> " + words(splitter->sizes()));

		// Closing the column restores it.
		tool->click();
		settle();
		chat->close_button()->click();
		wait(50);
		expect(!window.chat_expansion().Expanded && splitter->widget(2)->isVisible() && chat->expansion() == offer::none, where + ": closing the chat restores it");
		window.hide();
	}

	/// The catalogue names each chat's keys, and each chat binds them in
	/// itself, never window-wide.
	void test_the_keys_are_the_chats()
	{
		qt::workbench_window window;
		for (const auto* const name : { "agentExpandChatKey", "tourSideChatExpandKey", "itemSideChatExpandKey", "changeSessionChatExpandKey", "agentExpandChatEscape", "tourSideChatExpandEscape", "itemSideChatExpandEscape", "changeSessionChatExpandEscape" }) {
			const auto* const key = window.findChild<QShortcut*>(QString::fromLatin1(name));
			expect(key != nullptr && key->context() == Qt::WidgetWithChildrenShortcut, std::string{ name } + " is bound in its chat");
		}
		expect(window.expand_chat_action()->shortcuts().isEmpty(), "View's item carries no key: the drafts' Maximize key stays theirs outside a chat");
	}
} // namespace

auto main(int argc, char** argv) -> int
{
	QApplication application{ argc, argv };
	test_the_keys_are_the_chats();
	for (const auto width : { 1'000, 1'680 }) {
		const auto name = QStringLiteral("w%1").arg(width);
		test_the_agent_tab(width, name);
		test_the_item_chat(width, name);
		test_the_item_chat_in_the_drawer(width, name);
		test_the_tour_chat(width, name);
	}
	std::cout << "chat-expansion-tests:pass\n";
	return EXIT_SUCCESS;
}
