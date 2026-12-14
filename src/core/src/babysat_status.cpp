#include "bpr/core/babysat_status.hpp"

#include "bpr/core/babysat_author_preparation.hpp"
#include "bpr/core/babysitting_preparation.hpp"
#include "bpr/core/feedback_evaluation.hpp"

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

		/// The raises `decide_babysat` keeps among the remembered conditions.
		[[nodiscard]] auto condition_raise(const babysat_reason aReason) noexcept -> bool
		{
			switch (aReason) {
			case babysat_reason::failing:
			case babysat_reason::failed_again:
			case babysat_reason::merge_limit:
			case babysat_reason::did_not_finish:
			case babysat_reason::failing_last_in_way:
			case babysat_reason::conflicts:
			case babysat_reason::must_merge_base:
			case babysat_reason::ready:               return true;
			default:                                  return false;
			}
		}

		[[nodiscard]] auto failing_reason(const babysat_reason aReason) noexcept -> bool
		{
			return aReason == babysat_reason::failing || aReason == babysat_reason::did_not_finish || aReason == babysat_reason::failed_again
				|| aReason == babysat_reason::failing_last_in_way;
		}

		[[nodiscard]] auto logged_raise(const babysat_pull_request& aPullRequest, const babysat_reason aReason, const std::int64_t aSince = 0) noexcept -> bool
		{
			return std::ranges::any_of(aPullRequest.Log, [&](const babysat_log_entry& aEntry) { return aEntry.Kind == babysat_log_kind::raise && aEntry.Reason == aReason && aEntry.At >= aSince; });
		}

		[[nodiscard]] auto awaiting_me(const babysat_read& aRead) noexcept -> bool
		{
			return aRead.AwaitingReply.value_or(0U) > 0U || aRead.Decision == std::optional{ queue_review_decision::changes_requested };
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

		[[nodiscard]] auto plural(const std::uint64_t aCount, const std::string_view aOne, const std::string_view aMany) -> std::string
		{
			return std::to_string(aCount) + " " + std::string(aCount == 1U ? aOne : aMany);
		}

		[[nodiscard]] auto duration_text(const std::int64_t aSeconds) -> std::string
		{
			const auto seconds = static_cast<std::uint64_t>(std::max<std::int64_t>(aSeconds, 0));
			const auto minutes = seconds / 60U;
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

		[[nodiscard]] auto move_words(const authored_next_move aMove) noexcept -> std::string_view
		{
			switch (aMove) {
			case authored_next_move::returned:   return "Returned";
			case authored_next_move::failing:    return "Failing";
			case authored_next_move::blocked:    return "Blocked";
			case authored_next_move::ready:      return "Ready";
			case authored_next_move::unread:     return "Unread comments";
			case authored_next_move::unassigned: return "No reviewer yet";
			case authored_next_move::draft:      return "Draft";
			case authored_next_move::waiting:    return "Waiting on reviewers";
			case authored_next_move::checking:   return "Checking";
			case authored_next_move::quiet:      return "Quiet";
			case authored_next_move::unknown:    return "Not known yet";
			}
			return "Not known yet";
		}

		[[nodiscard]] auto verdict_words(const babysat_failure_verdict aVerdict) noexcept -> std::string_view
		{
			switch (aVerdict) {
			case babysat_failure_verdict::flaky:     return "The agent says it is flaky";
			case babysat_failure_verdict::unrelated: return "The agent says it is unrelated to this change";
			case babysat_failure_verdict::caused:    return "The agent says this change caused it";
			case babysat_failure_verdict::none:      break;
			}
			return "The agent's answer";
		}

		/// Each reviewer's standing verdict, newest review last, by login.
		struct reviews
		{
			std::vector<std::string> Approved, ChangesRequested;
		};

		[[nodiscard]] auto standing_reviews(const babysat_read& aRead) -> reviews
		{
			auto activity = std::vector<const babysat_activity*>{ };
			for (const auto& item : aRead.Activity) {
				if (!item.Mine && (item.Kind == babysat_activity_kind::approval || item.Kind == babysat_activity_kind::changes_requested || item.Kind == babysat_activity_kind::dismissal)) {
					activity.push_back(&item);
				}
			}
			std::ranges::sort(activity, [](const auto* aLeft, const auto* aRight) { return std::tie(aLeft->At, aLeft->Id) < std::tie(aRight->At, aRight->Id); });
			auto latest = std::vector<std::pair<std::string, babysat_activity_kind>>{ };
			for (const auto* item : activity) {
				const auto found = std::ranges::find(latest, item->Login, &std::pair<std::string, babysat_activity_kind>::first);
				if (found == latest.end()) {
					latest.emplace_back(item->Login, item->Kind);
				} else {
					found->second = item->Kind;
				}
			}
			auto result = reviews{ };
			for (const auto& [login, kind] : latest) {
				if (kind == babysat_activity_kind::approval) {
					result.Approved.push_back(login);
				} else if (kind == babysat_activity_kind::changes_requested) {
					result.ChangesRequested.push_back(login);
				}
			}
			std::ranges::sort(result.Approved);
			std::ranges::sort(result.ChangesRequested);
			return result;
		}

		[[nodiscard]] auto find_answer(const std::span<const babysat_prepared_answer> aAnswers, const babysat_preparation_kind aKind, const std::string& aSubject, const std::string& aHead)
			-> const babysat_prepared_answer*
		{
			const auto found = std::ranges::find_if(aAnswers, [&](const babysat_prepared_answer& aAnswer) {
				return aAnswer.Kind == aKind && (aKind != babysat_preparation_kind::check_failure || aAnswer.Subject == aSubject) && (aHead.empty() || aAnswer.Head == aHead);
			});
			return found == aAnswers.end() ? nullptr : &*found;
		}

		[[nodiscard]] auto claim(const babysat_prepared_answer& aAnswer, const std::string_view aLead) -> babysat_status_line
		{
			return { .Text = std::string(aLead) + (aAnswer.Summary.empty() ? std::string{ } : ": " + aAnswer.Summary), .Claim = true, .Full = aAnswer.Text };
		}

		[[nodiscard]] auto checks_line(const std::vector<babysat_check>& aChecks) -> std::string
		{
			if (aChecks.empty()) {
				return "Checks: none";
			}
			auto passed = std::size_t{ 0U }, failed = std::size_t{ 0U }, running = std::size_t{ 0U }, optional = std::size_t{ 0U }, other = std::size_t{ 0U };
			for (const auto& check : aChecks) {
				if (unfinished(check.Conclusion)) {
					++running;
				} else if (babysat_check_failed(check.Conclusion)) {
					++(counts_as_required(check) ? failed : optional);
				} else if (check.Conclusion == babysat_check_conclusion::passed) {
					++passed;
				} else {
					++other;
				}
			}
			auto parts = std::vector<std::string>{ };
			if (passed > 0U) {
				parts.push_back(std::to_string(passed) + " passed");
			}
			if (failed > 0U) {
				parts.push_back(std::to_string(failed) + " failed");
			}
			if (optional > 0U) {
				parts.push_back(std::to_string(optional) + " optional failed");
			}
			if (running > 0U) {
				parts.push_back(std::to_string(running) + " running");
			}
			if (other > 0U) {
				parts.push_back(std::to_string(other) + " skipped");
			}
			auto text = std::string{ "Checks: " };
			for (std::size_t index = 0U; index < parts.size(); ++index) {
				text += (index == 0U ? "" : ", ") + parts[index];
			}
			return text;
		}

		[[nodiscard]] auto reviews_line(const babysat_read& aRead) -> std::string
		{
			const auto standing = standing_reviews(aRead);
			auto       parts    = std::vector<std::string>{ };
			if (!standing.Approved.empty()) {
				parts.push_back("approved by " + joined(standing.Approved));
			}
			if (!standing.ChangesRequested.empty()) {
				parts.push_back("changes requested by " + joined(standing.ChangesRequested));
			}
			if (!aRead.AwaitedReviewers.empty()) {
				parts.push_back("awaiting " + joined(aRead.AwaitedReviewers));
			}
			if (aRead.AwaitingReply.value_or(0U) > 0U) {
				parts.push_back(plural(*aRead.AwaitingReply, "conversation awaits", "conversations await") + " your reply");
			}
			if (parts.empty()) {
				return aRead.Decision == std::optional{ queue_review_decision::none } ? "Reviews: none required" : "Reviews: none yet";
			}
			auto text = std::string{ "Reviews: " };
			for (std::size_t index = 0U; index < parts.size(); ++index) {
				text += (index == 0U ? "" : "; ") + parts[index];
			}
			return text;
		}

		[[nodiscard]] auto branch_line(const babysat_read& aRead) -> std::string
		{
			const auto base = aRead.Base.empty() ? std::string{ "the base" } : aRead.Base;
			if (aRead.Draft) {
				return "Branch: a draft, against " + base;
			}
			switch (aRead.Merge) {
			case queue_merge_state::behind:    return "Branch: behind " + base;
			case queue_merge_state::conflicts: return "Branch: conflicts with " + base;
			case queue_merge_state::unknown:   return "Branch: GitHub has not worked out how it stands to " + base + " yet";
			case queue_merge_state::draft:     return "Branch: a draft, against " + base;
			case queue_merge_state::clean:
			case queue_merge_state::hooks:
			case queue_merge_state::blocked:
			case queue_merge_state::unstable:  break;
			}
			return "Branch: not behind " + base;
		}

		[[nodiscard]] auto response_line(const babysat_response& aResponse) -> std::string
		{
			switch (aResponse.Stage) {
			case babysat_response_stage::none:           return "Response: none started";
			case babysat_response_stage::proposal_ready: return "Response: a proposal is ready for your decision";
			case babysat_response_stage::result_ready:
				return "Response: " + plural(aResponse.Files, "file", "files") + " changed and " + plural(aResponse.Replies, "reply", "replies") + " drafted, ready to publish";
			case babysat_response_stage::published: return "Response: published, waiting on reviewers";
			}
			return "Response: none started";
		}

		[[nodiscard]] auto press_subject(const babysat_act& aAct) -> std::string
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

		/// The status's button for the first of `aRaises` in the table's order.
		struct choice
		{
			babysat_button                Button = babysat_button::check_now;
			std::optional<babysat_reason> Raise;
			std::string                   Will;
			std::optional<babysat_act>    Act;
		};

		[[nodiscard]] auto has(const std::vector<babysat_condition>& aRaises, const babysat_reason aReason) noexcept -> const babysat_condition*
		{
			const auto found = std::ranges::find(aRaises, aReason, &babysat_condition::Reason);
			return found == aRaises.end() ? nullptr : &*found;
		}

		[[nodiscard]] auto check_now(std::optional<babysat_reason> aRaise, std::string aWill = "Reads the pull request on GitHub now.") -> choice
		{
			return { .Button = babysat_button::check_now, .Raise = aRaise, .Will = std::move(aWill), .Act = std::nullopt };
		}

		[[nodiscard]] auto choose_failing(const std::vector<babysat_condition>& aRaises, const babysat_pull_request& aPullRequest, const std::optional<babysat_read>& aRead,
										  const std::span<const babysat_prepared_answer> aAnswers) -> choice
		{
			const auto head = aRead ? aRead->Head : aPullRequest.Memory.Head;
			// The table: a check that did not finish, or that the agent says is
			// flaky or unrelated, is rerun; one this change caused, or with no
			// answer, is fixed. A check also failing on the base is unrelated
			// by what was observed.
			const auto wantsRerun = [&](const babysat_condition& aCondition) {
				if (aCondition.Reason == babysat_reason::did_not_finish || aCondition.Reason == babysat_reason::failing_last_in_way) {
					return true;
				}
				const auto* answer = find_answer(aAnswers, babysat_preparation_kind::check_failure, aCondition.Subject, head);
				return answer != nullptr && (answer->Verdict == babysat_failure_verdict::flaky || answer->Verdict == babysat_failure_verdict::unrelated);
			};
			const babysat_condition* fix   = nullptr;
			const babysat_condition* rerun = nullptr;
			for (const auto& condition : aRaises) {
				if (!failing_reason(condition.Reason)) {
					continue;
				}
				if (!wantsRerun(condition)) {
					fix = fix != nullptr ? fix : &condition;
				} else {
					rerun = rerun != nullptr ? rerun : &condition;
				}
			}
			if (fix != nullptr) {
				return { .Button = babysat_button::fix_failure, .Raise = fix->Reason, .Will = "Opens Fix the failure on " + fix->Subject + " in Address feedback.", .Act = std::nullopt };
			}
			if (!aRead) {
				return check_now(rerun->Reason, "Reads the pull request on GitHub now; then Rerun can be pressed.");
			}
			const auto check = std::ranges::find(aRead->Checks, rerun->Subject, &babysat_check::Name);
			if (check == aRead->Checks.end() || check->Rerun.empty() || aRead->MayRerun == std::optional{ false }) {
				const auto why = aRead->MayRerun == std::optional{ false } ? babysat_act_refusal::not_permitted : babysat_act_refusal::no_rerun_offered;
				return { .Button = babysat_button::open_on_github,
						 .Raise  = rerun->Reason,
						 .Will   = "Opens the pull request on GitHub to rerun " + rerun->Subject + " there: " + std::string(explanation(why)) + ".",
						 .Act    = std::nullopt };
			}
			return {
				.Button = babysat_button::rerun,
				.Raise  = rerun->Reason,
				.Will   = "Reruns the failed jobs of " + rerun->Subject + " on GitHub, once.",
				.Act    = babysat_act{ .Kind = babysat_act_kind::rerun_check, .Head = aRead->Head, .Check = check->Name, .Rerun = check->Rerun, .Pressed = true },
			};
		}

		[[nodiscard]] auto merge_will(const babysat_read& aRead) -> std::string
		{
			const auto base     = aRead.Base.empty() ? std::string{ "the base" } : aRead.Base;
			auto       will     = "Merges " + base + " into the branch on GitHub, never a rebase. Checks run again";
			const auto approved = standing_reviews(aRead).Approved;
			if (approved.empty()) {
				return will + ".";
			}
			const auto whose = joined(approved) + (approved.size() == 1U ? "'s approval" : "'s approvals");
			if (!aRead.DismissesApprovals.has_value()) {
				return will + ", and " + whose + " may be dismissed: whether the repository dismisses approvals cannot be read.";
			}
			return *aRead.DismissesApprovals ? will + ", and " + whose + " will be dismissed." : will + "; approvals stay.";
		}

		[[nodiscard]] auto choose(const std::vector<babysat_condition>& aRaises, const babysat_pull_request& aPullRequest, const std::optional<babysat_read>& aRead,
								  const std::span<const babysat_prepared_answer> aAnswers, const babysat_response& aResponse) -> choice
		{
			if (has(aRaises, babysat_reason::not_watched) != nullptr) {
				return check_now(babysat_reason::not_watched);
			}
			if (aResponse.Stage == babysat_response_stage::proposal_ready) {
				return { .Button = babysat_button::address_feedback, .Raise = has(aRaises, babysat_reason::returned) != nullptr ? std::optional{ babysat_reason::returned } : std::nullopt, .Will = "Opens Address feedback on the proposal.", .Act = std::nullopt };
			}
			if (aResponse.Stage == babysat_response_stage::result_ready) {
				return { .Button = babysat_button::address_feedback, .Raise = std::nullopt, .Will = "Opens Address feedback on the changes and replies ready to publish.", .Act = std::nullopt };
			}
			if (has(aRaises, babysat_reason::returned) != nullptr) {
				return { .Button = babysat_button::address_feedback, .Raise = babysat_reason::returned, .Will = "Opens Address feedback at its current stage.", .Act = std::nullopt };
			}
			if (has(aRaises, babysat_reason::conflicts) != nullptr) {
				return { .Button = babysat_button::open_conflict, .Raise = babysat_reason::conflicts, .Will = "Opens the local draft at Merge target in, to resolve the conflict.", .Act = std::nullopt };
			}
			if (std::ranges::any_of(aRaises, [](const babysat_condition& aCondition) { return failing_reason(aCondition.Reason); })) {
				return choose_failing(aRaises, aPullRequest, aRead, aAnswers);
			}
			for (const auto reason : { babysat_reason::must_merge_base, babysat_reason::merge_limit }) {
				if (has(aRaises, reason) == nullptr) {
					continue;
				}
				if (!aRead || aRead->BaseHead.empty() || aRead->Merge != queue_merge_state::behind) {
					return check_now(reason, "Reads the pull request on GitHub now; then Merge the base in can be pressed.");
				}
				return {
					.Button = babysat_button::merge_base,
					.Raise  = reason,
					.Will   = merge_will(*aRead),
					.Act    = babysat_act{ .Kind = babysat_act_kind::merge_base, .Head = aRead->Head, .BaseHead = aRead->BaseHead, .Pressed = true },
				};
			}
			if (has(aRaises, babysat_reason::still_waiting) != nullptr) {
				if (!aRead || aRead->AwaitedReviewers.empty()) {
					return check_now(babysat_reason::still_waiting, "Reads the pull request on GitHub now; then Ask again can be pressed.");
				}
				auto reviewers = aRead->AwaitedReviewers;
				std::ranges::sort(reviewers);
				reviewers.erase(std::ranges::unique(reviewers).begin(), reviewers.end());
				return {
					.Button = babysat_button::ask_again,
					.Raise  = babysat_reason::still_waiting,
					.Will   = "Asks " + joined(reviewers) + " again for " + (reviewers.size() == 1U ? "a review." : "their reviews."),
					.Act    = babysat_act{ .Kind = babysat_act_kind::ask_again, .Head = aRead->Head, .Reviewers = std::move(reviewers), .Pressed = true },
				};
			}
			if (has(aRaises, babysat_reason::ready) != nullptr) {
				return { .Button = babysat_button::open_on_github, .Raise = babysat_reason::ready, .Will = "Opens the pull request on GitHub; merging it stays there.", .Act = std::nullopt };
			}
			return check_now(std::nullopt);
		}

		[[nodiscard]] auto wrong_lines(const std::vector<babysat_condition>& aRaises, const babysat_pull_request& aPullRequest, const std::optional<babysat_read>& aRead,
									   const std::span<const babysat_prepared_answer> aAnswers, const babysat_response& aResponse, const std::int64_t aNow) -> std::vector<babysat_status_line>
		{
			const auto base  = aPullRequest.Base.empty() ? std::string{ "the base" } : aPullRequest.Base;
			const auto head  = aRead ? aRead->Head : aPullRequest.Memory.Head;
			auto       lines = std::vector<babysat_status_line>{ };
			const auto line  = [&lines](std::string aText) { lines.push_back({ .Text = std::move(aText), .Claim = false, .Full = { } }); };
			if (aResponse.Stage == babysat_response_stage::proposal_ready) {
				line("A proposal is ready" + (aResponse.Questions == 0U ? std::string{ } : ": " + plural(aResponse.Questions, "question needs", "questions need") + " your answer"));
			} else if (aResponse.Stage == babysat_response_stage::result_ready) {
				line(plural(aResponse.Files, "file", "files") + " changed and " + plural(aResponse.Replies, "reply", "replies") + " drafted, ready for you to publish");
			}
			for (const auto& raise : aRaises) {
				switch (raise.Reason) {
				case babysat_reason::not_watched:
					line("Not watched: GitHub could not be read" + (aPullRequest.Memory.UnreadableSince ? " for " + duration_text(aNow - *aPullRequest.Memory.UnreadableSince) : std::string{ }));
					break;
				case babysat_reason::failing:             line(raise.Subject + " failed"); break;
				case babysat_reason::did_not_finish:      line(raise.Subject + " did not finish"); break;
				case babysat_reason::failed_again:        line(raise.Subject + " failed again after a rerun"); break;
				case babysat_reason::failing_last_in_way: line(raise.Subject + " failed, and also fails on " + base + "; it is the last thing in the way"); break;
				case babysat_reason::conflicts:           line("Conflicts with " + base); break;
				case babysat_reason::must_merge_base:     line("Behind " + base + ", which must be merged in"); break;
				case babysat_reason::merge_limit:         line(base + " was merged in " + std::to_string(maximum_babysat_merges) + " times in 24 hours; babysitting stopped merging it"); break;
				case babysat_reason::ready:               line("Ready to merge"); break;
				case babysat_reason::returned:            {
					auto text = std::string{ "Returned" };
					if (aRead) {
						const auto standing = standing_reviews(*aRead);
						if (!standing.ChangesRequested.empty()) {
							text += ": " + joined(standing.ChangesRequested) + " requested changes";
						}
						if (aRead->AwaitingReply.value_or(0U) > 0U) {
							text += (standing.ChangesRequested.empty() ? ": " : "; ") + plural(*aRead->AwaitingReply, "conversation awaits", "conversations await") + " your reply";
						}
					}
					line(std::move(text));
					if (const auto* answer = find_answer(aAnswers, babysat_preparation_kind::evaluate_feedback, { }, head)) {
						lines.push_back(claim(*answer, "The agent's proposal"));
					}
					break;
				}
				case babysat_reason::still_waiting: {
					const auto awaited = aRead ? aRead->AwaitedReviewers : std::vector<std::string>{ };
					const auto since   = aPullRequest.Memory.LastMovementAt;
					line("Waiting on " + (awaited.empty() ? std::string{ "reviewers" } : joined(awaited)) + (since ? " for " + duration_text(aNow - *since) : std::string{ }));
					break;
				}
				default: break;
				}
				if (failing_reason(raise.Reason)) {
					if (const auto* answer = find_answer(aAnswers, babysat_preparation_kind::check_failure, raise.Subject, head)) {
						lines.push_back(claim(*answer, verdict_words(answer->Verdict)));
					}
				}
			}
			return lines;
		}
	} // namespace

	auto label(const babysat_button aButton) noexcept -> std::string_view
	{
		switch (aButton) {
		case babysat_button::check_now:        return "Check now";
		case babysat_button::rerun:            return "Rerun";
		case babysat_button::fix_failure:      return "Fix the failure";
		case babysat_button::address_feedback: return "Address feedback";
		case babysat_button::merge_base:       return "Merge the base in";
		case babysat_button::open_conflict:    return "Open the conflict";
		case babysat_button::ask_again:        return "Ask again";
		case babysat_button::open_on_github:   return "Open on GitHub";
		}
		return "Check now";
	}

	auto name(const babysat_button aButton) noexcept -> std::string_view
	{
		switch (aButton) {
		case babysat_button::check_now:        return "check_now";
		case babysat_button::rerun:            return "rerun";
		case babysat_button::fix_failure:      return "fix_failure";
		case babysat_button::address_feedback: return "address_feedback";
		case babysat_button::merge_base:       return "merge_base";
		case babysat_button::open_conflict:    return "open_conflict";
		case babysat_button::ask_again:        return "ask_again";
		case babysat_button::open_on_github:   return "open_on_github";
		}
		return "unknown";
	}

	auto babysat_standing_raises(const babysat_pull_request& aPullRequest, const std::optional<babysat_read>& aRead) -> std::vector<babysat_condition>
	{
		auto raises = std::vector<babysat_condition>{ };
		if (aPullRequest.EndedAt) {
			return raises;
		}
		const auto& memory = aPullRequest.Memory;
		for (const auto& condition : memory.Conditions) {
			if (condition_raise(condition.Reason)) {
				raises.push_back(condition);
			}
		}
		if (memory.NotWatchedRaised) {
			raises.push_back({ .Reason = babysat_reason::not_watched, .Subject = { } });
		}
		// Returned stands while the round that raised it is mine to answer.
		if (memory.RoundRaised && logged_raise(aPullRequest, babysat_reason::returned) && (!aRead || awaiting_me(*aRead))) {
			raises.push_back({ .Reason = babysat_reason::returned, .Subject = { } });
		}
		// Still waiting stands while nothing moved since it was raised and
		// reviewers are still awaited.
		if (aPullRequest.Options.RaiseStillWaiting && memory.WaitDecidedFor && memory.WaitDecidedFor == memory.LastMovementAt
			&& logged_raise(aPullRequest, babysat_reason::still_waiting, *memory.LastMovementAt) && (!aRead || !aRead->AwaitedReviewers.empty())) {
			raises.push_back({ .Reason = babysat_reason::still_waiting, .Subject = { } });
		}
		std::ranges::sort(raises);
		return raises;
	}

	auto babysat_status_of(const babysat_pull_request& aPullRequest, const std::optional<babysat_read>& aRead, const std::span<const babysat_prepared_answer> aAnswers,
						   const babysat_response& aResponse, const std::optional<authored_next_move> aMove, const std::int64_t aNow) -> babysat_status
	{
		const auto raises = babysat_standing_raises(aPullRequest, aRead);
		auto       status = babysat_status{ .Ref = aPullRequest.Ref, .Title = aPullRequest.Title, .Raised = !aPullRequest.EndedAt && (!raises.empty() || aResponse.Stage == babysat_response_stage::proposal_ready || aResponse.Stage == babysat_response_stage::result_ready), .ReadAt = aPullRequest.Memory.LastReadAt };
		if (aMove) {
			status.Standing.push_back("Move: " + std::string(move_words(*aMove)));
		}
		if (aRead) {
			status.Standing.push_back(checks_line(aRead->Checks));
			status.Standing.push_back(reviews_line(*aRead));
			status.Standing.push_back(branch_line(*aRead));
		} else {
			status.Standing.emplace_back("Not read yet since BetterPullReview started");
			if (!aPullRequest.Memory.Checks.empty()) {
				status.Standing.push_back(checks_line(aPullRequest.Memory.Checks) + ", as last read");
			}
		}
		status.Standing.push_back(response_line(aResponse));
		status.Wrong  = wrong_lines(raises, aPullRequest, aRead, aAnswers, aResponse, aNow);
		auto chosen   = aPullRequest.EndedAt ? check_now(std::nullopt, "Babysitting ended; nothing is read.") : choose(raises, aPullRequest, aRead, aAnswers, aResponse);
		status.Button = chosen.Button;
		status.Raise  = chosen.Raise;
		status.Will   = std::move(chosen.Will);
		status.Act    = std::move(chosen.Act);
		return status;
	}

	auto finish_babysat_workflow(babysat_pull_request& aPull, const babysat_workflow& aBefore, const babysat_workflow& aAfter, const bool aLooking, const std::int64_t aNow) -> std::string
	{
		if (aPull.EndedAt || aPull.Role != babysat_role::authored || aLooking || !aBefore.Running || aAfter.Running
			|| aBefore.Ref != aPull.Ref || aAfter.Ref != aPull.Ref || aAfter.Head.empty() || aBefore.Head != aAfter.Head
			|| (!aPull.Memory.Head.empty() && aPull.Memory.Head != aAfter.Head)) {
			return { };
		}
		const auto& response = aAfter.Response;
		if (response.Stage != babysat_response_stage::proposal_ready && response.Stage != babysat_response_stage::result_ready) {
			return { };
		}
		const auto text  = response.Stage == babysat_response_stage::proposal_ready
			? std::string{ "A proposal is ready for your decision" }
			: plural(response.Files, "file", "files") + " changed and " + plural(response.Replies, "reply", "replies") + " drafted, ready for you to publish";
		const auto entry = babysat_log_entry{ .At = aNow, .Kind = babysat_log_kind::raise, .Reason = babysat_reason::prepared, .Text = response.Stage == babysat_response_stage::proposal_ready ? "Proposal ready" : plural(response.Files, "file", "files") + " changed, " + plural(response.Replies, "reply", "replies") + " drafted" };
		append_babysat_log(aPull.Log, std::span{ &entry, 1U });
		return "#" + std::to_string(aPull.Ref.Number) + ": " + text;
	}

	auto babysat_status_with_workflow(const babysitting_state& aState, const babysat_pull_request& aPull, const std::optional<babysat_read>& aRead,
									  const std::span<const babysat_workflow> aWorkflows, const std::optional<authored_next_move> aMove, const std::int64_t aNow) -> babysat_status
	{
		const auto& head     = aRead ? aRead->Head : aPull.Memory.Head;
		const auto  seen     = std::ranges::find(aWorkflows, aPull.Ref, &babysat_workflow::Ref);
		const auto  known    = seen != aWorkflows.end() && (head.empty() || seen->Head == head);
		auto        response = known ? seen->Response : babysat_response{ };
		auto        answers  = std::vector<babysat_prepared_answer>{ };
		for (const auto& run : babysat_prepared_answers(aState, aPull.Ref)) {
			if (run.Head.empty() || run.Head != head || run.StartedAt < aPull.StartedAt) {
				continue;
			}
			auto answer = babysat_prepared_answer{ .Kind = run.Kind, .Subject = run.Subject, .Head = run.Head, .Summary = run.Answer.substr(0, run.Answer.find('\n')), .Text = run.Answer };
			if (run.Kind == babysat_preparation_kind::check_failure) {
				const auto verdict = babysat_check_verdict(run.Answer);
				if (verdict == "flaky") {
					answer.Verdict = babysat_failure_verdict::flaky;
				} else if (verdict == "unrelated") {
					answer.Verdict = babysat_failure_verdict::unrelated;
				} else if (verdict == "caused by this change") {
					answer.Verdict = babysat_failure_verdict::caused;
				}
			}
			if (run.Kind == babysat_preparation_kind::evaluate_feedback && run.Feedback) {
				const auto evaluation = read_feedback_evaluation(run.Answer, run.Feedback->Asked);
				if (evaluation.Malformed || evaluation.Proposals.empty()) {
					continue;
				}
				answer.Summary.clear();
				auto questions = std::uint32_t{ 0U };
				for (const auto& item : evaluation.Proposals) {
					if (!answer.Summary.empty()) {
						answer.Summary += "\n";
					}
					auto label = std::string{ stable_name(item.Verdict) };
					std::ranges::replace(label, '_', ' ');
					answer.Summary += label + " — " + item.Reason;
					if (item.Verdict == feedback_verdict::needs_your_answer) {
						++questions;
					}
				}
				answer.Text = evaluation.Prose.empty() ? answer.Summary : evaluation.Prose;
				if (!known && response.Stage == babysat_response_stage::none && aPull.Memory.RoundRaised) {
					response = { .Stage = babysat_response_stage::proposal_ready, .Questions = questions };
				}
			}
			answers.push_back(std::move(answer));
		}
		return babysat_status_of(aPull, aRead, answers, response, aMove, aNow);
	}

	auto babysat_raised_unseen(const babysat_pull_request& aPullRequest) noexcept -> bool
	{
		if (aPullRequest.EndedAt) {
			return false;
		}
		const auto since = aPullRequest.LastLookedAt;
		for (auto entry = aPullRequest.Log.rbegin(); entry != aPullRequest.Log.rend(); ++entry) {
			if (since && entry->At <= *since) {
				return false;
			}
			if (entry->Kind != babysat_log_kind::raise) {
				continue;
			}
			// A raise withdrawn after it was made no longer stands.
			const auto withdrawn = std::any_of(aPullRequest.Log.rbegin(), entry, [&entry](const babysat_log_entry& aLater) {
				return aLater.Kind == babysat_log_kind::withdrawn && aLater.Reason == entry->Reason;
			});
			if (!withdrawn) {
				return true;
			}
		}
		return false;
	}

	auto babysat_raised_unseen_count(const babysitting_state& aState) noexcept -> std::size_t
	{
		return static_cast<std::size_t>(std::ranges::count_if(aState.PullRequests, [](const babysat_pull_request& aPullRequest) { return babysat_raised_unseen(aPullRequest); }));
	}

	auto confirm_babysat_press(const babysitting_state& aState, const pull_request_ref& aRef, const babysat_act& aAct, const babysat_read& aRead, const babysat_local_commits aLocal)
		-> babysat_act_refusal
	{
		const auto found = std::ranges::find_if(aState.PullRequests, [&aRef](const babysat_pull_request& aPullRequest) { return aPullRequest.Ref == aRef && !aPullRequest.EndedAt; });
		if (!aAct.Pressed || found == aState.PullRequests.end()) {
			return babysat_act_refusal::no_grant;
		}
		if (aRead.State != babysat_pull_request_state::open || aRead.Head != aAct.Head) {
			return babysat_act_refusal::changed;
		}
		// Never sent twice: a write whose answer was lost is not sent again
		// for the same head, whatever the read says.
		const auto subject = press_subject(aAct);
		const auto lost    = std::ranges::any_of(found->Memory.Acts, [&](const babysat_act_record& aRecord) {
			return aRecord.Kind == aAct.Kind && aRecord.Subject == subject && aRecord.Head == aAct.Head && aRecord.Outcome == babysat_act_outcome::lost;
		});
		if (lost) {
			return babysat_act_refusal::already;
		}
		switch (aAct.Kind) {
		case babysat_act_kind::rerun_check: {
			const auto check = std::ranges::find(aRead.Checks, aAct.Check, &babysat_check::Name);
			if (check == aRead.Checks.end() || !babysat_check_failed(check->Conclusion)) {
				return babysat_act_refusal::changed;
			}
			if (check->Rerun.empty()) {
				return babysat_act_refusal::no_rerun_offered;
			}
			if (aRead.MayRerun == std::optional{ false }) {
				return babysat_act_refusal::not_permitted;
			}
			return check->Rerun == aAct.Rerun ? babysat_act_refusal::none : babysat_act_refusal::changed;
		}
		case babysat_act_kind::merge_base:
			if (aRead.Merge != queue_merge_state::behind || aRead.BaseHead.empty() || aRead.BaseHead != aAct.BaseHead) {
				return babysat_act_refusal::changed;
			}
			// The press is my answer about approvals; a local draft's unpushed
			// commits still hold it back (RFC-BPR-0139).
			return aLocal == babysat_local_commits::unpushed || aLocal == babysat_local_commits::unknown ? babysat_act_refusal::local_commits : babysat_act_refusal::none;
		case babysat_act_kind::ask_again: {
			const auto awaited = [&aRead](const std::string& aLogin) { return std::ranges::find(aRead.AwaitedReviewers, aLogin) != aRead.AwaitedReviewers.end(); };
			return !aAct.Reviewers.empty() && std::ranges::all_of(aAct.Reviewers, awaited) ? babysat_act_refusal::none : babysat_act_refusal::changed;
		}
		}
		return babysat_act_refusal::changed;
	}
} // namespace bpr::core
