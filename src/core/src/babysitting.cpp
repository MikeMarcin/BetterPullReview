#include "bpr/core/babysitting.hpp"

#include <algorithm>
#include <iterator>
#include <string>
#include <tuple>
#include <utility>

namespace bpr::core {
	namespace {
		[[nodiscard]] auto counts_as_required(const babysat_check& aCheck) noexcept -> bool { return aCheck.Required.value_or(true); }

		[[nodiscard]] auto unfinished(const babysat_check_conclusion aConclusion) noexcept -> bool
		{
			return aConclusion == babysat_check_conclusion::pending || aConclusion == babysat_check_conclusion::running;
		}

		[[nodiscard]] auto settled_well(const babysat_check_conclusion aConclusion) noexcept -> bool
		{
			return aConclusion == babysat_check_conclusion::passed || aConclusion == babysat_check_conclusion::skipped;
		}

		[[nodiscard]] auto also_on_base(const babysat_check& aCheck) noexcept -> bool
		{
			return aCheck.OnBase.has_value() && babysat_check_failed(*aCheck.OnBase);
		}

		[[nodiscard]] auto raise_reason(const babysat_reason aReason) noexcept -> bool
		{
			switch (aReason) {
			case babysat_reason::failing:
			case babysat_reason::did_not_finish:
			case babysat_reason::failing_last_in_way:
			case babysat_reason::conflicts:
			case babysat_reason::must_merge_base:
			case babysat_reason::returned:
			case babysat_reason::ready:
			case babysat_reason::still_waiting:
			case babysat_reason::not_watched:         return true;
			default:                                  return false;
			}
		}

		[[nodiscard]] auto check_reason(const babysat_reason aReason) noexcept -> bool
		{
			return aReason == babysat_reason::failing || aReason == babysat_reason::did_not_finish || aReason == babysat_reason::failing_last_in_way
				|| aReason == babysat_reason::failing_also_on_base || aReason == babysat_reason::optional_check_failed;
		}

		[[nodiscard]] auto find_check(const std::vector<babysat_check>& aChecks, const std::string& aName) noexcept -> const babysat_check*
		{
			const auto found = std::ranges::find(aChecks, aName, &babysat_check::Name);
			return found == aChecks.end() ? nullptr : &*found;
		}

		[[nodiscard]] auto contains(const std::vector<babysat_condition>& aConditions, const babysat_condition& aCondition) -> bool
		{
			return std::ranges::binary_search(aConditions, aCondition);
		}

		/// What the read's checks, reviews and merge state say, once.
		struct read_summary
		{
			std::vector<std::string> RequiredFailing, AlsoOnBase, OptionalFailed;
			std::size_t              Unfinished = 0U, RequiredUnfinished = 0U, Required = 0U;
			bool                     Approved = false, Awaiting = false, Conflicts = false, Behind = false, Mergeable = false;
		};

		[[nodiscard]] auto summarize(const babysat_read& aRead) -> read_summary
		{
			auto summary = read_summary{ };
			for (const auto& check : aRead.Checks) {
				const auto required = counts_as_required(check);
				summary.Required += required ? 1U : 0U;
				if (unfinished(check.Conclusion)) {
					++summary.Unfinished;
					summary.RequiredUnfinished += required ? 1U : 0U;
				} else if (babysat_check_failed(check.Conclusion)) {
					auto& into = !required ? summary.OptionalFailed : also_on_base(check) ? summary.AlsoOnBase
																						  : summary.RequiredFailing;
					into.push_back(check.Name);
				}
			}
			summary.Approved                = aRead.Decision == std::optional{ queue_review_decision::approved };
			summary.Awaiting                = aRead.AwaitingReply.value_or(0U) > 0U || aRead.Decision == std::optional{ queue_review_decision::changes_requested };
			summary.Conflicts               = aRead.Merge == queue_merge_state::conflicts;
			summary.Behind                  = aRead.Merge == queue_merge_state::behind;
			const auto onlyOptionalFailures = summary.RequiredFailing.empty() && summary.AlsoOnBase.empty();
			summary.Mergeable               = aRead.Merge == queue_merge_state::clean || aRead.Merge == queue_merge_state::hooks
				|| (aRead.Merge == queue_merge_state::unstable && onlyOptionalFailures);
			return summary;
		}

		/// Approved, nothing asked of me, and no required check failing or
		/// unfinished: what "nothing else is in the way" means.
		[[nodiscard]] auto otherwise_clear(const read_summary& aSummary) noexcept -> bool
		{
			return aSummary.Approved && !aSummary.Awaiting && aSummary.RequiredFailing.empty() && aSummary.RequiredUnfinished == 0U;
		}

