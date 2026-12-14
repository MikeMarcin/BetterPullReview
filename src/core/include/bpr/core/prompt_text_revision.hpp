#ifndef BPR_CORE_PROMPT_TEXT_REVISION_HPP
#define BPR_CORE_PROMPT_TEXT_REVISION_HPP

#include <charconv>
#include <cstdint>
#include <optional>
#include <string_view>

namespace bpr::core {
	/// Compare the numbered text revisions of the same shipped prompt.
	/// Unknown provenance, a future version and contract revisions cannot
	/// establish that the current instructions are newer.
	[[nodiscard]] inline auto newer_prompt_text(const std::string_view aWrittenAgainst, const std::string_view aShipped) noexcept -> bool
	{
		const auto split = aShipped.rfind("-v");
		if (split == std::string_view::npos || split == 0U || !aWrittenAgainst.starts_with(aShipped.substr(0U, split + 2U))) {
			return false;
		}
		const auto revision = [split](const std::string_view aVersion) -> std::optional<std::uint32_t> {
			const auto text   = aVersion.substr(split + 2U);
			auto       number = std::uint32_t{ 0U };
			const auto parsed = std::from_chars(text.data(), text.data() + text.size(), number);
			if (parsed.ec != std::errc{ } || parsed.ptr != text.data() + text.size()) {
				return std::nullopt;
			}
			return number;
		};
		const auto prior   = revision(aWrittenAgainst);
		const auto current = revision(aShipped);
		return prior && current && *prior < *current;
	}
}
#endif
