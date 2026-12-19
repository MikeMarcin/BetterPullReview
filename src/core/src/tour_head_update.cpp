#include "bpr/core/tour_head_update.hpp"

#include "bpr/core/review_tour_destination.hpp"
#include "bpr/core/review_tour_update.hpp"
#include "bpr/core/tour_stop_acceptance.hpp"

#include <algorithm>

namespace bpr::core {
	namespace {
		[[nodiscard]] auto blank(const std::string_view aText) noexcept -> bool
		{
			return aText.find_first_not_of(" \t\r\n") == std::string_view::npos;
		}

		/// The lines the comparison found for the stop at `aHead`.
		[[nodiscard]] auto found_at(const tour_stop& aStop, const git_commit_oid& aHead) -> std::optional<tour_code_destination>
		{
			if (!aStop.Mapped || !valid(*aStop.Mapped) || aStop.Mapped->Commit != aHead) {
				return std::nullopt;
			}
			return destination_of(*aStop.Mapped);
		}

		/// A stop pinned at a head the tour had before the current one: its
		/// own head or a later one it observed and left.
		[[nodiscard]] auto at_earlier_head(const review_tour& aTour, const tour_code_destination& aSource, const git_commit_oid& aHead) -> bool
		{
			return aSource.Side == diff_side::right && aSource.Commit != aHead && (aSource.Commit == aTour.Head || std::ranges::find(aTour.EarlierHeads, aSource.Commit) != aTour.EarlierHeads.end());
		}

		[[nodiscard]] auto classify(const review_tour& aTour, const tour_stop& aStop, const std::size_t aNumber) -> tour_stop_update
		{
			using standing     = tour_stop_standing;
			using choice       = tour_stop_choice;
			auto       result  = tour_stop_update{ .Stop = aStop.Id, .Number = aNumber, .Title = aStop.Title };
			const auto head    = tour_current_head(aTour);
			const auto source  = publication_source(aStop);
			result.From        = source;
			const auto decided = decide_tour_stop_acceptance(aTour, aStop);
			if (blank(aStop.Title) || blank(aStop.Body) || !source) {
				result.Standing = standing::incomplete;
				result.Choices  = { choice::edit, choice::drop };
				return result;
			}
			const auto earlier = at_earlier_head(aTour, *source, head);
			const auto found   = found_at(aStop, head);
			if (earlier && aStop.Mapping == tour_mapping::unchanged_material && found && decided.State == tour_acceptance_state::accepted) {
				// A published stop's comment is carried by GitHub.
				result.Standing = aStop.Remote ? standing::current : standing::follows;
				result.To       = found;
				return result;
			}
			if (earlier && aStop.Mapping == tour_mapping::changed_material && found) {
				result.Standing = standing::changed;
				result.To       = found;
				result.Choices  = { choice::keep_here, choice::pick_lines, choice::drop };
				return result;
			}
			if (earlier && (aStop.Mapping == tour_mapping::missing || aStop.Mapping == tour_mapping::ambiguous)) {
				result.Standing = standing::gone;
				result.Choices  = { choice::pick_lines, choice::drop };
				return result;
			}
			if (decided.State == tour_acceptance_state::accepted) {
				return result;
			}
			switch (decided.Reason) {
			case tour_acceptance_reason::unchecked:
				result.Standing = standing::uncompared;
				break;
			case tour_acceptance_reason::lines_changed:
			case tour_acceptance_reason::lines_missing:
				// Compared, with no lines found for it at this head.
				result.Standing = standing::gone;
				result.Choices  = { choice::pick_lines, choice::drop };
				break;
			case tour_acceptance_reason::reference_changed:
			case tour_acceptance_reason::reference_missing:
				result.Standing      = standing::link_changed;
				result.Reference     = decided.Reference;
				result.ReferenceGone = decided.Reason == tour_acceptance_reason::reference_missing;
				result.Choices       = { choice::accept, choice::edit, choice::drop };
				break;
			default:
				result.Standing = standing::not_accepted;
				result.Choices  = tour_stop_accept_need(aTour, aStop) == tour_accept_need::lines_at_head ? std::vector{ choice::pick_lines, choice::drop } : std::vector{ choice::accept, choice::edit, choice::drop };
				break;
			}
			return result;
		}

