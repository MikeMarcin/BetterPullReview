#include "bpr/core/tour_agent_session.hpp"

#include <algorithm>
#include <array>
#include <string>

namespace bpr::core {
	auto active_tour_thread(const review_tour& aDraft, const tour_thread& aThread) noexcept -> bool
	{
		return aThread.Kind == tour_thread_kind::tour || (aThread.Kind == tour_thread_kind::stop && std::ranges::any_of(aDraft.Stops, [&](const auto& aStop) { return aStop.Id == aThread.Stop; }));
	}

	namespace {
		auto trimmed(std::string_view aText) -> std::string_view
		{
			while (!aText.empty() && (aText.front() == ' ' || aText.front() == '\t')) {
				aText.remove_prefix(1U);
			}
			while (!aText.empty() && (aText.back() == ' ' || aText.back() == '\t')) {
				aText.remove_suffix(1U);
			}
			return aText;
		}
		auto contains(const auto& aList, const std::string_view aValue) -> bool { return std::ranges::find(aList, aValue) != aList.end(); }
		/// One shell command read as a list of commands (joined by `|`, `&&`,
		/// `||` or `;`), each a word list with its quotes removed; nullopt for
		/// anything a shell would read as more than plain commands: a
		/// redirection other than to `/dev/null` (or `2>&1`), a background
		/// job, a substitution or expansion, a subshell or a second line. A
		/// glob only lists file names, so it is admitted. Not a shell: a
		/// deliberately small admission check that refuses whatever it does
		/// not read plainly. Claude Code splits a compound command the same
		/// way before it matches each part against its allowed prefixes, so a
		/// chain it allows is read here too ([[BPR-1900]], installed Claude
		/// 2.1.310 chains `git show --stat HEAD && git show HEAD | head`).
		auto pipeline_of(const std::string_view aCommand) -> std::optional<std::vector<std::vector<std::string>>>
		{
			static constexpr std::array<std::string_view, 9> silenced = { "2>&1", "2>/dev/null", "1>/dev/null", "&>/dev/null", ">/dev/null", "2> /dev/null", "1> /dev/null", "&> /dev/null", "> /dev/null" };
			auto                                             pipeline = std::vector<std::vector<std::string>>{ std::vector<std::string>{ } };
			auto                                             word     = std::string{ };
			bool                                             inWord   = false;
			char                                             quote    = '\0';
			const auto                                       close    = [&] {
				if (inWord) {
					pipeline.back().push_back(std::move(word));
					word.clear();
					inWord = false;
				}
			};
			for (std::size_t at = 0U; at < aCommand.size(); ++at) {
				const char character = aCommand[at];
				if (quote == '\'') {
					if (character == '\'') {
						quote = '\0';
					} else {
						word += character;
					}
					continue;
				}
				if (quote == '"') {
					// A backslash keeps the next character literal (`"a\|b"` is
					// a grep alternation); `$` and a backquote still expand.
					if (character == '\\' && at + 1U < aCommand.size() && aCommand[at + 1U] != '\n') {
						const auto next = aCommand[++at];
						if (next != '$' && next != '`' && next != '"' && next != '\\') {
							word += '\\';
						}
						word += next;
						continue;
					}
					if (character == '$' || character == '`' || character == '\\') {
						return std::nullopt;
					}
					if (character == '"') {
						quote = '\0';
					} else {
						word += character;
					}
					continue;
				}
				if (character == '\'' || character == '"') {
					quote  = character;
					inWord = true;
					continue;
				}
				// Outside quotes a backslash makes the next character literal.
				if (character == '\\' && at + 1U < aCommand.size() && aCommand[at + 1U] != '\n' && aCommand[at + 1U] != '\r') {
					word += aCommand[++at];
					inWord = true;
					continue;
				}
				if (!inWord) {
					const auto rest  = aCommand.substr(at);
					const auto found = std::ranges::find_if(silenced, [&rest](const std::string_view aRedirection) {
						return rest.starts_with(aRedirection) && (rest.size() == aRedirection.size() || std::string_view{ " \t|;&" }.find(rest[aRedirection.size()]) != std::string_view::npos);
					});
					if (found != silenced.end()) {
						at += found->size() - 1U;
						continue;
					}
				}
				if (character == ' ' || character == '\t') {
					close();
					continue;
				}
				if (character == '|' || character == ';' || character == '&') {
					close();
					const auto doubled = at + 1U < aCommand.size() && aCommand[at + 1U] == character;
					if (character == '&' && !doubled) {
						// A background job.
						return std::nullopt;
					}
					if (doubled && character != ';') {
						++at;
					}
					if (pipeline.back().empty()) {
						return std::nullopt;
					}
					pipeline.emplace_back();
					continue;
				}
				if (std::string_view{ "<>`$(){}\n\r\\!#" }.find(character) != std::string_view::npos) {
					return std::nullopt;
				}
				word += character;
				inWord = true;
			}
			if (quote != '\0') {
				return std::nullopt;
			}
			close();
			// A trailing `;` ends the last command; nothing else may.
			if (pipeline.size() > 1U && pipeline.back().empty() && !aCommand.empty() && aCommand.find_last_not_of(" \t") != std::string_view::npos && aCommand[aCommand.find_last_not_of(" \t")] == ';') {
				pipeline.pop_back();
			}
			return pipeline;
		}
		auto segment_refusal(const std::vector<std::string>& aList) -> tour_tool_refusal
		{
			if (aList.empty()) {
				return tour_tool_refusal::shell_syntax;
			}
			const auto& program = aList.front();
			if (program.find('=') != std::string::npos) {
				// An environment assignment can redirect a program (GIT_DIR, PAGER).
				return tour_tool_refusal::argument;
			}
			if (!contains(read_only_programs, program)) {
				return tour_tool_refusal::program;
			}
			for (std::size_t index = 1U; index < aList.size(); ++index) {
				const std::string_view word = aList[index];
				if (program == "find" && (word == "-delete" || word.starts_with("-exec") || word.starts_with("-ok") || word.starts_with("-fprint") || word == "-fls")) {
					return tour_tool_refusal::argument;
				}
				if (program == "sort" && (word.starts_with("-o") || word.starts_with("--output"))) {
					return tour_tool_refusal::argument;
				}
				if ((program == "rg" || program == "grep") && (word.starts_with("--pre") || word == "--hostname-bin")) {
					return tour_tool_refusal::argument;
				}
				if (program == "diff" && word.starts_with("--to-file")) {
					return tour_tool_refusal::argument;
				}
			}
			if (program == "sed") {
				// Print only: `-n`, and a script of line addresses ending in `p`.
				auto quiet  = false;
				auto script = std::string_view{ };
				for (std::size_t index = 1U; index < aList.size(); ++index) {
					const std::string_view word = aList[index];
					if (word == "-n" || word == "--quiet") {
						quiet = true;
					} else if (word.starts_with('-')) {
						return tour_tool_refusal::argument;
					} else if (script.empty()) {
						script = word;
					}
				}
				const auto lines = !script.empty() && script.back() == 'p' && std::ranges::all_of(script.substr(0U, script.size() - 1U), [](const char aCharacter) { return (aCharacter >= '0' && aCharacter <= '9') || aCharacter == ',' || aCharacter == '$'; });
				if (!quiet || !lines) {
					return tour_tool_refusal::argument;
				}
			}
			if (program == "git") {
				// The first word is the command: an option before it may point
				// Git elsewhere (`-C`, `--git-dir`) or run something (`-c`).
				if (aList.size() < 2U || aList[1].starts_with('-')) {
					return tour_tool_refusal::argument;
				}
				if (!contains(read_only_git_commands, aList[1])) {
					return tour_tool_refusal::program;
				}
				for (std::size_t index = 2U; index < aList.size(); ++index) {
					const std::string_view word = aList[index];
					if (word.starts_with("--output") || word.starts_with("--exec-path") || word == "--ext-diff" || word.starts_with("--textconv") || word.starts_with("-O") || word.starts_with("--open-files-in-pager")) {
						return tour_tool_refusal::argument;
					}
				}
			}
			return tour_tool_refusal::none;
		}
		void bound(std::string& aText)
		{
			if (aText.size() <= maximum_tour_transcript_bytes) {
				return;
			}
			auto size = maximum_tour_transcript_bytes;
			while (size > 0U && (static_cast<unsigned char>(aText[size]) & 0xC0U) == 0x80U) {
				--size;
			}
			aText.resize(size);
			aText += "…";
		}
		auto running_run(tour_agent_session& aSession, const tour_agent_run_id aRun) -> tour_agent_run*
		{
			const auto found = std::ranges::find(aSession.Runs, aRun, &tour_agent_run::Id);
			return found == aSession.Runs.end() || found->State != tour_agent_run_state::running ? nullptr : &*found;
		}
		auto nonblank(const std::string_view aText) -> bool
		{
			return std::ranges::any_of(aText, [](const char aCharacter) { return aCharacter != ' ' && aCharacter != '\n' && aCharacter != '\t' && aCharacter != '\r'; });
		}
	}

	auto tools_for(const tour_agent_request aRequest) noexcept -> tour_agent_tools
	{
		switch (aRequest) {
		case tour_agent_request::draft_tour:
		case tour_agent_request::outline:
		case tour_agent_request::ask:        return tour_agent_tools::read_only;
		case tour_agent_request::rewrite:    return tour_agent_tools::none;
		}
		return tour_agent_tools::none;
	}

