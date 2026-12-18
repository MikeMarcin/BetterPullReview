#include "bpr/core/change_session_chat.hpp"

#include "bpr/core/feedback_fix.hpp"

#include <algorithm>
#include <utility>

namespace bpr::core {
	namespace {
		/// One run the draft keeps: the author's turn and the account after it.
		struct kept_run
		{
			const local_conversation* Conversation = nullptr;
			const local_turn*         Question     = nullptr;
			/// Null where the draft holds the question alone.
			const local_turn* Answer = nullptr;
		};

		/// The Changes conversations' runs, oldest first. A conversation's
		/// turns are in order; conversations are merged by when each run was
		/// kept, so a run the draft keeps next is the last.
		[[nodiscard]] auto kept_runs(const local_draft& aDraft) -> std::vector<kept_run>
		{
			auto runs = std::vector<kept_run>{ };
			for (const auto& conversation : aDraft.Preparation.Conversations) {
				if (conversation.Thread != local_changes_thread) {
					continue;
				}
				const auto& turns = conversation.Turns;
				for (auto index = std::size_t{ 0U }; index < turns.size(); ++index) {
					if (!turns[index].Author || turns[index].SteeredAfter) {
						continue;
					}
					const auto answered = index + 1U < turns.size() && !turns[index + 1U].Author;
					runs.push_back({ .Conversation = &conversation, .Question = &turns[index], .Answer = answered ? &turns[index + 1U] : nullptr });
				}
			}
			std::ranges::stable_sort(runs, { }, [](const kept_run& aRun) { return aRun.Question->At; });
			return runs;
		}

		/// An account as its turn shows it: without a feedback fix's block.
		[[nodiscard]] auto account_of(const std::string_view aAnswer) -> std::string { return read_feedback_fix(aAnswer, { }).Prose; }

		/// The author's turn as the draft keeps one: within a turn's bound.
		[[nodiscard]] auto kept_question(const std::string_view aQuestion) -> std::string_view { return aQuestion.substr(0U, std::min(aQuestion.size(), maximum_local_turn_bytes)); }

		/// Whether the draft's last kept run is the ended run the host still
		/// holds: the same turn and the same account, or an account the
		/// draft cut at a turn's bound.
		[[nodiscard]] auto keeps(const std::vector<kept_run>& aKept, const change_session_run& aRun) -> bool
		{
			if (aRun.Stage != change_session_stage::ended || aKept.empty() || aKept.back().Answer == nullptr) {
				return false;
			}
			const auto& last = aKept.back();
			return last.Question->Text == kept_question(aRun.Question)
				&& (last.Answer->Text.size() >= maximum_local_turn_bytes || account_of(last.Answer->Text) == account_of(aRun.Answer));
		}

		/// Whether the session shows a turn of the run's own after the kept ones.
		[[nodiscard]] auto shows_live(const std::vector<kept_run>& aKept, const change_session_run& aRun) -> bool
		{
			switch (aRun.Stage) {
			case change_session_stage::working:
			case change_session_stage::reading:  return true;
			case change_session_stage::ended:    return !keeps(aKept, aRun);
			case change_session_stage::idle:
			case change_session_stage::starting: break;
			}
			return false;
		}

		[[nodiscard]] auto cost_of(const std::optional<std::uint64_t>& aMicros) -> std::optional<agent_cost>
		{
			if (!aMicros || *aMicros > maximum_agent_cost / 1000U) {
				return std::nullopt;
			}
			return *aMicros * 1000U;
		}

		/// What a turn's ending line and its folded activity take from what
		/// the window saw of its run.
		void observe(chat_turn& aTurn, const change_session_facts& aFacts)
		{
			if (const auto seconds = aFacts.Seconds.find(aTurn.Id); seconds != aFacts.Seconds.end() && aTurn.Ending) {
				aTurn.Ending->Seconds = seconds->second;
			}
			if (const auto activity = aFacts.Activity.find(aTurn.Id); activity != aFacts.Activity.end() && !aTurn.Running) {
				aTurn.Activity = activity->second;
			}
		}

		/// [[BPR-2664]]. The account, then what was found after the run.
		[[nodiscard]] auto with_product(std::string aAccount, const std::string_view aProduct) -> std::string
		{
			if (aProduct.empty()) {
				return aAccount;
			}
			return aAccount.empty() ? std::string{ aProduct } : std::move(aAccount) + "\n\n---\n\n" + std::string{ aProduct };
		}

		[[nodiscard]] auto kept_turn(const kept_run& aRun, const std::size_t aOrdinal) -> chat_turn
		{
			auto turn     = chat_turn{ };
			turn.Id       = change_session_turn_id(aOrdinal);
			turn.Question = aRun.Question->Text;
			if (aRun.Answer == nullptr) {
				turn.Failure = "The draft kept no account of this run.";
				return turn;
			}
			turn.Reply        = account_of(aRun.Answer->Text);
			turn.Ending       = chat_ending{ .Agent = aRun.Conversation->AgentName, .Outcome = agent_turn_outcome::answered, .Cost = cost_of(aRun.Answer->CostMicros) };
			turn.Actions.Copy = !turn.Reply.empty();
			return turn;
		}

