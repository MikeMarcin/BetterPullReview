// [[BPR-2505]]. The tabs a pull request opens on: Overview's Status and the
// code's Comments, whatever the window showed before. Without Qt.
#include "bpr/core/review_open_tabs.hpp"

#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <string_view>

namespace {
	using namespace bpr::core;

	auto expect(const bool aCondition, const std::string_view aMessage) -> void
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	/// The owner: "When I open a new PR I would like it to always start at
	/// the status on overview."
	auto test_a_pull_request_opens_on_status() -> void
	{
		const auto tabs = decide_review_open_tabs();
		expect(tabs.Overview == overview_drawer_tab::status, "Overview's drawer opens on Status");
		expect(tabs.Code == drawer_tab::comments, "the drawer beside the code opens on Comments (RFC-BPR-0105)");
		expect(tabs == review_open_tabs{ }, "which is the default");
		expect(decide_review_open_tabs() == tabs, "every opening decides the same: no tab is carried from the pull request shown before");
	}

	auto test_each_tab_has_its_name() -> void
	{
		expect(stable_name(overview_drawer_tab::status) == "status" && stable_name(overview_drawer_tab::commits) == "commits" && stable_name(overview_drawer_tab::comments) == "comments"
				   && stable_name(overview_drawer_tab::tour) == "tour" && stable_name(overview_drawer_tab::agent) == "agent",
			   "each of Overview's drawer tabs has its name");
		expect(static_cast<std::size_t>(overview_drawer_tab::agent) + 1U == overview_drawer_tab_count, "the count is the tabs'");
	}
} // namespace

auto main() -> int
{
	test_a_pull_request_opens_on_status();
	test_each_tab_has_its_name();
	std::cout << "review open tabs core tests passed\n";
	return EXIT_SUCCESS;
}
