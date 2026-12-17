#include "bpr/application/github_window_read_host.hpp"

#include "bpr/application/device_authorization_application_host.hpp"
#include "bpr/application/feedback_sources.hpp"
#include "bpr/application/github_read_admission.hpp"
#include "bpr/application/pull_request_freshness.hpp"
#include "bpr/application/pull_request_link_location.hpp"
#include "bpr/application/setup_destination_projection.hpp"
#include "bpr/core/anonymous_read_policy.hpp"
#include "bpr/core/sha256.hpp"
#include "git_smart_authority_lease.hpp"
#include "github_projection_mapping.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <expected>
#include <limits>
#include <mutex>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

namespace bpr::application {
	auto object_loading_for(const std::optional<accepted_pull_request_shape>& aShape) noexcept
		-> pull_request_object_loading
	{
		const auto limits = github_read_limits{ };
		// [[BPR-2291]]. A complete closure is the repository's whole history.
		// Past the size a whole-history fetch may be, the review loads the
		// base and head trees and the blobs of the files it opens instead,
		// whatever its counts say: a complete clone would never finish.
		if (complete_closure_too_large(aShape)) {
			return pull_request_object_loading::selected_objects;
		}
		if (!aShape || !aShape->ReportedCommitCount
			|| aShape->FileCount > limits.MaximumFiles
			|| aShape->ReturnedCommitCount > limits.MaximumCommits
			|| std::min(*aShape->ReportedCommitCount, limits.MaximumCommits) != aShape->ReturnedCommitCount) {
			return pull_request_object_loading::complete;
		}
		// PR counts do not bound the repository's trees, blobs or ancestors.
		// Even a one-file change can exceed the complete-clone budget. The
		// epoch host still requires a sparse-capable lease and exact selected
		// tree/blob evidence before it can acquire missing material.
		return pull_request_object_loading::selected_objects;
	}

	namespace {
		// Review file and comment lists are read in pages of 100. When the
		// first projection needs more than one page's worth of rows, give
		// input a turn before starting its independent Git composition.
		constexpr std::size_t review_page_records = 100U;

		void append_u64(std::vector<std::uint8_t>& aBytes,
						const std::uint64_t        aValue)
		{
			for (std::size_t shift = 8U; shift != 0U; --shift) {
				aBytes.push_back(
					static_cast<std::uint8_t>(aValue >> ((shift - 1U) * 8U)));
			}
		}

		void append_text(std::vector<std::uint8_t>& aBytes,
						 const std::string_view     aValue)
		{
			append_u64(aBytes, aValue.size());
			aBytes.insert(aBytes.end(), aValue.begin(), aValue.end());
		}

		[[nodiscard]] auto host_authority_fingerprint(
			const github_profile_authority& aProfile)
			-> core::host_authority_fingerprint
		{
			auto bytes = std::vector<std::uint8_t>{ };
			bytes.reserve(128U + aProfile.Hostname.value().size());
			append_text(bytes, "BetterPullReview/github-host-authority/v1");
			append_u64(bytes, aProfile.Profile.value());
			append_u64(bytes, aProfile.ProfileRevision.value());
			append_u64(bytes, aProfile.Host.value());
			append_text(bytes, aProfile.Hostname.value());
			append_u64(bytes, static_cast<std::uint8_t>(aProfile.ServerContract));
			append_u64(bytes, static_cast<std::uint8_t>(aProfile.Authentication));
			append_u64(bytes, aProfile.ProbeContractRevision.value());
			return core::host_authority_fingerprint{ core::sha256(bytes) };
		}

		[[nodiscard]] auto base_branch_identity(
			const core::repository_id  aRepository,
			const git_base_branch_ref& aRef) -> core::base_branch_id
		{
			auto bytes = std::vector<std::uint8_t>{ };
			bytes.reserve(96U + aRef.view().size());
			append_text(bytes, "BetterPullReview/base-branch/v1");
			append_u64(bytes, aRepository.value());
			append_text(bytes, aRef.view());
			return core::base_branch_id{ core::sha256(bytes) };
		}

		[[nodiscard]] constexpr auto epoch_review_state(
			const github_review_state aState) noexcept
			-> std::optional<core::github_review_state>
		{
			switch (aState) {
			case github_review_state::pending:
				return core::github_review_state::pending;
			case github_review_state::approved:
				return core::github_review_state::approved;
			case github_review_state::changes_requested:
				return core::github_review_state::changes_requested;
			case github_review_state::commented:
				return core::github_review_state::commented;
			case github_review_state::dismissed:
				return core::github_review_state::dismissed;
			case github_review_state::uninitialized:
				return std::nullopt;
			}
			return std::nullopt;
		}

		[[nodiscard]] constexpr auto
		retryable(const github_provider_error& aError) noexcept -> bool
		{
			if (!valid(aError)
				|| (aError.RetryAfterSeconds.has_value()
					&& *aError.RetryAfterSeconds != 0U)
				|| is_limited(aError.RateLimits)) {
				return false;
			}
			return aError.Failure == github_provider_failure::network
				|| aError.Failure == github_provider_failure::timeout
				|| aError.Failure == github_provider_failure::unavailable;
		}

		[[nodiscard]] constexpr auto
		mapped_failure(const github_provider_failure aFailure) noexcept
			-> core::github_failure
		{
			switch (aFailure) {
			case github_provider_failure::authentication:
				return core::github_failure::authentication;
			case github_provider_failure::permission:
				return core::github_failure::permission;
			case github_provider_failure::network:
			case github_provider_failure::process_startup:
			case github_provider_failure::unavailable:
				return core::github_failure::network;
			case github_provider_failure::api_version:
				return core::github_failure::api_version;
			case github_provider_failure::unsupported_capability:
				return core::github_failure::capability;
			case github_provider_failure::rate_limit:
				return core::github_failure::rate_limit;
			case github_provider_failure::certificate:
				return core::github_failure::certificate;
			case github_provider_failure::redirect:
				return core::github_failure::redirect;
			case github_provider_failure::timeout:
				return core::github_failure::timeout;
			case github_provider_failure::cli_unavailable:
				return core::github_failure::cli_unavailable;
			case github_provider_failure::vault:
				return core::github_failure::vault;
			case github_provider_failure::malformed_response:
				return core::github_failure::malformed_response;
			case github_provider_failure::response_limit:
				return core::github_failure::response_too_large;
			}
			return core::github_failure::malformed_response;
		}

		/// [[BPR-2048]]. What a read that exceeded the response limits was
		/// reading when it stopped. A pull request's own page is bounded only
		/// by its changed files.
		[[nodiscard]] constexpr auto response_limit_of(const std::optional<diagnostic_paged_operation> aOperation) noexcept
			-> core::github_response_limit
		{
			if (!aOperation) {
				return core::github_response_limit::unknown;
			}
			switch (*aOperation) {
			case diagnostic_paged_operation::get_pull_request:
			case diagnostic_paged_operation::list_pull_request_files:     return core::github_response_limit::files;
			case diagnostic_paged_operation::list_pull_request_commits:   return core::github_response_limit::commits;
			case diagnostic_paged_operation::list_reviews:
			case diagnostic_paged_operation::list_review_threads:
			case diagnostic_paged_operation::list_issue_comments:
			case diagnostic_paged_operation::list_review_comments:
			case diagnostic_paged_operation::list_pull_request_timeline:  return core::github_response_limit::conversation;
			case diagnostic_paged_operation::list_checks:                 return core::github_response_limit::checks;
			case diagnostic_paged_operation::none:
			case diagnostic_paged_operation::get_viewer_identity:
			case diagnostic_paged_operation::get_repository:
			case diagnostic_paged_operation::search_pull_requests:
			case diagnostic_paged_operation::get_merge_base:
			case diagnostic_paged_operation::list_requested_reviewers:
			case diagnostic_paged_operation::list_home_pull_requests:
			case diagnostic_paged_operation::list_home_review_membership:
			case diagnostic_paged_operation::list_review_requests:        break;
			}
			return core::github_response_limit::unknown;
		}

		[[nodiscard]] constexpr auto
		valid_rate_limit_resources(const github_rate_limit_state& aState,
								   const bool                     aAllowCore,
								   const bool                     aAllowSearch,
								   const bool                     aAllowGraphql) noexcept -> bool
		{
			return valid(aState) && (aAllowCore || !aState.Core.has_value())
				&& (aAllowSearch || !aState.Search.has_value())
				&& (aAllowGraphql || !aState.Graphql.has_value());
		}

		[[nodiscard]] constexpr auto
		requires_rate_limit_observations(const github_server_contract aContract) noexcept
			-> bool
		{
			return aContract == github_server_contract::github_com_2022_11_28;
		}

		[[nodiscard]] constexpr auto valid_snapshot_rate_limits(
			const github_profile_authority&     aAuthority,
			const github_pull_request_snapshot& aSnapshot) noexcept -> bool
		{
			if (!valid(aSnapshot.RateLimits) || is_secondary_limited(aSnapshot.RateLimits)) {
				return false;
			}
			const auto usesGraphql = aSnapshot.CapabilityEvidence.ReadShape.ReviewThreads
				|| aSnapshot.CapabilityEvidence.ReadShape.ViewedFileState;
			if (aSnapshot.RateLimits.Graphql.has_value() && !usesGraphql) {
				return false;
			}
			if (!requires_rate_limit_observations(aAuthority.ServerContract)) {
				return true;
			}
			return aSnapshot.RateLimits.Core.has_value()
				&& aSnapshot.RateLimits.Search.has_value()
				&& aSnapshot.RateLimits.Graphql.has_value() == usesGraphql;
		}

		[[nodiscard]] constexpr auto
		valid_provider_error_resources(const github_provider_error& aError,
									   const bool                   aAllowCore,
									   const bool                   aAllowSearch,
									   const bool                   aAllowGraphql) noexcept -> bool
		{
			return valid(aError)
				&& valid_rate_limit_resources(
					   aError.RateLimits, aAllowCore, aAllowSearch, aAllowGraphql);
		}

		[[nodiscard]] auto projected_capability_evidence(
			const github_capability_cache_entry& aEntry) noexcept
			-> github_capability_evidence
		{
			return {
				.Capabilities    = aEntry.Capabilities,
				.Revision        = aEntry.Revision,
				.ReadShape       = aEntry.ReadShape,
				.ContractVersion = 1U,
			};
		}

		template <class T>
		auto provider_completion_request(const T& aCompletion)
		{
			return std::visit([](const auto& aValue) { return aValue.Request; }, aCompletion);
		}

		/// \brief [[BPR-2628]]. What a review mutation lease answers for in
		/// one accepted snapshot: the profile, host, account and viewer, the
		/// access mode, and the repository and pull request.
		struct review_mutation_authority
		{
			core::host_profile_id    Profile;
			core::git_host_id        Host;
			core::github_account_id  Account;
			github_actor_id          Viewer;
			core::github_access_mode Mode{ };
			core::repository_id      Repository;
			core::pull_request_id    PullRequest;

			auto operator==(const review_mutation_authority&) const -> bool = default;
		};

		[[nodiscard]] auto review_mutation_authority_of(const github_pull_request_snapshot& aSnapshot) -> review_mutation_authority
		{
			return {
				.Profile     = aSnapshot.Profile,
				.Host        = aSnapshot.Host,
				.Account     = aSnapshot.Account,
				.Viewer      = aSnapshot.Viewer.Actor,
				.Mode        = aSnapshot.Mode,
				.Repository  = aSnapshot.Repository.Repository,
				.PullRequest = aSnapshot.PullRequest.PullRequest,
			};
		}
	}
	struct github_window_read_host::implementation final : std::enable_shared_from_this<implementation>
	{
		implementation(core::bpr_window_context aWindow, core::application_session_id aSession,
					   github_pull_request_port& aReads, decision_executor& aLane, publication aPublish,
					   github_epoch_handoff_port* aEpochs, github_pull_request_port* aNonymous,
					   git_smart_transport_factory_port* aGit, diagnostic_log_port* aLog,
					   cached_review_overview_port* aOverviews, effect_executor* aCacheEffects, cached_review_source_port* aSources, std::shared_ptr<github_read_admission> aAdmission)
			: Policy{ aWindow, aSession }
			, State{ Policy.state() }
			, DiagnosticWindowSession{ aSession }
			, PullRequests{ aReads }
			, DecisionLane{ aLane }
			, Publish{ std::move(aPublish) }
			, Epochs{ aEpochs }
			, AnonymousPullRequests{ aNonymous }
			, AnonymousSmartGit{ aGit }
			, DiagnosticLog{ aLog }
			, Overviews{ aOverviews }
			, CacheEffects{ aCacheEffects }
			, Sources{ aSources }
			, Admission{ aAdmission ? std::move(aAdmission) : std::make_shared<github_read_admission>() }
		{ }
		void record_pull_request(const diagnostic_outcome aOutcome, const core::request_id aRequest,
								 const std::optional<core::github_failure>         aFailure            = std::nullopt,
								 const std::optional<github_read_validation_error> aValidation         = std::nullopt,
								 const std::optional<diagnostic_paged_operation>   aLastOperation      = std::nullopt,
								 const std::optional<github_read_validation_error> aRelationshipDetail = std::nullopt,
								 const github_provider_error*                      aProviderError      = nullptr) const noexcept
		{
			if (DiagnosticLog == nullptr) {
				return;
			}
			auto event = diagnostic_event{
				.Operation      = diagnostic_operation::pull_request,
				.Outcome        = aOutcome,
				.Request        = aRequest.value(),
				.WindowSession  = DiagnosticWindowSession.value(),
				.PagedOperation = aLastOperation.value_or(diagnostic_paged_operation::none),
			};
			if (aValidation) {
				event.GithubFailure = *aValidation;
				if (*aValidation == github_read_validation_error::invalid_relationship) {
					event.RelationshipDetail = aRelationshipDetail;
				}
			} else if (aFailure) {
				event.GithubFailure = *aFailure;
			}
			if (aProviderError != nullptr) {
				event.HttpStatus             = aProviderError->HttpStatus;
				event.TransportFailureSource = aProviderError->TransportFailureSource;
			}
			static_cast<void>(DiagnosticLog->record(event));
		}
		/// \brief [[BPR-2315]]. A read's started line, naming what asked for a
		/// refresh as `refresh_cause=NAME`.
		void record_started(const core::request_id aRequest) const noexcept
		{
			if (DiagnosticLog == nullptr) {
				return;
			}
			auto event = diagnostic_event{
				.Operation     = diagnostic_operation::pull_request,
				.Outcome       = diagnostic_outcome::started,
				.Request       = aRequest.value(),
				.WindowSession = DiagnosticWindowSession.value(),
			};
			const auto cause = ReadCause.has_value() ? core::name(*ReadCause) : std::string_view{ };
			if (!cause.empty() && core::refresh_cause_detail_prefix.size() + cause.size() <= event.Summary.Text.size()) {
				const auto end      = std::ranges::copy(core::refresh_cause_detail_prefix, event.Summary.Text.begin()).out;
				const auto written  = std::ranges::copy(cause, end).out;
				event.Summary.Size  = static_cast<std::uint16_t>(written - event.Summary.Text.begin());
				event.Summary.State = diagnostic_summary_state::sanitized;
			}
			static_cast<void>(DiagnosticLog->record(event));
		}
		/// \brief [[BPR-2316]]. A freshness probe's line, naming its answer as
		/// `freshness_probe=ANSWER`, under the request of the read it compared with.
		void record_freshness(const core::request_id aRequest, const core::freshness_answer aAnswer) const noexcept
		{
			if (DiagnosticLog == nullptr) {
				return;
			}
			auto event = diagnostic_event{
				.Operation     = diagnostic_operation::pull_request,
				.Outcome       = diagnostic_outcome::response_received,
				.Request       = aRequest.value(),
				.WindowSession = DiagnosticWindowSession.value(),
			};
			const auto answer = core::name(aAnswer);
			if (!answer.empty() && core::freshness_detail_prefix.size() + answer.size() <= event.Summary.Text.size()) {
				const auto end      = std::ranges::copy(core::freshness_detail_prefix, event.Summary.Text.begin()).out;
				const auto written  = std::ranges::copy(answer, end).out;
				event.Summary.Size  = static_cast<std::uint16_t>(written - event.Summary.Text.begin());
				event.Summary.State = diagnostic_summary_state::sanitized;
			}
			static_cast<void>(DiagnosticLog->record(event));
		}
		/// \brief [[BPR-1875]]. A cancelled read's line, naming why it ended.
		void record_cancelled(const core::request_id aRequest, const pull_request_cancel_cause aCause,
							  const std::optional<diagnostic_paged_operation> aLastOperation = std::nullopt) const noexcept
		{
			if (DiagnosticLog == nullptr) {
				return;
			}
			auto event = diagnostic_event{
				.Operation      = diagnostic_operation::pull_request,
				.Outcome        = diagnostic_outcome::cancelled,
				.Request        = aRequest.value(),
				.WindowSession  = DiagnosticWindowSession.value(),
				.PagedOperation = aLastOperation.value_or(diagnostic_paged_operation::none),
			};
			const auto cause = name(aCause);
			if (pull_request_cancel_detail_prefix.size() + cause.size() <= event.Summary.Text.size()) {
				const auto end      = std::ranges::copy(pull_request_cancel_detail_prefix, event.Summary.Text.begin()).out;
				const auto written  = std::ranges::copy(cause, end).out;
				event.Summary.Size  = static_cast<std::uint16_t>(written - event.Summary.Text.begin());
				event.Summary.State = diagnostic_summary_state::sanitized;
			}
			static_cast<void>(DiagnosticLog->record(event));
		}
		/// \brief [[BPR-1875]]. The cause a provider's cancelled answer names.
		[[nodiscard]] static auto cancel_cause(const github_pull_request_cancel_source aSource) noexcept -> pull_request_cancel_cause
		{
			switch (aSource) {
			case github_pull_request_cancel_source::stop_requested:   return pull_request_cancel_cause::provider_stopped;
			case github_pull_request_cancel_source::provider_closing: return pull_request_cancel_cause::provider_closing;
			case github_pull_request_cancel_source::transport:        return pull_request_cancel_cause::transport;
			}
			return pull_request_cancel_cause::transport;
		}
		bool                           is_public_preview() const { return State.AccessMode == core::github_access_mode::public_preview; }
		core::github_transition_output decide(const core::github_window_read_event& aEvent)
		{
			auto result = Policy.apply(Policy.window(), aEvent);
			if (result.Fetch) {
				result.Projection.Requests.emplace_back(*result.Fetch);
			}
			return std::move(result.Projection);
		}
		struct prepared_review_projection
		{
			github_pull_request_projection  PullRequest;
			std::unordered_set<std::string> MarkdownBodies;
		};

