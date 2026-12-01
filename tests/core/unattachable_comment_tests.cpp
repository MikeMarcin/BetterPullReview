// A draft GitHub cannot attach to its line: why, the nearest line a move
// takes it to, and which corrective actions are offered (owner, 2026-12-01:
// the warning "should include the corrective actions with it"). The lines
// are a 100-line file whose pull request replaces line 20 and line 70, so
// GitHub takes a comment on lines 17 to 23 and 67 to 73.
#include "bpr/core/unattachable_comment.hpp"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

namespace {
	using namespace bpr;
	using core::diff_side;
	using action    = core::unattachable_action;
	using reason    = core::unattachable_reason;
	using placement = core::filtered_comment_placement;
	using refusal   = core::filtered_comment_refusal;

	void expect(const bool aValue, const char* aMessage)
	{
		if (!aValue) {
			std::cerr << "FAIL: " << aMessage << '\n';
			std::exit(1);
		}
	}

	constexpr auto oid(const std::uint8_t aSeed) noexcept -> core::git_commit_oid
	{
		auto bytes = std::array<std::uint8_t, 32>{ };
		bytes[0]   = aSeed;
		bytes[19]  = 0x5AU;
		return core::git_commit_oid{ core::git_hash_algorithm::sha1, bytes };
	}

	constexpr auto base = oid(0x10);
	constexpr auto head = oid(0x20);

	/// Lines 20 and 70 (zero-based 19 and 69) replaced.
	auto base_to_head() -> core::line_correspondence
	{
		return { .LeftLines = 100U, .RightLines = 100U, .Unchanged = { { 0U, 0U, 19U }, { 20U, 20U, 49U }, { 70U, 70U, 30U } } };
	}

	/// What Publish's placement and the shown draft give the decision.
	auto decide(const std::uint32_t aLine, const std::optional<std::uint32_t> aStartLine = std::nullopt, const bool aAgent = false, const diff_side aSide = diff_side::right)
		-> std::optional<core::unattachable_comment_decision>
	{
		const auto source = core::whole_diff_comment_source{ .Head = head, .MergeBase = base, .BaseToHead = base_to_head() };
		const auto target = core::place_whole_diff_comment(source, aSide, aLine, aStartLine);
		expect(target.has_value(), "the line is placed once the diff is read");
		return core::decide_unattachable_comment({ .Target = *target, .Side = aSide, .Line = aLine, .StartLine = aStartLine, .OwnSideLines = base_to_head(), .AgentReady = aAgent });
	}

	void spans_are_the_hunks()
	{
		const auto spans = core::commentable_spans(base_to_head(), diff_side::right);
		expect(spans.size() == 2U && spans[0] == std::pair{ 16U, 23U } && spans[1] == std::pair{ 66U, 73U }, "each change with three lines of context, half-open");
		// Two changes six lines apart share their context: one span.
		const auto close = core::line_correspondence{ .LeftLines = 40U, .RightLines = 40U, .Unchanged = { { 0U, 0U, 10U }, { 11U, 11U, 6U }, { 18U, 18U, 22U } } };
		const auto one   = core::commentable_spans(close, diff_side::right);
		expect(one.size() == 1U && one[0] == std::pair{ 7U, 21U }, "touching hunks are one span");
		expect(core::commentable_spans(core::line_correspondence{ .LeftLines = 5U, .RightLines = 5U, .Unchanged = { { 0U, 0U, 5U } } }, diff_side::right).empty(), "an unchanged file takes no comment");
	}

	void inside_a_hunk_is_attachable()
	{
		expect(!decide(22U).has_value(), "line 23, three lines from line 20's change, takes a comment");
		expect(!decide(16U).has_value(), "line 17, three lines before it, too");
		expect(!decide(69U).has_value(), "the changed line itself");
	}

