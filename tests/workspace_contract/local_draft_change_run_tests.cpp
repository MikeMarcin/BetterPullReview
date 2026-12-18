#include "../sqlite_contract/scratch_root.hpp"
#include "../support/test_expectation.hpp"
#include "bpr/adapters/git/installed_author_git.hpp"
#include "bpr/application/local_changes_host.hpp"
#include "bpr/application/local_draft_change_host.hpp"
#include "bpr/core/diff_line_matcher.hpp"
#include "workspace_fixture.hpp"

#include <algorithm>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <functional>
#include <iostream>
#include <set>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief RFC-BPR-0115 ([[BPR-2068]]) on real repositories made by the
/// build's Git, through the author-Git reads, the worktree file port and
/// `local_draft_change_host`, with fixture agents that act on the worktree as
/// an agent would: the Edits this worktree question (declined, then allowed
/// and remembered); a run that edits, creates and deletes files, listed
/// against the state recorded before it; Keep selecting a file; Revert
/// restoring exactly the recorded bytes, removing a created file, restoring a
/// deleted one and refusing a file changed after the run; a run that moves
/// the head and one that moves another branch and a tag, each reported by
/// name; a file that cannot be recorded asked about before anything runs;
/// the exclusions while a run is running; and a start refused before any
/// agent is asked.

namespace {
	using namespace bpr;
	using tests::expect;
	using tests::workspace_contract::git_runner;
	using tests::workspace_contract::read_file;
	using tests::workspace_contract::write_file;

	class queue final : public application::effect_executor, public application::decision_executor
	{
	public:
		void                              post(std::function<void()> aTask) override { Tasks.push_back(std::move(aTask)); }
		std::deque<std::function<void()>> Tasks;
	};

	class recorder final : public application::local_change_port
	{
	public:
		void publish(const application::local_change_projection& aProjection) override { Last = aProjection; }
		void record(const application::local_change_turn& aTurn) override { Turns.push_back(aTurn); }
		void keep(const std::string& aPath) override { Kept.push_back(aPath); }
		void reverted(const std::string& aPath) override { Reverted.push_back(aPath); }

		application::local_change_projection        Last;
		std::vector<application::local_change_turn> Turns;
		std::vector<std::string>                    Kept;
		std::vector<std::string>                    Reverted;
	};

	class changes_recorder final : public application::local_changes_port
	{
	public:
		void                                  publish(const application::local_changes_projection& aProjection) override { Last = aProjection; }
		application::local_changes_projection Last;
	};

	struct course
	{
		const git_runner&                                Git;
		std::filesystem::path                            Root;
		std::filesystem::path                            Work;
		std::unique_ptr<application::author_git_port>    Author;
		std::unique_ptr<application::worktree_file_port> Files;
		queue                                            Effects;
		queue                                            Decisions;
		queue                                            Agents;
		recorder                                         Port;
		std::set<std::string>                            Granted;
		core::change_run_facts                           Facts;
		/// What the fixture agent does in the worktree when it runs.
		std::function<void(const application::local_draft_agent_run&)> Act;
		std::vector<application::local_draft_agent_run>                Runs;
		std::unique_ptr<application::local_draft_change_host>          Host;

		void drain()
		{
			while (!Effects.Tasks.empty() || !Decisions.Tasks.empty() || !Agents.Tasks.empty()) {
				for (auto* lane : { &Effects, &Agents, &Decisions }) {
					while (!lane->Tasks.empty()) {
						auto task = std::move(lane->Tasks.front());
						lane->Tasks.pop_front();
						task();
					}
				}
			}
		}

		/// Runs every lane but the agent's: the run stays with the agent.
		void drain_until_agent()
		{
			while (!Effects.Tasks.empty() || !Decisions.Tasks.empty()) {
				for (auto* lane : { &Effects, &Decisions }) {
					while (!lane->Tasks.empty()) {
						auto task = std::move(lane->Tasks.front());
						lane->Tasks.pop_front();
						task();
					}
				}
			}
		}

		[[nodiscard]] auto view() const -> const application::local_change_projection& { return Port.Last; }

		[[nodiscard]] auto out(std::initializer_list<std::string_view> aArguments) const -> std::string { return Git.output(Work, aArguments, Root / "out.txt"); }

