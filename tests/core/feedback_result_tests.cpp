/// \file
/// \brief RFC-BPR-0145 ([[BPR-2572]]) without Qt, a clock or an agent: the
/// items one press of Implement carries out (an unanswered Needs your answer
/// left open, an answered one with my answer), the commit's words the
/// drafting run gives, the replies the agent drafted kept on the draft and
/// told from one I edited, what was not done, Iterate… on the result as a
/// brief whose question is my words and whose data is quoted, a round that
/// keeps what it did not report on, which replies a round redrafts, what
/// changed since, and the files I edited by hand between rounds.

#include "bpr/core/feedback_evaluation.hpp"
#include "bpr/core/feedback_fix.hpp"
#include "bpr/core/feedback_replies.hpp"
#include "bpr/core/feedback_result.hpp"
#include "bpr/core/local_draft_change_run.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace {
	using namespace bpr;
	using core::feedback_disposition;
	using core::feedback_fix_outcome;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	constexpr const char* head = "hhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhh";

	auto source() -> core::feedback_source
	{
		auto read    = core::feedback_source{ .Repository = "octo/app", .Number = 7U, .Viewer = "me", .Head = head, .ThreadsRead = true };
		read.Threads = {
			{ .Id = "T1", .Path = "src/a.cpp", .Line = 3U, .OriginalLine = 3U, .Posts = { { .Id = "c1", .Author = "rev", .Body = "Rename this." } } },
			{ .Id = "T2", .Path = "src/a.cpp", .Line = 9U, .OriginalLine = 9U, .Posts = { { .Id = "c2", .Author = "rev", .Body = "Why a loop here?" } } },
			{ .Id = "T3", .Path = "src/b.cpp", .Line = 1U, .OriginalLine = 1U, .Posts = { { .Id = "c3", .Author = "rev", .Body = "Should this be public?" } } },
		};
		read.Reviews = { { .Id = "R1", .Author = "rev", .Body = "Please split this.", .Kind = core::feedback_review_kind::changes_requested } };
		read.Checks  = { { .Name = "build", .Run = "run-1", .Commit = head, .Required = true, .Failed = true } };
		return read;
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

	/// T1 and the check decided Fix, the review Won't change; T2 is proposed
	/// Fix, T3 Needs your answer.
	auto decided() -> core::local_draft
	{
		auto d = draft();
		for (const auto& [item, disposition, seen] : { std::tuple{ "thread:T1", feedback_disposition::fix, "c1" }, std::tuple{ "review:R1", feedback_disposition::wont_change, "R1" },
													   std::tuple{ "check:build", feedback_disposition::fix, "run-1" } }) {
			auto next = core::set_feedback_disposition(d, d.Version, item, disposition, seen, 200);
			expect(next.has_value(), "a disposition is set");
			d = std::move(*next);
		}
		d.Evaluation = core::feedback_evaluation{ .Agent     = "fixture",
												  .AgentName = "Fixture agent",
												  .Asked     = { { .Item = "thread:T2", .Seen = "c2" }, { .Item = "thread:T3", .Seen = "c3" } },
												  .Proposals = { { .Item = "thread:T2", .Verdict = core::feedback_verdict::fix, .Reason = "A loop is slow.", .Plan = "Use find." },
																 { .Item = "thread:T3", .Verdict = core::feedback_verdict::needs_your_answer, .Reason = "Only you know who calls it." } } };
		return d;
	}

	auto list_of(const core::local_draft& aDraft) -> core::feedback_list { return core::select_feedback_items(source(), aDraft.Feedback); }

	auto reported(const core::local_draft& aDraft, std::vector<core::feedback_fix_item> aItems, const std::optional<std::string_view> aWords = std::nullopt) -> core::local_draft
	{
		auto kept = core::record_feedback_fix(aDraft, aDraft.Version, aItems, 1U, "fixture", "Fixture agent", 300, aWords);
		expect(kept.has_value(), "the report is kept");
		return std::move(*kept);
	}

	void test_implement_items()
	{
		auto d = decided();
		expect(core::implement_items(d.Evaluation, list_of(d)) == std::vector<std::string>{ "thread:T1", "thread:T2", "check:build" },
			   "AC04: the items to fix once the proposal is taken as shown; an unanswered Needs your answer is left open");
		auto evaluation = *d.Evaluation;
		evaluation.Answers.push_back({ .Item = "thread:T3", .Text = "Keep it private." });
		d.Evaluation    = evaluation;
		const auto list = core::with_proposals_accepted(d.Evaluation, list_of(d));
		const auto take = core::implement_items(d.Evaluation, list_of(d));
		expect(take == std::vector<std::string>{ "thread:T1", "thread:T2", "thread:T3", "check:build" }, "an answered one goes with my answer");
		const auto brief = core::brief_feedback_fix(source(), list, d.Evaluation, take);
		expect(brief && brief->Asked.size() == 4U && brief->Data.find("Keep it private.") > brief->Data.find("```bpr-feedback-plans"), "with my answer in the brief, as quoted data");
		const auto plain = core::brief_feedback_fix(source(), list, d.Evaluation, { });
		expect(plain && plain->Asked.size() == 3U, "Fix accepted items, by itself, is still the items decided Fix");
	}

	void test_commit_words()
	{
		auto       d     = decided();
		const auto list  = core::with_proposals_accepted(d.Evaluation, list_of(d));
		const auto bare  = core::brief_feedback_replies(source(), list, d, { }, { });
		const auto words = std::string_view{ "\"commit\": {\"subject\"" };
		expect(bare && bare->Data.find(words) == std::string::npos, "nothing changed: no commit asked for");
		d                = reported(d, { { .Item = "thread:T1", .Outcome = feedback_fix_outcome::changed, .Files = { "src/a.cpp" }, .Summary = "Renamed it." } });
		const auto asked = core::brief_feedback_replies(source(), list, d, { }, { });
		expect(asked && asked->Data.find(words) != std::string::npos && asked->Data.find("Commit nothing.") != std::string::npos, "AC04: changes to commit: the commit's words too");
		const auto answer = core::read_feedback_replies("Drafted.\n\n```bpr-feedback-replies\n{\"replies\": [{\"item\": \"thread:T1\", \"body\": \"Renamed.\"}], "
														"\"commit\": {\"subject\": \"Rename the counter\\nsecond line\", \"description\": \"Answers the review.\\n\"}}\n```",
														asked->Asked);
		expect(answer.Replies.size() == 1U && answer.Commit && answer.Commit->Subject == "Rename the counter" && answer.Commit->Description == "Answers the review.",
			   "the subject is one line, the description without its last line end");
		const auto none = core::read_feedback_replies("```bpr-feedback-replies\n{\"replies\": [], \"commit\": {\"subject\": \"\", \"description\": \"x\"}}\n```", asked->Asked);
		expect(!none.Commit, "no subject: no commit's words");
	}

	void test_replies_record()
	{
		auto       d      = decided();
		const auto first  = std::vector<core::feedback_drafted_reply>{ { .Item = "thread:T1", .Thread = "T1", .Body = "Renamed it." }, { .Item = "review:R1", .Body = "Keeping it whole." } };
		auto       kept   = core::record_feedback_replies(d, d.Version, first, 400);
		const auto record = kept ? kept->FeedbackReplies : std::nullopt;
		expect(record && record->Round == 1U && record->Items.size() == 2U && record->Items[0].Item == "review:R1" && !record->Items[1].Redrafted, "AC06: the replies kept, in identity order");
		expect(core::agent_drafted(*kept, "thread:T1", "Renamed it.\n") && !core::agent_drafted(*kept, "thread:T1", "Renamed it, thanks.") && !core::agent_drafted(*kept, "thread:T2", "x"),
			   "AC06: the agent's until its words are edited");
		expect(!core::record_feedback_replies(d, d.Version + 1U, first, 400), "stale against another version");
		const auto round = core::record_feedback_replies(*kept, kept->Version, std::vector<core::feedback_drafted_reply>{ { .Item = "thread:T1", .Thread = "T1", .Body = "Renamed it to count." } }, 500);
		expect(round && round->FeedbackReplies->Round == 2U && core::drafted_reply_of(*round, "thread:T1")->Redrafted && core::drafted_reply_of(*round, "thread:T1")->Round == 2U
				   && core::drafted_reply_of(*round, "review:R1")->Round == 1U,
			   "a redraft replaces the item's reply and says so; the others keep theirs");
		const auto encoded = core::encode_local_draft(*round);
		const auto decoded = core::decode_local_draft(encoded);
		expect(decoded && decoded->FeedbackReplies == round->FeedbackReplies, "the record round-trips with the draft");
		expect(core::decode_local_draft(core::encode_local_draft(d)) == d, "a draft with none keeps its earlier bytes' meaning");
		auto broken = *round->FeedbackReplies;
		broken.Items.push_back({ .Item = "thread:T9", .Body = "", .Round = 1U });
		expect(!core::valid(broken), "an empty body is refused");
	}

	void test_not_done()
	{
		auto d         = decided();
		d              = reported(d, { { .Item = "check:build", .Outcome = feedback_fix_outcome::could_not, .Summary = "A runner image fails." }, { .Item = "thread:T1", .Outcome = feedback_fix_outcome::changed, .Files = { "src/a.cpp" } } });
		auto missing   = d;
		auto decisions = core::set_feedback_disposition(missing, missing.Version, "thread:T2", feedback_disposition::fix, "c2", 300);
		expect(decisions.has_value(), "T2 decided Fix");
		missing        = reported(*decisions, { { .Item = "thread:T2", .Outcome = feedback_fix_outcome::not_reported } });
		const auto out = core::feedback_not_done_items(missing, list_of(missing));
		expect(out.size() == 3U && out[0].Item == "thread:T2" && out[0].Kind == core::feedback_not_done_kind::not_reported && out[1].Item == "thread:T3"
				   && out[1].Kind == core::feedback_not_done_kind::waiting_for_answer && out[1].Why == "Only you know who calls it." && out[2].Item == "check:build"
				   && out[2].Kind == core::feedback_not_done_kind::could_not && out[2].Why == "A runner image fails.",
			   "AC04, AC05: what could not be fixed with its reason, what the run said nothing of, and what waits for my answer");
		auto evaluation = *d.Evaluation;
		evaluation.Answers.push_back({ .Item = "thread:T3", .Text = "Keep it private." });
		d.Evaluation = evaluation;
		expect(core::feedback_not_done_items(d, list_of(d)).size() == 1U, "an answered item no longer waits");
	}

	void test_iteration_brief_and_record()
	{
		auto d          = decided();
		d               = reported(d, { { .Item = "check:build", .Outcome = feedback_fix_outcome::could_not, .Summary = "A runner image fails." }, { .Item = "thread:T1", .Outcome = feedback_fix_outcome::changed, .Files = { "src/a.cpp" }, .Summary = "Renamed it." } });
		const auto list = list_of(d);
		expect(!core::brief_feedback_result_iteration(source(), list, d, "  \n", { }), "no words: no round");
		const auto brief = core::brief_feedback_result_iteration(source(), list, d, "Use a named constant, not a literal.", { });
		expect(brief && brief->Question == "Use a named constant, not a literal." && brief->Asked.size() == 2U && brief->Words == brief->Question && brief->Chosen.empty(), "AC05: my words are the question; about every item to fix");
		expect(brief->Data.find("```bpr-feedback-items") != std::string::npos && brief->Data.find("Rename this.") > brief->Data.find("```bpr-feedback-items")
				   && brief->Data.find("Renamed it.") > brief->Data.find(core::feedback_result_fence),
			   "the reviewers' words and the result so far are quoted data");
		expect(brief->Data.find("make no commit") != std::string::npos && brief->Data.find("`bpr-feedback-fix`") != std::string::npos, "a fix run's answer form, no commit");
		const auto selected = core::brief_feedback_result_iteration(source(), list, d, "Only the review, please.", std::vector<std::string>{ "review:R1" });
		expect(selected && selected->Asked.size() == 1U && selected->Asked.front().Item == "review:R1", "about the item I selected, whatever its disposition");

		// A round keeps what it did not report on, and my words.
		auto read  = core::read_feedback_fix("```bpr-feedback-fix\n{\"items\": [{\"item\": \"thread:T1\", \"fixed\": true, \"files\": [\"src/a.cpp\"], \"summary\": \"Named it.\"}]}\n```", brief->Asked);
		auto round = reported(d, read.Items, brief->Question);
		expect(round.FeedbackFix->Run == 2U && round.FeedbackFix->WordsRun == 2U && round.FeedbackFix->Words == std::vector<std::string>{ "Use a named constant, not a literal." },
			   "the round's words are kept");
		expect(core::fix_of(round, "check:build")->Run == 1U && core::fix_of(round, "check:build")->Outcome == feedback_fix_outcome::could_not && core::fix_of(round, "thread:T1")->Run == 2U,
			   "an item the round did not report on keeps its report");
		expect(core::feedback_changed_since(round, "thread:T1") && !core::feedback_changed_since(round, "check:build"), "AC05: what the round changed is marked");
		const auto again = core::brief_feedback_result_iteration(source(), list, round, "And the check.", { });
		expect(again && again->Data.find("Use a named constant") > again->Data.find("```bpr-feedback-result-rounds"), "my earlier rounds are quoted data");
		expect(core::decode_local_draft(core::encode_local_draft(round)) == round, "the words round-trip with the draft");
		const auto plain = reported(round, { { .Item = "thread:T1", .Outcome = feedback_fix_outcome::changed, .Files = { "src/a.cpp" } } });
		expect(!core::feedback_changed_since(plain, "thread:T1"), "an item's own Fix after it is not a round on the result");
		expect(core::feedback_chosen_files(round, std::vector<std::string>{ "thread:T1", "check:build" }) == std::vector<std::string>{ "src/a.cpp" }, "the selected items' files may change");
		expect(core::feedback_leave_data({ }).empty(), "nothing to leave: no block");
		const auto leave = core::feedback_leave_data(std::vector<std::string>{ "b.txt", "a.txt", "b.txt" });
		expect(leave.find("[\"a.txt\",\"b.txt\"]") > leave.find(core::feedback_leave_fence), "the files to leave, sorted, as quoted data");
	}

	void test_redraft()
	{
		auto d = decided();
		auto t = core::set_feedback_disposition(d, d.Version, "thread:T2", feedback_disposition::fix, "c2", 250);
		expect(t.has_value(), "T2 decided Fix");
		d         = reported(*t, { { .Item = "thread:T1", .Outcome = feedback_fix_outcome::changed, .Files = { "src/a.cpp" } }, { .Item = "thread:T2", .Outcome = feedback_fix_outcome::changed, .Files = { "src/a.cpp" } } });
		auto kept = core::record_feedback_replies(d, d.Version,
												  std::vector<core::feedback_drafted_reply>{ { .Item = "thread:T1", .Thread = "T1", .Body = "Renamed." },
																							 { .Item = "thread:T2", .Thread = "T2", .Body = "Used find." },
																							 { .Item = "review:R1", .Body = "Keeping it." } },
												  400);
		expect(kept.has_value(), "replies kept");
		d = std::move(*kept);
		// I edit T2's reply by hand; then a round on the whole result changes both.
		const auto current = std::vector<core::feedback_current_reply>{ { .Item = "thread:T1", .Body = "Renamed." }, { .Item = "thread:T2", .Body = "Used find, as you said." } };
		expect(core::feedback_redraft_items(d, list_of(d), current, { }).empty(), "no round on the result yet: nothing to redraft");
		auto round = reported(d, { { .Item = "thread:T1", .Outcome = feedback_fix_outcome::changed, .Files = { "src/a.cpp" } }, { .Item = "thread:T2", .Outcome = feedback_fix_outcome::changed, .Files = { "src/a.cpp" } } },
							  std::string_view{ "Name the constant." });
		expect(core::feedback_redraft_items(round, list_of(round), current, { }) == std::vector<std::string>{ "thread:T1" }, "AC05: the agent's reply is redrafted; the one I edited is left");
		expect(core::feedback_redraft_items(round, list_of(round), current, std::vector<std::string>{ "thread:T2" }) == std::vector<std::string>{ "thread:T1", "thread:T2" },
			   "unless I selected its item");
		expect(core::feedback_redraft_items(round, list_of(round), { }, { }) == std::vector<std::string>{ "thread:T1", "thread:T2" }, "an affected item with no reply gets one");
		expect(core::feedback_redraft_items(round, list_of(round), current, std::vector<std::string>{ "review:R1" }) == std::vector<std::string>{ "thread:T1", "review:R1" },
			   "a selected item with nothing changed is redrafted too");
		auto redrafted = core::record_feedback_replies(round, round.Version, std::vector<core::feedback_drafted_reply>{ { .Item = "review:R1", .Body = "Keeping it whole." } }, 500);
		expect(redrafted && core::feedback_changed_since(*redrafted, "review:R1"), "a redrafted reply is what changed since");
	}

	void test_hand_edited()
	{
		const auto bytes   = [](const std::string_view aText) { return std::optional{ std::vector<std::uint8_t>{ aText.begin(), aText.end() } }; };
		auto       a       = core::run_change{ .Path = "a.txt", .Before = bytes("a"), .After = bytes("a run") };
		auto       b       = core::run_change{ .Path = "b.txt", .Before = bytes("b"), .After = bytes("b run") };
		auto       c       = core::run_change{ .Path = "c.txt", .Before = bytes("c"), .After = bytes("c run"), .State = core::run_change_state::reverted };
		auto       d       = core::run_change{ .Path = "d.txt", .Before = bytes("d"), .After = bytes("d run") };
		auto       e       = core::run_change{ .Path = "e.txt", .Before = bytes("e"), .After = bytes("e run"), .State = core::run_change_state::reverted };
		const auto earlier = std::vector<core::run_change>{ a, b, c, d, e };
		auto       record  = core::recorded_worktree{ .Branch = "feature" };
		record.Files       = { { .Path = "a.txt", .Bytes = bytes("a run") }, { .Path = "b.txt", .Bytes = bytes("b mine") }, { .Path = "c.txt", .Bytes = bytes("c mine") }, { .Path = "e.txt", .Bytes = bytes("e") } };
		expect(core::hand_edited(earlier, record) == std::vector<std::string>{ "b.txt", "c.txt" },
			   "a file that no longer holds what the run left, or what its revert put back; a committed one and an untouched revert are not");
	}
} // namespace

auto main() -> int
{
	test_implement_items();
	test_commit_words();
	test_replies_record();
	test_not_done();
	test_iteration_brief_and_record();
	test_redraft();
	test_hand_edited();
	std::cout << "feedback-result-tests:pass\n";
	return EXIT_SUCCESS;
}
