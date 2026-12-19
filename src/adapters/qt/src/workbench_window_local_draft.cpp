/// \file
/// \brief RFC-BPR-0108 as amended by the owner, 2026-11-13. A local draft, and
/// a pull request opened by its author on their worktree, is shown in this
/// window's own review surface: the Files tree, the Search tab, the diff
/// viewer with its syntax colours, Overview, the drawers and the status bar
/// are the pull request's. The owner: "augment the real PR window, do not
/// rebuild it." The draft adds only what `local_draft_parts` names, each in a
/// slot of the window's.

#include "bpr/core/local_presentation.hpp"
#include "bpr/qt/code_sample_painter.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/editor_find.hpp"
#include "bpr/qt/files_tree.hpp"
#include "bpr/qt/home_list.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/overview_status_drawer.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"
#include "bpr/qt/workbench_drawer.hpp"
#include "bpr/qt/workbench_strip.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "workbench_window_support.hpp"

#include <QAbstractItemView>
#include <QAction>
#include <QApplication>
#include <QBoxLayout>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QLabel>
#include <QListView>
#include <QMenu>
#include <QSplitter>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTabBar>
#include <QTabWidget>
#include <QTimer>

#include <algorithm>
#include <utility>

namespace bpr::qt {
	namespace {
		auto text_of(const std::string_view aBytes) -> QString
		{
			return QString::fromUtf8(aBytes.data(), static_cast<qsizetype>(aBytes.size()));
		}

		auto shown_candidate(const application::local_draft_workbench_projection& aView) -> const core::local_draft_candidate*
		{
			if (!aView.Draft) {
				return nullptr;
			}
			const auto found = std::ranges::find(aView.Draft->Candidates, aView.Shown, &core::local_draft_candidate::Ordinal);
			return found == aView.Draft->Candidates.end() ? nullptr : &*found;
		}

		auto operation_of(const core::draft_change aChange) -> application::overview_file_operation
		{
			switch (aChange) {
			case core::draft_change::added:    return application::overview_file_operation::added;
			case core::draft_change::modified: return application::overview_file_operation::modified;
			case core::draft_change::deleted:  return application::overview_file_operation::removed;
			case core::draft_change::mode:     return application::overview_file_operation::type_changed;
			}
			return application::overview_file_operation::modified;
		}

		/// The Overview the pull request would have, from the draft alone.
		/// [[BPR-2684]]. With \p aPullRequest, the overview of the pull request
		/// this worktree is of: each file wears that pull request's own Seen,
		/// Read and Accepted mark, joined by path. A file it does not list
		/// (not pushed yet) wears none.
		auto draft_overview(const application::local_draft_workbench_projection& aView, const application::pull_request_overview_projection* const aPullRequest)
			-> application::pull_request_overview_projection
		{
			auto overview = application::pull_request_overview_projection{ };
			if (!aView.Draft) {
				return overview;
			}
			const auto& draft       = *aView.Draft;
			overview.Owner          = draft.Target.Target.Repository.Owner;
			overview.RepositoryName = draft.Target.Target.Repository.Name;
			overview.Number         = core::pull_request_number{ draft.Association ? static_cast<std::uint32_t>(draft.Association->Number) : 0U };
			overview.Title          = draft.Title;
			overview.Body           = draft.Preparation.Description.Body;
			overview.BaseRef        = draft.Target.Target.Branch;
			overview.HeadRef        = draft.Branch;
			overview.Draft          = true;
			// No count: a draft's commits are the worktree's, not a pull request's.
			overview.AuthorLogin = "This draft";
			if (const auto* const shown = shown_candidate(aView); shown != nullptr) {
				for (const auto& change : shown->Changes) {
					const auto slash = change.Path.rfind('/');
					overview.Files.push_back({
						.Path      = change.Path,
						.Folder    = slash == std::string::npos ? std::string{ } : change.Path.substr(0U, slash),
						.Name      = slash == std::string::npos ? change.Path : change.Path.substr(slash + 1U),
						.Operation = operation_of(change.Change),
					});
					if (aPullRequest != nullptr) {
						if (const auto own = std::ranges::find(aPullRequest->Files, change.Path, &application::overview_file_row::Path); own != aPullRequest->Files.end()) {
							overview.Files.back().Read = own->Read;
							overview.Files.back().Mark = own->Mark;
						}
					}
				}
			}
			return overview;
		}

		/// The subject a draft's file identities are derived from.
		auto draft_subject(const application::local_draft_workbench_projection& aView) -> std::string
		{
			return aView.Draft ? aView.Draft->Id.Value : std::string{ };
		}
	}

	void workbench_window::show_local_draft(const QString& aTitle)
	{
		if (ReviewNavigationDispatch) {
			ReviewNavigationDispatch(std::nullopt);
		}
		const auto entering = !LocalDraftShown;
		LocalPageTitle      = aTitle;
		LocalDraftShown     = true;
		HomeRequested       = false;
		if (entering) {
			// RFC-BPR-0122 ([[BPR-2106]]). Feedback asks again where its
			// conversations are on this draft.
			FeedbackAnchorsAsked.clear();
			FeedbackAskedFor = 0U;
			// [[BPR-2645]]. What Hide Drawers hid is the draft's own.
			LocalHiddenDrawers.reset();
			// What a pull request open behind the draft shows comes back on leaving.
			OverviewBehindDraft            = PresentedOverview;
			DescriptionEditableBehindDraft = OverviewPage != nullptr && OverviewPage->description_editable();
			FilesBehindDraft               = PublishedFiles;
			// [[BPR-2196]]. A draft opens in Author, or in the mode it was left
			// in, as the core decides; its comparison in two panes (X23 as amended).
			if (Modality != nullptr) {
				Modality->adopt(review_modality::review);
			}
			if (ReviewViewPicker != nullptr) {
				ReviewViewPicker->set_view(review_view::two_panes);
			}
		}
		// [[BPR-2652]]. Discuss waits until the pull request exists and its
		// conversation is read, as the core decides.
		apply_discuss_offer();
		update_home_landing();
		TitleIdentityApplied = title_identity();
		update_strip_identity();
		apply_strip_width();
		apply_local_draft_surface();
		present_address_feedback_offer();
		if (entering && LocalDraftObserver) {
			LocalDraftObserver(true);
		}
		open_local_draft_mode();
	}

