// [[BPR-1900]]. The tour session's decisions, without Qt: which requests read
// the repository, which tool uses a read-only run may make, the transcript,
// and the whole-tour proposal with its anchors.
#include "bpr/core/review_tour.hpp"
#include "bpr/core/tour_agent_session.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr;
	using namespace bpr::core;

	auto expect(const bool aCondition, const std::string_view aMessage) -> void
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	void tools_split()
	{
		expect(tools_for(tour_agent_request::draft_tour) == tour_agent_tools::read_only, "drafting the tour reads the repository");
		expect(tools_for(tour_agent_request::outline) == tour_agent_tools::read_only, "Suggest an outline reads the repository");
		expect(tools_for(tour_agent_request::rewrite) == tour_agent_tools::none, "a small rewrite stays tool-free");
		expect(tour_request_of(writing_hook::comment, writing_scope::field) == tour_agent_request::rewrite, "Enhance is a rewrite");
		expect(tour_request_of(writing_hook::comment, writing_scope::selection) == tour_agent_request::rewrite, "a selection is a rewrite");
		expect(tour_request_of(writing_hook::comment, writing_scope::empty_field) == tour_agent_request::rewrite, "Generate comment is a rewrite");
		expect(tour_request_of(writing_hook::outline, writing_scope::field) == tour_agent_request::outline, "the outline is the outline");
	}

	void read_only_tools()
	{
		using refusal = tour_tool_refusal;
		expect(decide_read_only_tool("Read", "") == refusal::none, "Read is permitted");
		expect(decide_read_only_tool("Grep", "") == refusal::none, "Grep is permitted");
		expect(decide_read_only_tool("Glob", "") == refusal::none, "Glob is permitted");
		for (const auto* tool : { "Edit", "Write", "MultiEdit", "NotebookEdit", "WebFetch", "WebSearch", "Task", "mcp__github__create_issue" }) {
			expect(decide_read_only_tool(tool, "") == refusal::tool, "a tool that writes, reaches the network or is MCP is refused");
		}
		expect(decide_read_only_tool("Bash", "rg -n \"draw_scene(\" src") == refusal::none, "a quoted search is permitted");
		expect(decide_read_only_tool("Bash", "rg -n 'clear|present' src | head -20") == refusal::none, "a search through head is permitted");
		expect(decide_read_only_tool("Bash", "git log --oneline -5") == refusal::none, "git log is permitted");
		expect(decide_read_only_tool("Bash", "git blame -L 1,20 src/renderer.cpp") == refusal::none, "git blame is permitted");
		expect(decide_read_only_tool("Bash", "git diff HEAD~1 -- src") == refusal::none, "git diff is permitted");
		expect(decide_read_only_tool("Bash", "find . -name renderer.cpp") == refusal::none, "find is permitted");
		expect(decide_read_only_tool("Bash", "rm -rf src") == refusal::program, "rm is refused");
		expect(decide_read_only_tool("Bash", "echo x > file") == refusal::shell_syntax, "a redirection is refused");
		expect(decide_read_only_tool("Bash", "rg x; rm y") == refusal::program, "a sequence is read command by command, and rm is refused");
		// [[BPR-1900]], installed Claude Code 2.1.310's own chains.
		expect(decide_read_only_tool("Bash", "git show --stat HEAD && git show HEAD | head -400") == refusal::none, "a chain of read-only commands is permitted");
		expect(decide_read_only_tool("Bash", "git log --oneline | wc -l && git ls-files") == refusal::none, "a chain through wc is permitted");
		expect(decide_read_only_tool("Bash", "rg -n draw src 2>/dev/null || grep -rn draw src") == refusal::none, "silenced errors and a fallback are permitted");
		expect(decide_read_only_tool("Bash", "ls src/*.cpp; wc -l src/renderer.cpp;") == refusal::none, "a glob and a trailing semicolon are permitted");
		expect(decide_read_only_tool("Bash", "rg x 2>&1 | head") == refusal::none, "2>&1 is permitted");
		expect(decide_read_only_tool("Bash", "rg x > out.txt") == refusal::shell_syntax, "a redirection to a file is refused");
		expect(decide_read_only_tool("Bash", R"x(git ls-files; grep -rn "draw_scene\|uExposure" . --exclude-dir=.git; cat -n src/engine/renderer.cpp)x") == refusal::none, "a backslash in double quotes, as installed Claude writes a grep alternation, is permitted");
		expect(decide_read_only_tool("Bash", R"x(grep -rn draw\|clear src)x") == refusal::none, "an escaped character outside quotes is literal");
		expect(decide_read_only_tool("Bash", R"x(rg "\$(rm -rf src)")x") == refusal::none, "an escaped dollar is literal text");
		expect(decide_read_only_tool("Bash", R"x(rg "$(rm -rf src)")x") == refusal::shell_syntax, "an unescaped substitution in double quotes is refused");
		expect(decide_read_only_tool("Bash", R"x(rg x \> out)x") == refusal::none, "an escaped > is an argument, not a redirection");
		expect(decide_read_only_tool("Bash", "rg x 2>errors.txt") == refusal::shell_syntax, "an error redirection to a file is refused");
		expect(decide_read_only_tool("Bash", "rg x &") == refusal::shell_syntax, "a background job is refused");
		expect(decide_read_only_tool("Bash", "cd /w/workspace && git log --stat | head -50 && git status --short | head") == refusal::none, "cd into the workspace and git status, as Claude runs them, are permitted");
		expect(decide_read_only_tool("Bash", "sed -n 183,200p core/CMakeLists.txt; ls core | head") == refusal::none, "sed that only prints lines is permitted");
		expect(decide_read_only_tool("Bash", "sed -i s/a/b/ file") == refusal::argument, "sed -i is refused");
		expect(decide_read_only_tool("Bash", "sed -n 'w out' file") == refusal::argument, "a sed script that writes is refused");
		expect(decide_read_only_tool("Bash", "awk '{print}' file") == refusal::program, "awk, which can run commands, is refused");
		expect(decide_read_only_tool("Bash", "git branch topic") == refusal::program, "git branch is refused");
		expect(decide_read_only_tool("Bash", "rg x && git commit -m y") == refusal::program, "a chain that commits is refused");
		expect(decide_read_only_tool("Bash", "&& rg x") == refusal::shell_syntax, "an empty command is refused");
		expect(decide_read_only_tool("Bash", "cat $(which x)") == refusal::shell_syntax, "a substitution is refused");
		expect(decide_read_only_tool("Bash", "rg \"$HOME\"") == refusal::shell_syntax, "an expansion inside double quotes is refused");
		expect(decide_read_only_tool("Bash", "ls *") == refusal::none, "a glob only lists file names");
		expect(decide_read_only_tool("Bash", "rg x\nrm y") == refusal::shell_syntax, "a second line is refused");
		expect(decide_read_only_tool("Bash", "rg 'unterminated") == refusal::shell_syntax, "an open quote is refused");
		expect(decide_read_only_tool("Bash", "find . -delete") == refusal::argument, "find -delete is refused");
		expect(decide_read_only_tool("Bash", "find . -exec rm {} +") != refusal::none, "find -exec is refused");
		expect(decide_read_only_tool("Bash", "sort -o out.txt in.txt") == refusal::argument, "sort -o is refused");
		expect(decide_read_only_tool("Bash", "rg --pre=sh x") == refusal::argument, "rg --pre is refused");
		expect(decide_read_only_tool("Bash", "git commit -m x") == refusal::program, "git commit is refused");
		expect(decide_read_only_tool("Bash", "git push") == refusal::program, "git push is refused");
		expect(decide_read_only_tool("Bash", "git -c core.pager=sh log") == refusal::argument, "an option before the git command is refused");
		expect(decide_read_only_tool("Bash", "git diff --output=x") == refusal::argument, "git --output is refused");
		expect(decide_read_only_tool("Bash", "GIT_DIR=/x git log") == refusal::argument, "an environment assignment is refused");
		expect(decide_read_only_tool("Bash", "curl https://example.com") == refusal::program, "the network is refused");
		expect(transcript_kind_of("Grep", "") == tour_transcript_kind::searched && transcript_kind_of("Read", "") == tour_transcript_kind::read, "Grep searches and Read reads");
		expect(transcript_kind_of("Bash", "git log -3") == tour_transcript_kind::ran && transcript_kind_of("Bash", "rg x") == tour_transcript_kind::searched && transcript_kind_of("Bash", "head -5 a") == tour_transcript_kind::read, "shell commands are shown by what they do");
		expect(transcript_kind_of("Bash", "awk 'NR<3' notes.txt") == tour_transcript_kind::read && transcript_kind_of("Bash", "rm -rf src") == tour_transcript_kind::ran && transcript_kind_of("Bash", "ls src") == tour_transcript_kind::searched, "[[BPR-1912]] a command outside the list is shown by what it does");
	}

	void transcript()
	{
		auto       session = tour_agent_session{ };
		const auto first   = begin_tour_run(session, tour_agent_request::draft_tour, tour_agent_tools::read_only, "Draft the tour");
		expect(first.has_value() && running_tour_run(session) == first, "a run starts and is running");
		expect(!begin_tour_run(session, tour_agent_request::outline, tour_agent_tools::read_only, "Suggest an outline"), "the session asks one thing at a time");
		expect(record_tour_activity(session, *first, { { tour_transcript_kind::searched, "rg -n draw_scene" }, { tour_transcript_kind::read, "src/renderer.cpp" } }), "activity is recorded on a running run");
		expect(record_tour_activity(session, *first, { { tour_transcript_kind::read, "awk 'NR<3' notes.txt", tour_transcript_note::ran_outside_list } }), "[[BPR-1912]] a command that ran outside the list is recorded");
		expect(find_tour_run(session, *first)->Entries.back() == tour_transcript_entry{ tour_transcript_kind::read, "awk 'NR<3' notes.txt", tour_transcript_note::ran_outside_list } && find_tour_run(session, *first)->OutsideList == 1U, "under its usual kind, with its note, and counted");
		expect(finish_tour_run(session, *first, tour_agent_run_state::answered, "A proposal of 3 stops"), "the run finishes");
		expect(!record_tour_activity(session, *first, { { tour_transcript_kind::read, "late" } }), "nothing is added to a finished run");
		expect(!finish_tour_run(session, *first, tour_agent_run_state::failed, "again"), "a run finishes once");
		const auto* run = find_tour_run(session, *first);
		expect(run != nullptr && run->Entries.size() == 5U && run->Entries.front().Kind == tour_transcript_kind::asked && run->Entries.back().Kind == tour_transcript_kind::answered, "asked, three tool lines, answered");
		const auto second = begin_tour_run(session, tour_agent_request::rewrite, tour_agent_tools::none, "Enhance comment");
		expect(second && second->value() == 2U, "the next run has the next identity");
		auto many = std::vector<tour_transcript_entry>(maximum_tour_transcript_entries + 5U, { tour_transcript_kind::read, std::string(5000U, 'x') });
		static_cast<void>(record_tour_activity(session, *second, many));
		run = find_tour_run(session, *second);
		expect(run->Entries.size() == maximum_tour_transcript_entries && run->Dropped == 6U, "the transcript is bounded and counts what it dropped");
		expect(run->Entries[1].Text.size() <= maximum_tour_transcript_bytes + 3U, "an entry is bounded");
		expect(run->OutsideList == 0U, "a run with no command outside the list counts none");
		// [[BPR-1912]]. A command Claude ran outside the read-only list keeps
		// its usual kind and its note, and is counted even past the bound.
		static_cast<void>(record_tour_activity(session, *second, { { tour_transcript_kind::searched, "awk 'NR<3' notes.txt", tour_transcript_note::ran_outside_list }, { tour_transcript_kind::searched, "python3 -c x", tour_transcript_note::not_run } }));
		expect(run->OutsideList == 1U && run->Dropped == 8U, "a command that ran outside the list is counted, a denied one is not");
		expect(finish_tour_run(session, *second, tour_agent_run_state::cancelled, "Cancelled"), "a cancelled run ends");
		for (int index = 0; index < 40; ++index) {
			const auto next = begin_tour_run(session, tour_agent_request::rewrite, tour_agent_tools::none, "again");
			static_cast<void>(finish_tour_run(session, *next, tour_agent_run_state::answered, "done"));
		}
		expect(session.Runs.size() == maximum_tour_agent_runs && find_tour_run(session, *first) == nullptr, "the oldest runs are forgotten");
	}

	void proposal()
	{
		const auto files  = std::vector<tour_anchor_file>{ { "src/renderer.cpp", true, 40U, std::nullopt }, { "src/old.cpp", false, std::nullopt, std::nullopt }, { "src/huge.bin", true, std::nullopt, std::nullopt } };
		auto       draft  = review_tour{ };
		const auto answer = tour_draft_answer{
			.Stops = {
				{ "src/renderer.cpp", 2U, 5U, "Where drawing starts", "draw() is the one entry point." },
				{ "src/renderer.cpp", 10U, 12U, "Where it ends", "present() ends the frame." },
				{ "src/missing.cpp", 1U, 2U, "Not here", "Invented." },
				{ "src/renderer.cpp", 39U, 41U, "Past the end", "Runs off." },
				{ "src/old.cpp", 1U, 1U, "Deleted", "Gone." },
				{ "src/renderer.cpp", 0U, 3U, "Line zero", "Bad." },
				{ "src/huge.bin", 1U, 2U, "Unmeasured", "Unknown." },
			},
		};
		auto made = propose_tour(tour_agent_run_id{ 7 }, answer, files, draft);
		expect(made.Run.value() == 7U && made.Items.size() == 2U && made.LeftOut.size() == 5U, "the two stops that anchor; five left out");
		expect(made.Items[0].Part == tour_proposal_part::stop && made.Items[0].Verdict == tour_anchor_verdict::anchored, "real lines of a pull request file anchor");
		// Owner look v002 ("What's up with this?"): a stop that does not anchor
		// is never an item; it is left out, with why, in the agent's order.
		expect(made.LeftOut[0].Verdict == tour_anchor_verdict::not_in_pull_request && made.LeftOut[0].Stop.Path == "src/missing.cpp", "a file outside the pull request is left out");
		expect(made.LeftOut[1].Verdict == tour_anchor_verdict::beyond_file, "lines past the end are left out");
		expect(made.LeftOut[2].Verdict == tour_anchor_verdict::not_on_head, "a deleted file is left out");
		expect(made.LeftOut[3].Verdict == tour_anchor_verdict::invalid_lines, "line zero is left out");
		expect(made.LeftOut[4].Verdict == tour_anchor_verdict::unmeasured, "an unmeasured file is left out");
		expect(std::ranges::all_of(made.Items, [](const tour_proposal_item& aItem) { return acceptable(aItem); }), "every part shown can be accepted");
		const auto kept = left_out_entries(made);
		expect(kept.size() == 5U && kept[0].Kind == tour_transcript_kind::left_out && kept[0].Text == "\"Not here\", src/missing.cpp, lines 1 to 2: not a file of this pull request", "the transcript keeps each left-out stop and why");
		auto       ended = tour_agent_session{ };
		const auto ran   = begin_tour_run(ended, tour_agent_request::draft_tour, tour_agent_tools::read_only, "Draft the tour");
		expect(!note_finished_tour_run(ended, *ran, kept), "notes wait for the run to end");
		static_cast<void>(finish_tour_run(ended, *ran, tour_agent_run_state::answered, "Proposed"));
		expect(note_finished_tour_run(ended, *ran, kept) && ended.Runs[0].Entries.size() == 7U, "an ended run keeps them");
		expect(!decide_tour_proposal(made, 1U, tour_proposal_decision::accepted, "   "), "blank text is not accepted");
		expect(decide_tour_proposal(made, 0U, tour_proposal_decision::accepted, "draw() starts every frame."), "an anchored stop is accepted with the author's edit");
		expect(!decide_tour_proposal(made, 0U, tour_proposal_decision::discarded, ""), "an item is decided once");
		const auto stop = tour_stop_of(made.Items[0].Stop, *parse_git_commit_oid("1111111111111111111111111111111111111111"));
		expect(stop.Destination && stop.Destination->FirstLine == 1U && stop.Destination->LastLine == 4U && stop.Destination->Side == diff_side::right && stop.Body == "draw() starts every frame." && stop.Title == "Where drawing starts", "the stop lands at its head lines, zero-based");
		expect(valid(*stop.Destination) && !stop.Original, "its destination is valid and it has no source yet");
		auto empty = propose_tour(tour_agent_run_id{ 8 }, tour_draft_answer{ }, files, draft);
		expect(empty.Items.empty(), "no stops, nothing proposed");
	}

	/// [[BPR-1900]], owner 2026-11-06: "It should strongly prefer on hunk.
	/// I'm okay with high value off-hunk that will work on live or i can
	/// relocate to on a hunk or in the PR".
	void placement()
	{
		const auto hunks = parse_patch_head_hunks("@@ -2,4 +2,5 @@ void draw()\n \n-old\n+new\n@@ -20,3 +21,6 @@\n+a\n@@ -40,2 +46,0 @@\n-gone");
		expect(hunks && *hunks == std::vector<tour_line_span>{ { 2U, 6U }, { 21U, 26U } }, "a patch's hunks are read as head lines, a deletion-only hunk skipped");
		expect(parse_patch_head_hunks("@@ -0,0 +1 @@\n+one") == std::optional{ std::vector<tour_line_span>{ { 1U, 1U } } }, "a count of one may be left out");
		expect(!parse_patch_head_hunks("@@ -1,2 +x,3 @@"), "a header it cannot read is refused");
		expect(parse_patch_head_hunks("") == std::optional{ std::vector<tour_line_span>{ } }, "no hunks is an empty list");

		const auto file = tour_anchor_file{ .Path = "src/a.cpp", .OnHead = true, .HeadLines = 60U, .Hunks = hunks };
		expect(place_tour_stop({ "src/a.cpp", 3U, 5U, "", "" }, file) == tour_stop_placement::on_change, "(a) wholly inside a hunk is on the change");
		expect(place_tour_stop({ "src/a.cpp", 21U, 26U, "", "" }, file) == tour_stop_placement::on_change, "a whole hunk is on the change");
		expect(place_tour_stop({ "src/a.cpp", 12U, 12U, "", "" }, file) == tour_stop_placement::near_change, "(b) one line off the change still publishes");
		expect(place_tour_stop({ "src/a.cpp", 10U, 14U, "", "" }, file) == tour_stop_placement::off_change, "(c) several lines off the change do not publish as they are");
		expect(place_tour_stop({ "src/a.cpp", 5U, 8U, "", "" }, file) == tour_stop_placement::off_change, "a range across a hunk's edge does not publish as it is");
		expect(place_tour_stop({ "src/a.cpp", 10U, 14U, "", "" }, tour_anchor_file{ .Path = "src/a.cpp", .HeadLines = 60U }) == tour_stop_placement::on_change, "unknown hunks publish natively, as publication places them");

		const auto files  = std::vector<tour_anchor_file>{ file };
		const auto answer = tour_draft_answer{ .Stops = {
												   { "src/a.cpp", 10U, 14U, "Off", "Off the change." },
												   { "src/a.cpp", 12U, 12U, "Near", "One line near." },
												   { "src/a.cpp", 3U, 5U, "On", "On the change." },
												   { "src/a.cpp", 22U, 23U, "On too", "Also on it." },
												   { "src/elsewhere.cpp", 1U, 1U, "Not here", "(d)" },
											   } };
		auto       made   = propose_tour(tour_agent_run_id{ 3 }, answer, files, review_tour{ });
		expect(made.Items.size() == 4U && made.LeftOut.size() == 1U, "(d) a file outside the pull request is left out");
		expect(made.Items[0].Stop.Title == "On" && made.Items[1].Stop.Title == "On too" && made.Items[2].Stop.Title == "Near" && made.Items[3].Stop.Title == "Off", "on the change first, then near, then off, the agent's order within each");
		expect(made.Items[2].Placement == tour_stop_placement::near_change && made.Items[3].Placement == tour_stop_placement::off_change, "each says where it is");

		// Move to nearest change.
		expect(relocate_tour_stop(made, 3U, files), "an off-change stop moves");
		expect(made.Items[3].Stop.FirstLine == 2U && made.Items[3].Stop.LastLine == 6U && made.Items[3].Placement == tour_stop_placement::on_change, "onto the nearest hunk, keeping as many lines as fit");
		expect(place_tour_stop(made.Items[3].Stop, file) == tour_stop_placement::on_change, "and it is then on the change");
		auto far = propose_tour(tour_agent_run_id{ 4 }, tour_draft_answer{ .Stops = { { "src/a.cpp", 40U, 41U, "Far", "Below." } } }, files, review_tour{ });
		expect(relocate_tour_stop(far, 0U, files) && far.Items[0].Stop.FirstLine == 25U && far.Items[0].Stop.LastLine == 26U, "below every hunk it moves to the last one's end");
		auto near = propose_tour(tour_agent_run_id{ 5 }, tour_draft_answer{ .Stops = { { "src/a.cpp", 18U, 18U, "Near", "One." } } }, files, review_tour{ });
		expect(relocate_tour_stop(near, 0U, files) && near.Items[0].Stop.FirstLine == 21U && near.Items[0].Stop.LastLine == 21U, "a near stop moves to the closest hunk");
		const auto noHunks = std::vector<tour_anchor_file>{ tour_anchor_file{ .Path = "src/a.cpp", .HeadLines = 60U } };
		expect(!relocate_tour_stop(near, 0U, noHunks) && !relocate_tour_stop(near, 9U, files), "no hunks or no such part: nothing moves");
		static_cast<void>(decide_tour_proposal(near, 0U, tour_proposal_decision::discarded, ""));
		expect(!relocate_tour_stop(near, 0U, files), "a decided part does not move");
	}
}

