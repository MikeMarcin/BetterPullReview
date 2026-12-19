#include "bpr/core/overview_tour.hpp"
#include "bpr/core/pull_request_suggestion.hpp"
#include "bpr/core/review_comment_range.hpp"
#include "bpr/core/review_publication_policy.hpp"
#include "bpr/core/suggestion_draft.hpp"
#include "bpr/core/thread_reply.hpp"
#include "bpr/core/tour_authoring.hpp"
#include "bpr/core/workbench_interaction.hpp"
#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/agent_footer.hpp"
#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/agent_setup_view.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/change_session_chat.hpp"
#include "bpr/qt/commit_filter_view.hpp"
#include "bpr/qt/compose_review_sheet.hpp"
#include "bpr/qt/destructive_question.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/drawer_parts.hpp"
#include "bpr/qt/editor_find.hpp"
#include "bpr/qt/epoch_comparison_control.hpp"
#include "bpr/qt/github_conversation_model.hpp"
#include "bpr/qt/item_side_chat.hpp"
#include "bpr/qt/keyboard_shortcuts.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/overview_status_drawer.hpp"
#include "bpr/qt/private_review_panel.hpp"
#include "bpr/qt/quiet_push_button.hpp"
#include "bpr/qt/report_chats_drawer.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/side_chat_panel.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "conversation_glyphs.hpp"
#include "drawer_tab_bar.hpp"
#include "report_page_find.hpp"
#include "workbench_window_support.hpp"

