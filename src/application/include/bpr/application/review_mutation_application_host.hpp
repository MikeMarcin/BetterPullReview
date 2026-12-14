#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_REVIEW_MUTATION_APPLICATION_HOST_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_REVIEW_MUTATION_APPLICATION_HOST_HPP

#include "bpr/application/insights_observer.hpp"
#include "bpr/application/port.hpp"
#include "bpr/application/review_mutation_coordinator.hpp"
#include "bpr/application/workbench_runtime_ports.hpp"
#include "bpr/core/babysitting.hpp"
#include "bpr/core/filtered_comment.hpp"
#include "bpr/core/review_publication_policy.hpp"

#include <chrono>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <string>

namespace bpr::application {

	/// \brief Counts accepted text lines under one exact materialized comparison.
	struct review_mutation_source_material
	{
		core::file_comparison_key    Key;
		std::optional<std::uint32_t> LeftLines;
		std::optional<std::uint32_t> RightLines;
		/// [[BPR-1212]]. The left document is the merge base's version of the
		/// file, so its line numbers are GitHub's `LEFT` lines
		/// (`resolve_github_base_numbering` answered `same` for this key).
		bool BaseNumberedAsGitHub = false;
	};

	/// \brief Host-owned source and changed-file facts for one publication admission.
	/// \details Authority includes the accepted provider snapshot. Material comes from
	/// the diff host, and File from the accepted changed-file catalogue, never Qt.
	/// Placement remains unknown unless complete exact provider evidence exists.
	struct review_mutation_source_observation
	{
		workbench_pull_request_authority Authority;
		workbench_file_observation_entry File;
		review_mutation_target_binding   Target;
		review_mutation_acting_identity  ActingIdentity;
		review_mutation_source_material  Material;
		core::review_placement           Placement = core::review_placement::unknown;
		/// RFC-BPR-0089 M4. For a commit-filtered diff: the facts the core
		/// places a comment on it from (owner decision Q1), from the accepted
		/// commit list and the lines the epoch host read. Absent otherwise.
		std::optional<core::filtered_comment_source> Filtered;
		/// [[BPR-1735]]. For the Whole PR diff, once the merge base is known:
		/// the head, the merge base and, once the epoch host read and compared
		/// the file at both, the merge base to the head, which the core places
		/// a new comment by. Absent on a filtered diff.
		std::optional<core::whole_diff_comment_source> WholeDiff;
		/// The provider's hunks for the exact current-head later file.
		std::optional<core::later_file_comment_source> LaterFile;
		/// [[BPR-1736]]. What the profile has learned about a single comment
		/// outside GitHub's diff on this server and repository, as presented:
		/// supported places such a line natively, unsupported as a file comment
		/// at once, unknown makes one native attempt. Publication checks it
		/// again by the exact key.
		core::off_hunk_creation_capability OffHunkFact = core::off_hunk_creation_capability::unknown;
	};

	/// \brief Reads current bounded source facts on the host's decision lane without effects.
	class review_mutation_source_port
	{
	public:
		virtual ~review_mutation_source_port() = default;
		[[nodiscard]] virtual auto observe_review_source(core::workbench_file_id aFile) const
			-> std::optional<review_mutation_source_observation> = 0;
	};

	/// \brief [[BPR-1745]]. Where GitHub answers a reply bound to its
	/// outdated thread, as the accepted snapshot holds the thread.
	struct review_mutation_thread_reply_binding
	{
		/// The thread's path.
		std::string Path;
		/// The commit the thread was written on: its first comment's
		/// original commit. GitHub writes the reply there, with no line.
		core::git_commit_oid OriginalCommit;

		auto operator<=>(const review_mutation_thread_reply_binding&) const = default;
	};

	/// \brief Exact workbench state bound to one review publication attempt.
	/// \details [[BPR-1745]]. A reply bound to its outdated thread
	/// (`core::thread_bound_reply`) carries `ThreadReply` and is held to the
	/// thread instead of a line: `Selection` and `SelectedDiff` are not read
	/// for it.
	struct review_mutation_publication_request
	{
		core::review_publication_proposal                   Proposal;
		core::semantic_selection                            Selection;
		workbench_selected_diff_publication                 SelectedDiff;
		bool                                                Acknowledged = false;
		std::optional<review_mutation_thread_reply_binding> ThreadReply  = { };

