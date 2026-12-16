/// \file
/// \brief [[BPR-2458]]. The right drawer's tabs follow the document tab in
/// front.
/// \details Owner, 2026-12-01, of the report's chats in the drawer: "I think
/// the drawer's tabs need to get swapped out depending on which document tab
/// is active." And of the tour's: "the right drawer tabs should be context
/// sensitive to the document tab open, meaning there should be only tour
/// when the tour document is active." `core::decide_drawer_tabs` says which
/// tabs the drawer has and `core::route_drawer_tab` where a tab asked for
/// goes; this file swaps them. Beside a report or the tour's tab the drawer
/// wears the tray's header with the one tab that context has; beside a
/// file's tab it wears the header its mode always had, on the tab it was left
/// on. Every tab's page is the widget it always was, hidden while its context
/// is away, so a chat, a draft, a question half typed and each page's scroll
/// are where they were when the context comes back. Nothing here changes the
/// drawer's width.
#include "bpr/core/drawer_tabs.hpp"
#include "bpr/qt/dif_runtime.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/overview_status_drawer.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "drawer_tab_bar.hpp"
#include "workbench_window_support.hpp"

#include <QAction>
#include <QElapsedTimer>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTabBar>

#include <array>
#include <cstddef>
#include <vector>

namespace bpr::qt {
	namespace {
		/// A tab's place in the tray's row; -1 for a tab the row has not
		/// (Workflow is Author's own header's).
		[[nodiscard]] auto tray_index_of(const core::drawer_tab aTab) noexcept -> int
		{
			switch (aTab) {
			case core::drawer_tab::comments:
			case core::drawer_tab::chats:    return tray_comments_tab;
			case core::drawer_tab::tour:     return tray_tour_tab;
			case core::drawer_tab::agent:    return tray_findings_tab;
			case core::drawer_tab::workflow: break;
			}
			return -1;
		}

		/// A tab's place in Author's own row; -1 for a tab it has not
		/// ([[BPR-2653]]: Tour is not one of them).
		[[nodiscard]] auto author_index_of(const core::drawer_tab aTab) noexcept -> int
		{
			switch (aTab) {
			case core::drawer_tab::workflow: return author_workflow_tab;
			case core::drawer_tab::agent:    return author_agent_tab;
			case core::drawer_tab::tour:
			case core::drawer_tab::comments:
			case core::drawer_tab::chats:    break;
			}
			return -1;
		}

		[[nodiscard]] auto mode_of(const review_modality aModality) noexcept -> core::author_mode
		{
			switch (aModality) {
			case review_modality::overview: return core::author_mode::overview;
			case review_modality::review:   return core::author_mode::review;
			case review_modality::discuss:  return core::author_mode::discuss;
			case review_modality::author:   return core::author_mode::author;
			}
			return core::author_mode::review;
		}
	} // namespace

	auto workbench_window::drawer_tab_at(const int aIndex) const noexcept -> core::drawer_tab
	{
		switch (aIndex) {
		case tray_tour_tab:     return core::drawer_tab::tour;
		case tray_findings_tab: return core::drawer_tab::agent;
		default:                break;
		}
		// The first tab is the report's chats beside a report, and the
		// comments everywhere else.
		return DrawerTabs.Context == core::drawer_context::report ? core::drawer_tab::chats : core::drawer_tab::comments;
	}

	auto workbench_window::drawer_tab_facts_now() const -> core::drawer_tab_facts
	{
		auto facts = core::drawer_tab_facts{ };
		// A review composed as a page covers the code as Discuss does; with
		// no mode yet the window shows no document tab.
		if (CompositionPage != nullptr) {
			facts.Mode = core::author_mode::discuss;
		} else if (Modality == nullptr) {
			facts.Mode = core::author_mode::overview;
		} else {
			facts.Mode = mode_of(Modality->current());
			// Author's drawer is Author's only while the window offers it.
			if (facts.Mode == core::author_mode::author && (!author_case().has_value() || showing_home())) {
				facts.Mode = core::author_mode::review;
			}
		}
		facts.InFront = ReportShown ? core::drawer_document::report : TourShown ? core::drawer_document::tour
																				: core::drawer_document::file;
		facts.Tour    = TourContent;
		return facts;
	}

