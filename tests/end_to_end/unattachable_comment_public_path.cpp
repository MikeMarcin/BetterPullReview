/// \file
/// \brief A draft comment GitHub cannot attach to its line, through the
/// shipped window, with the Fixture agent (owner, 2026-12-01: the warning "is
/// not clearly a warning ... it should include the corrective actions with
/// it").
///
/// On octo-org/review-repository#17's review.cpp, whose GitHub diff leaves
/// long unchanged runs between its hunks, the course:
///
/// - finds, by the window's own notice, the first line past a hunk GitHub
///   takes no comment on, a line two past it (near: within reach of Move) and
///   head line 86 (far from every hunk);
/// - writes a comment on the near line into a review with a build that
///   places nothing, so the review holds it once GitHub's diff is read: Finish
///   your review shows the warning on its row with Move, Submit is held, and
///   the row's Move takes the comment to the nearest changed line, still in
///   the review, after which the review is submitted with it there and no
///   file comment is posted;
/// - writes a comment on another near line: the drawer shows the warning on
///   its own backdrop with Move and Post, and no Add single comment or Start a
///   review; neither key nor Publish sends it; Move takes its words to the
///   nearest changed line, where Start a review is offered again;
/// - writes a comment on the far line while the agent's setup is open, then
///   presses Check it works ([[BPR-2668]]: Place nearby comes once the agent
///   is ready, not with the next line chosen): no Move, but Place nearby and
///   Post on file, on one row; Place nearby sends one turn, the Fixture agent
///   names a line, the core checks it and the comment moves there; a second
///   comment the agent finds no line for stays where it was and says so;
/// - [[BPR-2457]] Post on file then makes that comment a file comment in the
///   review in progress, posting nothing;
/// - submits the review with the moved comments at their new lines and the
///   file comment, linking head line 86, through GitHub's pending review: one
///   pending review, one file thread, one submit;
/// - with no review in progress, Post on file posts a comment at once, the
///   one file comment posted on its own;
/// - [[BPR-2323]] a suggested change on the far line: the warning says it
///   goes on the file as code, without Commit suggestion, and Post on file
///   posts it with its fence in the file's language instead of being refused.
///
/// `--before` drives the same window to the states the owner reported and
/// draws them, asserting nothing about the warning: the build before this
/// change. `--render DIR` draws the drawer and the review sheet into `DIR`,
/// tagged before or after and by colour scheme. Nothing reaches GitHub; the
/// review server is the fixture's.

