// [[BPR-2471]]. Discuss's Threads you're in, through the composed window. The
// owner, 2026-12-02: "more commonly what I want to see is all threads i
// commented on, even if there are no new replies sometimes my comments get
// outdated because people make changes without posting replies and those are
// hard to find. Or sometimes I can't recall if I have open questions that
// havent been addressed."
//
// threads-im-in-v1 is conversations-v1 read by fixture-author, with two of
// the viewer's threads outdated and two questions of theirs nobody answered,
// one of them outdated: thirteen of twenty-three threads are the viewer's,
// two resolved. The course turns the chip on by pointer and finds exactly
// those, turns Hide resolved on beside it and loses the two resolved ones,
// walks next new comment among them with both left on, and asks for a
// stranger's thread from Review, which turns the chip off with a notice. Each
// state is drawn into BPR_THREADS_IM_IN_RENDER_ROOT; with BPR_NATIVE_LOOK=1
// the renders are native.
#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../support/test_expectation.hpp"
#include "bpr/qt/conversation_cards_view.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QTemporaryDir>
#include <QThread>
#include <QToolButton>

#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <set>
#include <string>

namespace {
	using namespace bpr;
	using tests::expect;
	using access = app::detail::github_application_fixture_access;

	void wait_for(const std::function<bool()>& aCondition, const std::string& aMessage)
	{
		auto elapsed = QElapsedTimer{ };
		elapsed.start();
		while (!aCondition() && elapsed.elapsed() < 30000) {
			QApplication::processEvents();
			QThread::msleep(1);
		}
		expect(aCondition(), aMessage);
	}

	void settle()
	{
		for (auto round = 0; round < 20; ++round) {
			QApplication::processEvents();
			QThread::msleep(5);
		}
	}

