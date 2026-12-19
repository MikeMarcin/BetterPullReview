#include "../git_contract/windows_system_root.hpp"
#include "../sqlite_contract/scratch_root.hpp"
#include "../support/document_tab_stand_in.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "../workspace_contract/workspace_fixture.hpp"
#include "attended_look_quit_probe.hpp"
#include "bpr/application/manual_executor.hpp"
#include "bpr/core/feedback_evaluation.hpp"
#include "bpr/core/feedback_replies.hpp"
#include "bpr/core/feedback_result.hpp"
#include "bpr/core/feedback_workflow.hpp"
#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/local_change_card.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "local_draft_desktop.hpp"
#include "local_draft_fixture_remote.hpp"
#include "local_draft_open_diagnostic.hpp"

#include <QApplication>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QProcess>
#include <QPushButton>
#include <QTabBar>
#include <QTimer>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <vector>

/// \file
/// \brief RFC-BPR-0145 ([[BPR-2572]]) AC04 to AC06 through the real workbench
/// window and the real local-draft composition, on a real Git worktree whose
/// draft is associated with its pull request, signed out, with the fixture
/// agent (`bpr_fixture_agent`) answering in the worktree.
///
/// Implement is one press: Stop ends a first press where it is and nothing
/// follows; the second press takes the proposal as shown, runs one change run
/// over the items to fix (an item that needs my answer and has none is left
/// open), then drafts a reply for every item with a disposition and the
/// commit's words, which wait in the commit box. The result lists the changes
/// with their attribution (each file kept without a press), the replies,
/// marked as the agent's until edited, and what was not done. Two rounds of
/// Iterate… follow hand edits to a file and a reply: each is a further turn
/// of the same Changes session over the changes already there, leaves the
/// file and the reply I edited unless I selected them, redrafts only the
/// replies it affected and marks what changed. Nothing commits, pushes or
/// posts.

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
		e2e::set_local_draft_fixture_remote(aGit, primary, hosted, "https://github.com/acme/parser.git");
		aGit(primary, { "checkout", "--quiet", "-b", "feature/tokens" });
		commit(aGit, primary, "src/parser.cpp", "int count()\n{\n\treturn 2;\n}\n", "count tokens");
		commit(aGit, primary, "src/lexer.cpp", "int lex()\n{\n\treturn 0;\n}\n", "lex tokens");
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
		application::manual_executor                    Lanes;
		std::unique_ptr<qt::workbench_window>           Window;
		std::unique_ptr<app::local_draft_desktop>       Drafts;
		std::vector<application::local_draft_agent_run> Runs;
		/// When set, runs while a change run is with the agent (the run's
		/// work visible, Stop pressed) and makes it answer nothing.
		std::function<void()> DuringChange;

		session(const std::filesystem::path& aProfile, const std::filesystem::path& aGit, const std::filesystem::path& aWorktree, const QString& aAgent)
		{
			Window = std::make_unique<qt::workbench_window>();
			Window->resize(1280, 900);
			Window->show();
			// [[BPR-2634]]. The window's tab host, as the application composes
			// it: Feedback's report is a document's tab.
			tests::stand_in_for_document_tabs(*Window);
			Drafts = std::make_unique<app::local_draft_desktop>(*Window, aProfile, aGit, bpr::tests::git_contract::windows_system_root(), Lanes, Lanes, app::local_draft_syntax{ }, &Lanes);
			Drafts->set_change_questions([](const std::string&) { return true; }, [](const std::string&) { return true; });
			Drafts->set_folder_chooser([chosen = QString::fromStdString(aWorktree.string())] { return chosen; });
			Drafts->set_agent(
				[this, aAgent](const application::local_draft_agent_run& aRun, const std::stop_token) {
					Runs.push_back(aRun);
					if (aRun.Change && DuringChange) {
						std::exchange(DuringChange, nullptr)();
						return application::local_draft_agent_answer{ .Answered = false, .Failure = "The agent stopped." };
					}
					return run_fixture(aAgent, aRun);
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
			settle(Lanes);
			Window->set_document_tab_dispatch({ });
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
		std::size_t                                      Redrafts = 0U;

		[[nodiscard]] auto body(const std::string& aThread) const -> std::string
		{
			const auto found = std::ranges::find(Threads, aThread, &std::pair<std::string, std::string>::first);
			return found == Threads.end() ? std::string{ } : found->second;
		}
		void present(qt::workbench_window& aWindow) const
		{
			auto roster = core::draft_roster{ };
			for (std::size_t index = 0U; index < Threads.size(); ++index) {
				roster.Entries.push_back({ .Id            = core::review_draft_id{ 100U + index },
										   .Revision      = 1U,
										   .Standing      = core::draft_standing::reply,
										   .Path          = "src/parser.cpp",
										   .ReplyToThread = Threads[index].first,
										   .Body          = Threads[index].second });
			}
			aWindow.present_draft_roster(std::move(roster));
		}
	};

	auto labels(const QWidget& aPage, const QString& aName) -> std::vector<QLabel*>
	{
		auto out = std::vector<QLabel*>{ };
		for (auto* const label : aPage.findChildren<QLabel*>(aName)) {
			if (label->isVisibleTo(&aPage)) {
				out.push_back(label);
			}
		}
		return out;
	}

	/// Which items a visible part names, by its holder's `bprFeedbackItem`.
	auto changed_items(const QWidget& aPage) -> std::vector<std::string>
	{
		auto out = std::vector<std::string>{ };
		for (auto* const mark : labels(aPage, QStringLiteral("workbenchFeedbackFixChanged"))) {
			for (auto* at = mark->parentWidget(); at != nullptr; at = at->parentWidget()) {
				if (at->objectName() == QStringLiteral("workbenchFeedbackItem")) {
					out.push_back(at->property("bprFeedbackItem").toString().toStdString());
					break;
				}
			}
		}
		std::ranges::sort(out);
		return out;
	}

	auto reply_block(const QWidget& aPage, const std::string& aItem) -> QWidget*
	{
		for (auto* const block : aPage.findChildren<QWidget*>(QStringLiteral("workbenchFeedbackReply"))) {
			if (block->property("bprFeedbackItem").toString().toStdString() == aItem) {
				return block;
			}
		}
		return nullptr;
	}

	void iterate(qt::workbench_window& aWindow, application::manual_executor& aLanes, const QString& aWords)
	{
		auto* const button = aWindow.feedback_iterate_button();
		expect(button->isVisibleTo(aWindow.author_feedback_page()) && button->isEnabled(), "AC05: Iterate… is offered on the result");
		button->click();
		settle(aLanes);
		auto* const field = aWindow.feedback_iterate_field();
		expect(field->isVisibleTo(aWindow.author_feedback_page()) && field->placeholderText() == QStringLiteral("Say what to change in the result"), "AC05: Iterate… is a field, not a dialog");
		field->setText(aWords);
		Q_EMIT field->returnPressed();
		settle(aLanes);
	}
}

auto main(int aArgc, char** aArgv) -> int
try {
	QApplication app{ aArgc, aArgv };
	const auto   git = tests::workspace_contract::git_from(aArgc, aArgv);
	if (!git || aArgc < 5) {
		std::cout << "feedback-result-desktop-public-path:skipped (no Git or fixture agent)\n";
		return EXIT_SUCCESS;
	}
	const auto gitExecutable = std::filesystem::canonical(std::filesystem::path{ aArgv[2] });
	const auto agent         = QString::fromStdString(std::filesystem::canonical(std::filesystem::path{ aArgv[4] }).string());
	auto       profileRoot   = tests::sqlite_contract::scratch_root{ "feedback-result-profile" };
	auto       scratchRoot   = tests::sqlite_contract::scratch_root{ "feedback-result-worktrees" };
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
				kept.Threads.emplace_back(thread, body);
				++made;
			} else if (aReplace) {
				found->second = body;
				++kept.Redrafts;
				++made;
			}
		}
		kept.present(window);
		aDone(made);
	});
	const auto headBefore = git->output(worktree, { "rev-parse", "HEAD" }, scratchRoot.path() / "head.txt");

	// The build check and T2 decided Fix by hand, then the proposal.
	page->set_feedback_disposition("check:build", core::feedback_disposition::fix, "run-1");
	settle(s.Lanes);
	page->set_feedback_disposition("thread:T2", core::feedback_disposition::fix, "c2");
	settle(s.Lanes);
	window.feedback_address_button()->click();
	settle(s.Lanes);
	expect(s.Runs.size() == 1U && s.draft().Evaluation && window.feedback_stage_shown() == core::feedback_stage::proposal, "the proposal");
	expect(core::evaluation_of(s.draft().Evaluation, s.item("thread:T5")).Proposal->Verdict == core::feedback_verdict::needs_your_answer, "T5 needs my answer, and I give none");
	auto* const implement = window.feedback_implement_button();
	auto* const stop      = window.feedback_stop_button();

	// AC04: Stop while the run works ends it where it is; nothing follows it.
	auto stopShown = false;
	s.DuringChange = [&] {
		settle(s.Lanes);
		stopShown = stop->isVisibleTo(feedback) && stop->isEnabled() && !implement->isVisibleTo(feedback);
		stop->click();
	};
	implement->click();
	settle(s.Lanes);
	expect(stopShown, "AC04: while the run works, Stop is there and the decision is not");
	expect(s.Runs.size() == 2U && s.Runs[1].Change, "the stopped press ran its change run and drafted nothing after it");
	expect(kept.Threads.empty() && !window.local_draft()->projection().Asking, "AC04: no reply is drafted after Stop");
	expect(git->output(worktree, { "rev-parse", "HEAD" }, scratchRoot.path() / "head.txt") == headBefore, "no commit");

	// AC04: one press, no question between: the fix run, then the replies and the commit's words.
	expect(implement->isVisibleTo(feedback) && implement->isEnabled(), "Implement is offered again");
	implement->click();
	settle(s.Lanes);
	expect(s.Runs.size() == 4U && s.Runs[2].Change && !s.Runs[3].Change, "AC04: one change run, then one read-only drafting run, with no press between");
	const auto fix = s.Runs[2];
	expect(fix.Prompt.find("Fix the review feedback accepted on this pull request: 4 items.") == 0U && fix.Prompt.find("thread:T5") == std::string::npos
			   && fix.Instructions.find("Make no commit") != std::string::npos,
		   "AC04: the run is over the items to fix, makes no commit, and leaves the unanswered item alone");
	expect(!s.item("thread:T5").Disposition && s.item("thread:T1").Disposition == core::feedback_disposition::fix && s.item("review:R1").Disposition == core::feedback_disposition::fix
			   && s.item("thread:T2").Disposition == core::feedback_disposition::fix,
		   "AC04: the dispositions accepted as shown, mine kept, Needs your answer untouched");
	const auto drafting = s.Runs[3];
	expect(drafting.Prompt.find("Draft a reply to the review feedback on this pull request:") != std::string::npos && drafting.Prompt.find("thread:T5") == std::string::npos
			   && drafting.Prompt.find("add \"commit\": {") != std::string::npos,
		   "AC04: a reply for every item with a disposition, and the commit's words, asked after the run");
	const auto& suggestion = s.Drafts->changes().projection().Suggestion;
	expect(suggestion && suggestion->Subject == "Address the review feedback on the parser" && suggestion->Description.find("fixture agent") != std::string::npos,
		   "AC04: the drafted commit subject and description wait in the commit box");
	expect(git->output(worktree, { "rev-parse", "HEAD" }, scratchRoot.path() / "head.txt") == headBefore, "AC04: the agent made no commit");
	expect(window.feedback_stage_shown() == core::feedback_stage::changes_and_replies, "the result: Changes and replies");

	// AC05: the result: the changes with their attribution, kept without a press.
	auto* const card = window.feedback_change_card();
	expect(card->isVisibleTo(feedback) && s.Drafts->change_runs().projection().Changes.size() == 3U, "the run's changes on Feedback");
	for (const auto& change : s.Drafts->change_runs().projection().Changes) {
		const auto* const state = card->findChild<QLabel*>(QStringLiteral("localChangeState:") + QString::fromStdString(change.Path));
		expect(card->button(change.Path, true) == nullptr && card->button(change.Path, false) != nullptr && state != nullptr && state->text() == QStringLiteral("Kept"),
			   "AC05: a file not reverted is kept without a press; Revert is the one choice");
	}
	expect(card->findChild<QLabel*>(QStringLiteral("localChangeAttribution:src/parser.cpp")) != nullptr, "AC05: each file with the items the agent attributes it to");
	// What was not done: the check it could not fix, with why, and the item waiting for my answer.
	auto notDone = std::vector<std::pair<std::string, std::string>>{ };
	for (auto* const line : labels(*feedback, QStringLiteral("workbenchFeedbackNotDoneItem"))) {
		notDone.emplace_back(line->property("bprFeedbackItem").toString().toStdString(), line->property("bprKind").toString().toStdString());
	}
	expect(notDone == std::vector<std::pair<std::string, std::string>>{ { "thread:T5", "waiting_for_answer" }, { "check:build", "could_not" } },
		   "AC04, AC05: what was not done is listed, and asks nothing");
	expect(labels(*feedback, QStringLiteral("workbenchFeedbackNotDoneItem")).back()->text().contains(QStringLiteral("could not reproduce")), "with the run's reason");
	// AC06: each reply an ordinary draft on its conversation, marked as the agent's.
	expect(kept.Threads.size() == 4U && kept.body("T5").empty() && kept.body("T1").starts_with("Fixed as you asked"), "AC06: the drafted replies are the pull request's own unsent drafts");
	expect(s.draft().FeedbackReplies && s.draft().FeedbackReplies->Round == 1U, "the agent's words are kept beside them");
	for (const auto& [thread, body] : kept.Threads) {
		auto* const block = reply_block(*feedback, "thread:" + thread);
		auto* const lead  = block != nullptr ? block->findChild<QLabel*>(QStringLiteral("workbenchFeedbackReplyLead")) : nullptr;
		expect(block != nullptr && block->isVisibleTo(feedback) && block->property("bprAgentDrafted").toBool() && lead->text() == QStringLiteral("Drafted by the agent, unsent"),
			   "AC06: each reply is marked as drafted by the agent");
	}
	capture(window, QStringLiteral("feedback-result"));

	// I edit a file and a reply by hand.
	const auto notes = worktree / "fixture-notes.txt";
	write_file(notes, "My own notes, not the agent's.\n");
	const auto mine                                                                                           = std::string{ "I made the lexer return the count of tokens it read." };
	std::ranges::find(kept.Threads, std::string{ "T2" }, &std::pair<std::string, std::string>::first)->second = mine;
	kept.present(window);
	settle(s.Lanes);
	{
		auto* const block = reply_block(*feedback, "thread:T2");
		expect(!block->property("bprAgentDrafted").toBool() && block->findChild<QLabel*>(QStringLiteral("workbenchFeedbackReplyLead"))->text() == QStringLiteral("Your reply, unsent"),
			   "AC06: an edited reply is no longer marked as the agent's");
	}
	const auto* const session0 = core::current_conversation(s.draft(), core::local_changes_thread, "fixture-claude");
	expect(session0 != nullptr && session0->Handle == changes_session, "the Changes session keeps its handle");
	const auto sessionId = session0->Id;
	const auto turns0    = session0->Turns.size();

	// Iterate… round one, about the whole result.
	iterate(window, s.Lanes, QStringLiteral("Name the constant instead of returning a literal."));
	expect(s.Runs.size() == 6U && s.Runs[4].Change && !s.Runs[5].Change, "AC05: a change run, then the replies it affected redrafted");
	const auto round1 = s.Runs[4];
	expect(round1.Prompt.starts_with("Name the constant instead of returning a literal.") && round1.Handle == changes_session && round1.Folder == fix.Folder
			   && round1.Instructions == fix.Instructions && round1.Path == fix.Path && !round1.Git,
		   "AC05: a further turn of the same Changes session, my words the question, under the same grant");
	expect(round1.Prompt.find("issue: The count is a constant.") > round1.Prompt.find("```bpr-feedback-items") && round1.Prompt.find("```bpr-feedback-result") != std::string::npos
			   && round1.Prompt.find("```bpr-feedback-leave\n[\"fixture-notes.txt\"]") != std::string::npos,
		   "AC05: the reviewers' words and the result so far are quoted data, and the file I edited is named to leave");
	expect(read_file(notes) == "My own notes, not the agent's.\n", "AC05: the file I edited by hand is left as I left it, though the run changed it");
	expect(std::ranges::any_of(s.Drafts->change_runs().projection().Report, [](const std::string& aLine) { return aLine.starts_with("Left as you edited it: fixture-notes.txt"); }),
		   "and the run's card says so");
	expect(read_file(worktree / "src/parser.cpp").find("// Revised for thread:T1") != std::string::npos && read_file(worktree / "src/parser.cpp").find("// Fixed for thread:T1") != std::string::npos,
		   "AC05: on top of the changes already there");
	{
		const auto* const now = core::current_conversation(s.draft(), core::local_changes_thread, "fixture-claude");
		expect(now != nullptr && now->Id == sessionId && now->Turns.size() == turns0 + 2U, "AC05: the round is two more turns of the same conversation");
	}
	const auto redraft1 = s.Runs[5];
	expect(redraft1.Prompt.find("\"item\":\"thread:T1\"") != std::string::npos && redraft1.Prompt.find("\"item\":\"thread:T2\"") == std::string::npos
			   && redraft1.Prompt.find("\"item\":\"thread:T3\"") == std::string::npos,
		   "AC05: only the replies the round affected are redrafted, and not the one I edited");
	expect(kept.body("T1").starts_with("Revised as you asked") && kept.body("T2") == mine && kept.body("T3").starts_with("I am keeping this"), "the agent's reply redrafted, mine left");
	expect(changed_items(*feedback) == std::vector<std::string>{ "check:build", "review:R1", "thread:T1", "thread:T2" }, "AC05: what the round reported again is marked");
	expect(reply_block(*feedback, "thread:T1")->findChild<QLabel*>(QStringLiteral("workbenchFeedbackReplyChanged"))->isVisibleTo(feedback)
			   && !reply_block(*feedback, "thread:T3")->findChild<QLabel*>(QStringLiteral("workbenchFeedbackReplyChanged"))->isVisibleTo(feedback),
		   "AC05: the redrafted reply is marked, the others are not");
	expect(s.draft().FeedbackFix->Words.size() == 1U && core::fix_of(s.draft(), "check:build")->Outcome == core::feedback_fix_outcome::could_not, "my words are kept with the report");
	capture(window, QStringLiteral("feedback-result-iterated"));
	// [[BPR-2574]] Stop on the first completed round of Iterate. The
	// attended sample takes the exact same fixture route as this test.
	if (aArgc >= 7 && std::string_view{ aArgv[5] } == "--attended-response" && std::string_view{ aArgv[6] } == "iterated") {
		expect(QApplication::activeModalWidget() == nullptr && feedback->isVisible(), "the iterated page is open");
		const auto check = aArgc == 8 && std::string_view{ aArgv[7] } == "--check";
		if (aArgc != 7 && !check) {
			return EXIT_FAILURE;
		}
		// [[BPR-2688]]. The look quits as the application does; a check
		// presses Quit's key from every field of the report.
		e2e::let_the_look_quit_and_check(window, *feedback, check, [&s] { settle(s.Lanes); });
		std::cout << "ATTENDED_RESULT_iterated" << std::endl;
		if (check) {
			return EXIT_SUCCESS;
		}
		auto pump = QTimer{ };
		QObject::connect(&pump, &QTimer::timeout, &app, [&s] { s.Lanes.drain(); });
		pump.start(25);
		return QApplication::exec();
	}

	// Round two, about T2, which I select: its file and its reply, though I
	// edited both, are the round's; the notes I edited again are left.
	write_file(notes, "My own notes, edited again.\n");
	write_file(worktree / "src/lexer.cpp", read_file(worktree / "src/lexer.cpp") + "// The author's own line.\n");
	window.toggle_feedback_selection("thread:T2");
	settle(s.Lanes);
	expect(window.feedback_selected() == std::vector<std::string>{ "thread:T2" }, "T2 selected");
	const auto t1Reply = kept.body("T1");
	iterate(window, s.Lanes, QStringLiteral("Say in the reply why an empty input lexes to zero."));
	expect(s.Runs.size() == 8U && s.Runs[6].Change && !s.Runs[7].Change, "AC05: the second round: a change run and a redraft");
	const auto round2 = s.Runs[6];
	expect(round2.Handle == changes_session && round2.Prompt.find("\"item\":\"thread:T2\"") != std::string::npos && round2.Prompt.find("\"item\":\"thread:T1\",\"kind\"") == std::string::npos
			   && round2.Prompt.find("```bpr-feedback-leave\n[\"fixture-notes.txt\"]") != std::string::npos
			   && round2.Prompt.find("Name the constant instead of returning a literal.") > round2.Prompt.find("```bpr-feedback-result-rounds"),
		   "AC05: about the item I selected; my earlier round quoted; the file I chose is not named to leave");
	expect(read_file(notes) == "My own notes, edited again.\n" && read_file(worktree / "src/lexer.cpp").find("// Revised for thread:T2") != std::string::npos
			   && read_file(worktree / "src/lexer.cpp").find("// The author's own line.") != std::string::npos,
		   "AC05: the file I chose is changed on top of my edit; the other is left");
	const auto redraft2 = s.Runs[7];
	expect(redraft2.Prompt.find("\"item\":\"thread:T2\"") != std::string::npos && redraft2.Prompt.find("\"item\":\"thread:T1\"") == std::string::npos,
		   "AC05: the reply I edited is redrafted because I selected it; the others are not");
	expect(kept.body("T2").starts_with("Revised as you asked") && kept.body("T1") == t1Reply, "T2's reply redrafted, T1's left");
	expect(changed_items(*feedback) == std::vector<std::string>{ "thread:T2" }, "AC05: only what this round changed is marked");
	expect(window.feedback_selected().empty(), "the selection was for the round");
	capture(window, QStringLiteral("feedback-result-iterated-twice"));

	// Nothing committed, pushed or posted anywhere in this course.
	expect(git->output(worktree, { "rev-parse", "HEAD" }, scratchRoot.path() / "head.txt") == headBefore, "no commit");
	for (const auto& run : s.Runs) {
		expect(!run.Git, "no run may run Git: none commits, pushes or posts");
	}
	expect(s.Drafts->changes().projection().Running == application::local_changes_operation::none, "no commit or push is running");
	std::cout << "feedback-result-desktop-public-path:pass\n";
	return EXIT_SUCCESS;
} catch (const std::exception& aError) {
	std::cerr << "feedback-result-desktop-public-path:fail " << aError.what() << '\n';
	return EXIT_FAILURE;
}
