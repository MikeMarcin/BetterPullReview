#include "bpr/core/local_draft_change_run.hpp"

#include "bpr/core/local_draft_history.hpp"
#include "bpr/core/sha256.hpp"
#include "bpr/core/utf8.hpp"

#include <algorithm>
#include <iterator>
#include <map>
#include <ranges>
#include <set>
#include <utility>

namespace bpr::core {
	namespace {
		[[nodiscard]] auto short_commit(const std::optional<git_commit_oid>& aCommit) -> std::string
		{
			if (!aCommit) {
				return "nothing";
			}
			return std::string{ canonical_hex(*aCommit).view().substr(0U, 7U) };
		}

		/// "refs/heads/x" is "branch x"; "refs/tags/v1" is "tag v1".
		[[nodiscard]] auto ref_words(const std::string_view aName) -> std::string
		{
			constexpr auto heads = std::string_view{ "refs/heads/" };
			constexpr auto tags  = std::string_view{ "refs/tags/" };
			if (aName.starts_with(heads)) {
				return "Branch " + std::string{ aName.substr(heads.size()) };
			}
			if (aName.starts_with(tags)) {
				return "Tag " + std::string{ aName.substr(tags.size()) };
			}
			return std::string{ aName };
		}

		/// [[BPR-2664]]. One value for a set of refs, sorted by name, without
		/// `aOwn`: the recorded branch's own head is compared by itself.
		[[nodiscard]] auto digest_of(const std::span<const worktree_ref> aSorted, const std::string_view aOwn) -> std::array<std::uint8_t, 32>
		{
			auto stream = sha256_stream{ };
			for (const auto& ref : aSorted) {
				if (ref.Name == aOwn) {
					continue;
				}
				const auto tip = canonical_hex(ref.Tip);
				auto       row = ref.Name;
				row.push_back('\0');
				row.append(tip.view());
				row.push_back('\n');
				stream.update(std::span{ reinterpret_cast<const std::uint8_t*>(row.data()), row.size() });
			}
			return stream.finish();
		}

		[[nodiscard]] auto subject_place(const change_run_request_input& aInput) -> std::string
		{
			if (aInput.Path.empty()) {
				return "the whole change";
			}
			if (aInput.FirstLine == 0U) {
				return aInput.Path;
			}
			if (aInput.LastLine <= aInput.FirstLine) {
				return aInput.Path + " line " + std::to_string(aInput.FirstLine);
			}
			return aInput.Path + " lines " + std::to_string(aInput.FirstLine) + "-" + std::to_string(aInput.LastLine);
		}
	} // namespace

	auto stable_name(const change_run_kind aKind) noexcept -> std::string_view
	{
		switch (aKind) {
		case change_run_kind::fix_note:           return "fix_note";
		case change_run_kind::fix_finding:        return "fix_finding";
		case change_run_kind::ask_for_change:     return "ask_for_change";
		case change_run_kind::merge_target:       return "merge_target";
		case change_run_kind::squash:             return "squash";
		case change_run_kind::rebase:             return "rebase";
		case change_run_kind::update_from_target: return "update_from_target";
		case change_run_kind::fix_feedback:       return "fix_feedback";
		}
		return "ask_for_change";
	}

	auto change_run_words(const change_run_kind aKind) noexcept -> std::string_view
	{
		switch (aKind) {
		case change_run_kind::fix_note:
		case change_run_kind::fix_finding:
		case change_run_kind::fix_feedback:       return "Fix";
		case change_run_kind::ask_for_change:     return "Ask for a change";
		case change_run_kind::merge_target:       return "Merge target in";
		case change_run_kind::squash:             return "Squash commits";
		case change_run_kind::rebase:             return "Rebase onto target";
		case change_run_kind::update_from_target: return "Update from target";
		}
		return "Ask for a change";
	}

	auto update_from_target_offered(const update_from_target_facts& aFacts) noexcept -> bool
	{
		return aFacts.AuthorGit && aFacts.OwnPullRequest && aFacts.Worktree && !aFacts.TargetRef.empty();
	}

	auto update_from_target_tooltip(const std::string_view aAgent, const std::string_view aTargetRef) -> std::string
	{
		return std::string{ aAgent } + " fetches " + std::string{ aTargetRef } + " and merges it into your worktree's branch, resolving conflicts, with your own Git. "
			+ "Nothing is pushed: look at the result, then Push it.";
	}

