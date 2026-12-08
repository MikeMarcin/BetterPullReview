#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_DISCUSS_LAYOUT_SWITCH_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_DISCUSS_LAYOUT_SWITCH_HPP

#include "bpr/core/discuss_layout.hpp"

#include <QString>
#include <QWidget>

#include <functional>

class QAbstractButton;

/// \file
/// \brief RFC-BPR-0146 ([[BPR-2576]]). Discuss's List | Cards switch, one in
/// each layout's bar, at the bar's right end in both so it does not move when
/// it is pressed. It shows the layout and tells its owner the one chosen; the
/// window decides what changes.
namespace bpr::qt {
	/// \brief Two segments, List and Cards, with ⌘J's tip.
	class discuss_layout_switch final : public QWidget
	{
	public:
		/// \p aName prefixes the segments' object names (`aName` + `List`,
		/// `aName` + `Cards`).
		discuss_layout_switch(const QString& aName, QWidget* aParent = nullptr);

		/// \brief Shows \p aLayout as the chosen segment; tells nobody.
		void set_layout(core::discuss_layout aLayout);
		/// \brief Called with the segment the reviewer pressed.
		void set_dispatch(std::function<void(core::discuss_layout)> aDispatch);

		[[nodiscard]] auto list_button() const noexcept -> QAbstractButton*;
		[[nodiscard]] auto cards_button() const noexcept -> QAbstractButton*;

	private:
		QAbstractButton*                          List  = nullptr;
		QAbstractButton*                          Cards = nullptr;
		std::function<void(core::discuss_layout)> Dispatch;
	};
} // namespace bpr::qt

#endif
