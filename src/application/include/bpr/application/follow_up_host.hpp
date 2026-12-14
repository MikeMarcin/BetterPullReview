#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_FOLLOW_UP_HOST_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_FOLLOW_UP_HOST_HPP

#include "bpr/application/diagnostic_log_port.hpp"
#include "bpr/application/port.hpp"
#include "bpr/core/agent_context_supplement.hpp"
#include "bpr/core/agent_follow_up.hpp"
#include "bpr/core/agent_profile.hpp"
#include "bpr/core/agent_run_policy.hpp"
#include "bpr/core/operation_diagnosis.hpp"
#include "bpr/core/report_chats.hpp"

#include <cstdint>
#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <vector>

/// \file
/// \brief [[BPR-2286]]. Ask follow-up and Ask about this: the host of the
/// follow-ups a window holds, one a review item, each a `core::follow_up_state`.
///
/// \details Each round is one run of the agent the window's picker names (a
/// turn of the item chat's session where the window keeps one, RFC-BPR-0130
/// stage 7); its answer comes back on the decision lane and the core settles it.
/// A round runs either through a blocking runner on the agent lane, or
/// ([[BPR-2370]], owner: "How am I supposed to ask serious follow-ups if it
/// cant read the workspace?") through a launcher that answers later, which the
/// window gives the pull request's workspace with read-only tools. Stop ends a
/// run; an answer for a run that is not the one going is dropped by the core.
/// The host applies nothing: Use returns the core's decision and the window
/// puts the text in place, and only the reviewer publishes.
namespace bpr::application {
	/// \brief The agent a round runs with, as the window's picker names it.
	struct follow_up_agent
	{
		std::string   Agent;
		std::string   AgentName;
		std::uint64_t Profile = 0U;
		/// What the run is told to be, as its system prompt.
		std::string                      Instructions;
		core::agent_instruction_delivery Delivery = core::agent_instruction_delivery::system_prompt;
		/// The Writing style Feature: a person reads the answers.
		std::string WritingStyle;
		/// The bounded inline guidance named in this turn's question.
		std::vector<core::supplement_skill> Skills;
		/// RFC-BPR-0130 stage 7. The item chat's session the round continues
		/// (the window's name for it); empty: a fresh run.
		std::string Session;
		/// What the session records as asked: the question, or the apply
		/// action's words for a proposal. The host fills it.
		std::string Asked;
		/// [[BPR-2323]]. The agent's protocol, which every side chat line
		/// about the item names from then on; none when not known.
		std::optional<core::agent_protocol> Protocol;
	};

	/// \brief Runs one round; blocking, on the agent lane, stoppable. The
	/// agent's answer, or why there is none in the person's words.
	using follow_up_runner = std::function<std::expected<std::string, std::string>(const follow_up_agent&, const std::string& aMessage, std::stop_token)>;
	/// \brief The agent's answer to one round, or why there is none in the
	/// person's words.
	using follow_up_answer = std::function<void(std::expected<std::string, std::string>)>;
	/// \brief [[BPR-2370]]. Starts one round and returns; called on the
	/// decision lane. `aAnswer` is called exactly once, on any thread, even
	/// when the round is refused before it starts; a stop requested through
	/// the token ends the run, and the answer then counts as stopped.
	using follow_up_launcher = std::function<void(const follow_up_agent&, const std::string& aMessage, std::stop_token, follow_up_answer aAnswer)>;

	/// \brief [[BPR-2465]]. What the window knows of the file a place names:
	/// whether the pull request changes it, and its lines at the head once
	/// read. Called on the decision lane; it may start the read.
	using follow_up_target_facts = std::function<core::finding_target_facts(const core::finding_place&)>;

	/// \brief What the window shows: the follow-up open, if any.
	struct follow_up_projection
	{
		std::optional<core::follow_up_state> Open;
		/// Every follow-up held, open or not, in brief and by key: what the
		/// drawer beside a report lists (`core::plan_report_chats`).
		std::vector<core::item_chat_summary> Chats;
		/// Why the last run failed, in the person's words; empty otherwise.
		std::string   RunFailure;
		std::uint64_t Revision = 0U;

		auto operator==(const follow_up_projection&) const -> bool = default;
	};

