#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "bpr/qt/github_session_panel.hpp"
#include "bpr/qt/settings_window.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"

#include <QApplication>
#include <QElapsedTimer>
#include <QPushButton>
#include <QTemporaryDir>
#include <QThread>
#include <QToolButton>

#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <string_view>
#include <utility>

namespace {
	using namespace bpr;
	using app::detail::github_application_fixture_access;
	using bpr::tests::expect;
	using bpr::tests::wait_for_state;

	/// \brief The course's clock, started by its first reading in `main`.
	[[nodiscard]] auto course_clock() -> QElapsedTimer&
	{
		static auto clock = [] {
			auto started = QElapsedTimer{ };
			started.start();
			return started;
		}();
		return clock;
	}

	/// \brief A state wait that names itself and the course's elapsed time
	/// once it holds.
	///
	/// \details [[BPR-2659]]. The course's seven lifetimes printed nothing
	/// until they all passed. Each wait's 60 s ceiling equals the row's 60 s
	/// CTest timeout, so a slow course was killed before any wait could name
	/// itself, and 0.6.0 builds 171 and 174 on Windows left an empty
	/// `***Timeout`. Unbuffered, so a kill keeps every line already written.
	void waited(const std::function<bool()>& aCondition, const std::string_view aWhat)
	{
		wait_for_state(aCondition, aWhat);
		std::cerr << "device-binding-restart: " << aWhat << " elapsed_ms=" << course_clock().elapsed() << '\n';
	}

