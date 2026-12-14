#include "bpr/qt/home_row_delegate.hpp"

#include "bpr/qt/anchored_tooltip.hpp"
#include "bpr/qt/appearance_profile.hpp"

#include <QAbstractItemView>
#include <QApplication>
#include <QBrush>
#include <QFont>
#include <QFontMetrics>
#include <QHelpEvent>
#include <QIcon>
#include <QList>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPen>
#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QStyle>
#include <QStyleOptionToolButton>
#include <QStyleOptionViewItem>
#include <QTextCharFormat>
#include <QTextLayout>
#include <QTextOption>

#include <algorithm>
#include <array>
#include <cmath>
#include <tuple>
#include <utility>
#include <vector>

namespace bpr::qt {
	namespace {
		/// The second line and the right column are set a little smaller than the first.
		constexpr auto secondary_scale = 0.92;
		/// Between the identity and the title.
		constexpr auto identity_separator = QLatin1StringView{ "  " };
		/// [[BPR-0783]]. An account chip: the tile's inset in its pill, the gap
		/// after the tile, and the room after the login.
		constexpr auto chip_inset = 2;
		constexpr auto chip_gap   = 5;
		constexpr auto chip_pad   = 8;
		/// The least an initial tile may be, so it holds a character at any font.
		constexpr auto tile_minimum = 12;
		/// A square owner tile's radius; an account's tile is a circle.
		constexpr auto tile_radius = 3.0;
		/// The initial is set inside the tile rather than at the tile's own size.
		constexpr auto tile_initial_scale = 0.78;
		/// [[BPR-1357]]. Between the open row's mark and its line.
		constexpr auto open_mark_gap = 6;
		/// The opening mark's arc: a quarter of a turn, at this share of its ring.
		constexpr auto open_arc_degrees = 100;
		/// [[BPR-1365]]. The Reviewing tag: its text's room inside the outline,
		/// above and beside it, and the outline's corner. A small radius, so it
		/// is never read as an account chip's pill.
		constexpr auto tag_pad_x  = 6;
		constexpr auto tag_pad_y  = 1;
		constexpr auto tag_radius = 3.0;
		/// [[BPR-1718]]. Between the verdict chip's mark and its word.
		constexpr auto verdict_mark_gap = 4;
		/// The least room, in average characters, the second line keeps beside
		/// the verdict chip before the chip takes a line of its own.
		constexpr auto verdict_beside_characters = 12;
		/// [[BPR-1865]]. The filter's mark under a matched run: the row's own
		/// ink, faint, so it claims no state colour (on Home colour means
		/// state); a little stronger on the selection, which is already a tint.
		constexpr auto mark_strength          = 0.17F;
		constexpr auto mark_selected_strength = 0.22F;
		constexpr auto mark_radius            = 3.0;
		constexpr auto mark_pad_x             = 1.0;
		/// [[BPR-2515]]. The keyboard's ring on the current row: its pen, how
		/// far inside the row it is drawn, and its corner.
		constexpr auto focus_ring_width  = 2.0;
		constexpr auto focus_ring_inset  = 1.0;
		constexpr auto focus_ring_radius = 4.0;
		/// The least contrast a selected row's text, and its quiet and state
		/// inks, keep on the selection (WCAG's normal and large text).
		constexpr auto selection_text_contrast   = 4.5;
		constexpr auto selection_colour_contrast = 3.0;
		/// [[BPR-0783]]. The one host a chip never repeats.
		constexpr auto default_host = QLatin1StringView{ "github.com" };
		/// Between a login and the host it is not on by default.
		constexpr auto chip_host_separator = QLatin1StringView{ " on " };

		[[nodiscard]] auto contrast(const QColor& aOne, const QColor& aOther) -> double
		{
			return contrast_ratio(to_appearance_color(aOne), to_appearance_color(aOther));
		}

		[[nodiscard]] auto secondary_font(const QFont& aFont) -> QFont
		{
			auto font = aFont;
			if (font.pointSizeF() > 0.0) {
				font.setPointSizeF(font.pointSizeF() * secondary_scale);
			} else if (font.pixelSize() > 0) {
				font.setPixelSize(std::max(1, static_cast<int>(std::lround(font.pixelSize() * secondary_scale))));
			}
			return font;
		}

		[[nodiscard]] auto style_of(const QStyleOptionViewItem& aOption) -> QStyle*
		{
			return aOption.widget != nullptr ? aOption.widget->style() : QApplication::style();
		}

		[[nodiscard]] auto row_width(const QStyleOptionViewItem& aOption) -> int
		{
			if (aOption.rect.width() > 0) {
				return aOption.rect.width();
			}
			if (const auto* const view = qobject_cast<const QAbstractItemView*>(aOption.widget);
				view != nullptr && view->viewport()->width() > 0) {
				return view->viewport()->width();
			}
			constexpr auto fallbackCharacters = 60;
			return QFontMetrics{ aOption.font }.averageCharWidth() * fallbackCharacters;
		}

		[[nodiscard]] auto has_hairline(const QModelIndex& aIndex) -> bool
		{
			return aIndex.isValid() && aIndex.model() != nullptr
				&& aIndex.row() + 1 < aIndex.model()->rowCount(aIndex.parent());
		}

		/// [[BPR-1338]]. What QToolButton asks of its style for an icon-only
		/// button at the small icon size.
		[[nodiscard]] auto icon_action_size(const QStyleOptionViewItem& aOption) -> QSize
		{
			auto* const style      = style_of(aOption);
			const auto  side       = style->pixelMetric(QStyle::PM_SmallIconSize, nullptr, aOption.widget);
			auto        button     = QStyleOptionToolButton{ };
			button.font            = aOption.font;
			button.palette         = aOption.palette;
			button.direction       = aOption.direction;
			button.iconSize        = QSize{ side, side };
			button.toolButtonStyle = Qt::ToolButtonIconOnly;
			button.subControls     = QStyle::SC_ToolButton;
			button.rect            = QRect{ 0, 0, side, side };
			return style->sizeFromContents(QStyle::CT_ToolButton, &button, QSize{ side, side }, aOption.widget);
		}

		/// The labelled action's extent, or the icon action's where there is none.
		[[nodiscard]] auto row_action_size(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) -> QSize;

		[[nodiscard]] auto action_size(const QStyleOptionViewItem& aOption, const QString& aText) -> QSize
		{
			if (aText.isEmpty()) {
				return { };
			}
			// What QToolButton asks of its style for a text-only button.
			const auto metrics  = QFontMetrics{ aOption.font };
			auto       textSize = metrics.size(Qt::TextShowMnemonic, aText);
			textSize.setWidth(textSize.width() + (metrics.horizontalAdvance(QLatin1Char{ ' ' }) * 2));
			auto button            = QStyleOptionToolButton{ };
			button.font            = aOption.font;
			button.palette         = aOption.palette;
			button.direction       = aOption.direction;
			button.text            = aText;
			button.toolButtonStyle = Qt::ToolButtonTextOnly;
			button.subControls     = QStyle::SC_ToolButton;
			button.rect            = QRect{ QPoint{ }, textSize };
			return style_of(aOption)->sizeFromContents(QStyle::CT_ToolButton, &button, textSize, aOption.widget);
		}

		auto row_action_size(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) -> QSize
		{
			if (const auto action = aIndex.data(home_row_role::row_action).toString(); !action.isEmpty()) {
				return action_size(aOption, action);
			}
			if (!aIndex.data(home_row_role::icon_action).toString().isEmpty()) {
				return icon_action_size(aOption);
			}
			return { };
		}

		/// [[BPR-1718]]. The verdict chip's mark: a check for an approval,
		/// a plus over a minus for a change request, the comment bubble for
		/// comments only.
		void draw_verdict_mark(QPainter& aPainter, const QRect& aRect, const core::my_review_verdict aVerdict, const QColor& aInk)
		{
			if (aRect.isEmpty()) {
				return;
			}
			if (aVerdict == core::my_review_verdict::commented) {
				draw_home_comment_mark(aPainter, aRect, aInk);
				return;
			}
			aPainter.save();
			aPainter.setRenderHint(QPainter::Antialiasing, true);
			const auto side   = static_cast<qreal>(std::min(aRect.width(), aRect.height()));
			const auto stroke = std::max(qreal{ 1.25 }, side / 6.5);
			const auto box    = QRectF{ aRect.topLeft(), QSizeF{ side, side } }.adjusted(stroke / 2.0, stroke / 2.0, -stroke / 2.0, -stroke / 2.0);
			aPainter.setPen(QPen{ aInk, stroke, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin });
			aPainter.setBrush(Qt::NoBrush);
			if (aVerdict == core::my_review_verdict::approved) {
				auto check = QPainterPath{ };
				check.moveTo(box.left(), box.top() + (box.height() * 0.55));
				check.lineTo(box.left() + (box.width() * 0.36), box.bottom() - (box.height() * 0.08));
				check.lineTo(box.right(), box.top() + (box.height() * 0.1));
				aPainter.drawPath(check);
			} else if (aVerdict == core::my_review_verdict::changes_requested) {
				const auto centre = box.center().x();
				const auto arm    = box.width() * 0.3;
				const auto plus   = box.top() + (box.height() * 0.3);
				aPainter.drawLine(QPointF{ centre - arm, plus }, QPointF{ centre + arm, plus });
				aPainter.drawLine(QPointF{ centre, plus - arm }, QPointF{ centre, plus + arm });
				aPainter.drawLine(QPointF{ centre - arm, box.bottom() }, QPointF{ centre + arm, box.bottom() });
			}
			aPainter.restore();
		}

