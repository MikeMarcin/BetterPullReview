/// \file
/// \brief RFC-BPR-0131 ([[BPR-2426]]), AC01 on the real composition. With no
/// agent on its search path, the Agent tab's setup says it looked for Claude
/// Code, Codex and Antigravity CLI, and Install Antigravity CLI opens Google's
/// instructions. Once the fixture `agy` is on that path (with `claude` and
/// `codex` stand-ins that are never run), Find agents again offers
/// Antigravity CLI after Claude Code and Codex in the setup's cards and in
/// Settings › Agents & context's Add agent… menu. Added and checked, its Check
/// runs `agy --version` and one ACP session (never a prompt) and passes, and
/// the model and effort pickers the Agent menu and the footer read offer the
/// models and thinking levels the session's `configOptions` reported. No
/// network, no inference, no cost.
///
///     test_agent_antigravity_setup_public_path FIXTURE_AGENT_FOLDER
#include "../../src/app/src/github_application_fixture_access.hpp"
#include "bpr/qt/agent_run_settings_picker.hpp"
#include "bpr/qt/agent_setup_settings.hpp"
#include "bpr/qt/agent_setup_view.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/github_session_panel.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"
#include "public_path_poll.hpp"

#include <QAction>
#include <QApplication>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QTemporaryDir>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
	using namespace bpr;
	using access = app::detail::github_application_fixture_access;

	void wait(const std::function<bool()>& aCondition, const std::string& aWhat)
	{
		if (!e2e::wait_until_plain(aCondition, e2e::extended_agent_budget)) {
			throw std::runtime_error{ "timed out: " + aWhat };
		}
	}

	void expect(const bool aCondition, const std::string& aMessage)
	{
		if (!aCondition) {
			throw std::runtime_error{ aMessage };
		}
	}

	[[nodiscard]] auto read_file(const std::filesystem::path& aPath) -> std::string
	{
		auto in = std::ifstream{ aPath, std::ios::binary };
		return { std::istreambuf_iterator<char>{ in }, std::istreambuf_iterator<char>{ } };
	}

	[[nodiscard]] auto names(const application::agent_setup_projection& aSetup) -> std::vector<std::string>
	{
		auto named = std::vector<std::string>{ };
		for (const auto& choice : aSetup.Choices) {
			named.push_back(choice.Name);
		}
		return named;
	}

	void run_course(const std::filesystem::path& aAgy)
	{
		auto data     = QTemporaryDir{ };
		auto dataRoot = e2e::private_data_root(data);
		expect(dataRoot.has_value(), "a private data root");
		const auto agents = std::filesystem::path{ data.path().toStdString() } / "agents";
		std::filesystem::create_directories(agents);
		const auto marked = agents / "stand-in-started";

		auto options               = app::detail::github_public_path_fixture_options{ .ApplicationDataRoot = dataRoot };
		options.ClaudeSearch       = app::detail::claude_search_environment{ .PathVariable = agents.string() };
		options.CodexSearch        = app::detail::claude_search_environment{ .PathVariable = agents.string() };
		options.AntigravitySearch  = app::detail::claude_search_environment{ .PathVariable = agents.string() };
		options.RepeatReadSessions = true;
		auto application           = std::unique_ptr<app::github_application>{ };
		auto terminal              = false;
		auto startup               = access::start(app::detail::github_public_path_fixture::github_com, std::move(options), [&](auto aResult) {
			terminal = true;
			if (aResult) {
				application = std::move(*aResult);
			}
		});
		wait([&] { return terminal && startup && startup->is_quiescent(); }, "startup terminal");
		expect(application != nullptr, "startup succeeds");
		const auto stop = [&application] {
			if (application) {
				application->begin_shutdown();
				wait([&] { return application->status().ShutdownComplete; }, "shutdown");
				application.reset();
			}
		};
		try {
			application->show();
			auto& window = application->window();
			window.resize(1440, 960);
			window.github_connect_action()->trigger();
			wait([&] { return window.github_open_action()->isEnabled(); }, "the fixture account connects");
			window.home_open_bar()->setText(QStringLiteral("octo-org/review-repository#17"));
			window.home_open_action()->trigger();
			wait([&] { return window.session_panel()->status() == core::github_status::pull_request_ready && !window.agent_setup()->projection().PolicyPending; },
				 "the pull request is read and its host's policy observed");
			window.open_agent_question();
			auto* const setup = window.agent_setup();
			wait([&] { return setup->projection().Detected && !setup->projection().Detecting; }, "the agents are looked for");

			// None found: what was looked for, and how to install it.
			expect(setup->projection().Choices.empty() && setup->step_text().contains(QStringLiteral("Looked for Claude Code, Codex and Antigravity CLI on PATH")),
				   "none found names all three, Antigravity CLI last: " + setup->step_text().toStdString());
			auto* const install = setup->findChild<QPushButton*>(QStringLiteral("agentSetupInstallAntigravity"));
			expect(install != nullptr && install->text() == QStringLiteral("Install Antigravity CLI"), "Install Antigravity CLI is offered");
			install->click();
			wait([&] { return access::browser_last_address(*application) == "https://antigravity.google/docs/getting-started?tab=cli"; }, "Install opens Google's instructions");

			// The fixture agy, and stand-ins for claude and codex that only
			// record that something started them.
			std::filesystem::copy_file(aAgy, agents / aAgy.filename());
			std::ofstream{ agents / "acp-record" } << "record\n";
			for (const auto* const name : { "claude", "codex" }) {
				const auto program = agents / name;
				std::ofstream{ program } << "#!/bin/sh\necho \"$0 $*\" >> '" << marked.string() << "'\nexit 1\n";
				std::filesystem::permissions(program, std::filesystem::perms::owner_all);
			}
			setup->findChild<QPushButton*>(QStringLiteral("agentSetupFindAgents"))->click();
			wait([&] { return setup->projection().Choices.size() == 3U && !setup->projection().Detecting; }, "Find agents again finds the three");
			const auto found = setup->projection();
			expect(names(found) == std::vector<std::string>{ "Claude Code", "Codex", "Antigravity CLI" }, "the setup's cards offer Antigravity CLI after Claude Code and Codex");
			expect(found.Choices[2].How == core::agent_found_how::on_path && std::filesystem::path{ found.Choices[2].Path } == agents / aAgy.filename() && found.Choices[2].Verdict.Permitted,
				   "found on its search path and allowed on github.com");
			expect(setup->findChildren<QWidget*>(QStringLiteral("agentSetupAgentRow")).size() == 3 && setup->step_text().contains(QStringLiteral("Antigravity CLI")), "its card shows");

			// Settings › Agents & context: Add agent… offers it third.
			auto* const programs = window.agent_programs();
			auto* const menu     = programs->add_button()->menu();
			emit        menu->aboutToShow();
			auto        offered = std::vector<QString>{ };
			for (auto* const action : menu->actions()) {
				if (!action->objectName().isEmpty()) {
					offered.push_back(action->objectName());
				}
			}
			expect(offered == std::vector<QString>{ QStringLiteral("settingsAddClaude"), QStringLiteral("settingsAddCodex"), QStringLiteral("settingsAddAntigravity"), QStringLiteral("settingsAddCustom") },
				   "Add agent… offers Claude Code, Codex, then Antigravity CLI");
			programs->set_editor([](const core::agent_entry& aStart, QWidget*) -> std::optional<core::agent_entry> { return aStart; });
			menu->findChild<QAction*>(QStringLiteral("settingsAddAntigravity"))->trigger();
			wait([&] { return std::ranges::any_of(setup->projection().Preferences.Agents, [](const core::agent_entry& aEntry) { return aEntry.Preset == core::setup_agent::antigravity_cli; }); },
				 "Antigravity CLI is added");
			const auto entry = *std::ranges::find(setup->projection().Preferences.Agents, std::optional{ core::setup_agent::antigravity_cli }, &core::agent_entry::Preset);
			expect(entry.Protocol == core::agent_protocol::antigravity_acp && entry.Program.empty(), "as its popular entry, running the agy found");

			// Check all: its version and one ACP session, never a prompt.
			programs->findChild<QPushButton*>(QStringLiteral("settingsCheckAgent"))->click();
			wait([&] {
				const auto& now  = setup->projection();
				const auto  kept = std::ranges::find(now.Preferences.EntryChecks, entry.Id, &application::agent_entry_check_record::Id);
				return !now.Checking && kept != now.Preferences.EntryChecks.end();
			},
				 "Check all checks it");
			const auto checked = setup->projection();
			const auto kept    = std::ranges::find(checked.Preferences.EntryChecks, entry.Id, &application::agent_entry_check_record::Id);
			expect(kept->Check.State == core::setup_check_state::passed && kept->Check.Version == "1.5.20-fixture", "its check passes with its version: " + checked.CheckDetail);
			const auto log = read_file(agents / "acp-received.log");
			expect(log.find(R"("method":"session/new")") != std::string::npos && log.find(R"("method":"session/close")") != std::string::npos && log.find("session/prompt") == std::string::npos,
				   "it opened a session and closed it, and sent no prompt: " + log);

			// The pickers: its models and levels, from the session's options.
			wait([&] {
				const auto& shown = window.agent_tab()->run_settings_source()->shown();
				const auto  agy   = std::ranges::find(shown, QStringLiteral("Antigravity CLI"), &qt::agent_run_settings::Agent);
				return agy != shown.end() && agy->Listing == qt::agent_model_listing::ready;
			},
				 "the picker has Antigravity's catalog");
			const auto& shown = window.agent_tab()->run_settings_source()->shown();
			const auto  agy   = std::ranges::find(shown, QStringLiteral("Antigravity CLI"), &qt::agent_run_settings::Agent);
			expect(agy->ModelChoosable && agy->EffortChoosable
					   && agy->Models
						   == std::vector<std::pair<std::string, QString>>{ { "gemini-fixture-pro", QStringLiteral("Gemini Fixture Pro") }, { "gemini-fixture-flash", QStringLiteral("Gemini Fixture Flash") } }
					   && agy->Efforts == std::vector<std::string>{ "low", "high" },
				   "the model and effort pickers offer what the session reported");
			stop();
		} catch (...) {
			stop();
			throw;
		}
		expect(!std::filesystem::exists(marked), "neither stand-in was started");
	}
} // namespace

auto main(int argc, char** argv) -> int
try {
	QApplication application{ argc, argv };
	if (argc != 2) {
		std::cerr << "usage: test_agent_antigravity_setup_public_path FIXTURE_AGENT_FOLDER\n";
		return EXIT_FAILURE;
	}
	run_course(std::filesystem::path{ argv[1] } / "agy");
	std::cout << "agent-antigravity-setup:pass\n";
	return EXIT_SUCCESS;
} catch (const std::exception& aError) {
	std::cerr << "agent-antigravity-setup: " << aError.what() << '\n';
	return EXIT_FAILURE;
}