		auto operator<=>(const review_mutation_publication_request&) const
			= default;
	};

	/// \brief Stable identity assigned to one asynchronous mutation request.
	struct review_mutation_request_context
	{
		core::request_id             Request;
		core::application_session_id Session;
		core::request_generation     Generation;

		auto operator<=>(const review_mutation_request_context&) const = default;
	};

	/// \brief One exactly-once terminal selected by the mutation host.
	struct review_mutation_terminal
	{
		review_mutation_request_context                                 Context;
		std::expected<review_mutation_receipt, review_mutation_failure> Result;
		std::expected<
			std::vector<review_comment_projection>,
			review_mutation_failure>
							 Reconciliation{
								 std::unexpected(review_mutation_failure::unavailable)
							 };
		bool                 MutationAttempted = false;
		review_lineage_state Lineage           = review_lineage_state::absent;

		auto operator==(const review_mutation_terminal&) const -> bool = default;
	};

	/// \brief [[BPR-0657]]. Asks the host to resolve or unresolve one thread.
	struct review_thread_resolution_publication_request
	{
		std::string Thread;
		bool        Resolve      = true;
		bool        Acknowledged = false;

		auto operator<=>(const review_thread_resolution_publication_request&) const = default;
	};

	/// \brief [[BPR-0657]]. One thread resolution's terminal.
	struct review_thread_resolution_terminal
	{
		review_mutation_request_context                                          Context;
		review_thread_resolution_publication_request                             Request;
		std::expected<review_thread_resolution_receipt, review_mutation_failure> Result{
			std::unexpected(review_mutation_failure::unavailable)
		};

		auto operator==(const review_thread_resolution_terminal&) const -> bool = default;
	};

	/// \brief [[BPR-1741]]. Asks the host to add or remove the viewer's
	/// reaction on one comment or review, named by its GraphQL node.
	struct review_reaction_publication_request
	{
		std::string            Subject;
		core::reaction_content Content = core::reaction_content::thumbs_up;
		bool                   Add     = true;

		auto operator<=>(const review_reaction_publication_request&) const = default;
	};

	/// \brief [[BPR-1741]]. One reaction change's terminal.
	struct review_reaction_terminal
	{
		review_mutation_request_context                                 Context;
		review_reaction_publication_request                             Request;
		std::expected<review_reaction_receipt, review_mutation_failure> Result{
			std::unexpected(review_mutation_failure::unavailable)
		};

		auto operator==(const review_reaction_terminal&) const -> bool = default;
	};

	/// \brief [[BPR-1774]]. Asks the host to replace the pull request's
	/// description: `Body` in place of `Original`, the body editing began with.
	struct review_description_publication_request
	{
		std::string Original;
		std::string Body;

		auto operator<=>(const review_description_publication_request&) const = default;
	};

	/// \brief [[BPR-1774]]. One description edit's terminal.
	struct review_description_terminal
	{
		review_mutation_request_context                                    Context;
		review_description_publication_request                             Request;
		std::expected<review_description_receipt, review_mutation_failure> Result{
			std::unexpected(review_mutation_failure::unavailable)
		};

		auto operator==(const review_description_terminal&) const -> bool = default;
	};

	/// \brief [[BPR-1775]]. Asks the host to replace one of the viewer's
	/// published comments: the comment's kind and GitHub node, and `Body` in
	/// place of `Original`, the body editing began with.
	struct review_comment_edit_publication_request
	{
		core::comment_edit_kind Kind = core::comment_edit_kind::review_comment;
		std::string             Subject;
		std::string             Original;
		std::string             Body;

		auto operator<=>(const review_comment_edit_publication_request&) const = default;
	};

	/// \brief [[BPR-1775]]. One comment edit's terminal.
	struct review_comment_edit_terminal
	{
		review_mutation_request_context                                     Context;
		review_comment_edit_publication_request                             Request;
		std::expected<review_comment_edit_receipt, review_mutation_failure> Result{
			std::unexpected(review_mutation_failure::unavailable)
		};

