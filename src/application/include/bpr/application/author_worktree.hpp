#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_AUTHOR_WORKTREE_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_AUTHOR_WORKTREE_HPP

#include "bpr/application/author_git_port.hpp"
#include "bpr/application/clone_link_host.hpp"
#include "bpr/application/local_draft_discovery.hpp"
#include "bpr/application/local_draft_store.hpp"
#include "bpr/application/port.hpp"
#include "bpr/application/workspace_source_port.hpp"
#include "bpr/core/author_worktree.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief [[BPR-2460]]. Author's worktree for a pull request read from
/// GitHub: choosing a folder where its branch is checked out, and setting a
/// new worktree up from a clone of its repository.
///
/// \details Choosing reads the folder as RFC-BPR-0108 reads any worktree (as
/// data, through the read-only workspace port and the isolated Git reader)
/// and changes nothing in it; the core judges it against the pull request's
/// repository, branch and head. An accepted folder gets a local draft
/// associated with the pull request, or its existing draft is associated.
/// Setting up runs exactly the core's fetch and `worktree add` through the
/// author's own Git (their configuration and credentials, no hook, nothing
/// forced), then judges the new folder the same way. Every call here blocks
/// and runs on an effect lane; the host below schedules them and publishes
/// on the decision lane.
namespace bpr::application {
	/// \brief What choosing a folder or setting one up came to.
	struct author_worktree_outcome
	{
		/// `none`: the folder is this pull request's worktree and `Draft` is its draft.
		core::worktree_refusal Refusal  = core::worktree_refusal::none;
		core::head_relation    Relation = core::head_relation::unknown;
		/// The folder that was read, or that the worktree was to be made at.
		std::string Location;
		/// The branch and head found there, for the reason's words.
		std::string                         Branch;
		std::optional<core::git_commit_oid> Head;
		std::optional<core::local_draft_id> Draft;
		/// Set-up made the worktree's folder (even if what followed was refused).
		bool Created = false;
		/// Git's own words after a refused fetch or add, bounded.
		std::string Message;
		/// [[BPR-2633]]. A folder refused for lacking the pull request's head
		/// or being behind it: what Fetch and Update would run there.
		std::optional<core::worktree_update_plan> Update;

		[[nodiscard]] auto accepted() const noexcept -> bool { return Refusal == core::worktree_refusal::none && Draft.has_value(); }
		auto               operator<=>(const author_worktree_outcome&) const = default;
	};

	/// \brief Reads `aLocation` and, when the core accepts it as the pull
	/// request's checkout, records it as its worktree: a local draft of that
	/// worktree and branch, targeting the pull request's base and associated
	/// with the pull request. Nothing in the folder changes.
	/// \param aNewId A fresh 32-hex identity, used only if a draft is created.
	/// \param aAuthorGit [[BPR-2510]]. The author's own Git, which reads the
	/// branch's upstream so a branch tracking the head under another name is
	/// the pull request's; null reads none.
	/// \param aObserved [[BPR-2593]]. Receives what reading the folder
	/// observed when it is accepted, so opening its draft need not read the
	/// worktree again; null keeps none.
	[[nodiscard]] auto adopt_pull_request_worktree(local_draft_store& aStore, workspace_source_port& aSource, local_draft_git_port& aGit, std::string_view aLocation,
												   const core::pull_request_checkout& aPullRequest, core::local_draft_id aNewId, std::int64_t aNow, std::stop_token aStop,
												   author_git_port* aAuthorGit = nullptr, std::optional<local_draft_discovery>* aObserved = nullptr) -> author_worktree_outcome;

	/// \brief [[BPR-2633]]. Fetch and Update through the author's own Git:
	/// the plan's fetch, then `git status`, the merge or rebase in progress
	/// and how the branch stands to the pull request's head, read as data;
	/// the core decides; only its fast-forward moves the branch. A refusal
	/// leaves the worktree's branch, index and files as they were (the fetch
	/// writes only the remote's tracking ref). An outcome with no refusal is
	/// a worktree to judge again; it carries no draft.
	[[nodiscard]] auto update_pull_request_worktree(author_git_port& aGit, const core::worktree_update_plan& aPlan, std::stop_token aStop) -> author_worktree_outcome;

	/// \brief [[BPR-2510]]. Lists a clone's worktrees and branches with the
	/// author's own Git (read-only: `worktree list --porcelain` and
	/// `for-each-ref`), with the remotes already read from its configuration.
	/// None when Git could not answer.
	[[nodiscard]] auto list_clone_worktrees(author_git_port& aGit, const core::clone_candidate& aClone, std::stop_token aStop) -> std::optional<core::clone_worktree_facts>;