		/// \brief Lays a text out at a width. `aLead` is room kept at the start
		/// of the first line only, for a chip the line begins with
		/// ([[BPR-1718]]); `aLeadHeight` is that chip's height, which the
		/// first line is centred on and the second starts below.
		[[nodiscard]] auto lay_out(
			QTextLayout&                           aLayout,
			const QString&                         aText,
			const QFont&                           aFont,
			const int                              aWidth,
			const QList<QTextLayout::FormatRange>& aFormats,
			const int                              aLead       = 0,
			const int                              aLeadHeight = 0) -> int
		{
			aLayout.setText(aText);
			aLayout.setFont(aFont);
			auto option = QTextOption{ };
			option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
			aLayout.setTextOption(option);
			aLayout.setFormats(aFormats);
			aLayout.beginLayout();
			auto height = qreal{ 0.0 };
			auto first  = true;
			for (auto line = aLayout.createLine(); line.isValid(); line = aLayout.createLine()) {
				if (first && aLead > 0) {
					line.setLineWidth(static_cast<qreal>(std::max(1, aWidth - aLead)));
					const auto inset = std::max(qreal{ 0.0 }, (static_cast<qreal>(aLeadHeight) - line.height()) / 2.0);
					line.setPosition(QPointF{ static_cast<qreal>(aLead), inset });
					height = std::max(static_cast<qreal>(aLeadHeight), inset + line.height());
				} else {
					line.setLineWidth(static_cast<qreal>(aWidth));
					line.setPosition(QPointF{ 0.0, height });
					height += line.height();
				}
				first = false;
			}
			aLayout.endLayout();
			return static_cast<int>(std::ceil(height));
		}

		/// \brief A run of a row's text, by UTF-16 start and length.
		using text_run = std::pair<int, int>;

		/// \brief [[BPR-1865]]. A role's marked runs, as the filter answered them.
		[[nodiscard]] auto marks_of(const QModelIndex& aIndex, const int aRole) -> std::vector<text_run>
		{
			auto runs = std::vector<text_run>{ };
			for (const auto& value : aIndex.data(aRole).toList()) {
				const auto point = value.toPoint();
				if (point.y() > 0) {
					runs.emplace_back(point.x(), point.y());
				}
			}
			return runs;
		}

		/// \brief Moves runs of one text into another that holds `aFirst` to
		/// `aEnd` of it at `aAt`, keeping only what falls in that part.
		void place_runs(std::vector<text_run>& aInto, const std::vector<text_run>& aRuns, const int aFirst, const int aEnd, const int aAt)
		{
			for (const auto& [start, length] : aRuns) {
				const auto begin = std::max(start, aFirst);
				const auto end   = std::min(start + length, aEnd);
				if (begin < end) {
					aInto.emplace_back(aAt + begin - aFirst, end - begin);
				}
			}
		}

		/// \brief Where runs of a laid-out text stand: one rectangle per run
		/// and line, relative to the text's own origin.
		void run_rects(const QTextLayout& aLayout, const std::vector<text_run>& aRuns, const QPointF aOrigin, std::vector<QRectF>& aInto)
		{
			for (const auto& [start, length] : aRuns) {
				for (auto index = 0; index < aLayout.lineCount(); ++index) {
					const auto line  = aLayout.lineAt(index);
					const auto begin = std::max(start, line.textStart());
					const auto end   = std::min(start + length, line.textStart() + line.textLength());
					if (begin >= end) {
						continue;
					}
					const auto left  = line.cursorToX(begin);
					const auto right = line.cursorToX(end);
					aInto.emplace_back(aOrigin.x() + std::min(left, right), aOrigin.y() + line.y(), std::abs(right - left), line.height());
				}
			}
		}

