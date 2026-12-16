#include "bpr/core/tour_authoring.hpp"

#include "bpr/core/review_tour_destination.hpp"
#include "bpr/core/tour_stop_acceptance.hpp"

#include <algorithm>
#include <charconv>
#include <string>
#include <utility>

namespace bpr::core {
	namespace {
		constexpr auto tour_key    = std::string_view{ "tour" };
		constexpr auto stop_prefix = std::string_view{ "stop:" };

		[[nodiscard]] auto row_of(const review_tour& aTour, const tour_agent_session& aSession, const std::optional<tour_proposal>& aProposal, const std::span<const tour_chat_seen> aSeen, const tour_thread& aThread) -> std::optional<tour_chat_row>
		{
			const auto runs = thread_runs(aSession, aThread);
			if (runs.empty()) {
				return std::nullopt;
			}
			auto row     = tour_chat_row{ };
			row.Thread   = aThread;
			row.Rounds   = runs.size();
			row.Answered = static_cast<std::size_t>(std::ranges::count(runs, tour_agent_run_state::answered, &tour_agent_run::State));
			if (aThread.Kind == tour_thread_kind::stop) {
				const auto stop = std::ranges::find(aTour.Stops, aThread.Stop, &tour_stop::Id);
				if (stop != aTour.Stops.end()) {
					row.Number = static_cast<std::size_t>(std::distance(aTour.Stops.begin(), stop)) + 1U;
					row.Title  = stop->Title;
					if (const auto source = publication_source(*stop)) {
						row.Path  = source->Path;
						row.First = source->FirstLine + 1U;
						row.Last  = source->LastLine + 1U;
					}
				}
			}
			const auto& last    = *runs.back();
			const auto  running = last.State == tour_agent_run_state::running;
			const auto  waiting = aProposal.has_value() && std::ranges::any_of(aProposal->Items, [&runs](const tour_proposal_item& aItem) {
									 return aItem.Decision == tour_proposal_decision::pending && std::ranges::any_of(runs, [&aItem](const tour_agent_run* const aRun) { return aRun->Id == aItem.Run; });
								  });
			const auto  seen    = std::ranges::find(aSeen, aThread, &tour_chat_seen::Thread);
			if (running) {
				row.Activity     = item_chat_activity::answering;
				row.Excerpt      = chat_excerpt(last.Question);
				row.ExcerptAsked = true;
				return row;
			}
			if (waiting) {
				row.Activity = item_chat_activity::proposal_waiting;
			} else if (row.Answered > (seen == aSeen.end() ? std::size_t{ 0U } : seen->Seen)) {
				row.Activity = item_chat_activity::unread;
			}
			// The last turn that answered says what was last said; a turn
			// that failed or was stopped says what was asked of it.
			if (!last.Reply.empty()) {
				row.Excerpt = chat_excerpt(last.Reply);
			} else {
				row.Excerpt      = chat_excerpt(last.Question);
				row.ExcerptAsked = true;
			}
			return row;
		}
	} // namespace

	auto tour_writing_offered(const std::optional<author_case> aCase) noexcept -> bool
	{
		return aCase.has_value();
	}

	auto stable_name(const tour_entry_point aPoint) noexcept -> std::string_view
	{
		switch (aPoint) {
		case tour_entry_point::prepare:      return "prepare";
		case tour_entry_point::workflow_row: return "workflow_row";
		case tour_entry_point::overview:     return "overview";
		case tour_entry_point::edit_tour:    return "edit_tour";
		case tour_entry_point::add_stop:     return "add_stop";
		}
		return "unknown";
	}

	auto decide_tour_entry(const tour_entry_point aPoint, const std::optional<author_case> aCase) noexcept -> tour_entry
	{
		if (!tour_writing_offered(aCase)) {
			return { };
		}
		return {
			.Offered       = true,
			.OpenTab       = true,
			.EnterAuthor   = true,
			.AtCurrentStop = aPoint == tour_entry_point::edit_tour,
			.EditNewStop   = aPoint == tour_entry_point::add_stop,
		};
	}

	auto tour_draft_shown(const review_tour& aDraft, const std::optional<author_case> aCase) noexcept -> bool
	{
		return tour_writing_offered(aCase) || aDraft.Remote.has_value();
	}

	auto stable_name(const tour_drawer_content aContent) noexcept -> std::string_view
	{
		switch (aContent) {
		case tour_drawer_content::nothing:    return "nothing";
		case tour_drawer_content::invitation: return "invitation";
		case tour_drawer_content::follower:   return "follower";
		case tour_drawer_content::chats:      return "chats";
		}
		return "unknown";
	}