		void ask(const core::change_run_kind aKind, std::string aWords)
		{
			Host->start({ .Kind = aKind, .Words = std::move(aWords), .Subject = "Handle the empty input." }, { .Agent = "fixture", .AgentName = "Fixture agent", .Profile = 1U });
		}
	};

	void commit_file(const git_runner& aGit, const std::filesystem::path& aDirectory, const std::string& aPath, const std::string& aText, const std::string& aMessage)
	{
		write_file(aDirectory / aPath, aText);
		aGit(aDirectory, { "add", aPath });
		aGit(aDirectory, { "commit", "--quiet", "-m", aMessage });
	}

	[[nodiscard]] auto change_of(const application::local_change_projection& aView, const std::string_view aPath) -> const core::run_change*
	{
		const auto found = std::ranges::find(aView.Changes, aPath, &core::run_change::Path);
		return found == aView.Changes.end() ? nullptr : &*found;
	}

	[[nodiscard]] auto text(const std::optional<std::vector<std::uint8_t>>& aBytes) -> std::string { return aBytes ? std::string{ aBytes->begin(), aBytes->end() } : std::string{ "<absent>" }; }

	void grant_is_asked_once(course& aCourse)
	{
		aCourse.ask(core::change_run_kind::ask_for_change, "Rename parse to read.");
		aCourse.drain();
		expect(aCourse.view().Stage == application::local_change_stage::granting, "the first change run asks");
		expect(aCourse.view().GrantQuestion == "This lets Fixture agent change files in " + aCourse.Work.string() + " and run commands there with your account's rights. Allow for this local draft?",
			   "the question names the agent and the worktree");
		aCourse.Host->answer_grant(false);
		aCourse.drain();
		expect(aCourse.view().Stage == application::local_change_stage::idle && aCourse.Runs.empty(), "declining starts nothing");
		expect(!aCourse.Host->granted("fixture"), "and grants nothing");
	}

	void edits_creates_and_deletes(course& aCourse)
	{
		// Before the run: one uncommitted edit the run changes, one it leaves.
		write_file(aCourse.Work / "dirty.txt", "mine, not committed\n");
		write_file(aCourse.Work / "other.txt", "also mine\n");
		aCourse.Act = [&aCourse](const application::local_draft_agent_run& aRun) {
			expect(aRun.Change && aRun.Folder == aCourse.Work.string(), "the run works in the worktree");
			expect(aRun.Prompt.find("Rename parse to read.") != std::string::npos && aRun.Instructions.find("Make no commit, push, branch change") != std::string::npos,
				   "it is told what to change and to make no commit");
			write_file(aCourse.Work / "src" / "parse.cpp", "int read();\n");
			write_file(aCourse.Work / "dirty.txt", "the agent's\n");
			write_file(aCourse.Work / "src" / "new.cpp", "int added;\n");
			std::filesystem::remove(aCourse.Work / "gone.txt");
		};
		aCourse.ask(core::change_run_kind::ask_for_change, "Rename parse to read.");
		aCourse.drain();
		aCourse.Host->answer_grant(true);
		aCourse.drain_until_agent();
		expect(aCourse.view().Stage == application::local_change_stage::running, "the run is with the agent");
		expect(application::running(aCourse.view()), "running: Save, Commit and Push say why");
		aCourse.ask(core::change_run_kind::ask_for_change, "Another.");
		expect(aCourse.view().Failure == core::change_run_exclusion_words, "a second change run is unavailable with the reason");
		aCourse.drain();
		expect(aCourse.Host->granted("fixture"), "the answer is remembered for this draft and agent");
		expect(aCourse.view().Stage == application::local_change_stage::idle && aCourse.Runs.size() == 1U, "the run ended");
		const auto& view = aCourse.view();
		expect(view.Changes.size() == 4U, "every file that differs from the record, and no other");
		expect(change_of(view, "other.txt") == nullptr, "an uncommitted edit the run left alone is not the run's");
		expect(change_of(view, "src/parse.cpp")->Kind == core::run_change_kind::modified, "edited");
		expect(change_of(view, "src/new.cpp")->Kind == core::run_change_kind::created, "created");
		expect(change_of(view, "gone.txt")->Kind == core::run_change_kind::deleted, "deleted");
		expect(text(change_of(view, "dirty.txt")->Before) == "mine, not committed\n", "an uncommitted file's recorded bytes are the record's");
		expect(view.Report.empty() && !view.Unasked, "nothing else moved");
		// [[BPR-2664]]. The refusals before it are kept as turns of their own.
		expect(std::ranges::count_if(aCourse.Port.Turns, [](const application::local_change_turn& aTurn) { return !aTurn.NotStarted; }) == 1 && aCourse.Port.Turns.back().Question == "Rename parse to read."
				   && aCourse.Port.Turns.back().Answer == "Renamed.",
			   "the Changes session's turn");

		aCourse.Host->keep("src/parse.cpp");
		aCourse.drain();
		expect(aCourse.Port.Kept == std::vector<std::string>{ "src/parse.cpp" } && change_of(aCourse.view(), "src/parse.cpp")->State == core::run_change_state::kept,
			   "Keep selects the file for the successor");

		aCourse.Host->revert("dirty.txt");
		aCourse.Host->revert("src/new.cpp");
		aCourse.Host->revert("gone.txt");
		aCourse.drain();
		expect(read_file(aCourse.Work / "dirty.txt") == "mine, not committed\n", "Revert restores exactly the recorded bytes");
		expect(!std::filesystem::exists(aCourse.Work / "src" / "new.cpp"), "Revert removes a file the run created");
		expect(read_file(aCourse.Work / "gone.txt") == "committed and gone\n", "Revert restores a file the run deleted");
		expect(aCourse.Port.Reverted.size() == 3U && change_of(aCourse.view(), "gone.txt")->State == core::run_change_state::reverted, "each is marked reverted");

		// A file changed after the run is not overwritten.
		aCourse.Host->show("src/parse.cpp");
		aCourse.drain();
		expect(aCourse.view().Presented && aCourse.view().Presented->Path == "src/parse.cpp", "a change's difference is shown in the viewer");
		write_file(aCourse.Work / "src" / "parse.cpp", "int read(); // and mine\n");
		aCourse.Host->revert("src/parse.cpp");
		aCourse.drain();
		expect(aCourse.view().RevertPath == "src/parse.cpp" && aCourse.view().RevertRefusal.find("no longer holds what the run left") != std::string::npos, "refused with the reason");
		expect(read_file(aCourse.Work / "src" / "parse.cpp") == "int read(); // and mine\n", "and nothing written");
	}

