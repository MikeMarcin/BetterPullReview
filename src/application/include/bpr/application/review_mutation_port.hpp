#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_REVIEW_MUTATION_PORT_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_REVIEW_MUTATION_PORT_HPP

#include "bpr/application/github_host_authority.hpp"
#include "bpr/application/private_review_store.hpp"
#include "bpr/application/review_synchronization.hpp"
#include "bpr/application/workbench_runtime_ports.hpp"
#include "bpr/core/auto_merge.hpp"
#include "bpr/core/comment_edit.hpp"
#include "bpr/core/conversation_reactions.hpp"
#include "bpr/core/draft_state.hpp"
#include "bpr/core/github_model.hpp"

#include "bpr/core/review_publication_policy.hpp"
#include "bpr/core/review_round_trip.hpp"
#include "bpr/core/reviewer_request.hpp"

#include <atomic>
#include <cstdint>
#include <expected>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

namespace bpr::application {
	/// \brief Names why a mutation could not be performed.
	enum class review_mutation_failure : std::uint8_t {
		unavailable,
		refused_by_server,
		undesignated_target,
		target_moved,
		stale_head,
		unsupported,
		cancelled,
		/// A valid response could not expose the selected target to this account.
		target_unavailable,
		/// The server response could not be decoded under the operation contract.
		malformed_response,
		incompatible_body,
		credential_unavailable,
		/// The credential tool failed before any publication request.
		credential_tool_failed,
		/// [[BPR-1735]]. GitHub refused the comment with a fully received
		/// answer saying its line cannot be placed (outside the diff). The
		/// journal recorded it rejected: it was not published.
		unplaceable_line,
		/// [[BPR-1735]]. GitHub refused the comment with another fully
		/// received 4xx answer. The journal recorded it rejected: it was not
		/// published.
		refused_not_published,
		/// [[BPR-1735]]. A comment an earlier version left unconfirmed was
		/// settled: GitHub's complete comment list holds no comment of it
		/// ten minutes after the upgrade kept it. The journal recorded it
		/// rejected: it was not published.
		settled_not_published,
		/// [[BPR-1736]]. GitHub refused a line comment the core placed outside
		/// the diff with a fully received answer naming its line, in a shape no
		/// recorded classifier matched. The journal recorded it rejected, and
		/// the learned fact is now unsupported, so publishing it again posts a
		/// file comment that links to the line.
		off_hunk_refused,
		/// [[BPR-1741]]. A reaction or a resolution whose outcome was
		/// ambiguous, and whose state GitHub, asked once more, does not show
		/// as the one asked for. The write is not repeated.
		not_confirmed,
	};

	/// \brief [[BPR-1735]]. Whether the failure is the journal's record of a

	/// rejection, which says no comment of the publication exists.
	[[nodiscard]] constexpr auto journal_rejection(const review_mutation_failure aFailure) noexcept -> bool
	{
		return aFailure == review_mutation_failure::unplaceable_line || aFailure == review_mutation_failure::refused_not_published
			|| aFailure == review_mutation_failure::settled_not_published || aFailure == review_mutation_failure::off_hunk_refused;
	}

	/// \brief Returns the stable name for the supplied value.
	[[nodiscard]] auto name(review_mutation_failure aFailure) noexcept
		-> std::string_view;

	/// \brief Reports what a provider can do natively.
	///
	/// \details A provider that cannot resolve threads or record viewed state
	/// must say so, so the degradation is reported rather than silently
	/// skipped. Silently skipping would leave a reviewer believing they had
	/// resolved something.
	struct review_provider_capabilities
	{
		bool ResolvesThreads    = true;
		bool RecordsViewedState = true;
		/// [[BPR-1741]]. Adds and removes reactions on comments.
		bool Reacts = false;
		/// [[BPR-1774]]. Updates the pull request's description (its body).
		bool EditsDescription = false;
		/// [[BPR-1775]]. Updates the viewer's published comments: review-thread
		/// comments, pull request comments and review bodies.
		bool EditsComments = false;
		/// [[BPR-1804]]. Searches the people who may review and requests a
		/// review from one of them.
		bool RequestsReviewers = false;
		/// [[BPR-1852]]. Marks the pull request ready for review and converts
		/// it back to a draft.
		bool ChangesDraftState = false;
		/// [[BPR-2329]]. Enables and disables auto-merge.
		bool ChangesAutoMerge = false;