	auto decide_tour_drawer_content(const overview_tour_kind aTour, const bool aTourTabInFront, const bool aWriting) noexcept -> tour_drawer_content
	{
		if (aTourTabInFront && aWriting) {
			return tour_drawer_content::chats;
		}
		switch (aTour) {
		case overview_tour_kind::writer:
		case overview_tour_kind::reader:  return tour_drawer_content::follower;
		case overview_tour_kind::prepare: return aWriting ? tour_drawer_content::invitation : tour_drawer_content::nothing;
		case overview_tour_kind::hidden:  break;
		}
		return aWriting ? tour_drawer_content::invitation : tour_drawer_content::nothing;
	}

	auto tour_follow_mode(const author_mode aShown, const bool aPlaceFromTourTab) noexcept -> author_mode
	{
		return aShown == author_mode::author && aPlaceFromTourTab ? author_mode::author : author_mode::review;
	}

	auto plan_tour_chats(const review_tour& aTour, const tour_agent_session& aSession, const std::optional<tour_proposal>& aProposal, const std::span<const tour_chat_seen> aSeen) -> std::vector<tour_chat_row>
	{
		auto rows = std::vector<tour_chat_row>{ };
		if (auto whole = row_of(aTour, aSession, aProposal, aSeen, tour_thread{ })) {
			rows.push_back(std::move(*whole));
		}
		for (const auto& stop : aTour.Stops) {
			if (auto row = row_of(aTour, aSession, aProposal, aSeen, tour_thread{ .Kind = tour_thread_kind::stop, .Stop = stop.Id })) {
				rows.push_back(std::move(*row));
			}
		}
		// A removed stop's chat is still a chat: after the tour's own.
		for (const auto& thread : chat_threads(aSession)) {
			if (thread.Kind != tour_thread_kind::stop || std::ranges::find(aTour.Stops, thread.Stop, &tour_stop::Id) != aTour.Stops.end()) {
				continue;
			}
			if (auto row = row_of(aTour, aSession, aProposal, aSeen, thread)) {
				rows.push_back(std::move(*row));
			}
		}
		return rows;
	}

	auto tour_chat_key(const tour_thread& aThread) -> std::string
	{
		if (aThread.Kind == tour_thread_kind::tour) {
			return std::string{ tour_key };
		}
		return std::string{ stop_prefix } + std::to_string(aThread.Stop.value());
	}

	auto tour_thread_of_key(const std::string_view aKey) noexcept -> std::optional<tour_thread>
	{
		if (aKey == tour_key) {
			return tour_thread{ };
		}
		if (!aKey.starts_with(stop_prefix)) {
			return std::nullopt;
		}
		const auto digits = aKey.substr(stop_prefix.size());
		auto       value  = std::uint64_t{ 0U };
		const auto read   = std::from_chars(digits.data(), digits.data() + digits.size(), value);
		if (digits.empty() || read.ec != std::errc{ } || read.ptr != digits.data() + digits.size() || value == 0U) {
			return std::nullopt;
		}
		return tour_thread{ .Kind = tour_thread_kind::stop, .Stop = tour_stop_id{ value } };
	}

	auto decide_tour_chats_page(const bool aChatOpen, const std::size_t aRows) noexcept -> report_chats_page
	{
		return decide_report_chats_page(aChatOpen, aRows);
	}

	auto decide_tour_workflow_row(const review_tour* const aDraft, const std::optional<author_case> aCase) -> tour_workflow_row
	{
		auto row = tour_workflow_row{ };
		if (!tour_writing_offered(aCase)) {
			return row;
		}
		row.Shown = true;
		if (aDraft == nullptr || (aDraft->Stops.empty() && !aDraft->Remote)) {
			return row;
		}
		row.State    = aDraft->Remote ? tour_workflow_state::published : tour_workflow_state::draft;
		row.Stops    = aDraft->Stops.size();
		row.ToAccept = static_cast<std::size_t>(std::ranges::count_if(aDraft->Stops, [aDraft](const tour_stop& aStop) { return !tour_stop_accepted(*aDraft, aStop); }));
		return row;
	}

	auto with_tour_row(author_checklist aChecklist, const tour_workflow_row& aTour) -> author_checklist
	{
		if (!aTour.Shown) {
			return aChecklist;
		}
		auto row    = checklist_row{ };
		row.Id      = std::string{ tour_checklist_row_id };
		row.Task    = "Review tour";
		row.Section = checklist_section::prepare;
		row.Runner  = checklist_runner::author;
		row.Mark    = aTour.State == tour_workflow_state::published ? checklist_mark::observed : aTour.State == tour_workflow_state::draft ? checklist_mark::in_hand
																																		   : checklist_mark::not_yet;
		// After the last preparation row; first, where there is none.
		auto at = aChecklist.Rows.begin();
		for (auto entry = aChecklist.Rows.begin(); entry != aChecklist.Rows.end(); ++entry) {
			if (entry->Section == checklist_section::prepare) {
				at = entry + 1;
			}
		}
		aChecklist.Rows.insert(at, std::move(row));
		return aChecklist;
	}
} // namespace bpr::core