	void head_and_refs_reported(course& aCourse)
	{
		aCourse.Git(aCourse.Work, { "checkout", "--quiet", "--", "." });
		aCourse.Git(aCourse.Work, { "clean", "--quiet", "-fd" });
		aCourse.Act = [&aCourse](const application::local_draft_agent_run&) {
			commit_file(aCourse.Git, aCourse.Work, "src/commit.cpp", "int committed;\n", "A commit the run was told not to make");
			aCourse.Git(aCourse.Work, { "branch", "--quiet", "-f", "other", "HEAD" });
			aCourse.Git(aCourse.Work, { "tag", "v9" });
		};
		aCourse.ask(core::change_run_kind::fix_note, { });
		aCourse.drain();
		const auto& view = aCourse.view();
		expect(view.Unasked && view.Report.size() == 3U, "the moved head, the other branch and the tag");
		expect(view.Report[0].find("The branch head moved from") != std::string::npos, "the moved head");
		expect(view.Report[1].find("Branch other moved from") != std::string::npos, "another branch, by name");
		expect(view.Report[2].find("Tag v9 was created at") != std::string::npos, "a tag, by name");
		expect(change_of(view, "src/commit.cpp") != nullptr, "and the committed file is among the run's changes");
	}

	void uncaptured_is_asked(course& aCourse)
	{
#if defined(_WIN32)
		// [[BPR-2603]]. A symbolic link needs the privilege or Developer Mode
		// on Windows; without it this row says so and the course goes on.
		auto linked = std::error_code{ };
		std::filesystem::create_symlink("parse.cpp", aCourse.Work / "src" / "link.cpp", linked);
		if (linked) {
			std::cout << "uncaptured-is-asked:skipped (this account cannot make a symbolic link: " << linked.message() << ")\n";
			return;
		}
#else
		std::filesystem::create_symlink("parse.cpp", aCourse.Work / "src" / "link.cpp");
#endif
		aCourse.Act     = [](const application::local_draft_agent_run&) { expect(false, "nothing runs once the author declines"); };
		const auto runs = aCourse.Runs.size();
		aCourse.ask(core::change_run_kind::ask_for_change, "Anything.");
		aCourse.drain();
		expect(aCourse.view().Stage == application::local_change_stage::confirming && aCourse.view().ConfirmQuestion.find("src/link.cpp") != std::string::npos,
			   "a file that cannot be recorded is named before the run");
		aCourse.Host->answer_confirm(false);
		aCourse.drain();
		expect(aCourse.Runs.size() == runs && aCourse.view().Stage == application::local_change_stage::idle, "declined: nothing runs");
		std::filesystem::remove(aCourse.Work / "src" / "link.cpp");
	}