namespace {
	/// [[BPR-1914]]. The tour conversation: an ask turn keeps its passage,
	/// question and reply; the next turn replays the earlier ones, bounded;
	/// a change comes back as a proposal, merged with what is still pending.
	void conversation()
	{
		expect(tools_for(tour_agent_request::ask) == tour_agent_tools::read_only, "an ask turn reads the repository");
		auto session = tour_agent_session{ };
		expect(!begin_tour_ask(session, tour_thread{ }, std::nullopt, "  \n"), "a blank question is not asked");
		expect(!begin_tour_ask(session, tour_thread{ }, tour_passage{ .Field = tour_passage_field::stop, .Text = " " }, "What?"), "a blank passage is not asked about");
		expect(!begin_tour_ask(session, tour_thread{ }, std::nullopt, std::string(maximum_tour_question_bytes + 1U, 'x')), "an oversized question is refused");
		const auto passage = tour_passage{ .Field = tour_passage_field::stop, .Text = "between begin and present" };
		const auto first   = begin_tour_ask(session, tour_thread{ }, passage, "What does this mean?");
		expect(first.has_value() && session.Runs.back().Request == tour_agent_request::ask && session.Runs.back().Passage == passage && session.Runs.back().Question == "What does this mean?", "an ask turn keeps its passage and question");
		expect(!begin_tour_ask(session, tour_thread{ }, std::nullopt, "And?"), "one turn at a time");
		expect(tour_conversation_of(session).Turns.empty(), "a running turn is not replayed");
		expect(answer_tour_ask(session, *first, "It is the frame window: `begin_frame()` to `present()`.", tour_proposal_tally{ }), "the reply ends the turn");
		expect(session.Runs.back().State == tour_agent_run_state::answered && session.Runs.back().Reply == "It is the frame window: `begin_frame()` to `present()`.", "the reply is kept as written");
		expect(!answer_tour_ask(session, *first, "again", { }), "an answered turn is not answered again");
		// A failed turn and a rewrite are not replayed; a draft is, by what it proposed.
		const auto failed = begin_tour_ask(session, tour_thread{ }, std::nullopt, "Broken?");
		static_cast<void>(finish_tour_run(session, *failed, tour_agent_run_state::failed, "It ended."));
		const auto rewrite = begin_tour_run(session, tour_agent_request::rewrite, tour_agent_tools::none, "Enhance comment");
		static_cast<void>(finish_tour_run(session, *rewrite, tour_agent_run_state::answered, "rewritten"));
		const auto draft = begin_tour_run(session, tour_agent_request::draft_tour, tour_agent_tools::read_only, "Draft the tour");
		static_cast<void>(finish_tour_run(session, *draft, tour_agent_run_state::answered, "Proposed 2 stops."));
		const auto replayed = tour_conversation_of(session);
		expect(replayed.Turns.size() == 2U && replayed.Dropped == 0U, "two turns are replayed");
		expect(replayed.Turns[0] == tour_conversation_turn{ "What does this mean?", passage, "It is the frame window: `begin_frame()` to `present()`.", tour_thread{ }, { } }, "the ask turn comes back whole, oldest first");
		expect(replayed.Turns[1].Asked == "Draft the tour" && replayed.Turns[1].Reply == "Proposed 2 stops.", "a draft comes back by what it proposed");
		// Bounded: the newest turns, by count and by bytes.
		auto many = tour_agent_session{ };
		for (std::size_t index = 0U; index < maximum_replayed_tour_turns + 3U; ++index) {
			const auto run = begin_tour_ask(many, tour_thread{ }, std::nullopt, "Q" + std::to_string(index));
			static_cast<void>(answer_tour_ask(many, *run, "A" + std::to_string(index), { }));
		}
		const auto kept = tour_conversation_of(many);
		expect(kept.Turns.size() == maximum_replayed_tour_turns && kept.Dropped == 3U && kept.Turns.front().Asked == "Q3" && kept.Turns.back().Asked == "Q14", "the newest turns are kept, the oldest counted as left out");
		auto large = tour_agent_session{ };
		for (std::size_t index = 0U; index < 6U; ++index) {
			const auto run = begin_tour_ask(large, tour_thread{ }, std::nullopt, "Q" + std::to_string(index));
			static_cast<void>(answer_tour_ask(large, *run, std::string(maximum_tour_reply_bytes, 'r'), { }));
		}
		const auto bounded = tour_conversation_of(large);
		expect(bounded.Turns.size() == 2U && bounded.Dropped == 4U && bounded.Turns.back().Asked == "Q5", "replies past the byte bound are left out, oldest first");
		auto       longReply = tour_agent_session{ };
		const auto cut       = begin_tour_ask(longReply, tour_thread{ }, std::nullopt, "Long?");
		static_cast<void>(answer_tour_ask(longReply, *cut, std::string(maximum_tour_reply_bytes + 10U, 'x'), { }));
		expect(longReply.Runs.back().Reply.size() == maximum_tour_reply_bytes, "a reply is cut to its bound");

		// A change asked for in words: a new stop, and a new explanation for
		// stop 1; a rewrite of a stop that does not exist is dropped.
		auto tour = review_tour{ };
		auto stop = tour_stop{ .Id = tour_stop_id{ 7 }, .Title = "Where it starts", .Body = "Old words." };
		tour.Stops.push_back(stop);
		const auto files   = std::vector<tour_anchor_file>{ { "src/a.cpp", true, 40U, std::nullopt } };
		const auto answer  = tour_ask_answer{ .Reply     = "Proposed.",
											  .Changes   = { .Stops = { { "src/a.cpp", 2U, 4U, "New", "A new stop." } } },
											  .StopTexts = { { 1U, "New words for stop one." }, { 5U, "No such stop." }, { 1U, "A second rewrite of it." } } };
		auto       changes = propose_tour_changes(tour_agent_run_id{ 3 }, answer, files, tour);
		expect(changes.Items.size() == 2U && changes.Items[0].Part == tour_proposal_part::stop && changes.Items[1].Part == tour_proposal_part::stop_text && changes.Items[1].StopId == tour_stop_id{ 7 } && changes.Items[1].Text == "New words for stop one." && changes.Items[1].Stop.Title == "Where it starts" && changes.Items[1].ReplacesAuthorText, "a stop's new explanation names that stop; a missing stop and a second rewrite are dropped");
		expect(tally_of(changes) == tour_proposal_tally{ .Stops = 1U, .StopTexts = 1U }, "the tally counts what it proposes");
		expect(acceptable(changes.Items[1]) && decide_tour_proposal(changes, 1U, tour_proposal_decision::accepted, "Edited words.") && changes.Items[1].Text == "Edited words.", "a stop's new explanation is accepted with the author's edit");
		// Merged: a new explanation of the same stop supersedes the pending one; decided parts go.
		auto pending  = propose_tour_changes(tour_agent_run_id{ 3 }, answer, files, tour);
		auto incoming = propose_tour_changes(tour_agent_run_id{ 4 }, tour_ask_answer{ .Reply = "Again.", .StopTexts = { { 1U, "Better words." } } }, files, tour);
		static_cast<void>(decide_tour_proposal(pending, 0U, tour_proposal_decision::discarded, ""));
		const auto merged = merge_tour_proposal(pending, incoming);
		expect(merged && merged->Run == tour_agent_run_id{ 4 } && merged->Items.size() == 1U && merged->Items[0].Text == "Better words." && merged->Items[0].Part == tour_proposal_part::stop_text, "the new explanation leads; the old one and decided parts go");
		expect(merge_tour_proposal(pending, tour_proposal{ .Run = tour_agent_run_id{ 5 } }) == std::optional{ pending }, "a turn that proposes nothing leaves the proposal as it is");
		expect(merge_tour_proposal(std::nullopt, incoming) == std::optional{ incoming }, "with nothing pending it is the proposal");

		// [[BPR-1914]] v002. Threads: each turn belongs to the part it was
		// asked from; a turn's proposed parts know their run.
		auto       threads    = tour_agent_session{ };
		const auto stopThread = tour_thread{ .Kind = tour_thread_kind::stop, .Stop = tour_stop_id{ 7 } };
		const auto code       = tour_passage{ .Field = tour_passage_field::stop_code, .Text = "clear();", .Path = "src/a.cpp", .FirstLine = 4U, .LastLine = 4U };
		const auto onStop     = begin_tour_ask(threads, stopThread, code, "Why clear here?");
		static_cast<void>(answer_tour_ask(threads, *onStop, "Because.", { }));
		const auto otherStop = tour_thread{ .Kind = tour_thread_kind::stop, .Stop = tour_stop_id{ 8 } };
		const auto onOther   = begin_tour_ask(threads, otherStop, std::nullopt, "And this?");
		static_cast<void>(answer_tour_ask(threads, *onOther, "That.", { }));
		expect(thread_runs(threads, stopThread).size() == 1U && thread_runs(threads, stopThread).front()->Passage == code, "a stop's thread holds its turns, with the code they asked about");
		expect(thread_runs(threads, tour_thread{ .Kind = tour_thread_kind::stop, .Stop = tour_stop_id{ 9 } }).empty(), "another part's thread is empty");
		// [[BPR-1925]]. The Tour tab's badge: each part with a chat, once.
		expect(chat_threads(threads) == std::vector<tour_thread>{ stopThread, otherStop }, "the parts with chats, each once, in the order of their first turn");
		expect(tour_conversation_of(threads).Turns.front().Thread == stopThread, "the replay says which thread each turn was in");
		expect(!begin_tour_ask(threads, stopThread, tour_passage{ .Field = tour_passage_field::stop_code, .Text = "x", .FirstLine = 5U, .LastLine = 4U }, "Bad lines?"), "code lines out of order are refused");
		const auto asked = propose_tour_changes(*onStop, answer, files, tour);
		expect(std::ranges::all_of(asked.Items, [&](const tour_proposal_item& aItem) { return aItem.Run == *onStop && proposed_in_thread(threads, aItem); }), "an ask turn's parts are its thread's");
		const auto drafted = begin_tour_run(threads, tour_agent_request::draft_tour, tour_agent_tools::read_only, "Draft the tour");
		expect(!proposed_in_thread(threads, propose_tour(*drafted, answer.Changes, files, tour).Items.front()), "a draft's parts are not");

		// [[BPR-1914]] v003. One side chat is one thread: it replays only its
		// own turns; Update turns propose only their part; the host's timing.
		const auto own = tour_conversation_of(threads, stopThread);
		expect(own.Turns.size() == 1U && own.Turns.front().Asked == "Why clear here?", "a stop's chat replays its own turns only");
		expect(tour_conversation_of(threads, otherStop).Turns.front().Asked == "And this?", "another stop's chat its own");
		expect(tour_conversation_of(threads, tour_thread{ .Kind = tour_thread_kind::stop, .Stop = tour_stop_id{ 9 } }).Turns.empty(), "an empty chat replays nothing");
		static_cast<void>(finish_tour_run(threads, *drafted, tour_agent_run_state::answered, "Proposed 1 stop."));
		expect(tour_conversation_of(threads, tour_thread{ }).Turns.size() == 1U && tour_conversation_of(threads, tour_thread{ }).Turns.front().Asked == "Draft the tour", "the tour's chat has the whole-tour drafts");
		const auto update = begin_tour_ask(threads, stopThread, std::nullopt, "Update this stop from our chat", true);
		expect(update && threads.Runs.back().Update, "an Update turn says so");
		const auto everything = propose_tour_changes(*update, answer, files, tour);
		const auto partOnly   = keep_thread_part(everything, stopThread);
		expect(partOnly.Items.size() == 1U && partOnly.Items.front().Part == tour_proposal_part::stop_text && partOnly.Items.front().StopId == tour_stop_id{ 7 }, "an Update keeps only its stop's new explanation");
		expect(keep_thread_part(everything, tour_thread{ }).Items.size() == everything.Items.size(), "the tour's chat keeps everything");
		expect(!time_tour_run(threads, *update, 12U), "a running turn has no time yet");
		static_cast<void>(answer_tour_ask(threads, *update, "Done.", { }));
		expect(time_tour_run(threads, *update, 12U) && threads.Runs.back().Seconds == 12U, "an ended turn keeps how long it worked");
		// [[BPR-1941]]. Delete takes a turn that ended without an answer out
		// of its thread; an answer, a running turn and a draft stay.
		expect(!remove_tour_run(threads, *update), "an answered turn is not deleted");
		const auto unanswered = begin_tour_ask(threads, stopThread, std::nullopt, "Is this safe?");
		expect(!remove_tour_run(threads, *unanswered), "a running turn is not deleted");
		static_cast<void>(finish_tour_run(threads, *unanswered, tour_agent_run_state::failed, "Claude Code exited with an error."));
		const auto before = threads.Runs.size();
		expect(remove_tour_run(threads, *unanswered) && threads.Runs.size() == before - 1U && find_tour_run(threads, *unanswered) == nullptr, "a failed turn is deleted");
		expect(tour_conversation_of(threads, stopThread).Turns.size() == 2U, "its thread replays the rest");
		expect(!remove_tour_run(threads, *unanswered), "once");
		expect(!remove_tour_run(threads, *drafted), "a draft is not a chat turn to delete");
	}
	// A fresh run is outside its chat's conversation, so the chat's next
	// question starts from its answer: Draft Tour's first draft in the
	// whole tour's chat (what Ask more on a proposed stop asked for), an
	// Enhance in its part's chat (what Ask more on its suggestion did).
	void fresh_answers()
	{
		const auto whole   = tour_thread{ };
		const auto part    = tour_thread{ .Kind = tour_thread_kind::stop, .Stop = tour_stop_id{ 7 } };
		auto       fresh   = tour_agent_session{ };
		auto       waits   = std::optional<tour_proposal>{ };
		const auto carried = [&](const tour_thread& aThread) { return fresh_answer_to_carry(fresh, aThread, waits); };
		expect(!carried(whole) && !carried(part), "with nothing run, nothing is carried");
		const auto first = begin_tour_run(fresh, tour_agent_request::draft_tour, tour_agent_tools::none, "Draft Tour");
		expect(!carried(whole), "a draft still running has no answer to carry");
		static_cast<void>(finish_tour_run(fresh, *first, tour_agent_run_state::answered, "Proposed 2 stops."));
		expect(carried(whole) == first, "the whole tour's next question starts from the draft's answer");
		expect(!carried(part), "a stop's chat does not: the draft is the whole tour's");
		// A question that never reached the agent, or ended without an answer,
		// may not have taken it.
		const auto refused = begin_tour_ask(fresh, whole, std::nullopt, "Fewer stops?");
		expect(!carried(whole), "while the question that carries it runs, nothing more waits");
		static_cast<void>(finish_tour_run(fresh, *refused, tour_agent_run_state::failed, "The tour agent was still finishing its last run."));
		expect(carried(whole) == first, "a question that failed leaves the draft's answer waiting");
		const auto stopped = begin_tour_ask(fresh, whole, std::nullopt, "Fewer stops?");
		static_cast<void>(finish_tour_run(fresh, *stopped, tour_agent_run_state::cancelled, "Stopped."));
		expect(carried(whole) == first, "so does one that was stopped");
		// Another part's question does not take it.
		const auto elsewhere = begin_tour_ask(fresh, part, std::nullopt, "Why clear here?");
		static_cast<void>(answer_tour_ask(fresh, *elsewhere, "Because.", { }));
		expect(carried(whole) == first && !carried(part), "a stop's own question neither takes the draft's answer nor is given it");
		const auto taken = begin_tour_ask(fresh, whole, std::nullopt, "Fewer stops?");
		static_cast<void>(answer_tour_ask(fresh, *taken, "Merged two.", { }));
		expect(!carried(whole), "once a question of the whole tour's chat is answered, the draft's answer is carried");
		// A later draft is carried again; a draft that failed is not, and
		// brings no older draft back.
		const auto failed = begin_tour_run(fresh, tour_agent_request::draft_tour, tour_agent_tools::none, "Draft Tour");
		static_cast<void>(finish_tour_run(fresh, *failed, tour_agent_run_state::failed, "Claude Code exited with an error."));
		expect(!carried(whole), "a draft that failed has no answer, and the one before it was carried");
		const auto again = begin_tour_run(fresh, tour_agent_request::draft_tour, tour_agent_tools::none, "Draft Tour");
		static_cast<void>(finish_tour_run(fresh, *again, tour_agent_run_state::answered, "Proposed 3 stops."));
		expect(carried(whole) == again, "a new draft's answer waits for the next question");
		// An Enhance is a turn of its part's thread that no conversation holds.
		const auto enhance      = begin_tour_ask(fresh, part, std::nullopt, "Enhance the writing of this stop's explanation.", true);
		fresh.Runs.back().Fresh = true;
		expect(!carried(part), "an Enhance still running has no suggestion to carry");
		static_cast<void>(answer_tour_ask(fresh, *enhance, "Tightened.", { }));
		expect(!carried(part), "an Enhance that proposed nothing leaves nothing to start from");
		const auto suggests = [](const tour_agent_run_id aRun) {
			auto item = tour_proposal_item{ };
			item.Part = tour_proposal_part::stop_text;
			item.Text = "Tightened words.";
			item.Run  = aRun;
			auto made = tour_proposal{ };
			made.Run  = aRun;
			made.Items.push_back(std::move(item));
			return made;
		};
		waits = suggests(*enhance);
		expect(carried(part) == enhance, "the stop's next question starts from the Enhance's suggestion while it waits");
		auto decided = *waits;
		expect(decide_tour_proposal(decided, 0U, tour_proposal_decision::discarded, ""), "the suggestion is discarded");
		expect(!fresh_answer_to_carry(fresh, part, decided), "a discarded suggestion is not carried");
		decided = *waits;
		expect(decide_tour_proposal(decided, 0U, tour_proposal_decision::accepted, "Tightened words."), "the suggestion is accepted");
		expect(!fresh_answer_to_carry(fresh, part, decided), "nor an accepted one: its words are the tour's now");
		expect(carried(whole) == again, "and the whole tour's still from its draft");
		expect(!carried(tour_thread{ .Kind = tour_thread_kind::stop, .Stop = tour_stop_id{ 8 } }), "another stop's chat carries neither");
		const auto newer        = begin_tour_ask(fresh, part, std::nullopt, "Enhance the writing of this stop's explanation.", true);
		fresh.Runs.back().Fresh = true;
		static_cast<void>(answer_tour_ask(fresh, *newer, "Tightened again.", { }));
		expect(!carried(part), "the newer Enhance is the one asked of, and the proposal that waits is the older one's");
		waits = suggests(*newer);
		expect(carried(part) == newer, "of two Enhances, the newer is the one carried");
		const auto follow = begin_tour_ask(fresh, part, std::nullopt, "Why is that better?");
		static_cast<void>(answer_tour_ask(fresh, *follow, "It names the call.", { }));
		expect(!carried(part), "and an answered question of the stop's chat has taken it");
		// The same runs give the same answer: nothing but the session decides.
		expect(fresh_answer_to_carry(fresh, whole, waits) == fresh_answer_to_carry(tour_agent_session{ fresh }, whole, waits), "equal sessions and proposals carry the same answer");
	}
	template <typename T>
	auto identity(const unsigned char aSeed) -> T
	{
		std::array<std::uint8_t, 32> bytes{ };
		bytes[0] = aSeed;
		return T{ bytes };
	}
	auto head() -> git_commit_oid { return *parse_git_commit_oid("1111111111111111111111111111111111111111"); }
	auto lines(const std::uint32_t aFirst, const std::uint32_t aLast, const std::string& aPath = "src/item.cpp") -> tour_source_range
	{
		const auto comparison = identity<file_comparison_digest>(2);
		return { { comparison, diff_side::right, aFirst }, { comparison, diff_side::right, aLast }, head(), { }, aPath };
	}
	/// A tour of `aStops` stops, each on lines of its own: confirmed, or (with
	/// `aToConfirm`) given as lines to confirm, as an accepted proposed stop is.
	auto six_stop_tour(const std::size_t aStops = 6U, const bool aToConfirm = false) -> review_tour
	{
		auto tour = review_tour{ .Id = tour_draft_id{ 1 }, .Owner = { bpr_profile_id{ 1 }, git_host_id{ 2 }, identity<host_authority_fingerprint>(3), github_account_id{ 4 }, repository_id{ 5 }, pull_request_id{ 6 } }, .Base = *parse_git_commit_oid("2222222222222222222222222222222222222222"), .Head = head() };
		for (std::size_t index = 0U; index < aStops; ++index) {
			auto       insert = tour_command{ .Draft = tour.Id, .Owner = tour.Owner, .ExpectedRevision = tour.Revision, .Kind = tour_command_kind::insert, .Position = index };
			const auto first  = static_cast<std::uint32_t>(index * 10U);
			if (aToConfirm) {
				insert.Value = tour_stop_of({ "src/item.cpp", first + 1U, first + 5U, "Stop " + std::to_string(index + 1U), "Body " + std::to_string(index + 1U) }, head());
			} else {
				insert.Value = { .Title = "Stop " + std::to_string(index + 1U), .Body = "Body " + std::to_string(index + 1U), .Original = lines(first, first + 4U), .Mapping = tour_mapping::exact_original };
			}
			const auto outcome = apply(tour, insert);
			expect(outcome.Refusal == tour_refusal::none, "the fixture tour's stop is inserted");
			tour = outcome.Accepted;
		}
		return tour;
	}
	auto ids(const review_tour& aTour) -> std::vector<tour_stop_id>
	{
		auto list = std::vector<tour_stop_id>{ };
		for (const auto& stop : aTour.Stops) {
			list.push_back(stop.Id);
		}
		return list;
	}
	auto find_part(const tour_proposal& aProposal, const tour_proposal_part aPart) -> const tour_proposal_item*
	{
		const auto found = std::ranges::find(aProposal.Items, aPart, &tour_proposal_item::Part);
		return found == aProposal.Items.end() ? nullptr : &*found;
	}

