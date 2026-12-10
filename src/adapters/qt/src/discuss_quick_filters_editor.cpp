#include "bpr/qt/discuss_quick_filters_editor.hpp"

#include "bpr/qt/anchored_tooltip.hpp"
#include "conversation_glyphs.hpp"
#include "discuss_filters_menu.hpp"

#include <QDropEvent>
#include <QEvent>
#include <QKeyEvent>
#include <QKeySequence>
#include <QPainter>
#include <QStringList>
#include <QStyledItemDelegate>

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

namespace bpr::qt {
	namespace {
		/// \brief The gutter left of every row, where a ticked row's grip sits.
		constexpr int GripGutter = 14;
		/// \brief The rule row's height.
		constexpr int SeparatorHeight = 9;

		[[nodiscard]] auto filter_of(const QModelIndex& aIndex) -> std::optional<core::discuss_filter>
		{
			const auto value = aIndex.data(discuss_quick_filters_editor::filter_role);
			if (!value.isValid()) {
				return std::nullopt;
			}
			const auto index = value.toInt();
			if (index < 0 || static_cast<std::size_t>(index) >= core::discuss_filter_count) {
				return std::nullopt;
			}
			return static_cast<core::discuss_filter>(index);
		}

		[[nodiscard]] auto reorder_hint() -> QString
		{
			return QStringLiteral("Drag to reorder (%1 %2)")
				.arg(QKeySequence{ Qt::ALT | Qt::Key_Up }.toString(QKeySequence::NativeText),
					 QKeySequence{ Qt::ALT | Qt::Key_Down }.toString(QKeySequence::NativeText));
		}

		/// \brief Paints the rule and a ticked row's grip; the check, icon,
		/// name, selection and focus are the style's.
		class quick_filters_delegate final : public QStyledItemDelegate
		{
		public:
			using QStyledItemDelegate::QStyledItemDelegate;

			void paint(QPainter* aPainter, const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const override
			{
				if (aIndex.data(discuss_quick_filters_editor::separator_role).toBool()) {
					aPainter->save();
					aPainter->setPen(QPen{ aOption.palette.color(QPalette::Mid), 1.0 });
					const auto y = aOption.rect.center().y();
					aPainter->drawLine(aOption.rect.left() + 6, y, aOption.rect.right() - 6, y);
					aPainter->restore();
					return;
				}
				auto option = aOption;
				option.rect.setLeft(option.rect.left() + GripGutter);
				QStyledItemDelegate::paint(aPainter, option, aIndex);
				if (aIndex.data(Qt::CheckStateRole).toInt() != Qt::Checked) {
					return;
				}
				aPainter->save();
				aPainter->setRenderHint(QPainter::Antialiasing, true);
				const auto selected = (aOption.state & QStyle::State_Selected) != 0;
				aPainter->setPen(Qt::NoPen);
				aPainter->setBrush(selected ? aOption.palette.color(QPalette::HighlightedText) : aOption.palette.color(QPalette::PlaceholderText));
				// Two columns of three dots: the grip a ticked row is dragged by.
				const auto centre = QPointF{ aOption.rect.left() + (GripGutter / 2.0), aOption.rect.center().y() + 0.5 };
				for (const auto dx : { -2.0, 2.0 }) {
					for (const auto dy : { -4.0, 0.0, 4.0 }) {
						aPainter->drawEllipse(centre + QPointF{ dx, dy }, 1.0, 1.0);
					}
				}
				aPainter->restore();
			}

			[[nodiscard]] auto sizeHint(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const -> QSize override
			{
				if (aIndex.data(discuss_quick_filters_editor::separator_role).toBool()) {
					return { aOption.rect.width(), SeparatorHeight };
				}
				auto size = QStyledItemDelegate::sizeHint(aOption, aIndex);
				size.rwidth() += GripGutter;
				size.setHeight(std::max(size.height(), 22));
				return size;
			}

			auto editorEvent(QEvent* aEvent, QAbstractItemModel* aModel, const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) -> bool override
			{
				auto option = aOption;
				option.rect.setLeft(option.rect.left() + GripGutter);
				return QStyledItemDelegate::editorEvent(aEvent, aModel, option, aIndex);
			}
		};
	}

	auto discuss_filter_text(const core::discuss_filter aFilter) -> QString
	{
		switch (aFilter) {
		case core::discuss_filter::only_new:
			return QStringLiteral("Only new");
		case core::discuss_filter::replies_to_you:
			return QStringLiteral("Replies to you");
		case core::discuss_filter::threads_you_are_in:
			return QStringLiteral("Threads you're in");
		case core::discuss_filter::hide_resolved:
			return QStringLiteral("Hide resolved");
		case core::discuss_filter::hide_bots:
			return QStringLiteral("Hide bots");
		case core::discuss_filter::label:
			return QStringLiteral("Label");
		case core::discuss_filter::show:
			return QStringLiteral("Show");
		case core::discuss_filter::file:
			break;
		}
		return QStringLiteral("File");
	}

