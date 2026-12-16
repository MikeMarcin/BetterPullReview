#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_DRAWER_TABS_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_DRAWER_TABS_HPP

#include "bpr/core/author_mode.hpp"
#include "bpr/core/tour_authoring.hpp"
#include "bpr/core/workbench_interaction.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

/// \file
/// \brief [[BPR-2458]]. The right drawer's tabs follow the document tab in
/// front.
///
/// \details The owner, 2026-12-01, of the report's chats in the drawer: "I
/// think the drawer's tabs need to get swapped out depending on which
/// document tab is active." And of the tour's: "the right drawer tabs should
/// be context sensitive to the document tab open, meaning there should be
/// only tour when the tour document is active." Beside a file's tab the
/// drawer keeps the tabs its mode always had; beside a report it holds that
/// report's chats and nothing else; beside the tour's tab it holds the tour's
/// chats and nothing else. Everything a window asks about that is decided
/// here: which context the drawer is in, which tabs it has, which one is in
/// front, and where a tab asked for goes when the context does not hold it.
/// Pure.
///
/// [[BPR-2653]]. The owner, 2026-12-16, of Author's own row (Workflow, Tour,
/// Agent and, for a draft on GitHub, Feedback): "I'm not sure that the tour
/// drawer tab or feedback drawer tab justify their existence anymore. Both
/// could just be opened from a button in workflow I think." And: "in author
/// that is, in review tour tab is still fine." So beside the code Author's
/// drawer is Workflow and Agent, whatever the tour is; the tour's tab and
/// Feedback's report are opened from Workflow's own rows
/// (`with_tour_row`, `with_feedback_row`). Review keeps its Tour tab, for
/// the reader who follows a tour and for the author who reads theirs there.
/// A document's drawer is unchanged: a report's chats beside the report, the
/// tour's chats beside the tour's tab.
namespace bpr::core {
	/// \brief What the right drawer stands beside.
	enum class drawer_context : std::uint8_t {
		/// A file's tab, no tab, or a mode whose page shows no document tab
		/// (Overview, Discuss, Threads): the mode's own tabs.
		code,
		/// A report's tab in front: the report's chats.
		report,
		/// The tour's tab in front, for whoever may write the tour: the
		/// tour's chats.
		tour,
	};
	[[nodiscard]] auto stable_name(drawer_context aContext) noexcept -> std::string_view;

	/// \brief The kind of document tab in front.
	enum class drawer_document : std::uint8_t {
		/// A file's tab, or no tab at all.
		file,
		report,
		tour,
	};

	/// \brief One tab of the right drawer.
	enum class drawer_tab : std::uint8_t {
		/// The comments beside the code.
		comments,
		/// Author's checklist.
		workflow,
		/// The tour: to follow beside the code, its chats beside its tab.
		/// [[BPR-2653]]: never beside the code in Author.
		tour,
		agent,
		/// The chats about the report in front.
		chats,
	};
	[[nodiscard]] auto stable_name(drawer_tab aTab) noexcept -> std::string_view;

	/// \brief What decides the drawer's tabs.
	struct drawer_tab_facts
	{
		/// The mode the window shows. A review being composed as a page is
		/// Discuss.
		author_mode Mode = author_mode::review;
		/// The document tab in front, whether or not the mode's page shows it.
		drawer_document InFront = drawer_document::file;
		/// What the drawer's Tour tab holds (`decide_tour_drawer_content`).
		tour_drawer_content Tour = tour_drawer_content::nothing;

		auto operator==(const drawer_tab_facts&) const -> bool = default;
	};

	/// \brief The drawer's tabs, in order, and the context they are for.
	struct drawer_tabs
	{
		static constexpr std::size_t capacity = 3U;

		drawer_context                   Context = drawer_context::code;
		std::array<drawer_tab, capacity> Tabs{ };
		std::size_t                      Count = 0U;

		/// \brief The tabs, first to last.
		[[nodiscard]] auto tabs() const noexcept -> std::span<const drawer_tab> { return std::span{ Tabs }.first(Count); }
		[[nodiscard]] auto holds(drawer_tab aTab) const noexcept -> bool;

		auto operator==(const drawer_tabs&) const -> bool = default;
	};

