#include "../git_contract/windows_system_root.hpp"
#include "../sqlite_contract/scratch_root.hpp"
#include "../support/cut_controls.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "../workspace_contract/workspace_fixture.hpp"
#include "attended_look_quit.hpp"
#include "bpr/application/document_tabs_projection.hpp"
#include "bpr/application/manual_executor.hpp"
#include "bpr/core/local_draft_change_run.hpp"
#include "bpr/core/local_draft_publication.hpp"
#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/local_change_card.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/local_draft_workflow_area.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/tour_side_chat.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "local_draft_desktop.hpp"
#include "local_draft_open_diagnostic.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QTabWidget>
#include <QTimer>
#include <algorithm>
#include <variant>

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/// \file
/// \brief [[BPR-2602]], owner 2026-12-09: "I think we should move this option
/// into the Author tab and I think we should use the workspace of the
/// author"; "let's remove it from overview, but we can have status still
/// have a shortcut that takes you to author tab and does it". Through the
/// real workbench window and the real local-draft composition, on a real Git
/// worktree whose GitHub remote is a local bare repository
/// (`url.<bare>.insteadOf`), with the fixture agent (`bpr_fixture_agent`)
/// run as Claude Code in the worktree: a draft associated with pull request
/// #7 offers Update from target in Author; Status's shortcut
/// (`update_from_target_shortcut`, what Overview's Status button calls) brings
/// Author forward and starts it as an author change run in the author's own
/// worktree, with the author's Git allowed and push refused; the fixture
/// agent really fetches `main` from the bare repository and merges it, and
/// nothing reaches GitHub until Author's Push, which then fast-forwards the
/// pull request's branch. A branch that moved on GitHub since is never pushed
/// over: Push is refused and GitHub's branch keeps the other commit.

namespace {
	using namespace bpr;
	using tests::expect;
	using tests::workspace_contract::git_runner;
	using tests::workspace_contract::write_file;

	void settle(application::manual_executor& aLanes)
	{
		for (int round = 0; round < 8; ++round) {
			aLanes.drain();
			QApplication::processEvents();
		}
	}

	void capture(QWidget& aWidget, const QString& aName)
	{
		const auto directory = qEnvironmentVariable("BPR_LOCAL_DRAFT_RENDER_DIR");
		const auto image     = aWidget.grab().toImage();
		expect(!image.isNull(), "rendered");
		if (!directory.isEmpty()) {
			QDir{ }.mkpath(directory);
			expect(image.save(QDir{ directory }.filePath(aName + QStringLiteral(".png"))), "render saved");
		}
		std::cout << "RENDER " << aName.toStdString() << ' ' << image.width() << 'x' << image.height() << '\n';
		tests::expect_whole_controls(aWidget, aName.toStdString());
	}

	void commit(const git_runner& aGit, const std::filesystem::path& aCheckout, const std::string& aPath, const std::string& aBytes, const std::string& aMessage)
	{
		write_file(aCheckout / aPath, aBytes);
		aGit(aCheckout, { "add", "-A" });
		aGit(aCheckout, { "commit", "--quiet", "-m", aMessage });
	}

	void identify(const git_runner& aGit, const std::filesystem::path& aCheckout)
	{
		aGit(aCheckout, { "config", "user.name", "Fixture Author" });
		aGit(aCheckout, { "config", "user.email", "author@example.invalid" });
		aGit(aCheckout, { "config", "commit.gpgsign", "false" });
	}