		/// The conditions of the table that the read holds, sorted.
		[[nodiscard]] auto conditions_of(const babysat_read& aRead, const read_summary& aSummary, const babysat_options& aOptions) -> std::vector<babysat_condition>
		{
			auto conditions = std::vector<babysat_condition>{ };
			auto add        = [&conditions](const babysat_reason aReason, std::string aSubject = { }) {
				conditions.push_back({ .Reason = aReason, .Subject = std::move(aSubject) });
			};
			for (const auto& check : aRead.Checks) {
				if (!babysat_check_failed(check.Conclusion)) {
					continue;
				}
				if (!counts_as_required(check)) {
					add(babysat_reason::optional_check_failed, check.Name);
				} else if (also_on_base(check)) {
					const auto lastInWay = otherwise_clear(aSummary) && !aSummary.Conflicts && !aSummary.Behind && aRead.Merge != queue_merge_state::unknown;
					add(lastInWay ? babysat_reason::failing_last_in_way : babysat_reason::failing_also_on_base, check.Name);
				} else {
					add(check.Conclusion == babysat_check_conclusion::failed ? babysat_reason::failing : babysat_reason::did_not_finish, check.Name);
				}
			}
			if (aSummary.Unfinished > 0U) {
				add(babysat_reason::checks_running);
			}
			if (aSummary.Required > 0U && aSummary.RequiredFailing.empty() && aSummary.AlsoOnBase.empty() && aSummary.RequiredUnfinished == 0U) {
				add(babysat_reason::required_checks_passed);
			}
			if (aSummary.Conflicts) {
				add(babysat_reason::conflicts);
			}
			if (aSummary.Behind) {
				add(otherwise_clear(aSummary) && aSummary.AlsoOnBase.empty() ? babysat_reason::must_merge_base : babysat_reason::behind);
			}
			const auto ready = otherwise_clear(aSummary) && aSummary.AlsoOnBase.empty() && aSummary.Mergeable;
			if (ready && aRead.AutoMerge) {
				add(babysat_reason::ready_with_auto_merge);
			} else if (ready && aOptions.RaiseReady) {
				add(babysat_reason::ready);
			}
			std::ranges::sort(conditions);
			return conditions;
		}

		[[nodiscard]] auto event_for(const babysat_condition& aCondition, const babysat_read& aRead, const read_summary& aSummary) -> babysat_event
		{
			auto event = babysat_event{ .Decision = raise_reason(aCondition.Reason) ? babysat_decision::raise : babysat_decision::quiet, .Reason = aCondition.Reason };
			if (!aCondition.Subject.empty()) {
				event.Names.push_back(aCondition.Subject);
			}
			if (aCondition.Reason == babysat_reason::checks_running) {
				event.Count = aSummary.Unfinished;
			} else if (aCondition.Reason == babysat_reason::behind || aCondition.Reason == babysat_reason::must_merge_base
					   || aCondition.Reason == babysat_reason::conflicts) {
				event.Names.push_back(aRead.Base);
			}
			return event;
		}

		/// Rows of the table about checks, conflicts, the base and Ready:
		/// what newly holds is decided once; a raise that stops holding on
		/// the same head is withdrawn, and a failed check that passes on a
		/// second run says so.
		void decide_conditions(babysat_memory& aMemory, const babysat_read& aRead, const read_summary& aSummary, const babysat_options& aOptions, const bool aSameHead,
							   std::vector<babysat_event>& aEvents)
		{
			auto current = conditions_of(aRead, aSummary, aOptions);
			// What was remembered about checks starts again for a new head.
			auto remembered = aMemory.Conditions;
			if (!aSameHead) {
				std::erase_if(remembered, [](const babysat_condition& aCondition) { return check_reason(aCondition.Reason); });
			}
			auto carried = std::vector<babysat_condition>{ };
			for (const auto& previous : remembered) {
				if (contains(current, previous)) {
					continue;
				}
				const auto* check = previous.Subject.empty() ? nullptr : find_check(aRead.Checks, previous.Subject);
				if (check != nullptr && raise_reason(previous.Reason) && unfinished(check->Conclusion)) {
					// Rerunning: the raise stands until the check concludes.
					carried.push_back(previous);
					continue;
				}
				if (check != nullptr && settled_well(check->Conclusion) && check_reason(previous.Reason)) {
					aEvents.push_back({ .Decision = babysat_decision::quiet, .Reason = babysat_reason::check_recovered, .Names = { previous.Subject } });
				}
				if (raise_reason(previous.Reason)) {
					aEvents.push_back({ .Decision = babysat_decision::withdrawn, .Reason = previous.Reason, .Names = previous.Subject.empty() ? std::vector<std::string>{ } : std::vector{ previous.Subject } });
				}
			}
			for (const auto& condition : current) {
				if (!contains(remembered, condition)) {
					aEvents.push_back(event_for(condition, aRead, aSummary));
				}
			}
			current.insert(current.end(), carried.begin(), carried.end());
			std::ranges::sort(current);
			aMemory.Conditions = std::move(current);
		}

