/// \file
/// \brief [[BPR-2196]]. Author, the author's mode (RFC-BPR-0112 as the owner
/// reshaped it on 2026-11-15, design `local-draft-workflow-v2`).
///
/// \details Author is the fifth mode, on Command-5, offered only when the
/// viewer owns what the window shows. It holds the author's bench that the
/// accepted design moved out of Review: This update (the Changes tab) on the
/// left, the selected file or the Edit view in the centre, and a drawer that
/// opens on Workflow, the author's checklist, with the one handoff at the
/// right end of the review bar. The core decides whether Author is offered,
/// the opening mode, the handoff and the checklist
/// (`bpr/core/author_mode.hpp`); this file presents them.

#include "bpr/core/author_mode.hpp"
#include "bpr/core/author_tab.hpp"
#include "bpr/core/feedback_workflow.hpp"
#include "bpr/core/local_draft_publication.hpp"
#include "bpr/core/tour_authoring.hpp"
#include "bpr/qt/author_description_editor.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/draft_state_chip.hpp"
#include "bpr/qt/drawer_parts.hpp"
#include "bpr/qt/editor_find.hpp"
#include "bpr/qt/local_changes_panel.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/local_draft_workflow_area.hpp"
#include "bpr/qt/overview_status_drawer.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/source_search_panel.hpp"
#include "bpr/qt/view_picker.hpp"
#include "bpr/qt/workbench_strip.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "drawer_tab_bar.hpp"
#include "workbench_window_support.hpp"

#include "wrapping_row.hpp"

#include <QAction>
#include <QBoxLayout>
#include <QFileDialog>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>
#include <QToolBar>

namespace bpr::qt {
	namespace {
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

		[[nodiscard]] auto modality_of(const core::author_mode aMode) noexcept -> review_modality
		{
			switch (aMode) {
			case core::author_mode::overview: return review_modality::overview;
			case core::author_mode::review:   return review_modality::review;
			case core::author_mode::discuss:  return review_modality::discuss;
			case core::author_mode::author:   return review_modality::author;
			}
			return review_modality::review;
		}

		[[nodiscard]] auto local_linked(const local_draft_parts& aParts) -> bool
		{
			const auto& draft = aParts.projection().Draft;
			return draft && core::draft_on_github(*draft);
		}
	} // namespace

	auto workbench_window::author_case() const -> std::optional<core::author_case>
	{
		if (LocalDraftShown && LocalDraft != nullptr && LocalDraft->projection().Draft) {
			// [[BPR-2691]]. A pull request's worktree is a draft only when
			// GitHub says so (the window's read, or what the publication from
			// here linked); the core decides, from the title row's facts.
			const auto owner      = HasGithubPullRequest ? IdentityOwner.toStdString() : std::string{ };
			const auto repository = HasGithubPullRequest ? IdentityRepository.toStdString() : std::string{ };
			const auto number     = HasGithubPullRequest ? IdentityNumber.toULongLong() : 0U;
			return core::draft_author_case(
				{ .Draft = &*LocalDraft->projection().Draft, .ReadOwner = owner, .ReadRepository = repository, .ReadNumber = number, .ReadDraft = HasGithubPullRequest && IdentityDraft });
		}
		if (LocalDraftShown) {
			return std::nullopt;
		}
		return PullRequestAuthorCase;
	}

	void workbench_window::set_pull_request_author_case(const std::optional<core::author_case> aCase)
	{
		const auto key = overview_review_key();
		if (PullRequestAuthorCase == aCase && AuthorOpenedFor == key) {
			return;
		}
		PullRequestAuthorCase = aCase;
		apply_author_offer();
		// [[BPR-2689]]. A pull request opens as Settings › Review says, the
		// viewer's own included: loading one never switches to Author by
		// itself. Only "A pull request opens in Author" does, the first time
		// the pull request is known to be the viewer's (the window opened it
		// on Overview until then), unless a mode was chosen while it loaded.
		if (aCase && !LocalDraftShown && !key.isEmpty() && AuthorOpenedFor != key) {
			AuthorOpenedFor    = key;
			const auto setting = Behaviour.OpenModality == application::review_open_modality::author ? core::author_mode::author : mode_of(current_modality());
			const auto mode    = core::pull_request_opening_mode(aCase, setting);
			if (mode != mode_of(current_modality())) {
				enter_opening_modality(modality_of(mode));
				return;
			}
		}
		present_author_mode();
	}

	void workbench_window::set_author_update(author_update_offer aOffer)
	{
		AuthorUpdate = std::move(aOffer);
		if (LocalDraft != nullptr && LocalDraft->workflow() != nullptr) {
			LocalDraft->workflow()->present_update(AuthorUpdate);
		}
		present_author_mode();
	}

	auto workbench_window::start_author_update() -> bool
	{
		// [[BPR-2602]], owner 2026-12-09: "status still have a shortcut that
		// takes you to author tab and does it". The same run, by the same rule.
		if (AuthorUpdate.Target.empty() || !AuthorUpdate.Start || !author_case() || !LocalDraftShown) {
			return false;
		}
		if (current_modality() != review_modality::author) {
			choose_modality(review_modality::author);
		}
		if (AuthorTabs != nullptr && AuthorTabs->currentIndex() != author_workflow_tab) {
			AuthorTabs->setCurrentIndex(author_workflow_tab);
		}
		if (AuthorUpdate.Enabled) {
			AuthorUpdate.Start();
		}
		return true;
	}

	void workbench_window::set_author_worktree_dispatch(author_worktree_dispatch aDispatch)
	{
		WorktreeDispatch = std::move(aDispatch);
		if (WorktreeDialog != nullptr) {
			WorktreeDialog->set_dispatch(WorktreeDispatch);
		}
		apply_worktree_row_dispatch();
		present_author_ask();
	}

	void workbench_window::apply_worktree_row_dispatch()
	{
		if (LocalDraft == nullptr) {
			return;
		}
		// The row draws a button only for a gesture that goes somewhere: with
		// no host behind the window there is nothing to press.
		auto row = local_draft_worktree_dispatch{ };
		if (WorktreeDispatch.Plan && WorktreeDispatch.SetUp) {
			row.SetUp = [this] { begin_worktree_setup(); };
		}
		if (WorktreeDispatch.ChooseExisting) {
			row.ChooseExisting = [this] { choose_existing_worktree(); };
		}
		if (WorktreeDispatch.Open) {
			row.Open = [this] { open_author_worktree(); };
		}
		if ((WorktreeDispatch.Plan && WorktreeDispatch.SetUp) || WorktreeDispatch.ChooseExisting) {
			row.UseFound = [this] { use_found_worktree(); };
		}
		if (WorktreeDispatch.Update) {
			row.Update = [this] { update_author_worktree(); };
		}
		LocalDraft->workflow()->set_worktree_dispatch(std::move(row));
	}

