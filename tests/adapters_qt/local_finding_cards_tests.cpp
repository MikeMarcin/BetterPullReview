/// \file
/// \brief RFC-BPR-0115 ([[BPR-2069]]). A local draft's finding cards and
/// Review my change, as the whole-change conversation shows them.
///
/// \details Each card names its place, claim and what to change, with Keep
/// local and Fix; only Fix wears the agent accent (AC01, AC05). Keep all
/// local (N) counts what is left, skips what is kept, says what the press
/// did and offers one Undo that names the press's comments (AC05). Fix is
/// unavailable with its reason while a run cannot start. A pull request
/// review's chat, given no finding dispatch, offers neither Review my change
/// nor any card (RFC-BPR-0127's AC10 amendment). Given no Fix ([[BPR-2588]]:
/// the author's Git is not qualified), a card has none. Presentation only.

#include "../support/review_tour_fixture.hpp"
#include "../support/test_expectation.hpp"

#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/local_finding_cards.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/tour_side_chat.hpp"

#include <QApplication>
#include <QLabel>
#include <QPushButton>

#include <cstdlib>
#include <iostream>
#include <memory>
#include <set>
#include <string>
#include <vector>

namespace {
	using namespace bpr;
	using bpr::tests::expect;

	void settle()
	{
		for (int pass = 0; pass < 4; ++pass) {
			QApplication::processEvents();
		}
	}

	[[nodiscard]] auto finding(std::string aClaim, std::optional<std::string> aSuggested, const std::uint32_t aLine) -> core::local_finding
	{
		auto value      = core::local_finding{ };
		value.Path      = "src/parser.cpp";
		value.FirstLine = aLine;
		value.LastLine  = aLine + 1U;
		value.Claim     = std::move(aClaim);
		value.Suggested = std::move(aSuggested);
		value.Severity  = "major";
		value.Category  = "correctness";
		return value;
	}

	void test_cards_keep_and_fix()
	{
		auto kept    = std::set<std::uint32_t>{ };
		auto fixed   = std::vector<std::uint32_t>{ };
		auto presses = std::vector<std::vector<std::uint32_t>>{ };
		auto cards   = qt::local_finding_cards{
			{ finding("The count is fixed.", std::string{ "Count the tokens." }, 1U), finding("The number has no name.", std::string{ "Name it." }, 3U), finding("No unit.", std::nullopt, 5U) },
			{ .Kept = [&](const std::uint32_t aOrdinal) { return kept.contains(aOrdinal); },
			  .Keep =
				  [&](const std::vector<std::uint32_t>& aOrdinals) -> std::expected<std::size_t, QString> {
				  presses.push_back(aOrdinals);
				  kept.insert(aOrdinals.begin(), aOrdinals.end());
				  return aOrdinals.size();
			  },
			  .Unkeep =
				  [&](const std::vector<std::uint32_t>& aOrdinals) -> std::size_t {
				  for (const auto ordinal : aOrdinals) {
					  kept.erase(ordinal);
				  }
				  return aOrdinals.size();
			  },
			  .Fix = [&](const std::uint32_t aOrdinal) { fixed.push_back(aOrdinal); },
			  .Reveal = [](std::uint32_t) { } }
		};
		cards.resize(360, 600);
		cards.show();
		cards.refresh(true, { });
		settle();
		expect(cards.card_count() == 3U && cards.keep_all_button()->isVisible() && cards.keep_all_button()->text() == QStringLiteral("Keep all local (3)"), "AC05: Keep all local (3)");
		for (std::size_t index = 0U; index < 3U; ++index) {
			expect(qt::agent_run_control(*cards.fix_button(index)) && !qt::agent_run_control(*cards.keep_button(index)), "AC01/AC05: only Fix wears the accent");
		}
		cards.keep_button(1)->click();
		settle();
		expect(presses.size() == 1U && presses[0] == std::vector<std::uint32_t>{ 1U } && cards.card_state(1)->text().contains(QStringLiteral("Kept")), "AC05: Keep local keeps that one");
		expect(cards.keep_all_button()->text() == QStringLiteral("Keep all local (2)"), "AC05: the count drops");
		cards.keep_all_button()->click();
		settle();
		expect(presses.size() == 2U && presses[1] == std::vector<std::uint32_t>{ 0U, 2U }, "AC05: Keep all local keeps the rest, in order, skipping the kept one");
		expect(cards.keep_all_state()->text() == QStringLiteral("Kept 2 local comments. Skipped 1: 1 already kept."), "AC05: what the press did");
		expect(cards.undo_button()->isVisible(), "AC05: one Undo");
		cards.undo_button()->click();
		settle();
		expect(kept == std::set<std::uint32_t>{ 1U } && cards.keep_all_state()->text() == QStringLiteral("Removed 2 local comments."), "AC05: Undo takes back only the press");
		cards.fix_button(2)->click();
		expect(fixed == std::vector<std::uint32_t>{ 2U }, "AC01: Fix names its finding");
		cards.refresh(false, QStringLiteral("Save your edits first."));
		settle();
		expect(!cards.fix_button(0)->isEnabled() && cards.fix_button(0)->toolTip() == QStringLiteral("Save your edits first."), "an unavailable Fix says why");
	}

