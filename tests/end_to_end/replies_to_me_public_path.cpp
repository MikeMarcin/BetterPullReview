// The replies to me that still wait, through the composed window. The owner,
// 2026-12-01: "I should be able to click on '1 reply to you' in the overview
// to see the replies to me in discuss? Although more useful would be unread,
// unresolved, and unresponded to (by me) replies to me."
//
// conversations-v1 with its recorded read state holds nine such replies in
// five threads, a thread I answered last, and a resolved one. The course
// reads Needs attention's row, presses it, lands in Discuss on exactly those
// threads with Replies to you on, and watches the row and the chip follow a
// resolve, two reads through next new comment, and a thread asked for from
// Review that the filter would hide. Each state a person can stop at is drawn
// into BPR_REPLIES_RENDER_ROOT; with BPR_NATIVE_LOOK=1 (and
// BPR_NATIVE_LOOK_SCHEME) the renders are native, as the owner sees them.
#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "bpr/core/replies_to_me.hpp"
#include "bpr/qt/conversation_cards_view.hpp"
#include "bpr/qt/drawer_parts.hpp"
#include "bpr/qt/expansion_buttons.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"
#include "bpr/qt/workbench_strip.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEnterEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QScrollBar>
#include <QTemporaryDir>
#include <QThread>
#include <QToolButton>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace {
	using namespace bpr;
	using tests::expect;
	using access = app::detail::github_application_fixture_access;

	using bpr::tests::wait_for_state;

	void settle()
	{
		for (auto round = 0; round < 20; ++round) {
			QApplication::processEvents();
			QThread::msleep(5);
		}
	}

	/// The window a person looks at is the active one. The platform never
	/// makes a window active that is kept off screen, so Qt is told it is.
	void make_active(QWidget& aWindow)
	{
		if (!aWindow.isActiveWindow()) {
			QT_WARNING_PUSH
			QT_WARNING_DISABLE_DEPRECATED
			QApplication::setActiveWindow(&aWindow);
			QT_WARNING_POP
		}
	}

	/// A course presses by program, which leaves the keyboard where no
	/// pointer would: taken off before a state is drawn.
	void leave_no_keyboard_behind()
	{
		if (auto* const held = QApplication::focusWidget(); held != nullptr) {
			held->clearFocus();
		}
	}

	/// A pointer press and release where `aTarget` is drawn in `aWindow`,
	/// delivered to whatever the window finds there, which is returned.
	auto press(QWidget& aWindow, const QWidget& aTarget) -> QWidget*
	{
		const auto  inWindow = aTarget.mapTo(&aWindow, aTarget.rect().center());
		auto* const found    = aWindow.childAt(inWindow);
		if (found == nullptr) {
			return nullptr;
		}
		const auto  local  = QPointF{ found->mapFrom(&aWindow, inWindow) };
		const auto  global = QPointF{ aWindow.mapToGlobal(inWindow) };
		QMouseEvent down{ QEvent::MouseButtonPress, local, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier };
		QMouseEvent up{ QEvent::MouseButtonRelease, local, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier };
		QApplication::sendEvent(found, &down);
		QApplication::sendEvent(found, &up);
		return found;
	}

}

