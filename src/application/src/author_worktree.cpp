#include "bpr/application/author_worktree.hpp"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <utility>
#include <vector>

namespace bpr::application {
	namespace {
		/// The most of Git's own words an outcome carries to the window.
		constexpr std::size_t maximum_outcome_message_bytes = 2000U;
		/// [[BPR-2510]]. The most clones found for a repository whose
		/// worktrees are listed: the linked one and the first few scanned.
		constexpr std::size_t maximum_listed_clones = 4U;
		/// The most bytes of a worktree's `HEAD` read to check it.
		constexpr std::uint64_t maximum_head_bytes = 4096U;

		[[nodiscard]] auto refusal_for(const local_draft_open_error& aError) noexcept -> core::worktree_refusal
		{
			switch (aError.Failure) {
			case local_draft_open_failure::not_git:    return core::worktree_refusal::not_a_checkout;
			case local_draft_open_failure::repository: return core::worktree_refusal::unsupported_repository;
			case local_draft_open_failure::cancelled:  return core::worktree_refusal::cancelled;
			case local_draft_open_failure::workspace:  break;
			}
			return aError.Workspace == std::optional{ workspace_failure::cancelled } ? core::worktree_refusal::cancelled : core::worktree_refusal::unreadable;
		}

		[[nodiscard]] auto bounded(std::string aText) -> std::string
		{
			if (aText.size() > maximum_outcome_message_bytes) {
				aText.resize(maximum_outcome_message_bytes);
			}
			return aText;
		}

		/// How the checkout's head stands to the pull request's, from the
		/// merge bases the isolated reader finds; a commit the objects lack
		/// is unknown, never fetched.
		[[nodiscard]] auto relation_of(local_draft_git_port& aGit, const local_draft_discovery& aDiscovery, const core::git_commit_oid& aPullRequest, author_worktree_outcome& aOutcome,
									   const std::stop_token aStop) -> core::head_relation
		{
			if (*aDiscovery.Head == aPullRequest) {
				return core::head_relation::same;
			}
			auto bases = aGit.merge_bases(aDiscovery.repository(), *aDiscovery.Head, aPullRequest, aStop);
			if (bases) {
				return core::relate_heads(*aDiscovery.Head, aPullRequest, std::optional{ std::move(*bases) });
			}
			if (bases.error().Failure == publication_git_failure::cancelled) {
				aOutcome.Refusal = core::worktree_refusal::cancelled;
			} else if (bases.error().Failure != publication_git_failure::object_unavailable) {
				aOutcome.Refusal = core::worktree_refusal::unreadable;
				aOutcome.Message = bounded(bases.error().Detail);
			}
			return core::head_relation::unknown;
		}

		/// The pull request's own target among what the reached clone names:
		/// its base repository, by the remote the verdict found, and its base
		/// branch.
		[[nodiscard]] auto target_of(const local_draft_discovery& aDiscovery, const core::worktree_verdict& aVerdict, const core::pull_request_checkout& aPullRequest)
			-> std::optional<core::chosen_target>
		{
			const auto found = std::ranges::find_if(aDiscovery.Destinations, [&](const core::destination_facts& aFacts) {
				return aFacts.Destination.Remote == aVerdict.BaseRemote && core::same_hosted_repository(aFacts.Destination.Repository, aPullRequest.Repository);
			});
			if (found == aDiscovery.Destinations.end()) {
				return std::nullopt;
			}
			return core::choose_target_explicitly(aDiscovery.Destinations,
												  { .Remote = found->Destination.Remote, .Repository = found->Destination.Repository, .Branch = aPullRequest.BaseRef });
		}

		[[nodiscard]] auto association_of(const core::chosen_target& aTarget, const core::pull_request_checkout& aPullRequest) -> core::local_draft_association
		{
			// The target's own spelling of the repository: the draft's rule
			// compares the two exactly as written there.
			auto association    = core::local_draft_association{ };
			association.Host    = aTarget.Target.Repository.Host;
			association.Owner   = aTarget.Target.Repository.Owner;
			association.Name    = aTarget.Target.Repository.Name;
			association.Number  = aPullRequest.Number;
			association.HeadRef = aPullRequest.HeadRef;
			return association;
		}

		[[nodiscard]] auto associated_with(const core::local_draft& aDraft, const core::pull_request_checkout& aPullRequest) -> bool
		{
			if (!aDraft.Association || aDraft.Association->Number != aPullRequest.Number) {
				return false;
			}
			auto repository  = core::remote_location{ };
			repository.Host  = aDraft.Association->Host;
			repository.Owner = aDraft.Association->Owner;
			repository.Name  = aDraft.Association->Name;
			return core::same_hosted_repository(repository, aPullRequest.Repository);
		}

		/// [[BPR-2510]]. What the checked-out branch's upstream is to the pull
		/// request, read with the author's own Git; none when it cannot be read.
		[[nodiscard]] auto tracking_of(author_git_port* const aAuthorGit, const local_draft_discovery& aDiscovery, const core::pull_request_checkout& aPullRequest, const std::stop_token aStop)
			-> core::branch_tracking
		{
			if (aAuthorGit == nullptr || aDiscovery.Branch.empty()) {
				return core::branch_tracking::none;
			}
			const auto branches = aAuthorGit->branch_upstreams(aDiscovery.Root.Location, aStop);
			if (!branches) {
				return core::branch_tracking::none;
			}
			const auto branch = std::ranges::find(*branches, aDiscovery.Branch, &core::local_branch_upstream::Name);
			if (branch == branches->end()) {
				return core::branch_tracking::none;
			}
			const auto remotes = aDiscovery.Chain ? std::span<const core::hosted_destination>{ aDiscovery.Chain->Destinations } : std::span<const core::hosted_destination>{ };
			return core::branch_tracking_of(aPullRequest, remotes, *branch);
		}

