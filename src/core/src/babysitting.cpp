#include "bpr/core/babysitting.hpp"

#include "bpr/core/babysitting_preparation.hpp"
#include "bpr/core/uninteresting_updates.hpp"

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
			case babysat_reason::failed_again:
			case babysat_reason::merge_limit:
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
				|| aReason == babysat_reason::failing_also_on_base || aReason == babysat_reason::optional_check_failed || aReason == babysat_reason::rerunning
				|| aReason == babysat_reason::failed_again;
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

		/// RFC-BPR-0139. Whether Rerun checks asks for a check with this
		/// conclusion to be rerun.
		[[nodiscard]] auto rerun_wanted(const babysat_rerun aRerun, const babysat_check_conclusion aConclusion) noexcept -> bool
		{
			switch (aRerun) {
			case babysat_rerun::never:          return false;
			case babysat_rerun::did_not_finish: return aConclusion == babysat_check_conclusion::did_not_finish;
			case babysat_rerun::any_failed:     return babysat_check_failed(aConclusion);
			}
			return false;
		}

		[[nodiscard]] auto find_rerun(const babysat_memory& aMemory, const std::string& aHead, const std::string& aCheck) noexcept -> const babysat_act_record*
		{
			const auto found = std::ranges::find_if(aMemory.Acts, [&](const babysat_act_record& aRecord) {
				return aRecord.Kind == babysat_act_kind::rerun_check && aRecord.Head == aHead && aRecord.Subject == aCheck;
			});
			return found == aMemory.Acts.end() ? nullptr : &*found;
		}

		[[nodiscard]] auto find_merge(const babysat_memory& aMemory, const std::string& aBaseHead) noexcept -> const babysat_act_record*
		{
			const auto found = std::ranges::find_if(aMemory.Acts, [&](const babysat_act_record& aRecord) {
				return aRecord.Kind == babysat_act_kind::merge_base && aRecord.Subject == aBaseHead;
			});
			return found == aMemory.Acts.end() ? nullptr : &*found;
		}

		[[nodiscard]] auto was_sent(const babysat_act_record& aRecord) noexcept -> bool
		{
			return aRecord.Outcome == babysat_act_outcome::sent || aRecord.Outcome == babysat_act_outcome::lost;
		}

		/// Merges of the base sent within the window before `aNow`.
		[[nodiscard]] auto recent_merges(const babysat_memory& aMemory, const std::int64_t aNow) noexcept -> std::size_t
		{
			return static_cast<std::size_t>(std::ranges::count_if(aMemory.Acts, [aNow](const babysat_act_record& aRecord) {
				return aRecord.Kind == babysat_act_kind::merge_base && was_sent(aRecord) && aNow - aRecord.At < babysat_merge_window_seconds;
			}));
		}

		/// A rerun is remembered for its head, a merge of the base for a day and
		/// while its base head is current.
		void prune_acts(babysat_memory& aMemory, const babysat_read& aRead, const std::int64_t aNow)
		{
			std::erase_if(aMemory.Acts, [&](const babysat_act_record& aRecord) {
				if (aRecord.Kind == babysat_act_kind::rerun_check || aRecord.Kind == babysat_act_kind::ask_again) {
					return aRecord.Head != aRead.Head;
				}
				return aRecord.Subject != aRead.BaseHead && aNow - aRecord.At >= babysat_merge_window_seconds;
			});
		}

		/// What the read's checks and merge state hold, with RFC-BPR-0139's
		/// acts: the conditions, why an act was not taken where it says so,
		/// and the acts due.
		struct read_conditions
		{
			std::vector<babysat_condition> Conditions;
			/// The reason a raise carries for a subject (a check, or the base).
			std::vector<std::pair<std::string, babysat_act_refusal>> Whys;
			std::vector<babysat_act>                                 Acts;
			bool                                                     MergeLimit = false;

			[[nodiscard]] auto why(const std::string& aSubject) const noexcept -> babysat_act_refusal
			{
				const auto found = std::ranges::find(Whys, aSubject, &std::pair<std::string, babysat_act_refusal>::first);
				return found == Whys.end() ? babysat_act_refusal::none : found->second;
			}
		};

		/// RFC-BPR-0139. Whether merging the base in may be taken by itself on
		/// this read, apart from the once-per-base-head and daily limits: not a
		/// draft, approved or no review required, and every required check of
		/// the head passed. `none` when it may; otherwise why not.
		[[nodiscard]] auto merge_refusal(const babysat_read& aRead, const read_summary& aSummary) noexcept -> std::optional<babysat_act_refusal>
		{
			const auto reviewed = aRead.Decision == std::optional{ queue_review_decision::approved } || aRead.Decision == std::optional{ queue_review_decision::none };
			if (aRead.Draft || !reviewed || !aSummary.RequiredFailing.empty() || !aSummary.AlsoOnBase.empty() || aSummary.RequiredUnfinished != 0U || aRead.BaseHead.empty()) {
				return babysat_act_refusal::changed;
			}
			if (!aRead.DismissesApprovals.has_value()) {
				return babysat_act_refusal::rule_unreadable;
			}
			if (*aRead.DismissesApprovals) {
				return babysat_act_refusal::dismisses_approvals;
			}
			return std::nullopt;
		}

		/// The conditions of the table that the read holds, sorted.
		[[nodiscard]] auto conditions_of(const babysat_read& aRead, const read_summary& aSummary, const babysat_options& aOptions, const babysat_memory& aMemory,
										 const std::int64_t aNow) -> read_conditions
		{
			auto  result     = read_conditions{ };
			auto& conditions = result.Conditions;
			auto  add        = [&conditions](const babysat_reason aReason, std::string aSubject = { }) {
				conditions.push_back({ .Reason = aReason, .Subject = std::move(aSubject) });
			};
			for (const auto& check : aRead.Checks) {
				const auto* rerun = counts_as_required(check) && !also_on_base(check) ? find_rerun(aMemory, aRead.Head, check.Name) : nullptr;
				if (rerun != nullptr && was_sent(*rerun) && unfinished(check.Conclusion)) {
					// RFC-BPR-0139: while the rerun runs the failure is not
					// raised, and the row says which check is being rerun.
					add(babysat_reason::rerunning, check.Name);
					continue;
				}
				if (!babysat_check_failed(check.Conclusion)) {
					continue;
				}
				if (!counts_as_required(check)) {
					add(babysat_reason::optional_check_failed, check.Name);
				} else if (also_on_base(check)) {
					// A check also failing on the base is never rerun.
					const auto lastInWay = otherwise_clear(aSummary) && !aSummary.Conflicts && !aSummary.Behind && aRead.Merge != queue_merge_state::unknown;
					add(lastInWay ? babysat_reason::failing_last_in_way : babysat_reason::failing_also_on_base, check.Name);
				} else if (rerun != nullptr && was_sent(*rerun)) {
					add(babysat_reason::failed_again, check.Name);
				} else {
					const auto failing = check.Conclusion == babysat_check_conclusion::failed ? babysat_reason::failing : babysat_reason::did_not_finish;
					if (rerun != nullptr) {
						// Declined or refused on this head: raised, with why.
						result.Whys.emplace_back(check.Name, rerun->Why);
						add(failing, check.Name);
					} else if (!rerun_wanted(aOptions.Rerun, check.Conclusion)) {
						add(failing, check.Name);
					} else if (check.Rerun.empty()) {
						result.Whys.emplace_back(check.Name, babysat_act_refusal::no_rerun_offered);
						add(failing, check.Name);
					} else if (aRead.MayRerun != std::optional{ true }) {
						result.Whys.emplace_back(check.Name, babysat_act_refusal::not_permitted);
						add(failing, check.Name);
					} else {
						add(babysat_reason::rerunning, check.Name);
						result.Acts.push_back({ .Kind = babysat_act_kind::rerun_check, .Head = aRead.Head, .Check = check.Name, .Rerun = check.Rerun });
					}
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
				const auto  mustMerge = otherwise_clear(aSummary) && aSummary.AlsoOnBase.empty();
				const auto  refusal   = aOptions.MergeBase ? merge_refusal(aRead, aSummary) : std::optional{ babysat_act_refusal::no_grant };
				const auto* merged    = aRead.BaseHead.empty() ? nullptr : find_merge(aMemory, aRead.BaseHead);
				if (!refusal && merged != nullptr && was_sent(*merged) && merged->Head == aRead.Head) {
					// Sent for this base head and the branch has not moved yet.
					add(babysat_reason::merging_base);
				} else if (!refusal && merged == nullptr && !aMemory.MergeBlocked && recent_merges(aMemory, aNow) < maximum_babysat_merges) {
					add(babysat_reason::merging_base);
					result.Acts.push_back({ .Kind = babysat_act_kind::merge_base, .Head = aRead.Head, .BaseHead = aRead.BaseHead });
				} else if (!refusal && merged == nullptr) {
					// RFC-BPR-0139: past the limit it raises Blocked and stops
					// acting until I look.
					result.MergeLimit = true;
					add(babysat_reason::merge_limit);
				} else if (mustMerge || !refusal) {
					const auto why = refusal.value_or(merged != nullptr ? (was_sent(*merged) ? babysat_act_refusal::already : merged->Why) : babysat_act_refusal::none);
					if (why != babysat_act_refusal::no_grant && why != babysat_act_refusal::changed) {
						result.Whys.emplace_back(std::string{ }, why);
					}
					add(babysat_reason::must_merge_base);
				} else {
					add(babysat_reason::behind);
				}
			}
			const auto ready = otherwise_clear(aSummary) && aSummary.AlsoOnBase.empty() && aSummary.Mergeable;
			if (ready && aRead.AutoMerge) {
				add(babysat_reason::ready_with_auto_merge);
			} else if (ready && aOptions.RaiseReady) {
				add(babysat_reason::ready);
			}
			std::ranges::sort(conditions);
			return result;
		}

		[[nodiscard]] auto event_for(const babysat_condition& aCondition, const babysat_read& aRead, const read_summary& aSummary, const read_conditions& aConditions) -> babysat_event
		{
			auto event = babysat_event{ .Decision = raise_reason(aCondition.Reason) ? babysat_decision::raise : babysat_decision::quiet, .Reason = aCondition.Reason };
			if (!aCondition.Subject.empty()) {
				event.Names.push_back(aCondition.Subject);
			}
			if (aCondition.Reason == babysat_reason::checks_running) {
				event.Count = aSummary.Unfinished;
			} else if (aCondition.Reason == babysat_reason::behind || aCondition.Reason == babysat_reason::must_merge_base
					   || aCondition.Reason == babysat_reason::conflicts || aCondition.Reason == babysat_reason::merging_base
					   || aCondition.Reason == babysat_reason::merge_limit) {
				event.Names.push_back(aRead.Base);
			}
			// RFC-BPR-0139: a raise an act would have prevented says why it was not.
			if (aCondition.Reason == babysat_reason::failing || aCondition.Reason == babysat_reason::did_not_finish || aCondition.Reason == babysat_reason::must_merge_base) {
				event.Count = static_cast<std::uint64_t>(aConditions.why(aCondition.Subject));
			}
			return event;
		}

		/// Rows of the table about checks, conflicts, the base and Ready:
		/// what newly holds is decided once; a raise that stops holding on
		/// the same head is withdrawn, and a failed check that passes on a
		/// second run says so.
		void decide_conditions(babysat_memory& aMemory, const babysat_read& aRead, const read_summary& aSummary, const babysat_options& aOptions, const bool aSameHead,
							   const std::int64_t aNow, std::vector<babysat_event>& aEvents, std::vector<babysat_act>& aActs)
		{
			auto read    = conditions_of(aRead, aSummary, aOptions, aMemory, aNow);
			auto current = read.Conditions;
			aActs        = std::move(read.Acts);
			if (read.MergeLimit) {
				aMemory.MergeBlocked = true;
			}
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
				// An act's own condition is logged when the act is sent, with
				// what is done and why (`begin_babysat_act`).
				if (!contains(remembered, condition) && condition.Reason != babysat_reason::rerunning && condition.Reason != babysat_reason::merging_base) {
					aEvents.push_back(event_for(condition, aRead, aSummary, read));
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

		/// RFC-BPR-0139. "; not rerun: the account may not rerun checks here",
		/// or nothing when no act was refused.
		[[nodiscard]] auto not_acted(const std::uint64_t aWhy, const std::string_view aVerb) -> std::string
		{
			const auto why = static_cast<babysat_act_refusal>(aWhy);
			if (aWhy == 0U || aWhy > static_cast<std::uint64_t>(babysat_act_refusal::no_grant)) {
				return { };
			}
			return "; not " + std::string(aVerb) + ": " + std::string(explanation(why));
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
		case babysat_reason::rerunning:              return "rerunning";
		case babysat_reason::failed_again:           return "failed_again";
		case babysat_reason::not_rerun:              return "not_rerun";
		case babysat_reason::merging_base:           return "merging_base";
		case babysat_reason::merged_base:            return "merged_base";
		case babysat_reason::not_merged_base:        return "not_merged_base";
		case babysat_reason::merge_limit:            return "merge_limit";
		case babysat_reason::rerun_on:               return "rerun_on";
		case babysat_reason::merge_base_on:          return "merge_base_on";
		case babysat_reason::acts_off:               return "acts_off";
		case babysat_reason::act_unknown:            return "act_unknown";
		case babysat_reason::preparation_on:         return "preparation_on";
		case babysat_reason::preparation_off:        return "preparation_off";
		case babysat_reason::prepared:               return "prepared";
		case babysat_reason::not_prepared:           return "not_prepared";
		case babysat_reason::preparation_limit:      return "preparation_limit";
		case babysat_reason::pressed:                return "pressed";
		case babysat_reason::press_not_sent:         return "press_not_sent";
		case babysat_reason::update_uninteresting:   return "update_uninteresting";
		case babysat_reason::update_interesting:     return "update_interesting";
		case babysat_reason::update_unclassified:    return "update_unclassified";
		case babysat_reason::update_shown_as_new:    return "update_shown_as_new";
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
			// The baseline raises nothing and takes no act: what already holds
			// when I press Babysit is not news.
			memory.Conditions = conditions_of(read, summary, aOptions, memory, aObservation.At).Conditions;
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
				// RFC-BPR-0139: a new head after a merge of the base is that
				// merge's commit, and the log names it.
				const auto merged = std::ranges::find_if(memory.Acts, [&memory](const babysat_act_record& aRecord) {
					return aRecord.Kind == babysat_act_kind::merge_base && was_sent(aRecord) && aRecord.Head == memory.Head;
				});
				if (merged != memory.Acts.end()) {
					events.push_back({ .Decision = babysat_decision::quiet, .Reason = babysat_reason::merged_base, .Names = { read.Head.substr(0U, 7U), read.Base } });
				} else {
					events.push_back({ .Decision = babysat_decision::quiet, .Reason = babysat_reason::new_head, .Names = { read.Head.substr(0U, 7U) } });
				}
			}
			prune_acts(memory, read, aObservation.At);
			decide_conditions(memory, read, summary, aOptions, sameHead, aObservation.At, events, step.Acts);
			decide_activity(memory, read, summary, events);
		}
		decide_wait(memory, read, aOptions, aObservation.At, report, events);
		memory.Baseline = true;
		memory.Head     = read.Head;
		memory.Checks   = read.Checks;
		for (auto& check : memory.Checks) {
			check.Rerun.clear();
		}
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
		case babysat_reason::failing:                return "Failing: " + names + not_acted(aEvent.Count, "rerun");
		case babysat_reason::did_not_finish:         return "Failing: " + names + " did not finish" + not_acted(aEvent.Count, "rerun");
		case babysat_reason::failing_last_in_way:    return "Failing: " + names + ", also failing on " + base + ", is the last thing in the way";
		case babysat_reason::conflicts:              return "Blocked: conflicts with " + base;
		case babysat_reason::must_merge_base:        return "Blocked: " + base + " must be merged in" + not_acted(aEvent.Count, "merged in");
		case babysat_reason::returned:               return "Returned: " + plural(aEvent.Count, "comment", "comments") + " from " + names;
		case babysat_reason::ready:                  return "Ready to merge";
		case babysat_reason::still_waiting:          return "Still waiting on " + names + " after " + duration_text(aEvent.Count);
		case babysat_reason::not_watched:            return std::string{ "Not watched: " } + std::string(failure_text(aEvent.Count)) + " for 30 min";
		case babysat_reason::merged:                 return "Merged; babysitting ended";
		case babysat_reason::closed:                 return "Closed; babysitting ended";
		case babysat_reason::lost_access:            return "No longer readable; babysitting ended";
		case babysat_reason::rerunning:              return "Rerunning " + names + (aEvent.Count == 0U ? ": it did not finish" : ": it failed");
		case babysat_reason::failed_again:           return "Failing: " + names + " failed again after a rerun";
		case babysat_reason::not_rerun:              return names + " not rerun: " + std::string(explanation(static_cast<babysat_act_refusal>(aEvent.Count)));
		case babysat_reason::merging_base:           return "Merging " + base + " in: being behind was the last thing in the way";
		case babysat_reason::merged_base:            return "Merged " + base + " in: head " + (aEvent.Names.empty() ? std::string{ } : aEvent.Names.front());
		case babysat_reason::not_merged_base:        return base + " not merged in: " + std::string(explanation(static_cast<babysat_act_refusal>(aEvent.Count)));
		case babysat_reason::merge_limit:
			return "Blocked: " + base + " was merged in " + std::to_string(maximum_babysat_merges) + " times in 24 hours; not merging it again until you look";
		case babysat_reason::rerun_on:
			return std::string{ "Rerun checks: " } + std::string(label(static_cast<babysat_rerun>(aEvent.Count))) + ". " + babysat_grant_words(static_cast<babysat_rerun>(aEvent.Count));
		case babysat_reason::merge_base_on: return "Merge the base in: on. " + babysat_merge_grant_words(aBase);
		case babysat_reason::acts_off:      return names + " turned off" + (aEvent.Count == 0U ? std::string{ } : std::string{ ": the account changed" });
		case babysat_reason::act_unknown:   return "GitHub's answer was lost: " + names + " is not sent again";
		// RFC-BPR-0141 ([[BPR-2561]]). `Names`: the kind's words, its subject
		// and the short commit.
		case babysat_reason::preparation_on:  return "Agent preparation: on";
		case babysat_reason::preparation_off: return "Agent preparation: off";
		case babysat_reason::prepared:
		case babysat_reason::not_prepared:    {
			const auto kind    = aEvent.Names.empty() ? std::string{ "An answer" } : aEvent.Names[0];
			const auto subject = aEvent.Names.size() > 1U && !aEvent.Names[1].empty() ? " (" + aEvent.Names[1] + ")" : std::string{ };
			const auto head    = aEvent.Names.size() > 2U && !aEvent.Names[2].empty() ? " about " + aEvent.Names[2] : std::string{ };
			if (aEvent.Reason == babysat_reason::prepared) {
				return "Agent prepared " + kind + subject + head;
			}
			switch (static_cast<babysat_preparation_outcome>(aEvent.Count)) {
			case babysat_preparation_outcome::timed_out:     return kind + subject + " not prepared: the run ran out of time and was stopped";
			case babysat_preparation_outcome::usage_limited: return kind + subject + " not prepared: the agent's usage limit was reached";
			case babysat_preparation_outcome::cancelled:     return kind + subject + " not prepared: cancelled";
			case babysat_preparation_outcome::running:
			case babysat_preparation_outcome::answered:
			case babysat_preparation_outcome::failed:        break;
			}
			return kind + subject + " not prepared: the run failed";
		}
		case babysat_reason::preparation_limit: return "Agent preparation stopped for now" + (names.empty() ? std::string{ } : ": " + names);
		// RFC-BPR-0144 ([[BPR-2567]]). `Names`: the button's words, then what
		// it is about.
		case babysat_reason::pressed:
		case babysat_reason::press_not_sent: {
			const auto button = aEvent.Names.empty() ? std::string{ "A button" } : aEvent.Names[0];
			const auto about  = aEvent.Names.size() > 1U && !aEvent.Names[1].empty() ? ": " + aEvent.Names[1] : std::string{ };
			if (aEvent.Reason == babysat_reason::pressed) {
				return "You pressed " + button + about;
			}
			return button + about + " not sent: " + std::string(explanation(static_cast<babysat_act_refusal>(aEvent.Count)));
		}
		// RFC-BPR-0140. `Names` is the new head, then "4 of 11" when some files are new.
		case babysat_reason::update_uninteresting:
			return "New head " + (aEvent.Names.empty() ? std::string{ } : aEvent.Names.front()) + ": nothing new to you in " + plural(aEvent.Count, "changed file", "changed files");
		case babysat_reason::update_interesting:
			return "New head " + (aEvent.Names.empty() ? std::string{ } : aEvent.Names.front()) + ": " + (aEvent.Names.size() > 1U ? aEvent.Names[1] : std::string{ }) + " changed files are new to you";
		case babysat_reason::update_unclassified:
			return "New head " + (aEvent.Names.empty() ? std::string{ } : aEvent.Names.front()) + ": what is new could not be told, so every changed file is new to you";
		case babysat_reason::update_shown_as_new: return "Shown as new";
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
		case babysit_refusal::not_authored:    return "Only pull requests you authored or reviewed can be babysat.";
		case babysit_refusal::not_open:        return "Only open pull requests can be babysat.";
		case babysit_refusal::limit_reached:   return "8 pull requests are babysat already. Stop babysitting one to babysit this one.";
		case babysit_refusal::already_babysat: return "This pull request is babysat already.";
		}
		return { };
	}

	auto start_babysitting(babysitting_state aState, const pull_request_ref& aRef, const bool aAuthored, const bool aOpen, const babysat_options& aOptions, const std::int64_t aNow,
						   const bool aReviewed) -> babysit_start
	{
		auto refusal = std::optional<babysit_refusal>{ };
		if (!aAuthored && !aReviewed) {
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
		auto started = babysat_pull_request{ .Ref = aRef, .Role = aAuthored ? babysat_role::authored : babysat_role::reviewed, .Options = aOptions, .StartedAt = aNow, .LastLookedAt = aNow };
		// RFC-BPR-0139 AC01: both acts are off for a newly babysat pull request,
		// whatever the defaults say; turning one on is the grant.
		started.Options.Rerun     = babysat_rerun::never;
		started.Options.MergeBase = false;
		log_lifecycle(started, babysat_reason::started, aNow);
		const auto at = std::ranges::lower_bound(aState.PullRequests, aRef, { }, &babysat_pull_request::Ref);
		aState.PullRequests.insert(at, std::move(started));
		return { .State = std::move(aState), .Refusal = std::nullopt };
	}

	auto stop_babysitting(babysitting_state aState, const pull_request_ref& aRef, const std::int64_t aNow) -> babysitting_state
	{
		if (find_active(aState, aRef) != nullptr) {
			// RFC-BPR-0141 AC09: stopping cancels a preparation run in flight.
			aState               = cancel_babysat_preparations(std::move(aState), aRef, aNow);
			auto* pullRequest    = find_active(aState, aRef);
			pullRequest->EndedAt = aNow;
			log_lifecycle(*pullRequest, babysat_reason::stopped, aNow);
		}
		return aState;
	}

	auto babysitting_removable(const babysitting_state& aState, const pull_request_ref& aRef) noexcept -> bool
	{
		// One record per pull request: Babysit again replaces an ended one.
		return std::ranges::any_of(aState.PullRequests, [&aRef](const babysat_pull_request& aPullRequest) { return aPullRequest.Ref == aRef && aPullRequest.EndedAt.has_value(); });
	}

	auto remove_babysitting(babysitting_state aState, const pull_request_ref& aRef) -> babysitting_state
	{
		if (!babysitting_removable(aState, aRef)) {
			return aState;
		}
		std::erase_if(aState.PullRequests, [&aRef](const babysat_pull_request& aPullRequest) { return aPullRequest.Ref == aRef; });
		// Its finished preparation runs go with it, as they do when its log
		// passes retention.
		return prune_babysat_preparations(std::move(aState));
	}

	auto pause_babysitting(babysitting_state aState, const bool aPaused, const std::int64_t aNow) -> babysitting_state
	{
		if (aState.Paused == aPaused) {
			return aState;
		}
		if (aPaused) {
			// RFC-BPR-0141 AC09: pausing cancels a preparation run in flight.
			aState = cancel_babysat_preparations(std::move(aState), std::nullopt, aNow);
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
				// RFC-BPR-0139: merging the base in stopped at its limit until I looked.
				pullRequest.Memory.MergeBlocked = false;
			}
		}
		return aState;
	}

	auto apply_babysat_observation(babysitting_state aState, const pull_request_ref& aRef, const babysat_observation& aObservation) -> babysat_applied
	{
		auto* pullRequest = aState.Paused ? nullptr : find_active(aState, aRef);
		if (pullRequest == nullptr) {
			return { .State = std::move(aState), .Events = { }, .Acts = { } };
		}
		auto step = decide_babysat(pullRequest->Memory, aObservation, pullRequest->Options);
		if (pullRequest->Role == babysat_role::reviewed) {
			// RFC-BPR-0140. Babysitting a pull request I reviewed raises only
			// Not watched and acts on nothing: what it is for is the update.
			for (auto& event : step.Events) {
				if (event.Decision == babysat_decision::raise && event.Reason != babysat_reason::not_watched) {
					event.Decision = babysat_decision::quiet;
				}
			}
			step.Acts.clear();
		}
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
		return { .State = std::move(aState), .Events = std::move(step.Events), .Acts = step.End ? std::vector<babysat_act>{ } : std::move(step.Acts) };
	}

	auto prune_babysitting(babysitting_state aState, const std::int64_t aNow) -> babysitting_state
	{
		std::erase_if(aState.PullRequests, [aNow](const babysat_pull_request& aPullRequest) {
			return aPullRequest.EndedAt && aNow - *aPullRequest.EndedAt >= babysat_log_retention_seconds;
		});
		return prune_babysat_preparations(std::move(aState));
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
		if (found == aState.PullRequests.end() || found->EndedAt) {
			return aItem;
		}
		if (found->Role == babysat_role::reviewed) {
			aItem.Facts.UpdateNote = babysat_update_note(*found, aItem.Facts.Waiting.Head);
		} else if (found->Memory.Baseline) {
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

namespace bpr::core {
	namespace {
		[[nodiscard]] auto active(babysitting_state& aState, const pull_request_ref& aRef) noexcept -> babysat_pull_request*
		{
			const auto found = std::ranges::find_if(aState.PullRequests, [&aRef](const babysat_pull_request& aPullRequest) { return aPullRequest.Ref == aRef && !aPullRequest.EndedAt; });
			return found == aState.PullRequests.end() ? nullptr : &*found;
		}

		void log_event(babysat_pull_request& aPullRequest, const babysat_event& aEvent, const std::int64_t aAt)
		{
			const auto kind  = aEvent.Decision == babysat_decision::raise ? babysat_log_kind::raise
				: aEvent.Reason == babysat_reason::rerun_on || aEvent.Reason == babysat_reason::merge_base_on || aEvent.Reason == babysat_reason::acts_off
					|| aEvent.Reason == babysat_reason::preparation_on || aEvent.Reason == babysat_reason::preparation_off
				? babysat_log_kind::lifecycle
				: babysat_log_kind::quiet;
			const auto entry = babysat_log_entry{ .At = aAt, .Kind = kind, .Reason = aEvent.Reason, .Text = babysat_text(aEvent, aPullRequest.Base) };
			append_babysat_log(aPullRequest.Log, std::span{ &entry, 1U });
		}

		[[nodiscard]] auto act_subject(const babysat_act& aAct) -> std::string
		{
			switch (aAct.Kind) {
			case babysat_act_kind::rerun_check: return aAct.Check;
			case babysat_act_kind::merge_base:  return aAct.BaseHead;
			case babysat_act_kind::ask_again:   break;
			}
			auto subject = std::string{ };
			for (const auto& login : aAct.Reviewers) {
				subject += (subject.empty() ? "" : ",") + login;
			}
			return subject;
		}

		[[nodiscard]] auto find_record(babysat_memory& aMemory, const babysat_act& aAct) noexcept -> babysat_act_record*
		{
			const auto subject = act_subject(aAct);
			const auto found   = std::ranges::find_if(aMemory.Acts, [&](const babysat_act_record& aRecord) {
				return aRecord.Kind == aAct.Kind && aRecord.Subject == subject && (aAct.Kind == babysat_act_kind::merge_base || aRecord.Head == aAct.Head);
			});
			return found == aMemory.Acts.end() ? nullptr : &*found;
		}

		/// RFC-BPR-0144 ([[BPR-2567]]). A pressed act as the log names it:
		/// the button's words and what it is about.
		[[nodiscard]] auto pressed_names(const babysat_act& aAct, const std::string& aBase) -> std::vector<std::string>
		{
			switch (aAct.Kind) {
			case babysat_act_kind::rerun_check: return { "Rerun", aAct.Check };
			case babysat_act_kind::merge_base:  return { "Merge the base in", (aBase.empty() ? std::string{ "the base" } : aBase) + " into the branch" };
			case babysat_act_kind::ask_again:   break;
			}
			auto names = std::string{ };
			for (std::size_t index = 0U; index < aAct.Reviewers.size(); ++index) {
				names += (index == 0U ? "" : index + 1U == aAct.Reviewers.size() ? " and "
																				 : ", ")
					+ aAct.Reviewers[index];
			}
			return { "Ask again", names };
		}
	} // namespace

	auto label(const babysat_rerun aRerun) noexcept -> std::string_view
	{
		switch (aRerun) {
		case babysat_rerun::never:          return "Never";
		case babysat_rerun::did_not_finish: return "Checks that did not finish";
		case babysat_rerun::any_failed:     return "Any failed check, once";
		}
		return "Never";
	}

	auto name(const babysat_act_kind aKind) noexcept -> std::string_view
	{
		switch (aKind) {
		case babysat_act_kind::rerun_check: return "rerun_check";
		case babysat_act_kind::merge_base:  return "merge_base";
		case babysat_act_kind::ask_again:   return "ask_again";
		}
		return "unknown";
	}

	auto name(const babysat_act_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case babysat_act_refusal::none:                return "none";
		case babysat_act_refusal::no_rerun_offered:    return "no_rerun_offered";
		case babysat_act_refusal::not_permitted:       return "not_permitted";
		case babysat_act_refusal::rule_unreadable:     return "rule_unreadable";
		case babysat_act_refusal::dismisses_approvals: return "dismisses_approvals";
		case babysat_act_refusal::local_commits:       return "local_commits";
		case babysat_act_refusal::changed:             return "changed";
		case babysat_act_refusal::refused:             return "refused";
		case babysat_act_refusal::head_moved:          return "head_moved";
		case babysat_act_refusal::unavailable:         return "unavailable";
		case babysat_act_refusal::already:             return "already";
		case babysat_act_refusal::no_grant:            return "no_grant";
		}
		return "unknown";
	}

	auto explanation(const babysat_act_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case babysat_act_refusal::none:                return "";
		case babysat_act_refusal::no_rerun_offered:    return "GitHub offers no rerun for it";
		case babysat_act_refusal::not_permitted:       return "the account may not rerun checks here";
		case babysat_act_refusal::rule_unreadable:     return "whether approvals are dismissed on push cannot be read";
		case babysat_act_refusal::dismisses_approvals: return "approvals are dismissed on push";
		case babysat_act_refusal::local_commits:       return "a local draft has commits that are not pushed";
		case babysat_act_refusal::changed:             return "it changed just before";
		case babysat_act_refusal::refused:             return "GitHub refused it";
		case babysat_act_refusal::head_moved:          return "the branch moved";
		case babysat_act_refusal::unavailable:         return "GitHub could not be reached";
		case babysat_act_refusal::already:             return "it was done once already";
		case babysat_act_refusal::no_grant:            return "babysitting is not allowed to";
		}
		return "";
	}

	auto babysat_grant_words(const babysat_rerun aRerun) -> std::string
	{
		switch (aRerun) {
		case babysat_rerun::never: return { };
		case babysat_rerun::did_not_finish:
			return "BPR may rerun a required check that timed out, was cancelled or did not start on this pull request, once per check per commit.";
		case babysat_rerun::any_failed: return "BPR may rerun a failed required check on this pull request, once per check per commit.";
		}
		return { };
	}

	auto babysat_merge_grant_words(const std::string_view aBase) -> std::string
	{
		const auto base = aBase.empty() ? std::string{ "the base branch" } : std::string(aBase);
		return "BPR may merge " + base + " into this pull request's branch when being behind is the last thing in the way: never a rebase, at most once per commit of " + base
			+ " and " + std::to_string(maximum_babysat_merges) + " times in 24 hours.";
	}

	auto set_babysat_options(babysitting_state aState, const pull_request_ref& aRef, const babysat_options& aOptions, const std::int64_t aNow) -> babysitting_state
	{
		auto* pullRequest = active(aState, aRef);
		if (pullRequest == nullptr || pullRequest->Options == aOptions) {
			return aState;
		}
		const auto before    = pullRequest->Options;
		pullRequest->Options = aOptions;
		if (before.Rerun != aOptions.Rerun) {
			log_event(*pullRequest,
					  aOptions.Rerun == babysat_rerun::never ? babysat_event{ .Decision = babysat_decision::quiet, .Reason = babysat_reason::acts_off, .Names = { "Rerun checks" } }
															 : babysat_event{ .Decision = babysat_decision::quiet, .Reason = babysat_reason::rerun_on, .Count = static_cast<std::uint64_t>(aOptions.Rerun) },
					  aNow);
		}
		if (before.MergeBase != aOptions.MergeBase) {
			log_event(*pullRequest,
					  aOptions.MergeBase ? babysat_event{ .Decision = babysat_decision::quiet, .Reason = babysat_reason::merge_base_on }
										 : babysat_event{ .Decision = babysat_decision::quiet, .Reason = babysat_reason::acts_off, .Names = { "Merge the base in" } },
					  aNow);
		}
		if (before.Prepare != aOptions.Prepare) {
			log_event(*pullRequest, { .Decision = babysat_decision::quiet, .Reason = aOptions.Prepare ? babysat_reason::preparation_on : babysat_reason::preparation_off }, aNow);
			if (!aOptions.Prepare) {
				// RFC-BPR-0141 AC09: turning it off cancels a run in flight.
				return cancel_babysat_preparations(std::move(aState), aRef, aNow);
			}
		}
		return aState;
	}

	auto end_babysat_grants(babysitting_state aState, const std::string_view aHost, const std::string_view aAccount, const std::int64_t aNow) -> babysitting_state
	{
		for (auto& pullRequest : aState.PullRequests) {
			if (pullRequest.EndedAt || (pullRequest.Ref.Host == aHost && pullRequest.Ref.Account == aAccount)) {
				continue;
			}
			auto names = std::vector<std::string>{ };
			if (pullRequest.Options.Rerun != babysat_rerun::never) {
				names.emplace_back("Rerun checks");
			}
			if (pullRequest.Options.MergeBase) {
				names.emplace_back("Merge the base in");
			}
			if (names.empty()) {
				continue;
			}
			pullRequest.Options.Rerun     = babysat_rerun::never;
			pullRequest.Options.MergeBase = false;
			log_event(pullRequest, { .Decision = babysat_decision::quiet, .Reason = babysat_reason::acts_off, .Names = std::move(names), .Count = 1U }, aNow);
		}
		return aState;
	}

	auto babysat_act_granted(const babysitting_state& aState, const pull_request_ref& aRef, const babysat_act_kind aKind) noexcept -> bool
	{
		const auto found = std::ranges::find_if(aState.PullRequests, [&aRef](const babysat_pull_request& aPullRequest) { return aPullRequest.Ref == aRef && !aPullRequest.EndedAt; });
		if (aState.Paused || found == aState.PullRequests.end()) {
			return false;
		}
		switch (aKind) {
		case babysat_act_kind::rerun_check: return found->Options.Rerun != babysat_rerun::never;
		case babysat_act_kind::merge_base:  return found->Options.MergeBase;
		case babysat_act_kind::ask_again:   break;
		}
		// RFC-BPR-0144: Ask again is only ever pressed.
		return false;
	}

	auto confirm_babysat_act(const babysitting_state& aState, const pull_request_ref& aRef, const babysat_act& aAct, const babysat_read& aRead, const babysat_local_commits aLocal,
							 const std::int64_t aNow) -> babysat_act_refusal
	{
		if (aAct.Pressed || !babysat_act_granted(aState, aRef, aAct.Kind)) {
			return babysat_act_refusal::no_grant;
		}
		const auto& pullRequest = *std::ranges::find_if(aState.PullRequests, [&aRef](const babysat_pull_request& aPullRequest) { return aPullRequest.Ref == aRef && !aPullRequest.EndedAt; });
		const auto& memory      = pullRequest.Memory;
		if (aRead.State != babysat_pull_request_state::open || aRead.Head != aAct.Head) {
			return babysat_act_refusal::changed;
		}
		const auto summary = summarize(aRead);
		if (aAct.Kind == babysat_act_kind::rerun_check) {
			const auto check = std::ranges::find(aRead.Checks, aAct.Check, &babysat_check::Name);
			if (check == aRead.Checks.end() || !counts_as_required(*check) || also_on_base(*check) || !rerun_wanted(pullRequest.Options.Rerun, check->Conclusion)) {
				return babysat_act_refusal::changed;
			}
			if (find_rerun(memory, aRead.Head, aAct.Check) != nullptr) {
				return babysat_act_refusal::already;
			}
			if (check->Rerun.empty()) {
				return babysat_act_refusal::no_rerun_offered;
			}
			if (aRead.MayRerun != std::optional{ true }) {
				return babysat_act_refusal::not_permitted;
			}
			return check->Rerun == aAct.Rerun ? babysat_act_refusal::none : babysat_act_refusal::changed;
		}
		if (!summary.Behind || aRead.BaseHead != aAct.BaseHead) {
			return babysat_act_refusal::changed;
		}
		if (const auto refusal = merge_refusal(aRead, summary)) {
			return *refusal;
		}
		if (find_merge(memory, aRead.BaseHead) != nullptr || memory.MergeBlocked || recent_merges(memory, aNow) >= maximum_babysat_merges) {
			return babysat_act_refusal::already;
		}
		if (aLocal == babysat_local_commits::unpushed || aLocal == babysat_local_commits::unknown) {
			return babysat_act_refusal::local_commits;
		}
		return babysat_act_refusal::none;
	}

	auto begin_babysat_act(babysitting_state aState, const pull_request_ref& aRef, const babysat_act& aAct, const std::int64_t aNow) -> babysat_applied
	{
		auto* pullRequest = active(aState, aRef);
		if (pullRequest == nullptr) {
			return { .State = std::move(aState), .Events = { }, .Acts = { } };
		}
		auto& memory = pullRequest->Memory;
		if (auto* const earlier = find_record(memory, aAct); earlier != nullptr) {
			// RFC-BPR-0144: a press made again after GitHub answered replaces
			// the record; one whose answer was lost is never confirmed.
			*earlier = { .Kind = aAct.Kind, .Head = aAct.Head, .Subject = act_subject(aAct), .Outcome = babysat_act_outcome::sent, .At = aNow };
		} else {
			memory.Acts.push_back({ .Kind = aAct.Kind, .Head = aAct.Head, .Subject = act_subject(aAct), .Outcome = babysat_act_outcome::sent, .At = aNow });
		}
		if (aAct.Pressed) {
			auto pressed = babysat_event{ .Decision = babysat_decision::quiet, .Reason = babysat_reason::pressed, .Names = pressed_names(aAct, pullRequest->Base) };
			log_event(*pullRequest, pressed, aNow);
			return { .State = std::move(aState), .Events = { std::move(pressed) }, .Acts = { } };
		}
		auto event = babysat_event{ .Decision = babysat_decision::quiet, .Reason = aAct.Kind == babysat_act_kind::rerun_check ? babysat_reason::rerunning : babysat_reason::merging_base };
		if (aAct.Kind == babysat_act_kind::rerun_check) {
			event.Names.push_back(aAct.Check);
			const auto check = std::ranges::find(memory.Checks, aAct.Check, &babysat_check::Name);
			event.Count      = check != memory.Checks.end() && check->Conclusion == babysat_check_conclusion::failed ? 1U : 0U;
		}
		log_event(*pullRequest, event, aNow);
		return { .State = std::move(aState), .Events = { std::move(event) }, .Acts = { } };
	}

	auto settle_babysat_act(babysitting_state aState, const pull_request_ref& aRef, const babysat_act& aAct, const babysat_act_outcome aOutcome, const babysat_act_refusal aWhy,
							const std::int64_t aNow) -> babysat_applied
	{
		auto* pullRequest = active(aState, aRef);
		if (pullRequest == nullptr) {
			return { .State = std::move(aState), .Events = { }, .Acts = { } };
		}
		auto& memory = pullRequest->Memory;
		auto* record = find_record(memory, aAct);
		if (record == nullptr && !aAct.Pressed) {
			memory.Acts.push_back({ .Kind = aAct.Kind, .Head = aAct.Head, .Subject = act_subject(aAct), .Outcome = aOutcome, .Why = aWhy, .At = aNow });
			record = &memory.Acts.back();
		}
		// RFC-BPR-0144: a press is recorded only once begun
		// (`decline_babysat_press` says why one was not).
		if (record != nullptr) {
			record->Outcome = aOutcome;
			record->Why     = aWhy;
		}
		auto       events = std::vector<babysat_event>{ };
		const auto names  = pressed_names(aAct, pullRequest->Base);
		const auto what   = aAct.Kind == babysat_act_kind::rerun_check ? "rerunning " + aAct.Check
			: aAct.Kind == babysat_act_kind::merge_base                ? "merging " + (pullRequest->Base.empty() ? std::string{ "the base" } : pullRequest->Base) + " in"
																	   : "asking " + names[1] + " again";
		if (aOutcome == babysat_act_outcome::lost) {
			events.push_back({ .Decision = babysat_decision::quiet, .Reason = babysat_reason::act_unknown, .Names = { what } });
		} else if (aAct.Pressed && (aOutcome == babysat_act_outcome::declined || aOutcome == babysat_act_outcome::refused)) {
			// RFC-BPR-0144: a press that was not sent says why, and changes
			// nothing the reads decide.
			events.push_back({ .Decision = babysat_decision::quiet, .Reason = babysat_reason::press_not_sent, .Names = names, .Count = static_cast<std::uint64_t>(aWhy) });
		} else if (aOutcome == babysat_act_outcome::declined || aOutcome == babysat_act_outcome::refused) {
			// The act's own condition stops holding, so the read after raises
			// what it would have prevented, saying why.
			const auto reason = aAct.Kind == babysat_act_kind::rerun_check ? babysat_reason::rerunning : babysat_reason::merging_base;
			std::erase_if(memory.Conditions, [&](const babysat_condition& aCondition) {
				return aCondition.Reason == reason && (aAct.Kind == babysat_act_kind::merge_base || aCondition.Subject == aAct.Check);
			});
			events.push_back(aAct.Kind == babysat_act_kind::rerun_check
								 ? babysat_event{ .Decision = babysat_decision::quiet, .Reason = babysat_reason::not_rerun, .Names = { aAct.Check }, .Count = static_cast<std::uint64_t>(aWhy) }
								 : babysat_event{ .Decision = babysat_decision::quiet, .Reason = babysat_reason::not_merged_base, .Count = static_cast<std::uint64_t>(aWhy) });
		}
		for (const auto& event : events) {
			log_event(*pullRequest, event, aNow);
		}
		return { .State = std::move(aState), .Events = std::move(events), .Acts = { } };
	}

	auto decline_babysat_press(babysitting_state aState, const pull_request_ref& aRef, const babysat_act& aAct, const babysat_act_refusal aWhy, const std::int64_t aNow) -> babysat_applied
	{
		auto* pullRequest = active(aState, aRef);
		if (pullRequest == nullptr) {
			return { .State = std::move(aState), .Events = { }, .Acts = { } };
		}
		auto event = babysat_event{ .Decision = babysat_decision::quiet, .Reason = babysat_reason::press_not_sent, .Names = pressed_names(aAct, pullRequest->Base), .Count = static_cast<std::uint64_t>(aWhy) };
		log_event(*pullRequest, event, aNow);
		return { .State = std::move(aState), .Events = { std::move(event) }, .Acts = { } };
	}
} // namespace bpr::core

