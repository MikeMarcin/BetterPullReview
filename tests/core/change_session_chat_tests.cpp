/// \file
/// \brief [[BPR-2663]] without Qt, a clock or an agent: what a local draft's
/// Changes session is as a chat. Its turns from what the draft keeps and the
/// run the host holds, a turn's identity from running to kept, where a run's
/// failure stands, what a window saw of a run, the session's row among the
/// report's chats, and which run that starts brings its chat in front.

#include "bpr/core/change_session_chat.hpp"
#include "bpr/core/feedback_evaluation.hpp"
#include "bpr/core/feedback_report.hpp"
#include "bpr/core/local_draft_tour.hpp"

#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;
	using core::change_run_kind;
	using core::change_session_run;
	using core::change_session_stage;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	auto draft() -> core::local_draft
	{
		auto created = core::create_local_draft({ }, { std::string(32U, '1') }, { .Location = "/work/feature", .Repository = { .Volume = 1, .ObjectLow = 10 }, .Worktree = { .Volume = 1, .ObjectLow = 11 } },
												"feature/search", { .Target = { .Remote = "origin", .Repository = { .Host = "github.com", .Owner = "octo", .Name = "app" }, .Branch = "main" } }, { },
												{ .Head = *core::parse_git_commit_oid(std::string(40U, 'a')), .TargetTip = *core::parse_git_commit_oid(std::string(40U, 'b')), .Base = *core::parse_git_commit_oid(std::string(40U, 'c')), .Changes = { { .Path = "a.txt", .Change = core::draft_change::added, .Right = core::draft_side{ .Mode = 0100644, .Object = *core::parse_git_entry_oid(std::string(40U, '1')) } } } },
												100);
		expect(created.has_value(), "a draft is created");
		return *created;
	}

	/// The draft after it kept one turn on `aThread`, as the host keeps a run's.
	auto with_turn(const core::local_draft& aDraft, const std::string_view aThread, const std::string_view aAgent, const std::string_view aName, const bool aAuthor, std::string aText, const std::int64_t aNow,
				   const std::optional<std::uint64_t> aCost = std::nullopt) -> core::local_draft
	{
		auto kept = core::append_turn(aDraft, aDraft.Version, aThread, aAgent, aName, core::local_turn{ .Author = aAuthor, .Text = std::move(aText), .CostMicros = aCost }, aNow);
		expect(kept.has_value(), "the draft keeps the turn");
		return std::move(kept->first);
	}

	/// The draft after it kept a run: the author's turn and the agent's account.
	auto with_run(const core::local_draft& aDraft, std::string aQuestion, std::string aAnswer, const std::int64_t aNow, const std::string_view aAgent = "fixture", const std::string_view aName = "Fixture agent") -> core::local_draft
	{
		return with_turn(with_turn(aDraft, core::local_changes_thread, aAgent, aName, true, std::move(aQuestion), aNow), core::local_changes_thread, aAgent, aName, false, std::move(aAnswer), aNow, 2500U);
	}

	constexpr std::string_view fix_question = "Fix the review feedback accepted on this pull request: 2 items.";

	auto running(const change_session_stage aStage, std::string aQuestion = std::string{ fix_question }) -> change_session_run
	{
		return { .Stage = aStage, .Kind = change_run_kind::fix_feedback, .Question = std::move(aQuestion), .Agent = "Fixture agent" };
	}

	auto ended(std::string aAnswer, std::string aFailure = { }, std::string aQuestion = std::string{ fix_question }) -> change_session_run
	{
		return { .Stage = change_session_stage::ended, .Kind = change_run_kind::fix_feedback, .Question = std::move(aQuestion), .Agent = "Fixture agent", .Answer = std::move(aAnswer), .Failure = std::move(aFailure) };
	}

	void test_names()
	{
		expect(core::change_session_chat_key == "changes" && core::change_session_words == "Changes to this worktree", "the session's key and what it is called");
		expect(core::feedback_chat_key("thread:T1") != core::change_session_chat_key, "no item's chat has the session's key");
		expect(core::change_session_turn_id(1U) == "changes-turn-1" && core::change_session_turn_id(12U) == "changes-turn-12", "a turn is known by its place in the session");
		expect(core::stable_name(change_session_stage::idle) == "idle" && core::stable_name(change_session_stage::starting) == "starting" && core::stable_name(change_session_stage::working) == "working"
				   && core::stable_name(change_session_stage::reading) == "reading" && core::stable_name(change_session_stage::ended) == "ended",
			   "the stages' names");
		expect(core::stable_name(core::report_chat_kind::item) == "item" && core::stable_name(core::report_chat_kind::changes) == "changes", "the rows' kinds' names");
		expect(!core::change_session_running({ }) && core::change_session_running(running(change_session_stage::starting)) && core::change_session_running(running(change_session_stage::working))
				   && core::change_session_running(running(change_session_stage::reading)) && !core::change_session_running(ended("Done.")),
			   "a run goes from when the worktree is recorded until what changed is read");
	}

	void test_empty()
	{
		const auto none = draft();
		expect(core::project_change_session(none, { }, { }).Turns.empty(), "a draft that kept no run has no turn");
		expect(!core::change_session_live_turn(none, { }), "and no run of its own");
		const auto summary = core::summarize_change_session(none, { });
		expect(summary.Key == core::change_session_chat_key && summary.Rounds == 0U && summary.Phase == core::follow_up_phase::idle && summary.Excerpt.empty(), "its summary says nothing");
		expect(core::plan_report_chats(core::with_change_session({ }, 0U), std::vector{ summary }).empty(), "so the report's chats list no session");
		// The worktree is recorded: the agent has no question yet.
		const auto starting = running(change_session_stage::starting, { });
		expect(core::project_change_session(none, starting, { }).Turns.empty() && !core::change_session_live_turn(none, starting), "a run that records the worktree has no turn yet");
		const auto begun = core::summarize_change_session(none, starting);
		expect(begun.Phase == core::follow_up_phase::asking && begun.Rounds == 0U && begun.Excerpt.empty(), "and its summary says a run goes");
		const auto rows = core::plan_report_chats(core::with_change_session({ }, 0U), std::vector{ begun });
		expect(rows.size() == 1U && rows.front().Activity == core::item_chat_activity::answering && rows.front().Kind == core::report_chat_kind::changes, "which is a row already");
	}

	void test_live_turn()
	{
		const auto none    = draft();
		const auto working = running(change_session_stage::working);
		const auto shown   = core::project_change_session(none, working, { });
		expect(shown.Turns.size() == 1U, "the run going is the session's turn");
		const auto& turn = shown.Turns.front();
		expect(turn.Id == "changes-turn-1" && turn.Question == fix_question && turn.Running && turn.Reply.empty() && !turn.Ending && turn.Failure.empty(), "running, with what was asked of the agent");
		expect(core::change_session_live_turn(none, working) == std::optional<std::string>{ "changes-turn-1" }, "and it is the run's own turn");
		expect(core::project_change_session(none, running(change_session_stage::reading), { }).Turns.front().Running, "it runs until what changed is read");

		const auto summary = core::summarize_change_session(none, working);
		expect(summary.Phase == core::follow_up_phase::asking && summary.Rounds == 0U && summary.Excerpt == fix_question && summary.ExcerptAsked, "the row says what was asked while it goes");

		// Ended, and the draft has not kept it: the host's account is the turn.
		const auto done  = ended("Renamed the helper.\n\n```bpr-feedback-fix\n{\"items\":[]}\n```");
		const auto after = core::project_change_session(none, done, { });
		expect(after.Turns.size() == 1U && after.Turns.front().Id == "changes-turn-1", "the ended run keeps its turn");
		expect(!after.Turns.front().Running && after.Turns.front().Reply == "Renamed the helper." && after.Turns.front().Ending && after.Turns.front().Ending->Agent == "Fixture agent"
				   && after.Turns.front().Actions.Copy,
			   "with the agent's account, without the block the report reads");
		expect(core::change_session_live_turn(none, done) == std::optional<std::string>{ "changes-turn-1" }, "still the run's own until the draft keeps it");
		const auto unkept = core::summarize_change_session(none, done);
		expect(unkept.Rounds == 1U && unkept.Phase == core::follow_up_phase::idle && unkept.Excerpt == "Renamed the helper." && !unkept.ExcerptAsked, "and counts as a run in its row");

		const auto failed = core::project_change_session(none, ended({ }, "The agent could not be started."), { });
		expect(failed.Turns.size() == 1U && failed.Turns.front().Reply.empty() && failed.Turns.front().Failure == "The agent could not be started." && !failed.Turns.front().Actions.Copy,
			   "a run that fell short says why on its turn");
		expect(core::summarize_change_session(none, ended({ }, "The agent could not be started.")).Excerpt == "The agent could not be started.", "and in its row");
	}

	void test_kept_turns()
	{
		const auto one = with_run(draft(), std::string{ fix_question }, "Renamed the helper.", 200);
		// The host still holds the run the draft now keeps: one turn, not two.
		const auto done  = ended("Renamed the helper.");
		const auto shown = core::project_change_session(one, done, { });
		expect(shown.Turns.size() == 1U, "the run the draft keeps is not shown again from the host");
		const auto& turn = shown.Turns.front();
		expect(turn.Id == "changes-turn-1" && turn.Question == fix_question && turn.Reply == "Renamed the helper." && !turn.Running, "the kept turn has the running turn's identity");
		expect(turn.Ending && turn.Ending->Agent == "Fixture agent" && turn.Ending->Outcome == core::agent_turn_outcome::answered && turn.Ending->Cost == std::optional<core::agent_cost>{ 2'500'000U },
			   "and says who answered and what the run cost");
		expect(!core::change_session_live_turn(one, done), "no turn is the host's own once the draft keeps the run");
		expect(core::project_change_session(one, { }, { }) == shown, "the draft alone shows the same after a restart");

		// The host's failure is not kept by the draft: it stands on the kept turn.
		const auto shortfall = core::project_change_session(one, ended("Renamed the helper.", "The branch moved while the agent ran."), { });
		expect(shortfall.Turns.size() == 1U && shortfall.Turns.front().Reply == "Renamed the helper." && shortfall.Turns.front().Failure == "The branch moved while the agent ran.",
			   "why the kept run fell short stands on its turn while the host holds it");

		// The same question asked again is another run: its turn comes after.
		const auto again = core::project_change_session(one, running(change_session_stage::working), { });
		expect(again.Turns.size() == 2U && again.Turns[0].Id == "changes-turn-1" && !again.Turns[0].Running && again.Turns[1].Id == "changes-turn-2" && again.Turns[1].Running,
			   "a further run is a further turn of the same session");
		expect(core::change_session_live_turn(one, running(change_session_stage::working)) == std::optional<std::string>{ "changes-turn-2" }, "the second turn is the run's");
		const auto other = core::project_change_session(one, ended("Split the function."), { });
		expect(other.Turns.size() == 2U && other.Turns[1].Reply == "Split the function.", "an ended run with another account is not the kept one");

		// Recording the next run starts no turn: the kept one stays the last.
		expect(core::project_change_session(one, running(change_session_stage::starting, { }), { }).Turns.size() == 1U, "the kept turns stand while the next run's worktree is recorded");

		const auto two     = with_run(one, "Iterate on the result: keep the old name as an alias.", "Kept the alias.", 300);
		const auto both    = core::project_change_session(two, ended("Kept the alias.", { }, "Iterate on the result: keep the old name as an alias."), { });
		const auto summary = core::summarize_change_session(two, ended("Kept the alias.", { }, "Iterate on the result: keep the old name as an alias."));
		expect(both.Turns.size() == 2U && both.Turns[0].Reply == "Renamed the helper." && both.Turns[1].Reply == "Kept the alias." && both.Turns[1].Id == "changes-turn-2", "runs read oldest first");
		expect(summary.Rounds == 2U && summary.Excerpt == "Kept the alias." && summary.Phase == core::follow_up_phase::idle, "the row counts the runs and says the last account");
	}

	void test_other_conversations()
	{
		// A question (Evaluate, a suggestion, Draft replies) is the feedback's own
		// conversation: no turn here.
		auto asked = with_turn(draft(), core::local_feedback_thread, "fixture", "Fixture agent", true, "What does this stop cover?", 150);
		asked      = with_turn(asked, core::local_feedback_thread, "fixture", "Fixture agent", false, "The renderer.", 150);
		expect(core::project_change_session(asked, { }, { }).Turns.empty(), "only the Changes session's turns are the session's");
		// Runs with two agents are two conversations of one session, by when kept.
		auto mixed       = with_run(asked, "First.", "Did the first.", 200, "fixture", "Fixture agent");
		mixed            = with_run(mixed, "Second.", "Did the second.", 300, "other", "Other agent");
		mixed            = with_run(mixed, "Third.", "Did the third.", 400, "fixture", "Fixture agent");
		const auto shown = core::project_change_session(mixed, { }, { });
		expect(shown.Turns.size() == 3U && shown.Turns[0].Question == "First." && shown.Turns[1].Question == "Second." && shown.Turns[2].Question == "Third.", "the session reads in the order its runs were kept");
		expect(shown.Turns[1].Ending && shown.Turns[1].Ending->Agent == "Other agent" && shown.Turns[2].Ending->Agent == "Fixture agent", "each turn names the agent that ran it");
		// A question kept without its account still reads.
		const auto half = with_turn(draft(), core::local_changes_thread, "fixture", "Fixture agent", true, "Fix it.", 200);
		const auto lone = core::project_change_session(half, { }, { });
		expect(lone.Turns.size() == 1U && lone.Turns.front().Reply.empty() && !lone.Turns.front().Failure.empty() && !lone.Turns.front().Running, "a turn kept without its account says so");
	}

	void test_bounds()
	{
		// The draft keeps a turn within its bound; the host holds all of it.
		const auto longQuestion = std::string(core::maximum_local_turn_bytes + 40U, 'q');
		const auto longAnswer   = std::string(core::maximum_local_turn_bytes + 40U, 'a');
		const auto kept         = with_run(draft(), longQuestion.substr(0U, core::maximum_local_turn_bytes), longAnswer.substr(0U, core::maximum_local_turn_bytes), 200);
		const auto shown        = core::project_change_session(kept, ended(longAnswer, { }, longQuestion), { });
		expect(shown.Turns.size() == 1U, "a run kept cut at a turn's bound is still the host's run");
	}

	void test_facts()
	{
		const auto one                   = with_run(draft(), std::string{ fix_question }, "Renamed the helper.", 200);
		auto       facts                 = core::change_session_facts{ };
		facts.Seconds["changes-turn-1"]  = 72;
		facts.Activity["changes-turn-1"] = core::chat_activity{ .Seconds = 72 };
		facts.Seconds["changes-turn-9"]  = 5;
		const auto shown                 = core::project_change_session(one, ended("Renamed the helper."), facts);
		expect(shown.Turns.front().Ending->Seconds == std::optional<std::int64_t>{ 72 } && shown.Turns.front().Activity && shown.Turns.front().Activity->Seconds == 72,
			   "an ended turn says how long the window saw its run take and what it did");
		const auto live = core::project_change_session(one, running(change_session_stage::working), facts);
		expect(live.Turns.size() == 2U && !live.Turns[1].Activity && !live.Turns[1].Ending, "a running turn's activity is live, not kept");
		expect(core::project_change_session(one, { }, { }).Turns.front().Ending->Seconds == std::nullopt, "a turn nobody timed says no time");
	}

	void test_row()
	{
		const auto one      = with_run(draft(), std::string{ fix_question }, "Renamed the helper.", 200);
		const auto items    = std::vector<core::report_chat_finding>{ { .Key = "feedback:thread:T1", .Title = "Rename this.", .Path = "src/a.cpp", .First = 3U, .Last = 3U } };
		const auto findings = core::with_change_session(items, 0U);
		expect(findings.size() == 2U && findings.front().Key == core::change_session_chat_key && findings.front().Title == core::change_session_words && findings.front().Kind == core::report_chat_kind::changes
				   && findings.back().Kind == core::report_chat_kind::item,
			   "the session is listed first among the report's chats");
		const auto chats = std::vector<core::item_chat_summary>{ { .Key = "feedback:thread:T1", .Rounds = 1U, .Excerpt = "It guards a retry." }, core::summarize_change_session(one, { }) };
		const auto rows  = core::plan_report_chats(findings, chats);
		expect(rows.size() == 2U && rows[0].Key == core::change_session_chat_key && rows[0].Kind == core::report_chat_kind::changes && rows[0].Rounds == 1U && rows[0].Activity == core::item_chat_activity::unread
				   && rows[0].Excerpt == "Renamed the helper." && rows[1].Kind == core::report_chat_kind::item,
			   "its row says a run finished unread, before the items' chats");
		const auto seen = core::plan_report_chats(core::with_change_session(items, 1U), chats);
		expect(seen[0].Activity == core::item_chat_activity::read, "and reads as read once its run was on screen");
		const auto going = core::plan_report_chats(core::with_change_session(items, 1U), std::vector{ core::summarize_change_session(one, running(change_session_stage::working)) });
		expect(going.size() == 1U && going[0].Activity == core::item_chat_activity::answering && going[0].ExcerptAsked && going[0].Rounds == 1U, "while a run goes it says so, and what was asked");
		expect(core::decide_report_chats_page(false, going.size()) == core::report_chats_page::list && core::decide_report_chats_page(true, going.size()) == core::report_chats_page::chat,
			   "the drawer lists it, or shows its chat while that is open");
	}

	void test_reveal()
	{
		const auto idle     = change_session_run{ };
		const auto starting = running(change_session_stage::starting, { });
		const auto working  = running(change_session_stage::working);
		expect(core::change_session_reveals(idle, starting, true), "a fix run that starts with Feedback's report in front brings its session in front");
		expect(core::change_session_reveals(ended("Done."), starting, true), "so does the next one after a run ended");
		expect(!core::change_session_reveals(idle, starting, false), "not behind another tab");
		expect(!core::change_session_reveals(starting, working, true) && !core::change_session_reveals(working, running(change_session_stage::reading), true), "a run already going is not brought in front again");
		expect(!core::change_session_reveals(working, ended("Done."), true) && !core::change_session_reveals(idle, idle, true), "nor is one that ended, or none");
		// Only the run that addresses feedback: no other change run, and no
		// question (a suggestion is a question, not a run).
		for (const auto kind : { change_run_kind::fix_note, change_run_kind::ask_for_change, change_run_kind::update_from_target }) {
			auto other = starting;
			other.Kind = kind;
			expect(!core::change_session_reveals(idle, other, true), "another kind of change run opens no session by itself");
		}
		auto unknown = starting;
		unknown.Kind.reset();
		expect(!core::change_session_reveals(idle, unknown, true), "a run of no known kind opens nothing");
	}
} // namespace

int main()
{
	test_names();
	test_empty();
	test_live_turn();
	test_kept_turns();
	test_other_conversations();
	test_bounds();
	test_facts();
	test_row();
	test_reveal();
	std::cout << "change-session-chat-tests:pass\n";
	return EXIT_SUCCESS;
}