		[[nodiscard]] auto git_refusal(const author_git_error& aError, const core::worktree_refusal aOtherwise, author_worktree_outcome aOutcome) -> author_worktree_outcome
		{
			switch (aError.Failure) {
			case author_git_failure::unavailable: aOutcome.Refusal = core::worktree_refusal::git_unavailable; break;
			case author_git_failure::cancelled:   aOutcome.Refusal = core::worktree_refusal::cancelled; break;
			case author_git_failure::start:
			case author_git_failure::timeout:
			case author_git_failure::bounds:
			case author_git_failure::failed:
			case author_git_failure::malformed:   aOutcome.Refusal = aOtherwise; break;
			}
			aOutcome.Message = bounded(aError.Failure == author_git_failure::timeout && aError.Message.empty() ? std::string{ "Git did not finish in time." } : aError.Message);
			return aOutcome;
		}
	} // namespace

	auto adopt_pull_request_worktree(local_draft_store& aStore, workspace_source_port& aSource, local_draft_git_port& aGit, const std::string_view aLocation,
									 const core::pull_request_checkout& aPullRequest, core::local_draft_id aNewId, const std::int64_t aNow, const std::stop_token aStop,
									 author_git_port* const aAuthorGit, std::optional<local_draft_discovery>* const aObserved) -> author_worktree_outcome
	{
		auto outcome      = author_worktree_outcome{ };
		outcome.Location  = std::string{ aLocation };
		const auto refuse = [&outcome](const core::worktree_refusal aRefusal) {
			outcome.Refusal = aRefusal;
			return outcome;
		};
		// [[BPR-2593]]. Handed on, so opening the draft does not scan the worktree again.
		const auto keep = [aObserved](local_draft_discovery& aDiscovery) {
			if (aObserved != nullptr) {
				*aObserved = std::move(aDiscovery);
			}
		};
		if (!core::valid(aPullRequest)) {
			return refuse(core::worktree_refusal::pull_request_unknown);
		}
		auto discovered = discover_local_draft(aSource, aGit, aLocation, std::nullopt, aStop);
		if (!discovered) {
			return refuse(refusal_for(discovered.error()));
		}
		auto discovery = std::move(*discovered);
		auto facts     = core::checkout_facts{ };
		facts.Source   = discovery.Source;
		facts.Branch   = discovery.Branch;
		facts.Head     = discovery.Head;
		if (discovery.Chain) {
			facts.Remotes = discovery.Chain->Destinations;
		}
		outcome.Branch = discovery.Branch;
		outcome.Head   = discovery.Head;
		if (discovery.Source == core::source_state::branch && discovery.Head) {
			facts.Relation = relation_of(aGit, discovery, *aPullRequest.Head, outcome, aStop);
			if (outcome.Refusal != core::worktree_refusal::none) {
				return outcome;
			}
			facts.Tracking = tracking_of(aAuthorGit, discovery, aPullRequest, aStop);
		}
		const auto verdict = core::decide_worktree_choice(aPullRequest, facts);
		outcome.Relation   = verdict.Relation;
		if (!verdict.accepted()) {
			// [[BPR-2633]]. What Fetch and Update would run, when it can mend this.
			outcome.Update = core::plan_worktree_update(aPullRequest, discovery.Root.Location, discovery.Branch, verdict);
			return refuse(verdict.Refusal);
		}
		const auto target = target_of(discovery, verdict, aPullRequest);
		if (!target) {
			return refuse(core::worktree_refusal::base_repository_missing);
		}
		if (!discovery.Target || discovery.Target->Target != target->Target) {
			auto retargeted = retarget_discovery(aSource, aGit, std::move(discovery), *target, aStop);
			if (!retargeted) {
				return refuse(refusal_for(retargeted.error()));
			}
			discovery = std::move(*retargeted);
		}
		auto drafts = aStore.list();
		if (!drafts) {
			return refuse(core::worktree_refusal::store);
		}
		const auto association = association_of(*target, aPullRequest);
		const auto resolution  = core::resolve_worktree(*drafts, discovery.Root, discovery.Branch);
		if (resolution.Moved) {
			return refuse(core::worktree_refusal::moved);
		}
		if (resolution.Resume) {
			// The worktree's own draft for this branch: it becomes this pull
			// request's, with the pull request's base as its target. One
			// that was an earlier pull request's from the same branch is the
			// branch's still, and follows it to the pull request shown.
			const auto& existing = (*drafts)[*resolution.Resume];
			if (associated_with(existing, aPullRequest)) {
				outcome.Draft = existing.Id;
				keep(discovery);
				return outcome;
			}
			auto draft = existing;
			if (draft.Target.Target != target->Target) {
				auto retargeted = core::retarget_draft(draft, draft.Version, *target, discovery.Chain ? discovery.Chain->Hops : std::vector<core::local_remote_hop>{ }, aNow);
				if (!retargeted) {
					return refuse(core::worktree_refusal::store);
				}
				draft = std::move(*retargeted);
			}
			auto associated = core::associate_renamed_draft(draft, draft.Version, association, aPullRequest.BaseRef, aNow);
			if (!associated || !aStore.put(*associated, existing.Version, { })) {
				return refuse(core::worktree_refusal::store);
			}
			outcome.Draft = associated->Id;
			keep(discovery);
			return outcome;
		}
		if (aStop.stop_requested()) {
			return refuse(core::worktree_refusal::cancelled);
		}
		if (!discovery.ready()) {
			// The base branch's tip is not known here, or shares no single
			// base with the branch: the pull request's comparison cannot be read.
			return refuse(core::worktree_refusal::base_branch_missing);
		}
		auto capture = capture_local_draft(aSource, aGit, discovery, { }, aNow, aStop);
		if (!capture) {
			return refuse(capture.error().Failure == local_draft_capture_failure::cancelled ? core::worktree_refusal::cancelled : core::worktree_refusal::unreadable);
		}
		auto created = core::create_local_draft(*drafts, std::move(aNewId), worktree_of(discovery), discovery.Branch, *target,
												discovery.Chain ? discovery.Chain->Hops : std::vector<core::local_remote_hop>{ }, std::move(capture->Candidate), aNow);
		if (!created) {
			return refuse(core::worktree_refusal::store);
		}
		auto associated = core::associate_renamed_draft(*created, created->Version, association, aPullRequest.BaseRef, aNow);
		if (!associated || !aStore.put(*associated, std::nullopt, capture->Objects)) {
			return refuse(core::worktree_refusal::store);
		}
		outcome.Draft = associated->Id;
		keep(discovery);
		return outcome;
	}

