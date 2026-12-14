#include "bpr/application/follow_up_host.hpp"

#include "bpr/application/operation_diagnostics.hpp"
#include "bpr/core/chat_transcript.hpp"

#include <atomic>
#include <map>
#include <utility>

namespace bpr::application {
	struct follow_up_host::implementation : std::enable_shared_from_this<implementation>
	{
		implementation(effect_executor& aAgentLane, decision_executor& aDecisions, std::function<void(const follow_up_projection&)> aPublish)
			: AgentLane{ aAgentLane }
			, Decisions{ aDecisions }
			, Publish{ std::move(aPublish) }
		{ }

		effect_executor&                                 AgentLane;
		decision_executor&                               Decisions;
		std::function<void(const follow_up_projection&)> Publish;
		follow_up_runner                                 Runner;
		follow_up_launcher                               Launcher;
		follow_up_target_facts                           TargetFacts;
		std::shared_ptr<diagnostic_log_port>             Log;
		/// Every follow-up the window asked, by its item's key.
		std::map<std::string, core::follow_up_state> Held;
		/// The open one's key; empty when none is open.
		std::string Open;
		/// Each follow-up's run going, by key.
		std::map<std::string, std::stop_source> Stops;
		std::map<std::string, std::string>      Failures;
		/// [[BPR-2323]]. The protocol each follow-up last ran its agent with.
		std::map<std::string, core::agent_protocol> Agents;
		follow_up_projection                        Projection;
		bool                                        Stopped = false;
		std::atomic_size_t                          Outstanding{ 0U };

		void publish()
		{
			const auto found      = Held.find(Open);
			Projection.Open       = found == Held.end() ? std::nullopt : std::optional{ found->second };
			const auto failure    = Failures.find(Open);
			Projection.RunFailure = failure == Failures.end() ? std::string{ } : failure->second;
			Projection.Chats.clear();
			Projection.Chats.reserve(Held.size());
			for (const auto& held : Held) {
				Projection.Chats.push_back(core::summarize_item_chat(held.second));
			}
			++Projection.Revision;
			if (Publish) {
				Publish(Projection);
			}
		}

		/// [[BPR-2465]]. The facts of the place `aState`'s waiting edit
		/// moves to; with no source, a place nothing is known of.
		[[nodiscard]] auto facts_of(const core::follow_up_state& aState) const -> core::finding_target_facts
		{
			if (!aState.Edit || !aState.Edit->Changes.Place) {
				return { };
			}
			return TargetFacts ? TargetFacts(aState.Edit->After.Place) : core::finding_target_facts{ .FileInPullRequest = true, .Reading = false, .BaseToHead = std::nullopt };
		}

		auto open_state() -> core::follow_up_state*
		{
			const auto found = Held.find(Open);
			return found == Held.end() ? nullptr : &found->second;
		}

		/// [[BPR-2322]]. One `agent.side_chat` line: what it was about and how
		/// it ended, with lengths and no words.
		/// [[BPR-2323]]. It names the follow-up `aKey` by its subject, and the
		/// agent it last ran with.
		void log(const std::string& aKey, const core::operation_action aAction, core::side_chat_trace aTrace, const std::uint32_t aMilliseconds, const bool aStarted = false,
				 const core::operation_failure aRunFailure = core::operation_failure::none) const noexcept
		{
			auto failure = aRunFailure;
			if (failure == core::operation_failure::none && aTrace.Refusal != core::follow_up_refusal::none) {
				failure = core::operation_failure::refused;
			}
			if (const auto agent = Agents.find(aKey); !aTrace.Agent && agent != Agents.end()) {
				aTrace.Agent = agent->second;
			}
			auto line = aTrace;
			if (aStarted) {
				line = core::side_chat_trace{ .Item = aTrace.Item, .Round = aTrace.Round, .Apply = aTrace.Apply, .QuestionChars = aTrace.QuestionChars, .BeforeChars = aTrace.BeforeChars, .Agent = aTrace.Agent };
			}
			record_operation(Log.get(), { .Action = aAction, .Failure = aStarted ? core::operation_failure::none : failure, .DurationMilliseconds = aMilliseconds, .SideChat = line }, aStarted, side_chat_subject(aKey));
		}

		/// [[BPR-2323]]. Every line about `aKey` names `aAgent`'s protocol
		/// from now on.
		void note_agent(const std::string& aKey, const follow_up_agent& aAgent)
		{
			if (aAgent.Protocol) {
				Agents[aKey] = *aAgent.Protocol;
			}
		}