	auto plan_history(const local_draft& aDraft, const local_hosted_branch& aHosted) -> std::optional<history_target>
	{
		const auto* latest = latest_candidate(aDraft);
		const auto& target = aDraft.Target.Target;
		if (!latest || target.Remote.empty() || target.Branch.empty()) {
			return std::nullopt;
		}
		const auto& association = aDraft.Association;
		return history_target{ .Head = latest->Head, .Base = latest->Base, .Remote = target.Remote, .Target = target.Branch, .HostedBranch = association && !association->HeadRef.empty() ? association->HeadRef : aDraft.Branch, .HostedCommits = (aHosted.Tip && *aHosted.Tip != latest->Base) || (!aHosted.Observed && association.has_value()) };
	}

	auto history_question_summary(const std::string_view aQuestion) -> std::optional<std::string>
	{
		for (const auto kind : { change_run_kind::merge_target, change_run_kind::squash, change_run_kind::rebase }) {
			const auto prefix = std::string{ change_run_words(kind) } + " (previous head ";
			if (aQuestion.size() > prefix.size() && aQuestion.starts_with(prefix) && aQuestion.ends_with(')')) {
				const auto head = parse_git_commit_oid(aQuestion.substr(prefix.size(), aQuestion.size() - prefix.size() - 1U));
				if (head) {
					return std::string{ change_run_words(kind) } + " from " + short_commit(head);
				}
			}
		}
		return std::nullopt;
	}

	auto history_question(const change_run_kind aKind, const history_target& aTarget, const std::optional<git_commit_oid>& aTrackingTip) -> std::string
	{
		if (!rewrites_commits(aKind) || (!aTarget.HostedCommits && (!aTrackingTip || *aTrackingTip == aTarget.Base))) {
			return { };
		}
		return std::string{ change_run_words(aKind) } + " rewrites commits already observed on the hosted branch. The hosted branch will not accept this history without a force push. BetterPullReview never force pushes. Continue?";
	}

	auto assess_history(const change_run_kind aKind, const history_target& aTarget, const change_run_ref_report& aRefs,
						const local_worktree_status& aStatus, history_observation aObserved) -> history_result
	{
		auto result = history_result{ .Before = aTarget.Head };

		if (!aObserved.InProgress.empty()) {
			result.Lines.push_back("Incomplete. " + aObserved.InProgress);
			return result;
		}
		if (!history_run(aKind) || !aObserved.Complete || aRefs.HeadBefore != aTarget.Head || !aRefs.HeadMoved || aRefs.BranchSwitched || !aRefs.HeadAfter || aStatus.Head != aRefs.HeadAfter || !aStatus.Staged.empty() || std::ranges::any_of(aStatus.Unstaged, [](const auto& aEntry) { return aEntry.Status != local_file_status::untracked; })) {
			result.Lines.push_back("Incomplete. Git did not confirm a clean result on the draft branch.");
			return result;
		}
		if (aKind == change_run_kind::squash) {
			if (aObserved.After == 0U || aObserved.Before <= aObserved.After) {
				result.Lines.push_back("Incomplete. Git did not confirm fewer commits above the same base.");
				return result;
			}
			result.SameMaterial = aObserved.Identical;
			result.Lines.push_back(std::to_string(aObserved.Before) + " commits became " + std::to_string(aObserved.After) + (aObserved.Identical ? ". Identical content. Notes, checks and tour stay attached." : ". Content changed. Review the new candidate."));
		} else {
			if (!aObserved.TargetTip) {
				result.Lines.push_back("Incomplete. Git did not confirm the new target.");
				return result;
			}
			result.TargetTip = aObserved.TargetTip;
			std::ranges::sort(aObserved.DraftPaths);
			std::ranges::sort(aObserved.TargetPaths);
			std::ranges::set_intersection(aObserved.DraftPaths, aObserved.TargetPaths, std::back_inserter(result.Combined));
			result.Combined.erase(std::unique(result.Combined.begin(), result.Combined.end()), result.Combined.end());
			result.Lines.push_back("Complete against " + aTarget.Target + " at " + short_commit(aObserved.TargetTip) + ".");
			for (const auto& path : result.Combined) {
				result.Lines.push_back("Combined with target changes: " + path);
			}
		}
		result.After = aRefs.HeadAfter;
		return result;
	}