	void near_a_hunk_moves()
	{
		const auto decision = decide(25U);
		expect(decision.has_value() && decision->Reason == reason::outside_changes, "line 26 is outside every change");
		expect(decision->MoveTo == std::optional<std::uint32_t>{ 22U }, "the nearest line GitHub takes is line 23, three away");
		expect(decision->Actions == std::vector{ action::move_to_line, action::post_as_file_comment }, "Move first, then Post as a file comment; the agent is not asked when a line is near");
		const auto ready = decide(25U, std::nullopt, true);
		expect(ready && !ready->offers(action::ask_agent), "a ready agent is not offered either");
		// Eight lines is the farthest a move goes.
		expect(decide(30U)->MoveTo == std::optional<std::uint32_t>{ 22U }, "line 31 is eight away from line 23");
		expect(!decide(31U)->MoveTo.has_value(), "line 32 is nine away and moves nowhere");
		// Below a change: the span's first line above it.
		expect(decide(60U)->MoveTo == std::optional<std::uint32_t>{ 66U }, "line 61 moves down to line 67");
		// A line holding another of the reviewer's comments is passed over:
		// a move never writes over it.
		const auto source = core::whole_diff_comment_source{ .Head = head, .MergeBase = base, .BaseToHead = base_to_head() };
		const auto target = *core::place_whole_diff_comment(source, diff_side::right, 25U, std::nullopt);
		const auto passed = core::decide_unattachable_comment({ .Target = target, .Side = diff_side::right, .Line = 25U, .OwnSideLines = base_to_head(), .Occupied = { 22U } });
		expect(passed && passed->MoveTo == std::optional<std::uint32_t>{ 21U }, "line 23 holds a comment: line 22");
		const auto full = core::decide_unattachable_comment({ .Target = target, .Side = diff_side::right, .Line = 25U, .OwnSideLines = base_to_head(), .Occupied = { 16U, 17U, 18U, 19U, 20U, 21U, 22U } });
		expect(full && !full->MoveTo && full->Actions == std::vector{ action::post_as_file_comment }, "every near line holds one: no Move");
	}

	void a_tie_goes_up()
	{
		// Line 14 and line 30 replaced: GitHub takes 11 to 17 and 27 to 33.
		const auto lines = core::line_correspondence{ .LeftLines = 100U, .RightLines = 100U, .Unchanged = { { 0U, 0U, 13U }, { 14U, 14U, 15U }, { 30U, 30U, 70U } } };
		expect(core::nearest_commentable_line(lines, diff_side::right, 21U, 21U) == std::optional<std::uint32_t>{ 16U }, "line 22 is five from 17 and from 27: the earlier");
		expect(core::nearest_commentable_line(lines, diff_side::right, 22U, 22U) == std::optional<std::uint32_t>{ 26U }, "line 23 is nearer 27");
	}

	void far_from_any_hunk_asks_the_agent()
	{
		const auto unready = decide(44U);
		expect(unready && !unready->MoveTo && unready->Actions == std::vector{ action::post_as_file_comment }, "line 45 has no line near; without an agent only Post is offered");
		const auto ready = decide(44U, std::nullopt, true);
		expect(ready && ready->Actions == std::vector{ action::ask_agent, action::post_as_file_comment }, "with an agent ready, Ask the agent first");
		expect(ready->Line == 44U && ready->Side == diff_side::right, "the decision names the line it was written on");
	}

	void a_range_has_no_file_comment()
	{
		const auto far = decide(44U, 40U, true);
		expect(far && far->Reason == reason::range_outside_changes && far->Actions == std::vector{ action::ask_agent }, "a range outside the changes: the agent, never a file comment");
		expect(decide(44U, 40U, false)->Actions.empty(), "and nothing without an agent");
		const auto near = decide(25U, 23U);
		expect(near && near->MoveTo == std::optional<std::uint32_t>{ 22U } && near->Actions == std::vector{ action::move_to_line }, "a range starting just past a change moves to its last line");
		// A range wholly inside one hunk is attachable.
		expect(!decide(22U, 17U).has_value(), "lines 18 to 23 take a comment");
		// A range crossing from a hunk out of it holds a line GitHub takes:
		// the latest of its lines that does.
		expect(core::nearest_commentable_line(base_to_head(), diff_side::right, 20U, 26U) == std::optional<std::uint32_t>{ 22U }, "the range's own line 23");
	}

