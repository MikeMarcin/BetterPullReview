#ifndef BPR_SRC_ADAPTERS_QT_SRC_HELD_EDITOR_HPP
#define BPR_SRC_ADAPTERS_QT_SRC_HELD_EDITOR_HPP

/// \file
/// \brief What a user holds in an editor, carried across a rebuild.
///
/// \details RFC-BPR-0136 ([[BPR-2539]]). A view that rebuilds its widgets for
/// a new presentation takes the editor's text, cursor and selection (and a
/// multi-line editor's scroll) before it clears them, and gives them to the
/// rebuilt editor of the same stable identity; stored text replaces them only
/// when the identity changed or the user committed or cancelled. Focus goes
/// back too, so typing goes on.
///
/// An editor whose text must not be copied (a token) is kept instead: the
/// widget itself leaves the rebuild and is placed in the rebuilt layout.

#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPointer>
#include <QScrollBar>
#include <QString>
#include <QTextCursor>
#include <QTimer>
#include <QWidget>

#include <algorithm>
#include <memory>
#include <optional>

namespace bpr::qt::detail {
	/// \brief One line editor's user-held state.
	struct held_line final
	{
		QString Text;
		int     Cursor  = 0;
		int     Anchor  = 0;
		bool    Focused = false;
	};

	/// \brief What `aEditor` holds; empty for no editor.
	[[nodiscard]] inline auto hold_line(const QLineEdit* aEditor) -> std::optional<held_line>
	{
		if (aEditor == nullptr) {
			return std::nullopt;
		}
		auto held   = held_line{ };
		held.Text   = aEditor->text();
		held.Cursor = aEditor->cursorPosition();
		held.Anchor = held.Cursor;
		if (aEditor->hasSelectedText()) {
			// QLineEdit keeps its cursor at one end of the selection.
			held.Anchor = aEditor->selectionStart() == held.Cursor ? aEditor->selectionEnd() : aEditor->selectionStart();
		}
		held.Focused = aEditor->hasFocus();
		return held;
	}

	/// \brief Gives `aHeld` to the rebuilt `aEditor`.
	inline void restore_line(QLineEdit& aEditor, const held_line& aHeld)
	{
		aEditor.setText(aHeld.Text);
		aEditor.setModified(true);
		if (aHeld.Anchor != aHeld.Cursor) {
			aEditor.setSelection(aHeld.Anchor, aHeld.Cursor - aHeld.Anchor);
		} else {
			aEditor.setCursorPosition(aHeld.Cursor);
		}
		if (aHeld.Focused) {
			aEditor.setFocus(Qt::OtherFocusReason);
		}
	}

	/// \brief One multi-line editor's user-held state.
	struct held_text final
	{
		QString Text;
		int     Cursor  = 0;
		int     Anchor  = 0;
		int     Scroll  = 0;
		bool    Focused = false;
	};

	/// \brief What `aEditor` holds; empty for no editor.
	[[nodiscard]] inline auto hold_text(const QPlainTextEdit* aEditor) -> std::optional<held_text>
	{
		if (aEditor == nullptr) {
			return std::nullopt;
		}
		const auto cursor = aEditor->textCursor();
		return held_text{ aEditor->toPlainText(), cursor.position(), cursor.anchor(), aEditor->verticalScrollBar()->value(), aEditor->hasFocus() };
	}

