#include "bpr/core/unattachable_comment.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>

namespace bpr::core {
	namespace {
		[[nodiscard]] auto reason_of(const filtered_comment_target& aTarget) noexcept -> std::optional<unattachable_reason>
		{
			if (aTarget.Placement == filtered_comment_placement::file_comment || aTarget.Placement == filtered_comment_placement::refused) {
				if (aTarget.Refusal == filtered_comment_refusal::patch_unavailable) {
					return unattachable_reason::patch_unavailable;
				}
				if (aTarget.Refusal == filtered_comment_refusal::server_refused_line) {
					return unattachable_reason::server_refused_line;
				}
			}
			if (aTarget.Placement == filtered_comment_placement::file_comment) {
				switch (aTarget.Refusal) {
				case filtered_comment_refusal::outside_github_diff: return unattachable_reason::outside_changes;
				case filtered_comment_refusal::base_line_changed:   return unattachable_reason::changed_after_merge_base;
				case filtered_comment_refusal::not_on_commit:       return unattachable_reason::changed_by_later_commit;
				default:                                            return std::nullopt;
				}
			}
			if (aTarget.Placement == filtered_comment_placement::refused) {
				switch (aTarget.Refusal) {
				case filtered_comment_refusal::outside_github_diff:       return unattachable_reason::outside_changes;
				case filtered_comment_refusal::base_line_changed:         return unattachable_reason::changed_after_merge_base;
				case filtered_comment_refusal::not_on_commit:             return unattachable_reason::changed_by_later_commit;
				case filtered_comment_refusal::range_outside_github_diff: return unattachable_reason::range_outside_changes;
				default:                                                  return std::nullopt;
				}
			}
			return std::nullopt;
		}

		[[nodiscard]] auto document_lines(const line_correspondence& aLines, const diff_side aSide) noexcept -> std::uint32_t
		{
			return aSide == diff_side::left ? aLines.LeftLines : aLines.RightLines;
		}

		void append_number(std::string& aText, const std::uint64_t aValue)
		{
			aText += std::to_string(aValue);
		}

		/// \brief The body, cut at a UTF-8 boundary to the bound.
		[[nodiscard]] auto bounded_body(const std::string_view aBody) -> std::pair<std::string_view, bool>
		{
			if (aBody.size() <= maximum_placement_body_bytes) {
				return { aBody, false };
			}
			auto end = maximum_placement_body_bytes;
			while (end > 0U && (static_cast<unsigned char>(aBody[end]) & 0xC0U) == 0x80U) {
				--end;
			}
			return { aBody.substr(0U, end), true };
		}
	} // namespace

	auto stable_name(const unattachable_reason aReason) noexcept -> std::string_view
	{
		switch (aReason) {
		case unattachable_reason::outside_changes:                return "outside_changes";
		case unattachable_reason::changed_after_merge_base:       return "changed_after_merge_base";
		case unattachable_reason::changed_by_later_commit:        return "changed_by_later_commit";
		case unattachable_reason::range_outside_changes:          return "range_outside_changes";
		case unattachable_reason::file_comment_refused_in_review: return "file_comment_refused_in_review";
		case unattachable_reason::server_refused_line:            return "server_refused_line";
		case unattachable_reason::patch_unavailable:              return "patch_unavailable";
		}
		return "unknown";
	}

	auto stable_name(const unattachable_action aAction) noexcept -> std::string_view
	{
		switch (aAction) {
		case unattachable_action::move_to_line:         return "move_to_line";
		case unattachable_action::ask_agent:            return "ask_agent";
		case unattachable_action::post_as_file_comment: return "post_as_file_comment";
		}
		return "unknown";
	}