		auto operator<=>(const review_provider_capabilities&) const = default;
	};

	/// \brief Binds one mutation to the complete accepted pull-request identity.
	///
	/// \details Provider database and node identities remain opaque application
	/// values. They accompany the core target so a GitHub adapter can reject a
	/// renamed, replaced, closed, or otherwise mismatched pull request without
	/// exposing provider response records inward.
	struct review_mutation_target_binding
	{
		core::review_mutation_target Semantic;
		github_canonical_hostname    Hostname;
		github_server_contract       ServerContract = github_server_contract::github_com_2022_11_28;
		core::repository_locator     Repository;
		core::pull_request_number    Number;
		std::uint64_t                RepositoryDatabaseId = 0U;
		std::string                  RepositoryNodeId;
		std::uint64_t                PullRequestDatabaseId = 0U;
		std::string                  PullRequestNodeId;
		std::uint64_t                BaseRepositoryDatabaseId = 0U;
		core::git_commit_oid         BaseOid;
		std::string                  BaseRef;
		std::string                  HeadRef;
		bool                         Open = false;
		/// [[BPR-1560]]. The commit a LEFT line is numbered in: the merge base
		/// GitHub's Files changed compares from. `BaseOid` stays the base
		/// GitHub records for the pull request, which the publication checks
		/// it against. Unset in a binding written before the two could differ,
		/// where `BaseOid` is both.
		core::git_commit_oid ComparisonBaseOid;

		auto operator<=>(const review_mutation_target_binding&) const = default;
	};

	/// \brief [[BPR-1560]]. The `ComparisonBaseOid` a binding keeps: none when
	/// the comparison base is the recorded base, so one binding has one
	/// spelling and survives a journal round trip unchanged.
	[[nodiscard]] inline auto distinct_comparison_base(const core::git_commit_oid& aRecordedBase, const core::git_commit_oid& aComparisonBase) noexcept
		-> core::git_commit_oid
	{
		return aComparisonBase == aRecordedBase ? core::git_commit_oid{ } : aComparisonBase;
	}

	/// \brief [[BPR-1560]]. The commit a LEFT line of this target is numbered in.
	[[nodiscard]] inline auto comparison_base(const review_mutation_target_binding& aTarget) noexcept
		-> const core::git_commit_oid&
	{
		return aTarget.ComparisonBaseOid.valid() ? aTarget.ComparisonBaseOid : aTarget.BaseOid;
	}

	/// \brief Opaque lease for one accepted review-mutation authority.
	///
	/// \details The application host may retain and expose this capability, but
	/// only the GitHub adapter can identify and unwrap its concrete transport.
	/// It contains no credential bytes and exposes no provider or Qt network
	/// type across the application boundary. Every retained shared pointer sees
	/// the same monotonic revocation state. Revocation is an admission check, not
	/// asynchronous transport cancellation.
	class review_mutation_transport_lease
	{
	public:
		review_mutation_transport_lease()          = default;
		virtual ~review_mutation_transport_lease() = default;

		review_mutation_transport_lease(const review_mutation_transport_lease&) = delete;
		auto operator=(const review_mutation_transport_lease&)
			-> review_mutation_transport_lease&                            = delete;
		review_mutation_transport_lease(review_mutation_transport_lease&&) = delete;
		auto operator=(review_mutation_transport_lease&&)
			-> review_mutation_transport_lease& = delete;

		/// \brief Reports whether this exact accepted-snapshot authority remains live.
		[[nodiscard]] auto active() const noexcept -> bool
		{
			return Active.load(std::memory_order_acquire);
		}

		/// \brief Permanently refuses future mutation use through every retained copy.
		///
		/// \details This denial-only operation neither stops nor waits for an
		/// already-running effect. The later asynchronous host owns cancellation.
		void revoke() noexcept
		{
			Active.store(false, std::memory_order_release);
		}

	private:
		std::atomic_bool Active = true;
	};

	using review_mutation_transport = std::shared_ptr<review_mutation_transport_lease>;

