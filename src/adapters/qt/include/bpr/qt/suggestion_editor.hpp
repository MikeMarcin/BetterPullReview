#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_SUGGESTION_EDITOR_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_SUGGESTION_EDITOR_HPP

#include "bpr/core/appearance_model.hpp"
#include "bpr/core/suggestion_text_editing.hpp"
#include "bpr/qt/code_sample_painter.hpp"

#include <QAbstractScrollArea>
#include <QColor>
#include <QElapsedTimer>
#include <QFont>
#include <QHash>
#include <QList>
#include <QPointF>
#include <QRawFont>
#include <QString>
#include <QTextLayout>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

class QInputMethodEvent;
class QKeyEvent;
class QMenu;
class QMouseEvent;
class QPaintEvent;
class QPainter;
class QResizeEvent;
class QWheelEvent;

namespace bpr::qt {
	/// \brief A fixed-pitch code font: the platform's fixed font, falling
	/// back through common monospace families when that one is proportional.
	[[nodiscard]] auto suggestion_code_font() -> QFont;

	/// \brief `aFont` when it is fixed pitch; otherwise the same size and
	/// weight falling back through common monospace families.
	/// \details The code view gives every column one cell, which only a
	/// fixed-pitch face fills evenly.
	[[nodiscard]] auto fixed_pitch_code_font(QFont aFont) -> QFont;

	/// \brief The syntax colours of one editor line and the exact content
	/// they were classified from.
	struct suggestion_line_syntax
	{
		std::string                     Content;
		QList<QTextLayout::FormatRange> Formats;
	};

	/// \brief Every line of `aText` with the format ranges of its classification.
	/// \details The one mapping from a whole-text classification to the code
	/// view's lines, for the cycle page's file and for the text Suggest
	/// change edits, so the two colour a line identically.
	[[nodiscard]] auto suggestion_syntax_lines(const classified_text& aClassified, std::string_view aText, const code_role_colors& aColors) -> std::vector<suggestion_line_syntax>;

	/// \brief The code view of the cycle page: the file read, and the same
	/// file edited in place by Suggest change (BPR-1156).
	///
	/// \details A small native editor over `core::suggestion_text_editor`: it
	/// paints lines in the code font with tabs at their stops, draws every
	/// caret and selection, and translates keys, IME composition, mouse
	/// gestures and the clipboard into semantic edits. Read-only, it is the
	/// file pane: every selection and movement gesture works and nothing
	/// changes the text. Editable, it is the same widget with the same
	/// rendering, so starting Suggest change changes nothing on screen but
	/// the caret (owner rejection of composer-layout v004, 2026-10-02).
	///
	/// Rows have the review panes' pitch and left margin (a laid-out line of
	/// the code font, leading included, and the text document's margin). A
	/// text selection is filled with `QPalette::Highlight`, solid, as every
	/// text box in the window fills one, and ends at the line's text plus one
	/// cell for a selected line break; the glyphs on it keep their syntax
	/// colours, moved only as far as `core::readable_selection_ink` needs for
	/// the variant's text floor (owner note on composer-layout v005). It is
	/// not an IDE: no completion, file access or process, and it runs no
	/// lexer; syntax colours arrive already classified (`set_syntax`).
	/// Alt+Shift+Arrow grows a box selection on every platform, and only a box
	/// reaches past a line's end; Home and End (with Shift) act on each
	/// caret's own line on every platform, alongside the platform's own
	/// line-start and line-end sequences; a double click selects a word and a
	/// triple click a line, and dragging on grows the selection by words or
	/// lines; Tab inserts a tab and Ctrl+Tab moves focus; Enter keeps the
	/// indentation (`set_indentation`). Read-only, Tab moves focus and Return
	/// and Shift+Return are offered to whoever reads the file (`Activated`).
	/// A box copy carries a marker so pasting it on one caret makes a box
	/// again.
	class suggestion_editor final : public QAbstractScrollArea
	{
	public:
		/// \brief The clipboard format that marks a box copy.
		static constexpr const char* box_mime_type = "application/x-bpr-box-selection";

		explicit suggestion_editor(QWidget* aParent = nullptr);

