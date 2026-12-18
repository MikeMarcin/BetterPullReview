// RFC-BPR-0138 ([[BPR-2552]]), AC04 and AC05 through the composed application
// on the public-path fixture, which answers the babysat read. The course signs
// in, saves the repository and babysits one pull request of mine, and the
// profile's own timer runs the cycles: Babysit reads at once (the owner,
// 2026-12-08), the first read records what it found and raises nothing, a
// required check that then fails posts one notification titled by number and
// title whose body names the check and the repository (no comment or source
// text), the standing failure is not told again, each cycle is one request,
// and a click on the notification opens that pull request in the window.
// [[BPR-2553]]: the Babysitting section lists it while its row keeps its
// section with a Babysitting chip, its Log opens the activity log, and
// Babysitting Options… and the Settings defaults change what is raised.
// RFC-BPR-0144 ([[BPR-2567]]): the raised line carries the status's one
// button without hover, the count of raised, unseen babysat pull requests is
// on the application's icon and the tray until I look, the move word, the row
// menu and the Pull Request menu open the status, which says what is wrong,
// where it stands and what its one button will do, and the notification's
// click opens the status, whose Fix the failure opens the pull request.
#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "account_setup_course.hpp"
#include "bpr/app/profile_desktop.hpp"
#include "bpr/application/babysitting_host.hpp"
#include "bpr/qt/babysat_count.hpp"
#include "bpr/qt/github_session_panel.hpp"
#include "bpr/qt/home_babysitting_section.hpp"
#include "bpr/qt/home_list.hpp"
#include "bpr/qt/home_panel.hpp"
#include "bpr/qt/home_row_delegate.hpp"
#include "bpr/qt/quiet_tool_button.hpp"
#include "bpr/qt/workbench_landing.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"

#include <QDoubleSpinBox>

