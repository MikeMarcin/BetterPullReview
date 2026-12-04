#include "bpr/core/review_open_tabs.hpp"

namespace bpr::core {
	auto stable_name(const overview_drawer_tab aTab) noexcept -> std::string_view
	{
		switch (aTab) {
		case overview_drawer_tab::status:   return "status";
		case overview_drawer_tab::commits:  return "commits";
		case overview_drawer_tab::comments: return "comments";
		case overview_drawer_tab::tour:     return "tour";
		case overview_drawer_tab::agent:    return "agent";
		}
		return "status";
	}

	auto decide_review_open_tabs() noexcept -> review_open_tabs
	{
		return { .Overview = overview_drawer_tab::status, .Code = drawer_tab::comments };
	}
} // namespace bpr::core
