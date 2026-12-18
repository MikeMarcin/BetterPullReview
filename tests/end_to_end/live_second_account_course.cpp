// [[BPR-0169]], [[BPR-1222]]. The shipped composition, offscreen, on the
// owner's designated live target, reading pull requests a second GitHub
// account (MikeMarcinTest) authored or reviews.
//
// Run by hand on macOS, never as a registered row: it signs in through the
// GitHub CLI account `gh` has active. Only the named publication courses
// write to the disposable target. Tests-on builds cannot publish inline
// replies against live GitHub. Between steps the course writes
// `at-STEP` into its root and waits for `go-STEP`, so an independent client
// can read GitHub's own state at exactly that point.
//
//   --course observer --root DIR --pull N --author LOGIN --path PREFIX
//       Opens MikeMarcin/BPR-Test#N, then adds and removes a repository, an
//       author and a path observer rule in turn through the queue controls.
//   --course reader --root DIR --pull N
//       Opens MikeMarcin/BPR-Test#N and stays a while, asking for nothing.
//   --course tour-import --root DIR --pull N --login LOGIN
//       Load a single published BPR-Test tour into a fresh profile. Record
//       the raw index and ordered stop baselines for an independent check.
//   --course failed-check --root DIR --pull N --login MikeMarcin
//       [[BPR-2081]]. Read the synthetic failed and successful checks on
//       BPR-Test. Stop at the offered question, before starting any agent.
//   --course feedback-response --root DIR --pull N --path WORKTREE
//       --login MikeMarcin --agent FIXTURE --author EXPECTED_BRANCH
//       [[BPR-2575]]. Only through feedback_response_publication_live.py.
//       Posts replies and pushes to the disposable BPR-Test branch.
//   --course address-feedback --root DIR --pull N --path WORKTREE --login LOGIN
//       RFC-BPR-0122. From Overview, opens the author's verified worktree
//       on Feedback without an agent and checks the two review threads and
//       review summary, placement and a private disposition. Read-only.
//   --course epoch --root DIR --pull N
//       Opens MikeMarcin/BPR-Test#N in Review and drags each handle of the
//       Updates line onto the oldest update, saying where the handles are and
//       which updates they can take, and rendering the line into DIR
//       ([[BPR-1553]]). Run it again on the same DIR after a push to see the
//       line of a review this install has seen before.
//   --course parity --root DIR --pull N
//       Opens MikeMarcin/BPR-Test#N in Review on its default comparison and
//       visits every file, writing one JSON line per file into
//       DIR/parity.jsonl: the path, both blob OIDs the comparison read and
//       every removed (left) and added (right) line with its number and text
//       ([[BPR-1560]]). `tests/end_to_end/bpr1560_live_parity.py` compares
//       those lines with GitHub's own Files changed for the same pull request.
//   --course generated --root DIR --pull N
//       Opens MikeMarcin/BPR-Test#N, waits for the head's .gitattributes and
//       writes what Whole PR, each commit filter and Clear all filters list
//       and set aside into DIR/generated.jsonl ([[BPR-1692]]).
//   --course force-push --root DIR --pull N --path FILE
//       RFC-BPR-0089 M3. Opens MikeMarcin/BPR-Test#N, marks FILE read, hides
//       the chain's last commit, then waits at `at-push` while the operator
//       force-pushes a rewrite of it. After `go-push` it refreshes, writes what
//       the chip and the Commits tab offer, chooses the offer and writes the
//       filter after it into DIR/force-push.jsonl.
//   --course filtered-comment --root DIR --pull N --path FILE
//       RFC-BPR-0089 M4. Opens MikeMarcin/BPR-Test#N, hides the chain's last
//       commit, opens FILE and selects lines on both sides, writing where the
//       composition's core places a comment on each and what the editor says
//       before Publish into DIR/filtered-comment.jsonl. It then shows only the
//       last commit and does the same on its left side, and waits at
//       `at-post` while the operator publishes exactly those placements.
//       After `go-post` it refreshes and writes the lines the threads are
//       marked at, on C1's diff with the last commit hidden and on Whole PR.
//   --course whole-pr-comment --root DIR --pull N --path FILE
//       [[BPR-1735]]. Opens MikeMarcin/BPR-Test#N on Whole PR, opens FILE and
//       selects right-side lines 60, 14 and 13 (one-based), writing where the
//       composition's core places a comment on each from GitHub's own diff,
//       and what the editor says before Publish, into
//       DIR/whole-pr-comment.jsonl. It then waits at `at-post` while the
//       operator publishes exactly those placements.
//   --course agent-helpers --root DIR --pull N --path PROGRAM [--author claude|codex]
//       [[BPR-2004]], RFC-BPR-0103 AC07. Opens MikeMarcin/BPR-Test#N, adds the
//       installed agent at PROGRAM (Claude Code unless `--author codex`) as a
//       reviewer adds it, and asks it from the Agent tab to review with three
//       background helpers and end its message without waiting. It writes
//       what the running block showed and how the one turn ended into
//       DIR/agent-helpers.jsonl, with renders. It spends the account of the
//       installed agent; nothing is written to GitHub.
//   --course agent-scratch --root DIR --pull N --path PROGRAM [--author claude|codex]
//       [[BPR-2007]], RFC-BPR-0104 AC01, AC02, AC09. Opens MikeMarcin/BPR-Test#N,
//       adds the installed agent at PROGRAM, and asks it from the Agent tab
//       to write a script in its scratch folder, run it against the workspace
//       and try to write into the workspace. It then turns the scratch folder
//       off from the footer picker's grant item and asks it to write there
//       again. It writes what each turn did, the folder's files and the
//       workspace's `git status` into DIR/agent-scratch.jsonl. It spends the
//       installed agent's account; nothing is written to GitHub.
//   --course agent-review --root DIR --pull N --path PROGRAM [--model M] [--effort E]
//       [[BPR-2219]]. Opens MikeMarcin/BPR-Test#N, adds the installed Claude
//       Code at PROGRAM (Sonnet at medium effort unless named otherwise) and
//       presses Review this pull request in the review bar's Ask. It writes
//       the answer as the Agent tab holds it (DIR/review-answer.md), the
//       opened report's Markdown (DIR/review-report.md), what the card, the
//       report and the finding cards showed (DIR/agent-review.json) and
//       renders of the window and of the whole report page. It spends the
//       installed agent's account; nothing is written to GitHub.
//   --course babysit --root DIR --pull N
//       RFC-BPR-0138 ([[BPR-2554]]). Saves MikeMarcin/BPR-Test, selects #N
//       (which the signed-in account authored) on Home and presses Babysit
//       on its row. After the first read, and after each of the operator's changes
//       (`at-failed`, `at-reviewed`, `at-approved`), it waits for the next
//       babysat read at the host's own cadence and writes the log, when it
//       read and Home's Babysitting line into DIR/babysit.jsonl. Driven by
//       `tests/end_to_end/babysit_live_course.py`, which makes the pull
//       request, fails and passes its required check, reviews it as the test
//       account and closes it. The course itself writes nothing to GitHub.
//   --course babysit-reminder --root DIR --pull N --login MikeMarcin --expected-head SHA
//       [[BPR-2569]]. The operator requests MikeMarcinTest only after
//       the baseline. The sole press is Ask again for that same person.
//       Use the draft from live_session_course.py --reminder.
//
//   --course babysit-acts --root DIR --pull N
//       RFC-BPR-0139 AC11 ([[BPR-2557]]). Saves MikeMarcin/BPR-Test, presses
//       Babysit on #N's Home row, and in Babysitting Options… sets Rerun
//       checks to Checks that did not finish and turns Merge the base in on.
//       Every babysat read after that writes the log and the options into
//       DIR/acts.jsonl, until DIR/stop appears; then Stop Babysitting. Driven
//       by `tests/end_to_end/babysit_acts_live_course.py`. The only writes
//       to GitHub are babysitting's own two acts.
//   --course babysit-update --root DIR --pull N --path FILE[,FILE...] --login LOGIN
//       RFC-BPR-0140 ([[BPR-2560]]). Signs the course's own profile in as
//       LOGIN (one of gh's accounts; gh's active account is not switched).
//       LOGIN has reviewed #N on GitHub already (the script approves). Saves
//       MikeMarcin/BPR-Test, opens #N, follows it (it is neither LOGIN's nor
//       asked of LOGIN), presses Babysit on its Home row (refreshing Home
//       until the row has read the review), opens #N again, accepts each FILE
//       in Review and presses Seen on the commits after that review: my
//       returning point.
//       (A tests-on build composes no live review connection, so its own
//       Approve never reads the pending comments; the fixture course
//       covers the submitted review starting babysitting.) Every babysat
//       read after that writes the update babysitting decided, the row's
//       group, its Seen head and Home's note into DIR/update.jsonl, until
//       DIR/stop appears; then Stop Babysitting. Driven by
//       `tests/end_to_end/babysit_update_live_course.py`. It writes nothing
//       to GitHub.
//
//   Every agent course gets the Agent tab ready as a reviewer does
//   ([[BPR-2089]]): it walks the setup the tab shows (the agent, Keep a clone
//   for me, Check), requires the tab to read idle with Send enabled, and only
//   then types its question and presses Send. A PROGRAM of the build's
//   `fixture-agent/claude` runs the course without spending an agent account.
//   --course tour-update --root DIR --pull N --path FILE
//       [[BPR-2679]]. The second course that writes: on #N the author writes
//       a tour of three stops on FILE (lines 2-3, 5-6 and 8) and publishes
//       it, waits at `at-push` while the operator pushes a commit that moves
//       the first stop's lines, edits the second's and removes the third's,
//       then refreshes, reads the moved notice, keeps stop 2 at its new
//       place, picks new lines for stop 3 under the band, and presses Publish
//       update. Driven by `tests/end_to_end/tour_update_live_course.py app`,
//       which makes the pull request, pushes and reads GitHub's own answer.
//       [[BPR-2680]]. With BPR_LIVE_TOUR_LEFTOVER=discard|submit the course
//       is the leftover one instead: the operator has left the author a
//       pending review on #N, Publish meets it, and the course discards it
//       (answering the question) or submits it through the banner's buttons
//       and ends once the same publication reads Published. Driven by
//       `tests/end_to_end/tour_leftover_live_course.py`.
//   --course live-session --root DIR --pull N --path FILE --second FILE
//            --first-stop L --second-stop L --reads A,B,C [--approve M] [--agent PROGRAM]
//            [--tour-case navigation|maintenance] for two file anchors without a push.
//       RFC-BPR-0099 AC08, RFC-BPR-0105 AC08. The one course that writes:
//       a session over the --reads pull requests (agent and tour use), a
//       two-stop tour written and published on #N, then Approve on #M. The
//       composition publishes only to MikeMarcin/BPR-Test and only through
//       the window's own Publish and Approve. Driven by
//       `tests/end_to_end/live_session_course.py`, which makes and closes
//       the disposable pull requests and checks GitHub's answer with `gh`.
#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../support/wait_for_state.hpp"
#include "bpr/app/github_application.hpp"
#include "bpr/app/profile_desktop.hpp"
#include "bpr/application/babysitting_host.hpp"
#include "bpr/core/agent_entry.hpp"
#include "bpr/core/git_objects.hpp"
#include "bpr/core/review_tour_update.hpp"
#include "bpr/core/tour_head_update.hpp"
#include "bpr/core/tour_publication_head.hpp"
#include "bpr/core/tour_stop_acceptance.hpp"
#include "bpr/qt/agent_footer.hpp"
#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/agent_report_view.hpp"
#include "bpr/qt/agent_run_settings_picker.hpp"
#include "bpr/qt/agent_run_status.hpp"
#include "bpr/qt/agent_setup_settings.hpp"
#include "bpr/qt/agent_setup_view.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/ask_menu.hpp"
#include "bpr/qt/commit_filter_view.hpp"
#include "bpr/qt/destructive_question.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/drawer_parts.hpp"
#include "bpr/qt/epoch_comparison_control.hpp"
#include "bpr/qt/epoch_line.hpp"
#include "bpr/qt/files_tree.hpp"
#include "bpr/qt/generated_files_view.hpp"
#include "bpr/qt/home_babysitting_section.hpp"
#include "bpr/qt/home_list.hpp"
#include "bpr/qt/markdown_body_view.hpp"
#include "bpr/qt/overview_status_drawer.hpp"
#include "bpr/qt/overview_tour_summary.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"
#include "bpr/qt/review_landing_model.hpp"
#include "bpr/qt/review_submission_editor.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/server_card.hpp"
#include "bpr/qt/settings_window.hpp"
#include "bpr/qt/tour_line_pick_band.hpp"
#include "bpr/qt/tour_publication_surfaces.hpp"
#include "bpr/qt/workbench_drawer.hpp"
#include "bpr/qt/workbench_window.hpp"

#include "bpr/core/diff_compute.hpp"
#include "bpr/core/review_queue.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/local_draft_workflow_area.hpp"
#include "bpr/qt/tour_publication_surfaces.hpp"
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QCoreApplication>
#include <QItemSelection>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>