	/// \brief Mints one opaque mutation lease for the host's accepted snapshot.
	class review_mutation_transport_factory_port
	{
	public:
		review_mutation_transport_factory_port()          = default;
		virtual ~review_mutation_transport_factory_port() = default;

		review_mutation_transport_factory_port(
			const review_mutation_transport_factory_port&) = delete;
		auto operator=(const review_mutation_transport_factory_port&)
			-> review_mutation_transport_factory_port& = delete;
		review_mutation_transport_factory_port(
			review_mutation_transport_factory_port&&) = delete;
		auto operator=(review_mutation_transport_factory_port&&)
			-> review_mutation_transport_factory_port& = delete;

		[[nodiscard]] virtual auto acquire_review_mutation_transport() noexcept
			-> review_mutation_transport = 0;
	};

	/// \brief Binds the authenticated application account to GitHub identity.
	struct review_mutation_acting_identity
	{
		core::github_account_id Account;
		std::uint64_t           DatabaseId = 0U;
		std::string             NodeId;
		std::string             Login;

		auto operator<=>(const review_mutation_acting_identity&) const = default;
	};

	/// \brief Resolves a semantic source line to GitHub review-comment fields.
	///
	/// \details `Semantic` must equal the proposal anchor. `Commit` is the
	/// exact commit whose `Path` and `Side` were accepted by the host. `Semantic.Line`
	/// remains the core's zero-based line index; provider contracts translate it
	/// to their wire representation.
	struct review_mutation_anchor_binding
	{
		core::source_line_ref Semantic;
		std::string           Path;
		core::git_commit_oid  Commit;
		/// RFC-BPR-0089 M4. The zero-based line GitHub is told, on
		/// `Semantic.Side`, for a line of a commit-filtered diff the host placed
		/// (`core::place_filtered_comment`): the head's line, or, on the right,
		/// the line of `Commit`, an earlier commit of the accepted first-parent
		/// chain. Absent for every other comment, whose GitHub line is
		/// `Semantic.Line` at the head.
		std::optional<std::uint32_t> RemoteLine;

		auto operator<=>(const review_mutation_anchor_binding&) const = default;
	};

	/// \brief RFC-BPR-0089 M4. The zero-based line GitHub is told.
	[[nodiscard]] constexpr auto remote_line(const review_mutation_anchor_binding& aAnchor) noexcept -> std::uint32_t
	{
		return aAnchor.RemoteLine.value_or(aAnchor.Semantic.Line);
	}

	/// \brief [[BPR-1745]]. Whether the anchor binds a reply to its
	/// outdated thread rather than to a line (`core::thread_bound_anchor`).
	/// \details Its `Path` and `Commit` are the thread's path and the commit
	/// it was written on, where GitHub answers the reply, with no line. Only a
	/// reply may carry it; every compiler of a new comment refuses it.
	[[nodiscard]] constexpr auto thread_bound_binding(const review_mutation_anchor_binding& aAnchor) noexcept -> bool
	{
		return core::thread_bound_anchor(aAnchor.Semantic) && !aAnchor.RemoteLine.has_value();
	}

	/// \brief RFC-BPR-0089 M4. Whether a comment may be written on the
	/// anchor's commit: the head, or an earlier commit only for a right-side
	/// line the host placed from a commit-filtered diff. The host admits that
	/// placement only for a commit of the accepted pull request's first-parent
	/// chain, before anything is written. [[BPR-1745]]. Or the commit an
	/// outdated thread was written on, for a reply bound to that thread.
	[[nodiscard]] inline auto admitted_anchor_commit(const review_mutation_anchor_binding& aAnchor, const core::git_commit_oid& aHead) noexcept
		-> bool
	{
		return aAnchor.Commit == aHead || (aAnchor.RemoteLine.has_value() && aAnchor.Semantic.Side == core::diff_side::right) || thread_bound_binding(aAnchor);
	}

	/// \brief Carries the provider-free authority required by a live request.
	struct review_mutation_live_binding
	{
		review_mutation_target_binding  Target;
		review_mutation_acting_identity ActingIdentity;
		review_mutation_anchor_binding  Anchor;

		auto operator<=>(const review_mutation_live_binding&) const = default;
	};

