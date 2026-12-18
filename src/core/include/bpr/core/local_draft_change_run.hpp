#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_LOCAL_DRAFT_CHANGE_RUN_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_LOCAL_DRAFT_CHANGE_RUN_HPP

#include "bpr/core/epoch_model.hpp"
#include "bpr/core/local_changes.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief RFC-BPR-0115 ([[BPR-2068]]). A change run: an agent turn whose
/// working folder is a local draft's own worktree and which may change files
/// there, under the Edits this worktree grant.
/// \details Pure decisions over what the host observed: whether a run may
/// start and why not, the worktree's state recorded before it, the run's
/// changes (every file that differs from that state), whether Revert may
/// write and what, the report of branches and tags that moved, and the text
/// a run is briefed with. Nothing here reads a file, runs Git or starts an
/// agent; the host records and observes through its isolated readers and the
/// worktree write port and hands the facts in.
namespace bpr::core {
	/// \brief What a change run is for. The first three are fix runs, which
	/// change files and make no commit; the last three are history runs
	/// ([[BPR-2070]]), which may also run the author's Git to fetch the
	/// target and create commits on the draft's branch.
	enum class change_run_kind : std::uint8_t {
		/// Fix on a Local comment of the draft.
		fix_note,
		/// Fix on a finding card of the draft's whole-change conversation.
		fix_finding,
		/// Ask for a change…: the whole change or attached lines, with the author's words.
		ask_for_change,
		merge_target,
		squash,
		rebase,
		/// [[BPR-2602]], owner 2026-12-09. Update from target with agent: a
		/// pull request the author opened, in the author's own worktree. A
		/// history run: it fetches the pull request's target branch and
		/// merges it in, and never pushes; Author's Push sends the result.
		update_from_target,
		/// RFC-BPR-0123 ([[BPR-2109]]). Fix accepted items, or one feedback
		/// item's Fix: a fix run over the items whose disposition is Fix.
		fix_feedback,
	};
	[[nodiscard]] auto stable_name(change_run_kind aKind) noexcept -> std::string_view;
	/// \brief The control's name: "Fix", "Ask for a change", "Merge target
	/// in", "Squash commits", "Rebase onto target".
	[[nodiscard]] auto change_run_words(change_run_kind aKind) noexcept -> std::string_view;
	/// \brief Whether the run rewrites or extends the branch's history.
	[[nodiscard]] constexpr auto history_run(const change_run_kind aKind) noexcept -> bool
	{
		return aKind == change_run_kind::merge_target || aKind == change_run_kind::squash || aKind == change_run_kind::rebase || aKind == change_run_kind::update_from_target;
	}

	// --- Update from target ([[BPR-2602]]) ------------------------------------------

	/// \brief What decides whether Author offers Update from target with agent.
	struct update_from_target_facts
	{
		/// The author's own Git is qualified on this platform ([[BPR-2588]]).
		bool AuthorGit = false;
		/// The window shows a pull request the viewer opened, open on GitHub,
		/// in its author's own worktree (the draft is on GitHub).
		bool OwnPullRequest = false;
		/// The worktree's change runs are composed: it is readable, and an
		/// agent can be asked to change it.
		bool Worktree = false;
		/// The pull request's target branch, without `refs/heads/`.
		std::string TargetRef;

		auto operator<=>(const update_from_target_facts&) const = default;
	};
	/// \brief Whether Update from target with agent is offered at all, in
	/// Author and as Overview Status's shortcut to it. Where it is offered,
	/// `decide_change_run(update_from_target, …)` says whether it may start
	/// now and why not. Pure.
	[[nodiscard]] auto update_from_target_offered(const update_from_target_facts& aFacts) noexcept -> bool;
	/// \brief The row's and the button's tooltip: what the run does and that
	/// it pushes nothing.
	[[nodiscard]] auto update_from_target_tooltip(std::string_view aAgent, std::string_view aTargetRef) -> std::string;

	/// \brief The thread a draft's Changes session keeps its turns under
	/// (P07): one per draft and agent, bound to the worktree, so it continues
	/// across candidates.
	inline constexpr std::string_view local_changes_thread = "changes";