		[[nodiscard]] static auto prepare_review_projection(const github_pull_request_snapshot& aSnapshot)
			-> prepared_review_projection
		{
			auto prepared = prepared_review_projection{ .PullRequest = project_github_pull_request(aSnapshot) };
			prepared.MarkdownBodies.reserve(prepared.PullRequest.Conversations.size());
			for (const auto& body : prepared.PullRequest.Conversations) {
				if (!body.Deleted) {
					prepared.MarkdownBodies.insert(body.Id);
				}
			}
			return prepared;
		}
		void publish_transition(const core::github_transition_output& aOutput,
								const github_session_read_model* aSession = nullptr, const github_pull_request_snapshot* aSnapshot = nullptr,
								const bool                                       aPreserveWindowNavigation = false,
								std::optional<github_cached_overview_projection> aCached                   = std::nullopt,
								std::optional<prepared_review_projection>        aPrepared                 = std::nullopt)
		{
			if (!Publish || Closing || SuppressPublication) {
				return;
			}
			try {
				auto error                  = std::exchange(LastError, std::nullopt);
				auto presentation           = github_presentation_update{ .Transition = project_github_transition(aOutput), .PreserveWindowNavigation = aPreserveWindowNavigation };
				presentation.CachedOverview = std::move(aCached);
				if (aSession != nullptr) {
					presentation.Session = project_github_session(*aSession);
				}
				if (aSnapshot != nullptr) {
					presentation.PullRequest = project_accepted_snapshot(*aSnapshot, std::move(aPrepared));
				}
				// [[BPR-2180]]. What the first read has shown, part by part; and
				// the files it reported withdrawn once that read is gone with no
				// review to replace them (failed, cancelled or superseded).
				presentation.Loading = Policy.loading_readiness();
				if (ProvisionalFilesShown && !presentation.Loading->Files && aSnapshot == nullptr) {
					ProvisionalFilesShown         = false;
					presentation.ProvisionalFiles = std::vector<github_provisional_file>{ };
				} else if (ProvisionalFilesShown && !presentation.Loading->FirstRead) {
					ProvisionalFilesShown = false;
				}
				if (error && (error->RetryAfterSeconds || has_observations(error->RateLimits))) {
					presentation.HostDiagnostics.push_back(project_github_host_diagnostic({
						.Reason            = core::reason_for(mapped_failure(error->Failure)),
						.RetryAfterSeconds = error->RetryAfterSeconds,
						.RateLimits        = RateLimits,
						.RateLimitCause    = error->RateLimitCause,
					}));
				}
				Publish({ Policy.window(), aOutput, std::move(error), PublicPreviewRefusal, std::move(presentation) });
			} catch (...) {
				ProjectionDeliveryFailed = true;
			}
		}
		/// \brief The projection of an accepted snapshot, stamped with this
		/// window's publication, whose bodies become the ones links may open.
		[[nodiscard]] auto project_accepted_snapshot(
			const github_pull_request_snapshot&       aSnapshot,
			std::optional<prepared_review_projection> aPrepared = std::nullopt) -> github_pull_request_projection
		{
			auto prepared                        = aPrepared ? std::move(*aPrepared) : prepare_review_projection(aSnapshot);
			prepared.PullRequest.MarkdownContext = markdown_identity();
			if (AcceptedProfileAuthority) {
				prepared.PullRequest.Hostname = std::string{ AcceptedProfileAuthority->Hostname.value() };
			}
			MarkdownBodies = std::move(prepared.MarkdownBodies);
			return std::move(prepared.PullRequest);
		}
		void publish_and_execute(const core::github_transition_output& aOutput)
		{
			publish_transition(aOutput);
			if (Closing || !Session) {
				return;
			}
			for (const auto& request : aOutput.Requests) {
				if (const auto* fetch = std::get_if<core::fetch_pull_request_request>(&request)) {
					start_pull_request(fetch->Context);
				}
			}
		}
		void dispatch_core(const core::github_window_read_event& aEvent)
		{
			forget_cached_source();
			auto output = decide(aEvent);
			for (const auto& request : output.Requests) {
				const auto* fetch = std::get_if<core::fetch_pull_request_request>(&request);
				if (fetch && !fetch->Context.ExpectedRepository && !fetch->Context.ExpectedPullRequest) {
					invalidate_epoch_authority();
					revoke_review_mutation_transport();
					PreparedPreflight.reset();
					AcceptedSnapshot.reset();
				}
			}
			publish_and_execute(output);
		}
		void observe_provider_error(const github_provider_error& aError) { static_cast<void>(merge(RateLimits, aError.RateLimits)); }
		void publish_error_advisory(const github_provider_error& aError) { LastError = aError; }
		/// \brief [[BPR-1560]]. The commit the review compares from, as text:
		/// the merge base GitHub named, else the recorded base. The cached
		/// overview, retained only with a named merge base, reads its
		/// historical source at the same pair the retained epoch holds.
		[[nodiscard]] static auto comparison_base_text(const github_pull_request_snapshot& aSnapshot) -> std::string_view
		{
			return aSnapshot.MergeBaseAvailability == github_merge_base_availability::available && aSnapshot.MergeBaseOid
				? aSnapshot.MergeBaseOid->value()
				: aSnapshot.PullRequest.BaseOid.value();
		}

		[[nodiscard]] auto make_epoch_handoff(
			const github_pull_request_snapshot& aSnapshot)
			-> std::optional<accepted_pull_request_handoff>
		{
			if (!AcceptedSession || !AcceptedProfileAuthority
				|| aSnapshot.Profile != AcceptedProfileAuthority->Profile
				|| aSnapshot.Host != AcceptedProfileAuthority->Host
				|| aSnapshot.Account != AcceptedSession->Viewer.Account
				|| aSnapshot.Viewer.Actor != AcceptedSession->Viewer.Node) {
				return std::nullopt;
			}

			const auto base = core::parse_git_commit_oid(
				aSnapshot.PullRequest.BaseOid.value());
			const auto head = core::parse_git_commit_oid(
				aSnapshot.PullRequest.HeadOid.value());
			auto baseRefText = std::string{ "refs/heads/" };
			baseRefText += aSnapshot.PullRequest.BaseRef;
			const auto baseRef = parse_git_base_branch_ref(baseRefText);
			if (!base || !head || !baseRef
				|| base->algorithm() != head->algorithm()) {
				return std::nullopt;
			}
			// [[BPR-1560]]. GitHub's Files changed, and every file row this
			// review lists, compares from the merge base GitHub names for the
			// recorded base and head, not from the recorded base. Without that
			// name the recorded base is retained for comparisons between
			// updates, and Whole PR says it cannot match GitHub.
			const auto mergeBase = aSnapshot.MergeBaseAvailability == github_merge_base_availability::available && aSnapshot.MergeBaseOid
				? core::parse_git_commit_oid(aSnapshot.MergeBaseOid->value())
				: std::nullopt;
			if (mergeBase && mergeBase->algorithm() != base->algorithm()) {
				return std::nullopt;
			}

			// A signed-out read has no reader, so the handoff names no account
			// and no viewer. The zero here is the authority's discriminant,
			// not a missing value: `core::pull_request_authority` refuses a
			// public-preview authority that carries either.
			const auto anonymous = aSnapshot.Mode
				== core::github_access_mode::public_preview;
			const auto viewer        = anonymous
				? core::github_viewer_actor_id{ }
				: core::github_viewer_actor_id{ aSnapshot.Account.value() };
			auto       currentReview = std::optional<core::current_viewer_review_candidate>{ };
			for (std::size_t index = 0U; !anonymous && index < aSnapshot.Reviews.size();
				 ++index) {
				const auto& review = aSnapshot.Reviews[index];
				const auto  state  = epoch_review_state(review.State);
				const auto  commit = review.Commit
					? core::parse_git_commit_oid(review.Commit->value())
					: std::nullopt;
				if (review.DatabaseId == 0U || !review.Author || !state || !commit
					|| review.Author->Actor != aSnapshot.Viewer.Actor
					|| *state == core::github_review_state::pending
					|| commit->algorithm() != base->algorithm()
					|| index >= core::maximum_github_review_order) {
					continue;
				}
				currentReview = core::current_viewer_review_candidate{
					.Review = core::github_review_id{ review.DatabaseId },
					.Actor  = viewer,
					.Order  = core::github_review_order{
						static_cast<std::uint16_t>(index + 1U) },
					.State  = *state,
					.Commit = *commit,
				};
			}

			auto handoff = accepted_pull_request_handoff{
				.ApplicationSession = State.ApplicationSession,
				.Profile            = aSnapshot.Profile,
				.ProfileRevision    = core::github_profile_revision{
					AcceptedProfileAuthority->ProfileRevision.value() },
				.Host           = aSnapshot.Host,
				.HostAuthority  = host_authority_fingerprint(*AcceptedProfileAuthority),
				.Hostname       = AcceptedProfileAuthority->Hostname,
				.ServerContract = AcceptedProfileAuthority->ServerContract,
				.Account        = aSnapshot.Account,
				.Viewer         = viewer,
				.Repository     = aSnapshot.Repository.Repository,
				.Locator        = {
					.Owner = aSnapshot.Repository.Owner,
					.Name  = aSnapshot.Repository.Name,
				},
				.PullRequest           = aSnapshot.PullRequest.PullRequest,
				.Number                = aSnapshot.PullRequest.Number,
				.Snapshot              = aSnapshot.Snapshot,
				.IdentityGeneration    = State.IdentityGeneration,
				.PullRequestGeneration = State.PullRequestGeneration,
				.Origin                = core::pull_request_revision_origin::live,
				.ObjectFormat          = base->algorithm(),
				.BaseBranch            = base_branch_identity(aSnapshot.Repository.Repository, *baseRef),
				.BaseRef               = *baseRef,
				.Base                  = mergeBase.value_or(*base),
				.Head                  = *head,
				.Mode                  = aSnapshot.Mode,
				.CurrentViewerReview   = std::move(currentReview),
			};
			handoff.RecordedBase = *base;
			// [[BPR-1572]]. GitHub's answers disagreeing is said as such.
			handoff.BaseBasis = mergeBase                                                    ? core::comparison_base_basis::merge_base
				: aSnapshot.MergeBaseAvailability == github_merge_base_availability::refused ? core::comparison_base_basis::disputed_base
																							 : core::comparison_base_basis::recorded_base;
			handoff.Shape     = accepted_pull_request_shape{
				.FileCount           = aSnapshot.Files.size(),
				.ReturnedCommitCount = aSnapshot.Commits.size(),
				.ReportedCommitCount = aSnapshot.PullRequest.ReportedCommitCount,
				.RepositoryBytes     = aSnapshot.Repository.SizeKilobytes && *aSnapshot.Repository.SizeKilobytes <= (std::numeric_limits<std::uint64_t>::max() / 1024U)
					? std::optional{ *aSnapshot.Repository.SizeKilobytes * 1024U }
					: std::nullopt,
			};
			switch (aSnapshot.TimelineAvailability) {
			case github_timeline_availability::unavailable:
				handoff.TimelineAvailability = epoch_timeline_availability::unavailable;
				break;
			case github_timeline_availability::available:
				handoff.TimelineAvailability = epoch_timeline_availability::available;
				break;
			case github_timeline_availability::refused:
				handoff.TimelineAvailability = epoch_timeline_availability::refused;
				break;
			case github_timeline_availability::capped:
				handoff.TimelineAvailability = epoch_timeline_availability::capped;
				break;
			case github_timeline_availability::failed:
				handoff.TimelineAvailability = epoch_timeline_availability::failed;
				break;
			}
			if (aSnapshot.ForcePushEvents.size() > core::maximum_epoch_occurrence_count) {
				handoff.TimelineAvailability = epoch_timeline_availability::capped;
			}
			if (handoff.TimelineAvailability == epoch_timeline_availability::available) {
				for (const auto& event : aSnapshot.ForcePushEvents) {
					const auto eventHead = core::parse_git_commit_oid(event.AfterHeadOid);
					if (!eventHead || eventHead->algorithm() != handoff.ObjectFormat
						|| event.EventId == 0U || event.CreatedAtUnixMilliseconds <= 0) {
						handoff.ForcePushes.clear();
						handoff.TimelineAvailability = epoch_timeline_availability::failed;
						break;
					}
					handoff.ForcePushes.push_back(epoch_force_push_observation{
						.EventId              = event.EventId,
						.Head                 = *eventHead,
						.EventUtcMilliseconds = event.CreatedAtUnixMilliseconds,
					});
				}
			}

			if (anonymous) {
				// The anonymous authority reaches Git only through the
				// credential-free transport composition supplied. Without it
				// there is no repository to materialize, so the caller keeps
				// the handoff unavailable rather than sending an authority
				// that could not fetch.
				if (AnonymousSmartGit != nullptr) {
					auto state       = std::make_shared<smart_authority_state>();
					handoff.SmartGit = std::make_unique<bound_git_smart_authority>(
						authority_binding(handoff), AnonymousSmartGit, state);
				}
			} else if (dynamic_cast<git_smart_transport_factory_port*>(
						   AccountTransport.get())
					   != nullptr) {
				auto state       = std::make_shared<smart_authority_state>();
				handoff.SmartGit = std::make_unique<bound_git_smart_authority>(
					authority_binding(handoff), AccountTransport, state);
			}
			return valid(handoff) ? std::optional{ std::move(handoff) }
								  : std::nullopt;
		}