#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../../src/app/src/review_submission_fixture.hpp"
#include "agent_setup_ready.hpp"
#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/agent_setup_view.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/compose_review_sheet.hpp"
#include "bpr/qt/conversation_cards_view.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/review_draft_editor.hpp"
#include "bpr/qt/review_submission_editor.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"
#include "public_path_poll.hpp"
#include "stub_claude_search.hpp"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QGuiApplication>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStyleHints>
#include <QTemporaryDir>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
	using namespace bpr;
	using access = app::detail::github_application_fixture_access;

	template <typename Predicate>
	void wait(Predicate aPredicate, const std::string& aMessage)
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

	struct course
	{
		bool        Before = false;
		QString     RenderFolder;
		QString     Scheme;
		std::size_t Drawn = 0U;

		void draw(QWidget* aWidget, const QString& aName)
		{
			if (RenderFolder.isEmpty() || aWidget == nullptr) {
				return;
			}
			for (int round = 0; round < 6; ++round) {
				QApplication::processEvents();
			}
			const auto path = QStringLiteral("%1/%2-%3-%4.png").arg(RenderFolder, Before ? QStringLiteral("before") : QStringLiteral("after"), aName, Scheme);
			expect(aWidget->grab().save(path), "the render is saved: " + path.toStdString());
			++Drawn;
		}
	};

	void shutdown(app::github_application& aApplication)
	{
		aApplication.begin_shutdown();
		wait([&] { return aApplication.status().ShutdownComplete; }, "shutdown");
	}

	void agent_ready(qt::workbench_window& aWindow)
	{
		// [[BPR-2660]]. The session checks by itself; a failed check is
		// printed and pressed again (`e2e::finish_agent_setup`, [[BPR-2532]]).
		if (const auto failure = e2e::finish_agent_setup(aWindow, e2e::agent_setup_first_check::session, "fixture agent")) {
			throw std::runtime_error{ *failure };
		}
		auto* const selector = aWindow.agent_panel()->profile_selector();
		if (const auto index = selector->findText(QStringLiteral("Fixture agent"), Qt::MatchStartsWith); index >= 0) {
			selector->setCurrentIndex(index);
		}
	}

	void open(app::github_application& aApplication)
	{
		aApplication.show();
		auto& window = aApplication.window();
		window.resize(1440, 960);
		window.github_connect_action()->trigger();
		wait([&] { return window.github_open_action()->isEnabled(); }, "connected");
		window.home_open_bar()->setText(QStringLiteral("octo-org/review-repository#17"));
		window.home_open_action()->trigger();
		wait([&] { return window.review_submission_editor_view()->shown_draft().has_value(); }, "the pull request and its review open");
		window.choose_modality(qt::review_modality::review);
		wait([&] { return access::reveal_fixture_file(aApplication, "review.cpp") == app::detail::fixture_file_reveal_result::shown; }, "review.cpp is shown in Review");
	}

	/// The words above Publish once head line `aLine` (zero-based) is selected.
	auto notice_at(qt::workbench_window& aWindow, const std::uint32_t aLine) -> QString
	{
		wait([&] { return aWindow.comparison_surface()->select_conversation_line(core::diff_side::right, aLine); }, "a head line of review.cpp is selected");
		for (int round = 0; round < 4; ++round) {
			QApplication::processEvents();
		}
		return aWindow.review_editor()->target_notice_text();
	}

	/// A new comment written in the drawer on head line `aLine`.
	void write(qt::workbench_window& aWindow, const std::uint32_t aLine, const QString& aBody)
	{
		aWindow.close_review_sheet();
		aWindow.choose_modality(qt::review_modality::review);
		wait([&] { return aWindow.comparison_surface()->select_conversation_line(core::diff_side::right, aLine); }, "line " + std::to_string(aLine + 1U) + " is selected for \"" + aBody.toStdString() + "\"");
		// Its reason is read when the wait ends, not before it begins.
		if (!e2e::wait_until_plain([&] { return aWindow.comment_action()->isEnabled(); }, e2e::extended_agent_budget)) {
			const auto& shown = aWindow.review_editor()->shown_draft();
			throw std::runtime_error{ "Comment is offered on line " + std::to_string(aLine + 1U) + ": " + aWindow.comment_action()->toolTip().toStdString()
									  + (shown ? " (the line's draft is " + std::string{ core::name(shown->State) } + ")" : std::string{ }) };
		}
		aWindow.comment_action()->trigger();
		auto* const editor = aWindow.review_editor();
		auto* const cards  = aWindow.conversation_panel()->cards();
		wait([&] { return cards->writing_draft() && !editor->body_editor()->isReadOnly(); }, "the drawer opens a new comment");
		editor->body_editor()->setPlainText(aBody);
		wait([&] { return editor->shown_draft() && editor->shown_draft()->Body == aBody.toStdString() && !editor->rejected_candidate(); }, "the comment is kept locally");
	}

	template <typename T = QAbstractButton>
	[[nodiscard]] auto card_child(const qt::workbench_window& aWindow, const QString& aName) -> T*
	{
		auto* const card = aWindow.conversation_panel()->cards()->open_card();
		if (card == nullptr) {
			return nullptr;
		}
		for (auto* const child : card->findChildren<T*>(aName)) {
			if (child->isVisibleTo(card)) {
				return child;
			}
		}
		return nullptr;
	}

	[[nodiscard]] auto shown_line(const qt::workbench_window& aWindow) -> std::optional<std::uint32_t>
	{
		const auto& draft = aWindow.review_editor()->shown_draft();
		return draft ? std::optional{ draft->Anchor.Line } : std::nullopt;
	}

	/// Waits for Place nearby on the drawer's warning. Its reason is read when
	/// the wait ends: the agent's setup, and what the warning offers instead.
	void wait_for_ask(const qt::workbench_window& aWindow, const std::string& aMessage)
	{
		if (e2e::wait_until_plain([&] { return card_child(aWindow, QStringLiteral("threadDraftUnattachableAsk")) != nullptr; }, e2e::extended_agent_budget)) {
			return;
		}
		auto offered = std::string{ };
		for (const auto* const name : { "Move", "Post" }) {
			if (card_child(aWindow, QStringLiteral("threadDraftUnattachable") + QString::fromLatin1(name)) != nullptr) {
				offered += std::string{ " " } + name;
			}
		}
		const auto warned = card_child<QWidget>(aWindow, QStringLiteral("threadDraftUnattachable")) != nullptr;
		throw std::runtime_error{ aMessage + ": the warning is " + (warned ? "shown, offering" + (offered.empty() ? std::string{ " nothing" } : offered) : std::string{ "not shown" })
								  + "; " + e2e::agent_setup_facts(aWindow) };
	}
} // namespace

