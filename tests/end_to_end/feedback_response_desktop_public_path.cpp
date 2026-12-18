#include "../git_contract/windows_system_root.hpp"
#include "../sqlite_contract/scratch_root.hpp"
#include "../support/document_tab_stand_in.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "../workspace_contract/workspace_fixture.hpp"
#include "attended_look_quit_probe.hpp"
#include "bpr/application/document_tabs_projection.hpp"
#include "bpr/application/local_changes_host.hpp"
#include "bpr/application/local_draft_change_host.hpp"
#include "bpr/application/manual_executor.hpp"
#include "bpr/core/author_worktree.hpp"
#include "bpr/core/feedback_evaluation.hpp"
#include "bpr/core/feedback_fix_product.hpp"
#include "bpr/core/feedback_replies.hpp"
#include "bpr/core/feedback_response.hpp"
#include "bpr/core/feedback_result.hpp"
#include "bpr/core/feedback_workflow.hpp"
#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/change_session_chat.hpp"
#include "bpr/qt/home_babysitting_section.hpp"
#include "bpr/qt/home_list.hpp"
#include "bpr/qt/local_change_card.hpp"
#include "bpr/qt/local_changes_panel.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/replies_sheet.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/tour_side_chat.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "github_application/blob_sources.hpp"
#include "local_draft_desktop.hpp"
#include "local_draft_open_diagnostic.hpp"
#include <QMenu>

#include <QApplication>
#include <QCheckBox>
#include <QDateTime>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QProcess>
#include <QPushButton>
#include <QTabBar>
#include <QTimer>
#include <QToolButton>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <vector>

/// \file
/// \brief RFC-BPR-0124 as amended by A8 ([[BPR-2112]]) through the real
/// workbench window and the real local-draft composition, on a real Git
/// worktree whose pull request's branch lives in a local bare repository that
/// answers GitHub's address, with the fixture agent (`bpr_fixture_agent`)
/// implementing the feedback and a course-held GitHub answering the observe,
/// reply, resolve, review-request and read steps.
///
/// The result page is the plan: the commit of exactly the files the run
/// changed (the author's own file named and left out), the push, each reply as
/// posted (a fixed item's ending with the commit, one held back shown and not
/// posted), a resolution the author ticks and the review asked again of the
/// reviewer who requested changes, ticked by default. One press of Push and
/// post replies: a hook that refuses the commit posts nothing; a branch GitHub
/// moved on refuses the push and posts nothing; a reply GitHub refuses leaves
/// the earlier one posted and the later ones unsent; a lost answer is read on
/// GitHub before anything is sent again, and nothing is sent twice. Each step
/// reads waiting, running, done, failed or not run, and the window takes other
/// gestures while a step waits on GitHub. Items whose reply was posted read
/// Done.

namespace {
	using namespace bpr;
	using tests::expect;
	using tests::workspace_contract::git_runner;
	using tests::workspace_contract::write_file;

	constexpr auto changes_session = std::string_view{ "fixture-changes-session" };

	void settle(application::manual_executor& aLanes)
	{
		for (int round = 0; round < 12; ++round) {
			aLanes.drain();
			QApplication::processEvents();
			QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		}
	}

	/// The window and Feedback's own column (`<name>-feedback.png`), into
	/// `BPR_LOCAL_DRAFT_RENDER_DIR`.
	void capture(qt::workbench_window& aWindow, const QString& aName)
	{
		const auto directory = qEnvironmentVariable("BPR_LOCAL_DRAFT_RENDER_DIR");
		const auto image     = aWindow.grab().toImage();
		expect(!image.isNull(), "rendered window");
		if (!directory.isEmpty()) {
			QDir{ }.mkpath(directory);
			expect(image.save(QDir{ directory }.filePath(aName + QStringLiteral(".png"))), "render saved");
			if (auto* const feedback = aWindow.author_feedback_page(); feedback != nullptr && feedback->isVisible()) {
				const auto scale = image.devicePixelRatio();
				const auto place = QRect{ feedback->mapTo(&aWindow, QPoint{ 0, 0 }), feedback->size() };
				expect(image.copy(QRect{ place.topLeft() * scale, place.size() * scale }).save(QDir{ directory }.filePath(aName + QStringLiteral("-feedback.png"))), "Feedback's column saved");
			}
		}
		std::cout << "RENDER " << aName.toStdString() << ' ' << image.width() << 'x' << image.height() << '\n';
	}

	auto read_file(const std::filesystem::path& aPath) -> std::string
	{
		auto in = std::ifstream{ aPath, std::ios::binary };
		return { std::istreambuf_iterator<char>{ in }, std::istreambuf_iterator<char>{ } };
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
		// GitHub's address, answered by the bare repository beside it.
		aGit(primary, { "remote", "set-url", "origin", "https://github.com/acme/parser.git" });
		aGit(primary, { "config", "url." + hosted.string() + ".insteadOf", "https://github.com/acme/parser.git" });
		// The fixture must stay on disk even when opened outside CTest.
		expect(aGit.output(primary, { "ls-remote", "--get-url", "origin" }, aRoot / "origin.txt") == hosted.string(),
			   "the sample remote resolves to this run's bare repository");
		aGit(primary, { "checkout", "--quiet", "-b", "feature/tokens" });
		commit(aGit, primary, "src/parser.cpp", "int count()\n{\n\treturn 2;\n}\n", "count tokens");
		commit(aGit, primary, "src/lexer.cpp", "int lex()\n{\n\treturn 0;\n}\n", "lex tokens");
		aGit(primary, { "push", "--quiet", "-u", "origin", "feature/tokens" });
		return primary;
	}

	/// Runs the fixture agent as Claude Code's one-shot stream JSON. A change
	/// run answers with the Changes session's handle, so a further turn is
	/// seen to resume it.
	auto run_fixture(const QString& aAgent, const application::local_draft_agent_run& aRun) -> application::local_draft_agent_answer
	{
		auto process     = QProcess{ };
		auto environment = QProcessEnvironment::systemEnvironment();
		environment.insert(QStringLiteral("BPR_FIXTURE_AGENT_STEERABLE"), QStringLiteral("0"));
		environment.insert(QStringLiteral("BPR_FIXTURE_AGENT_PAUSE_MS"), QStringLiteral("0"));
		process.setProcessEnvironment(environment);
		if (!aRun.Folder.empty()) {
			process.setWorkingDirectory(QString::fromStdString(aRun.Folder));
		}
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
		if (aRun.Change) {
			answer.Handle = std::string{ changes_session };
		}
		return answer;
	}

	/// Five conversations, a review asking for changes and a failed required
	/// check. The fixture proposes, in turn, Fix, Reply only, Won't change,
	/// Already addressed and Needs your answer for the conversations.
	auto source() -> core::feedback_source
	{
		const auto head = std::string(40U, 'e');
		auto       read = core::feedback_source{ .Host = "github.com", .Repository = "acme/parser", .Number = 7U, .Viewer = "author", .Head = head, .ThreadsRead = true };
		read.Threads    = {
			{ .Id = "T1", .Path = "src/parser.cpp", .Line = 3U, .Posts = { { .Id = "c1", .Author = "reviewer", .Body = "issue: The count is a constant." } } },
			{ .Id = "T2", .Path = "src/lexer.cpp", .Line = 3U, .Posts = { { .Id = "c2", .Author = "reviewer", .Body = "issue: Lexing nothing is not lexing." } } },
			{ .Id = "T3", .Path = "src/parser.cpp", .Line = 1U, .Posts = { { .Id = "c3", .Author = "reviewer", .Body = "nit: count is a vague name." } } },
			{ .Id = "T4", .Path = "src/parser.cpp", .Line = 2U, .Posts = { { .Id = "c4", .Author = "reviewer", .Body = "Is the brace on its own line on purpose?" } } },
			{ .Id = "T5", .Path = "src/lexer.cpp", .Line = 1U, .Posts = { { .Id = "c5", .Author = "reviewer", .Body = "Should lex be public?" } } },
		};
		read.Reviews = { { .Id = "R1", .Author = "reviewer", .Body = "Close. One more look at the counting.", .Kind = core::feedback_review_kind::changes_requested } };
		read.Checks  = { { .Name = "build", .Run = "run-1", .Commit = head, .Required = true, .Failed = true } };
		return read;
	}

	struct session
	{
		application::manual_executor          Lanes;
		std::unique_ptr<qt::workbench_window> Window;
		// [[BPR-2574]]. This local-draft sample constructs its own window.
		// Give its Replies excerpts the production definitions and classifier.
		adapters::syntax::packaged_definition_catalog Definitions;
		application::markdown_code_texts              CodeTexts;
		app::markdown_code_blob_source                Blobs{ CodeTexts };
		adapters::syntax::packaged_syntax_classifier  Classifier{ Definitions, Blobs };
		application::markdown_code_syntax_host        Syntax{
			Classifier, CodeTexts, Lanes, Lanes,
			[this](const std::string_view aPath) -> std::optional<application::syntax_definition_version> {
				auto definition = Definitions.definition_for_path(aPath);
				if (definition.Name == adapters::syntax::plain_text_definition_name) {
					return std::nullopt;
				}
				return definition;
			},
			[this](const application::markdown_code_syntax_publication& aSpans) { Window->apply_markdown_code_syntax(aSpans); }
		};
		std::unique_ptr<app::local_draft_desktop>       Drafts;
		std::vector<application::local_draft_agent_run> Runs;
		/// When set, runs while a change run is with the agent (the run's
		/// work visible, Stop pressed) and makes it answer nothing.
		std::function<void()> DuringChange;
		bool                  ClaimNotes = false;
		/// [[BPR-2664]]. The fix run's agent changes no file and says why.
		bool NoEdit = false;

