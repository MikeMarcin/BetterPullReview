#ifndef BPR_SRC_ADAPTERS_GITHUB_SRC_GITHUB_MUTATION_CONTRACT_HPP
#define BPR_SRC_ADAPTERS_GITHUB_SRC_GITHUB_MUTATION_CONTRACT_HPP

#include "github_read_contract.hpp"

#include "bpr/application/diagnostic_log_port.hpp"
#include "bpr/application/github_credential_vault.hpp"
#include "bpr/application/github_provider_port.hpp"
#include "bpr/application/review_mutation_port.hpp"
#include "bpr/application/review_mutation_recovery_port.hpp"
#include "bpr/application/review_publication_capability_cache.hpp"
#include "bpr/application/review_submission_contract.hpp"
#include "bpr/application/staged_review_contract.hpp"
#include "bpr/core/babysitting.hpp"
#include "bpr/core/review_file_comment.hpp"
#include "bpr/core/review_submission_refusal.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <variant>
#include <vector>

namespace bpr::adapters::github::detail {
	inline constexpr std::size_t maximum_review_mutation_body_bytes     = 64U * 1024U;
	inline constexpr std::size_t maximum_review_mutation_response_bytes = 256U * 1024U;
	/// \brief [[BPR-1538]]. One page of 100 reviews or review comments, as
	/// GitHub answers it. A review comment carries its user, links, reactions
	/// and the diff hunk up to its line: 3 to 4 KiB and about 62 JSON values
	/// each on MikeMarcin/BPR-Test#70, 380 KB for a page of 100, and more where
	/// a hunk is long. The ordinary 256 KiB and 4,096-value bounds refused a
	/// page from about 66 comments, so a review with comments on a busy pull
	/// request stayed unknown on every Check status. Under the native
	/// transport's 4 MiB response ceiling and, with its headers, under the
	/// 4 MiB a `gh api --include` answer may print.
	inline constexpr std::size_t maximum_review_mutation_list_response_bytes = 3U * 1024U * 1024U;
	/// \brief [[BPR-1774]]. A description write's compiled body: GitHub keeps
	/// 65,536 characters, four bytes each at most, with its envelope, under the
	/// native transport's 256 KiB request ceiling. A longer text is refused
	/// before anything is sent.
	inline constexpr std::size_t maximum_description_request_bytes = 255U * 1024U;
	/// \brief [[BPR-1774]]. A description answer carries the whole body,
	/// JSON-escaped: at most six bytes for each of 65,536 characters.
	inline constexpr std::size_t maximum_description_response_bytes = 1024U * 1024U;
	/// \brief [[BPR-1538]]. The JSON values one such page may hold.
	inline constexpr std::size_t maximum_review_mutation_list_values         = 32U * 1024U;
	inline constexpr std::size_t maximum_review_mutation_idempotency_records = 1'024U;

	enum class review_mutation_operation : std::uint8_t {
		observe_pull_request,
		observe_viewer,
		observe_review_comments,
		create_review_comment,
		create_review,
		observe_reviews,
		/// [[BPR-0657]]. GraphQL: a reply under an existing thread, and a
		/// thread resolved or unresolved.
		reply_review_thread,
		resolve_review_thread,
		unresolve_review_thread,
		/// [[BPR-0879]]. GraphQL: which pull request a thread belongs to,
		/// asked before anything is written through that thread.
		observe_review_thread,
		/// [[BPR-0896]]. GraphQL: the comments of the thread a reply landed
		/// in, observed for reconciliation.
		observe_review_thread_comments,
		staged_list_reviews,
		staged_read_review,
		staged_list_comments,
		staged_create_pending,
		staged_update_comment,
		staged_update_summary,
		staged_submit_comment,
		staged_discard_pending,
		staged_update_description,
		staged_list_issue_comments,
		staged_create_issue_comment,
		staged_update_issue_comment,
		/// [[BPR-1368]]. GraphQL: a tour stop edited while its review is
		/// pending, where the REST edit answers 404.
		staged_update_pending_comment,
		staged_create_file_comment,
		staged_list_file_comments,
		/// [[BPR-1560]]. REST compare: the merge base GitHub numbers a LEFT
		/// line in now, asked before anything on a LEFT line is published.
		observe_merge_base,
		/// [[BPR-1572]]. REST compare of the recorded base and the expected
		/// head, asked when the base branch names another merge base.
		observe_recorded_merge_base,
		/// [[BPR-1572]]. REST compare of the recorded base and the base
		/// branch: whether the branch only moved forward from it.
		observe_base_ancestry,
		/// [[BPR-1736]]. REST `GET /meta` on GitHub Enterprise Server: the
		/// `installed_version` a learned off-hunk fact is keyed by, read once
		/// per session before an off-hunk line is published.
		observe_server_meta,
		/// [[BPR-1741]]. GraphQL: which pull request a comment or review
		/// belongs to, and its reactions, asked before a reaction is written
		/// and once after an ambiguous one.
		observe_reaction_subject,
		/// [[BPR-1741]]. GraphQL: the viewer's reaction added to, or
		/// removed from, one comment or review.
		add_reaction,
		remove_reaction,
		/// [[BPR-1774]]. GraphQL: the pull request's body, `viewerCanUpdate`
		/// and `updatedAt`, asked before its description is written and once
		/// after an ambiguous write.
		observe_pull_request_description,
		/// [[BPR-1774]]. GraphQL: the pull request's body replaced.
		update_pull_request_description,
		/// [[BPR-1775]]. GraphQL: one of the viewer's published comments (a
		/// review-thread comment, a pull request comment or a review body),
		/// its body, `viewerCanUpdate`, `updatedAt` and the pull request it
		/// belongs to, asked before it is written and once after an
		/// ambiguous write.
		observe_comment_for_edit,
		/// [[BPR-1775]]. GraphQL: a published comment's body replaced, one
		/// operation for each kind's own update.
		edit_review_comment,
		edit_issue_comment,
		/// [[BPR-1804]]. GraphQL: the people who may review the pull request
		/// matching a query, GitHub's suggestions, and its open requests and
		/// submitted reviews; asked for a search, before a request is
		/// written and once after an ambiguous one.
		observe_reviewers,
		/// [[BPR-1804]]. GraphQL: one review requested (`requestReviews`,
		/// one user, `union:true`).
		request_reviews,
		/// [[BPR-1809]]. REST: one open review request withdrawn,
		/// `DELETE /pulls/{n}/requested_reviewers` with the login in a JSON
		/// body. GraphQL has no mutation that removes a request.
		remove_requested_reviewers,
		edit_review_body,
		/// [[BPR-1852]]. GraphQL: the pull request's `isDraft`, `state` and
		/// `viewerCanUpdate`, asked before its draft state is changed and once
		/// after an ambiguous write.
		observe_pull_request_draft_state,
		/// [[BPR-1852]]. GraphQL: `markPullRequestReadyForReview`.
		mark_pull_request_ready_for_review,
		/// [[BPR-1852]]. GraphQL: `convertPullRequestToDraft`.
		convert_pull_request_to_draft,
		/// [[BPR-2329]]. GraphQL: the pull request's auto-merge request,
		/// `state`, the repository's auto-merge settings and GitHub's word on
		/// the viewer, asked before auto-merge is changed and once after an
		/// ambiguous write.
		observe_pull_request_auto_merge,
		/// [[BPR-2329]]. GraphQL: `enablePullRequestAutoMerge`.
		enable_pull_request_auto_merge,
		/// [[BPR-2329]]. GraphQL: `disablePullRequestAutoMerge`.
		disable_pull_request_auto_merge,
		/// [[BPR-2457]]. REST: a review that carries a file comment, created
		/// pending with its summary and line comments and no verdict.
		create_pending_review,
		/// [[BPR-2457]]. GraphQL: one file comment added to that pending
		/// review (`addPullRequestReviewThread`, `subjectType: FILE`).
		add_review_file_thread,
		/// [[BPR-2457]]. REST: that pending review submitted with its verdict,
		/// the one write of the route that publishes.
		submit_pending_review,
		/// [[BPR-2457]]. REST: that pending review deleted, unpublished, when
		/// the attempt cannot finish.
		discard_pending_review,
		/// RFC-BPR-0139 ([[BPR-2555]]). REST: one GitHub Actions job's failed
		/// run rerun, `POST /actions/jobs/{job}/rerun`, sent by babysitting.
		rerun_actions_job,
		/// RFC-BPR-0139 ([[BPR-2556]]). REST: the base merged into the pull
		/// request's branch, `PUT /pulls/{n}/update-branch` naming the head it
		/// expects; never a rebase.
		update_pull_request_branch,
		/// RFC-BPR-0144 ([[BPR-2567]]). REST: the awaited reviewers' review
		/// requested again, `POST /pulls/{n}/requested_reviewers` with their
		/// logins and team slugs. A single person uses request_reviews.
		request_reviewers_again,
		/// [[BPR-2543]]. One team slug, POST requested_reviewers.
		request_team_review,
	};

