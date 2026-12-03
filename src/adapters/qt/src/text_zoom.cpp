#include "bpr/qt/text_zoom.hpp"

#include "bpr/qt/quiet_push_button.hpp"

#include <QApplication>
#include <QEvent>
#include <QNativeGestureEvent>
#include <QObject>
#include <QPointer>
#include <QPushButton>
#include <QVariant>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>
#include <vector>

namespace bpr::qt {
	namespace {
		/// On a reading surface: that it is one.
		constexpr auto root_property = "bprTextZoomRoot";
		/// On a reading surface: the scale its fonts are drawn at now.
		constexpr auto applied_property = "bprTextZoomApplied";
		/// On a window: the text zoom it draws its reading surfaces at.
		constexpr auto window_property = "bprTextZoomPercent";
		/// On a part inside a reading surface: kept at the interface's size.
		constexpr auto fixed_property = "bprTextZoomFixed";
		/// On a part: the native push buttons inside it keep the interface's
		/// size.
		constexpr auto native_buttons_property = "bprTextZoomNativeButtons";

		[[nodiscard]] auto is_root(const QWidget& aWidget) -> bool { return aWidget.property(root_property).toBool(); }

		[[nodiscard]] auto is_fixed(const QWidget& aWidget) -> bool { return aWidget.property(fixed_property).toBool(); }

		[[nodiscard]] auto applied_of(const QWidget& aRoot) -> qreal
		{
			const auto applied = aRoot.property(applied_property);
			return applied.isValid() ? applied.toReal() : 1.0;
		}

		[[nodiscard]] auto wanted_of(const QWidget& aRoot) -> qreal
		{
			return static_cast<qreal>(text_zoom_percent(*aRoot.window())) / 100.0;
		}

		/// \brief One part's font as it was before a zoom moved.
		struct part_font
		{
			QPointer<QWidget> Part;
			QFont             Font;
		};

		/// \brief \p aRoot and every part drawn inside it, parents first.
		///
		/// \details A window inside (a popup, a dialog) is its own and a
		/// nested surface keeps its own zoom, so neither is taken.
		void collect_parts(QWidget& aWidget, std::vector<part_font>& aParts)
		{
			aParts.push_back({ .Part = &aWidget, .Font = aWidget.font() });
			for (auto* const child : aWidget.findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) {
				if (!child->isWindow() && !is_root(*child) && !is_fixed(*child)) {
					collect_parts(*child, aParts);
				}
			}
		}

		/// \brief \p aFont \p aRatio times as large, to the hundredth of a point.
		[[nodiscard]] auto scaled_font(QFont aFont, const qreal aRatio) -> QFont
		{
			if (aFont.pointSizeF() > 0.0) {
				aFont.setPointSizeF(std::max(1.0, std::round(aFont.pointSizeF() * aRatio * 100.0) / 100.0));
			} else if (aFont.pixelSize() > 0) {
				aFont.setPixelSize(std::max(1, static_cast<int>(std::lround(aFont.pixelSize() * aRatio))));
			}
			return aFont;
		}

		[[nodiscard]] auto same_size(const QFont& aOne, const QFont& aOther) -> bool
		{
			if (aOther.pointSizeF() > 0.0) {
				return std::abs(aOne.pointSizeF() - aOther.pointSizeF()) < 0.005;
			}
			return aOne.pixelSize() == aOther.pixelSize();
		}

		/// \brief Gives \p aPart \p aWanted's size, keeping everything else
		/// of its own font.
		void resize_font(QWidget& aPart, const QFont& aWanted)
		{
			auto font = aPart.font();
			if (aWanted.pointSizeF() > 0.0) {
				font.setPointSizeF(aWanted.pointSizeF());
			} else {
				font.setPixelSize(aWanted.pixelSize());
			}
			aPart.setFont(font);
		}

		/// \brief Draws \p aRoot at \p aWanted.
		///
		/// \details The surface's new scale is set before any font moves, so a
		/// part that answers its font change by deriving another font (a code
		/// block, a heading) already reads the new zoom. Every size is taken
		/// first: a part that followed its parent, or was given its new font
		/// by a part above it, is at its target when reached and is left be.
		void rescale(QWidget& aRoot, const qreal aWanted)
		{
			const auto applied = applied_of(aRoot);
			if (std::abs(applied - aWanted) < 0.0001) {
				return;
			}
			auto parts = std::vector<part_font>{ };
			collect_parts(aRoot, parts);
			aRoot.setProperty(applied_property, aWanted);
			const auto ratio = aWanted / applied;
			// Back at the interface's own size the surface inherits again, so
			// a later change of the desktop's font still reaches it.
			if (std::abs(aWanted - 1.0) < 0.0001) {
				aRoot.setFont(QFont{ });
			}
			for (const auto& [part, font] : parts) {
				// A part kept at the interface's size since the parts were
				// taken (a native button, as a font change reached its holder)
				// is left be.
				if (part == nullptr || (part != &aRoot && is_fixed(*part))) {
					continue;
				}
				const auto target = scaled_font(font, ratio);
				if (!same_size(part->font(), target)) {
					resize_font(*part, target);
				}
			}
		}

