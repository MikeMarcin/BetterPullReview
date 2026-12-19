/// \file
/// \brief [[BPR-2674]], [[BPR-2677]]. Whether a draft's captured comparison
/// follows its worktree, which comparison Author's diff shows, and the one
/// notice over it when it is not current, without Qt, Git or a provider.

#include "bpr/core/author_source.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>

namespace {
	using namespace bpr;
	using core::author_source_capture;
	using core::author_source_notice;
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

	/// The headline is one sentence a person would say, with no commit in it;
	/// the commits are the second line's ([[BPR-2682]]).
	void expect_plain(const core::author_source_words& aWords, const std::string_view aWhat)
	{
		for (const auto digits : { "aaaaaaa", "ccccccc", "ddddddd", "eeeeeee" }) {
			expect(aWords.Headline.find(digits) == std::string::npos, std::string{ aWhat } + " names no commit in its headline: " + aWords.Headline);
		}
	}

	void captured()
	{
		// [[BPR-2677]]. The capture is the branch, and GitHub has the same
		// commit: nothing is shown, not a word.
		auto facts  = core::author_source_facts{ .Shown = 2U, .Latest = 2U, .Kept = 2U, .Ceiling = 32U, .CapturedHead = commit('a'), .Head = commit('a'), .Hosted = hosted(feedback_head_state::same, 'a', 'a') };
		auto source = core::decide_author_source(facts);
		auto words  = core::author_source_words_of(source);
		expect(source.View == author_source_view::captured && source.Capture == author_source_capture::current && source.Notice == author_source_notice::none && source.Offer == author_source_offer::none
				   && !source.OfferEnabled && !source.attention() && !source.OnDisk && source.Right == commit('a'),
			   "a capture at the branch's head, with GitHub at the same commit, asks for nothing");
		expect(words == core::author_source_words{ }, "and says nothing: " + words.Headline + words.Line + words.Offer);

		// The owner's report: the capture is of an earlier commit.
		facts.Head    = commit('d');
		facts.Differs = true;
		facts.Hosted  = hosted(feedback_head_state::same, 'd', 'd');
		source        = core::decide_author_source(facts);
		words         = core::author_source_words_of(source);
		expect(source.Capture == author_source_capture::behind && source.Notice == author_source_notice::capture_behind && source.Offer == author_source_offer::refresh && source.OfferEnabled
				   && source.attention() && source.Head == commit('d'),
			   "a capture behind its branch is flagged and offers Refresh");
		expect(words.Headline == "This diff is behind your branch." && words.Offer == "Refresh", "card C's headline, with no commit, with the one action: " + words.Headline);
		expect(words.Line == "This diff shows your branch at aaaaaaa. It is now at ddddddd.", "card C's second line names the commits short: " + words.Line);
		expect_plain(words, "a diff behind its branch");
		// The head alone says so, before the draft's own read of the worktree does.
		facts.Differs = false;
		expect(core::decide_author_source(facts).Notice == author_source_notice::capture_behind, "a head the capture is not at is behind, whoever read it");
		// While a read or a capture is under way the action stays and waits.
		facts.Busy = true;
		source     = core::decide_author_source(facts);
		expect(source.Notice == author_source_notice::capture_behind && source.Offer == author_source_offer::refresh && !source.OfferEnabled,
			   "while a read is under way the notice keeps its action, which cannot be pressed");
		facts.Busy = false;
		// The Edit view shows the file on disk: nothing is said of the diff there.
		facts.Editing = true;
		source        = core::decide_author_source(facts);
		expect(source.Capture == author_source_capture::behind && source.Notice == author_source_notice::none && source.Offer == author_source_offer::none,
			   "over the Edit view a diff behind its branch is not said");
		facts.Editing = false;

		// The target moved, not the head: the worktree still proposes something else.
		facts.Head    = commit('a');
		facts.Differs = true;
		source        = core::decide_author_source(facts);
		words         = core::author_source_words_of(source);
		expect(source.Notice == author_source_notice::capture_behind && words.Headline == "This diff is behind your worktree."
				   && words.Line == "This diff shows your branch at aaaaaaa. Your worktree has changed since it was captured.",
			   "a moved target or merge base is said as a worktree the diff is behind: " + words.Headline + " " + words.Line);

		// A draft that holds as many captures as it keeps cannot take another.
		facts.Kept = 32U;
		source     = core::decide_author_source(facts);
		words      = core::author_source_words_of(source);
		expect(source.Capture == author_source_capture::full && source.Notice == author_source_notice::capture_full && source.Offer == author_source_offer::none && !source.OfferEnabled,
			   "a full draft is flagged and offers no Refresh that would do nothing");
		expect(words.Headline == "This diff is behind your worktree."
				   && words.Line == "This diff shows your branch at aaaaaaa. Your worktree has changed since it was captured. This draft keeps 32 captures at most, so it cannot be refreshed."
				   && words.Offer.empty(),
			   "it says why the diff stays: " + words.Line);
		facts.Head = commit('d');
		words      = core::author_source_words_of(core::decide_author_source(facts));
		expect(words.Headline == "This diff is behind your branch."
				   && words.Line == "This diff shows your branch at aaaaaaa. It is now at ddddddd. This draft keeps 32 captures at most, so it cannot be refreshed.",
			   "and names the branch where a commit moved it: " + words.Line);
		facts.Editing = true;
		expect(core::decide_author_source(facts).Notice == author_source_notice::none, "nor is a full draft said over the Edit view");
		facts.Editing = false;
		facts.Head    = commit('a');
		facts.Kept    = 2U;

		// An earlier capture chosen in the menu is the author's own choice,
		// and the menu names it: no notice.
		facts.Differs = false;
		facts.Shown   = 1U;
		source        = core::decide_author_source(facts);
		expect(source.Capture == author_source_capture::earlier && source.Notice == author_source_notice::none && core::author_source_words_of(source) == core::author_source_words{ },
			   "an earlier capture the author chose is not flagged");
	}