		void revoke_review_mutation_transport() noexcept
		{
			if (ReviewMutationTransport != nullptr) {
				ReviewMutationTransport->revoke();
				ReviewMutationTransport.reset();
			}
			ReviewMutationAuthority.reset();
		}

		/// \brief [[BPR-2628]]. Keeps the lease across a snapshot of the
		/// same authority; replaces it otherwise.
		///
		/// \details The lease binds the window's adopted profile, credential
		/// context and transport, which stay fixed until release revokes
		/// it. A reread of the same pull request by the same account changes
		/// none of them, and revoking there cut off every publication
		/// running across it: a tour's own comments change the pull request,
		/// so the app rereads it between the tour's steps. A publication
		/// still checks the head, target and acting identity before each
		/// write, and a moved pull request is its conflict.
		void renew_review_mutation_transport(const review_mutation_authority& aAuthority) noexcept
		{
			if (ReviewMutationTransport != nullptr && ReviewMutationTransport->active()
				&& ReviewMutationAuthority == aAuthority) {
				return;
			}
			revoke_review_mutation_transport();
			if (AccountTransport == nullptr) {
				return;
			}
			auto* const factory = dynamic_cast<review_mutation_transport_factory_port*>(
				AccountTransport.get());
			if (factory == nullptr) {
				return;
			}
			ReviewMutationTransport = factory->acquire_review_mutation_transport();
			if (ReviewMutationTransport != nullptr
				&& !ReviewMutationTransport->active()) {
				ReviewMutationTransport.reset();
			}
			if (ReviewMutationTransport != nullptr) {
				ReviewMutationAuthority = aAuthority;
			}
		}

		struct prepared_review_preflight
		{
			core::cached_review_key      Scope;
			review_preflight_observation Observation;
		};

		struct prepared_read
		{
			std::optional<github_read_validation>       Validation;
			std::optional<prepared_review_projection>   Projection;
			std::optional<prepared_review_preflight>    Preflight;
			std::optional<core::cached_review_overview> CachedOverview;
		};

		/// \brief [[BPR-2541]]. The pictures asked before this window held a
		/// pull request are asked again on a later turn, once the snapshot
		/// it accepts now has been published with its people.
		void retry_pending_avatars()
		{
			if (!Avatars) {
				return;
			}
			try {
				DecisionLane.post([weak = weak_from_this()] {
					if (auto host = weak.lock(); host && !host->Closing && host->Avatars) {
						host->Avatars->retry_pending();
					}
				});
			} catch (...) {
				// A lane that refuses the post leaves the faces their initials.
			}
		}

		void install_snapshot(github_pull_request_snapshot aSnapshot)
		{
			PendingInitialEpoch.reset();
			PreparedPreflight.reset();
			if (AcceptedSnapshot && AcceptedSnapshot->Profile == aSnapshot.Profile && AcceptedSnapshot->Host == aSnapshot.Host && AcceptedSnapshot->Account == aSnapshot.Account && AcceptedSnapshot->Mode == aSnapshot.Mode && AcceptedSnapshot->Repository.Repository == aSnapshot.Repository.Repository && AcceptedSnapshot->PullRequest.PullRequest == aSnapshot.PullRequest.PullRequest && AcceptedSnapshot->PullRequest.HeadOid == aSnapshot.PullRequest.HeadOid && AcceptedSnapshot->PullRequest.BaseOid == aSnapshot.PullRequest.BaseOid && AcceptedSnapshot->PullRequest.BaseRef == aSnapshot.PullRequest.BaseRef) {
				const auto& previous = *AcceptedSnapshot;
				if (aSnapshot.ReviewRequestsAvailability != github_observation_availability::available && !aSnapshot.ReviewRequestActorsObserved && (previous.ReviewRequestsAvailability == github_observation_availability::available || previous.ReviewRequestActorsObserved || previous.ReviewRequestsStale)) {
					aSnapshot.ReviewRequests              = previous.ReviewRequests;
					aSnapshot.ReviewRequestsStale         = true;
					aSnapshot.ReviewRequestActorsObserved = previous.ReviewRequestActorsObserved;
				}
				if (aSnapshot.Merge.Availability != github_observation_availability::available && (previous.Merge.Availability == github_observation_availability::available || previous.Merge.Stale)) {
					const auto availability      = aSnapshot.Merge.Availability;
					aSnapshot.Merge              = previous.Merge;
					aSnapshot.Merge.Availability = availability;
					aSnapshot.Merge.Stale        = true;
				}
				if (aSnapshot.BranchPolicy.RulesAvailability != github_observation_availability::available && (previous.BranchPolicy.RulesAvailability == github_observation_availability::available || previous.BranchPolicy.RulesStale)) {
					aSnapshot.BranchPolicy.Rules      = previous.BranchPolicy.Rules;
					aSnapshot.BranchPolicy.RulesStale = true;
				}
				if (aSnapshot.BranchPolicy.ProtectionAvailability != github_observation_availability::available && (previous.BranchPolicy.ProtectionAvailability == github_observation_availability::available || previous.BranchPolicy.ProtectionStale)) {
					aSnapshot.BranchPolicy.Protection      = previous.BranchPolicy.Protection;
					aSnapshot.BranchPolicy.ProtectionStale = true;
				}
				// [[BPR-1560]]. A merge base GitHub named for this same head,
				// recorded base and base branch outlives a later failed read of
				// it, so one transient failure neither hides Whole PR nor
				// appends a base-change epoch and another back. An answer that
				// proves it stale (the base branch now names another merge base,
				// or the pull request moved under the read) is never overridden.
				if (aSnapshot.MergeBaseAvailability == github_merge_base_availability::failed
					&& previous.MergeBaseAvailability == github_merge_base_availability::available) {
					aSnapshot.MergeBaseOid          = previous.MergeBaseOid;
					aSnapshot.MergeBaseTipOid       = previous.MergeBaseTipOid;
					aSnapshot.MergeBaseAvailability = github_merge_base_availability::available;
				}
			}
			AcceptedSnapshot = std::move(aSnapshot);
			if (MarkdownRevision != std::numeric_limits<std::uint64_t>::max()) {
				++MarkdownRevision;
			} else {
				MarkdownExhausted = true;
			}
			retry_pending_avatars();
			if (!is_public_preview()) {
				// Signed out there is no mutation lease to acquire.
				renew_review_mutation_transport(review_mutation_authority_of(*AcceptedSnapshot));
			}
			static_cast<void>(merge(RateLimits, AcceptedSnapshot->RateLimits));
		}

		[[nodiscard]] static auto invalidation_for(
			const accepted_pull_request_handoff& aHandoff)
			-> pull_request_authority_invalidation
		{
			return {
				.ApplicationSession = aHandoff.ApplicationSession,
				.Profile            = aHandoff.Profile,
				.ProfileRevision    = aHandoff.ProfileRevision,
				.Host               = aHandoff.Host,
				.HostAuthority      = aHandoff.HostAuthority,
				.Account            = aHandoff.Account,
				.Viewer             = aHandoff.Viewer,
				.Repository         = aHandoff.Repository,
				.PullRequest        = aHandoff.PullRequest,
				.IdentityGeneration = aHandoff.IdentityGeneration,
				.Mode               = aHandoff.Mode,
			};
		}

		void invalidate_epoch_authority() noexcept
		{
			auto pending   = std::exchange(PendingInitialEpoch, { });
			auto smart     = std::exchange(ActiveEpochSmartAuthority, { });
			auto authority = std::exchange(ActiveEpochAuthority, std::nullopt);
			// The overview may already have adopted the pending review.
			// Retire its scope even if Git never received the handoff.
			if (!authority && pending) {
				authority = invalidation_for(*pending);
			}
			if (smart) {
				smart->revoke();
			}
			if (Epochs && authority) {
				try {
					Epochs->invalidate(*authority);
				} catch (...) {
					EpochHandoffDeliveryFailed = true;
				}
			}
		}

		void accept_epoch_handoff(accepted_pull_request_handoff aHandoff) noexcept
		{
			try {
				const auto authority = invalidation_for(aHandoff);
				if (ActiveEpochAuthority && *ActiveEpochAuthority != authority) {
					invalidate_epoch_authority();
				}
				if (Closing || !AcceptedSnapshot || AcceptedSnapshot->Snapshot != aHandoff.Snapshot
					|| State.IdentityGeneration != aHandoff.IdentityGeneration) {
					return;
				}
				auto* lease               = dynamic_cast<bound_git_smart_authority*>(aHandoff.SmartGit.get());
				ActiveEpochAuthority      = authority;
				ActiveEpochSmartAuthority = lease ? lease->state() : nullptr;
				// Install the authority before calling out. A synchronous close
				// or replacement can then revoke the lease before it comes back.
				Epochs->accept(std::move(aHandoff));
			} catch (...) {
				invalidate_epoch_authority();
				EpochHandoffDeliveryFailed = true;
			}
		}

		void complete_initial_epoch_handoff(const std::shared_ptr<accepted_pull_request_handoff>& aExpected) noexcept
		{
			if (!PendingInitialEpoch || PendingInitialEpoch != aExpected) {
				return;
			}
			auto handoff = std::exchange(PendingInitialEpoch, { });
			accept_epoch_handoff(std::move(*handoff));
		}

		void deliver_epoch_handoff(
			const github_pull_request_snapshot& aSnapshot, const bool aLargeProjection) noexcept
		{
			if (Epochs == nullptr) {
				return;
			}
			EpochHandoffUnavailable = false;
			if (is_public_preview() && AnonymousSmartGit == nullptr) {
				// Composition supplied no credential-free Git authority, so
				// the signed-out mode opens no catalog and no cache session:
				// it reports the unavailable state and sends nothing. Sending
				// nothing here is the designed answer, not a delivery that
				// failed.
				invalidate_epoch_authority();
				EpochHandoffUnavailable = true;
				return;
			}
			try {
				auto handoff = make_epoch_handoff(aSnapshot);
				if (!handoff) {
					EpochHandoffDeliveryFailed = true;
					return;
				}
				// Preserve the existing order for small first reads and for
				// every later epoch, when a catalogue may already be active.
				const auto first = !std::exchange(InitialEpochAdmitted, true);
				if (!first || !aLargeProjection) {
					accept_epoch_handoff(std::move(*handoff));
					return;
				}
				// [[BPR-2317]]. Render the admitted overview and give input a
				// turn before the first Git and workbench composition. A
				// pending same-review refresh keeps this installed handoff;
				// closing or installing another snapshot retires the job.
				// [[BPR-NNNN]]. After input: queued with `post`, the handoff
				// ran right after this publication on Linux and Windows, in
				// the same event-loop turn, with no input or painting between.
				auto pending        = std::make_shared<accepted_pull_request_handoff>(std::move(*handoff));
				PendingInitialEpoch = pending;
				++Outstanding;
				try {
					DecisionLane.post_after_input([weak = weak_from_this(), pending] {
						if (auto host = weak.lock()) {
							--host->Outstanding;
							host->complete_initial_epoch_handoff(pending);
						}
					});
				} catch (...) {
					--Outstanding;
					complete_initial_epoch_handoff(pending);
				}
			} catch (...) {
				EpochHandoffDeliveryFailed = true;
			}
		}

		void start_pull_request(const core::pull_request_request_context& aContext)
		{
			// Publication can synchronously retire or replace this window's
			// scope. Only the still-pending exact request may spend transport.
			if (Closing || !Session || State.PendingPullRequest != aContext) {
				return;
			}
			record_started(aContext.Request);
			// Signed out there is no account transport to hold, and holding a
			// null one is the point rather than an omission. The credential-
			// free authority is the port itself.
			const auto anonymousRead  = is_public_preview();
			const auto transportReady = anonymousRead
				? (AnonymousPullRequests != nullptr && AccountTransport == nullptr)
				: AccountTransport != nullptr;
			if (!AcceptedSession.has_value() || !AcceptedProfileAuthority.has_value()
				|| !AcceptedCapabilityEvidence.has_value() || !transportReady
				|| aContext.Profile != AcceptedProfileAuthority->Profile
				|| aContext.Host != AcceptedProfileAuthority->Host
				|| aContext.Account != AcceptedSession->Viewer.Account
				|| aContext.Capabilities != AcceptedCapabilityEvidence->Revision
				|| AcceptedCapabilityEvidence->Authority.Account != aContext.Account) {
				record_pull_request(diagnostic_outcome::failed, aContext.Request,
									core::github_failure::malformed_response);
				dispatch_core(core::pull_request_load_failed_event{
					.Context = aContext,
					.Failure = core::github_failure::malformed_response,
				});
				return;
			}
			submit_pull_request(github_pull_request_provider_request{
				.Context               = aContext,
				.ProfileAuthority      = *AcceptedProfileAuthority,
				.Viewer                = AcceptedSession->Viewer,
				.CapabilityEvidence    = *AcceptedCapabilityEvidence,
				.AccountTransport      = AccountTransport,
				.Attempt               = github_provider_attempt{ 1U },
				.Mode                  = AcceptedSession->Mode,
				.AuthenticationSession = AcceptedSession->Mode == core::github_access_mode::authenticated
					? std::optional{ Session->ApplicationSession }
					: std::nullopt,
			});
		}

		// One request names one authority. The mode on the request selects the
		// port, so a signed-out read can never reach the authenticated
		// provider and an authenticated read can never reach the anonymous
		// one, whichever of them a caller composed.
		[[nodiscard]] auto pull_request_port_for(
			const github_pull_request_provider_request& aRequest) noexcept
			-> github_pull_request_port&
		{
			if (aRequest.Mode == core::github_access_mode::public_preview
				&& AnonymousPullRequests != nullptr) {
				return *AnonymousPullRequests;
			}
			return PullRequests;
		}

