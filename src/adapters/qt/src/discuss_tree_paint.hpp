#ifndef BPR_SRC_ADAPTERS_QT_SRC_DISCUSS_TREE_PAINT_HPP
#define BPR_SRC_ADAPTERS_QT_SRC_DISCUSS_TREE_PAINT_HPP

#include "bpr/core/discuss_tree.hpp"

#include <QColor>
#include <QRect>

#include <cstddef>
#include <optional>
#include <vector>

class QPainter;

/// \file
/// \brief RFC-BPR-0146 ([[BPR-2576]]), owner amendment 2026-12-08. The rails
/// of a conversation's tree, painted as the accepted mockup draws them
/// (`docs/design/discuss-tree-rails-v1`): 2px square-ended strokes, a stem
/// under a post's avatar, a straight rail beside every leaf but the last and
/// a quarter-circle elbow out to each leaf. The core decides the pieces
/// (`core::shape_discuss_tree`); this only draws them, at Tree's size or
/// Cards'.
namespace bpr::qt {
	struct note_colours;

	/// \brief One layout's tree measures, in logical pixels.
	struct discuss_tree_metrics
	{
		/// The avatar's diameter.
		int Avatar = 18;
		/// From one column's avatar centre to the next.
		int Indent = 24;
		/// From the line's top to its avatar's top.
		int Top = 5;
		/// The elbow's radius at the stroke's centre.
		int Radius = 7;
		/// The lit ring's radius at the stroke's centre.
		int Ring = 12;
		/// Where the hover bead's top stands from the foot of the post its
		/// rail comes from.
		int BeadTop = -3;
		/// The line a post's words sit on.
		int Line = 18;
		/// The gap between the avatar and the words.
		int Gap = 8;
	};

	/// \brief Tree: one line per post.
	inline constexpr auto discuss_tree_dense = discuss_tree_metrics{ };
	/// \brief Cards: every post in full.
	inline constexpr auto discuss_tree_full = discuss_tree_metrics{ .Avatar = 26, .Indent = 36, .Top = 8, .Radius = 11, .Ring = 16, .BeadTop = 0, .Line = 26, .Gap = 10 };

	/// \brief The tree's colours, from the notes' palette roles.
	struct discuss_tree_colours
	{
		QColor Rail;
		QColor RailHover;
		QColor Lit;
		QColor Bead;
		QColor BeadMark;
		QColor Hover;
		QColor CountHover;
		QColor PillHover;
		QColor CodeGround;
		QColor New;
	};

	[[nodiscard]] auto discuss_tree_colours_of(const note_colours& aColours) -> discuss_tree_colours;

	/// \brief The centre of the avatar of a post \p aColumn steps in, when
	/// column 0's avatar starts at \p aLeft.
	[[nodiscard]] constexpr auto discuss_tree_centre(const int aLeft, const std::size_t aColumn, const discuss_tree_metrics& aMetrics) noexcept -> int
	{
		return aLeft + static_cast<int>(aColumn) * aMetrics.Indent + aMetrics.Avatar / 2;
	}

	/// \brief Paints the rails crossing one line, from \p aTop to \p aBottom,
	/// and its post's stem: grey first, then what is lit. A hovered rail is
	/// drawn darker, whole, and not lit.
	/// \param aLeft Where column 0's avatar starts.
	void paint_discuss_tree_line(QPainter& aPainter, const core::discuss_tree_line& aLine, int aLeft, int aTop, int aBottom, const discuss_tree_metrics& aMetrics,
								 const discuss_tree_colours& aColours, std::optional<std::size_t> aHoveredRail);

	/// \brief The ring a post on the lit branch wears around its avatar.
	void paint_discuss_tree_ring(QPainter& aPainter, const QRect& aAvatar, const discuss_tree_metrics& aMetrics, const discuss_tree_colours& aColours);

	/// \brief The 12px bead on a rail: a minus where a click folds, a plus
	/// on a folded post's "N replies".
	void paint_discuss_tree_bead(QPainter& aPainter, const QRect& aBead, bool aPlus, const QColor& aFill, const QColor& aMark);

	/// \brief Where the hover bead of a post's rail stands: centred on the
	/// rail, by the foot of the post (\p aPostBottom, its last pixel row + 1).
	[[nodiscard]] auto discuss_tree_bead_rect(int aCentre, int aPostBottom, const discuss_tree_metrics& aMetrics) -> QRect;

	/// \brief The 16px column a click on a rail folds by, beside one line.
	[[nodiscard]] auto discuss_tree_rail_hit(int aCentre, int aTop, int aBottom) -> QRect;
}

#endif