		/// \brief One row's text, laid out for the width it is drawn at.
		///
		/// \details Coordinates are relative to the row's top-left corner. The
		/// same measurement serves the size hint, the painting, the action's
		/// place and the reason word's place, so they cannot disagree.
		class row_layout final
		{
		public:
			row_layout(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex, const bool aMarks, const QColor& aReasonInk,
					   const home_row_open* const aOpen = nullptr, const QColor& aAuthorInk = QColor{ })
			{
				const auto identity = aIndex.data(home_row_role::identity).toString();
				const auto title    = aIndex.data(home_row_role::title).toString();
				const auto why      = aIndex.data(home_row_role::why).toString();
				const auto reason   = aIndex.data(home_row_role::reason_word).toString();
				Time                = aIndex.data(home_row_role::time).toString();
				Progress            = aIndex.data(home_row_role::progress).toString();
				Chip                = aIndex.data(home_row_role::account_chip).toString();
				Size                = aIndex.data(home_row_role::size).toString();
				Age                 = aIndex.data(home_row_role::age).toString();
				Comments            = aIndex.data(home_row_role::comments).toString();
				// [[BPR-1365]]. The review this window has open says so in a word.
				Tag = aIndex.data(home_row_role::reviewing).toBool() ? home_reviewing_text() : QString{ };
				// RFC-BPR-0108 (X02, X03). Draft is GitHub's; a row whose local
				// draft holds something GitHub does not have says so in the
				// same chip, so it stays one row. The owner's word, 2026-12-07
				// ([[BPR-2550]]): "Yeah, unpublish sounds correct."
				const auto unpublished = aIndex.data(home_row_role::local_preparation).toBool();
				Draft                  = aIndex.data(home_row_role::draft).toBool() ? (unpublished ? home_draft_unpublished_text() : QStringLiteral("Draft"))
																					: (unpublished ? home_unpublished_text() : QString{ });
				// RFC-BPR-0138 as amended 2026-12-08 ([[BPR-2553]]). The owner:
				// "Should probably give the main cards a babysit chip as well."
				Babysat = aIndex.data(home_row_role::babysat).toBool() ? home_babysitting_chip_text() : QString{ };
				// [[BPR-1718]]. My verdict leads the second line in a chip.
				Verdict      = aIndex.data(home_row_role::verdict).toString();
				VerdictState = static_cast<core::my_review_verdict>(aIndex.data(home_row_role::verdict_state).toInt());
				VerdictStale = aIndex.data(home_row_role::verdict_stale).toBool();
				// [[BPR-1357]]. The row a pull request is being opened from says
				// so in place of why it is listed, behind a mark, and offers
				// Cancel or Retry while its hover action is hidden.
				const auto* const open = aOpen != nullptr && aOpen->Phase != home_row_open_phase::none && !aOpen->Identity.isEmpty()
						&& identity == aOpen->Identity
					? aOpen
					: nullptr;
				Opening                = open != nullptr;
				OpenAction             = open != nullptr ? open->Action : QString{ };

				// The title leads: it is what a reviewer reads a row by. The
				// repository and number follow at the head of the quieter second
				// line, unless there is no title for them to follow.
				// [[BPR-1414]]. The author follows in the line's full ink, on every
				// row, so a login is always found in the same place.
				const auto shownData = aIndex.data(home_row_role::shown_identity);
				const auto shown     = shownData.isValid() ? shownData.toString() : identity;
				const auto author    = aIndex.data(home_row_role::author).toString();
				First                = title.isEmpty() ? identity : title;
				Second               = open != nullptr ? open->Line : why;
				auto byline          = title.isEmpty() ? QString{ } : shown;
				auto authorStart     = -1;
				if (!author.isEmpty()) {
					byline += byline.isEmpty() ? QStringLiteral("by ") : QStringLiteral(" by ");
					authorStart = static_cast<int>(byline.size());
					byline += author;
				}
				if (!Opening && !byline.isEmpty()) {
					Second = Second.isEmpty() ? byline : byline + identity_separator + Second;
				} else {
					authorStart = -1;
				}
				// [[BPR-1865]]. What the filter matched: the title's runs on the
				// first line (or the identity's where it stands in for the
				// title), and on the second the identity's runs where it shows
				// them and the author's.
				const auto identityMarks = marks_of(aIndex, home_row_role::identity_marks);
				if (title.isEmpty()) {
					place_runs(FirstMarks, identityMarks, 0, static_cast<int>(identity.size()), 0);
				} else {
					place_runs(FirstMarks, marks_of(aIndex, home_row_role::title_marks), 0, static_cast<int>(title.size()), 0);
					if (!Opening && identity.endsWith(shown)) {
						const auto hidden = static_cast<int>(identity.size() - shown.size());
						place_runs(SecondMarks, identityMarks, hidden, static_cast<int>(identity.size()), 0);
					}
				}
				if (authorStart >= 0) {
					place_runs(SecondMarks, marks_of(aIndex, home_row_role::author_marks), 0, static_cast<int>(author.size()), authorStart);
				}
				if (!reason.isEmpty() && !Opening) {
					if (!Second.isEmpty()) {
						Second += QLatin1Char{ ' ' };
					}
					ReasonStart  = static_cast<int>(Second.size());
					ReasonLength = static_cast<int>(reason.size());
					Second += reason;
				}

				SideFont                    = secondary_font(aOption.font);
				const auto sideMetrics      = QFontMetrics{ SideFont };
				SideLineHeight              = sideMetrics.height();
				const auto actionExtent     = row_action_size(aOption, aIndex);
				const auto openActionExtent = Opening ? action_size(aOption, OpenAction) : QSize{ };
				// [[BPR-2627]]. Keep the GitHub icon's column on every queue
				// row with figures. A longer action goes before the figures.
				const auto labelled    = !aIndex.data(home_row_role::row_action).toString().isEmpty();
				const auto hasIcon     = !aIndex.data(home_row_role::icon_action).toString().isEmpty();
				const auto beforeFacts = labelled && hasIcon && (!Size.isEmpty() || !Age.isEmpty() || !Comments.isEmpty());
				// [[BPR-1843]]. Recently viewed keeps its icon beside its time.
				const auto iconBeside  = !labelled && hasIcon && (!Time.isEmpty() || !Progress.isEmpty());
				const auto actionWidth = iconBeside ? actionExtent.width() : 0;
				const auto sideAction  = beforeFacts ? icon_action_size(aOption) : actionExtent;
				SideWidth              = std::max({ sideMetrics.horizontalAdvance(Time), sideMetrics.horizontalAdvance(Progress), iconBeside ? 0 : sideAction.width() });
				// [[BPR-0783]]. The account chip: a round initial tile and the
				// login, at the row's right before the time.
				const auto chipExtent = home_chip_size(SideFont, Chip);
				ChipWidth             = chipExtent.width();
				ChipHeight            = chipExtent.height();
				TagWidth              = Tag.isEmpty() ? 0 : sideMetrics.horizontalAdvance(Tag) + (tag_pad_x * 2);
				// [[BPR-1407]]. Tabular figures, so the counts right-aligned in
				// this column line up from row to row.
				FactsFont = SideFont;
				FactsFont.setFeature(QFont::Tag{ "tnum" }, 1U);
				const auto factsMetrics = QFontMetrics{ FactsFont };
				// The second line: the age, a space, then the comment icon and
				// its count. The icon is as tall as the figures' capitals.
				IconExtent   = Comments.isEmpty() ? 0 : factsMetrics.capHeight() + 2;
				IconGap      = factsMetrics.horizontalAdvance(QLatin1Char{ ' ' });
				AgeWidth     = factsMetrics.horizontalAdvance(Age);
				HistoryWidth = AgeWidth + (Age.isEmpty() || Comments.isEmpty() ? 0 : factsMetrics.horizontalAdvance(QStringLiteral("  ")))
					+ (Comments.isEmpty() ? 0 : IconExtent + IconGap + factsMetrics.horizontalAdvance(Comments));
				FactsWidth      = std::max(factsMetrics.horizontalAdvance(Size), HistoryWidth);
				FactsLineHeight = Size.isEmpty() && HistoryWidth == 0 ? 0 : factsMetrics.height();
				FactsAscent     = factsMetrics.ascent();
				FactsCapHeight  = factsMetrics.capHeight();
				TagHeight       = Tag.isEmpty() ? 0 : SideLineHeight + (tag_pad_y * 2);

				Width            = row_width(aOption);
				TextLeft         = home_row_delegate::inset + (aMarks ? home_row_delegate::mark_width : 0);
				const auto right = Width - home_row_delegate::inset;
				SideLeft         = right - (actionWidth > 0 ? actionWidth + home_row_delegate::column_gap : 0) - SideWidth;
				// [[BPR-1407]]. The facts sit beside the side column, which keeps
				// the hover action's place, so the action never covers a figure
				// and the column's right edge is the same on every row.
				FactsLeft = SideLeft - (SideWidth > 0 && FactsWidth > 0 ? home_row_delegate::column_gap : 0) - FactsWidth;
				ChipLeft  = FactsLeft - ((SideWidth > 0 || FactsWidth > 0) && ChipWidth > 0 ? home_row_delegate::column_gap : 0) - ChipWidth;
				TagLeft   = ChipLeft - ((SideWidth > 0 || FactsWidth > 0 || ChipWidth > 0) && TagWidth > 0 ? home_row_delegate::column_gap : 0) - TagWidth;
				// [[BPR-1505]]. Opening replaces the hover action with Cancel or
				// Retry. Both use the same space before the tags and figures.
				const auto hasTrailing  = SideWidth > 0 || FactsWidth > 0 || ChipWidth > 0 || TagWidth > 0;
				const auto leadingWidth = beforeFacts && !Opening ? actionExtent.width() : openActionExtent.width();
				OpenActionLeft          = TagLeft - (hasTrailing && leadingWidth > 0 ? home_row_delegate::column_gap : 0) - leadingWidth;
				ActionLeft              = beforeFacts ? OpenActionLeft : right - actionExtent.width();
				const auto textRight    = hasTrailing || leadingWidth > 0 ? OpenActionLeft - home_row_delegate::column_gap : right;
				TextWidth               = std::max(1, textRight - TextLeft);
				DraftWidth              = Draft.isEmpty() ? 0 : QFontMetrics{ aOption.font }.horizontalAdvance(Draft) + tag_pad_x * 2;
				DraftHeight             = Draft.isEmpty() ? 0 : QFontMetrics{ aOption.font }.height() + tag_pad_y * 2;
				BabysatLeft             = DraftWidth > 0 ? DraftWidth + open_mark_gap : 0;
				BabysatWidth            = Babysat.isEmpty() ? 0 : QFontMetrics{ aOption.font }.horizontalAdvance(Babysat) + tag_pad_x * 2;
				BabysatHeight           = Babysat.isEmpty() ? 0 : QFontMetrics{ aOption.font }.height() + tag_pad_y * 2;
				FirstIndent             = BabysatWidth > 0 ? BabysatLeft + BabysatWidth + open_mark_gap : BabysatLeft;

				auto leadFormat   = QTextLayout::FormatRange{ };
				leadFormat.start  = 0;
				leadFormat.length = static_cast<int>(First.size());
				leadFormat.format.setFontWeight(QFont::DemiBold);
				FirstHeight = std::max({ DraftHeight, BabysatHeight, lay_out(FirstLayout, First, aOption.font, std::max(1, TextWidth - FirstIndent), { leadFormat }) });

				auto secondFormats = QList<QTextLayout::FormatRange>{ };
				if (authorStart >= 0 && aAuthorInk.isValid()) {
					auto authorFormat   = QTextLayout::FormatRange{ };
					authorFormat.start  = authorStart;
					authorFormat.length = static_cast<int>(author.size());
					authorFormat.format.setForeground(aAuthorInk);
					secondFormats.push_back(authorFormat);
				}
				// The quiet line's matched characters rise to the full ink.
				for (const auto& [start, length] : SecondMarks) {
					if (aAuthorInk.isValid()) {
						auto markFormat   = QTextLayout::FormatRange{ };
						markFormat.start  = start;
						markFormat.length = length;
						markFormat.format.setForeground(aAuthorInk);
						secondFormats.push_back(markFormat);
					}
				}
				if (ReasonStart >= 0) {
					auto reasonFormat   = QTextLayout::FormatRange{ };
					reasonFormat.start  = ReasonStart;
					reasonFormat.length = ReasonLength;
					reasonFormat.format.setFontWeight(QFont::DemiBold);
					if (aReasonInk.isValid()) {
						reasonFormat.format.setForeground(aReasonInk);
					}
					secondFormats.push_back(reasonFormat);
				}
				// The open row's line is set at the first line's size, behind a
				// mark as tall as that line: it is what the reviewer is waiting on.
				const auto& secondFont = Opening ? aOption.font : SideFont;
				MarkExtent             = Opening ? QFontMetrics{ aOption.font }.height() : 0;
				// [[BPR-1718]]. The verdict chip begins the line, and the
				// line wraps back under it to the row's left edge, so a narrow row
				// keeps its width for the text; the opening row's line replaces
				// the whole second line.
				if (Opening) {
					Verdict.clear();
				}
				VerdictMark   = Verdict.isEmpty() || VerdictState == core::my_review_verdict::dismissed ? 0 : sideMetrics.capHeight() + 2;
				VerdictWidth  = Verdict.isEmpty() ? 0 : sideMetrics.horizontalAdvance(Verdict) + (tag_pad_x * 2) + (VerdictMark > 0 ? VerdictMark + verdict_mark_gap : 0);
				VerdictHeight = Verdict.isEmpty() ? 0 : SideLineHeight + (tag_pad_y * 2);
				// A row too narrow to begin its line beside the chip gives the
				// chip a line of its own, with the text below at the full width.
				VerdictStacked        = VerdictWidth > 0 && TextWidth - VerdictWidth - open_mark_gap < sideMetrics.averageCharWidth() * verdict_beside_characters;
				SecondIndent          = Opening ? MarkExtent + open_mark_gap : 0;
				const auto lead       = VerdictWidth > 0 && !VerdictStacked ? VerdictWidth + open_mark_gap : 0;
				const auto secondText = Second.isEmpty() ? 0 : lay_out(SecondLayout, Second, secondFont, std::max(1, TextWidth - SecondIndent), secondFormats, lead, lead > 0 ? VerdictHeight : 0);
				SecondTextOffset      = VerdictStacked && secondText > 0 ? VerdictHeight + home_row_delegate::line_gap : 0;
				SecondHeight          = VerdictStacked ? SecondTextOffset + std::max(secondText, secondText > 0 ? 0 : VerdictHeight) : std::max(VerdictHeight, secondText);

				// A row whose second line is empty still makes room for its history.
				const auto secondExtent = std::max(SecondHeight, HistoryWidth == 0 ? 0 : FactsLineHeight);
				const auto content      = (home_row_delegate::vertical_padding * 2) + FirstHeight
					+ (secondExtent > 0 ? home_row_delegate::line_gap + secondExtent : 0);
				const auto sideLines = (Time.isEmpty() ? 0 : 1) + (Progress.isEmpty() ? 0 : 1);
				const auto side      = (home_row_delegate::vertical_padding * 2)
					+ std::max({ sideLines * SideLineHeight, actionExtent.height(), openActionExtent.height(), ChipHeight, TagHeight });
				RowHeight   = std::max({ home_row_delegate::minimum_row_height, content, side });
				TotalHeight = RowHeight + (has_hairline(aIndex) ? home_row_delegate::hairline : 0);
				ContentTop  = ((RowHeight - content) / 2) + home_row_delegate::vertical_padding;
				SecondTop   = ContentTop + FirstHeight + home_row_delegate::line_gap;
				// [[BPR-1718]]. Below the verdict chip when it has a line of its own.
				SecondTextTop = SecondTop + SecondTextOffset;
				// Each fact shares a baseline with the line it is about.
				const auto baseline = [this](const QTextLayout& aLayout, const int aTop) {
					return aLayout.lineCount() > 0 ? aTop + static_cast<int>(std::lround(aLayout.lineAt(0).y() + aLayout.lineAt(0).ascent())) - FactsAscent : aTop;
				};
				SizeTop    = baseline(FirstLayout, ContentTop);
				HistoryTop = baseline(SecondLayout, SecondTextTop);
			}