	void workbench_window::apply_drawer_tabs()
	{
		if (TrayTabs == nullptr || TrayPages == nullptr || TrayHeader == nullptr || DrawerTabsApplying) {
			return;
		}
		const auto facts     = drawer_tab_facts_now();
		const auto tabs      = core::decide_drawer_tabs(facts);
		const auto was       = DrawerTabs;
		const auto authoring = facts.Mode == core::author_mode::author && AuthorHeader != nullptr && AuthorTabs != nullptr;
		const auto document  = tabs.Context != core::drawer_context::code;
		DrawerTabs           = tabs;
		// Which header: Author's own beside the code in Author, the tray's
		// everywhere else. A document's one tab is the tray's in every mode.
		const auto trayHeader = !authoring || document;
		const auto reheaded   = AuthorHeader != nullptr && (TrayHeader->isHidden() == trayHeader || AuthorHeader->isHidden() == (authoring && !document));
		if (AuthorHeader != nullptr) {
			TrayHeader->setVisible(trayHeader);
			AuthorHeader->setVisible(authoring && !document);
		}
		// The tray's row: beside the code Comments and Agent with Tour while
		// it holds something (Author's header covers the row, which still
		// names the page behind it); beside a document, that context's one.
		// [[BPR-2653]]. Author's own row has no Tour tab; the tray's row
		// behind it keeps Review's ("in review tour tab is still fine"), so
		// a Review left on Tour comes back on it past Author's Workflow.
		auto behind      = facts;
		behind.Mode      = core::author_mode::review;
		const auto row   = facts.Mode == core::author_mode::author && !document ? core::decide_drawer_tabs(behind) : tabs;
		const auto shows = [&row, document](const int aIndex) {
			switch (aIndex) {
			case tray_comments_tab: return !document || row.holds(core::drawer_tab::chats);
			case tray_tour_tab:     return row.holds(core::drawer_tab::tour);
			default:                return !document;
			}
		};
		const auto front   = core::drawer_tab_in_front(row, CodeDrawerTab);
		const auto current = TrayTabs->currentIndex();
		// A context that is new puts its own tab in front; so does a tab in
		// front that the row no longer has. Within one context the tab in
		// front is the person's.
		const auto swapped = was.Context != tabs.Context;
		auto       target  = current;
		if (swapped || !shows(current)) {
			target = tray_index_of(front) >= 0 ? tray_index_of(front) : tray_index_of(CodeDrawerTab);
			if (target < 0 || !shows(target)) {
				target = tray_comments_tab;
			}
		}
		DrawerTabsApplying = true;
		// The tab to be in front shows before the others go, so the row
		// never picks a tab of its own.
		TrayTabs->setTabVisible(target, true);
		if (TrayTabs->currentIndex() != target) {
			TrayTabs->setCurrentIndex(target);
		}
		auto reshaped = false;
		for (auto index = 0; index < TrayTabs->count(); ++index) {
			if (TrayTabs->isTabVisible(index) != shows(index)) {
				TrayTabs->setTabVisible(index, shows(index));
				reshaped = true;
			}
		}
		DrawerTabsApplying = false;
		TrayTabs->setAccessibleDescription(tabs.Context == core::drawer_context::report     ? tr("Chats about the report in front. Nothing here is published.")
											   : tabs.Context == core::drawer_context::tour ? tr("Chats about your tour, beside its tab. Nothing in the tour is published until you publish it.")
																							: tr("Comments, Tour and Agent. Local comments and tour preparation are never sent until you choose to."));
		if (!swapped && !reshaped && !reheaded && target == current) {
			return;
		}
		// The first tab's count is the comments': it has none as Chats.
		update_new_comment_group();
		if (authoring && !document) {
			// Author's header is back: its own tab, as it was left.
			show_author_tab(AuthorTabs->currentIndex());
			fit_tray_tabs();
			return;
		}
		present_tray_tab(target);
	}

	void workbench_window::tray_tab_changed(const int aIndex)
	{
		if (DrawerTabsApplying || aIndex < 0) {
			return;
		}
		const auto tab   = drawer_tab_at(aIndex);
		const auto route = core::route_drawer_tab(DrawerTabs, tab, core::drawer_tab_ask::turn);
		if (route.Remember) {
			remember_code_drawer_tab(tab);
		}
		if (!route.Turn) {
			// [[BPR-2653]]. Tour turned to behind Author's own row, which has
			// none: the tray's row keeps it for Review, and Author's page
			// stays in front.
			if (DrawerTabs.Context == core::drawer_context::code) {
				return;
			}
			// Turned to by its place in the row, beside a document that does
			// not hold it: the tab is the code's, and shows when a file's tab
			// is in front again.
			DrawerTabsApplying = true;
			TrayTabs->setCurrentIndex(tray_index_of(core::drawer_tab_in_front(DrawerTabs, CodeDrawerTab)));
			DrawerTabsApplying = false;
			return;
		}
		present_tray_tab(aIndex);
	}

	void workbench_window::present_tray_tab(const int aIndex)
	{
		if (TrayPages == nullptr || aIndex < 0) {
			return;
		}
		// A local draft's Comments are its notes; beside a report the first
		// tab holds the report's chats, whatever the window shows.
		const auto notes = LocalDraftShown && LocalDraft != nullptr && aIndex == tray_comments_tab && DrawerTabs.Context != core::drawer_context::report;
		if (notes) {
			TrayPages->setCurrentWidget(LocalDraft->notes_page());
		} else if (aIndex < TrayPages->count()) {
			TrayPages->setCurrentIndex(aIndex);
		}
		// [[BPR-1684]]. A compact row names the open tab.
		fit_tray_tabs();
		// Beside a report the first tab holds the report's chats: the file
		// comments' tools have nothing there to act on.
		if (CommentsTools != nullptr) {
			CommentsTools->setVisible(aIndex == tray_comments_tab && !notes && ConversationPanel != nullptr && !ConversationPanel->beside_report());
		}
		apply_thread_marks();
		refresh_report_chats();
		refresh_tour_chats();
		if (AiToolsAction != nullptr) {
			const auto blocker = QSignalBlocker{ AiToolsAction };
			AiToolsSelected    = aIndex == tray_findings_tab;
			AiToolsAction->setChecked(AiToolsSelected);
		}
		update_dif_presentation();
		if (AiToolsSelected && showing_ai_tools()) {
			play_dif_cue(DifCues->reveal_findings(DifCueClock->elapsed()));
		}
	}

