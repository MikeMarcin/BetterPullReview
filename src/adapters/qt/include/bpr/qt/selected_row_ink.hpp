#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_SELECTED_ROW_INK_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_SELECTED_ROW_INK_HPP

#include <QColor>
#include <QIcon>
#include <QStyleOptionViewItem>
#include <QStyledItemDelegate>

/// \file
/// \brief What a coloured part of a row is drawn in while its row is selected.
///
/// \details Qt draws a selected item's text in the palette's
/// `HighlightedText` whatever colour the item, its model or its delegate gave
/// it, so a green +8 turns white the moment its row is chosen. A colour that
/// means something (added, removed, open, needs me) goes through here and
/// stays itself on the selection, moved only as far as it takes to be read.
/// Plain text and quiet text keep the selection's own ink.
namespace bpr::qt {
	/// \brief \p aColour as the row of \p aOption draws it: itself at rest, and
	/// on a selection the nearest colour of its hue that holds 3:1 there.
	[[nodiscard]] auto row_ink(const QStyleOptionViewItem& aOption, const QColor& aColour) -> QColor;

	/// \brief Makes the style draw the item's text in \p aColour, selected or
	/// not (`row_ink`).
	void set_row_text_ink(QStyleOptionViewItem& aOption, const QColor& aColour);

	/// \brief An icon whose colours mean something, drawn the same on a
	/// selected row. Given a pixmap alone, Qt lays the selection's colour over
	/// it there and a red mark turns mauve.
	[[nodiscard]] auto row_icon(const QPixmap& aPixmap) -> QIcon;

	/// \brief A delegate that keeps the colour an item was given
	/// (`Qt::ForegroundRole`, an item's `setForeground`) while it is selected.
	class row_ink_delegate : public QStyledItemDelegate
	{
	public:
		using QStyledItemDelegate::QStyledItemDelegate;

	protected:
		void initStyleOption(QStyleOptionViewItem* aOption, const QModelIndex& aIndex) const override;
	};
} // namespace bpr::qt

#endif // BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_SELECTED_ROW_INK_HPP
