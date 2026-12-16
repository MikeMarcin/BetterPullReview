#include "bpr/qt/workbench_strip.hpp"

#include "bpr/qt/epoch_line.hpp"
#include "bpr/qt/keyboard_focus_ring.hpp"
#include "bpr/qt/keyboard_shortcuts.hpp"

#include "conversation_glyphs.hpp"
#include "painted_glyph_icon.hpp"

#include <QAbstractButton>
#include <QAction>
#include <QActionEvent>
#include <QColor>
#include <QCoreApplication>
#include <QEvent>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPixmap>
#include <QRectF>
#include <QStyle>
#include <QStyleOption>
#include <QStyleOptionToolButton>
#include <QToolButton>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <initializer_list>
#include <utility>

namespace bpr::qt {
	namespace {
		/// \brief [[BPR-1129]]. The amber of my last review's tick on the line,
		/// which a button's mark repeats.
		[[nodiscard]] auto mark_colour() -> QColor
		{
			return QColor{ 0xD2, 0x99, 0x22 };
		}

		/// \brief [[BPR-1129]]. The pill a badge count is drawn in.
		constexpr int badge_height  = 14;
		constexpr int badge_padding = 4;
		constexpr int badge_gap     = 4;

		[[nodiscard]] auto badge_text(const QWidget* const aWidget) -> QString
		{
			return aWidget == nullptr ? QString{ } : aWidget->property(strip_style::badge_property).toString();
		}

		[[nodiscard]] auto badge_width(const QFontMetrics& aMetrics, const QString& aText) -> int
		{
			return aText.isEmpty() ? 0 : std::max(badge_height, aMetrics.horizontalAdvance(aText) + 2 * badge_padding);
		}

		/// \brief The ink a disabled strip control keeps.
		///
		/// \details The accepted design says nothing in the strip may read as
		/// disabled, which the owner meant as "not washed out". The composed
		/// appearance profile already derives a disabled button text that
		/// keeps a readable contrast on every variant, and the appearance
		/// tests pin that the navigation icons paint exactly that colour, so
		/// the strip uses it rather than inventing a second disabled ink.
		constexpr int soft_fill_alpha = 56;
		/// [[BPR-1700]]. A lead button's edge: the accent, softened.
		constexpr int lead_edge_alpha = 150;

		[[nodiscard]] auto disabled_ink(const QPalette& aPalette) -> QColor
		{
			return aPalette.color(QPalette::Disabled, QPalette::ButtonText);
		}

		[[nodiscard]] auto soft_fill(QColor aAccent) -> QColor
		{
			aAccent.setAlpha(soft_fill_alpha);
			return aAccent;
		}

