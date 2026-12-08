#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../sqlite_contract/platform_test_support.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "account_setup_course.hpp"
#include "bpr/adapters/sqlite/remembered_connection_store.hpp"
#include "bpr/qt/device_authorization_panel.hpp"
#include "bpr/qt/github_session_panel.hpp"
#include "bpr/qt/home_list.hpp"
#include "bpr/qt/server_card.hpp"
#include "bpr/qt/workbench_landing.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"
#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QElapsedTimer>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <iostream>
#include <mutex>
#include <stop_token>
namespace {
	using namespace bpr;
	using app::detail::github_application_fixture_access;
	using tests::expect;
	/// RFC-BPR-0032 amendment r1. A sign-in begun the way Home and the cards
	/// begin it: the account setup's way on GitHub.com.
	void begin_setup(qt::workbench_window& aWindow, const core::account_setup_way aWay)
	{
		aWindow.begin_account_setup(core::account_setup_server::github_com, "github.com", aWay);
		QApplication::processEvents();
	}

	/// Presses the account setup's Back, which ends a code still shown.
	void setup_back(qt::workbench_window& aWindow)
	{
		for (auto* const back : aWindow.account_setup()->findChildren<QPushButton*>(QStringLiteral("accountSetupBack"))) {
			if (back->isVisibleTo(aWindow.account_setup())) {
				back->click();
				return;
			}
		}
	}

	/// No read question may open: consent is the account setup's Connect.
	void refuse_questions(QTimer& aTimer)
	{
		QObject::connect(&aTimer, &QTimer::timeout, [] {
			if (auto* prompt = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
				const tests::exit_on_failure inTheEventLoop;
				expect(false, "no read-trust question opens; consent is the account setup's Connect");
				prompt->close();
			}
		});
		aTimer.start(1);
	}