		/// \brief Replaces the text; history starts again and one caret sits at the start.
		/// \details The same bytes again keep their colours and the scroll position.
		void set_text(std::string_view aText, std::uint32_t aTabWidth = core::default_suggestion_tab_width);
		/// \brief The exact bytes being shown or proposed.
		[[nodiscard]] auto text() const -> std::string;
		[[nodiscard]] auto model() const noexcept -> const core::suggestion_text_editor&;
		/// \brief Read-only: only selection and movement gestures apply.
		void               set_read_only(bool aReadOnly);
		[[nodiscard]] auto read_only() const noexcept -> bool;
		/// \brief How Enter indents (`core::indentation_for`).
		void set_indentation(core::text_indentation aIndentation);
		/// \brief The IME composition shown at the primary caret, not yet text.
		[[nodiscard]] auto preedit() const noexcept -> const QString&;
		/// \brief Uses the composed code typography; the palette stays native.
		void set_code_font(const QFont& aFont);
		/// \brief The appearance variant whose text floor selected glyphs meet.
		void set_contrast_variant(core::appearance_variant aVariant);
		/// \brief Colours lines from a classification of the text (BPR-1156).
		/// \details Formats are the shared code painter's ranges, in UTF-16
		/// units of each line. A line equal to an entry's content, at its own
		/// index or elsewhere, takes that entry's colours, so a line that
		/// merely moved keeps them. [[BPR-2675]]. A line edited since takes
		/// the colours it had, carried across the edit: what stands before
		/// and after the change keeps its colours, and text typed inside one
		/// token takes that token's. The next classification replaces the
		/// carried colours; the owner of the text asks for it. Other text
		/// clears the colours.
		void set_syntax(std::vector<suggestion_line_syntax> aLines);
		/// \brief How many lines the syntax colours last given describe.
		[[nodiscard]] auto syntax_lines() const noexcept -> std::size_t { return Syntax.size(); }
		/// \brief The colours line `aLine` is painted in now: classified or
		/// carried across an edit, none when it has none.
		[[nodiscard]] auto line_syntax(std::uint64_t aLine) const -> QList<QTextLayout::FormatRange>;
		/// \brief Places the only caret by byte offsets of the text: a
		/// selection of [`aStart`, `aEnd`), or a caret when they are equal.
		void select_bytes(std::uint64_t aStart, std::uint64_t aEnd);
		/// \brief The primary caret's selection as byte offsets of the text,
		/// start first; equal when it is only a caret.
		[[nodiscard]] auto selected_bytes() const -> std::pair<std::uint64_t, std::uint64_t>;
		/// \brief Whether the primary caret selects anything.
		[[nodiscard]] auto has_selection() const -> bool;
		/// \brief Shows `aLine` as the first visible line; the carets stay where they are.
		void scroll_to_line(std::uint64_t aLine);
		/// \brief The first visible line.
		[[nodiscard]] auto first_visible_line() const -> std::uint64_t;
		/// \brief Applies one semantic edit as a gesture would; read-only, an
		/// edit that could change the text is refused.
		auto apply(const core::suggestion_edit& aEdit) -> bool;
		/// \brief The primary caret's rectangle in viewport coordinates.
		[[nodiscard]] auto caret_rectangle() const -> QRect;
		/// \brief The cell of one column of one line, in viewport coordinates.
		[[nodiscard]] auto cell_rectangle(const core::text_point& aPoint) const -> QRectF;
		/// \brief The text position under a viewport point, in virtual space
		/// beyond a line's end; a gesture other than the box places a caret
		/// at the line's end instead. Inside a wide cluster it is the nearer of
		/// the cluster's two edges ([[BPR-1438]]).
		[[nodiscard]] auto point_at(const QPoint& aPosition) const -> core::text_point;
		/// \brief The cell under a viewport point: the character a double
		/// click or a word drag means, where `point_at` is the nearer edge.
		[[nodiscard]] auto cell_at(const QPoint& aPosition) const -> core::text_point;
		/// \brief Undo, Redo, Cut, Copy, Paste and Select All when editable;
		/// Copy and Select All when read-only. The caller owns the menu.
		[[nodiscard]] auto standard_menu(QWidget* aParent) -> QMenu*;
		/// \brief Copies every selection to the clipboard.
		void copy();

