#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_REVIEW_SUBMISSION_PORT_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_REVIEW_SUBMISSION_PORT_HPP

#include "bpr/application/review_submission_contract.hpp"
#include "bpr/application/staged_review_publication.hpp"
#include "bpr/core/review_submission_refusal.hpp"
#include "bpr/core/review_submission_unknown.hpp"

namespace bpr::application {

	/// \brief Distinguishes confirmed publication from safe refusal and unresolved transmission.
	enum class review_submission_publication : std::uint8_t { definitely_not_published,
															  indeterminate,
															  published };

	/// \brief [[BPR-1715]]. What GitHub's refusal of a review says, as
	/// far as it is read: nothing (not refused, or not known), the review
	/// refused, or a comment on a line GitHub cannot place in the diff.
	/// GitHub's answer names no comment, so none is named here.
	/// [[BPR-1853]]. `own_pull_request`: the author approved or requested
	/// changes on their own pull request, which GitHub takes only as Comment.
	/// [[BPR-2457]]. `file_comment`: GitHub refused a file comment as a
	/// thread of the review's pending review (an older GitHub Enterprise
	/// Server); the pending review was discarded and nothing was published.
	enum class review_submission_refusal : std::uint8_t { none,
														  review,
														  unplaceable_line,
														  own_pull_request,
														  file_comment };

	/// \brief Retains complete request correlation even when no receipt is available.
	struct review_submission_result
	{
		review_submission_request                Request;
		review_submission_publication            Publication = review_submission_publication::indeterminate;
		std::optional<review_submission_receipt> Receipt;
		review_mutation_failure                  Failure   = review_mutation_failure::unavailable;
		bool                                     Duplicate = false;
		/// [[BPR-1540]]. Why an indeterminate result is unknown, as the host
		/// established it; none for any other result.
		std::optional<core::review_submission_unknown_diagnosis> Unknown;
		/// [[BPR-1715]]. For a review GitHub refused, what its answer said.
		review_submission_refusal Refusal = review_submission_refusal::none;
		/// [[BPR-2263]]. For a result reached before its request could leave,
		/// the check that refused it and why; none otherwise.
		std::optional<core::review_submission_refusal> Refused;
	};

	struct tour_destination_facts
	{
		core::tour_owner                                Owner;
		core::tour_draft_id                             Draft;
		std::uint64_t                                   Revision = 0;
		core::git_commit_oid                            Head;
		std::vector<core::tour_destination_observation> Observations;
	};
	using tour_destination_observations = std::expected<tour_destination_facts, review_mutation_failure>;
	/// \brief Executes or reconciles one immutable whole-review attempt.
	class review_submission_port
	{
	public:
		review_submission_port()          = default;
		virtual ~review_submission_port() = default;

		review_submission_port(const review_submission_port&)                    = delete;
		auto operator=(const review_submission_port&) -> review_submission_port& = delete;
		review_submission_port(review_submission_port&&)                         = delete;
		auto operator=(review_submission_port&&) -> review_submission_port&      = delete;

		/// Exact operation observations, acquired by the provider on the effect lane.
		/// Unknown is the production default; a caller cannot populate its cache.
		[[nodiscard]] virtual auto tour_destinations(const core::review_tour& aTour, std::stop_token aStop = { }) -> tour_destination_observations
		{
			if (aStop.stop_requested()) {
				return std::unexpected(review_mutation_failure::cancelled);
			}
			return tour_destination_facts{ aTour.Owner, aTour.Id, aTour.Revision, aTour.ObservedHead.value_or(aTour.Head), { } };
		}
		/// Local draft operations share the staged journal; they never perform a request.
		[[nodiscard]] virtual auto save_conversation_reply(const staged_review_plan& aPlan) -> staged_publication_result
		{
			static_cast<void>(aPlan);
			return { };
		}
		[[nodiscard]] virtual auto conversation_replies() -> std::expected<std::vector<staged_review_plan>, review_mutation_failure> { return std::unexpected(review_mutation_failure::unavailable); }
		[[nodiscard]] virtual auto pending_tours(std::stop_token aStop = { }) -> std::expected<std::vector<staged_review_plan>, review_mutation_failure>
		{
			static_cast<void>(aStop);
			return std::unexpected(review_mutation_failure::unavailable);
		}
		[[nodiscard]] virtual auto publish_tour(const staged_review_plan& aPlan, std::stop_token aStop = { }, staged_child_authorizer aAuthorize = { }) -> staged_publication_result
		{
			static_cast<void>(aPlan);
			static_cast<void>(aStop);
			static_cast<void>(aAuthorize);
			return { };
		}
		[[nodiscard]] virtual auto reconcile_tour(const staged_review_plan& aPlan, std::stop_token aStop = { }) -> staged_publication_result
		{
			static_cast<void>(aPlan);
			static_cast<void>(aStop);
			return { };
		}
		/// \brief [[BPR-2680]]. Submits (as a comment review) or deletes the
		/// account's own pending review `aReview`, found in the way of
		/// `aPlan`'s publication. It is read again first: one no longer
		/// pending is `gone`, one that no longer holds what `aReview` says
		/// is `changed` and nothing is sent. `aAuthorize` is asked once,
		/// immediately before the write. Repeating an attempt is safe.
		[[nodiscard]] virtual auto settle_leftover_review(const staged_review_plan& aPlan, const staged_leftover_review& aReview, core::leftover_review_choice aChoice, std::stop_token aStop = { }, std::function<bool()> aAuthorize = { }) -> staged_leftover_result
		{
			static_cast<void>(aPlan);
			static_cast<void>(aStop);
			static_cast<void>(aAuthorize);
			return { .Choice = aChoice, .Review = aReview, .Failure = review_mutation_failure::unavailable };
		}
		/// \brief Discovers bounded original pending requests on the effect lane; includes prepared attempts.
		[[nodiscard]] virtual auto pending(std::stop_token aStop = { }) -> std::expected<std::vector<review_submission_request>, review_mutation_failure> = 0;

		[[nodiscard]] virtual auto submit_and_reconcile(const review_submission_request& aRequest, std::stop_token aStop = { }) -> review_submission_result = 0;
		/// \brief Reads only an already admitted attempt; never authorizes a new POST.
		/// \details A missing local row cannot establish definite nonpublication.

		[[nodiscard]] virtual auto reconcile(const review_submission_request& aRequest, std::stop_token aStop = { }) -> review_submission_result = 0;
		/// \brief [[BPR-1345]]. The request admitted under this key in this
		/// scope, resolved or not, or none when nothing was ever admitted
		/// under it. Read only: it never authorizes a POST.
		/// \details Admission precedes every transmission, so no admitted
		/// request is proof that nothing under this key was sent.
		/// \brief [[BPR-1541]]. Why the unresolved attempt under `aKey` was
		/// last left unknown, as its record keeps it; none when nothing is
		/// kept. Read only.
		[[nodiscard]] virtual auto last_unknown(const std::string& aKey, std::stop_token aStop = { }) -> std::optional<core::review_submission_unknown_diagnosis>
		{
			static_cast<void>(aKey);
			static_cast<void>(aStop);
			return std::nullopt;
		}
		[[nodiscard]] virtual auto admitted(const std::string& aKey, std::stop_token aStop = { })
			-> std::expected<std::optional<review_submission_request>, review_mutation_failure>
		{
			static_cast<void>(aKey);
			static_cast<void>(aStop);
			return std::unexpected(review_mutation_failure::unavailable);
		}
	};
}

#endif