	// --- The grant ------------------------------------------------------------------

	/// \brief The grant line's fourth value, beside RFC-BPR-0104's three.
	inline constexpr std::string_view edits_worktree_words = "Edits this worktree";
	/// \brief The question the first change run for a local draft and agent
	/// asks. With `aBuilds` (Build and run tests is on for the agent) it says
	/// that building runs this repository's code. Never calls the grant a sandbox.
	[[nodiscard]] auto worktree_grant_question(std::string_view aAgent, std::string_view aWorktree, bool aBuilds) -> std::string;
	/// \brief The grant toggle's tooltip: what the grant allows and that the
	/// agent's own permission system is what holds it.
	[[nodiscard]] auto worktree_grant_tooltip(std::string_view aAgent, bool aGranted) -> std::string;

	// --- Starting ---------------------------------------------------------------------

	/// \brief What decides whether a change run may start now.
	struct change_run_facts
	{
		/// The window shows a local draft; false for a pull request review,
		/// which can never be given the grant.
		bool LocalDraft = true;
		/// [[BPR-2588]]. The author's own Git is qualified on this platform
		/// (RFC-BPR-0114: macOS and Linux). A change run records the worktree
		/// through it, so where it is not, no change run is offered.
		bool AuthorGit = true;
		/// The author's own worktree is known and readable.
		bool Worktree = true;
		/// An agent that can be granted a worktree is chosen.
		bool Agent = true;
		/// Another change run is running in this draft.
		bool Running = false;
		/// Anything else of the draft is with the agent (a question or a check).
		bool Asking = false;
		/// The worktree holds something the current candidate does not
		/// describe: a refresh would capture a successor. [[BPR-2683]]: it
		/// holds every change run but a feedback fix, which is briefed from
		/// the reviewers' words and not from the capture, and is started from
		/// a report that offers no Refresh.
		bool RefreshPending = false;
		/// The checked-out branch, and the draft's source branch.
		std::string Branch;
		std::string SourceBranch;
		/// An editor in the draft has unsaved edits.
		bool UnsavedEdits = false;
		// History runs ([[BPR-2070]]).
		/// A tracked file has uncommitted changes, staged or not.
		bool TrackedChanges = false;
		/// The current candidate includes working files: it is not fully committed.
		bool                          CandidateUncommitted = false;
		std::optional<git_commit_oid> Head;
		std::optional<git_commit_oid> CandidateHead;
		/// [[BPR-2664]]. GitHub's branch has commits this one lacks, or a tip
		/// the worktree does not have (`local_push_state` behind, diverged or
		/// unknown_tip): what a feedback fix changed could not be pushed, so
		/// none starts until the branch has them.
		bool PullRequestAhead = false;

		auto operator<=>(const change_run_facts&) const = default;
	};

	/// \brief Why a change run may not start, first reason first.
	enum class change_run_block : std::uint8_t {
		none,
		pull_request_review,
		no_worktree,
		no_agent,
		running,
		asking,
		other_branch,
		unsaved_edits,
		refresh_pending,
		// History runs.
		candidate_uncommitted,
		tracked_changes,
		head_not_candidate,
		/// [[BPR-2588]]. The author's Git is not qualified on this platform.
		author_git_unqualified,
		/// [[BPR-2664]]. A feedback fix on a branch GitHub's is ahead of.
		pull_request_ahead,
	};
	[[nodiscard]] auto stable_name(change_run_block aBlock) noexcept -> std::string_view;
	/// \brief [[BPR-2588]]. Whether the controls that start a change run are
	/// shown at all. They are absent where the author's Git is not qualified,
	/// as RFC-BPR-0114's Commit… and Push are; every other block leaves them
	/// shown and says why they are unavailable.
	[[nodiscard]] constexpr auto change_run_offered(const change_run_block aBlock) noexcept -> bool
	{
		return aBlock != change_run_block::author_git_unqualified;
	}
	/// \brief The grant is not decided here: the host asks it once a run may
	/// otherwise start. Pure.
	[[nodiscard]] auto decide_change_run(change_run_kind aKind, const change_run_facts& aFacts) -> change_run_block;
	/// \brief The reason in the author's words; empty for none.
	[[nodiscard]] auto change_run_block_words(change_run_block aBlock, std::string_view aSourceBranch = { }) -> std::string;