#include <QAbstractButton>
#include <QAbstractItemView>
#include <QAbstractListModel>
#include <QAccessible>
#include <QAccessibleAnnouncementEvent>
#include <QAction>
#include <QAnyStringView>
#include <QBoxLayout>
#include <QByteArrayView>
#include <QChar>
#include <QClipboard>
#include <QFlags>
#include <QGridLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeySequence>
#include <QLabel>
#include <QLatin1Char>
#include <QLayout>
#include <QList>
#include <QListSpecialMethods>
#include <QMainWindow>
#include <QMargins>
#include <QMenu>
#include <QMessageBox>
#include <QMetaObject>
#include <QModelIndex>
#include <QObject>
#include <QPlainTextEdit>
#include <QPoint>
#include <QPushButton>
#include <QRect>
#include <QScrollArea>
#include <QScrollBar>
#include <QShortcut>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStatusBar>
#include <QString>
#include <QTabBar>
#include <QTextCursor>
#include <QTextDocument>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QTreeView>
#include <QVBoxLayout>
#include <QVariant>
#include <QWheelEvent>
#include <QWidget>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace bpr::qt {
	void workbench_window::present_finder_draft()
	{
		// [[BPR-1293]]. My draft is a row of Threads.
		if (Finder != nullptr) {
			auto draft = std::optional<finder_draft>{ };
			if (const auto& shown = ReviewEditor != nullptr ? ReviewEditor->shown_draft() : std::optional<core::review_comment_draft>{ };
				shown.has_value() && !shown->ReplyToThread.has_value() && !shown->shared() && !shown->Body.empty() && ComparisonSurface != nullptr
				&& ComparisonSurface->current_result() != nullptr && ComparisonSurface->current_context().has_value()
				&& ComparisonSurface->current_result()->Alignment.Digest == shown->Anchor.Comparison) {
				draft = finder_draft{
					.File = ComparisonSurface->current_context()->Key.File,
					.Line = shown->Anchor.Line + 1U,
					.Body = QString::fromStdString(shown->Body),
					// [[BPR-2092]]: its saved row stands for it, so it is not
					// listed twice (seen by RFC-BPR-0127's [[BPR-2159]] course).
					.Id = shown->Id.value(),
				};
			}
			Finder->set_draft(std::move(draft));
		}
	}

	void workbench_window::refresh_cards()
	{
		update_older_pair_notice();
		if (ConversationPanel == nullptr || ConversationPanel->cards() == nullptr) {
			return;
		}
		auto* const cards = ConversationPanel->cards();
		cards->set_draft(
			ReviewEditor != nullptr ? ReviewEditor->shown_draft() : std::nullopt,
			ComparisonSurface != nullptr && ComparisonSurface->current_result() != nullptr
				? std::optional{ ComparisonSurface->current_result()->Alignment.Digest }
				: std::nullopt);
		cards->refresh_geometry();
		apply_thread_marks();
		present_finder_draft();
		resume_conversation_pick();
		resume_pending_comment_pick();
		resume_private_note_open();
	}

	void workbench_window::present_saved_drafts(std::vector<core::review_comment_draft> aDrafts)
	{
		present_saved_drafts(std::move(aDrafts), { });
	}

	void workbench_window::present_saved_drafts(std::vector<core::review_comment_draft> aDrafts, std::vector<core::reply_draft_decision> aReplies)
	{
		// [[BPR-1345]]. The review in progress is what the saved drafts say:
		// each pending in it, or held while it is submitted.
		const auto pending    = static_cast<std::size_t>(std::ranges::count_if(aDrafts, [](const core::review_comment_draft& aDraft) { return core::pending_in_review(aDraft); }));
		const auto held       = static_cast<std::size_t>(std::ranges::count_if(aDrafts, [](const core::review_comment_draft& aDraft) { return core::held_by_review(aDraft); }));
		const auto changed    = pending != PendingReviewComments || held != HeldReviewComments;
		PendingReviewComments = pending;
		HeldReviewComments    = held;
		update_review_chip();
		if (ConversationPanel == nullptr || ConversationPanel->cards() == nullptr) {
			return;
		}
		settle_carried_suggestion(aDrafts);
		ConversationPanel->cards()->set_saved_drafts(std::move(aDrafts), std::move(aReplies));
		apply_thread_marks();
		if (changed && ConversationPanel->cards()->writing_draft()) {
			present_inline_draft();
		}
	}

	void workbench_window::present_filtered_comment(const bool aFiltered, std::optional<filtered_comment_presentation> aPlacement)
	{
		FilteredComments  = aFiltered;
		FilteredPlacement = aFiltered ? std::move(aPlacement) : std::nullopt;
		present_filtered_notice();
		update_comment_target();
		present_inline_draft();
	}

	auto workbench_window::filtered_comment_notice() const -> std::pair<QString, bool>
	{
		using placement = core::filtered_comment_placement;
		using refusal   = core::filtered_comment_refusal;
		if (ComparisonSurface == nullptr) {
			return { };
		}
		const auto selection = ComparisonSurface->selection();
		if (!selection.has_value() || comment_reply_thread().has_value()) {
			return { };
		}
		// [[BPR-1735]]. On the Whole PR diff only a placement off the line
		// itself is said; with none, Publish is as it always was.
		if (!FilteredComments) {
			if (!WholeDiffPlacement || WholeDiffPlacement->Selection != selection->PreferredLine) {
				return { };
			}
		} else if (!FilteredPlacement || FilteredPlacement->Selection != selection->PreferredLine) {
			return { tr("Working out where GitHub puts a comment on this line…"), true };
		}
		const auto& shown  = FilteredComments ? *FilteredPlacement : *WholeDiffPlacement;
		const auto& target = shown.Target;
		const auto  line   = static_cast<qulonglong>(target.Line) + 1U;
		// The owner, 2026-12-01. GitHub takes no comment on this line: the
		// warning says why and offers what to do, and nothing is sent to
		// the file until the reviewer chooses Post on the file. Publish
		// waits for that choice, so no gesture moves the comment silently.
		if (shown.Unattachable.has_value()) {
			const auto& draft     = ReviewEditor != nullptr ? ReviewEditor->shown_draft() : std::nullopt;
			const auto  consented = draft.has_value() && FilePostConsent == std::optional{ draft->Id };
			const auto  suggestion
				= draft.has_value() && core::classify_review_body(ReviewEditor->body_editor()->toPlainText().toStdString()) == core::review_body_compatibility::requires_line_subject;
			return { unattachable_notice_of(*shown.Unattachable, agent_name_now(), shown.Commit, false, shown.Learned == std::optional{ core::off_hunk_creation_capability::unknown }, false, suggestion)
						 .Reason,
					 !consented };
		}
		switch (target.Placement) {
		case placement::head:
			if (target.Line == selection->PreferredLine.Line) {
				return { };
			}
			return { target.Side == core::diff_side::left ? tr("Goes on base line %1, where GitHub counts this line in the merge base.").arg(line)
														  : tr("Goes on the head at line %1, where this line is now.").arg(line),
					 false };
		case placement::earlier_commit:
			return { tr("Goes on commit %1, where this line was written. A later commit changed it, so GitHub shows this comment as outdated: in the conversation, not in Files changed.")
						 .arg(shown.Commit),
					 false };
		case placement::file_comment: {
			// [[BPR-1736]]. On the Whole PR diff, what was learned: GitHub
			// refused such a comment here, or nothing is known yet and Publish
			// asks GitHub once. Never what the server's version supports.
			if (shown.Learned == core::off_hunk_creation_capability::unsupported) {
				return { tr("GitHub can't place a comment on this line. It will be posted as a file comment that links to the line."), false };
			}
			if (shown.Learned == core::off_hunk_creation_capability::unknown) {
				return { tr("GitHub may not place a comment on this line. If it refuses, the comment is posted as a file comment that links to the line."), false };
			}
			// [[BPR-1732]]. The reviewer converted it: no reason to give.
			if (target.Refusal == refusal::file_subject) {
				// [[BPR-2457]]. In a review it is posted with the review.
				const auto& draft = ReviewEditor != nullptr ? ReviewEditor->shown_draft() : std::nullopt;
				if (draft.has_value() && draft->FileSubject && draft->InReview.has_value()) {
					return { tr("This is a file comment in your review. Submitting the review posts it on the file, linking to line %1 of commit %2.").arg(line).arg(shown.Commit), false };
				}
				return { tr("This is a file comment now. Publish adds it on the file, linking to line %1 of commit %2.").arg(line).arg(shown.Commit), false };
			}
			// [[BPR-1706]]. Why GitHub takes no line comment here, then what
			// Publish does instead.
			const auto why = target.Refusal == refusal::base_line_changed ? tr("This line changed after the merge base, where GitHub counts base lines, so GitHub can't attach a comment to it.")
				: target.Refusal == refusal::not_on_commit
				? tr("A later commit changed this line, and GitHub shows no change of commit %1 near it, so GitHub can't attach a comment to it.").arg(shown.Commit)
				: tr("GitHub shows no change near this line at the head, so GitHub can't attach a comment to it.");
			return { tr("%1 Publish adds a comment on the file instead, linking to line %2 of commit %3.").arg(why).arg(line).arg(shown.Commit), false };
		}
		case placement::refused:
			break;
		}
		switch (target.Refusal) {
		case refusal::lines_pending:
			return { tr("Working out where GitHub puts a comment on this line…"), true };
		case refusal::range:
			return { tr("A range can be commented on only where this diff's side is the pull request's own. Comment on one line."), true };
		case refusal::not_on_commit:
			return { tr("A later commit changed this line, and GitHub shows no change of commit %1 near it, so no comment can go there. Comment on it in the whole pull request instead.")
						 .arg(shown.Commit),
					 true };
		case refusal::base_line_changed:
			return { tr("This line changed after the merge base, where GitHub counts base lines. Comment on a right-side line instead."), true };
		case refusal::outside_github_diff:
			return { tr("This line is unchanged at the head, where GitHub shows no change near it, so no line comment can go there. Comment on a changed line instead."), true };
		case refusal::range_outside_github_diff:
			// [[BPR-1735]]. A range has no file comment: one line's link would
			// say less than the reviewer selected.
			return { tr("GitHub shows no change near some of these lines, so it can't attach a comment to them, and a comment on several lines can't go on the file. Comment on one line."), true };
		case refusal::outside_pull_request:
			return { tr("This diff's commits are not the pull request's own, so nothing can be published on it."), true };
		case refusal::file_subject:
		case refusal::server_refused_line:
		case refusal::patch_unavailable:
		case refusal::lines_unavailable:
		case refusal::none:
			break;
		}
		return { tr("Where this line is at the head could not be read. Comment on it in the whole pull request instead."), true };
	}

	auto workbench_window::filtered_comment_placement() const noexcept -> const std::optional<filtered_comment_presentation>&
	{
		return FilteredComments ? FilteredPlacement : WholeDiffPlacement;
	}

	void workbench_window::present_whole_diff_comment(std::optional<filtered_comment_presentation> aPlacement)
	{
		if (WholeDiffPlacement == aPlacement) {
			return;
		}
		WholeDiffPlacement = std::move(aPlacement);
		present_filtered_notice();
		update_comment_target();
		present_inline_draft();
		publish_pending_file_comment();
	}

	void workbench_window::present_unplaceable_review_comments(std::map<core::review_draft_id, unplaceable_review_comment> aHeld)
	{
		if (UnplaceableComments == aHeld) {
			return;
		}
		UnplaceableComments = std::move(aHeld);
		present_held_suggestions();
		present_inline_draft();
	}

	auto workbench_window::unplaceable_review_comments() const noexcept -> const std::map<core::review_draft_id, unplaceable_review_comment>&
	{
		return UnplaceableComments;
	}

	auto workbench_window::unplaceable_hold(const unplaceable_review_comment& aComment) const -> std::pair<QString, QString>
	{
		// [[BPR-1735]]. Why GitHub refuses it in a review, and what to do: a
		// line is published on its own as a file comment; a range, which has
		// no file comment, is deleted or rewritten on one line.
		const auto line = static_cast<qulonglong>(aComment.Target.Placement == core::filtered_comment_placement::file_comment ? aComment.Target.Line : 0U) + 1U;
		if (aComment.Target.Placement == core::filtered_comment_placement::file_comment) {
			return { tr("GitHub shows no change near line %1, so it can't place this comment in a review.").arg(line), tr("Publish as file comment") };
		}
		return { tr("GitHub shows no change near some of these lines, so it can't place this comment in a review, and a comment on several lines can't go on the file. Delete it, or write it on one line."),
				 QString{ } };
	}

	auto workbench_window::agent_name_now() const -> QString
	{
		return AgentTab != nullptr ? AgentTab->agent_display_name() : QString{ };
	}

	auto workbench_window::shown_unattachable() const -> std::optional<core::unattachable_comment_decision>
	{
		const auto& draft = ReviewEditor != nullptr ? ReviewEditor->shown_draft() : std::nullopt;
		if (!draft.has_value() || draft->ReplyToThread.has_value() || draft->State != core::review_draft_state::drafting) {
			return std::nullopt;
		}
		// [[BPR-2457]]. A file comment says nothing of its line; it is held
		// only where GitHub refused a file comment in a review.
		if (draft->FileSubject) {
			const auto found = UnplaceableComments.find(draft->Id);
			return found != UnplaceableComments.end() ? found->second.Decision : std::nullopt;
		}
		// The line's own placement first: it is the one Publish follows.
		if (const auto& placed = filtered_comment_placement(); placed.has_value() && placed->Selection == draft->Anchor && placed->Unattachable.has_value()) {
			return placed->Unattachable;
		}
		// Else the review's hold on it, decided from GitHub's diff.
		if (const auto found = UnplaceableComments.find(draft->Id); found != UnplaceableComments.end() && found->second.Decision.has_value()) {
			return found->second.Decision;
		}
		return std::nullopt;
	}

	auto workbench_window::unattachable_notice(const core::review_draft_id aDraft) const -> unattachable_notice_presentation
	{
		auto        decision   = std::optional<core::unattachable_comment_decision>{ };
		auto        commit     = QString{ };
		auto        asks       = false;
		auto        suggestion = false;
		const auto& draft      = ReviewEditor != nullptr ? ReviewEditor->shown_draft() : std::nullopt;
		if (draft.has_value() && draft->Id == aDraft) {
			decision   = shown_unattachable();
			suggestion = core::classify_review_body(ReviewEditor->body_editor()->toPlainText().toStdString()) == core::review_body_compatibility::requires_line_subject;
			if (const auto& placed = filtered_comment_placement(); placed.has_value() && placed->Selection == draft->Anchor && placed->Unattachable.has_value()) {
				commit = placed->Commit;
				asks   = placed->Learned == std::optional{ core::off_hunk_creation_capability::unknown };
			}
		}
		if (!decision.has_value()) {
			if (const auto found = UnplaceableComments.find(aDraft); found != UnplaceableComments.end() && found->second.Decision.has_value()) {
				decision   = found->second.Decision;
				commit     = found->second.Commit;
				suggestion = found->second.Suggestion;
			}
		}
		if (!decision.has_value()) {
			return { };
		}
		const auto outcome = PlacementOutcomes.find(aDraft);
		const auto running = outcome != PlacementOutcomes.end() && outcome->second.first;
		auto       shown   = unattachable_notice_of(*decision, agent_name_now(), commit, running, asks, PostOnFileJoinsReview, suggestion);
		if (outcome != PlacementOutcomes.end() && !outcome->second.second.isEmpty()) {
			shown.Outcome = outcome->second.second;
		}
		return shown;
	}

	void workbench_window::set_unattachable_dispatch(std::function<void(core::review_draft_id, core::unattachable_action, const core::unattachable_comment_decision&)> aDispatch)
	{
		UnattachableDispatch = std::move(aDispatch);
	}

	void workbench_window::set_post_on_file_joins_review(const bool aJoins)
	{
		if (PostOnFileJoinsReview == aJoins) {
			return;
		}
		PostOnFileJoinsReview = aJoins;
		present_held_suggestions();
		present_inline_draft();
	}

	void workbench_window::present_placement_outcome(const core::review_draft_id aDraft, const bool aRunning, const QString& aOutcome)
	{
		if (!aRunning && aOutcome.isEmpty()) {
			PlacementOutcomes.erase(aDraft);
		} else {
			PlacementOutcomes.insert_or_assign(aDraft, std::pair{ aRunning, aOutcome });
		}
		present_held_suggestions();
		present_inline_draft();
	}

	void workbench_window::act_on_unattachable(const core::unattachable_action aAction)
	{
		const auto& draft = ReviewEditor != nullptr ? ReviewEditor->shown_draft() : std::nullopt;
		const auto  shown = shown_unattachable();
		if (!draft.has_value() || !shown.has_value() || !shown->offers(aAction)) {
			return;
		}
		// [[BPR-2457]]. With a review in progress the host adds it to the
		// review as a file comment; nothing is posted now.
		if (aAction == core::unattachable_action::post_as_file_comment && PostOnFileJoinsReview) {
			if (UnattachableDispatch) {
				UnattachableDispatch(draft->Id, aAction, *shown);
			}
			return;
		}
		if (aAction == core::unattachable_action::post_as_file_comment) {
			const auto* const comparison = ComparisonSurface != nullptr ? ComparisonSurface->current_result().get() : nullptr;
			if (comparison && comparison->Alignment.Key.EarlierUnavailable) {
				// Later-only drafts can go on the file only after this explicit
				// gesture changes their subject. Publish uses the accepted edit.
				const auto id   = draft->Id;
				const auto body = core::suggestion_as_code_block(ReviewEditor->body_editor()->toPlainText().toStdString(), active_document_path().toStdString());
				if (ReviewEditor->convert_to_file_comment(QString::fromStdString(body))) {
					publish_when_ready(id);
				}
				return;
			}
			// Chosen: the drawer's own Publish posts it on the file, linking
			// to its line, exactly as the warning said.
			FilePostConsent = draft->Id;
			present_filtered_notice();
			// [[BPR-2323]]. A suggested change goes as code: Publish waits for
			// that edit to be kept, then posts it.
			if (make_shown_suggestion_code()) {
				publish_when_ready(draft->Id);
				return;
			}
			if (ReviewEditor->publish_action()->isEnabled()) {
				ReviewEditor->publish_action()->trigger();
			}
			return;
		}
		PlacementOutcomes.erase(draft->Id);
		if (UnattachableDispatch) {
			UnattachableDispatch(draft->Id, aAction, *shown);
		}
	}

	void workbench_window::resume_pending_unattachable()
	{
		if (!PendingUnattachable.has_value() || ReviewEditor == nullptr) {
			return;
		}
		const auto& draft = ReviewEditor->shown_draft();
		if (!draft.has_value() || draft->Id != PendingUnattachable->first) {
			return;
		}
		if (!shown_unattachable().has_value()) {
			return;
		}
		const auto action = PendingUnattachable->second;
		PendingUnattachable.reset();
		// Posted later, from the comment's own line; the rest act now.
		QTimer::singleShot(0, this, [this, action] { act_on_unattachable(action); });
	}

	void workbench_window::publish_pending_file_comment()
	{
		// [[BPR-1735]]. Finish your review's Publish as file comment, once the
		// comment shows at its line and the core has placed it on the file:
		// the drawer's own Publish, which takes it out of the review.
		if (!PendingFilePublish.has_value() || ReviewEditor == nullptr) {
			return;
		}
		const auto& draft = ReviewEditor->shown_draft();
		if (!draft.has_value() || draft->Id != *PendingFilePublish) {
			return;
		}
		if (!UnplaceableComments.contains(draft->Id)) {
			PendingFilePublish.reset();
			return;
		}
		// Chosen on Finish your review: Publish posts it on the file.
		if (FilePostConsent != std::optional{ draft->Id }) {
			FilePostConsent = draft->Id;
			present_filtered_notice();
		}
		if (!WholeDiffPlacement.has_value() || WholeDiffPlacement->Selection != draft->Anchor || WholeDiffPlacement->Target.Placement != core::filtered_comment_placement::file_comment) {
			return;
		}
		if (make_shown_suggestion_code()) {
			PendingFilePublish.reset();
			publish_when_ready(draft->Id);
			return;
		}
		if (!ReviewEditor->publish_action()->isEnabled()) {
			return;
		}
		PendingFilePublish.reset();
		ReviewEditor->publish_action()->trigger();
	}

	auto workbench_window::make_shown_suggestion_code() -> bool
	{
		auto* const field = ReviewEditor != nullptr ? ReviewEditor->body_editor() : nullptr;
		if (field == nullptr || field->isReadOnly()) {
			return false;
		}
		const auto body = field->toPlainText().toStdString();
		if (core::classify_review_body(body) != core::review_body_compatibility::requires_line_subject) {
			return false;
		}
		// One edit of the field, so Undo takes it back while it is kept.
		auto cursor = QTextCursor{ field->document() };
		cursor.select(QTextCursor::Document);
		cursor.insertText(QString::fromStdString(core::suggestion_as_code_block(body, active_document_path().toStdString())));
		return true;
	}

	void workbench_window::publish_when_ready(const core::review_draft_id aDraft)
	{
		auto* const publish = ReviewEditor != nullptr ? ReviewEditor->publish_action() : nullptr;
		if (publish == nullptr) {
			return;
		}
		disconnect(PublishWhenReady);
		const auto ready = [this, aDraft, publish] {
			const auto& shown = ReviewEditor->shown_draft();
			if (!shown.has_value() || shown->Id != aDraft) {
				disconnect(PublishWhenReady);
				return;
			}
			if (publish->isEnabled() && core::classify_review_body(shown->Body) == core::review_body_compatibility::portable) {
				disconnect(PublishWhenReady);
				publish->trigger();
			}
		};
		PublishWhenReady = connect(publish, &QAction::changed, this, ready);
		ready();
	}

	void workbench_window::present_filtered_notice()
	{
		if (ReviewEditor == nullptr) {
			return;
		}
		const auto [text, blocks] = filtered_comment_notice();
		ReviewEditor->present_target_notice(text, blocks);
	}

	void workbench_window::set_thread_marks_suspended(const bool aSuspended)
	{
		if (ThreadMarksSuspended == aSuspended) {
			return;
		}
		ThreadMarksSuspended = aSuspended;
		apply_thread_marks();
	}

	void workbench_window::apply_thread_marks()
	{
		if (ComparisonSurface == nullptr || ConversationPanel == nullptr) {
			return;
		}
		// Amber for a thread on the line; blue for a thread with a post newer
		// than what the reader has read ([[BPR-0656]]). [[BPR-1335]]: the
		// thread's line number is tinted, and the open thread's line is washed
		// and its number barred.
		auto* const cards = ConversationPanel->cards();
		ComparisonSurface->set_mark_colours(cards->marker(), cards->accent());
		for (const auto side : { core::diff_side::left, core::diff_side::right }) {
			auto marks = std::vector<diff_line_mark>{ };
			for (const auto& mark : ThreadMarksSuspended ? std::vector<thread_line_mark>{ } : cards->line_marks(side)) {
				marks.push_back(diff_line_mark{
					.Line        = mark.Line,
					.Kind        = mark.Unread ? diff_line_mark_kind::new_thread : diff_line_mark_kind::thread,
					.Resolved    = mark.Resolved,
					.Draft       = mark.Draft,
					.Open        = mark.Open,
					.Hovered     = mark.Hovered,
					.Writing     = mark.Writing,
					.FirstLine   = mark.FirstLine,
					.Description = mark.Description,
				});
			}
			// RFC-BPR-0127 ([[BPR-2158]]). Local comments are cards in Comments
			// and mark their lines through `line_marks`: one mark a line.
			ComparisonSurface->set_line_marks(side, std::move(marks));
		}
		update_new_comment_group();
	}

	auto workbench_window::thread_on_line(const core::diff_side aSide, const std::uint32_t aLine) -> std::optional<std::string>
	{
		if (ConversationPanel == nullptr || ConversationPanel->cards() == nullptr) {
			return std::nullopt;
		}
		const auto& cards = ConversationPanel->cards()->cards();
		const auto  card  = std::ranges::find_if(cards, [aSide, aLine](const thread_card& aCard) {
			return aCard.Side == aSide && aCard.Line == aLine + 1U && !aCard.Outdated;
		});
		if (card == cards.end()) {
			return std::nullopt;
		}
		// Copied before the drawer is shown, which may lay the notes out anew.
		auto identity = card->Id;
		// The marker is a gesture on the conversation: the drawer it opens in
		// is shown, on its Comments tab.
		if (Drawers[1].Panel->state() != core::workbench_drawer_state::expanded) {
			Drawers[1].Toggle->trigger();
		}
		if (TrayTabs != nullptr && TrayTabs->currentIndex() != tray_comments_tab) {
			TrayTabs->setCurrentIndex(tray_comments_tab);
		}
		return identity;
	}

	void workbench_window::toggle_thread_at(const core::diff_side aSide, const std::uint32_t aLine)
	{
		// RFC-BPR-0127 ([[BPR-2158]]). One mark a line: a thread, a draft or
		// a Local comment, all cards in Comments, opened alike.
		if (const auto identity = thread_on_line(aSide, aLine); identity.has_value()) {
			ConversationPanel->cards()->toggle_thread(*identity);
		}
	}

	void workbench_window::show_private_note(const std::uint64_t aId)
	{
		if (Dispatch && Drawers[1].Panel->state() != core::workbench_drawer_state::expanded) {
			Dispatch(core::set_workbench_drawer_intent{ .Drawer = core::workbench_drawer::conversations, .State = core::workbench_drawer_state::expanded });
		}
		// RFC-BPR-0127. A Local comment is a card in Comments.
		if (TrayTabs != nullptr && TrayTabs->currentIndex() != tray_comments_tab) {
			TrayTabs->setCurrentIndex(tray_comments_tab);
		}
		ConversationPanel->cards()->toggle_thread(conversation_cards_view::local_comment_identity(aId));
	}

	void workbench_window::show_agent(const bool aAsk)
	{
		// [[BPR-1781]]. On Overview the Agent tab is the drawer's, and a
		// question there is about the pull request: no lines go with it.
		if (showing_overview() && ConversationTabsLent && OverviewPage->status_drawer() != nullptr) {
			OverviewPage->status_drawer()->show_tab(overview_drawer_tab::agent);
			if (AgentTab != nullptr) {
				AgentTab->refresh();
				AgentTab->focus_question();
			}
			return;
		}
		if (Dispatch && Drawers[1].Panel->state() != core::workbench_drawer_state::expanded) {
			Dispatch(core::set_workbench_drawer_intent{ .Drawer = core::workbench_drawer::conversations, .State = core::workbench_drawer_state::expanded });
		} else if (!Dispatch && Drawers[1].Panel->state() != core::workbench_drawer_state::expanded) {
			conversations_drawer_toggle_action()->trigger();
		}
		// [[BPR-2458]]. Beside a report or the tour's tab the drawer has no
		// Agent tab: a file's tab comes in front, with the Agent beside it.
		request_drawer_tab(core::drawer_tab::agent, core::drawer_tab_ask::gesture);
		if (AgentTab == nullptr) {
			return;
		}
		// [[BPR-2002]]. The selected lines are attached to the next
		// question, as the chip shows; nothing is sent.
		if (aAsk) {
			AgentTab->attach_lines();
		}
		AgentTab->refresh();
		AgentTab->focus_question();
	}

	void workbench_window::fit_tray_tabs(const bool aRepaint)
	{
		constexpr auto tabCount = 3;
		if (TrayTabs == nullptr || TrayHeader == nullptr || TrayTabs->count() != tabCount) {
			return;
		}
		auto* const tabs = static_cast<tray_tab_bar*>(TrayTabs);
		// [[BPR-1594]]. Three tabs (RFC-BPR-0127: Notes is gone). [[BPR-1755]], the owner's accept of
		// look v007 ("Get rid of teh icon on agent when it's full width like
		// the other tabs do. Only use it for the narrow."): at full width
		// every tab is its name alone.
		// [[BPR-2458]]. Beside a report the first tab is the report's chats,
		// and beside the tour's tab Tour holds the tour's.
		const auto    report     = DrawerTabs.Context == core::drawer_context::report;
		const auto    tour       = DrawerTabs.Context == core::drawer_context::tour;
		const QString tabNames[] = { report ? tr("Chats") : tr("Comments"), tr("Tour"), tr("Agent") };
		const QString about[]    = {
			report ? tr("Chats about this report's findings. Nothing here is published.") : tr("The pull request's threads, your drafts and your local comments, with their scope and filters"),
			tour ? tr("Chats about your tour and its stops. Nothing in the tour is published until you publish it.") : tr("Your review tour, stop by stop. Nothing in it is published until you publish the tour."),
			tr("Agent conversations, findings and private history. Nothing here is published; promote an item to a draft in Comments to publish it."),
		};
		// [[BPR-1684]], [[BPR-2197]]. The shared fold: every name; the open
		// tab's glyph and name with the others' glyphs; glyphs only. The row
		// takes the first that fits the header, whose tools move to their own
		// row before any name goes.
		const auto width = tabs->fold(detail::tab_row_room(*TrayHeader), tabNames, about, [this](const int aIndex) {
			switch (aIndex) {
			case tray_comments_tab:
				return conversation_icon(conversation_glyph::comment, palette());
			case tray_tour_tab:
				return drawer_icon(drawer_glyph::tour, palette());
			default:
				return drawer_icon(drawer_glyph::agent, palette());
			} }, aRepaint);
		// The grid must reserve the new tab width even if Qt is still
		// caching the previous layout of the badges.
		tabs->setMinimumWidth(width);
	}

	auto workbench_window::open_file_in_review(const QString& aPath) -> bool
	{
		const auto file = file_for_path(aPath);
		if (!file || !Dispatch) {
			return false;
		}
		choose_home(false);
		choose_modality(review_modality::review);
		// [[BPR-2180]]. Through the Files drawer's own selection, so a file the
		// review has only reported so far waits for the review and then opens,
		// as a click on it does; dispatched directly it named a file the
		// comparison cannot be asked for, and stayed on the code skeleton.
		const auto* const model = Drawers[0].Panel != nullptr ? Drawers[0].Panel->contents() : nullptr;
		for (int row = 0; model != nullptr && row < model->rowCount(); ++row) {
			if (const auto index = model->index(row, 0); model->file_at(index) == file) {
				dispatch_file_selection(index);
				return true;
			}
		}
		Dispatch(core::select_workbench_file_intent{ .File = *file });
		return true;
	}

	auto workbench_window::review_file_named(const QString& aPath) const -> std::optional<QString>
	{
		const auto* const model = Drawers[0].Panel != nullptr ? Drawers[0].Panel->contents() : nullptr;
		if (model == nullptr || aPath.isEmpty()) {
			return std::nullopt;
		}
		auto       found  = std::optional<QString>{ };
		const auto suffix = aPath.startsWith(QLatin1Char{ '/' }) ? aPath : QStringLiteral("/") + aPath;
		for (int row = 0; row < model->rowCount(); ++row) {
			auto path = model->data(model->index(row, 0), Qt::DisplayRole).toString();
			if (path == aPath) {
				return path;
			}
			if (path.endsWith(suffix)) {
				if (found) {
					return std::nullopt;
				}
				found = path;
			}
		}
		return found;
	}

	auto workbench_window::review_changed_files() const -> std::vector<std::string>
	{
		auto        files = std::vector<std::string>{ };
		const auto* model = Drawers[0].Panel != nullptr ? Drawers[0].Panel->contents() : nullptr;
		if (model != nullptr) {
			files.reserve(static_cast<std::size_t>(model->rowCount()));
			for (int row = 0; row < model->rowCount(); ++row) {
				files.push_back(model->data(model->index(row, 0), Qt::DisplayRole).toString().toStdString());
			}
		}
		return files;
	}

	auto workbench_window::go_to_file_line(const QString& aPath, const std::uint32_t aLine, const bool aBefore, const std::uint32_t aLast) -> bool
	{
		const auto path = review_file_named(aPath);
		if (!path || aLine == 0U) {
			statusBar()->showMessage(tr("%1 is not in this pull request at its current head.").arg(aPath), 6000);
			return false;
		}
		// A reference followed is the code wanted: a chat expanded over it
		// steps back.
		chat_expansion_gesture(core::chat_column::agent_tab, core::chat_expansion_gesture::reveal_code);
		PendingLineGo      = pending_line_go{ .File = core::file_identity_of(path->toStdString()), .Side = aBefore ? core::diff_side::left : core::diff_side::right, .Line = aLine - 1U, .Last = std::max(aLine, aLast) - 1U };
		const auto context = ComparisonSurface != nullptr ? ComparisonSurface->current_context() : std::nullopt;
		// RFC-BPR-0128 (AC06): from a report, the file's own tab opens.
		if (ReportShown || !context.has_value() || context->Key.File != PendingLineGo->File || Modality == nullptr || Modality->current() != review_modality::review) {
			if (!open_file_in_review(*path)) {
				PendingLineGo.reset();
				return false;
			}
		}
		resume_line_go();
		return true;
	}

	void workbench_window::resume_line_go()
	{
		if (!PendingLineGo || ComparisonSurface == nullptr) {
			return;
		}
		// Owner look v005 ("The review link in the response isn't scrolling the
		// window to the line"): the line is revealed, not only selected, and
		// a long file is waited for until its geometry is adopted
		// ([[BPR-1264]]); the conversation anchor keeps the reveal through
		// the file's measurement, as a thread's pick does ([[BPR-1698]]).
		const auto context = ComparisonSurface->current_context();
		if (context.has_value() && context->Key.File == PendingLineGo->File && ComparisonSurface->current_result() != nullptr && !ComparisonSurface->geometry_pending()) {
			const auto go = *PendingLineGo;
			PendingLineGo.reset();
			if (!ComparisonSurface->reveal_conversation_line(go.Side, go.Line)) {
				statusBar()->showMessage(tr("Line %1 is not in this file at the %2.").arg(go.Line + 1U).arg(go.Side == core::diff_side::left ? tr("base") : tr("head")), 6000);
			} else if (go.Last > go.Line && ComparisonSurface->current_result() != nullptr) {
				// [[BPR-1998]]. A range is selected whole, its first line in view.
				const auto digest = ComparisonSurface->current_result()->Alignment.Digest;
				static_cast<void>(ComparisonSurface->restore_source_range(core::source_line_ref{ .Comparison = digest, .Side = go.Side, .Line = go.Line }, core::source_line_ref{ .Comparison = digest, .Side = go.Side, .Line = go.Last }));
			}
			return;
		}
		if (++PendingLineGo->Tries > 100) {
			PendingLineGo.reset();
			return;
		}
		QTimer::singleShot(100, this, [this] { resume_line_go(); });
	}

	void workbench_window::schedule_agent_suggestions()
	{
		if (AgentSuggestionsTimer != nullptr) {
			AgentSuggestionsTimer->start();
		}
	}

	void workbench_window::go_to_private_note(const std::uint64_t aId)
	{
		if (ConversationPanel == nullptr) {
			return;
		}
		if (Dispatch && Drawers[1].Panel->state() != core::workbench_drawer_state::expanded) {
			Dispatch(core::set_workbench_drawer_intent{ .Drawer = core::workbench_drawer::conversations, .State = core::workbench_drawer_state::expanded });
		}
		// RFC-BPR-0127. Go to note arrives at its Local comment, in Comments.
		if (TrayTabs != nullptr && TrayTabs->currentIndex() != tray_comments_tab) {
			TrayTabs->setCurrentIndex(tray_comments_tab);
		}
		ConversationPanel->cards()->open_thread(conversation_cards_view::local_comment_identity(aId));
	}

	auto workbench_window::open_local_comment(const std::uint64_t aId) -> bool
	{
		if (ConversationPanel == nullptr || ConversationPanel->cards() == nullptr) {
			return false;
		}
		const auto& comments = ConversationPanel->cards()->local_comments();
		const auto  found    = std::ranges::find(comments, aId, &local_comment_card::Id);
		if (found == comments.end()) {
			return false;
		}
		if (found->Place == local_comment_place::pull_request) {
			// On the pull request: it is on Overview's Comments tab.
			open_pull_request_conversation(conversation_cards_view::local_comment_identity(aId));
			return true;
		}
		// Its file: another file's own, else the one the comparison holds,
		// which a report in front leaves behind it.
		const auto elsewhere = found->Place == local_comment_place::other_file;
		const auto context   = ComparisonSurface != nullptr ? ComparisonSurface->current_context() : std::nullopt;
		const auto path      = elsewhere ? found->Path : context.has_value() ? path_of(context->Key.File)
																			 : QString{ };
		if (path.isEmpty() || !file_for_path(path).has_value()) {
			statusBar()->showMessage(tr("That comment's file is not in this pull request now."), 6000);
			return false;
		}
		if (CompositionPage != nullptr) {
			close_review_composition();
		}
		// A draft or a line gone to and still waited for gives way: this is
		// where the reviewer asked to be now.
		PendingCommentPick.reset();
		PendingCommentOpen.reset();
		PendingLineGo.reset();
		PendingNoteOpen        = aId;
		PendingLocalMakeDraft  = false;
		PendingLocalArrives    = true;
		PendingLocalFromReport = ReportShown;
		choose_home(false);
		choose_modality(review_modality::review);
		if (ReportShown) {
			// The file behind the report has its tab made active as it
			// stands; another file's own tab opens, as a line gone to from a
			// report opens it (RFC-BPR-0128, AC06).
			if (!elsewhere) {
				activate_document_path(path);
			}
			if ((elsewhere || active_document_path() != path) && !open_file_in_review(path)) {
				PendingNoteOpen.reset();
				PendingLocalArrives    = false;
				PendingLocalFromReport = false;
				statusBar()->showMessage(tr("%1 is not in this pull request at its current head.").arg(path), 6000);
				return false;
			}
		} else if (elsewhere && Dispatch) {
			Dispatch(core::select_workbench_file_intent{ .File = *file_for_path(path) });
		}
		resume_private_note_open();
		return true;
	}

	void workbench_window::resume_private_note_open()
	{
		if (!PendingNoteOpen || ConversationPanel == nullptr) {
			return;
		}
		// Gone to from a report, it waits for its file's tab to be in front
		// with its own reading back, as a draft gone to does.
		if (PendingLocalFromReport && !file_tab_settled()) {
			return;
		}
		// RFC-BPR-0127. It opens once the composition has placed it in the
		// file now shown: at its line, or after the placed cards.
		const auto& comments = ConversationPanel->cards()->local_comments();
		const auto  found    = std::ranges::find(comments, *PendingNoteOpen, &local_comment_card::Id);
		if (found == comments.end() || found->Place == local_comment_place::other_file) {
			return;
		}
		const auto id = *PendingNoteOpen;
		PendingNoteOpen.reset();
		const auto makeDraft   = std::exchange(PendingLocalMakeDraft, false);
		const auto arrives     = std::exchange(PendingLocalArrives, false);
		PendingLocalFromReport = false;
		auto* const cards      = ConversationPanel->cards();
		const auto  identity   = conversation_cards_view::local_comment_identity(id);
		if (arrives) {
			// Go to comment: Comments in front with the drawer open, whatever
			// the tray showed, and the card opened, never toggled shut.
			if (Dispatch && Drawers[1].Panel->state() != core::workbench_drawer_state::expanded) {
				Dispatch(core::set_workbench_drawer_intent{ .Drawer = core::workbench_drawer::conversations, .State = core::workbench_drawer_state::expanded });
			}
			if (TrayTabs != nullptr && TrayTabs->currentIndex() != tray_comments_tab) {
				TrayTabs->setCurrentIndex(tray_comments_tab);
			}
			if (cards->open_thread_id() != identity) {
				cards->open_thread(identity);
			}
		} else if (cards->open_thread_id() != identity) {
			show_private_note(id);
		}
		if (found->Line.has_value() && ComparisonSurface != nullptr) {
			static_cast<void>(ComparisonSurface->reveal_conversation_line(found->Side, *found->Line - 1U));
		}
		if (arrives) {
			// Whole in the drawer once the code has brought its line, and
			// holding the keyboard, as a draft gone to is.
			cards->reveal_open_card();
			if (auto* const open = cards->open_card(); open != nullptr) {
				open->setFocus(Qt::OtherFocusReason);
			} else {
				cards->setFocus(Qt::OtherFocusReason);
			}
		}
		// RFC-BPR-0127 ([[BPR-2159]]). Make Draft from a Threads row, now
		// that its file is shown.
		if (makeDraft) {
			dispatch_comment_state(card_action::make_draft, conversation_cards_view::local_comment_identity(id));
		}
	}

	void workbench_window::go_to_thread_at(const core::diff_side aSide, const std::uint32_t aLine)
	{
		const auto identity = thread_on_line(aSide, aLine);
		if (!identity.has_value()) {
			return;
		}
		if (ConversationPanel->cards()->open_thread_id() != *identity) {
			ConversationPanel->cards()->open_thread(*identity);
		}
		// Opening reveals the line only when it changes the current thread;
		// the tick asks for the line whatever was current before.
		reveal_thread_line(*identity);
	}

	void workbench_window::reveal_thread_line(const std::string& aIdentity)
	{
		// [[BPR-1290]]. Reveal the thread's line where the reader is, without
		// changing the modality.
		const auto index = ConversationPanel->model()->index_for_id(aIdentity);
		if (index.isValid()) {
			ConversationPanel->choose(index);
			synchronize_selected_conversation(index);
		} else {
			static_cast<void>(select_thread_line(aIdentity));
		}
	}

	void workbench_window::write_inline_reply(const std::string& aThread, const QString& aText)
	{
		if (ReviewEditor == nullptr) {
			return;
		}
		const auto& draft = ReviewEditor->shown_draft();
		if (!draft.has_value() || !draft->ReplyToThread.has_value() || "review-thread:" + *draft->ReplyToThread != aThread
			|| ReviewEditor->body_editor()->isReadOnly()) {
			return;
		}
		if (ReviewEditor->body_editor()->toPlainText() != aText) {
			ReviewEditor->body_editor()->setPlainText(aText);
		}
	}

	void workbench_window::present_reply_placement()
	{
		// [[BPR-1084]]. The draft editor's suggested-change mark reads what the
		// thread a reply answers is attached to, from the card the accepted
		// projection built; with no such card it claims nothing.
		if (ConversationPanel == nullptr || ConversationPanel->cards() == nullptr || ReviewEditor == nullptr) {
			return;
		}
		auto        placement = std::optional<core::suggestion_placement_observation>{ };
		const auto& draft     = ReviewEditor->shown_draft();
		if (draft.has_value() && draft->ReplyToThread.has_value()) {
			const auto  identity = "review-thread:" + *draft->ReplyToThread;
			const auto& cards    = ConversationPanel->cards()->cards();
			const auto  found    = std::ranges::find(cards, identity, &thread_card::Id);
			if (found != cards.end()) {
				placement = found->Suggestion;
			}
		}
		ReviewEditor->describe_reply_placement(placement);
	}

	void workbench_window::present_inline_reply()
	{
		if (ConversationReply) {
			ConversationPanel->cards()->present_reply(ConversationReply);
			return;
		}
		if (ConversationPanel == nullptr || ConversationPanel->cards() == nullptr || ReviewEditor == nullptr) {
			return;
		}
		present_reply_placement();
		const auto& draft = ReviewEditor->shown_draft();
		if (!draft.has_value() || !draft->ReplyToThread.has_value() || draft->shared()) {
			ConversationPanel->cards()->present_reply(std::nullopt);
			return;
		}
		ConversationPanel->cards()->present_reply(thread_reply_presentation{
			.Thread      = "review-thread:" + *draft->ReplyToThread,
			.Body        = ReviewEditor->body_editor()->toPlainText(),
			.Publishable = ReviewEditor->publish_action()->isEnabled() && !ReviewEditor->body_editor()->isReadOnly(),
		});
	}

	void workbench_window::set_conversation_reply_dispatch(std::function<void(core::conversation_reply_action, core::conversation_reply_draft)> aDispatch) { ConversationReplyDispatch = std::move(aDispatch); }

	void workbench_window::present_conversation_reply(std::optional<thread_reply_presentation> aReply)
	{
		ConversationReply = std::move(aReply);
		if (ConversationPanel) {
			ConversationPanel->cards()->present_reply(ConversationReply);
			// [[BPR-1781]]. A new comment's draft is the composer's.
			ConversationPanel->present_new_comment(ConversationReply);
		}
	}

	auto workbench_window::dispatch_conversation_reply(const core::conversation_reply_action aAction, const std::string& aIdentity, const QString& aText) -> bool
	{
		if (!ConversationPanel) {
			return false;
		}
		const auto& nodes = ConversationPanel->cards()->retained();
		const auto  found = std::ranges::find(nodes, aIdentity, &application::github_conversation_projection::Id);
		if (found == nodes.end() || !found->Path.empty() || (found->Kind != application::github_conversation_kind::issue_comment && found->Kind != application::github_conversation_kind::review)) {
			return false;
		}
		if (ConversationReplyDispatch) {
			ConversationReplyDispatch(aAction, { found->Id, found->AuthorLogin, found->Body, aText.toStdString() });
			if (aAction == core::conversation_reply_action::open) {
				ConversationPanel->cards()->begin_reply(aIdentity);
			}
		} else {
			ConversationPanel->present_notice(tr("Replies are unavailable for this connection."));
		}
		return true;
	}

	void workbench_window::set_conversation_read_dispatch(conversation_read_dispatch aDispatch)
	{
		ConversationReadDispatch = std::move(aDispatch);
	}

	void workbench_window::set_conversation_unread_dispatch(conversation_read_dispatch aDispatch)
	{
		ConversationUnreadDispatch = std::move(aDispatch);
	}

	void workbench_window::set_conversations_read_dispatch(conversations_read_dispatch aDispatch)
	{
		ConversationsReadDispatch = std::move(aDispatch);
		update_new_comment_group();
	}

	auto workbench_window::mark_all_comments_read_action() const noexcept -> QAction*
	{
		return MarkAllCommentsRead;
	}

	void workbench_window::present_conversations_read(const std::optional<conversations_read_result> aResult, const std::optional<std::string>& aAuthor)
	{
		// [[BPR-1699]]. The counts and badges have already moved with
		// the read state; this says what the gesture did, once it is durable.
		const auto who = aAuthor.has_value() ? QString::fromStdString(*aAuthor) : QString{ };
		if (!aResult.has_value()) {
			statusBar()->showMessage(tr("Your read state could not be saved, so no comment was marked read. Try again."), 10000);
			return;
		}
		const auto comments = [](const std::uint32_t aCount) {
			return aCount == 1U ? QStringLiteral("1 comment") : QStringLiteral("%1 comments").arg(aCount);
		};
		auto said = QString{ };
		if (aResult->Marked == 0U) {
			said = who.isEmpty() ? tr("Nothing on this pull request is new.") : tr("Nothing %1 wrote is new.").arg(who);
		} else {
			said = who.isEmpty() ? tr("Marked %1 as read.").arg(comments(aResult->Marked)) : tr("Marked %1 from %2 as read.").arg(comments(aResult->Marked), who);
		}
		if (aResult->Kept != 0U) {
			said += QLatin1Char(' ')
				+ (aResult->Kept == 1U ? tr("1 more stays new: it follows a reply from someone else that you have not read.")
									   : tr("%1 more stay new: they follow a reply from someone else that you have not read.").arg(aResult->Kept));
		}
		statusBar()->showMessage(said, 10000);
	}

	void workbench_window::update_read_state(const std::string& aThread, std::vector<std::string> aUnreadPosts)
	{
		if (ConversationPanel == nullptr || ConversationPanel->cards() == nullptr) {
			return;
		}
		if (Finder != nullptr) {
			Finder->set_thread_read_state(aThread, aUnreadPosts);
		}
		static_cast<void>(ConversationPanel->cards()->set_thread_read_state(aThread, std::move(aUnreadPosts)));
		apply_thread_marks();
		present_new_threads();
		// A thread read while its note is not shown lays nothing out again.
		ConversationPanel->present_replies_to_me();
	}

	void workbench_window::present_read_state(std::vector<thread_read_state> aState)
	{
		if (ConversationPanel == nullptr || ConversationPanel->cards() == nullptr) {
			return;
		}
		if (Finder != nullptr) {
			Finder->set_read_state(aState);
		}
		ConversationPanel->cards()->set_read_state(std::move(aState));
		apply_thread_marks();
		present_new_threads();
	}

	void workbench_window::present_new_conversation_comments(const std::uint32_t aCount)
	{
		NewConversationComments = aCount;
		apply_thread_marks();
		if (OverviewPage != nullptr) {
			OverviewPage->set_new_conversation_comments(aCount);
		}
	}

	void workbench_window::present_new_threads()
	{
		// [[BPR-1589]]. The Status drawer counts what Threads' Only new lists:
		// the threads with a post I have not read.
		if (OverviewPage != nullptr && ConversationPanel != nullptr && ConversationPanel->cards() != nullptr) {
			OverviewPage->set_new_threads(ConversationPanel->cards()->unread_threads_in_file_order().size());
		}
	}

	void workbench_window::present_replies_to_me()
	{
		// The Status drawer counts what Discuss's Replies to you lists: one
		// decision of the core's, over the same conversation.
		if (OverviewPage != nullptr && ConversationPanel != nullptr && ConversationPanel->cards() != nullptr) {
			OverviewPage->set_replies_to_me(ConversationPanel->cards()->replies_to_me());
		}
	}

	void workbench_window::show_replies_to_me()
	{
		if (Modality == nullptr || !HasGithubPullRequest || ConversationPanel == nullptr || ConversationPanel->cards() == nullptr) {
			return;
		}
		choose_home(false);
		choose_modality(review_modality::discuss);
		ConversationPanel->show_replies_to_me();
		auto* const cards = ConversationPanel->cards();
		cards->verticalScrollBar()->setValue(0);
		cards->setFocus(Qt::OtherFocusReason);
		const auto&                  waiting = cards->replies_to_me();
		const auto                   text    = waiting.Conversations == 0U ? tr("Discuss shows no new replies to you.")
			: waiting.Conversations == 1U                                  ? tr("Discuss shows the thread with new replies to you.")
																		   : tr("Discuss shows the %1 threads with new replies to you.").arg(waiting.Conversations);
		QAccessibleAnnouncementEvent event{ ConversationPanel, text };
		event.setPoliteness(QAccessible::AnnouncementPoliteness::Polite);
		QAccessible::updateAccessibility(&event);
	}

	void workbench_window::show_new_threads()
	{
		if (Modality == nullptr || !HasGithubPullRequest) {
			return;
		}
		enter_discuss_list(core::discuss_gesture::list_entry);
		// RFC-BPR-0146, owner amendment of 2026-12-09: Only new is the one
		// bar's, and Tree lists with it. Set, not pressed: not remembered.
		if (ConversationPanel != nullptr) {
			ConversationPanel->filter_unread_button()->setChecked(true);
		}
	}

	auto workbench_window::next_new_comment_action() const noexcept -> QAction*
	{
		return NextNewCommentAction;
	}

	auto workbench_window::review_bar() const noexcept -> QToolBar*
	{
		return ReviewBar;
	}

	auto workbench_window::tray_tabs() const noexcept -> QTabBar*
	{
		return TrayTabs;
	}

	auto workbench_window::comments_tab_scroll() const noexcept -> QScrollArea*
	{
		return CommentsScroll;
	}

	auto workbench_window::findings_tab_scroll() const noexcept -> QScrollArea*
	{
		return ConversationScroll;
	}

	auto workbench_window::next_new_comment_button() const noexcept -> QToolButton*
	{
		return NextNewCommentButton;
	}

	auto workbench_window::comments_count_text() const -> QString
	{
		return TrayCommentsCount == nullptr ? QString{ } : static_cast<const drawer_count_pill*>(TrayCommentsCount)->text();
	}

	auto workbench_window::updates_disclosure_button() const noexcept -> updates_disclosure*
	{
		return UpdatesDisclosure;
	}

	auto workbench_window::updates_line_action() const noexcept -> QAction*
	{
		return UpdatesLineAction;
	}

	auto workbench_window::updates_line_open() const noexcept -> bool
	{
		return UpdatesLineState.State == core::workbench_updates_line::open;
	}

	auto workbench_window::prepare_tour_action() const noexcept -> QAction* { return PrepareTourAction; }

	auto workbench_window::add_tour_stop_action() const noexcept -> QAction* { return AddTourStopAction; }

	auto workbench_window::tour_editor() const noexcept -> review_tour_editor* { return TourEditor; }

	void workbench_window::follow_tour(const bool aKeepStep)
	{
		// RFC-BPR-0133 ([[BPR-2448]]). Following is the drawer's, beside the
		// code. [[BPR-2653]]: in Review, where the drawer's Tour tab is.
		// Author's drawer has none (owner, 2026-12-16), so Start tour, a link
		// to a published tour and Open in tour leave Author for Review. The
		// core keeps Author for one thing: a place the tour's own surface
		// asks for, which in Author is the tour's tab; its file opens beside
		// that tab.
		close_review_composition(false);
		close_review_sheet();
		choose_home(false);
		const auto inAuthor = Modality != nullptr && Modality->current() == review_modality::author;
		if (inAuthor && core::tour_follow_mode(core::author_mode::author, aKeepStep) == core::author_mode::author) {
			// The author is writing, not following: the drawer stays as it
			// is, beside the code the place opens. A stop gone to while the
			// tour's tab is still opening (Open tour at a stop) is the same.
			return;
		}
		if (Modality != nullptr && Modality->current() != review_modality::review) {
			choose_modality(review_modality::review);
		}
		if (Drawers[1].Panel->state() != core::workbench_drawer_state::expanded) {
			conversations_drawer_toggle_action()->trigger();
		}
		const auto already = TrayTabs->currentIndex() == tray_tour_tab && TrayPages != nullptr && TrayPages->currentWidget() == TourHolder;
		// [[BPR-2458]]. A tour is followed beside the code: Tour is the tab
		// the code's context shows, now or once a stop's file is in front
		// (from the tour's own tab, whose Tour tab holds its chats).
		remember_code_drawer_tab(core::drawer_tab::tour);
		show_tour_drawer_tab();
		// [[BPR-1914]] v004. Going to a stop from the open Tour tab keeps
		// where it is: moving the keyboard first made the tab jump.
		if (!aKeepStep || !already) {
			TourEditor->show_stops();
		}
	}

	void workbench_window::go_to_tour_stop(const core::tour_stop_id aStop)
	{
		// The writer's own tour opens in its tab; anyone else follows it.
		if (tour_writing_offered() && TourKind == core::overview_tour_kind::writer) {
			open_tour_tab(core::tour_entry_point::overview);
		} else {
			follow_tour();
		}
		TourEditor->go_to_stop(aStop);
		TourEditor->reveal_open_stop();
	}

	void workbench_window::open_agent_setup()
	{
		if (AgentTab != nullptr) {
			AgentTab->open_setup();
			show_agent(false);
		}
	}

	void workbench_window::present_agent_footer_setup()
	{
		if (AgentFooter == nullptr || AgentTab == nullptr) {
			return;
		}
		// [[BPR-2051]], owner decision 2026-11-11: setup is a state of the
		// footer. The picker says what is missing in a few words; the
		// failure's whole account stays on Settings.
		auto need   = QString{ };
		auto failed = false;
		if (AgentTab->setup_readiness() == agent_setup_readiness::unfinished) {
			const auto* const setup = AgentTab->setup_view();
			const auto&       check = setup != nullptr ? setup->projection().State.AgentCheck : core::setup_check{ };
			need                    = check.State == core::setup_check_state::failed && check.Failure == core::agent_setup_failure::not_signed_in ? tr("not signed in")
				: check.State == core::setup_check_state::failed                                                                                  ? tr("check failed")
																																				  : tr("not checked");
			failed                  = check.State == core::setup_check_state::failed;
		}
		AgentFooter->present_setup(need, failed);
	}

	void workbench_window::wire_tour_surfaces()
	{
		// [[BPR-2051]], owner decision 2026-11-11 ("A + footer 1"): one agent
		// picker for the pull request, in the window's footer, over the Agent
		// tab's source, so the Agent tab, the tour chat, Enhance and Draft the
		// tour use one choice. Setup is a state of that footer.
		AgentFooter = new agent_footer{ AgentTab->run_settings_source(), this };
		AgentFooter->set_settings_dispatch([this] { open_settings(settings_page::agents_and_context); });
		statusBar()->addPermanentWidget(AgentFooter, 0);
		AgentTab->set_footer_observers(
			[this](const agent_run_status& aStatus, const QElapsedTimer& aStarted) {
				if (AgentFooter != nullptr) {
					AgentFooter->present_run(agent_footer_place::agent_tab, agent_footer_run{ .Status = aStatus, .Started = aStarted, .Stop = [this] {
																								 if (AgentPanel != nullptr) {
																									 AgentPanel->cancel_action()->trigger();
																								 }
																							 } });
				}
			},
			[this](const QString& aEnding) {
				if (AgentFooter != nullptr) {
					AgentFooter->present_finished(agent_footer_place::agent_tab, aEnding);
				}
			},
			[this](const std::optional<core::agent_cost> aCost) {
				if (AgentFooter != nullptr) {
					AgentFooter->present_cost(agent_footer_place::agent_tab, aCost);
				}
			});
		AgentFooter->setVisible(!showing_home());
		// [[BPR-1892]]. A failed request's notice sends the person to the
		// Agent tab's card for the run; nothing switches tabs by itself.
		TourEditor->set_agent_failure_dispatch([this] {
			if (AgentTab != nullptr) {
				show_agent(false);
				AgentTab->reveal_run_failure();
			}
		});
		TourEditor->set_shown_observer([this] {
			if (AgentTab != nullptr) {
				AgentTab->look_for_agents();
			}
		});
		AgentTab->set_readiness_observer([this] {
			if (TourEditor != nullptr && AgentTab != nullptr) {
				TourEditor->set_agent_readiness(AgentTab->setup_readiness());
			}
			present_agent_footer_setup();
			// RFC-BPR-0117. Explain this file is offered once the agent is set up.
			if (AgentTab != nullptr) {
				set_explain_file_offered(AgentTab->setup_readiness() == agent_setup_readiness::ready);
				// RFC-BPR-0118. Suggest the change asks only once it is.
				set_suggest_change_ready(AgentTab->setup_readiness() == agent_setup_readiness::ready);
			}
		});
		// Owner on the live build, 2026-11-11: no stray status text in the
		// Tour panel. A writing request's notice is the window's status line.
		TourEditor->set_notice_dispatch([this](const QString& aText) { statusBar()->showMessage(aText, 8000); });
		// RFC-BPR-0133. Publish…, Publish update… and Details open the
		// tour's tab, where what GitHub will show stands under the head card.
		TourEditor->set_publication_dispatch([this] {
			// RFC-BPR-0110 X04: a local draft's tour publishes nothing; its
			// pull request is created by Create Draft PR….
			if (!LocalDraftShown) {
				open_tour_tab();
			}
		});
		TourEditor->set_excerpt_source([this](const core::tour_source_range& aRange) -> std::optional<tour_excerpt> {
			if (ComparisonSurface == nullptr || ComparisonSurface->current_result() == nullptr || !ComparisonSurface->current_context().has_value()) {
				return std::nullopt;
			}
			// The compared file's path, from the files drawer's rows.
			auto        path  = QString{ };
			const auto* model = Drawers[0].Panel != nullptr ? Drawers[0].Panel->contents() : nullptr;
			for (int row = 0; model != nullptr && row < model->rowCount() && path.isEmpty(); ++row) {
				const auto candidate = model->data(model->index(row, 0), Qt::DisplayRole).toString();
				if (core::file_identity_of(candidate.toStdString()) == ComparisonSurface->current_context()->Key.File) {
					path = candidate;
				}
			}
			if (path.toStdString() != aRange.Path) {
				return std::nullopt;
			}
			const auto& result   = *ComparisonSurface->current_result();
			const auto& document = aRange.First.Side == core::diff_side::left ? result.LeftDocument : result.RightDocument;
			if (!document.has_value() || document->Lines.empty()) {
				return std::nullopt;
			}
			const auto last  = static_cast<std::uint32_t>(document->Lines.size() - 1U);
			const auto first = aRange.First.Line > 3U ? aRange.First.Line - 3U : 0U;
			const auto end   = std::min(last, aRange.Last.Line + 3U);
			const auto lines = core::suggestion_source_lines(*document, first, end);
			if (!lines.has_value()) {
				return std::nullopt;
			}
			auto excerpt      = tour_excerpt{ };
			excerpt.First     = first + 1U;
			excerpt.StopFirst = aRange.First.Line + 1U;
			excerpt.StopLast  = aRange.Last.Line + 1U;
			for (const auto& line : *lines) {
				excerpt.Lines.push_back(QString::fromStdString(line));
			}
			return excerpt;
		});
	}

	auto workbench_window::tour_tab_title() const -> QString
	{
		if (!LocalDraftShown && OverviewPage != nullptr && OverviewPage->projection()) {
			return tr("Tour of #%1").arg(OverviewPage->projection()->Number.value());
		}
		return tr("Tour of this draft");
	}

	void workbench_window::open_tour_tab(const core::tour_entry_point aPoint)
	{
		// RFC-BPR-0133. The core decides where an entry point leads: for the
		// author, the tour's tab in Author; for anyone else it does not exist.
		const auto entry = core::decide_tour_entry(aPoint, author_case());
		if (!entry.Offered) {
			return;
		}
		close_review_composition(false);
		close_review_sheet();
		choose_home(false);
		// Whatever brings the tab in front puts the window in Author.
		// [[BPR-2644]]: and the tab is Author's alone; choosing Review,
		// Discuss or Overview takes it out of the strip until Author again.
		if (entry.EnterAuthor && Modality != nullptr && Modality->current() != review_modality::author) {
			choose_modality(review_modality::author);
		}
		// Opened by the author: nothing kept from an earlier leave is owed.
		TourTabKeeping.Kept = false;
		TourTabKeeping.KeptFor.clear();
		TourTabKeeping.KeptBehind = false;
		TourTabKeeping.KeptPlace.reset();
		if (entry.OpenTab && DocumentTabDispatch) {
			DocumentTabDispatch(core::open_tour_tab_intent{ });
		}
		// The stop being added is written at once: its title takes the
		// keyboard when it stands in the tab.
		if (entry.EditNewStop && TourEditor != nullptr) {
			TourEditor->take_keyboard_at_new_stop();
		}
		apply_report_surface();
		if (TourShown) {
			// At the stop the follower was at, or the one just added, whose
			// unwritten fields open to write in.
			TourEditor->show_stops();
			TourEditor->reveal_open_stop();
		}
	}

	void workbench_window::close_tour_tab()
	{
		if (!DocumentTabDispatch || !TabsProjection) {
			return;
		}
		const auto found = std::ranges::find_if(TabsProjection->Tabs, [](const application::document_tab_entry& aTab) { return aTab.Tour; });
		if (found != TabsProjection->Tabs.end()) {
			DocumentTabDispatch(core::close_tab_intent{ .Tab = found->Id });
		}
	}

	void workbench_window::close_local_tour_tab()
	{
		// RFC-BPR-0133, as built: in a local draft the tour's tab closes for
		// the draft's code and the drawer follows the tour beside it; its
		// draft is saved as ever, and Edit tour or any other entry point
		// opens it again.
		// [[BPR-2643]]. Feedback's report no longer closes this way: the
		// draft's file has a tab of its own ([[BPR-2642]]) and the report
		// stays beside it.
		if (!LocalDraftShown || !TourShown || !DocumentTabDispatch || !TabsProjection) {
			return;
		}
		const auto found = std::ranges::find_if(TabsProjection->Tabs, [](const application::document_tab_entry& aTab) { return aTab.Active && aTab.Tour; });
		if (found != TabsProjection->Tabs.end()) {
			DocumentTabDispatch(core::close_tab_intent{ .Tab = found->Id });
		}
	}

	void workbench_window::apply_tour_surface(const bool aShown)
	{
		if (aShown == TourShown || TourEditor == nullptr || TourDocument == nullptr || TourHolder == nullptr) {
			return;
		}
		TourShown = aShown;
		// The one tour editor: the document while its tab is in front, the
		// drawer's route otherwise.
		if (aShown) {
			TourDocument->layout()->addWidget(TourEditor);
			TourEditor->set_document_title(tour_tab_title());
			TourEditor->set_mode(tour_editor_mode::document);
		} else {
			static_cast<QVBoxLayout*>(TourHolder->layout())->insertWidget(0, TourEditor);
			TourEditor->set_mode(tour_editor_mode::route);
		}
		TourEditor->show();
		TourDocument->setVisible(aShown);
		// A chat belongs beside the tour's tab: away from it, none is open.
		// The part whose chat was open is remembered ([[BPR-2458]]): each
		// context keeps its own selection, so it is open again when the
		// tour's tab is back in front.
		if (!aShown) {
			TourChatLeftOpen = TourEditor->side_chat()->discussed();
			TourEditor->side_chat()->set_column_open(false);
		}
		apply_tour_drawer_content();
		if (aShown && TourChatLeftOpen && TourContent == core::tour_drawer_content::chats) {
			// As it was left: no drawer is opened for it and the keyboard
			// stays where the person put it.
			const auto thread = *std::exchange(TourChatLeftOpen, std::nullopt);
			TourChatReturning = true;
			TourEditor->side_chat()->open(thread, std::nullopt, false);
			TourChatReturning = false;
		}
		// [[BPR-2679]]. Picking a stop's new lines is said over the code,
		// and only there.
		present_tour_line_pick();
	}

	void workbench_window::apply_tour_drawer_content()
	{
		if (TourEditor == nullptr || TourHolder == nullptr || TourChats == nullptr || TourInvitation == nullptr || TrayTabs == nullptr) {
			return;
		}
		// RFC-BPR-0133 ([[BPR-2448]]). The core says what the drawer's Tour
		// tab holds: the tour's chats beside the tour's tab, the tour to
		// follow beside a file's or a report's, the author's invitation
		// while there is no tour, or, for anyone else with none, no tab.
		const auto content = core::decide_tour_drawer_content(TourKind, TourShown, tour_writing_offered());
		TourContent        = content;
		TourInvitation->setVisible(content == core::tour_drawer_content::invitation);
		if (TourEditor->parentWidget() == TourHolder) {
			TourEditor->setVisible(content == core::tour_drawer_content::follower);
		}
		// [[BPR-2458]]. Whether the drawer has a Tour tab, and whether it has
		// any other, is the core's decision for the document tab in front.
		apply_drawer_tabs();
		refresh_tour_chats();
	}

	void workbench_window::reset_review_surface()
	{
		// The drawers and the tour's chat are window state; an opened pull
		// request does not inherit the last review's.
		if (TourEditor != nullptr) {
			TourEditor->show_publication(false);
			TourEditor->side_chat()->set_column_open(false);
		}
		TourChatLeftOpen.reset();
		// [[BPR-2505]]. The owner, 2026-12-04: "When I open a new PR I would
		// like it to always start at the status on overview."
		open_drawers_on(core::decide_review_open_tabs());
	}

	void workbench_window::begin_review_open()
	{
		reset_review_surface();
	}

	void workbench_window::show_tour_chat(const bool aShown)
	{
		// RFC-BPR-0133 ([[BPR-2447]]). A part's chat is the drawer's, beside
		// the tour's tab: opened, the tab comes in front, the drawer opens if
		// it was closed and turns to Tour, and the chat is its page. Nothing
		// here changes the drawer's width.
		if (aShown && !TourChatReturning) {
			if (!TourShown) {
				open_tour_tab();
			}
			if (Drawers[1].Panel->state() != core::workbench_drawer_state::expanded) {
				if (Dispatch) {
					Dispatch(core::set_workbench_drawer_intent{ .Drawer = core::workbench_drawer::conversations, .State = core::workbench_drawer_state::expanded });
				} else {
					conversations_drawer_toggle_action()->trigger();
				}
			}
			show_tour_drawer_tab();
		}
		refresh_tour_chats();
		update_tour_chat_badge();
	}

	void workbench_window::refresh_tour_chats()
	{
		if (TourChats == nullptr || TourEditor == nullptr) {
			return;
		}
		auto* const chat  = TourEditor->side_chat();
		const auto& draft = TourEditor->shown().Draft;
		// Another pull request's tour: nothing of the last one was seen here.
		if (const auto owner = draft ? std::optional{ draft->Owner } : std::nullopt; owner != TourChatSeenFor) {
			TourChatSeenFor = owner;
			TourChatSeen.clear();
		}
		const auto plan = [this, &draft] {
			auto seen = std::vector<core::tour_chat_seen>{ };
			for (const auto& [key, count] : TourChatSeen) {
				if (const auto thread = core::tour_thread_of_key(key)) {
					seen.push_back({ .Thread = *thread, .Seen = count });
				}
			}
			return draft ? core::plan_tour_chats(*draft, TourEditor->tour_session(), TourEditor->tour_proposal(), seen) : std::vector<core::tour_chat_row>{ };
		};
		auto       planned   = plan();
		const auto discussed = chat->discussed();
		auto       noted     = false;
		for (const auto& row : planned) {
			const auto key  = core::tour_chat_key(row.Thread);
			const auto seen = TourChatSeen.find(key);
			// What a chat had said when this window first met it was read
			// before; what it says while it is the chat shown is read now.
			if (seen == TourChatSeen.end()) {
				TourChatSeen.emplace(key, row.Answered);
				noted = true;
			} else if (discussed == row.Thread && TourShown && chat->isVisible() && seen->second != row.Answered) {
				seen->second = row.Answered;
				noted        = true;
			}
		}
		if (noted) {
			planned = plan();
		}
		auto rows = std::vector<core::report_chat_row>{ };
		rows.reserve(planned.size());
		for (const auto& part : planned) {
			auto& row        = rows.emplace_back();
			row.Key          = core::tour_chat_key(part.Thread);
			row.Title        = (part.Thread.Kind == core::tour_thread_kind::tour ? tr("The whole tour")
									: part.Number == 0U                          ? tr("A stop no longer in the tour")
																				 : tr("Stop %1: %2").arg(part.Number).arg(part.Title.empty() ? tr("Untitled stop") : QString::fromStdString(part.Title)))
								   .toStdString();
			row.Path         = part.Path;
			row.First        = part.First;
			row.Last         = part.Last;
			row.Rounds       = part.Rounds;
			row.Activity     = part.Activity;
			row.Excerpt      = part.Excerpt;
			row.ExcerptAsked = part.ExcerptAsked;
		}
		TourChats->present(std::move(rows));
		const auto open = chat->column_open();
		TourChats->show_page(core::decide_tour_chats_page(open, TourChats->rows().size()));
		chat->setVisible(open);
		TourChats->setVisible(TourContent == core::tour_drawer_content::chats);
	}

	void workbench_window::update_tour_chat_badge()
	{
		if (TrayTabs == nullptr || TrayTourCount == nullptr || TourEditor == nullptr) {
			return;
		}
		const auto  parts = TourEditor->side_chat()->chat_parts();
		auto* const pill  = static_cast<drawer_count_pill*>(TrayTourCount);
		pill->set_colours(std::pair{ agent_accent(palette()), palette().color(QPalette::Active, QPalette::Window) });
		pill->set_count(parts);
		if (auto* const shown = parts != 0U ? pill : nullptr; TrayTabs->tabButton(tray_tour_tab, QTabBar::RightSide) != shown) {
			TrayTabs->setTabButton(tray_tour_tab, QTabBar::RightSide, shown);
			pill->setVisible(shown != nullptr);
		}
		TrayTabs->setAccessibleTabName(tray_tour_tab, parts == 0U ? tr("Tour") : parts == 1U ? tr("Tour, one part has a chat")
																							 : tr("Tour, %1 parts have chats").arg(parts));
		fit_tray_tabs();
	}

	auto workbench_window::compose_review_action() const noexcept -> QAction*
	{
		return ComposeReviewAction;
	}

	auto workbench_window::review_seen_action() const noexcept -> QAction*
	{
		return ReviewSeenAction;
	}

	auto workbench_window::review_seen_held() const noexcept -> bool
	{
		return HeldReviewSeen.has_value();
	}

	auto workbench_window::review_seen_button() const noexcept -> QToolButton*
	{
		return ReviewBar != nullptr && ReviewSeenAction != nullptr ? qobject_cast<QToolButton*>(ReviewBar->widgetForAction(ReviewSeenAction)) : nullptr;
	}

	auto workbench_window::comment_action() const noexcept -> QAction*
	{
		return CommentAction;
	}

	void workbench_window::publish(const application::document_tabs_projection& aProjection)
	{
		// [[BPR-2184]] (review N5). A report whose tab closed is dropped: one
		// the last projection showed and this one does not. A report just
		// opened, its tab not yet shown, stays.
		if (TabsProjection) {
			const auto has = [](const application::document_tabs_projection& aTabs, const std::string& aKey) {
				return std::ranges::any_of(aTabs.Tabs, [&aKey](const auto& aTab) { return aTab.Report == aKey; });
			};
			std::erase_if(Reports, [&](const auto& aReport) { return has(*TabsProjection, aReport.first) && !has(aProjection, aReport.first); });
		}
		TabsProjection = aProjection;
		update_go_to_line_action();
		present_document_tabs();
		// [[BPR-2639]]. A report's tab the host opened after the window left
		// Author does not stay in the strip.
		settle_feedback_report_tab();
		// [[BPR-2644]]. And the tour's, which is Author's too.
		settle_tour_tab();
		// [[BPR-2642]]. A local draft's file tab the author closed leaves no
		// file open; one published after the draft was left closes.
		settle_local_file_tab();
		// A draft gone to from a report waits for its file's tab, and so
		// does a Local comment.
		resume_pending_comment_pick();
		resume_private_note_open();
		update_older_pair_notice();
		update_comment_target();
		// [[BPR-2475]]. Under a held report the active tab is the finding's
		// file only while its draft is made: the report's chat stays shown
		// beside the report, and is placed again once the report is let go.
		if (!ReportHeld) {
			place_item_side_chat();
		}
		refresh_report_chats();
	}

	namespace {
		[[nodiscard]] auto active_tab(const std::optional<application::document_tabs_projection>& aTabs) -> std::optional<core::document_tab_id>
		{
			if (!aTabs) {
				return std::nullopt;
			}
			const auto found = std::ranges::find_if(aTabs->Tabs, &application::document_tab_entry::Active);
			return found == aTabs->Tabs.end() ? std::nullopt : std::optional{ found->Id };
		}
	} // namespace

	/// [[BPR-2337]]. The side chat was opened: it belongs to the tab it shows
	/// in. Opened where it does not show (another page in front, or no tab
	/// yet), the next tab made active, the one its opening brings up, is its.
	void workbench_window::adopt_side_chat_tab()
	{
		const auto active = active_tab(TabsProjection);
		SideChatAdopts    = !(ItemSideChat->isVisible() && active);
		SideChatTab       = SideChatAdopts ? std::nullopt : active;
	}

	/// [[BPR-2337]] (owner, attended review b64bbc23: "side chat is staying
	/// open when i switch off that tab. it should be part of that tab"). The
	/// open side chat shows only while its tab is active, keeping its chat
	/// and width while another is, and closes when its tab closes.
	void workbench_window::place_item_side_chat()
	{
		if (ItemSideChat == nullptr || !ItemSideChat->column_open()) {
			SideChatTab.reset();
			SideChatAdopts = false;
			return;
		}
		const auto active = active_tab(TabsProjection);
		if (SideChatAdopts) {
			if (active) {
				SideChatTab    = active;
				SideChatAdopts = false;
				ItemSideChat->set_tab_shown(true);
			}
			return;
		}
		if (!SideChatTab) {
			return;
		}
		const auto owner = *SideChatTab;
		if (!TabsProjection || std::ranges::none_of(TabsProjection->Tabs, [owner](const application::document_tab_entry& aTab) { return aTab.Id == owner; })) {
			SideChatTab.reset();
			ItemSideChat->set_column_open(false);
			return;
		}
		ItemSideChat->set_tab_shown(active == owner);
	}

	void workbench_window::set_document_tab_dispatch(document_tab_dispatch aDispatch)
	{
		DocumentTabDispatch = std::move(aDispatch);
		update_tab_actions();
	}

	auto workbench_window::document_tabs() const noexcept -> document_tab_strip*
	{
		return DocumentTabs;
	}

	auto workbench_window::next_tab_action() const noexcept -> QAction*
	{
		return NextTabAction;
	}

	auto workbench_window::previous_tab_action() const noexcept -> QAction*
	{
		return PreviousTabAction;
	}

	auto workbench_window::close_tab_action() const noexcept -> QAction*
	{
		return CloseTabAction;
	}

	auto workbench_window::older_pair_notice() const noexcept -> QWidget*
	{
		return OlderPairNotice;
	}

	auto workbench_window::older_pair_notice_text() const -> QString
	{
		return OlderPairText != nullptr ? OlderPairText->text() : QString{ };
	}

	auto workbench_window::show_later_threads_button() const noexcept -> QPushButton*
	{
		return ShowLaterThreads;
	}

	auto workbench_window::path_of(const core::file_identity& aFile) const -> QString
	{
		const auto* const model = Drawers[0].Panel != nullptr ? Drawers[0].Panel->contents() : nullptr;
		if (model == nullptr) {
			return { };
		}
		for (int row = 0; row < model->rowCount(); ++row) {
			const auto index = model->index(row, 0);
			if (model->file_at(index) == aFile) {
				return model->data(index, Qt::DisplayRole).toString();
			}
		}
		return { };
	}

	auto workbench_window::pair_text(const core::comparison_pair& aPair, const bool aShort) const -> QString
	{
		const auto* const line  = EpochSelectors != nullptr ? EpochSelectors->line() : nullptr;
		const auto        dates = line != nullptr ? line->dates_of(aPair.Left.Identity, aPair.Right.Identity) : std::nullopt;
		if (!dates.has_value()) {
			return QStringLiteral("update %1 → %2").arg(aPair.Left.Identity.Epoch.value()).arg(aPair.Right.Identity.Epoch.value());
		}
		// "Feb 4 → 9" when both are in one month, as the design's pill reads.
		const auto& [from, to] = *dates;
		const auto month       = from.section(QLatin1Char{ ' ' }, 0, 0);
		if (aShort && !month.isEmpty() && to.section(QLatin1Char{ ' ' }, 0, 0) == month) {
			return QStringLiteral("%1 → %2").arg(from, to.section(QLatin1Char{ ' ' }, 1));
		}
		return QStringLiteral("%1 → %2").arg(from, to);
	}

	auto workbench_window::comparing_off_current_head() const -> bool
	{
		return ComparisonSurface != nullptr && ComparisonSurface->current_context().has_value()
			&& !LeftConversationEndpointCurrent && !RightConversationEndpointCurrent;
	}

	void workbench_window::present_document_tabs()
	{
		// [[BPR-2258]]. A held report keeps the strip as it was drawn.
		if (DocumentTabs == nullptr || ReportHeld) {
			return;
		}
		auto tabs = std::vector<document_tab_presentation>{ };
		if (TabsProjection.has_value()) {
			tabs.reserve(TabsProjection->Tabs.size());
			for (const auto& entry : TabsProjection->Tabs) {
				tabs.push_back(document_tab_presentation{
					.Id            = entry.Id,
					.Path          = entry.View.File ? path_of(*entry.View.File) : QString{ },
					.OwnPair       = entry.OwnComparison ? pair_text(entry.View.Comparison, true) : QString{ },
					.Pair          = pair_text(entry.View.Comparison, false),
					.State         = entry.State,
					.Active        = entry.Active,
					.OwnComparison = entry.OwnComparison,
					.Report        = !entry.Report.empty(),
					.Tour          = entry.Tour,
					.Local         = !entry.Local.empty(),
				});
				if (!entry.Local.empty()) {
					// [[BPR-2642]]. A local draft's file: its path in the
					// worktree, and no comparison of GitHub's to name.
					tabs.back().Path = QString::fromStdString(entry.Local);
					tabs.back().Pair.clear();
					tabs.back().OwnPair.clear();
				}
				if (core::is_feedback_report(entry.Report)) {
					// [[BPR-2634]]. "Feedback on #22": Feedback's own report.
					tabs.back().Name = feedback_report_title();
					tabs.back().Path = { };
				} else if (!entry.Report.empty()) {
					const auto found = Reports.find(entry.Report);
					tabs.back().Name = found != Reports.end() && !found->second.Title.isEmpty() ? found->second.Title : tr("Report");
					tabs.back().Path = { };
				} else if (entry.Tour) {
					// RFC-BPR-0133. "Tour of #22": the pull request's number.
					tabs.back().Name = tour_tab_title();
					tabs.back().Path = { };
				}
			}
			// A tab's name is its file's, with as much of the path before it
			// as tells it apart from another tab's file of the same name.
			const auto suffix = [](const QString& aPath, const qsizetype aParts) {
				const auto parts = aPath.split(QLatin1Char{ '/' }, Qt::SkipEmptyParts);
				return parts.mid(std::max<qsizetype>(0, parts.size() - aParts)).join(QLatin1Char{ '/' });
			};
			for (auto& tab : tabs) {
				if (tab.Report || tab.Tour) {
					continue;
				}
				if (tab.Path.isEmpty()) {
					tab.Name = tr("Unlisted file");
					continue;
				}
				for (qsizetype parts = 1;; ++parts) {
					tab.Name         = suffix(tab.Path, parts);
					const auto clash = std::ranges::any_of(tabs, [&tab, &suffix, parts](const document_tab_presentation& aOther) {
						return !aOther.Path.isEmpty() && aOther.Path != tab.Path && suffix(aOther.Path, parts) == tab.Name;
					});
					if (!clash || tab.Name == tab.Path) {
						break;
					}
				}
			}
		}
		DocumentTabs->present(std::move(tabs));
		update_tab_actions();
		refresh_explain_file();
		apply_report_surface();
	}

	void workbench_window::open_report(const std::string& aKey, const agent_report_document& aReport)
	{
		// [[BPR-2331]]. Where it opens is this opening's, not the report's.
		Reports[aKey]         = aReport;
		Reports[aKey].Heading = 0U;
		// [[BPR-2218]], owner 2026-11-16: "Opening that attachment should
		// bring it to the front, like how opening a file on overview switches
		// to it." The files' strip and the report's place stand in Review
		// and Author only, so from anywhere else Review is entered first and
		// then the tab, as enter_review_at does for a file.
		const auto documentHidden = CompositionPage != nullptr
			|| (Modality != nullptr
				&& (Modality->current() == review_modality::overview || Modality->current() == review_modality::discuss));
		if (documentHidden && !showing_home()) {
			ReviewEnteredFor = overview_review_key();
			choose_modality(review_modality::review);
		}
		if (DocumentTabDispatch) {
			DocumentTabDispatch(core::open_report_tab_intent{ .Report = aKey });
		}
		apply_report_surface();
		// [[BPR-2331]]. An Agent tab summary row opens it at its first item.
		if (aReport.Heading != 0U && ReportShown && ReportView != nullptr && ReportView->document().Turn == aReport.Turn) {
			ReportView->go_to_heading(static_cast<int>(aReport.Heading));
		}
	}

	/// RFC-BPR-0128 ([[BPR-2166]]). While a report is the active tab it
	/// stands where the comparison stands, and the review bar's file controls
	/// stay where they are, off (Q9); the drawers keep their places.
	void workbench_window::hold_report(const bool aHeld)
	{
		const auto held = aHeld && ReportShown;
		if (held == ReportHeld) {
			return;
		}
		ReportHeld = held;
		if (!held) {
			present_document_tabs();
			place_item_side_chat();
			refresh_report_chats();
		}
	}

	void workbench_window::apply_report_surface()
	{
		// [[BPR-2258]]. The report stays in front while it is held.
		if (ReportHeld) {
			return;
		}
		auto key  = std::string{ };
		auto tour = false;
		if (TabsProjection) {
			for (const auto& entry : TabsProjection->Tabs) {
				if (entry.Active) {
					key  = entry.Report;
					tour = entry.Tour;
				}
			}
		}
		// [[BPR-2644]]. The tour's tab is Author's: in any other mode its
		// document does not stand, whatever the strip holds until the host
		// answers the close.
		tour = core::author_tab_stands(current_modality() == review_modality::author && author_case().has_value(), tour_writing_offered(), tour);
		// [[BPR-2634]]. Feedback's report is a report's tab whose page is
		// Feedback's own: it stands where an agent's report would, and the
		// drawer, the zoom and the review bar treat it as they treat one.
		// [[BPR-2639]]. And it is Author's: in any other mode its page does
		// not stand, whatever tab the strip still holds.
		const auto feedback = AuthorFeedbackPage != nullptr && core::feedback_report_stands(feedback_report_in_author(), feedback_tab_offered(), core::is_feedback_report(key));
		const auto found    = Reports.find(key);
		const auto report   = !feedback && !key.empty() && found != Reports.end();
		const auto shown    = report || feedback;
		if (ReportView == nullptr || ComparisonSurface == nullptr) {
			return;
		}
		if (report) {
			const auto& open = ReportView->document();
			if (open.Turn != found->second.Turn || open.Title != found->second.Title || open.Markdown != found->second.Markdown) {
				ReportView->present(found->second);
			}
		}
		// docs/design/report-card-v4: its card's row is selected while the
		// report's tab is active.
		if (AgentTab != nullptr) {
			AgentTab->mark_open_report(report ? std::optional{ found->second.Turn } : std::nullopt);
		}
		if (shown == ReportShown && tour == TourShown && feedback == FeedbackReportShown) {
			return;
		}
		// RFC-BPR-0133. The tour's tab is a document as a report is: it
		// stands where the comparison stands, the review bar's file controls
		// stay where they are, off, and both drawers keep their places.
		const auto wasDocument = ReportShown || TourShown;
		const auto document    = shown || tour;
		ReportShown            = shown;
		FeedbackReportShown    = feedback;
		// [[BPR-2642]]. A document in front stands alone; with none, Author's
		// Edit view stands in the comparison's place (the tour's own flag is
		// set just below, so this is placed from `document`).
		{
			const auto editing = !document && LocalEditHolder != nullptr && local_edit_shown();
			ComparisonSurface->setVisible(!document && !editing);
			if (LocalEditHolder != nullptr) {
				LocalEditHolder->setVisible(editing);
			}
			// [[BPR-2672]]. The Edit view's Find closes with the view.
			if (!editing && LocalDraft != nullptr && LocalDraft->edit_find()->shown()) {
				LocalDraft->edit_find()->close(false);
			}
		}
		ReportView->setVisible(report);
		if (AuthorFeedbackPage != nullptr) {
			AuthorFeedbackPage->setVisible(feedback);
		}
		// [[BPR-2643]]. The page's Find closes with the page, and Find's
		// actions and Next undecided's key follow the page in front.
		if (FeedbackFind != nullptr && !feedback) {
			FeedbackFind->close(false);
		}
		present_feedback_undecided();
		update_source_find_actions();
		// The drawer's list says whose chats it holds.
		if (ReportChats != nullptr) {
			ReportChats->set_words(feedback ? report_chats_drawer::feedback_words() : report_chats_drawer::report_words());
		}
		apply_tour_surface(tour);
		// [[BPR-2458]]. The drawer's tabs are the ones of the document now in
		// front.
		apply_drawer_tabs();
		apply_comments_drawer_content();
		// A report in front is text: the zoom commands now scale it.
		apply_code_zoom();
		if (document) {
			if (ExplainCard != nullptr) {
				ExplainCard->hide();
			}
			if (SplitStrip != nullptr) {
				SplitStrip->hide();
			}
			// One document after another: the controls are already off, and
			// what they were before the first is what comes back.
			if (wasDocument) {
				return;
			}
			ReportDisabled.clear();
			auto controls = std::vector<QWidget*>{ SeenStepButton, ReadStepButton, AcceptFileButton, ReviewControlsButton, FileAskButton, FilePositionLabel, ChangePositionLabel };
			for (auto* const action : { Navigation[0].Action, Navigation[1].Action, Navigation[2].Action, Navigation[3].Action }) {
				if (action != nullptr && ReviewBar != nullptr) {
					controls.push_back(ReviewBar->widgetForAction(action));
				}
			}
			for (auto* const control : controls) {
				if (control != nullptr) {
					ReportDisabled.emplace_back(control, control->isEnabled());
					control->setEnabled(false);
				}
			}
			return;
		}
		for (const auto& [control, enabled] : ReportDisabled) {
			if (control) {
				control->setEnabled(enabled);
			}
		}
		ReportDisabled.clear();
		refresh_explain_file();
	}

	void workbench_window::apply_comments_drawer_content()
	{
		if (ConversationPanel == nullptr) {
			return;
		}
		// The mode may have changed what the drawer stands beside.
		apply_drawer_tabs();
		const auto beside = drawer_content_now() == core::comments_drawer_content::report_chats;
		ConversationPanel->set_beside_report(beside);
		if (CommentsTools != nullptr && TrayTabs != nullptr && TrayHeader != nullptr && TrayHeader->isVisibleTo(this)) {
			CommentsTools->setVisible(TrayTabs->currentIndex() == tray_comments_tab && !beside);
		}
		refresh_report_chats();
	}

	auto workbench_window::drawer_content_now() const -> core::comments_drawer_content
	{
		// The owner: "Scrolling comments drawer for another file while on the
		// review tab feels broken because it doesn't always move from your
		// gesture with the draft open." Beside a report the drawer held the
		// comments of the file behind it, hung from a code no one saw, and a
		// scroll over them moved that hidden code. Only Review hangs them
		// beside the code; Discuss and Threads list the pull request's.
		// [[BPR-2458]]: the drawer's context is the one rule, so in Author a
		// report in front has its chats in the drawer as in Review.
		return core::decide_comments_drawer_content(core::decide_drawer_context(drawer_tab_facts_now()));
	}

	void workbench_window::set_report_chat_keys(std::function<std::string(const report_draft&)> aKeys)
	{
		ReportChatKeys = std::move(aKeys);
		refresh_report_chats();
	}

	void workbench_window::set_report_chat_dispatch(std::function<void(const std::string& aKey)> aOpen) { ReportChatDispatch = std::move(aOpen); }

	void workbench_window::present_item_chats(std::vector<core::item_chat_summary> aChats)
	{
		ItemChats = std::move(aChats);
		refresh_report_chats();
	}

	void workbench_window::home_item_side_chat(const bool aDrawer)
	{
		if (ItemSideChat == nullptr || ReportChats == nullptr || ItemChatColumn == nullptr) {
			return;
		}
		const auto there = aDrawer ? ItemSideChat->parentWidget() == ReportChats->chat_holder() : ItemSideChat->parentWidget() == ComparisonPage;
		if (there && ItemSideChat->in_drawer() == aDrawer) {
			return;
		}
		// Moving it hides it: whoever moves it opens it again. An expanded
		// chat is restored first, from where it stood.
		chat_expansion_gesture(core::chat_column::review_item, core::chat_expansion_gesture::restore);
		ItemSideChat->set_in_drawer(aDrawer);
		if (aDrawer) {
			ReportChats->hold_chat(*ItemSideChat);
		} else {
			ItemChatColumn->addWidget(ItemSideChat, 0);
		}
	}

	auto workbench_window::open_item_side_chat() -> bool
	{
		if (ItemSideChat == nullptr) {
			return false;
		}
		// The owner, 2026-11-30: "when a report is open maybe the drawer
		// should just contain the side chat sessions". Beside a report in
		// front the chat stands in the Comments drawer, which comes open on
		// Comments, and the report keeps its width; beside the code it is
		// the column it was.
		const auto drawer = drawer_content_now() == core::comments_drawer_content::report_chats && ReportChats != nullptr;
		home_item_side_chat(drawer);
		if (!drawer) {
			ItemSideChat->set_column_open(true);
			return ItemSideChat->isVisible();
		}
		if (Dispatch && Drawers[1].Panel->state() != core::workbench_drawer_state::expanded) {
			Dispatch(core::set_workbench_drawer_intent{ .Drawer = core::workbench_drawer::conversations, .State = core::workbench_drawer_state::expanded });
		}
		if (TrayTabs != nullptr && TrayTabs->currentIndex() != tray_comments_tab) {
			TrayTabs->setCurrentIndex(tray_comments_tab);
		}
		// [[BPR-2663]]. The chat page holds one chat: the Changes session's
		// gives way, and its row opens it again.
		if (ChangeSessionChat != nullptr && ChangeSessionChat->open()) {
			note_change_session_seen();
			ChangeSessionChat->set_open(false);
		}
		ReportChats->show_page(core::report_chats_page::chat);
		ItemSideChat->set_column_open(true);
		// It is the report's tab's, shown or not yet (the drawer may still be
		// opening): it shows while that tab is in front.
		SideChatTab    = active_tab(TabsProjection);
		SideChatAdopts = !SideChatTab.has_value();
		ItemSideChat->set_tab_shown(true);
		refresh_report_chats();
		return true;
	}

	void workbench_window::note_item_chat_seen()
	{
		if (ItemSideChat == nullptr) {
			return;
		}
		const auto key  = ItemSideChat->shown_key();
		const auto chat = std::ranges::find(ItemChats, key, &core::item_chat_summary::Key);
		if (!key.empty() && chat != ItemChats.end()) {
			ItemChatsSeen[key] = chat->Rounds;
		}
	}

	namespace {
		/// The finding's heading as its report reads it, without its
		/// Markdown's ticks and emphasis.
		[[nodiscard]] auto finding_title(const core::dressed_report& aReport, const std::uint32_t aOutline) -> std::string
		{
			for (const auto& section : aReport.Sections) {
				for (const auto& item : section.Items) {
					if (item.Outline == aOutline) {
						auto title = item.Heading;
						std::erase_if(title, [](const char aCharacter) { return aCharacter == '`' || aCharacter == '*'; });
						return title;
					}
				}
			}
			return { };
		}
	} // namespace

	void workbench_window::refresh_report_chats()
	{
		if (ReportChats == nullptr || ItemSideChat == nullptr) {
			return;
		}
		// What is on screen has been read.
		if (ItemSideChat->isVisible()) {
			note_item_chat_seen();
		}
		// [[BPR-2663]]. The Changes session's chat shows beside Feedback's
		// report alone; behind another tab it stays open and unseen.
		const auto* const sessionDraft = FeedbackReportShown && ChangeSessionChat != nullptr ? change_session_draft() : nullptr;
		const auto        session      = sessionDraft != nullptr;
		if (ChangeSessionChat != nullptr) {
			ChangeSessionChat->set_tab_shown(session);
			if (ChangeSessionChat->isVisible()) {
				note_change_session_seen();
			}
		}
		auto findings = std::vector<core::report_chat_finding>{ };
		auto chats    = ItemChats;
		if (FeedbackReportShown) {
			// [[BPR-2634]]. Beside Feedback's report the drawer lists its
			// items' chats, as it lists an agent's report's findings'.
			if (FeedbackSource && FeedbackOurs) {
				findings = core::feedback_chat_findings(*FeedbackSource, FeedbackShown);
				for (auto& entry : findings) {
					const auto seen = ItemChatsSeen.find(entry.Key);
					entry.Seen      = seen == ItemChatsSeen.end() ? 0U : seen->second;
				}
			}
			// [[BPR-2663]]. And, first, the session of the runs that change
			// the worktree: a row once it holds a run or one goes.
			if (session) {
				const auto seen = ItemChatsSeen.find(std::string{ core::change_session_chat_key });
				findings        = core::with_change_session(std::move(findings), seen == ItemChatsSeen.end() ? 0U : seen->second);
				chats.push_back(core::summarize_change_session(*sessionDraft, ChangeSessionRun));
			}
		} else if (ReportShown && ReportView != nullptr && ReportChatKeys) {
			for (const auto& finding : ReportView->findings()) {
				const auto request = ReportView->finding_request(finding.Outline);
				if (!request) {
					continue;
				}
				auto& entry     = findings.emplace_back();
				entry.Key       = ReportChatKeys(*request);
				entry.Title     = finding_title(ReportView->dressed(), finding.Outline);
				entry.Path      = finding.Path;
				entry.First     = finding.First;
				entry.Last      = finding.Last;
				const auto seen = ItemChatsSeen.find(entry.Key);
				entry.Seen      = seen == ItemChatsSeen.end() ? 0U : seen->second;
			}
		}
		auto rows = core::plan_report_chats(findings, chats);
		// The chat is the page while it is open in the drawer and its
		// report's tab is the one in front.
		const auto open = (ReportShown && ItemSideChat->in_drawer() && ItemSideChat->column_open() && ItemSideChat->tab_shown()) || (session && ChangeSessionChat->open());
		const auto page = core::decide_report_chats_page(open, rows.size());
		ReportChats->present(std::move(rows));
		ReportChats->show_page(page);
	}

	void workbench_window::set_explain_file_dispatch(std::function<void(const QString&)> aDispatch)
	{
		ExplainFileDispatch = std::move(aDispatch);
		refresh_explain_file();
	}

	void workbench_window::set_explain_file_offered(const bool aOffered)
	{
		ExplainFileOffered = aOffered;
		refresh_explain_file();
	}

	auto workbench_window::active_document_path() const -> QString
	{
		if (DocumentTabs == nullptr) {
			return { };
		}
		for (const auto& tab : DocumentTabs->tabs()) {
			if (tab.Active) {
				return tab.Path;
			}
		}
		return { };
	}

	void workbench_window::present_explain_file(const explain_file_progress& aProgress)
	{
		if (ExplainCard == nullptr) {
			return;
		}
		ExplainCard->present(aProgress);
		refresh_explain_file();
	}

	void workbench_window::dismiss_explain_file()
	{
		if (ExplainCard != nullptr) {
			ExplainCard->clear();
		}
		refresh_explain_file();
	}

	/// RFC-BPR-0117. The control is enabled while a press can be sent on an
	/// open file; the card shows while its file is the active tab's.
	void workbench_window::refresh_explain_file()
	{
		const auto path = active_document_path();
		refresh_ask_controls();
		if (ExplainCard != nullptr) {
			ExplainCard->setVisible(!ExplainCard->path().isEmpty() && ExplainCard->path() == path);
		}
	}

	void workbench_window::update_tab_actions()
	{
		const auto count  = TabsProjection.has_value() ? TabsProjection->Tabs.size() : 0U;
		const auto active = TabsProjection.has_value()
			&& std::ranges::any_of(TabsProjection->Tabs, &application::document_tab_entry::Active);
		const auto wired = static_cast<bool>(DocumentTabDispatch);
		if (NextTabAction != nullptr) {
			NextTabAction->setEnabled(wired && count > 1U);
			PreviousTabAction->setEnabled(wired && count > 1U);
			CloseTabAction->setEnabled(wired && active);
		}
		if (CloseTourAction != nullptr) {
			CloseTourAction->setEnabled(wired && TabsProjection.has_value() && std::ranges::any_of(TabsProjection->Tabs, &application::document_tab_entry::Tour));
		}
	}

	void workbench_window::update_older_pair_notice()
	{
		if (OlderPairNotice == nullptr || ConversationPanel == nullptr) {
			return;
		}
		const auto active    = TabsProjection.has_value()
			? std::ranges::find(TabsProjection->Tabs, true, &application::document_tab_entry::Active)
			: std::vector<application::document_tab_entry>::const_iterator{ };
		const auto hasActive = TabsProjection.has_value() && active != TabsProjection->Tabs.end() && active->View.File.has_value();
		auto       later     = std::size_t{ 0U };
		if (hasActive && comparing_off_current_head()) {
			later = ConversationPanel->current_head_thread_count(*active->View.File);
		}
		if (later == 0U) {
			OlderPairNotice->hide();
			return;
		}
		static constexpr auto words   = std::array{ "One thread is", "Two threads are", "Three threads are", "Four threads are", "Five threads are",
													"Six threads are", "Seven threads are", "Eight threads are", "Nine threads are" };
		const auto            counted = later <= words.size() ? QString::fromLatin1(words[later - 1U]) : tr("%1 threads are").arg(later);
		const auto            text    = tr("Comparing %1. %2 on later updates of this file.").arg(pair_text(active->View.Comparison, false), counted);
		if (OlderPairText->text() != text) {
			OlderPairText->setText(text);
			OlderPairText->setAccessibleDescription(text);
		}
		OlderPairNotice->show();
	}

	void workbench_window::show_later_threads()
	{
		if (!DocumentTabDispatch || !TabsProjection.has_value()) {
			return;
		}
		const auto& tabs   = TabsProjection->Tabs;
		const auto  active = std::ranges::find(tabs, true, &application::document_tab_entry::Active);
		if (active == tabs.end() || !active->View.File.has_value()) {
			return;
		}
		// A tab of this file on the window's comparison shows its threads
		// where they sit; then this tab back on the window's comparison, which
		// the reviewer asked for; and the pull request's conversation in
		// Discuss when the window's comparison is no later than this tab's.
		const auto sibling = std::ranges::find_if(tabs, [&active](const application::document_tab_entry& aTab) {
			return !aTab.Active && !aTab.OwnComparison && aTab.View.File == active->View.File;
		});
		if (sibling != tabs.end()) {
			DocumentTabDispatch(core::activate_tab_intent{ .Tab = sibling->Id });
			return;
		}
		if (active->OwnComparison) {
			DocumentTabDispatch(core::return_tab_to_window_comparison_intent{ .Tab = active->Id });
			return;
		}
		choose_modality(review_modality::discuss);
	}

	void workbench_window::update_new_comment_group()
	{
		if (NextNewCommentAction == nullptr || ConversationPanel == nullptr
			|| ConversationPanel->cards() == nullptr) {
			return;
		}
		const auto& unread = ConversationPanel->cards()->unread_conversations_in_navigation_order();
		NextNewCommentAction->setEnabled(!unread.empty());
		update_comment_steps();
		// [[BPR-1699]]. Offered while anything on the pull request is new.
		if (MarkAllCommentsRead != nullptr) {
			MarkAllCommentsRead->setEnabled(!unread.empty() && static_cast<bool>(ConversationsReadDispatch));
		}
		// A refresh may retain the drawer's visual anchor without a selected
		// file. Only standalone diff presentation falls back to that anchor.
		const auto file       = LastWorkbenchContext.has_value()
			? (Cursor.has_value() ? Cursor->File : std::nullopt)
			: (HasGithubPullRequest ? std::nullopt : conversation_anchor_file());
		const auto fileUnread = file.has_value() ? ConversationPanel->cards()->unread_thread_count(*file) : 0U;
		// [[BPR-1511]]. The file-context badges count this file; navigation
		// continues to walk unread threads across the pull request.
		if (TrayTabs != nullptr && TrayCommentsCount != nullptr) {
			const auto newCount = fileUnread + NewConversationComments;
			static_cast<drawer_count_pill*>(TrayCommentsCount)->set_count(newCount);
			// [[BPR-2458]]. Beside a report the first tab is the report's
			// chats: the comments' count is not its count.
			const auto chats = DrawerTabs.Context == core::drawer_context::report;
			// [[BPR-1684]]. Only a showing count takes room in its tab.
			if (auto* const shown = newCount != 0U && !chats ? TrayCommentsCount : nullptr; TrayTabs->tabButton(tray_comments_tab, QTabBar::RightSide) != shown) {
				TrayTabs->setTabButton(tray_comments_tab, QTabBar::RightSide, shown);
				TrayCommentsCount->setVisible(shown != nullptr);
			}
			TrayTabs->setAccessibleTabName(
				tray_comments_tab,
				chats                              ? tr("Chats")
					: NewConversationComments > 0U ? tr("Comments, %1 new file threads and %2 new comments on the pull request").arg(fileUnread).arg(NewConversationComments)
					: fileUnread == 0U             ? tr("Comments")
												   : tr("Comments, %1 with new comments in this file").arg(fileUnread == 1U ? tr("one thread") : tr("%1 threads").arg(fileUnread)));
			// The count's width and the Comments tooltip follow it.
			fit_tray_tabs();
		}
		const auto threadCount  = ConversationPanel->cards()->unread_threads_in_file_order().size();
		const auto commentCount = unread.size() - threadCount;
		auto       counts       = QStringList{ };
		if (threadCount != 0U) {
			counts.push_back(threadCount == 1U ? QStringLiteral("1 thread") : QStringLiteral("%1 threads").arg(threadCount));
		}
		if (commentCount != 0U) {
			counts.push_back(commentCount == 1U ? QStringLiteral("1 comment not on a file") : QStringLiteral("%1 comments not on a file").arg(commentCount));
		}
		NextNewCommentAction->setToolTip(
			unread.empty() ? QStringLiteral("Next new comment: nothing unread")
						   : QStringLiteral("Next new comment (%1)").arg(counts.join(QStringLiteral(", "))));
		// [[BPR-1129]]. The comments toggle carries the count of threads with a
		// post newer than what I have read, and says it to accessibility.
		if (auto* const toggle = qobject_cast<QToolButton*>(PrimaryToolbar->widgetForAction(Drawers[1].Toggle));
			toggle != nullptr) {
			set_strip_badge(*toggle, fileUnread == 0U ? QString{ } : QString::number(fileUnread));
			const auto counted = fileUnread == 0U
				? Drawers[1].Toggle->toolTip()
				: QStringLiteral("%1 %2 with new comments in this file.").arg(Drawers[1].Toggle->toolTip()).arg(fileUnread == 1U ? QStringLiteral("One thread") : QStringLiteral("%1 threads").arg(fileUnread));
			toggle->setAccessibleDescription(counted);
		}
	}

	void workbench_window::update_compose_mark()
	{
		// [[BPR-1590]]. The sheet's header names the review as its page does.
		if (ReviewSheet != nullptr && ReviewSubmissionEditor != nullptr) {
			ReviewSheet->title()->setText(ReviewSubmissionEditor->title_label()->text());
		}
		if (ComposeReviewAction == nullptr || CommentAction == nullptr) {
			return;
		}
		// [[BPR-1129]]. The mark is the review workflow's draft state, as its
		// editor was last given it; the rule for "kept" is the core's.
		const auto& shown     = ReviewSubmissionEditor != nullptr ? ReviewSubmissionEditor->shown_draft() : std::optional<core::review_submission_draft>{ };
		const auto  keptDraft = shown.has_value() && core::kept(*shown);
		const auto  key       = [this](const QAction* const aAction) {
			return presented_key(aAction);
		};
		// [[BPR-1700]]. The tooltip names the three verdicts the review
		// page offers, so the command says what it is for in every state.
		// [[BPR-1853]]. On my own pull request the page offers Comment only.
		const auto verdicts = own_pull_request_review()
			? QStringLiteral("Comment on the whole pull request. You opened it, so GitHub takes only a comment.")
			: QStringLiteral("Approve, request changes or comment on the whole pull request.");
		const auto compose  = keptDraft
			? QStringLiteral("Compose review (%1)\n%2\nA review draft is kept for this pull request.").arg(key(ComposeReviewAction), verdicts)
			: QStringLiteral("Compose review (%1)\n%2").arg(key(ComposeReviewAction), verdicts);
		ComposeReviewAction->setToolTip(compose);
		ComposeReviewAction->setStatusTip(compose);
		update_comment_target();
		present_compose_entry();
	}

	auto workbench_window::own_pull_request_review() const -> bool
	{
		// [[BPR-1853]]. The core's decision, as the review page was last given it.
		return ReviewSubmissionEditor != nullptr && ReviewSubmissionEditor->shown_projection().Controls.Authored;
	}

	void workbench_window::present_compose_entry()
	{
		if (ComposeReviewAction == nullptr || ReviewBar == nullptr) {
			return;
		}
		auto* const button = qobject_cast<QToolButton*>(ReviewBar->widgetForAction(ComposeReviewAction));
		if (button == nullptr) {
			return;
		}
		// [[BPR-1700]]. The owner, 2026-10-21: "I think the compose review
		// button is a little too subtle when there's not a active review. It
		// might be difficult for the uninitiated to find out how to approve a
		// review." With no review in progress it says what it is for, beside
		// its pencil, on the accent's edge. While a review is in progress the
		// chip before it leads, and it is the plain icon again. It only ever
		// opens the review page; the verdict is chosen there.
		const auto& shown      = ReviewSubmissionEditor != nullptr ? ReviewSubmissionEditor->shown_draft() : std::optional<core::review_submission_draft>{ };
		const auto  keptDraft  = shown.has_value() && core::kept(*shown);
		const auto  inProgress = PendingReviewComments > 0U || HeldReviewComments > 0U;
		const auto  worded     = !inProgress && ComposeReviewWords != compose_words::none;
		// The bar's presenter takes its words from the action's icon text; the
		// menus keep the command's own name. Where the bar is short of room
		// the words keep Approve, the verdict a newcomer looks for.
		// [[BPR-1853]]. On my own pull request there is nothing to approve.
		const auto own   = own_pull_request_review();
		const auto words = !worded                       ? tr("Compose review")
			: own                                        ? tr("Comment…")
			: ComposeReviewWords == compose_words::brief ? tr("Approve…")
														 : tr("Approve or comment…");
		if (ComposeReviewAction->iconText() != words) {
			ComposeReviewAction->setIconText(words);
		}
		const auto style = worded ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly;
		if (button->toolButtonStyle() != style) {
			button->setToolButtonStyle(style);
		}
		// Its name keeps the command's and, with no review in progress, holds
		// the words it shows, also when the bar is too narrow for them.
		button->setAccessibleName(inProgress ? tr("Compose review") : own ? tr("Compose review: comment")
																		  : tr("Compose review: approve or comment"));
		const auto purpose = own ? tr("Open the review page, where you comment on the whole pull request; you opened it, so GitHub takes only a comment")
								 : tr("Open the review page, where you choose Approve, Request changes or Comment for the whole pull request");
		button->setAccessibleDescription(keptDraft ? purpose + tr("; a review draft is kept for this pull request") : purpose);
		if (button->property(strip_style::mark_property).toBool() != keptDraft) {
			button->setProperty(strip_style::mark_property, keptDraft);
			button->update();
		}
		if (button->property(strip_style::lead_property).toBool() == inProgress) {
			button->setProperty(strip_style::lead_property, !inProgress);
			button->update();
		}
	}

	auto workbench_window::comment_reply_thread() const -> std::optional<std::string>
	{
		if (ConversationPanel == nullptr) {
			return std::nullopt;
		}
		auto root = ConversationPanel->view()->currentIndex();
		while (root.isValid() && root.parent().isValid()) {
			root = root.parent();
		}
		if (!root.isValid()
			|| root.data(github_conversation_model::anchor_availability_role).toInt()
				!= static_cast<int>(application::github_conversation_anchor_availability::current)) {
			return std::nullopt;
		}
		auto identity = ConversationPanel->model()->id_for_index(root);
		if (!identity.starts_with("review-thread:")) {
			return std::nullopt;
		}
		// The reviewer's choice of thread, or the thread on the line they
		// selected: outside Discuss the panel lists only that line's threads
		// while a line is selected, so its current row is one of them. A row
		// that is current only by default otherwise answers nothing.
		// [[BPR-1293]]. In Threads, as in Discuss, Comment answers the
		// thread the reviewer picked and never a selected line.
		const auto discuss = Modality != nullptr && Modality->current() == review_modality::discuss;
		if (ConversationPanel->current_is_default() && (discuss || !ConversationPanel->anchor_line().has_value())) {
			return std::nullopt;
		}
		return identity;
	}

	auto workbench_window::comment_target_text() const -> QString
	{
		if (const auto thread = comment_reply_thread(); thread.has_value()) {
			const auto author = ConversationPanel->model()->index_for_id(*thread).data(github_conversation_model::author_login_role).toString();
			return author.isEmpty() ? tr("&Reply to the selected thread…") : tr("&Reply to %1's thread…").arg(author);
		}
		const auto discuss = Modality != nullptr && Modality->current() == review_modality::discuss;
		if (!discuss && ComparisonSurface != nullptr) {
			if (const auto selection = ComparisonSurface->selection(); selection.has_value()) {
				// [[BPR-1724]]. Comment takes several selected lines on
				// one side together, and says so.
				if (const auto range = ComparisonSurface->line_draft_range(); range.has_value() && range->first.Side == range->second.Side && range->first.Line != range->second.Line) {
					return tr("Co&mment on lines %1–%2…")
						.arg(static_cast<qulonglong>(std::min(range->first.Line, range->second.Line)) + 1U)
						.arg(static_cast<qulonglong>(std::max(range->first.Line, range->second.Line)) + 1U);
				}
				return tr("Co&mment on line %1…").arg(static_cast<qulonglong>(selection->PreferredLine.Line) + 1U);
			}
		}
		return { };
	}

	auto workbench_window::comment_target_reason(const bool aDraftRequired, QString* const aShort) const -> QString
	{
		const auto say = [aShort](QString aReason, QString aWords) {
			if (aShort != nullptr) {
				*aShort = std::move(aWords);
			}
			return aReason;
		};
		const auto selection = ComparisonSurface != nullptr ? ComparisonSurface->selection() : std::nullopt;
		if (comparing_off_current_head()) {
			return say(tr("Select the pull request's current head; this tab compares an earlier update."), tr("Comments need the current head"));
		}
		if (comment_target_text().isEmpty()) {
			return say(tr("Select a current-head diff line or thread to comment."), tr("Select a line to comment on"));
		}
		// [[BPR-1212]]. A new comment on a base line is GitHub's `side: LEFT`,
		// counted in the merge base's version of the file. A reply goes to
		// its thread, wherever it was drafted from.
		// RFC-BPR-0089 M4. On a commit-filtered diff the host's core places
		// the line; its refusal is the reason, its pending answer is not one.
		// A line GitHub cannot attach a comment to still takes one: the
		// draft's warning offers where it goes instead.
		if (const auto [notice, blocks] = filtered_comment_notice(); blocks && filtered_comment_placement() && filtered_comment_placement()->Target.Refusal != core::filtered_comment_refusal::lines_pending && !filtered_comment_placement()->Unattachable.has_value()
			&& selection && filtered_comment_placement()->Selection == selection->PreferredLine) {
			return say(notice, tr("Cannot comment on this line here"));
		}
		if (selection && selection->PreferredLine.Side == core::diff_side::left && !LeftConversationEndpointCurrent && !comment_reply_thread().has_value() && !FilteredComments) {
			return say(tr("GitHub counts base lines in the merge base's version of this file, and this comparison's base is not known to match it. Comment on a right-side line, or reply to an existing thread."),
					   tr("This file's base is not GitHub's"));
		}
		const auto draftReady = ReviewEditor != nullptr
			&& (!ReviewEditor->body_editor()->isReadOnly() || ReviewEditor->reload_draft_action()->isEnabled() || ReviewEditor->reapply_draft_action()->isEnabled())
			&& ReviewEditor->shown_draft() && selection
			&& ReviewEditor->shown_draft()->Anchor == selection->PreferredLine;
		if (aDraftRequired && !draftReady && !CommentDraftUnavailable.isEmpty()) {
			return say(CommentDraftUnavailable, tr("Open Saved comments to recover"));
		}
		if (aDraftRequired && !draftReady) {
			return say(tr("No editable draft is available. Wait for the review to load, or open an active pull request with an account that can comment."), tr("No draft available"));
		}
		return { };
	}

	void workbench_window::update_comment_target()
	{
		if (CommentAction == nullptr) {
			return;
		}
		// [[BPR-1133]]. The command names what it would start, in the bar's
		// tooltip, in its arrow's menu and in the Pull Request menu.
		const auto target = comment_target_text();
		auto       words  = target;
		words.remove(QLatin1Char{ '&' });
		words.remove(QChar{ 0x2026 });
		const auto key                = presented_key(CommentAction);
		const auto reason             = comment_target_reason(true);
		const auto promotionAvailable = reason.isEmpty() && !ReviewEditor->body_editor()->isReadOnly();
		const auto promotionReason    = !reason.isEmpty() ? reason : tr("Resolve the retained draft conflict before promoting an item.");
		if (SideChat != nullptr) {
			SideChat->set_promotion_target(promotionAvailable, promotionReason);
		}
		CommentAction->setEnabled(reason.isEmpty());
		CommentAction->setText(reason.isEmpty() ? target : tr("Co&mment unavailable — %1").arg(reason));
		const auto tip = reason.isEmpty() ? QStringLiteral("%1 (%2)").arg(words, key) : tr("Comment (%1): %2").arg(key, reason);
		CommentAction->setToolTip(tip);
		CommentAction->setStatusTip(tip);
		if (ReviewBar == nullptr) {
			return;
		}
		if (auto* const button = qobject_cast<QToolButton*>(ReviewBar->widgetForAction(CommentAction)); button != nullptr) {
			button->setAccessibleName(QStringLiteral("Comment"));
			button->setAccessibleDescription(reason.isEmpty() ? QStringLiteral("%1, in the drawer beside the code, without publishing").arg(words) : reason);
		}
	}

	void workbench_window::comment_or_reply()
	{
		update_comment_target();
		if (!CommentAction->isEnabled()) {
			return;
		}
		if (const auto thread = comment_reply_thread(); thread.has_value()) {
			reply_to_thread(*thread, true);
			return;
		}
		// [[BPR-1724]]. Several selected lines take one comment on all
		// of them, through the path Return and Add comment take; it opened the
		// selected line's own draft.
		if (const auto range = ComparisonSurface != nullptr ? ComparisonSurface->line_draft_range() : std::nullopt; range.has_value() && range->first != range->second) {
			static_cast<void>(comment_on_selected_lines(false));
			return;
		}
		static_cast<void>(begin_new_comment(false));
	}

	void workbench_window::set_conversation_ask_dispatch(std::function<void(const std::string&)> aDispatch)
	{
		ConversationAskDispatch = std::move(aDispatch);
	}

	void workbench_window::set_comment_state_dispatch(workbench_comment_state_dispatch aDispatch)
	{
		CommentStateDispatch = std::move(aDispatch);
	}

	void workbench_window::present_local_comments(std::vector<local_comment_card> aComments)
	{
		if (ConversationPanel == nullptr) {
			return;
		}
		present_local_found(aComments);
		ConversationPanel->cards()->set_local_comments(std::move(aComments));
		apply_thread_marks();
		resume_private_note_open();
	}

	void workbench_window::close_drawer_composer(const bool aDiscard)
	{
		leave_drawer_draft(aDiscard);
	}

	void workbench_window::refuse_local_edit(const QString& aWhy)
	{
		if (ConversationPanel != nullptr) {
			ConversationPanel->cards()->present_comment_edit_status(aWhy, false);
		}
		refuse_comment_state(aWhy);
	}

	void workbench_window::confirm_delete_local(const std::string& aIdentity)
	{
		const auto local = conversation_cards_view::local_comment_of(aIdentity);
		if (!local.has_value() || ConversationPanel == nullptr) {
			return;
		}
		const auto& comments = ConversationPanel->cards()->local_comments();
		const auto  found    = std::ranges::find(comments, *local, &local_comment_card::Id);
		if (found == comments.end()) {
			return;
		}
		if (DeleteLocalConfirmation != nullptr) {
			DeleteLocalConfirmation->close();
		}
		// RFC-BPR-0127. Asked once, as a kept reply's discard is: it is only
		// on this computer, so nothing else has these words.
		auto* const box = new destructive_question{ *this, QStringLiteral("deleteLocalConfirmation"), found->ReplyToThread ? tr("Delete this local reply?") : tr("Delete this local comment?"),
													tr("It is only on this computer, so nothing else has these words. This cannot be undone."), tr("Delete") };
		if (found->Line.has_value()) {
			const auto context = ComparisonSurface != nullptr ? ComparisonSurface->current_context() : std::nullopt;
			const auto path    = context.has_value() ? path_of(context->Key.File) : QString{ };
			box->set_subject(path.section(QLatin1Char{ '/' }, -1), comment_lines(found->Side, *found->Line - 1U, found->FirstLine ? std::optional{ *found->FirstLine - 1U } : std::nullopt),
							 found->Body.toStdString(), aIdentity, label_marks(), ConversationPanel->cards()->code_font());
		} else {
			box->set_subject(found->Path.section(QLatin1Char{ '/' }, -1), QString{ }, found->Body.toStdString(), aIdentity, label_marks(), ConversationPanel->cards()->code_font());
		}
		DeleteLocalConfirmation = box;
		connect(box, &QDialog::accepted, this, [this, id = *local, aIdentity] {
			auto gesture     = comment_state_gesture{ };
			gesture.Action   = card_action::delete_local;
			gesture.Identity = aIdentity;
			gesture.Local    = id;
			if (CommentStateDispatch) {
				CommentStateDispatch(gesture);
			}
		});
		box->open();
	}

	void workbench_window::open_local_elsewhere(const std::string& aIdentity)
	{
		const auto local = conversation_cards_view::local_comment_of(aIdentity);
		if (!local.has_value() || ConversationPanel == nullptr) {
			return;
		}
		const auto& comments = ConversationPanel->cards()->local_comments();
		const auto  found    = std::ranges::find(comments, *local, &local_comment_card::Id);
		if (found == comments.end()) {
			return;
		}
		// RFC-BPR-0127 ("Where a Local comment can be"). Another file's
		// comment: its file, then its line, where it opens.
		const auto file = file_for_path(found->Path);
		if (!file) {
			statusBar()->showMessage(tr("That comment's file is not in this pull request now."), 6000);
			return;
		}
		PendingNoteOpen = local;
		choose_home(false);
		choose_modality(review_modality::review);
		if (Dispatch) {
			Dispatch(core::select_workbench_file_intent{ .File = *file });
		}
	}

	void workbench_window::refuse_comment_state(const QString& aWhy)
	{
		statusBar()->showMessage(aWhy, 10000);
		QAccessibleAnnouncementEvent event{ this, aWhy };
		event.setPoliteness(QAccessible::AnnouncementPoliteness::Assertive);
		QAccessible::updateAccessibility(&event);
	}

	void workbench_window::dispatch_comment_state(const card_action aAction, const std::string& aIdentity)
	{
		auto gesture     = comment_state_gesture{ };
		gesture.Action   = aAction;
		gesture.Identity = aIdentity;
		if (const auto local = conversation_cards_view::local_comment_of(aIdentity); local.has_value()) {
			gesture.Local = local;
			if (aAction == card_action::delete_local) {
				confirm_delete_local(aIdentity);
				return;
			}
			if (aAction == card_action::open_local_elsewhere) {
				open_local_elsewhere(aIdentity);
				return;
			}
			if (aAction == card_action::copy_local) {
				const auto& comments = ConversationPanel->cards()->local_comments();
				const auto  found    = std::ranges::find(comments, *local, &local_comment_card::Id);
				if (found != comments.end()) {
					if (auto* const clipboard = QGuiApplication::clipboard(); clipboard != nullptr) {
						clipboard->setText(found->Body);
					}
					statusBar()->showMessage(tr("Copied the comment."), 4000);
				}
				return;
			}
		} else if (aIdentity == "draft:unpublished") {
			if (ReviewEditor != nullptr && ReviewEditor->shown_draft().has_value()) {
				gesture.Draft = ReviewEditor->shown_draft()->Id;
			}
		} else if (aIdentity.starts_with("draft:unpublished:")) {
			auto       value = std::uint64_t{ 0U };
			const auto text  = std::string_view{ aIdentity }.substr(18);
			if (std::from_chars(text.data(), text.data() + text.size(), value).ec == std::errc{ } && value != 0U) {
				gesture.Draft = core::review_draft_id{ value };
			}
		}
		if (aAction == card_action::save_local && ReviewEditor != nullptr && ReviewEditor->shown_draft().has_value()) {
			gesture.Draft         = ReviewEditor->shown_draft()->Id;
			gesture.Body          = ReviewEditor->body_editor()->toPlainText().toStdString();
			gesture.Anchor        = ReviewEditor->shown_draft()->Anchor;
			gesture.StartLine     = ReviewEditor->shown_draft()->StartLine;
			gesture.ReplyToThread = ReviewEditor->shown_draft()->ReplyToThread;
		}
		if (CommentStateDispatch) {
			CommentStateDispatch(gesture);
		}
	}

	void workbench_window::set_conversation_addressed_dispatch(std::function<void(const std::string&)> aDispatch)
	{
		ConversationAddressedDispatch = std::move(aDispatch);
	}

	void workbench_window::set_addressed_threads(std::set<std::string> aThreads)
	{
		if (ConversationPanel != nullptr) {
			ConversationPanel->cards()->set_addressed_threads(std::move(aThreads));
		}
	}

	void workbench_window::set_what_changed_dispatch(std::function<void()> aDispatch)
	{
		WhatChangedDispatch = std::move(aDispatch);
	}

	void workbench_window::present_latest_upload(const core::latest_upload_offer& aOffer)
	{
		if (AgentTab != nullptr) {
			AgentTab->present_latest_upload(aOffer);
		}
		if (WhatChangedPullRequest == nullptr) {
			return;
		}
		// [[BPR-2251]]. Offered on the heads alone: a press reads the change,
		// and says on the Agent tab when it cannot.
		WhatChangedPullRequest->setEnabled(aOffer.State == core::latest_upload_state::offered && static_cast<bool>(WhatChangedDispatch));
	}

	auto workbench_window::open_pull_request_seen_head() const -> std::string
	{
		const auto ref  = open_queue_ref();
		const auto item = ref && QueueLanding != nullptr ? QueueLanding->item_for(*ref) : std::nullopt;
		return item ? item->Facts.SeenHead : std::string{ };
	}

	void workbench_window::open_agent_question()
	{
		show_agent(false);
		if (AgentTab != nullptr) {
			AgentTab->focus_question();
		}
	}

	auto workbench_window::compared_lines(const std::string& aPath, const core::diff_side aSide, const std::uint32_t aFirst, const std::uint32_t aLast) const
		-> std::optional<std::pair<std::uint32_t, std::vector<std::string>>>
	{
		if (ComparisonSurface == nullptr || ComparisonSurface->current_result() == nullptr || !ComparisonSurface->current_context().has_value()
			|| ComparisonSurface->current_context()->Key.File != core::file_identity_of(aPath) || aFirst == 0U || aLast < aFirst) {
			return std::nullopt;
		}
		const auto& result   = *ComparisonSurface->current_result();
		const auto& document = aSide == core::diff_side::right ? result.RightDocument : result.LeftDocument;
		if (!document.has_value() || document->Lines.empty() || aFirst > document->Lines.size()) {
			return std::nullopt;
		}
		const auto last  = std::min<std::uint32_t>(aLast, static_cast<std::uint32_t>(document->Lines.size()));
		auto       lines = core::suggestion_source_lines(*document, aFirst - 1U, last - 1U);
		if (!lines.has_value()) {
			return std::nullopt;
		}
		return std::pair{ aFirst, std::move(*lines) };
	}
}