	auto update_settled(const change_run_ref_report& aReport, const local_worktree_status& aStatus) noexcept -> bool
	{
		if (!aReport.HeadMoved || !aReport.HeadAfter || aReport.BranchSwitched || !aReport.Others.empty() || aReport.UnnamedMoved || !aStatus.Staged.empty() || has_unmerged(aStatus)) {
			return false;
		}
		return std::ranges::all_of(aStatus.Unstaged, [](const local_status_entry& aEntry) { return aEntry.Status == local_file_status::untracked; });
	}

	auto decide_update_push(const bool aSettled, const bool aPushWhenDone, const local_push_decision& aPush) noexcept -> update_push_step
	{
		if (!aSettled) {
			return update_push_step::unfinished;
		}
		switch (aPush.State) {
		case local_push_state::unobserved:  return update_push_step::none;
		case local_push_state::behind:
		case local_push_state::diverged:
		case local_push_state::unknown_tip: return aPushWhenDone ? update_push_step::refused : update_push_step::offer;
		case local_push_state::missing:
		case local_push_state::ahead:
		case local_push_state::up_to_date:  break;
		}
		return aPushWhenDone && aPush.Offered ? update_push_step::push : update_push_step::offer;
	}

	auto update_push_words(const update_push_step aStep, const std::string_view aTargetRef) -> std::string
	{
		const auto target = std::string{ aTargetRef };
		switch (aStep) {
		case update_push_step::none:        return { };
		case update_push_step::unfinished:  return "The merge of " + target + " did not finish: look at the worktree. Nothing was pushed.";
		case update_push_step::offer:       return "Merged " + target + ". Push it below when you are ready.";
		case update_push_step::push:        return "Merged " + target + "; pushing it to GitHub…";
		case update_push_step::pushed:      return "Merged " + target + " and pushed it.";
		case update_push_step::push_failed: return "Merged " + target + ", but the push did not go: see the push row below.";
		case update_push_step::refused:     return "Merged " + target + ", not pushed: the branch on GitHub moved since. Bring its commits in, then push.";
		}
		return { };
	}

	auto worktree_grant_question(const std::string_view aAgent, const std::string_view aWorktree, const bool aBuilds) -> std::string
	{
		auto text = "This lets " + std::string{ aAgent } + " change files in " + std::string{ aWorktree } + " and run commands there with your account's rights.";
		if (aBuilds) {
			text += " Build and run tests is on, so building runs this repository's code.";
		}
		return text + " Allow for this local draft?";
	}

	auto worktree_grant_tooltip(const std::string_view aAgent, const bool aGranted) -> std::string
	{
		if (!aGranted) {
			return "Fix and Ask for a change ask before " + std::string{ aAgent } + " may change files in this local draft's worktree.";
		}
		return std::string{ aAgent } + " may change files in this local draft's worktree, as its own permission rules hold it. Uncheck to withdraw.";
	}

	auto stable_name(const change_run_block aBlock) noexcept -> std::string_view
	{
		switch (aBlock) {
		case change_run_block::none:                   return "none";
		case change_run_block::pull_request_review:    return "pull_request_review";
		case change_run_block::no_worktree:            return "no_worktree";
		case change_run_block::no_agent:               return "no_agent";
		case change_run_block::running:                return "running";
		case change_run_block::asking:                 return "asking";
		case change_run_block::other_branch:           return "other_branch";
		case change_run_block::unsaved_edits:          return "unsaved_edits";
		case change_run_block::refresh_pending:        return "refresh_pending";
		case change_run_block::candidate_uncommitted:  return "candidate_uncommitted";
		case change_run_block::tracked_changes:        return "tracked_changes";
		case change_run_block::head_not_candidate:     return "head_not_candidate";
		case change_run_block::author_git_unqualified: return "author_git_unqualified";
		case change_run_block::pull_request_ahead:     return "pull_request_ahead";
		}
		return "none";
	}