	/// \brief Checks the complete target binding contract, an open pull
	/// request included: what a comment, a reply, a review, a reaction, an
	/// edit or a reviewer request is written under.
	[[nodiscard]] auto valid(
		const review_mutation_target_binding& aBinding) noexcept -> bool;
	/// \brief [[BPR-1826]]. Checks the binding's identity alone, whatever the
	/// pull request's state: the connection a closed or merged pull request
	/// is composed with.
	[[nodiscard]] auto valid_identity(
		const review_mutation_target_binding& aBinding) noexcept -> bool;
	/// \brief [[BPR-1826]]. Whether the binding takes this change: its
	/// identity is valid and the core permits the change in the pull
	/// request's state (`core::pull_request_change_permitted`).
	[[nodiscard]] auto valid_for(
		const review_mutation_target_binding& aBinding, core::pull_request_change aChange) noexcept -> bool;
	/// \brief [[BPR-1826]]. What a provider's capabilities become for this
	/// binding: on a closed or merged pull request only a thread's resolution
	/// remains.
	[[nodiscard]] auto capabilities_for(
		const review_mutation_target_binding& aBinding, review_provider_capabilities aCapabilities) noexcept -> review_provider_capabilities;
	/// \brief Checks the complete acting-identity binding contract.
	[[nodiscard]] auto valid(
		const review_mutation_acting_identity& aIdentity) noexcept -> bool;
	/// \brief Checks the source-line binding contract.
	[[nodiscard]] auto valid(
		const review_mutation_anchor_binding& aAnchor) noexcept -> bool;
	/// \brief Checks the complete live binding contract.
	[[nodiscard]] auto valid(
		const review_mutation_live_binding& aBinding) noexcept -> bool;

	/// \brief Exact retained material accepted by the host before publication.
	///
	/// \details [[BPR-1706]]. For a commit-filtered diff's line the core placed
	/// as a file comment (`Placement` `unresolvable_line`), the permalink names
	/// the line at the diff's own commit on the anchor's side: `Endpoint` (the
	/// right document) for a right-side line, `LeftEndpoint` for a left-side
	/// one. `LineCount` is that side's.
	struct review_mutation_source_binding
	{
		std::optional<workbench_selected_diff_endpoint> Endpoint;
		core::file_comparison_key                       Comparison;
		std::uint32_t                                   LineCount = 0U;
		core::review_placement                          Placement = core::review_placement::unknown;
		std::optional<workbench_selected_diff_endpoint> LeftEndpoint;
		/// [[BPR-1736]]. The core placed this line outside every hunk of
		/// GitHub's own diff (BPR-1735's rule) and bound it `off_hunk` for a
		/// native attempt: GitHub's answer teaches the learned off-hunk fact,
		/// its refusal in GitHub.com's measured shape is classified (decision
		/// D4), and a learned refusal publishes it as a file comment.
		bool CorePlacedOffHunk                                        = false;
		auto operator<=>(const review_mutation_source_binding&) const = default;
	};

	enum class review_remote_comment_subject : std::uint8_t { line,
															  file };

	/// \brief Carries one publication to the provider.
	///
	/// \details `IdempotencyKey` is what makes a retry safe. A request whose
	/// answer was lost is indistinguishable from one that never arrived, so the
	/// only way to retry without risking a second comment is for the provider
	/// to recognise the repeat.
	struct review_mutation_request
	{
		core::review_publication_proposal             Proposal;
		core::review_mutation_target                  Target;
		core::github_account_id                       ActingIdentity;
		std::string                                   IdempotencyKey;
		std::optional<review_mutation_live_binding>   LiveBinding;
		std::optional<review_mutation_source_binding> Source;
		core::review_publication_representation       Representation = core::review_publication_representation::native_line;

		auto operator<=>(const review_mutation_request&) const = default;
	};

	/// \brief Reports what the provider did.
	struct review_mutation_receipt
	{
		std::string                             ServerCommentId;
		bool                                    Duplicate      = false;
		core::review_publication_representation Representation = core::review_publication_representation::native_line;

		auto operator<=>(const review_mutation_receipt&) const = default;
	};