		/// The stop at `aIndex` of `aTour`, standing on the lines the
		/// comparison found for it, with what was accepted carried there.
		void stand_at(review_tour& aTour, const std::size_t aIndex, const tour_source_range& aPlace)
		{
			auto&      stop   = aTour.Stops[aIndex];
			const auto before = publication_source(stop);
			const auto head   = tour_current_head(aTour);
			stop.Original     = aPlace;
			stop.Mapped.reset();
			stop.Mapping        = tour_mapping::exact_original;
			stop.ReaffirmedHead = head;
			if (stop.Acceptance && stop.Acceptance->Destination == before) {
				// The author accepted these bytes; they are at other lines.
				auto& accepted       = *stop.Acceptance;
				accepted.Destination = publication_source(stop);
				accepted.Head        = head;
				for (auto& material : accepted.Material) {
					if (!material.Reference) {
						material.Range     = *accepted.Destination;
						material.CheckedAt = head;
						material.Verdict   = tour_material_verdict::unchanged;
					}
				}
			}
		}

		[[nodiscard]] auto restore(const review_tour& aTour, review_tour aCandidate, const tour_stop_id aStop) -> std::optional<tour_command>
		{
			if (validate(aCandidate) != tour_refusal::none || aCandidate == aTour) {
				return std::nullopt;
			}
			return tour_command{ .Draft = aTour.Id, .Owner = aTour.Owner, .ExpectedRevision = aTour.Revision, .Kind = tour_command_kind::restore, .Stop = aStop, .Restore = std::move(aCandidate) };
		}

		[[nodiscard]] auto short_commit(const git_commit_oid& aCommit) -> std::string
		{
			return aCommit.valid() ? std::string{ canonical_hex(aCommit).view().substr(0U, 7U) } : std::string{ };
		}

		[[nodiscard]] auto count_words(const std::size_t aCount, const std::string_view aOne, const std::string_view aMany) -> std::string
		{
			return aCount == 1U ? std::string{ aOne } : std::to_string(aCount) + std::string{ aMany };
		}
	}

	auto plan_tour_head_update(const review_tour& aTour) -> tour_head_update
	{
		auto result    = tour_head_update{ };
		result.Current = tour_current_head(aTour);
		if (aTour.ReadOnly) {
			return result;
		}
		for (std::size_t index = 0U; index < aTour.Stops.size(); ++index) {
			auto       stop   = classify(aTour, aTour.Stops[index], index + 1U);
			const auto source = stop.From;
			if (source && at_earlier_head(aTour, *source, result.Current)) {
				result.Moved = true;
				if (!result.Earlier.valid()) {
					result.Earlier = source->Commit;
				}
			}
			switch (stop.Standing) {
			case tour_stop_standing::current:
				if (stop.To) {
					++result.Carried;
				}
				continue;
			case tour_stop_standing::follows:
				++result.Following;
				if (stop.To && stop.From && (stop.To->FirstLine != stop.From->FirstLine || stop.To->LastLine != stop.From->LastLine || stop.To->Path != stop.From->Path)) {
					++result.Shifted;
				}
				break;
			case tour_stop_standing::changed:
			case tour_stop_standing::gone:       ++result.Deciding; break;
			case tour_stop_standing::uncompared: ++result.Uncompared; break;
			default:                             break;
			}
			result.Stops.push_back(std::move(stop));
		}
		return result;
	}

	auto prepare_tour_follow_head(const review_tour& aTour) -> std::optional<tour_command>
	{
		if (aTour.ReadOnly || validate(aTour) != tour_refusal::none) {
			return std::nullopt;
		}
		auto       candidate = aTour;
		const auto plan      = plan_tour_head_update(aTour);
		auto       first     = tour_stop_id{ };
		for (const auto& stop : plan.Stops) {
			if (stop.Standing != tour_stop_standing::follows) {
				continue;
			}
			const auto found = std::ranges::find(candidate.Stops, stop.Stop, &tour_stop::Id);
			if (found == candidate.Stops.end() || !found->Mapped || found->Remote) {
				continue;
			}
			const auto place = *found->Mapped;
			stand_at(candidate, static_cast<std::size_t>(found - candidate.Stops.begin()), place);
			if (!first.value()) {
				first = stop.Stop;
			}
		}
		return restore(aTour, std::move(candidate), first);
	}