		/// \brief [[RFC-BPR-0090]]. Only lines `aFirst` to `aLast` may change
		/// (`core::suggestion_text_editor::set_editable_lines`); the rest reads.
		void set_editable_lines(std::uint64_t aFirst, std::uint64_t aLast);
		/// \brief [[RFC-BPR-0090]]. Whether the vertical position comes from
		/// outside: no vertical bar, and `set_vertical_offset` places the text.
		/// \details The head pane's edit follows the comparison's shared
		/// scroll, so the comparison stays the one thing that scrolls. A wheel
		/// goes to `Wheeled` and keeping the caret in view goes to `Reveal`.
		void               set_external_scroll(bool aExternal);
		[[nodiscard]] auto external_scroll() const noexcept -> bool;
		/// \brief How far line 0's top is above the viewport's top, in pixels.
		void               set_vertical_offset(qreal aPixels);
		[[nodiscard]] auto vertical_offset() const -> qreal;
		/// \brief The height of one row, the review panes' pitch for the font.
		[[nodiscard]] auto line_height() const noexcept -> qreal;
		/// \brief [[RFC-BPR-0090]]. A number gutter of `aWidth` pixels at the
		/// left, which numbers a line with `aNumber`'s text (empty for none),
		/// right-aligned `aPadding` from its edge, in `aFont`. Zero removes it.
		struct gutter_presentation
		{
			int                                   Width   = 0;
			int                                   Padding = 0;
			QFont                                 Font;
			QColor                                Background;
			QColor                                Text;
			std::function<QString(std::uint64_t)> Number;
		};
		void set_gutter(gutter_presentation aGutter);
		/// \brief RFC-BPR-0113 as amended 2026-11-12. A mark at the gutter's
		/// edge for a line: a bar for an added or changed line, a wedge for
		/// lines removed before it; dashed while the line is not saved.
		struct gutter_mark
		{
			enum class kind : std::uint8_t { added,
											 changed,
											 removed_before };
			kind   Kind = kind::added;
			QColor Colour;
			bool   Dashed = false;
		};
		void set_gutter_marks(std::function<std::optional<gutter_mark>(std::uint64_t)> aMarks);
		/// \brief [[BPR-2672]]. Numbers every line from 1 in a gutter at the
		/// left, as the review panes number theirs: the code font, the digits
		/// right-aligned, as wide as the last line's number needs, with the
		/// gutter marks' lane at its edge.
		/// \details The gutter is sized again when the text gains or loses a
		/// digit and when the code font changes. An invalid colour takes the
		/// palette's window or its text.
		void set_line_numbers(const QColor& aBackground, const QColor& aText);
		/// \brief The number gutter's width in pixels; zero without one.
		[[nodiscard]] auto gutter_width() const noexcept -> int { return Gutter.Width; }
		/// \brief The number gutter's widget; null without one.
		[[nodiscard]] auto gutter_widget() const noexcept -> QWidget* { return GutterWidget; }
		/// \brief [[BPR-2672]]. The colours Find marks its matches with: a wash
		/// under every match and a ring round it, each heavier for the match
		/// in front, as the review panes mark theirs ([[BPR-1798]]). An
		/// invalid colour takes the palette's highlight.
		struct find_colours
		{
			QColor Wash;
			QColor CurrentWash;
			QColor Ring;
			QColor CurrentRing;
		};
		void set_find_colours(const find_colours& aColours);
		/// \brief [[BPR-2672]]. The matches Find marks, as byte ranges of the
		/// text in order, and which of them is in front. They are of the text
		/// as it is now: any change of the text drops them (`FindOutdated`).
		void set_find_marks(std::vector<core::byte_span> aMatches, std::optional<std::size_t> aCurrent);
		/// \brief How many matches are marked.
		[[nodiscard]] auto find_marks() const noexcept -> std::size_t { return FindMatches.size(); }
		/// \brief One match's box on one visible line, in viewport coordinates.
		struct find_mark_box
		{
			QRectF      Box;
			std::size_t Match   = 0U;
			bool        Current = false;
		};
		/// \brief The boxes the visible lines' matches are drawn in: what the
		/// paint washes and rings. A match across a line break has a box on
		/// each of its lines.
		[[nodiscard]] auto find_mark_boxes() const -> std::vector<find_mark_box>;
		/// \brief [[RFC-BPR-0090]]. A full-row fill behind a line, or none.
		void set_row_fill(std::function<std::optional<QColor>(std::uint64_t)> aFill);
		/// \brief [[RFC-BPR-0090]]. The editable lines' wash, the edge drawn
		/// down the gutter beside them, and the edge's colour while a refused
		/// edit flashes it.
		void set_range_colours(const QColor& aWash, const QColor& aEdge, const QColor& aFlash);
		/// \brief [[RFC-BPR-0090]]. The ground the lines outside the editable
		/// range, and the space below the last line, sit on; their ink fades
		/// toward it as far as the text floor allows (`core::read_only_code_ink`).
		/// An invalid colour, the default, keeps every line on the code's ground.
		void set_read_only_ground(const QColor& aGround);
		/// \brief [[RFC-BPR-0090]]. What an editable range left as one empty
		/// line says on that line ("Deletes lines 12–14"), or nothing.
		void set_empty_range_note(QString aNote);
		/// \brief Whether the editable lines' edge is flashing after a refusal.
		[[nodiscard]] auto flashing() const noexcept -> bool;

