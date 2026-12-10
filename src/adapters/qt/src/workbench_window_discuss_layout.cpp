#include "bpr/core/discuss_layout.hpp"
#include "bpr/qt/conversation_cards_view.hpp"
#include "bpr/qt/conversation_finder.hpp"
#include "bpr/qt/discuss_layout_switch.hpp"
#include "bpr/qt/discuss_quick_filters_editor.hpp"
#include "bpr/qt/expansion_buttons.hpp"
#include "bpr/qt/feedback_label_marks.hpp"
#include "bpr/qt/github_conversation_model.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/settings_window.hpp"
#include "bpr/qt/workbench_strip.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QAccessible>
#include <QAccessibleAnnouncementEvent>
#include <QApplication>
#include <QPlainTextEdit>
#include <QPointer>
#include <QScrollArea>
#include <QStackedWidget>
#include <QTextCursor>
#include <QTimer>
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
		static_cast<void>(aLayout);
		// One bar, one switch, whichever layout shows.
		return DiscussLayoutSwitch;
	}

	auto workbench_window::discuss_bar() const -> QWidget*
	{
		return ConversationPanel != nullptr ? ConversationPanel->discuss_controls() : nullptr;
	}

	auto workbench_window::discuss_expansion_buttons() const noexcept -> expansion_buttons*
	{
		return DiscussExpansion;
	}

	auto workbench_window::discuss_find_action() const noexcept -> QAction*
	{
		return DiscussFindAction;
	}

	void workbench_window::place_discuss_bar()
	{
		// Owner amendment, 2026-12-09. The one bar goes with the layout
		// shown: at Tree's top while Tree shows, at the top of Cards'
		// threads otherwise. It is the same widget, so nothing on it moves or
		// changes when ⌘J switches.
		if (ConversationPanel == nullptr || Finder == nullptr) {
			return;
		}
		auto* const bar = ConversationPanel->discuss_controls();
		if (discuss_list_shown()) {
			Finder->host_bar(bar);
			bar->setVisible(true);
		} else if (bar->parentWidget() == Finder) {
			Finder->host_bar(nullptr);
			Finder->bar()->hide();
			ConversationPanel->restore_discuss_bar();
		}
	}

	void workbench_window::sync_discuss_filters()
	{
		if (ConversationPanel == nullptr || Finder == nullptr || SyncingDiscussFilters) {
			return;
		}
		SyncingDiscussFilters = true;
		// RFC-BPR-0146 ([[BPR-2578]]). Tree is rebuilt while Cards shows too:
		// Cards lists what Tree's rule leaves, my notes among it.
		Finder->refresh();
		// The bar's own toggles are Cards' (Only new, Hide resolved, Hide
		// bots, Only this file, Threads you're in, Replies to you, a count's
		// listing); Tree lists what they leave.
		auto wanted         = Finder->filters();
		wanted.OnlyNew      = ConversationPanel->filter_unread_button()->isChecked();
		wanted.HideResolved = ConversationPanel->filter_unresolved_button()->isChecked();
		wanted.HideBots     = ConversationPanel->fold_bots_button()->isChecked();
		wanted.File         = ConversationPanel->discuss_file_path();
		wanted.Within       = ConversationPanel->discuss_within();
		if (!(wanted == Finder->filters())) {
			Finder->set_filters(std::move(wanted));
		}
		// Find, Label and Show are Tree's; Cards lists what they leave.
		ConversationPanel->set_found(Finder->found_threads());
		// RFC-BPR-0146 ([[BPR-2578]]). My drafts and Local comments Tree
		// lists are Cards' notes, by the same rule.
		ConversationPanel->cards()->set_discuss_notes(Finder->listed_notes());
		const auto& filters = Finder->filters();
		ConversationPanel->present_discuss_extras(github_conversation_panel::discuss_extras{
			.Label     = filters.Label.has_value(),
			.LabelText = filters.Label.has_value() ? feedback_label_text(*filters.Label) : QString{ },
			.Show      = filters.State != finder_state::all,
			.ShowText  = finder_state_text(filters.State),
			.Finding   = !filters.Search.trimmed().isEmpty(),
		});
		SyncingDiscussFilters = false;
	}

	void workbench_window::edit_quick_filters()
	{
		open_settings(settings_page::comments);
		if (QuickFiltersEditor == nullptr) {
			return;
		}
		QuickFiltersEditor->setFocus(Qt::OtherFocusReason);
		// Shown once Settings has laid its page out.
		QTimer::singleShot(0, QuickFiltersEditor, [editor = QPointer{ QuickFiltersEditor }] {
			for (auto* parent = editor != nullptr ? editor->parentWidget() : nullptr; parent != nullptr; parent = parent->parentWidget()) {
				if (auto* const scroll = qobject_cast<QScrollArea*>(parent); scroll != nullptr) {
					scroll->ensureWidgetVisible(editor, 24, 24);
					break;
				}
			}
		});
	}

	void workbench_window::step_discuss_file(const bool aForward)
	{
		if (ConversationPanel == nullptr || Finder == nullptr) {
			return;
		}
		auto moved = false;
		if (DiscussShowing == core::discuss_layout::list) {
			const auto files   = Finder->listed_files();
			const auto current = Finder->current_file();
			const auto found   = current.has_value() ? std::ranges::find(files, *current) : files.end();
			const auto at      = found == files.end() ? std::nullopt : std::optional{ static_cast<std::size_t>(found - files.begin()) };
			const auto next    = core::step_discuss_file(files.size(), at, aForward);
			moved              = next.has_value() && next != at && Finder->show_file(files[*next]);
		} else {
			moved = ConversationPanel->step_discuss_file(aForward);
		}
		if (!moved) {
			QApplication::beep();
		}
		update_strip_positions();
	}

	void workbench_window::update_discuss_expansion()
	{
		if (Finder == nullptr || DiscussExpansion == nullptr || ConversationPanel == nullptr) {
			return;
		}
		// Each is enabled when it would change something in the layout shown.
		const auto offer = DiscussShowing == core::discuss_layout::list ? Finder->expansion_offer() : ConversationPanel->cards()->expansion_offer();
		DiscussExpansion->set_offer(offer.CollapseAll, offer.ExpandAll);
	}

	auto workbench_window::discuss_file_position() const -> std::pair<std::optional<std::size_t>, std::size_t>
	{
		if (ConversationPanel == nullptr || Finder == nullptr) {
			return { std::nullopt, 0U };
		}
		if (DiscussShowing == core::discuss_layout::list) {
			const auto files   = Finder->listed_files();
			const auto current = Finder->current_file();
			const auto found   = current.has_value() ? std::ranges::find(files, *current) : files.end();
			return { found == files.end() ? std::nullopt : std::optional{ static_cast<std::size_t>(found - files.begin()) }, files.size() };
		}
		return { ConversationPanel->discuss_file_at(), ConversationPanel->discuss_files().size() };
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
		update_discuss_expansion();
		update_action_state();
		update_strip_positions();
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
