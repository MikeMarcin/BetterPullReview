#include "bpr/core/feature_blocks.hpp"

#include "bpr/core/prompt_features.hpp"

#include <algorithm>
#include <charconv>

namespace bpr::core {
	namespace {
		[[nodiscard]] auto trimmed(std::string_view aText) noexcept -> std::string_view
		{
			while (!aText.empty() && (aText.front() == ' ' || aText.front() == '\t')) {
				aText.remove_prefix(1U);
			}
			while (!aText.empty() && (aText.back() == ' ' || aText.back() == '\t' || aText.back() == '\r')) {
				aText.remove_suffix(1U);
			}
			return aText;
		}

		/// One line of the answer: its bytes without the line break, and
		/// where the next line starts.
		struct answer_line
		{
			std::string_view Text;
			std::size_t      Begin = 0U;
			std::size_t      Next  = 0U;
		};

		[[nodiscard]] auto line_at(const std::string_view aAnswer, const std::size_t aBegin) noexcept -> answer_line
		{
			const auto end = aAnswer.find('\n', aBegin);
			if (end == std::string_view::npos) {
				return { .Text = aAnswer.substr(aBegin), .Begin = aBegin, .Next = aAnswer.size() };
			}
			return { .Text = aAnswer.substr(aBegin, end - aBegin), .Begin = aBegin, .Next = end + 1U };
		}

		/// A fence line: up to three spaces, then three or more of one fence
		/// character.
		struct fence
		{
			char             Character = '`';
			std::size_t      Length    = 0U;
			std::string_view Info;
		};

		[[nodiscard]] auto fence_of(std::string_view aLine) noexcept -> std::optional<fence>
		{
			auto indent = std::size_t{ 0U };
			while (indent < aLine.size() && indent < 4U && aLine[indent] == ' ') {
				++indent;
			}
			if (indent > 3U || indent >= aLine.size() || (aLine[indent] != '`' && aLine[indent] != '~')) {
				return std::nullopt;
			}
			const auto character = aLine[indent];
			auto       end       = indent;
			while (end < aLine.size() && aLine[end] == character) {
				++end;
			}
			if (end - indent < 3U) {
				return std::nullopt;
			}
			const auto info = trimmed(aLine.substr(end));
			// CommonMark: a backtick fence's info string holds no backtick,
			// except a place written in backticks after the first word.
			return fence{ .Character = character, .Length = end - indent, .Info = info };
		}

		[[nodiscard]] auto closes(const std::string_view aLine, const fence& aOpen) noexcept -> bool
		{
			const auto close = fence_of(aLine);
			return close && close->Character == aOpen.Character && close->Length >= aOpen.Length && close->Info.empty();
		}

		[[nodiscard]] auto number_of(const std::string_view aText) noexcept -> std::optional<std::uint32_t>
		{
			auto value = std::uint32_t{ 0U };
			if (aText.empty() || aText.front() == '0') {
				return std::nullopt;
			}
			const auto [end, error] = std::from_chars(aText.data(), aText.data() + aText.size(), value);
			if (error != std::errc{ } || end != aText.data() + aText.size()) {
				return std::nullopt;
			}
			return value;
		}

		/// A unified diff: a `--- ` line, the `+++ ` line after it, and an
		/// `@@` hunk after that.
		[[nodiscard]] auto is_patch(const std::string_view aText) noexcept -> bool
		{
			auto stage = 0;
			for (auto begin = std::size_t{ 0U }; begin < aText.size();) {
				const auto line = line_at(aText, begin);
				begin           = line.Next;
				if (stage == 0 && line.Text.starts_with("--- ")) {
					stage = 1;
				} else if (stage == 1) {
					stage = line.Text.starts_with("+++ ") ? 2 : (line.Text.starts_with("--- ") ? 1 : 0);
				} else if (stage == 2 && line.Text.starts_with("@@")) {
					return true;
				}
			}
			return false;
		}

		[[nodiscard]] auto action_of(const std::string_view aFeature) noexcept -> feature_block_action
		{
			if (aFeature == suggested_comment_feature) {
				return feature_block_action::draft_comment;
			}
			if (aFeature == suggested_change_feature) {
				return feature_block_action::draft_suggestion;
			}
			if (aFeature == proposed_fix_feature) {
				return feature_block_action::copy_patch;
			}
			return feature_block_action::none;
		}
	} // namespace