		unsigned Opens     = 0U;
		unsigned Questions = 0U;
		unsigned Presses   = 0U;
		session(const std::filesystem::path& aProfile, const std::filesystem::path& aGit, const std::filesystem::path& aWorktree, const QString& aAgent)
		{
			Window = std::make_unique<qt::workbench_window>(qt::workbench_intent_dispatch{ }, qt::workbench_change_dispatch{ }, qt::workbench_drawer_width_dispatch{ }, std::vector<application::github_profile_option>{ }, [this](application::github_intent aIntent) {
				if (const auto* open = std::get_if<core::open_pull_request_intent>(&aIntent); open && open->Number.value() == 7U && open->Repository.Owner == "acme" && open->Repository.Name == "parser") {
					++Opens;
				}
			});
			Window->set_markdown_code_dispatch([this](std::vector<application::markdown_code_syntax_request> aRequests) { Syntax.request(aRequests); });
			Window->resize(1280, 900);
			Window->show();
			// [[BPR-2634]]. The window's tab host, as the application composes
			// it: Feedback's report is a document's tab.
			tests::stand_in_for_document_tabs(*Window);
			Drafts = std::make_unique<app::local_draft_desktop>(*Window, aProfile, aGit, bpr::tests::git_contract::windows_system_root(), Lanes, Lanes, app::local_draft_syntax{ }, &Lanes);
			Drafts->set_change_questions([](const std::string&) { return true; }, [](const std::string&) { return true; });
			Drafts->set_consent_question([this] { ++Questions;return true; });
			Drafts->set_folder_chooser([chosen = QString::fromStdString(aWorktree.string())] { return chosen; });
			if (aAgent.isEmpty()) {
				settle(Lanes);
				return;
			}
			Drafts->set_agent(
				[this, aAgent](const application::local_draft_agent_run& aRun, const std::stop_token) {
					Runs.push_back(aRun);
					if (aRun.Change && DuringChange) {
						std::exchange(DuringChange, nullptr)();
						return application::local_draft_agent_answer{ .Answered = false, .Failure = "The agent stopped." };
					}
					if (aRun.Change && NoEdit) {
						return application::local_draft_agent_answer{ .Answered = true, .Text = "I could not apply the fixes: the lines the reviewers name are not in this checkout." };
					}
					auto answer = run_fixture(aAgent, aRun);
					if (aRun.Change && ClaimNotes) {
						// An agent can name a file it never touched. Its attribution
						// must not put that path in the press.
						const auto files = answer.Text.find(R"("files": [)");
						expect(files != std::string::npos, "a report to extend");
						answer.Text.insert(files + std::string_view{ R"("files": [)" }.size(), R"("my-notes.txt", )");
					}
					return answer;
				},
				&Lanes,
				[] {
					return std::optional{ app::local_draft_desktop::agent_choice{ .Identity                = "fixture-claude",
																				  .Name                    = "Fixture agent",
																				  .Profile                 = 1U,
																				  .Discussion              = "DISCUSSION-PROMPT",
																				  .DiscussionVersion       = "local-discussion-v1",
																				  .SelfReview              = "SELF-REVIEW-PROMPT",
																				  .SelfReviewVersion       = "local-self-review-v1",
																				  .FeedbackEvaluate        = "FEEDBACK-EVALUATE-PROMPT bpr-feedback-evaluation",
																				  .FeedbackEvaluateVersion = "local-feedback-evaluate-v1",
																				  .FeedbackReply           = "FEEDBACK-REPLY-PROMPT bpr-feedback-replies",
																				  .FeedbackReplyVersion    = "local-feedback-reply-v1" } };
				});
			settle(Lanes);
		}

		~session()
		{
			Drafts->shutdown();
			Window->set_document_tab_dispatch({ });
			Window->set_markdown_code_dispatch({ });
			Syntax.shutdown();
			settle(Lanes);
		}

		session(const session&)                    = delete;
		auto operator=(const session&) -> session& = delete;
		session(session&&)                         = delete;
		auto operator=(session&&) -> session&      = delete;

		[[nodiscard]] auto draft() const -> const core::local_draft& { return *Window->local_draft()->projection().Draft; }
		[[nodiscard]] auto item(const std::string_view aId) const -> const core::feedback_item&
		{
			const auto& items = Window->feedback_shown().Items;
			const auto  found = std::ranges::find(items, aId, &core::feedback_item::Id);
			expect(found != items.end(), "the item is listed");
			return *found;
		}
	};

	/// The pull request's unsent replies, as the composition keeps them: a
	/// redraft takes the place of a reply's words.
	struct replies_kept
	{
		std::vector<std::pair<std::string, std::string>> Threads;
		std::vector<std::string>                         HeldBack;
		/// The draft of each thread, fixed when it is first kept.
		std::vector<std::pair<std::string, std::uint64_t>> Ids;

		[[nodiscard]] auto body(const std::string& aThread) const -> std::string
		{
			const auto found = std::ranges::find(Threads, aThread, &std::pair<std::string, std::string>::first);
			return found == Threads.end() ? std::string{ } : found->second;
		}
		void keep(const std::string& aThread, std::string aBody)
		{
			if (std::ranges::find(Ids, aThread, &std::pair<std::string, std::uint64_t>::first) == Ids.end()) {
				Ids.emplace_back(aThread, 100U + Ids.size());
			}
			Threads.emplace_back(aThread, std::move(aBody));
		}
		/// Posted: the draft is no longer an unsent reply.
		void posted(const std::string& aThread)
		{
			std::erase_if(Threads, [&aThread](const std::pair<std::string, std::string>& aKept) { return aKept.first == aThread; });
		}
		void present(qt::workbench_window& aWindow) const
		{
			auto roster = core::draft_roster{ };
			for (const auto& [thread, body] : Threads) {
				const auto id = std::ranges::find(Ids, thread, &std::pair<std::string, std::uint64_t>::first)->second;
				roster.Entries.push_back({ .Id            = core::review_draft_id{ id },
										   .Revision      = 1U,
										   .Standing      = core::draft_standing::reply,
										   .Path          = "src/parser.cpp",
										   .ReplyToThread = thread,
										   .Body          = body,
										   .HeldBack      = std::ranges::find(HeldBack, thread) != HeldBack.end() });
			}
			aWindow.present_draft_roster(std::move(roster));
		}
	};

	/// GitHub as this course holds it: each call in order with the branch's
	/// head on the bare repository at that moment, a reply refused or its
	/// answer lost once on request, and a step's answer held back on request.
	struct github_held
	{
		const git_runner*                                             Git = nullptr;
		std::filesystem::path                                         Hosted;
		std::filesystem::path                                         Scratch;
		replies_kept*                                                 Kept   = nullptr;
		qt::workbench_window*                                         Window = nullptr;
		std::vector<std::pair<std::string, std::string>>              Calls;
		std::vector<std::pair<std::string, std::string>>              Posted;
		std::vector<std::string>                                      Resolved;
		std::vector<std::string>                                      Requested;
		std::set<std::string>                                         Refuse;
		std::set<std::string>                                         Lose;
		bool                                                          RejectObservation = false;
		std::string                                                   Confirmed;
		bool                                                          Hold = false;
		std::optional<qt::workbench_window::feedback_response_answer> Held;
		std::size_t                                                   Reads = 0U;

		[[nodiscard]] auto head() const -> std::string
		{
			auto text = Git->output(Hosted, { "rev-parse", "refs/heads/feature/tokens" }, Scratch);
			while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) {
				text.pop_back();
			}
			return text;
		}
		[[nodiscard]] auto posted(const std::string& aThread) const -> std::size_t
		{
			return static_cast<std::size_t>(std::ranges::count(Posted, aThread, &std::pair<std::string, std::string>::first));
		}
		[[nodiscard]] auto text(const std::string& aThread) const -> std::string
		{
			const auto found = std::ranges::find(Posted, aThread, &std::pair<std::string, std::string>::first);
			return found == Posted.end() ? std::string{ } : found->second;
		}
		void answer(qt::workbench_window::feedback_response_answer aAnswer, const core::response_outcome aOutcome, std::string aWhy)
		{
			if (Hold) {
				Hold = false;
				Held = [answer = std::move(aAnswer), aOutcome, why = std::move(aWhy)](core::response_outcome, std::string) { answer(aOutcome, why); };
				return;
			}
			aAnswer(aOutcome, std::move(aWhy));
		}
		void release()
		{
			auto held = std::exchange(Held, std::nullopt);
			(*held)(core::response_outcome::done, { });
		}

