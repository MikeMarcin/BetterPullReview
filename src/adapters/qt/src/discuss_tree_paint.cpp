#include "discuss_tree_paint.hpp"

#include "conversation_open_card.hpp"

#include <QPainter>
#include <QPainterPath>
#include <QPen>

#include <algorithm>
#include <cmath>

namespace bpr::qt {
	namespace {
		/// The rails' stroke: 2px, square-ended, centred on the rail.
		constexpr int stroke = 2;

		[[nodiscard]] auto mix(const QColor& aFrom, const QColor& aTo, const qreal aAmount) -> QColor
		{
			const auto blend = [aAmount](const int aA, const int aB) {
				return static_cast<int>(std::lround(aA + (aB - aA) * aAmount));
			};
			return QColor{ blend(aFrom.red(), aTo.red()), blend(aFrom.green(), aTo.green()), blend(aFrom.blue(), aTo.blue()) };
		}

		void straight(QPainter& aPainter, const int aCentre, const int aTop, const int aBottom, const QColor& aColour)
		{
			if (aBottom > aTop) {
				aPainter.fillRect(QRect{ aCentre - stroke / 2, aTop, stroke, aBottom - aTop }, aColour);
			}
		}

		/// Down the rail from \p aTop to a quarter circle, then across to
		/// 2px short of the leaf's avatar, on the avatar's centre.
		void elbow(QPainter& aPainter, const int aCentre, const int aTop, const int aCentreY, const discuss_tree_metrics& aMetrics, const QColor& aColour)
		{
			const auto x      = static_cast<qreal>(aCentre);
			const auto y      = static_cast<qreal>(aCentreY);
			const auto radius = static_cast<qreal>(aMetrics.Radius);
			const auto end    = x + aMetrics.Indent - aMetrics.Avatar / 2.0 - 2.0;
			auto       path   = QPainterPath{ QPointF{ x, static_cast<qreal>(aTop) } };
			path.lineTo(x, y - radius);
			path.arcTo(QRectF{ x, y - 2.0 * radius, 2.0 * radius, 2.0 * radius }, 180.0, 90.0);
			path.lineTo(end, y);
			aPainter.setBrush(Qt::NoBrush);
			aPainter.setPen(QPen{ aColour, static_cast<qreal>(stroke), Qt::SolidLine, Qt::FlatCap, Qt::MiterJoin });
			aPainter.drawPath(path);
		}
	}

	auto discuss_tree_colours_of(const note_colours& aColours) -> discuss_tree_colours
	{
		// The mockup's tokens, read as the notes' roles: the rail is the
		// stronger rule, the lit branch the selection blue, the bead the
		// second ink with a minus in the page's ground.
		return discuss_tree_colours{
			.Rail       = aColours.Rule2,
			.RailHover  = mix(aColours.Ink, aColours.Panel, aColours.Dark ? 0.56 : 0.5),
			.Lit        = aColours.Signal,
			.Bead       = aColours.Ink2,
			.BeadMark   = aColours.Panel,
			.Hover      = aColours.Hover,
			.CountHover = mix(aColours.Panel, aColours.Ink, aColours.Dark ? 0.08 : 0.07),
			.PillHover  = mix(aColours.Panel, aColours.New, aColours.Dark ? 0.2 : 0.12),
			.CodeGround = mix(aColours.Panel, aColours.Ink, aColours.Dark ? 0.1 : 0.06),
			.New        = aColours.New,
		};
	}

	void paint_discuss_tree_line(QPainter& aPainter, const core::discuss_tree_line& aLine, const int aLeft, const int aTop, const int aBottom, const discuss_tree_metrics& aMetrics,
								 const discuss_tree_colours& aColours, const std::optional<std::size_t> aHoveredRail)
	{
		aPainter.save();
		aPainter.setRenderHint(QPainter::Antialiasing, true);
		const auto centreY = aTop + aMetrics.Top + aMetrics.Avatar / 2;
		const auto own     = discuss_tree_centre(aLeft, aLine.Column, aMetrics);
		// Two passes: every stroke grey (the hovered rail darker), then the
		// lit ones over them. A hovered rail is never drawn lit.
		for (const auto lit : { false, true }) {
			for (const auto& cell : aLine.Cells) {
				const auto hovered = aHoveredRail == cell.Rail && !cell.Stub;
				if (lit && hovered) {
					continue;
				}
				const auto colour = lit ? aColours.Lit : hovered ? aColours.RailHover
																 : aColours.Rail;
				const auto x      = discuss_tree_centre(aLeft, cell.Column, aMetrics);
				if (cell.Piece != core::discuss_rail_piece::elbow && (!lit || cell.StraightLit)) {
					straight(aPainter, x, aTop, aBottom, colour);
				}
				if (cell.Piece != core::discuss_rail_piece::pass && (!lit || cell.ElbowLit)) {
					elbow(aPainter, x, aTop, centreY, aMetrics, colour);
				}
			}
			if (aLine.Stem && aLine.Kind == core::discuss_tree_line_kind::post && (!lit || aLine.StemLit)) {
				const auto hovered = aHoveredRail == aLine.Post && aLine.Folds;
				if (!(lit && hovered)) {
					straight(aPainter, own, aTop + aMetrics.Top + aMetrics.Avatar + 2, aBottom, lit ? aColours.Lit : hovered ? aColours.RailHover
																															 : aColours.Rail);
				}
			}
		}
		aPainter.restore();
	}

	void paint_discuss_tree_ring(QPainter& aPainter, const QRect& aAvatar, const discuss_tree_metrics& aMetrics, const discuss_tree_colours& aColours)
	{
		aPainter.save();
		aPainter.setRenderHint(QPainter::Antialiasing, true);
		aPainter.setBrush(Qt::NoBrush);
		aPainter.setPen(QPen{ aColours.Lit, static_cast<qreal>(stroke) });
		const auto centre = QRectF{ aAvatar }.center();
		aPainter.drawEllipse(centre, static_cast<qreal>(aMetrics.Ring), static_cast<qreal>(aMetrics.Ring));
		aPainter.restore();
	}

	void paint_discuss_tree_bead(QPainter& aPainter, const QRect& aBead, const bool aPlus, const QColor& aFill, const QColor& aMark)
	{
		aPainter.save();
		aPainter.setRenderHint(QPainter::Antialiasing, true);
		aPainter.setPen(Qt::NoPen);
		aPainter.setBrush(aFill);
		aPainter.drawEllipse(QRectF{ aBead });
		// A 6 by 2 minus, and for a plus its 2 by 6 upright too.
		const auto centre = QRectF{ aBead }.center();
		aPainter.fillRect(QRectF{ centre.x() - 3.0, centre.y() - 1.0, 6.0, 2.0 }, aMark);
		if (aPlus) {
			aPainter.fillRect(QRectF{ centre.x() - 1.0, centre.y() - 3.0, 2.0, 6.0 }, aMark);
		}
		aPainter.restore();
	}

	auto discuss_tree_bead_rect(const int aCentre, const int aPostBottom, const discuss_tree_metrics& aMetrics) -> QRect
	{
		return QRect{ aCentre - 6, aPostBottom + aMetrics.BeadTop, 12, 12 };
	}

	auto discuss_tree_rail_hit(const int aCentre, const int aTop, const int aBottom) -> QRect
	{
		return QRect{ aCentre - 8, aTop, 16, std::max(0, aBottom - aTop) };
	}
}