		auto operator==(const review_comment_edit_terminal&) const -> bool = default;
	};

	/// \brief [[BPR-1804]]. Asks the host to search reviewers (`Query`) or
	/// to request one review (`User`, the person's GitHub node, and `Login`).
	/// [[BPR-1809]]. Or to withdraw one open request (`Login` alone).
	struct review_reviewer_publication_request
	{
		review_reviewer_operation Operation = review_reviewer_operation::search;
		std::string               Query;
		std::string               User;
		std::string               Login;

		auto operator<=>(const review_reviewer_publication_request&) const = default;
	};

	/// \brief [[BPR-1804]]. One reviewer operation's terminal.
	struct review_reviewer_terminal
	{
		review_mutation_request_context                                 Context;
		review_reviewer_publication_request                             Request;
		std::expected<review_reviewer_receipt, review_mutation_failure> Result{
			std::unexpected(review_mutation_failure::unavailable)
		};

		auto operator==(const review_reviewer_terminal&) const -> bool = default;
	};

	/// \brief [[BPR-1852]]. Asks the host to change the pull request's draft
	/// state: Ready for review, or Convert to draft.
	struct review_draft_state_publication_request
	{
		core::draft_state_change Change = core::draft_state_change::ready_for_review;

		auto operator<=>(const review_draft_state_publication_request&) const = default;
	};

	/// \brief [[BPR-1852]]. One draft-state change's terminal.
	struct review_draft_state_terminal
	{
		review_mutation_request_context                                    Context;
		review_draft_state_publication_request                             Request;
		std::expected<review_draft_state_receipt, review_mutation_failure> Result{
			std::unexpected(review_mutation_failure::unavailable)
		};

		auto operator==(const review_draft_state_terminal&) const -> bool = default;
	};

	/// \brief [[BPR-2329]]. Asks the host to enable auto-merge with a method,
	/// or to disable it.
	struct review_auto_merge_publication_request
	{
		core::auto_merge_change           Change = core::auto_merge_change::enable;
		std::optional<core::merge_method> Method;

		auto operator<=>(const review_auto_merge_publication_request&) const = default;
	};

	/// \brief [[BPR-2329]]. One auto-merge change's terminal.
	struct review_auto_merge_terminal
	{
		review_mutation_request_context                                   Context;
		review_auto_merge_publication_request                             Request;
		std::expected<review_auto_merge_receipt, review_mutation_failure> Result{
			std::unexpected(review_mutation_failure::unavailable)
		};

		auto operator==(const review_auto_merge_terminal&) const -> bool = default;
	};

	class review_mutation_projection_port
	{
	public:
		virtual ~review_mutation_projection_port() = default;

		virtual void publish(const review_mutation_terminal& aTerminal) = 0;
		/// \brief [[BPR-0657]]. A sink that does not present resolutions ignores
		/// them; named apart from `publish` so no sink's overload hides it.
		virtual void publish_resolution(const review_thread_resolution_terminal& aTerminal)
		{
			static_cast<void>(aTerminal);
		}
		/// \brief [[BPR-1741]]. A sink that does not present reactions
		/// ignores them.
		virtual void publish_reaction(const review_reaction_terminal& aTerminal)
		{
			static_cast<void>(aTerminal);
		}
		/// \brief [[BPR-1774]]. A sink that does not edit the description
		/// ignores its terminals.
		virtual void publish_description(const review_description_terminal& aTerminal)
		{
			static_cast<void>(aTerminal);
		}
		/// \brief [[BPR-1775]]. A sink that does not edit comments ignores
		/// their terminals.
		virtual void publish_comment_edit(const review_comment_edit_terminal& aTerminal)
		{
			static_cast<void>(aTerminal);
		}
		/// \brief [[BPR-1804]]. A sink without a reviewer picker ignores its
		/// terminals.
		virtual void publish_reviewers(const review_reviewer_terminal& aTerminal)
		{
			static_cast<void>(aTerminal);
		}
		/// \brief [[BPR-1852]]. A sink that does not change the draft state
		/// ignores its terminals.
		virtual void publish_draft_state(const review_draft_state_terminal& aTerminal)
		{
			static_cast<void>(aTerminal);
		}
		/// \brief [[BPR-2329]]. A sink that does not change auto-merge ignores
		/// its terminals.
		virtual void publish_auto_merge(const review_auto_merge_terminal& aTerminal)
		{
			static_cast<void>(aTerminal);
		}
	};