	auto decide_change_run(const change_run_kind aKind, const change_run_facts& aFacts) -> change_run_block
	{
		if (!aFacts.AuthorGit) {
			return change_run_block::author_git_unqualified;
		}
		if (!aFacts.LocalDraft) {
			return change_run_block::pull_request_review;
		}
		if (!aFacts.Worktree) {
			return change_run_block::no_worktree;
		}
		if (!aFacts.Agent) {
			return change_run_block::no_agent;
		}
		if (aFacts.Running) {
			return change_run_block::running;
		}
		if (aFacts.Asking) {
			return change_run_block::asking;
		}
		if (aFacts.Branch.empty() || aFacts.Branch != aFacts.SourceBranch) {
			return change_run_block::other_branch;
		}
		if (aFacts.UnsavedEdits) {
			return change_run_block::unsaved_edits;
		}
		// [[BPR-2664]]. A fix for review feedback is made to be pushed to the
		// pull request: on a branch GitHub's is ahead of it could not be.
		if (aKind == change_run_kind::fix_feedback && aFacts.PullRequestAhead) {
			return change_run_block::pull_request_ahead;
		}
		if (!history_run(aKind)) {
			// [[BPR-2683]]. A feedback fix is briefed from the reviewers' words,
			// not from the capture, and its run records the worktree as it is
			// when it starts. The Feedback report offers no Refresh, so a
			// capture that is behind only held Implement there, with nothing
			// to do about it: it holds no feedback fix.
			return aFacts.RefreshPending && aKind != change_run_kind::fix_feedback ? change_run_block::refresh_pending : change_run_block::none;
		}
		if (aFacts.CandidateUncommitted) {
			return change_run_block::candidate_uncommitted;
		}
		if (aFacts.TrackedChanges) {
			return change_run_block::tracked_changes;
		}
		if (!aFacts.Head || !aFacts.CandidateHead || *aFacts.Head != *aFacts.CandidateHead) {
			return change_run_block::head_not_candidate;
		}
		return change_run_block::none;
	}

	auto change_run_block_words(const change_run_block aBlock, const std::string_view aSourceBranch) -> std::string
	{
		switch (aBlock) {
		case change_run_block::none:                return { };
		case change_run_block::pull_request_review: return "Only a local draft's own worktree can be changed by an agent.";
		case change_run_block::no_worktree:         return "This draft's worktree cannot be read.";
		case change_run_block::no_agent:            return "Choose an agent that can change files with the agent picker.";
		case change_run_block::running:             return std::string{ change_run_exclusion_words };
		case change_run_block::asking:              return "Wait for the agent to finish what it is doing in this draft.";
		case change_run_block::other_branch:
			return aSourceBranch.empty() ? std::string{ "Check out this draft's branch first." } : "Check out " + std::string{ aSourceBranch } + " first: it is this draft's branch.";
		case change_run_block::unsaved_edits:         return "Save or discard your unsaved edits first.";
		case change_run_block::refresh_pending:       return "Refresh first: the worktree holds changes this candidate does not.";
		case change_run_block::candidate_uncommitted: return "Commit the candidate's files first: it is not fully committed.";
		case change_run_block::tracked_changes:       return "Commit or discard the uncommitted changes to tracked files first.";
		case change_run_block::head_not_candidate:    return "Refresh first: the branch's head is not the candidate's.";
		case change_run_block::author_git_unqualified:
			return "An agent cannot change this worktree here: BPR runs your Git only on macOS and Linux.";
		case change_run_block::pull_request_ahead:
			return "The pull request on GitHub has commits this branch does not, so a fix made here could not be pushed. Fetch and update first.";
		}
		return { };
	}

	auto parse_worktree_refs(const std::string_view aOutput) -> std::optional<std::vector<worktree_ref>>
	{
		auto refs = std::vector<worktree_ref>{ };
		for (const auto range : std::views::split(aOutput, '\n')) {
			const auto line = std::string_view{ range.begin(), range.end() };
			if (line.empty()) {
				continue;
			}
			const auto nul = line.find('\0');
			if (nul == std::string_view::npos || refs.size() >= maximum_read_refs) {
				return std::nullopt;
			}
			const auto name = line.substr(0U, nul);
			const auto tip  = parse_git_commit_oid(line.substr(nul + 1U));
			if (!tip || (!name.starts_with("refs/heads/") && !name.starts_with("refs/tags/") && name != stash_ref) || !utf8::valid(name)) {
				return std::nullopt;
			}
			refs.push_back({ .Name = std::string{ name }, .Tip = *tip });
		}
		std::ranges::sort(refs);
		return refs;
	}

