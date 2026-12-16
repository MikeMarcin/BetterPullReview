/// \file
/// \brief [[BPR-2644]] without Qt: an Author document's tab (the tour's, and
/// Feedback's report) leaves the strip with Author, comes back with it, once,
/// where it stood among the code's tabs and in front or behind as it was
/// left, stays closed when the author closed it, and closes for good when the
/// document is not offered.

#include "bpr/core/author_tab.hpp"
#include "bpr/core/feedback_report.hpp"

#include <cstdlib>
#include <iostream>
#include <string_view>

namespace {
	using namespace bpr;
	using core::author_tab_decision;
	using core::document_tab_id;
	using core::document_tab_place;
	using step = core::author_tab_step;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	/// The owner, 2026-12-16: "The tour tab closes but tour tab stays open in
	/// review and discuss when it should be author only."
	void test_the_tour_tab_is_authors()
	{
		const auto stood = document_tab_place{ .After = document_tab_id{ 3U } };
		// In Author the tab is the author's own: open stays open, closed stays closed.
		expect(core::decide_author_tab({ .Author = true, .Offered = true, .Open = true, .Place = stood }) == author_tab_decision{ }, "in Author an open tour stays");
		expect(core::decide_author_tab({ .Author = true, .Offered = true, .Open = false }) == author_tab_decision{ }, "in Author a tour the author closed stays closed");
		// Leaving Author (Review, Discuss or Overview alike): closed, and kept with its place.
		const auto left = core::decide_author_tab({ .Author = false, .Offered = true, .Open = true, .Behind = false, .Place = stood });
		expect(left == author_tab_decision{ .Step = step::close, .Kept = true, .Behind = false, .Place = stood }, "leaving Author closes the tour's tab and keeps where it stood");
		// Outside Author: stays closed and stays kept, through any number of decisions.
		const auto away = core::decide_author_tab({ .Author = false, .Offered = true, .Open = false, .Kept = left.Kept, .KeptBehind = left.Behind, .KeptPlace = left.Place });
		expect(away == author_tab_decision{ .Step = step::none, .Kept = true, .Behind = false, .Place = stood }, "outside Author the tour stays closed and kept");
		expect(core::decide_author_tab({ .Author = false, .Offered = true, .Open = true, .Kept = true, .KeptPlace = stood }).Step == step::close, "a tour tab that shows up outside Author closes too");
		// Back in Author: opened once, in front, where it stood.
		const auto back = core::decide_author_tab({ .Author = true, .Offered = true, .Open = false, .Kept = away.Kept, .KeptBehind = away.Behind, .KeptPlace = away.Place });
		expect(back == author_tab_decision{ .Step = step::open, .Kept = false, .Behind = false, .Place = stood }, "returning to Author opens it again where it stood, in front");
		expect(core::decide_author_tab({ .Author = true, .Offered = true, .Open = true, .Kept = back.Kept, .Place = stood }) == author_tab_decision{ }, "and then it is the author's own again");
		// Left behind the code: back behind it.
		const auto behind = core::decide_author_tab({ .Author = false, .Offered = true, .Open = true, .Behind = true, .Place = document_tab_place{ } });
		expect(behind.Kept && behind.Behind && behind.Place == document_tab_place{ }, "a tour left behind the code, first in the strip, is kept so");
		const auto again = core::decide_author_tab({ .Author = true, .Offered = true, .Open = false, .Kept = true, .KeptBehind = behind.Behind, .KeptPlace = behind.Place });
		expect(again == author_tab_decision{ .Step = step::open, .Kept = false, .Behind = true, .Place = document_tab_place{ } }, "and comes back behind, first");
		// Closed with ✕ in Author, then Review and back: nothing comes back.
		const auto closed = core::decide_author_tab({ .Author = true, .Offered = true, .Open = false, .Kept = false });
		const auto review = core::decide_author_tab({ .Author = false, .Offered = true, .Open = false, .Kept = closed.Kept });
		expect(review == author_tab_decision{ } && core::decide_author_tab({ .Author = true, .Offered = true, .Open = false, .Kept = review.Kept }) == author_tab_decision{ },
			   "a tour the author closed stays closed through Review and back");
		// A place kept with nothing kept is no place.
		expect(core::decide_author_tab({ .Author = false, .Offered = true, .Open = false, .Kept = false, .KeptBehind = true, .KeptPlace = stood }) == author_tab_decision{ }, "nothing kept, no place kept");
		// Not offered (the pull request closed, another account): it closes and nothing is kept.
		expect(core::decide_author_tab({ .Author = true, .Offered = false, .Open = true, .Kept = true, .Place = stood }) == author_tab_decision{ .Step = step::close }
				   && core::decide_author_tab({ .Author = false, .Offered = false, .Open = true, .Kept = true }) == author_tab_decision{ .Step = step::close }
				   && core::decide_author_tab({ .Author = true, .Offered = false, .Open = false, .Kept = true, .KeptPlace = stood }) == author_tab_decision{ },
			   "with tour writing not offered the tab closes and nothing is kept");
	}

	void test_the_page_stands_in_author_alone()
	{
		expect(core::author_tab_stands(true, true, true) && !core::author_tab_stands(false, true, true) && !core::author_tab_stands(true, false, true) && !core::author_tab_stands(true, true, false),
			   "an Author document's page stands only in Author, offered, with its tab in front");
		expect(core::stable_name(step::none) == "none" && core::stable_name(step::close) == "close" && core::stable_name(step::open) == "open", "names");
	}

	/// Feedback's report keeps its own names for the same decision.
	void test_the_report_shares_the_decision()
	{
		const auto facts = core::feedback_report_tab_facts{ .Author = false, .Offered = true, .Open = true, .Behind = true, .Place = document_tab_place{ } };
		expect(core::decide_feedback_report_tab(facts) == core::decide_author_tab(facts), "one decision");
	}
} // namespace

auto main() -> int
{
	test_the_tour_tab_is_authors();
	test_the_page_stands_in_author_alone();
	test_the_report_shares_the_decision();
	std::cout << "author-tab-tests:pass\n";
	return EXIT_SUCCESS;
}
