#include "bpr/core/tour_fix_up.hpp"

#include "bpr/core/review_tour_destination.hpp"
#include "bpr/core/tour_stop_acceptance.hpp"

#include <algorithm>

namespace bpr::core {
	namespace {
		[[nodiscard]] auto blank(const std::string_view aText) noexcept -> bool
		{
			return aText.find_first_not_of(" \t\r\n") == std::string_view::npos;
		}

		[[nodiscard]] auto trimmed(std::string_view aText) -> std::string
		{
			const auto first = aText.find_first_not_of(" \t\r\n");
			if (first == std::string_view::npos) {
				return { };
			}
			const auto last = aText.find_last_not_of(" \t\r\n");
			return std::string{ aText.substr(first, last - first + 1U) };
		}

		/// "stop 3 “Ordering”", or "stop 3" for a stop with no title.
		[[nodiscard]] auto named(const std::size_t aNumber, const std::string_view aTitle) -> std::string
		{
			auto result = "stop " + std::to_string(aNumber);
			if (!blank(aTitle)) {
				result += " \xE2\x80\x9C" + trimmed(aTitle) + "\xE2\x80\x9D";
			}
			return result;
		}

		/// "stops 2 and 3", in the middle of a sentence.
		[[nodiscard]] auto stops_inline(const std::span<const std::size_t> aNumbers) -> std::string
		{
			auto result = tour_stops_words(aNumbers);
			if (!result.empty()) {
				result.front() = 's';
			}
			return result;
		}

		[[nodiscard]] auto asked_about(const tour_fix_request& aRequest, const tour_stop_id aStop) -> const tour_fix_target*
		{
			const auto found = std::ranges::find(aRequest.Stops, aStop, &tour_fix_target::Stop);
			return found == aRequest.Stops.end() ? nullptr : &*found;
		}
	}

	auto plan_tour_fix_request(const review_tour& aTour) -> tour_fix_request
	{
		auto result = tour_fix_request{ };
		if (aTour.ReadOnly || validate(aTour) != tour_refusal::none) {
			return result;
		}
		const auto plan = plan_tour_head_update(aTour);
		if (!plan.Moved) {
			return result;
		}
		for (const auto& stop : plan.Stops) {
			if (stop.Standing != tour_stop_standing::changed && stop.Standing != tour_stop_standing::gone) {
				continue;
			}
			const auto found = std::ranges::find(aTour.Stops, stop.Stop, &tour_stop::Id);
			if (found == aTour.Stops.end() || (found->Remote && !found->Remote->Own)) {
				continue;
			}
			result.Stops.push_back({ .Stop = stop.Stop, .Number = stop.Number, .Title = stop.Title, .Standing = stop.Standing, .From = stop.From, .Found = stop.To });
		}
		if (result.Stops.empty()) {
			return result;
		}
		result.Question = "Fix the stops the push moved. For each stop below, find where its code is at the new head and answer with its new lines. "
						  "Rewrite its explanation where the code changed, and keep it where it still fits. Leave out a stop whose code is gone for good, and say so.";
		for (const auto& stop : result.Stops) {
			result.Question += "\n- Stop " + std::to_string(stop.Number);
			if (!blank(stop.Title)) {
				result.Question += " \xE2\x80\x9C" + trimmed(stop.Title) + "\xE2\x80\x9D";
			}
			result.Question += ":";
			if (stop.From) {
				result.Question += " was " + tour_place_words(*stop.From) + ";";
			}
			if (stop.Standing == tour_stop_standing::changed && stop.Found) {
				result.Question += " its code changed and the comparison found it at " + tour_place_words(*stop.Found) + ".";
			} else {
				result.Question += " its lines are no longer in the file.";
			}
		}
		return result;
	}

	auto tour_fix_action_words(const tour_fix_request& aRequest, const std::string_view aAgent) -> std::string
	{
		if (aRequest.Stops.empty()) {
			return { };
		}
		const auto agent = blank(aAgent) ? std::string{ "the agent" } : trimmed(aAgent);
		if (aRequest.Stops.size() == 1U) {
			return "Fix stop " + std::to_string(aRequest.Stops.front().Number) + " with " + agent;
		}
		return "Fix " + std::to_string(aRequest.Stops.size()) + " stops with " + agent;
	}

	auto tour_fix_action_detail() noexcept -> std::string_view
	{
		return "Asks the agent where each of these stops' code is at the new head and what its explanation should say there. "
			   "It answers with a proposal for each stop, which you accept or discard. Nothing in the tour changes and nothing is sent to GitHub until you do.";
	}