	auto record_worktree(std::string aBranch, std::optional<git_commit_oid> aHead, std::vector<worktree_ref> aRefs, std::vector<capture_attempt> aAttempts)
		-> std::optional<recorded_worktree>
	{
		if (aRefs.size() > maximum_read_refs) {
			return std::nullopt;
		}
		std::ranges::sort(aRefs);
		const auto [first, last] = std::ranges::unique(aRefs, { }, &worktree_ref::Name);
		aRefs.erase(first, last);
		auto record = recorded_worktree{ .Branch = std::move(aBranch), .Head = aHead };
		if (aRefs.size() > maximum_recorded_refs) {
			// [[BPR-2664]]. Too many to keep by name: their count and digest.
			record.RefCount  = aRefs.size();
			record.RefDigest = digest_of(aRefs, "refs/heads/" + record.Branch);
		} else {
			record.RefCount = aRefs.size();
			record.Refs     = std::move(aRefs);
		}
		auto seen     = std::set<std::string>{ };
		auto total    = std::uint64_t{ 0U };
		auto uncaught = std::set<std::string>{ };
		for (auto& attempt : aAttempts) {
			if (attempt.Path.empty() || !seen.insert(attempt.Path).second) {
				continue;
			}
			const auto size = attempt.Bytes ? static_cast<std::uint64_t>(attempt.Bytes->size()) : 0U;
			if (!attempt.Captured || size > maximum_recorded_file_bytes || total + size > maximum_recorded_total_bytes || record.Files.size() >= maximum_recorded_files) {
				uncaught.insert(std::move(attempt.Path));
				continue;
			}
			total += size;
			record.Files.push_back({ .Path = std::move(attempt.Path), .Bytes = std::move(attempt.Bytes) });
		}
		std::ranges::sort(record.Files, { }, &recorded_file::Path);
		record.Uncaptured.assign(uncaught.begin(), uncaught.end());
		return record;
	}

	auto uncaptured_question(const std::span<const std::string> aPaths) -> std::string
	{
		constexpr auto shown = std::size_t{ 8U };
		auto           names = std::string{ };
		for (std::size_t index = 0U; index < aPaths.size() && index < shown; ++index) {
			names += (index == 0U ? "" : ", ") + aPaths[index];
		}
		if (aPaths.size() > shown) {
			names += " and " + std::to_string(aPaths.size() - shown) + " more";
		}
		return "BetterPullReview could not record " + names + " before the run, so it will not be able to revert " + (aPaths.size() == 1U ? "that file" : "those files")
			+ ". Start the run anyway?";
	}

	auto change_run_paths(const recorded_worktree& aRecorded, const std::span<const std::string> aChangedSinceHead, const std::span<const std::string> aUntracked) -> std::vector<std::string>
	{
		auto paths = std::set<std::string>{ };
		for (const auto& file : aRecorded.Files) {
			paths.insert(file.Path);
		}
		paths.insert(aRecorded.Uncaptured.begin(), aRecorded.Uncaptured.end());
		paths.insert(aChangedSinceHead.begin(), aChangedSinceHead.end());
		paths.insert(aUntracked.begin(), aUntracked.end());
		paths.erase(std::string{ });
		return { paths.begin(), paths.end() };
	}

	auto stable_name(const run_change_kind aKind) noexcept -> std::string_view
	{
		switch (aKind) {
		case run_change_kind::created:  return "created";
		case run_change_kind::modified: return "modified";
		case run_change_kind::deleted:  return "deleted";
		}
		return "modified";
	}

	auto stable_name(const run_change_state aState) noexcept -> std::string_view
	{
		switch (aState) {
		case run_change_state::pending:  return "pending";
		case run_change_state::kept:     return "kept";
		case run_change_state::reverted: return "reverted";
		}
		return "pending";
	}

	auto compare_change_run(const std::span<const change_run_observation> aObserved) -> std::vector<run_change>
	{
		auto changes = std::vector<run_change>{ };
		auto seen    = std::set<std::string_view>{ };
		for (const auto& observed : aObserved) {
			if (observed.Path.empty() || !seen.insert(observed.Path).second) {
				continue;
			}
			if (observed.BeforeKnown && observed.AfterKnown && observed.Before == observed.After) {
				continue;
			}
			auto kind = run_change_kind::modified;
			if (observed.AfterKnown && !observed.After) {
				kind = run_change_kind::deleted;
			} else if (observed.BeforeKnown && !observed.Before) {
				kind = run_change_kind::created;
			}
			changes.push_back({ .Path       = observed.Path,
								.Kind       = kind,
								.Before     = observed.BeforeKnown ? observed.Before : std::nullopt,
								.After      = observed.AfterKnown ? observed.After : std::nullopt,
								.Revertible = observed.BeforeKnown && observed.AfterKnown });
		}
		std::ranges::sort(changes, { }, &run_change::Path);
		return changes;
	}

