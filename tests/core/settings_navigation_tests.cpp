// [[BPR-NNNN]]. Which page the Settings window opens on.
#include "bpr/core/settings_navigation.hpp"

#include <array>
#include <cstdlib>
#include <iostream>
#include <span>
#include <string_view>

namespace {
	using namespace bpr::core;

	int Failures = 0;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			++Failures;
		}
	}

	void unrequested()
	{
		constexpr auto all = std::array{ true, true, true, true };
		expect(settings_page_to_open(std::nullopt, std::nullopt, all) == 0U, "never shown, Settings opens on the first page");
		expect(settings_page_to_open(std::nullopt, 2U, all) == 2U, "otherwise on the page it last showed");
		constexpr auto withdrawn = std::array{ false, true, false, true };
		expect(settings_page_to_open(std::nullopt, std::nullopt, withdrawn) == 1U, "the first page is the first one listed");
		expect(settings_page_to_open(std::nullopt, 2U, withdrawn) == 1U, "a remembered page no longer listed gives way to the first listed");
		expect(settings_page_to_open(std::nullopt, 9U, all) == 0U, "a remembered row past the sidebar gives way to the first");
	}

	void requested()
	{
		constexpr auto withdrawn = std::array{ true, true, false, true };
		expect(settings_page_to_open(3U, 1U, withdrawn) == 3U, "a way in that names a page opens on it, whatever was remembered");
		expect(settings_page_to_open(2U, 1U, withdrawn) == 0U, "a named page that is withdrawn opens the first listed, not the remembered");
		expect(settings_page_to_open(7U, std::nullopt, withdrawn) == 0U, "a named row past the sidebar opens the first listed");
	}

	void nothing_listed()
	{
		constexpr auto none = std::array{ false, false };
		expect(!settings_page_to_open(std::nullopt, 0U, none).has_value() && !settings_page_to_open(1U, std::nullopt, none).has_value(),
			   "with no page listed there is none to open");
		expect(!settings_page_to_open(std::nullopt, std::nullopt, std::span<const bool>{ }).has_value(), "nor with no sidebar");
	}
} // namespace

auto main() -> int
{
	unrequested();
	requested();
	nothing_listed();
	if (Failures != 0) {
		std::cerr << Failures << " expectation(s) failed\n";
		return EXIT_FAILURE;
	}
	std::cout << "SETTINGS_NAVIGATION_OK\n";
	return EXIT_SUCCESS;
}
