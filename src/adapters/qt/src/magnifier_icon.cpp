#include "magnifier_icon.hpp"

#include <QColor>
#include <QPainter>
#include <QPen>
#include <QPixmap>
#include <QPointF>
#include <QSize>

namespace bpr::qt::detail {
	auto magnifier_icon(const QColor& aInk) -> QIcon
	{
		auto icon = QIcon{ };
		for (const auto logical : { 14, 16 }) {
			for (const auto scale : { 1.0, 1.25, 1.5, 2.0 }) {
				auto pixmap = QPixmap{ QSize{ logical, logical } * scale };
				pixmap.setDevicePixelRatio(scale);
				pixmap.fill(Qt::transparent);
				auto painter = QPainter{ &pixmap };
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto unit = logical / 16.0;
				auto       pen  = QPen{ aInk, 1.5 * unit };
				pen.setCapStyle(Qt::RoundCap);
				painter.setPen(pen);
				painter.drawEllipse(QPointF{ 6.75 * unit, 6.75 * unit }, 4.5 * unit, 4.5 * unit);
				painter.drawLine(QPointF{ 10.2 * unit, 10.2 * unit }, QPointF{ 13.75 * unit, 13.75 * unit });
				painter.end();
				icon.addPixmap(pixmap);
			}
		}
		return icon;
	}
} // namespace bpr::qt::detail
