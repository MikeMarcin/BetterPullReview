/// \file
/// \brief RFC-BPR-0124 as amended by A8 ([[BPR-2112]]). The GitHub steps of
/// Push and post replies, through the pull request's own paths: the read until
/// GitHub's head is the commit pushed, each reply posted as the reply path
/// posts one (a draft reply published on its own, through the review mutation
/// host and its recovery journal), a resolution as Resolve makes it, a review
/// request as People makes it, and a read before resuming.
///
/// \details Replies reach GitHub one by one, each an ordinary reply in its
/// conversation (`draft_standing::reply`: "sent on its own, never in a
/// review"); the implementation records this, as RFC-BPR-0124 asks. A reply
/// whose words are not those the press authorized is refused, so an edit
/// after the press needs a new press. A lost answer is said as unknown; the
/// window reads GitHub before sending anything again.

#include "github_application/window_composition.hpp"

#include "bpr/application/pull_request_overview.hpp"
#include "bpr/core/conversation_reactions.hpp"
#include "bpr/core/feedback_replies.hpp"
#include "bpr/core/feedback_response.hpp"
#include "review_mutation_execution_authority.hpp"

#include <QTimer>
#include <algorithm>
#include <chrono>
#include <memory>
#include <string>
#include <utility>

namespace bpr::app {
	namespace {
		using answer = qt::workbench_window::feedback_response_answer;

		[[nodiscard]] auto waiting_for_replies(const std::optional<core::feedback_response_record>& aPlan) -> bool
		{
			return aPlan && std::ranges::any_of(aPlan->Steps, [](const core::response_step& aStep) {
					   return aStep.Kind == core::response_step_kind::reply && aStep.State == core::response_step_state::waiting;
				   });
		}

		/// How many reads the observation waits through for GitHub's head.
		constexpr auto response_rereads = std::uint32_t{ 6U };
		/// How many times a reply's draft is settled when a newer read takes
		/// the draft store's turn.
		constexpr auto response_settle_attempts = std::uint32_t{ 4U };
	} // namespace

	// A conversation is resolved on GitHub when the read says so, or when
	// GitHub answered this window's Resolve after that read (confirmed, not
	// still waiting): a read can land before the resolution it follows.
	auto github_application::implementation::resolved_on_github(const bool aRead, const std::string& aIdentity) const -> bool
	{
		const auto projected = core::project_thread_resolution(aRead, ConversationOverlay, aIdentity);
		return aRead || (projected.Resolved && !projected.Pending);
	}

