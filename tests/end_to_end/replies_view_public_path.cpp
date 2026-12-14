// RFC-BPR-0145 AC07 ([[BPR-2573]]). The replies view, through the composed
// window, on a pull request I authored (conversations-v1, #418) and on one I
// review (returning-review-v1, #21, as jiayin).
//
// Replies are written the way a person writes them, in their conversations'
// drawers. The Overview's title line then offers them; its press opens one
// sheet over the window listing every unsent reply with who raised the
// conversation, the comment answered, the code it is on, and the draft beneath.
// Each reply is edited where it stands, held back and let go, and discarded;
// the keyboard walks the replies' words, Hold back and Discard in order, and
// Escape closes the sheet keeping what was written. Nothing is sent to GitHub
// and no reply needed a press of its own. Each reply's code is coloured by the
// application's own highlighter. With BPR_REPLIES_VIEW_RENDER_ROOT set, the
// sheet is drawn light and dark for the owner's look.
#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "bpr/qt/appearance_settings_panel.hpp"
#include "bpr/qt/conversation_cards_view.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"
#include "bpr/qt/replies_sheet.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QDir>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPoint>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStyleHints>
#include <QTemporaryDir>
#include <QTextEdit>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace {
	using namespace bpr;
	using tests::expect;
	using access = app::detail::github_application_fixture_access;
	using bpr::tests::wait_for_state;

	void make_active(QWidget& aWindow)
	{
		if (!aWindow.isActiveWindow()) {
			QT_WARNING_PUSH
			QT_WARNING_DISABLE_DEPRECATED
			QApplication::setActiveWindow(&aWindow);
			QT_WARNING_POP
		}
	}

	struct written
	{
		std::string Path;
		std::string Thread;
		QString     Words;
	};

	struct course
	{
		app::detail::github_public_path_fixture Fixture;
		QString                                 Open;
		std::string                             Name;
		/// The replies, in the order the view lists them (file, then line).
		std::vector<written> Replies;
		/// Who raised each, and the comment each answers, as the read says.
		std::vector<std::string> RaisedBy;
		std::vector<std::string> AnsweredBy;
	};

	[[nodiscard]] auto reply_in_roster(const qt::workbench_window& aWindow, const std::string& aThread) -> const core::draft_roster_entry*
	{
		const auto& entries = aWindow.draft_roster().Entries;
		const auto  found   = std::ranges::find_if(entries, [&](const core::draft_roster_entry& aEntry) { return aEntry.ReplyToThread == std::optional{ aThread }; });
		return found == entries.end() ? nullptr : &*found;
	}

	void press_tab(QWidget& aWindow)
	{
		auto* const from = QApplication::focusWidget();
		expect(from != nullptr, "something holds the keyboard");
		QKeyEvent tab{ QEvent::KeyPress, Qt::Key_Tab, Qt::NoModifier };
		QApplication::sendEvent(from, &tab);
		QApplication::processEvents();
		static_cast<void>(aWindow);
	}

	void run(const course& aCourse, const QString& aRoot)
	{
		QTemporaryDir temporary{ QDir::tempPath() + QStringLiteral("/bpr-replies-view-XXXXXX") };
		const auto    dataRoot = e2e::private_data_root(temporary);
		expect(dataRoot.has_value(), "private composed course root");
		auto options                = app::detail::github_public_path_fixture_options{ };
		options.ApplicationDataRoot = dataRoot;
		options.RepeatReadSessions  = true;
		std::unique_ptr<app::github_application> application;
		bool                                     terminal = false;
		auto                                     startup  = access::start(aCourse.Fixture, options, [&](auto aResult) {
			terminal = true;
			if (aResult) {
				application = std::move(*aResult);
			}
		});
		wait_for_state([&] { return terminal && startup->is_quiescent(); }, aCourse.Name + ": composition starts");
		expect(application != nullptr, aCourse.Name + ": startup succeeds");
		application->show();
		auto& window = application->window();
		window.resize(1440, 900);
		make_active(window);
		window.github_connect_action()->trigger();
		wait_for_state([&] { return window.github_open_action()->isEnabled(); }, aCourse.Name + ": fixture account connects");
		window.home_open_bar()->setText(aCourse.Open);
		window.home_open_action()->trigger();
		wait_for_state([&] { return window.overview_page()->projection().has_value(); }, aCourse.Name + ": the pull request opens");
		auto* const page   = window.overview_page();
		auto* const cards  = window.conversation_panel()->cards();
		const auto  before = access::review_mutation_evidence(*application);
		// The Overview before any reply is drafted, for the owner's look.
		const auto drawOverview = [&](const QString& aWhen) {
			if (!aRoot.isEmpty()) {
				expect(QDir{ }.mkpath(aRoot), "render directory");
				expect(window.grab().save(QStringLiteral("%1/%2-overview-%3.png").arg(aRoot, QString::fromStdString(aCourse.Name), aWhen)), "rendered");
			}
		};
		expect(!page->replies_button()->isVisible(), aCourse.Name + ": no replies are offered before one is drafted");
		drawOverview(QStringLiteral("before"));

		// ---- Replies written where they are written: in each conversation ----
		for (const auto& reply : aCourse.Replies) {
			wait_for_state([&] { return access::reveal_fixture_file(*application, reply.Path) == app::detail::fixture_file_reveal_result::shown; }, aCourse.Name + ": " + reply.Path + " is shown");
			window.choose_modality(qt::review_modality::review);
			const auto identity = "review-thread:" + reply.Thread;
			wait_for_state(
				[&] {
					if (cards->open_thread_id() != identity) {
						cards->open_thread(identity);
						return false;
					}
					auto* const open  = cards->open_card();
					auto* const field = open != nullptr ? open->findChild<QAbstractButton*>(QStringLiteral("threadReplyField")) : nullptr;
					if (cards->reply_editor() == nullptr && field != nullptr && field->isEnabled()) {
						field->click();
					}
					return cards->reply_editor() != nullptr;
				},
				aCourse.Name + ": a reply is begun in " + reply.Thread);
			// Written once the drawer holds the reply's draft; the composer is
			// cleared while the draft is being made, so the words go in again.
			wait_for_state(
				[&] {
					auto* const editor = cards->reply_editor();
					if (editor != nullptr && editor->toPlainText() != reply.Words) {
						editor->setPlainText(reply.Words);
					}
					const auto* const listed = reply_in_roster(window, reply.Thread);
					return listed != nullptr && listed->Body == reply.Words.toStdString();
				},
				aCourse.Name + ": the reply in " + reply.Thread + " is saved");
			cards->close_thread();
		}

		// ---- The Overview offers them; one press opens the sheet ------------
		window.choose_modality(qt::review_modality::overview);
		auto* const offer = page->replies_button();
		const auto  count = aCourse.Replies.size();
		wait_for_state([&] { return offer->isVisible() && offer->text() == QStringLiteral("%1 replies").arg(count); }, aCourse.Name + ": the Overview offers the replies");
		expect(!window.replies_open(), aCourse.Name + ": the sheet is closed until asked");
		drawOverview(QStringLiteral("after"));
		static_cast<QPushButton*>(offer)->click();
		wait_for_state([&] { return window.replies_open(); }, aCourse.Name + ": the press opens the replies");
		auto* const sheet = window.replies_view_sheet();
		const auto& view  = window.replies_shown();
		expect(view.Entries.size() == count && view.ToSend == count && view.HeldBack == 0U, aCourse.Name + ": every unsent reply is listed, all to be sent");
		for (std::size_t index = 0U; index < count; ++index) {
			const auto& entry = view.Entries[index];
			const auto& reply = aCourse.Replies[index];
			expect(entry.Thread == reply.Thread && entry.Body == reply.Words.toStdString(), aCourse.Name + ": listed in file and line order: " + entry.Thread);
			expect(entry.ThreadRead && entry.Path == reply.Path && entry.RaisedBy == aCourse.RaisedBy[index] && entry.AnsweredAuthor == aCourse.AnsweredBy[index] && !entry.AnsweredBody.empty(),
				   aCourse.Name + ": who raised " + entry.Thread + " and the comment it answers");
			expect(!entry.Code.empty() && entry.Code.back().Commented && entry.Line == std::optional{ entry.Code.back().Number }, aCourse.Name + ": the code " + entry.Thread + " is on");
			auto* const card = sheet->card_for(entry.Id);
			expect(card != nullptr && card->isVisible(), aCourse.Name + ": its card is on the sheet");
			const auto* const raised   = card->findChild<QLabel*>(QStringLiteral("repliesSheetRaisedBy"));
			const auto* const answered = card->findChild<QLabel*>(QStringLiteral("repliesSheetAnswered"));
			const auto* const code     = sheet->code_for(entry.Id);
			expect(raised != nullptr && raised->text() == QString::fromStdString(entry.RaisedBy) && answered != nullptr && answered->isVisible() && code != nullptr && code->isVisible()
					   && card->isAncestorOf(code),
				   aCourse.Name + ": the card shows who raised it, the comment answered and the code it is on");
			expect(code->accessibleDescription().contains(QStringLiteral("Line %1:").arg(*entry.Line)),
				   aCourse.Name + ": the excerpt holds the commented line: " + code->accessibleDescription().toStdString());
			expect(sheet->editor_for(entry.Id)->toPlainText() == reply.Words, aCourse.Name + ": its draft beneath, in an editor");
			// The code is coloured by the application's own highlighter (the
			// panes' classifier, asked by the file's path), not left plain.
			const auto draft = entry.Id;
			wait_for_state([&] { return sheet->coloured_code_tokens_for(draft) > 0U; }, aCourse.Name + ": the code of " + reply.Thread + " wears its syntax colours");
		}
		// The sheet ends where its replies end, or where the window does, and
		// a sheet that shows them all has nothing to scroll to.
		const auto* const scroll = sheet->findChild<QScrollArea*>(QStringLiteral("repliesSheetScroll"));
		expect(scroll != nullptr, aCourse.Name + ": the replies scroll");
		wait_for_state(
			[&] {
				const auto most  = window.centralWidget()->height() - 24;
				const auto whole = sheet->fitting_height(sheet->width());
				return sheet->height() == std::min(whole, most) && (whole > most || scroll->verticalScrollBar()->maximum() == 0);
			},
			aCourse.Name + ": the sheet is as long as its replies");
		// Nothing on a card asks for more room than the sheet gives it.
		for (std::size_t index = 0U; index < count; ++index) {
			const auto* const card = sheet->card_for(view.Entries[index].Id);
			for (const auto* const part : card->findChildren<QWidget*>()) {
				expect(!part->isVisibleTo(card) || part->mapTo(card, QPoint{ part->width(), 0 }).x() <= card->width(),
					   aCourse.Name + ": " + part->objectName().toStdString() + " stays inside its card");
			}
		}
		expect(scroll->horizontalScrollBar()->maximum() == 0, aCourse.Name + ": the sheet has nothing to pan to sideways");
		expect(sheet->summary() == QStringLiteral("%1 draft replies on #%2: %1 will be sent.").arg(count).arg(window.overview_page()->projection()->Number.value()),
			   aCourse.Name + ": the head says what will be sent: " + sheet->summary().toStdString());
		// Light and dark: the replies' words stay readable as the theme changes.
		if (!aRoot.isEmpty()) {
			expect(QDir{ }.mkpath(aRoot), "render directory");
		}
		for (const auto& [mode, name] : { std::pair{ core::appearance_mode::light, QStringLiteral("light") }, std::pair{ core::appearance_mode::dark, QStringLiteral("dark") } }) {
			window.appearance_settings()->choose_mode(mode);
			for (auto turn = 0; turn < 6; ++turn) {
				QApplication::processEvents();
			}
			const auto& ink   = sheet->editor_for(view.Entries[0].Id)->palette();
			const auto  apart = std::abs(ink.color(QPalette::Text).lightness() - ink.color(QPalette::Base).lightness());
			expect(apart > 100, aCourse.Name + ": the reply's words stand out from their field in " + name.toStdString());
			// The excerpts keep their colours when the theme changes.
			for (const auto& entry : view.Entries) {
				expect(sheet->coloured_code_tokens_for(entry.Id) > 0U, aCourse.Name + ": the code of " + entry.Thread + " is coloured in " + name.toStdString());
			}
			if (!aRoot.isEmpty()) {
				expect(window.grab().save(QStringLiteral("%1/%2-sheet-%3.png").arg(aRoot, QString::fromStdString(aCourse.Name), name)), "rendered");
			}
		}
		window.appearance_settings()->choose_mode(core::appearance_mode::light);

		// ---- The keyboard walks the replies in order --------------------------
		make_active(window);
		sheet->focus_first();
		const auto first  = view.Entries[0].Id;
		const auto second = view.Entries[1].Id;
		wait_for_state([&] { return QApplication::focusWidget() == sheet->editor_for(first); }, aCourse.Name + ": the keyboard starts on the first reply's words");
		// Every control, where the platform walks every control; where it walks
		// only text (macOS without full keyboard access), the replies' words.
		const auto everyControl = QGuiApplication::styleHints()->tabFocusBehavior() == Qt::TabFocusAllControls;
		if (everyControl) {
			press_tab(window);
			expect(QApplication::focusWidget() == sheet->hold_button_for(first), aCourse.Name + ": Tab goes to its Hold back");
			press_tab(window);
			expect(QApplication::focusWidget() == sheet->discard_button_for(first), aCourse.Name + ": then its Discard");
		}
		press_tab(window);
		expect(QApplication::focusWidget() == sheet->editor_for(second),
			   aCourse.Name + ": then the next reply's words, not " + (QApplication::focusWidget() != nullptr ? QApplication::focusWidget()->objectName().toStdString() : std::string{ "nothing" }));

		// ---- Edited where it stands: saved when the keyboard leaves -----------
		const auto rewritten = aCourse.Replies[1].Words + QStringLiteral(" Edited in the replies view.");
		sheet->editor_for(second)->setPlainText(rewritten);
		for (auto step = 0; step < (everyControl ? 3 : 1); ++step) {
			press_tab(window);
		}
		expect(QApplication::focusWidget() == sheet->editor_for(view.Entries[2].Id), aCourse.Name + ": the keyboard has left the edited reply");
		wait_for_state([&] { const auto* const listed = reply_in_roster(window, aCourse.Replies[1].Thread); return listed != nullptr && listed->Body == rewritten.toStdString(); },
					   aCourse.Name + ": the edit is saved to the draft itself");
		wait_for_state([&] { return window.replies_shown().Entries[1].Body == rewritten.toStdString(); }, aCourse.Name + ": the view shows the saved words");
		expect(sheet->editor_for(second)->toPlainText() == rewritten, aCourse.Name + ": the editor keeps them");

		// ---- Hold back, kept with the draft; and let go -----------------------
		sheet->hold_button_for(first)->click();
		wait_for_state([&] { const auto* const listed = reply_in_roster(window, aCourse.Replies[0].Thread); return listed != nullptr && listed->HeldBack; }, aCourse.Name + ": held back is kept with the draft");
		wait_for_state([&] { return window.replies_shown().HeldBack == 1U && window.replies_shown().ToSend == count - 1U; }, aCourse.Name + ": the view counts it held back");
		expect(sheet->hold_button_for(first)->text() == QStringLiteral("Send with the rest") && sheet->card_for(first)->findChild<QLabel*>(QStringLiteral("repliesSheetHeldBack"))->isVisible(),
			   aCourse.Name + ": the card says it is held back and offers to send it");
		expect(sheet->summary().endsWith(QStringLiteral("%1 will be sent, 1 held back.").arg(count - 1U)), aCourse.Name + ": the head says so: " + sheet->summary().toStdString());
		if (!aRoot.isEmpty()) {
			expect(window.grab().save(QStringLiteral("%1/%2-sheet-held-back-light.png").arg(aRoot, QString::fromStdString(aCourse.Name))), "rendered");
		}
		sheet->hold_button_for(first)->click();
		wait_for_state([&] { const auto* const listed = reply_in_roster(window, aCourse.Replies[0].Thread); return listed != nullptr && !listed->HeldBack; }, aCourse.Name + ": Send with the rest lets it go");
		sheet->hold_button_for(first)->click();
		wait_for_state([&] { return window.replies_shown().HeldBack == 1U; }, aCourse.Name + ": held back again");

		// ---- Discard, asked once ----------------------------------------------
		const auto last      = view.Entries.back().Id;
		const auto lastTopic = aCourse.Replies.back().Thread;
		sheet->discard_button_for(last)->click();
		auto* const question = window.findChild<QDialog*>(QStringLiteral("repliesDiscardConfirmation"));
		expect(question != nullptr && question->isVisible(), aCourse.Name + ": Discard asks once");
		question->accept();
		wait_for_state([&] { return reply_in_roster(window, lastTopic) == nullptr; }, aCourse.Name + ": the discarded reply leaves the drafts");
		wait_for_state([&] { return window.replies_shown().Entries.size() == count - 1U && sheet->card_for(last) == nullptr; }, aCourse.Name + ": and the sheet");

		// ---- Escape closes, keeping everything; nothing was sent --------------
		sheet->editor_for(first)->setFocus();
		QKeyEvent escape{ QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier };
		QApplication::sendEvent(sheet->editor_for(first), &escape);
		wait_for_state([&] { return !window.replies_open(); }, aCourse.Name + ": Escape closes the sheet");
		const auto after = access::review_mutation_evidence(*application);
		expect(after.Replies == before.Replies && after.Submissions == before.Submissions && after.NativePosts == before.NativePosts && after.FilePosts == before.FilePosts
				   && after.Resolutions == before.Resolutions,
			   aCourse.Name + ": nothing reached GitHub");
		expect(page->replies_button()->text() == QStringLiteral("%1 replies").arg(count - 1U), aCourse.Name + ": the Overview counts what is left");
		const auto* const kept = reply_in_roster(window, aCourse.Replies[0].Thread);
		expect(kept != nullptr && kept->HeldBack, aCourse.Name + ": the held-back reply is still a draft, held back");

		application->begin_shutdown();
		application.reset();
	}
} // namespace