	auto prepare_tour_keep_here(const review_tour& aTour, const tour_stop_id aStop, const std::span<const std::string> aFiles) -> std::optional<tour_command>
	{
		const auto found = std::ranges::find(aTour.Stops, aStop, &tour_stop::Id);
		if (aTour.ReadOnly || validate(aTour) != tour_refusal::none || found == aTour.Stops.end() || (found->Remote && !found->Remote->Own)) {
			return std::nullopt;
		}
		const auto index = static_cast<std::size_t>(found - aTour.Stops.begin());
		if (classify(aTour, *found, index + 1U).Standing != tour_stop_standing::changed || !found->Mapped) {
			return std::nullopt;
		}
		auto  candidate = aTour;
		auto& stop      = candidate.Stops[index];
		// The author's choice of lines: a published stop is published again
		// on them, and its earlier comment keeps its discussion.
		stop.Mapping        = tour_mapping::author_selected;
		stop.ReaffirmedHead = tour_current_head(candidate);
		stop.Preparation    = tour_preparation::editing;
		// The press shows the stop's code at its new place: it accepts the
		// stop there when nothing else is needed for that.
		if (aFiles.size() <= maximum_tour_file_count && tour_stop_accept_need(candidate, stop, aFiles) == tour_accept_need::nothing) {
			stop.Acceptance = accept_tour_stop(candidate, stop, aFiles);
		}
		return restore(aTour, std::move(candidate), aStop);
	}

	auto tour_place_words(const tour_code_destination& aPlace) -> std::string
	{
		auto result = aPlace.Path + ":" + std::to_string(aPlace.FirstLine + 1U);
		if (aPlace.LastLine != aPlace.FirstLine) {
			result += "-" + std::to_string(aPlace.LastLine + 1U);
		}
		return result;
	}

	auto tour_stops_words(const std::span<const std::size_t> aNumbers) -> std::string
	{
		if (aNumbers.empty()) {
			return { };
		}
		auto result = std::string{ aNumbers.size() == 1U ? "Stop " : "Stops " };
		for (std::size_t index = 0U; index < aNumbers.size(); ++index) {
			if (index != 0U) {
				result += index + 1U == aNumbers.size() ? " and " : ", ";
			}
			result += std::to_string(aNumbers[index]);
		}
		return result;
	}

	auto tour_head_update_title(const review_tour& aTour, const tour_head_update& aUpdate) -> std::string
	{
		if (!aUpdate.Moved) {
			return { };
		}
		return aTour.Remote ? "The pull request moved since this tour was published" : "The pull request moved since this tour was written";
	}

	auto tour_head_update_detail(const tour_head_update& aUpdate) -> std::string
	{
		if (!aUpdate.Moved) {
			return { };
		}
		auto result = std::string{ };
		if (aUpdate.Earlier.valid() && aUpdate.Current.valid()) {
			result = "Its stops were placed at " + short_commit(aUpdate.Earlier) + "; the pull request is at " + short_commit(aUpdate.Current) + " now. ";
		}
		if (aUpdate.Uncompared != 0U) {
			return result + "Comparing " + count_words(aUpdate.Uncompared, "1 stop", " stops") + " with the new head\xE2\x80\xA6";
		}
		if (aUpdate.Carried != 0U) {
			result += count_words(aUpdate.Carried, "1 published stop has", " published stops have") + " the same code there and " + (aUpdate.Carried == 1U ? "needs" : "need") + " nothing. ";
		}
		if (aUpdate.Following != 0U) {
			result += count_words(aUpdate.Following, "1 stop has", " stops have") + " the same code there";
			if (aUpdate.Shifted != 0U) {
				result += aUpdate.Shifted == aUpdate.Following ? " on other lines" : ", " + std::to_string(aUpdate.Shifted) + " on other lines";
			}
			result += aUpdate.Following == 1U ? " and moves with one press. " : " and move with one press. ";
		}
		if (aUpdate.Deciding != 0U) {
			result += count_words(aUpdate.Deciding, "1 stop needs", " stops need") + " your decision.";
		} else if (aUpdate.Following == 0U) {
			result += "Nothing is left to decide.";
		}
		while (!result.empty() && result.back() == ' ') {
			result.pop_back();
		}
		return result;
	}

	auto tour_follow_head_words() noexcept -> std::string_view { return "Update tour to the new head"; }

	auto tour_stop_standing_words(const tour_stop_update& aStop) -> std::string
	{
		switch (aStop.Standing) {
		case tour_stop_standing::current:      return "Up to date";
		case tour_stop_standing::follows:      return aStop.From && aStop.To && aStop.From->FirstLine == aStop.To->FirstLine && aStop.From->LastLine == aStop.To->LastLine ? "Same code, same lines" : "Same code, moved";
		case tour_stop_standing::changed:      return "Its code changed in the push";
		case tour_stop_standing::gone:         return "Its lines are no longer in the file";
		case tour_stop_standing::uncompared:   return "Not compared with the new head yet";
		case tour_stop_standing::link_changed: return aStop.Reference.empty() ? std::string{ "Lines its text links to changed" } : aStop.Reference + (aStop.ReferenceGone ? ", which its text links to, is gone" : ", which its text links to, changed");
		case tour_stop_standing::not_accepted: return "Not accepted yet";
		case tour_stop_standing::incomplete:   return "Needs a title, an explanation and lines";
		}
		return { };
	}

