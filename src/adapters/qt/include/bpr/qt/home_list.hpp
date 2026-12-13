#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_HOME_LIST_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_HOME_LIST_HPP

#include "bpr/qt/home_panel.hpp"
#include "bpr/qt/home_row_delegate.hpp"
#include "bpr/qt/review_landing_model.hpp"

#include <QAbstractItemView>
#include <QFrame>
#include <QHash>
#include <QListView>
#include <QListWidget>
#include <QPersistentModelIndex>
#include <QScrollArea>
#include <QSet>
#include <QSize>
#include <QSizePolicy>
#include <QSortFilterProxyModel>
#include <QString>
#include <QToolButton>
#include <QVariant>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

class QKeyEvent;
class QLabel;
class QTimer;
class QVBoxLayout;

namespace bpr::qt {
	/// \brief [[BPR-0783]]. What identifies one of Home's groups.
	///
	/// \details Always a host and one value, because two hosts may name the same
	/// owner, repository or login and they are not the same group. The host is
	/// part of the identity and never part of the name: a chip says "on host",
	/// and under Account grouping the header states it at its right.
	struct home_group_key
	{
		QString Host;
		QString Value;

		auto operator<=>(const home_group_key&) const = default;

		[[nodiscard]] auto empty() const -> bool
		{
			return Host.isEmpty() && Value.isEmpty();
		}
	};

	/// \brief The key one row belongs to under a grouping; empty for no grouping.
	[[nodiscard]] auto home_group_key_of(
		application::home_grouping aGrouping, const core::queue_item& aItem) -> home_group_key;

	/// \brief The group's name: an owner, "owner/name", or a login.
	[[nodiscard]] auto home_group_name(
		application::home_grouping aGrouping, const home_group_key& aKey) -> QString;

	/// \brief [[BPR-1364]]. How every Home list says it opens a row: a single
	/// click only selects, so the gesture is named for keyboard and
	/// screen-reader users alike. Each Home list's accessible description.
	[[nodiscard]] auto home_open_description() -> QString;

	/// \brief [[BPR-1365]]. Clears a Home list's selection and keeps its current
	/// row, so the list still knows which row Return and Open Review mean.
	void home_hide_selection(QAbstractItemView& aView);
	/// \brief [[BPR-1365]]. Selects a Home list's current row, if it has one.
	void home_show_selection(QAbstractItemView& aView);

	/// \brief [[BPR-1865]]. What Home's filter found, shared by the list and
	/// every slice of it.
	///
	/// \details The core ranked the rows (`core::rank_home_filter`); this is
	/// that answer by row of the queue's source model, so a slice can admit,
	/// order and mark a row without asking again.
	struct home_filter_state
	{
		QString Query;
		bool    Active = false;
		/// The row's place in the ranking, best first; -1 for no match.
		std::vector<int> Rank;
		/// The marked runs, as `home_row_role::title_marks`,
		/// `identity_marks` and `author_marks` answer them.
		std::vector<std::array<QVariant, 3U>> Marks;

		/// \brief The rank of one source row, or -1.
		[[nodiscard]] auto rank(int aRow) const -> int;
	};

	/// \brief [[BPR-0776]] [[BPR-0783]]. One slice of the decided, filtered queue:
	/// a state panel, a group panel, or a state band inside a group.
	///
	/// \details A filter, not a second queue: it holds no item. Left unordered it
	/// keeps the order of the queue beneath it, which is the core's or the
	/// reviewer's chosen sort. Ordered by state it puts the state first and that
	/// same chosen order within each state, because state is always Home's first
	/// key and Group only changes the panels around the rows.
	class home_slice_model final : public QSortFilterProxyModel
	{
	public:
		explicit home_slice_model(review_landing_filter_model& aQueue, QObject* aParent = nullptr);