		void submit_pull_request(const github_pull_request_provider_request& aRequest)
		{
			const auto usesGraphql = aRequest.CapabilityEvidence.ReadShape.ReviewThreads || aRequest.CapabilityEvidence.ReadShape.ViewedFileState;
			if (const auto refusal = Admission->refusal(aRequest.ProfileAuthority, aRequest.Viewer, usesGraphql)) {
				PendingProvider.reset();
				++ProviderOperationToken;
				observe_provider_error(*refusal);
				publish_error_advisory(*refusal);
				record_pull_request(diagnostic_outcome::failed, aRequest.Context.Request, mapped_failure(refusal->Failure));
				dispatch_core(core::pull_request_load_failed_event{ aRequest.Context, mapped_failure(refusal->Failure) });
				return;
			}
			PendingProvider  = aRequest;
			LastProvider     = aRequest;
			ProgressSequence = 0U;
			// [[BPR-1888]]. Local Git setup can overlap the provider read. It
			// grants no authority and cannot turn a readable PR into a failure.
			if (Epochs != nullptr) {
				try {
					Epochs->prepare_runtime();
				} catch (...) {
					// The accepted handoff retains the ordinary setup/error path.
				}
			}
			const auto token = ++ProviderOperationToken;
			auto       weak  = weak_from_this();
			auto*      lane  = &DecisionLane;
			++Outstanding;
			auto once     = std::make_shared<std::atomic_bool>(false);
			auto callback = [weak, lane, token, once, digests = BodyDigests, cache = Overviews != nullptr && CacheEffects != nullptr](github_pull_request_completion aCompletion) mutable {
				if (once->exchange(true)) {
					return;
				}
				auto locked = weak.lock();
				if (!locked) {
					return;
				}
				// [[BPR-1447]]. Here, on the provider's thread, not on the
				// decision lane: the window thread then hashes no body the
				// snapshot carries a digest for. A failed digest only leaves
				// the core to hash.
				if (auto* success = std::get_if<github_pull_request_success>(&aCompletion); success != nullptr && digests != nullptr) {
					try {
						success->Snapshot.FeedbackBodyDigests = digest_feedback_bodies(success->Snapshot, *digests);
					} catch (...) {
						success->Snapshot.FeedbackBodyDigests = { };
					}
				}
				auto prepared = prepared_read{ };
				if (auto* success = std::get_if<github_pull_request_success>(&aCompletion)) {
					const auto& request  = success->Request;
					auto&       snapshot = success->Snapshot;
					snapshot.Mode        = request.Mode;
					try {
						prepared.Validation = validate(snapshot, request.Context);
						if (prepared.Validation->valid()) {
							// This projection excludes the optional merge base,
							// branch policy, merge and review request facts that
							// install_snapshot can carry from an earlier read.
							// Window markdown authority is bound after admission.
							prepared.Projection = prepare_review_projection(snapshot);
							if (request.Mode == core::github_access_mode::authenticated) {
								const auto authority = host_authority_fingerprint(request.ProfileAuthority).bytes();
								const auto scope     = core::cached_review_key{
									authority,
									snapshot.Profile,
									snapshot.Host,
									snapshot.Account,
									{ .Owner = snapshot.Repository.Owner, .Name = snapshot.Repository.Name },
									snapshot.PullRequest.Number,
								};
								prepared.Preflight.emplace(scope, observe_review_preflight(scope, snapshot));
								if (cache) {
									const auto& context     = request.Context;
									prepared.CachedOverview = prepare_cached_overview({ authority, context.Profile, context.Host, context.Account, context.Repository, context.Number }, snapshot);
								}
							}
						}
					} catch (...) { }
				}
				try {
					lane->post([weak, token, terminal = std::move(aCompletion), preparedRead = std::move(prepared)]() mutable {
						if (auto host = weak.lock()) {
							--host->Outstanding;
							host->handle_pull_request_now(token, std::move(terminal), std::move(preparedRead));
						}
					});
				} catch (...) {
					--locked->Outstanding;
					locked->ProjectionDeliveryFailed = true;
				}
			};
			try {
				pull_request_port_for(aRequest).fetch_pull_request_with_observations(aRequest, callback,
																					 progress_callback(token, aRequest.Context, once), overview_callback(token, aRequest.Context, once));
			} catch (...) {
				callback(github_pull_request_error{ .Request = aRequest,
													.Error   = { .Failure = github_provider_failure::response_limit } });
			}
		}

		[[nodiscard]] auto overview_callback(const std::uint64_t                       aToken,
											 const core::pull_request_request_context& aContext, const std::shared_ptr<std::atomic_bool>& aTerminal)
			-> github_pull_request_overview_handler
		{
			// [[BPR-1897]]. Seven observations at most: metadata, then the
			// independent files, threads, comments, checks, people and merge, once each.
			auto posted = std::make_shared<std::atomic<std::uint8_t>>(std::uint8_t{ 0U });
			return [weak = weak_from_this(), lane = &DecisionLane, aToken, aContext, aTerminal, posted, digests = BodyDigests](github_pull_request_overview_observation aObservation) {
				const auto parts = static_cast<unsigned>(aObservation.Files.has_value()) + static_cast<unsigned>(aObservation.Conversation.has_value())
					+ static_cast<unsigned>(aObservation.Discussion.has_value()) + static_cast<unsigned>(aObservation.Checks.has_value())
					+ static_cast<unsigned>(aObservation.People.has_value()) + static_cast<unsigned>(aObservation.Merge.has_value());
				if (aObservation.Context != aContext || aTerminal->load() || parts > 1U) {
					return;
				}
				auto stage = std::uint8_t{ 1U };
				if (aObservation.People) {
					stage = 32U;
				} else if (aObservation.Merge) {
					stage = 64U;
				} else if (aObservation.Checks) {
					stage = 16U;
				} else if (aObservation.Discussion) {
					stage = 8U;
				} else if (aObservation.Conversation) {
					stage = 4U;
				} else if (aObservation.Files) {
					stage = 2U;
				}
				auto prior = posted->load();
				do {
					if ((prior & stage) != 0U || (stage != 1U && (prior & 1U) == 0U)) {
						return;
					}
				} while (!posted->compare_exchange_weak(prior, static_cast<std::uint8_t>(prior | stage)));
				auto host = weak.lock();
				if (!host) {
					return;
				}
				// [[BPR-1447]]. As a completion's are: here, on the provider's
				// thread, so the window thread hashes none of these bodies.
				if (auto& conversation = aObservation.Conversation; conversation && digests != nullptr) {
					try {
						auto bodies                       = github_pull_request_snapshot{ };
						bodies.ReviewThreadsAvailability  = conversation->ReviewThreadsAvailability;
						bodies.ReviewThreads              = std::move(conversation->ReviewThreads);
						bodies.Reviews                    = std::move(conversation->Reviews);
						auto taken                        = digest_feedback_bodies(bodies, *digests);
						conversation->ReviewThreads       = std::move(bodies.ReviewThreads);
						conversation->Reviews             = std::move(bodies.Reviews);
						conversation->FeedbackBodyDigests = std::move(taken);
					} catch (...) {
						return;
					}
				}
				if (auto& discussion = aObservation.Discussion; discussion && digests != nullptr) {
					try {
						auto bodies                     = github_pull_request_snapshot{ };
						bodies.IssueComments            = std::move(discussion->IssueComments);
						auto taken                      = digest_feedback_bodies(bodies, *digests);
						discussion->IssueComments       = std::move(bodies.IssueComments);
						discussion->FeedbackBodyDigests = std::move(taken);
					} catch (...) {
						return;
					}
				}
				++host->Outstanding;
				try {
					lane->post([weak, aToken, observation = std::move(aObservation)] {
						if (auto current = weak.lock()) {
							--current->Outstanding;
							if (observation.Conversation || observation.Discussion) {
								current->publish_conversation(aToken, observation);
							} else {
								current->publish_overview(aToken, observation);
							}
						}
					});
				} catch (...) {
					--host->Outstanding;
					host->ProjectionDeliveryFailed = true;
				}
			};
		}

		void publish_overview(const std::uint64_t aToken, const github_pull_request_overview_observation& aObservation)
		{
			if (Closing || !Publish || aToken != ProviderOperationToken || !PendingProvider
				|| PendingProvider->Context != aObservation.Context
				|| (aObservation.People && (aObservation.People->Viewer.Actor != PendingProvider->Viewer.Node || aObservation.People->Viewer.Login != PendingProvider->Viewer.Login))) {
				return;
			}
			try {
				auto projection = project_github_loading_overview(aObservation);
				if (!projection) {
					return;
				}
				auto admitted = false;
				if (aObservation.People) {
					admitted = Policy.accept_people_observation(Policy.window(), aObservation.Context);
				} else if (aObservation.Merge) {
					admitted = Policy.accept_merge_observation(Policy.window(), aObservation.Context);
				} else if (aObservation.Checks) {
					admitted = Policy.accept_checks_observation(Policy.window(), aObservation.Context);
				} else if (aObservation.Files) {
					admitted = Policy.accept_files_observation(Policy.window(), aObservation.Context);
				} else {
					admitted = Policy.accept_overview_observation(Policy.window(), aObservation.Context);
				}
				if (!admitted) {
					return;
				}
				auto presentation = github_presentation_update{ .LoadingOverview = std::move(projection), .Loading = Policy.loading_readiness() };
				// [[BPR-2180]]. The reported files are the window's file rows
				// until the accepted review's replace them, each under the
				// identity its path has in a comparison.
				if (aObservation.Files && presentation.LoadingOverview->Files) {
					auto files = std::vector<github_provisional_file>{ };
					files.reserve(presentation.LoadingOverview->Files->size());
					for (const auto& file : *presentation.LoadingOverview->Files) {
						files.push_back({ .File = core::file_identity_of(file.Path), .Path = file.Path });
					}
					presentation.ProvisionalFiles = std::move(files);
					ProvisionalFilesShown         = true;
				}
				Publish({ Policy.window(), { }, { }, PublicPreviewRefusal, std::move(presentation) });
			} catch (...) {
				ProjectionDeliveryFailed = true;
			}
		}

		/// \brief [[BPR-1851]]. A refresh's conversation, laid over the accepted
		/// snapshot when the lane admits it, and published at once.
		/// \details The accepted snapshot keeps its identity, its files, commits,
		/// checks and everything else the refresh has not reached yet; only the
		/// observed collection becomes this refresh's. Its
		/// command and epoch authority are unchanged, so nothing is handed to
		/// the epoch or to sibling windows: the refresh's own acceptance does
		/// that, as before.
		void publish_conversation(const std::uint64_t aToken, const github_pull_request_overview_observation& aObservation)
		{
			if (Closing || !Publish || SuppressPublication || aToken != ProviderOperationToken || !PendingProvider
				|| PendingProvider->Context != aObservation.Context || !AcceptedSnapshot || (!aObservation.Conversation && !aObservation.Discussion)) {
				return;
			}
			try {
				const auto& accepted = *AcceptedSnapshot;
				const auto  facts    = core::github_conversation_observation_facts{
					.ContentAvailable = aObservation.Discussion.has_value() || aObservation.Conversation->ReviewThreadsAvailability == github_collection_availability::available,
					.SamePullRequest  = accepted.Repository.Repository == aObservation.Repository.Repository
						&& accepted.PullRequest.PullRequest == aObservation.PullRequest.PullRequest,
					.SameHead = accepted.PullRequest.HeadOid == aObservation.PullRequest.HeadOid,
					.SameBase = accepted.PullRequest.BaseOid == aObservation.PullRequest.BaseOid
						&& accepted.PullRequest.BaseRef == aObservation.PullRequest.BaseRef,
					.SameMode = accepted.Mode == aObservation.Context.Mode,
				};
				auto refreshed = accepted;
				if (aObservation.Discussion) {
					refreshed.IssueComments = aObservation.Discussion->IssueComments;
				} else {
					const auto& conversation            = *aObservation.Conversation;
					refreshed.Reviews                   = conversation.Reviews;
					refreshed.ReviewThreadsAvailability = conversation.ReviewThreadsAvailability;
					refreshed.ReviewThreads             = conversation.ReviewThreads;
					refreshed.ConversationLock          = conversation.ConversationLock;
				}
				const auto                                               kind    = aObservation.Discussion ? core::github_conversation_observation_kind::issue_comments : core::github_conversation_observation_kind::review_threads;
				const auto&                                              digests = aObservation.Discussion ? aObservation.Discussion->FeedbackBodyDigests : aObservation.Conversation->FeedbackBodyDigests;
				const std::array<const github_feedback_body_digests*, 2> known{ &digests, &accepted.FeedbackBodyDigests };
				refreshed.FeedbackBodyDigests = assemble_feedback_body_digests(refreshed, known);
				if (!validate(refreshed, aObservation.Context).valid()
					|| !Policy.accept_conversation_observation(Policy.window(), aObservation.Context, facts, kind)) {
					return;
				}
				PreparedPreflight.reset();
				AcceptedSnapshot = std::move(refreshed);
				if (MarkdownRevision != std::numeric_limits<std::uint64_t>::max()) {
					++MarkdownRevision;
				} else {
					MarkdownExhausted = true;
				}
				auto presentation = github_presentation_update{ .PullRequest = project_accepted_snapshot(*AcceptedSnapshot), .PreserveWindowNavigation = true, .ConversationRefreshed = true };
				Publish({ Policy.window(), { }, { }, PublicPreviewRefusal, std::move(presentation) });
			} catch (...) {
				ProjectionDeliveryFailed = true;
			}
		}

		struct progress_mailbox
		{
			std::mutex                          Mutex;
			std::optional<github_read_progress> Latest;
			bool                                Posted = false;
		};

		[[nodiscard]] auto progress_callback(const std::uint64_t                       aToken,
											 const core::pull_request_request_context& aContext,
											 const std::shared_ptr<std::atomic_bool>&  aTerminal)
			-> github_pull_request_progress_handler
		{
			auto mailbox = std::make_shared<progress_mailbox>();
			return [weak = weak_from_this(), lane = &DecisionLane, mailbox, aToken, aContext, aTerminal](
					   core::pull_request_request_context aObserved, github_read_progress aProgress) {
				if (aObserved != aContext || aTerminal->load() || aProgress.Sequence == 0U
					|| aProgress.Sequence > maximum_github_read_progress_sequence
					|| aProgress.PagesReceived > maximum_github_read_progress_pages
					|| aProgress.Phase > github_read_phase::update_history) {
					return;
				}
				auto host = weak.lock();
				if (!host) {
					return;
				}
				const std::lock_guard lock{ mailbox->Mutex };
				if (!mailbox->Latest || mailbox->Latest->Sequence < aProgress.Sequence) {
					mailbox->Latest = aProgress;
				}
				if (mailbox->Posted) {
					return;
				}
				mailbox->Posted = true;
				++host->Outstanding;
				try {
					lane->post([weak, mailbox, aToken, aContext] {
						std::optional<github_read_progress> progress;
						{
							const std::lock_guard mailboxLock{ mailbox->Mutex };
							progress        = std::exchange(mailbox->Latest, std::nullopt);
							mailbox->Posted = false;
						}
						if (auto current = weak.lock()) {
							--current->Outstanding;
							if (progress) {
								current->publish_progress(aToken, aContext, *progress);
							}
						}
					});
				} catch (...) {
					--host->Outstanding;
					mailbox->Posted                = false;
					host->ProjectionDeliveryFailed = true;
				}
			};
		}

