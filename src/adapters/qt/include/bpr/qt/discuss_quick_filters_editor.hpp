#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_DISCUSS_QUICK_FILTERS_EDITOR_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_DISCUSS_QUICK_FILTERS_EDITOR_HPP

#include "bpr/core/discuss_bar.hpp"

#include <QListWidget>
#include <QString>

#include <array>
#include <cstdint>
#include <functional>

class QDropEvent;
class QKeyEvent;

/// \file
/// \brief RFC-BPR-0146 ([[BPR-2577]]). Settings › Review › Discuss › Quick
/// filters: which of Discuss's filters stand on its bar, and in what order.
/// \details Built as the Overview chips list is ([[BPR-1088]]): presentation
/// only. The list shows the quick filters the host published and reports the
/// selection a gesture asks for; a refused edit is answered by the published
/// record, which the list then shows again.
namespace bpr::qt {
	/// \brief A filter's name, as the bar, its menu and this list write it.
	[[nodiscard]] auto discuss_filter_text(core::discuss_filter aFilter) -> QString;
	/// \brief What a filter does, in one sentence: its tooltip.
	[[nodiscard]] auto discuss_filter_description(core::discuss_filter aFilter) -> QString;

	/// \brief The eight filters as a checklist: ticked ones first in the
	/// bar's order with a grip, a rule, then the rest in the Filters menu's
	/// order. Drag or Alt+Up and Alt+Down (⌥↑ ⌥↓) move the current ticked row.
	class discuss_quick_filters_editor final : public QListWidget
	{
	public:
		using dispatch = std::function<void(const core::discuss_quick_filters&)>;

		/// \brief The data role that holds a row's filter.
		static constexpr int filter_role = Qt::UserRole + 1;
		/// \brief The data role that marks the rule between ticked and unticked rows.
		static constexpr int separator_role = Qt::UserRole + 2;

		explicit discuss_quick_filters_editor(QWidget* aParent = nullptr);

		/// \brief Shows the published selection.
		void set_quick_filters(const core::discuss_quick_filters& aQuick);
		/// \brief The selection the rows show now: ticked rows, top to bottom.
		[[nodiscard]] auto quick_filters() const -> core::discuss_quick_filters;
		void               set_dispatch(dispatch aDispatch);
		/// \brief One filter's row.
		[[nodiscard]] auto item_of(core::discuss_filter aFilter) const -> QListWidgetItem*;
		/// \brief The rule under the ticked rows; hidden while none or all are ticked.
		[[nodiscard]] auto separator_item() const noexcept -> QListWidgetItem*;
		/// \brief Moves the current ticked row one place up (`-1`) or down
		/// (`+1`) and reports the new order.
		auto move_current(int aStep) -> bool;

		[[nodiscard]] auto sizeHint() const -> QSize override;
		[[nodiscard]] auto minimumSizeHint() const -> QSize override;

	protected:
		void keyPressEvent(QKeyEvent* aEvent) override;
		void dropEvent(QDropEvent* aEvent) override;
		void changeEvent(QEvent* aEvent) override;

	private:
		void arrange(const core::discuss_quick_filters& aQuick);
		void refresh_rows();
		void report();

		std::array<QListWidgetItem*, core::discuss_filter_count> Rows{ };
		QListWidgetItem*                                         Separator = nullptr;
		core::discuss_quick_filters                              Shown;
		dispatch                                                 Dispatch;
		bool                                                     Applying = false;
	};

	/// \brief What the list says when the stored quick filters named filters
	/// it had to leave out.
	[[nodiscard]] auto discuss_quick_filters_recovery_text(std::uint8_t aUnknown, std::uint8_t aRepeated) -> QString;
} // namespace bpr::qt

#endif