	class follow_up_host
	{
	public:
		follow_up_host(effect_executor& aAgentLane, decision_executor& aDecisions, std::function<void(const follow_up_projection&)> aPublish);
		~follow_up_host();
		follow_up_host(const follow_up_host&)                    = delete;
		auto operator=(const follow_up_host&) -> follow_up_host& = delete;

		void set_runner(follow_up_runner aRunner);
		/// \brief [[BPR-2370]]. Rounds start through `aLauncher` instead of
		/// the runner; set, it is the one used.
		void set_launcher(follow_up_launcher aLauncher);
		/// \brief [[BPR-2322]]. Where each question, proposal and Use is
		/// logged (`agent.side_chat`, Standard detail): the item's kind, the
		/// round, the apply action, the outcome or refusal, the duration and
		/// the texts' lengths, never their words. [[BPR-2323]]: and the
		/// agent's protocol, with the item named by `side_chat_subject`.
		void               set_log(std::shared_ptr<diagnostic_log_port> aLog);
		[[nodiscard]] auto available() const noexcept -> bool;
		/// \brief Opens the follow-up about `aSubject`: the one already held
		/// for its key, its item refreshed, or a new one. False for an invalid
		/// subject.
		auto open(core::follow_up_subject aSubject) -> bool;
		/// \brief The window closed the follow-up; it is kept for its key.
		void close();
		/// \brief Asks one question in the open follow-up.
		auto ask(follow_up_agent aAgent, std::string_view aQuestion) -> core::follow_up_refusal;
		/// \brief Asks for the text `aApply` would put in place; `aBase` is
		/// that place's text now.
		auto propose(follow_up_agent aAgent, core::follow_up_apply aApply, std::string aBase) -> core::follow_up_refusal;
		/// \brief RFC-BPR-0130 stage 7. The open follow-up's session is now
		/// the one whose rounds are `aRounds` (none: a new session), as its
		/// History chose or read it. Refused (`busy`) while its run goes.
		auto restore(std::vector<core::follow_up_round> aRounds) -> core::follow_up_refusal;
		/// \brief Use: the core's decision over the text the proposal replaces
		/// as it is now. Nothing is put anywhere here.
		auto apply(std::uint64_t aProposal, std::string_view aCurrent) -> core::follow_up_application;
		auto discard(std::uint64_t aProposal) -> bool;
		/// \brief [[BPR-2465]]. Where a proposed move's place is judged from:
		/// when an answer proposes one, when the window says the facts
		/// changed (`judge_edits`), and again on Apply.
		void set_target_facts(follow_up_target_facts aFacts);
		/// \brief [[BPR-2465]]. The facts changed (a file's lines were read,
		/// the head moved): every waiting edit's place is judged again, and
		/// the projection published when one changed.
		void judge_edits();
		/// \brief [[BPR-2465]]. Apply on the open follow-up's waiting edit:
		/// the core's decision for `aScope`, its place judged now. Nothing is
		/// written here: the window keeps the edit and moves the draft.
		auto apply_edit(std::uint64_t aProposal, core::finding_edit_scope aScope) -> core::finding_edit_application;
		auto discard_edit(std::uint64_t aProposal) -> bool;
		/// \brief [[BPR-2323]]. Logs one side chat line the window acted on
		/// outside the chat (`side_chat_update_draft`, `side_chat_restore`)
		/// about the item `aKey`, held or not: the rounds and the agent
		/// its follow-up has when one is held, failed with `refused` when
		/// `aTrace` names a refusal.
		void note(core::operation_action aAction, const std::string& aKey, core::side_chat_trace aTrace) const noexcept;
		/// \brief Stops the open follow-up's run, if any.
		void               stop();
		[[nodiscard]] auto projection() const noexcept -> const follow_up_projection&;
		/// \brief The follow-up held for `aKey`, open or not.
		[[nodiscard]] auto held(const std::string& aKey) const -> const core::follow_up_state*;
		void               shutdown();
		[[nodiscard]] auto is_quiescent() const noexcept -> bool;

	private:
		struct implementation;
		std::shared_ptr<implementation> Implementation;
	};
} // namespace bpr::application

#endif