	void workbench_window::show_local_publication()
	{
		if (!LocalDraftShown) {
			return;
		}
		// [[BPR-2196]]. The publish steps are in Author's Workflow tab.
		apply_author_offer();
		if (current_modality() != review_modality::author) {
			choose_modality(review_modality::author);
		}
		if (AuthorTabs != nullptr && AuthorTabs->currentIndex() != 0) {
			AuthorTabs->setCurrentIndex(0);
		}
	}

	void workbench_window::set_local_draft_observer(std::function<void(bool)> aObserver)
	{
		LocalDraftObserver = std::move(aObserver);
	}

	void workbench_window::set_leave_guard(std::function<bool(std::function<void()>)> aGuard)
	{
		LeaveGuard = std::move(aGuard);
	}

	auto workbench_window::may_leave(std::function<void()> aThen) -> bool
	{
		return !LeaveGuard || LeaveGuard(std::move(aThen));
	}

	void workbench_window::leave_local_draft()
	{
		if (!LocalDraftShown) {
			return;
		}
		LocalDraftShown   = false;
		LocalChangesShown = false;
		// [[BPR-2684]]. A receipt asked for a worktree's file is not the
		// selected file's: the track rests until the host says that one's.
		if (!(Cursor && Cursor->File && HeldReceipt && HeldReceipt->Receipt.File == *Cursor->File)) {
			HeldReceipt.reset();
		}
		ProgressAskedFor.reset();
		ProgressAsks     = 0;
		ProgressAskAgain = false;
		if (std::exchange(WorktreeProgressAsked, false) && WorktreeProgressDispatch) {
			WorktreeProgressDispatch({ });
		}
		TitleIdentityApplied = { };
		LocalHiddenDrawers.reset();
		FeedbackEvaluationWanted.reset();
		FeedbackTabWanted = false;
		FeedbackWorktreeAsked.reset();
		LocalOpenedFor.clear();
		if (LocalDraftObserver) {
			LocalDraftObserver(false);
		}
		LocalShown.reset();
		LocalFiles.clear();
		LocalPageTitle.clear();
		// [[BPR-2642]]. The draft's file leaves the strip with the draft.
		LocalTabAsked.reset();
		LocalFrontWanted.reset();
		LocalTabClosedFor.clear();
		LocalTabSeen = false;
		if (const auto* const tab = local_file_tab(); tab != nullptr && DocumentTabDispatch) {
			LocalTabClosing = tab->Id;
			DocumentTabDispatch(core::close_local_file_tab_intent{ });
		}
		apply_local_draft_surface();
		apply_author_offer();
		present_address_feedback_offer();
		if (OverviewPage != nullptr) {
			OverviewPage->close_description_editor();
			OverviewPage->set_description_editable(DescriptionEditableBehindDraft);
		}
		// The pull request behind the draft, as it was.
		apply_file_rows(FilesBehindDraft);
		FilesBehindDraft.clear();
		if (OverviewBehindDraft) {
			PresentedOverview.reset();
			publish(*OverviewBehindDraft);
			OverviewBehindDraft.reset();
		} else if (OverviewPage != nullptr) {
			OverviewPage->clear();
			PresentedOverview.reset();
		}
		if (ComparisonSurface != nullptr) {
			ComparisonSurface->clear();
		}
		if (HasGithubPullRequest && Cursor && Cursor->File && Dispatch) {
			Dispatch(core::select_workbench_file_intent{ .File = *Cursor->File });
		}
		update_home_landing();
		update_strip_identity();
		apply_strip_width();
		update_action_state();
		update_status_text();
	}