		[[nodiscard]] auto distinct_logins(const std::vector<const babysat_activity*>& aActivity) -> std::vector<std::string>
		{
			auto logins = std::vector<std::string>{ };
			for (const auto* activity : aActivity) {
				if (std::ranges::find(logins, activity->Login) == logins.end()) {
					logins.push_back(activity->Login);
				}
			}
			return logins;
		}

		/// Reviews and comments: a round of them by someone else raises
		/// Returned once when it leaves the pull request mine to answer;
		/// approvals, my own comments and bots' comments outside a review
		/// conversation are quiet.
		void decide_activity(babysat_memory& aMemory, const babysat_read& aRead, const read_summary& aSummary, std::vector<babysat_event>& aEvents)
		{
			auto approvals = std::vector<const babysat_activity*>{ };
			auto feedback  = std::vector<const babysat_activity*>{ };
			auto bots      = std::uint64_t{ 0U };
			auto fresh     = std::vector<const babysat_activity*>{ };
			for (const auto& activity : aRead.Activity) {
				if (!std::ranges::binary_search(aMemory.SeenActivity, activity.Id)) {
					fresh.push_back(&activity);
				}
			}
			std::ranges::sort(fresh, [](const auto* aLeft, const auto* aRight) { return std::tie(aLeft->At, aLeft->Id) < std::tie(aRight->At, aRight->Id); });
			for (const auto* activity : fresh) {
				if (activity->Mine || activity->Kind == babysat_activity_kind::dismissal) {
					continue;
				}
				if (activity->Bot && activity->Kind == babysat_activity_kind::comment) {
					++bots;
					continue;
				}
				if (!aMemory.RoundLastAt.has_value() || activity->At - *aMemory.RoundLastAt > babysat_round_quiet_seconds) {
					aMemory.RoundRaised = false;
				}
				aMemory.RoundLastAt = std::max(aMemory.RoundLastAt.value_or(activity->At), activity->At);
				(activity->Kind == babysat_activity_kind::approval ? approvals : feedback).push_back(activity);
			}
			if (!approvals.empty()) {
				aEvents.push_back({ .Decision = babysat_decision::quiet, .Reason = babysat_reason::approved, .Names = distinct_logins(approvals), .Count = approvals.size() });
			}
			if (!feedback.empty()) {
				const auto raise    = aSummary.Awaiting && !aMemory.RoundRaised;
				aMemory.RoundRaised = aMemory.RoundRaised || raise;
				aEvents.push_back({ .Decision = raise ? babysat_decision::raise : babysat_decision::quiet,
									.Reason   = raise ? babysat_reason::returned : babysat_reason::comments,
									.Names    = distinct_logins(feedback),
									.Count    = feedback.size() });
			}
			if (bots > 0U) {
				aEvents.push_back({ .Decision = babysat_decision::quiet, .Reason = babysat_reason::bot_comments, .Count = bots });
			}
		}

		[[nodiscard]] auto latest_movement(const babysat_memory& aMemory, const babysat_read& aRead) noexcept -> std::optional<std::int64_t>
		{
			auto latest = aMemory.LastMovementAt;
			auto take   = [&latest](const std::int64_t aAt) { latest = std::max(latest.value_or(aAt), aAt); };
			if (aRead.HeadPushedAt) {
				take(*aRead.HeadPushedAt);
			}
			for (const auto& activity : aRead.Activity) {
				take(activity.At);
			}
			return latest;
		}

