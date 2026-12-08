#ifndef BPR_SRC_ADAPTERS_GITHUB_SRC_GITHUB_PAGED_READ_HPP
#define BPR_SRC_ADAPTERS_GITHUB_SRC_GITHUB_PAGED_READ_HPP

#include "github_anonymous_read_admission.hpp"
#include "github_host_profile.hpp"
#include "github_wire_transport.hpp"

#include "bpr/application/markdown_image_ports.hpp"
#include "bpr/application/personal_discovery_port.hpp"
#include "bpr/core/conversation_reactions.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace bpr::adapters::github::detail {
	struct github_paged_read_limits
	{
		application::github_read_limits Records;
		std::size_t                     MaximumPageBytes              = 4U * 1024U * 1024U;
		std::size_t                     MaximumAggregateResponseBytes = 64U * 1024U * 1024U;
		std::size_t                     MaximumTotalPages             = 1'024U;
		std::size_t                     MaximumPageRecords            = 100U;
		std::size_t                     MaximumCursorBytes            = 1'024U;

		auto operator<=>(const github_paged_read_limits&) const = default;
	};

	struct github_response_metadata
	{
		std::optional<std::string>                           Link;
		std::optional<application::github_rate_limit_record> RateLimit;
		std::optional<std::uint32_t>                         RetryAfterSeconds;

		auto operator<=>(const github_response_metadata&) const = default;
	};

	using github_response_metadata_result = std::expected<github_response_metadata, application::github_provider_error>;

	[[nodiscard]] auto
	parse_github_response_metadata(const wire_response& aResponse) noexcept
		-> github_response_metadata_result;

	[[nodiscard]] auto github_error_body_is_secondary_rate_limit(
		std::string_view aBody, std::size_t aMaximumBytes) noexcept -> bool;

	[[nodiscard]] auto github_graphql_error_body_is_rate_limited(
		std::string_view aBody, std::size_t aMaximumBytes) noexcept -> bool;

	struct observed_github_viewer
	{
		application::github_viewer_record    Viewer;
		application::github_rate_limit_state RateLimits;

		auto operator<=>(const observed_github_viewer&) const = default;
	};

	using observed_github_viewer_result = std::expected<observed_github_viewer, application::github_provider_error>;

	[[nodiscard]] auto normalize_observed_github_viewer(
		const wire_response&            aResponse,
		server_contract                 aServer = server_contract::github_com,
		const github_paged_read_limits& aLimits = { }) noexcept
		-> observed_github_viewer_result;

	struct github_paged_read_cancelled
	{
		auto operator<=>(const github_paged_read_cancelled&) const = default;
	};

	using github_paged_read_failure = std::variant<application::github_provider_error,
												   github_paged_read_cancelled>;

	using github_paged_read_result = std::expected<application::github_pull_request_snapshot,
												   github_paged_read_failure>;

	/// \brief An exhausted timeline; failures carry no partial records.
	struct github_timeline_read
	{
		std::vector<application::github_force_push_event> ForcePushEvents;
		application::github_rate_limit_state              RateLimits;
	};

	using github_timeline_read_result = std::expected<github_timeline_read, github_paged_read_failure>;

	/// \brief Receives only correlated HTTP response facts before payload validation.
	class github_paged_response_observer
	{
	public:
		virtual ~github_paged_response_observer()                                                = default;
		virtual void observe(read_operation aOperation, int aHttpStatus) noexcept                = 0;
		virtual void request_started(read_operation aOperation) noexcept                         = 0;
		virtual void validation_failed(application::github_read_validation aValidation) noexcept = 0;
		virtual void overview_observed(application::github_pull_request_overview_observation aObservation) noexcept
		{
			static_cast<void>(aObservation);
		}
	};

	/// \brief Reads at most ten timeline pages, 100 records each, including ignored events.
	/// \details The repository id must come from the matching accepted live snapshot.
	/// This independent read preserves the live snapshot if history is unavailable.
	[[nodiscard]] auto perform_paged_github_timeline_read(
		github_wire_transport_port&                              aTransport,
		const validated_github_host_profile&                     aProfile,
		const application::github_pull_request_provider_request& aRequest,
		core::repository_id                                      aRepository,
		std::stop_token                                          aStop,
		const github_paged_read_limits&                          aLimits        = { },
		github_provider_read_authority                           aReadAuthority = github_provider_read_authority::authenticated,
		github_paged_response_observer*                          aObserver      = nullptr) noexcept
		-> github_timeline_read_result;

	/// \brief [[BPR-1560]]. The merge base GitHub's compare named for one
	/// exact head, and the base commit it was computed against.
	struct github_merge_base_read
	{
		std::string MergeBaseOid;
		std::string BaseCommitOid;
		/// [[BPR-1572]]. `ahead_by`: the commits the head has that the base
		/// commit lacks, which for the pull request's recorded base is the
		/// commit count GitHub reports for the pull request. Absent when the
		/// answer did not say.
		std::optional<std::uint64_t>         AheadBy;
		application::github_rate_limit_state RateLimits;
	};

	/// \brief [[BPR-1560]]. What the merge-base read compares the head with:
	/// the base branch by name (an open pull request: GitHub resolves its
	/// current tip) or one exact commit.
	struct github_merge_base_basis
	{
		std::string BaseRef;
		std::string BaseOid;
	};

	using github_merge_base_read_result = std::expected<github_merge_base_read, github_paged_read_failure>;

	/// \brief [[BPR-1560]]. Asks GitHub's compare which commit the pull
	/// request's Files changed compares from: `merge_base_commit` of the
	/// basis and exactly `aHead`, the snapshot's head.
	/// \details One bounded page that carries no file list. The answer must
	/// name a full base commit (the basis commit itself when the basis is a
	/// commit) and a merge base of the head's object format, or the read
	/// fails; a failure never stands in for any base. The repository id must
	/// come from the matching accepted live snapshot.
	[[nodiscard]] auto perform_github_merge_base_read(
		github_wire_transport_port&                              aTransport,
		const validated_github_host_profile&                     aProfile,
		const application::github_pull_request_provider_request& aRequest,
		core::repository_id                                      aRepository,
		const github_merge_base_basis&                           aBasis,
		std::string_view                                         aHead,
		std::stop_token                                          aStop,
		const github_paged_read_limits&                          aLimits        = { },
		github_provider_read_authority                           aReadAuthority = github_provider_read_authority::authenticated,
		github_paged_response_observer*                          aObserver      = nullptr) noexcept
		-> github_merge_base_read_result;

	/// \brief [[BPR-1560]]. Whether the pull request GitHub describes now is
	/// the one a snapshot was read from.
	/// \brief [[BPR-1589]]. Whether the viewer is in one team, as GitHub
	/// answered: absent when the organization is not visible to this account.
	struct github_team_membership_read
	{
		std::optional<bool>                  Member;
		application::github_rate_limit_state RateLimits;
	};

	using github_team_membership_read_result = std::expected<github_team_membership_read, github_paged_read_failure>;

	/// \brief [[BPR-1589]]. Asks GitHub whether `aLogin` is in the team
	/// `aOrganization/aSlug`, in one bounded GraphQL page, under the pull
	/// request's own correlation. Signed out it sends nothing.
	[[nodiscard]] auto perform_github_team_membership_read(
		github_wire_transport_port&                              aTransport,
		const validated_github_host_profile&                     aProfile,
		const application::github_pull_request_provider_request& aRequest,
		core::repository_id                                      aRepository,
		std::string_view                                         aOrganization,
		std::string_view                                         aSlug,
		std::string_view                                         aLogin,
		std::stop_token                                          aStop,
		const github_paged_read_limits&                          aLimits        = { },
		github_provider_read_authority                           aReadAuthority = github_provider_read_authority::authenticated,
		github_paged_response_observer*                          aObserver      = nullptr) noexcept
		-> github_team_membership_read_result;

	/// \brief [[BPR-1741]]. The reactions of the comments asked about,
	/// in the order asked; a node GitHub answered null is left out.
	struct github_reaction_read
	{
		std::vector<application::github_reaction_record> Records;
		application::github_rate_limit_state             RateLimits;
	};

	using github_reaction_read_result = std::expected<github_reaction_read, github_paged_read_failure>;

	/// \brief [[BPR-1741]]. Asks GitHub for the reactions of up to
	/// `maximum_reaction_subjects_per_read` comments and reviews of the
	/// accepted pull request in one GraphQL page, bound to the repository and
	/// pull request nodes the snapshot read. Signed out it sends nothing.
	[[nodiscard]] auto perform_github_reaction_read(
		github_wire_transport_port&                              aTransport,
		const validated_github_host_profile&                     aProfile,
		const application::github_pull_request_provider_request& aRequest,
		core::repository_id                                      aRepository,
		std::string_view                                         aRepositoryNode,
		std::string_view                                         aPullRequestNode,
		const std::vector<std::string>&                          aSubjects,
		std::stop_token                                          aStop,
		const github_paged_read_limits&                          aLimits        = { },
		github_provider_read_authority                           aReadAuthority = github_provider_read_authority::authenticated,
		github_paged_response_observer*                          aObserver      = nullptr) noexcept
		-> github_reaction_read_result;

	/// \brief [[BPR-1741]]. One reaction subject's state as a GraphQL
	/// answer gives it: `viewerCanReact` and `reactionGroups` read off an
	/// object, with the groups made canonical. Shared by the read above and by
	/// the mutation contract, which reads the same selection back.
	[[nodiscard]] auto parse_reaction_summary(std::string_view aObjectJson) -> std::optional<core::reaction_summary>;

	struct github_pull_request_confirmation
	{
		bool                                 Unchanged = false;
		application::github_rate_limit_state RateLimits;
	};

	using github_pull_request_confirmation_result = std::expected<github_pull_request_confirmation, github_paged_read_failure>;

	/// \brief [[BPR-1560]]. Reads the pull request's metadata again after the
	/// merge-base read and reports whether its head, recorded base, base
	/// branch, state, changed-file count and reported commit count
	/// ([[BPR-1572]]) are still the snapshot's, which
	/// binds the snapshot's file list and the merge base to one state of the
	/// pull request.
	[[nodiscard]] auto perform_github_pull_request_confirmation(
		github_wire_transport_port&                              aTransport,
		const validated_github_host_profile&                     aProfile,
		const application::github_pull_request_provider_request& aRequest,
		const application::github_pull_request_snapshot&         aSnapshot,
		std::stop_token                                          aStop,
		const github_paged_read_limits&                          aLimits        = { },
		github_provider_read_authority                           aReadAuthority = github_provider_read_authority::authenticated,
		github_paged_response_observer*                          aObserver      = nullptr) noexcept
		-> github_pull_request_confirmation_result;

	/// \brief [[BPR-2316]]. What the freshness probe answered.
	struct github_freshness_read
	{
		core::pull_request_stamp             Stamp;
		application::github_rate_limit_state RateLimits;
	};

	using github_freshness_read_result = std::expected<github_freshness_read, github_paged_read_failure>;

	/// \brief [[BPR-2316]]. Asks GitHub for the pull request's freshness stamp
	/// in one GraphQL query: its update time, head and state, its first
	/// hundred review threads and the first hundred checks of its last
	/// commit, which are the head's only when that commit is the head (the
	/// checks are otherwise left unobserved). Signed out it sends nothing.
	[[nodiscard]] auto perform_github_pull_request_freshness_read(
		github_wire_transport_port&                              aTransport,
		const validated_github_host_profile&                     aProfile,
		const application::github_pull_request_provider_request& aRequest,
		core::repository_id                                      aRepository,
		std::stop_token                                          aStop,
		const github_paged_read_limits&                          aLimits        = { },
		github_provider_read_authority                           aReadAuthority = github_provider_read_authority::authenticated,
		github_paged_response_observer*                          aObserver      = nullptr) noexcept
		-> github_freshness_read_result;

	/// \brief [[BPR-0988]]. What one personal discovery read found.
	struct github_personal_discovery_read
	{
		std::vector<application::personal_discovery_row> Rows;
		application::personal_discovery_completeness     Completeness = application::personal_discovery_completeness::complete;
		application::github_rate_limit_state             RateLimits;
		/// [[BPR-1680]]. A batched retained read found the server without a
		/// field Home's GraphQL query asks for, and read the REST way instead.
		bool BatchUnsupported = false;
		/// [[BPR-1874]]. A batched retained read's pull requests that failed
		/// alone while the rest were read.
		std::vector<application::personal_discovery_unread> Unread;
	};

	using github_personal_discovery_read_result = std::expected<github_personal_discovery_read, github_paged_read_failure>;

	/// \brief [[BPR-0988]]. Reads the viewer's open pull requests of one
	/// repository: one bounded search page, then up to thirty candidate
	/// rosters. Requested candidates use narrow GraphQL batches of ten, with
	/// complete REST fallback only for an unsupported schema. `aWork` receives
	/// counts even if a later page fails; no membership survives the call.
	///
	/// \details Independent of the pull request read: it issues no snapshot,
	/// file, commit, thread, comment, check, timeline or diff request. An
	/// authored row is kept only when its author is the viewer; a requested
	/// row only when its requested reviewers name the viewer as a user. A
	/// search GitHub calls incomplete, a match longer than one page, or more
	/// requested rows than the detail reads could confirm make the answer
	/// partial. Any failed request fails the whole read, which then says
	/// nothing about what is absent.
	///
	/// [[BPR-1680]]. A retained read of several pull requests asks one GraphQL
	/// query for all of them when \p aBatched, and reads the REST way, one
	/// pull request at a time, any one the query cannot answer in full and all
	/// of them when it fails other than for the whole session.
	[[nodiscard]] auto perform_personal_discovery_read(
		github_wire_transport_port&                    aTransport,
		const validated_github_host_profile&           aProfile,
		const application::personal_discovery_request& aRequest,
		std::stop_token                                aStop,
		const github_paged_read_limits&                aLimits  = { },
		bool                                           aBatched = true,
		core::discovery_work*                          aWork    = nullptr) noexcept
		-> github_personal_discovery_read_result;

	struct github_markdown_image_resolution
	{
		std::vector<application::markdown_image_resolved_body> Bodies;
		application::github_rate_limit_state                   RateLimits;
	};

	using github_markdown_image_resolution_result = std::expected<github_markdown_image_resolution, github_paged_read_failure>;

	/// \brief RFC-BPR-0084. One bounded GraphQL read of the bodies' rendered HTML.
	/// \details The answer must name the accepted repository and pull request
	/// and answer every requested node in order with its exact identity; a
	/// deleted body answers null and serves nothing. Each `bodyHTML` is read
	/// through `core::served_markdown_images` and never leaves this adapter.
	[[nodiscard]] auto perform_markdown_image_resolution(
		github_wire_transport_port&                           aTransport,
		const validated_github_host_profile&                  aProfile,
		const application::markdown_image_resolution_request& aRequest,
		std::stop_token                                       aStop,
		const github_paged_read_limits&                       aLimits = { }) noexcept
		-> github_markdown_image_resolution_result;

	[[nodiscard]] auto perform_paged_github_read(
		github_wire_transport_port&                              aTransport,
		const validated_github_host_profile&                     aProfile,
		const application::github_pull_request_provider_request& aRequest,
		core::provider_snapshot_id                               aSnapshot,
		std::stop_token                                          aStop,
		const github_paged_read_limits&                          aLimits = { },
		github_provider_read_authority                           aReadAuthority
		= github_provider_read_authority::authenticated,
		github_paged_response_observer* aObserver = nullptr) noexcept
		-> github_paged_read_result;
}

#endif // BPR_SRC_ADAPTERS_GITHUB_SRC_GITHUB_PAGED_READ_HPP
