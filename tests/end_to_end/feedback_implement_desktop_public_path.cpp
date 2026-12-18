#include "../git_contract/windows_system_root.hpp"
#include "../sqlite_contract/scratch_root.hpp"
#include "../support/document_tab_stand_in.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "../workspace_contract/workspace_fixture.hpp"
#include "bpr/application/manual_executor.hpp"
#include "bpr/core/feedback_evaluation.hpp"
#include "bpr/core/feedback_implement.hpp"
#include "bpr/core/feedback_workflow.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "local_draft_desktop.hpp"
#include "local_draft_fixture_remote.hpp"
#include "local_draft_open_diagnostic.hpp"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QFrame>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QTextEdit>
#include <QTimer>
#include <QToolButton>
#include <QWidget>
#include <qpa/qwindowsysteminterface.h>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/// \file
/// \brief [[BPR-2683]] through the real workbench window and the real
/// local-draft composition, on a real Git worktree whose draft is associated
/// with its pull request, with the fixture agent.
///
/// The owner, 2026-12-18, of a real pull request's feedback: "There were
/// eight points by the reviewer. I addressed all of them even the ones that
/// had the yellow box that says it needs my answer. Which by the way when I
/// hit enter in that box it scrolled me back to the top which was annoying.
/// But all eight are either fix or reply only And the implement button is
/// disabled, not clickable. So I'm stuck."
///
/// Three courses, each on its own worktree and profile:
///
/// - The owner's: eight conversations, three proposed Needs your answer. Each
///   is answered in its yellow box with Return (the page and the keyboard stay
///   where they were), an answer being typed survives a presentation made by
///   something else, every item is decided Fix or Reply only as a person does
///   it, the capture is behind the worktree (a file saved by hand), and
///   Implement can be pressed and runs the fix and then the replies.
/// - Every item decided Reply only by hand: nothing is to accept or fix, and
///   Implement drafts the replies.
/// - Nothing decided and nothing proposed: Implement cannot be pressed, and a
///   line beside it says why, names the items and goes to the first.
///
/// `--attended-response LOOK` stops a course where a person judges it
/// (`answer`, `answered`, `undecided`); with `--check` it reaches the stop
/// with its window not the active one, as it may be on a person's desktop,
/// presses Quit's key in every field of the report and leaves through it.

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

	void capture(qt::workbench_window& aWindow, const QString& aName)
	{
		const auto directory = qEnvironmentVariable("BPR_LOCAL_DRAFT_RENDER_DIR");
		const auto image     = aWindow.grab().toImage();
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
		e2e::set_local_draft_fixture_remote(aGit, primary, hosted, "https://github.com/acme/parser.git");
		aGit(primary, { "checkout", "--quiet", "-b", "feature/tokens" });
		commit(aGit, primary, "src/parser.cpp",
			   "int count()\n{\n\treturn 2;\n}\n\nint width()\n{\n\treturn 80;\n}\n\nint depth()\n{\n\treturn 4;\n}\n\nint limit()\n{\n\treturn 1024;\n}\n", "count tokens");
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
		return answer;
	}

	/// The reviewer's eight points, as Feedback reads them.
	auto source() -> core::feedback_source
	{
		const auto head  = std::string(40U, 'e');
		auto       read  = core::feedback_source{ .Host = "github.com", .Repository = "acme/parser", .Number = 7U, .Viewer = "author", .Head = head, .ThreadsRead = true };
		const auto point = [](const std::string& aId, const std::uint32_t aLine, const std::string& aBody) {
			return core::feedback_thread_input{ .Id = "T" + aId, .Path = "src/parser.cpp", .Line = aLine, .Posts = { { .Id = "c" + aId, .Author = "reviewer", .Body = aBody } } };
		};
		read.Threads = {
			point("1", 3U, "issue: The count is a constant."),
			point("2", 1U, "question: Why is this not const?"),
			point("3", 6U, "question: Should width come from the terminal, or stay a constant?"),
			point("4", 8U, "issue: 80 is a magic number."),
			point("5", 11U, "question: Who calls depth()? I could not find a caller."),
			point("6", 13U, "nitpick: A name for 4 would read better."),
			point("7", 16U, "question: Is limit in bytes or in tokens?"),
			point("8", 18U, "issue: 1024 overflows nothing here, but say why it is the limit."),
		};
		return read;
	}

	/// What the agent proposes: three of the eight only the author can decide.
	auto evaluation() -> std::string
	{
		return "Three need you.\n\n```bpr-feedback-evaluation\n{\"items\": ["
			   "{\"item\": \"thread:T1\", \"disposition\": \"fix\", \"reason\": \"The count should be computed.\", \"plan\": \"Count the tokens in src/parser.cpp:3.\"},"
			   "{\"item\": \"thread:T2\", \"disposition\": \"reply_only\", \"reason\": \"A reply covers it.\"},"
			   "{\"item\": \"thread:T3\", \"disposition\": \"needs_your_answer\", \"reason\": \"Only you know where the width should come from.\"},"
			   "{\"item\": \"thread:T4\", \"disposition\": \"fix\", \"reason\": \"A named constant reads better.\", \"plan\": \"Name the width in src/parser.cpp:8.\"},"
			   "{\"item\": \"thread:T5\", \"disposition\": \"needs_your_answer\", \"reason\": \"Only you know who calls it.\"},"
			   "{\"item\": \"thread:T6\", \"disposition\": \"reply_only\", \"reason\": \"A nitpick; a reply is enough.\"},"
			   "{\"item\": \"thread:T7\", \"disposition\": \"needs_your_answer\", \"reason\": \"Only you know the unit.\"},"
			   "{\"item\": \"thread:T8\", \"disposition\": \"fix\", \"reason\": \"A comment says why.\", \"plan\": \"Say why in src/parser.cpp:18.\"}]}\n```";
	}

	/// An agent that proposes nothing: every one of the eight is the author's.
	auto asks_everything() -> std::string
	{
		auto block = std::string{ };
		for (const auto* const id : { "T1", "T2", "T3", "T4", "T5", "T6", "T7", "T8" }) {
			block += std::string{ block.empty() ? "" : "," } + "{\"item\": \"thread:" + id + "\", \"disposition\": \"needs_your_answer\", \"reason\": \"Only you can say.\"}";
		}
		return "All eight need you.\n\n```bpr-feedback-evaluation\n{\"items\": [" + block + "]}\n```";
	}

	struct session
	{
		application::manual_executor                    Lanes;
		std::unique_ptr<qt::workbench_window>           Window;
		std::unique_ptr<app::local_draft_desktop>       Drafts;
		std::vector<application::local_draft_agent_run> Runs;
		std::optional<std::string>                      Canned;
		/// The replies the agent drafted, by conversation: where the
		/// composition keeps them as the pull request's own drafts.
		std::vector<std::pair<std::string, std::string>> Replies;
		bool                                             AgentChosen = true;

		session(const std::filesystem::path& aProfile, const std::filesystem::path& aGit, const std::filesystem::path& aWorktree, const QString& aAgent)
		{
			Window = std::make_unique<qt::workbench_window>();
			Window->resize(1280, std::max(860, qEnvironmentVariableIntValue("BPR_FEEDBACK_LOOK_HEIGHT")));
			Window->show();
			tests::stand_in_for_document_tabs(*Window);
			Drafts = std::make_unique<app::local_draft_desktop>(*Window, aProfile, aGit, bpr::tests::git_contract::windows_system_root(), Lanes, Lanes, app::local_draft_syntax{ }, &Lanes);
			Drafts->set_change_questions([](const std::string&) { return true; }, [](const std::string&) { return true; });
			Drafts->set_folder_chooser([chosen = QString::fromStdString(aWorktree.string())] { return chosen; });
			Drafts->set_agent(
				[this, aAgent](const application::local_draft_agent_run& aRun, const std::stop_token) {
					Runs.push_back(aRun);
					if (auto canned = std::exchange(Canned, std::nullopt)) {
						return application::local_draft_agent_answer{ .Answered = true, .Text = *canned };
					}
					return run_fixture(aAgent, aRun);
				},
				&Lanes,
				[this]() -> std::optional<app::local_draft_desktop::agent_choice> {
					if (!AgentChosen) {
						return std::nullopt;
					}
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
		/// The item's card as the report shows it now.
		[[nodiscard]] auto card(const std::string_view aId) const -> QFrame*
		{
			for (auto* const candidate : Window->author_feedback_page()->findChildren<QFrame*>(QStringLiteral("workbenchFeedbackItem"))) {
				if (candidate->property("bprFeedbackItem").toString().toStdString() == aId) {
					return candidate;
				}
			}
			return nullptr;
		}
		[[nodiscard]] auto scroll() const -> QScrollArea* { return Window->author_feedback_page()->findChild<QScrollArea*>(QStringLiteral("workbenchFeedbackScroll")); }
	};

	void press(QWidget& aWidget, const Qt::Key aKey, const QString& aText = { }, const Qt::KeyboardModifiers aModifiers = Qt::NoModifier)
	{
		auto down = QKeyEvent{ QEvent::KeyPress, aKey, aModifiers, aText };
		QApplication::sendEvent(&aWidget, &down);
		auto up = QKeyEvent{ QEvent::KeyRelease, aKey, aModifiers, aText };
		QApplication::sendEvent(&aWidget, &up);
	}

	void type(QWidget& aWidget, const QString& aWords)
	{
		for (const auto letter : aWords) {
			press(aWidget, Qt::Key_unknown, QString{ letter });
		}
	}
}

namespace {
	/// One course's ground: a profile, a worktree and the window on its report.
	struct ground
	{
		tests::sqlite_contract::scratch_root Profile{ "feedback-implement-profile" };
		tests::sqlite_contract::scratch_root Scratch{ "feedback-implement-worktrees" };
		std::filesystem::path                Worktree;
		std::unique_ptr<session>             Session;
	};

	/// The report in front with the reviewer's eight points and `aEvaluation` proposed.
	auto proposed(const git_runner& aGit, const std::filesystem::path& aGitExecutable, const QString& aAgent, std::string aEvaluation) -> std::unique_ptr<ground>
	{
		auto made      = std::make_unique<ground>();
		made->Worktree = make_worktree(aGit, std::filesystem::canonical(made->Scratch.path()));
		made->Session  = std::make_unique<session>(made->Profile.path(), aGitExecutable, made->Worktree, aAgent);
		auto& s        = *made->Session;
		auto& window   = *s.Window;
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
		tests::open_feedback_report(window);
		settle(s.Lanes);
		expect(window.feedback_report_shown() && window.author_feedback_page()->isVisible() && window.feedback_shown().Items.size() == 8U, "the report is in front with the reviewer's eight points");
		// Where the drafted replies go: the pull request's own drafts, which
		// this course keeps as the composition does.
		window.set_replies_context({ .Number = 7U, .Viewer = "author", .Threads = source().Threads });
		window.set_feedback_reply_dispatch([&s, &window](std::vector<std::pair<std::string, std::string>> aReplies, const bool aReplace, std::function<void(std::optional<std::size_t>)> aDone) {
			auto drafted = std::size_t{ 0U };
			for (auto& [thread, body] : aReplies) {
				const auto found = std::ranges::find(s.Replies, thread, &std::pair<std::string, std::string>::first);
				if (found == s.Replies.end()) {
					s.Replies.emplace_back(thread, body);
					++drafted;
				} else if (aReplace) {
					found->second = body;
					++drafted;
				}
			}
			auto roster = core::draft_roster{ };
			for (std::size_t index = 0U; index < s.Replies.size(); ++index) {
				roster.Entries.push_back({ .Id            = core::review_draft_id{ 100U + index },
										   .Revision      = 1U,
										   .Standing      = core::draft_standing::reply,
										   .Path          = "src/parser.cpp",
										   .ReplyToThread = s.Replies[index].first,
										   .Body          = s.Replies[index].second });
			}
			window.present_draft_roster(std::move(roster));
			aDone(drafted);
		});
		s.Canned = std::move(aEvaluation);
		window.feedback_address_button()->click();
		settle(s.Lanes);
		expect(s.Runs.size() == 1U && s.draft().Evaluation && s.draft().Evaluation->Proposals.size() == 8U && window.feedback_stage_shown() == core::feedback_stage::proposal, "the proposal for all eight");
		expect(s.scroll() != nullptr && s.scroll()->verticalScrollBar()->maximum() > 0, "eight items are more than the page holds: the report scrolls");
		return made;
	}

	/// The disposition chosen in the item's own menu, as a person chooses it.
	void choose(session& aSession, const std::string& aId, const QString& aWords)
	{
		auto* const card = aSession.card(aId);
		expect(card != nullptr, "the item's card: " + aId);
		auto* const pill = card->findChild<QToolButton*>(QStringLiteral("workbenchFeedbackDisposition"));
		expect(pill != nullptr && pill->menu() != nullptr, "the disposition's menu");
		for (auto* const action : pill->menu()->actions()) {
			if (action->text() == aWords) {
				action->trigger();
				settle(aSession.Lanes);
				return;
			}
		}
		expect(false, "the disposition is offered: " + aWords.toStdString());
	}

	void accept(session& aSession, const std::string& aId)
	{
		auto* const card = aSession.card(aId);
		expect(card != nullptr, "the item's card: " + aId);
		auto* const button = card->findChild<QPushButton*>(QStringLiteral("workbenchFeedbackAccept"));
		expect(button != nullptr, "Accept on a proposal");
		button->click();
		settle(aSession.Lanes);
	}

	[[nodiscard]] auto answer_box(const session& aSession, const std::string& aId) -> QLineEdit*
	{
		auto* const card = aSession.card(aId);
		return card == nullptr ? nullptr : card->findChild<QLineEdit*>(QStringLiteral("workbenchFeedbackAnswer"));
	}

	/// Where a widget stands on the page: its top in the list's viewport.
	[[nodiscard]] auto place(const session& aSession, const QWidget& aWidget) -> int { return aWidget.mapTo(aSession.scroll()->viewport(), QPoint{ 0, 0 }).y(); }

	[[nodiscard]] auto answer_of(const session& aSession, const std::string_view aId) -> std::string
	{
		const auto& answers = aSession.draft().Evaluation->Answers;
		const auto  found   = std::ranges::find(answers, aId, &core::feedback_item_answer::Item);
		return found == answers.end() ? std::string{ } : found->Text;
	}

	/// A look runs on a person's desktop, where the course's window may not be
	/// the active one while the course makes its state. A check takes the
	/// activation away, so a look that needs it fails at the freeze and not in
	/// front of the person.
	void take_activation(session& aSession)
	{
		auto* const other = new QWidget{ };
		other->setAttribute(Qt::WA_DeleteOnClose);
		QObject::connect(aSession.Window.get(), &QObject::destroyed, other, &QWidget::close);
		other->resize(120, 80);
		other->show();
		other->activateWindow();
		other->raise();
		settle(aSession.Lanes);
		expect(!aSession.Window->isActiveWindow() && QApplication::focusWidget() == nullptr, "the check runs with the window not the active one");
	}

	/// One key pressed and let go as a platform plugin delivers it: offered to
	/// the shortcut map first, then to the window's focus. Qt's own key
	/// delivery offers it on Linux and Windows; on macOS the Cocoa plugin
	/// makes the offer itself before it hands the key on.
	void platform_key(QWidget& aWindow, const QKeyCombination aKey)
	{
		auto* const target = aWindow.windowHandle();
		expect(target != nullptr, "a key has a window to go to");
#if defined(__APPLE__)
		if (QWindowSystemInterface::handleShortcutEvent(target, 0UL, static_cast<int>(aKey.key()), aKey.keyboardModifiers(), 0U, 0U, 0U)) {
			QApplication::processEvents();
			return;
		}
#endif
		for (const auto type : { QEvent::KeyPress, QEvent::KeyRelease }) {
			QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(target, type, static_cast<int>(aKey.key()), aKey.keyboardModifiers());
			QApplication::processEvents();
		}
	}

	/// [[BPR-2688]]. The owner, on the `answer` look: "cmd+q wasnt closing the
	/// app anymore." The window's Quit (File > Quit, the macOS application
	/// menu's Quit, Command-Q) is enabled only when its host gives it
	/// something to do, and the look gave it nothing, so Quit stayed grey and
	/// its key did nothing. The look quits as the application does.
	void let_the_look_quit(session& aSession)
	{
		QApplication::setQuitOnLastWindowClosed(true);
		aSession.Window->set_profile_management_dispatch({ }, { }, [] { QApplication::quit(); });
	}

	/// Quit's key from the report itself and from each of its fields, the
	/// yellow answer boxes among them, with the window the active one: the
	/// key reaches Quit every time, and the last press leaves the look.
	void quit_from_every_field(session& aSession)
	{
		auto&       window = *aSession.Window;
		auto* const quit   = window.findChild<QAction*>(QStringLiteral("quitProfilesAction"));
		expect(quit != nullptr && quit->isEnabled(), "the look's Quit can be chosen");
		expect(quit->shortcuts() == QKeySequence::keyBindings(QKeySequence::Quit), "the look's Quit has the platform's own key");
		// Cocoa binds Command-Q and Linux Ctrl+Q. The offscreen platform the
		// check runs on binds none, so the check gives Quit the key a person
		// presses and proves the report lets it through.
		if (quit->shortcuts().isEmpty()) {
			quit->setShortcut(QKeySequence{ Qt::CTRL | Qt::Key_Q });
		}
		const auto key     = quit->shortcuts().front()[0];
		auto       pressed = 0;
		QObject::connect(quit, &QAction::triggered, quit, [&pressed] { ++pressed; });
		window.activateWindow();
		window.raise();
		settle(aSession.Lanes);
		expect(window.isActiveWindow(), "the look is the active window when Quit's key is pressed");

		auto fields = std::vector<QWidget*>{ };
		for (auto* const field : window.author_feedback_page()->findChildren<QWidget*>()) {
			const auto editable = qobject_cast<QLineEdit*>(field) != nullptr || qobject_cast<QPlainTextEdit*>(field) != nullptr || qobject_cast<QTextEdit*>(field) != nullptr;
			if (editable && field->isVisible() && field->isEnabled() && field->focusPolicy() != Qt::NoFocus) {
				fields.push_back(field);
			}
		}
		window.author_feedback_page()->setFocus(Qt::OtherFocusReason);
		settle(aSession.Lanes);
		platform_key(window, key);
		expect(pressed == 1, "Quit's key on the report reaches Quit");
		for (auto* const field : fields) {
			field->setFocus(Qt::OtherFocusReason);
			settle(aSession.Lanes);
			expect(field->hasFocus(), "the keyboard is in the report's field");
			const auto before = pressed;
			platform_key(window, key);
			expect(pressed == before + 1, "Quit's key in a field of the report reaches Quit: " + field->objectName().toStdString());
		}
		std::cout << "QUIT_FROM_FIELDS " << fields.size() << '\n';

		// And it leaves: pressed once more inside the event loop, as a person
		// presses it, from the first field (a yellow box on `answer`).
		if (!fields.empty()) {
			fields.front()->setFocus(Qt::OtherFocusReason);
			settle(aSession.Lanes);
		}
		auto watchdog = QTimer{ };
		watchdog.setSingleShot(true);
		QObject::connect(&watchdog, &QTimer::timeout, &window, [] { QApplication::exit(EXIT_FAILURE); });
		watchdog.start(bpr::tests::scaled_ms(10000));
		QTimer::singleShot(0, &window, [&window, key] { platform_key(window, key); });
		const auto before = pressed;
		expect(QApplication::exec() == EXIT_SUCCESS && watchdog.isActive() && pressed == before + 1, "Quit's key leaves the look");
	}

	/// Holds the window for the person judging it, or leaves when only checking.
	auto hold_look(QApplication& aApplication, session& aSession, const std::string_view aLook, const bool aCheck) -> int
	{
		expect(QApplication::activeModalWidget() == nullptr && aSession.Window->author_feedback_page()->isVisible(), "the report is open for the look");
		let_the_look_quit(aSession);
		if (aCheck) {
			quit_from_every_field(aSession);
			std::cout << "ATTENDED_IMPLEMENT_" << aLook << std::endl;
			return EXIT_SUCCESS;
		}
		std::cout << "ATTENDED_IMPLEMENT_" << aLook << std::endl;
		auto pump = QTimer{ };
		QObject::connect(&pump, &QTimer::timeout, &aApplication, [&aSession] { aSession.Lanes.drain(); });
		pump.start(25);
		return QApplication::exec();
	}

	/// The owner's course. `aLook` stops it at `answer` or `answered`.
	auto owner_course(QApplication& aApplication, const git_runner& aGit, const std::filesystem::path& aGitExecutable, const QString& aAgent, const std::string_view aLook, const bool aCheck) -> int
	{
		const auto  made      = proposed(aGit, aGitExecutable, aAgent, evaluation());
		auto&       s         = *made->Session;
		auto&       window    = *s.Window;
		auto* const feedback  = window.author_feedback_page();
		auto* const page      = window.local_draft();
		auto* const implement = window.feedback_implement_button();
		auto* const why       = window.feedback_implement_reason();
		auto* const bar       = s.scroll()->verticalScrollBar();
		expect(implement->isVisibleTo(feedback) && implement->isEnabled() && !why->isVisibleTo(feedback), "the proposal as shown can be implemented, and nothing needs saying");
		if (aCheck) {
			take_activation(s);
		}

		if (aLook == "answer") {
			// The second yellow box in view, the keyboard in it.
			auto* const box = answer_box(s, "thread:T5");
			expect(box != nullptr, "an item that needs my answer has the box");
			s.scroll()->ensureWidgetVisible(box, 0, 160);
			box->setFocus(Qt::OtherFocusReason);
			settle(s.Lanes);
			// On a real desktop the window may not be the active one yet: the
			// keyboard goes to the box when it is.
			expect(bar->value() > 0 && (!window.isActiveWindow() || box->hasFocus()), "the look opens scrolled to a yellow box with the keyboard in it");
			return hold_look(aApplication, s, aLook, aCheck);
		}

		// Defect 2. An answer typed in the yellow box, then Return: the answer
		// is kept, and the page and the keyboard stay where they were. The
		// last is kept with Shift+Return: one line has no line to break.
		// A look held for a person runs on their desktop, where the window
		// may not be the active one while the course makes its state: there
		// the answers are kept the same way, and where the keyboard is is the
		// person's to judge.
		const auto strict = aLook.empty();
		expect(!strict || window.isActiveWindow(), "the course's window is the active one, so the keyboard's place can be read");
		struct typed
		{
			std::string           Item;
			QString               Words;
			Qt::KeyboardModifiers Held;
		};
		const auto answers = std::vector<typed>{ { "thread:T3", QStringLiteral("Keep it a constant for now."), Qt::NoModifier },
												 { "thread:T5", QStringLiteral("Nothing calls it yet; the next change does."), Qt::NoModifier },
												 { "thread:T7", QStringLiteral("In tokens."), Qt::ShiftModifier } };
		for (const auto& given : answers) {
			auto* const box = answer_box(s, given.Item);
			expect(box != nullptr, "an item that needs my answer has the box: " + given.Item);
			s.scroll()->ensureWidgetVisible(box, 0, 80);
			box->setFocus(Qt::MouseFocusReason);
			settle(s.Lanes);
			type(*box, given.Words);
			const auto scrolled = bar->value();
			const auto stood    = place(s, *box);
			expect(scrolled > 0 && (!strict || box->hasFocus()) && box->text() == given.Words, "the answer is typed in a box the page was scrolled to: " + given.Item);
			press(*box, Qt::Key_Return, QStringLiteral("\r"), given.Held);
			settle(s.Lanes);
			auto* const again   = answer_box(s, given.Item);
			auto* const focused = QApplication::focusWidget();
			expect(answer_of(s, given.Item) == given.Words.toStdString(), "Return keeps the answer: " + given.Item);
			if (!strict) {
				continue;
			}
			expect(again != nullptr && bar->value() == scrolled && place(s, *again) == stood,
				   "Return leaves the page where it was: " + given.Item + " scrolled " + std::to_string(scrolled) + " then " + std::to_string(bar->value()) + ", the box at " + std::to_string(stood) + " then "
					   + std::to_string(again != nullptr ? place(s, *again) : -1));
			expect(focused == again && again->text() == given.Words && again->cursorPosition() == given.Words.size(),
				   "Return leaves the keyboard in the same box, after its words: " + given.Item + " focus on " + (focused != nullptr ? focused->objectName().toStdString() : std::string{ "nothing" }));
			auto* const kept = s.card(given.Item)->findChild<QLabel*>(QStringLiteral("workbenchFeedbackAnswerKept"));
			expect(kept != nullptr && kept->isVisibleTo(feedback) && kept->text().startsWith(QStringLiteral("Answer kept.")) && kept->text().contains(QStringLiteral("no disposition")),
				   "a kept answer says it is kept, and that the item still wants a disposition");
		}
		expect(s.draft().Evaluation->Answers.size() == 3U, "three answers, one each");
		capture(window, QStringLiteral("feedback-implement-answered-in-place"));

		// RFC-BPR-0136. An answer being typed survives a presentation made by
		// something else: a proposal accepted above it rebuilds the cards.
		if (!strict) {
			accept(s, "thread:T1");
			auto* const box = answer_box(s, "thread:T5");
			expect(box != nullptr, "the answered item keeps its box");
			box->setText(QStringLiteral("Nothing calls it yet; the next change does. Leave it."));
			press(*box, Qt::Key_Return, QStringLiteral("\r"));
			settle(s.Lanes);
		} else {
			auto* const box = answer_box(s, "thread:T5");
			s.scroll()->ensureWidgetVisible(box, 0, 80);
			box->setFocus(Qt::MouseFocusReason);
			settle(s.Lanes);
			box->setCursorPosition(static_cast<int>(box->text().size()));
			type(*box, QStringLiteral(" Leave it."));
			box->setSelection(0, 7);
			const auto stood = place(s, *s.card("thread:T5"));
			accept(s, "thread:T1");
			auto* const again = answer_box(s, "thread:T5");
			expect(s.item("thread:T1").Disposition == core::feedback_disposition::fix, "the proposal above was accepted");
			expect(again != nullptr && again != box && again->text() == QStringLiteral("Nothing calls it yet; the next change does. Leave it.") && again->hasFocus() && again->selectedText() == QStringLiteral("Nothing"),
				   "what I was typing, its selection and the keyboard are in the rebuilt box");
			expect(answer_of(s, "thread:T5") == "Nothing calls it yet; the next change does.", "the rebuild committed nothing I had not committed");
			expect(place(s, *s.card("thread:T5")) == stood, "the item I am in stays where it was though a card above it changed");
			again->deselect();
			again->setCursorPosition(static_cast<int>(again->text().size()));
			press(*again, Qt::Key_Return, QStringLiteral("\r"));
			settle(s.Lanes);
			expect(answer_of(s, "thread:T5") == "Nothing calls it yet; the next change does. Leave it.", "Return then keeps what I typed");
		}

		// The capture falls behind the worktree: a file changed by hand and
		// saved. The report offers no Refresh, and a fix run records the
		// worktree as it is.
		write_file(made->Worktree / "src/parser.cpp",
				   "int count()\n{\n\treturn 3;\n}\n\nint width()\n{\n\treturn 80;\n}\n\nint depth()\n{\n\treturn 4;\n}\n\nint limit()\n{\n\treturn 1024;\n}\n");
		s.Drafts->host().observe_saved("src/parser.cpp");
		settle(s.Lanes);
		expect(page->projection().RefreshOffered, "the capture is behind the worktree: a refresh is pending");

		// Defect 1. Every item decided: Accept where the agent proposed a
		// disposition, the disposition's own menu where it asked me.
		for (const auto* const id : { "thread:T2", "thread:T4", "thread:T6", "thread:T8" }) {
			accept(s, id);
		}
		choose(s, "thread:T3", QStringLiteral("Reply only"));
		choose(s, "thread:T5", QStringLiteral("Fix"));
		choose(s, "thread:T7", QStringLiteral("Reply only"));
		for (const auto& item : window.feedback_shown().Items) {
			expect(item.Disposition == core::feedback_disposition::fix || item.Disposition == core::feedback_disposition::reply_only, "every item is Fix or Reply only: " + item.Id);
		}
		expect(page->projection().RefreshOffered && window.feedback_stage_shown() == core::feedback_stage::proposal, "still the proposal, with the refresh still pending");
		{
			auto* const kept = s.card("thread:T5")->findChild<QLabel*>(QStringLiteral("workbenchFeedbackAnswerKept"));
			expect(kept != nullptr && !kept->text().contains(QStringLiteral("no disposition")), "a decided item's kept answer asks for nothing more");
		}
		const auto& decided = window.feedback_implement_shown();
		expect(implement->isVisibleTo(feedback) && implement->isEnabled() && !why->isVisibleTo(feedback),
			   "all eight answered and decided: Implement can be pressed. It says: " + implement->toolTip().toStdString() + " / " + why->text().toStdString());
		expect(decided.Block == core::feedback_implement_block::none && decided.Fixes.size() == 4U && decided.Replies.size() == 8U && decided.Accepts.empty(),
			   "the core's decision: four to fix, a reply for each of the eight");
		expect(implement->toolTip() == QStringLiteral("Have the agent fix the 4 items to fix in your worktree. It makes no commit and sends nothing."), "the press says what it does: " + implement->toolTip().toStdString());
		capture(window, QStringLiteral("feedback-implement-decided"));
		if (aLook == "answered") {
			return hold_look(aApplication, s, aLook, aCheck);
		}

		// Whenever it cannot be pressed, a line beside it says why and what to
		// do: here no agent is chosen for the fix run.
		s.AgentChosen = false;
		choose(s, "thread:T7", QStringLiteral("Fix"));
		expect(implement->isVisibleTo(feedback) && !implement->isEnabled() && why->isVisibleTo(feedback)
				   && why->text().remove(QChar{ 0x200B }) == QStringLiteral("Implement cannot start its fix run yet. Choose an agent that can change files with the agent picker.") && implement->toolTip() == why->text().remove(QChar{ 0x200B })
				   && !window.feedback_implement_reason_button()->isVisibleTo(feedback),
			   "held by the host: the line says the host's words, with no action that is not its own. It says: " + why->text().toStdString());
		capture(window, QStringLiteral("feedback-implement-held"));
		s.AgentChosen = true;
		choose(s, "thread:T7", QStringLiteral("Reply only"));
		expect(implement->isEnabled() && !why->isVisibleTo(feedback), "with an agent again the line is gone and Implement can be pressed");

		// The press: one fix run over the four, then the replies.
		implement->click();
		settle(s.Lanes);
		if (s.Runs.size() != 3U) {
			const auto& changes = s.Drafts->change_runs().projection();
			std::cout << "CHANGE_RUN runs=" << s.Runs.size() << " stage=" << application::name(changes.Stage) << " failure=" << changes.Failure << '\n';
		}
		expect(s.Runs.size() == 3U, "Implement starts the fix run, then drafts the replies");
		expect(s.Runs[1].Change && s.Runs[1].Prompt.starts_with("Fix the review feedback accepted on this pull request: 4 items.") && s.Runs[1].Prompt.find("Nothing calls it yet; the next change does. Leave it.") != std::string::npos,
			   "the fix run is briefed with the four items and my answer to the one I decided to fix");
		expect(!s.Runs[2].Change && s.Runs[2].Prompt.find("Draft a reply to the review feedback on this pull request: 8 items.") != std::string::npos && s.Runs[2].Prompt.find("Keep it a constant for now.") != std::string::npos,
			   "the replies are drafted for all eight, with my answers");
		expect(s.Replies.size() == 8U && window.feedback_implement_shown().Replies.empty(), "a reply is kept for each of the eight, and none is left to draft");
		expect(s.draft().FeedbackFix && s.draft().FeedbackFix->Items.size() == 4U && window.feedback_stage_shown() == core::feedback_stage::changes_and_replies && !implement->isVisibleTo(feedback) && !why->isVisibleTo(feedback),
			   "the run's report is kept and the report moves on to its changes and replies");
		capture(window, QStringLiteral("feedback-implement-run"));
		return EXIT_SUCCESS;
	}

	/// Every item decided Reply only by hand: nothing to accept or fix.
	auto reply_only_course(const git_runner& aGit, const std::filesystem::path& aGitExecutable, const QString& aAgent) -> int
	{
		const auto  made      = proposed(aGit, aGitExecutable, aAgent, evaluation());
		auto&       s         = *made->Session;
		auto&       window    = *s.Window;
		auto* const feedback  = window.author_feedback_page();
		auto* const implement = window.feedback_implement_button();
		for (const auto* const id : { "thread:T1", "thread:T2", "thread:T3", "thread:T4", "thread:T5", "thread:T6", "thread:T7", "thread:T8" }) {
			choose(s, id, QStringLiteral("Reply only"));
		}
		const auto& decided = window.feedback_implement_shown();
		expect(decided.Accepts.empty() && decided.Fixes.empty() && decided.Replies.size() == 8U, "nothing to accept or fix, eight replies to draft");
		expect(implement->isVisibleTo(feedback) && implement->isEnabled() && !window.feedback_implement_reason()->isVisibleTo(feedback),
			   "every item Reply only by hand: Implement can be pressed. It says: " + implement->toolTip().toStdString() + " / " + window.feedback_implement_reason()->text().toStdString());
		expect(implement->toolTip() == QStringLiteral("Have the agent draft a reply for each of the 8 items decided. Nothing is to fix, and nothing is sent."), "the press says what it does: " + implement->toolTip().toStdString());
		implement->click();
		settle(s.Lanes);
		expect(s.Runs.size() == 2U && !s.Runs[1].Change && s.Runs[1].Prompt.find("Draft a reply to the review feedback on this pull request: 8 items.") != std::string::npos, "the press drafts the eight replies, and starts no fix run");
		expect(s.Replies.size() == 8U, "a reply is kept for each of the eight");
		return EXIT_SUCCESS;
	}

	/// Nothing proposed and nothing decided. `aLook` stops it at `undecided`.
	auto undecided_course(QApplication& aApplication, const git_runner& aGit, const std::filesystem::path& aGitExecutable, const QString& aAgent, const std::string_view aLook, const bool aCheck) -> int
	{
		const auto  made      = proposed(aGit, aGitExecutable, aAgent, asks_everything());
		auto&       s         = *made->Session;
		auto&       window    = *s.Window;
		auto* const feedback  = window.author_feedback_page();
		auto* const implement = window.feedback_implement_button();
		auto* const why       = window.feedback_implement_reason();
		auto* const go        = window.feedback_implement_reason_button();
		auto* const bar       = s.scroll()->verticalScrollBar();
		if (aCheck) {
			take_activation(s);
		}
		const auto blocking = window.feedback_implement_shown().Blocking;
		expect(window.feedback_implement_shown().Block == core::feedback_implement_block::undecided && blocking.size() == 8U, "the core holds Implement: nothing is decided");
		expect(implement->isVisibleTo(feedback) && !implement->isEnabled(), "Implement is shown and cannot be pressed");
		const auto said = why->text().remove(QChar{ 0x200B });
		std::cout << "REASON " << said.toStdString() << '\n';
		expect(why->isVisibleTo(feedback) && said.startsWith(QStringLiteral("Nothing to implement yet: 8 items have no disposition. Choose Fix, Reply only or another answer on each, in its top right corner. Undecided: "))
				   && said.count(QStringLiteral("src/parser.cpp:")) == 3 && said.endsWith(QStringLiteral(" and 5 more.")),
			   "a line beside it says why and what to do, and names the items: " + said.toStdString());
		expect(go->isVisibleTo(feedback) && go->isEnabled() && go->text() == QStringLiteral("Go to the first"), "the line has the way to them");
		expect(why->geometry().bottom() <= window.height() && why->parentWidget()->mapTo(feedback, QPoint{ 0, 0 }).y() < implement->mapTo(feedback, QPoint{ 0, 0 }).y(), "the line stands over the row Implement ends");
		// From the far end of the list, the way goes to the first of them.
		bar->setValue(bar->maximum());
		settle(s.Lanes);
		expect(bar->value() > 0, "the list is scrolled away from its first item");
		capture(window, QStringLiteral("feedback-implement-undecided"));
		if (aLook == "undecided") {
			return hold_look(aApplication, s, aLook, aCheck);
		}
		go->click();
		settle(s.Lanes);
		auto* const first = s.card(blocking.front());
		expect(first != nullptr && place(s, *first) >= 0 && place(s, *first) < s.scroll()->viewport()->height() / 2, "the first undecided item is brought into view");
		expect(QApplication::focusWidget() != nullptr && QApplication::focusWidget() == first->findChild<QToolButton*>(QStringLiteral("workbenchFeedbackDisposition")), "the keyboard is on its disposition");
		expect(window.feedback_undecided_at() == blocking.front(), "Next undecided goes on from there");
		// A disposition chosen there, and the line is gone.
		choose(s, blocking.front(), QStringLiteral("Fix"));
		expect(implement->isEnabled() && !why->isVisibleTo(feedback) && !go->isVisibleTo(feedback), "one item decided: Implement can be pressed and the line is gone");
		{
			auto* const again = s.card(blocking.front());
			expect(again != nullptr && QApplication::focusWidget() == again->findChild<QToolButton*>(QStringLiteral("workbenchFeedbackDisposition")), "the keyboard stays on the disposition I chose");
		}
		return EXIT_SUCCESS;
	}
} // namespace

auto main(int aArgc, char** aArgv) -> int
try {
	QApplication app{ aArgc, aArgv };
	const auto   git = tests::workspace_contract::git_from(aArgc, aArgv);
	if (aArgc >= 6 && std::string_view{ aArgv[5] } == "--attended-response") {
		if ((aArgc != 7 && aArgc != 8) || (aArgc == 8 && std::string_view{ aArgv[7] } != "--check") || !git || std::string_view{ aArgv[3] } != "--agent") {
			return EXIT_FAILURE;
		}
		const auto look    = std::string_view{ aArgv[6] };
		const auto check   = aArgc == 8;
		const auto program = std::filesystem::canonical(std::filesystem::path{ aArgv[2] });
		const auto fixture = QString::fromStdString(std::filesystem::canonical(std::filesystem::path{ aArgv[4] }).string());
		if (look == "answer" || look == "answered") {
			return owner_course(app, *git, program, fixture, look, check);
		}
		if (look == "undecided") {
			return undecided_course(app, *git, program, fixture, look, check);
		}
		return EXIT_FAILURE;
	}
	if (!git || aArgc < 5) {
		std::cout << "feedback-implement-desktop-public-path:skipped (no Git or fixture agent)\n";
		return EXIT_SUCCESS;
	}
	const auto gitExecutable = std::filesystem::canonical(std::filesystem::path{ aArgv[2] });
	const auto agent         = QString::fromStdString(std::filesystem::canonical(std::filesystem::path{ aArgv[4] }).string());
	if (owner_course(app, *git, gitExecutable, agent, { }, false) != EXIT_SUCCESS || reply_only_course(*git, gitExecutable, agent) != EXIT_SUCCESS
		|| undecided_course(app, *git, gitExecutable, agent, { }, false) != EXIT_SUCCESS) {
		return EXIT_FAILURE;
	}
	std::cout << "feedback-implement-desktop-public-path:pass\n";
	return EXIT_SUCCESS;
} catch (const std::exception& aError) {
	std::cerr << "feedback-implement-desktop-public-path:fail " << aError.what() << '\n';
	return EXIT_FAILURE;
} catch (...) {
	return bpr::tests::failing_exit();
}