	auto stable_name(const tour_context_route aRoute) noexcept -> std::string_view
	{
		switch (aRoute) {
		case tour_context_route::up_front:                           return "up_front";
		case tour_context_route::reads_repository_diff_too_large:    return "reads_repository_diff_too_large";
		case tour_context_route::reads_repository_no_tool_free_mode: return "reads_repository_no_tool_free_mode";
		}
		return "up_front";
	}

	auto tour_request_of(const writing_hook aHook, const writing_scope /*aScope*/) noexcept -> tour_agent_request
	{
		if (aHook == writing_hook::outline) {
			return tour_agent_request::outline;
		}
		return tour_agent_request::rewrite;
	}

	auto decide_read_only_tool(const std::string_view aTool, const std::string_view aCommand) -> tour_tool_refusal
	{
		if (!contains(read_only_claude_tools, aTool)) {
			return tour_tool_refusal::tool;
		}
		if (aTool != "Bash") {
			return tour_tool_refusal::none;
		}
		const auto pipeline = pipeline_of(aCommand);
		if (!pipeline) {
			return tour_tool_refusal::shell_syntax;
		}
		for (const auto& segment : *pipeline) {
			if (const auto refusal = segment_refusal(segment); refusal != tour_tool_refusal::none) {
				return refusal;
			}
		}
		return tour_tool_refusal::none;
	}

	auto transcript_kind_of(const std::string_view aTool, const std::string_view aCommand) noexcept -> tour_transcript_kind
	{
		if (aTool == "Read") {
			return tour_transcript_kind::read;
		}
		if (aTool == "Grep" || aTool == "Glob") {
			return tour_transcript_kind::searched;
		}
		const auto command = trimmed(aCommand);
		const auto program = command.substr(0U, command.find_first_of(" \t"));
		if (program == "git") {
			return tour_transcript_kind::ran;
		}
		// [[BPR-1912]]. A program outside the read-only list that Claude ran
		// keeps the kind of what it does: one that shows a file reads, one
		// that finds searches, and anything else ran.
		static constexpr std::array<std::string_view, 11> reading   = { "cat", "head", "tail", "nl", "sed", "awk", "less", "more", "od", "column", "jq" };
		static constexpr std::array<std::string_view, 6>  searching = { "rg", "grep", "find", "ls", "tree", "fd" };
		if (contains(reading, program)) {
			return tour_transcript_kind::read;
		}
		if (contains(searching, program)) {
			return tour_transcript_kind::searched;
		}
		return tour_transcript_kind::ran;
	}

	auto begin_tour_run(tour_agent_session& aSession, const tour_agent_request aRequest, const tour_agent_tools aTools, const std::string_view aAsked) -> std::optional<tour_agent_run_id>
	{
		if (running_tour_run(aSession)) {
			return std::nullopt;
		}
		if (aSession.Runs.size() >= maximum_tour_agent_runs) {
			aSession.Runs.erase(aSession.Runs.begin());
		}
		auto run   = tour_agent_run{ .Id = tour_agent_run_id{ ++aSession.LastRun }, .Request = aRequest, .Tools = aTools };
		auto asked = std::string{ aAsked };
		bound(asked);
		run.Entries.push_back({ tour_transcript_kind::asked, std::move(asked) });
		aSession.Runs.push_back(std::move(run));
		return aSession.Runs.back().Id;
	}

	auto record_tour_activity(tour_agent_session& aSession, const tour_agent_run_id aRun, const std::vector<tour_transcript_entry>& aEntries) -> bool
	{
		auto* const run = running_run(aSession, aRun);
		if (run == nullptr) {
			return false;
		}
		for (auto entry : aEntries) {
			if (entry.Note == tour_transcript_note::ran_outside_list) {
				++run->OutsideList;
			}
			if (run->Entries.size() >= maximum_tour_transcript_entries) {
				++run->Dropped;
				continue;
			}
			bound(entry.Text);
			run->Entries.push_back(std::move(entry));
		}
		return true;
	}

	auto finish_tour_run(tour_agent_session& aSession, const tour_agent_run_id aRun, const tour_agent_run_state aState, const std::string_view aLast) -> bool
	{
		auto* const run = running_run(aSession, aRun);
		if (run == nullptr || aState == tour_agent_run_state::running) {
			return false;
		}
		run->State = aState;
		if (!aLast.empty()) {
			auto last = std::string{ aLast };
			bound(last);
			// The last line is always kept, even past the bound.
			run->Entries.push_back({ aState == tour_agent_run_state::answered ? tour_transcript_kind::answered : tour_transcript_kind::ended, std::move(last) });
		}
		return true;
	}

	auto running_tour_run(const tour_agent_session& aSession) noexcept -> std::optional<tour_agent_run_id>
	{
		for (const auto& run : aSession.Runs) {
			if (run.State == tour_agent_run_state::running) {
				return run.Id;
			}
		}
		return std::nullopt;
	}

	auto find_tour_run(const tour_agent_session& aSession, const tour_agent_run_id aRun) noexcept -> const tour_agent_run*
	{
		const auto found = std::ranges::find(aSession.Runs, aRun, &tour_agent_run::Id);
		return found == aSession.Runs.end() ? nullptr : &*found;
	}

	auto anchor_tour_stop(const proposed_tour_stop& aStop, const std::vector<tour_anchor_file>& aFiles) -> tour_anchor_verdict
	{
		if (aStop.FirstLine == 0U || aStop.LastLine < aStop.FirstLine || aStop.LastLine - aStop.FirstLine >= maximum_proposed_stop_lines) {
			return tour_anchor_verdict::invalid_lines;
		}
		const auto file = std::ranges::find(aFiles, aStop.Path, &tour_anchor_file::Path);
		if (aStop.Path.empty() || file == aFiles.end()) {
			return tour_anchor_verdict::not_in_pull_request;
		}
		if (!file->OnHead) {
			return tour_anchor_verdict::not_on_head;
		}
		if (!file->HeadLines) {
			return tour_anchor_verdict::unmeasured;
		}
		return aStop.LastLine > *file->HeadLines ? tour_anchor_verdict::beyond_file : tour_anchor_verdict::anchored;
	}

	namespace {
		/// [[BPR-1900]] follow-up. Each part carries the head its run read.
		void stamp_head(tour_proposal& aProposal, const std::optional<git_commit_oid>& aReadHead, const review_tour& aDraft)
		{
			const auto head    = aReadHead.value_or(aDraft.ObservedHead.value_or(aDraft.Head));
			auto       ordinal = 0U;
			for (auto& item : aProposal.Items) {
				item.Ordinal = ++ordinal;
				if (!item.Head) {
					item.Head = head;
				}
			}
		}
	}

	auto propose_tour(const tour_agent_run_id aRun, const tour_draft_answer& aAnswer, const std::vector<tour_anchor_file>& aFiles, const review_tour& aDraft, const std::optional<git_commit_oid>& aReadHead) -> tour_proposal
	{
		auto proposal = tour_proposal{ .Run = aRun };
		auto stops    = std::vector<tour_proposal_item>{ };
		for (std::size_t index = 0U; index < aAnswer.Stops.size() && index < maximum_proposed_tour_stops; ++index) {
			const auto& stop    = aAnswer.Stops[index];
			const auto  verdict = anchor_tour_stop(stop, aFiles);
			if (verdict != tour_anchor_verdict::anchored) {
				proposal.LeftOut.push_back({ stop, verdict });
				continue;
			}
			const auto& file = *std::ranges::find(aFiles, stop.Path, &tour_anchor_file::Path);
			stops.push_back({ .Part = tour_proposal_part::stop, .Text = stop.Explanation, .Stop = stop, .Verdict = verdict, .Placement = place_tour_stop(stop, file), .Run = aRun });
		}
		// On the change first, then near it, then off it; the agent's order
		// within each.
		std::ranges::stable_sort(stops, { }, &tour_proposal_item::Placement);
		proposal.Items.insert(proposal.Items.end(), std::make_move_iterator(stops.begin()), std::make_move_iterator(stops.end()));
		stamp_head(proposal, aReadHead, aDraft);
		return proposal;
	}

	auto measure_tour_change_file(const std::optional<std::string_view>& aPatch) noexcept -> tour_change_size
	{
		auto size = tour_change_size{ .Files = 1U };
		if (!aPatch) {
			size.Hunks = 1U;
			return size;
		}
		auto rest = *aPatch;
		while (!rest.empty()) {
			const auto end  = rest.find('\n');
			const auto line = rest.substr(0U, end);
			if (line.starts_with("@@")) {
				++size.Hunks;
			} else if (line.starts_with('+') || line.starts_with('-')) {
				++size.ChangedLines;
			}
			rest = end == std::string_view::npos ? std::string_view{ } : rest.substr(end + 1U);
		}
		return size;
	}

	void add_tour_change(tour_change_size& aTotal, const tour_change_size& aFile) noexcept
	{
		aTotal.Files += aFile.Files;
		aTotal.Hunks += aFile.Hunks;
		aTotal.ChangedLines += aFile.ChangedLines;
	}

