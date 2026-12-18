#ifndef BPR_SRC_APP_SRC_REVIEW_SUBMISSION_WORKFLOW_HPP
#define BPR_SRC_APP_SRC_REVIEW_SUBMISSION_WORKFLOW_HPP

#include "bpr/app/worker_executor.hpp"
#include "bpr/application/github_epoch_handoff.hpp"
#include "bpr/application/review_preflight_observation.hpp"
#include "bpr/application/review_submission_application_host.hpp"
#include "bpr/application/workbench_runtime_ports.hpp"
#include "bpr/qt/review_submission_editor.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/workbench_window.hpp"

#include "bpr/core/operation_diagnosis.hpp"

#include <chrono>
#include <tuple>

namespace bpr::app {
	/// Composes the PR-scoped core draft, asynchronous host and normal editor.
	/// All methods run on the decision lane; retain this object until quiescent.
	class review_submission_workflow final : public application::review_submission_projection_port
	{
	public:
		using grant_factory         = std::function<application::review_submission_execution_grant(core::application_session_id, core::request_generation, const application::review_submission_request&)>;
		using publication_admission = std::function<std::expected<void, application::review_mutation_failure>(const application::review_submission_live_binding&)>;
		/// [[RFC-BPR-0105]]. Makes the effect lane one review host runs on, so
		/// no other pull request's work, and no other publication, waits in
		/// front of a submission. Without one, every host shares the given
		/// executor.
		using lane_factory = std::function<std::unique_ptr<worker_executor>()>;
		review_submission_workflow(application::effect_executor&, application::decision_executor&, qt::review_submission_editor&, grant_factory, publication_admission = { }, lane_factory = { }, std::shared_ptr<application::diagnostic_log_port> = { });
		void               adopt(application::review_submission_live_binding, application::workbench_pull_request_authority, application::review_submission_provider_factory, application::insights_review_capture = { });
		void               invalidate(QString aReason = { });
		void               invalidate(const application::pull_request_authority_invalidation&);
		void               dispatch(qt::review_submission_editor_intent);
		void               shutdown();
		[[nodiscard]] auto is_quiescent() const -> bool;
		void               publish(const application::review_submission_host_terminal&) override;
		void               started(const application::review_submission_host_context&) override;
		/// [[RFC-BPR-0105]]. How long a pressed submission may wait to start
		/// sending; the core's bound unless a course shortens it.
		void set_wait_bound(std::chrono::milliseconds aBound) { WaitBound = aBound; }
#if defined(BPR_BUILD_TESTING)
		/// [[RFC-BPR-0105]]. Test access only: the current host's own lane.
		[[nodiscard]] auto current_lane() noexcept -> application::effect_executor* { return Lane.get(); }
#endif

		/// [[BPR-1085]]. The published feedback of the accepted snapshot. It is
		/// context only: it never changes the draft, its disposition or its
		/// attempt, and never submits.
		void observe_preflight(application::review_preflight_observation);
		/// [[BPR-1853]]. The pull request's author as the accepted read gave
		/// it; empty when the read named none. The core compares it with the
		/// draft's acting login: its author may only Comment.
		void observe_author(std::string aAuthor);
		/// [[BPR-1085]]. My unsent comment drafts and where each is. Selected
		/// drafts bind a prepared decision.
		void observe_selection(std::vector<core::review_preflight_draft>, std::map<std::string, qt::review_submission_preflight_reference>);

