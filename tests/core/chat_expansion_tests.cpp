// Expand and Restore of a chat with an agent: which chat covers the code, when
// it steps back, and what each chat's header offers for its width.
#include "bpr/core/chat_expansion.hpp"
#include "bpr/core/chat_header.hpp"

#include <cstdlib>
#include <iostream>
#include <optional>
#include <string_view>

namespace {
	using namespace bpr::core;
	using gesture = chat_expansion_gesture;
	using offer   = chat_expansion_offer;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	constexpr auto every_column = { chat_column::agent_tab, chat_column::tour, chat_column::review_item };

	[[nodiscard]] auto only(const chat_column aColumn) -> chat_columns_shown
	{
		return { .AgentTab = aColumn == chat_column::agent_tab, .Tour = aColumn == chat_column::tour, .ReviewItem = aColumn == chat_column::review_item };
	}

	void test_toggle_and_restore()
	{
		for (const auto column : every_column) {
			const auto shown    = only(column);
			const auto expanded = reduce_chat_expansion({ }, column, gesture::toggle, shown);
			expect(expanded.expanded(column), "Expand in a shown chat expands it");
			expect(chat_expansion_offer_for({ }, column, shown) == offer::expand && chat_expansion_offer_for(expanded, column, shown) == offer::restore,
				   "its header offers Expand, then Restore");
			expect(reduce_chat_expansion(expanded, column, gesture::toggle, shown) == chat_expansion{ }, "Restore (the same tool and key) puts it back");
			expect(reduce_chat_expansion(expanded, column, gesture::restore, shown) == chat_expansion{ }, "Escape in the expanded chat restores it");
			expect(reduce_chat_expansion({ }, column, gesture::restore, shown) == chat_expansion{ }, "Escape in a chat at its own width changes nothing");
			expect(reduce_chat_expansion(expanded, column, gesture::reveal_code, shown) == chat_expansion{ }, "going to the code restores the chat over it");
		}
	}

	void test_only_what_shows()
	{
		const auto none = chat_columns_shown{ };
		for (const auto column : every_column) {
			expect(reduce_chat_expansion({ }, column, gesture::toggle, none) == chat_expansion{ }, "a chat that does not show is not expanded");
			expect(chat_expansion_offer_for({ }, column, none) == offer::none, "and its header has no Expand");
		}
		// The Tour tab's chat on the tour's own page is not where Expand
		// reaches it: the window reports it not shown, so no tool.
		expect(chat_expansion_offer_for({ }, chat_column::tour, only(chat_column::agent_tab)) == offer::none, "a chat not in its column offers nothing");
	}

	void test_one_at_a_time()
	{
		const auto both  = chat_columns_shown{ .AgentTab = true, .ReviewItem = true };
		const auto agent = reduce_chat_expansion({ }, chat_column::agent_tab, gesture::toggle, both);
		const auto item  = reduce_chat_expansion(agent, chat_column::review_item, gesture::toggle, both);
		expect(item.expanded(chat_column::review_item) && !item.expanded(chat_column::agent_tab), "Expand in another chat restores the first: one chat covers the code");
		expect(chat_expansion_offer_for(item, chat_column::agent_tab, both) == offer::expand, "the other chat offers Expand again");
		expect(reduce_chat_expansion(item, chat_column::agent_tab, gesture::restore, both) == item, "Escape in a chat that is not the expanded one changes nothing");
	}

	void test_settle()
	{
		const auto expanded = chat_expansion{ .Expanded = chat_column::tour };
		expect(settle_chat_expansion(expanded, only(chat_column::tour)) == expanded, "a chat still shown stays expanded");
		expect(settle_chat_expansion(expanded, only(chat_column::agent_tab)) == chat_expansion{ }, "a chat that leaves view (another tab, its drawer closed) is restored");
		expect(settle_chat_expansion(expanded, { }) == chat_expansion{ }, "and so is one whose column closed");
		expect(settle_chat_expansion({ }, only(chat_column::tour)) == chat_expansion{ }, "nothing is expanded by being shown");
	}

	void test_target()
	{
		const auto both = chat_columns_shown{ .AgentTab = true, .ReviewItem = true };
		expect(chat_expansion_target({ }, std::nullopt, { }) == std::nullopt, "View's item has no chat to act on while none shows");
		expect(chat_expansion_target({ }, chat_column::review_item, both) == chat_column::review_item, "it acts on the chat the keyboard is in");
		expect(chat_expansion_target({ }, std::nullopt, both) == chat_column::agent_tab, "else on the drawer's chat");
		expect(chat_expansion_target({ }, std::nullopt, only(chat_column::review_item)) == chat_column::review_item, "else on the item's");
		expect(chat_expansion_target({ .Expanded = chat_column::review_item }, chat_column::agent_tab, both) == chat_column::review_item, "an expanded chat is the one View restores");
		expect(chat_expansion_target({ }, chat_column::tour, both) == chat_column::agent_tab, "a keyboard in a chat that does not show is not followed");
	}

	void test_header_wears_it()
	{
		for (const auto kind : { chat_kind::agent_tab, chat_kind::tour_part, chat_kind::whole_tour, chat_kind::local_draft_discussion, chat_kind::review_item }) {
			expect(plan_chat_header({ .Kind = kind, .Subject = "About" }).Expansion == offer::none, "a header without the window's offer has no Expand");
			for (const auto given : { offer::expand, offer::restore }) {
				const auto header = plan_chat_header({ .Kind = kind, .Subject = "About", .Expansion = given });
				expect(header.Expansion == given, "the header row holds the window's offer, in every kind of chat");
				expect(header.Offered == plan_chat_header({ .Kind = kind, .Subject = "About" }).Offered, "Expand adds no item to History and takes none away");
			}
		}
		expect(plan_chat_header({ .Kind = chat_kind::agent_tab, .Subject = "About", .Expansion = offer::expand }) != plan_chat_header({ .Kind = chat_kind::agent_tab, .Subject = "About", .Expansion = offer::restore }),
			   "Expand and Restore are different rows, so the row is drawn again when one becomes the other");
	}
}

auto main() -> int
{
	test_toggle_and_restore();
	test_only_what_shows();
	test_one_at_a_time();
	test_settle();
	test_target();
	test_header_wears_it();
	std::cout << "chat-expansion-core:pass\n";
	return EXIT_SUCCESS;
}