	auto plan_pull_request_worktree(workspace_source_port& aSource, const std::string_view aClone, const std::string_view aParent, const core::pull_request_checkout& aPullRequest,
									const std::stop_token aStop) -> author_worktree_planning
	{
		auto planning   = author_worktree_planning{ };
		planning.Clone  = std::string{ aClone };
		planning.Parent = std::string{ aParent };
		auto session    = aSource.open(aClone, aStop);
		if (!session) {
			planning.Refusal = session.error() == workspace_failure::cancelled ? core::worktree_refusal::cancelled
				: session.error() == workspace_failure::missing                ? core::worktree_refusal::not_a_checkout
																			   : core::worktree_refusal::unreadable;
			return planning;
		}
		const auto& root = (*session)->observation();
		if ((root.Kind != core::workspace_root_kind::git_checkout && root.Kind != core::workspace_root_kind::git_linked_worktree) || !root.Repository) {
			planning.Refusal = core::worktree_refusal::not_a_checkout;
			return planning;
		}
		const auto config = (*session)->read_git(workspace_git_area::common, "config", core::maximum_clone_config_bytes, aStop);
		if (!config) {
			planning.Refusal = core::worktree_refusal::unreadable;
			return planning;
		}
		const auto remotes = core::parse_git_config_remotes(std::string_view{ reinterpret_cast<const char*>(config->data()), config->size() });
		const auto parent  = aParent.empty() ? core::default_worktree_parent(aClone) : std::string{ aParent };
		auto       plan    = core::plan_worktree_setup(aPullRequest, aClone, remotes, parent);
		if (!plan) {
			planning.Refusal = plan.error();
			return planning;
		}
		planning.Plan = std::move(*plan);
		return planning;
	}

	auto set_up_pull_request_worktree(author_git_port& aGit, const core::worktree_setup_plan& aPlan, const std::stop_token aStop) -> author_worktree_outcome
	{
		auto outcome     = author_worktree_outcome{ };
		outcome.Location = aPlan.Path;
		outcome.Branch   = aPlan.Branch;
		for (const auto& fetch : aPlan.Fetches) {
			if (auto fetched = aGit.fetch(fetch, aStop); !fetched) {
				return git_refusal(fetched.error(), core::worktree_refusal::fetch_failed, std::move(outcome));
			}
		}
		const auto tracking = aPlan.HeadTracking.empty() ? "refs/remotes/" + aPlan.HeadRemote + "/" + aPlan.Branch : aPlan.HeadTracking;
		const auto hosted   = aGit.ref_tip(aPlan.Clone, tracking, aStop);
		if (!hosted) {
			return git_refusal(hosted.error(), core::worktree_refusal::fetch_failed, std::move(outcome));
		}
		if (!*hosted) {
			outcome.Refusal = core::worktree_refusal::fetch_failed;
			return outcome;
		}
		const auto local = aGit.ref_tip(aPlan.Clone, "refs/heads/" + aPlan.Branch, aStop);
		if (!local) {
			return git_refusal(local.error(), core::worktree_refusal::add_failed, std::move(outcome));
		}
		auto add = std::optional{ aPlan.Add };
		if (*local) {
			// The clone has the branch already: it is used as it is when it
			// is GitHub's or ahead of it, and never moved when it is not.
			outcome.Head  = **local;
			auto relation = core::head_relation::same;
			if (**local != **hosted) {
				const auto ahead  = aGit.count_commits(aPlan.Clone, **local, **hosted, aStop);
				const auto behind = aGit.count_commits(aPlan.Clone, **hosted, **local, aStop);
				if (!ahead || !behind) {
					return git_refusal(!ahead ? ahead.error() : behind.error(), core::worktree_refusal::add_failed, std::move(outcome));
				}
				relation = core::relate_counts(*ahead, *behind);
			}
			outcome.Relation = relation;
			if (relation == core::head_relation::behind || relation == core::head_relation::diverged) {
				outcome.Refusal = relation == core::head_relation::behind ? core::worktree_refusal::local_branch_behind : core::worktree_refusal::local_branch_diverged;
				return outcome;
			}
			add = core::make_worktree_add_command(aPlan.Clone, aPlan.Path, aPlan.Branch, aPlan.HeadRemote, false);
		}
		if (!add) {
			outcome.Refusal = core::worktree_refusal::invalid_destination;
			return outcome;
		}
		if (auto added = aGit.add_worktree(*add, aStop); !added) {
			return git_refusal(added.error(), core::worktree_refusal::add_failed, std::move(outcome));
		}
		outcome.Created = true;
		return outcome;
	}