	auto tour_stop_budget_for(const tour_change_size& aChange) noexcept -> tour_stop_budget
	{
		const auto weight = aChange.Files + aChange.Hunks / 2U + aChange.ChangedLines / 50U;
		auto       target = std::size_t{ 1U };
		while (target < maximum_tour_stop_target && target * target < weight) {
			++target;
		}
		return { .Target = target, .Cap = std::min(target + std::max<std::size_t>(1U, target / 2U), maximum_tour_stop_cap) };
	}

	auto tour_stop_budget_guidance(const tour_stop_budget& aBudget) -> std::string
	{
		return "How many stops: this change is sized for about " + std::to_string(aBudget.Target) + (aBudget.Target == 1U ? " stop" : " stops") + ", and never more than "
			+ std::to_string(aBudget.Cap)
			+ ". Make one stop per idea a reviewer must understand, not one per file or hunk: merge related edits into one stop, even across files, and skip mechanical "
			  "or trivial changes (renames, formatting, imports, generated files, plain plumbing) a reviewer reads without help. Prefer fewer, richer stops to many thin "
			  "ones; fewer than "
			+ std::to_string(aBudget.Target) + " is right when the change is simple.\n";
	}

	auto tour_stop_budget_note(const std::size_t aProposedStops, const tour_change_size& aChange) -> std::string
	{
		const auto budget = tour_stop_budget_for(aChange);
		if (aProposedStops <= budget.Cap) {
			return { };
		}
		return std::to_string(aProposedStops) + " stops for " + std::to_string(aChange.Files) + (aChange.Files == 1U ? " file" : " files") + ": Draft Tour aims for about "
			+ std::to_string(budget.Target) + ". Discard the stops a reviewer can skip, or ask the tour chat to merge them.";
	}

	void note_tour_stop_budget(tour_proposal& aProposal, const tour_change_size& aChange)
	{
		const auto stops     = static_cast<std::size_t>(std::ranges::count(aProposal.Items, tour_proposal_part::stop, &tour_proposal_item::Part));
		aProposal.BudgetNote = tour_stop_budget_note(stops, aChange);
	}

	auto draft_tour_phase_name(const draft_tour_phase aPhase) noexcept -> std::string_view
	{
		switch (aPhase) {
		case draft_tour_phase::idle:             return "idle";
		case draft_tour_phase::drafting:         return "drafting";
		case draft_tour_phase::stopping:         return "stopping";
		case draft_tour_phase::proposed:         return "proposed";
		case draft_tour_phase::nothing_proposed: return "nothing_proposed";
		case draft_tour_phase::stopped:          return "stopped";
		case draft_tour_phase::failed:           return "failed";
		}
		return "idle";
	}

	auto draft_tour_running(const draft_tour_progress& aState) noexcept -> bool
	{
		return aState.Phase == draft_tour_phase::drafting || aState.Phase == draft_tour_phase::stopping;
	}

	auto draft_tour_stoppable(const draft_tour_progress& aState) noexcept -> bool { return aState.Phase == draft_tour_phase::drafting; }

	auto advance_draft_tour(const draft_tour_progress& aState, const draft_tour_event aEvent, const std::size_t aProposed, const std::string_view aFailure)
		-> std::optional<draft_tour_progress>
	{
		const auto running = draft_tour_running(aState);
		switch (aEvent) {
		case draft_tour_event::started:
			if (running) {
				return std::nullopt;
			}
			return draft_tour_progress{ .Phase = draft_tour_phase::drafting };
		case draft_tour_event::stop_asked:
			if (!draft_tour_stoppable(aState)) {
				return std::nullopt;
			}
			return draft_tour_progress{ .Phase = draft_tour_phase::stopping };
		case draft_tour_event::answered:
			if (!running) {
				return std::nullopt;
			}
			return draft_tour_progress{ .Phase = aProposed == 0U ? draft_tour_phase::nothing_proposed : draft_tour_phase::proposed, .Proposed = aProposed };
		case draft_tour_event::failed: {
			if (!running) {
				return std::nullopt;
			}
			if (aState.Phase == draft_tour_phase::stopping) {
				return draft_tour_progress{ .Phase = draft_tour_phase::stopped };
			}
			auto kept = aFailure.substr(0U, std::min(aFailure.size(), maximum_draft_tour_failure_bytes));
			// Cut at a character, never inside a UTF-8 sequence.
			if (kept.size() < aFailure.size()) {
				while (!kept.empty() && (static_cast<unsigned char>(aFailure[kept.size()]) & 0xC0U) == 0x80U) {
					kept.remove_suffix(1U);
				}
			}
			return draft_tour_progress{ .Phase = draft_tour_phase::failed, .Failure = std::string{ kept } };
		}
		case draft_tour_event::stopped:
			if (!running) {
				return std::nullopt;
			}
			return draft_tour_progress{ .Phase = draft_tour_phase::stopped };
		case draft_tour_event::put_away:
			if (running || aState.Phase == draft_tour_phase::idle) {
				return std::nullopt;
			}
			return draft_tour_progress{ };
		}
		return std::nullopt;
	}

	auto acceptable(const tour_proposal_item& aItem) noexcept -> bool
	{
		return aItem.Decision == tour_proposal_decision::pending && (aItem.Part != tour_proposal_part::stop || aItem.Verdict == tour_anchor_verdict::anchored);
	}

	auto decide_tour_proposal(tour_proposal& aProposal, const std::size_t aIndex, const tour_proposal_decision aDecision, const std::string_view aText) -> bool
	{
		if (aIndex >= aProposal.Items.size() || aDecision == tour_proposal_decision::pending) {
			return false;
		}
		auto& item = aProposal.Items[aIndex];
		if (item.Decision != tour_proposal_decision::pending) {
			return false;
		}
		if (aDecision == tour_proposal_decision::accepted) {
			if (!acceptable(item)) {
				return false;
			}
			// [[BPR-1930]]. A removal, a split or a reorder has no text of its
			// own to take.
			if (takes_text(item.Part)) {
				const auto limit = maximum_tour_field_bytes;
				if (!nonblank(aText) || aText.size() > limit || !valid_writing_utf8(aText)) {
					return false;
				}
				item.Text = std::string{ aText };
			}
			if (item.Part == tour_proposal_part::stop) {
				item.Stop.Explanation = item.Text;
			}
		}
		item.Decision = aDecision;
		return true;
	}

	auto parse_patch_head_hunks(const std::string_view aPatch) -> std::optional<std::vector<tour_line_span>>
	{
		auto       hunks  = std::vector<tour_line_span>{ };
		const auto number = [](std::string_view& aText) -> std::optional<std::uint32_t> {
			auto value  = std::uint64_t{ 0U };
			auto digits = std::size_t{ 0U };
			while (!aText.empty() && aText.front() >= '0' && aText.front() <= '9' && digits < 10U) {
				value = value * 10U + static_cast<std::uint64_t>(aText.front() - '0');
				aText.remove_prefix(1U);
				++digits;
			}
			if (digits == 0U || value > 0xFFFF'FFFFU) {
				return std::nullopt;
			}
			return static_cast<std::uint32_t>(value);
		};
		auto rest = aPatch;
		while (!rest.empty()) {
			const auto end  = rest.find('\n');
			auto       line = rest.substr(0U, end);
			rest            = end == std::string_view::npos ? std::string_view{ } : rest.substr(end + 1U);
			if (!line.starts_with("@@ -")) {
				continue;
			}
			const auto plus = line.find(" +");
			if (plus == std::string_view::npos) {
				return std::nullopt;
			}
			line.remove_prefix(plus + 2U);
			const auto first = number(line);
			auto       count = std::optional<std::uint32_t>{ 1U };
			if (!line.empty() && line.front() == ',') {
				line.remove_prefix(1U);
				count = number(line);
			}
			if (!first || !count || !line.starts_with(" @@")) {
				return std::nullopt;
			}
			if (*count == 0U) {
				continue;
			}
			if (hunks.size() >= maximum_patch_hunks || *first == 0U || *count - 1U > 0xFFFF'FFFFU - *first) {
				return std::nullopt;
			}
			hunks.push_back({ *first, *first + *count - 1U });
		}
		return hunks;
	}

	auto place_tour_stop(const proposed_tour_stop& aStop, const tour_anchor_file& aFile) -> tour_stop_placement
	{
		if (!aFile.Hunks) {
			return tour_stop_placement::on_change;
		}
		const auto inside = std::ranges::any_of(*aFile.Hunks, [&aStop](const tour_line_span& aHunk) { return aStop.FirstLine >= aHunk.First && aStop.LastLine <= aHunk.Last; });
		if (inside) {
			return tour_stop_placement::on_change;
		}
		return aStop.FirstLine == aStop.LastLine ? tour_stop_placement::near_change : tour_stop_placement::off_change;
	}

	auto nearest_tour_hunk(const tour_line_span aSource, const tour_anchor_file& aFile) -> std::optional<tour_line_span>
	{
		if (aSource.First == 0U || aSource.Last < aSource.First || !aFile.OnHead || !aFile.Hunks || aFile.Hunks->empty()
			|| aFile.Hunks->size() > maximum_patch_hunks || std::ranges::any_of(*aFile.Hunks, [&](const auto& aHunk) { return aHunk.First == 0U || aHunk.Last < aHunk.First || (aFile.HeadLines && aHunk.Last > *aFile.HeadLines); })) {
			return std::nullopt;
		}
		const auto distance = [aSource](const tour_line_span& aHunk) -> std::uint64_t {
			if (aSource.Last < aHunk.First) {
				return aHunk.First - aSource.Last;
			}
			return aSource.First > aHunk.Last ? aSource.First - aHunk.Last : 0U;
		};
		const auto& hunk   = *std::ranges::min_element(*aFile.Hunks, { }, distance);
		const auto  length = std::min(aSource.Last - aSource.First, hunk.Last - hunk.First);
		const auto  first  = std::clamp(aSource.First, hunk.First, hunk.Last - length);
		return tour_line_span{ first, first + length };
	}