		/// \brief Strokes one glyph in a 24-unit box.
		void stroke_glyph(QPainter& aPainter, const strip_glyph aGlyph)
		{
			const auto chevron = [&aPainter](const qreal aX, const bool aLeft) {
				auto path = QPainterPath{ };
				path.moveTo(aLeft ? aX + 5.0 : aX, 6.0);
				path.lineTo(aLeft ? aX : aX + 5.0, 12.0);
				path.lineTo(aLeft ? aX + 5.0 : aX, 18.0);
				aPainter.drawPath(path);
			};
			switch (aGlyph) {
			case strip_glyph::files_drawer:
				aPainter.drawRect(QRectF{ 4.0, 5.0, 16.0, 14.0 });
				aPainter.drawLine(QPointF{ 9.0, 5.0 }, QPointF{ 9.0, 19.0 });
				aPainter.drawLine(QPointF{ 9.0, 10.0 }, QPointF{ 20.0, 10.0 });
				break;
			case strip_glyph::comments_drawer:
				aPainter.drawRect(QRectF{ 4.0, 5.0, 16.0, 14.0 });
				aPainter.drawLine(QPointF{ 15.0, 5.0 }, QPointF{ 15.0, 19.0 });
				break;
			case strip_glyph::repositories_drawer:
				// A panel with a tree in it: a root row and two indented rows.
				aPainter.drawRect(QRectF{ 4.0, 5.0, 16.0, 14.0 });
				aPainter.drawLine(QPointF{ 7.0, 9.0 }, QPointF{ 12.0, 9.0 });
				aPainter.drawLine(QPointF{ 9.0, 12.5 }, QPointF{ 14.0, 12.5 });
				aPainter.drawLine(QPointF{ 9.0, 16.0 }, QPointF{ 14.0, 16.0 });
				aPainter.drawLine(QPointF{ 8.0, 9.0 }, QPointF{ 8.0, 16.0 });
				break;
			case strip_glyph::previous_change:
				chevron(9.5, true);
				break;
			case strip_glyph::next_change:
				chevron(9.5, false);
				break;
			case strip_glyph::previous_file:
				chevron(6.0, true);
				chevron(13.0, true);
				break;
			case strip_glyph::next_file:
				chevron(6.0, false);
				chevron(13.0, false);
				break;
			case strip_glyph::new_comment: {
				aPainter.setBrush(aPainter.pen().color());
				aPainter.drawEllipse(QPointF{ 12.0, 12.0 }, 4.0, 4.0);
				aPainter.setBrush(Qt::NoBrush);
				break;
			}
			case strip_glyph::refresh: {
				auto arc = QPainterPath{ };
				arc.arcMoveTo(QRectF{ 4.0, 4.0, 16.0, 16.0 }, 180.0);
				arc.arcTo(QRectF{ 4.0, 4.0, 16.0, 16.0 }, 180.0, -300.0);
				aPainter.drawPath(arc);
				auto head = QPainterPath{ };
				head.moveTo(4.0, 4.0);
				head.lineTo(4.0, 9.5);
				head.lineTo(9.5, 9.5);
				aPainter.drawPath(head);
				break;
			}
			case strip_glyph::account: {
				aPainter.drawEllipse(QPointF{ 12.0, 8.0 }, 4.0, 4.0);
				auto shoulders = QPainterPath{ };
				shoulders.moveTo(4.0, 20.0);
				shoulders.cubicTo(5.5, 16.0, 8.5, 14.0, 12.0, 14.0);
				shoulders.cubicTo(15.5, 14.0, 18.5, 16.0, 20.0, 20.0);
				aPainter.drawPath(shoulders);
				break;
			}
			case strip_glyph::settings:
				aPainter.drawEllipse(QPointF{ 12.0, 12.0 }, 3.0, 3.0);
				aPainter.drawLine(QPointF{ 12.0, 2.5 }, QPointF{ 12.0, 5.5 });
				aPainter.drawLine(QPointF{ 12.0, 18.5 }, QPointF{ 12.0, 21.5 });
				aPainter.drawLine(QPointF{ 2.5, 12.0 }, QPointF{ 5.5, 12.0 });
				aPainter.drawLine(QPointF{ 18.5, 12.0 }, QPointF{ 21.5, 12.0 });
				aPainter.drawLine(QPointF{ 5.3, 5.3 }, QPointF{ 7.4, 7.4 });
				aPainter.drawLine(QPointF{ 16.6, 16.6 }, QPointF{ 18.7, 18.7 });
				aPainter.drawLine(QPointF{ 18.7, 5.3 }, QPointF{ 16.6, 7.4 });
				aPainter.drawLine(QPointF{ 7.4, 16.6 }, QPointF{ 5.3, 18.7 });
				break;
			case strip_glyph::review_details:
				aPainter.drawEllipse(QPointF{ 12.0, 12.0 }, 8.5, 8.5);
				aPainter.drawLine(QPointF{ 12.0, 11.0 }, QPointF{ 12.0, 16.5 });
				aPainter.drawLine(QPointF{ 12.0, 7.5 }, QPointF{ 12.0, 8.0 });
				break;
			case strip_glyph::home: {
				auto house = QPainterPath{ };
				house.moveTo(4.0, 11.5);
				house.lineTo(12.0, 4.5);
				house.lineTo(20.0, 11.5);
				house.lineTo(20.0, 20.0);
				house.lineTo(14.5, 20.0);
				house.lineTo(14.5, 14.5);
				house.lineTo(9.5, 14.5);
				house.lineTo(9.5, 20.0);
				house.lineTo(4.0, 20.0);
				house.closeSubpath();
				aPainter.drawPath(house);
				break;
			}
			case strip_glyph::private_progress:
			case strip_glyph::accept_file:      {
				auto check = QPainterPath{ };
				check.moveTo(5.0, 12.5);
				check.lineTo(10.0, 17.5);
				check.lineTo(19.0, 7.0);
				aPainter.drawPath(check);
				break;
			}
			case strip_glyph::compose_review: {
				// A pencil leaning right, its point at the lower left.
				auto pencil = QPainterPath{ };
				pencil.moveTo(5.0, 19.0);
				pencil.lineTo(6.0, 15.0);
				pencil.lineTo(15.5, 5.5);
				pencil.lineTo(18.5, 8.5);
				pencil.lineTo(9.0, 18.0);
				pencil.closeSubpath();
				aPainter.drawPath(pencil);
				aPainter.drawLine(QPointF{ 13.5, 7.5 }, QPointF{ 16.5, 10.5 });
				break;
			}
			case strip_glyph::drawers_shown:
			case strip_glyph::drawers_hidden: {
				// A window with a column at each side. Showing, the columns are
				// filled: the drawers take that room. Hidden, they are outlines
				// and the code has the window.
				aPainter.drawRect(QRectF{ 3.0, 5.0, 18.0, 14.0 });
				aPainter.drawLine(QPointF{ 8.0, 5.0 }, QPointF{ 8.0, 19.0 });
				aPainter.drawLine(QPointF{ 16.0, 5.0 }, QPointF{ 16.0, 19.0 });
				if (aGlyph == strip_glyph::drawers_shown) {
					const auto ink = aPainter.pen().color();
					aPainter.fillRect(QRectF{ 3.0, 5.0, 5.0, 14.0 }, ink);
					aPainter.fillRect(QRectF{ 16.0, 5.0, 5.0, 14.0 }, ink);
				}
				break;
			}
			case strip_glyph::comment: {
				// A speech balloon with its tail at the lower left.
				auto balloon = QPainterPath{ };
				balloon.moveTo(6.0, 5.0);
				balloon.lineTo(18.0, 5.0);
				balloon.quadTo(20.0, 5.0, 20.0, 7.0);
				balloon.lineTo(20.0, 14.0);
				balloon.quadTo(20.0, 16.0, 18.0, 16.0);
				balloon.lineTo(11.0, 16.0);
				balloon.lineTo(7.0, 19.5);
				balloon.lineTo(7.0, 16.0);
				balloon.lineTo(6.0, 16.0);
				balloon.quadTo(4.0, 16.0, 4.0, 14.0);
				balloon.lineTo(4.0, 7.0);
				balloon.quadTo(4.0, 5.0, 6.0, 5.0);
				aPainter.drawPath(balloon);
				break;
			}
			case strip_glyph::open_on_github: {
				// A page open at its upper right, and an arrow leaving through
				// that corner.
				auto page = QPainterPath{ };
				page.moveTo(11.0, 5.0);
				page.lineTo(7.0, 5.0);
				page.quadTo(5.0, 5.0, 5.0, 7.0);
				page.lineTo(5.0, 17.0);
				page.quadTo(5.0, 19.0, 7.0, 19.0);
				page.lineTo(17.0, 19.0);
				page.quadTo(19.0, 19.0, 19.0, 17.0);
				page.lineTo(19.0, 13.0);
				aPainter.drawPath(page);
				aPainter.drawLine(QPointF{ 11.5, 12.5 }, QPointF{ 19.0, 5.0 });
				auto head = QPainterPath{ };
				head.moveTo(14.0, 5.0);
				head.lineTo(19.0, 5.0);
				head.lineTo(19.0, 10.0);
				aPainter.drawPath(head);
				break;
			}
			case strip_glyph::two_panes:
				// The drawers glyph's frame, so the review bar's layout toggle
				// and the title row's Hide drawers read as one family.
				aPainter.drawRect(QRectF{ 3.0, 5.0, 18.0, 14.0 });
				aPainter.drawLine(QPointF{ 12.0, 5.0 }, QPointF{ 12.0, 19.0 });
				aPainter.drawLine(QPointF{ 6.0, 9.5 }, QPointF{ 9.0, 9.5 });
				aPainter.drawLine(QPointF{ 6.0, 14.5 }, QPointF{ 8.0, 14.5 });
				aPainter.drawLine(QPointF{ 15.0, 9.5 }, QPointF{ 18.0, 9.5 });
				aPainter.drawLine(QPointF{ 15.0, 14.5 }, QPointF{ 17.0, 14.5 });
				break;
			case strip_glyph::one_pane:
				aPainter.drawRect(QRectF{ 3.0, 5.0, 18.0, 14.0 });
				aPainter.drawLine(QPointF{ 6.0, 9.0 }, QPointF{ 15.0, 9.0 });
				aPainter.drawLine(QPointF{ 9.0, 12.0 }, QPointF{ 18.0, 12.0 });
				aPainter.drawLine(QPointF{ 6.0, 15.0 }, QPointF{ 13.0, 15.0 });
				break;
			case strip_glyph::edit_file:
				aPainter.drawRect(QRectF{ 3.0, 5.0, 18.0, 14.0 });
				aPainter.drawLine(QPointF{ 6.0, 9.0 }, QPointF{ 11.0, 9.0 });
				aPainter.drawLine(QPointF{ 6.0, 12.0 }, QPointF{ 9.0, 12.0 });
				aPainter.drawLine(QPointF{ 6.0, 15.0 }, QPointF{ 10.0, 15.0 });
				// The caret: an I-beam standing across the rows.
				aPainter.drawLine(QPointF{ 15.0, 8.0 }, QPointF{ 15.0, 16.0 });
				aPainter.drawLine(QPointF{ 13.5, 8.0 }, QPointF{ 16.5, 8.0 });
				aPainter.drawLine(QPointF{ 13.5, 16.0 }, QPointF{ 16.5, 16.0 });
				break;
			case strip_glyph::header_source: {
				// Two pages, each with its corner folded at the upper right.
				const auto page = [&aPainter](const qreal aLeft) {
					auto outline = QPainterPath{ };
					outline.moveTo(aLeft, 5.0);
					outline.lineTo(aLeft + 3.0, 5.0);
					outline.lineTo(aLeft + 6.0, 8.0);
					outline.lineTo(aLeft + 6.0, 19.0);
					outline.lineTo(aLeft, 19.0);
					outline.closeSubpath();
					aPainter.drawPath(outline);
				};
				page(2.0);
				page(16.0);
				// The way across, either way: one arrow with a head at each end.
				aPainter.drawLine(QPointF{ 10.0, 13.0 }, QPointF{ 14.0, 13.0 });
				auto heads = QPainterPath{ };
				heads.moveTo(11.5, 11.0);
				heads.lineTo(10.0, 13.0);
				heads.lineTo(11.5, 15.0);
				heads.moveTo(12.5, 11.0);
				heads.lineTo(14.0, 13.0);
				heads.lineTo(12.5, 15.0);
				aPainter.drawPath(heads);
				break;
			}
			case strip_glyph::return_to_review: {
				// A return arrow: the shaft leaves to the right along the top,
				// turns down round a half circle and comes back below; the
				// head points left on the upper shaft, the way back.
				auto shaft = QPainterPath{ };
				shaft.moveTo(5.0, 9.0);
				shaft.lineTo(14.0, 9.0);
				shaft.arcTo(QRectF{ 9.5, 9.0, 10.0, 10.0 }, 90.0, -180.0);
				shaft.lineTo(9.0, 19.0);
				aPainter.drawPath(shaft);
				auto head = QPainterPath{ };
				head.moveTo(9.0, 5.0);
				head.lineTo(5.0, 9.0);
				head.lineTo(9.0, 13.0);
				aPainter.drawPath(head);
				break;
			}
			}
		}

		/// Strokes `aGlyph` `aSide` logical pixels square at the origin in `aInk`.
		void paint_glyph(QPainter& aPainter, const strip_glyph aGlyph, const qreal aSide, const QColor& aInk)
		{
			aPainter.save();
			const auto unit = aSide / 24.0;
			aPainter.scale(unit, unit);
			auto pen = QPen{ aInk };
			pen.setWidthF(2.0);
			pen.setCapStyle(Qt::RoundCap);
			pen.setJoinStyle(Qt::RoundJoin);
			aPainter.setPen(pen);
			aPainter.setBrush(Qt::NoBrush);
			stroke_glyph(aPainter, aGlyph);
			aPainter.restore();
		}
	} // namespace

	auto strip_icon(const strip_glyph aGlyph, const QPalette& aPalette) -> QIcon
	{
		// [[BPR-1296]]. Painted at the size and scale the button asks for.
		return painted_glyph_icon([aGlyph](QPainter& aPainter, const qreal aSide, const QColor& aInk) { paint_glyph(aPainter, aGlyph, aSide, aInk); },
								  aPalette.color(QPalette::Active, QPalette::ButtonText), disabled_ink(aPalette));
	}

