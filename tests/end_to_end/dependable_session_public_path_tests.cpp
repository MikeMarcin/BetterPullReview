// [[RFC-BPR-0105]]. A long session through the composed desktop: two pull
// requests opened from Home in one window, Approve after leaving one whose
// work is still running. The course prints what the review page shows at
// each step (`dependable-session:observe`), so a run on a revision before
// the fix records where a submission waited and what the reviewer saw.
#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../../src/app/src/review_submission_fixture.hpp"
#include "../support/diagnostic_files.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "account_setup_course.hpp"
#include "bpr/app/profile_desktop.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/home_list.hpp"
#include "bpr/qt/overview_status_drawer.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"
#include "bpr/qt/review_landing_model.hpp"
#include "bpr/qt/review_submission_editor.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/tour_side_chat.hpp"
#include "bpr/qt/workbench_drawer.hpp"
#include "bpr/qt/workbench_landing.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QElapsedTimer>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTabBar>
#include <QTemporaryDir>
#include <QThread>
#include <QToolButton>

#include <cstddef>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <string>

namespace {
	using namespace bpr;
	using bpr::tests::expect;
	using bpr::tests::wait_for_state;
	using access = app::detail::github_application_fixture_access;

	void pump_until(const std::function<bool()>& aCondition, const int aTimeoutMs)
	{
		QElapsedTimer elapsed;
		elapsed.start();
		while (!aCondition() && elapsed.elapsed() < aTimeoutMs) {
			QApplication::processEvents();
			QThread::msleep(1);
		}
	}

	void wait_for(const std::function<bool()>& aCondition, const char* aMessage, const int aTimeoutMs = 60000)
	{
		pump_until(aCondition, aTimeoutMs);
		expect(aCondition(), aMessage);
	}

	struct found_row
	{
		QListView*  View = nullptr;
		QModelIndex Index;
	};

	[[nodiscard]] auto row_of(qt::workbench_window& aWindow, const QString& aIdentity) -> found_row
	{
		for (const auto group : { qt::home_group::needs_you, qt::home_group::waiting_on_others, qt::home_group::following }) {
			auto* const view = aWindow.home_list()->state_view(group);
			for (auto row = 0; view != nullptr && view->model() != nullptr && row < view->model()->rowCount(); ++row) {
				const auto index = view->model()->index(row, 0);
				if (index.data(qt::home_row_role::identity).toString() == aIdentity) {
					return { view, index };
				}
			}
		}
		return { };
	}

	void double_click(const found_row& aRow)
	{
		const auto point   = QPointF{ aRow.View->visualRect(aRow.Index).center() };
		const auto global  = aRow.View->viewport()->mapToGlobal(point);
		auto       press   = QMouseEvent{ QEvent::MouseButtonPress, point, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier };
		auto       release = QMouseEvent{ QEvent::MouseButtonRelease, point, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier };
		auto       doubled = QMouseEvent{ QEvent::MouseButtonDblClick, point, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier };
		QApplication::sendEvent(aRow.View->viewport(), &press);
		QApplication::sendEvent(aRow.View->viewport(), &release);
		QApplication::sendEvent(aRow.View->viewport(), &doubled);
		QApplication::sendEvent(aRow.View->viewport(), &release);
	}

	[[nodiscard]] auto approve_button(qt::workbench_window& aWindow) -> QToolButton*
	{
		return aWindow.review_submission_editor_view()->findChild<QToolButton*>(QStringLiteral("wholeReviewApprove"));
	}

	/// What the review page shows now, in one line.
	void observe(qt::workbench_window& aWindow, const char* aStep, const qint64 aAt)
	{
		auto* const editor  = aWindow.review_submission_editor_view();
		const auto& draft   = editor->shown_draft();
		auto* const approve = approve_button(aWindow);
		const auto  state   = !draft                                    ? std::string{ "none" }
			: draft->State == core::review_submission_state::drafting   ? std::string{ "drafting" }
			: draft->State == core::review_submission_state::submitting ? std::string{ "submitting" }
			: draft->State == core::review_submission_state::submitted  ? std::string{ "submitted" }
																		: std::string{ "discarded" };
		std::cout << "dependable-session:observe step=" << aStep << " at_ms=" << aAt << " draft=" << state
				  << " approve_enabled=" << (approve != nullptr && approve->isEnabled())
				  << " status_visible=" << editor->status_label()->isVisible()
				  << " status=\"" << editor->status_label()->text().toStdString() << '"'
				  << " waiting_visible=" << editor->waiting_panel()->isVisible()
				  << " waiting=\"" << editor->waiting_title_label()->text().toStdString() << '"'
				  << " approve_tip=\"" << (approve != nullptr ? approve->toolTip().toStdString() : std::string{ }) << "\"\n";
	}
} // namespace

