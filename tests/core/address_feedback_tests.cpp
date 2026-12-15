/// \file
/// \brief RFC-BPR-0122 ([[BPR-2105]]). Address feedback without Qt, Git or a
/// provider: when a Home row and a pull request's header offer it, what a
/// press does, and how the author's worktree stands to the pull request.

#include "bpr/core/address_feedback.hpp"

#include <array>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>

namespace {
	using namespace bpr;
	using core::feedback_head_state;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	auto commit(const char aDigit) -> core::git_commit_oid { return *core::parse_git_commit_oid(std::string(40U, aDigit)); }

	/// A pull request of mine with every fact read and nothing asked of anyone.
	[[nodiscard]] auto mine() -> core::queue_item
	{
		auto item                = core::queue_item{ };
		item.Ref                 = { .Host = "github.com", .Account = "me", .Repository = "octo/app", .Number = 7 };
		item.Membership.Role     = core::github_role::author;
		item.Membership.Authored = true;
		item.Bucket              = core::attention_bucket::quiet;
		item.Facts.Draft         = false;
		auto& facts              = item.Facts.Waiting;
		facts.Requests           = 0U;
		facts.NamesKnown         = true;
		facts.RequiredReview     = false;
		facts.MergeBlocked       = false;
		facts.Decision           = core::queue_review_decision::none;
		facts.Merge              = core::queue_merge_state::clean;
		facts.ChecksKnown        = true;
		facts.ReviewsKnown       = true;
		facts.AwaitingReply      = 0U;
		return item;
	}

	void test_returned_facts()
	{
		auto facts = mine().Facts.Waiting;
		expect(!core::pull_request_returned(facts), "nothing asked of me is not Returned");
		facts.Decision = core::queue_review_decision::changes_requested;
		expect(core::pull_request_returned(facts), "a standing change request is Returned");
		facts.Decision      = core::queue_review_decision::none;
		facts.AwaitingReply = 2U;
		expect(core::pull_request_returned(facts), "a conversation awaiting my reply is Returned");
		facts.AwaitingReply.reset();
		expect(!core::pull_request_returned(facts), "conversations not read are not Returned");
	}

	void test_conversations_awaiting()
	{
		const auto tails = std::array{
			core::review_conversation_tail{ .Resolved = false, .LatestAuthor = "alice" },
			core::review_conversation_tail{ .Resolved = false, .LatestAuthor = "Me" },
			core::review_conversation_tail{ .Resolved = true, .LatestAuthor = "bob" },
			core::review_conversation_tail{ .Resolved = false, .LatestAuthor = "" },
			core::review_conversation_tail{ .Resolved = false, .LatestAuthor = "bob" },
		};
		expect(core::conversations_awaiting(tails, "me") == 2U, "two unresolved conversations end with someone else; my own (any case), resolved and unknown are not counted");
		expect(core::conversations_awaiting(tails, "") == 0U, "an anonymous viewer is awaited by nothing");
	}

	void test_home_row_offer()
	{
		auto item = mine();
		expect(!core::address_feedback_offered(item), "a quiet pull request of mine offers nothing");
		item.Facts.Waiting.AwaitingReply = 1U;
		expect(core::address_feedback_offered(item), "a Returned row offers Address feedback");
		auto draft        = item;
		draft.Facts.Draft = true;
		expect(core::address_feedback_offered(draft), "Returned outranks Draft, so a returned draft offers it too");
		auto ignored    = item;
		ignored.Ignored = true;
		expect(!core::address_feedback_offered(ignored), "an ignored row offers it only once it is back in its section");
		auto theirs                = item;
		theirs.Membership.Authored = false;
		theirs.Membership.Role     = core::github_role::reviewer;
		expect(!core::address_feedback_offered(theirs), "a pull request I did not author offers none");
		auto failing                       = mine();
		failing.Facts.Waiting.FailedChecks = { "build" };
		expect(!core::address_feedback_offered(failing), "Failing is not Returned");
		auto unknown   = item;
		unknown.Bucket = core::attention_bucket::detail_unknown;
		expect(!core::address_feedback_offered(unknown), "nothing read yet is not Returned");
	}

