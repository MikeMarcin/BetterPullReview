/// \file
/// \brief The owner: "Draft comment on a report barely puts the draft on
/// screen in the comments drawer". Through the window, with the fixture
/// agent (no real agent, no network, no cost): Review this pull request is
/// answered with a report; its first finding's Draft comment makes a draft
/// behind the report and writes it in the Comments drawer beside the report.
/// The whole composer, its editor and its controls, is in the drawer's view.
///
/// The owner, on the look that followed: "How come when I clicked goto draft
/// it didnt switch to the comments tab? Then goto draft went to the comment
/// but didn't select it, it was still collapsed so it was hard to even tell
/// it was the draft." Go to draft, pressed with the draft closed and the
/// right tray on the Agent tab, from the draft's own line, from another line
/// of its file and from another file: each time the file's tab comes in
/// front, the tray turns to Comments, and the draft is open in its composer,
/// whole in the drawer, holding the keyboard. Nothing is published.
///
/// The owner, on the look after that: "When I click draft comment it sends me
/// to go to draft with this button text selected and then I cant actually
/// click go to draft properly until I deselect it and then click it again."
/// Draft comment and every Go to draft here are one click of the pointer on
/// the report's own link, through the window system: after Draft comment
/// nothing on the page is selected, and the one click on Go to draft goes.
/// The owner again: "It's worse than that actually, clicking on it does
/// nothing, you had to click away first before you were allowed to click."
/// No click is made anywhere else between the two. Then the keyboard: Return
/// on another finding's Draft comment hands the keyboard to its Go to draft,
/// which wears the focus ring and is not selected, and Return goes.
///
/// A finding kept as a Local comment arrives the same way. Go to comment went
/// to the finding's lines only: the right tray stayed where it was and the
/// Local comment was left a closed note. Keep local on the report's README
/// finding, then one click on Go to comment with the tray on the Agent tab,
/// from another file and from the comment's own: the file's tab comes in
/// front, the tray turns to Comments, and the Local comment's card is open,
/// whole in the drawer, holding the keyboard.
///
/// The report narrowed by its side chat. Ask follow-up opened the finding's
/// chat beside the report, and the keep row's sentence ("at renderer.cpp:12-13.
/// Nothing is published") stood a letter to a line beside its three chips.
/// The chat now opens in the Comments drawer beside the report, which keeps
/// its width; at that width, and at each narrower window, no row is wider
/// than the page and every row's sentence breaks only between words.
///
/// The owner: "Goto draft from a review comment does not always scroll the
/// comments drawer to that draft comment". Go to draft from every place it
/// can be pressed in, on drafts near the top and far down the inline-drawer
/// fixture's long file and on a range: the draft's file shown or another,
/// the Comments drawer open or closed, the tray on Comments or the Agent
/// tab, the draft closed or open and scrolled away, the code scrolled away,
/// Only new or Hide resolved on, from Discuss, from the report, pressed
/// twice while the first still settles, straight after Comment on another
/// line or Draft comment on another finding, and in a smaller window. Each
/// time the draft is open in its composer, whole in the drawer's view. It
/// was not after Comment or Draft comment: the composer opened and closed at
/// once, the window still judging it against the line it was last opened on.
///
///     report_draft_reveal_public_path
#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../support/window_system_keys.hpp"
#include "../support/window_system_mouse.hpp"
#include "bpr/qt/agent_report_view.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/ask_menu.hpp"
#include "bpr/qt/conversation_cards_view.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/item_side_chat.hpp"
#include "bpr/qt/report_chats_drawer.hpp"
#include "bpr/qt/review_draft_editor.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"
#include "public_path_poll.hpp"
#include "report_page_rows.hpp"

