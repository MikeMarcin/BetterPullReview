/// \file
/// \brief [[BPR-2177]] (owner, 2026-11-14: "we need a fixture agent for
/// testing why am I wasting a ton of money just seeing how buttons and UI flow
/// works"). A person's session on a tests-on build (`FixtureAgentSession`, as
/// any `--attended…` launch sets it) runs the fixture agent and never a real
/// one: a `claude` and a `codex` first on `PATH` that would leave a mark, an
/// absolute and a bare `claude` are refused by the launch guard; the agent
/// picker says "Fixture agent"; a question is answered by the fixture agent.
/// [[BPR-2427]], RFC-BPR-0131 AC04: the tab shows Antigravity's scope before
/// the first send. [[BPR-2423]], RFC-BPR-0131 AC08: so with Antigravity CLI. The fixture `agy`
/// is admitted and offered as "Fixture agent (Antigravity)"; a real `agy`
/// first on `PATH`, at a saved path or under another name (an Antigravity
/// launch's strict admission) is refused.

#include "../../src/app/src/github_application_fixture_access.hpp"
#include "bpr/application/agent_launch.hpp"
#include "bpr/application/tour_agent_conversation.hpp"
#include "bpr/application/tour_agent_drafting.hpp"
#include "bpr/application/writing_hooks.hpp"
#include "bpr/core/agent_report.hpp"
#include "bpr/core/description_draft.hpp"
#include "bpr/core/feedback_evaluation.hpp"
#include "bpr/core/feedback_replies.hpp"
#include "bpr/core/local_changes.hpp"
#include "bpr/core/local_draft_check.hpp"
#include "bpr/core/local_draft_tour.hpp"
#include "bpr/core/returning_review.hpp"
#include "bpr/core/suggest_change.hpp"
#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/agent_setup_view.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/side_chat_panel.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"
#include "public_path_poll.hpp"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QTemporaryDir>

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
	void wait(Predicate aPredicate, const char* aMessage)
	{
		if (!e2e::wait_until_plain(aPredicate, e2e::extended_agent_budget)) {
			throw std::runtime_error{ aMessage };
		}
	}

	void expect(const bool aCondition, const std::string& aMessage)
	{
		if (!aCondition) {
			throw std::runtime_error{ aMessage };
		}
	}

	// [[BPR-2224]]. Go through the admitted executable and the production
	// decoder. Neither the editable sentence nor the material names a shape.
	auto fixture_answer(const std::string& aFixture, const std::string& aPrompt) -> std::string
	{
		expect(aPrompt.contains("Explain the change carefully."), "the flow sends the one-sentence edit");
		auto agent = QProcess{ };
		auto env   = QProcessEnvironment::systemEnvironment();
		env.insert(QStringLiteral("BPR_FIXTURE_AGENT_STEERABLE"), QStringLiteral("0"));
		env.insert(QStringLiteral("BPR_FIXTURE_AGENT_PAUSE_MS"), QStringLiteral("0"));
		agent.setProcessEnvironment(env);
		agent.start(QString::fromStdString(aFixture), { QStringLiteral("-p"), QStringLiteral("--output-format"), QStringLiteral("stream-json") });
		expect(agent.waitForStarted(), "the admitted writing fixture starts");
		agent.write(QByteArray::fromStdString(aPrompt));
		agent.closeWriteChannel();
		expect(agent.waitForFinished() && agent.exitStatus() == QProcess::NormalExit && agent.exitCode() == 0, "the fixture completes the writing request");
		const auto lines = agent.readAllStandardOutput().trimmed().split('\n');
		return QJsonDocument::fromJson(lines.last()).object().value(QStringLiteral("result")).toString().toStdString();
	}
	void check_writing_results(const std::string& aFixture)
	{
		using hook    = core::writing_hook;
		using flow    = core::flow_prompt;
		auto settings = core::writing_hook_settings{ };
		for (const auto key : { flow::outline, flow::comment, flow::enhance_writing }) {
			settings.flow(key).Text = "Explain the change carefully.";
		}
		for (const auto target : { hook::outline, hook::comment, hook::enhance_writing }) {
			const auto rewrite    = target == hook::enhance_writing;
			auto       request    = core::writing_request{ };
			request.Target.Hook   = target;
			request.Scope         = rewrite ? core::writing_scope::field : core::writing_scope::empty_field;
			request.Raw           = rewrite ? "This loop visits each item twice." : "";
			request.Selection.End = request.Raw.size();
			const auto sources    = std::vector<application::writing_source>{ { target == hook::outline ? "selected-source" : "stop-source", "The loop repeats the same work." } };
			const auto prompt     = application::build_writing_prompt(settings, request, sources);
			expect(prompt && prompt->contains("Explain the change carefully."), "one edited sentence reaches each writing request");
			const auto answer = fixture_answer(aFixture, *prompt);
			const auto parsed = application::decode_writing_result(answer, target, sources, target == hook::comment);
			expect(parsed && !parsed->Insufficient && (target == hook::outline ? parsed->Stops.size() == 1U : !parsed->Replacement.empty()), "the fixture returns a usable outline, sourced draft or rewrite for the selected Result: " + answer);
		}
	}
	void check_flow_results(const std::string& aFixture)
	{
		using flow    = core::flow_prompt;
		auto settings = core::writing_hook_settings{ };
		for (const auto& row : core::flow_definitions()) {
			settings.flow(row.Key).Text = "Explain the change carefully.";
		}
		const auto run = [&](flow aKey, std::string aMaterial) {
			return fixture_answer(aFixture, application::flow_run_instructions(settings, aKey) + "\n\n" + aMaterial);
		};
		expect(core::read_description_draft(run(flow::local_description, "Changed renderer.cpp")).has_value(), "the draft has the three description headings");
		expect(core::read_commit_message_answer(run(flow::local_commit_message, "Changed renderer.cpp")).has_value(), "the draft has a commit subject and body");
		const auto proposals = core::parse_local_answer(run(flow::local_discussion, std::string{ core::local_proposal_contract() } + "\nDraft the tour: propose stops on this candidate's lines.\n### parser.cpp (modified)\n1 one\n2 two\n"));
		expect(!proposals.Malformed && proposals.Proposals.size() == 1U, "a discussion can still propose a stop");
		const auto first = [&](flow aKey, core::prompt_result aResult, std::string aMaterial) {
			return run(aKey, application::agent_tab_instructions(settings, { .HumanAudience = true, .PostedComments = aKey != flow::review_suggest_change && aKey != flow::review_explain_file }, aResult, { }) + "\n" + aMaterial);
		};
		const auto suggested = first(flow::review_suggest_change, core::prompt_result::line_suggestion, "suggest.lines\tsrc/engine/renderer.cpp\nsuggest.comment\tExplain why we draw before presenting.\n");
		expect(core::read_suggested_replacement(suggested).has_value(), "a line suggestion keeps its exact source and replacement");
		const auto claim = first(flow::review_proposed_fix, core::prompt_result::thread_claims, "");
		expect(core::read_addressed_claim(claim).has_value(), "the returning question still yields a thread claim");
		for (const auto key : { flow::review_explain_file, flow::review_latest_upload }) {
			const auto report = core::read_report_answer(first(key, core::prompt_result::report, ""));
			expect(report.Report.starts_with("# ") && report.Report.contains("\n## "), "a first answer has a report title and sections");
		}
		const auto session  = core::agent_session{ .Id = core::agent_session_id{ 1U } };
		const auto findings = application::decode_agent_review_findings(run(flow::local_self_review, "### parser.cpp (modified)\n1 one\n2 two\n3 three\n4 four\n"), session, { });
		expect(findings && findings->Findings.size() == 3U, "a local review still supplies the three finding cards");
		const auto items    = std::string{ R"(```bpr-feedback-items
[{"item":"thread:T1","kind":"thread","body":"Name the parser."}]
```)" };
		const auto asked    = std::vector<core::feedback_asked_item>{ { "thread:T1", "first" } };
		const auto verdicts = core::read_feedback_evaluation(run(flow::local_feedback_evaluate, items), asked);
		expect(!verdicts.Malformed && verdicts.Proposals.size() == 1U, "the matching feedback item receives a verdict");
		const auto replies = core::read_feedback_replies(run(flow::local_feedback_reply, std::string{ core::feedback_reply_contract() } + "\n" + items), asked);
		expect(!replies.Malformed && replies.Replies.size() == 1U, "the matching feedback item receives a reply");
		const auto plan = core::read_check_plan(run(flow::local_run_check, std::string{ core::local_check_plan_contract() } + "\nThe author asks: run the parser tests."), 1U);
		expect(plan.Plan.has_value(), "a check still returns a plan for approval");
		const auto guidance = [&](flow aKey) { return std::string{ application::effective_flow_prompt(settings, aKey) }; };
		for (const auto key : { flow::tour_stop, flow::tour_part, flow::tour_whole }) {
			const auto reply = application::decode_tour_ask_answer(fixture_answer(aFixture, application::tour_reply_instructions(key == flow::tour_whole) + guidance(key)));
			expect(reply && !reply->Reply.empty(), "an edited chat still answers the author");
		}
		const auto draft = application::decode_tour_draft_answer(fixture_answer(aFixture, application::tour_draft_instructions(true, core::tour_stop_budget_for({ })) + guidance(flow::tour_draft) + "\nsrc/engine/renderer.cpp"));
		expect(draft && draft->Stops.size() == 2U, "drafting still returns the two fixture stops");
	}
}

auto main(int argc, char** argv) -> int
{
	qputenv("QT_QPA_PLATFORM", qEnvironmentVariableIsSet("QT_QPA_PLATFORM") ? qgetenv("QT_QPA_PLATFORM") : QByteArray{ "offscreen" });
	QApplication  qtApplication{ argc, argv };
	QTemporaryDir data;
	auto          dataRoot = e2e::private_data_root(data);
	if (!dataRoot || argc < 2) {
		std::cerr << "usage: fixture_agent_guard_public_path FIXTURE_AGENT_FOLDER\n";
		return EXIT_FAILURE;
	}
	const auto fixtureFolder = std::filesystem::path{ argv[1] };
	// The person's own agents, first on PATH: they leave a mark if started.
	const auto real   = std::filesystem::path{ data.path().toStdString() } / "real-agents";
	const auto marked = std::filesystem::path{ data.path().toStdString() } / "real-agent-started";
	std::filesystem::create_directories(real);
	for (const auto* const name : { "claude", "codex", "agy" }) {
		const auto program = real / name;
		std::ofstream{ program } << "#!/bin/sh\necho \"$0 $*\" >> '" << marked.string() << "'\nexit 1\n";
		std::filesystem::permissions(program, std::filesystem::perms::owner_all);
	}
	qputenv("PATH", QByteArray::fromStdString(real.string() + ":" + qgetenv("PATH").toStdString()));
	std::unique_ptr<app::github_application> application;
	try {
		auto options                = app::detail::github_public_path_fixture_options{ .ApplicationDataRoot = dataRoot };
		options.FixtureAgentSession = true;
		auto terminal               = false;
		auto startup                = access::start(app::detail::github_public_path_fixture::nested_folders_v1, std::move(options), [&](auto aResult) {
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
		wait([&] { return window.github_open_action()->isEnabled(); }, "connected");
		window.home_open_bar()->setText(QStringLiteral("bpr-fixtures/nested-folders#21"));
		window.home_open_action()->trigger();
		// The file at a line, as the ask courses open it: the question is about
		// that line, so its comparison and selection must be in (BPR-2180 v004
		// shows a code skeleton first).
		const auto path = QStringLiteral("src/engine/renderer.cpp");
		wait([&] { return window.go_to_file_line(path, 12U, false) && window.active_document_path() == path; }, "a file opens at a line");
		wait([&] {
			const auto* const comparison = window.comparison_surface();
			return comparison != nullptr && comparison->current_result() != nullptr && comparison->selection().has_value();
		},
			 "the comparison and its selected line are in");

		// The guard: only the fixture agent's folder is admitted.
		expect(access::fixture_agent_admits(*application, (fixtureFolder / "claude").string()) && access::fixture_agent_admits(*application, (fixtureFolder / "codex").string()),
			   "the fixture agent is admitted");
		const auto bare = access::fixture_agent_admits(*application, "claude");
		expect(bare && std::filesystem::path{ *bare }.parent_path() == fixtureFolder, "a bare claude starts the fixture agent, never the PATH's: " + bare.value_or("refused"));
		check_writing_results(*bare);
		check_flow_results(*bare);
		for (const auto& refused : { (real / "claude").string(), (real / "codex").string(), std::string{ "/opt/homebrew/bin/claude" }, std::string{ "/usr/local/bin/some-wrapper" } }) {
			expect(!access::fixture_agent_admits(*application, refused), "a real agent program is refused: " + refused);
		}
		// [[BPR-2423]]. Antigravity CLI: the fixture `agy`, found bare in its
		// folder, and never a real one by any route.
		for (const auto strict : { false, true }) {
			expect(access::fixture_agent_admits(*application, (fixtureFolder / "agy").string(), strict).has_value(), "the fixture agy is admitted");
			const auto bareAgy = access::fixture_agent_admits(*application, "agy", strict);
			expect(bareAgy && std::filesystem::path{ *bareAgy }.parent_path() == fixtureFolder, "a bare agy starts the fixture agent, never the PATH's: " + bareAgy.value_or("refused"));
			const auto home = std::filesystem::path{ qEnvironmentVariable("HOME").toStdString() };
			for (const auto& refused : { (real / "agy").string(), (home / ".local" / "bin" / "agy").string(), std::string{ "/opt/homebrew/bin/agy" }, (real / "gemini-review").string() }) {
				expect(!access::fixture_agent_admits(*application, refused, strict), "a real agy is refused: " + refused);
			}
		}

		// The setup finds the fixture agent, already set up and chosen: the
		// owner's look ask-v002 (2026-11-14) opened on Codex, which no fixture
		// answered ("Aren't we supposed to have a mack agent for testing now?").
		window.open_agent_question();
		auto* const tab = window.agent_tab();
		wait([tab] { return tab->setup_readiness() != qt::agent_setup_readiness::checking; }, "the agent setup looks for agents");
		static_cast<void>(e2e::wait_until_plain([tab] { return tab->setup_readiness() == qt::agent_setup_readiness::ready; }, e2e::extended_agent_budget));
		if (tab->setup_readiness() != qt::agent_setup_readiness::ready) {
			const auto& setup = window.agent_setup()->projection();
			auto        rows  = std::string{ };
			for (const auto& row : setup.State.Rows) {
				rows += std::string{ core::stable_name(row.Agent) } + (row.Verdict.Permitted ? "+" : "-") + std::to_string(static_cast<int>(row.Verdict.Refusal)) + " ";
			}
			throw std::runtime_error{ "the fixture agent is set up without a step: step " + std::string{ core::stable_name(setup.Step) } + ", chosen "
									  + (setup.State.Chosen ? std::string{ core::stable_name(*setup.State.Chosen) } : std::string{ "none" }) + ", rows " + rows
									  + ", repository " + (setup.State.RepositoryChosen ? "chosen" : "not chosen") + ", checks " + std::to_string(static_cast<int>(setup.State.AgentCheck.State)) + "/" + std::to_string(static_cast<int>(setup.State.WorkspaceCheck.State)) + ", tab state setting-up " + std::to_string(tab->isVisible()) };
		}
		auto* const selector = window.agent_panel()->profile_selector();
		auto        names    = QStringList{ };
		for (auto index = 0; index < selector->count(); ++index) {
			names << selector->itemText(index);
		}
		expect(names.join(QLatin1Char('|')).contains(QStringLiteral("Fixture agent")), "the picker names the fixture agent: " + names.join(QLatin1Char('|')).toStdString());
		expect(names.contains(QStringLiteral("Fixture agent (Antigravity)")), "the picker offers the fixture-backed Antigravity CLI: " + names.join(QLatin1Char('|')).toStdString());
		if (!selector->currentText().startsWith(QStringLiteral("Fixture agent"))) {
			auto entries = std::string{ };
			for (const auto& entry : window.agent_setup()->projection().Preferences.Agents) {
				entries += entry.Name + "=" + entry.Program + " (" + std::to_string(static_cast<int>(entry.Protocol)) + ", preset " + (entry.Preset ? std::string{ core::stable_name(*entry.Preset) } : std::string{ "none" }) + ") ";
			}
			throw std::runtime_error{ "the fixture agent is chosen: " + selector->currentText().toStdString() + " of " + names.join(QLatin1Char('|')).toStdString() + "; entries " + entries
									  + "; preferred " + std::to_string(window.agent_setup()->projection().Preferences.PreferredAgent) };
		}
		for (auto index = 0; index < selector->count(); ++index) {
			expect(selector->itemText(index).startsWith(QStringLiteral("Fixture agent")), "every offered agent is the fixture: " + names.join(QLatin1Char('|')).toStdString());
		}
		// Look ask-v003 (owner, 2026-11-14: "The footer does not say fixture
		// agent"): every place the agent is named says so.
		auto footers = 0;
		for (auto* const footer : window.findChildren<QWidget*>()) {
			const auto text = footer->property("agentRunSettingsText").toString();
			if (!text.isEmpty()) {
				++footers;
				expect(text.startsWith(QStringLiteral("Fixture agent")), "the footer names the fixture agent: " + text.toStdString());
			}
		}
		if (footers == 0) {
			auto seen = std::string{ };
			for (auto* const footer : window.findChildren<QWidget*>()) {
				seen += footer->accessibleName().toStdString() + (footer->isVisible() ? " (shown) " : " (hidden) ");
			}
			throw std::runtime_error{ "a footer names the agent: " + seen };
		}
		expect(window.agent_setup()->ready_title() == QStringLiteral("Fixture agent is ready"),
			   "the setup and its Check name the fixture agent: " + window.agent_setup()->ready_title().toStdString());

		// A question: the fixture agent answers, and no real program ran.
		const auto turns = tab->turn_count();
		// [[BPR-2153]], BPR-2181: the fixture agent is a saved entry, so the
		// turn runs on the session's runtime, which takes it once the window
		// has lent it the review's authority; a send before that is refused
		// and said, and is sent again here.
		auto asking = QElapsedTimer{ };
		asking.start();
		while (tab->turn_count() == turns && tab->state() != qt::agent_tab_state::working && asking.elapsed() < 30000) {
			tab->question_editor()->setPlainText(QStringLiteral("What does this change do?"));
			QApplication::processEvents();
			tab->ask_button()->click();
			static_cast<void>(e2e::wait_until_plain([&] { return tab->state() == qt::agent_tab_state::working || tab->turn_count() > turns; }, std::chrono::milliseconds{ 1500 }));
		}
		wait([&] { return tab->turn_count() > turns && tab->turn_answer(tab->turn_count() - 1U).contains(QStringLiteral("fixture agent")) && access::agent_invocation_evidence(*application).Quiescent; },
			 "the fixture agent answers");
		expect(!std::filesystem::exists(marked), "no real agent program was started");

		// [[BPR-2423]]. The fixture-backed Antigravity CLI answers through the
		// window: picked in the Agent tab, asked, and answered over ACP.
		const auto antigravity = selector->findText(QStringLiteral("Fixture agent (Antigravity)"));
		expect(antigravity >= 0, "the picker offers Antigravity");
		selector->setCurrentIndex(antigravity);
		QApplication::processEvents();
		// [[BPR-2427]]. Before the first send the tab says the scope the
		// fixture's records qualify here: the read-only checkout.
		const auto scopeShown = e2e::wait_until_plain([&] { return tab->review_scope_notice()->isVisible() && tab->review_scope_notice()->property("reviewScope").toString() == QStringLiteral("checkout"); },
													  std::chrono::milliseconds{ 10000 });
		expect(scopeShown, "the scope is shown before the first send: visible=" + std::to_string(tab->review_scope_notice()->isVisible()) + " scope=" + tab->review_scope_notice()->property("reviewScope").toString().toStdString() + " refusal=" + tab->review_scope_notice()->property("scopeRefusal").toString().toStdString() + " text=" + tab->review_scope_notice()->text().toStdString());
		expect(tab->review_scope_notice()->text().contains(QStringLiteral("reads this pull request's checkout, read-only")), "in words: " + tab->review_scope_notice()->text().toStdString());
		const auto before = tab->turn_count();
		asking.restart();
		while (tab->turn_count() == before && tab->state() != qt::agent_tab_state::working && asking.elapsed() < 30000) {
			tab->question_editor()->setPlainText(QStringLiteral("What does this change do?"));
			QApplication::processEvents();
			tab->ask_button()->click();
			static_cast<void>(e2e::wait_until_plain([&] { return tab->state() == qt::agent_tab_state::working || tab->turn_count() > before; }, std::chrono::milliseconds{ 1500 }));
		}
		wait([&] { return tab->turn_count() > before && tab->turn_answer(tab->turn_count() - 1U).contains(QStringLiteral("Fixture session: model gemini-fixture-pro")) && access::agent_invocation_evidence(*application).Quiescent; },
			 "the fixture-backed Antigravity CLI answers over ACP");
		expect(!std::filesystem::exists(marked), "and no real agy was started");
		application->begin_shutdown();
		wait([&] { return application->status().ShutdownComplete; }, "shutdown");
		std::cout << "fixture-agent-guard:pass\n";
		return EXIT_SUCCESS;
	} catch (const std::exception& aError) {
		std::cerr << "fixture-agent-guard: " << aError.what() << '\n';
		if (application) {
			const auto* const tab = application->window().agent_tab();
			std::cerr << "agent-panel: " << application->window().agent_panel()->status_text().toStdString() << "\nturns: " << tab->turn_count()
					  << "\nlast: " << (tab->turn_count() > 0U ? tab->turn_answer(tab->turn_count() - 1U).toStdString() + " / " + tab->turn_footer(tab->turn_count() - 1U).toStdString() : std::string{ })
					  << "\nrefusal: " << tab->send_refusal_text().toStdString() << '\n';
			application->begin_shutdown();
		}
		return EXIT_FAILURE;
	}
}