		/// Reviewers awaited past the wait with no review, comment or push
		/// raise Still waiting once per wait.
		void decide_wait(babysat_memory& aMemory, const babysat_read& aRead, const babysat_options& aOptions, const std::int64_t aNow, const bool aReport, std::vector<babysat_event>& aEvents)
		{
			aMemory.LastMovementAt = latest_movement(aMemory, aRead);
			if (aRead.AwaitedReviewers.empty() || !aMemory.LastMovementAt || aNow - *aMemory.LastMovementAt < aOptions.WaitSeconds
				|| aMemory.WaitDecidedFor == aMemory.LastMovementAt) {
				return;
			}
			aMemory.WaitDecidedFor = aMemory.LastMovementAt;
			if (aReport) {
				aEvents.push_back({ .Decision = aOptions.RaiseStillWaiting ? babysat_decision::raise : babysat_decision::quiet,
									.Reason   = aOptions.RaiseStillWaiting ? babysat_reason::still_waiting : babysat_reason::waiting,
									.Names    = aRead.AwaitedReviewers,
									.Count    = static_cast<std::uint64_t>(aNow - *aMemory.LastMovementAt) });
			}
		}

		[[nodiscard]] auto remembered_activity(const babysat_read& aRead) -> std::vector<std::string>
		{
			auto ids = std::vector<std::string>{ };
			ids.reserve(aRead.Activity.size());
			std::ranges::transform(aRead.Activity, std::back_inserter(ids), &babysat_activity::Id);
			std::ranges::sort(ids);
			ids.erase(std::ranges::unique(ids).begin(), ids.end());
			return ids;
		}

		[[nodiscard]] auto decide_failure(babysat_memory aMemory, const babysat_observation& aObservation) -> babysat_step
		{
			auto step = babysat_step{ };
			if (aObservation.Failure == babysat_read_failure::no_access) {
				step.End = babysat_end::lost_access;
				step.Events.push_back({ .Decision = babysat_decision::ended, .Reason = babysat_reason::lost_access });
				step.Memory = std::move(aMemory);
				return step;
			}
			if (!aMemory.UnreadableSince) {
				aMemory.UnreadableSince = aObservation.At;
				step.Events.push_back({ .Decision = babysat_decision::quiet, .Reason = babysat_reason::read_failed, .Count = static_cast<std::uint64_t>(aObservation.Failure) });
			}
			if (!aMemory.NotWatchedRaised && aObservation.At - *aMemory.UnreadableSince >= babysat_unreadable_raise_seconds) {
				aMemory.NotWatchedRaised = true;
				step.Events.push_back({ .Decision = babysat_decision::raise, .Reason = babysat_reason::not_watched, .Count = static_cast<std::uint64_t>(aObservation.Failure) });
			}
			step.Memory = std::move(aMemory);
			return step;
		}

		[[nodiscard]] auto joined(const std::vector<std::string>& aNames) -> std::string
		{
			auto text = std::string{ };
			for (std::size_t index = 0U; index < aNames.size(); ++index) {
				if (index > 0U) {
					text += index + 1U == aNames.size() ? " and " : ", ";
				}
				text += aNames[index];
			}
			return text;
		}

		[[nodiscard]] auto duration_text(const std::uint64_t aSeconds) -> std::string
		{
			const auto minutes = aSeconds / 60U;
			const auto hours   = minutes / 60U;
			const auto days    = hours / 24U;
			if (days > 0U) {
				return std::to_string(days) + " d " + std::to_string(hours % 24U) + " h";
			}
			if (hours > 0U) {
				return std::to_string(hours) + " h " + std::to_string(minutes % 60U) + " min";
			}
			return std::to_string(minutes) + " min";
		}

		[[nodiscard]] auto plural(const std::uint64_t aCount, const std::string_view aOne, const std::string_view aMany) -> std::string
		{
			return std::to_string(aCount) + " " + std::string(aCount == 1U ? aOne : aMany);
		}

		[[nodiscard]] auto failure_text(const std::uint64_t aFailure) -> std::string_view
		{
			return aFailure == static_cast<std::uint64_t>(babysat_read_failure::rate_limited) ? "the rate limit is spent" : "GitHub could not be reached";
		}

		[[nodiscard]] auto find_active(babysitting_state& aState, const pull_request_ref& aRef) noexcept -> babysat_pull_request*
		{
			const auto found = std::ranges::find_if(aState.PullRequests, [&aRef](const babysat_pull_request& aPullRequest) { return aPullRequest.Ref == aRef && !aPullRequest.EndedAt; });
			return found == aState.PullRequests.end() ? nullptr : &*found;
		}

		[[nodiscard]] auto log_kind(const babysat_decision aDecision) noexcept -> babysat_log_kind
		{
			switch (aDecision) {
			case babysat_decision::quiet:     return babysat_log_kind::quiet;
			case babysat_decision::raise:     return babysat_log_kind::raise;
			case babysat_decision::withdrawn: return babysat_log_kind::withdrawn;
			case babysat_decision::ended:     break;
			}
			return babysat_log_kind::lifecycle;
		}