	/// \brief What a running change run makes unavailable in its draft.
	enum class change_run_exclusion : std::uint8_t {
		change_run,
		save,
		commit,
		push,
	};
	/// \brief Why Save, Commit…, Push and a second change run are unavailable
	/// while a run is running. Read-only conversations continue.
	inline constexpr std::string_view change_run_exclusion_words = "Unavailable while the agent changes this worktree.";

	// --- The recorded state -------------------------------------------------------------

	/// \brief The most refs one record keeps by name. [[BPR-2664]]: a
	/// worktree with more is recorded by their count and one digest, so a run
	/// still starts and a moved ref is still found, though not named. The
	/// owner's fix run never started in a repository with more tags than
	/// this, and nothing said so.
	inline constexpr std::size_t maximum_recorded_refs = 4096U;
	/// \brief The most refs one read gives; a worktree with more is refused, by name.
	inline constexpr std::size_t maximum_read_refs = 262'144U;
	/// \brief The stash's ref, recorded with the branches and tags: a run
	/// that put changes away there leaves a clean worktree and no commit.
	inline constexpr std::string_view stash_ref = "refs/stash";
	/// \brief The most bytes of one file, and of all files, a record keeps.
	/// A file past either is named, and Revert is not offered for it.
	inline constexpr std::uint64_t maximum_recorded_file_bytes  = 8ULL * 1024ULL * 1024ULL;
	inline constexpr std::uint64_t maximum_recorded_total_bytes = 64ULL * 1024ULL * 1024ULL;
	/// \brief The most uncommitted files one record keeps the bytes of.
	inline constexpr std::size_t maximum_recorded_files = 2048U;

	/// \brief A branch or tag and the commit it names: `refs/heads/…` or `refs/tags/…`.
	struct worktree_ref
	{
		std::string    Name;
		git_commit_oid Tip;

		auto operator<=>(const worktree_ref&) const = default;
	};

	/// \brief One file with uncommitted changes as it was before the run: its
	/// exact bytes, or none when it was absent (deleted and not committed).
	struct recorded_file
	{
		std::string                              Path;
		std::optional<std::vector<std::uint8_t>> Bytes;

		auto operator<=>(const recorded_file&) const = default;
	};

	/// \brief One uncommitted path the host tried to capture: its bytes, none
	/// for an absent file, or not captured (unreadable, a link, past a bound).
	struct capture_attempt
	{
		std::string                              Path;
		std::optional<std::vector<std::uint8_t>> Bytes;
		bool                                     Captured = true;

		auto operator<=>(const capture_attempt&) const = default;
	};

	/// \brief The worktree's state before a run: the branch and its head,
	/// every other branch and tag, and the bytes of every uncommitted file.
	struct recorded_worktree
	{
		std::string                   Branch;
		std::optional<git_commit_oid> Head;
		/// Sorted by name. Empty when `RefDigest` stands for them.
		std::vector<worktree_ref> Refs;
		/// [[BPR-2664]]. More refs than are kept by name: how many, and the
		/// SHA-256 of their sorted names and tips.
		std::size_t                                 RefCount = 0U;
		std::optional<std::array<std::uint8_t, 32>> RefDigest;
		/// Sorted by path.
		std::vector<recorded_file> Files;
		/// Uncommitted paths whose bytes could not be captured within the
		/// bounds, sorted. The run starts only once the author accepted that
		/// these cannot be reverted.
		std::vector<std::string> Uncaptured;

		auto operator<=>(const recorded_worktree&) const = default;
	};

