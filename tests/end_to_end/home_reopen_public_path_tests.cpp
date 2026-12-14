// [[BPR-2609]]. Opening from Home the pull request this window already shows
// goes back to it, through the composed application on the fixture GitHub
// server. The owner, 2026-12-11: "Can we make it so that if you open a PR on
// home that is already opened in that window it just goes back to it instead
// of reloading it from scratch".
//
// The reviewer opens #17 from its Home row and reads a file in Review. Then,
// from Home each time, every way a row opens a review: a double-click on its
// queue row, Return on it, the row menu's Open Review, and its Recently
// viewed row's Open and Resume, beside Home's own Return as the control. Each
// goes back to the review in Review on the same file; no pull request read is
// asked, the shown read stays the same snapshot, and nothing is opening.
// Once scrolled into the file, and again while a new comment is written:
// the scroll, then the comment's words, are where they were. Open Review in
// New Window still opens a second window. Nothing reaches a live provider.
#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "account_setup_course.hpp"
#include "bpr/app/profile_desktop.hpp"
#include "bpr/qt/conversation_cards_view.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/github_session_panel.hpp"
#include "bpr/qt/home_list.hpp"
#include "bpr/qt/home_row_delegate.hpp"
#include "bpr/qt/workbench_drawer.hpp"
#include "bpr/qt/workbench_landing.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"

#include <QAction>
#include <QApplication>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QTemporaryDir>

#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <string>

namespace {
	using namespace bpr;
	using bpr::tests::expect;
	using bpr::tests::wait_for_state;
	using access = app::detail::github_application_fixture_access;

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

	/// Pull request reads the fixture server has begun to answer.
	[[nodiscard]] auto pull_request_reads(app::detail::github_read_delay_fixture& aDelay) -> std::size_t
	{
		const std::scoped_lock lock{ aDelay.ReadLogMutex };
		return aDelay.ReadLog.size();
	}

	/// Gives anything a gesture asked for every chance to show: a fixed number
	/// of event-loop turns, never a time.
	void settle()
	{
		for (auto turn = 0; turn < 50; ++turn) {
			QApplication::processEvents();
		}
	}

	[[nodiscard]] auto recent_row(qt::workbench_window& aWindow, const QString& aName) -> int
	{
		auto* const recent = aWindow.home_recent_list();
		for (auto row = 0; recent != nullptr && row < recent->count(); ++row) {
			if (recent->item(row)->text().startsWith(aName)) {
				return row;
			}
		}
		return -1;
	}
} // namespace