		void log_lifecycle(babysat_pull_request& aPullRequest, const babysat_reason aReason, const std::int64_t aAt)
		{
			const auto entry = babysat_log_entry{ .At = aAt, .Kind = babysat_log_kind::lifecycle, .Reason = aReason, .Text = babysat_text({ .Decision = babysat_decision::quiet, .Reason = aReason }, aPullRequest.Base) };
			append_babysat_log(aPullRequest.Log, std::span{ &entry, 1U });
		}
	} // namespace

	auto name(const babysat_reason aReason) noexcept -> std::string_view
	{
		switch (aReason) {
		case babysat_reason::started:                return "started";
		case babysat_reason::stopped:                return "stopped";
		case babysat_reason::paused:                 return "paused";
		case babysat_reason::resumed:                return "resumed";
		case babysat_reason::first_read:             return "first_read";
		case babysat_reason::checks_running:         return "checks_running";
		case babysat_reason::required_checks_passed: return "required_checks_passed";
		case babysat_reason::optional_check_failed:  return "optional_check_failed";
		case babysat_reason::failing_also_on_base:   return "failing_also_on_base";
		case babysat_reason::check_recovered:        return "check_recovered";
		case babysat_reason::new_head:               return "new_head";
		case babysat_reason::behind:                 return "behind";
		case babysat_reason::approved:               return "approved";
		case babysat_reason::comments:               return "comments";
		case babysat_reason::bot_comments:           return "bot_comments";
		case babysat_reason::ready_with_auto_merge:  return "ready_with_auto_merge";
		case babysat_reason::read_failed:            return "read_failed";
		case babysat_reason::read_again:             return "read_again";
		case babysat_reason::unwatched:              return "unwatched";
		case babysat_reason::waiting:                return "waiting";
		case babysat_reason::failing:                return "failing";
		case babysat_reason::did_not_finish:         return "did_not_finish";
		case babysat_reason::failing_last_in_way:    return "failing_last_in_way";
		case babysat_reason::conflicts:              return "conflicts";
		case babysat_reason::must_merge_base:        return "must_merge_base";
		case babysat_reason::returned:               return "returned";
		case babysat_reason::ready:                  return "ready";
		case babysat_reason::still_waiting:          return "still_waiting";
		case babysat_reason::not_watched:            return "not_watched";
		case babysat_reason::merged:                 return "merged";
		case babysat_reason::closed:                 return "closed";
		case babysat_reason::lost_access:            return "lost_access";
		}
		return "unknown";
	}

	auto decide_babysat(const babysat_memory& aMemory, const babysat_observation& aObservation, const babysat_options& aOptions) -> babysat_step
	{
		if (!aObservation.Read) {
			return decide_failure(aMemory, aObservation);
		}
		const auto& read   = *aObservation.Read;
		auto        step   = babysat_step{ .Memory = aMemory };
		auto&       memory = step.Memory;
		auto&       events = step.Events;
		if (memory.NotWatchedRaised) {
			events.push_back({ .Decision = babysat_decision::withdrawn, .Reason = babysat_reason::not_watched });
		}
		memory.UnreadableSince.reset();
		memory.NotWatchedRaised = false;
		if (read.State != babysat_pull_request_state::open) {
			const auto merged = read.State == babysat_pull_request_state::merged;
			step.End          = merged ? babysat_end::merged : babysat_end::closed;
			events.push_back({ .Decision = babysat_decision::ended, .Reason = merged ? babysat_reason::merged : babysat_reason::closed });
			memory.LastReadAt = aObservation.At;
			return step;
		}
		const auto report  = memory.Baseline;
		const auto summary = summarize(read);
		if (!report) {
			events.push_back({ .Decision = babysat_decision::quiet, .Reason = babysat_reason::first_read, .Names = { read.Head.substr(0U, 7U) }, .Count = read.Checks.size() });
			memory.Conditions = conditions_of(read, summary, aOptions);
			memory.RoundLastAt.reset();
			memory.RoundRaised = false;
			for (const auto& activity : read.Activity) {
				memory.RoundLastAt = std::max(memory.RoundLastAt.value_or(activity.At), activity.At);
			}
			// A round already under way when babysitting started was seen.
			memory.RoundRaised = memory.RoundLastAt.has_value();
		} else {
			if (memory.LastReadAt && aObservation.At - *memory.LastReadAt > babysat_unwatched_gap_seconds) {
				events.push_back({ .Decision = babysat_decision::quiet, .Reason = babysat_reason::unwatched, .Count = static_cast<std::uint64_t>(aObservation.At - *memory.LastReadAt) });
			}
			const auto sameHead = memory.Head == read.Head;
			if (!sameHead) {
				events.push_back({ .Decision = babysat_decision::quiet, .Reason = babysat_reason::new_head, .Names = { read.Head.substr(0U, 7U) } });
			}
			decide_conditions(memory, read, summary, aOptions, sameHead, events);
			decide_activity(memory, read, summary, events);
		}
		decide_wait(memory, read, aOptions, aObservation.At, report, events);
		memory.Baseline     = true;
		memory.Head         = read.Head;
		memory.Checks       = read.Checks;
		memory.SeenActivity = remembered_activity(read);
		memory.LastReadAt   = aObservation.At;
		return step;
	}

