/// \file
/// \brief RFC-BPR-0134 AC18 and the Antigravity rows of AC09/AC10
/// ([[BPR-2495]]), on the real composition. Antigravity CLI added as itself
/// (the fixture `agy` on the search path) is asked a question on the Agent
/// tab: its start is checked in BetterPullReview's own settings folder after
/// its session opens, and it answers. Then a custom agent that speaks its ACP
/// is added, whose launcher passes the settings folder on only directly after `acp`
/// (`--fixture-quirk folder-must-follow-acp`) and whose command line puts the
/// folder after the restrictions: the next question is refused at start with
/// the fact named and no prompt sent, the failure card offers "Put the
/// settings folder first", Try this fix answers, and Keep this fix keeps the
/// move. Last, a custom Claude agent whose launcher is signed in only with
/// `-p` first, written with print mode late ([[BPR-2306]]), gets the same card:
/// "Put Print mode first", tried and kept ([[BPR-2485]]). No real agent, no
/// network, no cost.
///
///     test_agent_antigravity_question_public_path FIXTURE_AGENT_FOLDER
#include "../../src/app/src/github_application_fixture_access.hpp"
#include "bpr/application/antigravity_settings_folder.hpp"
#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/agent_session_menu.hpp"
#include "bpr/qt/agent_setup_settings.hpp"
#include "bpr/qt/agent_setup_view.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/github_session_panel.hpp"
#include "bpr/qt/settings_window.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"
#include "public_path_poll.hpp"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QElapsedTimer>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTemporaryDir>
#include <QToolButton>