	void workbench_window::set_author_folder_chooser(author_folder_chooser aChooser)
	{
		WorktreeFolderChooser = std::move(aChooser);
		if (WorktreeDialog != nullptr) {
			WorktreeDialog->set_folder_chooser(WorktreeFolderChooser);
		}
	}

	auto workbench_window::author_worktree_setup() const noexcept -> author_worktree_dialog*
	{
		return WorktreeDialog != nullptr && WorktreeDialog->isVisible() ? WorktreeDialog.data() : nullptr;
	}

	void workbench_window::present_author_worktree(const application::author_worktree_projection& aWorktree)
	{
		WorktreeShown = aWorktree;
		if (LocalDraft != nullptr) {
			LocalDraft->workflow()->present_worktree(WorktreeShown);
		}
		present_author_ask();
		if (WorktreeDialog != nullptr) {
			WorktreeDialog->present(WorktreeShown);
		}
		// The checklist's worktree row and its headline's number follow it.
		present_author_mode();
		// RFC-BPR-0122. A press of Address feedback waiting for this pull
		// request, and the Feedback tab's head before GitHub's branch is read.
		follow_address_feedback();
		present_address_feedback_offer();
		present_author_feedback();
	}

	void workbench_window::present_author_ask()
	{
		if (AuthorAskState == nullptr) {
			return;
		}
		const auto& offer = WorktreeShown.Offer;
		AuthorAskState->setText(author_worktree_state_text(WorktreeShown));
		AuthorAskSetUp->setVisible(offer.SetUp && static_cast<bool>(WorktreeDispatch.Plan) && static_cast<bool>(WorktreeDispatch.SetUp));
		AuthorAskUseFound->setVisible(offer.UseFound && static_cast<bool>(WorktreeDispatch.Plan) && static_cast<bool>(WorktreeDispatch.ChooseExisting));
		AuthorAskUseFound->setText(author_use_found_text(WorktreeShown));
		AuthorAskUseFound->setToolTip(author_use_found_tip(WorktreeShown));
		AuthorAskChoose->setVisible(offer.ChooseExisting && static_cast<bool>(WorktreeDispatch.ChooseExisting));
		AuthorAskOpen->setVisible(offer.Open && static_cast<bool>(WorktreeDispatch.Open));
		AuthorAskUpdate->setVisible(offer.Update && static_cast<bool>(WorktreeDispatch.Update));
		AuthorAskUpdate->setToolTip(author_update_worktree_tip(WorktreeShown));
		AuthorAskUpdate->setAccessibleDescription(AuthorAskUpdate->toolTip());
		// [[BPR-2510]]. A refusal in the danger ink; a remembered worktree
		// that no longer serves in the ordinary one.
		const auto notice  = author_worktree_notice_text(WorktreeShown);
		const auto refused = WorktreeShown.Outcome && WorktreeShown.Outcome->Refusal != core::worktree_refusal::none;
		AuthorAskReason->setText(notice);
		auto reasonPalette = palette();
		if (refused) {
			reasonPalette.setColor(QPalette::WindowText, palette().color(QPalette::Window).lightness() < 128 ? QColor{ 248, 81, 73 } : QColor{ 207, 34, 46 });
		}
		AuthorAskReason->setPalette(reasonPalette);
		AuthorAskReason->setVisible(!notice.isEmpty());
	}

	void workbench_window::choose_existing_worktree()
	{
		if (!WorktreeDispatch.ChooseExisting) {
			return;
		}
		const auto title  = tr("Choose the Folder Where the Branch Is Checked Out");
		const auto chosen = WorktreeFolderChooser ? WorktreeFolderChooser(title, QString{ }) : QFileDialog::getExistingDirectory(this, title);
		if (!chosen.isEmpty()) {
			WorktreeDispatch.ChooseExisting(chosen.toStdString());
		}
	}

	void workbench_window::use_found_worktree()
	{
		// Owner, 2026-12-08: "it finds my worktree but then it's a bunch of
		// clicks to use it". The only one found is used on this press and
		// judged as any chosen folder is; several open the dialog to choose.
		if (const auto path = author_worktree_found_at_once(WorktreeShown); path && WorktreeDispatch.ChooseExisting) {
			WorktreeDispatch.ChooseExisting(*path);
			return;
		}
		begin_worktree_setup();
	}

	void workbench_window::update_author_worktree()
	{
		// [[BPR-2633]]. The host fetches and fast-forwards; the window only asks.
		if (WorktreeDispatch.Update && WorktreeShown.Offer.Update) {
			WorktreeDispatch.Update();
		}
	}

	void workbench_window::begin_worktree_setup()
	{
		if (!WorktreeDispatch.Plan || !WorktreeDispatch.SetUp) {
			return;
		}
		if (WorktreeDialog == nullptr) {
			WorktreeDialog = new author_worktree_dialog{ this };
			WorktreeDialog->set_dispatch(WorktreeDispatch);
			WorktreeDialog->set_folder_chooser(WorktreeFolderChooser);
		}
		WorktreeDialog->begin(WorktreeShown);
		// Window-modal and not blocking: the host's answers keep arriving.
		WorktreeDialog->open();
	}

	void workbench_window::open_author_worktree()
	{
		if (WorktreeShown.Associated && WorktreeDispatch.Open) {
			WorktreeDispatch.Open(*WorktreeShown.Associated);
		}
	}

	auto workbench_window::author_tabs() const noexcept -> QTabBar*
	{
		return AuthorTabs;
	}

	auto workbench_window::author_key() const -> QString
	{
		if (LocalDraftShown && LocalDraft != nullptr && LocalDraft->projection().Draft) {
			return QStringLiteral("draft:") + QString::fromStdString(LocalDraft->projection().Draft->Id.Value);
		}
		return overview_review_key();
	}

	void workbench_window::note_mode_left_in(const review_modality aModality)
	{
		if (const auto key = author_key(); !key.isEmpty()) {
			ModeLeftIn[key] = aModality;
		}
	}

	auto workbench_window::local_opening_modality() -> review_modality
	{
		const auto key  = author_key();
		const auto left = ModeLeftIn.find(key);
		// [[BPR-2691]] changed the words of a worktree's case, not where it
		// opens: a draft shown here, on GitHub or not, opens as it did.
		const auto opening = LocalDraft != nullptr && LocalDraft->projection().Draft ? core::author_case_of({ .LocalDraft = true, .Linked = local_linked(*LocalDraft) }) : author_case();
		const auto mode    = core::opening_mode(opening, left == ModeLeftIn.end() ? std::nullopt : std::optional{ mode_of(left->second) }, core::author_mode::overview);
		return modality_of(mode);
	}

