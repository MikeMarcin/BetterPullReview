#include "conversation_glyphs.hpp"

#include "painted_glyph_icon.hpp"

#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPen>
#include <QPixmap>

#include <array>
#include <cmath>
#include <utility>

namespace bpr::qt {
	namespace {
		constexpr qreal glyph_grid = 24.0;
		constexpr qreal glyph_pen  = 1.9;

		void dot(QPainter& aPainter, const QPointF aCentre, const qreal aRadius)
		{
			// [[BPR-1337]]. The ink is the pen's, read before the pen is put
			// down; read after, it was black, and a dot vanished in dark themes.
			const auto ink = aPainter.pen().color();
			aPainter.save();
			aPainter.setPen(Qt::NoPen);
			aPainter.setBrush(ink);
			aPainter.drawEllipse(aCentre, aRadius, aRadius);
			aPainter.restore();
		}

		void polyline(QPainter& aPainter, std::initializer_list<QPointF> aPoints)
		{
			auto path  = QPainterPath{ };
			auto first = true;
			for (const auto point : aPoints) {
				if (first) {
					path.moveTo(point);
					first = false;
				} else {
					path.lineTo(point);
				}
			}
			aPainter.drawPath(path);
		}

		void stroke(QPainter& aPainter, const conversation_glyph aGlyph)
		{
			switch (aGlyph) {
			case conversation_glyph::target:
				aPainter.drawEllipse(QPointF{ 12.0, 12.0 }, 6.5, 6.5);
				dot(aPainter, { 12.0, 12.0 }, 1.6);
				aPainter.drawLine(QPointF{ 12.0, 2.5 }, QPointF{ 12.0, 5.5 });
				aPainter.drawLine(QPointF{ 12.0, 18.5 }, QPointF{ 12.0, 21.5 });
				aPainter.drawLine(QPointF{ 2.5, 12.0 }, QPointF{ 5.5, 12.0 });
				aPainter.drawLine(QPointF{ 18.5, 12.0 }, QPointF{ 21.5, 12.0 });
				break;
			case conversation_glyph::resolve:
			case conversation_glyph::resolved:
				aPainter.drawEllipse(QPointF{ 12.0, 12.0 }, 8.5, 8.5);
				polyline(aPainter, { { 8.3, 12.3 }, { 10.8, 14.8 }, { 15.8, 9.4 } });
				break;
			case conversation_glyph::unresolve:
				aPainter.drawEllipse(QPointF{ 12.0, 12.0 }, 8.5, 8.5);
				aPainter.drawLine(QPointF{ 9.0, 9.0 }, QPointF{ 15.0, 15.0 });
				aPainter.drawLine(QPointF{ 15.0, 9.0 }, QPointF{ 9.0, 15.0 });
				break;
			case conversation_glyph::read:
				polyline(aPainter, { { 2.5, 12.5 }, { 6.1, 16.1 }, { 13.0, 9.0 } });
				polyline(aPainter, { { 10.6, 16.1 }, { 11.4, 16.9 }, { 20.5, 8.0 } });
				break;
			case conversation_glyph::more:
				dot(aPainter, { 5.5, 12.0 }, 1.5);
				dot(aPainter, { 12.0, 12.0 }, 1.5);
				dot(aPainter, { 18.5, 12.0 }, 1.5);
				break;
			case conversation_glyph::collapse:
			case conversation_glyph::up:
				polyline(aPainter, { { 6.0, 14.5 }, { 12.0, 8.5 }, { 18.0, 14.5 } });
				break;
			case conversation_glyph::down:
				polyline(aPainter, { { 6.0, 9.5 }, { 12.0, 15.5 }, { 18.0, 9.5 } });
				break;
			case conversation_glyph::reply: {
				polyline(aPainter, { { 9.5, 7.0 }, { 5.0, 11.5 }, { 9.5, 16.0 } });
				auto tail = QPainterPath{ };
				tail.moveTo(5.0, 11.5);
				tail.lineTo(14.0, 11.5);
				tail.arcTo(QRectF{ 9.0, 11.5, 10.0, 10.0 }, 90.0, -90.0);
				tail.lineTo(19.0, 18.0);
				aPainter.drawPath(tail);
				break;
			}
			case conversation_glyph::send: {
				auto plane = QPainterPath{ };
				plane.moveTo(4.0, 11.8);
				plane.lineTo(20.0, 4.5);
				plane.lineTo(13.8, 20.0);
				plane.lineTo(11.1, 13.5);
				plane.closeSubpath();
				aPainter.drawPath(plane);
				aPainter.drawLine(QPointF{ 11.1, 13.5 }, QPointF{ 20.0, 4.5 });
				break;
			}
			case conversation_glyph::lock: {
				aPainter.drawRoundedRect(QRectF{ 5.5, 11.0, 13.0, 9.0 }, 2.0, 2.0);
				auto shackle = QPainterPath{ };
				shackle.moveTo(8.5, 11.0);
				shackle.lineTo(8.5, 8.0);
				shackle.arcTo(QRectF{ 8.5, 4.5, 7.0, 7.0 }, 180.0, -180.0);
				shackle.lineTo(15.5, 11.0);
				aPainter.drawPath(shackle);
				break;
			}
			case conversation_glyph::computer:
				aPainter.drawRoundedRect(QRectF{ 3.5, 4.5, 17.0, 11.5 }, 1.5, 1.5);
				aPainter.drawLine(QPointF{ 12.0, 16.0 }, QPointF{ 12.0, 19.5 });
				aPainter.drawLine(QPointF{ 7.5, 19.5 }, QPointF{ 16.5, 19.5 });
				break;
			case conversation_glyph::you: {
				aPainter.drawEllipse(QPointF{ 12.0, 8.5 }, 3.8, 3.8);
				auto shoulders = QPainterPath{ };
				shoulders.moveTo(4.5, 20.0);
				shoulders.cubicTo(4.5, 15.0, 8.0, 13.8, 12.0, 13.8);
				shoulders.cubicTo(16.0, 13.8, 19.5, 15.0, 19.5, 20.0);
				aPainter.drawPath(shoulders);
				break;
			}
			case conversation_glyph::layout_list:
				aPainter.drawLine(QPointF{ 4.5, 6.5 }, QPointF{ 19.5, 6.5 });
				aPainter.drawLine(QPointF{ 4.5, 12.0 }, QPointF{ 19.5, 12.0 });
				aPainter.drawLine(QPointF{ 4.5, 17.5 }, QPointF{ 19.5, 17.5 });
				break;
			case conversation_glyph::layout_cards:
				aPainter.drawRoundedRect(QRectF{ 4.5, 4.5, 15.0, 6.0 }, 1.8, 1.8);
				aPainter.drawRoundedRect(QRectF{ 4.5, 13.5, 15.0, 6.0 }, 1.8, 1.8);
				break;
			case conversation_glyph::filters:
				aPainter.drawLine(QPointF{ 4.0, 7.0 }, QPointF{ 20.0, 7.0 });
				aPainter.drawLine(QPointF{ 7.0, 12.0 }, QPointF{ 17.0, 12.0 });
				aPainter.drawLine(QPointF{ 10.0, 17.0 }, QPointF{ 14.0, 17.0 });
				break;
			case conversation_glyph::pin:
				// The head, its collar, and the needle, leaning as a pin
				// pressed into a board does.
				polyline(aPainter, { { 13.5, 3.5 }, { 20.5, 10.5 }, { 18.0, 11.0 }, { 14.5, 14.5 }, { 14.0, 17.5 }, { 6.5, 10.0 }, { 9.5, 9.5 }, { 13.0, 6.0 }, { 13.5, 3.5 } });
				aPainter.drawLine(QPointF{ 10.2, 13.8 }, QPointF{ 4.0, 20.0 });
				break;
			case conversation_glyph::bot:
				aPainter.drawRoundedRect(QRectF{ 5.0, 8.5, 14.0, 11.0 }, 3.0, 3.0);
				aPainter.drawLine(QPointF{ 12.0, 8.5 }, QPointF{ 12.0, 5.5 });
				dot(aPainter, { 12.0, 4.5 }, 1.3);
				dot(aPainter, { 9.5, 13.5 }, 1.4);
				dot(aPainter, { 14.5, 13.5 }, 1.4);
				aPainter.drawLine(QPointF{ 9.5, 16.8 }, QPointF{ 14.5, 16.8 });
				break;
			case conversation_glyph::file:
				polyline(aPainter, { { 14.0, 3.5 }, { 6.5, 3.5 }, { 6.5, 20.5 }, { 17.5, 20.5 }, { 17.5, 7.0 }, { 14.0, 3.5 }, { 14.0, 7.0 }, { 17.5, 7.0 } });
				break;
			case conversation_glyph::edit_refused: {
				// The pencil drawn smaller and a slash across it, against
				// its grain, so it reads as "no draft" at 16 px.
				auto pencil = QPainterPath{ };
				pencil.moveTo(5.5, 18.5);
				pencil.lineTo(8.5, 18.5);
				pencil.lineTo(17.5, 9.5);
				pencil.lineTo(14.5, 6.5);
				pencil.lineTo(5.5, 15.5);
				pencil.closeSubpath();
				aPainter.drawPath(pencil);
				aPainter.drawLine(QPointF{ 3.5, 3.5 }, QPointF{ 20.5, 20.5 });
				break;
			}
			case conversation_glyph::edit: {
				auto pencil = QPainterPath{ };
				pencil.moveTo(4.0, 20.0);
				pencil.lineTo(8.0, 20.0);
				pencil.lineTo(19.0, 9.0);
				pencil.lineTo(15.0, 5.0);
				pencil.lineTo(4.0, 16.0);
				pencil.closeSubpath();
				aPainter.drawPath(pencil);
				aPainter.drawLine(QPointF{ 13.5, 6.5 }, QPointF{ 17.5, 10.5 });
				break;
			}
			case conversation_glyph::trash:
				aPainter.drawLine(QPointF{ 5.0, 7.0 }, QPointF{ 19.0, 7.0 });
				polyline(aPainter, { { 10.0, 7.0 }, { 10.0, 4.5 }, { 14.0, 4.5 }, { 14.0, 7.0 } });
				polyline(aPainter, { { 7.0, 7.0 }, { 8.0, 20.0 }, { 16.0, 20.0 }, { 17.0, 7.0 } });
				break;
			case conversation_glyph::only_new:
				dot(aPainter, { 12.0, 12.0 }, 4.0);
				aPainter.drawEllipse(QPointF{ 12.0, 12.0 }, 8.5, 8.5);
				break;
			case conversation_glyph::hide_resolved:
				aPainter.drawEllipse(QPointF{ 12.0, 12.0 }, 8.5, 8.5);
				aPainter.drawLine(QPointF{ 8.0, 16.0 }, QPointF{ 16.0, 8.0 });
				break;
			case conversation_glyph::next_new:
				dot(aPainter, { 12.0, 7.0 }, 3.0);
				aPainter.drawLine(QPointF{ 12.0, 12.5 }, QPointF{ 12.0, 20.5 });
				polyline(aPainter, { { 8.5, 17.0 }, { 12.0, 20.5 }, { 15.5, 17.0 } });
				break;
			case conversation_glyph::source:
				polyline(aPainter, { { 7.5, 7.5 }, { 3.0, 12.0 }, { 7.5, 16.5 } });
				polyline(aPainter, { { 16.5, 7.5 }, { 21.0, 12.0 }, { 16.5, 16.5 } });
				aPainter.drawLine(QPointF{ 13.6, 5.5 }, QPointF{ 10.4, 18.5 });
				break;
			case conversation_glyph::rendered:
				aPainter.save();
				aPainter.setPen(QPen{ aPainter.pen().color(), glyph_pen + 0.9, Qt::SolidLine, Qt::RoundCap });
				aPainter.drawLine(QPointF{ 4.5, 6.5 }, QPointF{ 13.5, 6.5 });
				aPainter.restore();
				aPainter.drawLine(QPointF{ 4.5, 12.0 }, QPointF{ 19.5, 12.0 });
				aPainter.drawLine(QPointF{ 4.5, 17.5 }, QPointF{ 16.0, 17.5 });
				break;
			case conversation_glyph::copy:
				aPainter.drawRoundedRect(QRectF{ 8.5, 8.5, 11.0, 12.0 }, 2.0, 2.0);
				polyline(aPainter, { { 4.5, 16.0 }, { 4.5, 4.5 }, { 16.0, 4.5 } });
				break;
			case conversation_glyph::finder: {
				// The prototype's path: three posts, the reply line from the
				// first, and a lens over the fourth.
				aPainter.drawEllipse(QPointF{ 5.0, 6.0 }, 2.0, 2.0);
				aPainter.drawEllipse(QPointF{ 12.0, 6.0 }, 2.0, 2.0);
				aPainter.drawEllipse(QPointF{ 12.0, 17.0 }, 2.0, 2.0);
				aPainter.drawLine(QPointF{ 7.0, 6.0 }, QPointF{ 10.0, 6.0 });
				auto reply = QPainterPath{ };
				reply.moveTo(5.0, 8.0);
				reply.lineTo(5.0, 12.0);
				reply.arcTo(QRectF{ 5.0, 7.0, 10.0, 10.0 }, 180.0, 90.0);
				aPainter.drawPath(reply);
				aPainter.drawEllipse(QPointF{ 18.5, 17.5 }, 3.0, 3.0);
				aPainter.drawLine(QPointF{ 20.7, 19.7 }, QPointF{ 22.5, 21.5 });
				break;
			}
			case conversation_glyph::search:
				aPainter.drawEllipse(QPointF{ 10.5, 10.5 }, 6.0, 6.0);
				aPainter.drawLine(QPointF{ 15.0, 15.0 }, QPointF{ 20.0, 20.0 });
				break;
			case conversation_glyph::tag:
				polyline(aPainter, { { 3.5, 12.0 }, { 3.5, 4.5 }, { 11.0, 4.5 }, { 20.5, 14.0 }, { 13.0, 21.5 }, { 3.5, 12.0 } });
				dot(aPainter, { 7.6, 8.6 }, 1.3);
				break;
			case conversation_glyph::maximize:
				polyline(aPainter, { { 14.0, 4.5 }, { 19.5, 4.5 }, { 19.5, 10.0 } });
				polyline(aPainter, { { 19.5, 4.5 }, { 13.0, 11.0 } });
				polyline(aPainter, { { 10.0, 19.5 }, { 4.5, 19.5 }, { 4.5, 14.0 } });
				polyline(aPainter, { { 4.5, 19.5 }, { 11.0, 13.0 } });
				break;
			case conversation_glyph::minimize:
				polyline(aPainter, { { 19.5, 4.5 }, { 14.0, 10.0 } });
				polyline(aPainter, { { 14.0, 5.5 }, { 14.0, 10.0 }, { 18.5, 10.0 } });
				polyline(aPainter, { { 4.5, 19.5 }, { 10.0, 14.0 } });
				polyline(aPainter, { { 10.0, 18.5 }, { 10.0, 14.0 }, { 5.5, 14.0 } });
				break;
			case conversation_glyph::suggest:
				polyline(aPainter, { { 4.0, 20.0 }, { 8.0, 20.0 }, { 19.0, 9.0 }, { 15.0, 5.0 }, { 4.0, 16.0 }, { 4.0, 20.0 } });
				polyline(aPainter, { { 13.5, 6.5 }, { 17.5, 10.5 } });
				break;
			case conversation_glyph::comment:
				polyline(aPainter, { { 4.5, 6.0 }, { 19.5, 6.0 }, { 19.5, 16.0 }, { 11.0, 16.0 }, { 7.0, 19.5 }, { 7.0, 16.0 }, { 4.5, 16.0 }, { 4.5, 6.0 } });
				break;
			case conversation_glyph::clear_filters:
				polyline(aPainter, { { 3.5, 5.0 }, { 17.5, 5.0 }, { 12.0, 11.5 }, { 12.0, 17.0 }, { 9.0, 19.0 }, { 9.0, 11.5 }, { 3.5, 5.0 } });
				aPainter.drawLine(QPointF{ 15.5, 14.5 }, QPointF{ 20.5, 19.5 });
				aPainter.drawLine(QPointF{ 20.5, 14.5 }, QPointF{ 15.5, 19.5 });
				break;
			case conversation_glyph::warning: {
				auto triangle = QPainterPath{ };
				triangle.moveTo(12.0, 4.0);
				triangle.lineTo(20.5, 19.0);
				triangle.lineTo(3.5, 19.0);
				triangle.closeSubpath();
				aPainter.drawPath(triangle);
				aPainter.drawLine(QPointF{ 12.0, 9.5 }, QPointF{ 12.0, 13.5 });
				dot(aPainter, { 12.0, 16.3 }, 1.1);
				break;
			}
			case conversation_glyph::dismiss:
				aPainter.drawLine(QPointF{ 7.0, 7.0 }, QPointF{ 17.0, 17.0 });
				aPainter.drawLine(QPointF{ 17.0, 7.0 }, QPointF{ 7.0, 17.0 });
				break;
			case conversation_glyph::react: {
				// [[BPR-1741]]. Add reaction: a face, as GitHub's, with
				// a small plus at its shoulder.
				aPainter.drawArc(QRectF{ 2.5, 4.5, 16.0, 16.0 }, 75 * 16, 300 * 16);
				dot(aPainter, { 7.6, 10.6 }, 1.2);
				dot(aPainter, { 13.4, 10.6 }, 1.2);
				auto smile = QPainterPath{ };
				smile.moveTo(6.6, 14.2);
				smile.quadTo(10.5, 18.0, 14.4, 14.2);
				aPainter.drawPath(smile);
				aPainter.drawLine(QPointF{ 19.0, 2.5 }, QPointF{ 19.0, 9.5 });
				aPainter.drawLine(QPointF{ 15.5, 6.0 }, QPointF{ 22.5, 6.0 });
				break;
			}
			}
		}