	/// [[BPR-2588]]. Given no Fix (the author's Git is not qualified, on
	/// Windows), a card offers Keep local alone: Fix is absent, not offered to
	/// refuse.
	void test_no_fix_without_its_dispatch()
	{
		auto cards = qt::local_finding_cards{ { finding("The count is fixed.", std::string{ "Count the tokens." }, 1U) },
											  { .Kept = [](std::uint32_t) { return false; }, .Keep = [](const std::vector<std::uint32_t>& aOrdinals) -> std::expected<std::size_t, QString> { return aOrdinals.size(); } } };
		cards.resize(360, 300);
		cards.show();
		cards.refresh(true, { });
		settle();
		expect(cards.fix_button(0)->isHidden() && cards.keep_button(0)->isVisible(), "without Fix, a card offers Keep local alone");
	}

	void test_only_a_local_draft_offers_review()
	{
		auto editor = qt::review_tour_editor{ };
		editor.set_dispatch([](core::tour_command) { }, [](qt::tour_editor_action) { });
		editor.set_tour_ask_dispatch([](const qt::tour_ask&) { });
		editor.resize(420, 900);
		editor.show();
		editor.present({ .Draft = std::make_shared<const core::review_tour>(tests::review_tour_fixture()) });
		editor.set_agent_readiness(qt::agent_setup_readiness::ready);
		editor.set_tour_host_idle(true);
		settle();
		auto* const chat = editor.side_chat();
		chat->open(core::tour_thread{ });
		chat->show();
		settle();
		expect(chat->review_button()->isHidden() && chat->finding_cards().empty(), "AC10 amendment: a pull request review's chat offers no Review my change and no Keep local");
		auto reviews = 0;
		chat->set_finding_dispatch({ .Review = [&] { ++reviews; } });
		chat->set_review_state(true, { });
		settle();
		auto* const review = chat->review_button();
		expect(review->isVisible() && review->isEnabled() && review->text() == QStringLiteral("Review my change") && qt::agent_run_control(*review),
			   "AC13: a local draft's chat offers Review my change, with the accent");
		review->click();
		expect(reviews == 1, "it asks");
		chat->set_review_state(false, QStringLiteral("A question is with the agent."));
		settle();
		expect(!review->isEnabled() && review->toolTip() == QStringLiteral("A question is with the agent."), "busy: it says why");
		chat->set_finding_dispatch({ });
		settle();
		expect(review->isHidden(), "without the dispatch it goes");
	}
}

auto main(int argc, char** argv) -> int
try {
	QApplication application{ argc, argv };
	test_cards_keep_and_fix();
	test_no_fix_without_its_dispatch();
	test_only_a_local_draft_offers_review();
	std::cout << "local-finding-cards:pass\n";
	return EXIT_SUCCESS;
} catch (...) {
	return bpr::tests::failing_exit();
}
