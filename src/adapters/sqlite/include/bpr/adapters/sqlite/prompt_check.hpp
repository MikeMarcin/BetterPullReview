#ifndef BPR_ADAPTERS_SQLITE_PROMPT_CHECK_HPP
#define BPR_ADAPTERS_SQLITE_PROMPT_CHECK_HPP

#include "bpr/application/agent_configuration_exchange.hpp"

#include <filesystem>
#include <optional>
#include <string_view>

namespace bpr::adapters::sqlite {
	/// [[BPR-2230]]. Only the two fields the import planner reads. No
	/// profile admission, ownership lease, recovery, schema upgrades or
	/// connection to a live database. Unknown or unstable profiles fail.
	struct prompt_check_settings
	{
		core::writing_hook_settings    Hooks;
		core::prompt_macro_differences Macros;
	};
	[[nodiscard]] auto read_profile_prompts(const std::filesystem::path& aBase, std::string_view aName) -> std::optional<prompt_check_settings>;
}
#endif