	/// [[BPR-1930]] AC1, AC2. "Too many stops", "merge 2 and 3", "focus on
	/// the renderer": the core checks each part against the tour, and
	/// accepting a part changes the tour exactly as it says.
	void revision()
	{
		const auto tour     = six_stop_tour();
		const auto before   = ids(tour);
		const auto files    = std::vector<tour_anchor_file>{ { .Path = "src/item.cpp", .HeadLines = 400U } };
		auto       answer   = tour_ask_answer{ .Reply = "Fewer stops." };
		answer.Revision     = tour_revision{ .Remove = { 5U }, .Merges = { { .Stops = { 3U, 2U }, .Title = "Both halves", .Explanation = "One stop for both." } }, .Focus = "  the renderer  " };
		const auto proposal = propose_tour_changes(tour_agent_run_id{ 4 }, answer, files, tour);
		expect(proposal.Items.size() == 2U && proposal.Refused.empty(), "a merge and a removal are proposed");
		const auto* merge = find_part(proposal, tour_proposal_part::merge_stops);
		expect(merge != nullptr && merge->Stops == std::vector{ before[1], before[2] } && merge->Stop.Title == "Both halves" && merge->ReplacesAuthorText, "the merge names stops 2 and 3, in tour order, and says it replaces their text");
		const auto* removal = find_part(proposal, tour_proposal_part::remove_stop);
		expect(removal != nullptr && removal->StopId == before[4] && removal->Stop.Title == "Stop 5", "the removal names stop 5");
		// [[BPR-1930]] follow-up. The focus is no part to accept: it is read,
		// trimmed, for the host to apply at once.
		expect(proposal.Focus == "the renderer", "the focus is read, trimmed, beside the parts");
		expect(structural(tour_proposal_part::merge_stops) && !structural(tour_proposal_part::stop_text) && takes_text(tour_proposal_part::merge_stops) && !takes_text(tour_proposal_part::remove_stop), "parts say what they change and take");
		const auto tally = tally_of(proposal);
		expect(tally.Merges == 1U && tally.Removals == 1U && tally.Focus && !tally.Reorder, "the tally counts the revision");

		// Nothing changes until accepted: the proposal is a value beside the tour.
		expect(ids(tour) == before, "proposing changes nothing");
		auto       decided    = proposal;
		const auto mergeIndex = static_cast<std::size_t>(merge - proposal.Items.data());
		expect(decide_tour_proposal(decided, mergeIndex, tour_proposal_decision::accepted, "One stop for both, edited."), "the merge is accepted with the author's edit");
		const auto merged = apply_tour_revision(tour, decided.Items[mergeIndex]);
		expect(merged && merged->Stops.size() == 5U, "accepting the merge leaves five stops");
		expect(ids(*merged) == std::vector{ before[0], before[1], before[3], before[4], before[5] }, "the merged stop takes stop 2's place and stop 3 goes");
		const auto& one = merged->Stops[1];
		expect(one.Title == "Both halves" && one.Body == "One stop for both, edited.", "the merged stop has the accepted title and text");
		expect(one.Original == tour.Stops[1].Original && std::ranges::find(one.Related, *tour.Stops[2].Original) != one.Related.end(), "the merged stop covers both sources' lines");
		expect(validate(*merged) == tour_refusal::none, "the merged tour is valid");
		const auto removalIndex = static_cast<std::size_t>(removal - proposal.Items.data());
		expect(decide_tour_proposal(decided, removalIndex, tour_proposal_decision::accepted, { }), "a removal is accepted without a text");
		const auto removed = apply_tour_revision(*merged, decided.Items[removalIndex]);
		expect(removed && ids(*removed) == std::vector{ before[0], before[1], before[3], before[5] }, "accepting the removal takes stop 5 out, and only it");
		expect(!apply_tour_revision(*removed, decided.Items[removalIndex]), "a removal of a stop no longer there is refused");

		// A pending part that names a stop an accepted merge took is let go.
		auto stale    = proposal;
		auto otherCut = tour_proposal_item{ .Part = tour_proposal_part::remove_stop, .StopId = before[2] };
		stale.Items.push_back(otherCut);
		expect(prune_tour_proposal(stale, *merged) == 2U, "the merge itself and the removal of stop 3 name a stop that is gone");

		// The core refuses what it can't do.
		auto bad           = tour_ask_answer{ .Reply = "Hmm." };
		bad.Revision       = tour_revision{ .Remove = { 2U, 9U, 0U }, .Merges = { { .Stops = { 2U, 7U }, .Explanation = "x" }, { .Stops = { 4U }, .Explanation = "x" } }, .Order = { 1U, 2U, 3U } };
		const auto refused = propose_tour_changes(tour_agent_run_id{ 5 }, bad, files, tour);
		expect(refused.Items.size() == 1U && refused.Items.front().Part == tour_proposal_part::remove_stop && refused.Items.front().StopId == before[1], "only the removal of stop 2 is valid");
		expect(refused.Refused.size() == 5U, "two merges, two removals and an order that isn't every stop are refused");
		// [[BPR-1937]] AC2. Each refused part says which stops and why.
		const auto refusedAs = [&refused](const tour_revision_kind aKind, const std::vector<std::size_t>& aStops, const tour_revision_refusal aReason) { return std::ranges::find(refused.Refused, tour_refused_part{ .Kind = aKind, .Stops = aStops, .Reason = aReason }) != refused.Refused.end(); };
		expect(refusedAs(tour_revision_kind::merge, { 2U, 7U }, tour_revision_refusal::not_in_tour) && refusedAs(tour_revision_kind::merge, { 4U }, tour_revision_refusal::too_few_stops) && refusedAs(tour_revision_kind::remove, { 9U }, tour_revision_refusal::not_in_tour)
				   && refusedAs(tour_revision_kind::remove, { 0U }, tour_revision_refusal::not_in_tour) && refusedAs(tour_revision_kind::order, { 1U, 2U, 3U }, tour_revision_refusal::not_every_stop),
			   "each refusal names its part, its stops and why");
		expect(refused.RevisesStructure && tally_of(refused).Refused == refused.Refused, "the turn revised the tour's shape, and its tally keeps the refusals");
		auto twice      = tour_ask_answer{ .Reply = "Twice." };
		twice.Revision  = tour_revision{ .Remove = { 2U }, .Merges = { { .Stops = { 1U, 2U }, .Explanation = "x" } } };
		const auto once = propose_tour_changes(tour_agent_run_id{ 6 }, twice, files, tour);
		expect(once.Items.size() == 1U && once.Items.front().Part == tour_proposal_part::merge_stops && once.Refused.size() == 1U, "a stop is named by one part only");

		// A reorder: every stop once, in its new order.
		auto reorder     = tour_ask_answer{ .Reply = "Start at the end." };
		reorder.Revision = tour_revision{ .Order = { 6U, 1U, 2U, 3U, 4U, 5U } };
		auto ordered     = propose_tour_changes(tour_agent_run_id{ 7 }, reorder, files, tour);
		expect(ordered.Items.size() == 1U && ordered.Items.front().Part == tour_proposal_part::reorder && ordered.Items.front().Stops.front() == before[5], "the order is proposed by stop");
		const auto reordered = apply_tour_revision(tour, ordered.Items.front());
		expect(reordered && ids(*reordered) == std::vector{ before[5], before[0], before[1], before[2], before[3], before[4] }, "accepting the order puts the stops in it");
		reorder.Revision->Order = { 1U, 2U, 3U, 4U, 5U, 6U };
		expect(propose_tour_changes(tour_agent_run_id{ 8 }, reorder, files, tour).Items.empty(), "the same order proposes nothing");
		// After a removal, the order still puts the stops that are left in it.
		const auto shorter = apply_tour_revision(*reordered, tour_proposal_item{ .Part = tour_proposal_part::remove_stop, .StopId = before[0] });
		expect(shorter && ids(*apply_tour_revision(tour, tour_proposal_item{ .Part = tour_proposal_part::remove_stop, .StopId = before[0] })).size() == 5U, "a stop is removed");
		const auto lateOrder = apply_tour_revision(*apply_tour_revision(tour, tour_proposal_item{ .Part = tour_proposal_part::remove_stop, .StopId = before[0] }), ordered.Items.front());
		expect(lateOrder && ids(*lateOrder) == std::vector{ before[5], before[1], before[2], before[3], before[4] }, "an order outliving a removal orders the stops left");

		// A split: pieces inside the stop's own lines, each anchored.
		auto split        = tour_ask_answer{ .Reply = "Two things happen here." };
		split.Revision    = tour_revision{ .Splits = { { .Stop = 2U, .Into = { { "src/item.cpp", 11U, 12U, "First", "The first." }, { "src/item.cpp", 13U, 15U, "Second", "The second." } } } } };
		const auto pieces = propose_tour_changes(tour_agent_run_id{ 9 }, split, files, tour);
		expect(pieces.Items.size() == 1U && pieces.Items.front().Part == tour_proposal_part::split_stop && pieces.Items.front().StopId == before[1], "the split is proposed");
		const auto halves = apply_tour_revision(tour, pieces.Items.front());
		expect(halves && halves->Stops.size() == 7U && halves->Stops[1].Title == "First" && halves->Stops[2].Title == "Second" && halves->Stops[1].Destination && halves->Stops[1].Destination->FirstLine == 10U, "accepting the split puts its pieces in the stop's place");
		// [[BPR-1900]] follow-up. Its pieces are affirmed at the head the
		// proposing run read: the tour's own here, so none asks again.
		expect(pieces.Items.front().Head == tour.Head && halves->Stops[1].ReaffirmedHead == tour.Head && halves->Stops[2].ReaffirmedHead == tour.Head, "split pieces are affirmed at the run's head");
		auto movedOn = pieces.Items.front();
		movedOn.Head = *parse_git_commit_oid("4444444444444444444444444444444444444444");
		expect(apply_tour_revision(tour, movedOn)->Stops[1].ReaffirmedHead == movedOn.Head && apply_tour_revision(tour, movedOn)->Stops[1].Destination->Commit == *movedOn.Head, "a piece is at the head its run read");
		split.Revision->Splits.front().Into.back().LastLine = 30U;
		expect(propose_tour_changes(tour_agent_run_id{ 10 }, split, files, tour).Refused.size() == 1U, "a piece outside the stop's lines is refused");

		// Accepted proposed stops have lines still to confirm: merged in one
		// file, the merged stop spans them all; in two files it can't.
		const auto toConfirm = six_stop_tour(3U, true);
		auto       spanning  = tour_ask_answer{ .Reply = "Merge." };
		spanning.Revision    = tour_revision{ .Merges = { { .Stops = { 1U, 3U }, .Title = "Ends", .Explanation = "Both ends." } } };
		const auto span      = propose_tour_changes(tour_agent_run_id{ 11 }, spanning, files, toConfirm);
		expect(span.Items.size() == 1U, "a merge of stops to confirm in one file is proposed");
		const auto spanned = apply_tour_revision(toConfirm, span.Items.front());
		expect(spanned && spanned->Stops.size() == 2U && spanned->Stops.front().Destination && spanned->Stops.front().Destination->FirstLine == 0U && spanned->Stops.front().Destination->LastLine == 24U, "the merged stop spans its sources' lines");
		auto mixed                       = toConfirm;
		mixed.Stops[2].Destination->Path = "src/other.cpp";
		expect(propose_tour_changes(tour_agent_run_id{ 12 }, spanning, files, mixed).Refused.size() == 1U, "a merge that would lose a file's lines is refused");

		// A whole-tour turn that revises the proposed stops still waiting.
		auto waiting    = tour_proposal{ .Run = tour_agent_run_id{ 2 } };
		waiting.Items   = { { .Part = tour_proposal_part::stop, .Text = "Old", .Stop = { "src/item.cpp", 1U, 2U, "Old", "Old" } }, { .Part = tour_proposal_part::stop_text, .Text = "Words", .StopId = before[0] } };
		auto revised    = tour_proposal{ .Run = tour_agent_run_id{ 3 }, .RevisesWaitingStops = true };
		revised.Items   = { { .Part = tour_proposal_part::stop, .Text = "New", .Stop = { "src/item.cpp", 3U, 4U, "New", "New" } } };
		const auto both = merge_tour_proposal(waiting, revised);
		expect(both && both->Items.size() == 2U && both->Items.front().Stop.Title == "New" && both->Items.back().Part == tour_proposal_part::stop_text, "the revised stops replace the waiting ones; the rest still waits");
		revised.Items.clear();
		const auto none = merge_tour_proposal(tour_proposal{ .Items = { waiting.Items.front() } }, revised);
		expect(!none, "revising every waiting stop away leaves no proposal");
		// A new structural part about the same stop supersedes the old.
		auto       first      = tour_proposal{ .Items = { { .Part = tour_proposal_part::remove_stop, .StopId = before[1] }, { .Part = tour_proposal_part::reorder, .Stops = before } } };
		auto       second     = tour_proposal{ .Items = { { .Part = tour_proposal_part::merge_stops, .Text = "x", .StopId = { }, .Stops = { before[1], before[2] } } } };
		const auto superseded = merge_tour_proposal(first, second);
		expect(superseded && superseded->Items.size() == 2U && superseded->Items.back().Part == tour_proposal_part::reorder, "a merge of stop 2 supersedes its removal, and the order stays");
		expect(propose_tour_changes(tour_agent_run_id{ 12 }, spanning, files, mixed).Refused.front().Reason == tour_revision_refusal::different_files, "[[BPR-1937]] a merge across files says so");

		// [[BPR-1937]] AC1. A newer revision of the tour's shape replaces the
		// earlier plan whole, even naming other stops, and even when every
		// part of it was refused; a stop's new explanation waiting stays.
		auto earlier    = tour_proposal{ .Items = { { .Part = tour_proposal_part::remove_stop, .StopId = before[5] }, { .Part = tour_proposal_part::stop_text, .Text = "Words", .StopId = before[0] } } };
		auto newer      = tour_ask_answer{ .Reply = "Merge instead." };
		newer.Revision  = tour_revision{ .Merges = { { .Stops = { 1U, 2U }, .Explanation = "x" } } };
		const auto plan = merge_tour_proposal(earlier, propose_tour_changes(tour_agent_run_id{ 13 }, newer, files, tour));
		expect(plan && plan->Items.size() == 2U && plan->Items.front().Part == tour_proposal_part::merge_stops && plan->Items.back().Part == tour_proposal_part::stop_text, "the newer plan replaces the earlier one; the explanation still waits");
		newer.Revision         = tour_revision{ .Merges = { { .Stops = { 1U, 9U }, .Explanation = "x" } } };
		const auto refusedPlan = merge_tour_proposal(earlier, propose_tour_changes(tour_agent_run_id{ 14 }, newer, files, tour));
		expect(refusedPlan && refusedPlan->Items.size() == 1U && refusedPlan->Items.front().Part == tour_proposal_part::stop_text && refusedPlan->Refused.size() == 1U, "a newer plan refused whole still withdraws the earlier one, and says why");
		auto question     = tour_ask_answer{ .Reply = "It reads well." };
		question.Revision = tour_revision{ };
		expect(merge_tour_proposal(earlier, propose_tour_changes(tour_agent_run_id{ 15 }, question, files, tour)) == earlier, "an answer with no revision of the shape leaves the plan waiting");
	}

