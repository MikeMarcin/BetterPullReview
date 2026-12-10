#include "name_controls_row.hpp"

#include <QWidget>

#include <algorithm>

namespace bpr::qt::detail {
	namespace {
		[[nodiscard]] auto shown(const QLayoutItem* const aItem) -> bool { return aItem != nullptr && !aItem->isEmpty(); }

		[[nodiscard]] auto height_at(const QLayoutItem& aItem, const int aWidth) -> int
		{
			return aItem.hasHeightForWidth() ? aItem.heightForWidth(aWidth) : aItem.sizeHint().height();
		}
	} // namespace

	name_controls_row::name_controls_row(QWidget* const aParent, const int aHorizontalSpacing, const int aVerticalSpacing)
		: QLayout{ aParent }
		, HorizontalSpacing{ aHorizontalSpacing }
		, VerticalSpacing{ aVerticalSpacing }
	{
		setContentsMargins(0, 0, 0, 0);
	}

	name_controls_row::~name_controls_row()
	{
		delete Name;
		delete Controls;
	}

	void name_controls_row::addItem(QLayoutItem* const aItem)
	{
		if (Name == nullptr) {
			Name = aItem;
		} else if (Controls == nullptr) {
			Controls = aItem;
		} else {
			// The row holds a name and its controls, nothing else.
			delete aItem;
		}
	}

	void name_controls_row::add_controls_layout(QLayout* const aLayout)
	{
		addChildLayout(aLayout);
		addItem(aLayout);
	}

	void name_controls_row::set_controls_whole(const bool aWhole)
	{
		ControlsWhole = aWhole;
		invalidate();
	}

	void name_controls_row::set_controls_trailing(const bool aTrailing)
	{
		ControlsTrailing = aTrailing;
		invalidate();
	}

	auto name_controls_row::controls_least() const -> int
	{
		return ControlsWhole ? std::max(Controls->sizeHint().width(), Controls->minimumSize().width()) : Controls->minimumSize().width();
	}

	auto name_controls_row::count() const -> int { return (Name != nullptr ? 1 : 0) + (Controls != nullptr ? 1 : 0); }

	auto name_controls_row::itemAt(const int aIndex) const -> QLayoutItem*
	{
		if (aIndex == 0) {
			return Name != nullptr ? Name : Controls;
		}
		return aIndex == 1 && Name != nullptr ? Controls : nullptr;
	}

	auto name_controls_row::takeAt(const int aIndex) -> QLayoutItem*
	{
		auto* const item = itemAt(aIndex);
		if (item == Name) {
			Name = nullptr;
		} else if (item == Controls) {
			Controls = nullptr;
		}
		return item;
	}

	auto name_controls_row::expandingDirections() const -> Qt::Orientations { return { }; }

	auto name_controls_row::hasHeightForWidth() const -> bool { return true; }

	auto name_controls_row::heightForWidth(const int aWidth) const -> int { return arrange(QRect{ 0, 0, aWidth, 0 }, false); }

	auto name_controls_row::stacked_at(const int aWidth) const -> bool
	{
		if (!shown(Name) || !shown(Controls)) {
			return false;
		}
		const auto margins = contentsMargins();
		const auto width   = aWidth - margins.left() - margins.right();
		return Name->minimumSize().width() + HorizontalSpacing + controls_least() > width;
	}

	auto name_controls_row::minimumSize() const -> QSize
	{
		auto size = QSize{ };
		for (const auto* const item : { Name, Controls }) {
			if (shown(item)) {
				size = size.expandedTo(item->minimumSize());
			}
		}
		if (shown(Controls)) {
			size.setWidth(std::max(size.width(), controls_least()));
		}
		const auto margins = contentsMargins();
		return size + QSize{ margins.left() + margins.right(), margins.top() + margins.bottom() };
	}

	auto name_controls_row::sizeHint() const -> QSize
	{
		auto width  = 0;
		auto height = 0;
		for (const auto* const item : { Name, Controls }) {
			if (shown(item)) {
				width += (width > 0 ? HorizontalSpacing : 0) + item->sizeHint().width();
				height = std::max(height, item->sizeHint().height());
			}
		}
		const auto margins = contentsMargins();
		return QSize{ width + margins.left() + margins.right(), height + margins.top() + margins.bottom() };
	}

	void name_controls_row::setGeometry(const QRect& aRect)
	{
		QLayout::setGeometry(aRect);
		arrange(aRect, true);
	}

	auto name_controls_row::arrange(const QRect& aRect, const bool aPlace) const -> int
	{
		const auto margins = contentsMargins();
		const auto area    = aRect.marginsRemoved(margins);
		const auto width   = std::max(area.width(), 0);
		const auto edges   = margins.top() + margins.bottom();
		// One item alone has the row.
		if (!shown(Name) || !shown(Controls)) {
			auto* const only = shown(Name) ? Name : shown(Controls) ? Controls
																	: nullptr;
			if (only == nullptr) {
				return edges;
			}
			const auto itemWidth = std::max(std::min(only->sizeHint().width(), width), only->minimumSize().width());
			const auto height    = height_at(*only, itemWidth);
			if (aPlace) {
				only->setGeometry(QRect{ area.x(), area.y(), itemWidth, height });
			}
			return height + edges;
		}
		const auto name     = Name->sizeHint();
		const auto controls = Controls->sizeHint();
		if (stacked_at(aRect.width())) {
			// The name above, the controls under it with the whole width.
			const auto nameWidth     = std::max(std::min(name.width(), width), Name->minimumSize().width());
			const auto nameHeight    = height_at(*Name, nameWidth);
			const auto controlsWidth = ControlsWhole ? std::max(std::min(width, controls.width()), controls_least()) : std::max(width, Controls->minimumSize().width());
			const auto below         = height_at(*Controls, controlsWidth);
			if (aPlace) {
				Name->setGeometry(QRect{ area.x(), area.y(), nameWidth, nameHeight });
				const auto left = ControlsTrailing ? area.x() + std::max(0, width - controlsWidth) : area.x();
				Controls->setGeometry(QRect{ left, area.y() + nameHeight + VerticalSpacing, controlsWidth, below });
			}
			return nameHeight + VerticalSpacing + below + edges;
		}
		// Side by side: the controls keep their width while the name can
		// give up its column; then they take what the name leaves.
		const auto nameWidth     = std::clamp(width - HorizontalSpacing - controls.width(), Name->minimumSize().width(), std::max(name.width(), Name->minimumSize().width()));
		const auto controlsWidth = std::min(width - nameWidth - HorizontalSpacing, controls.width());
		const auto controlsHigh  = height_at(*Controls, controlsWidth);
		// The name is as tall as the controls' first line, so its words stand
		// level with it.
		const auto nameHeight = std::max(height_at(*Name, nameWidth), std::min(controls.height(), controlsHigh));
		const auto height     = std::max(nameHeight, controlsHigh);
		if (aPlace) {
			Name->setGeometry(QRect{ area.x(), area.y(), nameWidth, nameHeight });
			const auto left = ControlsTrailing ? area.x() + width - controlsWidth : area.x() + nameWidth + HorizontalSpacing;
			Controls->setGeometry(QRect{ left, area.y(), controlsWidth, controlsHigh });
		}
		return height + edges;
	}
} // namespace bpr::qt::detail