	/// \brief Gives `aHeld` to the rebuilt `aEditor`.
	/// \details The scroll is given back once the rebuilt editor is laid out.
	inline void restore_text(QPlainTextEdit& aEditor, const held_text& aHeld)
	{
		if (aEditor.toPlainText() != aHeld.Text) {
			aEditor.setPlainText(aHeld.Text);
		}
		auto       cursor = aEditor.textCursor();
		const auto end    = static_cast<int>(aHeld.Text.size());
		cursor.setPosition(std::min(aHeld.Anchor, end));
		cursor.setPosition(std::min(aHeld.Cursor, end), QTextCursor::KeepAnchor);
		aEditor.setTextCursor(cursor);
		auto* const bar = aEditor.verticalScrollBar();
		bar->setValue(aHeld.Scroll);
		if (bar->value() != aHeld.Scroll) {
			// Once, when the rebuilt editor's range first reaches it.
			const auto scroll = aHeld.Scroll;
			auto       once   = std::make_shared<QMetaObject::Connection>();
			*once             = QObject::connect(bar, &QScrollBar::rangeChanged, &aEditor, [bar, scroll, once](int /*aMinimum*/, const int aMaximum) {
				if (scroll <= aMaximum) {
					bar->setValue(scroll);
					QObject::disconnect(*once);
				}
			});
		}
		if (aHeld.Focused) {
			aEditor.setFocus(Qt::OtherFocusReason);
		}
	}

	/// \brief Takes `aEditor` out of the widgets a rebuild deletes, itself
	/// rather than a copy of its text; `aOwner` holds it hidden meanwhile.
	/// \details Its connections to `aOwner` go first: hiding a focused editor
	/// finishes its editing, which must not commit anything mid-rebuild.
	inline void keep_line(QPointer<QLineEdit>& aKept, QLineEdit* const aEditor, QWidget& aOwner)
	{
		if (aEditor == nullptr) {
			return;
		}
		QObject::disconnect(aEditor, nullptr, &aOwner, nullptr);
		// Hiding a focused editor also drops its selection: both are noted.
		const auto held = hold_line(aEditor);
		aEditor->setProperty("bprKeptFocus", held->Focused);
		aEditor->setProperty("bprKeptCursor", held->Cursor);
		aEditor->setProperty("bprKeptAnchor", held->Anchor);
		aEditor->hide();
		aEditor->setParent(&aOwner);
		aKept = aEditor;
	}

	/// \brief The kept editor, now under `aParent` and with no connection to
	/// `aReceiver`; null when none was kept.
	/// \details The caller places it, connects it again and calls `show_kept`.
	[[nodiscard]] inline auto adopt_line(QPointer<QLineEdit>& aKept, QWidget& aParent, const QObject& aReceiver) -> QLineEdit*
	{
		auto* const editor = aKept.data();
		aKept.clear();
		if (editor == nullptr) {
			return nullptr;
		}
		editor->setParent(&aParent);
		QObject::disconnect(editor, nullptr, &aReceiver, nullptr);
		return editor;
	}

	/// \brief Shows an adopted editor where it was placed, with its cursor,
	/// selection and focus.
	/// \details Focus is given once the rebuilt layout has shown the editor:
	/// focus given to a hidden editor is taken away again, and losing focus
	/// drops the selection, so the selection is given after it.
	inline void show_kept(QLineEdit& aEditor)
	{
		aEditor.show();
		if (!aEditor.property("bprKeptCursor").isValid()) {
			return;
		}
		const auto cursor  = aEditor.property("bprKeptCursor").toInt();
		const auto anchor  = aEditor.property("bprKeptAnchor").toInt();
		const auto focused = aEditor.property("bprKeptFocus").toBool();
		const auto select  = [&aEditor, cursor, anchor] {
			if (anchor != cursor) {
				aEditor.setSelection(anchor, cursor - anchor);
			} else {
				aEditor.setCursorPosition(cursor);
			}
		};
		select();
		if (focused) {
			QTimer::singleShot(0, &aEditor, [&aEditor, select] {
				if (aEditor.isVisible()) {
					aEditor.setFocus(Qt::OtherFocusReason);
					select();
				}
			});
		}
	}

	/// \brief Deletes a kept editor the rebuild did not place, emptied first.
	inline void drop_line(QPointer<QLineEdit>& aKept)
	{
		if (auto* const editor = aKept.data()) {
			editor->clear();
			editor->deleteLater();
		}
		aKept.clear();
	}
} // namespace bpr::qt::detail

#endif // BPR_SRC_ADAPTERS_QT_SRC_HELD_EDITOR_HPP