	auto tour_fix_grounds(const review_tour& aTour) -> std::vector<tour_fix_ground>
	{
		const auto head   = tour_current_head(aTour);
		auto       result = std::vector<tour_fix_ground>{ };
		const auto take   = [&](const std::optional<tour_source_range>& aRange) {
			if (aRange && valid(*aRange) && aRange->Commit == head && aRange->First.Side == diff_side::right
				&& std::ranges::none_of(result, [&](const tour_fix_ground& aGround) { return aGround.Path == aRange->Path; })) {
				result.push_back({ .Commit = head, .Path = aRange->Path, .Blob = aRange->Blob, .Comparison = aRange->First.Comparison });
			}
		};
		for (const auto& stop : aTour.Stops) {
			take(stop.Mapped);
			take(stop.Original);
		}
		return result;
	}

	auto propose_tour_fix(const review_tour& aSubmitted, const review_tour& aCurrent, const std::span<const proposed_stop_move> aMoves, const std::vector<tour_anchor_file>& aFiles, const std::span<const tour_fix_ground> aCompared)
		-> tour_fix_proposal
	{
		auto       result  = tour_fix_proposal{ .Head = tour_current_head(aCurrent) };
		const auto request = plan_tour_fix_request(aCurrent);
		// What the tour holds first, then what the application compared.
		auto grounds = tour_fix_grounds(aCurrent);
		for (const auto& ground : aCompared) {
			if (ground.Commit == result.Head && ground.Comparison.valid() && !ground.Path.empty() && std::ranges::none_of(grounds, [&](const tour_fix_ground& aGround) { return aGround.Path == ground.Path; })) {
				grounds.push_back(ground);
			}
		}
		auto seen = std::vector<tour_stop_id>{ };
		for (const auto& move : aMoves) {
			if (move.Stop == 0U || move.Stop > aSubmitted.Stops.size()) {
				continue;
			}
			const auto        stop   = aSubmitted.Stops[move.Stop - 1U].Id;
			const auto* const target = asked_about(request, stop);
			if (target == nullptr || std::ranges::find(seen, stop) != seen.end()) {
				// Not a stop that asks for a place now, or answered already.
				continue;
			}
			seen.push_back(stop);
			const auto place = proposed_tour_stop{ .Path = move.Path, .FirstLine = move.FirstLine, .LastLine = move.LastLine, .Title = target->Title };
			if (anchor_tour_stop(place, aFiles) != tour_anchor_verdict::anchored) {
				result.Unplaced.push_back({ .Stop = stop, .Number = target->Number, .Title = target->Title, .Reason = tour_fix_refusal::not_in_pull_request });
				continue;
			}
			const auto found  = std::ranges::find(aCurrent.Stops, stop, &tour_stop::Id);
			const auto ground = std::ranges::find(grounds, move.Path, &tour_fix_ground::Path);
			if (ground == grounds.end() && found->Remote) {
				result.Unplaced.push_back({ .Stop = stop, .Number = target->Number, .Title = target->Title, .Reason = tour_fix_refusal::not_compared });
				continue;
			}
			auto fix = tour_stop_fix{ .Stop = stop, .Number = target->Number, .Title = target->Title, .From = target->From };
			fix.To   = tour_code_destination{ .Commit = result.Head, .Path = move.Path, .Side = diff_side::right, .FirstLine = move.FirstLine - 1U, .LastLine = move.LastLine - 1U };
			if (ground != grounds.end()) {
				fix.To.Blob = ground->Blob;
				fix.Range   = tour_source_range{ .First  = { ground->Comparison, diff_side::right, fix.To.FirstLine },
												 .Last   = { ground->Comparison, diff_side::right, fix.To.LastLine },
												 .Commit = result.Head,
												 .Blob   = ground->Blob,
												 .Path   = move.Path };
			}
			fix.Before = found->Body;
			fix.After  = blank(move.Explanation) ? found->Body : trimmed(move.Explanation);
			result.Stops.push_back(std::move(fix));
		}
		for (const auto& target : request.Stops) {
			if (std::ranges::find(seen, target.Stop) == seen.end()) {
				result.Unplaced.push_back({ .Stop = target.Stop, .Number = target.Number, .Title = target.Title, .Reason = tour_fix_refusal::no_answer });
			}
		}
		std::ranges::sort(result.Stops, { }, &tour_stop_fix::Number);
		std::ranges::sort(result.Unplaced, { }, &tour_unplaced_stop::Number);
		return result;
	}

	auto acceptable(const review_tour& aTour, const tour_fix_proposal& aProposal, const tour_stop_fix& aFix) -> bool
	{
		return aFix.Decision == tour_fix_decision::pending && !aTour.ReadOnly && tour_current_head(aTour) == aProposal.Head && asked_about(plan_tour_fix_request(aTour), aFix.Stop) != nullptr;
	}