	using bpr::tests::wait_for_state;
	auto start(app::detail::github_public_path_fixture_options aOptions, app::detail::github_public_path_fixture aFixture = app::detail::github_public_path_fixture::github_com) -> std::unique_ptr<app::github_application>
	{
		std::unique_ptr<app::github_application> result;
		bool                                     terminal = false;
		auto                                     startup  = github_application_fixture_access::start(aFixture, std::move(aOptions), [&](auto aResult) { terminal=true; if (aResult) { result=std::move(*aResult); } });
		wait_for_state([&] { return terminal && startup->is_quiescent(); }, "startup terminates");
		expect(result != nullptr, "application starts");
		return result;
	}
	auto holds_cli(const core::remembered_connection_state& aState) -> bool
	{
		return std::ranges::any_of(aState.Connections, [](const auto& aRow) { return aRow.Transport == core::remembered_connection_transport::github_cli; });
	}
	void stop(std::unique_ptr<app::github_application>& aApplication)
	{
		aApplication->begin_shutdown();
		wait_for_state([&] { return aApplication->status().ShutdownComplete; }, "orderly Quit drains metadata and all hosts");
		aApplication.reset();
	}
	void run()
	{
		QTemporaryDir temporary;
		auto          options              = app::detail::github_public_path_fixture_options{ };
		options.ApplicationDataRoot        = e2e::private_data_root(temporary);
		options.PublicPreviewEnabledCourse = true;
		options.IndependentWindowReads     = true;
		expect(options.ApplicationDataRoot.has_value(), "private root");
		options.GithubCliDiscoveryAccounts = std::vector<app::detail::github_public_path_fixture_options::github_cli_discovery_account>{ { .Hostname = "github.com", .Login = "octo-reviewer" } };
		options.GithubCliInventoryChecks   = std::make_shared<std::atomic_size_t>(0U);
		QTimer consent;
		refuse_questions(consent);
		auto  application = start(options);
		auto& window      = application->window();
		window.show();
		window.home_action()->trigger();
		QApplication::processEvents();
		std::size_t prompts = 0U;
		{
			expect(window.account_setup()->isVisible() && window.account_setup()->projection().GithubCliOffered, "Home's account setup offers the GitHub CLI way");
			auto driver = e2e::account_setup_driver{ window, e2e::account_setup_driver::plan{ } };
			driver.begin();
			wait_for_state([&] { return window.session_panel()->status() == core::github_status::session_ready && !window.account_setup()->isVisible(); },
						   "explicit CLI selection in the account setup accepts the authenticated viewer");
			prompts = driver.connects();
		}
		expect(prompts == 1U, "the first CLI selection consents once, with Connect");
		const auto profile = window.session_panel()->active_profile();
		auto       store   = adapters::sqlite::make_remembered_connection_store(*options.ApplicationDataRoot, core::default_bpr_profile_id);
		wait_for_state([&] { auto saved=store->load({}); return saved && core::select_remembered_connection(*saved).has_value(); }, "successful selection persists before layout or Quit");
		auto       saved = store->load({ });
		const auto row   = *core::select_remembered_connection(*saved);
		expect(row.Profile == profile && row.Login == "octo-reviewer" && row.Account.value() != 0, "saved selection binds accepted stable profile and numeric account");
		stop(application);
		// Hold the actual /user transport while a remembered CLI connection starts.
		auto released                = std::make_shared<std::atomic_bool>(false);
		auto started                 = std::make_shared<std::atomic_size_t>(0U);
		auto cancelled               = std::make_shared<std::atomic_size_t>(0U);
		options.BeforeViewerIdentity = [released, started, cancelled](std::stop_token aStop) {
			++*started;
			while (!released->load() && !aStop.stop_requested()) {
				QThread::msleep(1);
			}
			if (aStop.stop_requested()) {
				++*cancelled;
			}
		};
		application = start(options);
		wait_for_state([&] { return started->load() != 0U; }, "remembered CLI startup reaches the controlled viewer delay");
		auto& loadingWindow = application->window();
		loadingWindow.resize(1280, 820);
		loadingWindow.show();
		if (!loadingWindow.showing_home()) {
			loadingWindow.home_action()->trigger();
		}
		QApplication::processEvents();
		expect(loadingWindow.session_panel()->status() == core::github_status::establishing_session
				   && loadingWindow.session_panel()->active_profile() == profile,
			   "a window attached during validation presents the pending remembered identity");
		const auto* landing = loadingWindow.home_landing();
		expect(loadingWindow.showing_home() && landing->isVisible() && landing->state() == qt::landing_state::connecting
				   && landing->title_label()->text() == QStringLiteral("Connecting to GitHub…")
				   && landing->body_label()->isVisible() && !landing->primary_button()->isVisible()
				   && !landing->secondary_button()->isVisible() && !landing->tertiary_button()->isVisible()
				   && !loadingWindow.github_connect_action()->isEnabled(),
			   "pending CLI validation shows loading and offers no first-time enrollment");
		const auto checksBeforeReentry  = options.GithubCliInventoryChecks->load();
		const auto effectsBeforeReentry = github_application_fixture_access::evidence(*application);
		for (auto attempt = 0; attempt < 3; ++attempt) {
			loadingWindow.home_landing()->secondary_button()->click();
			// Deliver queued signals even though the projected controls are unavailable.
			expect(QMetaObject::invokeMethod(loadingWindow.add_account_button(), "clicked", Qt::DirectConnection, Q_ARG(bool, false)), "queued Add account gesture is delivered");
			expect(QMetaObject::invokeMethod(loadingWindow.github_connect_action(), "triggered", Qt::DirectConnection, Q_ARG(bool, false)), "queued activation gesture is delivered");
		}
		loadingWindow.home_open_bar()->setText(QStringLiteral("octo-org/review-repository#17"));
		expect(QMetaObject::invokeMethod(loadingWindow.home_open_action(), "triggered", Qt::DirectConnection, Q_ARG(bool, false)), "queued Home navigation gesture is delivered");
		QApplication::processEvents();
		expect(loadingWindow.session_panel()->active_profile() == profile
				   && loadingWindow.session_panel()->status() == core::github_status::establishing_session
				   && options.GithubCliInventoryChecks->load() == checksBeforeReentry && prompts == 1U
				   && !loadingWindow.account_setup()->isVisible()
				   && github_application_fixture_access::evidence(*application).DeviceTransportSubmissions == effectsBeforeReentry.DeviceTransportSubmissions,
			   "queued enrollment cannot discover accounts, prompt, launch native sign-in or replace the pending authority");
		loadingWindow.home_open_bar()->clear();
		const auto capture = qEnvironmentVariable("BPR_CLI_LOADING_CAPTURE");
		if (!capture.isEmpty()) {
			expect(loadingWindow.grab().save(capture, "PNG"), "offscreen loading capture is written");
		}
		released->store(true);
		wait_for_state([&] { return loadingWindow.session_panel()->status() == core::github_status::session_ready; }, "reopen revalidates exact remembered CLI connection");
		expect(loadingWindow.session_panel()->active_profile() == profile && prompts == 1
				   && loadingWindow.home_landing()->state() == qt::landing_state::choose_pull_request,
			   "successful loading preserves identity and reaches signed-in Home");
		stop(application);

		// A real transport refusal restores enrollment; retry uses the same authority.
		options.RepeatReadSessions = true;
		options.Offline            = std::make_shared<app::detail::github_offline_fixture>();
		released->store(false);
		started->store(0U);
		application = start(options);
		wait_for_state([&] { return started->load() != 0U; }, "failure course reaches delayed CLI validation");
		options.Offline->Offline.store(true);
		released->store(true);
		wait_for_state([&] { return application->window().session_panel()->status() == core::github_status::session_failed; }, "delayed network refusal reaches its terminal");
		// [[BPR-2502]]. A remembered account the network refused is still the
		// window's: Home says it is unreachable, never the first run.
		wait_for_state([&] { return application->window().home_account().Cause == core::account_unreachable_cause::network; }, "the refusal's reason reaches Home");
		wait_for_state([&] { return application->window().account_setup()->projection().State.Phase == core::account_setup_phase::idle; }, "no first-run setup stands over the account");
		expect(application->window().home_landing()->state() == qt::landing_state::account_unreachable && application->window().github_connect_action()->isEnabled(),
			   "failed validation shows the unreachable account with its recovery controls, not the first run");
		const auto refused = core::select_remembered_connection(*store->load({ }));
		expect(refused && refused->Profile == row.Profile && refused->Account == row.Account, "failed load keeps the exact remembered choice");
		options.Offline->Offline.store(false);
		application->window().connect_github_profile(*profile);
		wait_for_state([&] { return application->window().session_panel()->status() == core::github_status::session_ready; }, "retry after delayed failure accepts the same connection");
		expect(application->window().session_panel()->active_profile() == profile && prompts == 1, "retry preserves account and trust");
		stop(application);
		options.Offline.reset();

		// Quit cancels a held validation and drains its terminal; reopening can retry.
		released->store(false);
		started->store(0U);
		application = start(options);
		wait_for_state([&] { return started->load() != 0U; }, "cancellation course reaches delayed validation");
		stop(application);
		expect(cancelled->load() != 0U, "Quit cancels and drains the pending viewer read");
		const auto afterCancel = core::select_remembered_connection(*store->load({ }));
		expect(afterCancel && afterCancel->Profile == row.Profile && afterCancel->Account == row.Account, "cancelled validation preserves durable choice");
		options.BeforeViewerIdentity = { };
		options.GithubCliDiscoveryAccounts->clear();
		application = start(options);
		wait_for_state([&] { return application->window().session_panel()->status() == core::github_status::session_ready; }, "reopening after cancellation retries the exact connection without inventory");
		expect(application->window().session_panel()->active_profile() == profile && prompts == 1, "cancelled startup cannot retire saved consent or identity");
		stop(application);
		const auto checksBeforeFailure    = options.GithubCliInventoryChecks->load();
		options.ViewerNamesAnotherAccount = true;
		application                       = start(options);
		wait_for_state([&] { return application->window().session_panel()->status() == core::github_status::session_failed; }, "changed authenticated viewer refuses the remembered authority");
		stop(application);
		expect(options.GithubCliInventoryChecks->load() == checksBeforeFailure, "failed remembered startup drains without ambient account inventory network checks");
		saved               = store->load({ });
		const auto retained = core::select_remembered_connection(*saved);
		expect(retained && retained->Profile == row.Profile && retained->Account == row.Account, "validation refusal preserves the exact durable choice");
		options.ViewerNamesAnotherAccount = false;
		application                       = start(options);
		wait_for_state([&] { return application->window().session_panel()->status() == core::github_status::session_ready; }, "later launch retries the retained exact authority successfully");
		expect(application->window().session_panel()->active_profile() == profile && prompts == 1, "retry keeps stable identity and read consent");
		stop(application);
		// Keep the login unchanged while changing only the persisted numeric binding.
		// Removing the provider's durable numeric check must make this course fail.
		saved              = store->load({ });
		auto mismatched    = row;
		mismatched.Profile = core::host_profile_id{ saved->LastProfileId + 1U };
		mismatched.Account = core::github_account_id{ row.Account.value() + 1U };
		auto changed       = core::remember_connection(*saved, saved->Revision, mismatched);
		expect(changed && store->save(*changed, saved->Revision, { }).has_value(), "fixture writes an exact same-login mismatched numeric binding");
		application = start(options);
		wait_for_state([&] { return application->window().session_panel()->status() == core::github_status::session_failed; }, "numeric account mismatch refuses restored session");
		expect(!application->window().session_panel()->active_profile().has_value() || application->window().session_panel()->status() != core::github_status::session_ready, "mismatch exposes no accepted session");
		stop(application);
		saved            = store->load({ });
		auto repaired    = row;
		repaired.Profile = core::host_profile_id{ saved->LastProfileId + 1U };
		changed          = core::remember_connection(*saved, saved->Revision, repaired);
		expect(changed && store->save(*changed, saved->Revision, { }).has_value(), "fixture restores the authenticated account binding for retry");
		application = start(options);
		wait_for_state([&] { return application->window().session_panel()->status() == core::github_status::session_ready; }, "a corrected numeric binding accepts the matching authenticated viewer");
		application->window().open_settings(qt::settings_page::accounts_and_hosts);
		QApplication::processEvents();
		const auto cards = application->window().server_cards();
		auto*      card  = *std::ranges::find_if(cards, [](const auto* aCard) { return aCard->hostname() == "github.com"; });
		expect(card->sign_out_button()->isEnabled(), "restored CLI session offers the public Sign out action");
		card->sign_out_button()->click();
		wait_for_state([&] { return application->window().session_panel()->status() == core::github_status::no_profile; }, "Sign out retires the shared accepted identity");
		wait_for_state([&] { auto disabled=store->load({}); return disabled && !core::select_remembered_connection(*disabled); }, "Sign out saves disabled reuse before Quit");
		stop(application);
		application = start(options);
		expect(application->window().session_panel()->status() == core::github_status::no_profile && prompts == 1, "restart after Sign out stays signed out without discovery or trust");
		stop(application);
		consent.stop();
	}
	// [[BPR-1502]]. gh asked for its accounts again after a restart names the
	// account the restored window uses by its remembered identity, not a
	// freshly minted profile: Accounts & hosts lists it as used here, and the
	// account setup and the card's Use for this profile both reconnect it with
	// the same profile, revision and host, so the host authority a tour draft
	// is owned by does not change. No question opens; Connect is the consent.
	void returning_cli_account_keeps_its_identity()
	{
		QTemporaryDir temporary;
		auto          options              = app::detail::github_public_path_fixture_options{ };
		options.ApplicationDataRoot        = e2e::private_data_root(temporary);
		options.PublicPreviewEnabledCourse = true;
		options.IndependentWindowReads     = true;
		options.GithubCliDiscoveryAccounts = std::vector<app::detail::github_public_path_fixture_options::github_cli_discovery_account>{ { .Hostname = "github.com", .Login = "octo-reviewer" } };
		expect(options.ApplicationDataRoot.has_value(), "private root");
		auto   store       = adapters::sqlite::make_remembered_connection_store(*options.ApplicationDataRoot, core::default_bpr_profile_id);
		auto   application = start(options);
		QTimer consent;
		refuse_questions(consent);
		application->window().show();
		application->window().home_action()->trigger();
		QApplication::processEvents();
		{
			auto driver = e2e::account_setup_driver{ application->window(), e2e::account_setup_driver::plan{ } };
			driver.begin();
			wait_for_state([&] { return application->window().session_panel()->status() == core::github_status::session_ready && !application->window().account_setup()->isVisible(); }, "the first CLI selection connects");
		}
		wait_for_state([&] { auto saved=store->load({}); return saved && core::select_remembered_connection(*saved).has_value(); }, "the CLI selection is durable");
		const auto first = *core::select_remembered_connection(*store->load({ }));
		stop(application);

		application = start(options);
		application->window().show();
		wait_for_state([&] { return application->window().session_panel()->status() == core::github_status::session_ready; }, "the restarted application restores the CLI account");
		expect(application->window().session_panel()->active_profile() == first.Profile, "the restored session is the remembered identity");
		const auto card = [&]() -> qt::server_card& {
			application->window().open_settings(qt::settings_page::accounts_and_hosts);
			QApplication::processEvents();
			const auto cards = application->window().server_cards();
			return **std::ranges::find_if(cards, [](const auto* aCard) { return aCard->hostname() == "github.com"; });
		};
		const auto row = [&](const char* aName) -> QWidget* {
			for (auto* const account : card().cli_accounts()->findChildren<QWidget*>(QStringLiteral("serverCardCliAccount"))) {
				if (!account->isHidden() && account->property("login").toString() == QStringLiteral("octo-reviewer")) {
					return account->findChild<QWidget*>(QString::fromUtf8(aName));
				}
			}
			return nullptr;
		};
		card().sign_out_button()->click();
		wait_for_state([&] { return application->window().session_panel()->status() == core::github_status::no_profile; }, "Sign out ends the restored session");
		// Home's account setup asks gh for its accounts again and connects the same one.
		application->window().home_action()->trigger();
		QApplication::processEvents();
		{
			auto driver = e2e::account_setup_driver{ application->window(), e2e::account_setup_driver::plan{ } };
			driver.begin();
			wait_for_state([&] { return application->window().session_panel()->status() == core::github_status::session_ready && !application->window().account_setup()->isVisible(); }, "the account setup reconnects the gh account");
		}
		expect(application->window().session_panel()->active_profile() == first.Profile, "the account setup's reconnection takes the remembered identity");
		wait_for_state([&] { return row("serverCardCliAccountUsedHere") != nullptr || row("serverCardCliAccountUse") != nullptr; }, "Accounts & hosts lists the gh account gh reported");
		expect(row("serverCardCliAccountUsedHere") != nullptr && row("serverCardCliAccountUse") == nullptr,
			   "the gh account found again is the one this window uses, not a fresh identity to switch to");

		card().sign_out_button()->click();
		wait_for_state([&] { return application->window().session_panel()->status() == core::github_status::no_profile; }, "Sign out ends the reconnected session");
		wait_for_state([&] { return row("serverCardCliAccountUse") != nullptr; }, "the signed-out card offers the gh account again");
		static_cast<QPushButton*>(row("serverCardCliAccountUse"))->click();
		wait_for_state([&] { return application->window().session_panel()->status() == core::github_status::session_ready; }, "Use for this profile reconnects through gh");
		expect(application->window().session_panel()->active_profile() == first.Profile, "the reconnected session takes the remembered identity again");
		wait_for_state([&] { auto saved=store->load({}); return saved && core::select_remembered_connection(*saved).has_value(); }, "the reconnection is durable");
		const auto again = *core::select_remembered_connection(*store->load({ }));
		expect(again.Profile == first.Profile && again.ProfileRevision == first.ProfileRevision && again.Host == first.Host && again.Account == first.Account && again.Login == first.Login,
			   "the remembered profile, revision, host and account are unchanged, so the host authority is too");
		stop(application);
		consent.stop();
	}