		/// \brief Admits only the rows of one group; an empty key admits every row.
		void set_key(application::home_grouping aGrouping, const home_group_key& aKey);
		/// \brief Admits only one of Home's states; nothing admits every state.
		void set_state(std::optional<home_group> aState);
		/// \brief Orders by state first, then by the queue's own order within it.
		void set_state_ordered(bool aOrdered);
		/// \brief [[BPR-1865]]. The filter this slice admits and orders by.
		void set_filter(const home_filter_state* aFilter);
		/// \brief [[BPR-1865]]. Admits and orders again after the filter
		/// changed: while it filters, by its ranking, best first.
		void refilter();
		/// \brief Whether this slice's rows answer with their account chip.
		///
		/// \details A row drops the chip where its group already says the account:
		/// under Account grouping, and in a group whose rows are all one account.
		void set_chips(bool aChips);
		/// \brief RFC-BPR-0108, [[BPR-2550]]. The pull requests
		/// ("owner/name#123") whose local draft holds something unpublished,
		/// each with the words that say what; the list owns the map.
		void set_prepared(const QHash<QString, QString>* aPrepared) noexcept;
		/// \brief RFC-BPR-0138 ([[BPR-2553]]). The babysat pull requests
		/// ("owner/name#123"), whose rows carry the Babysitting chip.
		void set_babysat(const QSet<QString>* aBabysat) noexcept;

		[[nodiscard]] auto state() const noexcept -> std::optional<home_group>;
		[[nodiscard]] auto key() const -> home_group_key;
		[[nodiscard]] auto chips() const noexcept -> bool;

		[[nodiscard]] auto data(const QModelIndex& aIndex, int aRole) const -> QVariant override;

	protected:
		[[nodiscard]] auto filterAcceptsRow(int aSourceRow, const QModelIndex& aSourceParent) const
			-> bool override;
		[[nodiscard]] auto lessThan(const QModelIndex& aLeft, const QModelIndex& aRight) const
			-> bool override;

	private:
		/// \brief The row of the queue's source model that one row of the
		/// queue stands for, or -1.
		[[nodiscard]] auto source_row(const QModelIndex& aQueueIndex) const -> int;
		[[nodiscard]] auto prepared_data(const QModelIndex& aIndex, int aRole) const -> QVariant;
		[[nodiscard]] auto prepared_description(const QModelIndex& aIndex) const -> QString;
		[[nodiscard]] auto filtering() const noexcept -> bool;

		review_landing_filter_model&   Queue;
		const home_filter_state*       Filter   = nullptr;
		application::home_grouping     Grouping = application::home_grouping::none;
		home_group_key                 Key;
		std::optional<home_group>      State;
		bool                           StateOrdered = false;
		bool                           Chips        = true;
		const QHash<QString, QString>* Prepared     = nullptr;
		const QSet<QString>*           Babysat      = nullptr;
	};

	/// \brief [[BPR-0776]]. A list view exactly as tall as its rows, inside a panel.
	///
	/// \details Home scrolls as one page, so a panel's list never scrolls on its
	/// own. Its height is the view's own laid-out content, which the view
	/// recomputes whenever its rows or its width change; a wheel it cannot use
	/// reaches the page.
	template <typename TView>
	class home_fitted_view final : public TView
	{
	public:
		explicit home_fitted_view(QWidget* const aParent = nullptr)
			: TView{ aParent }
		{
			this->setFrameShape(QFrame::NoFrame);
			this->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
			this->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
			this->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
			this->setResizeMode(QListView::Adjust);
			this->setUniformItemSizes(false);
			this->setWordWrap(true);
			this->setMouseTracking(true);
			this->viewport()->setAttribute(Qt::WA_Hover);
			this->setSelectionMode(QAbstractItemView::SingleSelection);
			this->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
		}

		// Both supported bases explicitly instantiate every override in home_list.cpp.
		// The per-translation-unit check cannot see those definitions in callers.
		// NOLINTNEXTLINE(portability-template-virtual-member-function)
		[[nodiscard]] auto sizeHint() const -> QSize override
		{
			return { TView::sizeHint().width(), fitted_height() };
		}

		// NOLINTNEXTLINE(portability-template-virtual-member-function)
		[[nodiscard]] auto minimumSizeHint() const -> QSize override
		{
			return { 0, fitted_height() };
		}

		[[nodiscard]] auto fitted_height() const -> int
		{
			return this->contentsSize().height() + (2 * this->frameWidth());
		}

	protected:
		// NOLINTNEXTLINE(portability-template-virtual-member-function)
		void updateGeometries() override
		{
			TView::updateGeometries();
			const auto height = fitted_height();
			if (height != Fitted) {
				Fitted = height;
				this->updateGeometry();
			}
		}

	private:
		int Fitted = -1;
	};

