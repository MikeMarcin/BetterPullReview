#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_AUTHOR_REVISE_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_AUTHOR_REVISE_HPP

/// \file
/// \brief [[BPR-2196]], RFC-BPR-0112 as the owner reshaped it on 2026-11-15
/// (design `local-draft-workflow-v2`). Author is the author's mode: whether a
/// window offers it, which mode a window opens in, the one handoff at the end
/// of Author's bar, and the author's checklist in its Workflow tab.

#include "bpr/core/local_changes.hpp"
#include "bpr/core/local_draft.hpp"
#include "bpr/core/local_draft_publication.hpp"
#include "bpr/core/workflow_action.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace bpr::core {
	/// \brief Which of the author's three cases a window shows.
	///
	/// \details The owner, 2026-11-15: the design "works for a Local PR, an
	/// existing Draft PR that we own, and a live PR we need to make revisions
	/// to". The third is named for the author's work, never for why: "Sent
	/// back is too strong".
	enum class author_case : std::uint8_t {
		/// A local draft whose pull request does not exist yet.
		local_draft,
		/// A draft pull request the viewer opened.
		draft_pull_request,
		/// An open pull request the viewer opened, being revised.
		open_pull_request,
	};
	[[nodiscard]] auto stable_name(author_case aCase) noexcept -> std::string_view;

	/// \brief What a window knows when it decides whether Author is offered.
	struct author_facts
	{
		/// A local draft shows: always the author's own worktree.
		bool LocalDraft = false;
		/// The local draft's pull request exists (it is linked or associated).
		bool Linked = false;
		/// A pull request read from GitHub shows.
		bool PullRequest = false;
		/// The pull request's author and the signed-in viewer, by login.
		std::string_view Author;
		std::string_view Viewer;
		/// The pull request is open: not closed and not merged.
		bool Open = false;
		/// The pull request is a draft. A linked local draft that has no read
		/// says true: Create Draft PR makes a draft.
		bool Draft = true;
	};

	/// \brief The author's case, or none: Author is absent.
	///
	/// \details A local draft is always its author's. A pull request is the
	/// viewer's when its author is the signed-in login (`same_login`) and it
	/// is open; anyone else's pull request, an anonymous read and a closed
	/// one offer no Author.
	[[nodiscard]] auto author_case_of(const author_facts& aFacts) noexcept -> std::optional<author_case>;

	/// \brief The window's four modes, in the switcher's order (their keys'
	/// order: Command-1 to Command-4).
	///
	/// \details RFC-BPR-0146 ([[BPR-2576]]): Threads is a layout of Discuss,
	/// not a mode, and Author moved from Command-5 to Command-4.
	enum class author_mode : std::uint8_t {
		overview,
		review,
		discuss,
		author,
	};
	[[nodiscard]] auto stable_name(author_mode aMode) noexcept -> std::string_view;

	/// \brief The mode a window opens a local draft in.
	///
	/// \details The owner's accepted default: a local draft (linked to its
	/// pull request or not) opens in Author, the mode it was shown for;
	/// otherwise as `aOtherwise` says. After that the window reopens it in the
	/// mode it was left in (`aLeftIn`), unless that mode is Author and Author
	/// is no longer offered. A local draft has no Discuss until its pull
	/// request exists, so a draft left there opens in Author. [[BPR-2689]]: a
	/// pull request read from GitHub does not come here; it opens as the
	/// window's setting says (`pull_request_opening_mode`).
	[[nodiscard]] auto opening_mode(std::optional<author_case> aCase, std::optional<author_mode> aLeftIn, author_mode aOtherwise) noexcept -> author_mode;

	/// \brief [[BPR-2689]]. The mode a pull request read from GitHub opens
	/// in, once the window knows whether it is the viewer's.
	///
	/// \details The owner, 2026-12-18: "I think we should stop automatically
	/// switching to author mode when loading a PR where it's available" and
	/// "there's already a setting for opening in review that doesn't include
	/// author ... author probably belongs there in the settings". The pull
	/// request opens in the setting's mode (`aSetting`, already resolved for
	/// Last used); Author only when the setting says Author and Author is
	/// offered (`aCase`), and Overview when it says Author but is not.
	[[nodiscard]] auto pull_request_opening_mode(std::optional<author_case> aCase, author_mode aSetting) noexcept -> author_mode;

	/// \brief [[BPR-2652]]. Why Discuss is not offered where a window
	/// stands, or none: it is offered.
	enum class discuss_refusal : std::uint8_t {
		none,
		/// A local draft whose pull request does not exist yet has no
		/// conversation.
		no_pull_request,
		/// The local draft's pull request exists, but the window has not
		/// read its conversation: it holds none, or another pull request's.
		conversation_unread,
	};
	[[nodiscard]] auto stable_name(discuss_refusal aRefusal) noexcept -> std::string_view;

	/// \brief What a window knows when it decides whether Discuss is offered.
	struct discuss_facts
	{
		/// The local draft shown; none on a pull request read from GitHub.
		const local_draft* Draft = nullptr;
		/// The pull request whose conversation the window has read: its
		/// owner, its repository and its number, zero when it read none.
		std::string_view ReadOwner;
		std::string_view ReadRepository;
		std::uint64_t    ReadNumber = 0U;
	};

	/// \brief [[BPR-2652]]. Decides whether Discuss is offered.
	///
	/// \details The owner, 2026-12-16, in Author on a pull request opened as
	/// a local draft with a worktree: "discuss (cmd+3) doesn't work at all."
	/// Discuss is the pull request's conversation. A pull request read from
	/// GitHub always offers it. A local draft offers it once its pull request
	/// exists (associated or linked, `draft_on_github`) and the window has
	/// read that pull request's conversation, as Address feedback leaves it:
	/// the same owner and repository (without regard to ASCII case, as GitHub
	/// compares them) and number. Before the pull request exists Discuss
	/// waits, as design `local-draft-pr-window-v1` draws it.
	[[nodiscard]] auto discuss_refusal_of(const discuss_facts& aFacts) noexcept -> discuss_refusal;

	/// \brief [[BPR-2684]]. Where what a window shows lives.
	///
	/// \details The owner, 2026-12-18, on a pull request of theirs opened with
	/// its worktree: "it is on GitHub already so I don't understand why it says
	/// local draft in my title header". A window showed its draft surface for
	/// two different things and named both a local draft. They are told apart
	/// here, and nowhere else: a pull request that exists on GitHub is never a
	/// local draft, whatever worktree it has on this computer.
	enum class window_subject : std::uint8_t {
		/// A pull request read from GitHub, with no worktree of its author's.
		pull_request,
		/// A local draft whose pull request does not exist yet: it is only on
		/// this computer.
		local_draft,
		/// The author's own worktree of a pull request that is on GitHub
		/// (`draft_on_github`): associated with it, or published from here.
		pull_request_worktree,
	};
	[[nodiscard]] auto stable_name(window_subject aSubject) noexcept -> std::string_view;

	/// \brief [[BPR-2684]]. Classifies what a window shows from the draft it
	/// shows; none is a pull request read from GitHub.
	[[nodiscard]] auto window_subject_of(const local_draft* aDraft) noexcept -> window_subject;

	/// \brief [[BPR-2684]]. The one chip beside the name in the title row.
	enum class title_chip : std::uint8_t {
		none,
		/// "Local": a local draft, not on GitHub.
		local,
		/// "Draft": GitHub's draft pull request ([[BPR-1852]]).
		draft,
	};
	[[nodiscard]] auto stable_name(title_chip aChip) noexcept -> std::string_view;

	/// \brief What the title row's name is decided from.
	struct title_facts
	{
		/// The local draft shown; none on a pull request read from GitHub.
		const local_draft* Draft = nullptr;
		/// The pull request the window has read: its owner, its repository and
		/// its number, zero when it read none.
		std::string_view ReadOwner;
		std::string_view ReadRepository;
		std::uint64_t    ReadNumber = 0U;
		/// That pull request is an open draft on GitHub.
		bool ReadDraft = false;
	};

	/// \brief How the title row names what the window shows.
	struct title_identity
	{
		window_subject Subject = window_subject::pull_request;
		title_chip     Chip    = title_chip::none;
		/// The pull request's number once it is on GitHub; zero for a local
		/// draft, and for a pull request named by the window's own read.
		std::uint64_t Number = 0U;
		/// The window has read the very pull request the worktree is of: its
		/// name on GitHub (owner, repository, number and title) stands.
		bool Read = false;

		auto operator==(const title_identity&) const -> bool = default;
	};

	/// \brief [[BPR-2684]]. Decides the title row's name and its chip.
	///
	/// \details A local draft is named by its title and wears the chip Local,
	/// in the place and the shape of GitHub's Draft chip; the owner: "I don't
	/// understand why that's not a chip like draft is And it should probably
	/// just say local at that point." A pull request's worktree is named as
	/// its pull request and never wears Local. It wears Draft only when the
	/// window has read that pull request and GitHub says it is a draft; what
	/// GitHub has not said is not guessed.
	[[nodiscard]] auto decide_title_identity(const title_facts& aFacts) noexcept -> title_identity;

	/// \brief [[BPR-2691]]. The author's case of the local draft a window
	/// shows, or none when it shows no draft.
	///
	/// \details The owner, 2026-12-18, of their open pull request opened on
	/// its worktree, whose Workflow drawer read "Draft pull request #418" and
	/// "The draft pull request is on GitHub": a pull request is called a draft
	/// only when GitHub says it is one. A local draft is the local draft case.
	/// A pull request's worktree is a draft pull request when the window has
	/// read that pull request and GitHub says it is an open draft; when the
	/// window has not read it, when its publication from here linked a draft
	/// (what GitHub answered the creation). Otherwise it is the open pull
	/// request being revised: a pull request opened into the worktree from
	/// GitHub and not read is not guessed to be a draft.
	[[nodiscard]] auto draft_author_case(const title_facts& aFacts) noexcept -> std::optional<author_case>;

	/// \brief [[BPR-2691]]. What one of Home's In preparation rows says the
	/// draft is, where a row's reason goes.
	struct preparation_row
	{
		/// `local` for a draft with no pull request: the Local chip, in the
		/// Draft chip's shape ([[BPR-2684]]). `none` for a pull request's
		/// worktree, named by `Words`.
		title_chip Chip = title_chip::local;
		/// "Local", or "Pull request #N" for a draft on GitHub.
		std::string Words = "Local";
		/// The same, said in full for a screen reader and the tooltip.
		std::string Description = "Local draft, not on GitHub";

		auto operator<=>(const preparation_row&) const = default;
	};

	/// \brief [[BPR-2691]]. Decides an In preparation row's reason.
	///
	/// \details The owner, 2026-12-18: Home's rows said "Local draft" for
	/// drafts whose pull request is on GitHub (published from here). Only a
	/// draft with no pull request (`window_subject::local_draft`) says Local,
	/// in the chip; one on GitHub is named as its pull request. Home reads no
	/// pull request, so a pull request is never called a draft here.
	[[nodiscard]] auto decide_preparation_row(const local_draft& aDraft) -> preparation_row;

	/// \brief [[BPR-2684]]. Why a window does not keep per-file review
	/// progress (Seen, Read, Accepted) where it stands, or none: it does.
	enum class progress_refusal : std::uint8_t {
		none,
		/// A local draft whose pull request does not exist. Progress is kept
		/// against a pull request's files as GitHub holds them; a draft's
		/// files change under the author's hands and have nothing to be kept
		/// against until the pull request exists.
		no_pull_request,
		/// The worktree's pull request exists, but the window has not read
		/// it: it holds none, or another pull request's progress.
		pull_request_unread,
	};
	[[nodiscard]] auto stable_name(progress_refusal aRefusal) noexcept -> std::string_view;

	/// \brief [[BPR-2684]]. Decides whether per-file review progress is kept.
	///
	/// \details The owner, 2026-12-18: "the bigger issue is my accept and read
	/// States for each file and controls seem to be completely missing." A
	/// pull request read from GitHub keeps progress. So does its author's
	/// worktree, once the window has read that pull request: the files' marks
	/// and the bar's Seen, Read and Accept are the pull request's own, joined
	/// to the worktree's files by path. The facts are Discuss's
	/// (`discuss_facts`): both ask whether the window has read the pull
	/// request the draft is of.
	[[nodiscard]] auto progress_refusal_of(const discuss_facts& aFacts) noexcept -> progress_refusal;

	/// \brief What the bar's Seen, Read and Accept are decided from for the
	/// file in front.
	struct file_progress_facts
	{
		progress_refusal Refusal = progress_refusal::none;
		/// A local draft or a pull request's worktree shows (none: the pull
		/// request's own review surface, whose selected file is in front).
		bool Worktree = false;
		/// A document (a report, the tour) or Author's Edit view is in front
		/// in place of a comparison.
		bool Comparing = true;
		/// The pull request lists a file at the path in front.
		bool Listed = false;
		/// The receipt the window holds is that file's.
		bool Held = false;

		auto operator==(const file_progress_facts&) const -> bool = default;
	};

	/// \brief Where the bar's Seen, Read and Accept stand.
	struct file_progress
	{
		/// The track is in the bar.
		bool Shown = false;
		/// Its steps act on the file in front.
		bool Live = false;
		/// The window asks its host for the receipt of the pull request's
		/// file at the path in front.
		bool Ask = false;
		/// Why the steps rest when they do; empty while they are live.
		std::string_view Why;

		auto operator==(const file_progress&) const -> bool = default;
	};

	/// \brief [[BPR-2684]]. Decides the bar's Seen, Read and Accept for the
	/// file in front.
	///
	/// \details On a pull request's own surface the selected file is the one
	/// in front, and the track is as it always was. In its author's worktree
	/// the track is shown and acts on the pull request's file at the same
	/// path, once the window holds that file's receipt; until then it rests
	/// and asks for it. A file the pull request does not list (one not pushed
	/// yet) has no progress to keep, and the track says so. A local draft
	/// with no pull request has no track.
	[[nodiscard]] auto decide_file_progress(const file_progress_facts& aFacts) noexcept -> file_progress;

	/// \brief [[BPR-2642]]. The mode a local draft's code is read in when a
	/// person asks for a file of it (a file chosen, Next file, Open first
	/// file, a cited line).
	///
	/// \details The owner, 2026-12-15: "If I click open first file it goes
	/// to review tab, not author". Author and Review both show the draft's
	/// code, so each keeps the reader where they are; Overview, which shows
	/// none, gives way to Review. One case still leaves Author: a stop's
	/// place pressed in the tour's tab (`aTourInFront`), which RFC-BPR-0133
	/// reads in Review with the tour followed beside it.
	[[nodiscard]] auto local_code_mode(author_mode aShown, bool aTourInFront) noexcept -> author_mode;

	/// \brief One tab of the left drawer.
	enum class left_drawer_tab : std::uint8_t {
		files,
		search,
		/// Author's own: the files that would go, the commit box and the push.
		this_update,
		/// Author asking for the pull request's worktree.
		worktree,
	};
	[[nodiscard]] auto stable_name(left_drawer_tab aTab) noexcept -> std::string_view;

	/// \brief What the left drawer's tabs are decided from.
	struct left_drawer_facts
	{
		/// The window stands in Author, on a pull request or draft it offers
		/// Author for.
		bool Authoring = false;
		/// A local draft shows (none: a pull request read from GitHub).
		bool Draft = false;
		/// The author's own Git reads the draft's worktree: This update has
		/// something to list.
		bool AuthorGit = false;

		auto operator==(const left_drawer_facts&) const -> bool = default;
	};

	/// \brief The left drawer's tabs, and the one a mode opens on.
	struct left_drawer_tabs
	{
		bool Files      = false;
		bool Search     = false;
		bool ThisUpdate = false;
		bool Worktree   = false;
		/// The tab in front when the mode is entered, and whenever the tab
		/// in front is one the mode does not have.
		left_drawer_tab Entry = left_drawer_tab::files;

		[[nodiscard]] auto holds(left_drawer_tab aTab) const noexcept -> bool;

		auto operator==(const left_drawer_tabs&) const -> bool = default;
	};

	/// \brief [[BPR-2642]]. Decides the left drawer's tabs.
	///
	/// \details The owner, 2026-12-15: "I also seemingly don't have files or
	/// search in author anymore." [[BPR-2196]] gave Author's left drawer to
	/// This update alone, as design `local-draft-workflow-v2` drew it, and
	/// hid Files and Search there. Author keeps opening on This update, and
	/// now has Files and Search beside it whenever a draft shows: the
	/// candidate's files and Find in files are the author's as they are the
	/// reader's. A pull request with no worktree yet still shows only the
	/// request for one. Outside Author the drawer is Files and Search, as it
	/// always was.
	[[nodiscard]] auto decide_left_drawer_tabs(const left_drawer_facts& aFacts) noexcept -> left_drawer_tabs;

	/// \brief The one handoff at the right end of Author's bar.
	enum class author_handoff : std::uint8_t {
		/// Create Draft PR…: BetterPullReview creates the pull request.
		create_draft_pull_request,
		/// Hand Off Plan…: the workflow's own publisher creates it.
		hand_off_plan,
		/// Ready for review: the draft pull request is marked ready.
		ready_for_review,
		/// Publish update…: the push (RFC-BPR-0124's replies are not built).
		publish_update,
	};
	[[nodiscard]] auto stable_name(author_handoff aHandoff) noexcept -> std::string_view;
	[[nodiscard]] auto author_handoff_of(author_case aCase, workflow_publisher aPublisher) noexcept -> author_handoff;

	/// \brief Where a checklist row stands.
	enum class checklist_section : std::uint8_t {
		/// The workflow's preparation actions.
		prepare,
		/// Getting the pull request onto GitHub, or its state there.
		publish,
		/// What runs once the pull request exists.
		follow_up,
	};

	/// \brief Who runs a row; said once per row.
	enum class checklist_runner : std::uint8_t {
		/// BetterPullReview itself (it reads GitHub, it creates the pull request).
		betterpullreview,
		/// One of the profile's agents, asked in BetterPullReview: the agent accent.
		agent,
		/// A companion program the author runs in their own terminal.
		companion,
		/// The author.
		author,
	};

	/// \brief A row's mark. Only `observed` is filled: BetterPullReview saw
	/// it itself. Everything a companion returns is `reported`, never
	/// `observed` (RFC-BPR-0112 AC09).
	enum class checklist_mark : std::uint8_t {
		/// Not run on this candidate yet.
		not_yet,
		/// It waits for something else first (the pull request, a required
		/// check, a worktree).
		waiting,
		/// Handed off or asked; no answer yet, or the companion asked a question.
		in_hand,
		/// BetterPullReview saw it done.
		observed,
		/// A companion reported it done.
		reported,
		/// A companion reported it not met, failed, stopped or uncertain.
		reported_unmet,
		/// [[BPR-2629]]. BetterPullReview's own step was refused, or its
		/// answer was lost: the row says which, and what to do.
		stopped,
	};
	[[nodiscard]] auto stable_name(checklist_mark aMark) noexcept -> std::string_view;

	/// \brief What a waiting row waits for.
	enum class checklist_wait : std::uint8_t {
		none,
		/// The pull request does not exist yet.
		pull_request,
		/// A required check is not met.
		required_check,
		/// No worktree is associated with the pull request.
		worktree,
		/// [[BPR-2629]]. The branch on GitHub is not the candidate yet.
		push,
	};

	/// \brief [[BPR-2460]]. The row that stands for the pull request's worktree
	/// while the window has none.
	inline constexpr std::string_view worktree_checklist_row_id = "worktree";
	/// \brief The row that says the pull request is on GitHub.
	inline constexpr std::string_view pull_request_checklist_row_id = "pull-request";
	/// \brief [[BPR-2508]]. The row that says the worktree's commits are on
	/// the pull request's branch: the push state Author's Changes tab once
	/// showed in its own corner, now one row of the Workflow drawer.
	inline constexpr std::string_view push_checklist_row_id = "push";
	/// \brief [[BPR-2602]], owner 2026-12-09. The row that offers Update from
	/// target with agent: an author change run in the author's own worktree,
	/// before the push row, whose Push sends what it made.
	inline constexpr std::string_view update_checklist_row_id = "update-from-target";

	/// \brief [[BPR-2629]]. A local draft's publish steps, each one row.
	/// The branch on GitHub, the creation, a pull request already open from
	/// the branch (which is linked instead of creating one), and the tour,
	/// which waits for the pull request.
	inline constexpr std::string_view branch_checklist_row_id       = "branch";
	inline constexpr std::string_view create_checklist_row_id       = "create";
	inline constexpr std::string_view link_checklist_row_id         = "link";
	inline constexpr std::string_view publish_tour_checklist_row_id = "publish-tour";

	/// \brief [[BPR-2629]]. Where an unpublished local draft stands, for the
	/// headline over its steps.
	enum class publish_stage : std::uint8_t {
		/// No local draft is being published here.
		none,
		not_on_github,
		/// Nothing is left but Create.
		ready,
		/// A creation's answer was lost: GitHub is read before anything else.
		unknown,
		/// A pull request is open from the draft's branch already.
		open_already,
		on_github,
	};
	[[nodiscard]] auto stable_name(publish_stage aStage) noexcept -> std::string_view;

	/// \brief [[BPR-2629]]. The author's own push, as the Changes host runs it.
	enum class push_run : std::uint8_t {
		none,
		running,
		/// The last push stopped or was refused.
		stopped,
	};

	/// \brief One row of the author's checklist.
	struct checklist_row
	{
		/// The workflow action's ID, or a built-in row's own (the `*_checklist_row_id` above).
		std::string       Id;
		std::string       Task;
		checklist_section Section = checklist_section::prepare;
		checklist_runner  Runner  = checklist_runner::betterpullreview;
		checklist_mark    Mark    = checklist_mark::not_yet;
		checklist_wait    Wait    = checklist_wait::none;
		/// The workflow's own publisher requires it.
		bool Required = false;

		auto operator<=>(const checklist_row&) const = default;
	};

	/// \brief The author's checklist and its headline facts.
	struct author_checklist
	{
		std::vector<checklist_row> Rows;
		/// Required checks not met on this candidate.
		std::size_t RequiredUnmet = 0U;
		/// Nothing left before the handoff.
		bool Ready = false;
		/// [[BPR-2460]]. A local draft backs the checklist: only then are its
		/// workflow and its publish steps (Create draft pull request) shown.
		/// A pull request read from GitHub with no worktree has neither.
		bool Drafted = false;
		/// [[BPR-2507]]. The draft is BetterPullReview's to publish: a draft
		/// backs the checklist and is not on GitHub by association alone. A
		/// pull request opened from GitHub into a worktree is on GitHub
		/// already, so nothing offers to push, check or create it.
		bool Publishable = false;
		/// [[BPR-2629]]. Where the unpublished draft stands, for the headline.
		publish_stage Stage = publish_stage::none;
		/// [[BPR-2629]]. The creation can be confirmed as planned.
		bool CreateReady = false;
		/// [[BPR-2629]]. The pull request already open from the draft's
		/// branch, by number; zero when there is none.
		std::uint64_t OpenAlready = 0U;
		/// [[BPR-2508]]. Where the worktree's branch stands against GitHub's,
		/// when the author's own worktree was read; the push row's words.
		std::optional<local_push_state> Push;
		/// [[BPR-2508]]. Commits wait to go: the row offers Push.
		bool PushOffered = false;
		/// [[BPR-2629]]. How many, when GitHub has the branch.
		std::uint64_t PushAhead = 0U;
		/// [[BPR-2629]]. The push now, or how the last one ended.
		push_run PushRun = push_run::none;
		/// [[BPR-2629]]. GitHub has what the worktree has, and the latest
		/// candidate is older: it is refreshed next, and nothing is pushed.
		bool CandidateBehind = false;
		/// The pull request's number once it is on GitHub, for the headline;
		/// zero for a local draft that has none yet.
		std::uint64_t PullRequest = 0U;

		auto operator<=>(const author_checklist&) const = default;
	};

	/// \brief [[BPR-2629]]. What the last read of GitHub left for an
	/// unpublished draft's plan. The draft's own journal says the rest.
	struct checklist_publication
	{
		/// An account that can create pull requests is signed in.
		bool AccountAvailable = false;
		/// GitHub was read for the latest candidate.
		bool Checked = false;
		/// A creation, its recovery or a link is under way.
		bool Creating = false;
		/// The plan the author confirms is recorded.
		bool                                     Planned = false;
		std::optional<local_publication_refusal> Refusal;
		/// The pull request already open from the draft's branch, or zero.
		std::uint64_t OpenAlready = 0U;
	};

	/// \brief What the checklist is decided from.
	struct checklist_facts
	{
		author_case Case = author_case::local_draft;
		/// The local draft, when the window has one (none: no worktree yet).
		const local_draft* Draft = nullptr;
		/// The hosted branch as BetterPullReview last read it.
		hosted_branch_state Branch = hosted_branch_state::unobserved;
		/// [[BPR-2629]]. The rest of that read.
		checklist_publication Publication;
		/// [[BPR-2460]]. The number of the pull request read from GitHub, when
		/// the window shows one; a draft's own link is used when it has one.
		std::uint64_t PullRequest = 0U;
		/// Without a draft: a worktree is already set up for this pull request.
		bool WorktreeSetUp = false;
		/// [[BPR-2508]]. With the author's own worktree: where its branch
		/// stands against GitHub's, and whether Push can run.
		std::optional<local_push_decision> Push;
		/// [[BPR-2629]]. Commits GitHub's branch lacks, and the push itself.
		std::uint64_t PushAhead = 0U;
		push_run      PushRun   = push_run::none;
		/// [[BPR-2602]]. The pull request's target branch when Update from
		/// target with agent is offered (`update_from_target_offered`); none
		/// otherwise, and the row is absent.
		std::optional<std::string> UpdateTarget;
		/// The update runs now.
		bool UpdateRunning = false;
	};

	/// \brief The author's checklist, in order: the workflow's preparation,
	/// then publishing (a local draft) or the pull request's state, then
	/// follow-up.
	///
	/// \details [[BPR-2629]]. An unpublished draft's steps are rows here and
	/// nowhere else: the branch, the creation (or the link to a pull request
	/// already open), and the tour when it has stops. The creation waits for
	/// the push until GitHub's branch is the candidate.
	///
	/// [[BPR-2460]]. A pull request read from GitHub with no draft
	/// (no worktree here yet) has two rows: its worktree, which waits, and
	/// the pull request, which is on GitHub because it was read from there,
	/// on github.com or a GHES host alike. It is never offered Create draft
	/// pull request.
	[[nodiscard]] auto decide_author_checklist(const checklist_facts& aFacts) -> author_checklist;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_AUTHOR_REVISE_HPP
