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
				const auto shown = !aItem.Inside && !Replies[post].empty() && (post != 0U || Options.Open);
				if (!shown) {
					Lines.push_back(std::move(line));
					return;
				}
				auto inner = std::move(aItem.Outer);
				if (aItem.Below.has_value()) {
					inner.push_back(*aItem.Below);
				}
				if (Options.Folded.contains(post) && (post != 0U || Options.RootFolds)) {
					line.Stem   = true;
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