	void a_deleted_file_takes_every_line()
	{
		// The pull request deletes a 30-line file: every base line changes.
		const auto deleted = core::line_correspondence{ .LeftLines = 30U, .RightLines = 0U, .Unchanged = { } };
		const auto source  = core::whole_diff_comment_source{ .Head = head, .MergeBase = base, .BaseToHead = deleted };
		for (const auto line : { 0U, 14U, 29U }) {
			const auto target = core::place_whole_diff_comment(source, diff_side::left, line, std::nullopt);
			expect(target && target->Placement == placement::head, "a deleted file's line goes on its base side");
			expect(!core::decide_unattachable_comment({ .Target = *target, .Side = diff_side::left, .Line = line, .OwnSideLines = deleted }).has_value(), "and nothing warns");
		}
		const auto spans = core::commentable_spans(deleted, diff_side::left);
		expect(spans.size() == 1U && spans[0] == std::pair{ 0U, 30U }, "the whole base file takes a comment");
	}

	void outdated_and_base_changed_only_post()
	{
		// A filtered diff's earlier commit: a later commit changed the line,
		// and the commit shows no change near it. No line moves by number on
		// an earlier commit's document, so neither Move nor the agent.
		const auto outdated = core::filtered_comment_target{ .Placement = placement::file_comment, .Refusal = refusal::not_on_commit, .Commit = oid(0x01), .Side = diff_side::right, .Line = 12U };
		const auto decision = core::decide_unattachable_comment({ .Target = outdated, .Side = diff_side::right, .Line = 12U, .OwnSideLines = std::nullopt, .AgentReady = true });
		expect(decision && decision->Reason == reason::changed_by_later_commit && decision->Actions == std::vector{ action::post_as_file_comment }, "outdated: Post as a file comment only");
		const auto changed = core::filtered_comment_target{ .Placement = placement::file_comment, .Refusal = refusal::base_line_changed, .Commit = oid(0x01), .Side = diff_side::left, .Line = 3U };
		const auto left    = core::decide_unattachable_comment({ .Target = changed, .Side = diff_side::left, .Line = 3U, .AgentReady = true });
		expect(left && left->Reason == reason::changed_after_merge_base && left->Actions == std::vector{ action::post_as_file_comment }, "a base line changed since the merge base: Post only");
	}

	void nothing_to_warn()
	{
		const auto converted = core::filtered_comment_target{ .Placement = placement::file_comment, .Refusal = refusal::file_subject, .Commit = head, .Side = diff_side::right, .Line = 44U };
		expect(!core::decide_unattachable_comment({ .Target = converted, .Side = diff_side::right, .Line = 44U, .OwnSideLines = base_to_head() }).has_value(), "a comment the reviewer converted is a file comment by choice");
		const auto pending = core::filtered_comment_target{ .Placement = placement::refused, .Refusal = refusal::lines_pending };
		expect(!core::decide_unattachable_comment({ .Target = pending, .Side = diff_side::right, .Line = 44U }).has_value(), "lines still being read say nothing yet");
		const auto earlier = core::filtered_comment_target{ .Placement = placement::earlier_commit, .Refusal = refusal::none, .Commit = oid(0x01), .Side = diff_side::right, .Line = 4U };
		expect(!core::decide_unattachable_comment({ .Target = earlier, .Side = diff_side::right, .Line = 4U }).has_value(), "an outdated line GitHub attaches is not this warning");
	}