	auto discuss_filter_description(const core::discuss_filter aFilter) -> QString
	{
		switch (aFilter) {
		case core::discuss_filter::only_new:
			return QStringLiteral("Only threads with a post newer than what you have read");
		case core::discuss_filter::replies_to_you:
			return QStringLiteral("Only unresolved threads with a new reply to you that you have not answered");
		case core::discuss_filter::threads_you_are_in:
			return QStringLiteral("Only threads you have commented in, outdated and resolved ones included");
		case core::discuss_filter::hide_resolved:
			return QStringLiteral("Leaves out resolved threads");
		case core::discuss_filter::hide_bots:
			return QStringLiteral("Tree leaves out threads only bots wrote; Cards folds each run of bot comments to one row");
		case core::discuss_filter::label:
			return QStringLiteral("Only threads with one comment label");
		case core::discuss_filter::show:
			return QStringLiteral("All comments, or only published ones, your drafts or your local comments");
		case core::discuss_filter::file:
			break;
		}
		return QStringLiteral("Only one file's threads");
	}

	discuss_quick_filters_editor::discuss_quick_filters_editor(QWidget* const aParent)
		: QListWidget{ aParent }
	{
		setObjectName(QStringLiteral("discussQuickFilters"));
		setAccessibleName(QStringLiteral("Quick filters"));
		setAccessibleDescription(QStringLiteral("Ticked filters stand on Discuss's bar, in this order. Alt+Up and Alt+Down move the current one."));
		setItemDelegate(new quick_filters_delegate{ this });
		setSelectionMode(QAbstractItemView::SingleSelection);
		setDragDropMode(QAbstractItemView::InternalMove);
		setDefaultDropAction(Qt::MoveAction);
		setDragEnabled(true);
		setUniformItemSizes(false);
		// As tall as its rows: the page scrolls, the list never does.
		setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
		for (const auto filter : core::every_discuss_filter) {
			auto* const row = new QListWidgetItem{ discuss_filter_text(filter) };
			row->setData(filter_role, static_cast<int>(filter));
			row->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable | Qt::ItemIsDragEnabled);
			row->setCheckState(Qt::Unchecked);
			Rows[static_cast<std::size_t>(filter)] = row;
		}
		Separator = new QListWidgetItem;
		Separator->setData(separator_role, true);
		Separator->setFlags(Qt::NoItemFlags);
		Separator->setData(Qt::AccessibleTextRole, QString{ });
		arrange(Shown);
		connect(this, &QListWidget::itemChanged, this, [this](QListWidgetItem* const aItem) {
			if (!Applying && aItem != nullptr && aItem != Separator) {
				report();
			}
		});
		anchor_tooltips(*viewport(), [this](const QPoint aPosition) -> std::optional<anchored_tooltip_target> {
			const auto* const item   = itemAt(aPosition);
			const auto        filter = item == nullptr ? std::nullopt : filter_of(indexFromItem(item));
			if (!filter.has_value()) {
				return std::nullopt;
			}
			const auto description = discuss_filter_description(*filter);
			return anchored_tooltip_target{ .Anchor = visualItemRect(item),
											.Text   = item->checkState() == Qt::Checked ? description + QLatin1Char{ '\n' } + reorder_hint() : description };
		});
	}

	void discuss_quick_filters_editor::set_quick_filters(const core::discuss_quick_filters& aQuick)
	{
		if (core::valid(aQuick)) {
			arrange(aQuick);
		}
	}

	auto discuss_quick_filters_editor::quick_filters() const -> core::discuss_quick_filters
	{
		auto chosen = core::discuss_quick_filters{ };
		for (int position = 0; position < count(); ++position) {
			const auto* const row    = item(position);
			const auto        filter = filter_of(indexFromItem(row));
			if (filter.has_value() && row->checkState() == Qt::Checked) {
				chosen = core::pin_quick_filter(chosen, *filter, true);
			}
		}
		return chosen;
	}

	void discuss_quick_filters_editor::set_dispatch(dispatch aDispatch) { Dispatch = std::move(aDispatch); }

	auto discuss_quick_filters_editor::item_of(const core::discuss_filter aFilter) const -> QListWidgetItem*
	{
		const auto index = static_cast<std::size_t>(aFilter);
		return index < Rows.size() ? Rows[index] : nullptr;
	}

	auto discuss_quick_filters_editor::separator_item() const noexcept -> QListWidgetItem* { return Separator; }

	auto discuss_quick_filters_editor::move_current(const int aStep) -> bool
	{
		const auto* const current = currentItem();
		const auto        filter  = current == nullptr ? std::nullopt : filter_of(indexFromItem(current));
		if (!filter.has_value() || current->checkState() != Qt::Checked || (aStep != -1 && aStep != 1)) {
			return false;
		}
		const auto before = quick_filters();
		const auto after  = core::move_quick_filter(before, *filter, aStep);
		if (after == before) {
			return false;
		}
		arrange(after);
		if (Dispatch) {
			Dispatch(after);
		}
		return true;
	}

	auto discuss_quick_filters_editor::sizeHint() const -> QSize
	{
		auto height = 2 * frameWidth();
		for (int position = 0; position < count(); ++position) {
			if (!item(position)->isHidden()) {
				height += sizeHintForRow(position);
			}
		}
		return { 300, height };
	}

