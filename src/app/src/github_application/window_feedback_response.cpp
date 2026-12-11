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
#include "bpr/core/feedback_replies.hpp"
#include "bpr/core/feedback_response.hpp"
#include "review_mutation_execution_authority.hpp"

#include <algorithm>
#include <string>
#include <utility>

namespace bpr::app {
	namespace {
		using answer = qt::workbench_window::feedback_response_answer;

		/// How many reads the observation waits through for GitHub's head.
		constexpr auto response_rereads = std::uint32_t{ 6U };
	} // namespace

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
					if (std::string{ snapshot.PullRequest.HeadOid.value() } == aHead) {
						aAnswer(core::response_outcome::done, { });
						return;
					}
					ResponseObservation = response_observation{ .Head = std::move(aHead), .Asked = snapshot.Snapshot, .Answer = std::move(aAnswer) };
					reread_after_publication();
				},
			.Reply = [this](core::response_step aStep, std::string aText, answer aAnswer) { post_response_reply(std::move(aStep), std::move(aText), std::move(aAnswer)); },
			.Resolve =
				[this](const std::string& aThread, answer aAnswer) {
					const auto identity = "review-thread:" + aThread;
					if (const auto* const thread = accepted_thread(identity); thread != nullptr && thread->Resolved) {
						aAnswer(core::response_outcome::done, { });
						return;
					}
					ResponseResolutions.insert_or_assign(aThread, std::move(aAnswer));
					resolve_review_thread({ .Identity = identity, .Resolve = true, .Resolved = false, .Capability = core::github_capability_state::unknown });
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
					ResponseReads.emplace_back(aRecord, std::move(aRead));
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
		// A reply GitHub has whose answer was lost is still an unsent draft
		// here: it is marked published, so it is never sent again.
		const auto retire = [this](const core::review_draft_id aDraft) {
			const auto held = SharedDrafts ? SharedDrafts->read(DraftConsumer, aDraft) : application::shared_draft_result{ };
			if (!held.Accepted || held.Accepted->Draft.State != core::review_draft_state::drafting) {
				return;
			}
			auto begin             = core::revisioned_review_draft_command{ };
			begin.Command          = core::review_draft_command{ .Id = aDraft, .Kind = core::review_draft_command_kind::begin_publish };
			begin.ExpectedRevision = held.Accepted->Revision;
			begin.Scope            = held.Accepted->Scope;
			change_review_drafts({ std::move(begin) }, [this, aDraft](const bool aBegun) {
				const auto publishing = aBegun && SharedDrafts ? SharedDrafts->read(DraftConsumer, aDraft) : application::shared_draft_result{ };
				if (!publishing.Accepted || publishing.Accepted->Draft.State != core::review_draft_state::publishing) {
					return;
				}
				auto done             = core::revisioned_review_draft_command{ };
				done.Command          = core::review_draft_command{ .Id = aDraft, .Kind = core::review_draft_command_kind::complete_publish };
				done.ExpectedRevision = publishing.Accepted->Revision;
				done.Scope            = publishing.Accepted->Scope;
				change_review_drafts({ std::move(done) }, [](bool) { });
			});
		};
		if (!ResponseReads.empty()) {
			const auto reading = draft_state_reading_now();
			auto       reads   = std::exchange(ResponseReads, { });
			for (auto& [record, read] : reads) {
				auto observed      = core::response_observed{ };
				observed.Requested = application::requested_reviewer_logins(snapshot);
				for (const auto& thread : feedback_threads_now()) {
					if (thread.Resolved) {
						observed.Resolved.push_back(thread.Id);
					}
				}
				// A reply is on GitHub when its conversation holds the
				// author's comment with the words the press posts.
				for (const auto& step : record.Steps) {
					if (step.Kind != core::response_step_kind::reply || !reading) {
						continue;
					}
					const auto* const thread = accepted_thread("review-thread:" + step.Thread);
					const auto        posted = core::response_reply_text(step.Text, step.Fixed, record.Made);
					if (thread != nullptr && std::ranges::any_of(thread->Comments, [&](const application::github_review_comment_record& aComment) {
							return aComment.Author && aComment.Author->Login == reading->Viewer && (aComment.Body == posted || aComment.Body == step.Text);
						})) {
						observed.Replied.push_back(step.Subject);
						retire(core::review_draft_id{ step.Draft });
					}
				}
				read(std::move(observed));
			}
		}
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
		if (body != aStep.Text && body != aText) {
			aAnswer(core::response_outcome::failed, "the reply changed since you pressed");
			return;
		}
		ResponseReply = response_reply_pending{ .Draft = draft, .Thread = aStep.Thread, .Text = aText, .Answer = std::move(aAnswer) };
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
		if (!read.Accepted) {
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
			const auto publishing = SharedDrafts->read(DraftConsumer, aDraft);
			// Not sent after all: the draft is an unsent reply again.
			const auto abandon = [this, aDraft, fail](std::string aWhy) {
				if (const auto again = SharedDrafts->read(DraftConsumer, aDraft); again.Accepted && again.Accepted->Draft.State == core::review_draft_state::publishing) {
					auto back             = core::revisioned_review_draft_command{ };
					back.Command          = core::review_draft_command{ .Id = aDraft, .Kind = core::review_draft_command_kind::fail_publish };
					back.ExpectedRevision = again.Accepted->Revision;
					back.Scope            = again.Accepted->Scope;
					change_review_drafts({ std::move(back) }, [](bool) { });
				}
				fail(core::response_outcome::failed, std::move(aWhy));
			};
			auto       proposal  = publishing.Accepted ? core::propose_publication(publishing.Accepted->Draft, core::review_disposition::comment) : std::nullopt;
			auto       thread    = thread_reply_binding_of(ResponseReply->Thread, true);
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
				fail(core::response_outcome::failed, "GitHub could not be asked");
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
		if (const auto read = SharedDrafts ? SharedDrafts->read(DraftConsumer, pending.Draft) : application::shared_draft_result{ }; read.Accepted) {
			auto settle             = core::revisioned_review_draft_command{ };
			settle.Command          = core::review_draft_command{ .Id = pending.Draft, .Kind = published ? core::review_draft_command_kind::complete_publish : core::review_draft_command_kind::fail_publish };
			settle.ExpectedRevision = read.Accepted->Revision;
			settle.Scope            = read.Accepted->Scope;
			change_review_drafts({ std::move(settle) }, [](bool) { });
		}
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