		auto dispatch() -> qt::workbench_window::feedback_response_github
		{
			return {
				.Observe =
					[this](const std::string& aHead, qt::workbench_window::feedback_response_answer aAnswer) {
						Calls.emplace_back("observe", head());
						if (!RejectObservation && aHead == head()) {
							Confirmed = aHead;
						}
						answer(std::move(aAnswer), !RejectObservation && aHead == head() ? core::response_outcome::done : core::response_outcome::failed, "GitHub's head differs");
					},
				.Reply =
					[this](const core::response_step& aStep, const std::string& aText, qt::workbench_window::feedback_response_answer aAnswer) {
						Calls.emplace_back("reply:" + aStep.Thread, head());
						if (Refuse.erase(aStep.Thread) > 0U) {
							answer(std::move(aAnswer), core::response_outcome::failed, "GitHub refused the reply (refused_by_server)");
							return;
						}
						Posted.emplace_back(aStep.Thread, aText);
						if (Lose.erase(aStep.Thread) > 0U) {
							// Posted on GitHub; the answer never came, so the
							// draft is still an unsent reply here.
							answer(std::move(aAnswer), core::response_outcome::unknown, "GitHub's answer was lost");
							return;
						}
						Kept->posted(aStep.Thread);
						Kept->present(*Window);
						answer(std::move(aAnswer), core::response_outcome::done, { });
					},
				.Resolve =
					[this](const std::string& aThread, qt::workbench_window::feedback_response_answer aAnswer) {
						Calls.emplace_back("resolve:" + aThread, head());
						Resolved.push_back(aThread);
						answer(std::move(aAnswer), core::response_outcome::done, { });
					},
				.Request =
					[this](const std::string& aLogin, qt::workbench_window::feedback_response_answer aAnswer) {
						Calls.emplace_back("request:" + aLogin, head());
						Requested.push_back(aLogin);
						answer(std::move(aAnswer), core::response_outcome::done, { });
					},
				.Read =
					[this](const core::feedback_response_record& aRecord, const std::function<void(std::optional<core::response_observed>)>& aRead) {
						++Reads;
						auto observed = core::response_observed{ .PullRequestHead = Confirmed, .Resolved = Resolved, .Requested = Requested };
						for (const auto& step : aRecord.Steps) {
							if (step.Kind == core::response_step_kind::reply && std::ranges::find(Posted, step.Thread, &std::pair<std::string, std::string>::first) != Posted.end()) {
								observed.Replied.push_back(step.Subject);
							}
						}
						aRead(std::move(observed));
					},
			};
		}
	};

	/// The steps as the window lists them: kind, subject and state.
	auto steps_shown(const QWidget& aPage) -> std::vector<std::string>
	{
		auto out = std::vector<std::string>{ };
		for (auto* const line : aPage.findChildren<QLabel*>(QStringLiteral("workbenchFeedbackResponseStep"))) {
			if (line->isVisibleTo(&aPage)) {
				out.push_back(line->property("bprKind").toString().toStdString() + ":" + line->property("bprSubject").toString().toStdString() + "="
							  + line->property("bprState").toString().toStdString());
			}
		}
		return out;
	}

	void print_steps(const QWidget& aPage)
	{
		for (const auto& line : steps_shown(aPage)) {
			std::cout << "STEP " << line << '\n';
		}
	}

	auto shows(const QWidget& aPage, const std::string& aStep) -> bool
	{
		const auto shown = steps_shown(aPage);
		return std::ranges::find(shown, aStep) != shown.end();
	}

	void check_published_steps(const qt::workbench_window& aWindow, const QWidget& aPage)
	{
		const auto steps = steps_shown(aPage);
		expect(!steps.empty() && steps.size() == aWindow.feedback_response_shown()->Steps.size() && std::ranges::all_of(steps, [](const auto& aStep) { return aStep.ends_with("=done"); }),
			   "AC08: a held-back reply cannot hide the published steps when the next preview appears");
	}

	auto standing(const qt::workbench_window& aWindow) -> core::response_standing
	{
		return aWindow.feedback_response_shown() ? core::response_standing_of(*aWindow.feedback_response_shown()) : core::response_standing::none;
	}

	auto trimmed(std::string aText) -> std::string
	{
		while (!aText.empty() && (aText.back() == '\n' || aText.back() == '\r')) {
			aText.pop_back();
		}
		return aText;
	}

	auto lines_of(const std::string& aText) -> std::vector<std::string>
	{
		auto out = std::vector<std::string>{ };
		for (auto at = std::size_t{ 0U }; at < aText.size();) {
			const auto end = aText.find('\n', at);
			auto       one = aText.substr(at, end == std::string::npos ? std::string::npos : end - at);
			if (!one.empty()) {
				out.push_back(std::move(one));
			}
			at = end == std::string::npos ? aText.size() : end + 1U;
		}
		std::ranges::sort(out);
		return out;
	}
}

enum class interruption {
	manual,
	from_home,
	raised_proposal,
	raised_result,
	conflict,
	journal_failure,
	new_commit,
	new_comment,
	unchanged,
	/// [[BPR-2664]]. GitHub's branch gained a commit (main merged into the
	/// pull request there) before the fix: Fetch and Update first, then a
	/// run that changes nothing says so.
	behind,
};

// [[BPR-2574]] A stored evaluation, the existing author Git permission
// and grant, then Home. The fixture supplies the requested PR read.
// The row action and the opening of the associated draft are the app's.
static void return_from_home(session& aSession, const std::string& aHead, const interruption aCase)
{
	auto&      window = *aSession.Window;
	auto&      lanes  = aSession.Lanes;
	const auto draft  = aSession.draft().Id;
	const auto runs   = aSession.Runs.size();
	aSession.Drafts->change_runs().set_grant("fixture-claude", true);
	aSession.Drafts->changes().answer_consent(true);
	settle(lanes);
	expect(aSession.Drafts->change_runs().granted("fixture-claude"), "the existing change permission");
	aSession.Drafts->set_change_questions([&](const auto&) {++aSession.Questions;return false; }, [&](const auto&) {++aSession.Questions;return false; });
	aSession.Drafts->set_consent_question([&] {++aSession.Questions;return false; });
	aSession.Drafts->set_folder_chooser([&] {++aSession.Questions;return QString{}; });
	window.leave_local_draft();
	const auto signedIn = application::github_session_projection{ .Profile = core::host_profile_id{ 1U }, .Host = core::git_host_id{ 1U }, .Account = core::github_account_id{ 1U }, .Login = "author" };
	window.publish(application::github_presentation_update{ .Transition = application::github_transition_projection{ .Status = core::github_status_delta{ .Status = core::github_status::session_ready }, .Identity = core::github_identity_delta{ .Profile = signedIn.Profile, .Host = signedIn.Host, .Account = signedIn.Account, .Generation = core::github_identity_generation{ 1U } } }, .Session = signedIn });
	auto row                   = core::queue_item{ };
	row.Ref                    = { .Host = "github.com", .Account = "author", .Repository = "acme/parser", .Number = 7 };
	row.Membership.Authored    = true;
	row.Facts.Draft            = false;
	row.Facts.Title            = "Count tokens";
	row.Facts.Waiting.Decision = core::queue_review_decision::changes_requested;
	window.publish(application::queue_landing_projection{ .Status = application::queue_landing_status::ready, .Items = { row }, .Session = { .Host = "github.com", .Account = "author", .Generation = 1U } });
	window.choose_home(true);
	auto* const list = window.home_list();
	list->set_grouping(application::home_grouping::none);
	list->set_state_headers(false);
	settle(lanes);
	auto* const view = list->flat_view();
	view->setCurrentIndex(view->model()->index(0, 0));
	view->setFocus(Qt::TabFocusReason);
	settle(lanes);
	auto* const address = view->findChild<QToolButton*>(QStringLiteral("homeRowAddressFeedbackButton"));
	expect(window.showing_home() && address && address->isVisible() && address->isEnabled(), "Home offers Address feedback on my returned row");
	const auto countPress = [&aSession] { ++aSession.Presses; };
	QObject::connect(address, &QAbstractButton::clicked, &window, countPress);
	QObject::connect(window.feedback_implement_button(), &QAbstractButton::clicked, &window, countPress);
	QObject::connect(window.feedback_respond_button(), &QAbstractButton::clicked, &window, countPress);
	if (aCase == interruption::from_home) {
		address->click();
	} else if (aCase == interruption::conflict) {
		auto* const button = window.babysitting_section()->action_button(0U);
		expect(button && button->isVisible() && button->text() == QStringLiteral("Open the conflict"), "a conflict offers the local history decision");
		button->click();
	} else {
		const auto status = window.babysat_status_for(row.Ref);
		expect(status && status->Raised && !status->Act && status->Button == core::babysat_button::address_feedback, "a decision is waiting without a write");
		auto* const button = window.babysitting_section()->action_button(0U);
		expect(button && button->isVisible() && button->text() == QStringLiteral("Address feedback"), "a raised row offers its decision without hover");
		capture(window, aCase == interruption::raised_proposal ? QStringLiteral("feedback-proposal-row") : QStringLiteral("feedback-result-row"));
		if (aCase == interruption::raised_proposal) {
			button->click();
		} else {
			expect(window.open_babysitting_status(row.Ref), "the result has a status");
			settle(lanes);
			expect(window.babysitting_status()->primary()->text() == QStringLiteral("Address feedback"), "the status opens the result");
			window.babysitting_status()->primary()->click();
		}
	}
	expect(aSession.Opens == 1U, "the Home press opens the right pull request exactly once");
	window.publish(application::github_presentation_update{ .PullRequest = application::github_pull_request_projection{ .Owner = "acme", .RepositoryName = "parser", .Number = core::pull_request_number{ 7U }, .Title = "Count tokens" } });
	window.set_pull_request_author_case(core::author_case::open_pull_request);
	window.set_feedback_source(source());
	auto pr             = core::pull_request_checkout{ };
	pr.Repository.Host  = "github.com";
	pr.Repository.Owner = "acme";
	pr.Repository.Name  = "parser";
	pr.HeadRepository   = pr.Repository;
	pr.Number           = 7U;
	pr.HeadRef          = "feature/tokens";
	pr.BaseRef          = "main";
	pr.Head             = core::parse_git_commit_oid(aHead);
	auto state          = application::author_worktree_projection{ };
	state.PullRequest   = pr;
	state.GitAvailable  = true;
	state.Offer         = core::decide_worktree_offer({ .PullRequest = true, .GitAvailable = true });
	state.Associated    = draft;
	window.present_author_worktree(state);
	settle(lanes);
	if (aCase == interruption::conflict) {
		auto* const history = window.tour_editor()->side_chat()->findChild<QPushButton*>(QStringLiteral("tourChatBranchHistory"));
		expect(window.showing_local_draft() && history && history->isVisible() && history->menu() && history->menu()->isVisible() && history->menu()->activeAction()
				   && history->menu()->activeAction()->text() == QStringLiteral("Merge target in"),
			   "the draft opens with Merge target in highlighted");
		history->menu()->close();
		expect(aSession.Runs.size() == runs && aSession.Questions == 0U, "opening the conflict did not run the agent");
		return;
	}
	const auto result = aCase == interruption::raised_result;
	expect(!window.showing_home() && window.current_modality() == qt::review_modality::author && window.feedback_report_shown(), "the associated draft opens at Feedback's report");
	expect(result ? window.feedback_stage_shown() == core::feedback_stage::changes_and_replies && window.feedback_respond_button()->isVisible()
				  : window.feedback_stage_shown() == core::feedback_stage::proposal && window.feedback_implement_button()->isVisible(),
		   "the current stage opens with its decision");
	expect(aSession.Runs.size() == runs && aSession.Questions == 0U && QApplication::activeModalWidget() == nullptr, "the current proposal neither reruns nor asks a question");
}

