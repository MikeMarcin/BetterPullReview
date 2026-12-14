#include "feedback_parts.hpp"

#include "agent_card_frame.hpp"
#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/identity_avatar.hpp"
#include "bpr/qt/keyboard_focus_ring.hpp"
#include "button_surface.hpp"

#include <QApplication>
#include <QEnterEvent>
#include <QFocusEvent>
#include <QFontMetricsF>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>

#include <algorithm>
#include <cmath>

namespace bpr::qt::feedback_parts {
	namespace {
		constexpr auto face_side      = 22;
		constexpr auto segment_width  = 14.0;
		constexpr auto segment_gap    = 3.0;
		constexpr auto segment_height = 3.0;
		constexpr auto note_corner    = 6.0;

		[[nodiscard]] auto ink_of(const QPalette& aPalette) -> QColor { return aPalette.color(QPalette::Active, QPalette::WindowText); }
		[[nodiscard]] auto ground_of(const QPalette& aPalette) -> QColor { return aPalette.color(QPalette::Active, QPalette::Window); }

		[[nodiscard]] auto luminance(const QColor& aColour) -> double
		{
			const auto channel = [](const double aValue) { return aValue <= 0.04045 ? aValue / 12.92 : std::pow((aValue + 0.055) / 1.055, 2.4); };
			return 0.2126 * channel(aColour.redF()) + 0.7152 * channel(aColour.greenF()) + 0.0722 * channel(aColour.blueF());
		}

		[[nodiscard]] auto reads(const QColor& aInk, const QColor& aGround) -> bool
		{
			const auto light = std::max(luminance(aGround), luminance(aInk));
			const auto dark  = std::min(luminance(aGround), luminance(aInk));
			return (light + 0.05) / (dark + 0.05) >= 4.5;
		}

		[[nodiscard]] auto translucent(QColor aColour, const int aAlpha) -> QColor
		{
			aColour.setAlpha(aAlpha);
			return aColour;
		}

		/// A step smaller and semibold: a word that stands beside the words
		/// a card is read for. Relative, so it follows the interface's size.
		[[nodiscard]] auto pill_font(QFont aFont) -> QFont
		{
			aFont.setPointSizeF(aFont.pointSizeF() * 0.92);
			aFont.setWeight(QFont::DemiBold);
			return aFont;
		}

		[[nodiscard]] auto words_width(const QFontMetricsF& aMetrics, const QString& aWords) -> int { return static_cast<int>(std::ceil(aMetrics.horizontalAdvance(aWords))); }

		constexpr auto decision_padding = 14;
		constexpr auto decision_zone    = 24;
		constexpr auto decision_corner  = 6.0;

		[[nodiscard]] auto decision_size(const QAbstractButton& aButton, const bool aMenu) -> QSize
		{
			const auto metrics = QFontMetricsF{ aButton.font() };
			return { words_width(metrics, aButton.text()) + (2 * decision_padding) + (aMenu ? decision_zone : 0), static_cast<int>(std::ceil(metrics.height())) + 14 };
		}