	auto relocate_tour_stop(tour_proposal& aProposal, const std::size_t aIndex, const std::vector<tour_anchor_file>& aFiles) -> bool
	{
		if (aIndex >= aProposal.Items.size()) {
			return false;
		}
		auto& item = aProposal.Items[aIndex];
		if (item.Part != tour_proposal_part::stop || item.Decision != tour_proposal_decision::pending) {
			return false;
		}
		const auto file = std::ranges::find(aFiles, item.Stop.Path, &tour_anchor_file::Path);
		if (file == aFiles.end()) {
			return false;
		}
		const auto range = nearest_tour_hunk({ item.Stop.FirstLine, item.Stop.LastLine }, *file);
		if (!range) {
			return false;
		}
		item.Stop.FirstLine = range->First;
		item.Stop.LastLine  = range->Last;
		item.Placement      = tour_stop_placement::on_change;
		return true;
	}

	auto left_out_entries(const tour_proposal& aProposal) -> std::vector<tour_transcript_entry>
	{
		auto entries = std::vector<tour_transcript_entry>{ };
		for (const auto& [stop, verdict] : aProposal.LeftOut) {
			const auto why   = verdict == tour_anchor_verdict::not_in_pull_request ? "not a file of this pull request"
				: verdict == tour_anchor_verdict::not_on_head                      ? "a file this pull request deletes"
				: verdict == tour_anchor_verdict::beyond_file                      ? "past the end of the file"
				: verdict == tour_anchor_verdict::unmeasured                       ? "the file's lines could not be counted"
																				   : "not lines a stop can point at";
			const auto lines = stop.FirstLine == stop.LastLine ? "line " + std::to_string(stop.FirstLine) : "lines " + std::to_string(stop.FirstLine) + " to " + std::to_string(stop.LastLine);
			entries.push_back({ tour_transcript_kind::left_out, "\"" + stop.Title + "\", " + stop.Path + ", " + lines + ": " + why });
		}
		return entries;
	}

	auto note_finished_tour_run(tour_agent_session& aSession, const tour_agent_run_id aRun, const std::vector<tour_transcript_entry>& aEntries) -> bool
	{
		const auto found = std::ranges::find(aSession.Runs, aRun, &tour_agent_run::Id);
		if (found == aSession.Runs.end() || found->State == tour_agent_run_state::running) {
			return false;
		}
		for (auto entry : aEntries) {
			if (found->Entries.size() >= maximum_tour_transcript_entries + 8U) {
				++found->Dropped;
				continue;
			}
			bound(entry.Text);
			found->Entries.push_back(std::move(entry));
		}
		return true;
	}

	auto tour_stop_of(const proposed_tour_stop& aStop, const git_commit_oid& aHead) -> tour_stop
	{
		return tour_stop{
			.Title       = aStop.Title,
			.Body        = aStop.Explanation,
			.Mapping     = tour_mapping::unavailable,
			.Destination = tour_code_destination{ .Commit = aHead, .Path = aStop.Path, .Side = diff_side::right, .FirstLine = aStop.FirstLine - 1U, .LastLine = aStop.LastLine - 1U },
			// [[BPR-1900]] follow-up, owner 2026-11-07: "Why did my tour draft
			// have this warning at every stop". Affirmed at the head its run
			// read; a head that moves on since asks for it again.
			.ReaffirmedHead = aHead,
		};
	}
	auto proposal_head(const tour_proposal_item& aItem, const review_tour& aDraft) -> git_commit_oid
	{
		return aItem.Head.value_or(aDraft.ObservedHead.value_or(aDraft.Head));
	}

	namespace {
		/// Cut to `aLimit` bytes at a character boundary.
		void cut(std::string& aText, const std::size_t aLimit)
		{
			if (aText.size() <= aLimit) {
				return;
			}
			auto size = aLimit;
			while (size > 0U && (static_cast<unsigned char>(aText[size]) & 0xC0U) == 0x80U) {
				--size;
			}
			aText.resize(size);
		}
		auto turn_bytes(const tour_conversation_turn& aTurn) -> std::size_t
		{
			// [[BPR-1937]]. A refused part is replayed as about a line of words.
			return aTurn.Asked.size() + aTurn.Reply.size() + (aTurn.Passage ? aTurn.Passage->Text.size() + aTurn.Passage->StopTitle.size() : 0U) + aTurn.Refused.size() * 160U;
		}
	}

	auto replay(const tour_agent_session& aSession, const std::optional<tour_thread>& aThread) -> tour_conversation;

	auto begin_tour_ask(tour_agent_session& aSession, const tour_thread& aThread, const std::optional<tour_passage>& aPassage, const std::string_view aQuestion, const bool aUpdate) -> std::optional<tour_agent_run_id>
	{
		if (!nonblank(aQuestion) || aQuestion.size() > maximum_tour_question_bytes || !valid_writing_utf8(aQuestion)) {
			return std::nullopt;
		}
		if (aPassage
			&& (!nonblank(aPassage->Text) || aPassage->Text.size() > maximum_tour_passage_bytes || !valid_writing_utf8(aPassage->Text) || aPassage->StopTitle.size() > maximum_tour_passage_bytes || !valid_writing_utf8(aPassage->StopTitle)
				|| aPassage->Path.size() > maximum_tour_path_bytes || !valid_writing_utf8(aPassage->Path) || aPassage->LastLine < aPassage->FirstLine)) {
			return std::nullopt;
		}
		const auto run = begin_tour_run(aSession, tour_agent_request::ask, tools_for(tour_agent_request::ask), aQuestion);
		if (run) {
			auto& started    = aSession.Runs.back();
			started.Passage  = aPassage;
			started.Question = std::string{ aQuestion };
			started.Thread   = aThread;
			started.Update   = aUpdate;
		}
		return run;
	}

	auto answer_tour_ask(tour_agent_session& aSession, const tour_agent_run_id aRun, const std::string_view aReply, const tour_proposal_tally& aProposed) -> bool
	{
		auto* const run = running_run(aSession, aRun);
		if (run == nullptr || run->Request != tour_agent_request::ask) {
			return false;
		}
		run->Reply = std::string{ aReply };
		cut(run->Reply, maximum_tour_reply_bytes);
		run->Proposed = aProposed;
		return finish_tour_run(aSession, aRun, tour_agent_run_state::answered, run->Reply);
	}

	auto tour_conversation_of(const tour_agent_session& aSession) -> tour_conversation
	{
		return replay(aSession, std::nullopt);
	}

	auto tour_conversation_of(const tour_agent_session& aSession, const tour_thread& aThread) -> tour_conversation { return replay(aSession, aThread); }

	auto time_tour_run(tour_agent_session& aSession, const tour_agent_run_id aRun, const std::uint32_t aSeconds) -> bool
	{
		const auto found = std::ranges::find(aSession.Runs, aRun, &tour_agent_run::Id);
		if (found == aSession.Runs.end() || found->State == tour_agent_run_state::running) {
			return false;
		}
		found->Seconds = aSeconds;
		return true;
	}

	auto cost_tour_run(tour_agent_session& aSession, const tour_agent_run_id aRun, const std::optional<agent_cost> aCost, const std::optional<agent_cost> aSessionCost) -> bool
	{
		const auto found = std::ranges::find(aSession.Runs, aRun, &tour_agent_run::Id);
		if (found == aSession.Runs.end() || found->State == tour_agent_run_state::running) {
			return false;
		}
		found->Cost        = aCost;
		found->SessionCost = aSessionCost;
		return true;
	}

	auto note_tour_steered(tour_agent_session& aSession, const tour_agent_run_id aRun, agent_steered_message aMessage) -> bool
	{
		const auto found = std::ranges::find(aSession.Runs, aRun, &tour_agent_run::Id);
		if (found == aSession.Runs.end() || found->State != tour_agent_run_state::running || aMessage.Text.empty() || found->Steered.size() >= maximum_steers_per_run) {
			return false;
		}
		found->Steered.push_back(std::move(aMessage));
		return true;
	}

	auto settle_tour_steered(tour_agent_session& aSession, const tour_agent_run_id aRun, const std::vector<agent_steer_disposition>& aEndings) -> bool
	{
		const auto found = std::ranges::find(aSession.Runs, aRun, &tour_agent_run::Id);
		if (found == aSession.Runs.end()) {
			return false;
		}
		settle_steered_messages(found->Steered, aEndings);
		return true;
	}

	auto tour_thread_cost(const tour_agent_session& aSession, const tour_thread& aThread) -> std::optional<agent_cost>
	{
		auto sum = std::optional<agent_cost>{ };
		for (auto it = aSession.Runs.rbegin(); it != aSession.Runs.rend(); ++it) {
			if (!(it->Thread == aThread)) {
				continue;
			}
			if (it->SessionCost) {
				return *it->SessionCost + sum.value_or(0U);
			}
			if (it->Cost) {
				sum = sum.value_or(0U) + *it->Cost;
			}
		}
		return sum;
	}