	auto workbench_window::local_code_modality() const -> review_modality
	{
		return modality_of(core::local_code_mode(mode_of(current_modality()), TourShown));
	}

	auto workbench_window::code_modality() const -> review_modality
	{
		return LocalDraftShown ? local_code_modality() : review_modality::review;
	}

	auto workbench_window::reading_code() const -> bool
	{
		if (showing_home() || CompositionPage != nullptr) {
			return false;
		}
		if (current_modality() == review_modality::review) {
			return true;
		}
		// [[BPR-2642]]. Author reads a local draft's code in its own tab.
		return LocalDraftShown && current_modality() == review_modality::author && !ReportShown && !TourShown && !local_edit_shown();
	}

	auto workbench_window::local_edit_shown() const -> bool
	{
		// Author's Edit view: the author's own worktree, in Author, with
		// Edit picked. Review is for reading again ([[BPR-2196]]).
		return LocalDraftShown && LocalDraft != nullptr && LocalDraft->author() && current_modality() == review_modality::author && ReviewViewPicker != nullptr
			&& ReviewViewPicker->view() == review_view::edit;
	}

	auto workbench_window::edit_view_in_front() const -> bool
	{
		return !ReportShown && !TourShown && LocalEditHolder != nullptr && local_edit_shown();
	}

	void workbench_window::place_document_column()
	{
		if (ComparisonSurface == nullptr) {
			return;
		}
		// A document whose tab is in front stands alone; else Author's Edit
		// view; else the comparison.
		const auto document = ReportShown || TourShown;
		const auto editing  = !document && LocalEditHolder != nullptr && local_edit_shown();
		if (LocalEditHolder != nullptr && LocalEditHolder->isVisibleTo(DocumentColumn) != editing) {
			LocalEditHolder->setVisible(editing);
		}
		if (ComparisonSurface->isVisibleTo(DocumentColumn) == (document || editing)) {
			ComparisonSurface->setVisible(!document && !editing);
		}
		// [[BPR-2677]]. The notice over the code stands aside for a document.
		present_author_source();
		// [[BPR-2684]]. So does the track: a document is no file to mark.
		if (LocalDraftShown) {
			settle_file_progress();
		}
		// [[BPR-2679]]. The picking band stands over the code alone.
		present_tour_line_pick();
		// [[BPR-2672]]. The Edit view's Find closes with the view, and Find's
		// actions follow the page in front.
		if (!editing && LocalDraft != nullptr && LocalDraft->edit_find()->shown()) {
			LocalDraft->edit_find()->close(false);
		}
		update_source_find_actions();
	}

	void workbench_window::open_local_draft_mode()
	{
		// Once per draft shown: where the core says it opens (Author, or the
		// mode it was left in).
		if (!LocalDraftShown || LocalDraft == nullptr || !LocalDraft->projection().Draft || showing_home()) {
			return;
		}
		const auto key = author_key();
		if (key == LocalOpenedFor) {
			return;
		}
		LocalOpenedFor = key;
		choose_modality(local_opening_modality());
	}

	void workbench_window::apply_author_offer()
	{
		if (Modality == nullptr) {
			return;
		}
		const auto offered = author_case().has_value();
		Modality->set_author_offered(offered);
		present_author_description_offer();
		if (!offered && Modality->current() == review_modality::author) {
			choose_modality(LocalDraftShown ? review_modality::review : review_modality::overview);
		}
		apply_strip_width();
		apply_tour_authoring();
		apply_discuss_offer();
	}

	auto workbench_window::discuss_refusal() const -> core::discuss_refusal
	{
		if (!LocalDraftShown) {
			return core::discuss_refusal::none;
		}
		// A draft not presented yet has no pull request the window knows of.
		if (LocalDraft == nullptr || !LocalDraft->projection().Draft) {
			return core::discuss_refusal::no_pull_request;
		}
		const auto owner      = HasGithubPullRequest ? IdentityOwner.toStdString() : std::string{ };
		const auto repository = HasGithubPullRequest ? IdentityRepository.toStdString() : std::string{ };
		const auto number     = HasGithubPullRequest ? IdentityNumber.toULongLong() : 0U;
		return core::discuss_refusal_of({ .Draft = &*LocalDraft->projection().Draft, .ReadOwner = owner, .ReadRepository = repository, .ReadNumber = number });
	}

	void workbench_window::apply_discuss_offer()
	{
		if (Modality == nullptr) {
			return;
		}
		const auto refusal = discuss_refusal();
		Modality->set_discuss_refusal([refusal] {
			switch (refusal) {
			case core::discuss_refusal::none:                return QString{ };
			case core::discuss_refusal::no_pull_request:     return tr("Discuss waits until the pull request exists.");
			case core::discuss_refusal::conversation_unread: return tr("Discuss waits until the pull request's conversation is read.");
			}
			return QString{ };
		}());
		if (refusal != core::discuss_refusal::none && Modality->current() == review_modality::discuss) {
			choose_modality(review_modality::review);
		}
	}

	auto workbench_window::title_identity() const -> core::title_identity
	{
		const auto draft = LocalDraftShown && LocalDraft != nullptr && LocalDraft->projection().Draft.has_value();
		if (LocalDraftShown && !draft) {
			// Shown and not presented yet: named by its own title, with no
			// chip until the draft says whether it is on GitHub.
			return { .Subject = core::window_subject::local_draft };
		}
		const auto owner      = HasGithubPullRequest ? IdentityOwner.toStdString() : std::string{ };
		const auto repository = HasGithubPullRequest ? IdentityRepository.toStdString() : std::string{ };
		const auto number     = HasGithubPullRequest ? IdentityNumber.toULongLong() : 0U;
		return core::decide_title_identity(
			{ .Draft = draft ? &*LocalDraft->projection().Draft : nullptr, .ReadOwner = owner, .ReadRepository = repository, .ReadNumber = number, .ReadDraft = HasGithubPullRequest && IdentityDraft });
	}

	auto workbench_window::titled_as_pull_request() const -> bool
	{
		if (!LocalDraftShown) {
			return true;
		}
		const auto identity = title_identity();
		return identity.Subject == core::window_subject::pull_request_worktree && identity.Read && !IdentityText.isEmpty();
	}

	auto workbench_window::progress_refusal() const -> core::progress_refusal
	{
		if (!LocalDraftShown) {
			return core::progress_refusal::none;
		}
		if (LocalDraft == nullptr || !LocalDraft->projection().Draft) {
			return core::progress_refusal::no_pull_request;
		}
		const auto owner      = HasGithubPullRequest ? IdentityOwner.toStdString() : std::string{ };
		const auto repository = HasGithubPullRequest ? IdentityRepository.toStdString() : std::string{ };
		const auto number     = HasGithubPullRequest ? IdentityNumber.toULongLong() : 0U;
		return core::progress_refusal_of({ .Draft = &*LocalDraft->projection().Draft, .ReadOwner = owner, .ReadRepository = repository, .ReadNumber = number });
	}

