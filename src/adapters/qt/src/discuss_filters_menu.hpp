#ifndef BPR_SRC_ADAPTERS_QT_SRC_DISCUSS_FILTERS_MENU_HPP
#define BPR_SRC_ADAPTERS_QT_SRC_DISCUSS_FILTERS_MENU_HPP

#include "bpr/core/discuss_bar.hpp"
#include "conversation_glyphs.hpp"

#include <QMenu>
#include <QRect>

#include <functional>
#include <optional>
#include <vector>

class QAction;
class QKeyEvent;
class QMouseEvent;
class QPaintEvent;

namespace bpr::qt {
	/// \brief [[BPR-2577]]. The glyph a filter is drawn with on the bar, in
	/// its menu and in Settings' list.
	[[nodiscard]] auto glyph_of_filter(core::discuss_filter aFilter) -> conversation_glyph;

	/// \brief RFC-BPR-0146 ([[BPR-2577]]). Discuss's Filters menu, and the
	/// Label, Show and File menus inside it.
	/// \details The owner, 2026-12-07: "something like filters menu but let you
	/// select quick filters which also show up in the one row bar". Choosing a
	/// filter keeps the menu open, so several can be chosen in one visit. A row
	/// that names a filter ends in a pin: pinned, the filter is quick and
	/// stands on the bar; a press on the pin ticks or unticks it, as Settings'
	/// Quick filters list does. The pins sit in the menu's right margin, past
	/// every row's words and count.
	class discuss_filters_menu final : public QMenu
	{
	public:
		using pin_dispatch = std::function<void(core::discuss_filter, bool)>;

		explicit discuss_filters_menu(QWidget* aParent = nullptr);

		/// \brief Ends \p aAction's row in the pin of \p aFilter.
		void set_pin(QAction* aAction, core::discuss_filter aFilter, bool aPinned);
		void set_pin_dispatch(pin_dispatch aDispatch);
		/// \brief Where \p aAction's pin is drawn, in the menu; empty when the
		/// row has none.
		[[nodiscard]] auto pin_rect(const QAction* aAction) const -> QRect;
		/// \brief Whether \p aFilter's pin shows pinned.
		[[nodiscard]] auto pinned(core::discuss_filter aFilter) const -> bool;
		/// \brief The row that holds \p aFilter's pin.
		[[nodiscard]] auto pin_action(core::discuss_filter aFilter) const -> QAction*;
		/// \brief Presses \p aFilter's pin, as a click on it does.
		void press_pin(core::discuss_filter aFilter);

	protected:
		void mouseReleaseEvent(QMouseEvent* aEvent) override;
		void mouseMoveEvent(QMouseEvent* aEvent) override;
		void keyPressEvent(QKeyEvent* aEvent) override;
		void paintEvent(QPaintEvent* aEvent) override;
		void leaveEvent(QEvent* aEvent) override;

	private:
		struct pin
		{
			QAction*             Action = nullptr;
			core::discuss_filter Filter = core::discuss_filter::only_new;
			bool                 Pinned = false;
		};

		[[nodiscard]] auto pin_at(QPoint aPosition) const -> std::optional<std::size_t>;
		void               tell_pin(pin& aPin);

		std::vector<pin>           Pins;
		std::optional<std::size_t> Hovered;
		pin_dispatch               Dispatch;
	};
} // namespace bpr::qt

#endif
