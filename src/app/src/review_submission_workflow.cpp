#include "review_submission_workflow.hpp"

#include "bpr/application/operation_diagnostics.hpp"
#include "bpr/core/feedback_convention.hpp"
#include "bpr/core/review_file_comment.hpp"
#include "bpr/core/review_tour_reconciliation.hpp"
#include "bpr/qt/github_cli_consent.hpp"
#include "tour_publication_plan.hpp"

#include "bpr/application/review_submission_recovery_port.hpp"

#include <QTimer>
#include <QUuid>
#include <algorithm>
#include <limits>
#include <span>
#include <string>
#include <string_view>

namespace bpr::app {
	using command_kind = core::review_submission_command_kind;
	using draft_state  = core::review_submission_state;

	namespace {
		/// [[BPR-1085]]. Why a Submit gesture was refused, naming what changed.
		[[nodiscard]] auto changed_status(const std::vector<core::review_preflight_change>& aChanges) -> QString
		{
			if (aChanges.empty()) {
				return QStringLiteral("Not submitted: the review shown could not be confirmed. Check it and submit again.");
			}
			auto words = QStringList{ };
			for (const auto change : aChanges) {
				switch (change) {
				case core::review_preflight_change::draft:       words.push_back(QStringLiteral("review draft")); break;
				case core::review_preflight_change::account:     words.push_back(QStringLiteral("account")); break;
				case core::review_preflight_change::target:      words.push_back(QStringLiteral("pull request")); break;
				case core::review_preflight_change::head:        words.push_back(QStringLiteral("pull request revision")); break;
				case core::review_preflight_change::summary:     words.push_back(QStringLiteral("summary")); break;
				case core::review_preflight_change::disposition: words.push_back(QStringLiteral("review type")); break;
				case core::review_preflight_change::selection:   words.push_back(QStringLiteral("unsent comments")); break;
				case core::review_preflight_change::comments:    words.push_back(QStringLiteral("pending comments")); break;
				}
			}
			return QStringLiteral("Not submitted: the %1 changed after you chose Submit review. Check the review and submit again.").arg(words.join(QStringLiteral(", ")));
		}

		/// [[BPR-1345]] v002. A new review needs no words of its own: the
		/// page says what each verdict needs where it is (owner, finish-review
		/// v001: "remove some of this duplicate text").
		[[nodiscard]] auto new_draft_status() -> QString
		{
			return { };
		}

		/// [[RFC-BPR-0105]]. What a submission waits for, in the reviewer's words.
		[[nodiscard]] auto waiting_words(const core::review_submission_note aWaiting) -> QString
		{
			return aWaiting == core::review_submission_note::pending_comments
				? QStringLiteral("this review's pending comments to be held")
				: QStringLiteral("this pull request's earlier GitHub work to finish");
		}

		[[nodiscard]] auto since(const std::chrono::steady_clock::time_point aStart) -> std::uint32_t
		{
			const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - aStart).count();
			return elapsed <= 0 ? 0U : static_cast<std::uint32_t>(std::min<long long>(elapsed, std::numeric_limits<std::uint32_t>::max()));
		}