#include <algorithm>
#include <chrono>
#include <cstddef>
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
#include <string_view>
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

	[[nodiscard]] auto count_of(const std::string& aText, const std::string_view aWord) -> std::size_t
	{
		auto count = std::size_t{ 0U };
		for (auto at = aText.find(aWord); at != std::string::npos; at = aText.find(aWord, at + aWord.size())) {
			++count;
		}
		return count;
	}

	/// The start logs Antigravity wrote in BetterPullReview's own folder.
	[[nodiscard]] auto start_logs(const std::filesystem::path& aSettings) -> std::size_t
	{
		auto       error  = std::error_code{ };
		const auto folder = aSettings / "antigravity-cli" / "log";
		auto       count  = std::size_t{ 0U };
		for (const auto& item : std::filesystem::directory_iterator{ folder, error }) {
			count += item.path().filename().string().starts_with("acp-server-") ? 1U : 0U;
		}
		return count;
	}

	[[nodiscard]] auto label_text(const QWidget* aBox, const QString& aName) -> QString
	{
		const auto* const label = aBox == nullptr ? nullptr : aBox->findChild<QLabel*>(aName);
		return label == nullptr ? QString{ } : label->text();
	}

	void run_course(const std::filesystem::path& aAgy)
	{
		auto data     = QTemporaryDir{ };
		auto dataRoot = e2e::private_data_root(data);
		expect(dataRoot.has_value(), "a private data root");
		const auto agents = std::filesystem::path{ data.path().toStdString() } / "agents";
		std::filesystem::create_directories(agents);
		const auto agy = agents / aAgy.filename();
		std::filesystem::copy_file(aAgy, agy);
		std::ofstream{ agents / "acp-record" } << "record\n";
		const auto settings = application::antigravity_settings_folder_of(*dataRoot);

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

			// Antigravity CLI, added as itself, and checked.
			auto* const programs = window.agent_programs();
			auto* const menu     = programs->add_button()->menu();
			emit        menu->aboutToShow();
			programs->set_editor([](const core::agent_entry& aStart, QWidget*) -> std::optional<core::agent_entry> { return aStart; });
			menu->findChild<QAction*>(QStringLiteral("settingsAddAntigravity"))->trigger();
			wait([&] { return std::ranges::any_of(setup->projection().Preferences.Agents, [](const core::agent_entry& aEntry) { return aEntry.Preset == core::setup_agent::antigravity_cli; }); },
				 "Antigravity CLI is added");
			const auto entry = *std::ranges::find(setup->projection().Preferences.Agents, std::optional{ core::setup_agent::antigravity_cli }, &core::agent_entry::Preset);
			programs->findChild<QPushButton*>(QStringLiteral("settingsCheckAgent"))->click();
			wait([&] {
				const auto& now  = setup->projection();
				const auto  kept = std::ranges::find(now.Preferences.EntryChecks, entry.Id, &application::agent_entry_check_record::Id);
				return !now.Checking && kept != now.Preferences.EntryChecks.end();
			},
				 "Check all checks it");
			{
				const auto& checked = setup->projection();
				const auto  kept    = std::ranges::find(checked.Preferences.EntryChecks, entry.Id, &application::agent_entry_check_record::Id);
				expect(kept->Check.State == core::setup_check_state::passed && kept->Check.Version == "1.5.20-fixture",
					   "the fixture check passes before the simulated loss of sign-in: " + checked.CheckDetail);
			}

			// AC18: a question through the Agent tab is checked at start in
			// BetterPullReview's own folder, and answered.
			auto* const tab    = window.agent_tab();
			const auto  choose = [&](const QString& aName) {
				auto* const selector = window.agent_panel()->profile_selector();
				wait([&] { return selector->findText(aName) >= 0; }, "the picker offers " + aName.toStdString());
				selector->setCurrentIndex(selector->findText(aName));
				QApplication::processEvents();
				// Before the first send the tab says the scope the chosen
				// agent's record qualifies, once the window has decided it.
				const auto scoped = e2e::wait_until_plain([&] { return tab->review_scope_notice()->isVisible() && tab->review_scope_notice()->text().contains(aName); }, std::chrono::milliseconds{ 15000 });
				std::cout << "chose " << aName.toStdString() << " scope shown=" << scoped << ": " << tab->review_scope_notice()->text().toStdString() << '\n';
			};
			const auto ask = [&](const QString& aQuestion, const std::string& aWhat) -> std::size_t {
				// Selecting an agent can load its conversation. Wait for the
				// public control to offer Send before trying the question.
				tab->question_editor()->setPlainText(aQuestion);
				wait([&] { return tab->ready_to_send() && tab->ask_button()->isEnabled(); }, aWhat + ": the Agent tab can send");
				// Retry if the window has yet to lend the session its authority.
				const auto aTurn  = tab->turn_count();
				auto       asking = QElapsedTimer{ };
				asking.start();
				while (tab->turn_count() == aTurn && tab->state() != qt::agent_tab_state::working && asking.elapsed() < e2e::default_agent_budget.count()) {
					if (tab->question_editor()->toPlainText() != aQuestion) {
						tab->question_editor()->setPlainText(aQuestion);
					}
					tab->ask_button()->click();
					static_cast<void>(e2e::wait_until_plain([&] { return tab->state() == qt::agent_tab_state::working || tab->turn_count() > aTurn; }, std::chrono::milliseconds{ 1500 }));
				}
				if (!e2e::wait_until_plain(
						[&] { return tab->turn_count() == aTurn + 1U && tab->state() != qt::agent_tab_state::working && tab->turn_outcome(aTurn).has_value() && access::agent_invocation_evidence(*application).Quiescent; },
						e2e::extended_agent_budget)) {
					const auto queue = access::agent_session(*application, access::agent_session_key(*application));
					throw std::runtime_error{ "timed out: " + aWhat + " queued=" + std::to_string(queue.Queued) + " sending=" + std::to_string(queue.Sending) + " paused=" + std::to_string(static_cast<int>(queue.Paused))
											  + " launches=" + std::to_string(access::agent_invocation_evidence(*application).AgentProcessLauncherInvocations) + " composer=" + tab->question_editor()->toPlainText().toStdString() + " agent=" + window.agent_panel()->profile_selector()->currentText().toStdString() + " ask=" + std::to_string(tab->ask_button()->isEnabled())
											  + " readiness=" + std::to_string(static_cast<int>(tab->setup_readiness())) + " turns=" + std::to_string(tab->turn_count()) + " state=" + std::to_string(static_cast<int>(tab->state()))
											  + " refusal=" + tab->send_refusal_text().toStdString() + " answer=" + (tab->turn_count() > aTurn ? tab->turn_answer(aTurn).left(400).toStdString() : std::string{ }) };
				}
				std::cout << aWhat << ": outcome=" << core::stable_name(*tab->turn_outcome(aTurn)) << " answer=" << tab->turn_answer(aTurn).left(300).toStdString() << '\n';
				return aTurn;
			};
			choose(QStringLiteral("Antigravity CLI"));
			// [[BPR-2500]]. A session that requires sign-in sends no prompt.
			std::ofstream{ agents / "acp-script" } << "signed-out\n";
			const auto login = ask(QStringLiteral("Which lines changed?"), "an Antigravity review with no sign-in");
			expect(tab->turn_outcome(login) != core::agent_turn_outcome::answered && count_of(read_file(agents / "acp-received.log"), R"("method":"session/prompt")") == 0U,
				   "a signed-out session receives no prompt");
			auto* const failureCard = tab->turn_fix(login);
			const auto  platform    = application::current_agent_host_platform();
			const auto  separate    = platform == core::agent_host_platform::linux_x86_64 || platform == core::agent_host_platform::linux_arm64;
			if (separate) {
				const auto expected = QString::fromStdString(core::antigravity_sign_in_command(agy.string(), settings.string(), platform));
				expect(failureCard != nullptr && failureCard->isVisibleTo(&window) && label_text(failureCard, QStringLiteral("agentTurnSignInCommand")) == expected
						   && label_text(failureCard, QStringLiteral("agentTurnNoFix")).isEmpty() && tab->turn_answer(login).contains(QStringLiteral("separate sign-in")),
					   "the failed review names the exact command for this profile without suggesting a launch edit");
				auto* const copy  = failureCard->findChild<QPushButton*>(QStringLiteral("agentTurnCopySignIn"));
				auto* const again = failureCard->findChild<QPushButton*>(QStringLiteral("agentTurnCheckSignIn"));
				expect(copy != nullptr && copy->isVisibleTo(&window) && again != nullptr && again->isVisibleTo(&window), "the review offers Copy command and Check again");
				copy->click();
				expect(QApplication::clipboard()->text() == expected, "the failed review copies the scoped command");
				again->click();
				wait([&] {
					const auto& now = setup->projection();
					return !now.Checking && now.CheckedEntry == entry.Id && now.State.AgentCheck.Failure == core::agent_setup_failure::not_signed_in;
				},
					 "recheck the originating entry without a prompt");
				auto* const settingsCopy = programs->findChild<QPushButton*>(QStringLiteral("settingsAgentCopyCommand"));
				expect(settingsCopy != nullptr && settingsCopy->isVisible() && label_text(programs, QStringLiteral("settingsAgentSignInCommand")) == expected,
					   "Settings offers the same login for the checked entry");
				QApplication::clipboard()->clear();
				settingsCopy->click();
				expect(QApplication::clipboard()->text() == expected, "Settings copies the program and profile folder together");
				// The fixture now answers as signed in. No credential exists in this course.
				std::filesystem::remove(agents / "acp-script");
				programs->check_button()->click();
				wait([&] {
					const auto& now = setup->projection();
					return !now.Checking && now.State.AgentCheck.State == core::setup_check_state::passed;
				},
					 "the fresh Check passes after external sign-in");
				expect(!settingsCopy->isVisible() && count_of(read_file(agents / "acp-received.log"), R"("method":"session/prompt")") == 0U,
					   "no automatic resend, login controls retired");
				window.settings()->close();
				window.open_agent_question();
				choose(QStringLiteral("Antigravity CLI"));
			} else {
				expect(label_text(failureCard, QStringLiteral("agentTurnSignInCommand")).isEmpty(), "no separate Linux sign-in step on other platforms");
				std::filesystem::remove(agents / "acp-script");
			}
			const auto logsBefore = start_logs(settings);
			const auto first      = ask(QStringLiteral("What changed in the way the renderer retries?"), "the first question");
			expect(tab->turn_outcome(first) == core::agent_turn_outcome::answered && tab->turn_answer(first).contains(QStringLiteral("Fixture session")),
				   "Antigravity CLI answers through the Agent tab: " + tab->turn_answer(first).toStdString());
			const auto received = read_file(agents / "acp-received.log");
			expect(count_of(received, R"("method":"session/prompt")") == 1U, "one prompt was sent");
			expect(start_logs(settings) > logsBefore, "its start log was written in BetterPullReview's own settings folder, which the check read");

			// BPR-2115. History uses the title ACP supplied for that turn.
			// Rename through its pencil and clear the override through the
			// same field. The selection and existing turn stay in place.
			auto* const history = tab->history_button()->menu();
			history->popup(tab->history_button()->mapToGlobal(QPoint{ 0, tab->history_button()->height() }));
			const auto titled = [&] {
				const auto selected = QString::fromStdString(tab->session_menu()->selected());
				for (auto* row : history->findChildren<QWidget*>(QStringLiteral("agentSessionRow"))) {
					if (row->isVisibleTo(history) && row->property("sessionId").toString() == selected) {
						return row;
					}
				}
				return static_cast<QWidget*>(nullptr);
			};
			const auto title     = [&] { return label_text(titled(), QStringLiteral("agentSessionTitle")); };
			const auto automatic = QStringLiteral("Review the renderer & retry paths");
			if (!e2e::wait_until_plain([&] { return title() == automatic; }, e2e::extended_agent_budget)) {
				std::cerr << "History visible=" << history->isVisible() << " rows=" << tab->session_menu()->ids().size()
						  << " selected=" << !tab->session_menu()->selected().empty() << " shown=" << title().toStdString()
						  << " question at ACP=" << (received.find("What changed in the way the renderer retries?") != std::string::npos) << '\n';
				for (const auto* row : history->findChildren<QWidget*>(QStringLiteral("agentSessionRow"))) {
					std::cerr << "History row visible=" << row->isVisibleTo(history) << " accessible title=" << row->accessibleName().toStdString() << '\n';
				}
				throw std::runtime_error{ "History did not show the exact agent title" };
			}
			const auto id     = tab->session_menu()->selected();
			const auto rename = [&](const QString& aName, const QString& aBefore) {
				auto* const row = titled();
				expect(row != nullptr, "History still shows this session");
				auto* const pencil = row->findChild<QToolButton*>(QStringLiteral("agentSessionRename"));
				expect(pencil != nullptr, "the History row has a rename pencil");
				pencil->click();
				auto* const field = row->findChild<QLineEdit*>(QStringLiteral("agentSessionRenameField"));
				expect(field != nullptr && field->isVisibleTo(history) && field->text() == aBefore, "the pencil edits the displayed name");
				field->setText(aName);
				QKeyEvent enter{ QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier };
				QApplication::sendEvent(field, &enter);
			};
			const auto manual = QStringLiteral("My retry notes");
			rename(manual, automatic);
			wait([&] { return title() == manual; }, "the reviewer name wins");
			rename(QString{ }, manual);
			wait([&] { return title() == automatic; }, "clearing a reviewer name reveals the agent title again");
			expect(tab->session_menu()->selected() == id && tab->turn_count() == first + 1U, "renaming keeps the session and transcript");
			history->hide();

			// A custom agent that speaks Antigravity's ACP through a launcher
			// that passes the folder on only directly after `acp`, with the
			// folder written after the restrictions.
			programs->set_editor([&agy](const core::agent_entry& aStart, QWidget*) -> std::optional<core::agent_entry> {
				auto added      = aStart;
				added.Name      = "Antigravity launcher";
				added.Protocol  = core::agent_protocol::antigravity_acp;
				added.Preset    = std::nullopt;
				added.Program   = agy.string();
				added.Arguments = { "--fixture-quirk", "folder-must-follow-acp" };
				auto late       = core::standard_launch_profile(core::launch_standard::antigravity_acp);
				late.Order      = { core::launch_part::subcommand, core::launch_part::restrictions, core::launch_part::settings_folder, core::launch_part::review_agent };
				added.Launch    = late;
				return added;
			});
			programs->add_agent(std::nullopt);
			wait([&] {
				const auto& added = setup->projection().Preferences.Agents;
				return std::ranges::any_of(added, [](const core::agent_entry& aEntry) { return aEntry.Name == "Antigravity launcher" && aEntry.Launch.has_value(); });
			},
				 "the launcher is added as a custom agent");
			programs->findChild<QPushButton*>(QStringLiteral("settingsCheckAgent"))->click();
			wait([&] { return !setup->projection().Checking; }, "Check all ends");

			choose(QStringLiteral("Antigravity launcher"));
			// The folder written late is not used: refused at start, nothing
			// sent, and the card offers the move.
			const auto late = ask(QStringLiteral("Which file changes most?"), "the question through the launcher");
			expect(tab->turn_outcome(late) != core::agent_turn_outcome::answered, "a start the check refuses is not answered");
			expect(count_of(read_file(agents / "acp-received.log"), R"("method":"session/prompt")") == 1U, "and no prompt was sent");
			auto* const fix = tab->turn_fix(late);
			wait([&] { return fix != nullptr && fix->isVisibleTo(&window) && fix->findChild<QPushButton*>(QStringLiteral("agentTurnTryFix")) != nullptr; }, "the failure card offers a fix");
			const auto setting = label_text(fix, QStringLiteral("agentTurnFixSetting"));
			std::cout << "failure card: " << setting.toStdString() << " | " << tab->turn_answer(late).left(300).toStdString() << '\n';
			expect(setting.contains(QStringLiteral("Put the settings folder first")), "the fix is the folder first after acp: " + setting.toStdString());
			expect(tab->turn_answer(late).contains(QStringLiteral("did not use BetterPullReview's settings folder")), "the refusal names the fact: " + tab->turn_answer(late).toStdString());

			// Try this fix asks again with the move for that run only.
			wait([&] { return fix->findChild<QPushButton*>(QStringLiteral("agentTurnTryFix")) != nullptr && fix->findChild<QPushButton*>(QStringLiteral("agentTurnTryFix"))->isEnabled(); },
				 "Try this fix can be pressed once the run has ended");
			fix->findChild<QPushButton*>(QStringLiteral("agentTurnTryFix"))->click();
			const auto settled = [&] {
				const auto count = tab->turn_count();
				return count > late + 1U && tab->state() != qt::agent_tab_state::working && tab->turn_outcome(count - 1U).has_value() && access::agent_invocation_evidence(*application).Quiescent;
			};
			if (!e2e::wait_until_plain(settled, e2e::extended_agent_budget)) {
				throw std::runtime_error{ "timed out: Try this fix asks again; turns=" + std::to_string(tab->turn_count()) + " state=" + std::to_string(static_cast<int>(tab->state()))
										  + " refusal=" + tab->send_refusal_text().toStdString() + " last=" + tab->turn_answer(tab->turn_count() - 1U).left(300).toStdString() };
			}
			const auto tried = tab->turn_count() - 1U;
			expect(tab->turn_outcome(tried) == core::agent_turn_outcome::answered, "with the folder first it answers: " + tab->turn_answer(tried).toStdString());
			expect(count_of(read_file(agents / "acp-received.log"), R"("method":"session/prompt")") == 2U, "the tried run sent its prompt");
			const auto stillLate = std::ranges::find(setup->projection().Preferences.Agents, std::string{ "Antigravity launcher" }, &core::agent_entry::Name);
			expect(stillLate != setup->projection().Preferences.Agents.end() && stillLate->Launch.has_value() && core::launch_profile_differs(*stillLate->Launch), "nothing was saved by trying");
			auto* const worked = tab->turn_fix(tried);
			wait([&] { return worked != nullptr && worked->findChild<QPushButton*>(QStringLiteral("agentTurnKeepFix")) != nullptr; }, "the answer offers Keep this fix");
			worked->findChild<QPushButton*>(QStringLiteral("agentTurnKeepFix"))->click();
			wait([&] {
				const auto& kept = setup->projection().Preferences.Agents;
				const auto  it   = std::ranges::find(kept, std::string{ "Antigravity launcher" }, &core::agent_entry::Name);
				return it != kept.end() && (!it->Launch || !core::launch_profile_differs(*it->Launch));
			},
				 "Keep this fix saves the folder first, its Standard");

			// [[BPR-2485]], [[BPR-2487]]. The same card for a Claude launcher
			// that is signed in only with `-p` first ([[BPR-2306]]), written
			// with print mode late: the owner's look adds this agent.
			const auto claude = agents / "claude";
			std::filesystem::copy_file(aAgy.parent_path() / "claude", claude);
			programs->set_editor([&claude](const core::agent_entry& aStart, QWidget*) -> std::optional<core::agent_entry> {
				auto added      = aStart;
				added.Name      = "Work Claude";
				added.Protocol  = core::agent_protocol::claude_stream_json;
				added.Preset    = std::nullopt;
				added.Program   = claude.string();
				added.Arguments = { "--fixture-quirk", "print-first" };
				auto launch     = core::standard_launch_profile(core::launch_standard::claude_launcher);
				auto order      = core::resolved_launch_order(launch);
				std::erase(order, core::launch_part::print);
				order.insert(std::ranges::find(order, core::launch_part::settings_read), core::launch_part::print);
				launch.Order = order;
				added.Launch = launch;
				return added;
			});
			programs->add_agent(std::nullopt);
			wait([&] { return std::ranges::any_of(setup->projection().Preferences.Agents, [](const core::agent_entry& aEntry) { return aEntry.Name == "Work Claude"; }); }, "Work Claude is added");
			choose(QStringLiteral("Work Claude"));
			const auto signedOut = ask(QStringLiteral("Which file changes most?"), "the question through the Claude launcher");
			expect(tab->turn_outcome(signedOut) != core::agent_turn_outcome::answered, "print mode late is not signed in");
			auto* const printFix = tab->turn_fix(signedOut);
			wait([&] { return printFix != nullptr && printFix->isVisibleTo(&window) && printFix->findChild<QPushButton*>(QStringLiteral("agentTurnTryFix")) != nullptr; }, "the Claude failure card offers a fix");
			const auto printSetting = label_text(printFix, QStringLiteral("agentTurnFixSetting"));
			std::cout << "Claude failure card: " << printSetting.toStdString() << " | " << tab->turn_answer(signedOut).left(300).toStdString() << '\n';
			expect(printSetting.contains(QStringLiteral("Put Print mode first")), "the fix is print mode first: " + printSetting.toStdString());
			wait([&] { return printFix->findChild<QPushButton*>(QStringLiteral("agentTurnTryFix"))->isEnabled(); }, "Claude: Try this fix can be pressed");
			printFix->findChild<QPushButton*>(QStringLiteral("agentTurnTryFix"))->click();
			const auto printSettled = [&] {
				const auto count = tab->turn_count();
				return count > signedOut + 1U && tab->state() != qt::agent_tab_state::working && tab->turn_outcome(count - 1U).has_value() && access::agent_invocation_evidence(*application).Quiescent;
			};
			if (!e2e::wait_until_plain(printSettled, e2e::extended_agent_budget)) {
				throw std::runtime_error{ "timed out: Claude Try this fix; turns=" + std::to_string(tab->turn_count()) + " last=" + tab->turn_answer(tab->turn_count() - 1U).left(300).toStdString() };
			}
			const auto printTried = tab->turn_count() - 1U;
			expect(tab->turn_outcome(printTried) == core::agent_turn_outcome::answered, "Claude: with print mode first it answers: " + tab->turn_answer(printTried).toStdString());
			auto* const printWorked = tab->turn_fix(printTried);
			wait([&] { return printWorked != nullptr && printWorked->findChild<QPushButton*>(QStringLiteral("agentTurnKeepFix")) != nullptr; }, "Claude: the answer offers Keep this fix");
			printWorked->findChild<QPushButton*>(QStringLiteral("agentTurnKeepFix"))->click();
			wait([&] {
				const auto& kept = setup->projection().Preferences.Agents;
				const auto  it   = std::ranges::find(kept, std::string{ "Work Claude" }, &core::agent_entry::Name);
				return it != kept.end() && (!it->Launch || !core::launch_profile_differs(*it->Launch));
			},
				 "Claude: Keep this fix saves print mode first, its Standard");
			stop();
		} catch (...) {
			stop();
			throw;
		}
	}
} // namespace

auto main(int argc, char** argv) -> int
try {
	QApplication application{ argc, argv };
	if (argc != 2) {
		std::cerr << "usage: test_agent_antigravity_question_public_path FIXTURE_AGENT_FOLDER\n";
		return EXIT_FAILURE;
	}
	run_course(std::filesystem::path{ argv[1] } / "agy");
	std::cout << "agent-antigravity-question:pass\n";
	return EXIT_SUCCESS;
} catch (const std::exception& aError) {
	std::cerr << "agent-antigravity-question: " << aError.what() << '\n';
	return EXIT_FAILURE;
}