	/// \brief The format `parse_worktree_refs` reads, one ref a line.
	inline constexpr std::string_view worktree_ref_format = "%(refname)%00%(objectname)";
	/// \brief Reads `git for-each-ref --format=<worktree_ref_format> refs/heads
	/// refs/tags`. None when a line is malformed or there are more than
	/// `maximum_read_refs`. `refs/stash` is read with them.
	[[nodiscard]] auto parse_worktree_refs(std::string_view aOutput) -> std::optional<std::vector<worktree_ref>>;

	/// \brief Records the state from what the host read. Attempts past
	/// `maximum_recorded_files`, `maximum_recorded_file_bytes` or the total
	/// are moved to `Uncaptured`; duplicates keep the first. More refs than
	/// `maximum_recorded_refs` are kept as a count and a digest. None when
	/// there are more than `maximum_read_refs`. Pure.
	[[nodiscard]] auto record_worktree(std::string aBranch, std::optional<git_commit_oid> aHead, std::vector<worktree_ref> aRefs, std::vector<capture_attempt> aAttempts)
		-> std::optional<recorded_worktree>;
	/// \brief The question asked before a run when files could not be
	/// captured, naming each (at most eight, then how many more).
	[[nodiscard]] auto uncaptured_question(std::span<const std::string> aPaths) -> std::string;

	// --- The run's changes --------------------------------------------------------------

	/// \brief The paths to compare after a run: every recorded path, every
	/// path that differs between the recorded head and the worktree now, and
	/// every untracked path now. Sorted, each once.
	[[nodiscard]] auto change_run_paths(const recorded_worktree& aRecorded, std::span<const std::string> aChangedSinceHead, std::span<const std::string> aUntracked)
		-> std::vector<std::string>;

	/// \brief One compared path: its bytes as recorded (the record's own, or
	/// the recorded head's blob for a path that was clean) and on disk now.
	/// None is an absent file; not known is a side that could not be read.
	struct change_run_observation
	{
		std::string                              Path;
		std::optional<std::vector<std::uint8_t>> Before;
		bool                                     BeforeKnown = true;
		std::optional<std::vector<std::uint8_t>> After;
		bool                                     AfterKnown = true;

		auto operator<=>(const change_run_observation&) const = default;
	};

	enum class run_change_kind : std::uint8_t {
		created,
		modified,
		deleted,
	};
	[[nodiscard]] auto stable_name(run_change_kind aKind) noexcept -> std::string_view;

	/// \brief What the author decided for one changed file.
	enum class run_change_state : std::uint8_t {
		/// Neither yet: the file stays as the run left it and is not selected.
		pending,
		/// Selected for the successor candidate.
		kept,
		/// The recorded bytes were written back.
		reverted,
	};
	[[nodiscard]] auto stable_name(run_change_state aState) noexcept -> std::string_view;

	/// \brief One file of the run's changes.
	struct run_change
	{
		std::string     Path;
		run_change_kind Kind = run_change_kind::modified;
		/// The recorded bytes (none: absent) and the bytes the run left.
		std::optional<std::vector<std::uint8_t>> Before;
		std::optional<std::vector<std::uint8_t>> After;
		/// The recorded bytes are known, so Revert can restore them.
		bool             Revertible = true;
		run_change_state State      = run_change_state::pending;

		auto operator<=>(const run_change&) const = default;
	};

	/// \brief Every observed path whose bytes differ from the record, in path
	/// order. A path whose recorded side is not known is listed and is not
	/// revertible; one whose disk side is not known is listed as modified.
	[[nodiscard]] auto compare_change_run(std::span<const change_run_observation> aObserved) -> std::vector<run_change>;

	// --- Keep and Revert ------------------------------------------------------------------

	/// \brief What Revert writes through the worktree write port.
	enum class revert_write : std::uint8_t {
		/// Replace the run's bytes with the recorded ones.
		replace,
		/// Remove a file the run created.
		remove,
		/// Restore a file the run deleted.
		create,
	};
	[[nodiscard]] auto stable_name(revert_write aWrite) noexcept -> std::string_view;

	struct revert_plan
	{
		revert_write Write = revert_write::replace;
		std::string  Path;
		/// The bytes the file must still hold (the run's), for replace and remove.
		std::vector<std::uint8_t> Expected;
		/// The recorded bytes, for replace and create.
		std::vector<std::uint8_t> Bytes;