	// Instantiate every virtual override for both supported Qt bases in
	// home_list.cpp, independent of which methods a caller happens to use.
	extern template class home_fitted_view<QListView>;
	extern template class home_fitted_view<QListWidget>;

	using home_row_view    = home_fitted_view<QListView>;
	using home_recent_view = home_fitted_view<QListWidget>;

	/// \brief [[BPR-0776]]. A row's action, shown on the hovered row and on the
	/// current row while its list has focus.
	///
	/// \details A real button, so it paints natively and is reachable by
	/// assistive technology; it takes no focus, because the keyboard already has
	/// the row (Shift and Return) and the row's menu. It is shown only for a row
	/// whose `home_row_role::row_action` names an action.
	///
	/// [[BPR-1338]]. Given `home_row_role::icon_action`, it is an icon-only
	/// button for the rows that name one, in the place the delegate keeps for it.
	class home_row_action final : public QToolButton
	{
	public:
		home_row_action(QAbstractItemView& aView, const QString& aText, int aRole = home_row_role::row_action);

		void               set_trigger(std::function<void(int aRow)> aTrigger);
		[[nodiscard]] auto row() const noexcept -> int;
		void               refresh();

	protected:
		auto eventFilter(QObject* aWatched, QEvent* aEvent) -> bool override;

	private:
		QAbstractItemView&            View;
		int                           Role     = home_row_role::row_action;
		int                           Row      = -1;
		int                           HoverRow = -1;
		std::function<void(int aRow)> Trigger;
	};

	/// \brief [[BPR-0776]] [[BPR-0783]]. Home's list: the decided queue arranged
	/// by the window's view, with Recently viewed and then Ignored last in every
	/// arrangement.
	///
	/// \details Rows are always in state order — Needs me, then Waiting on
	/// others, then Following — because state is Home's first key and Group only
	/// changes the panels around the rows. Four arrangements:
	///
	/// - Group None with State headers on: one panel per state.
	/// - Group None with State headers off: one neutral card of state-ordered
	///   rows, each carrying its state's 3-point mark.
	/// - A grouping with State headers on: one neutral panel per group, with a
	///   slim tinted band per non-empty state nested inside it.
	/// - A grouping with State headers off: the group's rows directly, in state
	///   order, with their marks.
	///
	/// An empty state, band or group is not shown. When the ready queue of a
	/// signed-in window is empty, Needs me holds one sentence whose link opens
	/// Home & queue; no empty box is drawn in any arrangement. The list
	/// decides nothing: it reports a row chosen, a link followed, a row action
	/// taken and a collapse changed, and the window acts.
	class home_list final : public QScrollArea
	{
	public:
		explicit home_list(review_landing_filter_model& aQueue, QWidget* aParent = nullptr);

