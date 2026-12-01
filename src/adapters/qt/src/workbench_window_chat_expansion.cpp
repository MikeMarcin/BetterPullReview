/// \file
/// \brief Expand and Restore of a chat with an agent, in the window.
/// \details Owner: "Add expand / restore (or whatever language is common) to
/// side chats and agent tabs. Let it take up all horizontal space up to the
/// left drawers area". `core::chat_expansion` decides which chat is expanded
/// and when it steps back; the window lays it out. The Agent tab and the Tour
/// tab's chat widen the right drawer over the code, up to the drawers on the
/// left, which keep their widths (the tour's route keeps its own width beside
/// the chat); the item's chat covers the document column beside it, under
/// the document tabs. Restore puts back the splitter's sizes as they were.
/// Nothing is persisted, and no drag while a chat is expanded becomes the
/// drawer's width.
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/chat_header_view.hpp"
#include "bpr/qt/item_side_chat.hpp"
#include "bpr/qt/keyboard_shortcuts.hpp"
#include "bpr/qt/report_chats_drawer.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/tour_side_chat.hpp"
#include "bpr/qt/workbench_drawer.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "workbench_window_support.hpp"

#include <QAction>
#include <QApplication>
#include <QEvent>
#include <QMenu>
#include <QSplitter>
#include <QStackedWidget>
#include <QTabBar>
#include <QTimer>

#include <algorithm>
#include <array>
#include <functional>
#include <iterator>
#include <memory>
#include <utility>

namespace bpr::qt {
	namespace {
		/// Calls `Changed` whenever a watched chat is shown or hidden: a tab
		/// changed, a drawer or a column closed, a page put in front.
		class chat_visibility_watch final : public QObject
		{
		public:
			chat_visibility_watch(QObject* aParent, std::function<void()> aChanged)
				: QObject{ aParent }
				, Changed{ std::move(aChanged) }
			{
			}

		protected:
			auto eventFilter(QObject* aWatched, QEvent* aEvent) -> bool override
			{
				if (aEvent->type() == QEvent::Show || aEvent->type() == QEvent::Hide) {
					Changed();
				}
				return QObject::eventFilter(aWatched, aEvent);
			}

		private:
			std::function<void()> Changed;
		};
	} // namespace

	void workbench_window::wire_chat_expansion()
	{
		const auto wire = [this](chat_header_view* const aHeader, const core::chat_column aColumn) {
			if (aHeader != nullptr) {
				aHeader->set_expansion_dispatch([this, aColumn](const core::chat_expansion_gesture aGesture) { chat_expansion_gesture(aColumn, aGesture); });
			}
		};
		wire(AgentTab != nullptr ? AgentTab->header() : nullptr, core::chat_column::agent_tab);
		wire(TourEditor != nullptr ? TourEditor->side_chat()->header() : nullptr, core::chat_column::tour);
		wire(ItemSideChat != nullptr ? ItemSideChat->header() : nullptr, core::chat_column::review_item);
		auto* const watch = new chat_visibility_watch{ this, [this] { settle_chat_expansion(); } };
		for (auto* const watched : std::array<QWidget*, 4>{ AgentTab, TourEditor != nullptr ? TourEditor->side_chat() : nullptr, ItemSideChat, Drawers[1].Panel }) {
			if (watched != nullptr) {
				watched->installEventFilter(watch);
			}
		}
		if (TrayTabs != nullptr) {
			connect(TrayTabs, &QTabBar::currentChanged, this, [this] { settle_chat_expansion(); });
		}
		if (CentreStack != nullptr) {
			connect(CentreStack, &QStackedWidget::currentChanged, this, [this] { settle_chat_expansion(); });
		}

		// View → Expand Chat: the chat the keyboard is in, else the one that
		// shows. Its key is the chat's own (Command-Shift-M in the chat), so
		// the item carries none: a window-wide key would take the drafts'.
		ExpandChatAction = new QAction{ tr("Expand Chat"), this };
		ExpandChatAction->setObjectName(QStringLiteral("expandChatAction"));
		ExpandChatAction->setEnabled(false);
		connect(ExpandChatAction, &QAction::triggered, this, [this] {
			if (const auto target = core::chat_expansion_target(ChatExpansion, keyboard_chat(), chat_columns_shown()); target) {
				chat_expansion_gesture(*target, core::chat_expansion_gesture::toggle);
			}
		});
		if (ViewMenu != nullptr) {
			const auto actions = ViewMenu->actions();
			const auto after   = std::ranges::find(actions, ToggleDrawersAction);
			ViewMenu->insertAction(after != actions.end() && std::next(after) != actions.end() ? *std::next(after) : nullptr, ExpandChatAction);
			connect(ViewMenu, &QMenu::aboutToShow, this, [this] { update_expand_chat_action(); });
		}
		update_expand_chat_action();
	}