namespace bpr::qt {
	void workbench_window::set_quick_ask(ask_menu_source aSource, ask_menu_dispatch aDispatch)
	{
		QuickAskSource = std::move(aSource);
		// A row pressed in a tab's menu acts on that tab's file: the file is
		// asked about where it is read, its tab first.
		aDispatch.Ask = [this, pressed = std::move(aDispatch.Ask)](const ask_menu_request& aRequest, const core::quick_ask_row& aRow) {
			activate_document_path(aRequest.File);
			if (pressed) {
				pressed(aRequest, aRow);
			}
		};
		aDispatch.Custom = [this, asked = std::move(aDispatch.Custom)](const ask_menu_request& aRequest) {
			activate_document_path(aRequest.File);
			if (asked) {
				asked(aRequest);
			}
		};
		QuickAskDispatch = std::move(aDispatch);
		if (ConversationPanel != nullptr) {
			if (QuickAskSource) {
				ConversationPanel->cards()->set_ask_menu_filler([this](QMenu& aMenu, const QString& aThread, const QString& aTitle) {
					auto request        = ask_request(core::quick_ask_anchor::thread);
					request.Thread      = aThread;
					request.ThreadTitle = aTitle;
					fill_quick_ask(aMenu, request);
				});
			} else {
				ConversationPanel->cards()->set_ask_menu_filler({ });
			}
		}
		refresh_ask_controls();
	}