	auto stable_name(const revert_write aWrite) noexcept -> std::string_view
	{
		switch (aWrite) {
		case revert_write::replace: return "replace";
		case revert_write::remove:  return "remove";
		case revert_write::create:  return "create";
		}
		return "replace";
	}

	auto stable_name(const revert_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case revert_refusal::not_recorded:      return "not_recorded";
		case revert_refusal::changed_since_run: return "changed_since_run";
		case revert_refusal::reverted:          return "reverted";
		}
		return "not_recorded";
	}

	auto revert_refusal_words(const revert_refusal aRefusal) -> std::string
	{
		switch (aRefusal) {
		case revert_refusal::not_recorded:      return "Its bytes could not be recorded before the run, so they cannot be restored.";
		case revert_refusal::changed_since_run: return "The file changed after the run: it no longer holds what the run left, so nothing was written.";
		case revert_refusal::reverted:          return "Already reverted.";
		}
		return { };
	}

	auto decide_revert(const run_change& aChange, const std::optional<std::vector<std::uint8_t>>& aNow) -> std::expected<revert_plan, revert_refusal>
	{
		if (aChange.State == run_change_state::reverted) {
			return std::unexpected{ revert_refusal::reverted };
		}
		if (!aChange.Revertible) {
			return std::unexpected{ revert_refusal::not_recorded };
		}
		// Only while the file still holds what the run left (RFC-BPR-0113's rule).
		if (aNow != aChange.After) {
			return std::unexpected{ revert_refusal::changed_since_run };
		}
		if (!aChange.Before) {
			return revert_plan{ .Write = revert_write::remove, .Path = aChange.Path, .Expected = aChange.After.value_or(std::vector<std::uint8_t>{ }) };
		}
		if (!aChange.After) {
			return revert_plan{ .Write = revert_write::create, .Path = aChange.Path, .Bytes = *aChange.Before };
		}
		return revert_plan{ .Write = revert_write::replace, .Path = aChange.Path, .Expected = *aChange.After, .Bytes = *aChange.Before };
	}

	auto with_state(std::vector<run_change> aChanges, const std::string_view aPath, const run_change_state aState) -> std::vector<run_change>
	{
		for (auto& change : aChanges) {
			if (change.Path == aPath) {
				change.State = aState;
			}
		}
		return aChanges;
	}

	auto kept_paths(const std::span<const run_change> aChanges) -> std::vector<std::string>
	{
		auto paths = std::vector<std::string>{ };
		for (const auto& change : aChanges) {
			if (change.State == run_change_state::kept) {
				paths.push_back(change.Path);
			}
		}
		return paths;
	}

	auto hand_edited(const std::span<const run_change> aEarlier, const recorded_worktree& aRecorded) -> std::vector<std::string>
	{
		auto paths = std::vector<std::string>{ };
		for (const auto& change : aEarlier) {
			// Only an uncommitted file's bytes are recorded; one committed
			// since, or put back to the head, is not the author's edit here.
			const auto found = std::ranges::lower_bound(aRecorded.Files, change.Path, std::less<>{ }, &recorded_file::Path);
			if (found == aRecorded.Files.end() || found->Path != change.Path) {
				continue;
			}
			// A reverted file holds what was there before the run until the
			// author edits it again.
			if (found->Bytes != (change.State == run_change_state::reverted ? change.Before : change.After)) {
				paths.push_back(change.Path);
			}
		}
		std::ranges::sort(paths);
		return paths;
	}

	auto report_ref_changes(const recorded_worktree& aRecorded, const std::string_view aSourceBranch, const std::string_view aBranchAfter, const std::optional<git_commit_oid>& aHeadAfter,
							const std::span<const worktree_ref> aRefsAfter) -> change_run_ref_report
	{
		auto report           = change_run_ref_report{ .HeadBefore = aRecorded.Head, .HeadAfter = aHeadAfter, .BranchAfter = std::string{ aBranchAfter } };
		report.HeadMoved      = aRecorded.Head != aHeadAfter;
		report.BranchSwitched = aBranchAfter != aSourceBranch;
		if (aRecorded.RefDigest) {
			// [[BPR-2664]]. Kept as a digest: a move is found, not named.
			auto after = std::vector<worktree_ref>{ aRefsAfter.begin(), aRefsAfter.end() };
			std::ranges::sort(after);
			const auto [first, last] = std::ranges::unique(after, { }, &worktree_ref::Name);
			after.erase(first, last);
			// The recorded branch's own head moving is the head moving, said by itself.
			report.RefCount     = aRecorded.RefCount;
			report.UnnamedMoved = digest_of(after, "refs/heads/" + aRecorded.Branch) != *aRecorded.RefDigest;
			return report;
		}
		const auto source = "refs/heads/" + std::string{ aSourceBranch };
		auto       before = std::map<std::string, git_commit_oid>{ };
		auto       after  = std::map<std::string, git_commit_oid>{ };
		for (const auto& ref : aRecorded.Refs) {
			before.emplace(ref.Name, ref.Tip);
		}
		for (const auto& ref : aRefsAfter) {
			after.emplace(ref.Name, ref.Tip);
		}
		auto names = std::set<std::string>{ };
		for (const auto& [name, tip] : before) {
			names.insert(name);
		}
		for (const auto& [name, tip] : after) {
			names.insert(name);
		}
		for (const auto& name : names) {
			if (name == source) {
				continue;
			}
			const auto was = before.find(name);
			const auto is  = after.find(name);
			auto       old = was == before.end() ? std::optional<git_commit_oid>{ } : std::optional{ was->second };
			auto       now = is == after.end() ? std::optional<git_commit_oid>{ } : std::optional{ is->second };
			if (old != now) {
				report.Others.push_back({ .Name = name, .Before = old, .After = now });
			}
		}
		return report;
	}

	auto reports_unasked(const change_run_kind aKind, const change_run_ref_report& aReport) noexcept -> bool
	{
		return (!history_run(aKind) && aReport.HeadMoved) || aReport.BranchSwitched || !aReport.Others.empty() || aReport.UnnamedMoved;
	}

	auto ref_report_lines(const change_run_kind aKind, const change_run_ref_report& aReport) -> std::vector<std::string>
	{
		auto lines = std::vector<std::string>{ };
		if (aReport.BranchSwitched) {
			lines.push_back(aReport.BranchAfter.empty() ? std::string{ "The worktree is no longer on this draft's branch: its head is detached." }
														: "The worktree is now on branch " + aReport.BranchAfter + ", not this draft's branch.");
		}
		if (aReport.HeadMoved && !history_run(aKind)) {
			lines.push_back("The branch head moved from " + short_commit(aReport.HeadBefore) + " to " + short_commit(aReport.HeadAfter) + ". A fix run was told to make no commit.");
		}
		if (aReport.UnnamedMoved) {
			lines.push_back("A branch, a tag or the stash changed during the run. This worktree has " + std::to_string(aReport.RefCount)
							+ " of them, more than a run records by name, so which one is not known: git reflog and git stash list show it.");
		}
		for (const auto& moved : aReport.Others) {
			if (moved.Name == stash_ref) {
				// [[BPR-2664]]. Changes put away leave a clean worktree and no commit.
				lines.push_back(!moved.After ? std::string{ "The stash was emptied during the run; it was at " } + short_commit(moved.Before) + "."
											 : "The stash changed during the run (now " + short_commit(moved.After) + "): changes may have been put away there instead of left in your files. git stash list shows them.");
				continue;
			}
			if (!moved.Before) {
				lines.push_back(ref_words(moved.Name) + " was created at " + short_commit(moved.After) + ".");
			} else if (!moved.After) {
				lines.push_back(ref_words(moved.Name) + " was removed; it was at " + short_commit(moved.Before) + ".");
			} else {
				lines.push_back(ref_words(moved.Name) + " moved from " + short_commit(moved.Before) + " to " + short_commit(moved.After) + ".");
			}
		}
		return lines;
	}

	auto compose_change_run_request(const change_run_request_input& aInput) -> change_run_request
	{
		auto request = change_run_request{ };
		// The brief: what the run may and may not do. The launch's grant is
		// what holds it; these words are what the agent follows.
		request.Instructions = "You are changing files in the author's own Git worktree for a local pull request draft";
		if (!aInput.Title.empty()) {
			request.Instructions += " titled \"" + aInput.Title + "\"";
		}
		if (!aInput.SourceBranch.empty()) {
			request.Instructions += " on branch " + aInput.SourceBranch;
		}
		request.Instructions += ". Your working directory is that worktree.\n\n";
		if (aInput.Kind == change_run_kind::update_from_target) {
			// [[BPR-2602]]. The update's own contract, not the Agent tab's:
			// fetch and merge with the author's Git, and no push of any kind.
			request.Instructions += "You may run Git in this worktree to fetch the pull request's target branch and to merge it into the checked-out branch, committing the merge. "
									"BetterPullReview does not push for you and you must not push: the author looks at the result and sends it with Push. "
									"Never force, reset, rebase, stash, switch or delete branches, move tags, or write to the target branch. Do not change files outside this worktree.";
		} else if (history_run(aInput.Kind)) {
			request.Instructions += "Before starting, check the source branch and exact expected head. Stop if either changed, any tracked edits exist or an operation is in progress. "
									"Use the author's Git only in this worktree. Create commits only on the current draft branch. Do not push, force, reset, stash, switch branches, edit tags or write the target. "
									"Leave unresolved conflicts in place and describe them.";
			if (aInput.Kind == change_run_kind::squash) {
				request.Instructions += " Squash only the draft commits after the given base using a noninteractive rebase. Keep the entire tree identical.";
			} else if (aInput.Kind == change_run_kind::rebase) {
				request.Instructions += " Fetch the named target into its remote-tracking ref and rebase the draft commits onto it.";
			} else {
				request.Instructions += " Fetch the named target into its remote-tracking ref and merge it into this branch. Never rebase.";
			}
		} else {
			request.Instructions += "Change only the files needed to do what is asked. Make no commit, push, branch change, checkout, reset, stash, rebase, merge or tag. "
									"Do not change files outside this worktree. The author reviews every file you change and keeps or reverts each one.";
		}
		if (aInput.Builds) {
			request.Instructions += " You may build and run tests in this worktree to check your change.";
		}
		request.Instructions += "\n\nWhen you are done, say in a few sentences what you changed and why, and anything you could not do.";
		switch (aInput.Kind) {
		case change_run_kind::fix_note:
			request.Question = "Fix: " + aInput.Subject;
			request.Text     = "Fix what this comment on " + subject_place(aInput) + " asks for:\n\n" + aInput.Subject;
			break;
		case change_run_kind::fix_finding:
			request.Question = "Fix: " + aInput.Subject;
			request.Text     = "Fix this finding on " + subject_place(aInput) + ":\n\n" + aInput.Subject;
			break;
		case change_run_kind::fix_feedback:
			// RFC-BPR-0123 AC02. The question is the same whatever the
			// conversations say; their words follow it as quoted data.
			request.Question = aInput.Subject;
			request.Text     = aInput.Subject + "\n\n" + aInput.Data;
			break;
		case change_run_kind::ask_for_change:
			request.Question = aInput.Words;
			request.Text     = "Make this change to " + subject_place(aInput) + ":\n\n" + aInput.Words;
			break;
		case change_run_kind::merge_target:
		case change_run_kind::squash:
		case change_run_kind::rebase:
			request.Question = std::string{ change_run_words(aInput.Kind) };
			request.Question += " (previous head " + aInput.ExpectedHead + ")";
			request.Text = std::string{ change_run_words(aInput.Kind) } + "\nSource branch: " + aInput.SourceBranch + "\nExpected head: " + aInput.ExpectedHead + "\nBase commit: " + aInput.Subject + "\nTarget remote: " + aInput.TargetRepository + "\nTarget branch: " + aInput.TargetRef + "\n";
			break;
		case change_run_kind::update_from_target:
			request.Question = "Update from " + aInput.TargetRef;
			request.Text     = "Update this branch from its pull request's target branch: fetch it from the worktree's remote for the target repository and merge it in.\n\n";
			if (aInput.PullRequest != 0U) {
				request.Text += "Pull request: #" + std::to_string(aInput.PullRequest) + "\n";
			}
			if (!aInput.TargetRepository.empty()) {
				request.Text += "Target repository: " + aInput.TargetRepository + "\n";
			}
			request.Text += std::string{ update_target_line } + aInput.TargetRef + "\n";
			if (!aInput.SourceBranch.empty()) {
				request.Text += "Branch: " + aInput.SourceBranch + "\n";
			}
			if (!aInput.ExpectedHead.empty()) {
				request.Text += "Expected head: " + aInput.ExpectedHead + "\n\nIf the branch's head is not the expected head, stop and say so before changing anything.";
			}
			if (!aInput.Guidance.empty()) {
				request.Text += "\n\nUpdate guidance:\n" + aInput.Guidance;
			}
			break;
		}
		if (aInput.Kind != change_run_kind::ask_for_change && !aInput.Words.empty()) {
			request.Text += "\n\nThe author adds: " + aInput.Words;
		}
		return request;
	}
} // namespace bpr::core
