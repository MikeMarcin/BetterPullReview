#include "bpr/core/babysitting_preparation.hpp"
#include "bpr/core/babysat_author_preparation.hpp"
#include "bpr/core/feedback_evaluation.hpp"
#include "bpr/core/feedback_items.hpp"

#include <algorithm>
#include <span>
#include <string>
#include <tuple>
#include <utility>

namespace bpr::core {
	namespace {
		[[nodiscard]] auto active(babysitting_state& aState, const pull_request_ref& aRef) noexcept -> babysat_pull_request*
		{
			const auto found = std::ranges::find_if(aState.PullRequests, [&aRef](const babysat_pull_request& aPullRequest) { return aPullRequest.Ref == aRef && !aPullRequest.EndedAt; });
			return found == aState.PullRequests.end() ? nullptr : &*found;
		}

		[[nodiscard]] auto latest(babysitting_state& aState, const pull_request_ref& aRef) noexcept -> babysat_pull_request*
		{
			// Only one babysitting per pull request is kept: a new one replaces it.
			const auto found = std::ranges::find(aState.PullRequests, aRef, &babysat_pull_request::Ref);
			return found == aState.PullRequests.end() ? nullptr : &*found;
		}

		[[nodiscard]] auto in_window(const babysat_preparation_run& aRun, const babysat_preparation_budget& aBudget, const std::int64_t aNow) noexcept -> bool
		{
			return aNow - aRun.StartedAt < aBudget.WindowSeconds;
		}

		[[nodiscard]] auto described(const babysat_preparation_run& aRun) -> std::vector<std::string>
		{
			return { std::string(label(aRun.Kind)), aRun.Subject, babysat_short_commit(aRun.Head) };
		}

		void log(babysat_pull_request& aPullRequest, const babysat_log_kind aKind, const babysat_reason aReason, std::string aText, const std::int64_t aAt)
		{
			const auto entry = babysat_log_entry{ .At = aAt, .Kind = aKind, .Reason = aReason, .Text = std::move(aText) };
			append_babysat_log(aPullRequest.Log, std::span{ &entry, 1U });
		}

		[[nodiscard]] auto minutes(const std::int64_t aSeconds) -> std::string
		{
			const auto whole = std::max<std::int64_t>(1, (aSeconds + 59) / 60);
			return std::to_string(whole) + (whole == 1 ? " minute" : " minutes");
		}

		[[nodiscard]] auto hours(const std::int64_t aSeconds) -> std::string
		{
			const auto whole = std::max<std::int64_t>(1, (aSeconds + 3599) / 3600);
			return std::to_string(whole) + (whole == 1 ? " hour" : " hours");
		}

		[[nodiscard]] auto runs(const std::uint32_t aCount) -> std::string
		{
			return std::to_string(aCount) + (aCount == 1U ? " run" : " runs");
		}
	} // namespace

	auto babysat_evaluation(const local_draft& aDraft, std::span<const babysat_preparation_run> aAnswers) -> std::optional<babysat_feedback_preview>
	{
		const auto* candidate = latest_candidate(aDraft);
		if (!candidate || !aDraft.Association) {
			return std::nullopt;
		}
		const babysat_preparation_run* latest = nullptr;
		for (const auto& run : aAnswers) {
			if (run.Kind != babysat_preparation_kind::evaluate_feedback || run.Outcome != babysat_preparation_outcome::answered || !run.Feedback || run.Discarded || !run.EndedAt
				|| run.Feedback->Draft != aDraft.Id.Value || run.Feedback->Candidate != candidate->Ordinal || run.Ref.Number <= 0
				|| (latest && latest->Id >= run.Id) || (aDraft.Evaluation && aDraft.Evaluation->At >= run.StartedAt)) {
				continue;
			}
			if (feedback_belongs_to({ .Host = run.Ref.Host, .Repository = run.Ref.Repository, .Number = static_cast<std::uint64_t>(run.Ref.Number) }, *aDraft.Association)) {
				latest = &run;
			}
		}
		if (!latest) {
			return std::nullopt;
		}
		const auto& run        = *latest;
		auto        parsed     = read_feedback_evaluation(run.Answer, run.Feedback->Asked);
		auto        evaluation = feedback_evaluation{ .Candidate = candidate->Ordinal, .Agent = "babysitting:" + std::to_string(run.Id), .AgentName = run.Agent, .Asked = run.Feedback->Asked, .Proposals = std::move(parsed.Proposals), .At = *run.EndedAt };
		if (!valid(evaluation)) {
			return std::nullopt;
		}
		return babysat_feedback_preview{ .Evaluation = std::move(evaluation), .Run = run };
	}