		/// [[BPR-1345]]. Why the pending comments cannot ride this review.
		[[nodiscard]] auto comments_status(const core::review_submission_rejection aRefusal) -> QString
		{
			switch (aRefusal) {
			case core::review_submission_rejection::too_many_comments:
				return QStringLiteral("This review holds more than %1 pending comments. Add some on their own with Add single comment, then finish the review.").arg(core::maximum_review_submission_comments);
			case core::review_submission_rejection::review_too_large:
				return QStringLiteral("This review is too long to send at once. Shorten the summary or add some comments on their own with Add single comment.");
			case core::review_submission_rejection::blank_comment:
				return QStringLiteral("A pending comment has no text. Write it or discard it, then submit the review.");
			default:
				return QStringLiteral("A pending comment cannot be sent with this review. Open it beside the code to check it.");
			}
		}
	}

	review_submission_workflow::review_submission_workflow(application::effect_executor&   aEffects,
														   application::decision_executor& aDecisions, qt::review_submission_editor& aEditor, grant_factory aIssueGrant, publication_admission aAdmitPublication, lane_factory aMakeLane, std::shared_ptr<application::diagnostic_log_port> aLog)
		: Effects{ aEffects }
		, Decisions{ aDecisions }
		, Editor{ aEditor }
		, IssueGrant{ std::move(aIssueGrant) }
		, AdmitPublication{ std::move(aAdmitPublication) }
		, MakeLane{ std::move(aMakeLane) }
		, Log{ std::move(aLog) }
	{ }

	void review_submission_workflow::note(const core::operation_action aAction, const core::review_submission_note aNote, const std::chrono::steady_clock::time_point aSince, const std::uint32_t aCount, const core::operation_failure aFailure,
										  const std::optional<core::review_submission_refusal> aRefusal) const
	{
		application::record_operation(Log.get(), { .Action = aAction, .Failure = aFailure, .DurationMilliseconds = since(aSince), .Count = aCount, .Submission = aNote, .Refusal = aRefusal });
	}

	void review_submission_workflow::begin_attempt(const application::review_submission_request& aRequest, const core::review_submission_note aWaiting)
	{
		const auto now = std::chrono::steady_clock::now();
		Attempt        = attempt{ .Key = aRequest.IdempotencyKey, .Pressed = now, .WaitStarted = now, .Waiting = aWaiting, .Token = NextAttempt++ };
		RetryOffered   = false;
		note(core::operation_action::review_submit_request, core::review_submission_note::none, now, static_cast<std::uint32_t>(aRequest.Proposal.Comments.size()));
		// The bound runs from the press; a send in progress is never cut short.
		QTimer::singleShot(WaitBound, &Editor, [this, alive = std::weak_ptr<int>{ Alive }, token = Attempt->Token] {
			if (!alive.expired()) {
				expire(token);
			}
		});
	}

	void review_submission_workflow::wait_for(const core::review_submission_note aWaiting)
	{
		if (!Attempt || Attempt->Sending || Attempt->Waiting == aWaiting) {
			return;
		}
		note(core::operation_action::review_submit_wait, Attempt->Waiting, Attempt->WaitStarted);
		Attempt->Waiting     = aWaiting;
		Attempt->WaitStarted = std::chrono::steady_clock::now();
	}

	void review_submission_workflow::end_attempt(const core::review_submission_note aEnding, const std::optional<core::review_submission_refusal> aRefusal, const std::optional<core::operation_failure> aFailure)
	{
		if (!Attempt) {
			return;
		}
		if (!Attempt->Sending) {
			note(core::operation_action::review_submit_wait, Attempt->Waiting, Attempt->WaitStarted);
		}
		auto failure = aEnding == core::review_submission_note::published ? core::operation_failure::none
			: aEnding == core::review_submission_note::wait_expired       ? core::operation_failure::cancelled
			: aEnding == core::review_submission_note::outcome_unknown    ? core::operation_failure::not_confirmed
																		  : core::operation_failure::refused_not_published;
		// [[BPR-2263]]. Not folded: the failure it came with, and the check
		// and reason that refused it.
		if (aFailure && *aFailure != core::operation_failure::none && aEnding != core::review_submission_note::published) {
			failure = *aFailure;
		}
		note(core::operation_action::review_submit_end, aEnding, Attempt->Pressed, 0U, failure, aRefusal);
		Attempt.reset();
	}

	void review_submission_workflow::started(const application::review_submission_host_context& aContext)
	{
		// [[BPR-2215]]. The attempt's own send, by the context it was sent
		// under: Context is the workflow's latest operation and is reset when
		// a host is retired or another operation starts, which dropped this
		// note while the send went on (dependable session, intermittently).
		if (Closing || !Attempt || !Attempt->Sent || aContext != *Attempt->Sent || Attempt->Sending || !Pending || Pending->IdempotencyKey != Attempt->Key) {
			return;
		}
		note(core::operation_action::review_submit_wait, Attempt->Waiting, Attempt->WaitStarted);
		note(core::operation_action::review_submit_send, core::review_submission_note::none, Attempt->Pressed);
		Attempt->Sending = true;
		present();
	}

	void review_submission_workflow::expire(const std::uint64_t aToken)
	{
		if (Closing || !Attempt || Attempt->Token != aToken || Attempt->Sending || Attempt->Expired) {
			return;
		}
		const auto words = QStringLiteral("Not published. Still waiting for %1. Your review is kept.").arg(waiting_words(Attempt->Waiting));
		if (Locking && *Locking == Attempt->Key) {
			// The drafts' answer may still come: it then finds the attempt
			// gone and releases what it held.
			Locking.reset();
			complete(command_kind::fail_submit);
			Pending.reset();
			Status = words;
			end_attempt(core::review_submission_note::wait_expired);
			RetryOffered = true;
			apply_review_comments();
			present();
			return;
		}
		if (Attempt->Sent && Pending && Pending->IdempotencyKey == Attempt->Key) {
			Attempt->Expired = true;
			// Ends it only if it has not begun, on whichever host accepted
			// it; its terminal then says why.
			if (Host && Host->abandon(*Attempt->Sent)) {
				return;
			}
			for (auto& retired : Retired) {
				if (retired.Host->abandon(*Attempt->Sent)) {
					return;
				}
			}
		}
	}

	void review_submission_workflow::adopt(application::review_submission_live_binding   aBinding,
										   application::workbench_pull_request_authority aAuthority, application::review_submission_provider_factory aFactory, application::insights_review_capture aInsights)
	{
		if (Closing) {
			return;
		}
		// Snapshot refresh and file selection do not replace authentication authority.
		aAuthority.Snapshot              = { };
		aAuthority.PullRequestGeneration = { };
		if (Host && (Ready || Context) && Current && Current->Binding == aBinding && Current->Authority == aAuthority) {
			// [[BPR-2263]]. The same review over a renewed connection: every
			// reread replaces the window's publishing lease, so the next
			// operation builds its provider over the new one. Keeping the old
			// factory refused every Submit with a revoked lease.
			if (aFactory) {
				Current->Factory = aFactory;
				Host->renew(std::move(aFactory));
			}
			return;
		}
		Next = selection{ std::move(aBinding), std::move(aAuthority), std::move(aFactory), std::move(aInsights) };
		retire();
		Status = QStringLiteral("Updating review authority…");
		present();
		start_selection();
	}

	void review_submission_workflow::retire()
	{
		Ready = false;
		Context.reset();
		if (Host) {
			Host->shutdown();
			Retired.push_back({ std::move(Host), std::move(Lane), Current ? Current->Binding : application::review_submission_live_binding{ } });
		}
		std::erase_if(Retired, [](const retired_host& aRetired) { return aRetired.Host->is_quiescent() && (!aRetired.Lane || aRetired.Lane->idle()); });
	}

	void review_submission_workflow::start_selection()
	{
		std::erase_if(Retired, [](const retired_host& aRetired) { return aRetired.Host->is_quiescent() && (!aRetired.Lane || aRetired.Lane->idle()); });
		if (Closing || !Next) {
			return;
		}
		// [[RFC-BPR-0105]]. Only this pull request's own earlier work is
		// waited for: its record must be seen by the next discovery. Another
		// pull request's work runs on its own lane and holds nothing here.
		if (std::ranges::any_of(Retired, [this](const retired_host& aRetired) {
				return !aRetired.Host->is_quiescent() && application::same_review_submission_identity(aRetired.Binding, Next->Binding);
			})) {
			return;
		}
		if (DraftBinding && !application::same_review_submission_identity(*DraftBinding, Next->Binding)) {
			// A different account or PR receives a new empty draft. Any admitted
			// attempt remains recoverable in its original durable scope.
			// [[RFC-BPR-0105]]. Its visible submission ends with the page.
			if (Attempt) {
				note(core::operation_action::review_submit_drop, core::review_submission_note::retired, std::chrono::steady_clock::now());
				end_attempt(Attempt->Sending ? core::review_submission_note::outcome_unknown : core::review_submission_note::not_published);
			}
			// Drafts still being held for the old review are released when
			// their answer comes; they never hold this one's controls.
			Locking.reset();
			Draft.reset();
			DraftBinding.reset();
			Pending.reset();
		}
		Unresolved.clear();
		Lookups.clear();
		LookedUp.clear();
		LookupKey.reset();
		Recovering.reset();
		Current = std::move(Next);
		Next.reset();
		if (Generation.value() == std::numeric_limits<std::uint64_t>::max()) {
			Status = QStringLiteral("Review session exhausted. Reopen the application.");
			present();
			return;
		}
		Generation = core::request_generation{ Generation.value() + 1U };
		Lane       = MakeLane ? MakeLane() : nullptr;
		Host       = std::make_unique<application::review_submission_application_host>(Current->Factory, Current->Binding,
																					   Current->Authority.ApplicationSession, Generation, Lane ? *Lane : Effects, Decisions, *this, Current->Insights, Log);
		Status     = QStringLiteral("Checking for an unfinished review…");
		Context    = Host->discover();
		if (!Context) {
			Status = QStringLiteral("Review recovery is unavailable. Refresh the pull request to try again.");
		}
		present();
	}

	void review_submission_workflow::invalidate(const application::pull_request_authority_invalidation& aInvalidation)
	{
		const auto matches = [&aInvalidation](const selection& aSelection) {
			const auto& authority = aSelection.Authority;
			return authority.ApplicationSession == aInvalidation.ApplicationSession
				&& authority.Profile == aInvalidation.Profile && authority.ProfileRevision == aInvalidation.ProfileRevision
				&& authority.Host == aInvalidation.Host && authority.HostAuthority == aInvalidation.HostAuthority
				&& authority.Account == aInvalidation.Account && authority.Viewer == aInvalidation.Viewer
				&& authority.Repository == aInvalidation.Repository && authority.PullRequest == aInvalidation.PullRequest
				&& authority.IdentityGeneration == aInvalidation.IdentityGeneration;
		};
		if (Next ? matches(*Next) : Current && matches(*Current)) {
			invalidate();
		}
	}

	void review_submission_workflow::invalidate(QString aReason)
	{
		Next.reset();
		retire();
		Status = aReason.isEmpty()
			? QStringLiteral("Review authority changed. Sign in and reopen this pull request to continue. Any existing draft is retained read-only until its original account and revision are available.")
			: std::move(aReason);
		present();
	}

	void review_submission_workflow::shutdown()
	{
		Closing = true;
		Next.reset();
		retire();
	}

	auto review_submission_workflow::is_quiescent() const -> bool
	{
		return (!Host || Host->is_quiescent()) && std::ranges::all_of(Retired, [](const retired_host& aRetired) { return aRetired.Host->is_quiescent(); });
	}

	void review_submission_workflow::new_draft()
	{
		if (!Current || NextDraft == std::numeric_limits<std::uint64_t>::max()) {
			return;
		}
		DraftBinding = Current->Binding;
		Unknown.reset();
		RetryOffered = false;
		Draft        = core::review_submission_draft{ .Id            = core::review_submission_draft_id{ NextDraft++ },
													  .Target        = DraftBinding->Target.Semantic,
													  .ActingAccount = DraftBinding->ActingIdentity.Account };
		Pending.reset();
		Status = new_draft_status();
		apply_review_comments();
	}

	void review_submission_workflow::set_review_comment_hooks(comment_lock aLock, review_answer aAnswer, review_discard aDiscard)
	{
		LockComments  = std::move(aLock);
		Answer        = std::move(aAnswer);
		DiscardReview = std::move(aDiscard);
	}

	void review_submission_workflow::set_publication_observer(publication_observer aObserver) { PublicationObserved = std::move(aObserver); }
	void review_submission_workflow::set_unplaceable_refusal_observer(unplaceable_refusal_observer aObserver) { UnplaceableRefusalObserved = std::move(aObserver); }
	void review_submission_workflow::set_file_comment_answer_observer(file_comment_answer_observer aObserver) { FileCommentAnswerObserved = std::move(aObserver); }
	void review_submission_workflow::set_finish_settings(finish_settings aSettings) { FinishSettings = std::move(aSettings); }
	void review_submission_workflow::set_connection_renewal(connection_renewal aRenew) { Renew = std::move(aRenew); }
	void review_submission_workflow::set_reread_request(reread_request aReread) { Reread = std::move(aReread); }

	auto review_submission_workflow::repair(const application::review_submission_result& aResult) -> bool
	{
		if (aResult.Publication != application::review_submission_publication::definitely_not_published || !aResult.Refused || !Attempt || !Pending
			|| Attempt->Key != aResult.Request.IdempotencyKey || aResult.Request != *Pending) {
			return false;
		}
		const auto same     = Current && Pending->LiveBinding && *Pending->LiveBinding == Current->Binding;
		const auto decision = core::decide_review_submission_repair(*aResult.Refused, Attempt->Repaired, same);
		const auto failure  = application::operation_failure_of(aResult.Failure);
		if (decision == core::review_submission_repair::reread_and_confirm) {
			// The commit under the review changed: read again, and the
			// reviewer confirms on what is read. Never sent from here.
			Rereading = static_cast<bool>(Reread);
			if (Reread) {
				Reread();
			}
			return false;
		}
		if (decision != core::review_submission_repair::reconnect_and_retry) {
			return false;
		}
		note(core::operation_action::review_submit_repair, core::review_submission_note::repairing, Attempt->Pressed, 0U, failure, aResult.Refused);
		Attempt->Repaired = true;
		auto renewed      = Renew ? Renew(Current->Binding) : std::nullopt;
		if (renewed && *renewed && Host && !Context) {
			Current->Factory = *renewed;
			Host->renew(std::move(*renewed));
			// The same request, under the same idempotency key: nothing of
			// the refused attempt left, and a second send is never a second
			// review.
			Context = Host->submit(*Pending, IssueGrant(Current->Authority.ApplicationSession, Generation, *Pending));
		}
		if (!Context) {
			note(core::operation_action::review_submit_repair, core::review_submission_note::repair_failed, Attempt->Pressed, 0U, failure, aResult.Refused);
			return false;
		}
		Attempt->Sent = Context;
		SubmittedKey  = Pending->IdempotencyKey;
		note(core::operation_action::review_submit_repair, core::review_submission_note::repaired, Attempt->Pressed);
		Status = QStringLiteral("Reconnecting to GitHub and sending the same review again…");
		return true;
	}

	auto review_submission_workflow::finish(const application::review_submission_request& aRequest, const core::review_finish_answer aAnswer) const -> core::review_finish_transition
	{
		const auto own = SubmittedKey && *SubmittedKey == aRequest.IdempotencyKey;
		return core::decide_review_finish(FinishSettings ? FinishSettings() : core::review_finish_settings{ },
										  { .Disposition      = aRequest.Proposal.Disposition,
											.Answer           = aAnswer,
											.Origin           = own ? core::review_finish_origin::submit : core::review_finish_origin::recovery,
											.AnotherUnsettled = std::ranges::any_of(Unresolved, [&aRequest](const auto& aOther) { return aOther.IdempotencyKey != aRequest.IdempotencyKey; }) });
	}

	void review_submission_workflow::observe_review_comments(std::vector<core::review_submission_comment> aComments, const bool aRead)
	{
		if (Closing || (aComments == Comments && aRead == CommentsRead)) {
			return;
		}
		if (aRead != CommentsRead) {
			// The preflight counts what the review carries: read again.
			++PreflightInputs;
		}
		Comments     = std::move(aComments);
		CommentsRead = aRead;
		apply_review_comments();
		present();
	}

	void review_submission_workflow::apply_review_comments()
	{
		// [[BPR-1345]] v002. A review that is finished, submitted or
		// discarded, is never the next one: when pending drafts arrive while
		// it is the draft shown, a new review starts for them. The owner's
		// v001 flow kept a discarded summary draft here, so the next review's
		// comments were never carried and finishing it said "Review draft
		// discarded.".
		if (Draft && (Draft->State == draft_state::submitted || Draft->State == draft_state::discarded) && !Comments.empty() && !Pending && Unresolved.empty()
			&& !Locking && Current && Ready) {
			new_draft();
			return;
		}
		// [[BPR-1345]]. Only a review still being written takes the pending
		// drafts; Submit freezes the ones it carries.
		if (!Draft || Draft->State != draft_state::drafting) {
			return;
		}
		// [[BPR-1715]]. The pending drafts are the current revision's.
		// A review frozen on an earlier revision takes none of them, so it
		// cannot list them or delete them when it is discarded.
		const auto frozen  = Current && DraftBinding != std::optional{ Current->Binding };
		auto       outcome = core::apply(*Draft, { .Id = Draft->Id, .Kind = command_kind::set_comments, .Comments = frozen ? std::vector<core::review_submission_comment>{ } : Comments });
		if (outcome.Draft) {
			Draft           = std::move(outcome.Draft);
			CommentsRefusal = core::review_comments_rejection(Draft->Body, Draft->Comments, true);
			if (CommentsRefusal == core::review_submission_rejection::blank_comment) {
				// Shown, and refused by Submit itself.
				CommentsRefusal = core::review_submission_rejection::none;
			}
			return;
		}
		CommentsRefusal = outcome.Rejection;
		if (auto cleared = core::apply(*Draft, { .Id = Draft->Id, .Kind = command_kind::set_comments }); cleared.Draft) {
			Draft = std::move(cleared.Draft);
		}
	}

	void review_submission_workflow::resolve_held(std::vector<std::string> aKeys)
	{
		if (Closing) {
			return;
		}
		const auto busy = Context.has_value();
		for (auto& key : aKeys) {
			const auto settling = (Pending && Pending->IdempotencyKey == key) || (LookupKey && *LookupKey == key)
				|| (Recovering && Recovering->IdempotencyKey == key);
			if (!settling && std::ranges::find(Lookups, key) == Lookups.end() && std::ranges::find(LookedUp, key) == LookedUp.end()) {
				Lookups.push_back(std::move(key));
			}
		}
		next_lookup();
		// [[BPR-1778]]. A lookup holds every control until it answers; the
		// page shows that rather than verdicts the workflow would refuse.
		if (!busy && Context) {
			present();
		}
	}

	void review_submission_workflow::next_lookup()
	{
		if (Closing || !Ready || !Host || Context || Locking || Lookups.empty()) {
			return;
		}
		auto key = Lookups.front();
		Lookups.erase(Lookups.begin());
		LookedUp.push_back(key);
		if (Pending && Pending->IdempotencyKey == key) {
			// This workflow's own attempt answers for its drafts.
			next_lookup();
			return;
		}
		Context = Host->lookup(key);
		if (Context) {
			LookupKey = std::move(key);
		}
	}

	void review_submission_workflow::answer(const application::review_submission_request& aRequest, const application::review_submission_publication aPublication)
	{
		if (Answer && !aRequest.Proposal.Comments.empty() && aPublication != application::review_submission_publication::indeterminate) {
			Answer(aRequest.IdempotencyKey, aPublication, aRequest);
		}
	}

	void review_submission_workflow::restore(application::review_submission_request aRequest)
	{
		const auto& proposal = aRequest.Proposal;
		Draft                = core::review_submission_draft{ .Id = proposal.Draft, .Target = proposal.Target, .ActingAccount = proposal.ActingAccount, .Body = proposal.Body, .Disposition = proposal.Disposition, .State = draft_state::submitting, .Attempt = proposal.Attempt, .Comments = proposal.Comments };
		DraftBinding         = aRequest.LiveBinding;
		NextDraft            = std::max(NextDraft, proposal.Draft.value() == std::numeric_limits<std::uint64_t>::max() ? proposal.Draft.value() : proposal.Draft.value() + 1U);
		// [[BPR-1541]]. Its record says why it was left unknown, until the
		// next Check status replaces it.
		const auto kept = KeptUnknown.find(aRequest.IdempotencyKey);
		Unknown         = kept != KeptUnknown.end() ? std::optional{ kept->second } : std::nullopt;
		Pending         = std::move(aRequest);
		Status          = QStringLiteral("An unfinished review was restored. Check status before starting another review.");
	}

	auto review_submission_workflow::decided_controls() const -> core::review_submission_controls
	{
		if (!Draft || !Ready || !Host || Context || Closing || Locking) {
			return { };
		}
		// [[BPR-1853]]. The signed-in account the draft submits as, against
		// the pull request's author: GitHub takes only Comment from its author.
		auto result = core::controls(*Draft, Author, DraftBinding ? std::string_view{ DraftBinding->ActingIdentity.Login } : std::string_view{ });
		if (!Current || DraftBinding != std::optional{ Current->Binding }) {
			result.Edit     = false;
			result.Submit   = false;
			result.SubmitAs = { };
		}
		// [[BPR-1345]]. Pending comments this review cannot carry stop Submit,
		// as every verdict.
		if (CommentsRefusal != core::review_submission_rejection::none) {
			result.Submit   = false;
			result.SubmitAs = { };
		}
		// The owner, 2026-11-11. A review whose pending comments are not read
		// yet would be sent without them: it waits, and says why.
		if (!CommentsRead) {
			result = core::awaiting_comments(*Draft, result);
		}
		return result;
	}

	void review_submission_workflow::observe_author(std::string aAuthor)
	{
		if (Closing || aAuthor == Author) {
			return;
		}
		Author = std::move(aAuthor);
		present();
	}

	void review_submission_workflow::observe_preflight(application::review_preflight_observation aObservation)
	{
		if (Closing) {
			return;
		}
		Observation = std::move(aObservation);
		++PreflightInputs;
		present();
	}

	void review_submission_workflow::observe_selection(std::vector<core::review_preflight_draft>                        aSelection,
													   std::map<std::string, qt::review_submission_preflight_reference> aReferences)
	{
		if (Closing || (aSelection == Selection && aReferences == SelectionReferences)) {
			return;
		}
		Selection           = std::move(aSelection);
		SelectionReferences = std::move(aReferences);
		++PreflightInputs;
		present();
	}

	void review_submission_workflow::project_preflight()
	{
		// The owner, 2026-11-11. Unread pending comments leave my own
		// feedback unknown, never a count without them.
		if (!DraftBinding || !CommentsRead) {
			Preflight.reset();
			PreflightReferences.clear();
			PreflightProjected.reset();
			return;
		}
		const auto carried = Draft ? std::span<const core::review_submission_comment>{ Draft->Comments } : std::span<const core::review_submission_comment>{ };
		if (PreflightProjected && std::get<0>(*PreflightProjected) == PreflightInputs && std::get<1>(*PreflightProjected) == *DraftBinding && std::ranges::equal(std::get<2>(*PreflightProjected), carried)) {
			return;
		}
		PreflightProjected = preflight_key{ PreflightInputs, *DraftBinding, { carried.begin(), carried.end() } };
		Preflight.reset();
		PreflightReferences.clear();
		// [[BPR-1085]]. Only a read of this draft's account and revision is
		// its context; any other is unknown, never "none".
		if (!Observation || Observation->Account != DraftBinding->ActingIdentity.Account
			|| Observation->Head != core::canonical_hex(DraftBinding->Target.Semantic.ExpectedHead).view()) {
			return;
		}
		// [[BPR-1605]]. The comments this review carries are mine and not sent,
		// as the composer's draft is: each is read once, by its draft.
		auto drafts     = Selection;
		auto references = SelectionReferences;
		for (const auto& comment : carried) {
			auto id = "draft:" + std::to_string(comment.Draft.value());
			if (std::ranges::any_of(drafts, [&id](const core::review_preflight_draft& aDraft) { return aDraft.Id == id; })) {
				continue;
			}
			const auto annotation = core::recognize_feedback_prefix(comment.Body);
			auto       subject    = annotation.Subject ? core::feedback_text(comment.Body, *annotation.Subject) : std::string_view{ comment.Body };
			subject               = subject.substr(0U, subject.find('\n'));
			const auto slash      = comment.Path.find_last_of('/');
			const auto file       = slash == std::string::npos ? std::string_view{ comment.Path } : std::string_view{ comment.Path }.substr(slash + 1U);
			references.emplace(id, qt::review_submission_preflight_reference{ .Where = QStringLiteral("%1, line %2").arg(QString::fromUtf8(file.data(), static_cast<qsizetype>(file.size()))).arg(comment.Line + 1U), .Subject = QString::fromUtf8(subject.data(), static_cast<qsizetype>(subject.size())).trimmed() });
			drafts.push_back({ .Id = std::move(id), .Body = comment.Body, .Selected = true });
		}
		Preflight = application::project_review_preflight(*Observation, drafts);
		if (!Preflight) {
			return;
		}
		const auto text = [](const std::string& aText) { return QString::fromUtf8(aText.data(), static_cast<qsizetype>(aText.size())); };
		for (const auto& blocker : Preflight->Blockers) {
			if (const auto found = Observation->References.find(blocker.Conversation); found != Observation->References.end()) {
				PreflightReferences.emplace(blocker.Conversation, qt::review_submission_preflight_reference{ text(found->second.Where), text(found->second.Subject) });
			}
		}
		for (const auto& pending : Preflight->Pending) {
			if (const auto found = references.find(pending.Draft); found != references.end()) {
				PreflightReferences.emplace(pending.Draft, found->second);
			}
		}
	}

	void review_submission_workflow::present()
	{
		QString target;
		if (DraftBinding) {
			const auto& binding = *DraftBinding;
			target              = QStringLiteral("%1 · %2/%3#%4\nHead: %5\nWill submit as %6 (account %7)")
									  .arg(QString::fromStdString(std::string{ binding.Target.Hostname.value() }))
									  .arg(QString::fromStdString(binding.Target.Repository.Owner))
									  .arg(QString::fromStdString(binding.Target.Repository.Name))
									  .arg(binding.Target.Number.value())
									  .arg(QString::fromStdString(std::string{ core::canonical_hex(binding.Target.Semantic.ExpectedHead).view() }))
									  .arg(QString::fromStdString(binding.ActingIdentity.Login))
									  .arg(binding.ActingIdentity.Account.value());
		}
		auto status = Status;
		if (Ready && Draft && Draft->State == draft_state::drafting && Current && DraftBinding != std::optional{ Current->Binding }) {
			// [[BPR-1715]]. Say what Discard deletes: the summary, never
			// a comment.
			status = QStringLiteral("The pull request revision changed after you wrote this summary. Discard starts a new review on the current revision; it deletes the summary, never a comment.");
		} else if (Draft && Draft->State == draft_state::drafting && CommentsRefusal != core::review_submission_rejection::none) {
			status = comments_status(CommentsRefusal);
		} else if (Ready && Draft && Draft->State == draft_state::drafting && !CommentsRead) {
			// The owner, 2026-11-11: never "none" for comments not read yet.
			status = QStringLiteral("Loading your pending comments… You can submit once they have loaded.");
		} else if (Locking) {
			status = QStringLiteral("Holding the pending comments for this review…");
		}
		project_preflight();
		// [[RFC-BPR-0105]]. A pressed submission says whether it is waiting,
		// and for what, or sending.
		auto phase   = qt::review_submission_phase::none;
		auto waiting = QString{ };
		if (Attempt && Draft && Draft->State == draft_state::submitting) {
			phase   = Attempt->Sending ? qt::review_submission_phase::sending : qt::review_submission_phase::waiting;
			waiting = QStringLiteral("Waiting for %1.").arg(waiting_words(Attempt->Waiting));
		}
		Editor.present({ .Draft             = Draft,
						 .Controls          = decided_controls(),
						 .TargetDescription = std::move(target),
						 .Status            = std::move(status),
						 .Preflight         = Preflight,
						 .References        = PreflightReferences,
						 .Prepared          = Draft ? core::prepare_review_decision(*Draft, Selection) : std::nullopt,
						 .Unknown           = Unknown && Pending ? std::optional{ core::notice(*Unknown) } : std::nullopt,
						 .Phase             = phase,
						 .Waiting           = std::move(waiting),
						 .Retry             = RetryOffered && Draft && Draft->State == draft_state::drafting });
	}

	void review_submission_workflow::complete(command_kind aKind)
	{
		if (!Draft) {
			return;
		}
		auto outcome = core::apply(*Draft, { .Id = Draft->Id, .Kind = aKind, .Attempt = Draft->Attempt });
		if (outcome.Draft) {
			Draft = std::move(outcome.Draft);
		}
	}

	void review_submission_workflow::reconcile()
	{
		if (!Host || !Pending || Context) {
			return;
		}
		Context = Host->reconcile(*Pending);
		Status  = Context ? QStringLiteral("Checking the original review. No new review is being submitted…")
						  : QStringLiteral("Review status is still unknown. Check status again.");
	}

	void review_submission_workflow::hold_comments(std::vector<core::review_draft_id> aDrafts)
	{
		UnplaceableDrafts = std::move(aDrafts);
	}

	void review_submission_workflow::dispatch(qt::review_submission_editor_intent aIntent)
	{
		// Refuse stale draft identity before touching the supplied summary.
		if (!Draft || aIntent.Command.Id != Draft->Id) {
			return;
		}
		const auto controls = decided_controls();
		using operation     = qt::review_submission_editor_operation;
		if (aIntent.Operation == operation::reconcile) {
			if (controls.Reconcile) {
				reconcile();
			}
		} else if (aIntent.Operation == operation::command) {
			const auto kind    = aIntent.Command.Kind;
			const auto edits   = kind == command_kind::edit || kind == command_kind::choose_disposition;
			const auto allowed = (edits && controls.Edit)
				|| (kind == command_kind::begin_submit && controls.Submit)
				|| (kind == command_kind::discard && controls.Discard);
			if (!allowed) {
				// [[BPR-1778]]. A refused gesture never passes in silence: the
				// page is shown again with the controls this workflow allows
				// and why, so a verdict it shows is one it accepts.
				if (kind == command_kind::begin_submit && (LookupKey || Recovering)) {
					Status = QStringLiteral("Not submitted yet: an earlier review's comments are still being checked. Submit again in a moment.");
				}
				present();
				return;
			}
			// [[BPR-1735]]. GitHub refuses a whole review carrying a comment it
			// cannot place; such a comment is published as a file comment or
			// deleted first.
			if (kind == command_kind::begin_submit && std::ranges::any_of(Draft->Comments, [this](const core::review_submission_comment& aComment) {
					return std::ranges::find(UnplaceableDrafts, aComment.Draft) != UnplaceableDrafts.end();
				})) {
				Status = QStringLiteral("A comment GitHub can't attach to its line is held. Move it, post it on the file, or delete it, then submit.");
				present();
				return;
			}
			if (kind == command_kind::begin_submit) {
				// [[BPR-1085]]. Submit binds what the editor showed when it was
				// pressed: the draft, its account and revision, the summary, the
				// decision and the selected drafts. A change to any of them since
				// refuses this gesture; context (a resolution, another label)
				// binds nothing and refuses nothing.
				const auto shown   = aIntent.Prepared;
				const auto current = core::prepare_review_decision(*Draft, Selection);
				const auto changes = shown && current ? core::review_decision_changes(*shown, *current) : std::vector<core::review_preflight_change>{ };
				if (!shown || !current || !changes.empty()) {
					Status = changed_status(changes);
					present();
					return;
				}
				if (AdmitPublication) {
					if (!DraftBinding) {
						Status = QStringLiteral("Not published. The current account or pull request changed. Your draft is kept.");
						present();
						return;
					}
					const auto confirmedDraft   = *Draft;
					const auto confirmedBinding = *DraftBinding;
					const auto admission        = AdmitPublication(confirmedBinding);
					if (!admission) {
						Status = qt::github_cli_publication_failure_text(admission.error(), QString::fromStdString(confirmedBinding.ActingIdentity.Login), QString::fromStdString(std::string{ confirmedBinding.Target.Hostname.value() }));
						if (Status.isEmpty()) {
							Status = QStringLiteral("Not published. The current account or pull request changed. Your draft is kept.");
						}
						present();
						return;
					}
					if (!Draft || *Draft != confirmedDraft || !Current
						|| DraftBinding != confirmedBinding || !decided_controls().Submit) {
						Status = QStringLiteral("Not published. The current account or pull request changed. Your draft is kept.");
						present();
						return;
					}
					const auto confirmed = core::prepare_review_decision(*Draft, Selection);
					if (!confirmed || !core::review_decision_changes(*shown, *confirmed).empty()) {
						Status = changed_status(confirmed ? core::review_decision_changes(*shown, *confirmed) : std::vector<core::review_preflight_change>{ });
						present();
						return;
					}
				}
			}
			// [[BPR-1345]] v002. Discard review deletes every pending comment
			// of the review with its summary (owner, discard-review v001:
			// "Discard review should delete all the review comments").
			const auto discardsReview = kind == command_kind::discard && !Draft->Comments.empty();
			const auto carried        = Draft->Comments;
			const auto carriedHead    = Draft->Target.ExpectedHead;
			auto       outcome        = core::apply(*Draft, aIntent.Command);
			if (!outcome.Draft) {
				Status = outcome.Rejection == core::review_submission_rejection::blank_comment || outcome.Rejection == core::review_submission_rejection::review_too_large
						|| outcome.Rejection == core::review_submission_rejection::too_many_comments
					? comments_status(outcome.Rejection)
					: QStringLiteral("The summary must be valid text, at most 64 KiB, and nonblank unless approving or carrying line comments.");
				present();
				return;
			}
			Draft = std::move(outcome.Draft);
			if (kind == command_kind::begin_submit) {
				auto request = application::review_submission_request{ .Proposal       = *core::propose(*Draft),
																	   .IdempotencyKey = QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString(),
																	   .LiveBinding    = DraftBinding };
				Pending      = request;
				Unknown.reset();
				if (!request.Proposal.Comments.empty() && LockComments) {
					// Every carried draft is held for this submission, durably,
					// before anything can be sent.
					begin_attempt(request, core::review_submission_note::pending_comments);
					Locking = request.IdempotencyKey;
					present();
					LockComments(request, [this, request](const bool aHeld) {
						if (Locking && *Locking == request.IdempotencyKey) {
							Locking.reset();
						}
						if (Closing || !Pending || *Pending != request || !Draft || Draft->State != draft_state::submitting) {
							// Superseded before it was sent: what was held is
							// released, and the page already says how it ended.
							note(core::operation_action::review_submit_drop, core::review_submission_note::superseded, std::chrono::steady_clock::now());
							if (aHeld) {
								answer(request, application::review_submission_publication::definitely_not_published);
							}
							present();
							return;
						}
						if (!aHeld) {
							complete(command_kind::fail_submit);
							Pending.reset();
							answer(request, application::review_submission_publication::definitely_not_published);
							Status = QStringLiteral("Not submitted: a pending comment changed or could not be held for this review. Check the comments and submit again.");
							end_attempt(core::review_submission_note::not_published, core::review_submission_refusal{ .Check = core::review_submission_refusal_check::workflow, .Reason = core::review_submission_refusal_reason::comments_not_held });
							present();
							return;
						}
						wait_for(core::review_submission_note::review_lane);
						send(request);
						present();
					});
					return;
				}
				if (!request.Proposal.Comments.empty()) {
					complete(command_kind::fail_submit);
					Pending.reset();
					Status = QStringLiteral("Review was not submitted: its pending comments could not be held. Refresh the pull request and try again.");
				} else {
					begin_attempt(request, core::review_submission_note::review_lane);
					send(std::move(request));
				}
			} else if (kind == command_kind::discard) {
				if (discardsReview && DiscardReview) {
					// [[BPR-1715]]. Exactly the drafts this review carries,
					// at the revisions it carries them; nothing written on
					// another revision.
					DiscardReview(carried, carriedHead);
				}
				// [[BPR-1345]] v002. A discarded review is gone: the next one
				// starts at once, so nothing it said is shown again. v003: an
				// unfinished submission is the next one, as New review did.
				next_review();
			}
		}
		present();
	}

	void review_submission_workflow::send(application::review_submission_request aRequest)
	{
		const auto admission = aRequest.LiveBinding && Current && *aRequest.LiveBinding == Current->Binding
			? (AdmitPublication ? AdmitPublication(*aRequest.LiveBinding) : std::expected<void, application::review_mutation_failure>{ })
			: std::expected<void, application::review_mutation_failure>{ std::unexpected(application::review_mutation_failure::undesignated_target) };
		if (!admission) {
			complete(command_kind::fail_submit);
			Pending.reset();
			answer(aRequest, application::review_submission_publication::definitely_not_published);
			// [[BPR-2263]]. Which check refused it, and why.
			const auto changed = admission.error() == application::review_mutation_failure::undesignated_target;
			const auto refusal = core::review_submission_refusal{ .Check = core::review_submission_refusal_check::workflow, .Reason = changed ? core::review_submission_refusal_reason::binding_changed : core::review_submission_refusal_reason::connection_unavailable };
			Status             = changed || !aRequest.LiveBinding ? QString{ } : qt::github_cli_publication_failure_text(admission.error(), QString::fromStdString(aRequest.LiveBinding->ActingIdentity.Login), QString::fromStdString(std::string{ aRequest.LiveBinding->Target.Hostname.value() }));
			if (Status.isEmpty()) {
				Status = QString::fromStdString(core::sentence(refusal, { .Comments = aRequest.Proposal.Comments }));
			}
			end_attempt(core::review_submission_note::not_published, refusal, application::operation_failure_of(admission.error()));
			return;
		}
		Context = Host ? Host->submit(aRequest, IssueGrant(Current->Authority.ApplicationSession, Generation, aRequest)) : std::nullopt;
		if (Context) {
			SubmittedKey = aRequest.IdempotencyKey;
			if (Attempt && Attempt->Key == aRequest.IdempotencyKey) {
				Attempt->Sent = Context;
			}
			Status = QStringLiteral("Submitting the exact review shown…");
			return;
		}
		complete(command_kind::fail_submit);
		Pending.reset();
		answer(aRequest, application::review_submission_publication::definitely_not_published);
		Status = QStringLiteral("Review was not submitted. Refresh the pull request and try again.");
		end_attempt(core::review_submission_note::not_published, core::review_submission_refusal{ .Check = core::review_submission_refusal_check::workflow, .Reason = core::review_submission_refusal_reason::admission_refused });
		RetryOffered = true;
	}

	void review_submission_workflow::next_review()
	{
		if (Unresolved.empty()) {
			new_draft();
		} else {
			restore(Unresolved.front());
		}
	}

	void review_submission_workflow::settle(const application::review_submission_result& aResult, std::optional<core::review_submission_draft>& aConfirmed, core::review_finish_transition& aTransition)
	{
		// [[BPR-1816]]. Where this answer leaves the reviewer, decided by
		// the core before anything changes; only the first answer is the
		// Submit's own.
		const auto published = aResult.Publication == application::review_submission_publication::published
			&& aResult.Receipt && application::valid(*aResult.Receipt, *Pending);
		const auto answered = published ? core::review_finish_answer::published
			: aResult.Publication == application::review_submission_publication::definitely_not_published
			? core::review_finish_answer::not_published
			: core::review_finish_answer::unknown;
		aTransition         = finish(*Pending, answered);
		SubmittedKey        = std::nullopt;
		if (published) {
			const auto submitted = *Pending;
			Unknown.reset();
			complete(command_kind::complete_submit);
			std::erase_if(Unresolved, [this](const auto& aRequest) { return aRequest.IdempotencyKey == Pending->IdempotencyKey; });
			Pending.reset();
			answer(submitted, application::review_submission_publication::published);
			// [[BPR-2457]]. GitHub took this review's file comments.
			if (FileCommentAnswerObserved && core::route_review_submission(submitted.Proposal.Comments) == core::review_submission_route::pending_review) {
				FileCommentAnswerObserved(submitted, true);
			}
			if (PublicationObserved) {
				PublicationObserved();
			}
			// [[BPR-1345]] v003. Confirmed: the page closes and the window
			// says so (owner, finish-page v002: "once the review is
			// submitted I just want it to close and return to the PR
			// instead"). The next review starts at once, so the page never
			// shows a submitted one or asks for New review.
			aConfirmed = Draft;
			end_attempt(core::review_submission_note::published);
			next_review();
		} else if (aResult.Publication == application::review_submission_publication::definitely_not_published) {
			const auto refused = *Pending;
			Unknown.reset();
			complete(command_kind::fail_submit);
			// [[BPR-1715]]. The review carries what is pending now, not
			// the revisions the refused attempt held: those come back as
			// its answer releases them, and only then can Submit hold them.
			apply_review_comments();
			std::erase_if(Unresolved, [&refused](const auto& aRequest) { return aRequest.IdempotencyKey == refused.IdempotencyKey; });
			Pending.reset();
			// [[BPR-2263]]. Never "check them" for a cause outside the review.
			Status                 = refused.Proposal.Comments.empty() ? QStringLiteral("Review was not published. Your summary is retained.")
				: aResult.Failure == application::review_mutation_failure::refused_by_server
				? QStringLiteral("Review was not published. Your summary and its pending comments are kept; check them and submit again.")
				: QStringLiteral("Review was not published. Your summary and its pending comments are kept. Copy diagnostics says why.");
			const auto failureText = refused.LiveBinding ? qt::github_cli_publication_failure_text(aResult.Failure,
																								   QString::fromStdString(refused.LiveBinding->ActingIdentity.Login), QString::fromStdString(std::string{ refused.LiveBinding->Target.Hostname.value() }))
														 : QString{ };
			if (!failureText.isEmpty()) {
				Status = failureText;
			}
			// [[BPR-2263]]. A refusal before sending says, in the core's one
			// sentence, what happened and what the reviewer can do. GitHub
			// CLI's own sign-in words still name the account and host.
			if (aResult.Refused && failureText.isEmpty()) {
				Status = QString::fromStdString(core::sentence(*aResult.Refused, { .Comments = refused.Proposal.Comments, .Rereading = Rereading }));
			}
			Rereading = false;
			// [[BPR-1715]]. Why GitHub refused it, as far as its answer
			// says. It names no comment, so neither does the page.
			if (aResult.Refusal == application::review_submission_refusal::unplaceable_line) {
				Status = QStringLiteral("Not published: GitHub refused this review because one of its comments is on a line GitHub can't place in the pull request's diff, such as a line outside the changes. GitHub doesn't say which. Your summary and comments are kept: delete or edit that comment, then submit again.");
			} else if (aResult.Refusal == application::review_submission_refusal::own_pull_request) {
				// [[BPR-1853]]. The author was not known when it was sent,
				// or GitHub knew better: say so, and what still works.
				const auto verdict = refused.Proposal.Disposition == core::review_disposition::request_changes ? QStringLiteral("request changes on") : QStringLiteral("approve");
				Status             = QStringLiteral("Not published: GitHub doesn't let you %1 your own pull request. %2").arg(verdict, refused.Proposal.Comments.empty() ? QStringLiteral("Your summary is kept; submit it as a comment instead.") : QStringLiteral("Your summary and comments are kept; submit them as a comment instead."));
			} else if (aResult.Refusal == application::review_submission_refusal::review) {
				Status = QStringLiteral("Not published: GitHub refused this review. Your summary and comments are kept; check them and submit again.");
			} else if (aResult.Refusal == application::review_submission_refusal::file_comment) {
				// [[BPR-2457]]. The server takes no file comment in a review:
				// those comments are held, each with Post on file on its own.
				Status = QStringLiteral("Not published: this GitHub server doesn't take a comment on a file in a review. Nothing was posted, and your summary and comments are kept. Post each file comment on its own, then submit the review.");
			}
			// [[RFC-BPR-0105]]. Ended unsent because it waited too long to start.
			const auto expired = Attempt && Attempt->Key == refused.IdempotencyKey && Attempt->Expired && aResult.Failure == application::review_mutation_failure::cancelled;
			if (expired) {
				Status = QStringLiteral("Not published. Still waiting for %1. Your review is kept.").arg(waiting_words(Attempt->Waiting));
			}
			end_attempt(expired ? core::review_submission_note::wait_expired : core::review_submission_note::not_published, aResult.Refused, application::operation_failure_of(aResult.Failure));
			RetryOffered = true;
			answer(refused, application::review_submission_publication::definitely_not_published);
			if (aResult.Refusal == application::review_submission_refusal::unplaceable_line && UnplaceableRefusalObserved) {
				UnplaceableRefusalObserved(refused);
			}
			if (aResult.Refusal == application::review_submission_refusal::file_comment && FileCommentAnswerObserved) {
				FileCommentAnswerObserved(refused, false);
			}
		} else {
			// [[BPR-1475]]. Not reread: Check status is how an unknown outcome
			// is settled, and a read accepted while it runs can replace the
			// authority it runs under. Once it finds the review published,
			// that answer rereads.
			Status = QStringLiteral("Review status is unknown. Check status to reconcile this attempt; do not submit it again.");
			// [[BPR-1541]]. Each answer replaces the reason.
			Unknown = aResult.Unknown;
			end_attempt(core::review_submission_note::outcome_unknown, aResult.Refused);
		}
	}

	void review_submission_workflow::publish(const application::review_submission_host_terminal& aTerminal)
	{
		auto confirmed  = std::optional<core::review_submission_draft>{ };
		auto transition = core::review_finish_transition::keep_review;
		if (Closing || !Context || aTerminal.Context != *Context) {
			// Retired hosts can finish, but cannot inspect or replace the current draft.
			// [[RFC-BPR-0105]]. Except the answer for the submission still on
			// screen: GitHub's answer ends it, never discarded while the page
			// says it is being submitted.
			const auto* result = std::get_if<application::review_submission_result>(&aTerminal.Outcome);
			if (!Closing && result && Pending && result->Request == *Pending && Draft && Draft->State == draft_state::submitting && !Recovering) {
				note(core::operation_action::review_submit_drop, core::review_submission_note::retired, std::chrono::steady_clock::now());
				settle(*result, confirmed, transition);
				present();
				if (confirmed) {
					Editor.confirm_submitted(*confirmed, transition == core::review_finish_transition::keep_review ? core::review_finish_transition::return_to_pull_request : transition);
				}
			} else if (result) {
				note(core::operation_action::review_submit_drop, core::review_submission_note::retired, std::chrono::steady_clock::now());
			}
			start_selection();
			return;
		}
		Context.reset();
		// [[BPR-1345]]. A held draft's submission, looked up by its key: none
		// admitted means none sent; an admitted one is reconciled, read only.
		if (const auto* lookup = std::get_if<application::review_submission_lookup>(&aTerminal.Outcome)) {
			LookupKey.reset();
			if (!lookup->Request) {
				// Unread: asked again when the drafts are next presented.
				std::erase(LookedUp, lookup->Key);
			} else if (!*lookup->Request) {
				if (Answer) {
					Answer(lookup->Key, application::review_submission_publication::definitely_not_published, std::nullopt);
				}
			} else if (Host) {
				Recovering = **lookup->Request;
				Context    = Host->reconcile(*Recovering);
				if (!Context) {
					Recovering.reset();
				}
			}
			if (!Context) {
				next_lookup();
			}
			present();
			return;
		}
		if (const auto* result = std::get_if<application::review_submission_result>(&aTerminal.Outcome); result != nullptr && Recovering) {
			const auto recovered = std::exchange(Recovering, std::nullopt);
			if (result->Request == *recovered
				&& (result->Publication != application::review_submission_publication::published || (result->Receipt && application::valid(*result->Receipt, *recovered)))) {
				answer(*recovered, result->Publication);
				if (result->Publication == application::review_submission_publication::published && PublicationObserved) {
					PublicationObserved();
				}
			}
			next_lookup();
			present();
			return;
		}
		if (const auto* discovery = std::get_if<application::review_submission_discovery>(&aTerminal.Outcome)) {
			Ready       = discovery->has_value();
			KeptUnknown = aTerminal.Unknown;
			if (Pending && !Unknown) {
				if (const auto kept = KeptUnknown.find(Pending->IdempotencyKey); kept != KeptUnknown.end()) {
					Unknown = kept->second;
				}
			}
			if (!Ready) {
				Status = QStringLiteral("Review recovery is unavailable. Refresh the pull request to try again.");
			} else {
				Unresolved = **discovery;
				if (Pending) {
					reconcile();
				} else if (!Unresolved.empty()) {
					restore(Unresolved.front());
					reconcile();
				} else if (!Draft || Draft->State == draft_state::submitted || Draft->State == draft_state::discarded
						   || (Draft->State == draft_state::drafting && Draft->Body.empty() && DraftBinding != std::optional{ Current->Binding })) {
					// [[BPR-1345]] v003. A finished review is never shown again.
					// [[BPR-1715]]. Nor is one frozen on an earlier revision
					// that keeps no summary: the review goes on at the current
					// revision, with its comments. [[BPR-1778]]. A chosen
					// verdict is not words to keep: each verdict button chooses
					// itself again. Approve that GitHub refused left Approve
					// chosen, and a new revision then froze every verdict until
					// the application restarted.
					new_draft();
				} else {
					// A finished review never takes the next one's comments.
					apply_review_comments();
				}
			}
		} else if (const auto* result = std::get_if<application::review_submission_result>(&aTerminal.Outcome)) {
			if (!Pending || !Draft || result->Request.Proposal.Draft != Draft->Id
				|| result->Request.Proposal.Attempt != Draft->Attempt || result->Request != *Pending) {
				// [[RFC-BPR-0105]]. Not this page's submission: said in the
				// log, and a submission still shown is checked rather than
				// left saying it is being submitted.
				note(core::operation_action::review_submit_drop, core::review_submission_note::superseded, std::chrono::steady_clock::now());
				if (Pending && Draft && Draft->State == draft_state::submitting) {
					reconcile();
				}
				present();
				return;
			}
			// [[BPR-2263]]. A refusal the application owns is repaired and
			// the same review sent again once, with no second Submit.
			if (repair(*result)) {
				present();
				return;
			}
			settle(*result, confirmed, transition);
		}
		if (!Context) {
			next_lookup();
		}
		present();
		if (confirmed) {
			// A published answer never keeps the page.
			Editor.confirm_submitted(*confirmed, transition == core::review_finish_transition::keep_review ? core::review_finish_transition::return_to_pull_request : transition);
		}
	}
}

