#include "bpr/application/review_submission_application_host.hpp"

#include "bpr/application/operation_diagnostics.hpp"
#include "bpr/application/review_submission_recovery_port.hpp"
#include "review_submission_execution_authority.hpp"

#include <algorithm>
#include <limits>
#include <mutex>
#include <utility>

namespace bpr::application {
	review_submission_execution_authority::review_submission_execution_authority(
		core::application_session_id aSession, core::request_generation aGeneration,
		review_submission_request aRequest, std::chrono::steady_clock::time_point aExpiresAt)
		: Session{ aSession }
		, Generation{ aGeneration }
		, Request{ std::move(aRequest) }
		, ExpiresAt{ aExpiresAt }
	{ }
	void review_submission_execution_authority::revoke() noexcept { Revoked.store(true); }
	auto review_submission_execution_authority::active() const noexcept -> bool
	{
		return !Revoked.load() && std::chrono::steady_clock::now() < ExpiresAt;
	}
	auto review_submission_execution_authority::consume(core::application_session_id aSession,
														core::request_generation aGeneration, const review_submission_request& aRequest) -> bool
	{
		// Correlation precedes any summary comparison or validation.
		if (Session != aSession || Generation != aGeneration
			|| Request.Proposal.Draft != aRequest.Proposal.Draft
			|| Request.Proposal.Attempt != aRequest.Proposal.Attempt || !active()
			|| Plan || Request != aRequest || !valid(aRequest) || !aRequest.LiveBinding) {
			return false;
		}
		bool expected = false;
		return Consumed.compare_exchange_strong(expected, true);
	}
	auto detail::review_submission_user_authority_issuer::issue(core::application_session_id aSession,
																core::request_generation aGeneration, const review_submission_request& aRequest) -> review_submission_execution_grant
	{
#if defined(BPR_APPLICATION_TESTING)
		static_cast<void>(aSession);
		static_cast<void>(aGeneration);
		static_cast<void>(aRequest);
		return { };
#else
		if (aSession.value() == 0U || aGeneration.value() == 0U || !valid(aRequest) || !aRequest.LiveBinding) {
			return { };
		}
		return review_submission_execution_grant{ new review_submission_execution_authority{
			aSession, aGeneration, aRequest, std::chrono::steady_clock::now() + std::chrono::minutes{ 5 } } };
#endif
	}
#if defined(BPR_APPLICATION_TESTING)
	auto make_review_submission_testing_grant(core::application_session_id aSession,
											  core::request_generation aGeneration, const review_submission_request& aRequest,
											  std::chrono::steady_clock::time_point aExpiresAt) -> review_submission_execution_grant
	{
		if (aSession.value() == 0U || aGeneration.value() == 0U || !valid(aRequest) || !aRequest.LiveBinding) {
			return { };
		}
		return review_submission_execution_grant{ new review_submission_execution_authority{ aSession, aGeneration, aRequest, aExpiresAt } };
	}
#endif

	auto review_submission_execution_authority::consume(core::application_session_id aSession, core::request_generation aGeneration, const staged_review_plan& aPlan) -> bool
	{
		if (Session != aSession || Generation != aGeneration || !Plan || *Plan != aPlan || !valid(aPlan) || !active()) {
			return false;
		}
		bool expected = false;
		return Consumed.compare_exchange_strong(expected, true);
	}
	auto review_submission_execution_authority::consume_child(const staged_publication_record& aRecord) -> bool
	{
		if (!Consumed.load() || !active() || !Plan || *Plan != aRecord.Plan || !valid(aRecord) || aRecord.PossiblyTransmitted || !aRecord.Pending || aRecord.Pending != staged_next_request(aRecord)) {
			return false;
		}
		auto last = LastChild.load();
		return aRecord.Revision > last && LastChild.compare_exchange_strong(last, aRecord.Revision);
	}
	auto detail::review_submission_user_authority_issuer::issue(core::application_session_id aSession, core::request_generation aGeneration, const staged_review_plan& aPlan) -> review_submission_execution_grant
	{
#if defined(BPR_APPLICATION_TESTING)
		static_cast<void>(aSession);
		static_cast<void>(aGeneration);
		static_cast<void>(aPlan);
		return { };
#else
		if (!valid(aPlan)) {
			return { };
		}
		auto grant = issue(aSession, aGeneration, aPlan.Submission);
		if (grant) {
			grant->Plan = aPlan;
		}
		return grant;
#endif
	}
#if defined(BPR_APPLICATION_TESTING)
	auto make_review_submission_testing_grant(core::application_session_id aSession, core::request_generation aGeneration, const staged_review_plan& aPlan, std::chrono::steady_clock::time_point aExpiresAt) -> review_submission_execution_grant
	{
		if (!valid(aPlan)) {
			return { };
		}
		auto grant = make_review_submission_testing_grant(aSession, aGeneration, aPlan.Submission, aExpiresAt);
		if (grant) {
			grant->Plan = aPlan;
		}
		return grant;
	}
#endif