// RFC-BPR-0140 ([[BPR-2559]]). Babysitting a pull request I reviewed.
namespace bpr::core {
	namespace {
		[[nodiscard]] auto short_head(const std::string_view aHead) -> std::string
		{
			return std::string{ aHead.substr(0U, 7U) };
		}

		[[nodiscard]] auto counted_commits(const std::uint32_t aCommits) -> std::string
		{
			return aCommits == 1U ? std::string{ "1 new commit" } : std::to_string(aCommits) + " new commits";
		}
	} // namespace

	auto babysit_offered(const queue_item& aItem) noexcept -> bool
	{
		return aItem.Membership.authored() || aItem.Facts.MyReview.Verdict != my_review_verdict::none;
	}

	auto babysit_on_review(babysitting_state aState, const pull_request_ref& aRef, const std::int64_t aNow) -> babysitting_state
	{
		if (!aState.BabysitReviewed || babysat(aState, aRef)) {
			return aState;
		}
		const auto defaults = aState.Defaults;
		auto       started  = start_babysitting(std::move(aState), aRef, false, true, defaults, aNow, true);
		return std::move(started.State);
	}

	auto decide_babysat_update(babysitting_state aState, const queue_item& aItem, const update_classification& aClassification, const babysat_update_facts& aFacts, const std::int64_t aNow)
		-> babysat_update_step
	{
		auto*       pullRequest = aState.Paused ? nullptr : find_active(aState, aItem.Ref);
		const auto& head        = aItem.Facts.Waiting.Head;
		if (pullRequest == nullptr || pullRequest->Role != babysat_role::reviewed || head.empty()) {
			return { .State = std::move(aState), .MarkSeen = false };
		}
		auto update = babysat_update{
			.Head           = head,
			.Returning      = aFacts.Returning,
			.Classified     = aClassification.Verdict == update_verdict::computed,
			.Changed        = static_cast<std::uint32_t>(aClassification.Changed),
			.Interesting    = static_cast<std::uint32_t>(aClassification.Interesting),
			.Commits        = aFacts.Commits,
			.OnlyMergedBase = aFacts.OnlyMergedBase,
			.Seen           = false,
			.PriorSeen      = aItem.Facts.SeenHead,
			.ShownAsNew     = false,
		};
		// AC08. A dismissed approval or a new request keeps the row where it
		// is: Approve again, or my review, is mine to give.
		update.Seen = aClassification.uninteresting() && review_followup_for(aItem) == review_followup::seen && aItem.Facts.SeenHead != head;
		auto event  = babysat_event{ .Decision = babysat_decision::quiet, .Reason = babysat_reason::update_unclassified, .Names = { short_head(head) } };
		if (update.Classified && update.Interesting == 0U) {
			event.Reason = babysat_reason::update_uninteresting;
			event.Count  = update.Changed;
		} else if (update.Classified) {
			event.Reason = babysat_reason::update_interesting;
			event.Names.push_back(std::to_string(update.Interesting) + " of " + std::to_string(update.Changed));
		}
		if (update.Classified) {
			for (const auto& file : aClassification.Files) {
				if (file.Changed && file.Uninteresting) {
					update.Uninteresting.push_back({ .Path = file.Path, .Reason = *file.Uninteresting });
				}
			}
		}
		auto text = babysat_text(event, pullRequest->Base);
		if (update.Seen) {
			text += "; marked seen for you";
		}
		const auto entry = babysat_log_entry{ .At = aNow, .Kind = babysat_log_kind::quiet, .Reason = event.Reason, .Text = std::move(text) };
		append_babysat_log(pullRequest->Log, std::span{ &entry, 1U });
		const auto seen            = update.Seen;
		pullRequest->Memory.Update = std::move(update);
		return { .State = std::move(aState), .MarkSeen = seen };
	}

