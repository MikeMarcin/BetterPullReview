// [[BPR-2557]]. The owner, 2026-12-09: "why does the babysitting section take
// a long while to load in on home when the app starts? why can't it show
// immediately and if its missing some data show a placeholder loading thing
// like we do elsewhere in the app". The course babysits one pull request of
// mine, quits, holds every GitHub read on the restart and measures when the
// Babysitting section and its line appear against when the first reads end:
// the stored babysat set is on Home before any read completes.
// The owner, 2026-12-17: "I should be able to remove something from
// babysitting once it's merged. Right now it seems that it's just stuck
// there." Before it quits the course also babysits #21, which GitHub then
// merges: the read ends its babysitting, its line says Merged, and the
// line's menu offers Remove from Babysitting in Stop Babysitting's place.
// Remove takes the line and its log off Home and the profile, and the
// restart, from what the profile stored, lists #17 alone.
#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "account_setup_course.hpp"
#include "bpr/app/profile_desktop.hpp"
#include "bpr/application/babysitting_host.hpp"
#include "bpr/qt/github_session_panel.hpp"
#include "bpr/qt/home_babysitting_section.hpp"
#include "bpr/qt/home_list.hpp"
#include "bpr/qt/home_panel.hpp"
#include "bpr/qt/pending_veil.hpp"
#include "bpr/qt/settings_window.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"

#include <QAction>
#include <QApplication>
#include <QElapsedTimer>
#include <QImage>
#include <QLineEdit>
#include <QMenu>
#include <QPixmap>
#include <QPointer>
#include <QPushButton>
#include <QStatusBar>
#include <QTemporaryDir>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <string>

namespace {
	using namespace bpr;
	using bpr::tests::expect;
	using bpr::tests::wait_for_state;
	using access = app::detail::github_application_fixture_access;

	constexpr std::int64_t babysat_number = 17;
	// Babysat, then merged and removed before the restart.
	constexpr std::int64_t merged_number = 21;
	// Every read the restart makes is held this long.
	constexpr std::uint32_t held_milliseconds = 3'000U;
} // namespace