	void refused_before_asking(course& aCourse)
	{
		const auto runs      = aCourse.Runs.size();
		aCourse.Facts.Branch = "main";
		aCourse.ask(core::change_run_kind::ask_for_change, "Anything.");
		aCourse.drain();
		expect(aCourse.Runs.size() == runs && aCourse.view().Failure.find("Check out feature first") != std::string::npos, "another checked-out branch refuses with the reason");
		// [[BPR-2664]]. And it is shown as a run that did not start, and kept.
		expect(aCourse.view().Refused == std::optional{ core::change_run_kind::ask_for_change } && !aCourse.view().Ended && !aCourse.Port.Turns.empty() && aCourse.Port.Turns.back().NotStarted
				   && aCourse.Port.Turns.back().Answer == "BetterPullReview did not start this run. " + aCourse.view().Failure,
			   "the refusal is the projection's and a turn in BetterPullReview's own words");
		aCourse.Facts.Branch     = "feature";
		aCourse.Facts.LocalDraft = false;
		aCourse.ask(core::change_run_kind::ask_for_change, "Anything.");
		aCourse.drain();
		expect(aCourse.Runs.size() == runs, "a pull request review is never given the grant");
		aCourse.Facts.LocalDraft = true;
	}

	/// [[BPR-2070]]. Each operation starts with a new, isolated draft. The
	/// agent's fixed answer claims no result that Git could confirm for us.
	void history_course(course& aCourse, const core::change_run_kind aKind, const bool aAdverse, const std::string& aName)
	{
		using kind       = core::change_run_kind;
		auto& c          = aCourse;
		c.Work           = c.Root / aName;
		const auto& work = c.Work;
		std::filesystem::create_directory(work);
		c.Git(work, { "init", "--quiet", "-b", "main" });
		c.Git(work, { "config", "user.name", "Fixture author" });
		c.Git(work, { "config", "user.email", "author@example.invalid" });
		const auto body = std::string{ "1\n2\n3\n4\n5\n6\n7\n8\n9\n" };
		commit_file(c.Git, work, "shared.txt", "first\n" + body + "last\n", "Base");
		const auto base = c.out({ "rev-parse", "HEAD" });
		c.Git(work, { "branch", "feature" });
		commit_file(c.Git, work, "shared.txt", "first\n" + body + "target\n", "Target");
		c.Git(work, { "update-ref", "refs/remotes/origin/main", "HEAD" });
		c.Git(work, { "checkout", "--quiet", "feature" });
		const auto material = "draft\n" + body + "last\n";
		commit_file(c.Git, work, "shared.txt", material, "Draft");
		commit_file(c.Git, work, "extra.txt", "present\n", "Extra");
		const auto head = c.out({ "rev-parse", "HEAD" });
		c.Git(work, { "update-ref", "refs/remotes/origin/feature", head });
		const auto target = core::history_target{ .Head = *core::parse_git_commit_oid(head), .Base = *core::parse_git_commit_oid(base), .Remote = "origin", .Target = "main", .HostedCommits = true };
		c.Facts           = { .Branch = "feature", .SourceBranch = "feature", .Head = target.Head, .CandidateHead = target.Head };
		c.Host->open({ .Draft = "abc123456789abcdef0123456789abcd", .Worktree = work.string(), .SourceBranch = "feature", .Title = "History" });
		c.Host->set_grant("fixture", true);
		c.drain();
		const auto runs  = c.Runs.size();
		const auto start = [&] {
			c.Host->start({ .Kind = aKind, .Subject = base, .TargetRepository = "origin", .TargetRef = "main", .ExpectedHead = head, .History = target }, { .Agent = "fixture", .AgentName = "Fixture agent", .Profile = 1U });
			c.drain();
		};
		c.Act = [&](const application::local_draft_agent_run& aRun) {
			expect(aRun.Git && aRun.RewriteHistory == core::rewrites_commits(aKind), "the fixture receives only this operation's Git allowance");
			expect(aRun.Prompt.find("\nExpected head: " + head + "\n") != std::string::npos && aRun.Prompt.find("\nTarget remote: origin\nTarget branch: main") != std::string::npos, "the bound inputs reach the agent as separate lines");
			if (aKind == kind::merge_target) {
				c.Git(work, { "merge", "--quiet", "--no-ff", aAdverse ? "--no-commit" : "--no-edit", "origin/main" });
			} else if (aKind == kind::rebase) {
				c.Git(work, { "rebase", "--quiet", "origin/main" });
			} else {
				if (aAdverse) {
					write_file(work / "extra.txt", "changed\n");
					c.Git(work, { "add", "extra.txt" });
				}
				const auto tree     = c.out({ "write-tree" });
				const auto squashed = c.out({ "commit-tree", tree, "-p", base, "-m", "Combined" });
				c.Git(work, { "update-ref", "refs/heads/feature", squashed, head });
			}
		};
		if (aKind == kind::rebase) {
			c.Git(work, { "checkout", "--quiet", "main" });
			start();
			expect(c.Runs.size() == runs && !c.view().Failure.empty(), "the worker refuses a switched branch even with stale presentation facts");
			c.Git(work, { "checkout", "--quiet", "feature" });
			c.Git(work, { "commit", "--quiet", "--allow-empty", "-m", "Moved" });
			const auto moved = c.out({ "rev-parse", "HEAD" });
			start();
			expect(c.Runs.size() == runs && !c.view().Failure.empty(), "the worker refuses a new head");
			c.Git(work, { "update-ref", "refs/heads/feature", head, moved });
		}
		start();
		if (core::rewrites_commits(aKind)) {
			expect(c.view().Stage == application::local_change_stage::confirming && c.view().ConfirmQuestion.find("force push") != std::string::npos && c.Runs.size() == runs, "a hosted rewrite waits first");
			c.Host->answer_confirm(false);
			c.drain();
			expect(c.Runs.size() == runs && c.out({ "rev-parse", "HEAD" }) == head, "declining leaves history unchanged");
			start();
			write_file(work / "shared.txt", "edit before confirmation\n");
			c.Host->answer_confirm(true);
			c.drain();
			expect(!c.view().Failure.empty() && c.Runs.size() == runs, "a later edit blocks even an accepted rewrite");
			write_file(work / "shared.txt", material);
			start();
			c.Host->answer_confirm(true);
			c.drain();
		}
		c.Act = { };
		expect(c.Runs.size() == runs + 1 && !c.Port.Turns.empty(), "the confirmed run or merge ran exactly once");
		const auto& turn = c.Port.Turns.back();
		expect(turn.Question.find(head) != std::string::npos && turn.History && turn.History->Before == target.Head, "the record retains the full previous head");
		const auto& report = *turn.History;
		expect(c.out({ "rev-parse", "origin/feature" }) == head, "nothing was pushed");
		expect(std::ranges::none_of(c.view().Changes, [](const auto& aChange) { return aChange.Revertible; }), "committed history never offers Revert");
		if (aKind == kind::merge_target && aAdverse) {
			expect(!report.After && !c.view().Settled && report.Lines.back().find("Merge in progress") != std::string::npos && report.Lines.back().find("merg", 20U) != std::string::npos, "a resolved index with MERGE_HEAD is still in progress in Git's own words");
			return;
		}
		expect(report.After == core::parse_git_commit_oid(c.out({ "rev-parse", "HEAD" })) && c.view().Settled, "Git confirms the clean new head");
		if (aKind == kind::squash) {
			expect(report.SameMaterial != aAdverse && report.Lines.back().find("2 commits became 1") != std::string::npos, "same and changed content are distinguished and commits counted");
		} else {
			expect(report.Combined == std::vector<std::string>{ "shared.txt" } && report.TargetTip == core::parse_git_commit_oid(c.out({ "rev-parse", "origin/main" })), "the report names only shared files and the integrated target");
		}
	}