	/// \brief [[BPR-1018]]. What a transport demands of one operation's
	/// exchange with the server.
	///
	/// \details Derived from the operation, never from its path or method, so
	/// an operation added to `review_mutation_operation` has no exchange until
	/// it is classified here, and a transport refuses it until then.
	struct review_mutation_exchange
	{
		http_method Method = http_method::get;
		/// Sent to the GraphQL root and accounted to the `graphql` rate-limit
		/// resource; otherwise a REST resource accounted to `core`.
		bool Graphql = false;
		/// The one status that is success. GitHub answers a new review
		/// comment 201 Created, and everything else here 200 OK.
		int SuccessfulStatus = 200;
		/// The POST may leave only once the caller's transmission witness has
		/// admitted it. Exactly the writes the sessions keep a recovery record
		/// for: nothing else consults a witness, whether or not one is given.
		bool Witnessed = false;

		auto operator<=>(const review_mutation_exchange&) const = default;
	};

	/// \brief [[BPR-1018]]. The exchange of one operation; none for a value
	/// outside the enumeration.
	[[nodiscard]] auto review_mutation_exchange_for(
		review_mutation_operation aOperation) noexcept
		-> std::optional<review_mutation_exchange>;
	/// \brief [[BPR-1538]]. The largest response body one operation's
	/// exchange may carry: a page of the review list or of the review comment
	/// collection, including all three staged tour list operations, may carry
	/// `maximum_review_mutation_list_response_bytes`,
	/// everything else `maximum_review_mutation_response_bytes`.
	[[nodiscard]] auto maximum_review_mutation_wire_response_bytes(
		review_mutation_operation aOperation) noexcept -> std::size_t;
	/// \brief [[BPR-1774]]. The largest request body one operation may send:
	/// a description write `maximum_description_request_bytes`, everything
	/// else `maximum_review_mutation_body_bytes`.
	[[nodiscard]] auto maximum_review_mutation_wire_request_bytes(
		review_mutation_operation aOperation) noexcept -> std::size_t;

	enum class review_mutation_contract_failure : std::uint8_t {
		invalid_request,
		unexpected_method,
		unexpected_path,
		unexpected_headers,
		unexpected_body,
		invalid_status,
		redirect,
		malformed_response,
		identity_mismatch,
		response_limit,
		target_unavailable,
		/// [[BPR-1540]]. A paged list continues past the pages it may read.
		collection_limit,
	};

	/// \brief [[BPR-2457]]. One write of a review submission.
	enum class review_submission_step : std::uint8_t {
		/// The one `POST /pulls/{n}/reviews` with its verdict ([[BPR-1345]]).
		review,
		/// The pending review: summary and line comments, no verdict.
		create_pending,
		/// One file comment added to the pending review as a file thread.
		add_file_thread,
		/// The pending review submitted with its verdict.
		submit_pending,
		/// The pending review deleted.
		discard_pending,
	};

	/// \brief Carries one whole-review summary without a source-line anchor.
	struct review_submission_request
	{
		application::review_mutation_target_binding  Target;
		application::review_mutation_acting_identity ActingIdentity;
		core::review_disposition                     Disposition = core::review_disposition::comment;
		std::string                                  Body;
		/// [[BPR-1345]]. The pending drafts the review carries, sent as its
		/// `comments`; none keeps a summary-only review's exact bytes.
		std::vector<core::review_submission_comment> Comments = { };
		/// [[BPR-2457]]. Which write of the review this is: the one review
		/// request, or a write of the pending-review route a review carrying
		/// a file comment takes (`core::plan_pending_review`).
		review_submission_step Step = review_submission_step::review;
		/// [[BPR-2457]]. The pending review the step after `create_pending`
		/// writes to: its REST and node identities as GitHub created it.
		std::uint64_t PendingReview = 0U;
		std::string   PendingReviewNode;
		/// [[BPR-2457]]. For `add_file_thread`, the file comment's index in
		/// `Comments`.
		std::size_t FileComment = 0U;

		auto operator<=>(const review_submission_request&) const = default;
	};

	/// \brief RFC-BPR-0139 ([[BPR-2555]], [[BPR-2556]]). One babysitting act
	/// on one pull request, bound to the host and account that may send it.
	struct babysat_act_wire
	{
		application::github_canonical_hostname Hostname;
		core::github_account_id                Account;
		std::string                            Owner;
		std::string                            Name;
		std::uint32_t                          Number = 0U;
		core::babysat_act                      Act;
		/// For the single-user RequestReviews document only.
		std::string PullRequestNode;
		std::string ReviewerNode;

		auto operator<=>(const babysat_act_wire&) const = default;
	};

	struct review_mutation_wire_request
	{
		using semantic_type = std::variant<
			application::review_mutation_target_binding,
			application::review_mutation_acting_identity,
			application::review_mutation_request,
			review_submission_request,
			application::staged_review_request,
			application::review_thread_resolution_request,
			application::review_reaction_request,
			application::review_description_request,
			application::review_comment_edit_request,
			application::review_reviewer_request,
			application::review_draft_state_request,
			application::review_auto_merge_request,
			babysat_act_wire>;

		semantic_type Semantic;

		application::github_server_contract Server    = application::github_server_contract::github_com_2022_11_28;
		review_mutation_operation           Operation = review_mutation_operation::observe_pull_request;
		http_method                         Method    = http_method::get;
		std::string                         Path;
		std::vector<http_header>            Headers;
		std::string                         Body;

		auto operator==(const review_mutation_wire_request&) const -> bool = default;
	};

	struct review_mutation_wire_response
	{
		int                      Status = 0;
		std::vector<http_header> Headers;
		std::string              Body;

		auto operator==(const review_mutation_wire_response&) const -> bool = default;
	};

	inline constexpr std::uint32_t off_hunk_classifier_revision = 2U;
	/// \brief A pinned complete non-creation contract selected by the adapter.
	/// The owner-approved recorded contract is restricted to the designated PR.
	/// Synthetic contracts remain explicit fixture inputs, never production defaults.
	struct off_hunk_unsupported_contract
	{
		application::github_server_contract Server             = application::github_server_contract::github_com_2022_11_28;
		review_mutation_operation           Operation          = review_mutation_operation::create_review_comment;
		std::string                         ApiRevision        = "2022-11-28";
		std::uint32_t                       ClassifierRevision = off_hunk_classifier_revision;
		std::string                         Resource;
		std::string                         Field;
		std::string                         Code;
		std::string                         Message;
		bool                                RecordedDesignatedScope = false;
		/// [[BPR-1736]] (decision D4). GitHub.com's measured refusal, admitted
		/// for any repository: the exact error tuple, with any
		/// `documentation_url` and `status` and any header set, only for a line
		/// the core placed outside the diff.
		bool General                                                 = false;
		auto operator<=>(const off_hunk_unsupported_contract&) const = default;
	};

	/// \brief [[BPR-1736]] (decision D4). GitHub.com's refusal of a single
	/// comment outside its diff, as measured on BPR-Test PR2, #124 and #125:
	/// resource `PullRequestReviewComment`, field
	/// `pull_request_review_thread.line`, code `custom`, "could not be
	/// resolved". None for GitHub Enterprise Server, whose refusal is not yet
	/// recorded: it records the fact and asks once.
	[[nodiscard]] auto general_off_hunk_contract(application::github_server_contract aServer) -> std::optional<off_hunk_unsupported_contract>;

	/// \brief [[BPR-1736]]. Whether a fully received 422 to a single comment
	/// names the comment's line: an `errors` object whose `field` is `line`
	/// or `pull_request_review_thread.line`. Bounded; any other answer is
	/// false. A refusal that names the line teaches that the server refuses
	/// such a line; anything else teaches nothing.
	[[nodiscard]] auto refusal_names_comment_line(const review_mutation_wire_response& aResponse) -> bool;

	/// \brief Matches only the fully received exact structured non-creation response.
	[[nodiscard]] auto definitive_off_hunk_unsupported(
		const review_mutation_wire_response& aResponse,
		const review_mutation_wire_request&  aRequest,
		const off_hunk_unsupported_contract& aContract) -> bool;

