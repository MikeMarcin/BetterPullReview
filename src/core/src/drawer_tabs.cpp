#include "bpr/core/drawer_tabs.hpp"

#include <algorithm>
#include <initializer_list>

namespace bpr::core {
	namespace {
		[[nodiscard]] auto tabs_of(const drawer_context aContext, const std::initializer_list<drawer_tab> aTabs) noexcept -> drawer_tabs
		{
			auto tabs    = drawer_tabs{ };
			tabs.Context = aContext;
			for (const auto tab : aTabs) {
				if (tabs.Count < drawer_tabs::capacity) {
					tabs.Tabs[tabs.Count] = tab;
					++tabs.Count;
				}
			}
			return tabs;
		}

		[[nodiscard]] auto shows_documents(const author_mode aMode) noexcept -> bool
		{
			return aMode == author_mode::review || aMode == author_mode::author;
		}
	} // namespace

	auto stable_name(const drawer_context aContext) noexcept -> std::string_view
	{
		switch (aContext) {
		case drawer_context::code:   return "code";
		case drawer_context::report: return "report";
		case drawer_context::tour:   return "tour";
		}
		return "code";
	}

	auto stable_name(const drawer_tab aTab) noexcept -> std::string_view
	{
		switch (aTab) {
		case drawer_tab::comments: return "comments";
		case drawer_tab::workflow: return "workflow";
		case drawer_tab::tour:     return "tour";
		case drawer_tab::agent:    return "agent";
		case drawer_tab::chats:    return "chats";
		}
		return "comments";
	}

	auto drawer_tabs::holds(const drawer_tab aTab) const noexcept -> bool
	{
		return std::ranges::find(tabs(), aTab) != tabs().end();
	}

	auto decide_drawer_context(const drawer_tab_facts& aFacts) noexcept -> drawer_context
	{
		if (!shows_documents(aFacts.Mode)) {
			return drawer_context::code;
		}
		if (aFacts.InFront == drawer_document::report) {
			return drawer_context::report;
		}
		// A tour's tab left in front once its writing is no longer offered
		// brings no chats: the drawer follows the tour, beside the code's tabs.
		if (aFacts.InFront == drawer_document::tour && aFacts.Tour == tour_drawer_content::chats) {
			return drawer_context::tour;
		}
		return drawer_context::code;
	}

	auto decide_drawer_tabs(const drawer_tab_facts& aFacts) noexcept -> drawer_tabs
	{
		const auto context = decide_drawer_context(aFacts);
		switch (context) {
		case drawer_context::report: return tabs_of(context, { drawer_tab::chats });
		case drawer_context::tour:   return tabs_of(context, { drawer_tab::tour });
		case drawer_context::code:   break;
		}
		// [[BPR-2653]]. Author's own row: the tour's tab and Feedback's report
		// are opened from Workflow, so the row has no tab for either.
		if (aFacts.Mode == author_mode::author) {
			return tabs_of(context, { drawer_tab::workflow, drawer_tab::agent });
		}
		if (aFacts.Tour == tour_drawer_content::nothing) {
			return tabs_of(context, { drawer_tab::comments, drawer_tab::agent });
		}
		return tabs_of(context, { drawer_tab::comments, drawer_tab::tour, drawer_tab::agent });
	}

	auto drawer_tab_in_front(const drawer_tabs& aTabs, const drawer_tab aChosen) noexcept -> drawer_tab
	{
		if (aTabs.Context == drawer_context::code && aTabs.holds(aChosen)) {
			return aChosen;
		}
		return aTabs.Count == 0U ? aChosen : aTabs.Tabs.front();
	}

	auto route_drawer_tab(const drawer_tabs& aTabs, const drawer_tab aWanted, const drawer_tab_ask aAsk) noexcept -> drawer_tab_route
	{
		if (aTabs.Context == drawer_context::code) {
			// [[BPR-2653]]. Author's row (the one with Workflow) has no Tour tab.
			if (aWanted == drawer_tab::tour && aTabs.holds(drawer_tab::workflow)) {
				return { .Remember = true };
			}
			return { .Turn = true, .Remember = true };
		}
		if (aTabs.holds(aWanted)) {
			return { .Turn = true };
		}
		return { .Remember = true, .LeaveDocument = aAsk == drawer_tab_ask::gesture };
	}

	auto file_tab_to_return_to(const std::span<const drawer_document> aStrip, const std::size_t aInFront) noexcept -> std::optional<std::size_t>
	{
		if (aInFront >= aStrip.size()) {
			return std::nullopt;
		}
		for (auto place = aInFront; place > 0U; --place) {
			if (aStrip[place - 1U] == drawer_document::file) {
				return place - 1U;
			}
		}
		for (auto place = aInFront + 1U; place < aStrip.size(); ++place) {
			if (aStrip[place] == drawer_document::file) {
				return place;
			}
		}
		return std::nullopt;
	}

	auto decide_comments_drawer_content(const drawer_context aContext) noexcept -> comments_drawer_content
	{
		return aContext == drawer_context::report ? comments_drawer_content::report_chats : comments_drawer_content::notes;
	}
} // namespace bpr::core
