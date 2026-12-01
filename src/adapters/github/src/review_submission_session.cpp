#include "review_submission_session.hpp"
#include "bpr/application/operation_diagnostics.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <concepts>
#include <limits>
#include <type_traits>
#include <utility>

namespace bpr::adapters::github::detail {
	namespace {
		using reason = core::review_submission_unknown_reason;
		/// [[BPR-1540]]. The hundreds digit of an HTTP status, 0 outside 200 to 599.
		[[nodiscard]] auto status_class(const int aStatus) noexcept -> std::uint8_t
		{
			return aStatus >= 200 && aStatus <= 599 ? static_cast<std::uint8_t>(aStatus / 100) : std::uint8_t{ 0U };
		}
		auto wire_input(const application::review_submission_request& aRequest) -> review_submission_request
		{
			return { .Target = aRequest.LiveBinding->Target, .ActingIdentity = aRequest.LiveBinding->ActingIdentity, .Disposition = aRequest.Proposal.Disposition, .Body = aRequest.Proposal.Body, .Comments = aRequest.Proposal.Comments };
		}
		auto result(const application::review_submission_request& aRequest, application::review_submission_publication aPublication = application::review_submission_publication::indeterminate, application::review_mutation_failure aFailure = application::review_mutation_failure::unavailable) -> application::review_submission_result { return { .Request = aRequest, .Publication = aPublication, .Failure = aFailure }; }
		/// [[BPR-1538]]. Where a listed comment was written at `aHead`, or
		/// none when it was written at another commit.
		struct written_place
		{
			std::uint32_t                Line = 0U;
			std::optional<std::uint32_t> StartLine;
		};
		auto written_at(const review_comment_collection_entry& aComment, const std::string_view aHead) -> std::optional<written_place>
		{
			if (aComment.OriginalLine) {
				if (aComment.OriginalCommitId != aHead) {
					return std::nullopt;
				}
				return written_place{ .Line = *aComment.OriginalLine, .StartLine = aComment.OriginalStartLine };
			}
			if (aComment.CommitId != aHead || !aComment.Line) {
				return std::nullopt;
			}
			return written_place{ .Line = *aComment.Line, .StartLine = aComment.StartLine };
		}
		/// [[BPR-1715]]. What a POST's completion says GitHub answered,
		/// in the same shape whichever transport carried it: the GitHub CLI
		/// gives an HTTP error status as an answer, the native transport as an
		/// error with its status.
		auto post_answer(const github_mutation_wire_completion& aCompletion, const std::int64_t aNow) -> core::review_submission_post_record
		{
			auto status = 0;
			if (const auto* answered = std::get_if<github_mutation_wire_success>(&aCompletion)) {
				status = answered->Response.Status;
			} else if (const auto* failed = std::get_if<github_mutation_wire_error>(&aCompletion)) {
				status = failed->HttpStatus;
			}
			switch (status_class(status)) {
			case 2U: return { .Answer = core::review_submission_post_answer::success, .StatusClass = 2U, .RecordedUtcMs = aNow };
			case 3U:
			case 4U:
			case 5U: return { .Answer = core::review_submission_post_answer::error_status, .StatusClass = status_class(status), .RecordedUtcMs = aNow };
			default: return { .Answer = core::review_submission_post_answer::no_answer, .RecordedUtcMs = aNow };
			}
		}
		/// [[BPR-2263]]. `aResult`, refused by this session before its request
		/// could leave, for `aReason`.
		auto refused(application::review_submission_result aResult, const core::review_submission_refusal_reason aReason, const core::review_submission_refusal_part aPart = core::review_submission_refusal_part::none, const std::uint16_t aComment = 0U) -> application::review_submission_result
		{
			aResult.Refused = core::review_submission_refusal{ .Check = core::review_submission_refusal_check::session, .Reason = aReason, .Part = aPart, .Comment = aComment };
			return aResult;
		}
		/// [[BPR-2263]]. Why a read before the POST refused the review, by
		/// the failure it ended with and the reason the session noted.
		auto read_refusal(const application::review_mutation_failure aFailure, const std::optional<core::review_submission_unknown_diagnosis>& aWhy) -> core::review_submission_refusal_reason
		{
			using why = core::review_submission_refusal_reason;
			switch (aFailure) {
			case application::review_mutation_failure::stale_head:   return why::stale_head;
			case application::review_mutation_failure::target_moved: return why::target_moved;
			case application::review_mutation_failure::cancelled:    return why::request_stopped;
			case application::review_mutation_failure::undesignated_target:
				return aWhy && aWhy->Reason == reason::account_mismatch ? why::identity_mismatch_account : aWhy && aWhy->Reason == reason::pull_request_mismatch ? why::identity_mismatch_pull_request
																																								 : why::connection_unavailable;
			default: return why::connection_unavailable;
			}
		}
		auto receipt(const review_submission_observation& aReview) -> application::review_submission_receipt { return { .ReviewDatabaseId = application::review_database_id{ aReview.ReviewDatabaseId }, .ReviewNodeId = aReview.ReviewNodeId, .Target = aReview.Target.Semantic, .ActingAccount = aReview.Author.Account, .Disposition = aReview.Disposition }; }
	}
	review_submission_session::review_submission_session(github_mutation_wire_transport& aTransport, live_review_mutation_configuration aConfiguration, application::review_mutation_transport aLease, std::unique_ptr<application::review_submission_recovery_port> aRecovery,
														 std::shared_ptr<application::diagnostic_log_port> aLog, std::function<std::int64_t()> aClock)
		: Transport{ &aTransport }
		, Configuration{ std::move(aConfiguration) }
		, Lease{ std::move(aLease) }
		, Recovery{ std::move(aRecovery) }
		, Log{ std::move(aLog) }
		, Clock{ std::move(aClock) }
	{ }
	auto review_submission_session::now() const -> std::int64_t
	{
		if (Clock) {
			return Clock();
		}
		return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
	}
	void review_submission_session::note(const core::review_submission_unknown_reason aReason, const std::uint8_t aHttpClass)
	{
		if (!Why) {
			Why = core::review_submission_unknown_diagnosis{ .Reason = aReason, .HttpStatusClass = aHttpClass };
		}
	}
	void review_submission_session::note_completion(const github_mutation_wire_completion& aCompletion)
	{
		if (std::holds_alternative<github_mutation_wire_cancelled>(aCompletion)) {
			note(reason::cancelled);
			return;
		}
		if (const auto* success = std::get_if<github_mutation_wire_success>(&aCompletion)) {
			const auto status = success->Response.Status;
			note(status == 429 ? reason::rate_limited : reason::http_status, status_class(status));
			return;
		}
		const auto& error = std::get<github_mutation_wire_error>(aCompletion);
		if (error.ProviderFailure) {
			switch (*error.ProviderFailure) {
			case application::github_provider_failure::rate_limit:      note(reason::rate_limited, status_class(error.HttpStatus)); return;
			case application::github_provider_failure::timeout:         note(reason::timeout); return;
			case application::github_provider_failure::network:
			case application::github_provider_failure::certificate:
			case application::github_provider_failure::redirect:        note(reason::network, status_class(error.HttpStatus)); return;
			case application::github_provider_failure::authentication:
			case application::github_provider_failure::permission:
			case application::github_provider_failure::vault:
			case application::github_provider_failure::cli_unavailable:
			case application::github_provider_failure::process_startup: note(reason::connection_unavailable, status_class(error.HttpStatus)); return;
			default:                                                    break;
			}
		}
		if (error.HttpStatus != 0U) {
			note(error.HttpStatus == 429U ? reason::rate_limited : reason::http_status, status_class(error.HttpStatus));
			return;
		}
		switch (error.Failure) {
		case application::review_mutation_failure::cancelled:              note(reason::cancelled); return;
		case application::review_mutation_failure::credential_unavailable:
		case application::review_mutation_failure::credential_tool_failed: note(reason::connection_unavailable); return;
		default:                                                           note(reason::network); return;
		}
	}
	void review_submission_session::log_ending(const application::review_submission_result& aResult)
	{
		using ending = core::review_submission_ending;
		if (!Log) {
			return;
		}
		const auto published = aResult.Publication == application::review_submission_publication::published;
		const auto refused   = !published && aResult.Failure == application::review_mutation_failure::refused_by_server;
		auto       ended     = ending::not_sent;
		if (published) {
			ended = ending::published;
		} else if (refused) {
			ended = ending::refused;
		} else if (Settled) {
			ended = ending::settled;
		}
		auto diagnosis = core::review_submission_ending_diagnosis{
			.Ending          = ended,
			.Run             = Submitting ? core::review_submission_run::submit : core::review_submission_run::check,
			.PostAnswer      = PostAnswer,
			.PostStatusClass = PostStatusClass,
			.Comments        = static_cast<std::uint16_t>(std::min<std::size_t>(aResult.Request.Proposal.Comments.size(), core::maximum_review_submission_comments)),
			.Duplicate       = published && aResult.Duplicate,
		};
		// A Check status or restart sends nothing; the answer that settled
		// it is the one the attempt kept.
		if (PostAnswer == core::review_submission_post_answer::not_sent && SettledPost && core::valid(*SettledPost)) {
			diagnosis.PostAnswer      = SettledPost->Answer;
			diagnosis.PostStatusClass = SettledPost->StatusClass;
		}
		if (refused) {
			diagnosis.Refusal = aResult.Refusal == application::review_submission_refusal::unplaceable_line ? core::review_submission_ending_refusal::unplaceable_line : core::review_submission_ending_refusal::review;
		}
		// [[BPR-2263]]. Each failure its own stop, and the check that
		// refused it with its reason.
		if (diagnosis.Ending == ending::not_sent) {
			diagnosis.Stop  = application::review_submission_stop_of(aResult.Failure);
			diagnosis.Cause = aResult.Refused;
		}
		application::record_review_submission_ending(Log.get(), diagnosis, PostStatus);
	}
	void review_submission_session::explain(application::review_submission_result& aResult)
	{
		if (aResult.Publication != application::review_submission_publication::indeterminate) {
			aResult.Unknown.reset();
			log_ending(aResult);
			return;
		}
		auto diagnosis             = Why.value_or(core::review_submission_unknown_diagnosis{ .Reason = reason::connection_unavailable });
		diagnosis.PostAnswer       = PostAnswer;
		diagnosis.PostStatusClass  = PostStatusClass;
		diagnosis.CommentsExpected = static_cast<std::uint16_t>(std::min<std::size_t>(aResult.Request.Proposal.Comments.size(), core::maximum_review_submission_comments));
		diagnosis.PagesRead        = Pages;
		diagnosis.CandidateReviews = Candidates;
		diagnosis.CommentsMatched  = std::min({ diagnosis.CommentsMatched, diagnosis.CommentsExpected, diagnosis.CommentsFound });
		if (!core::valid(diagnosis)) {
			return;
		}
		aResult.Unknown = diagnosis;
		// Kept with the attempt when there is one; nothing else is written.
		if (Recovery && application::valid(aResult.Request)) {
			static_cast<void>(Recovery->note_unknown(aResult.Request.IdempotencyKey, application::review_submission_request_fingerprint(aResult.Request), diagnosis));
		}
		if (Log) {
			auto       event = application::diagnostic_event{ .Operation = application::diagnostic_operation::review_submission, .Outcome = application::diagnostic_outcome::failed };
			const auto text  = core::describe(diagnosis);
			if (text.size() <= event.Summary.Text.size()) {
				std::ranges::copy(text, event.Summary.Text.begin());
				event.Summary.Size  = static_cast<std::uint16_t>(text.size());
				event.Summary.State = application::diagnostic_summary_state::sanitized;
			}
			event.ReviewSubmission = diagnosis;
			static_cast<void>(Log->record(event));
		}
	}
	auto review_submission_session::perform(review_mutation_wire_request aWire, std::stop_token aStop, github_mutation_transmission_witness aWitness) -> github_mutation_wire_completion
	{
		const auto* staged = std::get_if<application::staged_review_request>(&aWire.Semantic);
		const auto  stage  = staged ? application::tour_stage(staged->Operation) : aWire.Operation == review_mutation_operation::observe_review_comments ? core::tour_publication_stage::list_comments
																																						 : core::tour_publication_stage::identity_check;
		if (ActiveTourTrace) {
			application::record_tour_publication(Log.get(), stage, ActiveTourTrace, nullptr, true);
		}
		const auto write    = static_cast<bool>(aWitness);
		auto       dispatch = [&]() -> github_mutation_wire_completion {
			if (aStop.stop_requested()) {
				return github_mutation_wire_cancelled{ };
			}
			if (!Lease || !Lease->active() || !valid(Configuration) || !validate_outbound_review_mutation_request(aWire)) {
				return github_mutation_wire_error{ };
			}
			return Transport->perform_review_mutation({ .Context = Configuration.CredentialContext, .Wire = std::move(aWire) }, aStop, std::move(aWitness));
		};
		auto completion = dispatch();
		if (ActiveTourTrace) {
			auto          failure = core::operation_failure::none;
			std::uint16_t status  = 0;
			bool          written = false;
			if (const auto* success = std::get_if<github_mutation_wire_success>(&completion)) {
				written = write;
				status  = success->Response.Status >= 100 && success->Response.Status <= 599 ? static_cast<std::uint16_t>(success->Response.Status) : 0;
				if (success->Response.Status >= 300) {
					failure = core::operation_failure::refused_by_server;
				}
			} else if (const auto* error = std::get_if<github_mutation_wire_error>(&completion)) {
				written = write && error->Transmission != github_mutation_transmission::definitely_not_sent;
				failure = application::operation_failure_of(error->Failure);
				status  = error->HttpStatus;
			} else {
				written = write && std::get<github_mutation_wire_cancelled>(completion).Transmission != github_mutation_transmission::definitely_not_sent;
				failure = core::operation_failure::cancelled;
			}
			application::record_tour_publication(Log.get(), stage, ActiveTourTrace, nullptr, false, failure, status, written);
		}
		return completion;
	}
	auto review_submission_session::observe_exact(std::stop_token aStop, bool aHistorical, bool aLeftLine, std::optional<staged_read_failure>* aReadFailure) -> std::expected<void, application::review_mutation_failure>
	{
		if (aReadFailure) {
			aReadFailure->reset();
		}
		const auto wireFailed   = [&](const github_mutation_wire_completion& aAnswer) { if(aReadFailure) { *aReadFailure=staged_failure(aAnswer); } };
		const auto decodeFailed = [&](review_mutation_contract_failure aFailure, int aStatus) {
			if (aReadFailure && aFailure != review_mutation_contract_failure::identity_mismatch) {
				*aReadFailure = staged_failure(application::review_mutation_failure::malformed_response, static_cast<std::uint16_t>(aStatus));
			}
		};
		const auto compileFailed = [&] { if(aReadFailure) { *aReadFailure=staged_failure(application::review_mutation_failure::unsupported); } };

		auto viewer = compile_viewer_observation_request(Configuration.ActingIdentity, Configuration.Target.ServerContract);
		if (!viewer) {
			compileFailed();
			return std::unexpected(application::review_mutation_failure::unavailable);
		}
		auto  observedViewer = perform(*viewer, aStop);
		auto* viewerSuccess  = std::get_if<github_mutation_wire_success>(&observedViewer);
		if (!viewerSuccess || viewerSuccess->Response.Status != 200) {
			wireFailed(observedViewer);
			note_completion(observedViewer);
			return std::unexpected(application::review_mutation_failure::undesignated_target);
		}
		const auto viewerParsed = parse_viewer_observation(viewerSuccess->Response, Configuration.ActingIdentity);
		if (!viewerParsed) {
			decodeFailed(viewerParsed.error(), viewerSuccess->Response.Status);
			note(reason::account_mismatch);
			return std::unexpected(application::review_mutation_failure::undesignated_target);
		}
		auto target = compile_target_observation_request(Configuration.Target, Configuration.Target.ServerContract);
		if (!target) {
			compileFailed();
			return std::unexpected(application::review_mutation_failure::unavailable);
		}
		auto  observedTarget = perform(*target, aStop);
		auto* targetSuccess  = std::get_if<github_mutation_wire_success>(&observedTarget);
		if (!targetSuccess || targetSuccess->Response.Status != 200) {
			wireFailed(observedTarget);
			note_completion(observedTarget);
			return std::unexpected(application::review_mutation_failure::unavailable);
		}
		if (aHistorical) {
			const auto historical = parse_review_submission_recovery_target(targetSuccess->Response, Configuration.Target);
			if (!historical) {
				decodeFailed(historical.error(), targetSuccess->Response.Status);
				note(reason::pull_request_mismatch);
				return std::unexpected(application::review_mutation_failure::undesignated_target);
			}
			return { };
		}
		auto parsed = parse_target_observation(targetSuccess->Response, Configuration.Target);
		if (!parsed) {
			decodeFailed(parsed.error(), targetSuccess->Response.Status);
			note(reason::pull_request_mismatch);
			return std::unexpected(application::review_mutation_failure::undesignated_target);
		}
		if (parsed->Target.Semantic.ExpectedHead != Configuration.Target.Semantic.ExpectedHead) {
			return std::unexpected(application::review_mutation_failure::stale_head);
		}
		if (!aLeftLine) {
			return { };
		}
		// [[BPR-1560]], [[BPR-1572]]. A LEFT line is numbered in the merge
		// base GitHub compares the pull request from: the base branch's merge
		// base, or, when that names another commit, the recorded base's while
		// GitHub's commit count is that pair's and the base branch only moved
		// forward from the recorded base to the tip its answer resolved. The
		// pull request is then read again and must be unchanged.
		const auto observe = [&](const application::review_mutation_target_binding& aBinding, const merge_base_observation_basis aBasis)
			-> std::expected<merge_base_observation, application::review_mutation_failure> {
			auto request = compile_merge_base_observation_request(aBinding, Configuration.Target.ServerContract, aBasis);
			if (!request) {
				compileFailed();
				return std::unexpected(application::review_mutation_failure::unavailable);
			}
			auto  observed = perform(*request, aStop);
			auto* success  = std::get_if<github_mutation_wire_success>(&observed);
			if (!success || success->Response.Status != 200) {
				wireFailed(observed);
				note_completion(observed);
				return std::unexpected(application::review_mutation_failure::unavailable);
			}
			const auto current = parse_merge_base_observation(success->Response, aBinding, aBasis);
			if (!current) {
				decodeFailed(current.error(), success->Response.Status);
				note(reason::pull_request_mismatch);
				return std::unexpected(application::review_mutation_failure::undesignated_target);
			}
			return *current;
		};
		const auto branch = observe(Configuration.Target, merge_base_observation_basis::base_branch);
		if (!branch) {
			return std::unexpected(branch.error());
		}
		const auto agrees   = branch->MergeBase == application::comparison_base(Configuration.Target);
		auto       recorded = std::optional<merge_base_observation>{ };
		auto       ancestry = std::optional<merge_base_observation>{ };
		if (!agrees) {
			auto recordedAnswer = observe(Configuration.Target, merge_base_observation_basis::recorded_base);
			if (!recordedAnswer) {
				return std::unexpected(recordedAnswer.error());
			}
			recorded            = *recordedAnswer;
			auto ancestryAnswer = observe(merge_base_ancestry_binding(Configuration.Target, branch->BaseCommit), merge_base_observation_basis::base_ancestry);
			if (!ancestryAnswer) {
				return std::unexpected(ancestryAnswer.error());
			}
			ancestry = *ancestryAnswer;
		}
		// The pull request read again, the last read before the write, on
		// either path, and classified as the first read is; a recorded base
		// GitHub replaced under the merge-base reads is the target moving.
		auto  again        = perform(*target, aStop);
		auto* againSuccess = std::get_if<github_mutation_wire_success>(&again);
		if (!againSuccess || againSuccess->Response.Status != 200) {
			wireFailed(again);
			note_completion(again);
			return std::unexpected(application::review_mutation_failure::unavailable);
		}
		const auto confirmed = parse_target_observation(againSuccess->Response, Configuration.Target);
		if (!confirmed) {
			decodeFailed(confirmed.error(), againSuccess->Response.Status);
			if (target_recorded_base_moved(againSuccess->Response, Configuration.Target)) {
				return std::unexpected(application::review_mutation_failure::target_moved);
			}
			note(reason::pull_request_mismatch);
			return std::unexpected(application::review_mutation_failure::undesignated_target);
		}
		if (confirmed->Target.Semantic.ExpectedHead != Configuration.Target.Semantic.ExpectedHead) {
			return std::unexpected(application::review_mutation_failure::stale_head);
		}
		if (!agrees && (confirmed->Commits != parsed->Commits || !left_lines_numbered_in_comparison_base(Configuration.Target, *branch, recorded, ancestry, parsed->Commits))) {
			return std::unexpected(application::review_mutation_failure::target_moved);
		}
		return { };
	}
	auto review_submission_session::observe_reviews(const application::review_submission_request& aRequest, std::stop_token aStop) -> review_mutation_parse_result<review_submission_reconciliation>
	{
		auto wire = compile_review_submission_observation_request(wire_input(aRequest), Configuration.Target.ServerContract);
		if (!wire) {
			note(reason::review_list_unreadable);
			return std::unexpected(wire.error());
		}
		auto  completion = perform(*wire, aStop);
		auto* success    = std::get_if<github_mutation_wire_success>(&completion);
		if (success == nullptr || success->Response.Status != 200) {
			note_completion(completion);
			return std::unexpected(review_mutation_contract_failure::invalid_status);
		}
		auto parsed = parse_review_submission_observations(success->Response, wire_input(aRequest));
		if (!parsed) {
			// [[BPR-1540]]. The list is refused whole; say how.
			const auto paged = std::ranges::any_of(success->Response.Headers, [](const http_header& aHeader) {
				return aHeader.Name.size() == 4U && std::ranges::equal(aHeader.Name, std::string_view{ "link" }, [](const unsigned char aLeft, const unsigned char aRight) { return std::tolower(aLeft) == aRight; });
			});
			note(paged ? reason::review_list_paged : parsed.error() == review_mutation_contract_failure::response_limit ? reason::review_list_too_large
																														: reason::review_list_unreadable);
		}
		return parsed;
	}
	auto review_submission_session::finish_known(const application::review_submission_recovery_record& aRecord, std::stop_token aStop, bool aDuplicate) -> application::review_submission_result
	{
		auto outcome = result(aRecord.Request);
		if (!application::valid(aRecord)) {
			note(reason::local_record_unavailable);
			return outcome;
		}
		if (aRecord.Receipt) {
			outcome.Publication = application::review_submission_publication::published;
			outcome.Receipt     = aRecord.Receipt;
			outcome.Duplicate   = true;
			return outcome;
		}
		if (aRecord.Transmission == application::review_mutation_recovery_transmission::prepared && aRecord.State == application::review_mutation_recovery_state::unresolved) {
			// [[BPR-1345]]. Its witness never admitted the POST, so nothing
			// left this computer: it was definitely not published, and is
			// withdrawn rather than restored as unfinished at every start.
			if (Recovery->withdraw(aRecord.Request.IdempotencyKey, aRecord.RequestFingerprint)) {
				outcome.Publication = application::review_submission_publication::definitely_not_published;
			} else {
				note(reason::local_record_unavailable);
			}
			return outcome;
		}
		if (aRecord.Transmission != application::review_mutation_recovery_transmission::possibly_transmitted || !aRecord.BaselineReviewIds) {
			note(reason::local_record_unavailable);
			return outcome;
		}
		auto observed = observe_reviews(aRecord.Request, aStop);
		if (!observed) {
			return outcome;
		}
		return resolve_observed(aRecord, *observed, aDuplicate, aStop, aRecord.Post);
	}
	auto review_submission_session::observe_comment_collection(std::stop_token aStop, std::optional<staged_read_failure>* aReadFailure) -> review_mutation_parse_result<std::vector<review_comment_collection_entry>>
	{
		if (aReadFailure) {
			aReadFailure->reset();
		}
		const auto failed = [&](application::review_mutation_failure aFailure, std::optional<std::uint16_t> aStatus = { }) {
			if (aReadFailure) {
				*aReadFailure = staged_failure(aFailure, aStatus, application::staged_review_operation::list_comments);
			}
		};

		auto        result = std::vector<review_comment_collection_entry>{ };
		std::size_t bytes  = 0U;
		for (std::uint32_t page = 1U; page <= maximum_review_comment_collection_pages; ++page) {
			const auto wire = compile_review_comment_collection_request(Configuration.Target, Configuration.Target.ServerContract, page);
			if (!wire) {
				failed(application::review_mutation_failure::unsupported);
				return std::unexpected(wire.error());
			}
			const auto  completion = perform(*wire, aStop);
			const auto* success    = std::get_if<github_mutation_wire_success>(&completion);
			if (success == nullptr || success->Response.Status != 200) {
				if (aReadFailure) {
					*aReadFailure = staged_failure(completion, application::staged_review_operation::list_comments);
				}
				note_completion(completion);
				return std::unexpected(review_mutation_contract_failure::invalid_status);
			}
			Pages = static_cast<std::uint16_t>(Pages + 1U);
			bytes += success->Response.Body.size();
			if (bytes > maximum_review_mutation_list_response_bytes * maximum_review_comment_collection_pages) {
				failed(application::review_mutation_failure::malformed_response, static_cast<std::uint16_t>(success->Response.Status));
				note(reason::comment_page_too_large);
				return std::unexpected(review_mutation_contract_failure::response_limit);
			}
			auto parsed = parse_review_comment_collection(success->Response, Configuration.Target, page);
			if (!parsed) {
				failed(application::review_mutation_failure::malformed_response, static_cast<std::uint16_t>(success->Response.Status));
				// [[BPR-1540]]. A page refused, by size, by its next link, or
				// as not GitHub's list.
				note(parsed.error() == review_mutation_contract_failure::response_limit           ? reason::comment_page_too_large
						 : parsed.error() == review_mutation_contract_failure::collection_limit   ? reason::comment_collection_too_long
						 : parsed.error() == review_mutation_contract_failure::unexpected_headers ? reason::comment_page_link_refused
																								  : reason::comment_page_unreadable);
				return std::unexpected(parsed.error());
			}
			for (auto& comment : parsed->Comments) {
				if (std::ranges::any_of(result, [&comment](const review_comment_collection_entry& aSeen) { return aSeen.Id == comment.Id || aSeen.NodeId == comment.NodeId; })) {
					failed(application::review_mutation_failure::malformed_response, static_cast<std::uint16_t>(success->Response.Status));
					note(reason::comment_page_unreadable);
					return std::unexpected(review_mutation_contract_failure::identity_mismatch);
				}
				result.push_back(std::move(comment));
			}
			if (!parsed->HasNext) {
				return result;
			}
		}
		failed(application::review_mutation_failure::malformed_response);
		note(reason::comment_collection_too_long);
		return std::unexpected(review_mutation_contract_failure::response_limit);
	}
	auto review_submission_session::carries_exactly(const application::review_submission_request& aRequest, const application::review_database_id aReview, std::stop_token aStop) -> bool
	{
		// GitHub's list of one review's comments has no line or side (seen on
		// MikeMarcin/BPR-Test#44 and #45, 2026-10-09); the pull request's
		// comment collection names each comment's review, path, lines and side.
		const auto listed = observe_comment_collection(aStop);
		if (!listed) {
			return false;
		}
		// [[BPR-1538]]. Held to the head the review was written on, not the
		// head this session observes now: after a push GitHub moves a
		// comment's `commit_id` and `line`, or leaves the comment outdated
		// with no line, so Check status could never match it. Where the
		// comment was written (`original_commit_id`, `original_line`,
		// `original_start_line`) does not move. A server that names no
		// original line is held to the current position at that head.
		const auto head      = core::canonical_hex(aRequest.Proposal.Target.ExpectedHead);
		const auto held      = std::ranges::count_if(*listed, [aReview](const review_comment_collection_entry& aComment) { return aComment.Review == aReview.value(); });
		auto       unmatched = std::vector<const review_comment_collection_entry*>{ };
		// [[BPR-1540]]. Says how many comments the review holds and how many
		// matched when the match stops.
		const auto mismatch = [this, held](const core::review_submission_unknown_reason aReason, const std::size_t aMatched) {
			if (!Why) {
				note(aReason);
				Why->CommentsFound   = static_cast<std::uint16_t>(std::min<std::ptrdiff_t>(held, std::numeric_limits<std::uint16_t>::max()));
				Why->CommentsMatched = static_cast<std::uint16_t>(std::min<std::size_t>(aMatched, Why->CommentsFound));
			}
			return false;
		};
		for (const auto& comment : *listed) {
			if (comment.Review != aReview.value()) {
				continue;
			}
			// [[BPR-2457]]. A file comment has no line: it was written on
			// the file at the review's head.
			if (comment.OnFile) {
				if ((comment.CommitId != head.view() && comment.OriginalCommitId != head.view()) || comment.Reply || comment.Author != Configuration.ActingIdentity.DatabaseId
					|| comment.Login != Configuration.ActingIdentity.Login) {
					return mismatch(core::review_submission_unknown_reason::comments_mismatch, 0U);
				}
				unmatched.push_back(&comment);
				continue;
			}
			if (!written_at(comment, head.view())) {
				// Moved off the review's head with no original position named,
				// or written at another commit.
				return mismatch(!comment.OriginalLine && comment.CommitId != head.view() ? core::review_submission_unknown_reason::comment_moved_without_original_position
																						 : core::review_submission_unknown_reason::comments_mismatch,
								0U);
			}
			if (comment.Reply || !comment.OnLine || comment.Author != Configuration.ActingIdentity.DatabaseId || comment.Login != Configuration.ActingIdentity.Login) {
				return mismatch(core::review_submission_unknown_reason::comments_mismatch, 0U);
			}
			unmatched.push_back(&comment);
		}
		if (unmatched.size() != aRequest.Proposal.Comments.size()) {
			return mismatch(core::review_submission_unknown_reason::comments_mismatch, 0U);
		}
		auto matched = std::size_t{ 0U };
		const auto input = wire_input(aRequest);
		for (const auto& sent : aRequest.Proposal.Comments) {
			const auto fileBody = sent.FileSubject ? review_file_comment_body(input, sent) : std::nullopt;
			const auto found    = std::ranges::find_if(unmatched, [&sent, &head, &fileBody](const review_comment_collection_entry* aComment) {
				if (sent.FileSubject) {
					return aComment->OnFile && fileBody && aComment->Path == sent.Path && aComment->Body == *fileBody;
				}
				const auto written = written_at(*aComment, head.view());
				return written && aComment->Path == sent.Path && aComment->Side == sent.Side && written->Line == sent.Line && written->StartLine == sent.StartLine
					&& (!aComment->StartSide || aComment->StartSide == std::optional{ sent.Side }) && aComment->Body == sent.Body;
			});
			if (found == unmatched.end()) {
				return mismatch(core::review_submission_unknown_reason::comments_mismatch, matched);
			}
			unmatched.erase(found);
			++matched;
		}
		return unmatched.empty() || mismatch(core::review_submission_unknown_reason::comments_mismatch, matched);
	}
	auto review_submission_session::could_be_listed(const application::review_submission_recovery_record& aRecord, const review_submission_reconciliation& aObserved, std::stop_token aStop) -> bool
	{
		const auto fresh = [&aRecord](const application::review_database_id aReview) { return !std::ranges::binary_search(*aRecord.BaselineReviewIds, aReview); };
		if (std::ranges::any_of(aObserved.UncertainReviews, fresh)) {
			return true;
		}
		auto exact = std::vector<std::uint64_t>{ };
		for (const auto& review : aObserved.ExactReviews) {
			if (fresh(application::review_database_id{ review.ReviewDatabaseId })) {
				exact.push_back(review.ReviewDatabaseId);
			}
		}
		if (exact.empty()) {
			return false;
		}
		const auto carried = aRecord.Request.Proposal.Comments.size();
		if (carried == 0U) {
			return true;
		}
		// GitHub creates a review whole: one this attempt created holds
		// every comment it carried, so an exact review that holds another
		// number of comments is another review of mine.
		const auto listed = observe_comment_collection(aStop);
		if (!listed) {
			return true;
		}
		return std::ranges::any_of(exact, [&listed, carried](const std::uint64_t aReview) {
			return static_cast<std::size_t>(std::ranges::count_if(*listed, [aReview](const review_comment_collection_entry& aComment) { return aComment.Review == aReview; })) == carried;
		});
	}
	auto review_submission_session::resolve_observed(const application::review_submission_recovery_record& aRecord, const review_submission_reconciliation& aObserved, bool aDuplicate, std::stop_token aStop,
													 const std::optional<core::review_submission_post_record>& aPost) -> application::review_submission_result
	{
		auto                                                  outcome = result(aRecord.Request);
		std::optional<application::review_submission_receipt> candidate;
		// [[BPR-1540]]. How many new reviews of mine match.
		Candidates   = static_cast<std::uint16_t>(std::ranges::count_if(aObserved.ExactReviews, [&aRecord](const review_submission_observation& aReview) {
			return !std::ranges::binary_search(*aRecord.BaselineReviewIds, application::review_database_id{ aReview.ReviewDatabaseId });
		}));
		auto several = false;
		for (const auto& review : aObserved.ExactReviews) {
			const auto current = receipt(review);
			if (std::ranges::binary_search(*aRecord.BaselineReviewIds, current.ReviewDatabaseId)) {
				continue;
			}
			if (candidate) {
				several = true;
				break;
			}
			candidate = current;
		}
		// [[BPR-1345]]. A review that carried line comments is this one only
		// if GitHub holds exactly those comments in it: a single comment
		// published meanwhile is also a new review with no summary.
		if (candidate && !several && (aRecord.Request.Proposal.Comments.empty() || carries_exactly(aRecord.Request, candidate->ReviewDatabaseId, aStop))) {
			auto resolved = Recovery->resolve(aRecord.Request.IdempotencyKey, aRecord.RequestFingerprint, *candidate);
			if (!resolved || !application::valid(*resolved) || resolved->Request != aRecord.Request || resolved->RequestFingerprint != aRecord.RequestFingerprint || resolved->AuthorityFingerprint != aRecord.AuthorityFingerprint || resolved->BaselineReviewIds != aRecord.BaselineReviewIds || resolved->Receipt != candidate) {
				note(core::review_submission_unknown_reason::local_record_unavailable);
				return outcome;
			}
			outcome.Publication = application::review_submission_publication::published;
			outcome.Receipt     = std::move(candidate);
			outcome.Duplicate   = aDuplicate;
			return outcome;
		}
		// [[BPR-2457]]. A review carrying a file comment went by a pending
		// review, which the core settles.
		if (core::route_review_submission(aRecord.Request.Proposal.Comments) == core::review_submission_route::pending_review) {
			return resolve_pending(aRecord, aObserved, several || candidate.has_value(), aStop, aPost);
		}
		// [[BPR-1715]]. No review GitHub lists is this attempt. When no
		// listed review can be it either and the core says its answer, or
		// the time since it, settles that, it was definitely not published:
		// its record is withdrawn and the drafts it held are released.
		if (core::definitely_unpublished(aPost, now()) && !could_be_listed(aRecord, aObserved, aStop)) {
			return settle_unpublished(aRecord, aPost);
		}
		if (several) {
			note(core::review_submission_unknown_reason::several_reviews_listed);
		} else if (!candidate) {
			note(core::review_submission_unknown_reason::review_not_listed);
		}
		return outcome;
	}
	auto review_submission_session::settle_unpublished(const application::review_submission_recovery_record& aRecord, const std::optional<core::review_submission_post_record>& aPost) -> application::review_submission_result
	{
		if (!Recovery->withdraw(aRecord.Request.IdempotencyKey, aRecord.RequestFingerprint)) {
			note(core::review_submission_unknown_reason::local_record_unavailable);
			return result(aRecord.Request);
		}
		Settled            = true;
		SettledPost        = aPost;
		const auto refused = FileThreadRefused || (aPost && aPost->Answer == core::review_submission_post_answer::error_status && aPost->StatusClass == 4U);
		auto       settled = result(aRecord.Request, application::review_submission_publication::definitely_not_published,
									refused ? application::review_mutation_failure::refused_by_server : application::review_mutation_failure::unavailable);
		if (refused) {
			settled.Refusal = FileThreadRefused ? application::review_submission_refusal::file_comment
				: UnplaceableLine               ? application::review_submission_refusal::unplaceable_line
				: OwnPullRequest                ? application::review_submission_refusal::own_pull_request
												: application::review_submission_refusal::review;
		}
		return settled;
	}
	auto review_submission_session::discard_pending(const application::review_submission_request& aRequest, const std::uint64_t aReview, const std::string& aNode, std::stop_token aStop) -> bool
	{
		auto step              = wire_input(aRequest);
		step.Step              = review_submission_step::discard_pending;
		step.PendingReview     = aReview;
		step.PendingReviewNode = aNode;
		const auto wire        = compile_review_submission_request(step, Configuration.Target.ServerContract);
		if (!wire || aStop.stop_requested()) {
			return false;
		}
		// A pending review is the reviewer's own and publishes nothing: its
		// deletion needs no record beyond the attempt's.
		auto completion = github_mutation_wire_completion{ github_mutation_wire_error{ .Transmission = github_mutation_transmission::indeterminate } };
		try {
			completion = perform(*wire, aStop, [] { return true; });
		} catch (...) { /* Unknown: the attempt is reconciled later. */
		}
		const auto* answered = std::get_if<github_mutation_wire_success>(&completion);
		return answered != nullptr && parse_pending_review_discard(answered->Response, step);
	}
	auto review_submission_session::resolve_pending(const application::review_submission_recovery_record& aRecord, const review_submission_reconciliation& aObserved, const bool aListed, std::stop_token aStop,
													const std::optional<core::review_submission_post_record>& aPost) -> application::review_submission_result
	{
		const auto fresh   = [&aRecord](const application::review_database_id aReview) { return !std::ranges::binary_search(*aRecord.BaselineReviewIds, aReview); };
		const auto pending = std::ranges::find_if(aObserved.PendingReviews, [&fresh](const auto& aReview) { return fresh(aReview.first); });
		const auto reading = core::pending_review_reading{
			.Submitted = false,
			.Pending   = pending != aObserved.PendingReviews.end(),
			.Candidate = aListed || could_be_listed(aRecord, aObserved, aStop),
			.Submit    = aPost,
			.NowUtcMs  = now(),
		};
		switch (core::settle_pending_review(reading)) {
		case core::pending_review_settlement::published:
			break;
		case core::pending_review_settlement::discard_pending:
			// Never submitted by a recovery: the reviewer's pending review is
			// deleted, and the drafts it held go back to the review.
			if (!discard_pending(aRecord.Request, pending->first.value(), pending->second, aStop)) {
				note(core::review_submission_unknown_reason::review_not_listed);
				return result(aRecord.Request);
			}
			return settle_unpublished(aRecord, aPost);
		case core::pending_review_settlement::not_published:
			return settle_unpublished(aRecord, aPost);
		case core::pending_review_settlement::unknown:
			break;
		}
		note(aListed ? core::review_submission_unknown_reason::several_reviews_listed : core::review_submission_unknown_reason::review_not_listed);
		return result(aRecord.Request);
	}
	auto review_submission_session::run_pending(const application::review_submission_recovery_record& aExpected, review_mutation_wire_request aCreate, std::stop_token aStop) -> application::review_submission_result
	{
		using publication    = application::review_submission_publication;
		const auto& request  = aExpected.Request;
		const auto  input    = wire_input(request);
		const auto  unsentBy = [](const github_mutation_wire_completion& aCompletion) {
            return std::visit([](const auto& aValue) {
                using completion_type = std::remove_cvref_t<decltype(aValue)>;
                if constexpr (std::same_as<completion_type, github_mutation_wire_success>) {
                    return false;
                } else {
                    return aValue.Transmission == github_mutation_transmission::definitely_not_sent;
                }
            },
                              aCompletion);
		};
		// Settles from GitHub's list after the answers so far.
		const auto settle = [this, &request](const std::optional<core::review_submission_post_record>& aPost) {
			const auto persisted = Recovery->load(request.IdempotencyKey);
			const auto observed  = observe_reviews(request, { });
			if (!persisted || !*persisted || !application::valid(**persisted) || (**persisted).Request != request || !observed) {
				note(reason::local_record_unavailable);
				return result(request);
			}
			return resolve_observed(**persisted, *observed, false, { }, aPost);
		};
		// 1. The pending review. Its witness marks the attempt possibly sent;
		// it publishes nothing, so no answer is kept for it unless GitHub
		// refused it, which settles the attempt as a refused review does.
		auto witnessed = std::make_shared<std::atomic_bool>(false);
		auto created   = github_mutation_wire_completion{ github_mutation_wire_error{ .Transmission = github_mutation_transmission::indeterminate } };
		try {
			created = perform(std::move(aCreate), aStop, [this, witnessed, aExpected] {
				if (witnessed->exchange(true)) {
					return false;
				}
				const auto marked  = Recovery->mark_possibly_transmitted(aExpected.Request.IdempotencyKey, aExpected.RequestFingerprint);
				auto       exact   = aExpected;
				exact.Transmission = application::review_mutation_recovery_transmission::possibly_transmitted;
				return marked && *marked == exact && application::valid(*marked);
			});
		} catch (...) { /* The durable witness and server observation decide the outcome. */
		}
		if (!witnessed->load() && unsentBy(created)) {
			// [[BPR-1572]]. A transport that refused the write before sending
			// it says why, as for the one review request.
			const auto* declined = std::get_if<github_mutation_wire_error>(&created);
			const auto  failure  = declined != nullptr && (declined->Failure == application::review_mutation_failure::target_moved || declined->Failure == application::review_mutation_failure::stale_head)
				  ? declined->Failure
				  : application::review_mutation_failure::unavailable;
			static_cast<void>(Recovery->withdraw(request.IdempotencyKey, aExpected.RequestFingerprint));
			return refused(result(request, publication::definitely_not_published, failure), read_refusal(failure, std::nullopt));
		}
		const auto* answered = std::get_if<github_mutation_wire_success>(&created);
		if (answered != nullptr && status_class(answered->Response.Status) == 4U) {
			PostAnswer      = core::review_submission_post_answer::error_status;
			PostStatusClass = 4U;
			PostStatus      = static_cast<std::uint16_t>(answered->Response.Status);
			UnplaceableLine = refusal_names_unplaceable_line(answered->Response.Body);
			OwnPullRequest  = refusal_names_own_pull_request(answered->Response.Body);
			const auto post = post_answer(created, now());
			static_cast<void>(Recovery->note_post(request.IdempotencyKey, aExpected.RequestFingerprint, post));
			return settle(post);
		}
		auto step       = input;
		step.Step       = review_submission_step::create_pending;
		const auto made = answered != nullptr ? parse_pending_review_creation(answered->Response, step) : std::unexpected(review_mutation_contract_failure::invalid_status);
		if (!made) {
			// Unknown whether it was created: the list says, and a pending
			// review found there is discarded.
			note_completion(created);
			return settle(std::nullopt);
		}
		step.PendingReview     = made->Review;
		step.PendingReviewNode = made->ReviewNode;
		const auto abandon     = [&](const bool aRefused) {
            FileThreadRefused = aRefused;
            if (!discard_pending(request, made->Review, made->ReviewNode, { })) {
                note(reason::review_not_listed);
                return result(request);
            }
            return settle_unpublished(aExpected, std::nullopt);
		};
		// 2. Each file comment, as a file thread of the pending review.
		for (const auto& write : core::plan_pending_review(request.Proposal.Comments)) {
			if (write.Kind != core::pending_review_write_kind::add_file_thread) {
				continue;
			}
			if (aStop.stop_requested() || !Lease->active()) {
				return abandon(false);
			}
			auto thread        = step;
			thread.Step        = review_submission_step::add_file_thread;
			thread.FileComment = write.Comment;
			const auto wire    = compile_review_submission_request(thread, Configuration.Target.ServerContract);
			if (!wire) {
				return abandon(false);
			}
			auto completion = github_mutation_wire_completion{ github_mutation_wire_error{ .Transmission = github_mutation_transmission::indeterminate } };
			try {
				// The attempt's record already says it may have been sent, and
				// nothing a thread adds is published before the submit.
				completion = perform(*wire, aStop, [] { return true; });
			} catch (...) { /* Unclear: the pending review is discarded. */
			}
			const auto* added  = std::get_if<github_mutation_wire_success>(&completion);
			const auto  answer = added != nullptr ? parse_review_file_thread(added->Response, thread) : core::file_thread_answer::unclear;
			switch (core::after_file_thread(answer)) {
			case core::pending_review_next::proceed:         break;
			case core::pending_review_next::discard_refused: return abandon(true);
			case core::pending_review_next::discard_unclear: return abandon(false);
			}
		}
		if (aStop.stop_requested() || !Lease->active()) {
			return abandon(false);
		}
		// 3. The submit, the one write that publishes: "no answer yet" is kept
		// before it may leave, then GitHub's answer.
		auto submit       = step;
		submit.Step       = review_submission_step::submit_pending;
		const auto wire   = compile_review_submission_request(submit, Configuration.Target.ServerContract);
		auto       sentAt = std::make_shared<std::atomic_bool>(false);
		if (!wire) {
			return abandon(false);
		}
		auto completion = github_mutation_wire_completion{ github_mutation_wire_error{ .Transmission = github_mutation_transmission::indeterminate } };
		try {
			completion = perform(*wire, aStop, [this, sentAt, aExpected] {
				if (sentAt->exchange(true)) {
					return false;
				}
				return Recovery->note_post(aExpected.Request.IdempotencyKey, aExpected.RequestFingerprint, { .Answer = core::review_submission_post_answer::no_answer, .RecordedUtcMs = now() }).has_value();
			});
		} catch (...) { /* The kept answer and server observation decide the outcome. */
		}
		if (!sentAt->load() && unsentBy(completion)) {
			return abandon(false);
		}
		if (const auto* reply = std::get_if<github_mutation_wire_success>(&completion)) {
			PostAnswer      = reply->Response.Status >= 200 && reply->Response.Status < 300 ? core::review_submission_post_answer::success : core::review_submission_post_answer::error_status;
			PostStatusClass = status_class(reply->Response.Status);
			PostStatus      = PostStatusClass != 0U ? static_cast<std::uint16_t>(reply->Response.Status) : std::uint16_t{ 0U };
			if (PostStatusClass == 4U) {
				UnplaceableLine = refusal_names_unplaceable_line(reply->Response.Body);
				OwnPullRequest  = refusal_names_own_pull_request(reply->Response.Body);
			}
		} else if (const auto* failed = std::get_if<github_mutation_wire_error>(&completion); failed != nullptr && status_class(failed->HttpStatus) != 0U) {
			PostAnswer      = core::review_submission_post_answer::error_status;
			PostStatusClass = status_class(failed->HttpStatus);
			PostStatus      = static_cast<std::uint16_t>(failed->HttpStatus);
		} else {
			PostAnswer = core::review_submission_post_answer::no_answer;
		}
		const auto post = post_answer(completion, now());
		static_cast<void>(Recovery->note_post(request.IdempotencyKey, aExpected.RequestFingerprint, post));
		return settle(post);
	}
	auto review_submission_session::execute(const application::review_submission_request& aRequest, std::stop_token aStop, bool aAllowNew) -> application::review_submission_result
	{
		try {
			std::scoped_lock lock{ Mutex };
			Why.reset();
			PostAnswer      = core::review_submission_post_answer::not_sent;
			PostStatusClass = 0U;
			Pages           = 0U;
			Candidates      = 0U;
			UnplaceableLine   = false;
			OwnPullRequest    = false;
			FileThreadRefused = false;
			Submitting        = aAllowNew;
			PostStatus      = 0U;
			Settled         = false;
			SettledPost.reset();
			auto outcome = application::review_submission_result{ .Request = aRequest };
			try {
				outcome = run(aRequest, aStop, aAllowNew);
			} catch (...) {
				outcome = result(aRequest);
			}
			explain(outcome);
			return outcome;
		} catch (...) {
			return result(aRequest);
		}
	}
	auto review_submission_session::run(const application::review_submission_request& aRequest, std::stop_token aStop, bool aAllowNew) -> application::review_submission_result
	{
		using publication = application::review_submission_publication;
		{
			using why = core::review_submission_refusal_reason;
			if (!application::valid(aRequest) || !aRequest.LiveBinding) {
				// [[BPR-2263]]. Which part, when the review's own rules say.
				const auto content = core::review_submission_content_refusal(aRequest.Proposal.Body, aRequest.Proposal.Disposition, aRequest.Proposal.Comments);
				note(reason::pull_request_mismatch);
				return refused(result(aRequest, aAllowNew ? publication::definitely_not_published : publication::indeterminate, application::review_mutation_failure::undesignated_target), why::invalid_request,
							   content.Part == core::review_submission_refusal_part::none ? core::review_submission_refusal_part::request : content.Part, content.Comment);
			}
			if (!application::same_review_submission_identity(*aRequest.LiveBinding, { .Target = Configuration.Target, .ActingIdentity = Configuration.ActingIdentity })) {
				const auto account = aRequest.LiveBinding->ActingIdentity != Configuration.ActingIdentity;
				note(account ? reason::account_mismatch : reason::pull_request_mismatch);
				return refused(result(aRequest, aAllowNew ? publication::definitely_not_published : publication::indeterminate, application::review_mutation_failure::undesignated_target),
							   account ? why::identity_mismatch_account : why::identity_mismatch_pull_request);
			}
			if (!Recovery) {
				note(reason::local_record_unavailable);
				return refused(result(aRequest), why::recovery_record_unavailable);
			}
			if (!Lease || !Lease->active() || !valid(Configuration)) {
				note(reason::connection_unavailable);
				return refused(result(aRequest), why::connection_lease_inactive);
			}
			// [[BPR-2457]]. A review carrying a file comment starts with its
			// pending review.
			const auto pendingRoute = core::route_review_submission(aRequest.Proposal.Comments) == core::review_submission_route::pending_review;
			auto       first        = wire_input(aRequest);
			if (pendingRoute) {
				first.Step = review_submission_step::create_pending;
			}
			auto wire = compile_review_submission_request(first, Configuration.Target.ServerContract);
			if (!wire) {
				// [[BPR-2263]]. Which part GitHub's request cannot carry.
				const auto invalid = diagnose_review_submission_request(wire_input(aRequest), Configuration.Target.ServerContract);
				return refused(result(aRequest, publication::definitely_not_published), why::invalid_request, invalid.Part, invalid.Comment);
			}
			const auto fingerprint = application::review_submission_request_fingerprint(aRequest);
			const auto authority   = application::review_submission_authority_fingerprint(*aRequest.LiveBinding);
			auto       loaded      = Recovery->load(aRequest.IdempotencyKey);
			if (!loaded) {
				note(reason::local_record_unavailable);
				return refused(result(aRequest), why::recovery_record_unavailable);
			}
			// A later credential refusal cannot erase an earlier durable write.
			// Confirmed and unwitnessed records need no provider operation at all.
			if (*loaded) {
				const auto& known = **loaded;
				if (!application::valid(known) || known.Request != aRequest || known.RequestFingerprint != fingerprint || known.AuthorityFingerprint != authority) {
					note(reason::local_record_unavailable);
					return refused(result(aRequest), why::recovery_record_unavailable);
				}
				if (known.Receipt || known.Transmission != application::review_mutation_recovery_transmission::possibly_transmitted) {
					return finish_known(known, aStop, true);
				}
			} else if (!aAllowNew) {
				// A missing local row is not proof that the original review was never sent.
				note(reason::local_record_unavailable);
				return result(aRequest);
			}
			github_mutation_operation_scope operation{ Transport, aStop };
			if (!operation.valid()) {
				const auto cancelled = operation.failure() == application::review_mutation_failure::cancelled;
				note(cancelled ? reason::cancelled : reason::connection_unavailable);
				return refused(result(aRequest, *loaded ? publication::indeterminate : publication::definitely_not_published, operation.failure()), cancelled ? why::request_stopped : why::connection_unavailable);
			}
			if (*loaded) {
				const auto& known = **loaded;
				if (aStop.stop_requested()) {
					note(reason::cancelled);
					return result(aRequest);
				}
				if (!observe_exact(aStop, true)) {
					return result(aRequest);
				}
				return finish_known(known, aStop, true);
			}
			if (aRequest.LiveBinding->Target != Configuration.Target || aRequest.LiveBinding->ActingIdentity != Configuration.ActingIdentity) {
				const auto head = aRequest.LiveBinding->Target.Semantic.ExpectedHead != Configuration.Target.Semantic.ExpectedHead;
				return refused(result(aRequest, publication::definitely_not_published, application::review_mutation_failure::stale_head),
							   head ? why::stale_head : aRequest.LiveBinding->ActingIdentity != Configuration.ActingIdentity ? why::identity_mismatch_account
																															 : why::identity_mismatch_pull_request);
			}
			if (aStop.stop_requested()) {
				return refused(result(aRequest, publication::definitely_not_published, application::review_mutation_failure::cancelled), why::request_stopped);
			}
			const auto baseline = observe_reviews(aRequest, aStop);
			if (!baseline) {
				return refused(result(aRequest, publication::definitely_not_published), why::review_list_unavailable);
			}
			auto expected = application::review_submission_recovery_record{ .Request = aRequest, .RequestFingerprint = fingerprint, .AuthorityFingerprint = authority, .BaselineReviewIds = baseline->ReviewIds, .Transmission = application::review_mutation_recovery_transmission::prepared };
			auto admitted = Recovery->admit(expected);
			if (!admitted || !application::valid(admitted->Record) || admitted->Record.Request != aRequest || admitted->Record.RequestFingerprint != fingerprint || admitted->Record.AuthorityFingerprint != authority) {
				note(reason::local_record_unavailable);
				return refused(result(aRequest), why::recovery_record_unavailable);
			}
			if (!admitted->Inserted) {
				if (!admitted->Record.Receipt
					&& admitted->Record.Transmission == application::review_mutation_recovery_transmission::possibly_transmitted
					&& !observe_exact(aStop, true)) {
					return result(aRequest);
				}
				return finish_known(admitted->Record, aStop, true);
			}
			if (admitted->Record != expected) {
				note(reason::local_record_unavailable);
				return result(aRequest);
			}
			// [[BPR-1345]]. A request admitted but refused before its witness
			// was never sent; it is withdrawn, not left to be restored.
			const auto withdrawn = [this, &expected](application::review_submission_result aResult) {
				static_cast<void>(Recovery->withdraw(expected.Request.IdempotencyKey, expected.RequestFingerprint));
				return aResult;
			};
			const auto leftLine = std::ranges::any_of(aRequest.Proposal.Comments, [](const core::review_submission_comment& aComment) {
				return aComment.Side == core::diff_side::left;
			});
			const auto current  = observe_exact(aStop, false, leftLine);
			if (!current) {
				return withdrawn(refused(result(aRequest, publication::definitely_not_published, current.error()), read_refusal(current.error(), Why)));
			}
			if (aStop.stop_requested() || !Lease->active()) {
				return withdrawn(refused(result(aRequest, publication::definitely_not_published, application::review_mutation_failure::cancelled), aStop.stop_requested() ? why::request_stopped : why::connection_lease_inactive));
			}
			if (pendingRoute) {
				return run_pending(expected, std::move(*wire), aStop);
			}
			auto witnessed  = std::make_shared<std::atomic_bool>(false);
			auto completion = github_mutation_wire_completion{ github_mutation_wire_error{ .Transmission = github_mutation_transmission::indeterminate } };
			try {
				completion = perform(*wire, aStop, [this, witnessed, expected] {
					if (witnessed->exchange(true)) {
						return false;
					}
					const auto marked  = Recovery->mark_possibly_transmitted(expected.Request.IdempotencyKey, expected.RequestFingerprint);
					auto       exact   = expected;
					exact.Transmission = application::review_mutation_recovery_transmission::possibly_transmitted;
					if (!marked || *marked != exact || !application::valid(*marked)) {
						return false;
					}
					// [[BPR-1715]]. No answer yet, and since when: a POST
					// that never answers settles only after the delay. A POST
					// leaves only once this is kept, so an attempt with no
					// answer kept never left.
					return Recovery->note_post(expected.Request.IdempotencyKey, expected.RequestFingerprint, { .Answer = core::review_submission_post_answer::no_answer, .RecordedUtcMs = now() }).has_value();
				});
			} catch (...) { /* The durable witness and server observation decide the outcome. */
			}
			// [[BPR-1540]]. What GitHub answered the POST, by class only.
			if (const auto* answered = std::get_if<github_mutation_wire_success>(&completion)) {
				PostAnswer      = answered->Response.Status >= 200 && answered->Response.Status < 300 ? core::review_submission_post_answer::success : core::review_submission_post_answer::error_status;
				PostStatusClass = status_class(answered->Response.Status);
				PostStatus      = PostStatusClass != 0U ? static_cast<std::uint16_t>(answered->Response.Status) : std::uint16_t{ 0U };
			} else if (const auto* failed = std::get_if<github_mutation_wire_error>(&completion); failed != nullptr && status_class(failed->HttpStatus) != 0U) {
				PostAnswer      = core::review_submission_post_answer::error_status;
				PostStatusClass = status_class(failed->HttpStatus);
				PostStatus      = static_cast<std::uint16_t>(failed->HttpStatus);
			} else {
				PostAnswer = core::review_submission_post_answer::no_answer;
			}
			// [[BPR-1715]]. What GitHub answered, kept with the attempt so
			// that a later Check status or restart can settle it.
			const auto post = post_answer(completion, now());
			if (const auto* answered = std::get_if<github_mutation_wire_success>(&completion); answered != nullptr && status_class(answered->Response.Status) == 4U) {
				UnplaceableLine = refusal_names_unplaceable_line(answered->Response.Body);
				OwnPullRequest  = refusal_names_own_pull_request(answered->Response.Body);
			}
			if (witnessed->load()) {
				static_cast<void>(Recovery->note_post(aRequest.IdempotencyKey, expected.RequestFingerprint, post));
			}
			// A POST receipt alone never establishes completion: server truth must contain one new exact review.
			const auto observed         = observe_reviews(aRequest, { });
			const auto definitelyUnsent = std::visit([](const auto& aCompletion) {
				using completion_type = std::remove_cvref_t<decltype(aCompletion)>;
				if constexpr (std::same_as<completion_type, github_mutation_wire_success>) {
					return false;
				} else {
					return aCompletion.Transmission == github_mutation_transmission::definitely_not_sent;
				}
			},
													 completion);
			if (!witnessed->load() && definitelyUnsent) {
				// [[BPR-1572]]. A transport that refused the write before sending
				// it (the GitHub CLI account wrapper finding the pull request
				// moved) says why; the reason reaches the caller.
				const auto* declined = std::get_if<github_mutation_wire_error>(&completion);
				const auto  failure  = declined != nullptr && (declined->Failure == application::review_mutation_failure::target_moved || declined->Failure == application::review_mutation_failure::stale_head)
					? declined->Failure
					: application::review_mutation_failure::unavailable;
				return withdrawn(refused(result(aRequest, publication::definitely_not_published, failure), read_refusal(failure, std::nullopt)));
			}
			const auto persisted = Recovery->load(aRequest.IdempotencyKey);
			if (!persisted || !*persisted || !application::valid(**persisted) || (**persisted).Request != aRequest || (**persisted).BaselineReviewIds != expected.BaselineReviewIds || (**persisted).Transmission != application::review_mutation_recovery_transmission::possibly_transmitted || !observed) {
				note(reason::local_record_unavailable);
				return result(aRequest);
			}
			// [[BPR-1345]], [[BPR-1715]]. GitHub answered 4xx: it refused
			// the review, which it creates whole or not at all. With no new
			// review that can be this one observed after the answer, it was
			// definitely not published, and its record is withdrawn so it is
			// not restored as unfinished. The server refused it: the connection
			// supports the operation, so the refusal is not reported as
			// `unsupported`, whose text says it does not (BPR-1429).
			return resolve_observed(**persisted, *observed, false, aStop, post);
		}
	}
	auto review_submission_session::pending(std::stop_token aStop) -> std::expected<std::vector<application::review_submission_request>, application::review_mutation_failure>
	{
		try {
			std::scoped_lock lock{ Mutex };
			if (aStop.stop_requested() || !Recovery || !Lease || !Lease->active() || !valid(Configuration)) {
				return std::unexpected(application::review_mutation_failure::unavailable);
			}
			auto records = Recovery->pending();
			if (!records || records->size() > application::maximum_review_mutation_recovery_records) {
				return std::unexpected(application::review_mutation_failure::unavailable);
			}
			std::vector<application::review_submission_request> requests;
			for (const auto& record : *records) {
				if (aStop.stop_requested() || !application::valid(record) || record.State != application::review_mutation_recovery_state::unresolved || !application::same_review_submission_identity(*record.Request.LiveBinding, { .Target = Configuration.Target, .ActingIdentity = Configuration.ActingIdentity })) {
					return std::unexpected(application::review_mutation_failure::unavailable);
				}
				requests.push_back(record.Request);
			}
			return requests;
		} catch (...) {
			return std::unexpected(application::review_mutation_failure::unavailable);
		}
	}
	auto review_submission_session::admitted(const std::string& aKey, std::stop_token aStop) -> std::expected<std::optional<application::review_submission_request>, application::review_mutation_failure>
	{
		try {
			std::scoped_lock lock{ Mutex };
			if (aStop.stop_requested() || !Recovery || !Lease || !Lease->active() || !valid(Configuration)) {
				return std::unexpected(application::review_mutation_failure::unavailable);
			}
			auto loaded = Recovery->load(aKey);
			if (!loaded) {
				return std::unexpected(application::review_mutation_failure::unavailable);
			}
			if (!*loaded) {
				return std::optional<application::review_submission_request>{ };
			}
			const auto& record = **loaded;
			if (!application::valid(record) || record.Request.IdempotencyKey != aKey
				|| !application::same_review_submission_identity(*record.Request.LiveBinding, { .Target = Configuration.Target, .ActingIdentity = Configuration.ActingIdentity })) {
				return std::unexpected(application::review_mutation_failure::undesignated_target);
			}
			return std::optional{ record.Request };
		} catch (...) {
			return std::unexpected(application::review_mutation_failure::unavailable);
		}
	}
	auto review_submission_session::last_unknown(const std::string& aKey, std::stop_token aStop) -> std::optional<core::review_submission_unknown_diagnosis>
	{
		try {
			std::scoped_lock lock{ Mutex };
			if (aStop.stop_requested() || !Recovery) {
				return std::nullopt;
			}
			const auto loaded = Recovery->load(aKey);
			if (!loaded || !*loaded || !application::valid(**loaded) || (**loaded).Request.IdempotencyKey != aKey || !(**loaded).Request.LiveBinding
				|| !application::same_review_submission_identity(*(**loaded).Request.LiveBinding, { .Target = Configuration.Target, .ActingIdentity = Configuration.ActingIdentity })) {
				return std::nullopt;
			}
			return (**loaded).LastUnknown;
		} catch (...) {
			return std::nullopt;
		}
	}
	auto review_submission_session::submit_and_reconcile(const application::review_submission_request& aRequest, std::stop_token aStop) -> application::review_submission_result { return execute(aRequest, aStop, true); }
	auto review_submission_session::reconcile(const application::review_submission_request& aRequest, std::stop_token aStop) -> application::review_submission_result { return execute(aRequest, aStop, false); }
}
