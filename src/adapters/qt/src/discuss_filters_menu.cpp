#include "discuss_filters_menu.hpp"

#include "bpr/qt/discuss_quick_filters_editor.hpp"

#include <QAction>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>

#include <algorithm>
#include <utility>

namespace bpr::qt {
	namespace {
		/// \brief The right margin the pins are drawn in.
		constexpr int PinGutter = 30;
		constexpr int PinSide   = 16;
	}

	auto glyph_of_filter(const core::discuss_filter aFilter) -> conversation_glyph
	{
		switch (aFilter) {
		case core::discuss_filter::only_new:
			return conversation_glyph::only_new;
		case core::discuss_filter::replies_to_you:
			return conversation_glyph::reply;
		case core::discuss_filter::threads_you_are_in:
			return conversation_glyph::you;
		case core::discuss_filter::hide_resolved:
			return conversation_glyph::hide_resolved;
		case core::discuss_filter::hide_bots:
			return conversation_glyph::bot;
		case core::discuss_filter::label:
			return conversation_glyph::tag;
		case core::discuss_filter::show:
			return conversation_glyph::comment;
		case core::discuss_filter::file:
			break;
		}
		return conversation_glyph::file;
	}

	discuss_filters_menu::discuss_filters_menu(QWidget* const aParent)
		: QMenu{ aParent }
	{
		setMouseTracking(true);
		setToolTipsVisible(true);
		const auto margins = contentsMargins();
		setContentsMargins(margins.left(), margins.top(), margins.right() + PinGutter, margins.bottom());
	}

	void discuss_filters_menu::set_pin(QAction* const aAction, const core::discuss_filter aFilter, const bool aPinned)
	{
		Pins.push_back(pin{ .Action = aAction, .Filter = aFilter, .Pinned = aPinned });
		tell_pin(Pins.back());
	}

	void discuss_filters_menu::set_pin_dispatch(pin_dispatch aDispatch)
	{
		Dispatch = std::move(aDispatch);
	}

	auto discuss_filters_menu::pin_rect(const QAction* const aAction) const -> QRect
	{
		if (std::ranges::none_of(Pins, [aAction](const pin& aPin) { return aPin.Action == aAction; })) {
			return { };
		}
		const auto row = actionGeometry(const_cast<QAction*>(aAction));
		if (row.isEmpty()) {
			return { };
		}
		return QRect{ row.right() + 1 + (PinGutter - PinSide) / 2, row.center().y() - PinSide / 2 + 1, PinSide, PinSide };
	}

	auto discuss_filters_menu::pinned(const core::discuss_filter aFilter) const -> bool
	{
		const auto found = std::ranges::find(Pins, aFilter, &pin::Filter);
		return found != Pins.end() && found->Pinned;
	}

	auto discuss_filters_menu::pin_action(const core::discuss_filter aFilter) const -> QAction*
	{
		const auto found = std::ranges::find(Pins, aFilter, &pin::Filter);
		return found == Pins.end() ? nullptr : found->Action;
	}

	void discuss_filters_menu::press_pin(const core::discuss_filter aFilter)
	{
		const auto found = std::ranges::find(Pins, aFilter, &pin::Filter);
		if (found == Pins.end()) {
			return;
		}
		found->Pinned = !found->Pinned;
		tell_pin(*found);
		update();
		if (Dispatch) {
			Dispatch(found->Filter, found->Pinned);
		}
	}

	void discuss_filters_menu::tell_pin(pin& aPin)
	{
		// The row's words say whether it is on the bar, for the pointer and for
		// assistive technology alike.
		const auto name = discuss_filter_text(aPin.Filter);
		aPin.Action->setToolTip(aPin.Pinned ? QStringLiteral("%1 is a quick filter, on the bar. Press the pin to take it off.").arg(name)
											: QStringLiteral("%1 is in this menu only. Press the pin to keep it on the bar.").arg(name));
	}

	auto discuss_filters_menu::pin_at(const QPoint aPosition) const -> std::optional<std::size_t>
	{
		for (std::size_t index = 0U; index < Pins.size(); ++index) {
			if (pin_rect(Pins[index].Action).adjusted(-4, -3, 4, 3).contains(aPosition)) {
				return index;
			}
		}
		return std::nullopt;
	}

	void discuss_filters_menu::mouseReleaseEvent(QMouseEvent* const aEvent)
	{
		const auto position = aEvent->position().toPoint();
		if (const auto at = pin_at(position); at.has_value()) {
			press_pin(Pins[*at].Filter);
			aEvent->accept();
			return;
		}
		// Choosing a filter keeps the menu open, so the next can be chosen.
		auto* const action = actionAt(position);
		if (action != nullptr && action->isEnabled() && action->isCheckable() && action->menu() == nullptr) {
			action->trigger();
			update();
			aEvent->accept();
			return;
		}
		QMenu::mouseReleaseEvent(aEvent);
	}

	void discuss_filters_menu::mouseMoveEvent(QMouseEvent* const aEvent)
	{
		const auto at = pin_at(aEvent->position().toPoint());
		if (at != Hovered) {
			Hovered = at;
			update();
		}
		QMenu::mouseMoveEvent(aEvent);
	}

	void discuss_filters_menu::leaveEvent(QEvent* const aEvent)
	{
		if (Hovered.has_value()) {
			Hovered.reset();
			update();
		}
		QMenu::leaveEvent(aEvent);
	}

	void discuss_filters_menu::keyPressEvent(QKeyEvent* const aEvent)
	{
		auto* const action = activeAction();
		const auto  choose = aEvent->key() == Qt::Key_Return || aEvent->key() == Qt::Key_Enter || aEvent->key() == Qt::Key_Space;
		if (choose && action != nullptr && action->isEnabled() && action->isCheckable() && action->menu() == nullptr) {
			action->trigger();
			update();
			aEvent->accept();
			return;
		}
		QMenu::keyPressEvent(aEvent);
	}

	void discuss_filters_menu::paintEvent(QPaintEvent* const aEvent)
	{
		QMenu::paintEvent(aEvent);
		auto painter = QPainter{ this };
		painter.setRenderHint(QPainter::Antialiasing, true);
		const auto ink   = palette().color(QPalette::Text);
		const auto quiet = palette().color(QPalette::PlaceholderText);
		for (std::size_t index = 0U; index < Pins.size(); ++index) {
			const auto& one  = Pins[index];
			const auto  rect = pin_rect(one.Action);
			if (rect.isEmpty()) {
				continue;
			}
			const auto hovered = Hovered == index;
			// Pinned: the whole ink on a soft disc. Not pinned: a quiet
			// outline that firms up under the pointer.
			if (one.Pinned || hovered) {
				auto disc = ink;
				disc.setAlphaF(one.Pinned ? 0.12F : 0.07F);
				painter.setPen(Qt::NoPen);
				painter.setBrush(disc);
				painter.drawEllipse(QRectF{ rect }.adjusted(-3.0, -3.0, 3.0, 3.0));
			}
			paint_conversation_glyph(painter, QRectF{ rect }, conversation_glyph::pin, one.Pinned || hovered ? ink : quiet);
		}
	}
} // namespace bpr::qt
