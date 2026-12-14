// RFC-BPR-0146 ([[BPR-2578]]). Every filter in both layouts: one rule says
// which conversations Discuss lists, Cards places my drafts and Local comments
// as notes in their files' places, and File's Not on a file lists what is on
// no file. AC02: under any combination of the bar's filters, Tree and Cards
// list the same conversations, save the bot runs Cards folds.
#include "bpr/core/conversation_timeline.hpp"
#include "bpr/core/discuss_listing.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr::core;

	auto Failures = 0;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			++Failures;
		}
	}

	void test_the_rule()
	{
		const auto thread = discuss_listed{ .Path = "a.cpp", .Unread = true };
		const auto draft  = discuss_listed{ .Path = "a.cpp", .Mine = true };
		const auto local  = discuss_listed{ .Path = "", .Mine = true, .Local = true };
		expect(discuss_lists(thread, { }), "no filter lists a thread");
		expect(discuss_lists(draft, { }) && discuss_lists(local, { }), "no filter lists mine");
		expect(!discuss_lists(thread, { .File = std::string{ "b.cpp" } }), "another file leaves the thread out");
		expect(discuss_lists(local, { .File = std::string{ } }) && !discuss_lists(draft, { .File = std::string{ } }), "Not on a file lists only what is on no file");
		expect(!discuss_lists(thread, { .Within = true }) && discuss_lists(draft, { .Within = true }), "Threads you're in leaves out the thread I am not in, never mine");
		expect(discuss_lists(draft, { .Show = discuss_show::draft }) && !discuss_lists(local, { .Show = discuss_show::draft }) && !discuss_lists(thread, { .Show = discuss_show::draft }),
			   "Draft lists my drafts alone");
		expect(discuss_lists(local, { .Show = discuss_show::local }) && !discuss_lists(draft, { .Show = discuss_show::local }), "Local lists my Local comments alone");
		expect(discuss_lists(draft, { .OnlyNew = true, .Label = true, .Show = discuss_show::draft }), "under Draft no other filter hides a draft");
		expect(!discuss_lists(draft, { .Show = discuss_show::published }) && discuss_lists(thread, { .Show = discuss_show::published }), "Published leaves mine out");
		expect(!discuss_lists(draft, { .OnlyNew = true }), "Only new leaves out what has nothing new, mine too");
		expect(!discuss_lists(discuss_listed{ .Resolved = true }, { .HideResolved = true }), "Hide resolved");
		expect(!discuss_lists(discuss_listed{ .BotsAlone = true }, { .HideBots = true }), "Hide bots leaves out what only bots wrote");
		expect(!discuss_lists(thread, { .Label = true }) && discuss_lists(discuss_listed{ .Labelled = true }, { .Label = true }), "a label lists its members");
		expect(!discuss_lists(draft, { .Finding = true, .Show = discuss_show::draft }) && discuss_lists(discuss_listed{ .Mine = true, .Found = true }, { .Finding = true, .Show = discuss_show::draft }),
			   "Find narrows under every Show");
	}

	[[nodiscard]] auto thread(std::string aId, std::string aAt, std::string aPath, const std::uint32_t aLine) -> timeline_item
	{
		return { .Id = std::move(aId), .Kind = timeline_item_kind::thread, .CreatedAt = std::move(aAt), .Path = std::move(aPath), .Line = aLine };
	}

	[[nodiscard]] auto note(std::string aId, std::string aPath, const std::uint32_t aLine) -> timeline_item
	{
		return { .Id = std::move(aId), .Kind = timeline_item_kind::note, .Path = std::move(aPath), .Line = aLine };
	}

	[[nodiscard]] auto rows_of(const conversation_timeline& aTimeline) -> std::vector<std::string>
	{
		auto result = std::vector<std::string>{ };
		for (const auto& row : aTimeline.Rows) {
			result.push_back(row.Kind == timeline_row_kind::file ? "file:" + row.Path : row.Kind == timeline_row_kind::note ? "note:" + row.Id
																															: row.Id);
		}
		return result;
	}

	void test_notes_in_their_files_place()
	{
		const auto items = std::vector<timeline_item>{
			thread("t1", "2026-12-01T10:00:00Z", "a.cpp", 10U),
			thread("t2", "2026-12-01T11:00:00Z", "b.cpp", 5U),
			thread("t3", "2026-12-01T12:00:00Z", "a.cpp", 40U),
			{ .Id = "c1", .Kind = timeline_item_kind::pull_request_comment, .CreatedAt = "2026-12-01T13:00:00Z" },
			note("n-a2", "a.cpp", 90U),
			note("n-pr", "", 0U),
			note("n-c", "c.cpp", 3U),
			note("n-a1", "a.cpp", 20U),
		};
		const auto arranged = arrange_conversation_timeline(items, timeline_filters{ .Files = true });
		const auto expected = std::vector<std::string>{ "file:a.cpp", "t1", "file:b.cpp", "t2", "file:a.cpp", "t3", "note:n-a1", "note:n-a2", "c1", "file:c.cpp", "note:n-c", "note:n-pr" };
		expect(rows_of(arranged) == expected, "a note follows the last row on its file in line order; one on a file with no row follows under its own; one on no file is last");
		expect(arranged.Notes == 4U && arranged.Comments == 4U, "notes are counted apart from comments");

		const auto offFile = arrange_conversation_timeline(items, timeline_filters{ .Files = true, .NotOnAFile = true });
		expect(rows_of(offFile) == std::vector<std::string>{ "c1", "note:n-pr" }, "Not on a file lists the comment and the note on no file");

		auto kept           = items;
		kept[0].Kept        = true;
		const auto keptRows = rows_of(arrange_conversation_timeline(kept, timeline_filters{ .Files = true, .NotOnAFile = true }));
		expect(!std::ranges::contains(keptRows, std::string{ "t1" }), "Not on a file narrows a kept thread too");

		auto       onlyNotes = std::vector<timeline_item>{ items[0], items[4] };
		const auto summary
			= summarize_conversation_timeline(onlyNotes, timeline_filters{ .Listed = std::set<std::string>{ "n-a2" }, .Files = true });
		expect(summary.Empty == timeline_empty::none && summary.Comments == 1U, "a list holding only my notes is not empty, and notes are not comments");
		const auto none = summarize_conversation_timeline(std::vector<timeline_item>{ items[0] }, timeline_filters{ .Files = true, .NotOnAFile = true });
		expect(none.Empty == timeline_empty::no_match, "Not on a file over threads alone says nothing matches");
	}

	/// One conversation of the model: what Cards arranges and what Tree reads.
	struct modelled
	{
		timeline_item Item;
		bool          Mine         = false;
		bool          Local        = false;
		bool          BotsAlone    = false;
		bool          Labelled     = false;
		bool          Found        = false;
		bool          PostedIn     = false;
		bool          RepliesToYou = false;
	};

	[[nodiscard]] auto review_thread(std::string aId, std::string aPath, const std::uint32_t aLine, const bool aResolved, const bool aUnread, const bool aBot, const bool aBotsAlone,
									 const bool aPostedIn) -> modelled
	{
		static auto clock = 0;
		++clock;
		auto at = std::string{ "2026-11-0" } + std::to_string(1 + clock / 10) + "T1" + std::to_string(clock % 10) + ":00:00Z";
		return modelled{
			.Item      = { .Id = std::move(aId), .Kind = timeline_item_kind::thread, .CreatedAt = std::move(at), .Path = std::move(aPath), .Line = aLine, .Unread = aUnread, .Resolved = aResolved, .Mine = aPostedIn, .Bot = aBot },
			.BotsAlone = aBotsAlone,
			.PostedIn  = aPostedIn,
		};
	}

	/// bot-threads-v1, read by fixture-author: conversations-v1's twenty-one
	/// threads, five bot threads, two comments on no file. Each read as its
	/// contract and read state give it; a few are labelled, found by a search
	/// or reply to me, and my drafts and Local comments are added, so every
	/// filter has something to narrow.
	[[nodiscard]] auto bot_threads_v1() -> std::vector<modelled>
	{
		constexpr auto cards = "src/adapters/qt/src/conversation_cards_view.cpp";
		constexpr auto map   = "src/adapters/qt/src/github_thread_map.cpp";
		constexpr auto panel = "src/adapters/qt/src/github_conversation_panel.cpp";
		auto           model = std::vector<modelled>{
			review_thread("PRRT_cv_h78", "src/adapters/qt/include/bpr/qt/conversation_cards_view.hpp", 78U, false, false, false, false, true),
			review_thread("PRRT_cv_t38", cards, 38U, true, false, false, false, true),
			review_thread("PRRT_cv_t430", cards, 430U, false, true, false, false, false),
			review_thread("PRRT_cv_t656", cards, 656U, false, true, false, false, true),
			review_thread("PRRT_cv_t667", cards, 667U, false, true, false, false, true),
			review_thread("PRRT_cv_t927", cards, 927U, false, true, false, false, true),
			review_thread("PRRT_cv_t1080", cards, 1080U, false, true, false, false, true),
			review_thread("PRRT_cv_t1176", cards, 1176U, true, false, false, false, false),
			review_thread("PRRT_cv_t1510", cards, 1510U, false, true, false, false, false),
			review_thread("PRRT_cv_e477", "src/adapters/qt/src/github_conversation_delegate.cpp", 477U, false, true, false, false, false),
			review_thread("PRRT_cv_m419", "src/adapters/qt/src/github_conversation_model.cpp", 419U, false, true, false, false, false),
			review_thread("PRRT_cv_n571", panel, 571U, false, true, false, false, false),
			review_thread("PRRT_cv_n826", panel, 826U, false, false, false, false, true),
			review_thread("PRRT_cv_g282", map, 282U, false, true, false, false, true),
			review_thread("PRRT_cv_g469", map, 469U, false, true, false, false, false),
			review_thread("PRRT_cv_g711", map, 711U, true, false, false, false, true),
			review_thread("PRRT_cv_w288", "src/adapters/qt/src/workbench_drawer.cpp", 288U, true, false, false, false, false),
			review_thread("PRRT_cv_p168", "src/application/src/github_projection_mapping.cpp", 168U, false, false, false, false, true),
			review_thread("PRRT_cv_p312", "src/application/src/github_projection_mapping.cpp", 312U, true, false, false, false, false),
			review_thread("PRRT_cv_q44", "src/core/src/private_thread_lineage.cpp", 44U, true, false, false, false, false),
			review_thread("PRRT_cv_s438", "tests/adapters_qt/github_thread_map_tests.cpp", 438U, false, true, false, false, true),
			review_thread("PRRT_bt_lint1", cards, 500U, false, false, true, true, false),
			review_thread("PRRT_bt_cov1", map, 350U, false, false, true, true, false),
			review_thread("PRRT_bt_lint2", cards, 1300U, true, false, true, true, false),
			review_thread("PRRT_bt_mixed1", panel, 700U, false, false, true, false, false),
			review_thread("PRRT_bt_ghost1", cards, 800U, false, false, true, false, false),
		};
		model.push_back(modelled{ .Item = { .Id = "IC_bt_1", .Kind = timeline_item_kind::pull_request_comment, .Author = "jiayin", .CreatedAt = "2026-11-05T10:00:00Z", .Unread = true } });
		model.push_back(modelled{ .Item      = { .Id = "IC_bt_2", .Kind = timeline_item_kind::pull_request_comment, .Author = "fixture-lint[bot]", .CreatedAt = "2026-11-05T11:00:00Z", .Bot = true },
								  .BotsAlone = true });
		for (auto& entry : model) {
			const auto& id         = entry.Item.Id;
			entry.Labelled         = id == "PRRT_cv_t430" || id == "PRRT_cv_t667" || id == "PRRT_bt_lint1" || id == "IC_bt_1";
			entry.Found            = id == "PRRT_cv_t667" || id == "PRRT_cv_g282" || id == "PRRT_bt_cov1" || id == "IC_bt_2";
			entry.RepliesToYou     = id == "PRRT_cv_t656" || id == "PRRT_cv_t927" || id == "PRRT_cv_g282";
			entry.Item.RepliesToMe = entry.RepliesToYou;
		}
		const auto mine = [&model](std::string aId, std::string aPath, const std::uint32_t aLine, const bool aLocal, const bool aLabelled, const bool aFound) {
			model.push_back(modelled{ .Item = note(std::move(aId), std::move(aPath), aLine), .Mine = true, .Local = aLocal, .Labelled = aLabelled, .Found = aFound });
		};
		mine("draft:saved:1", cards, 120U, false, true, true);
		mine("draft:saved:2", "src/core/src/discuss_listing.cpp", 9U, false, false, false);
		mine("draft:saved:3", cards, 656U, false, false, true);
		mine("local:4", map, 300U, true, true, false);
		mine("local:5", "", 0U, true, false, true);
		return model;
	}

	/// What Cards lists: its comment rows, the comments its closed folds
	/// hold, and its notes.
	[[nodiscard]] auto cards_listed(const conversation_timeline& aTimeline) -> std::set<std::string>
	{
		auto listed = std::set<std::string>{ };
		for (const auto& row : aTimeline.Rows) {
			if (row.Kind == timeline_row_kind::comment || row.Kind == timeline_row_kind::note) {
				listed.insert(row.Id);
			} else if ((row.Kind == timeline_row_kind::file || row.Kind == timeline_row_kind::bots) && !row.Open) {
				listed.insert(row.Members.begin(), row.Members.end());
			}
		}
		return listed;
	}

	void test_both_layouts_list_the_same()
	{
		const auto model  = bot_threads_v1();
		auto       combos = 0;
		for (auto bits = 0U; bits < 128U; ++bits) {
			for (const auto show : { discuss_show::all, discuss_show::published, discuss_show::draft, discuss_show::local }) {
				for (const auto& file : { std::optional<std::string>{ }, std::optional<std::string>{ std::string{ } } }) {
					const auto threadsYoureIn = (bits & 8U) != 0U;
					const auto repliesToYou   = (bits & 16U) != 0U;
					const auto listing        = discuss_listing{ .OnlyNew      = (bits & 1U) != 0U,
																 .HideResolved = (bits & 2U) != 0U,
																 .HideBots     = (bits & 4U) != 0U,
																 .Within       = threadsYoureIn || repliesToYou,
																 .Label        = (bits & 32U) != 0U,
																 .Finding      = (bits & 64U) != 0U,
																 .Show         = show,
																 .File         = file };
					const auto factsOf        = [&](const modelled& aEntry) {
						return discuss_listed{ .Path      = aEntry.Item.Path,
											   .Mine      = aEntry.Mine,
											   .Local     = aEntry.Local,
											   .Unread    = aEntry.Item.Unread,
											   .Resolved  = aEntry.Item.Resolved,
											   .BotsAlone = aEntry.BotsAlone,
											   .Within    = (!threadsYoureIn || aEntry.PostedIn) && (!repliesToYou || aEntry.RepliesToYou),
											   .Labelled  = aEntry.Labelled,
											   .Found     = aEntry.Found };
					};
					// Tree: the rule over every conversation.
					auto tree = std::set<std::string>{ };
					for (const auto& entry : model) {
						if (discuss_lists(factsOf(entry), listing)) {
							tree.insert(entry.Item.Id);
						}
					}
					// Cards, as the window composes it: the bar's toggles as the
					// timeline's filters, what Find, Label and Show leave as its
					// list, and the notes the rule lists.
					const auto narrowing = listing.Finding || listing.Label || listing.Show != discuss_show::all;
					auto       found     = std::set<std::string>{ };
					auto       items     = std::vector<timeline_item>{ };
					for (const auto& entry : model) {
						if (discuss_lists(factsOf(entry), discuss_listing{ .Label = listing.Label, .Finding = listing.Finding, .Show = listing.Show })) {
							found.insert(entry.Item.Id);
						}
						if (!entry.Mine || discuss_lists(factsOf(entry), listing)) {
							items.push_back(entry.Item);
						}
					}
					const auto filters = timeline_filters{ .UnreadOnly     = listing.OnlyNew,
														   .UnresolvedOnly = listing.HideResolved,
														   .RepliesToMe    = repliesToYou,
														   .Mine           = threadsYoureIn,
														   .Listed         = narrowing ? std::optional{ found } : std::nullopt,
														   .Files          = true,
														   .FoldResolved   = true,
														   .FoldBots       = listing.HideBots,
														   .NotOnAFile     = file.has_value() && file->empty() };
					const auto cards   = cards_listed(arrange_conversation_timeline(items, filters));
					auto       same    = std::ranges::includes(cards, tree);
					for (const auto& id : cards) {
						const auto entry = std::ranges::find(model, id, [](const modelled& aEntry) { return aEntry.Item.Id; });
						same             = same && (tree.contains(id) || (listing.HideBots && entry != model.end() && entry->BotsAlone));
					}
					if (!same) {
						std::cerr << "  combination " << bits << " show " << static_cast<int>(show) << " file " << (file.has_value() ? "not on a file" : "every file") << ": tree " << tree.size() << ", cards "
								  << cards.size() << '\n';
					}
					expect(same, "Tree and Cards list the same conversations, save the bot runs Cards folds");
					++combos;
				}
			}
		}
		expect(combos == 1024, "every combination of the bar's filters was compared");
	}
}

auto main() -> int
{
	test_the_rule();
	test_notes_in_their_files_place();
	test_both_layouts_list_the_same();
	if (Failures != 0) {
		return EXIT_FAILURE;
	}
	std::cout << "DISCUSS_LISTING_OK\n";
	return EXIT_SUCCESS;
}
