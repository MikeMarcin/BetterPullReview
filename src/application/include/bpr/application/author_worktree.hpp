#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_AUTHOR_WORKTREE_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_AUTHOR_WORKTREE_HPP

#include "bpr/application/author_git_port.hpp"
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

		[[nodiscard]] auto accepted() const noexcept -> bool { return Refusal == core::worktree_refusal::none && Draft.has_value(); }
		auto               operator<=>(const author_worktree_outcome&) const = default;
	};

	/// \brief Reads `aLocation` and, when the core accepts it as the pull
	/// request's checkout, records it as its worktree: a local draft of that
	/// worktree and branch, targeting the pull request's base and associated
	/// with the pull request. Nothing in the folder changes.
	/// \param aNewId A fresh 32-hex identity, used only if a draft is created.
	[[nodiscard]] auto adopt_pull_request_worktree(local_draft_store& aStore, workspace_source_port& aSource, local_draft_git_port& aGit, std::string_view aLocation,
												   const core::pull_request_checkout& aPullRequest, core::local_draft_id aNewId, std::int64_t aNow, std::stop_token aStop)
		-> author_worktree_outcome;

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
		std::uint64_t                          Revision = 0U;

		auto operator==(const author_worktree_projection&) const -> bool = default;
	};

	class author_worktree_port
	{
	public:
		virtual ~author_worktree_port()                                     = default;
		virtual void publish(const author_worktree_projection& aProjection) = 0;
		/// \brief A folder was accepted: this draft is the pull request's worktree.
		virtual void adopted(const core::local_draft_id& aDraft) = 0;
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
		/// \brief The draft already associated with the shown pull request, or none.
		void set_associated(std::optional<core::local_draft_id> aDraft);
		/// \brief Choose Existing…: reads the folder and judges it.
		void choose_existing(std::string aLocation);
		/// \brief The set-up dialog's clone and destination: asks for the plan.
		void plan(std::string aClone, std::string aParent);
		/// \brief Set Up Worktree: runs the plan last published, then judges the new folder.
		void set_up();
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
