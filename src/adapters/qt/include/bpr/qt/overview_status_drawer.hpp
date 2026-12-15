#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_OVERVIEW_STATUS_DRAWER_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_OVERVIEW_STATUS_DRAWER_HPP

#include "bpr/application/workbench_runtime_ports.hpp"
#include "bpr/core/review_open_tabs.hpp"

#include <QSplitter>
#include <QSplitterHandle>
#include <QWidget>

#include <functional>

class QAction;
class QPaintEvent;
class QShowEvent;
class QStackedWidget;
class QTabBar;
class QToolButton;

/// \file
/// \brief [[BPR-1588]]. The Overview's Status drawer (RFC-BPR-0085).
namespace bpr::qt {
	class commit_filter_tab;
	class drawer_header;
	class overview_tour_summary;
	class workbench_drawer_rail;

	/// \brief [[BPR-1781]]. The drawer's tabs, in their order: Status and
	/// Commits are Overview's own; Comments, Tour and Agent are the
	/// conversation tabs Review's tray has. RFC-BPR-0127: Notes is gone, a
	/// pull request's Local comments are in Comments. [[BPR-2505]]: the core
	/// names them, since it decides which one a pull request opens on.
	using overview_drawer_tab                      = core::overview_drawer_tab;
	inline constexpr int overview_drawer_tab_count = static_cast<int>(core::overview_drawer_tab_count);

	/// \brief The Overview's right column as a real drawer.
	///
	/// \details RFC-BPR-0085 principle 7: it resizes by its edge, collapses
	/// from its header's Hide tool, its rail and the window's key, and the
	/// window remembers both. The drawer is presentation only: `adopt` applies
	/// what the host published and changes nothing outward; a gesture (a drag
	/// of the edge, Hide, the rail) reports the new value through the change
	/// dispatch and waits for it to come back. Its header is its tabs with the
	/// tools at the right; Status's content is the column the page already
	/// built.
	///
	/// [[BPR-1781]]. Comments and Agent are holders: the window moves
	/// its one conversation panel and agent page into them while
	/// Overview shows and back to Review's tray when it leaves, so each is the
	/// same object with the same state in both places. Tour is a summary the
	/// window feeds from the tour's own presentation.
	class overview_status_drawer final : public QWidget
	{
	public:
		using change_dispatch = std::function<void(const application::workbench_status_drawer&)>;

		explicit overview_status_drawer(QWidget* aContent, QWidget* aParent = nullptr);

		/// \brief Puts Open on GitHub on the tab row.
		void set_tools(QAction* aOpenOnGithub);

		/// \brief Applies the window's published value without reporting it.
		void adopt(const application::workbench_status_drawer& aDrawer);
		/// \brief The value the drawer presents.
		[[nodiscard]] auto drawer() const noexcept -> const application::workbench_status_drawer&;
		void               set_change_dispatch(change_dispatch aDispatch);
		/// \brief The reviewer's toggle: collapses an expanded drawer or
		/// expands a collapsed one, and reports it.
		void toggle();
		/// \brief A drag of the edge ended at this width; it is clamped and reported.
		void observe_drag(int aWidth);
		/// \brief The width the expanded drawer presents.
		[[nodiscard]] auto expanded_width() const noexcept -> int;

