/// \file
/// \brief [[BPR-2257]]. A second Enterprise server is decided by the
/// Enterprise policy, whatever host ID it was allocated. The GHES fixture is
/// served as the second of two Enterprise servers: an earlier one holds host
/// 2, so the served server is host 3, where until this card no policy was
/// stated and every agent was refused for good ("Agents aren't allowed for
/// this pull request's server."). Now its setup decides each agent by the
/// Enterprise policy, the fixture agent is ready, and a question is answered
/// by the fixture agent. The earlier server's host has the same policy; a host
/// no profile names still has none. No real agent is started.

#include "../../src/app/src/github_application_fixture_access.hpp"
#include "bpr/qt/account_setup_view.hpp"
#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/agent_setup_view.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/github_session_panel.hpp"
#include "bpr/qt/server_card.hpp"
#include "bpr/qt/workbench_drawer.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"
#include "public_path_poll.hpp"

#include <QAbstractItemModel>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QElapsedTimer>
#include <QLineEdit>
#include <QListView>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTemporaryDir>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace {
	using namespace bpr;
	using access = app::detail::github_application_fixture_access;

	template <typename Predicate>
	void wait(Predicate aPredicate, const std::string& aMessage)
	{
		if (!e2e::wait_until_plain(aPredicate, e2e::extended_agent_budget)) {
			throw std::runtime_error{ "timed out: " + aMessage };
		}
	}

	void expect(const bool aCondition, const std::string& aMessage)
	{
		if (!aCondition) {
			throw std::runtime_error{ aMessage };
		}
	}

	[[nodiscard]] auto rows_text(const application::agent_setup_projection& aSetup) -> std::string
	{
		auto text = std::string{ aSetup.PolicyPending ? "pending: " : "decided: " };
		for (const auto& choice : aSetup.Choices) {
			text += choice.Name + (choice.Verdict.Permitted ? "+" : "-") + std::string{ core::stable_name(choice.Verdict.Refusal) } + " ";
		}
		return text;
	}

	[[nodiscard]] auto hosts_text(const app::detail::agent_host_policy_evidence& aEvidence) -> std::string
	{
		auto text = std::string{ "review host " } + (aEvidence.ReviewHost ? std::to_string(aEvidence.ReviewHost->value()) : std::string{ "none" }) + ", mapped";
		for (const auto& policy : aEvidence.Policies) {
			text += " " + std::to_string(policy.Host.value());
		}
		return text;
	}

	/// [[BPR-2257]], the coordinator's review. The owner's [[BPR-2256]] case:
	/// the first Enterprise server, added at run time through the account
	/// setup, is mapped because adding it restates the profile's policies
	/// (`synchronize_setup_servers`); nothing at start knew of it.
	void run_added_enterprise_course(const std::filesystem::path& aMarked)
	{
		QTemporaryDir data;
		auto          dataRoot = e2e::private_data_root(data);
		expect(dataRoot.has_value(), "a private data root for the added-server course");
		std::unique_ptr<app::github_application> application;
		try {
			auto options                        = app::detail::github_public_path_fixture_options{ .ApplicationDataRoot = dataRoot };
			options.FixtureAgentSession         = true;
			options.SetupUnconfiguredEnterprise = true;
			options.RepeatReadSessions          = true;
			auto terminal                       = false;
			auto startup                        = access::start(app::detail::github_public_path_fixture::ghes_3_18, std::move(options), [&](auto aResult) {
				terminal = true;
				if (aResult) {
					application = std::move(*aResult);
				}
			});
			wait([&] { return terminal && startup && startup->is_quiescent(); }, "added-server startup terminal");
			expect(application != nullptr, "added-server startup succeeds");
			application->show();
			auto& window = application->window();
			window.resize(1440, 960);
			const auto before = access::agent_host_policies(*application);
			expect(before.Policies.size() == 1U && before.Policies.front().Host == core::git_host_id{ 1U }, "at start only github.com is mapped: " + hosts_text(before));

			// Paste the Enterprise link; the account setup adds its server.
			const auto url    = QStringLiteral("https://ghe.example.invalid/octo-org/review-repository/pull/17");
			const auto submit = [&] {
				if (!window.showing_home()) {
					window.home_action()->trigger();
				}
				window.home_open_bar()->setText(url);
				window.home_open_action()->trigger();
				QApplication::processEvents();
			};
			submit();
			wait([&] { return window.account_setup()->isVisible() && window.account_setup()->projection().State.Phase == core::account_setup_phase::choosing_server; }, "the account setup asks for the server");
			auto pressed = false;
			for (auto* const control : window.account_setup()->findChildren<QPushButton*>(QStringLiteral("accountSetupServerContinue"))) {
				if (!pressed && control->isVisibleTo(window.account_setup()) && control->isEnabled()) {
					control->click();
					pressed = true;
				}
			}
			expect(pressed, "the account setup offers Continue for the server");
			wait([&] { return std::ranges::any_of(window.server_cards(), [](const auto* aCard) { return aCard->hostname() == "ghe.example.invalid"; }); }, "the Enterprise server is added at run time");
			const auto added = access::agent_host_policies(*application);
			expect(core::policy_for_host(added.Policies, core::git_host_id{ 2U }) == core::built_in_agent_policy(core::git_host_id{ 2U }, core::built_in_agent_host_kind::explicit_ghes),
				   "adding the server maps its host with the Enterprise policy: " + hosts_text(added));
			for (auto* const card : window.server_cards()) {
				if (card->hostname() == "ghe.example.invalid") {
					expect(card->native_option() != nullptr, "the added server offers its native profile");
					window.connect_github_profile(card->native_option()->Profile);
				}
			}
			if (!e2e::wait_until_plain([&] { return window.session_panel()->status() == core::github_status::pull_request_ready; }, std::chrono::milliseconds{ 15'000 })) {
				submit();
				wait([&] { return window.session_panel()->status() == core::github_status::pull_request_ready; }, "the added server's pull request opens");
			}
			wait([&] { return !window.agent_setup()->projection().PolicyPending; }, "the added server's policy is observed");
			const auto opened = access::agent_host_policies(*application);
			expect(opened.ReviewHost == core::git_host_id{ 2U }, "the pull request is on the added server's host: " + hosts_text(opened));

			window.open_agent_question();
			auto* const tab = window.agent_tab();
			wait([tab] { return tab->setup_readiness() != qt::agent_setup_readiness::checking; }, "the agent setup looks for agents");
			const auto& setup = window.agent_setup()->projection();
			expect(!setup.Choices.empty() && std::ranges::all_of(setup.Choices, [](const core::agent_setup_choice& aChoice) { return aChoice.Verdict.Permitted; }),
				   "every agent is allowed on the server added at run time: " + rows_text(setup));
			expect(!window.agent_setup()->step_text().contains(QStringLiteral("aren't allowed")) && !window.agent_setup()->step_text().contains(QStringLiteral("Not allowed")),
				   "setup does not say agents aren't allowed: " + window.agent_setup()->step_text().toStdString());
			application->begin_shutdown();
			wait([&] { return application->status().ShutdownComplete; }, "added-server shutdown");
		} catch (...) {
			if (application) {
				std::cerr << "added-server setup: " << rows_text(application->window().agent_setup()->projection()) << "\nstep: " << application->window().agent_setup()->step_text().toStdString() << '\n';
				application->begin_shutdown();
				static_cast<void>(e2e::wait_until_plain([&] { return application->status().ShutdownComplete; }, e2e::extended_agent_budget));
			}
			throw;
		}
		expect(!std::filesystem::exists(aMarked), "no real agent program was started by the added-server course");
	}
} // namespace

auto main(int argc, char** argv) -> int
{
	qputenv("QT_QPA_PLATFORM", qEnvironmentVariableIsSet("QT_QPA_PLATFORM") ? qgetenv("QT_QPA_PLATFORM") : QByteArray{ "offscreen" });
	QApplication  qtApplication{ argc, argv };
	QTemporaryDir data;
	auto          dataRoot = e2e::private_data_root(data);
	if (!dataRoot || argc < 2) {
		std::cerr << "usage: agent_policy_second_enterprise_public_path FIXTURE_AGENT_FOLDER\n";
		return EXIT_FAILURE;
	}
	// The person's own agents, first on PATH: they leave a mark if started.
	const auto real   = std::filesystem::path{ data.path().toStdString() } / "real-agents";
	const auto marked = std::filesystem::path{ data.path().toStdString() } / "real-agent-started";
	std::filesystem::create_directories(real);
	for (const auto* const name : { "claude", "codex" }) {
		const auto program = real / name;
		std::ofstream{ program } << "#!/bin/sh\necho \"$0 $*\" >> '" << marked.string() << "'\nexit 1\n";
		std::filesystem::permissions(program, std::filesystem::perms::owner_all);
	}
	qputenv("PATH", QByteArray::fromStdString(real.string() + ":" + qgetenv("PATH").toStdString()));
	std::unique_ptr<app::github_application> application;
	try {
		auto options                    = app::detail::github_public_path_fixture_options{ .ApplicationDataRoot = dataRoot };
		options.FixtureAgentSession     = true;
		options.EarlierEnterpriseServer = "ghe-first.example.invalid";
		auto terminal                   = false;
		auto startup                    = access::start(app::detail::github_public_path_fixture::ghes_3_18, std::move(options), [&](auto aResult) {
			terminal = true;
			if (aResult) {
				application = std::move(*aResult);
			}
		});
		wait([&] { return terminal && startup && startup->is_quiescent(); }, "startup terminal");
		expect(application != nullptr, "startup succeeds");
		application->show();
		auto& window = application->window();
		window.resize(1440, 960);
		window.github_connect_action()->trigger();
		wait([&] { return window.github_open_action()->isEnabled(); }, "the served Enterprise account connects");
		window.home_open_bar()->setText(QStringLiteral("octo-org/review-repository#17"));
		window.home_open_action()->trigger();
		wait([&] { return window.session_panel()->status() == core::github_status::pull_request_ready && !window.agent_setup()->projection().PolicyPending; },
			 "the pull request is read and its host's policy observed");

		// AC1: the served server is the second Enterprise server, at host 3,
		// and has the Enterprise policy; so does the earlier one at host 2.
		const auto hosts = access::agent_host_policies(*application);
		expect(hosts.ProfileSource, "the window decides by the profile's policy source");
		expect(hosts.ReviewHost.has_value() && hosts.ReviewHost->value() >= 3U, "the pull request is on a host past 2: " + hosts_text(hosts));
		for (const auto host : { core::git_host_id{ 2U }, *hosts.ReviewHost }) {
			expect(core::policy_for_host(hosts.Policies, host) == core::built_in_agent_policy(host, core::built_in_agent_host_kind::explicit_ghes),
				   "each Enterprise server has exactly the Enterprise policy: " + hosts_text(hosts));
		}
		// AC3: a host no profile names still permits nothing.
		const auto unknown = core::policy_for_host(hosts.Policies, core::git_host_id{ hosts.ReviewHost->value() + 1U });
		expect(!unknown.has_value() && core::decide_agent_invocation(core::built_in_agent_profiles().front(), unknown).Refusal == core::agent_invocation_refusal::host_not_mapped,
			   "a host no profile names is not mapped: " + hosts_text(hosts));

		// AC2: setup decides every agent by the Enterprise policy, and says
		// nothing about the server refusing agents.
		window.open_agent_question();
		auto* const tab = window.agent_tab();
		wait([tab] { return tab->setup_readiness() != qt::agent_setup_readiness::checking; }, "the agent setup looks for agents");
		const auto& setup = window.agent_setup()->projection();
		expect(!setup.Choices.empty() && std::ranges::all_of(setup.Choices, [](const core::agent_setup_choice& aChoice) { return aChoice.Verdict.Permitted; }),
			   "every agent is allowed on the second Enterprise server: " + rows_text(setup));
		expect(!window.agent_setup()->step_text().contains(QStringLiteral("aren't allowed")) && !window.agent_setup()->step_text().contains(QStringLiteral("Not allowed")),
			   "setup no longer says agents aren't allowed: " + window.agent_setup()->step_text().toStdString());
		static_cast<void>(e2e::wait_until_plain([tab] { return tab->setup_readiness() == qt::agent_setup_readiness::ready; }, e2e::extended_agent_budget));
		expect(tab->setup_readiness() == qt::agent_setup_readiness::ready, "the fixture agent is ready on host 3: " + rows_text(setup));
		expect(window.agent_panel()->profile_selector()->currentText().startsWith(QStringLiteral("Fixture agent")), "the fixture agent is chosen");

		// The launch and chat hosts permit it too: a question about a changed
		// line is answered by the fixture agent.
		auto* const files = window.files_drawer()->contents_view();
		wait([&] { return files->model() != nullptr && files->model()->rowCount() > 0; }, "the changed files are listed");
		const auto path = files->model()->index(0, 0).data().toString();
		wait([&] { return window.go_to_file_line(path, 1U, false) && window.active_document_path() == path; }, "a changed file opens at a line");
		wait([&] {
			const auto* const comparison = window.comparison_surface();
			return comparison != nullptr && comparison->current_result() != nullptr && comparison->selection().has_value();
		},
			 "the comparison and its selected line are in");
		const auto turns  = tab->turn_count();
		auto       asking = QElapsedTimer{ };
		asking.start();
		while (tab->turn_count() == turns && tab->state() != qt::agent_tab_state::working && asking.elapsed() < 30000) {
			tab->question_editor()->setPlainText(QStringLiteral("What does this change do?"));
			QApplication::processEvents();
			tab->ask_button()->click();
			static_cast<void>(e2e::wait_until_plain([&] { return tab->state() == qt::agent_tab_state::working || tab->turn_count() > turns; }, std::chrono::milliseconds{ 1500 }));
		}
		wait([&] { return tab->turn_count() > turns && tab->turn_answer(tab->turn_count() - 1U).contains(QStringLiteral("fixture agent")) && access::agent_invocation_evidence(*application).Quiescent; },
			 "the fixture agent answers on host 3");
		expect(tab->send_refusal_text().isEmpty(), "no send was refused: " + tab->send_refusal_text().toStdString());
		expect(!std::filesystem::exists(marked), "no real agent program was started");
		application->begin_shutdown();
		wait([&] { return application->status().ShutdownComplete; }, "shutdown");
		application.reset();
		run_added_enterprise_course(marked);
		std::cout << "agent-policy-second-enterprise:pass\n";
		return EXIT_SUCCESS;
	} catch (const std::exception& aError) {
		std::cerr << "agent-policy-second-enterprise: " << aError.what() << '\n';
		if (application) {
			const auto* const tab = application->window().agent_tab();
			std::cerr << "setup: " << rows_text(application->window().agent_setup()->projection()) << "\nstep: " << application->window().agent_setup()->step_text().toStdString()
					  << "\nturns: " << tab->turn_count() << "\nrefusal: " << tab->send_refusal_text().toStdString() << '\n';
			application->begin_shutdown();
			static_cast<void>(e2e::wait_until_plain([&] { return application->status().ShutdownComplete; }, e2e::extended_agent_budget));
		}
		return EXIT_FAILURE;
	}
}
