/// \file
/// \brief [[BPR-2286]]. Ask follow-up's host: each round one run on the agent
/// lane, its answer settled on the decision lane by the core; follow-ups kept
/// by item; Stop, a failure and shutdown; nothing applied by the host.
/// [[BPR-2322]]: each question, proposal and Use is one `agent.side_chat`
/// line with lengths and outcomes, and none of the words.
/// [[BPR-2370]]: a launcher that answers later (the window's read-only run in
/// the pull request's workspace) starts each round on the decision lane, in
/// place of the runner; its answer, a refusal and a stop settle as the
/// runner's do.
/// [[BPR-2465]]: an answer about a report's finding that proposes a change
/// publishes the proposal, its place judged by the window's facts when it
/// settles, when the facts change and on Apply; the host applies nothing but
/// the core's decision, and logs the Apply as `edit_finding`. The findings'
/// edits are kept by their own host: remembered at once, written in order,
/// read back once, and forgotten when the finding is restored.
#include "bpr/application/finding_edit_host.hpp"
#include "bpr/application/follow_up_host.hpp"
#include "bpr/application/operation_diagnostics.hpp"
#include "bpr/core/operation_diagnosis.hpp"

#include <memory>

#include <algorithm>
#include <cstdlib>
#include <deque>
#include <expected>
#include <functional>
#include <iostream>
#include <string>
#include <vector>

namespace {
	using namespace bpr;