static auto course(int aArgc, char** aArgv, const interruption aCase, const std::string_view aLook = { }) -> int
{
	const auto git = tests::workspace_contract::git_from(aArgc, aArgv);
	if (!git || aArgc < 5) {
		std::cout << "feedback-response-desktop-public-path:skipped (no Git or fixture agent)\n";
		return EXIT_SUCCESS;
	}
	const auto gitExecutable = std::filesystem::canonical(std::filesystem::path{ aArgv[2] });
	const auto agent         = QString::fromStdString(std::filesystem::canonical(std::filesystem::path{ aArgv[4] }).string());
	auto       profileRoot   = tests::sqlite_contract::scratch_root{ "feedback-response-profile" };
	auto       scratchRoot   = tests::sqlite_contract::scratch_root{ "feedback-response-worktrees" };
	const auto root          = std::filesystem::canonical(scratchRoot.path());
	const auto worktree      = make_worktree(*git, root);
	const auto hosted        = root / "hosted.git";
	const auto scratch       = root / "git-output.txt";
	auto       watching      = application::babysitting_projection{ };
	auto       s             = session{ profileRoot.path(), gitExecutable, worktree, aCase == interruption::manual ? QString{ } : agent };
	s.ClaimNotes             = aLook.empty() && aCase == interruption::unchanged;
	auto& window             = *s.Window;
	window.home_prepare_button()->click();
	settle(s.Lanes);
	auto* const page = window.local_draft();
	if (page != nullptr && !page->projection().Draft) {
		bpr::tests::end_to_end::print_local_draft_open(page->projection());
	}
	expect(page != nullptr && page->projection().Draft, "a local draft, signed out");
	s.Drafts->associate_for_look(7U);
	settle(s.Lanes);
	window.set_feedback_source(source());
	window.choose_modality(qt::review_modality::author, core::workbench_modality_entry::choose);
	settle(s.Lanes);
	// [[BPR-2653]]. Feedback is a row of Author's Workflow, with the button
	// that opens its report.
	auto* const tabs = window.author_tabs();
	expect(tabs != nullptr && tabs->count() == 2 && tabs->currentIndex() == 0 && window.feedback_open_report_button() != nullptr && window.feedback_open_report_button()->isVisible(),
		   "the associated draft has Feedback's row in the Workflow");
	// [[BPR-2634]]. Feedback is a report in a document's tab.
	tests::open_feedback_report(window);
	settle(s.Lanes);
	auto* const feedback = window.author_feedback_page();
	expect(window.feedback_report_shown() && feedback->isVisible(), "BPR-2634: Feedback's report is in front");
	auto kept = replies_kept{ };
	window.set_replies_context({ .Number = 7U, .Viewer = "author", .Threads = source().Threads });
	window.set_feedback_reply_dispatch([&kept, &window](std::vector<std::pair<std::string, std::string>> aReplies, const bool aReplace, std::function<void(std::optional<std::size_t>)> aDone) {
		auto made = std::size_t{ 0U };
		for (auto& [thread, body] : aReplies) {
			const auto found = std::ranges::find(kept.Threads, thread, &std::pair<std::string, std::string>::first);
			if (found == kept.Threads.end()) {
				kept.keep(thread, body);
				++made;
			} else if (aReplace) {
				found->second = body;
				++made;
			}
		}
		kept.present(window);
		aDone(made);
	});
	auto github = github_held{ .Git = &*git, .Hosted = hosted, .Scratch = scratch, .Kept = &kept, .Window = &window };
	window.set_feedback_response_github(github.dispatch());
	const auto pushedBefore = github.head();

	// GitHub's branch is read: the worktree is at it.
	tests::wait_for_state(
		[&] {
			settle(s.Lanes);
			const auto& changes = s.Drafts->changes().projection();
			return changes.Active && changes.HeadOnHost && changes.Running == application::local_changes_operation::none;
		},
		"GitHub's branch is read", [&] { std::cout << "PUSH state=" << core::name(s.Drafts->changes().projection().Push.State) << '\n'; });

	// [[BPR-2574]] No agent, no run report and no prior commit. A hand
	// edit needs an explicit selection, even with an unrelated file staged.
	if (aCase == interruption::manual) {
		window.feedback_address_button()->click();
		settle(s.Lanes);
		expect(!page->feedback_agent_ready() && s.Runs.empty(), "Address feedback needs no agent");
		page->set_feedback_disposition("thread:T1", core::feedback_disposition::fix, "c1");
		settle(s.Lanes);
		write_file(worktree / "src/parser.cpp", "int count(int tokens) { return tokens; }\n");
		write_file(worktree / "private.txt", "Unrelated notes\n");
		(*git)(worktree, { "add", "private.txt" });
		s.Drafts->changes().refresh();
		tests::wait_for_state([&] {settle(s.Lanes);return window.feedback_response_tick("file:src/parser.cpp")!=nullptr; }, "a hand fix can be chosen even before there is a reply");
		kept.keep("T1", "The caller now supplies the count.");
		kept.present(window);
		settle(s.Lanes);
		auto* const file  = window.feedback_response_tick("file:src/parser.cpp");
		auto* const other = window.feedback_response_tick("file:private.txt");
		expect(file && other && !file->isChecked() && !other->isChecked() && !window.feedback_response_plan()->Commit, "hand files start excluded");
		file->click();
		settle(s.Lanes);
		auto* const subject = window.feedback_response_subject();
		subject->setFocus();
		subject->setText(QStringLiteral("Take the count from the caller"));
		subject->textEdited(subject->text());
		settle(s.Lanes);
		const auto manual = window.feedback_response_plan();
		expect(manual && manual->Commit && manual->Commit->Files == std::vector<std::string>{ "src/parser.cpp" } && manual->Commit->LeftOut == std::vector<std::string>{ "private.txt" } && manual->Replies.size() == 1U && manual->Replies.front().Fixed, "the exact hand-written plan");
		expect(github.Calls.empty() && github.head() == pushedBefore && window.feedback_respond_button()->isEnabled(), "nothing goes out before the third decision");
		capture(window, QStringLiteral("feedback-manual-plan"));
		window.feedback_respond_button()->click();
		tests::wait_for_state([&] {settle(s.Lanes);return standing(window)==core::response_standing::published; }, "the hand-written response was published", [&] { print_steps(*feedback); });
		const auto made = github.head();
		expect(s.Questions == 1U, "author Git asks once on a new draft, never again for Push");
		expect(made != pushedBefore && !github.Calls.empty() && github.Calls.front().first == "observe" && github.posted("T1") == 1U && github.text("T1") == "The caller now supplies the count.\n\nFixed in " + made + "." && s.Runs.empty(), "one hand reply on the pushed commit without an agent");
		expect(lines_of(git->output(hosted, { "show", "--name-only", "--format=", made }, scratch)) == std::vector<std::string>{ "src/parser.cpp" } && lines_of(git->output(worktree, { "diff", "--cached", "--name-only" }, scratch)) == std::vector<std::string>{ "private.txt" }, "the other staged file stays staged and private");
		return EXIT_SUCCESS;
	}

	// [[BPR-2568]]. Feed the desktop's own observations back through
	// the profile projection. No canned proposal or response stage.
	const auto raised = aCase == interruption::raised_proposal || aCase == interruption::raised_result;
	if (raised || aCase == interruption::conflict) {
		const auto ref = core::pull_request_ref{ .Host = "github.com", .Account = "author", .Repository = "acme/parser", .Number = 7 };
		watching.State = core::start_babysitting({ }, ref, true, true, { }, 10).State;
		window.set_babysitting_dispatch([&watching, &window, ref](const application::babysitting_intent& aIntent) -> std::optional<core::babysit_refusal> {
			expect(aIntent.Ref == ref && !aIntent.Act, "a workflow hand-off confers no write");
			if (aIntent.Workflow) {
				if (!watching.Workflows.empty()) {
					static_cast<void>(core::finish_babysat_workflow(watching.State.PullRequests.front(), watching.Workflows.front(), *aIntent.Workflow, false, QDateTime::currentSecsSinceEpoch()));
				}
				watching.Workflows = { *aIntent.Workflow };
				window.present_babysitting(watching);
			}
			return std::nullopt;
		});
		if (aCase == interruption::conflict) {
			auto read          = core::babysat_read{ };
			read.Head          = source().Head;
			read.Base          = "main";
			read.Merge         = core::queue_merge_state::blocked;
			read.Decision      = core::queue_review_decision::review_required;
			read.AwaitingReply = 0U;
			watching.State     = core::apply_babysat_observation(std::move(watching.State), ref, { .At = 20, .Read = read }).State;
			read.Merge         = core::queue_merge_state::conflicts;
			watching.State     = core::apply_babysat_observation(std::move(watching.State), ref, { .At = 80, .Read = read }).State;
			watching.Reads.push_back({ .Ref = ref, .Read = read });
			window.present_babysitting(watching);
			window.set_document_tab_dispatch([&](const core::document_tab_intent& aIntent) {
				if (std::holds_alternative<core::open_tour_tab_intent>(aIntent)) {
					window.publish(application::document_tabs_projection{ .Tabs = { application::document_tab_entry{ .Id = core::document_tab_id{ 1000U }, .State = core::document_tab_view_state::ready, .Active = true, .Tour = true } } });
				}
			});
			window.set_local_draft_observer([&](const bool aShown) {
				if (aShown) {
					s.Drafts->present_tour();
				}
			});
			window.tour_editor()->set_agent_readiness(qt::agent_setup_readiness::ready);
			return_from_home(s, pushedBefore, aCase);
			window.set_document_tab_dispatch({ });
			window.set_local_draft_observer({ });
			expect(github.Calls.empty() && github.head() == pushedBefore, "a conflict hand-off leaves the hosted branch alone");
			return EXIT_SUCCESS;
		}
		window.present_babysitting(watching);
	}
	const auto reopen = [&] {
		const auto result = aCase == interruption::raised_result;
		expect(!watching.Workflows.empty() && !watching.Workflows.front().Running && core::babysat_raised_unseen(watching.State.PullRequests.front()), "the run ended on a decision while away");
		const auto& log   = watching.State.PullRequests.front().Log;
		const auto  count = std::ranges::count(log, core::babysat_log_kind::raise, &core::babysat_log_entry::Kind);
		expect(count == (result ? 2 : 1) && log.back().Text.find(result ? "4 replies drafted" : "Proposal ready") != std::string::npos, "one raise per decision, after the drafts arrived");
		const auto response = watching.Workflows.front().Response;
		expect(result ? response.Stage == core::babysat_response_stage::result_ready && response.Replies == 4U && response.Files > 0U : response.Stage == core::babysat_response_stage::proposal_ready, "the projected decision has the current stage and counts");
		return_from_home(s, pushedBefore, aCase);
		expect(github.Calls.empty() && github.head() == pushedBefore, "the decision opens without publishing");
		capture(window, result ? QStringLiteral("feedback-raised-result") : QStringLiteral("feedback-raised-proposal"));
		if (aLook.empty()) {
			return EXIT_SUCCESS;
		}
		// [[BPR-2688]]. The look quits as the application does; a check
		// presses Quit's key from every field of the page.
		e2e::let_the_look_quit_and_check(window, window, aArgc == 8, [&s] { settle(s.Lanes); });
		if (aArgc == 8) {
			return EXIT_SUCCESS;
		}
		auto pump = QTimer{ };
		QObject::connect(&pump, &QTimer::timeout, &window, [&s] { s.Lanes.drain(); });
		pump.start(16);
		std::cout << "ATTENDED_RESPONSE_" << aLook << std::endl;
		return QApplication::exec();
	};

	// Implement, to the result: the fix run, the replies and the commit's words.
	page->set_feedback_disposition("check:build", core::feedback_disposition::fix, "run-1");
	settle(s.Lanes);
	window.feedback_address_button()->click();
	settle(s.Lanes);
	expect(window.feedback_stage_shown() == core::feedback_stage::proposal, "the proposal");
	if (aCase == interruption::behind) {
		// [[BPR-2664]] (owner, 2026-12-17: "I have no idea what it was trying
		// to push or what it changed I never got to see any work product").
		// The owner merged main into the pull request with GitHub's button.
		const auto other = root / "other";
		(*git)(root, { "clone", "--quiet", "--branch", "feature/tokens", hosted.string(), other.string() });
		commit(*git, other, "MAIN.md", "from main\n", "Merge branch 'main' into feature/tokens");
		(*git)(other, { "push", "--quiet", "origin", "feature/tokens" });
		const auto ahead = github.head();
		// The application reads the pull request, and GitHub's branch again.
		auto read             = core::pull_request_checkout{ };
		read.Repository.Host  = "github.com";
		read.Repository.Owner = "acme";
		read.Repository.Name  = "parser";
		read.HeadRepository   = read.Repository;
		read.Number           = 7U;
		read.HeadRef          = "feature/tokens";
		read.BaseRef          = "main";
		read.Head             = core::parse_git_commit_oid(ahead);
		s.Drafts->set_pull_request_checkout(read);
		s.Drafts->changes().check_again();
		tests::wait_for_state(
			[&] {
				settle(s.Lanes);
				return s.Drafts->changes().projection().Running == application::local_changes_operation::none && window.feedback_recovery_shown().BlocksRun;
			},
			"GitHub's moved branch is read");
		const auto  runsBefore = s.Runs.size();
		auto* const changes    = window.local_draft()->local_changes();
		const auto  local      = trimmed(git->output(worktree, { "rev-parse", "HEAD" }, scratch));
		// Before any press: the standing is said as a standing, and no run starts.
		expect(changes->banner()->text().contains(QStringLiteral("has commits this branch does not")) && !changes->banner()->text().contains(QStringLiteral("Push refused")),
			   "This update says where the branch stands, not that a push was refused: " + changes->banner()->text().toStdString());
		expect(window.feedback_recovery_shown().Step == core::feedback_recovery_step::fetch_and_update && window.feedback_recovery_shown().Offered, "the core offers Fetch and Update: " + std::string{ core::stable_name(window.feedback_recovery_shown().Step) });
		expect(!window.feedback_implement_button()->isEnabled() && window.feedback_implement_button()->toolTip().contains(QStringLiteral("Fetch and Update")),
			   "Implement waits for the branch and says why: " + window.feedback_implement_button()->toolTip().toStdString());
		auto* const update = window.feedback_update_button();
		expect(update != nullptr && update->isVisibleTo(&window) && update->isEnabled() && update->text() == QStringLiteral("Fetch and Update"), "the report's head offers Fetch and Update");
		expect(changes->update_button()->isVisibleTo(changes) && changes->update_button()->isEnabled() && changes->update_button()->text() == QStringLiteral("Fetch and Update"),
			   "and This update offers it under the standing line: hidden=" + std::to_string(changes->update_button()->isHidden()) + " enabled=" + std::to_string(changes->update_button()->isEnabled()) + " words="
				   + changes->update_button()->text().toStdString());
		const auto headSays = window.findChild<QLabel*>(QStringLiteral("workbenchFeedbackHeadDetail"))->text();
		expect(headSays.contains(QStringLiteral("Fetch and Update fetches it")) && headSays.contains(QStringLiteral("needs a clean tree")) && headSays.contains(QStringLiteral("No run starts until then"))
				   && !headSays.contains(QStringLiteral("fetches nothing")),
			   "the head says what the press will do: " + headSays.toStdString());
		capture(window, QStringLiteral("feedback-behind"));
		// The looks: held where the owner judges it, with the same real run.
		const auto hold = [&] {
			e2e::let_the_look_quit_and_check(window, window, aArgc == 8, [&s] { settle(s.Lanes); });
			if (aArgc == 8) {
				return EXIT_SUCCESS;
			}
			auto pump = QTimer{ };
			QObject::connect(&pump, &QTimer::timeout, &window, [&s] { s.Lanes.drain(); });
			pump.start(16);
			std::cout << "ATTENDED_RESPONSE_" << aLook << std::endl;
			return QApplication::exec();
		};
		if (aLook == "behind") {
			return hold();
		}
		window.feedback_implement_button()->click();
		settle(s.Lanes);
		expect(s.Runs.size() == runsBefore && window.feedback_stage_shown() == core::feedback_stage::proposal, "a press of the waiting Implement starts nothing");

		// Uncommitted changes: refused by name, the worktree as it was.
		write_file(worktree / "src" / "parser.cpp", "int count() { return 3; } // mine\n");
		update->click();
		tests::wait_for_state(
			[&] {
				settle(s.Lanes);
				return window.feedback_update_outcome()->isVisibleTo(&window);
			},
			"the update is refused for uncommitted changes");
		expect(window.feedback_update_outcome()->text().contains(QStringLiteral("has changes that are not committed")) && window.feedback_update_outcome()->text().contains(QStringLiteral("then Fetch and Update again")),
			   "refused by name, with what to do next: " + window.feedback_update_outcome()->text().toStdString());
		expect(trimmed(git->output(worktree, { "rev-parse", "HEAD" }, scratch)) == local && read_file(worktree / "src" / "parser.cpp") == "int count() { return 3; } // mine\n"
				   && trimmed(git->output(worktree, { "stash", "list" }, scratch)).empty(),
			   "the branch is not moved, the change is kept and nothing is stashed");
		capture(window, QStringLiteral("feedback-behind-refused"));
		(*git)(worktree, { "checkout", "--quiet", "--", "src/parser.cpp" });
		s.Drafts->changes().check_again();
		tests::wait_for_state(
			[&] {
				settle(s.Lanes);
				return s.Drafts->changes().projection().Running == application::local_changes_operation::none && window.feedback_recovery_shown().Offered;
			},
			"the clean worktree is read");

		// The press: fetched and fast-forwarded, nothing forced, nothing sent.
		update->click();
		tests::wait_for_state(
			[&] {
				settle(s.Lanes);
				return trimmed(git->output(worktree, { "rev-parse", "HEAD" }, scratch)) == ahead && !window.feedback_recovery_shown().BlocksRun
					&& s.Drafts->changes().projection().Running == application::local_changes_operation::none;
			},
			"the branch is brought up to the pull request", [&] { std::cerr << "recovery=" << core::stable_name(window.feedback_recovery_shown().Step) << " outcome=" << window.feedback_update_outcome()->text().toStdString() << '\n'; });
		expect(github.head() == ahead && github.Calls.empty(), "nothing was pushed and GitHub was not written");
		expect(window.feedback_implement_button()->isVisibleTo(&window), "the report stays in front after the press made in it");
		expect(read_file(worktree / "MAIN.md") == "from main\n" && trimmed(git->output(worktree, { "rev-list", "--count", ahead + "..HEAD" }, scratch)) == "0", "a fast-forward to GitHub's commit, with no commit of its own");
		expect(!update->isVisibleTo(&window) && changes->update_button()->isHidden() && !changes->banner()->text().contains(QStringLiteral("has commits this branch does not")),
			   "nothing is left to recover");
		// [[BPR-2674]]. The branch moved, so the draft's candidate was
		// behind the worktree. A pull request's worktree is followed: the
		// read that ends the update captures the new head with no Refresh
		// pressed, and Implement is offered again by itself.
		const auto capturesBefore = s.draft().Candidates.size();
		tests::wait_for_state(
			[&] {
				settle(s.Lanes);
				const auto* const latest = core::latest_candidate(s.draft());
				return latest != nullptr && core::canonical_hex(latest->Head).view() == ahead && !window.local_draft()->projection().RefreshOffered;
			},
			"the draft follows the updated branch without a press");
		expect(s.draft().Candidates.size() >= capturesBefore && !window.local_draft()->refresh_button()->isEnabled(), "nothing is left for Refresh to capture");
		tests::wait_for_state(
			[&] {
				settle(s.Lanes);
				return window.feedback_implement_button()->isEnabled() && window.feedback_stage_shown() == core::feedback_stage::proposal;
			},
			"Implement is offered again, on the report", [&] { std::cerr << "stage=" << static_cast<int>(window.feedback_stage_shown()) << " implement visible=" << window.feedback_implement_button()->isVisibleTo(&window) << " enabled=" << window.feedback_implement_button()->isEnabled()
																		 << " tip=" << window.feedback_implement_button()->toolTip().toStdString() << " asking=" << window.local_draft()->projection().Asking << " draft=" << window.local_draft()->projection().Draft.has_value()
																		 << " stageOfDraft=" << static_cast<int>(window.local_draft()->projection().Stage) << " shown=" << window.showing_local_draft() << " fixFailure=" << s.Drafts->change_runs().projection().Failure << '\n'; });

		// A run that changes nothing says so, item by item, with its reason.
		s.NoEdit = true;
		window.feedback_implement_button()->click();
		tests::wait_for_state(
			[&] {
				settle(s.Lanes);
				return s.Runs.size() > runsBefore && !application::running(s.Drafts->change_runs().projection()) && window.feedback_product_label()->isVisibleTo(&window);
			},
			"the fix run ended", [&] { std::cerr << "runs=" << s.Runs.size() - runsBefore << " running=" << application::running(s.Drafts->change_runs().projection()) << " refused=" << s.Drafts->change_runs().projection().Refused.has_value()
												 << " failure=" << s.Drafts->change_runs().projection().Failure << " labelHidden=" << window.feedback_product_label()->isHidden() << " labelSeen=" << window.feedback_product_label()->isVisibleTo(&window)
												 << " stage=" << static_cast<int>(window.feedback_stage_shown()) << " words=" << window.feedback_product_label()->text().toStdString() << '\n'; });
		const auto said = window.feedback_product_label()->text();
		expect(said.startsWith(QStringLiteral("The run changed no file and made no commit.")), "the report says plainly that nothing changed: " + said.toStdString());
		const auto claims = window.findChildren<QLabel*>(QStringLiteral("localChangeClaim"));
		expect(std::ranges::any_of(claims, [&window](const QLabel* const aClaim) { return aClaim->isVisibleTo(&window) && aClaim->text().contains(QStringLiteral("the lines the reviewers name are not in this checkout")); }),
			   "with the agent's own reason under it");
		expect(said.count(QStringLiteral("Fixture agent said nothing of this item.")) >= 1, "and each item the run was asked: " + said.toStdString());
		expect(!changes->banner()->text().contains(QStringLiteral("Push refused")) && github.head() == ahead && github.Calls.empty(), "no push was tried and none is said to have been refused");
		expect(trimmed(git->output(worktree, { "status", "--porcelain" }, scratch)).empty() && trimmed(git->output(worktree, { "rev-parse", "HEAD" }, scratch)) == ahead, "the worktree holds no change and no commit of the run");
		const auto* const turns = core::current_conversation(s.draft(), core::local_changes_thread, "fixture-claude");
		expect(turns != nullptr && turns->Turns.size() >= 2U && turns->Turns.back().Text.find("could not apply the fixes") != std::string::npos, "the run is kept as a turn of the draft's changes");
		expect(window.open_change_session_chat(), "the run's session opens");
		settle(s.Lanes);
		const auto transcript = window.change_session_chat()->chat_text();
		expect(transcript.contains(QStringLiteral("What BetterPullReview found after the run")) && transcript.contains(QStringLiteral("The run changed no file and made no commit.")),
			   "and the session says what was found after it: " + transcript.toStdString());
		capture(window, QStringLiteral("feedback-behind-no-change"));
		if (aLook == "no-change") {
			return hold();
		}
		return EXIT_SUCCESS;
	}
	if (aCase == interruption::from_home) {
		return_from_home(s, pushedBefore, aCase);
	} else if (aCase == interruption::raised_proposal) {
		return reopen();
	}
	window.feedback_implement_button()->click();
	settle(s.Lanes);
	expect(window.feedback_stage_shown() == core::feedback_stage::changes_and_replies, "the result: Changes and replies");
	expect(kept.Threads.size() == 4U, "four replies drafted");
	if (aCase == interruption::raised_result) {
		return reopen();
	}
	if (aCase == interruption::from_home) {
		expect(github.head() == pushedBefore && github.Calls.empty() && s.Questions == 0U && QApplication::activeModalWidget() == nullptr, "Implement sends nothing and asks nothing");
		auto* const third = window.feedback_respond_button();
		if (!third->isVisible() || !third->isEnabled() || third->text() != QStringLiteral("Push and post replies")) {
			const auto seen = window.feedback_response_plan();
			std::cerr << "Home plan visible=" << third->isVisible() << " enabled=" << third->isEnabled() << " words=" << third->text().toStdString() << " commit=" << (seen && seen->Commit) << " observed=" << (s.draft().FeedbackFix ? s.draft().FeedbackFix->Observed.Paths.size() : 0U) << " unstaged=" << s.Drafts->changes().projection().Status.Unstaged.size() << '\n';
		}
		expect(third->isVisible() && third->isEnabled() && third->text() == QStringLiteral("Push and post replies"), "the default plan needs no edit");
		third->click();
		tests::wait_for_state([&] {settle(s.Lanes);return standing(window)!=core::response_standing::running; }, "the three presses finish", [&] { print_steps(*feedback); });
		expect(standing(window) == core::response_standing::published && s.Presses == 3U && s.Questions == 0U && QApplication::activeModalWidget() == nullptr, "three presses from Home without a question");
		expect(github.head() != pushedBefore && github.Posted.size() == 4U && github.Requested == std::vector<std::string>{ "reviewer" } && github.Resolved.empty(), "the hosted head, all four replies, default re-request and no resolutions");
		return EXIT_SUCCESS;
	}
	const auto runFiles = [&] {
		auto files = std::vector<std::string>{ };
		for (const auto& change : s.Drafts->change_runs().projection().Changes) {
			files.push_back(change.Path);
		}
		std::ranges::sort(files);
		return files;
	}();
	expect(!runFiles.empty(), "the run changed files");
	if (s.ClaimNotes) {
		expect(s.draft().FeedbackFix && std::ranges::any_of(s.draft().FeedbackFix->Items, [](const auto& aItem) { return std::ranges::find(aItem.Files, "my-notes.txt") != aItem.Files.end(); }), "the run claimed my file without changing it");
		expect(s.draft().FeedbackFix->Observed.Paths == runFiles, "the host preserved every observed change including unreported files");
	}
	const auto t2Body = kept.body("T2");

	// My own file, which the run did not touch, and T3's reply held back.
	const auto notes = worktree / "my-notes.txt";
	write_file(notes, "My own notes, not for this commit.\n");
	kept.HeldBack = { "T3" };
	kept.present(window);
	s.Drafts->changes().refresh();
	tests::wait_for_state(
		[&] {
			settle(s.Lanes);
			const auto plan = window.feedback_response_plan();
			return plan && plan->Commit && std::ranges::find(plan->Commit->LeftOut, std::string{ "my-notes.txt" }) != plan->Commit->LeftOut.end();
		},
		"the worktree's status names my file");

	// AC01: the result page is the plan.
	auto* const part    = window.feedback_response_part();
	auto* const respond = window.feedback_respond_button();
	expect(part->isVisibleTo(feedback) && respond->isVisibleTo(feedback) && respond->isEnabled() && respond->text() == QStringLiteral("Push and post replies"),
		   "AC01: the result page shows the plan, and Push and post replies is the one press");
	const auto plan = *window.feedback_response_plan();
	expect(plan.Commit->Files == runFiles && plan.Commit->LeftOut == std::vector<std::string>{ "my-notes.txt" }, "AC01, AC03: the commit takes exactly the run's files; mine is named and left out");
	expect(plan.Commit->Subject == "Address the review feedback on the parser" && window.feedback_response_subject()->text() == QString::fromStdString(plan.Commit->Subject)
			   && !window.feedback_response_subject()->isReadOnly(),
		   "AC01: the commit's words are the drafted ones, and editable");
	expect(window.findChild<QLabel*>(QStringLiteral("workbenchFeedbackResponseFiles"))->text().contains(QStringLiteral("Not included, left as they are: my-notes.txt")),
		   "AC03: the page names what is left out");
	auto replyItems = std::vector<std::pair<std::string, bool>>{ };
	for (const auto& reply : plan.Replies) {
		replyItems.emplace_back(reply.Item, reply.HeldBack);
	}
	expect(replyItems == std::vector<std::pair<std::string, bool>>{ { "thread:T2", false }, { "thread:T3", true }, { "thread:T4", false }, { "thread:T1", false } },
		   "AC01: each reply as it will be posted, in the replies' order, the held-back one shown");
	expect(std::ranges::find(plan.Replies, std::string{ "thread:T1" }, &core::response_reply::Item)->Fixed, "AC01: a fixed item's reply ends with the commit");
	auto* const request = window.feedback_response_tick("request:reviewer");
	auto* const resolve = window.feedback_response_tick("resolve:T1");
	expect(request != nullptr && request->isChecked(), "AC05: re-request review is ticked by default for the reviewer who requested changes");
	expect(resolve != nullptr && !resolve->isChecked(), "AC05: nothing is resolved unless ticked");
	resolve->click();
	settle(s.Lanes);
	expect(window.feedback_response_tick("resolve:T1")->isChecked(), "T1 ticked to resolve");
	capture(window, QStringLiteral("feedback-response-plan"));

	const auto headBefore = trimmed(git->output(worktree, { "rev-parse", "HEAD" }, scratch));

	// [[BPR-2112]]. Each look starts with its own freshly prepared local
	// repository and the same real run as the assertions above. Hold the
	// window at the requested step. Only the bare repository receives Git.
	if (!aLook.empty()) {
		if (aLook == "refused") {
			const auto other = root / "other";
			(*git)(root, { "clone", "--quiet", "--branch", "feature/tokens", hosted.string(), other.string() });
			commit(*git, other, "OTHER.md", "someone else\n", "another push");
			(*git)(other, { "push", "--quiet", "origin", "feature/tokens" });
		}
		if (aLook == "replies") {
			window.set_replies_context({ .Number = 7U, .Viewer = "author", .Threads = source().Threads, .Patches = { { "src/parser.cpp", "@@ -0,0 +1,4 @@\n+int count()\n+{\n+\treturn 2;\n+}\n" }, { "src/lexer.cpp", "@@ -0,0 +1,4 @@\n+int lex()\n+{\n+\treturn 0;\n+}\n" } } });
			// The sheet dispatches the same commands as the ordinary review.
			// In the sample only this temporary draft roster receives them.
			window.set_replies_dispatch([&](const core::revisioned_review_draft_command& aChange) {
				const auto id = std::ranges::find(kept.Ids, aChange.Command.Id.value(), &std::pair<std::string, std::uint64_t>::second);
				if (id == kept.Ids.end()) {
					return;
				}
				const auto& thread = id->first;
				if (aChange.Command.Kind == core::review_draft_command_kind::discard) {
					kept.posted(thread);
				} else if (aChange.ChangeHeldBack) {
					std::erase(kept.HeldBack, thread);
					if (aChange.HeldBack) {
						kept.HeldBack.push_back(thread);
					}
				} else if (auto entry = std::ranges::find(kept.Threads, thread, &std::pair<std::string, std::string>::first); entry != kept.Threads.end()) {
					entry->second = aChange.Command.Body;
				}
				kept.present(window);
			});
			window.feedback_replies_button()->click();
			settle(s.Lanes);
			for (const auto& entry : window.replies_shown().Entries) {
				const auto tokens = window.replies_view_sheet()->coloured_code_tokens_for(entry.Id);
				expect(!entry.Code.empty() && tokens > 0U, "the C++ excerpt in each reply has syntax colours, including held replies");
				std::cout << "reply-code: " << entry.Path << " tokens=" << tokens << '\n';
			}
			expect(window.replies_open() && window.replies_view_sheet()->isVisible() && window.replies_shown().Entries.size() == 4U && github.Calls.empty(), "the four replies open together without publication");
		} else if (aLook != "plan") {
			const auto before = github.head();
			respond->click();
			tests::wait_for_state(
				[&] {
					settle(s.Lanes);
					return aLook == "refused" ? standing(window) == core::response_standing::stopped && shows(*feedback, "push:=failed")
											  : standing(window) == core::response_standing::published;
				},
				"the response reached the chosen step", [&] { print_steps(*feedback); });
			if (aLook == "refused") {
				expect(github.Calls.empty() && github.head() == before && shows(*feedback, "commit:=done"), "the refused push left only a local commit");
			} else {
				check_published_steps(window, *feedback);
				expect(github.head() != before && github.posted("T1") == 1U && github.posted("T2") == 1U && github.posted("T3") == 0U && github.posted("T4") == 1U
						   && window.feedback_shown().Done.size() == 3U,
					   "the sample published only the selected replies and marked them Done");
			}
		}
		settle(s.Lanes);
		expect(feedback->isVisible() && part->isVisibleTo(feedback), "the response page is visible");
		capture(window, QStringLiteral("feedback-response-look-") + QString::fromStdString(std::string{ aLook }));
		if (aArgc == 8 && std::string_view{ aArgv[7] } == "--check") {
			if (aLook == "replies") {
				auto* const button = window.replies_view_sheet()->hold_button_for(window.replies_shown().Entries.front().Id);
				expect(button && button->isEnabled(), "holding a draft is available");
				button->click();
				settle(s.Lanes);
				expect(kept.HeldBack.size() == 2U && github.Calls.empty(), "holding a second reply changes only the draft");
			}
			e2e::let_the_look_quit_and_check(window, window, true, [&s] { settle(s.Lanes); });
			return EXIT_SUCCESS;
		}
		e2e::let_the_look_quit(window);
		auto pump = QTimer{ };
		QObject::connect(&pump, &QTimer::timeout, &window, [&s] { s.Lanes.drain(); });
		pump.start(16);
		std::cout << "ATTENDED_RESPONSE_" << aLook << std::endl;
		return QApplication::exec();
	}

	if (aCase == interruption::journal_failure) {
		auto committed = false;
		auto saved     = std::function<void(bool)>{ };
		window.set_feedback_response_local({
			.Commit = [&](core::local_commit_request) { committed = true; },
			.Record = [&](const core::feedback_response_record& aRecord, std::function<void(bool)> aSaved) {
				if (aSaved) {
					expect(aRecord.Steps.front().State == core::response_step_state::running, "the record describes the effect about to start");
					saved = std::move(aSaved);
				} },
		});
		respond->click();
		settle(s.Lanes);
		expect(saved && !committed && github.Calls.empty(), "the press waits for durable storage");
		saved(false);
		settle(s.Lanes);
		expect(!committed && github.Calls.empty() && standing(window) == core::response_standing::stopped, "a refused journal save starts nothing and leaves a retry");
		window.set_feedback_response_local({ });
		return EXIT_SUCCESS;
	}

	// AC03: a hook that refuses the commit: nothing is pushed or posted.
	const auto hook = worktree / ".git" / "hooks" / "pre-commit";
	write_file(hook, "#!/bin/sh\necho 'The course refuses this commit.' >&2\nexit 1\n");
	std::filesystem::permissions(hook, std::filesystem::perms::owner_all);
	respond->click();
	tests::wait_for_state(
		[&] {
			settle(s.Lanes);
			return standing(window) == core::response_standing::stopped;
		},
		"the refused commit stops the response", [&] { print_steps(*feedback); });
	expect(steps_shown(*feedback).front().starts_with("commit:") && steps_shown(*feedback).front().ends_with("=failed") && shows(*feedback, "push:=not_run"),
		   "AC08: the commit failed and every later step is not run");
	expect(github.Calls.empty() && github.head() == pushedBefore && trimmed(git->output(worktree, { "rev-parse", "HEAD" }, scratch)) == headBefore,
		   "AC03: a refused hook commits, pushes and posts nothing");
	expect(respond->text() == QStringLiteral("Resume") && respond->isEnabled(), "Resume is offered");
	capture(window, QStringLiteral("feedback-response-hook-refused"));
	std::filesystem::remove(hook);

	// AC02: GitHub's branch moved on: the commit is made, the push refused, nothing posted.
	const auto other = root / "other";
	(*git)(root, { "clone", "--quiet", "--branch", "feature/tokens", hosted.string(), other.string() });
	commit(*git, other, "OTHER.md", "someone else\n", "another push");
	(*git)(other, { "push", "--quiet", "origin", "feature/tokens" });
	const auto moved = github.head();
	respond->click();
	tests::wait_for_state(
		[&] {
			settle(s.Lanes);
			return standing(window) == core::response_standing::stopped && shows(*feedback, "push:=failed");
		},
		"the refused push stops the response", [&] { print_steps(*feedback); });
	const auto made = trimmed(git->output(worktree, { "rev-parse", "HEAD" }, scratch));
	expect(made != headBefore && window.feedback_response_shown()->Made == made && steps_shown(*feedback).front() == "commit:=done", "the commit was made");
	expect(github.Calls.empty() && github.head() == moved, "AC02: a refused push is never forced, and nothing is posted");
	expect(trimmed(git->output(worktree, { "log", "-1", "--format=%s" }, scratch)) == "Address the review feedback on the parser", "the commit carries its subject");
	expect(lines_of(git->output(worktree, { "show", "--name-only", "--format=", "HEAD" }, scratch)) == runFiles, "AC03: the commit holds exactly the run's files");
	expect(read_file(notes) == "My own notes, not for this commit.\n" && git->output(worktree, { "status", "--porcelain" }, scratch).find("my-notes.txt") != std::string::npos,
		   "AC03: my own file is left in place, uncommitted");
	capture(window, QStringLiteral("feedback-response-push-refused"));
	// GitHub's branch back where it was, as when the other push is undone.
	(*git)(hosted, { "update-ref", "refs/heads/feature/tokens", pushedBefore });

	if (aCase == interruption::new_commit) {
		commit(*git, worktree, "extra.txt", "outside the preview\n", "a later commit");
		const auto reads = github.Reads;
		respond->click();
		tests::wait_for_state(
			[&] {
				settle(s.Lanes);
				return github.Reads > reads && standing(window) == core::response_standing::stopped && respond->text() != QStringLiteral("Resume");
			},
			"a different local tip stops publication", [&] { print_steps(*feedback); });
		expect(github.head() == pushedBefore && github.Calls.empty(), "Resume cannot push a later commit or send replies");
		return EXIT_SUCCESS;
	}
	if (aCase == interruption::new_comment) {
		github.Hold = true;
		respond->click();
		tests::wait_for_state(
			[&] {
				settle(s.Lanes);
				return github.Held.has_value();
			},
			"the head observation is pending", [&] { print_steps(*feedback); });
		expect(s.draft().FeedbackResponse && s.draft().FeedbackResponse->Steps[2].State == core::response_step_state::running,
			   "the running observation and completed push are saved before the answer");
		auto newer = source();
		newer.Threads.at(1).Posts.push_back({ .Id = "new-reviewer-post", .Author = "reviewer", .Body = "Please hold off." });
		window.set_feedback_source(newer);
		window.set_replies_context({ .Number = 7U, .Viewer = "author", .Threads = newer.Threads });
		settle(s.Lanes);
		github.release();
		tests::wait_for_state(
			[&] {
				settle(s.Lanes);
				return standing(window) != core::response_standing::running;
			},
			"a changed conversation stops the response", [&] { print_steps(*feedback); });
		expect(standing(window) == core::response_standing::stopped && github.Posted.empty() && github.Calls.size() == 1U,
			   "a newer reviewer comment leaves every draft unsent");
		return EXIT_SUCCESS;
	}
	// A matching branch never substitutes for an accepted PR observation.
	github.RejectObservation = true;
	for (auto attempt = std::size_t{ 1U }; attempt <= 2U; ++attempt) {
		respond->click();
		tests::wait_for_state(
			[&] {
				settle(s.Lanes);
				return standing(window) == core::response_standing::stopped && github.Calls.size() >= attempt;
			},
			"the PR head must be observed on each retry", [&] { print_steps(*feedback); });
		expect(github.head() == made && github.Posted.empty() && github.Calls.size() == attempt && github.Calls.back().first == "observe",
			   "a failed PR observation blocks all replies even after a successful push");
	}
	github.RejectObservation = false;
	github.Calls.clear();
	// AC02, AC04: resumed, the push and the replies in order; GitHub refuses T4.
	github.Refuse = { "T4" };
	respond->click();
	tests::wait_for_state(
		[&] {
			settle(s.Lanes);
			return standing(window) == core::response_standing::stopped && github.Calls.size() >= 3U;
		},
		"the refused reply stops the response", [&] { print_steps(*feedback); });
	expect(github.head() == made, "AC02: the push sent the commit");
	expect(github.Calls == std::vector<std::pair<std::string, std::string>>{ { "observe", made }, { "reply:T2", made }, { "reply:T4", made } },
		   "AC02: GitHub's head observed at the commit before any reply, then the replies in order");
	expect(github.text("T2") == t2Body, "AC01: a reply to an item not fixed is posted as drafted");
	expect(github.posted("T2") == 1U && github.posted("T4") == 0U && github.posted("T1") == 0U, "AC04: the earlier reply stays posted, the later ones unsent");
	expect(shows(*feedback, "reply:thread:T2=done") && shows(*feedback, "reply:thread:T4=failed") && shows(*feedback, "reply:thread:T1=not_run") && shows(*feedback, "resolve:T1=not_run"),
		   "AC08: done, failed and not run, each step");
	capture(window, QStringLiteral("feedback-response-reply-refused"));

	// AC04: resumed, T4's answer is lost: GitHub is read before anything is sent again.
	github.Lose = { "T4" };
	respond->click();
	tests::wait_for_state(
		[&] {
			settle(s.Lanes);
			return standing(window) == core::response_standing::stopped && core::response_needs_read(*window.feedback_response_shown());
		},
		"the lost answer stops the response", [&] { print_steps(*feedback); });
	expect(github.posted("T2") == 1U && github.posted("T4") == 1U && github.posted("T1") == 0U && github.Calls.size() == 4U, "AC04: resume sent only the remainder, and stopped at the lost answer");
	expect(window.feedback_response_note()->isVisibleTo(feedback) && window.feedback_response_note()->text().contains(QStringLiteral("reads GitHub first")),
		   "the page says GitHub is read before resuming");
	capture(window, QStringLiteral("feedback-response-answer-lost"));

	// AC08: while a step waits on GitHub, the window takes other gestures.
	github.Hold     = true;
	const auto read = github.Reads;
	respond->click();
	tests::wait_for_state(
		[&] {
			settle(s.Lanes);
			return github.Held.has_value();
		},
		"a step waits on GitHub", [&] { print_steps(*feedback); });
	expect(github.Reads == read + 1U && github.posted("T4") == 1U && github.Calls.size() == 5U && github.Calls[4].first == "reply:T1",
		   "AC04: GitHub was read first, and T4, which it has, is not sent again");
	expect(respond->text() == QStringLiteral("Publishing…") && !respond->isEnabled() && standing(window) == core::response_standing::running, "AC08: the press shows it is publishing");
	expect(shows(*feedback, "reply:thread:T4=done") && shows(*feedback, "reply:thread:T1=running") && shows(*feedback, "resolve:T1=waiting"),
		   "AC08: the read found T4 done; T1 runs; the rest waits");
	window.toggle_feedback_selection("thread:T5");
	settle(s.Lanes);
	expect(window.feedback_selected() == std::vector<std::string>{ "thread:T5" }, "AC08: other work does not wait on the response");
	window.toggle_feedback_selection("thread:T5");
	settle(s.Lanes);
	capture(window, QStringLiteral("feedback-response-running"));
	github.release();
	tests::wait_for_state(
		[&] {
			settle(s.Lanes);
			return standing(window) == core::response_standing::published;
		},
		"the response is published", [&] { print_steps(*feedback); });
	expect(github.Calls.size() == 7U && github.Calls[5].first == "resolve:T1" && github.Calls[6].first == "request:reviewer",
		   "AC05: the rest in order: the last reply, the resolution ticked, the review asked again");
	expect(github.posted("T1") == 1U && github.posted("T2") == 1U && github.posted("T4") == 1U && github.posted("T3") == 0U, "AC04, AC05: every reply posted once, the held-back one never");
	expect(github.text("T1").ends_with("\n\nFixed in " + made + "."), "AC01: a fixed item's reply ends with the commit");
	expect(s.draft().FeedbackResponse && core::response_standing_of(*s.draft().FeedbackResponse) == core::response_standing::published, "the response is kept on the draft");

	// AC06: each item whose reply was posted is Done.
	auto done = std::vector<std::string>{ };
	for (const auto& item : window.feedback_shown().Done) {
		done.push_back(item.Id);
	}
	std::ranges::sort(done);
	expect(done == std::vector<std::string>{ "thread:T1", "thread:T2", "thread:T4" }, "AC06: the items whose reply was posted are Done");
	expect(std::ranges::none_of(window.feedback_shown().Items, [](const core::feedback_item& aItem) { return aItem.Id == "thread:T1"; }), "AC06: a Done item leaves the list");
	expect(read_file(notes) == "My own notes, not for this commit.\n", "my own file still left as it was");
	check_published_steps(window, *feedback);
	capture(window, QStringLiteral("feedback-response-published"));

	// With nothing to push, the press reads Post replies.
	kept.keep("T5", "I will open a separate pull request for that.");
	kept.present(window);
	tests::wait_for_state(
		[&] {
			settle(s.Lanes);
			return respond->isVisibleTo(feedback) && respond->text() == QStringLiteral("Post replies");
		},
		"Post replies, with nothing to push", [&] { std::cout << "BUTTON " << respond->text().toStdString() << " visible=" << respond->isVisibleTo(feedback) << '\n'; });
	return EXIT_SUCCESS;
}