		/// \brief Takes Recently viewed as the last panel.
		void adopt_recent(home_recent_view& aRecent);
		/// \brief RFC-BPR-0138 as amended 2026-12-08 ([[BPR-2553]]). Takes the
		/// Babysitting section as the first panel, above every arrangement, and
		/// `aHeaderAction` (its Pause) on the panel's header line.
		void adopt_babysitting(QWidget& aSection, QWidget* aHeaderAction, std::function<std::vector<QWidget*>()> aFocusChain);
		/// \brief Its count of babysat pull requests and collapsed summary; the
		/// panel shows while it has a line or babysitting is paused.
		/// \param aEarly [[BPR-2557]]. Shown before the queue is: while the
		/// window's account is still being checked, the stored babysat set is
		/// on Home at once (the owner, 2026-12-09).
		void               set_babysitting(int aCount, const QString& aSummary, bool aShown, bool aEarly = false);
		[[nodiscard]] auto babysitting_panel() const noexcept -> home_panel*;
		/// \brief RFC-BPR-0108 (X02) as amended 2026-12-07 ([[BPR-2550]]).
		/// Marks the rows of these pull requests ("owner/name#123") Unpublished,
		/// each with its tooltip: what its local draft holds that GitHub does not.
		void               set_prepared(QHash<QString, QString> aPrepared);
		[[nodiscard]] auto prepared() const noexcept -> const QHash<QString, QString>&;
		/// \brief RFC-BPR-0138 ([[BPR-2553]]). The rows of these pull requests
		/// ("owner/name#123") carry the Babysitting chip.
		void set_babysat(QSet<QString> aBabysat);
		void set_open_dispatch(std::function<void(const core::queue_item&)> aDispatch);
		void set_settings_dispatch(std::function<void()> aDispatch);
		/// \brief [[BPR-1580]]. The filtered sentence's Clear filters.
		void set_clear_filters_dispatch(std::function<void()> aDispatch);
		/// \brief [[BPR-1843]]. A Recently viewed row's Open on GitHub, from its
		/// icon button: the row it is on.
		void set_recent_page_dispatch(std::function<void(int aRow)> aDispatch);
		/// \brief [[BPR-1683]]. A queue row asked to be ignored, or an
		/// ignored row to be unignored: Delete or Backspace on it, or an
		/// ignored row's Unignore. The item says which it is.
		void set_ignore_dispatch(std::function<void(const core::queue_item&)> aDispatch);
		/// \brief A queue row asked to have its new commits marked seen:
		/// Ctrl+Shift+U (⇧⌘U) on it. The window decides whether Seen is offered.
		void set_seen_dispatch(std::function<void(const core::queue_item&)> aDispatch);
		/// \brief RFC-BPR-0122 ([[BPR-2105]]). A Returned row's Address
		/// feedback, its own button on hover and focus.
		void set_address_feedback_dispatch(std::function<void(const core::queue_item&)> aDispatch);
		/// \brief Style the Returned row's action for the selected feedback agent.
		void set_address_feedback_agent_ready(bool aReady);
		/// \brief [[BPR-1338]]. A queue row's Open on GitHub, from its icon button.
		void set_page_dispatch(std::function<void(const core::queue_item&)> aDispatch);
		/// \brief [[BPR-1338]]. The icon and tooltip every queue row's Open on
		/// GitHub button shows, the window action's.
		void set_page_action(const QIcon& aIcon, const QString& aToolTip);
		/// \brief [[BPR-1338]]. A right click on a queue row: the row is current,
		/// and the window shows its menu at this global point.
		void set_row_menu_dispatch(std::function<void(const QPoint& aGlobal)> aDispatch);
		/// \brief [[BPR-1338]]. Told when a queue row becomes current.
		void set_current_observer(std::function<void()> aObserver);
		/// \brief [[BPR-1342]]. A queue row asked to open in a new window: ⌘Return
		/// (Ctrl+Return off macOS) on the current row, ⌘-click or middle-click.
		void set_new_window_dispatch(std::function<void(const core::queue_item&)> aDispatch);
		/// \brief [[BPR-1342]]. A Recently viewed row asked to open in a new
		/// window by ⌘-click or middle-click; its keys are the window's.
		void set_recent_new_window_dispatch(std::function<void(int aRow)> aDispatch);
		/// \brief Whether the queue is ready and the window has an account to list it for.
		void set_queue_status(bool aReady, bool aAccount);
		/// \brief RFC-BPR-0062. With no saved repository for the account, an
		/// empty queue shows no Needs me lane: its sentence is all it could hold.
		void               set_onboarding(bool aOnboarding);
		[[nodiscard]] auto onboarding() const noexcept -> bool;
		void               set_recent(int aCount, const QString& aSummary);
		void               set_state_colours(const home_state_colours& aColours);

		/// \brief [[BPR-0783]]. What Home groups its rows by; None is the default.
		void set_grouping(application::home_grouping aGrouping);
		/// \brief [[BPR-0783]]. Whether a state is a panel of its own, or a mark on its rows.
		void set_state_headers(bool aHeaders);
		/// \brief [[BPR-0783]]. The collapse of the panels that carry no name, as
		/// bits of `application::home_collapsed_panel`.
		///
		/// \details Only these are the window's to remember: a group panel's key
		/// would name what was reviewed, which the settings store does not hold.
		void               set_collapsed_panels(std::uint8_t aCollapsed);
		[[nodiscard]] auto grouping() const noexcept -> application::home_grouping;
		[[nodiscard]] auto state_headers() const noexcept -> bool;
		[[nodiscard]] auto collapsed_panels() const noexcept -> std::uint8_t;
		/// \brief Told when a nameless panel's collapse changed, so the window
		/// can dispatch its whole view.
		void set_view_observer(std::function<void()> aObserver);

