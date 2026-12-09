#include "bpr/core/discuss_layout.hpp"
#include "bpr/qt/conversation_cards_view.hpp"
#include "bpr/qt/conversation_finder.hpp"
#include "bpr/qt/discuss_layout_switch.hpp"
#include "bpr/qt/github_conversation_model.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/workbench_strip.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QAccessible>
#include <QAccessibleAnnouncementEvent>
#include <QApplication>
#include <QPlainTextEdit>
#include <QStackedWidget>
#include <QTextCursor>
#include <QWidget>

#include <algorithm>
#include <optional>
#include <string>
#include <utility>

/// \file
/// \brief RFC-BPR-0146 ([[BPR-2576]]). Discuss's two layouts, List and Cards:
/// the core decides what Command-3, Command-J (the switch while Discuss
/// shows), the Tree | Cards switch and an entry do
/// (`core::decide_discuss_layout`); the window shows it and keeps the
/// selection. An open post's Reply and Quote in Tree are written in Cards.
namespace bpr::qt {
	auto workbench_window::discuss_layout_shown() const noexcept -> core::discuss_layout
	{
		return DiscussShowing;
	}

	auto workbench_window::discuss_list_shown() const -> bool
	{
		return CentreStack != nullptr && ThreadsPage != nullptr && CentreStack->currentWidget() == ThreadsPage;
	}

	auto workbench_window::discuss_surface_shown() const -> bool
	{
		return CentreStack != nullptr && CompositionPage == nullptr && !showing_home()
			&& (CentreStack->currentWidget() == DiscussPage || (ThreadsPage != nullptr && CentreStack->currentWidget() == ThreadsPage));
	}

	auto workbench_window::discuss_layout_switch_in(const core::discuss_layout aLayout) const noexcept -> discuss_layout_switch*
	{
		return aLayout == core::discuss_layout::list ? ListLayoutSwitch : CardsLayoutSwitch;
	}

	auto workbench_window::discuss_layout_facts() const -> core::discuss_layout_facts
	{
		return core::discuss_layout_facts{
			.Shown      = discuss_surface_shown(),
			.Showing    = DiscussShowing,
			.Remembered = ViewFilters.Discuss.Layout,
			.Finding    = Finding,
		};
	}

	void workbench_window::remember_discuss_layout(const core::discuss_layout aLayout)
	{
		auto step   = core::choose_discuss_layout(ViewFilters, aLayout);
		ViewFilters = step.State;
		if (step.Remember && ViewFilterRemember) {
			ViewFilterRemember(*step.Remember);
		}
	}

	void workbench_window::choose_discuss()
	{
		const auto facts = discuss_layout_facts();
		const auto step  = core::decide_discuss_layout(facts, core::discuss_gesture::choose);
		if (!step.Enter) {
			// Command-3 while Discuss shows opens nothing new; Command-J is
			// the switch (owner amendment, 2026-12-08).
			show_discuss_layout(step.Layout);
			return;
		}
		EnteringLayout = step.Layout;
		choose_modality(review_modality::discuss, core::workbench_modality_entry::choose);
	}

	void workbench_window::switch_discuss_layout(const core::discuss_layout aLayout)
	{
		if (!HasGithubPullRequest) {
			return;
		}
		const auto facts = discuss_layout_facts();
		const auto step  = core::decide_discuss_layout(facts, aLayout == core::discuss_layout::list ? core::discuss_gesture::switch_to_list : core::discuss_gesture::switch_to_cards);
		if (step.Remember) {
			remember_discuss_layout(step.Layout);
		}
		Finding = step.Finding;
		if (facts.Shown) {
			show_discuss_layout(step.Layout);
			return;
		}
		if (step.Enter) {
			choose_home(false);
			EnteringLayout = step.Layout;
			choose_modality(review_modality::discuss, core::workbench_modality_entry::choose);
		}
	}

	void workbench_window::show_discuss_layout(const core::discuss_layout aLayout)
	{
		if (ConversationPanel == nullptr || ConversationPanel->cards() == nullptr || Finder == nullptr) {
			return;
		}
		if (DiscussShowing == aLayout) {
			apply_modality_surface();
			return;
		}
		auto* const cards = ConversationPanel->cards();
		// The selection both layouts share: List's cursor row and post, or
		// the card open in Cards.
		auto thread = std::string{ };
		auto post   = std::string{ };
		if (DiscussShowing == core::discuss_layout::list) {
			const auto key = Finder->cursor_key();
			if (key.starts_with("row:")) {
				const auto slash = key.rfind('/');
				thread           = key.substr(4U, slash == std::string::npos ? std::string::npos : slash - 4U);
				post             = Finder->cursor_post();
				if (post.empty() && slash != std::string::npos) {
					post = key.substr(slash + 1U);
				}
			}
		}
		DiscussShowing  = aLayout;
		ListFocusSearch = false;
		apply_modality_surface();
		if (aLayout == core::discuss_layout::cards) {
			// Tree's cursor is Cards' open card, at the cursor's post.
			if (!thread.empty() && cards->open_thread_id() != thread) {
				cards->reveal_folded(thread);
				cards->open_thread_at(thread, post.empty() ? thread : post);
				if (const auto index = ConversationPanel->model()->index_for_id(post.empty() ? thread : post); index.isValid()) {
					ConversationPanel->choose(index);
				}
			}
			if (!cards->open_thread_id().empty()) {
				cards->reveal_open_card();
			}
			cards->setFocus(Qt::OtherFocusReason);
		}
		QAccessibleAnnouncementEvent event{ this, aLayout == core::discuss_layout::list ? tr("Discuss shows the Tree.") : tr("Discuss shows the Cards.") };
		event.setPoliteness(QAccessible::AnnouncementPoliteness::Polite);
		QAccessible::updateAccessibility(&event);
	}