	auto update_pull_request_worktree(author_git_port& aGit, const core::worktree_update_plan& aPlan, const std::stop_token aStop) -> author_worktree_outcome
	{
		auto outcome     = author_worktree_outcome{ };
		outcome.Location = aPlan.Worktree;
		outcome.Branch   = aPlan.Branch;
		// The fetch writes only the remote's tracking ref; nothing else here
		// changes until the core says to fast-forward.
		if (auto fetched = aGit.fetch(aPlan.Fetch, aStop); !fetched) {
			return git_refusal(fetched.error(), core::worktree_refusal::fetch_failed, std::move(outcome));
		}
		auto       facts   = core::worktree_update_facts{ };
		const auto present = aGit.has_commit(aPlan.Worktree, aPlan.Head, aStop);
		if (!present) {
			return git_refusal(present.error(), core::worktree_refusal::unreadable, std::move(outcome));
		}
		facts.HeadPresent = *present;
		const auto status = aGit.status(aPlan.Worktree, aStop);
		if (!status) {
			return git_refusal(status.error(), core::worktree_refusal::unreadable, std::move(outcome));
		}
		facts.Branch          = status->Branch;
		facts.Local           = status->Head;
		facts.Uncommitted     = core::blocks_fast_forward(*status);
		outcome.Head          = status->Head;
		const auto unfinished = aGit.history_in_progress(aPlan.Worktree, aStop);
		if (!unfinished) {
			return git_refusal(unfinished.error(), core::worktree_refusal::unreadable, std::move(outcome));
		}
		facts.InProgress = !unfinished->empty();
		if (facts.HeadPresent && facts.Local) {
			facts.Relation = core::head_relation::same;
			if (*facts.Local != aPlan.Head) {
				const auto ahead  = aGit.count_commits(aPlan.Worktree, *facts.Local, aPlan.Head, aStop);
				const auto behind = aGit.count_commits(aPlan.Worktree, aPlan.Head, *facts.Local, aStop);
				if (!ahead || !behind) {
					return git_refusal(!ahead ? ahead.error() : behind.error(), core::worktree_refusal::unreadable, std::move(outcome));
				}
				facts.Relation = core::relate_counts(*ahead, *behind);
			}
		}
		outcome.Relation    = facts.Relation;
		const auto decision = core::decide_worktree_update(aPlan, facts);
		switch (decision.Step) {
		case core::worktree_update_step::refuse:
			outcome.Refusal = decision.Refusal;
			if (!unfinished->empty()) {
				outcome.Message = bounded(*unfinished);
			}
			return outcome;
		case core::worktree_update_step::judge: return outcome;
		case core::worktree_update_step::fast_forward:
			if (auto moved = aGit.fast_forward(aPlan.FastForward, aStop); !moved) {
				return git_refusal(moved.error(), core::worktree_refusal::update_failed, std::move(outcome));
			}
			outcome.Head     = aPlan.Head;
			outcome.Relation = core::head_relation::same;
			return outcome;
		}
		return outcome;
	}

	auto list_clone_worktrees(author_git_port& aGit, const core::clone_candidate& aClone, const std::stop_token aStop) -> std::optional<core::clone_worktree_facts>
	{
		auto worktrees = aGit.list_worktrees(aClone.Path, aStop);
		if (!worktrees) {
			return std::nullopt;
		}
		auto branches = aGit.branch_upstreams(aClone.Path, aStop);
		if (!branches) {
			return std::nullopt;
		}
		return core::clone_worktree_facts{ .Clone = aClone.Path, .Remotes = aClone.Remotes, .Worktrees = std::move(*worktrees), .Branches = std::move(*branches) };
	}

	auto stable_name(const stale_worktree_reason aReason) noexcept -> std::string_view
	{
		switch (aReason) {
		case stale_worktree_reason::missing:      return "missing";
		case stale_worktree_reason::other_branch: return "other_branch";
		}
		return "missing";
	}

	auto recheck_associated_worktree(workspace_source_port& aSource, const associated_worktree& aWorktree, const std::stop_token aStop) -> std::optional<stale_worktree>
	{
		const auto stale = [&aWorktree](const stale_worktree_reason aReason, std::string aFound = { }) {
			return std::optional{ stale_worktree{ .Worktree = aWorktree, .Reason = aReason, .Found = std::move(aFound) } };
		};
		auto session = aSource.open(aWorktree.Location, aStop);
		if (!session) {
			return session.error() == workspace_failure::missing ? stale(stale_worktree_reason::missing) : std::nullopt;
		}
		const auto& root = (*session)->observation();
		if (root.Kind != core::workspace_root_kind::git_checkout && root.Kind != core::workspace_root_kind::git_linked_worktree) {
			return stale(stale_worktree_reason::missing);
		}
		const auto head = (*session)->read_git(workspace_git_area::worktree, "HEAD", maximum_head_bytes, aStop);
		if (!head) {
			return std::nullopt;
		}
		auto branch = core::head_branch(std::string_view{ reinterpret_cast<const char*>(head->data()), head->size() });
		if (branch != aWorktree.Branch) {
			return stale(stale_worktree_reason::other_branch, std::move(branch));
		}
		return std::nullopt;
	}

	namespace {
		/// The clone's remotes, read from its configuration as data.
		[[nodiscard]] auto clone_remotes(workspace_source_port& aSource, const std::string_view aClone, const std::stop_token aStop) -> std::optional<std::vector<core::git_remote>>
		{
			auto session = aSource.open(aClone, aStop);
			if (!session) {
				return std::nullopt;
			}
			const auto config = (*session)->read_git(workspace_git_area::common, "config", core::maximum_clone_config_bytes, aStop);
			if (!config) {
				return std::nullopt;
			}
			return core::parse_git_config_remotes(std::string_view{ reinterpret_cast<const char*>(config->data()), config->size() });
		}
	} // namespace