	void workbench_window::present_local_draft(const application::local_draft_workbench_projection& aProjection)
	{
		if (LocalDraft == nullptr) {
			return;
		}
		const auto previousDraft = LocalDraft->projection().Draft ? LocalDraft->projection().Draft->Id.Value : std::string{ };
		LocalDraft->present(aProjection);
		if (!LocalDraftShown) {
			present_address_feedback_offer();
			return;
		}
		// The Files tree holds the shown candidate's files, as it holds a pull request's.
		const auto  subject = draft_subject(aProjection);
		auto        files   = std::vector<std::string>{ };
		const auto* shown   = shown_candidate(aProjection);
		if (shown != nullptr) {
			for (const auto& change : shown->Changes) {
				files.push_back(change.Path);
			}
		}
		if (files != LocalFiles || previousDraft != subject) {
			LocalFiles = files;
			auto rows  = std::vector<application::workbench_file_projection>{ };
			rows.reserve(files.size());
			for (const auto& path : files) {
				rows.push_back({ .File = core::local_presentation_file(subject, path), .Path = path });
			}
			ApplyingLocalRows = true;
			apply_file_rows(rows);
			ApplyingLocalRows = false;
		}
		// Overview: the pull request this draft would be.
		present_local_overview();
		// [[BPR-2684]]. The title row names what the draft now says it is.
		if (const auto identity = title_identity(); identity != TitleIdentityApplied) {
			TitleIdentityApplied = identity;
			update_strip_identity();
			apply_strip_width();
		}
		// The file selected is the one the draft shows.
		if (FilesTree != nullptr && aProjection.File && !LocalChangesShown) {
			ApplyingFileSelection = true;
			FilesTree->select_file(core::local_presentation_file(subject, aProjection.File->Path));
			const auto index = Drawers[0].Panel->contents()->index_for_file(core::local_presentation_file(subject, aProjection.File->Path));
			Drawers[0].Panel->contents_view()->setCurrentIndex(index);
			ApplyingFileSelection = false;
		}
		apply_local_comparison();
		apply_local_draft_surface();
		open_local_draft_mode();
		// RFC-BPR-0122. Address feedback opened this draft: on Feedback.
		present_author_feedback();
		open_feedback_tab();
	}

	void workbench_window::present_local_overview()
	{
		if (OverviewPage == nullptr || LocalDraft == nullptr || !LocalDraftShown) {
			return;
		}
		// [[BPR-2684]]. The pull request's marks, while its progress is kept
		// here: the overview it published waits behind the draft.
		const auto* const pullRequest = progress_refusal() == core::progress_refusal::none && OverviewBehindDraft ? &*OverviewBehindDraft : nullptr;
		auto              overview    = draft_overview(LocalDraft->projection(), pullRequest);
		if (!PresentedOverview || *PresentedOverview != overview) {
			ApplyingLocalRows = true;
			publish(overview);
			ApplyingLocalRows = false;
		}
	}

	void workbench_window::present_local_changes(const application::local_changes_projection& aProjection)
	{
		if (LocalDraft == nullptr) {
			return;
		}
		const auto previousEdit = LocalDraft->edit_document();
		LocalDraft->present_local(aProjection);
		// RFC-BPR-0124 ([[BPR-2112]]). A response's commit, push or read of
		// GitHub's branch ends here, whatever the window shows.
		follow_feedback_response_local();
		if (!LocalDraftShown) {
			return;
		}
		apply_local_comparison();
		apply_local_draft_surface();
		// [[BPR-2508]]. The Workflow drawer's push row follows the branch.
		present_author_mode();
		// RFC-BPR-0122. And the Feedback tab's head.
		present_author_feedback();
		if (AuthorShown) {
			pick_author_file();
		}
		// The Edit view's text is coloured by the same definitions as the panes.
		if (const auto document = LocalDraft->edit_document(); LocalSyntaxDispatch && !document.empty() && document != previousEdit) {
			LocalSyntaxDispatch(LocalDraft->edit_path(), document);
		}
		// [[BPR-2672]]. Find is the file's once the Edit view holds one.
		update_source_find_actions();
	}

	void workbench_window::apply_local_comparison()
	{
		if (LocalDraft == nullptr || !LocalDraftShown) {
			return;
		}
		const auto& local = LocalDraft->local_projection();
		const auto& draft = LocalDraft->projection();
		LocalChangesShown = local.Active && FileSearchTabs != nullptr && FileSearchTabs->currentIndex() == local_changes_tab();
		// [[BPR-2642]]. A file whose tab the author closed is not shown again
		// until a person asks for code, or the draft shows another file.
		if (!LocalTabClosedFor.empty()) {
			if (local_file_path() == LocalTabClosedFor) {
				present_author_source();
				settle_file_progress();
				return;
			}
			LocalTabClosedFor.clear();
		}
		// [[BPR-2215]]. While This update has no file of its own (as when the
		// author's Git cannot run), the viewer shows the draft's proposed
		// diff, not nothing.
		// [[BPR-2674]]. Files, in a pull request's worktree, shows the same
		// file against its merge base with the file on disk: the core says
		// which comparison is in front.
		if (local_disk_shown()) {
			present_local_comparison(local.File->Presented);
		} else {
			present_local_comparison(draft.File ? draft.File->Presented : nullptr);
		}
		sync_local_file_tab();
		// [[BPR-2677]]. The notice over the diff is decided for the comparison now in front.
		present_author_source();
		// [[BPR-2684]]. And the bar's Seen, Read and Accept for its file.
		settle_file_progress();
	}

	auto workbench_window::local_file_path() const -> std::string
	{
		if (LocalDraft == nullptr || !LocalDraftShown) {
			return { };
		}
		const auto& local = LocalDraft->local_projection();
		const auto& draft = LocalDraft->projection();
		if (LocalChangesShown && local.File) {
			return local.File->Path;
		}
		return draft.File ? draft.File->Path : std::string{ };
	}

	auto workbench_window::local_file_tab() const -> const application::document_tab_entry*
	{
		if (!TabsProjection) {
			return nullptr;
		}
		const auto found = std::ranges::find_if(TabsProjection->Tabs, [](const application::document_tab_entry& aTab) { return !aTab.Local.empty(); });
		return found == TabsProjection->Tabs.end() ? nullptr : &*found;
	}

	void workbench_window::show_local_code(const std::string& aPath)
	{
		if (!LocalDraftShown || aPath.empty()) {
			return;
		}
		// A person asked for this file: its tab comes in front once the
		// draft shows it, and a tab closed before opens again.
		LocalTabClosedFor.clear();
		LocalFrontWanted = aPath;
		apply_local_comparison();
	}

