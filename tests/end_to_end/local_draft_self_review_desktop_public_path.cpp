#include "../git_contract/windows_system_root.hpp"
#include "../sqlite_contract/scratch_root.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "../workspace_contract/workspace_fixture.hpp"
#include "bpr/application/document_tabs_projection.hpp"
#include "bpr/application/manual_executor.hpp"
#include "bpr/core/local_draft_publication.hpp"
#include "bpr/core/local_draft_self_review.hpp"
#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/local_finding_cards.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/tour_side_chat.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "local_draft_desktop.hpp"
#include "local_draft_open_diagnostic.hpp"

#include <QApplication>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

/// \file
/// \brief RFC-BPR-0115 ([[BPR-2069]]) through the real workbench window and
/// the real local-draft composition, on a real Git worktree, signed out, with
/// the fixture agent (`bpr_fixture_agent`) answering: Review my change asks a
/// read-only question briefed by the Self-review prompt alone, names that
/// prompt and its version on the author's turn, and its findings come back as
/// cards; Keep local and Keep all local (N) keep them as Local comments of
/// agent origin with Draft all's counting and skipping, and one Undo takes
/// the press back; none of it reaches the public preview. Fix on a Local
/// comment and on a finding card start change runs briefed with them; the
/// candidate captured after the Fix holds it, Check the fix asks the agent
/// about that candidate, shows its answer as the agent's claim and resolves
/// nothing; only the author's Resolve does.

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
		aGit(primary, { "remote", "set-url", "origin", "https://github.com/acme/parser.git" });
		aGit(primary, { "checkout", "--quiet", "-b", "feature/tokens" });
		commit(aGit, primary, "src/parser.cpp", "int count()\n{\n\treturn 2;\n}\n", "count tokens");
		return primary;
	}

	/// Runs the fixture agent as Claude Code's one-shot stream JSON: its answer.
	auto run_fixture(const QString& aAgent, const application::local_draft_agent_run& aRun) -> application::local_draft_agent_answer
	{
		auto process     = QProcess{ };
		auto environment = QProcessEnvironment::systemEnvironment();
		environment.insert(QStringLiteral("BPR_FIXTURE_AGENT_STEERABLE"), QStringLiteral("0"));
		environment.insert(QStringLiteral("BPR_FIXTURE_AGENT_PAUSE_MS"), QStringLiteral("0"));
		process.setProcessEnvironment(environment);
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
		application::manual_executor                    Lanes;
		std::unique_ptr<qt::workbench_window>           Window;
		std::unique_ptr<app::local_draft_desktop>       Drafts;
		std::vector<application::local_draft_agent_run> Runs;
		std::filesystem::path                           Worktree;

		session(const std::filesystem::path& aProfile, const std::filesystem::path& aGit, const std::filesystem::path& aWorktree, const QString& aAgent)
			: Worktree{ aWorktree }
		{
			Window = std::make_unique<qt::workbench_window>();
			Window->resize(1280, 860);
			Window->show();
			Drafts = std::make_unique<app::local_draft_desktop>(*Window, aProfile, aGit, bpr::tests::git_contract::windows_system_root(), Lanes, Lanes, app::local_draft_syntax{ }, &Lanes);
			Drafts->set_folder_chooser([chosen = QString::fromStdString(aWorktree.string())] { return chosen; });
			Drafts->set_agent(
				[this, aAgent](const application::local_draft_agent_run& aRun, const std::stop_token) {
					Runs.push_back(aRun);
					if (aRun.Change) {
						// A change run edits the worktree, as an agent with the grant would.
						write_file(std::filesystem::path{ aRun.Folder } / "src/parser.cpp", "int count(const char* aText)\n{\n\treturn tokens(aText);\n}\n");
						return application::local_draft_agent_answer{ .Answered = true, .Text = "Counted the tokens." };
					}
					return run_fixture(aAgent, aRun);
				},
				&Lanes,
				[] {
					return std::optional{ app::local_draft_desktop::agent_choice{ .Identity          = "fixture-claude",
																				  .Name              = "Fixture agent",
																				  .Profile           = 1U,
																				  .Discussion        = "DISCUSSION-PROMPT",
																				  .DiscussionVersion = "local-discussion-v1",
																				  .SelfReview        = "SELF-REVIEW-PROMPT bpr-findings",
																				  .SelfReviewVersion = "local-self-review-v1",
																				  .SelfReviewBuiltIn = false } };
				});
			Drafts->set_change_questions([](const std::string&) { return true; }, [](const std::string&) { return true; });
			auto* const tour = Window->tour_editor();
			tour->set_dispatch([this](core::tour_command aCommand) { Drafts->tour_command(aCommand); }, [this](qt::tour_editor_action aAction) { Drafts->tour_action(aAction); });
			tour->set_tour_ask_dispatch([this](const qt::tour_ask& aAsk) { Drafts->tour_ask(aAsk); });
			tour->set_tour_session_dispatch([] { }, [this] { Drafts->tour_stop(); }, [](std::size_t, core::tour_proposal_decision, const QString&) { });
			// The window's tab host, as the application composes it: the
			// draft's tour, whose chat this course asks in, has its own tab.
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

		[[nodiscard]] auto chat() const -> qt::tour_side_chat* { return Window->tour_editor()->side_chat(); }
		[[nodiscard]] auto draft() const -> const core::local_draft& { return *Window->local_draft()->projection().Draft; }
		[[nodiscard]] auto cards() const -> qt::local_finding_cards*
		{
			const auto all = chat()->finding_cards();
			return all.empty() ? nullptr : all.back();
		}
		[[nodiscard]] auto agent_notes() const -> std::size_t
		{
			return static_cast<std::size_t>(std::ranges::count(draft().Notes, core::note_origin::agent, &core::local_draft_note::Origin));
		}
	};
}