	struct author_worktree_host::implementation : std::enable_shared_from_this<implementation>
	{
		implementation(author_worktree_services aServices, effect_executor& aEffects, effect_executor& aAuthorGitLane, decision_executor& aDecisions, author_worktree_port& aPort)
			: Services{ std::move(aServices) }
			, Effects{ aEffects }
			, AuthorGitLane{ aAuthorGitLane }
			, Decisions{ aDecisions }
			, Port{ aPort }
		{
			Projection.GitAvailable = Services.AuthorGit != nullptr;
		}

		author_worktree_services Services;
		effect_executor&         Effects;
		effect_executor&         AuthorGitLane;
		decision_executor&       Decisions;
		author_worktree_port&    Port;

		author_worktree_projection Projection;
		/// The pull request the running work is for; another one drops its answer.
		std::uint64_t Generation = 0U;
		/// The newest plan asked for; an older answer is dropped.
		std::uint64_t PlanGeneration = 0U;
		/// [[BPR-2510]]. The newest look for the worktree, and the newest
		/// check of the associated drafts; an older answer is dropped.
		std::uint64_t                    DiscoveryGeneration   = 0U;
		std::uint64_t                    AssociationGeneration = 0U;
		std::vector<associated_worktree> AssociatedAsked;
		bool                             Stopped = false;
		std::stop_source                 Stop;
		std::atomic_size_t               Outstanding{ 0U };
		/// [[BPR-2664]]. The associated worktree that is behind, when one is.
		std::optional<std::string> Behind;

		// Effect lane only.
		std::mutex                            EffectMutex;
		std::unique_ptr<local_draft_store>    Store;
		std::unique_ptr<local_draft_git_port> Reader;

		void publish()
		{
			const auto found = Projection.Discovery && Projection.Discovery->Selection.State != core::worktree_selection_state::none;
			const auto one   = found && Projection.Discovery->Selection.State == core::worktree_selection_state::found && Projection.Discovery->Selection.Candidates.size() == 1U;
			// [[BPR-2633]]. The last refusal planned an update it can mend.
			const auto updatable = Projection.Outcome && Projection.Outcome->Update && core::worktree_update_mends(Projection.Outcome->Refusal);
			Projection.Offer     = core::decide_worktree_offer({ .PullRequest  = Projection.PullRequest.has_value() && core::valid(*Projection.PullRequest),
																 .Associated   = Projection.Associated.has_value(),
																 .GitAvailable = Projection.GitAvailable,
																 .Activity     = Projection.Activity,
																 .Found        = found,
																 .FoundOne     = one,
																 .Updatable    = updatable,
																 .Behind       = Behind.has_value() });
			++Projection.Revision;
			Port.publish(Projection);
		}

		/// Runs `aEffect` on `aLane`, then `aThen` on the decision lane.
		template <typename TEffect, typename TThen>
		void run(effect_executor& aLane, TEffect aEffect, TThen aThen)
		{
			auto self  = shared_from_this();
			auto token = Stop.get_token();
			++Outstanding;
			aLane.post([self, effect = std::move(aEffect), then = std::move(aThen), token]() mutable {
				auto result = effect(*self, token);
				self->Decisions.post([host = self, finish = std::move(then), outcome = std::move(result)]() mutable {
					--host->Outstanding;
					if (!host->Stopped) {
						finish(*host, std::move(outcome));
					}
				});
			});
		}

		/// Effect lane: reads the folder with this profile's store and reader.
		/// What it observed of an accepted folder is handed on with it.
		[[nodiscard]] auto adopt(const std::string& aLocation, const core::pull_request_checkout& aPullRequest, core::local_draft_id aNewId, const std::int64_t aNow,
								 const std::stop_token aStop) -> std::pair<author_worktree_outcome, std::optional<local_draft_discovery>>
		{
			const auto lock = std::scoped_lock{ EffectMutex };
			auto       none = author_worktree_outcome{ };
			none.Location   = aLocation;
			if (!Store && Services.Store) {
				Store = Services.Store();
			}
			if (!Reader && Services.Reader) {
				if (auto made = Services.Reader(aStop)) {
					Reader = std::move(*made);
				}
			}
			if (!Store || Services.Source == nullptr) {
				none.Refusal = core::worktree_refusal::store;
				return { std::move(none), std::nullopt };
			}
			if (!Reader) {
				none.Refusal = core::worktree_refusal::git_unavailable;
				return { std::move(none), std::nullopt };
			}
			auto observed = std::optional<local_draft_discovery>{ };
			auto outcome  = adopt_pull_request_worktree(*Store, *Services.Source, *Reader, aLocation, aPullRequest, std::move(aNewId), aNow, aStop, Services.AuthorGit, &observed);
			return { std::move(outcome), std::move(observed) };
		}