auto main(int aArgc, char** aArgv) -> int
try {
	QApplication application{ aArgc, aArgv };
	QApplication::setQuitOnLastWindowClosed(false);
	QTemporaryDir temporary;
	expect(temporary.isValid(), "private babysitting startup course root");
	const auto root = e2e::private_data_root(temporary).value_or(std::filesystem::path{ });
	expect(!root.empty(), "private desktop root under the canonical storage policy");
	auto options                       = app::detail::github_public_path_fixture_options{ };
	options.ApplicationDataRoot        = root;
	options.RegisteredDeviceCourse     = true;
	options.IndependentWindowReads     = true;
	options.RepeatReadSessions         = true;
	options.SharedDeviceVault          = app::detail::make_shared_github_fixture_vault();
	options.GithubCliDiscoveryAccounts = std::vector<app::detail::github_public_path_fixture_options::github_cli_discovery_account>{ { .Hostname = "github.com", .Login = "octo-reviewer" } };
	const auto delay                   = std::make_shared<app::detail::github_read_delay_fixture>();
	options.ReadDelay                  = delay;
	options.PersonalDiscovery          = app::detail::github_personal_discovery_fixture{ };
	options.PersonalDiscovery->OpenPullRequests.push_back({
		.Number   = static_cast<std::uint32_t>(babysat_number),
		.Author   = "octo-reviewer",
		.NextMove = app::detail::github_personal_discovery_fixture::next_move_facts{ .Decision = "REVIEW_REQUIRED", .MergeState = "BLOCKED" },
	});
	const auto merged = std::make_shared<std::atomic<bool>>(false);
	options.PersonalDiscovery->OpenPullRequests.push_back({
		.Number        = static_cast<std::uint32_t>(merged_number),
		.Author        = "octo-reviewer",
		.NextMove      = app::detail::github_personal_discovery_fixture::next_move_facts{ .Decision = "APPROVED", .MergeState = "CLEAN" },
		.BabysatMerged = merged,
	});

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
	auto* window = owner->window(owner->windows().front());
	{
		auto driver = e2e::account_setup_driver{ *window, e2e::account_setup_driver::plan{ .Way = core::account_setup_way::github_cli } };
		driver.begin();
		wait_for_state([&] { return window->session_panel()->status() == core::github_status::session_ready && !window->account_setup()->isVisible(); },
					   "Home accepts the GitHub CLI account");
	}
	window->open_repository_addition();
	wait_for_state([&] { return window->repository_addition_draft()->isVisible() && window->saved_repository_name()->isEnabled(); }, "Settings opens the new-repository card");
	window->saved_repository_name()->setText(QStringLiteral("octo-org/review-repository"));
	window->repository_addition_draft()->findChild<QPushButton*>(QStringLiteral("repositoryAdditionAdd"))->click();
	window->settings()->hide();
	window->choose_home(true);
	const auto discovery = [&] { return access::personal_discovery_evidence(*owner); };
	wait_for_state([&] { return discovery().Statistics.Answered != 0U && discovery().Status.State != application::queue_discovery_state::refreshing && discovery().Quiescent; },
				   "Home's first refresh settles");

	const auto ref  = core::pull_request_ref{ .Host = "github.com", .Account = "octo-reviewer", .Repository = "octo-org/review-repository", .Number = babysat_number };
	auto*      host = access::babysitting(*owner);
	expect(!host->apply(application::babysitting_intent{ .Gesture = application::babysitting_gesture::start, .Ref = ref, .Authored = true, .Open = true, .Title = "Babysat for the restart" }),
		   "#17 is babysat");
	wait_for_state([&] { return host->statistics().Reads >= 1U && host->quiescent(); }, "its first babysat read ends and is stored", std::chrono::milliseconds{ 30'000 });

	// #21 is babysat and then merged on GitHub; the read that finds it merged
	// ends its babysitting by itself.
	{
		const auto mergedRef = core::pull_request_ref{ .Host = ref.Host, .Account = ref.Account, .Repository = ref.Repository, .Number = merged_number };
		const auto holds     = [&](const core::babysitting_state& aState) { return std::ranges::any_of(aState.PullRequests, [&](const auto& aPullRequest) { return aPullRequest.Ref == mergedRef; }); };
		const auto lineOf    = [&](const std::int64_t aNumber) -> std::optional<std::size_t> {
			const auto& lines = window->babysitting_section()->lines();
			const auto  found = std::ranges::find_if(lines, [aNumber](const qt::home_babysat_line& aLine) { return aLine.Ref.Number == aNumber; });
			return found == lines.end() ? std::nullopt : std::optional{ static_cast<std::size_t>(found - lines.begin()) };
		};
		expect(!host->apply(application::babysitting_intent{ .Gesture = application::babysitting_gesture::start, .Ref = mergedRef, .Authored = true, .Open = true, .Title = "Merged while babysat" }),
			   "#21 is babysat");
		wait_for_state([&] { return host->quiescent() && std::ranges::all_of(host->state().PullRequests, [](const auto& aPullRequest) { return aPullRequest.Memory.Baseline; }); },
					   "#21's first babysat read records what holds", std::chrono::milliseconds{ 30'000 });
		merged->store(true);
		static_cast<void>(host->apply(application::babysitting_intent{ .Gesture = application::babysitting_gesture::check_now }));
		wait_for_state([&] { return host->quiescent() && !core::babysat(host->state(), mergedRef); }, "the read that finds #21 merged ends its babysitting", std::chrono::milliseconds{ 30'000 });
		auto* const section = window->babysitting_section();
		expect(section != nullptr, "Home has its Babysitting section");
		wait_for_state([&] {
			const auto line = lineOf(merged_number);
			return line && section->lines()[*line].Ended && section->lines()[*line].Move == QStringLiteral("Merged");
		},
					   "#21's line says Merged and stays while its log is kept");
		auto* const menu   = section->line_menu();
		auto* const stop   = menu->findChild<QAction*>(QStringLiteral("homeBabysatLineStop"));
		auto* const remove = menu->findChild<QAction*>(QStringLiteral("homeBabysatLineRemove"));
		expect(stop != nullptr && remove != nullptr, "the line's menu holds Stop Babysitting and Remove from Babysitting");
		const auto babysatLine = lineOf(babysat_number);
		expect(babysatLine && section->show_line_menu(*babysatLine, QPoint{ 10, 10 }), "#17's menu opens");
		menu->hide();
		expect(stop->isVisible() && stop->isEnabled() && !remove->isVisible(), "a babysat line offers Stop Babysitting");
		const auto mergedLine = lineOf(merged_number);
		expect(mergedLine && section->show_line_menu(*mergedLine, QPoint{ 10, 10 }), "#21's menu opens");
		menu->hide();
		expect(remove->isVisible() && remove->isEnabled() && !stop->isVisible() && remove->text() == QStringLiteral("Remove from Babysitting"), "the merged line offers Remove from Babysitting");
		remove->trigger();
		wait_for_state([&] { return !lineOf(merged_number).has_value(); }, "Remove takes the merged line off Home");
		expect(!holds(host->state()) && !holds(window->babysitting().State), "and the pull request and its log off the profile");
		expect(core::babysat(host->state(), ref) && lineOf(babysat_number).has_value(), "#17 stays babysat and listed");
		const auto said = window->statusBar()->currentMessage();
		expect(said == QStringLiteral("Removed octo-org/review-repository#21 from Babysitting with its log. Nothing changed on GitHub."), "the window says what was removed: " + said.toStdString());
		wait_for_state([&] { return host->quiescent(); }, "the removal is stored");
	}

	auto* const quit = window->findChild<QAction*>(QStringLiteral("quitProfilesAction"));
	expect(quit != nullptr && quit->isEnabled(), "Quit is available");
	quit->trigger();
	wait_for_state([&] { return desktop->is_quiescent(); }, "Quit drains the profile");
	auto retired = QPointer<qt::settings_window>{ desktop->profiles_settings() };
	desktop.reset();
	wait_for_state([&] { return retired.isNull(); }, "the old desktop releases the profile");

	// The restart: every GitHub read is held, so nothing it reads can be what
	// puts the section on Home.
	delay->Milliseconds          = held_milliseconds;
	delay->DiscoveryMilliseconds = held_milliseconds;
	delay->RetainedMilliseconds  = held_milliseconds;
	delay->RefreshMilliseconds   = held_milliseconds;
	// Every account read, the account's own check included, costs a round
	// trip as `gh`'s does, here a long one.
	delay->EveryReadMilliseconds = 330U;
	delay->EveryReadEverywhere   = true;
	owner                        = nullptr;
	terminal                     = false;
	auto clock                   = QElapsedTimer{ };
	clock.start();
	desktop = access::start_desktop(app::detail::github_public_path_fixture::profile_window_restoration_v1, options, [&](auto aResult) {
		terminal = true;
		if (aResult) {
			owner = *aResult;
		}
	});
	wait_for_state([&] { return terminal && owner != nullptr; }, "the profile restarts");
	owner->show();
	wait_for_state([&] { return !owner->windows().empty(); }, "the restored window is admitted");
	window = owner->window(owner->windows().front());
	window->choose_home(true);
	host = access::babysitting(*owner);
	expect(host != nullptr && std::ranges::none_of(host->state().PullRequests, [](const auto& aPullRequest) { return aPullRequest.Ref.Number == merged_number; }),
		   "the merged pull request removed before the quit stays removed");

	// The startup's timeline, each moment the first event-loop turn it holds.
	auto       seen = std::map<std::string, qint64>{ };
	const auto mark = [&](const std::string& aName, const bool aNow) {
		if (aNow && !seen.contains(aName)) {
			seen.emplace(aName, clock.elapsed());
		}
	};
	const auto panel   = [&] { return window->home_list()->babysitting_panel(); };
	const auto section = [&] { return window->babysitting_section(); };
	const auto line    = [&] { return section() != nullptr && !section()->lines().empty() && section()->lines().front().Ref == ref; };
	const auto veil    = [&] { return section() != nullptr ? qt::pending_veil::find(*section(), QStringLiteral("babysittingPendingVeil")) : nullptr; };
	const auto render  = qEnvironmentVariable("BPR_BABYSITTING_STARTUP_RENDER");
	const auto capture = [&](const QString& aName) {
		if (!render.isEmpty()) {
			static_cast<void>(window->grab().save(render + QLatin1Char('/') + aName, "PNG"));
		}
	};
	wait_for_state(
		[&] {
			mark("window shown", window->isVisible());
			mark("babysitting state on the window", core::babysat(window->babysitting().State, ref));
			mark("section line", line());
			mark("section on Home", panel() != nullptr && panel()->isVisibleTo(window) && line());
			mark("My pull requests on Home", window->home_list()->state_panel(qt::home_group::my_pull_requests) != nullptr && window->home_list()->state_panel(qt::home_group::my_pull_requests)->isVisibleTo(window));
			// The application's loading look over the stored lines, past its
			// reveal, while the account is still being checked.
			if (veil() != nullptr && (veil()->look() == core::pending_look::refreshing || veil()->look() == core::pending_look::refreshing_slow) && window->session_panel()->status() != core::github_status::session_ready && !seen.contains("section under the loading look")) {
				mark("section under the loading look", true);
				capture(QStringLiteral("babysitting-startup-waiting.png"));
			}
			mark("account session ready", window->session_panel()->status() == core::github_status::session_ready);
			mark("first babysat read ends", host != nullptr && host->statistics().Reads >= 1U);
			mark("first discovery answer", discovery().Statistics.Answered != 0U);
			mark("line has its move", line() && section()->lines().front().Move != QStringLiteral("Reading") && !section()->lines().front().Move.isEmpty());
			if (seen.contains("line has its move") && seen.contains("account session ready") && veil() != nullptr && veil()->look() == core::pending_look::ready && !seen.contains("section loaded")) {
				mark("section loaded", true);
			}
			return seen.size() == 11U;
		},
		"the restart's timeline completes",
		[&] {
			for (const auto& [name, at] : seen) {
				std::cerr << "SEEN " << at << " ms " << name << '\n';
			}
			std::cerr << "status=" << static_cast<int>(window->session_panel()->status()) << " reads=" << (host != nullptr ? host->statistics().Reads : 0U) << '\n';
		},
		std::chrono::milliseconds{ 60'000 });
	auto order = std::vector<std::pair<qint64, std::string>>{ };
	for (const auto& [name, at] : seen) {
		order.emplace_back(at, name);
	}
	std::ranges::sort(order);
	for (const auto& [at, name] : order) {
		std::cout << "STARTUP_TIMELINE " << at << " ms " << name << '\n';
	}

	expect(std::ranges::none_of(section()->lines(), [](const qt::home_babysat_line& aLine) { return aLine.Ref.Number == merged_number; }), "and has no line on Home after the restart");

	// The owner, 2026-12-09: "why can't it show immediately". The stored
	// babysat set is on Home while the account is still being checked, before
	// any read of this run has answered, and the loading look lies over it.
	expect(seen.at("section on Home") < seen.at("account session ready") && seen.at("section on Home") < seen.at("first babysat read ends")
			   && seen.at("section on Home") < seen.at("first discovery answer"),
		   "the stored babysat set is on Home before any read completes");
	expect(seen.at("section under the loading look") < seen.at("account session ready"), "under the application's loading look");
	expect(seen.at("section loaded") >= seen.at("account session ready"), "which leaves once the account and the line's facts are in");

	if (!render.isEmpty()) {
		// The loaded page once its layout has settled.
		auto settle = QElapsedTimer{ };
		settle.start();
		while (settle.elapsed() < 1500) {
			QApplication::processEvents(QEventLoop::AllEvents, 50);
		}
		capture(QStringLiteral("babysitting-startup-loaded.png"));
	}

	owner->begin_shutdown();
	wait_for_state([&] { return owner->status().ShutdownComplete; }, "the course drains");
	desktop.reset();
	expect(e2e::remove_course_root(temporary), "the course removes its private root");
	std::cout << "babysitting-startup:pass\n";
	return EXIT_SUCCESS;
} catch (const std::exception& aError) {
	std::cerr << "FAILED: " << aError.what() << '\n';
	return EXIT_FAILURE;
}