	void the_agent_is_checked()
	{
		const auto lines = base_to_head();
		const auto taken = core::decide_agent_placement("The comment is about the clamp.\nLINE: 70\n", lines, diff_side::right, 44U);
		expect(taken.Refusal == core::agent_placement_refusal::none && taken.Line == std::optional<std::uint32_t>{ 69U }, "line 70 is a changed line: taken, zero-based");
		expect(core::decide_agent_placement("LINE: **68**", lines, diff_side::right, 44U).Line == std::optional<std::uint32_t>{ 67U }, "emphasis around the number is read");
		const auto none = core::decide_agent_placement("Nothing fits.\nLINE: none", lines, diff_side::right, 44U);
		expect(none.Refusal == core::agent_placement_refusal::no_line && !none.Line, "LINE: none is no line");
		expect(core::decide_agent_placement("I would put it on line 70.", lines, diff_side::right, 44U).Refusal == core::agent_placement_refusal::no_line, "an answer without LINE: is no line");
		const auto outside = core::decide_agent_placement("LINE: 45", lines, diff_side::right, 30U);
		expect(outside.Refusal == core::agent_placement_refusal::not_commentable && outside.Line == std::optional<std::uint32_t>{ 45U }, "a line GitHub does not take is refused, named as written");
		expect(core::decide_agent_placement("LINE: 500", lines, diff_side::right, 30U).Refusal == core::agent_placement_refusal::not_commentable, "a line past the file is refused");
		expect(core::decide_agent_placement("LINE: 45", lines, diff_side::right, 44U).Refusal == core::agent_placement_refusal::same_line, "the comment's own line is no move");
		const auto mine = std::vector<std::uint32_t>{ 69U };
		expect(core::decide_agent_placement("LINE: 70", lines, diff_side::right, 44U, mine).Refusal == core::agent_placement_refusal::occupied, "a line holding another comment of mine is refused");
		expect(core::decide_agent_placement("LINE: 0", lines, diff_side::right, 44U).Refusal == core::agent_placement_refusal::no_line, "there is no line 0");
		expect(core::decide_agent_placement("LINE: 99999999999", lines, diff_side::right, 44U).Refusal == core::agent_placement_refusal::no_line, "a number past any line is no line");
		expect(core::decide_agent_placement("Earlier LINE: 17, but LINE: 70", lines, diff_side::right, 44U).Line == std::optional<std::uint32_t>{ 69U }, "the last LINE: is the answer");
	}

	void the_question_names_the_lines()
	{
		const auto question = core::compose_agent_placement_question({ .Path = "src/review.cpp", .Side = diff_side::right, .Line = 44U, .StartLine = std::nullopt, .Body = "nit: name this.", .Spans = core::commentable_spans(base_to_head(), diff_side::right) });
		expect(question.find("line 45 of src/review.cpp") != std::string::npos, "the line it was written on, one-based");
		expect(question.find("lines of the file: 17-23, 67-73.") != std::string::npos, "the lines GitHub takes, one-based and inclusive");
		expect(question.find("nit: name this.") != std::string::npos && question.find("LINE: <number>") != std::string::npos && question.find("LINE: none") != std::string::npos, "the comment and the reply's shape");
		auto longBody = std::string(core::maximum_placement_body_bytes + 10U, 'a');
		longBody.replace(core::maximum_placement_body_bytes - 1U, 2U, "\xC3\xA9");
		const auto cut = core::compose_agent_placement_question({ .Path = "a", .Line = 0U, .Body = longBody, .Spans = { } });
		expect(cut.find("(cut short)") != std::string::npos && cut.find(std::string(core::maximum_placement_body_bytes + 1U, 'a')) == std::string::npos, "a long body is cut and says so");
		expect(cut.find('\xC3') == std::string::npos, "never inside a character");
	}

	void names_are_stable()
	{
		expect(core::stable_name(reason::outside_changes) == "outside_changes" && core::stable_name(action::ask_agent) == "ask_agent"
				   && core::stable_name(core::agent_placement_refusal::not_commentable) == "not_commentable",
			   "stable names");
	}
} // namespace

auto main() -> int
{
	spans_are_the_hunks();
	inside_a_hunk_is_attachable();
	near_a_hunk_moves();
	a_tie_goes_up();
	far_from_any_hunk_asks_the_agent();
	a_range_has_no_file_comment();
	a_deleted_file_takes_every_line();
	outdated_and_base_changed_only_post();
	nothing_to_warn();
	the_agent_is_checked();
	the_question_names_the_lines();
	names_are_stable();
	std::cout << "unattachable comment: pass\n";
	return EXIT_SUCCESS;
}
