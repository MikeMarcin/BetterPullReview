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
#include "bpr/core/local_draft.hpp"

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
	};
	[[nodiscard]] auto stable_name(worktree_refusal aRefusal) noexcept -> std::string_view;

	/// \brief What the host observed of a chosen checkout, as data.
	struct checkout_facts
	{
		source_state                  Source = source_state::unreadable;
		std::string                   Branch;
		std::optional<git_commit_oid> Head;
		/// The hosted remotes its remote chain reached.
		std::vector<hosted_destination> Remotes;
		head_relation                   Relation = head_relation::unknown;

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
	/// \details Accepted only when a remote names the pull request's head
	/// repository (and one its base), the checked-out branch is its head
	/// branch, and the checkout's head is the pull request's or ahead of it.
	/// A head that is behind, has diverged or lacks the pull request's commit
	/// is refused by name: nothing is fetched or moved to make them agree.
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
		/// Git's arguments after `git`, in order.
		std::vector<std::string> Arguments;
		/// The command as the dialog shows it.
		std::string Text;

		auto operator<=>(const worktree_fetch_command&) const = default;
	};
	[[nodiscard]] auto make_worktree_fetch_command(std::string_view aDirectory, std::string_view aRemote, std::span<const std::string> aBranches) -> std::optional<worktree_fetch_command>;

	/// \brief The `git worktree add` that makes the worktree, exactly as it
	/// runs: with `Create`, a new local branch tracking the remote's; without,
	/// the clone's existing branch. No hook runs and nothing is forced.
	struct worktree_add_command
	{
		std::string Directory;
		/// The new worktree's folder: absolute.
		std::string              Path;
		std::string              Branch;
		std::string              Remote;
		bool                     Create = true;
		std::vector<std::string> Arguments;
		std::string              Text;

		auto operator<=>(const worktree_add_command&) const = default;
	};
	[[nodiscard]] auto make_worktree_add_command(std::string_view aDirectory, std::string_view aPath, std::string_view aBranch, std::string_view aRemote, bool aCreate)
		-> std::optional<worktree_add_command>;

	/// \brief A worktree to set up: where, on which branch, and what runs.
	struct worktree_setup_plan
	{
		std::string Clone;
		std::string Path;
		std::string Branch;
		std::string HeadRemote;
		std::string BaseRemote;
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
	/// \details Refused unless a remote names the head repository and one the
	/// base, and unless `aClone` and `aParent` are absolute POSIX paths Git can
	/// be given as one argument. The plan clones nothing: it needs a clone.
	[[nodiscard]] auto plan_worktree_setup(const pull_request_checkout& aPullRequest, std::string_view aClone, std::span<const git_remote> aRemotes, std::string_view aParent)
		-> std::expected<worktree_setup_plan, worktree_refusal>;

	/// \brief What the worktree row is doing.
	enum class worktree_activity : std::uint8_t {
		idle,
		/// A chosen folder is being read.
		reading,
		setting_up,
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

		auto operator<=>(const worktree_offer&) const = default;
	};
	[[nodiscard]] auto decide_worktree_offer(const worktree_row_facts& aFacts) noexcept -> worktree_offer;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_AUTHOR_WORKTREE_HPP
