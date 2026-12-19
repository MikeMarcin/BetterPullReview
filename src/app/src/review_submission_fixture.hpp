#ifndef BPR_SRC_APP_SRC_REVIEW_SUBMISSION_FIXTURE_HPP
#define BPR_SRC_APP_SRC_REVIEW_SUBMISSION_FIXTURE_HPP
#if !defined(BPR_BUILD_TESTING)
	#error "Whole-review fixtures are test-build only"
#endif
#include "bpr/application/review_submission_application_host.hpp"
#include "bpr/application/review_submission_recovery_port.hpp"
#include <condition_variable>
#include <filesystem>
#include <map>
#include <mutex>

namespace bpr::app::detail {
	/// \brief Independent synthetic server state, reusable across reconstructed applications.
	struct review_submission_fixture_state
	{
		std::mutex Mutex;
		/// Strict synthetic operation admission; no real token or native tool is used.
		bool                                                CliStrictCourse = false;
		std::optional<application::review_mutation_failure> CliAcquisitionFailure;
		std::size_t                                         CliAcquisitions = 0U;
		std::function<void(std::size_t, std::string_view)>  Boundary;
		bool                                                DraftPullRequest = false;
		std::map<std::uint64_t, std::uint64_t>              ReplyParents;
		std::condition_variable_any                         StagedWait;
		std::optional<application::staged_review_entity>    StagedReview;
		std::vector<application::staged_review_entity>      PreviousReviews;
		std::vector<application::staged_review_comment>     PreviousComments;
		std::vector<std::string>                            StagedWritePaths;
		/// [[BPR-2676]]. What a push did to a published comment, as GitHub
		/// answers it in the pull request's collection (BPR-1538): moved to
		/// the new head and shifted by this many lines, or left outdated,
		/// with `line` and `start_line` null and `commit_id` the head it was
		/// written at. Where it was written stays on `original_*` either way.
		struct pushed_comment
		{
			bool         Outdated = false;
			std::int32_t Shift    = 0;
		};
		std::map<std::uint64_t, pushed_comment>         PushedComments;
		std::vector<application::staged_review_comment> StagedComments, CompatibilityComments;
		std::optional<std::string>                      StagedDescription;
		/// Synthetic read-only check collections for composed Overview courses.
		std::optional<std::string> CheckRuns, CommitStatuses;
		std::optional<std::string> MergeAssessment, ReviewRequests, BranchRules, BranchProtection, ReviewHistory, ConversationComments;
		std::optional<std::string> AttendedCommentReview;
		/// [[BPR-2171]]. A thread's first comment, by the thread's place in
		/// the served list, posted in this review.
		std::map<long long, std::string>                    AttendedThreadReviews;
		std::vector<application::staged_review_comment>     FileComments;
		std::size_t                                         StagedWrites = 0, StagedCreates = 0, StagedSubmits = 0;
		std::optional<application::review_mutation_failure> TourFactoryFailure;
		/// [[BPR-2263]]. The next this many review submission providers are
		/// refused, as a stale connection lease refuses them.
		std::size_t SubmissionFactoryFailures = 0U;
		int         StagedBaselineStatus      = 0;
		std::size_t StagedBaselineReads = 0U, StagedFaultAtRead = 0U;
		bool        StagedMalformedBaseline = false, StagedLargeBaseline = false;
		bool        StagedFileQualified = false, StagedQualified = true, StagedConflict = false, StagedRejectDescription = false, StagedBlockNext = false, StagedBlocked = false;
		/// [[BPR-2680]]. The review `StagedConflict` lists as the account's
		/// own, left pending before the tour (review 99): its summary and
		/// its comments, oldest first. GitHub takes its submit as a comment
		/// review and its deletion (MikeMarcin/BPR-Test#271); once submitted
		/// it is listed as any review is. `RefuseLeftover` answers the next
		/// of either with 422 and changes nothing. Neither counts among the
		/// tour's own `StagedWrites`.
		std::string              LeftoverSummary;
		std::vector<std::string> LeftoverComments  = { "nit: this name hides what it counts", "Why is the limit 8 here?" };
		bool                     LeftoverSubmitted = false, RefuseLeftover = false;
		std::size_t              LeftoverSubmits = 0U, LeftoverDiscards = 0U;
		/// [[BPR-2628]]. Hold the next account read of a tour's identity
		/// check, as `StagedBlockNext` holds a write, until `StagedBlocked`
		/// is cleared; and how many holds have begun, write or read.
		bool                                                StagedHoldIdentity = false;
		std::size_t                                         StagedHolds        = 0U;
		std::vector<application::review_submission_request> Reviews;
		bool                                                LoseNextResponse = false;
		bool                                                RefuseBeforeSend = false;
		/// [[BPR-2263]]. Refuse the next review before sending because the
		/// pull request's head moved, as the session refuses it.
		bool        StaleHeadBeforeSend = false;
		bool        StaleNextResult     = false;
		std::size_t Submissions         = 0U;
		std::size_t Reconciliations     = 0U;
		/// [[BPR-1345]]. A review that carries line comments goes through the
		/// production session to this server: each POST's exact body, a 422
		/// for the next one, or the next one created with its answer lost.
		std::vector<std::string> ReviewPosts;
		bool                     RefuseNextReview = false;
		bool                     LoseNextReview   = false;
		/// [[BPR-1715]]. Refuse the next review with 422 as the GitHub
		/// CLI reports it, an answer with that status rather than an error.
		bool RefuseNextReviewAsAnswer = false;
		/// [[BPR-1853]]. Refuse the next review as GitHub refuses its
		/// author's own approval, with its words.
		bool RefuseNextReviewAsOwn = false;
		/// [[BPR-1715]]. Create nothing for the next review and give no
		/// answer: a refusal whose answer was lost, as an application before
		/// answers were kept was left with after the CLI's 422.
		bool DropNextReview = false;
		/// The review list cannot be read: set when the next review's answer
		/// is lost, so its outcome is unknown until the reads come back.
		bool HideReviewReads = false;
		/// [[BPR-1541]]. While reads are hidden, answer the review list with
		/// this status instead of a failure to connect; 0 for that failure.
		int ReviewReadStatus = 0;
		/// [[BPR-1541]]. Hold every read of the review list until released,
		/// so a restarted window shows what its record kept before Check
		/// status answers. Released by clearing it and notifying `ReadGate`.
		bool                    StallReviewReads = false;
		std::condition_variable ReadGate;
		/// [[BPR-1736]]. How this server answers a native single comment the
		/// core placed outside GitHub's diff: refused in GitHub.com's measured
		/// shape (422, `pull_request_review_thread.line`, "could not be
		/// resolved"), as every GitHub host answers today; refused in a shape
		/// no classifier records, as GitHub Enterprise Server's may be; or
		/// created, which no host has done yet and only a fixture shows.
		enum class off_hunk_answer : std::uint8_t {
			refuse_github_com,
			refuse_unrecorded,
			accept,
		};
		off_hunk_answer OffHunkNative = off_hunk_answer::refuse_github_com;
		/// [[BPR-2457]]. A review carrying a file comment, as GitHub.com takes
		/// it: a pending review created with its line comments (one per
		/// reviewer), each file comment added by GraphQL
		/// `addPullRequestReviewThread(subjectType: FILE)`, then submitted
		/// with its verdict, or deleted. The pending review and its comments
		/// until then; each request's body; and which comments are on a file.
		std::optional<application::staged_review_entity> SubmissionPending;
		std::vector<application::staged_review_comment>  SubmissionPendingComments;
		std::size_t                                      SubmissionPendingLines = 0U;
		std::vector<std::uint64_t>                       FileSubjectCommentIds;
		std::vector<std::string>                         PendingReviewPosts;
		std::vector<std::string>                         FileThreadPosts;
		std::size_t                                      PendingSubmits  = 0U;
		std::size_t                                      PendingDiscards = 0U;
		/// Refuse every file thread as a server whose schema has no
		/// `subjectType` input answers: GraphQL errors and no thread.
		bool RefuseFileThreads = false;
		/// Submit the next pending review and lose its answer.
		bool LoseNextPendingSubmit = false;
		/// Native POSTs at such a line, answered or not.
		std::size_t OffHunkNativePosts = 0U;
	};
	/// \brief The tour's synthetic server behind the production session.
	/// [[BPR-2628]]. A window lease given is the one the session holds, as
	/// the shipped provider holds it; with none it holds a lease of its own.
	[[nodiscard]] auto make_staged_review_fixture_provider(std::shared_ptr<review_submission_fixture_state>, std::unique_ptr<application::review_submission_recovery_port>, application::review_submission_live_binding, std::string, std::shared_ptr<application::diagnostic_log_port> = { }, application::review_mutation_transport = { }) -> std::unique_ptr<application::review_submission_port>;
	[[nodiscard]] auto make_review_submission_fixture_provider(
		std::shared_ptr<review_submission_fixture_state>              aState,
		std::unique_ptr<application::review_submission_recovery_port> aStore,
		application::review_submission_live_binding                   aBinding) -> std::unique_ptr<application::review_submission_port>;
}
#endif