#include <QAbstractItemView>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPoint>
#include <QPushButton>
#include <QScrollBar>
#include <QSpinBox>
#include <QStatusBar>
#include <QSystemTrayIcon>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolButton>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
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
	expect(window->home_row_menu()->actions().contains(babysit), "the row menu holds Babysit");
	// The owner, 2026-12-08: Pause "reads the same as stop" in a row's menu;
	// it is the Babysitting section's.
	expect(std::ranges::none_of(window->home_row_menu()->actions(), [](const QAction* aAction) { return aAction->text().contains(QStringLiteral("Pause")); }),
		   "no row menu item pauses babysitting");
	const auto declineFolder = [&] {
		const auto offers = window->findChildren<QMessageBox*>(QStringLiteral("babysatFolderOffer"));
		expect(std::ranges::count_if(offers, [](const auto* aBox) { return aBox->isVisible(); }) == 1, "Babysit offers the missing folder once");
		for (auto* const offer : offers) {
			if (offer->isVisible()) {
				offer->reject();
			}
		}
		window->activateWindow();
		wait_for_state([&] { return QApplication::activeWindow() == window; }, "after Later the window is active");
	};
	select(babysat_number);
	expect(babysit->isVisible() && babysit->isEnabled() && babysit->text() == QStringLiteral("Babysit"), "my open pull request offers Babysit");
	babysit->trigger();
	expect(core::babysat(host->state(), ref), "Babysit starts babysitting it");
	// RFC-BPR-0141 ([[BPR-2561]]) AC01. The profile's first Babysit says once
	// what preparation starts: which questions, with which agent, under what
	// budget, or why nothing runs; and the pull request has preparation on.
	{
		auto* const statement = window->babysitting_statement();
		wait_for_state([&] { return statement != nullptr && statement->isVisible(); }, "the first Babysit says what preparation starts");
		const auto words = statement->statement()->text();
		const auto agent = host->projection().Agent;
		expect(agent ? words.contains(QString::fromStdString(agent->Name)) && words.contains(QStringLiteral("Why the check failed")) && words.contains(QStringLiteral("6 runs per pull request"))
					 : words.startsWith(QStringLiteral("No agent is set up")),
			   "it names the questions, the agent and the budget, or why nothing runs: " + words.toStdString());
		expect(words.toStdString() == core::babysat_preparation_statement(agent, host->state().Budget), "in the core's words");
		expect(host->state().PreparationStated, "and it is said once per profile");
		expect(std::ranges::find(host->state().PullRequests, ref, &core::babysat_pull_request::Ref)->Options.Prepare, "a newly babysat pull request has preparation on");
		statement->accept();
		declineFolder();
	}
	expect(babysit->text() == QStringLiteral("Stop Babysitting") && !window->babysitting_section()->pause_button()->isHidden()
			   && window->babysitting_section()->pause_button()->text() == QStringLiteral("Pause")
			   && window->babysitting_section()->pause_button()->accessibleName() == QStringLiteral("Pause Babysitting"),
		   "the row now offers Stop Babysitting, and the section offers Pause Babysitting");
	{
		// The owner, 2026-12-08: "Make it a button on the section header to
		// save space." Pause is on the header's line, not a row of its own.
		auto* const panel  = window->home_list()->babysitting_panel();
		auto* const header = panel->header();
		auto* const button = window->babysitting_section()->pause_button();
		const auto  place  = button->geometry();
		expect(button->parentWidget() == header && header->rect().contains(place) && place.right() > header->width() / 2,
			   "Pause stands at the right of the Babysitting header's own line");
		// The same header measured without Pause: carrying it adds no height.
		const auto carrying = header->heightForWidth(header->width());
		button->hide();
		const auto bare = header->heightForWidth(header->width());
		button->show();
		expect(carrying == bare && header->height() == carrying,
			   "carrying Pause leaves the header as tall as one without it: " + std::to_string(carrying) + " against " + std::to_string(bare));
		const auto chain = window->home_list()->focus_chain();
		const auto at    = std::ranges::find(chain, static_cast<QWidget*>(header));
		expect(at != chain.end() && std::next(at) != chain.end() && *std::next(at) == button, "the keyboard reaches Pause straight after the header");
	}
	expect(core::babysat(window->babysitting().State, ref), "the window shows what the profile holds");

	// Another author's pull request is not offered Babysit.
	select(4000);
	expect(!babysit->isVisible(), "another author's pull request offers no Babysit");

	// The owner, 2026-12-08: "Read it immediately." The first read records
	// what it found and raises nothing.
	wait_for_state([&] { return host->statistics().Reads >= 1U && host->quiescent(); }, "Babysit reads at once", std::chrono::milliseconds{ 30'000 });
	expect(host->statistics().Requests == 1U && host->statistics().Failed == 0U, "one batched request for the account");
	expect(babysat().empty() && host->statistics().Raised == 0U, "the first read raises nothing");
	expect(host->scheduled() == std::optional<std::uint32_t>{ 300U }, "nothing runs, so the next cycle is 300 seconds away");

	// A required check fails: one notification, metadata only.
	// The log's times are whole seconds and an entry is new to me only after
	// my last look; the failure lands in a later second than Babysit.
	{
		const auto* const kept   = &*std::ranges::find(host->state().PullRequests, ref, &core::babysat_pull_request::Ref);
		const auto        looked = kept->LastLookedAt.value_or(kept->StartedAt);
		wait_for_state([&] { return QDateTime::currentSecsSinceEpoch() > looked; }, "a second after the last look");
	}
	failed->store(true);
	cycle(2U);
	const auto posted = babysat();
	expect(posted.size() == 1U, "a raise posts one notification, got " + std::to_string(posted.size()));
	const auto title = std::ranges::find(host->state().PullRequests, ref, &core::babysat_pull_request::Ref)->Title;
	expect(!title.empty() && posted[0].first == "#17 " + title, "the title is the number and the pull request's title, no category prefix: " + posted[0].first);
	expect(posted[0].second == "build-linux failed \u00B7 octo-org/review-repository", "the body names the failed check and the repository: " + posted[0].second);

	// [[BPR-2553]]. The Babysitting section lists it; its row keeps its
	// section and carries the Babysitting chip.
	auto* const section     = window->babysitting_section();
	const auto  sectionSays = [&] { return section != nullptr && section->lines().size() == 1U && section->lines().front().Unseen && section->lines().front().Raised; };
	wait_for_state(sectionSays, "the section's line says the unseen raise", [&] {
		const auto* const kept = &*std::ranges::find(host->state().PullRequests, ref, &core::babysat_pull_request::Ref);
		std::cout << "section-diagnosis: lines=" << (section ? section->lines().size() : 99U) << " unseen=" << (section && !section->lines().empty() ? section->lines().front().Unseen : false)
				  << " raised=" << (section && !section->lines().empty() ? section->lines().front().Raised : false) << " window_log=" << window->babysitting().State.PullRequests.front().Log.size()
				  << " host_log=" << kept->Log.size() << " looked=" << (kept->LastLookedAt ? *kept->LastLookedAt : -1) << " last_at=" << kept->Log.back().At << '\n';
	});
	expect(window->home_list()->babysitting_panel()->isVisible() && window->home_list()->babysitting_panel()->title() == QStringLiteral("Babysitting"), "Home shows the Babysitting section");
	// The line's move is Home's own word for the row, whatever Home last read.
	const auto homeWord = [&](const std::int64_t aNumber) {
		for (const auto group : { qt::home_group::needs_you, qt::home_group::my_pull_requests, qt::home_group::waiting_on_others }) {
			auto* const view = window->home_list()->state_view(group);
			for (auto row = 0; view != nullptr && row < view->model()->rowCount(); ++row) {
				const auto index = view->model()->index(row, 0);
				if (index.data(qt::home_row_role::identity).toString().endsWith(QStringLiteral("#%1").arg(aNumber))) {
					return index.data(qt::home_row_role::reason_word).toString();
				}
			}
		}
		return QString{ };
	};
	expect(section->lines().front().Latest == QStringLiteral("build-linux failed"), "its line gives the newest entry: " + section->lines().front().Latest.toStdString());
	expect(!section->lines().front().Move.isEmpty() && section->lines().front().Move == homeWord(babysat_number),
		   "its line gives the row's move: " + section->lines().front().Move.toStdString() + " / " + homeWord(babysat_number).toStdString());
	auto chipped = false;
	for (const auto group : { qt::home_group::needs_you, qt::home_group::my_pull_requests, qt::home_group::waiting_on_others }) {
		auto* const view = window->home_list()->state_view(group);
		for (auto row = 0; view != nullptr && row < view->model()->rowCount(); ++row) {
			const auto index = view->model()->index(row, 0);
			if (index.data(qt::home_row_role::identity).toString().endsWith(QStringLiteral("#17"))) {
				chipped = index.data(qt::home_row_role::babysat).toBool();
			} else if (index.data(qt::home_row_role::babysat).toBool()) {
				expect(false, "only the babysat row carries the chip");
			}
		}
	}
	expect(chipped, "the babysat row stays in its section and carries the Babysitting chip");
	// RFC-BPR-0144 ([[BPR-2567]]) AC01, AC08. The raised line carries the
	// status's one button, there without hover, and the count is on the
	// application's icon and the tray.
	{
		auto* const button = section->action_button(0U);
		expect(section->lines().front().Button == QStringLiteral("Fix the failure") && button != nullptr && !button->isHidden() && button->isEnabled()
				   && button->text() == QStringLiteral("Fix the failure") && !button->toolTip().isEmpty(),
			   "the raised line shows Fix the failure, saying what it will do: " + section->lines().front().Button.toStdString());
		const auto chain = section->focus_chain();
		expect(std::ranges::find(chain, static_cast<QWidget*>(button)) != chain.end(), "the keyboard reaches the line's button");
		wait_for_state([&] { return qt::babysat_count_shown() == 1U && tray->toolTip().contains(QStringLiteral("1 babysat pull request needs you")); },
					   "the count of raised, unseen babysat pull requests is on the icon and the tray",
					   [&] { std::cout << "count=" << qt::babysat_count_shown() << " tip=" << tray->toolTip().toStdString() << '\n'; });
	}
	// Its Log opens the activity log, newest first, and counts as looking.
	section->log_button(0U)->click();
	auto* const log = window->babysitting_log();
	wait_for_state([&] { return log->isVisible() && log->entries()->rowCount() >= 2; }, "the log opens");
	// The owner, 2026-12-08: "a table with columns for the timestamp and
	// messages".
	expect(log->entries()->columnCount() == 2 && log->entries()->horizontalHeaderItem(0)->text() == QStringLiteral("Time")
			   && log->entries()->horizontalHeaderItem(1)->text() == QStringLiteral("Message"),
		   "the log is a table of the time and the message");
	expect(!log->entries()->item(0, 0)->text().isEmpty() && log->entries()->item(0, 1)->text().contains(QStringLiteral("Raised: Failing: build-linux")),
		   "newest first: " + log->entries()->item(0, 1)->text().toStdString());
	wait_for_state([&] { return !section->lines().front().Unseen; }, "opening the log counts as looking");
	log->close();
	wait_for_state([&] { return qt::babysat_count_shown() == 0U && !tray->toolTip().contains(QStringLiteral("needs you")); }, "looking clears the count");
	// RFC-BPR-0144 AC01. One click on the line's move word opens the status:
	// what is wrong, where it stands, what the button will do and the button.
	{
		auto* const move    = section->move_label(0U);
		auto        release = QMouseEvent{ QEvent::MouseButtonRelease, QPointF{ 2, 2 }, move->mapToGlobal(QPointF{ 2, 2 }), Qt::LeftButton, Qt::NoButton, Qt::NoModifier };
		QApplication::sendEvent(move, &release);
		auto* const status = window->babysitting_status();
		wait_for_state([&] { return status != nullptr && status->isVisible(); }, "the move word opens the status");
		expect(status->heading()->text().startsWith(QStringLiteral("#17 ")), "headed by the pull request: " + status->heading()->text().toStdString());
		const auto wrong = status->wrong();
		expect(std::ranges::any_of(wrong, [](const QLabel* aLine) { return aLine->text() == QStringLiteral("build-linux failed"); }), "what is wrong names the failed check");
		const auto standing = status->standing();
		expect(std::ranges::any_of(standing, [](const QLabel* aLine) { return aLine->text().startsWith(QStringLiteral("Checks: ")); })
				   && std::ranges::any_of(standing, [](const QLabel* aLine) { return aLine->text().startsWith(QStringLiteral("Response: ")); }),
			   "where it stands gives its checks and where its response stands");
		expect(status->primary()->text() == QStringLiteral("Fix the failure") && status->primary()->isDefault() && !status->will()->text().isEmpty()
				   && status->check_now()->isVisible() && status->check_now()->isEnabled(),
			   "one primary button, what it will do, and Check now beside it: " + status->will()->text().toStdString());
		expect(!status->read_label()->text().isEmpty(), "and when it was last read: " + status->read_label()->text().toStdString());
		const auto reads = host->statistics().Reads;
		status->check_now()->click();
		wait_for_state([&] { return host->statistics().Reads > reads && host->quiescent(); }, "Check now reads it at once", std::chrono::milliseconds{ 30'000 });
		status->close();
		select(babysat_number);
		auto* const rowStatus = window->home_babysitting_status_action();
		expect(window->home_row_menu()->actions().contains(rowStatus) && rowStatus->isVisible() && rowStatus->isEnabled(), "the babysat row's menu offers Babysitting Status");
		rowStatus->trigger();
		wait_for_state([&] { return status->isVisible() && status->status() && status->status()->Ref == ref; }, "the row menu opens the status");
		status->close();
		auto* const lineStatus = section->line_menu()->findChild<QAction*>(QStringLiteral("homeBabysatLineStatus"));
		section->show_line_menu(0U, QPoint{ 10, 10 });
		section->line_menu()->hide();
		expect(lineStatus != nullptr && lineStatus->isEnabled(), "the line's menu offers Babysitting Status");
	}
	// The line where I last looked spans both columns between what was new
	// and what was not.
	{
		auto looked = qt::babysitting_log_dialog{ };
		auto pull   = core::babysat_pull_request{ .Ref = ref };
		pull.Log    = { { .At = 1'000, .Kind = core::babysat_log_kind::lifecycle, .Text = "Babysitting started" },
						{ .At = 2'000, .Kind = core::babysat_log_kind::quiet, .Text = "alice approved" },
						{ .At = 3'000, .Kind = core::babysat_log_kind::raise, .Text = "Failing: build-linux" } };
		looked.present(pull, QStringLiteral("#17"), std::int64_t{ 2'500 });
		auto* const table = looked.entries();
		expect(table->rowCount() == 4 && table->item(1, 0)->data(Qt::UserRole).toString() == QStringLiteral("last-look") && table->columnSpan(1, 0) == 2
				   && table->item(1, 0)->text().startsWith(QStringLiteral("Last looked")),
			   "the last-look line sits under the newest entry, across both columns");
		expect(looked.focusWidget() != table && qobject_cast<QPushButton*>(looked.focusWidget()) != nullptr,
			   "the log opens with the keyboard on Close, so no cell wears a focus frame");
		expect(looked.runs()->isHidden(), "with no preparation run there is no run list");
		// RFC-BPR-0141 ([[BPR-2561]]) AC10: the raise's entry names the answers
		// prepared for it, and each run is listed with its kind, agent,
		// duration and reported cost.
		auto answered      = core::babysat_preparation_run{ };
		answered.Id        = 1U;
		answered.Ref       = ref;
		answered.Subject   = "build-linux";
		answered.Head      = "aaaaaaa1111111111111111111111111111111111";
		answered.Agent     = "Fixture agent";
		answered.StartedAt = 3'005;
		answered.EndedAt   = 3'047;
		answered.Outcome   = core::babysat_preparation_outcome::answered;
		answered.Cost      = core::agent_cost{ 120'000'000ULL };
		answered.Cause     = 3'000;
		auto stopped       = answered;
		stopped.Id         = 2U;
		stopped.Kind       = core::babysat_preparation_kind::what_changed;
		stopped.Subject    = { };
		stopped.StartedAt  = 3'100;
		stopped.EndedAt    = 3'400;
		stopped.Outcome    = core::babysat_preparation_outcome::timed_out;
		stopped.Cost       = std::nullopt;
		stopped.Cause      = std::nullopt;
		looked.present(pull, QStringLiteral("#17"), std::int64_t{ 2'500 }, { answered, stopped });
		expect(table->item(0, 1)->text().contains(QStringLiteral("Prepared: Why the check failed")), "the raise names the answer prepared for it: " + table->item(0, 1)->text().toStdString());
		auto* const runs = looked.runs();
		expect(!runs->isHidden() && runs->rowCount() == 2 && runs->item(0, 1)->text().startsWith(QStringLiteral("What changed")) && runs->item(0, 4)->text() == QStringLiteral("Not reported")
				   && runs->item(0, 5)->text() == QStringLiteral("Stopped after 5 minutes") && runs->item(1, 1)->text() == QStringLiteral("Why the check failed (build-linux) about aaaaaaa")
				   && runs->item(1, 2)->text() == QStringLiteral("Fixture agent") && runs->item(1, 3)->text() == QStringLiteral("42 s") && runs->item(1, 4)->text() == QStringLiteral("$0.12"),
			   "each run with its kind, agent, duration and cost, newest first");
		// AC09: the prepared mark, the moved head and Discard.
		auto mark      = qt::prepared_answer_mark{ };
		auto discarded = std::uint64_t{ 0U };
		mark.set_discard_dispatch([&](const std::uint64_t aRun) { discarded = aRun; });
		mark.present(answered, answered.Head);
		expect(mark.mark()->text().startsWith(QStringLiteral("Prepared by babysitting about aaaaaaa at ")) && mark.moved()->isHidden(), "marked as prepared, with its commit and time");
		mark.present(answered, "ccccccc2222222222222222222222222222222222");
		expect(!mark.moved()->isHidden() && mark.moved()->text().startsWith(QStringLiteral("The head has moved to ccccccc since")), "it says when the head has moved");
		mark.discard_button()->click();
		expect(discarded == 1U, "one press discards it");
		looked.close();
	}
	// The owner, 2026-12-08 ([[BPR-2557]]): "Babysitting options should be
	// available on the context menu of the row in the babysitting section."
	{
		auto* const lineTitle = section->open_label(0U);
		expect(lineTitle->contextMenuPolicy() == Qt::CustomContextMenu && section->log_button(0U)->contextMenuPolicy() == Qt::CustomContextMenu,
			   "the line's title and Log both open its menu");
		lineTitle->customContextMenuRequested(QPoint{ 4, 4 });
		auto* const menu = section->line_menu();
		wait_for_state([&] { return menu->isVisible(); }, "the line's menu opens");
		auto* const lineOptions = menu->findChild<QAction*>(QStringLiteral("homeBabysatLineOptions"));
		// The owner, 2026-12-09: Show in Home and Stop Babysitting join it;
		// RFC-BPR-0144 ([[BPR-2567]]) puts Babysitting Status first;
		// [[BPR-2662]] puts Open on GitHub after Show in Home. Remove from
		// Babysitting stands in Stop's place on an ended line only.
		auto names = QStringList{ };
		for (auto* const action : menu->actions()) {
			if (action->isVisible()) {
				names << (action->isSeparator() ? QStringLiteral("-") : action->text());
			}
		}
		expect(names == QStringList{ QStringLiteral("Babysitting Status"), QStringLiteral("Show in Home"), QStringLiteral("Open on GitHub"), QStringLiteral("-"), QStringLiteral("Babysitting Options\u2026"), QStringLiteral("Babysitting Log"), QStringLiteral("-"), QStringLiteral("Stop Babysitting") }
				   && lineOptions != nullptr && lineOptions->isEnabled(),
			   "the line's menu: " + names.join(QStringLiteral(", ")).toStdString());
		menu->hide();
		lineOptions->trigger();
		auto* const fromLine = window->babysitting_options();
		wait_for_state([&] { return fromLine->isVisible(); }, "Babysitting Options opens from the line's menu");
		expect(fromLine->ref() == std::optional{ ref }, "for that line's pull request");
		fromLine->reject();
		wait_for_state([&] { return !fromLine->isVisible(); }, "and closes on Cancel");
	}
	// Babysitting Options… changes what is raised for this pull request.
	select(babysat_number);
	auto* const optionsAction = window->home_babysitting_options_action();
	expect(window->home_row_menu()->actions().contains(optionsAction) && optionsAction->isVisible() && optionsAction->isEnabled(), "the babysat row offers Babysitting Options…");
	optionsAction->trigger();
	auto* const dialog = window->babysitting_options();
	wait_for_state([&] { return dialog->isVisible(); }, "Babysitting Options opens");
	dialog->form()->raise_ready()->setChecked(false);
	// RFC-BPR-0141 ([[BPR-2561]]) AC01: Agent preparation is on, and the sheet
	// says what it starts, or why nothing runs.
	{
		auto* const prepare = dialog->form()->prepare();
		expect(prepare->isVisibleTo(dialog) && prepare->isChecked() && prepare->accessibleName() == QStringLiteral("Agent preparation"), "Agent preparation is on in Babysitting Options");
		expect(dialog->preparation()->isVisibleTo(dialog) && dialog->preparation()->text().toStdString() == core::babysat_preparation_statement(host->projection().Agent, host->state().Budget),
			   "and says what it starts: " + dialog->preparation()->text().toStdString());
		prepare->setChecked(false);
		expect(host->projection().Agent.has_value() == dialog->preparation()->isHidden(), "turned off, the words go unless they say why nothing runs");
	}
	// RFC-BPR-0139 ([[BPR-2555]], [[BPR-2556]]). Both acts are off until
	// turned on here, and each says what turning it on allows.
	expect(dialog->rerun()->currentText() == QStringLiteral("Never") && !dialog->merge_base()->isChecked() && dialog->rerun_grant()->isHidden() && dialog->merge_grant()->isHidden(),
		   "both acts start off, saying nothing");
	expect(host->grant(ref, core::babysat_act_kind::rerun_check) == nullptr, "and no grant is held");
	dialog->rerun()->setCurrentIndex(dialog->rerun()->findText(QStringLiteral("Checks that did not finish")));
	dialog->merge_base()->setChecked(true);
	expect(!dialog->rerun_grant()->isHidden() && dialog->rerun_grant()->text().startsWith(QStringLiteral("BPR may rerun a required check that timed out"))
			   && !dialog->merge_grant()->isHidden() && dialog->merge_grant()->text().contains(QStringLiteral("never a rebase")),
		   "turning each on shows its grant: " + dialog->merge_grant()->text().toStdString());
	// Design round A ([[BPR-2557]], owner 2026-12-09).
	{
		auto* const form = dialog->form();
		expect(dialog->windowTitle() == QStringLiteral("Babysitting Options") && dialog->windowModality() == Qt::ApplicationModal && !dialog->windowFlags().testFlag(Qt::Sheet),
			   "a window of its own, with its title showing");
		expect(dialog->heading()->accessibleName().startsWith(QStringLiteral("Babysitting #17")), "the heading says what the sheet is: " + dialog->heading()->accessibleName().toStdString());
		auto* const always = dialog->findChild<QLabel*>(QStringLiteral("babysittingAlwaysTold"));
		expect(always != nullptr
				   && always->text() == QStringLiteral("Always tell me when there's a failed required check, a conflict, a change requested, or a pull request that cannot be read."),
			   "what is always told, in the owner's words");
		auto* const heading = dialog->findChild<QLabel*>(QStringLiteral("babysittingActsHeading"));
		expect(heading != nullptr && heading->text() == QStringLiteral("Allow on GitHub without asking")
				   && dialog->findChild<QWidget*>(QStringLiteral("babysittingActs"))->accessibleName() == heading->text(),
			   "the acts stand under Allow on GitHub without asking, a group of that name");
		// The owner, accepting it on 2026-12-09: "answered after" is the
		// checkbox's own text, the picker following it, with no label of its own.
		expect(form->raise_still_waiting()->text() == QStringLiteral("Tell me when reviewers have not answered after")
				   && dialog->findChild<QLabel*>(QStringLiteral("babysittingWaitAfter")) == nullptr && form->wait_days()->accessibleName() == QStringLiteral("Waiting time"),
			   "the waiting time follows \"answered after\", on its choice's line");
		{
			const auto box    = form->raise_still_waiting()->geometry();
			const auto picker = form->wait_days()->geometry();
			expect(picker.left() >= box.right() && picker.left() - box.right() <= 12 && std::abs(picker.center().y() - box.center().y()) <= 4,
				   "the picker stands right after the words, on their line");
		}
		const auto days = form->wait_days()->value();
		form->wait_days()->setValue(1);
		expect(form->wait_days()->text() == QStringLiteral("1 day"), "one day, never 1 days: " + form->wait_days()->text().toStdString());
		form->wait_days()->setValue(3);
		expect(form->wait_days()->text() == QStringLiteral("3 days"), "three days");
		form->wait_days()->setValue(days);
		expect(dialog->rerun()->accessibleDescription() == dialog->rerun_grant()->text() && dialog->merge_base()->accessibleDescription() == dialog->merge_grant()->text(),
			   "each act on says its grant to a screen reader");
		// Keyboard order: Ready, Still waiting, Waiting time, Rerun checks,
		// Merge the base in.
		const auto order = std::vector<QWidget*>{ form->raise_ready(), form->raise_still_waiting(), form->wait_days(), dialog->rerun(), dialog->merge_base() };
		for (std::size_t i = 0; i + 1 < order.size(); ++i) {
			auto* next = order[i]->nextInFocusChain();
			while (next != nullptr && next != order[i + 1] && (next->focusPolicy() == Qt::NoFocus || order[i]->isAncestorOf(next))) {
				next = next->nextInFocusChain();
			}
			expect(next == order[i + 1], "keyboard order step " + std::to_string(i + 1));
		}
		expect(dialog->rerun_grant()->foregroundRole() == QPalette::WindowText && dialog->merge_grant()->foregroundRole() == QPalette::WindowText, "a grant is drawn in the text's own ink");
	}
	dialog->accept();
	{
		const auto& chosen = std::ranges::find(host->state().PullRequests, ref, &core::babysat_pull_request::Ref)->Options;
		expect(!chosen.RaiseReady && chosen.Rerun == core::babysat_rerun::did_not_finish && chosen.MergeBase, "its options are the pull request's, the acts with them");
		expect(application::babysitting_grant_permits(host->grant(ref, core::babysat_act_kind::rerun_check), ref, core::babysat_act_kind::rerun_check)
				   && application::babysitting_grant_permits(host->grant(ref, core::babysat_act_kind::merge_base), ref, core::babysat_act_kind::merge_base),
			   "OK gives each act turned on its grant");
		const auto& kept = std::ranges::find(host->state().PullRequests, ref, &core::babysat_pull_request::Ref)->Log;
		expect(std::ranges::any_of(kept, [](const core::babysat_log_entry& aEntry) { return aEntry.Text.starts_with("Rerun checks: Checks that did not finish."); }), "the log keeps what was allowed, and when");
	}
	optionsAction->trigger();
	wait_for_state([&] { return dialog->isVisible(); }, "Babysitting Options opens again");
	expect(!std::ranges::find(host->state().PullRequests, ref, &core::babysat_pull_request::Ref)->Options.Prepare, "OK turns Agent preparation off for this pull request");
	dialog->rerun()->setCurrentIndex(0);
	dialog->merge_base()->setChecked(false);
	dialog->form()->prepare()->setChecked(true);
	dialog->accept();
	expect(std::ranges::find(host->state().PullRequests, ref, &core::babysat_pull_request::Ref)->Options.Prepare, "and on again");
	expect(host->grant(ref, core::babysat_act_kind::rerun_check) == nullptr && host->grant(ref, core::babysat_act_kind::merge_base) == nullptr, "turning them off ends both grants");
	// The Settings defaults are what new babysitting takes.
	window->open_repository_addition();
	auto* const defaults = static_cast<qt::babysitting_options_form*>(window->settings()->findChild<QWidget*>(QStringLiteral("babysittingDefaultsForm")));
	expect(defaults != nullptr, "Settings holds the babysitting defaults");
	defaults->raise_still_waiting()->setChecked(false);
	expect(!host->defaults().RaiseStillWaiting, "a changed default is kept");
	// RFC-BPR-0141 ([[BPR-2561]]): a Settings default turns Agent preparation
	// off for new ones, and the budget's numbers are settings.
	expect(defaults->prepare()->isVisibleTo(defaults) && defaults->prepare()->isChecked(), "Settings holds Agent preparation for new ones");
	defaults->prepare()->setChecked(false);
	expect(!host->defaults().Prepare, "turned off for new ones");
	defaults->prepare()->setChecked(true);
	{
		auto* const budget = static_cast<qt::babysitting_budget_form*>(window->settings()->findChild<QWidget*>(QStringLiteral("babysittingBudgetForm")));
		expect(budget != nullptr && budget->per_pull_request()->value() == 6 && budget->per_profile()->value() == 20 && budget->minutes()->value() == 5
				   && budget->spend()->value() == 5.0,
			   "Settings holds the budget at the proposed numbers");
		budget->per_pull_request()->setValue(4);
		budget->spend()->setValue(2.5);
		expect(host->state().Budget.PerPullRequest == 4U && host->state().Budget.Spend == 2'500'000'000ULL, "a changed number is kept");
		budget->per_pull_request()->setValue(6);
		budget->spend()->setValue(5.0);
		expect(host->state().Budget == core::babysat_preparation_budget{ }, "and put back");
	}
	window->settings()->hide();
	window->choose_home(true);
	// Two cycles, and the status's Check now (RFC-BPR-0144).
	expect(host->statistics().Requests == 3U, "one request per cycle and per Check now");
	// The same standing reason does not notify again.
	cycle(4U);
	expect(babysat().size() == 1U && host->statistics().Requests == 4U, "a standing failure is not told twice");
	// Pause and Resume are the section's, for every babysat read.
	auto* const pause = section->pause_button();
	pause->click();
	auto* const babysittingPanel = window->home_list()->babysitting_panel();
	wait_for_state([&] { return host->state().Paused && pause->text() == QStringLiteral("Resume") && pause->accessibleName() == QStringLiteral("Resume Babysitting"); },
				   "the section's Pause Babysitting pauses");
	// The owner, 2026-12-08: "a single button, can use fill color and label
	// to denote pause resume. Give it an actual button border."
	expect(babysittingPanel->trailing().isEmpty() && pause->accented() && !pause->autoRaise() && section->status_label()->isHidden()
			   && pause->accessibleDescription().startsWith(QStringLiteral("Babysitting is paused.")),
		   "paused is the one button's Resume and its fill; no other word or sentence: " + section->status_label()->text().toStdString());
	{
		const auto face = pause->grab().toImage();
		const auto fill = pause->palette().color(QPalette::Active, QPalette::Highlight);
		const auto mid  = face.pixelColor(face.width() / 2, 3);
		expect(std::abs(mid.red() - fill.red()) + std::abs(mid.green() - fill.green()) + std::abs(mid.blue() - fill.blue()) < 24,
			   "the paused button is filled with the accent: " + mid.name().toStdString() + " against " + fill.name().toStdString());
	}
	pause->click();
	wait_for_state([&] { return !host->state().Paused && pause->text() == QStringLiteral("Pause") && !pause->accented(); }, "Resume Babysitting resumes");
	{
		const auto face   = pause->grab().toImage();
		const auto ground = face.pixelColor(face.width() / 2, 3);
		const auto edge   = face.pixelColor(face.width() / 2, 0);
		expect(edge != ground, "running, Pause has a border of its own: " + edge.name().toStdString() + " against " + ground.name().toStdString());
	}
	for (std::size_t line = 0; section->log_button(line) != nullptr; ++line) {
		expect(dynamic_cast<qt::quiet_tool_button*>(section->log_button(line)) != nullptr, "each Log is a quiet tool button, never the platform's bezel");
	}
	expect(!section->findChildren<QWidget*>().empty()
			   && std::ranges::none_of(section->findChildren<QWidget*>(), [](const QWidget* aWidget) { return !aWidget->styleSheet().isEmpty(); }),
		   "no part of the section is coloured by a style sheet");

	// RFC-BPR-0144 ([[BPR-2567]]). A click opens the status; its Fix the
	// failure opens that pull request.
	expect(window->shown_pull_request() != std::optional<core::pull_request_ref>{ ref }, "the pull request is not open yet");
	emit tray->messageClicked();
	wait_for_state([&] { return window->babysitting_status()->isVisible() && window->babysitting_status()->status() && window->babysitting_status()->status()->Ref == ref; },
				   "the notification's click opens the babysat pull request's status");
	expect(window->babysitting_status()->primary()->text() == QStringLiteral("Fix the failure"), "with the button the core chose");
	window->babysitting_status()->primary()->click();
	window->babysitting_status()->close();
	wait_for_state([&] { const auto shown = window->shown_pull_request(); return shown && shown->Repository == ref.Repository && shown->Number == ref.Number; },
				   "Fix the failure opens the babysat pull request", [&] {
					   const auto& state  = host->state();
					   const auto  found  = std::ranges::find(state.PullRequests, ref, &core::babysat_pull_request::Ref);
					   const auto  shown  = window->shown_pull_request();
					   std::cout << "BABYSAT_CLICK looked=" << (found != state.PullRequests.end() && found->LastLookedAt.has_value())
								 << " shown=" << (shown ? shown->Repository + "#" + std::to_string(shown->Number) : std::string{ "none" }) << " home=" << window->showing_home()
								 << " status=" << static_cast<int>(window->session_panel()->status()) << " notice=" << window->home_open_notice()->text().toStdString() << '\n'; });

	// [[BPR-2553]]. The Pull Request menu offers Stop Babysitting on it.
	auto* const menuBabysit = window->babysit_pull_request_action();
	wait_for_state([&] { return menuBabysit->isEnabled() && menuBabysit->text() == QStringLiteral("Stop Babysitting"); }, "the Pull Request menu offers Stop Babysitting");
	// RFC-BPR-0144: and Babysitting Status.
	{
		auto* const menuStatus = window->babysitting_status_pull_request_action();
		expect(window->pull_request_menu()->actions().contains(menuStatus) && menuStatus->isEnabled(), "the Pull Request menu offers Babysitting Status");
		menuStatus->trigger();
		wait_for_state([&] { return window->babysitting_status()->isVisible(); }, "the Pull Request menu opens the status");
		window->babysitting_status()->close();
		// The status was the active window; the course goes on in the window.
		window->activateWindow();
		wait_for_state([&] { return QApplication::activeWindow() == window; }, "the window is active again");
	}
	menuBabysit->trigger();
	expect(!core::babysat(host->state(), ref) && menuBabysit->text() == QStringLiteral("Babysit"), "Stop Babysitting from the Pull Request menu ends it");
	expect(!window->babysitting_status_pull_request_action()->isEnabled(), "a pull request no longer babysat offers no status");

	// A ninth is refused, with the reason.
	window->choose_home(true);
	for (std::int64_t number = 4030; number <= 4037; ++number) {
		select(number);
		babysit->trigger();
		declineFolder();
	}
	expect(core::babysat_count(host->state()) == 8U, "eight are babysat");
	select(4038);
	babysit->trigger();
	expect(core::babysat_count(host->state()) == 8U && !core::babysat(host->state(), core::pull_request_ref{ ref.Host, ref.Account, ref.Repository, 4038 }), "a ninth is refused");
	const auto said = window->statusBar()->currentMessage();
	expect(said.startsWith(QStringLiteral("Could not babysit octo-org/review-repository#4038: ")) && said.contains(QStringLiteral("8")), "the refusal says why: " + said.toStdString());

	// The owner, 2026-12-09 ([[BPR-2557]]): from a babysat line, Show in Home
	// (or a double click on the line) selects and scrolls to the pull
	// request's row in its move section, and Stop Babysitting ends it.
	{
		const auto lineOf = [&](const std::int64_t aNumber) -> std::size_t {
			wait_for_state([&] { return std::ranges::any_of(section->lines(), [&](const qt::home_babysat_line& aLine) { return aLine.Ref.Number == aNumber; }); }, "the line of #" + std::to_string(aNumber));
			const auto& lines = section->lines();
			return static_cast<std::size_t>(std::ranges::find_if(lines, [&](const qt::home_babysat_line& aLine) { return aLine.Ref.Number == aNumber; }) - lines.begin());
		};
		const auto current = [&]() -> std::int64_t {
			const auto item = window->home_list()->current_queue_item();
			return item ? item->Ref.Number : 0;
		};
		select(4038);
		window->home_list()->verticalScrollBar()->setValue(window->home_list()->verticalScrollBar()->maximum());
		auto* const menu = section->line_menu();
		section->show_line_menu(lineOf(4031), QPoint{ 10, 10 });
		wait_for_state([&] { return menu->isVisible(); }, "the line's menu opens");
		menu->hide();
		menu->findChild<QAction*>(QStringLiteral("homeBabysatLineShow"))->trigger();
		wait_for_state([&] { return current() == 4031; }, "Show in Home selects #4031's row");
		// [[BPR-2662]]. The owner, 2026-12-17: "I should be able to go to the
		// GitHub pr page from a babysitted context menu on home." The line's
		// Open on GitHub opens its page through the window's browser, admitted
		// as a Home row's.
		{
			const auto pagesBefore = access::browser_opens(*owner);
			section->show_line_menu(lineOf(4032), QPoint{ 10, 10 });
			menu->hide();
			auto* const page = menu->findChild<QAction*>(QStringLiteral("homeBabysatLineOpenOnGithub"));
			expect(page != nullptr && page->isEnabled() && page->text() == QStringLiteral("Open on GitHub"), "the babysat line's menu offers Open on GitHub");
			page->trigger();
			expect(access::browser_opens(*owner) == pagesBefore + 1U && access::browser_last_address(*owner) == "https://github.com/octo-org/review-repository/pull/4032",
				   "Open on GitHub on a babysat line opens that pull request's page: " + access::browser_last_address(*owner) + " / " + window->statusBar()->currentMessage().toStdString());
		}
		{
			auto*      view = qobject_cast<QAbstractItemView*>(QApplication::focusWidget());
			const auto rect = view != nullptr ? view->visualRect(view->currentIndex()) : QRect{ };
			const auto top  = view != nullptr ? view->viewport()->mapTo(window->home_list()->viewport(), rect.topLeft()) : QPoint{ -1, -1 };
			expect(view != nullptr && top.y() >= 0 && top.y() + rect.height() <= window->home_list()->viewport()->height(), "and scrolls it into view, focused");
		}
		select(4038);
		auto notes = section->findChildren<QLabel*>(QStringLiteral("homeBabysatNote"));
		notes.removeIf([](const QLabel* aNote) { return aNote->isHidden(); });
		auto* const note  = notes.at(static_cast<qsizetype>(lineOf(4033)));
		auto        press = QMouseEvent{ QEvent::MouseButtonDblClick, QPointF{ 4, 4 }, note->mapToGlobal(QPointF{ 4, 4 }), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier };
		QApplication::sendEvent(note, &press);
		wait_for_state([&] { return current() == 4033; }, "a double click on the line shows #4033's row");
		const auto before = core::babysat_count(host->state());
		section->show_line_menu(lineOf(4031), QPoint{ 10, 10 });
		menu->hide();
		auto* const stop = menu->findChild<QAction*>(QStringLiteral("homeBabysatLineStop"));
		expect(stop->isEnabled(), "Stop Babysitting is offered on a babysat line");
		stop->trigger();
		const auto stopped = core::pull_request_ref{ ref.Host, ref.Account, ref.Repository, 4031 };
		expect(!core::babysat(host->state(), stopped) && core::babysat_count(host->state()) == before - 1U, "Stop Babysitting on the line ends that one alone");
	}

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