	auto remove_tour_run(tour_agent_session& aSession, const tour_agent_run_id aRun) -> bool
	{
		const auto found = std::ranges::find(aSession.Runs, aRun, &tour_agent_run::Id);
		if (found == aSession.Runs.end() || found->Request != tour_agent_request::ask || found->State == tour_agent_run_state::running || found->State == tour_agent_run_state::answered) {
			return false;
		}
		aSession.Runs.erase(found);
		return true;
	}

	auto confine_to_passage(tour_ask_answer aAnswer, const review_tour& aSubmitted, const tour_thread& aThread, const tour_passage& aPassage) -> tour_ask_answer
	{
		auto        result = tour_ask_answer{ .Reply = std::move(aAnswer.Reply) };
		const auto* field  = static_cast<const std::string*>(nullptr);
		auto        number = std::size_t{ 0U };
		auto        given  = std::optional<std::string>{ };
		switch (aThread.Kind) {
		case tour_thread_kind::stop: {
			const auto found = std::ranges::find(aSubmitted.Stops, aThread.Stop, &tour_stop::Id);
			if (found == aSubmitted.Stops.end()) {
				return result;
			}
			field  = &found->Body;
			number = static_cast<std::size_t>(found - aSubmitted.Stops.begin()) + 1U;
			if (const auto text = std::ranges::find(aAnswer.StopTexts, number, &proposed_stop_text::Stop); text != aAnswer.StopTexts.end()) {
				given = std::move(text->Explanation);
			}
			break;
		}
		case tour_thread_kind::tour: return result;
		}
		const auto& passage = aPassage.Text;
		const auto  at      = passage.empty() ? std::string::npos : field->find(passage);
		if (!given || at == std::string::npos || field->find(passage, at + 1U) != std::string::npos) {
			return result;
		}
		const auto before = std::string_view{ *field }.substr(0U, at);
		const auto after  = std::string_view{ *field }.substr(at + passage.size());
		auto       middle = std::string_view{ *given };
		if (!(before.empty() && after.empty()) && middle.size() >= before.size() + after.size() && middle.starts_with(before) && middle.ends_with(after)) {
			middle = middle.substr(before.size(), middle.size() - before.size() - after.size());
		}
		if (middle.find_first_not_of(" \t\r\n") == std::string_view::npos) {
			return result;
		}
		auto whole = std::string{ before } + std::string{ middle } + std::string{ after };
		switch (aThread.Kind) {
		case tour_thread_kind::stop: result.StopTexts.push_back({ number, std::move(whole) }); break;
		case tour_thread_kind::tour: break;
		}
		return result;
	}

	auto keep_thread_part(tour_proposal aProposal, const tour_thread& aThread) -> tour_proposal
	{
		if (aThread.Kind == tour_thread_kind::tour) {
			return aProposal;
		}
		std::erase_if(aProposal.Items, [&aThread](const tour_proposal_item& aItem) {
			switch (aThread.Kind) {
			case tour_thread_kind::stop: return aItem.Part != tour_proposal_part::stop_text || aItem.StopId != aThread.Stop;
			case tour_thread_kind::tour: return false;
			}
			return true;
		});
		aProposal.LeftOut.clear();
		return aProposal;
	}

	auto replay(const tour_agent_session& aSession, const std::optional<tour_thread>& aThread) -> tour_conversation
	{
		auto turns = std::vector<tour_conversation_turn>{ };
		for (const auto& run : aSession.Runs) {
			if (run.State != tour_agent_run_state::answered || run.Fresh) {
				continue;
			}
			// [[BPR-1914]] v003. A side chat replays its own turns; the
			// tour's chat also has the whole-tour drafts.
			if (aThread && (run.Request == tour_agent_request::ask ? !(run.Thread == *aThread) : aThread->Kind != tour_thread_kind::tour)) {
				continue;
			}
			if (run.Request == tour_agent_request::ask) {
				turns.push_back({ run.Question, run.Passage, run.Reply, run.Thread, run.Proposed.Refused });
			} else if (run.Request == tour_agent_request::draft_tour) {
				const auto answered = std::ranges::find(run.Entries, tour_transcript_kind::answered, &tour_transcript_entry::Kind);
				turns.push_back({ "Draft the tour", std::nullopt, answered == run.Entries.end() ? std::string{ } : answered->Text, tour_thread{ }, { } });
			}
		}
		auto conversation = tour_conversation{ };
		auto bytes        = std::size_t{ 0U };
		auto first        = turns.size();
		while (first > 0U && turns.size() - first < maximum_replayed_tour_turns && bytes + turn_bytes(turns[first - 1U]) <= maximum_replayed_tour_bytes) {
			bytes += turn_bytes(turns[first - 1U]);
			--first;
		}
		conversation.Dropped = first;
		conversation.Turns.assign(std::make_move_iterator(turns.begin() + static_cast<std::ptrdiff_t>(first)), std::make_move_iterator(turns.end()));
		return conversation;
	}