	enum class review_lineage_state : std::uint8_t { absent,
													 pending,
													 recorded };
	/// \brief Local correlation only. A refusal never grants or retries a remote write.
	class review_publication_lineage_port
	{
	public:
		virtual ~review_publication_lineage_port() = default;
		/// Called before recovery-journal admission/transmission on the serialized effect lane.
		[[nodiscard]] virtual auto prepare(const review_mutation_request&, std::string_view aLogical, std::string_view aWireBody) -> bool = 0;
		/// Called only after receipt plus exact actor/body/target reconciliation.
		[[nodiscard]] virtual auto complete(const review_mutation_request&, std::string_view aLogical, std::string_view aWireBody, const review_mutation_receipt&) -> bool = 0;
		/// Pending rows are read on the serialized mutation lane. No row grants a write.
		[[nodiscard]] virtual auto pending(const core::review_mutation_target&, core::github_account_id) -> std::vector<private_publication_record> { return { }; }
		/// Records only a separately observed exact server comment.
		[[nodiscard]] virtual auto complete_observed(const private_publication_record&, std::string_view, const review_mutation_receipt&) -> bool { return false; }
	};
	/// \brief Carries both the write outcome and its authoritative server refresh.
	struct review_mutation_submission
	{
		std::expected<review_mutation_receipt, review_mutation_failure> Result{
			std::unexpected(review_mutation_failure::unavailable)
		};
		std::expected<
			std::vector<review_comment_projection>,
			review_mutation_failure>
							 Reconciliation{
								 std::unexpected(review_mutation_failure::unavailable)
							 };
		bool                 MutationAttempted = false;
		review_lineage_state Lineage           = review_lineage_state::absent;

		auto operator==(const review_mutation_submission&) const -> bool = default;
	};

	/// \brief The GitHub mutation surface, as the host sees it.
	/// \brief Asks the provider to resolve or unresolve one review thread.
	///
	/// \details [[BPR-0657]]. `Thread` is the provider's opaque thread
	/// identity as the read side reported it. Bound to the accepted target
	/// and the acting identity like a publication, so a provider serving
	/// another pull request or another account refuses it.
	struct review_thread_resolution_request
	{
		core::review_mutation_target                Target;
		core::github_account_id                     ActingIdentity;
		std::string                                 Thread;
		bool                                        Resolve = true;
		std::optional<review_mutation_live_binding> LiveBinding;

		auto operator<=>(const review_thread_resolution_request&) const = default;
	};

	/// \brief The provider's answer: the thread and the state it now has.
	struct review_thread_resolution_receipt
	{
		std::string Thread;
		bool        Resolved = false;

		auto operator<=>(const review_thread_resolution_receipt&) const = default;
	};

	/// \brief [[BPR-1741]]. Asks the provider to add or remove the
	/// viewer's reaction on one comment or review.
	///
	/// \details `Subject` is the comment's or review's GraphQL node as the
	/// read reported it. Bound to the accepted target and the acting identity
	/// like a resolution, so a provider serving another pull request or
	/// another account refuses it.
	struct review_reaction_request
	{
		core::review_mutation_target                Target;
		core::github_account_id                     ActingIdentity;
		std::string                                 Subject;
		core::reaction_content                      Content = core::reaction_content::thumbs_up;
		bool                                        Add     = true;
		std::optional<review_mutation_live_binding> LiveBinding;

		auto operator<=>(const review_reaction_request&) const = default;
	};

	/// \brief The provider's answer: the subject's reactions as GitHub now
	/// gives them, and how that was learned.
	struct review_reaction_receipt
	{
		std::string            Subject;
		core::reaction_content Content = core::reaction_content::thumbs_up;
		/// Whether the viewer now has the reaction.
		bool                   Reacted = false;
		core::reaction_summary Reactions;
		/// A write was sent; false when GitHub already showed the state asked.
		bool Written = false;
		/// The write's own answer was lost or unreadable, and GitHub's state
		/// read back afterwards is the one asked.
		bool ConfirmedByReadBack = false;

		auto operator<=>(const review_reaction_receipt&) const = default;
	};

