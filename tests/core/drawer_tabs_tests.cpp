// [[BPR-2458]]. The right drawer's tabs follow the document tab in front:
// which context the drawer is in, its tabs, the tab in front, where a tab
// asked for goes and what the Comments drawer holds, without Qt.
#include "bpr/core/drawer_tabs.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr::core;

	auto expect(const bool aCondition, const std::string_view aMessage) -> void
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	[[nodiscard]] auto tabs_of(const drawer_tabs& aTabs) -> std::vector<drawer_tab>
	{
		return { aTabs.tabs().begin(), aTabs.tabs().end() };
	}

	using list = std::vector<drawer_tab>;

	constexpr auto modes     = std::array{ author_mode::overview, author_mode::review, author_mode::discuss, author_mode::author };
	constexpr auto documents = std::array{ drawer_document::file, drawer_document::report, drawer_document::tour };
	constexpr auto tours     = std::array{ tour_drawer_content::nothing, tour_drawer_content::invitation, tour_drawer_content::follower, tour_drawer_content::chats };

	/// The owner: "the drawer's tabs need to get swapped out depending on
	/// which document tab is active."
	auto test_the_context_follows_the_document_in_front() -> void
	{
		for (const auto mode : { author_mode::review, author_mode::author }) {
			const auto name = std::string{ stable_name(mode) };
			expect(decide_drawer_context({ .Mode = mode, .InFront = drawer_document::file, .Tour = tour_drawer_content::follower }) == drawer_context::code, name + ": a file's tab in front is the code's context");
			expect(decide_drawer_context({ .Mode = mode, .InFront = drawer_document::report, .Tour = tour_drawer_content::follower }) == drawer_context::report, name + ": a report in front is the report's context");
			expect(decide_drawer_context({ .Mode = mode, .InFront = drawer_document::tour, .Tour = tour_drawer_content::chats }) == drawer_context::tour, name + ": the tour's tab in front is the tour's context");
			expect(decide_drawer_context({ .Mode = mode, .InFront = drawer_document::tour, .Tour = tour_drawer_content::follower }) == drawer_context::code,
				   name + ": a tour's tab left in front once its writing is no longer offered keeps the code's tabs");
		}
		// Overview, Discuss and Threads show no document tab: whatever tab
		// is active behind them, the drawer is the mode's own.
		for (const auto mode : { author_mode::overview, author_mode::discuss }) {
			for (const auto document : documents) {
				for (const auto tour : tours) {
					expect(decide_drawer_context({ .Mode = mode, .InFront = document, .Tour = tour }) == drawer_context::code, std::string{ stable_name(mode) } + " shows no document tab: the code's context");
				}
			}
		}
		expect(stable_name(drawer_context::code) == "code" && stable_name(drawer_context::report) == "report" && stable_name(drawer_context::tour) == "tour", "each context has its name");
	}

	/// The owner: "there should be only tour when the tour document is
	/// active."
	auto test_each_context_has_its_tabs() -> void
	{
		const auto report = decide_drawer_tabs({ .Mode = author_mode::review, .InFront = drawer_document::report, .Tour = tour_drawer_content::follower });
		expect(report.Context == drawer_context::report && tabs_of(report) == list{ drawer_tab::chats }, "beside a report the drawer has the report's chats and nothing else");
		expect(decide_drawer_tabs({ .Mode = author_mode::author, .InFront = drawer_document::report, .Tour = tour_drawer_content::invitation }) == report, "in Author as in Review, whatever the tour");

		const auto tour = decide_drawer_tabs({ .Mode = author_mode::author, .InFront = drawer_document::tour, .Tour = tour_drawer_content::chats });
		expect(tour.Context == drawer_context::tour && tabs_of(tour) == list{ drawer_tab::tour }, "beside the tour's tab the drawer has Tour and nothing else");
		expect(decide_drawer_tabs({ .Mode = author_mode::review, .InFront = drawer_document::tour, .Tour = tour_drawer_content::chats }) == tour, "also for the author who chose Review with the tab in front");

		const auto review = decide_drawer_tabs({ .Mode = author_mode::review, .InFront = drawer_document::file, .Tour = tour_drawer_content::follower });
		expect(review.Context == drawer_context::code && tabs_of(review) == (list{ drawer_tab::comments, drawer_tab::tour, drawer_tab::agent }), "beside a file Review keeps Comments, Tour and Agent");
		expect(tabs_of(decide_drawer_tabs({ .Mode = author_mode::review, .InFront = drawer_document::file, .Tour = tour_drawer_content::invitation })) == (list{ drawer_tab::comments, drawer_tab::tour, drawer_tab::agent }),
			   "the author's invitation is a Tour tab too");
		expect(tabs_of(decide_drawer_tabs({ .Mode = author_mode::review, .InFront = drawer_document::file, .Tour = tour_drawer_content::nothing })) == (list{ drawer_tab::comments, drawer_tab::agent }),
			   "with no tour and no author there is no Tour tab");
		// [[BPR-2653]]. The owner, 2026-12-16: "I'm not sure that the tour
		// drawer tab or feedback drawer tab justify their existence anymore.
		// Both could just be opened from a button in workflow I think." And:
		// "in author that is, in review tour tab is still fine."
		for (const auto content : tours) {
			const auto author = decide_drawer_tabs({ .Mode = author_mode::author, .InFront = drawer_document::file, .Tour = content });
			expect(author.Context == drawer_context::code && tabs_of(author) == (list{ drawer_tab::workflow, drawer_tab::agent }),
				   "beside a file Author has Workflow and Agent, whatever the tour is: " + std::string{ stable_name(content) });
			expect(!author.holds(drawer_tab::tour) && !author.holds(drawer_tab::comments) && !author.holds(drawer_tab::chats), "and no Tour tab");
			// A tour's tab left in front once its writing is no longer
			// offered has the code's context, which is Author's row too.
			expect(decide_drawer_tabs({ .Mode = author_mode::author, .InFront = drawer_document::tour, .Tour = content }).holds(drawer_tab::tour) == (content == tour_drawer_content::chats),
				   "Tour is in Author's drawer only as the tour's own tab's chats: " + std::string{ stable_name(content) });
		}
		for (const auto content : { tour_drawer_content::invitation, tour_drawer_content::follower }) {
			expect(decide_drawer_tabs({ .Mode = author_mode::review, .InFront = drawer_document::file, .Tour = content }).holds(drawer_tab::tour),
				   "Review keeps its Tour tab, for the reader who follows and the author who reads theirs: " + std::string{ stable_name(content) });
		}
		for (const auto mode : { author_mode::overview, author_mode::discuss }) {
			expect(tabs_of(decide_drawer_tabs({ .Mode = mode, .InFront = drawer_document::report, .Tour = tour_drawer_content::follower })) == (list{ drawer_tab::comments, drawer_tab::tour, drawer_tab::agent }),
				   std::string{ stable_name(mode) } + " keeps the tray's own tabs behind its page, whatever tab is active");
		}
		// Every decision is a set without a tab twice, in its own context.
		for (const auto mode : modes) {
			for (const auto document : documents) {
				for (const auto content : tours) {
					const auto decided = decide_drawer_tabs({ .Mode = mode, .InFront = document, .Tour = content });
					expect(decided.Count >= 1U && decided.Count <= drawer_tabs::capacity, "a drawer always has a tab");
					for (const auto tab : decided.tabs()) {
						expect(decided.holds(tab) && std::ranges::count(decided.tabs(), tab) == 1, "each tab once");
					}
					expect(decided.Context == decide_drawer_context({ .Mode = mode, .InFront = document, .Tour = content }), "the tabs are their context's");
				}
			}
		}
		expect(!report.holds(drawer_tab::comments) && !report.holds(drawer_tab::agent) && !tour.holds(drawer_tab::comments) && !tour.holds(drawer_tab::agent) && !tour.holds(drawer_tab::workflow),
			   "a document's drawer holds no tab of the code's");
		expect(stable_name(drawer_tab::comments) == "comments" && stable_name(drawer_tab::workflow) == "workflow" && stable_name(drawer_tab::tour) == "tour" && stable_name(drawer_tab::agent) == "agent"
				   && stable_name(drawer_tab::chats) == "chats",
			   "each tab has its name");
	}

	/// Each context keeps its own selection: the code's comes back as it was
	/// left.
	auto test_the_tab_in_front() -> void
	{
		const auto review = decide_drawer_tabs({ .Mode = author_mode::review, .InFront = drawer_document::file, .Tour = tour_drawer_content::follower });
		const auto report = decide_drawer_tabs({ .Mode = author_mode::review, .InFront = drawer_document::report, .Tour = tour_drawer_content::follower });
		const auto tour   = decide_drawer_tabs({ .Mode = author_mode::author, .InFront = drawer_document::tour, .Tour = tour_drawer_content::chats });
		const auto author = decide_drawer_tabs({ .Mode = author_mode::author, .InFront = drawer_document::file, .Tour = tour_drawer_content::invitation });
		const auto noTour = decide_drawer_tabs({ .Mode = author_mode::review, .InFront = drawer_document::file, .Tour = tour_drawer_content::nothing });
		expect(drawer_tab_in_front(review, drawer_tab::agent) == drawer_tab::agent && drawer_tab_in_front(review, drawer_tab::tour) == drawer_tab::tour && drawer_tab_in_front(review, drawer_tab::comments) == drawer_tab::comments,
			   "beside the code the tab chosen is in front");
		expect(drawer_tab_in_front(report, drawer_tab::agent) == drawer_tab::chats && drawer_tab_in_front(report, drawer_tab::comments) == drawer_tab::chats, "beside a report its chats are in front, whatever the code's tab was");
		expect(drawer_tab_in_front(tour, drawer_tab::agent) == drawer_tab::tour && drawer_tab_in_front(tour, drawer_tab::tour) == drawer_tab::tour, "beside the tour's tab Tour is in front");
		expect(drawer_tab_in_front(review, drawer_tab::agent) == drawer_tab::agent, "and the code's tab is the one chosen again when the file is back");
		expect(drawer_tab_in_front(noTour, drawer_tab::tour) == drawer_tab::comments, "a tab the code no longer has gives way to the first");
		expect(drawer_tab_in_front(author, drawer_tab::comments) == drawer_tab::workflow && drawer_tab_in_front(author, drawer_tab::agent) == drawer_tab::agent, "Author opens on Workflow and keeps a tab it has");
		expect(drawer_tab_in_front(author, drawer_tab::tour) == drawer_tab::workflow, "[[BPR-2653]] a Tour tab remembered from Review gives way to Workflow in Author, which has none");
	}

	/// A tab asked for that the context does not hold is the code's: nothing
	/// but a person's gesture takes a reader out of a document.
	auto test_a_tab_asked_for() -> void
	{
		const auto review = decide_drawer_tabs({ .Mode = author_mode::review, .InFront = drawer_document::file, .Tour = tour_drawer_content::follower });
		const auto report = decide_drawer_tabs({ .Mode = author_mode::review, .InFront = drawer_document::report, .Tour = tour_drawer_content::follower });
		const auto tour   = decide_drawer_tabs({ .Mode = author_mode::author, .InFront = drawer_document::tour, .Tour = tour_drawer_content::chats });
		for (const auto ask : { drawer_tab_ask::turn, drawer_tab_ask::gesture }) {
			for (const auto tab : { drawer_tab::comments, drawer_tab::tour, drawer_tab::agent }) {
				expect(route_drawer_tab(review, tab, ask) == (drawer_tab_route{ .Turn = true, .Remember = true }), "beside the code the drawer turns and remembers");
			}
			expect(route_drawer_tab(report, drawer_tab::chats, ask) == drawer_tab_route{ .Turn = true }, "the report's chats are the report's drawer's: it turns, and the code's choice is untouched");
			expect(route_drawer_tab(tour, drawer_tab::tour, ask) == drawer_tab_route{ .Turn = true }, "Tour is the tour's drawer's");
		}
		for (const auto& document : { report, tour }) {
			for (const auto tab : { drawer_tab::comments, drawer_tab::agent, drawer_tab::workflow }) {
				expect(route_drawer_tab(document, tab, drawer_tab_ask::turn) == drawer_tab_route{ .Remember = true }, "a tab of the code's turned to beside a document is remembered for the code and not shown");
				expect(route_drawer_tab(document, tab, drawer_tab_ask::gesture) == (drawer_tab_route{ .Remember = true, .LeaveDocument = true }), "a person's gesture for it brings a file's tab in front");
			}
		}
		expect(route_drawer_tab(report, drawer_tab::tour, drawer_tab_ask::gesture) == (drawer_tab_route{ .Remember = true, .LeaveDocument = true }), "following a tour from beside a report goes to the code");
		// [[BPR-2653]]. Author's row has no Tour tab: asked for beside the
		// code there, it is remembered for Review and nothing turns. Its own
		// tabs turn as ever, and so does Comments, shown behind the row.
		const auto author = decide_drawer_tabs({ .Mode = author_mode::author, .InFront = drawer_document::file, .Tour = tour_drawer_content::follower });
		for (const auto ask : { drawer_tab_ask::turn, drawer_tab_ask::gesture }) {
			expect(route_drawer_tab(author, drawer_tab::tour, ask) == drawer_tab_route{ .Remember = true }, "Tour asked for in Author is remembered and not turned to");
			for (const auto tab : { drawer_tab::workflow, drawer_tab::agent, drawer_tab::comments }) {
				expect(route_drawer_tab(author, tab, ask) == (drawer_tab_route{ .Turn = true, .Remember = true }), "Author's drawer turns to every other tab asked for beside the code");
			}
		}
		expect(route_drawer_tab(tour, drawer_tab::chats, drawer_tab_ask::turn) == drawer_tab_route{ .Remember = true }, "a report's chats are not the tour's drawer's");
	}

	auto test_the_file_tab_a_gesture_returns_to() -> void
	{
		using enum drawer_document;
		const auto strip = std::array{ file, file, report, tour, file };
		expect(file_tab_to_return_to(strip, 2U) == std::optional<std::size_t>{ 1U }, "the nearest file's tab before the report");
		expect(file_tab_to_return_to(strip, 3U) == std::optional<std::size_t>{ 1U }, "past another document, still the nearest file's tab before");
		const auto after = std::array{ report, tour, file, file };
		expect(file_tab_to_return_to(after, 0U) == std::optional<std::size_t>{ 2U } && file_tab_to_return_to(after, 1U) == std::optional<std::size_t>{ 2U }, "with none before, the nearest after");
		const auto none = std::array{ report, tour };
		expect(!file_tab_to_return_to(none, 0U) && !file_tab_to_return_to(none, 1U), "a strip of documents alone has no file's tab to return to");
		expect(!file_tab_to_return_to(strip, 5U) && !file_tab_to_return_to({ }, 0U), "no place in the strip, no tab");
	}

	/// [[BPR-2434]], [[BPR-2443]]. Beside a report the Comments drawer holds
	/// the report's chats and no file's comments; everywhere else it holds
	/// what its mode shows.
	auto test_the_comments_drawer_beside_a_report() -> void
	{
		expect(decide_comments_drawer_content(drawer_context::report) == comments_drawer_content::report_chats, "the report's context: the report's chats, no file's comments");
		expect(decide_comments_drawer_content(drawer_context::code) == comments_drawer_content::notes, "the code's context: the comments its mode shows");
		expect(decide_comments_drawer_content(drawer_context::tour) == comments_drawer_content::notes, "the tour's context has no Comments tab; nothing of a report's is in it");
		for (const auto mode : { author_mode::overview, author_mode::discuss }) {
			expect(decide_comments_drawer_content(decide_drawer_context({ .Mode = mode, .InFront = drawer_document::report })) == comments_drawer_content::notes, "another mode keeps its comments whatever tab is active");
		}
		expect(decide_comments_drawer_content(decide_drawer_context({ .Mode = author_mode::author, .InFront = drawer_document::report })) == comments_drawer_content::report_chats,
			   "in Author a report in front has its chats in the drawer, as in Review");
	}
} // namespace

auto main() -> int
{
	test_the_context_follows_the_document_in_front();
	test_each_context_has_its_tabs();
	test_the_tab_in_front();
	test_a_tab_asked_for();
	test_the_file_tab_a_gesture_returns_to();
	test_the_comments_drawer_beside_a_report();
	std::cout << "drawer tabs core tests passed\n";
	return EXIT_SUCCESS;
}