	auto babysat_text(const babysat_event& aEvent, const std::string_view aBase) -> std::string
	{
		const auto base  = aBase.empty() ? std::string{ "the base" } : std::string(aBase);
		const auto names = joined(aEvent.Names);
		if (aEvent.Decision == babysat_decision::withdrawn) {
			switch (aEvent.Reason) {
			case babysat_reason::not_watched:         return "Read again";
			case babysat_reason::conflicts:           return "No longer conflicts with " + base;
			case babysat_reason::ready:               return "No longer ready to merge";
			case babysat_reason::must_merge_base:     return base + " no longer needs merging in";
			case babysat_reason::failing_last_in_way: return names + " is no longer the last thing in the way";
			default:                                  return names.empty() ? std::string{ "No longer in the way" } : "No longer failing: " + names;
			}
		}
		switch (aEvent.Reason) {
		case babysat_reason::started:                return "Babysitting started";
		case babysat_reason::stopped:                return "Babysitting stopped";
		case babysat_reason::paused:                 return "Babysitting paused";
		case babysat_reason::resumed:                return "Babysitting resumed";
		case babysat_reason::first_read:             return "First read: head " + names + ", " + plural(aEvent.Count, "check", "checks");
		case babysat_reason::checks_running:         return plural(aEvent.Count, "check", "checks") + " running";
		case babysat_reason::required_checks_passed: return "Required checks passed";
		case babysat_reason::optional_check_failed:  return "Optional check " + names + " failed";
		case babysat_reason::failing_also_on_base:   return names + " failed, also failing on " + base;
		case babysat_reason::check_recovered:        return names + " passed on a second run";
		case babysat_reason::new_head:               return "New head " + names;
		case babysat_reason::behind:                 return "Behind " + base;
		case babysat_reason::approved:               return names + " approved";
		case babysat_reason::comments:               return plural(aEvent.Count, "comment", "comments") + " from " + names;
		case babysat_reason::bot_comments:           return plural(aEvent.Count, "comment", "comments") + " from bots";
		case babysat_reason::ready_with_auto_merge:  return "Ready; auto-merge is on";
		case babysat_reason::read_failed:            return std::string{ "Could not read the pull request: " } + std::string(failure_text(aEvent.Count));
		case babysat_reason::read_again:             return "Read again";
		case babysat_reason::unwatched:              return "Not watched for " + duration_text(aEvent.Count);
		case babysat_reason::waiting:                return "Waiting on " + names + " for " + duration_text(aEvent.Count);
		case babysat_reason::failing:                return "Failing: " + names;
		case babysat_reason::did_not_finish:         return "Failing: " + names + " did not finish";
		case babysat_reason::failing_last_in_way:    return "Failing: " + names + ", also failing on " + base + ", is the last thing in the way";
		case babysat_reason::conflicts:              return "Blocked: conflicts with " + base;
		case babysat_reason::must_merge_base:        return "Blocked: " + base + " must be merged in";
		case babysat_reason::returned:               return "Returned: " + plural(aEvent.Count, "comment", "comments") + " from " + names;
		case babysat_reason::ready:                  return "Ready to merge";
		case babysat_reason::still_waiting:          return "Still waiting on " + names + " after " + duration_text(aEvent.Count);
		case babysat_reason::not_watched:            return std::string{ "Not watched: " } + std::string(failure_text(aEvent.Count)) + " for 30 min";
		case babysat_reason::merged:                 return "Merged; babysitting ended";
		case babysat_reason::closed:                 return "Closed; babysitting ended";
		case babysat_reason::lost_access:            return "No longer readable; babysitting ended";
		}
		return { };
	}

	auto babysat(const babysitting_state& aState, const pull_request_ref& aRef) noexcept -> bool
	{
		return std::ranges::any_of(aState.PullRequests, [&aRef](const babysat_pull_request& aPullRequest) { return aPullRequest.Ref == aRef && !aPullRequest.EndedAt; });
	}