	auto strip_refresh_icon(const strip_refresh_look aLook, const int aFrame, const QPalette& aPalette) -> QIcon
	{
		if (aLook == strip_refresh_look::idle) {
			return strip_icon(strip_glyph::refresh, aPalette);
		}
		const auto ink   = aPalette.color(QPalette::Active, QPalette::ButtonText);
		auto       paint = [aLook, aFrame](QPainter& aPainter, const qreal aSide, const QColor& aInk) {
			aPainter.save();
			const auto unit = aSide / 24.0;
			aPainter.scale(unit, unit);
			auto pen = QPen{ aInk };
			pen.setWidthF(2.0);
			pen.setCapStyle(Qt::RoundCap);
			pen.setJoinStyle(Qt::RoundJoin);
			aPainter.setPen(pen);
			aPainter.setBrush(Qt::NoBrush);
			switch (aLook) {
			case strip_refresh_look::turning:
				// Clockwise, a twelfth of a turn a frame, about the arrow's centre.
				aPainter.translate(12.0, 12.0);
				aPainter.rotate(30.0 * (((aFrame % 12) + 12) % 12));
				aPainter.translate(-12.0, -12.0);
				stroke_glyph(aPainter, strip_glyph::refresh);
				break;
			case strip_refresh_look::waiting:
				stroke_glyph(aPainter, strip_glyph::refresh);
				aPainter.setPen(Qt::NoPen);
				aPainter.setBrush(aInk);
				aPainter.drawEllipse(QPointF{ 12.0, 12.0 }, 2.2, 2.2);
				break;
			case strip_refresh_look::settled: {
				auto tick = QPainterPath{ };
				tick.moveTo(5.5, 12.5);
				tick.lineTo(10.0, 17.0);
				tick.lineTo(18.5, 7.0);
				aPainter.drawPath(tick);
				break;
			}
			case strip_refresh_look::idle:
				break;
			}
			aPainter.restore();
		};
		return painted_glyph_icon(std::move(paint), ink, ink);
	}

	void set_strip_badge(QToolButton& aButton, const QString& aBadge)
	{
		if (aButton.property(strip_style::badge_property).toString() == aBadge) {
			return;
		}
		aButton.setProperty(strip_style::badge_property, aBadge);
		// A button caches its size hint until one of its change events clears
		// it; the badge is part of the size, so a style change is sent.
		auto changed = QEvent{ QEvent::StyleChange };
		QCoreApplication::sendEvent(&aButton, &changed);
		aButton.updateGeometry();
		aButton.update();
	}

	strip_style::strip_style(const int aRowHeight)
		: RowHeight{ aRowHeight }
	{
	}

	void strip_style::drawComplexControl(
		const ComplexControl             aControl,
		const QStyleOptionComplex* const aOption,
		QPainter* const                  aPainter,
		const QWidget* const             aWidget) const
	{
		const auto* const option
			= qstyleoption_cast<const QStyleOptionToolButton*>(aOption);
		if (aControl != CC_ToolButton || option == nullptr || aPainter == nullptr) {
			QProxyStyle::drawComplexControl(aControl, aOption, aPainter, aWidget);
			return;
		}
		const auto& palette = option->palette;
		const auto  enabled = (option->state & State_Enabled) != 0;
		const auto  checked = (option->state & State_On) != 0;
		const auto  hover   = (option->state & State_MouseOver) != 0;
		const auto  down    = (option->state & State_Sunken) != 0;
		const auto  filled  = aWidget != nullptr
			&& aWidget->property(filled_property).toBool();
		// [[BPR-1575]]. A button whose work is under way reads as engaged.
		const auto busy = aWidget != nullptr && aWidget->property(busy_property).toBool();

		// A presenter the toolbar stretched to its row keeps the design's
		// height: the frame is centred in whatever rect the layout gave it.
		auto frame = option->rect;
		if (frame.height() > button_height) {
			frame = QRect{
				frame.left(),
				frame.top() + (frame.height() - button_height) / 2,
				frame.width(),
				button_height,
			};
		}
		const auto box = QRectF{ frame }.adjusted(0.5, 0.5, -0.5, -0.5);

		const auto accent = palette.color(QPalette::Active, QPalette::Highlight);
		auto       fill   = palette.color(QPalette::Active, QPalette::Button);
		auto       border = palette.color(QPalette::Active, QPalette::Mid);
		auto       ink    = palette.color(QPalette::Active, QPalette::ButtonText);
		auto       radius = 5.0;
		if (filled) {
			radius = 4.0;
			border = QColor{ Qt::transparent };
			fill   = checked ? accent : QColor{ Qt::transparent };
			if (checked) {
				ink = palette.color(QPalette::Active, QPalette::HighlightedText);
			}
		} else if (checked || busy) {
			fill   = soft_fill(accent);
			border = accent;
		} else if (enabled && aWidget != nullptr && aWidget->property(lead_property).toBool()) {
			// [[BPR-1700]]. The way in to a step the reviewer may not know
			// is there: a softened accent edge on the button's own face. Softened
			// so the two-pixel focus ring still reads as focus over it.
			border = accent;
			border.setAlpha(lead_edge_alpha);
		}
		if (enabled && !(filled && checked)) {
			if (down) {
				fill = palette.color(QPalette::Active, QPalette::Mid);
			} else if (hover) {
				fill = palette.color(QPalette::Active, QPalette::Midlight);
			}
		}
		if (!enabled && !busy) {
			ink = disabled_ink(palette);
		}

		aPainter->save();
		aPainter->setRenderHint(QPainter::Antialiasing, true);
		aPainter->setPen(
			border.alpha() == 0 ? QPen{ Qt::NoPen } : QPen{ border, 1.0 });
		aPainter->setBrush(fill);
		aPainter->drawRoundedRect(box, radius, radius);
		if ((option->state & State_HasFocus) != 0) {
			// [[BPR-1157]]. Keyboard focus is the window's focus ring: two
			// pixels over the border, so it never changes the button's
			// footprint, and distinct from a checked button's one-pixel
			// accent border. The owner could not tell what had focus when it
			// was one pixel of the accent inside the border.
			aPainter->setPen(QPen{ focus_ring_colour(palette, QPalette::Window), focus_ring_width });
			aPainter->setBrush(Qt::NoBrush);
			const auto inset = (focus_ring_width - 1.0) / 2.0;
			aPainter->drawRoundedRect(box.adjusted(inset, inset, -inset, -inset), radius - inset, radius - inset);
		}

		const auto hasIcon = !option->icon.isNull()
			&& option->toolButtonStyle != Qt::ToolButtonTextOnly;
		const auto hasText = !option->text.isEmpty()
			&& option->toolButtonStyle != Qt::ToolButtonIconOnly;
		const auto menuArrow
			= (option->features & QStyleOptionToolButton::HasMenu) != 0
			|| (option->features & QStyleOptionToolButton::MenuButtonPopup) != 0;
		auto content = frame.adjusted(7, 0, -7, 0);
		if (menuArrow) {
			content.setRight(content.right() - 9);
		}
		const auto iconWidth = hasIcon ? option->iconSize.width() : 0;
		const auto textWidth = hasText
			? option->fontMetrics.horizontalAdvance(option->text)
			: 0;
		const auto gap       = hasIcon && hasText ? 4 : 0;
		const auto badge     = badge_text(aWidget);
		const auto pill      = badge_width(option->fontMetrics, badge);
		const auto total     = iconWidth + gap + textWidth + (pill > 0 ? badge_gap + pill : 0);
		auto       x         = content.left() + (content.width() - total) / 2;
		if (hasIcon) {
			const auto mode     = !enabled ? QIcon::Disabled
				: (down || hover)          ? QIcon::Active
										   : QIcon::Normal;
			const auto iconRect = QRect{
				x,
				frame.top() + (frame.height() - option->iconSize.height()) / 2,
				option->iconSize.width(),
				option->iconSize.height(),
			};
			option->icon.paint(
				aPainter,
				iconRect,
				Qt::AlignCenter,
				mode,
				checked ? QIcon::On : QIcon::Off);
			if (aWidget != nullptr && aWidget->property(mark_property).toBool()) {
				// [[BPR-1129]]. A kept draft: an amber dot on the icon's upper right.
				aPainter->setPen(QPen{ palette.color(QPalette::Active, QPalette::Button), 1.0 });
				aPainter->setBrush(mark_colour());
				aPainter->drawEllipse(QPointF{ static_cast<qreal>(iconRect.right()) - 0.5, static_cast<qreal>(iconRect.top()) + 1.5 }, 3.5, 3.5);
			}
			if (const auto alert = aWidget != nullptr ? aWidget->property(alert_property).value<QColor>() : QColor{ }; alert.isValid()) {
				// [[BPR-1575]]. The last attempt failed: a dot in the failure ink.
				aPainter->setPen(QPen{ palette.color(QPalette::Active, QPalette::Button), 1.0 });
				aPainter->setBrush(alert);
				aPainter->drawEllipse(QPointF{ static_cast<qreal>(iconRect.right()) - 0.5, static_cast<qreal>(iconRect.top()) + 1.5 }, 3.5, 3.5);
			}
			x += iconWidth + gap;
		}
		if (hasText) {
			aPainter->setPen(ink);
			aPainter->setFont(option->font);
			aPainter->drawText(
				QRect{ x, frame.top(), textWidth + 2, frame.height() },
				Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine,
				option->text);
			x += textWidth;
		}
		if (pill > 0) {
			// [[BPR-1129]]. The count the button carries, in a pill beside its icon.
			x += badge_gap;
			const auto pillRect = QRectF{
				static_cast<qreal>(x),
				static_cast<qreal>(frame.top()) + static_cast<qreal>(frame.height() - badge_height) / 2.0,
				static_cast<qreal>(pill),
				static_cast<qreal>(badge_height),
			};
			aPainter->setPen(Qt::NoPen);
			aPainter->setBrush(accent);
			aPainter->drawRoundedRect(pillRect, badge_height / 2.0, badge_height / 2.0);
			aPainter->setPen(palette.color(QPalette::Active, QPalette::HighlightedText));
			aPainter->setFont(option->font);
			aPainter->drawText(pillRect, Qt::AlignCenter | Qt::TextSingleLine, badge);
		}
		if (menuArrow) {
			auto pen = QPen{ ink, 1.5 };
			pen.setCapStyle(Qt::RoundCap);
			pen.setJoinStyle(Qt::RoundJoin);
			aPainter->setPen(pen);
			aPainter->setBrush(Qt::NoBrush);
			const auto right = static_cast<qreal>(frame.right()) - 5.0;
			const auto mid   = static_cast<qreal>(frame.center().y()) + 0.5;
			auto       arrow = QPainterPath{ };
			arrow.moveTo(right - 6.0, mid - 1.5);
			arrow.lineTo(right - 3.0, mid + 1.5);
			arrow.lineTo(right, mid - 1.5);
			aPainter->drawPath(arrow);
		}
		aPainter->restore();
	}

