// [[BPR-2680]]. A review of the account's own, left unsent on GitHub, keeps
// a tour from being published. The core says what to do about it first, what
// each choice does, what Discard asks before it deletes anything, and what
// follows each way an attempt can end.
#include "bpr/core/tour_leftover_review.hpp"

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

	[[nodiscard]] auto has(const std::string& aText, const std::string_view aPart) -> bool { return aText.find(aPart) != std::string::npos; }

	/// No word of the banner or the question is GitHub's identity of anything.
	[[nodiscard]] auto plain(const std::string& aText) -> bool
	{
		return !has(aText, "PRR_") && !has(aText, "pullrequestreview") && !has(aText, "node") && !has(aText, "pending") && !has(aText, " \xC2\xB7 ");
	}

	void test_the_banner_says_what_to_do()
	{
		using offer       = leftover_review_offer;
		const auto review = leftover_review{ .Comments = 3U, .Summary = false, .Excerpts = { "nit: rename this", "why is this here?", "typo" } };
		const auto notice = decide_leftover_review(review);
		expect(notice.Title == "Submit or discard your unsent review to publish this tour", "the title is what to do, not what is wrong");
		expect(has(notice.Why, "It holds 3 comments that only you can see.") && has(notice.Why, "GitHub keeps one unsent review per person on a pull request, and a tour is published as a review."), "why says what the review holds and why it is in the way");
		expect(notice.Choices == "Submit posts its 3 comments for everyone to see, as a comment review with no approval and no request for changes. Discard deletes them. Either way the tour is published straight after.", "each choice says what it does and that the tour follows");
		expect(notice.OnGitHub == "Nothing of the tour was sent. Your tour draft is kept.", "what stands on GitHub is said");
		expect(notice.Offers == std::vector{ offer::submit, offer::discard, offer::open_on_github }, "Submit, Discard and On GitHub, in that order");
		expect(plain(notice.Title) && plain(notice.Why) && plain(notice.Choices), "no identity of GitHub's and no word 'pending' is in the banner");

		const auto one = decide_leftover_review({ .Comments = 1U, .Summary = true });
		expect(has(one.Why, "It holds 1 comment and a summary that only you can see.") && has(one.Choices, "Submit posts its 1 comment and its summary for everyone to see") && has(one.Choices, "Discard deletes them."), "one comment and a summary are counted in words");
		const auto single = decide_leftover_review({ .Comments = 1U });
		expect(has(single.Choices, "Submit posts its 1 comment for everyone") && has(single.Choices, "Discard deletes it."), "a single comment is 'it'");
		const auto summary = decide_leftover_review({ .Comments = 0U, .Summary = true });
		expect(has(summary.Why, "It holds a summary that only you can see, and no comments.") && has(summary.Choices, "Submit posts its summary") && summary.Offers.front() == offer::submit, "a summary alone can be submitted");

		// GitHub answers 422 to submitting a review with no comment and no
		// summary (MikeMarcin/BPR-Test#271): it is not offered.
		const auto bare = decide_leftover_review({ .Comments = 0U });
		expect(bare.Title == "Discard your empty unsent review to publish this tour" && has(bare.Why, "It is empty: no comments and no summary."), "an empty review is said to be empty");
		expect(bare.Offers == std::vector{ offer::discard, offer::open_on_github } && has(bare.Choices, "cannot be submitted") && has(bare.Choices, "Discard removes it, and the tour is published straight after."), "an empty review offers Discard alone, and says why");

		const auto unread = decide_leftover_review({ });
		expect(has(unread.Why, "It may hold comments that only you can see.") && has(unread.Choices, "Submit posts what it holds") && has(unread.Choices, "Discard deletes it.") && unread.Offers.size() == 3U, "comments that could not be read are not counted and both choices stay");

		expect(leftover_review_offer_label(offer::submit) == "Submit review and publish" && leftover_review_offer_label(offer::discard) == "Discard review and publish\xE2\x80\xA6" && leftover_review_offer_label(offer::open_on_github) == "Open my review on GitHub", "each button says what its press does; Discard's ellipsis says it asks first");
	}

	void test_discard_asks_and_says_what_is_lost()
	{
		const auto asked = plan_leftover_discard_question({ .Comments = 5U, .Summary = false, .Excerpts = { "nit: rename this", "", "typo" } });
		expect(asked.Question == "Discard your unsent review and its 5 comments?", "the question counts what is deleted");
		expect(asked.Lost == std::vector<std::string>{ "\xE2\x80\x9Cnit: rename this\xE2\x80\x9D", "\xE2\x80\x9Ctypo\xE2\x80\x9D", "and 3 more" }, "the comments read are quoted and the rest counted");
		expect(asked.Detail == "They are deleted from GitHub. Nobody else has seen them. The tour is published straight after. This cannot be undone.", "the detail says what deleting does, what follows and that it cannot be undone");
		expect(asked.Confirm == "Discard review and publish", "the deleting button says both things it does");
		expect(plain(asked.Question) && plain(asked.Detail), "the question shows no identity of GitHub's");

		const auto both = plan_leftover_discard_question({ .Comments = 1U, .Summary = true, .Excerpts = { "one" } });
		expect(both.Question == "Discard your unsent review and its 1 comment and its summary?" && both.Lost.size() == 1U && has(both.Detail, "They are deleted"), "a comment and a summary are both named");
		const auto single = plan_leftover_discard_question({ .Comments = 1U, .Excerpts = { "one" } });
		expect(single.Question == "Discard your unsent review and its 1 comment?" && has(single.Detail, "It is deleted from GitHub. Nobody else has seen it."), "one comment is 'it'");
		const auto bare = plan_leftover_discard_question({ .Comments = 0U });
		expect(bare.Question == "Discard your empty unsent review?" && bare.Lost.empty() && bare.Detail == "Nothing is lost: it holds no comments and no summary. The tour is published straight after.", "an empty review loses nothing, and the question says so");
		const auto unread = plan_leftover_discard_question({ });
		expect(unread.Question == "Discard your unsent review and everything in it?" && has(unread.Detail, "Any comments in it are deleted from GitHub.") && has(unread.Detail, "This cannot be undone."), "unread comments are not counted, and are still said to be deleted");
	}

	void test_excerpts()
	{
		expect(leftover_review_excerpt("  \n\n  first line  \nsecond") == "first line", "an excerpt is the first line with text, trimmed");
		expect(leftover_review_excerpt(" \r\n\t").empty() && leftover_review_excerpt("").empty(), "a blank comment has no excerpt");
		const auto longer = leftover_review_excerpt(std::string(100U, 'a'));
		expect(longer == std::string(72U, 'a') + "\xE2\x80\xA6", "a long line is cut at 72 bytes with an ellipsis");
		// 71 ASCII bytes, then a three-byte character across the limit.
		const auto split = leftover_review_excerpt(std::string(71U, 'a') + "\xE2\x82\xAC" + "tail");
		expect(split == std::string(71U, 'a') + "\xE2\x80\xA6", "the cut never falls inside a character");
		expect(leftover_review_excerpt(std::string(72U, 'b')) == std::string(72U, 'b'), "a line of exactly 72 bytes is whole");
	}

	void test_what_follows_an_attempt()
	{
		using choice         = leftover_review_choice;
		using outcome        = leftover_review_outcome;
		const auto submitted = decide_leftover_outcome({ choice::submit, outcome::submitted }, leftover_publication::current);
		expect(submitted.Publish && submitted.Status == "Your review is submitted. Publishing the tour.", "a submitted review lets the publication go on at once");
		const auto discarded = decide_leftover_outcome({ choice::discard, outcome::discarded }, leftover_publication::current);
		expect(discarded.Publish && discarded.Status == "Your unsent review is discarded. Publishing the tour.", "so does a discarded one");
		const auto gone = decide_leftover_outcome({ choice::discard, outcome::gone }, leftover_publication::current);
		expect(gone.Publish && has(gone.Status, "no longer on GitHub"), "a review finished elsewhere meanwhile is out of the way too");
		const auto stale = decide_leftover_outcome({ choice::submit, outcome::submitted }, leftover_publication::changed);
		expect(!stale.Publish && stale.Status == "Your review is submitted. The tour changed meanwhile: preview it again to publish.", "a tour edited meanwhile is previewed again, never published unseen");
		const auto halted = decide_leftover_outcome({ choice::discard, outcome::discarded }, leftover_publication::stopped);
		expect(!halted.Publish && halted.Status == "Your unsent review is discarded. You stopped before the tour was sent: preview it again to publish.", "a Stop that came too late for the review still keeps the tour from being sent");
		for (const auto failed : { outcome::changed, outcome::refused, outcome::unknown, outcome::unavailable, outcome::stopped }) {
			for (const auto chosen : { choice::submit, choice::discard }) {
				const auto step   = decide_leftover_outcome({ chosen, failed }, leftover_publication::current);
				const auto notice = decide_leftover_review({ .Comments = 2U }, leftover_review_attempt{ chosen, failed });
				expect(!step.Publish && !step.Status.empty(), "an attempt that left the review there publishes nothing");
				expect(notice.Why.starts_with(step.Status) && has(notice.Why, "It holds 2 comments") && notice.Offers.size() == 3U, "the banner returns, saying first what happened, with the same choices");
			}
		}
		expect(has(decide_leftover_review({ .Comments = 2U }, leftover_review_attempt{ choice::submit, outcome::refused }).Why, "GitHub refused to submit your review. It is still unsent."), "a refused submit is said");
		expect(has(decide_leftover_review({ .Comments = 2U }, leftover_review_attempt{ choice::discard, outcome::changed }).Why, "changed on GitHub after you chose, so nothing was done to it"), "a review that changed is never discarded on the old count");
		expect(has(decide_leftover_review({ .Comments = 2U }, leftover_review_attempt{ choice::discard, outcome::unknown }).Why, "Choosing again is safe: nothing is done twice."), "a lost answer says a second press is safe");
		expect(has(decide_leftover_review({ .Comments = 2U }, leftover_review_attempt{ choice::submit, outcome::stopped }).Why, "Stopped before your review was submitted. It is still unsent."), "a stop says nothing was sent");
		expect(leftover_review_working(choice::submit) == leftover_review_progress{ "Submitting your unsent review\xE2\x80\xA6", "The tour is published straight after." } && leftover_review_working(choice::discard).Title == "Discarding your unsent review\xE2\x80\xA6", "the waiting panel says what is under way and what follows");
	}
}

auto main() -> int
{
	test_the_banner_says_what_to_do();
	test_discard_asks_and_says_what_is_lost();
	test_excerpts();
	test_what_follows_an_attempt();
	std::cout << "tour-leftover-review:pass\n";
	return EXIT_SUCCESS;
}