	/// \brief [[BPR-1715]]. Whether GitHub's refusal of a review says a
	/// comment's line cannot be placed in the pull request's diff: an
	/// `errors` entry, a string or an object's `message`, that reads "line
	/// must be part of the diff", "line could not be resolved" or "diff hunk
	/// can't be blank". Bounded; any other body is false. Nothing of the body
	/// leaves this function.
	[[nodiscard]] auto refusal_names_unplaceable_line(std::string_view aBody) -> bool;
	/// \brief [[BPR-1853]]. Whether GitHub's refusal of a review says its
	/// author may not approve or request changes on their own pull request
	/// ("Can not approve your own pull request", "Can not request changes on
	/// your own pull request"), read as `refusal_names_unplaceable_line` reads.
	[[nodiscard]] auto refusal_names_own_pull_request(std::string_view aBody) -> bool;

	struct review_mutation_target_observation
	{
		application::review_mutation_target_binding Target;
		/// [[BPR-1572]]. The commit count GitHub reports for the pull request
		/// (`commits`), when the answer carried it.
		std::optional<std::uint64_t> Commits;

		auto operator<=>(const review_mutation_target_observation&) const = default;
	};

	struct review_mutation_viewer_observation
	{
		application::review_mutation_acting_identity Identity;

		auto operator<=>(const review_mutation_viewer_observation&) const = default;
	};

	struct review_mutation_comment_observation
	{
		application::review_mutation_receipt         Receipt;
		std::uint64_t                                DatabaseId = 0U;
		std::string                                  NodeId;
		application::review_mutation_anchor_binding  Anchor;
		std::string                                  Body;
		application::review_mutation_acting_identity Author;
		application::review_remote_comment_subject   RemoteSubject = application::review_remote_comment_subject::line;

		auto operator<=>(const review_mutation_comment_observation&) const = default;
	};

	/// \brief Retains a submitted review identity separately from comment receipts.
	struct review_submission_observation
	{
		std::uint64_t                                ReviewDatabaseId = 0U;
		std::string                                  ReviewNodeId;
		application::review_mutation_target_binding  Target;
		application::review_mutation_acting_identity Author;
		core::review_disposition                     Disposition = core::review_disposition::comment;
		std::string                                  Body;
		std::string                                  SubmittedAt;

		auto operator<=>(const review_submission_observation&) const = default;
	};

	/// \brief A complete bounded review baseline and only exact submitted candidates.
	struct review_submission_reconciliation
	{
		std::vector<application::review_database_id> ReviewIds;
		std::vector<review_submission_observation>   ExactReviews;
		/// [[BPR-1715]]. Submitted reviews that cannot be told apart
		/// from the request's: no author, or mine with no body or commit, or
		/// mine (or no one's) dismissed. Sorted.
		std::vector<application::review_database_id> UncertainReviews;
		/// [[BPR-2457]]. Pending reviews of the acting identity: GitHub lists
		/// a pending review to its own author only, and keeps one per
		/// reviewer and pull request. Sorted by REST identity.
		std::vector<std::pair<application::review_database_id, std::string>> PendingReviews;
	};

	/// \brief [[BPR-2457]]. The pending review GitHub created for a review
	/// carrying a file comment: mine, at the head, with the summary sent.
	struct pending_review_observation
	{
		std::uint64_t Review = 0U;
		std::string   ReviewNode;

		auto operator<=>(const pending_review_observation&) const = default;
	};
	/// \brief [[BPR-0657]]. The exact thread state the server answered with.
	struct review_thread_resolution_observation
	{
		application::review_thread_resolution_receipt Receipt;

		auto operator<=>(const review_thread_resolution_observation&) const = default;
	};

	/// \brief [[BPR-0879]]. The thread the server agrees is in this pull request.
	///
	/// \details Only produced when the observed thread's pull request is the
	/// designated one; any other answer is an identity mismatch, so a caller
	/// holding this value knows the write it is about to make lands in the
	/// pull request the reviewer is looking at.
	struct review_thread_target_observation
	{
		std::string Thread;
		bool        Resolved = false;

		auto operator<=>(const review_thread_target_observation&) const = default;
	};

	struct review_mutation_server_reconciliation
	{
		std::vector<application::review_comment_projection> Projection;
		std::vector<application::review_mutation_receipt>   ExactReceipts;

		auto operator<=>(const review_mutation_server_reconciliation&) const = default;
	};

	using review_mutation_request_result = std::expected<
		review_mutation_wire_request,
		review_mutation_contract_failure>;
	template <typename TValue>
	using review_mutation_parse_result = std::expected<
		TValue,
		review_mutation_contract_failure>;

	/// \brief Compiles only the finite exact-identity staged review catalog:
	/// REST, and the one fixed GraphQL pending stop edit ([[BPR-1368]]).
	[[nodiscard]] auto compile_staged_review_request(const application::staged_review_request& aRequest)
		-> review_mutation_request_result;
	/// \brief Validates authority, returned IDs/URLs, raw bodies and exact bounded pagination.
	///
	/// [[BPR-2680]]. `aAnyCommit` reads one review's comment list
	/// (`list_comments`) whatever commit each comment was written at: a
	/// review the account left pending may be older than the expected head.
	/// Such comments are counted and quoted, never adopted or edited.
	[[nodiscard]] auto parse_staged_review_response(const review_mutation_wire_response&      aResponse,
													const application::staged_review_request& aExpected,
													bool                                      aAnyCommit = false)
		-> review_mutation_parse_result<application::staged_review_observation>;

	/// \brief [[BPR-2263]]. Why `compile_review_submission_request` refuses
	/// this review: an invalid request naming the part (and the comment)
	/// GitHub's request cannot carry, `request` when no part of the review
	/// explains it.
	[[nodiscard]] auto diagnose_review_submission_request(const review_submission_request& aRequest, application::github_server_contract aServer) -> core::review_submission_refusal;
	/// \brief Compiles the bounded ordinary REST review-list observation.
	[[nodiscard]] auto compile_review_submission_observation_request(const review_submission_request& aRequest, application::github_server_contract aServer = application::github_server_contract::github_com_2022_11_28) -> review_mutation_request_result;
	/// \brief [[BPR-2457]]. The body of a file comment a review carries: the
	/// permalink to its line at the head (or, on the left, the merge base),
	/// a blank line, then the reviewer's words, as RFC-BPR-0022's file
	/// comment is written. None for a comment that is not a file comment or
	/// whose path cannot be linked.
	[[nodiscard]] auto review_file_comment_body(const review_submission_request& aRequest, const core::review_submission_comment& aComment) -> std::optional<std::string>;
	/// \brief [[BPR-2457]]. GitHub's answer to `create_pending`: the pending
	/// review it created, mine, at the request's head, with its summary.
	[[nodiscard]] auto parse_pending_review_creation(const review_mutation_wire_response& aResponse, const review_submission_request& aExpected) -> review_mutation_parse_result<pending_review_observation>;
	/// \brief [[BPR-2457]]. GitHub's answer to `add_file_thread`: added (a
	/// file thread in the pull request with the body sent), refused (no
	/// thread, or GraphQL errors, in a fully received answer) or unclear.
	[[nodiscard]] auto parse_review_file_thread(const review_mutation_wire_response& aResponse, const review_submission_request& aExpected) -> core::file_thread_answer;
	/// \brief [[BPR-2457]]. GitHub's answer to `discard_pending`: the pending
	/// review it deleted, mine.
	[[nodiscard]] auto parse_pending_review_discard(const review_mutation_wire_response& aResponse, const review_submission_request& aExpected) -> bool;
	/// \brief [[BPR-1736]]. GitHub Enterprise Server's `GET /meta`, whose
	/// `installed_version` keys a learned off-hunk fact; refused for GitHub.com,
	/// which has no version.
	[[nodiscard]] auto compile_server_meta_request(const application::review_mutation_target_binding& aTarget, application::github_server_contract aServer)
		-> review_mutation_request_result;

	/// \brief [[BPR-1736]]. The `installed_version` of a `GET /meta` answer,
	/// when it is a version a fact may be keyed by; none otherwise.
	[[nodiscard]] auto parse_server_meta(const review_mutation_wire_response& aResponse) -> std::optional<std::string>;

	/// \brief [[BPR-1736]]. The server version an answer names in its
	/// `X-GitHub-Enterprise-Version` header, when there is exactly one and it
	/// is a version a fact may be keyed by; none otherwise.
	[[nodiscard]] auto enterprise_version_header(const review_mutation_wire_response& aResponse) -> std::optional<std::string>;

