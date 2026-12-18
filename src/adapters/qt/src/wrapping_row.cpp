#include "wrapping_row.hpp"

#include <QMargins>
#include <QRect>
#include <QWidget>

#include <algorithm>
#include <cstddef>
#include <vector>

namespace bpr::qt::detail {
	namespace {
		struct placed
		{
			QLayoutItem* Item = nullptr;
			QRect        Box;
			int          Row = 0;
		};

		[[nodiscard]] auto expands(const QLayoutItem& aItem) -> bool { return (aItem.expandingDirections() & Qt::Horizontal) != 0; }

		[[nodiscard]] auto height_at(const QLayoutItem& aItem, const int aWidth) -> int
		{
			return aItem.hasHeightForWidth() ? aItem.heightForWidth(aWidth) : aItem.sizeHint().height();
		}

		/// What a widget paints outside the rect it is laid out by. The macOS
		/// style lays a push button out by its bezel and paints its shadow
		/// below that ([[BPR-2692]]); a widget item's geometry is that layout
		/// rect, its widget's the whole one.
		[[nodiscard]] auto overhang(const QLayoutItem& aItem) -> QMargins
		{
			const auto* const widget = aItem.widget();
			if (widget == nullptr) {
				return { };
			}
			const auto laid  = aItem.geometry();
			const auto whole = widget->geometry();
			return QMargins{ std::max(laid.left() - whole.left(), 0), std::max(laid.top() - whole.top(), 0), std::max(whole.right() - laid.right(), 0), std::max(whole.bottom() - laid.bottom(), 0) };
		}
	} // namespace

	wrapping_row::wrapping_row(QWidget* const aParent, const int aHorizontalSpacing, const int aVerticalSpacing)
		: QLayout{ aParent }
		, HorizontalSpacing{ aHorizontalSpacing }
		, VerticalSpacing{ aVerticalSpacing }
	{
		setContentsMargins(0, 0, 0, 0);
	}

	wrapping_row::~wrapping_row()
	{
		while (auto* const item = takeAt(0)) {
			delete item;
		}
	}

	void wrapping_row::set_last_trails(const bool aTrails)
	{
		if (LastTrails != aTrails) {
			LastTrails = aTrails;
			invalidate();
		}
	}

	void wrapping_row::set_expanders_yield(const bool aYield)
	{
		if (ExpandersYield != aYield) {
			ExpandersYield = aYield;
			invalidate();
		}
	}

	void wrapping_row::addItem(QLayoutItem* const aItem) { Items.push_back(aItem); }

	auto wrapping_row::count() const -> int { return static_cast<int>(Items.size()); }

	auto wrapping_row::itemAt(const int aIndex) const -> QLayoutItem* { return aIndex >= 0 && aIndex < Items.size() ? Items.at(aIndex) : nullptr; }

	auto wrapping_row::takeAt(const int aIndex) -> QLayoutItem* { return aIndex >= 0 && aIndex < Items.size() ? Items.takeAt(aIndex) : nullptr; }

	auto wrapping_row::expandingDirections() const -> Qt::Orientations { return { }; }

	auto wrapping_row::hasHeightForWidth() const -> bool { return true; }

	auto wrapping_row::heightForWidth(const int aWidth) const -> int { return arrange(QRect{ 0, 0, aWidth, 0 }, false); }

	auto wrapping_row::effective_margins() const -> QMargins
	{
		// A box layout makes the same room on macOS: a row of buttons at the
		// edge of a container with no margin is otherwise cut where each
		// paints past its layout rect, "Check Again" without its lower edge.
		auto margins = contentsMargins();
		for (const auto* const item : Items) {
			if (!item->isEmpty()) {
				const auto over = overhang(*item);
				margins         = QMargins{ std::max(margins.left(), over.left()), std::max(margins.top(), over.top()), std::max(margins.right(), over.right()), std::max(margins.bottom(), over.bottom()) };
			}
		}
		return margins;
	}

	auto wrapping_row::minimumSize() const -> QSize
	{
		auto size = QSize{ };
		for (const auto* const item : Items) {
			if (!item->isEmpty()) {
				size = size.expandedTo(item->minimumSize());
			}
		}
		const auto margins = effective_margins();
		return size + QSize{ margins.left() + margins.right(), margins.top() + margins.bottom() };
	}

	auto wrapping_row::sizeHint() const -> QSize
	{
		auto width  = 0;
		auto height = 0;
		auto shown  = 0;
		for (const auto* const item : Items) {
			if (!item->isEmpty()) {
				width += item->sizeHint().width();
				height = std::max(height, item->sizeHint().height());
				++shown;
			}
		}
		const auto margins = effective_margins();
		return QSize{ width + (std::max(shown, 1) - 1) * HorizontalSpacing + margins.left() + margins.right(), height + margins.top() + margins.bottom() };
	}

