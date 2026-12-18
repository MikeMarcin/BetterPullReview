#include "bpr/application/operation_diagnostics.hpp"
#include "review_submission_session.hpp"
#include <algorithm>
#include <atomic>
namespace bpr::adapters::github::detail {
	namespace {
		using record    = application::staged_publication_record;
		using state     = application::staged_publication_state;
		using operation = application::staged_review_operation;
		using failure   = application::review_mutation_failure;
		using step      = application::staged_publication_step;
		auto refused(step aStep, failure aFailure, std::optional<operation> aOperation = { }, std::optional<std::uint16_t> aStatus = { }) -> application::staged_publication_result
		{
			return { .Failure = aFailure, .Diagnosis = application::staged_publication_diagnosis{ aStep, aOperation, aStatus } };
		}
		auto read_status_failure(int aStatus) -> failure
		{
			return aStatus == 404 ? failure::target_unavailable : aStatus >= 400 ? failure::refused_by_server
																				 : failure::malformed_response;
		}
		struct tour_trace_reset
		{
			const application::staged_review_plan*& Slot;
			~tour_trace_reset() { Slot = nullptr; }
		};
		auto status(const record& aRecord) -> state
		{
			if (aRecord.PossiblyTransmitted) {
				return state::outcome_unknown;
			}
			if (aRecord.Published) {
				return aRecord.Plan.Description && !aRecord.DescriptionDone ? state::description_attention : state::published;
			}
			if (aRecord.Plan.Update && (aRecord.Updated != 0 || aRecord.DestinationsPublished)) {
				return state::partial;
			}
			return (aRecord.Plan.Compatibility || (aRecord.Plan.Mixed && std::ranges::any_of(aRecord.Comments, [&](const auto& aComment) { return !aRecord.Review || aComment.Review != aRecord.Review->Id; }))) && !aRecord.Comments.empty() ? state::partial : (aRecord.Review ? state::staged : state::ready);
		}
		auto actor(const application::staged_review_plan& aPlan) -> application::staged_review_actor
		{
			const auto& who = aPlan.Submission.LiveBinding->ActingIdentity;
			return { who.DatabaseId, who.NodeId, who.Login };
		}
		auto request(const record& aRecord, operation aOperation) -> application::staged_review_request
		{
			application::staged_review_request result{ .Binding = *aRecord.Plan.Submission.LiveBinding, .Operation = aOperation };
			if (aOperation == operation::read_review || aOperation == operation::list_comments) {
				result.Review = aRecord.Review->Id;
			}
			return result;
		}
		/// [[BPR-1367]]. A pending review's comments are listed without lines
		/// (`aLines` false): such a comment is the expected one when everything
		/// but its source agrees. Its lines are confirmed from the pull
		/// request's collection once the review is submitted.
		auto same_comment(const application::staged_review_comment& aObserved, const application::staged_review_comment& aExpected, const bool aLines) -> bool
		{
			if (aLines) {
				return aObserved == aExpected;
			}
			auto adopted   = aObserved;
			adopted.Source = aExpected.Source;
			return !aObserved.Source && adopted == aExpected;
		}
		auto ordered_comments(const std::vector<application::staged_review_comment>& aObserved, const std::vector<application::staged_review_comment>& aExpected, const bool aLines) -> std::optional<std::vector<application::staged_review_comment>>
		{
			if (aObserved.size() != aExpected.size()) {
				return std::nullopt;
			}
			std::vector<application::staged_review_comment> result;
			for (const auto& expected : aExpected) {
				const auto found = std::ranges::find(aObserved, expected.Id, &application::staged_review_comment::Id);
				if (found == aObserved.end() || !same_comment(*found, expected, aLines)) {
					return std::nullopt;
				}
				result.push_back(expected);
			}
			return result;
		}
		auto owned_comments(const std::vector<application::staged_review_comment>& aObserved, const record& aExpected) -> bool
		{
			auto owned = aExpected.Comments;
			if (aExpected.Plan.Mixed) {
				std::erase_if(owned, [](const auto& aComment) { return aComment.Review.value() != 0; });
			}
			if (aExpected.Index) {
				owned.push_back(*aExpected.Index);
			}
			return std::ranges::all_of(owned, [&](const auto& aWanted) {const auto found=std::ranges::find(aObserved,aWanted.Id,&application::staged_review_comment::Id);return found!=aObserved.end() && *found==aWanted; });
		}
		auto initial_comments(const application::staged_review_plan& aPlan, application::review_database_id aReview, const std::vector<application::staged_review_comment>& aObserved, const bool aLines) -> std::optional<std::vector<application::staged_review_comment>>
		{
			const auto initial = application::staged_initial_request(aPlan);
			if (!initial || aObserved.size() != initial->Lines.size()) {
				return std::nullopt;
			}
			std::vector<application::staged_review_comment> result;
			for (const auto& line : initial->Lines) {
				std::optional<application::staged_review_comment> match;
				for (const auto& observed : aObserved) {
					// [[BPR-1367]]. Listed without lines, the comment takes the
					// line it was created at; each stop's body is distinct.
					if (observed.Body == line.Body && (aLines ? observed.Source == std::optional{ line.Source } : !observed.Source) && observed.Actor == actor(aPlan) && observed.Review == aReview && !observed.Reply) {
						if (match) {
							return std::nullopt;
						}
						match         = observed;
						match->Source = line.Source;
					}
				}
				if (!match || std::ranges::any_of(result, [&](const auto& aRow) { return aRow.Id == match->Id; })) {
					return std::nullopt;
				}
				result.push_back(*match);
			}
			return result;
		}
	}
	auto review_submission_session::staged_failure(failure aFailure, std::optional<std::uint16_t> aStatus, std::optional<operation> aOperation) -> staged_read_failure
	{
		if (ActiveTourTrace) {
			application::record_tour_publication(Log.get(), aOperation ? application::tour_stage(*aOperation) : core::tour_publication_stage::identity_check,
												 ActiveTourTrace, nullptr, false, application::operation_failure_of(aFailure), aStatus.value_or(0));
		}
		return { aFailure, aStatus, aOperation };
	}
	auto review_submission_session::staged_failure(const github_mutation_wire_completion& aCompletion, std::optional<operation> aOperation) -> staged_read_failure
	{
		if (const auto* error = std::get_if<github_mutation_wire_error>(&aCompletion)) {
			return staged_failure(error->Failure == failure::unavailable && error->HttpStatus ? read_status_failure(error->HttpStatus) : error->Failure, error->HttpStatus ? std::optional{ error->HttpStatus } : std::nullopt, aOperation);
		}
		if (const auto* success = std::get_if<github_mutation_wire_success>(&aCompletion)) {
			return staged_failure(read_status_failure(success->Response.Status), static_cast<std::uint16_t>(success->Response.Status), aOperation);
		}
		return staged_failure(failure::cancelled, { }, aOperation);
	}
	auto review_submission_session::observe_staged(application::staged_review_request aRequest, std::stop_token aStop, const bool aAnyCommit) -> std::expected<application::staged_review_observation, staged_read_failure>
	{
		application::staged_review_observation result;
		std::size_t                            bytes = 0;
		for (std::uint32_t page = 1; page <= application::maximum_staged_review_pages; ++page) {
			aRequest.Page   = page;
			const auto wire = compile_staged_review_request(aRequest);
			if (!wire) {
				return std::unexpected(staged_failure(failure::unsupported, { }, aRequest.Operation));
			}
			const auto  completion = perform(*wire, aStop);
			const auto* success    = std::get_if<github_mutation_wire_success>(&completion);
			if (!success) {
				return std::unexpected(staged_failure(completion, aRequest.Operation));
			}
			bytes += success->Response.Body.size();
			if (bytes > maximum_review_mutation_list_response_bytes * application::maximum_staged_review_pages) {
				return std::unexpected(staged_failure(failure::malformed_response, static_cast<std::uint16_t>(success->Response.Status), aRequest.Operation));
			}
			auto parsed = parse_staged_review_response(success->Response, aRequest, aAnyCommit);
			if (!parsed) {
				return std::unexpected(staged_failure(success->Response.Status >= 300 ? read_status_failure(success->Response.Status) : failure::malformed_response, static_cast<std::uint16_t>(success->Response.Status), aRequest.Operation));
			}
			for (auto& review : parsed->Reviews) {
				if (std::ranges::any_of(result.Reviews, [&](const auto& aRow) { return aRow.Id == review.Id || aRow.NodeId == review.NodeId; })) {
					return std::unexpected(staged_failure(failure::malformed_response, static_cast<std::uint16_t>(success->Response.Status), aRequest.Operation));
				}
				result.Reviews.push_back(std::move(review));
			}
			for (auto& comment : parsed->Comments) {
				if (std::ranges::any_of(result.Comments, [&](const auto& aComment) { return aComment.Id == comment.Id || aComment.NodeId == comment.NodeId; })) {
					return std::unexpected(staged_failure(failure::malformed_response, static_cast<std::uint16_t>(success->Response.Status), aRequest.Operation));
				}
				result.Comments.push_back(std::move(comment));
			}
			if (!parsed->HasNext) {
				return result;
			}
		}
		return std::unexpected(staged_failure(failure::malformed_response, { }, aRequest.Operation));
	}
	auto review_submission_session::observe_staged_comments(const record& aRecord, const application::staged_review_entity& aReview, std::stop_token aStop, std::optional<std::vector<review_comment_collection_entry>>* aCollection, const bool aWhereWritten) -> std::expected<staged_comments, staged_read_failure>
	{
		auto read      = request(aRecord, operation::list_reviews);
		read.Operation = operation::list_comments;
		read.Review    = aReview.Id;
		if (aReview.State == application::staged_review_state::pending) {
			// GitHub lists a pending review's comments only here, without lines
			// (MikeMarcin/BPR-Test#45): the collection has none of them.
			auto observed = observe_staged(read, aStop);
			if (!observed) {
				return std::unexpected(observed.error());
			}
			return staged_comments{ .Comments = std::move(observed->Comments), .Lines = false };
		}
		auto  local      = std::optional<std::vector<review_comment_collection_entry>>{ };
		auto& collection = aCollection != nullptr ? *aCollection : local;
		if (!collection) {
			std::optional<staged_read_failure> problem;
			auto                               observed = observe_comment_collection(aStop, &problem);
			if (!observed) {
				return std::unexpected(problem ? *problem : staged_failure(failure::malformed_response, { }, operation::list_comments));
			}
			collection = std::move(*observed);
		}
		auto mine = staged_review_comments(*collection, read, aWhereWritten);
		if (!mine) {
			return std::unexpected(staged_failure(failure::malformed_response, { }, operation::list_comments));
		}
		return staged_comments{ .Comments = std::move(*mine), .Lines = true };
	}
	auto review_submission_session::verify_tour_update(const record& aRecord, std::stop_token aStop) -> staged_check
	{
		const auto& draft  = *aRecord.Plan.Update;
		const auto  bodies = application::staged_update_bodies(aRecord);
		if (aRecord.Updated && !bodies) {
			return false;
		}
		const auto expected = [&](const core::tour_remote_binding& aRemote, const std::string& aBaseline) {
			if (bodies) {
				for (std::size_t i = 0; i < aRecord.Updated; ++i) {
					if (bodies->Edits[i].Remote.Entity == aRemote.Entity) {
						return bodies->Edits[i].Desired;
					}
				}
			}
			return aBaseline;
		};
		const auto reviews = observe_staged(request(aRecord, operation::list_reviews), aStop);
		if (!reviews) {
			return std::unexpected(reviews.error());
		}
		std::vector<application::staged_review_comment>             reviewComments, conversationComments;
		std::vector<const core::tour_stop*>                         stops;
		std::optional<std::vector<review_comment_collection_entry>> collection;
		for (const auto& stop : draft.Stops) {
			if (stop.Remote) {
				stops.push_back(&stop);
			}
		}
		for (const auto& stop : draft.Retired) {
			stops.push_back(&stop);
		}
		for (const auto& review : reviews->Reviews) {
			if (review.State == application::staged_review_state::pending && (!aRecord.Review || review.Id != aRecord.Review->Id)) {
				return false;
			}
			const auto usesReview = [&](const core::tour_remote_binding& aRemote) { return aRemote.Kind != core::tour_remote_kind::conversation_comment && (aRemote.Review == review.NodeId || aRemote.Review == std::to_string(review.Id.value())); };
			const bool needed     = usesReview(*draft.Remote) || std::ranges::any_of(stops, [&](const auto* aStopEntry) { return usesReview(*aStopEntry->Remote); });
			if (!needed) {
				continue;
			}
			// [[BPR-2676]]. A review published before, read where its comments
			// were written. Read where a push left them, a moved or outdated
			// comment was not a tour comment, and no published tour could be
			// updated once its pull request had moved ("got an answer that
			// could not be checked").
			const auto observed = observe_staged_comments(aRecord, review, aStop, &collection, true);
			if (!observed) {
				return std::unexpected(observed.error());
			}
			reviewComments.insert(reviewComments.end(), observed->Comments.begin(), observed->Comments.end());
		}
		if (draft.Remote->Kind == core::tour_remote_kind::conversation_comment || std::ranges::any_of(stops, [](const auto* aStopEntry) { return aStopEntry->Remote->Kind == core::tour_remote_kind::conversation_comment; })) {
			const auto observed = observe_staged(request(aRecord, operation::list_issue_comments), aStop);
			if (!observed) {
				return std::unexpected(observed.error());
			}
			conversationComments = observed->Comments;
		}
		const auto matches        = [&](const auto& aObserved, const core::tour_remote_binding& aRemote) { return aObserved.NodeId == aRemote.Entity && aObserved.WebUrl == aRemote.WebUrl && aObserved.Actor == actor(aRecord.Plan) && aRemote.Own && aRemote.Actor == aObserved.Actor.Login; };
		const auto commentsFor    = [&](const core::tour_remote_binding& aRemote) -> const std::vector<application::staged_review_comment>& { return aRemote.Kind == core::tour_remote_kind::conversation_comment ? conversationComments : reviewComments; };
		const auto commentMatches = [&](const application::staged_review_comment& aObserved, const core::tour_remote_binding& aRemote) {
			if (!matches(aObserved, aRemote) || aObserved.Reply) {
				return false;
			}
			if (aRemote.Kind == core::tour_remote_kind::conversation_comment) {
				return !aObserved.Source && !aObserved.Review.value();
			}
			const auto review = std::ranges::find(reviews->Reviews, aObserved.Review, &application::staged_review_entity::Id);
			if (review == reviews->Reviews.end() || (aRemote.Review != review->NodeId && aRemote.Review != std::to_string(review->Id.value())) || !collection) {
				return false;
			}
			const auto subject = std::ranges::find(*collection, aObserved.Id, &review_comment_collection_entry::Id);
			return subject != collection->end() && (aRemote.Kind == core::tour_remote_kind::file_comment ? subject->OnFile : subject->OnLine);
		};
		if (draft.Remote->Kind == core::tour_remote_kind::review) {
			const auto found = std::ranges::find(reviews->Reviews, application::review_database_id{ draft.Remote->DatabaseId }, &application::staged_review_entity::Id);
			if (found == reviews->Reviews.end() || !matches(*found, *draft.Remote) || found->State == application::staged_review_state::pending || found->Body != expected(*draft.Remote, draft.IndexBaseline->Raw)) {
				return false;
			}
		} else {
			const auto& comments = commentsFor(*draft.Remote);
			const auto  found    = std::ranges::find(comments, draft.Remote->DatabaseId, &application::staged_review_comment::Id);
			if (found == comments.end() || !commentMatches(*found, *draft.Remote) || found->Body != expected(*draft.Remote, draft.IndexBaseline->Raw)) {
				return false;
			}
		}
		for (const auto* stop : stops) {
			if (!stop->Baseline) {
				return false;
			}
			const auto& comments = commentsFor(*stop->Remote);
			const auto  found    = std::ranges::find(comments, stop->Remote->DatabaseId, &application::staged_review_comment::Id);
			if (found == comments.end() || !commentMatches(*found, *stop->Remote) || found->Body != expected(*stop->Remote, stop->Baseline->Raw)) {
				return false;
			}
			auto source = core::published_tour_destination(*stop);
			if (source) {
				source->Blob.reset();
				if (stop->Remote->Kind == core::tour_remote_kind::file_comment) {
					source->FirstLine = 0;
					source->LastLine  = 0;
				}
			}
			if (stop->Remote->Kind != core::tour_remote_kind::conversation_comment && found->Source != source) {
				return false;
			}
		}
		return true;
	}
	auto review_submission_session::verify_staged(const record& aRecord, std::stop_token aStop, const bool aLeftLine) -> staged_check
	{
		// [[BPR-1572]]. The pull request (and, for a LEFT line, GitHub's merge
		// base and the pull request again) is observed last, after every other
		// read here, so it is the last network read before the write this
		// verification admits: a recorded base or head that moves during the
		// review, comment or description reads is still seen.
		const auto checked = verify_staged_reads(aRecord, aStop);
		if (!checked || !*checked) {
			return checked;
		}
		std::optional<staged_read_failure> problem;
		const auto                         identity = observe_exact(aStop, false, aLeftLine, &problem);
		if (problem) {
			return std::unexpected(*problem);
		}
		return identity.has_value();
	}
	auto review_submission_session::verify_staged_reads(const record& aRecord, std::stop_token aStop) -> staged_check
	{
		if (aRecord.Plan.Mixed && (!aRecord.FileBaselineIds.empty() || std::ranges::any_of(aRecord.Plan.Stops, [](const auto& aTourStop) { return aTourStop.Representation == core::tour_representation::file_permalink; }))) {
			const auto files = observe_staged(request(aRecord, operation::list_file_comments), aStop);
			if (!files) {
				return std::unexpected(files.error());
			}
			for (std::size_t i = 0; i < aRecord.Comments.size(); ++i) {
				if (application::staged_stop(aRecord.Plan, i).Representation != core::tour_representation::file_permalink) {
					continue;
				}
				const auto found = std::ranges::find(files->Comments, aRecord.Comments[i].Id, &application::staged_review_comment::Id);
				if (found == files->Comments.end() || *found != aRecord.Comments[i]) {
					return false;
				}
			}
		}
		if (aRecord.Plan.Update) {
			const auto update = verify_tour_update(aRecord, aStop);
			if (!update || !*update) {
				return update;
			}
		}
		if (aRecord.Plan.Compatibility || aRecord.Plan.Mixed) {
			const auto comments = observe_staged(request(aRecord, operation::list_issue_comments), aStop);
			if (!comments) {
				return std::unexpected(comments.error());
			}
			if (!owned_comments(comments->Comments, aRecord)) {
				return false;
			}
			if (aRecord.Comments.empty() || (aRecord.Plan.Mixed && std::ranges::none_of(aRecord.Comments, [](const auto& aComment) { return !aComment.Review.value(); }))) {
				std::vector<std::uint64_t> ids;
				for (const auto& c : comments->Comments) {
					ids.push_back(c.Id);
				}
				std::ranges::sort(ids);
				if (ids != (aRecord.Plan.Mixed ? aRecord.ConversationBaselineIds : aRecord.BaselineIds)) {
					return false;
				}
			}
		}
		if (!aRecord.Plan.Compatibility) {
			if (!aRecord.Review && (!aRecord.Plan.Update || !aRecord.Plan.Stops.empty())) {
				const auto reviews = observe_staged(request(aRecord, operation::list_reviews), aStop);
				if (!reviews) {
					return std::unexpected(reviews.error());
				}
				std::vector<std::uint64_t> ids;
				for (const auto& review : reviews->Reviews) {
					if (review.State == application::staged_review_state::pending) {
						return false;
					}
					ids.push_back(review.Id.value());
				}
				std::ranges::sort(ids);
				return ids == aRecord.BaselineIds;
			}
			if (aRecord.Review) {
				const auto reviews = observe_staged(request(aRecord, operation::read_review), aStop);
				if (!reviews) {
					return std::unexpected(reviews.error());
				}
				if (reviews->Reviews.size() != 1 || reviews->Reviews.front() != *aRecord.Review) {
					return false;
				}
				const auto comments = observe_staged_comments(aRecord, reviews->Reviews.front(), aStop);
				if (!comments) {
					return std::unexpected(comments.error());
				}
				if (!ordered_comments(comments->Comments, application::staged_review_comments(aRecord), comments->Lines)) {
					return false;
				}
			}
		}
		if (aRecord.Pending && aRecord.Pending->Operation == operation::update_description) {
			const auto wire = compile_target_observation_request(Configuration.Target, Configuration.Target.ServerContract);
			if (!wire) {
				return std::unexpected(staged_failure(failure::unsupported, { }, operation::update_description));
			}
			const auto  answer  = perform(*wire, aStop);
			const auto* success = std::get_if<github_mutation_wire_success>(&answer);
			if (!success || success->Response.Status != 200) {
				return std::unexpected(staged_failure(answer, operation::update_description));
			}
			const auto parsed = parse_staged_review_response(success->Response, *aRecord.Pending);
			if (!parsed) {
				return std::unexpected(staged_failure(failure::malformed_response, static_cast<std::uint16_t>(success->Response.Status), operation::update_description));
			}
			return parsed->Description == std::optional{ aRecord.DescriptionDone ? aRecord.Pending->Body : aRecord.Plan.Description->Baseline };
		}
		return true;
	}
	auto review_submission_session::reconcile_staged(record& aRecord, std::stop_token aStop) -> std::expected<state, staged_read_failure>
	{
		if (!application::valid(aRecord) || !aRecord.Pending || !aRecord.PossiblyTransmitted) {
			return state::outcome_unknown;
		}
		std::optional<staged_read_failure> identityProblem;
		const auto                         identity = observe_exact(aStop, true, false, &identityProblem);
		if (!identity) {
			return std::unexpected(identityProblem ? *identityProblem : staged_failure(identity.error()));
		}
		auto next = aRecord;
		if (aRecord.Plan.Update && aRecord.Pending->Operation != operation::create_pending && aRecord.Pending->Operation != operation::create_issue_comment && aRecord.Pending->Operation != operation::create_file_comment && aRecord.Pending->Operation != operation::update_description) {
			next = application::confirm_staged_update(aRecord);
			next.Pending.reset();
			next.PossiblyTransmitted = false;
			const auto desired       = verify_staged(next, aStop);
			if (!desired) {
				return std::unexpected(desired.error());
			}
			if (!*desired) {
				const auto baseline = verify_staged(aRecord, aStop);
				if (!baseline) {
					return std::unexpected(baseline.error());
				}
				return *baseline ? state::outcome_unknown : state::conflict;
			}
		} else if (aRecord.Plan.Mixed && (aRecord.Pending->Operation == operation::create_file_comment || (aRecord.Pending->Operation == operation::update_comment && application::staged_stop(aRecord.Plan, aRecord.Patched).Representation == core::tour_representation::file_permalink))) {
			const auto files = observe_staged(request(aRecord, operation::list_file_comments), aStop);
			if (!files) {
				return std::unexpected(files.error());
			}
			if (aRecord.Pending->Operation == operation::create_file_comment) {
				std::optional<application::staged_review_comment> match;
				for (const auto& file : files->Comments) {
					if (std::ranges::binary_search(aRecord.FileBaselineIds, file.Id) || std::ranges::any_of(aRecord.Comments, [&](const auto& aKnown) { return aKnown.Source && aKnown.Id == file.Id; }) || file.Actor != actor(aRecord.Plan) || file.Body != aRecord.Pending->Body || file.Source != aRecord.Pending->FileSource || (aRecord.Review && file.Review == aRecord.Review->Id)) {
						continue;
					}
					if (match) {
						return state::outcome_unknown;
					}
					match = file;
				}
				if (!match) {
					return state::outcome_unknown;
				}
				next.Comments.push_back(*match);
			} else {
				const auto found = std::ranges::find(files->Comments, aRecord.Pending->Comment, &application::staged_review_comment::Id);
				if (found == files->Comments.end()) {
					return state::outcome_unknown;
				}
				auto expected = aRecord.Comments[aRecord.Patched];
				expected.Body = aRecord.Pending->Body;
				if (*found != expected) {
					return *found == aRecord.Comments[aRecord.Patched] ? state::outcome_unknown : state::conflict;
				}
				next.Comments[next.Patched++].Body = aRecord.Pending->Body;
			}
		} else if ((aRecord.Plan.Compatibility || aRecord.Plan.Mixed) && (aRecord.Pending->Operation == operation::create_issue_comment || aRecord.Pending->Operation == operation::update_issue_comment)) {
			const auto comments = observe_staged(request(aRecord, operation::list_issue_comments), aStop);
			if (!comments) {
				return std::unexpected(comments.error());
			}
			if (aRecord.Pending->Operation == operation::create_issue_comment) {
				if (!owned_comments(comments->Comments, aRecord)) {
					return state::conflict;
				}
				std::optional<application::staged_review_comment> candidate;
				for (const auto& comment : comments->Comments) {
					if (std::ranges::binary_search(aRecord.Plan.Mixed ? aRecord.ConversationBaselineIds : aRecord.BaselineIds, comment.Id) || std::ranges::any_of(aRecord.Comments, [&](const auto& aKnown) { return !aKnown.Review.value() && aKnown.Id == comment.Id; }) || (aRecord.Index && aRecord.Index->Id == comment.Id) || comment.Actor != actor(aRecord.Plan) || comment.Body != aRecord.Pending->Body) {
						continue;
					}
					if (candidate) {
						return state::outcome_unknown;
					}
					candidate = comment;
				}
				if (!candidate) {
					return state::outcome_unknown;
				}
				if (next.Plan.ConversationReply) {
					next.Comments.push_back(*candidate);
					next.Published = true;
				} else if (next.Comments.size() < next.Plan.Stops.size()) {
					next.Comments.push_back(*candidate);
				} else {
					next.Index = *candidate;
				}
			} else if (aRecord.Pending->Operation == operation::update_issue_comment) {
				next.Comments[next.Patched].Body = aRecord.Pending->Body;
				if (!owned_comments(comments->Comments, next)) {
					return owned_comments(comments->Comments, aRecord) ? state::outcome_unknown : state::conflict;
				}
				++next.Patched;
				next.Published = next.Plan.Compatibility && !next.Plan.Update && next.Patched == next.Comments.size();
			} else {
				return state::conflict;
			}
		} else if (!aRecord.Review && !aRecord.Plan.Compatibility && aRecord.Pending->Operation == operation::create_pending) {
			const auto reviews = observe_staged(request(aRecord, operation::list_reviews), aStop);
			if (!reviews) {
				return std::unexpected(reviews.error());
			}
			std::optional<application::staged_review_entity> candidate;
			std::vector<application::staged_review_comment>  membership;
			for (const auto& review : reviews->Reviews) {
				if (std::ranges::binary_search(aRecord.BaselineIds, review.Id.value()) || review.Actor != actor(aRecord.Plan) || review.Commit != aRecord.Plan.Submission.LiveBinding->Target.Semantic.ExpectedHead || review.Body != aRecord.Pending->Body) {
					continue;
				}
				const auto comments = observe_staged_comments(aRecord, review, aStop);
				if (!comments) {
					return std::unexpected(comments.error());
				}
				const auto matched = initial_comments(aRecord.Plan, review.Id, comments->Comments, comments->Lines);
				if (!matched) {
					continue;
				}
				if (candidate) {
					return state::outcome_unknown;
				}
				candidate  = review;
				membership = *matched;
			}
			if (!candidate) {
				return state::outcome_unknown;
			}
			if (candidate->State != application::staged_review_state::pending) {
				return state::conflict;
			}
			next.Review   = *candidate;
			next.Comments = std::move(membership);
		} else if (aRecord.Pending->Operation == operation::update_description) {
			const auto wire = compile_target_observation_request(Configuration.Target, Configuration.Target.ServerContract);
			if (!wire) {
				return std::unexpected(staged_failure(failure::unsupported, { }, operation::update_description));
			}
			const auto  answer  = perform(*wire, aStop);
			const auto* success = std::get_if<github_mutation_wire_success>(&answer);
			if (!success || success->Response.Status != 200) {
				return std::unexpected(staged_failure(answer, operation::update_description));
			}
			const auto parsed = parse_staged_review_response(success->Response, *aRecord.Pending);
			if (!parsed || !parsed->Description) {
				return std::unexpected(staged_failure(failure::malformed_response, static_cast<std::uint16_t>(success->Response.Status), operation::update_description));
			}
			if (*parsed->Description == aRecord.Plan.Description->Baseline) {
				return state::outcome_unknown;
			}
			if (*parsed->Description != aRecord.Pending->Body) {
				return state::conflict;
			}
			// [[BPR-1787]]. An update's description write can be its last
			// step, and so publishes it; the application decides.
			next                 = aRecord.Plan.Update ? application::confirm_staged_update(aRecord) : next;
			next.DescriptionDone = true;
		} else {
			const auto reviews = observe_staged(request(aRecord, operation::read_review), aStop);
			if (!reviews) {
				return std::unexpected(reviews.error());
			}
			if (reviews->Reviews.size() != 1) {
				return state::outcome_unknown;
			}
			const auto comments = observe_staged_comments(aRecord, reviews->Reviews.front(), aStop);
			if (!comments) {
				return std::unexpected(comments.error());
			}
			const auto& review = reviews->Reviews.front();
			const auto  bodies = application::staged_final_bodies(aRecord);
			if (!bodies) {
				return state::conflict;
			}
			auto expectedRecord = aRecord;
			if (aRecord.Pending->Operation == operation::update_comment || aRecord.Pending->Operation == operation::update_pending_comment) {
				if (review != *aRecord.Review) {
					return state::conflict;
				}
				expectedRecord.Comments[aRecord.Patched].Body = aRecord.Pending->Body;
				if (!ordered_comments(comments->Comments, application::staged_review_comments(expectedRecord), comments->Lines)) {
					return ordered_comments(comments->Comments, application::staged_review_comments(aRecord), comments->Lines) ? state::outcome_unknown : state::conflict;
				}
				next.Comments = std::move(expectedRecord.Comments);
				++next.Patched;
			} else if (aRecord.Pending->Operation == operation::submit_comment) {
				if (!ordered_comments(comments->Comments, application::staged_review_comments(aRecord), comments->Lines)) {
					return state::conflict;
				}
				auto expectedReview  = *aRecord.Review;
				expectedReview.Body  = bodies->first;
				expectedReview.State = application::staged_review_state::commented;
				if (review != expectedReview) {
					return review == *aRecord.Review ? state::outcome_unknown : state::conflict;
				}
				next.Review    = review;
				next.Published = true;
			} else {
				return state::conflict;
			}
		}
		if (next.Plan.Mixed) {
			const auto checked = verify_staged_reads(next, aStop);
			if (!checked) {
				return std::unexpected(checked.error());
			}
			if (!*checked) {
				return state::conflict;
			}
		}
		if (next.Plan.Update) {
			const auto checked = verify_tour_update(next, aStop);
			if (!checked) {
				return std::unexpected(checked.error());
			}
			if (!*checked) {
				return state::conflict;
			}
		}
		next.Pending.reset();
		next.PossiblyTransmitted = false;
		++next.Revision;
		const auto saved = Recovery->advance_staged(aRecord, next);
		if (!saved || *saved != next) {
			return state::outcome_unknown;
		}
		aRecord = next;
		return status(aRecord);
	}
	auto review_submission_session::execute_tour(const application::staged_review_plan& aPlan, std::stop_token aStop, bool aWrite, application::staged_child_authorizer aAuthorize) -> application::staged_publication_result
	{
		std::scoped_lock lock{ Mutex };
		ActiveTourTrace       = aPlan.ConversationReply ? nullptr : &aPlan;
		const auto resetTrace = tour_trace_reset{ ActiveTourTrace };
		const auto trace      = [&](core::tour_publication_stage aStage, bool aStarted = false, core::operation_failure aFailure = core::operation_failure::none) {
			if (!aPlan.ConversationReply) {
				application::record_tour_publication(Log.get(), aStage, &aPlan, nullptr, aStarted, aFailure);
			}
		};
		// [[BPR-2628]]. A request refused because this publication's lease
		// was revoked under it says so, rather than reading as a failed
		// check or an unsent step: the connection was replaced.
		const auto revoked   = [&] { return !aStop.stop_requested() && (!Lease || !Lease->active()); };
		const auto leaseLost = [&] {
			trace(core::tour_publication_stage::lease, false, core::operation_failure::unavailable);
			return refused(step::lease, failure::unavailable);
		};
		const auto paused = [&](const record& aRecord, const staged_read_failure& aProblem, step aStep) {
			auto result   = revoked() ? leaseLost() : refused(aStep, aProblem.Failure, aProblem.Operation, aProblem.HttpStatus);
			result.State  = status(aRecord);
			result.Record = aRecord;
			return result;
		};
		try {
			if (aWrite && !aAuthorize) {
				return refused(step::authority, failure::unavailable);
			}
			if (!application::valid(aPlan)) {
				return refused(step::plan_validation, failure::undesignated_target);
			}
			if (!Recovery) {
				return refused(step::recovery_open, failure::unavailable);
			}
			if (!Lease || !Lease->active()) {
				return refused(step::lease, failure::unavailable);
			}
			if (!valid(Configuration)) {
				return refused(step::configuration, failure::undesignated_target);
			}
			if (!application::same_review_submission_identity(*aPlan.Submission.LiveBinding, { Configuration.Target, Configuration.ActingIdentity })) {
				return refused(step::binding, failure::undesignated_target);
			}
			trace(core::tour_publication_stage::journal_read, true);
			auto loaded = Recovery->load_staged(aPlan.Submission.IdempotencyKey);
			if (!loaded) {
				return refused(step::journal_read, failure::unavailable);
			}
			trace(core::tour_publication_stage::journal_read);
			record current;
			if (*loaded) {
				current = **loaded;
				if (current.Plan != aPlan || !application::valid(current)) {
					return { state::conflict, current };
				}
			}
			if (current.Drafting && !aWrite) {
				return { state::ready, current };
			}
			trace(core::tour_publication_stage::credential_scope, true);
			github_mutation_operation_scope operation{ Transport, aStop };
			if (!operation.valid()) {
				return { .State     = current.PossiblyTransmitted ? state::outcome_unknown : (*loaded ? status(current) : state::unavailable),
						 .Record    = *loaded ? std::optional{ current } : std::nullopt,
						 .Failure   = operation.failure(),
						 .Diagnosis = application::staged_publication_diagnosis{ step::credential_scope } };
			}
			trace(core::tour_publication_stage::credential_scope);
			// [[BPR-1560]]. A plan with a stop on a LEFT line asks GitHub's
			// merge base before every write, the first and every resumed one:
			// its LEFT coordinates are numbered in the merge base it was
			// staged against, which can move with base.sha and head unchanged.
			const auto leftLine = !aPlan.Compatibility && std::ranges::any_of(aPlan.Stops, [](const auto& aTourStop) { return aTourStop.Source.Side == core::diff_side::left; });
			if (!*loaded || current.Drafting) {
				if (!aWrite) {
					return current.Drafting ? application::staged_publication_result{ state::ready, current } : application::staged_publication_result{ state::outcome_unknown, { } };
				}
				if (aPlan.Submission.LiveBinding->Target != Configuration.Target) {
					auto result  = refused(step::binding, failure::target_moved);
					result.State = state::conflict;
					return result;
				}
				std::optional<staged_read_failure> identityProblem;
				const auto                         identity = observe_exact(aStop, false, leftLine, &identityProblem);
				if (identityProblem || !identity) {
					if (revoked()) {
						return leaseLost();
					}
				}
				if (identityProblem) {
					return refused(step::identity_check, identityProblem->Failure, identityProblem->Operation, identityProblem->HttpStatus);
				}
				if (!identity) {
					auto result  = refused(step::identity_check, aStop.stop_requested() ? failure::cancelled : identity.error());
					result.State = aStop.stop_requested() ? state::unavailable : state::conflict;
					return result;
				}
				const auto drafting = current.Drafting ? std::optional{ current } : std::nullopt;
				current.Plan        = aPlan;
				current.Drafting    = false;
				if (drafting) {
					++current.Revision;
				}
				trace(core::tour_publication_stage::request_preparation, true);
				current.Pending = application::staged_initial_request(aPlan);
				if (!current.Pending || !compile_staged_review_request(*current.Pending)) {
					return refused(step::request_preparation, failure::unsupported);
				}
				trace(core::tour_publication_stage::request_preparation);
				trace(core::tour_publication_stage::baseline_read, true);
				const auto baseline = observe_staged(request(current, aPlan.Compatibility ? operation::list_issue_comments : operation::list_reviews), aStop);
				if (!baseline) {
					if (revoked()) {
						return leaseLost();
					}
					return refused(step::baseline_read, baseline.error().Failure, aPlan.Compatibility ? operation::list_issue_comments : operation::list_reviews, baseline.error().HttpStatus);
				}
				trace(core::tour_publication_stage::baseline_read);
				for (const auto& comment : baseline->Comments) {
					current.BaselineIds.push_back(comment.Id);
				}
				for (const auto& review : baseline->Reviews) {
					if (review.State == application::staged_review_state::pending) {
						// [[BPR-2676]]. Said for what it is, with where it is:
						// a bare conflict read "The pending review, body, actor
						// or head changed", which named nothing to do.
						// [[BPR-2680]]. With what it holds, so the choice to
						// submit or discard it says what is posted or lost.
						auto found = application::staged_publication_result{ state::conflict, { } };
						if (auto leftover = read_leftover(*aPlan.Submission.LiveBinding, baseline->Reviews, aStop)) {
							found.Leftover = std::move(leftover->Review);
						}
						return found;
					}
					current.BaselineIds.push_back(review.Id.value());
				}
				std::ranges::sort(current.BaselineIds);
				if (aPlan.Mixed) {
					const auto issues = observe_staged(request(current, operation::list_issue_comments), aStop);
					if (!issues) {
						return refused(step::baseline_read, issues.error().Failure, operation::list_issue_comments, issues.error().HttpStatus);
					}
					for (const auto& comment : issues->Comments) {
						current.ConversationBaselineIds.push_back(comment.Id);
					}
					std::ranges::sort(current.ConversationBaselineIds);
					if (std::ranges::any_of(aPlan.Stops, [](const auto& aTourStop) { return aTourStop.Representation == core::tour_representation::file_permalink; })) {
						const auto files = observe_staged(request(current, operation::list_file_comments), aStop);
						if (!files) {
							return refused(step::baseline_read, files.error().Failure, operation::list_file_comments, files.error().HttpStatus);
						}
						for (const auto& file : files->Comments) {
							current.FileBaselineIds.push_back(file.Id);
						}
						std::ranges::sort(current.FileBaselineIds);
					}
				}
				trace(core::tour_publication_stage::journal_save, true);
				const auto admitted = Recovery->advance_staged(drafting, current);
				if (!admitted || *admitted != current) {
					return refused(step::journal_save, failure::unavailable);
				}
				trace(core::tour_publication_stage::journal_save);
			}
			for (std::size_t step = 0; step < 2 * aPlan.Stops.size() + (aPlan.Update ? aPlan.Update->Stops.size() + aPlan.Update->Retired.size() + 8 : 4); ++step) {
				// [[BPR-1378]]. Stop keeps the journal's confirmed prefix or its
				// unknown witness; cancelled reads cannot establish remote drift.
				if (aStop.stop_requested()) {
					return { status(current), current };
				}
				if (current.PossiblyTransmitted) {
					const auto reconciled = reconcile_staged(current, aStop);
					if (!reconciled) {
						return paused(current, reconciled.error(), step::recovery);
					}
					if (*reconciled == state::outcome_unknown || *reconciled == state::conflict) {
						return { *reconciled, current };
					}
				}
				if (!aWrite) {
					const auto checked = verify_staged(current, aStop);
					if (!checked) {
						return paused(current, checked.error(), step::verification);
					}
					if (!*checked) {
						return { aStop.stop_requested() ? status(current) : state::conflict, current };
					}
					return { status(current), current };
				}
				if (!current.Pending) {
					const auto nextRequest = application::staged_next_request(current);
					if (!nextRequest) {
						return { status(current), current };
					}
					auto next    = current;
					next.Pending = *nextRequest;
					++next.Revision;
					trace(core::tour_publication_stage::journal_save, true);
					const auto saved = Recovery->advance_staged(current, next);
					if (!saved || *saved != next) {
						return { state::outcome_unknown, current };
					}
					trace(core::tour_publication_stage::journal_save);
					current = next;
				}
				trace(core::tour_publication_stage::verification, true);
				if (aPlan.Submission.LiveBinding->Target != Configuration.Target) {
					return { current.Published ? state::description_attention : state::conflict, current };
				}
				const auto checked = verify_staged(current, aStop, leftLine);
				if (!checked) {
					trace(core::tour_publication_stage::verification, false, application::operation_failure_of(checked.error().Failure));
					return paused(current, checked.error(), step::verification);
				}
				if (!*checked) {
					trace(core::tour_publication_stage::verification, false, aStop.stop_requested() ? core::operation_failure::cancelled : core::operation_failure::conflict);
					return { aStop.stop_requested() ? status(current) : current.Published ? state::description_attention
																						  : state::conflict,
							 current };
				}
				trace(core::tour_publication_stage::verification);
				const auto wire = compile_staged_review_request(*current.Pending);
				if (!wire) {
					return { state::conflict, current };
				}
				const auto before     = current;
				auto       used       = std::make_shared<std::atomic_bool>(false);
				auto       completion = github_mutation_wire_completion{ github_mutation_wire_error{ .Transmission = github_mutation_transmission::indeterminate } };
				try {
					completion = perform(*wire, aStop, [&, used, before] {
						if (used->exchange(true) || aStop.stop_requested() || !Lease->active() || !aAuthorize(before)) {
							trace(core::tour_publication_stage::admission, false, core::operation_failure::refused);
							return false;
						}
						trace(core::tour_publication_stage::admission);
						auto next                = before;
						next.PossiblyTransmitted = true;
						++next.Revision;
						trace(core::tour_publication_stage::journal_save, true);
						const auto saved = Recovery->advance_staged(before, next);
						trace(core::tour_publication_stage::journal_save, false, saved && *saved == next ? core::operation_failure::none : core::operation_failure::storage_unavailable);
						return saved && *saved == next;
					});
				} catch (...) { /* Durable witness decides whether a write may have escaped. */
				}
				const auto after = Recovery->load_staged(aPlan.Submission.IdempotencyKey);
				if (!after || !*after || (**after).Plan != aPlan || !application::valid(**after)) {
					return { state::outcome_unknown, current };
				}
				current = **after;
				if (!current.PossiblyTransmitted) {
					// [[BPR-1572]]. A write the transport refused before sending it
					// because the pull request moved (the GitHub CLI account
					// wrapper's last read) is a conflict, as the session's own
					// verification is, not a ready tour to resume.
					const auto* refused = std::get_if<github_mutation_wire_error>(&completion);
					if (refused != nullptr && refused->Transmission == github_mutation_transmission::definitely_not_sent
						&& (refused->Failure == application::review_mutation_failure::target_moved || refused->Failure == application::review_mutation_failure::stale_head)) {
						return { current.Published ? state::description_attention : state::conflict, current, refused->Failure };
					}
					if (revoked()) {
						return paused(current, { failure::unavailable }, step::lease);
					}
					return { status(current), current };
				}
				const auto reconciled = reconcile_staged(current, { });
				if (!reconciled) {
					return paused(current, reconciled.error(), step::recovery);
				}
				if (*reconciled == state::outcome_unknown || *reconciled == state::conflict) {
					return { *reconciled, current };
				}
			}
			return { status(current), current };
		} catch (...) {
			return { state::outcome_unknown, { } };
		}
	}
	auto review_submission_session::read_leftover(const application::review_submission_live_binding& aBinding, const std::vector<application::staged_review_entity>& aReviews, std::stop_token aStop) -> std::optional<leftover_reading>
	{
		const auto& who   = aBinding.ActingIdentity;
		const auto  mine  = application::staged_review_actor{ who.DatabaseId, who.NodeId, who.Login };
		const auto  found = std::ranges::find_if(aReviews, [&mine](const auto& aReview) { return aReview.State == application::staged_review_state::pending && aReview.Actor == mine; });
		if (found == aReviews.end()) {
			return std::nullopt;
		}
		auto result = leftover_reading{ .Entity = *found, .Review = { .Id = found->Id, .WebUrl = found->WebUrl, .Holds = { .Summary = found->Body.find_first_not_of(" \t\r\n") != std::string::npos } } };
		// GitHub lists a pending review's comments only in the review's own
		// list (MikeMarcin/BPR-Test#45), each at the commit it was written at,
		// which need not be the expected head. Unread, they are not counted.
		auto comments = observe_staged({ .Binding = aBinding, .Operation = operation::list_comments, .Review = found->Id }, aStop, true);
		// A full page may not be all of them: a count that could be short is
		// not said, and the question then speaks of everything in the review.
		constexpr auto page = std::size_t{ 100U };
		if (comments && comments->Comments.size() < page) {
			std::ranges::sort(comments->Comments, { }, &application::staged_review_comment::Id);
			result.Review.Holds.Comments = static_cast<std::uint32_t>(comments->Comments.size());
			for (std::size_t i = 0U; i < std::min(comments->Comments.size(), core::maximum_leftover_review_excerpts); ++i) {
				result.Review.Holds.Excerpts.push_back(core::leftover_review_excerpt(comments->Comments[i].Body));
			}
		}
		return result;
	}
	auto review_submission_session::settle_leftover_review(const application::staged_review_plan& aPlan, const application::staged_leftover_review& aReview, const core::leftover_review_choice aChoice, std::stop_token aStop, std::function<bool()> aAuthorize) -> application::staged_leftover_result
	{
		using outcome = core::leftover_review_outcome;
		std::scoped_lock lock{ Mutex };
		auto             result = application::staged_leftover_result{ .Choice = aChoice, .Review = aReview };
		const auto       unsent = [&result](const failure aFailure, const std::optional<std::uint16_t> aStatus = std::nullopt) {
			result.Outcome    = aFailure == failure::cancelled ? outcome::stopped : outcome::unavailable;
			result.Failure    = aFailure;
			result.HttpStatus = aStatus;
			return result;
		};
		try {
			if (!aAuthorize || !application::valid(aPlan) || aPlan.ConversationReply || !aReview.Id.value()) {
				return unsent(failure::undesignated_target);
			}
			ActiveTourTrace       = &aPlan;
			const auto resetTrace = tour_trace_reset{ ActiveTourTrace };
			if (!Lease || !Lease->active() || !valid(Configuration)) {
				return unsent(failure::unavailable);
			}
			const auto& binding = *aPlan.Submission.LiveBinding;
			if (!application::same_review_submission_identity(binding, { Configuration.Target, Configuration.ActingIdentity })) {
				return unsent(failure::undesignated_target);
			}
			if (binding.Target != Configuration.Target) {
				return unsent(failure::target_moved);
			}
			github_mutation_operation_scope scope{ Transport, aStop };
			if (!scope.valid()) {
				return unsent(scope.failure());
			}
			std::optional<staged_read_failure> identityProblem;
			const auto                         identity = observe_exact(aStop, false, false, &identityProblem);
			if (identityProblem) {
				return unsent(identityProblem->Failure, identityProblem->HttpStatus);
			}
			if (!identity) {
				return unsent(aStop.stop_requested() ? failure::cancelled : identity.error());
			}
			const auto list   = application::staged_review_request{ .Binding = binding, .Operation = operation::list_reviews };
			const auto listed = observe_staged(list, aStop);
			if (!listed) {
				return unsent(listed.error().Failure, listed.error().HttpStatus);
			}
			const auto before = read_leftover(binding, listed->Reviews, aStop);
			if (!before) {
				// Sent or deleted elsewhere since it was found: out of the way.
				result.Outcome = outcome::gone;
				result.Review.reset();
				return result;
			}
			if (before->Review != aReview) {
				// Never submit or delete more, or other, than was chosen.
				result.Outcome = outcome::changed;
				result.Review  = before->Review;
				return result;
			}
			if (aStop.stop_requested()) {
				return unsent(failure::cancelled);
			}
			const auto submit  = aChoice == core::leftover_review_choice::submit;
			auto       request = application::staged_review_request{ .Binding = binding, .Operation = submit ? operation::submit_comment : operation::discard_pending, .Review = aReview.Id };
			if (submit) {
				// Its own summary, as GitHub holds it: the submit changes no word.
				request.Body = before->Entity.Body;
			}
			const auto wire = compile_staged_review_request(request);
			if (!wire) {
				return unsent(failure::unsupported);
			}
			auto used       = std::make_shared<std::atomic_bool>(false);
			auto completion = github_mutation_wire_completion{ github_mutation_wire_error{ .Transmission = github_mutation_transmission::indeterminate } };
			try {
				completion = perform(*wire, aStop, [this, used, aStop, &aAuthorize] { return !used->exchange(true) && !aStop.stop_requested() && Lease->active() && aAuthorize(); });
			} catch (...) { /* Settled by the read below. */
			}
			auto status  = std::uint16_t{ 0U };
			auto notSent = false;
			auto why     = std::optional<failure>{ };
			if (const auto* answered = std::get_if<github_mutation_wire_success>(&completion)) {
				const auto parsed = parse_staged_review_response(answered->Response, request);
				if (parsed && parsed->Reviews.size() == 1U && parsed->Reviews.front().Id == aReview.Id
					&& parsed->Reviews.front().State == (submit ? application::staged_review_state::commented : application::staged_review_state::pending)) {
					result.Outcome = submit ? outcome::submitted : outcome::discarded;
					result.Review.reset();
					return result;
				}
				status = answered->Response.Status >= 100 && answered->Response.Status <= 599 ? static_cast<std::uint16_t>(answered->Response.Status) : std::uint16_t{ 0U };
				why    = read_status_failure(answered->Response.Status);
			} else if (const auto* error = std::get_if<github_mutation_wire_error>(&completion)) {
				status  = error->HttpStatus;
				notSent = error->Transmission == github_mutation_transmission::definitely_not_sent;
				why     = error->Failure;
			} else {
				notSent = std::get<github_mutation_wire_cancelled>(completion).Transmission == github_mutation_transmission::definitely_not_sent;
				why     = failure::cancelled;
			}
			if (notSent) {
				return unsent(why.value_or(failure::unavailable), status ? std::optional{ status } : std::nullopt);
			}
			// The request may have left: what GitHub lists now says what it
			// did. Read even after a stop, as a tour's own writes are.
			result.Failure    = why;
			result.HttpStatus = status ? std::optional{ status } : std::nullopt;
			const auto after  = observe_staged(list, { });
			if (!after) {
				result.Outcome = outcome::unknown;
				return result;
			}
			const auto now = std::ranges::find(after->Reviews, aReview.Id, &application::staged_review_entity::Id);
			if (now == after->Reviews.end()) {
				result.Outcome = submit ? outcome::gone : outcome::discarded;
				result.Review.reset();
				result.Failure.reset();
				return result;
			}
			if (now->State != application::staged_review_state::pending) {
				result.Outcome = submit ? outcome::submitted : outcome::gone;
				result.Review.reset();
				result.Failure.reset();
				return result;
			}
			result.Outcome = status >= 400U && status < 500U ? outcome::refused : outcome::unavailable;
			if (auto still = read_leftover(binding, after->Reviews, { })) {
				result.Review = std::move(still->Review);
			}
			return result;
		} catch (...) {
			result.Outcome = outcome::unknown;
			return result;
		}
	}
	auto review_submission_session::save_conversation_reply(const application::staged_review_plan& aPlan) -> application::staged_publication_result
	{
		std::scoped_lock lock{ Mutex };
		if (!aPlan.ConversationReply || !application::valid(aPlan) || !Recovery || !Lease || !Lease->active()
			|| !application::same_review_submission_identity(*aPlan.Submission.LiveBinding, { Configuration.Target, Configuration.ActingIdentity })) {
			return { };
		}
		const auto loaded = Recovery->load_staged(aPlan.Submission.IdempotencyKey);
		if (!loaded) {
			return { };
		}
		if (*loaded && (!(**loaded).Drafting || (**loaded).Plan.Generation + 1 != aPlan.Generation)) {
			return { state::conflict, *loaded };
		}
		record next;
		next.Plan        = aPlan;
		next.Drafting    = true;
		next.Revision    = *loaded ? (**loaded).Revision + 1 : 1;
		const auto saved = Recovery->advance_staged(*loaded, next);
		return saved ? application::staged_publication_result{ state::ready, *saved } : application::staged_publication_result{ };
	}
	auto review_submission_session::conversation_replies() -> std::expected<std::vector<application::staged_review_plan>, application::review_mutation_failure>
	{
		std::scoped_lock lock{ Mutex };
		if (!Recovery || !Lease || !Lease->active()) {
			return std::unexpected(application::review_mutation_failure::unavailable);
		}
		const auto records = Recovery->pending_staged();
		if (!records) {
			return std::unexpected(application::review_mutation_failure::unavailable);
		}
		std::vector<application::staged_review_plan> result;
		for (const auto& row : *records) {
			if (!application::valid(row) || !application::same_review_submission_identity(*row.Plan.Submission.LiveBinding, { Configuration.Target, Configuration.ActingIdentity })) {
				return std::unexpected(application::review_mutation_failure::unavailable);
			}
			if (row.Plan.ConversationReply) {
				result.push_back(row.Plan);
			}
		}
		return result;
	}
	auto review_submission_session::publish_tour(const application::staged_review_plan& aPlan, std::stop_token aStop, application::staged_child_authorizer aAuthorize) -> application::staged_publication_result { return execute_tour(aPlan, aStop, true, std::move(aAuthorize)); }
	auto review_submission_session::reconcile_tour(const application::staged_review_plan& aPlan, std::stop_token aStop) -> application::staged_publication_result { return execute_tour(aPlan, aStop, false); }
	auto review_submission_session::pending_tours(std::stop_token aStop) -> std::expected<std::vector<application::staged_review_plan>, application::review_mutation_failure>
	{
		std::scoped_lock lock{ Mutex };
		try {
			if (aStop.stop_requested() || !Recovery || !Lease || !Lease->active()) {
				return std::unexpected(application::review_mutation_failure::unavailable);
			}
			const auto records = Recovery->pending_staged();
			if (!records) {
				return std::unexpected(application::review_mutation_failure::unavailable);
			}
			std::vector<application::staged_review_plan> plans;
			for (const auto& value : *records) {
				if (!application::valid(value) || !application::same_review_submission_identity(*value.Plan.Submission.LiveBinding, { Configuration.Target, Configuration.ActingIdentity })) {
					return std::unexpected(application::review_mutation_failure::unavailable);
				}
				if (!value.Plan.ConversationReply) {
					plans.push_back(value.Plan);
				}
			}
			return plans;
		} catch (...) {
			return std::unexpected(application::review_mutation_failure::unavailable);
		}
	}
}