		/// \brief Keeps one reading surface at its window's zoom.
		class text_zoom_follower final : public QObject
		{
		public:
			explicit text_zoom_follower(QWidget& aRoot)
				: QObject{ &aRoot }
				, Root{ &aRoot }
			{
				setObjectName(QStringLiteral("textZoomFollower"));
			}

		protected:
			auto eventFilter(QObject* const aWatched, QEvent* const aEvent) -> bool override
			{
				if (aWatched == Root && is_root(*Root) && (aEvent->type() == QEvent::Show || aEvent->type() == QEvent::ParentChange)) {
					rescale(*Root, wanted_of(*Root));
				}
				return QObject::eventFilter(aWatched, aEvent);
			}

		private:
			QWidget* Root = nullptr;
		};

		/// \brief A native push button: the platform draws its bezel, whose
		/// height is the platform's.
		[[nodiscard]] auto is_native_push(QWidget& aWidget) -> bool
		{
			auto* const button = qobject_cast<QPushButton*>(&aWidget);
			return button != nullptr && !button->isFlat() && dynamic_cast<quiet_push_button*>(button) == nullptr;
		}

		[[nodiscard]] auto keeps_native_buttons(const QWidget& aWidget) -> bool
		{
			for (const auto* part = aWidget.parentWidget(); part != nullptr && !part->isWindow(); part = part->parentWidget()) {
				if (part->property(native_buttons_property).toBool()) {
					return true;
				}
			}
			return false;
		}

		/// \brief Keeps each native push button made inside a holder at the
		/// interface's size, as it is first polished.
		class native_button_keeper final : public QObject
		{
		public:
			using QObject::QObject;

		protected:
			auto eventFilter(QObject* const aWatched, QEvent* const aEvent) -> bool override
			{
				if (aEvent->type() == QEvent::Polish) {
					if (auto* const widget = qobject_cast<QWidget*>(aWatched); widget != nullptr && !is_fixed(*widget) && is_native_push(*widget) && keeps_native_buttons(*widget)) {
						keep_interface_size(*widget);
					}
				}
				return QObject::eventFilter(aWatched, aEvent);
			}
		};

		/// \brief ⌘-scroll and pinch over a window's reading surfaces, as steps.
		class text_zoom_gestures final : public QObject
		{
		public:
			text_zoom_gestures(QWidget& aWindow, std::function<void(core::zoom_step)> aDispatch)
				: QObject{ &aWindow }
				, Window{ &aWindow }
				, Dispatch{ std::move(aDispatch) }
			{
			}

		protected:
			auto eventFilter(QObject* const aWatched, QEvent* const aEvent) -> bool override
			{
				const auto type = aEvent->type();
				if (type != QEvent::Wheel && type != QEvent::NativeGesture) {
					return QObject::eventFilter(aWatched, aEvent);
				}
				auto* const widget = qobject_cast<QWidget*>(aWatched);
				if (widget == nullptr || widget->window() != Window || text_zoom_root_of(*widget) == nullptr) {
					return QObject::eventFilter(aWatched, aEvent);
				}
				if (type == QEvent::Wheel) {
					return wheel(*static_cast<QWheelEvent*>(aEvent));
				}
				return pinch(*static_cast<QNativeGestureEvent*>(aEvent));
			}

		private:
			/// One step per notch of 120, the direction's partial notches kept.
			auto wheel(QWheelEvent& aEvent) -> bool
			{
				if (!aEvent.modifiers().testFlag(Qt::ControlModifier)) {
					return false;
				}
				const auto delta = aEvent.angleDelta().y();
				if ((delta > 0 && Angle < 0) || (delta < 0 && Angle > 0)) {
					Angle = 0;
				}
				Angle += delta;
				constexpr auto notch = 120;
				while (std::abs(Angle) >= notch) {
					const auto in = Angle > 0;
					Angle += in ? -notch : notch;
					step(in ? core::zoom_step::in : core::zoom_step::out);
				}
				aEvent.accept();
				return true;
			}