	/// \brief [[BPR-0657]]. Host-validated scope of one thread resolution:
	/// the session, generation, target and actor a publication is bound to,
	/// and the thread, with no source line to anchor.
	struct review_mutation_thread_scope
	{
		core::application_session_id    ApplicationSession;
		core::request_generation        WorkbenchGeneration;
		review_mutation_target_binding  Target;
		review_mutation_acting_identity ActingIdentity;
		std::string                     Thread;

		auto operator<=>(const review_mutation_thread_scope&) const = default;
	};

	/// \brief Host-validated scope presented to an opaque execution authority.
	struct review_mutation_execution_scope
	{
		core::application_session_id    ApplicationSession;
		core::request_generation        WorkbenchGeneration;
		review_mutation_target_binding  Target;
		review_mutation_acting_identity ActingIdentity;
		core::file_comparison_digest    Comparison;
		core::file_identity             File;
		core::source_line_ref           Anchor;
		std::string                     ResolvedPath;
		core::git_commit_oid            Commit;

		auto operator<=>(const review_mutation_execution_scope&) const = default;
	};

	/// \brief Opaque capability required before a mutation effect can be queued.
	///
	/// \details Production construction is private to the attended bootstrap or
	/// the normal user-publish issuer. Normal grants bind one complete request
	/// to an exact session, generation, target and actor and expire after five
	/// minutes. The host consumes a grant only after validating retained endpoints.
	class review_mutation_execution_authority;
	using review_mutation_execution_grant
		= std::shared_ptr<review_mutation_execution_authority>;

	/// \brief RFC-BPR-0139 ([[BPR-2555]]). The babysitting grant, beside the
	/// one-shot grant: given by turning one act on in Babysitting options…,
	/// bound to that pull request, the account babysitting it and that act.
	/// \details It permits that act through the babysitting host and nothing
	/// else: presented to this host for any operation, it is refused before
	/// any effect. Revoking it ends it for every holder.
	using babysitting_grant = review_mutation_execution_grant;
	[[nodiscard]] auto issue_babysitting_grant(const core::pull_request_ref& aRef, core::babysat_act_kind aAct) -> babysitting_grant;
	[[nodiscard]] auto babysitting_grant_permits(const babysitting_grant& aGrant, const core::pull_request_ref& aRef, core::babysat_act_kind aAct) noexcept -> bool;
	void               revoke_babysitting_grant(const babysitting_grant& aGrant) noexcept;
	/// \brief RFC-BPR-0144 ([[BPR-2567]]). The one-shot grant of a press of
	/// Rerun, Merge the base in or Ask again: one write of that act on that
	/// pull request, consumed by the send, ended by five minutes or a revoke.
	/// \details Like the babysitting grant it binds to no review-mutation
	/// scope, so this host refuses every operation presented under it.
	[[nodiscard]] auto issue_babysitting_press_grant(const core::pull_request_ref& aRef, core::babysat_act_kind aAct) -> babysitting_grant;
	/// \brief Whether the press grant permits that write now, consuming it:
	/// true once at most.
	[[nodiscard]] auto consume_babysitting_press_grant(const babysitting_grant& aGrant, const core::pull_request_ref& aRef, core::babysat_act_kind aAct) noexcept -> bool;

#if defined(BPR_APPLICATION_TESTING) || defined(BPR_BUILD_TESTING)
	/// \brief Mints the bounded execution authority used only by fixture builds.
	[[nodiscard]] auto make_review_mutation_testing_grant(
		core::application_session_id                       aSession,
		core::request_generation                           aGeneration,
		review_mutation_target_binding                     aTarget,
		review_mutation_acting_identity                    aActingIdentity,
		std::optional<review_mutation_publication_request> aRequest = std::nullopt)
		-> review_mutation_execution_grant;

	/// \brief Mints the production-shaped one-shot carrier for host unit tests.
	[[nodiscard]] auto make_review_mutation_one_shot_testing_grant(
		review_mutation_target_binding        aTarget,
		std::chrono::steady_clock::time_point aExpiresAt)
		-> review_mutation_execution_grant;
#endif