	auto babysat_carry_reason(const babysitting_state& aState, const pull_request_ref& aRef, const std::string_view aHead, const std::string_view aPath)
		-> std::optional<uninteresting_reason>
	{
		const auto pullRequest = std::ranges::find(aState.PullRequests, aRef, &babysat_pull_request::Ref);
		if (pullRequest == aState.PullRequests.end() || pullRequest->EndedAt || !pullRequest->Memory.Update) {
			return std::nullopt;
		}
		const auto& update = *pullRequest->Memory.Update;
		if (update.Head != aHead || update.ShownAsNew || !update.Classified) {
			return std::nullopt;
		}
		const auto file = std::ranges::find(update.Uninteresting, aPath, &babysat_uninteresting_file::Path);
		return file == update.Uninteresting.end() ? std::nullopt : std::optional{ file->Reason };
	}

	auto note_babysat_returning(babysitting_state aState, const pull_request_ref& aRef, std::string aHead, std::string aBase) -> babysitting_state
	{
		auto* pullRequest = find_active(aState, aRef);
		if (pullRequest != nullptr && pullRequest->Role == babysat_role::reviewed && !aHead.empty() && !aBase.empty()) {
			pullRequest->ReturningHead = std::move(aHead);
			pullRequest->ReturningBase = std::move(aBase);
		}
		return aState;
	}

