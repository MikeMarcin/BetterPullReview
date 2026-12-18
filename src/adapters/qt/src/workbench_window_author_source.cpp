/// \file
/// \brief [[BPR-2674]]. Author's diff says what it compares, and the window's
/// Refresh reads a local draft's worktree.
///
/// The owner, 2026-12-18, in Author on their own pull request's worktree: "I
/// am currently looking at the diff of a file and it doesn't match what's on
/// GitHub. It matches an earlier commit and refreshing doesn't seem to update
/// what I'm seeing in the app." The diff was the draft's captured comparison,
/// of an earlier commit; the window's Refresh read GitHub alone; and nothing
/// said which commit the diff showed. Here the window lends its Refresh to
/// the draft and places `author_source_line` over the code. What the line
/// says is `core::decide_author_source`'s decision.

#include "bpr/core/address_feedback.hpp"
#include "bpr/core/author_source.hpp"
#include "bpr/core/local_draft.hpp"
#include "bpr/qt/author_source_line.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QAction>
#include <QBoxLayout>
#include <QPushButton>

#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace bpr::qt {
	void workbench_window::set_local_refresh_dispatch(std::function<void()> aDispatch)
	{
		LocalRefreshDispatch = std::move(aDispatch);
		apply_local_refresh_offer();
		present_author_source();
	}

	void workbench_window::apply_local_refresh_offer()
	{
		if (GithubRefreshAction == nullptr) {
			return;
		}
		// A local draft has a worktree to read whether or not a pull request
		// was read from GitHub: Refresh is its own then, under its own words.
		const auto drafted = LocalDraftShown && LocalDraft != nullptr && LocalDraft->projection().Draft.has_value() && static_cast<bool>(LocalRefreshDispatch);
		if (drafted && !LocalRefreshLent && !GithubRefreshAction->isEnabled()) {
			LocalRefreshLent      = true;
			LocalRefreshToolTip   = GithubRefreshAction->toolTip();
			LocalRefreshStatusTip = GithubRefreshAction->statusTip();
			GithubRefreshAction->setEnabled(true);
			GithubRefreshAction->setToolTip(tr("Read your worktree and GitHub's branch again"));
			GithubRefreshAction->setStatusTip(GithubRefreshAction->toolTip());
		} else if (!drafted && LocalRefreshLent) {
			LocalRefreshLent = false;
			GithubRefreshAction->setEnabled(false);
			GithubRefreshAction->setToolTip(LocalRefreshToolTip);
			GithubRefreshAction->setStatusTip(LocalRefreshStatusTip);
		}
	}

	auto workbench_window::local_disk_shown() const -> bool
	{
		if (LocalDraft == nullptr || !LocalDraftShown) {
			return false;
		}
		const auto& local = LocalDraft->local_projection();
		const auto& draft = LocalDraft->projection();
		return core::decide_author_diff({ .ThisUpdateInFront = LocalChangesShown,
										  .Live              = local.Active && local.File ? std::optional{ local.File->Comparison } : std::nullopt,
										  .SamePath          = local.File && draft.File && local.File->Path == draft.File->Path,
										  .OnGitHub          = draft.Draft && core::draft_on_github(*draft.Draft) })
			== core::author_diff_source::live;
	}

	void workbench_window::build_author_source()
	{
		if (AuthorSource != nullptr || DocumentColumn == nullptr || ComparisonSurface == nullptr) {
			return;
		}
		auto* const column = qobject_cast<QBoxLayout*>(DocumentColumn->layout());
		if (column == nullptr) {
			return;
		}
		AuthorSource = new qt::author_source_line{ DocumentColumn };
		AuthorSource->hide();
		// Over the code and over the Edit view alike, which stand in the same
		// place: the line does not come and go with the view picked.
		column->insertWidget(column->indexOf(ComparisonSurface), AuthorSource);
		AuthorSource->set_gestures(
			[this] {
				if (LocalRefreshDispatch) {
					LocalRefreshDispatch();
				}
			},
			[this] { update_feedback_worktree(); });
	}

	void workbench_window::present_author_source()
	{
		if (AuthorSource == nullptr || LocalDraft == nullptr) {
			return;
		}
		const auto& view = LocalDraft->projection();
		// Author's code, of a draft that has a file in front; a report or the
		// tour's tab stands alone.
		const auto shown = AuthorShown && LocalDraftShown && view.Draft.has_value() && !ReportShown && !TourShown && !local_file_path().empty();
		if (!shown) {
			if (!AuthorSource->isHidden()) {
				AuthorSource->hide();
			}
			return;
		}
		const auto&       draft    = *view.Draft;
		const auto&       local    = LocalDraft->local_projection();
		const auto        live     = local_disk_shown();
		const auto        found    = std::ranges::find(draft.Candidates, view.Shown, &core::local_draft_candidate::Ordinal);
		const auto* const latest   = core::latest_candidate(draft);
		const auto        worktree = local.Active && local.Observed;
		auto              facts    = core::author_source_facts{ };
		facts.Shown                = view.Shown;
		facts.Latest               = latest != nullptr ? latest->Ordinal : 0U;
		facts.Kept                 = draft.Candidates.size();
		facts.Ceiling              = core::maximum_local_draft_candidates;
		facts.Target               = draft.Target.Target.Branch;
		// The head the author's own Git last read; before it has, the head
		// the draft's own read of the worktree found.
		facts.Head    = worktree && local.Status.Head ? local.Status.Head : view.Head;
		facts.Differs = view.RefreshOffered;
		facts.Busy    = view.Busy || view.Asking || local.Running != application::local_changes_operation::none || WorktreeShown.Activity != core::worktree_activity::idle;
		if (live) {
			facts.Live     = local.File->Comparison;
			facts.LiveLeft = local.File->LeftCommit;
		}
		if (found != draft.Candidates.end()) {
			facts.CapturedHead    = found->Head;
			facts.CapturedBase    = found->Base;
			facts.CapturedWorking = found->Included.size();
			// The file in front is changed on disk beyond what was captured.
			const auto path        = local_file_path();
			const auto uncommitted = worktree ? core::uncommitted_paths(local.Status) : std::vector<std::string>{ };
			facts.FileUncommitted  = !live && std::ranges::find(found->Included, path) == found->Included.end() && std::ranges::find(uncommitted, path) != uncommitted.end();
		}
		if (worktree) {
			facts.Hosted        = core::feedback_head_of(local.Status, local.Hosted);
			facts.HostedMissing = local.Hosted.Observed && !local.Hosted.Tip.has_value();
		}
		// Fetch and Update is the report's and This update's same press
		// ([[BPR-2664]]): offered where the core offered it there.
		facts.UpdateOffered = FeedbackHeadShown.recovery() && FeedbackRecoveryShown.Offered && static_cast<bool>(WorktreeDispatch.UpdateExisting);
		AuthorSource->present(core::decide_author_source(facts));
		if (AuthorSource->isHidden()) {
			AuthorSource->show();
		}
	}
} // namespace bpr::qt
