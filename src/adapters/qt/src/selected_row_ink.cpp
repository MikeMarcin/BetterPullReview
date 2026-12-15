#include "bpr/qt/selected_row_ink.hpp"

#include "bpr/core/appearance_contrast.hpp"
#include "bpr/qt/appearance_profile.hpp"

#include <QBrush>

namespace bpr::qt {
	namespace {
		/// The group the style draws this item's selection and text in.
		[[nodiscard]] auto group_of(const QStyleOptionViewItem& aOption) -> QPalette::ColorGroup
		{
			if (!aOption.state.testFlag(QStyle::State_Enabled)) {
				return QPalette::Disabled;
			}
			return aOption.state.testFlag(QStyle::State_Active) ? QPalette::Active : QPalette::Inactive;
		}
	}

	auto row_ink(const QStyleOptionViewItem& aOption, const QColor& aColour) -> QColor
	{
		if (!aOption.state.testFlag(QStyle::State_Selected) || !aColour.isValid()) {
			return aColour;
		}
		const auto selection = aOption.palette.color(group_of(aOption), QPalette::Highlight);
		return to_presentation_color(core::selected_row_signal_ink(to_appearance_color(aColour), to_appearance_color(selection)));
	}

	void set_row_text_ink(QStyleOptionViewItem& aOption, const QColor& aColour)
	{
		if (!aColour.isValid()) {
			return;
		}
		aOption.palette.setColor(QPalette::Text, aColour);
		aOption.palette.setColor(group_of(aOption), QPalette::HighlightedText, row_ink(aOption, aColour));
	}

	auto row_icon(const QPixmap& aPixmap) -> QIcon
	{
		auto icon = QIcon{ aPixmap };
		icon.addPixmap(aPixmap, QIcon::Selected);
		return icon;
	}

	void row_ink_delegate::initStyleOption(QStyleOptionViewItem* const aOption, const QModelIndex& aIndex) const
	{
		QStyledItemDelegate::initStyleOption(aOption, aIndex);
		if (const auto given = aIndex.data(Qt::ForegroundRole); given.canConvert<QBrush>()) {
			set_row_text_ink(*aOption, given.value<QBrush>().color());
		}
	}
} // namespace bpr::qt
