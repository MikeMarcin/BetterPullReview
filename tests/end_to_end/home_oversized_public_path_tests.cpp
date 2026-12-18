// [[BPR-2048]] [[BPR-2049]] [[BPR-2217]]. One pull request too large to read,
// and reviewed pull requests back for new commits, through the composed
// application on the public-path fixture.
//
// The fixture serves four pull requests asking for my review: #17 with more
// review requests than one page (Home's own read of it is too large) and more
// changed files than GitHub lists (opening it is too large); #18 that I
// approved before commits were pushed; #19 whose approval GitHub dismissed
// when commits were pushed; #4001 ordinary. The course signs in, saves the
// repository and reads Home as a person would: every row is listed and the
// refresh is not failed; #17's row says it is too large; opening #17 shows the
// card that names what was too large, with Open on GitHub and Retry. #18 and
// #19 are in Needs me with their verdict chips and no row action: since
// [[BPR-2217]] Seen and Approve again are the review's (owner, 2026-11-16:
// "its dumb to put that on home, I'm going to look at the new commits from
// within the review"). `--seen` opens #17, approved before commits were
// pushed: the review bar offers Seen beside Compose review ([[BPR-2503]];
// the review page offers none), Seen asks GitHub for nothing and, recorded,
// one press leaves the review as a confirmed Approve does ([[BPR-2249]]):
// Home by default, the pull request with Approve unticked (`--seen-stays`); a
// Seen the store does not keep stays open and says so (`--seen-fails`).
// `--approve-again` opens #17 with its approval dismissed: its review's
// Approve reads Approve again and the bar offers no Seen.
// [[BPR-2513]] `--seen-early` holds #17's read: the bar's Seen shows while it
// is still loading, from what Home's row knows; a press then waits for the
// review, and once it is read Seen reads its comments and closes it to Home.
// With `--attended` the window stays open for the owner's look.
#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "attended_look_quit.hpp"
#include "bpr/app/profile_desktop.hpp"
#include "bpr/qt/github_session_panel.hpp"
#include "bpr/qt/home_list.hpp"
#include "bpr/qt/home_panel.hpp"
#include "bpr/qt/home_refusal.hpp"
#include "bpr/qt/home_row_delegate.hpp"
#include "bpr/qt/review_landing_model.hpp"
#include "bpr/qt/review_submission_editor.hpp"
#include "bpr/qt/workbench_landing.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"

#include <QAbstractButton>
#include <QApplication>
#include <QCheckBox>
#include <QElapsedTimer>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMouseEvent>
#include <QPushButton>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QThread>
#include <QToolButton>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <string>

namespace {
	using namespace bpr;
	using bpr::tests::expect;
	using access = app::detail::github_application_fixture_access;

	/// Waits for `aCondition`; a timeout fails with `aMessage` and, when given,
	/// what `aSaid` reports the window showing then.
	void wait_for(const std::function<bool()>& aCondition, const char* aMessage, const int aTimeoutMs = 60000, const std::function<std::string()>& aSaid = { })
	{
		// RFC-BPR-0136 ([[BPR-2541]]): the ceiling scales with BPR_TEST_TIME_SCALE.
		const auto    ceiling = bpr::tests::scaled_ms(aTimeoutMs);
		QElapsedTimer elapsed;
		elapsed.start();
		while (!aCondition() && elapsed.elapsed() < ceiling) {
			QApplication::processEvents();
			QThread::msleep(1);
		}
		if (!aCondition()) {
			expect(false, aSaid ? std::string{ aMessage } + ": " + aSaid() : std::string{ aMessage });
		}
	}

	struct found_row
	{
		QListView*     View = nullptr;
		QModelIndex    Index;
		qt::home_group Group = qt::home_group::needs_you;
	};

	[[nodiscard]] auto row_of(qt::workbench_window& aWindow, const int aNumber) -> found_row
	{
		for (const auto group : { qt::home_group::needs_you, qt::home_group::waiting_on_others, qt::home_group::following }) {
			auto* const view = aWindow.home_list()->state_view(group);
			for (auto row = 0; view != nullptr && view->model() != nullptr && row < view->model()->rowCount(); ++row) {
				const auto index = view->model()->index(row, 0);
				if (index.data(qt::home_row_role::identity).toString().endsWith(QStringLiteral("#%1").arg(aNumber))) {
					return { view, index, group };
				}
			}
		}
		return { };
	}

