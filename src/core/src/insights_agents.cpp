#include "bpr/core/insights_agents.hpp"

#include <algorithm>

namespace bpr::core {
	auto insights_agent_feature_name(const insights_agent_feature aFeature) noexcept -> std::string_view
	{
		switch (aFeature) {
		case insights_agent_feature::agent_tab:        return "agent_tab";
		case insights_agent_feature::ai_review:        return "ai_review";
		case insights_agent_feature::explain_file:     return "explain_file";
		case insights_agent_feature::returning:        return "returning";
		case insights_agent_feature::enhance:          return "enhance";
		case insights_agent_feature::suggested_change: return "suggested_change";
		case insights_agent_feature::tour:             return "tour";
		case insights_agent_feature::local_draft:      return "local_draft";
		case insights_agent_feature::local_check:      return "local_check";
		case insights_agent_feature::follow_up:        return "follow_up";
		}
		return "unknown";
	}

	auto insights_agent_feature_label(const insights_agent_feature aFeature) noexcept -> std::string_view
	{
		switch (aFeature) {
		case insights_agent_feature::agent_tab:        return "Agent tab";
		case insights_agent_feature::ai_review:        return "AI review findings";
		case insights_agent_feature::explain_file:     return "Explain this file";
		case insights_agent_feature::returning:        return "What changed and Was this addressed?";
		case insights_agent_feature::enhance:          return "Enhance";
		case insights_agent_feature::suggested_change: return "Suggest the change";
		case insights_agent_feature::tour:             return "Tours";
		case insights_agent_feature::local_draft:      return "Local drafts";
		case insights_agent_feature::local_check:      return "Local draft checks";
		case insights_agent_feature::follow_up:        return "Follow-up chats";
		}
		return "Unknown";
	}

	auto insights_agent_feature_suggests(const insights_agent_feature aFeature) noexcept -> bool
	{
		switch (aFeature) {
		case insights_agent_feature::ai_review:
		case insights_agent_feature::enhance:
		case insights_agent_feature::tour:             return true;
		case insights_agent_feature::agent_tab:
		case insights_agent_feature::explain_file:
		case insights_agent_feature::returning:
		case insights_agent_feature::suggested_change:
		case insights_agent_feature::local_draft:
		case insights_agent_feature::local_check:
		case insights_agent_feature::follow_up:        return false;
		}
		return false;
	}

	namespace {
		auto feature_of_entry(const agent_entry_point aEntryPoint, const std::optional<workshop_operation> aOperation) noexcept -> insights_agent_feature
		{
			switch (aEntryPoint) {
			case agent_entry_point::ask_about_selection:
			case agent_entry_point::ask_about_conversation:
			case agent_entry_point::open_full_agent_session:
			// RFC-BPR-0119. A check question is an Agent tab question.
			case agent_entry_point::ask_about_check:       return insights_agent_feature::agent_tab;
			case agent_entry_point::run_ai_review:         return insights_agent_feature::ai_review;
			case agent_entry_point::analyze_current_file:  return insights_agent_feature::explain_file;
			case agent_entry_point::analyze_latest_upload:
			case agent_entry_point::evaluate_proposed_fix: return insights_agent_feature::returning;
			case agent_entry_point::workshop_comment:
				return aOperation == std::optional{ workshop_operation::suggest_change } ? insights_agent_feature::suggested_change : insights_agent_feature::enhance;
			}
			return insights_agent_feature::agent_tab;
		}
	}

	auto insights_agent_feature_of(const agent_run_path aPath, const std::optional<agent_entry_point> aEntryPoint, const std::optional<workshop_operation> aOperation) noexcept
		-> std::optional<insights_agent_feature>
	{
		switch (aPath) {
		case agent_run_path::agent_tab: return aEntryPoint ? feature_of_entry(*aEntryPoint, aOperation) : insights_agent_feature::agent_tab;
		case agent_run_path::assistance_first_answer:
			return aEntryPoint ? feature_of_entry(*aEntryPoint, aOperation) : insights_agent_feature::local_check;
		case agent_run_path::enhance_writing:
		case agent_run_path::tour_enhance:
		case agent_run_path::review_feedback_hook:          return insights_agent_feature::enhance;
		case agent_run_path::tour_field_draft:
		case agent_run_path::draft_tour_first_draft:
		case agent_run_path::tour_side_chat:
		case agent_run_path::tour_conversation:             return insights_agent_feature::tour;
		case agent_run_path::local_description_first_draft:
		case agent_run_path::local_commit_message:
		case agent_run_path::local_draft_discussion:
		case agent_run_path::self_review_loop:
		case agent_run_path::address_feedback_run:          return insights_agent_feature::local_draft;
		case agent_run_path::follow_up:                     return insights_agent_feature::follow_up;
		case agent_run_path::agent_check:                   return std::nullopt;
		}
		return std::nullopt;
	}