		auto operator<=>(const revert_plan&) const = default;
	};

	enum class revert_refusal : std::uint8_t {
		/// The recorded bytes could not be captured before the run.
		not_recorded,
		/// The file no longer holds what the run left.
		changed_since_run,
		/// Already reverted.
		reverted,
	};
	[[nodiscard]] auto stable_name(revert_refusal aRefusal) noexcept -> std::string_view;
	[[nodiscard]] auto revert_refusal_words(revert_refusal aRefusal) -> std::string;

	/// \brief Revert's plan, given the file's bytes on disk now (none:
	/// absent): only while the file still holds what the run left. Pure.
	[[nodiscard]] auto decide_revert(const run_change& aChange, const std::optional<std::vector<std::uint8_t>>& aNow) -> std::expected<revert_plan, revert_refusal>;

	/// \brief The changes with `aPath` in state `aState`; unchanged when no
	/// change has that path.
	[[nodiscard]] auto with_state(std::vector<run_change> aChanges, std::string_view aPath, run_change_state aState) -> std::vector<run_change>;
	/// \brief The paths kept, in order: what the refresh selects.
	[[nodiscard]] auto kept_paths(std::span<const run_change> aChanges) -> std::vector<std::string>;
	/// \brief RFC-BPR-0145 ([[BPR-2572]]). The files an earlier run changed
	/// that the author has edited since: recorded before the next run, they
	/// no longer hold what that run left, or for a reverted file what the
	/// revert put back. One no longer uncommitted is not among them. Sorted.
	/// Pure.
	[[nodiscard]] auto hand_edited(std::span<const run_change> aEarlier, const recorded_worktree& aRecorded) -> std::vector<std::string>;

	// --- What else moved ------------------------------------------------------------------

	/// \brief A branch or tag the run created, moved or removed.
	struct ref_movement
	{
		std::string                   Name;
		std::optional<git_commit_oid> Before;
		std::optional<git_commit_oid> After;

		auto operator<=>(const ref_movement&) const = default;
	};

	/// \brief What BPR reports after a run without the agent's word.
	struct change_run_ref_report
	{
		/// The draft's branch head moved: for a fix run, something it did
		/// not ask for; for a history run, the result.
		bool                          HeadMoved = false;
		std::optional<git_commit_oid> HeadBefore;
		std::optional<git_commit_oid> HeadAfter;
		/// The checked-out branch is no longer the draft's.
		bool        BranchSwitched = false;
		std::string BranchAfter;
		/// Every other branch or tag that changed, by name.
		std::vector<ref_movement> Others;
		/// [[BPR-2664]]. The record held a digest, and the refs no longer
		/// match it: one moved, and which is not known. `RefCount` is how
		/// many the worktree had.
		bool        UnnamedMoved = false;
		std::size_t RefCount     = 0U;

		auto operator<=>(const change_run_ref_report&) const = default;
	};

	/// \brief Compares the refs after a run with the record. `aSourceBranch`
	/// is the draft's branch, without `refs/heads/`. Pure.
	[[nodiscard]] auto report_ref_changes(const recorded_worktree& aRecorded, std::string_view aSourceBranch, std::string_view aBranchAfter, const std::optional<git_commit_oid>& aHeadAfter,
										  std::span<const worktree_ref> aRefsAfter) -> change_run_ref_report;
	/// \brief Whether the report names anything a run of `aKind` did not ask
	/// for: a fix run's moved head, a switched branch, or any other ref.
	[[nodiscard]] auto reports_unasked(change_run_kind aKind, const change_run_ref_report& aReport) noexcept -> bool;
	/// \brief The report's lines, each naming what moved: short commit
	/// names, never the agent's account of it.
	[[nodiscard]] auto ref_report_lines(change_run_kind aKind, const change_run_ref_report& aReport) -> std::vector<std::string>;