	void github_application::implementation::bind_feedback_response()
	{
		Window->set_feedback_response_github({
			.Observe =
				[this](std::string aHead, answer aAnswer) {
					if (Closing || !WindowRead || !WindowRead->accepted_snapshot()) {
						aAnswer(core::response_outcome::failed, "the pull request is not read");
						return;
					}
					const auto& snapshot = *WindowRead->accepted_snapshot();
					const auto  replies  = waiting_for_replies(Window->feedback_response_shown());
					if (replies && PrivateReview && !SharedDrafts) {
						aAnswer(core::response_outcome::failed, "the replies cannot be restored in this window");
						return;
					}
					// A replacement, cancellation or terminal answer releases the
					// observation. Neither callback can complete a later press.
					auto completion     = std::make_shared<answer>(std::move(aAnswer));
					ResponseObservation = response_observation{
						.Head = std::move(aHead), .Asked = snapshot.Snapshot, .Answer = [completion](core::response_outcome aResult, std::string aWhy) {
							(*completion)(aResult, std::move(aWhy));
						}
					};
					// [[BPR-2575]]. A push changes the private draft owner. Its
					// restore moves each unsent thread reply to a fresh id. Only
					// that transaction can identify the approved revision again.
					if (replies && PrivateReview && SharedDrafts) {
						const auto authority = SharedDrafts->authority();
						const auto request   = std::weak_ptr<answer>{ completion };
						PrivateReview->on_restore([this, authority, request](core::git_commit_oid aRestored, std::span<const core::thread_reply_carry> aCarried, bool aAccepted) {
							if (request.expired() || Closing || !ResponseObservation || core::canonical_hex(aRestored).view() != ResponseObservation->Head) {
								return;
							}
							auto expected                = authority;
							expected.Target.ExpectedHead = aRestored;
							if (!aAccepted || !SharedDrafts || SharedDrafts->authority() != expected || ReadDrafts.lock() != SharedDrafts) {
								auto failed = std::move(ResponseObservation->Answer);
								ResponseObservation.reset();
								failed(core::response_outcome::failed, "the replies on the pushed commit could not be restored");
								return;
							}
							Window->follow_feedback_replies(ResponseObservation->Head, aCarried);
							observe_feedback_response();
						});
						// An unavailable private review can finish without a
						// restore. Bound that wait and never answer a later press.
						QTimer::singleShot(std::chrono::seconds{ 90 }, Window.get(), [this, request] {
							if (!request.expired() && !Closing && ResponseObservation) {
								auto failed = std::move(ResponseObservation->Answer);
								ResponseObservation.reset();
								failed(core::response_outcome::failed, "the replies on the pushed commit are not ready");
							}
						});
					}
					reread_after_publication();
				},
			.Reply = [this](core::response_step aStep, std::string aText, answer aAnswer) { post_response_reply(std::move(aStep), std::move(aText), std::move(aAnswer)); },
			.Resolve =
				[this](const std::string& aThread, answer aAnswer) {
					const auto identity = "review-thread:" + aThread;
					// Resolved as read, or as GitHub answered this window's
					// Resolve since: nothing is asked again.
					if (const auto* const thread = accepted_thread(identity); thread != nullptr && resolved_on_github(thread->Resolved, identity)) {
						aAnswer(core::response_outcome::done, { });
						return;
					}
					ResponseResolutions.insert_or_assign(aThread, std::move(aAnswer));
					// As the conversation's own Resolve asks: supported when
					// this window's connection resolves threads, as its card
					// offers it (an unknown capability is refused before
					// GitHub is asked).
					const auto resolves = ReviewMutationHost != nullptr && ReviewMutationHost->capabilities().ResolvesThreads;
					resolve_review_thread({ .Identity   = identity,
											.Resolve    = true,
											.Resolved   = false,
											.Capability = resolves ? core::github_capability_state::supported : core::github_capability_state::unknown });
					// Refused before GitHub was asked: said at once.
					if (!core::resolution_in_flight(ConversationOverlay, identity)) {
						if (const auto found = ResponseResolutions.find(aThread); found != ResponseResolutions.end()) {
							auto refused = std::move(found->second);
							ResponseResolutions.erase(found);
							refused(core::response_outcome::failed, "GitHub was not asked to resolve it from this window");
						}
					}
				},
			.Request = [this](const std::string& aLogin, answer aAnswer) { request_for_response(aLogin, std::move(aAnswer)); },
			.Read =
				[this](const core::feedback_response_record& aRecord, std::function<void(std::optional<core::response_observed>)> aRead) {
					if (Closing || !WindowRead || !WindowRead->accepted_snapshot()) {
						aRead(std::nullopt);
						return;
					}
					ResponseReads.push_back({ aRecord, std::move(aRead), WindowRead->accepted_snapshot()->Snapshot });
					reread_after_publication();
				},
		});
	}