#include <QAbstractButton>
#include <QAbstractScrollArea>
#include <QAction>
#include <QApplication>
#include <QElapsedTimer>
#include <QEvent>
#include <QLineEdit>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStatusBar>
#include <QStringList>
#include <QTabBar>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextEdit>
#include <QToolButton>
#include <QWheelEvent>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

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

	/// Runs the event loop for `aMilliseconds`, as a person waits for the
	/// window to settle.
	void settle(const int aMilliseconds)
	{
		auto clock = QElapsedTimer{ };
		clock.start();
		while (clock.elapsed() < aMilliseconds) {
			QApplication::processEvents(QEventLoop::AllEvents, 20);
		}
	}

	/// With `BPR_REPORT_DRAFT_REVEAL_RENDER_ROOT` set, the window is saved
	/// there as a PNG.
	void render(QWidget& aWidget, const QString& aName)
	{
		const auto root = qEnvironmentVariable("BPR_REPORT_DRAFT_REVEAL_RENDER_ROOT");
		if (root.isEmpty()) {
			return;
		}
		QApplication::processEvents();
		static_cast<void>(aWidget.grab().save(root + QLatin1Char('/') + aName + QStringLiteral(".png")));
	}

	/// The middle of the report's first link whose words are `aWords`, on
	/// the page's viewport; none when the page has no such link.
	[[nodiscard]] auto link_point(QTextEdit& aPage, const QString& aWords) -> std::optional<QPoint>
	{
		for (auto block = aPage.document()->begin(); block.isValid(); block = block.next()) {
			for (auto fragment = block.begin(); !fragment.atEnd(); ++fragment) {
				const auto part = fragment.fragment();
				// A chip's words are kept on one line with no-break spaces.
				if (part.charFormat().anchorHref().isEmpty() || part.text().replace(QChar::Nbsp, QLatin1Char{ ' ' }) != aWords) {
					continue;
				}
				auto cursor = QTextCursor{ aPage.document() };
				cursor.setPosition(part.position());
				const auto first = aPage.cursorRect(cursor);
				cursor.setPosition(part.position() + part.length());
				return QPoint{ (first.left() + aPage.cursorRect(cursor).left()) / 2, first.center().y() };
			}
		}
		return std::nullopt;
	}

	/// One click of the pointer on the report's link `aWords`, as a hand
	/// makes it: the link is brought into the pane, then pressed and released
	/// where it is drawn, through the window system.
	void click_link(qt::agent_report_view& aReport, const QString& aWords, const std::string& aFrom)
	{
		auto* const page = aReport.dressed_view();
		auto        at   = link_point(*page, aWords);
		expect(at.has_value(), aFrom + ": the report offers " + aWords.toStdString());
		if (auto* const pane = aReport.findChild<QScrollArea*>(QStringLiteral("agentReportScroll")); pane != nullptr && pane->widget() != nullptr) {
			const auto in = page->viewport()->mapTo(pane->widget(), *at);
			pane->ensureVisible(in.x(), in.y(), 0, 80);
			QApplication::processEvents();
			at = link_point(*page, aWords);
		}
		expect(at.has_value() && page->viewport()->visibleRegion().contains(*at), aFrom + ": " + aWords.toStdString() + " is in the pane");
		tests::window_system_clicks(*page->viewport(), QPointF{ *at }, 1);
	}

	/// Where the open card stands in the drawer, in words.
	[[nodiscard]] auto said(const qt::conversation_cards_view& aCards) -> std::string
	{
		const auto* const open = aCards.open_card();
		if (open == nullptr) {
			return "no card open";
		}
		auto line = std::string{ };
		for (const auto& card : aCards.cards()) {
			if (card.Id == aCards.open_identity()) {
				line = card.Placed ? ", its line at " + std::to_string(card.TargetY) : ", its line not placed";
			}
		}
		return "card top " + std::to_string(open->geometry().top()) + ", foot " + std::to_string(open->geometry().bottom() + 1) + " of a " + std::to_string(aCards.viewport()->height()) + " px drawer" + line + ", the notes' own scroll " + std::to_string(aCards.overflow());
	}

	/// What the window shows outside the report, as a reader sees it: the
	/// tray's tab, and every visible scrolled area by its path of object
	/// names with where it is scrolled to.
	[[nodiscard]] auto outside_report(qt::workbench_window& aWindow, qt::agent_report_view& aReport) -> std::vector<std::string>
	{
		auto seen = std::vector<std::string>{ };
		seen.push_back("tray on " + aWindow.tray_tabs()->tabText(aWindow.tray_tabs()->currentIndex()).toStdString());
		for (auto* const area : aWindow.findChildren<QAbstractScrollArea*>()) {
			if (!area->isVisible() || aReport.isAncestorOf(area)) {
				continue;
			}
			auto parts = QStringList{ };
			for (const QWidget* each = area; each != nullptr && each != &aWindow; each = each->parentWidget()) {
				parts.prepend(each->objectName().isEmpty() ? QString::fromLatin1(each->metaObject()->className()) : each->objectName());
			}
			seen.push_back(QStringLiteral("%1 at %2").arg(parts.join(QLatin1Char{ '/' })).arg(area->verticalScrollBar()->value()).toStdString());
		}
		std::ranges::sort(seen);
		return seen;
	}

	/// [[BPR-2475]]. Counts the times a shown widget is hidden, however
	/// briefly: a hide and a show inside one event are never sampled, yet
	/// the widget is laid out again and loses what it scrolled to.
	class hide_watch final : public QObject
	{
	public:
		explicit hide_watch(QWidget& aWatched)
			: Watched{ &aWatched }
		{
			aWatched.installEventFilter(this);
		}

		~hide_watch() override
		{
			if (Watched) {
				Watched->removeEventFilter(this);
			}
		}

		hide_watch(const hide_watch&)                    = delete;
		auto operator=(const hide_watch&) -> hide_watch& = delete;
		hide_watch(hide_watch&&)                         = delete;
		auto operator=(hide_watch&&) -> hide_watch&      = delete;

		[[nodiscard]] auto hidden() const noexcept -> int { return Hidden; }

	protected:
		auto eventFilter(QObject* aObject, QEvent* aEvent) -> bool override
		{
			if (aObject == Watched && aEvent->type() == QEvent::Hide) {
				++Hidden;
			}
			return QObject::eventFilter(aObject, aEvent);
		}

	private:
		QPointer<QWidget> Watched;
		int               Hidden = 0;
	};

	/// [[BPR-2475]]. Runs `aDraft`, a Draft comment pressed on the report,
	/// until `aDone` and a moment after, and says what showed outside the
	/// report at any moment that was not there before, or went; empty when
	/// nothing.
	template <typename Draft, typename Done>
	[[nodiscard]] auto outside_report_while(qt::workbench_window& aWindow, qt::agent_report_view& aReport, const std::string& aWhen, Draft aDraft, Done aDone) -> std::string
	{
		settle(500);
		const auto still   = outside_report(aWindow, aReport);
		auto       changed = std::vector<std::string>{ };
		// The finding's chat open beside the report is never hidden, not
		// even inside one event.
		auto* const chat  = aWindow.item_side_chat();
		const auto  shown = chat->isVisible();
		const auto  watch = hide_watch{ *chat };
		const auto  look  = [&] {
			const auto now  = outside_report(aWindow, aReport);
			const auto note = [&changed](const std::string& aWhat) {
				if (std::ranges::find(changed, aWhat) == changed.end()) {
					changed.push_back(aWhat);
				}
			};
			for (const auto& each : now) {
				if (std::ranges::find(still, each) == still.end()) {
					note("shown: " + each);
				}
			}
			for (const auto& each : still) {
				if (std::ranges::find(now, each) == now.end()) {
					note("gone: " + each);
				}
			}
		};
		aDraft();
		wait([&] {
			look();
			return aDone();
		},
			 aWhen + ": Draft comment is answered");
		auto clock = QElapsedTimer{ };
		clock.start();
		while (clock.elapsed() < 1'500) {
			QApplication::processEvents(QEventLoop::AllEvents, 5);
			look();
		}
		if (shown && watch.hidden() != 0) {
			changed.push_back("the finding's chat hidden " + std::to_string(watch.hidden()) + " times");
		}
		auto before = std::string{ };
		for (const auto& each : still) {
			before += "\n    " + each;
		}
		auto during = std::string{ };
		for (const auto& each : changed) {
			during += "\n    " + each;
		}
		std::cout << "report-draft-reveal: " << aWhen << ", beside the report before Draft comment:" << before << "\nreport-draft-reveal: " << aWhen << ", what changed beside it while it drafted:" << (during.empty() ? std::string{ " nothing" } : during) << '\n';
		return during;
	}

	/// The tray's current tab starts with `aWords`.
	[[nodiscard]] auto tray_on(qt::workbench_window& aWindow, const QString& aWords) -> bool
	{
		return aWindow.tray_tabs()->tabText(aWindow.tray_tabs()->currentIndex()).startsWith(aWords);
	}

	/// The reader's own scroll: `aSteps` wheel turns over the drawer, each
	/// `aPixels` down (negative up), as a trackpad sends them.
	void wheel_drawer(qt::conversation_cards_view& aCards, const int aPixels, const int aSteps)
	{
		const auto centre = QPointF{ aCards.viewport()->rect().center() };
		for (auto step = 0; step < aSteps; ++step) {
			auto wheel = QWheelEvent{ centre, aCards.viewport()->mapToGlobal(centre), QPoint{ 0, -aPixels }, QPoint{ 0, -aPixels * 2 }, Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false };
			QApplication::sendEvent(aCards.viewport(), &wheel);
			QApplication::processEvents();
		}
	}

	/// A draft written on `aPath` at head line `aLine` (one-based) through
	/// the window's Comment, with `aBody`, then left a closed note.
	[[nodiscard]] auto write_draft(qt::workbench_window& aWindow, const QString& aPath, const std::uint32_t aLine, const QString& aBody) -> core::review_draft_id
	{
		auto* const cards = aWindow.conversation_panel()->cards();
		if (cards->writing_draft()) {
			cards->open_card()->findChild<QAbstractButton*>(QStringLiteral("threadClose"))->click();
		}
		wait([&] { return aWindow.go_to_file_line(aPath, aLine, false) && aWindow.active_document_path() == aPath && !aWindow.report_shown(); }, "line " + std::to_string(aLine) + " of " + aPath.toStdString() + " is gone to");
		wait([&] {
			const auto selection = aWindow.comparison_surface()->selection();
			return aWindow.comparison_surface()->current_result() != nullptr && selection.has_value() && selection->PreferredLine.Line == aLine - 1U && aWindow.comment_action()->isEnabled();
		},
			 "Comment is offered on line " + std::to_string(aLine) + " of " + aPath.toStdString());
		aWindow.comment_action()->trigger();
		auto* const editor = aWindow.review_editor();
		wait([&] { return cards->writing_draft() && !editor->body_editor()->isReadOnly(); }, "the drawer opens a new comment on line " + std::to_string(aLine));
		editor->body_editor()->setPlainText(aBody);
		wait([&] { return editor->shown_draft() && editor->shown_draft()->Body == aBody.toStdString() && std::ranges::any_of(aWindow.draft_roster().Entries, [&](const core::draft_roster_entry& aEntry) { return aEntry.Id == editor->shown_draft()->Id; }); },
			 "the comment on line " + std::to_string(aLine) + " is kept and listed");
		const auto id = editor->shown_draft()->Id;
		cards->open_card()->findChild<QAbstractButton*>(QStringLiteral("threadClose"))->click();
		wait([&] { return !cards->writing_draft(); }, "the draft on line " + std::to_string(aLine) + " is left a closed note");
		return id;
	}

	/// Go to draft from every place the matrix names; each case must end
	/// with the whole draft open in the drawer's view.
	void go_to_draft_everywhere(qt::workbench_window& aWindow, qt::agent_report_view& aReport, QPushButton& aReportRow, const core::review_draft_id aFirst)
	{
		auto* const cards     = aWindow.conversation_panel()->cards();
		const auto  longPath  = QStringLiteral("src/ui/conversation_cards_view.cpp");
		const auto  otherPath = QStringLiteral("src/ui/widgets/button.cpp");
		// A tall draft: its card is taller than a line's room.
		const auto body   = QStringLiteral("question: Does this reset hold when the request is cancelled?\n\nIt is read twice below,\nonce before the lock\nand once after it.\n\nA test with a cancelled request would say.");
		const auto far    = write_draft(aWindow, longPath, 1'140U, body);
		const auto near   = write_draft(aWindow, longPath, 610U, body);
		const auto lineOf = [&aWindow](const core::review_draft_id aDraft) {
			const auto found = std::ranges::find(aWindow.draft_roster().Entries, aDraft, &core::draft_roster_entry::Id);
			return found != aWindow.draft_roster().Entries.end() ? found->Line + 1U : 0U;
		};
		auto       failures = std::string{ };
		const auto close    = [&] {
			if (cards->open_card() != nullptr && cards->writing_draft()) {
				cards->open_card()->findChild<QAbstractButton*>(QStringLiteral("threadClose"))->click();
				QApplication::processEvents();
			}
		};
		const auto show = [&](const QString& aPath, const std::uint32_t aLine) {
			close();
			wait([&] { return aWindow.go_to_file_line(aPath, aLine, false) && aWindow.active_document_path() == aPath && !aWindow.report_shown(); }, aPath.toStdString() + " is shown");
			wait([&] { return aWindow.comparison_surface()->current_result() != nullptr && !aWindow.comparison_surface()->geometry_pending(); }, aPath.toStdString() + "'s comparison is in");
			settle(600);
			close();
		};
		const auto comments = [&] {
			if (aWindow.conversations_drawer()->state() != core::workbench_drawer_state::expanded) {
				aWindow.conversations_drawer_toggle_action()->trigger();
			}
			if (!tray_on(aWindow, QStringLiteral("Comments"))) {
				for (auto index = 0; index < aWindow.tray_tabs()->count(); ++index) {
					if (aWindow.tray_tabs()->tabText(index).startsWith(QStringLiteral("Comments"))) {
						aWindow.tray_tabs()->setCurrentIndex(index);
					}
				}
			}
			settle(300);
		};
		const auto judge = [&](const std::string& aCase, const core::review_draft_id aDraft, const QString& aPath) {
			static_cast<void>(e2e::wait_until_plain([&] { return cards->writing_draft() && aWindow.active_document_path() == aPath && !aWindow.report_shown(); }, std::chrono::seconds{ 10 }));
			settle(2'500);
			const auto* const open  = cards->open_card();
			const auto        shown = aWindow.review_editor()->shown_draft();
			const auto        whole = open != nullptr && cards->isVisible() && open->isVisible() && open->geometry().top() >= 0 && open->geometry().bottom() < cards->viewport()->height();
			const auto        right = cards->writing_draft() && shown.has_value() && shown->Id == aDraft && aWindow.active_document_path() == aPath && tray_on(aWindow, QStringLiteral("Comments"));
			std::cout << "report-draft-reveal: go to draft, " << aCase << " (line " << lineOf(aDraft) << "): " << (right ? "the draft is open, " : "the draft is not open, ") << (cards->isVisible() ? "" : "the drawer is hidden, ") << said(*cards) << (whole && right ? "" : "  <-- not whole in view; the status says: " + aWindow.statusBar()->currentMessage().toStdString()) << '\n';
			render(aWindow, QStringLiteral("go-to-draft-%1").arg(QString::fromStdString(aCase).replace(QLatin1Char{ ' ' }, QLatin1Char{ '-' }).replace(QLatin1Char{ ',' }, QString{ })));
			if (!whole || !right) {
				const auto selection = aWindow.comparison_surface()->selection();
				std::cout << "report-draft-reveal:   selected line " << (selection ? std::to_string(selection->PreferredLine.Line + 1U) : std::string{ "none" }) << ", the editor shows "
						  << (shown ? "draft " + std::to_string(shown->Id.value()) + " on line " + std::to_string(shown->Anchor.Line + 1U) + " \"" + shown->Body.substr(0, 20) + "\"" : std::string{ "nothing" }) << ", wanted draft " << aDraft.value() << '\n';
				failures += "\n  " + aCase + ": " + (right ? "" : "not the draft open in Comments; ") + said(*cards);
			}
		};
		const auto go = [&](const core::review_draft_id aDraft) { expect(aWindow.open_roster_draft(aDraft), "Go to draft names a listed draft"); };

		// Its own file, the code at the file's top, the draft far down.
		show(longPath, 1U);
		comments();
		go(far);
		judge("its own file, far down", far, longPath);
		// Its own file, the draft near the code's place.
		show(longPath, 600U);
		comments();
		go(near);
		judge("its own file, near", near, longPath);
		// Another file shown.
		show(otherPath, 1U);
		comments();
		go(far);
		judge("from another file, far down", far, longPath);
		show(otherPath, 1U);
		comments();
		go(near);
		judge("from another file, near", near, longPath);
		// The Comments drawer closed.
		show(longPath, 1U);
		comments();
		aWindow.conversations_drawer_toggle_action()->trigger();
		wait([&] { return aWindow.conversations_drawer()->state() != core::workbench_drawer_state::expanded; }, "the Comments drawer closes");
		settle(300);
		go(far);
		judge("the drawer closed, its own file", far, longPath);
		show(otherPath, 1U);
		comments();
		aWindow.conversations_drawer_toggle_action()->trigger();
		settle(300);
		go(far);
		judge("the drawer closed, from another file", far, longPath);
		// The tray on the Agent tab.
		show(longPath, 1U);
		aWindow.open_agent_question();
		wait([&] { return tray_on(aWindow, QStringLiteral("Agent")); }, "the tray shows the Agent tab");
		go(far);
		judge("the tray on Agent, its own file", far, longPath);
		show(otherPath, 1U);
		aWindow.open_agent_question();
		go(far);
		judge("the tray on Agent, from another file", far, longPath);
		// The draft's own line selected, its note closed, and the code
		// scrolled away by the reader.
		show(longPath, 1'140U);
		comments();
		close();
		aWindow.comparison_surface()->shared_scrollbar()->setValue(0);
		settle(400);
		go(far);
		judge("its line selected, the code scrolled away", far, longPath);
		// The draft open, and the code scrolled away under it.
		show(longPath, 1U);
		comments();
		go(far);
		static_cast<void>(e2e::wait_until_plain([&] { return cards->writing_draft(); }, std::chrono::seconds{ 10 }));
		settle(2'000);
		aWindow.comparison_surface()->shared_scrollbar()->setValue(0);
		settle(400);
		go(far);
		judge("the draft open, the code scrolled away", far, longPath);
		// A draft on a range of lines.
		{
			show(longPath, 1U);
			comments();
			wait([&] { return aWindow.go_to_file_line(longPath, 1'135U, false, 1'137U) && aWindow.active_document_path() == longPath; }, "lines 1135-1137 are gone to");
			wait([&] { return aWindow.comparison_surface()->selection().has_value() && aWindow.comment_action()->isEnabled(); }, "Comment is offered on lines 1135-1137");
			aWindow.comment_action()->trigger();
			wait([&] { return cards->writing_draft() && !aWindow.review_editor()->body_editor()->isReadOnly(); }, "the drawer opens a comment on lines 1135-1137");
			aWindow.review_editor()->body_editor()->setPlainText(body);
			wait([&] { return aWindow.review_editor()->shown_draft() && aWindow.review_editor()->shown_draft()->Body == body.toStdString(); }, "the range's comment is kept");
			const auto range = aWindow.review_editor()->shown_draft()->Id;
			std::cout << "report-draft-reveal: the range's draft starts at " << (aWindow.review_editor()->shown_draft()->StartLine ? std::to_string(*aWindow.review_editor()->shown_draft()->StartLine + 1U) : std::string{ "its line" }) << '\n';
			show(longPath, 1U);
			comments();
			go(range);
			judge("a range, its own file", range, longPath);
			show(otherPath, 1U);
			comments();
			go(range);
			judge("a range, from another file", range, longPath);
		}
		// The draft open, and scrolled away by the reader.
		show(longPath, 1U);
		comments();
		go(far);
		static_cast<void>(e2e::wait_until_plain([&] { return cards->writing_draft(); }, std::chrono::seconds{ 10 }));
		settle(2'000);
		wheel_drawer(*cards, 120, 12);
		settle(400);
		std::cout << "report-draft-reveal: scrolled away, " << said(*cards) << '\n';
		go(far);
		judge("the draft open, scrolled away", far, longPath);
		// Again at once while the first still settles: the same draft, then
		// the other.
		show(otherPath, 1U);
		comments();
		go(far);
		settle(150);
		go(far);
		judge("pressed twice, the same draft", far, longPath);
		show(otherPath, 1U);
		comments();
		go(near);
		settle(150);
		go(far);
		judge("pressed twice, the second another draft", far, longPath);
		show(longPath, 1U);
		comments();
		go(near);
		QApplication::processEvents();
		go(far);
		judge("pressed twice at once, its own file", far, longPath);
		// A filter on.
		for (auto* const filter : { aWindow.conversation_panel()->filter_unread_button(), aWindow.conversation_panel()->filter_unresolved_button() }) {
			show(longPath, 1U);
			comments();
			const auto name = filter->objectName().toStdString();
			if (!filter->isVisible() || !filter->isEnabled()) {
				std::cout << "report-draft-reveal: go to draft, " << name << " is not offered in Review's drawer\n";
				continue;
			}
			if (!filter->isChecked()) {
				filter->click();
			}
			settle(300);
			go(far);
			judge("with " + name + " on", far, longPath);
			if (filter->isChecked()) {
				filter->click();
			}
		}
		// From Discuss, where the drawer lists the whole pull request.
		show(otherPath, 1U);
		aWindow.choose_modality(qt::review_modality::discuss);
		settle(600);
		go(far);
		judge("from Discuss", far, longPath);
		// With the report in front.
		show(otherPath, 1U);
		aWindow.open_agent_question();
		aReportRow.click();
		wait([&] { return aWindow.report_shown() && aReport.isVisible(); }, "the report is in front");
		go(far);
		judge("the report in front, the tray on Agent", far, longPath);
		show(longPath, 1U);
		comments();
		go(far);
		static_cast<void>(e2e::wait_until_plain([&] { return cards->writing_draft(); }, std::chrono::seconds{ 10 }));
		settle(1'500);
		aReportRow.click();
		wait([&] { return aWindow.report_shown() && aReport.isVisible(); }, "the report is in front");
		settle(300);
		render(aWindow, QStringLiteral("comments-beside-report"));
		{
			// The draft open in the file behind: beside the report the drawer
			// still holds none of that file's comments. [[BPR-2458]]: its one
			// tab is Chats.
			auto* const panel = aWindow.conversation_panel();
			const auto  none  = tray_on(aWindow, QStringLiteral("Chats")) && panel->isVisible() && panel->beside_report() && aWindow.report_chats()->isVisible() && !cards->isVisible();
			std::cout << "report-draft-reveal: the report in front of the long file with its draft open: the Comments drawer " << (none ? "holds no file's comments" : "holds the comments of the file behind the report") << '\n';
			if (!none) {
				failures += "\n  the report in front of the draft's file: the Comments drawer holds that file's comments";
			}
		}
		go(far);
		judge("the report in front, its file behind", far, longPath);
		{
			// Shown again, the drawer moves under the reader's scroll: down,
			// then back up.
			const auto top0 = cards->open_card() != nullptr ? cards->open_card()->geometry().top() : 0;
			wheel_drawer(*cards, 120, 3);
			settle(300);
			const auto top1 = cards->open_card() != nullptr ? cards->open_card()->geometry().top() : 0;
			wheel_drawer(*cards, -120, 3);
			settle(300);
			const auto top2 = cards->open_card() != nullptr ? cards->open_card()->geometry().top() : 0;
			std::cout << "report-draft-reveal: the reader's scroll over the drawer moves the draft " << top0 << " -> " << top1 << " down, " << top1 << " -> " << top2 << " up\n";
			if (cards->open_card() == nullptr || top1 > top0 - 100 || top2 < top1 + 100) {
				failures += "\n  the reader's scroll over the drawer: " + std::to_string(top0) + " -> " + std::to_string(top1) + " -> " + std::to_string(top2);
			}
		}
		// From the report: Draft comment on another finding, whose draft the
		// drawer then writes, and at once Go to draft on the first finding,
		// whose draft is on another line.
		{
			show(otherPath, 1U);
			comments();
			aReportRow.click();
			wait([&] { return aWindow.report_shown() && aReport.isVisible(); }, "the report is in front");
			const auto offered = std::ranges::find_if(aReport.findings(), [&aReport](const core::report_finding& aFinding) {
				return aFinding.Keep == core::report_keep::draft_comment && aReport.keep_state(aFinding.Outline).Phase != qt::report_keep_phase::kept;
			});
			expect(offered != aReport.findings().end(), "the report still offers Draft comment on a finding");
			const auto outline = offered->Outline;
			const auto during  = outside_report_while(
				aWindow, aReport, "Draft comment on another finding", [&] { click_link(aReport, QStringLiteral("Draft comment"), "Draft comment on another finding"); },
				[&] { return aReport.keep_state(outline).Phase == qt::report_keep_phase::kept; });
			if (!during.empty()) {
				failures += "\n  Draft comment on another finding changed what is beside the report:" + during;
			}
			settle(1'000);
			if (auto* const panel = aWindow.conversation_panel(); !(tray_on(aWindow, QStringLiteral("Chats")) && panel->beside_report() && !cards->isVisible())) {
				failures += "\n  Draft comment on another finding: beside the report the Comments drawer holds the comments of the file behind it";
			}
			click_link(aReport, QStringLiteral("Go to draft"), "Go to draft on the first finding");
			const auto renderer = QStringLiteral("src/engine/renderer.cpp");
			judge("from the report, after Draft comment on another finding", aFirst, renderer);
		}
		// Straight after Comment on a line: a new draft being written, then
		// Go to draft to another.
		show(longPath, 1U);
		comments();
		wait([&] { return aWindow.go_to_file_line(longPath, 615U, false); }, "line 615 is gone to");
		wait([&] { return aWindow.comment_action()->isEnabled(); }, "Comment is offered on line 615");
		aWindow.comment_action()->trigger();
		QApplication::processEvents();
		go(far);
		judge("straight after Comment on another line", far, longPath);
		// A smaller window.
		const auto size = aWindow.size();
		aWindow.resize(1'100, 600);
		settle(500);
		show(otherPath, 1U);
		comments();
		go(far);
		judge("a 1100x600 window, from another file", far, longPath);
		show(longPath, 1U);
		comments();
		go(far);
		judge("a 1100x600 window, its own file", far, longPath);
		aWindow.resize(size);
		settle(500);
		close();
		expect(failures.empty(), "Go to draft leaves the whole draft open in the drawer's view in every case; it did not in:" + failures);
	}
} // namespace

auto main(int argc, char** argv) -> int
{
	qputenv("QT_QPA_PLATFORM", qEnvironmentVariableIsSet("QT_QPA_PLATFORM") ? qgetenv("QT_QPA_PLATFORM") : QByteArray{ "offscreen" });
	QApplication  qtApplication{ argc, argv };
	QTemporaryDir data;
	auto          dataRoot = e2e::private_data_root(data);
	if (!dataRoot) {
		std::cerr << "report-draft-reveal: no private data root\n";
		return EXIT_FAILURE;
	}
	std::unique_ptr<app::github_application> application;
	try {
		auto options                = app::detail::github_public_path_fixture_options{ .ApplicationDataRoot = dataRoot };
		options.FixtureAgentSession = true;
		auto terminal               = false;
		auto startup                = access::start(app::detail::github_public_path_fixture::inline_drawer_v1, std::move(options), [&](auto aResult) {
			terminal = true;
			if (aResult) {
				application = std::move(*aResult);
			}
		});
		wait([&] { return terminal && startup && startup->is_quiescent(); }, "startup terminal");
		expect(application != nullptr, "startup succeeds");
		application->show();
		auto& window = application->window();
		if (QGuiApplication::platformName() != QStringLiteral("offscreen")) {
			// The native look keeps the window off screen, and the platform
			// never makes such a window active: Qt is told it is, so a click
			// gives the keyboard as it does on screen.
			QT_WARNING_PUSH
			QT_WARNING_DISABLE_DEPRECATED
			QApplication::setActiveWindow(&window);
			QT_WARNING_POP
		}
		// A laptop's window: the drawer holds the whole composer, but the
		// finding's composer, hanging at its line, ran past the drawer's foot.
		window.resize(1440, 720);
		window.github_connect_action()->trigger();
		wait([&] { return window.github_open_action()->isEnabled(); }, "connected");
		window.home_open_bar()->setText(QStringLiteral("bpr-fixtures/inline-drawer#22"));
		window.home_open_action()->trigger();
		const auto path = QStringLiteral("src/engine/renderer.cpp");
		wait([&] { return window.go_to_file_line(path, 3U, false) && window.active_document_path() == path; }, "the file opens");
		wait([&] {
			const auto* const comparison = window.comparison_surface();
			return comparison != nullptr && comparison->current_result() != nullptr;
		},
			 "the comparison is in");
		window.open_agent_question();
		auto* const tab = window.agent_tab();
		wait([&] { return tab->setup_readiness() == qt::agent_setup_readiness::ready; }, "the fixture agent is set up");

		// Review this pull request, from the review bar's Ask.
		auto* const ask    = window.review_ask_button();
		auto*       review = static_cast<QAction*>(nullptr);
		wait([&] {
			ask->refresh_menu();
			review = ask->menu()->findChild<QAction*>(QStringLiteral("quickAsk_agent-tab.review-pull-request_pull-request"));
			return review != nullptr && review->isEnabled();
		},
			 "Review this pull request is offered in the review bar's Ask");
		const auto before = tab->turn_count();
		review->trigger();
		wait([&] { return tab->turn_count() == before + 1U && tab->state() != qt::agent_tab_state::working && tab->turn_outcome(before).has_value() && access::agent_invocation_evidence(*application).Quiescent; },
			 "the review is answered");
		auto* const card = tab->turn_report_card(before);
		expect(card != nullptr, "the review is a report card");
		auto* const row = card->findChild<QPushButton*>(QStringLiteral("agentTurnReportOpen"));
		expect(row != nullptr, "the card has its Open report row");
		row->click();
		auto* const report = window.report_view();
		wait([&] { return window.report_shown() && report->isVisible(); }, "the report opens");
		const auto& findings = report->findings();
		expect(!findings.empty() && findings[0].Keep == core::report_keep::draft_comment && findings[0].Path == path.toStdString(), "the report's first finding drafts on " + path.toStdString());
		const auto& issue    = findings[0];
		const auto  mutation = access::review_mutation_evidence(*application);

		// Draft comment, behind the report; then Go to draft. Each is one
		// click of the pointer on the report's own link.
		auto* const page = report->dressed_view();
		render(window, QStringLiteral("report-draft-offered"));
		// Ask follow-up opens the finding's chat in the Comments drawer beside
		// the report (owner, 2026-11-30: "when a report is open maybe the
		// drawer should just contain the side chat sessions"), and the report
		// keeps its width. Its rows are judged there and in each narrower
		// window, down to the narrowest the window takes.
		{
			auto* const chat = window.item_side_chat();
			expect(e2e::report_rows_wrong(*report).empty(), "before its side chat opens the report's rows are whole: " + e2e::report_rows_wrong(*report));
			const auto fullWidth = report->width();
			click_link(*report, QStringLiteral("Ask follow-up"), "Ask follow-up");
			wait([&] { return chat->isVisible() && window.report_shown(); }, "the finding's side chat opens beside the report");
			settle(500);
			expect(chat->in_drawer() && chat->parentWidget() == window.report_chats()->chat_holder() && window.conversation_panel()->beside_report(), "the chat is the Comments drawer's, beside the report");
			expect(report->width() == fullWidth, "the report keeps its width with the chat open: " + std::to_string(report->width()) + " of " + std::to_string(fullWidth));
			// A chip never wraps its words, so no arrangement fits a page
			// narrower than its widest chip inside a finding's box (Draft
			// comment, 152 px). With both drawers open the window leaves the
			// report that little only in a narrow window.
			constexpr auto oneChip = 170;
			auto           wrong   = std::string{ };
			auto           judged  = 0;
			for (const auto width : { 1'440, 1'400, 1'360, 1'320, 1'280, 1'250, 1'220, 1'140 }) {
				window.resize(width, 720);
				settle(400);
				const auto wide = report->column()->width();
				if (wide < oneChip) {
					std::cout << "report-draft-reveal: beside its side chat, in a " << window.width() << " px window, the report's page is " << wide << " px wide: narrower than one chip, not judged\n";
					continue;
				}
				++judged;
				const auto found = e2e::report_rows_wrong(*report);
				std::cout << "report-draft-reveal: beside its side chat, in a " << window.width() << " px window, the report's page is " << wide << " px wide (sideways range " << page->horizontalScrollBar()->maximum()
						  << "): " << (found.empty() ? "its rows are whole" : found) << '\n';
				render(window, QStringLiteral("report-beside-side-chat-%1").arg(window.width()));
				render(*page, QStringLiteral("report-beside-side-chat-%1-page").arg(window.width()));
				if (!found.empty()) {
					wrong += "in a " + std::to_string(window.width()) + " px window: " + found;
				}
			}
			expect(judged >= 5, "the report was judged beside its side chat at five widths or more: " + std::to_string(judged));
			window.resize(1'440, 720);
			settle(400);
			expect(wrong.empty(), "beside its side chat every row of the report is inside the page and its sentence breaks between words; " + wrong);
		}
		// The owner: "When we're in a review report and I click draft
		// comment, it seems to do something with the drawer like it's
		// scrolling a conversation [...] that conversation has nothing to do
		// with the comment I just drafted". The draft is made behind the
		// report; nothing outside the report changes while it is made, at any
		// moment, nor after.
		const auto besideChat = outside_report_while(
			window, *report, "Draft comment, its chat open", [&] { click_link(*report, QStringLiteral("Draft comment"), "Draft comment"); },
			[&] {
				const auto phase = report->keep_state(issue.Outline).Phase;
				return phase == qt::report_keep_phase::kept || phase == qt::report_keep_phase::refused;
			});
		{
			auto* const chat = window.item_side_chat();
			chat->close_button()->click();
			wait([&] { return !chat->isVisible(); }, "the side chat closes");
			settle(300);
		}
		expect(report->keep_state(issue.Outline).Phase == qt::report_keep_phase::kept, "the finding is drafted: " + report->keep_state(issue.Outline).Why.toStdString());
		// The report in front. The owner: "Scrolling comments drawer for
		// another file while on the review tab feels broken because it doesn't
		// always move from your gesture with the draft open. [...] we need to
		// not draw comments drawer for another file when on the review tab."
		// The Comments drawer beside the report holds none of the file behind
		// it: it says where a file's comments are. The draft is made and kept.
		auto* const cards   = window.conversation_panel()->cards();
		const auto  onNotes = [&window] { return window.tray_tabs()->tabText(window.tray_tabs()->currentIndex()).startsWith(QStringLiteral("Comments")); };
		// [[BPR-2458]]. Beside a report the drawer has one tab, Chats: the
		// report's chats, and no tab of the code's.
		const auto onChats = [&window] {
			return window.drawer_tabs().Context == core::drawer_context::report && window.tray_tabs()->tabText(window.tray_tabs()->currentIndex()) == QStringLiteral("Chats") && !window.tray_tabs()->isTabVisible(1) && !window.tray_tabs()->isTabVisible(2);
		};
		const auto besideReport = [&window, &cards, &onChats](const std::string& aWhen) {
			auto* const panel = window.conversation_panel();
			const auto  shown = onChats() && panel->isVisible() && panel->beside_report() && window.report_chats()->isVisible() && !cards->isVisible();
			std::cout << "report-draft-reveal: " << aWhen << ", the report in front: the Comments drawer " << (shown ? "holds no file's comments" : cards->isVisible() ? "holds the comments of the file behind the report"
																																									   : "is not shown")
					  << '\n';
			expect(shown, aWhen + ": beside the report the Comments drawer holds no file's comments and says where they are");
		};
		settle(1'000);
		render(window, QStringLiteral("report-draft-drafted"));
		expect(window.report_shown() && window.review_editor()->shown_draft().has_value() && window.review_editor()->shown_draft()->Body.starts_with("issue: "), "the draft is made behind the report with the finding's words");
		besideReport("drafted");
		const auto words = QString::fromStdString(window.review_editor()->shown_draft()->Body);
		const auto first = window.review_editor()->shown_draft()->Id;
		// The owner's two clicks. Go to draft stands where Draft comment was
		// with nothing on the page selected, and one click on it goes: the
		// file comes in front with the draft still open in Comments.
		const auto selected = page->textCursor().selectedText();
		std::cout << "report-draft-reveal: after Draft comment the page's selection is \"" << selected.toStdString() << "\"\n";
		click_link(*report, QStringLiteral("Go to draft"), "straight after Draft comment");
		const auto went = e2e::wait_until_plain([&] { return window.active_document_path() == path && !window.report_shown(); }, std::chrono::seconds{ 5 });
		settle(500);
		render(window, QStringLiteral("report-go-to-draft-one-click"));
		std::cout << "report-draft-reveal: one click on Go to draft " << (went ? "goes to the draft" : "goes nowhere") << '\n';
		expect(selected.isEmpty(), "after Draft comment nothing on the report is selected; \"" + selected.toStdString() + "\" is");
		expect(went, "straight after Draft comment: one click on Go to draft goes to the draft");
		expect(onNotes() && cards->writing_draft() && cards->draft_editor() != nullptr && cards->draft_editor()->toPlainText() == words, "straight after Draft comment: the draft is open in Comments: " + said(*cards));
		// Go to draft. The reviewer left the draft as a closed note and turned
		// the right tray to the Agent tab; the report is still in front.
		const auto onAgent = [&window] { return window.tray_tabs()->tabText(window.tray_tabs()->currentIndex()).startsWith(QStringLiteral("Agent")); };
		const auto isDraft = [](const qt::thread_card& aCard) { return aCard.Draft; };
		const auto leave   = [&](const std::string& aFrom) {
			if (cards->writing_draft()) {
				auto* const close = cards->open_card()->findChild<QAbstractButton*>(QStringLiteral("threadClose"));
				expect(close != nullptr && close->isEnabled(), aFrom + ": the open draft offers Close");
				close->click();
			}
			wait([&] { return !cards->writing_draft() && std::ranges::any_of(cards->cards(), isDraft); }, aFrom + ": the draft is left a closed note");
			window.open_agent_question();
			wait(onAgent, aFrom + ": the right tray shows the Agent tab");
		};
		const auto goes = [&](const std::string& aFrom, const QString& aRender) {
			wait([&] { return window.report_shown() && report->isVisible(); }, aFrom + ": the report is in front");
			expect(onChats() && window.code_drawer_tab() == core::drawer_tab::agent && !cards->writing_draft(), aFrom + ": the draft is closed, the report's drawer holds its chats and the code's tab is the Agent tab before the press");
			render(window, aRender + QStringLiteral("-before"));
			click_link(*report, QStringLiteral("Go to draft"), aFrom);
			wait([&] { return window.active_document_path() == path && !window.report_shown(); }, aFrom + ": Go to draft shows the file");
			static_cast<void>(e2e::wait_until_plain([&] { return onNotes() && cards->writing_draft() && cards->draft_editor() != nullptr; }, e2e::extended_agent_budget));
			settle(1'000);
			render(window, aRender);
			std::cout << "report-draft-reveal: " << aFrom << ", " << said(*cards) << '\n';
			expect(onNotes() && cards->isVisible(), aFrom + ": Go to draft turns the right tray to Comments; it shows " + window.tray_tabs()->tabText(window.tray_tabs()->currentIndex()).toStdString());
			expect(cards->writing_draft() && cards->open_card() != nullptr && cards->draft_editor() != nullptr, aFrom + ": the draft is open in its composer, not a closed note: " + said(*cards));
			const auto* const opened = cards->open_card();
			expect(opened->geometry().top() >= 0 && opened->geometry().bottom() < cards->viewport()->height(), aFrom + ": the whole draft is in the drawer's view: " + said(*cards));
			expect(cards->draft_editor()->toPlainText() == words && cards->draft_editor()->visibleRegion().boundingRect() == cards->draft_editor()->rect(), aFrom + ": its editor holds the draft's words, all of it in view");
			const auto* const focus = QApplication::focusWidget();
			expect(focus != nullptr && (focus == opened || opened->isAncestorOf(focus)), aFrom + ": the draft holds the keyboard; it is with " + (focus != nullptr ? focus->objectName().toStdString() : std::string{ "nothing" }));
		};
		// From the draft's own line: the line's draft is a closed note.
		leave("its own line");
		row->click();
		goes("its own line", QStringLiteral("report-go-to-draft"));
		// From another line of its file: the draft is another line's saved one.
		leave("another line");
		expect(window.go_to_file_line(path, 3U, false), "another line is gone to");
		wait([&] { const auto& shown = window.review_editor()->shown_draft(); return !window.report_shown() && shown && shown->Anchor.Line == 2U; }, "line 3 is the selected line, and the draft another line's");
		window.open_agent_question();
		row->click();
		goes("another line", QStringLiteral("report-go-to-draft-other-line"));
		// From another file, behind the report.
		leave("another file");
		const auto other = QStringLiteral("src/ui/widgets/button.cpp");
		wait([&] { return window.open_file_in_review(other) && window.active_document_path() == other; }, "another file opens");
		wait([&] { return window.comparison_surface()->current_result() != nullptr && !window.report_shown(); }, "its comparison is in");
		settle(500);
		window.open_agent_question();
		row->click();
		goes("another file", QStringLiteral("report-go-to-draft-other-file"));
		// The keyboard. With the report in front again, Tab reaches another
		// finding's Draft comment; Return drafts it behind the report and
		// the keyboard goes on to its Go to draft, in the window's focus
		// ring and not selected; Return on that goes to the draft.
		leave("the keyboard");
		row->click();
		wait([&] { return window.report_shown() && report->isVisible(); }, "the keyboard: the report is in front");
		const auto kept = [&report] {
			return std::ranges::count_if(report->findings(), [&report](const core::report_finding& aFinding) { return report->keep_state(aFinding.Outline).Phase == qt::report_keep_phase::kept; });
		};
		page->setFocus(Qt::TabFocusReason);
		page->moveCursor(QTextCursor::Start);
		for (auto presses = 0; presses < 60 && report->keyboard_link() != QStringLiteral("Draft comment"); ++presses) {
			tests::window_system_key(*page, Qt::Key_Tab);
		}
		render(window, QStringLiteral("report-keyboard-on-draft-comment"));
		expect(report->keyboard_link() == QStringLiteral("Draft comment") && page->hasFocus() && !page->textCursor().hasSelection(),
			   "the keyboard: Tab reaches a Draft comment and selects nothing; it is on \"" + report->keyboard_link().toStdString() + "\"");
		const auto keptBefore = kept();
		tests::window_system_key(*page, Qt::Key_Return);
		wait([&] { return kept() == keptBefore + 1; }, "the keyboard: Return on Draft comment drafts its finding");
		settle(1'000);
		render(window, QStringLiteral("report-keyboard-go-to-draft"));
		std::cout << "report-draft-reveal: after Return on Draft comment the keyboard is on \"" << report->keyboard_link().toStdString() << "\" and the page's selection is \""
				  << page->textCursor().selectedText().toStdString() << "\"\n";
		expect(window.report_shown() && page->hasFocus(), "the keyboard: the report stays in front and keeps the keyboard");
		expect(report->keyboard_link() == QStringLiteral("Go to draft") && !page->textCursor().hasSelection(), "the keyboard: it goes on to Go to draft, which is not selected");
		tests::window_system_key(*page, Qt::Key_Return);
		wait([&] { return !window.report_shown() && cards->writing_draft(); }, "the keyboard: Return on Go to draft goes to the draft");
		// Go to comment. The README finding has no line, so the report keeps it
		// as a Local comment on its file. With the comment a closed note and
		// the right tray on the Agent tab, one click on Go to comment goes to
		// the comment itself, from another file and from its own.
		{
			leave("a local comment");
			row->click();
			wait([&] { return window.report_shown() && report->isVisible(); }, "a local comment: the report is in front");
			const auto note = std::ranges::find_if(report->findings(), [](const core::report_finding& aFinding) { return aFinding.Keep == core::report_keep::keep_local && !aFinding.Path.empty(); });
			expect(note != report->findings().end(), "the report has a finding it keeps as a Local comment on a file");
			const auto noteOutline = note->Outline;
			const auto notePath    = QString::fromStdString(note->Path);
			click_link(*report, QStringLiteral("Keep local"), "Keep local");
			wait([&] {
				const auto phase = report->keep_state(noteOutline).Phase;
				return phase == qt::report_keep_phase::kept || phase == qt::report_keep_phase::refused;
			},
				 "Keep local is answered");
			expect(report->keep_state(noteOutline).Phase == qt::report_keep_phase::kept, "the finding is kept local: " + report->keep_state(noteOutline).Why.toStdString());
			settle(1'000);
			const auto isLocal = [&cards] { return qt::conversation_cards_view::local_comment_of(cards->open_identity()).has_value(); };
			const auto comes   = [&](const std::string& aFrom, const QString& aRender) {
				// The reviewer went on: the comment a closed note, the tray on
				// the Agent tab, the report in front.
				if (cards->open_card() != nullptr && isLocal()) {
					auto* const close = cards->open_card()->findChild<QAbstractButton*>(QStringLiteral("threadClose"));
					expect(close != nullptr && close->isEnabled(), aFrom + ": the open Local comment offers Close");
					close->click();
					wait([&] { return !isLocal(); }, aFrom + ": the Local comment is left a closed note");
				}
				window.open_agent_question();
				wait(onAgent, aFrom + ": the right tray shows the Agent tab");
				if (!window.report_shown()) {
					row->click();
				}
				wait([&] { return window.report_shown() && report->isVisible(); }, aFrom + ": the report is in front");
				expect(onChats() && window.code_drawer_tab() == core::drawer_tab::agent && !isLocal(), aFrom + ": the Local comment is closed, the report's drawer holds its chats and the code's tab is the Agent tab before the press");
				render(window, aRender + QStringLiteral("-before"));
				click_link(*report, QStringLiteral("Go to comment"), aFrom);
				const auto there = e2e::wait_until_plain([&] { return window.active_document_path() == notePath && !window.report_shown(); }, std::chrono::seconds{ 10 });
				static_cast<void>(e2e::wait_until_plain([&] { return onNotes() && cards->open_card() != nullptr && isLocal(); }, std::chrono::seconds{ 10 }));
				settle(1'000);
				render(window, aRender);
				std::cout << "report-draft-reveal: " << aFrom << ", Go to comment: the file " << (there ? "is in front" : "is not in front") << ", the tray shows " << window.tray_tabs()->tabText(window.tray_tabs()->currentIndex()).toStdString() << ", "
						  << (isLocal() ? "the Local comment open, " : "the Local comment not open, ") << said(*cards) << '\n';
				expect(there, aFrom + ": one click on Go to comment shows the comment's file, " + notePath.toStdString());
				expect(onNotes() && cards->isVisible(), aFrom + ": Go to comment turns the right tray to Comments; it shows " + window.tray_tabs()->tabText(window.tray_tabs()->currentIndex()).toStdString());
				expect(cards->open_card() != nullptr && isLocal(), aFrom + ": the Local comment's card is open, not a closed note: " + said(*cards));
				const auto* const opened = cards->open_card();
				expect(opened->geometry().top() >= 0 && opened->geometry().bottom() < cards->viewport()->height(), aFrom + ": the whole Local comment is in the drawer's view: " + said(*cards));
				const auto* const focus = QApplication::focusWidget();
				expect(focus != nullptr && (focus == opened || opened->isAncestorOf(focus)), aFrom + ": the Local comment holds the keyboard; it is with " + (focus != nullptr ? focus->objectName().toStdString() : std::string{ "nothing" }));
			};
			// From another file: the one the last draft was gone to.
			comes("a local comment, from another file", QStringLiteral("report-go-to-comment"));
			// From its own file, behind the report.
			comes("a local comment, from its own file", QStringLiteral("report-go-to-comment-own-file"));
		}
		// The owner: "Goto draft from a review comment does not always scroll
		// the comments drawer to that draft comment". Go to draft, from every
		// place it can be pressed in: the draft's file shown or another, the
		// drawer open or closed, the tray on Comments or the Agent tab, the
		// draft closed or open and scrolled away, near the top of a long file
		// or far down it, a filter on, a second press while the first still
		// settles, and a smaller window. Each time the whole draft ends in the
		// drawer's view.
		go_to_draft_everywhere(window, *report, *row, first);
		expect(besideChat.empty(), "Draft comment with the finding's chat open changes nothing beside the report; while it drafted the window showed:" + besideChat);
		const auto after = access::review_mutation_evidence(*application);
		expect(after.Submissions == mutation.Submissions && after.StoredComments == mutation.StoredComments && after.NativePosts == mutation.NativePosts && after.FilePosts == mutation.FilePosts, "nothing is published");

		application->begin_shutdown();
		wait([&] { return application->status().ShutdownComplete; }, "shutdown");
		std::cout << "report-draft-reveal:pass\n";
		return EXIT_SUCCESS;
	} catch (const std::exception& aError) {
		std::cerr << "report-draft-reveal: " << aError.what() << '\n';
		if (application) {
			application->begin_shutdown();
		}
		return EXIT_FAILURE;
	}
}
