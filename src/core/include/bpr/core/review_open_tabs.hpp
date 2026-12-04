#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_REVIEW_OPEN_TABS_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_REVIEW_OPEN_TABS_HPP

#include "bpr/core/drawer_tabs.hpp"

#include <cstddef>
#include <cstdint>
#include <string_view>

/// \file
/// \brief [[BPR-NNNN]]. The tabs a pull request opens on.
///
/// \details The owner, 2026-12-04: "When I open a new PR I would like it to
/// always start at the status on overview. Right now it seems to go back to
/// agent if I was on agent in the previous pr I was looking at." A window
/// shows one pull request at a time and its drawers are one set of widgets,
/// so Overview's drawer kept the tab the last pull request was left on.
/// RFC-BPR-0105 ("A review opens fresh") already returned the tray to
/// Comments on every open, whether or not the window last showed the same
/// pull request; Overview's drawer now opens on Status by the same rule.
/// While a pull request stays shown (Home and back, another mode, a refresh)
/// its drawers stay where the reviewer left them. A link or a command that
/// asks for a place (a comment, the Agent) goes there after the open: this
/// decides only where the drawers stand before it does. Pure.
namespace bpr::core {
	/// \brief Overview's drawer's tabs, in their order. Status and Commits
	/// are Overview's own; Comments, Tour and Agent are the conversation tabs
	/// Review's tray lends while Overview shows ([[BPR-1781]]).
	enum class overview_drawer_tab : std::uint8_t {
		status,
		commits,
		comments,
		tour,
		agent,
	};
	inline constexpr std::size_t overview_drawer_tab_count = 5U;
	[[nodiscard]] auto           stable_name(overview_drawer_tab aTab) noexcept -> std::string_view;

	/// \brief Where a pull request's drawers stand when it opens.
	struct review_open_tabs
	{
		/// Overview's drawer.
		overview_drawer_tab Overview = overview_drawer_tab::status;
		/// The tab the right drawer shows beside the code.
		drawer_tab Code = drawer_tab::comments;

		auto operator==(const review_open_tabs&) const -> bool = default;
	};

	/// \brief The tabs every pull request opened in a window starts on:
	/// Overview's Status and the code's Comments, never the tabs the window's
	/// last pull request was left on, and the same when that was this one.
	[[nodiscard]] auto decide_review_open_tabs() noexcept -> review_open_tabs;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_REVIEW_OPEN_TABS_HPP
