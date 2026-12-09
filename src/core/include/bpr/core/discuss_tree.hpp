#ifndef BPR_CORE_DISCUSS_TREE_HPP
#define BPR_CORE_DISCUSS_TREE_HPP

/// \file
/// \brief RFC-BPR-0146 ([[BPR-2576]]), owner amendment 2026-12-08. A
/// conversation drawn as a tree on rails, in both of Discuss's layouts.
///
/// \details The owner, 2026-12-08, with Reddit beside the mockup
/// (`docs/design/discuss-tree-rails-v1`): a post's replies hang as leaves off
/// its rail; a straight run of replies hangs as leaves off the rail of the
/// post it started from, one step in rather than one per reply, and the
/// run's last post carries its own forks. Clicking a rail folds the post it
/// comes from: the post stays, and one elbow down from its rail says how many
/// replies it holds. Hovering a post lights its branch back to the first
/// comment as one line; a sibling the branch only passes keeps its grey
/// elbow.
///
/// This decides the shape: which line each post is on, how far in, which
/// rails cross each line and in what piece, what is lit, and what a fold
/// leaves. Tree (one line per post) and Cards (each post in full) draw the
/// same lines; only their sizes differ, which the adapter owns.
///
/// Pure: equal inputs give equal lines.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <utility>
#include <vector>

namespace bpr::core {
	/// \brief One post of a conversation, by its place in posting order.
	struct discuss_tree_post
	{
		/// The post it answers, by index. The first post (index 0) has none;
		/// a later post with none, or with a parent that is not earlier in
		/// the conversation, answers the first.
		std::optional<std::size_t> Parent;
		/// Newer than what the reader has read.
		bool Unread = false;

		auto operator==(const discuss_tree_post&) const -> bool = default;
	};

	/// \brief What is folded and open.
	struct discuss_tree_options
	{
		/// The conversation shows its replies. In Tree a closed thread is its
		/// first comment's line alone; Cards always shows them.
		bool Open = true;
		/// Posts folded by their rail, by index.
		std::set<std::size_t> Folded;
		/// The first comment may fold (Cards). In Tree its rail closes the
		/// thread instead, so a fold of it is ignored.
		bool RootFolds = true;
		/// The post whose branch is lit: under the pointer, or the current
		/// post while moving with the keys.
		std::optional<std::size_t> Lit;

		auto operator==(const discuss_tree_options&) const -> bool = default;
	};

	/// \brief The piece of a rail a line carries.
	enum class discuss_rail_piece : std::uint8_t {
		/// Straight down the whole line: a later leaf of the rail follows
		/// beneath this one's branch.
		pass,
		/// Straight down the whole line, with an elbow out to this line's
		/// post: a leaf that is not the rail's last.
		tee,
		/// Down to an elbow out to this line's post, and no further: the
		/// rail's last leaf.
		elbow,
	};

	/// \brief One rail crossing a line.
	struct discuss_rail_cell
	{
		/// The post the rail belongs to: the one a click on it folds.
		std::size_t Rail = 0U;
		/// How far in the rail's post is; the rail runs under its avatar.
		std::size_t        Column = 0U;
		discuss_rail_piece Piece  = discuss_rail_piece::pass;
		/// The straight part is on the lit branch (`pass` and `tee`).
		bool StraightLit = false;
		/// The elbow is on the lit branch (`tee` and `elbow`).
		bool ElbowLit = false;
		/// The elbow leads to a folded post's "N replies", which a click
		/// on the rail does not fold.
		bool Stub = false;

		auto operator==(const discuss_rail_cell&) const -> bool = default;
	};

	/// \brief What a line shows.
	enum class discuss_tree_line_kind : std::uint8_t {
		/// A post.
		post,
		/// A folded post's "N replies, N new", where its replies were.
		folded_replies,
	};

	/// \brief One line of the tree, in reading order.
	struct discuss_tree_line
	{
		discuss_tree_line_kind Kind = discuss_tree_line_kind::post;
		/// The post, or for `folded_replies` the post that is folded.
		std::size_t Post = 0U;
		/// How far in: 0 for the first comment, one step per rail.
		std::size_t Column = 0U;
		/// The post's own rail starts under its avatar and runs to the
		/// line's foot: it has leaves shown, or is folded with its stub.
		bool Stem = false;
		/// The stem is on the lit branch.
		bool StemLit = false;
		/// The post's rail can be clicked: it has leaves shown.
		bool Folds = false;
		/// The post is folded by its rail.
		bool Folded = false;
		/// The post is on the lit branch: its avatar is ringed.
		bool Ring = false;
		/// On `folded_replies`: how many replies the fold holds, and how
		/// many of them are new.
		std::size_t Hidden       = 0U;
		std::size_t HiddenUnread = 0U;
		/// The rails crossing the line, outermost first. The last is the one
		/// the line hangs from, when it hangs from one.
		std::vector<discuss_rail_cell> Cells;

		auto operator==(const discuss_tree_line&) const -> bool = default;
	};

	/// \brief The leaves a post's rail carries, in order.
	/// \details Two or more replies are its leaves. A lone reply and the
	/// straight run after it are all leaves of the same rail, ending at the
	/// first post that has no reply or more than one.
	[[nodiscard]] auto discuss_rail_leaves(const std::vector<discuss_tree_post>& aPosts, std::size_t aPost) -> std::vector<std::size_t>;

	/// \brief A post's replies, in posting order.
	[[nodiscard]] auto discuss_tree_replies(const std::vector<discuss_tree_post>& aPosts, std::size_t aPost) -> std::vector<std::size_t>;

	/// \brief The post a post answers, as the tree reads it: none for the
	/// first and for an index out of range.
	[[nodiscard]] auto discuss_tree_parent(const std::vector<discuss_tree_post>& aPosts, std::size_t aPost) -> std::optional<std::size_t>;

	/// \brief The branch from a post back to the first comment, the post
	/// first.
	[[nodiscard]] auto discuss_tree_branch(const std::vector<discuss_tree_post>& aPosts, std::size_t aPost) -> std::vector<std::size_t>;

	/// \brief How many posts answer a post, at any depth, and how many of
	/// those are new.
	[[nodiscard]] auto discuss_tree_descendants(const std::vector<discuss_tree_post>& aPosts, std::size_t aPost) -> std::pair<std::size_t, std::size_t>;

	/// \brief The lines a conversation draws as.
	[[nodiscard]] auto shape_discuss_tree(const std::vector<discuss_tree_post>& aPosts, const discuss_tree_options& aOptions) -> std::vector<discuss_tree_line>;
}

#endif
