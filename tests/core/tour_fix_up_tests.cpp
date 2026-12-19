// [[BPR-2679]]. Fixing a moved tour by the agent or by hand: which stops the
// agent is asked about and in what words, the proposal its answer makes, the
// one edit an Accept is, the question a remove asks, and the words of the
// mode that picks a stop's new lines.
#include "../support/review_tour_fixture.hpp"
#include "bpr/core/review_tour_destination.hpp"
#include "bpr/core/review_tour_update.hpp"
#include "bpr/core/tour_fix_up.hpp"
#include "bpr/core/tour_stop_acceptance.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

namespace {
	using namespace bpr::core;

	void expect(const bool aCondition, const std::string& aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	[[nodiscard]] auto applied(const review_tour& aTour, const tour_command& aCommand) -> review_tour
	{
		const auto outcome = apply(aTour, aCommand);
		expect(outcome.Refusal == tour_refusal::none, "command " + std::to_string(static_cast<int>(aCommand.Kind)) + " applies (refusal " + std::to_string(static_cast<int>(outcome.Refusal)) + ")");
		return outcome.Accepted;
	}

	[[nodiscard]] auto head2() -> git_commit_oid { return *parse_git_commit_oid("2222222222222222222222222222222222222222"); }

	void compared(review_tour& aTour, const std::size_t aIndex, const tour_mapping aMapping, const std::uint32_t aFirst, const std::uint32_t aLast)
	{
		auto& stop   = aTour.Stops[aIndex];
		stop.Mapping = aMapping;
		if (aMapping == tour_mapping::unchanged_material || aMapping == tour_mapping::changed_material) {
			auto place       = *stop.Original;
			place.Commit     = head2();
			place.First.Line = aFirst;
			place.Last.Line  = aLast;
			stop.Mapped      = place;
		} else {
			stop.Mapped.reset();
		}
		for (auto& material : stop.Acceptance->Material) {
			material.CheckedAt = head2();
			material.Verdict   = aMapping == tour_mapping::unchanged_material ? tour_material_verdict::unchanged : aMapping == tour_mapping::changed_material ? tour_material_verdict::changed
																																							  : tour_material_verdict::missing;
		}
	}

	/// Four accepted stops, then a push: the first's code only moved, the
	/// second's moved and changed, the third's is gone, the fourth's is the
	/// same where it was.
	[[nodiscard]] auto pushed(const bool aPublished) -> review_tour
	{
		auto tour = bpr::tests::review_tour_fixture();
		auto base = tour.Stops.front();
		tour.Stops.clear();
		for (std::uint64_t id = 1U; id <= 4U; ++id) {
			auto stop  = base;
			stop.Id    = tour_stop_id{ id };
			stop.Title = "Stop " + std::to_string(id);
			stop.Body  = "Read these lines.";
			stop.Acceptance.reset();
			tour.Stops.push_back(std::move(stop));
		}
		tour.LastStopId = 4U;
		tour            = bpr::tests::accept_tour_fixture(std::move(tour));
		if (aPublished) {
			tour.Remote        = tour_remote_binding{ .Kind = tour_remote_kind::review, .DatabaseId = 501U, .Entity = "PRR_1", .Actor = "octo", .WebUrl = "https://example.invalid/o/r/pull/5#pullrequestreview-501", .Own = true };
			tour.IndexBaseline = tour_field_baseline{ .Raw = "Tour" };
			for (auto& stop : tour.Stops) {
				stop.Remote   = tour_remote_binding{ .Kind = tour_remote_kind::line_comment, .DatabaseId = 700U + stop.Id.value(), .Entity = "PRRC_" + std::to_string(stop.Id.value()), .Actor = "octo", .WebUrl = "https://example.invalid/o/r/pull/5#discussion_r" + std::to_string(700U + stop.Id.value()), .Own = true };
				stop.Baseline = tour_field_baseline{ .Raw = stop.Body };
			}
		}
		expect(validate(tour) == tour_refusal::none, "the fixture tour is valid");
		tour = applied(tour, { .Draft = tour.Id, .Owner = tour.Owner, .ExpectedRevision = tour.Revision, .Kind = tour_command_kind::observe_head, .Head = head2() });
		compared(tour, 0U, tour_mapping::unchanged_material, 4U, 6U);
		compared(tour, 1U, tour_mapping::changed_material, 7U, 9U);
		compared(tour, 2U, tour_mapping::missing, 0U, 0U);
		compared(tour, 3U, tour_mapping::unchanged_material, 3U, 5U);
		return tour;
	}

	[[nodiscard]] auto files() -> std::vector<tour_anchor_file>
	{
		return { tour_anchor_file{ .Path = "src/item.cpp", .OnHead = true, .HeadLines = 40U } };
	}

	void test_what_the_agent_is_asked()
	{
		for (const auto published : { false, true }) {
			const auto tour    = pushed(published);
			const auto request = plan_tour_fix_request(tour);
			expect(request.Stops.size() == 2U && request.Stops[0].Number == 2U && request.Stops[1].Number == 3U, "the changed stop and the gone stop are asked about, and no other");
			expect(request.Stops[0].Standing == tour_stop_standing::changed && request.Stops[0].Found && request.Stops[1].Standing == tour_stop_standing::gone && !request.Stops[1].Found, "each with what the comparison found");
			expect(request.Question.starts_with("Fix the stops the push moved."), "the question says what is asked: " + request.Question);
			expect(request.Question.find("\n- Stop 2 \xE2\x80\x9CStop 2\xE2\x80\x9D: was src/item.cpp:4-6; its code changed and the comparison found it at src/item.cpp:8-10.") != std::string::npos, "the changed stop, with both places: " + request.Question);
			expect(request.Question.find("\n- Stop 3 \xE2\x80\x9CStop 3\xE2\x80\x9D: was src/item.cpp:4-6; its lines are no longer in the file.") != std::string::npos, "the gone stop: " + request.Question);
			expect(request.Question.size() < maximum_tour_question_bytes, "the question fits a turn");
			expect(tour_fix_action_words(request, "Claude") == "Fix 2 stops with Claude" && tour_fix_action_words(request, " ") == "Fix 2 stops with the agent", "the action counts its stops and names the agent");
		}
		auto one = pushed(true);
		one      = applied(one, { .Draft = one.Id, .Owner = one.Owner, .ExpectedRevision = one.Revision, .Kind = tour_command_kind::remove, .Stop = tour_stop_id{ 2U }, .Selection = { tour_stop_id{ 2U } } });
		expect(tour_fix_action_words(plan_tour_fix_request(one), "Fixture agent") == "Fix stop 2 with Fixture agent", "one stop is named by its number: " + tour_fix_action_words(plan_tour_fix_request(one), "Fixture agent"));
		const auto settled = bpr::tests::review_tour_fixture();
		expect(plan_tour_fix_request(settled).Stops.empty() && plan_tour_fix_request(settled).Question.empty() && tour_fix_action_words(plan_tour_fix_request(settled), "Claude").empty(), "a tour that is not moved asks nothing");
		auto read_only     = pushed(true);
		read_only.ReadOnly = true;
		expect(plan_tour_fix_request(read_only).Stops.empty(), "a read-only tour asks nothing");
		auto another                 = pushed(true);
		another.Stops[1].Remote->Own = false;
		expect(plan_tour_fix_request(another).Stops.size() == 1U && plan_tour_fix_request(another).Stops[0].Number == 3U, "another account's stop is not the author's to move");
		expect(!tour_fix_action_detail().empty(), "the action says what it does");
	}

	void test_the_proposal_and_its_acceptance()
	{
		for (const auto published : { false, true }) {
			const auto tour  = pushed(published);
			const auto moves = std::vector<proposed_stop_move>{
				{ .Stop = 2U, .Path = "src/item.cpp", .FirstLine = 8U, .LastLine = 10U, .Explanation = "  Read the new lines.\n" },
				{ .Stop = 3U, .Path = "src/item.cpp", .FirstLine = 12U, .LastLine = 12U, .Explanation = "" },
				// Named twice, a stop that asks for nothing, and a stop not in the tour.
				{ .Stop = 2U, .Path = "src/item.cpp", .FirstLine = 1U, .LastLine = 1U, .Explanation = "Second answer." },
				{ .Stop = 1U, .Path = "src/item.cpp", .FirstLine = 1U, .LastLine = 1U, .Explanation = "Not asked." },
				{ .Stop = 9U, .Path = "src/item.cpp", .FirstLine = 1U, .LastLine = 1U, .Explanation = "No such stop." },
			};
			auto proposal = propose_tour_fix(tour, tour, moves, files());
			expect(proposal.Head == head2() && proposal.Stops.size() == 2U && proposal.Unplaced.empty(), "two stops are proposed, each once");
			const auto& second = proposal.Stops[0];
			expect(second.Number == 2U && second.To.Commit == head2() && second.To.Path == "src/item.cpp" && second.To.FirstLine == 7U && second.To.LastLine == 9U && second.To.Side == diff_side::right, "the place is at the current head, zero-based");
			expect(second.Before == "Read these lines." && second.After == "Read the new lines.", "the new words, trimmed: " + second.After);
			expect(proposal.Stops[1].After == proposal.Stops[1].Before, "a blank explanation keeps the stop's words");
			expect(tour_fix_move_words(second) == "src/item.cpp:4-6 \xE2\x86\x92 src/item.cpp:8-10", "old place to new place: " + tour_fix_move_words(second));
			expect(tour_fix_text_words(second) == "The agent rewrote its explanation." && tour_fix_text_words(proposal.Stops[1]) == "Its explanation is kept as it is.", "what became of the words");
			expect(tour_fix_summary(proposal) == "The agent proposes new places for stops 2 and 3. Nothing changes until you accept.", "the summary: " + tour_fix_summary(proposal));
			expect(waiting(proposal) && acceptable_fixes(tour, proposal) == std::vector{ tour_stop_id{ 2U }, tour_stop_id{ 3U } }, "both wait");
			expect(tour_fix_accept_all_words(2U) == "Accept all 2", "accept all counts");

			// One stop accepted: it stands on the agent's lines with the
			// agent's words, accepted, and one Undo takes it back.
			const auto one     = std::vector{ tour_stop_id{ 2U } };
			const auto command = prepare_tour_fix_accept(tour, proposal, one, { });
			expect(command && command->Kind == tour_command_kind::restore && command->Stop == tour_stop_id{ 2U }, "accepting one stop is one restore");
			const auto  after = applied(tour, *command);
			const auto& moved = after.Stops[1];
			expect(moved.Body == "Read the new lines." && publication_source(moved) == std::optional{ second.To }, "the stop stands where the agent put it, with its words");
			// The place is lines of a comparison the tour already holds for
			// this file at the new head, taken as the author's choice of
			// lines: where the stop was published stays known.
			expect(second.Range && valid(*second.Range) && destination_of(*second.Range) == second.To && second.Range->First.Comparison == tour.Stops[0].Mapped->First.Comparison, "the place is grounded in a comparison the tour holds");
			expect(moved.Mapping == tour_mapping::author_selected && moved.Mapped == second.Range && moved.Original == tour.Stops[1].Original && moved.Destination == tour.Stops[1].Destination, "as Use these lines leaves a stop");
			expect(needs_tour_destination(moved), "the stop is published on its new lines by the next publication");
			expect(tour_stop_accepted(after, moved), "the author's Accept on the row accepts the stop (RFC-BPR-0106)");
			expect(moved.Remote.has_value() == published, "a published stop keeps its comment's binding");
			expect(after.Stops[2] == tour.Stops[2] && after.Stops[0] == tour.Stops[0], "no other stop changes");
			expect(plan_tour_fix_request(after).Stops.size() == 1U && plan_tour_fix_request(after).Stops[0].Number == 3U, "only the other stop still asks");
			expect(decide_tour_fix(proposal, tour_stop_id{ 2U }, tour_fix_decision::accepted) && !decide_tour_fix(proposal, tour_stop_id{ 2U }, tour_fix_decision::discarded), "a decision is recorded once");
			expect(acceptable_fixes(after, proposal) == std::vector{ tour_stop_id{ 3U } } && !acceptable(after, proposal, proposal.Stops[0]) && acceptable(after, proposal, proposal.Stops[1]), "the accepted fix is done; the other waits");
			expect(tour_fix_summary(proposal) == "The agent proposes a new place for stop 3. Nothing changes until you accept.", "the summary follows: " + tour_fix_summary(proposal));

			// Accept all: every waiting fix, one edit.
			auto       fresh = propose_tour_fix(tour, tour, moves, files());
			const auto all   = acceptable_fixes(tour, fresh);
			const auto both  = prepare_tour_fix_accept(tour, fresh, all, { });
			expect(both.has_value(), "accept all is one command");
			const auto done = applied(tour, *both);
			expect(done.Revision == tour.Revision + 1U, "one revision for both stops");
			expect(tour_stop_accepted(done, done.Stops[1]) && tour_stop_accepted(done, done.Stops[2]), "both stops are accepted where the agent put them");
			expect(plan_tour_fix_request(done).Stops.empty() && decide_tour_publish_blockers(done).Summary.find("Stops 2 and 3") == std::string::npos, "nothing of them blocks the tour: " + decide_tour_publish_blockers(done).Summary);
			if (!published) {
				const auto left = decide_tour_publish_blockers(done).Stops;
				expect(left.size() == 2U && std::ranges::all_of(left, [](const tour_publish_blocker& aBlocker) { return aBlocker.Standing == tour_stop_standing::follows; }), "only the stops that follow are left, for Update tour to the new head");
			} else {
				expect(decide_tour_publish_blockers(done).Summary.empty(), "a published tour can be updated: " + decide_tour_publish_blockers(done).Summary);
			}
			expect(!prepare_tour_fix_accept(done, fresh, all, { }), "a fix is not applied twice");

			// Discarded, a fix is no longer offered.
			expect(decide_tour_fix(fresh, tour_stop_id{ 2U }, tour_fix_decision::discarded) && decide_tour_fix(fresh, tour_stop_id{ 3U }, tour_fix_decision::discarded) && !waiting(fresh), "discarding both leaves nothing waiting");
			expect(!prepare_tour_fix_accept(tour, fresh, all, { }), "a discarded fix is not applied");
		}
	}

	/// A place in a file no comparison holds at the new head.
	void test_a_place_with_no_comparison()
	{
		const auto moves = std::vector<proposed_stop_move>{ { .Stop = 3U, .Path = "src/other.cpp", .FirstLine = 2U, .LastLine = 3U, .Explanation = "Moved to the other file." } };
		auto       both  = files();
		both.push_back({ .Path = "src/other.cpp", .OnHead = true, .HeadLines = 40U });
		// The tour's own grounds: one a file its stops stand in at the head.
		const auto published = pushed(true);
		const auto grounds   = tour_fix_grounds(published);
		expect(grounds.size() == 1U && grounds[0].Path == "src/item.cpp" && grounds[0].Commit == head2() && grounds[0].Comparison == published.Stops[0].Mapped->First.Comparison, "the tour holds a comparison for the file its stops stand in");
		// Published: not proposed, and said so, until the application has compared that file.
		auto proposal = propose_tour_fix(published, published, moves, both);
		expect(proposal.Stops.empty() && proposal.Unplaced.size() == 2U && proposal.Unplaced[1].Number == 3U && proposal.Unplaced[1].Reason == tour_fix_refusal::not_compared, "a published stop is not placed where nothing was compared");
		expect(tour_unplaced_words(proposal.Unplaced[1]) == "The agent placed it in a file that has not been compared with the new head yet. Pick its new lines there, or drop it." && stable_name(tour_fix_refusal::not_compared) == "not_compared", "and says what to do: " + tour_unplaced_words(proposal.Unplaced[1]));
		const auto compared = std::vector{ tour_fix_ground{ .Commit = head2(), .Path = "src/other.cpp", .Comparison = published.Stops[0].Original->First.Comparison },
										   // Another head's comparison grounds nothing.
										   tour_fix_ground{ .Commit = published.Head, .Path = "src/third.cpp", .Comparison = published.Stops[0].Original->First.Comparison } };
		proposal            = propose_tour_fix(published, published, moves, both, compared);
		expect(proposal.Stops.size() == 1U && proposal.Stops[0].Range && proposal.Stops[0].Range->Path == "src/other.cpp" && proposal.Stops[0].Range->First.Line == 1U && proposal.Stops[0].Range->Last.Line == 2U, "a comparison the application made places it");
		const auto command = prepare_tour_fix_accept(published, proposal, std::vector{ tour_stop_id{ 3U } }, { });
		expect(command.has_value(), "and it can be accepted");
		const auto after = applied(published, *command);
		expect(needs_tour_destination(after.Stops[2]) && after.Stops[2].Remote && publication_source(after.Stops[2])->Path == "src/other.cpp" && tour_stop_accepted(after, after.Stops[2]), "published again in the other file, accepted");
		// Not published: the place is its destination, comparison or none.
		const auto draft = pushed(false);
		proposal         = propose_tour_fix(draft, draft, moves, both);
		expect(proposal.Stops.size() == 1U && !proposal.Stops[0].Range, "an unpublished stop is proposed without a comparison");
		const auto placed = applied(draft, *prepare_tour_fix_accept(draft, proposal, std::vector{ tour_stop_id{ 3U } }, { }));
		expect(placed.Stops[2].Destination == std::optional{ proposal.Stops[0].To } && !placed.Stops[2].Original && !placed.Stops[2].Mapped && tour_stop_accepted(placed, placed.Stops[2]), "and stands there as its destination, accepted");
	}

	void test_what_is_not_proposed()
	{
		const auto tour  = pushed(true);
		const auto moves = std::vector<proposed_stop_move>{
			{ .Stop = 2U, .Path = "src/other.cpp", .FirstLine = 1U, .LastLine = 2U, .Explanation = "Elsewhere." },
		};
		const auto proposal = propose_tour_fix(tour, tour, moves, files());
		expect(proposal.Stops.empty() && proposal.Unplaced.size() == 2U, "a place outside the pull request is not proposed, and an unanswered stop is said");
		expect(proposal.Unplaced[0].Number == 2U && proposal.Unplaced[0].Reason == tour_fix_refusal::not_in_pull_request && proposal.Unplaced[1].Number == 3U && proposal.Unplaced[1].Reason == tour_fix_refusal::no_answer, "each with why");
		expect(tour_unplaced_words(proposal.Unplaced[0]) == "The agent named lines that are not in this pull request's files. Pick new lines or drop it." && tour_unplaced_words(proposal.Unplaced[1]) == "The agent found no place for it. Pick new lines or drop it.", "and what to do instead");
		expect(tour_fix_summary(proposal) == "It could not place stops 2 and 3: pick new lines or drop them.", "the summary: " + tour_fix_summary(proposal));
		expect(!waiting(proposal) && stable_name(tour_fix_refusal::not_in_pull_request) == "not_in_pull_request", "nothing waits");
		// Lines past the file's end.
		const auto beyond = std::vector<proposed_stop_move>{ { .Stop = 3U, .Path = "src/item.cpp", .FirstLine = 39U, .LastLine = 44U } };
		expect(propose_tour_fix(tour, tour, beyond, files()).Stops.empty(), "lines past the end of the file are not proposed");
		// What the decoder reads as written is judged here: no stop, lines
		// that end before they begin, a line before the first.
		const auto odd = std::vector<proposed_stop_move>{
			{ .Stop = 0U, .Path = "src/item.cpp", .FirstLine = 8U, .LastLine = 10U },
			{ .Stop = 2U, .Path = "src/item.cpp", .FirstLine = 10U, .LastLine = 8U },
			{ .Stop = 3U, .Path = "src/item.cpp", .FirstLine = 0U, .LastLine = 1U },
		};
		const auto judged = propose_tour_fix(tour, tour, odd, files());
		expect(judged.Stops.empty() && judged.Unplaced.size() == 2U && judged.Unplaced[0].Reason == tour_fix_refusal::not_in_pull_request && judged.Unplaced[1].Reason == tour_fix_refusal::not_in_pull_request,
			   "a move of no stop is dropped, and inverted lines or a line before the first place nothing");
		// The numbers are the submitted tour's: a stop removed while the
		// agent worked does not shift the answer onto another stop.
		auto       current = applied(tour, { .Draft = tour.Id, .Owner = tour.Owner, .ExpectedRevision = tour.Revision, .Kind = tour_command_kind::remove, .Stop = tour_stop_id{ 2U }, .Selection = { tour_stop_id{ 2U } } });
		const auto late    = std::vector<proposed_stop_move>{
			{ .Stop = 2U, .Path = "src/item.cpp", .FirstLine = 8U, .LastLine = 10U },
			{ .Stop = 3U, .Path = "src/item.cpp", .FirstLine = 12U, .LastLine = 12U },
		};
		const auto after = propose_tour_fix(tour, current, late, files());
		expect(after.Stops.size() == 1U && after.Stops[0].Stop == tour_stop_id{ 3U } && after.Stops[0].Number == 2U && after.Unplaced.empty(), "the removed stop's answer is let go; the other keeps its stop and takes its new number");
		// A proposal made at one head is not accepted at the next.
		auto proposal2     = propose_tour_fix(tour, tour, late, files());
		auto later         = tour;
		later.ObservedHead = *parse_git_commit_oid("3333333333333333333333333333333333333333");
		const auto all     = std::vector{ tour_stop_id{ 2U }, tour_stop_id{ 3U } };
		expect(acceptable_fixes(later, proposal2).empty() && !prepare_tour_fix_accept(later, proposal2, all, { }), "a proposal for an earlier head is not applied");
	}

	void test_the_remove_question()
	{
		const auto tour = pushed(true);
		expect(decide_tour_remove(false) == tour_remove_gesture::ask && decide_tour_remove(true) == tour_remove_gesture::at_once, "a click asks; a Shift-click removes at once");
		const auto question = plan_tour_remove_question(tour, tour_stop_id{ 3U }, "\xE2\x8C\x98Z");
		expect(question && question->Question == "Remove stop 3 \xE2\x80\x9CStop 3\xE2\x80\x9D?" && question->Remove == "Remove stop 3" && question->Keep == "Keep stop", "the question names the stop");
		expect(question->Detail == "Its comment and discussion stay on GitHub. \xE2\x8C\x98Z brings the stop back.", "a published stop: " + question->Detail);
		const auto draft = pushed(false);
		expect(plan_tour_remove_question(draft, tour_stop_id{ 1U }, "Ctrl+Z")->Detail == "Ctrl+Z brings it back.", "a stop not yet published");
		auto untitled = draft;
		untitled.Stops[0].Title.clear();
		expect(plan_tour_remove_question(untitled, tour_stop_id{ 1U }, "")->Question == "Remove stop 1?" && plan_tour_remove_question(untitled, tour_stop_id{ 1U }, "")->Detail == "Undo brings it back.", "an untitled stop, and no key name");
		expect(!plan_tour_remove_question(draft, tour_stop_id{ 9U }, "Ctrl+Z"), "no question for a stop not in the tour");
		auto read_only     = draft;
		read_only.ReadOnly = true;
		expect(!plan_tour_remove_question(read_only, tour_stop_id{ 1U }, "Ctrl+Z"), "nor for a tour that cannot be edited");
		expect(tour_remove_hint(false) == "Remove stop\xE2\x80\xA6 (Shift-click removes without asking)" && tour_remove_hint(true) == "Remove stop now, without asking", "the trash says what each click does");
	}

	void test_picking_new_lines()
	{
		const auto tour = pushed(true);
		const auto none = plan_tour_line_pick(tour, tour_stop_id{ 3U }, std::nullopt);
		expect(none && none->Number == 3U && none->Heading == "Picking new lines for stop 3 \xE2\x80\x9CStop 3\xE2\x80\x9D", "the mode says which stop: " + (none ? none->Heading : std::string{ }));
		expect(none->Instruction == "Click a line in the code below, or drag across several, then choose Use these lines. The stop keeps its words.", "and what to do");
		expect(none->Was == "It was at src/item.cpp:4-6, which is no longer in the file.", "where the stop was: " + none->Was);
		expect(!none->CanUse && none->Selected == "No lines selected yet." && none->Why == "Select the stop's new lines in the code first.", "Use waits for a selection, and says so");
		expect(none->Use == "Use these lines for stop 3" && none->Cancel == "Cancel", "the two ways out");
		const auto selection = tour_code_destination{ .Commit = head2(), .Path = "src/item.cpp", .Side = diff_side::right, .FirstLine = 11U, .LastLine = 12U };
		const auto some      = plan_tour_line_pick(tour, tour_stop_id{ 3U }, selection);
		expect(some && some->CanUse && some->Why.empty() && some->Selected == "Selected: src/item.cpp:12-13", "the selection is said as it will be used: " + some->Selected);
		auto base = selection;
		base.Side = diff_side::left;
		expect(plan_tour_line_pick(tour, tour_stop_id{ 3U }, base)->Selected == "Selected: src/item.cpp:12-13, before the change", "lines of the base say so");
		expect(plan_tour_line_pick(tour, tour_stop_id{ 2U }, std::nullopt)->Was == "It was at src/item.cpp:4-6; its code changed in the push.", "a changed stop");
		expect(plan_tour_line_pick(tour, tour_stop_id{ 4U }, std::nullopt)->Was == "It is at src/item.cpp:4-6 now.", "a stop that only wants other lines");
		expect(!plan_tour_line_pick(tour, tour_stop_id{ 9U }, std::nullopt), "no mode for a stop not in the tour");
		expect(tour_stop_choice_detail(tour_stop_choice::pick_lines, true) == "Opens this stop's file and asks for its new lines there. The stop keeps its words; Cancel leaves it as it is.", "Pick new lines says what it opens");
	}
}

auto main() -> int
{
	test_what_the_agent_is_asked();
	test_the_proposal_and_its_acceptance();
	test_a_place_with_no_comparison();
	test_what_is_not_proposed();
	test_the_remove_question();
	test_picking_new_lines();
	std::cout << "tour-fix-up:pass\n";
	return EXIT_SUCCESS;
}