			auto pinch(QNativeGestureEvent& aEvent) -> bool
			{
				if (aEvent.gestureType() == Qt::BeginNativeGesture) {
					Pinch = 0.0;
					return false;
				}
				if (aEvent.gestureType() != Qt::ZoomNativeGesture) {
					return false;
				}
				if ((aEvent.value() > 0.0 && Pinch < 0.0) || (aEvent.value() < 0.0 && Pinch > 0.0)) {
					Pinch = 0.0;
				}
				Pinch += aEvent.value();
				constexpr auto threshold = 0.15;
				while (std::abs(Pinch) >= threshold) {
					const auto in = Pinch > 0.0;
					Pinch += in ? -threshold : threshold;
					step(in ? core::zoom_step::in : core::zoom_step::out);
				}
				aEvent.accept();
				return true;
			}

			void step(const core::zoom_step aStep) const
			{
				if (Dispatch) {
					Dispatch(aStep);
				}
			}

			QWidget*                             Window = nullptr;
			std::function<void(core::zoom_step)> Dispatch;
			int                                  Angle = 0;
			qreal                                Pinch = 0.0;
		};
	} // namespace

	void make_text_zoom_root(QWidget& aRoot)
	{
		if (is_root(aRoot)) {
			return;
		}
		aRoot.setProperty(root_property, true);
		if (aRoot.findChild<QObject*>(QStringLiteral("textZoomFollower"), Qt::FindDirectChildrenOnly) == nullptr) {
			aRoot.installEventFilter(new text_zoom_follower{ aRoot });
		}
		// A part that becomes a surface where it already stands takes the
		// zoom now: no show or move of its own is coming.
		rescale(aRoot, wanted_of(aRoot));
	}

	void end_text_zoom_root(QWidget& aRoot)
	{
		if (!is_root(aRoot)) {
			return;
		}
		// Back at the interface's size first, while the surface still says
		// what it is drawn at, then a part like any other.
		rescale(aRoot, 1.0);
		aRoot.setProperty(root_property, false);
		aRoot.setProperty(applied_property, QVariant{ });
	}

	void keep_interface_size(QWidget& aPart)
	{
		aPart.setProperty(fixed_property, true);
		// Its own size, stated, so the zoomed surface around it does not
		// pass its size down.
		auto font = aPart.font();
		font.setPointSizeF(QApplication::font(&aPart).pointSizeF());
		aPart.setFont(font);
	}

	void keep_native_buttons_at_interface_size(QWidget& aHolder)
	{
		aHolder.setProperty(native_buttons_property, true);
		if (qApp->findChild<QObject*>(QStringLiteral("textZoomNativeButtonKeeper"), Qt::FindDirectChildrenOnly) == nullptr) {
			auto* const keeper = new native_button_keeper{ qApp };
			keeper->setObjectName(QStringLiteral("textZoomNativeButtonKeeper"));
			qApp->installEventFilter(keeper);
		}
		for (auto* const button : aHolder.findChildren<QPushButton*>()) {
			if (!button->isWindow() && !is_fixed(*button) && is_native_push(*button)) {
				keep_interface_size(*button);
			}
		}
	}

	auto set_text_zoom(QWidget& aWindow, const std::uint32_t aPercent) -> bool
	{
		auto& window = *aWindow.window();
		if (text_zoom_percent(window) == aPercent) {
			return false;
		}
		window.setProperty(window_property, aPercent);
		const auto wanted = static_cast<qreal>(aPercent) / 100.0;
		for (auto* const widget : window.findChildren<QWidget*>()) {
			if (is_root(*widget) && widget->window() == &window) {
				rescale(*widget, wanted);
			}
		}
		return true;
	}

	auto text_zoom_percent(const QWidget& aWindow) -> std::uint32_t
	{
		const auto percent = aWindow.window()->property(window_property);
		return percent.isValid() ? percent.toUInt() : core::actual_text_zoom_percent;
	}

	auto text_zoom_root_of(const QWidget& aWidget) -> const QWidget*
	{
		for (const auto* widget = &aWidget; widget != nullptr && !widget->isWindow(); widget = widget->parentWidget()) {
			if (is_fixed(*widget)) {
				return nullptr;
			}
			if (is_root(*widget)) {
				return widget;
			}
		}
		return nullptr;
	}

	auto text_zoom_factor(const QWidget& aWidget) -> qreal
	{
		const auto* const root = text_zoom_root_of(aWidget);
		return root != nullptr ? applied_of(*root) : 1.0;
	}

	auto at_text_zoom(QFont aFont, const QWidget& aWidget) -> QFont
	{
		const auto factor = text_zoom_factor(aWidget);
		return std::abs(factor - 1.0) < 0.0001 ? aFont : scaled_font(std::move(aFont), factor);
	}

	void route_text_zoom_gestures(QWidget& aWindow, std::function<void(core::zoom_step)> aDispatch)
	{
		qApp->installEventFilter(new text_zoom_gestures{ aWindow, std::move(aDispatch) });
	}
} // namespace bpr::qt
