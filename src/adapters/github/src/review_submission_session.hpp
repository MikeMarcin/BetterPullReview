#ifndef BPR_SRC_ADAPTERS_GITHUB_SRC_REVIEW_SUBMISSION_SESSION_HPP
#define BPR_SRC_ADAPTERS_GITHUB_SRC_REVIEW_SUBMISSION_SESSION_HPP
#include "bpr/application/review_submission_port.hpp"
#include "bpr/application/review_submission_recovery_port.hpp"
#include "github_mutation_contract.hpp"

#include <cstdint>
#include <functional>
namespace bpr::adapters::github::detail {
	/// \brief Executes the production protocol with immutable authority and durable one-POST admission.
	class review_submission_session final
	{
	public:
		/// `aLog`, when given, receives one counts-only event for each
		/// submission or Check status left unknown ([[BPR-1540]]). `aClock`,
		/// when given, answers the UTC time in milliseconds since the Unix
		/// epoch in place of the system clock ([[BPR-1715]]).
		review_submission_session(github_mutation_wire_transport& aTransport, live_review_mutation_configuration aConfiguration, application::review_mutation_transport aLease, std::unique_ptr<application::review_submission_recovery_port> aRecovery,
								  std::shared_ptr<application::diagnostic_log_port> aLog = { }, std::function<std::int64_t()> aClock = { });
		[[nodiscard]] auto pending(std::stop_token aStop = { }) -> std::expected<std::vector<application::review_submission_request>, application::review_mutation_failure>;
		[[nodiscard]] auto submit_and_reconcile(const application::review_submission_request& aRequest, std::stop_token aStop = { }) -> application::review_submission_result;
		[[nodiscard]] auto reconcile(const application::review_submission_request& aRequest, std::stop_token aStop = { }) -> application::review_submission_result;
		/// \brief [[BPR-1345]]. The request admitted under `aKey` in this
		/// scope, or none. Reads the journal only.
		[[nodiscard]] auto admitted(const std::string& aKey, std::stop_token aStop = { }) -> std::expected<std::optional<application::review_submission_request>, application::review_mutation_failure>;
		/// \brief [[BPR-1541]]. Why the unresolved attempt under `aKey` was last
		/// left unknown, as its record in this scope keeps it. Reads the
		/// journal only.
		[[nodiscard]] auto last_unknown(const std::string& aKey, std::stop_token aStop = { }) -> std::optional<core::review_submission_unknown_diagnosis>;

		[[nodiscard]] auto save_conversation_reply(const application::staged_review_plan& aPlan) -> application::staged_publication_result;
		[[nodiscard]] auto conversation_replies() -> std::expected<std::vector<application::staged_review_plan>, application::review_mutation_failure>;
		[[nodiscard]] auto pending_tours(std::stop_token aStop = { }) -> std::expected<std::vector<application::staged_review_plan>, application::review_mutation_failure>;
		[[nodiscard]] auto publish_tour(const application::staged_review_plan& aPlan, std::stop_token aStop = { }, application::staged_child_authorizer aAuthorize = { }) -> application::staged_publication_result;
		[[nodiscard]] auto reconcile_tour(const application::staged_review_plan& aPlan, std::stop_token aStop = { }) -> application::staged_publication_result;
		/// \brief [[BPR-2680]]. Submits as a comment review, or deletes, the
		/// account's own pending review `aReview` that `publish_tour` found
		/// in the way of `aPlan`. It reads the review again first: one no
		/// longer pending is `gone`; one that is not what `aReview` says (a
		/// comment added since, another review in its place) is `changed`,
		/// and nothing is sent. `aAuthorize` is asked once, immediately
		/// before the write. An answer that is not a clean success is settled
		/// by reading the review list again. The review's own state on GitHub
		/// is the record: no journal row is kept, and repeating is safe.
		[[nodiscard]] auto settle_leftover_review(const application::staged_review_plan& aPlan, const application::staged_leftover_review& aReview, core::leftover_review_choice aChoice, std::stop_token aStop = { }, std::function<bool()> aAuthorize = { }) -> application::staged_leftover_result;