auto main(int argc, char** argv) -> int
{
	qputenv("QT_QPA_PLATFORM", qEnvironmentVariableIsSet("QT_QPA_PLATFORM") ? qgetenv("QT_QPA_PLATFORM") : QByteArray{ "offscreen" });
	QApplication qtApplication{ argc, argv };
	QApplication::setQuitOnLastWindowClosed(false);
	if (argc < 2) {
		std::cerr << "usage: unattachable_comment_public_path FIXTURE_AGENT [--before] [--render DIR]\n";
		return EXIT_FAILURE;
	}
	auto run = course{ };
	for (int index = 2; index < argc; ++index) {
		const auto argument = std::string_view{ argv[index] };
		if (argument == "--before") {
			run.Before = true;
		} else if (argument == "--render" && index + 1 < argc) {
			run.RenderFolder = QString::fromLocal8Bit(argv[++index]);
		}
	}
	run.Scheme = QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark ? QStringLiteral("dark") : QStringLiteral("light");
	if (!run.RenderFolder.isEmpty() && !QDir{ }.mkpath(run.RenderFolder)) {
		std::cerr << "unattachable-comment: the render folder is refused\n";
		return EXIT_FAILURE;
	}
	const auto    agent = std::filesystem::path{ argv[1] };
	QTemporaryDir data;
	auto          dataRoot = e2e::private_data_root(data);
	if (!dataRoot) {
		std::cerr << "private data root refused\n";
		return EXIT_FAILURE;
	}
	auto search = e2e::stub_claude_search(std::filesystem::path{ data.path().toStdString() } / "fixture-agent-search", agent);
	if (!search) {
		std::cerr << "fixture agent search refused\n";
		return EXIT_FAILURE;
	}
	auto server = std::make_shared<app::detail::review_submission_fixture_state>();
	auto make   = [&] {
		std::unique_ptr<app::github_application> started;
		auto                                     terminal = false;
		auto                                     options  = app::detail::github_public_path_fixture_options{ .ApplicationDataRoot = dataRoot, .ReviewSubmissionServer = server };
		options.ClaudeAgentExecutable                     = std::filesystem::path{ data.path().toStdString() } / "fixture-agent-search" / ("claude" + agent.extension().string());
		options.ClaudeSearch                              = search;
		options.FixtureAgentSession                       = true;
		auto startup                                      = access::start(app::detail::github_public_path_fixture::github_com, options, [&](auto aResult) {
			terminal = true;
			if (aResult) {
				started = std::move(*aResult);
			}
		});
		wait([&] { return terminal && startup && startup->is_quiescent(); }, "startup terminal");
		expect(started != nullptr, "startup succeeds");
		return started;
	};
	auto application = make();
	try {
		open(*application);
		auto* window = &application->window();
		// GitHub's diff decides: wait until head line 86 is said to be outside it.
		constexpr auto far = 85U;
		wait([&] { return !notice_at(*window, far).isEmpty(); }, "GitHub's diff of review.cpp is read: head line 86 takes no line comment");
		// The first line past the hunk before it that takes no comment.
		auto edge = std::optional<std::uint32_t>{ };
		for (auto line = far; line > 40U && !edge; --line) {
			if (notice_at(*window, line - 1U).isEmpty()) {
				edge = line;
			}
		}
		expect(edge.has_value() && *edge + 8U < far, "a hunk ends well before head line 86");
		const auto nearReview = *edge + 1U;
		const auto nearDrawer = *edge + 2U;
		expect(!notice_at(*window, nearReview).isEmpty() && !notice_at(*window, nearDrawer).isEmpty(), "the near lines take no line comment either");

		// A comment the review holds: written by a build that placed nothing.
		access::set_whole_diff_placement_enabled(*application, false);
		const auto heldBody = QStringLiteral("issue: Written beside the change, a line too far down.");
		write(*window, nearReview, heldBody);
		{
			auto* const start = card_child(*window, QStringLiteral("threadReviewDraft"));
			expect(start != nullptr && start->isEnabled(), "a build that placed nothing offers Start a review");
			start->click();
			wait([&] { return window->review_editor()->shown_draft() && core::pending_in_review(*window->review_editor()->shown_draft()); }, "the comment is pending in the review");
		}
		shutdown(*application);
		application.reset();

		application = make();
		open(*application);
		window = &application->window();
		agent_ready(*window);
		window->choose_modality(qt::review_modality::review);
		wait([&] { return access::reveal_fixture_file(*application, "review.cpp") == app::detail::fixture_file_reveal_result::shown; }, "review.cpp is shown again");
		auto& composer = *window->review_submission_editor_view();
		window->open_review_composition();
		wait([&] { return composer.shown_draft() && composer.shown_draft()->Comments.size() == 1U && !composer.held_comments().empty(); }, "GitHub's diff is read and the review holds the comment");
		run.draw(window->review_sheet(), QStringLiteral("review-sheet-held"));
		const auto reviewsBefore = [&] {
			std::scoped_lock lock{ server->Mutex };
			return server->ReviewPosts.size();
		}();
		const auto filesBefore = access::review_mutation_evidence(*application).FilePosts;
		if (!run.Before) {
			auto* const move = [&]() -> QAbstractButton* {
				for (auto* const button : composer.pending_list()->findChildren<QAbstractButton*>(QStringLiteral("wholeReviewPendingUnattachableMove"))) {
					if (button->isVisible()) {
						return button;
					}
				}
				return nullptr;
			}();
			expect(move != nullptr && move->text() == QStringLiteral("Move to line %1").arg(*edge), "the held row offers Move to the hunk's last line: " + (move ? move->text().toStdString() : std::string{ "none" }));
			expect(!composer.submit_action()->isEnabled(), "Submit waits while the comment is held");
			move->click();
			wait([&] {
				const auto& shown = composer.shown_draft();
				return shown && shown->Comments.size() == 1U && shown->Comments.front().Line == *edge - 1U && shown->Comments.front().Body == heldBody.toStdString() && composer.held_comments().empty();
			},
				 "Move takes it to the nearest changed line, still in the review, and nothing is held");
		}

		// The drawer: a comment written on a line GitHub takes no comment on.
		const auto nearBody = QStringLiteral("nit: This name reads oddly here.");
		write(*window, nearDrawer, nearBody);
		if (run.Before) {
			auto* const start = card_child(*window, QStringLiteral("threadReviewDraft"));
			expect(start != nullptr, "the build before offers Start a review");
			start->click();
			QApplication::processEvents();
			run.draw(window->conversation_panel(), QStringLiteral("drawer-start-review"));
			shutdown(*application);
			std::cout << "unattachable-comment:before:" << run.Drawn << '\n';
			return EXIT_SUCCESS;
		}
		wait([&] { return card_child<QWidget>(*window, QStringLiteral("threadDraftUnattachable")) != nullptr; }, "the drawer shows the warning block");
		auto* const block = card_child<QWidget>(*window, QStringLiteral("threadDraftUnattachable"));
		auto* const why   = card_child<QLabel>(*window, QStringLiteral("threadDraftUnattachableReason"));
		expect(why != nullptr && why->text().contains(QStringLiteral(" attach a comment to line %1: no change in this pull request is near it.").arg(nearDrawer + 1U)), "it says why, in plain words");
		auto* const move = card_child(*window, QStringLiteral("threadDraftUnattachableMove"));
		auto* const post = card_child(*window, QStringLiteral("threadDraftUnattachablePost"));
		// The hunk's last line holds the comment moved from the review: the
		// one above it is the nearest free.
		expect(move != nullptr && move->text() == QStringLiteral("Move to line %1").arg(*edge - 1U), "Move names the nearest changed line without a comment: " + (move ? move->text().toStdString() : std::string{ "none" }));
		expect(post != nullptr && post->text() == QStringLiteral("Post on file") && post->toolTip().contains(QStringLiteral("links to line %1").arg(nearDrawer + 1U)),
			   "Post on file, its tip naming the line it links to");
		// The owner, 2026-12-01: every action fits one row.
		expect(move->geometry().top() == post->geometry().top(), "Move and Post on file share one row");
		expect(card_child(*window, QStringLiteral("threadDraftUnattachableAsk")) == nullptr, "a line is near: the agent is not offered");
		expect(card_child(*window, QStringLiteral("threadReviewDraft")) == nullptr && card_child(*window, QStringLiteral("threadPublishDraft")) == nullptr,
			   "Start a review and Add single comment give way to the warning's actions");
		expect(!window->review_editor()->publish_action()->isEnabled(), "Publish waits for a choice: nothing goes on the file by itself");
		expect(block->accessibleDescription() == why->text(), "assistive technology reads the warning whole");
		run.draw(window->conversation_panel(), QStringLiteral("drawer-near"));
		move->click();
		wait([&] { return shown_line(*window) == std::optional{ *edge - 2U } && window->review_editor()->shown_draft()->Body == nearBody.toStdString(); }, "Move writes the words on the nearest changed line");
		wait([&] {
			auto* const start = card_child(*window, QStringLiteral("threadReviewDraft"));
			return start != nullptr && start->isEnabled();
		},
			 "there Start a review is offered again");
		// The drawer is the comment's own; it opens on the line moved to.
		card_child(*window, QStringLiteral("threadReviewDraft"))->click();
		wait([&] { return window->review_editor()->shown_draft() && core::pending_in_review(*window->review_editor()->shown_draft()); }, "the moved comment joins the review");

		// Far from every hunk: the agent places it. The comment is written
		// while the agent's setup is open, so the agent is not ready, as when
		// a session's own Check still runs after a relaunch (0.6.0 build 178,
		// Windows). Check it works is pressed after: Place nearby comes once
		// the agent is ready, not with the next line chosen.
		const auto agentBody = QStringLiteral("question: Is this still needed?");
		window->open_agent_setup();
		wait([&] { return window->agent_tab()->setup_readiness() != qt::agent_setup_readiness::ready; }, "with its setup open, the agent is not ready");
		write(*window, far, agentBody);
		expect(window->agent_tab()->setup_readiness() != qt::agent_setup_readiness::ready, "the far comment is written while the agent is not ready: " + e2e::agent_setup_facts(*window));
		// Check it works, unless a Check the session began itself ends the
		// setup first.
		window->open_agent_setup();
		const auto offered = [&]() -> QPushButton* {
			auto* const check = window->agent_setup()->findChild<QPushButton*>(QStringLiteral("agentSetupCheck"));
			return check != nullptr && check->isVisible() && check->isEnabled() ? check : nullptr;
		};
		wait([&] { return offered() != nullptr || window->agent_tab()->setup_readiness() == qt::agent_setup_readiness::ready; }, "the setup offers Check it works");
		if (auto* const check = offered(); check != nullptr && window->agent_tab()->setup_readiness() != qt::agent_setup_readiness::ready) {
			check->click();
		}
		if (const auto failure = e2e::finish_agent_setup(*window, e2e::agent_setup_first_check::session, "fixture agent")) {
			throw std::runtime_error{ *failure };
		}
		// Back to the comment's drawer.
		window->tray_tabs()->setCurrentIndex(0);
		wait_for_ask(*window, "far from a change, Ask the agent is offered");
		wait([&] {
			auto* const shown = card_child(*window, QStringLiteral("threadDraftUnattachableAsk"));
			return shown != nullptr && shown->isVisible();
		},
			 "the comment's drawer is shown again");
		expect(card_child(*window, QStringLiteral("threadDraftUnattachableMove")) == nullptr, "and no Move");
		auto* const ask = card_child(*window, QStringLiteral("threadDraftUnattachableAsk"));
		expect(ask->text() == QStringLiteral("Place nearby"), "the agent's action is Place nearby: " + ask->text().toStdString());
		expect(ask->geometry().top() == card_child(*window, QStringLiteral("threadDraftUnattachablePost"))->geometry().top(), "Place nearby and Post on file share one row");
		run.draw(window->conversation_panel(), QStringLiteral("drawer-far"));
		const auto turns = window->agent_tab()->turn_count();
		ask->click();
		wait([&] { return shown_line(*window) != std::optional{ far } && window->review_editor()->shown_draft() && window->review_editor()->shown_draft()->Body == agentBody.toStdString(); },
			 "the agent names a line, the core takes it, and the comment moves there");
		expect(window->agent_tab()->turn_count() == turns + 1U, "one turn was asked");
		const auto placed = *shown_line(*window);
		expect(notice_at(*window, placed).isEmpty(), "GitHub takes a comment on the line the agent named");
		wait([&] { return window->comparison_surface()->select_conversation_line(core::diff_side::right, placed); }, "the placed comment's line");
		wait([&] { return window->comment_action()->isEnabled(); }, "the placed comment opens");
		window->comment_action()->trigger();
		wait([&] {
			auto* const start = card_child(*window, QStringLiteral("threadReviewDraft"));
			return start != nullptr && start->isEnabled();
		},
			 "the placed comment offers Start a review");
		card_child(*window, QStringLiteral("threadReviewDraft"))->click();
		wait([&] { return window->review_editor()->shown_draft() && core::pending_in_review(*window->review_editor()->shown_draft()); }, "the placed comment joins the review");

		// The agent finds no line: nothing moves, and the comment says so.
		const auto noneBody = QStringLiteral("note: FIXTURE_PLACE_NONE about the whole file.");
		write(*window, far, noneBody);
		wait_for_ask(*window, "Ask is offered again");
		card_child(*window, QStringLiteral("threadDraftUnattachableAsk"))->click();
		wait([&] {
			auto* const outcome = card_child<QLabel>(*window, QStringLiteral("threadDraftUnattachableOutcome"));
			return outcome != nullptr && outcome->text().contains(QStringLiteral("found no line this comment fits. It is still on line %1.").arg(far + 1U));
		},
			 "the agent found no line: it says so plainly");
		expect(shown_line(*window) == std::optional{ far } && window->review_editor()->shown_draft()->Body == noneBody.toStdString(), "the comment stays where it was, as written");
		run.draw(window->conversation_panel(), QStringLiteral("drawer-agent-none"));
		// [[BPR-2457]]. Post on file with a review in progress: the comment
		// joins the review as a file comment, and nothing is posted now
		// (owner, 2026-12-01: "File comments should be allowed to be added to
		// the pending review instead of posted immediately").
		auto* const inReview = card_child(*window, QStringLiteral("threadDraftUnattachablePost"));
		expect(inReview->toolTip().contains(QStringLiteral("Adds it to your review")), "with a review in progress Post on file says it joins the review: " + inReview->toolTip().toStdString());
		inReview->click();
		wait([&] {
			const auto& shown = window->review_editor()->shown_draft();
			return shown && shown->FileSubject && core::pending_in_review(*shown) && shown->Body == noneBody.toStdString();
		},
			 "Post on file makes it a file comment in the review");
		expect(access::review_mutation_evidence(*application).FilePosts == filesBefore, "nothing is posted on its own");
		wait([&] { return card_child(*window, QStringLiteral("threadDraftUnattachable")) == nullptr; }, "the warning gives way: it goes on the file with the review");
		run.draw(window->conversation_panel(), QStringLiteral("drawer-file-comment-in-review"));

		// Submit: the three comments at the lines they were moved to, and the
		// file comment, through GitHub's pending review.
		window->open_review_composition();
		wait([&] { return composer.shown_draft() && composer.shown_draft()->Comments.size() == 4U && composer.held_comments().empty() && composer.submit_action()->isEnabled(); },
			 "the review carries the three moved comments and the file comment, nothing held");
		run.draw(window->review_sheet(), QStringLiteral("review-sheet-file-comment"));
		const auto lines = [&] {
			auto carried = std::vector<std::uint32_t>{ };
			for (const auto& comment : composer.shown_draft()->Comments) {
				if (!comment.FileSubject) {
					carried.push_back(comment.Line);
				}
			}
			std::ranges::sort(carried);
			return carried;
		}();
		expect(lines.size() == 3U && std::ranges::count(lines, *edge - 1U) == 1 && std::ranges::count(lines, *edge - 2U) == 1 && std::ranges::count(lines, placed) == 1, "each at the line it was moved to");
		expect(std::ranges::count_if(composer.shown_draft()->Comments, [&](const core::review_submission_comment& aComment) { return aComment.FileSubject && aComment.Line == far; }) == 1,
			   "and the file comment linking head line 86");
		composer.submit_action()->trigger();
		wait([&] {
			std::scoped_lock lock{ server->Mutex };
			return server->PendingSubmits == 1U;
		},
			 "the review is submitted through its pending review");
		const auto fileBody = "https://github.com/octo-org/review-repository/blob/" + access::accepted_head(*application) + "/review.cpp#L" + std::to_string(far + 1U) + "\n\n" + noneBody.toStdString();
		{
			std::scoped_lock lock{ server->Mutex };
			expect(server->ReviewPosts.size() == reviewsBefore && server->PendingReviewPosts.size() == 1U && server->FileThreadPosts.size() == 1U && !server->SubmissionPending,
				   "one pending review, one file thread, one submit, and no review sent whole");
			for (const auto& body : { heldBody, nearBody, agentBody }) {
				expect(std::ranges::count_if(server->PreviousComments, [&body](const application::staged_review_comment& aComment) { return aComment.Body == body.toStdString(); }) == 1,
					   "GitHub holds each moved comment once, in the review");
			}
			const auto file = std::ranges::find_if(server->PreviousComments, [&fileBody](const application::staged_review_comment& aComment) { return aComment.Body == fileBody; });
			expect(file != server->PreviousComments.end() && std::ranges::count(server->FileSubjectCommentIds, file->Id) == 1 && file->Review == server->PreviousReviews.back().Id,
				   "and the file comment once, on the file, in the same review, linking head line 86");
		}
		expect(access::review_mutation_evidence(*application).FilePosts == filesBefore, "submitting posted no file comment on its own");

		// With no review in progress Post on file posts at once, as before.
		// The published review went Home ([[BPR-1816]]): the pull request is
		// opened afresh, with nothing pending.
		shutdown(*application);
		application.reset();
		application = make();
		open(*application);
		window = &application->window();
		agent_ready(*window);
		wait([&] { return window->review_submission_editor_view()->shown_draft() && window->review_submission_editor_view()->shown_draft()->Comments.empty(); }, "nothing is pending");
		wait([&] { return !notice_at(*window, far).isEmpty(); }, "GitHub's diff of review.cpp is read again");
		const auto filesAlone = access::review_mutation_evidence(*application).FilePosts;
		const auto aloneBody  = QStringLiteral("note: FIXTURE_PLACE_NONE once more.");
		write(*window, far, aloneBody);
		wait([&] { return card_child(*window, QStringLiteral("threadDraftUnattachablePost")) != nullptr; }, "Post on file is offered");
		auto* const alone = card_child(*window, QStringLiteral("threadDraftUnattachablePost"));
		expect(alone->toolTip().contains(QStringLiteral("Posts it now")), "with no review it posts now: " + alone->toolTip().toStdString());
		alone->click();
		wait([&] { return access::review_mutation_evidence(*application).FilePosts == filesAlone + 1U; }, "Post on file posts it at once");
		const auto posted = access::review_mutation_evidence(*application);
		expect(posted.LastFile && posted.LastPath == "review.cpp"
				   && posted.LastBody == "https://github.com/octo-org/review-repository/blob/" + access::accepted_head(*application) + "/review.cpp#L" + std::to_string(far + 1U) + "\n\n" + aloneBody.toStdString(),
			   "a file comment linking to head line 86, its words as written");

		// [[BPR-2323]]. A suggested change on a line GitHub attaches nothing
		// to can only go on the file as code: the warning says so before
		// Post, and Post makes it a block in the file's language first, then
		// posts it, without Commit suggestion.
		const auto suggestionBody = QStringLiteral("issue: the same clamp is missing here.\n\n```suggestion\n\tclamp(width, 1);\n```");
		const auto codeBody       = QStringLiteral("issue: the same clamp is missing here.\n\n```cpp\n\tclamp(width, 1);\n```");
		// Opened afresh, as the comment just posted has its own thread there.
		shutdown(*application);
		application.reset();
		application = make();
		open(*application);
		window = &application->window();
		agent_ready(*window);
		wait([&] { return !notice_at(*window, far).isEmpty(); }, "GitHub's diff of review.cpp is read for the suggestion");
		const auto filesCode = access::review_mutation_evidence(*application).FilePosts;
		write(*window, far, suggestionBody);
		wait([&] { return card_child(*window, QStringLiteral("threadDraftUnattachablePost")) != nullptr; }, "Post on file is offered for the suggestion");
		auto* const codeWhy = card_child<QLabel>(*window, QStringLiteral("threadDraftUnattachableReason"));
		expect(codeWhy != nullptr && codeWhy->text().contains(QStringLiteral("without Commit suggestion")),
			   "the warning says the suggestion goes on the file as code: " + (codeWhy ? codeWhy->text().toStdString() : std::string{ "none" }));
		auto* const code = card_child(*window, QStringLiteral("threadDraftUnattachablePost"));
		expect(code->toolTip().contains(QStringLiteral("code block")), "Post on file's tip says it becomes a code block: " + code->toolTip().toStdString());
		code->click();
		wait([&] { return access::review_mutation_evidence(*application).FilePosts == filesCode + 1U; }, "Post on file posts the suggestion as code, not refused");
		const auto coded = access::review_mutation_evidence(*application);
		expect(coded.LastFile && coded.LastPath == "review.cpp"
				   && coded.LastBody == "https://github.com/octo-org/review-repository/blob/" + access::accepted_head(*application) + "/review.cpp#L" + std::to_string(far + 1U) + "\n\n" + codeBody.toStdString(),
			   "a file comment linking to head line 86, its suggestion a cpp block: " + coded.LastBody);
		shutdown(*application);
	} catch (const std::exception& aError) {
		std::cerr << "unattachable-comment:fail " << aError.what() << '\n';
		if (application) {
			shutdown(*application);
		}
		return EXIT_FAILURE;
	}
	std::cout << "unattachable-comment:pass" << (run.Drawn > 0U ? " rendered " + std::to_string(run.Drawn) : std::string{ }) << '\n';
	return EXIT_SUCCESS;
}