	/// [[BPR-1930]] AC2, AC3. The focus is remembered; feedback given while
	/// Draft the tour runs waits for its proposal.
	void focus_and_feedback()
	{
		auto session = tour_agent_session{ };
		expect(!set_tour_focus(session, "  ") && session.Focus.empty(), "a blank focus is refused");
		expect(set_tour_focus(session, " the renderer ") && session.Focus == "the renderer", "the focus is kept, trimmed");
		expect(!set_tour_focus(session, std::string(maximum_tour_focus_bytes + 1U, 'x')), "an overlong focus is refused");
		expect(clear_tour_focus(session) && session.Focus.empty() && !clear_tour_focus(session), "the focus clears once");
		// [[BPR-1930]] follow-up. A whole-tour turn's focus applies at once and
		// its turn keeps what it replaced, for Undo.
		{
			auto       focused = tour_agent_session{ };
			const auto first   = begin_tour_ask(focused, tour_thread{ }, std::nullopt, "Focus on the renderer");
			expect(!apply_tour_focus(focused, *first, "the renderer"), "a running turn sets no focus yet");
			static_cast<void>(answer_tour_ask(focused, *first, "Focused.", { }));
			expect(apply_tour_focus(focused, *first, "the renderer") && focused.Focus == "the renderer" && focused.Runs.back().FocusSet == "the renderer" && focused.Runs.back().FocusBefore.empty(), "it applies at once, remembering there was none");
			const auto second = begin_tour_ask(focused, tour_thread{ }, std::nullopt, "Now the shaders");
			static_cast<void>(answer_tour_ask(focused, *second, "Focused.", { }));
			expect(apply_tour_focus(focused, *second, "the shaders") && focused.Runs.back().FocusBefore == "the renderer", "a later focus remembers the one it replaced");
			expect(!tour_focus_undoable(focused, focused.Runs.front()) && !undo_tour_focus(focused, *first), "an older turn's Undo goes once its focus is replaced");
			expect(undo_tour_focus(focused, *second) && focused.Focus == "the renderer" && focused.Runs.back().FocusUndone, "Undo brings the earlier focus back");
			expect(!undo_tour_focus(focused, *second), "and only once");
			expect(undo_tour_focus(focused, *first) && focused.Focus.empty(), "the first turn's Undo is back with its focus, and clears it");
		}
		expect(!queue_tour_feedback(session, "Fewer stops"), "with no draft running there is nothing to wait for");
		const auto draft = begin_tour_run(session, tour_agent_request::draft_tour, tour_agent_tools::read_only, "Draft the tour");
		expect(queue_tour_feedback(session, "Fewer stops") && queue_tour_feedback(session, "Start at main()"), "feedback waits while the draft runs");
		expect(session.Waiting == std::string{ "Fewer stops\n\nStart at main()" }, "both pieces wait, in order");
		expect(!queue_tour_feedback(session, " "), "blank feedback is refused");
		static_cast<void>(finish_tour_run(session, *draft, tour_agent_run_state::answered, "Proposed 6 stops."));
		const auto taken = take_tour_feedback(session);
		expect(taken && taken->starts_with("Fewer stops") && !session.Waiting && !take_tour_feedback(session), "the feedback is taken once");
		// The tour chat's proposals wait in the tour; a part's stay in its chat.
		const auto tourTurn = begin_tour_ask(session, tour_thread{ }, std::nullopt, "Too many stops");
		static_cast<void>(answer_tour_ask(session, *tourTurn, "Fewer.", { }));
		const auto partTurn = begin_tour_ask(session, tour_thread{ .Kind = tour_thread_kind::stop, .Stop = tour_stop_id{ 1 } }, std::nullopt, "Rewrite");
		static_cast<void>(answer_tour_ask(session, *partTurn, "Done.", { }));
		expect(!proposed_in_thread(session, tour_proposal_item{ .Run = *tourTurn }) && proposed_in_thread(session, tour_proposal_item{ .Run = *partTurn }), "the tour chat's proposal waits in the tour");
	}

