#ifndef BPR_TESTS_SUPPORT_CUT_CONTROLS_HPP
#define BPR_TESTS_SUPPORT_CUT_CONTROLS_HPP

/// \file
/// \brief Finds controls a window draws only part of.
///
/// \details The macOS style lays a push button, check box or radio button out
/// by a rect smaller than the one it paints. At the edge of a container with
/// no margin the container then cuts the rest: a button without its lower
/// edge, "Merge the base in" without its descenders. Fusion's two rects are
/// the same, so a course run offscreen passes; run this under Cocoa as well
/// (`BPR_NATIVE_LOOK=1`, native_look_startup.cpp).

#include "test_expectation.hpp"

#include <QAbstractButton>
#include <QAbstractScrollArea>
#include <QCheckBox>
#include <QImage>
#include <QPushButton>
#include <QRadioButton>
#include <QWidget>
#include <QtMath>

#include <algorithm>
#include <string>
#include <vector>

namespace bpr::tests {
	/// \brief What \p aControl itself paints, in its own coordinates: the
	/// bounds of its pixels that are not see-through.
	[[nodiscard]] inline auto painted_bounds(QWidget& aControl) -> QRect
	{
		const auto scale = std::max(2.0, aControl.devicePixelRatioF());
		auto       image = QImage{ QSize{ qCeil(aControl.width() * scale), qCeil(aControl.height() * scale) }, QImage::Format_ARGB32_Premultiplied };
		image.setDevicePixelRatio(scale);
		image.fill(Qt::transparent);
		aControl.render(&image, QPoint{ }, QRegion{ }, QWidget::RenderFlags{ });
		auto left = image.width(), top = image.height(), right = -1, bottom = -1;
		for (auto y = 0; y < image.height(); ++y) {
			for (auto x = 0; x < image.width(); ++x) {
				// The macOS style paints a push button's face at an opacity of
				// 20 of 255; anything fainter than half that is no edge.
				if (image.pixelColor(x, y).alpha() < 10) {
					continue;
				}
				left   = std::min(left, x);
				right  = std::max(right, x);
				top    = std::min(top, y);
				bottom = std::max(bottom, y);
			}
		}
		if (right < 0) {
			return { };
		}
		return QRect{ QPoint{ qCeil(left / scale), qCeil(top / scale) }, QPoint{ qFloor((right + 1) / scale) - 1, qFloor((bottom + 1) / scale) - 1 } };
	}

	/// \brief Every shown push button, check box and radio button of \p aRoot
	/// that a widget it stands in cuts, or that is squeezed below the height
	/// it asks for; one line each, empty when all are whole.
	/// \details A scroll area's viewport may cut what is scrolled past it, so
	/// the walk stops there.
	[[nodiscard]] inline auto cut_controls(QWidget& aRoot) -> std::vector<std::string>
	{
		auto cut = std::vector<std::string>{ };
		for (auto* const control : aRoot.findChildren<QAbstractButton*>()) {
			// A dialog the window owns is a window of its own.
			if (control->window() != aRoot.window() || !control->isVisibleTo(&aRoot) || (qobject_cast<QPushButton*>(control) == nullptr && qobject_cast<QCheckBox*>(control) == nullptr && qobject_cast<QRadioButton*>(control) == nullptr)) {
				continue;
			}
			const auto named = control->objectName().toStdString() + " \"" + control->text().toStdString() + '"';
			const auto asked = std::min(control->minimumSizeHint().height(), control->maximumHeight());
			// A pixel or two under its hint a control is still whole; a push
			// button the macOS style can no longer fit turns into a square one
			// with its letters cut.
			if (control->height() + 2 < asked) {
				cut.push_back(named + " is " + std::to_string(control->height()) + " high and asks for " + std::to_string(asked));
				continue;
			}
			const auto painted = painted_bounds(*control);
			if (painted.isEmpty()) {
				continue;
			}
			for (auto* holder = control->parentWidget(); holder != nullptr; holder = holder->parentWidget()) {
				const auto* const area = qobject_cast<QAbstractScrollArea*>(holder->parentWidget());
				if (area != nullptr && area->viewport() == holder) {
					break;
				}
				const auto within = QRect{ control->mapTo(holder, painted.topLeft()), painted.size() };
				if (!holder->rect().contains(within)) {
					const auto room = holder->rect();
					cut.push_back(named + " paints " + std::to_string(within.left()) + ',' + std::to_string(within.top()) + " to " + std::to_string(within.right()) + ',' + std::to_string(within.bottom())
								  + " in " + holder->metaObject()->className() + ' ' + holder->objectName().toStdString() + ", which is " + std::to_string(room.width()) + " by " + std::to_string(room.height()));
					break;
				}
				if (holder == &aRoot) {
					break;
				}
			}
		}
		return cut;
	}

	/// \brief Holds \p aRoot to having no cut control, naming every one.
	inline void expect_whole_controls(QWidget& aRoot, const std::string& aWhere)
	{
		auto       message = aWhere + " draws every button, check box and radio button whole";
		const auto cut     = cut_controls(aRoot);
		for (const auto& line : cut) {
			message += "\n  " + line;
		}
		expect(cut.empty(), message);
	}
} // namespace bpr::tests

#endif