	auto tour_stop_move_words(const tour_stop_update& aStop) -> std::string
	{
		if (!aStop.From) {
			return { };
		}
		const auto from = tour_place_words(*aStop.From);
		if (aStop.To) {
			const auto to = tour_place_words(*aStop.To);
			return from == to ? from + ", the same lines at the new head" : from + " \xE2\x86\x92 " + to;
		}
		return aStop.Standing == tour_stop_standing::gone ? from + " \xE2\x86\x92 no longer in the file" : from;
	}

	auto tour_stop_choice_words(const tour_stop_choice aChoice) noexcept -> std::string_view
	{
		switch (aChoice) {
		case tour_stop_choice::keep_here:  return "Keep at its new place";
		case tour_stop_choice::pick_lines: return "Pick new lines";
		case tour_stop_choice::drop:       return "Drop stop";
		case tour_stop_choice::accept:     return "Accept";
		case tour_stop_choice::edit:       return "Edit";
		}
		return { };
	}

	auto tour_stop_keep_words(const tour_stop_update& aStop) noexcept -> std::string_view
	{
		const auto same = aStop.From && aStop.To && aStop.From->Path == aStop.To->Path && aStop.From->FirstLine == aStop.To->FirstLine && aStop.From->LastLine == aStop.To->LastLine;
		return same ? "Keep on these lines" : tour_stop_choice_words(tour_stop_choice::keep_here);
	}

	auto tour_stop_choice_detail(const tour_stop_choice aChoice, const bool aPublished) noexcept -> std::string_view
	{
		switch (aChoice) {
		case tour_stop_choice::keep_here:
			return aPublished ? "Keep this stop on the lines its code moved to. Publishing the update writes it there and links it with its earlier comment, which stays."
							  : "Keep this stop on the lines its code moved to.";
		case tour_stop_choice::pick_lines: return "Opens this stop's file and asks for its new lines there. The stop keeps its words; Cancel leaves it as it is.";
		case tour_stop_choice::drop:
			return aPublished ? "Take this stop out of the tour. Its comment and discussion stay on GitHub. Undo brings it back."
							  : "Take this stop out of the tour. Undo brings it back.";
		case tour_stop_choice::accept: return "Accept this stop as it reads now.";
		case tour_stop_choice::edit:   return "Open this stop to write it.";
		}
		return { };
	}