		/// \brief [[RFC-BPR-0090]]. Called when an edit was refused because it
		/// would change a fixed byte.
		std::function<void()> Refused;
		/// \brief [[RFC-BPR-0090]]. Escape with nothing to collapse: returns
		/// whether it was taken.
		std::function<bool()> Escaped;
		/// \brief [[RFC-BPR-0090]]. With external scroll: a wheel over the
		/// view, which the owner scrolls by.
		std::function<void(QWheelEvent*)> Wheeled;
		/// \brief [[RFC-BPR-0090]]. With external scroll: the primary caret's
		/// line left the visible rows, and the owner should bring it back.
		std::function<void(std::uint64_t)> Reveal;

		/// \brief Called after every change of the text.
		std::function<void()> Changed;
		/// \brief [[BPR-2672]]. Called after the text was edited or replaced
		/// (`set_text`), once the find marks of the text before are dropped.
		std::function<void()> FindOutdated;
		/// \brief Called after any caret or selection moved.
		std::function<void()> SelectionChanged;
		/// \brief Read-only, Return or Enter with no modifier, or with Shift
		/// only: called with whether Shift was held, and returns whether it
		/// acted. Otherwise the key goes on to the parent. Editable, Return
		/// always breaks the line ([[BPR-1157]]).
		std::function<bool(bool)> Activated;

		[[nodiscard]] auto sizeHint() const -> QSize override;
		[[nodiscard]] auto minimumSizeHint() const -> QSize override;
		[[nodiscard]] auto inputMethodQuery(Qt::InputMethodQuery aQuery) const -> QVariant override;

	protected:
		/// Claims Escape ahead of any shortcut while it has a selection or
		/// extra carets to collapse ([[BPR-1157]]).
		auto event(QEvent* aEvent) -> bool override;
		void keyPressEvent(QKeyEvent* aEvent) override;
		void inputMethodEvent(QInputMethodEvent* aEvent) override;
		void paintEvent(QPaintEvent* aEvent) override;
		void mousePressEvent(QMouseEvent* aEvent) override;
		void mouseDoubleClickEvent(QMouseEvent* aEvent) override;
		void mouseMoveEvent(QMouseEvent* aEvent) override;
		void mouseReleaseEvent(QMouseEvent* aEvent) override;
		void resizeEvent(QResizeEvent* aEvent) override;
		void focusInEvent(QFocusEvent* aEvent) override;
		void focusOutEvent(QFocusEvent* aEvent) override;
		auto focusNextPrevChild(bool aNext) -> bool override;
		void changeEvent(QEvent* aEvent) override;
		void wheelEvent(QWheelEvent* aEvent) override;
		/// The number gutter follows the text it numbers.
		void scrollContentsBy(int aHorizontal, int aVertical) override;