	/// \brief [[BPR-2510]]. Why a remembered worktree no longer serves its
	/// pull request.
	enum class stale_worktree_reason : std::uint8_t {
		/// The folder is gone or holds no Git checkout.
		missing,
		/// It is checked out on another branch, or on none.
		other_branch,
	};
	[[nodiscard]] auto stable_name(stale_worktree_reason aReason) noexcept -> std::string_view;

	/// \brief [[BPR-2510]]. A draft associated with the shown pull request, as
	/// Home's marks name it, to check before it is offered again.
	struct associated_worktree
	{
		core::local_draft_id Draft;
		std::string          Location;
		/// The branch the draft prepares.
		std::string Branch;

		auto operator<=>(const associated_worktree&) const = default;
	};

	/// \brief [[BPR-2510]]. A remembered worktree that was checked and no
	/// longer serves: what it was and what was found there.
	struct stale_worktree
	{
		associated_worktree   Worktree;
		stale_worktree_reason Reason = stale_worktree_reason::missing;
		/// The branch found there; empty when none.
		std::string Found;

		auto operator<=>(const stale_worktree&) const = default;
	};

	/// \brief [[BPR-2510]]. Reads the worktree's `HEAD` (through the read-only
	/// workspace port, no Git run) and says why it is stale, or none when it
	/// is still on the draft's branch. A folder that cannot be read now is
	/// not called stale.
	[[nodiscard]] auto recheck_associated_worktree(workspace_source_port& aSource, const associated_worktree& aWorktree, std::stop_token aStop) -> std::optional<stale_worktree>;

	/// \brief A set-up plan for a chosen clone, or why it cannot be one.
	struct author_worktree_planning
	{
		core::worktree_refusal Refusal = core::worktree_refusal::none;
		/// The clone and the destination it was asked for, as they were
		/// given (an empty destination is beside the clone): a dialog shows
		/// a plan only for the folders it still holds.
		std::string                              Clone;
		std::string                              Parent;
		std::optional<core::worktree_setup_plan> Plan;
		/// [[BPR-2510]]. The clone's worktrees already on the pull request.
		/// While any is, there is no plan: one is used, never a second made.
		core::worktree_selection Existing;

		auto operator<=>(const author_worktree_planning&) const = default;
	};

	/// \brief Reads the clone's remotes as data and asks the core for the
	/// plan. `aParent` empty puts the worktree beside the clone. Nothing runs.
	[[nodiscard]] auto plan_pull_request_worktree(workspace_source_port& aSource, std::string_view aClone, std::string_view aParent, const core::pull_request_checkout& aPullRequest,
												  std::stop_token aStop) -> author_worktree_planning;

	/// \brief Runs the plan through the author's own Git: each fetch, then the
	/// `worktree add` (on the clone's own branch when it already has one that
	/// is GitHub's or ahead of it). Stops at the first refusal.
	[[nodiscard]] auto set_up_pull_request_worktree(author_git_port& aGit, const core::worktree_setup_plan& aPlan, std::stop_token aStop) -> author_worktree_outcome;

	/// \brief [[BPR-2510]]. Where looking for the pull request's worktree stands.
	enum class worktree_discovery_state : std::uint8_t {
		/// The clones and their worktrees are being read.
		looking,
		done,
	};

	/// \brief [[BPR-2510]]. The pull request's worktree, looked for the way
	/// agent setup looks for the repository's clone.
	struct author_worktree_discovery
	{
		worktree_discovery_state State = worktree_discovery_state::looking;
		/// The first clone found: the one linked for agent setup when it
		/// still serves, else the first in the listed clone folders. Empty
		/// when none was found.
		std::string Clone;
		bool        Linked = false;
		/// Its worktrees (and those of any other clone found) already on the
		/// pull request; none when the author's Git could not list them.
		core::worktree_selection Selection;

		auto operator<=>(const author_worktree_discovery&) const = default;
	};

	/// \brief The row and the set-up dialog, as the window shows them.
	struct author_worktree_projection
	{
		/// The pull request the window shows, once its head is read.
		std::optional<core::pull_request_checkout> PullRequest;
		/// A worktree is already set up for it: this draft.
		std::optional<core::local_draft_id> Associated;
		bool                                GitAvailable = false;
		core::worktree_activity             Activity     = core::worktree_activity::idle;
		core::worktree_offer                Offer;
		/// The last plan asked for, or why the chosen clone gives none.
		std::optional<author_worktree_planning> Planning;
		/// What the last Choose Existing… or Set Up came to.
		std::optional<author_worktree_outcome> Outcome;
		/// [[BPR-2510]]. What looking for the worktree found, once asked.
		std::optional<author_worktree_discovery> Discovery;
		/// [[BPR-2510]]. The worktree remembered for this pull request that
		/// no longer serves; it is not offered, and the row says why.
		std::optional<stale_worktree> Stale;
		std::uint64_t                 Revision = 0U;