		/// [[BPR-1345]]. Holds the carried drafts for one submission, durably,
		/// before anything is sent: each pending draft moves to publishing
		/// with the request's idempotency key. Answers true only when every
		/// one is held at the exact revision the request carries.
		using comment_lock = std::function<void(const application::review_submission_request&, std::function<void(bool)>)>;
		/// [[BPR-1345]]. What GitHub's answer means for the drafts a
		/// submission under this key holds: published completes them,
		/// definitely not published releases them to pending again. The
		/// request is absent when nothing was ever admitted under the key.
		using review_answer = std::function<void(const std::string&, application::review_submission_publication, const std::optional<application::review_submission_request>&)>;
		/// [[BPR-1345]] v002. Discard review: deletes the pending drafts the
		/// review carries. [[BPR-1715]]: only those, each at the revision
		/// carried and pending at the review's head.
		using review_discard = std::function<void(const std::vector<core::review_submission_comment>&, const core::git_commit_oid&)>;
		void set_review_comment_hooks(comment_lock, review_answer, review_discard);
		/// [[BPR-1345]]. The pending drafts this review carries, as the draft
		/// owner holds them now, for the review's account and head.
		/// \details The owner, 2026-11-11. `aRead` is false until the draft
		/// owner has read this pull request's saved drafts: the comments are
		/// then unknown, never none, and the review submits nothing.
		void observe_review_comments(std::vector<core::review_submission_comment> aComments, bool aRead);
		/// [[BPR-1345]]. The keys of submissions that hold drafts. Each one
		/// this workflow is not already settling is looked up, and its answer
		/// settles its drafts.
		void resolve_held(std::vector<std::string> aKeys);
		/// \brief [[BPR-1735]]. The carried drafts the core placed outside
		/// GitHub's diff: GitHub refuses a review carrying one, so Submit is
		/// refused while any is carried.
		void hold_comments(std::vector<core::review_draft_id> aDrafts);
		/// [[BPR-1475]]. A review GitHub confirmed published, on its answer or
		/// on Check status. Called whether or not it carried comments, so the
		/// window can read the pull request again (owner, 2026-10-13).
		using publication_observer = std::function<void()>;
		void set_publication_observer(publication_observer);
		/// \brief [[BPR-1736]]. A review GitHub refused, settled as not
		/// published, whose refusal names a line GitHub can't place: the
		/// composition demotes a learned fact that let it carry a comment
		/// outside the diff, and the page then holds that comment.
		using unplaceable_refusal_observer = std::function<void(const application::review_submission_request&)>;
		void set_unplaceable_refusal_observer(unplaceable_refusal_observer);
		/// \brief [[BPR-2457]]. GitHub's answer to a review that carried a
		/// file comment as a thread of its pending review: published (true),
		/// or refused for that file comment (false). The composition learns
		/// from it whether this server takes a file comment in a review.
		using file_comment_answer_observer = std::function<void(const application::review_submission_request&, bool)>;
		void set_file_comment_answer_observer(file_comment_answer_observer);
		/// \brief [[BPR-1816]]. The profile's finish choices as accepted
		/// now, asked when GitHub answers a submission. Without one, every
		/// verdict uses the defaults.
		using finish_settings = std::function<core::review_finish_settings()>;
		void set_finish_settings(finish_settings);
		/// \brief [[BPR-2263]]. A provider factory for `aBinding` over the
		/// window's connection as it is now, or none when there is no live
		/// one. Asked once when a submission is refused for a connection
		/// cause the application owns.
		using connection_renewal = std::function<std::optional<application::review_submission_provider_factory>(const application::review_submission_live_binding&)>;
		void set_connection_renewal(connection_renewal);
		/// \brief [[BPR-2263]]. Reads the pull request again: the commit under
		/// a refused review moved, and the reviewer confirms on what is read.
		using reread_request = std::function<void()>;
		void set_reread_request(reread_request);

