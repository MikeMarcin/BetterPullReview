// RFC-BPR-0138 ([[BPR-2552]]), AC04 and AC05 through the composed application
// on the public-path fixture, which answers the babysat read. The course signs
// in, saves the repository and babysits one pull request of mine, and the
// profile's own timer runs the cycles: starting sends nothing, the first read
// records what it found and raises nothing, a required check that then fails
// posts one notification whose title and body are exactly the category,
// repository, number and check (no text of the pull request), the standing
// failure is not told again, each cycle is one request, and a click on the
// notification opens that pull request in the window.
#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "account_setup_course.hpp"
#include "bpr/app/profile_desktop.hpp"
#include "bpr/application/babysitting_host.hpp"
#include "bpr/qt/github_session_panel.hpp"
#include "bpr/qt/home_list.hpp"
#include "bpr/qt/home_row_delegate.hpp"
#include "bpr/qt/workbench_landing.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"

#include <QApplication>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QPushButton>
#include <QStatusBar>
#include <QSystemTrayIcon>
#include <QTemporaryDir>
#include <QTimer>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <iostream>
#include <memory>
#include <string>

namespace {
	using namespace bpr;
	using bpr::tests::expect;
	using bpr::tests::wait_for_state;
	using access = app::detail::github_application_fixture_access;

	// The recorded pull request, so its click can open it: the fixture serves
	// it as mine, with the facts of a row waiting on review.
	constexpr std::int64_t babysat_number = 17;
} // namespace

