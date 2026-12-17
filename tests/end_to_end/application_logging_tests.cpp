#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../../src/app/src/terminal_diagnostics.hpp"
#include "../support/diagnostic_files.hpp"
#include "../support/diagnostic_json.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "bpr/logging/quill_log.hpp"
#include "bpr/qt/github_session_panel.hpp"
#include "private_data_root.hpp"
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QLineEdit>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QThread>
#include <algorithm>
#include <cctype>
#include <charconv>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
namespace {
	using bpr::tests::expect;
	[[nodiscard]] auto window_session(std::string_view aRecord) -> std::string
	{
		constexpr std::string_view field = "\"window_label\":\"";
		const auto                 start = aRecord.find(field);
		if (start == std::string_view::npos) {
			return { };
		}
		aRecord.remove_prefix(start + field.size());
		return std::string{ aRecord.substr(0, aRecord.find('"')) };
	}

	void expect_epoch_session(const std::string& aText)
	{
		const auto accepted = aText.find("\"op\":\"github.pull_request\",\"outcome\":\"succeeded\"");
		expect(accepted != std::string::npos, "a successful PR read precedes epoch preparation");
		const auto  session = window_session(std::string_view{ aText }.substr(accepted, aText.find('\n', accepted) - accepted));
		std::size_t count   = 0U;
		for (auto position = aText.find("\"op\":\"epoch\","); position != std::string::npos; position = aText.find("\"op\":\"epoch\",", position + 1U)) {
			const auto record = std::string_view{ aText }.substr(position, aText.find('\n', position) - position);
			expect(window_session(record) == session, "every composed epoch diagnostic belongs to the accepted PR window");
			++count;
		}
		expect(count != 0U, "the composed cache refusal emits epoch diagnostics");
	}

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