	auto workbench_window::ask_request(const core::quick_ask_anchor aAnchor) const -> ask_menu_request
	{
		auto request = ask_menu_request{ .Anchor = aAnchor, .File = active_document_path() };
		if (aAnchor != core::quick_ask_anchor::file && ConversationPanel != nullptr) {
			const auto& open = ConversationPanel->cards()->open_identity();
			if (!open.empty()) {
				request.Thread      = QString::fromStdString(open);
				request.ThreadTitle = ConversationPanel->cards()->thread_title(open);
			}
		}
		return request;
	}

	void workbench_window::fill_quick_ask(QMenu& aMenu, const ask_menu_request& aRequest)
	{
		const auto rows = QuickAskSource ? QuickAskSource(aRequest) : std::nullopt;
		fill_ask_menu(aMenu, rows.value_or(core::quick_ask_menu{ }), aRequest, QuickAskDispatch);
	}

	/// RFC-BPR-0128. The Ask controls show while the agent's features are
	/// offered; the file's is enabled while a file is open.
	void workbench_window::refresh_ask_controls()
	{
		const auto offered = static_cast<bool>(QuickAskSource);
		if (FileAskButton != nullptr) {
			const auto* const result          = ComparisonSurface != nullptr ? ComparisonSurface->current_result().get() : nullptr;
			const auto        canAskAboutFile = offered && (!result || !result->Alignment.Key.EarlierUnavailable);
			FileAskButton->setEnabled(canAskAboutFile && !active_document_path().isEmpty());
			DocumentTabs->offer_active_tab_control(canAskAboutFile && !LocalDraftShown);
		}
		if (ReviewAskButton != nullptr) {
			ReviewAskButton->setVisible(offered && !LocalDraftShown);
			if (auto* const action = ReviewBar != nullptr ? ReviewBar->findChild<QAction*>(QStringLiteral("reviewBarAskAction")) : nullptr; action != nullptr) {
				action->setVisible(offered && !LocalDraftShown);
			}
		}
	}

	void workbench_window::activate_document_path(const QString& aPath)
	{
		if (DocumentTabs == nullptr || aPath.isEmpty() || active_document_path() == aPath || !DocumentTabDispatch) {
			return;
		}
		for (const auto& tab : DocumentTabs->tabs()) {
			if (tab.Path == aPath) {
				DocumentTabDispatch(core::activate_tab_intent{ .Tab = tab.Id });
				return;
			}
		}
	}
} // namespace bpr::qt