	auto acceptable_fixes(const review_tour& aTour, const tour_fix_proposal& aProposal) -> std::vector<tour_stop_id>
	{
		auto result = std::vector<tour_stop_id>{ };
		if (aTour.ReadOnly || tour_current_head(aTour) != aProposal.Head) {
			return result;
		}
		const auto request = plan_tour_fix_request(aTour);
		for (const auto& fix : aProposal.Stops) {
			if (fix.Decision == tour_fix_decision::pending && asked_about(request, fix.Stop) != nullptr) {
				result.push_back(fix.Stop);
			}
		}
		return result;
	}

	auto prepare_tour_fix_accept(const review_tour& aTour, const tour_fix_proposal& aProposal, const std::span<const tour_stop_id> aStops, const std::span<const std::string> aFiles) -> std::optional<tour_command>
	{
		if (aTour.ReadOnly || validate(aTour) != tour_refusal::none) {
			return std::nullopt;
		}
		const auto usable    = acceptable_fixes(aTour, aProposal);
		const auto head      = tour_current_head(aTour);
		auto       candidate = aTour;
		auto       first     = tour_stop_id{ };
		for (const auto id : aStops) {
			const auto fix   = std::ranges::find(aProposal.Stops, id, &tour_stop_fix::Stop);
			const auto found = std::ranges::find(candidate.Stops, id, &tour_stop::Id);
			if (fix == aProposal.Stops.end() || found == candidate.Stops.end() || std::ranges::find(usable, id) == usable.end()) {
				continue;
			}
			auto& stop = *found;
			// The agent's lines, as the author's choice of them: a published
			// stop is published again there, and its earlier comment keeps
			// its discussion.
			if (!fix->Range && stop.Remote) {
				// A published stop is placed only in a comparison.
				continue;
			}
			stop.Body = fix->After;
			if (fix->Range) {
				// As Use these lines does: where it was published stays
				// known, so the update links the two comments.
				stop.Mapped  = fix->Range;
				stop.Mapping = tour_mapping::author_selected;
			} else {
				stop.Original.reset();
				stop.Mapped.reset();
				stop.Mapping     = tour_mapping::unavailable;
				stop.Destination = fix->To;
			}
			stop.ReaffirmedHead = head;
			stop.Preparation    = tour_preparation::editing;
			// RFC-BPR-0106. The row showed the old place, the new place, the
			// new code and both texts, and the author pressed Accept on it:
			// that is the author's acceptance of the stop as it now reads.
			if (aFiles.size() <= maximum_tour_file_count && tour_stop_accept_need(candidate, stop, aFiles) == tour_accept_need::nothing) {
				stop.Acceptance = accept_tour_stop(candidate, stop, aFiles);
			}
			if (!first.value()) {
				first = id;
			}
		}
		if (!first.value() || validate(candidate) != tour_refusal::none || candidate == aTour) {
			return std::nullopt;
		}
		return tour_command{ .Draft = aTour.Id, .Owner = aTour.Owner, .ExpectedRevision = aTour.Revision, .Kind = tour_command_kind::restore, .Stop = first, .Restore = std::move(candidate) };
	}

	auto decide_tour_fix(tour_fix_proposal& aProposal, const tour_stop_id aStop, const tour_fix_decision aDecision) -> bool
	{
		const auto found = std::ranges::find(aProposal.Stops, aStop, &tour_stop_fix::Stop);
		if (found == aProposal.Stops.end() || found->Decision != tour_fix_decision::pending || aDecision == tour_fix_decision::pending) {
			return false;
		}
		found->Decision = aDecision;
		return true;
	}

	auto waiting(const tour_fix_proposal& aProposal) noexcept -> bool
	{
		return std::ranges::any_of(aProposal.Stops, [](const tour_stop_fix& aFix) { return aFix.Decision == tour_fix_decision::pending; });
	}

	auto tour_fix_move_words(const tour_stop_fix& aFix) -> std::string
	{
		const auto to = tour_place_words(aFix.To);
		if (!aFix.From) {
			return "new place " + to;
		}
		const auto from = tour_place_words(*aFix.From);
		return from == to ? from + ", the same lines at the new head" : from + " \xE2\x86\x92 " + to;
	}

	auto tour_fix_text_words(const tour_stop_fix& aFix) -> std::string
	{
		return aFix.Before == aFix.After ? "Its explanation is kept as it is." : "The agent rewrote its explanation.";
	}

	auto tour_unplaced_words(const tour_unplaced_stop& aStop) -> std::string
	{
		switch (aStop.Reason) {
		case tour_fix_refusal::no_answer:           return "The agent found no place for it. Pick new lines or drop it.";
		case tour_fix_refusal::not_in_pull_request: return "The agent named lines that are not in this pull request's files. Pick new lines or drop it.";
		case tour_fix_refusal::not_compared:        return "The agent placed it in a file that has not been compared with the new head yet. Pick its new lines there, or drop it.";
		}
		return { };
	}