auto main(int aArgc, char** aArgv) -> int
try {
	QApplication application{ aArgc, aArgv };
	QApplication::setQuitOnLastWindowClosed(false);
	QTemporaryDir temporary;
	expect(temporary.isValid(), "private babysitting course root");
	const auto root = e2e::private_data_root(temporary).value_or(std::filesystem::path{ });
	expect(!root.empty(), "private desktop root under the canonical storage policy");
	auto options                        = app::detail::github_public_path_fixture_options{ };
	options.ApplicationDataRoot         = root;
	options.RegisteredDeviceCourse      = true;
	options.IndependentWindowReads      = true;
	options.RepeatReadSessions          = true;
	options.SharedDeviceVault           = app::detail::make_shared_github_fixture_vault();
	options.CaptureBabysatNotifications = true;
	auto delay                          = std::make_shared<app::detail::github_read_delay_fixture>();
	options.ReadDelay                   = delay;
	options.PersonalDiscovery           = app::detail::github_personal_discovery_fixture{ };
	const auto failed                   = std::make_shared<std::atomic<bool>>(false);
	options.PersonalDiscovery->OpenPullRequests.push_back({
		.Number      = static_cast<std::uint32_t>(babysat_number),
		.Author      = "octo-reviewer",
		.CheckFailed = failed,
		.NextMove    = app::detail::github_personal_discovery_fixture::next_move_facts{ .Decision = "REVIEW_REQUIRED", .MergeState = "BLOCKED" },
	});
	options.PersonalDiscovery->OpenPullRequests.push_back({ .Number = 4000U, .Author = "contributor-a", .RequestedUsers = { "octo-reviewer" } });
	for (auto& pull : app::detail::home_next_move_fixture_pull_requests("octo-reviewer")) {
		options.PersonalDiscovery->OpenPullRequests.push_back(std::move(pull));
	}

	app::github_application* owner    = nullptr;
	auto                     terminal = false;
	auto                     desktop  = access::start_desktop(app::detail::github_public_path_fixture::profile_window_restoration_v1, options, [&](auto aResult) {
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

	auto ready = e2e::account_setup_driver{ *window, e2e::account_setup_driver::plan{ .Way = core::account_setup_way::browser } };
	window->home_landing()->primary_button()->click();
	wait_for_state([&] { return window->session_panel()->status() == core::github_status::session_ready && !window->account_setup()->isVisible(); },
				   "Home sign-in reaches an account session");
	ready.stop();
	window->open_repository_addition();
	wait_for_state([&] { return window->repository_addition_draft()->isVisible() && window->saved_repository_name()->isEnabled(); }, "Settings opens the new-repository card");
	window->saved_repository_name()->setText(QStringLiteral("octo-org/review-repository"));
	window->repository_addition_draft()->findChild<QPushButton*>(QStringLiteral("repositoryAdditionAdd"))->click();
	window->settings()->hide();
	window->choose_home(true);
	const auto discovery = [&] { return access::personal_discovery_evidence(*owner); };
	wait_for_state([&] { return discovery().Statistics.Answered != 0U && discovery().Status.State != application::queue_discovery_state::refreshing && discovery().Quiescent; },
				   "Home's first refresh settles");

	auto* const host  = access::babysitting(*owner);
	auto* const timer = access::babysitting_timer(*owner);
	auto* const tray  = access::babysitting_tray(*owner);
	expect(host != nullptr && timer != nullptr && tray != nullptr, "the profile composes babysitting with its own timer and tray");
	const auto babysat = [&] { return access::babysat_notifications(*owner); };
	const auto cycle   = [&](const std::uint64_t aReads) {
		timer->setInterval(0);
		timer->start();
		wait_for_state([&] { return host->statistics().Reads >= aReads && host->quiescent(); }, "babysat read " + std::to_string(aReads) + " completes", std::chrono::milliseconds{ 30'000 });
	};

	// [[BPR-2553]]. Babysit from Home's row menu, on my open pull request.
	const auto ref    = core::pull_request_ref{ .Host = "github.com", .Account = "octo-reviewer", .Repository = "octo-org/review-repository", .Number = babysat_number };
	const auto select = [&](const std::int64_t aNumber) {
		for (const auto group : { qt::home_group::needs_you, qt::home_group::my_pull_requests, qt::home_group::waiting_on_others }) {
			auto* const view = window->home_list()->state_view(group);
			for (auto row = 0; view != nullptr && row < view->model()->rowCount(); ++row) {
				const auto index = view->model()->index(row, 0);
				if (index.data(qt::home_row_role::identity).toString().endsWith(QStringLiteral("#%1").arg(aNumber))) {
					view->setFocus();
					view->setCurrentIndex(index);
					QApplication::processEvents();
					return;
				}
			}
		}
		expect(false, "row #" + std::to_string(aNumber) + " is on Home");
	};
	auto* const babysit = window->home_babysit_action();
	expect(window->home_row_menu()->actions().contains(babysit) && window->home_row_menu()->actions().contains(window->pause_babysitting_action()),
		   "the row menu holds Babysit and Pause Babysitting");
	select(babysat_number);
	expect(babysit->isVisible() && babysit->isEnabled() && babysit->text() == QStringLiteral("Babysit"), "my open pull request offers Babysit");
	babysit->trigger();
	expect(core::babysat(host->state(), ref), "Babysit starts babysitting it");
	expect(babysit->text() == QStringLiteral("Stop Babysitting") && window->pause_babysitting_action()->isVisible(), "the row now offers Stop Babysitting, and Pause shows");
	expect(core::babysat(window->babysitting().State, ref), "the window shows what the profile holds");

	// Another author's pull request is not offered Babysit.
	select(4000);
	expect(!babysit->isVisible(), "another author's pull request offers no Babysit");

	// Starting sends nothing: the next cycle reads it.
	// The first read records what it found and raises nothing.
	cycle(1U);
	expect(host->statistics().Requests == 1U && host->statistics().Failed == 0U, "one batched request for the account's cycle");
	expect(babysat().empty() && host->statistics().Raised == 0U, "the first read raises nothing");
	expect(host->scheduled() == std::optional<std::uint32_t>{ 300U }, "nothing runs, so the next cycle is 300 seconds away");

	// A required check fails: one notification, metadata only.
	failed->store(true);
	cycle(2U);
	const auto posted = babysat();
	expect(posted.size() == 1U, "a raise posts one notification, got " + std::to_string(posted.size()));
	expect(posted[0].first == "Babysat pull requests: octo-org/review-repository #17", "the title is the category, repository and number: " + posted[0].first);
	expect(posted[0].second == "Failing: build-linux", "the body names the failed check: " + posted[0].second);
	expect(host->statistics().Requests == 2U, "one request per cycle");

	// The same standing reason does not notify again.
	cycle(3U);
	expect(babysat().size() == 1U && host->statistics().Requests == 3U, "a standing failure is not told twice");

	// A click opens that pull request.
	expect(window->shown_pull_request() != std::optional<core::pull_request_ref>{ ref }, "the pull request is not open yet");
	emit tray->messageClicked();
	wait_for_state([&] { const auto shown = window->shown_pull_request(); return shown && shown->Repository == ref.Repository && shown->Number == ref.Number; },
				   "the notification's click opens the babysat pull request", [&] {
					   const auto& state  = host->state();
					   const auto  found  = std::ranges::find(state.PullRequests, ref, &core::babysat_pull_request::Ref);
					   const auto  shown  = window->shown_pull_request();
					   std::cout << "BABYSAT_CLICK looked=" << (found != state.PullRequests.end() && found->LastLookedAt.has_value())
								 << " shown=" << (shown ? shown->Repository + "#" + std::to_string(shown->Number) : std::string{ "none" }) << " home=" << window->showing_home()
								 << " status=" << static_cast<int>(window->session_panel()->status()) << " notice=" << window->home_open_notice()->text().toStdString() << '\n'; });

	// [[BPR-2553]]. The Pull Request menu offers Stop Babysitting on it.
	auto* const menuBabysit = window->babysit_pull_request_action();
	wait_for_state([&] { return menuBabysit->isEnabled() && menuBabysit->text() == QStringLiteral("Stop Babysitting"); }, "the Pull Request menu offers Stop Babysitting");
	menuBabysit->trigger();
	expect(!core::babysat(host->state(), ref) && menuBabysit->text() == QStringLiteral("Babysit"), "Stop Babysitting from the Pull Request menu ends it");

	// A ninth is refused, with the reason.
	window->choose_home(true);
	for (std::int64_t number = 4030; number <= 4037; ++number) {
		select(number);
		babysit->trigger();
	}
	expect(core::babysat_count(host->state()) == 8U, "eight are babysat");
	select(4038);
	babysit->trigger();
	expect(core::babysat_count(host->state()) == 8U && !core::babysat(host->state(), core::pull_request_ref{ ref.Host, ref.Account, ref.Repository, 4038 }), "a ninth is refused");
	const auto said = window->statusBar()->currentMessage();
	expect(said.startsWith(QStringLiteral("Could not babysit octo-org/review-repository#4038: ")) && said.contains(QStringLiteral("8")), "the refusal says why: " + said.toStdString());

	owner->begin_shutdown();
	wait_for_state([&] { return owner->status().ShutdownComplete; }, "the course drains");
	desktop.reset();
	expect(e2e::remove_course_root(temporary), "the course removes its private root");
	std::cout << "babysitting-public-path:pass\n";
	return EXIT_SUCCESS;
} catch (const std::exception& aError) {
	std::cerr << "babysitting-public-path:fail " << aError.what() << '\n';
	return EXIT_FAILURE;
} catch (...) {
	std::cerr << "babysitting-public-path:fail unknown\n";
	return EXIT_FAILURE;
}