	auto babysat_count(const babysitting_state& aState) noexcept -> std::size_t
	{
		return static_cast<std::size_t>(std::ranges::count_if(aState.PullRequests, [](const babysat_pull_request& aPullRequest) { return !aPullRequest.EndedAt; }));
	}

	auto name(const babysit_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case babysit_refusal::not_authored:    return "not_authored";
		case babysit_refusal::not_open:        return "not_open";
		case babysit_refusal::limit_reached:   return "limit_reached";
		case babysit_refusal::already_babysat: return "already_babysat";
		}
		return "unknown";
	}

	auto explanation(const babysit_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case babysit_refusal::not_authored:    return "Only pull requests you authored can be babysat.";
		case babysit_refusal::not_open:        return "Only open pull requests can be babysat.";
		case babysit_refusal::limit_reached:   return "8 pull requests are babysat already. Stop babysitting one to babysit this one.";
		case babysit_refusal::already_babysat: return "This pull request is babysat already.";
		}
		return { };
	}

	auto start_babysitting(babysitting_state aState, const pull_request_ref& aRef, const bool aAuthored, const bool aOpen, const babysat_options& aOptions, const std::int64_t aNow) -> babysit_start
	{
		auto refusal = std::optional<babysit_refusal>{ };
		if (!aAuthored) {
			refusal = babysit_refusal::not_authored;
		} else if (!aOpen) {
			refusal = babysit_refusal::not_open;
		} else if (babysat(aState, aRef)) {
			refusal = babysit_refusal::already_babysat;
		} else if (babysat_count(aState) >= maximum_babysat_pull_requests) {
			refusal = babysit_refusal::limit_reached;
		}
		if (refusal) {
			return { .State = std::move(aState), .Refusal = refusal };
		}
		std::erase_if(aState.PullRequests, [&aRef](const babysat_pull_request& aPullRequest) { return aPullRequest.Ref == aRef; });
		auto started = babysat_pull_request{ .Ref = aRef, .Options = aOptions, .StartedAt = aNow, .LastLookedAt = aNow };
		log_lifecycle(started, babysat_reason::started, aNow);
		const auto at = std::ranges::lower_bound(aState.PullRequests, aRef, { }, &babysat_pull_request::Ref);
		aState.PullRequests.insert(at, std::move(started));
		return { .State = std::move(aState), .Refusal = std::nullopt };
	}

	auto stop_babysitting(babysitting_state aState, const pull_request_ref& aRef, const std::int64_t aNow) -> babysitting_state
	{
		if (auto* pullRequest = find_active(aState, aRef); pullRequest != nullptr) {
			pullRequest->EndedAt = aNow;
			log_lifecycle(*pullRequest, babysat_reason::stopped, aNow);
		}
		return aState;
	}

	auto pause_babysitting(babysitting_state aState, const bool aPaused, const std::int64_t aNow) -> babysitting_state
	{
		if (aState.Paused == aPaused) {
			return aState;
		}
		aState.Paused = aPaused;
		for (auto& pullRequest : aState.PullRequests) {
			if (!pullRequest.EndedAt) {
				log_lifecycle(pullRequest, aPaused ? babysat_reason::paused : babysat_reason::resumed, aNow);
			}
		}
		return aState;
	}

	auto look_at_babysat(babysitting_state aState, const pull_request_ref& aRef, const std::int64_t aNow) -> babysitting_state
	{
		for (auto& pullRequest : aState.PullRequests) {
			if (pullRequest.Ref == aRef) {
				pullRequest.LastLookedAt = std::max(pullRequest.LastLookedAt.value_or(aNow), aNow);
			}
		}
		return aState;
	}

	auto apply_babysat_observation(babysitting_state aState, const pull_request_ref& aRef, const babysat_observation& aObservation) -> babysat_applied
	{
		auto* pullRequest = aState.Paused ? nullptr : find_active(aState, aRef);
		if (pullRequest == nullptr) {
			return { .State = std::move(aState), .Events = { } };
		}
		auto step = decide_babysat(pullRequest->Memory, aObservation, pullRequest->Options);
		if (aObservation.Read && !aObservation.Read->Base.empty()) {
			pullRequest->Base = aObservation.Read->Base;
		}
		auto entries = std::vector<babysat_log_entry>{ };
		entries.reserve(step.Events.size());
		for (const auto& event : step.Events) {
			entries.push_back({ .At = aObservation.At, .Kind = log_kind(event.Decision), .Reason = event.Reason, .Text = babysat_text(event, pullRequest->Base) });
		}
		append_babysat_log(pullRequest->Log, entries);
		pullRequest->Memory = std::move(step.Memory);
		if (step.End) {
			pullRequest->End     = step.End;
			pullRequest->EndedAt = aObservation.At;
		}
		return { .State = std::move(aState), .Events = std::move(step.Events) };
	}

	auto prune_babysitting(babysitting_state aState, const std::int64_t aNow) -> babysitting_state
	{
		std::erase_if(aState.PullRequests, [aNow](const babysat_pull_request& aPullRequest) {
			return aPullRequest.EndedAt && aNow - *aPullRequest.EndedAt >= babysat_log_retention_seconds;
		});
		return aState;
	}

	void append_babysat_log(std::vector<babysat_log_entry>& aLog, const std::span<const babysat_log_entry> aEntries)
	{
		aLog.insert(aLog.end(), aEntries.begin(), aEntries.end());
		if (aLog.size() > maximum_babysat_log_entries) {
			aLog.erase(aLog.begin(), aLog.begin() + static_cast<std::ptrdiff_t>(aLog.size() - maximum_babysat_log_entries));
		}
	}

	auto babysat_cycle_seconds(const std::span<const babysat_read> aReads) noexcept -> std::int64_t
	{
		const auto active = std::ranges::any_of(aReads, [](const babysat_read& aRead) {
			return aRead.Merge == queue_merge_state::unknown || std::ranges::any_of(aRead.Checks, [](const babysat_check& aCheck) { return unfinished(aCheck.Conclusion); });
		});
		return active ? babysat_active_cycle_seconds : babysat_idle_cycle_seconds;
	}

	auto babysat_waiting_facts(queue_waiting_facts aFacts, const std::span<const babysat_check> aChecks) -> queue_waiting_facts
	{
		const auto hadFailures = !aFacts.FailedChecks.empty();
		std::erase_if(aFacts.FailedChecks, [aChecks](const std::string& aName) {
			const auto check = std::ranges::find(aChecks, aName, &babysat_check::Name);
			return check != aChecks.end() && (!counts_as_required(*check) || also_on_base(*check));
		});
		if (hadFailures && aFacts.FailedChecks.empty() && aFacts.Merge == queue_merge_state::unstable) {
			aFacts.Merge = queue_merge_state::clean;
		}
		return aFacts;
	}

	auto babysat_item(queue_item aItem, const babysitting_state& aState) -> queue_item
	{
		const auto found = std::ranges::find(aState.PullRequests, aItem.Ref, &babysat_pull_request::Ref);
		if (found != aState.PullRequests.end() && !found->EndedAt && found->Memory.Baseline) {
			aItem.Facts.Waiting = babysat_waiting_facts(std::move(aItem.Facts.Waiting), found->Memory.Checks);
		}
		return aItem;
	}

	auto babysat_queue(const std::span<const queue_item> aItems, const babysitting_state& aState) -> std::vector<queue_item>
	{
		auto result  = std::vector<queue_item>{ };
		auto changed = false;
		result.reserve(aItems.size());
		for (const auto& item : aItems) {
			result.push_back(babysat_item(item, aState));
			changed = changed || result.back() != item;
		}
		if (changed) {
			// A row whose move changed takes its place in the order again; the
			// others keep theirs.
			std::ranges::stable_sort(result, queue_precedes);
		}
		return result;
	}

	auto title_babysat(babysitting_state aState, const pull_request_ref& aRef, std::string aTitle) -> babysitting_state
	{
		const auto found = std::ranges::find(aState.PullRequests, aRef, &babysat_pull_request::Ref);
		if (found != aState.PullRequests.end() && !aTitle.empty()) {
			found->Title = std::move(aTitle);
		}
		return aState;
	}

	auto babysat_unseen_entry(const babysat_pull_request& aPullRequest) noexcept -> const babysat_log_entry*
	{
		if (aPullRequest.Log.empty()) {
			return nullptr;
		}
		const auto& newest = aPullRequest.Log.back();
		return aPullRequest.LastLookedAt && newest.At <= *aPullRequest.LastLookedAt ? nullptr : &newest;
	}

	auto babysat_optional_failures(const std::span<const babysat_check> aChecks) noexcept -> std::size_t
	{
		return static_cast<std::size_t>(std::ranges::count_if(aChecks, [](const babysat_check& aCheck) { return !counts_as_required(aCheck) && babysat_check_failed(aCheck.Conclusion); }));
	}
} // namespace bpr::core