	void failed_cli_connect()
	{
		QTemporaryDir temporary;
		auto          options              = app::detail::github_public_path_fixture_options{ };
		options.ApplicationDataRoot        = e2e::private_data_root(temporary);
		options.PublicPreviewEnabledCourse = true;
		options.ViewerNamesAnotherAccount  = true;
		options.GithubCliDiscoveryAccounts = std::vector<app::detail::github_public_path_fixture_options::github_cli_discovery_account>{ { .Hostname = "github.com", .Login = "octo-reviewer" } };
		options.GithubCliInventoryChecks   = std::make_shared<std::atomic_size_t>(0U);
		QTimer consent;
		refuse_questions(consent);
		auto  application = start(options);
		auto& window      = application->window();
		window.show();
		window.home_action()->trigger();
		auto driver = e2e::account_setup_driver{ window, e2e::account_setup_driver::plan{ } };
		driver.begin();
		wait_for_state([&] { return window.session_panel()->status() == core::github_status::session_failed; }, "failed Connect reaches its refusal through the account setup");
		wait_for_state([&] { return window.account_setup()->projection().State.Problem == core::account_setup_problem::connection_failed; }, "and the setup says the account was refused");
		stop(application);
		expect(options.GithubCliInventoryChecks->load() == 1U, "failed Connect drains with only the explicitly requested discovery and no automatic inventory network check");
		consent.stop();
	}