		/// Settles the answer to the run `aId` of the follow-up `aKey`, on the
		/// decision lane.
		void settle(const std::string& aKey, const std::uint64_t aId, std::expected<std::string, std::string> aReply, const bool aStopped, core::side_chat_trace aTrace,
					const core::operation_action aAction, const operation_stopwatch& aWatch)
		{
			--Outstanding;
			if (Stopped) {
				return;
			}
			const auto found = Held.find(aKey);
			if (found == Held.end()) {
				return;
			}
			auto       text     = aStopped || !aReply ? std::optional<std::string>{ } : std::optional{ std::move(*aReply) };
			const auto answered = text ? core::character_count(*text) : 0U;
			const auto refusal  = core::settle_follow_up(found->second, aId, std::move(text));
			if (refusal == core::follow_up_refusal::stale) {
				return;
			}
			// [[BPR-2465]]. A move the answer proposed is judged where it goes.
			static_cast<void>(core::judge_follow_up_edit(found->second, facts_of(found->second)));
			aTrace.Refusal     = refusal;
			aTrace.AnswerChars = answered;
			if (const auto& proposal = found->second.Proposal; aAction == core::operation_action::side_chat_propose && proposal && proposal->Id == aId) {
				aTrace.AfterChars = core::character_count(proposal->Text);
			}
			log(aKey, aAction, aTrace, aWatch.milliseconds(), false, aStopped ? core::operation_failure::cancelled : !aReply ? core::operation_failure::operation_failed
																															 : core::operation_failure::none);
			Stops.erase(aKey);
			if (aStopped) {
				Failures[aKey] = "Stopped.";
			} else if (!aReply) {
				Failures[aKey] = aReply.error().empty() ? std::string{ "The agent did not answer." } : aReply.error();
			}
			// Another item's chat that answered is published too: the list
			// of chats beside a report says it has a new answer.
			publish();
		}

		/// Runs `aRequest` for the follow-up `aKey`; its answer settles there.
		/// `aTrace` is the line its ending is logged on.
		void run(const std::string& aKey, follow_up_agent aAgent, core::follow_up_request aRequest, core::side_chat_trace aTrace)
		{
			const auto action = aTrace.Apply ? core::operation_action::side_chat_propose : core::operation_action::side_chat_ask;
			note_agent(aKey, aAgent);
			log(aKey, action, aTrace, 0U, true);
			auto stop   = std::stop_source{ };
			Stops[aKey] = stop;
			Failures.erase(aKey);
			++Outstanding;
			// [[BPR-2370]]. A launcher starts the round here and answers
			// later, from wherever its run ends.
			if (Launcher) {
				const auto token = stop.get_token();
				Launcher(aAgent, aRequest.Message, token,
						 [host = shared_from_this(), key = aKey, id = aRequest.Id, token, trace = aTrace, action, watch = operation_stopwatch{ }](std::expected<std::string, std::string> aReply) mutable {
							 const auto stopped = token.stop_requested();
							 host->Decisions.post([host, settled = std::move(key), id, reply = std::move(aReply), stopped, trace, action, watch]() mutable {
								 host->settle(settled, id, std::move(reply), stopped, trace, action, watch);
							 });
						 });
				return;
			}
			AgentLane.post([host = shared_from_this(), runner = Runner, agent = std::move(aAgent), request = std::move(aRequest), key = aKey, token = stop.get_token(), trace = aTrace, action, watch = operation_stopwatch{ }]() mutable {
				auto       reply   = runner(agent, request.Message, token);
				const auto stopped = token.stop_requested();
				host->Decisions.post([host, settled = std::move(key), id = request.Id, answer = std::move(reply), stopped, trace, action, watch]() mutable {
					host->settle(settled, id, std::move(answer), stopped, trace, action, watch);
				});
			});
		}
	};

	follow_up_host::follow_up_host(effect_executor& aAgentLane, decision_executor& aDecisions, std::function<void(const follow_up_projection&)> aPublish)
		: Implementation{ std::make_shared<implementation>(aAgentLane, aDecisions, std::move(aPublish)) }
	{ }

	follow_up_host::~follow_up_host() { shutdown(); }

	void follow_up_host::set_runner(follow_up_runner aRunner) { Implementation->Runner = std::move(aRunner); }

	void follow_up_host::set_launcher(follow_up_launcher aLauncher) { Implementation->Launcher = std::move(aLauncher); }

	void follow_up_host::set_log(std::shared_ptr<diagnostic_log_port> aLog) { Implementation->Log = std::move(aLog); }

	auto follow_up_host::available() const noexcept -> bool { return static_cast<bool>(Implementation->Runner) || static_cast<bool>(Implementation->Launcher); }