			row_layout(const row_layout&)                    = delete;
			auto operator=(const row_layout&) -> row_layout& = delete;
			row_layout(row_layout&&)                         = delete;
			auto operator=(row_layout&&) -> row_layout&      = delete;
			~row_layout()                                    = default;

			[[nodiscard]] auto reason_rect() const -> QRect
			{
				auto result = QRect{ };
				if (ReasonStart < 0) {
					return result;
				}
				const auto reasonEnd = ReasonStart + ReasonLength;
				for (auto index = 0; index < SecondLayout.lineCount(); ++index) {
					const auto line  = SecondLayout.lineAt(index);
					const auto start = std::max(ReasonStart, line.textStart());
					const auto end   = std::min(reasonEnd, line.textStart() + line.textLength());
					if (start >= end) {
						continue;
					}
					const auto left  = line.cursorToX(start);
					const auto right = line.cursorToX(end);
					result |= QRectF{ static_cast<qreal>(TextLeft) + std::min(left, right),
									  static_cast<qreal>(SecondTextTop) + line.y(),
									  std::abs(right - left),
									  line.height() }
								  .toAlignedRect();
				}
				return result;
			}

			/// \brief [[BPR-1865]]. The filter's marks, relative to the row's top-left.
			[[nodiscard]] auto mark_rects() const -> std::vector<QRectF>
			{
				auto rects = std::vector<QRectF>{ };
				run_rects(FirstLayout, FirstMarks, QPointF{ static_cast<qreal>(TextLeft + FirstIndent), static_cast<qreal>(ContentTop) }, rects);
				if (!Opening) {
					run_rects(SecondLayout, SecondMarks, QPointF{ static_cast<qreal>(TextLeft + SecondIndent), static_cast<qreal>(SecondTextTop) }, rects);
				}
				for (auto& rect : rects) {
					rect.adjust(-mark_pad_x, 0.0, mark_pad_x, 0.0);
				}
				return rects;
			}

			[[nodiscard]] auto lines() const -> QStringList
			{
				auto result = QStringList{ };
				for (auto index = 0; index < FirstLayout.lineCount(); ++index) {
					const auto line = FirstLayout.lineAt(index);
					result.push_back(First.mid(line.textStart(), line.textLength()));
				}
				for (auto index = 0; index < SecondLayout.lineCount(); ++index) {
					const auto line = SecondLayout.lineAt(index);
					result.push_back(Second.mid(line.textStart(), line.textLength()));
				}
				return result;
			}

			QString     First;
			QString     Second;
			QString     OpenAction;
			bool        Opening      = false;
			int         MarkExtent   = 0;
			int         SecondIndent = 0;
			QString     Time;
			QString     Progress;
			QString     Chip;
			QString     Size;
			QString     Age;
			QString     Comments;
			QFont       FactsFont;
			int         IconExtent      = 0;
			int         IconGap         = 0;
			int         AgeWidth        = 0;
			int         HistoryWidth    = 0;
			int         FactsCapHeight  = 0;
			int         FactsWidth      = 0;
			int         FactsLineHeight = 0;
			int         FactsAscent     = 0;
			int         FactsLeft       = 0;
			int         SizeTop         = 0;
			int         HistoryTop      = 0;
			QString     Tag;
			QString     Draft;
			int         DraftWidth = 0;
			QString     Babysat;
			int         BabysatLeft   = 0;
			int         BabysatWidth  = 0;
			int         BabysatHeight = 0;
			int         DraftHeight   = 0;
			int         FirstIndent   = 0;
			QFont       SideFont;
			QTextLayout FirstLayout;
			QTextLayout SecondLayout;
			int         ReasonStart    = -1;
			int         ReasonLength   = 0;
			int         SideLineHeight = 0;
			int         SideWidth      = 0;
			int         ActionLeft     = 0;
			int         ChipWidth      = 0;
			int         ChipHeight     = 0;
			int         Width          = 0;
			int         TextLeft       = 0;
			int         TextWidth      = 1;
			int         SideLeft       = 0;
			int         ChipLeft       = 0;
			int         TagWidth       = 0;
			int         TagHeight      = 0;
			int         TagLeft        = 0;
			int         OpenActionLeft = 0;
			int         FirstHeight    = 0;
			int         SecondHeight   = 0;
			int         RowHeight      = 0;
			int         TotalHeight    = 0;
			int         ContentTop     = 0;
			int         SecondTop      = 0;

			// [[BPR-1718]]. My verdict's chip and where the second line's
			// text starts below it when the chip takes a line of its own.
			QString                 Verdict;
			core::my_review_verdict VerdictState     = core::my_review_verdict::none;
			bool                    VerdictStale     = false;
			bool                    VerdictStacked   = false;
			int                     VerdictMark      = 0;
			int                     VerdictWidth     = 0;
			int                     VerdictHeight    = 0;
			int                     SecondTextOffset = 0;
			int                     SecondTextTop    = 0;

			// [[BPR-1865]]. The filter's matched runs, in `First` and `Second`.
			std::vector<text_run> FirstMarks;
			std::vector<text_run> SecondMarks;
		};
	} // namespace

	auto home_state_colours::for_group(const home_group aGroup) const -> QColor
	{
		switch (aGroup) {
		case home_group::needs_you:
			return NeedsMe;
		case home_group::my_pull_requests:
			return MyPullRequests;
		case home_group::waiting_on_others:
			return WaitingOnOthers;
		case home_group::ignored:
			return { };
		case home_group::following:
			break;
		}
		return Following;
	}

	auto home_state_colours_for(const appearance_profile& aProfile) -> home_state_colours
	{
		return home_state_colours{
			.NeedsMe         = aProfile.attention_color(attention_tone::needs_me),
			.WaitingOnOthers = aProfile.attention_color(attention_tone::waiting_on_others),
			.Following       = aProfile.attention_color(attention_tone::following),
			.MyPullRequests  = aProfile.attention_color(attention_tone::my_pull_requests),
			.Failure         = aProfile.color(core::appearance_role::state_defect),
			.Added           = aProfile.color(core::appearance_role::state_accepted),
			.Removed         = aProfile.color(core::appearance_role::state_defect),
			.Confirmed       = aProfile.color(core::appearance_role::state_accepted),
		};
	}