	void wrapping_row::setGeometry(const QRect& aRect)
	{
		QLayout::setGeometry(aRect);
		arrange(aRect, true);
	}

	auto wrapping_row::arrange(const QRect& aRect, const bool aPlace) const -> int
	{
		const auto margins = effective_margins();
		const auto area    = aRect.marginsRemoved(margins);
		const auto width   = std::max(area.width(), 0);
		auto       items   = std::vector<placed>{ };
		auto       natural = 0;
		auto       least   = 0;
		auto       grow    = 0;
		for (auto* const item : Items) {
			if (!item->isEmpty()) {
				const auto spacing = items.empty() ? 0 : HorizontalSpacing;
				natural += spacing + item->sizeHint().width();
				least += spacing + (expands(*item) ? item->minimumSize().width() : item->sizeHint().width());
				grow += expands(*item) ? 1 : 0;
				items.push_back({ .Item = item });
			}
		}
		// The width an item asks for on one row: its hint, or, when the hints
		// do not fit and the expanding items yield first, an expanding item's
		// minimum.
		const auto yielding = ExpandersYield && natural > width && least <= width;
		const auto asked    = [yielding](const QLayoutItem& aItem) {
			return yielding && expands(aItem) ? aItem.minimumSize().width() : aItem.sizeHint().width();
		};
		if (yielding) {
			natural = least;
		}
		if (items.empty()) {
			return margins.top() + margins.bottom();
		}

		if (natural <= width) {
			// One row: the space left over goes to the items that expand.
			auto spare = width - natural;
			auto x     = area.x();
			for (auto& entry : items) {
				auto itemWidth = asked(*entry.Item);
				if (expands(*entry.Item) && grow > 0) {
					const auto share = spare / grow;
					itemWidth += share;
					spare -= share;
					--grow;
				}
				entry.Box = QRect{ x, 0, itemWidth, height_at(*entry.Item, itemWidth) };
				x += itemWidth + HorizontalSpacing;
			}
			// Nothing took the space left over: it stands before the last.
			if (LastTrails && spare > 0) {
				items.back().Box.moveLeft(items.back().Box.x() + spare);
			}
		} else {
			// Wrapped: an item that expands takes a row of its own, and none
			// is wider than the row unless its own minimum is.
			auto x        = area.x();
			auto row      = 0;
			auto ownsNext = false;
			for (auto& entry : items) {
				const auto own       = expands(*entry.Item);
				const auto itemWidth = std::max(own ? width : std::min(entry.Item->sizeHint().width(), width), entry.Item->minimumSize().width());
				if (x > area.x() && (own || ownsNext || x + itemWidth > area.x() + width)) {
					++row;
					x = area.x();
				}
				entry.Box = QRect{ x, 0, itemWidth, height_at(*entry.Item, itemWidth) };
				entry.Row = row;
				x += itemWidth + HorizontalSpacing;
				ownsNext = own;
			}
			// The last ends its row, whether it shares it or has it alone.
			if (auto& last = items.back().Box; LastTrails && last.width() < width) {
				last.moveLeft(area.x() + width - last.width());
			}
		}

		// Each row is as tall as its tallest item; the others are centred in it.
		auto heights = std::vector<int>(static_cast<std::size_t>(items.back().Row) + 1U, 0);
		for (const auto& entry : items) {
			auto& height = heights[static_cast<std::size_t>(entry.Row)];
			height       = std::max(height, entry.Box.height());
		}
		auto tops = std::vector<int>(heights.size(), area.y());
		for (std::size_t index = 1U; index < heights.size(); ++index) {
			tops[index] = tops[index - 1U] + heights[index - 1U] + VerticalSpacing;
		}
		if (aPlace) {
			for (const auto& entry : items) {
				const auto row = static_cast<std::size_t>(entry.Row);
				// Centred on its row, unless the item asks for the row's top
				// (`setAlignment(item, Qt::AlignTop)`).
				const auto atTop = entry.Item->alignment().testFlag(Qt::AlignTop);
				entry.Item->setGeometry(QRect{ entry.Box.x(), tops[row] + (atTop ? 0 : (heights[row] - entry.Box.height()) / 2), entry.Box.width(), entry.Box.height() });
			}
		}
		return tops.back() + heights.back() - area.y() + margins.top() + margins.bottom();
	}
} // namespace bpr::qt::detail
