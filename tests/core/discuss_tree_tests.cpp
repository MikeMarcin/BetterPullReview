#include "bpr/core/discuss_tree.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr::core;

	auto failures = 0;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAIL: " << aMessage << '\n';
			++failures;
		}
	}

	/// The 26-post thread at line 667 of bot-threads-v1, as the mockup
	/// (`docs/design/discuss-tree-rails-v1`) draws it, by the mockup's
	/// one-based ids: id N is index N - 1.
	[[nodiscard]] auto thread_667() -> std::vector<discuss_tree_post>
	{
		constexpr int parents[] = { 0, 1, 2, 1, 3, 5, 6, 7, 4, 9, 1, 11, 8, 13, 10, 12, 16, 17, 18, 16, 19, 20, 15, 23, 24, 22 };
		constexpr int unread[]  = { 19, 21, 22, 23, 24, 25, 26 };
		auto          posts     = std::vector<discuss_tree_post>{ };
		for (const auto parent : parents) {
			posts.push_back(discuss_tree_post{ .Parent = parent == 0 ? std::nullopt : std::optional<std::size_t>{ static_cast<std::size_t>(parent - 1) } });
		}
		for (const auto id : unread) {
			posts[static_cast<std::size_t>(id - 1)].Unread = true;
		}
		return posts;
	}

	[[nodiscard]] constexpr auto id(const std::size_t aIndex) -> std::size_t
	{
		return aIndex + 1U;
	}

	[[nodiscard]] auto line_of(const std::vector<discuss_tree_line>& aLines, const std::size_t aId) -> const discuss_tree_line*
	{
		for (const auto& line : aLines) {
			if (line.Kind == discuss_tree_line_kind::post && id(line.Post) == aId) {
				return &line;
			}
		}
		return nullptr;
	}

	[[nodiscard]] auto cell_of(const discuss_tree_line& aLine, const std::size_t aRailId) -> const discuss_rail_cell*
	{
		for (const auto& cell : aLine.Cells) {
			if (id(cell.Rail) == aRailId) {
				return &cell;
			}
		}
		return nullptr;
	}

	/// A post's replies hang as leaves off its rail; a straight run hangs
	/// off the rail of the post it started from, one step in.
	void test_leaves_and_runs()
	{
		const auto posts = thread_667();
		expect(discuss_rail_leaves(posts, 0U) == std::vector<std::size_t>{ 1U, 3U, 10U }, "the first comment's three replies are its leaves");
		expect(discuss_rail_leaves(posts, 1U) == std::vector<std::size_t>{ 2U, 4U, 5U, 6U, 7U, 12U, 13U }, "author-two's straight run hangs off author-two's rail");
		expect(discuss_rail_leaves(posts, 10U) == std::vector<std::size_t>{ 11U, 15U }, "a run ends at the first post with two replies, which carries its own forks");
		expect(discuss_rail_leaves(posts, 15U) == std::vector<std::size_t>{ 16U, 19U }, "that post's two replies are its leaves");
		expect(discuss_rail_leaves(posts, 13U).empty(), "a post nobody answered has no leaves");

		const auto lines   = shape_discuss_tree(posts, { });
		auto       order   = std::vector<std::size_t>{ };
		auto       columns = std::vector<std::size_t>{ };
		for (const auto& line : lines) {
			order.push_back(id(line.Post));
			columns.push_back(line.Column);
		}
		expect(order == std::vector<std::size_t>{ 1, 2, 3, 5, 6, 7, 8, 13, 14, 4, 9, 10, 15, 23, 24, 25, 11, 12, 16, 17, 18, 19, 21, 20, 22, 26 }, "every post is one line, each branch read through");
		expect(columns == std::vector<std::size_t>{ 0, 1, 2, 2, 2, 2, 2, 2, 2, 1, 2, 2, 2, 2, 2, 2, 1, 2, 2, 3, 4, 4, 4, 3, 4, 4 }, "a run steps in once, not once per reply");
		const auto* const three = line_of(lines, 3U);
		expect(three != nullptr && three->Cells.size() == 2U && id(three->Cells.back().Rail) == 2U && three->Cells.back().Piece == discuss_rail_piece::tee,
			   "observer-three hangs off author-two's rail, which goes on below it");
		expect(id(three->Cells.front().Rail) == 1U && three->Cells.front().Piece == discuss_rail_piece::pass, "beside the first comment's rail, which passes");
		const auto* const fourteen = line_of(lines, 14U);
		expect(fourteen != nullptr && fourteen->Cells.back().Piece == discuss_rail_piece::elbow, "the run's last post ends its rail in an elbow");
		const auto* const eleven = line_of(lines, 11U);
		expect(eleven != nullptr && eleven->Cells.size() == 1U && eleven->Cells.front().Piece == discuss_rail_piece::elbow, "the first comment's last reply ends its rail");
		const auto* const seventeen = line_of(lines, 17U);
		expect(seventeen != nullptr && seventeen->Cells.size() == 1U && id(seventeen->Cells.front().Rail) == 16U, "the rail of a finished branch does not run on past it");
		expect(line_of(lines, 1U)->Stem && line_of(lines, 1U)->Folds, "the first comment's rail starts under its avatar");
		expect(!line_of(lines, 3U)->Stem && !line_of(lines, 3U)->Folds, "a post inside a run carries no rail of its own");
		expect(line_of(lines, 16U)->Stem && line_of(lines, 16U)->Folds, "the run's last post carries its own forks");
	}

	/// Hovering a post lights its branch back to the first comment; a
	/// sibling it only passes keeps its grey elbow.
	void test_lit_branch()
	{
		const auto lines = shape_discuss_tree(thread_667(), discuss_tree_options{ .Lit = 21U });
		auto       rings = std::vector<std::size_t>{ };
		for (const auto& line : lines) {
			if (line.Ring) {
				rings.push_back(id(line.Post));
			}
		}
		expect(rings == std::vector<std::size_t>{ 1, 11, 12, 16, 20, 22 }, "every post on the branch is ringed, and no other");
		expect(line_of(lines, 1U)->StemLit && line_of(lines, 11U)->StemLit && line_of(lines, 16U)->StemLit && line_of(lines, 20U)->StemLit, "the branch's stems are lit");
		expect(!line_of(lines, 2U)->StemLit && !line_of(lines, 4U)->StemLit, "a passed branch's stem is not");
		const auto* const passed = cell_of(*line_of(lines, 2U), 1U);
		expect(passed->StraightLit && !passed->ElbowLit, "passing author-two, the first comment's rail is lit and author-two's elbow is grey");
		expect(cell_of(*line_of(lines, 9U), 1U)->StraightLit, "the rail is lit beside the whole of a passed branch");
		const auto* const reached = cell_of(*line_of(lines, 11U), 1U);
		expect(reached->Piece == discuss_rail_piece::elbow && reached->ElbowLit, "the elbow into the branch is lit");
		const auto* const run = cell_of(*line_of(lines, 12U), 11U);
		expect(run->StraightLit && run->ElbowLit, "inside a run on the branch both the rail and the elbow are lit");
		const auto* const sibling = cell_of(*line_of(lines, 17U), 16U);
		expect(sibling->StraightLit && !sibling->ElbowLit, "observer-three's sibling branch keeps its grey elbow");
		expect(cell_of(*line_of(lines, 21U), 16U)->StraightLit, "and the rail is lit beside it");
		const auto* const ends = cell_of(*line_of(lines, 22U), 20U);
		expect(ends->Piece == discuss_rail_piece::tee && ends->ElbowLit && !ends->StraightLit, "at the lit post the rail below it stays grey");
		expect(!cell_of(*line_of(lines, 26U), 20U)->ElbowLit, "and its later sibling is not lit");
		expect(shape_discuss_tree(thread_667(), { }) == shape_discuss_tree(thread_667(), { }), "equal inputs give equal lines");
		for (const auto& line : shape_discuss_tree(thread_667(), { })) {
			for (const auto& cell : line.Cells) {
				expect(!cell.StraightLit && !cell.ElbowLit, "with nothing hovered nothing is lit");
			}
		}
	}

	/// Clicking a rail folds its post: it stays, and one elbow down from
	/// its rail says how many replies it holds and how many are new.
	void test_folding()
	{
		const auto        posts  = thread_667();
		const auto        lines  = shape_discuss_tree(posts, discuss_tree_options{ .Folded = { 15U } });
		const auto* const folded = line_of(lines, 16U);
		expect(folded != nullptr && folded->Folded && folded->Stem && folded->Folds,
			   "the folded post keeps its rail to the stub, and a press on it unfolds (owner, 2026-12-09)");
		expect(line_of(lines, 17U) == nullptr && line_of(lines, 26U) == nullptr, "its replies are hidden");
		const auto stub = std::find_if(lines.begin(), lines.end(), [](const discuss_tree_line& aLine) { return aLine.Kind == discuss_tree_line_kind::folded_replies; });
		expect(stub != lines.end() && id(stub->Post) == 16U && stub->Hidden == 7U && stub->HiddenUnread == 4U, "the stub says 7 replies, 4 new");
		expect(stub->Column == 3U && stub->Cells.back().Piece == discuss_rail_piece::elbow && stub->Cells.back().Stub, "it hangs one elbow down from the folded post's rail");
		expect(stub + 1 == lines.end(), "nothing follows the last branch's stub");
		expect(line_of(lines, 11U)->Folds && !line_of(lines, 12U)->Folds, "the run above it still folds by the rail of the post it started from");

		const auto inside = shape_discuss_tree(posts, discuss_tree_options{ .Folded = { 2U } });
		expect(inside == shape_discuss_tree(posts, { }), "a post inside a run has no rail, so it cannot fold");

		const auto tree = shape_discuss_tree(posts, discuss_tree_options{ .Folded = { 0U }, .RootFolds = false });
		expect(tree.size() == 26U, "in Tree the first comment never folds: its rail closes the thread");
		const auto cards = shape_discuss_tree(posts, discuss_tree_options{ .Folded = { 0U } });
		expect(cards.size() == 2U && cards[1].Hidden == 25U && cards[1].HiddenUnread == 7U, "in Cards the first comment folds to its stub");

		const auto closed = shape_discuss_tree(posts, discuss_tree_options{ .Open = false });
		// Owner amendment, 2026-12-09: "There's absolutely no indication this
		// thread has children". A closed thread keeps its stub.
		expect(closed.size() == 2U && closed[0].Stem && closed[0].Folded && closed[0].Cells.empty(), "a closed thread is its first comment's line, its rail down to");
		expect(closed[1].Kind == discuss_tree_line_kind::folded_replies && closed[1].Post == 0U && closed[1].Hidden == 25U && closed[1].HiddenUnread == 7U,
			   "the stub that says how many replies it holds");
		expect(closed[1].Cells.size() == 1U && closed[1].Cells[0].Stub && closed[1].Cells[0].Rail == 0U, "and the rail to the stub is the stub's, a press there unfolds");
		const auto alone = shape_discuss_tree(std::vector<discuss_tree_post>{ { } }, discuss_tree_options{ .Open = false });
		expect(alone.size() == 1U && !alone.front().Stem, "a thread of one post has no stub");
	}

	/// Owner amendment, 2026-12-09: "Arrow keys in cards view seem to only
	/// navigate between threads." The keys move post by post.
	void test_cursor()
	{
		// Thread 0 open: 0, 1 (answers 0), 2 (answers 1), 3 (answers 0);
		// thread 1 closed with replies; thread 2 a single post.
		const auto lines = std::vector<discuss_cursor_line>{
			{ .Thread = 0U, .Post = 0U, .Open = true, .Replies = true },
			{ .Thread = 0U, .Post = 1U, .Parent = 0U },
			{ .Thread = 0U, .Post = 2U, .Parent = 1U },
			{ .Thread = 0U, .Post = 3U, .Parent = 0U },
			{ .Thread = 1U, .Post = 0U, .Open = false, .Replies = true },
			{ .Thread = 2U, .Post = 0U },
		};
		expect(step_discuss_cursor(lines, std::nullopt, discuss_cursor_key::down).Line == 0U, "from nowhere, down is the first line");
		expect(step_discuss_cursor(lines, std::nullopt, discuss_cursor_key::up).Line == 5U, "and up the last");
		expect(step_discuss_cursor(lines, 0U, discuss_cursor_key::down).Line == 1U, "down goes into an open thread, post by post");
		expect(step_discuss_cursor(lines, 3U, discuss_cursor_key::down).Line == 4U, "and on to the next thread");
		expect(step_discuss_cursor(lines, 4U, discuss_cursor_key::down).Line == 5U, "a closed thread is one line");
		expect(step_discuss_cursor(lines, 5U, discuss_cursor_key::down).Line == 5U && step_discuss_cursor(lines, 0U, discuss_cursor_key::up).Line == 0U, "the ends hold");
		expect(step_discuss_cursor(lines, 2U, discuss_cursor_key::left).Line == 1U, "left goes to the post answered");
		expect(step_discuss_cursor(lines, 3U, discuss_cursor_key::left).Line == 0U, "past the posts between");
		expect(step_discuss_cursor(lines, 0U, discuss_cursor_key::left) == discuss_cursor_step{ .Line = 0U, .Close = true }, "left on an open first post closes it");
		expect(step_discuss_cursor(lines, 4U, discuss_cursor_key::right) == discuss_cursor_step{ .Line = 4U, .Open = true }, "right on a closed one opens it");
		expect(step_discuss_cursor(lines, 1U, discuss_cursor_key::right).Line == 2U, "right goes to the first reply");
		expect(step_discuss_cursor(lines, 2U, discuss_cursor_key::right).Line == 2U, "and stays on a post with none");
		expect(step_discuss_cursor(lines, 5U, discuss_cursor_key::right) == discuss_cursor_step{ .Line = 5U }, "a single post neither opens nor moves");
		expect(step_discuss_cursor(lines, 3U, discuss_cursor_key::home).Line == 0U && step_discuss_cursor(lines, 0U, discuss_cursor_key::end).Line == 5U, "Home and End");
		expect(step_discuss_cursor({ }, 0U, discuss_cursor_key::down) == discuss_cursor_step{ }, "no lines, nowhere");
		// Owner, 2026-12-09: "I would expect space twice to toggle open and
		// close". Space closes the open thread from any of its posts, the
		// cursor on its first line, and opens a closed one.
		expect(step_discuss_cursor(lines, 2U, discuss_cursor_key::toggle) == discuss_cursor_step{ .Line = 0U, .Close = true }, "Space in an open thread closes it");
		expect(step_discuss_cursor(lines, 0U, discuss_cursor_key::toggle) == discuss_cursor_step{ .Line = 0U, .Close = true }, "and on its first post");
		expect(step_discuss_cursor(lines, 4U, discuss_cursor_key::toggle) == discuss_cursor_step{ .Line = 4U, .Open = true }, "Space on a closed thread opens it");
		expect(step_discuss_cursor(lines, 5U, discuss_cursor_key::toggle) == discuss_cursor_step{ .Line = 5U, .Open = true }, "a single post opens too: its card shows Reply");
		// Twice is back where it began, every time.
		const auto closed = std::vector<discuss_cursor_line>{ { .Thread = 0U, .Post = 0U, .Open = false, .Replies = true }, lines[4], lines[5] };
		const auto first  = step_discuss_cursor(closed, 0U, discuss_cursor_key::toggle);
		expect(first.Open && first.Line == 0U && step_discuss_cursor(lines, first.Line, discuss_cursor_key::toggle).Close, "Space twice opens and closes");
	}

	/// The tree reads posts as GitHub gives them.
	void test_parents()
	{
		const auto posts = std::vector<discuss_tree_post>{ { }, { .Parent = 0U }, { .Parent = 7U }, { .Parent = 2U } };
		expect(discuss_tree_parent(posts, 2U) == 0U, "a post whose parent is not earlier answers the first");
		expect(discuss_tree_parent(posts, 0U) == std::nullopt && discuss_tree_parent(posts, 9U) == std::nullopt, "the first and an absent post answer nothing");
		expect(discuss_tree_branch(posts, 3U) == std::vector<std::size_t>{ 3U, 2U, 0U }, "the branch runs back to the first comment");
		expect(discuss_tree_replies(posts, 0U) == std::vector<std::size_t>{ 1U, 2U }, "replies are in posting order");
		expect(shape_discuss_tree({ }, { }).empty(), "no posts, no lines");
		const auto flat = shape_discuss_tree(std::vector<discuss_tree_post>{ { }, { .Parent = 0U }, { .Parent = 0U } }, { });
		expect(flat.size() == 3U && flat[1].Column == 1U && flat[2].Column == 1U && flat[1].Cells.front().Piece == discuss_rail_piece::tee,
			   "a GitHub thread's replies all hang off the first comment's rail");
	}

	/// A hostile depth costs memory, never the call stack: twenty thousand
	/// forks, each one step further in.
	void test_hostile_depth()
	{
		auto posts = std::vector<discuss_tree_post>{ { } };
		auto fork  = std::size_t{ 0U };
		for (std::size_t step = 0U; step < 20'000U; ++step) {
			posts.push_back({ .Parent = fork });
			posts.push_back({ .Parent = fork });
			fork = posts.size() - 1U;
		}
		const auto lines = shape_discuss_tree(posts, { });
		expect(lines.size() == posts.size(), "every post of a twenty-thousand-deep tree has its line");
		expect(lines.back().Column == 20'000U, "the deepest post is twenty thousand steps in");
	}
}

auto main() -> int
{
	test_leaves_and_runs();
	test_lit_branch();
	test_folding();
	test_parents();
	test_cursor();
	test_hostile_depth();
	if (failures != 0) {
		return EXIT_FAILURE;
	}
	std::cout << "DISCUSS_TREE_OK\n";
	return EXIT_SUCCESS;
}