	struct review_submission_application_host::implementation final : std::enable_shared_from_this<implementation>
	{
		enum class operation { discover_conversation_replies,
							   save_conversation_reply,
							   discover,
							   submit,
							   reconcile,
							   observe_tour_destinations,
							   discover_tours,
							   publish_tour,
							   reconcile_tour,
							   settle_leftover_review,
							   lookup };
		struct record
		{
			review_submission_host_context           Context;
			operation                                Operation = operation::discover;
			std::optional<review_submission_request> Request;
			std::optional<staged_review_plan>        Plan;
			std::optional<core::review_tour>         DestinationQuery;
			/// [[BPR-2680]]. The leftover review to settle, and how.
			std::optional<staged_leftover_review> Leftover;
			core::leftover_review_choice          Choice = core::leftover_review_choice::discard;
			review_submission_execution_grant     Grant;
			std::stop_source                      Stop;
			std::string                           Key;
			/// [[RFC-BPR-0105]]. Guarded by the host mutex: the effect began on
			/// its lane, or it was abandoned before it could begin and its
			/// terminal was already delivered.
			bool Started   = false;
			bool Abandoned = false;
		};
		review_submission_provider_factory   Factory;
		review_submission_live_binding       Binding;
		core::application_session_id         Session;
		core::request_generation             Generation;
		effect_executor&                     Effects;
		decision_executor&                   Decisions;
		review_submission_projection_port&   Projection;
		insights_review_capture              Insights;
		std::shared_ptr<diagnostic_log_port> Log;
		mutable std::mutex                   Mutex;
		std::shared_ptr<record>              Active;
		std::uint64_t                        Next    = 0U;
		bool                                 Closing = false;

		implementation(review_submission_provider_factory aFactory, review_submission_live_binding aBinding,
					   core::application_session_id aSession, core::request_generation aGeneration,
					   effect_executor& aEffects, decision_executor& aDecisions, review_submission_projection_port& aProjection, insights_review_capture aInsights, std::shared_ptr<diagnostic_log_port> aLog)
			: Factory{ std::move(aFactory) }
			, Binding{ std::move(aBinding) }
			, Session{ aSession }
			, Generation{ aGeneration }
			, Effects{ aEffects }
			, Decisions{ aDecisions }
			, Projection{ aProjection }
			, Insights{ std::move(aInsights) }
			, Log{ std::move(aLog) }
		{ }