		/// \brief [[BPR-1357]]. The row a pull request is being opened from.
		///
		/// \details Every shown row with that identity says so; the one that
		/// asked (the current row, or the first in reading order) carries the
		/// Cancel or Retry button. The mark turns while the phase is opening
		/// or waiting. The list decides nothing: the phase, line and action are
		/// the window's presentation of the core's state.
		void set_open(home_row_open aOpen);
		/// \brief The shown list that carries the open row's action, or null when
		/// no shown row is the one being opened from.
		[[nodiscard]] auto open_view() const -> QAbstractItemView*;
		/// \brief The open row's Cancel or Retry button.
		[[nodiscard]] auto open_action() const noexcept -> QToolButton*;
		void               set_open_action_dispatch(std::function<void()> aDispatch);

		/// \brief [[BPR-1365]]. Whether the queue's current row shows as selected.
		///
		/// \details Home shows one selection, in the list that last took its
		/// keyboard. While another list has it, the queue keeps its current row
		/// but selects nothing, whatever makes a row current meanwhile.
		void               set_selection_shown(bool aShown);
		[[nodiscard]] auto selection_shown() const noexcept -> bool;

		/// \brief [[BPR-1865]]. Filters every list by a query, which the core
		/// matches and ranks; a blank query filters nothing.
		///
		/// \details Each panel keeps the rows that match, best first, and a
		/// panel with none is not shown. While it filters every panel is held
		/// open, and its own collapse comes back once the query is cleared.
		/// The best match anywhere becomes the current result.
		void               set_filter(const QString& aQuery);
		[[nodiscard]] auto filter() const -> QString;
		[[nodiscard]] auto filter_state() const noexcept -> const home_filter_state&;
		/// \brief The rows the filter shows, in every list.
		[[nodiscard]] auto filter_matches() const -> int;
		/// \brief Moves the current result to the next (`aStep` 1) or previous
		/// (-1) one in reading order; answers whether it moved.
		auto step_filter(int aStep) -> bool;
		/// \brief Opens the current result, here or in a new window.
		void open_filter_result(bool aNewWindow);
		/// \brief Puts the keyboard on the current result, or on the first row.
		void focus_filter_result();
		/// \brief The list holding the current result, and its row; none while
		/// nothing matches.
		[[nodiscard]] auto filter_result_view() const noexcept -> QAbstractItemView*;
		[[nodiscard]] auto filter_result() const -> QModelIndex;
		/// \brief Matches elsewhere on Home (the Active review card, Review
		/// Cycles), so the list does not say nothing matches.
		void set_filter_elsewhere(int aMatches);
		/// \brief The sentence shown when nothing on Home matches.
		[[nodiscard]] auto filter_sentence() const noexcept -> QLabel*;
		/// \brief Typing in a list: a character, or "/" (an empty text), the
		/// field takes the keyboard for.
		void set_filter_typing_dispatch(std::function<void(const QString&)> aDispatch);
		/// \brief Told which list the current result moved to, so the window
		/// can show the selection there.
		void set_filter_result_observer(std::function<void(QAbstractItemView*)> aObserver);
		/// \brief A Recently viewed result opened in this window.
		void set_recent_open_dispatch(std::function<void(int aRow)> aDispatch);

		/// \brief Recounts every panel, and shows or hides each by what it holds.
		void refresh();
		/// \brief Makes one queue identity current; a focusing selection expands
		/// the group and the band that hold it.
		auto select(const core::pull_request_ref& aRef, bool aFocus) -> bool;
		void focus_first_row();
		void update_sticky_headers();