	private:
		/// The inputs a projected preflight was read from: the selection and
		/// observation generation, the binding, and the review's carried
		/// comments ([[BPR-1605]]).
		using preflight_key = std::tuple<std::uint64_t, application::review_submission_live_binding, std::vector<core::review_submission_comment>>;
		struct selection
		{
			application::review_submission_live_binding     Binding;
			application::workbench_pull_request_authority   Authority;
			application::review_submission_provider_factory Factory;
			application::insights_review_capture            Insights;
		};
		/// [[RFC-BPR-0105]]. A host no longer current, with its lane and the
		/// review it was for; destroyed once both are at rest.
		struct retired_host
		{
			std::unique_ptr<application::review_submission_application_host> Host;
			std::unique_ptr<worker_executor>                                 Lane;
			application::review_submission_live_binding                      Binding;
		};
		/// [[RFC-BPR-0105]]. The submission the reviewer pressed, from the
		/// press until it is sent or ends: what it waits for and since when.
		struct attempt
		{
			std::string                           Key;
			std::chrono::steady_clock::time_point Pressed;
			std::chrono::steady_clock::time_point WaitStarted;
			core::review_submission_note          Waiting = core::review_submission_note::review_lane;
			bool                                  Sending = false;
			bool                                  Expired = false;
			/// [[BPR-2263]]. Its connection was already repaired once.
			bool          Repaired = false;
			std::uint64_t Token    = 0U;
			/// The accepted send, kept when its host is retired so the bound
			/// can still end it there.
			std::optional<application::review_submission_host_context> Sent;
		};
		void retire();
		void start_selection();
		void begin_attempt(const application::review_submission_request& aRequest, core::review_submission_note aWaiting);
		void wait_for(core::review_submission_note aWaiting);
		void expire(std::uint64_t aToken);
		/// [[BPR-2263]]. `aRefusal` and `aFailure`, when given, say what
		/// refused a submission that ended unpublished.
		void end_attempt(core::review_submission_note aEnding, std::optional<core::review_submission_refusal> aRefusal = std::nullopt, std::optional<core::operation_failure> aFailure = std::nullopt);
		void note(core::operation_action aAction, core::review_submission_note aNote, std::chrono::steady_clock::time_point aSince, std::uint32_t aCount = 0U, core::operation_failure aFailure = core::operation_failure::none,
				  std::optional<core::review_submission_refusal> aRefusal = std::nullopt) const;
		/// [[BPR-2263]]. Repairs a refusal the application owns and sends the
		/// same request again, once; true when it was sent again. A moved
		/// commit asks for a reread instead and is never sent.
		[[nodiscard]] auto repair(const application::review_submission_result& aResult) -> bool;
		void               settle(const application::review_submission_result& aResult, std::optional<core::review_submission_draft>& aConfirmed, core::review_finish_transition& aTransition);
		void               new_draft();
		/// [[BPR-1345]] v003. After a confirmed or discarded review: the next
		/// unfinished one if any, else a new draft. Nothing waits for New review.
		void               next_review();
		void               restore(application::review_submission_request);
		void               reconcile();
		void               present();
		void               complete(core::review_submission_command_kind);
		[[nodiscard]] auto decided_controls() const -> core::review_submission_controls;
		void               project_preflight();
		void               apply_review_comments();
		void               send(application::review_submission_request aRequest);
		void               answer(const application::review_submission_request& aRequest, application::review_submission_publication aPublication);
		void               next_lookup();
		/// [[BPR-1816]]. The core's transition for GitHub's answer to `aRequest`.
		[[nodiscard]] auto                                               finish(const application::review_submission_request& aRequest, core::review_finish_answer aAnswer) const -> core::review_finish_transition;
		application::effect_executor&                                    Effects;
		application::decision_executor&                                  Decisions;
		qt::review_submission_editor&                                    Editor;
		grant_factory                                                    IssueGrant;
		publication_admission                                            AdmitPublication;
		lane_factory                                                     MakeLane;
		std::shared_ptr<application::diagnostic_log_port>                Log;
		std::unique_ptr<application::review_submission_application_host> Host;
		std::unique_ptr<worker_executor>                                 Lane;
		std::vector<retired_host>                                        Retired;
		std::optional<attempt>                                           Attempt;
		std::uint64_t                                                    NextAttempt = 1U;
		std::chrono::milliseconds                                        WaitBound   = core::review_submission_wait_bound;
		/// [[RFC-BPR-0105]]. Lets a bound's timer outlive this workflow safely.
		std::shared_ptr<int> Alive = std::make_shared<int>(0);
		/// [[RFC-BPR-0105]]. The last submission ended not published; Retry
		/// is offered until another one starts or the draft is replaced.
		bool                                                             RetryOffered = false;
		std::optional<selection>                                         Current;
		std::optional<selection>                                         Next;
		std::optional<core::review_submission_draft>                     Draft;
		std::optional<application::review_submission_live_binding>       DraftBinding;
		std::optional<application::review_submission_request>            Pending;
		std::optional<application::review_submission_host_context>       Context;
		std::vector<application::review_submission_request>              Unresolved;
		std::optional<application::review_preflight_observation>         Observation;
		std::vector<core::review_preflight_draft>                        Selection;
		std::map<std::string, qt::review_submission_preflight_reference> SelectionReferences;
		std::optional<core::review_preflight>                            Preflight;
		std::map<std::string, qt::review_submission_preflight_reference> PreflightReferences;
		std::uint64_t                                                    PreflightInputs = 0U;
		std::optional<preflight_key>                                     PreflightProjected;
		core::request_generation                                         Generation;
		std::uint64_t                                                    NextDraft = 1U;
		QString                                                          Status;
		/// [[BPR-1853]]. The pull request's author, or empty when unknown.
		std::string Author;
		bool        Ready   = false;
		bool        Closing = false;
		/// [[BPR-1345]]. Start a review.
		comment_lock                                 LockComments;
		review_answer                                Answer;
		review_discard                               DiscardReview;
		std::vector<core::review_submission_comment> Comments;
		bool                                         CommentsRead    = false;
		core::review_submission_rejection            CommentsRefusal = core::review_submission_rejection::none;
		/// [[RFC-BPR-0105]]. The key of the submission whose drafts are being
		/// held; an answer for any other key changes nothing here.
		std::optional<std::string>                            Locking;
		std::vector<std::string>                              Lookups;
		std::vector<core::review_draft_id>                    UnplaceableDrafts;
		std::vector<std::string>                              LookedUp;
		std::optional<std::string>                            LookupKey;
		std::optional<application::review_submission_request> Recovering;
		publication_observer                                  PublicationObserved;
		unplaceable_refusal_observer                          UnplaceableRefusalObserved;
		file_comment_answer_observer                          FileCommentAnswerObserved;
		/// [[BPR-1816]]. The finish choices, and the key of the submission
		/// this window's Submit sent and whose first answer is still awaited.
		/// Any other answer (Check status, a review found on opening) is a
		/// recovery.
		finish_settings    FinishSettings;
		connection_renewal Renew;
		reread_request     Reread;
		/// [[BPR-2263]]. A refused review's pull request is being read again.
		bool                       Rereading = false;
		std::optional<std::string> SubmittedKey;
		/// [[BPR-1541]]. Why the shown submission is still unknown, from its
		/// last Check status or, after a restart, its record; and what each
		/// discovered attempt's record kept.
		std::optional<core::review_submission_unknown_diagnosis>         Unknown;
		std::map<std::string, core::review_submission_unknown_diagnosis> KeptUnknown;
	};
	/// Tour composition reuses the summary host, exact grants and journal session.
	class review_tour_publication_workflow final : public application::review_submission_projection_port
	{
	public:
		using grant_factory = std::function<application::review_submission_execution_grant(core::application_session_id, core::request_generation, const application::staged_review_plan&)>;
		using receipt_sink  = std::function<void(const application::staged_publication_record&)>;
		review_tour_publication_workflow(application::effect_executor&, application::decision_executor&, qt::review_tour_editor&, grant_factory, review_submission_workflow::publication_admission = { }, receipt_sink = { }, std::shared_ptr<application::diagnostic_log_port> = { });
		void               adopt(application::review_submission_live_binding, application::workbench_pull_request_authority, application::review_submission_provider_factory, std::string aDescription, bool aQualified = false, application::insights_review_capture = { });
		void               observe(const application::tour_presentation&);
		void               observe_anchors(core::git_commit_oid, std::vector<core::tour_anchor_file>);
		[[nodiscard]] auto file_comment_edit(const core::review_tour&, core::tour_stop_id) const -> std::optional<core::tour_command>;
		void               dispatch(qt::tour_editor_action);
		void               invalidate();
		void               shutdown();
		[[nodiscard]] auto is_quiescent() const -> bool;
		[[nodiscard]] auto presentation() const -> application::tour_publication_presentation;
		[[nodiscard]] auto operation_support() const noexcept -> core::tour_operation_support { return Qualified ? core::tour_operation_support::supported : core::tour_operation_support::unknown; }
		/// [[BPR-2676]]. Where the pending review that kept the last
		/// publication from starting is, for the banner's way to it; empty
		/// when none did.
		[[nodiscard]] auto pending_review() const -> std::string { return Leftover ? Leftover->WebUrl : std::string{ }; }
		void               publish(const application::review_submission_host_terminal&) override;
		void               progressed(const application::review_submission_host_context&, const application::staged_publication_record&) override;
		/// \brief [[BPR-1992]]. The form the current plan chose is compatibility comments.
		[[nodiscard]] auto compatibility_chosen() const noexcept -> bool { return Plan && Plan->Compatibility; }

