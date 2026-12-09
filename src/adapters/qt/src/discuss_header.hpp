#ifndef BPR_SRC_ADAPTERS_QT_SRC_DISCUSS_HEADER_HPP
#define BPR_SRC_ADAPTERS_QT_SRC_DISCUSS_HEADER_HPP

#include "conversation_glyphs.hpp"

#include <QColor>
#include <QFont>
#include <QLabel>
#include <QLayout>
#include <QList>
#include <QPalette>
#include <QRect>
#include <QString>
#include <QToolButton>
#include <QWidget>

#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

class QPainter;

namespace bpr::qt {
	struct note_colours;

	/// \brief RFC-BPR-0146 ([[BPR-2576]]). The one page Discuss's two layouts
	/// are drawn on: its ground, its bar's frame and the column its threads
	/// are read in. The owner, rejecting the first look on 2026-12-08: "it
	/// doesn't feel like a clean unified thing it feels like 2 things smashed
	/// together"; "Even the colors dont match between modes". List and Cards
	/// take every one of these from here and keep none of their own.
	namespace discuss_page {
		/// The page's ground, under the bar and under the threads alike.
		inline constexpr QPalette::ColorRole ground = QPalette::Base;
		/// The bar's frame: it spans the page, whatever the column is, so
		/// nothing on it moves when the layout or a filter changes.
		inline constexpr int bar_side       = 14;
		inline constexpr int bar_edge       = 9;
		inline constexpr int bar_spacing    = 6;
		inline constexpr int control_height = 30;
		/// The least space between the column and the page's edge.
		inline constexpr int column_margin = 8;

		/// \brief The column a layout's threads are read in: its left edge and
		/// its width, in the list's viewport.
		/// \details The page's width up to \p aLimit, centred on the whole list
		/// (\p aWhole, the list inside its frame, scrollbar or not) so a list
		/// short enough to lose its scrollbar keeps the column where it was.
		/// No limit, or one the page is narrower than, is the whole page.
		[[nodiscard]] auto column(int aWhole, int aViewport, std::optional<int> aLimit) noexcept -> std::pair<int, int>;

		/// \brief A file's name and, quieter, its folder, on one line from
		/// \p aBox's left: the heading both layouts put over a file's threads.
		/// \returns The x after what was drawn.
		auto paint_file_heading(QPainter& aPainter, const QRect& aBox, const QString& aName, const QString& aFolder, const note_colours& aColours, const QFont& aFont,
								bool aHovered) -> int;

		/// \brief Owner amendment, 2026-12-09 ("It's not easy to see files and
		/// where they begin and end. They look more like replies than a
		/// separate heading"). A file's heading is a band across the column:
		/// a rule along its top, a quiet ground, the file's name in the strong
		/// weight a size up, its folder, and at its right end how many threads
		/// it holds. Space above it parts it from the file before.
		inline constexpr int file_band_height = 34;
		inline constexpr int file_band_gap    = 14;

		/// \brief The band, filling \p aBand: the rule, the ground, the name and
		/// folder from the left and \p aCount at the right, before \p aTrail
		/// pixels kept free for marks drawn there; the name starts \p aLead in.
		/// \returns The x after the folder.
		auto paint_file_band(QPainter& aPainter, const QRect& aBand, const QString& aName, const QString& aFolder, const QString& aCount, const note_colours& aColours,
							 const QFont& aFont, bool aHovered, int aTrail = 0, int aLead = 10) -> int;
	} // namespace discuss_page

	/// \brief [[BPR-1337]]. How a Discuss header button is drawn. Beside the
	/// code the filter buttons are the drawer's two icon toggles (`native`:
	/// Discuss's chip at the drawer's size, never drawn by the platform
	/// style); in Discuss they are chips in the language of Threads' bar.
	enum class discuss_tool_shape : std::uint8_t {
		/// An icon toggle on the drawer's ground, the side of the style's
		/// icon tool: off, a hairline box around a dimmed glyph; on, the box
		/// filled toward the accent inside an accent edge, the glyph in the
		/// whole ink.
		native,
		/// A rounded chip: a glyph, its words or both, and a count.
		chip,
		/// The first and last segments of a two-way choice.
		segment_first,
		segment_last,
		/// A glyph alone, ringed only on hover and focus: a pill's ×.
		bare,
	};

	/// \brief [[BPR-1337]]. A tool button that Discuss's header draws itself,
	/// from the palette on screen, so both themes follow without restyling.
	class discuss_tool final : public QToolButton
	{
	public:
		explicit discuss_tool(QWidget* aParent = nullptr);

		void set_shape(discuss_tool_shape aShape);
		void set_glyph(std::optional<conversation_glyph> aGlyph);
		/// \brief A number drawn after the words, in the colour of what is new
		/// when \p aNew.
		void set_count(const QString& aCount, bool aNew);
		/// \brief The colour of what is new: the notes' accent.
		void set_new_ink(const QColor& aInk);
		/// \brief A toggle's tooltip: \p aTip followed by whether it is on or
		/// off, kept current however its state changes.
		void set_toggle_tip(const QString& aTip);
		/// \brief [[BPR-2577]]. A toggle's accessible name: \p aName followed by
		/// whether it is on or off, kept current. Empty leaves the name alone.
		void set_toggle_name(const QString& aName);
		/// \brief The number drawn after the words.
		[[nodiscard]] auto count() const -> const QString& { return Count; }

		[[nodiscard]] auto sizeHint() const -> QSize override;
		[[nodiscard]] auto minimumSizeHint() const -> QSize override;

	protected:
		void paintEvent(QPaintEvent* aEvent) override;
		void focusInEvent(QFocusEvent* aEvent) override;
		void checkStateSet() override;