		[[nodiscard]] auto current_queue_item() const -> std::optional<core::queue_item>;
		/// \brief The list holding the current queue row, or null.
		[[nodiscard]] auto current_view() const -> QListView*;
		[[nodiscard]] auto state_panel(home_group aGroup) const noexcept -> home_panel*;
		[[nodiscard]] auto state_view(home_group aGroup) const noexcept -> QListView*;
		[[nodiscard]] auto state_model(home_group aGroup) const noexcept -> home_slice_model*;
		/// \brief [[BPR-0783]]. Group None with State headers off: one card of rows.
		[[nodiscard]] auto flat_panel() const noexcept -> home_panel*;
		[[nodiscard]] auto flat_view() const noexcept -> QListView*;
		/// \brief [[BPR-0783]]. The group panels, in the order they are shown.
		[[nodiscard]] auto group_panels() const -> std::vector<home_panel*>;
		/// \brief The group panel of that name, or null while none is shown.
		[[nodiscard]] auto group_panel(const QString& aName) const -> home_panel*;
		/// \brief One group's state band, or null when that state is not in it.
		[[nodiscard]] auto band_panel(const home_panel& aGroup, home_group aState) const -> home_panel*;
		/// \brief The rows any panel shows, or null when it shows none.
		[[nodiscard]] auto rows_view(const home_panel& aPanel) const -> QAbstractItemView*;
		/// \brief [[BPR-0783]]. Whether the queue names more than one account, so
		/// its rows carry a chip somewhere.
		[[nodiscard]] auto account_chips() const -> bool;
		[[nodiscard]] auto recent_panel() const noexcept -> home_panel*;
		/// \brief [[BPR-1843]]. Recently viewed rows' Open on GitHub button.
		[[nodiscard]] auto recent_page_action() const noexcept -> home_row_action*;
		/// \brief [[BPR-1683]]. Ignored, the last panel, starting collapsed.
		[[nodiscard]] auto ignored_panel() const noexcept -> home_panel*;
		[[nodiscard]] auto ignored_view() const noexcept -> QListView*;
		/// \brief [[BPR-1683]]. An ignored row's Unignore button.
		[[nodiscard]] auto ignored_action() const noexcept -> home_row_action*;
		[[nodiscard]] auto empty_sentence() const noexcept -> QLabel*;
		/// \brief [[BPR-1580]]. The sentence shown when the queue has rows and
		/// the view's filters hide every one, with Clear filters.
		[[nodiscard]] auto filtered_sentence() const noexcept -> QLabel*;
		[[nodiscard]] auto row_delegate() const noexcept -> home_row_delegate*;
		/// \brief True while the queue's rows may be shown: an account, and the list on screen.
		[[nodiscard]] auto queue_shown() const -> bool;
		/// \brief The keyboard stops of every shown panel, in reading order.
		[[nodiscard]] auto focus_chain() const -> std::vector<QWidget*>;

		static constexpr int panel_gap = 14;

	protected:
		auto eventFilter(QObject* aWatched, QEvent* aEvent) -> bool override;

	private:
		/// \brief One group panel: its identity, and either its rows or its bands.
		struct group_entry
		{
			home_group_key                    Key;
			QString                           Name;
			home_panel*                       Panel     = nullptr;
			QWidget*                          Content   = nullptr;
			QVBoxLayout*                      Column    = nullptr;
			home_slice_model*                 RowsModel = nullptr;
			home_row_view*                    RowsView  = nullptr;
			std::array<home_panel*, 4U>       Bands{ };
			std::array<home_slice_model*, 4U> BandModels{ };
			std::array<home_row_view*, 4U>    BandViews{ };
		};

		/// \brief One shown panel and the rows it holds, in reading order.
		struct panel_stop
		{
			home_panel*        Panel = nullptr;
			QAbstractItemView* Rows  = nullptr;
		};