	auto discuss_quick_filters_editor::minimumSizeHint() const -> QSize
	{
		return { 200, sizeHint().height() };
	}

	void discuss_quick_filters_editor::keyPressEvent(QKeyEvent* const aEvent)
	{
		if ((aEvent->modifiers() & Qt::AltModifier) != 0 && (aEvent->key() == Qt::Key_Up || aEvent->key() == Qt::Key_Down)) {
			static_cast<void>(move_current(aEvent->key() == Qt::Key_Up ? -1 : 1));
			aEvent->accept();
			return;
		}
		QListWidget::keyPressEvent(aEvent);
	}

	void discuss_quick_filters_editor::dropEvent(QDropEvent* const aEvent)
	{
		QListWidget::dropEvent(aEvent);
		// The ticked rows top to bottom are the new order; the rows then go
		// back to their arrangement once this gesture is done.
		const auto chosen = quick_filters();
		report();
		QMetaObject::invokeMethod(this, [this, chosen] { arrange(chosen); }, Qt::QueuedConnection);
	}

	void discuss_quick_filters_editor::changeEvent(QEvent* const aEvent)
	{
		QListWidget::changeEvent(aEvent);
		if (aEvent->type() == QEvent::PaletteChange || aEvent->type() == QEvent::StyleChange) {
			refresh_rows();
		}
	}

	void discuss_quick_filters_editor::arrange(const core::discuss_quick_filters& aQuick)
	{
		const auto  chosen  = core::filters_of(aQuick);
		auto        order   = std::vector<QListWidgetItem*>{ };
		auto* const current = currentItem();
		for (const auto filter : chosen) {
			order.push_back(Rows[static_cast<std::size_t>(filter)]);
		}
		order.push_back(Separator);
		for (const auto filter : core::every_discuss_filter) {
			if (!core::is_quick(aQuick, filter)) {
				order.push_back(Rows[static_cast<std::size_t>(filter)]);
			}
		}
		Applying       = true;
		auto unchanged = count() == static_cast<int>(order.size());
		for (int position = 0; unchanged && position < count(); ++position) {
			unchanged = item(position) == order[static_cast<std::size_t>(position)];
		}
		if (!unchanged) {
			while (count() > 0) {
				static_cast<void>(takeItem(0));
			}
			for (auto* const row : order) {
				addItem(row);
			}
		}
		for (const auto filter : core::every_discuss_filter) {
			Rows[static_cast<std::size_t>(filter)]->setCheckState(core::is_quick(aQuick, filter) ? Qt::Checked : Qt::Unchecked);
		}
		Separator->setHidden(chosen.empty() || chosen.size() == core::discuss_filter_count);
		Shown = aQuick;
		if (current != nullptr) {
			setCurrentItem(current, QItemSelectionModel::NoUpdate);
		}
		Applying = false;
		refresh_rows();
		setFixedHeight(sizeHint().height());
	}

	void discuss_quick_filters_editor::refresh_rows()
	{
		const auto chosen = core::filters_of(Shown);
		Applying          = true;
		for (const auto filter : core::every_discuss_filter) {
			auto* const row = Rows[static_cast<std::size_t>(filter)];
			row->setIcon(conversation_icon(glyph_of_filter(filter), palette()));
			const auto at = std::ranges::find(chosen, filter);
			row->setData(Qt::AccessibleDescriptionRole,
						 at == chosen.end() ? QStringLiteral("In the Filters menu only. %1").arg(discuss_filter_description(filter))
											: QStringLiteral("Quick filter %1 of %2. %3").arg(std::distance(chosen.begin(), at) + 1).arg(chosen.size()).arg(discuss_filter_description(filter)));
		}
		Applying = false;
		viewport()->update();
	}

	void discuss_quick_filters_editor::report()
	{
		const auto chosen = quick_filters();
		if (chosen == Shown) {
			return;
		}
		Shown = chosen;
		refresh_rows();
		// A newly ticked row moves up beside the others once this gesture is
		// done; arranging now would move rows under the view's own handler.
		QMetaObject::invokeMethod(this, [this, chosen] {
			if (Shown == chosen) {
				arrange(chosen);
			} }, Qt::QueuedConnection);
		if (Dispatch) {
			Dispatch(chosen);
		}
	}

	auto discuss_quick_filters_recovery_text(const std::uint8_t aUnknown, const std::uint8_t aRepeated) -> QString
	{
		auto parts = QStringList{ };
		if (aUnknown != 0U) {
			parts << (aUnknown == 1U ? QStringLiteral("1 unknown filter") : QStringLiteral("%1 unknown filters").arg(aUnknown));
		}
		if (aRepeated != 0U) {
			parts << (aRepeated == 1U ? QStringLiteral("1 repeat") : QStringLiteral("%1 repeats").arg(aRepeated));
		}
		return QStringLiteral("Some saved quick filters were left out: %1. The rest keep their order. Change one or Reset to save this list.")
			.arg(parts.join(QStringLiteral(" and ")));
	}
} // namespace bpr::qt