	/// [[BPR-1931]] AC1, AC2. Reset clears the draft's text and stops and
	/// keeps its identity and published binding; a published stop is
	/// retired, so GitHub keeps it until the author publishes again.
	void reset()
	{
		auto tour                 = six_stop_tour(2U);
		tour.Remote               = tour_remote_binding{ };
		tour.Stops.front().Remote = tour_remote_binding{ };
		auto session              = tour_agent_session{ };
		static_cast<void>(set_tour_focus(session, "x"));
		const auto turn = begin_tour_ask(session, tour_thread{ }, std::nullopt, "Hi");
		static_cast<void>(answer_tour_ask(session, *turn, "Hello.", { }));
		auto       proposal = tour_proposal{ .Items = { { .Part = tour_proposal_part::stop_text, .Text = "S", .StopId = tour.Stops.front().Id } } };
		const auto tally    = reset_tally_of(tour, session, proposal);
		expect(tally.Stops == 2U && tally.Proposals == 1U && tally.Chats == 1U && tally.Focus && tally.Published && resettable(tally), "the reset says what it clears");
		const auto cleared = reset_tour(tour);
		expect(cleared.Stops.empty(), "nothing is left of the draft's stops");
		expect(cleared.Id == tour.Id && cleared.Owner == tour.Owner && cleared.Head == tour.Head && cleared.Remote == tour.Remote, "its identity and its published binding stay");
		expect(cleared.Retired.size() == 1U && cleared.Retired.front() == tour.Stops.front(), "the published stop is retired whole, as Remove retires it");
		expect(!resettable(reset_tally_of(cleared, tour_agent_session{ }, std::nullopt)), "an empty tour has nothing to reset");
		// The host restores the reset as it restores any tour: one Undo.
		const auto restored = apply(cleared, tour_command{ .Draft = cleared.Id, .Owner = cleared.Owner, .ExpectedRevision = cleared.Revision, .Kind = tour_command_kind::restore, .Restore = tour });
		expect(restored.Refusal == tour_refusal::none && restored.Accepted.Stops == tour.Stops, "restoring the snapshot gives the draft back exactly");
		expect(cleared.ChatGeneration == 1U && restored.Accepted.ChatGeneration == tour.ChatGeneration && restored.Accepted.LastChatGeneration == cleared.LastChatGeneration, "Undo reset restores original associations while retaining the namespace high water");
		expect(reset_tour(restored.Accepted).ChatGeneration > cleared.ChatGeneration, "reset after Undo never inherits the abandoned reset draft's sessions");
		// [[BPR-1931]] follow-up, owner: "Reset tour doesn't seem to reset
		// unaccepted draft tour suggestions." A tour empty but for the agent's
		// proposals still has something to reset, yet is already its own reset:
		// the tour host takes restoring it as no change, so the host clears the
		// proposals without asking it to.
		expect(resettable(reset_tally_of(cleared, tour_agent_session{ }, proposal)) && reset_tour(cleared).ChatGeneration != cleared.ChatGeneration, "a proposal-only reset detaches native chat associations too");
		const auto same = apply(cleared, tour_command{ .Draft = cleared.Id, .Owner = cleared.Owner, .ExpectedRevision = cleared.Revision, .Kind = tour_command_kind::restore, .Restore = reset_tour(cleared) });
		expect(same.Refusal == tour_refusal::none && same.Changed, "a proposal-only reset durably changes the native chat namespace");
	}