	private:
		void prepare();
		/// [[BPR-2680]]. Has the host submit or delete the account's own
		/// unsent review that kept the previewed publication from starting,
		/// when the core offers that choice for it.
		void settle_leftover(core::leftover_review_choice aChoice);
		/// The previewed plan goes to the host: admission, a grant, and the
		/// panel reading as working. A press of Publish or Resume, or the
		/// publication going on once the unsent review is out of the way.
		void send_publication();
		/// [[BPR-1992]]. The steps, the count and the banner the panel and head show.
		void                                                                          present_steps(application::tour_publication_presentation& aView) const;
		std::shared_ptr<application::diagnostic_log_port>                             Log;
		void                                                                          present();
		application::effect_executor&                                                 Effects;
		application::decision_executor&                                               Decisions;
		qt::review_tour_editor&                                                       Editor;
		grant_factory                                                                 IssueGrant;
		review_submission_workflow::publication_admission                             AdmitPublication;
		std::unique_ptr<application::review_submission_application_host>              Host;
		std::vector<std::unique_ptr<application::review_submission_application_host>> Retired;
		std::optional<application::review_submission_live_binding>                    Binding;
		application::workbench_pull_request_authority                                 Authority;
		core::request_generation                                                      Generation;
		application::tour_presentation                                                Draft;
		core::git_commit_oid                                                          AnchorHead;
		std::vector<core::tour_anchor_file>                                           AnchorFiles;
		std::optional<application::tour_destination_facts>                            DestinationFacts;
		bool                                                                          DestinationsChecked = false;
		std::optional<application::staged_review_plan>                                Plan;
		std::optional<application::staged_publication_record>                         Record;
		std::optional<application::review_submission_host_context>                    Context;
		application::staged_publication_state                                         State = application::staged_publication_state::unavailable;
		std::string                                                                   Description, Status = "Saved locally. Prepare a publication preview.";
		receipt_sink                                                                  ReceiptSink;
		bool                                                                          Qualified = false, Closing = false, Previewed = false, Ready = false;
		/// [[BPR-1782]]. The active effect is a Publish or Resume; a publication
		/// answered since the last fresh preview without being published.
		bool Publishing = false, Attempted = false;
		/// [[BPR-1992]]. The running publication's record before its latest
		/// write; the form the plan chose; a refusal before any write; and the
		/// last publication result that failed.
		std::optional<application::staged_publication_record>   Progress;
		std::string                                             Form;
		std::vector<std::pair<core::tour_stop_id, std::string>> KeepOneReview;
		std::optional<application::tour_publication_banner>     Refusal;
		std::optional<application::staged_publication_result>   LastFailure;
		/// [[BPR-2676]], [[BPR-2680]]. The account's own pending review that
		/// kept the last publication from starting, with what it holds; the
		/// choice the host is carrying out for it; and the last attempt that
		/// left it there.
		std::optional<application::staged_leftover_review> Leftover;
		std::optional<core::leftover_review_choice>        Settling;
		bool                                               SettlingStopped = false;
		std::optional<core::leftover_review_attempt>       LeftoverAttempt;
	};
	/// PR-level replies share the existing witnessed publication host and journal.
	class conversation_reply_workflow final : public application::review_submission_projection_port
	{
	public:
		using grant_factory = review_tour_publication_workflow::grant_factory;
		conversation_reply_workflow(application::effect_executor&, application::decision_executor&, qt::workbench_window&, grant_factory, review_submission_workflow::publication_admission, std::function<void()>);
		void               adopt(application::review_submission_live_binding, application::workbench_pull_request_authority, core::bpr_profile_id, application::review_submission_provider_factory, application::insights_review_capture = { });
		void               dispatch(core::conversation_reply_action, core::conversation_reply_draft);
		void               invalidate();
		void               shutdown();
		[[nodiscard]] auto is_quiescent() const -> bool;
		void               publish(const application::review_submission_host_terminal&) override;

