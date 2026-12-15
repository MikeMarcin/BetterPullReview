#include "../git_contract/windows_system_root.hpp"
#include "../sqlite_contract/scratch_root.hpp"
#include "../support/cut_controls.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "../workspace_contract/workspace_fixture.hpp"
#include "bpr/application/document_tabs_projection.hpp"
#include "bpr/application/manual_executor.hpp"
#include "bpr/qt/agent_run_status.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/tour_agent_panel.hpp"
#include "bpr/qt/tour_side_chat.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "local_draft_desktop.hpp"
#include "local_draft_fixture_remote.hpp"
#include "local_draft_open_diagnostic.hpp"

#include <QApplication>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QProcess>
#include <QPushButton>

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

/// \file
/// \brief [[BPR-2509]]. The owner, 2026-12-04: "From the prepare this tour
/// document tab window when we click draft tour there is currently no
/// feedback. Anything is happening other than something showing up as a one
/// on the conversation badge."
///
/// \details A local draft's Draft Tour, in Author, in the tour's own tab,
/// through the real workbench window and the real local-draft composition on
/// a real Git worktree, with the fixture agent (`bpr_fixture_agent`) as the
/// agent. The agent's lane is the manual executor, so the course looks at
/// the window between the click and the answer. It checks: the click turns
/// Draft Tour into Stop drafting and shows, under it, "Drafting the tour…",
/// the live line naming the agent and Open the conversation, before the agent
/// has run; the answer puts the proposed stop in the tour and says so there;
/// Open the conversation opens the whole tour's chat; a failed draft shows
/// its failure under the control with Try again, which drafts again at once;
/// and Stop says Stopping… until the run ends, then that nothing changed.
/// Each change is announced once.

namespace {
	using namespace bpr;
	using tests::expect;
	using tests::workspace_contract::git_runner;
	using tests::workspace_contract::write_file;

	void settle(application::manual_executor& aLanes)
	{
		for (int round = 0; round < 12; ++round) {
			aLanes.drain();
			QApplication::processEvents();
			QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		}
	}

	/// The window between two gestures, with no lane run: what the click
	/// alone showed.
	void paint_only()
	{
		for (int round = 0; round < 4; ++round) {
			QApplication::processEvents();
		}
	}