	auto strip_style::sizeFromContents(
		const ContentsType        aType,
		const QStyleOption* const aOption,
		const QSize&              aContentsSize,
		const QWidget* const      aWidget) const -> QSize
	{
		if (aType != CT_ToolButton) {
			return QProxyStyle::sizeFromContents(
				aType, aOption, aContentsSize, aWidget);
		}
		auto              width = aContentsSize.width() + 14;
		const auto* const option
			= qstyleoption_cast<const QStyleOptionToolButton*>(aOption);
		if (option != nullptr
			&& ((option->features & QStyleOptionToolButton::HasMenu) != 0
				|| (option->features & QStyleOptionToolButton::MenuButtonPopup)
					!= 0)) {
			width += 9;
		}
		if (const auto badge = badge_text(aWidget); !badge.isEmpty() && option != nullptr) {
			width += badge_gap + badge_width(option->fontMetrics, badge);
		}
		return QSize{ width, button_height };
	}

	auto strip_style::pixelMetric(
		const PixelMetric         aMetric,
		const QStyleOption* const aOption,
		const QWidget* const      aWidget) const -> int
	{
		switch (aMetric) {
		case PM_ToolBarItemSpacing:
			return 4;
		case PM_ToolBarItemMargin:
			// 4 above and below a 22-pixel button is the 30-pixel strip; 3 is
			// the 28-pixel review bar.
			return (RowHeight - button_height) / 2;
		case PM_ToolBarFrameWidth:
		case PM_ToolBarHandleExtent:
			return 0;
		case PM_ToolBarIconSize:
		case PM_SmallIconSize:
			return 16;
		case PM_ToolBarSeparatorExtent:
			return 13;
		default:
			return QProxyStyle::pixelMetric(aMetric, aOption, aWidget);
		}
	}

	workbench_strip::workbench_strip(const QString& aTitle, QWidget* const aParent, const strip_role aRole)
		: QToolBar{ aTitle, aParent }
		, Style{ new strip_style{ aRole == strip_role::title_row ? height_pixels : review_bar_height_pixels } }
		, Role{ aRole }
	{
		// Owned as a child so it outlives every presenter that adopted it; a
		// widget's style pointer is guarded, so the order of destruction is
		// not a hazard either way.
		Style->setParent(this);
		setStyle(Style);
		setFixedHeight(aRole == strip_role::title_row ? height_pixels : review_bar_height_pixels);
		setIconSize(QSize{ 16, 16 });
		setMovable(false);
		setFloatable(false);
		setToolButtonStyle(Qt::ToolButtonIconOnly);
		// [[BPR-1328]]. Every control in the title row and the review bar
		// shows its tooltip directly below itself; since [[BPR-1354]] the
		// application's one placement does that for every widget.
	}

	workbench_strip::~workbench_strip() = default;

	auto workbench_strip::role() const noexcept -> strip_role
	{
		return Role;
	}

	void workbench_strip::adopt_button(QToolButton* const aButton)
	{
		if (aButton == nullptr) {
			return;
		}
		aButton->setStyle(Style);
		aButton->setFocusPolicy(Qt::StrongFocus);
		aButton->setIconSize(QSize{ 16, 16 });
		aButton->setAutoRaise(false);
	}

	auto workbench_strip::button_style() const noexcept -> strip_style*
	{
		return Style;
	}

	void workbench_strip::set_group_rails(const std::initializer_list<rail_group> aGroups)
	{
		GroupRails.clear();
		for (const auto& group : aGroups) {
			GroupRails.emplace_back(group.First, group.Last);
		}
		update();
	}

	auto workbench_strip::group_rail_count() const noexcept -> std::size_t
	{
		return GroupRails.size();
	}

	auto workbench_strip::group_rail(const std::size_t aIndex) const -> QRect
	{
		if (aIndex >= GroupRails.size()) {
			return { };
		}
		const auto& [firstAction, lastAction] = GroupRails[aIndex];
		if (firstAction == nullptr || lastAction == nullptr) {
			return { };
		}
		// [[BPR-2156]]. A hidden presenter keeps its last geometry, so a
		// group with a hidden end draws no rail (the Edit view's progress
		// track left one under nothing).
		for (QAction* const action : { firstAction.data(), lastAction.data() }) {
			if (const auto* const widget = widgetForAction(action); !action->isVisible() || widget == nullptr || widget->isHidden()) {
				return { };
			}
		}
		const auto first = actionGeometry(firstAction);
		const auto last  = actionGeometry(lastAction);
		if (first.isEmpty() || last.isEmpty() || first.left() >= last.right()) {
			return { };
		}
		return QRect{ first.left() + 2, height() - 3, last.right() - first.left() - 3, 2 };
	}

	void workbench_strip::paint_group_rails(QPainter& aPainter) const
	{
		for (std::size_t index = 0U; index < GroupRails.size(); ++index) {
			if (const auto rail = group_rail(index); !rail.isEmpty()) {
				aPainter.fillRect(rail, palette().color(QPalette::Active, QPalette::Highlight));
			}
		}
	}

	bool workbench_strip::event(QEvent* const aEvent)
	{
		const auto handled = QToolBar::event(aEvent);
		// Label and comparison text can move child controls without resizing
		// the toolbar. Repaint the rails after that layout has been serviced.
		if (aEvent->type() == QEvent::LayoutRequest) {
			update();
		}
		return handled;
	}

	void workbench_strip::paintEvent(QPaintEvent* const aEvent)
	{
		static_cast<void>(aEvent);
		auto painter = QPainter{ this };
		painter.fillRect(rect(), palette().color(QPalette::Active, QPalette::Window));
		painter.setPen(palette().color(QPalette::Active, QPalette::Mid));
		painter.drawLine(0, height() - 1, width(), height() - 1);
		paint_group_rails(painter);
	}

	void workbench_strip::actionEvent(QActionEvent* const aEvent)
	{
		QToolBar::actionEvent(aEvent);
		if (aEvent->type() == QEvent::ActionAdded) {
			adopt_button(qobject_cast<QToolButton*>(
				widgetForAction(aEvent->action())));
		}
	}

	auto workbench_strip::over_empty_space(const QMouseEvent& aEvent) const -> bool
	{
		// [[BPR-1129]]. Only the title row stands in for the title bar.
		return Role == strip_role::title_row && aEvent.button() == Qt::LeftButton
			&& empty_surface_at(aEvent.position().toPoint());
	}

	auto workbench_strip::empty_surface_at(const QPoint aPoint) const -> bool
	{
		// Empty means no control: the spacers, the inset, the dividers and
		// the labels are the strip's title-bar surface, so a press on any of
		// them counts, while a press inside a button or another focusable
		// control belongs to that control.
		if (!rect().contains(aPoint)) {
			return false;
		}
		for (auto* child = childAt(aPoint);
			 child != nullptr && child != this;
			 child = child->parentWidget()) {
			if (qobject_cast<QAbstractButton*>(child) != nullptr
				|| child->focusPolicy() != Qt::NoFocus) {
				return false;
			}
		}
		return true;
	}

	void workbench_strip::mousePressEvent(QMouseEvent* const aEvent)
	{
		// [[BPR-0646]]. The strip is the title row: with the platform title
		// bar folded away, empty strip space has to do what that bar did.
		// The strip tracks the drag itself: the hold is where inside the
		// frame the press landed, and every move puts the frame back under
		// it. This is the same on every platform and provable offscreen,
		// where a system move cannot be.
		if (over_empty_space(*aEvent) && window() != nullptr) {
			DragHold = aEvent->globalPosition().toPoint()
				- window()->frameGeometry().topLeft();
			aEvent->accept();
			return;
		}
		QToolBar::mousePressEvent(aEvent);
	}

