#include "bpr/core/discuss_tree.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <ranges>
#include <utility>
#include <vector>

namespace bpr::core {
	namespace {
		/// The replies of every post, in posting order.
		[[nodiscard]] auto replies_of(const std::vector<discuss_tree_post>& aPosts) -> std::vector<std::vector<std::size_t>>
		{
			auto replies = std::vector<std::vector<std::size_t>>(aPosts.size());
			for (std::size_t post = 1U; post < aPosts.size(); ++post) {
				replies[*discuss_tree_parent(aPosts, post)].push_back(post);
			}
			return replies;
		}

		/// The run rule over precomputed replies.
		[[nodiscard]] auto leaves_of(const std::vector<std::vector<std::size_t>>& aReplies, const std::size_t aPost) -> std::vector<std::size_t>
		{
			if (aReplies[aPost].size() != 1U) {
				return aReplies[aPost];
			}
			auto leaves = std::vector<std::size_t>{ };
			for (auto post = aReplies[aPost].front();; post = aReplies[post].front()) {
				leaves.push_back(post);
				if (aReplies[post].size() != 1U) {
					return leaves;
				}
			}
		}

		/// One line still to lay out: a post, how far in, the rails that run
		/// on past its branch (`Outer`), the piece of the rail it hangs from
		/// (`Hang`) and that rail's straight part beside its branch when a
		/// later leaf follows (`Below`). `Inside` is a post inside a run: its
		/// one reply is the rail's next leaf, so it has no rail of its own.
		struct pending_line
		{
			std::size_t                      Post   = 0U;
			std::size_t                      Column = 0U;
			std::vector<discuss_rail_cell>   Outer;
			std::optional<discuss_rail_cell> Hang;
			std::optional<discuss_rail_cell> Below;
			bool                             Inside = false;
		};

		struct shaper
		{
			const std::vector<discuss_tree_post>& Posts;
			const discuss_tree_options&           Options;
			std::vector<std::vector<std::size_t>> Replies;
			std::vector<bool>                     OnBranch;
			std::vector<discuss_tree_line>        Lines;

			/// Lays out the tree from the first comment down. An explicit
			/// stack: a hostile depth costs memory, never the call stack.
			void run()
			{
				auto stack = std::vector<pending_line>{ pending_line{ } };
				auto next  = std::vector<pending_line>{ };
				while (!stack.empty()) {
					auto item = std::move(stack.back());
					stack.pop_back();
					next.clear();
					emit(item, next);
					for (auto& child : next | std::views::reverse) {
						stack.push_back(std::move(child));
					}
				}
			}

			/// A post's line, and the lines under it still to lay out, in
			/// reading order, into \p aNext.
			void emit(pending_line& aItem, std::vector<pending_line>& aNext)
			{
				const auto post = aItem.Post;
				auto       line = discuss_tree_line{ .Post = post, .Column = aItem.Column, .Ring = OnBranch[post], .Cells = aItem.Outer };
				if (aItem.Hang.has_value()) {
					line.Cells.push_back(*aItem.Hang);
				}
				const auto shown = !aItem.Inside && !Replies[post].empty();
				if (!shown) {
					Lines.push_back(std::move(line));
					return;
				}
				auto inner = std::move(aItem.Outer);
				if (aItem.Below.has_value()) {
					inner.push_back(*aItem.Below);
				}
				// Owner amendment, 2026-12-09: a closed thread shows it has
				// replies, by the stub a folded post leaves.
				const auto closed = post == 0U && !Options.Open;
				if (closed || (Options.Folded.contains(post) && (post != 0U || Options.RootFolds))) {
					// Owner, 2026-12-09: "I think clicking rail to replies
					// should also expand them." The rail to the stub is pressable.
					line.Stem   = true;
					line.Folds  = true;
					line.Folded = true;
					Lines.push_back(std::move(line));
					const auto [hidden, unread] = discuss_tree_descendants(Posts, post);
					auto stub                   = discuss_tree_line{ .Kind = discuss_tree_line_kind::folded_replies, .Post = post, .Column = aItem.Column + 1U, .Hidden = hidden, .HiddenUnread = unread, .Cells = std::move(inner) };
					stub.Cells.push_back(discuss_rail_cell{ .Rail = post, .Column = aItem.Column, .Piece = discuss_rail_piece::elbow, .Stub = true });
					Lines.push_back(std::move(stub));
					return;
				}
				const auto leaves = leaves_of(Replies, post);
				auto       lit    = std::optional<std::size_t>{ };
				for (std::size_t at = 0U; at < leaves.size(); ++at) {
					if (OnBranch[leaves[at]]) {
						lit = at;
					}
				}
				line.Stem    = true;
				line.Folds   = true;
				line.StemLit = lit.has_value();
				Lines.push_back(std::move(line));
				const auto run = Replies[post].size() == 1U;
				for (std::size_t at = 0U; at < leaves.size(); ++at) {
					const auto last    = at + 1U == leaves.size();
					const auto passing = lit.has_value() && at < *lit;
					aNext.push_back(pending_line{
						.Post   = leaves[at],
						.Column = aItem.Column + 1U,
						.Outer  = inner,
						.Hang   = discuss_rail_cell{
							.Rail        = post,
							.Column      = aItem.Column,
							.Piece       = last ? discuss_rail_piece::elbow : discuss_rail_piece::tee,
							.StraightLit = !last && passing,
							.ElbowLit    = OnBranch[leaves[at]],
						},
						.Below  = last ? std::nullopt : std::optional{ discuss_rail_cell{ .Rail = post, .Column = aItem.Column, .Piece = discuss_rail_piece::pass, .StraightLit = passing } },
						.Inside = run && !last,
					});
				}
			}
		};
	}