	void workbench_window::sync_local_file_tab()
	{
		if (!DocumentTabDispatch || !LocalDraftShown) {
			return;
		}
		const auto        path = local_file_path();
		const auto* const tab  = local_file_tab();
		if (path.empty()) {
			// The draft shows no file. A host that changes candidates drops
			// its file and opens the first one in the same turn, so the tab
			// closes only if the draft still shows none once that turn ends.
			if (tab != nullptr) {
				QTimer::singleShot(0, this, [this] {
					const auto* const open = local_file_tab();
					if (LocalDraftShown && local_file_path().empty() && open != nullptr && DocumentTabDispatch && LocalTabClosing != std::optional{ open->Id }) {
						LocalTabClosing = open->Id;
						LocalTabAsked.reset();
						DocumentTabDispatch(core::close_local_file_tab_intent{ });
					}
				});
			}
			return;
		}
		const auto front = LocalFrontWanted == std::optional{ path };
		if (front) {
			LocalFrontWanted.reset();
		}
		const auto named = tab != nullptr && tab->Local == path;
		// Named already, or asked for and not yet answered: nothing to send.
		// A person's gesture is sent unless the tab is in front as well.
		if (front ? (named && tab->Active) : (named || LocalTabAsked == std::optional{ path })) {
			return;
		}
		LocalTabAsked = path;
		DocumentTabDispatch(core::show_local_file_tab_intent{ .Path = path, .Front = front });
	}

	void workbench_window::settle_local_file_tab()
	{
		const auto* const tab = local_file_tab();
		if (LocalTabClosing && (tab == nullptr || tab->Id != *LocalTabClosing)) {
			LocalTabClosing.reset();
		}
		if (tab != nullptr) {
			LocalTabSeen = true;
			if (LocalTabAsked == std::optional{ tab->Local }) {
				LocalTabAsked.reset();
			}
			// A draft's file has no tab once the window left the draft.
			if (!LocalDraftShown && DocumentTabDispatch && LocalTabClosing != std::optional{ tab->Id }) {
				LocalTabClosing = tab->Id;
				DocumentTabDispatch(core::close_local_file_tab_intent{ });
			}
			return;
		}
		// A tab that was in the strip and is not: the author closed it (its
		// cross, Close Tab), unless this window asked for it to go or has
		// asked for one that is not published yet.
		if (!std::exchange(LocalTabSeen, false) || !LocalDraftShown || LocalTabAsked) {
			return;
		}
		const auto path = local_file_path();
		if (path.empty()) {
			return;
		}
		// No file is open, as on a pull request whose last tab closed: the
		// comparison says so and offers Open first file.
		LocalTabClosedFor = path;
		LocalFrontWanted.reset();
		LocalShown.reset();
		if (ComparisonSurface != nullptr) {
			ComparisonSurface->clear();
		}
		update_status_text();
	}

	void workbench_window::present_local_comparison(const std::shared_ptr<const application::local_presentation>& aPresentation)
	{
		if (ComparisonSurface == nullptr || aPresentation == LocalShown) {
			return;
		}
		LocalShown = aPresentation;
		if (!aPresentation) {
			return;
		}
		const auto path = text_of(aPresentation->Path);
		ComparisonSurface->set_loading(aPresentation->Context, path);
		if (aPresentation->Result && aPresentation->Index) {
			ComparisonSurface->publish({ .Context = aPresentation->Context, .Result = aPresentation->Result, .Index = aPresentation->Index });
			apply_local_reveal();
			// The panes' colours, by the same classifier as a pull request's.
			if (LocalSyntaxDispatch) {
				for (const auto& side : { aPresentation->Left, aPresentation->Right }) {
					if (side) {
						ComparisonSurface->await_syntax(side == aPresentation->Left ? core::diff_side::left : core::diff_side::right);
						LocalSyntaxDispatch(aPresentation->Path, *side);
					}
				}
			}
		} else {
			ComparisonSurface->fail({ .Context = aPresentation->Context, .Reason = aPresentation->Reason == core::diff_reason_code::none ? core::diff_reason_code::host_failure : aPresentation->Reason });
		}
		update_status_text();
	}

	auto workbench_window::local_comparison() const noexcept -> const std::shared_ptr<const application::local_presentation>&
	{
		return LocalShown;
	}

	void workbench_window::set_local_syntax_dispatch(std::function<void(const std::string&, const std::string&)> aDispatch)
	{
		LocalSyntaxDispatch = std::move(aDispatch);
	}

	void workbench_window::adopt_local_syntax(const std::string& aDocument, const application::shared_token_spans& aSpans)
	{
		if (!LocalDraftShown || !aSpans) {
			return;
		}
		if (LocalShown && ComparisonSurface != nullptr && ComparisonSurface->current_context() && *ComparisonSurface->current_context() == LocalShown->Context) {
			if (LocalShown->Left && *LocalShown->Left == aDocument) {
				static_cast<void>(ComparisonSurface->adopt_token_spans(core::diff_side::left, aSpans));
			}
			if (LocalShown->Right && *LocalShown->Right == aDocument) {
				static_cast<void>(ComparisonSurface->adopt_token_spans(core::diff_side::right, aSpans));
			}
		}
		if (LocalDraft != nullptr) {
			LocalDraft->adopt_edit_syntax(aDocument, aSpans);
		}
	}