	void workbench_window::enter_discuss_list(const core::discuss_gesture aGesture)
	{
		if (Modality == nullptr || Finder == nullptr) {
			return;
		}
		const auto facts = discuss_layout_facts();
		const auto step  = core::decide_discuss_layout(facts, aGesture);
		if (step.Return) {
			leave_threads();
			return;
		}
		if (step.Finding && !Finding) {
			// [[BPR-1293]]. The look goes back where it began.
			ThreadsReturn       = showing_home() ? std::nullopt : std::optional{ Modality->current() };
			ThreadsReturnLayout = DiscussShowing;
			ThreadsReturnFocus  = Finder->isAncestorOf(QApplication::focusWidget()) ? nullptr : QApplication::focusWidget();
		}
		choose_home(false);
		if (facts.Shown && facts.Showing == core::discuss_layout::list) {
			Finding = step.Finding;
			if (step.FocusSearch) {
				Finder->enter();
			}
			return;
		}
		ListFocusSearch = true;
		EnteringLayout  = core::discuss_layout::list;
		choose_modality(review_modality::discuss);
		Finding = step.Finding;
	}

	void workbench_window::toggle_threads()
	{
		if (Modality == nullptr || !HasGithubPullRequest) {
			return;
		}
		const auto facts = discuss_layout_facts();
		if (facts.Shown) {
			// In Discuss, Command-J is the switch: the other layout,
			// remembered, keeping the selection and the keyboard in the list.
			const auto step = core::decide_discuss_layout(facts, core::discuss_gesture::find);
			if (step.Remember) {
				remember_discuss_layout(step.Layout);
			}
			Finding = step.Finding;
			if (!Finding) {
				ThreadsReturn.reset();
			}
			show_discuss_layout(step.Layout);
			return;
		}
		enter_discuss_list(core::discuss_gesture::find);
	}

	void workbench_window::leave_threads()
	{
		if (Modality == nullptr || !discuss_list_shown()) {
			return;
		}
		const auto step = core::decide_discuss_layout(discuss_layout_facts(), core::discuss_gesture::leave);
		if (!step.Return) {
			return;
		}
		const auto back   = ThreadsReturn.value_or(review_modality::review);
		const auto layout = ThreadsReturnLayout;
		const auto focus  = ThreadsReturnFocus;
		Finding           = false;
		ThreadsReturn.reset();
		if (back == review_modality::discuss) {
			show_discuss_layout(layout);
		} else {
			choose_modality(back);
		}
		if (focus && focus->isVisible()) {
			focus->setFocus(Qt::OtherFocusReason);
		}
	}

	void workbench_window::act_on_tree_post(const finder_location& aLocation, const finder_post_action aAction)
	{
		if (ConversationPanel == nullptr || ConversationPanel->cards() == nullptr || Finder == nullptr) {
			return;
		}
		auto* const cards = ConversationPanel->cards();
		if (aAction == finder_post_action::resolve) {
			// As the card's own Resolve: what the window knows travels with
			// the gesture, and the composition decides.
			if (!ThreadResolutionDispatch) {
				return;
			}
			auto resolved = false;
			if (const auto index = ConversationPanel->model()->index_for_id(aLocation.Thread); index.isValid()) {
				resolved = index.data(github_conversation_model::resolved_role).toBool();
			}
			ThreadResolutionDispatch(thread_resolution_gesture{
				.Identity   = aLocation.Thread,
				.Resolve    = !resolved,
				.Resolved   = resolved,
				.Capability = !resolved ? Capabilities.ResolveThread : Capabilities.UnresolveThread,
			});
			return;
		}
		if (aAction != finder_post_action::reply && aAction != finder_post_action::quote) {
			return;
		}
		// A reply is written in Cards, at the foot of its thread, through the
		// one Reply path; Quote starts it with the post's words quoted. The
		// layout shown changes for the writing; the remembered one does not.
		auto quoted = QString{ };
		if (aAction == finder_post_action::quote) {
			const auto& nodes = cards->retained();
			if (const auto found = std::ranges::find(nodes, aLocation.Post, &application::github_conversation_projection::Id); found != nodes.end()) {
				const auto& body = found->ReviewerProse.has_value() ? *found->ReviewerProse : found->Body;
				for (const auto& line : QString::fromStdString(body).split(QLatin1Char{ '\n' })) {
					quoted += QStringLiteral("> ") + line + QLatin1Char{ '\n' };
				}
				quoted += QLatin1Char{ '\n' };
			}
		}
		cards->open_thread_at(aLocation.Thread, aLocation.Post);
		show_discuss_layout(core::discuss_layout::cards);
		if (!dispatch_conversation_reply(core::conversation_reply_action::open, aLocation.Thread)) {
			reply_to_thread(aLocation.Thread, true);
		}
		if (auto* const editor = cards->reply_editor(); editor != nullptr && !quoted.isEmpty()) {
			editor->setPlainText(quoted);
			editor->moveCursor(QTextCursor::End);
			editor->setFocus(Qt::OtherFocusReason);
		}
	}
} // namespace bpr::qt