namespace bpr::app {
	review_tour_publication_workflow::review_tour_publication_workflow(application::effect_executor& aEffects, application::decision_executor& aDecisions, qt::review_tour_editor& aEditor, grant_factory aIssueGrant, review_submission_workflow::publication_admission aAdmitPublication, receipt_sink aReceiptSink, std::shared_ptr<application::diagnostic_log_port> aLog)
		: Log{ std::move(aLog) }
		, Effects{ aEffects }
		, Decisions{ aDecisions }
		, Editor{ aEditor }
		, IssueGrant{ std::move(aIssueGrant) }
		, AdmitPublication{ std::move(aAdmitPublication) }
		, ReceiptSink{ std::move(aReceiptSink) }
	{ }
	void review_tour_publication_workflow::invalidate()
	{
		if (Host) {
			Host->shutdown();
			Retired.push_back(std::move(Host));
		}
		std::erase_if(Retired, [](const auto& aHost) { return aHost->is_quiescent(); });
		Context.reset();
		Binding.reset();
		Plan.reset();
		Record.reset();
		Ready      = false;
		Previewed  = false;
		Publishing = false;
		Attempted  = false;
		Progress.reset();
		Refusal.reset();
		LastFailure.reset();
		Leftover.reset();
		Settling.reset();
		LeftoverAttempt.reset();
		Form.clear();
		KeepOneReview.clear();
		AnchorFiles.clear();
		DestinationFacts.reset();
		AnchorHead          = { };
		DestinationsChecked = false;
		Status              = "Publication authority changed. Refresh and prepare a new preview.";
		present();
	}
	void review_tour_publication_workflow::adopt(application::review_submission_live_binding aBinding, application::workbench_pull_request_authority aAuthority, application::review_submission_provider_factory aFactory, std::string aDescription, bool aQualified, application::insights_review_capture aInsights)
	{
		if (Closing) {
			return;
		}
		aAuthority.Snapshot              = { };
		aAuthority.PullRequestGeneration = { };
		if (Binding == aBinding && Authority == aAuthority && Host) {
			Description = std::move(aDescription);
			// [[BPR-2265]]. The same tour target over the window's newest
			// factory: no factory from before a reread is kept.
			Host->renew(std::move(aFactory));
			return;
		}
		invalidate();
		Binding     = std::move(aBinding);
		Authority   = aAuthority;
		Description = std::move(aDescription);
		Qualified   = aQualified;
		Generation  = core::request_generation{ Generation.value() + 1 };
		Host        = std::make_unique<application::review_submission_application_host>(std::move(aFactory), *Binding, Authority.ApplicationSession, Generation, Effects, Decisions, *this, std::move(aInsights), Log);
		Context     = Host->discover_tours();
		Status      = "Checking saved publication state. No writes are scheduled.";
		present();
	}
	void review_tour_publication_workflow::observe(const application::tour_presentation& aDraft)
	{
		// [[BPR-1501]]. Only a change of the observed draft can stale the plan.
		// The first draft a window loads, and a repeated projection of the same
		// revision, change nothing, whether they arrive before or after a
		// restart's discovery adopts the captured plan.
		const bool changed             = Draft.Draft && aDraft.Draft && (Draft.Draft->Owner != aDraft.Draft->Owner || Draft.Draft->Revision != aDraft.Draft->Revision);
		Draft                          = aDraft;
		const auto publishedEntity     = Record && Record->Published ? (Record->Plan.Update ? Record->Plan.Update->Remote->Entity : (Record->Index ? Record->Index->NodeId : Record->Review->NodeId)) : std::string{ };
		const bool observedPublication = aDraft.Draft && aDraft.Draft->Remote && !publishedEntity.empty() && aDraft.Draft->Remote->Entity == publishedEntity;
		if (Plan && changed && !observedPublication && (Plan->Owner != aDraft.Draft->Owner || Plan->Generation != aDraft.Draft->Revision)) {
			if (Context && Host) {
				Host->cancel(*Context);
			}
			Previewed = false;
			if (!Record && !Context) {
				Plan.reset();
			}
			Status = "Draft changed. Prepare a fresh preview before publishing or resuming the captured plan.";
		}
		present();
	}
	void review_tour_publication_workflow::observe_anchors(core::git_commit_oid aHead, std::vector<core::tour_anchor_file> aFiles)
	{
		AnchorHead          = aHead;
		AnchorFiles         = std::move(aFiles);
		DestinationsChecked = true;
		present();
	}
	auto review_tour_publication_workflow::file_comment_edit(const core::review_tour& aTour, core::tour_stop_id aId) const -> std::optional<core::tour_command>
	{
		if (!DestinationFacts || DestinationFacts->Owner != aTour.Owner || DestinationFacts->Draft != aTour.Id || DestinationFacts->Revision != aTour.Revision || DestinationFacts->Head != aTour.ObservedHead.value_or(aTour.Head) || AnchorHead != DestinationFacts->Head || aTour.Remote || aTour.ReadOnly) {
			return { };
		}
		const auto found = std::ranges::find(aTour.Stops, aId, &core::tour_stop::Id);
		if (found == aTour.Stops.end() || found->FileCommentRequested) {
			return { };
		}
		const auto observed = tour_operation_observation(aTour, *found, false, Qualified, DestinationFacts->Observations);
		return core::prepare_tour_file_comment(aTour, aId, observed, AnchorFiles);
	}
	void review_tour_publication_workflow::prepare()
	{
		application::record_tour_publication(Log.get(), core::tour_publication_stage::preview, Plan ? &*Plan : nullptr, nullptr, true);
		if (!Ready || !Binding || !Host || Context || !Draft.Draft) {
			application::record_tour_publication(Log.get(), core::tour_publication_stage::preview, Plan ? &*Plan : nullptr, nullptr, false, core::operation_failure::unavailable);
			return;
		}
		if (Draft.Refusal != core::tour_refusal::none || Draft.Conflict) {
			application::record_tour_publication(Log.get(), core::tour_publication_stage::preview, Plan ? &*Plan : nullptr, nullptr, false, core::operation_failure::conflict);
			Previewed = false;
			Status    = "Resolve the refused edit or saved-copy conflict before previewing publication.";
			present();
			return;
		}
		if (Record && Record->Published && State == application::staged_publication_state::published) {
			Record.reset();
			Plan.reset();
		}
		if (Record) {
			application::record_tour_publication(Log.get(), core::tour_publication_stage::preview, &Record->Plan);
			Plan      = Record->Plan;
			Previewed = true;
			Status    = "Previewing the captured publication. Resume only continues this exact text and destinations.";
			present();
			return;
		}
		const bool factsCurrent = DestinationFacts && DestinationFacts->Owner == Draft.Draft->Owner && DestinationFacts->Draft == Draft.Draft->Id && DestinationFacts->Revision == Draft.Draft->Revision && DestinationFacts->Head == Draft.Draft->ObservedHead.value_or(Draft.Draft->Head);
		const bool needsFacts   = std::ranges::any_of(Draft.Draft->Stops, [&](const auto& aStop) {
			if (Draft.Draft->Remote && !core::needs_tour_destination(aStop)) {
				return false;
			}
			const auto observation = tour_operation_observation(*Draft.Draft, aStop, false, Qualified, { });
			return core::plan_tour_stop_repair(*Draft.Draft, aStop, observation, AnchorFiles).Problem == core::tour_destination_problem::off_hunk;
		});
		if (!factsCurrent && needsFacts) {
			Context   = Host->observe_tour_destinations(*Draft.Draft);
			Previewed = false;
			Status    = "Checking exact destination operations. No comments are sent.";
			present();
			return;
		}
		Attempted = false;
		LastFailure.reset();
		// [[BPR-2680]]. A fresh preview forgets the unsent review a Publish
		// found: the next Publish reads GitHub again.
		Leftover.reset();
		LeftoverAttempt.reset();
		// [[BPR-1992]]. The plan chooses the form: one review, a mixed tour or
		// compatibility comments, the first that carries every stop.
		const auto prepared = choose_tour_plan(*Draft.Draft, *Binding, Qualified, AnchorHead == Draft.Draft->ObservedHead.value_or(Draft.Draft->Head) ? std::span<const core::tour_anchor_file>{ AnchorFiles } : std::span<const core::tour_anchor_file>{ }, factsCurrent ? std::span<const core::tour_destination_observation>{ DestinationFacts->Observations } : std::span<const core::tour_destination_observation>{ });
		DestinationsChecked = true;
		Plan                = prepared.Plan;
		Form                = prepared.Form;
		KeepOneReview       = prepared.KeepOneReview;
		Refusal             = prepared.Refusal;
		Previewed           = Plan.has_value();
		if (Plan) {
			State = application::staged_publication_state::ready;
		}
		application::record_tour_publication(Log.get(), core::tour_publication_stage::preview, Plan ? &*Plan : nullptr, nullptr, false, Plan ? core::operation_failure::none : core::operation_failure::invalid_input);
		Status = prepared.Status;
		present();
	}