auto main(int aArgc, char** aArgv) -> int
try {
	QApplication application{ aArgc, aArgv };
	QApplication::setQuitOnLastWindowClosed(false);
	QTemporaryDir temporary;
	expect(temporary.isValid(), "private home reopen course root");
	const auto root = e2e::private_data_root(temporary).value_or(std::filesystem::path{ });
	expect(!root.empty(), "private desktop root under the canonical storage policy");
	auto delay                     = std::make_shared<app::detail::github_read_delay_fixture>();
	auto options                   = app::detail::github_public_path_fixture_options{ };
	options.ApplicationDataRoot    = root;
	options.RegisteredDeviceCourse = true;
	options.IndependentWindowReads = true;
	options.RepeatReadSessions     = true;
	options.SharedDeviceVault      = app::detail::make_shared_github_fixture_vault();
	options.ReadDelay              = delay;
	options.PersonalDiscovery      = app::detail::github_personal_discovery_fixture{
		.OpenPullRequests = { { .Number = 17U, .Author = "contributor-a", .RequestedUsers = { "octo-reviewer" } } },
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
	wait_for_state([&] { return terminal; }, "profile owner startup completes");
	expect(owner != nullptr, "profile owner admitted");
	owner->show();
	wait_for_state([&] { return owner->windows().size() == 1U; }, "the window is admitted");
	const auto  context = owner->windows().front();
	auto* const window  = owner->window(context);
	window->resize(1280, 800);
	window->activateWindow();

	{
		// The whole account setup, so Home lists the queue rather than the setup.
		auto plan   = e2e::account_setup_driver::plan{ };
		plan.Way    = core::account_setup_way::browser;
		auto driver = e2e::account_setup_driver{ *window, std::move(plan) };
		driver.begin();
		wait_for_state([&] { return window->session_panel()->status() == core::github_status::session_ready && !window->account_setup()->isVisible(); },
					   "Home sign-in reaches an account session and leaves the setup");
	}
	window->open_repository_addition();
	wait_for_state([&] { return window->repository_addition_draft()->isVisible() && window->saved_repository_name()->isEnabled(); }, "Settings opens the new-repository card");
	window->saved_repository_name()->setText(QStringLiteral("octo-org/review-repository"));
	window->repository_addition_draft()->findChild<QPushButton*>(QStringLiteral("repositoryAdditionAdd"))->click();
	window->settings()->hide();
	window->choose_home(true);
	const auto served = QStringLiteral("octo-org/review-repository#17");
	wait_for_state([&] { return row_of(*window, served).View != nullptr; }, "the pull request is listed");
	double_click(row_of(*window, served));
	wait_for_state([&] { return !window->showing_home() && window->session_panel()->status() == core::github_status::pull_request_ready
							 && window->pull_request_refresh().UpdatedAt.has_value(); },
				   "the pull request opens, up to date");

	// The reviewer's place: Review, a file scrolled into, a comment being written.
	auto step  = app::detail::course_modality_step{ };
	step.Needs = app::detail::course_surfaces{ .Comparison = true, .FilesDrawer = true };
	wait_for_state([&] { return access::enter_course_modality(*owner, step) != app::detail::course_modality_result::pending; }, "the course enters Review");
	expect(step.Result == app::detail::course_modality_result::entered, "Review shows the comparison and the Files drawer");
	{
		auto* const drawer = window->files_drawer()->contents_view();
		wait_for_state([&] { return drawer->model() != nullptr && drawer->model()->rowCount() > 0; }, "the Files drawer lists the files");
		auto file = QModelIndex{ };
		for (auto row = 0; row < drawer->model()->rowCount() && !file.isValid(); ++row) {
			const auto index = drawer->model()->index(row, 0);
			if (!drawer->model()->hasChildren(index)) {
				file = index;
			}
		}
		expect(file.isValid(), "the drawer names a file");
		drawer->selectionModel()->setCurrentIndex(file, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
		auto* const shown = window->comparison_surface();
		wait_for_state([&] { return shown->current_result() != nullptr && shown->current_context().has_value() && !shown->geometry_pending(); }, "the file's comparison shows");
	}
	auto* const surface = window->comparison_surface();
	auto*       bar     = static_cast<QScrollBar*>(nullptr);
	for (auto* const candidate : surface->findChildren<QScrollBar*>()) {
		if (candidate->orientation() == Qt::Vertical && candidate->isVisible() && (bar == nullptr || candidate->maximum() > bar->maximum())) {
			bar = candidate;
		}
	}
	if (bar != nullptr) {
		bar->setValue(bar->maximum() / 2);
	}
	settle();
	const auto scrolled = bar != nullptr ? bar->value() : -1;
	const auto selected = [&] { return access::epoch_refresh_identity(*owner).SelectedFile; };
	const auto chosen   = selected();
	expect(chosen.has_value(), "the review holds the file chosen");
	const auto snapshot = access::large_review_snapshot(*owner, context);
	expect(snapshot.has_value(), "the window holds an accepted read");
	const auto reads = pull_request_reads(*delay);
	std::cout << "home-reopen:place file=" << chosen.has_value() << " scroll=" << scrolled << " reads=" << reads << '\n';
	auto* const cards    = window->conversation_panel()->cards();
	auto        drafting = false;
	auto        words    = QString{ };

	const auto go_home = [&](const std::string& aWay) {
		window->home_action()->trigger();
		wait_for_state([&] { return window->showing_home() && window->home_action_returns(); }, aWay + ": Home shows over the review, with Return to it");
		wait_for_state([&] { const auto row = row_of(*window, served); return row.View != nullptr && row.View->isVisible(); },
					   aWay + ": Home lists the pull request's row where the reviewer can reach it");
	};
	const auto back_as_left = [&](const std::string& aWay) {
		wait_for_state([&] { return !window->showing_home(); }, aWay + ": the window goes back to the review");
		settle();
		const auto after = access::large_review_snapshot(*owner, context);
		std::cout << "home-reopen:" << aWay << " reads=" << pull_request_reads(*delay) << " modality=" << static_cast<int>(window->current_modality())
				  << " status=" << static_cast<int>(window->session_panel()->status()) << " same-file=" << (selected() == chosen)
				  << " scroll=" << (bar != nullptr ? bar->value() : -1) << " writing=" << cards->writing_draft() << '\n';
		expect(pull_request_reads(*delay) == reads, aWay + ": no pull request read is asked");
		expect(after.has_value() && after->Snapshot == snapshot->Snapshot, aWay + ": the shown read is the same snapshot");
		expect(window->session_panel()->status() == core::github_status::pull_request_ready && !(window->home_open().has_value() && window->home_open()->State.has_value()),
			   aWay + ": nothing is loading or opening");
		expect(window->current_modality() == qt::review_modality::review, aWay + ": still in Review, not a fresh open's Overview");
		expect(selected() == chosen, aWay + ": on the same file");
		if (drafting) {
			auto* const field = cards->draft_editor();
			expect(cards->writing_draft() && field != nullptr && field->toPlainText() == words, aWay + ": the comment is still being written, with its words");
		} else {
			expect(bar == nullptr || bar->value() == scrolled, aWay + ": scrolled where it was");
		}
	};
	const auto select_row = [&] {
		const auto row = row_of(*window, served);
		expect(row.View != nullptr, "the row is listed");
		row.View->setFocus(Qt::OtherFocusReason);
		row.View->selectionModel()->setCurrentIndex(row.Index, QItemSelectionModel::ClearAndSelect);
		return row;
	};
	const auto every_way = [&](const std::string& aPhase) {
		// The control: Home's own Return, the way back these gestures take.
		go_home(aPhase + " home-return");
		window->home_action()->trigger();
		back_as_left(aPhase + " home-return");

		// A double-click on its queue row.
		go_home(aPhase + " double-click");
		double_click(row_of(*window, served));
		back_as_left(aPhase + " double-click");

		// Return on its queue row.
		go_home(aPhase + " return");
		{
			const auto row = select_row();
			auto       key = QKeyEvent{ QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier };
			QApplication::sendEvent(row.View, &key);
		}
		back_as_left(aPhase + " return");

		// The row menu's Open Review.
		go_home(aPhase + " open-review");
		static_cast<void>(select_row());
		wait_for_state([&] { return window->home_open_review_action()->isEnabled(); }, aPhase + " open-review: Open Review is offered for the row");
		window->home_open_review_action()->trigger();
		back_as_left(aPhase + " open-review");

		// Its Recently viewed row: Open, then Resume.
		for (const auto resume : { false, true }) {
			const auto way = aPhase + (resume ? " recent-resume" : " recent-open");
			go_home(way);
			auto* const recent = window->home_recent_list();
			wait_for_state([&] { return recent_row(*window, served) >= 0 && recent->isVisible(); }, way + ": Recently viewed lists the pull request");
			recent->setCurrentRow(recent_row(*window, served));
			recent->setFocus(Qt::OtherFocusReason);
			auto key = QKeyEvent{ QEvent::KeyPress, Qt::Key_Return, resume ? Qt::ShiftModifier : Qt::NoModifier };
			QApplication::sendEvent(recent, &key);
			back_as_left(way);
		}
	};

	// Scrolled into the file, every way back keeps the scroll.
	every_way("scrolled");

	// Writing a new comment, every way back keeps it.
	const auto draftBody = std::string{ "BPR-2609: a new comment, being written." };
	wait_for_state([&] {
		const auto seeded = access::seed_attended_comment_draft(*owner, core::diff_side::right, draftBody);
		expect(seeded != app::detail::fixture_file_reveal_result::failed, "a new comment can be written on a head line");
		return seeded == app::detail::fixture_file_reveal_result::shown;
	},
				   "a new inline draft holds its text");
	wait_for_state([&] { return cards->writing_draft() && cards->draft_editor() != nullptr; }, "the new comment is written in the drawer");
	cards->draft_editor()->moveCursor(QTextCursor::End);
	cards->draft_editor()->insertPlainText(QStringLiteral(" Half a thought."));
	words    = cards->draft_editor()->toPlainText();
	drafting = true;
	every_way("writing");

	// Open Review in New Window still opens another window, as RFC-BPR-0024
	// lets two windows show one pull request.
	go_home("new-window");
	{
		static_cast<void>(select_row());
		wait_for_state([&] { return window->home_open_review_window_action()->isEnabled(); }, "new-window: Open Review in New Window is offered");
		window->home_open_review_window_action()->trigger();
		wait_for_state([&] { return owner->windows().size() == 2U; }, "new-window: a second window opens");
	}

	owner->begin_shutdown();
	wait_for_state([&] { return owner->status().ShutdownComplete; }, "the course drains");
	desktop.reset();
	expect(e2e::remove_course_root(temporary), "the course removes its private root");
	std::cout << "home-reopen-public-path:pass\n";
	return EXIT_SUCCESS;
} catch (const std::exception& aError) {
	std::cerr << "home-reopen-public-path:fail " << aError.what() << '\n';
	return EXIT_FAILURE;
}