	void capture(QWidget& aWidget, const QString& aName)
	{
		const auto directory = qEnvironmentVariable("BPR_LOCAL_DRAFT_RENDER_DIR");
		const auto image     = aWidget.grab().toImage();
		expect(!image.isNull(), "rendered window");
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

	auto make_worktree(const git_runner& aGit, const std::filesystem::path& aRoot) -> std::filesystem::path
	{
		const auto seed    = aRoot / "seed";
		const auto hosted  = aRoot / "hosted.git";
		const auto primary = aRoot / "parser";
		std::filesystem::create_directories(seed);
		aGit(seed, { "init", "--quiet" });
		commit(aGit, seed, "README.md", "parser\n", "initial");
		aGit(aRoot, { "clone", "--quiet", "--bare", seed.string(), hosted.string() });
		aGit(aRoot, { "clone", "--quiet", hosted.string(), primary.string() });
		e2e::set_local_draft_fixture_remote(aGit, primary, hosted, "https://github.com/acme/parser.git");
		aGit(primary, { "checkout", "--quiet", "-b", "feature/tokens" });
		commit(aGit, primary, "src/parser.cpp", "int count()\n{\n\treturn 2;\n}\n", "count tokens");
		return primary;
	}

	/// Runs the fixture agent as Claude Code's one-shot stream JSON on the
	/// run's prompt, and reads its answer.
	auto run_fixture(const QString& aAgent, const application::local_draft_agent_run& aRun) -> application::local_draft_agent_answer
	{
		auto process     = QProcess{ };
		auto environment = QProcessEnvironment::systemEnvironment();
		environment.insert(QStringLiteral("BPR_FIXTURE_AGENT_STEERABLE"), QStringLiteral("0"));
		environment.insert(QStringLiteral("BPR_FIXTURE_AGENT_PAUSE_MS"), QStringLiteral("0"));
		process.setProcessEnvironment(environment);
		process.setWorkingDirectory(QString::fromStdString(aRun.Folder));
		process.start(aAgent, { QStringLiteral("-p"), QStringLiteral("--output-format"), QStringLiteral("stream-json"), QStringLiteral("--append-system-prompt"), QString::fromStdString(aRun.Instructions) });
		auto message = QJsonObject{ { QStringLiteral("type"), QStringLiteral("user") },
									{ QStringLiteral("message"), QJsonObject{ { QStringLiteral("role"), QStringLiteral("user") }, { QStringLiteral("content"), QString::fromStdString(aRun.Prompt) } } } };
		process.write(QJsonDocument{ message }.toJson(QJsonDocument::Compact) + '\n');
		process.closeWriteChannel();
		expect(process.waitForFinished(bpr::tests::scaled_ms(30000)), "the fixture agent finished");
		auto answer = application::local_draft_agent_answer{ };
		for (const auto& line : process.readAllStandardOutput().split('\n')) {
			const auto object = QJsonDocument::fromJson(line).object();
			if (object.value(QStringLiteral("type")).toString() == QStringLiteral("result")) {
				answer.Answered = true;
				answer.Text     = object.value(QStringLiteral("result")).toString().toStdString();
			}
		}
		return answer;
	}

	struct session
	{
		application::manual_executor              Lanes;
		std::unique_ptr<qt::workbench_window>     Window;
		std::unique_ptr<app::local_draft_desktop> Drafts;
		std::vector<std::string>                  Prompts;
		bool                                      FailNext = false;

		session(const std::filesystem::path& aProfile, const std::filesystem::path& aGit, const QString& aChosen, const QString& aAgent)
		{
			Window = std::make_unique<qt::workbench_window>();
			Window->resize(1280, 860);
			Window->show();
			Drafts = std::make_unique<app::local_draft_desktop>(*Window, aProfile, aGit, bpr::tests::git_contract::windows_system_root(), Lanes, Lanes, app::local_draft_syntax{ }, &Lanes);
			Drafts->set_folder_chooser([aChosen] { return aChosen; });
			Drafts->set_agent(
				[this, aAgent](const application::local_draft_agent_run& aRun, const std::stop_token aStop) {
					Prompts.push_back(aRun.Prompt);
					if (aStop.stop_requested()) {
						auto stopped    = application::local_draft_agent_answer{ };
						stopped.Stopped = true;
						return stopped;
					}
					if (std::exchange(FailNext, false)) {
						auto failed    = application::local_draft_agent_answer{ };
						failed.Failure = "The agent did not answer (crashed).";
						return failed;
					}
					return run_fixture(aAgent, aRun);
				},
				&Lanes,
				[] {
					return std::optional{ app::local_draft_desktop::agent_choice{ .Identity          = "fixture-claude",
																				  .Name              = "Fixture agent",
																				  .Profile           = 1U,
																				  .Discussion        = "DISCUSSION-PROMPT",
																				  .DiscussionVersion = "local-discussion-v1" } };
				});
			auto* const tour = Window->tour_editor();
			tour->set_dispatch([this](core::tour_command aCommand) { Drafts->tour_command(aCommand); }, [this](qt::tour_editor_action aAction) { Drafts->tour_action(aAction); });
			tour->set_tour_ask_dispatch([this](const qt::tour_ask& aAsk) { Drafts->tour_ask(aAsk); });
			// As the application composes them for a shown local draft.
			tour->set_tour_session_dispatch([this] { Drafts->tour_draft(); }, [this] { Drafts->tour_stop(); },
											[this](const std::size_t aIndex, const core::tour_proposal_decision aDecision, const QString& aText) { Drafts->tour_decide(aIndex, aDecision, aText); });
			Window->set_document_tab_dispatch([this](const core::document_tab_intent& aIntent) {
				if (std::holds_alternative<core::open_tour_tab_intent>(aIntent)) {
					Window->publish(application::document_tabs_projection{
						.Tabs = { application::document_tab_entry{ .Id = core::document_tab_id{ 1000U }, .State = core::document_tab_view_state::ready, .Active = true, .Tour = true } } });
				}
			});
			Window->set_local_draft_observer([this](const bool aShown) {
				if (aShown) {
					Drafts->present_tour();
				}
			});
			settle(Lanes);
		}

		~session()
		{
			Drafts->shutdown();
			settle(Lanes);
			Window->set_local_draft_observer({ });
			Window->set_document_tab_dispatch({ });
			Window->tour_editor()->set_dispatch({ }, { });
			Window->tour_editor()->set_tour_ask_dispatch({ });
			Window->tour_editor()->set_tour_session_dispatch({ }, { }, { });
		}

		session(const session&)                    = delete;
		auto operator=(const session&) -> session& = delete;
		session(session&&)                         = delete;
		auto operator=(session&&) -> session&      = delete;
	};

	auto shown(const QWidget* aWidget) -> bool { return aWidget != nullptr && aWidget->isVisible(); }
}

auto main(int aArgc, char** aArgv) -> int
try {
	QApplication app{ aArgc, aArgv };
	const auto   git = tests::workspace_contract::git_from(aArgc, aArgv);
	if (!git || aArgc < 5) {
		std::cout << "local-draft-tour-draft-feedback-public-path:skipped (no Git or fixture agent)\n";
		return EXIT_SUCCESS;
	}
	const auto gitExecutable = std::filesystem::canonical(std::filesystem::path{ aArgv[2] });
	const auto agent         = QString::fromStdString(std::filesystem::canonical(std::filesystem::path{ aArgv[4] }).string());
	auto       profileRoot   = tests::sqlite_contract::scratch_root{ "local-draft-tour-draft-profile" };
	auto       scratchRoot   = tests::sqlite_contract::scratch_root{ "local-draft-tour-draft-worktrees" };
	const auto worktree      = make_worktree(*git, std::filesystem::canonical(scratchRoot.path()));
	{
		auto  s      = session{ profileRoot.path(), gitExecutable, QString::fromStdString(worktree.string()), agent };
		auto& window = *s.Window;
		window.home_prepare_button()->click();
		settle(s.Lanes);
		auto* const page = window.local_draft();
		if (page != nullptr && !page->projection().Draft) {
			bpr::tests::end_to_end::print_local_draft_open(page->projection());
		}
		expect(page != nullptr && page->projection().Draft, "a local draft, signed out");
		window.choose_modality(qt::review_modality::author, core::workbench_modality_entry::choose);
		settle(s.Lanes);
		window.open_tour_tab();
		settle(s.Lanes);
		expect(window.tour_tab_shown(), "the tour's own tab is in front");
		auto* const tour = window.tour_editor();
		tour->set_agent_readiness(qt::agent_setup_readiness::ready);
		settle(s.Lanes);
		auto* const draft = tour->tour_agent()->draft_button();
		auto* const row   = tour->draft_progress_row();
		auto* const lead  = row->findChild<QLabel*>(QStringLiteral("tourDraftLead"));
		expect(shown(draft) && draft->isEnabled() && draft->text() == QStringLiteral("Draft Tour"), "Draft Tour is offered in the tour's tab");
		expect(!shown(row) && !shown(tour->draft_failure_notice()), "nothing is said under it before it is pressed");

		// The click alone, before the agent has run: busy, in place.
		draft->click();
		paint_only();
		expect(s.Prompts.empty(), "the agent has not run yet");
		expect(core::draft_tour_running(tour->draft_tour_progress()) && tour->draft_tour_progress().Phase == core::draft_tour_phase::drafting, "the core says it drafts from the click");
		expect(draft->text() == QStringLiteral("Stop drafting") && draft->isEnabled(), "the control turns into Stop drafting at once");
		expect(shown(row) && lead->text() == QStringLiteral("Drafting the tour…"), "the tab says it is drafting, under the control that asked");
		expect(shown(tour->draft_status_line()) && tour->draft_status_line()->live() && tour->draft_status_line()->text().contains(QStringLiteral("Fixture agent")),
			   "the live line names the agent working: " + tour->draft_status_line()->text().toStdString());
		expect(shown(tour->draft_conversation_button()), "Open the conversation is offered while it drafts");
		expect(tour->draft_announcement() == QStringLiteral("Drafting the tour. Stop drafting stops it."), "the start is announced");
		capture(window, QStringLiteral("local-draft-tour-drafting"));

		// The answer: the proposal waits in the tour, and the line says so.
		settle(s.Lanes);
		expect(s.Prompts.size() == 1U && s.Prompts.back().find("Draft the tour: propose stops") != std::string::npos, "the draft went to the fixture agent");
		if (tour->draft_tour_progress().Phase != core::draft_tour_phase::proposed) {
			std::cerr << "PHASE " << core::draft_tour_phase_name(tour->draft_tour_progress().Phase) << " PROPOSED " << tour->draft_tour_progress().Proposed << " FAILURE " << tour->draft_tour_progress().Failure
					  << " ASK " << page->projection().AskFailure << '\n';
		}
		expect(tour->draft_tour_progress().Phase == core::draft_tour_phase::proposed && tour->draft_tour_progress().Proposed == 1U, "the core says one part was proposed");
		expect(draft->text() == QStringLiteral("Draft Tour") && draft->isEnabled(), "Draft Tour is back");
		expect(shown(row) && lead->text().startsWith(QStringLiteral("One proposed part waits in the tour")), "the line says what it proposed: " + lead->text().toStdString());
		expect(tour->tour_proposal() && tour->tour_proposal()->Items.size() == 1U, "the proposed stop waits in the tour");
		expect(tour->draft_announcement() == lead->text(), "the answer is announced");
		capture(window, QStringLiteral("local-draft-tour-proposed"));

		// Open the conversation: the whole tour's chat, where the request is.
		tour->draft_conversation_button()->click();
		settle(s.Lanes);
		expect(tour->side_chat()->current() && tour->side_chat()->current()->Kind == core::tour_thread_kind::tour, "Open the conversation opens the whole tour's chat");

		// A failure says so under the control, with Try again.
		s.FailNext = true;
		draft->click();
		paint_only();
		expect(tour->draft_tour_progress().Phase == core::draft_tour_phase::drafting && draft->text() == QStringLiteral("Stop drafting"), "a second draft runs from its click");
		settle(s.Lanes);
		auto* const failure = tour->draft_failure_notice();
		expect(tour->draft_tour_progress().Phase == core::draft_tour_phase::failed && shown(failure), "the failure shows under the control");
		expect(failure->accessibleDescription().startsWith(QStringLiteral("Draft Tour failed.")) && failure->accessibleDescription().contains(QStringLiteral("crashed")),
			   "it says what failed and why: " + failure->accessibleDescription().toStdString());
		expect(shown(tour->draft_retry_button()) && !shown(row), "Try again is offered and the progress line is gone");
		expect(tour->draft_announcement() == failure->accessibleDescription(), "the failure is announced");
		capture(window, QStringLiteral("local-draft-tour-failed"));
		tour->draft_retry_button()->click();
		paint_only();
		expect(tour->draft_tour_progress().Phase == core::draft_tour_phase::drafting && !shown(failure) && shown(row), "Try again drafts again at once, and the failure goes");
		settle(s.Lanes);
		expect(tour->draft_tour_progress().Phase == core::draft_tour_phase::proposed, "the retried draft proposes");

		// Stop: Stopping… until the run ends, then that nothing changed.
		draft->click();
		paint_only();
		expect(draft->text() == QStringLiteral("Stop drafting"), "drafting again");
		auto* const chatDraft = tour->side_chat()->findChild<QWidget*>(QStringLiteral("tourSideChatDrafting"));
		expect(tour->side_chat()->isVisible() && (chatDraft == nullptr || !chatDraft->isVisible()), "the open chat shows the draft as its own turn, with no second Draft Tour run beside it");
		draft->click();
		paint_only();
		expect(tour->draft_tour_progress().Phase == core::draft_tour_phase::stopping, "the core says it is stopping");
		expect(draft->text() == QStringLiteral("Stopping…") && !draft->isEnabled() && lead->text() == QStringLiteral("Stopping the draft…"), "the control and the line say it is stopping");
		capture(window, QStringLiteral("local-draft-tour-stopping"));
		settle(s.Lanes);
		expect(tour->draft_tour_progress().Phase == core::draft_tour_phase::stopped, "the core says it stopped");
		expect(draft->text() == QStringLiteral("Draft Tour") && draft->isEnabled(), "Draft Tour is back after the stop");
		expect(shown(row) && lead->text() == QStringLiteral("Drafting stopped. Nothing in the tour changed.") && !shown(failure), "the line says it stopped and nothing changed");
	}
	std::cout << "local-draft-tour-draft-feedback-public-path:pass\n";
	return EXIT_SUCCESS;
} catch (const std::exception& aError) {
	std::cerr << "local-draft-tour-draft-feedback-public-path:fail " << aError.what() << '\n';
	return EXIT_FAILURE;
}