	void github()
	{
		auto facts = core::author_source_facts{ .Shown = 1U, .Latest = 1U, .Kept = 1U, .Ceiling = 32U, .CapturedHead = commit('a'), .Head = commit('a') };
		// Not read yet: nothing is claimed about GitHub.
		expect(core::author_source_words_of(core::decide_author_source(facts)) == core::author_source_words{ }, "an unread GitHub is not described");
		// Commits not pushed are ordinary in Author, and the status line
		// counts them: no notice.
		facts.Hosted = hosted(feedback_head_state::ahead, 'a', 'e', 2U, 0U);
		auto source  = core::decide_author_source(facts);
		expect(source.Notice == author_source_notice::none && core::author_source_words_of(source) == core::author_source_words{ }, "unpushed commits are not a notice");
		// The owner's other case: main merged into the pull request on GitHub.
		facts.Hosted         = hosted(feedback_head_state::behind, 'a', 'e', 0U, 3U);
		facts.UpdatePossible = true;
		source               = core::decide_author_source(facts);
		auto words           = core::author_source_words_of(source);
		expect(source.Notice == author_source_notice::github_ahead && source.Offer == author_source_offer::fetch_and_update && source.OfferEnabled && source.attention(),
			   "a branch behind its pull request is flagged and offers Fetch and Update");
		expect(words.Headline == "GitHub has commits your branch does not." && words.Offer == "Fetch and Update", "card C's headline, with no count or commit, with the one action: " + words.Headline);
		expect(words.Line == "Your branch is at aaaaaaa. GitHub's is at eeeeeee.", "card C's second line names the commits short: " + words.Line);
		expect_plain(words, "GitHub ahead");
		facts.Hosted = hosted(feedback_head_state::behind, 'a', 'e', 0U, 1U);
		expect(core::author_source_words_of(core::decide_author_source(facts)).Headline == "GitHub has commits your branch does not.", "one commit is not counted either, as card C counted none");
		facts.UpdatePossible = false;
		source               = core::decide_author_source(facts);
		expect(source.Notice == author_source_notice::github_ahead && source.Offer == author_source_offer::none && !source.OfferEnabled, "where Fetch and Update cannot run it is said and not offered");
		facts.UpdatePossible = true;
		facts.Busy           = true;
		source               = core::decide_author_source(facts);
		expect(source.Offer == author_source_offer::fetch_and_update && !source.OfferEnabled, "while something runs the action stays and cannot be pressed");
		facts.Busy = false;
		// It is the branch that is behind, not the diff: said over the Edit view too.
		facts.Editing = true;
		expect(core::decide_author_source(facts).Notice == author_source_notice::github_ahead && core::decide_author_source(facts).Offer == author_source_offer::fetch_and_update,
			   "GitHub ahead is said over the Edit view as over the diff");
		facts.Editing = false;
		// A head the worktree does not have cannot be counted.
		facts.Hosted = hosted(feedback_head_state::head_missing, 'a', 'e');
		source       = core::decide_author_source(facts);
		words        = core::author_source_words_of(source);
		expect(source.Notice == author_source_notice::github_ahead && source.Offer == author_source_offer::fetch_and_update && words.Headline == "GitHub has commits your branch does not."
				   && words.Line == "Your branch is at aaaaaaa. GitHub's is at eeeeeee.",
			   "a head the worktree lacks offers Fetch and Update, with no count: " + words.Headline);
		// Diverged: nothing here forces or merges.
		facts.Hosted = hosted(feedback_head_state::diverged, 'a', 'e', 1U, 1U);
		source       = core::decide_author_source(facts);
		words        = core::author_source_words_of(source);
		expect(source.Notice == author_source_notice::diverged && source.Offer == author_source_offer::none
				   && words.Headline == "Your branch and GitHub each have commits the other lacks."
				   && words.Line == "Your branch is at aaaaaaa. GitHub's is at eeeeeee. Merge GitHub's branch into yours in your worktree." && words.Offer.empty(),
			   "diverged history is said, with its commits, what to do and no action: " + words.Headline + " " + words.Line);
		// A capture behind its worktree is refreshed before anything is fetched over it.
		facts.Hosted  = hosted(feedback_head_state::behind, 'd', 'e', 0U, 1U);
		facts.Head    = commit('d');
		facts.Differs = true;
		source        = core::decide_author_source(facts);
		words         = core::author_source_words_of(source);
		expect(source.Notice == author_source_notice::capture_behind && source.Offer == author_source_offer::refresh && words.Headline == "This diff is behind your branch.",
			   "one notice at a time, the capture first: " + words.Headline);
		// A full draft has no action: what GitHub has is said before it.
		facts.Kept = 32U;
		source     = core::decide_author_source(facts);
		expect(source.Capture == author_source_capture::full && source.Notice == author_source_notice::github_ahead && source.Offer == author_source_offer::fetch_and_update,
			   "a full draft with GitHub ahead offers the action there is");
	}

