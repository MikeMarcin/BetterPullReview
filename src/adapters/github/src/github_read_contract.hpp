#ifndef BPR_SRC_ADAPTERS_GITHUB_SRC_GITHUB_READ_CONTRACT_HPP
#define BPR_SRC_ADAPTERS_GITHUB_SRC_GITHUB_READ_CONTRACT_HPP

#include "bpr/application/github_read_model.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bpr::adapters::github::detail {
	/// The REST repository's full_name, when it identifies a usable GitHub repository.
	[[nodiscard]] inline auto read_repository_locator(const std::string_view aFullName) -> std::optional<core::repository_locator>
	{
		const auto slash = aFullName.find('/');
		if (slash == std::string_view::npos) {
			return std::nullopt;
		}
		auto locator = core::repository_locator{ std::string{ aFullName.substr(0, slash) }, std::string{ aFullName.substr(slash + 1U) } };
		return core::valid(locator) ? std::optional{ std::move(locator) } : std::nullopt;
	}

	enum class server_contract : std::uint8_t {
		github_com,
		ghes_3_18,
	};

	enum class read_operation : std::uint8_t {
		get_viewer_identity,
		get_repository,
		get_pull_request,
		list_pull_request_files,
		list_pull_request_commits,
		list_reviews,
		list_review_threads,
		list_issue_comments,
		list_checks,
		list_commit_statuses,
		search_pull_requests,
		list_review_comments,
		list_pull_request_timeline,
		/// [[BPR-0988]]. Personal discovery: open pull requests of one
		/// repository authored by, or with a review requested of, one login.
		search_personal_pull_requests,
		/// [[BPR-0988]]. The users and teams a pull request still awaits.
		list_requested_reviewers,
		list_review_requests,
		get_merge_assessment,
		list_branch_rules,
		get_branch_protection,
		/// RFC-BPR-0084. GitHub's rendered HTML of the accepted pull request's bodies.
		resolve_body_images,
		/// [[BPR-1560]]. The merge base GitHub names for the pull request's
		/// head and its base branch (REST compare, `merge_base_commit`): the
		/// commit GitHub's Files changed compares from.
		get_merge_base,
		/// [[BPR-1589]]. Whether the viewer is in a team a review was requested
		/// from (GraphQL `organization.team.members(query:)`): the role says
		/// "your team" only when GitHub says so.
		get_team_membership,
		/// [[BPR-1680]]. Home's metadata, submitted reviews and waiting summary
		/// of several pull requests of one repository in one GraphQL query,
		/// each pull request an alias.
		list_home_pull_requests,
		/// [[BPR-1741]]. The reactions of the accepted pull request's
		/// comments and reviews, by GraphQL node (`nodes(ids:)`), bound to the
		/// pull request like `resolve_body_images`.
		list_reactions,
		/// [[BPR-1770]]. Identity and paginated direct-user review membership only.
		list_home_review_membership,
		/// [[BPR-1850]]. The viewer's participating notification threads
		/// (REST `GET /notifications`), conditional on `IfModifiedSince`.
		list_notifications,
		/// [[BPR-2316]]. The pull request's freshness stamp in one small
		/// GraphQL query (its update time, head, state, first hundred review
		/// threads and the head's first hundred checks), asked before a
		/// return reads the whole pull request again.
		get_pull_request_freshness,
		/// RFC-BPR-0138 ([[BPR-2552]]). The babysat pull requests of one
		/// account, across repositories, in one GraphQL query: each an alias
		/// with its checks, whether each is required, the base branch head's
		/// checks, its reviews, comments and conversations.
		list_babysat_pull_requests,
	};

	/// \brief How many comments one `list_reactions` page asks about.
	inline constexpr std::size_t maximum_reaction_subjects_per_read = 50U;

	/// \brief Names the ten operations the recorded contract manifest holds.
	///
	/// \details This is the recorded authenticated wire shape and its exact
	/// order: a contract fixture manifest is checked against it entry by
	/// entry, so the catalog is a recording contract rather than the set of
	/// operations the adapter can compile. `all_read_operations` is the
	/// latter. Adding an operation here changes what every recorded manifest
	/// must contain; adding one there does not.
	inline constexpr std::array<read_operation, 10> read_operation_catalog{
		read_operation::get_viewer_identity,
		read_operation::get_repository,
		read_operation::get_pull_request,
		read_operation::list_pull_request_files,
		read_operation::list_pull_request_commits,
		read_operation::list_reviews,
		read_operation::list_review_threads,
		read_operation::list_issue_comments,
		read_operation::list_checks,
		read_operation::search_pull_requests,
	};

	/// \brief Names every read operation the contract compiles.
	///
	/// \details `list_review_comments` is the REST inline review-comment read
	/// RFC-BPR-0017 needs, and it is deliberately outside the recorded
	/// manifest catalog above: the authenticated read never issues it, so the
	/// authenticated recording stays at ten interactions. The two personal
	/// discovery reads ([[BPR-0988]]) are outside it for the same reason: they
	/// are not part of a pull request snapshot. Route, admission, and name
	/// lookups work from this array so a compiled operation cannot be unknown
	/// to them. The merge-base read ([[BPR-1560]]) is outside the manifest
	/// like the timeline: it is an independent read after the snapshot, bound
	/// to the snapshot's own head. The freshness probe ([[BPR-2316]]) is
	/// outside it too: it is asked between snapshots, never inside one.
	inline constexpr std::array<read_operation, 28> all_read_operations{
		read_operation::get_viewer_identity,
		read_operation::get_repository,
		read_operation::get_pull_request,
		read_operation::list_pull_request_files,
		read_operation::list_pull_request_commits,
		read_operation::list_reviews,
		read_operation::list_review_threads,
		read_operation::list_issue_comments,
		read_operation::list_checks,
		read_operation::search_pull_requests,
		read_operation::list_review_comments,
		read_operation::list_pull_request_timeline,
		read_operation::search_personal_pull_requests,
		read_operation::list_requested_reviewers,
		read_operation::list_commit_statuses,
		read_operation::list_review_requests,
		read_operation::get_merge_assessment,
		read_operation::list_branch_rules,
		read_operation::get_branch_protection,
		read_operation::resolve_body_images,
		read_operation::get_merge_base,
		read_operation::get_team_membership,
		read_operation::list_home_pull_requests,
		read_operation::list_reactions,
		read_operation::list_home_review_membership,
		read_operation::list_notifications,
		read_operation::get_pull_request_freshness,
		read_operation::list_babysat_pull_requests,
	};

	/// \brief Names the baseline snapshot operations a signed-out public read issues.
	///
	/// \details The independent timeline read is admitted separately and can fail
	/// without erasing this snapshot. The other two absent operations are absent for
	/// different reasons that RFC-BPR-0017 requires to stay distinguishable:
	/// viewer identity has no anonymous answer and the GraphQL operation is
	/// served only to an authenticated caller.
	inline constexpr std::array<read_operation, 9> anonymous_read_operations{
		read_operation::get_repository,
		read_operation::get_pull_request,
		read_operation::list_pull_request_files,
		read_operation::list_pull_request_commits,
		read_operation::list_reviews,
		read_operation::list_review_comments,
		read_operation::list_issue_comments,
		read_operation::list_checks,
		read_operation::search_pull_requests,
	};

	/// \brief The closed set of authenticated compiled GraphQL read operations.
	[[nodiscard]] constexpr auto graphql_read(const read_operation aOperation) noexcept -> bool
	{
		return aOperation == read_operation::list_review_threads || aOperation == read_operation::list_review_requests || aOperation == read_operation::get_merge_assessment
			|| aOperation == read_operation::resolve_body_images || aOperation == read_operation::get_team_membership
			|| aOperation == read_operation::list_home_review_membership || aOperation == read_operation::list_home_pull_requests || aOperation == read_operation::list_reactions
			|| aOperation == read_operation::get_pull_request_freshness
			|| aOperation == read_operation::list_babysat_pull_requests;
	}

	enum class http_method : std::uint8_t {
		get,
		post,
		put,
		patch,
		delete_,
	};

	[[nodiscard]] constexpr auto parse_recorded_http_method(
		const std::string_view aMethod) noexcept -> std::optional<http_method>
	{
		if (aMethod == "GET") {
			return http_method::get;
		}
		if (aMethod == "POST") {
			return http_method::post;
		}
		return std::nullopt;
	}

	struct http_header
	{
		std::string Name;
		std::string Value;

		auto operator==(const http_header&) const -> bool = default;
	};

	enum class github_graphql_page_kind : std::uint8_t {
		initial,
		files,
		threads,
		comments,
	};

	struct github_graphql_page_request
	{
		github_graphql_page_kind       Kind = github_graphql_page_kind::initial;
		application::github_read_shape Shape;
		std::string                    AfterCursor;
		std::string                    ThreadId;

		auto operator==(const github_graphql_page_request&) const -> bool = default;
	};

	struct semantic_read_request
	{
		server_contract Server    = server_contract::github_com;
		read_operation  Operation = read_operation::get_viewer_identity;
		std::string     Owner;
		std::string     Repository;
		std::uint32_t   PullRequestNumber = 0;
		std::string     HeadOid;
		/// [[BPR-1560]]. The commit the merge-base read compares with
		/// `HeadOid` when it does not name the base branch in `BranchRef`;
		/// empty for every other operation.
		std::string                                BaseOid;
		std::string                                SearchTerms;
		std::string                                BranchRef, ReviewCursor;
		std::uint32_t                              Page = 1;
		std::optional<github_graphql_page_request> GraphqlPage;
		/// RFC-BPR-0084. The body nodes `resolve_body_images` asks for; empty otherwise.
		std::vector<std::string> Nodes;
		/// [[BPR-1589]]. The team (`Organization`, `Team` slug) and the login
		/// `get_team_membership` asks about; empty for every other operation.
		std::string Organization, Team, Login;
		/// [[BPR-1680]]. `search_personal_pull_requests` only: the saved
		/// repositories, `owner/name`, the one search names after `Owner` and
		/// `Repository`, in order; empty for one repository and every other
		/// operation.
		std::vector<std::string> SearchRepositories;
		/// [[BPR-1680]]. `list_home_pull_requests` only: the pull requests of
		/// `Owner`/`Repository` one query reads, ascending, at most the core's
		/// batch bound; empty for every other operation.
		std::vector<std::uint32_t> PullRequestNumbers;
		/// [[RFC-BPR-0098]]. `list_home_pull_requests` only: those of
		/// `PullRequestNumbers` the viewer authored, ascending, whose last
		/// `core::maximum_queue_review_threads` review threads are read too;
		/// empty for none and for every other operation.
		std::vector<std::uint32_t> AuthoredPullRequestNumbers;
		/// [[BPR-1850]]. `list_notifications` only: the `Last-Modified` of the
		/// previous answer, sent as `If-Modified-Since`; empty for none and for
		/// every other operation.
		std::string IfModifiedSince;
		/// RFC-BPR-0138. `list_babysat_pull_requests` only: the pull requests
		/// one query reads, `owner/name` and number each, sorted and unique,
		/// at most `core::maximum_babysat_pull_requests`; empty for every
		/// other operation.
		std::vector<std::pair<std::string, std::uint32_t>> BabysatPullRequests;
		/// RFC-BPR-0138. `list_babysat_pull_requests` only: leave out what an
		/// older server refuses (whether a check is required, and the base
		/// branch head's checks), which are then unknown.
		bool BabysatPlain = false;

		auto operator==(const semantic_read_request&) const -> bool = default;
	};

	struct wire_request
	{
		semantic_read_request    Semantic;
		server_contract          Server    = server_contract::github_com;
		read_operation           Operation = read_operation::get_viewer_identity;
		http_method              Method    = http_method::get;
		std::string              Path;
		std::string              Query;
		std::vector<http_header> Headers;
		std::string              Body;

		auto operator==(const wire_request&) const -> bool = default;
	};

	enum class page_completeness : std::uint8_t {
		unknown,
		complete,
		has_next_page,
	};

	struct wire_response
	{
		int                      Status = 0;
		std::vector<http_header> Headers;
		std::string              Body;
		page_completeness        Completeness = page_completeness::unknown;

		auto operator==(const wire_response&) const -> bool = default;
	};

	enum class contract_failure_code : std::uint8_t {
		unsupported_server_contract,
		unsupported_operation,
		mutation_operation,
		invalid_repository,
		invalid_pull_request_number,
		invalid_commit_oid,
		invalid_search_terms,
		invalid_page,
		unsafe_header,
		unexpected_operation,
		unexpected_method,
		unexpected_path,
		unexpected_query,
		unexpected_headers,
		unexpected_body,
		recording_exhausted,
		invalid_response_status,
		invalid_response_headers,
		malformed_response,
		unexpected_response_shape,
		unexpected_response_fields,
		identity_mismatch,
		duplicate_identity,
		response_limit,
	};

	struct contract_failure
	{
		contract_failure_code Code = contract_failure_code::unsupported_operation;
	};

	using request_result   = std::expected<wire_request, contract_failure>;
	using response_result  = std::expected<wire_response, contract_failure>;
	using operation_result = std::expected<read_operation, contract_failure>;

	[[nodiscard]] auto operation_name(read_operation aOperation) noexcept
		-> std::string_view;

	[[nodiscard]] auto read_operation_from_name(std::string_view aName) noexcept
		-> operation_result;

	[[nodiscard]] auto compile_read_request(
		const semantic_read_request& aRequest) -> request_result;

	[[nodiscard]] auto validate_outbound_read_request(
		const wire_request& aRequest) -> std::expected<void, contract_failure>;

	[[nodiscard]] auto validate_strict_fixture_response(
		read_operation       aOperation,
		const wire_response& aResponse) -> std::expected<void, contract_failure>;

	class github_transport
	{
	public:
		github_transport()                                           = default;
		github_transport(const github_transport&)                    = delete;
		auto operator=(const github_transport&) -> github_transport& = delete;
		github_transport(github_transport&&)                         = delete;
		auto operator=(github_transport&&) -> github_transport&      = delete;
		virtual ~github_transport()                                  = default;

		[[nodiscard]] virtual auto perform(const wire_request& aRequest)
			-> response_result = 0;
	};

	struct recorded_exchange
	{
		wire_request  Request;
		wire_response Response;
	};

	struct operation_response
	{
		read_operation Operation = read_operation::get_viewer_identity;
		wire_response  Response;
	};

	struct github_read_normalization_context
	{
		server_contract                      Server = server_contract::github_com;
		core::github_session_request_context SessionRequest;
		core::pull_request_request_context   PullRequestRequest;
		core::host_profile_id                Profile;
		core::git_host_id                    Host;
		core::github_account_id              Account;
		core::repository_id                  Repository;
		core::pull_request_id                PullRequest;
		core::provider_snapshot_id           Snapshot;
		core::capability_revision            CapabilityRevision;
		core::github_capabilities            Capabilities;
		application::github_rate_limit_state RateLimits;
		application::github_read_limits      Limits;
		std::string                          SearchTerms = "is:open";
	};

	struct normalized_github_read
	{
		application::github_session_read_model    Session;
		application::github_pull_request_snapshot PullRequest;

		auto operator<=>(const normalized_github_read&) const = default;
	};

	using normalized_read_result = std::expected<normalized_github_read, contract_failure>;

	/// \brief Describes the operations and shape one normalized read admits.
	///
	/// \details The normalizer used to iterate the whole recorded catalog and
	/// hardcode an all-true read shape, which made it unusable for any
	/// profile that reaches fewer operations with fewer capabilities. The
	/// admitted set and the shape are now one record the caller supplies, and
	/// the response count is checked against that set rather than against the
	/// catalog. `Viewer` answers the one question the operation set cannot:
	/// when the viewer-identity operation is not admitted there is no `/user`
	/// document to build a viewer from, so the caller states the viewer the
	/// profile is bound to instead of the normalizer inventing one.
	struct github_read_admission
	{
		std::span<const read_operation> Operations = read_operation_catalog;
		application::github_read_shape  Shape{
			.ReviewThreads       = true,
			.ViewedFileState     = true,
			.ResolvePermission   = true,
			.UnresolvePermission = true,
			.ReplyPermission     = true,
			.ConversationLock    = true,
		};
		std::optional<application::github_viewer_record> Viewer;
	};

	/// \brief Yields the admission the recorded authenticated contract uses.
	[[nodiscard]] auto authenticated_read_admission() -> github_read_admission;

	/// \brief Yields the admission a signed-out public read uses.
	///
	/// \details The nine credential-free operations and an all-false shape.
	/// Viewer identity and the GraphQL operation are absent because an
	/// anonymous authority refuses them before a request exists, so nothing
	/// here can issue them.
	[[nodiscard]] auto anonymous_read_admission(
		const application::github_viewer_record& aViewer)
		-> github_read_admission;

	class github_transport;

	[[nodiscard]] auto normalize_github_read(
		const github_read_normalization_context& aContext,
		std::span<const operation_response>      aResponses,
		const github_read_admission&             aAdmission
		= authenticated_read_admission()) -> normalized_read_result;

	[[nodiscard]] auto perform_normalized_github_read(
		github_transport&                        aTransport,
		const github_read_normalization_context& aContext,
		const github_read_admission&             aAdmission
		= authenticated_read_admission()) -> normalized_read_result;

	class strict_recorded_transport final : public github_transport
	{
	public:
		explicit strict_recorded_transport(
			std::vector<recorded_exchange> aExchanges);

		[[nodiscard]] auto perform(const wire_request& aRequest)
			-> response_result override;

		[[nodiscard]] auto perform_refresh(const wire_request& aRequest) -> response_result;

		[[nodiscard]] auto consumed_all() const noexcept -> bool;

		// Restarts the script at its first exchange. A recording describes one
		// session's traffic; a course that establishes a second session sends
		// the same requests again, and the answers are the same answers. The
		// cursor is the only state a replay has, so this is the whole of it.
		void rewind() noexcept;
		/// \brief [[BPR-0657]]. Moves the cursor forward to the next recorded
		/// exchange of one operation, or to the end when there is none: a
		/// fixture replaying its script for a refresh starts where the
		/// refresh starts.
		void skip_until(read_operation aOperation) noexcept;

	private:
		[[nodiscard]] auto             perform_ordered(const wire_request& aRequest, bool aRefresh) -> response_result;
		std::optional<std::size_t>     ConversationFirst;
		std::vector<recorded_exchange> Exchanges;
		std::size_t                    NextExchange = 0;
	};
}

#endif // BPR_SRC_ADAPTERS_GITHUB_SRC_GITHUB_READ_CONTRACT_HPP