	/// [[BPR-2664]] (owner, 2026-12-17: "I never got to see any work product
	/// of addressing the feedback to fix … just a black hole of visibility").
	/// A feedback fix that does not start says so and is kept as a turn; one
	/// on a branch GitHub's is ahead of does not start, decided again from a
	/// fresh read; a stash made by the run is reported; a worktree with more
	/// refs than are named still runs; and a run in flight is not let go
	/// when its draft is opened again.
	void feedback_fix_visibility(course& aCourse)
	{
		aCourse.Git(aCourse.Work, { "checkout", "--quiet", "feature" });
		aCourse.Git(aCourse.Work, { "checkout", "--quiet", "--", "." });
		aCourse.Git(aCourse.Work, { "clean", "--quiet", "-fd" });
		const auto fix = [&aCourse] {
			aCourse.Host->start({ .Kind = core::change_run_kind::fix_feedback, .Subject = "2 items" }, { .Agent = "fixture", .AgentName = "Fixture agent", .Profile = 1U });
		};
		// The pull request is ahead: nothing runs, and it is said and kept.
		auto runs                      = aCourse.Runs.size();
		auto turns                     = aCourse.Port.Turns.size();
		aCourse.Facts.PullRequestAhead = true;
		fix();
		aCourse.drain();
		expect(aCourse.Runs.size() == runs && aCourse.view().Stage == application::local_change_stage::idle && aCourse.view().Refused == std::optional{ core::change_run_kind::fix_feedback }
				   && !aCourse.view().Ended && aCourse.view().Failure.find("Fetch and update first") != std::string::npos,
			   "a fix on a branch GitHub's is ahead of does not start, and the projection says a run was refused and why: " + aCourse.view().Failure);
		expect(aCourse.Port.Turns.size() == turns + 1U && aCourse.Port.Turns.back().NotStarted && aCourse.Port.Turns.back().Kind == core::change_run_kind::fix_feedback
				   && aCourse.Port.Turns.back().Answer.starts_with("BetterPullReview did not start this run.") && !aCourse.Port.Turns.back().Question.empty(),
			   "and it is kept as a turn in BetterPullReview's own words");
		// Another kind of run is not stopped by it.
		aCourse.Act = [](const application::local_draft_agent_run&) { };
		aCourse.ask(core::change_run_kind::ask_for_change, "Anything.");
		aCourse.drain();
		expect(aCourse.Runs.size() == runs + 1U && !aCourse.view().Refused, "a run that is not a feedback fix still starts");
		aCourse.Facts.PullRequestAhead = false;

		// GitHub moved since the window looked: read again before recording.
		runs       = aCourse.Runs.size();
		turns      = aCourse.Port.Turns.size();
		auto reads = 0;
		aCourse.Host->set_recheck([&aCourse, &reads](std::function<void()> aThen) {
			++reads;
			aCourse.Facts.PullRequestAhead = reads == 1;
			aThen();
		});
		fix();
		aCourse.drain();
		expect(reads == 1 && aCourse.Runs.size() == runs && aCourse.view().Refused.has_value() && aCourse.Port.Turns.size() == turns + 1U && aCourse.Port.Turns.back().NotStarted,
			   "GitHub's branch is read again before the worktree is recorded, and a pull request that moved starts no run");
		// The author fetched and updated: the branch has GitHub's commits again.
		aCourse.Facts.PullRequestAhead = false;
		aCourse.ask(core::change_run_kind::ask_for_change, "Anything.");
		aCourse.drain();
		expect(reads == 1, "only a feedback fix reads it again");

		// The run puts its edits away in the stash: no file changed, and it is said.
		aCourse.Act = [&aCourse](const application::local_draft_agent_run&) {
			write_file(aCourse.Work / "src" / "parse.cpp", "int parse(); // fixed, then put away\n");
			aCourse.Git(aCourse.Work, { "stash", "--quiet" });
		};
		fix();
		aCourse.drain();
		expect(reads == 2 && aCourse.Runs.size() == runs + 2U && aCourse.view().Ended == std::optional{ core::change_run_kind::fix_feedback } && !aCourse.view().Refused && aCourse.view().Changes.empty(),
			   "the run ran and left no file changed: reads=" + std::to_string(reads) + " runs=" + std::to_string(aCourse.Runs.size() - runs) + " changes=" + std::to_string(aCourse.view().Changes.size())
				   + " refused=" + std::to_string(aCourse.view().Refused.has_value()) + " failure=" + aCourse.view().Failure);
		expect(aCourse.view().Unasked && aCourse.view().Report.size() == 1U && aCourse.view().Report.front().find("The stash changed during the run") != std::string::npos,
			   "the stash it made is reported: " + (aCourse.view().Report.empty() ? std::string{ } : aCourse.view().Report.front()));
		aCourse.Git(aCourse.Work, { "stash", "drop", "--quiet" });

		// More branches and tags than a record names: the run still starts.
		{
			aCourse.Git(aCourse.Work, { "pack-refs", "--all" });
			const auto head   = aCourse.out({ "rev-parse", "HEAD" });
			auto       packed = read_file(aCourse.Work / ".git" / "packed-refs");
			for (auto index = std::size_t{ 0U }; index <= core::maximum_recorded_refs; ++index) {
				packed += head + " refs/tags/many-" + std::to_string(index) + "\n";
			}
			write_file(aCourse.Work / ".git" / "packed-refs", packed);
		}
		aCourse.Act = [&aCourse](const application::local_draft_agent_run&) {
			write_file(aCourse.Work / "src" / "parse.cpp", "int parse(); // fixed\n");
			aCourse.Git(aCourse.Work, { "tag", "made-by-the-run" });
		};
		runs = aCourse.Runs.size();
		fix();
		aCourse.drain();
		expect(aCourse.Runs.size() == runs + 1U && aCourse.view().Ended.has_value() && !aCourse.view().Refused && aCourse.view().Failure.empty(),
			   "a worktree with more than " + std::to_string(core::maximum_recorded_refs) + " tags is recorded and the run starts: " + aCourse.view().Failure);
		expect(change_of(aCourse.view(), "src/parse.cpp") != nullptr && aCourse.view().Unasked && !aCourse.view().Report.empty()
				   && aCourse.view().Report.front().find("A branch, a tag or the stash changed during the run") != std::string::npos,
			   "its change is found, and the tag it made is found though not named");
		aCourse.Git(aCourse.Work, { "checkout", "--quiet", "--", "." });

		// The draft is opened again while its run is with the agent.
		aCourse.Act = [&aCourse](const application::local_draft_agent_run&) { write_file(aCourse.Work / "src" / "parse.cpp", "int parse(); // again\n"); };
		runs        = aCourse.Runs.size();
		turns       = aCourse.Port.Turns.size();
		fix();
		aCourse.drain_until_agent();
		expect(aCourse.view().Stage == application::local_change_stage::running, "the run is with the agent");
		aCourse.Host->open({ .Draft = "0123456789abcdef0123456789abcdef", .Worktree = aCourse.Work.string(), .SourceBranch = "feature", .Title = "Parser, renamed" });
		expect(aCourse.view().Stage == application::local_change_stage::running && aCourse.view().Subject.Title == "Parser, renamed", "a new title is taken and the run goes on");
		aCourse.Host->open({ .Draft = "0123456789abcdef0123456789abcdef", .Worktree = aCourse.Work.string(), .SourceBranch = "elsewhere", .Title = "Parser, renamed" });
		expect(aCourse.view().Stage == application::local_change_stage::running && aCourse.view().Subject.SourceBranch == "feature", "nor is it let go when the draft's branch is read differently");
		aCourse.drain();
		expect(aCourse.Runs.size() == runs + 1U && aCourse.view().Ended.has_value() && change_of(aCourse.view(), "src/parse.cpp") != nullptr && aCourse.Port.Turns.size() == turns + 1U
				   && !aCourse.Port.Turns.back().NotStarted,
			   "the run ends, is read and is recorded");
		aCourse.Host->open({ .Draft = "0123456789abcdef0123456789abcdef", .Worktree = aCourse.Work.string(), .SourceBranch = "feature", .Title = "Parser" });
		aCourse.Host->set_recheck({ });
		aCourse.Git(aCourse.Work, { "checkout", "--quiet", "--", "." });
		std::cout << "feedback-fix-visibility:pass\n";
	}

