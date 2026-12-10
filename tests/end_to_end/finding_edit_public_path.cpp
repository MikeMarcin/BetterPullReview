/// \file
/// \brief [[BPR-2465]] (owner, 2026-12-01: "I had a PR review report that had
/// a finding on a line (call it N) that also mentioned a similar finding on
/// line (M). The issue is line N was off-hunk and M was on hunk so I opened
/// the chat for that finding and asked it to retarget to comment to line M.
/// And it said it couldn't do that. Furthermore I think it's silly that chat
/// about a finding can only update the comment and not the report finding
/// itself ... findings should be able to be moved as a result even.").
///
/// Through the shipped window, with the Fixture agent, on the fixture's pull
/// request #21. `src/engine/renderer.h` changes from line 7 on, so GitHub's
/// diff of it begins at line 4: line 3 takes no line comment and line 7 does.
/// No real agent, no network, no cost; nothing is published.
///
/// - Review src/engine/renderer.h answers a report whose first finding is on
///   line 3 and names line 7. Draft comment drafts it on line 3, its
///   suggested change as a code block ([[BPR-2323]]): GitHub attaches no
///   line comment there, so a suggestion could never be published.
/// - Ask follow-up, then "make it a nitpick": the chat shows a proposed
///   change, its label and comment before and after, and Discard changes
///   nothing.
/// - "move it to line 40": the proposal says the file has no such line, and
///   Apply waits; Discard.
/// - "move it to line 7": the proposal shows the place before and after and
///   that GitHub can attach a comment there; nothing moves until Apply.
///   Apply moves the finding in the report and its draft together: the
///   report shows the finding at line 7 and says it was moved from line 3 by
///   the reviewer, the draft is on line 7 with its words and GitHub attaches
///   it, and the draft on line 3 is gone.
/// - Closed and started again on the same data, the report still shows the
///   finding at line 7, moved, and its draft there.
/// - Restore original: the finding reads as its agent wrote it, on line 3.
/// - A second finding, on changed lines, is moved for the finding alone: its
///   comment stays where it was, and the report says so.
///
///     finding_edit_public_path
#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../support/diagnostic_files.hpp"
#include "bpr/application/diagnostic_log_port.hpp"
#include "bpr/core/finding_edit.hpp"
#include "bpr/qt/agent_report_view.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/ask_menu.hpp"
#include "bpr/qt/conversation_cards_view.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/item_side_chat.hpp"
#include "bpr/qt/review_draft_editor.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"
#include "public_path_poll.hpp"
#include "report_page_rows.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QLineEdit>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTextEdit>

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

namespace {
	using namespace bpr;
	using access = app::detail::github_application_fixture_access;

	/// The header the course reviews.
	[[nodiscard]] auto header_path() -> QString { return QStringLiteral("src/engine/renderer.h"); }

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

	/// With `BPR_FINDING_EDIT_RENDER_ROOT` set, a widget is saved there as a
	/// PNG (the owner's looks).
	void render(QWidget& aWidget, const QString& aName)
	{
		const auto root = qEnvironmentVariable("BPR_FINDING_EDIT_RENDER_ROOT");
		if (root.isEmpty()) {
			return;
		}
		QApplication::processEvents();
		static_cast<void>(aWidget.grab().save(root + QLatin1Char('/') + aName + QStringLiteral(".png")));
	}

	/// Asks `aQuestion` in the side chat and waits for its answer.
	void ask(qt::item_side_chat& aChat, const QString& aQuestion)
	{
		wait([&] { return !aChat.history_button()->property("loading").toBool(); }, "the item chat's sessions are read");
		const auto before = aChat.answers().size();
		aChat.composer()->setPlainText(aQuestion);
		aChat.send_button()->click();
		wait([&] { return aChat.answers().size() == before + 1 && !aChat.running(); }, "the chat answers \"" + aQuestion.toStdString() + "\"; it says: " + aChat.status_text().toStdString());
	}

	/// The words of the reviewer's draft on head line `aLine` (one-based) of
	/// the header, as the review's list of drafts holds it; none when no
	/// draft is there.
	auto draft_at(const qt::workbench_window& aWindow, const std::uint32_t aLine) -> std::optional<QString>
	{
		for (const auto& entry : aWindow.draft_roster().Entries) {
			if (entry.Path == header_path().toStdString() && entry.Line + 1U == aLine) {
				return QString::fromStdString(entry.Body);
			}
		}
		return std::nullopt;
	}