		/// [[BPR-2510]]. Looks for the shown pull request's worktree: the
		/// clones agent setup finds for its repository (effect lane), then
		/// their worktrees through the author's Git (its lane), then the
		/// core's pick. The caller publishes the start.
		void discover()
		{
			const auto asked = ++DiscoveryGeneration;
			Projection.Discovery.reset();
			if (!Projection.PullRequest || !core::valid(*Projection.PullRequest) || !Services.Clones) {
				return;
			}
			auto lookup = Services.Clones();
			if (!lookup) {
				return;
			}
			const auto& pullRequest = *Projection.PullRequest;
			auto        repository  = clone_repository{ };
			repository.Host         = pullRequest.Repository.Host;
			repository.Owner        = pullRequest.Repository.Owner;
			repository.Name         = pullRequest.Repository.Name;
			Projection.Discovery    = author_worktree_discovery{ };
			run(
				Effects,
				[asking = std::move(repository), clones = std::move(*lookup)](implementation&, const std::stop_token aStop) {
					auto found = locate_repository_clones(asking, clones, aStop);
					if (found.size() > maximum_listed_clones) {
						found.resize(maximum_listed_clones);
					}
					return found;
				},
				[asked](implementation& aSelf, std::vector<located_clone> aFound) {
					if (asked != aSelf.DiscoveryGeneration || !aSelf.Projection.Discovery || !aSelf.Projection.PullRequest) {
						return;
					}
					auto& discovery = *aSelf.Projection.Discovery;
					if (!aFound.empty()) {
						discovery.Clone  = aFound.front().Clone.Path;
						discovery.Linked = aFound.front().Linked;
					}
					if (aFound.empty() || aSelf.Services.AuthorGit == nullptr) {
						discovery.State = worktree_discovery_state::done;
						aSelf.publish();
						return;
					}
					aSelf.run(
						aSelf.AuthorGitLane,
						[located = std::move(aFound), shown = *aSelf.Projection.PullRequest](implementation& aLane, const std::stop_token aStop) {
							auto listed = std::vector<core::clone_worktree_facts>{ };
							for (const auto& clone : located) {
								if (auto facts = list_clone_worktrees(*aLane.Services.AuthorGit, clone.Clone, aStop)) {
									listed.push_back(std::move(*facts));
								}
							}
							return core::select_pull_request_worktree(shown, listed);
						},
						[asked](implementation& aLane, core::worktree_selection aSelection) {
							if (asked != aLane.DiscoveryGeneration || !aLane.Projection.Discovery) {
								return;
							}
							aLane.Projection.Discovery->Selection = std::move(aSelection);
							aLane.Projection.Discovery->State     = worktree_discovery_state::done;
							aLane.publish();
						});
				});
		}

		void finished(const std::uint64_t aGeneration, author_worktree_outcome aOutcome, std::optional<local_draft_discovery> aObserved = std::nullopt)
		{
			if (aGeneration != Generation) {
				return;
			}
			Projection.Activity = core::worktree_activity::idle;
			const auto draft    = aOutcome.accepted() ? aOutcome.Draft : std::nullopt;
			Projection.Outcome  = std::move(aOutcome);
			if (draft) {
				Projection.Associated = draft;
				Projection.Planning.reset();
			}
			publish();
			if (draft) {
				Port.adopted(*draft, std::move(aObserved));
			}
		}

		/// [[BPR-2633]]. Runs `aPlan` on the author-Git lane, then judges the
		/// folder again; a refusal the author can put right keeps the plan.
		void run_update(core::worktree_update_plan aPlan)
		{
			run(
				AuthorGitLane,
				[plan = aPlan](implementation& aSelf, const std::stop_token aStop) { return update_pull_request_worktree(*aSelf.Services.AuthorGit, plan, aStop); },
				[generation = Generation, again = std::move(aPlan)](implementation& aSelf, author_worktree_outcome aOutcome) {
					if (generation != aSelf.Generation) {
						return;
					}
					if (aOutcome.Refusal != core::worktree_refusal::none) {
						// Offered again when the author can put it right and press once more.
						if (core::worktree_update_mends(aOutcome.Refusal)) {
							aOutcome.Update = again;
						}
						aSelf.finished(generation, std::move(aOutcome));
						return;
					}
					// At the head now, or already there: judged as any chosen folder is.
					aSelf.begin_adoption(std::move(aOutcome.Location), false);
				});
		}

		void begin_adoption(std::string aLocation, const bool aCreated)
		{
			auto id  = Services.NewId ? Services.NewId() : core::local_draft_id{ };
			auto now = Services.Now ? Services.Now() : std::int64_t{ 0 };
			run(
				Effects,
				[location = std::move(aLocation), pullRequest = *Projection.PullRequest, fresh = std::move(id), now](implementation& aSelf, const std::stop_token aStop) mutable {
					return aSelf.adopt(location, pullRequest, std::move(fresh), now, aStop);
				},
				[generation = Generation, aCreated](implementation& aSelf, std::pair<author_worktree_outcome, std::optional<local_draft_discovery>> aAdopted) {
					aAdopted.first.Created = aCreated;
					aSelf.finished(generation, std::move(aAdopted.first), std::move(aAdopted.second));
				});
		}
	};

	author_worktree_host::author_worktree_host(author_worktree_services aServices, effect_executor& aEffects, effect_executor& aAuthorGitLane, decision_executor& aDecisions,
											   author_worktree_port& aPort)
		: Implementation{ std::make_shared<implementation>(std::move(aServices), aEffects, aAuthorGitLane, aDecisions, aPort) }
	{
	}

	author_worktree_host::~author_worktree_host()
	{
		shutdown();
	}

	void author_worktree_host::set_pull_request(std::optional<core::pull_request_checkout> aPullRequest)
	{
		auto& self = *Implementation;
		if (self.Stopped || self.Projection.PullRequest == aPullRequest) {
			return;
		}
		// The same pull request with a newer head keeps what is shown and
		// running; another pull request starts clean.
		const auto same = self.Projection.PullRequest && aPullRequest && self.Projection.PullRequest->Number == aPullRequest->Number
			&& core::same_hosted_repository(self.Projection.PullRequest->Repository, aPullRequest->Repository);
		self.Projection.PullRequest = std::move(aPullRequest);
		if (!same) {
			++self.Generation;
			++self.PlanGeneration;
			++self.AssociationGeneration;
			self.AssociatedAsked.clear();
			self.Projection.Activity = core::worktree_activity::idle;
			self.Projection.Associated.reset();
			self.Projection.Stale.reset();
			self.Projection.Planning.reset();
			self.Projection.Outcome.reset();
		}
		// [[BPR-2510]]. A new pull request, or a new head (a commit match may
		// change), is looked for again.
		self.discover();
		self.publish();
	}