	void workbench_strip::mouseMoveEvent(QMouseEvent* const aEvent)
	{
		if (DragHold.has_value() && window() != nullptr
			&& (aEvent->buttons() & Qt::LeftButton) != 0) {
			if (window()->isMaximized()) {
				// Dragging a zoomed window out of its zoom, as the platform
				// title bar does: restore first, then follow the pointer.
				window()->showNormal();
			}
			window()->move(aEvent->globalPosition().toPoint() - *DragHold);
			aEvent->accept();
			return;
		}
		QToolBar::mouseMoveEvent(aEvent);
	}

	void workbench_strip::mouseReleaseEvent(QMouseEvent* const aEvent)
	{
		if (DragHold.has_value()) {
			DragHold.reset();
			aEvent->accept();
			return;
		}
		QToolBar::mouseReleaseEvent(aEvent);
	}

	void workbench_strip::mouseDoubleClickEvent(QMouseEvent* const aEvent)
	{
		if (over_empty_space(*aEvent) && window() != nullptr) {
			DragHold.reset();
			if (window()->isMaximized()) {
				window()->showNormal();
			} else {
				window()->showMaximized();
			}
			aEvent->accept();
			return;
		}
		QToolBar::mouseDoubleClickEvent(aEvent);
	}

	namespace {
		/// [[BPR-1578]]. The track's measures: a step is its padding, a
		/// 16-pixel mark, a gap and its word; the menu cell is a chevron, or
		/// the excluded mark and a chevron.
		constexpr int track_padding  = 6;
		constexpr int track_gap      = 3;
		constexpr int track_glyph    = 16;
		constexpr int track_chevron  = 18;
		constexpr int track_excluded = 6 + track_glyph + 2 + 8 + 5;
		constexpr int track_radius   = 5;
		constexpr int track_hover    = 40;

		/// Whichever of the palette's window and window text contrasts with
		/// a solid fill, for the word and mark drawn on it.
		[[nodiscard]] auto ink_on(const QPalette& aPalette, const QColor& aFill) -> QColor
		{
			const auto luminance = [](const QColor& aColour) {
				return (0.2126 * aColour.redF()) + (0.7152 * aColour.greenF()) + (0.0722 * aColour.blueF());
			};
			const auto light = aPalette.color(QPalette::Active, QPalette::Window);
			const auto dark  = aPalette.color(QPalette::Active, QPalette::WindowText);
			const auto fill  = luminance(aFill);
			return std::abs(luminance(light) - fill) > std::abs(luminance(dark) - fill) ? light : dark;
		}

		/// [[BPR-1157]]. The window's focus ring, inside a focused cell.
		void paint_focus_ring(QPainter& aPainter, const QWidget& aCell, const QPalette& aPalette, const QRectF& aArea)
		{
			if (!aCell.hasFocus()) {
				return;
			}
			const auto inset = focus_ring_width / 2.0;
			aPainter.setPen(QPen{ focus_ring_colour(aPalette, QPalette::Window), focus_ring_width });
			aPainter.setBrush(Qt::NoBrush);
			aPainter.drawRoundedRect(aArea.adjusted(inset + 0.5, inset + 0.5, -inset - 0.5, -inset - 0.5), track_radius - 1.0, track_radius - 1.0);
		}

		void paint_chevron(QPainter& aPainter, const qreal aCentre, const qreal aMiddle, const QColor& aInk)
		{
			auto pen = QPen{ aInk, 1.5 };
			pen.setCapStyle(Qt::RoundCap);
			pen.setJoinStyle(Qt::RoundJoin);
			aPainter.setPen(pen);
			aPainter.setBrush(Qt::NoBrush);
			auto arrow = QPainterPath{ };
			arrow.moveTo(aCentre - 3.0, aMiddle - 1.5);
			arrow.lineTo(aCentre, aMiddle + 1.5);
			arrow.lineTo(aCentre + 3.0, aMiddle - 1.5);
			aPainter.drawPath(arrow);
		}
	} // namespace

	progress_track::progress_track(QToolButton& aSeen, QToolButton& aRead, QToolButton& aAccept, QToolButton& aMenu, QWidget* const aParent)
		: QWidget{ aParent }
		, Cells{ &aSeen, &aRead, &aAccept, &aMenu }
	{
		setObjectName(QStringLiteral("workbenchProgressTrack"));
		setFocusPolicy(Qt::NoFocus);
		setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
		auto* const row = new QHBoxLayout{ this };
		row->setContentsMargins(0, 0, 0, 0);
		row->setSpacing(0);
		for (auto* const button : Cells) {
			button->setParent(this);
			button->setFocusPolicy(Qt::StrongFocus);
			button->setAutoRaise(true);
			button->setAttribute(Qt::WA_Hover, true);
			button->installEventFilter(this);
			row->addWidget(button);
		}
		relayout();
	}

	void progress_track::set_state(const state& aState, const progress_mark_colours& aColours)
	{
		if (Shown == aState && Colours == aColours) {
			return;
		}
		Shown   = aState;
		Colours = aColours;
		relayout();
		update();
		for (auto* const button : Cells) {
			button->update();
		}
	}

	void progress_track::set_compact(const bool aCompact)
	{
		if (Compact == aCompact) {
			return;
		}
		Compact = aCompact;
		relayout();
		update();
	}

	auto progress_track::compact() const noexcept -> bool
	{
		return Compact;
	}

	auto progress_track::shown() const noexcept -> const state&
	{
		return Shown;
	}

	auto progress_track::current_step() const noexcept -> std::optional<std::size_t>
	{
		if (!Shown.Live) {
			return std::nullopt;
		}
		if (Shown.Accepted) {
			return accept_step;
		}
		if (Shown.Read) {
			return read_step;
		}
		if (Shown.Seen) {
			return seen_step;
		}
		return std::nullopt;
	}

	auto progress_track::cell(const std::size_t aIndex) const -> QRect
	{
		return aIndex < Cells.size() ? Cells[aIndex]->geometry() : QRect{ };
	}

	auto progress_track::word(const std::size_t aIndex) const -> QString
	{
		switch (aIndex) {
		case seen_step:
			return QStringLiteral("Seen");
		case read_step:
			return QStringLiteral("Read");
		case accept_step:
			return Shown.Live && Shown.Accepted ? QStringLiteral("Accepted") : QStringLiteral("Accept");
		default:
			return { };
		}
	}

	auto progress_track::cell_width(const std::size_t aIndex) const -> int
	{
		if (aIndex == menu_cell) {
			return Shown.Excluded ? track_excluded : track_chevron;
		}
		if (Compact && aIndex != accept_step) {
			return track_padding + track_glyph + track_padding;
		}
		return track_padding + track_glyph + track_gap + fontMetrics().horizontalAdvance(word(aIndex)) + track_padding;
	}

	void progress_track::relayout()
	{
		for (std::size_t index = 0U; index < Cells.size(); ++index) {
			Cells[index]->setFixedSize(cell_width(index), strip_style::button_height);
		}
		updateGeometry();
	}

	auto progress_track::sizeHint() const -> QSize
	{
		auto width = 0;
		for (std::size_t index = 0U; index < Cells.size(); ++index) {
			width += cell_width(index);
		}
		return QSize{ width, strip_style::button_height };
	}

	auto progress_track::minimumSizeHint() const -> QSize
	{
		return sizeHint();
	}

	auto progress_track::step_fill() const -> QColor
	{
		return Shown.Accepted ? Colours.Accepted : palette().color(QPalette::Active, QPalette::Highlight);
	}

	void progress_track::changeEvent(QEvent* const aEvent)
	{
		QWidget::changeEvent(aEvent);
		if (aEvent->type() == QEvent::FontChange || aEvent->type() == QEvent::PaletteChange || aEvent->type() == QEvent::StyleChange) {
			relayout();
			update();
		}
	}

	void progress_track::paintEvent(QPaintEvent* const aEvent)
	{
		static_cast<void>(aEvent);
		auto painter = QPainter{ this };
		painter.setRenderHint(QPainter::Antialiasing, true);
		const auto box = QRectF{ rect() }.adjusted(0.5, 0.5, -0.5, -0.5);
		painter.setPen(QPen{ palette().color(QPalette::Active, QPalette::Mid), 1.0 });
		painter.setBrush(palette().color(QPalette::Active, QPalette::Button));
		painter.drawRoundedRect(box, track_radius, track_radius);
		const auto current = current_step();
		if (current.has_value()) {
			// The reached step, solid, clipped from the track's own outline
			// so its outer corners keep the frame's rounding.
			auto segment = QRectF{ cell(*current) };
			if (*current == seen_step) {
				segment.setLeft(0.0);
			}
			painter.save();
			painter.setClipRect(segment);
			painter.setPen(QPen{ step_fill(), 1.0 });
			painter.setBrush(step_fill());
			painter.drawRoundedRect(box, track_radius, track_radius);
			painter.restore();
		}
		painter.setPen(QPen{ palette().color(QPalette::Active, QPalette::Mid), 1.0 });
		for (std::size_t index = 1U; index < Cells.size(); ++index) {
			const auto beside = current.has_value() && (*current == index || *current + 1U == index);
			if (beside && index != menu_cell) {
				continue;
			}
			const auto x = static_cast<qreal>(cell(index).left()) + 0.5;
			painter.drawLine(QPointF{ x, box.top() + 4.0 }, QPointF{ x, box.bottom() - 4.0 });
		}
	}