		/// RFC-BPR-0108. The marked pull requests every slice reads.
		QHash<QString, QString> Prepared;
		QSet<QString>           Babysat;
		void                    schedule_refresh();
		/// \brief [[BPR-1865]]. Ranks again once whatever changed has landed.
		void schedule_filter();
		void apply_filter();
		/// \brief Every slice model that exists, shown or not.
		[[nodiscard]] auto slice_models() const -> std::vector<home_slice_model*>;
		/// \brief The source row of one row of a list, or -1.
		[[nodiscard]] auto source_row_of(const QAbstractItemView& aView, const QModelIndex& aIndex) const -> int;
		/// \brief Every shown result in reading order.
		[[nodiscard]] auto filter_results() const -> std::vector<std::pair<QAbstractItemView*, QModelIndex>>;
		void               set_filter_result(QAbstractItemView* aView, const QModelIndex& aIndex);
		/// \brief Holds every panel open while the filter runs, keeping their
		/// own collapse to give back.
		void hold_panels_open();
		void release_panels();
		void update_filter_sentence();
		/// \brief Typing in a list goes to the filter; answers whether it was taken.
		auto read_filter_typing(const QKeyEvent& aKey) -> bool;
		/// \brief The keys of every group with a row, in the order of their first
		/// row in state order, ties by name.
		[[nodiscard]] auto ordered_keys() const -> std::vector<home_group_key>;
		auto               group_for(const home_group_key& aKey, const QString& aName) -> group_entry&;
		void               retire_groups(const std::vector<home_group_key>& aKept);
		/// \brief The accounts of every group, in one pass over the queue.
		///
		/// \details [[BPR-0783]]. Once per refresh rather than once per group: a
		/// group asking the whole queue for its own accounts is a scan per group.
		[[nodiscard]] auto group_accounts() const -> std::map<home_group_key, std::vector<home_account>>;
		void               refresh_group(
			group_entry& aGroup, const std::map<home_group_key, std::vector<home_account>>& aAccounts);
		/// \brief What the window remembers a named panel's collapse under, while it lives.
		///
		/// \details The grouping is part of it: an owner and a login can be the
		/// same word on the same host, and they are not the same group.
		[[nodiscard]] static auto collapse_key(
			application::home_grouping aGrouping, const home_group_key& aKey, std::optional<home_group> aState)
			-> QString;
		void observe_named_collapse(
			home_panel& aPanel, const home_group_key& aKey, std::optional<home_group> aState);
		void observe_nameless_collapse(home_panel& aPanel, std::uint8_t aBit);
		void apply_collapsed_panels();
		void adopt_current(QAbstractItemView* aView, const QModelIndex& aCurrent);
		void open_row(const QAbstractItemView& aView, const QModelIndex& aIndex);
		void open_row_in_new_window(const QAbstractItemView& aView, const QModelIndex& aIndex);
		/// \brief [[BPR-1342]]. A ⌘-click or middle-click on a row's viewport:
		/// pressed, it makes the row current; released on the same row, it
		/// opens it in a new window. Any other pointer event is not taken.
		auto               read_new_window_click(QObject* aWatched, QEvent* aEvent) -> bool;
		[[nodiscard]] auto item_of(const QAbstractItemView& aView, const QModelIndex& aIndex) const
			-> std::optional<core::queue_item>;
		void ensure_row_visible(QAbstractItemView& aView, const QModelIndex& aIndex, const home_panel& aPanel);
		void derive_link_colour();
		/// \brief [[BPR-1580]]. Writes the filtered sentence, its link in the
		/// sentence's own ink.
		void write_filtered_sentence();
		void adopt_rows(home_row_view& aView, home_slice_model& aModel, const QString& aName, const QString& aAccessible);
		/// \brief Every shown panel in reading order, with the rows it holds.
		[[nodiscard]] auto reading_order() const -> std::vector<panel_stop>;
		/// \brief Every live rows view, whichever arrangement is shown.
		[[nodiscard]] auto row_views() const -> std::vector<QAbstractItemView*>;
		auto               navigate_from_header(const home_panel& aPanel, int aKey) -> bool;
		auto               focus_row(QAbstractItemView& aView, int aRow) -> bool;
		/// \brief The panel that holds one rows view, or null.
		[[nodiscard]] auto panel_of(const QAbstractItemView& aView) const -> home_panel*;
		/// \brief [[BPR-1357]]. The row of a view that is the open row, or invalid.
		[[nodiscard]] auto open_index(const QAbstractItemView& aView) const -> QModelIndex;
		/// \brief [[BPR-1357]]. Puts the open row's button on its row, or hides it.
		void place_open_action();
		/// \brief [[BPR-1357]]. One turn of the opening mark, on the rows that show it.
		void turn_open_mark();
		/// \brief [[BPR-1357]]. Whether a row is being opened, so a second gesture
		/// on it asks for nothing.
		[[nodiscard]] auto opening(const QModelIndex& aIndex) const -> bool;