	auto home_state_colours::for_tone(const home_row_tone aTone) const -> QColor
	{
		switch (aTone) {
		case home_row_tone::needs_me:          return NeedsMe;
		case home_row_tone::waiting_on_others: return WaitingOnOthers;
		case home_row_tone::confirmed:         return Confirmed;
		case home_row_tone::error:             return Failure;
		case home_row_tone::my_pull_requests:  break;
		}
		return MyPullRequests;
	}

	auto mix_colour(const QColor& aTone, const QColor& aGround, const qreal aStrength) -> QColor
	{
		const auto strength = std::clamp(aStrength, qreal{ 0.0 }, qreal{ 1.0 });
		const auto tone     = aTone.toRgb();
		const auto ground   = aGround.toRgb();
		const auto channel  = [strength](const float aTo, const float aFrom) {
			return static_cast<float>(aFrom + ((aTo - aFrom) * strength));
		};
		return QColor::fromRgbF(
			channel(tone.redF(), ground.redF()),
			channel(tone.greenF(), ground.greenF()),
			channel(tone.blueF(), ground.blueF()),
			ground.alphaF());
	}

	auto home_focus_ring(const QPalette& aPalette, const QPalette::ColorGroup aGroup, const QColor& aGround) -> QColor
	{
		const auto highlight = aPalette.color(aGroup, QPalette::Highlight);
		const auto text      = aPalette.color(aGroup, QPalette::Text);
		const auto steps     = static_cast<int>(std::lround(1.0 / home_strength::selection_step));
		for (auto step = 0; step <= steps; ++step) {
			const auto candidate = mix_colour(text, highlight, step * home_strength::selection_step);
			if (contrast(candidate, aGround) >= selection_colour_contrast) {
				return candidate;
			}
		}
		return text;
	}

	auto home_selection_ground(
		const QPalette&            aPalette,
		const QPalette::ColorGroup aGroup,
		const bool                 aFocused,
		const home_state_colours&  aColours) -> QColor
	{
		const auto highlight = aPalette.color(aGroup, QPalette::Highlight);
		const auto base      = aPalette.color(aGroup, QPalette::Base);
		const auto inks      = std::array{
			std::pair{ aPalette.color(aGroup, QPalette::Text), selection_text_contrast },
			std::pair{ aPalette.color(aGroup, QPalette::PlaceholderText), selection_colour_contrast },
			std::pair{ aColours.NeedsMe, selection_colour_contrast },
			std::pair{ aColours.WaitingOnOthers, selection_colour_contrast },
			std::pair{ aColours.Following, selection_colour_contrast },
			std::pair{ aColours.MyPullRequests, selection_colour_contrast },
			std::pair{ aColours.Failure, selection_colour_contrast },
			std::pair{ aColours.Added, selection_colour_contrast },
			std::pair{ aColours.Removed, selection_colour_contrast },
			std::pair{ aColours.Confirmed, selection_colour_contrast },
		};
		const auto legible = [&](const QColor& aGround) {
			return std::ranges::all_of(inks, [&](const auto& aInk) {
				const auto& [ink, least] = aInk;
				return !ink.isValid() || contrast(ink, aGround) >= std::min(least, contrast(ink, base));
			});
		};
		// Whole steps down from full strength, so equal palettes give equal grounds.
		const auto steps    = static_cast<int>(std::lround((1.0 - home_strength::selection_least) / home_strength::selection_step));
		auto       strength = home_strength::selection_least;
		for (auto step = 0; step <= steps; ++step) {
			const auto candidate = 1.0 - (step * home_strength::selection_step);
			if (legible(mix_colour(highlight, base, candidate))) {
				strength = candidate;
				break;
			}
		}
		return mix_colour(highlight, base, aFocused ? strength : strength * home_strength::selection_unfocused);
	}

	auto home_chip_ink_for(
		const QPalette& aPalette, const QPalette::ColorGroup aGroup, const bool aSelected) -> home_chip_ink
	{
		if (aSelected) {
			// A selected row is filled by the style; the chip reads in the
			// style's own selected ink rather than inventing a second one.
			const auto ink = aPalette.color(aGroup, QPalette::HighlightedText);
			return { .Label = ink, .Initial = ink, .Tile = QColor{ Qt::transparent }, .Border = ink };
		}
		return {
			.Label   = aPalette.color(aGroup, QPalette::PlaceholderText),
			.Initial = aPalette.color(aGroup, QPalette::Text),
			.Tile    = aPalette.color(aGroup, QPalette::Mid),
			.Border  = aPalette.color(aGroup, QPalette::Mid),
		};
	}

	auto home_tile_initial(const QString& aName) -> QString
	{
		for (const auto character : aName) {
			if (character.isLetterOrNumber()) {
				return QString{ character }.toUpper();
			}
		}
		return QStringLiteral("?");
	}

	auto home_account_chip_text(const QString& aLogin, const QString& aHost) -> QString
	{
		// RFC-BPR-0028: a host is said only where it differs from the default.
		return aHost.isEmpty() || aHost == default_host
			? aLogin
			: aLogin + chip_host_separator + aHost;
	}

	auto home_reviewing_text() -> QString
	{
		return QStringLiteral("Reviewing");
	}

	auto home_reviewing_description() -> QString
	{
		return QStringLiteral("Reviewing in this window");
	}

	auto home_unpublished_text() -> QString
	{
		return QStringLiteral("Unpublished");
	}

	auto home_draft_unpublished_text() -> QString
	{
		return QStringLiteral("Draft, unpublished");
	}

	auto home_babysitting_chip_text() -> QString
	{
		return QStringLiteral("Babysitting");
	}

	auto home_tile_extent(const QFont& aFont) -> int
	{
		return std::max(tile_minimum, QFontMetrics{ aFont }.height());
	}

	auto home_chip_size(const QFont& aFont, const QString& aText) -> QSize
	{
		if (aText.isEmpty()) {
			return { };
		}
		const auto tile = home_tile_extent(aFont);
		return { (chip_inset * 2) + tile + chip_gap + QFontMetrics{ aFont }.horizontalAdvance(aText) + chip_pad,
				 tile + (chip_inset * 2) };
	}

	void draw_home_tile(
		QPainter&            aPainter,
		const QRect&         aRect,
		const QString&       aInitial,
		const bool           aRound,
		const QFont&         aFont,
		const home_chip_ink& aInk)
	{
		if (aRect.isEmpty()) {
			return;
		}
		aPainter.save();
		aPainter.setRenderHint(QPainter::Antialiasing, true);
		const auto filled = aInk.Tile.alpha() != 0;
		aPainter.setPen(filled ? QPen{ Qt::NoPen } : QPen{ aInk.Border, 1.0 });
		aPainter.setBrush(filled ? QBrush{ aInk.Tile } : QBrush{ Qt::NoBrush });
		const auto box = QRectF{ aRect }.adjusted(0.5, 0.5, -0.5, -0.5);
		if (aRound) {
			aPainter.drawEllipse(box);
		} else {
			aPainter.drawRoundedRect(box, tile_radius, tile_radius);
		}
		auto initial = aFont;
		initial.setWeight(QFont::DemiBold);
		if (initial.pointSizeF() > 0.0) {
			initial.setPointSizeF(initial.pointSizeF() * tile_initial_scale);
		} else if (initial.pixelSize() > 0) {
			initial.setPixelSize(std::max(1, static_cast<int>(std::lround(initial.pixelSize() * tile_initial_scale))));
		}
		aPainter.setFont(initial);
		aPainter.setPen(aInk.Initial);
		aPainter.drawText(aRect, Qt::AlignCenter, aInitial);
		aPainter.restore();
	}

	void draw_home_chip(
		QPainter&                      aPainter,
		const QRect&                   aRect,
		const QString&                 aText,
		const QFont&                   aFont,
		const home_chip_ink&           aInk,
		const identity_avatar_grounds& aGrounds)
	{
		if (aText.isEmpty() || aRect.isEmpty()) {
			return;
		}
		aPainter.save();
		aPainter.setRenderHint(QPainter::Antialiasing, true);
		const auto pill = QRectF{ aRect }.adjusted(0.5, 0.5, -0.5, -0.5);
		aPainter.setPen(QPen{ aInk.Border, 1.0 });
		aPainter.setBrush(Qt::NoBrush);
		aPainter.drawRoundedRect(pill, pill.height() / 2.0, pill.height() / 2.0);
		const auto tile = home_tile_extent(aFont);
		// [[BPR-1583]]. The account's own avatar; the login is the text before
		// " on host", and a login has no space.
		const auto separator = aText.indexOf(chip_host_separator);
		const auto login     = separator < 0 ? aText : aText.left(separator);
		paint_identity_avatar(aPainter, QRectF{ QRect{ aRect.left() + chip_inset, aRect.top() + chip_inset, tile, tile } }.adjusted(0.5, 0.5, -0.5, -0.5),
							  { .Identity = login, .Generated = true }, aGrounds, aFont);
		const auto left = aRect.left() + chip_inset + tile + chip_gap;
		aPainter.setFont(aFont);
		aPainter.setPen(aInk.Label);
		// Never elided: the login is remote literal text, so the chip asked for
		// the width it needs and the row's own text yielded instead.
		aPainter.drawText(QRect{ left, aRect.top(), std::max(0, aRect.right() - left), aRect.height() },
						  Qt::AlignLeft | Qt::AlignVCenter,
						  aText);
		aPainter.restore();
	}