		void publish_progress(const std::uint64_t                       aToken,
							  const core::pull_request_request_context& aContext, const github_read_progress& aProgress)
		{
			if (Closing || !Publish || aToken != ProviderOperationToken || !PendingProvider
				|| State.PendingPullRequest != aContext || PendingProvider->Context != aContext
				|| aProgress.Sequence <= ProgressSequence) {
				return;
			}
			ProgressSequence = aProgress.Sequence;
			try {
				Publish({ Policy.window(), { }, { }, PublicPreviewRefusal, github_presentation_update{ .ReadProgress = aProgress } });
			} catch (...) {
				ProjectionDeliveryFailed = true;
			}
		}
		auto overview_key(const core::pull_request_request_context& aRequest) const -> core::cached_review_key
		{
			return { host_authority_fingerprint(*AcceptedProfileAuthority).bytes(),
					 aRequest.Profile, aRequest.Host, aRequest.Account, aRequest.Repository, aRequest.Number };
		}
		static auto retain_file_catalogue(const github_pull_request_snapshot& aSnapshot)
			-> std::optional<std::vector<core::cached_review_file>>
		{
			if (aSnapshot.Files.size() > core::maximum_cached_files) {
				return std::nullopt;
			}
			auto files = project_github_file_rows(aSnapshot.Files);
			return files && core::valid_cached_catalogue(*files) ? std::move(files) : std::nullopt;
		}
		static auto retained_thread_side(github_diff_side aSide) -> core::cached_thread_side
		{
			switch (aSide) {
			case github_diff_side::left:          return core::cached_thread_side::left;
			case github_diff_side::right:         return core::cached_thread_side::right;
			case github_diff_side::uninitialized: return core::cached_thread_side::unknown;
			}
			return core::cached_thread_side::unknown;
		}
		static auto retain_threads(const github_pull_request_snapshot& aSnapshot)
			-> std::optional<std::vector<core::cached_review_thread>>
		{
			if (aSnapshot.ReviewThreadsAvailability != github_collection_availability::available
				|| aSnapshot.ReviewThreads.size() > core::maximum_cached_threads) {
				return std::nullopt;
			}
			std::vector<core::cached_review_thread> threads;
			std::size_t                             comments = 0, bytes = 24;
			for (const auto& thread : aSnapshot.ReviewThreads) {
				if (thread.Comments.size() > core::maximum_cached_thread_comments - comments) {
					return std::nullopt;
				}
				comments += thread.Comments.size();
				bytes += 88 + thread.Thread.value().size() + thread.Path.size();
				core::cached_review_thread retained{
					.Id = std::string{ thread.Thread.value() }, .Path = thread.Path, .Line = thread.Line, .OriginalLine = thread.OriginalLine, .Side = retained_thread_side(thread.DiffSide), .FileLevel = thread.Subject == github_review_thread_subject::file, .Resolved = thread.Resolved, .Outdated = thread.Outdated
				};
				for (const auto& comment : thread.Comments) {
					bytes += 96 + comment.Comment.value().size() + comment.Body.size()
						+ (comment.Author ? comment.Author->Login.size() : 0) + (comment.ReplyTo ? comment.ReplyTo->value().size() : 0);
					if (bytes > core::maximum_cached_threads_bytes || comment.Body.size() > 64 * 1024) {
						return std::nullopt;
					}
					retained.Comments.push_back({ .Id = std::string{ comment.Comment.value() }, .ReplyTo = comment.ReplyTo ? std::optional{ std::string{ comment.ReplyTo->value() } } : std::nullopt, .AuthorLogin = comment.Author ? comment.Author->Login : std::string{ }, .Body = comment.Body, .Line = comment.Line, .OriginalLine = comment.OriginalLine, .Outdated = comment.Outdated, .Deleted = comment.Deleted });
				}
				threads.push_back(std::move(retained));
			}
			return core::valid_cached_threads(threads) ? std::optional{ std::move(threads) } : std::nullopt;
		}
		static auto retain_discussion(const github_pull_request_snapshot& aSnapshot, bool aReviews)
			-> std::optional<std::vector<core::cached_discussion_message>>
		{
			if ((aReviews ? aSnapshot.Reviews.size() : aSnapshot.IssueComments.size()) > core::maximum_cached_discussion_messages) {
				return std::nullopt;
			}
			std::vector<core::cached_discussion_message> messages;
			if (aReviews) {
				for (const auto& review : aSnapshot.Reviews) {
					core::cached_discussion_kind kind;
					switch (review.State) {
					case github_review_state::pending:           kind = core::cached_discussion_kind::pending_review; break;
					case github_review_state::commented:         kind = core::cached_discussion_kind::commented_review; break;
					case github_review_state::approved:          kind = core::cached_discussion_kind::approved_review; break;
					case github_review_state::changes_requested: kind = core::cached_discussion_kind::changes_requested_review; break;
					case github_review_state::dismissed:         kind = core::cached_discussion_kind::dismissed_review; break;
					case github_review_state::uninitialized:
					default:                                     return std::nullopt;
					}
					messages.push_back({ .Id = std::string{ review.Review.value() }, .AuthorLogin = review.Author ? review.Author->Login : std::string{ }, .Body = review.Body, .Kind = kind, .CommitOid = review.Commit ? std::optional{ std::string{ review.Commit->value() } } : std::nullopt });
				}
			} else {
				for (const auto& comment : aSnapshot.IssueComments) {
					messages.push_back({ .Id = std::string{ comment.Comment.value() }, .AuthorLogin = comment.Author ? comment.Author->Login : std::string{ }, .Body = comment.Body, .Deleted = comment.Deleted });
				}
			}
			return core::valid_cached_discussion(messages, aReviews) ? std::optional{ std::move(messages) } : std::nullopt;
		}
		static auto prepare_cached_overview(core::cached_review_key aKey, const github_pull_request_snapshot& aSnapshot)
			-> std::optional<core::cached_review_overview>
		{
			// [[BPR-1560]]. The source reader uses GitHub's merge base; when
			// the read supplied none, there is no new comparison to retain.
			if (aSnapshot.MergeBaseAvailability != github_merge_base_availability::available
				|| aSnapshot.PullRequest.ReportedCommitCount.value_or(aSnapshot.Commits.size()) > 1000000) {
				return std::nullopt;
			}
			auto retained = core::cached_review_overview{
				.Key = std::move(aKey), .Repository = aSnapshot.Repository.Repository, .PullRequest = aSnapshot.PullRequest.PullRequest, .BaseOid = std::string{ comparison_base_text(aSnapshot) }, .HeadOid = std::string{ aSnapshot.PullRequest.HeadOid.value() }, .Title = aSnapshot.PullRequest.Title, .Body = aSnapshot.PullRequest.Body, .AuthorLogin = aSnapshot.PullRequest.Author ? aSnapshot.PullRequest.Author->Login : std::string{ }, .BaseRef = aSnapshot.PullRequest.BaseRef, .HeadRef = aSnapshot.PullRequest.HeadRef, .Files = static_cast<std::uint32_t>(aSnapshot.Files.size()), .Commits = static_cast<std::uint32_t>(aSnapshot.PullRequest.ReportedCommitCount.value_or(aSnapshot.Commits.size())), .State = static_cast<std::uint8_t>(aSnapshot.PullRequest.State), .Draft = aSnapshot.PullRequest.Draft, .FileCatalogue = retain_file_catalogue(aSnapshot), .ReviewThreads = retain_threads(aSnapshot), .GeneralComments = retain_discussion(aSnapshot, false), .ReviewSummaries = retain_discussion(aSnapshot, true)
			};
			return core::valid(retained) ? std::optional{ std::move(retained) } : std::nullopt;
		}
		void retain_overview(const core::pull_request_request_context& aRequest, std::optional<core::cached_review_overview> aPrepared)
		{
			if (!Overviews || !CacheEffects || CacheWritePending || !AcceptedSnapshot
				|| !AcceptedProfileAuthority || aRequest.Mode != core::github_access_mode::authenticated) {
				return;
			}
			// Same-head installation can recover a previously known merge
			// base. Build the cache record from that installed snapshot then.
			if (!aPrepared) {
				aPrepared = prepare_cached_overview(overview_key(aRequest), *AcceptedSnapshot);
			}
			if (!aPrepared) {
				return;
			}
			CacheWritePending = true;
			++Outstanding;
			auto self = shared_from_this();
			try {
				CacheEffects->post([self, overview = std::move(*aPrepared)] {
					try {
						static_cast<void>(self->Overviews->save(overview, { }));
					} catch (...) { }
					self->DecisionLane.post([self] { --self->Outstanding; self->CacheWritePending = false; });
				});
			} catch (...) {
				--Outstanding;
				CacheWritePending = false;
			}
		}
		auto load_cached_overview(const github_pull_request_error& aError) -> bool
		{
			if (!Overviews || !CacheEffects || !AcceptedProfileAuthority || AcceptedSnapshot
				|| aError.Request.Mode != core::github_access_mode::authenticated
				|| aError.Error.Failure != github_provider_failure::network || aError.Error.HttpStatus != 0) {
				return false;
			}
			const auto key   = overview_key(aError.Request.Context);
			CacheReadStop    = std::stop_source{ };
			const auto stop  = CacheReadStop.get_token();
			const auto token = ProviderOperationToken;
			++Outstanding;
			auto self = shared_from_this();
			try {
				CacheEffects->post([self, key, stop, token, error = aError] {
					std::optional<core::cached_review_overview> loaded;
					try {
						loaded = self->Overviews->load(key, stop);
					} catch (...) { }
					self->DecisionLane.post([self, key, stop, token, error, cached = std::move(loaded)] {
						--self->Outstanding;
						if (self->Closing || stop.stop_requested() || token != self->ProviderOperationToken
							|| !self->PendingProvider || *self->PendingProvider != error.Request) {
							return;
						}
						const auto admitted = cached && core::admit_cached_overview(self->State, error.Request.Context, core::github_failure::network, key, *cached);
						self->PendingProvider.reset();
						self->publish_error_advisory(error.Error);
						auto                                             output = self->decide(core::pull_request_load_failed_event{ error.Request.Context, core::github_failure::network });
						std::optional<github_cached_overview_projection> projection;
						if (admitted) {
							self->CachedOverview = *cached;
							self->CachedRequest  = error.Request.Context;
							projection           = github_cached_overview_projection{
								.Overview        = { .Title = cached->Title, .Body = cached->Body, .AuthorLogin = cached->AuthorLogin, .BaseRef = cached->BaseRef, .HeadRef = cached->HeadRef, .ReportedFiles = cached->Files, .ReportedCommits = cached->Commits, .State = static_cast<github_pull_request_state_projection>(cached->State), .Draft = cached->Draft, .Owner = error.Request.Context.Repository.Owner, .RepositoryName = error.Request.Context.Repository.Name, .Number = error.Request.Context.Number.value() },
								.BaseOid         = cached->BaseOid,
								.HeadOid         = cached->HeadOid,
								.FileCatalogue   = std::move(cached->FileCatalogue),
								.ReviewThreads   = std::move(cached->ReviewThreads),
								.GeneralComments = std::move(cached->GeneralComments),
								.ReviewSummaries = std::move(cached->ReviewSummaries)
							};
						}
						self->publish_transition(output, nullptr, nullptr, false, std::move(projection));
					});
				});
				record_pull_request(diagnostic_outcome::failed, aError.Request.Context.Request,
									core::github_failure::network, std::nullopt, aError.LastReadOperation);
				return true;
			} catch (...) {
				--Outstanding;
				return false;
			}
		}
		void handle_pull_request_now(const std::uint64_t aToken, github_pull_request_completion aCompletion, prepared_read aPrepared)
		{
			if (Closing || aToken != ProviderOperationToken) {
				return;
			}
			const auto* pending = (PendingProvider ? &*PendingProvider : nullptr);
			if (pending == nullptr) {
				return;
			}
			const auto current = *pending;
			if (aCompletion.valueless_by_exception()
				|| provider_completion_request(aCompletion) != current) {
				PendingProvider.reset();
				record_pull_request(diagnostic_outcome::failed, current.Context.Request,
									core::github_failure::malformed_response);
				dispatch_core(core::pull_request_load_failed_event{
					.Context = current.Context,
					.Failure = core::github_failure::malformed_response,
				});
				return;
			}

			if (auto* success = std::get_if<github_pull_request_success>(&aCompletion)) {
				PendingProvider.reset();
				const github_actor_record expectedViewer{
					.Actor = success->Request.Viewer.Node,
					.Login = success->Request.Viewer.Login,
				};
				// The mode is the host's own fact about the request it issued,
				// so it is stamped here rather than read back from the
				// provider. A provider cannot promote a read into a mode it
				// was not asked for, and a snapshot cannot arrive claiming
				// one.
				auto observed         = std::move(success->Snapshot);
				observed.Mode         = success->Request.Mode;
				const auto validation = aPrepared.Validation ? *aPrepared.Validation : validate(observed, success->Request.Context);
				if (observed.Viewer != expectedViewer
					|| observed.CapabilityEvidence
						!= projected_capability_evidence(
							success->Request.CapabilityEvidence)
					|| !AcceptedProfileAuthority.has_value()
					|| !valid_snapshot_rate_limits(*AcceptedProfileAuthority,
												   observed)
					|| !validation.valid()) {
					record_pull_request(diagnostic_outcome::failed,
										success->Request.Context.Request,
										validation.valid() ? std::optional{ core::github_failure::malformed_response } : std::nullopt,
										validation.valid() ? std::nullopt : std::optional{ validation.Error },
										success->LastReadOperation, validation.Detail);
					dispatch_core(core::pull_request_load_failed_event{
						.Context = success->Request.Context,
						.Failure = core::github_failure::malformed_response,
					});
					return;
				}
				const core::accepted_snapshot_delta expected{
					.Context     = success->Request.Context,
					.Repository  = observed.Repository.Repository,
					.PullRequest = observed.PullRequest.PullRequest,
					.Snapshot    = observed.Snapshot,
				};
				StagedSnapshot = std::move(observed);
				auto output    = decide(
					core::pull_request_loaded_event{
						.Context     = expected.Context,
						.Repository  = expected.Repository,
						.PullRequest = expected.PullRequest,
						.Snapshot    = expected.Snapshot,
					});
				if (output.AcceptedSnapshot.has_value()
					&& *output.AcceptedSnapshot == expected) {
					record_pull_request(diagnostic_outcome::succeeded,
										success->Request.Context.Request, std::nullopt, std::nullopt,
										success->LastReadOperation);
					Admission->succeeded(success->Request.ProfileAuthority, success->Request.Viewer,
										 success->Request.CapabilityEvidence.ReadShape.ReviewThreads || success->Request.CapabilityEvidence.ReadShape.ViewedFileState);
					install_snapshot(std::move(*StagedSnapshot));
					PreparedPreflight = std::move(aPrepared.Preflight);
					retain_overview(success->Request.Context, std::move(aPrepared.CachedOverview));
					StagedSnapshot.reset();
					const auto largeProjection = aPrepared.Projection
						&& AcceptedSnapshot->Files.size() + aPrepared.Projection->PullRequest.Conversations.size() > review_page_records;
					publish_transition(
						output,
						nullptr,
						&*AcceptedSnapshot, false, std::nullopt, std::move(aPrepared.Projection));
					if (AcceptedSnapshot && !Closing && State.AcceptedSnapshot == expected.Snapshot
						&& State.PullRequestGeneration == expected.Context.Generation) {
						deliver_epoch_handoff(*AcceptedSnapshot, largeProjection);
					}
				} else {
					record_pull_request(diagnostic_outcome::failed,
										success->Request.Context.Request,
										core::github_failure::malformed_response, std::nullopt,
										success->LastReadOperation);
					StagedSnapshot.reset();
					publish_and_execute(output);
				}
				return;
			}

			if (auto* error = std::get_if<github_pull_request_error>(&aCompletion)) {
				const auto usesGraphql = error->Request.CapabilityEvidence.ReadShape.ReviewThreads
					|| error->Request.CapabilityEvidence.ReadShape.ViewedFileState;
				const auto errorValid = valid_provider_error_resources(
					error->Error, true, true, usesGraphql);
				if (errorValid) {
					observe_provider_error(error->Error);
					Admission->observe(error->Request.ProfileAuthority, error->Request.Viewer, error->Error);
					if (error->Error.Failure == github_provider_failure::rate_limit) {
						if (auto remaining = Admission->refusal(error->Request.ProfileAuthority, error->Request.Viewer, usesGraphql)) {
							error->Error.RetryAfterSeconds = remaining->RetryAfterSeconds;
						}
					}
				}
				if (error->Request.Mode
						== core::github_access_mode::public_preview
					&& error->Error.Failure == github_provider_failure::rate_limit) {
					// The signed-out budget is the mode's own limit, not a
					// network fault and not a missing credential. It is
					// reported once, with the limit and the reset the server
					// named, and it offers sign-in. Nothing retries past it.
					PendingProvider.reset();
					const auto budget    = error->Error.RateLimitCause;
					PublicPreviewRefusal = github_public_preview_refusal{
						.Cause  = github_public_preview_refusal_cause::policy_refused,
						.Policy = core::refuse_rate_limited(
							core::anonymous_rate_limit_fact{
								.Limit = budget.has_value()
									? static_cast<std::uint32_t>(budget->Limit)
									: 0U,
								.Reset = budget.has_value()
									? budget->ResetUnixSeconds
									: 0U,
							}),
					};
					if (errorValid) {
						publish_error_advisory(error->Error);
					}
					record_pull_request(diagnostic_outcome::failed,
										error->Request.Context.Request, core::github_failure::rate_limit,
										std::nullopt, error->LastReadOperation);
					dispatch_core(core::pull_request_load_failed_event{
						.Context = error->Request.Context,
						.Failure = core::github_failure::rate_limit,
					});
					return;
				}
				if (errorValid && retryable(error->Error)
					&& error->Request.Attempt.value()
						< maximum_github_provider_attempts) {
					auto retry    = error->Request;
					retry.Attempt = github_provider_attempt{
						static_cast<std::uint8_t>(retry.Attempt.value() + 1U)
					};
					submit_pull_request(retry);
					return;
				}
				if (errorValid && load_cached_overview(*error)) {
					return;
				}
				PendingProvider.reset();
				if (errorValid) {
					publish_error_advisory(error->Error);
				}
				// [[BPR-2181]]. A 404 or a refused permission says this pull
				// request is no longer readable under this authority. Told
				// before the core decides, so a lease lent for it ends with
				// the read that found out.
				if (errorValid && error->Error.Failure == github_provider_failure::permission && AccessLoss) {
					AccessLoss(github_pull_request_access_loss{
						.Profile    = error->Request.Context.Profile,
						.Account    = error->Request.Context.Account,
						.Mode       = error->Request.Context.Mode,
						.Repository = error->Request.Context.Repository,
						.Number     = error->Request.Context.Number,
					});
				}
				record_pull_request(diagnostic_outcome::failed,
									error->Request.Context.Request,
									errorValid ? mapped_failure(error->Error.Failure)
											   : core::github_failure::malformed_response,
									errorValid ? error->ValidationError : std::nullopt,
									error->LastReadOperation, error->RelationshipDetail,
									errorValid ? &error->Error : nullptr);
				dispatch_core(core::pull_request_load_failed_event{
					.Context = error->Request.Context,
					.Failure = errorValid
						? mapped_failure(error->Error.Failure)
						: core::github_failure::malformed_response,
					.Limit   = response_limit_of(error->LastReadOperation),
				});
				return;
			}

			const auto& cancelled = std::get<github_pull_request_cancelled>(aCompletion);
			PendingProvider.reset();
			record_cancelled(cancelled.Request.Context.Request, cancel_cause(cancelled.Source), cancelled.LastReadOperation);
			dispatch_core(core::pull_request_load_cancelled_event{
				.Context = cancelled.Request.Context,
			});
		}