	bool progress_track::eventFilter(QObject* const aWatched, QEvent* const aEvent)
	{
		if (aEvent->type() == QEvent::Paint) {
			for (std::size_t index = 0U; index < Cells.size(); ++index) {
				if (aWatched == Cells[index]) {
					paint_cell(index);
					return true;
				}
			}
		}
		return QWidget::eventFilter(aWatched, aEvent);
	}

	void progress_track::paint_cell(const std::size_t aIndex)
	{
		auto& button  = *Cells[aIndex];
		auto  painter = QPainter{ &button };
		painter.setRenderHint(QPainter::Antialiasing, true);
		const auto& colours = palette();
		const auto  area    = QRectF{ button.rect() };
		const auto  middle  = area.center().y() + 0.5;
		const auto  ink     = colours.color(QPalette::Active, QPalette::ButtonText);
		const auto  dim     = colours.color(QPalette::Disabled, QPalette::ButtonText);
		const auto  current = current_step() == std::optional{ aIndex };
		const auto  onFill  = ink_on(colours, step_fill());
		if (button.isEnabled() && !current && (button.isDown() || button.underMouse())) {
			// Hover and press, as a light wash of the ink over the cell.
			auto wash = ink;
			wash.setAlpha(button.isDown() ? 2 * track_hover : track_hover);
			painter.fillRect(area.adjusted(1.0, 1.0, -1.0, -1.0), wash);
		}
		const auto glyphBox = QRectF{ static_cast<qreal>(track_padding), (area.height() - track_glyph) / 2.0, track_glyph, track_glyph };
		if (aIndex == menu_cell) {
			auto centre = area.center().x();
			if (Shown.Excluded) {
				paint_progress_mark(painter, glyphBox, core::file_progress_mark::excluded, Colours);
				centre = glyphBox.right() + 2.0 + 4.0;
			}
			paint_chevron(painter, centre, middle, button.isEnabled() ? ink : dim);
		} else {
			const auto marks = std::array{ core::file_progress_mark::seen, core::file_progress_mark::read, core::file_progress_mark::accepted };
			const auto done  = Shown.Live
				&& (aIndex == seen_step ? Shown.Seen : aIndex == read_step ? Shown.Read
																		   : Shown.Accepted);
			if (!Shown.Live) {
				if (aIndex == accept_step) {
					strip_icon(strip_glyph::accept_file, colours).paint(&painter, glyphBox.toRect(), Qt::AlignCenter, QIcon::Disabled);
				} else {
					painter.setPen(QPen{ dim, 1.6 });
					painter.setBrush(Qt::NoBrush);
					painter.drawEllipse(glyphBox.center(), 6.0, 6.0);
				}
			} else if (current) {
				paint_progress_mark(painter, glyphBox, marks[aIndex], monochrome_progress_mark_colours(onFill));
			} else if (done) {
				paint_progress_mark(painter, glyphBox, marks[aIndex], Colours);
			} else if (aIndex == accept_step) {
				// The step still to take previews its outcome: the acceptance
				// green's tick.
				auto green = colours;
				green.setColor(QPalette::Active, QPalette::ButtonText, Colours.Accepted);
				strip_icon(strip_glyph::accept_file, green).paint(&painter, glyphBox.toRect());
			} else {
				painter.setPen(QPen{ ink, 1.6 });
				painter.setBrush(Qt::NoBrush);
				painter.drawEllipse(glyphBox.center(), 6.0, 6.0);
			}
			if (Compact && aIndex != accept_step) {
				paint_focus_ring(painter, button, colours, area);
				return;
			}
			painter.setPen(!Shown.Live ? dim : current ? onFill
													   : ink);
			painter.setFont(button.font());
			painter.drawText(QRectF{ glyphBox.right() + track_gap, 0.0, area.width() - glyphBox.right() - track_gap, area.height() }, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, word(aIndex));
		}
		paint_focus_ring(painter, button, colours, area);
	}

	strip_divider::strip_divider(QWidget* const aParent)
		: QFrame{ aParent }
	{
		setObjectName(QStringLiteral("workbenchStripDivider"));
		setFrameShape(QFrame::NoFrame);
		setFixedWidth(13);
		setFocusPolicy(Qt::NoFocus);
	}

	void strip_divider::paintEvent(QPaintEvent* const aEvent)
	{
		static_cast<void>(aEvent);
		auto painter = QPainter{ this };
		painter.fillRect(
			QRect{ width() / 2, (height() - 18) / 2, 1, 18 },
			palette().color(QPalette::Active, QPalette::Mid));
	}

	auto review_modality_title(const review_modality aModality) -> QString
	{
		switch (aModality) {
		case review_modality::overview:
			return QStringLiteral("Overview");
		case review_modality::review:
			return QStringLiteral("Review");
		case review_modality::discuss:
			return QStringLiteral("Discuss");
		case review_modality::author:
			return QStringLiteral("Author");
		}
		return QStringLiteral("Review");
	}

	auto review_modality_shortcut(const review_modality aModality) -> QKeySequence
	{
		switch (aModality) {
		case review_modality::overview:
			return shortcut_key(shortcut_command::overview);
		case review_modality::review:
			return shortcut_key(shortcut_command::review);
		case review_modality::discuss:
			return shortcut_key(shortcut_command::discuss);
		case review_modality::author:
			return shortcut_key(shortcut_command::author);
		}
		return QKeySequence{ };
	}

	namespace {
		/// [[BPR-1324]]. A modality's key as its tooltip names it.
		[[nodiscard]] auto modality_key(const review_modality aModality) -> QString
		{
			return review_modality_shortcut(aModality).toString(QKeySequence::NativeText);
		}

		[[nodiscard]] auto modality_purpose(const review_modality aModality)
			-> QString
		{
			switch (aModality) {
			case review_modality::overview:
				// [[BPR-1295]]. It said Overview opened the files drawer, but
				// Overview has closed every drawer since [[BPR-0674]].
				// [[BPR-1324]]. Each segment's tooltip names its key, so a
				// compact segment keeps the hint.
				return QStringLiteral(
						   "Read the pull request overview, with every drawer closed (%1).")
					.arg(modality_key(review_modality::overview));
			case review_modality::review:
				return QStringLiteral(
						   "Review the code in the drawers you last arranged (%1). Choose "
						   "Review again to open Files and Comments.")
					.arg(modality_key(review_modality::review));
			case review_modality::discuss:
				// RFC-BPR-0146. One page, two layouts: Command-J switches them.
				return QStringLiteral(
						   "Read and answer the pull request's threads, as a Tree or as Cards (%1; %2 switches layout, and finds a thread from elsewhere).")
					.arg(modality_key(review_modality::discuss),
						 QKeySequence{ QStringLiteral("Ctrl+J") }.toString(QKeySequence::NativeText));
			case review_modality::author:
				// [[BPR-2196]]. The author's own mode, there only for them.
				return QStringLiteral("Work on your own pull request: this update, the file, and your workflow's checklist (%1).")
					.arg(modality_key(review_modality::author));
			}
			return QString{ };
		}

		/// \brief [[BPR-2197]]. A mode's glyph, one the drawers already
		/// draw: Overview the rendered post, Review the source view's
		/// brackets, Discuss the Comments tab's balloon, Author the Edit view's caret frame. The open mode's is in the
		/// highlighted-text ink, on the accent.
		[[nodiscard]] auto modality_icon(const review_modality aModality, const QPalette& aPalette, const bool aOpen) -> QIcon
		{
			const auto ink = aPalette.color(QPalette::Active, aOpen ? QPalette::HighlightedText : QPalette::ButtonText);
			switch (aModality) {
			case review_modality::overview:
				return conversation_icon(conversation_glyph::rendered, ink);
			case review_modality::review:
				return conversation_icon(conversation_glyph::source, ink);
			case review_modality::discuss:
				return conversation_icon(conversation_glyph::comment, ink);
			case review_modality::author: {
				auto palette = aPalette;
				palette.setColor(QPalette::Active, QPalette::ButtonText, ink);
				return strip_icon(strip_glyph::edit_file, palette);
			}
			}
			return QIcon{ };
		}
	} // namespace