	auto workbench_window::chat_columns_shown() const -> core::chat_columns_shown
	{
		// The same pages that take the whole centre and hide the drawers
		// (`apply_drawer_layout`) leave no chat where Expand reaches it.
		const auto fullPage = CompositionPage != nullptr || TourPageOpen || local_overview()
			|| (Modality != nullptr && (Modality->current() == review_modality::discuss || Modality->current() == review_modality::threads));
		if (showing_home() || fullPage) {
			return { };
		}
		const auto drawer = DrawerStates.Conversations == core::workbench_drawer_state::expanded && TrayTabs != nullptr;
		return {
			.AgentTab   = drawer && AgentTab != nullptr && TrayTabs->currentIndex() == tray_findings_tab,
			.Tour       = tour_chat_wide(),
			.ReviewItem = item_chat_shown(drawer),
		};
	}

	auto workbench_window::item_chat_shown(const bool aDrawerOpen) const -> bool
	{
		if (ItemSideChat == nullptr || !ItemSideChat->column_open() || !ItemSideChat->tab_shown()) {
			return false;
		}
		// Beside a report the item's chat is the Comments drawer's page
		// (`home_item_side_chat`); beside the code it is the centre's column.
		if (ItemSideChat->in_drawer()) {
			return aDrawerOpen && TrayTabs->currentIndex() == tray_comments_tab && drawer_content_now() == core::comments_drawer_content::report_chats && ReportChats != nullptr
				&& ReportChats->page() == core::report_chats_page::chat;
		}
		return CentreStack != nullptr && CentreStack->currentWidget() == ComparisonPage;
	}

	auto workbench_window::drawer_chat_expanded() const -> bool
	{
		// The item's chat in the drawer widens the drawer as the Agent tab
		// does; beside the code it covers the document column instead.
		return ChatExpansion.expanded(core::chat_column::agent_tab) || ChatExpansion.expanded(core::chat_column::tour)
			|| (ChatExpansion.expanded(core::chat_column::review_item) && ItemSideChat != nullptr && ItemSideChat->in_drawer());
	}

	auto workbench_window::keyboard_chat() const -> std::optional<core::chat_column>
	{
		const auto* const focus = QApplication::focusWidget();
		if (focus == nullptr) {
			return std::nullopt;
		}
		if (ItemSideChat != nullptr && ItemSideChat->isAncestorOf(focus)) {
			return core::chat_column::review_item;
		}
		if (TourEditor != nullptr && TourEditor->side_chat()->isAncestorOf(focus)) {
			return core::chat_column::tour;
		}
		if (AgentTab != nullptr && AgentTab->isAncestorOf(focus)) {
			return core::chat_column::agent_tab;
		}
		return std::nullopt;
	}

	void workbench_window::chat_expansion_gesture(const core::chat_column aColumn, const core::chat_expansion_gesture aGesture)
	{
		const auto was = ChatExpansion;
		ChatExpansion  = core::reduce_chat_expansion(ChatExpansion, aColumn, aGesture, chat_columns_shown());
		present_chat_expansion(was);
	}

	void workbench_window::settle_chat_expansion()
	{
		if (SettlingChatExpansion) {
			return;
		}
		const auto was = ChatExpansion;
		ChatExpansion  = core::settle_chat_expansion(ChatExpansion, chat_columns_shown());
		present_chat_expansion(was);
	}