	auto workbench_window::worktree_progress_file() const -> std::optional<core::workbench_file_id>
	{
		const auto path = local_file_path();
		if (path.empty()) {
			return std::nullopt;
		}
		// The pull request's own rows, kept whole behind the draft.
		const auto found = std::ranges::find(PublishedFiles, path, &application::workbench_file_projection::Path);
		return found == PublishedFiles.end() ? std::nullopt : std::optional{ found->File };
	}

	auto workbench_window::file_progress() const -> core::file_progress
	{
		if (!LocalDraftShown) {
			return core::decide_file_progress({ });
		}
		const auto refusal = progress_refusal();
		const auto file    = refusal == core::progress_refusal::none ? worktree_progress_file() : std::nullopt;
		return core::decide_file_progress({ .Refusal   = refusal,
											.Worktree  = true,
											.Comparing = !ReportShown && !TourShown && !local_file_path().empty(),
											.Listed    = file.has_value(),
											.Held      = file.has_value() && HeldReceipt.has_value() && HeldReceipt->Receipt.File == *file });
	}

	void workbench_window::set_worktree_progress_dispatch(workbench_worktree_progress_dispatch aDispatch)
	{
		WorktreeProgressDispatch = std::move(aDispatch);
		settle_file_progress();
	}

	void workbench_window::settle_file_progress()
	{
		const auto decided = file_progress();
		// The track is the pull request's: in its bar on its own surface
		// and in its author's worktree, and absent from a local draft's.
		auto resized = false;
		if (ReviewBar != nullptr) {
			for (auto* const action : ReviewBar->actions()) {
				const auto name = action->objectName();
				if ((name == QLatin1String{ "reviewBarProgressGapAction" } || name == QLatin1String{ "workbenchProgressTrackAction" }) && action->isVisible() != decided.Shown) {
					action->setVisible(decided.Shown);
					resized = true;
				}
			}
		}
		if (resized) {
			apply_review_bar_width();
		}
		// Its steps read the receipt of the file in front, never another's.
		const auto  why    = QString::fromUtf8(decided.Why.data(), static_cast<qsizetype>(decided.Why.size()));
		const auto& wanted = decided.Live ? HeldReceipt : std::optional<application::file_receipt_action_projection>{ };
		if (Receipt != wanted || ProgressWhy != why) {
			Receipt     = wanted;
			ProgressWhy = why;
			update_receipt_actions();
		}
		if (!LocalDraftShown) {
			ProgressAskedFor.reset();
			ProgressAsks     = 0;
			ProgressAskAgain = false;
			return;
		}
		// Asked once per file in front: the host answers by publishing its
		// receipt. Asked again when another file's receipt replaced it, a
		// bounded number of times, so two answers can never chase each other.
		constexpr auto most = 4;
		if (decided.Ask && WorktreeProgressDispatch) {
			auto       path  = local_file_path();
			const auto first = ProgressAskedFor != std::optional{ path };
			if (first || (ProgressAskAgain && ProgressAsks < most)) {
				ProgressAsks          = first ? 1 : ProgressAsks + 1;
				ProgressAskAgain      = false;
				ProgressAskedFor      = path;
				WorktreeProgressAsked = true;
				WorktreeProgressDispatch(path);
			}
		}
	}

	void workbench_window::apply_worktree_standing()
	{
		if (!LocalDraftShown) {
			return;
		}
		update_strip_identity();
		apply_strip_width();
		present_local_overview();
		settle_file_progress();
	}

	auto workbench_window::tour_writing_offered() const -> bool
	{
		return core::tour_writing_offered(author_case());
	}

	void workbench_window::apply_tour_authoring()
	{
		// RFC-BPR-0133 ([[BPR-2449]]). Tour writing is the author's: for
		// anyone else Prepare review tour and Add tour stop are not in the
		// Pull Request menu or the code's, not greyed there.
		const auto writing = tour_writing_offered();
		if (PrepareTourAction != nullptr && PrepareTourAction->isVisible() != writing) {
			PrepareTourAction->setVisible(writing);
		}
		if (AddTourStopAction != nullptr && AddTourStopAction->isVisible() != writing) {
			AddTourStopAction->setVisible(writing);
			if (writing && PrepareTourAction != nullptr) {
				AddTourStopAction->setEnabled(PrepareTourAction->isEnabled());
			}
		}
		if (TourEditor != nullptr) {
			TourEditor->set_writing_offered(writing);
		}
		// A tour's tab left in the strip once its writing is no longer
		// offered (the pull request closed) closes: the tour is followed.
		settle_tour_tab();
		refresh_overview_tour();
	}

	void workbench_window::settle_tour_tab()
	{
		// [[BPR-2644]]. The owner, 2026-12-16, rejecting the tour's tab on
		// its second look: "The tour tab closes but tour tab stays open in
		// review and discuss when it should be author only." It is Author's,
		// as Feedback's report is ([[BPR-2639]]), by the same decision.
		settle_author_tab(author_document::tour);
	}