auto main(int aArgc, char** aArgv) -> int
try {
	QApplication application{ aArgc, aArgv };
	QApplication::setQuitOnLastWindowClosed(false);
	QTemporaryDir temporary;
	expect(temporary.isValid(), "private dependable-session course root");
	const auto root = e2e::private_data_root(temporary).value_or(std::filesystem::path{ });
	expect(!root.empty(), "private desktop root under the canonical storage policy");
	auto server                    = std::make_shared<app::detail::review_submission_fixture_state>();
	auto options                   = app::detail::github_public_path_fixture_options{ };
	options.ApplicationDataRoot    = root;
	options.RegisteredDeviceCourse = true;
	options.IndependentWindowReads = true;
	options.RepeatReadSessions     = true;
	options.SharedDeviceVault      = app::detail::make_shared_github_fixture_vault();
	options.ReviewSubmissionServer = server;
	options.PersonalDiscovery      = app::detail::github_personal_discovery_fixture{
		.OpenPullRequests = {
			{ .Number = 17U, .Author = "contributor-a", .RequestedUsers = { "octo-reviewer" } },
			{ .Number = 18U, .Author = "contributor-b", .RequestedUsers = { "octo-reviewer" } },
		},
	};
	app::github_application* owner    = nullptr;
	auto                     terminal = false;
	auto                     desktop  = access::start_desktop(
		app::detail::github_public_path_fixture::profile_window_restoration_v1, options, [&](auto aResult) {
			terminal = true;
			if (aResult) {
				owner = *aResult;
			}
		});
	wait_for([&] { return terminal; }, "profile owner startup completes");
	expect(owner != nullptr, "profile owner admitted");
	owner->show();
	wait_for([&] { return owner->windows().size() == 1U; }, "the window is admitted");
	auto* const window = owner->window(owner->windows().front());
	window->resize(1280, 800);

	{
		auto driver = e2e::account_setup_driver{ *window, { .Way = core::account_setup_way::browser } };
		driver.begin();
		wait_for_state([&] { return window->session_panel()->status() == core::github_status::session_ready && !window->account_setup()->isVisible(); }, "Start reviewing leaves account setup");
	}
	window->open_repository_addition();
	wait_for([&] { return window->repository_addition_draft()->isVisible() && window->saved_repository_name()->isEnabled(); }, "Settings opens the new-repository card");
	window->saved_repository_name()->setText(QStringLiteral("octo-org/review-repository"));
	window->repository_addition_draft()->findChild<QPushButton*>(QStringLiteral("repositoryAdditionAdd"))->click();
	window->settings()->hide();
	window->choose_home(true);
	const auto first  = QStringLiteral("octo-org/review-repository#17");
	const auto second = QStringLiteral("octo-org/review-repository#18");
	wait_for([&] { return row_of(*window, first).View != nullptr && row_of(*window, second).View != nullptr; }, "the pull requests are listed");

	auto* const overview = window->overview_page();
	const auto  openRow  = [&](const QString& aIdentity) {
		window->choose_home(true);
		wait_for_state([&] {
			const auto row = row_of(*window, aIdentity);
			return row.View && row.View->isVisible() && row.View->isEnabled() && !row.View->visualRect(row.Index).isEmpty();
		},
					   "Home shows the pull request row before the double-click");
		double_click(row_of(*window, aIdentity));
		wait_for_state([&] { return !window->showing_home() && overview->projection() && overview->projection()->Number.value() == aIdentity.section(QLatin1Char('#'), -1).toULongLong(); }, "the requested review is accepted", 120'000);
	};
	const auto open = [&](const QString& aIdentity) {
		openRow(aIdentity);
		window->choose_modality(qt::review_modality::review);
		QApplication::processEvents();
		window->open_review_composition();
		QApplication::processEvents();
	};

	auto* const editor    = window->review_submission_editor_view();
	const auto  submitted = [&] {
		const auto lock = std::scoped_lock{ server->Mutex };
		return server->Submissions;
	};
	const auto drafting = [&] { return editor->shown_draft() && editor->shown_draft()->State == core::review_submission_state::drafting; };
	// [[BPR-2347]]. A wait for Approve that runs out prints the page and the
	// window around it first: once on Windows #18's Approve was not offered
	// while a push held the author's Git lane, and the log said only that.
	const auto ready = [&](const QString& aIdentity, const char* aWhat) {
		open(aIdentity);
		QElapsedTimer waited;
		waited.start();
		const auto offered = [&] { return approve_button(*window) != nullptr && approve_button(*window)->isEnabled(); };
		pump_until(offered, 60000);
		if (!offered()) {
			const auto projection = overview->projection();
			std::cout << "dependable-session:not-offered what=\"" << aWhat << "\" waited_ms=" << waited.elapsed()
					  << " home=" << window->showing_home() << " finishing_at_home=" << window->finishing_at_home()
					  << " shown=" << (projection ? static_cast<unsigned long long>(projection->Number.value()) : 0ULL)
					  << " confirmed=" << editor->confirmed_submissions() << " sent=" << submitted() << '\n';
			observe(*window, "not-offered", waited.elapsed());
		}
		expect(offered(), aWhat);
	};
	// The fixture records the send before the window receives its receipt.
	// The confirmation's queued return to Home must settle before another open.
	const auto awaitReviewFinish = [&](const std::size_t aConfirmedBefore) {
		const auto finished = [&] { return editor->confirmed_submissions() > aConfirmedBefore && !window->finishing_at_home(); };
		pump_until(finished, 10'000);
		return finished();
	};
	QElapsedTimer clock;

	// 1. AC02: work on the shared publication lane (a tour publication or a
	// reply that has not answered) does not hold another review's Approve.
	ready(first, "#17's review page offers Approve");
	observe(*window, "first-ready", 0);
	auto release = access::hold_review_submission_effects(*owner);
	open(second);
	clock.start();
	observe(*window, "second-opened", clock.elapsed());
	pump_until([&] { return approve_button(*window)->isEnabled(); }, 10'000);
	observe(*window, "second-after-wait", clock.elapsed());
	const auto offered             = approve_button(*window)->isEnabled();
	auto       before              = submitted();
	auto       confirmedBefore     = editor->confirmed_submissions();
	auto       finishedWhileShared = false;
	if (offered) {
		approve_button(*window)->click();
		observe(*window, "second-approve-pressed", clock.elapsed());
		finishedWhileShared = awaitReviewFinish(confirmedBefore);
		observe(*window, "second-after-approve", clock.elapsed());
	}
	const auto sentWhileShared = submitted() == before + 1U;
	release();
	expect(offered, "Approve is offered on #18 while the shared publication lane is held");
	expect(sentWhileShared, "Approve on #18 publishes while the shared publication lane is held");
	expect(finishedWhileShared, "#18's confirmation settles while the shared publication lane is held");

	// 2. AC02: #17's own submission still waiting on its lane when the
	// reviewer leaves it for #18. #18's Approve does not wait for it.
	ready(first, "#17's review page offers Approve again");
	release = access::hold_review_submission_lane(*owner);
	approve_button(*window)->click();
	observe(*window, "first-held-approve", 0);
	expect(editor->waiting_panel()->isVisible() && editor->waiting_title_label()->text() == QStringLiteral("Waiting to send your review"),
		   "a submission that cannot start says it is waiting");
	ready(second, "#18's Approve is offered while #17's submission is held");
	before          = submitted();
	confirmedBefore = editor->confirmed_submissions();
	approve_button(*window)->click();
	const auto finishedWhileFirst = awaitReviewFinish(confirmedBefore);
	observe(*window, "second-while-first-held", 0);
	expect(submitted() == before + 1U, "#18 publishes while #17's own submission is held on its lane");
	expect(finishedWhileFirst, "#18's confirmation settles while #17's own submission is held");
	release();

	// 2b. RFC-BPR-0114 AC06 ([[BPR-2065]]): a push in flight. The author's
	// own Git runs on a lane of its own; held as a push waiting on its hooks
	// or the network holds it, a review submission still completes.
	release = access::hold_author_git_lane(*owner);
	ready(second, "#18's Approve is offered while a push is in flight");
	before          = submitted();
	confirmedBefore = editor->confirmed_submissions();
	approve_button(*window)->click();
	const auto finishedWhilePush = awaitReviewFinish(confirmedBefore);
	observe(*window, "second-while-push-held", 0);
	expect(submitted() == before + 1U, "RFC-BPR-0114 AC06: #18 publishes while a push holds the author's Git lane");
	expect(finishedWhilePush, "#18's confirmation settles while a push holds the author's Git lane");
	release();

	// 2c. RFC-BPR-0111 AC07 ([[BPR-2029]]): a draft pull request's creation
	// in flight. Create Draft PR runs on a lane of its own; held as a
	// creation waiting on GitHub holds it, a review submission for another
	// pull request still completes.
	release = access::hold_local_draft_publication_lane(*owner);
	expect(static_cast<bool>(release), "Create Draft PR's lane is composed");
	ready(second, "#18's Approve is offered while a draft pull request's creation is in flight");
	before          = submitted();
	confirmedBefore = editor->confirmed_submissions();
	approve_button(*window)->click();
	const auto finishedWhileCreation = awaitReviewFinish(confirmedBefore);
	observe(*window, "second-while-creation-held", 0);
	expect(submitted() == before + 1U, "RFC-BPR-0111 AC07: #18 publishes while a draft pull request's creation holds its lane");
	expect(finishedWhileCreation, "#18's confirmation settles while a draft pull request's creation holds its lane");
	release();

	// 3. AC03: #18's own submission cannot start. It waits, says for what,
	// and at the bound ends not published with Retry; the summary is kept,
	// and Retry sends it once the obstruction is gone.
	access::set_review_submission_wait_bound(*owner, std::chrono::milliseconds{ 1500 });
	ready(second, "#18's Approve is offered for the bounded course");
	editor->body_editor()->setPlainText(QStringLiteral("Kept across the wait."));
	wait_for([&] { return editor->shown_draft() && editor->shown_draft()->Body == "Kept across the wait."; }, "the summary is in the draft");
	release = access::hold_review_submission_lane(*owner);
	before  = submitted();
	clock.restart();
	approve_button(*window)->click();
	observe(*window, "bounded-pressed", clock.elapsed());
	expect(editor->waiting_panel()->isVisible() && editor->waiting_title_label()->text() == QStringLiteral("Waiting to send your review")
			   && editor->findChild<QLabel*>(QStringLiteral("wholeReviewWaitingFallback"))->text().startsWith(QStringLiteral("Waiting for ")),
		   "the waiting page names what it waits for");
	wait_for([&] { return drafting(); }, "the bounded wait ends the submission", 10'000);
	observe(*window, "bounded-expired", clock.elapsed());
	expect(clock.elapsed() >= 1400, "the submission waited for the bound before ending");
	expect(editor->status_label()->isVisible() && editor->status_label()->text().startsWith(QStringLiteral("Not published. Still waiting for ")),
		   "it ends as not published, saying what it was still waiting for");
	expect(editor->retry_button()->isVisible(), "Retry is offered");
	expect(editor->shown_draft()->Body == "Kept across the wait." && editor->shown_draft()->Disposition == core::review_disposition::approve, "the draft is intact");
	expect(submitted() == before, "nothing was sent");
	release();
	QApplication::processEvents();
	confirmedBefore = editor->confirmed_submissions();
	editor->retry_button()->click();
	const auto retryFinished = awaitReviewFinish(confirmedBefore);
	observe(*window, "bounded-retried", clock.elapsed());
	expect(submitted() == before + 1U, "Retry submits once the obstruction is gone");
	expect(retryFinished, "Retry's confirmation settles before the next review opens");
	access::set_review_submission_wait_bound(*owner, std::chrono::milliseconds{ 20'000 });

	// 4. AC04: a submission superseded while it waits (the window's
	// authority changed) ends when its answer arrives, never left saying
	// it is being submitted.
	ready(second, "#18's Approve is offered for the superseded course");
	release = access::hold_review_submission_lane(*owner);
	approve_button(*window)->click();
	expect(access::invalidate_current_authority(*owner), "the window's authority changes");
	observe(*window, "superseded-invalidated", 0);
	release();
	wait_for([&] { return drafting(); }, "the superseded submission's answer ends it", 10'000);
	observe(*window, "superseded-ended", 0);
	expect(!editor->waiting_panel()->isVisible(), "the page no longer says the review is being submitted");

	// 6. AC06, AC07: a pull request left on its tour's tab (RFC-BPR-0133)
	// with a tour chat open in the drawer does not leak into the next one
	// opened, another or the same again; the remembered filters and the
	// drawer widths are kept.
	// RFC-BPR-0133. A tour is written by the pull request's author alone, and
	// this course's pull requests are other people's (it approves them). The
	// window is told the account opened the one in front, as its read would
	// say of the account's own; the next pull request's read says otherwise.
	const auto leaveOnTour = [&](const QString& aIdentity) {
		open(aIdentity);
		window->set_pull_request_author_case(core::author_case::open_pull_request);
		QApplication::processEvents();
		wait_for([&] { return window->tour_writing_offered() && window->prepare_tour_action()->isEnabled() && !window->tour_editor()->shown().Loading; }, "the author's own pull request offers its tour", 10'000);
		window->open_tour_tab();
		wait_for([&] { return window->tour_tab_shown(); }, "the tour's tab opens", 10'000);
		window->tour_editor()->toggle_side_chat(core::tour_thread{ });
		QApplication::processEvents();
		observe(*window, "left-on-tour", 0);
		const auto tray = window->tray_tabs()->accessibleTabName(window->tray_tabs()->currentIndex());
		std::cout << "dependable-session:observe tray=" << tray.toStdString() << " chat=" << window->tour_editor()->side_chat()->current().has_value() << " tour_tab=" << window->tour_tab_shown() << '\n';
		expect(window->tour_tab_shown() && tray == QStringLiteral("Tour") && window->tour_editor()->side_chat()->current().has_value() && window->tour_editor()->side_chat()->isVisible(), "the pull request is left on its tour's tab with a tour chat open in the drawer");
	};
	const auto fresh = [&](const char* aWhat) {
		std::cout << "dependable-session:observe opened tray=" << window->tray_tabs()->currentIndex() << " chat=" << window->tour_editor()->side_chat()->current().has_value() << " tour_tab=" << window->tour_tab_shown() << '\n';
		expect(window->tray_tabs()->currentIndex() == 0 && !window->tour_editor()->side_chat()->isVisible() && !window->tour_tab_shown(), aWhat);
	};
	open(first);
	QApplication::processEvents();
	const auto filters = window->view_filters();
	const auto width   = window->conversations_drawer()->width();
	leaveOnTour(first);
	open(second);
	QApplication::processEvents();
	fresh("another pull request opens on Comments with no tour's tab and no tour chat");
	expect(window->view_filters() == filters, "the remembered filters are kept");
	std::cout << "dependable-session:observe drawer_width before=" << width << " after=" << window->conversations_drawer()->width() << '\n';
	expect(window->conversations_drawer()->width() == width, "the drawer's width is kept");
	leaveOnTour(second);
	// [[BPR-2609]]. A Home row returns to the review this window holds.
	// The same pull request opened by link still starts fresh (AC06).
	const auto snapshot   = [&] { return access::large_review_snapshot(*owner, owner->windows().front()); };
	const auto reads      = [&] { return access::evidence(*owner).AccountReadCount; };
	const auto shown      = snapshot();
	const auto shownReads = reads();
	openRow(second);
	const auto returned = snapshot();
	expect(shown && returned && shown->Snapshot == returned->Snapshot && reads() == shownReads, "returning to #18 keeps the same review without a read");
	expect(window->tour_tab_shown() && window->tour_editor()->side_chat()->isVisible() && window->tour_editor()->side_chat()->current().has_value(), "returning to #18 keeps its tour tab and chat");
	window->choose_home(true);
	window->home_open_bar()->setText(QStringLiteral("https://github.com/octo-org/review-repository/pull/18"));
	wait_for_state([&] { return window->home_open_bar()->isVisible() && window->home_open_action()->isEnabled(); }, "Home offers to open the link to #18");
	window->home_open_action()->trigger();
	wait_for_state([&] {
		const auto next = snapshot();
		return !window->showing_home() && next && next->PullRequest.Number.value() == 18U && next->Snapshot != shown->Snapshot && reads() > shownReads;
	},
				   "the link opens a fresh snapshot of #18", 120'000);
	window->choose_modality(qt::review_modality::review);
	QApplication::processEvents();
	fresh("the same pull request reopened by link opens on Comments with no tour's tab and no tour chat");

	// 7. [[BPR-2505]]. The owner, 2026-12-04: "When I open a new PR I would
	// like it to always start at the status on overview. Right now it seems
	// to go back to agent if I was on agent in the previous pr I was looking
	// at." Opened from Home on the opening preference (Overview), a pull
	// request shows Overview's drawer on Status whatever the last one was
	// left on, the same one again included (RFC-BPR-0105); while one stays
	// shown it keeps its tab, and a command that asks for a place goes there.
	auto* const statusDrawer   = overview->status_drawer();
	const auto  openOnOverview = [&](const QString& aIdentity) {
		openRow(aIdentity);
		wait_for_state([&] { return window->showing_overview(); }, "the review opens on Overview");
		QApplication::processEvents();
	};
	const auto onStatus = [&](const char* aWhat) {
		std::cout << "dependable-session:observe overview_tab=" << core::stable_name(statusDrawer->current_tab()) << " code_tab=" << core::stable_name(window->code_drawer_tab()) << '\n';
		expect(window->showing_overview() && statusDrawer->current_tab() == qt::overview_drawer_tab::status && statusDrawer->content()->isVisibleTo(window)
				   && window->code_drawer_tab() == core::drawer_tab::comments,
			   aWhat);
	};
	openOnOverview(first);
	onStatus("a pull request opened from Home shows Overview's Status");
	// The reviewer turns Overview's drawer to the Agent by its tab.
	statusDrawer->tabs()->setCurrentIndex(static_cast<int>(qt::overview_drawer_tab::agent));
	QApplication::processEvents();
	expect(statusDrawer->current_tab() == qt::overview_drawer_tab::agent && window->agent_tab()->isVisibleTo(window), "Overview's drawer shows the Agent");
	window->choose_home(true);
	QApplication::processEvents();
	window->choose_home(false);
	QApplication::processEvents();
	expect(window->showing_overview() && statusDrawer->current_tab() == qt::overview_drawer_tab::agent, "Home and back to the pull request still shown keeps its Agent tab");
	openOnOverview(second);
	onStatus("another pull request opens on Overview's Status, not on the Agent the last one was left on");
	window->ask_agent_action()->trigger();
	QApplication::processEvents();
	expect(statusDrawer->current_tab() == qt::overview_drawer_tab::agent, "a command that asks for the Agent still opens it");
	openOnOverview(first);
	onStatus("the first pull request opened again starts on Status too");
	// What a link to the pull request's conversation page does (`pull_request_link_route::conversation_page`).
	window->open_overview_tab(qt::overview_drawer_tab::comments);
	QApplication::processEvents();
	expect(statusDrawer->current_tab() == qt::overview_drawer_tab::comments, "a link to the pull request's conversation still opens Comments");

	// 5. AC05: the log says where each submission waited and how it ended.
	const auto logs = tests::read_diagnostic_logs(root);
	for (const auto* const word : { "action=review_submit_request", "action=review_submit_wait", "submit_subject=review_lane", "action=review_submit_send",
									"action=review_submit_drop", "submit_subject=retired", "action=review_submit_end", "submit_subject=published", "submit_subject=wait_expired" }) {
		if (logs.find(word) == std::string::npos) {
			std::cerr << "dependable-session: log lacks " << word << '\n';
		}
		expect(logs.find(word) != std::string::npos, "the diagnostic log records each request, wait, drop and ending");
	}

	owner->begin_shutdown();
	wait_for([&] { return owner->status().ShutdownComplete; }, "the course drains");
	desktop.reset();
	expect(e2e::remove_course_root(temporary), "the course removes its private root");
	std::cout << "dependable-session-public-path:pass\n";
	return EXIT_SUCCESS;
} catch (const std::exception& aError) {
	std::cerr << "dependable-session-public-path:fail " << aError.what() << '\n';
	return EXIT_FAILURE;
} catch (...) {
	return bpr::tests::failing_exit();
}
