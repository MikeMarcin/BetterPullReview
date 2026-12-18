/// \file
/// \brief RFC-BPR-0115 ([[BPR-2068]]). A change run without any file, Git or
/// agent: when one may start and why not, the grant's words, the recorded
/// state and its bounds, the run's changes (created, modified, deleted, a
/// side not known), Revert's plan and its refusals, Keep, the report of
/// what else moved, and the brief a fix run is given.

#include "bpr/core/agent_grant.hpp"
#include "bpr/core/local_draft_change_run.hpp"
#include "bpr/core/local_draft_history.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	auto holds(const std::string_view aText, const std::string_view aPart) -> bool { return aText.find(aPart) != std::string_view::npos; }

	auto bytes(const std::string_view aText) -> std::vector<std::uint8_t> { return { aText.begin(), aText.end() }; }

	auto commit(const char aDigit) -> core::git_commit_oid { return *core::parse_git_commit_oid(std::string(40U, aDigit)); }

	void start_is_decided()
	{
		auto facts = core::change_run_facts{ .Branch = "feature", .SourceBranch = "feature" };
		for (const auto kind : { core::change_run_kind::fix_note, core::change_run_kind::fix_finding, core::change_run_kind::ask_for_change }) {
			expect(core::decide_change_run(kind, facts) == core::change_run_block::none, "a fix run may start on the draft's branch");
		}
		auto review       = facts;
		review.LocalDraft = false;
		expect(core::decide_change_run(core::change_run_kind::ask_for_change, review) == core::change_run_block::pull_request_review, "a pull request review never");
		auto running    = facts;
		running.Running = true;
		expect(core::decide_change_run(core::change_run_kind::fix_note, running) == core::change_run_block::running, "a second run waits");
		expect(core::change_run_block_words(core::change_run_block::running) == core::change_run_exclusion_words, "with the exclusion's reason");
		auto other   = facts;
		other.Branch = "main";
		expect(core::decide_change_run(core::change_run_kind::fix_note, other) == core::change_run_block::other_branch, "another checked-out branch");
		expect(holds(core::change_run_block_words(core::change_run_block::other_branch, "feature"), "feature"), "names the draft's branch");
		auto unsaved         = facts;
		unsaved.UnsavedEdits = true;
		expect(core::decide_change_run(core::change_run_kind::fix_note, unsaved) == core::change_run_block::unsaved_edits, "unsaved edits");
		auto pending           = facts;
		pending.RefreshPending = true;
		expect(core::decide_change_run(core::change_run_kind::ask_for_change, pending) == core::change_run_block::refresh_pending, "a pending refresh");
		// [[BPR-2683]]. A feedback fix runs in a pull request's worktree, where
		// the capture follows the worktree and no Refresh is offered.
		expect(core::decide_change_run(core::change_run_kind::fix_feedback, pending) == core::change_run_block::none, "BPR-2683: a capture behind its worktree does not hold a feedback fix");
		expect(core::decide_change_run(core::change_run_kind::fix_note, pending) == core::change_run_block::refresh_pending
				   && core::decide_change_run(core::change_run_kind::fix_finding, pending) == core::change_run_block::refresh_pending,
			   "BPR-2683: every other change run still waits for the refresh");
		auto asking   = facts;
		asking.Asking = true;
		expect(core::decide_change_run(core::change_run_kind::ask_for_change, asking) == core::change_run_block::asking, "a question or check with the agent");

		// History runs ([[BPR-2070]]) need the candidate's head, committed.
		auto history          = facts;
		history.Head          = commit('a');
		history.CandidateHead = commit('a');
		expect(core::decide_change_run(core::change_run_kind::squash, history) == core::change_run_block::none, "a history run on the candidate's head");
		auto tracked           = history;
		tracked.TrackedChanges = true;
		expect(core::decide_change_run(core::change_run_kind::rebase, tracked) == core::change_run_block::tracked_changes, "uncommitted tracked changes");
		auto moved = history;
		moved.Head = commit('b');
		expect(core::decide_change_run(core::change_run_kind::merge_target, moved) == core::change_run_block::head_not_candidate, "a head that is not the candidate's");
		auto working                 = history;
		working.CandidateUncommitted = true;
		expect(core::decide_change_run(core::change_run_kind::squash, working) == core::change_run_block::candidate_uncommitted, "a candidate with working files");
		for (const auto& [kind, shown] : { std::pair{ core::change_run_kind::fix_note, facts }, std::pair{ core::change_run_kind::squash, history } }) {
			expect(core::change_run_offered(core::decide_change_run(kind, shown)), "every other block leaves the controls shown");
		}
		expect(core::change_run_offered(core::decide_change_run(core::change_run_kind::fix_note, other)), "a blocked run's controls stay shown, saying why");

		// [[BPR-2588]]. Where the author's Git is not qualified (Windows), no
		// change run is offered, whatever else holds; the refusal says why.
		for (const auto kind : { core::change_run_kind::fix_note, core::change_run_kind::fix_finding, core::change_run_kind::ask_for_change, core::change_run_kind::merge_target,
								 core::change_run_kind::squash, core::change_run_kind::rebase }) {
			for (auto unqualified : { facts, history, review, running }) {
				unqualified.AuthorGit = false;
				const auto block      = core::decide_change_run(kind, unqualified);
				expect(block == core::change_run_block::author_git_unqualified, "the platform's reason comes first");
				expect(!core::change_run_offered(block), "and the control is not offered");
			}
		}
		expect(core::stable_name(core::change_run_block::author_git_unqualified) == "author_git_unqualified", "its stable name");
		expect(core::change_run_block_words(core::change_run_block::author_git_unqualified)
				   == "An agent cannot change this worktree here: BPR runs your Git only on macOS and Linux.",
			   "the refusal says plainly why, verbatim");
	}

	void grant_is_worded()
	{
		const auto question = core::worktree_grant_question("Claude", "/Users/me/work", false);
		expect(question == "This lets Claude change files in /Users/me/work and run commands there with your account's rights. Allow for this local draft?", "the question, verbatim");
		expect(holds(core::worktree_grant_question("Claude", "/w", true), "building runs this repository's code"), "with builds on it says so");
		expect(!holds(question, "sandbox") && !holds(core::worktree_grant_tooltip("Claude", true), "sandbox"), "never a sandbox");
		expect(core::edits_worktree_words == "Edits this worktree", "the grant line's fourth value");
		expect(core::stable_name(core::agent_grant_level::edits_worktree) == "edits_worktree", "the fourth level");
		// A pull request's turn never reaches it.
		const auto grant = core::resolve_agent_grant({ .Program = core::agent_program::claude, .Builds = true, .BuildAnswer = true });
		expect(core::grant_level(grant) != core::agent_grant_level::edits_worktree, "a pull request's grant is never the worktree's");
	}

	void state_is_recorded()
	{
		auto attempts = std::vector<core::capture_attempt>{
			{ .Path = "b.txt", .Bytes = bytes("b") },
			{ .Path = "a.txt", .Bytes = bytes("a") },
			{ .Path = "gone.txt", .Bytes = std::nullopt },
			{ .Path = "link", .Captured = false },
			{ .Path = "big.bin", .Bytes = std::vector<std::uint8_t>(core::maximum_recorded_file_bytes + 1U, 0U) },
			{ .Path = "a.txt", .Bytes = bytes("again") },
		};
		auto       refs   = std::vector<core::worktree_ref>{ { .Name = "refs/tags/v1", .Tip = commit('c') }, { .Name = "refs/heads/feature", .Tip = commit('a') } };
		const auto record = core::record_worktree("feature", commit('a'), refs, attempts);
		expect(record.has_value(), "recorded");
		expect(record->Files.size() == 3U && record->Files[0].Path == "a.txt" && record->Files[0].Bytes == bytes("a"), "files by path, the first of a duplicate");
		expect(record->Files[2].Path == "gone.txt" && !record->Files[2].Bytes, "an absent file is recorded as absent");
		expect(record->Uncaptured == std::vector<std::string>{ "big.bin", "link" }, "what could not be captured is named");
		expect(record->Refs.front().Name == "refs/heads/feature", "refs sorted");
		expect(holds(core::uncaptured_question(record->Uncaptured), "big.bin, link") && holds(core::uncaptured_question(record->Uncaptured), "will not be able to revert"),
			   "the question names them");
		// [[BPR-2664]]. More refs than are kept by name no longer refuse the
		// run: they are kept as a count and a digest, and a move is found.
		auto many = std::vector<core::worktree_ref>{ };
		for (auto index = std::size_t{ 0U }; index <= core::maximum_recorded_refs; ++index) {
			many.push_back({ .Name = "refs/tags/t" + std::to_string(index), .Tip = commit('a') });
		}
		many.push_back({ .Name = "refs/heads/feature", .Tip = commit('a') });
		const auto digested = core::record_worktree("feature", commit('a'), many, { });
		expect(digested && digested->Refs.empty() && digested->RefDigest && digested->RefCount == many.size(), "more refs than are named are kept as a count and a digest");
		const auto still = core::report_ref_changes(*digested, "feature", "feature", commit('a'), many);
		expect(!still.UnnamedMoved && !core::reports_unasked(core::change_run_kind::fix_feedback, still), "the same refs match the digest");
		auto own        = many;
		own.back().Tip  = commit('b');
		const auto head = core::report_ref_changes(*digested, "feature", "feature", commit('b'), own);
		expect(head.HeadMoved && !head.UnnamedMoved, "the branch's own head is said by itself, not as an unnamed move");
		auto moved         = many;
		moved.front().Tip  = commit('b');
		const auto unnamed = core::report_ref_changes(*digested, "feature", "feature", commit('a'), moved);
		expect(unnamed.UnnamedMoved && core::reports_unasked(core::change_run_kind::fix_feedback, unnamed), "a moved tag is found");
		const auto lines = core::ref_report_lines(core::change_run_kind::fix_feedback, unnamed);
		expect(lines.size() == 1U && holds(lines.front(), std::to_string(many.size())) && holds(lines.front(), "git stash list"), "and said, with how many there are");
		auto beyond = std::vector<core::worktree_ref>(core::maximum_read_refs + 1U, core::worktree_ref{ .Name = "refs/tags/x", .Tip = commit('a') });
		expect(!core::record_worktree("feature", commit('a'), beyond, { }), "past the read bound refuses");
		// The stash is recorded with them: changes put away leave no file changed.
		const auto parsed = core::parse_worktree_refs(std::string{ "refs/stash" } + '\0' + std::string(40U, 'c') + "\n");
		expect(parsed && parsed->size() == 1U && parsed->front().Name == core::stash_ref, "refs/stash is read");
		const auto before  = *core::record_worktree("feature", commit('a'), { { .Name = "refs/heads/feature", .Tip = commit('a') } }, { });
		const auto stashed = core::report_ref_changes(before, "feature", "feature", commit('a'), std::vector<core::worktree_ref>{ { .Name = "refs/heads/feature", .Tip = commit('a') }, { .Name = "refs/stash", .Tip = commit('c') } });
		const auto said    = core::ref_report_lines(core::change_run_kind::fix_feedback, stashed);
		expect(core::reports_unasked(core::change_run_kind::fix_feedback, stashed) && said.size() == 1U && holds(said.front(), "The stash changed during the run") && holds(said.front(), "git stash list"),
			   "a stash made during the run is reported");
		// A fix on a branch GitHub's is ahead of does not start.
		expect(core::decide_change_run(core::change_run_kind::fix_feedback, { .Branch = "feature", .SourceBranch = "feature", .PullRequestAhead = true }) == core::change_run_block::pull_request_ahead
				   && core::decide_change_run(core::change_run_kind::ask_for_change, { .Branch = "feature", .SourceBranch = "feature", .PullRequestAhead = true }) == core::change_run_block::none
				   && holds(core::change_run_block_words(core::change_run_block::pull_request_ahead), "Fetch and update first"),
			   "a feedback fix waits for a branch GitHub's is ahead of; another run does not");
	}

	void changes_are_compared()
	{
		const auto record = *core::record_worktree("feature", commit('a'), { }, { { .Path = "dirty.txt", .Bytes = bytes("mine") } });
		const auto paths  = core::change_run_paths(record, std::vector<std::string>{ "edited.txt", "dirty.txt" }, std::vector<std::string>{ "new.txt" });
		expect(paths == std::vector<std::string>{ "dirty.txt", "edited.txt", "new.txt" }, "every path once, sorted");
		const auto observed = std::vector<core::change_run_observation>{
			{ .Path = "new.txt", .Before = std::nullopt, .After = bytes("hello") },
			{ .Path = "dirty.txt", .Before = bytes("mine"), .After = bytes("mine") },
			{ .Path = "edited.txt", .Before = bytes("one\n"), .After = bytes("two\n") },
			{ .Path = "removed.txt", .Before = bytes("x"), .After = std::nullopt },
			{ .Path = "unknown.txt", .BeforeKnown = false, .After = bytes("y") },
		};
		const auto changes = core::compare_change_run(observed);
		expect(changes.size() == 4U, "an unchanged file is not listed");
		expect(changes[0].Path == "edited.txt" && changes[0].Kind == core::run_change_kind::modified && changes[0].Revertible, "modified");
		expect(changes[1].Path == "new.txt" && changes[1].Kind == core::run_change_kind::created, "created");
		expect(changes[2].Path == "removed.txt" && changes[2].Kind == core::run_change_kind::deleted, "deleted");
		expect(changes[3].Path == "unknown.txt" && !changes[3].Revertible, "a file not recorded is listed, not revertible");
	}

	void revert_is_decided()
	{
		const auto modified = core::run_change{ .Path = "a", .Kind = core::run_change_kind::modified, .Before = bytes("old"), .After = bytes("new") };
		const auto replace  = core::decide_revert(modified, bytes("new"));
		expect(replace && replace->Write == core::revert_write::replace && replace->Bytes == bytes("old") && replace->Expected == bytes("new"), "restores exactly the recorded bytes");
		expect(core::decide_revert(modified, bytes("newer")).error() == core::revert_refusal::changed_since_run, "refused once the file changed after the run");
		expect(core::decide_revert(modified, std::nullopt).error() == core::revert_refusal::changed_since_run, "refused once it is gone");
		expect(holds(core::revert_refusal_words(core::revert_refusal::changed_since_run), "no longer holds what the run left"), "with the reason");
		const auto created = core::run_change{ .Path = "n", .Kind = core::run_change_kind::created, .Before = std::nullopt, .After = bytes("x") };
		expect(core::decide_revert(created, bytes("x"))->Write == core::revert_write::remove, "a created file is removed");
		const auto deleted = core::run_change{ .Path = "d", .Kind = core::run_change_kind::deleted, .Before = bytes("was"), .After = std::nullopt };
		const auto create  = core::decide_revert(deleted, std::nullopt);
		expect(create && create->Write == core::revert_write::create && create->Bytes == bytes("was"), "a deleted file is restored");
		expect(core::decide_revert(deleted, bytes("someone made it")).error() == core::revert_refusal::changed_since_run, "unless something is there now");
		auto unrecorded       = modified;
		unrecorded.Revertible = false;
		expect(core::decide_revert(unrecorded, bytes("new")).error() == core::revert_refusal::not_recorded, "a file not recorded cannot be reverted");
		auto list = core::with_state({ modified, created }, "n", core::run_change_state::kept);
		expect(core::kept_paths(list) == std::vector<std::string>{ "n" }, "Keep selects the file");
		list = core::with_state(std::move(list), "a", core::run_change_state::reverted);
		expect(core::decide_revert(list[0], bytes("new")).error() == core::revert_refusal::reverted, "not twice");
	}

	void moves_are_reported()
	{
		const auto record = *core::record_worktree("feature", commit('a'),
												   { { .Name = "refs/heads/feature", .Tip = commit('a') }, { .Name = "refs/heads/other", .Tip = commit('b') }, { .Name = "refs/tags/v1", .Tip = commit('c') } }, { });
		const auto after  = std::vector<core::worktree_ref>{ { .Name = "refs/heads/feature", .Tip = commit('d') },
															 { .Name = "refs/heads/other", .Tip = commit('e') },
															 { .Name = "refs/tags/v2", .Tip = commit('d') } };
		const auto report = core::report_ref_changes(record, "feature", "feature", commit('d'), after);
		expect(report.HeadMoved && !report.BranchSwitched, "the head moved");
		expect(report.Others.size() == 3U, "other, v1 and v2");
		expect(core::reports_unasked(core::change_run_kind::fix_note, report), "a fix run reports it");
		const auto lines = core::ref_report_lines(core::change_run_kind::fix_note, report);
		expect(lines.size() == 4U && holds(lines[0], "branch head moved from aaaaaaa to ddddddd"), "the moved head, by commit");
		expect(holds(lines[1], "Branch other moved from bbbbbbb to eeeeeee"), "another branch by name");
		expect(holds(lines[2], "Tag v1 was removed") && holds(lines[3], "Tag v2 was created"), "tags by name");
		expect(core::ref_report_lines(core::change_run_kind::squash, report).size() == 3U, "a history run's own head is its result, not a report");
		const auto quiet = core::report_ref_changes(record, "feature", "feature", commit('a'), record.Refs);
		expect(!core::reports_unasked(core::change_run_kind::fix_note, quiet) && core::ref_report_lines(core::change_run_kind::fix_note, quiet).empty(), "nothing moved, nothing said");
		const auto switched = core::report_ref_changes(record, "feature", "main", commit('a'), record.Refs);
		expect(switched.BranchSwitched && holds(core::ref_report_lines(core::change_run_kind::ask_for_change, switched)[0], "branch main"), "a switched branch is named");
	}

	void requests_are_composed()
	{
		const auto fix = core::compose_change_run_request(
			{ .Kind = core::change_run_kind::fix_note, .Title = "Parser", .SourceBranch = "feature", .Subject = "Handle the empty input.", .Path = "src/p.cpp", .FirstLine = 3U, .LastLine = 5U });
		expect(holds(fix.Instructions, "Make no commit, push, branch change"), "a fix run is told to make no commit, push or branch change");
		expect(holds(fix.Text, "src/p.cpp lines 3-5") && holds(fix.Text, "Handle the empty input."), "what and where");
		expect(fix.Question == "Fix: Handle the empty input.", "the author's turn");
		const auto ask = core::compose_change_run_request({ .Kind = core::change_run_kind::ask_for_change, .Words = "Rename foo to bar.", .Builds = true });
		expect(holds(ask.Text, "the whole change") && ask.Question == "Rename foo to bar.", "the whole change, in the author's words");
		expect(holds(ask.Instructions, "build and run tests"), "builds when granted");
		expect(!holds(ask.Instructions, "sandbox"), "never a sandbox");
	}

	/// [[BPR-2602]], owner 2026-12-10: "check box is right after you start
	/// the merge. Where the push will show up... like github auto-merge
	/// option". A clean merge is offered for Push, or pushed when this run
	/// chose so; a branch that moved on GitHub is never pushed over; a merge
	/// that did not finish offers nothing.
	void the_update_push_is_decided()
	{
		auto report    = core::change_run_ref_report{ .HeadMoved = true, .HeadBefore = commit('a'), .HeadAfter = commit('b'), .BranchAfter = "feature" };
		auto clean     = core::local_worktree_status{ .Branch = "feature", .Head = commit('b') };
		auto untracked = clean;
		untracked.Unstaged.push_back({ .Path = "notes.txt", .Status = core::local_file_status::untracked });
		expect(core::update_settled(report, clean) && core::update_settled(report, untracked), "a merge committed on the branch settles; untracked files do not matter");
		auto conflicted = clean;
		conflicted.Unstaged.push_back({ .Path = "a.cpp", .Status = core::local_file_status::unmerged });
		auto staged = clean;
		staged.Staged.push_back({ .Path = "a.cpp", .Status = core::local_file_status::modified });
		auto still              = report;
		still.HeadMoved         = false;
		auto switched           = report;
		switched.BranchSwitched = true;
		auto other              = report;
		other.Others.push_back({ .Name = "refs/heads/main", .Before = commit('c'), .After = commit('d') });
		expect(!core::update_settled(report, conflicted) && !core::update_settled(report, staged) && !core::update_settled(still, clean) && !core::update_settled(switched, clean)
				   && !core::update_settled(other, clean),
			   "conflicts, uncommitted work, nothing merged, another branch: not settled");

		const auto ahead    = core::local_push_decision{ .State = core::local_push_state::ahead, .Offered = true, .Default = true };
		const auto diverged = core::local_push_decision{ .State = core::local_push_state::diverged };
		const auto unread   = core::local_push_decision{ };
		expect(core::decide_update_push(true, false, ahead) == core::update_push_step::offer, "unchecked: Push is offered and the author presses it");
		expect(core::decide_update_push(true, true, ahead) == core::update_push_step::push, "checked: this run's merge is pushed");
		expect(core::decide_update_push(true, true, diverged) == core::update_push_step::refused, "checked, but GitHub's branch moved: refused, never forced");
		expect(core::decide_update_push(true, false, diverged) == core::update_push_step::offer, "unchecked and moved: Push's own refusal speaks when pressed");
		expect(core::decide_update_push(true, true, unread) == core::update_push_step::none, "not read yet: nothing decided");
		expect(core::decide_update_push(false, true, ahead) == core::update_push_step::unfinished, "an unfinished merge pushes nothing, chosen or not");
		expect(core::update_push_words(core::update_push_step::refused, "main").find("moved") != std::string::npos
				   && core::update_push_words(core::update_push_step::offer, "main").find("Push") != std::string::npos
				   && core::update_push_words(core::update_push_step::unfinished, "main").find("Nothing was pushed") != std::string::npos
				   && core::update_push_words(core::update_push_step::none, "main").empty(),
			   "the row's words");
		expect(core::update_push_when_done_words == "Push when the merge finishes", "the choice's label");
	}

	/// [[BPR-2602]], owner 2026-12-09. Update from target with agent is an
	/// author change run in the author's own worktree: offered only there and
	/// where the author's Git is qualified, started under the history runs'
	/// rules, and briefed to fetch and merge with no push of any kind.
	void update_from_target_is_decided()
	{
		const auto offered = core::update_from_target_facts{ .AuthorGit = true, .OwnPullRequest = true, .Worktree = true, .TargetRef = "main" };
		expect(core::update_from_target_offered(offered), "a pull request the author opened, in their own worktree, offers the update");
		auto windows            = offered;
		windows.AuthorGit       = false;
		auto reviewer           = offered;
		reviewer.OwnPullRequest = false;
		auto noWorktree         = offered;
		noWorktree.Worktree     = false;
		auto noTarget           = offered;
		noTarget.TargetRef.clear();
		for (const auto& absent : { windows, reviewer, noWorktree, noTarget }) {
			expect(!core::update_from_target_offered(absent), "absent without the author's Git (Windows), their own pull request, their worktree or a target");
		}
		expect(core::update_from_target_offered(offered) == core::update_from_target_offered(offered), "equal facts decide equally");
		expect(core::history_run(core::change_run_kind::update_from_target), "the update is a history run");
		expect(core::stable_name(core::change_run_kind::update_from_target) == "update_from_target" && core::change_run_words(core::change_run_kind::update_from_target) == "Update from target",
			   "its stable name and words");

		// It starts under the history runs' preconditions.
		auto facts          = core::change_run_facts{ .Branch = "feature", .SourceBranch = "feature" };
		facts.Head          = core::parse_git_commit_oid(std::string(40U, 'a'));
		facts.CandidateHead = facts.Head;
		expect(core::decide_change_run(core::change_run_kind::update_from_target, facts) == core::change_run_block::none, "on the candidate's head, committed, it may start");
		auto tracked           = facts;
		tracked.TrackedChanges = true;
		expect(core::decide_change_run(core::change_run_kind::update_from_target, tracked) == core::change_run_block::tracked_changes, "not over uncommitted tracked changes");
		auto moved = facts;
		moved.Head = core::parse_git_commit_oid(std::string(40U, 'b'));
		expect(core::decide_change_run(core::change_run_kind::update_from_target, moved) == core::change_run_block::head_not_candidate, "not from a head that moved");
		auto unqualified      = facts;
		unqualified.AuthorGit = false;
		expect(!core::change_run_offered(core::decide_change_run(core::change_run_kind::update_from_target, unqualified)), "and not at all where the author's Git is not qualified");

		// AC2. Its contract is the change run's, told once: fetch and merge,
		// never push. Nothing in it asks for a push.
		const auto update = core::compose_change_run_request({ .Kind             = core::change_run_kind::update_from_target,
															   .Title            = "Parser",
															   .SourceBranch     = "feature",
															   .PullRequest      = 7U,
															   .TargetRepository = "github.com/acme/parser",
															   .TargetRef        = "main",
															   .ExpectedHead     = std::string(40U, 'a'),
															   .Guidance         = "TEAM_GUIDANCE" });
		expect(holds(update.Instructions, "fetch the pull request's target branch and to merge it") && holds(update.Instructions, "you must not push"),
			   "it may fetch and merge with the author's Git, and must not push");
		expect(holds(update.Instructions, "Never force") && holds(update.Instructions, "write to the target branch"), "never force or write to the target");
		expect(!holds(update.Instructions, "Make no commit"), "it is not told a fix run's no-commit rule, which would forbid the merge");
		for (const auto* const part : { "Push only", "push the resulting", "fast-forward push", "Push the" }) {
			expect(!holds(update.Instructions, part) && !holds(update.Text, part), "nothing asks it to push");
		}
		expect(holds(update.Text, std::string{ core::update_target_line } + "main\n") && holds(update.Text, "Pull request: #7") && holds(update.Text, "github.com/acme/parser")
				   && holds(update.Text, "Expected head: " + std::string(40U, 'a')) && holds(update.Text, "Update guidance:\nTEAM_GUIDANCE"),
			   "the binding: pull request, target repository and branch, the expected head, and the author's guidance");
		expect(update.Question == "Update from main", "the author's turn");
		expect(update == core::compose_change_run_request({ .Kind = core::change_run_kind::update_from_target, .Title = "Parser", .SourceBranch = "feature", .PullRequest = 7U, .TargetRepository = "github.com/acme/parser", .TargetRef = "main", .ExpectedHead = std::string(40U, 'a'), .Guidance = "TEAM_GUIDANCE" }),
			   "equal inputs, equal request");
		expect(core::ref_report_lines(core::change_run_kind::update_from_target, { .HeadMoved = true }).empty() && !core::reports_unasked(core::change_run_kind::update_from_target, { .HeadMoved = true }),
			   "the merge moving the head is its result, not something unasked");
		expect(holds(core::update_from_target_tooltip("Claude", "main"), "Nothing is pushed"), "the control says it pushes nothing");
	}
	void history_is_observed()
	{
		using kind        = core::change_run_kind;
		auto       target = core::history_target{ .Head = commit('b'), .Base = commit('a'), .Remote = "origin", .Target = "main", .HostedCommits = true };
		const auto status = core::local_worktree_status{ .Branch = "feature", .Head = commit('c') };
		const auto refs   = core::change_run_ref_report{ .HeadMoved = true, .HeadBefore = target.Head, .HeadAfter = status.Head };
		for (auto operation : { kind::merge_target, kind::rebase, kind::squash }) {
			const auto question = core::history_question(operation, target);
			expect(holds(question, "force push") == (operation != kind::merge_target), "only a rewrite of hosted commits warns");
			auto facts = core::change_run_facts{ .Branch = "feature", .SourceBranch = "feature", .Head = target.Head, .CandidateHead = target.Head };
			expect(core::decide_change_run(operation, facts) == core::change_run_block::none, "a clean candidate may start");
			facts.TrackedChanges = true;
			expect(core::decide_change_run(operation, facts) == core::change_run_block::tracked_changes, "no uncommitted tracked changes");
			facts.TrackedChanges = false;
			facts.Head           = status.Head;
			expect(core::decide_change_run(operation, facts) == core::change_run_block::head_not_candidate, "stale head");
			const auto stopped = core::assess_history(operation, target, refs, status, { .InProgress = "rebase in progress", .Complete = true });
			expect(!stopped.After && holds(stopped.Lines.back(), "rebase in progress"), "an incomplete run yields no candidate");
			const auto request = core::compose_change_run_request({ .Kind = operation, .SourceBranch = "feature", .Subject = std::string(40U, 'a'), .TargetRepository = "origin", .TargetRef = "main", .ExpectedHead = std::string(40U, 'b') });
			expect(core::history_question_summary(request.Question) == std::string{ core::change_run_words(operation) } + " from bbbbbbb", "the chat abbreviates only a complete history question");
			expect(holds(request.Instructions, "Do not push") && holds(request.Question, std::string(40U, 'b')) && holds(request.Text, "Target remote: origin"), "record the head and bind the operation");
		}
		target.HostedCommits = false;
		expect(core::history_question(kind::rebase, target).empty(), "a local branch needs no force-push acknowledgement");
		expect(!core::history_question(kind::rebase, target, target.Head).empty() && core::history_question(kind::rebase, target, target.Base).empty(), "a tracking ref also records previous publication");
		for (auto operation : { kind::merge_target, kind::rebase }) {
			auto       observed = core::history_observation{ .Complete = true, .DraftPaths = { "z", "a", "f", "a" }, .TargetPaths = { "f", "b", "a", "a" }, .TargetTip = commit('d') };
			const auto result   = core::assess_history(operation, target, refs, status, observed);
			expect(result.After == status.Head && result.Combined == std::vector<std::string>{ "a", "f" } && !result.SameMaterial, "every path changed on both sides, ordered once");
		}
		for (bool same : { false, true }) {
			const auto result = core::assess_history(kind::squash, target, refs, status, { .Complete = true, .Identical = same, .Before = 3U, .After = 1U });
			expect(result.After == status.Head && result.SameMaterial == same && holds(result.Lines.back(), "3 commits became 1"), "the tree, not the answer, determines what stays attached");
		}
	}
} // namespace

auto main() -> int
{
	history_is_observed();
	start_is_decided();
	grant_is_worded();
	state_is_recorded();
	changes_are_compared();
	revert_is_decided();
	moves_are_reported();
	requests_are_composed();
	update_from_target_is_decided();
	the_update_push_is_decided();
	return EXIT_SUCCESS;
}