	[[nodiscard]] auto compile_target_observation_request(
		const application::review_mutation_target_binding& aTarget,
		application::github_server_contract                aServer = application::github_server_contract::github_com_2022_11_28)
		-> review_mutation_request_result;
	[[nodiscard]] auto compile_viewer_observation_request(
		const application::review_mutation_acting_identity& aIdentity,
		application::github_server_contract                 aServer = application::github_server_contract::github_com_2022_11_28)
		-> review_mutation_request_result;
	[[nodiscard]] auto compile_review_comment_request(
		const application::review_mutation_request& aRequest,
		application::github_server_contract         aServer = application::github_server_contract::github_com_2022_11_28)
		-> review_mutation_request_result;
	/// \brief [[BPR-1741]]. One comment's or review's reactions, as an
	/// answer bound to the designated pull request gave them.
	struct review_reaction_subject_observation
	{
		std::string            Subject;
		core::reaction_summary Reactions;

		auto operator<=>(const review_reaction_subject_observation&) const = default;
	};
	/// \brief [[BPR-1741]]. Compiles the GraphQL mutation that adds or
	/// removes the viewer's reaction; refused for an unbound or malformed request.
	[[nodiscard]] auto compile_reaction_request(
		const application::review_reaction_request& aRequest,
		application::github_server_contract         aServer
		= application::github_server_contract::github_com_2022_11_28)
		-> review_mutation_request_result;
	/// \brief [[BPR-1741]]. Compiles the read of a reaction subject's
	/// pull request and reactions, with every guard the mutation has.
	[[nodiscard]] auto compile_reaction_subject_observation_request(
		const application::review_reaction_request& aRequest,
		application::github_server_contract         aServer
		= application::github_server_contract::github_com_2022_11_28)
		-> review_mutation_request_result;
	/// \brief [[BPR-1741]]. Accepts only the subject asked, inside the
	/// designated pull request.
	[[nodiscard]] auto parse_reaction_subject_observation(
		const review_mutation_wire_response&        aResponse,
		const application::review_reaction_request& aExpected)
		-> review_mutation_parse_result<review_reaction_subject_observation>;
	/// \brief [[BPR-1741]]. Accepts only the subject asked, inside the
	/// designated pull request, with the viewer's reaction in the state asked.
	[[nodiscard]] auto parse_reaction_response(
		const review_mutation_wire_response&        aResponse,
		const application::review_reaction_request& aExpected)
		-> review_mutation_parse_result<review_reaction_subject_observation>;
	/// \brief [[BPR-1774]]. The pull request's description, as an answer
	/// bound to the designated pull request gave it.
	struct review_description_observation
	{
		std::string Body;
		std::string UpdatedAt;
		bool        ViewerCanUpdate = false;

		auto operator<=>(const review_description_observation&) const = default;
	};
	/// \brief [[BPR-1774]]. Compiles the GraphQL mutation that replaces the
	/// designated pull request's body; refused for an unbound or malformed
	/// request.
	[[nodiscard]] auto compile_description_request(
		const application::review_description_request& aRequest,
		application::github_server_contract            aServer
		= application::github_server_contract::github_com_2022_11_28)
		-> review_mutation_request_result;
	/// \brief [[BPR-1774]]. Compiles the read of the pull request's body and
	/// permission, with every guard the mutation has.
	[[nodiscard]] auto compile_description_observation_request(
		const application::review_description_request& aRequest,
		application::github_server_contract            aServer
		= application::github_server_contract::github_com_2022_11_28)
		-> review_mutation_request_result;
	/// \brief [[BPR-1774]]. Accepts only the designated pull request.
	[[nodiscard]] auto parse_description_observation(
		const review_mutation_wire_response&           aResponse,
		const application::review_description_request& aExpected)
		-> review_mutation_parse_result<review_description_observation>;
	/// \brief [[BPR-1774]]. Accepts only the designated pull request, with
	/// the body asked.
	[[nodiscard]] auto parse_description_response(
		const review_mutation_wire_response&           aResponse,
		const application::review_description_request& aExpected)
		-> review_mutation_parse_result<review_description_observation>;
	/// \brief [[BPR-1775]]. Compiles the GraphQL mutation that replaces one of
	/// the viewer's published comments, the update its kind takes; refused for
	/// an unbound or malformed request.
	[[nodiscard]] auto compile_comment_edit_request(
		const application::review_comment_edit_request& aRequest,
		application::github_server_contract             aServer
		= application::github_server_contract::github_com_2022_11_28)
		-> review_mutation_request_result;
	/// \brief [[BPR-1775]]. Compiles the read of the comment's body,
	/// permission and pull request, with every guard the mutation has.
	[[nodiscard]] auto compile_comment_observation_request(
		const application::review_comment_edit_request& aRequest,
		application::github_server_contract             aServer
		= application::github_server_contract::github_com_2022_11_28)
		-> review_mutation_request_result;
	/// \brief [[BPR-1775]]. Accepts only the comment asked, of its kind, in
	/// the designated pull request.
	[[nodiscard]] auto parse_comment_observation(
		const review_mutation_wire_response&            aResponse,
		const application::review_comment_edit_request& aExpected)
		-> review_mutation_parse_result<review_description_observation>;
	/// \brief [[BPR-1775]]. Accepts only the comment asked, of its kind, in
	/// the designated pull request, with the body asked.
	[[nodiscard]] auto parse_comment_edit_response(
		const review_mutation_wire_response&            aResponse,
		const application::review_comment_edit_request& aExpected)
		-> review_mutation_parse_result<review_description_observation>;
	/// \brief [[BPR-1804]]. The most people GitHub is asked for in one
	/// search, and the most suggestions, requests and reviews an answer may
	/// list.
	inline constexpr std::size_t maximum_reviewer_matches    = 20U;
	inline constexpr std::size_t maximum_reviewer_list_items = 100U;
	/// \brief [[BPR-1804]]. Compiles `ObserveReviewers` for a search's
	/// query, or `RequestReviews` for a request; refused for an unbound or
	/// malformed request. [[BPR-1809]]. A removal compiles the REST
	/// `DELETE .../pulls/{n}/requested_reviewers` with
	/// one login or a team slug. A team request is a POST to the same path.
	[[nodiscard]] auto compile_reviewer_request(
		const application::review_reviewer_request& aRequest,
		application::github_server_contract         aServer
		= application::github_server_contract::github_com_2022_11_28)
		-> review_mutation_request_result;
	/// \brief [[BPR-1804]]. The read a request is bound by before it is
	/// written, and settled by after an ambiguous write: `ObserveReviewers`
	/// for the person's login, with every guard the write has. [[BPR-1809]].
	/// A removal is bound and settled by the same read.
	[[nodiscard]] auto compile_reviewer_observation_request(
		const application::review_reviewer_request& aRequest,
		application::github_server_contract         aServer
		= application::github_server_contract::github_com_2022_11_28)
		-> review_mutation_request_result;
	/// \brief [[BPR-1804]]. Accepts only the designated pull request, every
	/// person with a node and a login, and lists within their bounds.
	[[nodiscard]] auto parse_reviewer_observation(
		const review_mutation_wire_response&        aResponse,
		const application::review_reviewer_request& aExpected)
		-> review_mutation_parse_result<core::reviewer_search_answer>;
	/// \brief [[BPR-1804]]. A write's answer: the pull request's open
	/// requests and reviews after it, only for the designated pull request.
	/// A GraphQL refusal (no payload) is `target_unavailable`'s sibling,
	/// `unexpected_body`: definitely not written.
	[[nodiscard]] auto parse_reviewer_response(
		const review_mutation_wire_response&        aResponse,
		const application::review_reviewer_request& aExpected)
		-> review_mutation_parse_result<core::reviewer_search_answer>;
	/// \brief [[BPR-1809]]. A team request or removal's REST answer, the pull request as
	/// GitHub has it after: only the designated pull request, its author and
	/// its open user and team requests (REST names no reviews, so `Reviewed` is empty).
	[[nodiscard]] auto parse_reviewer_rest_response(
		const review_mutation_wire_response&        aResponse,
		const application::review_reviewer_request& aExpected)
		-> review_mutation_parse_result<core::reviewer_search_answer>;
	/// \brief [[BPR-1852]]. The pull request's draft state, as an answer bound
	/// to the designated pull request gave it.
	struct review_draft_state_observation
	{
		bool Draft           = false;
		bool Open            = false;
		bool ViewerCanUpdate = false;