		/// Draws a decision: its fill, its words, and the chevron's zone when it has one.
		void paint_decision(QAbstractButton& aButton, const QRect& aZone, const bool aKeyboardFocus)
		{
			auto painter = QPainter{ &aButton };
			painter.setRenderHint(QPainter::Antialiasing, true);
			const auto& colours = aButton.palette();
			const auto  ground  = ground_of(colours);
			const auto  runs    = agent_run_control(aButton);
			auto        fill    = runs ? agent_accent(colours) : colours.color(QPalette::Active, QPalette::Highlight);
			auto        words   = runs ? ground : colours.color(QPalette::Active, QPalette::HighlightedText);
			if (!aButton.isEnabled()) {
				fill  = agent_card::mixed(ground, fill, 0.38);
				words = agent_card::mixed(fill, words, 0.85);
			} else if (aButton.isDown()) {
				fill = agent_card::mixed(fill, ink_of(colours), 0.20);
			} else if (aButton.underMouse()) {
				fill = agent_card::mixed(fill, ink_of(colours), 0.09);
			}
			const auto box = QRectF{ aButton.rect() }.adjusted(0.5, 0.5, -0.5, -0.5);
			painter.setPen(Qt::NoPen);
			painter.setBrush(fill);
			painter.drawRoundedRect(box, decision_corner, decision_corner);
			auto label = aButton.rect();
			if (aZone.isValid()) {
				label.setRight(aZone.left() - 1);
				painter.setPen(QPen{ agent_card::mixed(fill, words, 0.35), 1.0 });
				painter.drawLine(QPointF{ aZone.left() + 0.5, box.top() + 6.0 }, QPointF{ aZone.left() + 0.5, box.bottom() - 6.0 });
				paint_button_menu_indicator(painter, QRectF{ aZone }, words);
			}
			painter.setPen(words);
			painter.setFont(aButton.font());
			painter.drawText(label, Qt::AlignCenter, aButton.text());
			if (aButton.hasFocus() && aKeyboardFocus) {
				painter.setPen(QPen{ focus_ring_colour(colours, QPalette::Window), focus_ring_width });
				painter.setBrush(Qt::NoBrush);
				painter.drawRoundedRect(QRectF{ aButton.rect() }.adjusted(1.0, 1.0, -1.0, -1.0), decision_corner, decision_corner);
			}
		}

		/// A push button's words, a little heavier. The size is set outright:
		/// a tool button otherwise takes its own class's smaller one.
		[[nodiscard]] auto decision_font() -> QFont
		{
			auto font = QApplication::font("QPushButton");
			font.setPointSizeF(font.pointSizeF());
			font.setWeight(QFont::DemiBold);
			return font;
		}
	} // namespace

	auto disposition_words(const core::feedback_disposition aDisposition) -> QString
	{
		switch (aDisposition) {
		case core::feedback_disposition::fix:                  return QCoreApplication::translate("bpr::qt::feedback_parts", "Fix");
		case core::feedback_disposition::reply_only:           return QCoreApplication::translate("bpr::qt::feedback_parts", "Reply only");
		case core::feedback_disposition::wont_change:          return QCoreApplication::translate("bpr::qt::feedback_parts", "Won't change");
		case core::feedback_disposition::already_addressed:    return QCoreApplication::translate("bpr::qt::feedback_parts", "Already addressed");
		case core::feedback_disposition::not_from_this_change: return QCoreApplication::translate("bpr::qt::feedback_parts", "Not from this change");
		}
		return { };
	}

	auto disposition_ink(const core::feedback_disposition aDisposition, const QPalette& aPalette) -> QColor
	{
		const auto night = agent_card::dark(aPalette);
		switch (aDisposition) {
		case core::feedback_disposition::fix:               return night ? QColor{ 63, 185, 80 } : QColor{ 26, 127, 55 };
		case core::feedback_disposition::reply_only:        return night ? QColor{ 57, 197, 207 } : QColor{ 10, 116, 128 };
		case core::feedback_disposition::already_addressed: return night ? QColor{ 88, 166, 255 } : QColor{ 9, 105, 218 };
		case core::feedback_disposition::wont_change:
		case core::feedback_disposition::not_from_this_change:
			break;
		}
		return aPalette.color(QPalette::Active, QPalette::PlaceholderText);
	}

	namespace {
		/// `aColour`, moved toward the text's ink only as far as it must to read on the window.
		[[nodiscard]] auto read_on_window(const QColor& aColour, const QPalette& aPalette) -> QColor
		{
			const auto ground = ground_of(aPalette);
			const auto text   = ink_of(aPalette);
			for (auto step = 0; step <= 10; ++step) {
				if (const auto ink = agent_card::mixed(aColour, text, step / 10.0); reads(ink, ground)) {
					return ink;
				}
			}
			return text;
		}
	} // namespace

	auto new_ink(const QPalette& aPalette) -> QColor
	{
		return read_on_window(aPalette.color(QPalette::Active, QPalette::Highlight), aPalette);
	}

	auto link_ink(const QPalette& aPalette) -> QColor
	{
		return read_on_window(aPalette.color(QPalette::Active, QPalette::Link), aPalette);
	}

	auto rule_colour(const QPalette& aPalette) -> QColor
	{
		return agent_card::mixed(ground_of(aPalette), ink_of(aPalette), 0.16);
	}