	/// The platform never makes a window kept off screen active, so Qt is told.
	void make_active(QWidget& aWindow)
	{
		if (!aWindow.isActiveWindow()) {
			QT_WARNING_PUSH
			QT_WARNING_DISABLE_DEPRECATED
			QApplication::setActiveWindow(&aWindow);
			QT_WARNING_POP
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

	[[nodiscard]] auto thread(const char* aId) -> std::string { return std::string{ "review-thread:" } + aId; }
}

int main(int aArgc, char** aArgv)
try {
	// The viewer's thirteen: two resolved, three outdated (two of them the
	// viewer's last word, one an open question), one open question current.
	const auto resolved = std::set<std::string>{ thread("PRRT_cv_t38"), thread("PRRT_cv_g711") };
	const auto outdated = std::set<std::string>{ thread("PRRT_cv_n826"), thread("PRRT_cv_p168"), thread("PRRT_ti_q2") };
	auto       open     = std::set<std::string>{ thread("PRRT_cv_h78"), thread("PRRT_cv_t656"), thread("PRRT_cv_t667"), thread("PRRT_cv_t927"), thread("PRRT_cv_t1080"),
												 thread("PRRT_cv_g282"), thread("PRRT_cv_s438"), thread("PRRT_ti_q1") };
	open.insert(outdated.begin(), outdated.end());
	auto mine = open;
	mine.insert(resolved.begin(), resolved.end());
	/// tbutler's question, which the viewer never wrote in.
	const auto t430 = thread("PRRT_cv_t430");

	QApplication  qtApplication{ aArgc, aArgv };
	QTemporaryDir temporary{ QDir::tempPath() + QStringLiteral("/bpr-threads-im-in-XXXXXX") };
	const auto    dataRoot = e2e::private_data_root(temporary);
	expect(dataRoot.has_value(), "private composed course root");
	auto options                = app::detail::github_public_path_fixture_options{ };
	options.ApplicationDataRoot = dataRoot;
	options.RepeatReadSessions  = true;
	std::unique_ptr<app::github_application> application;
	bool                                     terminal = false;
	auto                                     startup  = access::start(app::detail::github_public_path_fixture::threads_im_in_v1, options, [&](auto aResult) {
		terminal = true;
		if (aResult) {
			application = std::move(*aResult);
		}
	});
	wait_for([&] { return terminal && startup->is_quiescent(); }, "composition starts");
	expect(application != nullptr, "startup succeeds");
	application->show();
	auto& window = application->window();
	window.resize(1440, 900);
	make_active(window);
	window.github_connect_action()->trigger();
	wait_for([&] { return window.github_open_action()->isEnabled(); }, "fixture account connects");
	window.home_open_bar()->setText(QStringLiteral("bpr-fixtures/conversations#418"));
	window.home_open_action()->trigger();
	wait_for([&] { return window.overview_page()->projection().has_value(); }, "the pull request opens");
	wait_for([&] { return access::reveal_fixture_file(*application, "src/adapters/qt/src/conversation_cards_view.cpp") == app::detail::fixture_file_reveal_result::shown; }, "a file is shown in Review");
	const auto marked = access::apply_fixture_read_state(*application, "threads-im-in-v1");
	expect(marked.has_value() && *marked > 0U, "the fixture's read state is recorded through the ledger");
	settle();

	auto* const panel      = window.conversation_panel();
	auto* const cards      = panel->cards();
	auto* const chip       = panel->filter_mine_button();
	auto* const unresolved = panel->filter_unresolved_button();
	const auto  root       = qEnvironmentVariable("BPR_THREADS_IM_IN_RENDER_ROOT");
	const auto  render     = [&](const QString& aName) {
		settle();
		make_active(window);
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

	// ---- Discuss: the chip, off -------------------------------------------
	window.choose_modality(qt::review_modality::discuss);
	wait_for([&] { return cards->feed() && listed().size() > mine.size(); }, "Discuss lists the pull request");
	expect(chip->isVisible() && !chip->isChecked() && chip->text() == QStringLiteral("Threads you're in"), "Threads you're in is in Discuss's band, off");
	expect(cards->posted_in_count() == 13U && cards->posted_in_unresolved_count() == 11U, "the viewer is in thirteen threads, eleven of them open");
	expect(chip->accessibleDescription() == QStringLiteral("You have commented in 13 threads, 11 not resolved. Shows only those threads, outdated and resolved ones included"),
		   "the chip says how many: " + chip->accessibleDescription().toStdString());
	render(QStringLiteral("before-discuss"));

	// ---- On, by pointer: exactly the viewer's threads ----------------------
	expect(press(window, *chip) == chip, "the press reaches the chip");
	wait_for([&] { return chip->isChecked() && listed() == mine; }, "on, Discuss lists exactly the thirteen, outdated and resolved ones included");
	for (const auto& id : outdated) {
		expect(listed().contains(id), "an outdated thread of mine is listed: " + id);
	}
	expect(!listed().contains(t430), "a thread I never wrote in is not");
	// [[BPR-2493]]. Each outdated one wears the Outdated mark on its card,
	// from GitHub's own state; no other card of mine does.
	for (const auto& card : cards->cards()) {
		expect(card.OutdatedMark == outdated.contains(card.Id), "the Outdated mark follows GitHub's outdated state: " + card.Id);
		expect(!card.OutdatedMark || card.Id == cards->open_thread_id() || !cards->closed_meta(card).Outdated.isEmpty(), "an outdated closed card draws its mark: " + card.Id);
	}
	render(QStringLiteral("after-threads-youre-in"));

	// ---- With Hide resolved: what I am in that is still open ---------------
	expect(press(window, *unresolved) == unresolved, "the press reaches Hide resolved");
	wait_for([&] { return unresolved->isChecked() && listed() == open; }, "with Hide resolved the two resolved ones leave; the eleven open ones stay");
	expect(chip->isChecked(), "the two are separate controls, both on");
	render(QStringLiteral("after-threads-youre-in-hide-resolved"));

	// ---- Next new comment walks the new ones among them, filters kept -------
	window.next_new_comment_action()->trigger();
	wait_for([&] { return !cards->open_thread_id().empty(); }, "next new opens a thread");
	expect(open.contains(cards->open_thread_id()) && chip->isChecked() && unresolved->isChecked(), "next new opened one of mine and turned no filter off: " + cards->open_thread_id());
	render(QStringLiteral("after-threads-youre-in-next-new"));
	cards->close_thread();
	settle();

	// ---- A stranger's thread asked for from Review -------------------------
	window.choose_modality(qt::review_modality::review);
	wait_for([&] { return !cards->feed() && listed().contains(t430); }, "Review's Comments shows the file's threads, a stranger's among them");
	{
		auto* const menu = cards->thread_menu(t430);
		auto* const show = menu != nullptr ? menu->findChild<QAction*>(QStringLiteral("threadShowInDiscussAction")) : nullptr;
		expect(show != nullptr && show->isEnabled(), "its menu offers Show in Discuss");
		show->trigger();
		delete menu;
	}
	wait_for([&] { return window.current_modality() == qt::review_modality::discuss && cards->open_thread_id() == t430; }, "the thread opens in Discuss");
	expect(!chip->isChecked() && unresolved->isChecked() && panel->notice_label()->text() == QStringLiteral("To show this thread, Discuss turned off Threads you're in."),
		   "Threads you're in would have hidden it, so Discuss turned it off and says so; Hide resolved stays: " + panel->notice_label()->text().toStdString());
	render(QStringLiteral("after-threads-youre-in-cleared"));

	application->begin_shutdown();
	application.reset();
	std::cout << "THREADS_IM_IN_PUBLIC_PATH_OK\n";
	return EXIT_SUCCESS;
} catch (...) {
	return bpr::tests::failing_exit();
}
