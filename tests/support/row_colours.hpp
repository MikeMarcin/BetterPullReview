#ifndef BPR_TESTS_SUPPORT_ROW_COLOURS_HPP
#define BPR_TESTS_SUPPORT_ROW_COLOURS_HPP

/// \file
/// \brief Finds list rows that lose a colour when they are selected.
///
/// \details Qt draws a selected item's text in `HighlightedText` whatever
/// colour it was given, so a green +8 turns white on a chosen row, and each
/// list that forgot to say otherwise was found by eye. This paints every row
/// of every list of a window both ways and names the ones that had green, red,
/// amber or violet at rest and have lost it selected. The fix is `row_ink`
/// (`bpr/qt/selected_row_ink.hpp`).

#include "test_expectation.hpp"

#include <QAbstractItemDelegate>
#include <QAbstractItemModel>
#include <QAbstractItemView>
#include <QHeaderView>
#include <QImage>
#include <QPainter>
#include <QStyleOptionViewItem>

#include <algorithm>
#include <array>
#include <string>
#include <utility>
#include <vector>

namespace bpr::tests {
	/// \brief How many pixels of \p aImage are green, red, amber and violet, in
	/// that order. Blue is left out: it is the selection's own colour.
	[[nodiscard]] inline auto state_hues(const QImage& aImage) -> std::array<int, 4>
	{
		auto hues = std::array<int, 4>{ };
		for (auto y = 0; y < aImage.height(); ++y) {
			for (auto x = 0; x < aImage.width(); ++x) {
				const auto colour = aImage.pixelColor(x, y);
				const auto spread = std::max({ colour.red(), colour.green(), colour.blue() }) - std::min({ colour.red(), colour.green(), colour.blue() });
				if (spread < 50) {
					continue;
				}
				const auto hue = colour.hsvHue();
				if (hue >= 95 && hue <= 160) {
					++hues[0];
				} else if (hue <= 15 || hue >= 345) {
					++hues[1];
				} else if (hue >= 28 && hue <= 50) {
					++hues[2];
				} else if (hue >= 245 && hue <= 300) {
					++hues[3];
				}
			}
		}
		return hues;
	}

	/// \brief One cell of \p aView as its own delegate paints it.
	[[nodiscard]] inline auto painted_cell(QAbstractItemView& aView, const QModelIndex& aIndex, const bool aSelected) -> QImage
	{
		const auto shown  = aView.visualRect(aIndex);
		const auto size   = shown.isEmpty() ? QSize{ 420, 40 } : shown.size();
		auto       option = QStyleOptionViewItem{ };
		option.initFrom(&aView);
		option.widget                 = &aView;
		option.index                  = aIndex;
		option.font                   = aView.font();
		option.fontMetrics            = QFontMetrics{ option.font };
		option.rect                   = QRect{ QPoint{ }, size };
		option.decorationSize         = aView.iconSize().isValid() ? aView.iconSize() : QSize{ 16, 16 };
		option.decorationAlignment    = Qt::AlignCenter;
		option.displayAlignment       = Qt::AlignLeft | Qt::AlignVCenter;
		option.showDecorationSelected = true;
		option.state                  = QStyle::State_Enabled | QStyle::State_Active | (aSelected ? QStyle::State_Selected : QStyle::State_None);
		auto image                    = QImage{ size * 2, QImage::Format_ARGB32_Premultiplied };
		image.setDevicePixelRatio(2.0);
		image.fill(aView.palette().color(QPalette::Active, QPalette::Base));
		auto painter = QPainter{ &image };
		aView.itemDelegateForIndex(aIndex)->paint(&painter, option, aIndex);
		return image;
	}

	/// \brief Every cell of every list under \p aRoot, shown or not, that has a
	/// state's colour at rest and loses it selected; one line each.
	/// \details A view that cannot be selected in has no selected row to lose
	/// a colour on.
	[[nodiscard]] inline auto lost_row_colours(QWidget& aRoot, int* const aColoured = nullptr) -> std::vector<std::string>
	{
		auto lost  = std::vector<std::string>{ };
		auto views = aRoot.findChildren<QAbstractItemView*>();
		if (auto* const self = qobject_cast<QAbstractItemView*>(&aRoot)) {
			views.prepend(self);
		}
		constexpr auto rowsOfEach = 60;
		constexpr auto names      = std::array{ "green", "red", "amber", "violet" };
		for (auto* const view : views) {
			if (qobject_cast<QHeaderView*>(view) != nullptr || view->model() == nullptr || view->selectionMode() == QAbstractItemView::NoSelection) {
				continue;
			}
			auto pending = std::vector<QModelIndex>{ view->rootIndex() };
			auto rows    = 0;
			while (!pending.empty() && rows < rowsOfEach) {
				const auto parent = pending.back();
				pending.pop_back();
				for (auto row = 0; row < view->model()->rowCount(parent) && rows < rowsOfEach; ++row, ++rows) {
					pending.push_back(view->model()->index(row, 0, parent));
					for (auto column = 0; column < view->model()->columnCount(parent); ++column) {
						const auto index = view->model()->index(row, column, parent);
						if (!index.flags().testFlag(Qt::ItemIsSelectable)) {
							continue;
						}
						const auto rest   = state_hues(painted_cell(*view, index, false));
						const auto chosen = state_hues(painted_cell(*view, index, true));
						for (auto hue = std::size_t{ 0U }; hue < rest.size(); ++hue) {
							// A few stray pixels are an icon's edge, not a word.
							if (rest[hue] < 12) {
								continue;
							}
							if (aColoured != nullptr) {
								++*aColoured;
							}
							if (chosen[hue] * 4 < rest[hue]) {
								lost.push_back(view->objectName().toStdString() + " row " + std::to_string(row) + " column " + std::to_string(column) + " \"" + index.data().toString().toStdString() + "\" loses its " + names[hue]
											   + " when selected (" + std::to_string(rest[hue]) + " pixels, then " + std::to_string(chosen[hue]) + ")");
							}
						}
					}
				}
			}
		}
		return lost;
	}

	/// \brief Fails, naming each, when a list under \p aRoot loses a colour on
	/// a selected row, or when fewer than \p aAtLeast cells had one to lose.
	inline void expect_rows_keep_colours(QWidget& aRoot, const std::string& aWhere, const int aAtLeast = 1)
	{
		auto       coloured = 0;
		const auto lost     = lost_row_colours(aRoot, &coloured);
		auto       said     = aWhere + ": a selected row keeps its colours";
		for (const auto& line : lost) {
			said += "\n  " + line;
		}
		expect(lost.empty(), said);
		expect(coloured >= aAtLeast, aWhere + ": the rows checked hold a colour to keep, found " + std::to_string(coloured));
	}
} // namespace bpr::tests

#endif // BPR_TESTS_SUPPORT_ROW_COLOURS_HPP