	/// Each accepted read: an observation waiting for GitHub's head, and a
	/// read before resuming, are answered from it.
	void github_application::implementation::observe_feedback_response()
	{
		if (Closing || !WindowRead || !WindowRead->accepted_snapshot()) {
			return;
		}
		const auto& snapshot = *WindowRead->accepted_snapshot();
		if (ResponseObservation && ResponseObservation->Asked != std::optional{ snapshot.Snapshot }) {
			if (std::string{ snapshot.PullRequest.HeadOid.value() } == ResponseObservation->Head) {
				if (PrivateReview && waiting_for_replies(Window->feedback_response_shown())
					&& (!SharedDrafts || ReadDrafts.lock() != SharedDrafts || core::canonical_hex(SharedDrafts->authority().Target.ExpectedHead).view() != ResponseObservation->Head)) {
					return;
				}
				auto done = std::move(ResponseObservation->Answer);
				ResponseObservation.reset();
				done(core::response_outcome::done, { });
			} else if (++ResponseObservation->Rereads < response_rereads) {
				ResponseObservation->Asked = snapshot.Snapshot;
				reread_after_publication();
			} else {
				auto failed = std::move(ResponseObservation->Answer);
				ResponseObservation.reset();
				failed(core::response_outcome::failed, "GitHub does not show the commit pushed; nothing was posted");
			}
		}
		if (!ResponseReads.empty()) {
			const auto reading = draft_state_reading_now();
			auto       reads   = std::exchange(ResponseReads, { });
			const auto threads = feedback_threads_now();
			for (auto& pending : reads) {
				if (pending.Asked == snapshot.Snapshot) {
					ResponseReads.push_back(std::move(pending));
					continue;
				}
				if (!reading || snapshot.ReviewThreadsAvailability != application::github_collection_availability::available) {
					pending.Answer(std::nullopt);
					continue;
				}
				const auto& record       = pending.Record;
				auto        observed     = core::response_observed{ };
				observed.PullRequestHead = std::string{ snapshot.PullRequest.HeadOid.value() };
				observed.Requested       = application::requested_reviewer_logins(snapshot);
				for (const auto& thread : threads) {
					if (resolved_on_github(thread.Resolved, "review-thread:" + thread.Id)) {
						observed.Resolved.push_back(thread.Id);
					}
				}
				// Only an indeterminate attempt can have lost its answer. The
				// new comment settles that attempt, never a later draft edit.
				for (const auto& step : record.Steps) {
					if (!core::observed_response_reply(step, threads, reading->Viewer, record.Made)) {
						continue;
					}
					observed.Replied.push_back(step.Subject);
					const auto draft  = core::review_draft_id{ step.Draft };
					const auto held   = SharedDrafts ? SharedDrafts->read(DraftConsumer, draft) : application::shared_draft_result{ };
					const auto posted = core::response_reply_text(step.Text, step.Fixed, record.Made);
					if (!held.Accepted || held.Accepted->Draft.ReplyToThread != step.Thread || held.Accepted->Draft.Body != posted) {
						continue;
					}
					// An optional suffix edit, begin_publish, and (after a
					// lost answer) fail_publish each advance by one.
					const auto revision = step.Revision + (posted != step.Text ? 1U : 0U) + (held.Accepted->Draft.State == core::review_draft_state::drafting ? 2U : 1U);
					settle_response_draft(draft, revision, true, response_settle_attempts);
				}
				pending.Answer(std::move(observed));
			}
		}
	}

	// A reply's draft settled as GitHub answered: published (a reply posted,
	// or one the read found on GitHub whose answer was lost, so it is never
	// sent again), or an unsent draft again. A newer read can take the draft
	// store's turn first (the change then answers false); it is asked again,
	// a bounded number of times.
	void github_application::implementation::settle_response_draft(const core::review_draft_id aDraft, const std::uint64_t aRevision, const bool aPublished, const std::uint32_t aAttempts)
	{
		const auto held = !Closing && SharedDrafts ? SharedDrafts->read(DraftConsumer, aDraft) : application::shared_draft_result{ };
		if (!held.Accepted || held.Accepted->Revision != aRevision || aAttempts == 0U) {
			return;
		}
		const auto state = held.Accepted->Draft.State;
		// Unsent and asked to publish: begun first, completed on the next turn.
		const auto begin = aPublished && state == core::review_draft_state::drafting;
		if (state != core::review_draft_state::publishing && !begin) {
			return;
		}
		auto command             = core::revisioned_review_draft_command{ };
		command.Command          = core::review_draft_command{ .Id   = aDraft,
															   .Kind = begin    ? core::review_draft_command_kind::begin_publish
																   : aPublished ? core::review_draft_command_kind::complete_publish
																				: core::review_draft_command_kind::fail_publish };
		command.ExpectedRevision = held.Accepted->Revision;
		command.Scope            = held.Accepted->Scope;
		change_review_drafts({ std::move(command) }, [this, aDraft, aRevision, aPublished, aAttempts, begin](const bool aChanged) {
			if (!aChanged || begin) {
				settle_response_draft(aDraft, aRevision + (aChanged ? 1U : 0U), aPublished, aAttempts - 1U);
			}
		});
	}

