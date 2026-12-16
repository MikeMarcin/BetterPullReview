#include "bpr/core/author_tab.hpp"

namespace bpr::core {
	auto stable_name(const author_tab_step aStep) noexcept -> std::string_view
	{
		switch (aStep) {
		case author_tab_step::none:  return "none";
		case author_tab_step::close: return "close";
		case author_tab_step::open:  return "open";
		}
		return "none";
	}

	auto decide_author_tab(const author_tab_facts& aFacts) noexcept -> author_tab_decision
	{
		// Not offered: no document, and nothing to bring back.
		if (!aFacts.Offered) {
			return { .Step = aFacts.Open ? author_tab_step::close : author_tab_step::none, .Kept = false, .Behind = false, .Place = std::nullopt };
		}
		// Outside Author the tab is not in the strip; that it was is kept,
		// whether it stood behind the tab in front, and where.
		if (!aFacts.Author) {
			if (aFacts.Open) {
				return { .Step = author_tab_step::close, .Kept = true, .Behind = aFacts.Behind, .Place = aFacts.Place };
			}
			return { .Step   = author_tab_step::none,
					 .Kept   = aFacts.Kept,
					 .Behind = aFacts.Kept && aFacts.KeptBehind,
					 .Place  = aFacts.Kept ? aFacts.KeptPlace : std::nullopt };
		}
		// In Author: back once if it was left open, as it stood, and then
		// the author's own.
		if (!aFacts.Open && aFacts.Kept) {
			return { .Step = author_tab_step::open, .Kept = false, .Behind = aFacts.KeptBehind, .Place = aFacts.KeptPlace };
		}
		return { };
	}

	auto author_tab_stands(const bool aAuthor, const bool aOffered, const bool aTabInFront) noexcept -> bool { return aAuthor && aOffered && aTabInFront; }
} // namespace bpr::core
