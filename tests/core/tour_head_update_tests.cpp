// [[BPR-2676]]. A tour after its pull request moved: one decision says where
// every stop stands against the current head, which stops one press moves,
// which need the author and what the author may choose, and what keeps the
// tour from being published, stop by stop and in words.
#include "../support/review_tour_fixture.hpp"
#include "bpr/core/review_tour_destination.hpp"
#include "bpr/core/review_tour_update.hpp"
#include "bpr/core/tour_head_update.hpp"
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

	/// What the comparison with the pushed head says of one stop, as
	/// `map_tour_revision` records it: where its lines are now, and whether
	/// the bytes are the same.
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

	/// Four accepted stops on the fixture's head, then a push: the first's
	/// code only moved, the second's moved and changed, the third's is gone,
	/// and the fourth is not compared yet.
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
				stop.Remote   = tour_remote_binding{ .Kind = tour_remote_kind::line_comment, .DatabaseId = 700U + stop.Id.value(), .Entity = "PRRC_" + std::to_string(stop.Id.value()), .Actor = "octo", .WebUrl = "https://example.invalid/o/r/pull/5#discussion_r" + std::to_string(700U + stop.Id.value()), .Review = "PRR_1", .Own = true };
				stop.Baseline = tour_field_baseline{ .Raw = stop.Body };
			}
		}
		expect(validate(tour) == tour_refusal::none, "the fixture tour is valid");
		tour = applied(tour, { .Draft = tour.Id, .Owner = tour.Owner, .ExpectedRevision = tour.Revision, .Kind = tour_command_kind::observe_head, .Head = head2() });
		compared(tour, 0U, tour_mapping::unchanged_material, 4U, 6U);
		compared(tour, 1U, tour_mapping::changed_material, 7U, 9U);
		compared(tour, 2U, tour_mapping::missing, 0U, 0U);
		return tour;
	}

	[[nodiscard]] auto standing_of(const tour_head_update& aPlan, const std::uint64_t aStop) -> tour_stop_standing
	{
		const auto found = std::ranges::find(aPlan.Stops, tour_stop_id{ aStop }, &tour_stop_update::Stop);
		return found == aPlan.Stops.end() ? tour_stop_standing::current : found->Standing;
	}

	void test_draft_after_a_push()
	{
		const auto tour = pushed(false);
		const auto plan = plan_tour_head_update(tour);
		expect(plan.Moved && plan.Current == head2() && plan.Earlier == tour.Head, "the tour stands at an earlier head");
		expect(plan.Following == 1U && plan.Shifted == 1U && plan.Deciding == 2U && plan.Uncompared == 1U && plan.Carried == 0U, "one stop follows, two need the author, one is not compared");
		expect(standing_of(plan, 1U) == tour_stop_standing::follows && standing_of(plan, 2U) == tour_stop_standing::changed && standing_of(plan, 3U) == tour_stop_standing::gone && standing_of(plan, 4U) == tour_stop_standing::uncompared, "each stop's standing");
		const auto& changed = plan.Stops[1];
		expect(changed.Choices == std::vector{ tour_stop_choice::keep_here, tour_stop_choice::pick_lines, tour_stop_choice::drop }, "a changed stop: keep, pick or drop");
		expect(plan.Stops[2].Choices == std::vector{ tour_stop_choice::pick_lines, tour_stop_choice::drop }, "a stop whose lines are gone: pick or drop");
		expect(tour_stop_move_words(changed) == "src/item.cpp:4-6 \xE2\x86\x92 src/item.cpp:8-10", "old place to new place: " + tour_stop_move_words(changed));
		expect(tour_stop_move_words(plan.Stops[2]) == "src/item.cpp:4-6 \xE2\x86\x92 no longer in the file", "a gone stop's move");
		auto inPlace = changed;
		inPlace.To   = inPlace.From;
		expect(tour_stop_move_words(inPlace) == "src/item.cpp:4-6, the same lines at the new head" && tour_stop_keep_words(inPlace) == "Keep on these lines" && tour_stop_keep_words(changed) == "Keep at its new place", "code edited where it stood keeps its lines");
		expect(tour_stop_standing_words(changed) == "Its code changed in the push" && tour_stop_standing_words(plan.Stops[0]) == "Same code, moved", "standing words");
		expect(tour_head_update_title(tour, plan) == "The pull request moved since this tour was written", "the draft's title");
		expect(tour_head_update_detail(plan).find("Comparing 1 stop with the new head") != std::string::npos, "comparing is said while a stop is not compared: " + tour_head_update_detail(plan));

		// Update tour to the new head: the following stop stands there, accepted.
		auto done = tour;
		compared(done, 3U, tour_mapping::unchanged_material, 3U, 5U);
		expect(tour_head_update_detail(plan_tour_head_update(done)) == "Its stops were placed at 1111111; the pull request is at 2222222 now. 2 stops have the same code there, 1 on other lines and move with one press. 2 stops need your decision.", "the detail: " + tour_head_update_detail(plan_tour_head_update(done)));
		const auto follow = prepare_tour_follow_head(done);
		expect(follow.has_value() && follow->Kind == tour_command_kind::restore, "following is one revision-bound edit");
		done             = applied(done, *follow);
		const auto after = plan_tour_head_update(done);
		expect(after.Following == 0U && after.Deciding == 2U && standing_of(after, 1U) == tour_stop_standing::current && standing_of(after, 4U) == tour_stop_standing::current, "the stops that followed are current");
		expect(publication_source(done.Stops[0])->Commit == head2() && publication_source(done.Stops[0])->FirstLine == 4U && publication_source(done.Stops[0])->LastLine == 6U, "the stop stands on its lines at the new head");
		expect(tour_stop_accepted(done, done.Stops[0]) && tour_stop_accepted(done, done.Stops[3]), "what was accepted is carried: the bytes are the same");
		expect(!prepare_tour_follow_head(done), "nothing follows twice");

		// Keep at its new place: the changed stop stands there, accepted.
		const auto files = std::vector<std::string>{ "src/item.cpp" };
		expect(!prepare_tour_keep_here(done, tour_stop_id{ 3 }, files), "a stop whose lines are gone has no new place");
		const auto keep = prepare_tour_keep_here(done, tour_stop_id{ 2 }, files);
		expect(keep.has_value(), "a changed stop can be kept at its new place");
		done = applied(done, *keep);
		expect(tour_stop_accepted(done, done.Stops[1]) && publication_source(done.Stops[1])->FirstLine == 7U && publication_source(done.Stops[1])->Commit == head2(), "kept there and accepted");
		expect(standing_of(plan_tour_head_update(done), 2U) == tour_stop_standing::current, "a kept stop is current");

		// What blocks: named, with what to do.
		const auto blockers = decide_tour_publish_blockers(done);
		expect(blockers.Stops.size() == 1U && blockers.First == tour_stop_id{ 3 } && blockers.Summary == "Stop 3 needs a decision first.", "the blocker names the stop: " + blockers.Summary);
		expect(blockers.Stops[0].Words == "its lines are no longer in the file. Pick new lines or drop it.", "what to do about it");
		done = applied(done, { .Draft = done.Id, .Owner = done.Owner, .ExpectedRevision = done.Revision, .Kind = tour_command_kind::remove, .Stop = tour_stop_id{ 3 }, .Selection = { tour_stop_id{ 3 } } });
		expect(decide_tour_publish_blockers(done).Summary.empty() && !plan_tour_head_update(done).Moved, "dropped: nothing blocks and no stop stands at an earlier head");
	}

	void test_published_after_a_push()
	{
		auto tour = pushed(true);
		compared(tour, 3U, tour_mapping::unchanged_material, 3U, 5U);
		const auto plan = plan_tour_head_update(tour);
		// GitHub keeps a comment on unchanged code itself: nothing to press.
		expect(plan.Moved && plan.Carried == 2U && plan.Following == 0U && plan.Deciding == 2U && plan.Stops.size() == 2U, "published stops with the same code need nothing");
		expect(!prepare_tour_follow_head(tour), "no press moves a published stop");
		expect(tour_head_update_title(tour, plan) == "The pull request moved since this tour was published", "the published title");
		expect(tour_head_update_detail(plan) == "Its stops were placed at 1111111; the pull request is at 2222222 now. 2 published stops have the same code there and need nothing. 2 stops need your decision.", "the published detail: " + tour_head_update_detail(plan));
		const auto blockers = decide_tour_publish_blockers(tour);
		expect(blockers.Summary == "Stops 2 and 3 need a decision first." && blockers.First == tour_stop_id{ 2 }, "both are named: " + blockers.Summary);
		expect(blockers.Stops[0].Words == "its code changed in the push. Keep it at its new place, pick new lines or drop it.", "a changed stop's blocker");

		// Kept at its new place, a published stop is published again there.
		const auto files     = std::vector<std::string>{ "src/item.cpp" };
		const auto published = published_tour_destination(tour.Stops[1]);
		tour                 = applied(tour, *prepare_tour_keep_here(tour, tour_stop_id{ 2 }, files));
		expect(needs_tour_destination(tour.Stops[1]) && published_tour_destination(tour.Stops[1]) == published, "the earlier comment keeps its place; the stop needs a new one");
		expect(tour_stop_accepted(tour, tour.Stops[1]), "and is accepted there");
		expect(!needs_tour_destination(tour.Stops[0]), "a stop with the same code keeps its comment");
		// Dropped, a published stop is retired; its comment stays.
		tour = applied(tour, { .Draft = tour.Id, .Owner = tour.Owner, .ExpectedRevision = tour.Revision, .Kind = tour_command_kind::remove, .Stop = tour_stop_id{ 3 }, .Selection = { tour_stop_id{ 3 } } });
		expect(tour.Retired.size() == 1U && decide_tour_publish_blockers(tour).Summary.empty(), "nothing blocks the update");
		expect(tour_head_update_detail(plan_tour_head_update(tour)).ends_with("Nothing is left to decide."), "nothing left: " + tour_head_update_detail(plan_tour_head_update(tour)));
	}

	void test_whole_tour_reasons_and_words()
	{
		auto tour        = pushed(true);
		tour.RemoteStale = true;
		expect(decide_tour_publish_blockers(tour).Summary == "The tour on GitHub changed since it was read. Load it again before publishing." && decide_tour_publish_blockers(tour).Stops.empty(), "a stale tour says so");
		tour.RemoteStale = false;
		tour.Remote->Own = false;
		expect(decide_tour_publish_blockers(tour).Tour == "Another account published this tour. Only its author can update it.", "another author's tour");
		auto draft = bpr::tests::review_tour_fixture();
		expect(decide_tour_publish_blockers(draft).Summary.empty() && !plan_tour_head_update(draft).Moved && tour_head_update_title(draft, plan_tour_head_update(draft)).empty(), "an accepted tour at its head: nothing");
		draft.Stops.front().Acceptance.reset();
		expect(decide_tour_publish_blockers(draft).Summary == "Stop 1 is not accepted yet.", "not accepted: " + decide_tour_publish_blockers(draft).Summary);
		draft.Stops.front().Body.clear();
		expect(decide_tour_publish_blockers(draft).Summary == "Stop 1 needs a title, an explanation and lines first.", "incomplete");
		const auto numbers = std::vector<std::size_t>{ 2U, 3U, 5U };
		expect(tour_stops_words(numbers) == "Stops 2, 3 and 5" && tour_stops_words(std::span{ numbers }.first(1U)) == "Stop 2", "stop lists");
		expect(tour_follow_head_words() == "Update tour to the new head" && tour_stop_choice_words(tour_stop_choice::keep_here) == "Keep at its new place" && tour_stop_choice_words(tour_stop_choice::pick_lines) == "Pick new lines" && tour_stop_choice_words(tour_stop_choice::drop) == "Drop stop", "the actions' names");
		expect(stable_name(tour_stop_standing::gone) == "gone" && stable_name(tour_stop_choice::keep_here) == "keep_here", "stable names");
		expect(!tour_stop_choice_detail(tour_stop_choice::drop, true).empty() && tour_stop_choice_detail(tour_stop_choice::drop, true) != tour_stop_choice_detail(tour_stop_choice::drop, false), "a published stop's drop says its comment stays");
	}
}

auto main() -> int
{
	test_draft_after_a_push();
	test_published_after_a_push();
	test_whole_tour_reasons_and_words();
	std::cout << "tour-head-update:pass\n";
	return EXIT_SUCCESS;
}