		/// A leftover review's own requests are traced by the session that
		/// makes them; it is no step of the publication it precedes.
		static auto tour(const record& aRecord) -> bool
		{
			return aRecord.Operation == operation::discover_tours || (aRecord.Plan && !aRecord.Plan->ConversationReply && aRecord.Operation != operation::settle_leftover_review);
		}
		static auto refused(const record& aRecord, review_mutation_failure aFailure, bool aBeforeEffect, const core::review_submission_refusal_reason aReason = core::review_submission_refusal_reason::request_stopped) -> review_submission_host_terminal
		{
			if (aRecord.Operation == operation::observe_tour_destinations) {
				return { aRecord.Context, tour_destination_observations{ std::unexpected(aFailure) } };
			}
			if (aRecord.Operation == operation::discover_tours || aRecord.Operation == operation::discover_conversation_replies) {
				return { aRecord.Context, staged_review_discovery{ std::unexpected(aFailure) } };
			}
			if (aRecord.Operation == operation::settle_leftover_review) {
				// Refused here, nothing was sent: before the effect, or by a
				// provider whose answer could not be used, which sends
				// nothing it does not answer for.
				return { aRecord.Context, staged_leftover_result{ .Choice = aRecord.Choice, .Outcome = !aBeforeEffect ? core::leftover_review_outcome::unknown : aFailure == review_mutation_failure::cancelled ? core::leftover_review_outcome::stopped
																																																				: core::leftover_review_outcome::unavailable,
																  .Review  = aRecord.Leftover,
																  .Failure = aFailure } };
			}
			if (aRecord.Plan) {
				return { aRecord.Context, staged_publication_result{ .State = aBeforeEffect ? staged_publication_state::unavailable : staged_publication_state::outcome_unknown, .Failure = aFailure, .Diagnosis = aBeforeEffect ? std::optional{ staged_publication_diagnosis{ staged_publication_step::authority, { }, { } } } : std::nullopt } };
			}
			if (aRecord.Operation == operation::discover) {
				return { aRecord.Context, review_submission_discovery{ std::unexpected(aFailure) } };
			}
			if (aRecord.Operation == operation::lookup) {
				return { aRecord.Context, review_submission_lookup{ .Key = aRecord.Key, .Request = std::unexpected(aFailure) } };
			}
			auto result = review_submission_result{ .Request = *aRecord.Request, .Publication = aBeforeEffect && aRecord.Operation == operation::submit ? review_submission_publication::definitely_not_published : review_submission_publication::indeterminate, .Failure = aFailure };
			if (aBeforeEffect) {
				result.Refused = core::review_submission_refusal{ .Check = core::review_submission_refusal_check::host, .Reason = aReason };
			}
			return { aRecord.Context, std::move(result) };
		}
		/// [[BPR-2263]]. A submission or check refused here before the
		/// provider ran: logged as its ending, with the check and reason.
		auto refuse(const record& aRecord, const review_mutation_failure aFailure, const core::review_submission_refusal_reason aReason) -> review_submission_host_terminal
		{
			// [[BPR-2265]]. A provider the factory could not build is logged
			// for every operation; a tour's own trace already says it.
			const auto submission = aRecord.Request && (aRecord.Operation == operation::submit || aRecord.Operation == operation::reconcile);
			if (submission || (aReason == core::review_submission_refusal_reason::provider_unavailable && !tour(aRecord))) {
				const auto comments = aRecord.Request ? aRecord.Request->Proposal.Comments.size() : std::size_t{ 0U };
				record_review_submission_ending(Log.get(), { .Ending = core::review_submission_ending::not_sent, .Run = aRecord.Operation == operation::submit ? core::review_submission_run::submit : core::review_submission_run::check, .Stop = review_submission_stop_of(aFailure), .Comments = static_cast<std::uint16_t>(std::min<std::size_t>(comments, core::maximum_review_submission_comments)), .Cause = core::review_submission_refusal{ .Check = core::review_submission_refusal_check::host, .Reason = aReason } });
			}
			return refused(aRecord, aFailure, true, aReason);
		}
		void complete(const std::shared_ptr<record>& aRecord, review_submission_host_terminal aTerminal)
		{
			{
				std::scoped_lock lock{ Mutex };
				if (Active != aRecord || aTerminal.Context != aRecord->Context) {
					return;
				}
				Active.reset();
			}
			if (tour(*aRecord)) {
				const auto* result  = std::get_if<staged_publication_result>(&aTerminal.Outcome);
				auto        failure = core::operation_failure::none;
				if (const auto* discovered = std::get_if<staged_review_discovery>(&aTerminal.Outcome); discovered && !*discovered) {
					failure = operation_failure_of(discovered->error());
				}
				if (result && result->Diagnosis) {
					using stage  = core::tour_publication_stage;
					auto stopped = stage::admission;
					switch (result->Diagnosis->Step) {
					case staged_publication_step::authority:           stopped = stage::admission; break;
					case staged_publication_step::plan_validation:     stopped = stage::plan_validation; break;
					case staged_publication_step::recovery_open:       stopped = stage::recovery_open; break;
					case staged_publication_step::lease:               stopped = stage::lease; break;
					case staged_publication_step::configuration:       stopped = stage::configuration; break;
					case staged_publication_step::binding:             stopped = stage::binding; break;
					case staged_publication_step::journal_read:        stopped = stage::journal_read; break;
					case staged_publication_step::credential_scope:    stopped = stage::credential_scope; break;
					case staged_publication_step::journal_save:        stopped = stage::journal_save; break;
					case staged_publication_step::identity_check:      stopped = stage::identity_check; break;
					case staged_publication_step::request_preparation: stopped = stage::request_preparation; break;
					case staged_publication_step::baseline_read:       stopped = stage::baseline_read; break;
					case staged_publication_step::verification:        stopped = stage::verification; break;
					case staged_publication_step::recovery:            stopped = stage::recovery; break;
					}
					record_tour_publication(Log.get(), stopped, aRecord->Plan ? &*aRecord->Plan : nullptr, result);
				}
				record_tour_publication(Log.get(), core::tour_publication_stage::terminal, aRecord->Plan ? &*aRecord->Plan : nullptr, result, false, failure);
			}
			// Accepted work still terminates during shutdown. The owner keeps
			// the projection alive and rejects retired session/generation first.
			try {
				Projection.publish(aTerminal);
			} catch (...) { }
		}
		/// [[RFC-BPR-0105]]. Marks the record started unless it was abandoned,
		/// and tells the projection on the decision lane that it started.
		auto begin(const std::shared_ptr<record>& aRecord) -> bool
		{
			{
				std::scoped_lock lock{ Mutex };
				if (aRecord->Abandoned) {
					return false;
				}
				aRecord->Started = true;
			}
			auto self = shared_from_this();
			try {
				Decisions.post([self, aRecord] {
					{
						std::scoped_lock lock{ self->Mutex };
						if (self->Active != aRecord) {
							return;
						}
					}
					try {
						self->Projection.started(aRecord->Context);
					} catch (...) { }
				});
			} catch (...) { }
			return true;
		}
		/// [[BPR-1992]]. Consumes the grant for one write and, when it is
		/// granted, tells the projection on the decision lane what GitHub has
		/// confirmed before it.
		auto authorize_child(const std::shared_ptr<record>& aRecord, const staged_publication_record& aChild) -> bool
		{
			if (!aRecord->Grant || !aRecord->Grant->consume_child(aChild)) {
				return false;
			}
			auto self = shared_from_this();
			try {
				Decisions.post([self, aRecord, progress = aChild] {
					{
						std::scoped_lock lock{ self->Mutex };
						if (self->Active != aRecord) {
							return;
						}
					}
					try {
						self->Projection.progressed(aRecord->Context, progress);
					} catch (...) { }
				});
			} catch (...) { }
			return true;
		}
		/// [[RFC-BPR-0105]]. Ends accepted work that has not begun: it will
		/// never run, and its one terminal (cancelled before any effect) is
		/// delivered now.
		auto abandon(const review_submission_host_context& aContext) -> bool
		{
			std::shared_ptr<record> abandoned;
			{
				std::scoped_lock lock{ Mutex };
				if (!Active || Active->Context != aContext || Active->Started || Active->Abandoned) {
					return false;
				}
				abandoned            = Active;
				abandoned->Abandoned = true;
				abandoned->Stop.request_stop();
				if (abandoned->Grant) {
					abandoned->Grant->revoke();
				}
			}
			terminal(abandoned, refused(*abandoned, review_mutation_failure::cancelled, true));
			return true;
		}
		void terminal(const std::shared_ptr<record>& aRecord, review_submission_host_terminal aTerminal)
		{
			auto self = shared_from_this();
			Decisions.post([self, aRecord, terminal = std::move(aTerminal)]() mutable {
				self->complete(aRecord, std::move(terminal));
			});
		}
		auto perform(const std::shared_ptr<record>& aRecord) -> review_submission_host_terminal
		{
			if (tour(*aRecord)) {
				const auto stage = aRecord->Operation == operation::discover_tours ? core::tour_publication_stage::discovery : aRecord->Operation == operation::reconcile_tour ? core::tour_publication_stage::recovery
																																											   : core::tour_publication_stage::publish;
				record_tour_publication(Log.get(), stage, aRecord->Plan ? &*aRecord->Plan : nullptr, nullptr, true);
			}
			if (aRecord->Stop.stop_requested()) {
				return refuse(*aRecord, review_mutation_failure::cancelled, core::review_submission_refusal_reason::request_stopped);
			}
			if (aRecord->Grant && !aRecord->Grant->active()) {
				return refuse(*aRecord, review_mutation_failure::cancelled, core::review_submission_refusal_reason::grant_inactive);
			}
			// Each operation opens and closes its provider on this effect lane.
			// Recovery is durable; no storage destructor runs on the UI lane.
			if (tour(*aRecord)) {
				record_tour_publication(Log.get(), core::tour_publication_stage::factory, aRecord->Plan ? &*aRecord->Plan : nullptr, nullptr, true);
			}
			auto factory = review_submission_provider_factory{ };
			{
				std::scoped_lock lock{ Mutex };
				factory = Factory;
			}
			auto created = factory ? factory() : std::expected<std::unique_ptr<review_submission_port>, review_mutation_failure>{ std::unexpected(review_mutation_failure::unavailable) };
			if (tour(*aRecord)) {
				record_tour_publication(Log.get(), core::tour_publication_stage::factory, aRecord->Plan ? &*aRecord->Plan : nullptr, nullptr, false, !created ? operation_failure_of(created.error()) : !*created ? core::operation_failure::unavailable
																																																				  : core::operation_failure::none);
			}
			if (!created || !*created) {
				return refuse(*aRecord, created ? review_mutation_failure::unavailable : created.error(), core::review_submission_refusal_reason::provider_unavailable);
			}
			auto provider = std::move(*created);
			if (aRecord->Stop.stop_requested()) {
				return refuse(*aRecord, review_mutation_failure::cancelled, core::review_submission_refusal_reason::request_stopped);
			}
			if (aRecord->Grant && !aRecord->Grant->active()) {
				return refuse(*aRecord, review_mutation_failure::cancelled, core::review_submission_refusal_reason::grant_inactive);
			}
			if (aRecord->Operation == operation::observe_tour_destinations) {
				auto        observed = provider->tour_destinations(*aRecord->DestinationQuery, aRecord->Stop.get_token());
				const auto& query    = *aRecord->DestinationQuery;
				if (observed && (observed->Owner != query.Owner || observed->Draft != query.Id || observed->Revision != query.Revision || observed->Head != query.ObservedHead.value_or(query.Head) || observed->Observations.size() > query.Stops.size())) {
					observed = std::unexpected(review_mutation_failure::target_moved);
				}
				return { aRecord->Context, std::move(observed) };
			}
			if (aRecord->Operation == operation::discover_tours || aRecord->Operation == operation::discover_conversation_replies) {
				auto pending = aRecord->Operation == operation::discover_tours ? provider->pending_tours(aRecord->Stop.get_token()) : provider->conversation_replies();
				if (pending && (pending->size() > maximum_review_mutation_recovery_records || std::ranges::any_of(*pending, [&](const auto& aP) { return !valid(aP) || !same_review_submission_identity(*aP.Submission.LiveBinding, Binding); }))) {
					return refused(*aRecord, review_mutation_failure::undesignated_target, true);
				}
				return { aRecord->Context, std::move(pending) };
			}
			if (aRecord->Operation == operation::settle_leftover_review) {
				// [[BPR-2680]]. The grant is asked once more at the write
				// itself, so a stop or a revocation between the reads and the
				// write sends nothing.
				auto result = provider->settle_leftover_review(*aRecord->Plan, *aRecord->Leftover, aRecord->Choice, aRecord->Stop.get_token(), [aRecord] { return aRecord->Grant && aRecord->Grant->active() && !aRecord->Stop.stop_requested(); });
				if (result.Choice != aRecord->Choice) {
					return refused(*aRecord, review_mutation_failure::unavailable, false);
				}
				return { aRecord->Context, std::move(result) };
			}
			if (aRecord->Plan) {
				auto result = aRecord->Operation == operation::save_conversation_reply ? provider->save_conversation_reply(*aRecord->Plan) : aRecord->Operation == operation::publish_tour ? provider->publish_tour(*aRecord->Plan, aRecord->Stop.get_token(), [this, aRecord](const auto& aChild) { return authorize_child(aRecord, aChild); })
																																														   : provider->reconcile_tour(*aRecord->Plan, aRecord->Stop.get_token());
				if (result.Record && (!valid(*result.Record) || result.Record->Plan != *aRecord->Plan)) {
					return refused(*aRecord, review_mutation_failure::unavailable, false);
				}
				if (result.Record && result.Record->Published && result.Record->Review && !result.Record->Plan.ConversationReply && !result.Record->Plan.Update) {
					Insights.record(core::insights_review_kind::submitted, std::to_string(result.Record->Review->Id.value()));
				}
				return { aRecord->Context, std::move(result) };
			}
			if (aRecord->Operation == operation::discover) {
				auto pending = provider->pending(aRecord->Stop.get_token());
				if (pending) {
					if (pending->size() > maximum_review_mutation_recovery_records) {
						return refused(*aRecord, review_mutation_failure::unavailable, true);
					}
					for (const auto& request : *pending) {
						if (!valid(request) || !request.LiveBinding || !same_review_submission_identity(*request.LiveBinding, Binding)) {
							return refused(*aRecord, review_mutation_failure::undesignated_target, true);
						}
					}
				}
				// [[BPR-1541]]. Each restored attempt brings the reason its
				// record keeps, so the page can say it before Check status.
				auto unknown = std::map<std::string, core::review_submission_unknown_diagnosis>{ };
				if (pending) {
					for (const auto& request : *pending) {
						if (auto kept = provider->last_unknown(request.IdempotencyKey, aRecord->Stop.get_token()); kept && core::valid(*kept)) {
							unknown.emplace(request.IdempotencyKey, *kept);
						}
					}
				}
				return { aRecord->Context, std::move(pending), std::move(unknown) };
			}
			if (aRecord->Operation == operation::lookup) {
				auto found = provider->admitted(aRecord->Key, aRecord->Stop.get_token());
				if (found && *found
					&& (!valid(**found) || (**found).IdempotencyKey != aRecord->Key || !(**found).LiveBinding || !same_review_submission_identity(*(**found).LiveBinding, Binding))) {
					return refused(*aRecord, review_mutation_failure::undesignated_target, true);
				}
				return { aRecord->Context, review_submission_lookup{ .Key = aRecord->Key, .Request = std::move(found) } };
			}
			auto        result   = aRecord->Operation == operation::submit
				? provider->submit_and_reconcile(*aRecord->Request, aRecord->Stop.get_token())
				: provider->reconcile(*aRecord->Request, aRecord->Stop.get_token());
			const auto& expected = *aRecord->Request;
			if (result.Request.Proposal.Draft != expected.Proposal.Draft
				|| result.Request.Proposal.Attempt != expected.Proposal.Attempt
				|| result.Request.Proposal.Target != expected.Proposal.Target
				|| result.Request.Proposal.ActingAccount != expected.Proposal.ActingAccount
				|| result.Request != expected) {
				return refused(*aRecord, review_mutation_failure::unavailable, false);
			}
			if ((result.Publication != review_submission_publication::published
				 && result.Publication != review_submission_publication::indeterminate
				 && result.Publication != review_submission_publication::definitely_not_published)
				|| (result.Publication == review_submission_publication::published
					&& (!result.Receipt || !valid(*result.Receipt, expected)))
				|| (result.Publication != review_submission_publication::published && result.Receipt)) {
				return refused(*aRecord, review_mutation_failure::unavailable, false);
			}
			if (result.Publication == review_submission_publication::published && result.Receipt) {
				const auto disposition = result.Receipt->Disposition;
				Insights.record(core::insights_review_kind::submitted, std::to_string(result.Receipt->ReviewDatabaseId.value()), 0, false, disposition == core::review_disposition::approve ? 0 : disposition == core::review_disposition::request_changes ? 1
																																																														   : 2);
			}
			return { aRecord->Context, std::move(result) };
		}
		auto enqueue(operation aOperation, const review_submission_request* aRequest, review_submission_execution_grant aGrant, const staged_review_plan* aPlan = nullptr, std::string aKey = { }, const core::review_tour* aDestinationQuery = nullptr, const staged_leftover_review* aLeftover = nullptr, const core::leftover_review_choice aChoice = core::leftover_review_choice::discard) -> std::optional<review_submission_host_context>
		{
			// [[BPR-2680]]. A leftover review's requests are traced by the
			// session; its admission is no stage of the tour's publication.
			const auto traced           = aPlan && !aPlan->ConversationReply && aOperation != operation::settle_leftover_review;
			const auto admissionRefused = [&]() -> std::optional<review_submission_host_context> {
				if (traced) {
					record_tour_publication(Log.get(), core::tour_publication_stage::admission, aPlan, nullptr, false, core::operation_failure::refused);
				}
				return std::nullopt;
			};
			if (traced) {
				record_tour_publication(Log.get(), core::tour_publication_stage::admission, aPlan, nullptr, true);
			}
			std::shared_ptr<record> request;
			{
				std::scoped_lock lock{ Mutex };
				if (Closing || Active || !Factory || Session.value() == 0U || Generation.value() == 0U
					|| !valid(Binding) || Next == std::numeric_limits<std::uint64_t>::max()) {
					return admissionRefused();
				}
				if (aOperation == operation::lookup
					&& (aKey.empty() || aKey.size() > maximum_review_submission_idempotency_key_bytes
						|| !std::ranges::all_of(aKey, [](const char aValue) { return aValue > ' ' && aValue < '\x7f'; }))) {
					return admissionRefused();
				}
				if (aDestinationQuery && (core::validate(*aDestinationQuery) != core::tour_refusal::none || aDestinationQuery->Stops.size() > maximum_staged_review_comments || aDestinationQuery->Owner.Host != Binding.Target.Semantic.Host || aDestinationQuery->Owner.Repository != Binding.Target.Semantic.Repository || aDestinationQuery->Owner.PullRequest != Binding.Target.Semantic.PullRequest || aDestinationQuery->Owner.Account != Binding.ActingIdentity.Account)) {
					return admissionRefused();
				}
				if (aPlan) {
					if (!valid(*aPlan) || (aOperation == operation::publish_tour ? *aPlan->Submission.LiveBinding != Binding : !same_review_submission_identity(*aPlan->Submission.LiveBinding, Binding))) {
						return admissionRefused();
					}
					const auto writes = aOperation == operation::publish_tour || aOperation == operation::settle_leftover_review;
					if (aOperation == operation::settle_leftover_review && (*aPlan->Submission.LiveBinding != Binding || aPlan->ConversationReply || aLeftover == nullptr || aLeftover->Id.value() == 0U)) {
						return admissionRefused();
					}
					if (writes && (!aGrant || !aGrant->consume(Session, Generation, *aPlan))) {
						return admissionRefused();
					}
				}
				if (aRequest) {
					if (!aRequest->LiveBinding
						|| (aOperation == operation::submit ? *aRequest->LiveBinding != Binding : !same_review_submission_identity(*aRequest->LiveBinding, Binding))) {
						return admissionRefused();
					}
					if (aOperation == operation::submit) {
						if (!aGrant || !aGrant->consume(Session, Generation, *aRequest)) {
							return admissionRefused();
						}
					} else if (!valid(*aRequest)) {
						return admissionRefused();
					}
				}
				request            = std::make_shared<record>();
				request->Context   = { core::request_id{ ++Next }, Session, Generation };
				request->Operation = aOperation;
				if (aRequest) {
					request->Request = *aRequest;
				}
				if (aPlan) {
					request->Plan = *aPlan;
				}
				if (aDestinationQuery) {
					request->DestinationQuery = *aDestinationQuery;
				}
				if (aLeftover) {
					request->Leftover = *aLeftover;
					request->Choice   = aChoice;
				}
				request->Grant = std::move(aGrant);
				request->Key   = std::move(aKey);
				Active         = request;
			}
			if (traced) {
				record_tour_publication(Log.get(), core::tour_publication_stage::admission, aPlan);
			}
			auto self = shared_from_this();
			try {
				Effects.post([self, request] {
					if (!self->begin(request)) {
						// [[RFC-BPR-0105]]. Abandoned while it waited: its
						// terminal was delivered then, and nothing is sent.
						return;
					}
					auto outcome = refused(*request, review_mutation_failure::unavailable, false);
					try {
						outcome = self->perform(request);
					} catch (...) { }
					self->terminal(request, std::move(outcome));
				});
			} catch (...) {
				terminal(request, refused(*request, review_mutation_failure::unavailable, true, core::review_submission_refusal_reason::admission_refused));
			}
			return request->Context;
		}
	};
	review_submission_application_host::review_submission_application_host(review_submission_provider_factory aFactory,
																		   review_submission_live_binding aBinding, core::application_session_id aSession, core::request_generation aGeneration,
																		   effect_executor& aEffects, decision_executor& aDecisions, review_submission_projection_port& aProjection, insights_review_capture aInsights, std::shared_ptr<diagnostic_log_port> aLog)
		: Implementation{ std::make_shared<implementation>(std::move(aFactory), std::move(aBinding), aSession, aGeneration, aEffects, aDecisions, aProjection, std::move(aInsights), std::move(aLog)) }
	{ }
	review_submission_application_host::~review_submission_application_host() { shutdown(); }
	auto review_submission_application_host::discover() -> std::optional<review_submission_host_context> { return Implementation->enqueue(implementation::operation::discover, nullptr, { }); }
	auto review_submission_application_host::submit(const review_submission_request& aRequest, review_submission_execution_grant aGrant) -> std::optional<review_submission_host_context> { return Implementation->enqueue(implementation::operation::submit, &aRequest, std::move(aGrant)); }
	auto review_submission_application_host::reconcile(const review_submission_request& aRequest) -> std::optional<review_submission_host_context> { return Implementation->enqueue(implementation::operation::reconcile, &aRequest, { }); }
	auto review_submission_application_host::discover_conversation_replies() -> std::optional<review_submission_host_context> { return Implementation->enqueue(implementation::operation::discover_conversation_replies, nullptr, { }); }
	auto review_submission_application_host::save_conversation_reply(const staged_review_plan& aPlan) -> std::optional<review_submission_host_context> { return Implementation->enqueue(implementation::operation::save_conversation_reply, nullptr, { }, &aPlan); }
	auto review_submission_application_host::observe_tour_destinations(const core::review_tour& aQuery) -> std::optional<review_submission_host_context> { return Implementation->enqueue(implementation::operation::observe_tour_destinations, nullptr, { }, nullptr, { }, &aQuery); }
	auto review_submission_application_host::discover_tours() -> std::optional<review_submission_host_context> { return Implementation->enqueue(implementation::operation::discover_tours, nullptr, { }); }
	auto review_submission_application_host::publish_tour(const staged_review_plan& aPlan, review_submission_execution_grant aGrant) -> std::optional<review_submission_host_context> { return Implementation->enqueue(implementation::operation::publish_tour, nullptr, std::move(aGrant), &aPlan); }
	auto review_submission_application_host::reconcile_tour(const staged_review_plan& aPlan) -> std::optional<review_submission_host_context> { return Implementation->enqueue(implementation::operation::reconcile_tour, nullptr, { }, &aPlan); }
	auto review_submission_application_host::settle_leftover_review(const staged_review_plan& aPlan, const staged_leftover_review& aReview, const core::leftover_review_choice aChoice, review_submission_execution_grant aGrant) -> std::optional<review_submission_host_context> { return Implementation->enqueue(implementation::operation::settle_leftover_review, nullptr, std::move(aGrant), &aPlan, { }, nullptr, &aReview, aChoice); }
	auto review_submission_application_host::lookup(std::string aKey) -> std::optional<review_submission_host_context> { return Implementation->enqueue(implementation::operation::lookup, nullptr, { }, nullptr, std::move(aKey)); }
	void review_submission_application_host::cancel(review_submission_host_context aContext) noexcept
	{
		std::scoped_lock lock{ Implementation->Mutex };
		if (Implementation->Active && Implementation->Active->Context == aContext) {
			Implementation->Active->Stop.request_stop();
			if (Implementation->Active->Grant) {
				Implementation->Active->Grant->revoke();
			}
		}
	}
	auto review_submission_application_host::abandon(review_submission_host_context aContext) -> bool { return Implementation->abandon(aContext); }
	void review_submission_application_host::renew(review_submission_provider_factory aFactory)
	{
		if (!aFactory) {
			return;
		}
		std::scoped_lock lock{ Implementation->Mutex };
		Implementation->Factory = std::move(aFactory);
	}
	void review_submission_application_host::shutdown() noexcept
	{
		std::scoped_lock lock{ Implementation->Mutex };
		Implementation->Closing = true;
		if (Implementation->Active) {
			Implementation->Active->Stop.request_stop();
			if (Implementation->Active->Grant) {
				Implementation->Active->Grant->revoke();
			}
		}
	}
	auto review_submission_application_host::is_quiescent() const noexcept -> bool
	{
		std::scoped_lock lock{ Implementation->Mutex };
		return !Implementation->Active;
	}
}