	auto babysat_updates_due(const babysitting_state& aState) -> std::vector<pull_request_ref>
	{
		auto due = std::vector<pull_request_ref>{ };
		if (aState.Paused) {
			return due;
		}
		for (const auto& pullRequest : aState.PullRequests) {
			const auto& memory = pullRequest.Memory;
			if (pullRequest.Role == babysat_role::reviewed && !pullRequest.EndedAt && memory.Baseline && !memory.Head.empty() && (!memory.Update || memory.Update->Head != memory.Head)) {
				due.push_back(pullRequest.Ref);
			}
		}
		return due;
	}

	auto show_babysat_update_as_new(babysitting_state aState, const pull_request_ref& aRef, const std::int64_t aNow) -> babysat_shown_as_new
	{
		auto* pullRequest = find_active(aState, aRef);
		if (pullRequest == nullptr || !pullRequest->Memory.Update || pullRequest->Memory.Update->ShownAsNew) {
			return { .State = std::move(aState), .RestoreSeen = std::nullopt };
		}
		auto& update      = *pullRequest->Memory.Update;
		update.ShownAsNew = true;
		auto restore      = update.Seen ? std::optional{ update.PriorSeen } : std::nullopt;
		log_lifecycle(*pullRequest, babysat_reason::update_shown_as_new, aNow);
		return { .State = std::move(aState), .RestoreSeen = std::move(restore) };
	}