	namespace {
		/// [[BPR-1930]]. Where a stop of the tour points: its confirmed lines,
		/// or the lines it was given to confirm. One-based.
		struct stop_place
		{
			std::string    Path;
			std::uint32_t  First     = 0U;
			std::uint32_t  Last      = 0U;
			bool           Confirmed = false;
			git_commit_oid Commit;
		};
		auto place_of(const tour_stop& aStop) -> std::optional<stop_place>
		{
			if (const auto& source = aStop.Mapped ? aStop.Mapped : aStop.Original; source) {
				return stop_place{ source->Path, source->First.Line + 1U, source->Last.Line + 1U, true, source->Commit };
			}
			if (aStop.Destination) {
				return stop_place{ aStop.Destination->Path, aStop.Destination->FirstLine + 1U, aStop.Destination->LastLine + 1U, false, aStop.Destination->Commit };
			}
			return std::nullopt;
		}
		/// A merge keeps every line of its stops: all confirmed (the others'
		/// lines are kept as related lines), or all to confirm in one file and
		/// commit within the bound (the merged stop spans them). Nothing when
		/// it can; otherwise why not ([[BPR-1937]]).
		auto merge_refusal(const std::vector<const tour_stop*>& aStops) -> std::optional<tour_revision_refusal>
		{
			auto places = std::vector<stop_place>{ };
			for (const auto* stop : aStops) {
				const auto place = place_of(*stop);
				if (!place) {
					return tour_revision_refusal::no_lines;
				}
				places.push_back(*place);
			}
			if (std::ranges::all_of(places, &stop_place::Confirmed) && std::ranges::all_of(aStops, [](const tour_stop* aStop) { return aStop->Original.has_value(); })) {
				return std::nullopt;
			}
			if (std::ranges::any_of(places, &stop_place::Confirmed)) {
				return tour_revision_refusal::confirmed_and_not;
			}
			const auto& first = places.front();
			auto        low = first.First, high = first.Last;
			for (const auto& place : places) {
				if (place.Path != first.Path || place.Commit != first.Commit) {
					return tour_revision_refusal::different_files;
				}
				low  = std::min(low, place.First);
				high = std::max(high, place.Last);
			}
			return high - low + 1U <= maximum_proposed_stop_lines ? std::nullopt : std::optional{ tour_revision_refusal::too_far_apart };
		}
		auto mergeable(const std::vector<const tour_stop*>& aStops) -> bool { return !merge_refusal(aStops); }
		auto command_for(const review_tour& aTour, const tour_command_kind aKind) -> tour_command
		{
			return tour_command{ .Draft = aTour.Id, .Owner = aTour.Owner, .ExpectedRevision = aTour.Revision, .Kind = aKind };
		}
		auto applied(review_tour& aTour, const tour_command& aCommand) -> bool
		{
			auto outcome = apply(aTour, aCommand);
			if (outcome.Refusal != tour_refusal::none) {
				return false;
			}
			aTour = std::move(outcome.Accepted);
			return true;
		}
		/// [[BPR-1930]]. The core decides the revision: each part checked
		/// against the tour as it is, none naming a stop another part names.
		void propose_revision(tour_proposal& aProposal, const tour_revision& aRevision, const std::vector<tour_anchor_file>& aFiles, const review_tour& aDraft)
		{
			const auto run     = aProposal.Run;
			const auto count   = aDraft.Stops.size();
			auto       claimed = std::vector<std::size_t>{ };
			const auto valid   = [count](const std::size_t aStop) { return aStop >= 1U && aStop <= count; };
			const auto free    = [&claimed](const std::size_t aStop) { return std::ranges::find(claimed, aStop) == claimed.end(); };
			const auto refuse  = [&aProposal](const tour_revision_kind aKind, std::vector<std::size_t> aStops, const tour_revision_refusal aReason) {
				aProposal.Refused.push_back({ .Kind = aKind, .Stops = std::move(aStops), .Reason = aReason });
			};
			// [[BPR-1937]]. Any part of the tour's shape, proposed or refused,
			// makes this the newest plan.
			aProposal.RevisesStructure = !aRevision.Remove.empty() || !aRevision.Merges.empty() || !aRevision.Splits.empty() || !aRevision.Order.empty();
			// Merges first: "merge 2 and 3" is the part most often asked for.
			for (const auto& merge : aRevision.Merges) {
				auto stops = merge.Stops;
				std::ranges::sort(stops);
				const auto unique = std::ranges::adjacent_find(stops) == stops.end();
				if (stops.size() < 2U || !unique) {
					refuse(tour_revision_kind::merge, stops, stops.size() < 2U ? tour_revision_refusal::too_few_stops : tour_revision_refusal::named_twice);
					continue;
				}
				if (!std::ranges::all_of(stops, valid)) {
					refuse(tour_revision_kind::merge, stops, tour_revision_refusal::not_in_tour);
					continue;
				}
				if (!std::ranges::all_of(stops, free)) {
					refuse(tour_revision_kind::merge, stops, tour_revision_refusal::named_twice);
					continue;
				}
				if (!nonblank(merge.Explanation)) {
					refuse(tour_revision_kind::merge, stops, tour_revision_refusal::no_text);
					continue;
				}
				auto sources = std::vector<const tour_stop*>{ };
				for (const auto stop : stops) {
					sources.push_back(&aDraft.Stops[stop - 1U]);
				}
				if (const auto why = merge_refusal(sources)) {
					refuse(tour_revision_kind::merge, stops, *why);
					continue;
				}
				auto item       = tour_proposal_item{ .Part = tour_proposal_part::merge_stops, .Text = merge.Explanation, .ReplacesAuthorText = std::ranges::any_of(sources, [](const tour_stop* aStop) { return nonblank(aStop->Body); }), .Run = run };
				item.Stop.Title = nonblank(merge.Title) ? merge.Title : sources.front()->Title;
				for (const auto* source : sources) {
					item.Stops.push_back(source->Id);
				}
				claimed.insert(claimed.end(), stops.begin(), stops.end());
				aProposal.Items.push_back(std::move(item));
			}
			for (const auto& split : aRevision.Splits) {
				const auto named = std::vector<std::size_t>{ split.Stop };
				if (!valid(split.Stop)) {
					refuse(tour_revision_kind::split, named, tour_revision_refusal::not_in_tour);
					continue;
				}
				if (!free(split.Stop)) {
					refuse(tour_revision_kind::split, named, tour_revision_refusal::named_twice);
					continue;
				}
				if (split.Into.size() < 2U || split.Into.size() > maximum_split_pieces) {
					refuse(tour_revision_kind::split, named, tour_revision_refusal::piece_count);
					continue;
				}
				if (!std::ranges::all_of(split.Into, [](const proposed_tour_stop& aPiece) { return nonblank(aPiece.Title) && nonblank(aPiece.Explanation); })) {
					refuse(tour_revision_kind::split, named, tour_revision_refusal::no_text);
					continue;
				}
				const auto& stop  = aDraft.Stops[split.Stop - 1U];
				const auto  place = place_of(stop);
				// Each piece a stop of the pull request, inside the stop's lines.
				const auto inside = place && std::ranges::all_of(split.Into, [&](const proposed_tour_stop& aPiece) {
										return aPiece.Path == place->Path && aPiece.FirstLine >= place->First && aPiece.LastLine <= place->Last && anchor_tour_stop(aPiece, aFiles) == tour_anchor_verdict::anchored;
									});
				if (!inside) {
					refuse(tour_revision_kind::split, named, place ? tour_revision_refusal::outside_stop : tour_revision_refusal::no_lines);
					continue;
				}
				auto item       = tour_proposal_item{ .Part = tour_proposal_part::split_stop, .ReplacesAuthorText = nonblank(stop.Body), .StopId = stop.Id, .Run = run, .Pieces = split.Into };
				item.Stop.Title = stop.Title;
				claimed.push_back(split.Stop);
				aProposal.Items.push_back(std::move(item));
			}
			auto removed = aRevision.Remove;
			std::ranges::sort(removed);
			for (std::size_t index = 0U; index < removed.size(); ++index) {
				const auto stop = removed[index];
				if (index > 0U && removed[index - 1U] == stop) {
					refuse(tour_revision_kind::remove, { stop }, tour_revision_refusal::named_twice);
					continue;
				}
				if (!valid(stop)) {
					refuse(tour_revision_kind::remove, { stop }, tour_revision_refusal::not_in_tour);
					continue;
				}
				if (!free(stop)) {
					refuse(tour_revision_kind::remove, { stop }, tour_revision_refusal::named_twice);
					continue;
				}
				const auto& gone = aDraft.Stops[stop - 1U];
				auto        item = tour_proposal_item{ .Part = tour_proposal_part::remove_stop, .ReplacesAuthorText = nonblank(gone.Body), .StopId = gone.Id, .Run = run };
				item.Stop.Title  = gone.Title;
				claimed.push_back(stop);
				aProposal.Items.push_back(std::move(item));
			}
			if (!aRevision.Order.empty()) {
				auto sorted = aRevision.Order;
				std::ranges::sort(sorted);
				auto every = sorted.size() == count;
				for (std::size_t index = 0U; every && index < sorted.size(); ++index) {
					every = sorted[index] == index + 1U;
				}
				const auto same = std::ranges::equal(aRevision.Order, sorted);
				if (!every) {
					refuse(tour_revision_kind::order, aRevision.Order, tour_revision_refusal::not_every_stop);
				} else if (!same) {
					auto item = tour_proposal_item{ .Part = tour_proposal_part::reorder, .Run = run };
					for (const auto stop : aRevision.Order) {
						item.Stops.push_back(aDraft.Stops[stop - 1U].Id);
					}
					aProposal.Items.push_back(std::move(item));
				}
			}
			if (nonblank(aRevision.Focus)) {
				if (aRevision.Focus.size() > maximum_tour_focus_bytes || !valid_writing_utf8(aRevision.Focus)) {
					refuse(tour_revision_kind::focus, { }, tour_revision_refusal::focus_invalid);
				} else {
					aProposal.Focus = std::string{ trimmed(aRevision.Focus) };
				}
			}
			aProposal.RevisesWaitingStops = aRevision.ReplaceWaitingStops;
		}
	}

	auto propose_tour_changes(const tour_agent_run_id aRun, const tour_ask_answer& aAnswer, const std::vector<tour_anchor_file>& aFiles, const review_tour& aDraft, const std::optional<git_commit_oid>& aReadHead) -> tour_proposal
	{
		auto proposal = propose_tour(aRun, aAnswer.Changes, aFiles, aDraft, aReadHead);
		auto seen     = std::vector<std::size_t>{ };
		for (const auto& rewrite : aAnswer.StopTexts) {
			if (rewrite.Stop == 0U || rewrite.Stop > aDraft.Stops.size() || !nonblank(rewrite.Explanation) || std::ranges::find(seen, rewrite.Stop) != seen.end()) {
				continue;
			}
			seen.push_back(rewrite.Stop);
			const auto& stop = aDraft.Stops[rewrite.Stop - 1U];
			auto        item = tour_proposal_item{ .Part = tour_proposal_part::stop_text, .Text = rewrite.Explanation, .ReplacesAuthorText = nonblank(stop.Body), .StopId = stop.Id, .Run = aRun };
			item.Stop.Title  = stop.Title;
			proposal.Items.push_back(std::move(item));
		}
		if (aAnswer.Revision) {
			propose_revision(proposal, *aAnswer.Revision, aFiles, aDraft);
		}
		stamp_head(proposal, aReadHead, aDraft);
		return proposal;
	}