int main(int aArgc, char** aArgv)
try {
	// The fixture's five threads that hold a reply to me, and two that do not.
	const auto t656  = std::string{ "review-thread:PRRT_cv_t656" };
	const auto t667  = std::string{ "review-thread:PRRT_cv_t667" };
	const auto t927  = std::string{ "review-thread:PRRT_cv_t927" };
	const auto t1080 = std::string{ "review-thread:PRRT_cv_t1080" };
	const auto s438  = std::string{ "review-thread:PRRT_cv_s438" };
	/// tbutler's question, which I never wrote in: nothing in it is to me.
	const auto t430 = std::string{ "review-thread:PRRT_cv_t430" };
	/// I wrote its last post: answered, though posts before it are unread.
	const auto g282 = std::string{ "review-thread:PRRT_cv_g282" };

	QApplication  qtApplication{ aArgc, aArgv };
	QTemporaryDir temporary{ QDir::tempPath() + QStringLiteral("/bpr-replies-to-me-XXXXXX") };
	const auto    dataRoot = e2e::private_data_root(temporary);
	expect(dataRoot.has_value(), "private composed course root");
	auto options                = app::detail::github_public_path_fixture_options{ };
	options.ApplicationDataRoot = dataRoot;
	options.RepeatReadSessions  = true;
	options.ResolvesThreads     = true;
	std::unique_ptr<app::github_application> application;
	bool                                     terminal = false;
	auto                                     startup  = access::start(app::detail::github_public_path_fixture::conversations_v1, options, [&](auto aResult) {
		terminal = true;
		if (aResult) {
			application = std::move(*aResult);
		}
	});
	wait_for_state([&] { return terminal && startup->is_quiescent(); }, "composition starts");
	expect(application != nullptr, "startup succeeds");
	application->show();
	auto& window = application->window();
	window.resize(1440, 900);
	make_active(window);
	window.github_connect_action()->trigger();
	wait_for_state([&] { return window.github_open_action()->isEnabled(); }, "fixture account connects");
	window.home_open_bar()->setText(QStringLiteral("bpr-fixtures/conversations#418"));
	window.home_open_action()->trigger();
	wait_for_state([&] { return window.overview_page()->projection().has_value(); }, "the pull request opens");
	wait_for_state([&] { return access::reveal_fixture_file(*application, "src/adapters/qt/src/conversation_cards_view.cpp") == app::detail::fixture_file_reveal_result::shown; }, "a file is shown in Review");
	const auto marked = access::apply_fixture_read_state(*application, "conversations-v1");
	expect(marked.has_value() && *marked > 0U, "the fixture's read state is recorded through the ledger");
	settle();

	auto* const page  = window.overview_page();
	auto* const panel = window.conversation_panel();
	auto* const cards = panel->cards();
	auto* const chip  = panel->filter_replies_button();
	const auto  root  = qEnvironmentVariable("BPR_REPLIES_RENDER_ROOT");
	// A render is the window on screen: active, the keyboard where a pointer
	// would leave it, at the scale it is really drawn at.
	const auto render = [&](const QString& aName, const bool aKeepKeyboard = false) {
		settle();
		make_active(window);
		if (!aKeepKeyboard) {
			leave_no_keyboard_behind();
		}
		settle();
		if (!root.isEmpty()) {
			expect(QDir{ }.mkpath(root), "render directory");
			expect(window.grab().save(QStringLiteral("%1/%2@%3x.png").arg(root, aName).arg(window.devicePixelRatioF())), "rendered");
		}
	};
	const auto listed = [&] {
		auto ids = std::set<std::string>{ };
		for (const auto& card : cards->cards()) {
			ids.insert(card.Id);
		}
		return ids;
	};
	const auto waiting = [&] { return cards->replies_to_me(); };
	const auto row     = [&] {
		auto* const link = page->replies_to_me_row();
		return link != nullptr && link->isVisible() ? link->property("statusText").toString() : QString{ };
	};

	// ---- Overview: the count is what waits, and says who -------------------
	window.choose_modality(qt::review_modality::overview);
	wait_for_state([&] { return waiting().Replies == 9U && !row().isEmpty(); }, "the Overview counts the replies to me that wait");
	expect(waiting() == core::replies_to_me_tally{ .Replies = 9U, .Conversations = 5U, .From = { "jiayin", "tbutler", "observer-three", "reviewer-four", "reviewer-one" } },
		   "nine unread replies after my last post, in five unresolved threads, from five people");
	expect(cards->replies_to_me_in(t656) == 2U && cards->replies_to_me_in(t667) == 4U && cards->replies_to_me_in(t927) == 1U && cards->replies_to_me_in(t1080) == 1U
			   && cards->replies_to_me_in(s438) == 1U,
		   "each of the five threads holds its own");
	expect(cards->replies_to_me_in(g282) == 0U && cards->replies_to_me_in(t430) == 0U, "a thread I answered last, and one I never wrote in, hold none");
	expect(row() == QStringLiteral("9 new replies to you\nIn 5 threads, from jiayin, tbutler and 3 more"), "Needs attention says so: " + row().toStdString());
	expect(page->attention_rows().back() == row() && page->status_section_header(qt::overview_status_section::attention)->text() == QStringLiteral("Needs attention"),
		   "it is the list's last row");
	render(QStringLiteral("after-overview-row"));
	{
		// Under the pointer its words are underlined: it is a link.
		auto* const link = page->replies_to_me_row();
		link->setAttribute(Qt::WA_UnderMouse, true);
		auto enter = QEnterEvent{ QPointF{ 4.0, 4.0 }, QPointF{ 4.0, 4.0 }, QPointF{ link->mapToGlobal(QPoint{ 4, 4 }) } };
		QApplication::sendEvent(link, &enter);
		expect(static_cast<qt::drawer_link_row*>(link)->words()->text().contains(QStringLiteral("<u>9 new replies to you</u>")), "the row's words underline under the pointer");
		render(QStringLiteral("after-overview-row-hovered"));
		link->setAttribute(Qt::WA_UnderMouse, false);
		auto leave = QEvent{ QEvent::Leave };
		QApplication::sendEvent(link, &leave);
	}

	// ---- The press: Discuss, on exactly those threads -----------------------
	expect(!chip->isChecked(), "Replies to you is off until asked");
	expect(press(window, *static_cast<qt::drawer_link_row*>(page->replies_to_me_row())->words()) == page->replies_to_me_row(), "the press reaches the row");
	wait_for_state([&] { return window.current_modality() == qt::review_modality::discuss && cards->feed() && chip->isChecked() && listed().size() == 5U; }, "the press opens Discuss with Replies to you on");
	expect(listed() == std::set<std::string>{ t656, t667, t927, t1080, s438 }, "Discuss lists exactly the five threads the Overview counted");
	expect(chip->isVisible() && chip->text() == QStringLiteral("Replies to you") && chip->accessibleDescription() == QStringLiteral("9 new replies to you are waiting in 5 threads. Shows only those threads")
			   && chip->toolTip().endsWith(QStringLiteral(": on")),
		   "the chip is on and carries the Overview's count");
	expect(panel->discuss_summary()->text() == QStringLiteral("5 threads, 5 unresolved, 5 new") && panel->discuss_view().Scope == qt::cards_scope::whole_pull_request && !panel->discuss_view().Listing.has_value(),
		   "the band counts what is listed, over the whole pull request");
	expect(window.focusWidget() == cards && cards->open_thread_id().empty(), "the list holds the keyboard and nothing was opened, so nothing was read by arriving");
	expect(waiting().Replies == 9U, "arriving read nothing");
	render(QStringLiteral("after-discuss-replies-to-you"), true);

	// The keyboard walks only what is listed. RFC-BPR-0146 ([[BPR-2576]],
	// owner amendment 2026-12-09): Cards start expanded and the keys move
	// post by post, a key landing in an open card choosing its thread, which
	// reads it. A closed card is one line the keys step over without opening
	// it, so with every card collapsed Down walks the threads themselves.
	{
		auto* const expandAll   = window.discuss_expansion_buttons()->expand_button();
		auto* const collapseAll = window.discuss_expansion_buttons()->collapse_button();
		expect(collapseAll->isEnabled(), "Cards opens with its threads expanded, so Collapse all has work");
		collapseAll->click();
		settle();
		expect(std::ranges::none_of(std::array{ t656, t667, t927, t1080, s438 }, [&](const std::string& aId) { return cards->card_open(aId); }) && waiting().Replies == 9U,
			   "Collapse all closes the five, and closing reads nothing");
		// The cursor starts on the first of them; Down stops on the last.
		auto visited = std::set<std::string>{ cards->current_thread() };
		for (auto step = 0; step < 7; ++step) {
			QKeyEvent down{ QEvent::KeyPress, Qt::Key_Down, Qt::NoModifier };
			QApplication::sendEvent(cards, &down);
			QApplication::processEvents();
			visited.insert(cards->current_thread());
		}
		expect(visited == std::set<std::string>{ t656, t667, t927, t1080, s438 }, "Down walks the five closed threads and only them");
		expect(cards->current_thread() == s438, "and stops on the last of them");
		expect(waiting().Replies == 9U && cards->open_thread_id().empty(), "moving among them reads nothing");
		expandAll->click();
		settle();
		expect(waiting().Replies == 9U, "expanding them again reads nothing");
	}

	// ---- Resolved: it leaves the list and both counts -----------------------
	{
		auto* const menu    = cards->thread_menu(t1080);
		auto* const resolve = menu != nullptr ? menu->findChild<QAction*>(QStringLiteral("threadResolveAction")) : nullptr;
		expect(resolve != nullptr && resolve->isEnabled(), "the thread's menu offers Resolve");
		resolve->trigger();
		delete menu;
	}
	wait_for_state([&] { return waiting().Replies == 8U && listed() == std::set<std::string>{ t656, t667, t927, s438 }; }, "a resolved thread leaves the list and the count");
	wait_for_state([&] { return access::thread_resolution_evidence(*application).Completions == 1U; }, "the resolution reaches the provider");
	expect(chip->isChecked() && chip->accessibleDescription() == QStringLiteral("8 new replies to you are waiting in 4 threads. Shows only those threads"), "the chip follows");
	render(QStringLiteral("after-discuss-one-resolved"));

	// ---- Read: next new comment walks the waiting threads, filter on --------
	window.next_new_comment_action()->trigger();
	wait_for_state([&] { return cards->open_thread_id() == t656; }, "next new opens the first waiting thread in file order");
	wait_for_state([&] { return waiting().Replies == 6U; }, "opening it reads its two replies, durably");
	expect(chip->isChecked() && listed() == std::set<std::string>{ t656, t667, t927, s438 }, "the filter stays on, and the open thread stays listed while it is read");
	render(QStringLiteral("after-discuss-reading-one"), true);
	window.next_new_comment_action()->trigger();
	wait_for_state([&] { return cards->open_thread_id() == t667; }, "next new goes on to the next waiting thread, not to any other new thread");
	wait_for_state([&] { return waiting().Replies == 2U && listed() == std::set<std::string>{ t667, t927, s438 }; }, "the thread read before has left the list; the one open now is kept");
	expect(chip->isChecked() && !panel->notice_label()->text().contains(QStringLiteral("turned off")), "next new turned no filter off: " + panel->notice_label()->text().toStdString());

	// ---- Overview again: the row counted down -------------------------------
	window.choose_modality(qt::review_modality::overview);
	wait_for_state([&] { return row() == QStringLiteral("2 new replies to you\nFrom tbutler and jiayin"); }, "the Overview's row follows what was read and resolved: " + row().toStdString());
	render(QStringLiteral("after-overview-row-two-left"));

	// ---- A thread the filter would hide, asked for from Review --------------
	window.choose_modality(qt::review_modality::review);
	wait_for_state([&] { return !cards->feed() && listed().contains(t430); }, "Review's Comments shows the file's threads, a stranger's among them");
	{
		auto* const menu = cards->thread_menu(t430);
		auto* const show = menu != nullptr ? menu->findChild<QAction*>(QStringLiteral("threadShowInDiscussAction")) : nullptr;
		expect(show != nullptr && show->isEnabled(), "its menu offers Show in Discuss");
		show->trigger();
		delete menu;
	}
	wait_for_state([&] { return window.current_modality() == qt::review_modality::discuss && cards->open_thread_id() == t430; }, "the thread opens in Discuss");
	expect(!chip->isChecked() && panel->notice_label()->text() == QStringLiteral("To show this thread, Discuss turned off Replies to you."),
		   "Replies to you would have hidden it, so Discuss turned it off and says so: " + panel->notice_label()->text().toStdString());
	render(QStringLiteral("after-discuss-filter-cleared-for-a-thread"), true);
	cards->close_thread();
	settle();

	// ---- By hand: the chip on and off ---------------------------------------
	const auto everything = listed().size();
	chip->click();
	wait_for_state([&] { return chip->isChecked() && listed() == std::set<std::string>{ t927, s438 }; }, "on by hand, the two threads still waiting are listed");
	expect(panel->notice_label()->text().isEmpty(), "the reviewer's own change takes the notice away");
	chip->click();
	wait_for_state([&] { return !chip->isChecked() && listed().size() == everything; }, "off, every thread is listed again");
	render(QStringLiteral("after-discuss-chip-off"));

	// ---- The last two read: nothing waits, nothing is said ------------------
	chip->click();
	for (const auto& thread : { t927, s438 }) {
		cards->open_thread(thread);
		wait_for_state([&] { return cards->replies_to_me_in(thread) == 0U; }, "reading " + thread + " clears its reply");
	}
	cards->close_thread();
	wait_for_state([&] { return waiting() == core::replies_to_me_tally{ } && listed().empty(); }, "nothing waits and Discuss lists nothing");
	expect(chip->isChecked() && chip->accessibleDescription().startsWith(QStringLiteral("No new reply to you is waiting.")), "the chip stays on until turned off, and says nothing waits");
	render(QStringLiteral("after-discuss-none-left"));
	window.choose_modality(qt::review_modality::overview);
	wait_for_state([&] { return page->replies_to_me_row() == nullptr; }, "the Overview's row is gone");
	expect(page->status_section_header(qt::overview_status_section::attention)->text() == QStringLiteral("Merge"), "with nothing else needing me, the section is Merge again");
	render(QStringLiteral("after-overview-none-left"));

	application->begin_shutdown();
	application.reset();
	std::cout << "REPLIES_TO_ME_PUBLIC_PATH_OK\n";
	return EXIT_SUCCESS;
} catch (...) {
	return bpr::tests::failing_exit();
}