	private:
		class number_gutter;
		/// The pixels of line 0's top above the viewport's top.
		[[nodiscard]] auto top_offset() const -> qreal;
		void               place_gutter();
		/// [[BPR-2672]]. Sizes the line numbers' gutter for the text and the font.
		void refresh_line_numbers();
		/// [[BPR-2672]]. Drops find marks of a text that is no longer shown.
		void               outdate_find_marks();
		void               paint_gutter(QPainter& aPainter, const QRect& aArea);
		void               paint_gutter_mark(QPainter& aPainter, std::uint64_t aLine, qreal aTop, qreal aWidth);
		[[nodiscard]] auto in_editable_lines(std::uint64_t aLine) const -> bool;
		void               copy_selection(bool aCut);
		void               paste();
		void               update_scrollbars();
		void               ensure_visible();
		void               measure();
		void               measure_lines();
		void               announce_selection();
		[[nodiscard]] auto collapsible() const -> bool;
		[[nodiscard]] auto row_height() const -> qreal;
		[[nodiscard]] auto visible_rows() const -> int;
		[[nodiscard]] auto column_x(std::uint64_t aColumn) const -> qreal;
		[[nodiscard]] auto syntax_of(std::uint64_t aLine) const -> const QList<QTextLayout::FormatRange>*;
		/// The classification's colours of a line of `aContent` at `aLine`, if it has any.
		[[nodiscard]] auto classified_syntax(std::uint64_t aLine, const std::string& aContent) const -> const QList<QTextLayout::FormatRange>*;
		/// [[BPR-2675]]. Moves the shown colours across the edit just made.
		void               carry_syntax();
		[[nodiscard]] auto selection_ink(const QColor& aColour, const QColor& aFill) const -> QColor;
		/// [[RFC-BPR-0090]]. The ink of a colour on a read-only line, on `ReadOnlyGround`.
		[[nodiscard]] auto read_only_ink(const QColor& aColour) const -> QColor;
		/// Remembers what a press selected, for a drag with the button held.
		void hold(core::selection_unit aUnit);

		core::suggestion_text_editor                 Editor;
		QString                                      Preedit;
		QFont                                        CodeFont;
		std::vector<suggestion_line_syntax>          Syntax;
		std::unordered_map<std::string, std::size_t> SyntaxByContent;
		/// [[BPR-2675]]. The colours shown, one entry per line of the text,
		/// or none before a classification: the classification's where a
		/// line still equals one, else carried across the edits since.
		std::vector<suggestion_line_syntax> Shown;
		bool                                ReadOnly = false;
		/// The widest line in columns, measured when the text changes rather than per gesture.
		std::uint64_t WidestLine = 0U;
		/// The pitch, baseline and cell width of the code font, as the review panes lay it out.
		qreal RowHeight   = 1.0;
		qreal Ascent      = 0.0;
		qreal ColumnWidth = 1.0;
		/// \brief [[BPR-1156]]. One grapheme cluster shaped alone in the code font,
		/// as a one-cluster `drawText` shapes it, kept so a paint does not shape it again.
		struct shaped_glyph
		{
			QRawFont Font;
			quint32  Index = 0U;
			/// The glyph's offset from the cell's baseline origin.
			QPointF Offset;
			/// False when the character needs more than one glyph or a second font;
			/// such a character is drawn with `drawText` as before.
			bool Single = false;
			/// The shaped cluster's advance, which centres a wide cluster in its two cells.
			qreal Advance = 0.0;
		};
		mutable QHash<QString, shaped_glyph> ShapedGlyphs;
		mutable qreal                        ShapedRatio = 0.0;
		[[nodiscard]] auto                   shaped(const QString& aGlyph) const -> const shaped_glyph&;
		/// Where and when the last double click was, so a third click selects the line.
		QElapsedTimer DoubleClicked;
		QPointF       DoubleClickedAt;
		/// What the press under a held button selected, and the unit a drag grows it by.
		core::text_caret         DragOrigin;
		core::selection_unit     DragUnit = core::selection_unit::character;
		bool                     Dragging = false;
		core::appearance_variant Variant  = core::appearance_variant::light;
		/// The ink of each colour on the selection fill, for the fill in `InkFill`.
		mutable QHash<QRgb, QColor> SelectionInk;
		mutable QRgb                InkFill = 0U;
		/// [[RFC-BPR-0090]]. The head pane's presentation, unset on the cycle page.
		bool                                                     External       = false;
		qreal                                                    ExternalOffset = 0.0;
		gutter_presentation                                      Gutter;
		QWidget*                                                 GutterWidget = nullptr;
		std::function<std::optional<gutter_mark>(std::uint64_t)> GutterMarks;
		std::function<std::optional<QColor>(std::uint64_t)>      RowFill;
		QColor                                                   RangeWash;
		QColor                                                   RangeEdge;
		QColor                                                   RangeFlash;
		QString                                                  EmptyRangeNote;
		QColor                                                   ReadOnlyGround;
		mutable QHash<QRgb, QColor>                              ReadOnlyInk;
		QElapsedTimer                                            Flash;
		/// [[BPR-2672]]. The Edit view's line numbers and Find's marks.
		bool                         LineNumbers = false;
		std::vector<core::byte_span> FindMatches;
		std::optional<std::size_t>   FindCurrent;
		find_colours                 FindColours;
	};
}

#endif