		void forget_cached_source()
		{
			CachedSourceStop.request_stop();
			CachedOverview.reset();
			CachedRequest.reset();
		}
		void publish_cached_source(cached_review_source_projection aSource)
		{
			if (!Publish || Closing || SuppressPublication) {
				return;
			}
			try {
				Publish({ Policy.window(), { }, { }, { }, github_presentation_update{ .CachedSource = std::move(aSource) } });
			} catch (...) {
				ProjectionDeliveryFailed = true;
			}
		}
		auto source_admitted(std::string_view aPath) const -> bool
		{
			return !Closing && Session && AcceptedProfileAuthority && CachedRequest && CachedOverview
				&& core::admit_cached_source(State, *CachedRequest, overview_key(*CachedRequest), *CachedOverview, aPath);
		}
		void read_cached_source(std::string aPath)
		{
			if (!source_admitted(aPath)) {
				return;
			}
			CachedSourceStop.request_stop();
			CachedSourceStop        = std::stop_source{ };
			const auto  stop        = CachedSourceStop.get_token();
			const auto& overview    = *CachedOverview;
			const auto  unavailable = cached_review_source_projection{ .Path = aPath, .BaseOid = overview.BaseOid, .HeadOid = overview.HeadOid };
			if (!Sources) {
				publish_cached_source(unavailable);
				return;
			}
			const auto base = core::parse_git_commit_oid(overview.BaseOid), head = core::parse_git_commit_oid(overview.HeadOid);
			if (!base || !head || base->algorithm() != head->algorithm()) {
				publish_cached_source(unavailable);
				return;
			}
			const auto  file    = std::ranges::find(*overview.FileCatalogue, aPath, &core::cached_review_file::Path);
			const auto& profile = *AcceptedProfileAuthority;
			auto        request = cached_review_source_request{
				.Catalog = { .ApplicationSession = State.ApplicationSession,
							 .Authority          = { .Profile = profile.Profile, .ProfileRevision = core::github_profile_revision{ profile.ProfileRevision.value() }, .Host = profile.Host, .HostAuthority = host_authority_fingerprint(profile), .Account = overview.Key.Account, .Viewer = core::github_viewer_actor_id{ overview.Key.Account.value() }, .Repository = overview.Repository, .PullRequest = overview.PullRequest, .Number = overview.Key.Number, .ObjectFormat = base->algorithm() },
							 .ExistingOnly       = true },
				.Base    = *base,
				.Head    = *head,
				.File    = *file
			};
			auto loading   = unavailable;
			loading.Status = cached_source_status::loading;
			publish_cached_source(std::move(loading));
			if (stop.stop_requested() || !source_admitted(aPath)) {
				return;
			}
			++Outstanding;
			auto self     = shared_from_this();
			auto admitted = false;
			try {
				admitted = Sources->read_cached_source(std::move(request), stop, [self, stop, unavailable](cached_review_source_projection aSource) {
					--self->Outstanding;
					if (stop.stop_requested() || !self->source_admitted(unavailable.Path)) {
						return;
					}
					const auto textValid = [](const auto& aText) { return !aText || (aText->size() <= maximum_cached_source_bytes && aText->find('\0') == std::string::npos); };
					if (aSource.Path != unavailable.Path || aSource.BaseOid != unavailable.BaseOid || aSource.HeadOid != unavailable.HeadOid
						|| !textValid(aSource.BaseText) || !textValid(aSource.HeadText)
						|| aSource.Status == cached_source_status::loading || aSource.Status > cached_source_status::too_large) {
						aSource = unavailable;
					}
					self->publish_cached_source(std::move(aSource));
				});
			} catch (...) { }
			if (!admitted) {
				--Outstanding;
				if (!stop.stop_requested() && source_admitted(aPath)) {
					publish_cached_source(unavailable);
				}
			}
		}
		void cancel(const pull_request_cancel_cause aCause)
		{
			if (Images) {
				Images->reset();
			}
			if (Avatars) {
				Avatars->reset();
			}
			forget_cached_source();
			CacheReadStop.request_stop();
			if (!PendingProvider) {
				return;
			}
			const auto request = *PendingProvider;
			PendingProvider.reset();
			++ProviderOperationToken;
			record_cancelled(request.Context.Request, aCause);
			try {
				pull_request_port_for(request).cancel_pull_request(request);
			} catch (...) { }
			dispatch_core(core::pull_request_load_cancelled_event{ request.Context });
		}
		/// \brief [[BPR-2088]]. Ends the refresh an open supersedes, as a
		/// cancelled read named `superseded`, so the open is not refused.
		void supersede_read()
		{
			cancel(pull_request_cancel_cause::superseded);
			// No provider read under way yet: the core still ends its own.
			if (const auto pending = State.PendingPullRequest; pending.has_value()) {
				record_cancelled(pending->Request, pull_request_cancel_cause::superseded);
				dispatch_core(core::pull_request_load_cancelled_event{ *pending });
			}
		}
		/// \brief [[BPR-1573]]. Close review: the core forgets the pull request,
		/// then the host lets go of what it held for it.
		///
		/// \details The release is the one opening another pull request makes
		/// (`dispatch_core`): the epoch authority, and with it the composition's
		/// review, is invalidated and the mutation transport revoked. A read in
		/// flight is stopped without a cancelled answer, because the core has
		/// already ended it; a refusal changes nothing here.
		void close_pull_request()
		{
			auto output = decide(core::close_pull_request_intent{ });
			if (!core::has_changed(output.Changed, core::github_changed_domain::pull_request)) {
				publish_transition(output);
				return;
			}
			if (Images) {
				Images->reset();
			}
			if (Avatars) {
				Avatars->reset();
			}
			forget_cached_source();
			CacheReadStop.request_stop();
			if (PendingProvider) {
				const auto request = *PendingProvider;
				PendingProvider.reset();
				++ProviderOperationToken;
				record_cancelled(request.Context.Request, pull_request_cancel_cause::review_closed);
				try {
					pull_request_port_for(request).cancel_pull_request(request);
				} catch (...) { }
			}
			invalidate_epoch_authority();
			revoke_review_mutation_transport();
			PreparedPreflight.reset();
			AcceptedSnapshot.reset();
			StagedSnapshot.reset();
			publish_transition(output);
		}
		void release(const pull_request_cancel_cause aCause)
		{
			cancel(aCause);
			invalidate_epoch_authority();
			revoke_review_mutation_transport();
			PreparedPreflight.reset();
			AcceptedSnapshot.reset();
			StagedSnapshot.reset();
			AccountTransport.reset();
			AcceptedSession.reset();
			AcceptedProfileAuthority.reset();
			AcceptedCapabilityEvidence.reset();
			Session.reset();
		}
		/// RFC-BPR-0084. A body identity's GraphQL node in the accepted snapshot:
		/// empty for a current body without one, absent for a body that is not current.
		auto markdown_body_node(const std::string_view aBody) const -> std::optional<std::string>
		{
			if (!AcceptedSnapshot) {
				return std::nullopt;
			}
			if (aBody.empty()) {
				return std::string{ AcceptedSnapshot->PullRequest.Node.value() };
			}
			if (!MarkdownBodies.contains(std::string{ aBody })) {
				return std::nullopt;
			}
			for (const auto prefix : { std::string_view{ "review:" }, std::string_view{ "review-comment:" }, std::string_view{ "issue-comment:" } }) {
				if (aBody.starts_with(prefix)) {
					return std::string{ aBody.substr(prefix.size()) };
				}
			}
			return std::string{ };
		}

		auto markdown_image_facts() const -> markdown_image_window_facts
		{
			auto facts    = markdown_image_window_facts{ };
			facts.Context = markdown_identity();
			if (!facts.Context || !AcceptedSnapshot || !Session || !AcceptedSession || !AcceptedProfileAuthority) {
				// [[BPR-2541]]. No accepted pull request yet: the facts are
				// owed, not refused.
				facts.Pending = !Closing && !MarkdownExhausted && !AcceptedSnapshot;
				return facts;
			}
			const auto& snapshot  = *AcceptedSnapshot;
			const auto& authority = *AcceptedProfileAuthority;
			facts.Scope           = std::to_string(Policy.window().Window.value()) + ":" + std::to_string(Policy.window().Generation.value()) + ":"
				+ std::to_string(Session->ApplicationSession.value()) + ":" + std::to_string(State.IdentityGeneration.value()) + ":"
				+ std::to_string(snapshot.Account.value()) + ":" + std::to_string(snapshot.PullRequest.PullRequest.value());
			const auto authenticated = AcceptedSession->Mode == core::github_access_mode::authenticated && AccountTransport != nullptr;
			facts.Available          = authenticated;
			facts.Policy             = {
				.Contract            = authority.ServerContract == github_server_contract::github_com_2022_11_28 ? core::markdown_image_host_contract::github_com : core::markdown_image_host_contract::ghes,
				.Hostname            = std::string{ authority.Hostname.value() },
				.CredentialAvailable = authority.Authentication == github_authentication_transport::native_https,
				.AvatarOrigins       = false,
				// [[BPR-1846]]. The host's avatar helper asks `gh` itself.
				.CliCredential = authority.Authentication == github_authentication_transport::github_cli,
			};
			facts.Account = snapshot.Account.value();
			if (authenticated) {
				auto request    = markdown_image_resolution_request{ };
				request.Context = core::pull_request_request_context{
					.Request             = core::request_id{ 0 },
					.ApplicationSession  = Session->ApplicationSession,
					.Profile             = snapshot.Profile,
					.Host                = snapshot.Host,
					.Account             = snapshot.Account,
					.Repository          = { .Owner = snapshot.Repository.Owner, .Name = snapshot.Repository.Name },
					.Number              = snapshot.PullRequest.Number,
					.ExpectedRepository  = snapshot.Repository.Repository,
					.ExpectedPullRequest = snapshot.PullRequest.PullRequest,
					.Capabilities        = State.CapabilityRevision,
					.IdentityGeneration  = State.IdentityGeneration,
					.Generation          = State.PullRequestGeneration,
				};
				request.ProfileAuthority          = authority;
				request.Viewer                    = AcceptedSession->Viewer;
				request.AccountTransport          = AccountTransport;
				request.AuthenticationSession     = Session->ApplicationSession;
				request.RepositoryNode            = std::string{ snapshot.Repository.Node.value() };
				request.PullRequestNode           = std::string{ snapshot.PullRequest.Node.value() };
				facts.Fetch.ProfileAuthority      = authority;
				facts.Fetch.AccountTransport      = AccountTransport;
				facts.Fetch.AuthenticationSession = Session->ApplicationSession;
				facts.Fetch.IdentityGeneration    = State.IdentityGeneration;
				facts.Fetch.Account               = snapshot.Account;
				facts.Resolution                  = std::move(request);
			}
			return facts;
		}