	/// \brief [[BPR-1774]]. Asks the provider to replace the pull request's
	/// description (its body) with `Body`.
	///
	/// \details `Original` is the body editing began with, byte for byte: the
	/// provider writes only while GitHub still has it, so a body changed on
	/// GitHub since is never overwritten silently. Bound to the accepted
	/// target and the acting identity like a resolution, so a provider serving
	/// another pull request or another account refuses it.
	struct review_description_request
	{
		core::review_mutation_target                Target;
		core::github_account_id                     ActingIdentity;
		std::string                                 Original;
		std::string                                 Body;
		std::optional<review_mutation_live_binding> LiveBinding;

		auto operator<=>(const review_description_request&) const = default;
	};

	/// \brief The provider's answer: the description as GitHub now has it,
	/// and how that was learned.
	struct review_description_receipt
	{
		/// The body GitHub has now: the write's answer, the read back, or, on a
		/// conflict, the newer body editing can go on from.
		std::string Body;
		/// GitHub's `updatedAt` for the pull request, as it gave it.
		std::string UpdatedAt;
		/// A write was sent; false when GitHub already had the text, and on a
		/// conflict.
		bool Written = false;
		/// The write's own answer was lost or unreadable, and the body read
		/// back afterwards is the one asked.
		bool ConfirmedByReadBack = false;
		/// GitHub's body is no longer `Original`: nothing was sent, and `Body`
		/// is GitHub's.
		bool Conflict = false;

		auto operator<=>(const review_description_receipt&) const = default;
	};

	/// \brief [[BPR-1775]]. Asks the provider to replace one of the viewer's
	/// published comments with `Body`.
	///
	/// \details `Subject` is the comment's GitHub node and `Kind` says which
	/// update it takes. `Original` is the body editing began with, byte for
	/// byte: the provider writes only while GitHub still has it. Bound to the
	/// accepted target and the acting identity like a description edit, and
	/// the comment must belong to the designated pull request.
	struct review_comment_edit_request
	{
		core::review_mutation_target                Target;
		core::github_account_id                     ActingIdentity;
		core::comment_edit_kind                     Kind = core::comment_edit_kind::review_comment;
		std::string                                 Subject;
		std::string                                 Original;
		std::string                                 Body;
		std::optional<review_mutation_live_binding> LiveBinding;

		auto operator<=>(const review_comment_edit_request&) const = default;
	};

	/// \brief [[BPR-1775]]. The provider's answer, shaped as a description's:
	/// the comment's body as GitHub now has it, and how that was learned.
	using review_comment_edit_receipt = review_description_receipt;

	/// \brief [[BPR-1804]]. What a reviewer operation asks.
	enum class review_reviewer_operation : std::uint8_t {
		/// Read the people who may be asked that match `Query`, with GitHub's
		/// suggestions and the pull request's open requests and reviews.
		search,
		/// Request a review from `User` (`Login`), once.
		request,
		/// [[BPR-1809]]. Withdraw the open review request of `Login`, once.
		remove,
	};

	/// \brief [[BPR-1804]]. Asks the provider about reviewers of the
	/// designated pull request. Bound to the accepted target and the acting
	/// identity like a description edit, so a provider serving another pull
	/// request or another account refuses it.
	struct review_reviewer_request
	{
		core::review_mutation_target Target;
		core::github_account_id      ActingIdentity;
		review_reviewer_operation    Operation = review_reviewer_operation::search;
		/// The normalized query of a search (`core::normalize_reviewer_query`).
		std::string Query;
		/// The person a request names: GitHub's node identity and the login.
		/// A removal names the login alone; REST withdraws by login.
		std::string                                 User;
		std::string                                 Login;
		std::optional<review_mutation_live_binding> LiveBinding;

		auto operator<=>(const review_reviewer_request&) const = default;
	};

	/// \brief [[BPR-1804]]. The provider's answer: what GitHub listed, and
	/// for a request whether a write was sent and how its outcome was learned.
	struct review_reviewer_receipt
	{
		/// A search's answer; for a request, `Requested` is GitHub's list
		/// after it (the write's answer, the read back, or the read before
		/// when nothing was sent).
		core::reviewer_search_answer Answer;
		bool                         Written             = false;
		bool                         ConfirmedByReadBack = false;

		auto operator<=>(const review_reviewer_receipt&) const = default;
	};

