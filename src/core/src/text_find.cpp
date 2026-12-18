#include "bpr/core/text_find.hpp"

#include "bpr/core/source_matcher.hpp"

#include <algorithm>
#include <iterator>
#include <string>
#include <utility>

namespace bpr::core {
	auto find_in_text(const std::string_view aText, const std::string_view aQuery, source_search_options aOptions) -> text_find_result
	{
		if (aQuery.empty()) {
			return { };
		}
		if (inspect_source_search_query(aQuery) != source_search_input::ready) {
			return { .Status = source_search_status::invalid_input, .Matches = { } };
		}
		aOptions.RegularExpression = false;
		const auto compiled        = compile_source_match(default_source_regex_engine(), aQuery, aOptions);
		if (!compiled.Program) {
			return { .Status = compiled.Status, .Matches = { } };
		}
		auto scanned = scan_source_match(*compiled.Program, aText);
		if (scanned.Status != source_search_status::complete && scanned.Status != source_search_status::result_limit) {
			return { .Status = scanned.Status, .Matches = { } };
		}
		// An empty match is nothing a person steps to or replaces.
		std::erase_if(scanned.Matches, [](const byte_span& aMatch) { return aMatch.empty(); });
		return { .Status = scanned.Status, .Matches = std::move(scanned.Matches) };
	}

	auto first_match_from(const std::span<const byte_span> aMatches, const std::size_t aFrom) noexcept -> std::optional<std::size_t>
	{
		if (aMatches.empty()) {
			return std::nullopt;
		}
		const auto found = std::ranges::lower_bound(aMatches, static_cast<std::uint64_t>(aFrom), { }, &byte_span::Begin);
		return found == aMatches.end() ? std::size_t{ 0U } : static_cast<std::size_t>(std::distance(aMatches.begin(), found));
	}

	auto step_text_find(const std::span<const byte_span> aMatches, const std::optional<std::size_t> aCurrent, const byte_span aSelection, const bool aForward) noexcept -> text_find_step
	{
		if (aMatches.empty()) {
			return { };
		}
		const auto count = aMatches.size();
		if (aCurrent && *aCurrent < count && aMatches[*aCurrent] == aSelection) {
			if (aForward) {
				return *aCurrent + 1U < count ? text_find_step{ .At = *aCurrent + 1U, .Wrapped = false } : text_find_step{ .At = std::size_t{ 0U }, .Wrapped = true };
			}
			return *aCurrent > 0U ? text_find_step{ .At = *aCurrent - 1U, .Wrapped = false } : text_find_step{ .At = count - 1U, .Wrapped = true };
		}
		const auto after = static_cast<std::size_t>(std::distance(aMatches.begin(), std::ranges::lower_bound(aMatches, aSelection.Begin, { }, &byte_span::Begin)));
		if (aForward) {
			return after < count ? text_find_step{ .At = after, .Wrapped = false } : text_find_step{ .At = std::size_t{ 0U }, .Wrapped = true };
		}
		return after > 0U ? text_find_step{ .At = after - 1U, .Wrapped = false } : text_find_step{ .At = count - 1U, .Wrapped = true };
	}

	auto plan_replace(const std::span<const byte_span> aMatches, const std::optional<std::size_t> aCurrent) -> std::vector<byte_span>
	{
		if (!aCurrent || *aCurrent >= aMatches.size()) {
			return { };
		}
		return { aMatches[*aCurrent] };
	}

	auto plan_replace_all(const std::span<const byte_span> aMatches) -> std::vector<byte_span>
	{
		return { aMatches.begin(), aMatches.end() };
	}

	auto replaced_words(const std::size_t aCount) -> std::string
	{
		return aCount == 1U ? std::string{ "Replaced 1 match" } : "Replaced " + std::to_string(aCount) + " matches";
	}
}