	auto stable_name(const feature_block_action aAction) noexcept -> std::string_view
	{
		switch (aAction) {
		case feature_block_action::none:             return "none";
		case feature_block_action::draft_comment:    return "draft-comment";
		case feature_block_action::draft_suggestion: return "draft-suggestion";
		case feature_block_action::copy_patch:       return "copy-patch";
		}
		return "unknown";
	}

	auto stable_name(const feature_block_problem aProblem) noexcept -> std::string_view
	{
		switch (aProblem) {
		case feature_block_problem::none:        return "none";
		case feature_block_problem::undeclared:  return "undeclared";
		case feature_block_problem::unclosed:    return "unclosed";
		case feature_block_problem::empty:       return "empty";
		case feature_block_problem::bad_place:   return "bad-place";
		case feature_block_problem::no_place:    return "no-place";
		case feature_block_problem::not_a_patch: return "not-a-patch";
		}
		return "unknown";
	}

	auto read_feature_block_place(std::string_view aText) -> std::optional<feature_block_place>
	{
		aText = trimmed(aText);
		if (aText.size() >= 2U && aText.front() == '`' && aText.back() == '`') {
			aText = aText.substr(1U, aText.size() - 2U);
		}
		const auto colon = aText.rfind(':');
		if (colon == std::string_view::npos || colon == 0U || aText.find_first_of("`\t\r\n") != std::string_view::npos) {
			return std::nullopt;
		}
		const auto path  = aText.substr(0U, colon);
		const auto lines = aText.substr(colon + 1U);
		const auto dash  = lines.find('-');
		const auto first = number_of(lines.substr(0U, dash));
		const auto last  = dash == std::string_view::npos ? first : number_of(lines.substr(dash + 1U));
		// [[BPR-2227]]. Lines count from one, as the head numbers them.
		if (!first || !last || *first == 0U || *last < *first || path.front() == ' ' || path.back() == ' ') {
			return std::nullopt;
		}
		return feature_block_place{ .Path = std::string{ path }, .First = *first, .Last = *last };
	}

