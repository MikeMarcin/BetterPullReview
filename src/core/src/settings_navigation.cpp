#include "bpr/core/settings_navigation.hpp"

#include <algorithm>
#include <iterator>

namespace bpr::core {
	namespace {
		[[nodiscard]] auto listed(const std::optional<std::size_t> aRow, const std::span<const bool> aListed) noexcept -> bool
		{
			return aRow.has_value() && *aRow < aListed.size() && aListed[*aRow];
		}
	} // namespace

	auto settings_page_to_open(
		const std::optional<std::size_t> aRequested,
		const std::optional<std::size_t> aRemembered,
		const std::span<const bool>      aListed) noexcept -> std::optional<std::size_t>
	{
		if (listed(aRequested, aListed)) {
			return aRequested;
		}
		if (!aRequested.has_value() && listed(aRemembered, aListed)) {
			return aRemembered;
		}
		const auto first = std::ranges::find(aListed, true);
		if (first == aListed.end()) {
			return std::nullopt;
		}
		return static_cast<std::size_t>(std::distance(aListed.begin(), first));
	}
} // namespace bpr::core
