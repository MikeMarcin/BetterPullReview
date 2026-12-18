#include "bpr/application/review_tour_projection.hpp"
#include "bpr/application/staged_review_publication.hpp"

#include <algorithm>
#include <array>

namespace bpr::application {
	namespace {
		[[nodiscard]] auto number_word(const std::size_t aCount) -> std::string
		{
			static constexpr std::array<std::string_view, 11> words{ "zero", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten" };
			return aCount < words.size() ? std::string{ words[aCount] } : std::to_string(aCount);
		}
		[[nodiscard]] auto capital(std::string aText) -> std::string
		{
			if (!aText.empty() && aText[0] >= 'a' && aText[0] <= 'z') {
				aText[0] = static_cast<char>(aText[0] - 'a' + 'A');
			}
			return aText;
		}
		/// What a stop no form carries needs from the connection.
		[[nodiscard]] auto operation_need(const core::tour_destination_problem aProblem) -> std::string
		{
			using problem = core::tour_destination_problem;
			switch (aProblem) {
			case problem::off_hunk:               return "file comments";
			case problem::unchanged_file:
			case problem::historical_exact:
			case problem::historical_changed:
			case problem::historical_ambiguous:
			case problem::historical_missing:
			case problem::historical_unavailable: return "conversation comments";
			case problem::incompatible_body:      return "a line comment on this diff";
			default:                              return "review comments on their lines";
			}
		}
		/// Why GitHub cannot show a stop's lines, after the stop list.
		[[nodiscard]] auto gap_reason(const core::tour_source_gap aGap, const bool aOne) -> std::string
		{
			using gap = core::tour_source_gap;
			switch (aGap) {
			case gap::no_lines:             return aOne ? " has no lines chosen." : " have no lines chosen.";
			case gap::outside_pull_request: return aOne ? " is on lines this pull request's files do not have at its head." : " are on lines this pull request's files do not have at its head.";
			case gap::earlier_head:         return aOne ? " is on an earlier head of the pull request, and its code was not kept." : " are on an earlier head of the pull request, and their code was not kept.";
			case gap::unread:
			case gap::files_unread:
			case gap::none:                 return aOne ? " is on lines before the change whose code was not read." : " are on lines before the change whose code was not read.";
			}
			return { };
		}
		/// Stops refused for one reason, in route order.
		struct refused_group
		{
			std::string              Key;
			std::vector<std::size_t> Numbers;
		};
		void add(std::vector<refused_group>& aGroups, std::string aKey, const std::size_t aNumber)
		{
			auto found = std::ranges::find(aGroups, aKey, &refused_group::Key);
			if (found == aGroups.end()) {
				aGroups.push_back({ std::move(aKey), { } });
				found = aGroups.end() - 1;
			}
			found->Numbers.push_back(aNumber);
		}
	}

	auto tour_stops_that_publish(const std::size_t aCarried, const std::size_t aStops) -> std::string
	{
		if (aStops == 1U) {
			return aCarried == 1U ? "The stop can publish as it is." : "The stop cannot publish as it is.";
		}
		const auto total = number_word(aStops);
		if (aCarried == 0U) {
			return "None of the " + total + " stops can publish as they are.";
		}
		if (aCarried >= aStops) {
			return "All " + total + " stops can publish as they are.";
		}
		return capital(number_word(aCarried)) + " of " + total + " stops can publish as " + (aCarried == 1U ? "it is." : "they are.");
	}

	auto tour_publication_refusal(const std::span<const tour_refused_stop> aRefused, const std::size_t aStops) -> tour_publication_banner
	{
		auto operations = std::vector<refused_group>{ };
		auto sources    = std::vector<refused_group>{ };
		auto unread     = std::vector<std::size_t>{ };
		auto moveTo     = core::tour_stop_id{ };
		for (const auto& stop : aRefused) {
			if (stop.Problem != core::tour_destination_problem::source_unavailable) {
				add(operations, operation_need(stop.Problem), stop.Number);
			} else if (stop.Gap == core::tour_source_gap::files_unread) {
				unread.push_back(stop.Number);
				continue;
			} else {
				add(sources, gap_reason(stop.Gap, false), stop.Number);
			}
			if (moveTo.value() == 0U) {
				moveTo = stop.Id;
			}
		}
		auto banner = tour_publication_banner{ };
		for (const auto& [need, numbers] : operations) {
			banner.Why += (banner.Why.empty() ? "" : " ") + capital(staged_stop_list(numbers)) + (numbers.size() == 1U ? " needs " : " need ") + need + ", and this connection cannot create them.";
		}
		for (const auto& group : sources) {
			const auto first = std::ranges::find(aRefused, group.Numbers.front(), &tour_refused_stop::Number);
			banner.Why += (banner.Why.empty() ? "" : " ") + capital(staged_stop_list(group.Numbers)) + gap_reason(first->Gap, group.Numbers.size() == 1U);
		}
		if (!unread.empty()) {
			banner.Why += std::string{ banner.Why.empty() ? "" : " " } + "This pull request's files at its current head have not been read yet, so nothing confirms where " + staged_stop_list(unread) + (unread.size() == 1U ? " is." : " are.");
		}
		if (banner.Why.empty()) {
			banner.Why = "This connection cannot create the comments this tour needs.";
		}
		// Another connection helps only a stop that needs an operation: lines
		// GitHub cannot show are the same on every connection.
		if (!operations.empty() || (sources.empty() && unread.empty())) {
			banner.Title   = "This connection cannot publish this tour";
			banner.Actions = { tour_publication_remedy::move_stops, tour_publication_remedy::other_connection };
		} else if (sources.empty()) {
			banner.Title   = "This tour cannot publish yet";
			banner.Actions = { tour_publication_remedy::preview_again };
		} else {
			banner.Title   = sources.size() == 1U && sources.front().Numbers.size() == 1U && unread.empty() ? "GitHub cannot show this stop's lines" : "GitHub cannot show these stops' lines";
			banner.Actions = { tour_publication_remedy::move_stops };
		}
		if (!unread.empty() && std::ranges::find(banner.Actions, tour_publication_remedy::preview_again) == banner.Actions.end()) {
			banner.Actions.push_back(tour_publication_remedy::preview_again);
		}
		const auto refused = std::min(aRefused.size(), aStops);
		banner.OnGitHub    = "Nothing was sent. " + tour_stops_that_publish(aStops - refused, aStops);
		banner.MoveTo      = moveTo.value() != 0U || aRefused.empty() ? moveTo : aRefused.front().Id;
		return banner;
	}

	auto tour_leftover_banner(const core::leftover_review_notice& aNotice, const core::leftover_review_question& aDiscard) -> tour_publication_banner
	{
		auto banner = tour_publication_banner{ .Title = aNotice.Title, .Why = aNotice.Why, .OnGitHub = aNotice.OnGitHub, .Choices = aNotice.Choices };
		for (const auto offer : aNotice.Offers) {
			switch (offer) {
			case core::leftover_review_offer::submit: banner.Actions.push_back(tour_publication_remedy::submit_pending); break;
			case core::leftover_review_offer::discard:
				banner.Actions.push_back(tour_publication_remedy::discard_pending);
				banner.Discard = aDiscard;
				break;
			case core::leftover_review_offer::open_on_github: banner.Actions.push_back(tour_publication_remedy::open_pending); break;
			}
		}
		return banner;
	}
}