	auto workbench_window::file_search_tabs() const noexcept -> QTabWidget*
	{
		return FileSearchTabs;
	}

	auto workbench_window::open_local_file(const QString& aPath) -> bool
	{
		if (!LocalDraftShown || LocalDraft == nullptr || Drawers[0].Panel->contents() == nullptr) {
			return false;
		}
		const auto subject = LocalDraft->projection().Draft ? LocalDraft->projection().Draft->Id.Value : std::string{ };
		const auto bytes   = aPath.toUtf8();
		const auto index   = Drawers[0].Panel->contents()->index_for_file(core::local_presentation_file(subject, std::string_view{ bytes.constData(), static_cast<std::size_t>(bytes.size()) }));
		if (!index.isValid()) {
			return false;
		}
		if (Drawers[0].Panel->contents_view()->currentIndex() == index) {
			dispatch_file_selection(index);
		} else {
			Drawers[0].Panel->contents_view()->setCurrentIndex(index);
		}
		return true;
	}

	auto workbench_window::local_changes_tab() const -> int
	{
		if (FileSearchTabs == nullptr || LocalDraft == nullptr) {
			return -1;
		}
		return FileSearchTabs->indexOf(LocalDraft->local_changes());
	}

	void workbench_window::step_local_file(const bool aNext)
	{
		if (LocalFiles.empty() || LocalDraft == nullptr) {
			return;
		}
		const auto& shown = LocalDraft->projection().File;
		// [[BPR-2642]]. With its tab closed no file is open: Next file (and
		// Open first file) starts at the first, Previous file at the last.
		const auto current = shown && LocalTabClosedFor.empty() ? std::ranges::find(LocalFiles, shown->Path) : LocalFiles.end();
		auto       index   = current == LocalFiles.end() ? (aNext ? std::size_t{ 0U } : LocalFiles.size() - 1U) : static_cast<std::size_t>(std::distance(LocalFiles.begin(), current));
		if (current != LocalFiles.end()) {
			if (aNext && index + 1U < LocalFiles.size()) {
				++index;
			} else if (!aNext && index > 0U) {
				--index;
			}
		}
		if (FileSearchTabs != nullptr && FileSearchTabs->currentIndex() == local_changes_tab()) {
			FileSearchTabs->setCurrentIndex(0);
		}
		LocalDraft->open_file(LocalFiles[index], ReviewViewPicker != nullptr && ReviewViewPicker->view() == review_view::edit);
		// The file stepped to is the one in front, in its tab.
		show_local_code(LocalFiles[index]);
	}

	auto workbench_window::local_draft_status() const -> QString
	{
		if (LocalDraft == nullptr) {
			return { };
		}
		const auto& shown = LocalDraft->projection().File;
		const auto  found = shown && LocalTabClosedFor.empty() ? std::ranges::find(LocalFiles, shown->Path) : LocalFiles.end();
		const auto  file  = found == LocalFiles.end() ? 0 : static_cast<int>(std::distance(LocalFiles.begin(), found)) + 1;
		return LocalDraft->status_text(file, static_cast<int>(LocalFiles.size()));
	}