	// --- hairline ---------------------------------------------------------------------

	hairline::hairline(QWidget* const aParent, const int aInset)
		: QWidget{ aParent }
		, Inset{ aInset }
	{
		setFixedHeight(1);
		setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
		setAttribute(Qt::WA_TransparentForMouseEvents, true);
	}

	void hairline::set_drawn(const bool aDrawn)
	{
		if (Drawn != aDrawn) {
			Drawn = aDrawn;
			update();
		}
	}

	void hairline::paintEvent(QPaintEvent* /*aEvent*/)
	{
		if (!Drawn) {
			return;
		}
		auto painter = QPainter{ this };
		painter.fillRect(rect().adjusted(Inset, 0, -Inset, 0), rule_colour(palette()));
	}

	// --- decision_button --------------------------------------------------------------

	decision_button::decision_button(const QString& aText, QWidget* const aParent)
		: QPushButton{ aText, aParent }
	{
		setAttribute(Qt::WA_Hover, true);
		// Laid out by the rect it paints, not the platform's bezel.
		setAttribute(Qt::WA_LayoutUsesWidgetRect);
		setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
		setFont(decision_font());
	}

	auto decision_button::sizeHint() const -> QSize
	{
		return decision_size(*this, false);
	}

	void decision_button::focusInEvent(QFocusEvent* const aEvent)
	{
		update_button_keyboard_focus(KeyboardFocus, *aEvent);
		QPushButton::focusInEvent(aEvent);
	}

	void decision_button::paintEvent(QPaintEvent* /*aEvent*/)
	{
		paint_decision(*this, QRect{ }, KeyboardFocus);
	}

	// --- decision_menu_button ---------------------------------------------------------

	decision_menu_button::decision_menu_button(QWidget* const aParent)
		: QToolButton{ aParent }
	{
		setToolButtonStyle(Qt::ToolButtonTextOnly);
		setPopupMode(QToolButton::MenuButtonPopup);
		setFocusPolicy(Qt::TabFocus);
		setAttribute(Qt::WA_Hover, true);
		setAttribute(Qt::WA_LayoutUsesWidgetRect);
		setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
		// The words of a push button, not a toolbar's smaller ones.
		setFont(decision_font());
	}

	auto decision_menu_button::sizeHint() const -> QSize
	{
		return decision_size(*this, menu() != nullptr);
	}

	auto decision_menu_button::menu_zone() const -> QRect
	{
		return menu() == nullptr ? QRect{ } : QRect{ width() - decision_zone, 0, decision_zone, height() };
	}

	void decision_menu_button::mousePressEvent(QMouseEvent* const aEvent)
	{
		// The zone it draws is the zone that opens: the style's own split
		// differs by platform, and its chevron stood outside the button.
		if (aEvent->button() == Qt::LeftButton && menu_zone().contains(aEvent->position().toPoint())) {
			showMenu();
			return;
		}
		// NOLINTNEXTLINE(bugprone-parent-virtual-call): QToolButton's own press opens the menu in the style's zone, not the one drawn here.
		QAbstractButton::mousePressEvent(aEvent);
	}

	void decision_menu_button::focusInEvent(QFocusEvent* const aEvent)
	{
		update_button_keyboard_focus(KeyboardFocus, *aEvent);
		QToolButton::focusInEvent(aEvent);
	}

	void decision_menu_button::paintEvent(QPaintEvent* /*aEvent*/)
	{
		paint_decision(*this, menu_zone(), KeyboardFocus);
	}

	// --- stage_rail -------------------------------------------------------------------

	stage_rail::stage_rail(QWidget* const aParent)
		: QWidget{ aParent }
	{
		setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
		setAttribute(Qt::WA_TransparentForMouseEvents, true);
	}

	void stage_rail::set_stage(const int aCurrent, const int aCount)
	{
		if (Current == aCurrent && Count == aCount) {
			return;
		}
		Current = aCurrent;
		Count   = std::max(aCount, 1);
		updateGeometry();
		update();
	}