	void exclusions(course& aCourse, const std::filesystem::path& aGitExecutable)
	{
		auto author    = adapters::git::make_installed_author_git(aGitExecutable);
		auto files     = adapters::git::make_worktree_files();
		auto effects   = queue{ };
		auto decisions = queue{ };
		auto port      = changes_recorder{ };
		auto host      = application::local_changes_host{ *author, *files, std::shared_ptr<application::diff_line_matcher_port>{ core::make_xdiff_line_matcher() }, effects, decisions, port, { } };
		host.open({ .Worktree = aCourse.Work.string(), .Branch = "feature", .ConsentKey = "draft" });
		host.set_excluded(std::string{ core::change_run_exclusion_words });
		const auto before = read_file(aCourse.Work / "src" / "parse.cpp");
		host.save("src/parse.cpp", { before.begin(), before.end() }, { 'x' });
		host.push();
		host.commit({ .Subject = "Nothing" });
		while (!effects.Tasks.empty() || !decisions.Tasks.empty()) {
			for (auto* lane : { &effects, &decisions }) {
				while (!lane->Tasks.empty()) {
					auto task = std::move(lane->Tasks.front());
					lane->Tasks.pop_front();
					task();
				}
			}
		}
		expect(port.Last.Excluded == core::change_run_exclusion_words, "Save, Commit and Push say why they are unavailable");
		expect(read_file(aCourse.Work / "src" / "parse.cpp") == before && port.Last.Saves == 0U, "and Save writes nothing");
		host.shutdown();
	}
} // namespace