	void review_tour_publication_workflow::dispatch(qt::tour_editor_action aAction)
	{
		using action = qt::tour_editor_action;
		if (Closing || !Host) {
			application::record_tour_publication(Log.get(), aAction == action::preview_publication ? core::tour_publication_stage::preview : core::tour_publication_stage::admission, Plan ? &*Plan : nullptr, nullptr, false, core::operation_failure::unavailable);
			return;
		}
		if (aAction == action::stop_publication) {
			application::record_tour_publication(Log.get(), core::tour_publication_stage::stop, Plan ? &*Plan : nullptr, nullptr, false, core::operation_failure::cancelled);
			if (Context) {
				Host->cancel(*Context);
			}
			Status          = Settling ? "Stopping." : "Stopping. Confirmed receipts are retained; check status before Resume.";
			SettlingStopped = Settling.has_value();
			Previewed       = false;
			present();
			return;
		}
		if (aAction == action::submit_pending_review || aAction == action::discard_pending_review) {
			settle_leftover(aAction == action::submit_pending_review ? core::leftover_review_choice::submit : core::leftover_review_choice::discard);
			return;
		}
		if (aAction == action::preview_publication) {
			prepare();
			return;
		}
		// [[BPR-1992]]. Resume from a stopped publication's banner or head
		// previews the captured plan first; only that exact plan resumes.
		if (aAction == action::resume_publication && Record && !Previewed && !Context) {
			prepare();
		}
		if (Context || !Plan) {
			application::record_tour_publication(Log.get(), core::tour_publication_stage::admission, Plan ? &*Plan : nullptr, nullptr, false, Context ? core::operation_failure::busy : core::operation_failure::invalid_input);
			return;
		}
		if (aAction == action::reconcile_publication) {
			Context = Host->reconcile_tour(*Plan);
			Status  = "Checking exact saved identities. No writes are scheduled.";
			present();
			return;
		}
		if (aAction != action::publish_publication && aAction != action::resume_publication) {
			return;
		}
		if (!Previewed || *Plan->Submission.LiveBinding != *Binding) {
			application::record_tour_publication(Log.get(), core::tour_publication_stage::admission, &*Plan, nullptr, false, core::operation_failure::preview_stale);
			return;
		}
		if (!Record && (!Draft.Draft || Plan->Generation != Draft.Draft->Revision)) {
			application::record_tour_publication(Log.get(), core::tour_publication_stage::admission, &*Plan, nullptr, false, core::operation_failure::preview_stale);
			return;
		}
		if (Record && (State == application::staged_publication_state::outcome_unknown || State == application::staged_publication_state::conflict || State == application::staged_publication_state::published)) {
			const auto result = application::staged_publication_result{ State, Record };
			application::record_tour_publication(Log.get(), core::tour_publication_stage::admission, &*Plan, &result);
			return;
		}
		send_publication();
	}
	void review_tour_publication_workflow::send_publication()
	{
		if (AdmitPublication) {
			const auto admission = AdmitPublication(*Binding);
			if (!admission) {
				application::record_tour_publication(Log.get(), core::tour_publication_stage::admission, &*Plan, nullptr, false, application::operation_failure_of(admission.error()));
				Status = qt::github_cli_publication_failure_text(admission.error(), QString::fromStdString(Binding->ActingIdentity.Login), QString::fromStdString(std::string{ Binding->Target.Hostname.value() }), Record.has_value()).toStdString();
				if (Status.empty()) {
					Status = "Publication refused: the current account or pull request changed. Your draft is kept.";
				}
				present();
				return;
			}
		}
		const auto grant = IssueGrant ? IssueGrant(Authority.ApplicationSession, Generation, *Plan) : application::review_submission_execution_grant{ };
		Context          = Host->publish_tour(*Plan, grant);
		Previewed        = false;
		Progress.reset();
		LastFailure.reset();
		// [[BPR-1782]]. From the press until GitHub answers, Publish reads as
		// working and names what the captured plan sends.
		Publishing = Context.has_value();
		Attempted  = false;
		Status     = Context ? "Stop keeps what GitHub already has. Nothing will be sent twice." : "Publication authority is unavailable. Prepare a new preview.";
		present();
	}
	void review_tour_publication_workflow::settle_leftover(const core::leftover_review_choice aChoice)
	{
		// Only for the review the banner shows, over the plan whose Publish
		// found it: nothing of the tour is on GitHub, and nothing is running.
		if (Context || !Plan || Record || !Leftover || !Binding || State != application::staged_publication_state::conflict || *Plan->Submission.LiveBinding != *Binding) {
			return;
		}
		const auto offers = core::decide_leftover_review(Leftover->Holds, LeftoverAttempt).Offers;
		if (std::ranges::find(offers, aChoice == core::leftover_review_choice::submit ? core::leftover_review_offer::submit : core::leftover_review_offer::discard) == offers.end()) {
			return;
		}
		if (AdmitPublication) {
			if (const auto admission = AdmitPublication(*Binding); !admission) {
				Status = qt::github_cli_publication_failure_text(admission.error(), QString::fromStdString(Binding->ActingIdentity.Login), QString::fromStdString(std::string{ Binding->Target.Hostname.value() }), false).toStdString();
				if (Status.empty()) {
					Status = "Refused: the current account or pull request changed. Your draft is kept.";
				}
				LeftoverAttempt = core::leftover_review_attempt{ aChoice, core::leftover_review_outcome::unavailable };
				present();
				return;
			}
		}
		const auto grant = IssueGrant ? IssueGrant(Authority.ApplicationSession, Generation, *Plan) : application::review_submission_execution_grant{ };
		Context          = Host->settle_leftover_review(*Plan, *Leftover, aChoice, grant);
		if (!Context) {
			LeftoverAttempt = core::leftover_review_attempt{ aChoice, core::leftover_review_outcome::unavailable };
			present();
			return;
		}
		Settling        = aChoice;
		SettlingStopped = false;
		Status          = core::leftover_review_working(aChoice).Status;
		present();
	}
	void review_tour_publication_workflow::publish(const application::review_submission_host_terminal& aTerminal)
	{
		std::erase_if(Retired, [](const auto& aHost) { return aHost->is_quiescent(); });
		if (Closing || !Context || aTerminal.Context != *Context) {
			return;
		}
		Context.reset();
		Progress.reset();
		const auto wasPublishing = std::exchange(Publishing, false);
		if (const auto* settled = std::get_if<application::staged_leftover_result>(&aTerminal.Outcome)) {
			// [[BPR-2680]]. The core says what follows: with the review out of
			// the way and the previewed plan still the tour's, the publication
			// goes on here, with no further press.
			Settling.reset();
			const auto attempt = core::leftover_review_attempt{ settled->Choice, settled->Outcome };
			const auto current = Plan && !Record && Binding && *Plan->Submission.LiveBinding == *Binding && Draft.Draft && Plan->Generation == Draft.Draft->Revision;
			// A Stop that came too late for the review still stops the tour.
			const auto stopped = std::exchange(SettlingStopped, false);
			const auto step    = core::decide_leftover_outcome(attempt, stopped ? core::leftover_publication::stopped : current ? core::leftover_publication::current
																																: core::leftover_publication::changed);
			Status             = step.Status;
			using outcome      = core::leftover_review_outcome;
			if (settled->Outcome == outcome::submitted || settled->Outcome == outcome::discarded || settled->Outcome == outcome::gone) {
				Leftover.reset();
				LeftoverAttempt.reset();
				State     = application::staged_publication_state::ready;
				Attempted = false;
				LastFailure.reset();
				if (step.Publish) {
					send_publication();
					return;
				}
			} else {
				LeftoverAttempt = attempt;
				if (settled->Review) {
					Leftover = settled->Review;
				}
			}
			present();
			return;
		}
		if (const auto* facts = std::get_if<application::tour_destination_observations>(&aTerminal.Outcome)) {
			if (*facts && Draft.Draft && (*facts)->Owner == Draft.Draft->Owner && (*facts)->Draft == Draft.Draft->Id && (*facts)->Revision == Draft.Draft->Revision && (*facts)->Head == Draft.Draft->ObservedHead.value_or(Draft.Draft->Head)) {
				DestinationFacts = **facts;
				prepare();
			} else {
				Status = "Destination facts changed or are unavailable. Preview again; your draft is kept.";
				present();
			}
			return;
		}
		if (const auto* discovered = std::get_if<application::staged_review_discovery>(&aTerminal.Outcome)) {
			Ready = discovered->has_value();
			if (!Ready) {
				Status = "Saved publication state is unavailable. Local preparation remains available.";
				present();
				return;
			}
			if (discovered->value().size() > 1) {
				Ready  = false;
				Status = "Multiple saved publications require reconciliation before starting another tour.";
				present();
				return;
			}
			if (!discovered->value().empty()) {
				Plan    = discovered->value().front();
				Context = Host->reconcile_tour(*Plan);
				Status  = "Reconciling the captured publication. Resume requires a fresh preview.";
			} else {
				Status = "Saved locally. Prepare a publication preview.";
			}
		} else if (const auto* result = std::get_if<application::staged_publication_result>(&aTerminal.Outcome)) {
			const auto preflightRefusal = !result->Record && result->Failure
				&& (result->Diagnosis || *result->Failure == application::review_mutation_failure::credential_unavailable
					|| *result->Failure == application::review_mutation_failure::credential_tool_failed
					|| *result->Failure == application::review_mutation_failure::cancelled);
			const auto retainedOutcome = !result->Record && result->Failure && Record
				&& (preflightRefusal || State == application::staged_publication_state::outcome_unknown || Record->Published);
			if (result->Record || !result->Failure) {
				Record = result->Record;
			}
			LastFailure = result->Failure ? std::optional{ *result } : std::nullopt;
			Leftover    = result->State == application::staged_publication_state::conflict ? result->Leftover : std::nullopt;
			LeftoverAttempt.reset();
			if (Record && Record->Published && ReceiptSink) {
				ReceiptSink(*Record);
			}
			if (!retainedOutcome) {
				State = result->State;
			}
			Previewed   = false;
			Attempted   = Attempted || wasPublishing;
			using state = application::staged_publication_state;
			if (Record && Record->Published && State != state::published) {
				Status = "Tour published; description update needs attention. The tour will not be posted again.";
			} else {
				switch (State) {
				case state::published:
					Status = Plan && Plan->Mixed ? "Published: one COMMENT review and the previewed standalone comments, with verified tour links." : Plan && Plan->Compatibility ? "Published as compatibility comments. All returned links are wired."
																																												  : "Published: one COMMENT review with verified tour links.";
					break;
				case state::ready:           Status = "Prepared locally. Preview the captured plan before Resume."; break;
				case state::staged:          Status = "Staged on GitHub (visible to you). Preview the captured plan before Resume."; break;
				case state::partial:         Status = "Partially published tour. Completed identities are retained. Preview before Resume."; break;
				case state::outcome_unknown: Status = "Outcome unknown. Check publication status; no write will be repeated blindly."; break;
				case state::conflict:
					// [[BPR-2676]]. A review of the account's own, pending on
					// GitHub before anything was sent, is said for what it is;
					// [[BPR-2680]], in the core's words, which lead with what
					// to do about it.
					Status = Leftover ? core::decide_leftover_review(Leftover->Holds).Title
									  : "GitHub no longer matches what this publication recorded: a review, a comment, the account or the pull request's head changed meanwhile. Nothing more is sent. Check status reads what is there.";
					break;
				case state::description_attention: Status = "Tour published; description update needs attention."; break;
				case state::unavailable:           Status = "Publication is unavailable. The private draft is retained."; break;
				}
			}
			auto explanation   = *result;
			explanation.State  = State;
			explanation.Record = Record;
			if (const auto detail = tour_publication_failure_text(explanation); !detail.empty()) {
				Status = detail;
			}
			// [[BPR-1992]]. "Does not support" is said only of a tour no form can
			// carry, before anything is sent; a refused write keeps the tour's words.
			if (result->Failure && *result->Failure != application::review_mutation_failure::unsupported && Binding && State != state::outcome_unknown && !(Record && Record->Published)) {
				const auto status = qt::github_cli_publication_failure_text(*result->Failure, QString::fromStdString(Binding->ActingIdentity.Login), QString::fromStdString(std::string{ Binding->Target.Hostname.value() }), Record.has_value());
				if (!status.isEmpty()) {
					Status = status.toStdString();
				}
			}
		}
		present();
	}
	auto review_tour_publication_workflow::presentation() const -> application::tour_publication_presentation
	{
		application::tour_publication_presentation view{ .Status = Status };
		if (DestinationsChecked && Draft.Draft && !Draft.Draft->Remote && !Context) {
			auto observations = std::vector<core::tour_destination_observation>{ };
			for (const auto& stop : Draft.Draft->Stops) {
				const auto source = core::publication_source(stop);
				observations.push_back(source ? tour_operation_observation(*Draft.Draft, stop, false, Qualified, DestinationFacts && DestinationFacts->Owner == Draft.Draft->Owner && DestinationFacts->Draft == Draft.Draft->Id && DestinationFacts->Revision == Draft.Draft->Revision && DestinationFacts->Head == Draft.Draft->ObservedHead.value_or(Draft.Draft->Head) ? std::span<const core::tour_destination_observation>{ DestinationFacts->Observations } : std::span<const core::tour_destination_observation>{ }) : core::tour_destination_observation{ });
			}
			view.Repairs = core::tour_destination_repairs(*Draft.Draft, observations, AnchorHead == Draft.Draft->ObservedHead.value_or(Draft.Draft->Head) ? std::span<const core::tour_anchor_file>{ AnchorFiles } : std::span<const core::tour_anchor_file>{ });
		}
		if (Plan) {
			view.Markdown = tour_plan_markdown(*Plan);
			if (Record) {
				const auto bodies = application::staged_final_bodies(*Record);
				if (bodies) {
					view.Markdown += "\n\n### Observed index\n\n" + bodies->first;
				}
			}
		}
		view.Publish = Ready && Previewed && Plan && !Record && !Context;
		view.Resume  = Ready && Previewed && Record && !Context && (State == application::staged_publication_state::ready || State == application::staged_publication_state::staged || State == application::staged_publication_state::partial || State == application::staged_publication_state::description_attention);
		// [[BPR-2680]]. Beside the unsent review's banner Check status has
		// nothing to read: no step of the tour was sent.
		view.Reconcile = Plan.has_value() && !Context && !(Leftover && !Record && State == application::staged_publication_state::conflict);
		view.Stop      = Context.has_value();
		using phase    = application::tour_publication_phase;
		if (Context && Settling && Plan) {
			view.Phase   = phase::clearing;
			view.Working = core::leftover_review_working(*Settling).Title;
		} else if (Context && Publishing && Plan) {
			view.Phase = phase::publishing;
		} else if (Record && Record->Published && State == application::staged_publication_state::published) {
			view.Phase = phase::published;
			view.Link  = application::staged_published_link(*Record);
		} else if (Record) {
			view.Phase = phase::stopped;
		} else if ((Attempted && !Context) || Refusal) {
			view.Phase = phase::attention;
		}
		view.Form          = Plan && !Record ? Form : std::string{ };
		view.KeepOneReview = Plan && !Record ? KeepOneReview : decltype(KeepOneReview){ };
		present_steps(view);
		return view;
	}
	void review_tour_publication_workflow::progressed(const application::review_submission_host_context& aContext, const application::staged_publication_record& aRecord)
	{
		if (Closing || !Context || aContext != *Context || !Publishing) {
			return;
		}
		Progress = aRecord;
		present();
	}
	void review_tour_publication_workflow::present_steps(application::tour_publication_presentation& aView) const
	{
		using phase            = application::tour_publication_phase;
		using step_state       = application::tour_step_state;
		using remedy           = application::tour_publication_remedy;
		const auto* const plan = Record && !(Context && Publishing) ? &Record->Plan : Plan ? &*Plan
																						   : nullptr;
		if (aView.Phase == phase::attention && Refusal) {
			aView.Banner = Refusal;
		}
		if (plan == nullptr) {
			return;
		}
		const auto labels    = application::staged_publication_stages(*plan);
		const auto total     = labels.size();
		const auto confirmed = std::min(total, Progress ? application::staged_publication_confirmed(*Progress) : Record ? application::staged_publication_confirmed(*Record)
																														: std::size_t{ 0U });
		const auto unknown   = State == application::staged_publication_state::outcome_unknown || (Record && Record->PossiblyTransmitted);
		aView.Total          = total;
		aView.Step           = aView.Phase == phase::published ? total : std::min(confirmed + 1U, total);
		const auto failed    = aView.Phase == phase::stopped && LastFailure.has_value() && !unknown;
		for (std::size_t i = 0U; i < total; ++i) {
			auto row = application::tour_publication_step_view{ .Label = labels[i] };
			switch (aView.Phase) {
			case phase::publishing:
				row.State = i < confirmed ? step_state::sent : i == confirmed ? step_state::sending
																			  : step_state::waiting;
				break;
			case phase::published: row.State = step_state::sent; break;
			case phase::stopped:
				row.State = i < confirmed ? step_state::sent : i == confirmed && failed ? step_state::failed
																						: step_state::not_sent;
				break;
			case phase::attention: row.State = step_state::not_sent; break;
			case phase::clearing:
			case phase::idle:
				row.State = step_state::waiting;
				break;
			}
			if (row.State == step_state::failed && LastFailure && LastFailure->Failure) {
				row.Reason = tour_step_failure_reason(*LastFailure);
			}
			aView.Steps.push_back(std::move(row));
		}
		// Consecutive sent links read as one row: "Links for stops 1 to 7".
		const auto linked = [](const application::tour_publication_step_view& aRow) { return aRow.State == step_state::sent && aRow.Label.starts_with("Links for stop "); };
		for (std::size_t i = 0U; i < aView.Steps.size(); ++i) {
			auto end = i;
			while (end < aView.Steps.size() && linked(aView.Steps[end])) {
				++end;
			}
			if (end > i + 1U) {
				auto numbers = std::vector<std::size_t>{ };
				for (auto k = i; k < end; ++k) {
					numbers.push_back(static_cast<std::size_t>(std::stoull(aView.Steps[k].Label.substr(std::string_view{ "Links for stop " }.size()))));
				}
				std::ranges::sort(numbers);
				aView.Steps[i].Label = "Links for " + application::staged_stop_list(numbers);
				aView.Steps.erase(aView.Steps.begin() + static_cast<std::ptrdiff_t>(i) + 1, aView.Steps.begin() + static_cast<std::ptrdiff_t>(end));
			}
		}
		if (aView.Phase == phase::stopped && confirmed < total) {
			const auto step   = confirmed + 1U;
			auto       label  = labels[confirmed];
			auto       banner = application::tour_publication_banner{ .Title = "Publishing stopped at step " + std::to_string(step) + " of " + std::to_string(total) };
			if (!label.empty() && label[0] >= 'A' && label[0] <= 'Z' && !label.starts_with("Stop") && !label.starts_with("Links") && !label.starts_with("Submit")) {
				label[0] = static_cast<char>(label[0] - 'A' + 'a');
			}
			banner.Why = "Step " + std::to_string(step) + ", " + label + ", " + (LastFailure ? tour_step_failure_clause(*LastFailure) : std::string{ "was not sent" }) + ".";
			if (unknown) {
				banner.Why += " Whether it reached GitHub is not known.";
			}
			const auto words = [](const std::size_t aCount) { return aCount == 1U ? std::string{ "One step" } : std::to_string(aCount) + " steps"; };
			banner.OnGitHub  = confirmed == 0U ? std::string{ "Nothing is on GitHub yet." } : words(confirmed) + (confirmed == 1U ? " is" : " are") + " on GitHub and stay" + (confirmed == 1U ? "s" : "") + " there.";
			banner.OnGitHub += " " + words(total - confirmed) + (total - confirmed == 1U ? " is" : " are") + " not sent" + (unknown ? ", unless the last one reached GitHub; Check status finds out." : ".");
			banner.Actions = unknown || State == application::staged_publication_state::conflict ? std::vector{ remedy::check_status } : std::vector{ remedy::resume, remedy::check_status };
			aView.Banner   = std::move(banner);
		} else if (aView.Phase == phase::attention && !aView.Banner) {
			// Nothing was sent: a refusal before the first write, or a pending
			// review on GitHub that this publication may not adopt.
			const auto conflict = State == application::staged_publication_state::conflict;
			if (conflict && Leftover) {
				// [[BPR-2680]]. What to do, what each choice does, and the
				// question Discard asks, all as the core words them.
				aView.Banner = application::tour_leftover_banner(core::decide_leftover_review(Leftover->Holds, LeftoverAttempt), core::plan_leftover_discard_question(Leftover->Holds));
			} else {
				aView.Banner = application::tour_publication_banner{ .Title = "Not published", .Why = Status, .OnGitHub = "Nothing was sent. Your draft is kept.", .Actions = { conflict ? remedy::check_status : remedy::preview_again } };
			}
		}
	}
	void review_tour_publication_workflow::present()
	{
		Editor.present_publication(presentation());
	}
	void review_tour_publication_workflow::shutdown()
	{
		Closing = true;
		if (Host) {
			Host->shutdown();
		}
		for (auto& h : Retired) {
			h->shutdown();
		}
	}
	auto review_tour_publication_workflow::is_quiescent() const -> bool
	{
		return (!Host || Host->is_quiescent()) && std::ranges::all_of(Retired, [](const auto& aHost) { return aHost->is_quiescent(); });
	}
	conversation_reply_workflow::conversation_reply_workflow(application::effect_executor& aEffects, application::decision_executor& aDecisions, qt::workbench_window& aWindow, grant_factory aGrant, review_submission_workflow::publication_admission aAdmit, std::function<void()> aPublished)
		: Effects{ aEffects }
		, Decisions{ aDecisions }
		, Window{ aWindow }
		, IssueGrant{ std::move(aGrant) }
		, Admit{ std::move(aAdmit) }
		, Published{ std::move(aPublished) }
	{ }
	void conversation_reply_workflow::invalidate()
	{
		if (Host) {
			Host->shutdown();
			Retired.push_back(std::move(Host));
		}
		std::erase_if(Retired, [](const auto& aHost) { return aHost->is_quiescent(); });
		Binding.reset();
		Context.reset();
		Plans.clear();
		Records.clear();
		Desired.reset();
		PendingEdits.clear();
		ComposerOpen = false;
		Saving.reset();
		SendText.reset();
		Ready   = false;
		Sending = false;
		Failed  = false;
		Window.present_conversation_reply(std::nullopt);
	}
	void conversation_reply_workflow::shutdown()
	{
		Closing = true;
		SendText.reset();
		ComposerOpen = false;
		if (Sending && Host) {
			Host->shutdown();
		}
		pump();
		if (!Context) {
			invalidate();
		}
	}
	auto conversation_reply_workflow::is_quiescent() const -> bool
	{
		return (!Host || Host->is_quiescent()) && std::ranges::all_of(Retired, [](const auto& aHost) { return aHost->is_quiescent(); });
	}
	void conversation_reply_workflow::adopt(application::review_submission_live_binding aBinding, application::workbench_pull_request_authority aAuthority, core::bpr_profile_id aProfile, application::review_submission_provider_factory aFactory, application::insights_review_capture aInsights)
	{
		aAuthority.Snapshot              = { };
		aAuthority.PullRequestGeneration = { };
		if (Closing) {
			return;
		}
		if (Binding == aBinding && Authority == aAuthority && Host) {
			// [[BPR-2265]]. The same reply target over the window's newest
			// factory: no factory from before a reread is kept.
			Host->renew(std::move(aFactory));
			return;
		}
		invalidate();
		Binding    = std::move(aBinding);
		Authority  = aAuthority;
		Profile    = aProfile;
		Generation = core::request_generation{ Generation.value() + 1 };
		Host       = std::make_unique<application::review_submission_application_host>(std::move(aFactory), *Binding, Authority.ApplicationSession, Generation, Effects, Decisions, *this, std::move(aInsights));
		Context    = Host->discover_conversation_replies();
		Status     = QStringLiteral("Loading saved replies.");
	}
	namespace {
		/// [[BPR-1781]]. A new comment on the pull request is not a reply and
		/// is not quoted; its saved status says what Send does with it.
		[[nodiscard]] auto saved_status(const std::string& aConversation) -> QString
		{
			return aConversation == core::new_pull_request_comment ? QStringLiteral("Saved locally. Comment posts it to the pull request.")
																   : QStringLiteral("Saved locally. Send posts a quoted comment to the pull request.");
		}
	}

