// RFC-BPR-0140 ([[BPR-2559]]). Babysitting a pull request I reviewed: Babysit
// is offered on it, the setting babysits one when I review it, its only raise
// is Not watched, and an update whose every changed file is uninteresting is
// marked Seen for me unless Approve again or my review is mine to give, with
// the row's sentence and Show as new.
#include "bpr/core/babysitting.hpp"
#include "bpr/core/uninteresting_updates.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr;

	constexpr auto start        = std::int64_t{ 1'800'000'000 };
	constexpr auto reviewedHead = std::string_view{ "bbbbbbb2222222222222222222222222222222222" };
	constexpr auto updated      = std::string_view{ "ccccccc3333333333333333333333333333333333" };

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "babysitting-reviewed-tests:fail: " << aMessage << '\n';
			std::exit(1);
		}
	}

	auto ref() -> core::pull_request_ref
	{
		return { .Host = "github.com", .Account = "me", .Repository = "octo/app", .Number = 41 };
	}

	/// Someone else's pull request I approved, whose head moved since.
	auto reviewed_row(const core::my_review_verdict aVerdict = core::my_review_verdict::approved) -> core::queue_item
	{
		auto item                      = core::queue_item{ };
		item.Ref                       = ref();
		item.Membership.Role           = core::github_role::none;
		item.Bucket                    = core::attention_bucket::changed_since_my_review;
		item.Facts.MyReview.Verdict    = aVerdict;
		item.Facts.MyReview.NewCommits = true;
		item.Facts.Waiting.Head        = std::string{ updated };
		return item;
	}

	auto classification(const std::size_t aChanged, const std::size_t aInteresting, const core::update_verdict aVerdict = core::update_verdict::computed) -> core::update_classification
	{
		return { .Verdict = aVerdict, .Files = { }, .Changed = aChanged, .Interesting = aInteresting };
	}

	auto babysat_reviewed(const bool aPaused = false) -> core::babysitting_state
	{
		auto started = core::start_babysitting({ }, ref(), false, true, { }, start, true);
		expect(!started.Refusal, "a reviewed pull request may be babysat");
		started.State.Paused                    = aPaused;
		started.State.PullRequests.front().Base = "main";
		return started.State;
	}

	/// AC01. Babysit is offered on a pull request I authored or reviewed,
	/// and not on one I did neither on; the setting starts it on a review.
	void babysit_on_a_reviewed_pull_request()
	{
		auto mine                = core::queue_item{ };
		mine.Membership.Authored = true;
		mine.Membership.Role     = core::github_role::author;
		expect(core::babysit_offered(mine), "Babysit is offered on one I authored");
		expect(core::babysit_offered(reviewed_row()), "and on one I reviewed");
		auto other = reviewed_row(core::my_review_verdict::none);
		expect(!core::babysit_offered(other), "not on one I neither authored nor reviewed");

		const auto refused = core::start_babysitting({ }, ref(), false, true, { }, start);
		expect(refused.Refusal == core::babysit_refusal::not_authored, "the core refuses one I neither authored nor reviewed");
		expect(core::explanation(*refused.Refusal) == "Only pull requests you authored or reviewed can be babysat.", "and says which may be");
		const auto state = babysat_reviewed();
		expect(state.PullRequests.size() == 1U && state.PullRequests.front().Role == core::babysat_role::reviewed, "a reviewed pull request is babysat as reviewed");
		const auto authored = core::start_babysitting({ }, ref(), true, true, { }, start, true);
		expect(authored.State.PullRequests.front().Role == core::babysat_role::authored, "one I authored is babysat as authored");

		auto off = core::babysitting_state{ };
		expect(!off.BabysitReviewed, "the setting is off by default");
		expect(core::babysit_on_review(off, ref(), start).PullRequests.empty(), "with it off, submitting a review starts nothing");
		off.BabysitReviewed = true;
		const auto on       = core::babysit_on_review(off, ref(), start);
		expect(core::babysat(on, ref()) && on.PullRequests.front().Role == core::babysat_role::reviewed, "with it on, submitting a review babysits the pull request");
		expect(core::babysit_on_review(on, ref(), start + 10) == on, "a second review changes nothing");
		const auto noted = core::note_babysat_returning(on, ref(), "bbbbbbb2222222222222222222222222222222222", "aaaaaaa1111111111111111111111111111111111");
		expect(noted.PullRequests.front().ReturningHead == "bbbbbbb2222222222222222222222222222222222" && noted.PullRequests.front().ReturningBase == "aaaaaaa1111111111111111111111111111111111",
			   "the head I reviewed and its merge base are my returning point");
		expect(core::note_babysat_returning(noted, ref(), "ccccccc3333333333333333333333333333333333", "") == noted, "a returning point with no merge base is not recorded");
		auto authoredState = core::start_babysitting({ }, ref(), true, true, { }, start).State;
		expect(core::note_babysat_returning(authoredState, ref(), "b", "a") == authoredState, "one I authored keeps no returning point");
	}

	/// Its only raise is Not watched, and it acts on nothing.
	void only_not_watched_raises()
	{
		auto state                     = babysat_reviewed();
		auto read                      = core::babysat_read{ };
		read.Head                      = std::string{ reviewedHead };
		read.Base                      = "main";
		read.Merge                     = core::queue_merge_state::clean;
		read.Checks                    = { { .Name = "build", .Required = true, .Conclusion = core::babysat_check_conclusion::passed } };
		state                          = core::apply_babysat_observation(std::move(state), ref(), { .At = start, .Read = read }).State;
		read.Head                      = std::string{ updated };
		read.Checks.front().Conclusion = core::babysat_check_conclusion::failed;
		const auto applied             = core::apply_babysat_observation(std::move(state), ref(), { .At = start + 60, .Read = read });
		expect(std::ranges::none_of(applied.Events, [](const core::babysat_event& aEvent) { return aEvent.Decision == core::babysat_decision::raise; }), "a failing check on a reviewed pull request is quiet");
		expect(applied.Acts.empty(), "and nothing is acted on");
		state                  = applied.State;
		const auto unread      = core::apply_babysat_observation(state, ref(), { .At = start + 60 + core::babysat_unreadable_raise_seconds + 60, .Read = std::nullopt });
		const auto unreadAgain = core::apply_babysat_observation(unread.State, ref(), { .At = start + 60 + 2 * core::babysat_unreadable_raise_seconds + 60, .Read = std::nullopt });
		const auto raised      = [](const core::babysat_applied& aApplied) {
			return std::ranges::any_of(aApplied.Events, [](const core::babysat_event& aEvent) { return aEvent.Decision == core::babysat_decision::raise && aEvent.Reason == core::babysat_reason::not_watched; });
		};
		expect(raised(unread) || raised(unreadAgain), "Not watched is still raised");
	}

	/// AC06. Every changed file uninteresting: Seen for me, said and logged,
	/// and Show as new undoes it.
	void an_uninteresting_update_is_marked_seen()
	{
		auto item           = reviewed_row();
		item.Facts.SeenHead = "";
		auto decided        = classification(11U, 0U);
		decided.Files       = { { .Path = "a.cpp", .Changed = true, .Uninteresting = core::uninteresting_reason::same_shown_change },
								{ .Path = "b.cpp", .Changed = false, .Uninteresting = core::uninteresting_reason::same_shown_change },
								{ .Path = "gen.pb.cc", .Changed = true, .Uninteresting = core::uninteresting_reason::generated } };
		const auto step     = core::decide_babysat_update(babysat_reviewed(), item, decided, { .Returning = std::string{ reviewedHead }, .Commits = 3U, .OnlyMergedBase = true }, start);
		expect(step.MarkSeen, "the new head is marked Seen for me");
		const auto& babysat = step.State.PullRequests.front();
		expect(babysat.Memory.Update && babysat.Memory.Update->Seen && babysat.Memory.Update->Head == updated, "the update is remembered with its automatic Seen");
		expect(core::babysat_update_note(babysat, updated) == "Up to date: 3 new commits only merged main. Marked seen for you.", "the row says why, and that it was automatic");
		expect(core::babysat_update_shown_as_seen(babysat, updated), "Show as new is offered on the row");
		expect(babysat.Log.back().Text == "New head ccccccc: nothing new to you in 11 changed files; marked seen for you" && babysat.Log.back().Reason == core::babysat_reason::update_uninteresting,
			   "one log entry says what was decided");

		auto seenItem           = item;
		seenItem.Facts.SeenHead = std::string{ updated };
		seenItem.Bucket         = core::attention_bucket::quiet;
		const auto shown        = core::babysat_item(seenItem, step.State);
		expect(shown.Facts.UpdateNote == "Up to date: 3 new commits only merged main. Marked seen for you.", "Home's row carries the sentence");

		// AC07. Each changed file not new to me keeps its receipt at the new
		// head, with why; an unchanged file needs no carry.
		expect(core::babysat_carry_reason(step.State, ref(), updated, "a.cpp") == core::uninteresting_reason::same_shown_change
				   && core::babysat_carry_reason(step.State, ref(), updated, "gen.pb.cc") == core::uninteresting_reason::generated
				   && !core::babysat_carry_reason(step.State, ref(), updated, "b.cpp") && !core::babysat_carry_reason(step.State, ref(), reviewedHead, "a.cpp"),
			   "the update's uninteresting files are carried at its head only");
		const auto undone = core::show_babysat_update_as_new(step.State, ref(), start + 5);
		expect(undone.RestoreSeen == std::optional<std::string>{ "" }, "Show as new restores the Seen named before");
		const auto& after = undone.State.PullRequests.front();
		expect(!core::babysat_update_shown_as_seen(after, updated) && core::babysat_update_note(after, updated).empty(), "and the row says nothing more about the update");
		expect(after.Log.back().Reason == core::babysat_reason::update_shown_as_new, "Show as new is logged");
		expect(!core::babysat_carry_reason(undone.State, ref(), updated, "a.cpp"), "after Show as new nothing is carried");
		expect(!core::show_babysat_update_as_new(undone.State, ref(), start + 6).RestoreSeen, "a second Show as new does nothing");

		const auto plain = core::decide_babysat_update(babysat_reviewed(), item, classification(2U, 0U), { .Returning = std::string{ reviewedHead }, .Commits = 2U, .OnlyMergedBase = false }, start);
		expect(core::babysat_update_note(plain.State.PullRequests.front(), updated) == "Up to date: nothing in the new commits is new to you. Marked seen for you.", "an update that did more than merge says so");
	}

	/// AC07. Some files interesting: in Needs me, saying how many are new.
	void an_interesting_update_says_how_much_is_new()
	{
		const auto step = core::decide_babysat_update(babysat_reviewed(), reviewed_row(), classification(11U, 4U), { .Returning = std::string{ reviewedHead } }, start);
		expect(!step.MarkSeen, "nothing is marked Seen");
		const auto& babysat = step.State.PullRequests.front();
		expect(core::babysat_update_note(babysat, updated) == "4 of 11 changed files are new to you.", "the row says how many are new");
		expect(babysat.Log.back().Text == "New head ccccccc: 4 of 11 changed files are new to you", "and the log");
		expect(core::babysat_item(reviewed_row(), step.State).Bucket == core::attention_bucket::changed_since_my_review, "the row stays in Needs me");
		expect(core::babysat_update_note(babysat, "ddddddd").empty(), "a later head says nothing until it is decided");
	}

	/// AC04. Not classified: every file new, nothing Seen.
	void an_unclassified_update_marks_nothing()
	{
		for (const auto verdict : { core::update_verdict::earlier_unreadable, core::update_verdict::too_many_files }) {
			const auto step = core::decide_babysat_update(babysat_reviewed(), reviewed_row(), classification(301U, 301U, verdict), { }, start);
			expect(!step.MarkSeen && core::babysat_update_note(step.State.PullRequests.front(), updated).empty(), "an update that cannot be classified marks nothing Seen");
			expect(step.State.PullRequests.front().Log.back().Reason == core::babysat_reason::update_unclassified, "and its log says every file is new");
		}
	}

	/// AC08. A dismissed approval or a new request keeps the row where it is.
	void a_dismissed_approval_or_new_request_stays_mine()
	{
		auto       dismissed = reviewed_row(core::my_review_verdict::dismissed);
		const auto first     = core::decide_babysat_update(babysat_reviewed(), dismissed, classification(5U, 0U), { .Commits = 1U, .OnlyMergedBase = true }, start);
		expect(!first.MarkSeen, "a dismissed approval is not marked Seen");
		expect(core::babysat_update_note(first.State.PullRequests.front(), updated) == "The 1 new commit only merged main.", "its sentence still says the update was uninteresting");

		auto requested   = reviewed_row();
		requested.Bucket = core::attention_bucket::review_re_requested;
		const auto again = core::decide_babysat_update(babysat_reviewed(), requested, classification(5U, 0U), { }, start);
		expect(!again.MarkSeen && core::babysat_update_note(again.State.PullRequests.front(), updated) == "Nothing in the new commits is new to you.", "a new request is not marked Seen either");
	}

	/// A pull request I authored, one not babysat and Pause change nothing.
	void only_reviewed_babysitting_decides_updates()
	{
		const auto notBabysat = core::decide_babysat_update({ }, reviewed_row(), classification(1U, 0U), { }, start);
		expect(!notBabysat.MarkSeen && notBabysat.State == core::babysitting_state{ }, "a pull request that is not babysat is untouched");
		const auto paused = core::decide_babysat_update(babysat_reviewed(true), reviewed_row(), classification(1U, 0U), { }, start);
		expect(!paused.MarkSeen && paused.State == babysat_reviewed(true), "nothing while paused");
		const auto authored = core::start_babysitting({ }, ref(), true, true, { }, start).State;
		expect(!core::decide_babysat_update(authored, reviewed_row(), classification(1U, 0U), { }, start).MarkSeen, "nor for one I authored");
		expect(core::babysat_item(reviewed_row(), authored).Facts.UpdateNote.empty(), "whose row has no update sentence");
	}

	/// Equal inputs, equal decisions.
	void deterministic()
	{
		const auto facts = core::babysat_update_facts{ .Returning = std::string{ reviewedHead }, .Commits = 3U, .OnlyMergedBase = true };
		expect(core::decide_babysat_update(babysat_reviewed(), reviewed_row(), classification(3U, 0U), facts, start).State
				   == core::decide_babysat_update(babysat_reviewed(), reviewed_row(), classification(3U, 0U), facts, start).State,
			   "the same update decides the same");
		expect(core::name(core::babysat_reason::update_shown_as_new) == "update_shown_as_new", "the new reasons have stable names");
	}
} // namespace

int main()
{
	babysit_on_a_reviewed_pull_request();
	only_not_watched_raises();
	an_uninteresting_update_is_marked_seen();
	an_interesting_update_says_how_much_is_new();
	an_unclassified_update_marks_nothing();
	a_dismissed_approval_or_new_request_stays_mine();
	only_reviewed_babysitting_decides_updates();
	deterministic();
	std::cout << "babysitting-reviewed-tests:pass\n";
	return 0;
}