	void workbench_window::apply_local_draft_surface()
	{
		if (LocalDraft == nullptr) {
			return;
		}
		const auto local  = LocalDraftShown;
		const auto author = local && LocalDraft->author();
		// The review bar: the candidate and branch where Updates stands, the
		// steps where Compose review stands; what a pull request's review has
		// and a draft lacks waits.
		if (LocalBarLeadingAction != nullptr) {
			LocalBarLeadingAction->setVisible(local);
		}
		// The trailing slot is Author's handoff: apply_author_surface shows it.
		if (ReviewBar != nullptr) {
			for (auto* const action : ReviewBar->actions()) {
				const auto name = action->objectName();
				// [[BPR-2684]]. Not the progress track: the core decides it
				// (`settle_file_progress`). A pull request's worktree keeps it.
				const auto pullish = name == QLatin1String{ "reviewBarUpdatesAction" } || name == QLatin1String{ "reviewBarComparingAction" }
					|| name == QLatin1String{ "reviewBarComparisonDividerAction" } || action == ComposeReviewAction || action == CommentAction || action == HeaderSourceAction;
				if (pullish) {
					action->setVisible(!local);
				}
			}
			if (ReviewChipAction != nullptr && local) {
				ReviewChipAction->setVisible(false);
			}
			// [[BPR-2503]]. A draft has no queue row to say Seen on.
			present_review_seen();
		}
		// Author state's third view, and why it may be refused. [[BPR-2196]]:
		// the Edit view is Author's; Review is for reading again.
		const auto revising = author && current_modality() == review_modality::author;
		if (ReviewViewPicker != nullptr) {
			ReviewViewPicker->set_author(revising);
			ReviewViewPicker->set_edit_refusal(revising ? LocalDraft->edit_refusal() : QString{ });
			if (!revising && ReviewViewPicker->view() == review_view::edit) {
				ReviewViewPicker->set_view(review_view::two_panes);
			}
			if (local) {
				for (const auto view : { review_view::two_panes, review_view::one_pane }) {
					ReviewViewPicker->segment(view)->setEnabled(true);
				}
				ReviewViewPicker->segment(review_view::two_panes)->setToolTip(QStringLiteral("Two panes"));
				ReviewViewPicker->segment(review_view::one_pane)->setToolTip(QStringLiteral("One pane"));
			}
		}
		// [[BPR-2196]]. The Changes tab is Author's This update: apply_author_surface places it.
		if (auto* const footer = LocalDraft->files_footer(); footer != nullptr) {
			footer->setVisible(local && LocalDraft->projection().Draft.has_value());
		}
		if (LocalNoticeHolder != nullptr) {
			LocalNoticeHolder->setVisible(local && LocalDraft->notice_row()->isVisibleTo(LocalNoticeHolder));
		}
		// The tray: Comments and Tour hold the draft's. RFC-BPR-0127: the
		// draft's notes are its Comments, until the pull request has its own.
		if (TrayTabs != nullptr) {
			// [[BPR-2634]]. Beside a report (Feedback's is one) the first tab
			// holds the report's chats and stays: turning from it here moved
			// Author's own row to Tour behind the report.
			// [[BPR-2653]]. And only to a Tour tab the drawer has: Author's own
			// row has none, so nothing turns behind it.
			if (local && TrayTabs->currentIndex() == tray_comments_tab && DrawerTabs.Context != core::drawer_context::report && DrawerTabs.holds(core::drawer_tab::tour)) {
				TrayTabs->setCurrentIndex(tray_tour_tab);
			}
			// [[BPR-2629]]. Author's own page stays: apply_author_surface below
			// settles it. Going through the tray's page and back hid it on
			// every presentation, and keyboard focus left its row.
			const auto authors = TrayPages != nullptr && TrayPages->currentWidget() != nullptr && TrayPages->currentWidget() == AuthorWorkflowHolder;
			if (TrayPages != nullptr && !authors) {
				const auto index = TrayTabs->currentIndex();
				if (local && index == tray_comments_tab && DrawerTabs.Context != core::drawer_context::report) {
					TrayPages->setCurrentWidget(LocalDraft->notes_page());
				} else if (index >= 0 && index < TrayPages->count()) {
					TrayPages->setCurrentIndex(index);
				}
			}
			if (CommentsTools != nullptr) {
				CommentsTools->setVisible(!local && TrayTabs->currentIndex() == tray_comments_tab);
			}
		}
		// Overview: the description is Overview's own, editable as a pull
		// request's author's is. [[BPR-2196]]: the publish steps moved to
		// Author's Workflow tab, and Status keeps its one meaning.
		if (OverviewPage != nullptr) {
			if (auto* const drawer = OverviewPage->status_drawer(); drawer != nullptr) {
				drawer->set_conversation_tabs_shown(!local);
			}
			if (local) {
				OverviewPage->set_description_editable(LocalDraft->projection().Draft.has_value());
			}
		}
		// The centre: Overview's page or the comparison's, where the Edit
		// view stands in the comparison's place under the tabs.
		// [[BPR-2652]]. Discuss's page is the pull request's conversation,
		// placed as a pull request's Discuss places it.
		if (CentreStack != nullptr && local && current_modality() != review_modality::discuss) {
			CentreStack->setCurrentWidget(current_modality() == review_modality::overview ? static_cast<QWidget*>(OverviewPage) : ComparisonPage);
		}
		place_document_column();
		// Explain this file asks about a pull request's file; a draft's waits.
		refresh_ask_controls();
		if (EpochSelectors != nullptr) {
			EpochSelectors->setVisible(!local);
		}
		update_strip_positions();
		update_action_state();
		update_status_text();
		apply_drawer_layout();
		apply_author_offer();
		apply_author_surface();
		// [[BPR-2684]]. The bar's Seen, Read and Accept, as the core decides.
		settle_file_progress();
		// [[BPR-2674]]. Refresh is the draft's while one shows.
		apply_local_refresh_offer();
	}
}