	auto decide_tour_publish_blockers(const review_tour& aTour) -> tour_publish_blockers
	{
		auto result = tour_publish_blockers{ };
		if (aTour.ReadOnly) {
			result.Tour = "This tour is read-only here: it cannot be published from this window.";
		} else if (validate(aTour) != tour_refusal::none) {
			result.Tour = "This tour cannot be published as it is saved.";
		} else if (aTour.RemoteStale) {
			result.Tour = "The tour on GitHub changed since it was read. Load it again before publishing.";
		} else if (!aTour.Conflicts.empty()) {
			result.Tour = "Edits made on GitHub differ from yours. Choose which to keep before publishing.";
		} else if (aTour.Remote && !aTour.Remote->Own) {
			result.Tour = "Another account published this tour. Only its author can update it.";
		} else if (aTour.Remote && !aTour.IndexBaseline) {
			result.Tour = "The tour's comment on GitHub has not been read yet. Refresh the pull request first.";
		} else if (aTour.Stops.empty()) {
			result.Tour = aTour.Remote ? "Add a stop first: an update needs at least one." : "Add a stop first.";
		} else if (!aTour.Remote && aTour.Stops.size() > 100U) {
			result.Tour = "A tour publishes at most 100 stops.";
		}
		if (!result.Tour.empty()) {
			result.Summary = result.Tour;
			return result;
		}
		const auto plan    = plan_tour_head_update(aTour);
		auto       numbers = std::vector<std::size_t>{ };
		auto       decide = std::size_t{ 0U }, accept = std::size_t{ 0U }, wait = std::size_t{ 0U }, follow = std::size_t{ 0U }, write = std::size_t{ 0U };
		auto       unread = false;
		for (const auto& stop : plan.Stops) {
			auto blocker = tour_publish_blocker{ .Stop = stop.Stop, .Number = stop.Number, .Title = stop.Title, .Standing = stop.Standing };
			switch (stop.Standing) {
			case tour_stop_standing::current: continue;
			case tour_stop_standing::follows:
				// Not on GitHub yet: it is published where it stands, and
				// GitHub takes a new comment at the current head only.
				blocker.Words = "its code is on other lines now. Choose " + std::string{ tour_follow_head_words() } + ".";
				++follow;
				break;
			case tour_stop_standing::changed:
				blocker.Words = "its code changed in the push. Keep it at its new place, pick new lines or drop it.";
				++decide;
				break;
			case tour_stop_standing::gone:
				blocker.Words = "its lines are no longer in the file. Pick new lines or drop it.";
				++decide;
				break;
			case tour_stop_standing::uncompared:
				blocker.Words = "its code is not compared with the new head yet.";
				++wait;
				break;
			case tour_stop_standing::link_changed:
				blocker.Words = tour_stop_standing_words(stop) + ". Accept it as it reads, or edit it.";
				++accept;
				break;
			case tour_stop_standing::not_accepted:
				blocker.Words = "not accepted yet. Accept it.";
				++accept;
				break;
			case tour_stop_standing::incomplete:
				blocker.Words = "it needs a title, an explanation and lines.";
				++write;
				break;
			}
			numbers.push_back(stop.Number);
			result.Stops.push_back(std::move(blocker));
		}
		for (std::size_t index = 0U; index < aTour.Stops.size(); ++index) {
			const auto& stop = aTour.Stops[index];
			if (aTour.Remote && stop.Remote && !needs_tour_destination(stop) && (!stop.Remote->Own || !stop.Baseline) && std::ranges::find(numbers, index + 1U) == numbers.end()) {
				result.Stops.push_back({ .Stop = stop.Id, .Number = index + 1U, .Title = stop.Title, .Standing = tour_stop_standing::current, .Words = !stop.Remote->Own ? "another account published it." : "its comment on GitHub has not been read yet." });
				numbers.push_back(index + 1U);
				++wait;
				unread = true;
			}
		}
		if (result.Stops.empty()) {
			return result;
		}
		std::ranges::sort(result.Stops, { }, &tour_publish_blocker::Number);
		std::ranges::sort(numbers);
		result.First     = result.Stops.front().Stop;
		const auto stops = tour_stops_words(numbers);
		const auto one   = numbers.size() == 1U;
		const auto kinds = static_cast<int>(decide != 0U) + static_cast<int>(accept != 0U) + static_cast<int>(wait != 0U) + static_cast<int>(follow != 0U) + static_cast<int>(write != 0U);
		if (kinds > 1) {
			result.Summary = stops + (one ? " needs" : " need") + " attention first.";
		} else if (decide != 0U) {
			result.Summary = stops + (one ? " needs" : " need") + " a decision first.";
		} else if (accept != 0U) {
			result.Summary = stops + (one ? " is" : " are") + " not accepted yet.";
		} else if (wait != 0U) {
			result.Summary = stops + (unread ? (one ? " is" : " are") + std::string{ " not read from GitHub yet." } : (one ? " is" : " are") + std::string{ " still being compared with the new head." });
		} else if (follow != 0U) {
			result.Summary = stops + (one ? " stands" : " stand") + " at an earlier commit. Choose " + std::string{ tour_follow_head_words() } + " first.";
		} else {
			result.Summary = stops + (one ? " needs" : " need") + " a title, an explanation and lines first.";
		}
		return result;
	}

	auto stable_name(const tour_stop_standing aStanding) noexcept -> std::string_view
	{
		switch (aStanding) {
		case tour_stop_standing::current:      return "current";
		case tour_stop_standing::follows:      return "follows";
		case tour_stop_standing::changed:      return "changed";
		case tour_stop_standing::gone:         return "gone";
		case tour_stop_standing::uncompared:   return "uncompared";
		case tour_stop_standing::link_changed: return "link_changed";
		case tour_stop_standing::not_accepted: return "not_accepted";
		case tour_stop_standing::incomplete:   return "incomplete";
		}
		return "current";
	}

	auto stable_name(const tour_stop_choice aChoice) noexcept -> std::string_view
	{
		switch (aChoice) {
		case tour_stop_choice::keep_here:  return "keep_here";
		case tour_stop_choice::pick_lines: return "pick_lines";
		case tour_stop_choice::drop:       return "drop";
		case tour_stop_choice::accept:     return "accept";
		case tour_stop_choice::edit:       return "edit";
		}
		return "edit";
	}
} // namespace bpr::core