	auto stage_rail::sizeHint() const -> QSize
	{
		const auto width = Count * segment_width + (Count - 1) * segment_gap;
		return { static_cast<int>(std::ceil(width)), fontMetrics().height() };
	}

	void stage_rail::paintEvent(QPaintEvent* /*aEvent*/)
	{
		auto painter = QPainter{ this };
		painter.setRenderHint(QPainter::Antialiasing, true);
		painter.setPen(Qt::NoPen);
		const auto ground = ground_of(palette());
		const auto ink    = ink_of(palette());
		const auto top    = (height() - segment_height) / 2.0;
		for (auto stage = 0; stage < Count; ++stage) {
			// Here in the ink, done a step back, to come as a faint track.
			painter.setBrush(stage == Current ? ink : agent_card::mixed(ground, ink, stage < Current ? 0.5 : 0.16));
			painter.drawRoundedRect(QRectF{ stage * (segment_width + segment_gap), top, segment_width, segment_height }, segment_height / 2.0, segment_height / 2.0);
		}
	}

	// --- select_face ------------------------------------------------------------------

	select_face::select_face(QWidget* const aParent)
		: QAbstractButton{ aParent }
	{
		setCheckable(true);
		setFocusPolicy(Qt::TabFocus);
		setCursor(Qt::PointingHandCursor);
		setAttribute(Qt::WA_Hover, true);
		setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
		new keyboard_focus_ring{ *this, QStringLiteral("workbenchFeedbackSelectFocus") };
	}

	void select_face::set_person(const QString& aLogin)
	{
		Login       = aLogin;
		FailedCheck = false;
		update();
	}

	void select_face::set_selects(const bool aSelects)
	{
		setFocusPolicy(aSelects ? Qt::TabFocus : Qt::NoFocus);
		setCursor(aSelects ? Qt::PointingHandCursor : Qt::ArrowCursor);
		setAttribute(Qt::WA_TransparentForMouseEvents, !aSelects);
	}

	void select_face::set_failed_check()
	{
		Login.clear();
		FailedCheck = true;
		update();
	}

	auto select_face::sizeHint() const -> QSize
	{
		return { face_side, face_side };
	}

	void select_face::enterEvent(QEnterEvent* const aEvent)
	{
		update();
		QAbstractButton::enterEvent(aEvent);
	}

	void select_face::leaveEvent(QEvent* const aEvent)
	{
		update();
		QAbstractButton::leaveEvent(aEvent);
	}

	void select_face::paintEvent(QPaintEvent* /*aEvent*/)
	{
		auto painter = QPainter{ this };
		painter.setRenderHint(QPainter::Antialiasing, true);
		const auto box  = QRectF{ rect() }.adjusted(1.0, 1.0, -1.0, -1.0);
		const auto blue = new_ink(palette());
		if (isChecked()) {
			// Selected: the face gives way to a tick in the writing blue.
			painter.setPen(Qt::NoPen);
			painter.setBrush(blue);
			painter.drawEllipse(box);
			auto tick = QPainterPath{ QPointF{ box.left() + box.width() * 0.28, box.top() + box.height() * 0.53 } };
			tick.lineTo(box.left() + box.width() * 0.44, box.top() + box.height() * 0.68);
			tick.lineTo(box.left() + box.width() * 0.73, box.top() + box.height() * 0.34);
			painter.setPen(QPen{ ground_of(palette()), 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin });
			painter.setBrush(Qt::NoBrush);
			painter.drawPath(tick);
			return;
		}
		if (FailedCheck) {
			// A failed check: red is failing, and only that.
			const auto red = agent_card::danger_red(palette());
			painter.setPen(QPen{ red, 1.5 });
			painter.setBrush(translucent(red, 28));
			painter.drawEllipse(box.adjusted(0.75, 0.75, -0.75, -0.75));
			const auto reach = box.width() * 0.17;
			const auto mid   = box.center();
			painter.setPen(QPen{ red, 1.8, Qt::SolidLine, Qt::RoundCap });
			painter.drawLine(QPointF{ mid.x() - reach, mid.y() - reach }, QPointF{ mid.x() + reach, mid.y() + reach });
			painter.drawLine(QPointF{ mid.x() + reach, mid.y() - reach }, QPointF{ mid.x() - reach, mid.y() + reach });
		} else {
			paint_identity_avatar(painter, box, { .Identity = Login }, identity_avatar_grounds_of(palette()), font());
		}
		if (underMouse()) {
			// Under the pointer: it can be selected.
			painter.setPen(QPen{ blue, 1.5 });
			painter.setBrush(Qt::NoBrush);
			painter.drawEllipse(QRectF{ rect() }.adjusted(0.75, 0.75, -0.75, -0.75));
		}
	}