		auto operator<=>(const review_draft_state_observation&) const = default;
	};
	/// \brief [[BPR-1852]]. Compiles `MarkReadyForReview` or `ConvertToDraft`
	/// for the designated pull request; refused for an unbound or malformed
	/// request.
	[[nodiscard]] auto compile_draft_state_request(
		const application::review_draft_state_request& aRequest,
		application::github_server_contract            aServer
		= application::github_server_contract::github_com_2022_11_28)
		-> review_mutation_request_result;
	/// \brief [[BPR-1852]]. Compiles `ObserveDraftState`, with every guard the
	/// mutation has.
	[[nodiscard]] auto compile_draft_state_observation_request(
		const application::review_draft_state_request& aRequest,
		application::github_server_contract            aServer
		= application::github_server_contract::github_com_2022_11_28)
		-> review_mutation_request_result;
	/// \brief [[BPR-1852]]. Accepts only the designated pull request.
	[[nodiscard]] auto parse_draft_state_observation(
		const review_mutation_wire_response&           aResponse,
		const application::review_draft_state_request& aExpected)
		-> review_mutation_parse_result<review_draft_state_observation>;
	/// \brief [[BPR-1852]]. A write's answer: only the designated pull
	/// request. A null payload is GraphQL's refusal (`unexpected_body`):
	/// definitely not written.
	[[nodiscard]] auto parse_draft_state_response(
		const review_mutation_wire_response&           aResponse,
		const application::review_draft_state_request& aExpected)
		-> review_mutation_parse_result<review_draft_state_observation>;
	/// \brief [[BPR-2329]]. Auto-merge on the pull request, as an answer bound
	/// to the designated pull request gave it.
	struct review_auto_merge_observation
	{
		bool                              Enabled = false;
		std::optional<core::merge_method> Method;
		bool                              Open             = false;
		bool                              Allowed          = false;
		bool                              ViewerCanEnable  = false;
		bool                              ViewerCanDisable = false;
		core::allowed_merge_methods       Methods;

		auto operator<=>(const review_auto_merge_observation&) const = default;
	};
	/// \brief RFC-BPR-0139. Compiles a rerun of one Actions job's failed run, or
	/// a merge of the base naming the expected head. Nothing else.
	[[nodiscard]] auto compile_babysat_act_request(const babysat_act_wire& aAct, application::github_server_contract aServer) -> review_mutation_request_result;

	/// \brief RFC-BPR-0139. What a complete answer to an act says.
	enum class babysat_act_reply : std::uint8_t {
		done,
		head_moved,
		refused,
		/// Not an answer the act's contract knows: what happened is unknown.
		unknown,
	};
	[[nodiscard]] auto classify_babysat_reviewer_response(const babysat_act_wire& aExpected, const review_mutation_wire_response& aResponse) -> babysat_act_reply;

	[[nodiscard]] auto classify_babysat_act_response(review_mutation_operation aOperation, const review_mutation_wire_response& aResponse) noexcept -> babysat_act_reply;

	/// \brief [[BPR-2329]]. Compiles `EnableAutoMerge` (with its method) or
	/// `DisableAutoMerge` for the designated pull request.
	[[nodiscard]] auto compile_auto_merge_request(
		const application::review_auto_merge_request& aRequest,
		application::github_server_contract           aServer
		= application::github_server_contract::github_com_2022_11_28)
		-> review_mutation_request_result;
	/// \brief [[BPR-2329]]. Compiles `ObserveAutoMerge`, with every guard the
	/// mutation has.
	[[nodiscard]] auto compile_auto_merge_observation_request(
		const application::review_auto_merge_request& aRequest,
		application::github_server_contract           aServer
		= application::github_server_contract::github_com_2022_11_28)
		-> review_mutation_request_result;
	[[nodiscard]] auto parse_auto_merge_observation(
		const review_mutation_wire_response&          aResponse,
		const application::review_auto_merge_request& aExpected)
		-> review_mutation_parse_result<review_auto_merge_observation>;
	/// \brief [[BPR-2329]]. A write's answer: only the designated pull
	/// request; a null payload is GraphQL's refusal (`unexpected_body`).
	[[nodiscard]] auto parse_auto_merge_response(
		const review_mutation_wire_response&          aResponse,
		const application::review_auto_merge_request& aExpected)
		-> review_mutation_parse_result<review_auto_merge_observation>;
	/// \brief Compiles an exact-head REST review with an explicit submission event.

	[[nodiscard]] auto compile_review_submission_request(
		const review_submission_request&    aRequest,
		application::github_server_contract aServer = application::github_server_contract::github_com_2022_11_28)
		-> review_mutation_request_result;
	/// \brief [[BPR-0657]]. Compiles the GraphQL mutation that resolves or
	/// unresolves one thread; refused for an unbound or malformed request.
	[[nodiscard]] auto compile_thread_resolution_request(
		const application::review_thread_resolution_request& aRequest,
		application::github_server_contract                  aServer
		= application::github_server_contract::github_com_2022_11_28)
		-> review_mutation_request_result;
	/// \brief [[BPR-0879]]. Compiles the read that names a thread's pull request.
	///
	/// \details Shares every guard the mutation has — it is the mutation's own
	/// compiled request with a read document in place of the write — so a
	/// request the contract would refuse to write is also refused to observe.
	[[nodiscard]] auto compile_thread_target_observation_request(
		const application::review_thread_resolution_request& aRequest,
		application::github_server_contract                  aServer
		= application::github_server_contract::github_com_2022_11_28)
		-> review_mutation_request_result;
	/// \brief [[BPR-0879]]. Accepts only a thread inside the designated pull request.
	[[nodiscard]] auto parse_thread_target_observation(
		const review_mutation_wire_response&                 aResponse,
		const application::review_thread_resolution_request& aExpected)
		-> review_mutation_parse_result<review_thread_target_observation>;
	/// \brief [[BPR-0657]]. Accepts only the exact thread in the state asked for.
	[[nodiscard]] auto parse_thread_resolution_response(
		const review_mutation_wire_response&                 aResponse,
		const application::review_thread_resolution_request& aExpected)
		-> review_mutation_parse_result<review_thread_resolution_observation>;
	/// \brief Compiles the reconciliation read for one comment mutation.
	///
	/// \details A new root comment is reconciled through the REST comment
	/// list. [[BPR-0896]]: a reply is written by GraphQL, so it is reconciled
	/// through the thread it landed in, by the reserved ObserveThreadComments
	/// document at the GraphQL root.
	[[nodiscard]] auto compile_review_comment_observation_request(
		const application::review_mutation_request& aRequest,
		application::github_server_contract         aServer = application::github_server_contract::github_com_2022_11_28)
		-> review_mutation_request_result;
	/// \brief [[BPR-1367]]. The pull request's review comment collection is
	/// read at most this many pages of 100. A longer collection is refused,
	/// not read in part.
	inline constexpr std::uint32_t maximum_review_comment_collection_pages = 10U;
	/// \brief Page `aPage` (one-based, at most
	/// `maximum_review_comment_collection_pages`) of the pull request's review
	/// comment collection.
	[[nodiscard]] auto compile_review_comment_collection_request(
		const application::review_mutation_target_binding& aTarget,
		application::github_server_contract                aServer,
		std::uint32_t                                      aPage = 1U)
		-> review_mutation_request_result;
	/// \brief Checks wire consistency with the supplied semantic request and server.
	///
	/// \details Recompiles and compares the complete canonical request. This
	/// detects wire changes that disagree with the compiler; it cannot detect
	/// a defect shared with that compiler or establish request provenance.
	/// Independent method/path/document expectations belong to contract tests
	/// and keyed fixture transports ([[BPR-0904]]).
	[[nodiscard]] auto validate_outbound_review_mutation_request(
		const review_mutation_wire_request& aRequest)
		-> std::expected<void, review_mutation_contract_failure>;
	/// \brief Validates stable PR identity for read-only recovery, ignoring revision movement.
	[[nodiscard]] auto parse_review_submission_recovery_target(const review_mutation_wire_response& aResponse, const application::review_mutation_target_binding& aExpected) -> review_mutation_parse_result<void>;

	/// \brief [[BPR-1572]]. Which pair a merge-base observation compares:
	/// the base branch and the expected head (`observe_merge_base`), the
	/// recorded base and the expected head (`observe_recorded_merge_base`), or
	/// the recorded base and the base branch tip the first answer resolved
	/// (`observe_base_ancestry`, whose merge base is the recorded base exactly
	/// when that tip descends from it). The ancestry request is compiled from
	/// `merge_base_ancestry_binding`, whose expected head is that tip.
	enum class merge_base_observation_basis : std::uint8_t {
		base_branch,
		recorded_base,
		base_ancestry,
	};

