#ifndef BPR_SRC_ADAPTERS_QT_SRC_CONVERSATION_GLYPHS_HPP
#define BPR_SRC_ADAPTERS_QT_SRC_CONVERSATION_GLYPHS_HPP

#include <QColor>
#include <QIcon>
#include <QRectF>

#include <cstdint>

class QPainter;
class QPalette;

namespace bpr::qt {
	/// \brief [[BPR-1290]]. The inline drawer's icons, drawn on a 24-unit grid
	/// from the owner's accepted prototype (`docs/design/BPR-1290-inline-drawer-v1`).
	enum class conversation_glyph : std::uint8_t {
		/// Show line: a target.
		target,
		resolve,
		unresolve,
		/// Mark read: two ticks.
		read,
		more,
		/// Close an open thread: a chevron pointing up.
		collapse,
		reply,
		/// Publish: a paper plane.
		send,
		lock,
		edit,
		trash,
		/// Only new: a filled dot in a ring.
		only_new,
		/// Hide resolved: a struck ring.
		hide_resolved,
		/// Next new reply: a dot above a downward arrow.
		next_new,
		up,
		down,
		resolved,
		/// View a post's source: angle brackets around a slash.
		source,
		/// Back to the rendered post: three lines of text, the first a heading.
		rendered,
		/// Copy a post's source: two sheets, one behind the other.
		copy,
		/// [[BPR-1293]]. Find a thread: a small thread of posts with a
		/// lens beside its last (prototype v2's finder button).
		finder,
		/// The finder's search field: a lens.
		search,
		/// The finder's label filter: a tag.
		tag,
		/// [[BPR-1212]]. Open a draft in Discuss: two arrows out to the corners.
		maximize,
		/// [[BPR-1212]]. Back to the code: two arrows in from the corners.
		minimize,
		/// [[BPR-1212]]. Suggest change: a pencil over a line.
		suggest,
		/// [[BPR-1212]]. Add comment: a speech balloon.
		comment,
		/// [[BPR-1337]]. Clear filters: a funnel with a cross beside its stem.
		clear_filters,
		/// [[BPR-1337]]. Dismiss what a pill names: a cross.
		dismiss,
		/// [[BPR-1741]]. Add reaction: a face with a plus.
		react,
		/// RFC-BPR-0127 (owner, Q1). Local, only on this computer: a computer
		/// (a screen on its stand). It means Local and nothing else.
		computer,
		/// [[BPR-2171]]. Fold bots: a robot's head, its antenna and eyes.
		bot,
		/// [[BPR-2171]]. Only this file: a page with its corner turned.
		file,
		/// RFC-BPR-0127, owner look v003 ("can we do pencil with slash when
		/// you're not allowed to make a draft"). Draft refused: the pencil
		/// struck through.
		edit_refused,
		/// [[BPR-2172]]. A caution about the comment: a triangle with an
		/// exclamation mark, as the platforms draw a warning.
		warning,
		/// [[BPR-2471]]. Threads you're in: a person, head and shoulders.
		you,
		/// RFC-BPR-0146. Discuss's List layout: three rows.
		layout_list,
		/// RFC-BPR-0146. Discuss's Cards layout: two cards, one over the other.
		layout_cards,
		/// [[BPR-2577]]. The Filters menu: three lines, each shorter, as a
		/// list narrows.
		filters,
		/// [[BPR-2577]]. Keep a filter on the bar: a pushpin.
		pin,
	};

	/// \brief Strokes one glyph into \p aBox in \p aInk.
	void paint_conversation_glyph(QPainter& aPainter, const QRectF& aBox, conversation_glyph aGlyph, const QColor& aInk);

	/// \brief One glyph as an icon in the palette's button ink, with its
	/// disabled state, painted at the size and scale a button asks for.
	[[nodiscard]] auto conversation_icon(conversation_glyph aGlyph, const QPalette& aPalette) -> QIcon;
	/// \brief One glyph as an icon in a fixed ink.
	[[nodiscard]] auto conversation_icon(conversation_glyph aGlyph, const QColor& aInk) -> QIcon;
} // namespace bpr::qt

#endif
