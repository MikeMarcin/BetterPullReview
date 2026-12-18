/// \file
/// \brief [[BPR-2672]]. Find and replace in the text an editor holds: the
/// matches, where a find begins, what Replace and Replace All change, and
/// that a replace is one step of the editing model's undo.

#include "bpr/core/suggestion_text_editing.hpp"
#include "bpr/core/text_find.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr::core;

	void expect(const bool aValue, const std::string_view aWhat)
	{
		if (!aValue) {
			std::cerr << "text find failure: " << aWhat << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	constexpr auto source = std::string_view{ "int Count = count();\r\n\tcounter += count;\r\nreturn COUNT_MAX; // caf\xC3\xA9 count" };

	void test_matches()
	{
		expect(find_in_text(source, "", { }) == text_find_result{ }, "an empty query finds nothing and is idle");
		const auto any = find_in_text(source, "count", { });
		expect(any.Status == source_search_status::complete && any.Matches.size() == 6U, "whatever the case: six");
		expect(any.Matches.front() == byte_span{ 4U, 9U } && any.Matches[1] == byte_span{ 12U, 17U }, "in order, as byte spans of the text");
		for (const auto& match : any.Matches) {
			auto found = std::string{ source.substr(static_cast<std::size_t>(match.Begin), static_cast<std::size_t>(match.End - match.Begin)) };
			for (auto& letter : found) {
				letter = static_cast<char>(letter >= 'A' && letter <= 'Z' ? letter - 'A' + 'a' : letter);
			}
			expect(found == "count", "each span is the query's own bytes");
		}
		const auto exact = find_in_text(source, "count", { .MatchCase = true });
		expect(exact.Matches.size() == 4U && exact.Matches.front() == byte_span{ 12U, 17U }, "Match Case: the four lower-case ones");
		const auto word = find_in_text(source, "count", { .MatchCase = true, .WholeWord = true });
		expect(word.Matches.size() == 3U, "Whole Word leaves counter out");
		expect(find_in_text(source, "absent", { }).Status == source_search_status::complete && find_in_text(source, "absent", { }).Matches.empty(), "no match is a complete, empty result");
		// Literal always: a pattern's characters are themselves.
		expect(find_in_text("a.c abc a.c", "a.c", { .RegularExpression = true }).Matches.size() == 2U, "the query is never a regular expression here");
		expect(find_in_text("f(x) f(x)", "f(x)", { }).Matches.size() == 2U && find_in_text("a\\b", "\\", { }).Matches.size() == 1U, "brackets and a backslash are found as written");
		// A query may span a line break, and finds the text across a CRLF's bytes.
		const auto across = find_in_text(source, "count();\n\tcounter", { });
		expect(across.Matches.size() == 1U && across.Matches.front() == byte_span{ 12U, 30U }, "a query with a line break finds across a CRLF, as exact bytes");
		expect(find_in_text(source, "caf\xC3\xA9", { }).Matches.size() == 1U, "a multi-byte character is found whole");
		expect(find_in_text(source, std::string(maximum_source_search_query_bytes + 1U, 'a'), { }).Status == source_search_status::invalid_input, "a query over 4 KiB is refused");
		expect(find_in_text(source, "\xFF", { }).Status == source_search_status::invalid_input, "and one that is not UTF-8");
		const auto many = find_in_text(std::string(maximum_source_search_matches + 50U, 'a'), "a", { });
		expect(many.Status == source_search_status::result_limit && many.Matches.size() == maximum_source_search_matches, "over the bound: the first matches, and it says so");
	}

	void test_first_match()
	{
		const auto matches = find_in_text(source, "count", { }).Matches;
		expect(!first_match_from({ }, 0U).has_value(), "no match: nothing to begin at");
		expect(first_match_from(matches, 0U) == 0U && first_match_from(matches, 4U) == 0U, "from the start, or from a match's own start: that match");
		expect(first_match_from(matches, 5U) == 1U, "from inside a match: the next one");
		expect(first_match_from(matches, 31U) == 3U, "from the caret: the first at or after it");
		expect(first_match_from(matches, source.size()) == 0U, "past the last: the first again");
	}

	void test_steps()
	{
		const auto matches = find_in_text(source, "count", { }).Matches;
		expect(step_text_find({ }, std::nullopt, { }, true) == text_find_step{ } && step_text_find({ }, 2U, { }, false) == text_find_step{ }, "no match: no step");
		// From the match in front, while the selection is still that match.
		expect(step_text_find(matches, 0U, matches[0], true) == text_find_step{ .At = 1U } && step_text_find(matches, 2U, matches[2], false) == text_find_step{ .At = 1U }, "a step is the neighbour");
		expect(step_text_find(matches, 5U, matches[5], true) == text_find_step{ .At = 0U, .Wrapped = true } && step_text_find(matches, 0U, matches[0], false) == text_find_step{ .At = 5U, .Wrapped = true },
			   "past either end it wraps and says so");
		const auto one = std::vector<byte_span>{ { 3U, 5U } };
		expect(step_text_find(one, 0U, one[0], true) == text_find_step{ .At = 0U, .Wrapped = true }, "the one match is its own next");
		// From the caret, once it was put elsewhere.
		expect(step_text_find(matches, 0U, { 30U, 30U }, true) == text_find_step{ .At = 3U }, "forward from the caret: the first match at or after it");
		expect(step_text_find(matches, 0U, { 30U, 30U }, false) == text_find_step{ .At = 2U }, "backward from the caret: the last match before it");
		expect(step_text_find(matches, std::nullopt, { 12U, 12U }, true) == text_find_step{ .At = 1U } && step_text_find(matches, std::nullopt, { 12U, 12U }, false) == text_find_step{ .At = 0U },
			   "a caret at a match's start: that match forward, the one before it backward");
		expect(step_text_find(matches, 1U, { source.size(), source.size() }, true) == text_find_step{ .At = 0U, .Wrapped = true }, "forward past the last match wraps to the first");
		expect(step_text_find(matches, 1U, { 0U, 0U }, false) == text_find_step{ .At = 5U, .Wrapped = true }, "backward before the first wraps to the last");
		expect(step_text_find(matches, 9U, matches[0], true) == text_find_step{ .At = 0U }, "a match in front that is no longer there steps from the caret");
	}

	void test_replace_plans()
	{
		const auto matches = find_in_text(source, "count", { .MatchCase = true }).Matches;
		expect(plan_replace(matches, std::nullopt).empty() && plan_replace(matches, 9U).empty(), "no match in front: Replace changes nothing");
		expect(plan_replace(matches, 1U) == std::vector<byte_span>{ matches[1] }, "Replace is the match in front alone");
		expect(plan_replace_all(matches) == matches, "Replace All is every match");
		expect(plan_replace_all({ }).empty(), "and nothing with none");
		expect(replaced_words(1U) == "Replaced 1 match" && replaced_words(12U) == "Replaced 12 matches" && replaced_words(0U) == "Replaced 0 matches", "the words");
	}

	/// The plan is an edit of the editing model: one step of undo, exact bytes.
	void test_replace_is_one_undo_step()
	{
		auto       editor  = suggestion_text_editor{ source };
		const auto matches = find_in_text(editor.text(), "count", { .MatchCase = true, .WholeWord = true }).Matches;
		expect(editor.apply(replace_ranges{ .Ranges = plan_replace_all(matches), .Text = "total" }), "Replace All applies");
		expect(editor.text() == "int Count = total();\r\n\tcounter += total;\r\nreturn COUNT_MAX; // caf\xC3\xA9 total", "every whole-word match, and nothing else");
		expect(find_in_text(editor.text(), "count", { .MatchCase = true, .WholeWord = true }).Matches.empty(), "none is left");
		expect(editor.apply(undo_edit{ }) && editor.text() == source && !editor.can_undo(), "one undo restores the file byte for byte");

		// Replace, one at a time, with the caret on the match in front as
		// Find leaves it: the editing model puts the caret after the
		// replacement, and Find goes on from there, so a replacement that
		// holds the query is not found again by the same press.
		auto stepping = suggestion_text_editor{ "a a a" };
		auto found    = find_in_text(stepping.text(), "a", { }).Matches;
		auto current  = first_match_from(found, 0U);
		auto presses  = 0;
		while (current && presses < 10) {
			const auto& match = found[*current];
			stepping.apply(place_caret{ .At = stepping.point_of(static_cast<std::size_t>(match.Begin)) });
			stepping.apply(place_caret{ .At = stepping.point_of(static_cast<std::size_t>(match.End)), .Extend = true });
			expect(stepping.apply(replace_ranges{ .Ranges = plan_replace(found, current), .Text = "aa" }), "a press replaces");
			++presses;
			const auto resume = stepping.byte_offset_of(stepping.state().Carets.front().Head);
			found             = find_in_text(stepping.text(), "a", { }).Matches;
			// Past the last replacement there is nothing left to replace.
			const auto next = std::ranges::find_if(found, [resume](const byte_span& aMatch) { return aMatch.Begin >= resume; });
			current         = next == found.end() ? std::nullopt : std::optional{ static_cast<std::size_t>(next - found.begin()) };
		}
		expect(presses == 3 && stepping.text() == "aa aa aa", "three presses replace the three matches once each");
	}
}

auto main() -> int
{
	test_matches();
	test_first_match();
	test_steps();
	test_replace_plans();
	test_replace_is_one_undo_step();
	std::cout << "text-find-tests:pass\n";
	return EXIT_SUCCESS;
}
