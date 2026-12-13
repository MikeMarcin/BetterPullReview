/// \file
/// \brief RFC-BPR-0124 as amended by A8 ([[BPR-2112]]). Push and post
/// replies' GitHub steps through the composed application over the
/// `github-com` fixture: the window's own bound `feedback_response_github`
/// dispatch, the one its press calls, with replies drafted as Feedback drafts
/// them (`feedback_replies_drafted`).
///
/// \details The course asks, in turn: Observe for the head GitHub shows (done
/// at once) and for another head (read again, then failed); a reply whose
/// draft changed since the press (refused, GitHub not asked); a reply GitHub
/// refuses (failed, nothing written, the draft unsent again); a reply whose
/// answer is lost (unknown, GitHub has it); the read before resuming (finds
/// it, marks its draft published); a fixed item's reply (posted once, bound to
/// its thread, ending with the commit); Resolve; Re-request review, and one
/// for a login with no review; the last read; and Resolve again after it.

#include "github_application/fixture_course_support.hpp"

#if defined(BPR_BUILD_TESTING)
	#include "bpr/app/github_application.hpp"
	#include "bpr/application/github_window_read_host.hpp"
	#include "bpr/application/shared_draft_application_host.hpp"
	#include "bpr/application/workbench_application_host.hpp"
	#include "bpr/core/feedback_replies.hpp"
	#include "bpr/core/feedback_response.hpp"
	#include "bpr/qt/workbench_window.hpp"
	#include "github_application/window_composition.hpp"
	#include "github_application/window_probe_states.hpp"
	#include "github_application_fixture_access.hpp"
	#include "github_public_path_fixture.hpp"

	#include <QAction>
	#include <QStatusBar>
	#include <QTextStream>
	#include <algorithm>
	#include <chrono>
	#include <memory>
	#include <optional>
	#include <string>
	#include <string_view>
	#include <utility>
	#include <vector>
#endif