	auto babysat_check_question(const babysat_pull_request& aPullRequest, const babysat_event& aEvent, const std::int64_t aNow) -> std::optional<babysat_preparation_request>
	{
		if (aPullRequest.Role != babysat_role::authored || !aPullRequest.Options.Prepare || aPullRequest.EndedAt || aEvent.Decision != babysat_decision::raise || aEvent.Names.size() != 1U || aPullRequest.Memory.Head.empty()) {
			return std::nullopt;
		}
		if (aEvent.Reason != babysat_reason::failing && aEvent.Reason != babysat_reason::failed_again && aEvent.Reason != babysat_reason::did_not_finish && aEvent.Reason != babysat_reason::failing_last_in_way) {
			return std::nullopt;
		}
		const auto& name = aEvent.Names.front();
		if (name.empty() || !std::ranges::any_of(aPullRequest.Memory.Checks, [&](const babysat_check& aCheck) {
				return aCheck.Name == name && aCheck.Required.value_or(true) && babysat_check_failed(aCheck.Conclusion);
			})) {
			return std::nullopt;
		}
		return babysat_preparation_request{ .Ref = aPullRequest.Ref, .Kind = babysat_preparation_kind::check_failure, .Subject = name, .Head = aPullRequest.Memory.Head, .Cause = aNow };
	}

	auto babysat_round_question(const babysat_pull_request& aPullRequest, const std::int64_t aNow) -> std::optional<babysat_preparation_request>
	{
		const auto& memory = aPullRequest.Memory;
		if (aPullRequest.Role != babysat_role::authored || !aPullRequest.Options.Prepare || aPullRequest.EndedAt || !memory.RoundRaised || memory.Head.empty() || !memory.RoundLastAt || *memory.RoundLastAt < 0 || aNow < *memory.RoundLastAt || aNow - *memory.RoundLastAt < babysat_round_quiet_seconds) {
			return std::nullopt;
		}
		// A baseline remembers the existing round as raised to suppress
		// old notifications. Only a real Returned log entry is a cause.
		const auto raised = std::ranges::find_if(aPullRequest.Log.rbegin(), aPullRequest.Log.rend(), [](const babysat_log_entry& aEntry) {
			return aEntry.Reason == babysat_reason::new_head || (aEntry.Kind == babysat_log_kind::raise && aEntry.Reason == babysat_reason::returned);
		});
		if (raised == aPullRequest.Log.rend() || raised->Reason == babysat_reason::new_head) {
			return std::nullopt;
		}
		return babysat_preparation_request{ .Ref = aPullRequest.Ref, .Kind = babysat_preparation_kind::evaluate_feedback, .Subject = "feedback round " + std::to_string(*memory.RoundLastAt), .Head = memory.Head, .Cause = raised->At };
	}

	auto babysat_check_verdict(std::string_view aAnswer) noexcept -> std::string_view
	{
		const auto first = aAnswer.find_first_not_of(" \r\n\t*");
		if (first == std::string_view::npos) {
			return { };
		}
		aAnswer.remove_prefix(first);
		for (const std::string_view word : { "caused by this change", "unrelated", "flaky", "stale base", "cannot tell" }) {
			if (aAnswer.size() < word.size() || (aAnswer.size() > word.size() && !std::string_view{ "* \t\r\n.,:;!-" }.contains(aAnswer[word.size()]))) {
				continue;
			}
			const auto matches = std::ranges::equal(aAnswer.substr(0U, word.size()), word, [](const char aLetter, const char aExpected) {
				return aLetter == aExpected || (aLetter >= 'A' && aLetter <= 'Z' && aLetter - 'A' + 'a' == aExpected);
			});
			if (matches) {
				return word;
			}
		}
		return { };
	}

	auto label(const babysat_preparation_kind aKind) noexcept -> std::string_view
	{
		switch (aKind) {
		case babysat_preparation_kind::check_failure:     return "Why the check failed";
		case babysat_preparation_kind::evaluate_feedback: return "Evaluate feedback";
		case babysat_preparation_kind::what_changed:      return "What changed";
		case babysat_preparation_kind::was_addressed:     return "Was this addressed";
		}
		return { };
	}

