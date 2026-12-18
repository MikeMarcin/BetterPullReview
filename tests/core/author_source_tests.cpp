/// \file
/// \brief [[BPR-2674]]. What Author's diff compares, and whether a draft's
/// captured comparison follows its worktree, without Qt, Git or a provider.

#include "bpr/core/author_source.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>

namespace {
	using namespace bpr;
	using core::author_source_capture;
	using core::author_source_offer;
	using core::author_source_view;
	using core::candidate_follow;
	using core::feedback_head_state;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	auto commit(const char aDigit) -> core::git_commit_oid { return *core::parse_git_commit_oid(std::string(40U, aDigit)); }

	auto hosted(const feedback_head_state aState, const char aLocal, const char aPullRequest, const std::uint32_t aAhead = 0U, const std::uint32_t aBehind = 0U) -> core::feedback_head
	{
		return { .State = aState, .Local = commit(aLocal), .PullRequest = commit(aPullRequest), .Ahead = aAhead, .Behind = aBehind };
	}

	void follows()
	{
		// The owner's case: a pull request's worktree gained a commit. The
		// next read of it captures a successor without a press.
		expect(core::decide_candidate_follow({ .OnGitHub = true, .SameWorktree = true, .Differs = true }) == candidate_follow::capture,
			   "a pull request's worktree that moved is captured without a press");
		expect(core::decide_candidate_follow({ .OnGitHub = true, .SameWorktree = true, .Differs = false }) == candidate_follow::none, "a worktree at its capture captures nothing");
		expect(core::decide_candidate_follow({ .OnGitHub = true, .SameWorktree = false, .Differs = true }) == candidate_follow::none,
			   "another branch, worktree or location is never captured for this draft");
		// RFC-BPR-0108: a local draft with no pull request keeps its capture
		// until the author refreshes.
		expect(core::decide_candidate_follow({ .OnGitHub = false, .SameWorktree = true, .Differs = true }) == candidate_follow::offer,
			   "a local draft with no pull request is offered Refresh, not moved");
		expect(core::decide_candidate_follow({ .OnGitHub = false, .SameWorktree = true, .Differs = true, .Pressed = true }) == candidate_follow::capture,
			   "the author's Refresh captures a local draft");
		// Working files enter a capture only by the author's choice.
		expect(core::decide_candidate_follow({ .OnGitHub = true, .SameWorktree = true, .Differs = true, .WorkingSelected = true }) == candidate_follow::offer,
			   "selected working files wait for the author's Refresh");
		expect(core::decide_candidate_follow({ .OnGitHub = true, .SameWorktree = true, .Differs = true, .WorkingSelected = true, .Pressed = true }) == candidate_follow::capture,
			   "the author's Refresh captures them");
		// An agent answering about the capture shown is not read out from under.
		expect(core::decide_candidate_follow({ .OnGitHub = true, .SameWorktree = true, .Differs = true, .Engaged = true }) == candidate_follow::offer,
			   "a question with the agent ends before the capture moves");
		expect(core::decide_candidate_follow({ .OnGitHub = true, .SameWorktree = true, .Differs = false, .Pressed = true }) == candidate_follow::none,
			   "Refresh on a worktree at its capture captures nothing");
		expect(core::stable_name(candidate_follow::capture) == "capture" && core::stable_name(candidate_follow::offer) == "offer" && core::stable_name(candidate_follow::none) == "none",
			   "the follow decisions keep their names");
	}