	/// \brief [[BPR-2602]], owner 2026-12-10: "check box is right after you
	/// start the merge. Where the push will show up... like github auto-merge
	/// option". What happens to an update's result once the run ended.
	enum class update_push_step : std::uint8_t {
		/// No update ended, or GitHub's branch is not read again yet.
		none,
		/// The merge did not finish cleanly (still merging, conflicts or
		/// uncommitted files left, nothing merged, another ref moved): nothing
		/// is pushed or offered; the author looks at the worktree.
		unfinished,
		/// A clean merge, Push when the merge finishes off: Author's Push row
		/// offers it and the author presses it.
		offer,
		/// A clean merge, the choice on: BetterPullReview presses Author's
		/// Push for this run, which rechecks GitHub's branch and never forces.
		push,
		/// A clean merge, the choice on, but GitHub's branch moved since (the
		/// push would not be a fast-forward): nothing is pushed, and the row
		/// says so.
		refused,
		/// The push this run chose went to GitHub.
		pushed,
		/// The push this run chose ran and did not go; Author's push row
		/// says why.
		push_failed,
	};
	/// \brief The run left a clean merge: the branch's head moved, it is
	/// still the draft's branch, no other branch or tag moved, and nothing
	/// tracked is uncommitted or unmerged. Pure.
	[[nodiscard]] auto update_settled(const change_run_ref_report& aReport, const local_worktree_status& aStatus) noexcept -> bool;
	/// \brief The step after an update ended, once GitHub's branch was read
	/// again (`aPush`). Pure.
	[[nodiscard]] auto decide_update_push(bool aSettled, bool aPushWhenDone, const local_push_decision& aPush) noexcept -> update_push_step;
	/// \brief What the update row says about the step; empty for `none`.
	[[nodiscard]] auto update_push_words(update_push_step aStep, std::string_view aTargetRef) -> std::string;
	/// \brief The per-run choice's label, beside the running update.
	inline constexpr std::string_view update_push_when_done_words = "Push when the merge finishes";

	// --- The request ----------------------------------------------------------------------

	/// \brief What one change run is asked to do.
	struct change_run_request_input
	{
		change_run_kind Kind = change_run_kind::ask_for_change;
		std::string     Title;
		std::string     SourceBranch;
		/// The author's instruction (Ask for a change…) or added words.
		std::string Words;
		/// The note or finding being fixed, verbatim.
		std::string Subject;
		/// The path and lines it is about; empty and zero for the whole change.
		std::string   Path;
		std::uint32_t FirstLine = 0U;
		std::uint32_t LastLine  = 0U;
		/// Build and run tests is on: the run may build and test here.
		bool Builds = false;
		/// [[BPR-2602]]. Update from target: the pull request's number, its
		/// target repository (`host/owner/name`) and branch, and the head
		/// GitHub reported, which the worktree's branch must still be at.
		std::uint64_t PullRequest = 0U;
		std::string   TargetRepository;
		std::string   TargetRef;
		std::string   ExpectedHead;
		/// Settings → Prompts' Update from target: the author's guidance.
		std::string Guidance;
		/// RFC-BPR-0123 ([[BPR-2109]]). A feedback fix: the answer's form and
		/// the marked quoted data, sent after the question and kept on no turn.
		std::string Data;

		auto operator<=>(const change_run_request_input&) const = default;
	};
	/// \brief The brief and the message, as a check's request is split.
	struct change_run_request
	{
		std::string Instructions;
		std::string Text;
		/// The author's turn the Changes session records.
		std::string Question;

		auto operator<=>(const change_run_request&) const = default;
	};
	/// \brief The line of an update's message that names the target branch,
	/// for the fixture agent and a course to read.
	inline constexpr std::string_view update_target_line = "Target branch: ";
	/// \brief A fix run is told to change files and to make no commit, push or
	/// branch change; nothing it is told grants it more than the launch does.
	/// [[BPR-2602]]. An update from target is told it may fetch the target and
	/// merge it with the author's Git, and that it pushes nothing: nothing in
	/// its brief asks for a push.
	[[nodiscard]] auto compose_change_run_request(const change_run_request_input& aInput) -> change_run_request;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_LOCAL_DRAFT_CHANGE_RUN_HPP