	void on_disk()
	{
		// This update's comparisons read the files on disk: never behind.
		auto facts  = core::author_source_facts{ .Live = core::local_comparison::uncommitted, .Shown = 1U, .Latest = 1U, .Kept = 1U, .Ceiling = 32U, .CapturedHead = commit('a'), .Head = commit('d'), .Differs = true };
		auto source = core::decide_author_source(facts);
		expect(source.View == author_source_view::uncommitted && source.OnDisk && source.Right == commit('d') && source.Capture == author_source_capture::current
				   && source.Notice == author_source_notice::none && source.Offer == author_source_offer::none,
			   "files on disk are never behind the worktree, whatever the capture is");
		facts.Live = core::local_comparison::not_pushed;
		expect(core::decide_author_source(facts).View == author_source_view::not_pushed, "Not pushed is its own view");
		facts.Live = core::local_comparison::whole_pull_request;
		source     = core::decide_author_source(facts);
		expect(source.View == author_source_view::whole_pull_request && source.OnDisk && core::author_source_words_of(source) == core::author_source_words{ },
			   "Whole PR over the files on disk says nothing while GitHub agrees");
		// GitHub ahead is flagged over the files on disk as over a capture.
		facts.Hosted         = hosted(feedback_head_state::behind, 'd', 'e', 0U, 2U);
		facts.UpdatePossible = true;
		source               = core::decide_author_source(facts);
		expect(source.Notice == author_source_notice::github_ahead && source.Offer == author_source_offer::fetch_and_update
				   && core::author_source_words_of(source).Headline == "GitHub has commits your branch does not."
				   && core::author_source_words_of(source).Line == "Your branch is at ddddddd. GitHub's is at eeeeeee.",
			   "Fetch and Update is offered over This update's comparisons too");
		// A side that was not read is said so on the second line, never invented.
		facts.Hosted.Local.reset();
		expect(core::author_source_words_of(core::decide_author_source(facts)).Line == "Your branch is at a commit not read. GitHub's is at eeeeeee.", "a commit that was not read is said so");
		expect(core::short_commit_name(commit('f')) == "fffffff", "a commit is named by seven digits");
		expect(core::stable_name(author_source_view::not_pushed) == "not_pushed" && core::stable_name(author_source_capture::full) == "full"
				   && core::stable_name(author_source_offer::fetch_and_update) == "fetch_and_update",
			   "the views, captures and offers keep their names");
		expect(core::stable_name(author_source_notice::none) == "none" && core::stable_name(author_source_notice::capture_behind) == "capture_behind"
				   && core::stable_name(author_source_notice::github_ahead) == "github_ahead" && core::stable_name(author_source_notice::diverged) == "diverged"
				   && core::stable_name(author_source_notice::capture_full) == "capture_full" && core::stable_name(author_source_notice::file_uncommitted) == "file_uncommitted",
			   "the notices keep their names");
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
		facts.Head            = commit('a');
		facts.FileUncommitted = true;
		const auto source     = core::decide_author_source(facts);
		const auto words      = core::author_source_words_of(source);
		expect(source.Capture == author_source_capture::current && source.Notice == author_source_notice::file_uncommitted && source.attention() && source.Offer == author_source_offer::none,
			   "an uncommitted file under a current capture is flagged");
		expect(words.Headline == "This file has uncommitted changes that this diff does not show." && words.Line == "This diff shows your branch at aaaaaaa, as it was captured. Edit shows the changes.",
			   "and said: " + words.Headline + " " + words.Line);
		// The Edit view is where they show: nothing is said over it.
		facts.Editing = true;
		expect(core::decide_author_source(facts).Notice == author_source_notice::none, "the Edit view shows them, so nothing is said there");
		facts.Editing = false;
		// The worktree's own comparisons read the disk: nothing to flag.
		facts.Live = core::local_comparison::whole_pull_request;
		expect(!core::decide_author_source(facts).attention(), "a comparison of the files on disk is not flagged");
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