	/// [[BPR-1900]] follow-up, owner 2026-11-07: "Why did my tour draft have
	/// this warning at every stop". A drafted stop is affirmed at the head its
	/// run read, so it asks to be reaffirmed only once the head moves on, and
	/// is still not Ready until its lines are confirmed.
	void proposal_heads()
	{
		const auto files    = std::vector<tour_anchor_file>{ { "src/renderer.cpp", true, 40U, std::nullopt } };
		const auto read     = *parse_git_commit_oid("2222222222222222222222222222222222222222");
		const auto observed = *parse_git_commit_oid("3333333333333333333333333333333333333333");
		auto       draft    = review_tour{ };
		draft.ObservedHead  = observed;
		const auto answer   = tour_draft_answer{ .Stops = { { "src/renderer.cpp", 2U, 5U, "Where drawing starts", "draw() is the one entry point." } } };
		const auto made     = propose_tour(tour_agent_run_id{ 1 }, answer, files, draft, read);
		expect(made.Items.size() == 1U && std::ranges::all_of(made.Items, [&read](const tour_proposal_item& aItem) { return aItem.Head == read; }), "every part carries the head its run read");
		const auto fallback = propose_tour(tour_agent_run_id{ 2 }, answer, files, draft);
		expect(std::ranges::all_of(fallback.Items, [&observed](const tour_proposal_item& aItem) { return aItem.Head == observed; }), "without the run's head, the tour's observed head");
		const auto asked = propose_tour_changes(tour_agent_run_id{ 3 }, tour_ask_answer{ .Reply = "r", .Changes = answer }, files, draft, read);
		expect(!asked.Items.empty() && std::ranges::all_of(asked.Items, [&read](const tour_proposal_item& aItem) { return aItem.Head == read; }), "a chat turn's parts carry its head too");
		const auto stop = tour_stop_of(made.Items[0].Stop, proposal_head(made.Items[0], draft));
		expect(stop.ReaffirmedHead == read && stop.Destination && stop.Destination->Commit == read, "the accepted stop is at, and affirmed at, the run's head");
		expect(!ready(stop) && reaffirm_need(stop) == tour_reaffirm_need::confirmed_lines, "it is not Ready, and reaffirming it waits for its lines");
		expect(reaffirm_need(tour_stop{ .Title = "t" }) == tour_reaffirm_need::explanation && reaffirm_need(tour_stop{ .Body = "b" }) == tour_reaffirm_need::title, "a missing title or explanation is named first");
	}
	void captured_targets_and_decisions()
	{
		auto tour = review_tour{ };
		tour.Id   = tour_draft_id{ 1 };
		tour.Stops.push_back(tour_stop{ .Id = tour_stop_id{ 4 }, .Title = "four", .Body = "original four" });
		tour.Stops.push_back(tour_stop{ .Id = tour_stop_id{ 8 }, .Title = "eight", .Body = "original eight" });
		auto current = tour;
		std::ranges::reverse(current.Stops);
		auto answer = tour_ask_answer{ };
		answer.StopTexts.push_back({ 1U, "new four" });
		const auto proposal = propose_tour_changes(tour_agent_run_id{ 3 }, answer, { }, tour, current, std::nullopt);
		expect(proposal.Items.size() == 1U && proposal.Items.front().StopId == tour_stop_id{ 4 } && acceptable(proposal.Items.front()), "returned display number resolves against submitted stable identity after reorder");
		current.Stops.back().Body = "new manual four";
		const auto stale          = propose_tour_changes(tour_agent_run_id{ 3 }, answer, { }, tour, current, std::nullopt);
		expect(stale.Items.size() == 1U && !acceptable(stale.Items.front()), "newer manual target changes refuse delayed proposal");
		auto session          = tour_agent_session{ };
		auto run              = tour_agent_run{ };
		run.Id                = tour_agent_run_id{ 3 };
		run.Conversation      = "origin-generation";
		run.ConversationScope = "origin-thread";
		session.Runs.push_back(run);
		remember_tour_proposal(session, std::nullopt, proposal);
		auto accepted = proposal;
		expect(decide_tour_proposal(accepted, 0U, tour_proposal_decision::accepted, "author edit"), "author can accept captured proposal");
		remember_tour_proposal(session, proposal, accepted);
		expect(session.ProposalRecords.size() == 2U && session.ProposalRecords.back().Outcome == "accepted" && session.ProposalRecords.back().Conversation == "origin-generation", "accepted outcome retains original run/generation, including author edits");
		remember_tour_proposal(session, proposal, std::nullopt);
		expect(session.ProposalRecords.back().Outcome == "superseded", "replaced pending proposal is distinct from acceptance");
		remember_tour_proposal(session, std::nullopt, stale);
		expect(session.ProposalRecords.back().Outcome == "refused", "stale target refusal is distinct from author discard");
	}

}

