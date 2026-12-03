#include "zoom_pill.hpp"

#include <QApplication>
#include <QColor>
#include <QFontMetricsF>
#include <QPainter>
#include <QPalette>
#include <QPen>
#include <QRectF>

#include <algorithm>
#include <cmath>

namespace bpr::qt {
	zoom_pill::zoom_pill(QWidget* const aParent)
		: QWidget{ aParent }
	{
		setObjectName(QStringLiteral("diffCodeZoomIndicator"));
		setAttribute(Qt::WA_TransparentForMouseEvents);
		setFocusPolicy(Qt::NoFocus);
		hide();
	}

	void zoom_pill::set_subject(const QString& aSubject)
	{
		Subject = aSubject;
	}

	void zoom_pill::set_zoom(const QString& aPercent, const QString& aSize)
	{
		Percent = aPercent;
		Size    = aSize;
		setAccessibleName(QStringLiteral("%1 %2, %3").arg(Subject, Percent, Size));
		const auto fonts = pill_fonts();
		const auto width = QFontMetricsF{ fonts.first }.horizontalAdvance(Percent)
			+ gap + QFontMetricsF{ fonts.second }.horizontalAdvance(Size);
		const auto height = std::max(QFontMetricsF{ fonts.first }.height(), QFontMetricsF{ fonts.second }.height());
		resize(static_cast<int>(std::ceil(width + 2.0 * inset_x)), static_cast<int>(std::ceil(height + 2.0 * inset_y)));
		update();
	}

	auto zoom_pill::percent_text() const -> const QString& { return Percent; }

	auto zoom_pill::size_text() const -> const QString& { return Size; }

	void zoom_pill::paintEvent(QPaintEvent*)
	{
		auto painter = QPainter{ this };
		painter.setRenderHint(QPainter::Antialiasing);
		const auto box  = QRectF{ rect() }.adjusted(0.5, 0.5, -0.5, -0.5);
		auto       fill = palette().color(QPalette::Window);
		fill.setAlpha(242);
		auto edge = palette().color(QPalette::WindowText);
		edge.setAlpha(48);
		painter.setPen(QPen{ edge, 1.0 });
		painter.setBrush(fill);
		painter.drawRoundedRect(box, box.height() / 2.0, box.height() / 2.0);
		const auto fonts = pill_fonts();
		const auto text  = box.adjusted(inset_x, 0.0, -inset_x, 0.0);
		painter.setFont(fonts.first);
		painter.setPen(palette().color(QPalette::WindowText));
		painter.drawText(text, Qt::AlignVCenter | Qt::AlignLeft, Percent);
		const auto after = QFontMetricsF{ fonts.first }.horizontalAdvance(Percent) + gap;
		// The window's own text colour for both, not the placeholder
		// grey: the reader zooming may be the reader who needs contrast.
		painter.setFont(fonts.second);
		painter.drawText(text.adjusted(after, 0.0, 0.0, 0.0), Qt::AlignVCenter | Qt::AlignLeft, Size);
	}

	auto zoom_pill::pill_fonts() -> std::pair<QFont, QFont>
	{
		auto size = QApplication::font();
		size.setFeature(QFont::Tag{ "tnum" }, 1U);
		auto percent = size;
		percent.setWeight(QFont::DemiBold);
		percent.setPointSizeF(size.pointSizeF() * 1.35);
		return { percent, size };
	}
} // namespace bpr::qt