	/// \brief [[BPR-1572]]. What one compare answer named: the merge base,
	/// the base commit it was computed against (the base branch's tip for
	/// `base_branch`), and `ahead_by` when the answer carried it.
	struct merge_base_observation
	{
		core::git_commit_oid         MergeBase;
		core::git_commit_oid         BaseCommit;
		std::optional<std::uint64_t> AheadBy;

		auto operator<=>(const merge_base_observation&) const = default;
	};

	/// \brief [[BPR-1572]]. The binding the ancestry observation is compiled
	/// and parsed with: the target, its expected head replaced by the base
	/// branch tip `aTip` the base-branch answer resolved, so the pair is
	/// exactly the recorded base and that commit.
	[[nodiscard]] auto merge_base_ancestry_binding(
		const application::review_mutation_target_binding& aTarget,
		const core::git_commit_oid&                        aTip) -> application::review_mutation_target_binding;

	/// \brief [[BPR-1560]]. Compiles GitHub's compare of the pair `aBasis`
	/// names, on the page with no file list.
	[[nodiscard]] auto compile_merge_base_observation_request(
		const application::review_mutation_target_binding& aTarget,
		application::github_server_contract                aServer,
		merge_base_observation_basis                       aBasis = merge_base_observation_basis::base_branch)
		-> review_mutation_request_result;

	/// \brief [[BPR-1560]]. What GitHub's compare named for the pair `aBasis`
	/// names; the answer must echo that pair's head, name a full commit of the
	/// head's format for both commits, a non-negative `ahead_by` if any, and
	/// for a pair from the recorded base, the recorded base as base commit.
	[[nodiscard]] auto parse_merge_base_observation(
		const review_mutation_wire_response&               aResponse,
		const application::review_mutation_target_binding& aExpected,
		merge_base_observation_basis                       aBasis = merge_base_observation_basis::base_branch)
		-> review_mutation_parse_result<merge_base_observation>;

	/// \brief [[BPR-1572]]. Whether GitHub still numbers LEFT lines in the
	/// target's comparison base. The base branch's merge base naming it
	/// settles it. Otherwise GitHub compares a pull request from the merge
	/// base of its recorded base and head while the base branch only moves
	/// forward from that base, so the lines are kept only when the recorded
	/// base's merge base is the comparison base, its `ahead_by` is the commit
	/// count GitHub reports for the pull request (`aReportedCommits`, read
	/// before and again after these answers), and the recorded base is an
	/// ancestor of the tip the base branch resolved. The caller confirms the
	/// pull request, its recorded base and head unchanged after the answers.
	[[nodiscard]] auto left_lines_numbered_in_comparison_base(
		const application::review_mutation_target_binding& aTarget,
		const merge_base_observation&                      aBranch,
		const std::optional<merge_base_observation>&       aRecorded,
		const std::optional<merge_base_observation>&       aAncestry,
		const std::optional<std::uint64_t>&                aReportedCommits) noexcept -> bool;

	[[nodiscard]] auto parse_target_observation(
		const review_mutation_wire_response&               aResponse,
		const application::review_mutation_target_binding& aExpected)
		-> review_mutation_parse_result<review_mutation_target_observation>;
	/// \brief [[BPR-1572]]. The pull request a witnessed write is bound to:
	/// the target of a review comment, a reply, a review or a tour write.
	/// None for a read or an unwitnessed write.
	[[nodiscard]] auto written_target(const review_mutation_wire_request& aRequest)
		-> std::optional<application::review_mutation_target_binding>;
	/// \brief [[BPR-1572]]. Whether the answer is the expected pull request in
	/// every respect `parse_target_observation` checks except its recorded
	/// base, which GitHub has replaced: the target moving, as opposed to a
	/// malformed answer or another pull request.
	[[nodiscard]] auto target_recorded_base_moved(
		const review_mutation_wire_response&               aResponse,
		const application::review_mutation_target_binding& aExpected) -> bool;
	[[nodiscard]] auto parse_viewer_observation(
		const review_mutation_wire_response&                aResponse,
		const application::review_mutation_acting_identity& aExpected)
		-> review_mutation_parse_result<review_mutation_viewer_observation>;
	[[nodiscard]] auto parse_review_comment_response(
		const review_mutation_wire_response&        aResponse,
		const application::review_mutation_request& aExpected)
		-> review_mutation_parse_result<review_mutation_comment_observation>;
	/// \brief Accepts only the exact submitted review, author, summary and target.
	[[nodiscard]] auto parse_review_submission_response(
		const review_mutation_wire_response& aResponse,
		const review_submission_request&     aExpected)
		-> review_mutation_parse_result<review_submission_observation>;
	/// \brief Reduces a reconciliation answer to every comment's projection
	/// and the exact receipts among them.
	///
	/// \details Dispatches on the request: the REST comment list for a root
	/// comment, the ObserveThreadComments envelope for a reply
	/// ([[BPR-0896]]). In the thread answer a comment that is not ours is
	/// free to be outdated, bot-authored or without a database identity; it
	/// is projected and simply not an exact receipt.
	[[nodiscard]] auto parse_review_comment_observations(
		const review_mutation_wire_response&        aResponse,
		const application::review_mutation_request& aExpected)
		-> review_mutation_parse_result<review_mutation_server_reconciliation>;

	/// \brief [[BPR-1345]] [[BPR-1367]]. One comment of the pull request's
	/// comment collection, with the review it belongs to. Lines are
	/// zero-based.
	///
	/// \details GitHub's list of one review's comments
	/// (`/reviews/{id}/comments`) carries no `line`, `side`, `start_line`,
	/// `start_side` or `subject_type`, pending or submitted (probed on
	/// MikeMarcin/BPR-Test#44 and #45). The collection carries them for every
	/// submitted comment, so a submitted review's lines are read here. It
	/// lists no comment of a pending review, not even to its author (#45).
	struct review_comment_collection_entry
	{
		std::uint64_t                Id = 0U;
		std::string                  NodeId;
		std::string                  WebUrl;
		std::string                  PullRequestUrl;
		std::uint64_t                Review = 0U;
		std::string                  Path;
		core::diff_side              Side = core::diff_side::right;
		std::optional<std::uint32_t> Line;
		std::optional<std::uint32_t> StartLine;
		/// The side a range starts on. GitHub allows a range from one side
		/// to the other.
		std::optional<core::diff_side> StartSide;
		std::string                    Body;
		std::string                    CommitId;
		/// [[BPR-1538]]. Where the comment was written: the commit, line and
		/// first line it was created on. GitHub keeps them when a push moves
		/// the comment or leaves it outdated, as `commit_id` and `line` are not.
		std::string                  OriginalCommitId;
		std::optional<std::uint32_t> OriginalLine;
		std::optional<std::uint32_t> OriginalStartLine;
		std::uint64_t                Author = 0U;
		std::string                  AuthorNodeId;
		std::string                  Login;
		/// A comment on a line or range, not on the file.
		bool OnLine = false;
		bool OnFile = false;
		bool Reply  = false;

		auto operator==(const review_comment_collection_entry&) const -> bool = default;
	};
	/// \brief [[BPR-1367]]. One page of the collection and whether GitHub
	/// links a next one.
	struct review_comment_collection_page
	{
		std::vector<review_comment_collection_entry> Comments;
		bool                                         HasNext = false;
	};
	/// \brief [[BPR-1345]] [[BPR-1367]]. Reads page `aPage` of the pull
	/// request's review comments. A `Link` header must name only pages of
	/// this collection on the expected API origin; `next` must be `aPage + 1`.
	/// Other people's comments are read as structure only: outdated, on a
	/// file, or a range across sides.
	[[nodiscard]] auto parse_review_comment_collection(const review_mutation_wire_response& aResponse, const application::review_mutation_target_binding& aTarget, std::uint32_t aPage = 1U)
		-> review_mutation_parse_result<review_comment_collection_page>;
	/// \brief [[BPR-1367]]. The comments of review `aExpected.Review` among
	/// `aCollection`, as a tour's comments, each held to what a tour line
	/// comment is: mine, on the expected head, on a line, not a reply, at its
	/// own pull request URL and web anchor.
	///
	/// [[BPR-2676]]. `aWhereWritten` reads the comments of a review published
	/// before, each where it was written: `original_commit_id`,
	/// `original_line` and `original_start_line`, at whatever commit that
	/// was. After a push GitHub moves such a comment to the new head and
	/// shifts its line, or leaves it outdated with no `line` (BPR-1538);
	/// where it was written never changes, and is what a published tour
	/// stop recorded.
	[[nodiscard]] auto staged_review_comments(const std::vector<review_comment_collection_entry>& aCollection, const application::staged_review_request& aExpected, bool aWhereWritten = false)
		-> review_mutation_parse_result<std::vector<application::staged_review_comment>>;

