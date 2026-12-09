#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_EXPANSION_BUTTONS_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_EXPANSION_BUTTONS_HPP

#include <QString>
#include <QWidget>

#include <functional>

class QToolButton;

namespace bpr::qt {
	/// \brief [[BPR-1269]]. Collapse all and Expand all as one control: two
	/// quiet icon buttons, two chevrons that close upward and two that open
	/// downward in the ink of what they sit on, their names in tooltips.
	/// \details Overview's files heading made it first. RFC-BPR-0146, owner
	/// amendment of 2026-12-09, rejecting Discuss's text buttons: "Should
	/// use the consistent expand collapse all style from overview. Missing
	/// from cards view." One control, so the two pages cannot drift: Overview
	/// folds its folders with it, Discuss its threads in Tree and in Cards.
	class expansion_buttons final : public QWidget
	{
	public:
		/// \p aCollapse and \p aExpand are each button's name and tooltip;
		/// \p aCollapseObject and \p aExpandObject their object names.
		expansion_buttons(const QString& aCollapse, const QString& aExpand, const QString& aCollapseObject, const QString& aExpandObject, QWidget* aParent = nullptr);

		/// \brief Told \c false for Collapse all and \c true for Expand all.
		void set_dispatch(std::function<void(bool aOpen)> aDispatch);
		/// \brief Each button enabled only when it would change something.
		void set_offer(bool aCollapse, bool aExpand);

		[[nodiscard]] auto collapse_button() const noexcept -> QToolButton*;
		[[nodiscard]] auto expand_button() const noexcept -> QToolButton*;

	protected:
		void changeEvent(QEvent* aEvent) override;

	private:
		void refresh_icons();

		QToolButton*              Collapse = nullptr;
		QToolButton*              Expand   = nullptr;
		std::function<void(bool)> Dispatch;
	};
} // namespace bpr::qt

#endif