	/// \brief Decides the context.
	/// \details Only Review and Author show a document tab. There a report
	/// in front is the report's context, and the tour's tab in front is the
	/// tour's while the Tour tab holds its chats (`tour_drawer_content::
	/// chats`: tour writing is offered). Everything else is the code's.
	[[nodiscard]] auto decide_drawer_context(const drawer_tab_facts& aFacts) noexcept -> drawer_context;

	/// \brief Decides the drawer's tabs.
	/// \details Beside a report: Chats alone. Beside the tour's tab: Tour
	/// alone. Beside the code: Workflow and Agent in Author ([[BPR-2653]]: no
	/// Tour tab there, whatever the tour is), and Comments, Tour and Agent in
	/// every other mode, with Tour only while it holds something
	/// (`tour_drawer_content::nothing`: no Tour tab).
	[[nodiscard]] auto decide_drawer_tabs(const drawer_tab_facts& aFacts) noexcept -> drawer_tabs;

	/// \brief The tab in front.
	/// \param aChosen The tab the code's context was last turned to.
	/// \details A document's context has one tab, which is in front. The
	/// code's context shows the tab chosen while it still has it and its
	/// first tab otherwise, so each context comes back as it was left.
	[[nodiscard]] auto drawer_tab_in_front(const drawer_tabs& aTabs, drawer_tab aChosen) noexcept -> drawer_tab;

	/// \brief How a tab is asked for.
	enum class drawer_tab_ask : std::uint8_t {
		/// Something turned the drawer on its own account: a restored
		/// window, an answer that arrived, a tab set by its place in the row.
		turn,
		/// A person asked for the tab: a menu command, a key, a button.
		gesture,
	};

	/// \brief Where a tab asked for goes.
	struct drawer_tab_route
	{
		/// The drawer turns to the tab now.
		bool Turn = false;
		/// The tab is the one the code's context shows from now on.
		bool Remember = false;
		/// A file's tab comes in front first, and the drawer then shows the
		/// tab remembered.
		bool LeaveDocument = false;

		auto operator==(const drawer_tab_route&) const -> bool = default;
	};

	/// \brief Routes a tab asked for.
	/// \details Beside the code the drawer turns, as it always did, and
	/// remembers. Beside a document it turns only to a tab the document's
	/// context holds. Any other tab is the code's: it is remembered for the
	/// code's context, never shown beside the document, and a person's
	/// gesture for it brings a file's tab in front, so the tab asked for is
	/// seen. Nothing but a gesture takes a reader out of a document.
	///
	/// [[BPR-2653]]. One tab is asked for beside the code and not turned to:
	/// Tour in Author, whose row has none. It is remembered for the mode
	/// that has it and nothing turns; a window that means to follow a tour
	/// goes to Review first.
	[[nodiscard]] auto route_drawer_tab(const drawer_tabs& aTabs, drawer_tab aWanted, drawer_tab_ask aAsk) noexcept -> drawer_tab_route;

	/// \brief The file's tab that comes in front when a gesture leaves the
	/// document in front.
	/// \param aStrip The document tabs' kinds, in the strip's order.
	/// \param aInFront The place of the tab in front.
	/// \returns The nearest file's tab before it, else the nearest after it;
	/// none when the strip holds no file's tab or `aInFront` is no place in
	/// it.
	[[nodiscard]] auto file_tab_to_return_to(std::span<const drawer_document> aStrip, std::size_t aInFront) noexcept -> std::optional<std::size_t>;

	/// \brief Decides what the Comments drawer holds.
	///
	/// \details The owner, of the Comments drawer beside a report: "Scrolling
	/// comments drawer for another file while on the review tab feels broken
	/// because it doesn't always move from your gesture with the draft open.
	/// Either we need to make the drawer always scroll in that scenario when
	/// you do a scroll gesture or we need to not draw comments drawer for
	/// another file when on the review tab. Latter is probably easier."
	/// ([[BPR-2434]]). In the report's context the drawer holds the report's
	/// chats and no file's comments ([[BPR-2443]]). Every other context keeps
	/// its comments: Discuss and Threads list the pull request's, whatever
	/// tab is active.
	[[nodiscard]] auto decide_comments_drawer_content(drawer_context aContext) noexcept -> comments_drawer_content;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_DRAWER_TABS_HPP