	home_row_delegate::home_row_delegate(QObject* const aParent)
		: QStyledItemDelegate{ aParent }
	{
	}

	void home_row_delegate::set_state_colours(const home_state_colours& aColours)
	{
		Colours = aColours;
	}

	auto home_row_delegate::state_colours() const noexcept -> const home_state_colours&
	{
		return Colours;
	}

	void home_row_delegate::set_marks(const bool aMarks)
	{
		Marks = aMarks;
	}

	auto home_row_delegate::state_colour(const QModelIndex& aIndex) const -> QColor
	{
		const auto state = aIndex.data(home_row_role::state);
		if (!state.isValid()) {
			return { };
		}
		// [[RFC-BPR-0098]]. A pull request of mine is coloured by its move.
		if (const auto tone = aIndex.data(home_row_role::tone); tone.isValid()) {
			const auto toned = tone.toInt();
			if (toned >= static_cast<int>(home_row_tone::needs_me) && toned <= static_cast<int>(home_row_tone::error)) {
				return Colours.for_tone(static_cast<home_row_tone>(toned));
			}
		}
		const auto value = state.toInt();
		if (value < static_cast<int>(home_group::needs_you) || value > static_cast<int>(home_group::following)) {
			return { };
		}
		return Colours.for_group(static_cast<home_group>(value));
	}