	/// \brief [[BPR-1852]]. Asks the provider to change the pull request's
	/// draft state: Ready for review, or Convert to draft.
	///
	/// \details Bound to the accepted target and the acting identity like a
	/// description edit, so a provider serving another pull request or
	/// another account refuses it.
	struct review_draft_state_request
	{
		core::review_mutation_target                Target;
		core::github_account_id                     ActingIdentity;
		core::draft_state_change                    Change = core::draft_state_change::ready_for_review;
		std::optional<review_mutation_live_binding> LiveBinding;

		auto operator<=>(const review_draft_state_request&) const = default;
	};

	/// \brief [[BPR-1852]]. The provider's answer: the draft state GitHub has
	/// now, and how that was learned.
	struct review_draft_state_receipt
	{
		/// GitHub's `isDraft` now: the write's answer, the read back, or the
		/// read before when nothing was sent.
		bool Draft = false;
		/// A write was sent; false when GitHub already had the state asked.
		bool Written = false;
		/// The write's own answer was lost or unreadable, and the state read
		/// back afterwards is the one asked.
		bool ConfirmedByReadBack = false;

		auto operator<=>(const review_draft_state_receipt&) const = default;
	};

	/// \brief [[BPR-2329]]. Asks the provider to enable auto-merge with a
	/// method, or to disable it; bound as a draft-state change is.
	struct review_auto_merge_request
	{
		core::review_mutation_target                Target;
		core::github_account_id                     ActingIdentity;
		core::auto_merge_change                     Change = core::auto_merge_change::enable;
		std::optional<core::merge_method>           Method;
		std::optional<review_mutation_live_binding> LiveBinding;

		auto operator<=>(const review_auto_merge_request&) const = default;
	};

	/// \brief [[BPR-2329]]. The provider's answer: whether auto-merge is on
	/// now, and how that was learned.
	struct review_auto_merge_receipt
	{
		bool                              Enabled = false;
		std::optional<core::merge_method> Method;
		/// A write was sent; false when GitHub already had the state asked.
		bool Written = false;
		/// The write's own answer was lost, and the state read back is the one asked.
		bool ConfirmedByReadBack = false;

		auto operator<=>(const review_auto_merge_receipt&) const = default;
	};

	class review_mutation_port
	{
	public:
		review_mutation_port()                                               = default;
		review_mutation_port(const review_mutation_port&)                    = delete;
		auto operator=(const review_mutation_port&) -> review_mutation_port& = delete;
		review_mutation_port(review_mutation_port&&)                         = delete;
		auto operator=(review_mutation_port&&) -> review_mutation_port&      = delete;
		virtual ~review_mutation_port()                                      = default;

		/// \brief Reads the target as the server currently reports it.
		[[nodiscard]] virtual auto observe_target()
			-> std::expected<core::review_mutation_target, review_mutation_failure>
			= 0;

		/// \brief Reads the target while honouring one caller-owned stop token.
		///
		/// \details The compatibility default keeps bounded fixture providers
		/// source-compatible. Production providers override this path so the same
		/// token reaches every observation and the native transport.
		[[nodiscard]] virtual auto observe_target(std::stop_token aStop)
			-> std::expected<core::review_mutation_target, review_mutation_failure>
		{
			if (aStop.stop_requested()) {
				return std::unexpected(review_mutation_failure::cancelled);
			}
			return observe_target();
		}

		/// \brief Submits one publication.
		[[nodiscard]] virtual auto submit(const review_mutation_request& aRequest)
			-> std::expected<review_mutation_receipt, review_mutation_failure> = 0;

		/// \brief Submits one publication while honouring caller cancellation.
		[[nodiscard]] virtual auto submit(
			const review_mutation_request& aRequest,
			std::stop_token                aStop)
			-> std::expected<review_mutation_receipt, review_mutation_failure>
		{
			if (aStop.stop_requested()) {
				return std::unexpected(review_mutation_failure::cancelled);
			}
			return submit(aRequest);
		}

		/// \brief Submits and returns the server refresh performed after the attempt.
		///
		/// \details Fixture providers keep the compatibility path. The production
		/// provider overrides this operation so a POST and its reconciliation are
		/// one serialized effect and cannot be separated by a terminal callback.
		[[nodiscard]] virtual auto submit_and_reconcile(
			const review_mutation_request& aRequest,
			std::stop_token                aStop)
			-> review_mutation_submission
		{
			return {
				.Result            = submit(aRequest, aStop),
				.MutationAttempted = true,
			};
		}