	auto follow_up_host::open(core::follow_up_subject aSubject) -> bool
	{
		auto& self = *Implementation;
		if (self.Stopped || !core::valid(aSubject)) {
			return false;
		}
		auto key = aSubject.Key;
		if (auto found = self.Held.find(key); found != self.Held.end()) {
			if (!core::refresh_follow_up(found->second, std::move(aSubject))) {
				return false;
			}
		} else {
			self.Held.emplace(key, core::open_follow_up(std::move(aSubject)));
		}
		self.Open = std::move(key);
		self.publish();
		return true;
	}

	void follow_up_host::close()
	{
		auto& self = *Implementation;
		if (self.Open.empty()) {
			return;
		}
		self.Open.clear();
		self.publish();
	}

	auto follow_up_host::ask(follow_up_agent aAgent, const std::string_view aQuestion) -> core::follow_up_refusal
	{
		auto&       self  = *Implementation;
		auto* const state = self.open_state();
		if (self.Stopped || state == nullptr || !available()) {
			return core::follow_up_refusal::failed;
		}
		auto trace = core::side_chat_trace{ .Item = state->Subject.Kind, .Round = static_cast<std::uint32_t>(state->Rounds.size() + 1U), .QuestionChars = core::character_count(aQuestion) };
		auto step  = core::ask_follow_up(*state, aQuestion);
		if (step.Request) {
			aAgent.Asked = state->PendingQuestion;
			self.run(self.Open, std::move(aAgent), std::move(*step.Request), trace);
		} else {
			self.note_agent(self.Open, aAgent);
			trace.Refusal = step.Refusal;
			self.log(self.Open, core::operation_action::side_chat_ask, trace, 0U);
		}
		self.publish();
		return step.Refusal;
	}

	auto follow_up_host::propose(follow_up_agent aAgent, const core::follow_up_apply aApply, std::string aBase) -> core::follow_up_refusal
	{
		auto&       self  = *Implementation;
		auto* const state = self.open_state();
		if (self.Stopped || state == nullptr || !available()) {
			return core::follow_up_refusal::failed;
		}
		auto trace = core::side_chat_trace{ .Item = state->Subject.Kind, .Round = static_cast<std::uint32_t>(state->Rounds.size()), .Apply = aApply, .BeforeChars = core::character_count(aBase) };
		auto step  = core::propose_follow_up(*state, aApply, std::move(aBase));
		if (step.Request) {
			aAgent.Asked = core::follow_up_apply_words(aApply);
			self.run(self.Open, std::move(aAgent), std::move(*step.Request), trace);
		} else {
			self.note_agent(self.Open, aAgent);
			trace.Refusal = step.Refusal;
			self.log(self.Open, core::operation_action::side_chat_propose, trace, 0U);
		}
		self.publish();
		return step.Refusal;
	}

	auto follow_up_host::restore(std::vector<core::follow_up_round> aRounds) -> core::follow_up_refusal
	{
		auto&       self  = *Implementation;
		auto* const state = self.open_state();
		if (self.Stopped || state == nullptr) {
			return core::follow_up_refusal::failed;
		}
		const auto refusal = core::restore_follow_up(*state, std::move(aRounds));
		if (refusal == core::follow_up_refusal::none) {
			self.Failures.erase(self.Open);
			self.publish();
		}
		return refusal;
	}

	auto follow_up_host::apply(const std::uint64_t aProposal, const std::string_view aCurrent) -> core::follow_up_application
	{
		auto&       self  = *Implementation;
		auto* const state = self.open_state();
		if (self.Stopped || state == nullptr) {
			return { .Refusal = core::follow_up_refusal::no_proposal };
		}
		const auto proposed = state->Proposal ? std::optional{ state->Proposal->Apply } : std::nullopt;
		const auto after    = state->Proposal ? core::character_count(state->Proposal->Text) : 0U;
		auto       decided  = core::apply_follow_up(*state, aProposal, aCurrent);
		self.log(self.Open, core::operation_action::side_chat_apply,
				 { .Item        = state->Subject.Kind,
				   .Round       = static_cast<std::uint32_t>(state->Rounds.size()),
				   .Apply       = decided.Refusal == core::follow_up_refusal::none ? decided.Apply : proposed.value_or(decided.Apply),
				   .Refusal     = decided.Refusal,
				   .BeforeChars = core::character_count(aCurrent),
				   .AfterChars  = after },
				 0U);
		self.publish();
		return decided;
	}