		review_landing_filter_model&              Queue;
		QWidget*                                  Column   = nullptr;
		QVBoxLayout*                              Layout   = nullptr;
		home_row_delegate*                        Delegate = nullptr;
		std::array<home_slice_model*, 4U>         StateModels{ };
		std::array<home_panel*, 4U>               StatePanels{ };
		std::array<home_row_view*, 4U>            StateViews{ };
		home_panel*                               FlatPanel = nullptr;
		home_slice_model*                         FlatModel = nullptr;
		home_row_view*                            FlatView  = nullptr;
		std::vector<std::unique_ptr<group_entry>> Groups;
		home_panel*                               RecentPanel = nullptr;
		/// RFC-BPR-0138 ([[BPR-2553]]).
		home_panel*                            BabysittingPanel = nullptr;
		bool                                   BabysittingShown = false;
		bool                                   BabysittingEarly = false;
		std::function<std::vector<QWidget*>()> BabysittingFocus;
		home_recent_view*                      RecentView   = nullptr;
		home_row_action*                       RecentAction = nullptr;
		/// [[BPR-1683]]. Ignored: its panel, slice, rows and Unignore.
		home_panel*                                  IgnoredPanel  = nullptr;
		home_slice_model*                            IgnoredModel  = nullptr;
		home_row_view*                               IgnoredView   = nullptr;
		home_row_action*                             IgnoredAction = nullptr;
		std::function<void(const core::queue_item&)> IgnoreDispatch;
		/// Mark New Commits Seen, by its key.
		std::function<void(const core::queue_item&)> SeenDispatch;
		/// RFC-BPR-0122. A Returned row's Address feedback.
		std::function<void(const core::queue_item&)> AddressFeedbackDispatch;
		bool                                         AddressFeedbackAgentReady = false;
		QLabel*                                      EmptySentence             = nullptr;
		QLabel*                                      FilteredSentence          = nullptr;
		/// [[BPR-1865]]. The filter, what it found and what it holds open.
		home_filter_state                            Filter;
		std::vector<int>                             RecentRank;
		QLabel*                                      FilterSentence = nullptr;
		QAbstractItemView*                           FilterView     = nullptr;
		QPersistentModelIndex                        FilterIndex;
		int                                          FilterElsewhere = 0;
		bool                                         FilterPending   = false;
		bool                                         FilterHeld      = false;
		bool                                         FilterGesture   = false;
		std::uint8_t                                 HeldPanels      = 0U;
		bool                                         HeldIgnored     = true;
		std::map<QString, bool>                      HeldGroups;
		std::function<void(const QString&)>          FilterTypingDispatch;
		std::function<void(QAbstractItemView*)>      FilterResultObserver;
		std::function<void(int aRow)>                RecentOpenDispatch;
		std::function<void()>                        ClearFiltersDispatch;
		QAbstractItemView*                           CurrentRows = nullptr;
		std::function<void(const core::queue_item&)> OpenDispatch;
		std::function<void()>                        SettingsDispatch;
		std::function<void(int aRow)>                RecentPageDispatch;
		std::function<void()>                        ViewObserver;
		std::function<void(const core::queue_item&)> PageDispatch;
		std::function<void(const QPoint&)>           RowMenuDispatch;
		std::function<void()>                        CurrentObserver;
		std::function<void(const core::queue_item&)> NewWindowDispatch;
		std::function<void(int aRow)>                RecentNewWindowDispatch;
		/// [[BPR-1342]]. The row a ⌘-click or middle-click pressed, so only a
		/// release on that same row opens it.
		QPersistentModelIndex NewWindowPress;
		QIcon                 PageIcon;
		QString               PageToolTip;
		/// [[BPR-1357]]. The open row's button, and the timer that turns its mark.
		QToolButton*          OpenAction = nullptr;
		QTimer*               OpenTurn   = nullptr;
		std::function<void()> OpenActionDispatch;
		/// The collapse of a group panel and of the bands inside it, keyed by the
		/// owner, repository or account it names. It lives as long as the window
		/// and is never dispatched, so nothing writes those names to a store.
		std::map<QString, bool>    GroupCollapse;
		application::home_grouping Grouping           = application::home_grouping::none;
		std::uint8_t               CollapsedPanels    = 0U;
		int                        RecentCount        = 0;
		bool                       StateHeaders       = true;
		bool                       QueueReady         = false;
		bool                       QueueAccount       = false;
		bool                       Onboarding         = false;
		bool                       RefreshPending     = false;
		bool                       RestoringSelection = false;
		bool                       SelectionShown     = true;
		/// Set while the list itself is moving a collapse, so adopting a view
		/// never reports it back as the reviewer's own gesture.
		bool ApplyingCollapse = false;
	};
} // namespace bpr::qt

#endif // BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_HOME_LIST_HPP