	void home_row_delegate::paint(
		QPainter* const             aPainter,
		const QStyleOptionViewItem& aOption,
		const QModelIndex&          aIndex) const
	{
		auto option = aOption;
		initStyleOption(&option, aIndex);
		const auto  selected = option.state.testFlag(QStyle::State_Selected);
		const auto  group    = !option.state.testFlag(QStyle::State_Enabled) ? QPalette::Disabled
			: option.state.testFlag(QStyle::State_Active)                    ? QPalette::Active
																			 : QPalette::Inactive;
		const auto& colours  = option.palette;
		const auto  tone     = state_colour(aIndex);
		const auto  focused  = option.state.testFlag(QStyle::State_HasFocus);
		// [[BPR-2515]]. A selected row keeps every ink it has at rest: the
		// state's word, the verdict's mark, the size's green and red. The
		// selection is a wash of the palette's selection colour under them,
		// not the style's solid fill, whose one selected-text ink would
		// flatten them all.
		const auto       reasonInk = tone;
		const auto       authorInk = colours.color(group, QPalette::Text);
		const row_layout layout{ option, aIndex, Marks, reasonInk, &Open, authorInk };
		const auto       ground = QRect{ option.rect.left(), option.rect.top(), layout.Width, layout.RowHeight };

		// [[BPR-1365]]. The open review's quiet ground, under the style's: the
		// theme's current-line tint, never its selection. A selected row is the
		// style's to fill.
		if (!selected && !layout.Tag.isEmpty()) {
			aPainter->fillRect(ground, colours.color(group, QPalette::AlternateBase));
		}
		// The style draws the row's ground: hover, selection and focus,
		// natively. Its selection is the row's own selection ground, given as
		// the option's Highlight, so the row's inks stay legible on it.
		const auto selection = home_selection_ground(colours, group, focused, Colours);
		auto       native    = option;
		native.text.clear();
		native.icon = QIcon{ };
		native.features &= ~(QStyleOptionViewItem::HasDisplay | QStyleOptionViewItem::HasDecoration);
		for (const auto each : { QPalette::Active, QPalette::Inactive, QPalette::Disabled }) {
			native.palette.setColor(each, QPalette::Highlight, selection);
		}
		native.rect.setHeight(layout.RowHeight);
		style_of(option)->drawControl(QStyle::CE_ItemViewItem, &native, aPainter, option.widget);
		if (focused) {
			// The keyboard's row also carries a ring in the selection colour,
			// deepened until it shows on the ground, inside the row so the
			// hairline stays its own: the selection alone is now a tint.
			aPainter->save();
			aPainter->setRenderHint(QPainter::Antialiasing, true);
			aPainter->setPen(QPen{ home_focus_ring(colours, group, selected ? selection : colours.color(group, QPalette::Base)), focus_ring_width });
			aPainter->setBrush(Qt::NoBrush);
			const auto edge = focus_ring_inset + (focus_ring_width / 2.0);
			aPainter->drawRoundedRect(QRectF{ ground }.adjusted(edge, edge, -edge, -edge), focus_ring_radius, focus_ring_radius);
			aPainter->restore();
		}

		aPainter->save();
		aPainter->translate(option.rect.topLeft());
		if (Marks && tone.isValid()) {
			aPainter->fillRect(QRect{ 0, 0, mark_width, layout.RowHeight }, tone);
		}
		const auto ink   = colours.color(group, QPalette::Text);
		const auto quiet = colours.color(group, QPalette::PlaceholderText);
		if (const auto marks = layout.mark_rects(); !marks.empty()) {
			// [[BPR-1865]]. A faint plate of the row's own ink under each run the
			// filter matched, drawn before the text so the letters stay crisp.
			auto plate = ink;
			plate.setAlphaF(selected ? mark_selected_strength : mark_strength);
			aPainter->save();
			aPainter->setRenderHint(QPainter::Antialiasing, true);
			aPainter->setPen(Qt::NoPen);
			aPainter->setBrush(plate);
			for (const auto& rect : marks) {
				aPainter->drawRoundedRect(rect, mark_radius, mark_radius);
			}
			aPainter->restore();
		}
		aPainter->setPen(ink);
		layout.FirstLayout.draw(aPainter, QPointF{ static_cast<qreal>(layout.TextLeft + layout.FirstIndent), static_cast<qreal>(layout.ContentTop) });
		if (!layout.Draft.isEmpty()) {
			const auto chip = QRect{ layout.TextLeft, layout.ContentTop, layout.DraftWidth, layout.DraftHeight };
			aPainter->save();
			aPainter->setRenderHint(QPainter::Antialiasing, true);
			aPainter->setPen(QPen{ quiet, 1.0 });
			aPainter->setBrush(Qt::NoBrush);
			aPainter->drawRoundedRect(QRectF{ chip }.adjusted(0.5, 0.5, -0.5, -0.5), tag_radius, tag_radius);
			aPainter->setFont(option.font);
			aPainter->setPen(ink);
			aPainter->drawText(chip, Qt::AlignCenter, layout.Draft);
			aPainter->restore();
		}
		if (!layout.Babysat.isEmpty()) {
			// [[BPR-2553]]. In the accent, not a state's colour: babysitting is
			// mine to have turned on, not where the row is.
			const auto chip   = QRect{ layout.TextLeft + layout.BabysatLeft, layout.ContentTop, layout.BabysatWidth, layout.BabysatHeight };
			const auto accent = option.palette.color(QPalette::Highlight);
			aPainter->save();
			aPainter->setRenderHint(QPainter::Antialiasing, true);
			auto fill = accent;
			fill.setAlphaF(0.14F);
			aPainter->setPen(QPen{ accent, 1.0 });
			aPainter->setBrush(fill);
			aPainter->drawRoundedRect(QRectF{ chip }.adjusted(0.5, 0.5, -0.5, -0.5), tag_radius, tag_radius);
			aPainter->setFont(option.font);
			aPainter->setPen(ink);
			aPainter->drawText(chip, Qt::AlignCenter, layout.Babysat);
			aPainter->restore();
		}
		if (layout.Opening) {
			// [[BPR-1357]]. The line the reviewer waits on, in full ink behind
			// its mark; a failure in the failure ink, which every theme holds at
			// text strength, selected or not.
			const auto failed  = Open.Phase == home_row_open_phase::failed;
			const auto failure = Colours.Failure.isValid() ? Colours.Failure : ink;
			const auto lineInk = failed ? failure : ink;
			const auto mark    = QRect{ layout.TextLeft, layout.SecondTop, layout.MarkExtent, layout.MarkExtent };
			if (failed) {
				draw_home_failure_mark(*aPainter, mark, option.font, lineInk);
			} else {
				// The arc is the line's own ink on a faint ring of it: on Home
				// colour means state, and blue is Waiting on others.
				auto faint = ink;
				faint.setAlphaF(0.25F);
				draw_home_open_mark(*aPainter, mark, Open.Frame, ink, faint);
			}
			aPainter->setPen(lineInk);
			layout.SecondLayout.draw(aPainter, QPointF{ static_cast<qreal>(layout.TextLeft + layout.SecondIndent), static_cast<qreal>(layout.SecondTop) });
		} else {
			if (!layout.Verdict.isEmpty()) {
				// [[BPR-1718]]. My verdict: a thin neutral outline, as the
				// Draft chip's; the mark in the accepted or defect ink while the
				// verdict is on the current head, else quiet, selected or not.
				const auto chip      = QRect{ layout.TextLeft, layout.SecondTop, layout.VerdictWidth, layout.VerdictHeight };
				const auto current   = !layout.VerdictStale;
				const auto accepted  = Colours.Added.isValid() ? Colours.Added : ink;
				const auto defect    = Colours.Removed.isValid() ? Colours.Removed : ink;
				const auto markInk   = current && layout.VerdictState == core::my_review_verdict::approved ? accepted
					: current && layout.VerdictState == core::my_review_verdict::changes_requested         ? defect
																										   : quiet;
				const auto dismissed = layout.VerdictState == core::my_review_verdict::dismissed;
				aPainter->save();
				aPainter->setRenderHint(QPainter::Antialiasing, true);
				aPainter->setPen(QPen{ quiet, 1.0 });
				aPainter->setBrush(Qt::NoBrush);
				aPainter->drawRoundedRect(QRectF{ chip }.adjusted(0.5, 0.5, -0.5, -0.5), tag_radius, tag_radius);
				auto left = chip.left() + tag_pad_x;
				if (layout.VerdictMark > 0) {
					draw_verdict_mark(*aPainter, QRect{ left, chip.top() + ((chip.height() - layout.VerdictMark) / 2), layout.VerdictMark, layout.VerdictMark }, layout.VerdictState, markInk);
					left += layout.VerdictMark + verdict_mark_gap;
				}
				aPainter->setFont(layout.SideFont);
				aPainter->setPen(dismissed ? quiet : ink);
				aPainter->drawText(QRect{ left, chip.top(), std::max(0, chip.right() + 1 - tag_pad_x - left), chip.height() }, Qt::AlignLeft | Qt::AlignVCenter, layout.Verdict);
				aPainter->restore();
			}
			if (!layout.Second.isEmpty()) {
				aPainter->setPen(quiet);
				layout.SecondLayout.draw(aPainter, QPointF{ static_cast<qreal>(layout.TextLeft + layout.SecondIndent), static_cast<qreal>(layout.SecondTextTop) });
			}
		}
		aPainter->setFont(layout.SideFont);
		aPainter->setPen(quiet);
		auto sideTop = layout.ContentTop;
		for (const auto* const text : { &layout.Time, &layout.Progress }) {
			if (text->isEmpty()) {
				continue;
			}
			aPainter->drawText(QRect{ layout.SideLeft, sideTop, layout.SideWidth, layout.SideLineHeight },
							   Qt::AlignRight | Qt::AlignVCenter, *text);
			sideTop += layout.SideLineHeight;
		}
		// [[BPR-1407]]. Beside the title, lines added in green and removed in
		// red with a quiet "/" between (the owner's exception to colour meaning
		// state); beside the reason, the age and the comment icon and count in
		// the quiet ink, selected or not.
		aPainter->setFont(layout.FactsFont);
		const auto factsMetrics = QFontMetrics{ layout.FactsFont };
		const auto factsRight   = layout.FactsLeft + layout.FactsWidth;
		if (!layout.Size.isEmpty()) {
			const auto separator = QStringLiteral(" / ");
			const auto at        = layout.Size.indexOf(separator);
			const auto runs      = at < 0 ? std::array{ std::pair{ layout.Size, ink }, std::pair{ QString{ }, ink }, std::pair{ QString{ }, ink } }
										  : std::array{ std::pair{ layout.Size.left(at), !Colours.Added.isValid() ? ink : Colours.Added },
														std::pair{ separator, quiet },
														std::pair{ layout.Size.mid(at + separator.size()), !Colours.Removed.isValid() ? ink : Colours.Removed } };
			auto       x         = factsRight - factsMetrics.horizontalAdvance(layout.Size);
			for (const auto& [run, pen] : runs) {
				aPainter->setPen(pen);
				aPainter->drawText(QPoint{ x, layout.SizeTop + layout.FactsAscent }, run);
				x += factsMetrics.horizontalAdvance(run);
			}
		}
		if (layout.HistoryWidth > 0) {
			const auto baseline = layout.HistoryTop + layout.FactsAscent;
			auto       x        = factsRight - layout.HistoryWidth;
			aPainter->setPen(quiet);
			if (!layout.Age.isEmpty()) {
				aPainter->drawText(QPoint{ x, baseline }, layout.Age);
				x += layout.AgeWidth + (layout.Comments.isEmpty() ? 0 : factsMetrics.horizontalAdvance(QStringLiteral("  ")));
			}
			if (!layout.Comments.isEmpty()) {
				draw_home_comment_mark(*aPainter, QRect{ x, baseline - layout.FactsCapHeight - 1, layout.IconExtent, layout.IconExtent }, quiet);
				aPainter->drawText(QPoint{ x + layout.IconExtent + layout.IconGap, baseline }, layout.Comments);
			}
		}
		if (!layout.Chip.isEmpty()) {
			// [[BPR-0783]]. Centred on the row beside the time, in neutral ink:
			// an account is not a state, so the chip carries no state colour.
			draw_home_chip(*aPainter,
						   QRect{ layout.ChipLeft, (layout.RowHeight - layout.ChipHeight) / 2, layout.ChipWidth, layout.ChipHeight },
						   layout.Chip,
						   layout.SideFont,
						   home_chip_ink_for(colours, group, false),
						   identity_avatar_grounds_of(colours));
		}
		if (!layout.Tag.isEmpty()) {
			// [[BPR-1365]]. A word in neutral ink in a thin outline: on Home colour
			// means state, so the tag claims none, selected or not.
			const auto tagInk  = colours.color(group, QPalette::Text);
			const auto outline = colours.color(group, QPalette::PlaceholderText);
			const auto tag     = QRect{ layout.TagLeft, (layout.RowHeight - layout.TagHeight) / 2, layout.TagWidth, layout.TagHeight };
			aPainter->save();
			aPainter->setRenderHint(QPainter::Antialiasing, true);
			aPainter->setPen(QPen{ outline, 1.0 });
			aPainter->setBrush(Qt::NoBrush);
			aPainter->drawRoundedRect(QRectF{ tag }.adjusted(0.5, 0.5, -0.5, -0.5), tag_radius, tag_radius);
			aPainter->setFont(layout.SideFont);
			aPainter->setPen(tagInk);
			aPainter->drawText(tag, Qt::AlignCenter, layout.Tag);
			aPainter->restore();
		}
		if (has_hairline(aIndex)) {
			aPainter->fillRect(QRect{ inset, layout.RowHeight, std::max(0, layout.Width - inset), hairline },
							   colours.color(group, QPalette::Mid));
		}
		aPainter->restore();
	}