	struct session
	{
		std::unique_ptr<app::github_application> Application;
		QPushButton*                             OpenReport = nullptr;
	};

	/// Starts the application on `aData`, opens the pull request with the
	/// header in Review and the Agent tab ready.
	void start(session& aSession, const std::optional<std::filesystem::path>& aData)
	{
		auto options                = app::detail::github_public_path_fixture_options{ .ApplicationDataRoot = aData };
		options.FixtureAgentSession = true;
		auto terminal               = false;
		auto startup                = access::start(app::detail::github_public_path_fixture::nested_folders_v1, std::move(options), [&](auto aResult) {
			terminal = true;
			if (aResult) {
				aSession.Application = std::move(*aResult);
			}
		});
		wait([&] { return terminal && startup && startup->is_quiescent(); }, "startup terminal");
		expect(aSession.Application != nullptr, "startup succeeds");
		aSession.Application->show();
		auto& window = aSession.Application->window();
		window.resize(1440, 960);
		window.github_connect_action()->trigger();
		wait([&] { return window.github_open_action()->isEnabled(); }, "connected");
		window.home_open_bar()->setText(QStringLiteral("bpr-fixtures/nested-folders#21"));
		window.home_open_action()->trigger();
		wait([&] { return window.open_file_in_review(header_path()) && window.active_document_path() == header_path(); }, "the header opens in Review");
		wait([&] { return window.comparison_surface() != nullptr && window.comparison_surface()->current_result() != nullptr; }, "the comparison is in");
		window.open_agent_question();
		wait([&] { return window.agent_tab()->setup_readiness() == qt::agent_setup_readiness::ready; }, "the fixture agent is set up");
	}

	void stop(session& aSession)
	{
		aSession.Application->begin_shutdown();
		wait([&] { return aSession.Application->status().ShutdownComplete; }, "shutdown");
		aSession.Application.reset();
		aSession.OpenReport = nullptr;
	}

	/// Opens the report of the Agent tab's last turn that has one.
	void open_report(session& aSession)
	{
		auto&       window = aSession.Application->window();
		auto* const tab    = window.agent_tab();
		wait([&] {
			for (auto turn = tab->turn_count(); turn > 0U && aSession.OpenReport == nullptr; --turn) {
				if (auto* const card = tab->turn_report_card(turn - 1U); card != nullptr) {
					aSession.OpenReport = card->findChild<QPushButton*>(QStringLiteral("agentTurnReportOpen"));
				}
			}
			return aSession.OpenReport != nullptr;
		},
			 "the review's turn has its Open report row");
		aSession.OpenReport->click();
		wait([&] { return window.report_shown() && window.report_view()->isVisible() && window.report_view()->findings().size() == 2U; }, "the report opens with its two findings");
		QApplication::processEvents();
	}
} // namespace