	struct review_mutation_application_host_statistics
	{
		std::uint64_t Attempts                = 0U;
		std::uint64_t EffectsQueued           = 0U;
		std::uint64_t Completions             = 0U;
		std::uint64_t TerminalsPublished      = 0U;
		std::uint64_t RefusedBeforeEffect     = 0U;
		std::uint64_t Superseded              = 0U;
		std::uint64_t StaleTerminalsRejected  = 0U;
		std::uint64_t ShutdownRequestsStopped = 0U;
		/// [[BPR-0657]].
		std::uint64_t ThreadResolutions = 0U;
		/// [[BPR-1741]]. Reaction changes GitHub answered as asked.
		std::uint64_t Reactions = 0U;
		/// [[BPR-1774]]. Description edits GitHub answered, conflicts included.
		std::uint64_t DescriptionEdits = 0U;
		/// [[BPR-1775]]. Comment edits GitHub answered, conflicts included.
		std::uint64_t CommentEdits = 0U;
		/// [[BPR-1804]]. Reviewer searches and requests GitHub answered.
		std::uint64_t ReviewerSearches = 0U;
		std::uint64_t ReviewerRequests = 0U;
		/// [[BPR-1809]]. Removals GitHub answered.
		std::uint64_t ReviewerRemovals = 0U;
		/// [[BPR-1852]]. Draft-state changes GitHub answered.
		std::uint64_t DraftStateChanges = 0U;
		/// [[BPR-2329]]. Auto-merge changes GitHub answered.
		std::uint64_t AutoMergeChanges = 0U;

		auto operator<=>(const review_mutation_application_host_statistics&) const
			= default;
	};

	/// \brief Serializes authorized review mutation effects and their terminals.
	class review_mutation_application_host final
	{
	public:
		/// \brief Builds the production path with complete live authority binding.
		review_mutation_application_host(
			std::unique_ptr<review_mutation_port> aProvider,
			review_mutation_target_binding        aTarget,
			review_mutation_acting_identity       aActingIdentity,
			core::application_session_id          aSession,
			core::request_generation              aWorkbenchGeneration,
			review_mutation_execution_grant       aExecutionGrant,
			effect_executor&                      aEffects,
			decision_executor&                    aDecisionLane,
			review_mutation_projection_port&      aProjection,
			review_mutation_source_port* aSources = nullptr, insights_review_capture aInsights = { });

#if defined(BPR_APPLICATION_TESTING) || defined(BPR_BUILD_TESTING)
		/// \brief Builds the fixture-only path around a hermetic mutation provider.
		review_mutation_application_host(
			review_mutation_port&            aFixtureProvider,
			review_mutation_target_binding   aTarget,
			review_mutation_acting_identity  aActingIdentity,
			core::application_session_id     aSession,
			core::request_generation         aWorkbenchGeneration,
			review_mutation_execution_grant  aExecutionGrant,
			effect_executor&                 aEffects,
			decision_executor&               aDecisionLane,
			review_mutation_projection_port& aProjection,
			review_mutation_source_port* aSources = nullptr, insights_review_capture aInsights = { });
#endif

		~review_mutation_application_host();

		review_mutation_application_host(
			const review_mutation_application_host&) = delete;
		auto operator=(const review_mutation_application_host&)
			-> review_mutation_application_host& = delete;