	void workbench_window::open_drawers_on(const core::review_open_tabs& aTabs)
	{
		// Beside the code the drawer turns to the tab the pull request opens
		// on where it has it (a Tour tab waits for a tour), and to Comments
		// otherwise. Beside a document still in front its one tab stays; the
		// code's context comes back on the pull request's own tab all the
		// same.
		if (DrawerTabs.Context == core::drawer_context::code) {
			request_drawer_tab(DrawerTabs.holds(aTabs.Code) ? aTabs.Code : core::drawer_tab::comments, core::drawer_tab_ask::turn);
		}
		CodeDrawerTab = aTabs.Code;
		if (OverviewPage != nullptr && OverviewPage->status_drawer() != nullptr) {
			OverviewPage->status_drawer()->open_on(aTabs.Overview);
		}
	}

	void workbench_window::remember_code_drawer_tab(const core::drawer_tab aTab)
	{
		if (aTab == core::drawer_tab::comments || aTab == core::drawer_tab::tour || aTab == core::drawer_tab::agent) {
			CodeDrawerTab = aTab;
		}
		// A tab chosen another way (Command-I's Agent) shows in Author's own
		// row too, which is where Author's code context keeps its tab.
		if (AuthorApplying || AuthorTabs == nullptr || current_modality() != review_modality::author) {
			return;
		}
		if (const auto index = author_index_of(aTab); index >= 0 && AuthorTabs->currentIndex() != index) {
			const auto blocker = QSignalBlocker{ AuthorTabs };
			AuthorTabs->setCurrentIndex(index);
		}
	}

	void workbench_window::turn_drawer_to(const core::drawer_tab aTab)
	{
		if (TrayTabs == nullptr) {
			return;
		}
		// Beside the code in Author the drawer wears Author's own row.
		const auto author = AuthorShown && AuthorTabs != nullptr && DrawerTabs.Context == core::drawer_context::code && current_modality() == review_modality::author;
		if (const auto index = author_index_of(aTab); author && index >= 0) {
			if (AuthorTabs->currentIndex() != index) {
				AuthorTabs->setCurrentIndex(index);
			} else {
				show_author_tab(index);
			}
			return;
		}
		if (const auto index = tray_index_of(aTab); index >= 0 && TrayTabs->currentIndex() != index) {
			TrayTabs->setCurrentIndex(index);
		}
	}

	void workbench_window::request_drawer_tab(const core::drawer_tab aTab, const core::drawer_tab_ask aAsk)
	{
		if (TrayTabs == nullptr) {
			return;
		}
		const auto route = core::route_drawer_tab(DrawerTabs, aTab, aAsk);
		if (route.Turn) {
			turn_drawer_to(aTab);
			return;
		}
		if (route.Remember) {
			remember_code_drawer_tab(aTab);
		}
		// The Agent's command says what the drawer shows, which is not the
		// tab just asked for.
		if (AiToolsAction != nullptr) {
			const auto blocker = QSignalBlocker{ AiToolsAction };
			AiToolsAction->setChecked(AiToolsSelected);
		}
		if (route.LeaveDocument) {
			leave_document_for_code(aTab);
		}
	}

	void workbench_window::leave_document_for_code(const core::drawer_tab aTab)
	{
		// In a local draft the tour's tab closes for its code (RFC-BPR-0133,
		// as built); the draft's file tab ([[BPR-2642]]) is then in front.
		if (LocalDraftShown && TourShown) {
			close_local_tour_tab();
			return;
		}
		auto strip   = std::vector<core::drawer_document>{ };
		auto inFront = std::size_t{ 0U };
		if (TabsProjection) {
			strip.reserve(TabsProjection->Tabs.size());
			for (const auto& entry : TabsProjection->Tabs) {
				if (entry.Active) {
					inFront = strip.size();
				}
				strip.push_back(entry.Tour ? core::drawer_document::tour : !entry.Report.empty() ? core::drawer_document::report
																								 : core::drawer_document::file);
			}
		}
		if (const auto place = core::file_tab_to_return_to(strip, inFront); place && DocumentTabDispatch) {
			DocumentTabDispatch(core::activate_tab_intent{ .Tab = TabsProjection->Tabs[*place].Id });
			return;
		}
		// No file's tab to bring in front: say where the tab is.
		const auto name = aTab == core::drawer_tab::agent ? tr("Agent") : aTab == core::drawer_tab::tour ? tr("Tour")
			: aTab == core::drawer_tab::workflow                                                         ? tr("Workflow")
																										 : tr("Comments");
		statusBar()->showMessage(tr("%1 is beside the code. Open a file to see it.").arg(name), 6000);
	}
} // namespace bpr::qt
