#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_AUTHOR_WORKTREE_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_AUTHOR_WORKTREE_HPP

/// \file
/// \brief [[BPR-2460]]. Author's worktree for a pull request read from
/// GitHub: what its Workflow row offers, whether a chosen checkout is this
/// pull request's, and the two Git commands that set a new worktree up.
///
/// \details A pull request opened from GitHub has no worktree until the
/// author names one. The owner, 2026-12-01, of a draft a remote agent had
/// opened: "take this draft PR ... and add a local worktree for it and make
/// some changes". The core decides the offer, the verdict on a chosen folder
/// (the repository by its remotes, the branch, and how the checkout's head
/// stands to the pull request's), the folder a new worktree is named, and
/// exactly what the fetch and the `worktree add` run. The host observes the
/// folder as data and runs the two commands through the author's own Git;
/// nothing here reads a file or runs a program.

#include "bpr/core/clone_discovery.hpp"
#include "bpr/core/git_objects.hpp"
#include "bpr/core/local_changes.hpp"
#include "bpr/core/local_draft.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace bpr::core {
	/// \brief The pull request a worktree is chosen or set up for, as its
	/// read from GitHub says it. The host is GitHub's or a GHES host's name.
	struct pull_request_checkout
	{
		/// The repository the pull request is in: its base.
		remote_location Repository;
		/// The repository its head branch is in; the base's unless it comes from a fork.
		remote_location HeadRepository;
		std::uint64_t   Number = 0;
		/// The head and base branches, without `refs/heads/`.
		std::string                   HeadRef;
		std::string                   BaseRef;
		std::optional<git_commit_oid> Head;

		auto operator<=>(const pull_request_checkout&) const = default;
	};
	/// \brief Every field a verdict or a plan needs is there and is one Git argument.
	[[nodiscard]] auto valid(const pull_request_checkout& aPullRequest) noexcept -> bool;

	/// \brief Two hosted repositories are the same one: host, owner and name
	/// compared without regard to ASCII case.
	[[nodiscard]] auto same_hosted_repository(const remote_location& aLeft, const remote_location& aRight) noexcept -> bool;

	/// \brief How a checkout's head stands to the pull request's head.
	enum class head_relation : std::uint8_t {
		same,
		/// The checkout has the pull request's head and commits after it.
		ahead,
		/// The pull request's head has commits the checkout's branch lacks.
		behind,
		diverged,
		/// The pull request's head commit is not among the checkout's objects.
		unknown,
	};
	[[nodiscard]] auto stable_name(head_relation aRelation) noexcept -> std::string_view;

	/// \brief The relation from the merge bases the host read, or none when
	/// the pull request's head is not among the checkout's objects.
	[[nodiscard]] auto relate_heads(const git_commit_oid& aLocal, const git_commit_oid& aPullRequest, const std::optional<std::vector<git_commit_oid>>& aBases) -> head_relation;
	/// \brief The relation from counted commits: on the first and not the
	/// second, and the reverse.
	[[nodiscard]] auto relate_counts(std::uint32_t aAhead, std::uint32_t aBehind) noexcept -> head_relation;

	/// \brief Why a folder is not this pull request's worktree, or why one
	/// could not be set up. Each is one specific thing the author can act on.
	enum class worktree_refusal : std::uint8_t {
		none,
		/// The pull request's head has not been read yet.
		pull_request_unknown,
		/// The folder holds no Git checkout.
		not_a_checkout,
		unreadable,
		/// A repository format the readers decline.
		unsupported_repository,
		/// HEAD names no branch with a commit.
		no_branch,
		/// No remote names the pull request's head repository.
		other_repository,
		/// A fork's checkout with no remote for the repository the pull request is in.
		base_repository_missing,
		other_branch,
		behind,
		diverged,
		/// The pull request's head commit is not here: it was never fetched.
		head_missing,
		/// The base branch's tip is not known here, so nothing can be compared.
		base_branch_missing,
		/// The checkout has a draft that was prepared at another location.
		moved,
		/// The profile's drafts could not be read or written.
		store,
		// Setting one up.
		/// The author's own Git cannot run here.
		git_unavailable,
		/// The folder the worktree would go in is not an absolute path Git can be given.
		invalid_destination,
		/// The clone already has the branch, behind or apart from GitHub's.
		local_branch_behind,
		local_branch_diverged,
		/// Git refused the fetch or the worktree; its own words say why.
		fetch_failed,
		add_failed,
		cancelled,
		// [[BPR-2633]]. Fetch and Update: bringing a chosen worktree up to the
		// pull request's head.
		/// Tracked files have changes not committed: nothing is moved over them.
		uncommitted_changes,
		/// A merge, rebase or the like is unfinished there.
		operation_in_progress,
		/// The fetch ran, yet the pull request's head is still not here: GitHub's
		/// branch has moved on from the head that was read.
		head_not_fetched,
		/// Git refused the fast-forward; its own words say why.
		update_failed,
	};
	[[nodiscard]] auto stable_name(worktree_refusal aRefusal) noexcept -> std::string_view;

	/// \brief [[BPR-2510]]. What a local branch's upstream is to the pull request.
	enum class branch_tracking : std::uint8_t {
		/// It tracks nothing, or it was not read.
		none,
		/// The pull request's head (`branch_tracks_pull_request`).
		pull_request,
		/// Something else.
		other,
	};

	/// \brief [[BPR-2510]]. Whether a branch is the pull request's: its head
	/// branch by name unless that tracks something else; any branch whose
	/// upstream is the head; or, with `aAtHead`, a branch that tracks nothing,
	/// is not the base branch's name and stands exactly at the head.
	[[nodiscard]] auto pull_request_branch(const pull_request_checkout& aPullRequest, std::string_view aBranch, branch_tracking aTracking, bool aAtHead) -> bool;

	/// \brief What the host observed of a chosen checkout, as data.
	struct checkout_facts
	{
		source_state                  Source = source_state::unreadable;
		std::string                   Branch;
		std::optional<git_commit_oid> Head;
		/// The hosted remotes its remote chain reached.
		std::vector<hosted_destination> Remotes;
		head_relation                   Relation = head_relation::unknown;
		/// [[BPR-2510]]. What the branch's upstream is, when the host read it.
		branch_tracking Tracking = branch_tracking::none;

		auto operator<=>(const checkout_facts&) const = default;
	};

	/// \brief Whether a chosen checkout is this pull request's worktree.
	struct worktree_verdict
	{
		worktree_refusal Refusal  = worktree_refusal::none;
		head_relation    Relation = head_relation::unknown;
		/// The remotes that name the head and the base repository there.
		std::string HeadRemote;
		std::string BaseRemote;

		[[nodiscard]] auto accepted() const noexcept -> bool { return Refusal == worktree_refusal::none; }
		auto               operator<=>(const worktree_verdict&) const = default;
	};

	/// \brief The verdict on a chosen checkout.
	///
	/// \details Accepted only when a remote names the pull request's base
	/// repository, the checked-out branch is the pull request's (its head
	/// branch by name, a branch whose upstream is the head under any name, or
	/// any branch exactly at the pull request's head), and the checkout's head
	/// is the pull request's or ahead of it. A remote for a fork's head
	/// repository is not needed: its pull request can be fetched from the base
	/// as `refs/pull/N/head` ([[BPR-2510]]), and `HeadRemote` is then empty. A
	/// head that is behind, has diverged or lacks the pull request's commit is
	/// refused by name: choosing a folder fetches and moves nothing. The
	/// author may then ask for Fetch and Update ([[BPR-2633]]).
	[[nodiscard]] auto decide_worktree_choice(const pull_request_checkout& aPullRequest, const checkout_facts& aFacts) -> worktree_verdict;

	/// \brief The fetch that brings branches of one remote into a clone,
	/// exactly as it runs: no tags, no submodules, no hook, and only that
	/// remote's own remote-tracking refs written.
	struct worktree_fetch_command
	{
		/// The clone it runs in.
		std::string              Directory;
		std::string              Remote;
		std::vector<std::string> Branches;
		/// [[BPR-2510]]. A fork's pull request fetched from its base: the
		/// number whose `refs/pull/N/head` is fetched first, or zero.
		std::uint64_t PullRequest = 0U;
		/// Git's arguments after `git`, in order.
		std::vector<std::string> Arguments;
		/// The command as the dialog shows it.
		std::string Text;

		auto operator<=>(const worktree_fetch_command&) const = default;
	};
	/// \brief The fetch of `aBranches` (at most two) from `aRemote` and, with
	/// `aPullRequest` not zero, of that pull request's head first, into
	/// `pull_request_tracking_ref`.
	[[nodiscard]] auto make_worktree_fetch_command(std::string_view aDirectory, std::string_view aRemote, std::span<const std::string> aBranches, std::uint64_t aPullRequest = 0U)
		-> std::optional<worktree_fetch_command>;
	/// \brief [[BPR-2510]]. Where a pull request's head fetched from the base
	/// remote is kept: `refs/remotes/REMOTE/pull/N/head`.
	[[nodiscard]] auto pull_request_tracking_ref(std::string_view aRemote, std::uint64_t aNumber) -> std::string;

	/// \brief The `git worktree add` that makes the worktree, exactly as it
	/// runs: with `Create`, a new local branch tracking the remote's; without,
	/// the clone's existing branch. No hook runs and nothing is forced.
	struct worktree_add_command
	{
		std::string Directory;
		/// The new worktree's folder: absolute.
		std::string Path;
		std::string Branch;
		std::string Remote;
		bool        Create = true;
		/// [[BPR-2510]]. The ref a new branch starts from and tracks; empty
		/// is `refs/remotes/REMOTE/BRANCH`.
		std::string              Start;
		std::vector<std::string> Arguments;
		std::string              Text;

		auto operator<=>(const worktree_add_command&) const = default;
	};
	[[nodiscard]] auto make_worktree_add_command(std::string_view aDirectory, std::string_view aPath, std::string_view aBranch, std::string_view aRemote, bool aCreate,
												 std::string_view aStart = { }) -> std::optional<worktree_add_command>;

	/// \brief A worktree to set up: where, on which branch, and what runs.
	struct worktree_setup_plan
	{
		std::string Clone;
		std::string Path;
		std::string Branch;
		/// The remote the head is fetched from: the head repository's, or, for
		/// a fork's pull request in a clone with no remote for the fork, the base's.
		std::string HeadRemote;
		std::string BaseRemote;
		/// [[BPR-2510]]. The remote-tracking ref the worktree starts from once
		/// fetched, and whether it is the base remote's `refs/pull/N/head`.
		std::string HeadTracking;
		bool        FromPullRef = false;
		/// One fetch per remote: the head branch, and the base branch so the
		/// pull request's comparison can be read afterwards.
		std::vector<worktree_fetch_command> Fetches;
		/// The add as it runs when the clone has no branch of that name yet.
		worktree_add_command Add;

		auto operator<=>(const worktree_setup_plan&) const = default;
	};

	/// \brief The folder a pull request's worktree is named: the clone's own
	/// folder name, then `-pr-` and the number.
	[[nodiscard]] auto worktree_folder_name(std::string_view aClone, std::uint64_t aNumber) -> std::string;
	/// \brief Where a new worktree goes unless the author says otherwise:
	/// beside the clone. Lexical; empty when the clone has no parent.
	[[nodiscard]] auto default_worktree_parent(std::string_view aClone) -> std::string;

	/// \brief Plans a worktree in `aParent` from a clone whose remotes are
	/// `aRemotes` (its configuration, read as data).
	///
	/// \details Refused unless a remote names the base repository, and unless
	/// `aClone` and `aParent` are absolute POSIX paths Git can be given as one
	/// argument. With no remote for a fork's head repository, the head is
	/// fetched from the base as `refs/pull/N/head` ([[BPR-2510]]). The plan
	/// clones nothing: it needs a clone.
	[[nodiscard]] auto plan_worktree_setup(const pull_request_checkout& aPullRequest, std::string_view aClone, std::span<const git_remote> aRemotes, std::string_view aParent)
		-> std::expected<worktree_setup_plan, worktree_refusal>;

	/// \brief What the worktree row is doing.
	enum class worktree_activity : std::uint8_t {
		idle,
		/// A chosen folder is being read.
		reading,
		setting_up,
		/// [[BPR-2633]]. Fetch and Update is fetching and fast-forwarding.
		updating,
	};

	/// \brief What the row is decided from.
	struct worktree_row_facts
	{
		/// The pull request's head is read (`valid(pull_request_checkout)`).
		bool PullRequest = false;
		/// A local draft is already associated with this pull request.
		bool Associated = false;
		/// The author's own Git can run here (macOS and Linux).
		bool              GitAvailable = false;
		worktree_activity Activity     = worktree_activity::idle;
		/// [[BPR-2510]]. A worktree of a clone found for this pull request is
		/// already on it: that one is used, and no other is set up.
		bool Found = false;
		/// Owner, 2026-12-08 ("it finds my worktree but then it's a bunch of
		/// clicks to use it"). Exactly one was found: it is the one to use.
		bool FoundOne = false;
		/// [[BPR-2633]]. The last folder was refused for something Fetch and
		/// Update mends (`worktree_update_mends`), and an update is planned.
		bool Updatable = false;
		/// [[BPR-2664]]. The worktree already associated is behind the pull
		/// request on GitHub: Fetch and Update is offered beside Open, so a
		/// fix is not made on a branch that cannot be pushed.
		bool Behind = false;
	};

	/// \brief The row's buttons. None while it is busy.
	struct worktree_offer
	{
		/// Open the worktree already set up for this pull request.
		bool Open = false;
		/// Set Up a Worktree…: fetch the branch and add a worktree of a clone.
		bool SetUp = false;
		/// Choose Existing…: a folder where the branch is checked out.
		bool ChooseExisting = false;
		/// [[BPR-2510]]. Use Found Worktree…: the worktree a clone already has.
		bool UseFound = false;
		/// Owner, 2026-12-08. With exactly one found, Use Found Worktree uses
		/// it on that one press, judged as Choose Existing… judges a folder;
		/// the set-up dialog is only for choosing among several.
		bool UseFoundAtOnce = false;
		/// [[BPR-2633]]. Fetch and Update: fetch the pull request's head into
		/// the refused worktree, fast-forward its branch when that is safe,
		/// and judge it again.
		bool Update = false;

		auto operator<=>(const worktree_offer&) const = default;
	};
	/// \brief The row's buttons: Open once a worktree is set up; otherwise
	/// Use Found in place of Set Up while one was found (at once when it is
	/// the only one), and Choose Existing; and Fetch and Update beside a
	/// refusal it can mend, where the author's own Git runs.
	[[nodiscard]] auto decide_worktree_offer(const worktree_row_facts& aFacts) noexcept -> worktree_offer;

	// [[BPR-2633]]. Fetch and Update. Owner, 2026-12-15: "When I went to the
	// author tab and clicked use found worktree it told me that my local
	// checkout didnt have the commit, that's because i did a merge from
	// master using the github interface. It had no recovery mechanism even
	// though it could offer to run git pull for me." A worktree refused for
	// lacking the pull request's head, or for being behind it, can be brought
	// up to it on the author's press: the head is fetched, and the branch is
	// fast-forwarded only when the tree is clean and the move is a
	// fast-forward. Never a reset, a merge commit, a stash or a discard.

	/// \brief A refusal Fetch and Update can mend: a head missing or behind,
	/// or an update that stopped for something the author can put right
	/// (a failed fetch, uncommitted changes, an unfinished merge or rebase,
	/// Git refusing the fast-forward, a stop) and may run again.
	[[nodiscard]] auto worktree_update_mends(worktree_refusal aRefusal) noexcept -> bool;

	/// \brief The fast-forward of a worktree's checked-out branch to one
	/// commit, exactly as it runs: `merge --ff-only` with no hook and no
	/// autostash, so Git makes no commit, refuses anything but a
	/// fast-forward and refuses to overwrite any file.
	struct worktree_fast_forward_command
	{
		/// The worktree it runs in: absolute.
		std::string    Directory;
		git_commit_oid Target;
		/// Git's arguments after `git`, in order.
		std::vector<std::string> Arguments;
		/// The command as the row's tip shows it.
		std::string Text;

		auto operator<=>(const worktree_fast_forward_command&) const = default;
	};
	[[nodiscard]] auto make_worktree_fast_forward_command(std::string_view aDirectory, const git_commit_oid& aTarget) -> std::optional<worktree_fast_forward_command>;

	/// \brief What Fetch and Update runs for one refused worktree.
	struct worktree_update_plan
	{
		/// The worktree, absolute, and the branch checked out there.
		std::string Worktree;
		std::string Branch;
		/// The pull request's head as read: the commit it is brought up to.
		git_commit_oid Head;
		/// The fetch of the pull request's head: its head branch from the
		/// head remote, or a fork's `refs/pull/N/head` from the base remote.
		worktree_fetch_command        Fetch;
		worktree_fast_forward_command FastForward;

		auto operator<=>(const worktree_update_plan&) const = default;
	};

	/// \brief The update for a worktree at `aWorktree` on `aBranch` that the
	/// verdict refused; none unless `worktree_update_mends` its refusal, a
	/// remote for the base is known and the path is one Git can be given.
	[[nodiscard]] auto plan_worktree_update(const pull_request_checkout& aPullRequest, std::string_view aWorktree, std::string_view aBranch, const worktree_verdict& aVerdict)
		-> std::optional<worktree_update_plan>;

	/// \brief The changes that stop a fast-forward: any staged or unstaged
	/// change but an untracked file (Git refuses to overwrite one).
	[[nodiscard]] auto blocks_fast_forward(const local_worktree_status& aStatus) noexcept -> bool;

	/// \brief What the host observed after the fetch, as data.
	struct worktree_update_facts
	{
		/// The pull request's head is among the worktree's objects now.
		bool HeadPresent = false;
		/// What `git status` read: the branch and head checked out now.
		std::string                   Branch;
		std::optional<git_commit_oid> Local;
		/// How `Local` stands to the pull request's head.
		head_relation Relation = head_relation::unknown;
		/// Changes not committed (`blocks_fast_forward`).
		bool Uncommitted = false;
		/// A merge, rebase, cherry-pick or revert is unfinished.
		bool InProgress = false;

		auto operator<=>(const worktree_update_facts&) const = default;
	};

	enum class worktree_update_step : std::uint8_t {
		/// Nothing to move: judge the worktree again.
		judge,
		/// Run the plan's fast-forward, then judge the worktree again.
		fast_forward,
		/// Stop and say why; nothing in the worktree changes.
		refuse,
	};
	[[nodiscard]] auto stable_name(worktree_update_step aStep) noexcept -> std::string_view;

	struct worktree_update_decision
	{
		worktree_update_step Step    = worktree_update_step::refuse;
		worktree_refusal     Refusal = worktree_refusal::none;

		auto operator<=>(const worktree_update_decision&) const = default;
	};

	/// \brief The step after the fetch. Still no head: `head_not_fetched`.
	/// No branch, or another one, checked out since: `no_branch` or
	/// `other_branch`. At or ahead of the head: judge. Diverged: `diverged`.
	/// Behind: `operation_in_progress` or `uncommitted_changes` when either
	/// holds, else the fast-forward.
	[[nodiscard]] auto decide_worktree_update(const worktree_update_plan& aPlan, const worktree_update_facts& aFacts) -> worktree_update_decision;

	// [[BPR-2510]]. The worktree a clone already has for the pull request,
	// found the way agent setup finds the clone: the host lists the clone's
	// worktrees and branches with Git, as data, and the core picks.

	/// \brief The most worktrees or branches one clone's listing is read for.
	inline constexpr std::size_t maximum_listed_worktrees = 256U;
	inline constexpr std::size_t maximum_listed_branches  = 4096U;

	/// \brief One record of `git worktree list --porcelain`.
	struct listed_worktree
	{
		/// Absolute, as Git prints it.
		std::string                   Path;
		std::optional<git_commit_oid> Head;
		/// Without `refs/heads/`; empty when detached or bare.
		std::string Branch;
		bool        Bare     = false;
		bool        Detached = false;
		/// Its folder is gone (`prunable`): it cannot be used.
		bool Prunable = false;

		auto operator<=>(const listed_worktree&) const = default;
	};
	/// \brief The read that lists a clone's worktrees, `worktree list
	/// --porcelain`. The author-Git runner names no worktree command itself.
	[[nodiscard]] auto worktree_list_arguments() -> std::vector<std::string>;
	/// \brief Reads `git worktree list --porcelain`. None when a record is
	/// malformed or the listing is past `maximum_listed_worktrees`.
	[[nodiscard]] auto parse_worktree_list(std::string_view aOutput) -> std::optional<std::vector<listed_worktree>>;

	/// \brief One local branch and its upstream, as `git for-each-ref` reads it.
	struct local_branch_upstream
	{
		/// Without `refs/heads/`.
		std::string                   Name;
		std::optional<git_commit_oid> Tip;
		/// The upstream's remote (a remote's name, or a URL) and its ref on
		/// that remote; both empty when the branch tracks nothing.
		std::string Remote;
		std::string Merge;

		auto operator<=>(const local_branch_upstream&) const = default;
	};
	/// \brief The format `parse_branch_upstreams` reads, one branch a line.
	inline constexpr std::string_view branch_upstream_format = "%(refname)%00%(objectname)%00%(upstream:remotename)%00%(upstream:remoteref)";
	/// \brief Reads `git for-each-ref --format=<branch_upstream_format> refs/heads`.
	[[nodiscard]] auto parse_branch_upstreams(std::string_view aOutput) -> std::optional<std::vector<local_branch_upstream>>;

	/// \brief The remotes of a clone's configuration that name a hosted repository.
	[[nodiscard]] auto hosted_remotes(std::span<const git_remote> aRemotes) -> std::vector<hosted_destination>;

	/// \brief What a branch's upstream is to the pull request: its head when
	/// its remote names the head repository and its ref is the head branch, or
	/// its remote names the base and its ref is `refs/pull/N/head`. A remote
	/// is looked up by name in `aRemotes`, else read as a URL.
	[[nodiscard]] auto branch_tracking_of(const pull_request_checkout& aPullRequest, std::span<const hosted_destination> aRemotes, const local_branch_upstream& aBranch) -> branch_tracking;

	/// \brief What the host read of one clone found for the pull request.
	struct clone_worktree_facts
	{
		std::string                        Clone;
		std::vector<git_remote>            Remotes;
		std::vector<listed_worktree>       Worktrees;
		std::vector<local_branch_upstream> Branches;

		auto operator<=>(const clone_worktree_facts&) const = default;
	};

	/// \brief Why a worktree is taken to be the pull request's.
	enum class worktree_match_basis : std::uint8_t {
		/// On the pull request's head branch, by name.
		head_branch,
		/// On a branch whose upstream is the pull request's head.
		tracking_branch,
		/// On a branch exactly at the pull request's head commit.
		head_commit,
	};
	[[nodiscard]] auto stable_name(worktree_match_basis aBasis) noexcept -> std::string_view;

	struct worktree_candidate
	{
		std::string Path;
		/// The clone whose listing named it.
		std::string                   Clone;
		std::string                   Branch;
		std::optional<git_commit_oid> Head;
		worktree_match_basis          Basis = worktree_match_basis::head_branch;

		auto operator<=>(const worktree_candidate&) const = default;
	};

	enum class worktree_selection_state : std::uint8_t {
		/// No worktree of these clones is the pull request's: one may be set up.
		none,
		/// Exactly one is.
		found,
		/// More than one is, equally: the author chooses.
		ambiguous,
	};
	[[nodiscard]] auto stable_name(worktree_selection_state aState) noexcept -> std::string_view;

	struct worktree_selection
	{
		worktree_selection_state State = worktree_selection_state::none;
		/// The one found, or each the author chooses among, in order.
		std::vector<worktree_candidate> Candidates;

		auto operator<=>(const worktree_selection&) const = default;
	};

	/// \brief Picks the pull request's worktree among the clones' worktrees.
	///
	/// \details Deterministic. First tier: a worktree on a branch of the pull
	/// request, that is its head branch by name (unless that branch tracks
	/// something else) or any branch whose upstream is the head. Second tier,
	/// only when the first has none: a worktree on a branch exactly at the
	/// pull request's head. A bare, detached or prunable worktree is never
	/// one. In the tier that has any, one is `found` and more are
	/// `ambiguous`: never guessed between. Order: the clones as given (the
	/// linked clone first), then Git's listing; a worktree two clones both
	/// list counts once.
	[[nodiscard]] auto select_pull_request_worktree(const pull_request_checkout& aPullRequest, std::span<const clone_worktree_facts> aClones) -> worktree_selection;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_AUTHOR_WORKTREE_HPP