	modality_control::modality_control(workbench_strip& aStrip, QWidget* const aParent)
		: QWidget{ aParent }
	{
		setObjectName(QStringLiteral("workbenchModalityControl"));
		setAccessibleName(QStringLiteral("Review modality"));
		setAccessibleDescription(QStringLiteral(
			"Overview, Review and Discuss presets for which drawers are open, "
			"and Author on your own pull request"));
		setFocusPolicy(Qt::NoFocus);
		auto* const row = new QHBoxLayout{ this };
		row->setContentsMargins(2, 2, 2, 2);
		row->setSpacing(2);
		for (std::size_t index = 0U; index < review_modality_count; ++index) {
			const auto  modality = static_cast<review_modality>(index);
			const auto  title    = review_modality_title(modality);
			auto* const action   = new QAction{ title, this };
			action->setObjectName(
				QStringLiteral("reviewModality%1Action").arg(title));
			action->setCheckable(true);
			action->setShortcut(review_modality_shortcut(modality));
			action->setShortcutContext(Qt::WindowShortcut);
			action->setToolTip(modality_purpose(modality));
			action->setStatusTip(action->toolTip());
			action->setIconText(title);
			// The button is not the action's default presenter: a presenter
			// re-reads its text from the action on every checked change, which
			// would drop the shortcut the segment shows beside its name. The
			// two are kept in step by hand instead.
			auto* const button = new QToolButton{ this };
			button->setObjectName(
				QStringLiteral("reviewModality%1Button").arg(title));
			// The shortcut lives on the control, not the button: an action
			// added to a tool button makes it a menu button with an arrow.
			addAction(action);
			button->setCheckable(true);
			button->setText(title);
			button->setToolTip(modality_purpose(modality));
			button->setStatusTip(button->toolTip());
			button->setToolButtonStyle(Qt::ToolButtonTextOnly);
			button->setProperty(strip_style::filled_property, true);
			button->setAccessibleName(QStringLiteral("%1 modality").arg(title));
			button->setAccessibleDescription(modality_purpose(modality));
			aStrip.adopt_button(button);
			button->setFixedHeight(strip_style::button_height - 4);
			connect(button, &QToolButton::clicked, this, [this, modality] {
				choose(modality);
			});
			connect(action, &QAction::triggered, this, [this, modality] {
				choose(modality);
			});
			Actions[index] = action;
			Buttons[index] = button;
			row->addWidget(button);
		}
		relabel();
		adopt(Current);
		// [[BPR-2196]]. Author waits until the window shows something the viewer owns.
		set_author_offered(false);
	}

	void modality_control::set_face(const fold_face aFace)
	{
		if (Face == aFace) {
			return;
		}
		Face = aFace;
		relabel();
	}

	auto modality_control::face() const noexcept -> fold_face
	{
		return Face;
	}

	void modality_control::set_reshape_observer(std::function<void()> aObserver)
	{
		ReshapeObserver = std::move(aObserver);
	}

	void modality_control::relabel()
	{
		const auto glyphs = fold_shows_glyph(Face);
		for (std::size_t index = 0U; index < review_modality_count; ++index) {
			const auto  modality = static_cast<review_modality>(index);
			const auto  title    = review_modality_title(modality);
			const auto  open     = modality == Current;
			auto* const button   = Buttons[index];
			const auto  text     = fold_text(Face, open, title, Actions[index]->shortcut().toString(QKeySequence::NativeText));
			button->setText(text);
			button->setIcon(glyphs ? modality_icon(modality, palette(), open) : QIcon{ });
			button->setToolButtonStyle(!glyphs ? Qt::ToolButtonTextOnly : text.isEmpty() ? Qt::ToolButtonIconOnly
																						 : Qt::ToolButtonTextBesideIcon);
			const auto refused = modality == review_modality::discuss && !DiscussRefusal.isEmpty();
			button->setToolTip(refused ? DiscussRefusal : fold_tooltip(text, title, modality_purpose(modality)));
		}
		updateGeometry();
	}

	void modality_control::set_dispatch(review_modality_dispatch aDispatch)
	{
		Dispatch = std::move(aDispatch);
	}

	void modality_control::adopt(const review_modality aModality)
	{
		const auto moved = Current != aModality;
		Current          = aModality;
		for (std::size_t index = 0U; index < review_modality_count; ++index) {
			const auto current = static_cast<review_modality>(index) == aModality;
			Actions[index]->setChecked(current);
			Buttons[index]->setChecked(current);
		}
		// [[BPR-2197]]. The glyphs' ink and, in the face that names the open
		// mode, its name follow the open mode.
		if (moved && fold_shows_glyph(Face)) {
			relabel();
			if (Face == fold_face::open_named && ReshapeObserver) {
				ReshapeObserver();
			}
		}
		update();
	}

	void modality_control::set_author_offered(const bool aOffered)
	{
		const auto index = static_cast<std::size_t>(review_modality::author);
		Actions[index]->setEnabled(aOffered);
		Actions[index]->setVisible(aOffered);
		Buttons[index]->setVisible(aOffered);
		updateGeometry();
		update();
	}

	auto modality_control::author_offered() const noexcept -> bool
	{
		return Actions[static_cast<std::size_t>(review_modality::author)]->isEnabled();
	}

	void modality_control::set_discuss_refusal(const QString& aRefusal)
	{
		if (DiscussRefusal == aRefusal) {
			return;
		}
		DiscussRefusal     = aRefusal;
		const auto index   = static_cast<std::size_t>(review_modality::discuss);
		const auto offered = aRefusal.isEmpty();
		const auto purpose = modality_purpose(review_modality::discuss);
		Actions[index]->setEnabled(offered);
		Actions[index]->setToolTip(offered ? purpose : aRefusal);
		Actions[index]->setStatusTip(Actions[index]->toolTip());
		Buttons[index]->setEnabled(offered);
		Buttons[index]->setStatusTip(offered ? purpose : aRefusal);
		Buttons[index]->setAccessibleDescription(offered ? purpose : aRefusal);
		relabel();
	}

	auto modality_control::current() const noexcept -> review_modality
	{
		return Current;
	}

	auto modality_control::action(const review_modality aModality) const noexcept
		-> QAction*
	{
		return Actions[static_cast<std::size_t>(aModality)];
	}

	auto modality_control::button(const review_modality aModality) const noexcept
		-> QToolButton*
	{
		return Buttons[static_cast<std::size_t>(aModality)];
	}

	void modality_control::choose(const review_modality aModality)
	{
		// A checkable action flips itself when triggered; the control shows
		// the chosen modality whatever the click did to the others.
		adopt(aModality);
		if (Dispatch) {
			Dispatch(aModality);
		}
	}

	void modality_control::changeEvent(QEvent* const aEvent)
	{
		QWidget::changeEvent(aEvent);
		// The glyphs are drawn in the palette's inks.
		if (aEvent->type() == QEvent::PaletteChange && fold_shows_glyph(Face)) {
			relabel();
		}
	}

	void modality_control::paintEvent(QPaintEvent* const aEvent)
	{
		static_cast<void>(aEvent);
		auto painter = QPainter{ this };
		painter.setRenderHint(QPainter::Antialiasing, true);
		painter.setPen(QPen{ palette().color(QPalette::Active, QPalette::Mid), 1.0 });
		painter.setBrush(palette().color(QPalette::Active, QPalette::Base));
		painter.drawRoundedRect(
			QRectF{ rect() }.adjusted(0.5, 0.5, -0.5, -0.5), 6.0, 6.0);
	}

	namespace {
		/// \brief [[BPR-1130]]. The disclosure's geometry: an inset, the
		/// triangle, a gap, the name, and the mark after it when there is one.
		constexpr int disclosure_inset    = 5;
		constexpr int disclosure_triangle = 7;
		constexpr int disclosure_gap      = 5;
		constexpr int disclosure_mark_gap = 5;
		constexpr int disclosure_height   = 22;

		/// \brief The design draws "Updates" and its triangle in a quieter ink
		/// than the comparison it names; three quarters of the text colour over
		/// the row keeps it well above the contrast a label needs.
		[[nodiscard]] auto disclosure_ink(const QPalette& aPalette, const bool aEnabled) -> QColor
		{
			const auto group = aEnabled ? QPalette::Active : QPalette::Disabled;
			const auto text  = aPalette.color(group, QPalette::WindowText);
			const auto base  = aPalette.color(group, QPalette::Window);
			return QColor::fromRgbF(
				static_cast<float>((text.redF() * 0.75) + (base.redF() * 0.25)),
				static_cast<float>((text.greenF() * 0.75) + (base.greenF() * 0.25)),
				static_cast<float>((text.blueF() * 0.75) + (base.blueF() * 0.25)));
		}
	} // namespace

	updates_disclosure::updates_disclosure(QWidget* const aParent)
		: QToolButton{ aParent }
	{
		setObjectName(QStringLiteral("reviewBarUpdates"));
		setCheckable(true);
		setFocusPolicy(Qt::StrongFocus);
		setToolButtonStyle(Qt::ToolButtonTextOnly);
		setAttribute(Qt::WA_Hover, true);
		setAccessibleName(QStringLiteral("Updates"));
	}

	void updates_disclosure::set_open(const bool aOpen)
	{
		Open = aOpen;
		setArrowType(aOpen ? Qt::DownArrow : Qt::RightArrow);
		setChecked(aOpen);
		update();
	}

	auto updates_disclosure::open() const noexcept -> bool
	{
		return Open;
	}