namespace bpr::qt {
	void workbench_window::build_local_draft_slots()
	{
		LocalDraft          = new local_draft_parts{ this };
		LocalDraft->Changed = [this] {
			if (LocalDraftShown) {
				update_status_text();
			}
		};
		// [[BPR-2675]]. The Edit view's edited text is coloured by the same host.
		LocalDraft->set_edit_syntax_dispatch([this](const std::string& aPath, const std::string& aDocument) {
			if (LocalDraftShown && LocalSyntaxDispatch) {
				LocalSyntaxDispatch(aPath, aDocument);
			}
		});
		// The review bar: the candidate and branch lead it, the publishing
		// steps stand where Compose review does.
		if (ReviewBar != nullptr) {
			QAction* updates = nullptr;
			for (auto* const action : ReviewBar->actions()) {
				if (action->objectName() == QLatin1String{ "reviewBarUpdatesAction" }) {
					updates = action;
				}
			}
			LocalBarLeadingAction = ReviewBar->insertWidget(updates, LocalDraft->bar_leading());
			LocalBarLeadingAction->setObjectName(QStringLiteral("reviewBarLocalDraftAction"));
			LocalBarLeadingAction->setVisible(false);
			LocalBarTrailingAction = ReviewBar->insertWidget(ReviewChipAction, LocalDraft->bar_trailing());
			LocalBarTrailingAction->setObjectName(QStringLiteral("reviewBarLocalPublishAction"));
			LocalBarTrailingAction->setVisible(false);
		}
		// The Files tab keeps its tree; the working files wait under it.
		if (FileSearchTabs != nullptr) {
			if (auto* const files = FileSearchTabs->widget(0); files != nullptr) {
				if (auto* const column = qobject_cast<QBoxLayout*>(files->layout()); column != nullptr) {
					column->addWidget(LocalDraft->files_footer());
				}
			}
			LocalDraft->files_footer()->hide();
			const auto tab = FileSearchTabs->addTab(LocalDraft->local_changes(), tr("Changes"));
			FileSearchTabs->setTabToolTip(tab, tr("Stage, commit and push."));
			FileSearchTabs->setTabVisible(tab, false);
			connect(FileSearchTabs, &QTabWidget::currentChanged, this, [this] {
				if (LocalDraftShown) {
					apply_local_comparison();
					update_status_text();
				}
			});
			// [[BPR-2642]]. A file pressed in This update is asked for: its
			// tab comes in front, beside a report as anywhere.
			LocalDraft->local_changes()->set_file_gesture([this](const std::string& aPath) { show_local_code(aPath); });
		}
		// A recovery or a target choice, above the centre, only when there is one.
		if (CentreStack != nullptr) {
			LocalNoticeHolder = LocalDraft->notice_row();
			if (auto* const centre = qobject_cast<QBoxLayout*>(CentreStack->parentWidget()->layout()); centre != nullptr) {
				centre->insertWidget(centre->indexOf(CentreStack), LocalNoticeHolder);
			}
			// [[BPR-2642]]. The Edit view stands where the comparison
			// stands, under the document tabs. As a page of the centre it
			// covered the strip, so the file edited had no tab, and it
			// covered a report whose tab was in front.
			LocalEditHolder = LocalDraft->edit_page();
			// [[BPR-2672]]. Find's actions follow the file's Find as it opens,
			// closes and finds.
			LocalDraft->edit_find()->set_changed([this] { update_source_find_actions(); });
			if (DocumentColumn != nullptr && DocumentColumn->layout() != nullptr) {
				static_cast<QVBoxLayout*>(DocumentColumn->layout())->addWidget(LocalEditHolder, 1);
			} else {
				CentreStack->addWidget(LocalEditHolder);
			}
			LocalEditHolder->hide();
		}
		// The tray's Comments shows the draft's notes while it shows; its Tour
		// is the window's own Tour panel, which the composition gives the
		// draft's tour.
		if (TrayPages != nullptr && TrayTabs != nullptr) {
			// `present_tray_tab` shows it for the Comments tab while a
			// local draft shows ([[BPR-2458]]: the tray's one change handler).
			TrayPages->addWidget(LocalDraft->notes_page());
		}
		// A stop's lines are the viewer's selection, on the candidate's side.
		LocalDraft->set_comparison_links(
			[this]() -> std::optional<local_draft_lines> {
				if (LocalChangesShown || !LocalShown || ComparisonSurface == nullptr || !ComparisonSurface->current_result()) {
					return std::nullopt;
				}
				// [[BPR-2674]]. A file shown from the disk names the draft's
				// lines only while it holds what the draft captured.
				if (local_disk_shown()) {
					const auto& captured = LocalDraft->projection().File;
					if (!captured || !captured->Presented || !captured->Presented->Right || !LocalShown->Right || *captured->Presented->Right != *LocalShown->Right) {
						return std::nullopt;
					}
				}
				auto first = std::optional<std::uint32_t>{ };
				auto last  = std::optional<std::uint32_t>{ };
				if (const auto range = ComparisonSurface->selected_source_range(); range && range->first.Side == core::diff_side::right && range->second.Side == core::diff_side::right) {
					first = range->first.Line + 1U;
					last  = range->second.Line + 1U;
				} else if (const auto& selected = ComparisonSurface->selection(); selected && selected->PreferredLine.Side == core::diff_side::right) {
					first = selected->PreferredLine.Line + 1U;
					last  = first;
				}
				if (!first) {
					return std::nullopt;
				}
				return local_draft_lines{ .Path = LocalShown->Path, .First = std::min(*first, *last), .Last = std::max(*first, *last) };
			},
			[this](const std::string& aPath, const std::uint32_t aFirst, const std::uint32_t aLast) {
				// [[BPR-2643]]. The owner, rejecting the report closing for
				// its code: "Not sure why it doesn't keep my in author to
				// click on a code link", and "It should not close the report
				// it should stay open in author." The lines open in the
				// file's own tab ([[BPR-2642]]) beside the report, in the
				// mode the core names: Author stays Author.
				const auto mode = local_code_modality();
				if (current_modality() != mode) {
					choose_modality(mode);
				}
				// RFC-BPR-0133. A stop's place shows its lines in place of
				// the tour's tab; the drawer then follows the tour.
				close_local_tour_tab();
				// The lines are the candidate's: Files' comparison, not This
				// update's, and the comparison, not the Edit view.
				if (FileSearchTabs != nullptr && FileSearchTabs->currentIndex() == local_changes_tab()) {
					FileSearchTabs->setCurrentIndex(0);
				}
				if (aFirst != 0U && ReviewViewPicker != nullptr && ReviewViewPicker->view() == review_view::edit) {
					ReviewViewPicker->set_view(OnePaneState.State == core::workbench_one_pane::enabled ? review_view::one_pane : review_view::two_panes);
					apply_local_draft_surface();
				}
				show_local_code(aPath);
				if (aFirst == 0U) {
					return;
				}
				// The file may still be loading: its lines are selected when it shows.
				LocalReveal = local_reveal{ .Path = aPath, .First = aFirst, .Last = std::max(aFirst, aLast) };
				apply_local_reveal();
			});
		// [[BPR-2677]]. The notice over Author's code.
		build_author_source();
	}