	void workbench_window::settle_author_tab(const author_document aDocument)
	{
		const auto feedback = aDocument == author_document::feedback_report;
		auto&      keeping  = feedback ? FeedbackReportKeeping : TourTabKeeping;
		if (keeping.Settling) {
			return;
		}
		const auto        is    = [feedback](const application::document_tab_entry& aTab) { return feedback ? core::is_feedback_report(aTab.Report) : aTab.Tour; };
		const auto* const entry = [&]() -> const application::document_tab_entry* {
			if (!TabsProjection) {
				return nullptr;
			}
			const auto found = std::ranges::find_if(TabsProjection->Tabs, is);
			return found == TabsProjection->Tabs.end() ? nullptr : &*found;
		}();
		const auto tab = entry != nullptr ? std::optional{ entry->Id } : std::nullopt;
		// A close already sent stands until the host publishes it: the tab
		// it names is as good as gone, and it is not asked for twice.
		if (keeping.Closing && tab != keeping.Closing) {
			keeping.Closing.reset();
		}
		const auto key  = author_key();
		const auto open = tab.has_value() && tab != keeping.Closing;
		// Kept for the pull request or draft the window showed when Author
		// was left; another one owes nothing.
		const auto kept = keeping.Kept && keeping.KeptFor == key;
		// [[BPR-2643]]. A document can stand behind the code it cited; it is
		// then left, and comes back, behind it. [[BPR-2644]]. And where it
		// stood among the code's tabs.
		const auto behind = open && !entry->Active;
		auto       place  = std::optional<core::document_tab_place>{ };
		if (open) {
			auto strip = std::vector<core::document_tab_slot>{ };
			strip.reserve(TabsProjection->Tabs.size());
			for (const auto& each : TabsProjection->Tabs) {
				strip.push_back({ .Id = each.Id, .Code = !each.Tour && each.Report.empty() });
			}
			place = core::document_tab_place_of(strip, *tab);
		}
		const auto decision = core::decide_author_tab({ .Author     = current_modality() == review_modality::author && author_case().has_value(),
														.Offered    = feedback ? feedback_tab_offered() : tour_writing_offered(),
														.Open       = open,
														.Kept       = kept,
														.Behind     = behind,
														.KeptBehind = kept && keeping.KeptBehind,
														.Place      = place,
														.KeptPlace  = kept ? keeping.KeptPlace : std::nullopt });
		keeping.Kept        = decision.Kept;
		keeping.KeptFor     = decision.Kept ? key : QString{ };
		keeping.KeptBehind  = decision.Kept && decision.Behind;
		keeping.KeptPlace   = decision.Kept ? decision.Place : std::nullopt;
		keeping.Settling    = true;
		if (DocumentTabDispatch) {
			switch (decision.Step) {
			case core::author_tab_step::none: break;
			case core::author_tab_step::close:
				keeping.Closing = tab;
				DocumentTabDispatch(core::close_tab_intent{ .Tab = *tab });
				break;
			case core::author_tab_step::open:
				keeping.Closing.reset();
				if (feedback) {
					DocumentTabDispatch(core::open_report_tab_intent{ .Report = std::string{ core::feedback_report_key }, .Front = !decision.Behind, .Place = decision.Place });
				} else {
					DocumentTabDispatch(core::open_tour_tab_intent{ .Front = !decision.Behind, .Place = decision.Place });
				}
				break;
			}
		}
		keeping.Settling = false;
		// The page itself stands in Author alone, whatever the strip holds
		// until the host answers.
		apply_report_surface();
	}

	void workbench_window::build_author_slots()
	{
		if (TrayHeader == nullptr || TrayPages == nullptr || LocalDraft == nullptr) {
			return;
		}
		// The drawer: a header of its own over the tray's pages, shown in
		// Author in place of the tray's.
		auto* const shell = TrayHeader->parentWidget();
		AuthorHeader      = new QWidget{ shell };
		AuthorHeader->setObjectName(QStringLiteral("workbenchAuthorHeader"));
		auto* const headerRow = new QHBoxLayout{ AuthorHeader };
		headerRow->setContentsMargins(TrayHeader->contentsMargins());
		auto* const tabs = new tray_tab_bar{ AuthorHeader };
		tabs->setObjectName(QStringLiteral("workbenchAuthorTabs"));
		tabs->setAccessibleName(QStringLiteral("Author drawer"));
		configure_drawer_tabs(*tabs);
		// [[BPR-2653]]. Workflow and Agent. The owner, 2026-12-16, of the Tour
		// and Feedback tabs this row had: "I'm not sure that the tour drawer
		// tab or feedback drawer tab justify their existence anymore. Both
		// could just be opened from a button in workflow I think." Workflow's
		// Review tour and Feedback rows open them.
		tabs->addTab(tr("Workflow"));
		tabs->addTab(drawer_icon(drawer_glyph::agent, palette()), tr("Agent"));
		tabs->setTabToolTip(author_workflow_tab, tr("Your checklist before the handoff: the workflow's steps, your tour, the pull request's feedback and getting it all onto GitHub."));
		tabs->setTabToolTip(author_agent_tab, tr("Agent conversations. Nothing here is published."));
		AuthorTabs = tabs;
		headerRow->addWidget(tabs, 0, Qt::AlignBottom | Qt::AlignLeft);
		headerRow->addStretch(1);
		AuthorHeader->hide();
		if (auto* const column = qobject_cast<QBoxLayout*>(shell->layout()); column != nullptr) {
			column->insertWidget(column->indexOf(TrayHeader) + 1, AuthorHeader);
		}
		AuthorWorkflowHolder = new QWidget{ shell };
		AuthorWorkflowHolder->setObjectName(QStringLiteral("workbenchAuthorWorkflow"));
		auto* const holding = new QVBoxLayout{ AuthorWorkflowHolder };
		holding->setContentsMargins(0, 0, 0, 0);
		holding->setSpacing(0);
		// [[BPR-2280]]. A pull request's description, above its checklist:
		// the author reads it, edits it and saves it here.
		AuthorDescription = new author_description_editor{ AuthorWorkflowHolder };
		AuthorDescription->hide();
		holding->addWidget(AuthorDescription);
		holding->addWidget(LocalDraft->workflow_page(), 1);

		LocalDraft->workflow_page()->show();
		TrayPages->addWidget(AuthorWorkflowHolder);
		connect(tabs, &QTabBar::currentChanged, this, [this](const int aIndex) {
			if (AuthorApplying || current_modality() != review_modality::author) {
				return;
			}
			show_author_tab(aIndex);
			remember_author_mode();
		});
		// A tray tab chosen another way (Command-I's Agent) shows in
		// Author's tabs: `remember_code_drawer_tab`, from the tray's one
		// change handler ([[BPR-2458]]).

		// The left drawer: without a worktree, This update is the one ask.
		if (FileSearchTabs != nullptr) {
			AuthorAskPage = new QWidget{ FileSearchTabs };
			AuthorAskPage->setObjectName(QStringLiteral("workbenchAuthorAsk"));
			auto* const ask = new QVBoxLayout{ AuthorAskPage };
			ask->setContentsMargins(12, 12, 12, 12);
			ask->setSpacing(10);
			auto* const words = new QLabel{ tr("Author works in a folder where this pull request's branch is checked out. Once it has one, This update shows what would go."), AuthorAskPage };
			words->setObjectName(QStringLiteral("workbenchAuthorAskText"));
			words->setWordWrap(true);
			ask->addWidget(words);
			// [[BPR-2460]]. The same state, offer and reason as the Workflow
			// tab's worktree row.
			AuthorAskState = new QLabel{ AuthorAskPage };
			AuthorAskState->setObjectName(QStringLiteral("workbenchAuthorAskState"));
			AuthorAskState->setWordWrap(true);
			auto stateFont = AuthorAskState->font();
			stateFont.setWeight(QFont::DemiBold);
			AuthorAskState->setFont(stateFont);
			ask->addWidget(AuthorAskState);
			auto* const choices = new detail::wrapping_row{ nullptr, 6, 6 };
			const auto  choice  = [this, choices](const QString& aText, const QString& aName, const QString& aTip, void (workbench_window::*aDo)()) {
				auto* const control = new QPushButton{ aText, AuthorAskPage };
				control->setObjectName(aName);
				control->setToolTip(aTip);
				control->hide();
				connect(control, &QPushButton::clicked, this, aDo);
				choices->addWidget(control);
				return control;
			};
			AuthorAskUpdate   = choice(tr("Fetch and Update"), QStringLiteral("workbenchAuthorUpdateWorktree"), QString{ }, &workbench_window::update_author_worktree);
			AuthorAskOpen     = choice(tr("Open Worktree"), QStringLiteral("workbenchAuthorOpenWorktree"), tr("Open the worktree set up for this pull request, to work on it."),
									   &workbench_window::open_author_worktree);
			AuthorAskUseFound = choice(author_use_found_text(WorktreeShown), QStringLiteral("workbenchAuthorUseFoundWorktree"), author_use_found_tip(WorktreeShown),
									   &workbench_window::use_found_worktree);
			AuthorAskSetUp    = choice(tr("Set Up a Worktree…"), QStringLiteral("workbenchAuthorSetUpWorktree"),
									   tr("Fetch this pull request's branch into a clone you have, and add a worktree on it."), &workbench_window::begin_worktree_setup);
			AuthorAskChoose   = choice(tr("Choose Existing…"), QStringLiteral("workbenchAuthorChooseWorktree"), tr("A folder where this pull request's branch is already checked out."),
									   &workbench_window::choose_existing_worktree);
			ask->addLayout(choices);
			AuthorAskReason = new QLabel{ AuthorAskPage };
			AuthorAskReason->setObjectName(QStringLiteral("workbenchAuthorAskReason"));
			AuthorAskReason->setWordWrap(true);
			AuthorAskReason->setTextFormat(Qt::PlainText);
			AuthorAskReason->setTextInteractionFlags(Qt::TextSelectableByMouse);
			AuthorAskReason->hide();
			ask->addWidget(AuthorAskReason);
			ask->addStretch(1);
			const auto tab = FileSearchTabs->addTab(AuthorAskPage, tr("This update"));
			FileSearchTabs->setTabVisible(tab, false);
			present_author_ask();
		}
		apply_worktree_row_dispatch();
		// RFC-BPR-0133. The Review tour row: the tour's tab.
		LocalDraft->workflow()->set_tour_dispatch([this] { open_tour_tab(core::tour_entry_point::workflow_row); });
		// [[BPR-2653]]. The Feedback row: Feedback's report.
		LocalDraft->workflow()->set_feedback_dispatch([this] { open_feedback_report(); });
		LocalDraft->HandedOff = [this](const core::author_handoff aHandoff) {
			if (aHandoff == core::author_handoff::ready_for_review && DraftStateDispatch && DraftStateOffer == std::optional{ core::draft_state_change::ready_for_review }) {
				DraftStateDispatch(core::draft_state_change::ready_for_review);
			} else if (aHandoff == core::author_handoff::publish_update && LocalDraft->local_changes()->push_button()->isEnabled()) {
				// RFC-BPR-0124's replies are not built: the update is the push.
				LocalDraft->local_changes()->push_button()->click();
			}
		};
		// RFC-BPR-0122 ([[BPR-2105]]). Feedback and Address feedback.
		build_author_feedback_page();
	}