	auto home_row_delegate::sizeHint(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const
		-> QSize
	{
		if (!aIndex.isValid()) {
			return QStyledItemDelegate::sizeHint(aOption, aIndex);
		}
		auto option = aOption;
		initStyleOption(&option, aIndex);
		const row_layout layout{ option, aIndex, Marks, QColor{ }, &Open };
		return { layout.Width, layout.TotalHeight };
	}

	auto home_row_delegate::action_rect(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) -> QRect
	{
		const auto size = row_action_size(aOption, aIndex);
		if (size.isEmpty()) {
			return { };
		}
		const row_layout layout{ aOption, aIndex, false, QColor{ } };
		return QRect{ aOption.rect.left() + layout.ActionLeft,
					  aOption.rect.top() + ((layout.RowHeight - size.height()) / 2),
					  size.width(),
					  size.height() };
	}

	auto home_row_delegate::mark_rects(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const -> std::vector<QRect>
	{
		auto option = aOption;
		initStyleOption(&option, aIndex);
		const row_layout layout{ option, aIndex, Marks, QColor{ }, &Open, option.palette.color(QPalette::Text) };
		auto             rects = std::vector<QRect>{ };
		for (const auto& rect : layout.mark_rects()) {
			rects.push_back(rect.translated(QPointF{ option.rect.topLeft() }).toAlignedRect());
		}
		return rects;
	}

	auto home_row_delegate::reviewing_rect(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const
		-> QRect
	{
		auto option = aOption;
		initStyleOption(&option, aIndex);
		const row_layout layout{ option, aIndex, Marks, QColor{ }, &Open };
		if (layout.Tag.isEmpty()) {
			return { };
		}
		return QRect{ option.rect.left() + layout.TagLeft,
					  option.rect.top() + ((layout.RowHeight - layout.TagHeight) / 2),
					  layout.TagWidth,
					  layout.TagHeight };
	}

	auto home_row_delegate::draft_rect(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const -> QRect
	{
		auto option = aOption;
		initStyleOption(&option, aIndex);
		const row_layout layout{ option, aIndex, Marks, QColor{ }, &Open };
		return layout.Draft.isEmpty() ? QRect{ } : QRect{ option.rect.left() + layout.TextLeft, option.rect.top() + layout.ContentTop, layout.DraftWidth, layout.DraftHeight };
	}

	auto home_row_delegate::verdict_rect(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const -> QRect
	{
		auto option = aOption;
		initStyleOption(&option, aIndex);
		const row_layout layout{ option, aIndex, Marks, QColor{ }, &Open };
		return layout.Verdict.isEmpty() ? QRect{ } : QRect{ option.rect.left() + layout.TextLeft, option.rect.top() + layout.SecondTop, layout.VerdictWidth, layout.VerdictHeight };
	}

	auto home_row_delegate::helpEvent(QHelpEvent* const aEvent, QAbstractItemView* const aView, const QStyleOptionViewItem& aOption, const QModelIndex& aIndex)
		-> bool
	{
		// [[BPR-1718]]. The verdict's sentence right under its chip, and
		// nowhere else on the row ([[BPR-1354]]: every tooltip sits next to
		// what it names).
		if (aEvent != nullptr && aView != nullptr && aEvent->type() == QEvent::ToolTip && aIndex.isValid()) {
			// [[BPR-2550]]. What is unpublished, right under the chip that says so.
			if (const auto unpublished = aIndex.data(home_row_role::local_preparation_tip).toString(); !unpublished.isEmpty()) {
				if (const auto chip = draft_rect(aOption, aIndex); chip.contains(aEvent->pos())) {
					show_anchored_tooltip(*aView->viewport(), chip, unpublished);
					return true;
				}
			}
			const auto tip  = aIndex.data(home_row_role::verdict_tip).toString();
			const auto chip = tip.isEmpty() ? QRect{ } : verdict_rect(aOption, aIndex);
			if (chip.contains(aEvent->pos())) {
				show_anchored_tooltip(*aView->viewport(), chip, tip);
				return true;
			}
			if (!chip.isEmpty()) {
				hide_anchored_tooltip();
			}
		}
		return QStyledItemDelegate::helpEvent(aEvent, aView, aOption, aIndex);
	}

	auto home_row_delegate::facts_rect(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const -> QRect
	{
		auto option = aOption;
		initStyleOption(&option, aIndex);
		const row_layout layout{ option, aIndex, Marks, QColor{ }, &Open };
		auto             result = QRect{ };
		if (!layout.Size.isEmpty()) {
			result |= QRect{ layout.FactsLeft, layout.SizeTop, layout.FactsWidth, layout.FactsLineHeight };
		}
		if (layout.HistoryWidth > 0) {
			result |= QRect{ layout.FactsLeft, layout.HistoryTop, layout.FactsWidth, layout.FactsLineHeight };
		}
		return result.translated(option.rect.topLeft());
	}

	auto home_row_delegate::reason_rect(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const
		-> QRect
	{
		auto option = aOption;
		initStyleOption(&option, aIndex);
		const row_layout layout{ option, aIndex, Marks, QColor{ } };
		return layout.reason_rect().translated(option.rect.topLeft());
	}

	auto home_row_delegate::line_texts(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const
		-> QStringList
	{
		auto option = aOption;
		initStyleOption(&option, aIndex);
		const row_layout layout{ option, aIndex, Marks, QColor{ }, &Open };
		return layout.lines();
	}

	void home_row_delegate::set_open(home_row_open aOpen)
	{
		Open = std::move(aOpen);
	}

	auto home_row_delegate::open() const noexcept -> const home_row_open&
	{
		return Open;
	}

	auto home_row_delegate::opens(const QModelIndex& aIndex) const -> bool
	{
		return aIndex.isValid() && Open.Phase != home_row_open_phase::none && !Open.Identity.isEmpty()
			&& aIndex.data(home_row_role::identity).toString() == Open.Identity;
	}

	auto home_row_delegate::open_action_rect(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const -> QRect
	{
		if (!opens(aIndex) || Open.Action.isEmpty()) {
			return { };
		}
		auto option = aOption;
		initStyleOption(&option, aIndex);
		const auto       size = action_size(option, Open.Action);
		const row_layout layout{ option, aIndex, Marks, QColor{ }, &Open };
		return QRect{ option.rect.left() + layout.OpenActionLeft,
					  option.rect.top() + ((layout.RowHeight - size.height()) / 2),
					  size.width(),
					  size.height() };
	}

	void draw_home_open_mark(QPainter& aPainter, const QRect& aRect, const int aFrame, const QColor& aArc, const QColor& aRing)
	{
		if (aRect.isEmpty()) {
			return;
		}
		aPainter.save();
		aPainter.setRenderHint(QPainter::Antialiasing, true);
		// A ring two points inside the line's height, and an arc on it that
		// turns one step a frame.
		const auto side   = static_cast<qreal>(std::min(aRect.width(), aRect.height()));
		const auto stroke = std::max(qreal{ 1.5 }, side / 8.0);
		const auto inset  = (stroke / 2.0) + 2.0;
		const auto box    = QRectF{ QPointF{ aRect.left() + ((aRect.width() - side) / 2.0), aRect.top() + ((aRect.height() - side) / 2.0) },
									QSizeF{ side, side } }
								.adjusted(inset, inset, -inset, -inset);
		aPainter.setBrush(Qt::NoBrush);
		aPainter.setPen(QPen{ aRing, stroke });
		aPainter.drawEllipse(box);
		auto arc = QPen{ aArc, stroke };
		arc.setCapStyle(Qt::RoundCap);
		aPainter.setPen(arc);
		constexpr auto step  = 360 / home_open_frames;
		const auto     start = 90 - ((((aFrame % home_open_frames) + home_open_frames) % home_open_frames) * step);
		aPainter.drawArc(box, start * 16, -open_arc_degrees * 16);
		aPainter.restore();
	}

	void draw_home_comment_mark(QPainter& aPainter, const QRect& aRect, const QColor& aInk)
	{
		if (aRect.isEmpty()) {
			return;
		}
		aPainter.save();
		aPainter.setRenderHint(QPainter::Antialiasing, true);
		// A speech bubble: a rounded body over the upper four fifths and a tail
		// down from its lower left, drawn as one outline.
		const auto side   = static_cast<qreal>(std::min(aRect.width(), aRect.height()));
		const auto stroke = std::max(qreal{ 1.0 }, side / 9.0);
		const auto box    = QRectF{ aRect.topLeft(), QSizeF{ side, side } }.adjusted(stroke / 2.0, stroke / 2.0, -stroke / 2.0, -stroke / 2.0);
		const auto body   = QRectF{ box.left(), box.top(), box.width(), box.height() * 0.78 };
		const auto radius = body.height() * 0.3;
		auto       path   = QPainterPath{ };
		path.addRoundedRect(body, radius, radius);
		auto tail = QPainterPath{ };
		tail.moveTo(body.left() + (body.width() * 0.22), body.bottom() - stroke);
		tail.lineTo(body.left() + (body.width() * 0.22), box.bottom());
		tail.lineTo(body.left() + (body.width() * 0.48), body.bottom() - stroke);
		tail.closeSubpath();
		path = path.united(tail);
		aPainter.setPen(QPen{ aInk, stroke, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin });
		aPainter.setBrush(Qt::NoBrush);
		aPainter.drawPath(path);
		aPainter.restore();
	}

	void draw_home_failure_mark(QPainter& aPainter, const QRect& aRect, const QFont& aFont, const QColor& aInk)
	{
		if (aRect.isEmpty()) {
			return;
		}
		aPainter.save();
		aPainter.setRenderHint(QPainter::Antialiasing, true);
		const auto side   = static_cast<qreal>(std::min(aRect.width(), aRect.height()));
		const auto stroke = std::max(qreal{ 1.5 }, side / 8.0);
		const auto inset  = (stroke / 2.0) + 2.0;
		const auto box    = QRectF{ QPointF{ aRect.left() + ((aRect.width() - side) / 2.0), aRect.top() + ((aRect.height() - side) / 2.0) },
									QSizeF{ side, side } }
								.adjusted(inset, inset, -inset, -inset);
		aPainter.setBrush(Qt::NoBrush);
		aPainter.setPen(QPen{ aInk, stroke });
		aPainter.drawEllipse(box);
		auto mark = aFont;
		mark.setWeight(QFont::Bold);
		if (mark.pointSizeF() > 0.0) {
			mark.setPointSizeF(mark.pointSizeF() * tile_initial_scale);
		} else if (mark.pixelSize() > 0) {
			mark.setPixelSize(std::max(1, static_cast<int>(std::lround(mark.pixelSize() * tile_initial_scale))));
		}
		aPainter.setFont(mark);
		aPainter.drawText(box, Qt::AlignCenter, QStringLiteral("!"));
		aPainter.restore();
	}
} // namespace bpr::qt