	auto discuss_tree_parent(const std::vector<discuss_tree_post>& aPosts, const std::size_t aPost) -> std::optional<std::size_t>
	{
		if (aPost == 0U || aPost >= aPosts.size()) {
			return std::nullopt;
		}
		const auto parent = aPosts[aPost].Parent;
		return parent.has_value() && *parent < aPost ? *parent : 0U;
	}

	auto discuss_tree_replies(const std::vector<discuss_tree_post>& aPosts, const std::size_t aPost) -> std::vector<std::size_t>
	{
		auto replies = std::vector<std::size_t>{ };
		for (std::size_t post = aPost + 1U; post < aPosts.size(); ++post) {
			if (discuss_tree_parent(aPosts, post) == aPost) {
				replies.push_back(post);
			}
		}
		return replies;
	}

	auto discuss_rail_leaves(const std::vector<discuss_tree_post>& aPosts, const std::size_t aPost) -> std::vector<std::size_t>
	{
		if (aPost >= aPosts.size()) {
			return { };
		}
		return leaves_of(replies_of(aPosts), aPost);
	}

	auto discuss_tree_branch(const std::vector<discuss_tree_post>& aPosts, const std::size_t aPost) -> std::vector<std::size_t>
	{
		auto branch = std::vector<std::size_t>{ };
		if (aPost >= aPosts.size()) {
			return branch;
		}
		for (auto post = std::optional{ aPost }; post.has_value(); post = discuss_tree_parent(aPosts, *post)) {
			branch.push_back(*post);
		}
		return branch;
	}

	auto discuss_tree_descendants(const std::vector<discuss_tree_post>& aPosts, const std::size_t aPost) -> std::pair<std::size_t, std::size_t>
	{
		// A parent always comes earlier, so one pass in posting order finds
		// every post under this one.
		auto under  = std::vector<bool>(aPosts.size(), false);
		auto count  = std::size_t{ 0U };
		auto unread = std::size_t{ 0U };
		if (aPost < aPosts.size()) {
			under[aPost] = true;
		}
		for (std::size_t post = aPost + 1U; post < aPosts.size(); ++post) {
			if (under[*discuss_tree_parent(aPosts, post)]) {
				under[post] = true;
				++count;
				unread += aPosts[post].Unread ? 1U : 0U;
			}
		}
		return { count, unread };
	}

	auto step_discuss_cursor(const std::vector<discuss_cursor_line>& aLines, const std::optional<std::size_t> aAt, const discuss_cursor_key aKey) -> discuss_cursor_step
	{
		auto step = discuss_cursor_step{ };
		if (aLines.empty()) {
			return step;
		}
		const auto last = aLines.size() - 1U;
		if (!aAt.has_value() || *aAt > last) {
			// Nowhere yet: the first line, or the last going up.
			step.Line = aKey == discuss_cursor_key::up || aKey == discuss_cursor_key::end ? last : 0U;
			return step;
		}
		const auto  at   = *aAt;
		const auto& here = aLines[at];
		switch (aKey) {
		case discuss_cursor_key::up:
			step.Line = at == 0U ? 0U : at - 1U;
			break;
		case discuss_cursor_key::down:
			step.Line = std::min(at + 1U, last);
			break;
		case discuss_cursor_key::home:
			step.Line = 0U;
			break;
		case discuss_cursor_key::end:
			step.Line = last;
			break;
		case discuss_cursor_key::left:
			if (here.Parent.has_value()) {
				// The post answered: the nearest line above in the same
				// thread that holds it.
				for (auto above = at; above-- > 0U;) {
					if (aLines[above].Thread != here.Thread) {
						break;
					}
					if (aLines[above].Post == *here.Parent) {
						step.Line = above;
						return step;
					}
				}
				step.Line = at;
			} else {
				step.Line  = at;
				step.Close = here.Open && here.Replies;
			}
			break;
		case discuss_cursor_key::toggle: {
			// The thread's first line says whether it is open; every post of
			// an open thread is a line under it.
			auto first = at;
			while (first > 0U && aLines[first - 1U].Thread == here.Thread) {
				--first;
			}
			step.Line  = first;
			step.Close = aLines[first].Open;
			step.Open  = !aLines[first].Open;
			break;
		}
		case discuss_cursor_key::right:
			step.Line = at;
			if (!here.Parent.has_value() && !here.Open && here.Replies) {
				step.Open = true;
			} else if (at < last && aLines[at + 1U].Thread == here.Thread && aLines[at + 1U].Parent == std::optional{ here.Post }) {
				step.Line = at + 1U;
			}
			break;
		}
		return step;
	}

	auto shape_discuss_tree(const std::vector<discuss_tree_post>& aPosts, const discuss_tree_options& aOptions) -> std::vector<discuss_tree_line>
	{
		if (aPosts.empty()) {
			return { };
		}
		auto shape = shaper{ .Posts = aPosts, .Options = aOptions, .Replies = replies_of(aPosts), .OnBranch = std::vector<bool>(aPosts.size(), false), .Lines = { } };
		if (aOptions.Lit.has_value()) {
			for (const auto post : discuss_tree_branch(aPosts, *aOptions.Lit)) {
				shape.OnBranch[post] = true;
			}
		}
		shape.run();
		return std::move(shape.Lines);
	}
}