		/// \brief [[BPR-0657]]. Resolves or unresolves one thread; a provider
		/// without the capability answers `unavailable`.
		[[nodiscard]] virtual auto resolve_thread(
			const review_thread_resolution_request& aRequest,
			std::stop_token                         aStop)
			-> std::expected<review_thread_resolution_receipt, review_mutation_failure>
		{
			static_cast<void>(aRequest);
			static_cast<void>(aStop);
			return std::unexpected(review_mutation_failure::unavailable);
		}
		/// \brief [[BPR-1741]]. Adds or removes the viewer's reaction
		/// on one comment; a provider without the capability answers
		/// `unsupported`.
		[[nodiscard]] virtual auto set_reaction(
			const review_reaction_request& aRequest,
			std::stop_token                aStop)
			-> std::expected<review_reaction_receipt, review_mutation_failure>
		{
			static_cast<void>(aRequest);
			static_cast<void>(aStop);
			return std::unexpected(review_mutation_failure::unsupported);
		}
		/// \brief [[BPR-1774]]. Replaces the pull request's description while
		/// GitHub still has the original; a provider without the capability
		/// answers `unsupported`.
		[[nodiscard]] virtual auto edit_description(
			const review_description_request& aRequest,
			std::stop_token                   aStop)
			-> std::expected<review_description_receipt, review_mutation_failure>
		{
			static_cast<void>(aRequest);
			static_cast<void>(aStop);
			return std::unexpected(review_mutation_failure::unsupported);
		}
		/// \brief [[BPR-1775]]. Replaces one of the viewer's published comments
		/// while GitHub still has the original; a provider without the
		/// capability answers `unsupported`.
		[[nodiscard]] virtual auto edit_comment(
			const review_comment_edit_request& aRequest,
			std::stop_token                    aStop)
			-> std::expected<review_comment_edit_receipt, review_mutation_failure>
		{
			static_cast<void>(aRequest);
			static_cast<void>(aStop);
			return std::unexpected(review_mutation_failure::unsupported);
		}
		/// \brief [[BPR-1804]]. Searches reviewers or requests one review; a
		/// provider without the capability answers `unsupported`.
		[[nodiscard]] virtual auto reviewers(
			const review_reviewer_request& aRequest,
			std::stop_token                aStop)
			-> std::expected<review_reviewer_receipt, review_mutation_failure>
		{
			static_cast<void>(aRequest);
			static_cast<void>(aStop);
			return std::unexpected(review_mutation_failure::unsupported);
		}
		/// \brief [[BPR-1852]]. Changes the pull request's draft state; a
		/// provider without the capability answers `unsupported`.
		[[nodiscard]] virtual auto change_draft_state(
			const review_draft_state_request& aRequest,
			std::stop_token                   aStop)
			-> std::expected<review_draft_state_receipt, review_mutation_failure>
		{
			static_cast<void>(aRequest);
			static_cast<void>(aStop);
			return std::unexpected(review_mutation_failure::unsupported);
		}
		/// \brief [[BPR-2329]]. Enables or disables auto-merge; a provider
		/// without the capability answers `unsupported`.
		[[nodiscard]] virtual auto change_auto_merge(
			const review_auto_merge_request& aRequest,
			std::stop_token                  aStop)
			-> std::expected<review_auto_merge_receipt, review_mutation_failure>
		{
			static_cast<void>(aRequest);
			static_cast<void>(aStop);
			return std::unexpected(review_mutation_failure::unsupported);
		}
		/// \brief Repairs a previously admitted logical attempt using only reads; never submits.

		[[nodiscard]] virtual auto reconcile_publication(const review_mutation_request&, std::stop_token = { }) -> review_mutation_submission { return { }; }
		/// One read-only pass over retained private publication joins.
		virtual void               repair_pending_publications(std::stop_token = { }) { }
		[[nodiscard]] virtual auto capabilities() const
			-> review_provider_capabilities = 0;
	};
} // namespace bpr::application

#endif // BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_REVIEW_MUTATION_PORT_HPP