namespace {
	/// [[BPR-2154]] (look queue-tour-v002). A message steered into a tour
	/// part's running turn is on that turn at once; the run's end settles
	/// each, in the order written; an ended turn takes no more.
	void steered()
	{
		auto       session = tour_agent_session{ };
		const auto run     = begin_tour_ask(session, tour_thread{ }, std::nullopt, "Is the order good?");
		expect(run.has_value(), "a turn runs");
		expect(!note_tour_steered(session, *run, { }), "an empty message is not kept");
		expect(note_tour_steered(session, *run, { .Text = "Start at main().", .AfterSteps = 2U }) && note_tour_steered(session, *run, { .Text = "And fewer stops." }),
			   "both are kept on the running turn");
		expect(session.Runs.back().Steered.size() == 2U && session.Runs.back().Steered[0].Text == "Start at main()." && session.Runs.back().Steered[0].Disposition == agent_steer_disposition::sent,
			   "in order, sent while it runs");
		expect(answer_tour_ask(session, *run, "Yes.", tour_proposal_tally{ }), "the turn ends");
		expect(!note_tour_steered(session, *run, { .Text = "Late." }), "an ended turn takes none");
		expect(settle_tour_steered(session, *run, { agent_steer_disposition::consumed }), "the end settles them");
		expect(session.Runs.back().Steered[0].Disposition == agent_steer_disposition::consumed && session.Runs.back().Steered[1].Disposition == agent_steer_disposition::sent,
			   "each by its own ending; one not reported keeps what it had");
		expect(!settle_tour_steered(session, tour_agent_run_id{ 99U }, { }), "an unknown run is refused");
		auto       full = tour_agent_session{ };
		const auto busy = begin_tour_ask(full, tour_thread{ }, std::nullopt, "Busy?");
		for (auto index = 0U; index < maximum_steers_per_run; ++index) {
			expect(note_tour_steered(full, *busy, { .Text = "more" }), "up to the bound");
		}
		expect(!note_tour_steered(full, *busy, { .Text = "one too many" }), "no more than one run may take");
	}