	void workbench_window::set_author_description_editable(const bool aEditable)
	{
		AuthorDescriptionEditable = aEditable;
		present_author_description_offer();
	}

	void workbench_window::present_author_description_offer()
	{
		// A local draft's description is its own (Workflow's publication);
		// this one is the pull request's on GitHub.
		const auto offered = AuthorDescriptionEditable && !LocalDraftShown;
		if (AuthorDescription != nullptr) {
			AuthorDescription->set_editable(offered);
			AuthorDescription->setVisible(!LocalDraftShown && author_case().has_value());
		}
	}

	void workbench_window::show_author_tab(const int aIndex)
	{
		if (TrayPages == nullptr || TrayTabs == nullptr) {
			return;
		}
		// [[BPR-2458]]. Beside a report or the tour's tab the drawer has that
		// document's one tab: Author's own row keeps the tab it is on, and
		// shows it when a file's tab is in front again.
		if (DrawerTabs.Context != core::drawer_context::code) {
			return;
		}
		AuthorApplying = true;
		if (aIndex == author_workflow_tab) {
			TrayPages->setCurrentWidget(AuthorWorkflowHolder);
			if (CommentsTools != nullptr) {
				CommentsTools->hide();
			}
		} else {
			// [[BPR-2653]]. The row's only other tab: the tray's Agent page.
			if (TrayTabs->currentIndex() != tray_findings_tab) {
				TrayTabs->setCurrentIndex(tray_findings_tab);
			}
			TrayPages->setCurrentIndex(tray_findings_tab);
		}
		AuthorApplying = false;
	}

	void workbench_window::show_tour_drawer_tab()
	{
		// The drawer's Tour tab. It is a person's gesture (a chat's toggle,
		// Start tour, a stop gone to): beside a report, which has no Tour tab,
		// a file's tab comes in front with the tour to follow ([[BPR-2458]]).
		// [[BPR-2653]]. Author's own row has none: the core remembers the tab
		// for Review and nothing turns (`follow_tour` goes there first).
		request_drawer_tab(core::drawer_tab::tour, core::drawer_tab_ask::gesture);
	}

	void workbench_window::remember_author_mode()
	{
		const auto key = author_key();
		if (key.isEmpty() || AuthorTabs == nullptr) {
			return;
		}
		auto& memory = AuthorMemory[key];
		memory.Tab   = AuthorTabs->currentIndex();
		if (ReviewViewPicker != nullptr) {
			memory.View = ReviewViewPicker->view();
		}
		if (LocalDraft != nullptr && LocalDraft->local_projection().Active) {
			memory.Comparison = LocalDraft->local_projection().Comparison;
			memory.File       = LocalDraft->local_projection().File ? LocalDraft->local_projection().File->Path : std::string{ };
		}
	}