	/// What Home holds about one pull request, said when a wait expires.
	[[nodiscard]] auto facts_of(qt::workbench_window& aWindow, const int aNumber) -> std::string
	{
		auto* const landing = aWindow.queue_landing();
		for (auto row = 0; landing != nullptr && row < landing->rowCount(); ++row) {
			const auto item = landing->item_at(landing->index(row, 0));
			if (item && item->Ref.Number == aNumber) {
				return "bucket " + std::to_string(static_cast<int>(item->Bucket)) + ", seen head \"" + item->Facts.SeenHead + "\", head \"" + item->Facts.Waiting.Head + "\", verdict "
					+ std::to_string(static_cast<int>(item->Facts.MyReview.Verdict));
			}
		}
		return "no item";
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

	/// Every labelled action a pointer over the row shows.
	[[nodiscard]] auto hovered_actions(const found_row& aRow) -> QStringList
	{
		const auto point = QPointF{ aRow.View->visualRect(aRow.Index).center() };
		auto       move  = QMouseEvent{ QEvent::MouseMove, point, aRow.View->viewport()->mapToGlobal(point), Qt::NoButton, Qt::NoButton, Qt::NoModifier };
		QApplication::sendEvent(aRow.View->viewport(), &move);
		QApplication::processEvents();
		auto shown = QStringList{ };
		for (auto* const button : aRow.View->viewport()->findChildren<QToolButton*>()) {
			if (button->isVisible() && !button->text().isEmpty()) {
				shown << button->text();
			}
		}
		return shown;
	}
} // namespace

auto main(int aArgc, char** aArgv) -> int
try {
	QApplication application{ aArgc, aArgv };
	QApplication::setQuitOnLastWindowClosed(false);
	QTemporaryDir temporary;
	expect(temporary.isValid(), "private oversized course root");
	const auto root = e2e::private_data_root(temporary).value_or(std::filesystem::path{ });
	expect(!root.empty(), "private desktop root under the canonical storage policy");
	auto options                   = app::detail::github_public_path_fixture_options{ };
	options.ApplicationDataRoot    = root;
	options.RegisteredDeviceCourse = true;
	options.IndependentWindowReads = true;
	options.RepeatReadSessions     = true;
	options.SharedDeviceVault      = app::detail::make_shared_github_fixture_vault();
	const auto arguments           = QApplication::arguments();
	// `--approve-again`: the fixture's own recorded pull request (#17), the
	// one that opens, is the one whose approval GitHub dismissed. `--seen`:
	// it is the one I approved before commits were pushed.
	const auto approveAgain = arguments.contains(QStringLiteral("--approve-again"));
	// [[BPR-2249]]. `--seen-fails`: the first Seen is not kept; `--seen-stays`:
	// Approve's finish choice is unticked. Both are `--seen` courses.
	const auto seenFails  = arguments.contains(QStringLiteral("--seen-fails"));
	const auto seenStays  = arguments.contains(QStringLiteral("--seen-stays"));
	const auto seenCourse = arguments.contains(QStringLiteral("--seen")) || seenFails || seenStays;
	// [[BPR-2513]]. `--seen-early`: the same pull requests, #17's read held.
	const auto seenEarly = arguments.contains(QStringLiteral("--seen-early"));
	auto       delay     = std::make_shared<app::detail::github_read_delay_fixture>();
	if (seenEarly) {
		options.ReadDelay = delay;
	}
	// `--attended`: the owner's look. Every check of the rows as listed runs;
	// the gestures (Seen, opening a review, opening #17) are left to the person.
	const auto attended    = arguments.contains(QStringLiteral("--attended"));
	auto       discovered  = app::detail::github_personal_discovery_fixture{ };
	const auto seenRequest = std::make_shared<std::atomic<bool>>(true);
	if (seenCourse || seenEarly) {
		discovered.OpenPullRequests = {
			{ .Number = 17U, .Author = "contributor-a", .RequestedUsers = { "octo-reviewer" }, .ViewerVerdictBefore = "APPROVED" },
			{ .Number = 18U, .Author = "contributor-b", .RequestedUsers = { "octo-reviewer" }, .ViewerVerdictBefore = "DISMISSED" },
			{ .Number = 19U, .Author = "contributor-c", .RequestedUsers = { "octo-reviewer" } },
			{ .Number = 4001U, .Author = "contributor-d", .RequestedUsers = { "octo-reviewer" } },
		};
		discovered.OpenPullRequests.front().ReviewerRequestsPresent = seenRequest;
	} else if (approveAgain) {
		discovered.OpenPullRequests = {
			{ .Number = 17U, .Author = "contributor-a", .RequestedUsers = { "octo-reviewer" }, .ViewerVerdictBefore = "DISMISSED" },
			{ .Number = 18U, .Author = "contributor-b", .RequestedUsers = { "octo-reviewer" }, .ViewerVerdictBefore = "APPROVED" },
			{ .Number = 19U, .Author = "contributor-c", .RequestedUsers = { "octo-reviewer" } },
			{ .Number = 4001U, .Author = "contributor-d", .RequestedUsers = { "octo-reviewer" } },
		};
	} else {
		discovered.OpenPullRequests = {
			{ .Number = 17U, .Author = "contributor-a", .RequestedUsers = { "octo-reviewer" }, .OversizedRequests = true, .OversizedFiles = true },
			{ .Number = 18U, .Author = "contributor-b", .RequestedUsers = { "octo-reviewer" }, .ViewerVerdictBefore = "APPROVED" },
			{ .Number = 19U, .Author = "contributor-c", .RequestedUsers = { "octo-reviewer" }, .ViewerVerdictBefore = "DISMISSED" },
			{ .Number = 4001U, .Author = "contributor-d", .RequestedUsers = { "octo-reviewer" } },
		};
	}
	options.PersonalDiscovery = std::move(discovered);
	const auto renderAt       = arguments.indexOf(QStringLiteral("--render"));

	app::github_application* owner    = nullptr;
	auto                     terminal = false;
	auto                     desktop  = access::start_desktop(app::detail::github_public_path_fixture::profile_window_restoration_v1, options, [&](auto aResult) {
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
	window->resize(1280, 1000);

	window->home_landing()->primary_button()->click();
	wait_for([&] { return window->session_panel()->status() == core::github_status::session_ready; }, "Home sign-in reaches an account session");
	window->open_repository_addition();
	wait_for([&] { return window->repository_addition_draft()->isVisible() && window->saved_repository_name()->isEnabled(); }, "Settings opens the new-repository card");
	window->saved_repository_name()->setText(QStringLiteral("octo-org/review-repository"));
	window->repository_addition_draft()->findChild<QPushButton*>(QStringLiteral("repositoryAdditionAdd"))->click();
	window->settings()->hide();
	window->choose_home(true);
	const auto discovery = [&] { return access::personal_discovery_evidence(*owner); };
	const auto listed    = [&] {
		return row_of(*window, 17).View != nullptr && row_of(*window, 18).View != nullptr && row_of(*window, 19).View != nullptr && row_of(*window, 4001).View != nullptr;
	};
	wait_for(listed, "Home lists every pull request asking for my review");
	wait_for([&] { return discovery().Status.State != application::queue_discovery_state::refreshing && discovery().Quiescent; }, "Home's first refresh settles");
	// The author withdraws the new request on #17. It stays on Home
	// because its head moved after the review, which is the Seen course.
	seenRequest->store(false);
	// Every row read: a refresh reads each listed pull request on its own.
	window->queue_refresh_action()->trigger();
	wait_for([&] { return discovery().Status.State == application::queue_discovery_state::refreshing; }, "Refresh starts", 10'000);
	wait_for([&] { return discovery().Status.State != application::queue_discovery_state::refreshing && discovery().Quiescent; }, "the refresh settles");

	if (seenEarly) {
		// ---- BPR-2513: Seen from Home's row, before the review is read ------
		const auto row = row_of(*window, 17);
		expect(row.Group == qt::home_group::needs_you && !row.Index.data(qt::home_row_role::verdict).toString().isEmpty(),
			   "my approved pull request back for new commits is in Needs me with its verdict chip");
		auto* const barSeen = window->review_seen_button();
		expect(barSeen != nullptr && !barSeen->isVisible(), "on Home the review bar offers no Seen");
		delay->Milliseconds     = 4000U;
		delay->PageMilliseconds = 250U;
		double_click(row);
		const auto loading = [&] { return window->session_panel()->status() == core::github_status::loading_pull_request; };
		wait_for([&] { return !window->showing_home() && barSeen->isVisible(); }, "the bar's Seen shows while #17 loads", 3'000);
		expect(loading(), "#17 is still loading when Seen shows");
		expect(window->review_seen_action()->isEnabled() && barSeen->text() == QStringLiteral("Seen") && barSeen->toolTip().contains(QStringLiteral("Nothing is submitted to GitHub")),
			   "Seen is offered in the core's words before the review is read: " + barSeen->toolTip().toStdString());
		if (renderAt >= 0) {
			window->grab().save(arguments.value(renderAt + 1) + QStringLiteral("/review-seen-early.png"));
		}
		// Seen is local: it writes nothing to GitHub. Home's own reads are
		// counted while the press waits; once Seen closes the review, coming
		// back to Home reads #17's row again ([[BPR-1848]]), which is Home's
		// read, not Seen's.
		const auto writes = [&] {
			const auto evidence = access::review_mutation_evidence(*owner);
			return evidence.Submissions + evidence.StoredComments + evidence.NativePosts + evidence.FilePosts + evidence.Replies + evidence.Resolutions + evidence.Reactions
				+ evidence.DescriptionWrites + evidence.CommentEditWrites;
		};
		const auto written = writes();
		const auto reads   = discovery().Statistics.Submitted;
		barSeen->click();
		QApplication::processEvents();
		expect(loading(), "#17 is still loading when Seen is pressed");
		expect(discovery().Statistics.Submitted == reads, "a waiting Seen asks GitHub for nothing");
		expect(window->review_seen_held() && barSeen->isVisible() && !window->review_seen_action()->isEnabled(), "a press before the review is read waits, and Seen cannot be pressed twice");
		expect(window->statusBar()->currentMessage() == QStringLiteral("Seen: marking the new commits on octo-org/review-repository#17 seen once its comments are read."),
			   "and says it waits: " + window->statusBar()->currentMessage().toStdString());
		expect(barSeen->toolTip().contains(QStringLiteral("once the pull request's comments are read")), "its tip says it waits: " + barSeen->toolTip().toStdString());
		expect(window->open_pull_request_seen_head().empty() && !window->showing_home(), "nothing is recorded or closed before the review is read");
		delay->Milliseconds     = 0U;
		delay->PageMilliseconds = 0U;
		const auto said         = QStringLiteral("Marked the new commits and comments on octo-org/review-repository#17 seen; your approval stands. Nothing changed on GitHub.");
		wait_for([&] { return window->showing_home() && !window->finishing_at_home(); }, "once read, the waiting Seen leaves the review as Approve does", 30'000,
				 [&] { return window->statusBar()->currentMessage().toStdString(); });
		expect(!window->review_seen_held(), "the press no longer waits");
		expect(window->statusBar()->currentMessage() == said + QStringLiteral(". Closed the review of octo-org/review-repository#17."),
			   "Seen closes the review and shows Home, and says both: " + window->statusBar()->currentMessage().toStdString());
		const auto homeWhy = [&] { return row_of(*window, 17).Index.data(qt::home_row_role::why).toString(); };
		const auto unread  = [&] { return window->conversation_panel()->cards()->unread_post_count(); };
		wait_for([&] { return unread() == 0U && row_of(*window, 17).Group == qt::home_group::following; }, "Seen read every comment, and Home has it in Following", 10'000,
				 [&] { return "Home: " + homeWhy().toStdString() + "; unread: " + std::to_string(unread()); });
		expect(!homeWhy().contains(QStringLiteral("new comment")), "and counts no comment from before Seen as new: " + homeWhy().toStdString());
		std::cerr << "home-oversized: seen-early discovery reads " << reads << " -> " << discovery().Statistics.Submitted << ", GitHub writes " << written << " -> " << writes() << '\n';
		expect(writes() == written, "Seen writes nothing to GitHub");
	} else if (seenCourse || approveAgain) {
		// ---- BPR-2217: the review offers Seen, or reads Approve again -------
		const auto row = row_of(*window, 17);
		expect(row.Group == qt::home_group::needs_you && !row.Index.data(qt::home_row_role::verdict).toString().isEmpty(),
			   "my reviewed pull request back for new commits is in Needs me with its verdict chip");
		expect(!hovered_actions(row).contains(QStringLiteral("Seen")) && !hovered_actions(row).contains(QStringLiteral("Approve again")),
			   "its Home row offers neither Seen nor Approve again");
		double_click(row);
		wait_for([&] { return !window->showing_home() && window->session_panel()->status() == core::github_status::pull_request_ready; }, "the pull request opens");
		auto* const editor = window->review_submission_editor_view();
		if (attended) {
			goto attend;
		}
		// [[BPR-2476]]. The author's comments are new to me. I read one
		// of them; the author then edits it, so it is new again, and Home
		// counts it (a thread I never read has no cursor to be newer than).
		const auto  homeWhy = [&] { return row_of(*window, 17).Index.data(qt::home_row_role::why).toString(); };
		auto* const cards   = window->conversation_panel()->cards();
		const auto  unread  = [&] { return cards->unread_post_count(); };
		const auto  counts  = [&] { return "Home: " + homeWhy().toStdString() + "; unread in Discuss: " + std::to_string(unread()) + "; " + facts_of(*window, 17); };
		if (seenCourse && !seenFails) {
			wait_for([&] { return unread() > 0U; }, "Discuss has the author's comments new", 20'000, counts);
			const auto fresh  = unread();
			const auto thread = std::string{ "PRRT_fixture_reading_review.cpp" };
			expect(access::mark_fixture_read_through(*owner, "review-thread:" + thread, "review-comment:PRRC_fixture_reading_review.cpp"), "one of them is read");
			wait_for([&] { return unread() == fresh - 1U; }, "and Discuss has one fewer new", 20'000, counts);
			access::stage_server_root(*owner, thread, std::string{ "Check the exact retained reading position, and the new one." }, std::nullopt);
			wait_for([&] { return window->github_refresh_action()->isEnabled(); }, "the pull request can be refreshed", 20'000);
			window->github_refresh_action()->trigger();
			wait_for([&] { return unread() == fresh && homeWhy().contains(QStringLiteral("1 new comment")); }, "the author's edit is new again, and Home counts it", 20'000, counts);
		}
		// [[BPR-2503]]. Seen is the review bar's, beside Compose review: one
		// press, no review page. The page offers no Seen.
		auto* const barSeen = window->review_seen_button();
		expect(barSeen != nullptr, "the review bar has a Seen presenter");
		const auto  composeButtons = window->findChildren<QToolButton*>();
		const auto  composeAt      = std::ranges::find_if(composeButtons, [&](QToolButton* const aButton) { return aButton->defaultAction() == window->compose_review_action(); });
		auto* const compose        = composeAt == composeButtons.end() ? nullptr : *composeAt;
		expect(compose != nullptr && compose->isVisible(), "Compose review shows on the review bar");
		window->compose_review_action()->trigger();
		wait_for([&] { return window->review_sheet_open(); }, "its review opens");
		auto* const approve = editor->disposition_button(core::review_disposition::approve);
		if (approve == nullptr || !approve->isVisible()) {
			const auto shown = [&] { return approve != nullptr && approve->isVisible(); };
			for (auto turn = 0; turn < 2000 && !shown(); ++turn) {
				QApplication::processEvents(QEventLoop::AllEvents, 10);
			}
			if (!shown()) {
				std::cerr << "home-oversized: approve=" << (approve != nullptr) << " draft=" << (editor->shown_draft() ? 1 : 0) << " submit_tip=" << editor->submit_action()->toolTip().toStdString()
						  << " status=" << editor->status_label()->text().toStdString() << '\n';
			}
		}
		wait_for([&] { return approve != nullptr && approve->isVisible(); }, "the review's draft is read and its Approve shows", 20'000);
		const auto settled = [&](const QString& aApprove) { return approve->text() == aApprove && editor->followup_label()->isVisible(); };
		// The review page offers no Seen, in any state.
		const auto pageSeen = [&] {
			const auto buttons = editor->findChildren<QAbstractButton*>();
			return editor->findChild<QWidget*>(QStringLiteral("wholeReviewSeen")) != nullptr
				|| std::ranges::any_of(buttons, [](const QAbstractButton* const aButton) { return aButton->isVisible() && aButton->text() == QStringLiteral("Seen"); });
		};
		// A review whose Approve stays disabled says why: the editor's status,
		// the button's own tooltip and the window's status line name what it
		// waits for or what refused the pull request's read.
		const auto approveSays = [&] {
			return "status \"" + editor->status_label()->text().toStdString() + "\", Approve's tooltip \"" + approve->toolTip().toStdString() + "\", pull request "
				+ (window->session_panel()->status() == core::github_status::pull_request_ready ? std::string{ "ready" } : std::string{ "not ready" }) + ", window status \""
				+ window->statusBar()->currentMessage().toStdString() + "\"";
		};
		if (approveAgain) {
			wait_for([&] { return settled(QStringLiteral("Approve again")); }, "a dismissed approval's review reads Approve again", 20'000);
			expect(editor->followup_label()->text().contains(QStringLiteral("dismissed")), "the review says GitHub dismissed my approval: " + editor->followup_label()->text().toStdString());
			expect(!barSeen->isVisible() && !window->review_seen_action()->isEnabled(), "a dismissed approval cannot be seen away: the bar offers no Seen");
			expect(!pageSeen(), "and the review page offers none");
			wait_for([&] { return approve->isEnabled(); }, "Approve again can be submitted once the review's comments are read", 20'000, approveSays);
			expect(approve->toolTip().contains(QStringLiteral("new approval")) && approve->accessibleName() == QStringLiteral("Approve again"),
				   "Approve again says it submits a new approval: " + approve->toolTip().toStdString());
			if (renderAt >= 0) {
				window->grab().save(arguments.value(renderAt + 1) + QStringLiteral("/review-approve-again.png"));
			}
		} else {
			wait_for([&] { return settled(QStringLiteral("Approve")) && barSeen->isVisible(); }, "a standing approval's review bar offers Seen", 20'000);
			expect(!pageSeen(), "the review page offers no Seen");
			expect(barSeen->text() == QStringLiteral("Seen") && barSeen->toolTip().contains(QStringLiteral("Nothing is submitted to GitHub")), "the bar's Seen says it submits nothing");
			expect(barSeen->accessibleName() == QStringLiteral("Seen: mark the new commits seen") && barSeen->accessibleDescription() == barSeen->toolTip(),
				   "its accessible name says which Seen it is: " + barSeen->accessibleName().toStdString());
			expect(barSeen->focusPolicy() != Qt::NoFocus, "it takes keyboard focus");
			const auto composeAtBar = compose->mapTo(window, QPoint{ 0, 0 });
			const auto seenAtBar    = barSeen->mapTo(window, QPoint{ 0, 0 });
			const auto composeEnd   = composeAtBar.x() + compose->width();
			expect(compose->parentWidget() == barSeen->parentWidget() && seenAtBar.x() >= composeEnd && seenAtBar.x() - composeEnd < 24
					   && std::abs((seenAtBar.y() + (barSeen->height() / 2)) - (composeAtBar.y() + (compose->height() / 2))) <= 2,
				   "Seen sits on the review bar just after Compose review");
			wait_for([&] { return approve->isEnabled(); }, "the review's comments are read", 20'000, approveSays);
			expect(editor->followup_label()->text().contains(QStringLiteral("still stands")), "the review says my approval stands: " + editor->followup_label()->text().toStdString());
			// One press, with no review page open.
			window->compose_review_action()->trigger();
			wait_for([&] { return !window->review_sheet_open(); }, "Compose review closes the review page again");
			expect(barSeen->isVisible(), "the bar's Seen stays while the review page is closed");
			// At the window's narrowest the bar still holds Seen whole: the
			// floor follows the bar, so nothing folds into an overflow.
			const auto wide = window->width();
			window->resize(window->minimumWidth(), window->height());
			for (auto turn = 0; turn < 20; ++turn) {
				QApplication::processEvents(QEventLoop::AllEvents, 10);
			}
			const auto seenEnd = barSeen->mapTo(window, QPoint{ barSeen->width(), 0 }).x();
			expect(barSeen->isVisible() && compose->isVisible() && seenEnd <= window->width(),
				   "at the window's narrowest (" + std::to_string(window->width()) + ") Seen and Compose review stay whole on the bar; Seen ends at " + std::to_string(seenEnd));
			window->resize(wide, window->height());
			QApplication::processEvents();
			if (renderAt >= 0) {
				window->grab().save(arguments.value(renderAt + 1) + QStringLiteral("/review-seen.png"));
			}
			const auto reads = discovery().Statistics.Submitted;
			const auto said  = QStringLiteral("Marked the new commits and comments on octo-org/review-repository#17 seen; your approval stands. Nothing changed on GitHub.");
			if (seenFails) {
				// ---- BPR-2249: a Seen the store does not keep stays open ----
				access::refuse_queue_store_writes(*owner, true);
				barSeen->click();
				wait_for([&] { return window->statusBar()->currentMessage().contains(QStringLiteral("not marked seen")); }, "a Seen the store refused says so", 10'000);
				QApplication::processEvents();
				expect(!window->finishing_at_home() && !window->showing_home(), "the pull request stays open");
				expect(window->statusBar()->currentMessage() == QStringLiteral("The new commits were not marked seen. The review stays open; try Seen again."),
					   "and says the commits were not marked seen: " + window->statusBar()->currentMessage().toStdString());
				// The queue reads unavailable until its store keeps a write again;
				// the unkept seen head is withdrawn, so the row has not moved.
				expect(row_of(*window, 17).Group == qt::home_group::needs_you, "Home still has it in Needs me");
				expect(discovery().Statistics.Submitted == reads, "Seen asks GitHub for nothing");
				access::refuse_queue_store_writes(*owner, false);
			} else if (seenStays) {
				// ---- BPR-2249: Approve unticked, Seen stays on the pull request
				auto* const box = window->finish_review_switch(core::review_disposition::approve);
				expect(box != nullptr && box->isChecked(), "Approve goes Home by default");
				box->click();
				wait_for([&] { return window->behaviour().FinishReview.Approve == core::review_finish_return::pull_request; }, "Approve's finish choice is accepted");
				window->settings()->hide();
				barSeen->click();
				wait_for([&] { return window->statusBar()->currentMessage() == said; }, "a recorded Seen says so", 10'000);
				QApplication::processEvents();
				expect(!window->finishing_at_home() && !window->showing_home() && !window->review_sheet_open(),
					   "with Approve unticked, Seen stays on the pull request: " + window->statusBar()->currentMessage().toStdString());
				expect(!window->open_pull_request_seen_head().empty(), "the head I said Seen on is recorded");
				expect(discovery().Statistics.Submitted == reads, "Seen asks GitHub for nothing");
				wait_for([&] { return !barSeen->isVisible(); }, "and the bar offers Seen no more", 10'000);
				// [[BPR-2476]]. Seen is everything here as it stands, the
				// author's reply included: Home counts nothing before it.
				wait_for([&] { return unread() == 0U && row_of(*window, 17).Group == qt::home_group::following; }, "Seen reads every comment, and Home has it in Following", 10'000, counts);
				expect(!homeWhy().contains(QStringLiteral("new comment")), "and counts no comment from before Seen as new: " + counts());
			} else {
				barSeen->click();
				wait_for([&] { return window->finishing_at_home() || window->showing_home(); }, "one press on a recorded Seen leaves the review as Approve does", 10'000);
				wait_for([&] { return !window->finishing_at_home(); }, "the close runs on the next turn");
				expect(window->showing_home() && !window->review_sheet_open()
						   && window->statusBar()->currentMessage() == said + QStringLiteral(". Closed the review of octo-org/review-repository#17."),
					   "Seen closes the review and shows Home, and says both: " + window->statusBar()->currentMessage().toStdString());
				// [[BPR-2476]]. The owner, 2026-12-02: an approval I marked
				// Seen stayed in Needs me, and its row still said "1 new
				// reply". Seen covers the replies it was pressed over.
				wait_for([&] { return unread() == 0U && row_of(*window, 17).Group == qt::home_group::following; }, "Seen reads every comment, and Home has it in Following", 10'000, counts);
				expect(!homeWhy().contains(QStringLiteral("new comment")), "and counts no comment from before Seen as new: " + counts());
			}
			expect(!editor->shown_draft() || editor->shown_draft()->State == core::review_submission_state::drafting, "Seen submitted no review");
			if (renderAt >= 0) {
				window->grab().save(arguments.value(renderAt + 1) + QStringLiteral("/review-seen-up-to-date.png"));
			}
		}
	} else {
		// ---- BPR-2048: one oversized pull request fails nothing ---------------
		expect(discovery().Status.State == application::queue_discovery_state::current, "the refresh with an oversized pull request in it is current, not failed");
		const auto oversized = row_of(*window, 17);
		expect(oversized.Group == qt::home_group::needs_you && oversized.Index.data(qt::home_row_role::why).toString().contains(QStringLiteral("too large to load here; open it on GitHub"), Qt::CaseInsensitive),
			   "the oversized row stays in Needs me and says it is too large: " + oversized.Index.data(qt::home_row_role::why).toString().toStdString());
		expect(!row_of(*window, 4001).Index.data(qt::home_row_role::why).toString().contains(QStringLiteral("too large"), Qt::CaseInsensitive), "the ordinary row loads as ever");

		// ---- BPR-2217: Home keeps the verdict chip, not the action ----------
		for (const auto number : { 18, 19 }) {
			const auto reviewed = row_of(*window, number);
			expect(reviewed.Group == qt::home_group::needs_you && !reviewed.Index.data(qt::home_row_role::verdict).toString().isEmpty(),
				   "a reviewed row back for new commits is in Needs me with its verdict chip");
			expect(reviewed.Index.data(qt::home_row_role::row_action).toString().isEmpty(), "and offers no row action");
			const auto hovered = hovered_actions(reviewed);
			expect(!hovered.contains(QStringLiteral("Seen")) && !hovered.contains(QStringLiteral("Approve again")), "hovering it shows neither Seen nor Approve again");
		}
		if (renderAt >= 0) {
			window->grab().save(arguments.value(renderAt + 1) + QStringLiteral("/home-oversized.png"));
		}
		if (attended) {
			goto attend;
		}

		// ---- BPR-2048: opening the oversized pull request ---------------------
		double_click(row_of(*window, 17));
		auto* const card = window->home_refusal_card();
		wait_for([&] { return card != nullptr && card->isVisible(); }, "opening it shows the card");
		expect(card->heading_label()->text() == QStringLiteral("octo-org/review-repository#17 is too large to open here"), "the card names the pull request: " + card->heading_label()->text().toStdString());
		expect(card->explanation_label()->text().contains(QStringLiteral("3,000")) && card->explanation_label()->text().contains(QStringLiteral("files")),
			   "the card names what was too large: " + card->explanation_label()->text().toStdString());
		const auto offered = card->offered_buttons();
		expect(offered.size() == 2U && offered[0]->text() == QStringLiteral("Open on GitHub") && offered[1]->text() == QStringLiteral("Retry"),
			   "the card offers Open on GitHub, then Retry");
		expect(window->home_list()->row_delegate()->open().Phase == qt::home_row_open_phase::none, "the row does not say the failure again");
		{
			// The card's own controls, laid out: in the order the core gave, each
			// at its own width, Copy details after them and none over another.
			// [[BPR-2541]]. Waited for as laid out, not for 300 ms: under
			// RFC-BPR-0136's contention (seed 3201842015) the layout had not
			// settled by then.
			auto* const copy = card->copy_details_button();
			wait_for([&] { return offered[0]->geometry().right() < offered[1]->geometry().left() && offered[1]->geometry().right() < copy->geometry().left()
							   && offered[1]->width() < card->width() / 3; },
					 "the card's steps sit side by side at their own widths, then Copy details", 20'000, [&] {
						 const auto at = [](const QWidget* aWidget) {
							 return std::to_string(aWidget->geometry().left()) + ".." + std::to_string(aWidget->geometry().right());
						 };
						 return "open " + at(offered[0]) + ", retry " + at(offered[1]) + ", copy " + at(copy) + ", card width " + std::to_string(card->width()); });
		}
		if (renderAt >= 0) {
			window->grab().save(arguments.value(renderAt + 1) + QStringLiteral("/home-oversized-card.png"));
		}
		offered[1]->click();
		wait_for([&] { return window->session_panel()->status() == core::github_status::pull_request_failed && card->isVisible(); }, "Retry asks again and is refused the same way");
	}

attend:
	if (attended) {
		window->resize(1100, 900);
		window->show();
		window->raise();
		e2e::let_the_look_quit(*window);
		std::cout << "HOME_OVERSIZED_ATTENDED_READY: fixture account; no live GitHub reads\n"
				  << std::flush;
		QApplication::exec();
	}
	owner->begin_shutdown();
	wait_for([&] { return owner->status().ShutdownComplete; }, "the course drains");
	desktop.reset();
	expect(e2e::remove_course_root(temporary), "the course removes its private root");
	std::cout << "home-oversized-public-path:pass\n";
	return EXIT_SUCCESS;
} catch (const std::exception& aError) {
	std::cerr << "home-oversized-public-path:fail " << aError.what() << '\n';
	return EXIT_FAILURE;
} catch (...) {
	return bpr::tests::failing_exit();
}