	void forget_server()
	{
		QTemporaryDir temporary;
		auto          options              = app::detail::github_public_path_fixture_options{ };
		options.ApplicationDataRoot        = e2e::private_data_root(temporary);
		options.IndependentWindowReads     = true;
		options.GithubCliDiscoveryAccounts = std::vector<app::detail::github_public_path_fixture_options::github_cli_discovery_account>{ { .Hostname = "ghe.example.invalid", .Login = "octo-reviewer" } };
		QTimer consent;
		refuse_questions(consent);
		auto  application = start(options, app::detail::github_public_path_fixture::ghes_3_18);
		auto& window      = application->window();
		window.show();
		window.home_action()->trigger();
		QApplication::processEvents();
		auto plan     = e2e::account_setup_driver::plan{ };
		plan.Server   = core::account_setup_server::enterprise;
		plan.Hostname = "ghe.example.invalid";
		auto driver   = e2e::account_setup_driver{ window, std::move(plan) };
		driver.begin();
		wait_for_state([&] { return window.session_panel()->status() == core::github_status::session_ready && !window.account_setup()->isVisible(); }, "enterprise CLI connection accepts before Forget");
		consent.stop();
		window.open_settings(qt::settings_page::accounts_and_hosts);
		QApplication::processEvents();
		const auto cards = window.server_cards();
		auto*      card  = *std::ranges::find_if(cards, [](const auto* aCard) { return aCard->hostname() == "ghe.example.invalid"; });
		if (!card->remember_switch()->isChecked()) {
			card->remember_switch()->click();
		}
		wait_for_state([&] { return card->forget_button()->isVisibleTo(card); }, "the retained enterprise server offers Forget");
		card->forget_button()->click();
		QApplication::processEvents();
		auto* confirmation = window.forget_server_confirmation();
		expect(confirmation != nullptr && confirmation->isVisible(), "Forget asks the existing server confirmation");
		confirmation->findChild<QPushButton*>(QStringLiteral("forgetServerConfirm"))->click();
		wait_for_state([&] { return window.session_panel()->status() == core::github_status::no_profile; }, "Forget retires accepted enterprise authority");
		stop(application);
		auto       store = adapters::sqlite::make_remembered_connection_store(*options.ApplicationDataRoot, core::default_bpr_profile_id);
		const auto saved = store->load({ });
		expect(saved && saved->Connections.empty() && saved->LastProfileId != 0, "Forget removes remembered selection while retaining identity allocation");
		options.GithubCliDiscoveryAccounts->clear();
		application = start(options, app::detail::github_public_path_fixture::ghes_3_18);
		expect(application->window().session_panel()->status() == core::github_status::no_profile, "Forget leaves the next launch signed out");
		stop(application);
	}
	/// [[BPR-2502]]. A gh account on a GitHub Enterprise server, remembered
	/// with its server kept, launched while the server cannot be reached (down
	/// for maintenance, or off the VPN). Home shows the account unreachable
	/// with the network as the cause, never the first run; nothing saved
	/// changes; Try again and Home's own recheck reconnect it once the
	/// server answers.
	void unreachable_enterprise_cli()
	{
		QTemporaryDir temporary;
		auto          options              = app::detail::github_public_path_fixture_options{ };
		options.ApplicationDataRoot        = e2e::private_data_root(temporary);
		options.IndependentWindowReads     = true;
		options.RepeatReadSessions         = true;
		options.Offline                    = std::make_shared<app::detail::github_offline_fixture>();
		options.GithubCliDiscoveryAccounts = std::vector<app::detail::github_public_path_fixture_options::github_cli_discovery_account>{ { .Hostname = "ghe.example.invalid", .Login = "octo-reviewer" } };
		QTimer consent;
		refuse_questions(consent);
		auto  application = start(options, app::detail::github_public_path_fixture::ghes_3_18);
		auto& window      = application->window();
		window.show();
		window.home_action()->trigger();
		QApplication::processEvents();
		auto plan     = e2e::account_setup_driver::plan{ };
		plan.Server   = core::account_setup_server::enterprise;
		plan.Hostname = "ghe.example.invalid";
		auto driver   = e2e::account_setup_driver{ window, std::move(plan) };
		driver.begin();
		wait_for_state([&] { return window.session_panel()->status() == core::github_status::session_ready && !window.account_setup()->isVisible(); }, "the enterprise gh account connects");
		window.open_settings(qt::settings_page::accounts_and_hosts);
		QApplication::processEvents();
		{
			const auto cards = window.server_cards();
			auto*      card  = *std::ranges::find_if(cards, [](const auto* aCard) { return aCard->hostname() == "ghe.example.invalid"; });
			if (!card->remember_switch()->isChecked()) {
				card->remember_switch()->click();
			}
			wait_for_state([&] { return card->forget_button()->isVisibleTo(card); }, "the enterprise server is kept");
		}
		auto store = adapters::sqlite::make_remembered_connection_store(*options.ApplicationDataRoot, core::default_bpr_profile_id);
		wait_for_state([&] { auto saved=store->load({}); return saved && core::select_remembered_connection(*saved).has_value(); }, "the gh account is remembered");
		stop(application);
		const auto before = *store->load({ });
		const auto row    = *core::select_remembered_connection(before);

		// The server is down: every request fails on the network.
		options.Offline->Offline.store(true);
		options.GithubCliDiscoveryAccounts->clear();
		application   = start(options, app::detail::github_public_path_fixture::ghes_3_18);
		auto& offline = application->window();
		offline.resize(1280, 820);
		offline.show();
		if (!offline.showing_home()) {
			offline.home_action()->trigger();
		}
		wait_for_state([&] { return offline.session_panel()->status() == core::github_status::session_failed; }, "the remembered account's check fails on the network");
		wait_for_state([&] { return offline.home_account().Cause == core::account_unreachable_cause::network; }, "Home is told the network was the cause");
		wait_for_state([&] { return offline.account_setup()->projection().State.Phase == core::account_setup_phase::idle; }, "no first-run setup stands over the account");
		if (!offline.showing_home()) {
			offline.home_action()->trigger();
		}
		QApplication::processEvents();
		const auto* landing = offline.home_landing();
		expect(offline.home_account().Presence == core::home_account_presence::unreachable && !offline.home_account().BeginsSetup,
			   "the core decides unreachable, not unconfigured");
		expect(offline.showing_home() && landing->isVisible() && landing->state() == qt::landing_state::account_unreachable
				   && landing->title_label()->text() == QStringLiteral("Can't reach ghe.example.invalid")
				   && landing->body_label()->text().contains(QStringLiteral("GitHub CLI account on ghe.example.invalid"))
				   && landing->primary_button()->isVisible() && landing->primary_button()->text() == QStringLiteral("Try again")
				   && landing->secondary_button()->isVisible() && !landing->tertiary_button()->isVisible()
				   && !offline.account_setup()->isVisible(),
			   "Home shows the enterprise account unreachable with Try again, never the first-run Sign in");
		expect(offline.home_list()->queue_shown(), "Home's lists stay for the unreachable account");
		expect(offline.session_panel()->active_profile() == row.Profile, "the unreachable account is the remembered one");
		expect(offline.account_recheck_timer() != nullptr && offline.account_recheck_timer()->isActive(), "Home will check the account again by itself");
		const auto capture = qEnvironmentVariable("BPR_UNREACHABLE_ACCOUNT_CAPTURE");
		if (!capture.isEmpty()) {
			expect(offline.grab().save(capture, "PNG"), "offscreen unreachable capture is written");
		}

		// Try again while the server is still down fails the same way.
		const auto refusals = options.Offline->WireRefusals.load();
		landing->primary_button()->click();
		wait_for_state([&] { return options.Offline->WireRefusals.load() > refusals && offline.session_panel()->status() == core::github_status::session_failed && offline.home_account().Cause == core::account_unreachable_cause::network; },
					   "Try again checks the server again");
		expect(landing->state() == qt::landing_state::account_unreachable, "a second failure stays unreachable");
		const auto kept = store->load({ });
		expect(kept && *kept == before, "a failed connection changes nothing saved");

		// The server answers again; Home's own recheck reconnects it.
		options.Offline->Offline.store(false);
		wait_for_state([&] { return offline.account_recheck_timer()->isActive(); }, "the recheck is waiting");
		offline.account_recheck_timer()->start(1);
		wait_for_state([&] { return offline.session_panel()->status() == core::github_status::session_ready; }, "Home's recheck reconnects the account once the server answers");
		QApplication::processEvents();
		expect(offline.session_panel()->active_profile() == row.Profile && landing->state() == qt::landing_state::choose_pull_request && !offline.account_recheck_timer()->isActive(),
			   "the same account is back, signed in, and the recheck stops");
		offline.open_settings(qt::settings_page::accounts_and_hosts);
		QApplication::processEvents();
		{
			const auto cards = offline.server_cards();
			auto*      card  = *std::ranges::find_if(cards, [](const auto* aCard) { return aCard->hostname() == "ghe.example.invalid"; });
			expect(card->remember_switch()->isChecked(), "the kept enterprise server is still kept");
		}
		stop(application);
		consent.stop();
	}