	private:
		struct staged_read_failure
		{
			application::review_mutation_failure                Failure;
			std::optional<std::uint16_t>                        HttpStatus = std::nullopt;
			std::optional<application::staged_review_operation> Operation  = std::nullopt;
		};
		using staged_check = std::expected<bool, staged_read_failure>;
		[[nodiscard]] auto staged_failure(application::review_mutation_failure, std::optional<std::uint16_t> = { }, std::optional<application::staged_review_operation> = { }) -> staged_read_failure;
		[[nodiscard]] auto staged_failure(const github_mutation_wire_completion&, std::optional<application::staged_review_operation> = { }) -> staged_read_failure;
		[[nodiscard]] auto execute(const application::review_submission_request& aRequest, std::stop_token aStop, bool aAllowNew) -> application::review_submission_result;
		[[nodiscard]] auto run(const application::review_submission_request& aRequest, std::stop_token aStop, bool aAllowNew) -> application::review_submission_result;
		/// \brief [[BPR-1540]]. Keeps the first reason this run could not go
		/// on, with its counts; later ones are consequences.
		void note(core::review_submission_unknown_reason aReason, std::uint8_t aHttpClass = 0U);
		/// \brief [[BPR-1540]]. Notes why a read's answer could not be used.
		void note_completion(const github_mutation_wire_completion& aCompletion);
		/// \brief [[BPR-1540]]. Fills, keeps with the attempt and logs why an
		/// indeterminate result is unknown; [[BPR-1722]] logs any other
		/// result's ending.
		void               explain(application::review_submission_result& aResult);
		[[nodiscard]] auto perform(review_mutation_wire_request aWire, std::stop_token aStop, github_mutation_transmission_witness aWitness = { }) -> github_mutation_wire_completion;
		/// \brief Viewer, then target and head. [[BPR-1560]]: with `aLeftLine`,
		/// last the merge base GitHub numbers a LEFT line in, which must still
		/// be the one the review was written against.
		[[nodiscard]] auto observe_exact(std::stop_token aStop, bool aHistorical = false, bool aLeftLine = false, std::optional<staged_read_failure>* aReadFailure = nullptr) -> std::expected<void, application::review_mutation_failure>;
		[[nodiscard]] auto observe_reviews(const application::review_submission_request& aRequest, std::stop_token aStop) -> review_mutation_parse_result<review_submission_reconciliation>;
		[[nodiscard]] auto finish_known(const application::review_submission_recovery_record& aRecord, std::stop_token aStop, bool aDuplicate) -> application::review_submission_result;
		/// \brief The one new exact review GitHub lists for the record, or,
		/// when none can be it and `aPost` lets the core settle it
		/// ([[BPR-1715]]), the attempt withdrawn as definitely not
		/// published; otherwise unknown.
		[[nodiscard]] auto resolve_observed(const application::review_submission_recovery_record& aRecord, const review_submission_reconciliation& aObserved, bool aDuplicate, std::stop_token aStop,
											const std::optional<core::review_submission_post_record>& aPost) -> application::review_submission_result;
		/// \brief [[BPR-2457]]. A review carrying a file comment, admitted and
		/// checked: its pending review created with `aCreate`, each file
		/// comment added as a file thread, then submitted. An attempt that
		/// cannot finish discards its pending review; only the submit
		/// publishes, and its answer is kept from before it may leave.
		[[nodiscard]] auto run_pending(const application::review_submission_recovery_record& aExpected, review_mutation_wire_request aCreate, std::stop_token aStop) -> application::review_submission_result;
		/// \brief [[BPR-2457]]. Settles an unresolved pending-review attempt
		/// from GitHub's list as `core::settle_pending_review` decides:
		/// published, its pending review discarded and the attempt withdrawn,
		/// withdrawn, or unknown. Never submits. `aListed`: a new exact review
		/// of mine is listed that could not be confirmed as this attempt's.
		[[nodiscard]] auto resolve_pending(const application::review_submission_recovery_record& aRecord, const review_submission_reconciliation& aObserved, bool aListed, std::stop_token aStop,
										   const std::optional<core::review_submission_post_record>& aPost) -> application::review_submission_result;
		/// \brief [[BPR-2457]]. Deletes the attempt's pending review `aReview`
		/// (`aNode`); true once GitHub answered it deleted.
		[[nodiscard]] auto discard_pending(const application::review_submission_request& aRequest, std::uint64_t aReview, const std::string& aNode, std::stop_token aStop) -> bool;
		/// \brief [[BPR-2457]]. The attempt withdrawn as definitely not
		/// published, with the refusal its answers named.
		[[nodiscard]] auto settle_unpublished(const application::review_submission_recovery_record& aRecord, const std::optional<core::review_submission_post_record>& aPost) -> application::review_submission_result;
		/// \brief [[BPR-1715]]. Whether a new review GitHub lists could
		/// be the record's: one that cannot be told apart from it, or an exact
		/// one that holds as many comments as the record carries (any exact
		/// one when it carries none). True when the comments cannot be read.
		[[nodiscard]] auto could_be_listed(const application::review_submission_recovery_record& aRecord, const review_submission_reconciliation& aObserved, std::stop_token aStop) -> bool;
		/// \brief [[BPR-1715]]. Now, in UTC milliseconds since the Unix epoch.
		[[nodiscard]] auto now() const -> std::int64_t;
		/// \brief [[BPR-1345]]. Whether the review GitHub lists as new holds
		/// exactly the line comments the request carried.
		[[nodiscard]] auto carries_exactly(const application::review_submission_request& aRequest, application::review_database_id aReview, std::stop_token aStop) -> bool;
		/// \brief [[BPR-1540]]. Why the run under way may be unknown, and
		/// what GitHub answered its POST.
		std::optional<core::review_submission_unknown_diagnosis> Why;
		core::review_submission_post_answer                      PostAnswer      = core::review_submission_post_answer::not_sent;
		std::uint8_t                                             PostStatusClass = 0U;
		std::uint16_t                                            Pages           = 0U;
		std::uint16_t                                            Candidates      = 0U;
		/// [[BPR-1715]]. Whether this run's refused POST said a comment's
		/// line cannot be placed in the diff.
		bool UnplaceableLine = false;
		/// [[BPR-1853]]. Whether it said the author may not approve or
		/// request changes on their own pull request.
		bool OwnPullRequest = false;
		/// [[BPR-2457]]. Whether GitHub refused a file comment as a thread of
		/// this run's pending review.
		bool FileThreadRefused = false;
		/// [[BPR-1722]]. Whether this run is a Submit (not a Check
		/// status or restart), the status GitHub answered its POST, and the
		/// kept answer that settled the attempt, if one did.
		bool                                               Submitting = false;
		std::uint16_t                                      PostStatus = 0U;
		bool                                               Settled    = false;
		std::optional<core::review_submission_post_record> SettledPost;
		/// \brief [[BPR-1722]]. Logs how a run whose outcome is known ended.
		void log_ending(const application::review_submission_result& aResult);
		/// \brief [[BPR-1367]]. Every page of the pull request's review comment
		/// collection, at most `maximum_review_comment_collection_pages`.
		[[nodiscard]] auto observe_comment_collection(std::stop_token aStop, std::optional<staged_read_failure>* aReadFailure = nullptr) -> review_mutation_parse_result<std::vector<review_comment_collection_entry>>;
		/// \brief `aAnyCommit`: see `parse_staged_review_response`.
		[[nodiscard]] auto observe_staged(application::staged_review_request aRequest, std::stop_token aStop, bool aAnyCommit = false) -> std::expected<application::staged_review_observation, staged_read_failure>;
		/// \brief [[BPR-2680]]. The account's own pending review among
		/// `aReviews`, as GitHub lists it and as the core is told of it: how
		/// many comments it holds and its first ones, when its comment list
		/// can be read. None when the account has none pending.
		struct leftover_reading
		{
			application::staged_review_entity   Entity;
			application::staged_leftover_review Review;
		};
		[[nodiscard]] auto read_leftover(const application::review_submission_live_binding& aBinding, const std::vector<application::staged_review_entity>& aReviews, std::stop_token aStop) -> std::optional<leftover_reading>;
		/// \brief [[BPR-1367]]. A tour review's comments as GitHub lists them,
		/// and whether that list reports their lines.
		struct staged_comments
		{
			std::vector<application::staged_review_comment> Comments;
			/// A submitted review's comments come from the pull request's
			/// collection, with lines and sides. GitHub lists a pending
			/// review's comments only in the review's own list, which has none:
			/// those have no source.
			bool Lines = false;
		};
		/// \brief [[BPR-1367]]. The comments of `aReview`, chosen by its state.
		/// A submitted review's are read from `aCollection` when given, which
		/// is read once and kept there.
		[[nodiscard]] auto observe_staged_comments(const application::staged_publication_record& aRecord, const application::staged_review_entity& aReview, std::stop_token aStop, std::optional<std::vector<review_comment_collection_entry>>* aCollection = nullptr, bool aWhereWritten = false) -> std::expected<staged_comments, staged_read_failure>;
		[[nodiscard]] auto reconcile_staged(application::staged_publication_record& aRecord, std::stop_token aStop) -> std::expected<application::staged_publication_state, staged_read_failure>;
		[[nodiscard]] auto verify_tour_update(const application::staged_publication_record&, std::stop_token) -> staged_check;
		/// \brief `aLeftLine` also asks GitHub's merge base, before a write of
		/// a plan with a LEFT stop ([[BPR-1560]]).
		[[nodiscard]] auto verify_staged(const application::staged_publication_record& aRecord, std::stop_token aStop, bool aLeftLine = false) -> staged_check;
		/// \brief [[BPR-1572]]. `verify_staged`'s reads of the review, its
		/// comments and the description, which precede the pull request's.
		[[nodiscard]] auto verify_staged_reads(const application::staged_publication_record& aRecord, std::stop_token aStop) -> staged_check;
		[[nodiscard]] auto execute_tour(const application::staged_review_plan& aPlan, std::stop_token aStop, bool aWrite, application::staged_child_authorizer aAuthorize = { }) -> application::staged_publication_result;

		github_mutation_wire_transport*                               Transport;
		const live_review_mutation_configuration                      Configuration;
		application::review_mutation_transport                        Lease;
		std::unique_ptr<application::review_submission_recovery_port> Recovery;
		std::shared_ptr<application::diagnostic_log_port>             Log;
		std::function<std::int64_t()>                                 Clock;
		std::mutex                                                    Mutex;
		const application::staged_review_plan*                        ActiveTourTrace = nullptr;
	};
}
#endif