		[[nodiscard]] auto tabs() const noexcept -> QTabBar*;
		[[nodiscard]] auto header() const noexcept -> drawer_header*;
		[[nodiscard]] auto hide_button() const noexcept -> QToolButton*;
		[[nodiscard]] auto rail() const noexcept -> workbench_drawer_rail*;
		[[nodiscard]] auto content() const noexcept -> QWidget*;
		[[nodiscard]] auto github_button() const noexcept -> QToolButton*;
		/// \brief RFC-BPR-0089. The Commits tab beside Status.
		[[nodiscard]] auto commits() const noexcept -> commit_filter_tab*;
		/// \brief Shows the Commits tab, expanding a collapsed drawer the way
		/// its rail does, and puts the keyboard on its list.
		void show_commits();
		/// \brief [[BPR-1781]]. Shows `aTab`, expanding a collapsed drawer.
		void show_tab(overview_drawer_tab aTab);
		/// \brief [[BPR-2505]]. Puts `aTab` in front for a pull request
		/// being opened, Status when the drawer has not that tab now, and
		/// leaves a collapsed drawer collapsed: its width and state are the
		/// window's layout, not the pull request's.
		void               open_on(overview_drawer_tab aTab);
		[[nodiscard]] auto current_tab() const -> overview_drawer_tab;
		/// \brief The page a borrowed panel is put in: Comments or Agent.
		[[nodiscard]] auto holder(overview_drawer_tab aTab) const -> QWidget*;
		[[nodiscard]] auto tour_summary() const noexcept -> overview_tour_summary*;
		/// \brief Shows or hides the Tour tab; a hidden open tab gives way to Status.
		void               set_tour_tab_shown(bool aShown);
		[[nodiscard]] auto tour_tab_shown() const -> bool;
		/// \brief Shows or hides Comments and Agent, the tabs Review's
		/// tray lends while a pull request's Overview shows. A local draft's
		/// Overview has none of them to lend: its notes and its tour stay in
		/// Review's tray, and Comments waits for the pull request.
		void               set_conversation_tabs_shown(bool aShown);
		[[nodiscard]] auto conversation_tabs_shown() const -> bool;
		/// \brief RFC-BPR-0111 as drawn in the accepted local-draft design: a
		/// local draft's Status tab carries its publish steps. A page given
		/// here stands in Status's place (and Commits waits) until it is taken
		/// back with null; the page the drawer was built with is kept.
		/// \brief [[BPR-2196]]. Shows or hides Status and Commits: a local draft
		/// has neither until its pull request exists.
		void               set_status_tabs_shown(bool aShown);
		void               set_status_page(QWidget* aPage);
		[[nodiscard]] auto status_page() const noexcept -> QWidget*;
		/// \brief Told when the open tab changes, by the reviewer or `show_tab`.
		void set_tab_observer(std::function<void(overview_drawer_tab)> aObserver);

	protected:
		void changeEvent(QEvent* aEvent) override;
		void showEvent(QShowEvent* aEvent) override;
		auto eventFilter(QObject* aObject, QEvent* aEvent) -> bool override;

	private:
		[[nodiscard]] auto floor_width() const -> int;
		void               present();
		void               report(const application::workbench_status_drawer& aDrawer);
		void               refresh_icons();
		void               fit_tabs(bool aRepaint = false);

		application::workbench_status_drawer Drawer;
		change_dispatch                      Dispatch;
		QWidget*                             Expanded       = nullptr;
		drawer_header*                       Header         = nullptr;
		QTabBar*                             Tabs           = nullptr;
		QWidget*                             Tools          = nullptr;
		QToolButton*                         Github         = nullptr;
		QToolButton*                         Hide           = nullptr;
		workbench_drawer_rail*               Rail           = nullptr;
		QWidget*                             Content        = nullptr;
		QStackedWidget*                      Pages          = nullptr;
		commit_filter_tab*                   Commits        = nullptr;
		QWidget*                             CommentsHolder = nullptr;
		QWidget*                             AgentHolder    = nullptr;
		QWidget*                             StatusPage     = nullptr;
		void                                 show_page(int aIndex);
		/// The open tab is always one that is shown, and the page is its own.
		void                                     settle_tab();
		overview_tour_summary*                   TourSummary = nullptr;
		std::function<void(overview_drawer_tab)> TabObserver;
	};

	/// \brief The splitter between the Overview's main column and Status, with
	/// the workbench seam's look and its held resize cursor ([[BPR-1330]]).
	class overview_status_splitter final : public QSplitter
	{
	public:
		explicit overview_status_splitter(QWidget* aParent = nullptr);

	protected:
		auto createHandle() -> QSplitterHandle* override;
	};

	class overview_status_handle final : public QSplitterHandle
	{
	public:
		overview_status_handle(Qt::Orientation aOrientation, QSplitter* aParent);

	protected:
		void paintEvent(QPaintEvent* aEvent) override;
	};
} // namespace bpr::qt

#endif