int main(int aArgc, char** aArgv)
try {
	QApplication qtApplication{ aArgc, aArgv };
	const auto   root = qEnvironmentVariable("BPR_REPLIES_VIEW_RENDER_ROOT");
	// A pull request I authored: fixture-author's conversations #418.
	run(course{
			.Fixture    = app::detail::github_public_path_fixture::conversations_v1,
			.Open       = QStringLiteral("bpr-fixtures/conversations#418"),
			.Name       = "authored",
			.Replies    = { { .Path = "src/adapters/qt/include/bpr/qt/conversation_cards_view.hpp", .Thread = "PRRT_cv_h78", .Words = QStringLiteral("Good point. The early return covers it now.") },
							{ .Path = "src/adapters/qt/src/conversation_cards_view.cpp", .Thread = "PRRT_cv_t656", .Words = QStringLiteral("Kept as is: the lane is serial.") },
							{ .Path = "src/adapters/qt/src/github_thread_map.cpp", .Thread = "PRRT_cv_g469", .Words = QStringLiteral("I'd rather leave the map alone in this change.") } },
			.RaisedBy   = { "jiayin", "tbutler", "reviewer-four" },
			.AnsweredBy = { "jiayin", "tbutler", "reviewer-four" },
		},
		root);
	// A pull request I review: jiayin on fixture-author's #21.
	run(course{
			.Fixture    = app::detail::github_public_path_fixture::returning_review_v1,
			.Open       = QStringLiteral("bpr-fixtures/nested-folders#21"),
			.Name       = "reviewing",
			.Replies    = { { .Path = "src/engine/renderer.cpp", .Thread = "PRRT_cc_2", .Words = QStringLiteral("Agreed with tbutler: the clear has to come first.") },
							{ .Path = "src/main.cpp", .Thread = "PRRT_cc_3", .Words = QStringLiteral("Still the case after the last push.") },
							{ .Path = "src/ui/widgets/slider.cpp", .Thread = "PRRT_cc_7", .Words = QStringLiteral("Same question here.") } },
			.RaisedBy   = { "jiayin", "tbutler", "tbutler" },
			.AnsweredBy = { "tbutler", "tbutler", "tbutler" },
		},
		root);
	std::cout << "REPLIES_VIEW_PUBLIC_PATH_OK\n";
	return EXIT_SUCCESS;
} catch (...) {
	return bpr::tests::failing_exit();
}