auto main(int aArgc, char** aArgv) -> int
try {
	QApplication app{ aArgc, aArgv };
	if (aArgc >= 6 && std::string_view{ aArgv[5] } == "--attended-response") {
		if ((aArgc != 7 && aArgc != 8) || (aArgc == 8 && std::string_view{ aArgv[7] } != "--check")
			|| !tests::workspace_contract::git_from(aArgc, aArgv) || std::string_view{ aArgv[3] } != "--agent") {
			return EXIT_FAILURE;
		}
		const auto look = std::string_view{ aArgv[6] };
		// [[BPR-2664]]. `behind`: the pull request moved ahead, before any
		// press. `no-change`: after Fetch and Update, a fix run that changed nothing.
		if (look != "refused" && look != "published" && look != "plan" && look != "replies" && look != "raised-proposal" && look != "raised-result" && look != "behind" && look != "no-change") {
			return EXIT_FAILURE;
		}
		const auto scenario = look == "behind" || look == "no-change" ? interruption::behind : look == "raised-proposal" ? interruption::raised_proposal
			: look == "raised-result"                                                                                    ? interruption::raised_result
																														 : interruption::unchanged;
		const auto result   = course(aArgc, aArgv, scenario, look);
		if (result == EXIT_SUCCESS && aArgc == 8) {
			std::cout << "ATTENDED_RESPONSE_" << look << std::endl;
		}
		return result;
	}
	for (const auto scenario : { interruption::behind, interruption::conflict, interruption::manual, interruption::from_home, interruption::raised_proposal, interruption::raised_result, interruption::journal_failure, interruption::new_commit, interruption::new_comment, interruption::unchanged }) {
		if (course(aArgc, aArgv, scenario) != EXIT_SUCCESS) {
			return EXIT_FAILURE;
		}
	}
	std::cout << "feedback-response-desktop-public-path:pass\n";
	return EXIT_SUCCESS;
} catch (const std::exception& aError) {
	std::cerr << "feedback-response-desktop-public-path:fail " << aError.what() << '\n';
	return EXIT_FAILURE;
}
