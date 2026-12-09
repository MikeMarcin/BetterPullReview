#include "bpr/qt/expansion_buttons.hpp"

#include "bpr/qt/quiet_tool_button.hpp"
#include "painted_glyph_icon.hpp"

#include <QEvent>
#include <QHBoxLayout>
#include <QPainter>
#include <QPen>
#include <QPointF>
#include <QSize>
#include <QToolButton>

#include <algorithm>
#include <array>
#include <utility>

namespace bpr::qt {
	expansion_buttons::expansion_buttons(const QString& aCollapse, const QString& aExpand, const QString& aCollapseObject, const QString& aExpandObject, QWidget* const aParent)
		: QWidget{ aParent }
	{
		auto* const row = new QHBoxLayout{ this };
		row->setContentsMargins(0, 0, 0, 0);
		row->setSpacing(2);
		const auto make = [this, row](const QString& aName, const QString& aObject, const bool aOpen) {
			auto* const button = new quiet_tool_button{ this };
			button->setObjectName(aObject);
			button->setAccessibleName(aName);
			button->setToolTip(aName);
			button->setAutoRaise(true);
			button->setFocusPolicy(Qt::StrongFocus);
			button->setIconSize(QSize{ 16, 16 });
			connect(button, &QToolButton::clicked, this, [this, aOpen] {
				if (Dispatch) {
					Dispatch(aOpen);
				}
			});
			row->addWidget(button);
			return button;
		};
		Collapse = make(aCollapse, aCollapseObject, false);
		Expand   = make(aExpand, aExpandObject, true);
		refresh_icons();
	}

	void expansion_buttons::set_dispatch(std::function<void(bool)> aDispatch)
	{
		Dispatch = std::move(aDispatch);
	}

	void expansion_buttons::set_offer(const bool aCollapse, const bool aExpand)
	{
		Collapse->setEnabled(aCollapse);
		Expand->setEnabled(aExpand);
	}

	auto expansion_buttons::collapse_button() const noexcept -> QToolButton*
	{
		return Collapse;
	}

	auto expansion_buttons::expand_button() const noexcept -> QToolButton*
	{
		return Expand;
	}

	void expansion_buttons::changeEvent(QEvent* const aEvent)
	{
		QWidget::changeEvent(aEvent);
		if (aEvent->type() == QEvent::PaletteChange || aEvent->type() == QEvent::StyleChange) {
			refresh_icons();
		}
	}

	void expansion_buttons::refresh_icons()
	{
		// Two chevrons that close upward, or open downward, in the ink.
		const auto chevrons = [](const bool aDown) {
			return [aDown](QPainter& aPainter, const qreal aSide, const QColor& aInk) {
				auto pen = QPen{ aInk, std::max<qreal>(1.25, aSide / 11.0) };
				pen.setCapStyle(Qt::RoundCap);
				pen.setJoinStyle(Qt::RoundJoin);
				aPainter.setPen(pen);
				const auto lean = aSide * (aDown ? 0.11 : -0.11);
				for (const auto middle : { aSide * 0.34, aSide * 0.66 }) {
					aPainter.drawPolyline(std::array{ QPointF{ aSide * 0.25, middle - lean }, QPointF{ aSide * 0.5, middle + lean }, QPointF{ aSide * 0.75, middle - lean } }.data(), 3);
				}
			};
		};
		const auto ink      = palette().color(QPalette::Text);
		const auto disabled = palette().color(QPalette::Disabled, QPalette::Text);
		Collapse->setIcon(painted_glyph_icon(chevrons(false), ink, disabled));
		Expand->setIcon(painted_glyph_icon(chevrons(true), ink, disabled));
	}
} // namespace bpr::qt