		void attach_images(markdown_image_service* aService, markdown_image_resolution_port* aResolution)
		{
			if (aService == nullptr) {
				return;
			}
			Images = std::make_unique<markdown_image_window>(
				DecisionLane, aService, aResolution, [this] { return markdown_image_facts(); }, [this](const std::string_view aBody) { return markdown_body_node(aBody); },
				[this](std::vector<markdown_image_projection> aImages) {
					if (!Publish || Closing || SuppressPublication) {
						return;
					}
					try {
						Publish({ Policy.window(), { }, { }, { }, github_presentation_update{ .Images = std::move(aImages) } });
					} catch (...) {
						ProjectionDeliveryFailed = true;
					}
				});
			// [[BPR-1807]]. People's pictures go through the same lane, under the
			// same facts, so they share its bounds, caches and scope.
			Avatars = std::make_unique<identity_avatar_window>(
				DecisionLane, aService, [this] { return markdown_image_facts(); },
				[this](std::vector<identity_avatar_projection> aAvatars) {
					if (!Publish || Closing || SuppressPublication) {
						return;
					}
					try {
						Publish({ Policy.window(), { }, { }, { }, github_presentation_update{ .Avatars = std::move(aAvatars) } });
					} catch (...) {
						ProjectionDeliveryFailed = true;
					}
				});
		}

		auto markdown_identity() const -> std::optional<core::markdown_context>
		{
			if (Closing || !AcceptedSnapshot || !Session || MarkdownRevision == 0 || MarkdownExhausted) {
				return std::nullopt;
			}
			return core::markdown_context{ Policy.window(), DiagnosticWindowSession, State.IdentityGeneration, AcceptedSnapshot->Snapshot, MarkdownRevision };
		}
		/// The exact address a body gesture would hand the browser, admitted
		/// against this window's current publication, with no effect.
		auto markdown_link_address(const core::markdown_link_intent& aIntent, const bool aBrowserAvailable) const
			-> std::expected<std::string, core::markdown_link_result>
		{
			const auto  current   = markdown_identity();
			const auto& snapshot  = AcceptedSnapshot;
			const auto  head      = snapshot ? snapshot->PullRequest.HeadOid.value() : std::string_view{ };
			const auto  checkLink = snapshot && aIntent.Body.starts_with("check:")
				&& std::ranges::any_of(snapshot->Checks, [&](const github_check_record& aCheck) {
									   return aIntent.Body == "check:" + std::string{ aCheck.Check.value() } && aIntent.Destination == aCheck.DetailsUrl;
								   });
			const auto decision = core::admit_markdown_link(aIntent, {
																		 .Context          = current,
																		 .BodyAvailable    = current && (aIntent.Body.starts_with("check:") ? checkLink : (aIntent.Body.empty() || MarkdownBodies.contains(aIntent.Body))),
																		 .BrowserAvailable = aBrowserAvailable,
																		 .Hostname         = AcceptedProfileAuthority ? std::string_view{ AcceptedProfileAuthority->Hostname.value() } : std::string_view{ },
																		 .Owner            = snapshot ? std::string_view{ snapshot->Repository.Owner } : std::string_view{ },
																		 .Repository       = snapshot ? std::string_view{ snapshot->Repository.Name } : std::string_view{ },
																		 .Revision         = head,
																		 .Number           = snapshot ? snapshot->PullRequest.Number : core::pull_request_number{ },
																	 });
			if (!decision) {
				return std::unexpected(decision.error());
			}
			if (decision->Kind == core::markdown_destination_kind::absolute_web) {
				return decision->Target;
			}
			const auto root = "https://" + std::string{ AcceptedProfileAuthority->Hostname.value() } + "/" + snapshot->Repository.Owner + "/" + snapshot->Repository.Name;
			return decision->Kind == core::markdown_destination_kind::repository_path
				? root + "/blob/" + std::string{ head } + "/" + decision->Target
				: root + "/pull/" + std::to_string(snapshot->PullRequest.Number.value()) + decision->Target;
		}
		auto markdown_in_app_link_of(const core::markdown_link_intent& aIntent, const std::span<const core::tour_remote_binding> aRoots, const bool aRightIsHead) const
			-> std::optional<markdown_in_app_link>
		{
			// Shown here, it reaches no browser: admit as if one were there.
			const auto address = markdown_link_address(aIntent, true);
			if (!address || !AcceptedSnapshot || !AcceptedProfileAuthority) {
				return std::nullopt;
			}
			auto link = parse_setup_destination(*address);
			if (!link) {
				return std::nullopt;
			}
			const auto& snapshot = *AcceptedSnapshot;
			const auto  facts    = pull_request_link_location_facts_of(snapshot);
			auto        commits  = std::vector<std::string>{ };
			commits.reserve(snapshot.Commits.size());
			for (const auto& commit : snapshot.Commits) {
				commits.emplace_back(commit.Oid.value());
			}
			auto decision = core::route_pull_request_link(*link,
														  {
															  .Hostname   = AcceptedProfileAuthority->Hostname.value(),
															  .Owner      = snapshot.Repository.Owner,
															  .Repository = snapshot.Repository.Name,
															  .Number     = snapshot.PullRequest.Number,
															  .Commits    = commits,
														  },
														  aRoots, facts.facts(aRightIsHead));
			if (decision.Route == core::pull_request_link_route::external) {
				return std::nullopt;
			}
			auto result        = markdown_in_app_link{ };
			result.Decision    = std::move(decision);
			result.Destination = std::move(*link);
			return result;
		}
		auto open_markdown_link(const core::markdown_link_intent& aIntent, device_authorization_browser_port* aBrowser) -> core::markdown_link_result
		{
			try {
				const auto address = markdown_link_address(aIntent, aBrowser != nullptr);
				if (!address) {
					return address.error();
				}
				if (aBrowser == nullptr) {
					return core::markdown_link_result::unavailable;
				}
				return aBrowser->open(*address) ? core::markdown_link_result::opened : core::markdown_link_result::failed;
			} catch (...) {
				return core::markdown_link_result::failed;
			}
		}
		/// [[BPR-1338]]. The open pull request's own page, for a gesture made
		/// against this window's current publication only.
		auto open_pull_request_page(const core::markdown_context& aContext, device_authorization_browser_port* aBrowser) -> core::markdown_link_result
		{
			const auto current = markdown_identity();
			if (!current || aContext != *current || aContext.Revision == 0 || !AcceptedProfileAuthority) {
				return core::markdown_link_result::stale;
			}
			const auto& pull = *AcceptedSnapshot;
			const auto  page = core::admit_pull_request_page({
				.BrowserAvailable = aBrowser != nullptr,
				.Hostname         = AcceptedProfileAuthority->Hostname.value(),
				.Owner            = pull.Repository.Owner,
				.Repository       = pull.Repository.Name,
				.Number           = pull.PullRequest.Number,
			});
			if (!page) {
				return page.error();
			}
			try {
				return aBrowser->open(pull_request_page_address(*page)) ? core::markdown_link_result::opened : core::markdown_link_result::failed;
			} catch (...) {
				return core::markdown_link_result::failed;
			}
		}
		auto open_loading_pull_request_page(const loading_pull_request_page& aIntent, device_authorization_browser_port* aBrowser) -> core::markdown_link_result
		{
			if (!PendingProvider || Policy.state().PendingPullRequest != PendingProvider->Context) {
				return core::markdown_link_result::stale;
			}
			const auto& read = *PendingProvider;
			const auto  page = core::admit_loading_pull_request_page({
				.BrowserAvailable = aBrowser != nullptr,
				.Hostname         = read.ProfileAuthority.Hostname.value(),
				.MetadataObserved = Policy.loading_metadata_observed(),
				.Owner            = read.Context.Repository.Owner,
				.Repository       = read.Context.Repository.Name,
				.Number           = read.Context.Number,
				.ShownOwner       = aIntent.Owner,
				.ShownRepository  = aIntent.Repository,
				.ShownNumber      = aIntent.Number,
			});
			if (!page) {
				return page.error();
			}
			try {
				return aBrowser->open(pull_request_page_address(*page)) ? core::markdown_link_result::opened : core::markdown_link_result::failed;
			} catch (...) {
				return core::markdown_link_result::failed;
			}
		}
		auto open_pull_request_commit_page(const std::string& aCommit, device_authorization_browser_port* aBrowser) -> core::markdown_link_result
		{
			if (!AcceptedSnapshot || !AcceptedProfileAuthority) {
				return core::markdown_link_result::stale;
			}
			const auto oid = core::parse_git_commit_oid(aCommit);
			if (!oid || !oid->valid() || core::canonical_hex(*oid).view() != aCommit) {
				return core::markdown_link_result::refused;
			}
			const auto& pull = *AcceptedSnapshot;
			if (std::ranges::none_of(pull.Commits, [&aCommit](const github_commit_record& aRecord) { return aRecord.Oid.value() == aCommit; })) {
				return core::markdown_link_result::refused;
			}
			const auto page = core::admit_pull_request_page({
				.BrowserAvailable = aBrowser != nullptr,
				.Hostname         = AcceptedProfileAuthority->Hostname.value(),
				.Owner            = pull.Repository.Owner,
				.Repository       = pull.Repository.Name,
				.Number           = pull.PullRequest.Number,
			});
			if (!page) {
				return page.error();
			}
			try {
				return aBrowser->open(pull_request_commit_page_address(*page, *oid)) ? core::markdown_link_result::opened : core::markdown_link_result::failed;
			} catch (...) {
				return core::markdown_link_result::failed;
			}
		}
		auto open_pull_request_conflicts_page(device_authorization_browser_port* aBrowser) -> core::markdown_link_result
		{
			if (!AcceptedSnapshot || !AcceptedProfileAuthority) {
				return core::markdown_link_result::stale;
			}
			const auto& pull = *AcceptedSnapshot;
			const auto  page = core::admit_pull_request_page({
				.BrowserAvailable = aBrowser != nullptr,
				.Hostname         = AcceptedProfileAuthority->Hostname.value(),
				.Owner            = pull.Repository.Owner,
				.Repository       = pull.Repository.Name,
				.Number           = pull.PullRequest.Number,
			});
			if (!page) {
				return page.error();
			}
			try {
				return aBrowser->open(pull_request_conflicts_page_address(*page)) ? core::markdown_link_result::opened : core::markdown_link_result::failed;
			} catch (...) {
				return core::markdown_link_result::failed;
			}
		}
		std::uint64_t                            MarkdownRevision  = 0;
		bool                                     MarkdownExhausted = false;
		std::optional<prepared_review_preflight> PreparedPreflight;
		std::unordered_set<std::string>          MarkdownBodies;
		std::unique_ptr<markdown_image_window>   Images;
		std::unique_ptr<identity_avatar_window>  Avatars;
		bool                                     SuppressPublication = false;
		/// [[BPR-2315]]. What asked for the read a dispatch starts, while it runs.
		std::optional<core::refresh_cause> ReadCause;
		/// [[BPR-2180]]. Whether the window lists a first read's reported files.
		bool                                              ProvisionalFilesShown = false;
		core::github_window_read                          Policy;
		const core::github_state&                         State;
		core::application_session_id                      DiagnosticWindowSession;
		github_pull_request_port&                         PullRequests;
		decision_executor&                                DecisionLane;
		publication                                       Publish;
		github_epoch_handoff_port*                        Epochs;
		github_pull_request_port*                         AnonymousPullRequests;
		git_smart_transport_factory_port*                 AnonymousSmartGit;
		diagnostic_log_port*                              DiagnosticLog;
		cached_review_overview_port*                      Overviews;
		effect_executor*                                  CacheEffects;
		cached_review_source_port*                        Sources;
		std::shared_ptr<github_read_admission>            Admission;
		std::optional<core::cached_review_overview>       CachedOverview;
		std::optional<core::pull_request_request_context> CachedRequest;
		std::stop_source                                  CachedSourceStop;
		std::stop_source                                  CacheReadStop;
		bool                                              CacheWritePending = false;
		std::optional<github_profile_session>             Session;
		std::optional<github_session_read_model>          AcceptedSession;
		std::optional<github_profile_authority>           AcceptedProfileAuthority;
		std::optional<github_capability_cache_entry>      AcceptedCapabilityEvidence;
		github_account_transport                          AccountTransport;
		std::optional<github_pull_request_snapshot>       AcceptedSnapshot, StagedSnapshot;
		/// [[BPR-1447]]. Digests a fetched snapshot's feedback bodies on the
		/// provider's completion thread; none composed, the core hashes them.
		const body_digest_port*                             BodyDigests = nullptr;
		std::optional<github_pull_request_provider_request> PendingProvider;
		/// [[BPR-2184]]. The last read submitted, whose authority a merge
		/// count is asked on.
		std::optional<github_pull_request_provider_request> LastProvider;
		std::uint64_t                                       ProviderOperationToken = 0;
		std::atomic_size_t                                  Outstanding{ 0 };
		std::uint32_t                                       ProgressSequence = 0U;
		review_mutation_transport                           ReviewMutationTransport;
		/// [[BPR-2628]]. The authority the lease above was taken for.
		std::optional<review_mutation_authority>           ReviewMutationAuthority;
		github_rate_limit_state                            RateLimits;
		std::optional<github_provider_error>               LastError;
		std::optional<github_public_preview_refusal>       PublicPreviewRefusal;
		bool                                               InitialEpochAdmitted = false;
		std::shared_ptr<accepted_pull_request_handoff>     PendingInitialEpoch;
		std::optional<pull_request_authority_invalidation> ActiveEpochAuthority;
		std::shared_ptr<smart_authority_state>             ActiveEpochSmartAuthority;
		github_window_read_host::access_loss_observer      AccessLoss;
		bool                                               Closing = false, EpochHandoffDeliveryFailed = false, EpochHandoffUnavailable = false;
		std::atomic_bool                                   ProjectionDeliveryFailed{ false };
	};