	void author_worktree_host::set_associated(std::vector<associated_worktree> aWorktrees)
	{
		auto& self = *Implementation;
		if (self.Stopped || (aWorktrees == self.AssociatedAsked && (!aWorktrees.empty() || !self.Projection.Associated))) {
			return;
		}
		self.AssociatedAsked = aWorktrees;
		const auto asked     = ++self.AssociationGeneration;
		if (aWorktrees.empty() || self.Services.Source == nullptr) {
			self.Projection.Associated = aWorktrees.empty() ? std::nullopt : std::optional{ aWorktrees.front().Draft };
			self.Projection.Stale.reset();
			self.publish();
			return;
		}
		// [[BPR-2510]]. Each is checked before it is offered: still there, on
		// its branch. The first that serves is the one opened.
		self.run(
			self.Effects,
			[worktrees = aWorktrees](implementation& aSelf, const std::stop_token aStop) {
				auto checks = std::vector<std::optional<stale_worktree>>{ };
				for (const auto& worktree : worktrees) {
					checks.push_back(recheck_associated_worktree(*aSelf.Services.Source, worktree, aStop));
				}
				return checks;
			},
			[asked, worktrees = aWorktrees](implementation& aSelf, std::vector<std::optional<stale_worktree>> aChecks) {
				if (asked != aSelf.AssociationGeneration) {
					return;
				}
				const auto serving = std::ranges::find_if(aChecks, [](const std::optional<stale_worktree>& aCheck) { return !aCheck.has_value(); });
				if (serving != aChecks.end()) {
					aSelf.Projection.Associated = worktrees[static_cast<std::size_t>(serving - aChecks.begin())].Draft;
					aSelf.Projection.Stale.reset();
				} else {
					aSelf.Projection.Associated.reset();
					aSelf.Projection.Stale = aChecks.front();
					if (!aSelf.Projection.Discovery || aSelf.Projection.Discovery->State == worktree_discovery_state::done) {
						aSelf.discover();
					}
				}
				aSelf.publish();
			});
	}

	void author_worktree_host::set_clone_lookup(std::function<std::optional<clone_lookup>()> aClones)
	{
		Implementation->Services.Clones = std::move(aClones);
		look_again();
	}

	void author_worktree_host::look_again()
	{
		auto& self = *Implementation;
		if (self.Stopped) {
			return;
		}
		self.discover();
		self.publish();
	}

	void author_worktree_host::choose_existing(std::string aLocation)
	{
		auto& self = *Implementation;
		if (self.Stopped || aLocation.empty() || self.Projection.Activity != core::worktree_activity::idle) {
			return;
		}
		if (!self.Projection.PullRequest || !core::valid(*self.Projection.PullRequest)) {
			auto unread             = author_worktree_outcome{ };
			unread.Refusal          = core::worktree_refusal::pull_request_unknown;
			unread.Location         = std::move(aLocation);
			self.Projection.Outcome = std::move(unread);
			self.publish();
			return;
		}
		self.Projection.Activity = core::worktree_activity::reading;
		self.Projection.Outcome.reset();
		self.publish();
		self.begin_adoption(std::move(aLocation), false);
	}

	void author_worktree_host::plan(std::string aClone, std::string aParent)
	{
		auto& self = *Implementation;
		if (self.Stopped || !self.Projection.PullRequest || self.Services.Source == nullptr || self.Projection.Activity == core::worktree_activity::setting_up) {
			return;
		}
		const auto asked = ++self.PlanGeneration;
		if (aClone.empty()) {
			self.Projection.Planning.reset();
			self.publish();
			return;
		}
		self.run(
			self.Effects,
			[clone = std::move(aClone), parent = std::move(aParent), pullRequest = *self.Projection.PullRequest](implementation& aSelf, const std::stop_token aStop) {
				return plan_pull_request_worktree(*aSelf.Services.Source, clone, parent, pullRequest, aStop);
			},
			[asked](implementation& aSelf, author_worktree_planning aPlanning) {
				if (asked != aSelf.PlanGeneration) {
					return;
				}
				if (aPlanning.Refusal != core::worktree_refusal::none || aSelf.Services.AuthorGit == nullptr || !aSelf.Projection.PullRequest) {
					aSelf.Projection.Planning = std::move(aPlanning);
					aSelf.publish();
					return;
				}
				// [[BPR-2510]]. A clone that already has a worktree on the pull
				// request offers that one, and no plan for a second.
				aSelf.run(
					aSelf.AuthorGitLane,
					[planning = std::move(aPlanning), pullRequest = *aSelf.Projection.PullRequest](implementation& aLane, const std::stop_token aStop) mutable {
						const auto remotes = aLane.Services.Source != nullptr ? clone_remotes(*aLane.Services.Source, planning.Clone, aStop) : std::nullopt;
						if (remotes) {
							const auto clone = core::clone_candidate{ .Path = planning.Clone, .Folder = { }, .Remotes = *remotes, .Branch = { } };
							if (auto facts = list_clone_worktrees(*aLane.Services.AuthorGit, clone, aStop)) {
								planning.Existing = core::select_pull_request_worktree(pullRequest, std::vector{ std::move(*facts) });
							}
						}
						if (planning.Existing.State != core::worktree_selection_state::none) {
							planning.Plan.reset();
						}
						return planning;
					},
					[asked](implementation& aLane, author_worktree_planning aListed) {
						if (asked != aLane.PlanGeneration) {
							return;
						}
						aLane.Projection.Planning = std::move(aListed);
						aLane.publish();
					});
			});
	}