	void workbench_window::enter_author_mode()
	{
		// The drawers Author needs: This update on the left, Workflow on the right.
		// [[BPR-2645]]. A local draft's drawers are the window's own: the core
		// does not see them, and a core left in a pull request's Overview
		// would refuse to open them.
		if (LocalDraftShown) {
			DrawerStates.Files         = core::workbench_drawer_state::expanded;
			DrawerStates.Conversations = core::workbench_drawer_state::expanded;
			LocalHiddenDrawers.reset();
			apply_drawer_layout();
		} else if (Dispatch) {
			Dispatch(core::set_workbench_drawer_intent{ .Drawer = core::workbench_drawer::files, .State = core::workbench_drawer_state::expanded });
			Dispatch(core::set_workbench_drawer_intent{ .Drawer = core::workbench_drawer::conversations, .State = core::workbench_drawer_state::expanded });
		}
		const auto key    = author_key();
		const auto found  = AuthorMemory.find(key);
		const auto memory = found == AuthorMemory.end() ? std::optional<author_memory>{ } : std::optional{ found->second };
		if (AuthorTabs != nullptr) {
			const auto blocker = QSignalBlocker{ AuthorTabs };
			// The first entry opens the drawer on Workflow; later ones where it was.
			AuthorTabs->setCurrentIndex(memory ? memory->Tab : author_workflow_tab);
		}
		if (memory && LocalDraft != nullptr && LocalDraft->local_projection().Active) {
			const auto& local = LocalDraft->local_projection();
			if (memory->Comparison && local.Comparison != *memory->Comparison) {
				if (auto* const pick = LocalDraft->local_changes()->pick(*memory->Comparison); pick != nullptr) {
					pick->click();
				}
			}
			if (memory->View) {
				pick_author_view(*memory->View);
			}
			if (!memory->File.empty() && (!local.File || local.File->Path != memory->File)) {
				static_cast<void>(LocalDraft->local_changes()->select_file(memory->File));
			}
		} else {
			pick_author_file();
		}
	}

	void workbench_window::pick_author_file()
	{
		// Once per draft, the first time This update can show a file: the
		// first that would go. With nothing uncommitted, This update is the
		// whole pull request, so the first screen is the proposed diff.
		if (LocalDraft == nullptr || !LocalDraft->local_projection().Active || LocalDraft->local_projection().File) {
			return;
		}
		const auto key = author_key();
		if (AuthorPicking || key.isEmpty() || key == AuthorFilePickedFor || AuthorMemory.contains(key)) {
			return;
		}
		// A pick answers synchronously with another projection: it must not re-enter.
		AuthorPicking     = true;
		const auto& local = LocalDraft->local_projection();
		if (AuthorComparisonPickedFor != key && local.Comparison == core::local_comparison::uncommitted && local.Status.Staged.empty() && local.Status.Unstaged.empty()
			&& !local.WholePullRequest.empty()) {
			AuthorComparisonPickedFor = key;
			if (auto* const pick = LocalDraft->local_changes()->pick(core::local_comparison::whole_pull_request); pick != nullptr && pick->isEnabled()) {
				// The file is picked when the whole pull request's list arrives.
				pick->click();
				AuthorPicking = false;
				return;
			}
		}
		// Picked once a file is listed to pick; until then, the next projection tries again.
		if (LocalDraft->local_changes()->select_file({ })) {
			AuthorFilePickedFor = key;
			// A file being changed opens in Edit; the whole pull request's
			// keeps the comparison.
			if (LocalDraft->local_projection().Comparison == core::local_comparison::uncommitted) {
				pick_author_view(review_view::edit);
			}
		}
		AuthorPicking = false;
	}

	void workbench_window::pick_author_view(const review_view aView)
	{
		QTimer::singleShot(0, this, [this, aView] {
			if (!AuthorShown || ReviewViewPicker == nullptr || ReviewViewPicker->view() == aView) {
				return;
			}
			if (auto* const segment = ReviewViewPicker->segment(aView); segment != nullptr && segment->isEnabled() && segment->isVisible()) {
				segment->click();
			}
		});
	}

	void workbench_window::present_author_mode()
	{
		if (LocalDraft == nullptr) {
			return;
		}
		const auto shownCase = author_case();
		if (!shownCase) {
			return;
		}
		const auto  local     = LocalDraftShown && LocalDraft->projection().Draft.has_value();
		const auto& view      = LocalDraft->projection();
		const auto  external  = local && view.Draft->Workflow && view.Draft->Workflow->Publisher == core::workflow_publisher::external;
		auto        presented = local_draft_author_mode{
			.Case    = *shownCase,
			.Handoff = core::author_handoff_of(*shownCase, external ? core::workflow_publisher::external : core::workflow_publisher::built_in),
		};
		// [[BPR-2629]]. The push as it runs, or how the last one ended.
		const auto& changes    = LocalDraft->local_projection();
		const auto  pushFailed = changes.Failure && changes.Failure->Operation == application::local_changes_operation::pushing;
		const auto  pushRun    = changes.Running == application::local_changes_operation::pushing ? core::push_run::running : pushFailed ? core::push_run::stopped
																																		 : core::push_run::none;
		// [[BPR-2460]]. A pull request read from GitHub is on GitHub by its
		// number, on whichever host; with no draft its worktree row waits.
		const auto pullRequest = !LocalDraftShown && WorktreeShown.PullRequest ? WorktreeShown.PullRequest->Number : std::uint64_t{ 0U };
		presented.Checklist    = core::decide_author_checklist({ .Case          = *shownCase,
																 .Draft         = local ? &*view.Draft : nullptr,
																 .Branch        = view.Publishing.Branch,
																 .Publication   = { .AccountAvailable = view.Publishing.AccountAvailable,
																					.Checked          = view.Publishing.Checked,
																					.Creating         = view.Publishing.Creating,
																					.Planned          = !view.Publishing.Digest.empty(),
																					.Refusal          = view.Publishing.Refusal,
																					.OpenAlready      = view.Publishing.Existing ? view.Publishing.Existing->Number : std::uint64_t{ 0U } },
																 .PullRequest   = pullRequest,
																 .WorktreeSetUp = !local && WorktreeShown.Associated.has_value(),
																 .Push          = local && changes.Active ? std::optional{ changes.Push } : std::nullopt,
																 .PushAhead     = changes.Hosted.Observed ? changes.Hosted.Ahead : 0U,
																 .PushRun       = local && changes.Active ? pushRun : core::push_run::none,
																 // [[BPR-2602]]. The host offers the update only in the author's own worktree.
																 .UpdateTarget  = local && !AuthorUpdate.Target.empty() ? std::optional{ AuthorUpdate.Target } : std::nullopt,
																 .UpdateRunning = AuthorUpdate.Running });
		// RFC-BPR-0133 ([[BPR-2449]]). The Review tour row, under Prepare:
		// Author always shows one way to the tour's tab.
		if (TourEditor != nullptr) {
			const auto& tour    = TourEditor->shown();
			presented.Tour      = core::decide_tour_workflow_row(tour.Loading ? nullptr : tour.Draft.get(), shownCase);
			presented.Checklist = core::with_tour_row(std::move(presented.Checklist), presented.Tour);
		}
		// [[BPR-2653]]. The Feedback row, at the head of what is on GitHub:
		// what Author's Feedback tab said, and the one way to the report.
		presented.Feedback  = feedback_row_view();
		presented.Checklist = core::with_feedback_row(std::move(presented.Checklist), presented.Feedback.Row);
		switch (presented.Handoff) {
		case core::author_handoff::ready_for_review:
			presented.HandoffEnabled = DraftStateOffer == std::optional{ core::draft_state_change::ready_for_review };
			break;
		case core::author_handoff::publish_update:
			presented.HandoffEnabled = local && LocalDraft->local_projection().Active && LocalDraft->local_changes()->push_button()->isEnabled();
			break;
		case core::author_handoff::create_draft_pull_request:
		case core::author_handoff::hand_off_plan:
			break;
		}
		if (presented.Case == LocalDraft->author_mode().Case && presented.Handoff == LocalDraft->author_mode().Handoff && presented.HandoffEnabled == LocalDraft->author_mode().HandoffEnabled
			&& presented.Checklist == LocalDraft->author_mode().Checklist && presented.Tour == LocalDraft->author_mode().Tour && presented.Feedback == LocalDraft->author_mode().Feedback) {
			return;
		}
		LocalDraft->present_author_mode(presented);
	}