	private:
		void tell_toggle_state();
		/// \brief The `native` face: a hairline box around a dimmed glyph when
		/// off, an accent-filled box around the glyph in the whole ink when on.
		void paint_drawer_icon();
		/// \brief Whether focus came from the keyboard, so the ring shows only
		/// then: a click leaves no ring that reads as a choice.
		[[nodiscard]] auto ringed() const -> bool;

		discuss_tool_shape                Shape         = discuss_tool_shape::native;
		bool                              KeyboardFocus = false;
		std::optional<conversation_glyph> Glyph;
		QString                           Count;
		bool                              CountIsNew = false;
		QColor                            NewInk;
		QString                           ToggleTip;
		QString                           ToggleName;
	};

	/// \brief [[BPR-1337]]. One part of the counts line: a number and its word.
	struct discuss_count_part
	{
		QString Number;
		QString Words;
	};

	/// \brief [[BPR-1337]]. The counts line: numbers in semibold ink, their
	/// words in the quieter ink, spaced rather than punctuated. Its text is
	/// the whole sentence, for accessibility and for the tests; what it
	/// draws are the parts.
	class discuss_counts final : public QLabel
	{
	public:
		explicit discuss_counts(QWidget* aParent = nullptr);

		void set_parts(std::vector<discuss_count_part> aParts);

		[[nodiscard]] auto sizeHint() const -> QSize override;
		[[nodiscard]] auto minimumSizeHint() const -> QSize override;

	protected:
		void paintEvent(QPaintEvent* aEvent) override;

	private:
		std::vector<discuss_count_part> Parts;
	};

	/// \brief [[BPR-1337]]. A rounded band behind an active drill-down: the
	/// count's mark, its caption and its ×.
	class discuss_pill final : public QWidget
	{
	public:
		explicit discuss_pill(QWidget* aParent = nullptr);

	protected:
		void paintEvent(QPaintEvent* aEvent) override;
	};

	/// \brief [[BPR-1337]]. The header's band: the notes' panel colour with a
	/// hairline under it. RFC-BPR-0146: List's bar and Cards' are both this
	/// band, on `discuss_page`'s frame.
	class discuss_band final : public QWidget
	{
	public:
		explicit discuss_band(QWidget* aParent = nullptr);

	protected:
		void paintEvent(QPaintEvent* aEvent) override;
	};

	/// \brief [[BPR-1337]]. Lays its items left to right and wraps them onto
	/// further rows when the width runs out. A trailing item sits at the
	/// right end of the last row when it fits there, and starts a row of its
	/// own when it does not. Each row's items are centred on the row.
	class discuss_flow_layout final : public QLayout
	{
	public:
		explicit discuss_flow_layout(QWidget* aParent = nullptr);
		~discuss_flow_layout() override;

		discuss_flow_layout(const discuss_flow_layout&)                    = delete;
		auto operator=(const discuss_flow_layout&) -> discuss_flow_layout& = delete;
		discuss_flow_layout(discuss_flow_layout&&)                         = delete;
		auto operator=(discuss_flow_layout&&) -> discuss_flow_layout&      = delete;

		/// \brief Adds \p aWidget as the trailing item.
		void add_trailing(QWidget* aWidget);
		/// \brief RFC-BPR-0146. Puts \p aWidget at the right end of the first
		/// row, whatever wraps: the List | Cards switch, which stands where
		/// List's bar has it. The other items flow in what is left of that row.
		void set_corner(QWidget* aWidget);
		/// \brief Puts \p aWidget among the flowing items before the one at
		/// \p aIndex, or last of them.
		void insert_widget(int aIndex, QWidget* aWidget);
		/// \brief RFC-BPR-0146 ([[BPR-2577]]). Makes \p aWidget the bar's first
		/// item, Find a thread. While it shows, the bar is one row when Find at
		/// its least width, the flowing items and the trailing ones fit side by
		/// side (`core::discuss_bar_rows`), and two otherwise: Find, the trailing
		/// item and the corner above; the flowing items below, wrapping only
		/// when they must. Nothing shrinks or loses its words to stay on one row.
		void set_lead(QWidget* aWidget);
		/// \brief Puts the flowing items named in \p aOrder first, in that
		/// order; the others keep theirs after them.
		void set_order(const std::vector<QWidget*>& aOrder);
		/// \brief How many rows the bar took when last laid out: 1 or 2 with
		/// a lead (the second may wrap further), else the rows it wrapped to.
		[[nodiscard]] auto rows() const noexcept -> int { return Rows; }

		void               addItem(QLayoutItem* aItem) override;
		[[nodiscard]] auto count() const -> int override;
		[[nodiscard]] auto itemAt(int aIndex) const -> QLayoutItem* override;
		[[nodiscard]] auto takeAt(int aIndex) -> QLayoutItem* override;
		[[nodiscard]] auto expandingDirections() const -> Qt::Orientations override;
		[[nodiscard]] auto hasHeightForWidth() const -> bool override;
		[[nodiscard]] auto heightForWidth(int aWidth) const -> int override;
		[[nodiscard]] auto sizeHint() const -> QSize override;
		[[nodiscard]] auto minimumSize() const -> QSize override;
		void               setGeometry(const QRect& aRect) override;

	private:
		/// \brief Places the items when \p aApply, and returns the height they take.
		auto arrange(const QRect& aRect, bool aApply) const -> int;
		/// \brief The same, with a lead shown: one row or two.
		auto arrange_led(const QRect& aRect, bool aApply) const -> int;

		QList<QLayoutItem*> Items;
		QLayoutItem*        Trailing = nullptr;
		QLayoutItem*        Corner   = nullptr;
		QLayoutItem*        Lead     = nullptr;
		mutable int         Rows     = 1;
	};
} // namespace bpr::qt

#endif