namespace bpr::app {
#if defined(BPR_BUILD_TESTING)
	auto detail::github_application_fixture_access::exercise_feedback_response(github_application& aApplication) -> detail::feedback_response_probe_result
	{
		using result               = detail::feedback_response_probe_result;
		using state_type           = feedback_response_probe_state;
		using phase                = state_type::phase;
		auto* const implementation = aApplication.Implementation.get();
		if (implementation == nullptr) {
			return result::failed;
		}
		if (!implementation->FeedbackResponseProbe.has_value()) {
			implementation->FeedbackResponseProbe.emplace();
		}
		auto& probe = *implementation->FeedbackResponseProbe;
		if (probe.Phase == phase::failed) {
			return result::failed;
		}
		if (probe.Phase == phase::passed) {
			return result::passed;
		}
		if (implementation->Fixture == nullptr || implementation->Window == nullptr || implementation->WorkbenchHost == nullptr || implementation->ReviewMutationHost == nullptr) {
			return result::pending;
		}
		auto* const window  = &*implementation->Window;
		auto&       fixture = *implementation->Fixture;
		const auto& steps   = window->feedback_response_github_bound();
		const auto  fail    = [&probe](const std::string_view aWhy) {
			probe.Diagnostic += " | phase=" + std::to_string(static_cast<int>(probe.Phase)) + " failed=" + std::string{ aWhy };
			probe.Phase = phase::failed;
			return result::failed;
		};
		const auto note = [&probe](const std::string& aFacts) { probe.Diagnostic += " | phase=" + std::to_string(static_cast<int>(probe.Phase)) + " " + aFacts; };
		const auto next = [&probe](const phase aNext) {
			enter_phase(probe.Phase, probe.Wait, aNext);
			probe.Asked = false;
			probe.Box   = std::make_shared<state_type::answers>();
		};
		// The phase waits on something it does not control: until its bound.
		const auto waiting = [&](const std::string& aFacts) {
			if (keep_waiting(aApplication, probe.Wait, "FEEDBACK_RESPONSE_PHASE_STALLED", [&](QTextStream& aStream) { aStream << "phase=" << static_cast<int>(probe.Phase) << ' ' << QString::fromStdString(aFacts); }, std::chrono::milliseconds{ 60'000 })) {
				return result::pending;
			}
			return fail("stalled: " + aFacts);
		};
		const auto answer = [box = probe.Box](const core::response_outcome aOutcome, std::string aWhy) {
			if (!box->Answer) {
				box->Answer = std::pair{ aOutcome, std::move(aWhy) };
			}
		};
		const auto read  = [box = probe.Box](std::optional<core::response_observed> aObserved) { box->Read = std::move(aObserved); };
		const auto ready = [&] {
			return window->github_refresh_action()->isEnabled() && window->github_status_text() == "Pull request ready." && implementation->WorkbenchHost->outstanding_requests() == 0U
				&& !implementation->PendingReviewMutation.has_value() && !implementation->PrivateDraftCommandPending && !implementation->PrivateDraftSelectionPending && implementation->PrivateDraftsReady;
		};
		const auto draftOf = [&](const std::string_view aThread) -> std::optional<core::revisioned_review_draft> {
			if (!implementation->SharedDrafts) {
				return std::nullopt;
			}
			for (auto& saved : implementation->SharedDrafts->recovery_snapshot()) {
				if (saved.Draft.ReplyToThread == std::optional<std::string>{ std::string{ aThread } }) {
					return saved;
				}
			}
			return std::nullopt;
		};
		const auto nowDraft = [&](const core::revisioned_review_draft& aDraft) -> std::optional<core::revisioned_review_draft> {
			if (!implementation->SharedDrafts) {
				return std::nullopt;
			}
			return implementation->SharedDrafts->read(implementation->DraftConsumer, aDraft.Draft.Id).Accepted;
		};
		const auto     stateName  = [](const std::optional<core::revisioned_review_draft>& aDraft) { return aDraft ? std::string{ core::name(aDraft->Draft.State) } : std::string{ "gone" }; };
		constexpr auto first      = std::string_view{ "PRRT_fixture_1" };
		constexpr auto third      = std::string_view{ "PRRT_fixture_3" };
		const auto     firstWords = std::string{ "Snapshot identity is kept across refreshes now; the read keys it by the snapshot." };
		const auto     thirdWords = std::string{ "The second current-head anchor is exact again." };
		const auto     stepOf     = [&](const core::revisioned_review_draft& aDraft, const std::string_view aThread, std::string aText, const bool aFixed) {
			return core::response_step{ .Kind     = core::response_step_kind::reply,
										.State    = core::response_step_state::running,
										.Subject  = "thread:" + std::string{ aThread },
										.Thread   = std::string{ aThread },
										.Draft    = aDraft.Draft.Id.value(),
										.Revision = aDraft.Revision,
										.Text     = std::move(aText),
										.Fixed    = aFixed,
										.Seen     = aThread == first ? probe.FirstSeen : probe.ThirdSeen };
		};
		const auto record = [&] {
			auto made  = core::feedback_response_record{ };
			made.Made  = probe.Head;
			made.Steps = { stepOf(*probe.First, first, firstWords, false), stepOf(*probe.Third, third, thirdWords, true) };
			for (auto& step : made.Steps) {
				step.Unknown = step.Thread == first || probe.Phase == phase::reading_all;
				step.State   = step.Unknown ? core::response_step_state::failed : core::response_step_state::not_run;
			}
			return made;
		};
		const auto contains  = [](const std::vector<std::string>& aList, const std::string_view aValue) { return std::ranges::find(aList, aValue) != aList.end(); };
		const auto mutations = [&] { return fixture.review_mutation_evidence(); };
		auto&      box       = *probe.Box;

		switch (probe.Phase) {
		case phase::awaiting_file: {
			const auto revealed = reveal_fixture_file(aApplication, "review.cpp");
			if (revealed == detail::fixture_file_reveal_result::failed) {
				return fail("file-not-revealed");
			}
			if (revealed != detail::fixture_file_reveal_result::shown) {
				return result::pending;
			}
			probe.Before = mutations();
			next(phase::drafting);
			return result::pending;
		}
		case phase::drafting: {
			if (!probe.Asked) {
				if (!ready() || !implementation->WindowRead || !implementation->WindowRead->accepted_snapshot()) {
					return waiting("ready=" + std::to_string(ready() ? 1 : 0));
				}
				probe.Head = std::string{ implementation->WindowRead->accepted_snapshot()->PullRequest.HeadOid.value() };
				// As Feedback's Draft replies answer arrives.
				window->feedback_replies_drafted({ core::feedback_drafted_reply{ .Item = "thread:" + std::string{ first }, .Thread = std::string{ first }, .Body = firstWords },
												   core::feedback_drafted_reply{ .Item = "thread:" + std::string{ third }, .Thread = std::string{ third }, .Body = thirdWords } });
				probe.Asked = true;
				return result::pending;
			}
			probe.First     = draftOf(first);
			probe.Third     = draftOf(third);
			const auto kept = probe.First && probe.Third && probe.First->Draft.Body == firstWords && probe.Third->Draft.Body == thirdWords
				&& probe.First->Draft.State == core::review_draft_state::drafting && probe.Third->Draft.State == core::review_draft_state::drafting;
			if (!kept) {
				return waiting("first=" + stateName(probe.First) + " third=" + stateName(probe.Third) + " private=" + std::to_string(implementation->PrivateReview ? 1 : 0) + " status=" + window->statusBar()->currentMessage().toStdString());
			}
			probe.Evidence.Drafted = mutations().Replies == probe.Before.Replies && mutations().Submissions == probe.Before.Submissions;
			for (const auto& thread : implementation->feedback_threads_now()) {
				if (!thread.Posts.empty() && (thread.Id == first || thread.Id == third)) {
					(thread.Id == first ? probe.FirstSeen : probe.ThirdSeen) = thread.Posts.back().Id;
				}
			}
			note("head=" + probe.Head + " drafts=" + std::to_string(probe.First->Draft.Id.value()) + "," + std::to_string(probe.Third->Draft.Id.value()) + " designated="
				 + (implementation->InlineReviewBinding ? std::string{ core::canonical_hex(implementation->InlineReviewBinding->Target.Semantic.ExpectedHead).view() } : std::string{ "-" })
				 + " written=" + (implementation->thread_reply_binding_of(first, true) ? std::string{ core::canonical_hex(implementation->thread_reply_binding_of(first, true)->OriginalCommit).view() } : std::string{ "-" }));
			next(phase::observing_head);
			return result::pending;
		}
		case phase::observing_head:
			if (!probe.Asked) {
				probe.Asked = true;
				steps.Observe(probe.Head, answer);
			}
			if (!box.Answer) {
				return waiting("observe");
			}
			if (box.Answer->first != core::response_outcome::done) {
				return fail("observe-head:" + box.Answer->second);
			}
			next(phase::observing_other);
			return result::pending;
		case phase::observing_other:
			if (!probe.Asked) {
				probe.Asked = true;
				steps.Observe(std::string(40U, '3'), answer);
			}
			if (!box.Answer) {
				return waiting("observe-other");
			}
			note("observe-other=" + box.Answer->second);
			probe.Evidence.Observed = box.Answer->first == core::response_outcome::failed && box.Answer->second.find("GitHub does not show the commit pushed") != std::string::npos
				&& mutations().Replies == probe.Before.Replies;
			next(phase::changed);
			return result::pending;
		case phase::changed:
			if (!probe.Asked) {
				probe.Asked  = true;
				probe.AtStep = mutations();
				// The press authorized other words than the draft holds now.
				steps.Reply(stepOf(*probe.First, first, "Words the press never saw.", false), "Words the press never saw.", answer);
			}
			if (!box.Answer) {
				return waiting("changed");
			}
			note("changed=" + box.Answer->second);
			probe.Evidence.Changed = box.Answer->first == core::response_outcome::failed && box.Answer->second == "the reply changed since you pressed"
				&& mutations().Submissions == probe.AtStep.Submissions && stateName(nowDraft(*probe.First)) == "drafting";
			next(phase::refusing);
			return result::pending;
		case phase::refusing: {
			if (!probe.Asked) {
				probe.Asked  = true;
				probe.AtStep = mutations();
				fixture.stage_reply_refusal();
				steps.Reply(stepOf(*probe.First, first, firstWords, false), firstWords, answer);
			}
			const auto now = nowDraft(*probe.First);
			if (!box.Answer || stateName(now) != "drafting" || !ready()) {
				return waiting("refusing answered=" + std::to_string(box.Answer ? 1 : 0) + " draft=" + stateName(now));
			}
			note("refused=" + box.Answer->second);
			probe.Evidence.Refused = box.Answer->first == core::response_outcome::failed && box.Answer->second.starts_with("GitHub refused the reply")
				&& mutations().Submissions == probe.AtStep.Submissions + 1U && mutations().Replies == probe.AtStep.Replies;
			next(phase::losing);
			return result::pending;
		}
		case phase::losing: {
			if (!probe.Asked) {
				probe.Asked  = true;
				probe.AtStep = mutations();
				probe.First  = nowDraft(*probe.First);
				fixture.stage_reply_answer_lost();
				steps.Reply(stepOf(*probe.First, first, firstWords, false), firstWords, answer);
			}
			const auto now = nowDraft(*probe.First);
			if (!box.Answer || stateName(now) != "drafting" || !ready()) {
				return waiting("losing answered=" + std::to_string(box.Answer ? 1 : 0) + " draft=" + stateName(now));
			}
			note("lost=" + std::string{ core::stable_name(box.Answer->first) } + ":" + box.Answer->second);
			probe.Evidence.Lost = box.Answer->first == core::response_outcome::unknown && mutations().Replies == probe.AtStep.Replies + 1U && mutations().LastReplyThread == first;

			next(phase::reading_first);
			return result::pending;
		}
		case phase::reading_first: {
			if (!probe.Asked) {
				probe.Asked  = true;
				probe.AtStep = mutations();
				steps.Read(record(), read);
			}
			const auto now = nowDraft(*probe.First);
			if (!box.Read || stateName(now) == "drafting" || stateName(now) == "publishing" || !ready()) {
				return waiting("reading-first read=" + std::to_string(box.Read ? 1 : 0) + " draft=" + stateName(now));
			}
			const auto& observed = *box.Read;
			note("read-first replied=" + std::to_string(observed ? observed->Replied.size() : 0U) + " draft=" + stateName(now));
			probe.Evidence.ReadFirst = observed && contains(observed->Replied, "thread:" + std::string{ first }) && !contains(observed->Replied, "thread:" + std::string{ third })
				&& stateName(now) == "published" && mutations().Replies == probe.AtStep.Replies && mutations().Submissions == probe.AtStep.Submissions;
			next(phase::posting);
			return result::pending;
		}
		case phase::posting: {
			const auto posted = core::response_reply_text(thirdWords, true, probe.Head);
			if (!probe.Asked) {
				probe.Asked  = true;
				probe.AtStep = mutations();
				probe.Third  = nowDraft(*probe.Third);
				steps.Reply(stepOf(*probe.Third, third, thirdWords, true), posted, answer);
			}
			const auto now = nowDraft(*probe.Third);
			if (!box.Answer || stateName(now) == "publishing" || !ready()) {
				return waiting("posting answered=" + std::to_string(box.Answer ? 1 : 0) + " draft=" + stateName(now));
			}
			const auto after = mutations();
			note("posted=" + std::string{ core::stable_name(box.Answer->first) } + ":" + box.Answer->second + " draft=" + stateName(now) + " thread=" + after.LastReplyThread
				 + " bound=" + std::to_string(after.LastReplyThreadBound ? 1 : 0));
			probe.Evidence.Posted = box.Answer->first == core::response_outcome::done && stateName(now) == "published" && now->Draft.Body == posted && posted.ends_with("Fixed in " + probe.Head + ".")
				&& after.Replies == probe.AtStep.Replies + 1U && after.LastReplyThread == third && after.LastReplyThreadBound;
			next(phase::resolving);
			return result::pending;
		}
		case phase::resolving:
			if (!probe.Asked) {
				probe.Asked  = true;
				probe.AtStep = mutations();
				steps.Resolve(std::string{ first }, answer);
			}
			if (!box.Answer) {
				return waiting("resolving");
			}
			note("resolved=" + std::string{ core::stable_name(box.Answer->first) } + ":" + box.Answer->second);
			probe.Evidence.Resolved = box.Answer->first == core::response_outcome::done && mutations().Resolutions == probe.AtStep.Resolutions + 1U;
			next(phase::requesting);
			return result::pending;
		case phase::requesting:
			if (!probe.Asked) {
				probe.Asked  = true;
				probe.AtStep = mutations();
				steps.Request("octo-reviewer", answer);
			}
			if (!box.Answer) {
				return waiting("requesting");
			}
			note("requested=" + std::string{ core::stable_name(box.Answer->first) } + ":" + box.Answer->second);
			probe.Evidence.Requested = box.Answer->first == core::response_outcome::done && mutations().ReviewerWrites == probe.AtStep.ReviewerWrites + 1U;
			next(phase::requesting_stranger);
			return result::pending;
		case phase::requesting_stranger:
			if (!probe.Asked) {
				probe.Asked  = true;
				probe.AtStep = mutations();
				steps.Request("nobody-reviewed", answer);
			}
			if (!box.Answer) {
				return waiting("requesting-stranger");
			}
			note("stranger=" + box.Answer->second);
			probe.Evidence.Requested = probe.Evidence.Requested && box.Answer->first == core::response_outcome::failed && box.Answer->second == "@nobody-reviewed has not reviewed this pull request"
				&& mutations().ReviewerWrites == probe.AtStep.ReviewerWrites;
			next(phase::reading_all);
			return result::pending;
		case phase::reading_all: {
			if (!probe.Asked) {
				if (!ready()) {
					return waiting("before-last-read");
				}
				probe.Asked = true;
				steps.Read(record(), read);
			}
			if (!box.Read) {
				return waiting("reading-all");
			}
			const auto& observed = *box.Read;
			auto        said     = std::string{ "read-all" };
			if (observed) {
				said += " replied=" + std::to_string(observed->Replied.size()) + " resolved=" + std::to_string(observed->Resolved.size()) + " requested=";
				for (const auto& login : observed->Requested) {
					said += login + ",";
				}
			}
			note(said + " replies=" + std::to_string(mutations().Replies - probe.Before.Replies));
			probe.Evidence.ReadAll = observed && contains(observed->Replied, "thread:" + std::string{ first }) && contains(observed->Replied, "thread:" + std::string{ third })
				&& contains(observed->Resolved, first) && contains(observed->Requested, "octo-reviewer") && mutations().Replies == probe.Before.Replies + 2U;
			next(phase::resolving_again);
			return result::pending;
		}
		case phase::resolving_again:
			if (!probe.Asked) {
				probe.Asked  = true;
				probe.AtStep = mutations();
				steps.Resolve(std::string{ first }, answer);
			}
			if (!box.Answer) {
				return waiting("resolving-again");
			}
			note("resolved-again=" + std::string{ core::stable_name(box.Answer->first) } + ":" + box.Answer->second);
			probe.Evidence.Resolved = probe.Evidence.Resolved && box.Answer->first == core::response_outcome::done && mutations().Resolutions == probe.AtStep.Resolutions;
			next(phase::requesting_again);
			return result::pending;
		case phase::requesting_again:
			// Even if a caller asks again after the read, GitHub is read
			// first, the request is open, and nothing is written again.
			if (!probe.Asked) {
				probe.Asked  = true;
				probe.AtStep = mutations();
				steps.Request("octo-reviewer", answer);
			}
			// The window settles (any read the steps asked for lands) before
			// the course ends.
			if (!box.Answer || !ready()) {
				return waiting("requesting-again answered=" + std::to_string(box.Answer ? 1 : 0));
			}
			note("requested-again=" + std::string{ core::stable_name(box.Answer->first) } + ":" + box.Answer->second);
			probe.Evidence.Requested = probe.Evidence.Requested && box.Answer->first == core::response_outcome::done && mutations().ReviewerWrites == probe.AtStep.ReviewerWrites;
			{
				const auto& evidence = probe.Evidence;
				if (!(evidence.Observed && evidence.Drafted && evidence.Changed && evidence.Refused && evidence.Lost && evidence.ReadFirst && evidence.Posted && evidence.Resolved && evidence.Requested
					  && evidence.ReadAll)) {
					return fail("evidence");
				}
			}
			probe.Phase = phase::passed;
			return result::passed;
		case phase::passed:
			return result::passed;
		case phase::failed:
			return result::failed;
		}
		return result::pending;
	}

	auto detail::github_application_fixture_access::feedback_response_evidence(const github_application& aApplication) -> detail::feedback_response_probe_evidence
	{
		const auto* const implementation = aApplication.Implementation.get();
		return implementation != nullptr && implementation->FeedbackResponseProbe ? implementation->FeedbackResponseProbe->Evidence : detail::feedback_response_probe_evidence{ };
	}

	auto detail::github_application_fixture_access::feedback_response_diagnostic(const github_application& aApplication) -> std::string
	{
		const auto* const implementation = aApplication.Implementation.get();
		return implementation != nullptr && implementation->FeedbackResponseProbe ? implementation->FeedbackResponseProbe->Diagnostic : std::string{ };
	}
#endif
} // namespace bpr::app