	void author_worktree_host::set_up()
	{
		auto& self = *Implementation;
		if (self.Stopped || self.Projection.Activity != core::worktree_activity::idle || !self.Projection.Planning || !self.Projection.Planning->Plan || !self.Projection.PullRequest) {
			return;
		}
		if (self.Services.AuthorGit == nullptr) {
			auto unavailable        = author_worktree_outcome{ };
			unavailable.Refusal     = core::worktree_refusal::git_unavailable;
			unavailable.Location    = self.Projection.Planning->Plan->Path;
			self.Projection.Outcome = std::move(unavailable);
			self.publish();
			return;
		}
		self.Projection.Activity = core::worktree_activity::setting_up;
		self.Projection.Outcome.reset();
		self.publish();
		self.run(
			self.AuthorGitLane,
			[plan = *self.Projection.Planning->Plan](implementation& aSelf, const std::stop_token aStop) { return set_up_pull_request_worktree(*aSelf.Services.AuthorGit, plan, aStop); },
			[generation = self.Generation](implementation& aSelf, author_worktree_outcome aOutcome) {
				if (generation != aSelf.Generation) {
					return;
				}
				if (aOutcome.Refusal != core::worktree_refusal::none || !aOutcome.Created) {
					aSelf.finished(generation, std::move(aOutcome));
					return;
				}
				// The new folder is judged as any chosen one is.
				aSelf.begin_adoption(std::move(aOutcome.Location), true);
			});
	}

	void author_worktree_host::update()
	{
		auto& self = *Implementation;
		// [[BPR-2664]]. Beside Open: the associated worktree that is behind.
		if (!self.Stopped && self.Projection.Activity == core::worktree_activity::idle && self.Projection.Offer.Update && self.Projection.Offer.Open && self.Behind
			&& !(self.Projection.Outcome && self.Projection.Outcome->Update)) {
			update_existing(*self.Behind);
			return;
		}
		if (self.Stopped || self.Projection.Activity != core::worktree_activity::idle || !self.Projection.Offer.Update || !self.Projection.Outcome || !self.Projection.Outcome->Update
			|| self.Services.AuthorGit == nullptr) {
			return;
		}
		auto plan                = *self.Projection.Outcome->Update;
		self.Projection.Activity = core::worktree_activity::updating;
		self.Projection.Outcome.reset();
		self.publish();
		self.run_update(std::move(plan));
	}

	void author_worktree_host::set_behind(std::optional<std::string> aLocation)
	{
		auto& self = *Implementation;
		if (self.Stopped || self.Behind == aLocation) {
			return;
		}
		self.Behind = std::move(aLocation);
		self.publish();
	}

	void author_worktree_host::update_existing(std::string aLocation)
	{
		auto& self = *Implementation;
		if (self.Stopped || aLocation.empty() || self.Projection.Activity != core::worktree_activity::idle || self.Services.AuthorGit == nullptr || !self.Projection.PullRequest
			|| !core::valid(*self.Projection.PullRequest)) {
			return;
		}
		// One press: the folder is judged, the update its refusal plans runs,
		// and the folder is judged again. Shown as updating throughout.
		self.Projection.Activity = core::worktree_activity::updating;
		self.Projection.Outcome.reset();
		self.publish();
		auto id  = self.Services.NewId ? self.Services.NewId() : core::local_draft_id{ };
		auto now = self.Services.Now ? self.Services.Now() : std::int64_t{ 0 };
		self.run(
			self.Effects,
			[location = std::move(aLocation), pullRequest = *self.Projection.PullRequest, fresh = std::move(id), now](implementation& aSelf, const std::stop_token aStop) mutable {
				return aSelf.adopt(location, pullRequest, std::move(fresh), now, aStop);
			},
			[generation = self.Generation](implementation& aSelf, std::pair<author_worktree_outcome, std::optional<local_draft_discovery>> aAdopted) {
				if (generation != aSelf.Generation) {
					return;
				}
				if (aAdopted.first.Update && core::worktree_update_mends(aAdopted.first.Refusal)) {
					aSelf.run_update(*aAdopted.first.Update);
					return;
				}
				// At the head already, or refused for what no update mends.
				aSelf.finished(generation, std::move(aAdopted.first), std::move(aAdopted.second));
			});
	}

	void author_worktree_host::dismiss_plan()
	{
		auto& self = *Implementation;
		if (self.Stopped || self.Projection.Activity == core::worktree_activity::setting_up || !self.Projection.Planning) {
			return;
		}
		++self.PlanGeneration;
		self.Projection.Planning.reset();
		self.publish();
	}

	void author_worktree_host::stop()
	{
		auto& self = *Implementation;
		if (self.Stopped) {
			return;
		}
		// The running command ends as cancelled and is reported; later work
		// gets a fresh token.
		self.Stop.request_stop();
		self.Stop = std::stop_source{ };
	}

	auto author_worktree_host::projection() const noexcept -> const author_worktree_projection&
	{
		return Implementation->Projection;
	}

	void author_worktree_host::shutdown()
	{
		if (!Implementation || Implementation->Stopped) {
			return;
		}
		Implementation->Stop.request_stop();
		Implementation->Stopped = true;
	}

	auto author_worktree_host::is_quiescent() const noexcept -> bool
	{
		return Implementation->Outstanding.load() == 0U;
	}
}