auto main(int aArgc, char** aArgv) -> int
try {
	QApplication app{ aArgc, aArgv };
	const auto   git = tests::workspace_contract::git_from(aArgc, aArgv);
	if (!git || aArgc < 5) {
		std::cout << "local-draft-self-review-desktop-public-path:skipped (no Git or fixture agent)\n";
		return EXIT_SUCCESS;
	}
	const auto gitExecutable = std::filesystem::canonical(std::filesystem::path{ aArgv[2] });
	const auto agent         = QString::fromStdString(std::filesystem::canonical(std::filesystem::path{ aArgv[4] }).string());
	auto       profileRoot   = tests::sqlite_contract::scratch_root{ "local-draft-self-review-profile" };
	auto       scratchRoot   = tests::sqlite_contract::scratch_root{ "local-draft-self-review-worktrees" };
	const auto worktree      = make_worktree(*git, std::filesystem::canonical(scratchRoot.path()));
	auto       s             = session{ profileRoot.path(), gitExecutable, worktree, agent };
	auto&      window        = *s.Window;
	window.home_prepare_button()->click();
	settle(s.Lanes);
	auto* const page = window.local_draft();
	if (page != nullptr && !page->projection().Draft) {
		bpr::tests::end_to_end::print_local_draft_open(page->projection());
	}
	expect(page != nullptr && page->projection().Draft, "a local draft, signed out");
	window.choose_modality(qt::review_modality::review, core::workbench_modality_entry::choose);
	settle(s.Lanes);
	window.tray_tabs()->setCurrentIndex(1);
	auto* const tour = window.tour_editor();
	tour->set_agent_readiness(qt::agent_setup_readiness::ready);
	tour->open_side_chat(core::tour_thread{ });
	settle(s.Lanes);

	// AC13: Review my change, briefed by the Self-review prompt alone.
	// RFC-BPR-0133. The draft's conversation stands beside its tour's tab.
	if (!s.chat()->isVisible()) {
		window.open_tour_tab();
		tour->open_side_chat(core::tour_thread{ });
		settle(s.Lanes);
	}
	auto* const review = s.chat()->review_button();
	if (review == nullptr || !review->isVisible() || !review->isEnabled()) {
		std::cerr << "REVIEW visible=" << (review != nullptr && review->isVisible()) << " hidden=" << (review != nullptr && review->isHidden()) << " enabled=" << (review != nullptr && review->isEnabled())
				  << " tip=" << (review != nullptr ? review->toolTip().toStdString() : std::string{ }) << " chat=" << s.chat()->isVisible() << '\n';
	}
	expect(review != nullptr && review->isVisible() && review->isEnabled() && review->text() == QStringLiteral("Review my change") && qt::agent_run_control(*review),
		   "AC13: Review my change is offered in the whole-change conversation, with the agent accent");
	review->click();
	settle(s.Lanes);
	expect(s.Runs.size() == 1U && !s.Runs[0].Change && s.Runs[0].Check == application::local_check_mode::none, "AC13: a read-only question, no change run");
	expect(s.Runs[0].Instructions.find("SELF-REVIEW-PROMPT") != std::string::npos && s.Runs[0].Instructions.find("DISCUSSION-PROMPT") == std::string::npos,
		   "AC13: briefed by the Self-review prompt, not the discussion's");
	expect(s.Runs[0].Prompt.find(core::self_review_question) != std::string::npos && s.Runs[0].Prompt.find("### src/parser.cpp") != std::string::npos,
		   "AC13: the question carries the candidate's own files");
	const auto& turns = s.draft().Preparation.Conversations.back().Turns;
	expect(turns.size() == 2U && turns[0].Brief == "Self-review prompt: your own (the built-in is local-self-review-v1)", "AC13: the author's turn names the prompt's source and version");
	expect(s.chat()->findChild<QLabel*>(QStringLiteral("tourSideChatBrief")) != nullptr, "AC13: the run details are shown on the turn");

	// AC05: the findings come back as cards; Keep local, then Keep all local.
	auto* cards = s.cards();
	expect(cards != nullptr && cards->card_count() == 3U, "AC05: three finding cards under the reply");
	expect(cards->keep_all_button()->isVisible() && cards->keep_all_button()->text() == QStringLiteral("Keep all local (3)"), "AC05: Keep all local (3)");
	expect(qt::agent_run_control(*cards->fix_button(0)) && !qt::agent_run_control(*cards->keep_button(0)), "AC01, AC05: Fix starts a run and wears the accent; Keep local does not");
	capture(window, QStringLiteral("self-review-cards"));
	capture(*s.chat(), QStringLiteral("self-review-cards-chat"));
	expect(cards->minimumSizeHint().width() <= s.chat()->width() && cards->width() <= s.chat()->width(), "the finding cards fit the side chat's width: their words wrap rather than widen it");
	cards->keep_button(0)->click();
	settle(s.Lanes);
	expect(s.agent_notes() == 1U && s.draft().Notes.front().Text == "Count the tokens instead of returning a constant." && s.draft().Notes.front().FirstLine == 1U
			   && s.draft().Notes.front().LastLine == 2U,
		   "AC05: Keep local keeps what to change at the finding's file and lines");
	expect(s.Runs.size() == 1U, "AC05: a kept comment starts no run");
	cards = s.cards();
	expect(cards->card_state(0)->text().contains(QStringLiteral("Kept")) && cards->keep_all_button()->text() == QStringLiteral("Keep all local (2)"), "AC05: the card says kept; the count drops");
	cards->keep_all_button()->click();
	settle(s.Lanes);
	cards = s.cards();
	expect(s.agent_notes() == 3U, "AC05: Keep all local keeps the rest");
	expect(cards->keep_all_state()->text() == QStringLiteral("Kept 2 local comments. Skipped 1: 1 already kept."), "AC05: Draft all's counting and skipping");
	expect(std::ranges::all_of(s.draft().Notes, [](const core::local_draft_note& aNote) { return aNote.Origin == core::note_origin::agent && !aNote.Fix; }),
		   "AC05: each carries agent origin and starts no run");
	const auto preview = core::compose_local_publication(s.draft());
	expect(preview.Body.find("Count the tokens") == std::string::npos && preview.Tour.find("Count the tokens") == std::string::npos, "AC05: kept comments stay local");
	expect(cards->undo_button()->isVisible(), "AC05: one Undo");
	cards->undo_button()->click();
	settle(s.Lanes);
	expect(s.agent_notes() == 1U, "AC05: Undo takes back the press, and only it");

	// AC01: Fix on a Local comment starts a change run briefed with it.
	auto* const notes = page->notes();
	expect(notes->count() == 1 && notes->item(0)->text().startsWith(QStringLiteral("src/parser.cpp:1-2: ")) && notes->item(0)->toolTip().contains(QStringLiteral("agent's review")),
		   "AC05: the Local comment shows its lines and agent origin");
	notes->setCurrentRow(0);
	settle(s.Lanes);
#if defined(_WIN32)
	// [[BPR-2588]]. A change run records the worktree through the author's
	// Git first, and the author's Git runs on POSIX only (RFC-BPR-0114;
	// installed_author_git.cpp refuses `unavailable` elsewhere, as [[BPR-2586]]
	// found when Fix was still offered here and always refused). So on Windows
	// no change run is offered: Fix and Check the fix on the Local comment, a
	// finding card's Fix, and Ask for a change… with its grant are absent, and
	// Resolve, the author's own, stays. The rest of the course is POSIX's.
	expect(page->note_fix_button()->isHidden() && page->note_check_button()->isHidden() && !page->note_resolve_button()->isHidden(),
		   "on Windows Fix and Check the fix are absent; Resolve stays");
	expect(s.cards() != nullptr && s.cards()->fix_button(0)->isHidden(), "on Windows a finding card has no Fix");
	expect(s.chat()->ask_change_button()->isHidden(), "on Windows Ask for a change… is absent");
	expect(s.Runs.size() == 1U && !s.draft().Notes.front().Fix, "nothing ran");
	std::cout << "local-draft-self-review-desktop-public-path:skipped (the author's Git runs on POSIX only; no change run is offered there)\n";
	return EXIT_SUCCESS;
#else
	expect(page->note_fix_button()->isEnabled() && !page->note_check_button()->isEnabled() && page->note_resolve_button()->isEnabled(),
		   "AC01, AC06: Fix is available; Check the fix waits for a Fix");
	capture(window, QStringLiteral("self-review-local-comments"));
	page->note_fix_button()->click();
	settle(s.Lanes);
	const auto& changes = s.Drafts->change_runs().projection();
	if (s.Runs.size() != 2U) {
		// [[BPR-2586]]. Says why the change run did not reach the agent.
		std::cout << "CHANGE_RUN runs=" << s.Runs.size() << " active=" << changes.Active << " stage=" << application::name(changes.Stage) << " failure=" << changes.Failure
				  << " grant=" << changes.GrantQuestion << " confirm=" << changes.ConfirmQuestion << '\n';
	}
	expect(s.Runs.size() == 2U && s.Runs[1].Change && s.Runs[1].Prompt.find("Count the tokens instead of returning a constant.") != std::string::npos,
		   "AC01: a change run, briefed with the Local comment");
	auto note = s.draft().Notes.front();
	expect(note.Fix && note.Fix->Runs == 1U && note.Fix->Candidate == 0U, "AC01: the Fix is recorded on the comment, its result not yet captured");
	expect(notes->item(0)->text().contains(QStringLiteral("refresh to capture the fix")), "the comment says so");

	// AC06: the next candidate holds the fix; Check the fix asks about it.
	commit(*git, worktree, "src/parser.cpp", "int count(const char* aText)\n{\n\treturn tokens(aText);\n}\n", "count the tokens");
	s.Drafts->host().refresh();
	settle(s.Lanes);
	note = s.draft().Notes.front();
	expect(core::latest_candidate(s.draft())->Ordinal == 2U && note.Fix->Candidate == 2U, "AC06: candidate 2 holds the fix");
	notes->setCurrentRow(0);
	settle(s.Lanes);
	expect(page->note_check_button()->isEnabled() && qt::agent_run_control(*page->note_check_button()), "AC06: Check the fix is available, with the agent accent");
	page->note_check_button()->click();
	settle(s.Lanes);
	expect(s.Runs.size() == 3U && !s.Runs[2].Change && s.Runs[2].Prompt.find("Check the fix: was this local comment addressed") != std::string::npos
			   && s.Runs[2].Prompt.find("candidate 2 holds the result") != std::string::npos,
		   "AC06: a read-only question on the successor candidate");
	note = s.draft().Notes.front();
	expect(note.Check && note.Check->Candidate == 2U && note.Check->Claim == core::addressed_claim::addressed && !note.Resolved, "AC06: the agent's claim is recorded; nothing is resolved");
	notes->setCurrentRow(0);
	settle(s.Lanes);
	expect(notes->item(0)->text().contains(QStringLiteral("Agent's claim: Addressed (candidate 2)")), "AC06: shown as the agent's claim");
	capture(window, QStringLiteral("self-review-checked"));
	page->note_resolve_button()->click();
	settle(s.Lanes);
	expect(s.draft().Notes.front().Resolved && page->note_resolve_button()->text() == QStringLiteral("Reopen"), "AC06: only the author resolves");

	// AC01: Fix on a finding card starts a change run briefed with the finding.
	window.choose_modality(qt::review_modality::review, core::workbench_modality_entry::choose);
	settle(s.Lanes);
	tour->open_side_chat(core::tour_thread{ });
	settle(s.Lanes);
	cards = s.cards();
	expect(cards != nullptr && cards->fix_button(1)->isEnabled(), "AC01: a finding card's Fix is available");
	cards->fix_button(1)->click();
	settle(s.Lanes);
	expect(s.Runs.size() == 4U && s.Runs[3].Change && s.Runs[3].Prompt.find("The magic number has no name.") != std::string::npos
			   && s.Runs[3].Prompt.find("Name the number, or say where it comes from.") != std::string::npos,
		   "AC01: a change run, briefed with the finding verbatim");
	std::cout << "local-draft-self-review-desktop-public-path:pass\n";
	return EXIT_SUCCESS;
#endif
} catch (const std::exception& aError) {
	std::cerr << "local-draft-self-review-desktop-public-path:fail " << aError.what() << '\n';
	return EXIT_FAILURE;
}