	auto tour_fix_summary(const tour_fix_proposal& aProposal) -> std::string
	{
		auto placed = std::vector<std::size_t>{ }, unplaced = std::vector<std::size_t>{ };
		for (const auto& fix : aProposal.Stops) {
			if (fix.Decision == tour_fix_decision::pending) {
				placed.push_back(fix.Number);
			}
		}
		for (const auto& stop : aProposal.Unplaced) {
			unplaced.push_back(stop.Number);
		}
		auto result = std::string{ };
		if (!placed.empty()) {
			result = std::string{ "The agent proposes " } + (placed.size() == 1U ? "a new place" : "new places") + " for " + stops_inline(placed) + ". Nothing changes until you accept.";
		}
		if (!unplaced.empty()) {
			if (!result.empty()) {
				result += " ";
			}
			result += "It could not place " + stops_inline(unplaced) + ": pick new lines or drop " + (unplaced.size() == 1U ? "it." : "them.");
		}
		return result;
	}

	auto tour_fix_accept_all_words(const std::size_t aCount) -> std::string { return "Accept all " + std::to_string(aCount); }

	auto stable_name(const tour_fix_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case tour_fix_refusal::no_answer:           return "no_answer";
		case tour_fix_refusal::not_in_pull_request: return "not_in_pull_request";
		case tour_fix_refusal::not_compared:        return "not_compared";
		}
		return "no_answer";
	}

	auto plan_tour_remove_question(const review_tour& aTour, const tour_stop_id aStop, const std::string_view aUndo) -> std::optional<tour_remove_question>
	{
		const auto found = std::ranges::find(aTour.Stops, aStop, &tour_stop::Id);
		if (aTour.ReadOnly || found == aTour.Stops.end()) {
			return std::nullopt;
		}
		const auto number = static_cast<std::size_t>(found - aTour.Stops.begin()) + 1U;
		const auto undo   = blank(aUndo) ? std::string{ "Undo" } : trimmed(aUndo);
		auto       result = tour_remove_question{ };
		result.Question   = "Remove " + named(number, found->Title) + "?";
		result.Detail     = found->Remote ? "Its comment and discussion stay on GitHub. " + undo + " brings the stop back." : undo + " brings it back.";
		result.Remove     = "Remove stop " + std::to_string(number);
		result.Keep       = "Keep stop";
		return result;
	}

	auto tour_remove_hint(const bool aShiftHeld) noexcept -> std::string_view
	{
		return aShiftHeld ? "Remove stop now, without asking" : "Remove stop\xE2\x80\xA6 (Shift-click removes without asking)";
	}

	auto plan_tour_line_pick(const review_tour& aTour, const tour_stop_id aStop, const std::optional<tour_code_destination>& aSelection) -> std::optional<tour_line_pick>
	{
		const auto found = std::ranges::find(aTour.Stops, aStop, &tour_stop::Id);
		if (aTour.ReadOnly || found == aTour.Stops.end()) {
			return std::nullopt;
		}
		auto       result  = tour_line_pick{ .Stop = aStop, .Number = static_cast<std::size_t>(found - aTour.Stops.begin()) + 1U };
		const auto number  = std::to_string(result.Number);
		result.Heading     = "Picking new lines for " + named(result.Number, found->Title);
		result.Instruction = "Click a line in the code below, or drag across several, then choose Use these lines. The stop keeps its words.";
		const auto plan    = plan_tour_head_update(aTour);
		const auto update  = std::ranges::find(plan.Stops, aStop, &tour_stop_update::Stop);
		if (const auto from = publication_source(*found)) {
			const auto place = tour_place_words(*from);
			if (update != plan.Stops.end() && update->Standing == tour_stop_standing::gone) {
				result.Was = "It was at " + place + ", which is no longer in the file.";
			} else if (update != plan.Stops.end() && update->Standing == tour_stop_standing::changed) {
				result.Was = "It was at " + place + "; its code changed in the push.";
			} else {
				result.Was = "It is at " + place + " now.";
			}
		}
		result.Use    = "Use these lines for stop " + number;
		result.Cancel = "Cancel";
		if (aSelection && valid(*aSelection)) {
			result.CanUse   = true;
			result.Selected = "Selected: " + tour_place_words(*aSelection) + (aSelection->Side == diff_side::left ? ", before the change" : "");
		} else {
			result.Selected = "No lines selected yet.";
			result.Why      = "Select the stop's new lines in the code first.";
		}
		return result;
	}
} // namespace bpr::core