	auto tour_revision_refusal_name(const tour_revision_refusal aValue) noexcept -> std::string_view
	{
		switch (aValue) {
		case tour_revision_refusal::not_in_tour:       return "not_in_tour";
		case tour_revision_refusal::named_twice:       return "named_twice";
		case tour_revision_refusal::too_few_stops:     return "too_few_stops";
		case tour_revision_refusal::no_text:           return "no_text";
		case tour_revision_refusal::no_lines:          return "no_lines";
		case tour_revision_refusal::different_files:   return "different_files";
		case tour_revision_refusal::confirmed_and_not: return "confirmed_and_not";
		case tour_revision_refusal::too_far_apart:     return "too_far_apart";
		case tour_revision_refusal::outside_stop:      return "outside_stop";
		case tour_revision_refusal::piece_count:       return "piece_count";
		case tour_revision_refusal::not_every_stop:    return "not_every_stop";
		case tour_revision_refusal::focus_invalid:     return "focus_invalid";
		}
		return "unknown";
	}
	auto tour_proposal_part_name(const tour_proposal_part aValue) noexcept -> std::string_view
	{
		switch (aValue) {
		case tour_proposal_part::stop:        return "stop";
		case tour_proposal_part::stop_text:   return "stop_text";
		case tour_proposal_part::remove_stop: return "remove_stop";
		case tour_proposal_part::merge_stops: return "merge_stops";
		case tour_proposal_part::split_stop:  return "split_stop";
		case tour_proposal_part::reorder:     return "reorder";
		}
		return "unknown";
	}
	auto propose_tour_changes(const tour_agent_run_id aRun, const tour_ask_answer& aAnswer, const std::vector<tour_anchor_file>& aFiles, const review_tour& aSubmitted, const review_tour& aCurrent, const std::optional<git_commit_oid>& aReadHead) -> tour_proposal
	{
		auto       proposal = propose_tour_changes(aRun, aAnswer, aFiles, aSubmitted, aReadHead);
		const auto changed  = [&aSubmitted, &aCurrent](const tour_stop_id aId) {
			const auto before = std::ranges::find(aSubmitted.Stops, aId, &tour_stop::Id);
			const auto now    = std::ranges::find(aCurrent.Stops, aId, &tour_stop::Id);
			return before == aSubmitted.Stops.end() || now == aCurrent.Stops.end() || *before != *now;
		};
		for (auto& item : proposal.Items) {
			const bool different = aSubmitted.Id != aCurrent.Id || aSubmitted.Owner != aCurrent.Owner
				|| (item.StopId.value() && changed(item.StopId)) || std::ranges::any_of(item.Stops, changed);
			if (different) {
				item.Decision = tour_proposal_decision::discarded;
				item.Refusal  = "submitted_target_changed";
			}
		}
		return proposal;
	}
	void remember_tour_proposal(tour_agent_session& aSession, const std::optional<tour_proposal>& aBefore, const std::optional<tour_proposal>& aAfter)
	{
		const auto append = [&aSession](const tour_proposal_item& aItem, const std::string_view aOutcome, const std::string_view aReason) {
			auto record    = tour_proposal_record{ };
			record.Run     = aItem.Run;
			record.Stop    = aItem.StopId;
			record.Part    = tour_proposal_part_name(aItem.Part);
			record.Outcome = aOutcome;
			record.Reason  = aReason;
			if (const auto* run = find_tour_run(aSession, aItem.Run)) {
				record.Conversation = run->Conversation;
				record.Scope        = run->ConversationScope;
			}
			if (aSession.ProposalRecords.size() == 128U) {
				aSession.ProposalRecords.erase(aSession.ProposalRecords.begin());
				++aSession.DroppedProposalRecords;
			}
			aSession.ProposalRecords.push_back(std::move(record));
		};
		const auto same = [](const tour_proposal_item& aLeft, const tour_proposal_item& aRight) { return aLeft.Run == aRight.Run && ((aLeft.Ordinal && aRight.Ordinal) ? aLeft.Ordinal == aRight.Ordinal : (aLeft.Part == aRight.Part && aLeft.StopId == aRight.StopId && aLeft.Stop == aRight.Stop && aLeft.Stops == aRight.Stops && aLeft.Pieces == aRight.Pieces)); };
		if (aBefore) {
			for (const auto& item : aBefore->Items) {
				if (item.Decision != tour_proposal_decision::pending) {
					continue;
				}
				const auto* next  = aAfter ? &aAfter->Items : nullptr;
				const auto  found = next ? std::ranges::find_if(*next, [&](const auto& aItem) { return same(item, aItem); }) : std::vector<tour_proposal_item>::const_iterator{ };
				if (!next || found == next->end()) {
					append(item, "superseded", "replaced_or_removed_from_pending_proposal");
				} else if (found->Decision != tour_proposal_decision::pending) {
					append(*found, found->Decision == tour_proposal_decision::accepted ? "accepted" : "discarded", "author_decision");
				}
			}
		}
		if (aAfter) {
			for (const auto& item : aAfter->Items) {
				if (aBefore && std::ranges::any_of(aBefore->Items, [&](const auto& aItem) { return same(item, aItem); })) {
					continue;
				}
				append(item, item.Decision == tour_proposal_decision::pending ? "pending" : "refused", item.Decision == tour_proposal_decision::pending ? "awaiting_author" : "submitted_target_changed");
			}
		}
	}
	auto tally_of(const tour_proposal& aProposal) -> tour_proposal_tally
	{
		auto tally = tour_proposal_tally{ };
		for (const auto& item : aProposal.Items) {
			if (!item.Refusal.empty()) {
				continue;
			}
			switch (item.Part) {
			case tour_proposal_part::stop:        ++tally.Stops; break;
			case tour_proposal_part::stop_text:   ++tally.StopTexts; break;
			case tour_proposal_part::remove_stop: ++tally.Removals; break;
			case tour_proposal_part::merge_stops: ++tally.Merges; break;
			case tour_proposal_part::split_stop:  ++tally.Splits; break;
			case tour_proposal_part::reorder:     tally.Reorder = true; break;
			}
		}
		tally.Focus   = !aProposal.Focus.empty();
		tally.Refused = aProposal.Refused;
		return tally;
	}

	auto merge_tour_proposal(const std::optional<tour_proposal>& aCurrent, tour_proposal aIncoming) -> std::optional<tour_proposal>
	{
		if (aIncoming.Items.empty() && !((aIncoming.RevisesWaitingStops || aIncoming.RevisesStructure) && aCurrent)) {
			return aCurrent;
		}
		if (aCurrent) {
			// [[BPR-1930]]. A stop named by a new structural part, or a merge's
			// sources: a pending part about the same stops gives way to it.
			const auto named = [](const tour_proposal_item& aItem) {
				auto stops = aItem.Stops;
				if (aItem.StopId.value()) {
					stops.push_back(aItem.StopId);
				}
				return stops;
			};
			const auto superseded = [&aIncoming, &named](const tour_proposal_item& aItem) {
				// The proposed stops still waiting, when the new turn revised them.
				if (aIncoming.RevisesWaitingStops && aItem.Part == tour_proposal_part::stop) {
					return true;
				}
				// [[BPR-1937]]. The earlier plan for the tour's shape, when the
				// new turn answered with one of its own.
				if (aIncoming.RevisesStructure && structural(aItem.Part)) {
					return true;
				}
				return std::ranges::any_of(aIncoming.Items, [&aItem, &named](const tour_proposal_item& aNew) {
					if (structural(aItem.Part) && structural(aNew.Part)) {
						if (aItem.Part == tour_proposal_part::reorder || aNew.Part == tour_proposal_part::reorder) {
							return aItem.Part == aNew.Part;
						}
						const auto mine = named(aItem);
						return std::ranges::any_of(named(aNew), [&mine](const tour_stop_id aStop) { return std::ranges::find(mine, aStop) != mine.end(); });
					}
					return aNew.Part == aItem.Part
						&& aItem.Part == tour_proposal_part::stop_text && aNew.StopId == aItem.StopId;
				});
			};
			for (const auto& item : aCurrent->Items) {
				if (item.Decision == tour_proposal_decision::pending && !superseded(item)) {
					aIncoming.Items.push_back(item);
				}
			}
		}
		if (aIncoming.Items.empty()) {
			return std::nullopt;
		}
		return aIncoming;
	}

	auto thread_runs(const tour_agent_session& aSession, const tour_thread& aThread) -> std::vector<const tour_agent_run*>
	{
		auto runs = std::vector<const tour_agent_run*>{ };
		for (const auto& run : aSession.Runs) {
			if (run.Request == tour_agent_request::ask && run.Thread == aThread) {
				runs.push_back(&run);
			}
		}
		return runs;
	}

	auto fresh_answer_to_carry(const tour_agent_session& aSession, const tour_thread& aThread, const std::optional<tour_proposal>& aWaiting) noexcept -> std::optional<tour_agent_run_id>
	{
		const auto waits = [&aWaiting](const tour_agent_run_id aRun) {
			return aWaiting && std::ranges::any_of(aWaiting->Items, [aRun](const tour_proposal_item& aItem) { return aItem.Run == aRun && aItem.Decision == tour_proposal_decision::pending; });
		};
		for (auto run = aSession.Runs.rbegin(); run != aSession.Runs.rend(); ++run) {
			const auto draft = run->Request == tour_agent_request::draft_tour && aThread.Kind == tour_thread_kind::tour;
			if (!draft && !(run->Request == tour_agent_request::ask && run->Thread == aThread)) {
				continue;
			}
			const auto fresh = draft || run->Fresh;
			if (run->State == tour_agent_run_state::running || (run->State == tour_agent_run_state::answered && !fresh)) {
				return std::nullopt;
			}
			if (run->State == tour_agent_run_state::answered) {
				return draft || waits(run->Id) ? std::optional{ run->Id } : std::nullopt;
			}
		}
		return std::nullopt;
	}

	auto chat_threads(const tour_agent_session& aSession) -> std::vector<tour_thread>
	{
		auto threads = std::vector<tour_thread>{ };
		for (const auto& run : aSession.Runs) {
			if (run.Request == tour_agent_request::ask && std::ranges::find(threads, run.Thread) == threads.end()) {
				threads.push_back(run.Thread);
			}
		}
		return threads;
	}

	auto proposed_in_thread(const tour_agent_session& aSession, const tour_proposal_item& aItem) noexcept -> bool
	{
		const auto* const run = find_tour_run(aSession, aItem.Run);
		// [[BPR-1930]]. The tour chat's proposals wait in the tour, as a
		// draft's do: they change the tour as a whole.
		return run != nullptr && run->Request == tour_agent_request::ask && run->Thread.Kind != tour_thread_kind::tour;
	}

	auto structural(const tour_proposal_part aPart) noexcept -> bool
	{
		return aPart == tour_proposal_part::remove_stop || aPart == tour_proposal_part::merge_stops || aPart == tour_proposal_part::split_stop || aPart == tour_proposal_part::reorder;
	}
	auto takes_text(const tour_proposal_part aPart) noexcept -> bool
	{
		return !structural(aPart) || aPart == tour_proposal_part::merge_stops;
	}