	void workbench_window::apply_author_surface()
	{
		if (LocalDraft == nullptr || AuthorTabs == nullptr || AuthorApplying) {
			return;
		}
		AuthorApplying       = true;
		const auto authoring = current_modality() == review_modality::author && author_case().has_value() && !showing_home();
		const auto author    = authoring && LocalDraftShown && LocalDraft->author();
		AuthorShown          = authoring;
		// The bar's right end: the one handoff, in Author only. On a pull
		// request the review's own controls (Compose review and its chip)
		// step aside: the author does not submit a review of their own work.
		// [[BPR-2684]]. Seen, Read and Accept stay. The owner, 2026-12-18, of
		// their own pull request: "my accept and read States for each file
		// and controls seem to be completely missing." They are private
		// progress through the files, the author's as much as a reviewer's
		// (`settle_file_progress`).
		// The handoff now shares the bar with the track, so the bar is fitted
		// again whenever what it holds changes: its yields make the room.
		auto refit = false;
		if (LocalBarTrailingAction != nullptr && LocalBarTrailingAction->isVisible() != authoring) {
			LocalBarTrailingAction->setVisible(authoring);
			refit = true;
		}
		if (!LocalDraftShown && ReviewBar != nullptr) {
			if (ComposeReviewAction != nullptr && ComposeReviewAction->isVisible() == authoring) {
				ComposeReviewAction->setVisible(!authoring);
				refit = true;
			}
			if (ReviewChipAction != nullptr && authoring) {
				ReviewChipAction->setVisible(false);
			} else if (ReviewChipAction != nullptr && !authoring) {
				update_review_chip();
			}
			// [[BPR-2503]]. The review bar's Seen is the reviewer's too.
			present_review_seen();
		}
		if (refit) {
			apply_review_bar_width();
		}
		// The left drawer's tabs, as the core decides them ([[BPR-2642]]):
		// Author has Files and Search beside This update. The owner,
		// 2026-12-15: "I also seemingly don't have files or search in author
		// anymore."
		if (FileSearchTabs != nullptr) {
			const auto changes = local_changes_tab();
			const auto ask     = AuthorAskPage == nullptr ? -1 : FileSearchTabs->indexOf(AuthorAskPage);
			const auto search  = SearchPanel == nullptr ? -1 : FileSearchTabs->indexOf(SearchPanel);
			if (changes >= 0) {
				FileSearchTabs->setTabText(changes, tr("This update"));
				FileSearchTabs->setTabToolTip(changes, tr("The files that would go: stage, commit and push."));
			}
			const auto tabs  = core::decide_left_drawer_tabs({ .Authoring = authoring, .Draft = LocalDraftShown, .AuthorGit = author });
			const auto tabOf = [&](const int aIndex) {
				return aIndex == changes ? core::left_drawer_tab::this_update : aIndex == ask ? core::left_drawer_tab::worktree
					: aIndex == search                                                        ? core::left_drawer_tab::search
																							  : core::left_drawer_tab::files;
			};
			const auto indexOf = [&](const core::left_drawer_tab aTab) {
				switch (aTab) {
				case core::left_drawer_tab::files:       return 0;
				case core::left_drawer_tab::search:      return search;
				case core::left_drawer_tab::this_update: return changes;
				case core::left_drawer_tab::worktree:    return ask;
				}
				return 0;
			};
			const auto shown = [&](const int aIndex) { return aIndex >= 0 && tabs.holds(tabOf(aIndex)); };
			// The mode's own tab comes in front when Author's tabs change
			// (Author entered, the author's worktree read) and whenever the
			// tab in front is one the mode does not have. Inside Author the
			// author's pick of Files or Search stays.
			const auto entered = authoring && LeftTabsApplied != std::optional{ tabs };
			LeftTabsApplied    = authoring ? std::optional{ tabs } : std::nullopt;
			const auto wanted  = indexOf(tabs.Entry);
			const auto current = FileSearchTabs->currentIndex();
			// Owner, 2026-12-08: "the left drawer defaults to search for some
			// reason". Hiding the tab in front makes Qt bring its neighbour
			// forward, which is Search, and that is a search's gesture too.
			// The wanted tab is shown and brought forward first; only then
			// are the others hidden.
			if (wanted >= 0 && current != wanted && (entered || !shown(current))) {
				FileSearchTabs->setTabVisible(wanted, true);
				FileSearchTabs->setCurrentIndex(wanted);
			}
			for (auto index = 0; index < FileSearchTabs->count(); ++index) {
				FileSearchTabs->setTabVisible(index, shown(index));
			}
		}
		AuthorApplying = false;
		// The drawer: Author's own tabs over the tray's pages beside the
		// code; beside a report or the tour's tab, that document's one tab
		// in the tray's header ([[BPR-2458]]).
		apply_drawer_tabs();
		if (authoring && DrawerTabs.Context == core::drawer_context::code) {
			show_author_tab(AuthorTabs->currentIndex());
		} else if (TrayPages != nullptr && TrayTabs != nullptr && TrayPages->currentWidget() == AuthorWorkflowHolder) {
			present_tray_tab(TrayTabs->currentIndex());
		}
		present_author_description_offer();
		// [[BPR-2639]]. Feedback's report is Author's: its tab leaves the
		// strip with the mode and is back with it.
		settle_feedback_report_tab();
		// [[BPR-2644]]. And so is the tour's.
		settle_tour_tab();
		present_author_feedback();
		present_address_feedback_offer();
		// Overview: a local draft has no Status tab until its pull request exists.
		if (OverviewPage != nullptr && OverviewPage->status_drawer() != nullptr) {
			const auto unlinked = LocalDraftShown && !local_linked(*LocalDraft);
			OverviewPage->status_drawer()->set_status_tabs_shown(!unlinked);
		}
		present_author_mode();
		// [[BPR-2677]]. And the notice over Author's code.
		present_author_source();
		// [[BPR-2684]]. And the bar's Seen, Read and Accept.
		settle_file_progress();
	}
} // namespace bpr::qt