auto main(int argc, char** argv) -> int
{
	const auto git = tests::workspace_contract::git_from(argc, argv);
	if (!git) {
		std::cout << "local-draft-change-run:skipped (no Git)\n";
		return EXIT_SUCCESS;
	}
	auto scratch = tests::sqlite_contract::scratch_root{ "local-draft-change-run" };
	auto root    = std::filesystem::canonical(scratch.path());
	auto work    = root / "work";
	std::filesystem::create_directories(work);
	(*git)(work, { "init", "--quiet", "-b", "main" });
	(*git)(work, { "config", "user.name", "Author" });
	(*git)(work, { "config", "user.email", "author@example.invalid" });
	commit_file(*git, work, "src/parse.cpp", "int parse();\n", "Initial");
	(*git)(work, { "branch", "other" });
	(*git)(work, { "checkout", "--quiet", "-b", "feature" });
	commit_file(*git, work, "gone.txt", "committed and gone\n", "A file to delete");

	auto c  = course{ .Git = *git, .Root = root, .Work = work, .Author = adapters::git::make_installed_author_git(std::filesystem::path{ argv[2] }), .Files = adapters::git::make_worktree_files() };
	c.Facts = core::change_run_facts{ .Branch = "feature", .SourceBranch = "feature" };
	c.Host  = std::make_unique<application::local_draft_change_host>(
		*c.Author, *c.Files, std::shared_ptr<application::diff_line_matcher_port>{ core::make_xdiff_line_matcher() }, c.Effects, c.Decisions, c.Port,
		application::local_change_grants{ .Granted  = [&c](const std::string& aDraft, const std::string& aAgent) { return c.Granted.contains(aDraft + "/" + aAgent); },
										  .Remember = [&c](const std::string& aDraft, const std::string& aAgent, const bool aAllow) {
											  if (aAllow) {
												  c.Granted.insert(aDraft + "/" + aAgent);
											  } else {
												  c.Granted.erase(aDraft + "/" + aAgent);
											  } } });
	c.Host->set_agent(
		[&c](const application::local_draft_agent_run& aRun, std::stop_token) {
			c.Runs.push_back(aRun);
			if (c.Act) {
				c.Act(aRun);
			}
			return application::local_draft_agent_answer{ .Answered = true, .Text = "Renamed." };
		},
		&c.Agents, [&c] { return c.Facts; });
	c.Host->open({ .Draft = "0123456789abcdef0123456789abcdef", .Worktree = work.string(), .SourceBranch = "feature", .Title = "Parser" });
	c.drain();
	refused_before_asking(c);
	grant_is_asked_once(c);
	edits_creates_and_deletes(c);
	head_and_refs_reported(c);
	uncaptured_is_asked(c);
	exclusions(c, std::filesystem::path{ argv[2] });
	feedback_fix_visibility(c);
	c.Host->set_grant("fixture", false);
	expect(!c.Host->granted("fixture"), "the grant is withdrawn from the grant line");
	history_course(c, core::change_run_kind::merge_target, false, "merged");
	history_course(c, core::change_run_kind::merge_target, true, "unfinished");
	history_course(c, core::change_run_kind::squash, false, "squashed");
	history_course(c, core::change_run_kind::squash, true, "changed");
	history_course(c, core::change_run_kind::rebase, false, "rebased");
	c.Host->shutdown();
	std::cout << "local-draft-change-run:passed\n";
	return EXIT_SUCCESS;
}