	private:
		void                                                                          pump();
		void                                                                          present();
		application::effect_executor&                                                 Effects;
		application::decision_executor&                                               Decisions;
		qt::workbench_window&                                                         Window;
		grant_factory                                                                 IssueGrant;
		review_submission_workflow::publication_admission                             Admit;
		std::function<void()>                                                         Published;
		std::unique_ptr<application::review_submission_application_host>              Host;
		std::vector<std::unique_ptr<application::review_submission_application_host>> Retired;
		std::optional<application::review_submission_live_binding>                    Binding;
		application::workbench_pull_request_authority                                 Authority;
		core::bpr_profile_id                                                          Profile;
		core::request_generation                                                      Generation;
		std::optional<application::review_submission_host_context>                    Context;
		std::map<std::string, application::staged_review_plan>                        Plans;
		std::map<std::string, application::staged_publication_record>                 Records;
		std::optional<core::conversation_reply_draft>                                 Desired;
		std::map<std::string, core::conversation_reply_draft>                         PendingEdits;
		bool                                                                          ComposerOpen = false;
		std::optional<application::staged_review_plan>                                Saving;
		std::optional<std::string>                                                    SendText;
		QString                                                                       Status;
		bool                                                                          Ready = false, Closing = false, Sending = false, Failed = false;
	};
}
#endif