	auto babysat_update_shown_as_seen(const babysat_pull_request& aPullRequest, const std::string_view aHead) noexcept -> bool
	{
		const auto& update = aPullRequest.Memory.Update;
		return update && !update->ShownAsNew && update->Seen && !aHead.empty() && update->Head == aHead;
	}

	auto babysat_update_note(const babysat_pull_request& aPullRequest, const std::string_view aHead) -> std::string
	{
		const auto& update = aPullRequest.Memory.Update;
		if (aPullRequest.Role != babysat_role::reviewed || !update || update->ShownAsNew || !update->Classified || aHead.empty() || update->Head != aHead) {
			return { };
		}
		if (update->Interesting > 0U) {
			return std::to_string(update->Interesting) + " of " + std::to_string(update->Changed) + " changed files are new to you.";
		}
		const auto base   = aPullRequest.Base.empty() ? std::string{ "the base" } : aPullRequest.Base;
		const auto merged = update->OnlyMergedBase && update->Commits > 0U;
		const auto what   = merged ? counted_commits(update->Commits) + " only merged " + base : std::string{ "nothing in the new commits is new to you" };
		if (update->Seen) {
			return "Up to date: " + what + ". Marked seen for you.";
		}
		// AC08. Still mine to answer; the sentence still says the update was
		// not.
		return merged ? "The " + what + "." : std::string{ "Nothing in the new commits is new to you." };
	}
} // namespace bpr::core