		[[nodiscard]] auto publish(review_mutation_publication_request aRequest,
								   review_mutation_execution_grant     aRequestGrant = { })
			-> review_mutation_request_context;
		/// \brief [[BPR-0657]]. Resolves or unresolves one thread under a grant
		/// bound to the accepted target and actor; refused before any effect
		/// when the provider lacks the capability or the grant does not permit
		/// the exact request.
		[[nodiscard]] auto resolve(
			review_thread_resolution_publication_request aRequest,
			review_mutation_execution_grant              aRequestGrant = { })
			-> review_mutation_request_context;
		/// \brief [[BPR-1741]]. Adds or removes the viewer's reaction
		/// under a grant bound to the accepted target and actor, as a
		/// resolution does; refused before any effect when the provider does
		/// not react or the grant does not permit the exact request.
		[[nodiscard]] auto react(
			review_reaction_publication_request aRequest,
			review_mutation_execution_grant     aRequestGrant = { })
			-> review_mutation_request_context;
		/// \brief [[BPR-1774]]. Replaces the pull request's description under
		/// a grant bound to the accepted target and actor, as a resolution
		/// does; refused before any effect when the provider does not edit
		/// descriptions or the grant does not permit the exact request.
		[[nodiscard]] auto edit_description(
			review_description_publication_request aRequest,
			review_mutation_execution_grant        aRequestGrant = { })
			-> review_mutation_request_context;
		/// \brief [[BPR-1775]]. Replaces one of the viewer's published comments
		/// under a grant bound to the accepted target and actor and to that
		/// comment; refused before any effect when the provider does not edit
		/// comments or the grant does not permit the exact request.
		[[nodiscard]] auto edit_comment(
			review_comment_edit_publication_request aRequest,
			review_mutation_execution_grant         aRequestGrant = { })
			-> review_mutation_request_context;
		/// \brief [[BPR-1804]]. Searches reviewers, a read that needs no
		/// grant and in which the latest search wins (an earlier one queued or
		/// in flight is stopped), or requests one review under a one-shot grant
		/// bound to the accepted target, actor and that person. Refused before
		/// any effect when the provider does not request reviewers.
		[[nodiscard]] auto reviewers(
			review_reviewer_publication_request aRequest,
			review_mutation_execution_grant     aRequestGrant = { })
			-> review_mutation_request_context;
		/// \brief [[BPR-1852]]. Changes the pull request's draft state under a
		/// one-shot grant bound to the accepted target, actor and that change,
		/// as a description edit is; refused before any effect when the
		/// provider does not change draft states.
		[[nodiscard]] auto change_draft_state(
			review_draft_state_publication_request aRequest,
			review_mutation_execution_grant        aRequestGrant = { })
			-> review_mutation_request_context;
		/// \brief [[BPR-2329]]. Enables or disables auto-merge under a one-shot
		/// grant bound to the accepted target, actor and that change; refused
		/// before any effect when the provider does not change auto-merge.
		[[nodiscard]] auto change_auto_merge(
			review_auto_merge_publication_request aRequest,
			review_mutation_execution_grant       aRequestGrant = { })
			-> review_mutation_request_context;
		/// \brief [[BPR-1345]]. Where a new comment on this selection would go,

		/// decided exactly as Publish decides it and without publishing: the
		/// file's path and the head it is written on, with the anchor.
		/// \details Start a review keeps the answer as the draft's pending
		/// mark, so a review comment is admitted on the same terms as one
		/// published on its own: the current head, the selected file, the
		/// source's lines, and on a base line the evidence that its numbering
		/// is GitHub's. No effect is queued.
		[[nodiscard]] auto comment_destination(const review_mutation_publication_request& aRequest) const
			-> std::expected<review_mutation_anchor_binding, review_mutation_failure>;
		void cancel(review_mutation_request_context aContext) noexcept;
		/// Queues a read-only repair pass on the serialized mutation effect lane.
		void repair_pending_publications();
		/// \brief [[BPR-1800]]. Stop admission and retire source-bound work,
		/// but drain admitted conversation changes to their original terminals.
		/// Composition uses this only after core accepts an unchanged scope.
		/// A subsequent shutdown cancels the drain and withholds late terminals.
		void retire_conversation_changes() noexcept;
		void shutdown() noexcept;

		[[nodiscard]] auto designated() const noexcept
			-> const core::review_mutation_target&;
		[[nodiscard]] auto capabilities() const noexcept
			-> review_provider_capabilities;
		[[nodiscard]] auto is_quiescent() const noexcept -> bool;
		[[nodiscard]] auto outstanding_requests() const noexcept -> std::size_t;
		[[nodiscard]] auto statistics() const noexcept
			-> review_mutation_application_host_statistics;

	private:
		struct implementation;
		std::shared_ptr<implementation> Implementation;
	};
} // namespace bpr::application

#endif // BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_REVIEW_MUTATION_APPLICATION_HOST_HPP