	void shutdown(app::github_application& aApp)
	{
		aApp.begin_shutdown();
		waited([&aApp] { return aApp.status().ShutdownComplete; }, "all composed hosts quiesce");
	}
}
int main(int aArgc, char** aArgv)
try {
	static_cast<void>(course_clock());
	QApplication  qt{ aArgc, aArgv };
	QTemporaryDir temporary;
	expect(temporary.isValid(), "private temporary application root");
	app::detail::github_public_path_fixture_options options;
	options.ApplicationDataRoot = e2e::private_data_root(temporary);
	expect(options.ApplicationDataRoot.has_value(), "private desktop test root under the canonical storage policy");
	options.RegisteredDeviceCourse = true;
	options.PersistDeviceBindings  = true;
	options.SharedDeviceVault      = app::detail::make_shared_github_fixture_vault();
	{
		std::unique_ptr<bpr::app::github_application> first;
		auto                                          startupTerminal = false;
		auto                                          startup         = github_application_fixture_access::start(app::detail::github_public_path_fixture::github_com, options, [&](auto aResult) {
			startupTerminal = true;
			if (aResult) {
				first = std::move(*aResult);
			}
		});
		waited([&] { return startupTerminal && startup && startup->is_quiescent(); }, "application startup reaches a terminal");
		expect(first != nullptr, "application startup succeeds");
		first->select_device_authorization();
		waited([&first] { return github_application_fixture_access::device_binding_durable(*first); }, "first lifetime persists a settled grant");
		expect(first->status().DeviceAuthorizationRefreshRotations == 0U, "first lifetime does not rotate early");
		shutdown(*first);
		const auto evidence = github_application_fixture_access::evidence(*first);
		expect(evidence.SecretRetained && evidence.RefreshRetained, "orderly shutdown retains accepted device pair");
	}
	// Simulates a later launch near expiry. Both hosts and the metadata connection are new;
	// only this test's runtime vault object survives. No token is serialized.
	options.DeviceWallOffsetSeconds = 28790;
	{
		std::unique_ptr<bpr::app::github_application> second;
		auto                                          startupTerminal = false;
		auto                                          startup         = github_application_fixture_access::start(app::detail::github_public_path_fixture::github_com, options, [&](auto aResult) {
			startupTerminal = true;
			if (aResult) {
				second = std::move(*aResult);
			}
		});
		waited([&] { return startupTerminal && startup && startup->is_quiescent(); }, "application startup reaches a terminal");
		expect(second != nullptr, "application startup succeeds");
		waited([&second] { return second->status().DeviceAuthorizationRefreshResumes == 1U; }, "fresh hosts resume durable exact binding");
		expect(second->status().DeviceAuthorizationRefreshRotations == 0U, "first refresh remains deferred after resume");
		expect(github_application_fixture_access::evidence(*second).DeviceTransportSubmissions == 0U, "resume sends no immediate token exchange");
		waited([&second] { return second->status().DeviceAuthorizationRefreshRotations == 1U && github_application_fixture_access::device_binding_durable(*second); }, "one deferred rotation settles and persists");
		expect(second->status().DeviceAuthorizationRefreshResumes == 1U, "rotation does not count as another startup resume");
		second->window().show();
		QApplication::processEvents();
		expect(!second->window().grab().isNull(), "rendered composed session panel");
		// [[BPR-0646]] moved the session chrome and [[BPR-0660]] the account
		// card onto Settings > Accounts and hosts, so the reviewer opens that
		// page to sign out. [[BPR-0771]] left one Sign out, on the signed-in host's card.
		second->window().open_settings(qt::settings_page::accounts_and_hosts);
		QApplication::processEvents();
		auto* settings = second->window().settings();
		expect(settings != nullptr && settings->isVisible(), "Accounts and hosts settings are visible");
		qt::server_card* signedInCard = nullptr;
		for (auto* const card : second->window().server_cards()) {
			if (card->signed_in()) {
				signedInCard = card;
			}
		}
		auto* const cardSignOut = signedInCard != nullptr ? signedInCard->sign_out_button() : nullptr;
		expect(cardSignOut != nullptr && cardSignOut->isVisible() && cardSignOut->text() == QStringLiteral("Sign out"),
			   "the signed-in host's card offers Sign out while the session is accepted");
		expect(settings->findChild<QWidget*>(QStringLiteral("signOutGithubButton")) == nullptr,
			   "the retired session strip's Sign out is not on the page");
		cardSignOut->click();
		waited([&second] {const auto evidence=github_application_fixture_access::evidence(*second);return !evidence.SecretRetained && !evidence.RefreshRetained; }, "Sign out exact-deletes both slots");
		shutdown(*second);
	}
	{
		std::unique_ptr<bpr::app::github_application> third;
		auto                                          startupTerminal = false;
		auto                                          startup         = github_application_fixture_access::start(app::detail::github_public_path_fixture::github_com, options, [&](auto aResult) {
			startupTerminal = true;
			if (aResult) {
				third = std::move(*aResult);
			}
		});
		waited([&] { return startupTerminal && startup && startup->is_quiescent(); }, "application startup reaches a terminal");
		expect(third != nullptr, "application startup succeeds");
		waited([&third] { return github_application_fixture_access::device_binding_store_idle(*third); }, "third lifetime completes startup metadata load");
		expect(third->window().session_panel()->status() == core::github_status::no_profile, "completed startup load leaves signed-out identity inactive");
		shutdown(*third);
		expect(third->status().DeviceAuthorizationRefreshResumes == 0U, "third lifetime cannot resume signed-out binding");
		expect(!github_application_fixture_access::evidence(*third).SecretRetained, "third lifetime retains no material");
	}
	{
		std::unique_ptr<bpr::app::github_application> manual;
		auto                                          startupTerminal = false;
		auto                                          startup         = github_application_fixture_access::start(app::detail::github_public_path_fixture::github_com, options, [&](auto aResult) {
			startupTerminal = true;
			if (aResult) {
				manual = std::move(*aResult);
			}
		});
		waited([&] { return startupTerminal && startup && startup->is_quiescent(); }, "application startup reaches a terminal");
		expect(manual != nullptr, "application startup succeeds");
		manual->select_device_authorization();
		waited([&manual] { return github_application_fixture_access::device_binding_durable(*manual); }, "replacement course earns a durable device grant");
		// [[BPR-0771]]. The picker row's Connect is retired; the window's Connect
		// action is the same manual-token enrollment for the chosen host.
		manual->window().github_connect_action()->trigger();
		waited([&manual] {const auto evidence=github_application_fixture_access::evidence(*manual);return evidence.SecretRetained && !evidence.RefreshRetained && evidence.VaultStoredDigest==evidence.LastEnrollmentDigest; }, "manual replacement removes device refresh and stores only pasted access");
		expect(!github_application_fixture_access::device_binding_durable(*manual), "manual replacement is session-only");
		shutdown(*manual);
		expect(!github_application_fixture_access::evidence(*manual).SecretRetained, "manual access is deleted on shutdown");
	}
	{
		std::unique_ptr<bpr::app::github_application> last;
		auto                                          startupTerminal = false;
		auto                                          startup         = github_application_fixture_access::start(app::detail::github_public_path_fixture::github_com, options, [&](auto aResult) {
			startupTerminal = true;
			if (aResult) {
				last = std::move(*aResult);
			}
		});
		waited([&] { return startupTerminal && startup && startup->is_quiescent(); }, "application startup reaches a terminal");
		expect(last != nullptr, "application startup succeeds");
		waited([&last] { return github_application_fixture_access::device_binding_store_idle(*last); }, "post-manual startup load completes");
		expect(last->window().session_panel()->status() == core::github_status::no_profile && last->status().DeviceAuthorizationRefreshResumes == 0U, "manual replacement cannot resume after restart");
		shutdown(*last);
	}
	options.DeviceWallOffsetSeconds = 0;
	{
		std::unique_ptr<bpr::app::github_application> seed;
		auto                                          startupTerminal = false;
		auto                                          startup         = github_application_fixture_access::start(app::detail::github_public_path_fixture::github_com, options, [&](auto aResult) {
			startupTerminal = true;
			if (aResult) {
				seed = std::move(*aResult);
			}
		});
		waited([&] { return startupTerminal && startup && startup->is_quiescent(); }, "application startup reaches a terminal");
		expect(seed != nullptr, "application startup succeeds");
		seed->select_device_authorization();
		waited([&seed] { return github_application_fixture_access::device_binding_durable(*seed); }, "preview regression seeds a remembered grant");
		shutdown(*seed);
	}
	options.DeviceWallOffsetSeconds = 28790;
	// [[BPR-0811]]. This lifetime needs the signed-out mode to exist. The
	// shipped selection offers it only on macOS ([[BPR-0316]]); Windows and
	// Linux keep it unavailable until their own acceptance slices, so the
	// recorded fixture's forced selection states the precondition here rather
	// than inheriting it from the host platform. On macOS it changes nothing.
	options.PublicPreviewEnabledCourse = true;
	{
		std::unique_ptr<bpr::app::github_application> preview;
		auto                                          startupTerminal = false;
		auto                                          startup         = github_application_fixture_access::start(app::detail::github_public_path_fixture::github_com, options, [&](auto aResult) {
			startupTerminal = true;
			if (aResult) {
				preview = std::move(*aResult);
			}
		});
		waited([&] { return startupTerminal && startup && startup->is_quiescent(); }, "application startup reaches a terminal");
		expect(preview != nullptr, "application startup succeeds");
		waited([&preview] { return preview->status().DeviceAuthorizationRefreshResumes == 1U; }, "preview regression resumes near-expiry device grant");
		preview->activate_public_preview();
		waited([&preview] { return preview->window().session_panel()->public_preview_signed_out(); }, "ordinary Public preview selection becomes active");
		QElapsedTimer retiredRenewal;
		retiredRenewal.start();
		waited([&retiredRenewal] { return retiredRenewal.elapsed() >= 6000; }, "retired near-expiry renewal deadline passes");
		expect(preview->window().session_panel()->public_preview_signed_out(), "retired device renewal must not deactivate the newly selected Public preview");
		shutdown(*preview);
	}
	std::cout << "REFRESH_RESUMES:1\ndevice-binding-restart-tests:pass\n";
	return EXIT_SUCCESS;
} catch (...) {
	return bpr::tests::failing_exit();
}