	void updates_disclosure::set_history_marked(const bool aMarked)
	{
		if (Marked == aMarked) {
			return;
		}
		Marked = aMarked;
		updateGeometry();
		update();
	}

	auto updates_disclosure::history_marked() const noexcept -> bool
	{
		return Marked;
	}

	auto updates_disclosure::sizeHint() const -> QSize
	{
		// A warning arriving or clearing must not move the adjacent comparison.
		const auto width = disclosure_inset + disclosure_triangle + disclosure_gap
			+ fontMetrics().horizontalAdvance(text()) + disclosure_inset
			+ disclosure_mark_gap + epoch_line::history_mark_size;
		return QSize{ width, std::max(disclosure_height, fontMetrics().height() + 6) };
	}

	auto updates_disclosure::minimumSizeHint() const -> QSize
	{
		return sizeHint();
	}

	void updates_disclosure::paintEvent(QPaintEvent* const aEvent)
	{
		static_cast<void>(aEvent);
		// Painted whole: the review bar frames its presenters, and a
		// disclosure is a line of text with its triangle, not a button. The
		// arrow says the state, so a checked highlight would say it twice.
		auto painter = QPainter{ this };
		painter.setRenderHint(QPainter::Antialiasing, true);
		const auto& colours = palette();
		const auto  enabled = isEnabled();
		const auto  frame   = QRect{ 0, (height() - disclosure_height) / 2, width(), disclosure_height };
		if (enabled && (isDown() || underMouse())) {
			auto hover = colours.color(QPalette::Active, QPalette::Mid);
			hover.setAlpha(isDown() ? 110 : 60);
			painter.setPen(Qt::NoPen);
			painter.setBrush(hover);
			painter.drawRoundedRect(QRectF{ frame }.adjusted(0.5, 0.5, -0.5, -0.5), 5.0, 5.0);
		}
		const auto ink    = disclosure_ink(colours, enabled);
		const auto middle = static_cast<qreal>(frame.center().y()) + 0.5;
		const auto left   = static_cast<qreal>(disclosure_inset);
		const auto side   = static_cast<qreal>(disclosure_triangle);
		auto       arrow  = QPainterPath{ };
		if (Open) {
			arrow.moveTo(left, middle - (side * 0.3));
			arrow.lineTo(left + side, middle - (side * 0.3));
			arrow.lineTo(left + (side / 2.0), middle + (side * 0.45));
		} else {
			arrow.moveTo(left + (side * 0.15), middle - (side / 2.0));
			arrow.lineTo(left + (side * 0.9), middle);
			arrow.lineTo(left + (side * 0.15), middle + (side / 2.0));
		}
		arrow.closeSubpath();
		painter.setPen(Qt::NoPen);
		painter.setBrush(ink);
		painter.drawPath(arrow);
		const auto textLeft  = disclosure_inset + disclosure_triangle + disclosure_gap;
		const auto textWidth = fontMetrics().horizontalAdvance(text());
		painter.setPen(ink);
		painter.drawText(QRect{ textLeft, frame.top(), textWidth + 1, frame.height() }, Qt::AlignLeft | Qt::AlignVCenter, text());
		if (Marked) {
			epoch_line::paint_history_mark(
				painter,
				QRect{ textLeft + textWidth + disclosure_mark_gap, frame.top(), epoch_line::history_mark_size, frame.height() },
				colours);
		}
		if (hasFocus()) {
			// [[BPR-1157]]. The window's focus ring, as the review bar's buttons
			// draw it: a style's focus rectangle is nothing at all on macOS.
			constexpr auto inset = focus_ring_width / 2.0;
			painter.setPen(QPen{ focus_ring_colour(colours, QPalette::Window), focus_ring_width });
			painter.setBrush(Qt::NoBrush);
			painter.drawRoundedRect(QRectF{ frame }.adjusted(inset, inset, -inset, -inset), 5.0 - inset, 5.0 - inset);
		}
	}

	namespace {
		constexpr int chip_height  = 24;
		constexpr int chip_padding = 9;
		constexpr int chip_dot     = 7;
		constexpr int chip_gap     = 6;
	}

	review_progress_chip::review_progress_chip(QWidget* const aParent)
		: QToolButton{ aParent }
	{
		setObjectName(QStringLiteral("reviewBarReviewChip"));
		setText(QStringLiteral("Finish review"));
		setFocusPolicy(Qt::StrongFocus);
		setCursor(Qt::PointingHandCursor);
		setAttribute(Qt::WA_Hover, true);
		setAccessibleName(QStringLiteral("Finish review"));
		set_count(0U, false);
	}

	void review_progress_chip::set_count(const std::size_t aPending, const bool aSubmitting)
	{
		Pending             = aPending;
		Submitting          = aSubmitting;
		const auto comments = Pending == 1U ? QStringLiteral("one pending comment") : QStringLiteral("%1 pending comments").arg(Pending);
		const auto said     = Submitting ? QStringLiteral("Your review is being submitted.") : QStringLiteral("Your review holds %1.").arg(comments);
		setAccessibleDescription(QStringLiteral("%1 Finish review opens its summary in Discuss.").arg(said));
		// [[BPR-1345]] v002. Its key, named where it is.
		const auto key = QKeySequence{ Qt::CTRL | Qt::ALT | Qt::Key_Return }.toString(QKeySequence::NativeText);
		setToolTip(QStringLiteral("Finish review  %1\n%2 It opens the summary in Discuss, where you submit it.").arg(key, said));
		updateGeometry();
		update();
	}

	auto review_progress_chip::pending() const noexcept -> std::size_t { return Pending; }
	auto review_progress_chip::submitting() const noexcept -> bool { return Submitting; }

	auto review_progress_chip::summary() const -> QString
	{
		return Submitting ? QStringLiteral("Review \u00B7 submitting") : QStringLiteral("Review \u00B7 %1 pending").arg(Pending);
	}

	auto review_progress_chip::segment_width() const -> int
	{
		auto bold = font();
		bold.setWeight(QFont::DemiBold);
		return chip_padding + chip_dot + chip_gap + QFontMetrics{ bold }.horizontalAdvance(summary()) + chip_padding;
	}

	auto review_progress_chip::sizeHint() const -> QSize
	{
		auto bold = font();
		bold.setWeight(QFont::DemiBold);
		const auto action = chip_padding + QFontMetrics{ bold }.horizontalAdvance(text()) + chip_padding;
		return QSize{ segment_width() + action, std::max(chip_height, fontMetrics().height() + 8) };
	}

	auto review_progress_chip::minimumSizeHint() const -> QSize
	{
		return sizeHint();
	}

	void review_progress_chip::paintEvent(QPaintEvent* const aEvent)
	{
		static_cast<void>(aEvent);
		auto painter = QPainter{ this };
		painter.setRenderHint(QPainter::Antialiasing, true);
		const auto& colours = palette();
		const auto  group   = isEnabled() ? QPalette::Active : QPalette::Disabled;
		auto        accent  = colours.color(group, QPalette::Highlight);
		if (isDown()) {
			accent = accent.darker(112);
		} else if (underMouse() && isEnabled()) {
			accent = accent.lighter(106);
		}
		const auto tall  = std::min(height(), std::max(chip_height, fontMetrics().height() + 8));
		const auto frame = QRectF{ 0.75, (height() - tall) / 2.0 + 0.75, width() - 1.5, tall - 1.5 };
		const auto split = static_cast<qreal>(segment_width());
		auto       tint  = accent;
		tint.setAlpha(34);
		// The tint under the count, then the accent under the action, inside
		// one rounded edge.
		auto outline = QPainterPath{ };
		outline.addRoundedRect(frame, 6.0, 6.0);
		painter.setClipPath(outline);
		painter.fillRect(QRectF{ frame.left(), frame.top(), split - frame.left(), frame.height() }, tint);
		painter.fillRect(QRectF{ split, frame.top(), frame.right() - split, frame.height() }, accent);
		painter.setClipping(false);
		painter.setPen(QPen{ accent, 1.5 });
		painter.setBrush(Qt::NoBrush);
		painter.drawPath(outline);
		const auto middle = frame.center().y();
		painter.setPen(Qt::NoPen);
		painter.setBrush(accent);
		painter.drawEllipse(QPointF{ chip_padding + (chip_dot / 2.0), middle }, chip_dot / 2.0, chip_dot / 2.0);
		auto bold = font();
		bold.setWeight(QFont::DemiBold);
		painter.setFont(bold);
		const auto left = static_cast<qreal>(chip_padding + chip_dot + chip_gap);
		painter.setPen(colours.color(group, QPalette::WindowText));
		painter.drawText(QRectF{ left, frame.top(), split - left, frame.height() }, Qt::AlignLeft | Qt::AlignVCenter, summary());
		painter.setPen(colours.color(group, QPalette::HighlightedText));
		painter.drawText(QRectF{ split, frame.top(), frame.right() - split, frame.height() }, Qt::AlignCenter, text());
	}
} // namespace bpr::qt
