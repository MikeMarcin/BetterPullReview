// [[BPR-1357]]. Opening a review from Home on a slow network, through the
// composed application. The owner, 2026-10-09: "There's no obvious immediate
// indication you actually tried to open a review if there is real network
// latency on the action." The fixture transport holds a pull request's first
// answers for several seconds. A single click only selects a row ([[BPR-1364]]);
// in the same turn as the double-click or Return the row says it is opening; after the core's wait it names the step and offers Cancel; Cancel
// stops the read on the wire; a failure says why on the row and Retry asks
// again; the Home bar's opening is said in Home's status band, which also
// carries Home's general status. Nothing reaches a live provider.
#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../support/diagnostic_files.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "../support/window_system_mouse.hpp"
#include "account_setup_course.hpp"
#include "bpr/app/profile_desktop.hpp"
#include "bpr/qt/appearance_settings_panel.hpp"
#include "bpr/qt/github_session_panel.hpp"
#include "bpr/qt/home_list.hpp"
#include "bpr/qt/home_row_delegate.hpp"
#include "bpr/qt/home_status_line.hpp"
#include "bpr/qt/pending_veil.hpp"
#include "bpr/qt/review_landing_model.hpp"
#include "bpr/qt/workbench_landing.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"

#include <QAccessible>
#include <QAccessibleEvent>
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPoint>
#include <QPointer>
#include <QPushButton>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <QToolButton>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace {
	using namespace bpr;
	using bpr::tests::expect;

	using bpr::tests::wait_for_state;

	/// Lets the event loop run for a while, as a person waiting would.
	void pause(const int aMilliseconds)
	{
		QElapsedTimer elapsed;
		elapsed.start();
		while (elapsed.elapsed() < aMilliseconds) {
			QApplication::processEvents();
			QThread::msleep(1);
		}
	}

	constexpr auto viewer   = "octo-reviewer";
	constexpr auto served   = 17U;
	constexpr auto failing  = 4001U;
	constexpr auto delay_ms = 3000U;
	/// [[BPR-1679]]. How long the slow network holds each of Home's searches.
	constexpr auto discovery_hold_ms = 10'000U;
	/// [[BPR-1875]]. How long the slow network holds a refresh's retained read.
	constexpr auto retained_hold_ms = 15'000U;
	constexpr auto served_name      = "octo-org/review-repository#17";
	constexpr auto failing_name     = "octo-org/review-repository#4001";

	std::vector<QString>* Announcements = nullptr;

	/// \brief [[BPR-1875]]. The detail of every `github.pull_request.cancelled`
	/// line the profile's diagnostics file holds.
	[[nodiscard]] auto cancelled_details(const std::filesystem::path& aRoot) -> std::vector<std::string>
	{
		auto           result = std::vector<std::string>{ };
		const auto     log    = bpr::tests::read_diagnostic_logs(aRoot);
		constexpr auto event  = std::string_view{ "\"event\":\"github.pull_request.cancelled\"" };
		constexpr auto key    = std::string_view{ "\"detail\":\"" };
		for (auto at = log.find(event); at != std::string::npos; at = log.find(event, at + 1U)) {
			const auto start = log.find(key, at);
			const auto end   = start == std::string::npos ? std::string::npos : log.find('"', start + key.size());
			if (end == std::string::npos) {
				break;
			}
			result.emplace_back(log.substr(start + key.size(), end - start - key.size()));
		}
		return result;
	}

	/// \brief [[BPR-1875]]. Every cancelled read in the file names its cause,
	/// and the causes it names.
	[[nodiscard]] auto cancel_causes(const std::filesystem::path& aRoot) -> std::vector<application::pull_request_cancel_cause>
	{
		auto causes = std::vector<application::pull_request_cancel_cause>{ };
		for (const auto& detail : cancelled_details(aRoot)) {
			const auto cause = application::parse_pull_request_cancel_detail(detail);
			std::cerr << "github.pull_request.cancelled detail=" << detail << '\n';
			expect(cause.has_value(), "every github.pull_request.cancelled line names its cause");
			causes.push_back(*cause);
		}
		return causes;
	}

	void capture(QAccessibleEvent* const aEvent)
	{
		if (Announcements != nullptr && aEvent != nullptr && aEvent->type() == QAccessible::Announcement) {
			const auto* const announcement = static_cast<const QAccessibleAnnouncementEvent*>(aEvent);
			if (announcement->politeness() == QAccessible::AnnouncementPoliteness::Polite) {
				Announcements->push_back(announcement->message());
			}
		}
	}

	/// The Home row with this identity, in whichever state's list holds it.
	struct found_row
	{
		QListView*  View = nullptr;
		QModelIndex Index;
	};

	[[nodiscard]] auto row_of(qt::workbench_window& aWindow, const char* aIdentity) -> found_row
	{
		for (const auto group : { qt::home_group::needs_you, qt::home_group::waiting_on_others, qt::home_group::following }) {
			auto* const view = aWindow.home_list()->state_view(group);
			for (auto row = 0; view != nullptr && view->model() != nullptr && row < view->model()->rowCount(); ++row) {
				const auto index = view->model()->index(row, 0);
				if (index.data(qt::home_row_role::identity).toString() == QString::fromUtf8(aIdentity)) {
					return { view, index };
				}
			}
		}
		return { };
	}

	/// A real click on a row: press and release on its viewport, as a pointer
	/// makes it, with no event loop turn in between or after. [[BPR-1364]]:
	/// with `aDouble`, the double-click a hand makes (press, release, the
	/// double-click, release), which is what opens a row.
	void click(const found_row& aRow, const bool aDouble = false)
	{
		const auto point   = QPointF{ aRow.View->visualRect(aRow.Index).center() };
		const auto global  = aRow.View->viewport()->mapToGlobal(point);
		auto       press   = QMouseEvent{ QEvent::MouseButtonPress, point, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier };
		auto       release = QMouseEvent{ QEvent::MouseButtonRelease, point, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier };
		auto       doubled = QMouseEvent{ QEvent::MouseButtonDblClick, point, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier };
		QApplication::sendEvent(aRow.View->viewport(), &press);
		QApplication::sendEvent(aRow.View->viewport(), &release);
		if (aDouble) {
			QApplication::sendEvent(aRow.View->viewport(), &doubled);
			QApplication::sendEvent(aRow.View->viewport(), &release);
		}
	}

	void double_click(const found_row& aRow)
	{
		click(aRow, true);
	}

	[[nodiscard]] auto row_lines(qt::workbench_window& aWindow, const found_row& aRow) -> QString
	{
		auto option = QStyleOptionViewItem{ };
		option.initFrom(aRow.View);
		option.rect   = aRow.View->visualRect(aRow.Index);
		option.font   = aRow.View->font();
		option.widget = aRow.View;
		// A wrapped line keeps its own spaces at the break, so the lines are
		// joined as they were and read as one sentence.
		return aWindow.home_list()->row_delegate()->line_texts(option, aRow.Index).join(QString{ }).simplified();
	}

	/// [[BPR-1365]]. The ground a row is painted with, in the window's render,
	/// left of the row's text where only its ground and any selection are drawn.
	[[nodiscard]] auto ground(QWidget& aWindow, const std::function<found_row()>& aRow) -> QColor
	{
		struct row_sample
		{
			QPointer<QListView> View;
			QPoint              At;
			QRect               Cell;
			QSize               Viewport;
			bool                Selected;
			bool                Focused;
			bool                Active;
			auto                operator==(const row_sample&) const -> bool = default;
		};
		const auto sample = [&]() -> std::optional<row_sample> {
			const auto row = aRow();
			if (row.View == nullptr || !row.Index.isValid()) {
				return std::nullopt;
			}
			const auto view     = QPointer<QListView>{ row.View };
			const auto selected = view->selectionModel()->isSelected(row.Index);
			const auto focused  = view->hasFocus();
			const auto active   = view->window()->isActiveWindow();
			const auto rect     = view->visualRect(row.Index);
			if (!view || !rect.isValid()) {
				return std::nullopt;
			}
			const auto local = QPoint{ rect.left() + 6, rect.center().y() };
			if (!view->viewport()->visibleRegion().contains(local)) {
				return std::nullopt;
			}
			return row_sample{ view, view->viewport()->mapTo(&aWindow, local), rect, view->viewport()->size(), selected, focused, active };
		};
		auto colour = QColor{ };
		auto frames = 0U;
		auto ready  = false;
		// The capture can settle layout or a refreshed proxy mapping. Locate
		// the row on both sides of it, retaining values rather than an index.
		// A changed position or selection needs a new frame at that position.
		wait_for_state([&] {
			// wait_for rechecks a successful predicate; the captured result
			// is already a value, so keep the first verified frame.
			if (ready) {
				return true;
			}
			const auto before = sample();
			if (!before) {
				return false;
			}
			const auto image = aWindow.grab().toImage();
			++frames;
			const auto after = sample();
			if (!after || !before->View || *before != *after) {
				return false;
			}
			const auto ratio = image.devicePixelRatio();
			const auto at    = QPoint{ static_cast<int>(after->At.x() * ratio), static_cast<int>(after->At.y() * ratio) };
			if (!image.rect().contains(at)) {
				return false;
			}
			colour = image.pixelColor(at);
			ready  = true;
			return true;
		},
					   "the Home row has the same layout and selection across its captured frame");
		if (frames > 1U) {
			std::cerr << "HOME_FRAME_RETAKEN frames=" << frames << '\n';
		}
		return colour;
	}

	void window_system_click(const std::function<found_row()>& aRow)
	{
		// Queue projections and QListView's row layout settle separately.
		// A real mouse target must exist before its native event is sent.
		// Reacquire the identity after every event-loop turn.
		auto elapsed = QElapsedTimer{ };
		elapsed.start();
		auto initialHeight = -1;
		wait_for_state([&] {
			const auto row = aRow();
			if (row.View == nullptr || !row.Index.isValid()) {
				return false;
			}
			if (initialHeight < 0) {
				initialHeight = row.View->viewport()->height();
			}
			const auto at = row.View->visualRect(row.Index).center();
			return row.View->viewport()->visibleRegion().contains(at);
		},
					   "the Home mouse target settles inside the visible viewport");
		if (initialHeight == 0) {
			const auto row = aRow();
			std::cerr << "HOME_LAYOUT_READY waited_ms=" << elapsed.elapsed() << " initial_viewport_height=" << initialHeight
					  << " viewport_height=" << row.View->viewport()->height() << '\n';
		}
		QListView* view = nullptr;
		QPoint     point;
		{
			const auto row = aRow();
			expect(row.View != nullptr && row.Index.isValid(), "the mouse target still names a Home row");
			view  = row.View;
			point = view->visualRect(row.Index).center();
			expect(view->viewport()->visibleRegion().contains(point), "the Home mouse target is inside the visible viewport");
		}
		tests::window_system_clicks(*view->viewport(), QPointF{ point }, 1);
	}

	[[nodiscard]] auto near_colour(const QColor& aActual, const QColor& aExpected, const int aTolerance) -> bool
	{
		return std::abs(aActual.red() - aExpected.red()) <= aTolerance && std::abs(aActual.green() - aExpected.green()) <= aTolerance
			&& std::abs(aActual.blue() - aExpected.blue()) <= aTolerance;
	}

	[[nodiscard]] auto phase(qt::workbench_window& aWindow) -> std::optional<core::home_open_phase>
	{
		const auto& open = aWindow.home_open();
		return open.has_value() && open->State.has_value() ? std::optional{ open->State->Phase } : std::nullopt;
	}
} // namespace