	void workbench_window::apply_local_reveal()
	{
		if (!LocalReveal || !LocalShown || LocalShown->Path != LocalReveal->Path || ComparisonSurface == nullptr || !ComparisonSurface->current_result()) {
			return;
		}
		const auto digest = ComparisonSurface->current_result()->Alignment.Digest;
		static_cast<void>(ComparisonSurface->restore_source_range({ .Comparison = digest, .Side = core::diff_side::right, .Line = LocalReveal->First - 1U },
																  { .Comparison = digest, .Side = core::diff_side::right, .Line = LocalReveal->Last - 1U }));
		LocalReveal.reset();
	}

	void workbench_window::set_local_change_dispatch(std::function<void(const std::string&, core::local_change_hunk, bool)> aDispatch)
	{
		LocalChangeDispatch = std::move(aDispatch);
	}

	void workbench_window::add_local_change_items(QMenu& aMenu, const core::diff_side aSide, const std::uint32_t aLine)
	{
		if (!LocalChangesShown || LocalDraft == nullptr || !LocalChangeDispatch) {
			return;
		}
		const auto& file = LocalDraft->local_projection().File;
		if (!file || file->Comparison != core::local_comparison::uncommitted) {
			return;
		}
		// The band whose lines hold the one clicked, on its side.
		const auto band = std::ranges::find_if(file->Bands, [aSide, aLine](const core::local_change_band& aBand) {
			const auto begin = aSide == core::diff_side::left ? aBand.Shown.LeftBegin : aBand.Shown.RightBegin;
			const auto end   = aSide == core::diff_side::left ? aBand.Shown.LeftEnd : aBand.Shown.RightEnd;
			return aLine >= begin && aLine < std::max(end, begin + 1U);
		});
		if (band == file->Bands.end()) {
			return;
		}
		aMenu.addSeparator();
		const auto path = file->Path;
		if (band->Unstaged && band->Stage) {
			auto* const stage = aMenu.addAction(tr("Stage Change"));
			stage->setObjectName(QStringLiteral("localStageChangeAction"));
			connect(stage, &QAction::triggered, this, [this, path, hunk = *band->Stage] {
				if (LocalChangeDispatch) {
					LocalChangeDispatch(path, hunk, true);
				}
			});
		}
		if (band->Staged) {
			auto* const unstage = aMenu.addAction(tr("Unstage Change"));
			unstage->setObjectName(QStringLiteral("localUnstageChangeAction"));
			connect(unstage, &QAction::triggered, this, [this, path, hunk = band->Unstage.value_or(band->Shown)] {
				if (LocalChangeDispatch) {
					LocalChangeDispatch(path, hunk, false);
				}
			});
		}
	}

	namespace {
		/// Escape in a Home list clears Home's selection.
		class home_escape_filter final : public QObject
		{
		public:
			home_escape_filter(QObject* aParent, std::function<void()> aClear)
				: QObject{ aParent }
				, Clear{ std::move(aClear) }
			{
			}

		protected:
			auto eventFilter(QObject* aWatched, QEvent* aEvent) -> bool override
			{
				if (aEvent->type() == QEvent::KeyPress && static_cast<QKeyEvent*>(aEvent)->key() == Qt::Key_Escape && static_cast<QKeyEvent*>(aEvent)->modifiers() == Qt::NoModifier) {
					auto* const view = qobject_cast<QAbstractItemView*>(aWatched);
					if (view != nullptr && view->selectionModel() != nullptr && view->selectionModel()->hasSelection()) {
						Clear();
						return true;
					}
				}
				return QObject::eventFilter(aWatched, aEvent);
			}

		private:
			std::function<void()> Clear;
		};

		auto home_views(QWidget* const aHome) -> QList<QAbstractItemView*>
		{
			return aHome == nullptr ? QList<QAbstractItemView*>{ } : aHome->findChildren<QAbstractItemView*>();
		}
	}

	void workbench_window::clear_home_selection(const QAbstractItemView* const aKept)
	{
		// Each list keeps its current row for the keyboard; none shows it selected.
		for (auto* const view : home_views(HomePage)) {
			if (view != aKept) {
				home_hide_selection(*view);
			}
		}
	}

	auto workbench_window::home_selected_rows() const -> int
	{
		auto rows = 0;
		for (auto* const view : home_views(HomePage)) {
			if (view->isVisibleTo(HomePage) && view->selectionModel() != nullptr) {
				rows += static_cast<int>(view->selectionModel()->selectedIndexes().size());
			}
		}
		return rows;
	}

	void workbench_window::build_home_selection()
	{
		// In preparation joins Home's one selection (claim_home_selection);
		// Escape in any Home list clears the selection it shows.
		auto* const escape = new home_escape_filter{ this, [this] { clear_home_selection(nullptr); } };
		const auto  adopt  = [escape](QAbstractItemView* const aView) {
			if (aView != nullptr && !aView->property("bprHomeEscape").toBool()) {
				aView->setProperty("bprHomeEscape", true);
				aView->installEventFilter(escape);
			}
		};
		if (HomeDraftsList != nullptr) {
			connect(HomeDraftsList->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] {
				if (HomeSelection != home_selection_list::drafts) {
					home_hide_selection(*HomeDraftsList);
				}
			});
		}
		for (auto* const view : home_views(HomePage)) {
			adopt(view);
		}
		connect(qApp, &QApplication::focusChanged, this, [this, adopt](QWidget*, QWidget* const aNow) {
			if (HomePage != nullptr && aNow != nullptr && HomePage->isAncestorOf(aNow)) {
				adopt(qobject_cast<QAbstractItemView*>(aNow));
			}
		});
	}
}
