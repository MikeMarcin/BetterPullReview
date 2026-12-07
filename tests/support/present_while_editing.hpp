#ifndef BPR_TESTS_SUPPORT_PRESENT_WHILE_EDITING_HPP
#define BPR_TESTS_SUPPORT_PRESENT_WHILE_EDITING_HPP

/// \file
/// \brief The present-while-editing pattern (RFC-BPR-0136, [[BPR-2539]]).
///
/// \details A view that rebuilds its widgets for a new presentation keeps
/// what the user is holding for the same stable identity: the editor's text,
/// cursor and selection, and its scroll position. The pattern, modelled on
/// `qt_agent_pending_list_edit`:
///
/// 1. find the editor and type into it, move the cursor (a multi-line editor
///    also selects and scrolls);
/// 2. deliver an unrelated presentation of the same identity;
/// 3. find the editor again (it may be a new widget) and check that the
///    text, cursor, selection and scroll survived;
/// 4. commit, and check that the typed text is what was sent.
///
/// A case supplies the steps that differ from view to view; every failed
/// check is returned, named, so one course reports all of them.

#include <QApplication>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QString>
#include <QTextCursor>
#include <QTextEdit>
#include <QWidget>

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace bpr::tests {
	/// \brief One view's present-while-editing case.
	struct present_while_editing_case final
	{
		/// \brief Names the view in each failure.
		std::string View;
		/// \brief The editor as the view shows it now; may be a new widget each call.
		std::function<QWidget*()> Editor;
		/// \brief Delivers an unrelated presentation of the same identity.
		std::function<void()> PresentAgain;
		/// \brief Commits the edit (Save, Continue, Enter); empty when the view has none.
		std::function<void()> Commit;
		/// \brief What the commit sent; empty when nothing was sent.
		std::function<std::optional<QString>()> Committed;
		/// \brief What is typed; a multi-line editor gets several lines.
		QString Typed = QStringLiteral("typed while another presentation arrives");
	};

	namespace detail {
		struct held_editor final
		{
			QString Text;
			int     Cursor    = 0;
			int     Anchor    = 0;
			int     Scroll    = 0;
			bool    Available = false;
		};

		[[nodiscard]] inline auto hold(QWidget* aEditor) -> held_editor
		{
			auto held = held_editor{ };
			if (auto* const line = qobject_cast<QLineEdit*>(aEditor)) {
				held.Text = line->text();
				// QLineEdit keeps its cursor at one end of the selection.
				held.Cursor    = line->cursorPosition();
				held.Anchor    = !line->hasSelectedText() ? held.Cursor : (line->selectionStart() == held.Cursor ? line->selectionEnd() : line->selectionStart());
				held.Available = true;
			} else if (auto* const plain = qobject_cast<QPlainTextEdit*>(aEditor)) {
				held.Text      = plain->toPlainText();
				held.Cursor    = plain->textCursor().position();
				held.Anchor    = plain->textCursor().anchor();
				held.Scroll    = plain->verticalScrollBar()->value();
				held.Available = true;
			} else if (auto* const rich = qobject_cast<QTextEdit*>(aEditor)) {
				held.Text      = rich->toPlainText();
				held.Cursor    = rich->textCursor().position();
				held.Anchor    = rich->textCursor().anchor();
				held.Scroll    = rich->verticalScrollBar()->value();
				held.Available = true;
			}
			return held;
		}

		/// \brief Types `aText`, then moves the cursor back into it with a selection.
		inline void type_into(QWidget* aEditor, const QString& aText)
		{
			if (auto* const line = qobject_cast<QLineEdit*>(aEditor)) {
				line->setFocus();
				line->selectAll();
				line->insert(aText); // as typed: textEdited and isModified, unlike setText
				line->setSelection(2, 3);
			} else if (auto* const plain = qobject_cast<QPlainTextEdit*>(aEditor)) {
				plain->setFocus();
				plain->selectAll();
				plain->insertPlainText(aText);
				auto cursor = plain->textCursor();
				cursor.setPosition(2);
				cursor.setPosition(5, QTextCursor::KeepAnchor);
				plain->setTextCursor(cursor);
				plain->verticalScrollBar()->setValue(plain->verticalScrollBar()->maximum());
			} else if (auto* const rich = qobject_cast<QTextEdit*>(aEditor)) {
				rich->setFocus();
				rich->selectAll();
				rich->insertPlainText(aText);
				auto cursor = rich->textCursor();
				cursor.setPosition(2);
				cursor.setPosition(5, QTextCursor::KeepAnchor);
				rich->setTextCursor(cursor);
				rich->verticalScrollBar()->setValue(rich->verticalScrollBar()->maximum());
			}
		}
	} // namespace detail

	/// \brief Runs the pattern; returns each failed check, empty when it held.
	[[nodiscard]] inline auto check_present_while_editing(const present_while_editing_case& aCase) -> std::vector<std::string>
	{
		auto  failures = std::vector<std::string>{ };
		auto  fail     = [&](const std::string& aWhat) { failures.push_back(aCase.View + ": " + aWhat); };
		auto* editor   = aCase.Editor();
		if (detail::hold(editor).Available == false) {
			fail("no editor to type into");
			return failures;
		}
		detail::type_into(editor, aCase.Typed);
		QApplication::processEvents();
		const auto before = detail::hold(editor);
		aCase.PresentAgain();
		QApplication::processEvents();
		editor           = aCase.Editor();
		const auto after = detail::hold(editor);
		if (!after.Available) {
			fail("the editor is gone after an unrelated presentation");
			return failures;
		}
		if (after.Text != before.Text) {
			fail("the typed text is lost: \"" + after.Text.toStdString() + "\" for \"" + before.Text.toStdString() + "\"");
		}
		if (after.Cursor != before.Cursor || after.Anchor != before.Anchor) {
			fail("the cursor and selection moved: " + std::to_string(after.Anchor) + ".." + std::to_string(after.Cursor) + " for "
				 + std::to_string(before.Anchor) + ".." + std::to_string(before.Cursor));
		}
		if (after.Scroll != before.Scroll) {
			fail("the scroll position moved: " + std::to_string(after.Scroll) + " for " + std::to_string(before.Scroll));
		}
		if (aCase.Commit) {
			aCase.Commit();
			QApplication::processEvents();
			const auto sent = aCase.Committed ? aCase.Committed() : std::nullopt;
			if (!sent.has_value() || *sent != before.Text) {
				fail("commit did not send the typed text: \"" + (sent ? sent->toStdString() : std::string{ "(nothing)" }) + "\"");
			}
		}
		return failures;
	}
} // namespace bpr::tests

#endif // BPR_TESTS_SUPPORT_PRESENT_WHILE_EDITING_HPP