	void workbench_window::present_chat_expansion(const core::chat_expansion& aWas)
	{
		SettlingChatExpansion = true;
		const auto shown      = chat_columns_shown();
		if (AgentTab != nullptr) {
			AgentTab->set_expansion(core::chat_expansion_offer_for(ChatExpansion, core::chat_column::agent_tab, shown));
		}
		if (TourEditor != nullptr) {
			TourEditor->side_chat()->set_expansion(core::chat_expansion_offer_for(ChatExpansion, core::chat_column::tour, shown));
		}
		if (ItemSideChat != nullptr) {
			ItemSideChat->set_expansion(core::chat_expansion_offer_for(ChatExpansion, core::chat_column::review_item, shown));
		}
		if (aWas != ChatExpansion) {
			// The item's chat does not move while expanded (it is restored
			// before it moves), so where it stands now is where it stood.
			const auto itemInDrawer = ItemSideChat != nullptr && ItemSideChat->in_drawer();
			const auto drawerWas    = aWas.expanded(core::chat_column::agent_tab) || aWas.expanded(core::chat_column::tour) || (aWas.expanded(core::chat_column::review_item) && itemInDrawer);
			const auto drawerNow    = drawer_chat_expanded();
			if (drawerNow && !drawerWas) {
				ChatExpansionSizes         = CentralSplitter->sizes();
				ChatExpansionSplitterWidth = CentralSplitter->width();
			}
			// The tour's route keeps its width beside an expanded chat: the
			// chat takes what the drawer gains, and gives back only that.
			if (TourChatSplit != nullptr && TourChatSplit->count() == 2) {
				if (ChatExpansion.expanded(core::chat_column::tour) && !aWas.expanded(core::chat_column::tour)) {
					ChatExpansionTourSizes = TourChatSplit->sizes();
					TourChatSplit->setStretchFactor(0, 0);
					TourChatSplit->setStretchFactor(1, 1);
					TourChatSplit->widget(0)->setMaximumWidth(std::max(ChatExpansionTourSizes.at(0), TourChatSplit->widget(0)->minimumWidth()));
					// Once the drawer has widened, the chat has what it gained.
					QTimer::singleShot(0, this, [this] {
						if (TourChatSplit == nullptr || !ChatExpansion.expanded(core::chat_column::tour) || ChatExpansionTourSizes.size() != 2) {
							return;
						}
						const auto sizes = TourChatSplit->sizes();
						const auto total = sizes.at(0) + sizes.at(1);
						const auto route = std::min(ChatExpansionTourSizes.at(0), total - TourChatSplit->widget(1)->minimumWidth());
						if (sizes.at(0) != route) {
							TourChatSplit->setSizes({ route, total - route });
						}
					});
				} else if (aWas.expanded(core::chat_column::tour) && !ChatExpansion.expanded(core::chat_column::tour)) {
					// The route stays pinned until the drawer has narrowed back
					// to the width it had, then both columns are put back.
					auto attempt = std::make_shared<std::function<void(int)>>();
					*attempt     = [this, weak = std::weak_ptr{ attempt }](const int aLeft) {
						if (TourChatSplit == nullptr || ChatExpansion.expanded(core::chat_column::tour)) {
							return;
						}
						const auto sizes = TourChatSplit->sizes();
						const auto same  = ChatExpansionTourSizes.size() == 2 && sizes.size() == 2 && sizes.at(0) + sizes.at(1) == ChatExpansionTourSizes.at(0) + ChatExpansionTourSizes.at(1);
						if (!same && aLeft > 0) {
							if (auto strong = weak.lock(); strong) {
								QTimer::singleShot(0, this, [strong, aLeft] { (*strong)(aLeft - 1); });
							}
							return;
						}
						TourChatSplit->widget(0)->setMaximumWidth(QWIDGETSIZE_MAX);
						TourChatSplit->setStretchFactor(0, 9);
						TourChatSplit->setStretchFactor(1, 11);
						// The stretch factors are the split's own again; a
						// change of them shares the split out anew, so the
						// sizes are put back after it.
						if (same) {
							TourChatSplit->setSizes(ChatExpansionTourSizes);
						}
					};
					QTimer::singleShot(0, this, [attempt] { (*attempt)(8); });
				}
			}
			if (CentreSurface != nullptr) {
				CentreSurface->setVisible(!drawerNow);
			}
			CentralSplitter->setStretchFactor(3, drawerNow ? 1 : 0);
			if (DocumentColumn != nullptr && CentreSurface != nullptr) {
				// The centre keeps the floor the document column gave it, so a
				// squeezed window shares its width out as it did: the drawers
				// on the left do not grow into what the column gave up.
				const auto item = !itemInDrawer && ChatExpansion.expanded(core::chat_column::review_item);
				if (item && !aWas.expanded(core::chat_column::review_item)) {
					ChatExpansionCentreMinimum = CentreSurface->minimumWidth();
					CentreSurface->setMinimumWidth(std::max(ChatExpansionCentreMinimum, CentreSurface->minimumSizeHint().width()));
				} else if (!item && !itemInDrawer && aWas.expanded(core::chat_column::review_item)) {
					CentreSurface->setMinimumWidth(ChatExpansionCentreMinimum);
				}
				DocumentColumn->setVisible(!item);
			}
			apply_drawer_widths();
			if (drawerWas && !drawerNow && !ApplyingLayout && DrawerStates.Conversations == core::workbench_drawer_state::expanded && tour_chat_wide() == aWas.expanded(core::chat_column::tour) && ChatExpansionSizes.size() == CentralSplitter->count() && CentralSplitter->width() == ChatExpansionSplitterWidth) {
				// Restored in a window as wide as it was, the drawer holding
				// what it held (the tour's two columns, or one tab): the
				// splitter is put back exactly, a squeeze it had included.
				// Otherwise the drawer takes the widths of what shows now.
				ApplyingLayout = true;
				CentralSplitter->setSizes(ChatExpansionSizes);
				ApplyingLayout = false;
			}
		}
		update_expand_chat_action();
		SettlingChatExpansion = false;
	}

	void workbench_window::update_expand_chat_action()
	{
		if (ExpandChatAction == nullptr) {
			return;
		}
		const auto target   = core::chat_expansion_target(ChatExpansion, keyboard_chat(), chat_columns_shown());
		const auto restores = target && ChatExpansion.expanded(*target);
		ExpandChatAction->setEnabled(target.has_value());
		ExpandChatAction->setText(restores ? tr("Restore Chat") : tr("Expand Chat"));
		const auto key = shortcut_key(shortcut_command::expand_chat).toString(QKeySequence::NativeText);
		ExpandChatAction->setStatusTip(restores ? tr("Put the chat back beside the code (%1 or Esc in the chat)").arg(key) : tr("Widen the chat over the code, up to the drawers on the left (%1 in the chat)").arg(key));
		ExpandChatAction->setToolTip(ExpandChatAction->statusTip());
	}
}