	auto stable_name(const agent_placement_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case agent_placement_refusal::none:            return "none";
		case agent_placement_refusal::no_line:         return "no_line";
		case agent_placement_refusal::not_commentable: return "not_commentable";
		case agent_placement_refusal::same_line:       return "same_line";
		case agent_placement_refusal::occupied:        return "occupied";
		}
		return "unknown";
	}

	auto unattachable_comment_decision::offers(const unattachable_action aAction) const noexcept -> bool
	{
		return std::ranges::find(Actions, aAction) != Actions.end();
	}

	auto commentable_spans(const line_correspondence& aLines, const diff_side aSide) -> std::vector<std::pair<std::uint32_t, std::uint32_t>>
	{
		auto spans = std::vector<std::pair<std::uint32_t, std::uint32_t>>{ };
		if (!valid(aLines) || (aSide != diff_side::left && aSide != diff_side::right)) {
			return spans;
		}
		const auto lines         = std::uint64_t{ document_lines(aLines, aSide) };
		auto       previousLeft  = std::uint64_t{ 0U };
		auto       previousRight = std::uint64_t{ 0U };
		for (std::size_t index = 0U; index <= aLines.Unchanged.size(); ++index) {
			const auto nextLeft  = index < aLines.Unchanged.size() ? std::uint64_t{ aLines.Unchanged[index].Left } : std::uint64_t{ aLines.LeftLines };
			const auto nextRight = index < aLines.Unchanged.size() ? std::uint64_t{ aLines.Unchanged[index].Right } : std::uint64_t{ aLines.RightLines };
			// A change: lines on either side between two unchanged runs. Its
			// span on this side may be empty (only the other side's lines),
			// which still has a place here, between two lines.
			if (nextLeft > previousLeft || nextRight > previousRight) {
				const auto begin = aSide == diff_side::left ? previousLeft : previousRight;
				const auto end   = aSide == diff_side::left ? nextLeft : nextRight;
				const auto from  = begin > github_comment_context_lines ? begin - github_comment_context_lines : 0U;
				const auto to    = std::min(end + github_comment_context_lines, lines);
				if (from < to) {
					if (!spans.empty() && from <= spans.back().second) {
						spans.back().second = static_cast<std::uint32_t>(std::max<std::uint64_t>(spans.back().second, to));
					} else {
						spans.emplace_back(static_cast<std::uint32_t>(from), static_cast<std::uint32_t>(to));
					}
				}
			}
			if (index < aLines.Unchanged.size()) {
				previousLeft  = nextLeft + aLines.Unchanged[index].Length;
				previousRight = nextRight + aLines.Unchanged[index].Length;
			}
		}
		return spans;
	}

	auto nearest_commentable_line(const line_correspondence& aLines, const diff_side aSide, const std::uint32_t aFirst, const std::uint32_t aLast,
								  const std::uint32_t aDistance, const std::span<const std::uint32_t> aOccupied) -> std::optional<std::uint32_t>
	{
		if (aFirst > aLast) {
			return std::nullopt;
		}
		const auto spans = commentable_spans(aLines, aSide);
		const auto takes = [&spans, aOccupied](const std::uint64_t aLine) {
			return std::ranges::any_of(spans, [aLine](const auto& aSpan) { return aLine >= aSpan.first && aLine < aSpan.second; })
				&& std::ranges::find(aOccupied, aLine) == aOccupied.end();
		};
		// Inside the range: the latest line GitHub takes.
		for (auto line = std::uint64_t{ aLast } + 1U; line-- > aFirst;) {
			if (takes(line)) {
				return static_cast<std::uint32_t>(line);
			}
		}
		for (auto away = std::uint64_t{ 1U }; away <= aDistance; ++away) {
			if (aFirst >= away && takes(aFirst - away)) {
				return static_cast<std::uint32_t>(aFirst - away);
			}
			if (takes(aLast + away)) {
				return static_cast<std::uint32_t>(aLast + away);
			}
		}
		return std::nullopt;
	}

	auto decide_unattachable_comment(const unattachable_comment_input& aInput) -> std::optional<unattachable_comment_decision>
	{
		const auto reason = reason_of(aInput.Target);
		if (!reason || (aInput.Side != diff_side::left && aInput.Side != diff_side::right) || (aInput.StartLine && *aInput.StartLine >= aInput.Line)) {
			return std::nullopt;
		}
		auto decision   = unattachable_comment_decision{ };
		decision.Reason = *reason;
		decision.Side   = aInput.Side;
		decision.Line   = aInput.Line;
		const auto own  = aInput.OwnSideLines && valid(*aInput.OwnSideLines) && aInput.Line < document_lines(*aInput.OwnSideLines, aInput.Side);
		if (own) {
			decision.MoveTo = nearest_commentable_line(*aInput.OwnSideLines, aInput.Side, aInput.StartLine.value_or(aInput.Line), aInput.Line, nearest_commentable_line_distance, aInput.Occupied);
		}
		if (decision.MoveTo) {
			decision.Actions.push_back(unattachable_action::move_to_line);
		} else if (own && aInput.AgentReady && !commentable_spans(*aInput.OwnSideLines, aInput.Side).empty()) {
			decision.Actions.push_back(unattachable_action::ask_agent);
		}
		if (!aInput.StartLine && aInput.Target.Placement == filtered_comment_placement::file_comment) {
			decision.Actions.push_back(unattachable_action::post_as_file_comment);
		}
		return decision;
	}

	auto compose_agent_placement_question(const agent_placement_question& aQuestion) -> std::string
	{
		const auto [body, cut] = bounded_body(aQuestion.Body);
		auto text              = std::string{ "Place my review comment on a line GitHub can attach it to.\n\n" };
		text += "I wrote it on ";
		text += aQuestion.Side == diff_side::left ? "base " : "";
		if (aQuestion.StartLine) {
			text += "lines ";
			append_number(text, std::uint64_t{ *aQuestion.StartLine } + 1U);
			text += "-";
		} else {
			text += "line ";
		}
		append_number(text, std::uint64_t{ aQuestion.Line } + 1U);
		text += " of ";
		text += aQuestion.Path;
		text += ", but GitHub shows no change near it, so it can't attach a comment there.\n\n";
		text += "GitHub attaches a comment only to these ";
		text += aQuestion.Side == diff_side::left ? "base " : "";
		text += "lines of the file:";
		auto first = true;
		for (const auto& [from, to] : aQuestion.Spans) {
			text += first ? " " : ", ";
			first = false;
			append_number(text, std::uint64_t{ from } + 1U);
			if (to - from > 1U) {
				text += "-";
				append_number(text, to);
			}
		}
		text += ".\n\nThe comment";
		text += cut ? " (cut short)" : "";
		text += ":\n\n";
		text += body;
		text += "\n\nRead the file and choose the one line from those where this comment belongs best. Answer with the line on a line of its own, as LINE: <number>. If none of those lines fits the comment, answer LINE: none. Do not change any file.";
		return text;
	}

	auto decide_agent_placement(const std::string_view aAnswer, const line_correspondence& aLines, const diff_side aSide, const std::uint32_t aCurrentLine,
								const std::span<const std::uint32_t> aOccupied) -> agent_placement
	{
		constexpr auto marker = std::string_view{ "LINE:" };
		const auto     at     = aAnswer.rfind(marker);
		if (at == std::string_view::npos) {
			return { .Refusal = agent_placement_refusal::no_line, .Line = std::nullopt };
		}
		auto position = at + marker.size();
		while (position < aAnswer.size() && (aAnswer[position] == ' ' || aAnswer[position] == '\t' || aAnswer[position] == '*' || aAnswer[position] == '`')) {
			++position;
		}
		auto value  = std::uint64_t{ 0U };
		auto digits = std::size_t{ 0U };
		while (position < aAnswer.size() && aAnswer[position] >= '0' && aAnswer[position] <= '9' && digits < 10U) {
			value = value * 10U + static_cast<std::uint64_t>(aAnswer[position] - '0');
			++position;
			++digits;
		}
		if (digits == 0U || value == 0U || value > std::numeric_limits<std::uint32_t>::max()) {
			return { .Refusal = agent_placement_refusal::no_line, .Line = std::nullopt };
		}
		const auto named = static_cast<std::uint32_t>(value);
		const auto line  = named - 1U;
		if (line == aCurrentLine) {
			return { .Refusal = agent_placement_refusal::same_line, .Line = named };
		}
		const auto spans = commentable_spans(aLines, aSide);
		const auto taken = std::ranges::any_of(spans, [line](const auto& aSpan) { return line >= aSpan.first && line < aSpan.second; });
		if (!taken) {
			return { .Refusal = agent_placement_refusal::not_commentable, .Line = named };
		}
		if (std::ranges::find(aOccupied, line) != aOccupied.end()) {
			return { .Refusal = agent_placement_refusal::occupied, .Line = named };
		}
		return { .Refusal = agent_placement_refusal::none, .Line = line };
	}
} // namespace bpr::core