	auto set_tour_focus(tour_agent_session& aSession, const std::string_view aFocus) -> bool
	{
		if (!nonblank(aFocus) || aFocus.size() > maximum_tour_focus_bytes || !valid_writing_utf8(aFocus)) {
			return false;
		}
		aSession.Focus = std::string{ trimmed(aFocus) };
		return true;
	}
	auto clear_tour_focus(tour_agent_session& aSession) -> bool
	{
		if (aSession.Focus.empty()) {
			return false;
		}
		aSession.Focus.clear();
		return true;
	}
	auto apply_tour_focus(tour_agent_session& aSession, const tour_agent_run_id aRun, const std::string_view aFocus) -> bool
	{
		const auto run = std::ranges::find(aSession.Runs, aRun, &tour_agent_run::Id);
		if (run == aSession.Runs.end() || run->State == tour_agent_run_state::running) {
			return false;
		}
		auto before = aSession.Focus;
		if (!set_tour_focus(aSession, aFocus)) {
			return false;
		}
		run->FocusSet    = aSession.Focus;
		run->FocusBefore = std::move(before);
		run->FocusUndone = false;
		return true;
	}
	auto tour_focus_undoable(const tour_agent_session& aSession, const tour_agent_run& aRun) noexcept -> bool
	{
		return !aRun.FocusSet.empty() && !aRun.FocusUndone && aSession.Focus == aRun.FocusSet;
	}
	auto undo_tour_focus(tour_agent_session& aSession, const tour_agent_run_id aRun) -> bool
	{
		const auto run = std::ranges::find(aSession.Runs, aRun, &tour_agent_run::Id);
		if (run == aSession.Runs.end() || !tour_focus_undoable(aSession, *run)) {
			return false;
		}
		aSession.Focus   = run->FocusBefore;
		run->FocusUndone = true;
		return true;
	}
	auto queue_tour_feedback(tour_agent_session& aSession, const std::string_view aFeedback) -> bool
	{
		const auto running = running_tour_run(aSession);
		const auto run     = running ? std::ranges::find(aSession.Runs, *running, &tour_agent_run::Id) : aSession.Runs.end();
		if (run == aSession.Runs.end() || run->Request != tour_agent_request::draft_tour || !nonblank(aFeedback) || !valid_writing_utf8(aFeedback)) {
			return false;
		}
		auto joined = aSession.Waiting ? *aSession.Waiting + "\n\n" + std::string{ aFeedback } : std::string{ aFeedback };
		if (joined.size() > maximum_tour_question_bytes) {
			return false;
		}
		aSession.Waiting = std::move(joined);
		return true;
	}
	auto take_tour_feedback(tour_agent_session& aSession) -> std::optional<std::string>
	{
		auto taken = std::move(aSession.Waiting);
		aSession.Waiting.reset();
		return taken;
	}

	auto apply_tour_revision(const review_tour& aDraft, const tour_proposal_item& aItem) -> std::optional<review_tour>
	{
		if (aDraft.ReadOnly) {
			return std::nullopt;
		}
		auto       tour     = aDraft;
		const auto position = [&tour](const tour_stop_id aStop) -> std::optional<std::size_t> {
			const auto found = std::ranges::find(tour.Stops, aStop, &tour_stop::Id);
			return found == tour.Stops.end() ? std::nullopt : std::optional{ static_cast<std::size_t>(found - tour.Stops.begin()) };
		};
		switch (aItem.Part) {
		case tour_proposal_part::remove_stop: {
			if (!position(aItem.StopId)) {
				return std::nullopt;
			}
			auto command = command_for(tour, tour_command_kind::remove);
			command.Stop = aItem.StopId;
			if (!applied(tour, command)) {
				return std::nullopt;
			}
			break;
		}
		case tour_proposal_part::merge_stops: {
			if (aItem.Stops.size() < 2U) {
				return std::nullopt;
			}
			auto sources = std::vector<const tour_stop*>{ };
			for (const auto id : aItem.Stops) {
				const auto at = position(id);
				if (!at) {
					return std::nullopt;
				}
				sources.push_back(&tour.Stops[*at]);
			}
			if (!mergeable(sources)) {
				return std::nullopt;
			}
			const auto spans = [&sources] {
				auto places = std::vector<stop_place>{ };
				for (const auto* stop : sources) {
					places.push_back(*place_of(*stop));
				}
				return places;
			}();
			const auto confirmed = spans.front().Confirmed;
			// The others moved up behind the first, in tour order, then made one.
			const auto first = *position(aItem.Stops.front());
			for (std::size_t index = 1U; index < aItem.Stops.size(); ++index) {
				auto command     = command_for(tour, tour_command_kind::move);
				command.Stop     = aItem.Stops[index];
				command.Position = first + index;
				if (*position(aItem.Stops[index]) != first + index && !applied(tour, command)) {
					return std::nullopt;
				}
			}
			auto merge      = command_for(tour, tour_command_kind::merge_next);
			merge.Selection = aItem.Stops;
			if (!applied(tour, merge)) {
				return std::nullopt;
			}
			auto& merged = tour.Stops[first];
			merged.Title = aItem.Stop.Title.empty() ? merged.Title : aItem.Stop.Title;
			merged.Body  = aItem.Text;
			if (!confirmed && merged.Destination) {
				auto low = spans.front().First, high = spans.front().Last;
				for (const auto& span : spans) {
					low  = std::min(low, span.First);
					high = std::max(high, span.Last);
				}
				merged.Destination->FirstLine = low - 1U;
				merged.Destination->LastLine  = high - 1U;
			}
			break;
		}
		case tour_proposal_part::split_stop: {
			const auto at = position(aItem.StopId);
			if (!at || aItem.Pieces.size() < 2U) {
				return std::nullopt;
			}
			auto remove = command_for(tour, tour_command_kind::remove);
			remove.Stop = aItem.StopId;
			if (!applied(tour, remove)) {
				return std::nullopt;
			}
			const auto head = proposal_head(aItem, aDraft);
			for (std::size_t index = 0U; index < aItem.Pieces.size(); ++index) {
				auto insert     = command_for(tour, tour_command_kind::insert);
				insert.Value    = tour_stop_of(aItem.Pieces[index], head);
				insert.Position = *at + index;
				if (!applied(tour, insert)) {
					return std::nullopt;
				}
			}
			break;
		}
		case tour_proposal_part::reorder: {
			// The stops it names that are still here, in its order, in the
			// places those stops hold; any other stop keeps its place.
			auto places = std::vector<std::size_t>{ };
			auto order  = std::vector<tour_stop>{ };
			for (const auto id : aItem.Stops) {
				if (const auto at = position(id)) {
					places.push_back(*at);
					order.push_back(tour.Stops[*at]);
				}
			}
			if (order.size() < 2U) {
				return std::nullopt;
			}
			std::ranges::sort(places);
			for (std::size_t index = 0U; index < places.size(); ++index) {
				tour.Stops[places[index]] = std::move(order[index]);
			}
			++tour.Revision;
			break;
		}
		default: return std::nullopt;
		}
		if (validate(tour) != tour_refusal::none) {
			return std::nullopt;
		}
		return tour;
	}

	auto prune_tour_proposal(tour_proposal& aProposal, const review_tour& aDraft) -> std::size_t
	{
		auto       pruned = std::size_t{ 0U };
		const auto here   = [&aDraft](const tour_stop_id aStop) { return std::ranges::find(aDraft.Stops, aStop, &tour_stop::Id) != aDraft.Stops.end(); };
		for (auto& item : aProposal.Items) {
			if (item.Decision != tour_proposal_decision::pending) {
				continue;
			}
			const auto named = item.Part == tour_proposal_part::stop_text || item.Part == tour_proposal_part::remove_stop || item.Part == tour_proposal_part::split_stop;
			auto       gone  = named && !here(item.StopId);
			if (item.Part == tour_proposal_part::merge_stops) {
				gone = !std::ranges::all_of(item.Stops, here);
			}
			if (item.Part == tour_proposal_part::reorder) {
				gone = std::ranges::count_if(item.Stops, here) < 2;
			}
			if (gone) {
				item.Decision = tour_proposal_decision::discarded;
				++pruned;
			}
		}
		return pruned;
	}

	auto reset_tour(const review_tour& aDraft) -> review_tour
	{
		auto tour = aDraft;
		if (tour.LastChatGeneration == std::numeric_limits<std::uint64_t>::max()) {
			return tour;
		}
		tour.ChatGeneration = ++tour.LastChatGeneration;
		for (const auto& stop : tour.Stops) {
			if (stop.Remote) {
				tour.Retired.push_back(stop);
			}
		}
		tour.Stops.clear();
		return tour;
	}
	auto reset_tally_of(const review_tour& aDraft, const tour_agent_session& aSession, const std::optional<tour_proposal>& aProposal) -> tour_reset_tally
	{
		auto tally = tour_reset_tally{ .Stops = aDraft.Stops.size(), .Chats = chat_threads(aSession).size(), .Focus = !aSession.Focus.empty(), .Published = aDraft.Remote.has_value() };
		if (aProposal) {
			tally.Proposals = static_cast<std::size_t>(std::ranges::count(aProposal->Items, tour_proposal_decision::pending, &tour_proposal_item::Decision));
		}
		return tally;
	}
	auto resettable(const tour_reset_tally& aTally) noexcept -> bool
	{
		return aTally.Stops > 0U || aTally.Proposals > 0U || aTally.Chats > 0U || aTally.Focus;
	}
}
