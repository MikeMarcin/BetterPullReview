#include "bpr/qt/discuss_layout_switch.hpp"

#include "bpr/qt/keyboard_shortcuts.hpp"
#include "discuss_header.hpp"

#include <QHBoxLayout>
#include <QKeySequence>

#include <utility>

namespace bpr::qt {
	discuss_layout_switch::discuss_layout_switch(const QString& aName, QWidget* const aParent)
		: QWidget{ aParent }
	{
		setObjectName(aName);
		setAccessibleName(QStringLiteral("Discuss layout"));
		auto* const row = new QHBoxLayout{ this };
		row->setContentsMargins(0, 0, 0, 0);
		row->setSpacing(0);
		const auto key  = shortcut_keys(shortcut_command::find_thread).value(0).toString(QKeySequence::NativeText);
		const auto make = [this, row, &aName, &key](const QString& aText, const discuss_tool_shape aShape, const conversation_glyph aGlyph, const core::discuss_layout aLayout,
													const QString& aTip) {
			auto* const segment = new discuss_tool{ this };
			segment->set_shape(aShape);
			// The layout's own mark before its word, as the design draws the
			// switch (docs/design/discuss-absorbs-threads-v1).
			segment->set_glyph(aGlyph);
			segment->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
			segment->setText(aText);
			segment->setObjectName(aName + aText);
			segment->setAccessibleName(aText);
			segment->setCheckable(true);
			segment->setAutoExclusive(true);
			segment->setFocusPolicy(Qt::TabFocus);
			segment->setToolTip(key.isEmpty() ? aTip : QStringLiteral("%1 (%2 switches layout)").arg(aTip, key));
			connect(segment, &QAbstractButton::clicked, this, [this, aLayout] {
				if (Dispatch) {
					Dispatch(aLayout);
				}
			});
			row->addWidget(segment);
			return segment;
		};
		List  = make(QStringLiteral("Tree"), discuss_tool_shape::segment_first, conversation_glyph::layout_list, core::discuss_layout::list, QStringLiteral("Every thread as a tree, one line per post"));
		Cards = make(QStringLiteral("Cards"), discuss_tool_shape::segment_last, conversation_glyph::layout_cards, core::discuss_layout::cards,
					 QStringLiteral("Every thread as a card with its posts"));
		Cards->setChecked(true);
	}

	void discuss_layout_switch::set_layout(const core::discuss_layout aLayout)
	{
		(aLayout == core::discuss_layout::list ? List : Cards)->setChecked(true);
	}

	void discuss_layout_switch::set_dispatch(std::function<void(core::discuss_layout)> aDispatch)
	{
		Dispatch = std::move(aDispatch);
	}

	auto discuss_layout_switch::list_button() const noexcept -> QAbstractButton*
	{
		return List;
	}

	auto discuss_layout_switch::cards_button() const noexcept -> QAbstractButton*
	{
		return Cards;
	}
} // namespace bpr::qt