	void captured()
	{
		// The capture is the branch, and GitHub has the same commit: quiet.
		auto facts  = core::author_source_facts{ .Shown = 2U, .Latest = 2U, .Kept = 2U, .Ceiling = 32U, .CapturedHead = commit('a'), .CapturedBase = commit('c'), .Target = "main", .Head = commit('a'), .Hosted = hosted(feedback_head_state::same, 'a', 'a') };
		auto source = core::decide_author_source(facts);
		auto words  = core::author_source_words_of(source);
		expect(source.View == author_source_view::captured && source.Capture == author_source_capture::current && source.Offer == author_source_offer::none && !source.Attention && !source.OnDisk,
			   "a capture at the branch's head, with GitHub at the same commit, asks for nothing");
		expect(words.Compares == "Local branch at aaaaaaa against its merge base with main, ccccccc." && words.Standing == "GitHub head aaaaaaa is the same commit." && words.Offer.empty(),
			   "the line names the branch's commit, the merge base and GitHub's head: " + words.Compares + " " + words.Standing);

		// The owner's report: the capture is of an earlier commit.
		facts.Head    = commit('d');
		facts.Differs = true;
		facts.Hosted  = hosted(feedback_head_state::same, 'd', 'd');
		source        = core::decide_author_source(facts);
		words         = core::author_source_words_of(source);
		expect(source.Capture == author_source_capture::behind && source.Offer == author_source_offer::refresh && source.Attention && source.Head == commit('d'),
			   "a capture behind its branch is flagged and offers Refresh");
		expect(words.Compares == "Local branch at aaaaaaa against its merge base with main, ccccccc."
				   && words.Standing == "The local branch has moved to ddddddd since this was captured. GitHub head ddddddd is the same commit." && words.Offer == "Refresh",
			   "it says which commit is shown and where the branch is now: " + words.Standing);
		// The head alone says so, before the draft's own read of the worktree does.
		facts.Differs = false;
		expect(core::decide_author_source(facts).Capture == author_source_capture::behind, "a head the capture is not at is behind, whoever read it");
		// While a read or a capture is under way nothing is offered twice.
		facts.Busy = true;
		expect(core::decide_author_source(facts).Offer == author_source_offer::none && core::decide_author_source(facts).Attention, "nothing is offered while a read is under way");
		facts.Busy = false;

		// The target moved, not the head: the worktree still proposes something else.
		facts.Head    = commit('a');
		facts.Differs = true;
		source        = core::decide_author_source(facts);
		expect(source.Capture == author_source_capture::behind && core::author_source_words_of(source).Standing.starts_with("The worktree has changed since this was captured."),
			   "a moved target or merge base is said as a changed worktree");

		// A draft that holds as many captures as it keeps cannot take another.
		facts.Kept = 32U;
		source     = core::decide_author_source(facts);
		words      = core::author_source_words_of(source);
		expect(source.Capture == author_source_capture::full && source.Offer == author_source_offer::none && source.Attention, "a full draft is flagged and offers no Refresh that would do nothing");
		expect(words.Standing.starts_with("The worktree has changed since this was captured, and this draft already keeps 32 captures, the most it holds, so it cannot take another."),
			   "it says why the diff stays: " + words.Standing);
		facts.Kept = 2U;

		// An earlier capture chosen in the menu is the author's own choice.
		facts.Differs = false;
		facts.Shown   = 1U;
		source        = core::decide_author_source(facts);
		expect(source.Capture == author_source_capture::earlier && source.Offer == author_source_offer::none && !source.Attention
				   && core::author_source_words_of(source).Standing.starts_with("This is capture 1 of 2, not the latest."),
			   "an earlier capture says it is not the latest");
		facts.Shown = 2U;

		// Working files a capture holds are named beside its head.
		facts.CapturedWorking = 1U;
		expect(core::author_source_words_of(core::decide_author_source(facts)).Compares == "Local branch at aaaaaaa with 1 uncommitted file against its merge base with main, ccccccc.",
			   "one uncommitted file in the capture is said");
		facts.CapturedWorking = 3U;
		expect(core::author_source_words_of(core::decide_author_source(facts)).Compares == "Local branch at aaaaaaa with 3 uncommitted files against its merge base with main, ccccccc.",
			   "several are counted");
	}