	void expect(const bool aCondition, const char* aMessage)
	{
		if (!aCondition) {
			std::cerr << "follow-up-host-tests: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	/// A lane that keeps its tasks until the test runs them.
	struct held_lane final : application::effect_executor, application::decision_executor
	{
		std::deque<std::function<void()>> Tasks;
		void                              post(std::function<void()> aTask) override { Tasks.push_back(std::move(aTask)); }
		void                              drain()
		{
			while (!Tasks.empty()) {
				auto task = std::move(Tasks.front());
				Tasks.pop_front();
				task();
			}
		}
	};

	/// The lines the host logged, as written.
	class recording_log final : public application::diagnostic_log_port
	{
	public:
		[[nodiscard]] auto record(const application::diagnostic_event& aEvent) noexcept -> application::diagnostic_log_status override
		{
			Events.push_back(aEvent);
			return application::diagnostic_log_status::available;
		}
		[[nodiscard]] auto                         status() const noexcept -> application::diagnostic_log_status override { return application::diagnostic_log_status::available; }
		std::vector<application::diagnostic_event> Events;

		/// The side chat lines that ended (not started), parsed.
		[[nodiscard]] auto ended() const -> std::vector<core::operation_diagnosis>
		{
			auto lines = std::vector<core::operation_diagnosis>{ };
			for (const auto& event : Events) {
				if (event.Operation == application::diagnostic_operation::side_chat && event.Outcome != application::diagnostic_outcome::started) {
					if (auto line = core::parse_operation_diagnosis(event.Summary.text())) {
						lines.push_back(*line);
					}
				}
			}
			return lines;
		}
	};

	auto suggestion(const std::string& aKey) -> core::follow_up_subject
	{
		auto subject  = core::follow_up_subject{ };
		subject.Kind  = core::follow_up_subject_kind::suggested_comment;
		subject.Key   = aKey;
		subject.Path  = "src/a.cpp";
		subject.First = 3U;
		subject.Last  = 3U;
		subject.Title = "The loop runs twice.";
		subject.Text  = "issue: the loop runs twice.";
		return subject;
	}
} // namespace

auto main() -> int
{
	held_lane  agentLane;
	held_lane  decisions;
	auto       published = std::vector<application::follow_up_projection>{ };
	auto       host      = application::follow_up_host{ static_cast<application::effect_executor&>(agentLane), static_cast<application::decision_executor&>(decisions),
														[&published](const application::follow_up_projection& aProjection) { published.push_back(aProjection); } };
	const auto log       = std::make_shared<recording_log>();
	host.set_log(log);
	auto agent     = application::follow_up_agent{ .Agent = "fixture", .AgentName = "Fixture agent", .Profile = 1U, .Instructions = "Answer the reviewer." };
	agent.Protocol = core::agent_protocol::claude_stream_json;

	expect(!host.available(), "with no runner nothing is available");
	expect(host.open(suggestion("finding:1")) && published.back().Open && published.back().Open->Subject.Key == "finding:1", "open shows the item's follow-up");
	expect(host.ask(agent, "Why?") == core::follow_up_refusal::failed && agentLane.Tasks.empty(), "with no runner nothing runs");

	auto asked  = std::vector<std::pair<std::string, std::string>>{ };
	auto answer = std::expected<std::string, std::string>{ "Because it is called from both branches." };
	host.set_runner([&](const application::follow_up_agent& aAgent, const std::string& aMessage, std::stop_token) {
		asked.emplace_back(aAgent.Instructions, aMessage);
		return answer;
	});
	expect(host.ask(agent, "Why?") == core::follow_up_refusal::none && published.back().Open->Phase == core::follow_up_phase::asking, "a question runs and says so");
	expect(host.ask(agent, "Again?") == core::follow_up_refusal::busy, "one run at a time in a follow-up");
	agentLane.drain();
	expect(!host.is_quiescent(), "the answer is still on its way to the decision lane");
	decisions.drain();
	expect(host.is_quiescent() && asked.size() == 1U && asked[0].first == "Answer the reviewer." && asked[0].second.starts_with(core::follow_up_marker), "the instructions and the core's message went to the agent");
	expect(published.back().Open->Rounds.size() == 1U && published.back().Open->Rounds[0].Answer == "Because it is called from both branches.", "the answer is a round");
	{
		// [[BPR-2322]]. Asked: started when sent, then how it ended, with the
		// question's and the answer's lengths; a refused question says why.
		const auto lines = log->ended();
		expect(lines.size() == 2U && lines[0].Action == core::operation_action::side_chat_ask && lines[0].SideChat->Refusal == core::follow_up_refusal::busy && lines[0].Failure == core::operation_failure::refused,
			   "the busy question is logged as refused");
		const auto& trace = *lines[1].SideChat;
		expect(lines[1].Failure == core::operation_failure::none && trace.Item == core::follow_up_subject_kind::suggested_comment && trace.Round == 1U && trace.QuestionChars == 4U
				   && trace.AnswerChars == 40U && !trace.Apply,
			   "the answered question is logged with its round and lengths");
		const auto started = std::ranges::count_if(log->Events, [](const application::diagnostic_event& aEvent) { return aEvent.Operation == application::diagnostic_operation::side_chat && aEvent.Outcome == application::diagnostic_outcome::started; });
		expect(started == 1, "a question sent is logged as started");
	}

	// Another item: its own follow-up; the first is kept for its key.
	expect(host.open(suggestion("finding:2")) && published.back().Open->Rounds.empty(), "another item opens its own follow-up");
	expect(host.open(suggestion("finding:1")) && published.back().Open->Rounds.size() == 1U, "the first comes back with its rounds");
	// Every chat held is published in brief, open or not, for the list of a
	// report's chats.
	{
		const auto& chats = published.back().Chats;
		expect(chats.size() == 2U && chats[0].Key == "finding:1" && chats[0].Rounds == 1U && chats[0].Excerpt == "Because it is called from both branches." && chats[1].Key == "finding:2" && chats[1].Rounds == 0U,
			   "every held chat is published in brief, by key");
	}

	// A proposal: shown, not applied, until Use.
	answer = std::expected<std::string, std::string>{ "issue: `step()` runs twice; call it once after the branch." };
	expect(host.propose(agent, core::follow_up_apply::update_suggestion, "issue: the loop runs twice.") == core::follow_up_refusal::none, "Update asks for a proposal");
	agentLane.drain();
	decisions.drain();
	const auto proposal = published.back().Open->Proposal;
	expect(proposal && proposal->Text == "issue: `step()` runs twice; call it once after the branch.", "the proposal is shown");
	expect(host.held("finding:1")->Subject.Text == "issue: the loop runs twice.", "nothing replaced before Use");
	expect(host.apply(proposal->Id, "changed meanwhile").Refusal == core::follow_up_refusal::target_changed, "a text changed since is refused");
	const auto used = host.apply(proposal->Id, "issue: the loop runs twice.");
	expect(used.Refusal == core::follow_up_refusal::none && used.Text == proposal->Text && used.Key == "finding:1" && !published.back().Open->Proposal, "Use returns the decision; the window puts it in place");
	{
		// [[BPR-2322]]. The proposal, the refused Use and the Use applied,
		// with before and after lengths.
		const auto lines = log->ended();
		expect(lines.size() == 5U, "a proposal and two Uses are logged");
		expect(lines[2].Action == core::operation_action::side_chat_propose && lines[2].SideChat->Apply == core::follow_up_apply::update_suggestion && lines[2].SideChat->BeforeChars == 27U
				   && lines[2].SideChat->AfterChars == 58U && lines[2].Failure == core::operation_failure::none,
			   "the proposal shown is logged with the lengths of what it replaces and what it proposes");
		expect(lines[3].Action == core::operation_action::side_chat_apply && lines[3].SideChat->Refusal == core::follow_up_refusal::target_changed && lines[3].Failure == core::operation_failure::refused,
			   "a refused Use is logged with why");
		expect(lines[4].Action == core::operation_action::side_chat_apply && lines[4].Failure == core::operation_failure::none && lines[4].SideChat->Apply == core::follow_up_apply::update_suggestion
				   && lines[4].SideChat->BeforeChars == 27U && lines[4].SideChat->AfterChars == 58U,
			   "the Use applied is logged with its before and after lengths");
	}
	{
		// [[BPR-2323]]. A proposal discarded: one line, the action it was
		// for and its length; a stale Discard writes nothing.
		answer = std::expected<std::string, std::string>{ "issue: drop the second call." };
		expect(host.propose(agent, core::follow_up_apply::update_suggestion, proposal->Text) == core::follow_up_refusal::none, "another proposal is asked for");
		agentLane.drain();
		decisions.drain();
		const auto again  = published.back().Open->Proposal;
		const auto before = log->ended().size();
		expect(again && !host.discard(again->Id + 1U) && host.discard(again->Id) && !published.back().Open->Proposal, "Discard drops the proposal shown, not another");
		const auto lines = log->ended();
		expect(lines.size() == before + 1U && lines.back().Action == core::operation_action::side_chat_discard && lines.back().SideChat->Apply == core::follow_up_apply::update_suggestion
				   && lines.back().SideChat->AfterChars == 28U && lines.back().Failure == core::operation_failure::none,
			   "the Discard is logged with its action and the length it dropped");
	}
	{
		// [[BPR-2323]]. Every line about the finding names it by one subject,
		// never its key, and names the agent's protocol.
		const auto subject = application::side_chat_subject("finding:1");
		expect(subject != 0U && subject != application::side_chat_subject("finding:2") && subject == application::side_chat_subject("finding:1"), "a subject is a stable digest of the key");
		const auto ours = std::ranges::all_of(log->Events, [subject](const application::diagnostic_event& aEvent) {
			const auto line = core::parse_operation_diagnosis(aEvent.Summary.text());
			return aEvent.Operation == application::diagnostic_operation::side_chat && aEvent.Request == subject && line && line->SideChat
				&& line->SideChat->Agent == std::optional{ core::agent_protocol::claude_stream_json } && aEvent.Summary.text().find("finding:") == std::string_view::npos;
		});
		expect(ours, "every line names the finding's subject and the agent, never the key");
		// Restore original and Update draft, done by the window outside the
		// chat: one line each, with the rounds the chat has and its agent.
		const auto before = log->Events.size();
		host.note(core::operation_action::side_chat_restore, "finding:1", { .Apply = core::follow_up_apply::update_suggestion, .BeforeChars = 58U, .AfterChars = 27U });
		host.note(core::operation_action::side_chat_update_draft, "report:9:2", { .Apply = core::follow_up_apply::update_draft, .Refusal = core::follow_up_refusal::target_changed, .BeforeChars = 30U, .AfterChars = 58U });
		expect(log->Events.size() == before + 2U, "each is one line");
		const auto restored = core::parse_operation_diagnosis(log->Events[before].Summary.text());
		expect(restored && restored->Action == core::operation_action::side_chat_restore && restored->Failure == core::operation_failure::none && restored->SideChat->Round == 1U
				   && restored->SideChat->Agent == std::optional{ core::agent_protocol::claude_stream_json } && log->Events[before].Request == subject,
			   "a Restore of a held chat's finding names its rounds and agent");
		const auto refused = core::parse_operation_diagnosis(log->Events[before + 1U].Summary.text());
		expect(refused && refused->Action == core::operation_action::side_chat_update_draft && refused->Failure == core::operation_failure::refused && refused->SideChat->Round == 0U && !refused->SideChat->Agent
				   && log->Events[before + 1U].Outcome == application::diagnostic_outcome::failed && log->Events[before + 1U].Request == application::side_chat_subject("report:9:2"),
			   "a refused Update draft of a finding with no chat is a failed line with no agent");
	}

	// A failure and a stop say why; a stopped run's late answer is dropped.
	answer = std::unexpected{ std::string{ "The agent did not answer (timeout)." } };
	static_cast<void>(host.ask(agent, "And now?"));
	agentLane.drain();
	decisions.drain();
	expect(published.back().RunFailure == "The agent did not answer (timeout)." && published.back().Open->Refused == core::follow_up_refusal::failed, "a failure is said");
	answer = std::expected<std::string, std::string>{ "late" };
	static_cast<void>(host.ask(agent, "Stop me"));
	host.stop();
	agentLane.drain();
	decisions.drain();
	expect(published.back().RunFailure == "Stopped." && published.back().Open->Rounds.size() == 1U && published.back().Open->Phase == core::follow_up_phase::idle, "Stop ends the run, adding no round");
	{
		const auto lines = log->ended();
		expect(lines.size() == 11U && lines[9].Failure == core::operation_failure::operation_failed && lines[10].Failure == core::operation_failure::cancelled, "a failed and a stopped question are logged as such");
		// No words: not the question, the answer, the proposal, the item's
		// text, its title or its path.
		for (const auto& event : log->Events) {
			const auto text = std::string{ event.Summary.text() };
			for (const auto* const word : { "Why", "Because", "step()", "loop runs", "second call", "src/a.cpp", "And now", "Stop me", "timeout" }) {
				expect(text.find(word) == std::string::npos, "no line holds any of the words");
			}
		}
	}

	// Closed, nothing is shown; shutdown drops whatever comes back.
	host.close();
	expect(!published.back().Open && host.held("finding:1") != nullptr, "close hides it and keeps it");
	expect(host.open(suggestion("finding:1")), "open again");
	static_cast<void>(host.ask(agent, "Last"));
	const auto before = published.size();
	host.shutdown();
	agentLane.drain();
	decisions.drain();
	expect(published.size() == before && host.is_quiescent(), "after shutdown nothing is published and the host is quiescent");
	auto bad = suggestion("");
	expect(!host.open(bad), "after shutdown, and for an invalid item, nothing opens");

	// [[BPR-2370]]. A launcher: each round starts at once, answers later.
	{
		held_lane lane;
		held_lane decided;
		auto      shown    = std::vector<application::follow_up_projection>{ };
		auto      launched = application::follow_up_host{ static_cast<application::effect_executor&>(lane), static_cast<application::decision_executor&>(decided),
														  [&shown](const application::follow_up_projection& aProjection) { shown.push_back(aProjection); } };
		auto      pending  = std::vector<application::follow_up_answer>{ };
		auto      tokens   = std::vector<std::stop_token>{ };
		auto      messages = std::vector<std::string>{ };
		auto      refuse   = false;
		// The round's Writing style and the skills its question named reach
		// the launcher with it.
		auto skilled         = agent;
		skilled.WritingStyle = "Write plainly.";
		skilled.Skills       = { core::supplement_skill{ .Name = "fixture-item-style", .Source = "fixture", .Origin = "fixture", .Text = "Be brief." } };
		launched.set_launcher([&](const application::follow_up_agent& aAgent, const std::string& aMessage, const std::stop_token aStop, application::follow_up_answer aAnswer) {
			expect(aAgent.Instructions == "Answer the reviewer." && aAgent.WritingStyle == "Write plainly." && aAgent.Skills == skilled.Skills, "the launcher is given the round's agent, its style and skills");
			messages.push_back(aMessage);
			if (refuse) {
				aAnswer(std::unexpected{ std::string{ "The side chat is still answering another item." } });
				return;
			}
			tokens.push_back(aStop);
			pending.push_back(std::move(aAnswer));
		});
		expect(launched.available(), "a launcher makes the side chat available");
		expect(launched.open(suggestion("finding:9")), "an item opens");
		expect(launched.ask(skilled, "Does it read the code?") == core::follow_up_refusal::none && lane.Tasks.empty() && pending.size() == 1U, "the round starts at once, not on the agent lane");
		expect(messages.back().starts_with(core::follow_up_marker) && !launched.is_quiescent() && shown.back().Open->Phase == core::follow_up_phase::asking, "the core's message goes, and the round is outstanding");
		pending.back()(std::string{ "Yes: renderer.cpp clamps only the width." });
		expect(!launched.is_quiescent(), "the answer settles on the decision lane");
		decided.drain();
		expect(launched.is_quiescent() && shown.back().Open->Rounds.size() == 1U && shown.back().Open->Rounds[0].Answer == "Yes: renderer.cpp clamps only the width.", "the answer is a round");

		// Stop: the token says so, and the late answer counts as stopped.
		static_cast<void>(launched.ask(skilled, "And the height?"));
		expect(pending.size() == 2U && !tokens.back().stop_requested(), "the second round starts");
		launched.stop();
		expect(tokens.back().stop_requested(), "Stop reaches the launched run");
		pending.back()(std::string{ "late" });
		decided.drain();
		expect(shown.back().RunFailure == "Stopped." && shown.back().Open->Rounds.size() == 1U && launched.is_quiescent(), "a stopped round adds nothing and says Stopped");

		// Refused before it starts: answered at once, said in words.
		refuse = true;
		static_cast<void>(launched.ask(skilled, "Again?"));
		decided.drain();
		expect(shown.back().RunFailure == "The side chat is still answering another item." && shown.back().Open->Phase == core::follow_up_phase::idle && launched.is_quiescent(), "a refused round says why and ends");

		// RFC-BPR-0130 stage 7. The item chat's History chose a session: its
		// rounds are the chat's, the failure goes, and the next round names
		// the session and what it asked, and carries none of the rounds.
		refuse     = false;
		auto named = std::vector<std::string>{ };
		launched.set_launcher([&](const application::follow_up_agent& aAgent, const std::string& aMessage, const std::stop_token aStop, application::follow_up_answer aAnswer) {
			named.push_back(aAgent.Session + "|" + aAgent.Asked);
			messages.push_back(aMessage);
			tokens.push_back(aStop);
			pending.push_back(std::move(aAnswer));
		});
		auto restoredRounds             = std::vector<core::follow_up_round>(1);
		restoredRounds.front().Question = "Is it read?";
		restoredRounds.front().Answer   = "Yes.";
		expect(launched.restore(std::move(restoredRounds)) == core::follow_up_refusal::none && shown.back().Open->Rounds.size() == 1U && shown.back().Open->InSession && shown.back().RunFailure.empty(),
			   "a chosen session's rounds are the chat's, and the last failure goes");
		auto inSession    = skilled;
		inSession.Session = "item:finding:9";
		static_cast<void>(launched.ask(inSession, "And the width?"));
		expect(named.back() == "item:finding:9|And the width?" && messages.back().find("Reviewer: Is it read?") == std::string::npos, "the round names its session and question, and carries no earlier round");
		expect(launched.restore({ }) == core::follow_up_refusal::busy, "no session is chosen while a round runs");
		pending.back()(std::string{ "Both." });
		decided.drain();
		static_cast<void>(launched.propose(inSession, core::follow_up_apply::update_suggestion, "issue: the loop runs twice."));
		expect(named.back() == "item:finding:9|Update suggested comment", "a proposal is asked as its action's words");
		pending.back()(std::string{ "issue: it runs once per branch." });
		decided.drain();
		expect(launched.restore({ }) == core::follow_up_refusal::none && shown.back().Open->Rounds.empty() && !shown.back().Open->Proposal, "New session empties the chat");

		// Shutdown: an answer after it is dropped.
		refuse = false;
		static_cast<void>(launched.ask(skilled, "Last?"));
		const auto count = shown.size();
		launched.shutdown();
		expect(tokens.back().stop_requested(), "shutdown stops the launched run");
		pending.back()(std::string{ "after" });
		decided.drain();
		expect(shown.size() == count && launched.is_quiescent(), "after shutdown nothing is published, and the host is quiescent");
	}
	// [[BPR-2465]]. A finding's chat proposes a move; the person applies it.
	{
		held_lane  lane;
		held_lane  decided;
		auto       shown = std::vector<application::follow_up_projection>{ };
		auto       edits = application::follow_up_host{ static_cast<application::effect_executor&>(lane), static_cast<application::decision_executor&>(decided),
														[&shown](const application::follow_up_projection& aProjection) { shown.push_back(aProjection); } };
		const auto lines = std::make_shared<recording_log>();
		edits.set_log(lines);
		auto reply = std::string{ "Line 7 declares it.\n\n```bpr-finding-edit\n{\"schema\":\"bpr.finding-edit.v1\",\"first_line\":7}\n```" };
		auto sent  = std::vector<std::string>{ };
		edits.set_runner([&](const application::follow_up_agent&, const std::string& aMessage, std::stop_token) {
			sent.push_back(aMessage);
			return std::expected<std::string, std::string>{ reply };
		});
		// The window's facts: the file's lines are read on the second asking.
		auto judged = std::vector<core::finding_place>{ };
		auto facts  = core::finding_target_facts{ .FileInPullRequest = true, .Reading = true, .BaseToHead = std::nullopt };
		edits.set_target_facts([&](const core::finding_place& aPlace) {
			judged.push_back(aPlace);
			return facts;
		});
		auto finding         = core::finding_content{ };
		finding.Label        = "issue";
		finding.Title        = "The loop runs twice.";
		finding.Body         = "Both branches call it.";
		finding.Place        = { .Path = "src/a.cpp", .First = 3U, .Last = 3U };
		finding.Comment      = "issue: the loop runs twice.";
		finding.CommentPlace = finding.Place;
		auto subject         = suggestion("report:4:2");
		subject.Finding      = finding;
		expect(edits.open(subject), "a report's finding opens its chat");
		expect(edits.ask(agent, "retarget this to line 7") == core::follow_up_refusal::none && shown.back().Open->Phase == core::follow_up_phase::asking, "the question runs");
		lane.drain();
		decided.drain();
		const auto target = core::finding_place{ .Path = "src/a.cpp", .First = 7U, .Last = 7U };
		expect(!sent.empty() && sent.back().find("bpr.finding-edit.v1") != std::string::npos, "the round's message carries the schema");
		expect(shown.back().Open->Rounds.size() == 1U && shown.back().Open->Rounds[0].Answer == "Line 7 declares it." && shown.back().Open->Edit && shown.back().Open->Edit->After.Place == target,
			   "the answer is the round, and its block a proposal waiting");
		expect(judged == std::vector{ target } && shown.back().Open->Edit->Target.Standing == core::finding_target_standing::reading, "its place is judged by the window's facts when it settles: still being read");
		expect(!shown.back().Chats.empty() && shown.back().Chats[0].Proposal, "and the chats in brief say a proposal waits");
		const auto id = shown.back().Open->Edit->Id;
		expect(edits.apply_edit(id, core::finding_edit_scope::finding_and_comment).Refusal == core::finding_edit_refusal::reading && shown.back().Open->Edit, "Apply waits for the file's lines");

		// The lines arrive: ten at the head, changed around line 7.
		facts.Reading          = false;
		facts.BaseToHead       = core::line_correspondence{ .LeftLines = 9U, .RightLines = 10U, .Unchanged = { { .Left = 0U, .Right = 0U, .Length = 6U }, { .Left = 6U, .Right = 7U, .Length = 3U } } };
		const auto shownBefore = shown.size();
		edits.judge_edits();
		expect(shown.size() == shownBefore + 1U && shown.back().Open->Edit->Target.Standing == core::finding_target_standing::attachable, "told the facts changed, the host judges again and publishes");
		edits.judge_edits();
		expect(shown.size() == shownBefore + 1U, "and publishes nothing when nothing changed");
		expect(edits.apply_edit(id + 1U, core::finding_edit_scope::finding_and_comment).Refusal == core::finding_edit_refusal::stale && shown.back().Open->Edit, "another proposal's Apply is refused");

		const auto applied = edits.apply_edit(id, core::finding_edit_scope::finding);
		expect(applied.Refusal == core::finding_edit_refusal::none && applied.Result.Place == target && applied.Result.CommentPlace == finding.CommentPlace && applied.FindingChanged && !applied.CommentMoved,
			   "Apply for the finding alone: the core's decision, the comment left where it was");
		expect(!shown.back().Open->Edit && shown.back().Open->Subject.Finding == std::optional{ applied.Result } && shown.back().Open->Subject.First == 7U && shown.back().Open->Applied == 1U,
			   "the item is the finding as it stands, and the proposal is gone");
		const auto ended = lines->ended();
		expect(ended.size() == 4U && ended.back().Action == core::operation_action::side_chat_apply && ended.back().SideChat && ended.back().SideChat->Apply == std::optional{ core::follow_up_apply::edit_finding }
				   && ended.back().SideChat->Refusal == core::follow_up_refusal::none && ended[1].SideChat->Refusal == core::follow_up_refusal::not_offered && ended[2].SideChat->Refusal == core::follow_up_refusal::stale,
			   "each Apply is a side chat line named edit_finding, with its refusal");
		for (const auto& event : lines->Events) {
			expect(event.Summary.text().find("line 7") == std::string::npos && event.Summary.text().find("src/a.cpp") == std::string::npos, "and no line holds a word or a path");
		}

		// A second proposal is discarded; one for a closed chat stays judged.
		reply = "```bpr-finding-edit\n{\"schema\":\"bpr.finding-edit.v1\",\"label\":\"nitpick\"}\n```";
		static_cast<void>(edits.ask(agent, "make it a nitpick"));
		lane.drain();
		decided.drain();
		expect(shown.back().Open->Edit && shown.back().Open->Edit->After.Label == "nitpick", "another proposal waits");
		const auto endedBefore = lines->ended().size();
		expect(!edits.discard_edit(id) && edits.discard_edit(shown.back().Open->Edit->Id) && !shown.back().Open->Edit && shown.back().Open->Subject.Finding->Label == "issue", "Discard drops it and changes nothing");
		{
			// [[BPR-2323]]. The Discard is one line; the refused one none.
			const auto discarded = lines->ended();
			expect(discarded.size() == endedBefore + 1U && discarded.back().Action == core::operation_action::side_chat_discard && discarded.back().Failure == core::operation_failure::none
					   && discarded.back().SideChat && discarded.back().SideChat->Apply == std::optional{ core::follow_up_apply::edit_finding },
				   "a Discard is one side chat line naming the edit it discarded");
		}
		expect(edits.apply_edit(id, core::finding_edit_scope::finding).Refusal == core::finding_edit_refusal::no_proposal, "and there is nothing left to apply");
		edits.close();
		expect(edits.apply_edit(id, core::finding_edit_scope::finding).Refusal == core::finding_edit_refusal::no_proposal && !edits.discard_edit(id), "a closed chat applies nothing");
	}

	// [[BPR-2465]]. The findings' edits are kept by their own host.
	{
		struct memory_store final : application::finding_edit_store_port
		{
			std::optional<std::vector<core::finding_edit_record>> Kept = std::vector<core::finding_edit_record>{ };
			std::vector<core::finding_edit_record>                Written;
			[[nodiscard]] auto                                    load() -> std::optional<std::vector<core::finding_edit_record>> override { return Kept; }
			[[nodiscard]] auto                                    store(const core::finding_edit_record& aRecord) -> bool override
			{
				Written.push_back(aRecord);
				return true;
			}
		};
		auto digest        = core::agent_findings_digest{ };
		digest[0]          = 9U;
		auto stored        = core::finding_edit_record{ };
		stored.Findings    = digest;
		stored.Ordinal     = 1U;
		stored.Title       = "Kept from before";
		auto older         = stored;
		older.Ordinal      = 2U;
		older.Place        = core::finding_place{ .Path = "src/a.cpp", .First = 7U, .Last = 7U };
		older.CommentPlace = older.Place;
		memory_store store;
		store.Kept = std::vector{ stored, older };
		held_lane effects;
		held_lane lane;
		auto      loaded = 0;
		auto      kept   = application::finding_edit_host{ { .Store = &store, .Effects = &effects, .Decision = &lane, .Loaded = [&loaded] { ++loaded; } } };
		auto      moved  = stored;
		moved.Title.reset();
		moved.Label = "nitpick";
		expect(!kept.is_loaded() && kept.remember(moved) && kept.memory().recall(digest, 1U) == moved, "an edit made before the store answered is remembered at once");
		kept.load();
		kept.load();
		effects.drain();
		lane.drain();
		effects.drain();
		lane.drain();
		expect(kept.is_loaded() && loaded == 1 && kept.memory().recall(digest, 1U) == moved && kept.memory().recall(digest, 2U) == older, "the store is read once; what it kept is adopted under what was remembered meanwhile");
		expect(store.Written == std::vector{ moved }, "and what changed is written");
		expect(!kept.remember(older) && store.Written.size() == 1U, "an edit already kept writes nothing");
		auto restored     = core::finding_edit_record{ };
		restored.Findings = digest;
		restored.Ordinal  = 2U;
		expect(kept.remember(restored) && kept.memory().recall(digest, 2U).empty(), "an empty record restores the finding as its agent wrote it");
		auto invalid  = moved;
		invalid.Label = std::string(core::maximum_finding_edit_label_bytes + 1U, 'x');
		expect(!kept.remember(invalid) && kept.memory().recall(digest, 1U) == moved, "a record beyond its bounds is not kept");
		effects.drain();
		lane.drain();
		expect(store.Written == std::vector{ moved, restored } && kept.is_quiescent(), "writes go one at a time, in order");
		kept.shutdown();
		expect(!kept.remember(stored), "after shutdown nothing is remembered");
	}
	std::cout << "follow-up-host-tests:pass\n";
	return EXIT_SUCCESS;
}