	auto insights_agent_delta(const insights_agent_event& aEvent) noexcept -> insights_agent_counts
	{
		auto       result = insights_agent_counts{ };
		const auto add    = [&result](const insights_agent_metric aMetric, const std::uint64_t aCount = 1U) { result[static_cast<std::size_t>(aMetric)] += aCount; };
		switch (aEvent.Kind) {
		case insights_agent_event_kind::started: add(insights_agent_metric::started); break;
		case insights_agent_event_kind::ended:
			switch (aEvent.Ending) {
			case insights_agent_ending::answered: add(insights_agent_metric::answered); break;
			case insights_agent_ending::failed:   add(insights_agent_metric::failed); break;
			case insights_agent_ending::stopped:  add(insights_agent_metric::stopped); break;
			}
			if (aEvent.Cost) {
				add(insights_agent_metric::spend, std::min(*aEvent.Cost, maximum_agent_cost));
				add(insights_agent_metric::reported);
			} else {
				add(insights_agent_metric::unreported);
			}
			break;
		case insights_agent_event_kind::offered:   add(insights_agent_metric::offered); break;
		case insights_agent_event_kind::kept:      add(insights_agent_metric::kept); break;
		case insights_agent_event_kind::dismissed: add(insights_agent_metric::dismissed); break;
		}
		return result;
	}

	auto insights_agent_admitted(const insights_agent_event& aEvent, const insights_agent_suggestion_seen aSeen) noexcept -> bool
	{
		switch (aEvent.Kind) {
		case insights_agent_event_kind::started:
		case insights_agent_event_kind::ended:     return true;
		case insights_agent_event_kind::offered:   return !aEvent.Identity.empty() && !aSeen.Offered;
		case insights_agent_event_kind::kept:
		case insights_agent_event_kind::dismissed: return !aEvent.Identity.empty() && aSeen.Offered && !aSeen.Decided;
		}
		return false;
	}

	auto insights_agent_neither(const insights_agent_counts& aCounts) noexcept -> std::uint64_t
	{
		const auto offered = aCounts[static_cast<std::size_t>(insights_agent_metric::offered)];
		const auto decided = aCounts[static_cast<std::size_t>(insights_agent_metric::kept)] + aCounts[static_cast<std::size_t>(insights_agent_metric::dismissed)];
		return offered > decided ? offered - decided : 0U;
	}

	auto build_insights_agents(const std::vector<insights_agent_bucket>& aBuckets, const std::int64_t aStartedDay, const std::int64_t aToday) -> insights_agents_snapshot
	{
		auto result       = insights_agents_snapshot{ };
		result.Available  = true;
		result.StartedDay = aStartedDay;
		result.Today      = aToday;
		// Monday of this week, as the Reviews ranges count it.
		const auto monday = aToday - ((aToday + 3) % 7 + 7) % 7;
		for (const auto& bucket : aBuckets) {
			const auto feature = static_cast<std::size_t>(bucket.Feature);
			if (bucket.Day > aToday || feature >= insights_agent_feature_count) {
				continue;
			}
			for (std::size_t metric = 0; metric < bucket.Counts.size(); ++metric) {
				result.Ranges[2][feature][metric] += bucket.Counts[metric];
				if (bucket.Day >= aToday - 29) {
					result.Ranges[1][feature][metric] += bucket.Counts[metric];
				}
				if (bucket.Day >= monday) {
					result.Ranges[0][feature][metric] += bucket.Counts[metric];
				}
			}
		}
		return result;
	}

	auto insights_agents_export(const std::array<insights_agent_counts, insights_agent_feature_count>& aAllTime) -> std::string
	{
		constexpr std::array<std::string_view, static_cast<std::size_t>(insights_agent_metric::count)> names{
			"started", "answered", "failed", "stopped", "spend_nanodollars", "reported", "not_reported", "offered", "kept", "dismissed"
		};
		auto result = std::string{ "{" };
		for (std::size_t feature = 0; feature < insights_agent_feature_count; ++feature) {
			if (feature != 0) {
				result += ',';
			}
			result += '"';
			result += insights_agent_feature_name(static_cast<insights_agent_feature>(feature));
			result += "\":{";
			for (std::size_t metric = 0; metric < names.size(); ++metric) {
				if (metric != 0) {
					result += ',';
				}
				result += '"';
				result += names[metric];
				result += "\":";
				result += std::to_string(aAllTime[feature][metric]);
			}
			result += '}';
		}
		result += '}';
		return result;
	}

