/// \file
/// \brief [[BPR-2664]] without Qt, Git or an agent: what a feedback fix run
/// left, said whole (files, a moved branch, each item, and plainly when it
/// changed nothing), and what a branch its pull request is ahead of can do:
/// Fetch and Update where it only lacks commits, a merge by hand where each
/// has commits the other lacks, and no fix run until then. And that a
/// response with nothing to send plans no push.

#include "bpr/core/feedback_fix_product.hpp"
#include "bpr/core/feedback_response.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;
	using core::feedback_fix_outcome;
	using core::feedback_head;
	using core::feedback_head_state;
	using core::feedback_product_standing;
	using core::feedback_recovery_step;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	auto change(std::string aPath, const core::run_change_state aState = core::run_change_state::pending) -> core::run_change
	{
		auto made  = core::run_change{ };
		made.Path  = std::move(aPath);
		made.State = aState;
		return made;
	}

	auto record() -> core::feedback_fix_record
	{
		auto kept  = core::feedback_fix_record{ .Run = 2U, .After = 1U, .Agent = "fixture", .AgentName = "Fixture agent" };
		kept.Items = {
			{ .Item = "check:build", .Outcome = feedback_fix_outcome::could_not, .Run = 1U, .Summary = "An earlier run could not." },
			{ .Item = "thread:T1", .Outcome = feedback_fix_outcome::changed, .Run = 2U, .Files = { "src/parser.cpp" }, .Summary = "Counts the tokens." },
			{ .Item = "thread:T2", .Outcome = feedback_fix_outcome::could_not, .Run = 2U, .Summary = "The header is generated." },
			{ .Item = "thread:T3", .Outcome = feedback_fix_outcome::not_reported, .Run = 2U },
		};
		return kept;
	}

	void test_names()
	{
		expect(core::stable_name(feedback_product_standing::uncommitted) == "uncommitted" && core::stable_name(feedback_product_standing::refs_moved) == "refs_moved"
				   && core::stable_name(feedback_product_standing::no_change) == "no_change",
			   "the standings' names");
		expect(core::stable_name(feedback_recovery_step::none) == "none" && core::stable_name(feedback_recovery_step::fetch_and_update) == "fetch_and_update"
				   && core::stable_name(feedback_recovery_step::merge_by_hand) == "merge_by_hand",
			   "the recovery steps' names");
	}

	void test_no_change()
	{
		// The owner's run: nothing changed, nothing committed, the agent said why.
		auto kept          = core::feedback_fix_record{ .Run = 1U, .After = 1U, .Agent = "fixture", .AgentName = "Fixture agent" };
		kept.Items         = { { .Item = "thread:T1", .Outcome = feedback_fix_outcome::could_not, .Run = 1U, .Summary = "The file is read-only here." },
							   { .Item = "thread:T2", .Outcome = feedback_fix_outcome::not_reported, .Run = 1U } };
		const auto product = core::feedback_run_product_of({ .Account = "I could not edit the worktree.", .Record = &kept });
		expect(product.nothing() && product.Standing == feedback_product_standing::no_change && product.Files.empty() && product.Refs.empty(), "a run that changed no file and moved no branch changed nothing");
		expect(core::feedback_product_headline(product) == "The run changed no file and made no commit.", "and that is said exactly");
		expect(product.Items.size() == 2U && product.Account == "I could not edit the worktree.", "with every item it was asked and the agent's own account");
		expect(core::feedback_product_item_words(product.Items[0], "Fixture agent") == "not fixed. The file is read-only here.", "an item not fixed says the agent's reason");
		expect(core::feedback_product_item_words(product.Items[1], "Fixture agent") == "Fixture agent said nothing of this item.", "an item the agent passed over says so");
		expect(core::feedback_product_item_words({ .Item = "x", .Outcome = feedback_fix_outcome::could_not }, { }) == "not fixed. The agent gave no reason.", "a reason not given is said, not left blank");
		const auto names = std::vector<std::pair<std::string, std::string>>{ { "thread:T1", "src/parser.cpp:3" } };
		const auto text  = core::feedback_product_markdown(product, names, "Fixture agent");
		expect(text.starts_with("**What BetterPullReview found after the run**\n\nThe run changed no file and made no commit.\n"), "the session's turn leads with what was found");
		expect(text.find("- src/parser.cpp:3: not fixed. The file is read-only here.") != std::string::npos && text.find("- thread:T2: Fixture agent said nothing of this item.") != std::string::npos,
			   "then each item by its name, or its id where it has none");
		expect(!text.ends_with("\n"), "and no blank line after it");
		// A run that never reported: the headline still stands, with why it fell short.
		const auto failed = core::feedback_run_product_of({ .Failure = "The agent did not answer (timed_out)." });
		expect(failed.nothing() && failed.Items.empty() && core::feedback_product_markdown(failed, { }, { }).find("The agent did not answer (timed_out).") != std::string::npos,
			   "a run that fell short says so beside having changed nothing");
	}

	void test_changes()
	{
		const auto kept    = record();
		const auto changes = std::vector{ change("src/parser.cpp"), change("fixture-notes.txt", core::run_change_state::reverted), change("docs/a `tick`.md", core::run_change_state::kept) };
		const auto product = core::feedback_run_product_of({ .Changes = changes, .Account = "Done.", .Record = &kept });
		expect(product.Standing == feedback_product_standing::uncommitted && !product.nothing(), "files changed and nothing committed: they wait uncommitted");
		expect(product.Files == std::vector<std::string>{ "src/parser.cpp", "docs/a `tick`.md" } && product.Reverted == std::vector<std::string>{ "fixture-notes.txt" }, "a reverted file is not among what is left");
		expect(core::feedback_product_headline(product) == "The run changed 2 files. Nothing is committed: the changes wait in your worktree. One file it changed was reverted.", "the headline counts both");
		expect(product.Items.size() == 3U && product.Items[0].Item == "thread:T1" && product.Items[2].Outcome == feedback_fix_outcome::not_reported, "only the latest run's items are this run's");
		expect(core::feedback_product_item_words(product.Items[0], "Fixture agent") == "changed. Counts the tokens.", "a changed item says what was done");
		const auto text = core::feedback_product_markdown(product, { }, "Fixture agent");
		expect(text.find("- `src/parser.cpp`\n") != std::string::npos && text.find("- `` docs/a `tick`.md ``\n") != std::string::npos, "each file is listed as code, whatever its name holds");

		const auto one = core::feedback_run_product_of({ .Changes = std::vector{ change("a.txt") } });
		expect(core::feedback_product_headline(one) == "The run changed 1 file. Nothing is committed: the changes wait in your worktree.", "one file is counted as one");
		const auto undone = core::feedback_run_product_of({ .Changes = std::vector{ change("a.txt", core::run_change_state::reverted) } });
		expect(undone.nothing() && core::feedback_product_headline(undone) == "No change of the run is left: every file it changed was reverted. It made no commit.", "every file reverted leaves nothing, said as that");
	}

	void test_refs()
	{
		// The run committed, though it is told not to: said, not hidden behind "0 files".
		const auto refs      = std::vector<std::string>{ "Branch feature/tokens moved from aaaaaaa to bbbbbbb." };
		const auto committed = core::feedback_run_product_of({ .Refs = refs });
		expect(committed.Standing == feedback_product_standing::refs_moved && !committed.nothing(), "a branch that moved is not nothing");
		expect(core::feedback_product_headline(committed) == "The run left no uncommitted change, and a branch or tag moved while it ran.", "and the headline says a branch moved");
		expect(core::feedback_product_markdown(committed, { }, { }).find("- Branch feature/tokens moved from aaaaaaa to bbbbbbb.") != std::string::npos, "with what moved");
		const auto both = core::feedback_run_product_of({ .Changes = std::vector{ change("a.txt") }, .Refs = refs });
		expect(both.Standing == feedback_product_standing::refs_moved && core::feedback_product_headline(both) == "The run changed 1 file, and a branch or tag moved while it ran.", "files and a moved branch are both said");
	}

	void test_recovery()
	{
		const auto at = [](const feedback_head_state aState) { return feedback_head{ .State = aState }; };
		for (const auto fine : { feedback_head_state::unobserved, feedback_head_state::same, feedback_head_state::ahead }) {
			const auto none = core::decide_feedback_recovery(at(fine), true, false);
			expect(none == core::feedback_recovery{ } && core::feedback_recovery_words(none).empty(), "a branch at or ahead of its pull request, or not read yet, needs nothing");
		}
		for (const auto lacking : { feedback_head_state::behind, feedback_head_state::head_missing }) {
			const auto offered = core::decide_feedback_recovery(at(lacking), true, false);
			expect(offered.Step == feedback_recovery_step::fetch_and_update && offered.Offered && offered.BlocksRun, "a branch that only lacks the pull request's commits is offered Fetch and Update, before any run");
			expect(core::feedback_recovery_words(offered).find("Fetch and Update first") != std::string::npos, "and the run's controls say so");
			const auto busy = core::decide_feedback_recovery(at(lacking), true, true);
			expect(busy.Step == feedback_recovery_step::fetch_and_update && !busy.Offered && busy.BlocksRun, "not offered while something runs, and still no run starts");
			const auto noGit = core::decide_feedback_recovery(at(lacking), false, false);
			expect(!noGit.Offered && noGit.BlocksRun, "nor where the author's own Git cannot run");
		}
		const auto apart = core::decide_feedback_recovery(at(feedback_head_state::diverged), true, false);
		expect(apart.Step == feedback_recovery_step::merge_by_hand && !apart.Offered && apart.BlocksRun, "diverged history has no fast-forward: nothing is offered and nothing is forced");
		expect(core::feedback_recovery_words(apart).find("Merge the pull request's branch into yours") != std::string::npos && core::feedback_recovery_words(apart).find("Check Again") != std::string::npos,
			   "it is refused by name, with what to do next");
		const auto standing = core::feedback_behind_words("#7");
		expect(standing.starts_with("#7 has commits this branch does not") && standing.find("Push refused") == std::string::npos && standing.find("Fetch and Update") != std::string::npos
				   && standing.find("Nothing was sent; nothing is forced.") != std::string::npos,
			   "a branch behind its pull request is said as its standing and its recovery, not as a push that was refused");
		expect(core::feedback_behind_words({ }).starts_with("GitHub's branch has commits"), "with no name, GitHub's branch");
	}

	void test_kept()
	{
		// What the draft keeps of the last run stands in for the run's card.
		auto record = core::feedback_fix_record{ .Run = 2U, .AgentName = "Fixture agent" };
		record.Items.push_back({ .Item = "older", .Outcome = core::feedback_fix_outcome::changed, .Run = 1U, .Summary = "An earlier run." });
		record.Items.push_back({ .Item = "one", .Outcome = core::feedback_fix_outcome::could_not, .Run = 2U, .Summary = "The parser is generated." });
		record.Items.push_back({ .Item = "two", .Outcome = core::feedback_fix_outcome::not_reported, .Run = 2U });
		const auto nothing = core::feedback_kept_product_of(record);
		expect(nothing.nothing() && nothing.Items.size() == 2U && nothing.Items.front().Item == "one", "the latest run's items alone, and no file");
		expect(core::feedback_kept_headline(nothing) == "The last fix run changed no file and made no commit.", "said plainly, in the past");
		record.Observed.Paths = { "src/a.cpp", "src/b.cpp" };
		const auto changed    = core::feedback_kept_product_of(record);
		expect(!changed.nothing() && core::feedback_kept_headline(changed) == "The last fix run changed 2 files.", "the files found after it are counted, with no claim about now");
	}

	void test_nothing_to_send()
	{
		// Nothing committed, nothing to commit, nothing unpushed: no push is planned.
		expect(!core::response_pushes(core::response_plan{ }), "a response with no commit and no unpushed commit plans no push");
		auto ahead     = core::response_plan{ };
		ahead.Unpushed = 1U;
		expect(core::response_pushes(ahead), "one with an unpushed commit does");
	}
} // namespace

int main()
{
	test_names();
	test_no_change();
	test_changes();
	test_refs();
	test_recovery();
	test_kept();
	test_nothing_to_send();
	std::cout << "feedback-fix-product-tests:pass\n";
	return EXIT_SUCCESS;
}