	/// [[BPR-NNNN]], owner 2026-12-04: "when we click draft tour there is
	/// currently no feedback". Draft Tour's state, as its control and the line
	/// beside it say it.
	void draft_tour_progress_transitions()
	{
		using phase     = draft_tour_phase;
		using event     = draft_tour_event;
		const auto idle = draft_tour_progress{ };
		expect(!draft_tour_running(idle) && !draft_tour_stoppable(idle), "idle: nothing runs, nothing to stop");
		expect(!advance_draft_tour(idle, event::answered, 3U), "an answer with nothing asked is stale");
		expect(!advance_draft_tour(idle, event::stop_asked), "Stop with nothing running does nothing");
		expect(!advance_draft_tour(idle, event::put_away), "nothing to put away");

		const auto drafting = advance_draft_tour(idle, event::started);
		expect(drafting && drafting->Phase == phase::drafting && draft_tour_running(*drafting) && draft_tour_stoppable(*drafting), "the click starts drafting at once");
		expect(!advance_draft_tour(*drafting, event::started), "a second start while one runs is refused");
		expect(!advance_draft_tour(*drafting, event::put_away), "a running draft is not put away");

		const auto proposed = advance_draft_tour(*drafting, event::answered, 4U);
		expect(proposed && proposed->Phase == phase::proposed && proposed->Proposed == 4U && !draft_tour_running(*proposed), "an answer with parts is proposed");
		expect(!advance_draft_tour(*proposed, event::answered, 2U), "a duplicate answer is stale");
		const auto none = advance_draft_tour(*drafting, event::answered, 0U);
		expect(none && none->Phase == phase::nothing_proposed, "an answer with nothing is said so");
		const auto putAway = advance_draft_tour(*proposed, event::put_away);
		expect(putAway && *putAway == idle, "a decided proposal puts the line away");

		const auto failed = advance_draft_tour(*drafting, event::failed, 0U, "The agent did not answer.");
		expect(failed && failed->Phase == phase::failed && failed->Failure == "The agent did not answer." && !draft_tour_running(*failed), "a failure keeps its words, and Draft Tour is back");
		const auto again = advance_draft_tour(*failed, event::started);
		expect(again && again->Phase == phase::drafting && again->Failure.empty(), "Try again starts afresh");

		const auto stopping = advance_draft_tour(*drafting, event::stop_asked);
		expect(stopping && stopping->Phase == phase::stopping && draft_tour_running(*stopping) && !draft_tour_stoppable(*stopping), "Stop is pressed once; it runs until it ends");
		expect(!advance_draft_tour(*stopping, event::stop_asked), "a second Stop does nothing");
		const auto stopped = advance_draft_tour(*stopping, event::stopped);
		expect(stopped && stopped->Phase == phase::stopped && !draft_tour_running(*stopped) && stopped->Failure.empty(), "stopped: Draft Tour is back, with no failure");
		const auto stoppedByFailure = advance_draft_tour(*stopping, event::failed, 0U, "killed");
		expect(stoppedByFailure && stoppedByFailure->Phase == phase::stopped && stoppedByFailure->Failure.empty(), "a failure after Stop is the stop");
		const auto late = advance_draft_tour(*stopping, event::answered, 2U);
		expect(late && late->Phase == phase::proposed, "an answer that beat the stop is kept");

		// Bounded, cut at a character: "é" is two bytes across the limit.
		auto       longWords = std::string(maximum_draft_tour_failure_bytes - 1U, 'a') + "\xC3\xA9";
		const auto cut       = advance_draft_tour(*drafting, event::failed, 0U, longWords);
		expect(cut && cut->Failure.size() == maximum_draft_tour_failure_bytes - 1U, "a long failure is cut before a split character");
		expect(advance_draft_tour(*drafting, event::failed, 0U, "x") == advance_draft_tour(*drafting, event::failed, 0U, "x"), "equal inputs give equal states");
		expect(draft_tour_phase_name(phase::nothing_proposed) == "nothing_proposed" && draft_tour_phase_name(phase::stopping) == "stopping", "phases have stable names");
	}

	/// [[BPR-2461]], owner 2026-12-01: "11 stops on 4 changed files with
	/// basic changes to each is just too much." The stop budget scales with
	/// the change, sublinearly, and an answer past its cap keeps every stop
	/// with a note.
	void stop_budget()
	{
		const auto patch = std::string_view{ "@@ -1,4 +1,5 @@\n context\n-old\n+new\n+added\n context\n@@ -20,2 +21,1 @@\n-gone\n context\n\\ No newline at end of file\n" };
		expect(measure_tour_change_file(patch) == tour_change_size{ .Files = 1U, .Hunks = 2U, .ChangedLines = 4U }, "a patch counts its hunks and its added and removed lines");
		expect(measure_tour_change_file(std::nullopt) == tour_change_size{ .Files = 1U, .Hunks = 1U, .ChangedLines = 0U }, "a file without a patch is one hunk");
		expect(measure_tour_change_file(std::string_view{ }) == tour_change_size{ .Files = 1U }, "an empty patch is a file and nothing else");
		auto total = tour_change_size{ };
		add_tour_change(total, measure_tour_change_file(patch));
		add_tour_change(total, measure_tour_change_file(std::nullopt));
		expect(total == tour_change_size{ .Files = 2U, .Hunks = 3U, .ChangedLines = 4U }, "files add up");

		expect(tour_stop_budget_for(tour_change_size{ }) == tour_stop_budget{ .Target = 1U, .Cap = 2U }, "nothing measured still allows a stop");
		expect(tour_stop_budget_for({ .Files = 1U, .Hunks = 1U, .ChangedLines = 5U }) == tour_stop_budget{ .Target = 1U, .Cap = 2U }, "one small edit: one stop");
		expect(tour_stop_budget_for({ .Files = 2U, .Hunks = 2U, .ChangedLines = 20U }) == tour_stop_budget{ .Target = 2U, .Cap = 3U }, "two small files: two stops");
		// The owner's case: four files, a basic change to each.
		expect(tour_stop_budget_for({ .Files = 4U, .Hunks = 6U, .ChangedLines = 40U }) == tour_stop_budget{ .Target = 3U, .Cap = 4U }, "four files of basic changes: about three, fewer stops than files");
		expect(tour_stop_budget_for({ .Files = 10U, .Hunks = 25U, .ChangedLines = 400U }) == tour_stop_budget{ .Target = 6U, .Cap = 9U }, "a medium change: about six");
		expect(tour_stop_budget_for({ .Files = 40U, .Hunks = 120U, .ChangedLines = 3000U }) == tour_stop_budget{ .Target = maximum_tour_stop_target, .Cap = maximum_tour_stop_cap }, "a large change reaches the hard cap");
		expect(tour_stop_budget_for({ .Files = 5000U, .Hunks = 50000U, .ChangedLines = 1000000U }).Cap == maximum_tour_stop_cap, "the cap holds however large");
		static_assert(maximum_tour_stop_cap <= maximum_proposed_tour_stops, "the cap is within what an answer may hold");
		auto previous = tour_stop_budget{ };
		for (std::size_t files = 1U; files < 200U; ++files) {
			const auto budget = tour_stop_budget_for({ .Files = files, .Hunks = files * 2U, .ChangedLines = files * 30U });
			expect(budget.Target >= previous.Target && budget.Cap >= previous.Cap && budget.Target < budget.Cap, "a larger change never gets fewer stops, and the cap is above the target");
			previous = budget;
		}

		const auto guidance = tour_stop_budget_guidance({ .Target = 3U, .Cap = 4U });
		expect(guidance.find("about 3 stops, and never more than 4") != std::string::npos, "the request states the target and the cap");
		expect(guidance.find("not one per file or hunk") != std::string::npos && guidance.find("merge related edits into one stop") != std::string::npos, "the request asks for one stop per idea, related edits merged");
		expect(guidance.find("skip mechanical or trivial changes") != std::string::npos && guidance.find("Prefer fewer, richer stops") != std::string::npos, "the request asks to skip trivia and prefer fewer, richer stops");
		expect(tour_stop_budget_guidance({ .Target = 1U, .Cap = 2U }).find("about 1 stop,") != std::string::npos, "one stop is singular");
		expect(tour_stop_budget_guidance({ .Target = 3U, .Cap = 4U }) == guidance, "equal budgets give equal requests");

		const auto four = tour_change_size{ .Files = 4U, .Hunks = 6U, .ChangedLines = 40U };
		expect(tour_stop_budget_note(4U, four).empty(), "within the cap there is no note");
		expect(tour_stop_budget_note(11U, four) == "11 stops for 4 files: Draft Tour aims for about 3. Discard the stops a reviewer can skip, or ask the tour chat to merge them.", "past the cap the author is told");
		expect(tour_stop_budget_note(3U, tour_change_size{ .Files = 1U, .Hunks = 1U, .ChangedLines = 2U }).starts_with("3 stops for 1 file:"), "one file is singular");

		auto answer = tour_draft_answer{ };
		for (std::uint32_t index = 0U; index < 11U; ++index) {
			answer.Stops.push_back({ "src/a.cpp", index + 1U, index + 1U, "Stop", "Why." });
		}
		const auto files = std::vector<tour_anchor_file>{ { .Path = "src/a.cpp", .OnHead = true, .HeadLines = 40U, .Hunks = std::nullopt } };
		auto       made  = propose_tour(tour_agent_run_id{ 9 }, answer, files, review_tour{ });
		note_tour_stop_budget(made, four);
		expect(made.Items.size() == 11U, "no stop is dropped");
		expect(made.BudgetNote.starts_with("11 stops for 4 files"), "the proposal carries the note");
		note_tour_stop_budget(made, { .Files = 60U, .Hunks = 200U, .ChangedLines = 4000U });
		expect(made.BudgetNote.empty(), "within a larger change's cap the note goes");
	}
}

int main()
{
	draft_tour_progress_transitions();
	stop_budget();
	steered();
	captured_targets_and_decisions();
	revision();
	focus_and_feedback();
	reset();
	proposal_heads();
	conversation();
	fresh_answers();
	placement();
	tools_split();
	read_only_tools();
	transcript();
	proposal();
	std::cout << "tour-agent-session:pass\n";
	return EXIT_SUCCESS;
}