	/// [[BPR-2541]]. Holds the window's own /user read while the course asks,
	/// so a session is being established for as long as it needs.
	struct viewer_gate
	{
		std::mutex                  Mutex;
		std::condition_variable_any Changed;
		bool                        Held    = false;
		std::size_t                 Waiting = 0U;

		void pass(const std::stop_token& aStop)
		{
			auto lock = std::unique_lock{ Mutex };
			if (!Held) {
				return;
			}
			++Waiting;
			static_cast<void>(Changed.wait(lock, aStop, [this] { return !Held; }));
		}
		void hold()
		{
			const auto lock = std::scoped_lock{ Mutex };
			Held            = true;
		}
		void release()
		{
			{
				const auto lock = std::scoped_lock{ Mutex };
				Held            = false;
			}
			Changed.notify_all();
		}
		[[nodiscard]] auto waiting() -> std::size_t
		{
			const auto lock = std::scoped_lock{ Mutex };
			return Waiting;
		}
	};

	void native_replacement_and_legacy()
	{
		QTemporaryDir temporary;
		auto          options              = app::detail::github_public_path_fixture_options{ };
		options.ApplicationDataRoot        = e2e::private_data_root(temporary);
		options.PublicPreviewEnabledCourse = true;
		options.IndependentWindowReads     = true;
		options.RepeatReadSessions         = true;
		options.RegisteredDeviceCourse     = true;
		options.DeviceRefreshCourse        = true;
		options.PersistDeviceBindings      = true;
		options.SharedDeviceVault          = app::detail::make_shared_github_fixture_vault();
		options.Offline                    = std::make_shared<app::detail::github_offline_fixture>();
		options.GithubCliDiscoveryAccounts = std::vector<app::detail::github_public_path_fixture_options::github_cli_discovery_account>{ { .Hostname = "github.com", .Login = "octo-reviewer" } };
		options.DeviceAuthorizationPending = std::make_shared<std::atomic_bool>(false);
		auto viewer                        = std::make_shared<viewer_gate>();
		options.BeforeViewerIdentity       = [viewer](const std::stop_token& aStop) { viewer->pass(aStop); };
		auto store                         = adapters::sqlite::make_remembered_connection_store(*options.ApplicationDataRoot, core::default_bpr_profile_id);
		auto application                   = start(options);
		auto showCard                      = [&]() -> qt::server_card& {
			application->window().show();
			application->window().open_settings(qt::settings_page::accounts_and_hosts);
			QApplication::processEvents();
			const auto cards = application->window().server_cards();
			return **std::ranges::find_if(cards, [](const auto* aCard) { return aCard->hostname() == "github.com"; });
		};
		static_cast<void>(showCard());
		begin_setup(application->window(), core::account_setup_way::browser);
		wait_for_state([&] { return application->window().session_panel()->status() == core::github_status::session_ready; }, "initial device grant is accepted");
		wait_for_state([&] { return github_application_fixture_access::device_binding_durable(*application); }, "older native grant is durably resumable before replacement");
		wait_for_state([&] { auto saved=store->load({}); const auto row=saved ? core::select_remembered_connection(*saved) : std::nullopt; return row && row->Transport == core::remembered_connection_transport::native_device; }, "initial device choice is durable");
		const auto native = *core::select_remembered_connection(*store->load({ }));
		// Begin another native attempt, then explicitly choose CLI beside it.
		options.DeviceAuthorizationPending->store(true);
		begin_setup(application->window(), core::account_setup_way::browser);
		wait_for_state([&] { return application->window().device_authorization()->signing_in(); }, "replacement device flow waits");
		QTimer consent;
		refuse_questions(consent);
		std::size_t asks = 0U;
		// [[BPR-2541]]. Product races found by RFC-BPR-0136's jitter (seed
		// 1818949721), while the window's own account was established again
		// (a device credential renewed) beside a CLI setup. First: the gh
		// check that session ended was dropped unanswered, or answered "gh
		// could not be checked"; it now runs again once the session settles.
		auto* const setup = application->window().account_setup();
		viewer->hold();
		application->window().begin_account_setup(core::account_setup_server::github_com, "github.com", core::account_setup_way::github_cli);
		application->window().connect_github_profile(native.Profile);
		const auto checking = [&] { return application->window().github_cli_discovery_status()->text() == QStringLiteral("Checking GitHub CLI accounts…"); };
		wait_for_state([&] { return viewer->waiting() != 0U && !checking(); }, "gh is checked while the window's own account is being established");
		expect(setup->projection().State.Phase == core::account_setup_phase::inspecting_cli,
			   "the setup's gh check waits for the session, phase " + std::to_string(static_cast<int>(setup->projection().State.Phase)) + ", problem "
				   + std::to_string(static_cast<int>(setup->projection().State.Problem)));
		viewer->release();
		wait_for_state([&] { return setup->projection().State.Phase == core::account_setup_phase::choosing_account && !setup->projection().State.Accounts.empty(); }, "once it settles, gh's accounts are listed for Connect", [&] { std::cerr << "native-cli:phase=" << static_cast<int>(setup->projection().State.Phase) << ":accounts=" << setup->projection().State.Accounts.size() << ":problem=" << static_cast<int>(setup->projection().State.Problem) << ":visible=" << setup->isVisible() << ":status=" << static_cast<int>(application->window().session_panel()->status()) << '\n'; });
		expect(setup->projection().State.Problem == core::account_setup_problem::none && application->window().session_panel()->status() == core::github_status::session_ready, "and the window's own account is established");
		// Second: the same account established again while gh's accounts
		// waited for Connect was taken as the setup's new account; the setup
		// said connected and closed, and the CLI was never connected. It is
		// not the setup's: gh's list stays for Connect.
		auto establishing = false;
		application->window().connect_github_profile(native.Profile);
		wait_for_state([&] {
			const auto status = application->window().session_panel()->status();
			establishing      = establishing || status == core::github_status::establishing_session;
			return establishing && status == core::github_status::session_ready;
		},
					   "the window's own account is established again");
		expect(application->window().session_panel()->active_profile() == native.Profile, "it is the same account");
		expect(setup->isVisible() && setup->projection().State.Phase == core::account_setup_phase::choosing_account && setup->projection().State.Way == core::account_setup_way::github_cli,
			   "the CLI setup still lists gh's accounts for Connect, phase " + std::to_string(static_cast<int>(setup->projection().State.Phase)));
		auto cliDriver = std::make_unique<e2e::account_setup_driver>(application->window(), e2e::account_setup_driver::plan{ });
		wait_for_state([&] { auto saved=store->load({}); const auto row=saved ? core::select_remembered_connection(*saved) : std::nullopt; return row && row->Transport == core::remembered_connection_transport::github_cli; }, "explicit CLI replacement is durable", [&] { const auto evidence=github_application_fixture_access::evidence(*application); std::cerr << "native-cli:status=" << application->window().session_panel()->status_text() << ":diagnostic=" << application->window().session_panel()->diagnostic_text() << ":asks=" << asks << ":factories=" << evidence.AccountFactoryCalls << ":wire=" << evidence.RecordingFailure << ":setup=" << (setup != nullptr && setup->isVisible()) << ":phase=" << (setup != nullptr ? static_cast<int>(setup->projection().State.Phase) : -1) << ":problem=" << (setup != nullptr ? static_cast<int>(setup->projection().State.Problem) : -1) << ":way=" << (setup != nullptr ? static_cast<int>(setup->picked_way()) : -1) << ":signing_in=" << application->window().device_authorization()->signing_in() << ":connects=" << cliDriver->connects() << '\n'; });
		const auto cli = *core::select_remembered_connection(*store->load({ }));
		asks += cliDriver->connects();
		expect(asks == 1U && cli.Profile != native.Profile && cli.Host == native.Host, "CLI replacement has a distinct stable connection on the same server");
		cliDriver.reset();
		options.DeviceAuthorizationPending->store(false);
		const auto priorVaultAttempts = github_application_fixture_access::evidence(*application).VaultRetrieveAttempts;
		stop(application);
		options.GithubCliDiscoveryAccounts->clear();
		application = start(options);
		wait_for_state([&] { return application->window().session_panel()->status() == core::github_status::session_ready; }, "CLI restores while the older device grant remains");
		expect(application->window().session_panel()->active_profile() == cli.Profile && github_application_fixture_access::evidence(*application).VaultRetrieveAttempts == priorVaultAttempts, "older device material cannot replace the saved CLI connection");
		options.DeviceAuthorizationPending->store(true);
		begin_setup(application->window(), core::account_setup_way::browser);
		wait_for_state([&] { return application->window().device_authorization()->signing_in() && !application->window().device_authorization()->user_code_field()->text().isEmpty(); }, "native attempt is pending beside the restored CLI authority");
		const auto storesBeforeSignOut = github_application_fixture_access::evidence(*application).VaultStores;
		const auto cardsBeforeSignOut  = application->window().server_cards();
		(*std::ranges::find_if(cardsBeforeSignOut, [](const auto* aCard) { return aCard->hostname() == "github.com"; }))->sign_out_button()->click();
		wait_for_state([&] { return !core::select_remembered_connection(*store->load({ })); }, "CLI Sign out disables reuse beside the older device grant");
		options.DeviceAuthorizationPending->store(false);
		QElapsedTimer late;
		late.start();
		while (late.elapsed() < 7000) {
			QApplication::processEvents();
			QThread::msleep(1);
		}
		expect(application->window().session_panel()->status() == core::github_status::no_profile && !core::select_remembered_connection(*store->load({ })) && github_application_fixture_access::evidence(*application).VaultStores == storesBeforeSignOut, "late device authorization cannot undo Sign out or persist a replacement");
		stop(application);
		application = start(options);
		expect(application->window().session_panel()->status() == core::github_status::no_profile && github_application_fixture_access::evidence(*application).VaultRetrieveAttempts == priorVaultAttempts, "CLI Sign out cannot resurrect the prior device grant on restart");
		options.GithubCliDiscoveryAccounts->push_back({ .Hostname = "github.com", .Login = "octo-reviewer" });
		stop(application);
		application = start(options);
		application->window().show();
		application->window().home_action()->trigger();
		cliDriver = std::make_unique<e2e::account_setup_driver>(application->window(), e2e::account_setup_driver::plan{ });
		cliDriver->begin();
		wait_for_state([&] { return application->window().session_panel()->status() == core::github_status::session_ready && !application->window().account_setup()->isVisible(); }, "explicit CLI selection reconnects after disabled reuse");
		asks += cliDriver->connects();
		cliDriver.reset();
		wait_for_state([&] { auto saved=store->load({}); return saved && core::select_remembered_connection(*saved).has_value(); }, "explicit retry has durable metadata");
		const auto retriedCli = *core::select_remembered_connection(*store->load({ }));
		options.DeviceAuthorizationPending->store(true);
		begin_setup(application->window(), core::account_setup_way::browser);
		wait_for_state([&] { return application->window().device_authorization()->signing_in() && !application->window().device_authorization()->user_code_field()->text().isEmpty(); }, "native replacement offers its code", [&] { std::cerr << "native-begin:status=" << application->window().session_panel()->status_text() << ":stage=" << static_cast<int>(application->status().DeviceAuthorizationStage) << ":submissions=" << github_application_fixture_access::evidence(*application).DeviceTransportSubmissions << '\n'; });
		setup_back(application->window());
		wait_for_state([&] { return !application->window().device_authorization()->signing_in(); }, "native replacement cancels");
		expect(*core::select_remembered_connection(*store->load({ })) == retriedCli, "cancelled replacement preserves the complete durable CLI choice");
		options.DeviceAuthorizationPending->store(false);
		options.Offline->Offline.store(true);
		begin_setup(application->window(), core::account_setup_way::browser);
		wait_for_state([&] { return application->window().session_panel()->status() == core::github_status::session_failed; }, "offline native replacement fails validation visibly");
		expect(*core::select_remembered_connection(*store->load({ })) == retriedCli, "unsuccessful native replacement preserves durable CLI authority");
		options.Offline->Offline.store(false);
		begin_setup(application->window(), core::account_setup_way::browser);
		wait_for_state([&] { auto saved=store->load({}); const auto row=saved ? core::select_remembered_connection(*saved) : std::nullopt; return row && row->Transport == core::remembered_connection_transport::native_device; }, "successful native sign-in atomically replaces CLI");
		const auto replacement = *core::select_remembered_connection(*store->load({ }));
		expect(replacement.Profile != cli.Profile && replacement.Profile.value() > cli.Profile.value(), "successful native replacement receives fresh identity");
		wait_for_state([&] { return github_application_fixture_access::device_binding_durable(*application); }, "native replacement retains established device-grant durability", [&] { const auto evidence=github_application_fixture_access::evidence(*application); std::cerr << "native-durable:status=" << application->window().session_panel()->status_text() << ":reason=" << application->window().session_panel()->diagnostic_text() << ":refresh=" << static_cast<int>(application->status().DeviceAuthorizationRefreshState) << ":stores=" << evidence.VaultStores << ":attempts=" << evidence.VaultStoreAttempts << '\n'; });
		stop(application);
		application = start(options);
		wait_for_state([&] { return application->window().session_panel()->status() == core::github_status::session_ready; }, "native replacement is the next launch's choice", [&] { const auto evidence=github_application_fixture_access::evidence(*application); std::cerr << "native-restore:status=" << application->window().session_panel()->status_text() << ":reason=" << application->window().session_panel()->diagnostic_text() << ":vault=" << evidence.VaultRetrieveAttempts << ":wire=" << evidence.RecordingFailure << '\n'; });
		expect(application->window().session_panel()->active_profile() == replacement.Profile && asks == 2, "restart retains native identity without CLI trust");
		showCard().sign_out_button()->click();
		wait_for_state([&] { return !core::select_remembered_connection(*store->load({ })); }, "native sign-out durably disables reuse");
		const auto signedOutVaultAttempts = github_application_fixture_access::evidence(*application).VaultRetrieveAttempts;
		stop(application);
		application = start(options);
		expect(application->window().session_panel()->status() == core::github_status::no_profile && github_application_fixture_access::evidence(*application).VaultRetrieveAttempts == signedOutVaultAttempts, "disabled reuse does not resurrect any older device binding");
		stop(application);
		consent.stop();
	}