	void github_application::implementation::post_response_reply(core::response_step aStep, std::string aText, answer aAnswer)
	{
		if (Closing || !SharedDrafts || ResponseReply) {
			aAnswer(core::response_outcome::failed, "another reply is being posted");
			return;
		}
		const auto draft = core::review_draft_id{ aStep.Draft };
		const auto read  = SharedDrafts->read(DraftConsumer, draft);
		if (!read.Accepted || read.Accepted->Draft.State != core::review_draft_state::drafting || !read.Accepted->Draft.ReplyToThread
			|| *read.Accepted->Draft.ReplyToThread != aStep.Thread) {
			aAnswer(core::response_outcome::failed, "the reply is no longer an unsent draft");
			return;
		}
		// Only the words the press authorized, with the commit it added.
		const auto& body = read.Accepted->Draft.Body;
		if ((body != aStep.Text && body != aText) || aStep.Revision != read.Accepted->Revision || !core::response_thread_current(aStep, feedback_threads_now())) {
			aAnswer(core::response_outcome::failed, "the reply changed since you pressed");
			return;
		}
		ResponseReply = response_reply_pending{ .Draft = draft, .Step = std::move(aStep), .Text = aText, .Revision = read.Accepted->Revision + (body != aText ? 1U : 0U), .Answer = std::move(aAnswer) };
		auto commands = std::vector<core::revisioned_review_draft_command>{ };
		if (body != aText) {
			auto edit             = core::revisioned_review_draft_command{ };
			edit.Command          = core::review_draft_command{ .Id = draft, .Kind = core::review_draft_command_kind::edit, .Body = aText };
			edit.ExpectedRevision = read.Accepted->Revision;
			edit.Scope            = read.Accepted->Scope;
			commands.push_back(std::move(edit));
		}
		const auto send = [this, draft](const bool aSaved) {
			if (!aSaved) {
				if (ResponseReply) {
					auto failed = std::move(ResponseReply->Answer);
					ResponseReply.reset();
					failed(core::response_outcome::failed, "the reply could not be saved for posting");
				}
				return;
			}
			send_response_reply(draft);
		};
		if (commands.empty()) {
			send(true);
		} else {
			change_review_drafts(std::move(commands), send);
		}
	}

	void github_application::implementation::send_response_reply(const core::review_draft_id aDraft)
	{
		const auto fail = [this](const core::response_outcome aOutcome, std::string aWhy) {
			if (ResponseReply) {
				auto failed = std::move(ResponseReply->Answer);
				ResponseReply.reset();
				failed(aOutcome, std::move(aWhy));
			}
		};
		if (Closing || !SharedDrafts || !ResponseReply || ReviewMutationHost == nullptr || !InlineReviewBinding) {
			fail(core::response_outcome::failed, "this window cannot post to GitHub now");
			return;
		}
		const auto read = SharedDrafts->read(DraftConsumer, aDraft);
		if (!read.Accepted || read.Accepted->Revision != ResponseReply->Revision || read.Accepted->Draft.Body != ResponseReply->Text) {
			fail(core::response_outcome::failed, "the reply is no longer an unsent draft");
			return;
		}
		auto begin             = core::revisioned_review_draft_command{ };
		begin.Command          = core::review_draft_command{ .Id = aDraft, .Kind = core::review_draft_command_kind::begin_publish };
		begin.ExpectedRevision = read.Accepted->Revision;
		begin.Scope            = read.Accepted->Scope;
		change_review_drafts({ std::move(begin) }, [this, aDraft, fail](const bool aBegun) {
			if (!aBegun || Closing || !ResponseReply) {
				fail(core::response_outcome::failed, "the reply could not be marked for posting");
				return;
			}
			++ResponseReply->Revision;
			const auto publishing = SharedDrafts->read(DraftConsumer, aDraft);
			// Not sent after all: the draft is an unsent reply again.
			const auto abandon = [this, aDraft, fail](std::string aWhy) {
				settle_response_draft(aDraft, ResponseReply->Revision, false, response_settle_attempts);
				fail(core::response_outcome::failed, std::move(aWhy));
			};
			if (!publishing.Accepted || publishing.Accepted->Revision != ResponseReply->Revision || publishing.Accepted->Draft.Body != ResponseReply->Text || publishing.Accepted->Draft.ReplyToThread != ResponseReply->Step.Thread || !core::response_thread_current(ResponseReply->Step, feedback_threads_now())) {
				abandon("the conversation or reply changed since you pressed");
				return;
			}
			auto       proposal  = core::propose_publication(publishing.Accepted->Draft, core::review_disposition::comment);
			auto       thread    = thread_reply_binding_of(ResponseReply->Step.Thread, true);
			const auto admission = admit_cli_publication(InlineReviewBinding->Target, InlineReviewBinding->ActingIdentity);
			if (!proposal || !thread || !admission) {
				abandon(!thread ? "the conversation is not in the pull request as read" : "GitHub cannot be written to from this window");
				return;
			}
			// RFC-BPR-0123 AC06. The commit a reply names is on the branch GitHub has.
			if (WindowRead && WindowRead->accepted_snapshot()) {
				const auto& snapshot = *WindowRead->accepted_snapshot();
				auto        branch   = std::vector<std::string>{ };
				for (const auto& commit : snapshot.Commits) {
					branch.emplace_back(commit.Oid.value());
				}
				branch.emplace_back(snapshot.PullRequest.HeadOid.value());
				if (const auto refusal = core::reply_commit_refusal(core::check_reply_commits(publishing.Accepted->Draft.Body, branch, branch), snapshot.PullRequest.HeadRef)) {
					abandon(*refusal);
					return;
				}
			}
			auto       request = application::review_mutation_publication_request{ .Proposal = std::move(*proposal), .Acknowledged = true, .ThreadReply = std::move(thread) };
			const auto context = publish_review_request(std::move(request));
			if (context.Request.value() == 0U) {
				abandon("GitHub could not be asked");
				return;
			}
			ResponseReply->Context = context;
		});
	}