	// --- disposition_pill -------------------------------------------------------------

	disposition_pill::disposition_pill(QWidget* const aParent)
		: QToolButton{ aParent }
	{
		setPopupMode(QToolButton::InstantPopup);
		setToolButtonStyle(Qt::ToolButtonTextOnly);
		setFocusPolicy(Qt::TabFocus);
		setAttribute(Qt::WA_Hover, true);
		setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
		setFont(pill_font(font()));
		set_disposition(std::nullopt);
	}

	void disposition_pill::set_disposition(const std::optional<core::feedback_disposition> aDisposition)
	{
		Disposition = aDisposition;
		setText(aDisposition ? disposition_words(*aDisposition) : QCoreApplication::translate("bpr::qt::feedback_parts", "Not decided"));
		updateGeometry();
		update();
	}

	auto disposition_pill::sizeHint() const -> QSize
	{
		const auto metrics = QFontMetricsF{ font() };
		const auto height  = static_cast<int>(std::ceil(metrics.height())) + 6;
		return { words_width(metrics, text()) + height + chip_menu_indicator, height };
	}

	void disposition_pill::focusInEvent(QFocusEvent* const aEvent)
	{
		update_button_keyboard_focus(KeyboardFocus, *aEvent);
		QToolButton::focusInEvent(aEvent);
	}

	void disposition_pill::paintEvent(QPaintEvent* /*aEvent*/)
	{
		auto painter = QPainter{ this };
		painter.setRenderHint(QPainter::Antialiasing, true);
		const auto ink    = isEnabled() ? (Disposition ? disposition_ink(*Disposition, palette()) : palette().color(QPalette::Active, QPalette::PlaceholderText))
										: agent_card::mixed(ground_of(palette()), ink_of(palette()), 0.35);
		const auto box    = QRectF{ rect() }.adjusted(0.5, 0.5, -0.5, -0.5);
		const auto radius = box.height() / 2.0;
		painter.setPen(QPen{ ink, 1.0 });
		painter.setBrush(isDown() ? translucent(ink, 56) : underMouse() && isEnabled() ? translucent(ink, 28)
																					   : QColor{ Qt::transparent });
		painter.drawRoundedRect(box, radius, radius);
		const auto cap   = box.height() / 2.0;
		const auto words = QRectF{ box.left() + cap, box.top(), box.width() - (2.0 * cap) - chip_menu_indicator, box.height() };
		painter.setFont(font());
		painter.drawText(words, Qt::AlignVCenter | Qt::AlignLeft, text());
		paint_button_menu_indicator(painter, QRectF{ words.right(), box.top(), static_cast<qreal>(chip_menu_indicator) + (cap / 2.0), box.height() }, ink);
		if (hasFocus() && KeyboardFocus) {
			painter.setPen(QPen{ focus_ring_colour(palette(), QPalette::Window), focus_ring_width });
			painter.setBrush(Qt::NoBrush);
			painter.drawRoundedRect(QRectF{ rect() }.adjusted(1.0, 1.0, -1.0, -1.0), radius, radius);
		}
	}

	// --- place_link -------------------------------------------------------------------

	place_link::place_link(QWidget* const aParent)
		: QAbstractButton{ aParent }
	{
		setAttribute(Qt::WA_Hover, true);
		setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
		set_opens(false);
		new keyboard_focus_ring{ *this, QStringLiteral("workbenchFeedbackPlaceFocus") };
	}

	void place_link::set_opens(const bool aOpens)
	{
		Opens = aOpens;
		setFocusPolicy(aOpens ? Qt::TabFocus : Qt::NoFocus);
		setCursor(aOpens ? Qt::PointingHandCursor : Qt::ArrowCursor);
		setAttribute(Qt::WA_TransparentForMouseEvents, !aOpens);
		update();
	}