	/// \brief Rejects incomplete pagination and retains every baseline review ID.
	[[nodiscard]] auto parse_review_submission_observations(const review_mutation_wire_response& aResponse, const review_submission_request& aExpected) -> review_mutation_parse_result<review_submission_reconciliation>;

	struct github_mutation_wire_request
	{
		application::github_credential_operation_context Context;
		review_mutation_wire_request                     Wire;

		auto operator==(const github_mutation_wire_request&) const -> bool = default;
	};

	struct github_mutation_wire_success
	{
		review_mutation_wire_response Response;

		auto operator==(const github_mutation_wire_success&) const -> bool = default;
	};

	enum class github_mutation_transmission : std::uint8_t {
		definitely_not_sent,
		indeterminate,
	};

	struct github_mutation_wire_error
	{
		application::review_mutation_failure Failure = application::review_mutation_failure::unavailable;
		github_mutation_transmission         Transmission
			= github_mutation_transmission::definitely_not_sent;
		std::optional<application::github_provider_failure> ProviderFailure;
		std::uint16_t                                       HttpStatus             = 0;
		application::diagnostic_transport_failure_source    TransportFailureSource = application::diagnostic_transport_failure_source::none;

		auto operator==(const github_mutation_wire_error&) const -> bool = default;
	};

	struct github_mutation_wire_cancelled
	{
		github_mutation_transmission Transmission
			= github_mutation_transmission::definitely_not_sent;

		auto operator==(const github_mutation_wire_cancelled&) const -> bool = default;
	};

	using github_mutation_transmission_witness = std::function<bool()>;

	using github_mutation_wire_completion = std::variant<
		github_mutation_wire_success,
		github_mutation_wire_error,
		github_mutation_wire_cancelled>;

	/// \brief Observation only: fixed vocabulary and numeric status; never response prose or mutation authority.
	[[nodiscard]] auto review_comment_diagnostic(const review_mutation_wire_request& aRequest, const github_mutation_wire_completion& aCompletion) noexcept -> application::diagnostic_event;

	class github_mutation_wire_transport;
	using github_mutation_operation = std::expected<std::shared_ptr<github_mutation_wire_transport>, application::review_mutation_failure>;

	class github_mutation_wire_transport
	{
	public:
		github_mutation_wire_transport()                                      = default;
		github_mutation_wire_transport(const github_mutation_wire_transport&) = delete;
		auto operator=(const github_mutation_wire_transport&)
			-> github_mutation_wire_transport&                           = delete;
		github_mutation_wire_transport(github_mutation_wire_transport&&) = delete;
		auto operator=(github_mutation_wire_transport&&)
			-> github_mutation_wire_transport&    = delete;
		virtual ~github_mutation_wire_transport() = default;

		/// \brief Holds one immutable credential through admission, transmission and reconciliation.
		[[nodiscard]] virtual auto begin_mutation_operation(std::stop_token) -> github_mutation_operation { return std::shared_ptr<github_mutation_wire_transport>{ }; }

		[[nodiscard]] virtual auto perform_review_mutation(
			const github_mutation_wire_request&  aRequest,
			std::stop_token                      aStop,
			github_mutation_transmission_witness aWitness)
			-> github_mutation_wire_completion = 0;
	};

	/// \brief Restores a session's token-free wire after one serialized operation.
	class github_mutation_operation_scope final
	{
	public:
		github_mutation_operation_scope(github_mutation_wire_transport*& aSlot, std::stop_token aStop)
			: Slot{ aSlot }
			, Original{ aSlot }
			, Owner{ aSlot ? aSlot->begin_mutation_operation(aStop) : github_mutation_operation{ std::unexpected{ application::review_mutation_failure::unavailable } } }
		{
			if (Owner && *Owner) {
				Slot = Owner->get();
			}
		}
		github_mutation_operation_scope(const github_mutation_operation_scope&)                    = delete;
		auto operator=(const github_mutation_operation_scope&) -> github_mutation_operation_scope& = delete;
		~github_mutation_operation_scope() { Slot = Original; }
		[[nodiscard]] auto valid() const noexcept -> bool { return Owner.has_value(); }
		[[nodiscard]] auto failure() const noexcept -> application::review_mutation_failure { return Owner.error(); }

	private:
		github_mutation_wire_transport*& Slot;
		github_mutation_wire_transport*  Original;
		github_mutation_operation        Owner;
	};

	struct live_review_mutation_configuration
	{
		application::github_credential_operation_context CredentialContext;
		application::review_mutation_target_binding      Target;
		application::review_mutation_acting_identity     ActingIdentity;

		auto operator<=>(const live_review_mutation_configuration&) const = default;
	};

	[[nodiscard]] auto valid(
		const live_review_mutation_configuration& aConfiguration) noexcept -> bool;
	/// \brief [[BPR-1826]]. The configuration's identity alone, whatever the
	/// pull request's state: a closed or merged pull request's connection is
	/// admitted and performs, and each request's own compiler decides what
	/// it takes (only a thread's resolution and the reads it needs).
	[[nodiscard]] auto valid_identity(
		const live_review_mutation_configuration& aConfiguration) noexcept -> bool;

	/// \brief Selects the RFC-0022 r3 recorded contract only for its exact live identity.
	/// Each classification additionally revalidates the recorded immutable patch
	/// against the sealed source endpoint, blob, path and selected line.
	[[nodiscard]] auto recorded_off_hunk_contract(const live_review_mutation_configuration& aConfiguration)
		-> std::optional<off_hunk_unsupported_contract>;

	/// \brief Implements the production provider protocol without naming its adapter.
	///
	/// \details The concrete provider delegates to this separately linked object
	/// so hermetic tests can exercise exact production protocol logic without
	/// making the live provider reachable from a test executable.
	class review_mutation_session final
	{
	public:
		review_mutation_session(
			github_mutation_wire_transport&        aTransport,
			live_review_mutation_configuration     aConfiguration,
			application::review_mutation_transport aLease,
			std::unique_ptr<application::review_mutation_recovery_port>
														  aRecovery,
			std::optional<off_hunk_unsupported_contract>  aUnsupportedContract = std::nullopt,
			application::review_publication_lineage_port* aLineage = nullptr, std::shared_ptr<application::diagnostic_log_port> aLog = { }) noexcept;

		[[nodiscard]] auto observe_target(std::stop_token aStop = { })
			-> std::expected<core::review_mutation_target, application::review_mutation_failure>;
		[[nodiscard]] auto submit(
			const application::review_mutation_request& aRequest,
			std::stop_token                             aStop = { })
			-> std::expected<application::review_mutation_receipt, application::review_mutation_failure>;
		[[nodiscard]] auto submit_and_reconcile(
			const application::review_mutation_request& aRequest,
			std::stop_token                             aStop = { })
			-> application::review_mutation_submission;
		/// \brief Reads an existing logical journal and server identity; has no admission/POST branch.
		[[nodiscard]] auto reconcile_publication(const application::review_mutation_request&, std::stop_token = { }) -> application::review_mutation_submission;
		void               repair_pending_publications(std::stop_token = { });
		/// \brief [[BPR-0657]]. Resolves or unresolves one thread through the
		/// leased transport; idempotent on the server, so no recovery record.
		[[nodiscard]] auto resolve_thread(
			const application::review_thread_resolution_request& aRequest,
			std::stop_token                                      aStop = { })
			-> std::expected<application::review_thread_resolution_receipt, application::review_mutation_failure>;
		/// \brief [[BPR-1741]]. Adds or removes the viewer's reaction on
		/// one comment: observed first (bound to the pull request, skipped when
		/// already in the state asked), written once, and an ambiguous outcome
		/// confirmed by one read back. No recovery record: the state is the
		/// record.
		[[nodiscard]] auto set_reaction(
			const application::review_reaction_request& aRequest,
			std::stop_token                             aStop = { })
			-> std::expected<application::review_reaction_receipt, application::review_mutation_failure>;

		/// \brief [[BPR-1774]]. Replaces the pull request's description:
		/// observed first (bound to the pull request, with GitHub's body and
		/// `viewerCanUpdate`), refused as a conflict when GitHub's body is no
		/// longer the original, written once, and an ambiguous outcome
		/// confirmed by one read back. No recovery record: the body is the
		/// record.
		[[nodiscard]] auto edit_description(
			const application::review_description_request& aRequest,
			std::stop_token                                aStop = { })
			-> std::expected<application::review_description_receipt, application::review_mutation_failure>;

