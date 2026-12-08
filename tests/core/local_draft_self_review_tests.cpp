/// \file
/// \brief RFC-BPR-0115 ([[BPR-2069]]). A local draft's self-review without
/// any agent or file: Review my change's run details, Keep local and Keep
/// all local (N) with Draft all's counting and a single Undo, the kept
/// comment's agent origin and stored form, a Fix's link to the candidate
/// that holds it, Check the fix's question and its recorded claim, and the
/// author's own Resolve.

#include "bpr/core/agent_draft_all.hpp"
#include "bpr/core/local_draft.hpp"
#include "bpr/core/local_draft_self_review.hpp"
#include "bpr/core/returning_review.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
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

	auto commit(const char aDigit) -> core::git_commit_oid { return *core::parse_git_commit_oid(std::string(40U, aDigit)); }

	auto entry_oid(const char aDigit) -> core::git_entry_oid { return *core::parse_git_entry_oid(std::string(40U, aDigit)); }

	auto candidate(const char aHead) -> core::local_draft_candidate
	{
		return { .Head      = commit(aHead),
				 .TargetTip = commit('b'),
				 .Base      = commit('c'),
				 .Changes   = { { .Path = "src/a.cpp", .Change = core::draft_change::added, .Right = core::draft_side{ .Mode = 0100644, .Object = entry_oid(aHead) } } } };
	}

	auto make_draft() -> core::local_draft
	{
		auto       drafts  = std::vector<core::local_draft>{ };
		const auto created = core::create_local_draft(drafts, { std::string(32U, '1') },
													  { .Location = "/work/feature", .Repository = { .Volume = 1, .ObjectLow = 10 }, .Worktree = { .Volume = 1, .ObjectLow = 11 } }, "feature",
													  { .Target = { .Remote = "origin", .Repository = { .Host = "github.com", .Owner = "acme", .Name = "engine" }, .Branch = "main" } },
													  { { .Remote = "origin", .Location = "/src/primary" } }, candidate('a'), 100);
		expect(created.has_value(), "a draft is created");
		return *created;
	}

	auto finding(std::string aClaim, std::optional<std::string> aSuggested) -> core::local_finding
	{
		return { .Path = "src/a.cpp", .FirstLine = 4U, .LastLine = 6U, .Claim = std::move(aClaim), .Evidence = "src/a.cpp:5 reads past the end", .Suggested = std::move(aSuggested), .Severity = "major", .Category = "correctness" };
	}

	void review_is_detailed()
	{
		expect(core::self_review_words == "Review my change", "the control's name");
		expect(core::self_review_details(true, "local-self-review-v1") == "Self-review prompt: built-in, local-self-review-v1", "the built-in prompt and its version");
		expect(core::self_review_details(false, "local-self-review-v1") == "Self-review prompt: your own (the built-in is local-self-review-v1)", "the author's own prompt");
	}

	void keeping_is_counted()
	{
		const auto first  = finding("The loop reads one past the end.", std::string{ "Stop at size() - 1." });
		const auto second = finding("Claim only.", std::nullopt);
		const auto kept   = core::local_comment_of(first, { .Run = 2049U, .Ordinal = 0U });
		expect(kept.Text == "Stop at size() - 1." && kept.Path == "src/a.cpp" && kept.FirstLine == 4U && kept.LastLine == 6U && kept.Source.Run == 2049U,
			   "Keep local keeps what to change, at the finding's file and lines, marked with its finding");
		expect(core::local_comment_of(second, { .Run = 2049U, .Ordinal = 1U }).Text == "Claim only.", "a finding without a suggestion keeps its claim");
		auto control = finding("Bell\a here", std::nullopt);
		expect(core::local_comment_of(control, { .Run = 1U }).Text == "Bell  here", "a control byte does not reach the comment");

		auto draft  = make_draft();
		auto inputs = std::vector{ kept, core::local_comment_of(second, { .Run = 2049U, .Ordinal = 1U }) };
		auto added  = core::keep_local_comments(draft, draft.Version, inputs, 110);
		expect(added && added->first.Notes.size() == 2U && added->second.size() == 2U, "both kept as Local comments");
		const auto& note = added->first.Notes.front();
		expect(note.Origin == core::note_origin::agent && note.Candidate == 1U && note.FirstLine == 4U && !note.Fix && !note.Resolved, "a kept comment carries agent origin and starts no run");
		expect(core::kept_from(added->first, { .Run = 2049U, .Ordinal = 1U }) != nullptr && core::kept_from(added->first, { .Run = 2049U, .Ordinal = 2U }) == nullptr,
			   "the card knows what it kept");
		const auto again = core::keep_local_comments(added->first, added->first.Version, inputs, 111);
		expect(again && again->second.empty() && again->first.Notes.size() == 2U, "a finding is kept once");
		expect(core::keep_local_comments(draft, draft.Version + 3U, inputs, 112).error() == core::draft_refusal::stale, "a competing write is stale");

		// Keep all local plans and counts as Draft all does.
		auto cards = std::vector{ core::keep_all_candidate(true, false), core::keep_all_candidate(false, false), core::keep_all_candidate(false, false), core::keep_all_candidate(false, true) };
		expect(core::draft_all_offer(cards) == 2U, "Keep all local (2): the open cards");
		const auto plan    = core::plan_draft_all(cards);
		auto       outcome = core::start_draft_all(plan);
		expect(plan.Draft.size() == 2U && outcome.AlreadyDrafted == 1U && outcome.Busy == 1U, "kept and working cards are passed over");
		outcome = core::settle_draft_all(outcome, core::draft_all_result::drafted);
		outcome = core::settle_draft_all(outcome, core::draft_all_result::drafted);
		expect(core::keep_all_local_words(outcome) == "Kept 2 local comments. Skipped 2: 1 already kept, 1 still being kept.", "the press's sentence");
		expect(core::keep_all_local_words(core::draft_all_outcome{ .Drafted = 1U }) == "Kept 1 local comment.", "one, nothing skipped");

		// One Undo removes the press's comments, and only those.
		auto       withAuthor = *core::add_note(added->first, added->first.Version, "mine", "", core::note_origin::author, 113);
		const auto sources    = std::vector<core::local_note_source>{ { .Run = 2049U, .Ordinal = 0U }, { .Run = 2049U, .Ordinal = 1U }, { .Run = 9U, .Ordinal = 0U } };
		const auto undone     = core::unkeep_local_comments(withAuthor, withAuthor.Version, sources, 114);
		expect(undone && undone->second == 2U && undone->first.Notes.size() == 1U && undone->first.Notes.front().Origin == core::note_origin::author, "Undo removes what it kept");
		expect(core::unkeep_local_words(2U) == "Removed 2 local comments." && core::unkeep_local_words(1U) == "Removed 1 local comment.", "Undo's sentence");
	}

	void stored_form_round_trips()
	{
		auto draft       = make_draft();
		draft            = *core::add_note(draft, draft.Version, "plain", "", core::note_origin::author, 101);
		const auto plain = core::encode_local_draft(draft);
		expect(!holds(plain, "\"source\"") && !holds(plain, "\"resolved\"") && !holds(plain, "first_line"), "a comment without the new state encodes as before");
		auto kept          = core::keep_local_comments(draft, draft.Version, { core::local_comment_of(finding("c", std::string{ "s" }), { .Run = 7U, .Ordinal = 3U }) }, 102);
		auto note          = kept->second.front();
		auto next          = *core::record_note_fix(kept->first, kept->first.Version, note, 103);
		next               = *core::add_candidate(next, next.Version, candidate('d'), 104);
		next               = *core::record_note_check(next, next.Version, note, 2U, core::addressed_claim::partly, 105);
		next               = *core::resolve_note(next, next.Version, note, true, 106);
		const auto text    = core::encode_local_draft(next);
		const auto decoded = core::decode_local_draft(text);
		expect(decoded && *decoded == next, "kept, fixed, checked and resolved round-trip");
		expect(holds(text, "\"agent\""), "the agent origin is stored by name");
	}

	void fix_and_check()
	{
		auto       draft = make_draft();
		auto       noted = *core::add_note(draft, draft.Version, "Name the bound.\nIt is magic.", "src/a.cpp", core::note_origin::author, 101);
		const auto note  = noted.Notes.front().Id;
		expect(core::decide_check_fix(noted, note, false).error() == core::check_fix_block::not_fixed, "nothing to check before a Fix");
		expect(core::decide_check_fix(noted, 999U, false).error() == core::check_fix_block::unknown_note, "an unknown comment");
		auto fixed = *core::record_note_fix(noted, noted.Version, note, 102);
		expect(fixed.Notes.front().Fix && fixed.Notes.front().Fix->Runs == 1U && fixed.Notes.front().Fix->Candidate == 0U, "the Fix is recorded, its result not yet captured");
		expect(core::decide_check_fix(fixed, note, false).error() == core::check_fix_block::no_successor, "the check waits for the candidate that holds the fix");
		expect(core::local_comment_state_words(fixed.Notes.front()) == "Fixed by the agent; refresh to capture the fix.", "the row says so");
		auto captured = *core::add_candidate(fixed, fixed.Version, candidate('d'), 103);
		expect(captured.Notes.front().Fix->Candidate == 2U, "the next candidate holds the fix");
		expect(core::decide_check_fix(captured, note, true).error() == core::check_fix_block::asking, "one run at a time");
		const auto request = core::decide_check_fix(captured, note, false);
		expect(request && request->Candidate == 2U && request->Intent.entry_point() == core::agent_entry_point::evaluate_proposed_fix, "a read-only question on the successor");
		expect(holds(request->Text, "> Name the bound.\n> It is magic.") && holds(request->Text, "Addressed, Partly, Not addressed or Cannot tell") && holds(request->Text, "do not say the comment should be resolved"),
			   "it quotes the comment and asks for a claim, not a resolution");
		auto again = *core::record_note_fix(captured, captured.Version, note, 104);
		expect(again.Notes.front().Fix->Runs == 2U && again.Notes.front().Fix->Candidate == 0U, "a second Fix waits for its own candidate");

		auto checked = *core::record_note_check(captured, captured.Version, note, 2U, core::addressed_claim::addressed, 105);
		expect(checked.Notes.front().Check->Claim == core::addressed_claim::addressed && !checked.Notes.front().Resolved, "the agent's claim resolves nothing");
		expect(holds(core::local_comment_state_words(checked.Notes.front()), "Agent's claim: Addressed (candidate 2)"), "shown as the agent's claim");
		auto resolved = *core::resolve_note(checked, checked.Version, note, true, 106);
		expect(resolved.Notes.front().Resolved && holds(core::local_comment_state_words(resolved.Notes.front()), "Resolved."), "only the author resolves");
		auto reopened = *core::resolve_note(resolved, resolved.Version, note, false, 107);
		expect(!reopened.Notes.front().Resolved, "and reopens");
		expect(core::record_note_check(captured, captured.Version, note, 9U, core::addressed_claim::addressed, 108).error() == core::draft_refusal::invalid, "a check of no candidate");
	}

	void fix_is_briefed()
	{
		const auto subject = core::fix_subject_of(finding("The loop reads one past the end.", std::string{ "Stop at size() - 1." }));
		expect(subject == "The loop reads one past the end.\nEvidence: src/a.cpp:5 reads past the end\nWhat to change: Stop at size() - 1.", "the finding, verbatim");
	}
}

auto main() -> int
{
	review_is_detailed();
	keeping_is_counted();
	stored_form_round_trips();
	fix_and_check();
	fix_is_briefed();
	return EXIT_SUCCESS;
}