	auto place_link::sizeHint() const -> QSize
	{
		const auto metrics = QFontMetricsF{ font() };
		return { words_width(metrics, text()) + 2, static_cast<int>(std::ceil(metrics.height())) + 2 };
	}

	auto place_link::minimumSizeHint() const -> QSize
	{
		// Its name and line whatever the path before them: "…name.cpp:12".
		const auto metrics = QFontMetricsF{ font() };
		const auto tail    = text().mid(std::max<qsizetype>(text().lastIndexOf(QLatin1Char('/')) + 1, text().size() - 16));
		return { std::min(sizeHint().width(), words_width(metrics, QStringLiteral("…") + tail.right(12)) + 2), sizeHint().height() };
	}

	void place_link::enterEvent(QEnterEvent* const aEvent)
	{
		update();
		QAbstractButton::enterEvent(aEvent);
	}

	void place_link::leaveEvent(QEvent* const aEvent)
	{
		update();
		QAbstractButton::leaveEvent(aEvent);
	}

	void place_link::paintEvent(QPaintEvent* /*aEvent*/)
	{
		auto       painter = QPainter{ this };
		const auto over    = Opens && (underMouse() || isDown());
		auto       face    = font();
		face.setUnderline(over);
		painter.setFont(face);
		painter.setPen(over ? ink_of(palette()) : palette().color(QPalette::Active, QPalette::PlaceholderText));
		const auto metrics = QFontMetrics{ face };
		painter.drawText(rect().adjusted(1, 0, -1, 0), Qt::AlignVCenter | Qt::AlignLeft, metrics.elidedText(text(), Qt::ElideMiddle, std::max(0, width() - 2)));
	}

	// --- note -------------------------------------------------------------------------

	note::note(const note_look aLook, QWidget* const aParent)
		: QFrame{ aParent }
		, Look{ aLook }
	{
		setFrameShape(QFrame::NoFrame);
		fit_margins();
	}

	void note::set_look(const note_look aLook)
	{
		if (Look != aLook) {
			Look = aLook;
			fit_margins();
			update();
		}
	}

	void note::fit_margins()
	{
		// Words that were taken stand beside a rule; words that wait stand in a box.
		if (Look == note_look::taken) {
			setContentsMargins(10, 1, 0, 1);
		} else {
			setContentsMargins(9, 7, 8, 8);
		}
	}

	void note::paintEvent(QPaintEvent* /*aEvent*/)
	{
		auto painter = QPainter{ this };
		painter.setRenderHint(QPainter::Antialiasing, true);
		const auto ground = ground_of(palette());
		const auto ink    = ink_of(palette());
		if (Look == note_look::taken) {
			painter.setPen(Qt::NoPen);
			painter.setBrush(agent_card::mixed(ground, ink, 0.22));
			painter.drawRoundedRect(QRectF{ 0.0, 1.0, 2.0, height() - 2.0 }, 1.0, 1.0);
			return;
		}
		const auto box  = QRectF{ rect() }.adjusted(0.75, 0.75, -0.75, -0.75);
		auto       line = QPen{ agent_card::mixed(ground, ink, 0.34), 1.2, Qt::DashLine };
		auto       wash = QColor{ Qt::transparent };
		if (Look == note_look::agent) {
			// Dashed until a person takes it (RFC-BPR-0085, principle 3).
			const auto accent = agent_accent(palette());
			line              = QPen{ agent_card::mixed(ground, accent, 0.62), 1.2, Qt::DashLine };
			wash              = translucent(accent, agent_card::dark(palette()) ? 30 : 16);
		} else if (Look == note_look::attention) {
			const auto amber = agent_card::warning_amber(palette());
			line             = QPen{ agent_card::mixed(ground, amber, 0.75), 1.2, Qt::DashLine };
			wash             = translucent(amber, agent_card::dark(palette()) ? 34 : 26);
		}
		painter.setPen(line);
		painter.setBrush(wash);
		painter.drawRoundedRect(box, note_corner, note_corner);
	}
} // namespace bpr::qt::feedback_parts