	void github()
	{
		auto facts = core::author_source_facts{ .Shown = 1U, .Latest = 1U, .Kept = 1U, .Ceiling = 32U, .CapturedHead = commit('a'), .CapturedBase = commit('c'), .Target = "main", .Head = commit('a') };
		// Not read yet: nothing is claimed about GitHub.
		auto words = core::author_source_words_of(core::decide_author_source(facts));
		expect(words.Standing.empty() && words.Offer.empty(), "an unread GitHub is not described");
		// GitHub was asked and has no such branch.
		facts.HostedMissing = true;
		expect(core::author_source_words_of(core::decide_author_source(facts)).Standing == "The branch is not on GitHub.", "a branch GitHub lacks is said");
		facts.HostedMissing = false;
		// Commits not pushed are ordinary in Author: said, not flagged.
		facts.Hosted = hosted(feedback_head_state::ahead, 'a', 'e', 2U, 0U);
		auto source  = core::decide_author_source(facts);
		expect(!source.Attention && source.Offer == author_source_offer::none && core::author_source_words_of(source).Standing == "GitHub head eeeeeee lacks 2 commits of this branch: not pushed yet.",
			   "unpushed commits are said without alarm");
		facts.Hosted = hosted(feedback_head_state::ahead, 'a', 'e', 1U, 0U);
		expect(core::author_source_words_of(core::decide_author_source(facts)).Standing == "GitHub head eeeeeee lacks 1 commit of this branch: not pushed yet.", "one commit is singular");
		// The owner's other case: main merged into the pull request on GitHub.
		facts.Hosted        = hosted(feedback_head_state::behind, 'a', 'e', 0U, 3U);
		facts.UpdateOffered = true;
		source              = core::decide_author_source(facts);
		words               = core::author_source_words_of(source);
		expect(source.Attention && source.Offer == author_source_offer::fetch_and_update && words.Standing == "GitHub head eeeeeee has 3 commits this branch lacks." && words.Offer == "Fetch and Update",
			   "a branch behind its pull request is flagged and offers Fetch and Update: " + words.Standing);
		facts.UpdateOffered = false;
		source              = core::decide_author_source(facts);
		expect(source.Attention && source.Offer == author_source_offer::none, "where Fetch and Update cannot run it is flagged and not offered");
		facts.UpdateOffered = true;
		facts.Busy          = true;
		expect(core::decide_author_source(facts).Offer == author_source_offer::none, "nor while something runs");
		facts.Busy = false;
		// A head the worktree does not have.
		facts.Hosted = hosted(feedback_head_state::head_missing, 'a', 'e');
		source       = core::decide_author_source(facts);
		expect(source.Offer == author_source_offer::fetch_and_update && core::author_source_words_of(source).Standing == "GitHub head eeeeeee is not in this worktree yet.",
			   "a head the worktree lacks offers Fetch and Update");
		// Diverged: nothing here forces or merges.
		facts.Hosted = hosted(feedback_head_state::diverged, 'a', 'e', 1U, 1U);
		source       = core::decide_author_source(facts);
		expect(source.Attention && source.Offer == author_source_offer::none && core::author_source_words_of(source).Standing == "GitHub head eeeeeee and this branch each have commits the other lacks.",
			   "diverged history is flagged and offers nothing");
		// A capture behind its worktree is refreshed before anything is fetched over it.
		facts.Hosted  = hosted(feedback_head_state::behind, 'd', 'e', 0U, 1U);
		facts.Head    = commit('d');
		facts.Differs = true;
		source        = core::decide_author_source(facts);
		words         = core::author_source_words_of(source);
		expect(source.Offer == author_source_offer::refresh && words.Standing == "The local branch has moved to ddddddd since this was captured. GitHub head eeeeeee has 1 commit this branch lacks.",
			   "the capture is refreshed first: " + words.Standing);
	}

	void on_disk()
	{
		// This update's comparisons read the files on disk: never behind.
		auto facts  = core::author_source_facts{ .Live = core::local_comparison::uncommitted, .LiveLeft = commit('d'), .Shown = 1U, .Latest = 1U, .Kept = 1U, .Ceiling = 32U, .CapturedHead = commit('a'), .CapturedBase = commit('c'), .Target = "main", .Head = commit('d'), .Differs = true };
		auto source = core::decide_author_source(facts);
		expect(source.View == author_source_view::uncommitted && source.OnDisk && source.Capture == author_source_capture::current && source.Offer == author_source_offer::none && !source.Attention,
			   "files on disk are never behind the worktree, whatever the capture is");
		expect(core::author_source_words_of(source).Compares == "Files on disk against the last commit, ddddddd.", "Uncommitted names the last commit");
		facts.Live     = core::local_comparison::not_pushed;
		facts.LiveLeft = commit('e');
		expect(core::author_source_words_of(core::decide_author_source(facts)).Compares == "Files on disk against GitHub head eeeeeee.", "Not pushed names GitHub's head");
		facts.Live     = core::local_comparison::whole_pull_request;
		facts.LiveLeft = commit('c');
		source         = core::decide_author_source(facts);
		expect(source.View == author_source_view::whole_pull_request
				   && core::author_source_words_of(source).Compares == "Files on disk, over local branch ddddddd, against its merge base with main, ccccccc.",
			   "Whole PR names the branch's head and the merge base");
		facts.LiveLeft.reset();
		facts.Target.clear();
		expect(core::author_source_words_of(core::decide_author_source(facts)).Compares == "Files on disk, over local branch ddddddd, against its merge base with the target, a commit not read.",
			   "a side that was not read is said so, never invented");
		// GitHub ahead is flagged over the files on disk as over a capture.
		facts.Hosted        = hosted(feedback_head_state::behind, 'd', 'e', 0U, 2U);
		facts.UpdateOffered = true;
		source              = core::decide_author_source(facts);
		expect(source.Attention && source.Offer == author_source_offer::fetch_and_update, "Fetch and Update is offered over This update's comparisons too");
		expect(core::short_commit_name(commit('f')) == "fffffff", "a commit is named by seven digits");
		expect(core::stable_name(author_source_view::not_pushed) == "not_pushed" && core::stable_name(author_source_capture::full) == "full"
				   && core::stable_name(author_source_offer::fetch_and_update) == "fetch_and_update",
			   "the line's states keep their names");
	}