	// [[BPR-1858]]. Reset everything leaves the composed app at the first-run
	// sign-in, not connected through gh, and the next launch does not reconnect
	// through gh until Use GitHub CLI is chosen and trusted again. gh itself is
	// never asked anything by the reset.
	void reset_everything_disconnects_github_cli()
	{
		QTemporaryDir temporary;
		auto          options              = app::detail::github_public_path_fixture_options{ };
		options.ApplicationDataRoot        = e2e::private_data_root(temporary);
		options.PublicPreviewEnabledCourse = true;
		options.IndependentWindowReads     = true;
		options.RepeatReadSessions         = true;
		expect(options.ApplicationDataRoot.has_value(), "private root");
		options.GithubCliDiscoveryAccounts = std::vector<app::detail::github_public_path_fixture_options::github_cli_discovery_account>{ { .Hostname = "github.com", .Login = "octo-reviewer" } };
		options.GithubCliInventoryChecks   = std::make_shared<std::atomic_size_t>(0U);
		QTimer consent;
		refuse_questions(consent);
		std::size_t prompts = 0U;
		// The GitHub CLI way from the first-run Home's account setup: gh's
		// account is listed and chosen, and Connect is the consent.
		std::unique_ptr<e2e::account_setup_driver> driver;
		const auto                                 chooseCli = [&](app::github_application& aApplication) {
			auto& window = aApplication.window();
			window.show();
			window.home_action()->trigger();
			QApplication::processEvents();
			expect(window.account_setup()->isVisible() && window.account_setup()->projection().GithubCliOffered, "Home is the first-run account setup, with the GitHub CLI way");
			driver = std::make_unique<e2e::account_setup_driver>(window, e2e::account_setup_driver::plan{ });
			driver->begin();
		};
		auto application = start(options);
		chooseCli(*application);
		wait_for_state([&] { return application->window().session_panel()->status() == core::github_status::session_ready; }, "explicit CLI selection accepts authenticated viewer");
		prompts += driver->connects();
		expect(prompts == 1U, "the first CLI selection consents once, with Connect");
		auto store = adapters::sqlite::make_remembered_connection_store(*options.ApplicationDataRoot, core::default_bpr_profile_id);
		wait_for_state([&] { auto saved=store->load({}); return saved && holds_cli(*saved); }, "the CLI selection is remembered");
		const auto before = *store->load({ });
		stop(application);

		const auto checksBeforeReset = options.GithubCliInventoryChecks->load();
		auto       reset             = options;
		reset.DataReset              = core::profile_data_reset_request{ core::profile_data_reset::everything, true, false };
		application                  = start(reset);
		const auto report            = github_application_fixture_access::take_profile_data_reset_report(*application);
		expect(report && report->Outcome.Reason == core::release_maintenance_reason::none && report->Outcome.SignedOut && !report->Outcome.ConnectionsRetained,
			   "Reset everything reports the GitHub CLI connection forgotten");
		auto& window = application->window();
		window.show();
		window.home_action()->trigger();
		QApplication::processEvents();
		expect(window.session_panel()->status() == core::github_status::no_profile, "after Reset everything the app is not connected");
		expect(window.home_landing()->state() == qt::landing_state::sign_in, "after Reset everything Home is the first-run Sign in to GitHub");
		const auto after = store->load({ });
		expect(after && !holds_cli(*after) && !core::select_remembered_connection(*after), "no GitHub CLI choice is remembered");
		expect(after->LastProfileId == before.LastProfileId && after->LastHostId == before.LastHostId, "identity high-water marks are kept");
		expect(prompts == 1 && options.GithubCliInventoryChecks->load() == checksBeforeReset, "the reset asks gh nothing and trusts nothing");
		stop(application);

		application = start(options);
		application->window().show();
		QApplication::processEvents();
		expect(application->window().session_panel()->status() == core::github_status::no_profile && prompts == 1
				   && options.GithubCliInventoryChecks->load() == checksBeforeReset,
			   "the next launch does not reconnect through gh");
		// Forget's fresh host identity is outside this fixture's one recorded
		// host, so the course stops at the trust question the choice asks again.
		chooseCli(*application);
		wait_for_state([&] { return driver->connects() == 1U; }, "choosing the GitHub CLI way again asks for Connect again");
		stop(application);
		consent.stop();
	}