	/// Runs the fixture agent as Claude Code's one-shot stream JSON in the
	/// run's working folder, as the application's runner does: its answer and
	/// the commands it ran.
	auto run_fixture(const QString& aAgent, const application::local_draft_agent_run& aRun, const std::filesystem::path& aHistoryRoot = { }) -> application::local_draft_agent_answer
	{
		auto process     = QProcess{ };
		auto environment = QProcessEnvironment::systemEnvironment();
		environment.insert(QStringLiteral("BPR_FIXTURE_AGENT_STEERABLE"), QStringLiteral("0"));
		environment.insert(QStringLiteral("BPR_FIXTURE_AGENT_PAUSE_MS"), QStringLiteral("0"));
		if (!aHistoryRoot.empty()) {
			environment.insert(QStringLiteral("BPR_FIXTURE_HISTORY_ROOT"), QString::fromStdString(aHistoryRoot.string()));
			environment.insert(QStringLiteral("GIT_ALLOW_PROTOCOL"), QStringLiteral("file"));
		}
		process.setProcessEnvironment(environment);
		process.setWorkingDirectory(QString::fromStdString(aRun.Folder));
		process.start(aAgent, { QStringLiteral("-p"), QStringLiteral("--output-format"), QStringLiteral("stream-json"), QStringLiteral("--append-system-prompt"), QString::fromStdString(aRun.Instructions) });
		auto message = QJsonObject{ { QStringLiteral("type"), QStringLiteral("user") },
									{ QStringLiteral("message"), QJsonObject{ { QStringLiteral("role"), QStringLiteral("user") }, { QStringLiteral("content"), QString::fromStdString(aRun.Prompt) } } } };
		process.write(QJsonDocument{ message }.toJson(QJsonDocument::Compact) + '\n');
		process.closeWriteChannel();
		expect(process.waitForFinished(bpr::tests::scaled_ms(60000)), "the fixture agent finished");
		auto answer = application::local_draft_agent_answer{ };
		for (const auto& line : process.readAllStandardOutput().split('\n')) {
			const auto object = QJsonDocument::fromJson(line).object();
			if (object.value(QStringLiteral("type")).toString() == QStringLiteral("result")) {
				answer.Answered = true;
				answer.Text     = object.value(QStringLiteral("result")).toString().toStdString();
			}
			const auto content = object.value(QStringLiteral("message")).toObject().value(QStringLiteral("content")).toArray();
			for (const auto& item : content) {
				const auto use = item.toObject();
				if (use.value(QStringLiteral("type")).toString() == QStringLiteral("tool_use")) {
					answer.Commands.push_back(use.value(QStringLiteral("input")).toObject().value(QStringLiteral("command")).toString().toStdString());
				}
			}
		}
		return answer;
	}

	auto oid(const std::string& aText) -> core::git_commit_oid
	{
		const auto parsed = core::parse_git_commit_oid(aText);
		expect(parsed.has_value(), "a commit id: " + aText);
		return *parsed;
	}
}