	auto read_feature_blocks(const std::string_view aAnswer, const std::span<const std::string> aDeclared) -> feature_blocks
	{
		auto read = feature_blocks{ };
		if (aAnswer.size() > maximum_feature_answer_bytes) {
			for (const auto& name : aDeclared) {
				const auto* const feature = find_prompt_feature(name);
				if (feature != nullptr && feature->Attachment == prompt_feature_attachment::referenced && std::ranges::find(read.Missing, name) == read.Missing.end()) {
					read.Missing.push_back(name);
				}
			}
			return read;
		}
		auto itemPlace = std::optional<feature_block_place>{ };
		for (auto begin = std::size_t{ 0U }; begin < aAnswer.size();) {
			const auto line = line_at(aAnswer, begin);
			begin           = line.Next;
			const auto open = fence_of(line.Text);
			if (!open) {
				const auto text = trimmed(line.Text);
				if (text.starts_with('#')) {
					itemPlace.reset();
				} else if (text.size() > 2U && text.front() == '`' && text.back() == '`') {
					if (auto place = read_feature_block_place(text)) {
						itemPlace = std::move(place);
					}
				}
				continue;
			}
			// The block's contents, to its closing fence or the end.
			const auto contentBegin = begin;
			auto       contentEnd   = aAnswer.size();
			auto       closed       = false;
			while (begin < aAnswer.size()) {
				const auto inner = line_at(aAnswer, begin);
				begin            = inner.Next;
				if (closes(inner.Text, *open)) {
					contentEnd = inner.Begin;
					closed     = true;
					break;
				}
			}
			const auto        space   = open->Info.find_first_of(" \t");
			const auto        word    = open->Info.substr(0U, space);
			const auto* const feature = feature_of_block(word);
			if (feature == nullptr) {
				continue;
			}
			auto block       = feature_block{ .Feature = std::string{ feature->Name }, .Begin = line.Begin, .End = begin };
			block.Text       = std::string{ aAnswer.substr(contentBegin, contentEnd - contentBegin) };
			block.Declared   = std::ranges::find(aDeclared, feature->Name) != aDeclared.end();
			const auto where = space == std::string_view::npos ? std::string_view{ } : trimmed(open->Info.substr(space));
			if (!where.empty()) {
				block.Place = read_feature_block_place(where);
			} else if (feature->Name == suggested_change_feature) {
				block.Place = itemPlace;
			}
			if (!block.Declared) {
				block.Problem = feature_block_problem::undeclared;
			} else if (!closed) {
				block.Problem = feature_block_problem::unclosed;
			} else if (block.Text.find_first_not_of(" \t\r\n") == std::string::npos) {
				block.Problem = feature_block_problem::empty;
			} else if (!where.empty() && !block.Place) {
				block.Problem = feature_block_problem::bad_place;
			} else if (feature->Name == suggested_change_feature && !block.Place) {
				block.Problem = feature_block_problem::no_place;
			} else if (feature->Name == proposed_fix_feature && !is_patch(block.Text)) {
				block.Problem = feature_block_problem::not_a_patch;
			}
			if (block.Problem == feature_block_problem::none) {
				block.Action = action_of(feature->Name);
			}
			read.Blocks.push_back(std::move(block));
		}
		for (const auto& name : aDeclared) {
			const auto* const feature = find_prompt_feature(name);
			if (feature == nullptr || feature->Attachment != prompt_feature_attachment::referenced || std::ranges::find(read.Missing, name) != read.Missing.end()) {
				continue;
			}
			const auto usable = std::ranges::any_of(read.Blocks, [&name](const feature_block& aBlock) { return aBlock.Feature == name && aBlock.Action != feature_block_action::none; });
			if (!usable) {
				read.Missing.push_back(name);
			}
		}
		return read;
	}

	auto proposed_fix_apply_refusal() noexcept -> std::string_view
	{
		return "Apply needs a folder BetterPullReview may write to, which comes with local-draft worktrees. Copy the patch to apply it yourself.";
	}

	auto feature_block_keep(const feature_block& aBlock, const keep_facts& aFacts) noexcept -> std::optional<keep_choice>
	{
		if (aBlock.Action != feature_block_action::draft_comment && aBlock.Action != feature_block_action::draft_suggestion) {
			return std::nullopt;
		}
		return decide_keep(aFacts);
	}

	auto feature_blocks_by_fence(const feature_blocks& aBlocks, const std::span<const markdown_fenced_code> aFences) -> std::vector<std::optional<std::size_t>>
	{
		const auto feature_of_fence = [](const markdown_fenced_code& aFence) {
			const auto info = trimmed(aFence.Info);
			return feature_of_block(info.substr(0U, info.find_first_of(" \t")));
		};
		auto by = std::vector<std::optional<std::size_t>>{ };
		for (const auto& fence : aFences) {
			if (by.size() <= fence.Ordinal) {
				by.resize(fence.Ordinal + 1U);
			}
			const auto* const feature = feature_of_fence(fence);
			if (feature == nullptr) {
				continue;
			}
			// The fence's place among the fences of its Feature.
			const auto seen = static_cast<std::size_t>(
				std::ranges::count_if(aFences, [&fence, &feature_of_fence, feature](const markdown_fenced_code& aOther) { return aOther.Ordinal < fence.Ordinal && feature_of_fence(aOther) == feature; }));
			auto count = std::size_t{ 0U };
			for (auto index = std::size_t{ 0U }; index < aBlocks.Blocks.size(); ++index) {
				if (aBlocks.Blocks[index].Feature != feature->Name || count++ != seen) {
					continue;
				}
				auto text = std::string_view{ aBlocks.Blocks[index].Text };
				if (text.ends_with('\n')) {
					text.remove_suffix(1U);
				}
				if (text.ends_with('\r')) {
					text.remove_suffix(1U);
				}
				if (text == fence.text()) {
					by[fence.Ordinal] = index;
				}
				break;
			}
		}
		return by;
	}
} // namespace bpr::core