	auto name(const babysat_preparation_kind aKind) noexcept -> std::string_view
	{
		switch (aKind) {
		case babysat_preparation_kind::check_failure:     return "check_failure";
		case babysat_preparation_kind::evaluate_feedback: return "evaluate_feedback";
		case babysat_preparation_kind::what_changed:      return "what_changed";
		case babysat_preparation_kind::was_addressed:     return "was_addressed";
		}
		return "unknown";
	}

	auto name(const babysat_preparation_outcome aOutcome) noexcept -> std::string_view
	{
		switch (aOutcome) {
		case babysat_preparation_outcome::running:       return "running";
		case babysat_preparation_outcome::answered:      return "answered";
		case babysat_preparation_outcome::failed:        return "failed";
		case babysat_preparation_outcome::timed_out:     return "timed_out";
		case babysat_preparation_outcome::usage_limited: return "usage_limited";
		case babysat_preparation_outcome::cancelled:     return "cancelled";
		}
		return "unknown";
	}

	auto name(const babysat_preparation_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case babysat_preparation_refusal::none:               return "none";
		case babysat_preparation_refusal::not_babysat:        return "not_babysat";
		case babysat_preparation_refusal::paused:             return "paused";
		case babysat_preparation_refusal::off:                return "off";
		case babysat_preparation_refusal::no_agent:           return "no_agent";
		case babysat_preparation_refusal::asked:              return "asked";
		case babysat_preparation_refusal::pull_request_limit: return "pull_request_limit";
		case babysat_preparation_refusal::profile_limit:      return "profile_limit";
		case babysat_preparation_refusal::spend_limit:        return "spend_limit";
		}
		return "unknown";
	}

	auto babysat_preparation_entry_point(const babysat_preparation_kind aKind) noexcept -> std::optional<agent_entry_point>
	{
		switch (aKind) {
		case babysat_preparation_kind::check_failure:     return agent_entry_point::ask_about_check;
		case babysat_preparation_kind::evaluate_feedback: return std::nullopt;
		case babysat_preparation_kind::what_changed:      return agent_entry_point::analyze_latest_upload;
		case babysat_preparation_kind::was_addressed:     return agent_entry_point::evaluate_proposed_fix;
		}
		return std::nullopt;
	}

	auto setup_agent_reports_cost(const setup_agent aAgent) noexcept -> bool
	{
		switch (aAgent) {
		case setup_agent::claude_code:        return true;
		case setup_agent::codex:              return false;
		case setup_agent::plain_text_harness: return false;
		case setup_agent::antigravity_cli:    return false;
		}
		return false;
	}

	auto babysat_preparations_in_window(const babysitting_state& aState, const std::optional<pull_request_ref>& aRef, const std::int64_t aNow) -> std::uint32_t
	{
		return static_cast<std::uint32_t>(std::ranges::count_if(aState.Preparations, [&](const babysat_preparation_run& aRun) {
			return in_window(aRun, aState.Budget, aNow) && (!aRef || aRun.Ref == *aRef);
		}));
	}

	auto babysat_preparation_spend(const babysitting_state& aState, const std::int64_t aNow) -> agent_cost
	{
		auto total = agent_cost{ 0U };
		for (const auto& run : aState.Preparations) {
			if (in_window(run, aState.Budget, aNow) && run.Cost) {
				total = std::min(maximum_agent_cost, total + *run.Cost);
			}
		}
		return total;
	}

	auto running_babysat_preparation(const babysitting_state& aState) noexcept -> const babysat_preparation_run*
	{
		const auto found = std::ranges::find(aState.Preparations, babysat_preparation_outcome::running, &babysat_preparation_run::Outcome);
		return found == aState.Preparations.end() ? nullptr : &*found;
	}

	auto find_babysat_preparation(const babysitting_state& aState, const std::uint64_t aId) noexcept -> const babysat_preparation_run*
	{
		const auto found = std::ranges::find(aState.Preparations, aId, &babysat_preparation_run::Id);
		return found == aState.Preparations.end() ? nullptr : &*found;
	}

	auto admit_babysat_preparation(const babysitting_state& aState, const babysat_preparation_request& aRequest, const babysat_preparation_facts& aFacts, const std::int64_t aNow)
		-> babysat_preparation_admission
	{
		const auto refused = [](const babysat_preparation_refusal aRefusal) { return babysat_preparation_admission{ .Refusal = aRefusal }; };
		const auto found   = std::ranges::find_if(aState.PullRequests, [&](const babysat_pull_request& aPullRequest) { return aPullRequest.Ref == aRequest.Ref && !aPullRequest.EndedAt; });
		if (found == aState.PullRequests.end()) {
			return refused(babysat_preparation_refusal::not_babysat);
		}
		if (aState.Paused) {
			return refused(babysat_preparation_refusal::paused);
		}
		if (!found->Options.Prepare) {
			return refused(babysat_preparation_refusal::off);
		}
		if (!aFacts.Agent) {
			return refused(babysat_preparation_refusal::no_agent);
		}
		// Once per subject: the same kind, subject and head is never asked
		// twice, whatever became of the run (AC05, AC07).
		if (std::ranges::any_of(aState.Preparations, [&](const babysat_preparation_run& aRun) {
				return aRun.Ref == aRequest.Ref && aRun.Kind == aRequest.Kind && aRun.Subject == aRequest.Subject && aRun.Head == aRequest.Head;
			})) {
			return refused(babysat_preparation_refusal::asked);
		}
		if (babysat_preparations_in_window(aState, aRequest.Ref, aNow) >= aState.Budget.PerPullRequest) {
			return refused(babysat_preparation_refusal::pull_request_limit);
		}
		if (babysat_preparations_in_window(aState, std::nullopt, aNow) >= aState.Budget.PerProfile) {
			return refused(babysat_preparation_refusal::profile_limit);
		}
		// Where the agent does not report cost only the counts apply (AC06).
		if (aFacts.Agent->ReportsCost && babysat_preparation_spend(aState, aNow) >= aState.Budget.Spend) {
			return refused(babysat_preparation_refusal::spend_limit);
		}
		if (aFacts.UserRunActive) {
			return { .Refusal = babysat_preparation_refusal::none, .Wait = babysat_preparation_wait::user_run };
		}
		if (running_babysat_preparation(aState) != nullptr) {
			return { .Refusal = babysat_preparation_refusal::none, .Wait = babysat_preparation_wait::one_at_a_time };
		}
		return { };
	}

	auto begin_babysat_preparation(babysitting_state aState, const babysat_preparation_request& aRequest, const babysat_preparation_facts& aFacts, const std::int64_t aNow)
		-> babysat_preparation_begun
	{
		if (!admit_babysat_preparation(aState, aRequest, aFacts, aNow).starts()) {
			return { .State = std::move(aState), .Id = 0U };
		}
		const auto id = aState.NextPreparation++;
		aState.Preparations.push_back({
			.Id        = id,
			.Ref       = aRequest.Ref,
			.Kind      = aRequest.Kind,
			.Subject   = aRequest.Subject,
			.Head      = aRequest.Head,
			.Agent     = aFacts.Agent->Name,
			.StartedAt = aNow,
			.Cause     = aRequest.Cause,
		});
		return { .State = prune_babysat_preparations(std::move(aState)), .Id = id };
	}

	auto settle_babysat_preparation(babysitting_state aState, const std::uint64_t aId, const babysat_preparation_outcome aOutcome, const std::optional<agent_cost> aCost, const std::int64_t aNow)
		-> babysitting_state
	{
		const auto found = std::ranges::find(aState.Preparations, aId, &babysat_preparation_run::Id);
		if (found == aState.Preparations.end() || found->Outcome != babysat_preparation_outcome::running || aOutcome == babysat_preparation_outcome::running) {
			return aState;
		}
		found->Outcome = aOutcome;
		found->EndedAt = std::max(aNow, found->StartedAt);
		found->Cost    = aCost;
		if (auto* pullRequest = latest(aState, found->Ref); pullRequest != nullptr) {
			const auto event = aOutcome == babysat_preparation_outcome::answered
				? babysat_event{ .Decision = babysat_decision::quiet, .Reason = babysat_reason::prepared, .Names = described(*found) }
				: babysat_event{ .Decision = babysat_decision::quiet, .Reason = babysat_reason::not_prepared, .Names = described(*found), .Count = static_cast<std::uint64_t>(aOutcome) };
			log(*pullRequest, babysat_log_kind::quiet, event.Reason, babysat_text(event, pullRequest->Base), *found->EndedAt);
		}
		return aState;
	}

	auto cancel_babysat_preparations(babysitting_state aState, const std::optional<pull_request_ref>& aRef, const std::int64_t aNow) -> babysitting_state
	{
		auto ids = std::vector<std::uint64_t>{ };
		for (const auto& run : aState.Preparations) {
			if (run.Outcome == babysat_preparation_outcome::running && (!aRef || run.Ref == *aRef)) {
				ids.push_back(run.Id);
			}
		}
		for (const auto id : ids) {
			aState = settle_babysat_preparation(std::move(aState), id, babysat_preparation_outcome::cancelled, std::nullopt, aNow);
		}
		return aState;
	}

	auto overdue_babysat_preparation(const babysitting_state& aState, const std::int64_t aNow) noexcept -> std::optional<std::uint64_t>
	{
		const auto* run = running_babysat_preparation(aState);
		if (run == nullptr || aNow - run->StartedAt < aState.Budget.TimeoutSeconds) {
			return std::nullopt;
		}
		return run->Id;
	}

	auto babysat_preparation_deadline(const babysitting_state& aState) noexcept -> std::optional<std::int64_t>
	{
		const auto* run = running_babysat_preparation(aState);
		return run == nullptr ? std::nullopt : std::optional<std::int64_t>{ run->StartedAt + aState.Budget.TimeoutSeconds };
	}

	auto note_babysat_preparation_limit(babysitting_state aState, const pull_request_ref& aRef, const babysat_preparation_refusal aRefusal, const std::int64_t aNow) -> babysitting_state
	{
		auto* pullRequest = babysat_preparation_limit(aRefusal) ? active(aState, aRef) : nullptr;
		if (pullRequest == nullptr) {
			return aState;
		}
		// One quiet note per limit in the window, not a raise (AC05).
		const auto noted = std::ranges::any_of(pullRequest->Log, [&](const babysat_log_entry& aEntry) {
			return aEntry.Reason == babysat_reason::preparation_limit && aNow - aEntry.At < aState.Budget.WindowSeconds
				&& aEntry.Text == "Agent preparation stopped for now: " + explanation(aRefusal, aState.Budget);
		});
		if (!noted) {
			log(*pullRequest, babysat_log_kind::quiet, babysat_reason::preparation_limit, "Agent preparation stopped for now: " + explanation(aRefusal, aState.Budget), aNow);
		}
		return aState;
	}

	auto discard_babysat_preparation(babysitting_state aState, const std::uint64_t aId) -> babysitting_state
	{
		const auto found = std::ranges::find(aState.Preparations, aId, &babysat_preparation_run::Id);
		if (found != aState.Preparations.end() && found->Outcome == babysat_preparation_outcome::answered) {
			found->Discarded = true;
		}
		return aState;
	}

	auto keep_babysat_prepared_answer(babysitting_state aState, const std::uint64_t aId, const std::string_view aAnswer, std::optional<babysat_prepared_feedback> aFeedback) -> babysitting_state
	{
		const auto found = std::ranges::find(aState.Preparations, aId, &babysat_preparation_run::Id);
		if (found == aState.Preparations.end() || found->Outcome != babysat_preparation_outcome::answered) {
			return aState;
		}
		auto kept = aAnswer.substr(0U, std::min(aAnswer.size(), maximum_babysat_prepared_answer_bytes));
		if (kept.size() < aAnswer.size()) {
			// Not inside a character: back off the continuation bytes and their lead.
			while (!kept.empty() && (static_cast<unsigned char>(aAnswer[kept.size()]) & 0xC0U) == 0x80U) {
				kept.remove_suffix(1U);
			}
		}
		found->Answer = std::string{ kept };
		if (found->Kind == babysat_preparation_kind::evaluate_feedback && kept.size() == aAnswer.size()) {
			found->Feedback = std::move(aFeedback);
		}
		return aState;
	}

	auto babysat_prepared_answers(const babysitting_state& aState, const pull_request_ref& aRef) -> std::vector<babysat_preparation_run>
	{
		auto answers = std::vector<babysat_preparation_run>{ };
		for (const auto& run : aState.Preparations) {
			if (run.Ref == aRef && run.Outcome == babysat_preparation_outcome::answered && !run.Discarded && !run.Answer.empty()) {
				answers.push_back(run);
			}
		}
		std::ranges::reverse(answers);
		return answers;
	}

	auto state_babysat_preparation(babysitting_state aState) -> babysitting_state
	{
		aState.PreparationStated = true;
		return aState;
	}

	auto set_babysat_preparation_budget(babysitting_state aState, const babysat_preparation_budget& aBudget) -> babysitting_state
	{
		aState.Budget                = aBudget;
		aState.Budget.PerPullRequest = std::max(aBudget.PerPullRequest, 1U);
		aState.Budget.PerProfile     = std::max(aBudget.PerProfile, 1U);
		aState.Budget.WindowSeconds  = std::max<std::int64_t>(aBudget.WindowSeconds, 60);
		aState.Budget.TimeoutSeconds = std::max<std::int64_t>(aBudget.TimeoutSeconds, 30);
		return aState;
	}

	auto prune_babysat_preparations(babysitting_state aState) -> babysitting_state
	{
		std::erase_if(aState.Preparations, [&aState](const babysat_preparation_run& aRun) {
			return aRun.Outcome != babysat_preparation_outcome::running && !std::ranges::any_of(aState.PullRequests, [&aRun](const babysat_pull_request& aPullRequest) { return aPullRequest.Ref == aRun.Ref; });
		});
		if (aState.Preparations.size() > maximum_babysat_preparation_runs) {
			aState.Preparations.erase(aState.Preparations.begin(), aState.Preparations.end() - static_cast<std::ptrdiff_t>(maximum_babysat_preparation_runs));
		}
		return aState;
	}

	auto babysat_preparations_of(const babysitting_state& aState, const babysat_pull_request& aPullRequest) -> std::vector<babysat_preparation_run>
	{
		auto result = std::vector<babysat_preparation_run>{ };
		for (const auto& run : aState.Preparations) {
			if (run.Ref == aPullRequest.Ref && run.StartedAt >= aPullRequest.StartedAt) {
				result.push_back(run);
			}
		}
		return result;
	}

	auto babysat_prepared_for(const babysitting_state& aState, const pull_request_ref& aRef, const std::int64_t aCause) -> std::vector<std::string>
	{
		auto result = std::vector<std::string>{ };
		for (const auto& run : aState.Preparations) {
			if (run.Ref == aRef && run.Cause == aCause && run.Outcome == babysat_preparation_outcome::answered) {
				result.emplace_back(label(run.Kind));
			}
		}
		return result;
	}

	// --- Words --------------------------------------------------------------------

	auto babysat_preparation_budget_words(const babysat_preparation_budget& aBudget, const bool aReportsCost) -> std::string
	{
		// [[BPR-2561]] (owner, 2026-12-10: "Too long, too slop"). The limits
		// and nothing else, in one sentence; the queue's one at a time is the
		// log's to show.
		const auto window = hours(aBudget.WindowSeconds);
		auto       words  = "Limits: " + runs(aBudget.PerPullRequest) + " per pull request and " + std::to_string(aBudget.PerProfile) + " in " + window + ", " + minutes(aBudget.TimeoutSeconds) + " each";
		if (aReportsCost) {
			return words + ", " + agent_cost_words(aBudget.Spend) + " in " + window + ".";
		}
		return words + ". The cost is not known, so only the run limits apply.";
	}

	auto babysat_preparation_statement(const std::optional<babysat_preparation_agent>& aAgent, const babysat_preparation_budget& aBudget) -> std::string
	{
		if (!aAgent) {
			return "No agent is set up, so babysitting prepares no answers. Set one up in Settings.";
		}
		return "While babysitting, " + aAgent->Name + " prepares answers to Why the check failed, Evaluate feedback, What changed and Was this addressed. It writes nothing to GitHub or your files. "
			+ babysat_preparation_budget_words(aBudget, aAgent->ReportsCost) + " Turn this off in Babysitting Options or Settings.";
	}

	auto explanation(const babysat_preparation_refusal aRefusal, const babysat_preparation_budget& aBudget) -> std::string
	{
		const auto window = hours(aBudget.WindowSeconds);
		switch (aRefusal) {
		case babysat_preparation_refusal::none:               return { };
		case babysat_preparation_refusal::not_babysat:        return "the pull request is not babysat";
		case babysat_preparation_refusal::paused:             return "babysitting is paused";
		case babysat_preparation_refusal::off:                return "Agent preparation is off";
		case babysat_preparation_refusal::no_agent:           return "no agent is set up";
		case babysat_preparation_refusal::asked:              return "it was asked about once already";
		case babysat_preparation_refusal::pull_request_limit: return runs(aBudget.PerPullRequest) + " for this pull request in " + window;
		case babysat_preparation_refusal::profile_limit:      return runs(aBudget.PerProfile) + " for all babysat pull requests in " + window;
		case babysat_preparation_refusal::spend_limit:        return agent_cost_words(aBudget.Spend) + " spent in " + window;
		}
		return { };
	}

	auto babysat_interesting_paths(const update_classification& aClassification) -> std::vector<std::string>
	{
		const auto computed = aClassification.Verdict == update_verdict::computed;
		auto       paths    = std::vector<std::string>{ };
		for (const auto& file : aClassification.Files) {
			if (!computed || (file.Changed && !file.Uninteresting)) {
				paths.push_back(file.Path);
			}
		}
		std::ranges::sort(paths);
		paths.erase(std::ranges::unique(paths).begin(), paths.end());
		return paths;
	}

	auto babysat_update_preparations(const babysat_pull_request& aPullRequest, const update_classification& aClassification, const std::string_view aHead,
									 const std::span<const babysat_update_conversation> aConversations) -> std::vector<babysat_preparation_request>
	{
		auto requests = std::vector<babysat_preparation_request>{ };
		// AC04: an update whose files are all uninteresting starts nothing.
		if (aPullRequest.Role != babysat_role::reviewed || aPullRequest.EndedAt || aHead.empty() || aClassification.uninteresting()) {
			return requests;
		}
		const auto interesting = babysat_interesting_paths(aClassification);
		requests.push_back({ .Ref     = aPullRequest.Ref,
							 .Kind    = babysat_preparation_kind::what_changed,
							 .Subject = aPullRequest.ReturningHead.empty() ? std::string{ "the update" } : "since " + babysat_short_commit(aPullRequest.ReturningHead),
							 .Head    = std::string{ aHead } });
		auto asked = std::vector<const babysat_update_conversation*>{ };
		for (const auto& conversation : aConversations) {
			const auto changed = conversation.LinesChanged.value_or(std::ranges::binary_search(interesting, conversation.Path));
			if (!conversation.Resolved && conversation.Mine && changed && !conversation.Path.empty() && !conversation.Identity.empty()) {
				asked.push_back(&conversation);
			}
		}
		std::ranges::sort(asked, [](const auto* aLeft, const auto* aRight) { return std::tie(aLeft->Path, aLeft->Identity) < std::tie(aRight->Path, aRight->Identity); });
		asked.erase(std::ranges::unique(asked, [](const auto* aLeft, const auto* aRight) { return aLeft->Identity == aRight->Identity; }).begin(), asked.end());
		// AC04: a sixth changed conversation in one update is not asked about.
		if (asked.size() > maximum_babysat_addressed_per_update) {
			asked.resize(maximum_babysat_addressed_per_update);
		}
		for (const auto* conversation : asked) {
			requests.push_back({ .Ref = aPullRequest.Ref, .Kind = babysat_preparation_kind::was_addressed, .Subject = conversation->Identity, .Head = std::string{ aHead } });
		}
		return requests;
	}

	auto babysat_short_commit(const std::string_view aHead) -> std::string
	{
		return std::string(aHead.substr(0U, 7U));
	}

	auto babysat_prepared_mark(const babysat_preparation_run& aRun) -> std::string
	{
		return "Prepared by babysitting about " + babysat_short_commit(aRun.Head);
	}

	auto babysat_prepared_moved(const babysat_preparation_run& aRun, const std::string_view aCurrentHead) -> std::string
	{
		if (aCurrentHead.empty() || aCurrentHead == aRun.Head) {
			return { };
		}
		return "The head has moved to " + babysat_short_commit(aCurrentHead) + " since. This answer is not replaced without a new run.";
	}

	auto babysat_preparation_outcome_words(const babysat_preparation_outcome aOutcome, const babysat_preparation_budget& aBudget) -> std::string
	{
		switch (aOutcome) {
		case babysat_preparation_outcome::running:       return "Running";
		case babysat_preparation_outcome::answered:      return "Answered";
		case babysat_preparation_outcome::failed:        return "Failed";
		case babysat_preparation_outcome::timed_out:     return "Stopped after " + minutes(aBudget.TimeoutSeconds);
		case babysat_preparation_outcome::usage_limited: return "Usage limit";
		case babysat_preparation_outcome::cancelled:     return "Cancelled";
		}
		return { };
	}
} // namespace bpr::core