	namespace {
		auto core_session(const github_profile_session& aSession) -> core::github_window_session
		{
			return { .Profile  = aSession.BprProfile,
					 .Identity = { .Context            = { .Request = core::request_id{ 1 }, .ApplicationSession = aSession.ApplicationSession, .Profile = aSession.ProfileAuthority.Profile, .IdentityGeneration = aSession.Generation },
								   .Host               = aSession.Session.Host,
								   .Account            = aSession.Session.Viewer.Account,
								   .Capabilities       = aSession.CapabilityEvidence.Capabilities,
								   .CapabilityRevision = aSession.CapabilityEvidence.Revision },
					 .Mode     = aSession.Session.Mode };
		}
	}
	github_window_read_host::github_window_read_host(core::bpr_window_context     aWindow,
													 core::application_session_id aSession, github_pull_request_port& aReads,
													 decision_executor& aDecision, publication aPublication, github_epoch_handoff_port* aEpochs,
													 github_pull_request_port* aAnonymousReads, git_smart_transport_factory_port* aAnonymousGit, diagnostic_log_port* aLog, cached_review_overview_port* aOverviews, effect_executor* aCacheEffects, cached_review_source_port* aSources, std::shared_ptr<github_read_admission> aAdmission,
													 const body_digest_port* aBodyDigests, markdown_image_service* aImages, markdown_image_resolution_port* aImageResolution)
		: Implementation{ std::make_shared<implementation>(aWindow, aSession, aReads, aDecision, std::move(aPublication), aEpochs, aAnonymousReads, aAnonymousGit, aLog, aOverviews, aCacheEffects, aSources, std::move(aAdmission)) }
	{
		Implementation->BodyDigests = aBodyDigests;
		Implementation->attach_images(aImages, aImageResolution);
	}
	github_window_read_host::~github_window_read_host()
	{
		Implementation->Publish = { };
		shutdown();
	}
	auto github_window_read_host::adopt(const github_profile_session& aSession) -> bool
	{
		auto& host = *Implementation;
		if (host.Closing || (host.Session && *host.Session != aSession)) {
			return false;
		}
		const auto coreSession = core_session(aSession);
		if (aSession.CapabilityEvidence.Authority != github_capability_authority_key{ aSession.ProfileAuthority.Profile, aSession.ProfileAuthority.ProfileRevision, aSession.ProfileAuthority.Host, aSession.Session.Viewer.Account, aSession.ProfileAuthority.ServerContract, aSession.ProfileAuthority.ProbeContractRevision }
			|| aSession.ProfileAuthority.Profile != aSession.Session.Profile
			|| aSession.ProfileAuthority.Host != aSession.Session.Host
			|| aSession.CapabilityEvidence.Authority.Account != aSession.Session.Viewer.Account
			|| projected_capability_evidence(aSession.CapabilityEvidence) != aSession.Session.CapabilityEvidence
			|| !validate(aSession.Session, coreSession.Identity.Context).valid()
			|| (aSession.Session.Mode == core::github_access_mode::public_preview
					? aSession.AccountTransport != nullptr
					: aSession.AccountTransport == nullptr)
			|| !host.Policy.adopt(coreSession)) {
			return false;
		}
		host.Session                    = aSession;
		host.AcceptedSession            = aSession.Session;
		host.AcceptedProfileAuthority   = aSession.ProfileAuthority;
		host.AcceptedCapabilityEvidence = aSession.CapabilityEvidence;
		host.AccountTransport           = aSession.AccountTransport;
		host.RateLimits                 = aSession.Session.RateLimits;
		return true;
	}
	auto github_window_read_host::adopted_presentation() const -> std::optional<github_presentation_update>
	{
		const auto& host     = *Implementation;
		const auto& adoption = host.Policy.adoption();
		if (host.Closing || !adoption || !host.Session || host.Session->Session.Mode != core::github_access_mode::authenticated) {
			return std::nullopt;
		}
		return github_presentation_update{ .Transition = project_github_transition(*adoption), .Session = project_github_session(host.Session->Session) };
	}
	auto github_window_read_host::retire(const github_profile_session& aSession) -> bool
	{
		auto& host = *Implementation;
		if (!host.Session || *host.Session != aSession) {
			return false;
		}
		const auto retired    = host.Policy.retire(core_session(aSession));
		const auto suppressed = std::exchange(host.SuppressPublication, true);
		host.release(pull_request_cancel_cause::session_retired);
		host.SuppressPublication = suppressed;
		return retired;
	}
	void github_window_read_host::advance_request_floor(const core::request_id aNext) noexcept { Implementation->Policy.advance_request_floor(aNext); }
	void github_window_read_host::dispatch(const core::github_window_read_event& aEvent, const std::optional<core::refresh_cause> aCause)
	{
		if (!Implementation->Closing && std::holds_alternative<core::close_pull_request_intent>(aEvent)) {
			Implementation->close_pull_request();
			return;
		}
		if (!Implementation->Closing
			&& (std::holds_alternative<core::open_pull_request_intent>(aEvent)
				|| std::holds_alternative<core::refresh_pull_request_intent>(aEvent))) {
			// [[BPR-2088]]. An open asked while the shown pull request is
			// refreshed takes: the core says the refresh gives way, and it is
			// ended (and logged) before the open starts.
			if (std::holds_alternative<core::open_pull_request_intent>(aEvent) && core::github_open_supersedes_read(Implementation->State)) {
				Implementation->supersede_read();
			}
			const auto outer = std::exchange(Implementation->ReadCause, aCause);
			Implementation->dispatch_core(aEvent);
			Implementation->ReadCause = outer;
		}
	}
	void github_window_read_host::read_cached_source(std::string aPath) { Implementation->read_cached_source(std::move(aPath)); }
	void github_window_read_host::request_markdown_images(const core::markdown_image_intent& aIntent)
	{
		if (!Implementation->Closing && Implementation->Images) {
			Implementation->Images->request(aIntent);
		}
	}
	void github_window_read_host::request_identity_avatars(const std::span<const core::identity_avatar_intent> aIntents)
	{
		if (!Implementation->Closing && Implementation->Avatars) {
			Implementation->Avatars->request(aIntents);
		}
	}
	void github_window_read_host::cancel(const pull_request_cancel_cause aCause) { Implementation->cancel(aCause); }
	void github_window_read_host::share_snapshot(
		const std::span<const std::shared_ptr<github_window_read_host>> aWindows,
		const std::uint64_t                                             aSequence)
	{
		auto& source = *Implementation;
		if (source.Closing || !source.Session || !source.AcceptedSnapshot
			|| aWindows.size() > core::maximum_bpr_windows_per_profile
			|| !source.Policy.share_snapshot(source.Policy, aSequence)) {
			return;
		}
		if (std::ranges::none_of(aWindows, [this](const auto& aWindow) { return aWindow && aWindow.get() != this; })) {
			return;
		}
		// Publication can close/navigate/reauthenticate any window, or admit a
		// newer observation. Keep the payload and authority immutable across
		// callbacks; each recipient rechecks lifetime, session and sequence.
		const auto policy   = source.Policy;
		const auto session  = *source.Session;
		const auto snapshot = *source.AcceptedSnapshot;
		for (const auto& window : aWindows) {
			if (!window || window.get() == this) {
				continue;
			}
			auto& target = *window->Implementation;
			if (!target.Closing && target.Session && *target.Session == session && target.PendingInitialEpoch) {
				// A sibling's adoption shares metadata only. Deliver the
				// target's own first observation before replacing its snapshot,
				// as would happen if its queued composition ran first.
				auto candidate = target.Policy;
				if (candidate.share_snapshot(policy, aSequence)) {
					target.complete_initial_epoch_handoff(target.PendingInitialEpoch);
				}
			}
			if (target.Closing || !target.Session || *target.Session != session
				|| !target.Policy.share_snapshot(policy, aSequence)) {
				continue;
			}
			target.install_snapshot(snapshot);
			// No AcceptedSnapshot delta: this is not a provider completion and
			// must not initiate another fanout or a restoration/epoch handoff.
			target.publish_transition({ .Changed = core::github_changed_domain::pull_request }, nullptr, &*target.AcceptedSnapshot, true);
		}
	}
	void github_window_read_host::shutdown()
	{
		Implementation->Closing = true;
		Implementation->release(pull_request_cancel_cause::window_closed);
		if (Implementation->Images) {
			Implementation->Images->shutdown();
		}
		if (Implementation->Avatars) {
			Implementation->Avatars->shutdown();
		}
	}
	auto github_window_read_host::state() const noexcept -> const core::github_state& { return Implementation->State; }
	auto github_window_read_host::window() const noexcept -> core::bpr_window_context { return Implementation->Policy.window(); }
	auto github_window_read_host::markdown_link_address(const core::markdown_link_intent& aIntent, const device_authorization_browser_port* aBrowser) const
		-> std::expected<std::string, core::markdown_link_result>
	{
		try {
			return Implementation->markdown_link_address(aIntent, aBrowser != nullptr);
		} catch (...) {
			return std::unexpected(core::markdown_link_result::failed);
		}
	}
	auto github_window_read_host::markdown_in_app_link_of(const core::markdown_link_intent& aIntent, const std::span<const core::tour_remote_binding> aRoots, const bool aRightIsHead) const
		-> std::optional<markdown_in_app_link>
	{
		try {
			return Implementation->markdown_in_app_link_of(aIntent, aRoots, aRightIsHead);
		} catch (...) {
			return std::nullopt;
		}
	}
	auto github_window_read_host::open_markdown_link(const core::markdown_link_intent& aIntent, device_authorization_browser_port* aBrowser) -> core::markdown_link_result
	{
		return Implementation->open_markdown_link(aIntent, aBrowser);
	}
	auto pull_request_page_address(const core::pull_request_page& aPage) -> std::string
	{
		return "https://" + aPage.Hostname + "/" + aPage.Owner + "/" + aPage.Repository + "/pull/" + std::to_string(aPage.Number.value());
	}
	auto pull_request_commit_page_address(const core::pull_request_page& aPage, const core::git_commit_oid& aCommit) -> std::string
	{
		return pull_request_page_address(aPage) + "/commits/" + std::string{ core::canonical_hex(aCommit).view() };
	}
	auto pull_request_conflicts_page_address(const core::pull_request_page& aPage) -> std::string
	{
		return pull_request_page_address(aPage) + "/conflicts";
	}
	auto github_window_read_host::open_pull_request_conflicts_page(device_authorization_browser_port* aBrowser) -> core::markdown_link_result
	{
		return Implementation->open_pull_request_conflicts_page(aBrowser);
	}
	auto github_window_read_host::open_pull_request_commit_page(const std::string& aCommit, device_authorization_browser_port* aBrowser) -> core::markdown_link_result
	{
		return Implementation->open_pull_request_commit_page(aCommit, aBrowser);
	}
	auto github_window_read_host::open_pull_request_page(const core::markdown_context& aContext, device_authorization_browser_port* aBrowser) -> core::markdown_link_result
	{
		return Implementation->open_pull_request_page(aContext, aBrowser);
	}
	auto github_window_read_host::open_loading_pull_request_page(const loading_pull_request_page& aIntent, device_authorization_browser_port* aBrowser) -> core::markdown_link_result
	{
		return Implementation->open_loading_pull_request_page(aIntent, aBrowser);
	}
	auto github_window_read_host::accepted_snapshot() const noexcept -> const std::optional<github_pull_request_snapshot>& { return Implementation->AcceptedSnapshot; }

	auto github_window_read_host::lend_epoch_handoff(const core::application_session_id aHolder) -> std::optional<accepted_pull_request_handoff>
	{
		auto& host = *Implementation;
		if (host.Closing || aHolder.value() == 0U || aHolder == host.State.ApplicationSession || !host.AcceptedSnapshot
			|| host.State.AcceptedSnapshot != host.AcceptedSnapshot->Snapshot) {
			return std::nullopt;
		}
		auto handoff = host.make_epoch_handoff(*host.AcceptedSnapshot);
		if (!handoff) {
			return std::nullopt;
		}
		// The window's own lease is the window's. The lender mints the
		// holder's, bound to the holder's session.
		handoff->SmartGit.reset();
		handoff->ApplicationSession = aHolder;
		return handoff;
	}

	auto github_window_read_host::take_review_preflight(const core::cached_review_key& aScope)
		-> std::optional<review_preflight_observation>
	{
		auto& host = *Implementation;
		if (host.Closing || !host.AcceptedSnapshot || !host.PreparedPreflight || host.PreparedPreflight->Scope != aScope) {
			return std::nullopt;
		}
		const auto& snapshot = *host.AcceptedSnapshot;
		const auto& prepared = host.PreparedPreflight->Observation;
		if (host.State.AcceptedSnapshot != snapshot.Snapshot || prepared.Snapshot != snapshot.Snapshot
			|| prepared.Account != snapshot.Account || prepared.Head != snapshot.PullRequest.HeadOid.value()
			|| prepared.Submitter != snapshot.Viewer.Actor.value()) {
			return std::nullopt;
		}
		auto observation = std::move(host.PreparedPreflight->Observation);
		host.PreparedPreflight.reset();
		return observation;
	}

	void github_window_read_host::observe_access_loss(access_loss_observer aObserver) { Implementation->AccessLoss = std::move(aObserver); }

	void github_window_read_host::count_merges(std::vector<github_merge_to_count> aMerges, github_merge_count_handler aDone)
	{
		auto& host = *Implementation;
		if (!aDone) {
			return;
		}
		if (aMerges.empty() || !host.LastProvider || !host.AcceptedSnapshot || host.LastProvider->Mode != core::github_access_mode::authenticated) {
			aDone({ });
			return;
		}
		auto  request = github_merge_count_request{ .Read = *host.LastProvider, .Repository = host.AcceptedSnapshot->Repository.Repository, .Merges = std::move(aMerges) };
		auto  weak    = std::weak_ptr<implementation>{ Implementation };
		auto* lane    = &host.DecisionLane;
		try {
			host.pull_request_port_for(request.Read).count_merges(std::move(request), [weak, lane, done = std::move(aDone)](std::vector<std::pair<std::string, std::uint64_t>> aCounts) mutable {
				if (weak.expired()) {
					return;
				}
				try {
					lane->post([weak, answer = std::move(done), counts = std::move(aCounts)]() mutable {
						if (weak.lock()) {
							answer(std::move(counts));
						}
					});
				} catch (...) {
				}
			});
		} catch (...) {
		}
	}
	void github_window_read_host::probe_freshness(std::function<void(core::freshness_answer)> aDone)
	{
		auto& host = *Implementation;
		if (!aDone) {
			return;
		}
		const auto request = host.LastProvider ? host.LastProvider->Context.Request : core::request_id{ };
		if (!host.LastProvider || !host.AcceptedSnapshot || host.LastProvider->Mode != core::github_access_mode::authenticated || host.State.PendingPullRequest.has_value()) {
			host.record_freshness(request, core::freshness_answer::unknown);
			aDone(core::freshness_answer::unknown);
			return;
		}
		auto  asked = github_freshness_request{ .Read = *host.LastProvider, .Repository = host.AcceptedSnapshot->Repository.Repository };
		auto  weak  = std::weak_ptr<implementation>{ Implementation };
		auto* lane  = &host.DecisionLane;
		auto  done  = std::make_shared<std::function<void(core::freshness_answer)>>(std::move(aDone));
		// What was shown when the answer arrives is what it is compared with:
		// a read that landed meanwhile is the newer baseline, and one still
		// running makes the answer unknown.
		const auto settle = [weak, request, done](std::optional<core::pull_request_stamp> aStamp) {
			auto locked = weak.lock();
			if (!locked) {
				return;
			}
			auto answer = core::freshness_answer::unknown;
			if (locked->AcceptedSnapshot && !locked->State.PendingPullRequest.has_value()) {
				answer = core::compare_freshness(freshness_stamp_of(*locked->AcceptedSnapshot), aStamp);
			}
			locked->record_freshness(request, answer);
			(*done)(answer);
		};
		try {
			host.pull_request_port_for(asked.Read).probe_freshness(std::move(asked), [lane, settle](std::optional<core::pull_request_stamp> aStamp) mutable {
				try {
					lane->post([settle, stamp = std::move(aStamp)]() mutable { settle(std::move(stamp)); });
				} catch (...) {
				}
			});
		} catch (...) {
			settle(std::nullopt);
		}
	}
	auto github_window_read_host::mutation_transport() const noexcept -> review_mutation_transport { return Implementation->ReviewMutationTransport; }
	auto github_window_read_host::rate_limits() const noexcept -> const github_rate_limit_state& { return Implementation->RateLimits; }
	auto github_window_read_host::is_quiescent() const noexcept -> bool { return Implementation->Outstanding == 0 && (!Implementation->Images || Implementation->Images->quiescent()); }
	auto github_window_read_host::projection_delivery_failed() const noexcept -> bool { return Implementation->ProjectionDeliveryFailed; }
	auto github_window_read_host::epoch_handoff_delivery_failed() const noexcept -> bool { return Implementation->EpochHandoffDeliveryFailed; }
	auto github_window_read_host::epoch_handoff_unavailable() const noexcept -> bool { return Implementation->EpochHandoffUnavailable; }
}
