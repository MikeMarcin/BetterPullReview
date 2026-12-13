#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_ENHANCE_PROMPTS_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_ENHANCE_PROMPTS_HPP

#include "bpr/core/prompt_macro.hpp"

#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace bpr::core {
	/// \brief Resolve the selected alternate Rewrite text prompt at the press.
	/// Absent if the choice has since been removed, disabled or repurposed.
	/// The default Enhance action keeps its normal writing hook.
	[[nodiscard]] auto enhance_prompt_override(std::string_view aId, std::span<const prompt_macro> aMacros) -> std::optional<std::string>;
}

#endif