		/// \brief [[BPR-1775]]. Replaces one of the viewer's published
		/// comments: observed first (bound to the comment, its kind and the
		/// pull request, with GitHub's body and `viewerCanUpdate`), refused as
		/// a conflict when GitHub's body is no longer the original, written
		/// once, and an ambiguous outcome confirmed by one read back.
		[[nodiscard]] auto edit_comment(
			const application::review_comment_edit_request& aRequest,
			std::stop_token                                 aStop = { })
			-> std::expected<application::review_comment_edit_receipt, application::review_mutation_failure>;

		/// \brief [[BPR-1804]]. Searches reviewers (one read), or requests a
		/// review: observed first (bound to the pull request; nothing sent for
		/// an open request, refused for the author), written once, held to
		/// GitHub's answer listing the person, and an ambiguous outcome settled
		/// by one read back.
		[[nodiscard]] auto reviewers(
			const application::review_reviewer_request& aRequest,
			std::stop_token                             aStop = { })
			-> std::expected<application::review_reviewer_receipt, application::review_mutation_failure>;

		/// \brief [[BPR-1852]]. Changes the pull request's draft state:
		/// observed first (bound to the pull request, with `isDraft`, `state`
		/// and `viewerCanUpdate`), nothing sent when GitHub already has the
		/// state asked or the pull request is closed, written once, and an
		/// ambiguous outcome confirmed by one read back. No recovery record:
		/// the state is the record.
		[[nodiscard]] auto change_draft_state(
			const application::review_draft_state_request& aRequest,
			std::stop_token                                aStop = { })
			-> std::expected<application::review_draft_state_receipt, application::review_mutation_failure>;

		/// \brief [[BPR-2329]]. Enables or disables auto-merge as a draft-state
		/// change is made: observed first, nothing sent when GitHub already
		/// has the state asked or refuses it, written once, an ambiguous
		/// outcome confirmed by one read back.
		[[nodiscard]] auto change_auto_merge(
			const application::review_auto_merge_request& aRequest,
			std::stop_token                               aStop = { })
			-> std::expected<application::review_auto_merge_receipt, application::review_mutation_failure>;

	private:
		/// \brief [[BPR-1809]]. A removal after its read: nothing sent when
		/// GitHub has no open request for the person, the REST removal sent
		/// once, a refusal not retried, and an ambiguous outcome settled by
		/// one read back (`aObserve`) that no longer lists them.
		[[nodiscard]] auto remove_reviewer(
			const application::review_reviewer_request&                                                               aRequest,
			const core::reviewer_search_answer&                                                                       aBefore,
			const std::function<std::expected<core::reviewer_search_answer, application::review_mutation_failure>()>& aObserve,
			std::stop_token                                                                                           aStop)
			-> std::expected<application::review_reviewer_receipt, application::review_mutation_failure>;
		[[nodiscard]] auto observe_auto_merge(
			const application::review_auto_merge_request& aRequest,
			std::stop_token                               aStop)
			-> std::expected<review_auto_merge_observation, application::review_mutation_failure>;
		[[nodiscard]] auto observe_draft_state(
			const application::review_draft_state_request& aRequest,
			std::stop_token                                aStop)
			-> std::expected<review_draft_state_observation, application::review_mutation_failure>;

		[[nodiscard]] auto observe_comment(
			const application::review_comment_edit_request& aRequest,
			std::stop_token                                 aStop)
			-> std::expected<review_description_observation, application::review_mutation_failure>;

		[[nodiscard]] auto observe_reaction_subject(
			const application::review_reaction_request& aRequest,
			std::stop_token                             aStop)
			-> std::expected<review_reaction_subject_observation, application::review_mutation_failure>;

		[[nodiscard]] auto observe_description(
			const application::review_description_request& aRequest,
			std::stop_token                                aStop)
			-> std::expected<review_description_observation, application::review_mutation_failure>;

		[[nodiscard]] auto finish_lineage(const application::review_mutation_request&, application::review_mutation_submission, std::stop_token) -> application::review_mutation_submission;
		[[nodiscard]] auto submit_publication(const application::review_mutation_request& aRequest, std::stop_token aStop) -> application::review_mutation_submission;
		[[nodiscard]] auto recover_publication(const application::review_mutation_request& aRequest, const application::review_publication_recovery_record& aRecord, std::stop_token aStop) -> application::review_mutation_submission;
		[[nodiscard]] auto execute_publication_child(const application::review_mutation_request& aRequest, const application::review_publication_recovery_record& aRecord, std::stop_token aStop) -> application::review_mutation_submission;
		/// \brief Viewer, then target and head. [[BPR-1560]]: with `aLeftLine`,
		/// last the merge base GitHub numbers a LEFT line in, which must still
		/// be the one the comment was written against.
		[[nodiscard]] auto observe_exact(std::stop_token aStop, bool aLeftLine = false)
			-> std::expected<void, application::review_mutation_failure>;
		/// \brief [[BPR-0879]]. Refuses a thread outside the designated pull
		/// request before anything is written through it.
		[[nodiscard]] auto observe_thread_target(
			const application::review_thread_resolution_request& aRequest,
			std::stop_token                                      aStop)
			-> std::expected<
				review_thread_target_observation,
				application::review_mutation_failure>;
		[[nodiscard]] auto reconcile(
			const application::review_mutation_request& aRequest,
			std::stop_token                             aStop)
			-> std::expected<
				review_mutation_server_reconciliation,
				application::review_mutation_failure>;
		[[nodiscard]] auto perform(
			review_mutation_wire_request         aRequest,
			std::stop_token                      aStop,
			github_mutation_transmission_witness aWitness = { })
			-> std::expected<review_mutation_wire_response, application::review_mutation_failure>;
		/// \brief [[BPR-1736]]. The learned fact's key for a single comment on
		/// this session's server, `aVersion` its server version; none when the
		/// key is not one a fact may be kept under.
		[[nodiscard]] auto off_hunk_key(std::string aVersion) const -> std::optional<application::off_hunk_fact_key>;
		/// \brief [[BPR-1736]]. The key a publication looks the fact up by: on
		/// GitHub Enterprise Server its `installed_version`, read once per
		/// session; none when it could not be read. The first key forgets every
		/// entry kept under another server.
		[[nodiscard]] auto lookup_off_hunk_key(std::stop_token aStop) -> std::optional<application::off_hunk_fact_key>;
		/// \brief [[BPR-1736]]. The same comment bound as a file comment when
		/// the core placed it outside the diff and the profile has learned that
		/// this server refuses such a line, for a fresh attempt only; none
		/// otherwise.
		[[nodiscard]] auto learned_file_comment(const application::review_mutation_request& aRequest, std::stop_token aStop) -> std::optional<application::review_mutation_request>;
		/// \brief [[BPR-1736]]. Records what GitHub's answer to a native comment
		/// the core placed outside the diff taught, under the server version
		/// that answer names. Best effort: a fact not kept is unknown.
		void learn_off_hunk(const application::review_mutation_request& aRequest, const review_mutation_wire_response& aResponse, core::off_hunk_answer aAnswer);

		github_mutation_wire_transport*                             Transport = nullptr;
		live_review_mutation_configuration                          Configuration;
		application::review_mutation_transport                      Lease;
		std::unique_ptr<application::review_mutation_recovery_port> Recovery;
		std::mutex                                                  Mutex;
		std::optional<off_hunk_unsupported_contract>                UnsupportedContract;
		application::review_publication_capability_cache            PublicationCapabilities;
		application::review_publication_lineage_port*               Lineage = nullptr;
		std::shared_ptr<application::diagnostic_log_port>           Log;
		/// [[BPR-1735]]. The HTTP status the last `perform` error carried, 0
		/// with none; read on the serialized lane right after it.
		std::uint16_t LastErrorStatus = 0U;
		/// [[BPR-1735]]. UTC milliseconds for the answers a publication keeps.
		std::function<std::int64_t()> PublicationClock;
		/// [[BPR-1736]]. GitHub Enterprise Server's `installed_version`, once
		/// read this session, and whether it was asked; whether entries kept
		/// under another server were forgotten.
		std::optional<std::string> ServerVersion;
		bool                       ServerVersionAsked    = false;
		bool                       OtherServersForgotten = false;

	public:
		/// \brief [[BPR-1735]]. Replaces the wall clock the kept answers and
		/// the migrated records' settling read; for tests.
		void set_publication_clock(std::function<std::int64_t()> aClock) { PublicationClock = std::move(aClock); }
	};
} // namespace bpr::adapters::github::detail

#endif // BPR_SRC_ADAPTERS_GITHUB_SRC_GITHUB_MUTATION_CONTRACT_HPP