auto main(int argc, char** argv) -> int
{
	qputenv("QT_QPA_PLATFORM", qEnvironmentVariableIsSet("QT_QPA_PLATFORM") ? qgetenv("QT_QPA_PLATFORM") : QByteArray{ "offscreen" });
	QApplication  qtApplication{ argc, argv };
	QTemporaryDir data;
	auto          dataRoot = e2e::private_data_root(data);
	if (!dataRoot) {
		std::cerr << "finding-edit: no private data root\n";
		return EXIT_FAILURE;
	}
	auto run = session{ };
	try {
		start(run, dataRoot);
		auto*      window = &run.Application->window();
		auto*      tab    = window->agent_tab();
		const auto before = access::review_mutation_evidence(*run.Application);
		const auto unsent = [&] {
			const auto after = access::review_mutation_evidence(*run.Application);
			return after.Submissions == before.Submissions && after.StoredComments == before.StoredComments && after.NativePosts == before.NativePosts && after.FilePosts == before.FilePosts;
		};

		// Review src/engine/renderer.h: the report.
		{
			auto* const reviewAsk = window->review_ask_button();
			auto*       review    = static_cast<QAction*>(nullptr);
			wait([&] {
				reviewAsk->refresh_menu();
				for (auto* const action : reviewAsk->menu()->findChildren<QAction*>()) {
					if (action->objectName().startsWith(QStringLiteral("quickAsk_agent-tab.review-open-file_"))) {
						review = action;
					}
				}
				return review != nullptr && review->isEnabled();
			},
				 "Review this file is offered on the header");
			const auto turns = tab->turn_count();
			review->trigger();
			wait([&] { return tab->turn_count() == turns + 1U && tab->state() != qt::agent_tab_state::working && tab->turn_outcome(turns).has_value() && access::agent_invocation_evidence(*run.Application).Quiescent; },
				 "the header's review is answered");
		}
		open_report(run);
		auto*      report = window->report_view();
		const auto thread = report->findings().at(0).Outline;
		const auto size   = report->findings().at(1).Outline;
		expect(report->findings().at(0).Path == header_path().toStdString() && report->findings().at(0).First == 3U && report->findings().at(0).Keep == core::report_keep::draft_comment && report->findings().at(0).Card.has_value(),
			   "the report's first finding is on line 3 of the header, a finding card");
		expect(report->finding_history(thread).isEmpty() && !report->dressed_view()->toPlainText().contains(QStringLiteral("Restore original")), "a finding as its agent wrote it says nothing of edits");

		// Draft comment on line 3: a line GitHub attaches no comment to.
		expect(report->press(thread, qt::report_link::keep), "Draft comment is pressed");
		wait([&] { return report->keep_state(thread).Phase == qt::report_keep_phase::kept || report->keep_state(thread).Phase == qt::report_keep_phase::refused; }, "Draft comment is answered");
		expect(report->keep_state(thread).Phase == qt::report_keep_phase::kept, "the finding is drafted: " + report->keep_state(thread).Why.toStdString());
		wait([&] { return draft_at(*window, 3U).has_value(); }, "its draft stands on line 3");
		const auto words = *draft_at(*window, 3U);
		expect(words.contains(QStringLiteral("say which thread may call this")), "the draft holds the suggested comment: " + words.toStdString());
		// [[BPR-2323]]. Its suggested change is on a line GitHub attaches no
		// comment to: it is drafted as a code block in the file's language,
		// never as a suggestion GitHub must refuse, and the finding says so.
		expect(words.contains(QStringLiteral("```h\n// Call only from the render thread.\n```")) && !words.contains(QStringLiteral("```suggestion")),
			   "the suggestion is drafted as a code block: " + words.toStdString());
		expect(report->keep_state(thread).Why.startsWith(QStringLiteral("Line 3 is not in this pull request's changes, so its suggested change was drafted as a code block")),
			   "and the finding says why: " + report->keep_state(thread).Why.toStdString());

		// Ask follow-up: the chat about the finding.
		auto* const chat = window->item_side_chat();
		expect(report->press(thread, qt::report_link::ask), "Ask follow-up is pressed on the finding");
		wait([&] { return chat->isVisible() && chat->subject_text() == QStringLiteral("Suggested comment at renderer.h:3"); }, "the side chat about the finding: " + chat->subject_text().toStdString());

		// A change of label and comment is shown before and after; Discard.
		ask(*chat, QStringLiteral("make it a nitpick"));
		wait([&] { return chat->edit_card() != nullptr; }, "the chat shows a proposed change; it says: " + chat->status_text().toStdString());
		expect(chat->answers().back().startsWith(QStringLiteral("Fixture agent: I propose making it a nitpick.")) && !chat->answers().back().contains(QStringLiteral("bpr-finding-edit")),
			   "the answer shows without its block: " + chat->answers().back().toStdString());
		expect(chat->edit_text().contains(QStringLiteral("Before: issue (non-blocking)")) && chat->edit_text().contains(QStringLiteral("After: nitpick")) && chat->edit_text().contains(QStringLiteral("After: nitpick: say which thread may call this."))
				   && chat->edit_finding_choice()->isChecked() && chat->edit_comment_choice()->isChecked() && chat->edit_apply_button()->isEnabled(),
			   "its label and comment before and after, for the finding and its comment:\n" + chat->edit_text().toStdString());
		render(*chat, QStringLiteral("finding-edit-relabel"));
		chat->edit_discard_button()->click();
		wait([&] { return chat->edit_card() == nullptr; }, "Discard drops the proposal");
		expect(report->findings().at(0).First == 3U && report->finding_history(thread).isEmpty() && report->dressed_view()->toPlainText().contains(QStringLiteral("issue (non-blocking)")), "and nothing changed");

		// A line the file does not have cannot be applied.
		ask(*chat, QStringLiteral("move it to line 40"));
		wait([&] { return chat->edit_card() != nullptr && chat->edit_target_text().contains(QStringLiteral("16 lines")); }, "the proposal says the file has no line 40: " + chat->edit_target_text().toStdString());
		expect(!chat->edit_apply_button()->isEnabled() && chat->edit_discard_button()->isEnabled() && chat->edit_target_text().contains(QStringLiteral("so it has no line 40")), "Apply waits; Discard is offered");
		render(*chat, QStringLiteral("finding-edit-no-such-line"));
		chat->edit_discard_button()->click();
		wait([&] { return chat->edit_card() == nullptr; }, "Discard drops it");

		// The owner's case: retarget to line 7.
		ask(*chat, QStringLiteral("retarget this to line 7"));
		wait([&] { return chat->edit_card() != nullptr && chat->edit_target_text() == QStringLiteral("GitHub can attach a comment to line 7."); },
			 "the proposal says GitHub can attach a comment to line 7: " + chat->edit_target_text().toStdString() + " | " + chat->status_text().toStdString());
		expect(chat->edit_text().contains(QStringLiteral("Before: renderer.h:3")) && chat->edit_text().contains(QStringLiteral("After: renderer.h:7")), "the place before and after:\n" + chat->edit_text().toStdString());
		expect(chat->edit_finding_choice()->isVisible() && chat->edit_finding_choice()->isChecked() && chat->edit_comment_choice()->isChecked() && chat->edit_apply_button()->isEnabled(), "Apply moves both by default");
		expect(report->findings().at(0).First == 3U && draft_at(*window, 3U).has_value() && !draft_at(*window, 7U).has_value(), "nothing moves before Apply");
		// Neither chosen, nothing to apply; both again.
		chat->edit_finding_choice()->setChecked(false);
		chat->edit_comment_choice()->setChecked(false);
		expect(!chat->edit_apply_button()->isEnabled(), "with neither chosen Apply waits");
		chat->edit_finding_choice()->setChecked(true);
		chat->edit_comment_choice()->setChecked(true);
		render(*chat, QStringLiteral("finding-edit-move"));
		render(*window, QStringLiteral("finding-edit-move-window"));
		chat->edit_apply_button()->click();
		wait([&] { return chat->status_text().contains(QStringLiteral("Its draft moved with it.")); }, "Apply moves the finding and its draft: " + chat->status_text().toStdString());
		expect(chat->edit_card() == nullptr && chat->subject_text() == QStringLiteral("Suggested comment at renderer.h:7"), "the chat is about the finding where it now stands: " + chat->subject_text().toStdString());
		wait([&] { return draft_at(*window, 7U).has_value() && !draft_at(*window, 3U).has_value(); }, "the draft is on line 7 and the one on line 3 is gone");
		expect(*draft_at(*window, 7U) == words, "with its words: " + draft_at(*window, 7U)->toStdString());
		{
			const auto page = report->dressed_view()->toPlainText();
			expect(report->findings().at(0).First == 7U && report->findings().at(0).Last == 7U && report->finding_history(thread) == QStringLiteral("Moved from line 3 by you."), "the finding is at line 7: " + report->finding_history(thread).toStdString());
			expect(page.contains(QStringLiteral("src/engine/renderer.h:7")) && !page.contains(QStringLiteral("src/engine/renderer.h:3")) && page.contains(QStringLiteral("Moved from line 3 by you. Restore original")),
				   "the report shows it there and says it was moved by the reviewer:\n" + page.toStdString());
			expect(report->keep_state(thread).Phase == qt::report_keep_phase::kept && e2e::report_rows_wrong(*report).empty(), "it is still drafted, and the page's rows are whole: " + e2e::report_rows_wrong(*report));
		}
		render(*report, QStringLiteral("finding-edit-report-moved"));
		expect(unsent(), "nothing is published");

		// The moved draft: GitHub attaches it, so it carries no warning.
		expect(report->press(thread, qt::report_link::go), "Go to draft is pressed");
		wait([&] { return !window->report_shown() && window->conversation_panel()->cards()->writing_draft() && window->review_editor()->shown_draft() && window->review_editor()->shown_draft()->Anchor.Line == 6U; },
			 "Go to draft opens the draft on line 7");
		for (int round = 0; round < 4; ++round) {
			QApplication::processEvents();
		}
		expect(window->review_editor()->target_notice_text().isEmpty(), "GitHub attaches a comment there: the draft says nothing of its line: " + window->review_editor()->target_notice_text().toStdString());
		render(*window, QStringLiteral("finding-edit-draft-moved"));

		// The second finding, on changed lines: moved for the finding alone.
		open_report(run);
		expect(report->press(size, qt::report_link::ask), "Ask follow-up is pressed on the second finding");
		wait([&] { return chat->isVisible() && chat->subject_text() == QStringLiteral("Suggested comment at renderer.h:14–15"); }, "the chat about the second finding: " + chat->subject_text().toStdString());
		ask(*chat, QStringLiteral("move only the finding to line 2"));
		wait([&] { return chat->edit_card() != nullptr && chat->edit_target_text().startsWith(QStringLiteral("GitHub can't attach a comment to line 2")); }, "the proposal says GitHub can't attach a comment to line 2: " + chat->edit_target_text().toStdString());
		expect(chat->edit_target_text().contains(QStringLiteral("The nearest line it takes is 4.")) && chat->edit_apply_button()->isEnabled() && chat->edit_finding_choice()->isChecked() && !chat->edit_comment_choice()->isChecked(),
			   "it can still be applied, for the finding alone as the agent said: " + chat->edit_target_text().toStdString());
		render(*chat, QStringLiteral("finding-edit-unattachable"));
		chat->edit_apply_button()->click();
		wait([&] { return report->finding_history(size) == QStringLiteral("Moved from lines 14-15 by you. Its comment goes on lines 14-15."); }, "the report says the finding moved and its comment did not go with it: " + report->finding_history(size).toStdString());
		expect(report->findings().at(1).First == 14U && report->findings().at(1).Last == 15U && report->dressed_view()->toPlainText().contains(QStringLiteral("src/engine/renderer.h:2")),
			   "the finding shows at line 2 and its comment still drafts on lines 14-15");
		expect(chat->status_text().startsWith(QStringLiteral("The finding was changed; its comment is as it was.")), "the chat says what changed: " + chat->status_text().toStdString());

		// A restart: the report shows what the reviewer applied.
		stop(run);
		start(run, dataRoot);
		window = &run.Application->window();
		wait([&] { return window->agent_tab()->turn_count() >= 1U; }, "the stored conversation comes back");
		open_report(run);
		report = window->report_view();
		wait([&] { return report->finding_history(thread) == QStringLiteral("Moved from line 3 by you."); }, "after a restart the first finding is still moved: " + report->finding_history(thread).toStdString());
		expect(report->findings().at(0).First == 7U && report->dressed_view()->toPlainText().contains(QStringLiteral("src/engine/renderer.h:7")) && report->finding_history(size).startsWith(QStringLiteral("Moved from lines 14-15 by you.")),
			   "both findings are where the reviewer left them");
		wait([&] { return report->keep_state(thread).Phase == qt::report_keep_phase::kept && draft_at(*window, 7U).has_value(); }, "and the first is still drafted, on line 7");

		// Restore original: the agent's own text was never lost.
		expect(report->press(thread, qt::report_link::restore_original), "Restore original is pressed");
		wait([&] { return report->finding_history(thread).isEmpty(); }, "the finding is as its agent wrote it");
		expect(report->findings().at(0).First == 3U && report->dressed_view()->toPlainText().contains(QStringLiteral("src/engine/renderer.h:3")) && draft_at(*window, 7U).has_value(),
			   "it reads on line 3 again, and the draft the reviewer moved stays where it is");
		expect(access::review_mutation_evidence(*run.Application).Submissions == 0U, "nothing was published");
		// [[BPR-2323]]. Restore original is one side chat line: the edit it
		// undid and the comment's lengths, the finding named by its subject
		// and never by its key.
		{
			const auto control = std::dynamic_pointer_cast<application::diagnostic_control_port>(access::diagnostic_log(*run.Application));
			expect(control != nullptr && control->flush_for_export(false).has_value(), "the log is flushed");
			const auto logs     = tests::read_diagnostic_logs(*dataRoot);
			const auto restored = logs.find("action=side_chat_restore failure=none");
			expect(restored != std::string::npos && logs.find("apply=edit_finding", restored) != std::string::npos, "the log has the Restore, naming the edit it undid");
			expect(logs.find("finding:") == std::string::npos && logs.find("report:") == std::string::npos, "and no finding's key");
		}

		stop(run);
		std::cout << "finding-edit:pass\n";
		return EXIT_SUCCESS;
	} catch (const std::exception& aError) {
		std::cerr << "finding-edit: " << aError.what() << '\n';
		if (run.Application) {
			run.Application->begin_shutdown();
			static_cast<void>(e2e::wait_until_plain([&] { return run.Application->status().ShutdownComplete; }, e2e::extended_agent_budget));
		}
		return EXIT_FAILURE;
	}
}