	/// \brief The longest a single wait may take before it fails naming itself.
	///
	/// \details Under the row's 30 s CTest timeout. A run takes 6-9 s alone
	/// and 10.6-13.5 s in the Windows Release suite.
	constexpr auto step_ceiling = std::chrono::milliseconds{ 20'000 };

	/// \brief A state wait that names itself and the course's elapsed time
	/// once it holds, and fails naming itself under the row's timeout.
	///
	/// \details [[BPR-2660]]. Each wait used the 60 s default ceiling under
	/// the row's 30 s timeout, and the course printed nothing until it
	/// passed, so 0.6.0 build 175's Windows Release run left an empty
	/// `***Timeout` at 30.06 s.
	///
	/// [[BPR-2661]]. Through the course's own terminal diagnostics, never
	/// `std::cerr`: application_terminal_diagnostics runs `--full-log` with
	/// stderr on a pipe it has already filled, and a direct write there
	/// blocked the course until that row's 10 s backstop killed it. The
	/// terminal queue drops a record it cannot deliver and counts the loss.
	void waited(const std::function<bool()>& aCondition, const std::string_view aWhat, const std::function<void()>& aDiagnose = { })
	{
		wait_for_state(aCondition, aWhat, aDiagnose, step_ceiling);
		auto line = std::string{ "application-logging: " };
		line.append(aWhat);
		line.append(" elapsed_ms=");
		line.append(std::to_string(course_clock().elapsed()));
		line.push_back('\n');
		bpr::app::detail::record_terminal_diagnostic(line);
	}
}
int main(int aArgc, char** aArgv)
try {
	static_cast<void>(course_clock());
	bpr::app::detail::terminal_diagnostics terminalDiagnostics;
	QApplication                           qt{ aArgc, aArgv };
	QTemporaryDir                          temporary{ QDir::tempPath() + QStringLiteral("/BPR_DIAGNOSTIC_PRIVATE_CANARY-XXXXXX") };
	expect(temporary.isValid(), "private test root");
	const auto root = bpr::e2e::private_data_root(temporary).value_or(std::filesystem::path{ });
	expect(!root.empty(), "native private root before composed startup");
	const auto                                         scenario = aArgc == 2 ? std::string_view{ aArgv[1] } : std::string_view{ };
	std::unique_ptr<bpr::adapters::logging::quill_log> protectedLog;
	std::filesystem::path                              protectedFile;
	if (scenario == "--recovery-log") {
		std::ofstream registry{ root / "agent-workspace-ownership-v1" };
		registry << "BPR_DIAGNOSTIC_PRIVATE_CANARY malformed synthetic registry";
		registry.close();
		std::filesystem::permissions(root / "agent-workspace-ownership-v1", std::filesystem::perms::owner_read | std::filesystem::perms::owner_write, std::filesystem::perm_options::replace);
	} else if (scenario == "--full-log") {
		protectedLog = std::make_unique<bpr::adapters::logging::quill_log>(root);
		expect(protectedLog->status() == bpr::application::diagnostic_log_status::available, "protected concurrent session admitted");
		protectedFile = bpr::tests::diagnostic_files(root).front();
		// An active foreign session consumes the entire aggregate allowance.
		std::filesystem::resize_file(protectedFile, 50U * 1024U * 1024U);
	} else if (scenario == "--unavailable-log") {
		std::ofstream unavailable{ root / "logs" };
		unavailable << "synthetic logger obstruction";
	}

	bpr::app::detail::github_public_path_fixture_options options;
	options.ApplicationDataRoot         = root;
	options.RegisteredDeviceCourse      = true;
	options.CapabilityDiagnosticFailure = scenario == "--capability-failure-log";
	{
		std::unique_ptr<bpr::app::github_application> app;
		auto                                          startupTerminal = false;
		auto                                          startup         = bpr::app::detail::github_application_fixture_access::start(bpr::app::detail::github_public_path_fixture::github_com, options, [&](auto aResult) {
			startupTerminal = true;
			if (aResult) {
				app = std::move(*aResult);
			}
		});
		if (scenario == "--cancel-startup") {
			startup->cancel();
		}
		waited([&] { return startupTerminal && startup && startup->is_quiescent(); }, "application startup reaches a terminal");
		if (scenario == "--cancel-startup") {
			expect(!app, "cancelled startup cannot publish an application");
			std::cout << "application-logging-cancel:pass\n";
			return EXIT_SUCCESS;
		}
		expect(app != nullptr, "application startup succeeds");
		app->select_device_authorization();
		if (options.CapabilityDiagnosticFailure) {
			waited([&app] { return app->window().session_panel()->status() == bpr::core::github_status::session_failed; }, "the capability rejection fails the session", [&app] { std::cerr << "application-logging: session status " << static_cast<int>(app->window().session_panel()->status()) << '\n'; });
			const auto* panel = app->window().session_panel();
			expect(!panel->session() && panel->connect_enabled(), "capability rejection grants no session and retains explicit retry");
			expect(panel->diagnostic_text().find("__type") == std::string::npos && panel->diagnostic_text().find("NEVER_SEEN_CODE") == std::string::npos, "public wording does not copy remote error prose");
			app->begin_shutdown();
			waited([&app] { return app->status().ShutdownComplete; }, "all composed hosts quiesce");
		} else {
			waited([&app] { return app->window().session_panel()->status() == bpr::core::github_status::session_ready; }, "the registered device session is ready", [&app] { std::cerr << "application-logging: session status " << static_cast<int>(app->window().session_panel()->status()) << '\n'; });

			expect(!std::filesystem::exists(root / "locks"), "isolated cache lock directory not opened before PR");
			{
				std::ofstream blocker{ root / "locks" };
				blocker << "synthetic unsafe cache target";
			}
			// [[BPR-0771]]. A pull request is named in the Home bar; the locator is retired.
			app->window().home_open_bar()->setText(QStringLiteral("octo-org/review-repository#17"));
			app->window().home_open_action()->trigger();
			waited([&app] { return app->status().EpochStatus == bpr::core::epoch_status::failed || app->status().EpochStatus == bpr::core::epoch_status::unavailable; }, "the blocked cache fails epoch preparation", [&app] { std::cerr << "application-logging: epoch status " << static_cast<int>(app->status().EpochStatus) << '\n'; });
			expect(!app->status().DisplayedComparison, "failed cache preparation cannot display a comparison");
			app->begin_shutdown();
			waited([&app] { return app->status().ShutdownComplete; }, "all composed hosts quiesce");
		}
	}
	if (options.CapabilityDiagnosticFailure) {
		const auto text = bpr::tests::read_diagnostic_logs(root);
		expect(text.find("exceeds a service repetition limit") != std::string::npos && text.find("__type") != std::string::npos, "failed sign-in persists useful error detail directly in local JSONL");
		expect(text.find("unclassified-code") != std::string::npos && text.find("NEVER_SEEN_CODE") == std::string::npos, "failed sign-in safely reports unfamiliar error code");
		const auto records    = bpr::tests::diagnostic_json_records(text);
		auto       correlated = false;
		for (const auto& record : records) {
			if (record.value("op") == "github.capability" && record.value("detail").toString().contains("service repetition limit")) {
				correlated = !record.value("request_label").toString().isEmpty() && !record.value("session").toString().isEmpty() && record.value("http_status").toInt() == 200;
			}
		}
		expect(correlated, "error detail retains actual request and logger-session correlation");
		std::cout << "application-logging-capability-failure:pass\n";
		return EXIT_SUCCESS;
	}
	if (!scenario.empty() && scenario != "--recovery-log") {
		expect(scenario == "--full-log" || scenario == "--unavailable-log", "known failure scenario");
		expect(scenario == "--full-log" ? std::filesystem::file_size(protectedFile) == 50U * 1024U * 1024U : std::filesystem::is_regular_file(root / "logs"), "refused diagnostic target is unchanged after authenticated workflow and shutdown");
		std::cout << "application-logging-failure-isolation:pass\n";
		return EXIT_SUCCESS;
	}
	const auto text = bpr::tests::read_diagnostic_logs(root);
	for (const auto* marker : { "\"op\":\"application\",\"outcome\":\"started\"", "\"op\":\"github.viewer\",\"outcome\":\"succeeded\"", "\"op\":\"github.capability\"", "\"op\":\"application\",\"outcome\":\"shutdown\"", "\"epoch_stage\":\"cache_open\",\"failure_domain\":\"cache\",\"failure\":\"invalid_path\"" }) {
		expect(text.find(marker) != std::string::npos, "startup/provider/shutdown persisted through real composition");
	}
	expect(text.find("\"op\":\"github.pull_request\",\"outcome\":\"started\"") != std::string::npos
			   && text.find("\"op\":\"github.pull_request\",\"outcome\":\"response_received\"") != std::string::npos
			   && text.find("\"http_status\":200") != std::string::npos
			   && text.find("\"page_operation\":\"ListPullRequestFiles\"") != std::string::npos
			   && text.find("\"op\":\"github.pull_request\",\"outcome\":\"succeeded\"") != std::string::npos,
		   "recorded fixture load emits typed paged responses and accepted outcome in composed log");
	expect(text.find("\"op\":\"github.pull_request\",\"outcome\":\"succeeded\"") == text.rfind("\"op\":\"github.pull_request\",\"outcome\":\"succeeded\""),
		   "one accepted load has one succeeded entry");
	expect(text.find("access_token") == std::string::npos && text.find("refresh_token") == std::string::npos, "authentication bodies absent");
	expect(text.find(root.string()) == std::string::npos && text.find("octo-org") == std::string::npos && text.find("synthetic unsafe cache target") == std::string::npos, "epoch logs exclude path and repository data");
	expect_epoch_session(text);
	const auto records = bpr::tests::diagnostic_json_records(text);
	expect(std::ranges::all_of(records, [&](const auto& aRecord) { return aRecord.value("session") == records.front().value("session"); }), "the profile owns one logger session from startup through shutdown");
	// [[BPR-0891]]. The native spelling above is not the only one a log could
	// use: a Windows path can also be written with forward slashes or in
	// another case. The temporary parent's random leaf is unique to this run;
	// the application root's own leaf is the fixed word "data". The repository is
	// looked for by its own name as well as its owner's.
	const auto folded = [](std::string aText) {
		std::ranges::transform(aText, aText.begin(), [](const unsigned char aCharacter) {
			return static_cast<char>(std::tolower(aCharacter));
		});
		return aText;
	};
	constexpr std::string_view privatePrefix = "bpr_diagnostic_private_canary-";
	const auto                 privateLeaf   = folded(root.parent_path().filename().string());
	expect(root.filename() == "data" && privateLeaf.starts_with(privatePrefix) && privateLeaf.size() > privatePrefix.size(), "privacy sentinel belongs to this course's unique temporary parent");
	const auto omitsRoot = [&root, &privateLeaf, &folded](const std::string& aText) {
		const auto lower = folded(aText);
		return lower.find(folded(root.string())) == std::string::npos
			&& lower.find(privateLeaf) == std::string::npos;
	};
	expect(omitsRoot(R"({"op":"storage.database","category":"storage"})"), "a path-free typed database event is not a private-root disclosure");
	expect(!omitsRoot(root.string()), "the full native root is private");
	expect(!omitsRoot(folded(root.generic_string())), "a case-folded generic root is private");
	auto backslashRoot = root.generic_string();
	std::ranges::replace(backslashRoot, '/', '\\');
	expect(!omitsRoot(backslashRoot), "a differently separated root is private");
	expect(!omitsRoot(privateLeaf), "the unique temporary-parent leaf is private without a path");
	expect(omitsRoot(text), "logs exclude the data root however it is spelled");
	expect(text.find("review-repository") == std::string::npos, "logs exclude the repository's own name");
	std::cout << "application-logging-tests:pass\n";
	return EXIT_SUCCESS;
} catch (...) {
	return bpr::tests::failing_exit();
}