		[[nodiscard]] auto disabled_ink(const QPalette& aPalette) -> QColor
		{
			auto ink = aPalette.color(QPalette::Disabled, QPalette::ButtonText);
			if (ink == aPalette.color(QPalette::Active, QPalette::ButtonText)) {
				ink.setAlphaF(0.4F);
			}
			return ink;
		}

		[[nodiscard]] auto icon_of(const conversation_glyph aGlyph, const QColor& aInk, const QColor& aDisabled) -> QIcon
		{
			// [[BPR-1296]]. Painted at the size and scale the button asks for.
			return painted_glyph_icon([aGlyph](QPainter& aPainter, const qreal aSide, const QColor& aGlyphInk) { paint_conversation_glyph(aPainter, QRectF{ 0.0, 0.0, aSide, aSide }, aGlyph, aGlyphInk); },
									  aInk, aDisabled);
		}
	} // namespace

	void paint_conversation_glyph(QPainter& aPainter, const QRectF& aBox, const conversation_glyph aGlyph, const QColor& aInk)
	{
		aPainter.save();
		aPainter.setRenderHint(QPainter::Antialiasing, true);
		aPainter.translate(aBox.topLeft());
		const auto unit = std::min(aBox.width(), aBox.height()) / glyph_grid;
		aPainter.scale(unit, unit);
		auto pen = QPen{ aInk };
		pen.setWidthF(glyph_pen);
		pen.setCapStyle(Qt::RoundCap);
		pen.setJoinStyle(Qt::RoundJoin);
		aPainter.setPen(pen);
		aPainter.setBrush(Qt::NoBrush);
		stroke(aPainter, aGlyph);
		aPainter.restore();
	}

	auto conversation_icon(const conversation_glyph aGlyph, const QPalette& aPalette) -> QIcon
	{
		return icon_of(aGlyph, aPalette.color(QPalette::Active, QPalette::ButtonText), disabled_ink(aPalette));
	}

	auto conversation_icon(const conversation_glyph aGlyph, const QColor& aInk) -> QIcon
	{
		auto disabled = aInk;
		disabled.setAlphaF(0.4F);
		return icon_of(aGlyph, aInk, disabled);
	}
} // namespace bpr::qt