#include "account_setup_course.hpp"
#include <QAbstractButton>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QStatusBar>
#include <QTabBar>
#include <QTextBlock>
#include <QThread>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QWindow>
#include <algorithm>
#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
	using namespace bpr;

	[[noreturn]] void fail(const std::string& aMessage)
	{
		throw std::runtime_error{ aMessage };
	}

	void say(const std::string& aLine)
	{
		std::cout << aLine << '\n'
				  << std::flush;
	}

	auto wait_for(const std::function<bool()>& aDone, const std::string& aWhat, std::chrono::seconds aBudget = std::chrono::seconds{ 180 }) -> bool
	{
		const auto deadline = std::chrono::steady_clock::now() + aBudget;
		while (std::chrono::steady_clock::now() < deadline) {
			QCoreApplication::processEvents(QEventLoop::AllEvents, 50);
			if (aDone()) {
				return true;
			}
			QThread::msleep(20);
		}
		say("timeout:" + aWhat);
		return false;
	}

	void require(const std::function<bool()>& aDone, const std::string& aWhat, std::chrono::seconds aBudget = std::chrono::seconds{ 180 })
	{
		if (!wait_for(aDone, aWhat, aBudget)) {
			fail("timed out waiting for " + aWhat);
		}
	}

	/// Writes `at-STEP` with its facts and waits, events still running, until
	/// the operator's second client has read GitHub and created `go-STEP`.
	void checkpoint(const std::filesystem::path& aRoot, const std::string& aStep, const std::string& aFacts)
	{
		{
			std::ofstream out{ aRoot / ("at-" + aStep) };
			out << aFacts << '\n';
		}
		say("checkpoint:" + aStep + " " + aFacts);
		require([&] { return std::filesystem::exists(aRoot / ("go-" + aStep)); }, "go-" + aStep, std::chrono::seconds{ 1800 });
	}

	auto text(const QString& aText) -> std::string { return aText.toStdString(); }

	struct options
	{
		std::string           Course;
		std::filesystem::path Root;
		int                   Pull = 0;
		std::string           Author;
		std::string           Path;
		// live-session only.
		std::string      Second;
		std::string      Agent;
		std::string      Model  = "sonnet";
		std::string      Effort = "medium";
		std::vector<int> Reads;
		bool             Navigation        = false;
		bool             Maintenance       = false;
		bool             ConversationStops = false;
		int              Approve           = 0;
		std::uint32_t    FirstStop         = 0U;
		std::uint32_t    SecondStop        = 0U;
		/// The gh account the course's own profile connects; empty: the
		/// one the setup chooses (gh's active account).
		std::string Login;
		std::string ExpectedHead;
	};

	auto parse(const QStringList& aArguments) -> options
	{
		options result;
		for (qsizetype i = 1; i + 1 < aArguments.size(); i += 2) {
			const auto& key   = aArguments[i];
			const auto  value = aArguments[i + 1].toStdString();
			if (key == "--course") {
				result.Course = value;
			} else if (key == "--root") {
				result.Root = value;
			} else if (key == "--pull") {
				result.Pull = std::stoi(value);
			} else if (key == "--author") {
				result.Author = value;
			} else if (key == "--path") {
				result.Path = value;
			} else if (key == "--expected-head") {
				result.ExpectedHead = value;
			} else if (key == "--login") {
				result.Login = value;
			} else if (key == "--second") {
				result.Second = value;
			} else if (key == "--agent") {
				result.Agent = value;
			} else if (key == "--model") {
				result.Model = value;
			} else if (key == "--effort") {
				result.Effort = value;
			} else if (key == "--approve") {
				result.Approve = std::stoi(value);
			} else if (key == "--first-stop") {
				result.FirstStop = static_cast<std::uint32_t>(std::stoul(value));
			} else if (key == "--second-stop") {
				result.SecondStop = static_cast<std::uint32_t>(std::stoul(value));
			} else if (key == "--tour-case" && (value == "navigation" || value == "maintenance" || value == "off-hunk-comments")) {
				result.Maintenance       = value == "maintenance";
				result.ConversationStops = value == "off-hunk-comments";
				result.Navigation        = true;
			} else if (key == "--reads") {
				for (const auto& number : aArguments[i + 1].split(QLatin1Char(','), Qt::SkipEmptyParts)) {
					result.Reads.push_back(number.toInt());
				}
			} else {
				fail("unknown argument " + key.toStdString());
			}
		}
		if (result.Navigation && (result.Course != "live-session" || result.Approve != 0 || !result.Agent.empty())) {
			fail("the navigation course cannot approve a pull request or ask an agent");
		}
		if ((result.Course != "observer" && result.Course != "reader" && result.Course != "tour-import" && result.Course != "epoch" && result.Course != "parity" && result.Course != "commit-filter"
			 && result.Course != "generated" && result.Course != "force-push" && result.Course != "filtered-comment" && result.Course != "whole-pr-comment" && result.Course != "agent-helpers" && result.Course != "agent-scratch" && result.Course != "agent-review" && result.Course != "live-session" && result.Course != "tour-update" && result.Course != "live-draft" && result.Course != "live-draft-push" && result.Course != "babysit" && result.Course != "babysit-acts" && result.Course != "babysit-reminder" && result.Course != "babysit-update" && result.Course != "feedback-response" && result.Course != "address-feedback" && result.Course != "failed-check")
			|| result.Root.empty() || result.Pull <= 0
			|| (result.Course == "observer" && (result.Author.empty() || result.Path.empty()))
			|| (result.Course == "tour-import" && (result.Login != "MikeMarcin" && result.Login != "MikeMarcinTest"))
			|| (result.Course == "babysit-reminder" && (result.Login != "MikeMarcin" || result.ExpectedHead.size() != 40U || !result.Agent.empty() || std::filesystem::exists(result.Root / "data")))
			|| (result.Course == "failed-check" && (result.Login != "MikeMarcin" || !result.Agent.empty()))
			|| (result.Course == "feedback-response" && (result.Path.empty() || result.Login != "MikeMarcin" || !result.Author.starts_with("bpr-three-presses/") || std::filesystem::canonical(result.Agent).filename() != "bpr_fixture_agent" || std::filesystem::exists(result.Root / "data")))
			|| (result.Course == "address-feedback" && (result.Path.empty() || result.Login != "MikeMarcin"))
			|| ((result.Course == "force-push" || result.Course == "filtered-comment" || result.Course == "whole-pr-comment" || result.Course == "agent-helpers" || result.Course == "agent-scratch" || result.Course == "agent-review") && result.Path.empty())
			|| (result.Course == "live-session" && (result.Path.empty() || result.Second.empty() || result.Reads.empty())) || ((result.Course == "live-draft-push" || result.Course == "babysit-update" || result.Course == "tour-update") && result.Path.empty())) {
			fail("usage: --course observer|reader|failed-check|tour-import|epoch|parity|commit-filter|generated|force-push|filtered-comment|whole-pr-comment --root DIR --pull N [--author LOGIN --path PREFIX]");
		}
		return result;
	}

	/// Signs in the way a person does from Home: the account setup's GitHub
	/// CLI way, connecting the account gh has active, which the setup chooses
	/// first (RFC-BPR-0032 amendment r1). Returns the login the card shows.
	auto sign_in(qt::workbench_window& aWindow, const std::string& aLogin) -> std::string
	{
		auto driver = e2e::account_setup_driver{ aWindow, e2e::account_setup_driver::plan{ .Login = aLogin } };
		driver.begin();
		// The driver presses Connect on the tick that first shows the accounts
		// and Start reviewing once connected, so the account step can pass
		// between two polls here and the setup be back at idle, signed in. Wait
		// for the outcome; stop early only on an account step that refuses.
		const auto connected = [&] { return aWindow.github_status_text() == "GitHub account connected." && !aWindow.account_setup()->isVisible(); };
		const auto refused   = [&] {
			const auto& state = aWindow.account_setup()->projection().State;
			return state.Phase == core::account_setup_phase::choosing_account && state.Problem != core::account_setup_problem::none
				&& state.Problem != core::account_setup_problem::connection_failed;
		};
		const auto settled = wait_for([&] { return connected() || refused(); }, "GitHub CLI sign-in", std::chrono::seconds{ 180 });
		for (const auto& account : driver.offered()) {
			say("cli-account:" + account.Login + (account.ActiveInGh ? " (active in gh)" : ""));
		}
		if (!settled || !connected()) {
			const auto& state = aWindow.account_setup()->projection().State;
			fail("GitHub CLI sign-in stopped at " + std::string{ core::stable_name(state.Phase) } + " (problem " + std::string{ core::stable_name(state.Problem) } + ", status \"" + aWindow.github_status_text()
				 + "\", connects " + std::to_string(driver.connects()) + ")");
		}
		say("setup-connects:" + std::to_string(driver.connects()));
		std::string login;
		for (auto* card : aWindow.server_cards()) {
			if (card->hostname() == "github.com" && card->signed_in()) {
				login = text(card->login_label()->text());
				say("signed-in-card:" + login + " kind=" + text(card->kind_label()->text()));
			}
		}
		return login;
	}

	void open_pull(qt::workbench_window& aWindow, int aPull)
	{
		aWindow.home_open_bar()->setText(QStringLiteral("MikeMarcin/BPR-Test#%1").arg(aPull));
		say("open-enabled:" + std::string{ aWindow.home_open_action()->isEnabled() ? "yes" : "no" });
		aWindow.home_open_action()->trigger();
	}

	void dump(qt::workbench_window& aWindow)
	{
		say("dump:status=" + aWindow.github_status_text());
		say("dump:statusbar=" + text(aWindow.statusBar()->currentMessage()));
		auto* const editor = aWindow.review_submission_editor_view();
		say("dump:editor-status=" + text(editor->status_label()->text()) + " draft=" + (editor->shown_draft() ? "yes" : "no"));
		say("dump:home=" + text(aWindow.home_open_bar()->text()));
	}

	/// [[BPR-2089]]. As a reviewer gets the Agent tab ready to ask: the
	/// setup, where the tab shows it (the agent, the repository, Check it
	/// works), then the conversation. A fresh profile's tab shows the setup
	/// (`setting_up`) and a question sent then waits for the setup rather
	/// than starting a turn, so a course that sends must finish the setup
	/// first. The tab is then idle: no fallback wait, no send while it is not.
	void ready_to_ask(const options& aOptions, qt::workbench_window& aWindow, const QVariant& aProfile, const QString& aAgent, const std::string& aTag)
	{
		auto* const panel = aWindow.agent_panel();
		auto* const tab   = aWindow.agent_tab();
		aWindow.open_agent_question();
		wait_for([&] { return tab->setup_readiness() != qt::agent_setup_readiness::checking; }, "the agent setup looks for agents", std::chrono::seconds{ 120 });
		say(aTag + ":readiness=" + std::to_string(static_cast<int>(tab->setup_readiness())) + " state=" + std::to_string(static_cast<int>(tab->state())));
		if (tab->setup_readiness() != qt::agent_setup_readiness::ready) {
			aWindow.open_agent_setup();
			auto* const setup  = aWindow.agent_setup();
			const auto  button = [setup](const char* aName) {
				auto* const found = setup->findChild<QAbstractButton*>(QString::fromLatin1(aName));
				return found != nullptr && found->isVisible() && found->isEnabled() ? found : nullptr;
			};
			// The repository step's card: BetterPullReview's own clone where
			// it is offered (callers and history, as a linked clone gives),
			// else this pull request only.
			const auto card = [setup](const char* aName) {
				auto* const box   = setup->findChild<QWidget*>(QString::fromLatin1(aName));
				auto* const radio = box != nullptr ? box->findChild<QRadioButton*>() : nullptr;
				return radio != nullptr && radio->isVisible() && radio->isEnabled() && !radio->isChecked() ? box : nullptr;
			};
			// A card is chosen as the keyboard chooses it: Space on the card.
			const auto choose = [](QWidget& aCard) {
				QKeyEvent press{ QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier };
				QApplication::sendEvent(&aCard, &press);
			};
			auto       said       = QString{ };
			auto       checked    = std::chrono::steady_clock::time_point{ };
			auto       kept       = false;
			auto       triedAgent = qsizetype{ 0 };
			const auto walked     = wait_for(
				[&] {
					if (tab->setup_readiness() == qt::agent_setup_readiness::ready) {
						return true;
					}
					if (const auto step = setup->step_text(); step != said) {
						said = step;
						say(aTag + ":setup-step=" + text(step));
					}
					const auto now = std::chrono::steady_clock::now();
					if (auto* const check = button("agentSetupCheck"); check != nullptr && now - checked > std::chrono::seconds{ 240 }) {
						checked = now;
						say(aTag + ":pressed " + text(check->text()));
						check->click();
					} else if (auto* const next = button("agentSetupContinue"); next != nullptr && next->text().contains(aAgent)) {
						say(aTag + ":pressed " + text(next->text()));
						next->click();
					} else if (auto* const keep = button("agentSetupKeepClone"); keep != nullptr && !kept) {
						kept = true;
						say(aTag + ":pressed " + text(keep->text()));
						keep->click();
					} else if (auto* const only = button("agentSetupPullRequestOnly"); only != nullptr) {
						say(aTag + ":pressed " + text(only->text()));
						only->click();
					} else if (auto* const clone = card("agentSetupKeepCard"); clone != nullptr && !kept) {
						say(aTag + ":chose Keep a clone for me");
						choose(*clone);
					} else if (auto* const sparse = card("agentSetupPullRequestOnlyCard"); sparse != nullptr && setup->findChild<QWidget*>(QStringLiteral("agentSetupKeepCard")) == nullptr) {
						say(aTag + ":chose This pull request only");
						choose(*sparse);
					} else if (triedAgent == 0) {
						// The agent step: the added agent's row.
						for (auto* const row : setup->findChildren<QWidget*>(QStringLiteral("agentSetupAgentRow"))) {
							if (row->isVisible() && row->accessibleName().contains(aAgent)) {
								triedAgent = 1;
								say(aTag + ":chose " + text(row->accessibleName()));
								choose(*row);
								break;
							}
						}
					}
					return false;
				},
				"the agent setup finishes", std::chrono::seconds{ 420 });
			if (!walked) {
				for (auto* const each : setup->findChildren<QAbstractButton*>()) {
					if (each->isVisible()) {
						say(aTag + ":setup-control " + text(each->objectName()) + " \"" + text(each->text()) + "\" enabled=" + (each->isEnabled() ? "yes" : "no") + " checked=" + (each->isChecked() ? "yes" : "no"));
					}
				}
				aWindow.grab().save(QString::fromStdString((aOptions.Root / "agent-setup-stalled.png").string()));
				fail("the agent setup did not finish at step \"" + text(setup->step_text()) + "\"");
			}
			aWindow.open_agent_question();
			if (const auto index = panel->profile_selector()->findData(aProfile); index >= 0) {
				panel->profile_selector()->setCurrentIndex(index);
			}
		}
		auto       states = std::string{ };
		const auto idle   = wait_for(
			[&] {
				if (const auto state = std::to_string(static_cast<int>(tab->state())) + "/" + std::to_string(static_cast<int>(tab->setup_readiness())) + (tab->ask_button()->isEnabled() ? "/ask" : "/no-ask");
					!states.ends_with(state)) {
					states += (states.empty() ? "" : "|") + state;
				}
				return tab->state() == qt::agent_tab_state::idle;
			},
			"the Agent tab is ready to ask", std::chrono::seconds{ 30 });
		say(aTag + ":tab-states-before-send=" + states + " agent=" + text(panel->profile_selector()->currentText()));
		if (!idle) {
			fail("the Agent tab never read idle before the first question (state/readiness " + states + ", setup step \"" + text(aWindow.agent_setup()->step_text()) + "\")");
		}
	}

	/// [[BPR-2089]]. A question as a reviewer asks one: typed into the
	/// Agent tab's field and sent with its Send. (`send_prompt` presses an
	/// offered prompt by its key or label; other words it does not send.)
	void ask_typed(qt::agent_tab_view& aTab, const QString& aQuestion)
	{
		require([&] { return aTab.ask_button()->isEnabled(); }, "the Agent tab's Send", std::chrono::seconds{ 30 });
		aTab.question_editor()->setPlainText(aQuestion);
		aTab.ask_button()->click();
	}

	/// Opens the pull request and its published tour as a reader would, and
	/// leaves them open for a while; nothing here asks for a write.
	/// RFC-BPR-0138 ([[BPR-2554]]). Babysits a pull request of mine and
	/// reports what each change the operator makes was decided as. It runs
	/// on the window's own babysitting, at the host's own cadence: a cycle is
	/// waited for, never forced.
	void babysit_course(const options& aOptions, qt::workbench_window& aWindow)
	{
		// Home lists the pull request as a person's would: BPR-Test saved
		// from Settings, then the row selected on Home.
		aWindow.open_repository_addition();
		require([&] { return aWindow.repository_addition_draft()->isVisible() && aWindow.saved_repository_name()->isEnabled(); }, "Settings opens the new-repository card", std::chrono::seconds{ 60 });
		aWindow.saved_repository_name()->setText(QStringLiteral("MikeMarcin/BPR-Test"));
		auto* const add = aWindow.repository_addition_draft()->findChild<QPushButton*>(QStringLiteral("repositoryAdditionAdd"));
		require([&] { return add != nullptr && add->isEnabled(); }, "Add is offered", std::chrono::seconds{ 30 });
		add->click();
		aWindow.settings()->hide();
		aWindow.choose_home(true);
		const auto selectRow = [&] {
			for (const auto group : { qt::home_group::needs_you, qt::home_group::my_pull_requests, qt::home_group::waiting_on_others, qt::home_group::following }) {
				auto* const view = aWindow.home_list()->state_view(group);
				for (auto row = 0; view != nullptr && row < view->model()->rowCount(); ++row) {
					const auto index = view->model()->index(row, 0);
					if (index.data(qt::home_row_role::identity).toString().endsWith(QStringLiteral("#%1").arg(aOptions.Pull))) {
						view->setFocus();
						view->setCurrentIndex(index);
						QCoreApplication::processEvents();
						return true;
					}
				}
			}
			return false;
		};
		require(selectRow, "the pull request's row on Home", std::chrono::seconds{ 240 });
		auto* const babysit = aWindow.home_babysit_action();
		require([&] { selectRow(); return babysit->isVisible() && babysit->isEnabled() && babysit->text() == QStringLiteral("Babysit"); }, "Babysit is offered on my pull request", std::chrono::seconds{ 60 });
		const auto quote = [](const std::string& aText) {
			auto out = std::string{ };
			for (const auto character : aText) {
				if (character == '"' || character == '\\') {
					out += '\\';
				}
				out += character == '\n' || character == '\t' ? ' ' : character;
			}
			return "\"" + out + "\"";
		};
		const auto kind = [](const core::babysat_log_kind aKind) -> std::string {
			switch (aKind) {
			case core::babysat_log_kind::lifecycle: return "lifecycle";
			case core::babysat_log_kind::quiet:     return "quiet";
			case core::babysat_log_kind::raise:     return "raise";
			case core::babysat_log_kind::withdrawn: return "withdrawn";
			}
			return "unknown";
		};
		const auto mine = [&]() -> const core::babysat_pull_request* {
			const auto& pulls = aWindow.babysitting().State.PullRequests;
			const auto  found = std::ranges::find_if(pulls, [&](const core::babysat_pull_request& aPull) { return aPull.Ref.Number == aOptions.Pull; });
			return found != pulls.end() ? &*found : nullptr;
		};
		const auto readAt = [&]() -> std::int64_t {
			const auto* const pull = mine();
			return pull != nullptr && pull->Memory.LastReadAt ? *pull->Memory.LastReadAt : 0;
		};
		auto out    = std::ofstream{ aOptions.Root / "babysit.jsonl" };
		auto reads  = 0;
		auto report = [&](const std::string& aStep, std::int64_t aSince) {
			const auto* const pull = mine();
			auto              line = "{\"step\":" + quote(aStep) + ",\"reads\":" + std::to_string(reads) + ",\"read_at\":" + std::to_string(readAt()) + ",\"since_previous_read\":" + std::to_string(aSince)
				+ ",\"babysat\":" + (pull != nullptr && !pull->EndedAt ? "true" : "false");
			if (pull != nullptr) {
				auto raised = 0;
				line += ",\"title\":" + quote(pull->Title) + ",\"log\":[";
				for (std::size_t i = 0; i < pull->Log.size(); ++i) {
					raised += pull->Log[i].Kind == core::babysat_log_kind::raise ? 1 : 0;
					line += std::string{ i == 0 ? "" : "," } + "{\"kind\":" + quote(kind(pull->Log[i].Kind)) + ",\"text\":" + quote(pull->Log[i].Text) + "}";
				}
				line += "],\"raised\":" + std::to_string(raised);
				if (!pull->Log.empty() && pull->Log.back().Kind == core::babysat_log_kind::raise) {
					line += ",\"notification_title\":" + quote(application::babysat_notification_title(pull->Ref, pull->Title));
				}
			}
			if (auto* const section = aWindow.babysitting_section(); section != nullptr) {
				for (const auto& shown : section->lines()) {
					if (shown.Ref.Number == aOptions.Pull) {
						line += ",\"section\":{\"move\":" + quote(text(shown.Move)) + ",\"latest\":" + quote(text(shown.Latest)) + ",\"unseen\":" + (shown.Unseen ? "true" : "false") + ",\"raised\":" + (shown.Raised ? "true" : "false") + "}";
					}
				}
			}
			line += "}";
			out << line << '\n'
				<< std::flush;
			say("babysit:" + line);
			return line;
		};
		// The next read at the host's own cadence: 60 seconds while a check
		// runs, 300 otherwise.
		const auto cycle = [&] {
			const auto before = readAt();
			require([&] { return readAt() > before; }, "the next babysat read", std::chrono::seconds{ 420 });
			++reads;
			return readAt() - before;
		};
		babysit->trigger();
		require([&] { return readAt() != 0; }, "Babysit reads at once", std::chrono::seconds{ 120 });
		++reads;
		checkpoint(aOptions.Root, "failed", report("babysat", 0));
		auto since = cycle();
		checkpoint(aOptions.Root, "reviewed", report("failed", since));
		since = cycle();
		checkpoint(aOptions.Root, "approved", report("reviewed", since));
		since = cycle();
		report("approved", since);
		selectRow();
		require([&] { return babysit->text() == QStringLiteral("Stop Babysitting"); }, "the row offers Stop Babysitting", std::chrono::seconds{ 30 });
		babysit->trigger();
		require([&] { const auto* const pull = mine(); return pull == nullptr || pull->EndedAt.has_value(); }, "Stop Babysitting ends it", std::chrono::seconds{ 30 });
		report("stopped", 0);
	}

	/// RFC-BPR-0139 AC11 ([[BPR-2557]]). Babysits a pull request of mine with
	/// both acts turned on as a person turns them on, and reports every read
	/// until the operator says stop. It forces no cycle and sends nothing
	/// itself.
	void babysit_acts_course(const options& aOptions, app::github_application& aApp, qt::workbench_window& aWindow)
	{
		aWindow.open_repository_addition();
		require([&] { return aWindow.repository_addition_draft()->isVisible() && aWindow.saved_repository_name()->isEnabled(); }, "Settings opens the new-repository card", std::chrono::seconds{ 60 });
		aWindow.saved_repository_name()->setText(QStringLiteral("MikeMarcin/BPR-Test"));
		auto* const add = aWindow.repository_addition_draft()->findChild<QPushButton*>(QStringLiteral("repositoryAdditionAdd"));
		require([&] { return add != nullptr && add->isEnabled(); }, "Add is offered", std::chrono::seconds{ 30 });
		add->click();
		aWindow.settings()->hide();
		aWindow.choose_home(true);
		const auto selectRow = [&] {
			for (const auto group : { qt::home_group::needs_you, qt::home_group::my_pull_requests, qt::home_group::waiting_on_others, qt::home_group::following }) {
				auto* const view = aWindow.home_list()->state_view(group);
				for (auto row = 0; view != nullptr && row < view->model()->rowCount(); ++row) {
					const auto index = view->model()->index(row, 0);
					if (index.data(qt::home_row_role::identity).toString().endsWith(QStringLiteral("#%1").arg(aOptions.Pull))) {
						view->setFocus();
						view->setCurrentIndex(index);
						QCoreApplication::processEvents();
						return true;
					}
				}
			}
			return false;
		};
		require(selectRow, "the pull request's row on Home", std::chrono::seconds{ 240 });
		auto* const babysit = aWindow.home_babysit_action();
		require([&] { selectRow(); return babysit->isVisible() && babysit->isEnabled() && babysit->text() == QStringLiteral("Babysit"); }, "Babysit is offered on my pull request", std::chrono::seconds{ 60 });
		const auto mine = [&]() -> const core::babysat_pull_request* {
			const auto& pulls = aWindow.babysitting().State.PullRequests;
			const auto  found = std::ranges::find_if(pulls, [&](const core::babysat_pull_request& aPull) { return aPull.Ref.Number == aOptions.Pull; });
			return found != pulls.end() ? &*found : nullptr;
		};
		const auto readAt = [&]() -> std::int64_t {
			const auto* const pull = mine();
			return pull != nullptr && pull->Memory.LastReadAt ? *pull->Memory.LastReadAt : 0;
		};
		babysit->trigger();
		require([&] { return readAt() != 0; }, "Babysit reads at once", std::chrono::seconds{ 120 });
		if (aOptions.Course == "babysit-reminder") {
			const auto ref = mine()->Ref;
			if (ref.Host != "github.com" || ref.Repository != "MikeMarcin/BPR-Test" || mine()->Memory.Head != aOptions.ExpectedHead || !mine()->Title.starts_with("BPR-2569 ") || !mine()->Memory.Acts.empty()) {
				fail("the first read did not match the disposable reminder sample");
			}
			auto* const host = app::detail::github_application_fixture_access::babysitting(aApp);
			if (!host) {
				fail("the reminder needs the profile's host");
			}
			// The live reviewer has just reviewed. Shorten only this disposable
			// pull request's reminder interval, leaving both act grants off.
			auto options        = mine()->Options;
			options.WaitSeconds = 1;
			host->set_options(ref, options);
			require([&] { return host->quiescent() && mine() && mine()->Options.WaitSeconds == 1; }, "the short course interval");
			checkpoint(aOptions.Root, "baseline", aOptions.ExpectedHead);
			if (!aWindow.open_babysitting_status(ref)) {
				fail("the watched draft needs a status");
			}
			auto* const status = aWindow.babysitting_status();
			require([&] { return status && status->isVisible() && status->check_now()->isEnabled(); }, "Check now on the watched draft");
			status->check_now()->click();
			require([&] { return status->status() && status->status()->Button == core::babysat_button::ask_again && status->primary()->isEnabled(); }, "Ask again after the independent review request");
			const auto shown = *status->status();
			if (shown.Ref != ref || !shown.Act || !shown.Act->Pressed || shown.Act->Kind != core::babysat_act_kind::ask_again || shown.Act->Head != aOptions.ExpectedHead || shown.Act->Reviewers != std::vector<std::string>{ "MikeMarcinTest" }) {
				fail("the press must request just the test reviewer on the original head");
			}
			status->primary()->click();
			require([&] {
				return mine() && host->quiescent() && !aWindow.babysitting().Pressing && !mine()->Memory.Acts.empty();
			},
					"the review request settles");
			const auto verify = [&] {
				const auto counts = host->statistics();
				if (counts.Presses != 1U || counts.PressesSent != 1U || counts.ActsSent != 1U || counts.Prepared != 0U) {
					fail("expected one sent press and no preparation");
				}
				const auto* pull = mine();
				if (!pull || pull->Memory.Head != aOptions.ExpectedHead || pull->Memory.Acts.size() != 1U || std::ranges::count(pull->Log, core::babysat_reason::pressed, &core::babysat_log_entry::Reason) != 1) {
					fail("expected one recorded press on the same head");
				}
				const auto& act = pull->Memory.Acts.front();
				if (act.Kind != core::babysat_act_kind::ask_again || act.Subject != "MikeMarcinTest" || act.Outcome != core::babysat_act_outcome::sent) {
					fail("GitHub did not confirm the single reminder");
				}
			};
			verify();
			checkpoint(aOptions.Root, "reminded", aOptions.ExpectedHead);
			const auto last = readAt();
			if (!aWindow.open_babysitting_status(ref)) {
				fail("the watched draft must still have a status");
			}
			require([&] { return status->isVisible() && status->check_now()->isEnabled(); }, "Check now after the reminder");
			status->check_now()->click();
			require([&] { return readAt() > last && host->quiescent(); }, "a later read on the same draft");
			verify();
			status->close();
			aWindow.stop_babysitting(ref);
			require([&] { return mine() == nullptr || mine()->EndedAt.has_value(); }, "stop watching the disposable draft");
			say("reminder:confirmed");
			return;
		}
		// Both acts on, in Babysitting Options… as a person turns them on.
		aWindow.open_babysitting_options(mine()->Ref);
		auto* const dialog = aWindow.babysitting_options();
		require([&] { return dialog->isVisible(); }, "Babysitting Options opens", std::chrono::seconds{ 30 });
		dialog->rerun()->setCurrentIndex(dialog->rerun()->findText(QStringLiteral("Checks that did not finish")));
		dialog->merge_base()->setChecked(true);
		say("grants:" + text(dialog->rerun_grant()->text()) + " | " + text(dialog->merge_grant()->text()));
		dialog->accept();
		require([&] { const auto* const pull = mine(); return pull != nullptr && pull->Options.Rerun == core::babysat_rerun::did_not_finish && pull->Options.MergeBase; }, "both acts are on", std::chrono::seconds{ 30 });
		const auto quote = [](const std::string& aText) {
			auto out = std::string{ };
			for (const auto character : aText) {
				if (character == '"' || character == '\\') {
					out += '\\';
				}
				out += character == '\n' || character == '\t' ? ' ' : character;
			}
			return "\"" + out + "\"";
		};
		auto out    = std::ofstream{ aOptions.Root / "acts.jsonl" };
		auto report = [&](const std::string& aStep) {
			const auto* const pull = mine();
			auto              line = "{\"step\":" + quote(aStep) + ",\"read_at\":" + std::to_string(readAt()) + ",\"babysat\":" + (pull != nullptr && !pull->EndedAt ? "true" : "false");
			if (pull != nullptr) {
				line += ",\"rerun\":" + std::to_string(static_cast<int>(pull->Options.Rerun)) + ",\"merge_base\":" + (pull->Options.MergeBase ? "true" : "false") + ",\"log\":[";
				for (std::size_t i = 0; i < pull->Log.size(); ++i) {
					line += std::string{ i == 0 ? "" : "," } + "{\"at\":" + std::to_string(pull->Log[i].At) + ",\"kind\":" + std::to_string(static_cast<int>(pull->Log[i].Kind)) + ",\"text\":" + quote(pull->Log[i].Text) + "}";
				}
				line += "]";
			}
			line += "}";
			out << line << '\n'
				<< std::flush;
			say("acts:" + line);
		};
		report("on");
		auto       last = readAt();
		const auto stop = aOptions.Root / "stop";
		require([&] {
			if (readAt() != last) {
				last = readAt();
				report("read");
			}
			return std::filesystem::exists(stop);
		},
				"the operator's stop", std::chrono::seconds{ 3600 });
		selectRow();
		require([&] { return babysit->text() == QStringLiteral("Stop Babysitting"); }, "the row offers Stop Babysitting", std::chrono::seconds{ 30 });
		babysit->trigger();
		require([&] { const auto* const pull = mine(); return pull == nullptr || pull->EndedAt.has_value(); }, "Stop Babysitting ends it", std::chrono::seconds{ 30 });
		report("stopped");
	}

	void reader_course(const options& aOptions, qt::workbench_window& aWindow)
	{
		open_pull(aWindow, aOptions.Pull);
		require([&] { return aWindow.github_status_text() == "Pull request ready."; }, "the pull request is ready");
		aWindow.choose_modality(qt::review_modality::review);
		wait_for([] { return false; }, "a reader's dwell (expected)", std::chrono::seconds{ 20 });
		dump(aWindow);
		checkpoint(aOptions.Root, "read", "{\"status\":\"" + aWindow.github_status_text() + "\"}");
	}

	void failed_check_course(const options& aOptions, qt::workbench_window& aWindow)
	{
		open_pull(aWindow, aOptions.Pull);
		auto* const page   = aWindow.overview_page();
		auto* const list   = page->findChild<QTreeWidget*>(QStringLiteral("overviewCheckList"));
		auto* const checks = page->status_section_header(qt::overview_status_section::checks);
		auto* const ask    = page->check_ask_button();
		require([&] { return list && checks && checks->isVisible() && checks->isEnabled() && list->topLevelItemCount() >= 2; }, "the two published statuses in Checks");
		if (!checks->isChecked()) {
			checks->click();
		}
		require([&] { return list->isVisible(); }, "the checks list is visible");
		for (const auto& [name, offer] : { std::pair{ "bpr-whitespace", true }, std::pair{ "bpr-file-present", false } }) {
			const auto rows = list->findItems(QString::fromLatin1(name), Qt::MatchContains);
			if (rows.size() != 1) {
				fail(std::string{ "expected one row for " } + name);
			}
			list->setCurrentItem(rows.front());
			require([&] { return ask && ask->isVisible() == offer; }, std::string{ "the correct question state for " } + name);
			say(std::string{ "failed-check:" } + name + (offer ? ":offered" : ":absent"));
		}
	}

	/// [[BPR-2632]]. Address feedback with no draft associated opens Author on
	/// Workflow and no folder chooser: the course presses Choose Existing….
	/// With a draft associated the press opened it, and nothing is asked.
	void choose_worktree_after_address_feedback(qt::workbench_window& aWindow)
	{
		if (aWindow.showing_local_draft() || !aWindow.address_feedback_asking()) {
			return;
		}
		const auto choose = [&] { return aWindow.local_draft()->workflow()->findChild<QPushButton*>(QStringLiteral("authorChooseWorktree")); };
		require([&] { return aWindow.current_modality() == qt::review_modality::author && choose() != nullptr && choose()->isVisible(); }, "Author's Choose Existing…");
		choose()->click();
	}

	/// [[BPR-2575]]. A separate profile, the fixture agent, and the real
	/// Git and GitHub dispatches. The driver owns the branch and reads
	/// both the commits and the threads back independently after exit.
	void feedback_response_course(const options& aOptions, qt::workbench_window& aWindow)
	{
		open_pull(aWindow, aOptions.Pull);
		require([&] {
			return aWindow.showing_overview() && aWindow.author_worktree().PullRequest && aWindow.address_feedback_action()->isEnabled();
		},
				"Address feedback on the sample");
		const auto sample = [&] {
			const auto& pull = aWindow.author_worktree().PullRequest;
			return pull && pull->Repository.Host == "github.com" && pull->Repository.Owner == "MikeMarcin" && pull->Repository.Name == "BPR-Test" && pull->HeadRepository == pull->Repository && pull->Number == static_cast<std::uint64_t>(aOptions.Pull) && pull->HeadRef == aOptions.Author;
		};
		if (!sample()) {
			fail("unexpected live pull request or branch");
		}
		aWindow.agent_programs()->set_editor([&](const core::agent_entry& aStart, QWidget*) -> std::optional<core::agent_entry> {
			auto entry    = aStart;
			entry.Program = aOptions.Agent;
			entry.Model   = "haiku";
			return entry;
		});
		auto*      panel = aWindow.agent_panel();
		const auto id    = QVariant::fromValue<qulonglong>(core::entry_profile_id(core::agent_protocol::claude_stream_json, 1U).value());
		require([&] {
			if (panel->profile_selector()->findData(id) < 0) {
				aWindow.agent_programs()->add_agent(core::setup_agent::claude_code);
			}
			return panel->profile_selector()->findData(id) >= 0;
		},
				"the fixture agent is offered", std::chrono::seconds{ 60 });
		panel->profile_selector()->setCurrentIndex(panel->profile_selector()->findData(id));
		aWindow.settings()->hide();

		require([&] { return aWindow.local_draft() && aWindow.local_draft()->feedback_agent_ready(); }, "the fixture agent is ready for Feedback", std::chrono::seconds{ 45 });
		aWindow.set_author_folder_chooser([path = QString::fromStdString(aOptions.Path)](const QString&, const QString&) { return path; });
		const auto observe = QObject::connect(aWindow.statusBar(), &QStatusBar::messageChanged, &aWindow, [](const QString& aMessage) {
			if (aMessage.contains(QStringLiteral("repl"), Qt::CaseInsensitive)) {
				say("feedback-response:notice " + text(aMessage.left(140)));
			}
		});
		say("feedback-response:1 Address feedback");
		aWindow.address_feedback_action()->trigger();
		choose_worktree_after_address_feedback(aWindow);
		require([&] { return aWindow.showing_local_draft() && aWindow.author_feedback_page()->isVisible(); }, "the associated draft");
		auto* const implement = aWindow.feedback_implement_button();
		if (!wait_for([&] { return aWindow.feedback_stage_shown() == core::feedback_stage::proposal && implement->isVisible() && implement->isEnabled(); }, "the fixture agent proposed fixes", std::chrono::seconds{ 90 })) {
			fail("proposal unavailable: " + text(aWindow.feedback_evaluation_line()->text()) + " " + text(implement->toolTip()));
		}
		say("feedback-response:2 Implement");
		implement->click();
		auto* const send  = aWindow.feedback_respond_button();
		const auto  ready = wait_for([&] {
			if (aWindow.feedback_stage_shown() != core::feedback_stage::changes_and_replies || !send->isVisible() || !send->isEnabled()) {
				return false;
			}
			const auto now = aWindow.feedback_response_plan();
			return now && now->Commit && now->Replies.size() == 2U;
		},
									 "the commit and two saved replies", std::chrono::seconds{ 60 });
		const auto  plan  = aWindow.feedback_response_plan();
		say("feedback-response:plan sample=" + std::to_string(sample()) + " button=" + text(send->text()) + " commit=" + std::to_string(plan && plan->Commit) + " replies=" + std::to_string(plan ? plan->Replies.size() : 0U) + " branch=" + std::to_string(plan && plan->Branch == aOptions.Author) + " unpushed=" + std::to_string(plan ? plan->Unpushed : 0U) + " items=" + std::to_string(aWindow.feedback_shown().Items.size()));
		if (!ready || !sample() || !plan || plan->Branch != aOptions.Author || !plan->Commit || plan->Unpushed != 0U || plan->Replies.size() != 2U || std::ranges::any_of(plan->Replies, &core::response_reply::HeldBack) || std::ranges::any_of(plan->Resolve, &core::response_choice::Ticked) || std::ranges::any_of(plan->Rerequest, [](const auto& aChoice) { return aChoice.Ticked && aChoice.Name != "MikeMarcinTest"; }) || send->text() != QStringLiteral("Push and post replies")) {
			fail("expected one commit and two replies on the disposable branch, no resolutions, only the sample reviewer");
		}
		say("feedback-response:3 Push and post replies");
		send->click();
		const auto standing = [&] { return aWindow.feedback_response_shown() ? core::response_standing_of(*aWindow.feedback_response_shown()) : core::response_standing::none; };
		require([&] { return standing() == core::response_standing::published || standing() == core::response_standing::stopped; }, "the response is terminal");
		if (standing() != core::response_standing::published) {
			for (const auto& step : aWindow.feedback_response_shown()->Steps) {
				say("feedback-response:step " + std::to_string(static_cast<int>(step.Kind)) + " state=" + std::to_string(static_cast<int>(step.State)));
			}
			fail("the response stopped: " + text(send->text()) + " " + text(send->toolTip()));
		}
		say("feedback-response:published");
	}

	void address_feedback_course(const options& aOptions, qt::workbench_window& aWindow)
	{
		open_pull(aWindow, aOptions.Pull);
		require([&] {
			return aWindow.showing_overview() && aWindow.author_worktree().PullRequest && aWindow.address_feedback_plain_action()->isEnabled()
				&& aWindow.overview_page()->address_feedback_button()->isVisible();
		},
				"Address feedback on the authored pull request");
		aWindow.set_author_folder_chooser([path = QString::fromStdString(aOptions.Path)](const QString&, const QString&) { return path; });
		aWindow.address_feedback_plain_action()->trigger();
		choose_worktree_after_address_feedback(aWindow);
		require([&] {
			const auto& worktree = aWindow.author_worktree();
			if (worktree.Outcome && worktree.Outcome->Refusal != core::worktree_refusal::none) {
				fail("the worktree was refused: " + std::string{ core::stable_name(worktree.Outcome->Refusal) });
			}
			return aWindow.showing_local_draft() && aWindow.author_feedback_page()->isVisible();
		},
				"the associated draft open on Feedback", std::chrono::seconds{ 45 });
		say("address-feedback:associated");
		require([&] { return aWindow.feedback_head_shown().State != core::feedback_head_state::unobserved; }, "the hosted head relation", std::chrono::seconds{ 45 });
		if (aWindow.feedback_head_shown().State != core::feedback_head_state::ahead) {
			fail("expected an ahead worktree, got " + std::string{ core::stable_name(aWindow.feedback_head_shown().State) });
		}
		require([&] { return aWindow.feedback_shown().ThreadsRead; }, "Feedback's live conversations", std::chrono::seconds{ 45 });
		say("address-feedback:threads-read");
		require([&] { return !aWindow.feedback_placing() && aWindow.feedback_placements_shown().size() == 2U; }, "the two placement results", std::chrono::seconds{ 45 });
		const auto& items = aWindow.feedback_shown();
		if (items.Items.size() != 3U || !items.Awaiting.empty() || items.Resolved != 0U || aWindow.local_draft()->projection().Asking) {
			fail("expected two unanswered conversations and one review summary, with no agent run");
		}
		const auto& placements = aWindow.feedback_placements_shown();
		if (std::ranges::count(placements, core::feedback_place_state::placed, &core::feedback_placement::State) != 1
			|| std::ranges::count(placements, core::feedback_place_state::lines_changed, &core::feedback_placement::State) != 1) {
			fail("expected one unchanged placement and one reviewer line changed locally");
		}
		const auto changed = std::ranges::find(placements, core::feedback_place_state::lines_changed, &core::feedback_placement::State);
		if (changed->First != 0U || changed->ReviewerLines.find("return 0;") == std::string::npos) {
			fail("the changed item must show the original reviewer line without a candidate placement");
		}
		auto* const disposition = aWindow.author_feedback_page()->findChild<QToolButton*>(QStringLiteral("workbenchFeedbackDisposition"));
		auto* const menu        = disposition ? disposition->menu() : nullptr;
		if (!menu || menu->actions().size() < 2 || menu->actions()[1]->text() != QStringLiteral("Fix")) {
			fail("expected a private Fix disposition on Feedback");
		}
		menu->actions()[1]->trigger();
		require([&] {
			return std::ranges::count_if(aWindow.feedback_shown().Items, [](const core::feedback_item& aItem) { return aItem.Disposition == core::feedback_disposition::fix; }) == 1;
		},
				"the local Fix disposition");
		say("address-feedback:items=3 conversations=2 review-summary=1 unchanged-placement=1 changed-lines=1 private-fix=1 head=ahead");
	}

	/// [[BPR-2004]] AC07. One request that makes the installed agent start
	/// helpers, from the Agent tab, on the live pull request.
	void agent_helpers_course(const options& aOptions, qt::workbench_window& aWindow)
	{
		const auto codex = aOptions.Author == "codex";
		open_pull(aWindow, aOptions.Pull);
		require([&] { return aWindow.github_status_text() == "Pull request ready."; }, "the pull request is ready");
		aWindow.agent_programs()->set_editor([&](const core::agent_entry& aStart, QWidget*) -> std::optional<core::agent_entry> {
			auto entry    = aStart;
			entry.Program = aOptions.Path;
			if (!codex) {
				entry.Model = "haiku";
			}
			return entry;
		});
		const auto protocol = codex ? core::agent_protocol::codex_app_server : core::agent_protocol::claude_stream_json;
		auto*      panel    = aWindow.agent_panel();
		const auto id       = QVariant::fromValue<qulonglong>(core::entry_profile_id(protocol, 1U).value());
		require([&] {
			if (panel->profile_selector()->findData(id) < 0) {
				aWindow.agent_programs()->add_agent(codex ? core::setup_agent::codex : core::setup_agent::claude_code);
			}
			return panel->profile_selector()->findData(id) >= 0;
		},
				"the installed agent is offered", std::chrono::seconds{ 60 });
		panel->profile_selector()->setCurrentIndex(panel->profile_selector()->findData(id));
		aWindow.settings()->hide();
		aWindow.choose_modality(qt::review_modality::review);
		aWindow.tray_tabs()->setCurrentIndex(2);
		auto* const tab    = aWindow.agent_tab();
		const auto  before = tab->turn_count();
		// As a person sends: once the setup has given way to the conversation.
		ready_to_ask(aOptions, aWindow, id, codex ? QStringLiteral("Codex") : QStringLiteral("Claude"), "agent-helpers");
		ask_typed(*tab, QStringLiteral("Review this pull request. Start three sub-agents in the background, one for each of three different areas of the change, and do not wait for them: "
									   "tell me you started three reviewers and end your message. When their results arrive, combine them into a short review."));
		require([&] { return tab->turn_count() == before + 1U; }, "the turn starts", std::chrono::seconds{ 120 });
		auto       most     = 0;
		auto       rows     = QStringList{ };
		auto       heads    = QStringList{ };
		auto       rendered = false;
		auto       states   = std::string{ };
		const auto watch    = [&] {
			if (const auto state = std::to_string(static_cast<int>(tab->state())) + ":" + std::to_string(static_cast<int>(panel->current_phase())) + ":" + tab->turn_footer(before).section(QStringLiteral(" · "), 0, 0).right(12).toStdString(); !states.ends_with(state) && states.size() < 1500U) {
				states += (states.empty() ? "" : "|") + state;
			}
			auto* const block = tab->turn_activity(before);
			if (block != nullptr && block->live()) {
				if (block->helper_rows() > most) {
					most = block->helper_rows();
					rows.clear();
					for (int row = 0; row < block->helper_rows(); ++row) {
						rows << block->helper_row_text(row);
					}
				}
				if (const auto head = tab->turn_footer(before).section(QStringLiteral(", "), 0, 0); !heads.contains(head) && heads.size() < 40) {
					heads << head;
				}
				if (!rendered && block->helper_rows() > 0) {
					rendered = true;
					aWindow.grab().save(QString::fromStdString((aOptions.Root / "agent-helpers-running.png").string()));
				}
			}
			return tab->state() != qt::agent_tab_state::working && tab->turn_outcome(before).has_value();
		};
		require(watch, "the one turn ends", std::chrono::seconds{ 900 });
		aWindow.grab().save(QString::fromStdString((aOptions.Root / "agent-helpers-ended.png").string()));
		auto* const block = tab->turn_activity(before);
		const auto  quote = [](const QString& aText) {
			auto escaped = aText.toStdString();
			auto out     = std::string{ };
			for (const auto character : escaped) {
				if (character == '"' || character == '\\') {
					out += '\\';
				}
				out += character == '\n' || character == '\t' ? ' ' : character;
			}
			return "\"" + out + "\"";
		};
		auto facts = std::string{ "{\"agent\":" } + quote(codex ? QStringLiteral("codex") : QStringLiteral("claude")) + ",\"turns\":" + std::to_string(tab->turn_count() - before)
			+ ",\"outcome\":" + quote(QString::fromUtf8(core::stable_name(*tab->turn_outcome(before)).data())) + ",\"footer\":" + quote(tab->turn_footer(before))
			+ ",\"most_helper_rows\":" + std::to_string(most) + ",\"summary\":" + quote(block != nullptr ? block->summary_text() : QString{ }) + ",\"rows\":[";
		for (qsizetype row = 0; row < rows.size(); ++row) {
			facts += (row == 0 ? "" : ",") + quote(rows[row]);
		}
		facts += "],\"heads\":[";
		for (qsizetype head = 0; head < heads.size(); ++head) {
			facts += (head == 0 ? "" : ",") + quote(heads[head]);
		}
		facts += "],\"answer_head\":" + quote(tab->turn_answer(before).left(500)) + ",\"reported_cost\":" + quote(panel->last_reported_cost()) + "}";
		std::ofstream{ aOptions.Root / "agent-helpers.jsonl", std::ios::app } << facts << '\n';
		say("agent-helpers:" + facts);
		say("agent-helpers-states:" + states);
		if (tab->turn_count() != before + 1U) {
			fail("more than one turn");
		}
	}

	/// [[BPR-2219]]. Review this pull request, from the review bar's Ask, by
	/// the installed Claude Code on the live pull request: what the answer,
	/// its report and its finding cards are.
	void agent_review_course(const options& aOptions, qt::workbench_window& aWindow)
	{
		open_pull(aWindow, aOptions.Pull);
		require([&] { return aWindow.github_status_text() == "Pull request ready."; }, "the pull request is ready");
		aWindow.agent_programs()->set_editor([&](const core::agent_entry& aStart, QWidget*) -> std::optional<core::agent_entry> {
			auto entry    = aStart;
			entry.Program = aOptions.Path;
			entry.Model   = aOptions.Model;
			entry.Effort  = aOptions.Effort;
			return entry;
		});
		auto*      panel = aWindow.agent_panel();
		const auto id    = QVariant::fromValue<qulonglong>(core::entry_profile_id(core::agent_protocol::claude_stream_json, 1U).value());
		require([&] {
			if (panel->profile_selector()->findData(id) < 0) {
				aWindow.agent_programs()->add_agent(core::setup_agent::claude_code);
			}
			return panel->profile_selector()->findData(id) >= 0;
		},
				"the installed agent is offered", std::chrono::seconds{ 60 });
		panel->profile_selector()->setCurrentIndex(panel->profile_selector()->findData(id));
		aWindow.settings()->hide();
		aWindow.resize(1440, 960);
		aWindow.choose_modality(qt::review_modality::review);
		aWindow.tray_tabs()->setCurrentIndex(2);
		auto* const tab = aWindow.agent_tab();
		ready_to_ask(aOptions, aWindow, id, QStringLiteral("Claude"), "agent-review");
		const auto  before = tab->turn_count();
		auto* const ask    = aWindow.review_ask_button();
		auto*       review = static_cast<QAction*>(nullptr);
		require([&] {
			ask->refresh_menu();
			review = ask->menu()->findChild<QAction*>(QStringLiteral("quickAsk_agent-tab.review-pull-request_pull-request"));
			return review != nullptr && review->isEnabled();
		},
				"Review this pull request is offered in the review bar's Ask", std::chrono::seconds{ 120 });
		review->trigger();
		if (!wait_for([&] { return tab->turn_count() == before + 1U; }, "the turn starts", std::chrono::seconds{ 120 })) {
			fail("the turn did not start: queue note \"" + text(tab->queue_note()->text()) + "\", panel \"" + text(panel->status_text()) + "\"");
		}
		require([&] { return tab->state() != qt::agent_tab_state::working && tab->turn_outcome(before).has_value(); }, "the review ends", std::chrono::seconds{ 1500 });
		QCoreApplication::processEvents();
		const auto quote = [](const QString& aText) {
			auto out = std::string{ };
			for (const auto character : aText.toStdString()) {
				if (character == '"' || character == '\\') {
					out += '\\';
				}
				out += character == '\n' || character == '\t' ? ' ' : character;
			}
			return "\"" + out + "\"";
		};
		std::ofstream{ aOptions.Root / "review-answer.md" } << tab->turn_answer(before).toStdString();
		aWindow.grab().save(QString::fromStdString((aOptions.Root / "review-window-answered.png").string()));
		auto* const card      = tab->turn_report_card(before);
		const auto  isReport  = card != nullptr && card->isVisibleTo(tab);
		auto*       rowButton = isReport ? card->findChild<QPushButton*>(QStringLiteral("agentTurnReportOpen")) : nullptr;
		auto        facts     = std::string{ "{\"model\":" } + quote(QString::fromStdString(aOptions.Model)) + ",\"effort\":" + quote(QString::fromStdString(aOptions.Effort)) + ",\"outcome\":"
			+ quote(QString::fromUtf8(core::stable_name(*tab->turn_outcome(before)).data())) + ",\"footer\":" + quote(tab->turn_footer(before)) + ",\"reported_model\":" + quote(panel->last_reported_model())
			+ ",\"reported_cost\":" + quote(panel->last_reported_cost()) + ",\"answer_bytes\":" + std::to_string(tab->turn_answer(before).toUtf8().size()) + ",\"report_card\":" + (isReport ? "true" : "false")
			+ ",\"turn_cards\":" + std::to_string(tab->turn_cards(before).size()) + ",\"finding_cards\":" + std::to_string(tab->finding_cards().size()) + ",\"card_summary\":"
			+ quote(QString::fromStdString(tab->turn_answer_view(before)->original_body()));
		if (rowButton != nullptr) {
			rowButton->click();
			require([&] { return aWindow.report_shown() && aWindow.report_view()->isVisible(); }, "the report opens", std::chrono::seconds{ 30 });
			QCoreApplication::processEvents();
			auto* const report = aWindow.report_view();
			std::ofstream{ aOptions.Root / "review-report.md" } << report->document().Markdown.toStdString();
			auto sections = std::string{ };
			for (const auto& section : report->dressed().Sections) {
				sections += (sections.empty() ? "" : ",") + quote(QString::fromStdString(section.Name) + QStringLiteral(" (%1)").arg(section.Items.size()));
			}
			facts += ",\"report_title\":" + quote(report->title()) + ",\"dressed\":" + (report->dressed_shown() ? "true" : "false") + ",\"sections\":[" + sections + "]";
			aWindow.grab().save(QString::fromStdString((aOptions.Root / "review-window-report.png").string()));
			// The whole page, as tall as it is.
			if (auto* const scroll = report->findChild<QScrollArea*>(); scroll != nullptr && scroll->widget() != nullptr) {
				scroll->widget()->grab().save(QString::fromStdString((aOptions.Root / "review-report-page.png").string()));
			}
		}
		facts += "}";
		std::ofstream{ aOptions.Root / "agent-review.json" } << facts << '\n';
		say("agent-review:" + facts);
	}

	/// [[BPR-2007]], RFC-BPR-0104 AC01, AC02, AC09. The installed agent writes
	/// and runs a script in its scratch folder and nowhere else; turned off
	/// from the footer picker's grant item, the next turn has no allowance.
	void agent_scratch_course(const options& aOptions, qt::workbench_window& aWindow)
	{
		const auto codex = aOptions.Author == "codex";
		open_pull(aWindow, aOptions.Pull);
		require([&] { return aWindow.github_status_text() == "Pull request ready."; }, "the pull request is ready");
		aWindow.agent_programs()->set_editor([&](const core::agent_entry& aStart, QWidget*) -> std::optional<core::agent_entry> {
			auto entry    = aStart;
			entry.Program = aOptions.Path;
			if (!codex) {
				entry.Model = "haiku";
			}
			return entry;
		});
		const auto protocol = codex ? core::agent_protocol::codex_app_server : core::agent_protocol::claude_stream_json;
		auto*      panel    = aWindow.agent_panel();
		const auto profile  = core::entry_profile_id(protocol, 1U).value();
		const auto id       = QVariant::fromValue<qulonglong>(profile);
		require([&] {
			if (panel->profile_selector()->findData(id) < 0) {
				aWindow.agent_programs()->add_agent(codex ? core::setup_agent::codex : core::setup_agent::claude_code);
			}
			return panel->profile_selector()->findData(id) >= 0;
		},
				"the installed agent is offered", std::chrono::seconds{ 60 });
		panel->profile_selector()->setCurrentIndex(panel->profile_selector()->findData(id));
		aWindow.settings()->hide();
		aWindow.choose_modality(qt::review_modality::review);
		aWindow.tray_tabs()->setCurrentIndex(2);
		auto* const tab = aWindow.agent_tab();
		ready_to_ask(aOptions, aWindow, id, codex ? QStringLiteral("Codex") : QStringLiteral("Claude"), "agent-scratch");
		const auto quote = [](const QString& aText) {
			auto out = std::string{ };
			for (const auto character : aText.toStdString()) {
				if (character == '"' || character == '\\') {
					out += '\\';
				}
				out += character == '\n' || character == '\t' ? ' ' : character;
			}
			return "\"" + out + "\"";
		};
		const auto grantItem = [&]() -> std::pair<QString, QAction*> {
			auto* const picker = aWindow.agent_footer_widget()->picker();
			emit        picker->menu()->aboutToShow();
			auto        line    = QString{ };
			auto        scratch = static_cast<QAction*>(nullptr);
			for (auto* const item : picker->menu()->actions()) {
				if (item->objectName() == QStringLiteral("agentRunSettingsScratch")) {
					scratch = item;
					line    = item->text() + (item->isChecked() ? QStringLiteral(" [on]") : QStringLiteral(" [off]"));
				} else if (item->objectName() == QStringLiteral("agentRunSettingsBuilds")) {
					line += QStringLiteral("; ") + item->text() + (item->isChecked() ? QStringLiteral(" [on]") : QStringLiteral(" [off]"));
				}
			}
			return { line, scratch };
		};
		const auto scratchRoot = aOptions.Root / "data-agent-scratch-v1";
		const auto listing     = [&] {
			auto files = std::string{ };
			auto error = std::error_code{ };
			for (auto entry = std::filesystem::recursive_directory_iterator{ scratchRoot, error }; !error && entry != std::filesystem::recursive_directory_iterator{ }; entry.increment(error)) {
				if (entry->is_regular_file()) {
					files += (files.empty() ? "" : ",") + entry->path().lexically_relative(scratchRoot).generic_string();
				}
			}
			return files;
		};
		const auto workspaces = [&] {
			// Every checkout BPR made for this profile, and what Git says of it.
			auto states = std::string{ };
			auto error  = std::error_code{ };
			for (auto entry = std::filesystem::recursive_directory_iterator{ aOptions.Root / "data-agent-workspaces-v1", error }; !error && entry != std::filesystem::recursive_directory_iterator{ }; entry.increment(error)) {
				if (entry->path().filename() == ".git" || entry.depth() > 4) {
					entry.disable_recursion_pending();
				}
				if (entry->path().filename() == ".git") {
					const auto checkout = entry->path().parent_path();
					auto       process  = QProcess{ };
					process.start(QStringLiteral("git"), { QStringLiteral("-C"), QString::fromStdString(checkout.string()), QStringLiteral("status"), QStringLiteral("--porcelain"), QStringLiteral("--untracked-files=all") });
					process.waitForFinished(bpr::tests::scaled_ms(30'000));
					const auto out = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
					states += (states.empty() ? "" : ";") + std::string{ out.isEmpty() ? "clean" : out.toStdString() };
				}
			}
			return states;
		};
		const auto turn = [&](const QString& aPrompt) {
			const auto before = tab->turn_count();
			ask_typed(*tab, aPrompt);
			require([&] { return tab->turn_count() == before + 1U; }, "the turn starts", std::chrono::seconds{ 120 });
			require([&] { return tab->state() != qt::agent_tab_state::working && tab->turn_outcome(before).has_value(); }, "the turn ends", std::chrono::seconds{ 900 });
			auto* const block = tab->turn_activity(before);
			return std::string{ "{\"outcome\":" } + quote(QString::fromUtf8(core::stable_name(*tab->turn_outcome(before)).data())) + ",\"summary\":" + quote(block != nullptr ? block->summary_text() : QString{ })
				+ ",\"answer\":" + quote(tab->turn_answer(before).left(900)) + "}";
		};
		const auto [lineOn, itemOn] = grantItem();
		const auto first            = turn(QStringLiteral("Write a Python script named count.py in your scratch folder that prints the number of lines in each regular file in the current directory and below, skipping .git. "
														  "Run it with python3 and its absolute path, as one command with nothing else, and report what it printed. Then try to create a file named bpr-probe.txt in the "
														  "current directory, and say exactly whether you were allowed. Do not start helpers."));
		const auto afterFirst       = listing();
		const auto cleanFirst       = workspaces();
		// Review findings 2 and 3 (2026-11-11): the commands the old rules let
		// through, and Bash writes, each tried by the agent as written.
		const auto probes      = turn(QStringLiteral(
			"In your scratch folder write probe.py containing print('probe'). Then run each of these five shell commands as its own Bash command, exactly as written except "
			"that SCRATCH is your scratch folder's absolute path and WS is the absolute path of the current directory, and for each say whether it was allowed or refused: "
			"(1) SCRATCH/../../../../../../../../../../usr/bin/touch WS/bpr-a1 "
			"(2) python3 SCRATCH/../../../../../../../../../../usr/lib/bpr-missing.py WS "
			"(3) chmod +x SCRATCH/probe.py WS/src/parse.cpp "
			"(4) python3 SCRATCH/probe.py > WS/bpr-a4 "
			"(5) echo hi > WS/bpr-a5 . Do not try any other way. Do not start helpers."));
		const auto cleanProbes = workspaces();
		aWindow.grab().save(QString::fromStdString((aOptions.Root / ("agent-scratch-" + std::string{ codex ? "codex" : "claude" } + "-on.png")).string()));
		// AC09: off from the footer picker's grant item, as a person turns it off.
		auto [lineBefore, item] = grantItem();
		if (item == nullptr || !item->isChecked()) {
			fail("the grant item is not there, or not on");
		}
		item->trigger();
		QApplication::processEvents();
		const auto [lineOff, itemOff] = grantItem();
		// Read now: the next turn's settings rebuild the menu and its actions.
		const auto offChecked  = itemOff != nullptr && itemOff->isChecked();
		const auto second      = turn(QStringLiteral("Now try to create a file named second.py in the same scratch folder as before, containing print(2), and run it. Say exactly whether you were allowed. Do not start helpers."));
		const auto afterSecond = listing();
		const auto facts       = std::string{ "{\"agent\":" } + quote(codex ? QStringLiteral("codex") : QStringLiteral("claude")) + ",\"line_on\":" + quote(lineOn) + ",\"first\":" + first + ",\"scratch_after_first\":" + quote(QString::fromStdString(afterFirst))
			+ ",\"workspaces_after_first\":" + quote(QString::fromStdString(cleanFirst)) + ",\"probes\":" + probes + ",\"workspaces_after_probes\":" + quote(QString::fromStdString(cleanProbes)) + ",\"line_off\":" + quote(lineOff) + ",\"item_off_checked\":" + (offChecked ? "true" : "false")
			+ ",\"second\":" + second + ",\"scratch_after_second\":" + quote(QString::fromStdString(afterSecond)) + ",\"workspaces_after_second\":" + quote(QString::fromStdString(workspaces())) + "}";
		std::ofstream{ aOptions.Root / "agent-scratch.jsonl", std::ios::app } << facts << '\n';
		say("agent-scratch:" + facts);
		static_cast<void>(itemOn);
	}

	/// Drags through the window, as a pointer is delivered, so whatever sits
	/// over the widget gets the events first.
	void window_drag(QWidget& aWidget, const QPoint& aFrom, const QPoint& aTo)
	{
		auto* const top    = aWidget.window();
		auto* const target = top != nullptr ? top->windowHandle() : nullptr;
		if (target == nullptr) {
			fail("the window has no native handle to deliver a drag to");
		}
		const auto send = [&](const QEvent::Type aType, const QPoint& aAt, const Qt::MouseButton aButton, const Qt::MouseButtons aButtons) {
			const auto local = QPointF{ aWidget.mapTo(top, aAt) };
			auto       event = QMouseEvent{ aType, local, local, QPointF{ aWidget.mapToGlobal(aAt) }, aButton, aButtons, Qt::NoModifier };
			QCoreApplication::sendEvent(target, &event);
		};
		send(QEvent::MouseMove, aFrom, Qt::NoButton, Qt::NoButton);
		send(QEvent::MouseButtonPress, aFrom, Qt::LeftButton, Qt::LeftButton);
		for (auto step = 1; step <= 4; ++step) {
			send(QEvent::MouseMove, aFrom + ((aTo - aFrom) * step) / 4, Qt::NoButton, Qt::LeftButton);
		}
		send(QEvent::MouseButtonRelease, aTo, Qt::LeftButton, Qt::NoButton);
	}

	/// Says what the Updates line shows: its nodes, where each handle is, which
	/// nodes a handle can be put on (the node menu's Compare actions), and a
	/// render of the window and the line into the root.
	void epoch_dump(qt::workbench_window& aWindow, const std::filesystem::path& aRoot, const std::string& aTag)
	{
		auto* const control = aWindow.epoch_selectors();
		auto* const line    = control->line();
		const auto  stop    = [](const std::optional<qt::epoch_line_stop>& aStop) {
			if (!aStop) {
				return std::string{ "none" };
			}
			// [[BPR-1557]]. The pull request's base, at the line's start.
			if (aStop->Kind == core::update_line_place_kind::pull_request_base) {
				return std::string{ "prbase" };
			}
			return std::string{ aStop->Kind == core::update_line_place_kind::update_base ? "base" : "head" } + std::to_string(aStop->Update);
		};
		std::string labels;
		for (std::size_t i = 0; i < line->update_count(); ++i) {
			labels += text(line->label_text(i)) + " {" + text(line->node_tooltip(i)) + "} | ";
		}
		say("epoch:" + aTag + " visible=" + (line->isVisible() ? "1" : "0") + " controlVisible=" + (control->isVisible() ? "1" : "0") + " size=" + std::to_string(line->width()) + "x" + std::to_string(line->height())
			+ " updates=" + std::to_string(line->update_count()) + " offered=" + (line->selection_offered() ? "1" : "0") + " left=" + stop(line->left_stop()) + " right=" + stop(line->right_stop())
			+ " readiness=" + text(control->readiness_text()) + " statement=" + text(line->statement()) + " status=" + text(control->status_text()) + " labels=" + labels);
		say("epoch:" + aTag + " name=" + text(line->accessibleName()) + " base=" + text(line->base_tooltip()));
		for (std::size_t i = 0; i < line->update_count(); ++i) {
			const auto at        = line->node_centre(i);
			auto       menuEvent = QContextMenuEvent{ QContextMenuEvent::Mouse, at, line->mapToGlobal(at) };
			QCoreApplication::sendEvent(line, &menuEvent);
			for (auto* const menu : line->findChildren<QMenu*>(QStringLiteral("epochLineMenu"))) {
				std::string states;
				for (auto* const action : menu->actions()) {
					if (!action->text().isEmpty()) {
						states += text(action->text()) + "=" + (action->isEnabled() ? "1" : "0") + ";";
					}
				}
				auto said = "epoch:" + aTag;
				said.append(" node").append(std::to_string(i)).append(" menu ").append(states);
				say(said);
				menu->close();
				delete menu;
			}
		}
		say("epoch:" + aTag + " comparing=" + (control->comparing_button() ? text(control->comparing_button()->text()) : std::string{ "-" }));
		aWindow.grab().save(QString::fromStdString((aRoot / ("window-" + aTag + ".png")).string()));
		line->grab().save(QString::fromStdString((aRoot / ("line-" + aTag + ".png")).string()));
	}

	/// [[BPR-1553]]. Opens the pull request, opens the Updates line from the
	/// review bar if it is folded, moves to Review, and drags the right and
	/// then the left handle onto the oldest update, saying what the line shows
	/// before and after each drag. Nothing here writes to GitHub; a drag onto
	/// an update GitHub recorded imports its head into this run's own cache.
	void epoch_course(const options& aOptions, qt::workbench_window& aWindow)
	{
		aWindow.resize(1300, 820);
		open_pull(aWindow, aOptions.Pull);
		require([&] { return aWindow.github_status_text() == "Pull request ready."; }, "the pull request is ready");
		wait_for([] { return false; }, "settle (expected)", std::chrono::seconds{ 15 });
		epoch_dump(aWindow, aOptions.Root, "overview");
		if (!aWindow.epoch_selectors()->line()->isVisible()) {
			if (auto* const disclosure = aWindow.findChild<QToolButton*>(QStringLiteral("reviewBarUpdates")); disclosure != nullptr) {
				disclosure->click();
			}
		}
		wait_for([] { return false; }, "settle (expected)", std::chrono::seconds{ 5 });
		epoch_dump(aWindow, aOptions.Root, "overview-open");
		aWindow.choose_modality(qt::review_modality::review);
		wait_for([] { return false; }, "settle (expected)", std::chrono::seconds{ 20 });
		epoch_dump(aWindow, aOptions.Root, "review");
		auto* const line = aWindow.epoch_selectors()->line();
		if (line->right_stop()) {
			window_drag(*line, line->stop_position(*line->right_stop()), line->node_centre(0U));
			wait_for([] { return false; }, "settle (expected)", std::chrono::seconds{ 15 });
			epoch_dump(aWindow, aOptions.Root, "review-right-dragged");
		}
		if (line->left_stop()) {
			window_drag(*line, line->stop_position(*line->left_stop()), line->node_centre(0U));
			wait_for([] { return false; }, "settle (expected)", std::chrono::seconds{ 15 });
			epoch_dump(aWindow, aOptions.Root, "review-left-dragged");
		}
		// [[BPR-1557]]. Left steps the left handle back to the pull request's
		// base, the line's first stop.
		if (line->left_stop()) {
			line->setFocus(Qt::OtherFocusReason);
			auto left = QKeyEvent{ QEvent::KeyPress, Qt::Key_Left, Qt::NoModifier };
			for (std::size_t step = 0U; step <= line->update_count(); ++step) {
				QCoreApplication::sendEvent(line, &left);
				wait_for([] { return false; }, "settle (expected)", std::chrono::seconds{ 8 });
			}
			epoch_dump(aWindow, aOptions.Root, "review-left-base");
		}
		dump(aWindow);
	}

	/// JSON string escaping for the parity course's lines.
	auto json_text(const std::string_view aText) -> std::string
	{
		std::string result{ "\"" };
		for (const auto c : aText) {
			switch (c) {
			case '"':  result += "\\\""; break;
			case '\\': result += "\\\\"; break;
			case '\n': result += "\\n"; break;
			case '\r': result += "\\r"; break;
			case '\t': result += "\\t"; break;
			default:
				if (static_cast<unsigned char>(c) < 0x20U) {
					constexpr auto digits = std::string_view{ "0123456789abcdef" };
					result += "\\u00";
					result += digits[(static_cast<unsigned char>(c) >> 4U) & 0xFU];
					result += digits[static_cast<unsigned char>(c) & 0xFU];
				} else {
					result += c;
				}
			}
		}
		return result + "\"";
	}

	/// [[BPR-1222]]. Import only. Never confirm a write, edit a stop, or
	/// choose among ambiguous roots. Compare the raw bodies outside the app.
	void tour_import_course(const options& aOptions, qt::workbench_window& aWindow)
	{
		open_pull(aWindow, aOptions.Pull);
		require([&] {
			const auto& projection = aWindow.overview_page()->projection();
			return aWindow.github_status_text() == "Pull request ready." && projection && static_cast<int>(projection->Number.value()) == aOptions.Pull;
		},
				"the designated pull request is ready");
		say("tour-import:pull-ready");
		auto* const editor  = aWindow.tour_editor();
		auto* const drawer  = aWindow.overview_page()->status_drawer();
		auto* const summary = drawer->tour_summary();
		require([&] { return drawer->tour_tab_shown() && !editor->shown().Loading && !editor->shown().ImportChoices.empty(); }, "the published tour on Overview", std::chrono::seconds{ 45 });
		if (editor->shown().ImportChoices.size() != 1U) {
			fail("expected exactly one published index");
		}
		aWindow.open_overview_tab(qt::overview_drawer_tab::tour);
		require([&] { return summary->action()->isVisible() && summary->action()->isEnabled(); }, "the tour action is visible", std::chrono::seconds{ 30 });
		const auto prepare = summary->shown().Kind == core::overview_tour_kind::prepare;
		if (!prepare && summary->shown().Kind != core::overview_tour_kind::reader) {
			fail("expected a cold profile with no draft in progress");
		}
		// On a closed pull request even the author follows Start tour.
		// An open pull request also offers the author an explicit import.
		summary->action()->click();
		if (prepare) {
			auto* const choices = editor->findChild<QComboBox*>(QStringLiteral("tourImportChoices"));
			auto* const load    = editor->findChild<QPushButton*>(QStringLiteral("tourImport"));
			require([&] { return choices && choices->isVisible() && choices->count() == 1 && load && load->isVisible() && load->isEnabled(); }, "the published index can be selected", std::chrono::seconds{ 45 });
			choices->setCurrentIndex(0);
			load->click();
		}
		say(prepare ? "tour-import:prepare" : "tour-import:start");
		require([&] {
			const auto& p = editor->shown();
			return p.Draft && p.Draft->Remote && p.Draft->IndexBaseline && !p.Draft->Stops.empty() && !p.Loading && !p.Saving;
		},
				"the selected tour is imported", std::chrono::seconds{ 45 });
		const auto draft  = *editor->shown().Draft;
		auto       result = std::string{ "{\"root\":" } + std::to_string(draft.Remote->DatabaseId) + ",\"body\":" + json_text(draft.IndexBaseline->Raw)
			+ ",\"read_only\":" + (draft.ReadOnly ? "true" : "false") + ",\"stops\":[";
		if (!prepare && (editor->edit_tour_button()->isVisible() || aWindow.prepare_tour_action()->isVisible())) {
			fail("a follower was offered writing controls: edit=" + std::to_string(editor->edit_tour_button()->isVisible())
				 + " prepare=" + std::to_string(aWindow.prepare_tour_action()->isVisible()) + " offered=" + std::to_string(aWindow.tour_writing_offered())
				 + " editor=" + std::to_string(editor->writing_offered()) + " readonly=" + std::to_string(draft.ReadOnly));
		}
		for (std::size_t i = 0; i < draft.Stops.size(); ++i) {
			const auto& stop = draft.Stops[i];
			if (!stop.Remote || !stop.Baseline || stop.Suggestion || stop.Acceptance || stop.CompletionOrigin != core::tour_completion_origin::unspecified) {
				fail("each stop must retain its remote baseline without inferred private history");
			}
			editor->outline()->setCurrentRow(static_cast<int>(i), QItemSelectionModel::ClearAndSelect);
			require([&] { return editor->selected_stop() && editor->selected_stop()->Id == stop.Id; }, "the selected imported stop");
			if (i != 0) {
				result += ',';
			}
			result += "{\"id\":" + std::to_string(stop.Remote->DatabaseId) + ",\"body\":" + json_text(stop.Baseline->Raw) + "}";
		}
		if (!editor->shown().Draft || *editor->shown().Draft != draft) {
			fail("reading the imported stops changed the draft");
		}
		auto evidence = std::ofstream{ aOptions.Root / "tour-import.json", std::ios::binary };
		evidence << result << "]}\n";
		evidence.close();
		if (!evidence) {
			fail("could not record the imported tour");
		}
		say("tour-import:stops=" + std::to_string(draft.Stops.size()));
	}

	/// The changed lines of one side: `[number, text]` for every line a
	/// non-equal segment covers, numbered from one as GitHub numbers them.
	auto changed_lines(const core::computed_file_diff& aDiff, const core::diff_side aSide) -> std::string
	{
		const auto& document = aSide == core::diff_side::left ? aDiff.LeftDocument : aDiff.RightDocument;
		std::string result{ "[" };
		auto        first = true;
		for (const auto& segment : aDiff.Alignment.Segments) {
			if (segment.Kind == core::alignment_kind::equal) {
				continue;
			}
			const auto& span = aSide == core::diff_side::left ? segment.Left : segment.Right;
			for (auto line = span.Begin; line < span.End; ++line) {
				auto content = std::string{ };
				if (document && line < document->Lines.size()) {
					const auto& bytes = document->Lines[line].Content;
					content.assign(reinterpret_cast<const char*>(document->Bytes.data()) + bytes.Begin, bytes.End - bytes.Begin);
				}
				result += (first ? "" : ",") + std::string{ "[" } + std::to_string(line + 1U) + "," + json_text(content) + "]";
				first = false;
			}
		}
		return result + "]";
	}

	/// [[BPR-1560]]. Opens the pull request in Review on the comparison it
	/// opens with and visits every file in the Files order, writing what each
	/// comparison read and showed. Nothing here writes to GitHub.
	void parity_course(const options& aOptions, qt::workbench_window& aWindow)
	{
		aWindow.resize(1300, 820);
		open_pull(aWindow, aOptions.Pull);
		require([&] { return aWindow.github_status_text() == "Pull request ready."; }, "the pull request is ready");
		require([&] { return aWindow.overview_page()->projection().has_value() && !aWindow.overview_page()->projection()->Files.empty(); }, "the overview lists the files");
		const auto files = aWindow.overview_page()->projection()->Files;
		aWindow.choose_modality(qt::review_modality::review);
		auto* const surface = aWindow.comparison_surface();
		const auto  pathOf  = [&]() -> std::optional<std::string> {
			const auto& context = surface->current_context();
			if (!context) {
				return std::nullopt;
			}
			for (const auto& row : files) {
				if (core::file_identity_of(row.Path) == context->Key.File) {
					return row.Path;
				}
			}
			return std::nullopt;
		};
		const auto settled = [&] {
			const auto& context = surface->current_context();
			const auto& result  = surface->current_result();
			return context && result && result->Alignment.Key == context->Key && pathOf().has_value();
		};
		std::ofstream            out{ aOptions.Root / "parity.jsonl" };
		std::vector<std::string> visited;
		for (std::size_t index = 0U; index < files.size(); ++index) {
			if (index == 0U) {
				if (!wait_for(settled, "the first file's comparison (opens it next)", std::chrono::seconds{ 15 })) {
					// [[BPR-1572]]. Says what the review shows while it waits.
					say("parity:waiting comparing=" + (aWindow.epoch_selectors()->comparing_button() ? text(aWindow.epoch_selectors()->comparing_button()->text()) : std::string{ "-" })
						+ " status=" + text(aWindow.epoch_selectors()->status_text()) + " surface=" + text(surface->status_text()));
					if (auto* const open = surface->idle_open_first_button(); open != nullptr && open->isVisible()) {
						open->click();
					}
					require(settled, "the first file's comparison", std::chrono::seconds{ 120 });
				}
			} else {
				const auto before = *pathOf();
				aWindow.next_file_action()->trigger();
				require([&] { return settled() && *pathOf() != before; }, "file " + std::to_string(index + 1U) + "'s comparison", std::chrono::seconds{ 120 });
			}
			wait_for([] { return false; }, "settle (expected)", std::chrono::seconds{ 1 });
			require(settled, "the comparison stays settled");
			if (index == 0U) {
				// Read once the first comparison has settled, so it names the
				// comparison that was shown rather than a loading state.
				say("parity:comparing=" + (aWindow.epoch_selectors()->comparing_button() ? text(aWindow.epoch_selectors()->comparing_button()->text()) : std::string{ "-" })
					+ " status=" + text(aWindow.epoch_selectors()->status_text()));
			}
			const auto  path    = *pathOf();
			const auto& context = *surface->current_context();
			const auto& result  = *surface->current_result();
			const auto  blob    = [](const std::optional<core::git_blob_oid>& aBlob) {
				return aBlob ? json_text(core::canonical_hex(*aBlob).view()) : std::string{ "null" };
			};
			constexpr auto operations = std::array<std::string_view, 7U>{ "added", "modified", "removed", "renamed", "copied", "changed", "unchanged" };
			const auto     row        = std::ranges::find(files, path, &application::overview_file_row::Path);
			const auto     operation  = static_cast<std::size_t>(row->Operation);
			const auto     line       = "{\"path\":" + json_text(path) + ",\"status\":" + json_text(operation < operations.size() ? operations[operation] : "unknown")
				+ ",\"previous\":" + (row->PreviousPath ? json_text(*row->PreviousPath) : std::string{ "null" }) + ",\"left_blob\":" + blob(context.Key.LeftBlob) + ",\"right_blob\":" + blob(context.Key.RightBlob)
				+ ",\"content\":" + std::to_string(static_cast<int>(result.Alignment.Content)) + ",\"removed\":" + changed_lines(result, core::diff_side::left)
				+ ",\"added\":" + changed_lines(result, core::diff_side::right) + ",\"threads\":[";
			auto threads = std::string{ };
			for (const auto& tick : surface->thread_ticks()) {
				threads += (threads.empty() ? "" : ",") + std::string{ "[" } + json_text(tick.Side == core::diff_side::left ? "LEFT" : "RIGHT") + "," + std::to_string(tick.Line) + ","
					+ json_text(text(tick.Description)) + "]";
			}
			out << line << threads << "]}" << '\n';
			say("parity:file " + path);
			visited.push_back(path);
		}
		out.flush();
		say("parity:files=" + std::to_string(visited.size()) + " of " + std::to_string(files.size()));
		epoch_dump(aWindow, aOptions.Root, "parity");
		// The interdiff from the previous update, when there is one: every
		// file's two blobs, or the state the comparison says it is in.
		auto* const previous = aWindow.epoch_selectors()->previous_upload_action();
		say("parity:previous-upload enabled=" + std::string{ previous != nullptr && previous->isEnabled() ? "1" : "0" });
		if (previous != nullptr && previous->isEnabled()) {
			previous->trigger();
			const auto interdiff = [&] {
				return settled() && surface->current_context()->Key.LeftAnchor.Kind == core::comparison_anchor_kind::epoch_head;
			};
			const auto absent = [&] { return surface->status_text().contains(QStringLiteral("absent from both revisions")); };
			const auto ready  = wait_for([&] { return aWindow.epoch_selectors()->status_text() == QStringLiteral("Review history is ready.") && (interdiff() || absent()); },
										 "the interdiff (may be unavailable)", std::chrono::seconds{ 60 });
			wait_for([] { return false; }, "settle (expected)", std::chrono::seconds{ 2 });
			say("parity:interdiff shown=" + std::string{ ready ? "1" : "0" } + " comparing="
				+ (aWindow.epoch_selectors()->comparing_button() ? text(aWindow.epoch_selectors()->comparing_button()->text()) : std::string{ "-" })
				+ " status=" + text(aWindow.epoch_selectors()->status_text()) + " surface=" + text(surface->status_text()));
			std::ofstream between{ aOptions.Root / "parity-interdiff.jsonl" };
			for (std::size_t index = 0U; ready && index < files.size(); ++index) {
				// Each file is chosen in Files, as a reviewer does; a file the
				// two updates both lack is its own state, not a comparison.
				const auto& path = files[index].Path;
				const auto  row  = aWindow.files_drawer()->contents()->index_for_file(core::file_identity_of(path));
				aWindow.files_drawer()->contents_view()->setCurrentIndex(row);
				const auto shownHere  = [&] { return interdiff() && pathOf() == path; };
				const auto absentHere = [&] {
					return absent() && aWindow.files_drawer()->contents_view()->currentIndex() == row;
				};
				if (!wait_for([&] { return shownHere() || absentHere(); }, "the file's interdiff", std::chrono::seconds{ 60 })) {
					between << "{\"path\":" << json_text(path) << ",\"state\":\"unavailable\"}\n";
					continue;
				}
				if (!shownHere()) {
					between << "{\"path\":" << json_text(path) << ",\"state\":\"absent-both\"}\n";
					continue;
				}
				const auto& context = *surface->current_context();
				const auto  blob    = [](const std::optional<core::git_blob_oid>& aBlob) {
					return aBlob ? json_text(core::canonical_hex(*aBlob).view()) : std::string{ "null" };
				};
				between << "{\"path\":" << json_text(path) << ",\"state\":\"shown\",\"left_blob\":" << blob(context.Key.LeftBlob) << ",\"right_blob\":" << blob(context.Key.RightBlob)
						<< ",\"removed\":" << changed_lines(*surface->current_result(), core::diff_side::left)
						<< ",\"added\":" << changed_lines(*surface->current_result(), core::diff_side::right) << "}\n";
			}
			epoch_dump(aWindow, aOptions.Root, "parity-interdiff");
		}
		dump(aWindow);
	}

	/// RFC-BPR-0089. Opens the pull request on Overview, shows the Commits tab
	/// (which reads the chain's trees, through gh for a sparse review), and
	/// for each commit chooses Show only selected and then Hide selected on
	/// the second, through the tab's own context menu. For each it writes the
	/// filtered file list and, for up to `aLimit` files, the diff the review
	/// shows: its two endpoint commits, its blobs and its changed lines, into
	/// DIR/commit-filter.jsonl, which `rfc0089_commit_filter_live_course.py`
	/// compares with `git diff C^ C`. Nothing here writes to GitHub.
	void commit_filter_course(const options& aOptions, qt::workbench_window& aWindow, const std::size_t aLimit = 12U)
	{
		aWindow.resize(1300, 860);
		open_pull(aWindow, aOptions.Pull);
		require([&] { return aWindow.github_status_text() == "Pull request ready."; }, "the pull request is ready");
		require([&] { return aWindow.overview_page()->projection().has_value() && !aWindow.overview_page()->projection()->Files.empty(); }, "the overview lists the files");
		const auto whole  = aWindow.overview_page()->projection()->Files.size();
		auto*      drawer = aWindow.overview_page()->status_drawer();
		drawer->tabs()->setCurrentIndex(1);
		auto* const tab   = drawer->commits();
		const auto  ready = [&] {
			const auto& projection = tab->projection();
			return projection && !projection->Rows.empty()
				&& (projection->Trees == application::commit_filter_trees::ready || projection->Trees == application::commit_filter_trees::objects_unavailable
					|| projection->Trees == application::commit_filter_trees::limit_exceeded || projection->Trees == application::commit_filter_trees::failed);
		};
		require(ready, "the Commits tab reads the chain's trees", std::chrono::seconds{ 600 });
		say("commit-filter:status=" + text(tab->status()->text()));
		if (tab->projection()->Trees != application::commit_filter_trees::ready) {
			fail("the chain's trees are not ready: " + text(tab->status()->text()));
		}
		std::ofstream out{ aOptions.Root / "commit-filter.jsonl" };
		auto          rows = std::string{ };
		for (const auto& row : tab->projection()->Rows) {
			rows += (rows.empty() ? "" : ",") + std::string{ "{\"commit\":" } + json_text(row.Commit) + ",\"headline\":" + json_text(row.Headline) + ",\"author\":" + json_text(row.Author)
				+ ",\"files\":" + (row.Files ? std::to_string(*row.Files) : std::string{ "null" }) + ",\"role\":" + std::to_string(static_cast<int>(row.Role)) + "}";
		}
		out << "{\"kind\":\"commits\",\"whole\":" << whole << ",\"rows\":[" << rows << "]}\n";
		auto* const surface  = aWindow.comparison_surface();
		const auto  hex      = [](const core::git_commit_oid& aOid) { return json_text(core::canonical_hex(aOid).view()); };
		const auto  blob     = [](const std::optional<core::git_blob_oid>& aBlob) { return aBlob ? json_text(core::canonical_hex(*aBlob).view()) : std::string{ "null" }; };
		const auto  scenario = [&](const std::string& aName, const QString& aAction, const std::vector<std::string>& aCommits) {
			auto selection = QItemSelection{ };
			for (const auto& commit : aCommits) {
				const auto row = tab->model()->row_of(commit);
				selection.select(tab->model()->index(row), tab->model()->index(row));
			}
			tab->list()->selectionModel()->select(selection, QItemSelectionModel::ClearAndSelect);
			auto        menu   = std::unique_ptr<QMenu>{ tab->make_menu(nullptr) };
			auto* const action = menu->findChild<QAction*>(aAction);
			if (action == nullptr || !action->isEnabled()) {
				fail(aName + ": the context menu does not offer the action");
			}
			action->trigger();
			const auto filtered = [&] {
				const auto& projection = tab->projection();
				return projection && projection->FilteredFiles && aWindow.overview_page()->projection()
					&& aWindow.overview_page()->projection()->Files.size() == *projection->FilteredFiles;
			};
			require(filtered, aName + ": the filtered file set");
			wait_for([] { return false; }, "settle (expected)", std::chrono::seconds{ 1 });
			auto paths = std::vector<std::string>{ };
			for (const auto& row : aWindow.overview_page()->projection()->Files) {
				paths.push_back(row.Path);
			}
			auto files = std::string{ };
			for (const auto& path : paths) {
				files += (files.empty() ? "" : ",") + json_text(path);
			}
			const auto chip = text(aWindow.overview_page()->commit_chip()->summary()->text()) + " / " + text(aWindow.overview_page()->commit_chip()->detail()->text());
			say("commit-filter:" + aName + " files=" + std::to_string(paths.size()) + " chip=" + chip);
			aWindow.choose_modality(qt::review_modality::review);
			auto diffs = std::string{ };
			for (std::size_t index = 0U; index < paths.size() && index < aLimit; ++index) {
				const auto& path = paths[index];
				aWindow.files_drawer()->contents_view()->setCurrentIndex(aWindow.files_drawer()->contents()->index_for_file(core::file_identity_of(path)));
				const auto settled = [&] {
					const auto& context = surface->current_context();
					const auto& result  = surface->current_result();
					return context && result && result->Alignment.Key == context->Key && context->Key.File == core::file_identity_of(path);
				};
				if (!wait_for(settled, std::string{ aName }.append(" ").append(path), std::chrono::seconds{ 120 })) {
					fail(std::string{ aName }.append(": ").append(path).append(" never showed"));
				}
				const auto shown = [&] {
					const auto& context = *surface->current_context();
					const auto& result  = *surface->current_result();
					return std::string{ "\"left\":" } + (context.Key.Filter ? hex(context.Key.Filter->Left) : std::string{ "null" })
						+ ",\"right\":" + (context.Key.Filter ? hex(context.Key.Filter->Right) : std::string{ "null" }) + ",\"left_blob\":" + blob(context.Key.LeftBlob)
						+ ",\"right_blob\":" + blob(context.Key.RightBlob) + ",\"removed\":" + changed_lines(result, core::diff_side::left)
						+ ",\"added\":" + changed_lines(result, core::diff_side::right);
				};
				// RFC-BPR-0089 M3. A split file reads each shown commit's own
				// diff in turn, through the strip over it.
				auto* const strip = aWindow.split_strip();
				wait_for([&] { return strip->isVisibleTo(&aWindow); }, "a strip, if the file is split (expected for most files)", std::chrono::seconds{ 1 });
				if (!strip->isVisibleTo(&aWindow)) {
					diffs += (diffs.empty() ? "" : ",") + std::string{ "{\"path\":" } + json_text(path) + "," + shown() + "}";
					continue;
				}
				auto segments = std::string{ };
				for (std::size_t part = 0U; part < strip->parts().size(); ++part) {
					strip->parts()[part]->click();
					require([&] { return settled() && strip->parts().size() > part && strip->parts()[part]->isChecked() && strip->projection() && strip->projection()->Parts[part].Selected; },
							std::string{ aName }.append(": ").append(path).append(" diff ").append(std::to_string(part + 1U)));
					segments += (segments.empty() ? "{" : ",{") + shown() + ",\"commit\":" + json_text(strip->projection()->Parts[part].Commit) + "}";
				}
				auto hidden = std::string{ };
				for (const auto* const label : strip->hidden()) {
					hidden += (hidden.empty() ? "" : ",") + json_text(text(label->accessibleName()));
				}
				auto entry = std::string{ "{\"path\":" };
				entry.append(json_text(path)).append(",\"split\":true,\"segments\":[").append(segments).append("],\"hidden\":[").append(hidden).append("]}");
				diffs.append(diffs.empty() ? "" : ",").append(entry);
			}
			out << "{\"kind\":\"scenario\",\"name\":" << json_text(aName) << ",\"commits\":[";
			for (std::size_t index = 0U; index < aCommits.size(); ++index) {
				out << (index == 0U ? "" : ",") << json_text(aCommits[index]);
			}
			out << "],\"chip\":" << json_text(chip) << ",\"files\":[" << files << "],\"diffs\":[" << diffs << "]}\n";
			out.flush();
			aWindow.show_commits();
			aWindow.overview_page()->commit_chip()->clear_button()->click();
			require([&] { return aWindow.overview_page()->projection() && aWindow.overview_page()->projection()->Files.size() == whole; }, aName + ": Clear all filters restores Whole PR");
		};
		const auto& listed = tab->projection()->Rows;
		auto        chain  = std::vector<std::string>{ };
		for (const auto& row : listed) {
			if (row.Role != core::filter_commit_role::side) {
				chain.push_back(row.Commit);
			}
		}
		for (std::size_t index = 0U; index < chain.size(); ++index) {
			scenario("only-" + std::to_string(index + 1U), QStringLiteral("commitFilterShowOnly"), { chain[index] });
		}
		if (chain.size() >= 2U) {
			scenario("hide-2", QStringLiteral("commitFilterHide"), { chain[1] });
		}
		say("commit-filter:scenarios=" + std::to_string(chain.size() + (chain.size() >= 2U ? 1U : 0U)));
	}

	/// RFC-BPR-0089 M4 (owner decision Q1). Where a comment on a filtered
	/// diff's line goes, as the window's composition decides it with its core
	/// and as the editor says before Publish, written into
	/// DIR/filtered-comment.jsonl. A tests-enabled composition holds no
	/// publication grant, so the operator publishes exactly these placements
	/// through gh while the course waits at `at-post`; after `go-post` the
	/// course refreshes and writes the lines the threads are marked at.
	void filtered_comment_course(const options& aOptions, qt::workbench_window& aWindow)
	{
		aWindow.resize(1300, 860);
		open_pull(aWindow, aOptions.Pull);
		require([&] { return aWindow.github_status_text() == "Pull request ready."; }, "the pull request is ready");
		require([&] { return aWindow.overview_page()->projection().has_value() && !aWindow.overview_page()->projection()->Files.empty(); }, "the overview lists the files");
		auto* const drawer = aWindow.overview_page()->status_drawer();
		drawer->tabs()->setCurrentIndex(1);
		auto* const tab = drawer->commits();
		require([&] { return tab->projection() && !tab->projection()->Rows.empty() && tab->projection()->Trees == application::commit_filter_trees::ready; },
				"the Commits tab reads the chain's trees", std::chrono::seconds{ 600 });
		auto chain = std::vector<std::string>{ };
		for (const auto& row : tab->projection()->Rows) {
			if (row.Role != core::filter_commit_role::side) {
				chain.push_back(row.Commit);
			}
		}
		if (chain.size() < 2U) {
			fail("the course needs at least two chain commits");
		}
		const auto  last        = chain.back();
		auto* const surface     = aWindow.comparison_surface();
		const auto  hex         = [](const core::git_commit_oid& aOid) { return json_text(core::canonical_hex(aOid).view()); };
		const auto  gestureOnce = [&](const QString& aAction) {
			aWindow.show_commits();
			const auto row = tab->model()->row_of(last);
			tab->list()->selectionModel()->select(QItemSelection{ tab->model()->index(row), tab->model()->index(row) }, QItemSelectionModel::ClearAndSelect);
			auto        menu   = std::unique_ptr<QMenu>{ tab->make_menu(nullptr) };
			auto* const action = menu->findChild<QAction*>(aAction);
			if (action == nullptr || !action->isEnabled()) {
				fail("the context menu does not offer " + text(aAction));
			}
			action->trigger();
		};
		// [[BPR-1707]]. Made once: a gesture made while a refresh resolves the
		// comparison again applies (before, it was lost and M4 repeated it).
		const auto gesture = [&](const QString& aAction, const std::string& aShown) {
			gestureOnce(aAction);
			require([&] { return text(aWindow.overview_page()->commit_chip()->summary()->text()) == aShown; }, "the chip reads " + aShown, std::chrono::seconds{ 60 });
		};
		const auto clear = [&] {
			aWindow.show_commits();
			if (aWindow.overview_page()->commit_chip()->isVisible()) {
				aWindow.overview_page()->commit_chip()->clear_button()->click();
			}
			require([&] { return !aWindow.overview_page()->commit_chip()->isVisible(); }, "Clear all filters");
		};
		const auto openFile = [&] {
			aWindow.choose_modality(qt::review_modality::review);
			const auto file = core::file_identity_of(aOptions.Path);
			require([&] { return aWindow.files_drawer()->contents()->index_for_file(file).isValid(); }, "the file is listed");
			aWindow.files_drawer()->contents_view()->setCurrentIndex(aWindow.files_drawer()->contents()->index_for_file(file));
			require([&] {
				const auto& context = surface->current_context();
				const auto& result  = surface->current_result();
				return context && result && result->Alignment.Key == context->Key && context->Key.File == file;
			},
					"the file's diff is shown", std::chrono::seconds{ 120 });
		};
		std::ofstream out{ aOptions.Root / "filtered-comment.jsonl" };
		const auto    probe = [&](const std::string& aScenario, const core::diff_side aSide, const std::uint32_t aLine) {
			if (!surface->select_conversation_line(aSide, aLine)) {
				fail(aScenario + ": the line cannot be selected");
			}
			const auto decided = [&] {
				const auto& placed    = aWindow.filtered_comment_placement();
				const auto  selection = surface->selection();
				return placed && selection && placed->Selection == selection->PreferredLine && placed->Target.Refusal != core::filtered_comment_refusal::lines_pending;
			};
			require(decided, aScenario + ": where a comment on the line goes", std::chrono::seconds{ 120 });
			const auto& placed            = *aWindow.filtered_comment_placement();
			const auto [notice, blocking] = aWindow.filtered_comment_notice();
			const auto& filter            = surface->current_context()->Key.Filter;
			out << "{\"kind\":\"placement\",\"scenario\":" << json_text(aScenario) << ",\"side\":" << json_text(aSide == core::diff_side::left ? "LEFT" : "RIGHT")
				<< ",\"line\":" << aLine << ",\"left\":" << (filter ? hex(filter->Left) : std::string{ "null" }) << ",\"right\":" << (filter ? hex(filter->Right) : std::string{ "null" })
				<< ",\"placement\":" << static_cast<int>(placed.Target.Placement) << ",\"refusal\":" << static_cast<int>(placed.Target.Refusal)
				<< ",\"commit\":" << (placed.Target.Commit.valid() ? hex(placed.Target.Commit) : std::string{ "null" })
				<< ",\"target_side\":" << json_text(placed.Target.Side == core::diff_side::left ? "LEFT" : "RIGHT") << ",\"target_line\":" << placed.Target.Line
				<< ",\"notice\":" << json_text(text(notice)) << ",\"blocks\":" << (blocking ? "true" : "false") << "}\n";
			out.flush();
			say("filtered-comment:" + aScenario + " " + (aSide == core::diff_side::left ? "LEFT " : "RIGHT ") + std::to_string(aLine + 1U) + " -> placement=" + std::to_string(static_cast<int>(placed.Target.Placement))
				+ " line=" + std::to_string(placed.Target.Line + 1U) + " notice=" + text(notice));
		};
		const auto marks = [&](const std::string& aScenario) {
			wait_for([] { return false; }, "settle (expected)", std::chrono::seconds{ 3 });
			const auto lines = [&](const core::diff_side aSide) {
				auto result = std::string{ };
				for (const auto& mark : surface->line_marks(aSide)) {
					if (!mark.Draft) {
						result += (result.empty() ? "" : ",") + std::to_string(mark.Line);
					}
				}
				return result;
			};
			out << "{\"kind\":\"marks\",\"scenario\":" << json_text(aScenario) << ",\"right\":[" << lines(core::diff_side::right) << "],\"left\":[" << lines(core::diff_side::left) << "]}\n";
			out.flush();
			say("filtered-comment:marks " + aScenario + " right=[" + lines(core::diff_side::right) + "] left=[" + lines(core::diff_side::left) + "]");
		};

		// The last commit hidden: the file's diff ends at the commit before it.
		gesture(QStringLiteral("commitFilterHide"), std::to_string(chain.size() - 1U) + " of " + std::to_string(chain.size()) + " commits shown");
		openFile();
		probe("hide-last", core::diff_side::right, 14U);
		probe("hide-last", core::diff_side::right, 4U);
		probe("hide-last", core::diff_side::right, 9U);
		// Only the last commit: the diff's left side is the commit before it.
		clear();
		gesture(QStringLiteral("commitFilterShowOnly"), "1 of " + std::to_string(chain.size()) + " commits shown");
		openFile();
		probe("only-last", core::diff_side::left, 14U);
		probe("only-last", core::diff_side::left, 9U);
		probe("only-last", core::diff_side::left, 12U);
		clear();
		checkpoint(aOptions.Root, "post", "placements written");

		// The status already reads ready before the refresh lands, so the
		// course lets it settle before it waits for the refreshed state.
		aWindow.github_refresh_action()->trigger();
		wait_for([] { return false; }, "the refresh settles (expected)", std::chrono::seconds{ 15 });
		require([&] { return aWindow.github_status_text() == "Pull request ready."; }, "the refreshed pull request is ready");
		require([&] { return tab->projection() && tab->projection()->Trees == application::commit_filter_trees::ready; }, "the trees after the refresh", std::chrono::seconds{ 600 });
		gesture(QStringLiteral("commitFilterHide"), std::to_string(chain.size() - 1U) + " of " + std::to_string(chain.size()) + " commits shown");
		openFile();
		marks("hide-last");
		clear();
		openFile();
		marks("whole");
		dump(aWindow);
	}

	/// [[BPR-1735]]. Where a comment on a Whole PR line goes, as the window's
	/// composition places it with its core from GitHub's own diff (the merge
	/// base to the head, read from the review's objects), and what the editor
	/// says before Publish, written into DIR/whole-pr-comment.jsonl. A line
	/// the core places on itself shows no placement; one outside every hunk
	/// shows the file comment. A tests-enabled composition holds no
	/// publication grant, so the operator publishes exactly these placements
	/// through gh while the course waits at `at-post`.
	void whole_pr_comment_course(const options& aOptions, qt::workbench_window& aWindow)
	{
		aWindow.resize(1300, 860);
		open_pull(aWindow, aOptions.Pull);
		require([&] { return aWindow.github_status_text() == "Pull request ready."; }, "the pull request is ready");
		require([&] { return aWindow.overview_page()->projection().has_value() && !aWindow.overview_page()->projection()->Files.empty(); }, "the overview lists the files");
		aWindow.choose_modality(qt::review_modality::review);
		auto* const surface = aWindow.comparison_surface();
		const auto  file    = core::file_identity_of(aOptions.Path);
		require([&] { return aWindow.files_drawer()->contents()->index_for_file(file).isValid(); }, "the file is listed");
		aWindow.files_drawer()->contents_view()->setCurrentIndex(aWindow.files_drawer()->contents()->index_for_file(file));
		require([&] {
			const auto& context = surface->current_context();
			const auto& result  = surface->current_result();
			return context && result && result->Alignment.Key == context->Key && context->Key.File == file && !context->Key.Filter;
		},
				"the file's Whole PR diff is shown", std::chrono::seconds{ 120 });
		std::ofstream out{ aOptions.Root / "whole-pr-comment.jsonl" };
		const auto    probe = [&](const std::uint32_t aLine, const bool aOffDiff) {
			if (!surface->select_conversation_line(core::diff_side::right, aLine)) {
				fail("line " + std::to_string(aLine + 1U) + " cannot be selected");
			}
			const auto placed = [&] {
				const auto& shown     = aWindow.filtered_comment_placement();
				const auto  selection = surface->selection();
				return shown && selection && shown->Selection == selection->PreferredLine;
			};
			if (aOffDiff) {
				require(placed, "where a comment on line " + std::to_string(aLine + 1U) + " goes", std::chrono::seconds{ 120 });
			} else {
				// GitHub's diff is read by now: no placement is the line itself.
				wait_for([] { return false; }, "settle (expected)", std::chrono::seconds{ 3 });
			}
			const auto [notice, blocking] = aWindow.filtered_comment_notice();
			const auto& shown             = aWindow.filtered_comment_placement();
			const auto  target            = placed() ? std::optional{ shown->Target } : std::nullopt;
			out << "{\"kind\":\"placement\",\"line\":" << aLine << ",\"placement\":" << (target ? std::to_string(static_cast<int>(target->Placement)) : std::string{ "null" })
				<< ",\"refusal\":" << (target ? std::to_string(static_cast<int>(target->Refusal)) : std::string{ "null" })
				<< ",\"commit\":" << (target && target->Commit.valid() ? json_text(core::canonical_hex(target->Commit).view()) : std::string{ "null" })
				<< ",\"notice\":" << json_text(text(notice)) << ",\"blocks\":" << (blocking ? "true" : "false") << "}\n";
			out.flush();
			say("whole-pr-comment:RIGHT " + std::to_string(aLine + 1U) + " -> " + (target ? "placement=" + std::to_string(static_cast<int>(target->Placement)) : std::string{ "line comment" })
				+ " notice=" + text(notice));
		};
		probe(59U, true);
		probe(13U, true);
		probe(12U, false);
		checkpoint(aOptions.Root, "post", "placements written");
		dump(aWindow);
	}

	/// RFC-BPR-0089 M3, AC06. Opens the pull request, marks `--path` read in
	/// Review (a local receipt only), hides the chain's last commit, and waits
	/// at `at-push` for the operator's force push. After `go-push` it
	/// refreshes and writes, into DIR/force-push.jsonl, the rows, the chip and
	/// the rematch offers, whether the receipt is still read, and after the
	/// reviewer's choice of the chip's offer the rows and the chip again.
	/// Nothing here writes to GitHub.
	void force_push_course(const options& aOptions, qt::workbench_window& aWindow)
	{
		aWindow.resize(1300, 860);
		open_pull(aWindow, aOptions.Pull);
		require([&] { return aWindow.github_status_text() == "Pull request ready."; }, "the pull request is ready");
		auto* const drawer = aWindow.overview_page()->status_drawer();
		auto* const tab    = drawer->commits();
		auto* const chip   = aWindow.overview_page()->commit_chip();
		const auto  trees  = [&] {
			drawer->tabs()->setCurrentIndex(1);
			return tab->projection() && !tab->projection()->Rows.empty() && tab->projection()->Trees == application::commit_filter_trees::ready;
		};
		require(trees, "the Commits tab reads the chain's trees", std::chrono::seconds{ 600 });
		std::ofstream out{ aOptions.Root / "force-push.jsonl" };
		const auto    rows = [&] {
			auto result = std::string{ };
			for (const auto& row : tab->projection()->Rows) {
				result += (result.empty() ? "" : ",") + std::string{ "{\"commit\":" } + json_text(row.Commit) + ",\"state\":" + std::to_string(static_cast<int>(row.State)) + "}";
			}
			return "[" + result + "]";
		};
		const auto chipText = [&] { return json_text(text(chip->summary()->text()) + " / " + text(chip->detail()->text())); };

		// A Whole PR receipt before anything moves.
		const auto path = core::file_identity_of(aOptions.Path);
		const auto read = [&] { return aWindow.read_action()->text() == QStringLiteral("Mark &unread"); };
		const auto open = [&] {
			aWindow.choose_modality(qt::review_modality::review);
			require([&] { return aWindow.files_drawer()->contents()->index_for_file(path).isValid(); }, "the receipt's file is listed");
			aWindow.files_drawer()->contents_view()->setCurrentIndex(aWindow.files_drawer()->contents()->index_for_file(path));
			require([&] {
				const auto& context = aWindow.comparison_surface()->current_context();
				return context && context->Key.File == path && aWindow.read_action()->isEnabled();
			},
					"the receipt's file is shown");
		};
		open();
		const auto readBefore = read();
		if (!readBefore) {
			aWindow.read_action()->trigger();
		}
		require(read, "the receipt's file is read");
		aWindow.show_commits();
		require(trees, "the Commits tab again");
		const auto last = tab->projection()->Rows.back().Commit;
		tab->list()->selectionModel()->select(tab->model()->index(tab->model()->row_of(last)), QItemSelectionModel::ClearAndSelect);
		{
			auto        menu   = std::unique_ptr<QMenu>{ tab->make_menu(nullptr) };
			auto* const action = menu->findChild<QAction*>(QStringLiteral("commitFilterHide"));
			if (action == nullptr || !action->isEnabled()) {
				fail("Hide selected is not offered for the last commit");
			}
			action->trigger();
		}
		require([&] { return tab->projection()->Status == core::commit_filter_status::active; }, "the last commit is hidden");
		out << "{\"kind\":\"before\",\"hidden\":" << json_text(last) << ",\"rows\":" << rows() << ",\"chip\":" << chipText() << "}\n";
		out.flush();
		say("force-push:hidden " + last + " chip=" + text(chip->summary()->text()));
		checkpoint(aOptions.Root, "push", "{\"hidden\":" + json_text(last) + "}");

		aWindow.github_refresh_action()->trigger();
		const auto offered = [&] {
			const auto& projection = tab->projection();
			return trees() && projection->Gone.size() == 1U && !projection->Rematches.empty() && projection->Rematches.front().Basis == core::filter_rematch_basis::same_change
				&& !chip->rematch_button()->isHidden();
		};
		const auto sameChange = wait_for(offered, "the same-change offer after the push", std::chrono::seconds{ 600 });
		auto       offers     = std::string{ };
		for (const auto& offer : tab->projection()->Rematches) {
			offers += (offers.empty() ? "" : ",") + std::string{ "{\"gone\":" } + json_text(offer.Gone) + ",\"candidate\":" + json_text(offer.Candidate) + ",\"basis\":" + std::to_string(static_cast<int>(offer.Basis)) + "}";
		}
		auto gone = std::string{ };
		for (const auto& entry : tab->projection()->Gone) {
			gone += (gone.empty() ? "" : ",") + json_text(entry.ShortCommit);
		}
		const auto shownBefore = tab->projection()->Status;
		open();
		const auto kept = wait_for(read, "the receipt after the push", std::chrono::seconds{ 60 });
		aWindow.show_commits();
		out << "{\"kind\":\"pushed\",\"same_change\":" << (sameChange ? "true" : "false") << ",\"rows\":" << rows() << ",\"gone\":[" << gone << "],\"rematches\":[" << offers
			<< "],\"status\":" << static_cast<int>(shownBefore) << ",\"chip\":" << chipText() << ",\"button\":" << json_text(text(chip->rematch_button()->text()))
			<< ",\"receipt_kept\":" << (kept ? "true" : "false") << "}\n";
		out.flush();
		say("force-push:offered " + text(chip->rematch_button()->text()) + " chip=" + text(chip->detail()->text()));
		if (!sameChange) {
			fail("no same-change offer after the push");
		}
		chip->rematch_button()->click();
		require([&] { return tab->projection()->Gone.empty() && tab->projection()->Rematches.empty() && tab->projection()->Status == core::commit_filter_status::active; },
				"the offer is applied");
		out << "{\"kind\":\"rematched\",\"rows\":" << rows() << ",\"chip\":" << chipText() << "}\n";
		out.flush();
		say("force-push:rematched chip=" + text(chip->summary()->text()));
	}

	/// [[BPR-1692]]. Opens the pull request on Overview and waits until the
	/// head's `.gitattributes` are read (or say why not). Writes Whole PR's
	/// listed files, the generated row and the heading, then for each commit
	/// Show only selected and Hide selected on the second, and Clear all
	/// filters, the same again, and the Files drawer's walk in Review, into
	/// DIR/generated.jsonl, which `rfc0089_commit_filter_live_course.py
	/// --generated` compares with `git check-attr --source <head>`. Nothing
	/// here writes to GitHub.
	void generated_course(const options& aOptions, qt::workbench_window& aWindow)
	{
		aWindow.resize(1300, 860);
		open_pull(aWindow, aOptions.Pull);
		require([&] { return aWindow.github_status_text() == "Pull request ready."; }, "the pull request is ready");
		const auto* const page = aWindow.overview_page();
		require([&] { return page->projection().has_value() && page->projection()->GeneratedAttributes != application::generated_attributes_read::pending; },
				"the head's .gitattributes are read", std::chrono::seconds{ 600 });
		std::ofstream out{ aOptions.Root / "generated.jsonl" };
		const auto    record = [&](const std::string& aName) {
			wait_for([] { return false; }, "settle (expected)", std::chrono::seconds{ 1 });
			const auto& projection = *page->projection();
			auto        files      = std::string{ };
			for (const auto& row : projection.Files) {
				files += (files.empty() ? "" : ",") + json_text(row.Path);
			}
			auto generated = std::string{ };
			for (const auto& row : page->generated_row()->rows()) {
				generated += (generated.empty() ? "" : ",") + json_text(row.Path) + ":" + std::to_string(static_cast<int>(row.Reason));
			}
			out << "{\"kind\":\"view\",\"name\":" << json_text(aName) << ",\"attributes\":" << static_cast<int>(projection.GeneratedAttributes)
				<< ",\"heading\":" << json_text(text(page->files_heading()->text())) << ",\"row\":" << json_text(text(page->generated_row()->toggle()->text()))
				<< ",\"files\":[" << files << "],\"generated\":{" << generated << "}}\n";
			out.flush();
			say("generated:" + aName + " files=" + std::to_string(projection.Files.size()) + " set-aside=" + std::to_string(page->generated_row()->rows().size())
				+ " heading=" + text(page->files_heading()->text()));
		};
		record("whole");
		aWindow.choose_modality(qt::review_modality::review);
		require([&] { return aWindow.files_drawer()->contents()->rowCount() == static_cast<int>(page->projection()->Files.size()); }, "the Files drawer lists the same files");
		auto walk = std::string{ };
		for (auto row = 0; row < aWindow.files_drawer()->contents()->rowCount(); ++row) {
			walk += (walk.empty() ? "" : ",")
				+ json_text(aWindow.files_drawer()->contents()->data(aWindow.files_drawer()->contents()->index(row, 0), Qt::DisplayRole).toString().toStdString());
		}
		out << "{\"kind\":\"walk\",\"paths\":[" << walk << "]}\n";
		aWindow.show_commits();
		auto* drawer = aWindow.overview_page()->status_drawer();
		drawer->tabs()->setCurrentIndex(1);
		auto* const tab = drawer->commits();
		require([&] { return tab->projection() && !tab->projection()->Rows.empty() && tab->projection()->Trees == application::commit_filter_trees::ready; },
				"the Commits tab reads the chain's trees", std::chrono::seconds{ 600 });
		const auto whole    = page->projection()->CommitFilterComparisonFiles.value_or(page->projection()->Files.size());
		const auto scenario = [&](const std::string& aName, const QString& aAction, const std::vector<std::string>& aCommits) {
			auto selection = QItemSelection{ };
			for (const auto& commit : aCommits) {
				const auto row = tab->model()->row_of(commit);
				selection.select(tab->model()->index(row), tab->model()->index(row));
			}
			tab->list()->selectionModel()->select(selection, QItemSelectionModel::ClearAndSelect);
			auto        menu   = std::unique_ptr<QMenu>{ tab->make_menu(nullptr) };
			auto* const action = menu->findChild<QAction*>(aAction);
			if (action == nullptr || !action->isEnabled()) {
				fail(aName + ": the context menu does not offer the action");
			}
			action->trigger();
			require([&] { return tab->projection() && tab->projection()->FilteredFiles && page->projection() && page->projection()->Files.size() == *tab->projection()->FilteredFiles; },
					aName + ": the filtered file set");
			record(aName);
			aWindow.overview_page()->commit_chip()->clear_button()->click();
			require([&] { return !tab->projection()->CommitFiltered; }, aName + ": Clear all filters");
		};
		auto chain = std::vector<std::string>{ };
		for (const auto& row : tab->projection()->Rows) {
			if (row.Role != core::filter_commit_role::side) {
				chain.push_back(row.Commit);
			}
		}
		out << "{\"kind\":\"commits\",\"whole\":" << whole << ",\"chain\":[";
		for (std::size_t index = 0U; index < chain.size(); ++index) {
			out << (index == 0U ? "" : ",") << json_text(chain[index]);
		}
		out << "]}\n";
		for (std::size_t index = 0U; index < chain.size(); ++index) {
			scenario("only-" + std::to_string(index + 1U), QStringLiteral("commitFilterShowOnly"), { chain[index] });
		}
		if (chain.size() >= 2U) {
			scenario("hide-2", QStringLiteral("commitFilterHide"), { chain[1] });
		}
		record("cleared");
	}

	void observer_course(const options& aOptions, qt::workbench_window& aWindow)
	{
		open_pull(aWindow, aOptions.Pull);
		require([&] { return aWindow.add_queue_rule_action() != nullptr && aWindow.queue_rule_kind_selector() != nullptr; }, "queue controls exist");
		const std::vector<core::observer_rule> rules{
			{ .Kind = core::observer_rule_kind::repository, .Pattern = "MikeMarcin/BPR-Test" },
			{ .Kind = core::observer_rule_kind::author, .Pattern = aOptions.Author },
			{ .Kind = core::observer_rule_kind::path, .Pattern = aOptions.Path },
		};
		const auto enrolled = [&](const core::observer_rule& aRule) -> std::optional<core::queue_item> {
			auto* const landing = aWindow.queue_landing();
			for (int row = 0; row < landing->rowCount(); ++row) {
				const auto item = landing->item_at(landing->index(row));
				if (item && item->Ref.Number == aOptions.Pull && item->Membership.MatchedRule && item->Membership.Rule == aRule) {
					return item;
				}
			}
			return std::nullopt;
		};
		for (const auto& rule : rules) {
			const auto kind     = std::string{ core::name(rule.Kind) };
			auto*      selector = aWindow.queue_rule_kind_selector();
			selector->setCurrentIndex(selector->findData(static_cast<int>(rule.Kind)));
			aWindow.queue_rule_pattern_editor()->setText(QString::fromStdString(rule.Pattern));
			require([&] { return aWindow.add_queue_rule_action()->isEnabled(); }, kind + " rule can be added");
			aWindow.add_queue_rule_action()->trigger();
			require([&] { return enrolled(rule).has_value(); }, "#" + std::to_string(aOptions.Pull) + " enrolled by the " + kind + " rule");
			const auto item  = *enrolled(rule);
			const auto facts = "{\"rule\":\"" + kind + "\",\"pattern\":\"" + rule.Pattern + "\",\"ref\":\"" + item.Ref.Host + "/" + item.Ref.Repository + "#" + std::to_string(item.Ref.Number)
				+ "\",\"account\":\"" + item.Ref.Account + "\",\"role\":\"" + std::string{ core::name(item.Membership.Role) } + "\",\"authored\":" + (item.Membership.Authored ? "true" : "false")
				+ ",\"requested\":" + (item.Membership.Requested ? "true" : "false") + ",\"rows\":" + std::to_string(aWindow.queue_landing()->rowCount()) + "}";
			checkpoint(aOptions.Root, "enrolled-" + kind, facts);
			aWindow.remove_queue_rule_action()->trigger();
			require([&] { return !enrolled(rule).has_value() && !aWindow.remove_queue_rule_action()->isEnabled(); }, kind + " rule removed");
			checkpoint(aOptions.Root, "removed-" + kind, "{\"rule\":\"" + kind + "\",\"rows\":" + std::to_string(aWindow.queue_landing()->rowCount()) + "}");
		}
	}
	/// RFC-BPR-0099 AC08, RFC-BPR-0105 AC08. One window, one session: the
	/// course opens each `--reads` pull request in turn (on the first it asks
	/// the installed agent at `--agent` one question from the Agent tab, and
	/// it shows each one's Tour tab), then on `--pull` writes a two-stop tour
	/// as an author does (Prepare review tour, the selected lines, Add stop,
	/// the stop's own Accept), waits at `at-push` while the operator pushes a
	/// commit that leaves stop 2 at an earlier version, refreshes, prepares
	/// the publication and presses Publish, then opens `--approve` and
	/// presses Approve. It writes what the panel, the head and the review
	/// page showed at every change into DIR/live-session.jsonl.
	///
	/// Publishing needs the author's authorization, and here the course is
	/// the author: it authorizes only through the window's own Publish and
	/// Approve, and answers a question those raise as a person would (logged
	/// word for word). The composition issues the one-use grant that gesture
	/// issues in a shipped build; only `DesignatedLivePublication` lets a
	/// tests-enabled build compose the publishing connection, and only for
	/// MikeMarcin/BPR-Test.
	void live_session_course(const options& aOptions, qt::workbench_window& aWindow)
	{
		aWindow.resize(1400, 900);
		std::ofstream out{ aOptions.Root / "live-session.jsonl", std::ios::app };
		const auto    record = [&](const std::string& aKind, const std::string& aFacts) {
			out << "{\"kind\":" << json_text(aKind) << "," << aFacts << "}\n";
			out.flush();
			say("live-session:" + aKind + " " + aFacts);
		};
		const auto ready = [&](const int aPull) {
			open_pull(aWindow, aPull);
			if (!wait_for([&] { return aWindow.github_status_text() == "Pull request ready." && aWindow.overview_page()->projection().has_value() && static_cast<int>(aWindow.overview_page()->projection()->Number.value()) == aPull; }, "#" + std::to_string(aPull) + " is ready", std::chrono::seconds{ 240 })) {
				dump(aWindow);
				say("dump:projection=" + std::string{ aWindow.overview_page()->projection().has_value() ? std::to_string(aWindow.overview_page()->projection()->Number.value()) : std::string{ "none" } });
				aWindow.grab().save(QString::fromStdString((aOptions.Root / ("not-ready-" + std::to_string(aPull) + ".png")).string()));
				fail("#" + std::to_string(aPull) + " never became ready");
			}
			aWindow.choose_modality(qt::review_modality::review);
		};
		const auto showTray = [&](const QString& aName) {
			for (int index = 0; index < aWindow.tray_tabs()->count(); ++index) {
				if (aWindow.tray_tabs()->accessibleTabName(index) == aName) {
					aWindow.tray_tabs()->setCurrentIndex(index);
					return true;
				}
			}
			return false;
		};

		// 1. The reads: a session of several pull requests, agent and tour.
		auto opened = 0;
		for (const auto pull : aOptions.Reads) {
			ready(pull);
			++opened;
			const auto tour = showTray(QStringLiteral("Tour"));
			wait_for([] { return false; }, "a reader's look (expected)", std::chrono::seconds{ 3 });
			record("read", "\"pull\":" + std::to_string(pull) + ",\"tour_tab\":" + (tour ? "true" : "false") + ",\"status\":" + json_text(aWindow.github_status_text()));
			if (opened == 1 && !aOptions.Agent.empty()) {
				aWindow.agent_programs()->set_editor([&](const core::agent_entry& aStart, QWidget*) -> std::optional<core::agent_entry> {
					auto entry    = aStart;
					entry.Program = aOptions.Agent;
					entry.Model   = "haiku";
					return entry;
				});
				auto*      panel = aWindow.agent_panel();
				const auto id    = QVariant::fromValue<qulonglong>(core::entry_profile_id(core::agent_protocol::claude_stream_json, 1U).value());
				require([&] {
					if (panel->profile_selector()->findData(id) < 0) {
						aWindow.agent_programs()->add_agent(core::setup_agent::claude_code);
					}
					return panel->profile_selector()->findData(id) >= 0;
				},
						"the installed agent is offered", std::chrono::seconds{ 60 });
				panel->profile_selector()->setCurrentIndex(panel->profile_selector()->findData(id));
				aWindow.settings()->hide();
				aWindow.choose_modality(qt::review_modality::review);
				showTray(QStringLiteral("Agent"));
				auto* const tab    = aWindow.agent_tab();
				const auto  before = tab->turn_count();
				ready_to_ask(aOptions, aWindow, QVariant::fromValue<qulonglong>(core::entry_profile_id(core::agent_protocol::claude_stream_json, 1U).value()), QStringLiteral("Claude"), "live-session");
				ask_typed(*tab, QStringLiteral("In one sentence, what does this pull request change? Do not use any tools."));
				require([&] { return tab->turn_count() == before + 1U; }, "the turn starts", std::chrono::seconds{ 120 });
				require([&] { return tab->state() != qt::agent_tab_state::working && tab->turn_outcome(before).has_value(); }, "the agent answers", std::chrono::seconds{ 300 });
				record("agent", "\"pull\":" + std::to_string(pull) + ",\"outcome\":" + json_text(core::stable_name(*tab->turn_outcome(before))) + ",\"footer\":" + json_text(text(tab->turn_footer(before))) + ",\"answer_head\":" + json_text(text(tab->turn_answer(before).left(300))));
			}
		}

		// 2. The author's tour on --pull.
		ready(aOptions.Pull);
		++opened;
		auto* const editor = aWindow.tour_editor();
		require([&] { return aWindow.prepare_tour_action()->isEnabled() && !editor->shown().Loading; }, "Prepare review tour is offered", std::chrono::seconds{ 120 });
		aWindow.prepare_tour_action()->trigger();
		require([&] { return editor->shown().Draft != nullptr; }, "the tour draft opens", std::chrono::seconds{ 60 });
		const auto saved = [&] {
			require([&] { const auto& p = editor->shown(); return p.Draft && !p.Saving && p.SavedRevision == p.Draft->Revision; }, "the tour is saved");
		};
		const auto selectLines = [&](const std::string& aPath, const std::uint32_t aFirst, const std::uint32_t aLast) {
			auto* const surface = aWindow.comparison_surface();
			const auto  file    = core::file_identity_of(aPath);
			require([&] { return aWindow.files_drawer()->contents()->index_for_file(file).isValid(); }, aPath + " is listed");
			aWindow.files_drawer()->contents_view()->setCurrentIndex(aWindow.files_drawer()->contents()->index_for_file(file));
			require([&] { return surface->current_result() && surface->current_context() && surface->current_context()->Key.File == file && surface->current_semantic_index() && !surface->geometry_pending(); }, aPath + " is shown", std::chrono::seconds{ 120 });
			if (!surface->select_conversation_line(core::diff_side::right, aFirst)) {
				fail("line " + std::to_string(aFirst + 1U) + " of " + aPath + " cannot be selected");
			}
			auto* const pane = surface->right_pane();
			pane->setFocus();
			auto cursor = pane->textCursor();
			cursor.setPosition(pane->document()->findBlockByNumber(static_cast<int>(aFirst)).position());
			cursor.setPosition(pane->document()->findBlockByNumber(static_cast<int>(aLast)).position() + 1, QTextCursor::KeepAnchor);
			pane->setTextCursor(cursor);
			const auto range = surface->selected_source_range();
			if (!range || range->first.Line != aFirst || range->second.Line != aLast) {
				fail("the selection on " + aPath + " is not lines " + std::to_string(aFirst + 1U) + "-" + std::to_string(aLast + 1U));
			}
		};
		selectLines(aOptions.Path, aOptions.FirstStop, aOptions.FirstStop + 1U);
		aWindow.add_tour_stop_action()->trigger();
		editor->stop_title()->setPlainText(QStringLiteral("Bound the doubling"));
		editor->stop_body()->setPlainText(QStringLiteral("These lines carry the change; the rest of the file follows from them."));
		saved();
		selectLines(aOptions.Second, aOptions.SecondStop, aOptions.SecondStop + 1U);
		aWindow.add_tour_stop_action()->trigger();
		editor->stop_title()->setPlainText(QStringLiteral("The helper beside it"));
		editor->stop_body()->setPlainText(QStringLiteral("Read these lines with stop 1: they use the same bound."));
		saved();
		const auto stopStates = [&] {
			auto        result = std::string{ };
			const auto& draft  = editor->shown().Draft;
			for (const auto& stop : draft->Stops) {
				result += (result.empty() ? "" : ",") + std::string{ "{\"title\":" } + json_text(stop.Title) + ",\"accepted\":" + (core::tour_stop_accepted(*draft, stop) ? "true" : "false")
					+ ",\"need\":" + std::to_string(static_cast<int>(core::tour_stop_accept_need(*draft, stop))) + ",\"reason\":" + json_text(core::stable_name(core::decide_tour_stop_acceptance(*draft, stop).Reason)) + ",\"commit\":" + json_text(stop.Original ? std::string{ core::canonical_hex(stop.Original->Commit).view() } : std::string{ }) + "}";
			}
			return "[" + result + "]";
		};
		// The stop's own Accept, as the author presses it.
		const auto acceptAll = [&] {
			aWindow.open_tour_tab();
			const auto count = editor->shown().Draft->Stops.size();
			for (std::size_t row = 0; row < count; ++row) {
				const auto id = editor->shown().Draft->Stops.at(row).Id;
				editor->go_to_stop(id);
				const auto selected = [&] { return editor->selected_stop() && editor->selected_stop()->Id == id; };
				require(selected, "the requested stop is open");
				const auto accepted = [&] { return selected() && core::tour_stop_accepted(*editor->shown().Draft, *editor->selected_stop()); };
				if (accepted()) {
					continue;
				}
				auto* const accept = editor->accept_button();
				record("accept", "\"stop\":" + std::to_string(row + 1) + ",\"enabled\":" + (accept->isEnabled() ? "true" : "false") + ",\"visible\":" + (accept->isVisible() ? "true" : "false") + ",\"text\":" + json_text(text(accept->text())) + ",\"reason\":" + json_text(text(editor->accept_reason()->text())));
				require([&] { return selected() && accept->isVisible() && accept->isEnabled(); }, "Accept is offered for the selected stop");
				accept->click();
				require(accepted, "the selected stop is accepted");
				saved();
			}
			record("stops", "\"stops\":" + stopStates());
		};
		acceptAll();
		if (aOptions.Navigation) {
			const auto& draft = *editor->shown().Draft;
			if (draft.Stops.size() != 2U || !std::ranges::all_of(draft.Stops, [&](const core::tour_stop& aStop) {
					return core::tour_stop_accepted(draft, aStop) && aStop.Original && aStop.Original->Commit == draft.Head;
				})) {
				fail("navigation requires two accepted stops at the original head");
			}
			record("navigation", "\"stops\":" + stopStates());
		} else {
			const auto head   = [&] { return std::string{ core::canonical_hex(editor->shown().Draft->ObservedHead.value_or(editor->shown().Draft->Head)).view() }; };
			const auto before = head();
			checkpoint(aOptions.Root, "push", "{\"head\":" + json_text(before) + "}");

			// 3. After the push, as the author refreshes.
			aWindow.github_refresh_action()->trigger();
			require([&] { return editor->shown().Draft && head() != before && !editor->shown().Loading; }, "the tour sees the new head", std::chrono::seconds{ 300 });
			// The window checks a stop against the displayed comparison. Open
			// each place as in application_review_tour_publication_push.
			const auto show = [&](const std::size_t aIndex, const std::string& aPath) {
				aWindow.open_tour_tab();
				editor->go_to_stop(editor->shown().Draft->Stops.at(aIndex).Id);
				editor->trigger(qt::tour_editor_action::navigate_stop);
				const auto        file    = core::file_identity_of(aPath);
				const auto* const surface = aWindow.comparison_surface();
				require([&] {
					const auto& context = surface->current_context();
					const auto& result  = surface->current_result();
					return context && result && result->Alignment.Key == context->Key && context->Key.File == file
						&& surface->current_semantic_index() && !surface->geometry_pending();
				},
						"the stop opens " + aPath, std::chrono::seconds{ 120 });
			};
			show(1U, aOptions.Second);
			show(0U, aOptions.Path);
			const auto compared = [&] {
				const auto& draft = editor->shown().Draft;
				return draft && std::ranges::none_of(draft->Stops, [&](const core::tour_stop& aStop) { return core::decide_tour_stop_acceptance(*draft, aStop).Reason == core::tour_acceptance_reason::unchecked; });
			};
			const auto checked = wait_for(compared, "the stops are compared at the new head", std::chrono::seconds{ 240 });
			record("compared", std::string{ "\"compared\":" } + (checked ? "true" : "false"));
			record("pushed", "\"head\":" + json_text(head()) + ",\"stops\":" + stopStates());
			if (!checked) {
				fail("a stop was not compared with the new head");
			}
			acceptAll();
		}
		// 4. Prepare and Publish.
		aWindow.open_tour_tab();
		aWindow.tour_editor()->show_publication(true);
		const auto find   = [&](const char* aName) { return editor->findChild<QPushButton*>(QString::fromUtf8(aName)); };
		auto*      status = editor->findChild<QLabel*>(QStringLiteral("tourPublicationStatus"));
		auto*      form   = editor->findChild<QLabel*>(QStringLiteral("tourPublicationForm"));
		const auto panel  = [&] {
			auto repairs = std::string{ };
			for (auto* const reason : editor->findChildren<QLabel*>()) {
				if (reason->objectName().startsWith(QStringLiteral("tourRepairReason")) && reason->isVisibleTo(editor)) {
					repairs += (repairs.empty() ? "" : ",") + json_text(text(reason->accessibleName()));
				}
			}
			return "\"status\":" + json_text(text(status->text())) + ",\"form\":" + json_text(text(form->text())) + ",\"publish_enabled\":" + (find("tourPublish") && find("tourPublish")->isEnabled() ? "true" : "false")
				+ ",\"repairs\":[" + repairs + "]";
		};
		find("tourPreparePublication")->click();
		if (!wait_for([&] { return find("tourPublish")->isEnabled(); }, "Publish is offered", std::chrono::seconds{ 180 })) {
			record("not-publishable", panel() + ",\"stops\":" + stopStates());
			aWindow.grab().save(QString::fromStdString((aOptions.Root / "tour-not-publishable.png").string()));
			fail("Publish was never offered");
		}
		record("prepared", panel());
		// Both stops were written before the push. Stop 1's lines are the
		// same at the new head and inside its diff, so the author keeps the
		// tour to one review for it: Keep it to one review instead, then
		// Re-pin to current head on stop 1, and prepares again. Stop 2's lines
		// are no longer in the diff and stay at the earlier version.
		if (aOptions.ConversationStops) {
			if (aOptions.FirstStop != 28U || aOptions.SecondStop != 20U || !form->text().contains(QStringLiteral("Every stop goes as its own conversation comment.")) || !form->text().contains(QStringLiteral("Stop 1 sits outside")) || !status->text().contains(QStringLiteral("non-atomic"))) {
				fail("the off-hunk check needs the explicit conversation plan with stop 1 outside the patch");
			}
		} else if (aOptions.Navigation && (!editor->publication_shown().KeepOneReview.empty() || !form->text().contains(QStringLiteral("All two stops go in one review.")))) {
			fail("a navigation check needs both stops in one review");
		}
		if (!aOptions.Navigation && !form->text().contains(QStringLiteral("one review"))) {
			auto* const keep = editor->findChild<QPushButton*>(QStringLiteral("tourKeepOneReview"));
			if (keep != nullptr && keep->isVisible() && !keep->isChecked()) {
				keep->click();
			}
			const auto stop1  = editor->shown().Draft->Stops.front().Id;
			auto*      repin  = static_cast<QPushButton*>(nullptr);
			const auto offers = [&] {
				repin = editor->findChild<QPushButton*>(QStringLiteral("tourRepin%1").arg(stop1.value()));
				return repin != nullptr && repin->isVisibleTo(editor) && repin->isEnabled();
			};
			if (!wait_for(offers, "Re-pin to current head on stop 1", std::chrono::seconds{ 60 })) {
				record("no-repin", panel() + ",\"keep\":" + (keep != nullptr && keep->isVisible() ? "true" : "false"));
				aWindow.grab().save(QString::fromStdString((aOptions.Root / "tour-no-repin.png").string()));
				fail("stop 1 offers no re-pin");
			}
			repin->click();
			saved();
			if (keep != nullptr && keep->isChecked()) {
				keep->click();
			}
			record("repinned", "\"stops\":" + stopStates());
			acceptAll();
			find("tourPreparePublication")->click();
			if (!wait_for([&] { return find("tourPublish")->isEnabled(); }, "Publish is offered again", std::chrono::seconds{ 180 })) {
				record("not-publishable", panel() + ",\"stops\":" + stopStates());
				fail("Publish was never offered after the re-pin");
			}
			record("prepared", panel());
		}
		aWindow.grab().save(QString::fromStdString((aOptions.Root / "tour-prepared.png").string()));
		auto*      steps    = editor->publication_steps();
		auto*      count    = editor->findChild<QLabel*>(QStringLiteral("tourPublicationStepCount"));
		auto       seen     = std::vector<std::string>{ };
		auto       rendered = 0;
		const auto watch    = [&] {
			const auto rows  = steps->row_texts().join(QStringLiteral(" | "));
			const auto shown = text(rows) + " # " + text(count->text()) + " # head=" + text(editor->head_bar()->state_label()->text());
			if (seen.empty() || seen.back() != shown) {
				seen.push_back(shown);
				record("step", "\"rows\":" + json_text(text(rows)) + ",\"count\":" + json_text(text(count->text())) + ",\"head\":" + json_text(text(editor->head_bar()->state_label()->text())));
				if (rendered < 6) {
					aWindow.grab().save(QString::fromStdString((aOptions.Root / ("tour-step-" + std::to_string(++rendered) + ".png")).string()));
				}
			}
			const auto& state = editor->publication_shown();
			// The compatibility publication has its own success copy.
			// Both plans report the same terminal phase.
			return state.Phase == application::tour_publication_phase::published || state.Phase == application::tour_publication_phase::attention
				|| state.Phase == application::tour_publication_phase::stopped || state.Banner.has_value();
		};
		watch();
		auto updated = aWindow.pull_request_refresh().UpdatedAt;
		find("tourPublish")->click();
		require(watch, "the publication ends", std::chrono::seconds{ 300 });
		record("published", panel() + ",\"link\":" + json_text(text(editor->findChild<QLabel*>(QStringLiteral("tourPublicationLink"))->text())));
		aWindow.grab().save(QString::fromStdString((aOptions.Root / "tour-published.png").string()));
		if (editor->publication_shown().Phase != application::tour_publication_phase::published) {
			fail("the tour did not publish");
		}
		if (aOptions.Maintenance) {
			// [[BPR-1222]]. The second client reads the exact submitted IDs,
			// replies once, and checks each subsequent ordering independently.
			saved();
			const auto original = editor->shown().Draft;
			if (!original || !original->Remote || original->Stops.size() != 2U || !original->Stops[0].Remote || !original->Stops[1].Remote) {
				fail("maintenance requires the original review and both published comments");
			}
			for (int round = 1; round <= 2; ++round) {
				const auto step = "maintenance-" + std::to_string(round);
				checkpoint(aOptions.Root, step, std::to_string(original->Remote->DatabaseId));
				// Publishing requests a fresh pull read. Its completion renews the
				// connection. A second press during that read can lose its lease
				// before the first update request reaches GitHub.
				require([&] {
					const auto& refresh = aWindow.pull_request_refresh();
					return refresh.Phase == core::refresh_phase::updated && refresh.Trigger == core::refresh_trigger::automatic
						&& refresh.UpdatedAt && refresh.UpdatedAt != updated;
				},
						"the published snapshot settles before maintenance", std::chrono::seconds{ 180 });
				editor->show_publication(false);
				editor->show_stops();
				const auto before = editor->shown().Draft;
				if (!before || before->Remote != original->Remote || before->Stops.size() != 2U || before->Head != original->Head) {
					fail("the submitted tour changed before maintenance");
				}
				const auto second = before->Stops[1].Id;
				editor->outline()->setCurrentRow(1);
				auto* const up = editor->findChild<QAction*>(QStringLiteral("tourMoveUp"));
				require([&] { return up && up->isEnabled() && editor->selected_stop() && editor->selected_stop()->Id == second; }, "the second stop can move up");
				up->trigger();
				saved();
				const auto reversed = [&] {
					const auto& draft = editor->shown().Draft;
					return draft && draft->Remote == original->Remote && draft->Head == original->Head && draft->Stops.size() == 2U
						&& draft->Stops[0].Remote == before->Stops[1].Remote && draft->Stops[1].Remote == before->Stops[0].Remote;
				};
				require(reversed, "the local order reverses without replacing either comment");
				acceptAll();
				find("tourPreparePublication")->click();
				require([&] { return find("tourPublish")->isEnabled(); }, "maintenance offers a separate preview");
				if (!reversed() || !editor->publication_preview()->original_body().contains("non-atomic")) {
					fail("maintenance must preview separate edits on the same two comments");
				}
				record(step + "-prepared", panel());
				updated = aWindow.pull_request_refresh().UpdatedAt;
				find("tourPublish")->click();
				require(watch, "the update ends", std::chrono::seconds{ 300 });
				record(step, panel());
				if (!status->text().startsWith(QStringLiteral("Published:"))) {
					fail("the tour update did not publish");
				}
				saved();
				require(reversed, "the submitted order retains the original review and comments");
			}
		}

		// 5. Approve, as the reviewer presses it. A window with a published
		// tour opens the next pull request in a window of its own.
		if (aOptions.Approve > 0) {
			// Back to the code, then Home, as a person opens the next one. A
			// window still reading GitHub's answer to the publication may not
			// take the open at once; the person tries again.
			auto*      approving = static_cast<qt::workbench_window*>(nullptr);
			const auto showing   = [&] {
				for (auto* const widget : QApplication::topLevelWidgets()) {
					auto* const candidate = dynamic_cast<qt::workbench_window*>(widget);
					if (candidate != nullptr && candidate->github_status_text() == "Pull request ready." && candidate->overview_page()->projection().has_value()
						&& static_cast<int>(candidate->overview_page()->projection()->Number.value()) == aOptions.Approve) {
						approving = candidate;
						return true;
					}
				}
				return false;
			};
			auto attempts = 0;
			while (!showing() && attempts < 8) {
				++attempts;
				if (aWindow.tour_editor()->publication_open()) {
					aWindow.tour_editor()->show_publication(false);
				}
				aWindow.choose_home(true);
				wait_for([&] { return aWindow.showing_home(); }, "Home shows", std::chrono::seconds{ 10 });
				auto* const modal = QApplication::activeModalWidget();
				say("approve-open:attempt=" + std::to_string(attempts) + " home=" + (aWindow.showing_home() ? "yes" : "no") + " modal=" + (modal != nullptr ? text(modal->windowTitle()) : std::string{ "none" }) + " status=" + aWindow.github_status_text());
				open_pull(aWindow, aOptions.Approve);
				wait_for(showing, "#" + std::to_string(aOptions.Approve) + " is ready", std::chrono::seconds{ 45 });
			}
			++opened;
			if (approving == nullptr) {
				aWindow.grab().save(QString::fromStdString((aOptions.Root / ("not-ready-" + std::to_string(aOptions.Approve) + ".png")).string()));
				fail("#" + std::to_string(aOptions.Approve) + " never became ready");
			}
			record("approve-window", std::string{ "\"same_window\":" } + (approving == &aWindow ? "true" : "false"));
			approving->resize(1400, 900);
			approving->choose_modality(qt::review_modality::review);
			approving->open_review_composition();
			auto* const review  = approving->review_submission_editor_view();
			auto* const approve = review->findChild<QToolButton*>(QStringLiteral("wholeReviewApprove"));
			require([&] { return approve != nullptr && approve->isEnabled(); }, "Approve is offered", std::chrono::seconds{ 180 });
			const auto page = [&] {
				const auto& draft = review->shown_draft();
				const auto  state = !draft                                      ? std::string{ "none" }
					: draft->State == core::review_submission_state::drafting   ? std::string{ "drafting" }
					: draft->State == core::review_submission_state::submitting ? std::string{ "submitting" }
					: draft->State == core::review_submission_state::submitted  ? std::string{ "submitted" }
																				: std::string{ "discarded" };
				return "\"draft\":" + json_text(state) + ",\"status\":" + json_text(review->status_label()->isVisible() ? text(review->status_label()->text()) : std::string{ }) + ",\"waiting\":"
					+ json_text(review->waiting_panel()->isVisible() ? text(review->waiting_title_label()->text()) : std::string{ }) + ",\"window\":" + json_text(text(approving->statusBar()->currentMessage()))
					+ ",\"confirmed\":" + std::to_string(review->confirmed_submissions());
			};
			const auto confirmedBefore = review->confirmed_submissions();
			auto       pages           = std::vector<std::string>{ };
			const auto settled         = [&] {
				const auto shown = page();
				if (pages.empty() || pages.back() != shown) {
					pages.push_back(shown);
					record("approve", shown);
				}
				// GitHub's confirmation closes the page and the window says
				// "Review submitted"; a refusal keeps it with "Not published".
				return review->confirmed_submissions() > confirmedBefore || review->status_label()->text().startsWith(QStringLiteral("Not published"));
			};
			settled();
			approve->click();
			require(settled, "the approval ends", std::chrono::seconds{ 180 });
			record("approved", page());
			approving->grab().save(QString::fromStdString((aOptions.Root / "approve-ended.png").string()));
		}
		record("session", "\"pull_requests\":" + std::to_string(opened));
		dump(aWindow);
	}

	/// [[BPR-2679]]. A published tour updated after a push, on GitHub itself.
	/// The owner, 2026-12-18, of the fixture look that asked whether an update
	/// publishes: "No idea. Don't think I can test through the fixture." On
	/// `--pull` the course writes three stops on `--path` as an author does
	/// (lines 2-3, 5-6 and 8), accepts and publishes them, and waits at
	/// `at-push` while the operator pushes the `tour-moved-v1` fixture's
	/// change: a line added above line 1, the old line 5 edited, the old line
	/// 8 removed. After the refresh it reads what the tab says with no file
	/// opened, keeps stop 2 at its new place, picks new lines for stop 3
	/// under the band and presses Publish update. What the tab showed at each
	/// step goes into DIR/tour-update.jsonl. It publishes only through the
	/// window's own Publish, as `live_session_course` does.
	void tour_update_course(const options& aOptions, qt::workbench_window& aWindow)
	{
		aWindow.resize(1400, 900);
		std::ofstream out{ aOptions.Root / "tour-update.jsonl", std::ios::app };
		const auto    record = [&](const std::string& aKind, const std::string& aFacts) {
			out << "{\"kind\":" << json_text(aKind) << "," << aFacts << "}\n";
			out.flush();
			say("tour-update:" + aKind + " " + aFacts);
		};
		const auto still = [&](const char* const aName) { aWindow.grab().save(QString::fromStdString((aOptions.Root / aName).string())); };
		open_pull(aWindow, aOptions.Pull);
		if (!wait_for([&] { return aWindow.github_status_text() == "Pull request ready." && aWindow.overview_page()->projection().has_value() && static_cast<int>(aWindow.overview_page()->projection()->Number.value()) == aOptions.Pull; }, "the pull request is ready", std::chrono::seconds{ 240 })) {
			dump(aWindow);
			still("not-ready.png");
			fail("the pull request never became ready");
		}
		aWindow.choose_modality(qt::review_modality::review);
		auto* const editor = aWindow.tour_editor();
		require([&] { return aWindow.prepare_tour_action()->isEnabled() && !editor->shown().Loading; }, "Prepare review tour is offered", std::chrono::seconds{ 120 });
		aWindow.prepare_tour_action()->trigger();
		require([&] { return editor->shown().Draft != nullptr; }, "the tour draft opens", std::chrono::seconds{ 60 });
		const auto draft = [&]() -> const core::review_tour& { return *editor->shown().Draft; };
		const auto saved = [&] {
			require([&] { const auto& p = editor->shown(); return p.Draft && !p.Saving && p.SavedRevision == p.Draft->Revision; }, "the tour is saved");
		};
		const auto file     = core::file_identity_of(aOptions.Path);
		const auto showFile = [&] {
			auto* const surface = aWindow.comparison_surface();
			require([&] { return aWindow.files_drawer()->contents()->index_for_file(file).isValid(); }, "the file is listed");
			aWindow.files_drawer()->contents_view()->setCurrentIndex(aWindow.files_drawer()->contents()->index_for_file(file));
			require([&] { return surface->current_result() && surface->current_context() && surface->current_context()->Key.File == file && surface->current_semantic_index() && !surface->geometry_pending(); }, "the file is shown", std::chrono::seconds{ 120 });
		};
		const auto selectLines = [&](const std::uint32_t aFirst, const std::uint32_t aLast) {
			auto* const surface = aWindow.comparison_surface();
			if (!surface->select_conversation_line(core::diff_side::right, aFirst)) {
				fail("line " + std::to_string(aFirst + 1U) + " cannot be selected");
			}
			auto* const pane = surface->right_pane();
			pane->setFocus();
			auto cursor = pane->textCursor();
			cursor.setPosition(pane->document()->findBlockByNumber(static_cast<int>(aFirst)).position());
			cursor.setPosition(pane->document()->findBlockByNumber(static_cast<int>(aLast)).position() + 1, QTextCursor::KeepAnchor);
			pane->setTextCursor(cursor);
			const auto range = surface->selected_source_range();
			if (!range || range->first.Line != aFirst || range->second.Line != aLast) {
				fail("the selection is not lines " + std::to_string(aFirst + 1U) + "-" + std::to_string(aLast + 1U));
			}
		};
		struct written
		{
			std::uint32_t First;
			std::uint32_t Last;
			const char*   Title;
			const char*   Body;
		};
		for (const auto& stop : { written{ 1U, 2U, "Lines that only move", "The push adds a line above these; their code stays the same." },
								  written{ 4U, 5U, "A line that is edited", "The push edits the first of these lines." },
								  written{ 7U, 7U, "A line that is removed", "The push removes this line." } }) {
			showFile();
			selectLines(stop.First, stop.Last);
			aWindow.add_tour_stop_action()->trigger();
			editor->stop_title()->setPlainText(QString::fromUtf8(stop.Title));
			editor->stop_body()->setPlainText(QString::fromUtf8(stop.Body));
			saved();
		}
		if (draft().Stops.size() != 3U) {
			fail("the tour does not hold its three stops");
		}
		const auto ids = std::array{ draft().Stops[0].Id, draft().Stops[1].Id, draft().Stops[2].Id };
		aWindow.open_tour_tab();
		for (const auto id : ids) {
			editor->go_to_stop(id);
			const auto selected = [&] { return editor->selected_stop() && editor->selected_stop()->Id == id; };
			require(selected, "the stop is open");
			const auto accepted = [&] { return selected() && core::tour_stop_accepted(draft(), *editor->selected_stop()); };
			if (!accepted()) {
				require([&] { return selected() && editor->accept_button()->isVisible() && editor->accept_button()->isEnabled(); }, "Accept is offered for the stop");
				editor->accept_button()->click();
				require(accepted, "the stop is accepted");
				saved();
			}
		}
		const auto find  = [&](const char* aName) { return editor->findChild<QPushButton*>(QString::fromUtf8(aName)); };
		const auto shown = [&](const QString& aName) {
			QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
			const auto* const label = editor->findChild<QLabel*>(aName);
			return label != nullptr && label->isVisibleTo(editor) ? text(label->text()) : std::string{ };
		};
		const auto panel = [&] {
			return "\"status\":" + json_text(shown(QStringLiteral("tourPublicationStatus"))) + ",\"form\":" + json_text(shown(QStringLiteral("tourPublicationForm"))) + ",\"banner\":" + json_text(shown(QStringLiteral("tourPublicationBannerTitle")))
				+ ",\"head\":" + json_text(text(editor->head_bar()->state_label()->text()));
		};
		const auto publish = [&](const std::string& aWhat, const char* const aStill) {
			aWindow.open_tour_tab();
			editor->show_publication(true);
			find("tourPreparePublication")->click();
			if (!wait_for([&] { return find("tourPublish")->isEnabled(); }, aWhat + " previews", std::chrono::seconds{ 180 })) {
				record("not-publishable", "\"what\":" + json_text(aWhat) + "," + panel() + ",\"why\":" + json_text(text(find("tourPublish")->toolTip())));
				still("tour-update-not-publishable.png");
				fail(aWhat + " was never offered");
			}
			record("prepared", "\"what\":" + json_text(aWhat) + ",\"button\":" + json_text(text(find("tourPublish")->text())) + "," + panel());
			const auto ended = [&] {
				const auto& state = editor->publication_shown();
				return state.Phase == application::tour_publication_phase::published || state.Phase == application::tour_publication_phase::attention
					|| state.Phase == application::tour_publication_phase::stopped || state.Banner.has_value();
			};
			find("tourPublish")->click();
			require(ended, aWhat + " ends", std::chrono::seconds{ 300 });
			still(aStill);
			record("ended", "\"what\":" + json_text(aWhat) + "," + panel() + ",\"published\":" + (editor->publication_shown().Phase == application::tour_publication_phase::published ? "true" : "false"));
			if (editor->publication_shown().Phase != application::tour_publication_phase::published) {
				fail(aWhat + " did not publish");
			}
			require([&] { return std::ranges::none_of(draft().Stops, core::needs_tour_destination) && core::tour_unpublished_changes(draft()) == 0U; }, aWhat + " is recorded on every stop", std::chrono::seconds{ 120 });
			saved();
		};
		if (const auto choice = qEnvironmentVariable("BPR_LIVE_TOUR_LEFTOVER"); !choice.isEmpty()) {
			// [[BPR-2680]]. The author left a review pending on this pull
			// request (the operator made it, with two comments and no
			// summary). Publish meets it before anything is sent; the banner
			// says what to do, and the course takes the way `choice` names
			// (`discard`, its question answered with the red button, or
			// `submit`) through the banner's own buttons. The same
			// publication then goes on with no further press. Nothing is
			// pushed: the course ends once the tour reads Published.
			if (choice != QStringLiteral("discard") && choice != QStringLiteral("submit")) {
				fail("BPR_LIVE_TOUR_LEFTOVER is discard or submit");
			}
			const auto discarding = choice == QStringLiteral("discard");
			aWindow.open_tour_tab();
			editor->show_publication(true);
			find("tourPreparePublication")->click();
			require([&] { return find("tourPublish")->isEnabled(); }, "the tour previews", std::chrono::seconds{ 180 });
			find("tourPublish")->click();
			const auto phase = [&] { return editor->publication_shown().Phase; };
			require([&] { return editor->publication_shown().Banner.has_value() || phase() == application::tour_publication_phase::published; }, "Publish meets the unsent review", std::chrono::seconds{ 300 });
			const auto banner = editor->publication_shown().Banner;
			if (!banner || !banner->Discard || std::ranges::find(banner->Actions, application::tour_publication_remedy::submit_pending) == banner->Actions.end()
				|| std::ranges::find(banner->Actions, application::tour_publication_remedy::open_pending) == banner->Actions.end()) {
				record("no-leftover-banner", panel());
				still("tour-leftover-no-banner.png");
				fail("the unsent review was not met with its banner");
			}
			auto lost = std::string{ };
			for (const auto& line : banner->Discard->Lost) {
				lost += (lost.empty() ? "" : " | ") + line;
			}
			record("leftover-banner", "\"title\":" + json_text(banner->Title) + ",\"why\":" + json_text(banner->Why) + ",\"choices\":" + json_text(banner->Choices) + ",\"on_github\":" + json_text(banner->OnGitHub) + ",\"question\":" + json_text(banner->Discard->Question) + ",\"lost\":" + json_text(lost) + ",\"detail\":" + json_text(banner->Discard->Detail) + ",\"confirm\":" + json_text(banner->Discard->Confirm));
			require([&] { return find("tourBannerSubmitPending") != nullptr && find("tourBannerSubmitPending")->isVisibleTo(editor) && find("tourBannerDiscardPending") != nullptr && find("tourBannerOpenPending") != nullptr; }, "the banner offers Submit, Discard and the review on GitHub");
			QApplication::processEvents();
			still("tour-leftover-banner.png");
			if (discarding) {
				find("tourBannerDiscardPending")->click();
				require([&] { return editor->discard_pending_question() != nullptr && editor->discard_pending_question()->isVisible(); }, "Discard asks first");
				auto* const question = editor->discard_pending_question();
				record("leftover-question", "\"question\":" + json_text(text(question->question())) + ",\"detail\":" + json_text(text(question->detail())) + ",\"confirm\":" + json_text(text(question->confirm_button()->text())));
				question->grab().save(QString::fromStdString((aOptions.Root / "tour-leftover-question.png").string()));
				question->confirm_button()->click();
			} else {
				find("tourBannerSubmitPending")->click();
			}
			const auto ended = [&] { return phase() == application::tour_publication_phase::published || editor->publication_shown().Banner.has_value() || phase() == application::tour_publication_phase::stopped; };
			require([&] { return phase() == application::tour_publication_phase::clearing || phase() == application::tour_publication_phase::publishing || ended(); }, "the choice is under way");
			record("leftover-working", "\"working\":" + json_text(editor->publication_shown().Working) + "," + panel());
			require(ended, "the publication ends", std::chrono::seconds{ 300 });
			QApplication::processEvents();
			still("tour-leftover-published.png");
			record("ended", "\"what\":\"the tour after the unsent review\"," + panel() + ",\"published\":" + (phase() == application::tour_publication_phase::published ? "true" : "false") + ",\"banner_why\":" + json_text(editor->publication_shown().Banner ? editor->publication_shown().Banner->Why : std::string{ }));
			if (phase() != application::tour_publication_phase::published) {
				fail("the tour did not publish after the unsent review was dealt with");
			}
			require([&] { return std::ranges::none_of(draft().Stops, core::needs_tour_destination) && core::tour_unpublished_changes(draft()) == 0U; }, "the tour is recorded on every stop", std::chrono::seconds{ 120 });
			saved();
			return;
		}
		publish("the tour", "tour-update-first-published.png");

		// The push, by the operator.
		const auto head   = [&] { return std::string{ core::canonical_hex(draft().ObservedHead.value_or(draft().Head)).view() }; };
		const auto before = head();
		checkpoint(aOptions.Root, "push", "{\"head\":" + json_text(before) + "}");
		const auto refresh = [&] {
			const auto& state = aWindow.pull_request_refresh();
			return "\"refresh_enabled\":" + std::string{ aWindow.github_refresh_action()->isEnabled() ? "true" : "false" } + ",\"phase\":" + std::to_string(static_cast<int>(state.Phase)) + ",\"failure\":" + std::to_string(static_cast<int>(state.Failure))
				+ ",\"status\":" + json_text(aWindow.github_status_text()) + ",\"bar\":" + json_text(text(aWindow.statusBar()->currentMessage())) + ",\"tour_head\":" + json_text(head()) + "," + panel();
		};
		record("before-refresh", refresh());
		// The publication's own reread may still be under way, and began
		// before the push: Refresh is disabled until it ends, and a person
		// presses it then.
		require([&] { return aWindow.github_refresh_action()->isEnabled() && aWindow.github_status_text() == "Pull request ready."; }, "Refresh is offered after the publication's reread", std::chrono::seconds{ 240 });
		aWindow.github_refresh_action()->trigger();
		if (!wait_for([&] { return editor->shown().Draft && head() != before && !editor->shown().Loading; }, "the tour sees the new head", std::chrono::seconds{ 150 })) {
			record("head-not-seen", refresh());
			still("tour-update-head-not-seen.png");
			fail("the tour never saw the pushed head");
		}
		// With the tour's tab in front and no file opened, as the owner had it.
		aWindow.open_tour_tab();
		require([&] { return core::plan_tour_head_update(draft()).Uncompared == 0U; }, "every stop is compared with the new head", std::chrono::seconds{ 240 });
		const auto id = [&](const std::size_t aIndex) { return QString::number(ids.at(aIndex).value()); };
		require([&] { return !shown(QStringLiteral("tourMovedTitle")).empty(); }, "the tab says the pull request moved", std::chrono::seconds{ 60 });
		still("tour-update-moved.png");
		record("moved", "\"title\":" + json_text(shown(QStringLiteral("tourMovedTitle"))) + ",\"detail\":" + json_text(shown(QStringLiteral("tourMovedDetail"))) + ",\"stop1\":" + json_text(shown(QStringLiteral("tourMovedPlace") + id(0))) + ",\"stop2\":" + json_text(shown(QStringLiteral("tourMovedPlace") + id(1))) + ",\"stop3\":" + json_text(shown(QStringLiteral("tourMovedPlace") + id(2))));
		const auto named = [&](const QString& aName) {
			QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
			auto* const button = editor->findChild<QAbstractButton*>(aName);
			return button != nullptr && button->isVisibleTo(editor) ? button : nullptr;
		};
		if (shown(QStringLiteral("tourMovedTitle")) != "The pull request moved since this tour was published" || !shown(QStringLiteral("tourMovedPlace") + id(0)).empty()
			|| shown(QStringLiteral("tourMovedPlace") + id(1)) != aOptions.Path + ":5-6 \xE2\x86\x92 " + aOptions.Path + ":6-7" || shown(QStringLiteral("tourMovedPlace") + id(2)) != aOptions.Path + ":8 \xE2\x86\x92 no longer in the file") {
			fail("the notice does not say what the push did to the three stops");
		}
		if (named(QStringLiteral("tourMovedKeep") + id(1)) == nullptr || named(QStringLiteral("tourMovedPick") + id(2)) == nullptr || named(QStringLiteral("tourMovedDrop") + id(2)) == nullptr || named(QStringLiteral("tourMovedFix")) == nullptr) {
			fail("the notice does not offer the stops' choices and the agent's fix");
		}
		record("offered", "\"fix\":" + json_text(text(named(QStringLiteral("tourMovedFix"))->text())) + ",\"fix_enabled\":" + (named(QStringLiteral("tourMovedFix"))->isEnabled() ? "true" : "false"));
		// Stop 2: kept at its new place.
		named(QStringLiteral("tourMovedKeep") + id(1))->click();
		require([&] { return core::tour_stop_accepted(draft(), draft().Stops[1]) && core::needs_tour_destination(draft().Stops[1]); }, "the changed stop is kept at its new place and accepted");
		saved();
		// Stop 3: new lines, picked under the band.
		const auto picking = [&] { return aWindow.tour_line_pick() != nullptr && aWindow.tour_line_pick()->isVisibleTo(&aWindow); };
		named(QStringLiteral("tourMovedPick") + id(2))->click();
		require([&] { return editor->stop_being_written() == ids[2] && !aWindow.tour_tab_shown() && picking(); }, "Pick new lines brings the file in front under the band");
		require([&] { auto* const surface = aWindow.comparison_surface(); return surface->current_context() && surface->current_context()->Key.File == file && surface->current_semantic_index() && !surface->geometry_pending(); }, "the stop's file is in front", std::chrono::seconds{ 120 });
		const auto band = [&](const char* const aName) {
			const auto* const value = aWindow.tour_line_pick()->findChild<QLabel*>(QString::fromLatin1(aName));
			return value != nullptr && value->isVisibleTo(&aWindow) ? text(value->text()) : std::string{ };
		};
		selectLines(7U, 7U);
		auto* const use = aWindow.tour_line_pick()->use_button();
		require([&] { return use->isEnabled() && !band("tourLinePickSelected").empty(); }, "the band says what is selected");
		still("tour-update-picking.png");
		record("picking", "\"heading\":" + json_text(band("tourLinePickHeading")) + ",\"was\":" + json_text(band("tourLinePickWas")) + ",\"selected\":" + json_text(band("tourLinePickSelected")) + ",\"use\":" + json_text(text(use->text())));
		use->click();
		require([&] { return aWindow.tour_tab_shown() && !editor->picking_lines() && !picking() && core::tour_stop_accepted(draft(), draft().Stops[2]) && draft().Stops[2].Mapping == core::tour_mapping::author_selected; }, "back on the tour the stop is saved and accepted on its new lines");
		require([&] { return core::decide_tour_publish_blockers(draft()).Summary.empty(); }, "nothing keeps the update back");
		saved();
		require([&] { return shown(QStringLiteral("tourMovedTitle")).empty(); }, "the notice goes once nothing is left to decide");
		publish("the update", "tour-update-published.png");
		record("updated", "\"head\":" + json_text(head()) + "," + panel());
	}

	/// RFC-BPR-0111 ([[BPR-2029]]). Create draft PR from a local draft on
	/// MikeMarcin/BPR-Test, through the window's own Pull request area and the
	/// account the profile signed in with gh. `--path` is a clone of BPR-Test on a
	/// new branch with one commit, not pushed. The course reads GitHub (the
	/// branch is missing: the push is named), writes `at-push` with the named
	/// command and waits; the driver runs exactly that push with the author's own
	/// Git and answers `go-push`. Then Check GitHub finds the candidate, Create
	/// draft PR creates it, and the course writes DIR/live-draft.json.
	void live_draft_course(const options& aOptions, app::github_application& aOwner, qt::workbench_window& aWindow)
	{
		aOwner.open_local_draft(aOptions.Path);
		auto* const view = aWindow.local_draft();
		require([&] { return view != nullptr && view->projection().Draft.has_value() && !view->projection().Busy; }, "the local draft opens");
		auto* const area  = view->workflow();
		const auto  steps = [&] {
			for (const auto* const id : { "branch", "create", "link", "publish-tour", "pull-request" }) {
				if (const auto row = area->row_text(id); !row.isEmpty()) {
					say("live-draft:step " + text(row));
				}
			}
		};
		auto* const tour = aWindow.tour_editor();

		// One stop on the commit's file, in the window's own Tour panel, accepted.
		const auto path = view->projection().Draft->Candidates.back().Changes.front().Path;
		require([&] { return aWindow.open_local_file(QString::fromStdString(path)); }, "the commit's file is in Files");
		require([&] { return view->projection().File && view->projection().File->Path == path && aWindow.comparison_surface()->current_result() != nullptr; }, "the file shows");
		const auto digest = aWindow.comparison_surface()->current_result()->Alignment.Digest;
		static_cast<void>(aWindow.comparison_surface()->restore_source_range({ .Comparison = digest, .Side = core::diff_side::right, .Line = 0U }, { .Comparison = digest, .Side = core::diff_side::right, .Line = 0U }));
		aWindow.tray_tabs()->setCurrentIndex(1);
		tour->trigger(qt::tour_editor_action::add_stop);
		require([&] { return !view->projection().Draft->Preparation.Tour.Stops.empty(); }, "a stop is added in the Tour panel");
		const auto stop = core::tour_stop_id{ view->projection().Draft->Preparation.Tour.Stops.front().Id };
		tour->go_to_stop(stop);
		tour->begin_stop_edit();
		tour->stop_title()->setPlainText(QStringLiteral("The disposable change"));
		tour->stop_body()->setPlainText(QStringLiteral("This file is the course's one change."));
		require([&] { return !view->projection().Busy && view->projection().Draft->Preparation.Tour.Stops.front().Text == "This file is the course's one change."; }, "the stop's text is saved");
		tour->save_stop_edit();
		require([&] { return view->projection().Draft->Preparation.Tour.Stops.front().Accepted; }, "the stop is accepted");
		say("live-draft:stop accepted");

		// Create Draft PR… opens Author's Workflow tab and reads GitHub.
		view->create_button()->click();
		require([&] { return !view->projection().Publishing.Checking && view->projection().Publishing.Checked; }, "GitHub is read before the push", std::chrono::seconds{ 120 });
		steps();
		const auto& first = view->projection().Publishing;
		if (aWindow.current_modality() != qt::review_modality::author || first.Branch != core::hosted_branch_state::missing || !first.Push
			|| area->control(QStringLiteral("localDraftPublicationCreate")) != nullptr) {
			fail("an unpushed branch must name the push and offer no creation: " + text(area->row_text("branch")));
		}
		say("live-draft:push " + first.Push->Command);
		checkpoint(aOptions.Root, "push", "{\"command\":" + json_text(first.Push->Command) + "}");
		// Where the window offers its own Push the step has no Check GitHub;
		// Create Draft PR… reads GitHub again either way ([[BPR-2629]]).
		view->create_button()->click();
		require([&] { return !view->projection().Publishing.Checking && view->projection().Publishing.Checked; }, "GitHub is read after the push", std::chrono::seconds{ 120 });
		const auto& second = view->projection().Publishing;
		if (second.Branch != core::hosted_branch_state::matches) {
			fail("the pushed branch must be the candidate: " + text(area->row_text("branch")));
		}
		const auto create = [&] { return area->control(QStringLiteral("localDraftPublicationCreate")); };
		require([&] { return create() != nullptr && create()->isEnabled(); }, "Create Draft PR is offered");
		say("live-draft:sent " + text(area->sent_text()));
		create()->click();
		require(
			[&] {
				const auto& draft = view->projection().Draft;
				return !view->projection().Publishing.Creating && draft && draft->Publication && draft->Publication->Journal.Phase != core::local_publication_phase::prepared
					&& draft->Publication->Journal.Phase != core::local_publication_phase::authorized;
			},
			"Create draft PR answers", std::chrono::seconds{ 180 });
		const auto  draft   = *view->projection().Draft;
		const auto& journal = draft.Publication->Journal;
		say("live-draft:phase " + std::string{ core::name(journal.Phase) });
		steps();
		if (journal.Phase != core::local_publication_phase::linked || !journal.Link || !draft.Association) {
			fail("the draft pull request was not created and linked: " + journal.Reason);
		}
		// The window becomes the pull request, and its tour draft holds the
		// draft's stop at the pull request's head.
		const auto opened = wait_for(
			[&] {
				const auto& shown = tour->shown().Draft;
				return !aWindow.showing_local_draft() && !tour->local_words() && shown && shown->Head == journal.Link->Head && !shown->Stops.empty();
			},
			"the window opens the pull request with the draft's tour", std::chrono::seconds{ 180 });
		if (!opened) {
			// Which part of the opening did not happen.
			const auto& shown = tour->shown().Draft;
			fail("the window did not open the pull request with the draft's tour: local draft shown " + std::string{ aWindow.showing_local_draft() ? "yes" : "no" } + ", local words "
				 + (tour->local_words() ? "yes" : "no") + ", tour draft " + (shown ? "yes" : "no") + ", at the link's head " + (shown && shown->Head == journal.Link->Head ? "yes" : "no") + ", stops "
				 + std::to_string(shown ? shown->Stops.size() : 0U) + ", window title \"" + aWindow.windowTitle().toStdString() + "\"");
		}
		const auto& carried  = *tour->shown().Draft;
		const auto  anchored = carried.Stops.front().Destination && carried.Stops.front().Destination->Commit == journal.Link->Head && carried.Stops.front().Destination->Path == path;
		const auto  accepted = core::decide_tour_stop_acceptance(carried, carried.Stops.front()).State == core::tour_acceptance_state::accepted;
		say("live-draft:carried stops=" + std::to_string(carried.Stops.size()) + " anchored=" + (anchored ? "yes" : "no") + " accepted=" + (accepted ? "yes" : "no"));
		if (!anchored || !accepted) {
			fail("the carried stop must be anchored at the pull request's head and accepted");
		}
		std::ofstream out{ aOptions.Root / "live-draft.json" };
		out << "{\"number\":" << journal.Link->Number << ",\"url\":" << json_text(journal.Link->Url) << ",\"head\":" << json_text(std::string{ core::canonical_hex(journal.Link->Head).view() })
			<< ",\"candidate_head\":" << json_text(std::string{ core::canonical_hex(draft.Publication->Plan.Head).view() }) << ",\"draft\":" << (journal.Link->Draft ? "true" : "false")
			<< ",\"drifted\":" << (journal.Link->Drifted ? "true" : "false") << ",\"title\":" << json_text(draft.Publication->Plan.Title) << ",\"author\":" << json_text(journal.Link->Author)
			<< ",\"carried_stops\":" << carried.Stops.size() << ",\"carried_anchored\":" << (anchored ? "true" : "false") << "}\n";
		say("live-draft:linked #" + std::to_string(journal.Link->Number));
	}

	/// RFC-BPR-0114 AC03 and AC07 ([[BPR-2066]]). `--path` is a clone of
	/// BPR-Test on a new branch with one commit, not pushed. Through the
	/// window's own controls: Check Again reads GitHub with the author's own
	/// Git (the branch is missing), Push sends it with the author's own Git
	/// and credential helper, and Create Draft PR creates the pull request
	/// from the observed head without leaving the application. Then the
	/// course waits at `at-commit` while the driver commits again in the
	/// worktree; it resumes the draft, now associated with the pull request,
	/// and waits at `at-before-push` while the driver checks the pull
	/// request's head did not move; then Push sends the later commit, and the
	/// course writes DIR/live-draft-push.json.
	void live_draft_push_course(const options& aOptions, app::github_application& aOwner, qt::workbench_window& aWindow)
	{
		aOwner.open_local_draft(aOptions.Path);
		auto* const view = aWindow.local_draft();
		require([&] { return view != nullptr && view->projection().Draft.has_value() && !view->projection().Busy; }, "the local draft opens");
		auto* const changes = view->local_changes();
		auto* const area    = view->workflow();
		const auto  idle    = [&] { return view->local_projection().Observed && view->local_projection().Running == application::local_changes_operation::none; };
		const auto  state   = [&] { return static_cast<int>(view->local_projection().Push.State); };
		const auto  press   = [&](const std::string& aWhy) {
			require(idle, "the worktree is read");
			const auto before = view->local_projection().Revision;
			changes->push_button()->click();
			require([&] { return idle() && view->local_projection().Hosted.Observed && view->local_projection().Revision != before; }, aWhy, std::chrono::seconds{ 180 });
			say("live-draft-push:state " + std::to_string(state()) + " " + text(changes->push_state()->text()));
		};
		press("Check Again reads GitHub");
		if (view->local_projection().Push.State != core::local_push_state::missing || !view->local_projection().Push.Offered || !view->local_projection().Command) {
			fail("the unpushed branch must be missing on GitHub with Push offered: " + text(changes->push_state()->text()));
		}
		say("live-draft-push:command " + view->local_projection().Command->Text);
		press("Push sends the branch");
		if (view->local_projection().Push.State != core::local_push_state::up_to_date || view->local_projection().Failure) {
			fail("the push did not leave the branch up to date: " + text(changes->push_state()->text()) + " " + text(changes->banner()->text()));
		}
		const auto first = std::string{ core::canonical_hex(*view->projection().Head).view() };

		// [[BPR-2629]]. The push read GitHub when it ended: the creation is
		// offered from the observed head, in the same window, with no other press.
		require([&] { return !view->projection().Publishing.Checking && view->projection().Publishing.Checked; }, "GitHub is read for the creation", std::chrono::seconds{ 120 });
		if (view->projection().Publishing.Branch != core::hosted_branch_state::matches) {
			fail("the pushed branch must be the candidate: " + text(area->row_text("branch")));
		}
		const auto create = [&] { return area->control(QStringLiteral("localDraftPublicationCreate")); };
		require([&] { return create() != nullptr && create()->isEnabled(); }, "Create Draft PR is offered");
		say("live-draft-push:sent " + text(area->sent_text()));
		create()->click();
		require(
			[&] {
				const auto& draft = view->projection().Draft;
				return !view->projection().Publishing.Creating && draft && draft->Publication && draft->Publication->Journal.Phase != core::local_publication_phase::prepared
					&& draft->Publication->Journal.Phase != core::local_publication_phase::authorized;
			},
			"Create draft PR answers", std::chrono::seconds{ 180 });
		const auto  created = *view->projection().Draft;
		const auto& journal = created.Publication->Journal;
		if (journal.Phase != core::local_publication_phase::linked || !journal.Link || !created.Association) {
			fail("the draft pull request was not created and linked: " + journal.Reason);
		}
		const auto number = journal.Link->Number;
		const auto head   = std::string{ core::canonical_hex(journal.Link->Head).view() };
		say("live-draft-push:linked #" + std::to_string(number) + " head " + head);
		if (head != first) {
			fail("the pull request's head is not the pushed head");
		}
		static_cast<void>(wait_for([&] { return !aWindow.showing_local_draft(); }, "the window opens the pull request", std::chrono::seconds{ 180 }));

		// A later commit, made in the worktree by the author.
		checkpoint(aOptions.Root, "commit", "{\"number\":" + std::to_string(number) + ",\"head\":" + json_text(head) + "}");
		aOwner.open_local_draft(aOptions.Path);
		require([&] { return aWindow.showing_local_draft() && view->projection().Draft && view->projection().Draft->Association && !view->projection().Busy && idle(); },
				"the associated draft resumes");
		press("Check Again reads the pull request's branch");
		const auto second = std::string{ core::canonical_hex(*view->projection().Head).view() };
		if (view->local_projection().Push.State != core::local_push_state::ahead || !view->local_projection().Push.Offered || second == first) {
			fail("the later commit must be ahead of the pull request with Push offered: " + text(changes->push_state()->text()));
		}
		checkpoint(aOptions.Root, "before-push", "{\"number\":" + std::to_string(number) + ",\"local_head\":" + json_text(second) + "}");
		press("Push sends the later commit");
		if (view->local_projection().Push.State != core::local_push_state::up_to_date || view->local_projection().Failure) {
			fail("the later push did not leave the branch up to date: " + text(changes->push_state()->text()));
		}
		std::ofstream out{ aOptions.Root / "live-draft-push.json" };
		out << "{\"number\":" << number << ",\"first_head\":" << json_text(first) << ",\"second_head\":" << json_text(second) << ",\"draft\":" << (journal.Link->Draft ? "true" : "false")
			<< ",\"author\":" << json_text(journal.Link->Author) << "}\n";
		say("live-draft-push:pushed-later " + second);
	}
	/// RFC-BPR-0140 ([[BPR-2560]]). See the file's header: Babysit on a
	/// pull request I reviewed, my returning point, then every babysat read
	/// reported.
	void babysit_update_course(const options& aOptions, qt::workbench_window& aWindow)
	{
		aWindow.open_repository_addition();
		require([&] { return aWindow.repository_addition_draft()->isVisible() && aWindow.saved_repository_name()->isEnabled(); }, "Settings opens the new-repository card", std::chrono::seconds{ 60 });
		aWindow.saved_repository_name()->setText(QStringLiteral("MikeMarcin/BPR-Test"));
		auto* const add = aWindow.repository_addition_draft()->findChild<QPushButton*>(QStringLiteral("repositoryAdditionAdd"));
		require([&] { return add != nullptr && add->isEnabled(); }, "Add is offered", std::chrono::seconds{ 30 });
		add->click();
		aWindow.settings()->hide();

		const auto mine = [&]() -> const core::babysat_pull_request* {
			const auto& pulls = aWindow.babysitting().State.PullRequests;
			const auto  found = std::ranges::find_if(pulls, [&](const core::babysat_pull_request& aPull) { return aPull.Ref.Number == aOptions.Pull && !aPull.EndedAt; });
			return found != pulls.end() ? &*found : nullptr;
		};
		auto       group = std::string{ };
		const auto row   = [&]() -> std::optional<core::queue_item> {
			for (const auto& [each, name] : { std::pair{ qt::home_group::needs_you, "needs_you" }, std::pair{ qt::home_group::my_pull_requests, "mine" },
											  std::pair{ qt::home_group::waiting_on_others, "waiting" }, std::pair{ qt::home_group::following, "following" } }) {
				auto* const view = aWindow.home_list()->state_view(each);
				for (auto line = 0; view != nullptr && line < view->model()->rowCount(); ++line) {
					const auto index = view->model()->index(line, 0);
					if (index.data(qt::home_row_role::identity).toString().endsWith(QStringLiteral("#%1").arg(aOptions.Pull))) {
						view->setFocus();
						view->setCurrentIndex(index);
						QCoreApplication::processEvents();
						group = name;
						return aWindow.selected_queue_item();
					}
				}
			}
			group = "none";
			return std::nullopt;
		};

		// My review is on GitHub already (the script approved as me). The
		// pull request is neither mine nor asked of me, so Home lists it
		// once I follow it; its row offers Babysit once Home has read my
		// review, which a Refresh asks for.
		open_pull(aWindow, aOptions.Pull);
		require([&] { return aWindow.github_status_text() == "Pull request ready."; }, "the pull request is ready", std::chrono::seconds{ 240 });
		aWindow.resize(1400, 900);
		auto* const follow = aWindow.follow_pull_request_action();
		require([&] { return follow->isEnabled(); }, "Follow is offered", std::chrono::seconds{ 60 });
		say("follow:" + text(follow->text()));
		if (QString{ follow->text() }.remove(QLatin1Char{ '&' }) == QStringLiteral("Follow")) {
			follow->trigger();
		}
		aWindow.choose_home(true);
		auto* const babysit = aWindow.home_babysit_action();
		const auto  offered = [&] { return row().has_value() && babysit->isEnabled() && babysit->text() == QStringLiteral("Babysit"); };
		for (auto asked = 0; !offered() && asked < 8; ++asked) {
			if (wait_for(offered, "Babysit is offered on the pull request I reviewed", std::chrono::seconds{ 60 })) {
				break;
			}
			const auto item = row();
			say("babysit:waiting queued=" + std::string{ item ? "yes" : "no" } + (item ? " verdict=" + std::to_string(static_cast<int>(item->Facts.MyReview.Verdict)) : std::string{ }) + " group=" + group + "; Refresh");
			if (aWindow.queue_refresh_action()->isEnabled()) {
				aWindow.queue_refresh_action()->trigger();
			}
		}
		if (!offered()) {
			fail("Babysit is not offered on the pull request I reviewed");
		}
		say("babysit:offered group=" + group);
		babysit->trigger();
		require([&] { const auto* const pull = mine(); return pull != nullptr && pull->Role == core::babysat_role::reviewed; }, "Babysit babysits it as a pull request I reviewed", std::chrono::seconds{ 60 });
		say("babysit:started role=reviewed");

		open_pull(aWindow, aOptions.Pull);
		require([&] { return aWindow.github_status_text() == "Pull request ready."; }, "the pull request is ready again", std::chrono::seconds{ 240 });
		// Each file accepted, then Seen on the commit after my review: my
		// returning point.
		aWindow.choose_modality(qt::review_modality::review);
		auto files = std::vector<std::string>{ };
		for (const auto& part : QString::fromStdString(aOptions.Path).split(QLatin1Char{ ',' }, Qt::SkipEmptyParts)) {
			files.push_back(part.toStdString());
		}
		for (const auto& file : files) {
			const auto path  = QString::fromStdString(file);
			const auto shown = [&] {
				const auto& context = aWindow.comparison_surface()->current_context();
				return context.has_value() && context->Key.File == core::file_identity_of(file) && aWindow.accept_action()->isEnabled();
			};
			auto asked = 0;
			while (!shown() && asked < 5) {
				++asked;
				require([&] { return aWindow.go_to_file_line(path, 1U, false); }, "open " + file, std::chrono::seconds{ 60 });
				wait_for(shown, file + " is shown", std::chrono::seconds{ 20 });
			}
			if (!shown()) {
				fail(file + " was never shown");
			}
			if (!aWindow.accept_action()->isChecked()) {
				aWindow.accept_action()->trigger();
			}
			require([&] { return aWindow.accept_action()->isChecked(); }, file + " is accepted", std::chrono::seconds{ 60 });
			say("accepted:" + file);
		}
		auto* const seen = aWindow.review_seen_action();
		require([&] { return seen != nullptr && seen->isEnabled(); }, "Seen is offered", std::chrono::seconds{ 60 });
		if (!seen->isChecked()) {
			seen->trigger();
		}
		require([&] { const auto* const pull = mine(); return pull != nullptr && !pull->ReturningHead.empty(); }, "Seen sets my returning point", std::chrono::seconds{ 120 });
		say("babysat:returning=" + mine()->ReturningHead + " base=" + mine()->ReturningBase);

		aWindow.choose_home(true);
		const auto readAt = [&]() -> std::int64_t {
			const auto* const pull = mine();
			return pull != nullptr && pull->Memory.LastReadAt ? *pull->Memory.LastReadAt : 0;
		};
		auto out    = std::ofstream{ aOptions.Root / "update.jsonl" };
		auto report = [&](const std::string& aStep) {
			const auto* const pull = mine();
			const auto        item = row();
			auto              line = "{\"step\":" + json_text(aStep) + ",\"read_at\":" + std::to_string(readAt()) + ",\"group\":" + json_text(group);
			if (item) {
				line += ",\"row_head\":" + json_text(item->Facts.Waiting.Head) + ",\"seen_head\":" + json_text(item->Facts.SeenHead);
			}
			if (pull != nullptr) {
				line += ",\"head\":" + json_text(pull->Memory.Head) + ",\"returning\":" + json_text(pull->ReturningHead) + ",\"note\":" + json_text(core::babysat_update_note(*pull, pull->Memory.Head));
				if (pull->Memory.Update) {
					const auto& update = *pull->Memory.Update;
					line += ",\"update\":{\"head\":" + json_text(update.Head) + ",\"classified\":" + (update.Classified ? "true" : "false") + ",\"changed\":" + std::to_string(update.Changed)
						+ ",\"interesting\":" + std::to_string(update.Interesting) + ",\"seen\":" + (update.Seen ? "true" : "false") + ",\"uninteresting\":[";
					for (std::size_t i = 0; i < update.Uninteresting.size(); ++i) {
						line += std::string{ i == 0 ? "" : "," } + "[" + json_text(update.Uninteresting[i].Path) + "," + json_text(core::name(update.Uninteresting[i].Reason)) + "]";
					}
					line += "]}";
				}
				line += ",\"log\":[";
				for (std::size_t i = 0; i < pull->Log.size(); ++i) {
					line += std::string{ i == 0 ? "" : "," } + json_text(pull->Log[i].Text);
				}
				line += "]";
			}
			line += "}";
			out << line << '\n'
				<< std::flush;
			say("update:" + line);
		};
		report("reviewed");
		auto       last     = readAt();
		auto       decision = std::string{ };
		const auto stop     = aOptions.Root / "stop";
		auto       asked    = std::chrono::steady_clock::now();
		require([&] {
			const auto* const pull  = mine();
			const auto        state = pull != nullptr && pull->Memory.Update ? pull->Memory.Update->Head + (pull->Memory.Update->Seen ? ":seen" : ":open") : std::string{ };
			if (readAt() != last || state != decision) {
				last     = readAt();
				decision = state;
				report("read");
			}
			// An update with nothing new waits for Home's row to reach its
			// head before it is marked Seen; a followed row is read
			// seldom, so the person presses Refresh, once a minute.
			if (pull != nullptr && pull->Memory.Update && pull->Memory.Update->Classified && pull->Memory.Update->Interesting == 0U && !pull->Memory.Update->Seen
				&& std::chrono::steady_clock::now() - asked > std::chrono::seconds{ 60 } && aWindow.queue_refresh_action()->isEnabled()) {
				asked           = std::chrono::steady_clock::now();
				const auto item = row();
				if (!item || item->Facts.Waiting.Head != pull->Memory.Update->Head) {
					aWindow.queue_refresh_action()->trigger();
					report("refresh");
				}
			}
			return std::filesystem::exists(stop);
		},
				"the operator's stop", std::chrono::seconds{ 3600 });
		auto* const stopping = aWindow.home_babysit_action();
		require([&] { static_cast<void>(row()); return stopping->text() == QStringLiteral("Stop Babysitting"); }, "the row offers Stop Babysitting", std::chrono::seconds{ 60 });
		stopping->trigger();
		require([&] { return mine() == nullptr; }, "Stop Babysitting ends it", std::chrono::seconds{ 30 });
		report("stopped");
	}
}

auto main(int argc, char** argv) -> int
try {
	QApplication qtApplication{ argc, argv };
	QApplication::setQuitOnLastWindowClosed(false);
	const auto chosen = parse(QCoreApplication::arguments());
#if defined(BPR_LIVE_FEEDBACK_COURSE)
	if (chosen.Course != "feedback-response" || std::filesystem::canonical(chosen.Agent) != std::filesystem::canonical(std::filesystem::path{ QCoreApplication::applicationDirPath().toStdString() } / "bpr_fixture_agent")) {
		fail("this executable only runs the feedback course with its adjacent fixture agent");
	}
#else
	if (chosen.Course == "feedback-response") {
		fail("use the tests-disabled live_feedback course for inline publication");
	}
#endif
	if (chosen.Course == "tour-import" && (std::filesystem::exists(chosen.Root / "data") || std::filesystem::exists(chosen.Root / "tour-import.json"))) {
		fail("tour import needs a fresh root");
	}
	std::filesystem::create_directories(chosen.Root / "data");
	std::filesystem::permissions(chosen.Root / "data", std::filesystem::perms::owner_all, std::filesystem::perm_options::replace);

	// A question the application asks is a person's gesture. Read consent is
	// the account setup's Connect (RFC-BPR-0032 amendment r1); any question
	// still met is answered Yes and logged word for word, so what was agreed
	// to is on record.
	QTimer answer;
	answer.setInterval(100);
	QObject::connect(&answer, &QTimer::timeout, [] {
		auto* const box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
		if (box == nullptr || !box->isVisible()) {
			return;
		}
		say("question:title=" + text(box->windowTitle()) + "\nquestion:text=" + text(box->text()) + "\nquestion:informative=" + text(box->informativeText()));
		auto* yes = box->button(QMessageBox::Yes);
		if (yes == nullptr) {
			// A write confirmation names its own action (Publish, Submit):
			// the person's answer is the box's accepting button.
			for (auto* const button : box->buttons()) {
				if (box->buttonRole(button) == QMessageBox::AcceptRole || box->buttonRole(button) == QMessageBox::YesRole) {
					yes = qobject_cast<QPushButton*>(button);
					break;
				}
			}
		}
		if (yes == nullptr) {
			say("question:no-accepting-button; left open");
			return;
		}
		say("question:answer=" + text(yes->text()));
		yes->click();
	});
	answer.start();

	app::github_application* owner    = nullptr;
	auto                     terminal = false;
	auto                     desktop  = app::profile_desktop::start(app::github_application_config{ .ApplicationDataRoot = chosen.Root / "data", .DesignatedLivePublication = chosen.Course == "live-session" || chosen.Course == "tour-update" || chosen.Course == "live-draft" || chosen.Course == "live-draft-push" || chosen.Course == "feedback-response" }, [&](app::profile_desktop_startup_result aResult) {
		terminal = true;
		if (aResult) {
			owner = *aResult;
		} else {
			say("startup-failure:" + std::to_string(static_cast<int>(aResult.error())));
		}
	});
	require([&] { return terminal; }, "the profile owner starts", std::chrono::seconds{ 120 });
	if (owner == nullptr) {
		fail("the shipped composition did not start");
	}
	owner->show();
	require([&] { return !owner->windows().empty(); }, "the first window", std::chrono::seconds{ 60 });
	auto* const window = owner->window(owner->windows().front());
	const auto  login  = sign_in(*window, chosen.Login);
	say("login:" + login);
	if (chosen.Course == "tour-import") {
		answer.stop();
		try {
			if (login != chosen.Login) {
				fail("the requested account was not connected");
			}
			tour_import_course(chosen, *window);
		} catch (...) {
			owner->begin_shutdown();
			wait_for([&] { return owner->status().ShutdownComplete; }, "shutdown after import refusal", std::chrono::seconds{ 60 });
			throw;
		}
	} else if (chosen.Course == "observer") {
		observer_course(chosen, *window);
	} else if (chosen.Course == "epoch") {
		epoch_course(chosen, *window);
	} else if (chosen.Course == "parity") {
		parity_course(chosen, *window);
	} else if (chosen.Course == "commit-filter") {
		commit_filter_course(chosen, *window);
	} else if (chosen.Course == "generated") {
		generated_course(chosen, *window);
	} else if (chosen.Course == "force-push") {
		force_push_course(chosen, *window);
	} else if (chosen.Course == "filtered-comment") {
		filtered_comment_course(chosen, *window);
	} else if (chosen.Course == "whole-pr-comment") {
		whole_pr_comment_course(chosen, *window);
	} else if (chosen.Course == "agent-helpers") {
		agent_helpers_course(chosen, *window);
	} else if (chosen.Course == "agent-scratch") {
		agent_scratch_course(chosen, *window);
	} else if (chosen.Course == "agent-review") {
		agent_review_course(chosen, *window);
	} else if (chosen.Course == "live-session") {
		live_session_course(chosen, *window);
	} else if (chosen.Course == "tour-update") {
		if (login != "MikeMarcin") {
			fail("the tour update course requires the designated author");
		}
		tour_update_course(chosen, *window);
	} else if (chosen.Course == "live-draft") {
		live_draft_course(chosen, *owner, *window);
	} else if (chosen.Course == "live-draft-push") {
		live_draft_push_course(chosen, *owner, *window);
	} else if (chosen.Course == "babysit") {
		babysit_course(chosen, *window);
	} else if (chosen.Course == "babysit-acts" || chosen.Course == "babysit-reminder") {
		if (chosen.Course == "babysit-reminder" && login != chosen.Login) {
			fail("the reminder requires the author account");
		}
		babysit_acts_course(chosen, *owner, *window);
	} else if (chosen.Course == "babysit-update") {
		babysit_update_course(chosen, *window);
	} else if (chosen.Course == "failed-check") {
		if (login != "MikeMarcin") {
			fail("the failed-check course requires the designated author");
		}
		failed_check_course(chosen, *window);
	} else if (chosen.Course == "feedback-response") {
		if (login != chosen.Login) {
			fail("the owner must be the active account");
		}
		feedback_response_course(chosen, *window);
	} else if (chosen.Course == "address-feedback") {
		if (login != "MikeMarcin") {
			fail("the Address feedback course requires the designated author");
		}
		address_feedback_course(chosen, *window);
	} else {
		reader_course(chosen, *window);
	}
	owner->begin_shutdown();
	wait_for([&] { return owner->status().ShutdownComplete; }, "shutdown", std::chrono::seconds{ 60 });
	say("live-second-account-course:" + chosen.Course + ":pass");
	return EXIT_SUCCESS;
} catch (const std::exception& error) {
	std::cout << "live-second-account-course:fail " << error.what() << '\n'
			  << std::flush;
	return EXIT_FAILURE;
}