		auto operator==(const author_worktree_projection&) const -> bool = default;
	};

	class author_worktree_port
	{
	public:
		virtual ~author_worktree_port()                                     = default;
		virtual void publish(const author_worktree_projection& aProjection) = 0;
		/// \brief A folder was accepted: this draft is the pull request's worktree.
		/// \param aObserved [[BPR-2593]]. What accepting it read of the
		/// worktree, for opening the draft without reading it again.
		virtual void adopted(const core::local_draft_id& aDraft, std::optional<local_draft_discovery> aObserved) = 0;
	};

	/// \brief Makes the isolated Git reader on the effect lane, at first use.
	using author_worktree_reader_factory = std::function<publication_git_result<std::unique_ptr<local_draft_git_port>>(std::stop_token)>;

	struct author_worktree_services
	{
		/// Opened on the effect lane at first use; null when the profile's store cannot be opened.
		std::function<std::unique_ptr<local_draft_store>()> Store;
		workspace_source_port*                              Source = nullptr;
		author_worktree_reader_factory                      Reader;
		/// The author's own Git, or null where it cannot run.
		author_git_port* AuthorGit = nullptr;
		/// A fresh 32-hex draft identity; called on the decision lane.
		std::function<core::local_draft_id()> NewId;
		/// Seconds since the epoch.
		std::function<std::int64_t()> Now;
		/// [[BPR-2510]]. The clone links and folders agent setup keeps, taken
		/// on the decision lane; none when there is no such state.
		std::function<std::optional<clone_lookup>()> Clones;
	};

	class author_worktree_host final
	{
	public:
		/// \param aEffects Reads a chosen folder (the workspace port and the isolated reader).
		/// \param aAuthorGitLane Runs the author's own Git; a fetch may wait on the network there.
		author_worktree_host(author_worktree_services aServices, effect_executor& aEffects, effect_executor& aAuthorGitLane, decision_executor& aDecisions, author_worktree_port& aPort);
		~author_worktree_host();
		author_worktree_host(const author_worktree_host&)                    = delete;
		auto operator=(const author_worktree_host&) -> author_worktree_host& = delete;
		author_worktree_host(author_worktree_host&&)                         = delete;
		auto operator=(author_worktree_host&&) -> author_worktree_host&      = delete;

		/// \brief The pull request the window shows, or none; another pull
		/// request drops the plan and the last outcome.
		void set_pull_request(std::optional<core::pull_request_checkout> aPullRequest);
		/// \brief [[BPR-2510]]. The drafts associated with the shown pull
		/// request, in Home's order: each is checked (its folder still there,
		/// on its branch) before the first that serves is offered. When none
		/// does, the row says why and the worktree is looked for again.
		void set_associated(std::vector<associated_worktree> aWorktrees);
		/// \brief [[BPR-2510]]. Where agent setup's clone links and folders
		/// are read from. Looks again for the shown pull request.
		void set_clone_lookup(std::function<std::optional<clone_lookup>()> aClones);
		/// \brief [[BPR-2510]]. Looks for the pull request's worktree again: the
		/// clone links or folders changed.
		void look_again();
		/// \brief Choose Existing…: reads the folder and judges it.
		void choose_existing(std::string aLocation);
		/// \brief The set-up dialog's clone and destination: asks for the plan.
		void plan(std::string aClone, std::string aParent);
		/// \brief Set Up Worktree: runs the plan last published, then judges the new folder.
		void set_up();
		/// \brief [[BPR-2633]]. Fetch and Update: runs the update the last
		/// refusal planned, then judges the folder again.
		void update();
		/// \brief [[BPR-2664]]. Fetch and Update for a worktree already this
		/// pull request's, which GitHub has since moved ahead of: judges
		/// `aLocation`, runs the update the core plans for a refusal it
		/// mends (the same fetch and fast-forward), and judges it again. A
		/// worktree that needs nothing is handed back as it is; every
		/// refusal is `update`'s, and leaves the worktree as it was.
		void update_existing(std::string aLocation);
		/// \brief [[BPR-2664]]. The worktree already this pull request's, at
		/// `aLocation`, is behind it on GitHub (none: it is not): Fetch and
		/// Update is offered beside Open, and `update` runs it there.
		void set_behind(std::optional<std::string> aLocation);
		/// \brief The dialog was closed: the plan and a refusal shown in it are dropped.
		void dismiss_plan();
		/// \brief Stops what is running; what happened is then reported.
		void stop();

		[[nodiscard]] auto projection() const noexcept -> const author_worktree_projection&;
		void               shutdown();
		[[nodiscard]] auto is_quiescent() const noexcept -> bool;

	private:
		struct implementation;
		std::shared_ptr<implementation> Implementation;
	};
}

#endif
