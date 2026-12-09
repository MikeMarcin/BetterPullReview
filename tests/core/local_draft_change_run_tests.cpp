/// \file
/// \brief RFC-BPR-0115 ([[BPR-2068]]). A change run without any file, Git or
/// agent: when one may start and why not, the grant's words, the recorded
/// state and its bounds, the run's changes (created, modified, deleted, a
/// side not known), Revert's plan and its refusals, Keep, the report of
/// what else moved, and the brief a fix run is given.

#include "bpr/core/agent_grant.hpp"
#include "bpr/core/local_draft_change_run.hpp"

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
		auto many = std::vector<core::worktree_ref>(core::maximum_recorded_refs + 1U, core::worktree_ref{ .Name = "x", .Tip = commit('a') });
		expect(!core::record_worktree("feature", commit('a'), many, { }), "too many refs refuses");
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
} // namespace

auto main() -> int
{
	start_is_decided();
	grant_is_worded();
	state_is_recorded();
	changes_are_compared();
	revert_is_decided();
	moves_are_reported();
	requests_are_composed();
	return EXIT_SUCCESS;
}