auto main(int aArgc, char** aArgv) -> int
try {
	const auto sample     = aArgc > 6 ? std::string_view{ aArgv[6] } : std::string_view{ };
	const auto grant      = sample == "grant";
	const auto changeLook = sample == "changes";
	if (grant) {
		QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
	}
	QApplication app{ aArgc, aArgv };
	const auto   git = tests::workspace_contract::git_from(aArgc, aArgv);
	if (!git) {
		std::cout << "update-from-target-desktop-public-path:skipped (no Git)\n";
		return EXIT_SUCCESS;
	}
	const auto gitExecutable = std::filesystem::canonical(std::filesystem::path{ aArgv[2] });
	auto       agent         = QString{ };
	for (int index = 1; index + 1 < aArgc; ++index) {
		if (std::string{ aArgv[index] } == "--agent") {
			agent = QString::fromLocal8Bit(aArgv[index + 1]);
		}
	}
	expect(!agent.isEmpty(), "the fixture agent is given");
	// [[BPR-2070]]. The same window and disposable remote exercise
	// each independent history operation, with an optional interactive look.
	using kind   = core::change_run_kind;
	auto history = std::optional<kind>{ };
	auto look    = false;
	if (aArgc > 5) {
		expect((aArgc == 7 || (aArgc == 8 && std::string_view{ aArgv[7] } == "--check")) && std::string_view{ aArgv[5] } == "--attended-history", "a single named history operation");
		for (const auto operation : { kind::merge_target, kind::squash, kind::rebase }) {
			if (core::stable_name(operation) == aArgv[6]) {
				history = operation;
			}
		}
		if (grant || changeLook) {
			history = kind::ask_for_change;
		}
		expect(history.has_value(), "known history operation or change look");
		look = aArgc == 7;
	}
	auto       profileRoot = tests::sqlite_contract::scratch_root{ "update-from-target-profile" };
	auto       scratchRoot = tests::sqlite_contract::scratch_root{ "update-from-target-worktrees" };
	const auto root        = std::filesystem::canonical(scratchRoot.path());
	const auto seed        = root / "seed";
	const auto hosted      = root / "hosted.git";
	const auto worktree    = root / "engine";
	const auto colleague   = root / "colleague";
	const auto scratch     = root / "git-output.txt";
	const auto address     = std::string{ "https://github.com/acme/engine.git" };
	std::filesystem::create_directories(seed);
	(*git)(seed, { "init", "--quiet", "-b", "main" });
	identify(*git, seed);
	const auto body = std::string{ "\n1\n2\n3\n4\n5\n6\n7\n8\n9\n" };
	commit(*git, seed, "README.md", "engine" + body + "end\n", "initial");
	(*git)(root, { "clone", "--quiet", "--bare", seed.string(), hosted.string() });
	// The author's clone: GitHub's address, answered by the bare repository.
	(*git)(root, { "clone", "--quiet", hosted.string(), worktree.string() });
	identify(*git, worktree);
	(*git)(worktree, { "remote", "set-url", "origin", address });
	(*git)(worktree, { "config", "url." + hosted.string() + ".insteadOf", address });
	(*git)(worktree, { "checkout", "--quiet", "-b", "feature/cancel" });
	expect(std::filesystem::equivalent(git->output(worktree, { "ls-remote", "--get-url", "origin" }, scratch), hosted), "the remote resolves to the disposable repository");
	if (history) {
		commit(*git, worktree, "README.md", "search" + body + "end\n", "Document search");
	}
	// Pull request #7's head, on GitHub.
	commit(*git, worktree, "src/search.cpp", "int search() { return 2; }\n", "search");
	(*git)(worktree, { "push", "--quiet", "origin", "feature/cancel" });
	const auto head = oid(git->output(worktree, { "rev-parse", "HEAD" }, scratch));
	// Meanwhile the target moves on GitHub: a colleague's commit on main.
	(*git)(root, { "clone", "--quiet", hosted.string(), colleague.string() });
	identify(*git, colleague);
	if (history) {
		commit(*git, colleague, "README.md", "engine" + body + "target\n", "Update the guide");
	}
	commit(*git, colleague, "src/engine.cpp", "int engine() { return 1; }\n", "engine");
	(*git)(colleague, { "push", "--quiet", "origin", "main" });
	const auto target = oid(git->output(colleague, { "rev-parse", "HEAD" }, scratch));

	auto lanes  = application::manual_executor{ };
	auto window = std::make_unique<qt::workbench_window>();
	window->resize(1280, 860);
	window->show();
	auto drafts = std::make_unique<app::local_draft_desktop>(*window, profileRoot.path(), gitExecutable, bpr::tests::git_contract::windows_system_root(), lanes, lanes, app::local_draft_syntax{ }, &lanes);
	drafts->set_folder_chooser([&worktree] { return QString::fromStdString(worktree.string()); });
	drafts->set_consent_question([] { return true; });
	auto confirmations = std::vector<std::string>{ };
	if (!grant) {
		drafts->set_change_questions([](const std::string&) { return true; }, [&](const std::string& aText) { confirmations.push_back(aText); return true; });
	}
	auto runs = std::vector<application::local_draft_agent_run>{ };
	// What the update row showed while each run ran, and what the course did
	// meanwhile: turned this run's push on, or also moved GitHub's branch.
	struct seen_during
	{
		bool Shown        = false;
		bool Checked      = false;
		bool CheckedAfter = false;
	};
	auto during      = std::vector<seen_during>{ };
	auto checkDuring = false;
	auto moveDuring  = false;
	auto moved       = std::optional<core::git_commit_oid>{ };
	drafts->set_agent(
		[&](const application::local_draft_agent_run& aRun, const std::stop_token) {
			runs.push_back(aRun);
			if (history) {
				return run_fixture(agent, aRun, root);
			}
			auto  seen   = seen_during{ };
			auto* box    = window->local_draft()->workflow()->findChild<QCheckBox*>(QStringLiteral("authorUpdatePushWhenDone"));
			seen.Shown   = box != nullptr && !box->isHidden() && box->isEnabled();
			seen.Checked = box != nullptr && box->isChecked();
			if ((checkDuring || moveDuring) && box != nullptr) {
				box->click();
				QApplication::processEvents();
				if (checkDuring) {
					capture(*window, QStringLiteral("update-from-target-running-push-when-done"));
				}
				box               = window->local_draft()->workflow()->findChild<QCheckBox*>(QStringLiteral("authorUpdatePushWhenDone"));
				seen.CheckedAfter = box != nullptr && box->isChecked();
			}
			if (std::exchange(moveDuring, false)) {
				(*git)(colleague, { "fetch", "--quiet", "origin", "feature/cancel" });
				(*git)(colleague, { "checkout", "--quiet", "-B", "feature/cancel", "FETCH_HEAD" });
				commit(*git, colleague, "src/colleague.cpp", "int colleague() { return 3; }\n", "colleague");
				(*git)(colleague, { "push", "--quiet", "origin", "feature/cancel" });
				moved = oid(git->output(colleague, { "rev-parse", "HEAD" }, scratch));
				(*git)(colleague, { "checkout", "--quiet", "main" });
			}
			checkDuring = false;
			during.push_back(seen);
			if (runs.size() == 1U) {
				capture(*window, QStringLiteral("update-from-target-running"));
			}
			return run_fixture(agent, aRun);
		},
		&lanes,
		[] {
			return std::optional{ app::local_draft_desktop::agent_choice{
				.Identity = "fixture-claude", .Name = "Fixture agent", .Profile = 1U, .UpdateFromTarget = "TEAM_UPDATE_GUIDANCE: run only the smoke checks." } };
		});
	if (history) {
		window->set_document_tab_dispatch([&](const core::document_tab_intent& aIntent) {
			if (std::holds_alternative<core::open_tour_tab_intent>(aIntent)) {
				window->publish(application::document_tabs_projection{ .Tabs = { application::document_tab_entry{ .Id = core::document_tab_id{ 1000U }, .State = core::document_tab_view_state::ready, .Active = true, .Tour = true } } });
			}
		});
		window->set_local_draft_observer([&](const bool aShown) {
			if (aShown) {
				drafts->present_tour();
			}
		});
	}
	settle(lanes);
	window->home_prepare_button()->click();
	settle(lanes);
	auto* const page = window->local_draft();
	if (page != nullptr && !page->projection().Draft) {
		bpr::tests::end_to_end::print_local_draft_open(page->projection());
	}
	expect(page != nullptr && page->projection().Draft, "the worktree opens as a local draft");

	expect(window->author_update().Target.empty() && !drafts->update_from_target_offered(), "a draft not on GitHub has no pull request to update");

	// The pull request is opened into this worktree: the draft is associated.
	drafts->associate_for_look(7U);
	tests::wait_for_state(
		[&] {
			settle(lanes);
			return page->projection().Draft && core::draft_associated_only(*page->projection().Draft) && window->author_update().Target == "main" && window->author_update().Enabled;
		},
		"AC1: Author offers Update from target, ready to start",
		[&] {
			const auto& offer   = window->author_update();
			const auto& changes = drafts->change_runs().projection();
			std::cout << "DIAG target=" << offer.Target << " enabled=" << offer.Enabled << " why=" << offer.Why.toStdString() << " active=" << changes.Active
					  << " branch=" << page->projection().Draft->Target.Target.Branch << '\n';
		});
	expect(drafts->update_from_target_offered(), "Status's shortcut is offered where Author's update is");

	if (history) {
		window->choose_modality(qt::review_modality::review, core::workbench_modality_entry::choose);
		settle(lanes);
		window->tray_tabs()->setCurrentIndex(1);
		auto* const tour = window->tour_editor();
		tour->set_agent_readiness(qt::agent_setup_readiness::ready);
		tour->open_side_chat(core::tour_thread{ });
		settle(lanes);
		if (!tour->side_chat()->isVisible()) {
			window->open_tour_tab();
			tour->open_side_chat(core::tour_thread{ });
			settle(lanes);
		}
		if (grant || changeLook) {
			auto* const chat = tour->side_chat();
			auto* const ask  = chat->ask_change_button();
			chat->composer()->setPlainText(QStringLiteral("Add a brief search guide and a sample query."));
			settle(lanes);
			expect(ask && ask->isVisible() && ask->isEnabled(), "Ask for a change is available on this local draft");
			auto sawQuestion = false;
			auto monitor     = QTimer{ };
			if (grant) {
				QObject::connect(&monitor, &QTimer::timeout, [&] {
					auto* const box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
					if (!box || !box->isVisible()) {
						return;
					}
					monitor.stop();
					expect(box->text().contains(QStringLiteral("Fixture agent")) && box->text().contains(QStringLiteral("engine")) && runs.empty(), "the grant question names the agent and worktree before a run");
					capture(*box, QStringLiteral("history-report-grant"));
					capture(*window, QStringLiteral("history-grant"));
					sawQuestion = true;
					std::cout << "ATTENDED_HISTORY_grant" << std::endl;
					if (!look) {
						box->button(QMessageBox::No)->click();
					}
				});
				monitor.start(30);
			}
			ask->click();
			settle(lanes);
			if (grant) {
				expect(sawQuestion && (look || runs.empty()), "declining starts nothing");
			} else {
				tests::wait_for_state([&] {settle(lanes);return drafts->change_runs().projection().Ended==kind::ask_for_change; }, "the change run ends");
				auto* const card = chat->change_card();
				expect(card && card->isVisible() && runs.size() == 1U && !runs.front().Git, "the run shows its changes without a Git grant");
				auto* const keep   = card->button("search-guide.md", true);
				auto* const revert = card->button("sample-query.txt", false);
				expect(keep && revert && keep->isEnabled() && revert->isEnabled(), "both sample files have decisions");
				capture(*window, QStringLiteral("history-changes"));
				capture(*chat, QStringLiteral("history-report-changes"));
				if (!look) {
					keep->click();
					settle(lanes);
					auto* const remove = card->button("sample-query.txt", false);
					expect(remove && remove->isEnabled(), "the second decision is independent");
					remove->click();
					settle(lanes);
					expect(std::filesystem::exists(worktree / "search-guide.md") && !std::filesystem::exists(worktree / "sample-query.txt"), "Keep preserves one new file and Revert removes the other");
				}
				std::cout << "ATTENDED_HISTORY_changes" << std::endl;
			}
			if (look) {
				auto dispatch = QTimer{ };
				QObject::connect(&dispatch, &QTimer::timeout, [&] { lanes.drain(); });
				dispatch.start(30);
				e2e::let_the_look_quit(*window);
				app.exec();
			}
			window->set_document_tab_dispatch({ });
			window->set_local_draft_observer({ });
			drafts->shutdown();
			settle(lanes);
			return EXIT_SUCCESS;
		}
		auto* const button = tour->side_chat()->findChild<QPushButton*>(QStringLiteral("tourChatBranchHistory"));
		const auto  mode   = QString::fromStdString(std::string{ core::stable_name(*history) });
		expect(button && button->isVisible() && button->isEnabled() && button->menu() && qt::agent_run_control(*button), "History is visible and enabled in the author's conversation");
		auto* const action = button->menu()->findChild<QAction*>(mode);
		expect(action && action->isEnabled(), "the history action is enabled");
		const auto earlier = page->projection().Draft->Candidates;
		action->trigger();
		tests::wait_for_state([&] {
			settle(lanes);
			const auto& result = drafts->change_runs().projection();
			return result.Ended == history || !result.Failure.empty();
		},
							  "the history run ended");
		const auto& report = drafts->change_runs().projection();
		std::cout << "HISTORY runs=" << runs.size() << " confirmations=" << confirmations.size() << " failure=" << report.Failure << " answer=" << report.Answer << '\n';
		for (const auto& line : report.Report) {
			std::cout << line << '\n';
		}
		expect(runs.size() == 1U && runs.front().Git && runs.front().RewriteHistory == core::rewrites_commits(*history) && report.Settled, "the fixture completed the requested history operation");
		expect(core::rewrites_commits(*history) ? (confirmations.size() == 1U && confirmations.front().find("force push") != std::string::npos) : confirmations.empty(), "only rewriting hosted commits needs a force-push warning");
		const auto squash   = *history == kind::squash;
		const auto expected = squash ? "2 commits became 1. Identical content" : "Combined with target changes: README.md";
		const auto lines    = tour->side_chat()->findChildren<QLabel*>(QStringLiteral("localChangeReport"));
		expect(std::ranges::any_of(lines, [&](const auto* aLine) { return aLine->isVisible() && aLine->text().contains(QString::fromUtf8(expected)); }), "the mechanical report is visible");
		auto* const copy = tour->side_chat()->findChild<QPushButton*>(QStringLiteral("localChangeCopyHead"));
		expect(copy && copy->isVisible() && copy->focusPolicy() == Qt::TabFocus && copy->accessibleDescription().toStdString() == core::canonical_hex(head).view(), "a focusable copy control keeps every digit of the previous head");
		for (const auto* line : lines) {
			expect(line->width() <= tour->side_chat()->width() && line->height() >= line->heightForWidth(line->width()), "the report fits the narrow chat");
		}
		expect(page->projection().Draft->Candidates == earlier && page->refresh_button()->isEnabled(), "Refresh is offered and the old candidate is intact");
		capture(*window, QStringLiteral("history-") + mode);
		capture(*tour->side_chat(), QStringLiteral("history-report-") + mode);
		if (look) {
			auto dispatch = QTimer{ };
			QObject::connect(&dispatch, &QTimer::timeout, [&] { lanes.drain(); });
			dispatch.start(30);
			std::cout << "ATTENDED_HISTORY_" << mode.toStdString() << std::endl;
			e2e::let_the_look_quit(*window);
			app.exec();
		} else {
			page->refresh_button()->click();
			settle(lanes);
			const auto& now   = page->projection().Draft->Candidates;
			const auto  after = oid(git->output(worktree, { "rev-parse", "HEAD" }, scratch));
			std::cout << "CANDIDATES before=" << earlier.size() << " after=" << now.size() << " pending=" << page->projection().RefreshOffered << '\n';
			expect(after != head && now.back().Head == after && !page->projection().RefreshOffered, "Refresh records the verified head");
			if (squash) {
				expect(now.size() == earlier.size() && now.back().Ordinal == earlier.back().Ordinal && now.back().Changes == earlier.back().Changes, "identical content preserves the candidate");
			} else {
				expect(now.size() == earlier.size() + 1U && now.back().Base == target && now.back().TargetTip == target, "the merged or rebased candidate uses the new base");
			}
			if (core::rewrites_commits(*history)) {
				drafts->changes().push();
				settle(lanes);
				const auto state = drafts->changes().projection().Push.State;
				std::cout << "PUSH " << core::name(state) << '\n';
				expect(state == core::local_push_state::diverged, "ordinary Push refuses the rewritten branch");
			}
			expect(oid(git->output(hosted, { "rev-parse", "refs/heads/feature/cancel" }, scratch)) == head, "the original hosted head remains");
			std::cout << "ATTENDED_HISTORY_" << mode.toStdString() << std::endl;
		}
		window->set_document_tab_dispatch({ });
		window->set_local_draft_observer({ });
		drafts->shutdown();
		settle(lanes);
		return EXIT_SUCCESS;
	}

	// Status's shortcut, pressed while Overview shows: Author comes forward on
	// Workflow and the update starts there, as an author change run.
	window->choose_modality(qt::review_modality::overview);
	settle(lanes);
	expect(window->current_modality() == qt::review_modality::overview, "Overview shows");
	drafts->update_from_target_shortcut();
	tests::wait_for_state(
		[&] {
			settle(lanes);
			const auto& changes = drafts->change_runs().projection();
			return changes.Ended == core::change_run_kind::update_from_target && changes.Stage == application::local_change_stage::idle;
		},
		"the update ran and its worktree was observed again",
		[&] {
			const auto& changes = drafts->change_runs().projection();
			std::cout << "CHANGE_RUN runs=" << runs.size() << " stage=" << application::name(changes.Stage) << " failure=" << changes.Failure << '\n';
		});
	expect(window->current_modality() == qt::review_modality::author && page->workflow_page()->isVisible(), "AC1: the shortcut brought Author forward, on its Workflow tab");

	// AC1, AC2. One run, in the author's own worktree, a change run with the
	// author's Git, told to fetch and merge and never to push.
	expect(runs.size() == 1U, "exactly one agent run");
	const auto& run = runs.front();
	expect(run.Change && run.Git && std::filesystem::equivalent(run.Folder, worktree) && run.Path == core::agent_run_path::self_review_loop,
		   "AC1: an author change run in the author's worktree, with the author's Git");
	expect(run.Prompt.find(std::string{ core::update_target_line } + "main") != std::string::npos && run.Prompt.find("Pull request: #7") != std::string::npos
			   && run.Prompt.find("Expected head: " + std::string{ core::canonical_hex(head).view() }) != std::string::npos
			   && run.Prompt.find("TEAM_UPDATE_GUIDANCE") != std::string::npos,
		   "the binding and Settings → Prompts' guidance ride with it");
	expect(run.Instructions.find("you must not push") != std::string::npos && run.Instructions.find("Do not push, comment, approve") == std::string::npos
			   && run.Prompt.find("Push only") == std::string::npos && run.Prompt.find("fast-forward push") == std::string::npos,
		   "AC2: the change-run contract alone: it never pushes, and nothing tells it to");

	// AC4. Real Git: the fixture fetched main from the bare repository and
	// merged it; nothing reached GitHub.
	const auto merged = oid(git->output(worktree, { "rev-parse", "HEAD" }, scratch));
	expect(merged != head && git->output(worktree, { "rev-parse", "HEAD^1" }, scratch) == std::string{ core::canonical_hex(head).view() }
			   && git->output(worktree, { "rev-parse", "HEAD^2" }, scratch) == std::string{ core::canonical_hex(target).view() },
		   "AC4: the worktree's branch is a merge of the pull request's head and main as GitHub has it");
	expect(std::filesystem::exists(worktree / "src/engine.cpp"), "the target's file is in the worktree");
	expect(oid(git->output(hosted, { "rev-parse", "refs/heads/feature/cancel" }, scratch)) == head, "AC3: nothing was pushed by the run");
	expect(oid(git->output(hosted, { "rev-parse", "refs/heads/main" }, scratch)) == target, "AC3: nothing was written to the target");
	const auto& ended = drafts->change_runs().projection();
	expect(ended.Answer.find("Merged main") != std::string::npos && ended.Unasked == false, "the agent's own account, and nothing unasked moved");
	expect(std::ranges::none_of(ended.Changes, [](const core::run_change& aChange) { return aChange.Revertible; }), "a merge's files are not offered Revert");
	// Owner, 2026-12-10: "check box is right after you start the merge.
	// Where the push will show up... like github auto-merge option". While
	// the run ran, its Push when the merge finishes stood on the update row,
	// off; left off, the merge waits for the author's Push.
	auto* const workflow = page->workflow();
	expect(during.size() == 1U && during[0].Shown && !during[0].Checked, "AC3: while the update ran, this run's Push when the merge finishes was offered, off");
	tests::wait_for_state(
		[&] {
			settle(lanes);
			const auto& changes = drafts->changes().projection();
			return window->author_update().Outcome.contains(QStringLiteral("Push it below")) && changes.Push.Offered && changes.Running == application::local_changes_operation::none
				&& workflow->findChild<QPushButton*>(QStringLiteral("localDraftWorkflowPush")) != nullptr;
		},
		"AC3: unchecked, the clean merge is offered for Author's Push",
		[&] {
			std::cout << "PUSH state=" << core::name(drafts->changes().projection().Push.State) << " outcome=" << window->author_update().Outcome.toStdString() << '\n';
		});
	expect(workflow->findChild<QCheckBox*>(QStringLiteral("authorUpdatePushWhenDone")) == nullptr, "the choice goes with the run");
	expect(oid(git->output(hosted, { "rev-parse", "refs/heads/feature/cancel" }, scratch)) == head, "AC3: unchecked, nothing is pushed until the author presses Push");
	capture(*window, QStringLiteral("update-from-target-finished-offer"));
	workflow->findChild<QPushButton*>(QStringLiteral("localDraftWorkflowPush"))->click();
	tests::wait_for_state(
		[&] {
			settle(lanes);
			return oid(git->output(hosted, { "rev-parse", "refs/heads/feature/cancel" }, scratch)) == merged
				&& drafts->changes().projection().Running == application::local_changes_operation::none;
		},
		"AC3: Author's Push sends the merge to the pull request's branch");

	// The next update starts from the new head: the draft takes it in.
	const auto ready_again = [&](const std::string_view aWhat) {
		drafts->host().refresh();
		tests::wait_for_state(
			[&] {
				settle(lanes);
				return window->author_update().Enabled && !window->author_update().Running && drafts->changes().projection().Running == application::local_changes_operation::none;
			},
			aWhat,
			[&] { std::cout << "DIAG why=" << window->author_update().Why.toStdString() << '\n'; });
	};
	const auto target_moves = [&](const std::string& aPath) {
		commit(*git, colleague, aPath, "int moved() { return 5; }\n", "main moves");
		(*git)(colleague, { "push", "--quiet", "origin", "main" });
		return oid(git->output(colleague, { "rev-parse", "HEAD" }, scratch));
	};

	// AC3, checked while it runs: this run's clean merge is pushed when it
	// finishes, through the same Push (fast-forward, never forced).
	const auto target2 = target_moves("src/second.cpp");
	ready_again("the second update may start");
	checkDuring = true;
	workflow->findChild<QPushButton*>(QStringLiteral("authorUpdateFromTarget"))->click();
	tests::wait_for_state(
		[&] {
			settle(lanes);
			return window->author_update().Outcome.contains(QStringLiteral("pushed it")) && drafts->changes().projection().Running == application::local_changes_operation::none;
		},
		"AC3: checked, the merge is pushed when it finishes",
		[&] {
			std::cout << "PUSH state=" << core::name(drafts->changes().projection().Push.State) << " outcome=" << window->author_update().Outcome.toStdString() << '\n';
		});
	expect(runs.size() == 2U && during.size() == 2U && during[1].Shown && !during[1].Checked && during[1].CheckedAfter, "a new run's choice starts off; the author turned it on mid-run");
	const auto merged2 = oid(git->output(worktree, { "rev-parse", "HEAD" }, scratch));
	expect(git->output(worktree, { "rev-parse", "HEAD^2" }, scratch) == std::string{ core::canonical_hex(target2).view() }, "AC4: the second merge brought main's new commit");
	expect(oid(git->output(hosted, { "rev-parse", "refs/heads/feature/cancel" }, scratch)) == merged2, "AC3: GitHub's branch is the merge, a fast-forward");
	expect(oid(git->output(hosted, { "rev-parse", "refs/heads/main" }, scratch)) == target2, "AC3: the target is untouched");
	capture(*window, QStringLiteral("update-from-target-finished-pushed"));

	// AC3. Checked, but GitHub's branch moved during the run: nothing is
	// pushed over it, nothing forced, and the row says so.
	const auto target3 = target_moves("src/third.cpp");
	ready_again("the third update may start");
	moveDuring = true;
	workflow->findChild<QPushButton*>(QStringLiteral("authorUpdateFromTarget"))->click();
	tests::wait_for_state(
		[&] {
			settle(lanes);
			return window->author_update().Outcome.contains(QStringLiteral("moved")) && drafts->changes().projection().Running == application::local_changes_operation::none;
		},
		"AC3: checked over a moved branch, the push is refused",
		[&] {
			std::cout << "PUSH state=" << core::name(drafts->changes().projection().Push.State) << " outcome=" << window->author_update().Outcome.toStdString() << '\n';
		});
	expect(runs.size() == 3U && moved.has_value(), "the third run ran, and GitHub's branch moved during it");
	expect(oid(git->output(hosted, { "rev-parse", "refs/heads/feature/cancel" }, scratch)) == *moved, "AC3: GitHub's branch keeps the other commit; nothing was forced");
	expect(oid(git->output(hosted, { "rev-parse", "refs/heads/main" }, scratch)) == target3, "AC3: and the target is untouched");
	expect(git->output(worktree, { "rev-parse", "HEAD^2" }, scratch) == std::string{ core::canonical_hex(target3).view() }, "the merge itself stays in the worktree");
	capture(*window, QStringLiteral("update-from-target-finished-refused"));

	drafts->shutdown();
	settle(lanes);
	std::cout << "update-from-target-desktop-public-path:pass\n";
	return EXIT_SUCCESS;
} catch (const std::exception& aError) {
	std::cerr << "update-from-target-desktop-public-path:fail " << aError.what() << '\n';
	return EXIT_FAILURE;
}