	auto github_application::implementation::finish_response_reply(const application::review_mutation_terminal& aTerminal, const core::review_publication_outcome aOutcome) -> bool
	{
		if (!ResponseReply || ResponseReply->Context != std::optional{ aTerminal.Context }) {
			return false;
		}
		auto pending = std::move(*ResponseReply);
		ResponseReply.reset();
		const auto published = aTerminal.Result.has_value();
		const auto unknown   = !published && aOutcome == core::review_publication_outcome::indeterminate;
		// The draft is published, or back to an unsent draft: a lost answer
		// is read on GitHub before anything is sent again.
		settle_response_draft(pending.Draft, pending.Revision, published, response_settle_attempts);
		if (published) {
			reread_after_publication();
			pending.Answer(core::response_outcome::done, { });
		} else if (unknown) {
			pending.Answer(core::response_outcome::unknown, "GitHub's answer was lost");
		} else {
			pending.Answer(core::response_outcome::failed, std::string{ "GitHub refused the reply (" } + std::string{ application::name(aTerminal.Result.error()) } + ")");
		}
		return true;
	}

	void github_application::implementation::request_for_response(const std::string& aLogin, answer aAnswer)
	{
		if (Closing || ReviewMutationHost == nullptr || !ReviewMutationHost->capabilities().RequestsReviewers || !WindowRead || !WindowRead->accepted_snapshot()) {
			aAnswer(core::response_outcome::failed, "this connection cannot request reviews");
			return;
		}
		const auto& snapshot = *WindowRead->accepted_snapshot();
		const auto  review   = std::ranges::find_if(snapshot.Reviews, [&aLogin](const auto& aReview) { return aReview.Author && aReview.Author->Login == aLogin; });
		if (review == snapshot.Reviews.end()) {
			aAnswer(core::response_outcome::failed, "@" + aLogin + " has not reviewed this pull request");
			return;
		}
		auto request = application::review_reviewer_publication_request{
			.Operation = application::review_reviewer_operation::request,
			.User      = std::string{ review->Author->Actor.value() },
			.Login     = aLogin,
		};
		auto       grant   = review_mutation_gesture_grant(std::nullopt,
														   [&request](const core::application_session_id           aSession,
																	  const core::request_generation               aGeneration,
																	  application::review_mutation_target_binding  aTarget,
																	  application::review_mutation_acting_identity aActor) {
													   return application::detail::review_mutation_user_authority_issuer::issue_reviewer(aSession, aGeneration, std::move(aTarget),
																																		 std::move(aActor), request);
														   });
		const auto context = ReviewMutationHost->reviewers(std::move(request), std::move(grant));
		if (context.Request.value() == 0U) {
			aAnswer(core::response_outcome::failed, "GitHub could not be asked");
			return;
		}
		ResponseRequests.insert_or_assign(context.Request.value(), std::move(aAnswer));
	}
} // namespace bpr::app