	void test_header_offer()
	{
		auto facts          = mine().Facts.Waiting;
		facts.AwaitingReply = 1U;
		expect(core::address_feedback_offered(core::author_case::open_pull_request, facts), "my open pull request with the Returned facts offers it in its header");
		expect(core::address_feedback_offered(core::author_case::draft_pull_request, facts), "so does my draft pull request");
		expect(!core::address_feedback_offered(std::nullopt, facts), "someone else's pull request (no author case) offers none");
		expect(!core::address_feedback_offered(core::author_case::local_draft, facts), "a local draft not on GitHub has nothing to answer");
		facts.AwaitingReply = 0U;
		expect(!core::address_feedback_offered(core::author_case::open_pull_request, facts), "without the Returned facts the header offers none");
		const auto authored = core::author_case_of({ .PullRequest = true, .Author = "Me", .Viewer = "me", .Open = true, .Draft = false });
		const auto other    = core::author_case_of({ .PullRequest = true, .Author = "alice", .Viewer = "me", .Open = true, .Draft = false });
		facts.Decision      = core::queue_review_decision::changes_requested;
		expect(core::address_feedback_offered(authored, facts) && !core::address_feedback_offered(other, facts), "the header's case is the window's own author case");
	}

	void test_press()
	{
		using core::address_feedback_step;
		expect(core::decide_address_feedback(true, true) == address_feedback_step::open_feedback, "an associated draft opens on Feedback");
		expect(core::decide_address_feedback(false, true) == address_feedback_step::open_feedback, "it opens even before the pull request's head is read");
		expect(core::decide_address_feedback(true, false) == address_feedback_step::ask_for_worktree, "none: Author asks for the worktree");
		expect(core::decide_address_feedback(false, false) == address_feedback_step::wait, "nothing is asked before the pull request is read");
		expect(core::stable_name(address_feedback_step::ask_for_worktree) == "ask_for_worktree", "stable names");
	}

	void test_head_from_relation()
	{
		const auto local  = commit('b');
		const auto theirs = commit('a');
		const auto same   = core::feedback_head_of(core::head_relation::same, theirs, theirs);
		expect(same.State == feedback_head_state::same && same.accepted() && !same.recovery(), "equal heads are accepted");
		const auto ahead = core::feedback_head_of(core::head_relation::ahead, local, theirs);
		expect(ahead.State == feedback_head_state::ahead && ahead.accepted(), "ahead is accepted");
		const auto behind = core::feedback_head_of(core::head_relation::behind, local, theirs);
		expect(behind.State == feedback_head_state::behind && behind.recovery() && !behind.accepted() && behind.Local == local && behind.PullRequest == theirs,
			   "behind is a recovery task naming both commits");
		const auto diverged = core::feedback_head_of(core::head_relation::diverged, local, theirs);
		expect(diverged.State == feedback_head_state::diverged && diverged.recovery() && diverged.Local == local && diverged.PullRequest == theirs,
			   "diverged is a recovery task naming both commits");
		const auto missing = core::feedback_head_of(core::head_relation::unknown, local, theirs);
		expect(missing.State == feedback_head_state::head_missing && missing.recovery(), "a head the worktree lacks is a recovery task, never accepted");
		const auto unread = core::feedback_head_of(core::head_relation::same, std::nullopt, theirs);
		expect(unread.State == feedback_head_state::unobserved && !unread.accepted() && !unread.recovery(), "nothing is claimed without both commits");
	}

	void test_head_from_worktree()
	{
		auto status   = core::local_worktree_status{ };
		status.Branch = "feature";
		status.Head   = commit('b');
		auto hosted   = core::local_hosted_branch{ };
		expect(core::feedback_head_of(status, hosted).State == feedback_head_state::unobserved, "GitHub not read: unobserved");
		hosted.Observed = true;
		hosted.Tip      = commit('a');
		expect(core::feedback_head_of(status, hosted).State == feedback_head_state::head_missing, "a tip not among the worktree's objects is missing");
		hosted.TipKnown = true;
		expect(core::feedback_head_of(status, hosted).State == feedback_head_state::same, "no commits either way: same");
		hosted.Ahead     = 2U;
		const auto ahead = core::feedback_head_of(status, hosted);
		expect(ahead.State == feedback_head_state::ahead && ahead.Ahead == 2U, "commits after the head: ahead, counted");
		hosted.Behind       = 1U;
		const auto diverged = core::feedback_head_of(status, hosted);
		expect(diverged.State == feedback_head_state::diverged && diverged.Local == commit('b') && diverged.PullRequest == commit('a'), "both: diverged, naming both");
		hosted.Ahead = 0U;
		expect(core::feedback_head_of(status, hosted).State == feedback_head_state::behind, "GitHub's alone: behind");
	}
} // namespace

auto main() -> int
{
	test_returned_facts();
	test_conversations_awaiting();
	test_home_row_offer();
	test_header_offer();
	test_press();
	test_head_from_relation();
	test_head_from_worktree();
	std::cout << "address-feedback-tests:pass\n";
	return EXIT_SUCCESS;
}