	void conversation_reply_workflow::dispatch(const core::conversation_reply_action aAction, core::conversation_reply_draft aDraft)
	{
		if (Closing || !Host || !Binding || !core::valid(aDraft)) {
			return;
		}
		if (aAction == core::conversation_reply_action::close) {
			ComposerOpen = false;
			SendText.reset();
			pump();
			Window.present_conversation_reply(std::nullopt);
			return;
		}
		if (Sending) {
			return;
		}
		// [[BPR-2541]]. Text typed while the saved replies are still being read
		// is kept in the reply, to be saved once they are: before, the edit was
		// dropped and the reply's first presentation after the read replaced
		// what the reviewer had typed with the empty text it opened with.
		if (!Ready && aAction != core::conversation_reply_action::open && aAction != core::conversation_reply_action::edit) {
			return;
		}
		if (aAction == core::conversation_reply_action::open) {
			ComposerOpen = true;
			SendText.reset();
			if (const auto saved = Plans.find(aDraft.Conversation); saved != Plans.end()) {
				aDraft = saved->second.ReplyDraft;
			}
			if (const auto pending = PendingEdits.find(aDraft.Conversation); pending != PendingEdits.end()) {
				aDraft = pending->second;
			}
			Desired = std::move(aDraft);
			if (Ready && !Context && Plans.contains(Desired->Conversation) && !Records.contains(Desired->Conversation)) {
				Context = Host->reconcile_tour(Plans.at(Desired->Conversation));
			}
			Failed = false;
			Status = saved_status(Desired->Conversation);
		} else if (Desired && Desired->Conversation == aDraft.Conversation) {
			if (aAction == core::conversation_reply_action::edit) {
				Desired->Text = std::move(aDraft.Text);
				SendText.reset();
				Failed = false;
			}
			if (aAction == core::conversation_reply_action::send && core::conversation_reply_can_send(*Desired)) {
				SendText = Desired->Text;
				Failed   = false;
			}
		}
		if (Desired && Ready) {
			PendingEdits[Desired->Conversation] = *Desired;
		}
		pump();
		present();
	}
	void conversation_reply_workflow::pump()
	{
		if (!Ready || !Host || Context || Failed) {
			return;
		}
		for (const auto& [identity, draft] : PendingEdits) {
			const auto at     = Plans.find(identity);
			const auto frozen = Records.find(identity);
			if (frozen != Records.end() && !frozen->second.Drafting) {
				continue;
			}
			if (at != Plans.end() && at->second.ReplyDraft == draft) {
				continue;
			}
			application::staged_review_plan plan;
			if (at != Plans.end()) {
				plan = at->second;
				++plan.Generation;
			} else {
				plan.ConversationReply                 = true;
				plan.Compatibility                     = true;
				plan.Generation                        = 1;
				plan.Owner                             = { Profile, Authority.Host, Authority.HostAuthority, Authority.Account, Authority.Repository, Authority.PullRequest };
				plan.Submission.Proposal.Draft         = core::review_submission_draft_id{ 1 };
				plan.Submission.Proposal.Target        = Binding->Target.Semantic;
				plan.Submission.Proposal.ActingAccount = Binding->ActingIdentity.Account;
				plan.Submission.Proposal.Disposition   = core::review_disposition::comment;
				plan.Submission.LiveBinding            = *Binding;
				plan.Submission.IdempotencyKey         = "conversation-" + QUuid::createUuid().toString(QUuid::WithoutBraces).toStdString();
			}
			plan.ReplyDraft                  = draft;
			plan.Submission.Proposal.Body    = *core::render_conversation_reply(draft);
			plan.Submission.Proposal.Attempt = core::review_submission_attempt_id{ plan.Generation };
			Saving                           = plan;
			Context                          = Host->save_conversation_reply(plan);
			Status                           = QStringLiteral("Saving reply locally…");
			if (!Context) {
				Failed = true;
				Status = QStringLiteral("Reply could not be saved. Your text is kept; press Send to retry.");
			}
			return;
		}
		if (!Desired) {
			return;
		}
		const auto at = Plans.find(Desired->Conversation);
		if (!SendText || *SendText != Desired->Text || at == Plans.end()) {
			return;
		}
		const auto& plan = at->second;
		if (plan.ReplyDraft != *Desired || plan.Submission.LiveBinding != Binding) {
			Status = QStringLiteral("The pull request changed. Your reply is kept; refresh before sending.");
			Failed = true;
			return;
		}
		if (Admit) {
			const auto admitted = Admit(*Binding);
			if (!admitted) {
				Status = QStringLiteral("Reply not sent: %1. Your draft is kept.").arg(QString::fromUtf8(application::name(admitted.error())));
				Failed = true;
				return;
			}
		}
		auto grant = IssueGrant ? IssueGrant(Authority.ApplicationSession, Generation, plan) : application::review_submission_execution_grant{ };
		Context    = Host->publish_tour(plan, std::move(grant));
		Sending    = Context.has_value();
		SendText.reset();
		Status = Sending ? QStringLiteral("Sending reply…") : QStringLiteral("Reply not sent. Check the connection and press Send to retry.");
	}
	void conversation_reply_workflow::present()
	{
		if (!Desired || !ComposerOpen) {
			return;
		}
		Window.present_conversation_reply(qt::thread_reply_presentation{ .Thread = Desired->Conversation, .Body = QString::fromStdString(Desired->Text), .Publishable = Ready && !Sending && core::conversation_reply_can_send(*Desired), .Editable = Ready && !Sending && (!Plans.contains(Desired->Conversation) || (Records.contains(Desired->Conversation) && Records.at(Desired->Conversation).Drafting)), .Notice = Status });
	}
	void conversation_reply_workflow::publish(const application::review_submission_host_terminal& aTerminal)
	{
		if (!Context || *Context != aTerminal.Context) {
			return;
		}
		Context.reset();
		if (const auto* discovery = std::get_if<application::staged_review_discovery>(&aTerminal.Outcome)) {
			Ready = discovery->has_value();
			if (*discovery) {
				for (const auto& plan : **discovery) {
					if (Plans.contains(plan.ReplyDraft.Conversation)) {
						Ready  = false;
						Status = QStringLiteral("More than one saved reply answers this comment. Open private recovery before sending.");
						break;
					}
					Plans.emplace(plan.ReplyDraft.Conversation, plan);
				}
			}
			if (!Ready) {
				Status = QStringLiteral("Saved replies are unavailable. Nothing will be sent.");
			} else if (Desired) {
				if (const auto saved = Plans.find(Desired->Conversation); saved != Plans.end()) {
					Desired = saved->second.ReplyDraft;
					Context = Host->reconcile_tour(saved->second);
					Status  = QStringLiteral("Checking the saved reply. Nothing will be sent.");
				} else {
					PendingEdits[Desired->Conversation] = *Desired;
				}
			}
		} else if (const auto* result = std::get_if<application::staged_publication_result>(&aTerminal.Outcome)) {
			if (result->Record) {
				const auto& row                           = *result->Record;
				Plans[row.Plan.ReplyDraft.Conversation]   = row.Plan;
				Records[row.Plan.ReplyDraft.Conversation] = row;
				if (const auto pending = PendingEdits.find(row.Plan.ReplyDraft.Conversation); pending != PendingEdits.end() && pending->second == row.Plan.ReplyDraft) {
					PendingEdits.erase(pending);
				}
			}
			if (Saving) {
				if (!result->Record || result->Record->Plan != *Saving || !result->Record->Drafting) {
					Failed = true;
					Status = QStringLiteral("Reply could not be saved. Your text is kept; press Send to retry.");
				} else {
					Status = saved_status(result->Record->Plan.ReplyDraft.Conversation);
				}
				Saving.reset();
			} else if (Sending) {
				Sending = false;
				if (result->State == application::staged_publication_state::published && result->Record) {
					const auto id = result->Record->Plan.ReplyDraft.Conversation;
					Plans.erase(id);
					Records.erase(id);
					Desired.reset();
					Window.present_conversation_reply(std::nullopt);
					Window.conversation_panel()->cards()->close_thread();
					if (Published) {
						Published();
					}
					return;
				}
				Failed = true;
				Status = result->State == application::staged_publication_state::outcome_unknown ? QStringLiteral("Send outcome is unknown. Your reply is kept; Send checks the existing attempt before retrying.") : QStringLiteral("Reply was not sent: %1. Your draft is kept; press Send to retry.").arg(result->Failure ? QString::fromUtf8(application::name(*result->Failure)) : QStringLiteral("publication refused"));
			}
		}
		pump();
		if (Closing && !Context) {
			invalidate();
			return;
		}
		present();
	}

}