	void standing()
	{
		using core::author_standing;
		using core::feedback_head_state;
		const auto one = core::parse_git_commit_oid("1111111111111111111111111111111111111111");
		const auto two = core::parse_git_commit_oid("2222222222222222222222222222222222222222");
		expect(core::decide_author_standing({ .Captured = one, .Head = one, .Hosted = feedback_head_state::same }) == author_standing::up_to_date, "nothing left to do is up to date");
		expect(core::decide_author_standing({ }) == author_standing::up_to_date, "a branch GitHub was not read for claims only what was read");
		expect(core::decide_author_standing({ .Uncommitted = 2U, .Captured = one, .Head = two }) == author_standing::counts, "uncommitted files are counted");
		expect(core::decide_author_standing({ .ToPush = 1U, .Hosted = feedback_head_state::ahead }) == author_standing::counts, "commits to push are counted");
		expect(core::decide_author_standing({ .Captured = one, .Head = two }) == author_standing::silent, "a capture behind its branch is not up to date");
		expect(core::decide_author_standing({ .Captured = one, .Head = one, .Differs = true }) == author_standing::silent, "nor one the worktree differs from");
		for (const auto hosted : { feedback_head_state::behind, feedback_head_state::diverged, feedback_head_state::head_missing }) {
			expect(core::decide_author_standing({ .Captured = one, .Head = one, .Hosted = hosted }) == author_standing::silent, "nor a branch that lacks GitHub's head");
		}
		expect(core::stable_name(author_standing::silent) == "silent" && core::stable_name(author_standing::counts) == "counts" && core::stable_name(author_standing::up_to_date) == "up_to_date", "stable names");
	}

	void which_diff()
	{
		using core::author_diff_source;
		using core::local_comparison;
		// This update always shows the worktree's own comparison.
		expect(core::decide_author_diff({ .ThisUpdateInFront = true, .Live = local_comparison::uncommitted }) == author_diff_source::live, "This update shows the files on disk");
		// [[BPR-2215]]. With no file of its own, the draft's captured diff.
		expect(core::decide_author_diff({ .ThisUpdateInFront = true }) == author_diff_source::captured, "This update with no file shows the captured comparison");
		// The owner's case: Files, in a pull request's worktree. The same
		// file against its merge base, with the file on disk on the right.
		expect(core::decide_author_diff({ .Live = local_comparison::whole_pull_request, .SamePath = true, .OnGitHub = true }) == author_diff_source::live,
			   "Files in a pull request's worktree shows the file on disk");
		// Not another file, not another left side, and not before it is read.
		expect(core::decide_author_diff({ .Live = local_comparison::whole_pull_request, .SamePath = false, .OnGitHub = true }) == author_diff_source::captured, "another file's comparison is not shown for this one");
		expect(core::decide_author_diff({ .Live = local_comparison::uncommitted, .SamePath = true, .OnGitHub = true }) == author_diff_source::captured, "a comparison against another left side does not stand in");
		expect(core::decide_author_diff({ .OnGitHub = true }) == author_diff_source::captured, "until the worktree is read the capture is shown");
		// RFC-BPR-0108: a local draft with no pull request keeps its captures.
		expect(core::decide_author_diff({ .Live = local_comparison::whole_pull_request, .SamePath = true, .OnGitHub = false }) == author_diff_source::captured, "a local draft's Files shows its capture");
		expect(core::stable_name(author_diff_source::live) == "live" && core::stable_name(author_diff_source::captured) == "captured", "stable names");

		// A capture whose file has uncommitted changes on disk says so: the
		// Edit view shows contents this comparison does not.
		auto facts            = core::author_source_facts{ };
		facts.Shown           = 1U;
		facts.Latest          = 1U;
		facts.Kept            = 1U;
		facts.Ceiling         = 32U;
		facts.CapturedHead    = commit('a');
		facts.CapturedBase    = commit('c');
		facts.Head            = commit('a');
		facts.Target          = "main";
		facts.FileUncommitted = true;
		const auto source     = core::decide_author_source(facts);
		const auto words      = core::author_source_words_of(source);
		expect(source.Capture == author_source_capture::current && source.FileUncommitted && source.Attention && source.Offer == author_source_offer::none, "an uncommitted file under a current capture is flagged");
		expect(words.Standing == "This file has uncommitted changes on disk that this comparison does not show; Edit shows them.", "and said: " + words.Standing);
		// The worktree's own comparisons read the disk: nothing to flag.
		facts.Live     = core::local_comparison::whole_pull_request;
		facts.LiveLeft = commit('c');
		expect(!core::decide_author_source(facts).FileUncommitted && !core::decide_author_source(facts).Attention, "a comparison of the files on disk is not flagged");
	}
}

auto main() -> int
{
	follows();
	captured();
	github();
	on_disk();
	which_diff();
	standing();
	std::cout << "author-source-tests:pass\n";
	return EXIT_SUCCESS;
}