auto main(int aArgc, char** aArgv) -> int
try {
	QApplication application{ aArgc, aArgv };
	QApplication::setQuitOnLastWindowClosed(false);
	const auto renderArgument  = QApplication::arguments().indexOf(QStringLiteral("--render-directory"));
	const auto renderDirectory = renderArgument >= 0 ? QApplication::arguments().value(renderArgument + 1) : QString{ };
	// [[BPR-1875]]. A CLI account, whose discovery reads beside the window's.
	const auto    cliCourse = QApplication::arguments().contains(QStringLiteral("--gh-cli"));
	QTemporaryDir temporary;
	expect(temporary.isValid(), "private home-open course root");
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
	if (cliCourse) {
		options.GithubCliDiscoveryAccounts = std::vector<app::detail::github_public_path_fixture_options::github_cli_discovery_account>{ { .Hostname = "github.com", .Login = viewer } };
	}
	options.PersonalDiscovery = app::detail::github_personal_discovery_fixture{
		.OpenPullRequests = {
			{ .Number = served, .Author = "contributor-a", .RequestedUsers = { viewer } },
			{ .Number = failing, .Author = viewer, .RequestedUsers = { "alice" } },
		},
	};

	app::github_application* owner    = nullptr;
	auto                     terminal = false;
	auto                     desktop  = app::detail::github_application_fixture_access::start_desktop(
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
	auto* const window = owner->window(owner->windows().front());
	window->resize(1100, 760);

	// Signed in, with the repository saved, so Home lists both pull requests.
	// RFC-BPR-0032 amendment r1. Home signs in through the account setup.
	{
		auto plan   = e2e::account_setup_driver::plan{ };
		plan.Way    = cliCourse ? core::account_setup_way::github_cli : core::account_setup_way::browser;
		auto driver = e2e::account_setup_driver{ *window, std::move(plan) };
		driver.begin();
		wait_for_state([&] { return window->session_panel()->status() == core::github_status::session_ready && !window->account_setup()->isVisible(); },
					   "Home sign-in reaches an account session and leaves the setup");
	}
	window->open_repository_addition();
	wait_for_state([&] { return window->repository_addition_draft()->isVisible() && window->saved_repository_name()->isEnabled(); }, "Settings opens the new-repository card");
	window->saved_repository_name()->setText(QStringLiteral("octo-org/review-repository"));
	window->repository_addition_draft()->findChild<QPushButton*>(QStringLiteral("repositoryAdditionAdd"))->click();
	wait_for_state([&] { return !window->repository_addition_draft()->isVisible() && row_of(*window, served_name).View != nullptr && row_of(*window, failing_name).View != nullptr; },
				   "the saved repository's two pull requests are on Home");
	window->settings()->hide();
	window->home_action()->trigger();
	QApplication::processEvents();
	std::cerr << "after saving: band=" << !window->home_status_line()->isHidden() << " status=" << window->home_status_text()->text().toStdString()
			  << " notice=" << window->home_open_notice()->text().toStdString() << " bar=" << window->statusBar()->currentMessage().toStdString() << '\n';
	// [[BPR-2216]]. Saving said what it did in the status bar only: Home has
	// one status place.
	expect(window->home_status_line()->isHidden() && !window->home_status_echoes_bar(),
		   "what was just done is said by the status bar alone");
	window->statusBar()->clearMessage();
	QApplication::processEvents();
	expect(window->showing_home() && window->home_status_line()->isHidden(), "a quiet Home shows no status band");
	expect(!window->home_open().has_value(), "nothing is being opened");

	// ---- [[BPR-1875]] an open from Home is not cancelled by a discovery refresh
	// The owner, 2026-11-05: an open started from Home was cancelled a few
	// seconds after a discovery refresh began, and began again only once that
	// refresh's long retained read had finished. The open's first answers are
	// held, and the refresh's batched read of retained pull requests is held
	// far longer than the open; the refresh begins just after the open, or a
	// few seconds before it.
	const auto refreshBesideOpen = [&](const char* aName, const bool aRefreshFirst) {
		const auto discovery = [&] { return app::detail::github_application_fixture_access::personal_discovery_evidence(*owner); };
		window->choose_home(true);
		QApplication::processEvents();
		wait_for_state([&] { return window->queue_refresh_action()->isEnabled() && discovery().Status.State == application::queue_discovery_state::current && discovery().Quiescent; },
					   "Home is current before the open");
		const auto before           = discovery().Statistics;
		const auto cancelledBefore  = delay->Cancelled.load();
		delay->RetainedMilliseconds = retained_hold_ms;
		const auto refresh          = [&] {
			// [[BPR-2216]]. The open shows its page at once; the reviewer goes
			// back to Home to refresh it.
			if (!window->showing_home()) {
				window->choose_home(true);
				QApplication::processEvents();
			}
			expect(window->queue_refresh_action()->isEnabled(), "Home can refresh");
			window->queue_refresh_action()->trigger();
			wait_for_state([&] { return discovery().Status.State == application::queue_discovery_state::refreshing; }, "the refresh begins");
		};
		if (aRefreshFirst) {
			refresh();
			wait_for_state([&] { return discovery().Statistics.Submitted > before.Submitted; }, "the refresh's retained read is on the wire");
			pause(2000);
		}
		delay->Milliseconds         = delay_ms;
		auto          cancelledSeen = false;
		QElapsedTimer opening;
		opening.start();
		double_click(row_of(*window, aName));
		expect(phase(*window) == core::home_open_phase::opening, "the row opens");
		if (!aRefreshFirst) {
			pause(200);
			refresh();
		}
		// [[BPR-2216]]. Home chosen to refresh while it opened: the review
		// arrives behind Home, with Return.
		wait_for_state([&] {
			cancelledSeen = cancelledSeen || window->session_panel()->status() == core::github_status::pull_request_cancelled;
			return window->session_panel()->status() == core::github_status::pull_request_ready && (!window->showing_home() || window->home_action_returns()); },
					   "the pull request opens", [&] { std::cerr << "status=" << static_cast<int>(window->session_panel()->status()) << " cancelled=" << delay->Cancelled.load() - cancelledBefore << '\n'; },
					   static_cast<int>(2U * retained_hold_ms));
		std::cerr << "opened " << aName << (aRefreshFirst ? " after" : " before") << " a refresh in " << opening.elapsed() << " ms; refreshing="
				  << (discovery().Status.State == application::queue_discovery_state::refreshing) << " submitted=" << discovery().Statistics.Submitted - before.Submitted
				  << " answered=" << discovery().Statistics.Answered - before.Answered << " preempted=" << discovery().Statistics.Preempted - before.Preempted << '\n';
		expect(!cancelledSeen && delay->Cancelled.load() == cancelledBefore, "the open was never cancelled");
		const auto openBound = 4U * delay_ms + 1000U;
		expect(opening.elapsed() < static_cast<qint64>(openBound), "without waiting for the refresh's retained read");
		delay->Milliseconds         = 0U;
		delay->RetainedMilliseconds = 0U;
		wait_for_state([&] { return discovery().Status.State == application::queue_discovery_state::current && discovery().Quiescent; }, "Home's refresh finishes", { }, 30000);
	};
	const auto refreshAfterOpen = [&] {
		refreshBesideOpen(served_name, false);
		refreshBesideOpen(failing_name, true);
	};
	if (cliCourse) {
		// [[BPR-1875]]. A CLI account's discovery reads on lanes of its own.
		refreshAfterOpen();
		owner->begin_shutdown();
		wait_for_state([&] { return owner->status().ShutdownComplete; }, "the course drains");
		{
			const std::scoped_lock lock{ delay->ReadLogMutex };
			const auto&            reads = delay->ReadLog;
			using logged_read            = app::detail::github_read_delay_fixture::logged_read;
			expect(std::ranges::count(reads, "GetPullRequest", &logged_read::Operation) >= 2
					   && std::ranges::count(reads, "GetRepository", &logged_read::Operation) == 0,
				   "both CLI opens use the embedded base repository while Home refreshes");
		}
		desktop.reset();
		expect(cancel_causes(root).empty(), "no pull request read was cancelled");
		expect(e2e::remove_course_root(temporary), "the course removes its private root");
		std::cout << "home-open-feedback-cli-public-path:pass\n";
		return EXIT_SUCCESS;
	}

	std::vector<QString> announcements;
	Announcements       = &announcements;
	const auto previous = QAccessible::installUpdateHandler(capture);

	const auto renders = [&](const QString& aName) {
		if (renderDirectory.isEmpty()) {
			return;
		}
		expect(QDir{ }.mkpath(renderDirectory), "render directory exists");
		const auto mode = owner->status().ProfileMode;
		expect(window->grab().save(renderDirectory + QStringLiteral("/%1-%2.png").arg(QString::fromUtf8(core::stable_name(mode)), aName)), "render saved");
	};
	const auto modes = std::array{ core::appearance_mode::light, core::appearance_mode::dark };

	// [[BPR-1365]]. The owner, accepting BPR-1364: "Separate problem: the color
	// of recent is the same as the color of selected." Home over the open #17:
	// the composition marks Recently viewed's #17 as the open review, the
	// queue's #17 says it too, neither is drawn with the selection's fill, and
	// Home shows one selection, in the list that last took the keyboard.
	const auto reviewingCourse = [&](const QString& aName) {
		auto* const recent    = window->home_recent_list();
		const auto  servedQ   = QString::fromUtf8(served_name);
		const auto  recentRow = [&] {
			for (auto row = 0; row < recent->count(); ++row) {
				if (recent->item(row)->data(qt::home_row_role::identity).toString() == servedQ) {
					return row;
				}
			}
			return -1;
		};
		// [[BPR-1843]]. The open review is Home's Active review card, above
		// the lists; its Recently viewed row is an ordinary row, with no
		// Reviewing tag and no Resume chip.
		wait_for_state([&] { return recentRow() >= 0; }, "Recently viewed lists the open review");
		for (auto row = 0; row < recent->count(); ++row) {
			expect(!recent->item(row)->data(qt::home_row_role::reviewing).toBool() && recent->item(row)->data(qt::home_row_role::row_action).toString().isEmpty()
					   && recent->item(row)->data(qt::home_row_role::icon_action).toString() == QStringLiteral("Open on GitHub"),
				   "no Recently viewed row is tagged Reviewing or offers Resume; each offers Open on GitHub");
		}
		{
			auto* const landing = window->home_landing();
			expect(landing->state() == qt::landing_state::back_to_review && landing->isVisible() && landing->caption_label()->isVisible()
					   && landing->title_label()->text() == QString::fromUtf8(served_name)
					   && landing->accessibleName() == QStringLiteral("Active review"),
				   "the Active review card names the open review");
		}
		// The owner's capture: the queue's #17 selected beside the open #17. A
		// click is made in the active window, as a hand's is, on the rows Home
		// shows once it has settled.
		window->activateWindow();
		wait_for_state([&] { return window->isActiveWindow(); }, "the window is active");
		for (auto turn = 0; turn < 20; ++turn) {
			QApplication::processEvents();
		}
		window->home_list()->ensureWidgetVisible(recent);
		QApplication::processEvents();
		// A click or render can publish a refreshed queue projection. Its proxy
		// mappings may then be replaced, so retain the identity, never an index.
		const auto queued        = [&] { return row_of(*window, served_name); };
		const auto recentEntry   = [&] { return found_row{ recent, recent->model()->index(recentRow(), 0) }; };
		const auto queueSelected = [&] {
			const auto row = queued();
			return row.View->selectionModel()->isSelected(row.Index);
		};
		{
			const auto current = queued();
			const auto failed  = row_of(*window, failing_name);
			expect(current.View != nullptr && current.View->isVisible() && failed.View != nullptr, "both pull requests are on Home");
			expect(current.Index.data(qt::home_row_role::reviewing).toBool() && !failed.Index.data(qt::home_row_role::reviewing).toBool(),
				   "the queue's row of the open pull request says so, and no other");
			expect(current.Index.data(Qt::AccessibleDescriptionRole).toString().startsWith(qt::home_reviewing_description()),
				   "and says it to assistive technology");
		}
		window_system_click(queued);
		expect(!phase(*window).has_value() && window->showing_home(), "the click only selects");
		expect(queueSelected() && recent->selectedItems().isEmpty(),
			   "the queue's row is Home's one selection; Recently viewed selects nothing");
		// [[BPR-2515]]. The selection is the row delegate's own ground, on
		// which the row keeps its state colours.
		const auto queuedView      = queued().View;
		const auto queuedSelection = qt::home_selection_ground(queuedView->palette(), QPalette::Active, queuedView->hasFocus(),
															   dynamic_cast<qt::home_row_delegate*>(queuedView->itemDelegate())->state_colours());
		const auto selectedGround  = ground(*window, queued);
		if (!near_colour(selectedGround, queuedSelection, 6)) {
			std::cerr << "HOME_SELECTION_COLOUR actual=" << selectedGround.name().toStdString()
					  << " expected=" << queuedSelection.name().toStdString() << " tolerance=6 selected=" << queueSelected() << '\n';
		}
		expect(near_colour(selectedGround, queuedSelection, 6), "the selected row is the selection's ground");
		expect(!near_colour(ground(*window, recentEntry), queuedSelection, 6), "the open review is not painted in the selection's ground");
		expect(near_colour(ground(*window, recentEntry), recent->palette().color(QPalette::Active, QPalette::Base), 6),
			   "the open review's Recently viewed row keeps the list's ground");
		renders(aName);

		// The selection follows the keyboard to Recently viewed and back.
		window_system_click(recentEntry);
		expect(!phase(*window).has_value() && recent->item(recentRow())->isSelected() && !queued().View->selectionModel()->hasSelection(),
			   "a click on Recently viewed moves the one selection there");
		const auto recentSelection = qt::home_selection_ground(recent->palette(), QPalette::Active, recent->hasFocus(),
															   dynamic_cast<qt::home_row_delegate*>(recent->itemDelegate())->state_colours());
		expect(near_colour(ground(*window, recentEntry), recentSelection, 6), "selected, the open review is the selection's ground");
		renders(aName + QStringLiteral("-recent-selected"));
		window_system_click(queued);
		expect(queueSelected() && recent->selectedItems().isEmpty(), "and back to the queue");
	};

	delay->Milliseconds = delay_ms;
	delay->FailNumber   = failing;
	for (const auto mode : modes) {
		window->appearance_settings()->choose_mode(mode);
		wait_for_state([&] { return owner->status().ProfileMode == mode; }, "the rendered appearance is accepted");
		window->settings()->hide();
		// Home is a toggle: with a review open behind it, triggering it while
		// Home shows would leave Home. The course asks for Home itself.
		window->choose_home(true);
		QApplication::processEvents();
		expect(window->showing_home(), "each appearance starts on Home");
		// [[BPR-2609]]. The review the last appearance opened is closed, so
		// the row opens #17 afresh: a row of the review this window shows
		// goes back to it and reads nothing.
		if (window->home_action_returns()) {
			window->close_review();
			wait_for_state([&] { return !window->home_action_returns() && window->session_panel()->status() != core::github_status::pull_request_ready; },
						   "the open review closes before the next appearance");
		}

		// [[BPR-1381]]. Where Home's list begins: nothing Home says or offers
		// may move it under the pointer.
		const auto listTop = [&] { return window->home_list()->mapTo(window->home_page(), QPoint{ }).y(); };
		const auto barTop  = [&] { return window->home_open_frame()->mapTo(window->home_page(), QPoint{ }).y(); };
		QApplication::processEvents();
		const auto quietList = listTop();
		const auto quietBar  = barTop();
		// [[BPR-1505]]. The public Home row's changes, age and comments
		// stay aligned while its opening action appears and disappears.
		const auto rowFacts = [&](const char* aIdentity = served_name) {
			const auto found  = row_of(*window, aIdentity);
			auto       option = QStyleOptionViewItem{ };
			option.initFrom(found.View);
			option.rect   = found.View->visualRect(found.Index);
			option.font   = found.View->font();
			option.widget = found.View;
			return window->home_list()->row_delegate()->facts_rect(option, found.Index);
		};
		const auto quietFacts = rowFacts();
		expect(!quietFacts.isEmpty(), "the composed Home row has change facts to align");
		const auto factsAligned = [&] { return rowFacts().left() == quietFacts.left() && rowFacts().right() == quietFacts.right(); };
		renders(QStringLiteral("row-idle"));

		// ---- a single click only selects ([[BPR-1364]]) -------------------
		const auto servedRow    = [&] { return row_of(*window, served_name); };
		const auto delayedFirst = delay->Delayed.load();
		click(servedRow());
		QApplication::processEvents();
		expect(!phase(*window).has_value() && window->showing_home() && delay->Delayed.load() == delayedFirst,
			   "a single click on a row asks GitHub for nothing and stays on Home");
		{
			const auto current = servedRow();
			expect(current.View->currentIndex() == current.Index && current.View->selectionModel()->isSelected(current.Index),
				   "a single click makes the row current and highlighted");
		}
		expect(!row_lines(*window, servedRow()).contains(QStringLiteral("Opening")), "a selected row does not say it is opening");

		// ---- the same turn as the double-click -----------------------------
		double_click(servedRow());
		// No event loop turn has run since the release.
		expect(phase(*window) == core::home_open_phase::opening, "in the same turn as the double-click, the core's opening reaches the window");
		expect(window->home_list()->row_delegate()->open().Identity == QString::fromUtf8(served_name)
				   && window->home_list()->row_delegate()->open().Phase == qt::home_row_open_phase::opening,
			   "in the same turn as the double-click, the double-clicked row is the open row");
		// [[BPR-2216]]. A row Home lists opens its page at once; Home pressed
		// while it loads shows the row still saying so.
		expect(!window->showing_home(), "in the same turn as the double-click, the pull request's page is shown");
		window->choose_home(true);
		QApplication::processEvents();
		expect(row_lines(*window, servedRow()).contains(QStringLiteral("Opening #17…")), "Home over the opening, the row says Opening #17…");
		expect(window->home_list()->open_view() == servedRow().View, "the double-clicked row's own list carries it");
		expect(window->showing_home() && window->home_status_line()->isHidden(), "the row says it, so the band adds nothing");
		wait_for_state([&] { return delay->Delayed.load() > delayedFirst; }, "the read reaches the slow transport");
		QApplication::processEvents();
		// [[BPR-1843]] [[BPR-2216]]. The opening is the Active review, the card
		// under the bar, and the list follows it.
		{
			auto* const landing    = window->home_landing();
			const auto  cardBottom = landing->mapTo(window->home_page(), QPoint{ }).y() + landing->height();
			expect(barTop() == quietBar && landing->state() == qt::landing_state::back_to_review && listTop() >= cardBottom,
				   "a row opening keeps the bar, and the Active review card names it above the list; list " + std::to_string(quietList) + " -> " + std::to_string(listTop()) + " landing state " + std::to_string(static_cast<int>(window->home_landing()->state())) + " visible " + std::to_string(window->home_landing()->isVisible()));
		}
		expect(factsAligned(), "opening keeps the Home row's facts aligned");
		renders(QStringLiteral("row-opening"));

		// A second double-click is the same request.
		const auto request = window->home_open()->State->Request;
		double_click(row_of(*window, served_name));
		expect(window->home_open()->State->Request == request, "a second double-click on the row being opened asks for nothing");

		// ---- after the wait: the step, and Cancel --------------------------
		wait_for_state([&] { return phase(*window) == core::home_open_phase::waiting; }, "after the core's wait the opening is waiting", { }, 3000);
		QApplication::processEvents();
		auto* const action = window->home_list()->open_action();
		expect(action->isVisible() && action->text() == QStringLiteral("Cancel") && action->accessibleName() == QStringLiteral("Cancel opening %1").arg(QString::fromUtf8(served_name)),
			   "the row offers Cancel, named for its pull request");
		expect(factsAligned() && action->geometry().right() < rowFacts().left(), "Cancel is left of the changes and history, which keep their alignment");
		expect(row_lines(*window, row_of(*window, served_name)).contains(QStringLiteral("Opening #17: asking GitHub for the pull request…")),
			   "the row names the step it is on");
		expect(std::ranges::any_of(announcements, [](const QString& aText) { return aText.startsWith(QStringLiteral("Opening octo-org/review-repository#17: ")) && aText.endsWith(QStringLiteral("Cancel is available.")); }),
			   "the step and Cancel are announced politely");
		renders(QStringLiteral("row-waiting"));

		// ---- Cancel ---------------------------------------------------------
		const auto cancelledBefore = delay->Cancelled.load();
		action->click();
		wait_for_state([&] { return !window->home_open().has_value() && delay->Cancelled.load() > cancelledBefore; }, "Cancel stops the read on the wire and Home is quiet again");
		expect(window->showing_home() && window->session_panel()->status() == core::github_status::pull_request_cancelled, "a cancelled opening stays on Home");
		expect(!action->isVisible() && window->home_list()->row_delegate()->open().Phase == qt::home_row_open_phase::none, "the row is itself again");
		expect(factsAligned(), "cancelling keeps the Home row's facts aligned");
		expect(!row_lines(*window, row_of(*window, served_name)).contains(QStringLiteral("Opening")), "the row says why it is listed again");

		// ---- a failure on its row, and Retry -------------------------------
		const auto failingFacts = rowFacts(failing_name);
		double_click(row_of(*window, failing_name));
		expect(phase(*window) == core::home_open_phase::opening && window->home_list()->row_delegate()->open().Identity == QString::fromUtf8(failing_name), "the failing row is opening at once");
		wait_for_state([&] { return phase(*window) == core::home_open_phase::failed; }, "the failing read fails after its wait", { }, 15000);
		QApplication::processEvents();
		expect(window->showing_home() && action->isVisible() && action->text() == QStringLiteral("Retry"), "the failed row offers Retry");
		const auto retryFacts = rowFacts(failing_name);
		expect(retryFacts.left() == failingFacts.left() && retryFacts.right() == failingFacts.right() && action->geometry().right() < retryFacts.left(),
			   "Retry is left of the failed row's facts and keeps their alignment");
		std::cerr << "failed row: " << row_lines(*window, row_of(*window, failing_name)).toStdString() << " reason=" << static_cast<int>(window->home_open()->State->Reason) << " delayed=" << delay->Delayed.load() << " failed=" << delay->Failed.load() << " recording=" << app::detail::github_application_fixture_access::evidence(*owner).RecordingFailure << '\n';
		expect(row_lines(*window, row_of(*window, failing_name)).contains(QStringLiteral("Couldn't open #4001. The GitHub host could not be reached.")),
			   "the failed row says why, in its own words");
		expect(window->home_open_notice()->isHidden(), "the row says the failure, so the line under the bar does not");
		renders(QStringLiteral("row-failed"));
		const auto failedRequest = window->home_open()->State->Request;
		action->click();
		expect(phase(*window) == core::home_open_phase::opening && window->home_open()->State->Request != failedRequest,
			   "Retry asks for the same pull request again, in the same turn");
		wait_for_state([&] { return phase(*window) == core::home_open_phase::failed; }, "the retried read fails again", { }, 15000);

		// ---- the Home bar: said in the status band --------------------------
		// [[BPR-2216]]. Measured from where Home stands now: a review let go
		// for the failed opening has taken its card with it.
		QApplication::processEvents();
		const auto bandList = listTop();
		window->home_open_bar()->setText(QStringLiteral("https://github.com/octo-org/review-repository/pull/18"));
		window->home_open_action()->trigger();
		expect(phase(*window) == core::home_open_phase::opening, "the bar's opening is decided in the same turn");
		expect(!window->home_status_line()->isHidden() && window->home_status_line()->tone() == qt::home_status_tone::busy
				   && window->home_open_notice()->text() == QStringLiteral("Opening octo-org/review-repository#18…"),
			   "with no row for it, Home's status band says the bar's opening at once");
		QApplication::processEvents();
		auto* const activity = window->home_open_frame()->findChild<QWidget*>(QStringLiteral("homeOpenActivity"));
		expect(activity != nullptr && activity->isVisible(), "the bar says in the bar that what it was given is opening");
		expect(listTop() == bandList && barTop() == quietBar, "the band docked at Home's foot moves neither the bar nor the list; list " + std::to_string(bandList) + " -> " + std::to_string(listTop()) + " bar " + std::to_string(quietBar) + " -> " + std::to_string(barTop()) + " landing " + std::to_string(static_cast<int>(window->home_landing()->state())) + " visible " + std::to_string(window->home_landing()->isVisible()));
		expect(window->home_status_line()->mapTo(window->home_page(), QPoint{ }).y() > listTop(), "the band stands under the list");
		wait_for_state([&] { return phase(*window) == core::home_open_phase::waiting; }, "the bar's opening waits", { }, 3000);
		QApplication::processEvents();
		expect(window->home_open_cancel_button()->isVisible() && window->home_open_notice()->text().startsWith(QStringLiteral("Opening octo-org/review-repository#18: ")),
			   "the band names the step and offers Cancel");
		renders(QStringLiteral("bar-waiting"));
		window->home_open_cancel_button()->click();
		wait_for_state([&] { return !window->home_open().has_value(); }, "the band's Cancel stops the bar's opening");
		QApplication::processEvents();
		expect(window->home_status_line()->isHidden(), "a cancelled opening leaves the band quiet");
		expect(activity->isHidden(), "and the bar quiet");

		// ---- Home's general status: the status bar's alone ([[BPR-2216]]) ----
		// The owner, 2026-11-16: "there are still 2 differnet places status
		// messages appear. They just toggle back and forth now which is
		// terrible." What was just done, a hovered action's help and a problem
		// are the status bar's; the band shows none of them and never hides
		// the status bar.
		window->statusBar()->showMessage(QStringLiteral("Added octo-org/review-repository."), 0);
		QApplication::processEvents();
		expect(window->home_status_line()->isHidden() && window->statusBar()->currentMessage() == QStringLiteral("Added octo-org/review-repository.")
				   && !window->home_status_echoes_bar() && window->statusBar()->isVisible(),
			   "what was just done is said by the status bar, which stays shown");
		expect(listTop() == bandList && barTop() == quietBar, "a notice moves neither the bar nor the list");
		renders(QStringLiteral("status-notice"));
		window->statusBar()->showMessage(window->queue_refresh_action()->statusTip(), 0);
		QApplication::processEvents();
		expect(window->home_status_line()->isHidden() && window->statusBar()->isVisible(), "a hovered action's help is the status bar's, not a box on Home");
		window->set_agent_workspaces_unavailable(true);
		window->statusBar()->clearMessage();
		QApplication::processEvents();
		expect(window->home_status_line()->isHidden() && window->status_label()->text().contains(QStringLiteral("Disposable agent workspaces are unavailable")),
			   "a problem the window has is said in the status bar");
		renders(QStringLiteral("status-problem"));
		window->set_agent_workspaces_unavailable(false);
		QApplication::processEvents();
		expect(window->home_status_line()->isHidden(), "a quiet Home shows no band");
		renders(QStringLiteral("idle"));

		// ---- Return opens in the same turn, and the pull request opens -----
		QListView* keyedView = nullptr;
		{
			const auto keyed = servedRow();
			keyedView        = keyed.View;
			keyedView->setCurrentIndex(keyed.Index);
		}
		keyedView->setFocus(Qt::OtherFocusReason);
		{
			auto key = QKeyEvent{ QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier };
			QApplication::sendEvent(keyedView, &key);
		}
		expect(phase(*window) == core::home_open_phase::opening && window->home_list()->row_delegate()->open().Identity == QString::fromUtf8(served_name)
				   && window->home_list()->row_delegate()->open().Phase == qt::home_row_open_phase::opening && !window->showing_home(),
			   "in the same turn as Return, the row is opening and its page is shown ([[BPR-2216]])");
		wait_for_state([&] { return !window->showing_home() && window->session_panel()->status() == core::github_status::pull_request_ready; }, "the slow read opens the pull request", { }, 20000);
		expect(!window->home_open().has_value(), "a loaded read leaves nothing for Home to say");
		window->home_action()->trigger();
		QApplication::processEvents();
		// [[BPR-1843]]. The bar stays where it was. The lists stay too while a
		// review was already open; the first review opened brings the Active
		// review card above them, and they follow it.
		{
			auto* const landing    = window->home_landing();
			const auto  cardBottom = landing->mapTo(window->home_page(), QPoint{ }).y() + landing->height();
			expect(landing->state() == qt::landing_state::back_to_review && landing->isVisible() && barTop() == quietBar
					   && (listTop() == quietList || (listTop() > quietList && listTop() >= cardBottom)),
				   "Home over the open review offers the Active review card under the bar, which stays where it was; list "
					   + std::to_string(quietList) + " -> " + std::to_string(listTop()) + ", card bottom " + std::to_string(cardBottom));
		}
		reviewingCourse(QStringLiteral("reviewing"));
	}
	// [[BPR-1365]]. The high-contrast themes, over the same open review.
	delay->Milliseconds = 0U;
	for (const auto mode : { core::appearance_mode::high_contrast_light, core::appearance_mode::high_contrast_dark }) {
		window->appearance_settings()->choose_mode(mode);
		wait_for_state([&] { return owner->status().ProfileMode == mode; }, "the rendered appearance is accepted");
		window->settings()->hide();
		window->choose_home(true);
		QApplication::processEvents();
		expect(window->showing_home(), "each appearance shows Home over the open review");
		reviewingCourse(QStringLiteral("reviewing"));
	}

	// ---- [[BPR-1679]] an open asked for while Home is still loading goes first
	// The owner, 2026-10-20: "When I'm on the home and it's still loading prs,
	// if i double click to open a PR, even though its greyed out, it should
	// give that action priority. Right now it seems like it queues behind the
	// home load before it goes to open the PR". Home's searches are held far
	// longer than an open takes; the double-clicked pull request opens while
	// they would still be held, and Home's refresh resumes and finishes after.
	{
		const auto discovery = [&] { return app::detail::github_application_fixture_access::personal_discovery_evidence(*owner); };
		delay->FailNumber    = 0U;
		window->choose_home(true);
		QApplication::processEvents();
		// [[BPR-1848]]. Coming back to Home reads the row left first; the
		// course starts once that read has ended.
		wait_for_state([&] { return window->queue_refresh_action()->isEnabled() && discovery().Status.State == application::queue_discovery_state::current && discovery().Quiescent; },
					   "Home's refresh is available and Home is current");
		const auto before            = discovery().Statistics;
		delay->DiscoveryMilliseconds = discovery_hold_ms;
		window->queue_refresh_action()->trigger();
		// Two retained pull requests are read first, in one batched read
		// ([[BPR-1680]]), then the repository's two searches, which the slow
		// network holds.
		wait_for_state([&] { return discovery().Statistics.Submitted >= before.Submitted + 3U; }, "Home's refresh reaches its searches");
		pause(300);
		expect(discovery().Status.State == application::queue_discovery_state::refreshing && discovery().Statistics.Answered == before.Answered + 1U,
			   "Home is still loading, its searches held on the wire");
		// [[BPR-1848]]. Its rows are no longer greyed while it loads.
		// [[BPR-2216]]: the status bar alone says Home refreshes.
		wait_for_state([&] { return !window->pending_veils().HomeList->busy() && (window->refresh_freshness_label()->text().startsWith(QStringLiteral("Refreshing")) || window->refresh_freshness_label()->text().startsWith(QStringLiteral("Updating"))); }, "and only the status bar says it is refreshing", { }, 3000);
		QElapsedTimer opening;
		opening.start();
		double_click(row_of(*window, failing_name));
		expect(phase(*window) == core::home_open_phase::opening, "a row opens at once while Home loads");
		expect(app::detail::github_application_fixture_access::personal_discovery_evidence(*owner).Statistics.Preempted == before.Preempted + 2U,
			   "in the same turn, Home's two reads in flight give way");
		wait_for_state([&] { return !window->showing_home() && window->session_panel()->status() == core::github_status::pull_request_ready; },
					   "the pull request opens", { }, static_cast<int>(2U * discovery_hold_ms));
		std::cerr << "opened while Home loaded in " << opening.elapsed() << " ms\n";
		expect(opening.elapsed() < static_cast<qint64>(discovery_hold_ms / 2U), "without waiting behind Home's searches");
		expect(discovery().Status.State == application::queue_discovery_state::refreshing, "Home's refresh is still running");
		delay->DiscoveryMilliseconds = 0U;
		wait_for_state([&] { return discovery().Status.State == application::queue_discovery_state::current; }, "Home's refresh resumes and finishes", { }, 30000);
		const auto after = discovery().Statistics;
		expect(after.Resubmitted == before.Resubmitted + 2U && after.Failed == before.Failed && after.CancelledRequests == before.CancelledRequests,
			   "the searches that gave way were asked again, and nothing failed");
		expect(discovery().Quiescent, "and discovery is quiet once it has");
	}

	refreshAfterOpen();

	static_cast<void>(QAccessible::installUpdateHandler(previous));
	Announcements       = nullptr;
	delay->Milliseconds = 0U;
	owner->begin_shutdown();
	wait_for_state([&] { return owner->status().ShutdownComplete; }, "the course drains");
	desktop.reset();
	// [[BPR-1875]]. The reads this course cancelled were the ones Cancel
	// stopped, and the file says so.
	{
		const auto causes = cancel_causes(root);
		expect(!causes.empty() && std::ranges::all_of(causes, [](const auto aCause) { return aCause == application::pull_request_cancel_cause::reviewer; }),
			   "the only reads cancelled were the ones Home's Cancel stopped, named as the reviewer's");
	}
	expect(e2e::remove_course_root(temporary), "the course removes its private root");
	std::cout << "home-open-feedback-public-path:pass\n";
	return EXIT_SUCCESS;
} catch (const std::exception& aError) {
	std::cerr << "home-open-feedback-public-path:fail " << aError.what() << '\n';
	return EXIT_FAILURE;
}