	// [[BPR-1858]]. Reset connections and Reset everything sign out a sign-in
	// made in the app: its vault entries go through the fixture vault (never
	// the keychain), its device bindings go, every remembered connection is
	// forgotten, and the app reopens at Sign in to GitHub and stays there.
	// Reset connections keeps the profile's other stores as the same files.
	void reset_signs_out_a_native_sign_in(const core::profile_data_reset aReset)
	{
		QTemporaryDir temporary;
		auto          options              = app::detail::github_public_path_fixture_options{ };
		options.ApplicationDataRoot        = e2e::private_data_root(temporary);
		options.PublicPreviewEnabledCourse = true;
		options.IndependentWindowReads     = true;
		options.RepeatReadSessions         = true;
		options.RegisteredDeviceCourse     = true;
		options.DeviceRefreshCourse        = true;
		options.PersistDeviceBindings      = true;
		options.SharedDeviceVault          = app::detail::make_shared_github_fixture_vault();
		options.DeviceAuthorizationPending = std::make_shared<std::atomic_bool>(false);
		expect(options.ApplicationDataRoot.has_value(), "private root");
		const auto state       = *options.ApplicationDataRoot / "state" / "v1";
		auto       store       = adapters::sqlite::make_remembered_connection_store(*options.ApplicationDataRoot, core::default_bpr_profile_id);
		auto       application = start(options);
		application->window().show();
		begin_setup(application->window(), core::account_setup_way::browser);
		wait_for_state([&] { return application->window().session_panel()->status() == core::github_status::session_ready; }, "the device sign-in is accepted");
		wait_for_state([&] { return github_application_fixture_access::device_binding_durable(*application); }, "the device sign-in is durably resumable");
		wait_for_state([&] { auto saved=store->load({}); const auto row=saved ? core::select_remembered_connection(*saved) : std::nullopt; return row && row->Transport == core::remembered_connection_transport::native_device; }, "the device choice is remembered");
		stop(application);
		expect(app::detail::github_fixture_vault_holds_entry(options.SharedDeviceVault), "the vault holds the sign-in before the reset");
		expect(std::filesystem::exists(state / "device-bindings.sqlite3"), "the device binding exists before the reset");
		application = start(options);
		wait_for_state([&] { return application->window().session_panel()->status() == core::github_status::session_ready; }, "without a reset the sign-in is restored at launch");
		stop(application);

		// The stores Reset connections keeps, by native file identity.
		const auto kept   = std::array{ "review-queue.sqlite3", "workbench-settings.sqlite3", "appearance-settings.sqlite3", "epoch-catalog.sqlite3", "window-restoration.sqlite3" };
		auto       before = std::vector<std::optional<tests::sqlite_contract::file_identity>>{ };
		for (const auto* each : kept) {
			before.push_back(tests::sqlite_contract::identity_of(state / each));
		}
		expect(before.front().has_value() && before[3].has_value(), "the profile made its saved-sources and cache stores");
		const auto marks = *store->load({ });

		auto reset        = options;
		reset.DataReset   = core::profile_data_reset_request{ aReset, core::profile_data_reset_destructive(aReset), false };
		application       = start(reset);
		const auto report = github_application_fixture_access::take_profile_data_reset_report(*application);
		expect(report && report->Outcome.Reason == core::release_maintenance_reason::none && report->Outcome.SignedOut && !report->Outcome.ConnectionsRetained,
			   "the reset reports that it signed out");
		auto& window = application->window();
		window.show();
		window.home_action()->trigger();
		QApplication::processEvents();
		expect(window.session_panel()->status() == core::github_status::no_profile, "after the reset the app is not signed in");
		expect(window.home_landing()->state() == qt::landing_state::sign_in, "after the reset Home is the first-run Sign in to GitHub");
		expect(!app::detail::github_fixture_vault_holds_entry(options.SharedDeviceVault), "no vault entry is left");
		expect(!std::filesystem::exists(state / "device-bindings.sqlite3"), "the device binding is gone");
		const auto after = store->load({ });
		expect(after && !core::holds_remembered_connection(*after) && after->LastProfileId == marks.LastProfileId && after->LastHostId == marks.LastHostId,
			   "no connection is remembered and the identity high-water marks are kept");
		for (std::size_t index = 0U; index < kept.size(); ++index) {
			const auto now = tests::sqlite_contract::identity_of(state / kept[index]);
			if (aReset == core::profile_data_reset::connections) {
				expect(!before[index] || now == before[index], "Reset connections keeps the profile's other stores as the same files");
			} else if (before[index]) {
				expect(now != before[index], "Reset everything removes them");
			}
		}
		stop(application);

		application = start(options);
		application->window().show();
		QApplication::processEvents();
		expect(application->window().session_panel()->status() == core::github_status::no_profile, "the next launch stays signed out");
		stop(application);
	}
}
int main(int aArgc, char** aArgv)
try {
	QApplication qt{ aArgc, aArgv };
	run();
	returning_cli_account_keeps_its_identity();
	failed_cli_connect();
	forget_server();
	unreachable_enterprise_cli();
	native_replacement_and_legacy();
	reset_everything_disconnects_github_cli();
	reset_signs_out_a_native_sign_in(core::profile_data_reset::connections);
	reset_signs_out_a_native_sign_in(core::profile_data_reset::everything);
	std::cout << "remembered-connection-public-path-tests:pass\n";
} catch (const std::exception& aError) {
	std::cerr << aError.what() << '\n';
	return 1;
}