	auto follow_up_host::discard(const std::uint64_t aProposal) -> bool
	{
		auto&       self  = *Implementation;
		auto* const state = self.open_state();
		if (self.Stopped || state == nullptr || !state->Proposal || state->Proposal->Id != aProposal) {
			return false;
		}
		// [[BPR-2323]]. What was discarded, by its action and length.
		const auto trace
			= core::side_chat_trace{ .Item = state->Subject.Kind, .Round = static_cast<std::uint32_t>(state->Rounds.size()), .Apply = state->Proposal->Apply, .AfterChars = core::character_count(state->Proposal->Text) };
		if (!core::discard_follow_up(*state, aProposal)) {
			return false;
		}
		self.log(self.Open, core::operation_action::side_chat_discard, trace, 0U);
		self.publish();
		return true;
	}

	void follow_up_host::set_target_facts(follow_up_target_facts aFacts) { Implementation->TargetFacts = std::move(aFacts); }

	void follow_up_host::judge_edits()
	{
		auto& self    = *Implementation;
		auto  changed = false;
		if (self.Stopped) {
			return;
		}
		for (auto& held : self.Held) {
			changed = core::judge_follow_up_edit(held.second, self.facts_of(held.second)) || changed;
		}
		if (changed) {
			self.publish();
		}
	}

	auto follow_up_host::apply_edit(const std::uint64_t aProposal, const core::finding_edit_scope aScope) -> core::finding_edit_application
	{
		auto&       self  = *Implementation;
		auto* const state = self.open_state();
		if (self.Stopped || state == nullptr) {
			return { .Refusal = core::finding_edit_refusal::no_proposal };
		}
		const auto before  = state->Edit ? core::character_count(state->Edit->Before.Comment) : 0U;
		const auto after   = state->Edit ? core::character_count(state->Edit->After.Comment) : 0U;
		auto       decided = core::apply_follow_up_edit(*state, aProposal, aScope, self.facts_of(*state));
		self.log(self.Open, core::operation_action::side_chat_apply,
				 { .Item        = state->Subject.Kind,
				   .Round       = static_cast<std::uint32_t>(state->Rounds.size()),
				   .Apply       = core::follow_up_apply::edit_finding,
				   .Refusal     = core::follow_up_refusal_of(decided.Refusal),
				   .BeforeChars = before,
				   .AfterChars  = after },
				 0U);
		self.publish();
		return decided;
	}

	auto follow_up_host::discard_edit(const std::uint64_t aProposal) -> bool
	{
		auto&       self  = *Implementation;
		auto* const state = self.open_state();
		if (self.Stopped || state == nullptr) {
			return false;
		}
		const auto before = state->Edit ? core::character_count(state->Edit->Before.Comment) : 0U;
		const auto after  = state->Edit ? core::character_count(state->Edit->After.Comment) : 0U;
		if (!core::discard_follow_up_edit(*state, aProposal)) {
			return false;
		}
		// [[BPR-2323]]. A proposed edit of a finding, discarded.
		self.log(self.Open, core::operation_action::side_chat_discard,
				 { .Item = state->Subject.Kind, .Round = static_cast<std::uint32_t>(state->Rounds.size()), .Apply = core::follow_up_apply::edit_finding, .BeforeChars = before, .AfterChars = after }, 0U);
		self.publish();
		return true;
	}

	void follow_up_host::note(const core::operation_action aAction, const std::string& aKey, core::side_chat_trace aTrace) const noexcept
	{
		const auto& self = *Implementation;
		if (const auto found = self.Held.find(aKey); found != self.Held.end()) {
			aTrace.Item  = found->second.Subject.Kind;
			aTrace.Round = static_cast<std::uint32_t>(found->second.Rounds.size());
		}
		self.log(aKey, aAction, aTrace, 0U);
	}

	void follow_up_host::stop()
	{
		auto& self = *Implementation;
		if (const auto found = self.Stops.find(self.Open); found != self.Stops.end()) {
			found->second.request_stop();
		}
	}

	auto follow_up_host::projection() const noexcept -> const follow_up_projection& { return Implementation->Projection; }

	auto follow_up_host::held(const std::string& aKey) const -> const core::follow_up_state*
	{
		const auto found = Implementation->Held.find(aKey);
		return found == Implementation->Held.end() ? nullptr : &found->second;
	}

	void follow_up_host::shutdown()
	{
		if (!Implementation || Implementation->Stopped) {
			return;
		}
		for (auto& entry : Implementation->Stops) {
			entry.second.request_stop();
		}
		Implementation->Stopped = true;
	}

	auto follow_up_host::is_quiescent() const noexcept -> bool { return Implementation->Outstanding.load() == 0U; }
} // namespace bpr::application
