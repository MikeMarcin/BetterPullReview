#include "bpr/core/review_tour_reconciliation.hpp"
#include "bpr/core/review_tour_revision.hpp"
#include "bpr/core/review_tour_update.hpp"
#include <algorithm>
namespace bpr::core {
	namespace {
		auto difference(std::string_view aBase, std::string_view aValue) -> tour_text_edit
		{
			std::size_t prefix = 0, suffix = 0;
			while (prefix < std::min(aBase.size(), aValue.size()) && aBase[prefix] == aValue[prefix]) {
				++prefix;
			}
			while (suffix < std::min(aBase.size(), aValue.size()) - prefix && aBase[aBase.size() - suffix - 1] == aValue[aValue.size() - suffix - 1]) {
				++suffix;
			}
			// Never cut a multi-byte code point at the common prefix/suffix.
			while (prefix && prefix < aBase.size() && (static_cast<unsigned char>(aBase[prefix]) & 0xc0U) == 0x80U) {
				--prefix;
			}
			while (suffix && (static_cast<unsigned char>(aBase[aBase.size() - suffix]) & 0xc0U) == 0x80U) {
				--suffix;
			}
			return { { prefix, aBase.size() - suffix }, std::string{ aBase.substr(prefix, aBase.size() - prefix - suffix) }, std::string{ aValue.substr(prefix, aValue.size() - prefix - suffix) } };
		}
		auto route(const review_tour& aTour) -> std::vector<std::string>
		{
			std::vector<std::string> result;
			result.reserve(aTour.Stops.size());
			for (const auto& stop : aTour.Stops) {
				result.push_back(stop.Remote ? stop.Remote->WebUrl : "local stop " + std::to_string(stop.Id.value()));
			}
			return result;
		}
		auto baseline_route(const tour_field_baseline& aBaseline) -> std::vector<std::string>
		{
			const auto               map = map_tour_markdown(aBaseline.Raw);
			std::vector<std::string> result;
			for (const auto& list : map.Lists) {
				if ((aBaseline.SourceSpan && list.Source == tour_text_span{ aBaseline.SourceSpan->first, aBaseline.SourceSpan->second }) || (!aBaseline.SourceSpan && map.Lists.size() == 1)) {
					for (const auto& entry : list.Entries) {
						result.push_back(tour_link_identity(entry.Destination));
					}
					return result;
				}
			}
			return { };
		}
		auto route_text(const review_tour& aTour) -> std::string
		{
			std::string result;
			for (const auto& stop : aTour.Stops) {
				result += stop.Title + " — " + (stop.Remote ? stop.Remote->WebUrl : "unpublished stop") + "\n";
			}
			return result;
		}
		void accept_stop_body(tour_stop& aStop, const std::string& aBody, const tour_field_baseline& aObservation)
		{
			const auto previousBody = aStop.Body, previousTitle = aStop.Title;
			const auto mapping = map_tour_stop(aBody);
			aStop.Body         = mapping.Narrative ? aBody.substr(mapping.Narrative->Begin, mapping.Narrative->End - mapping.Narrative->Begin) : aBody;
			if (mapping.Heading && mapping.Title != tour_markdown_label(aStop.Title)) {
				aStop.Title = mapping.Title;
			}
			if (aStop.Suggestion && (aStop.Body != previousBody || aStop.Title != previousTitle)) {
				aStop.Preparation = tour_preparation::editing;
			}
			aStop.Baseline            = aObservation;
			const auto observed       = map_tour_stop(aObservation.Raw);
			aStop.Baseline->DraftText = observed.Narrative ? aObservation.Raw.substr(observed.Narrative->Begin, observed.Narrative->End - observed.Narrative->Begin) : aObservation.Raw;
		}
		void reconcile_stop(review_tour& aResult, tour_stop& aLocal, const tour_stop& aRemote)
		{
			if (!aLocal.Baseline || !aRemote.Baseline || !aLocal.Remote || !aRemote.Remote || aLocal.Remote->Entity != aRemote.Remote->Entity) {
				aResult.RemoteStale = true;
				return;
			}
			if (aLocal.Baseline->Raw == aRemote.Baseline->Raw) {
				aLocal.Remote->Resolved = aRemote.Remote->Resolved;
				aLocal.Remote->Outdated = aRemote.Remote->Outdated;
				return;
			}
			const auto proposed = propose_tour_stop_text(aLocal);
			if (!proposed) {
				aResult.RemoteStale = true;
				return;
			}
			const auto merged = merge_tour_text(aLocal.Baseline->Raw, *proposed, aRemote.Baseline->Raw);
			if (merged) {
				accept_stop_body(aLocal, *merged, *aRemote.Baseline);
			} else {
				aResult.Conflicts.push_back({ tour_conflict_field::stop, aLocal.Id, aLocal.Baseline->Raw, *proposed, aRemote.Baseline->Raw, *aRemote.Baseline });
			}
			aLocal.Remote->Resolved = aRemote.Remote->Resolved;
			aLocal.Remote->Outdated = aRemote.Remote->Outdated;
		}
	}
	auto merge_tour_text(std::string_view aBase, std::string_view aLocal, std::string_view aRemote) -> std::optional<std::string>
	{
		if (aBase.size() > maximum_tour_field_bytes || aLocal.size() > maximum_tour_field_bytes || aRemote.size() > maximum_tour_field_bytes) {
			return { };
		}
		if (aLocal == aBase || aLocal == aRemote) {
			return std::string{ aRemote };
		}
		if (aRemote == aBase) {
			return std::string{ aLocal };
		}
		const auto local = difference(aBase, aLocal), remote = difference(aBase, aRemote);
		if (local.Span.Begin == remote.Span.Begin || !(local.Span.End <= remote.Span.Begin || remote.Span.End <= local.Span.Begin)) {
			return { };
		}
		return edit_tour_markdown(aBase, std::vector{ local, remote });
	}
	auto reconcile_tour(const review_tour& aLocal, const review_tour& aRemote) -> review_tour
	{
		auto result = aLocal;
		if (validate(aLocal) != tour_refusal::none || validate(aRemote) != tour_refusal::none || !aLocal.Remote || !aRemote.Remote || aLocal.Owner != aRemote.Owner || aLocal.Remote->Entity != aRemote.Remote->Entity || !aLocal.IndexBaseline || !aRemote.IndexBaseline) {
			return result;
		}
		if (aRemote.ReadOnly || !aLocal.Conflicts.empty()) {
			result.RemoteStale  = true;
			result.ImportNotice = "Partial or unresolved website observation. Retained text is stale; resolve the saved versions and refresh.";
			return result;
		}
		const auto changes = observed_tour_changes(aLocal, aRemote);
		if (!changes.empty()) {
			result.HasPriorObservation = true;
			result.ObservedChanges     = changes;
		}
		result.RemoteStale  = false;
		result.ImportNotice = aRemote.ImportNotice;
		for (auto& stop : result.Stops) {
			if (!stop.Remote) {
				continue;
			}
			const auto remote = std::ranges::find_if(aRemote.Stops, [&](const auto& aValue) { return aValue.Remote && aValue.Remote->Entity == stop.Remote->Entity; });
			if (remote != aRemote.Stops.end()) {
				reconcile_stop(result, stop, *remote);
			}
		}
		const auto before = baseline_route(*aLocal.IndexBaseline), local = route(aLocal), remote = route(aRemote);
		if (remote != before && remote != local && local != before) {
			result.Conflicts.push_back({ tour_conflict_field::route, { }, aLocal.IndexBaseline->Raw, route_text(aLocal), aRemote.IndexBaseline->Raw, *aRemote.IndexBaseline });
			result.IncomingRoute = aRemote.Stops;
		} else {
			if (local == before && remote != before) {
				std::vector<tour_stop> stops;
				for (auto stop : aRemote.Stops) {
					const auto existing = std::ranges::find_if(result.Stops, [&](const auto& aValue) { return aValue.Remote && stop.Remote && aValue.Remote->Entity == stop.Remote->Entity; });
					if (existing != result.Stops.end()) {
						stop = *existing;
					} else {
						stop.Id = tour_stop_id{ ++result.LastStopId };
					}
					stops.push_back(std::move(stop));
				}
				const bool lostEdit = std::ranges::any_of(result.Stops, [&](const auto& aStop) { return aStop.Remote && aStop.Baseline && std::ranges::find(remote, aStop.Remote->WebUrl) == remote.end() && propose_tour_stop_text(aStop) != std::optional{ aStop.Baseline->Raw }; });
				if (lostEdit) {
					result.Conflicts.push_back({ tour_conflict_field::route, { }, aLocal.IndexBaseline->Raw, route_text(aLocal), aRemote.IndexBaseline->Raw, *aRemote.IndexBaseline });
					result.IncomingRoute = aRemote.Stops;
				} else {
					result.Stops = std::move(stops);
				}
			}
			if (std::ranges::none_of(result.Conflicts, [](const auto& aConflict) { return aConflict.Field == tour_conflict_field::route; })) {
				if (result.IndexBaseline->Raw != aRemote.IndexBaseline->Raw) {
					result.IndexBaseline = aRemote.IndexBaseline;
				}
			}
		}
		if (validate(result) != tour_refusal::none) {
			result              = aLocal;
			result.RemoteStale  = true;
			result.ImportNotice = "Website reconciliation exceeds the retained text limit; local work is preserved.";
		}
		return result;
	}
	auto resolve_tour_conflict(const review_tour& aTour, std::size_t aIndex, bool aUseRemote) -> std::optional<review_tour>
	{
		if (aIndex >= aTour.Conflicts.size()) {
			return { };
		}
		auto       result   = aTour;
		const auto conflict = result.Conflicts[aIndex];

		switch (conflict.Field) {
		case tour_conflict_field::stop: {
			const auto stop = std::ranges::find(result.Stops, conflict.Stop, &tour_stop::Id);
			if (stop == result.Stops.end()) {
				return { };
			}
			const auto chosen = aUseRemote ? std::optional{ conflict.Remote } : propose_tour_stop_text(*stop);
			if (!chosen) {
				return { };
			}
			accept_stop_body(*stop, *chosen, conflict.Observation);
			break;
		}
		case tour_conflict_field::route:
			if (aUseRemote) {
				for (auto& stop : result.IncomingRoute) {
					const auto old = std::ranges::find_if(result.Stops, [&](const auto& aValue) { return aValue.Remote && stop.Remote && aValue.Remote->Entity == stop.Remote->Entity; });
					if (old == result.Stops.end()) {
						stop.Id = tour_stop_id{ ++result.LastStopId };
					} else {
						stop = *old;
					}
				}
				result.Stops = std::move(result.IncomingRoute);
			}
			result.IncomingRoute.clear();
			result.IndexBaseline = conflict.Observation;
			break;
		}
		result.Conflicts.erase(result.Conflicts.begin() + static_cast<std::ptrdiff_t>(aIndex));
		if (validate(result) != tour_refusal::none) {
			return { };
		}
		return result;
	}
	auto fence_tour_publication(const std::optional<tour_publication_fence>& aPrior, const tour_owner& aOwner, const request_generation aIssued) -> tour_publication_fence
	{
		if (aPrior && aPrior->Owner == aOwner && aPrior->Through.value() > aIssued.value()) {
			return *aPrior;
		}
		return { aOwner, aIssued };
	}
	auto decide_tour_read(const std::optional<tour_publication_fence>& aFence, const tour_owner& aOwner, const request_generation aRead) noexcept -> tour_read_standing
	{
		return aFence && aFence->Owner == aOwner && aRead.value() <= aFence->Through.value() ? tour_read_standing::stale : tour_read_standing::current;
	}
}
