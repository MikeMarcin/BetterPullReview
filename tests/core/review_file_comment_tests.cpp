// [[BPR-2457]]. A comment posted on the file while a review is in progress
// rides that review (owner, 2026-12-01: "File comments should be allowed to be
// added to the pending review instead of posted immediately"): where Post on
// file sends it, how a review carrying one is sent, and how an interrupted
// attempt settles without ever publishing twice.
#include "bpr/core/review_file_comment.hpp"
#include "bpr/core/revisioned_review_draft.hpp"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr::core;
	using capability = review_file_thread_capability;
	using settlement = pending_review_settlement;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	[[nodiscard]] auto comment(const std::uint64_t aDraft, const bool aFile, const std::uint32_t aLine = 40U) -> review_submission_comment
	{
		return { .Draft = review_draft_id{ aDraft }, .DraftRevision = 2U, .Path = "src/renderer.cpp", .Side = diff_side::right, .Line = aLine, .Body = "nit: name this.", .FileSubject = aFile };
	}

	void post_on_file_goes_where_the_review_is()
	{
		expect(decide_file_comment_destination(true, capability::unknown) == file_comment_destination::in_review, "a review in progress takes it, nothing learned");
		expect(decide_file_comment_destination(true, capability::supported) == file_comment_destination::in_review, "and once GitHub took one");
		expect(decide_file_comment_destination(true, capability::unsupported) == file_comment_destination::on_its_own, "not once GitHub refused one: it posts on its own");
		expect(decide_file_comment_destination(false, capability::unknown) == file_comment_destination::on_its_own, "with no review in progress it posts at once");
		expect(decide_file_comment_destination(false, capability::supported) == file_comment_destination::on_its_own, "whatever was learned");
		expect(!holds_review_file_comment(capability::unknown) && !holds_review_file_comment(capability::supported) && holds_review_file_comment(capability::unsupported),
			   "a file comment in a review is held only where GitHub refused one");
		expect(stable_name(capability::unsupported) == "unsupported" && stable_name(capability::unknown) == "unknown", "stable names");
		const auto held = decide_held_file_comment(diff_side::right, 85U);
		expect(held.Reason == unattachable_reason::file_comment_refused_in_review && held.Line == 85U && held.Actions == std::vector{ unattachable_action::post_as_file_comment } && !held.MoveTo,
			   "a held file comment offers Post on file alone");
		expect(stable_name(unattachable_reason::file_comment_refused_in_review) == "file_comment_refused_in_review", "its reason names itself");
	}

	void a_file_comment_sends_the_review_pending()
	{
		const auto lines = std::vector{ comment(1U, false), comment(2U, false, 60U) };
		expect(route_review_submission(lines) == review_submission_route::one_request && plan_pending_review(lines).empty(), "line comments alone are one request, as before");
		const auto mixed = std::vector{ comment(1U, false), comment(2U, true, 86U), comment(3U, false, 60U), comment(4U, true, 96U) };
		expect(route_review_submission(mixed) == review_submission_route::pending_review, "a file comment sends the review as a pending review");
		const auto plan = plan_pending_review(mixed);
		expect(plan == std::vector<pending_review_write>{ { .Kind = pending_review_write_kind::create }, { .Kind = pending_review_write_kind::add_file_thread, .Comment = 1U }, { .Kind = pending_review_write_kind::add_file_thread, .Comment = 3U }, { .Kind = pending_review_write_kind::submit } },
			   "create with the lines, each file comment in order, then the one submit");
		const auto onlyFile = std::vector{ comment(5U, true) };
		expect(plan_pending_review(onlyFile).size() == 3U, "a review of only a file comment still creates, adds and submits");
	}

	void a_file_comment_is_one_line_and_counts_its_link()
	{
		auto ranged      = comment(1U, true, 50U);
		ranged.StartLine = 45U;
		expect(review_comments_rejection("", std::vector{ ranged }, true) == review_submission_rejection::invalid_comment, "a file comment on several lines is refused");
		expect(review_comments_rejection("", std::vector{ comment(1U, true) }, true) == review_submission_rejection::none, "one line is a file comment");
		auto big           = comment(1U, false);
		big.Body           = std::string(maximum_review_submission_content_bytes - big.Path.size() - review_file_comment_link_bytes / 2U, 'a');
		auto asFile        = big;
		asFile.FileSubject = true;
		expect(review_comments_rejection("", std::vector{ big }, true) == review_submission_rejection::none, "the words fit as a line comment");
		expect(review_comments_rejection("", std::vector{ asFile }, true) == review_submission_rejection::review_too_large, "and the link to the line does not fit beside them");
	}

	void a_refused_file_thread_discards_the_pending_review()
	{
		expect(after_file_thread(file_thread_answer::added) == pending_review_next::proceed, "an added thread goes on");
		expect(after_file_thread(file_thread_answer::refused) == pending_review_next::discard_refused, "a refusal discards the pending review and is learned");
		expect(after_file_thread(file_thread_answer::unclear) == pending_review_next::discard_unclear, "an unclear answer is never submitted");
	}

	void an_interrupted_attempt_settles_once()
	{
		constexpr auto now     = std::int64_t{ 50'000'000 };
		const auto     waiting = review_submission_post_record{ .Answer = review_submission_post_answer::no_answer, .RecordedUtcMs = now - 1000 };
		const auto     stale   = review_submission_post_record{ .Answer = review_submission_post_answer::no_answer, .RecordedUtcMs = now - review_submission_settle_delay_ms };
		const auto     refused = review_submission_post_record{ .Answer = review_submission_post_answer::error_status, .StatusClass = 4U, .RecordedUtcMs = now };
		const auto     taken   = review_submission_post_record{ .Answer = review_submission_post_answer::success, .StatusClass = 2U, .RecordedUtcMs = now };

		expect(settle_pending_review({ .Submitted = true, .Submit = waiting, .NowUtcMs = now }) == settlement::published, "its review listed with every comment is published");
		expect(settle_pending_review({ .Pending = true, .NowUtcMs = now }) == settlement::discard_pending, "a pending review whose submit never left is discarded, never submitted");
		expect(settle_pending_review({ .Pending = true, .Submit = refused, .NowUtcMs = now }) == settlement::discard_pending, "so is one GitHub refused to submit");
		expect(settle_pending_review({ .Pending = true, .Submit = waiting, .NowUtcMs = now }) == settlement::unknown, "a submit with no answer yet may still land: unknown");
		expect(settle_pending_review({ .Pending = true, .Submit = stale, .NowUtcMs = now }) == settlement::discard_pending, "after the settle delay it did not");
		expect(settle_pending_review({ .Pending = true, .Submit = taken, .NowUtcMs = now }) == settlement::unknown, "GitHub said submitted and it is still pending: unknown");
		expect(settle_pending_review({ .NowUtcMs = now }) == settlement::not_published, "nothing listed and no submit sent: not published");
		expect(settle_pending_review({ .Candidate = true, .NowUtcMs = now }) == settlement::unknown, "a review that could be it is not settled away");
		expect(settle_pending_review({ .Submit = taken, .NowUtcMs = now }) == settlement::unknown, "a submit GitHub took with nothing listed is unknown");
		expect(settle_pending_review({ .Submit = refused, .NowUtcMs = now }) == settlement::not_published, "a refused submit with nothing listed is not published");
	}

	void a_held_file_comment_settles_only_as_carried()
	{
		auto saved                   = revisioned_review_draft{ };
		saved.Draft.Id               = review_draft_id{ 2U };
		saved.Draft.Anchor.Side      = diff_side::right;
		saved.Draft.Anchor.Line      = 86U;
		saved.Draft.Body             = "nit: name this.";
		saved.Draft.State            = review_draft_state::publishing;
		saved.Draft.FileSubject      = true;
		auto head                    = std::array<std::uint8_t, 32>{ };
		head[0]                      = 7U;
		saved.Draft.InReview         = review_pending_mark{ .Path = "src/renderer.cpp", .Head = git_commit_oid{ git_hash_algorithm::sha1, head }, .Submission = "submission-1" };
		saved.Revision               = 3U;
		auto proposal                = review_submission_proposal{ };
		proposal.Target.ExpectedHead = saved.Draft.InReview->Head;
		auto carried                 = comment(2U, true, 86U);
		proposal.Comments            = { carried };
		expect(settle_held_review_draft(saved, "submission-1", true, &proposal).has_value(), "the file comment carried as one completes");
		proposal.Comments[0].FileSubject = false;
		expect(!settle_held_review_draft(saved, "submission-1", true, &proposal).has_value(), "carried as a line comment it is not this draft");
	}
} // namespace

auto main() -> int
{
	post_on_file_goes_where_the_review_is();
	a_file_comment_sends_the_review_pending();
	a_file_comment_is_one_line_and_counts_its_link();
	a_refused_file_thread_discards_the_pending_review();
	an_interrupted_attempt_settles_once();
	a_held_file_comment_settles_only_as_carried();
	std::cout << "core_review_file_comment: ok\n";
	return EXIT_SUCCESS;
}