		[[nodiscard]] auto live_turn(const change_session_run& aRun, const std::size_t aOrdinal) -> chat_turn
		{
			auto turn     = chat_turn{ };
			turn.Id       = change_session_turn_id(aOrdinal);
			turn.Question = aRun.Question;
			if (aRun.Stage != change_session_stage::ended) {
				turn.Running = true;
				return turn;
			}
			turn.Reply        = with_product(account_of(aRun.Answer), aRun.Product);
			turn.Failure      = aRun.Failure;
			turn.Ending       = chat_ending{ .Agent = aRun.Agent, .Outcome = agent_turn_outcome::answered };
			turn.Actions.Copy = !turn.Reply.empty();
			return turn;
		}
	} // namespace

	auto stable_name(const change_session_stage aStage) noexcept -> std::string_view
	{
		switch (aStage) {
		case change_session_stage::idle:     return "idle";
		case change_session_stage::starting: return "starting";
		case change_session_stage::working:  return "working";
		case change_session_stage::reading:  return "reading";
		case change_session_stage::ended:    return "ended";
		}
		return "idle";
	}

	auto change_session_turn_id(const std::size_t aOrdinal) -> std::string { return "changes-turn-" + std::to_string(aOrdinal); }

	auto change_session_live_turn(const local_draft& aDraft, const change_session_run& aRun) -> std::optional<std::string>
	{
		const auto kept = kept_runs(aDraft);
		return shows_live(kept, aRun) ? std::optional{ change_session_turn_id(kept.size() + 1U) } : std::nullopt;
	}

	auto project_change_session(const local_draft& aDraft, const change_session_run& aRun, const change_session_facts& aFacts) -> chat_transcript
	{
		auto       transcript = chat_transcript{ };
		const auto kept       = kept_runs(aDraft);
		for (auto index = std::size_t{ 0U }; index < kept.size(); ++index) {
			transcript.Turns.push_back(kept_turn(kept[index], index + 1U));
		}
		if (shows_live(kept, aRun)) {
			transcript.Turns.push_back(live_turn(aRun, kept.size() + 1U));
		} else if (keeps(kept, aRun)) {
			// The draft keeps the account and not why the run fell short:
			// that stands on its turn while the host still holds it.
			transcript.Turns.back().Failure = aRun.Failure;
			// [[BPR-2664]]. Nor what was found after it.
			transcript.Turns.back().Reply        = with_product(std::move(transcript.Turns.back().Reply), aRun.Product);
			transcript.Turns.back().Actions.Copy = !transcript.Turns.back().Reply.empty();
		}
		for (auto& turn : transcript.Turns) {
			observe(turn, aFacts);
		}
		return transcript;
	}

	auto summarize_change_session(const local_draft& aDraft, const change_session_run& aRun) -> item_chat_summary
	{
		const auto kept    = kept_runs(aDraft);
		const auto live    = shows_live(kept, aRun);
		auto       summary = item_chat_summary{ };
		summary.Key        = std::string{ change_session_chat_key };
		summary.Rounds     = kept.size() + (live && aRun.Stage == change_session_stage::ended ? 1U : 0U);
		if (change_session_running(aRun)) {
			summary.Phase = follow_up_phase::asking;
			// The agent has no question while the worktree is recorded.
			if (aRun.Stage != change_session_stage::starting) {
				summary.Excerpt      = chat_excerpt(aRun.Question);
				summary.ExcerptAsked = true;
			}
			return summary;
		}
		if (live) {
			summary.Excerpt = chat_excerpt(aRun.Answer.empty() ? aRun.Failure : account_of(aRun.Answer));
		} else if (!kept.empty() && kept.back().Answer != nullptr) {
			summary.Excerpt = chat_excerpt(account_of(kept.back().Answer->Text));
		}
		return summary;
	}

	auto with_change_session(std::vector<report_chat_finding> aItems, const std::size_t aSeen) -> std::vector<report_chat_finding>
	{
		aItems.insert(aItems.begin(), report_chat_finding{ .Key = std::string{ change_session_chat_key }, .Title = std::string{ change_session_words }, .Seen = aSeen, .Kind = report_chat_kind::changes });
		return aItems;
	}

	auto change_session_reveals(const change_session_run& aBefore, const change_session_run& aNow, const bool aFeedbackReportInFront) noexcept -> bool
	{
		return aFeedbackReportInFront && !change_session_running(aBefore) && change_session_running(aNow) && aNow.Kind == std::optional{ change_run_kind::fix_feedback };
	}
} // namespace bpr::core