	namespace {
		auto hex(const agent_findings_digest& aDigest) -> std::string
		{
			constexpr std::string_view digits = "0123456789abcdef";
			auto                       result = std::string{ };
			result.reserve(aDigest.size() * 2U);
			for (const auto byte : aDigest) {
				result += digits[byte >> 4U];
				result += digits[byte & 15U];
			}
			return result;
		}
		auto suggestion(const insights_agent_event_kind aKind, const insights_agent_feature aFeature, std::string aIdentity) -> insights_agent_event
		{
			return insights_agent_event{ .Kind = aKind, .Feature = aFeature, .Identity = std::move(aIdentity) };
		}
		auto card_identity(const agent_findings_digest& aFindings, const std::uint32_t aOrdinal, const std::string_view aScope) -> std::string
		{
			return std::string{ aScope } + "/card/" + hex(aFindings) + "/" + std::to_string(aOrdinal);
		}
	}

	auto insights_finding_card_event(const agent_finding_card_record& aRecord, const std::string_view aScope) -> std::optional<insights_agent_event>
	{
		switch (aRecord.State) {
		case agent_finding_card_disposition::drafted:
		case agent_finding_card_disposition::noted:
			return suggestion(insights_agent_event_kind::kept, insights_agent_feature::ai_review, card_identity(aRecord.Findings, aRecord.Ordinal, aScope));
		case agent_finding_card_disposition::dismissed:
			return suggestion(insights_agent_event_kind::dismissed, insights_agent_feature::ai_review, card_identity(aRecord.Findings, aRecord.Ordinal, aScope));
		case agent_finding_card_disposition::open:
		case agent_finding_card_disposition::refused: return std::nullopt;
		}
		return std::nullopt;
	}

	auto insights_finding_cards_offered(const agent_findings_digest& aFindings, const std::size_t aCards, const std::string_view aScope) -> std::vector<insights_agent_event>
	{
		auto result = std::vector<insights_agent_event>{ };
		result.reserve(aCards);
		for (std::size_t ordinal = 0; ordinal < aCards; ++ordinal) {
			result.push_back(suggestion(insights_agent_event_kind::offered, insights_agent_feature::ai_review, card_identity(aFindings, static_cast<std::uint32_t>(ordinal), aScope)));
		}
		return result;
	}

	namespace {
		auto proposal_feature(const tour_agent_session& aSession, const tour_proposal_item& aItem) noexcept -> insights_agent_feature
		{
			const auto* run = find_tour_run(aSession, aItem.Run);
			return run != nullptr && run->Request == tour_agent_request::rewrite ? insights_agent_feature::enhance : insights_agent_feature::tour;
		}
		auto proposal_identity(const tour_proposal_item& aItem, const std::string_view aScope) -> std::string
		{
			return std::string{ aScope } + "/tour/" + std::to_string(aItem.Run.value()) + "/" + std::to_string(aItem.Ordinal);
		}
		auto same_item(const tour_proposal_item& aLeft, const tour_proposal_item& aRight) noexcept -> bool
		{
			return aLeft.Run == aRight.Run && aLeft.Ordinal == aRight.Ordinal;
		}
	}

	auto insights_tour_proposal_events(const tour_agent_session& aSession, const std::optional<tour_proposal>& aBefore, const std::optional<tour_proposal>& aAfter, const std::string_view aScope)
		-> std::vector<insights_agent_event>
	{
		auto result = std::vector<insights_agent_event>{ };
		if (!aAfter) {
			return result;
		}
		for (const auto& item : aAfter->Items) {
			if (item.Ordinal == 0U) {
				continue;
			}
			const auto* before = static_cast<const tour_proposal_item*>(nullptr);
			if (aBefore) {
				const auto found = std::ranges::find_if(aBefore->Items, [&item](const tour_proposal_item& aItem) { return same_item(aItem, item); });
				before           = found == aBefore->Items.end() ? nullptr : &*found;
			}
			const auto feature  = proposal_feature(aSession, item);
			auto       identity = proposal_identity(item, aScope);
			// A part the core refused on arrival was never offered to keep.
			if (before == nullptr && item.Decision == tour_proposal_decision::pending) {
				result.push_back(suggestion(insights_agent_event_kind::offered, feature, identity));
			}
			const auto pendingBefore = before != nullptr && before->Decision == tour_proposal_decision::pending;
			if (pendingBefore && item.Decision == tour_proposal_decision::accepted) {
				result.push_back(suggestion(insights_agent_event_kind::kept, feature, std::move(identity)));
			} else if (pendingBefore && item.Decision == tour_proposal_decision::discarded) {
				result.push_back(suggestion(insights_agent_event_kind::dismissed, feature, std::move(identity)));
			}
		}
		return result;
	}
}
