#include "bpr/qt/conversation_cards_view.hpp"

#include "bpr/core/discuss_tree.hpp"

#include "bpr/core/appearance_contrast.hpp"
#include "bpr/core/comment_edit.hpp"
#include "bpr/core/review_ledger.hpp"
#include "bpr/core/workbench_interaction.hpp"
#include "bpr/qt/scoped_prose_editor.hpp"

#include "bpr/qt/anchored_tooltip.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/ask_menu.hpp"
#include "bpr/qt/drawer_parts.hpp"
#include "bpr/qt/feedback_label_controls.hpp"
#include "bpr/qt/keyboard_shortcuts.hpp"
#include "bpr/qt/markdown_body_view.hpp"
#include "bpr/qt/nested_scroll_latch.hpp"
#include "bpr/qt/text_zoom.hpp"
#include "bpr/qt/thread_pick_gestures.hpp"

#include "bpr/core/feedback_conversation.hpp"
#include "bpr/core/replies_to_me.hpp"
#include "bpr/core/thread_reply.hpp"

#include "conversation_file_identities.hpp"
#include "conversation_glyphs.hpp"
#include "conversation_open_card.hpp"
#include "conversation_preview.hpp"
#include "discuss_header.hpp"

#include <QAbstractButton>
#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDateTime>
#include <QFileInfo>
#include <QFocusEvent>
#include <QFont>
#include <QFontMetrics>
#include <QHelpEvent>
#include <QHideEvent>
#include <QKeyEvent>
#include <QLayout>
#include <QLineEdit>
#include <QLinearGradient>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPen>
#include <QPlainTextEdit>
#include <QResizeEvent>
#include <QScrollBar>
#include <QShowEvent>
#include <QTextEdit>
#include <QTextLayout>
#include <QTimer>
#include <QToolButton>
#include <QVariantAnimation>
#include <QWheelEvent>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

namespace bpr::qt {
	namespace {
		/// The prototype's measures ([[BPR-1290]], `BPR-1290-inline-drawer-v1`).
		constexpr int              note_margin     = 8;
		constexpr int              note_gap        = 6;
		constexpr int              note_nudge      = -4;
		constexpr int              note_top        = 6;
		constexpr int              note_bottom     = 7;
		constexpr int              note_right      = 8;
		constexpr int              rail_right      = 8;
		constexpr int              gut_left        = 12;
		constexpr int              avatar_size     = 18;
		constexpr int              mark_gap        = 3;
		constexpr int              mark_size       = 16;
		constexpr int              text_left       = gut_left + avatar_size + 9;
		constexpr int              path_row_height = 22;
		constexpr int              edge_band       = 34;
		constexpr int              edge_reach      = 30;
		constexpr int              chip_height     = 22;
		constexpr std::size_t      chips_each_way  = 3U;
		constexpr std::string_view draft_card_id   = "draft:unpublished";

		/// \brief Watches the draft's editor, whose events the view's own
		/// filter does not see: the reader's wheel or press there ends the
		/// draft's reveal, and a key typed there is writing.
		class draft_editor_watch final : public QObject
		{
		public:
			draft_editor_watch(std::function<void()> aEnd, std::function<void()> aTyped, QObject* const aParent)
				: QObject{ aParent }
				, End{ std::move(aEnd) }
				, Typed{ std::move(aTyped) }
			{
				setObjectName(QStringLiteral("draftEditorWatch"));
			}

		protected:
			auto eventFilter(QObject* const aWatched, QEvent* const aEvent) -> bool override
			{
				if (aEvent->type() == QEvent::Wheel || aEvent->type() == QEvent::MouseButtonPress) {
					End();
				} else if (aEvent->type() == QEvent::KeyPress) {
					Typed();
				}
				return QObject::eventFilter(aWatched, aEvent);
			}

		private:
			std::function<void()> End;
			std::function<void()> Typed;
		};

		[[nodiscard]] auto semibold(QFont aFont) -> QFont;
		[[nodiscard]] auto scaled(QFont aFont, qreal aFactor) -> QFont;

		/// Same pill geometry as Notes' top-edge count, with a public PR face.
		class pull_request_chip final : public QAbstractButton
		{
		public:
			explicit pull_request_chip(QWidget* aParent)
				: QAbstractButton{ aParent }
			{
				setFocusPolicy(Qt::StrongFocus);
				setCursor(Qt::PointingHandCursor);
				setFont(semibold(scaled(font(), 0.86)));
			}
			note_colours Colours;
			std::size_t  New  = 0U;
			bool         Face = true;
			/// [[BPR-1781]]. A quiet link: no pill until hovered or focused.
			bool Link = false;
			/// RFC-BPR-0127. My Local comments it leads to, counted beside
			/// the computer.
			std::size_t Locals = 0U;
			/// RFC-BPR-0127. In a narrow drawer the chip keeps its glyph and
			/// counts; its words stay its accessible name and tooltip.
			bool Compact = false;
			/// RFC-BPR-0127. What a compact Local chip leads with, so This file
			/// (one page) and Other files (two pages) stay told apart.
			std::optional<drawer_glyph> Lead;
			[[nodiscard]] auto          locals_width() const -> int
			{
				// Compact, the pill draws its computer and count tighter.
				const auto digits = QFontMetrics{ font() }.horizontalAdvance(QString::number(Locals));
				return Locals == 0U ? 0 : Compact ? 4 + 11 + 2 + digits + 5
												  : 6 + 12 + 3 + digits + 6;
			}
			[[nodiscard]] auto full_width() const -> int
			{
				return QFontMetrics{ font() }.horizontalAdvance(text()) + (Face ? 28 : 18) + (New > 0U ? 24 : 0) + locals_width();
			}
			[[nodiscard]] auto shows_words() const -> bool { return !Compact || (!Face && Locals == 0U); }
			auto               sizeHint() const -> QSize override
			{
				if (shows_words()) {
					return { full_width(), chip_height };
				}
				return { (Face ? 22 : (Lead ? 19 : 4)) + (New > 0U ? 24 : 0) + locals_width() + 2, chip_height };
			}

		protected:
			void paintEvent(QPaintEvent*) override
			{
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing);
				const auto box = QRectF{ rect() }.adjusted(0.5, 0.5, -0.5, -0.5);
				if (!Link || hasFocus() || underMouse()) {
					painter.setPen(QPen{ hasFocus() ? Colours.Signal : Colours.Rule2, hasFocus() ? 2.0 : 1.0 });
					painter.setBrush(Link && !hasFocus() ? Qt::NoBrush : QBrush{ Colours.Panel });
					painter.drawRoundedRect(box, height() / 2.0, height() / 2.0);
				}
				if (Face) {
					drawer_icon(drawer_glyph::pull_request, palette()).paint(&painter, QRect{ 5, 4, 14, 14 });
				}
				const auto left = Face ? 24 : 9;
				painter.setPen(Colours.Ink2);
				if (shows_words()) {
					painter.drawText(QRect{ left, 0, width() - left - (New > 0U ? 24 : 0) - locals_width(), height() }, Qt::AlignLeft | Qt::AlignVCenter, text());
				} else if (Lead && !Face) {
					drawer_icon(*Lead, palette()).paint(&painter, QRect{ 4, (height() - 14) / 2, 14, 14 });
				}
				// RFC-BPR-0127. The computer and how many Local comments,
				// in a small outlined pill of their own.
				if (Locals > 0U) {
					const auto gap   = Compact ? 1 : 6;
					const auto right = width() - (New > 0U ? 24 : 0) - (Compact ? 2 : 4);
					const auto pill  = QRectF{ static_cast<qreal>(right - locals_width() + gap), 3.5, static_cast<qreal>(locals_width() - gap), height() - 7.0 };
					painter.setPen(QPen{ Colours.Rule2, 1.0 });
					painter.setBrush(Qt::NoBrush);
					painter.drawRoundedRect(pill, pill.height() / 2.0, pill.height() / 2.0);
					const auto glyph = Compact ? 11.0 : 12.0;
					const auto inset = Compact ? 3.0 : 4.0;
					const auto text  = inset + glyph + (Compact ? 2.0 : 3.0);
					paint_conversation_glyph(painter, QRectF{ pill.left() + inset, (height() - glyph) / 2.0, glyph, glyph }, conversation_glyph::computer, Colours.Ink2);
					painter.setPen(Colours.Ink2);
					painter.drawText(QRectF{ pill.left() + text, 0.0, pill.width() - text, static_cast<qreal>(height()) }, Qt::AlignLeft | Qt::AlignVCenter, QString::number(Locals));
				}
				if (New > 0U) {
					const auto badge = QRectF{ static_cast<qreal>(width() - 22), 3.0, 18.0, 16.0 };
					painter.setPen(Qt::NoPen);
					painter.setBrush(Colours.New);
					painter.drawRoundedRect(badge, 8, 8);
					painter.setPen(Colours.OnNew);
					painter.drawText(badge, Qt::AlignCenter, QString::number(New));
				}
			}
		};

		/// [[BPR-1471]]. The green resolved check, and the slot every closed
		/// note keeps for it so what follows stands in one column.
		constexpr int resolved_size = 14;
		constexpr int resolved_slot = resolved_size + 6;

		/// [[BPR-2493]]. The Outdated mark: GitHub's word for the state, in
		/// a hairline outline as GitHub draws its label, so it reads as a
		/// state and not as a name; its words say it without the colour.
		constexpr int outdated_padding = 6;

		[[nodiscard]] auto outdated_mark_words() -> QString
		{
			return QStringLiteral("Outdated");
		}

		[[nodiscard]] auto outdated_mark_sentence() -> QString
		{
			return QStringLiteral("Outdated: this thread's line has changed since it was written");
		}

		[[nodiscard]] auto text(const std::string& aValue) -> QString
		{
			return QString::fromUtf8(aValue.data(), static_cast<qsizetype>(aValue.size()));
		}

		[[nodiscard]] auto semibold(QFont aFont) -> QFont
		{
			aFont.setWeight(QFont::DemiBold);
			return aFont;
		}

		[[nodiscard]] auto scaled(QFont aFont, const qreal aFactor) -> QFont
		{
			if (aFont.pointSizeF() > 0.0) {
				aFont.setPointSizeF(aFont.pointSizeF() * aFactor);
			} else if (aFont.pixelSize() > 0) {
				aFont.setPixelSize(std::max(1, static_cast<int>(std::lround(aFont.pixelSize() * aFactor))));
			}
			return aFont;
		}

		/// `aShare` of `aTint` laid into `aGround`.
		[[nodiscard]] auto tinted(const QColor& aGround, const QColor& aTint, const qreal aShare) -> QColor
		{
			const auto channel = [aShare](const int aFrom, const int aTo) { return static_cast<int>(std::lround(aFrom + (aTo - aFrom) * aShare)); };
			return QColor{ channel(aGround.red(), aTint.red()), channel(aGround.green(), aTint.green()), channel(aGround.blue(), aTint.blue()) };
		}

		/// \brief The owner, of my draft closed in the drawer: "it was still
		/// collapsed so it was hard to even tell it was the draft. I think
		/// collapsed draft might need a more substantial visual than the
		/// little draft in top right corner. Maybe a border?" The note had a
		/// frame, dashed in the hairline's grey, and "Draft" in the faint
		/// ink: neither read at a glance.
		///
		/// My closed draft is the composer shut: a card on its own ground,
		/// washed with the writing blue the open composer is edged in, inside
		/// a dashed frame in that blue (dashed is not sent, as a draft's mark
		/// is everywhere), with its state in that ink. A Local comment, never
		/// sent, wears the same card in the quiet ink its open card is edged
		/// in. `aRaised`: under the pointer or the keyboard's cursor.
		/// `aVariant` names the text floor the state's words are held to.
		struct draft_frame
		{
			QColor Edge;
			QColor Ground;
			QColor Ink;
		};
		[[nodiscard]] auto draft_frame_of(const note_colours& aColours, const bool aLocal, const bool aRaised, const core::appearance_variant aVariant) -> draft_frame
		{
			const auto& ink  = aLocal ? aColours.Ink2 : aColours.SignalInk;
			auto        wash = aLocal ? (aRaised ? 0.07 : 0.035)
				: aColours.Dark       ? (aRaised ? 0.15 : 0.11)
									  : (aRaised ? 0.085 : 0.055);
			// The wash gives way to the words: its state must still reach the
			// theme's text floor on it, with room for a thin stem's blending,
			// so a high contrast theme takes little of it or none.
			const auto text   = core::minimum_contrast_hundredths(core::contrast_kind::text, aVariant);
			const auto floor  = text + (text * 5U) / 100U;
			auto       ground = tinted(aColours.Panel, ink, wash);
			for (auto step = 0; step < 6 && core::contrast_ratio_hundredths(to_appearance_color(ink), to_appearance_color(ground)) < floor; ++step) {
				wash   = step == 5 ? 0.0 : wash * 0.6;
				ground = tinted(aColours.Panel, ink, wash);
			}
			return { .Edge = ink, .Ground = ground, .Ink = ink };
		}

		/// What my closed draft says it is, in the room its name row has.
		/// [[BPR-1345]]. A draft pending in my review says so; in a narrow
		/// drawer, "Pending", so the name keeps its room. [[BPR-1374]]. My
		/// kept reply was never sent, and says so.
		[[nodiscard]] auto draft_tag_words(const thread_card& aCard, const int aRoom, const QFontMetrics& aMetrics) -> QString
		{
			const auto whole = QStringLiteral("Pending in your review");
			return aCard.Local                                         ? QStringLiteral("Local")
				: aCard.UnsentReply.has_value()                        ? QStringLiteral("Not sent")
				: aCard.MovedSuggestion                                ? QStringLiteral("Earlier head")
				: !aCard.Pending                                       ? QStringLiteral("Draft")
				: aRoom - aMetrics.horizontalAdvance(whole) - 20 >= 90 ? whole
																	   : QStringLiteral("Pending");
		}

		[[nodiscard]] auto name_height(const QFont& aFont) -> int
		{
			return std::max(19, QFontMetrics{ semibold(aFont) }.height());
		}

		/// The bold figure in a closed note's blue new-post count.
		[[nodiscard]] auto new_count_font(const QFont& aFont) -> QFont
		{
			auto pill = semibold(scaled(aFont, 0.8));
			pill.setWeight(QFont::Bold);
			return pill;
		}

		[[nodiscard]] auto body_line_height(const QFont& aFont) -> int
		{
			return static_cast<int>(std::lround(QFontMetricsF{ aFont }.height() * 1.38));
		}

		/// [[BPR-1374]]. One line of a note's notice, in the small size.
		[[nodiscard]] auto notice_line_height(const QFont& aFont) -> int
		{
			return static_cast<int>(std::lround(QFontMetricsF{ scaled(aFont, 0.92) }.height() * 1.3));
		}

		/// [[BPR-1374]]. How many lines a notice wraps to at a width. Notices
		/// are few, so it is laid out rather than estimated.
		[[nodiscard]] auto notice_line_count(const QString& aNotice, const QFont& aSmall, const int aWidth) -> int
		{
			auto layout = QTextLayout{ aNotice, aSmall };
			auto option = QTextOption{ };
			option.setWrapMode(QTextOption::WordWrap);
			layout.setTextOption(option);
			layout.beginLayout();
			auto lines = 0;
			for (auto line = layout.createLine(); line.isValid(); line = layout.createLine()) {
				line.setLineWidth(std::max(40, aWidth));
				++lines;
			}
			layout.endLayout();
			return lines;
		}

		[[nodiscard]] auto has_code_anchor(const thread_card& aCard) -> bool
		{
			return !aCard.Path.isEmpty() && !aCard.Outdated && !aCard.AnchorUnavailable
				&& aCard.Side.has_value() && aCard.Line.has_value() && *aCard.Line > 0U;
		}

		[[nodiscard]] auto side_of(const application::github_conversation_projection& aNode)
			-> std::optional<core::diff_side>
		{
			if (!aNode.DiffSide.has_value()) {
				return std::nullopt;
			}
			switch (*aNode.DiffSide) {
			case application::github_conversation_diff_side::left:
				return core::diff_side::left;
			case application::github_conversation_diff_side::right:
				return core::diff_side::right;
			}
			return std::nullopt;
		}

		/// \brief [[BPR-1086]]. Where a closed note's words start. A published
		/// tour stop's start is its pinned source and generated heading, so its
		/// note reads from its narrative's first word; any other body from its
		/// first byte.
		[[nodiscard]] auto lead_of(const std::string_view aBody, const core::feedback_body_segment& aSegment) -> qsizetype
		{
			if (!aSegment.Managed || !aSegment.UserBody.has_value()) {
				return 0;
			}
			auto begin = std::min(aSegment.UserBody->Begin, aBody.size());
			while (begin < aSegment.UserBody->End && begin < aBody.size() && (aBody[begin] == ' ' || aBody[begin] == '\t' || aBody[begin] == '\r' || aBody[begin] == '\n')) {
				++begin;
			}
			return feedback_text_index(aBody, begin);
		}

		/// \brief How much of the body after its lead is its header, set in
		/// semibold. [[BPR-1086]]. A published tour stop's header sits inside
		/// its narrative, so it is counted from the narrative's first word.
		[[nodiscard]] auto header_length_of(const std::string_view aBody, const core::feedback_annotation& aAnnotation, const qsizetype aLead) -> qsizetype
		{
			if (aAnnotation.Status != core::feedback_prefix_status::recognized || !aAnnotation.Header.has_value()) {
				return 0;
			}
			return std::max<qsizetype>(0, feedback_text_index(aBody, aAnnotation.Header->End) - aLead);
		}
		[[nodiscard]] auto header_length_of(const std::string_view aBody) -> qsizetype
		{
			const auto segment = core::published_feedback_segment(aBody);
			return header_length_of(aBody, core::recognize_feedback_body(aBody, segment), lead_of(aBody, segment));
		}

		/// \brief [[BPR-1086, BPR-1806]]. The words a closed note reads from:
		/// from its lead, and for a published tour stop only to the end of its
		/// narrative, so the website's navigation is not read.
		[[nodiscard]] auto narrative_of(const card_post& aPost) -> QString
		{
			const auto begin = std::clamp<qsizetype>(aPost.Lead, 0, aPost.Body.size());
			if (!aPost.TourStop.has_value()) {
				return aPost.Body.mid(begin);
			}
			const auto bytes = aPost.Body.toStdString();
			const auto end   = std::clamp<qsizetype>(feedback_text_index(bytes, aPost.TourStop->Narrative.End), begin, aPost.Body.size());
			return aPost.Body.mid(begin, end - begin);
		}

		/// \brief The text a closed note measures: its narrative, after a tour
		/// stop's title and line break.
		[[nodiscard]] auto closed_text(const card_post& aPost) -> QString
		{
			return aPost.TourStop.has_value() ? QString::fromStdString(aPost.TourStop->Title) + QChar::LineSeparator + narrative_of(aPost) : narrative_of(aPost);
		}

		/// \brief A closed note's body: [[BPR-2171]] its preview's words on
		/// one flowing line, the header in semibold and inline code in the
		/// code font.
		struct display_text
		{
			QString                         Text;
			QList<QTextLayout::FormatRange> Formats;
		};

		[[nodiscard]] auto display_of(const card_post& aPost, const detail::note_preview& aPreview, const QFont& aFont, const QFont& aCodeFont, const QColor& aCodeFill) -> display_text
		{
			auto result = display_text{ };
			// [[BPR-1806]]. A tour stop's note leads with its title, in
			// semibold, on a line of its own.
			if (aPost.TourStop.has_value()) {
				const auto title = QString::fromStdString(aPost.TourStop->Title);
				result.Text      = title + QChar::LineSeparator;
				auto format      = QTextCharFormat{ };
				format.setFontWeight(QFont::DemiBold);
				result.Formats.push_back(QTextLayout::FormatRange{ .start = 0, .length = static_cast<int>(title.size()), .format = format });
			}
			const auto lead = static_cast<int>(result.Text.size());
			result.Text += aPreview.Text;
			for (const auto& [start, length] : aPreview.Strong) {
				auto format = QTextCharFormat{ };
				format.setFontWeight(QFont::DemiBold);
				result.Formats.push_back(QTextLayout::FormatRange{ .start = lead + start, .length = length, .format = format });
			}
			for (const auto& [start, length] : aPreview.Code) {
				auto code = QTextCharFormat{ };
				code.setFontFamilies(aCodeFont.families());
				code.setFontFixedPitch(true);
				if (aFont.pointSizeF() > 0.0) {
					code.setFontPointSize(aFont.pointSizeF() * 0.9);
				}
				code.setBackground(aCodeFill);
				result.Formats.push_back(QTextLayout::FormatRange{ .start = lead + start, .length = length, .format = code });
			}
			return result;
		}

		/// \brief [[BPR-2171]]. When, beside an author: "28 Oct", with the year
		/// when it is not this one; empty when GitHub gave no time.
		[[nodiscard]] auto when_of(const std::string& aAt) -> QString
		{
			const auto time = QDateTime::fromString(QString::fromStdString(aAt), Qt::ISODate);
			if (!time.isValid()) {
				return { };
			}
			const auto local = time.toLocalTime();
			return QLocale{ }.toString(local, local.date().year() == QDate::currentDate().year() ? QStringLiteral("d MMM") : QStringLiteral("d MMM yyyy"));
		}

		/// \brief [[BPR-2171]]. A fold's chevron: right when closed, down
		/// when open, centred on \p aCentre.
		void paint_fold_chevron(QPainter& aPainter, const QPointF aCentre, const bool aOpen, const QColor& aInk)
		{
			auto path = QPainterPath{ };
			if (aOpen) {
				path.moveTo(aCentre + QPointF{ -3.5, -1.75 });
				path.lineTo(aCentre + QPointF{ 0.0, 1.75 });
				path.lineTo(aCentre + QPointF{ 3.5, -1.75 });
			} else {
				path.moveTo(aCentre + QPointF{ -1.75, -3.5 });
				path.lineTo(aCentre + QPointF{ 1.75, 0.0 });
				path.lineTo(aCentre + QPointF{ -1.75, 3.5 });
			}
			aPainter.save();
			aPainter.setRenderHint(QPainter::Antialiasing, true);
			aPainter.setPen(QPen{ aInk, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin });
			aPainter.setBrush(Qt::NoBrush);
			aPainter.drawPath(path);
			aPainter.restore();
		}

		/// \brief [[BPR-2171]]. The quiet words naming a note's blocks.
		[[nodiscard]] auto token_font(const QFont& aFont) -> QFont
		{
			return scaled(aFont, 0.8);
		}
		constexpr int token_pad    = 5;
		constexpr int token_gap    = 4;
		constexpr int token_height = 15;
		constexpr int token_lead   = 6;

		[[nodiscard]] auto tokens_width(const QStringList& aTokens, const QFont& aFont) -> int
		{
			if (aTokens.isEmpty()) {
				return 0;
			}
			const auto metrics = QFontMetrics{ token_font(aFont) };
			auto       width   = token_lead;
			for (const auto& token : aTokens) {
				width += metrics.horizontalAdvance(token) + 2 * token_pad + token_gap;
			}
			return width - token_gap;
		}

		/// \brief Lays \p aDisplay out at \p aWidth, at most \p aLines lines,
		/// the last narrowed by \p aReserve for the tokens. [[BPR-2171]]. It
		/// ends with an ellipsis only when words were left out, cut at a word
		/// boundary and never inside inline code; tokens are never cut, the
		/// words give way to them.
		[[nodiscard]] auto clamp_lines(display_text aDisplay, const bool aOmitted, const QFont& aFont, const int aWidth, const int aLines, const int aReserve) -> display_text
		{
			const auto ellipsis = QString{ QChar{ 0x2026 } };
			const auto lastWide = std::max(40, aWidth - aReserve);
			const auto lay      = [&aDisplay, &aFont, aWidth, aLines](const int aLast) {
				auto layout = QTextLayout{ aDisplay.Text, aFont };
				layout.setFormats(aDisplay.Formats);
				auto option = QTextOption{ };
				option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
				layout.setTextOption(option);
				layout.beginLayout();
				auto lines = std::vector<std::pair<int, int>>{ };
				for (auto line = layout.createLine(); line.isValid(); line = layout.createLine()) {
					line.setLineWidth(static_cast<int>(lines.size()) == aLines - 1 ? aLast : aWidth);
					lines.emplace_back(line.textStart(), line.textLength());
					if (static_cast<int>(lines.size()) > aLines) {
						break;
					}
				}
				layout.endLayout();
				return lines;
			};
			const auto lines = lay(lastWide);
			if (static_cast<int>(lines.size()) <= aLines && !aOmitted) {
				return aDisplay;
			}
			// Room for the ellipsis on the last line shown.
			const auto room  = std::max(20, lastWide - QFontMetrics{ aFont }.horizontalAdvance(ellipsis) - 2);
			const auto again = lay(room);
			auto       cut   = static_cast<int>(aDisplay.Text.size());
			if (static_cast<int>(again.size()) >= aLines) {
				const auto& last = again[static_cast<std::size_t>(aLines - 1)];
				cut              = last.first + last.second;
			}
			cut = std::min(cut, static_cast<int>(aDisplay.Text.size()));
			if (cut < aDisplay.Text.size()) {
				// Back to a word boundary, never inside inline code.
				auto boundary = cut;
				while (boundary > 0 && !aDisplay.Text.at(boundary - 1).isSpace() && !aDisplay.Text.at(boundary).isSpace()) {
					--boundary;
				}
				const auto lineStart = static_cast<int>(again.size()) >= aLines ? again[static_cast<std::size_t>(aLines - 1)].first : 0;
				if (boundary > lineStart) {
					cut = boundary;
				}
				for (const auto& format : aDisplay.Formats) {
					if (format.format.fontFixedPitch() && cut > format.start && cut < format.start + format.length && format.start > lineStart) {
						cut = format.start;
					}
				}
			}
			// The ellipsis takes the place of a sentence's last stop.
			while (cut > 0 && (aDisplay.Text.at(cut - 1).isSpace() || QStringView{ u".,;:" }.contains(aDisplay.Text.at(cut - 1)))) {
				--cut;
			}
			aDisplay.Text = aDisplay.Text.left(cut) + ellipsis;
			for (auto& format : aDisplay.Formats) {
				format.length = std::max(0, std::min(format.start + format.length, cut) - format.start);
			}
			return aDisplay;
		}

		/// \brief Sets a chip's words only when they change: a scroll frame that
		/// leaves a chip as it was announces nothing.
		template <typename Setter>
		void set_if_changed(const QString& aCurrent, Setter&& aSetter, const QString& aValue)
		{
			if (aCurrent != aValue) {
				std::forward<Setter>(aSetter)(aValue);
			}
		}

		/// \brief The fade at the drawer's top or bottom edge, under its chips
		/// and over the notes, with an arrow saying which way the threads are.
		/// Presses go through it to whatever is under it.
		class edge_fade final : public QWidget
		{
		public:
			edge_fade(const bool aDown, QWidget* aParent)
				: QWidget{ aParent }
				, Down{ aDown }
			{
				setObjectName(aDown ? QStringLiteral("threadEdgeBelow") : QStringLiteral("threadEdgeAbove"));
				setAttribute(Qt::WA_TransparentForMouseEvents, true);
			}

			note_colours Colours;

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter  = QPainter{ this };
				auto gradient = QLinearGradient{ 0.0, 0.0, 0.0, static_cast<qreal>(height()) };
				auto clear    = Colours.Drawer;
				clear.setAlpha(0);
				gradient.setColorAt(0.0, Down ? clear : Colours.Drawer);
				gradient.setColorAt(Down ? 0.45 : 0.55, Colours.Drawer);
				gradient.setColorAt(1.0, Down ? Colours.Drawer : clear);
				if (Down) {
					gradient.setColorAt(0.45, Colours.Drawer);
				}
				painter.fillRect(rect(), gradient);
				painter.setRenderHint(QPainter::Antialiasing, true);
				paint_conversation_glyph(painter, QRectF{ static_cast<qreal>(note_margin + 3), (height() - 12) / 2.0, 12.0, 12.0 },
										 Down ? conversation_glyph::down : conversation_glyph::up, Colours.Faint);
			}

		private:
			bool Down = false;
		};

		/// \brief An out-of-view thread: its mark (or a plain or dashed
		/// square), its line, and a dot when it is new.
		class edge_chip final : public QAbstractButton
		{
		public:
			explicit edge_chip(QWidget* aParent)
				: QAbstractButton{ aParent }
			{
				setObjectName(QStringLiteral("threadEdgeChip"));
				setFocusPolicy(Qt::StrongFocus);
				setCursor(Qt::PointingHandCursor);
				setAttribute(Qt::WA_Hover, true);
				setFont(semibold(scaled(font(), 0.86)));
			}

			std::string                         Thread;
			std::optional<core::feedback_label> Label;
			feedback_mark_emphasis              Emphasis;
			bool                                Draft  = false;
			bool                                Unread = false;
			bool                                More   = false;
			feedback_mark_theme                 Marks;
			note_colours                        Colours;

			[[nodiscard]] auto sizeHint() const -> QSize override
			{
				const auto metrics = QFontMetrics{ font() };
				if (More) {
					return { metrics.horizontalAdvance(text()) + 14, chip_height };
				}
				return { 5 + 14 + 5 + metrics.horizontalAdvance(text()) + (Unread ? 9 : 0) + 7, chip_height };
			}

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto box = QRectF{ rect() }.adjusted(0.5, 0.5, -0.5, -0.5);
				painter.setPen(QPen{ underMouse() || hasFocus() ? Colours.Faint : Colours.Rule2, 1.0 });
				painter.setBrush(Colours.Panel);
				painter.drawRoundedRect(box, height() / 2.0, height() / 2.0);
				if (hasFocus()) {
					painter.setPen(QPen{ Colours.Signal, 2.0 });
					painter.setBrush(Qt::NoBrush);
					painter.drawRoundedRect(box, height() / 2.0, height() / 2.0);
				}
				auto x = 5.0;
				if (!More) {
					const auto face = QRectF{ x, (height() - 14) / 2.0, 14.0, 14.0 };
					if (Label.has_value()) {
						paint_feedback_mark(painter, face, *Label, Emphasis,
											feedback_mark_colours{ .Tint = Marks.Tints[static_cast<std::size_t>(*Label)], .Panel = Colours.Panel, .Ink = Colours.Ink, .Style = Marks.Style });
					} else {
						painter.setPen(QPen{ Colours.Faint, 1.5, Draft ? Qt::DashLine : Qt::SolidLine });
						painter.setBrush(Draft ? QColor{ Qt::transparent } : Colours.Hover);
						painter.drawRoundedRect(face.adjusted(1.5, 1.5, -1.5, -1.5), 3.0, 3.0);
					}
					x += 14 + 5;
				} else {
					x = 7.0;
				}
				painter.setPen(underMouse() ? Colours.Ink : Colours.Ink2);
				const auto words = QFontMetrics{ font() }.horizontalAdvance(text());
				painter.drawText(QRectF{ x, 0.0, static_cast<qreal>(words + 1), static_cast<qreal>(height()) }, Qt::AlignLeft | Qt::AlignVCenter, text());
				if (Unread && !More) {
					painter.setPen(Qt::NoPen);
					painter.setBrush(Colours.New);
					painter.drawEllipse(QRectF{ x + words + 3.0, height() / 2.0 - 3.0, 6.0, 6.0 });
				}
			}
		};
	} // namespace

	auto thread_reply_refusal_text(const core::thread_reply_refusal aRefusal) -> QString
	{
		// [[BPR-1746]]. GitHub's own two refusals, in plain words. The
		// others are not GitHub's to say and keep their own wording.
		switch (aRefusal) {
		case core::thread_reply_refusal::locked:              return QObject::tr("This conversation is locked. Only collaborators can reply.");
		case core::thread_reply_refusal::viewer_cannot_reply: return QObject::tr("GitHub doesn't let you reply in this thread.");
		case core::thread_reply_refusal::none:
		case core::thread_reply_refusal::not_a_review_thread:
		case core::thread_reply_refusal::anonymous_read:      return { };
		}
		return { };
	}

	auto thread_resolution_refusal_text(const core::thread_resolution_refusal aRefusal, const bool aResolve) -> QString
	{
		// [[BPR-1824]]. Each refusal says what stops it and what to do.
		using refusal = core::thread_resolution_refusal;
		switch (aRefusal) {
		case refusal::none: return { };
		case refusal::anonymous_read:
			return aResolve ? QObject::tr("Sign in to resolve threads. A public preview only reads.")
							: QObject::tr("Sign in to reopen threads. A public preview only reads.");
		case refusal::capability_absent:
			return QObject::tr("This GitHub server's API doesn't say it can resolve threads. Use the pull request's page on GitHub instead.");
		case refusal::not_permitted:
			return aResolve ? QObject::tr("GitHub doesn't let your account resolve this thread. That takes write access to the repository.")
							: QObject::tr("GitHub doesn't let your account reopen this thread. That takes write access to the repository.");
		case refusal::already_in_state:
			return aResolve ? QObject::tr("This thread is already resolved.") : QObject::tr("This thread is already open.");
		case refusal::no_write_connection:
			return QObject::tr("BetterPullReview isn't connected to change this pull request yet. Refresh the pull request, then try again.");
		case refusal::not_a_review_thread:
			return QObject::tr("Only review threads can be resolved. Pull request comments and review summaries can't.");
		}
		return { };
	}

	auto suggestion_placement_of(const application::github_conversation_projection& aNode) -> core::suggestion_placement_observation
	{
		using subject = core::suggestion_subject;
		if (aNode.Kind == application::github_conversation_kind::issue_comment || aNode.Kind == application::github_conversation_kind::review) {
			return { .Subject = subject::conversation };
		}
		// GitHub's own facts, not the selected comparison's: a thread GitHub
		// stores as a file comment, or marks outdated, takes no suggestion,
		// wherever BPR draws it.
		if (aNode.RemoteSubject == application::github_conversation_remote_subject::file) {
			return { .Subject = subject::file };
		}
		if (aNode.Outdated || aNode.AnchorAvailability == application::github_conversation_anchor_availability::outdated_revision) {
			return { .Subject = subject::outdated_line };
		}
		const auto side = side_of(aNode);
		if (!side || !aNode.Line || *aNode.Line == 0U) {
			return { .Subject = subject::unavailable };
		}
		return { .Subject = subject::current_line, .Side = *side };
	}

	conversation_cards_view::conversation_cards_view(QWidget* const aParent)
		: QAbstractScrollArea{ aParent }
		, CodeFont{ to_presentation_font(default_typography_settings().Code) }
	{
		setObjectName(QStringLiteral("conversationCards"));
		// What the comment cards say reads at the text zoom, in Comments
		// and in Discuss alike.
		make_text_zoom_root(*this);
		// [[BPR-2279]]. A gesture over a field nested in the drawer stays the field's.
		nested_scroll_latch::install();
		MarkTheme = default_feedback_mark_theme(palette());
		setAccessibleName(QStringLiteral("Threads in this file"));
		setFocusPolicy(Qt::StrongFocus);
		setFrameShape(QFrame::NoFrame);
		setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		viewport()->setAutoFillBackground(true);
		viewport()->setBackgroundRole(QPalette::Window);
		viewport()->setMouseTracking(true);
		connect(verticalScrollBar(), &QScrollBar::actionTriggered, this, [this] { RevealDraft = false; });
		// [[BPR-1781]]. Beside the code the drawer is about code: the pull
		// request's own conversation is Overview's Comments tab, and this quiet
		// link is the way there. The window decides what it opens.
		PullRequestChip = new pull_request_chip{ viewport() };
		PullRequestChip->setObjectName(QStringLiteral("pullRequestCommentsChip"));
		static_cast<pull_request_chip*>(PullRequestChip)->Link = true;
		PullRequestChip->setAttribute(Qt::WA_Hover);
		connect(PullRequestChip, &QAbstractButton::clicked, this, [this] {
			if (PullRequestLinkDispatch) {
				PullRequestLinkDispatch(std::string{ });
			}
		});
		PullRequestChip->hide();
		// RFC-BPR-0127 ("Where a Local comment can be"). My Local comments
		// on this whole file and on other files have no line here: each set
		// is a quiet chip beside the pull request link, its count beside the
		// computer. This file's opens its first; Other files lists them.
		const auto localChip = [this](const QString& aName, const QString& aText) {
			auto* const chip = new pull_request_chip{ viewport() };
			chip->setObjectName(aName);
			chip->Face = false;
			chip->Link = true;
			chip->setText(aText);
			chip->setAttribute(Qt::WA_Hover);
			chip->hide();
			return chip;
		};
		LocalFileChip                                             = localChip(QStringLiteral("localFileCommentsChip"), tr("This file"));
		LocalElsewhereChip                                        = localChip(QStringLiteral("localElsewhereCommentsChip"), tr("Other files"));
		static_cast<pull_request_chip*>(LocalFileChip)->Lead      = drawer_glyph::page;
		static_cast<pull_request_chip*>(LocalElsewhereChip)->Lead = drawer_glyph::copy;
		connect(LocalFileChip, &QAbstractButton::clicked, this, [this] {
			const auto first = std::ranges::find(LocalComments, local_comment_place::whole_file, &local_comment_card::Place);
			if (first != LocalComments.end()) {
				open_thread(local_comment_identity(first->Id));
			}
		});
		connect(LocalElsewhereChip, &QAbstractButton::clicked, this, [this] { open_local_elsewhere_menu(); });
		connect(verticalScrollBar(), &QScrollBar::valueChanged, this, [this](int) {
			place_open_card();
			sync_edges();
			viewport()->update();
		});
	}

	conversation_cards_view::~conversation_cards_view() = default;

	// ---------------------------------------------------------------- inputs

	namespace {
		/// \brief An Overview count's listing and what Discuss's bar finds, as
		/// one set of threads; none while neither narrows.
		auto listed_threads(const discuss_filters& aFilters) -> std::optional<std::set<std::string>>
		{
			if (!aFilters.Found) {
				return aFilters.Listed;
			}
			if (!aFilters.Listed) {
				return aFilters.Found;
			}
			auto both = std::set<std::string>{ };
			std::ranges::set_intersection(*aFilters.Listed, *aFilters.Found, std::inserter(both, both.end()));
			return both;
		}
	} // namespace

	void conversation_cards_view::set_context_menu_builder(std::function<void(QMenu&, const std::string&)> aBuilder)
	{
		ContextMenuBuilder = std::move(aBuilder);
	}

	void conversation_cards_view::present_accepted_outside_diff(std::set<std::string> aThreads)
	{
		if (AcceptedOutsideDiff == aThreads) {
			return;
		}
		AcceptedOutsideDiff = std::move(aThreads);
		relayout_preserving_reader();
	}

	void conversation_cards_view::set_defect_badges(defect_badges aBadges)
	{
		if (DefectBadges == aBadges) {
			return;
		}
		DefectBadges = std::move(aBadges);
		relayout();
	}

	auto conversation_cards_view::thread_menu(const std::string& aIdentity) -> QMenu*
	{
		const auto at = std::ranges::find(Cards, aIdentity, &thread_card::Id);
		if (at == Cards.end() || (at->Draft && (at->UnsentReply.has_value() || at->MovedSuggestion))) {
			return nullptr;
		}
		if (at->Draft) {
			// [[BPR-1581]]. My draft's menu: Discuss shows it in its composer.
			auto* menu = new QMenu{ this };
			menu->setObjectName(QStringLiteral("draftContextMenu"));
			menu->setToolTipsVisible(true);
			menu->setAttribute(Qt::WA_DeleteOnClose);
			auto* const show = menu->addAction(QStringLiteral("Show in Discuss"));
			show->setObjectName(QStringLiteral("draftShowInDiscussAction"));
			show->setEnabled(static_cast<bool>(ActionDispatch));
			show->setToolTip(QStringLiteral("Open this draft in Discuss's composer, with room to write"));
			connect(show, &QAction::triggered, menu, [this, identity = at->Id] {
				if (ActionDispatch) {
					ActionDispatch(card_action::show_in_discuss, identity);
				}
			});
			// RFC-BPR-0127. Ask agent on my own unsent comment, Local or
			// Draft (the Notes tab's, once only a note's).
			auto* const ask = menu->addAction(at->Local ? QStringLiteral("Ask agent about this local comment") : QStringLiteral("Ask agent about this draft"));
			ask->setObjectName(at->Local ? QStringLiteral("localAskAgentAction") : QStringLiteral("draftAskAgentAction"));
			ask->setEnabled(static_cast<bool>(ActionDispatch));
			ask->setToolTip(at->Local ? QStringLiteral("Open the Agent tab with this local comment attached to your next question")
									  : QStringLiteral("Open the Agent tab with this draft attached to your next question"));
			connect(ask, &QAction::triggered, menu, [this, identity = at->Id] {
				if (ActionDispatch) {
					ActionDispatch(card_action::ask_agent, identity);
				}
			});
			return menu;
		}
		// Selection can rebuild Cards; retain this exact card across the dispatch.
		const auto card = *at; // NOLINT(performance-unnecessary-copy-initialization)
		choose(static_cast<std::size_t>(std::distance(Cards.begin(), at)), false);
		auto* menu = new QMenu{ this };
		menu->setObjectName(QStringLiteral("threadContextMenu"));
		menu->setToolTipsVisible(true);
		menu->setAttribute(Qt::WA_DeleteOnClose);
		const auto add = [this, menu, identity = card.Id](const card_action aKind, const QString& aText, const bool aEnabled, const QString& aReason) {
			auto* action = menu->addAction(aText);
			action->setEnabled(aEnabled && static_cast<bool>(ActionDispatch));
			action->setToolTip(aEnabled ? action->text() : aReason);
			connect(action, &QAction::triggered, menu, [this, identity, aKind] { if (ActionDispatch) { ActionDispatch(aKind, identity); } });
		};
		// [[BPR-1745]]. An outdated thread takes a reply by the thread.
		// [[BPR-1746]]. One GitHub refuses this viewer says why.
		add(card_action::reply, QStringLiteral("Reply"), (has_code_anchor(card) || card.ReplyOnThread) && card.ReplyRefusal == core::thread_reply_refusal::none,
			card.ReplyRefusal != core::thread_reply_refusal::none ? thread_reply_refusal_text(card.ReplyRefusal) : tr("This thread's line isn't in the code shown, so it can't take a reply here."));
		const auto readAction = core::conversation_read_action_for(card.UnreadCount > 0U,
																   std::ranges::any_of(card.Posts, [](const card_post& aPost) { return !aPost.Mine; }));
		add(readAction == core::conversation_read_action::mark_read ? card_action::mark_read : card_action::mark_unread,
			readAction == core::conversation_read_action::mark_read ? QStringLiteral("Mark read") : QStringLiteral("Mark unread"),
			ReadStateKnown && readAction != core::conversation_read_action::none,
			!ReadStateKnown ? tr("Read state is not available yet.") : tr("Every post in this conversation is yours."));
		menu->actions().back()->setObjectName(QStringLiteral("threadReadAction"));
		// [[BPR-1824]]. The core's own decision, with its reason: the pull
		// request's (sign-in, connection, server), then GitHub's word on this
		// viewer and thread. [[BPR-1826]]. A closed or merged pull request's
		// threads resolve as an open one's do.
		const auto resolutionRefusal = core::decide_thread_resolution(core::thread_resolution_input{
			.Capability      = ResolutionRefusal == core::thread_resolution_refusal::capability_absent ? core::github_capability_state::unknown : core::github_capability_state::supported,
			.AnonymousRead   = ResolutionRefusal == core::thread_resolution_refusal::anonymous_read,
			.Resolved        = card.Resolved,
			.Resolve         = !card.Resolved,
			.ViewerPermitted = card.ResolutionPermitted,
			.ReviewThread    = card.Kind == QStringLiteral("Inline thread"),
			.WriteConnection = ResolutionRefusal != core::thread_resolution_refusal::no_write_connection,
		});
		add(card.Resolved ? card_action::unresolve : card_action::resolve, card.Resolved ? QStringLiteral("Unresolve") : QStringLiteral("Resolve"),
			resolutionRefusal == core::thread_resolution_refusal::none, thread_resolution_refusal_text(resolutionRefusal, !card.Resolved));
		menu->actions().back()->setObjectName(QStringLiteral("threadResolveAction"));
		if (Feed) {
			// [[BPR-1581]]. The core's route decides where Open in Review
			// can go: any thread on a file, an outdated one among its file's
			// threads without a line.
			const auto route = core::route_workbench_thread(core::open_workbench_thread_intent{
				.Destination = core::workbench_thread_destination::review,
				.Origin      = core::workbench_thread_origin::discuss,
				.OnFile      = !card.Path.isEmpty(),
				.Placed      = has_code_anchor(card),
			});
			add(card_action::open_in_code, QStringLiteral("Open in Review"), route.Available, tr("This comment is not on a file; Review shows a file's threads beside its code."));
			menu->actions().back()->setObjectName(QStringLiteral("threadOpenInReviewAction"));
		} else {
			add(card_action::show_line, QStringLiteral("Show line"), has_code_anchor(card), tr("This thread's code anchor is unavailable."));
			// [[BPR-1581]]. The same thread with the rest of the conversation;
			// at its open card's picked post when it has one.
			const auto post = card.Id == Open && !Picked.empty() ? Picked : card.Id;
			auto*      show = menu->addAction(QStringLiteral("Show in Discuss"));
			show->setObjectName(QStringLiteral("threadShowInDiscussAction"));
			show->setEnabled(static_cast<bool>(ActionDispatch));
			show->setToolTip(QStringLiteral("Show this thread in Discuss, with the rest of the conversation"));
			connect(show, &QAction::triggered, menu, [this, post] { if (ActionDispatch) { ActionDispatch(card_action::show_in_discuss, post); } });
		}
		// RFC-BPR-0128 ([[BPR-2164]]). One Ask item, its quick asks under it,
		// in the place of Ask agent about this conversation and Was This
		// Addressed?. Custom question… attaches the conversation as Ask agent
		// did.
		if (AskMenuFiller && !card.Posts.empty()) {
			auto* const ask = menu->addMenu(QStringLiteral("Ask"));
			ask->setObjectName(QStringLiteral("threadAskMenu"));
			ask->menuAction()->setObjectName(QStringLiteral("threadAskMenuAction"));
			ask->menuAction()->setToolTip(QStringLiteral("Ask the agent a quick question about this thread"));
			AskMenuFiller(*ask, QString::fromStdString(card.Id), thread_title(card.Id));
		}
		if (!card.Posts.empty()) {
			auto* copy = menu->addAction(QStringLiteral("Copy first post"));
			copy->setObjectName(QStringLiteral("threadCopySource"));
			copy->setToolTip(QStringLiteral("Copy the first post as written, its label prefix included"));
			connect(copy, &QAction::triggered, menu, [body = card.Posts.front().Body] {
				if (auto* const clipboard = QGuiApplication::clipboard(); clipboard != nullptr) {
					clipboard->setText(body);
				}
			});
		}
		// [[BPR-1699]]. Mark all from the thread's author as read, for a
		// thread someone else started (a spammy bot's, typically). It reaches
		// past this thread, so it stands apart from the thread's own items.
		if (!card.Posts.empty() && !card.Posts.front().Mine && !card.Posts.front().Author.isEmpty()) {
			menu->addSeparator();
			const auto  login  = card.Posts.front().Author;
			auto* const author = add_author_read_action(*menu, login, unread_post_count_from(login), ReadStateKnown, false);
			author->setEnabled(author->isEnabled() && static_cast<bool>(AuthorReadDispatch));
			connect(author, &QAction::triggered, menu, [this, chosen = login.toStdString()] {
				const auto dispatch = AuthorReadDispatch;
				if (dispatch) {
					dispatch(chosen);
				}
			});
		}
		// [[BPR-2171]]. Whether this repository treats the author as a bot:
		// GitHub decides until a mark here says otherwise.
		if (Feed && !card.Posts.empty() && !card.Posts.front().Mine && !card.Posts.front().Author.isEmpty() && !card.Draft) {
			const auto login = card.Posts.front().Author.toStdString();
			const auto bot   = core::author_is_bot(login, BotMarks);
			auto*      mark  = menu->addAction(bot ? QStringLiteral("Mark %1 as Not a Bot").arg(card.Posts.front().Author) : QStringLiteral("Mark %1 as a Bot").arg(card.Posts.front().Author));
			mark->setObjectName(QStringLiteral("threadAuthorBotAction"));
			mark->setEnabled(static_cast<bool>(AuthorBotDispatch));
			mark->setToolTip(bot ? QStringLiteral("Show this author's comments as anyone's in this repository; Fold bots leaves them listed")
								 : QStringLiteral("Treat this author as a bot in this repository: Fold bots folds their comments"));
			connect(mark, &QAction::triggered, menu, [this, login, bot] {
				const auto dispatch = AuthorBotDispatch;
				if (dispatch) {
					dispatch(login, !bot);
				}
			});
		}
		if (ContextMenuBuilder) {
			menu->addSeparator();
			ContextMenuBuilder(*menu, card.Id);
		}
		return menu;
	}

	void conversation_cards_view::show_thread_menu(const std::string& aIdentity, QPoint aGlobalPosition)
	{
		if (auto* menu = thread_menu(aIdentity)) {
			if (aGlobalPosition.isNull()) {
				const auto note = note_rect(aIdentity);
				aGlobalPosition = viewport()->mapToGlobal(note.isEmpty() ? viewport()->rect().center() : QPoint{ note.left() + text_left, note.top() + name_height(font()) });
			}
			menu->popup(aGlobalPosition);
		}
	}

	void conversation_cards_view::contextMenuEvent(QContextMenuEvent* aEvent)
	{
		if (aEvent->reason() == QContextMenuEvent::Keyboard) {
			show_thread_menu(Current);
		} else if (const auto hit = hit_test(aEvent->pos())) {
			const auto identity = Cards[*hit].Id;
			show_thread_menu(identity, aEvent->globalPos());
		}
		aEvent->accept();
	}

	void conversation_cards_view::adopt(
		const std::vector<application::github_conversation_projection>& aConversations)
	{
		adopt(aConversations, AnchorFile);
	}

	void conversation_cards_view::adopt(
		const std::vector<application::github_conversation_projection>& aConversations,
		std::optional<core::file_identity>                              aFile)
	{
		if (Retained == aConversations && AnchorFile == aFile) {
			return;
		}
		if (Retained != aConversations) {
			// A changed snapshot need not change any text. Retain measurements
			// only for still-present roots; each use validates its inputs.
			auto roots = std::set<std::string>{ };
			for (const auto& node : aConversations) {
				if (node.Kind == application::github_conversation_kind::review_thread && !node.ParentId.has_value()) {
					roots.insert(node.Id);
				}
			}
			forget_measurements_if([&roots](const std::string& aId) {
				return !roots.contains(aId) && !aId.starts_with(draft_card_id);
			});
			Retained = aConversations;
			index_retained();
		}
		AnchorFile = std::move(aFile);
		relayout();
	}

	void conversation_cards_view::clear()
	{
		PullRequestComments = false;
		NewConversationBoundary.clear();
		clear_measurements();
		Previews.clear();
		Unfolded.clear();
		Retained.clear();
		AnnotatedBodies.clear();
		RetainedMarks.clear();
		RetainedHeaders.clear();
		RetainedLeads.clear();
		RetainedTourStops.clear();
		RetainedTourCounts.clear();
		RetainedTourLinks.clear();
		index_retained();
		Draft.reset();
		Current.clear();
		set_open({ });
		Picked.clear();
		PickedNext.clear();
		Hovered.clear();
		Replying.clear();
		ReadState.clear();
		ReadStateByThread.clear();
		ReadStateKnown = false;
		UnreadThreads.reset();
		UnreadConversations.reset();
		RepliesIndex.reset();
		PostedIn.reset();
		PullRequestCounts.reset();
		verticalScrollBar()->setValue(0);
		relayout();
	}

	void conversation_cards_view::index_retained()
	{
		UnreadThreads.reset();
		UnreadConversations.reset();
		RepliesIndex.reset();
		PostedIn.reset();
		PullRequestCounts.reset();
		RetainedFiles = detail::conversation_file_identities(Retained, KnownFiles);
		RetainedById.clear();
		PullRequestRoots.clear();
		ThreadOrigins.clear();
		PullRequestCounts.reset();
		auto threadRoots = std::unordered_map<std::string_view, std::size_t>{ };
		for (std::size_t index = 0; index < Retained.size(); ++index) {
			const auto& node = Retained[index];
			if (!node.ParentId && node.Path.empty() && !node.Deleted && (node.Kind == application::github_conversation_kind::issue_comment || node.Kind == application::github_conversation_kind::review)) {
				PullRequestRoots.push_back(index);
			}
			if (node.Kind == application::github_conversation_kind::review_thread && !node.ParentId) {
				threadRoots.emplace(node.Id, index);
			}
		}
		// [[BPR-1779]]. A thread was posted in its first comment's review, at
		// its first comment's time.
		for (const auto& node : Retained) {
			if (node.Kind != application::github_conversation_kind::review_comment || !node.ParentId) {
				continue;
			}
			if (const auto root = threadRoots.find(*node.ParentId); root != threadRoots.end()) {
				ThreadOrigins.try_emplace(root->second, node.ReviewId, node.CreatedAt);
			}
		}
		RetainedRoot.clear();
		RetainedDepth.clear();
		RetainedByFile.clear();
		const auto bodyOf = [](const application::github_conversation_projection& aNode) -> const std::string& {
			return aNode.ReviewerProse.has_value() ? *aNode.ReviewerProse : aNode.Body;
		};
		const auto reuseBodies = std::ranges::equal(Retained, AnnotatedBodies, { }, bodyOf);
		if (!Retained.empty() && !reuseBodies) {
			AnnotatedBodies.clear();
			RetainedMarks.clear();
			RetainedHeaders.clear();
			RetainedLeads.clear();
			RetainedTourStops.clear();
			AnnotatedBodies.reserve(Retained.size());
			RetainedMarks.reserve(Retained.size());
			RetainedHeaders.reserve(Retained.size());
			RetainedLeads.reserve(Retained.size());
			RetainedTourStops.reserve(Retained.size());
			for (const auto& node : Retained) {
				// [[BPR-1083, BPR-1086]]. An annotation depends on the exact
				// accepted body, including a tour stop's narrative boundary.
				const auto& body       = bodyOf(node);
				const auto  segment    = core::published_feedback_segment(body);
				const auto  annotation = core::recognize_feedback_body(body, segment);
				const auto  recognized = annotation.Status == core::feedback_prefix_status::recognized && annotation.Label.has_value()
					&& annotation.Subject.has_value();
				AnnotatedBodies.push_back(body);
				RetainedMarks.push_back(recognized ? feedback_body_mark{ .Label    = annotation.Label,
																		 .Emphasis = feedback_mark_emphasis_of(annotation),
																		 .Name     = feedback_mark_name(annotation, body) }
												   : feedback_body_mark{ });
				const auto lead = lead_of(body, segment);
				RetainedLeads.push_back(lead);
				RetainedHeaders.push_back(recognized ? header_length_of(body, annotation, lead) : 0);
				// [[BPR-1806]]. A thread's first post may be a published
				// tour stop; a reply never is one.
				RetainedTourStops.push_back(node.Deleted ? std::nullopt : core::recognize_published_tour_stop(body));
				++BodyAnnotations;
			}
			auto stops  = std::vector<core::published_tour_stop>{ };
			auto owners = std::vector<std::size_t>{ };
			for (std::size_t index = 0U; index < RetainedTourStops.size(); ++index) {
				if (RetainedTourStops[index].has_value()) {
					stops.push_back(*RetainedTourStops[index]);
					owners.push_back(index);
				}
			}
			const auto counts  = core::published_tour_stop_counts(stops);
			RetainedTourCounts = std::vector<std::optional<std::size_t>>(Retained.size());
			for (std::size_t index = 0U; index < owners.size(); ++index) {
				RetainedTourCounts[owners[index]] = counts[index];
			}
			// [[BPR-1810]]. Where each stop's Previous and Next lead, as
			// retained indexes.
			const auto links  = core::published_tour_stop_neighbours(stops);
			RetainedTourLinks = std::vector<core::published_tour_stop_links>(Retained.size());
			const auto owner  = [&owners](const std::optional<std::size_t> aStop) -> std::optional<std::size_t> {
				return aStop.has_value() ? std::optional{ owners[*aStop] } : std::nullopt;
			};
			for (std::size_t index = 0U; index < owners.size(); ++index) {
				RetainedTourLinks[owners[index]] = { .Previous = owner(links[index].Previous), .Next = owner(links[index].Next) };
			}
		}
		RetainedById.reserve(Retained.size());
		for (std::size_t index = 0U; index < Retained.size(); ++index) {
			// The first node with an identity answers for it.
			RetainedById.emplace(Retained[index].Id, index);
		}
		// A root is the topmost retained ancestor: a parent that is not
		// retained makes its child a root, and the walk is bounded by the
		// node count so no cycle can spin.
		RetainedRoot.reserve(Retained.size());
		RetainedDepth.reserve(Retained.size());
		RetainedByFile.reserve(Retained.size());
		for (std::size_t index = 0U; index < Retained.size(); ++index) {
			auto current = index;
			auto depth   = std::size_t{ 0U };
			while (Retained[current].ParentId.has_value() && depth < RetainedById.size()) {
				const auto parent = RetainedById.find(*Retained[current].ParentId);
				if (parent == RetainedById.end()) {
					break;
				}
				current = parent->second;
				++depth;
			}
			RetainedRoot.push_back(current);
			RetainedDepth.push_back(depth);
			RetainedByFile.emplace_back(RetainedFiles[current], index);
		}
		std::ranges::sort(RetainedByFile);
	}

	void conversation_cards_view::set_scope(const cards_scope aScope)
	{
		if (Scope == aScope) {
			return;
		}
		Scope = aScope;
		verticalScrollBar()->setValue(0);
		relayout();
	}

	auto conversation_cards_view::scope() const noexcept -> cards_scope
	{
		return Scope;
	}

	void conversation_cards_view::set_anchor_file(std::optional<core::file_identity> aFile)
	{
		if (AnchorFile == aFile) {
			return;
		}
		AnchorFile = std::move(aFile);
		verticalScrollBar()->setValue(0);
		relayout();
	}

	void conversation_cards_view::set_line_locator(card_line_locator aLocator)
	{
		Locator = std::move(aLocator);
		relayout();
	}

	void conversation_cards_view::set_draft(
		std::optional<core::review_comment_draft>   aDraft,
		std::optional<core::file_comparison_digest> aCurrentComparison)
	{
		if (Draft == aDraft && CurrentComparison == aCurrentComparison) {
			return;
		}
		// [[BPR-1290]]. A reply is written in place inside its thread and
		// draws no note of its own, so typing it changes no note.
		const auto noted = [](const std::optional<core::review_comment_draft>& aValue) {
			return aValue.has_value() && !aValue->ReplyToThread.has_value() && !aValue->shared();
		};
		auto affects = noted(Draft) || noted(aDraft) || CurrentComparison != aCurrentComparison;
		// [[BPR-1212]]. While the draft is written in the drawer its composer
		// shows the text, so typing it changes no note either.
		if (writing_draft() && Draft.has_value() && aDraft.has_value() && CurrentComparison == aCurrentComparison
			&& Draft->Id == aDraft->Id && Draft->Anchor == aDraft->Anchor && Draft->ReplyToThread == aDraft->ReplyToThread
			&& Draft->State == aDraft->State) {
			affects = false;
		}
		if (!noted(aDraft)) {
			forget_measurements_if([](const std::string& aId) { return aId == draft_card_id; });
		}
		Draft             = std::move(aDraft);
		CurrentComparison = std::move(aCurrentComparison);
		if (affects) {
			relayout();
		}
	}

	void conversation_cards_view::set_saved_drafts(std::vector<core::review_comment_draft> aDrafts)
	{
		set_saved_drafts(std::move(aDrafts), { });
	}

	void conversation_cards_view::set_saved_drafts(std::vector<core::review_comment_draft> aDrafts, std::vector<core::reply_draft_decision> aReplies)
	{
		if (SavedDrafts == aDrafts && UnsentReplies == aReplies) {
			return;
		}
		forget_measurements_if([](const std::string& aId) { return aId.starts_with(draft_card_id) && aId != draft_card_id; });
		// [[BPR-1374]]. A thread's note changes with the reply marked on it.
		if (UnsentReplies != aReplies) {
			forget_measurements_if([](const std::string& aId) { return aId.starts_with("review-thread:"); });
		}
		SavedDrafts   = std::move(aDrafts);
		UnsentReplies = std::move(aReplies);
		relayout();
	}

	auto conversation_cards_view::unsent_reply_notice(const core::reply_draft_standing aStanding) -> QString
	{
		switch (aStanding) {
		case core::reply_draft_standing::thread_resolved: return tr("The thread this replies to was resolved on GitHub.");
		case core::reply_draft_standing::thread_deleted:  return tr("The thread this replies to was deleted on GitHub.");
		case core::reply_draft_standing::thread_unknown:  return tr("GitHub did not say whether the thread this replies to is still there.");
		case core::reply_draft_standing::none:
		case core::reply_draft_standing::answerable:      break;
		}
		return { };
	}

	auto conversation_cards_view::kept_reply_identity(const core::review_draft_id aDraft) -> std::string
	{
		return std::string{ draft_card_id } + ":reply:" + std::to_string(aDraft.value());
	}

	void conversation_cards_view::set_moved_suggestions(std::vector<moved_suggestion_card> aMoved)
	{
		if (MovedSuggestions == aMoved) {
			return;
		}
		forget_measurements_if([](const std::string& aId) { return aId.starts_with(std::string{ draft_card_id } + ":moved:"); });
		MovedSuggestions = std::move(aMoved);
		relayout();
	}

	void conversation_cards_view::set_local_comments(std::vector<local_comment_card> aComments)
	{
		if (LocalComments == aComments) {
			return;
		}
		forget_measurements_if([](const std::string& aId) { return aId.starts_with("local:"); });
		// A thread holding a Local reply is measured again with it.
		for (const auto& comment : aComments) {
			if (comment.ReplyToThread) {
				forget_measurements_if([thread = "review-thread:" + *comment.ReplyToThread](const std::string& aId) { return aId == thread; });
			}
		}
		for (const auto& comment : LocalComments) {
			if (comment.ReplyToThread) {
				forget_measurements_if([thread = "review-thread:" + *comment.ReplyToThread](const std::string& aId) { return aId == thread; });
			}
		}
		LocalComments = std::move(aComments);
		// RFC-BPR-0127. A Local comment saved, changed elsewhere or gone ends
		// its edit in place.
		if (CommentEdit.has_value()) {
			if (const auto local = local_comment_of(CommentEdit->Post); local.has_value()) {
				const auto comment = std::ranges::find(LocalComments, *local, &local_comment_card::Id);
				if (comment == LocalComments.end() || comment->Body.toStdString() != CommentEdit->Original) {
					CommentEdit.reset();
				}
			}
		}
		relayout();
	}

	auto conversation_cards_view::local_comments() const noexcept -> const std::vector<local_comment_card>&
	{
		return LocalComments;
	}

	auto conversation_cards_view::local_comment_identity(const std::uint64_t aId) -> std::string
	{
		return "local:" + std::to_string(aId);
	}

	auto conversation_cards_view::local_comment_of(const std::string& aIdentity) -> std::optional<std::uint64_t>
	{
		if (!aIdentity.starts_with("local:")) {
			return std::nullopt;
		}
		auto              value = std::uint64_t{ 0U };
		const auto* const first = aIdentity.data() + 6;
		const auto* const last  = aIdentity.data() + aIdentity.size();
		const auto [end, error] = std::from_chars(first, last, value);
		return error == std::errc{ } && end == last && value != 0U ? std::optional{ value } : std::nullopt;
	}

	auto comment_state_words(const bool aLocal, const bool aDraft, const bool aInReview) -> QString
	{
		return aLocal   ? QStringLiteral("Local comment, only on this computer")
			: !aDraft   ? QStringLiteral("Published")
			: aInReview ? QStringLiteral("Draft, in your review")
						: QStringLiteral("Draft, not in your review");
	}

	auto conversation_cards_view::moved_suggestion_identity(const core::review_draft_id aDraft) -> std::string
	{
		return std::string{ draft_card_id } + ":moved:" + std::to_string(aDraft.value());
	}

	auto conversation_cards_view::moved_suggestion_notice(const moved_suggestion_card& aMoved) -> QString
	{
		const auto lines = [](const std::uint32_t aFirst, const std::uint32_t aLast) {
			return aFirst == aLast ? tr("line %1").arg(aLast + 1U) : tr("lines %1–%2").arg(aFirst + 1U).arg(aLast + 1U);
		};
		const auto& draft   = aMoved.Draft;
		const auto  written = tr("Written on %1 at %2.").arg(aMoved.EarlierHead, lines(draft.StartLine.value_or(draft.Anchor.Line), draft.Anchor.Line));
		const auto& move    = aMoved.Move;
		if (move.Carry.has_value()) {
			return tr("%1 Those lines are unchanged here, at %2.").arg(written, lines(move.Carry->first, move.Carry->second));
		}
		switch (move.Refusal) {
		case core::suggestion_head_move_refusal::changed_where_edited:
			return tr("%1 The file changed where it was edited, so it is not carried. Copy the change to write it again.").arg(written);
		case core::suggestion_head_move_refusal::second_block:
			return tr("%1 Its words hold a suggestion of their own, so it does not open in the code. Copy the change to write it again.").arg(written);
		case core::suggestion_head_move_refusal::lines_unknown:
		case core::suggestion_head_move_refusal::none:
			break;
		}
		return tr("%1 Its lines could not be compared with this head, so it is not carried. Copy the change to write it again.").arg(written);
	}

	void conversation_cards_view::set_viewer_login(const QString& aLogin)
	{
		if (Viewer == aLogin) {
			return;
		}
		Viewer = aLogin;
		RepliesIndex.reset();
		PostedIn.reset();
		relayout();
	}

	void conversation_cards_view::set_thread_dispatch(card_thread_dispatch aDispatch)
	{
		ThreadDispatch = std::move(aDispatch);
	}

	void conversation_cards_view::set_action_dispatch(card_action_dispatch aDispatch)
	{
		ActionDispatch = std::move(aDispatch);
	}

	void conversation_cards_view::set_discuss_notes(std::vector<discuss_note> aNotes)
	{
		if (DiscussNotes == aNotes) {
			return;
		}
		DiscussNotes = std::move(aNotes);
		if (timeline() && !PullRequestComments) {
			relayout();
		}
	}

	auto conversation_cards_view::discuss_notes() const noexcept -> const std::vector<discuss_note>&
	{
		return DiscussNotes;
	}

	void conversation_cards_view::set_note_dispatch(std::function<void(const std::string&)> aDispatch)
	{
		NoteDispatch = std::move(aDispatch);
	}

	void conversation_cards_view::set_feed(const bool aFeed)
	{
		if (Feed == aFeed) {
			return;
		}
		Feed = aFeed;
		if (Feed) {
			PullRequestComments = false;
			NewConversationBoundary.clear();
		}
		setVerticalScrollBarPolicy(Feed ? Qt::ScrollBarAsNeeded : Qt::ScrollBarAlwaysOff);
		// RFC-BPR-0146 ([[BPR-2576]]). In Discuss the cards are a layout of
		// the page List is the other layout of, on the page's one ground;
		// beside the code and on Overview they stay on the drawer's.
		viewport()->setBackgroundRole(Feed ? discuss_page::ground : QPalette::Window);
		verticalScrollBar()->setValue(0);
		setAccessibleName(Feed ? QStringLiteral("Threads") : QStringLiteral("Threads in this file"));
		invalidate_cards();
		relayout();
	}

	auto conversation_cards_view::feed() const noexcept -> bool
	{
		return Feed;
	}

	void conversation_cards_view::set_filters(const discuss_filters aFilters)
	{
		if (Filters == aFilters) {
			return;
		}
		Filters = aFilters;
		relayout();
	}

	auto conversation_cards_view::filters() const noexcept -> discuss_filters
	{
		return Filters;
	}

	void conversation_cards_view::present_reactions(std::map<std::string, core::reaction_summary> aBySubject)
	{
		if (ReactionsBySubject == aBySubject) {
			return;
		}
		ReactionsBySubject = std::move(aBySubject);
		if (OpenCard != nullptr) {
			OpenCard->present_reactions([this](const std::string& aPost) { return reactions_of(aPost); });
		}
	}

	auto conversation_cards_view::reactions_of(const std::string_view aPost) const -> std::optional<core::reaction_summary>
	{
		// A post is named by its kind and its GitHub node; reactions by the node.
		for (const auto prefix : { std::string_view{ "review-comment:" }, std::string_view{ "issue-comment:" }, std::string_view{ "review:" } }) {
			if (aPost.starts_with(prefix)) {
				const auto found = ReactionsBySubject.find(std::string{ aPost.substr(prefix.size()) });
				return found == ReactionsBySubject.end() ? std::nullopt : std::optional{ found->second };
			}
		}
		return std::nullopt;
	}

	void conversation_cards_view::set_reaction_dispatch(std::function<void(const std::string&, core::reaction_content)> aDispatch)
	{
		ReactionDispatch = std::move(aDispatch);
	}

	void conversation_cards_view::set_comment_edit_offered(const bool aOffered)
	{
		if (CommentEditOffered == aOffered) {
			return;
		}
		CommentEditOffered = aOffered;
		// [[BPR-1775]]. A withdrawn offer ends an edit; nothing is sent.
		if (!aOffered) {
			CommentEdit.reset();
		}
		rebuild_open_card();
	}

	auto conversation_cards_view::comment_edit_offered() const noexcept -> bool
	{
		return CommentEditOffered;
	}

	auto tour_stop_badge(const core::published_tour_stop& aStop, const std::optional<std::size_t> aCount) -> QString
	{
		return aCount.has_value() ? QStringLiteral("Stop %1 of %2").arg(aStop.Ordinal).arg(*aCount) : QStringLiteral("Stop %1").arg(aStop.Ordinal);
	}

	void conversation_cards_view::set_tour_open_offered(const bool aOffered)
	{
		if (TourOpenOffered == aOffered) {
			return;
		}
		TourOpenOffered = aOffered;
		rebuild_open_card();
	}

	auto thread_claim_words(const core::addressed_claim aClaim) -> QString
	{
		switch (aClaim) {
		case core::addressed_claim::addressed:     return QStringLiteral("Addressed");
		case core::addressed_claim::partly:        return QStringLiteral("Partly");
		case core::addressed_claim::not_addressed: return QStringLiteral("Not addressed");
		case core::addressed_claim::cannot_tell:   return QStringLiteral("Unclear");
		}
		return { };
	}

	void conversation_cards_view::set_thread_claims(std::map<std::string, thread_claim> aClaims)
	{
		if (Claims == aClaims) {
			return;
		}
		Claims = std::move(aClaims);
		rebuild_open_card();
		viewport()->update();
	}

	void conversation_cards_view::set_ask_menu_filler(ask_menu_filler aFiller)
	{
		AskMenuFiller = std::move(aFiller);
		rebuild_open_card();
	}

	auto conversation_cards_view::thread_title(const std::string& aThread) const -> QString
	{
		const auto at = std::ranges::find(Cards, aThread, &thread_card::Id);
		if (at == Cards.end()) {
			return QStringLiteral("Thread");
		}
		if (at->Path.isEmpty()) {
			return QStringLiteral("Conversation");
		}
		return at->Line ? QStringLiteral("Thread on line %1").arg(*at->Line) : QStringLiteral("Thread on %1").arg(QFileInfo{ at->Path }.fileName());
	}

	void conversation_cards_view::set_addressed_threads(std::set<std::string> aThreads)
	{
		if (AddressedThreads == aThreads) {
			return;
		}
		AddressedThreads = std::move(aThreads);
		rebuild_open_card();
	}

	auto conversation_cards_view::tour_open_offered() const noexcept -> bool
	{
		return TourOpenOffered;
	}

	void conversation_cards_view::set_tour_open_dispatch(std::function<void(const std::string&, const core::published_tour_stop&)> aDispatch)
	{
		TourOpenDispatch = std::move(aDispatch);
		rebuild_open_card();
	}

	void conversation_cards_view::set_tour_step_dispatch(std::function<void(const std::string&)> aDispatch)
	{
		TourStepDispatch = std::move(aDispatch);
	}

	auto conversation_cards_view::step_tour(const bool aForward) -> bool
	{
		const auto index = card_index(Open);
		if (!index.has_value() || Cards[*index].Posts.empty()) {
			return false;
		}
		const auto& post     = Cards[*index].Posts.front();
		const auto& reaching = aForward ? post.TourNext : post.TourPrevious;
		if (!post.TourStop.has_value() || !reaching.has_value()) {
			return false;
		}
		// The stepped-to plate takes focus on the same chevron, so the
		// keyboard can go on stepping, when the stepping plate held it.
		const auto thread = reaching->Thread;
		const auto focus  = OpenCard != nullptr && OpenCard->isAncestorOf(QApplication::focusWidget());
		TourStepThread    = thread;
		TourStepFocus     = focus ? (aForward ? QStringLiteral("threadPostTourNext") : QStringLiteral("threadPostTourPrevious")) : QString{ };
		if (const auto dispatch = TourStepDispatch; dispatch) {
			dispatch(thread);
		} else if (card_index(thread).has_value()) {
			open_thread(thread);
		}
		if (!TourStepThread.empty() && Open == TourStepThread) {
			focus_tour_step();
		}
		TourStepThread.clear();
		TourStepFocus.clear();
		return true;
	}

	void conversation_cards_view::focus_tour_step()
	{
		const auto name = std::exchange(TourStepFocus, QString{ });
		TourStepThread.clear();
		if (name.isEmpty() || OpenCard == nullptr || OpenCard->posts().empty() || OpenCard->posts().front()->tour_plate() == nullptr) {
			return;
		}
		auto* const plate  = OpenCard->posts().front()->tour_plate();
		auto*       chosen = plate->findChild<QAbstractButton*>(name);
		if (chosen == nullptr || !chosen->isEnabled()) {
			// At the tour's end the other chevron keeps the keyboard on the plate.
			chosen = plate->findChild<QAbstractButton*>(name == QStringLiteral("threadPostTourNext") ? QStringLiteral("threadPostTourPrevious") : QStringLiteral("threadPostTourNext"));
		}
		if (chosen != nullptr && chosen->isEnabled()) {
			chosen->setFocus(Qt::OtherFocusReason);
		}
	}

	auto conversation_cards_view::comment_editable(const std::string_view aPost) const -> bool
	{
		// RFC-BPR-0127. My Local comment is always mine to edit, here.
		if (const auto local = local_comment_of(std::string{ aPost }); local.has_value()) {
			return std::ranges::contains(LocalComments, *local, &local_comment_card::Id);
		}
		if (!CommentEditOffered) {
			return false;
		}
		const auto node = std::ranges::find_if(Retained, [aPost](const auto& aNode) { return aNode.Id == aPost && !aNode.Deleted; });
		if (node == Retained.end()) {
			return false;
		}
		const auto mine = !Viewer.isEmpty() && text(node->AuthorLogin) == Viewer;
		return core::comment_edit_offered(aPost, mine, false);
	}

	void conversation_cards_view::set_comment_edit_dispatch(std::function<void(const comment_edit_save&)> aDispatch)
	{
		CommentEditDispatch = std::move(aDispatch);
	}

	auto conversation_cards_view::begin_comment_edit(const std::string& aPost) -> bool
	{
		if (!comment_editable(aPost)) {
			return false;
		}
		if (CommentEdit.has_value() && CommentEdit->Post == aPost) {
			present_comment_edit();
			return true;
		}
		if (CommentEdit.has_value() && CommentEdit->Saving) {
			return false;
		}
		const auto holder = std::ranges::find_if(Cards, [&aPost](const thread_card& aCard) {
			return (!aCard.Draft || aCard.Local) && std::ranges::any_of(aCard.Posts, [&aPost](const card_post& aCardPost) { return aCardPost.Id == aPost; });
		});
		if (holder == Cards.end()) {
			return false;
		}
		if (const auto local = local_comment_of(aPost); local.has_value()) {
			const auto comment = std::ranges::find(LocalComments, *local, &local_comment_card::Id);
			const auto body    = comment->Body.toStdString();
			CommentEdit        = comment_edit_session{ .Post = aPost, .Original = body, .Text = body };
		} else {
			// [[BPR-1775]]. GitHub's exact body as the read gave it, never the
			// prose the card shows: a save is compared with what GitHub has.
			const auto node = std::ranges::find_if(Retained, [&aPost](const auto& aNode) { return aNode.Id == aPost; });
			CommentEdit     = comment_edit_session{ .Post = aPost, .Original = node->Body, .Text = node->Body };
		}
		if (Open != holder->Id) {
			open_thread(holder->Id);
		}
		present_comment_edit();
		return true;
	}

	auto conversation_cards_view::comment_editing() const -> std::optional<std::string>
	{
		return CommentEdit.has_value() ? std::optional{ CommentEdit->Post } : std::nullopt;
	}

	void conversation_cards_view::present_comment_edit_status(const QString& aText, const bool aSaving)
	{
		if (!CommentEdit.has_value()) {
			return;
		}
		CommentEdit->Status = aText;
		CommentEdit->Saving = aSaving;
		present_comment_edit();
	}

	void conversation_cards_view::offer_newer_comment(std::string aNewer)
	{
		if (!CommentEdit.has_value()) {
			return;
		}
		CommentEdit->Newer = std::move(aNewer);
		present_comment_edit();
	}

	void conversation_cards_view::close_comment_edit()
	{
		if (!CommentEdit.has_value()) {
			return;
		}
		const auto hadFocus = OpenCard != nullptr && OpenCard->comment_editor() != nullptr && OpenCard->comment_editor()->hasFocus();
		CommentEdit.reset();
		present_comment_edit();
		if (hadFocus) {
			setFocus(Qt::OtherFocusReason);
		}
	}

	auto conversation_cards_view::comment_edit_original() const -> std::string
	{
		return CommentEdit.has_value() ? CommentEdit->Original : std::string{ };
	}

	auto conversation_cards_view::comment_editor() const -> scoped_prose_editor*
	{
		return OpenCard != nullptr ? OpenCard->comment_editor() : nullptr;
	}

	auto conversation_cards_view::comment_edit_save_button() const -> QAbstractButton*
	{
		return OpenCard != nullptr ? OpenCard->comment_edit_save_button() : nullptr;
	}

	auto conversation_cards_view::comment_edit_cancel_button() const -> QAbstractButton*
	{
		return OpenCard != nullptr ? OpenCard->comment_edit_cancel_button() : nullptr;
	}

	auto conversation_cards_view::comment_edit_newer_button() const -> QAbstractButton*
	{
		return OpenCard != nullptr ? OpenCard->comment_edit_newer_button() : nullptr;
	}

	auto conversation_cards_view::comment_edit_status() const -> QLabel*
	{
		return OpenCard != nullptr ? OpenCard->comment_edit_status() : nullptr;
	}

	void conversation_cards_view::present_comment_edit()
	{
		if (OpenCard == nullptr) {
			return;
		}
		if (!CommentEdit.has_value()) {
			OpenCard->present_comment_edit(std::nullopt);
			return;
		}
		OpenCard->present_comment_edit(comment_edit_presentation{
			.Post   = CommentEdit->Post,
			.Text   = CommentEdit->Text,
			.Status = CommentEdit->Status,
			.Saving = CommentEdit->Saving,
			.Newer  = CommentEdit->Newer.has_value(),
			.Local  = local_comment_of(CommentEdit->Post).has_value(),
		});
	}

	void conversation_cards_view::save_comment_edit()
	{
		if (!CommentEdit.has_value() || CommentEdit->Saving) {
			return;
		}
		// RFC-BPR-0127. My Local comment is saved only on this computer, at
		// the revision editing began from; the window's answer ends the edit.
		if (const auto local = local_comment_of(CommentEdit->Post); local.has_value()) {
			const auto comment = std::ranges::find(LocalComments, *local, &local_comment_card::Id);
			if (comment == LocalComments.end() || !LocalEditDispatch) {
				return;
			}
			if (CommentEdit->Text == CommentEdit->Original) {
				close_comment_edit();
				return;
			}
			CommentEdit->Saving = true;
			present_comment_edit();
			const auto dispatch = LocalEditDispatch;
			dispatch(comment->Id, comment->Revision, CommentEdit->Text);
			return;
		}
		const auto dispatch = CommentEditDispatch;
		if (dispatch) {
			dispatch(comment_edit_save{ .Post = CommentEdit->Post, .Original = CommentEdit->Original, .Body = CommentEdit->Text });
		}
	}

	void conversation_cards_view::present_thread_resolutions(std::map<std::string, thread_resolution_presentation> aByThread)
	{
		if (ResolutionsByThread == aByThread) {
			return;
		}
		const auto resolved = [](const auto& aResolutions, const application::github_conversation_projection& aNode) {
			const auto found = aResolutions.find(aNode.Id);
			return found == aResolutions.end() ? aNode.Resolved : found->second.Resolved;
		};
		const auto changed  = std::ranges::any_of(Retained, [&](const auto& aNode) {
			return resolved(ResolutionsByThread, aNode) != resolved(aByThread, aNode);
		});
		ResolutionsByThread = std::move(aByThread);
		if (changed) {
			RepliesIndex.reset();
		}
		if (changed || !Built.empty()) {
			relayout();
			return;
		}
		// If resolution itself stayed the same, only the closed cards'
		// menus need the new permission and pending state.
		for (auto& card : Cards) {
			if (card.Kind != QStringLiteral("Inline thread")) {
				continue;
			}
			const auto found         = ResolutionsByThread.find(card.Id);
			card.ResolutionPending   = found != ResolutionsByThread.end() && found->second.Pending;
			card.ResolutionPermitted = found != ResolutionsByThread.end()
				&& (found->second.Resolved ? found->second.CanUnresolve : found->second.CanResolve);
		}
	}

	void conversation_cards_view::set_resolution_offered(const bool aOffered)
	{
		set_resolution_refusal(aOffered ? core::thread_resolution_refusal::none : core::thread_resolution_refusal::no_write_connection);
	}

	auto conversation_cards_view::resolution_offered() const noexcept -> bool
	{
		return ResolutionOffered;
	}

	void conversation_cards_view::set_resolution_refusal(const core::thread_resolution_refusal aRefusal)
	{
		if (ResolutionRefusal == aRefusal) {
			return;
		}
		ResolutionRefusal = aRefusal;
		ResolutionOffered = aRefusal == core::thread_resolution_refusal::none;
		// The next menu reads this refusal directly. An open card also
		// needs to update its controls.
		if (!Built.empty()) {
			relayout();
		}
	}

	auto conversation_cards_view::resolution_refusal() const noexcept -> core::thread_resolution_refusal
	{
		return ResolutionRefusal;
	}

	void conversation_cards_view::set_pull_request_author(const QString& aLogin)
	{
		if (PullRequestAuthor == aLogin) {
			return;
		}
		PullRequestAuthor = aLogin;
		relayout();
	}

	void conversation_cards_view::set_excerpt_locator(card_excerpt_locator aLocator)
	{
		ExcerptLocator = std::move(aLocator);
		relayout();
	}

	void conversation_cards_view::set_layout_observer(std::function<void()> aObserver)
	{
		LayoutObserver = std::move(aObserver);
	}

	void conversation_cards_view::set_marks_observer(std::function<void()> aObserver)
	{
		MarksObserver = std::move(aObserver);
	}

	void conversation_cards_view::set_scroll_forward(std::function<bool(QWheelEvent&)> aForward)
	{
		ScrollForward = std::move(aForward);
		// [[BPR-2362]]. At the cards' own edge, a new vertical gesture can
		// still move the comparison. Give the cards that first movement.
		setProperty(nested_scroll_latch::wheel_axis_without_range_property, ScrollForward ? static_cast<int>(Qt::Vertical) : 0);
	}

	void conversation_cards_view::set_link_dispatch(std::function<void(const std::string&, const std::string&)> aDispatch)
	{
		LinkDispatch = std::move(aDispatch);
	}

	void conversation_cards_view::set_reference_dispatch(std::function<void(core::reference_page)> aDispatch)
	{
		ReferenceDispatch = std::move(aDispatch);
		for (const auto& [id, built] : Built) {
			if (built->label_controls() != nullptr) {
				bind_reference(*built->label_controls());
			}
		}
	}

	void conversation_cards_view::bind_reference(feedback_label_controls& aLabels)
	{
		if (!ReferenceDispatch) {
			aLabels.set_reference_dispatch({ });
			return;
		}
		aLabels.set_reference_dispatch([this](const core::reference_page aPage) {
			// The view's dispatch can be replaced while a card is open; ask
			// the current one.
			const auto dispatch = ReferenceDispatch;
			if (dispatch) {
				dispatch(aPage);
			}
		});
	}

	void conversation_cards_view::set_image_dispatch(std::function<void(const std::string&, std::vector<core::markdown_image_reference>)> aDispatch)
	{
		ImageDispatch = std::move(aDispatch);
	}

	void conversation_cards_view::set_suggestion_locator(card_suggestion_locator aLocator)
	{
		SuggestionLocator = std::move(aLocator);
	}

	void conversation_cards_view::set_code_theme(const markdown_code_theme& aTheme)
	{
		CodeTheme = aTheme;
		for (const auto& [id, built] : Built) {
			built->set_code_theme(aTheme);
		}
	}

	void conversation_cards_view::set_code_syntax_dispatch(std::function<void(std::vector<application::markdown_code_syntax_request>)> aDispatch)
	{
		CodeDispatch = std::move(aDispatch);
	}

	void conversation_cards_view::apply_markdown_code_syntax(const application::markdown_code_syntax_publication& aSpans)
	{
		for (const auto& [id, built] : Built) {
			built->apply_code_syntax(aSpans);
		}
	}

	void conversation_cards_view::set_permalink_repository(std::optional<core::markdown_repository> aRepository)
	{
		if (PermalinkRepository == aRepository) {
			return;
		}
		PermalinkRepository = std::move(aRepository);
		for (const auto& [id, built] : Built) {
			built->set_permalink_repository(PermalinkRepository);
		}
	}

	void conversation_cards_view::set_permalink_dispatch(std::function<void(std::vector<application::markdown_blob_snippet_request>)> aDispatch)
	{
		PermalinkDispatch = std::move(aDispatch);
	}

	void conversation_cards_view::apply_markdown_permalink_snippet(const application::markdown_blob_snippet_publication& aSnippet)
	{
		for (const auto& [id, built] : Built) {
			built->apply_permalink_snippet(aSnippet);
		}
	}

	void conversation_cards_view::request_permalink_snippets()
	{
		for (const auto& [id, built] : Built) {
			built->request_permalink_snippets();
		}
	}

	void conversation_cards_view::apply_markdown_image(const application::markdown_image_projection& aImage)
	{
		for (const auto& [id, built] : Built) {
			built->apply_image(aImage);
		}
	}

	void conversation_cards_view::set_images_shown(const bool aShown)
	{
		ImagesShown = aShown;
		for (const auto& [id, built] : Built) {
			built->set_images_shown(aShown);
		}
	}

	void conversation_cards_view::request_images()
	{
		for (const auto& [id, built] : Built) {
			built->request_images();
		}
	}

	void conversation_cards_view::set_reply_text_dispatch(std::function<void(const std::string&, const QString&)> aDispatch)
	{
		ReplyTextDispatch = std::move(aDispatch);
	}

	// ---------------------------------------------------------------- counts

	auto conversation_cards_view::thread_count() const noexcept -> std::size_t
	{
		// [[BPR-2171]]. What a closed fold holds is still counted.
		return FoldedComments + static_cast<std::size_t>(std::ranges::count_if(Cards, [](const thread_card& aCard) { return !aCard.Draft; }));
	}

	auto conversation_cards_view::unresolved_count() const noexcept -> std::size_t
	{
		return FoldedUnresolved + static_cast<std::size_t>(std::ranges::count_if(Cards, [](const thread_card& aCard) {
				   return !aCard.Draft && !aCard.Resolved && aCard.Kind == QStringLiteral("Inline thread");
			   }));
	}

	auto conversation_cards_view::unread_thread_count() const noexcept -> std::size_t
	{
		return static_cast<std::size_t>(std::ranges::count_if(Cards, [](const thread_card& aCard) { return aCard.UnreadCount > 0U; }));
	}

	auto conversation_cards_view::unread_thread_count(const core::file_identity aFile) const -> std::size_t
	{
		static_cast<void>(unread_threads_in_file_order());
		const auto found = UnreadThreadsByFile.find(aFile);
		return found != UnreadThreadsByFile.end() ? found->second : 0U;
	}

	void conversation_cards_view::set_code_font(const QFont& aFont)
	{
		if (CodeFont == aFont) {
			return;
		}
		CodeFont = aFont;
		clear_measurements();
		invalidate_cards();
		relayout();
	}

	auto conversation_cards_view::code_font() const -> const QFont&
	{
		return CodeFont;
	}

	void conversation_cards_view::set_code_colours(const QColor& aBackground, const QColor& aInk)
	{
		CodeBackground = aBackground;
		CodeInk        = aInk;
		viewport()->update();
	}

	void conversation_cards_view::set_read_state(std::vector<thread_read_state> aState)
	{
		if (ReadStateKnown && ReadState == aState) {
			return;
		}
		ReadState      = std::move(aState);
		ReadStateKnown = true;
		ReadStateByThread.clear();
		ReadStateByThread.reserve(ReadState.size());
		for (std::size_t index = 0U; index < ReadState.size(); ++index) {
			// The first state recorded for a thread answers for it.
			ReadStateByThread.emplace(ReadState[index].Thread, index);
		}
		UnreadThreads.reset();
		UnreadConversations.reset();
		RepliesIndex.reset();
		PullRequestCounts.reset();
		relayout_preserving_reader();
	}

	auto conversation_cards_view::set_thread_read_state(const std::string& aThread, std::vector<std::string> aUnreadPosts)
		-> std::vector<std::string>
	{
		auto previous = std::vector<std::string>{ };
		if (const auto found = ReadStateByThread.find(aThread); found != ReadStateByThread.end()) {
			previous = ReadState[found->second].UnreadPosts;
			if (ReadStateKnown && previous == aUnreadPosts) {
				return previous;
			}
			ReadState[found->second].UnreadPosts = std::move(aUnreadPosts);
		} else {
			if (ReadStateKnown && aUnreadPosts.empty()) {
				return previous;
			}
			ReadState.push_back(thread_read_state{ .Thread = aThread, .UnreadPosts = std::move(aUnreadPosts) });
			ReadStateByThread.emplace(aThread, ReadState.size() - 1U);
		}
		ReadStateKnown = true;
		// Which replies wait follows every post read, not only a thread's last.
		RepliesIndex.reset();
		const auto& now    = ReadState[ReadStateByThread.at(aThread)].UnreadPosts;
		const auto  wasNew = !previous.empty();
		if (UnreadConversations.has_value() && wasNew && now.empty()) {
			std::erase(*UnreadConversations, aThread);
		}
		if (UnreadThreads.has_value() && wasNew && now.empty()) {
			if (const auto removed = std::erase(*UnreadThreads, aThread); removed > 0U) {
				const auto index = RetainedById.at(aThread);
				UnreadThreadsByFile.at(RetainedFiles[index]) -= removed;
			}
		} else if (wasNew != !now.empty()) {
			// A thread becoming unread takes its place in file order when the
			// list is next asked for.
			UnreadThreads.reset();
			UnreadConversations.reset();
			PullRequestCounts.reset();
		}
		if (std::ranges::any_of(Cards, [&aThread](const thread_card& aCard) { return aCard.Id == aThread; })) {
			relayout_preserving_reader();
		}
		return previous;
	}

	void conversation_cards_view::relayout_preserving_reader()
	{
		auto anchor = QPointer<QWidget>{ };
		auto before = 0;
		if (OpenCard != nullptr) {
			for (auto* const post : OpenCard->posts()) {
				const auto box = QRect{ post->mapTo(viewport(), QPoint{ }), post->size() };
				if (post->isVisible() && box.intersects(viewport()->rect())) {
					anchor = post;
					before = box.top();
					break;
				}
			}
		}
		relayout();
		if (anchor && OpenCard != nullptr && OpenCard->isAncestorOf(anchor) && anchor->isVisible()) {
			OpenCard->layout()->activate();
			const auto shift = anchor->mapTo(viewport(), QPoint{ }).y() - before;
			verticalScrollBar()->setValue(verticalScrollBar()->value() + shift);
		}
	}

	auto conversation_cards_view::unread_threads_in_file_order() const -> const std::vector<std::string>&
	{
		if (UnreadThreads.has_value()) {
			return *UnreadThreads;
		}
		// Every thread of the pull request, whatever the scope shows, so the
		// strip's next new comment walks the whole review in file order.
		auto threads = std::vector<const application::github_conversation_projection*>{ };
		UnreadThreadsByFile.clear();
		for (std::size_t index = 0U; index < Retained.size(); ++index) {
			const auto& node = Retained[index];
			if (node.Kind != application::github_conversation_kind::review_thread
				|| node.ParentId.has_value()) {
				continue;
			}
			const auto state = ReadStateByThread.find(node.Id);
			if (state != ReadStateByThread.end() && !ReadState[state->second].UnreadPosts.empty()) {
				threads.push_back(&node);
				++UnreadThreadsByFile[RetainedFiles[index]];
			}
		}
		std::ranges::stable_sort(threads, [](const auto* aLeft, const auto* aRight) {
			return std::pair{ aLeft->Path, aLeft->Line.value_or(0U) }
			< std::pair{ aRight->Path, aRight->Line.value_or(0U) };
		});
		auto ids = std::vector<std::string>{ };
		ids.reserve(threads.size());
		for (const auto* thread : threads) {
			ids.push_back(thread->Id);
		}
		UnreadThreads = std::move(ids);
		return *UnreadThreads;
	}

	auto conversation_cards_view::unread_conversations_in_navigation_order() const -> const std::vector<std::string>&
	{
		if (UnreadConversations.has_value()) {
			return *UnreadConversations;
		}
		auto ids = unread_threads_in_file_order();
		// Pathless roots retain projection order in Discuss. Reading this
		// retained forest also works while the cards are scoped to one file.
		for (const auto& node : Retained) {
			if (node.ParentId.has_value() || node.Deleted
				|| (node.Kind != application::github_conversation_kind::review
					&& node.Kind != application::github_conversation_kind::issue_comment)) {
				continue;
			}
			// [[BPR-1779]]. A review with no body is no comment: its comments
			// are the threads, walked above.
			if (node.Kind == application::github_conversation_kind::review && !core::review_body_is_comment(node.ReviewerProse.value_or(node.Body))) {
				continue;
			}
			const auto state = ReadStateByThread.find(node.Id);
			if (state != ReadStateByThread.end() && !ReadState[state->second].UnreadPosts.empty()) {
				ids.push_back(node.Id);
			}
		}
		UnreadConversations = std::move(ids);
		return *UnreadConversations;
	}

	auto conversation_cards_view::replies_index() const -> const replies_to_me_index&
	{
		if (RepliesIndex.has_value()) {
			return *RepliesIndex;
		}
		auto       index  = replies_to_me_index{ };
		const auto viewer = Viewer.toStdString();
		// Only a conversation with a post I have not read can hold a reply
		// that waits, so only those are read: the roots Discuss lists, in the
		// forest's order, each with its posts oldest first.
		auto roots = std::vector<std::size_t>{ };
		auto posts = std::unordered_map<std::size_t, std::vector<std::size_t>>{ };
		for (std::size_t at = 0U; at < Retained.size() && !viewer.empty(); ++at) {
			const auto& node  = Retained[at];
			const auto  state = node.ParentId.has_value() ? ReadStateByThread.end() : ReadStateByThread.find(node.Id);
			if (state == ReadStateByThread.end() || ReadState[state->second].UnreadPosts.empty()) {
				continue;
			}
			// [[BPR-1779]]. A review with no body is no comment.
			if (node.Kind == application::github_conversation_kind::review && !core::review_body_is_comment(node.ReviewerProse.value_or(node.Body))) {
				continue;
			}
			roots.push_back(at);
			posts.try_emplace(at);
		}
		for (std::size_t at = 0U; at < Retained.size() && !roots.empty(); ++at) {
			const auto& node = Retained[at];
			// A thread's root is the thread, not a post; any other root is
			// its conversation's first post.
			if (node.Deleted || node.Kind == application::github_conversation_kind::review_thread) {
				continue;
			}
			if (const auto found = posts.find(RetainedRoot[at]); found != posts.end()) {
				found->second.push_back(at);
			}
		}
		auto threads  = std::vector<std::size_t>{ };
		auto pathless = std::vector<std::size_t>{ };
		for (const auto root : roots) {
			const auto& node     = Retained[root];
			const auto& unread   = ReadState[ReadStateByThread.at(node.Id)].UnreadPosts;
			const auto  shown    = ResolutionsByThread.find(node.Id);
			const auto  isThread = node.Kind == application::github_conversation_kind::review_thread;
			const auto  resolved = isThread && shown != ResolutionsByThread.end() ? shown->second.Resolved : node.Resolved;
			auto        said     = std::vector<core::reply_post>{ };
			said.reserve(posts.at(root).size());
			for (const auto at : posts.at(root)) {
				const auto& post = Retained[at];
				said.push_back({ .Author = post.AuthorLogin,
								 .Body   = post.ReviewerProse.has_value() ? std::string_view{ *post.ReviewerProse } : std::string_view{ post.Body },
								 .Unread = std::ranges::find(unread, post.Id) != unread.end() });
			}
			const auto waiting = core::decide_replies_to_me(viewer, resolved, said);
			if (waiting.empty()) {
				continue;
			}
			core::tally_replies_to_me(index.Tally, said, waiting);
			index.ByConversation.emplace(node.Id, waiting.size());
			(isThread ? threads : pathless).push_back(root);
		}
		// As next new comment walks: threads in file order, then what is not
		// on a file in the forest's order.
		std::ranges::stable_sort(threads, [this](const std::size_t aLeft, const std::size_t aRight) {
			return std::pair{ std::string_view{ Retained[aLeft].Path }, Retained[aLeft].Line.value_or(0U) }
			< std::pair{ std::string_view{ Retained[aRight].Path }, Retained[aRight].Line.value_or(0U) };
		});
		for (const auto* const group : { &threads, &pathless }) {
			for (const auto root : *group) {
				index.Order.push_back(Retained[root].Id);
			}
		}
		RepliesIndex = std::move(index);
		return *RepliesIndex;
	}

	auto conversation_cards_view::posted_in_index() const -> const std::unordered_set<std::string>&
	{
		if (PostedIn.has_value()) {
			return *PostedIn;
		}
		auto       mine   = std::unordered_set<std::string>{ };
		const auto viewer = Viewer.toStdString();
		// [[BPR-2471]]. Each conversation's posts, by its root: a thread's
		// comments, or the one post of a pull request comment or a review's
		// summary. A deleted post is left out, and a review with no body is no
		// comment ([[BPR-1779]]). A post of a review still pending on GitHub
		// is not yet said; my drafts are not in the forest at all.
		auto pending = std::unordered_set<std::string_view>{ };
		for (const auto& node : Retained) {
			if (node.Kind == application::github_conversation_kind::review && node.ReviewState == application::github_review_state_projection::pending) {
				pending.insert(node.Id);
			}
		}
		auto posts = std::unordered_map<std::size_t, std::vector<core::reply_post>>{ };
		for (std::size_t at = 0U; at < Retained.size() && !viewer.empty(); ++at) {
			const auto& node = Retained[at];
			if (node.Deleted || node.Kind == application::github_conversation_kind::review_thread || at >= RetainedRoot.size()) {
				continue;
			}
			const auto& root = Retained[RetainedRoot[at]];
			if (root.Kind == application::github_conversation_kind::review && !core::review_body_is_comment(root.ReviewerProse.value_or(root.Body))) {
				continue;
			}
			const auto ownReview = node.Kind == application::github_conversation_kind::review ? node.Id : node.ReviewId;
			posts[RetainedRoot[at]].push_back({ .Author = node.AuthorLogin, .Body = node.Body, .Pending = !ownReview.empty() && pending.contains(ownReview) });
		}
		for (const auto& [root, said] : posts) {
			if (core::decide_posted_in(viewer, said)) {
				mine.insert(Retained[root].Id);
			}
		}
		PostedIn = std::move(mine);
		return *PostedIn;
	}

	auto conversation_cards_view::posted_in(const std::string& aConversation) const -> bool
	{
		return posted_in_index().contains(aConversation);
	}

	auto conversation_cards_view::posted_in_count() const -> std::size_t
	{
		return posted_in_index().size();
	}

	auto conversation_cards_view::posted_in_unresolved_count() const -> std::size_t
	{
		// The resolution shown, my own unanswered resolve included.
		return static_cast<std::size_t>(std::ranges::count_if(posted_in_index(), [this](const std::string& aConversation) {
			const auto found = RetainedById.find(aConversation);
			if (found == RetainedById.end()) {
				return false;
			}
			const auto& node     = Retained[found->second];
			const auto  shown    = ResolutionsByThread.find(node.Id);
			const auto  isThread = node.Kind == application::github_conversation_kind::review_thread;
			return !(isThread && shown != ResolutionsByThread.end() ? shown->second.Resolved : node.Resolved);
		}));
	}

	auto conversation_cards_view::replies_to_me() const -> const core::replies_to_me_tally&
	{
		return replies_index().Tally;
	}

	auto conversation_cards_view::replies_to_me_in(const std::string& aConversation) const -> std::size_t
	{
		const auto& waiting = replies_index().ByConversation;
		const auto  found   = waiting.find(aConversation);
		return found != waiting.end() ? found->second : 0U;
	}

	auto conversation_cards_view::replies_to_me_in_navigation_order() const -> const std::vector<std::string>&
	{
		return replies_index().Order;
	}

	auto conversation_cards_view::unread_marked_lines(const core::diff_side aSide) const
		-> std::vector<std::uint32_t>
	{
		auto lines = std::vector<std::uint32_t>{ };
		for (const auto& card : Cards) {
			if (!card.Draft && card.RootUnread && card.Side == aSide && card.Line.has_value()
				&& *card.Line > 0U) {
				lines.push_back(*card.Line - 1U);
			}
		}
		std::ranges::sort(lines);
		lines.erase(std::ranges::unique(lines).begin(), lines.end());
		return lines;
	}

	auto conversation_cards_view::unread_post_count() const noexcept -> std::size_t
	{
		auto count = std::size_t{ 0U };
		for (const auto& card : Cards) {
			count += card.UnreadCount;
		}
		return count;
	}

	auto conversation_cards_view::unread_post_count_from(const QString& aLogin) const -> std::size_t
	{
		auto count = std::size_t{ 0U };
		for (const auto& card : Cards) {
			if (card.Draft) {
				continue;
			}
			count += static_cast<std::size_t>(std::ranges::count_if(card.Posts, [&aLogin](const card_post& aPost) {
				return aPost.Unread && !aPost.Mine && aPost.Author.compare(aLogin, Qt::CaseInsensitive) == 0;
			}));
		}
		return count;
	}

	void conversation_cards_view::set_author_read_dispatch(std::function<void(const std::string&)> aDispatch)
	{
		AuthorReadDispatch = std::move(aDispatch);
	}

	auto conversation_cards_view::line_marks(const core::diff_side aSide) const -> std::vector<thread_line_mark>
	{
		auto marks = std::map<std::uint32_t, thread_line_mark>{ };
		// RFC-BPR-0127 ([[BPR-2158]]). One mark a line: what is on it, by kind.
		struct on_line
		{
			std::size_t Threads = 0U, Drafts = 0U, DraftReplies = 0U, Locals = 0U;
			QString     Lines;
		};
		auto counted = std::map<std::uint32_t, on_line>{ };
		for (const auto& card : Cards) {
			if (card.Side != aSide || !card.Line.has_value() || *card.Line == 0U || card.Outdated || card.AnchorUnavailable) {
				continue;
			}
			const auto line  = *card.Line - 1U;
			auto&      count = counted[line];
			if (card.Local) {
				++count.Locals;
			} else if (card.Draft && card.UnsentReply.has_value()) {
				++count.DraftReplies;
			} else if (card.Draft) {
				++count.Drafts;
			} else {
				++count.Threads;
				count.Locals += card.LocalReplies;
				count.DraftReplies += card.UnsentReply.has_value() ? 1U : 0U;
			}
			const auto [found, fresh] = marks.try_emplace(line);
			auto& mark                = found->second;
			if (fresh) {
				mark.Line     = line;
				mark.Resolved = card.Resolved;
				mark.Draft    = card.Draft;
				if (!card.Posts.empty()) {
					mark.Label    = card.Posts.front().Label;
					mark.Emphasis = card.Posts.front().Emphasis;
				}
				const auto posts = card.Posts.size();
				// [[BPR-1212]] slice 1. A draft on several lines names them.
				// [[BPR-1721]]. So does a published thread on several,
				// from GitHub's `start_line`: it read as one line before.
				const auto first = thread_first_line(card);
				const auto lines = first.has_value() ? QStringLiteral("Lines %1–%2").arg(*first).arg(*card.Line)
													 : QStringLiteral("Line %1").arg(*card.Line);
				if (first.has_value() && *first > 0U) {
					mark.FirstLine = *first - 1U;
				}
				count.Lines      = lines;
				mark.Description = card.Local                    ? QStringLiteral("%1: your local comment, only on this computer").arg(lines)
					: card.Writing                               ? QStringLiteral("%1: your draft, being written").arg(lines)
					: card.Draft && card.UnsentReply.has_value() ? QStringLiteral("%1: your reply, not sent").arg(lines)
					: card.Draft && card.MovedSuggestion         ? QStringLiteral("%1: your suggestion from an earlier head").arg(lines)
					: card.Draft                                 ? QStringLiteral("%1: your draft").arg(lines)
																 : QStringLiteral("%1: %2 %3").arg(lines).arg(posts).arg(posts == 1U ? QStringLiteral("post") : QStringLiteral("posts"));
				if (card.UnreadCount > 0U) {
					mark.Description += QStringLiteral(", %1 new").arg(card.UnreadCount);
				}
				if (card.Resolved) {
					mark.Description += QStringLiteral(", resolved");
				}
			} else {
				mark.Resolved = mark.Resolved && card.Resolved;
				mark.Draft    = mark.Draft && card.Draft;
			}
			mark.Unread  = mark.Unread || card.UnreadCount > 0U;
			mark.Open    = mark.Open || (!Open.empty() && card.Id == Open);
			mark.Writing = mark.Writing || card.Writing;
			mark.Hovered = mark.Hovered || (!Hovered.empty() && card.Id == Hovered);
		}
		auto result = std::vector<thread_line_mark>{ };
		result.reserve(marks.size());
		for (auto& [line, mark] : marks) {
			// Several kinds on one line: "Line 22: 1 thread, 1 local comment,
			// 1 draft reply", so the one mark names everything on it.
			const auto& count = counted[line];
			if (count.Threads + count.Drafts + count.DraftReplies + count.Locals > 1U) {
				auto       parts = QStringList{ };
				const auto part  = [&parts](const std::size_t aCount, const QString& aOne, const QString& aMany) {
					if (aCount > 0U) {
						parts << QStringLiteral("%1 %2").arg(aCount).arg(aCount == 1U ? aOne : aMany);
					}
				};
				part(count.Threads, QStringLiteral("thread"), QStringLiteral("threads"));
				part(count.Locals, QStringLiteral("local comment"), QStringLiteral("local comments"));
				part(count.Drafts, QStringLiteral("draft"), QStringLiteral("drafts"));
				part(count.DraftReplies, QStringLiteral("draft reply"), QStringLiteral("draft replies"));
				mark.Description = QStringLiteral("%1: %2").arg(count.Lines, parts.join(QStringLiteral(", ")));
			}
			result.push_back(std::move(mark));
		}
		return result;
	}

	void conversation_cards_view::set_current_thread(const std::string& aId)
	{
		unfold_for(aId);
		// A reply's identity names its thread: the selection may be on a reply.
		auto current = aId;
		for (const auto& card : Cards) {
			if (card.Draft) {
				continue;
			}
			if (card.Id == aId) {
				break;
			}
			if (std::ranges::any_of(card.Posts, [&aId](const card_post& aPost) { return aPost.Id == aId; })) {
				current = card.Id;
				break;
			}
		}
		if (Current == current) {
			return;
		}
		Current = std::move(current);
		viewport()->update();
	}

	void conversation_cards_view::set_colours(const QColor& aAccent, const QColor& aMarker)
	{
		if (Accent == aAccent && Marker == aMarker) {
			return;
		}
		Accent = aAccent;
		Marker = aMarker;
		invalidate_cards();
		relayout();
	}

	auto conversation_cards_view::accent() const noexcept -> const QColor&
	{
		return Accent;
	}

	auto conversation_cards_view::marker() const noexcept -> const QColor&
	{
		return Marker;
	}

	auto conversation_cards_view::cards() const noexcept -> const std::vector<thread_card>&
	{
		return Cards;
	}

	auto conversation_cards_view::current_thread() const noexcept -> const std::string&
	{
		return Current;
	}

	auto conversation_cards_view::open_thread_id() const noexcept -> const std::string&
	{
		return Open;
	}

	auto conversation_cards_view::hovered_thread() const noexcept -> const std::string&
	{
		return Hovered;
	}

	auto conversation_cards_view::layout_nodes_visited() const noexcept -> std::uint64_t
	{
		return LayoutNodesVisited;
	}

	auto conversation_cards_view::layouts() const noexcept -> std::uint64_t
	{
		return Layouts;
	}

	auto conversation_cards_view::body_annotations() const noexcept -> std::uint64_t
	{
		return BodyAnnotations;
	}

	auto conversation_cards_view::measurements() const noexcept -> std::uint64_t
	{
		return MeasurementCount;
	}

	auto conversation_cards_view::post_count() const noexcept -> std::size_t
	{
		auto count = std::size_t{ 0U };
		for (const auto& card : Cards) {
			count += card.Draft ? 0U : card.Posts.size();
		}
		return count;
	}

	auto conversation_cards_view::marked_lines(const core::diff_side aSide) const
		-> std::vector<std::uint32_t>
	{
		auto lines = std::vector<std::uint32_t>{ };
		for (const auto& card : Cards) {
			if (!card.Draft && card.Side == aSide && card.Line.has_value() && *card.Line > 0U) {
				lines.push_back(*card.Line - 1U);
			}
		}
		std::ranges::sort(lines);
		lines.erase(std::ranges::unique(lines).begin(), lines.end());
		return lines;
	}

	auto conversation_cards_view::reply_editor() const -> QPlainTextEdit*
	{
		return OpenCard != nullptr ? OpenCard->reply_editor() : nullptr;
	}

	auto conversation_cards_view::reply_label_controls() const -> feedback_label_controls*
	{
		return OpenCard != nullptr && OpenCard->reply_editor() != nullptr ? OpenCard->label_controls() : nullptr;
	}

	auto conversation_cards_view::open_card() const -> QWidget*
	{
		return OpenCard;
	}

	auto conversation_cards_view::edge_chips() const -> std::vector<QAbstractButton*>
	{
		return { Chips.begin(), Chips.begin() + static_cast<std::ptrdiff_t>(std::min(ChipsShown, Chips.size())) };
	}

	auto conversation_cards_view::overflow() const -> int
	{
		return verticalScrollBar()->value();
	}

	auto conversation_cards_view::note_rect(const std::string& aId) const -> QRect
	{
		const auto index = card_index(aId);
		return index.has_value() ? to_viewport(Cards[*index].Rect) : QRect{ };
	}

	auto conversation_cards_view::closed_preview(const std::string& aId) const -> QString
	{
		const auto index = card_index(aId);
		if (!index.has_value() || Cards[*index].Posts.empty()) {
			return { };
		}
		const auto& card    = Cards[*index];
		const auto* measure = closed_measure_of(card);
		if (measure == nullptr || measure->Lines <= 0) {
			return { };
		}
		// As `paint_closed` lays the note's words out.
		const auto  colours = note_colours_of(palette(), Accent, Marker, CodeTheme ? CodeTheme->Variant : core::appearance_variant::light);
		const auto& preview = preview_for(card);
		const auto  wide    = std::max(40, card.Rect.width() - text_left - note_right);
		return clamp_lines(display_of(card.Posts.front(), preview, font(), CodeFont, colours.Hover), preview.Omitted, font(), wide, measure->Lines, tokens_width(preview.Tokens, font())).Text;
	}

	auto conversation_cards_view::card_index(const std::string& aId) const -> std::optional<std::size_t>
	{
		if (aId.empty()) {
			return std::nullopt;
		}
		const auto at = std::ranges::find(Cards, aId, &thread_card::Id);
		return at == Cards.end() ? std::nullopt : std::optional{ static_cast<std::size_t>(std::distance(Cards.begin(), at)) };
	}

	auto conversation_cards_view::to_content(const QPoint aViewportPoint) const -> QPoint
	{
		return { aViewportPoint.x(), aViewportPoint.y() + verticalScrollBar()->value() };
	}

	auto conversation_cards_view::listed_files() const -> std::vector<QString>
	{
		auto files = std::vector<QString>{ };
		for (const auto& line : TimelineLines) {
			if (line.Kind == timeline_line::kind::path) {
				files.push_back(line.Path);
			}
		}
		return files;
	}

	auto conversation_cards_view::current_file() const -> std::optional<QString>
	{
		// The last heading at or above the top of the view; before the first,
		// the first.
		auto found = std::optional<QString>{ };
		for (const auto& line : TimelineLines) {
			if (line.Kind != timeline_line::kind::path) {
				continue;
			}
			if (!found.has_value() || line.Rect.top() <= verticalScrollBar()->value() + 1) {
				found = line.Path;
			}
		}
		return found;
	}

	auto conversation_cards_view::show_file(const QString& aPath) -> bool
	{
		const auto found = std::ranges::find_if(TimelineLines, [&aPath](const timeline_line& aLine) { return aLine.Kind == timeline_line::kind::path && aLine.Path == aPath; });
		if (found == TimelineLines.end()) {
			return false;
		}
		verticalScrollBar()->setValue(std::max(0, found->Rect.top() - 4));
		viewport()->update();
		return true;
	}

	auto conversation_cards_view::to_viewport(const QRect aContentRect) const -> QRect
	{
		return aContentRect.translated(0, -verticalScrollBar()->value());
	}

	auto conversation_cards_view::hit_test(const QPoint aViewportPoint) const -> std::optional<std::size_t>
	{
		const auto point = to_content(aViewportPoint);
		for (std::size_t index = 0U; index < Cards.size(); ++index) {
			if (Cards[index].Rect.contains(point)) {
				return index;
			}
		}
		return std::nullopt;
	}

	void conversation_cards_view::show_pull_request_comments(const bool aShown)
	{
		if (Feed || PullRequestComments == aShown) {
			return;
		}
		// [[BPR-1781]]. The pull request's conversation is Overview's and the
		// threads at their lines are Review's; the window moves this one view
		// between them, so each keeps its own place: the current and open
		// card and how far it was scrolled.
		auto& leaving       = PullRequestComments ? ConversationPlace : LinesPlace;
		leaving             = { .Open = Open, .Current = Current, .Scroll = verticalScrollBar()->value() };
		PullRequestComments = aShown;
		setVerticalScrollBarPolicy(aShown ? Qt::ScrollBarAsNeeded : Qt::ScrollBarAlwaysOff);
		const auto& entering = aShown ? ConversationPlace : LinesPlace;
		set_open({ });
		Current.clear();
		Picked.clear();
		NewConversationBoundary.clear();
		verticalScrollBar()->setValue(0);
		relayout();
		const auto present = [this](const std::string& aId) { return !aId.empty() && std::ranges::any_of(Cards, [&aId](const thread_card& aCard) { return aCard.Id == aId; }); };
		if (present(entering.Current)) {
			Current = entering.Current;
		}
		// My draft is written only once the window begins it again: it
		// comes back as its note, not as an open card with no composer.
		if (present(entering.Open) && entering.Open != draft_card_id) {
			set_open(entering.Open);
			relayout();
		}
		// [[BPR-1779]]. The New rule stands over the first comment, in time
		// order, with a post not yet read; reading does not move it.
		if (aShown) {
			if (const auto fresh = std::ranges::find_if(Cards, [](const thread_card& aCard) { return aCard.UnreadCount > 0U; }); fresh != Cards.end()) {
				NewConversationBoundary = fresh->Id;
				place_cards(true);
			}
		}
		verticalScrollBar()->setValue(std::min(entering.Scroll, verticalScrollBar()->maximum()));
		viewport()->update();
	}

	void conversation_cards_view::set_pull_request_link_dispatch(std::function<void(const std::string&)> aDispatch)
	{
		PullRequestLinkDispatch = std::move(aDispatch);
		sync_pull_request_edge();
	}

	auto conversation_cards_view::pull_request_comments_shown() const noexcept -> bool { return PullRequestComments; }
	auto conversation_cards_view::timeline_summary() const noexcept -> const core::timeline_filter_summary& { return TimelineSummary; }
	auto conversation_cards_view::pull_request_comments_chip() const noexcept -> QAbstractButton* { return PullRequestChip; }
	auto conversation_cards_view::edge_chips_saving() const -> int
	{
		auto saving = 0;
		for (auto* const button : { PullRequestChip, LocalFileChip, LocalElsewhereChip }) {
			if (const auto* const chip = static_cast<const pull_request_chip*>(button); chip != nullptr && !chip->isHidden()) {
				saving += chip->full_width() - chip->sizeHint().width();
			}
		}
		return saving;
	}

	auto conversation_cards_view::set_edge_chips_compact(const bool aCompact) -> bool
	{
		auto changed = false;
		for (auto* const button : { PullRequestChip, LocalFileChip, LocalElsewhereChip }) {
			if (auto* const chip = static_cast<pull_request_chip*>(button); chip != nullptr && chip->Compact != aCompact) {
				chip->Compact = aCompact;
				chip->updateGeometry();
				chip->update();
				changed = true;
			}
		}
		return changed;
	}

	auto conversation_cards_view::local_file_chip() const noexcept -> QAbstractButton* { return LocalFileChip; }
	auto conversation_cards_view::local_elsewhere_chip() const noexcept -> QAbstractButton* { return LocalElsewhereChip; }
	auto conversation_cards_view::local_elsewhere_menu() const noexcept -> QMenu* { return LocalElsewhereMenu.data(); }

	void conversation_cards_view::set_local_edit_dispatch(std::function<void(std::uint64_t, std::uint64_t, const std::string&)> aDispatch)
	{
		LocalEditDispatch = std::move(aDispatch);
	}

	void conversation_cards_view::sync_local_chips()
	{
		if (LocalFileChip == nullptr || LocalElsewhereChip == nullptr) {
			return;
		}
		const auto colours = note_colours_of(palette(), Accent, Marker, CodeTheme ? CodeTheme->Variant : core::appearance_variant::light);
		const auto count   = [this](const local_comment_place aPlace) {
			return static_cast<std::size_t>(std::ranges::count(LocalComments, aPlace, &local_comment_card::Place));
		};
		const auto plural = [](const std::size_t aCount) { return aCount == 1U ? tr("1 local comment") : tr("%1 local comments").arg(aCount); };
		const auto shown  = isVisible() && !Feed && !PullRequestComments && Scope == cards_scope::this_file;
		const auto sync   = [&](QAbstractButton* const aButton, const std::size_t aCount, const QString& aName, const QString& aTip) {
			auto* const chip   = static_cast<pull_request_chip*>(aButton);
			chip->Colours      = colours;
			const auto changed = chip->Locals != aCount;
			chip->Locals       = aCount;
			const auto name    = QStringLiteral("%1: %2, only on this computer").arg(aName, plural(aCount));
			if (chip->accessibleName() != name) {
				chip->setAccessibleName(name);
			}
			chip->setToolTip(aTip);
			chip->setAccessibleDescription(aTip);
			if (changed) {
				chip->updateGeometry();
			}
			if (chip->parentWidget() == viewport()) {
				chip->setGeometry(note_margin, 5, std::min(viewport()->width() - 2 * note_margin, chip->sizeHint().width()), chip_height);
			}
			chip->setVisible(shown && aCount > 0U);
			chip->update();
		};
		sync(LocalFileChip, count(local_comment_place::whole_file), tr("This file"), tr("Your local comments on this whole file, not on a line"));
		sync(LocalElsewhereChip, count(local_comment_place::other_file), tr("Other files"), tr("Your local comments on other files. Choose one to go to its file and line"));
	}

	void conversation_cards_view::open_local_elsewhere_menu()
	{
		if (LocalElsewhereChip == nullptr) {
			return;
		}
		if (LocalElsewhereMenu != nullptr) {
			LocalElsewhereMenu->close();
		}
		auto* const menu = new QMenu{ this };
		menu->setObjectName(QStringLiteral("localElsewhereMenu"));
		menu->setAttribute(Qt::WA_DeleteOnClose);
		menu->setAccessibleName(tr("Your local comments on other files"));
		for (const auto& comment : LocalComments) {
			if (comment.Place != local_comment_place::other_file) {
				continue;
			}
			auto words = comment.Body.simplified();
			words.replace(QLatin1Char{ '`' }, QString{ });
			const auto  where = comment.PathLine ? QStringLiteral("%1:%2").arg(comment.Path).arg(*comment.PathLine) : comment.Path;
			auto* const entry = menu->addAction(QStringLiteral("%1  %2").arg(where, words.size() > 48 ? words.left(48) + QChar{ 0x2026 } : words));
			entry->setIcon(conversation_icon(conversation_glyph::computer, palette()));
			entry->setToolTip(tr("Go to %1").arg(where));
			connect(entry, &QAction::triggered, this, [this, id = comment.Id] {
				if (ActionDispatch) {
					ActionDispatch(card_action::open_local_elsewhere, local_comment_identity(id));
				}
			});
		}
		LocalElsewhereMenu = menu;
		menu->popup(LocalElsewhereChip->mapToGlobal(QPoint{ 0, LocalElsewhereChip->height() }));
	}

	void conversation_cards_view::sync_pull_request_edge()
	{
		sync_local_chips();
		// [[BPR-1779]]. The chip counts the conversation's comments, as the
		// Pull request view lists them: every comment, review body and thread
		// a review carried, and no review.
		if (!PullRequestCounts.has_value()) {
			auto items = std::vector<core::timeline_item>{ };
			for (std::size_t index = 0U; index < Retained.size(); ++index) {
				const auto& node = Retained[index];
				if (!node.ParentId && !node.Deleted
					&& (node.Kind == application::github_conversation_kind::review_thread || node.Kind == application::github_conversation_kind::review
						|| node.Kind == application::github_conversation_kind::issue_comment || node.Kind == application::github_conversation_kind::review_comment)) {
					items.push_back(timeline_item_of(index));
				}
			}
			const auto arranged = core::arrange_conversation_timeline(items);
			PullRequestCounts   = std::pair{ arranged.Comments, arranged.Unread };
		}
		const auto [count, unread] = *PullRequestCounts;
		auto* const chip           = static_cast<pull_request_chip*>(PullRequestChip);
		chip->Colours              = note_colours_of(palette(), Accent, Marker, CodeTheme ? CodeTheme->Variant : core::appearance_variant::light);
		const auto badgeChanged    = (chip->New > 0U) != (unread > 0U);
		chip->New                  = unread;
		if (badgeChanged) {
			chip->updateGeometry();
		}
		// [[BPR-1781]]. One quiet link to Overview's Comments tab, offered
		// whether or not the conversation has comments yet (a new one is
		// written there); its new comments are counted on it.
		// RFC-BPR-0127. My Local comments on the pull request are counted
		// beside the computer; they are on Overview's Comments tab.
		const auto locals = static_cast<std::size_t>(std::ranges::count(LocalComments, local_comment_place::pull_request, &local_comment_card::Place));
		if (chip->Locals != locals) {
			chip->Locals = locals;
			chip->updateGeometry();
		}
		const auto localWords = locals == 0U ? QString{ } : locals == 1U ? tr(", 1 local comment")
																		 : tr(", %1 local comments").arg(locals);
		chip->setText(tr("Pull request conversation"));
		chip->setAccessibleName((unread > 0U ? tr("Pull request conversation: %1 comments, %2 new").arg(count).arg(unread) : tr("Pull request conversation: %1 comments").arg(count)) + localWords);
		chip->setAccessibleDescription(tr("Opens the pull request's comments and reviews on Overview's Comments tab"));
		chip->setToolTip(tr("The pull request's comments and reviews, on Overview"));
		// [[BPR-1887]]. The composed window places this link in its toolbar.
		// Only a standalone view positions it within its own viewport.
		if (chip->parentWidget() == viewport()) {
			chip->setGeometry(note_margin, 5, std::min(viewport()->width() - 2 * note_margin, chip->sizeHint().width()), chip_height);
		}
		chip->setVisible(isVisible() && !Feed && !PullRequestComments && PullRequestLinkDispatch);
		chip->raise();
		chip->update();
	}

	auto conversation_cards_view::timeline() const noexcept -> bool
	{
		return PullRequestComments || (Feed && Scope == cards_scope::whole_pull_request);
	}

	auto conversation_cards_view::timeline_lines() const noexcept -> const std::vector<timeline_line>& { return TimelineLines; }

	auto conversation_cards_view::timeline_item_of(const std::size_t aIndex) const -> core::timeline_item
	{
		using kind       = application::github_conversation_kind;
		using state      = application::github_review_state_projection;
		const auto& node = Retained[aIndex];
		auto        item = core::timeline_item{ .Id = node.Id, .Author = node.AuthorLogin, .CreatedAt = node.CreatedAt, .Path = node.Path, .Line = node.Line, .Resolved = node.Resolved };
		// [[BPR-2171]]. GitHub's App accounts, and this repository's marks.
		item.Bot = core::author_is_bot(node.AuthorLogin, BotMarks);
		if (const auto found = ReadStateByThread.find(node.Id); found != ReadStateByThread.end()) {
			item.Unread = !ReadState[found->second].UnreadPosts.empty();
		}
		if (const auto presented = ResolutionsByThread.find(node.Id); presented != ResolutionsByThread.end()) {
			item.Resolved = presented->second.Resolved;
		}
		switch (node.Kind) {
		case kind::review: {
			item.Kind        = core::timeline_item_kind::review;
			item.Review      = node.Id;
			item.Verdict     = node.ReviewState == state::approved ? core::timeline_verdict::approved
				: node.ReviewState == state::changes_requested     ? core::timeline_verdict::changes_requested
				: node.ReviewState == state::dismissed             ? core::timeline_verdict::dismissed
																   : core::timeline_verdict::commented;
			const auto& body = node.ReviewerProse.value_or(node.Body);
			item.HasBody     = body.find_first_not_of(" \t\r\n") != std::string::npos;
			break;
		}
		case kind::review_thread:
			item.Kind = core::timeline_item_kind::thread;
			if (const auto origin = ThreadOrigins.find(aIndex); origin != ThreadOrigins.end()) {
				item.Review    = origin->second.first;
				item.CreatedAt = origin->second.second;
			}
			break;
		case kind::review_comment:
			item.Kind   = core::timeline_item_kind::thread;
			item.Review = node.ReviewId;
			break;
		default: item.Kind = core::timeline_item_kind::pull_request_comment; break;
		}
		return item;
	}

	void conversation_cards_view::arrange_timeline()
	{
		auto items = std::vector<core::timeline_item>{ };
		items.reserve(Cards.size());
		for (const auto& card : Cards) {
			const auto found = RetainedById.find(card.Id);
			if (found == RetainedById.end()) {
				continue;
			}
			auto item        = timeline_item_of(found->second);
			item.Unread      = card.UnreadCount > 0U;
			item.Resolved    = card.Resolved;
			item.RepliesToMe = card.RepliesToMe != 0U;
			item.Mine        = card.Mine;
			item.Kept        = card.Id == Open;
			items.push_back(std::move(item));
		}
		// RFC-BPR-0146 ([[BPR-2578]]). My drafts and Local comments that
		// Discuss lists, each a note in its file's place.
		if (Feed && !PullRequestComments) {
			for (const auto& note : DiscussNotes) {
				items.push_back(core::timeline_item{ .Id   = note.Id,
													 .Kind = core::timeline_item_kind::note,
													 .Path = note.Path.toStdString(),
													 .Line = note.Line > 0U ? std::optional{ note.Line } : std::nullopt });
			}
		}
		// The filters act on the comments. [[BPR-1808]]. Overview's Comments
		// takes Only new and Hide resolved too; a drill-down is Discuss's.
		// [[BPR-2171]]. Each file once over its threads. In Discuss a file's
		// resolved threads fold into its row, and bots fold when asked.
		const auto discuss = Feed && !PullRequestComments;
		const auto filters = core::timeline_filters{ .UnreadOnly     = Filters.UnreadOnly,
													 .UnresolvedOnly = Filters.UnresolvedOnly,
													 .RepliesToMe    = discuss && Filters.RepliesToMe,
													 .Mine           = discuss && Filters.Mine,
													 .Listed         = PullRequestComments ? std::nullopt : listed_threads(Filters),
													 .Files          = true,
													 .FoldResolved   = discuss,
													 .FoldBots       = discuss && Filters.FoldBots,
													 .Unfolded       = Unfolded,
													 .NotOnAFile     = discuss && Filters.NotOnAFile };
		TimelineSummary    = core::summarize_conversation_timeline(items, filters);
		auto arranged      = core::arrange_conversation_timeline(items, filters);
		FoldedComments     = 0U;
		FoldedThreads      = 0U;
		FoldedUnresolved   = 0U;
		{
			auto byCard = std::unordered_map<std::string_view, const thread_card*>{ };
			for (const auto& card : Cards) {
				byCard.emplace(card.Id, &card);
			}
			for (const auto& row : arranged.Rows) {
				if ((row.Kind != core::timeline_row_kind::file && row.Kind != core::timeline_row_kind::bots) || row.Open) {
					continue;
				}
				for (const auto& member : row.Members) {
					const auto found = byCard.find(member);
					if (found == byCard.end()) {
						continue;
					}
					++FoldedComments;
					if (found->second->Kind == QStringLiteral("Inline thread")) {
						++FoldedThreads;
						FoldedUnresolved += found->second->Resolved ? 0U : 1U;
					}
				}
			}
		}
		auto byId = std::unordered_map<std::string, std::size_t>{ };
		for (std::size_t index = 0U; index < Cards.size(); ++index) {
			byId.emplace(Cards[index].Id, index);
		}
		auto order = std::vector<std::pair<std::size_t, const core::timeline_row*>>{ };
		order.reserve(arranged.Comments);
		for (const auto& row : arranged.Rows) {
			if (const auto found = byId.find(row.Id); row.Kind == core::timeline_row_kind::comment && found != byId.end()) {
				order.emplace_back(found->second, &row);
			}
		}
		auto ordered = std::vector<thread_card>{ };
		ordered.reserve(order.size());
		const auto verdictOf = [this](const std::string& aReview) -> QString {
			const auto found = RetainedById.find(aReview);
			if (found == RetainedById.end()) {
				return { };
			}
			using state       = application::github_review_state_projection;
			const auto review = Retained[found->second].ReviewState;
			return review == state::approved ? tr("Approved") : review == state::changes_requested ? tr("Changes requested")
																								   : QString{ };
		};
		for (const auto& [index, row] : order) {
			auto& card         = Cards[index];
			card.Bundle        = row->Review;
			card.TimelineOrder = ordered.size();
			// [[BPR-2171]]. Every row has a date or a line: a comment outside
			// a review, and a review's own comment, say when beside the author.
			const auto own   = !row->Review.empty() && row->Review == row->Id;
			card.When        = row->Review.empty() || own ? when_of(card.CreatedAt) : QString{ };
			card.HeadVerdict = own ? verdictOf(row->Id) : QString{ };
			ordered.push_back(std::move(card));
		}
		Cards        = std::move(ordered);
		TimelineRows = std::move(arranged.Rows);
	}

	void conversation_cards_view::place_timeline()
	{
		// [[BPR-1779]]. A review's comments hang under its quiet line, each
		// thread under its file; units of the conversation stand a little
		// apart. [[BPR-2171]]. In Discuss's centred column, each file named
		// once, with folds for resolved threads and bot runs.
		constexpr auto unitGap = note_gap + 8;
		TimelineLines.clear();
		const auto [columnLeft, width] = column();
		const auto verdict             = [](const core::timeline_verdict aVerdict) {
			return aVerdict == core::timeline_verdict::approved ? tr("Approved") : aVerdict == core::timeline_verdict::changes_requested ? tr("Changes requested")
																																		 : QString{ };
		};
		auto       bottom    = PullRequestComments ? edge_band : 4;
		auto       first     = true;
		auto       afterHead = false;
		auto       bundle    = std::optional<std::size_t>{ };
		auto       previous  = std::string{ };
		auto       cursor    = std::size_t{ 0U };
		auto       filePath  = QString{ };
		const auto rowRect   = [&columnLeft, &width](const int aTop) { return QRect{ columnLeft, aTop, width, path_row_height }; };
		for (std::size_t at = 0U; at < TimelineRows.size(); ++at) {
			const auto& row = TimelineRows[at];
			if (row.Kind == core::timeline_row_kind::file) {
				// A file row sits in its unit, just above its threads.
				auto top = bottom + (first ? 0 : afterHead                               ? 2
										 : !row.Review.empty() && row.Review == previous ? note_gap
																						 : unitGap);
				// The New rule stands over the file whose first thread is the
				// first not yet read.
				if (PullRequestComments && at + 1U < TimelineRows.size() && TimelineRows[at + 1U].Id == NewConversationBoundary) {
					TimelineLines.push_back(timeline_line{ .Kind = timeline_line::kind::fresh, .Rect = rowRect(top) });
					top += path_row_height;
				}
				// Owner amendment, 2026-12-09: a file's heading is a band, as
				// Tree draws it, with space above it after the file before.
				top += first ? 0 : discuss_page::file_band_gap - 6;
				TimelineLines.push_back(timeline_line{
					.Kind   = timeline_line::kind::path,
					.Id     = row.Id,
					.Path   = text(row.Path),
					.Folded = row.Members.size(),
					.Fold   = row.Fold,
					.Open   = row.Open,
					.Rect   = QRect{ columnLeft, top, width, discuss_page::file_band_height },
				});
				bottom = top + discuss_page::file_band_height;
				if (!row.Review.empty() && row.Review == previous && bundle.has_value()) {
					TimelineLines[*bundle].Reach = bottom;
				} else if (row.Review != previous) {
					bundle.reset();
				}
				previous  = row.Review;
				afterHead = true;
				first     = false;
				filePath  = text(row.Path);
				continue;
			}
			if (row.Kind == core::timeline_row_kind::note) {
				// RFC-BPR-0146 ([[BPR-2578]]). One line in its file's place.
				const auto note = std::ranges::find(DiscussNotes, row.Id, &discuss_note::Id);
				if (note == DiscussNotes.end()) {
					continue;
				}
				const auto onFile = !filePath.isEmpty() && note->Path == filePath;
				const auto top    = bottom + (first ? 0 : afterHead ? 2
												  : onFile          ? note_gap
																	: unitGap);
				TimelineLines.push_back(timeline_line{
					.Kind        = timeline_line::kind::note,
					.Id          = note->Id,
					.Path        = note->Path,
					.Tag         = note->Tag,
					.Line        = note->Line,
					.Words       = note->Words,
					.NotInReview = note->NotInReview,
					.Rect        = rowRect(top),
				});
				bottom = top + path_row_height;
				bundle.reset();
				previous  = { };
				afterHead = false;
				first     = false;
				if (!onFile) {
					filePath.clear();
				}
				continue;
			}
			if (row.Kind == core::timeline_row_kind::bots) {
				const auto top = bottom + (first ? 0 : unitGap);
				auto       who = QStringList{ };
				for (const auto& author : row.Authors) {
					who.push_back(text(author));
				}
				TimelineLines.push_back(timeline_line{
					.Kind   = timeline_line::kind::bots,
					.Id     = row.Id,
					.Author = who.join(QStringLiteral(", ")),
					.Folded = row.Members.size(),
					.Fold   = row.Fold,
					.Open   = row.Open,
					.Rect   = rowRect(top),
				});
				bottom = top + path_row_height;
				bundle.reset();
				previous  = { };
				afterHead = row.Open;
				first     = false;
				filePath.clear();
				continue;
			}
			if (row.Kind != core::timeline_row_kind::comment) {
				auto top = bottom + (first ? 0 : unitGap);
				if (PullRequestComments && row.Kind == core::timeline_row_kind::bundle && at + 1U < TimelineRows.size() && TimelineRows[at + 1U].Id == NewConversationBoundary) {
					TimelineLines.push_back(timeline_line{ .Kind = timeline_line::kind::fresh, .Rect = rowRect(top) });
					top += path_row_height;
				}
				// [[BPR-2171]]. When the review's own comment comes first, it
				// says who, the verdict and when: the line is not drawn, and
				// only its rail stays.
				const auto merged = row.Kind == core::timeline_row_kind::bundle && at + 1U < TimelineRows.size() && TimelineRows[at + 1U].Kind == core::timeline_row_kind::comment
					&& TimelineRows[at + 1U].Id == row.Id;
				TimelineLines.push_back(timeline_line{
					.Kind    = row.Kind == core::timeline_row_kind::bundle ? timeline_line::kind::bundle : timeline_line::kind::verdict,
					.Id      = row.Id,
					.Author  = text(row.Author),
					.Verdict = verdict(row.Verdict),
					.When    = when_of(row.CreatedAt),
					.Merged  = merged,
					.Rect    = merged ? QRect{ columnLeft, top, width, 0 } : rowRect(top),
				});
				bottom    = merged ? top - note_gap : top + path_row_height;
				bundle    = row.Kind == core::timeline_row_kind::bundle ? std::optional{ TimelineLines.size() - 1U } : std::nullopt;
				previous  = row.Review;
				afterHead = row.Kind == core::timeline_row_kind::bundle && !merged;
				first     = false;
				filePath.clear();
				continue;
			}
			while (cursor < Cards.size() && Cards[cursor].Id != row.Id) {
				++cursor;
			}
			if (cursor == Cards.size()) {
				break;
			}
			auto&      card     = Cards[cursor++];
			const auto onFile   = !filePath.isEmpty() && card.Path == filePath && row.Item == core::timeline_item_kind::thread;
			const auto sameUnit = (!row.Review.empty() && row.Review == previous) || onFile;
			if (!onFile) {
				filePath.clear();
			}
			if (!row.Review.empty() ? row.Review != previous : !onFile) {
				bundle.reset();
			}
			auto top = bottom + (first ? 0 : afterHead ? 2
									 : sameUnit        ? note_gap
													   : unitGap);
			if (PullRequestComments && card.Id == NewConversationBoundary && !afterHead) {
				TimelineLines.push_back(timeline_line{ .Kind = timeline_line::kind::fresh, .Rect = rowRect(top) });
				top += path_row_height;
			}
			card.Rect.moveTop(top);
			bottom = card.Rect.bottom();
			if (bundle.has_value()) {
				TimelineLines[*bundle].Reach = bottom;
			}
			previous  = row.Review;
			afterHead = false;
			first     = false;
		}
		// RFC-BPR-0127. My Local comments on the pull request follow the
		// conversation, a unit apart: they are not in its time order.
		for (auto& card : Cards) {
			if (!card.Local) {
				continue;
			}
			const auto top = bottom + (first ? 0 : unitGap);
			card.Rect.moveTop(top);
			bottom = card.Rect.bottom();
			first  = false;
		}
		ContentHeight = bottom + note_margin;
		set_scroll_range();
	}

	auto conversation_cards_view::column() const -> std::pair<int, int>
	{
		// [[BPR-2171]]. Discuss's list is a centred column, the whole pull
		// request's and Only this file's alike (owner, ac5-only-this-file:
		// "\"Only this file\" breaks the column formatting"); beside the
		// code and on Overview the notes keep the whole width.
		// RFC-BPR-0146: it is the page's column, the one List's rows are in.
		static_assert(note_margin == discuss_page::column_margin, "the notes' margin is the page's column margin");
		const auto limit = !Feed || PullRequestComments ? std::optional<int>{ } : ColumnLimit;
		return discuss_page::column(this->width() - 2 * frameWidth(), viewport()->width(), limit);
	}

	auto conversation_cards_view::card_width_for(const thread_card& aCard) const -> std::pair<int, int>
	{
		const auto [left, width] = column();
		// [[BPR-2171]]. An open card holding code or a suggested change may
		// grow wider than the column, still centred on it.
		if (aCard.Id != Open || width >= std::max(120, viewport()->width()) - 2 * note_margin) {
			return { left, width };
		}
		const auto code = std::ranges::any_of(aCard.Posts, [](const card_post& aPost) { return aPost.Body.contains(QStringLiteral("```")) || aPost.Body.contains(QStringLiteral("~~~")); });
		if (!code) {
			return { left, width };
		}
		const auto whole = std::max(120, viewport()->width()) - 2 * note_margin;
		const auto wider = std::min(whole, width + std::max(160, width / 3));
		return { note_margin + (whole - wider) / 2, wider };
	}

	void conversation_cards_view::set_column_width(const std::optional<int> aWidth)
	{
		if (ColumnLimit == aWidth) {
			return;
		}
		ColumnLimit = aWidth;
		relayout();
	}

	auto conversation_cards_view::column_width() const noexcept -> std::optional<int> { return ColumnLimit; }

	void conversation_cards_view::toggle_fold(const std::string& aFold)
	{
		if (aFold.empty()) {
			return;
		}
		if (!Unfolded.erase(aFold)) {
			Unfolded.insert(aFold);
		}
		relayout();
	}

	auto conversation_cards_view::unfolded() const noexcept -> const std::set<std::string>& { return Unfolded; }

	auto conversation_cards_view::folded_count() const noexcept -> std::size_t { return FoldedComments; }

	void conversation_cards_view::set_author_bots(core::author_bot_marks aMarks)
	{
		if (BotMarks == aMarks) {
			return;
		}
		BotMarks = std::move(aMarks);
		relayout();
	}

	auto conversation_cards_view::treats_as_bot(const std::string_view aLogin) const -> bool
	{
		return core::author_is_bot(aLogin, BotMarks);
	}

	void conversation_cards_view::set_author_bot_dispatch(std::function<void(const std::string&, bool)> aDispatch)
	{
		AuthorBotDispatch = std::move(aDispatch);
	}

	auto conversation_cards_view::timeline_path_at(const QPoint aViewportPoint) const -> const timeline_line*
	{
		if (!timeline()) {
			return nullptr;
		}
		const auto point = to_content(aViewportPoint);
		const auto found = std::ranges::find_if(TimelineLines, [&point](const timeline_line& aLine) {
			return (aLine.Kind == timeline_line::kind::path || aLine.Kind == timeline_line::kind::bots || aLine.Kind == timeline_line::kind::note) && aLine.Rect.contains(point);
		});
		return found == TimelineLines.end() ? nullptr : &*found;
	}

	namespace {
		/// \brief RFC-BPR-0146 ([[BPR-2578]]). My draft or Local comment as
		/// one line, labelled as its Tree row is: the tag in a dashed pill
		/// (Not in review beside it in the attention amber), its line, then
		/// its first words, quiet.
		void paint_note_line(QPainter& aPainter, const timeline_line& aLine, const QRect& aRect, const note_colours& aColours, const QFont& aSmall, const bool aHovered,
							 const QPalette& aPalette)
		{
			auto       x       = aRect.left() + 4;
			const auto tagFont = semibold(aSmall);
			const auto pillOf  = [&](const QString& aText) {
				return QRect{ x, aRect.center().y() - 8, QFontMetrics{ tagFont }.horizontalAdvance(aText) + 18, 16 };
			};
			const auto tag  = pillOf(aLine.Tag);
			const auto pill = QRectF{ tag }.adjusted(0.5, 0.5, -0.5, -0.5);
			auto       edge = QPen{ aColours.Faint, 1.0 };
			edge.setStyle(Qt::DashLine);
			aPainter.setPen(edge);
			aPainter.setBrush(Qt::NoBrush);
			aPainter.drawRoundedRect(pill, pill.height() / 2.0, pill.height() / 2.0);
			aPainter.setFont(tagFont);
			aPainter.setPen(aColours.Ink2);
			aPainter.drawText(tag, Qt::AlignCenter, aLine.Tag);
			x = tag.right() + 7;
			if (aLine.NotInReview) {
				const auto words = QStringLiteral("Not in review");
				const auto box   = pillOf(words);
				const auto amber = default_feedback_state_colours(aPalette).Open;
				const auto frame = QRectF{ box }.adjusted(0.5, 0.5, -0.5, -0.5);
				aPainter.setPen(QPen{ amber, 1.0 });
				aPainter.drawRoundedRect(frame, frame.height() / 2.0, frame.height() / 2.0);
				aPainter.drawText(box, Qt::AlignCenter, words);
				x = box.right() + 7;
			}
			aPainter.setFont(aSmall);
			if (aLine.Line > 0U) {
				const auto where = QStringLiteral("line %1").arg(aLine.Line);
				aPainter.setPen(aColours.Faint);
				aPainter.drawText(QRect{ x, aRect.top(), std::max(0, aRect.right() - x), aRect.height() }, Qt::AlignLeft | Qt::AlignVCenter, where);
				x += QFontMetrics{ aSmall }.horizontalAdvance(where) + 10;
			}
			aPainter.setPen(aHovered ? aColours.Ink : aColours.Ink2);
			const auto room = std::max(0, aRect.right() - 4 - x);
			aPainter.drawText(QRect{ x, aRect.top(), room, aRect.height() }, Qt::AlignLeft | Qt::AlignVCenter,
							  QFontMetrics{ aSmall }.elidedText(aLine.Words.simplified(), Qt::ElideRight, room));
		}
	} // namespace

	void conversation_cards_view::paint_timeline(QPainter& aPainter, const QRect& aClip)
	{
		const auto colours = note_colours_of(palette(), Accent, Marker, CodeTheme ? CodeTheme->Variant : core::appearance_variant::light);
		const auto small   = scaled(font(), 0.92);
		aPainter.save();
		for (const auto& line : TimelineLines) {
			const auto rect = to_viewport(line.Rect);
			// A bundle's rail runs down beside the comments it carried.
			if (line.Kind == timeline_line::kind::bundle && line.Reach > line.Rect.bottom()) {
				const auto foot = to_viewport(QRect{ line.Rect.left(), line.Reach, 1, 1 }).top();
				if (foot >= 0 && rect.bottom() <= aClip.bottom()) {
					aPainter.setPen(QPen{ colours.Rule, 2.0, Qt::SolidLine, Qt::RoundCap });
					const auto railX = rect.left() - note_margin / 2.0;
					aPainter.drawLine(QPointF{ railX, rect.bottom() + 3.0 }, QPointF{ railX, static_cast<qreal>(foot) });
				}
			}
			if (rect.bottom() < aClip.top() || rect.top() > aClip.bottom()) {
				continue;
			}
			switch (line.Kind) {
			case timeline_line::kind::fresh:
				aPainter.setPen(colours.New);
				aPainter.setFont(semibold(small));
				aPainter.drawText(rect, Qt::AlignRight | Qt::AlignVCenter, tr("New"));
				aPainter.drawLine(rect.left(), rect.center().y(), viewport()->width() - 50, rect.center().y());
				break;
			case timeline_line::kind::path: {
				// [[BPR-2171]]. The file's name, then its folder, quiet; at the
				// right, the resolved threads it folds.
				const auto hovered = !HoveredPath.empty() && line.Id == HoveredPath;
				auto       box     = rect.adjusted(4, 0, -4, 0);
				const auto slash   = line.Path.lastIndexOf(QLatin1Char{ '/' });
				auto       trail   = 0;
				if (line.Folded > 0U) {
					trail = QFontMetrics{ semibold(small) }.horizontalAdvance(QString::number(line.Folded)) + QFontMetrics{ small }.horizontalAdvance(tr("resolved")) + 4 + 14 + 12;
				}
				discuss_page::paint_file_band(aPainter, rect, slash < 0 ? line.Path : line.Path.mid(slash + 1), slash < 0 ? QString{ } : line.Path.left(slash + 1), QString{ }, colours, font(),
											  hovered, trail);
				if (line.Folded > 0U) {
					const auto count = QString::number(line.Folded);
					const auto words = tr("resolved");
					const auto wCnt  = QFontMetrics{ semibold(small) }.horizontalAdvance(count);
					const auto wWord = QFontMetrics{ small }.horizontalAdvance(words);
					auto       x     = box.right() - wWord;
					aPainter.setFont(small);
					aPainter.setPen(colours.Faint);
					aPainter.drawText(QRect{ x, rect.top(), wWord + 1, rect.height() }, Qt::AlignLeft | Qt::AlignVCenter, words);
					x -= 4 + wCnt;
					aPainter.setFont(semibold(small));
					aPainter.setPen(colours.Ink2);
					aPainter.drawText(QRect{ x, rect.top(), wCnt + 1, rect.height() }, Qt::AlignLeft | Qt::AlignVCenter, count);
					x -= 14;
					paint_fold_chevron(aPainter, QPointF{ x + 4.0, rect.center().y() + 0.5 }, line.Open, colours.Faint);
					box.setRight(x - 12);
				}
				break;
			}
			case timeline_line::kind::bots: {
				// [[BPR-2171]]. A run of bot comments, folded: how many, whose.
				const auto hovered = !HoveredPath.empty() && line.Id == HoveredPath;
				auto       x       = rect.left() + 4;
				paint_fold_chevron(aPainter, QPointF{ x + 4.0, rect.center().y() + 0.5 }, line.Open, colours.Faint);
				x += 16;
				const auto count = QString::number(line.Folded);
				const auto words = line.Folded == 1U ? tr("bot comment") : tr("bot comments");
				const auto bold  = semibold(small);
				aPainter.setFont(bold);
				aPainter.setPen(hovered ? colours.Ink : colours.Ink2);
				aPainter.drawText(QRect{ x, rect.top(), rect.right() - x, rect.height() }, Qt::AlignLeft | Qt::AlignVCenter, count);
				x += QFontMetrics{ bold }.horizontalAdvance(count) + 4;
				aPainter.setFont(small);
				aPainter.drawText(QRect{ x, rect.top(), rect.right() - x, rect.height() }, Qt::AlignLeft | Qt::AlignVCenter, words);
				x += QFontMetrics{ small }.horizontalAdvance(words) + 12;
				aPainter.setPen(colours.Faint);
				aPainter.drawText(QRect{ x, rect.top(), std::max(0, rect.right() - x), rect.height() }, Qt::AlignLeft | Qt::AlignVCenter,
								  QFontMetrics{ small }.elidedText(line.Author, Qt::ElideRight, std::max(0, rect.right() - x)));
				break;
			}
			case timeline_line::kind::note:    paint_note_line(aPainter, line, rect, colours, small, !HoveredPath.empty() && line.Id == HoveredPath, palette()); break;
			case timeline_line::kind::bundle:
			case timeline_line::kind::verdict: {
				if (line.Merged) {
					break;
				}
				// Who, the verdict when it matters, and when: quiet, so the
				// comments under it are what is read.
				auto       x    = rect.left() + 2;
				const auto face = QRectF{ static_cast<qreal>(x), rect.center().y() - 7.0, 14.0, 14.0 };
				paint_avatar(aPainter, face, line.Author, !Viewer.isEmpty() && line.Author == Viewer, colours, small);
				x += 14 + 6;
				const auto bold = semibold(small);
				aPainter.setFont(bold);
				aPainter.setPen(colours.Ink2);
				aPainter.drawText(QRect{ x, rect.top(), std::max(0, rect.right() - x), rect.height() }, Qt::AlignLeft | Qt::AlignVCenter, line.Author);
				x += QFontMetrics{ bold }.horizontalAdvance(line.Author) + 7;
				if (!line.Verdict.isEmpty()) {
					aPainter.setPen(line.Verdict == tr("Approved") ? colours.Ok : MarkTheme.Tints[static_cast<std::size_t>(core::feedback_label::issue)]);
					aPainter.drawText(QRect{ x, rect.top(), std::max(0, rect.right() - x), rect.height() }, Qt::AlignLeft | Qt::AlignVCenter, line.Verdict);
					x += QFontMetrics{ bold }.horizontalAdvance(line.Verdict) + 7;
				}
				if (!line.When.isEmpty()) {
					aPainter.setFont(small);
					aPainter.setPen(colours.Faint);
					aPainter.drawText(QRect{ x, rect.top(), std::max(0, rect.right() - x), rect.height() }, Qt::AlignLeft | Qt::AlignVCenter, line.When);
				}
				break;
			}
			}
		}
		aPainter.restore();
	}

	auto conversation_cards_view::aligned() const noexcept -> bool
	{
		return !Feed && !PullRequestComments && Scope == cards_scope::this_file;
	}

	// ----------------------------------------------------------- measurement

	void conversation_cards_view::clear_measurements()
	{
		Measurements         = { };
		PreviousMeasurements = { };
	}

	void conversation_cards_view::forget_measurements_if(
		const std::function<bool(const std::string&)>& aForget)
	{
		for (auto* const generation : { &Measurements, &PreviousMeasurements }) {
			std::erase_if(generation->Notes, [&aForget](const auto& aEntry) { return aForget(aEntry.first); });
		}
	}

	auto conversation_cards_view::closed_measure_of(const thread_card& aCard) const -> const closed_measure*
	{
		const auto found = Measurements.Notes.find(aCard.Id);
		return found == Measurements.Notes.end() ? nullptr : &found->second;
	}

	auto conversation_cards_view::preview_for(const thread_card& aCard) const -> const detail::note_preview&
	{
		static const auto none = detail::note_preview{ };
		if (aCard.Posts.empty()) {
			return none;
		}
		const auto& root  = aCard.Posts.front();
		const auto  body  = narrative_of(root);
		auto&       entry = Previews[aCard.Id];
		if (entry.Preview == nullptr || entry.Body != body || entry.Header != root.HeaderLength) {
			entry = preview_entry{ .Body = body, .Header = root.HeaderLength, .Preview = std::make_shared<const detail::note_preview>(detail::preview_of(body, root.HeaderLength)) };
		}
		return *entry.Preview;
	}

	void conversation_cards_view::measure_closed(thread_card& aCard, const int aWidth)
	{
		if (MeasurementFont != font()) {
			clear_measurements();
			MeasurementFont = font();
		}
		if (Measurements.Width != aWidth) {
			// The other width is kept rather than discarded, so a layout that
			// returns to it finds its notes already measured.
			std::swap(Measurements, PreviousMeasurements);
			if (Measurements.Width != aWidth) {
				Measurements = measurement_generation{ .Width = aWidth };
			}
		}
		// [[BPR-1086]]. From its lead: a published tour stop's narrative.
		// [[BPR-1806]]. A tour stop's title, then its narrative alone.
		const auto  body   = aCard.Posts.empty() ? QString{ } : closed_text(aCard.Posts.front());
		const auto  marked = !aCard.Posts.empty() && aCard.Posts.front().Label.has_value();
		const auto& cached = Measurements.Notes.find(aCard.Id);
		if (cached != Measurements.Notes.end() && cached->second.Body == body && cached->second.Resolved == aCard.Resolved
			&& cached->second.Draft == aCard.Draft && cached->second.Notice == aCard.Notice) {
			aCard.Rect.setHeight(cached->second.Height);
			return;
		}
		++MeasurementCount;
		auto       measure = closed_measure{ .Body = body, .Resolved = aCard.Resolved, .Draft = aCard.Draft, .Notice = aCard.Notice };
		const auto lines   = aCard.Resolved ? 1 : 2;
		const auto width   = std::max(40, aWidth - text_left - note_right);
		auto       count   = 0;
		if (!aCard.Posts.empty() && !body.trimmed().isEmpty()) {
			// One line when the whole preview fits the width, otherwise as
			// many as the note shows. Measured by advance, not laid out: a
			// large review measures a thousand notes when its pull request
			// arrives, and the paint lays out only the few on screen.
			// [[BPR-2171]]. The preview's words, an ellipsis when words were
			// left out, and its tokens.
			const auto& preview = preview_for(aCard);
			auto        strong  = 0;
			for (const auto& [start, length] : preview.Strong) {
				strong += QFontMetrics{ semibold(font()) }.horizontalAdvance(preview.Text.mid(start, length)) - QFontMetrics{ font() }.horizontalAdvance(preview.Text.mid(start, length));
			}
			const auto advance = QFontMetrics{ font() }.horizontalAdvance(preview.Text) + strong + (preview.Omitted ? QFontMetrics{ font() }.horizontalAdvance(QChar{ 0x2026 }) : 0)
				+ tokens_width(preview.Tokens, font());
			// [[BPR-1806]]. A tour stop's title has its own line.
			count = aCard.Posts.front().TourStop.has_value() ? lines : advance <= width ? 1
																						: lines;
		}
		measure.Lines = count;
		// [[BPR-1374]]. What became of a reply's thread, under the name, in
		// full: it is the one thing the note must say.
		if (!aCard.Notice.isEmpty()) {
			measure.NoticeLines = notice_line_count(aCard.Notice, scaled(font(), 0.92), width);
		}
		const auto text = name_height(font()) + 1 + measure.NoticeLines * notice_line_height(font()) + count * body_line_height(font());
		const auto gut  = marked ? avatar_size + mark_gap + mark_size + 1 : avatar_size + 1;
		measure.Height  = note_top + std::max(text, gut) + note_bottom + (aCard.Verdict.isEmpty() ? 0 : name_height(font()));
		aCard.Rect.setHeight(measure.Height);
		Measurements.Notes.insert_or_assign(aCard.Id, std::move(measure));
	}

	// ---------------------------------------------------------------- layout

	void conversation_cards_view::relayout()
	{
		++Layouts;
		Cards.clear();
		TimelineRows.clear();
		TimelineSummary = { };
		// A layout outside the timeline (one file's threads) folds nothing;
		// the counts of the last timeline must not be added to its cards.
		FoldedComments   = 0U;
		FoldedThreads    = 0U;
		FoldedUnresolved = 0U;
		TimelineLines.clear();
		// [[BPR-0972]]. Scoped to one file, only that file's conversations are
		// visited: the per-forest index names them, in retained order.
		auto       candidates = std::vector<std::size_t>{ };
		const auto scoped     = !PullRequestComments && Scope == cards_scope::this_file && AnchorFile.has_value();
		// [[BPR-1779]]. The Pull request view lists the whole conversation:
		// its comments, and every thread a review carried.
		if (scoped) {
			for (const auto& [file, index] : std::ranges::equal_range(RetainedByFile, *AnchorFile, { }, &std::pair<core::file_identity, std::size_t>::first)) {
				candidates.push_back(index);
			}
		} else {
			candidates.resize(Retained.size());
			for (std::size_t index = 0U; index < Retained.size(); ++index) {
				candidates[index] = index;
			}
		}
		LayoutNodesVisited += candidates.size();
		auto cardsById = std::unordered_map<std::string_view, std::size_t>{ };
		// [[BPR-1810]]. A stop's neighbour, by its retained index: its thread
		// (its topmost retained ancestor), number and title.
		const auto neighbour = [this](const std::size_t aPost, const bool aForward) -> std::optional<tour_stop_neighbour> {
			if (aPost >= RetainedTourLinks.size()) {
				return std::nullopt;
			}
			const auto reached = aForward ? RetainedTourLinks[aPost].Next : RetainedTourLinks[aPost].Previous;
			if (!reached.has_value() || *reached >= RetainedRoot.size() || !RetainedTourStops[*reached].has_value()) {
				return std::nullopt;
			}
			auto result     = std::optional<tour_stop_neighbour>{ std::in_place };
			result->Thread  = Retained[RetainedRoot[*reached]].Id;
			result->Ordinal = RetainedTourStops[*reached]->Ordinal;
			result->Title   = RetainedTourStops[*reached]->Title;
			return result;
		};
		for (const auto index : candidates) {
			const auto& node = Retained[index];
			// Beside the code the notes are review threads. Discuss also lists
			// the pull request's comments and review summaries, each its own
			// first post.
			const auto isThread = node.Kind == application::github_conversation_kind::review_thread;
			if (node.ParentId.has_value() || (!isThread && ((!Feed && !PullRequestComments) || node.Deleted))) {
				continue;
			}
			if (scoped && RetainedFiles[index] != *AnchorFile) {
				continue;
			}
			auto card      = thread_card{ };
			card.Id        = node.Id;
			card.CreatedAt = node.CreatedAt;
			if (node.Kind == application::github_conversation_kind::review) {
				using state = application::github_review_state_projection;
				// [[BPR-1779]]. In time order the review's line carries its
				// verdict, and its body is one more comment in the bundle.
				if (!timeline()) {
					card.Verdict = node.ReviewState == state::approved ? tr("Approved") : node.ReviewState == state::changes_requested ? tr("Changes requested")
																																	   : tr("Commented");
				}
			}
			if (const auto badge = DefectBadges.find(card.Id); badge != DefectBadges.end()) {
				card.DefectBadge       = badge->second.first;
				card.DefectDescription = badge->second.second;
			}
			card.Kind      = isThread                                                ? QStringLiteral("Inline thread")
				: node.Kind == application::github_conversation_kind::review         ? QStringLiteral("Review summary")
				: node.Kind == application::github_conversation_kind::review_comment ? QStringLiteral("Inline comment")
																					 : QStringLiteral("PR comment");
			card.Path      = text(node.Path);
			card.Side      = side_of(node);
			card.Line      = node.Line;
			card.StartLine = node.StartLine;
			card.Resolved  = node.Resolved;
			// [[BPR-1741]]. My resolve or reopen shows at once, and
			// GitHub's permission decides whether it is offered.
			if (const auto presented = ResolutionsByThread.find(node.Id); isThread && presented != ResolutionsByThread.end()) {
				card.Resolved            = presented->second.Resolved;
				card.ResolutionPending   = presented->second.Pending;
				card.ResolutionPermitted = presented->second.Resolved ? presented->second.CanUnresolve : presented->second.CanResolve;
			}

			card.AnchorUnavailable = !node.Path.empty() && node.AnchorAvailability != application::github_conversation_anchor_availability::current;
			card.Outdated          = node.Outdated || card.AnchorUnavailable;
			// [[BPR-2493]]. Only GitHub's outdated state wears the mark.
			card.OutdatedMark = core::decide_thread_outdated_mark({ .ReviewThread = isThread && !node.Path.empty(), .Published = !card.Draft, .Outdated = node.Outdated });
			// [[BPR-1745]]. The core decides where a reply to the thread
			// goes; an outdated one takes it without a line, as GitHub does.
			// [[BPR-1746]]. GitHub's `viewerCanReply` and the lock,
			// when read, refuse a reply that could not succeed before it is
			// written.
			const auto replyDecision = core::decide_thread_reply({ .ReviewThread = isThread && !node.Path.empty(), .Outdated = node.Outdated, .ViewerCanReply = node.ViewerCanReply, .Locked = node.ConversationLocked });
			card.ReplyOnThread       = replyDecision.Route == core::thread_reply_route::on_thread;
			card.ReplyRefusal        = isThread && !thread_reply_refusal_text(replyDecision.Refusal).isEmpty() ? replyDecision.Refusal : core::thread_reply_refusal::none;
			card.FileLevel           = node.SemanticAnchor.has_value() && node.RemoteSubject == application::github_conversation_remote_subject::file;
			card.AcceptedOutsideDiff = isThread && !card.FileLevel && node.RemoteSubject == application::github_conversation_remote_subject::line && AcceptedOutsideDiff.contains(node.Id);
			card.Suggestion          = suggestion_placement_of(node);
			if (!isThread) {
				const auto state = ReadStateByThread.find(node.Id);
				card.RootUnread  = state != ReadStateByThread.end()
					&& std::ranges::find(ReadState[state->second].UnreadPosts, node.Id) != ReadState[state->second].UnreadPosts.end();
				card.UnreadCount   = card.RootUnread ? 1U : 0U;
				const auto& mark   = RetainedMarks[index];
				const auto  author = text(node.AuthorLogin);
				card.Posts.push_back(card_post{
					.Id            = node.Id,
					.Author        = author,
					.Body          = text(node.ReviewerProse.value_or(node.Body)),
					.Mine          = !Viewer.isEmpty() && author == Viewer,
					.Unread        = card.RootUnread,
					.Role          = !PullRequestAuthor.isEmpty() && author == PullRequestAuthor ? QStringLiteral("author") : QStringLiteral("reviewer"),
					.Label         = mark.Label,
					.Emphasis      = mark.Emphasis,
					.Name          = feedback_post_name(author, mark),
					.HeaderLength  = RetainedHeaders[index],
					.Lead          = RetainedLeads[index],
					.TourStop      = RetainedTourStops[index],
					.TourStopCount = RetainedTourCounts[index],
					.TourPrevious  = neighbour(index, false),
					.TourNext      = neighbour(index, true),
				});
			}
			cardsById.emplace(node.Id, Cards.size());
			Cards.push_back(std::move(card));
		}
		// The unread posts of the shown threads' first recorded states, so a
		// post is judged by hash rather than a walk of its thread's list.
		auto unreadPosts = std::unordered_map<std::string_view, std::set<std::string_view>>{ };
		for (const auto& card : Cards) {
			if (const auto state = ReadStateByThread.find(card.Id); state != ReadStateByThread.end()) {
				auto& posts = unreadPosts[card.Id];
				for (const auto& post : ReadState[state->second].UnreadPosts) {
					posts.insert(post);
				}
			}
		}
		for (const auto index : candidates) {
			const auto& node = Retained[index];
			if (node.Kind == application::github_conversation_kind::review_thread || !node.ParentId.has_value() || node.Deleted
				|| cardsById.contains(node.Id)) {
				continue;
			}
			const auto& root  = Retained[RetainedRoot[index]];
			const auto  depth = RetainedDepth[index];
			const auto  card  = cardsById.find(root.Id);
			if (card == cardsById.end()) {
				continue;
			}
			const auto author = text(node.AuthorLogin);
			auto&      target = Cards[card->second];
			const auto state  = unreadPosts.find(root.Id);
			const auto unread = state != unreadPosts.end() && state->second.contains(node.Id);
			if (unread) {
				if (target.Posts.empty()) {
					target.RootUnread = true;
				}
				++target.UnreadCount;
			}
			// [[BPR-1290]]. A deep thread is read in place, so a reply that
			// answers anything but the thread's first post says whom it
			// answers. GitHub's own replies all answer the first post.
			auto replyingTo = QString{ };
			if (node.ParentId.has_value() && *node.ParentId != root.Id && !target.Posts.empty()
				&& *node.ParentId != target.Posts.front().Id) {
				if (const auto parent = RetainedById.find(*node.ParentId); parent != RetainedById.end()) {
					replyingTo = text(Retained[parent->second].AuthorLogin);
				}
			}
			const auto& mark      = RetainedMarks[index];
			const auto  firstPost = target.Posts.empty();
			target.Posts.push_back(card_post{
				.Id            = node.Id,
				.Author        = author,
				.Body          = text(node.ReviewerProse.value_or(node.Body)),
				.Depth         = depth,
				.ParentId      = node.ParentId.has_value() && *node.ParentId != root.Id ? *node.ParentId : std::string{ },
				.Mine          = !Viewer.isEmpty() && author == Viewer,
				.Unread        = unread,
				.Role          = !PullRequestAuthor.isEmpty() && author == PullRequestAuthor ? QStringLiteral("author") : QStringLiteral("reviewer"),
				.ReplyingTo    = replyingTo,
				.Label         = mark.Label,
				.Emphasis      = mark.Emphasis,
				.Name          = feedback_post_name(author, mark),
				.HeaderLength  = RetainedHeaders[index],
				.Lead          = RetainedLeads[index],
				.TourStop      = firstPost ? RetainedTourStops[index] : std::nullopt,
				.TourStopCount = firstPost ? RetainedTourCounts[index] : std::nullopt,
				.TourPrevious  = firstPost ? neighbour(index, false) : std::nullopt,
				.TourNext      = firstPost ? neighbour(index, true) : std::nullopt,
			});
		}
		// The replies to me that wait in each conversation, as the core
		// decided them for the whole pull request.
		for (auto& card : Cards) {
			card.RepliesToMe = replies_to_me_in(card.Id);
			card.Mine        = posted_in(card.Id);
		}
		// [[BPR-1779]]. In time order the core keeps the comments it lists, in
		// its order, its filters acting on comments.
		if (timeline()) {
			arrange_timeline();
		}
		// [[BPR-1290]]. Only new, Hide resolved. The open thread and my draft
		// are never filtered out.
		// Replies to you is Discuss's: only the threads holding a reply that
		// waits, with the same two kept.
		// [[BPR-2471]]. Threads you're in too: only those I posted in.
		const auto repliesOnly = Feed && Filters.RepliesToMe;
		const auto mineOnly    = Feed && Filters.Mine;
		if (!timeline() && !PullRequestComments && (Filters.UnreadOnly || Filters.UnresolvedOnly || repliesOnly || mineOnly)) {
			std::erase_if(Cards, [this, repliesOnly, mineOnly](const thread_card& aCard) {
				return !aCard.Draft && aCard.Id != Open && !aCard.UnsentReply.has_value()
					&& ((Filters.UnreadOnly && aCard.UnreadCount == 0U)
						|| (Filters.UnresolvedOnly && aCard.Resolved)
						|| (repliesOnly && aCard.RepliesToMe == 0U)
						|| (mineOnly && !aCard.Mine));
			});
		}
		// [[BPR-1089]]. A drill-down lists exactly the counted conversations:
		// no open thread or draft is kept beside them.
		if (const auto listed = listed_threads(Filters); !timeline() && !PullRequestComments && listed) {
			std::erase_if(Cards, [&listed](const thread_card& aCard) { return !listed->contains(aCard.Id); });
		}
		if ((Feed || PullRequestComments) && ExcerptLocator) {
			for (auto& card : Cards) {
				if (!card.Draft && card.Side.has_value() && card.Line.has_value() && *card.Line > 0U) {
					card.Excerpt = ExcerptLocator(card.Path, *card.Side, *card.Line).value_or(QString{ });
				}
			}
		}
		// [[BPR-1374]]. My unsent replies, as the core decided where each
		// stands: one whose thread is shown marks that thread's note; one
		// whose thread is gone or not known is kept as a note of its own at
		// its line, with what became of the thread.
		for (const auto& reply : PullRequestComments ? std::vector<core::reply_draft_decision>{ } : UnsentReplies) {
			const auto kept = reply.Standing == core::reply_draft_standing::thread_deleted || reply.Standing == core::reply_draft_standing::thread_unknown;
			if (!kept) {
				const auto thread = std::ranges::find(Cards, "review-thread:" + reply.Thread, &thread_card::Id);
				if (thread != Cards.end()) {
					thread->UnsentReply = reply.Standing;
					thread->Notice      = unsent_reply_notice(reply.Standing);
					if (const auto saved = std::ranges::find(SavedDrafts, reply.Draft, &core::review_comment_draft::Id); saved != SavedDrafts.end()) {
						thread->UnsentReplyDraft        = saved->Id;
						thread->UnsentReplyBody         = QString::fromStdString(saved->Body);
						thread->UnsentReplyHeaderLength = feedback_body_mark_of(saved->Body).Label.has_value() ? header_length_of(saved->Body) : 0;
					}
				}
				continue;
			}
			const auto saved = std::ranges::find(SavedDrafts, reply.Draft, &core::review_comment_draft::Id);
			if (saved == SavedDrafts.end() || Scope != cards_scope::this_file || !CurrentComparison.has_value() || saved->Anchor.Comparison != *CurrentComparison) {
				continue;
			}
			auto card              = thread_card{ };
			card.Id                = kept_reply_identity(saved->Id);
			card.Kind              = QStringLiteral("Draft");
			card.Draft             = true;
			card.UnsentReply       = reply.Standing;
			card.Notice            = unsent_reply_notice(reply.Standing);
			card.KeepableAsComment = reply.KeepableAsComment;
			card.Side              = saved->Anchor.Side;
			// [[BPR-1745]]. A reply bound to its thread has no line.
			card.Line       = core::thread_bound_anchor(saved->Anchor) ? std::nullopt : std::optional{ saved->Anchor.Line + 1U };
			const auto mark = feedback_body_mark_of(saved->Body);
			card.Posts.push_back(card_post{
				.Author       = Viewer,
				.Body         = text(saved->Body),
				.Mine         = true,
				.Label        = mark.Label,
				.Emphasis     = mark.Emphasis,
				.Name         = feedback_post_name(QStringLiteral("Your reply, not sent"), mark),
				.HeaderLength = mark.Label.has_value() ? header_length_of(saved->Body) : 0,
			});
			Cards.push_back(std::move(card));
		}
		// RFC-BPR-0127 ([[BPR-2158]]). My Local comments: a Local reply inside
		// its thread's card after the published posts; one on a line as its
		// own card in the line's group, after the published threads and
		// before my draft; one this comparison does not place after the
		// placed cards, saying why. Never at a line it was not written on.
		for (const auto& local : LocalComments) {
			// On Overview's Comments tab, only those on the pull request;
			// beside the code, never those (their chip counts them) nor those
			// on other files (theirs does).
			if (PullRequestComments != (local.Place == local_comment_place::pull_request) || (!PullRequestComments && local.Place == local_comment_place::other_file)) {
				continue;
			}
			const auto mark = feedback_body_mark_of(local.Body.toStdString());
			auto       post = card_post{
				.Id           = local_comment_identity(local.Id),
				.Author       = Viewer,
				.Body         = local.Body,
				.Mine         = true,
				.Local        = true,
				.Label        = mark.Label,
				.Emphasis     = mark.Emphasis,
				.Name         = feedback_post_name(local.ReplyToThread ? QStringLiteral("Your local reply") : QStringLiteral("Your local comment"), mark),
				.HeaderLength = mark.Label.has_value() ? header_length_of(local.Body.toStdString()) : 0,
			};
			post.LocalMakeDraft    = local.MakeDraft;
			post.LocalMakeDraftWhy = local.MakeDraftWhy;
			if (local.ReplyToThread) {
				const auto thread = std::ranges::find(Cards, "review-thread:" + *local.ReplyToThread, &thread_card::Id);
				if (thread != Cards.end()) {
					post.Depth = 1U;
					thread->Posts.push_back(std::move(post));
					++thread->LocalReplies;
					continue;
				}
			}
			const auto placed    = local.Place == local_comment_place::line && Scope == cards_scope::this_file && CurrentComparison.has_value() && local.Comparison == CurrentComparison && local.Line.has_value();
			const auto wholeFile = local.Place == local_comment_place::whole_file;
			if (!placed && !PullRequestComments && (wholeFile ? Scope != cards_scope::this_file : local.Notice.isEmpty())) {
				continue;
			}
			auto card         = thread_card{ };
			card.Id           = local_comment_identity(local.Id);
			card.Kind         = QStringLiteral("Local");
			card.Draft        = true;
			card.Local        = true;
			card.LocalComment = local;
			card.Notice       = local.Notice;
			card.Side         = local.Side;
			if (placed) {
				card.Line = local.Line;
				if (local.FirstLine && local.Line && *local.FirstLine < *local.Line) {
					card.FirstLine = local.FirstLine;
				}
			} else if (PullRequestComments) {
				// In time order, after the conversation: mine, never sent.
				card.Notice        = tr("On the pull request. Only on this computer.");
				card.TimelineOrder = std::numeric_limits<std::size_t>::max();
			} else {
				// After the placed cards: outdated, or on the whole file.
				card.Outdated = true;
				if (wholeFile) {
					card.Notice = tr("On this whole file, not on a line.");
				}
			}
			card.Posts.push_back(std::move(post));
			Cards.push_back(std::move(card));
		}
		// My unpublished notes, each at its line while it is on this
		// comparison: the editor's draft as the editor holds it, and every
		// other draft as it was saved ([[BPR-1326]]). A reply is written
		// inside its thread instead. [[BPR-1212]]: the editor's draft shows
		// while it is written in the drawer, empty or not.
		const auto noted = [this](const core::review_comment_draft& aDraft, const bool aWriting) {
			return !PullRequestComments && Scope == cards_scope::this_file && CurrentComparison.has_value() && aDraft.Anchor.Comparison == *CurrentComparison
				&& !aDraft.shared() && !aDraft.ReplyToThread.has_value() && (!aDraft.Body.empty() || aWriting);
		};
		auto drafts = std::vector<std::pair<std::string, const core::review_comment_draft*>>{ };
		if (Draft.has_value() && noted(*Draft, writing_draft())) {
			drafts.emplace_back(std::string{ draft_card_id }, &*Draft);
		}
		for (const auto& saved : SavedDrafts) {
			if (noted(saved, false) && (!Draft.has_value() || (saved.Id != Draft->Id && saved.Anchor != Draft->Anchor))) {
				drafts.emplace_back(std::string{ draft_card_id } + ":" + std::to_string(saved.Id.value()), &saved);
			}
		}
		for (const auto& [id, draft] : drafts) {
			auto card  = thread_card{ };
			card.Id    = id;
			card.Kind  = QStringLiteral("Draft");
			card.Draft = true;
			// [[BPR-1212]]. Written in the drawer, the draft is its composer
			// and carries no post.
			const auto writing = writing_draft() && id == draft_card_id;
			card.Writing       = writing;
			// [[BPR-1345]]. Pending in my review, or held by its submission.
			card.Pending = core::pending_in_review(*draft) || core::held_by_review(*draft);
			card.Side    = draft->Anchor.Side;
			card.Line    = draft->Anchor.Line + 1U;
			if (draft->StartLine.has_value()) {
				card.FirstLine = *draft->StartLine + 1U;
			}
			const auto mark = feedback_body_mark_of(draft->Body);
			if (!writing) {
				card.Posts.push_back(card_post{
					.Author       = Viewer,
					.Body         = text(draft->Body),
					.Mine         = true,
					.Label        = mark.Label,
					.Emphasis     = mark.Emphasis,
					.Name         = feedback_post_name(card.Pending ? QStringLiteral("Pending in your review") : QStringLiteral("Your note, not published"), mark),
					.HeaderLength = mark.Label.has_value() ? header_length_of(draft->Body) : 0,
				});
			}
			Cards.push_back(std::move(card));
		}
		// [[BPR-1733]]. My kept suggestions from an earlier head of this file,
		// each at the lines it is carried to, or at its own.
		for (const auto& moved : MovedSuggestions) {
			if (PullRequestComments || Scope != cards_scope::this_file || !CurrentComparison.has_value() || moved.Comparison != *CurrentComparison) {
				continue;
			}
			const auto& draft    = moved.Draft;
			auto        card     = thread_card{ };
			card.Id              = moved_suggestion_identity(draft.Id);
			card.Kind            = QStringLiteral("Draft");
			card.Draft           = true;
			card.MovedSuggestion = true;
			card.Carryable       = moved.Move.Carry.has_value();
			card.Change          = QString::fromStdString(moved.Move.Change);
			card.Notice          = moved_suggestion_notice(moved);
			card.Side            = core::diff_side::right;
			const auto first     = moved.Move.Carry ? moved.Move.Carry->first : draft.StartLine.value_or(draft.Anchor.Line);
			const auto last      = moved.Move.Carry ? moved.Move.Carry->second : draft.Anchor.Line;
			card.Line            = last + 1U;
			if (first < last) {
				card.FirstLine = first + 1U;
			}
			const auto mark = feedback_body_mark_of(draft.Body);
			card.Posts.push_back(card_post{
				.Author       = Viewer,
				.Body         = text(draft.Body),
				.Mine         = true,
				.Label        = mark.Label,
				.Emphasis     = mark.Emphasis,
				.Name         = feedback_post_name(tr("Your suggestion from %1").arg(moved.EarlierHead), mark),
				.HeaderLength = mark.Label.has_value() ? header_length_of(draft.Body) : 0,
			});
			Cards.push_back(std::move(card));
		}
		auto order = std::size_t{ 0U };
		for (auto& card : Cards) {
			card.ProjectionOrder = order++;
		}
		if (!Open.empty() && !card_index(Open).has_value()) {
			set_open({ });
			Picked.clear();
			Replying.clear();
		}
		if (!Hovered.empty() && !card_index(Hovered).has_value()) {
			Hovered.clear();
		}
		// [[BPR-1305]]. Keep cards and their counts current while hidden,
		// but measure their text only when the drawer can present them.
		// Overview's initial snapshot otherwise measures every PR thread.
		GeometryPending = true;
		if (isVisible() || !window()->isVisible()) {
			measure_cards();
		}
		if (LayoutObserver) {
			LayoutObserver();
		}
		setAccessibleDescription(QStringLiteral("%1 threads, %2 posts, %3 new; Up and Down move between them, Return opens one, "
												"Esc closes it, R replies, N goes to the next new thread; Shift+F10 opens its actions")
									 .arg(thread_count())
									 .arg(post_count())
									 .arg(unread_post_count()));
		notify_marks();
	}

	void conversation_cards_view::measure_cards()
	{
		GeometryPending = false;
		for (auto& card : Cards) {
			const auto [left, width] = card_width_for(card);
			card.Rect                = QRect{ left, 0, width, 0 };
			measure_closed(card, width);
		}
		rebuild_open_card();
		place_cards(true);
	}

	void conversation_cards_view::showEvent(QShowEvent* const aEvent)
	{
		QAbstractScrollArea::showEvent(aEvent);
		if (GeometryPending) {
			measure_cards();
			notify_marks();
		}
		sync_pull_request_edge();
	}

	void conversation_cards_view::hideEvent(QHideEvent* const aEvent)
	{
		QAbstractScrollArea::hideEvent(aEvent);
		// The toolbar-owned link follows the availability of its card view.
		PullRequestChip->hide();
	}

	auto conversation_cards_view::card_key(const thread_card& aCard) const -> QString
	{
		auto key = QString::fromStdString(aCard.Id) + QChar{ 0x1f } + aCard.DefectBadge + QChar{ 0x1f }
			+ QString::number(static_cast<int>(aCard.Resolved)) + QString::number(static_cast<int>(aCard.Outdated)) + QString::number(static_cast<int>(aCard.ReplyOnThread)) + QString::number(static_cast<int>(aCard.ReplyRefusal))
			+ QString::number(static_cast<int>(aCard.ResolutionPending)) + QString::number(static_cast<int>(aCard.ResolutionPermitted))

			+ QString::number(static_cast<int>(ResolutionOffered)) + QString::number(static_cast<int>(Feed))
			+ aCard.Excerpt + aCard.Verdict + Viewer + QChar{ 0x1f } + QString::fromStdString(aCard.Id == Open ? Picked : std::string{ }) + QString::number(static_cast<int>(aCard.Writing))
			+ QChar{ 0x1f } + aCard.Notice + QString::number(static_cast<int>(aCard.KeepableAsComment)) + QString::number(static_cast<int>(CommentEditOffered))
			+ QString::number(static_cast<int>(TourOpenOffered && static_cast<bool>(TourOpenDispatch))) + QString::number(static_cast<int>(AddressedThreads.contains(aCard.Id)))
			+ QString::number(static_cast<int>(static_cast<bool>(AskMenuFiller)));
		if (const auto claim = Claims.find(aCard.Id); claim != Claims.end()) {
			key += QChar{ 0x1f } + thread_claim_words(claim->second.Claim) + QString::number(claim->second.Turn) + QString::number(static_cast<int>(claim->second.Then.has_value()))
				+ QString::number(static_cast<int>(claim->second.Now.has_value()));
		}
		for (const auto& post : aCard.Posts) {
			// [[BPR-1775]]. Who wrote it decides Edit, so it is drawn too.
			key += QChar{ 0x1e } + QString::fromStdString(post.Id) + QChar{ 0x1f } + post.Body + QChar{ 0x1f } + post.Author + QString::number(static_cast<int>(post.Mine));
			// RFC-BPR-0127. What Make draft is offered as follows the drafts
			// standing, so a changed offer is drawn again.
			key += QChar{ 0x1f } + post.LocalMakeDraft + QChar{ 0x1f } + post.LocalMakeDraftWhy;
			// [[BPR-1810]]. A neighbouring stop arriving or going changes the
			// plate's chevrons.
			for (const auto& reached : { post.TourPrevious, post.TourNext }) {
				key += QChar{ 0x1f } + (reached.has_value() ? QString::fromStdString(reached->Thread + '\x1f' + reached->Title) : QString{ });
			}
		}
		if (aCard.Local) {
			key += QChar{ 0x1d } + aCard.LocalComment.MakeDraft + QChar{ 0x1f } + aCard.LocalComment.MakeDraftWhy;
		}
		return key;
	}

	auto conversation_cards_view::wanted_cards() const -> std::set<std::string>
	{
		auto wanted = std::set<std::string>{ };
		if (!Open.empty()) {
			wanted.insert(open_key());
		}
		// RFC-BPR-0146, owner amendment of 2026-12-09. In Discuss every
		// thread the expansion opens has its card open too; beside the code
		// one card opens at a time.
		if (Feed) {
			for (const auto& card : Cards) {
				if (!card.Draft && !card.Posts.empty() && core::discuss_thread_open(Expansion, card.Id)) {
					wanted.insert(card.Id);
				}
			}
		}
		return wanted;
	}

	auto conversation_cards_view::open_key() const -> std::string
	{
		// My draft is opened by its fixed name; its card has its own.
		const auto index = card_index(Open);
		return index.has_value() ? Cards[*index].Id : Open;
	}

	void conversation_cards_view::invalidate_cards()
	{
		// Every card is built again, and the old ones deleted, on the next layout.
		for (auto& [id, built] : Built) {
			built->setProperty("threadKey", QString{ });
		}
	}

	auto conversation_cards_view::card_holding(QObject* const aWatched) const -> open_thread_card*
	{
		auto* const widget = qobject_cast<QWidget*>(aWatched);
		for (const auto& [id, built] : Built) {
			if (widget == built || (widget != nullptr && built->isAncestorOf(widget))) {
				return built;
			}
		}
		return nullptr;
	}

	auto conversation_cards_view::build_card(const thread_card& aCard) -> open_thread_card*
	{
		const auto& card  = aCard;
		auto        style = open_card_style{
			.Marks             = MarkTheme,
			.Colours           = note_colours_of(palette(), Accent, Marker, CodeTheme ? CodeTheme->Variant : core::appearance_variant::light),
			.CodeFont          = at_text_zoom(CodeFont, *this),
			.Viewer            = Viewer,
			.ResolutionOffered = ResolutionOffered,
			.Feed              = Feed || PullRequestComments,
			.HasCodeAnchor     = has_code_anchor(card),
			.OnFile            = !card.Path.isEmpty(),
			.Picked            = card.Id == Open ? Picked : std::string{ },
		};
		style.CommentEditOffered = CommentEditOffered;
		style.TourOpenOffered    = TourOpenOffered && static_cast<bool>(TourOpenDispatch);
		style.AddressedOffered   = AddressedThreads.contains(card.Id);
		if (const auto claim = Claims.find(card.Id); claim != Claims.end()) {
			style.Claim       = claim->second;
			style.ClaimAnswer = ClaimAnswerDispatch;
		}
		if (AskMenuFiller && !card.Posts.empty()) {
			style.AskMenu = [filler = AskMenuFiller, thread = QString::fromStdString(card.Id), title = thread_title(card.Id)](QMenu& aMenu) { filler(aMenu, thread, title); };
		}
		style.Colours.CodeBackground = palette().color(QPalette::Active, QPalette::Base);
		style.Colours.CodeInk        = CodeInk;
		style.CodeTheme              = CodeTheme;
		style.PermalinkRepository    = PermalinkRepository;
		if (!card.Path.isEmpty()) {
			style.CodeContext = card.Path.toStdString();
		}
		// [[BPR-1564]]. A published comment on lines shows its suggestions as
		// GitHub does: against the commented lines while the thread is current
		// on the compared file, otherwise the suggested lines alone.
		if (!card.Draft && !card.Path.isEmpty() && card.Line.has_value() && !card.FileLevel) {
			auto shown = markdown_suggestion_presentation{ .Path = card.Path.toStdString() };
			if (!card.Outdated && card.Side.has_value() && SuggestionLocator) {
				const auto first = card.StartLine.value_or(*card.Line);
				if (auto lines = SuggestionLocator(card.Path, *card.Side, first, *card.Line); lines.has_value() && !lines->empty()) {
					shown.Lines = core::markdown_suggestion_context{ .FirstLine = first, .Lines = std::move(*lines) };
				}
			}
			style.Suggestions = std::move(shown);
		}
		auto* const built = new open_thread_card{ card, style, viewport() };
		built->set_field_maximum(field_share());
		if (built->label_controls() != nullptr) {
			bind_reference(*built->label_controls());
		}
		const auto id     = card.Id;
		const auto words  = card.UnsentReply.has_value() && card.Draft && !card.Posts.empty() ? card.Posts.front().Body : QString{ };
		const auto change = card.MovedSuggestion ? card.Change : QString{ };
		built->Action     = [this, id, words, change](const card_action aAction) {
			switch (aAction) {
			case card_action::copy_change:
				// [[BPR-1733]]. The suggestion's lines, as its block holds them.
				if (auto* const clipboard = QGuiApplication::clipboard(); clipboard != nullptr && !change.isEmpty()) {
					clipboard->setText(change);
				}
				if (ActionDispatch) {
					ActionDispatch(card_action::copy_change, id);
				}
				return;
			case card_action::copy_reply:
				// [[BPR-1374]]. The kept reply's words, as written; nothing
				// else changes.
				if (auto* const clipboard = QGuiApplication::clipboard(); clipboard != nullptr && !words.isEmpty()) {
					clipboard->setText(words);
				}
				if (ActionDispatch) {
					ActionDispatch(card_action::copy_reply, id);
				}
				return;
			case card_action::reply:
				if (ActionDispatch) {
					ActionDispatch(card_action::reply, id);
				}
				return;
			case card_action::cancel_reply:
				if (ActionDispatch) {
					ActionDispatch(card_action::cancel_reply, id);
				}
				Replying.clear();
				if (auto* const shown = Built.contains(id) ? Built.at(id) : nullptr; shown != nullptr) {
					shown->set_replying(false);
				}
				setFocus(Qt::OtherFocusReason);
				return;
			case card_action::save_local:
				// RFC-BPR-0127. A Local reply saved from the thread's reply
				// field leaves the field as Send does.
				if (ActionDispatch) {
					ActionDispatch(card_action::save_local, id);
				}
				if (id != draft_card_id && !Replying.empty()) {
					Replying.clear();
					if (auto* const shown = Built.contains(id) ? Built.at(id) : nullptr; shown != nullptr) {
						shown->set_replying(false);
					}
					setFocus(Qt::OtherFocusReason);
				}
				return;
			case card_action::publish_reply:
				if (ActionDispatch) {
					ActionDispatch(card_action::publish_reply, id);
				}
				Replying.clear();
				if (auto* const shown = Built.contains(id) ? Built.at(id) : nullptr; shown != nullptr) {
					shown->set_replying(false);
				}
				setFocus(Qt::OtherFocusReason);
				return;
			case card_action::show_line:
				if (ActionDispatch) {
					ActionDispatch(Feed || PullRequestComments ? card_action::open_in_code : card_action::show_line, id);
				}
				return;
			default:
				if (ActionDispatch) {
					ActionDispatch(aAction, id);
				}
				return;
			}
		};
		built->PostAction = [this](const card_action aAction, const std::string& aPost) {
			if (ActionDispatch) {
				ActionDispatch(aAction, aPost);
			}
		};
		built->Link = [this](const std::string& aPost, const QString& aDestination) {
			if (LinkDispatch) {
				LinkDispatch(aPost, aDestination.toStdString());
			}
		};
		built->CodeRequest = [this](std::vector<application::markdown_code_syntax_request> aRequests) {
			if (CodeDispatch) {
				CodeDispatch(std::move(aRequests));
			}
		};
		built->PermalinkRequest = [this](std::vector<application::markdown_blob_snippet_request> aRequests) {
			if (PermalinkDispatch) {
				PermalinkDispatch(std::move(aRequests));
			}
		};
		built->ImageRequest = [this](const std::string& aPost, std::vector<core::markdown_image_reference> aReferences) {
			if (ImageDispatch) {
				ImageDispatch(aPost, std::move(aReferences));
			}
		};
		built->Reaction = [this](const std::string& aPost, const core::reaction_content aContent) {
			const auto dispatch = ReactionDispatch;
			if (dispatch) {
				dispatch(aPost, aContent);
			}
		};
		built->present_reactions([this](const std::string& aPost) { return reactions_of(aPost); });
		// [[BPR-1775]]. Edit on my own comment, and its editor's gestures.
		built->EditRequested = [this](const std::string& aPost) { static_cast<void>(begin_comment_edit(aPost)); };
		// [[BPR-1806]]. Open in tour on a published tour stop.
		built->TourOpenRequested = [this](const std::string& aPost, const core::published_tour_stop& aStop) {
			const auto dispatch = TourOpenDispatch;
			if (dispatch && TourOpenOffered) {
				dispatch(aPost, aStop);
			}
		};
		// [[BPR-1810]]. Its chevrons step to the neighbouring stops' threads;
		// the card they leave is deleted later, so the press finishes.
		built->TourStepRequested = [this](const bool aForward) { static_cast<void>(step_tour(aForward)); };
		built->EditText          = [this](const std::string& aText) {
			if (CommentEdit.has_value() && !CommentEdit->Saving) {
				CommentEdit->Text = aText;
			}
		};
		built->EditSave   = [this] { save_comment_edit(); };
		built->EditCancel = [this] {
			if (CommentEdit.has_value() && !CommentEdit->Saving) {
				close_comment_edit();
			}
		};
		built->EditNewer = [this] {
			if (!CommentEdit.has_value() || !CommentEdit->Newer.has_value()) {
				return;
			}
			CommentEdit->Original = std::move(*CommentEdit->Newer);
			CommentEdit->Newer.reset();
			CommentEdit->Text   = CommentEdit->Original;
			CommentEdit->Status = QStringLiteral("Editing GitHub's newer text.");
			present_comment_edit();
		};
		built->set_images_shown(ImagesShown);
		built->request_images();

		built->request_code_syntax();
		built->request_permalink_snippets();
		built->ReplyText = [this, id](const QString& aText) {
			if (ReplyTextDispatch) {
				ReplyTextDispatch(id, aText);
			}
		};
		built->bind_enhance(EnhanceDispatch, EnhanceCancel, EnhanceDecided, EnhancePrompts);
		built->DraftText = [this](const QString& aText) {
			if (DraftTextDispatch) {
				DraftTextDispatch(aText);
			}
		};
		built->HeightChanged = [this] {
			// Where the card stood at the scroll now, before it is placed again:
			// the widget's own geometry may still be the last placement's.
			const auto shown  = card_index(Open);
			const auto before = shown.has_value() ? to_viewport(Cards[*shown].Rect) : QRect{ };
			place_cards(true);
			keep_grown_draft(before);
		};
		built->CloseRequested = [this, id, writing = card.Writing] {
			// [[BPR-1212]]. Closing the draft being written keeps it unless it
			// is empty, which the window decides.
			if (writing) {
				if (ActionDispatch) {
					ActionDispatch(card_action::close_draft, std::string{ draft_card_id });
				}
				return;
			}
			close_card(id);
			setFocus(Qt::OtherFocusReason);
		};
		built->MoreRequested         = [this, id](const QPoint aGlobal) { show_thread_menu(id, aGlobal); };
		built->OpenInReviewRequested = [this](const std::string& aPost) {
			const auto dispatch = ActionDispatch;
			if (dispatch) {
				dispatch(card_action::open_in_code, aPost);
			}
		};
		built->ShowInDiscussRequested = [this](const std::string& aPost) {
			const auto dispatch = ActionDispatch;
			if (dispatch) {
				dispatch(card_action::show_in_discuss, aPost);
			}
		};
		// [[BPR-1699]]. A post's Mark all from its author as read.
		built->AuthorUnread = [this](const QString& aLogin) -> std::optional<std::size_t> {
			return ReadStateKnown ? std::optional{ unread_post_count_from(aLogin) } : std::nullopt;
		};
		built->AuthorReadRequested = [this](const QString& aLogin) {
			const auto dispatch = AuthorReadDispatch;
			if (dispatch) {
				dispatch(aLogin.toStdString());
			}
		};
		// [[BPR-1581]]. A card rebuilt while an arrival is marked carries it.
		if (ArrivalAnimation != nullptr && !ArrivalPost.empty()) {
			for (auto* const post : built->posts()) {
				if (post->post().Id == ArrivalPost) {
					post->set_arrival(ArrivalAnimation->currentValue().toReal());
				}
			}
		}
		built->present_reply(Reply);
		if (card.Writing) {
			built->present_draft(Composer);
		}
		// A saved review reply opens as a post. Preserve an active editor
		// across rebuilds and restore other composers from their held text.
		if (Replying == id || (!card.UnsentReplyDraft && Reply.has_value() && Reply->Thread == id && !Reply->Body.trimmed().isEmpty())) {
			Replying = id;
			built->set_replying(true);
		}
		built->installEventFilter(this);
		for (auto* const child : built->findChildren<QWidget*>()) {
			child->installEventFilter(this);
		}
		// RFC-BPR-0036. A caret moved by the keyboard in a post stays in view.
		for (auto* const post : built->posts()) {
			auto* const reader = post->reader();
			connect(reader->rendered_view(), &QTextEdit::cursorPositionChanged, built, [this, view = reader->rendered_view()] {
				if (view->hasFocus()) {
					reveal_reading(QRect{ view->viewport()->mapTo(viewport(), view->cursorRect().topLeft()), view->cursorRect().size() });
				}
			});
			connect(reader->source_view(), &QPlainTextEdit::cursorPositionChanged, built, [this, view = reader->source_view()] {
				if (view->hasFocus()) {
					reveal_reading(QRect{ view->viewport()->mapTo(viewport(), view->cursorRect().topLeft()), view->cursorRect().size() });
				}
			});
		}
		built->installEventFilter(this);
		for (auto* const child : built->findChildren<QWidget*>()) {
			child->installEventFilter(this);
		}
		return built;
	}

	void conversation_cards_view::rebuild_open_card()
	{
		const auto  wanted      = wanted_cards();
		auto* const previous    = OpenCard;
		const auto  hadFocus    = previous != nullptr && previous->isAncestorOf(QApplication::focusWidget());
		const auto  focusedName = hadFocus ? QApplication::focusWidget()->objectName() : QString{ };
		// Every post's text has the same name, so the post is kept too.
		auto focusedPost = QVariant{ };
		for (auto* widget = hadFocus ? QApplication::focusWidget() : nullptr; widget != nullptr && widget != previous; widget = widget->parentWidget()) {
			if (widget->objectName() == QStringLiteral("threadPost")) {
				focusedPost = widget->property("postIdentity");
				break;
			}
		}
		// Cards no longer open go.
		for (auto at = Built.begin(); at != Built.end();) {
			if (!wanted.contains(at->first) || !card_index(at->first).has_value()) {
				at->second->hide();
				at->second->deleteLater();
				at = Built.erase(at);
			} else {
				++at;
			}
		}
		auto rebuiltCurrent = false;
		// Building a card can lay the cards out again (a field it fills tells
		// the window), so each is found by name and copied first.
		auto order = std::vector<std::string>{ };
		for (const auto& card : Cards) {
			if (wanted.contains(card.Id)) {
				order.push_back(card.Id);
			}
		}
		for (const auto& id : order) {
			const auto index = card_index(id);
			if (!index.has_value() || Cards[*index].Id != id) {
				continue;
			}
			const auto card = Cards[*index];
			// An open card keeps its widgets, focus and the reply being typed
			// while its structure stays the same: the mutable details are
			// updated in place.
			const auto key = card_key(card);
			if (const auto found = Built.find(card.Id); found != Built.end() && found->second->property("threadKey").toString() == key) {
				found->second->present_read_state(card);
				found->second->present_support_note(card);
				found->second->present_unsent_reply(card);
				found->second->present_reactions([this](const std::string& aPost) { return reactions_of(aPost); });
				continue;
			}
			auto* const built = build_card(card);
			built->setProperty("threadKey", key);
			built->show();
			if (const auto found = Built.find(card.Id); found != Built.end()) {
				found->second->hide();
				found->second->deleteLater();
				found->second = built;
			} else {
				Built.emplace(card.Id, built);
			}
			rebuiltCurrent = rebuiltCurrent || card.Id == open_key();
		}
		OpenCard = Built.contains(open_key()) ? Built.at(open_key()) : nullptr;
		bind_ask_about();
		present_comment_edit();
		if (!rebuiltCurrent && OpenCard == previous) {
			return;
		}
		if (hadFocus && OpenCard != nullptr) {
			auto* scope = static_cast<QWidget*>(OpenCard);
			if (focusedPost.isValid()) {
				for (auto* const post : OpenCard->posts()) {
					if (post->property("postIdentity") == focusedPost) {
						scope = post;
					}
				}
			}
			auto* target = focusedName.isEmpty() ? nullptr : scope->findChild<QWidget*>(focusedName);
			if (target != nullptr && target->isVisible()) {
				target->setFocus(Qt::OtherFocusReason);
			} else {
				setFocus(Qt::OtherFocusReason);
			}
		}
	}

	void conversation_cards_view::refresh_geometry()
	{
		// Comparison frames move the lines without changing a conversation:
		// keep the forest and its measurements, and place the notes again.
		// Discuss's excerpts follow the comparison, which can arrive later.
		auto changed = false;
		if ((Feed || PullRequestComments) && ExcerptLocator) {
			for (auto& card : Cards) {
				if (card.Draft || !card.Side.has_value() || !card.Line.has_value() || *card.Line == 0U) {
					continue;
				}
				auto excerpt = ExcerptLocator(card.Path, *card.Side, *card.Line).value_or(QString{ });
				if (card.Excerpt != excerpt) {
					card.Excerpt = std::move(excerpt);
					changed      = changed || card.Id == Open;
				}
			}
		}
		if (changed) {
			rebuild_open_card();
		}
		place_cards(changed);
	}

	void conversation_cards_view::place_cards(const bool aForce)
	{
		auto changed = aForce;
		for (auto& card : Cards) {
			const auto wasPlaced = card.Placed;
			const auto targetY   = card.TargetY;
			card.Placed          = false;
			if (aligned() && Locator && card.Side.has_value() && card.Line.has_value() && *card.Line > 0U && !card.Outdated) {
				// A card on several lines aligns with its first line; the edge
				// mark stays on the last, where GitHub anchors it.
				if (const auto y = Locator(*card.Side, thread_first_line(card).value_or(*card.Line)); y.has_value()) {
					card.Placed  = true;
					card.TargetY = *y;
				}
			}
			changed = changed || wasPlaced != card.Placed || (card.Placed && targetY != card.TargetY);
		}
		if (!changed) {
			return;
		}
		// Placed threads in line order, then the rest in file order; Discuss
		// lists everything in file order.
		std::ranges::stable_sort(Cards, [this](const thread_card& aLeft, const thread_card& aRight) {
			// [[BPR-1779]]. In time order, as the core arranged them.
			if (timeline()) {
				return aLeft.TimelineOrder < aRight.TimelineOrder;
			}
			if (!aligned()) {
				return std::tuple{ aLeft.Path, aLeft.Line.value_or(0U), aLeft.ProjectionOrder }
				< std::tuple{ aRight.Path, aRight.Line.value_or(0U), aRight.ProjectionOrder };
			}
			if (aLeft.Placed != aRight.Placed) {
				return aLeft.Placed;
			}
			if (aLeft.Placed) {
				return std::pair{ aLeft.TargetY, aLeft.ProjectionOrder } < std::pair{ aRight.TargetY, aRight.ProjectionOrder };
			}
			return std::tuple{ aLeft.Path, aLeft.Line.value_or(0U), aLeft.ProjectionOrder }
			< std::tuple{ aRight.Path, aRight.Line.value_or(0U), aRight.ProjectionOrder };
		});
		for (auto& card : Cards) {
			const auto [left, width] = card_width_for(card);
			card.Rect.moveLeft(left);
			card.Rect.setWidth(width);
			if (const auto built = Built.find(card.Id); built != Built.end()) {
				card.Rect.setHeight(built->second->heightForWidth(width));
			} else if (const auto* measure = closed_measure_of(card); measure != nullptr) {
				card.Rect.setHeight(measure->Height);
			}
		}
		if (aligned()) {
			// [[BPR-1290]]. Each thread hangs from its line. The open one is
			// pinned exactly at its line; the others pack above and below it
			// without overlapping. With none open, they pack downward.
			const auto placed   = static_cast<std::size_t>(std::ranges::count_if(Cards, &thread_card::Placed));
			auto       tops     = std::vector<int>(Cards.size(), 0);
			const auto target   = [this](const std::size_t aIndex) { return Cards[aIndex].TargetY + note_nudge; };
			const auto packDown = [&](const std::size_t aFrom) {
				for (auto index = aFrom; index < placed; ++index) {
					tops[index] = index == 0U ? target(index)
											  : std::max(target(index), tops[index - 1U] + Cards[index - 1U].Rect.height() + note_gap);
				}
			};
			const auto open = std::ranges::find(Cards.begin(), Cards.begin() + static_cast<std::ptrdiff_t>(placed), Open, &thread_card::Id);
			if (Open.empty() || open == Cards.begin() + static_cast<std::ptrdiff_t>(placed)) {
				packDown(0U);
			} else {
				const auto at = static_cast<std::size_t>(std::distance(Cards.begin(), open));
				tops[at]      = target(at);
				// Owner look v002 ([[BPR-2158]]): "if I scroll until just 5 is
				// visible at the top and then add a comment on line 5 then
				// full pull comment composer isn't shown". A line at the
				// code's top is above the drawer's own top, which starts
				// under its tab and tools rows; the composer being written
				// stays whole in view, its notch still pointing at its line.
				if (Cards[at].Writing) {
					// One taller than the drawer moves up from there as the
					// reader scrolls into it, so its foot (a long Enhance
					// suggestion's Use and Discard) comes into view.
					const auto pin = verticalScrollBar()->value() + note_margin;
					if (DraftReachOf != OpenCard || tops[at] >= pin) {
						DraftReach   = 0;
						DraftReachOf = OpenCard;
					}
					DraftReach = std::clamp(DraftReach, 0, draft_reach_limit(Cards[at].Rect.height()));
					tops[at]   = std::max(tops[at], pin - DraftReach);
				}
				for (auto index = at; index-- > 0U;) {
					tops[index] = std::min(target(index), tops[index + 1U] - note_gap - Cards[index].Rect.height());
				}
				packDown(at + 1U);
			}
			auto bottom = placed == 0U ? 4 : tops[placed - 1U] + Cards[placed - 1U].Rect.height();
			for (auto index = placed; index < Cards.size(); ++index) {
				// Unplaceable threads follow the placed ones.
				tops[index] = bottom + (index == 0U ? 0 : note_gap);
				bottom      = tops[index] + Cards[index].Rect.height();
			}
			auto lowest = 0;
			for (std::size_t index = 0U; index < Cards.size(); ++index) {
				Cards[index].Rect.moveTop(tops[index]);
				lowest = std::max(lowest, Cards[index].Rect.bottom());
			}
			// The notes take only what the code cannot give them: the foot of a
			// thread taller than what is left below its line.
			ContentHeight = lowest + note_margin;
			set_scroll_range();
		} else if (timeline()) {
			place_timeline();
		} else {
			auto bottom   = 4;
			auto lastPath = QString{ };
			auto first    = true;
			for (auto& card : Cards) {
				if (card.Path != lastPath || first) {
					bottom += path_row_height;
					lastPath = card.Path;
				}
				const auto top = bottom + (first ? 0 : note_gap);
				card.Rect.moveTop(top);
				bottom = card.Rect.bottom();
				first  = false;
			}
			ContentHeight = bottom + note_margin;
			set_scroll_range();
		}
		place_open_card();
		sync_edges();
		viewport()->update();
	}

	void conversation_cards_view::set_scroll_range()
	{
		// [[BPR-1740]]. The owner, 2026-10-22: "Much like the code
		// window I want to be able to scroll the comments drawer up until only
		// the last line is visible." The furthest position leaves the last
		// note's last line, and the inset under it, at the top.
		const auto line    = fontMetrics().lineSpacing();
		const auto overrun = std::max(0, ContentHeight - viewport()->height());
		const auto pastEnd = Feed ? 0 : std::max(0, ContentHeight - note_margin - 2 * line);
		verticalScrollBar()->setRange(0, std::max(overrun, pastEnd));
		// Page Down keeps the last two lines of the page in view, so what
		// stood at its foot (a Reply field, a post's last line) is read whole
		// on the next page rather than carried past the top.
		verticalScrollBar()->setPageStep(std::max(line, viewport()->height() - 2 * line));
		verticalScrollBar()->setSingleStep(line);
	}

	auto conversation_cards_view::open_thread_hangs() const -> bool
	{
		const auto open = card_index(Open);
		return !open.has_value() || Cards[*open].Placed;
	}

	void conversation_cards_view::place_open_card()
	{
		// Every open card at its place; the current one's reveals follow.
		for (const auto& [id, built] : Built) {
			const auto index = card_index(id);
			if (!index.has_value()) {
				built->hide();
				continue;
			}
			const auto& card = Cards[*index];
			const auto  rect = to_viewport(card.Rect);
			if (built->geometry() != rect) {
				built->setGeometry(rect);
			}
			built->set_notch(card.Placed ? std::clamp(card.TargetY - card.Rect.top() + 10, 12, std::max(12, card.Rect.height() - 12)) : 17);
			if (!built->isVisible()) {
				built->show();
			}
		}
		if (OpenCard == nullptr || !card_index(Open).has_value()) {
			return;
		}
		// The draft's reveal waits for the drawer and the code to settle:
		// every placement restarts it.
		if (RevealDraft && DraftReveal != nullptr && !MovingNotes) {
			DraftReveal->start();
		}
		// [[BPR-1293]]. A picked post is brought into view once, after the
		// code has settled with the card hanging at its line: every frame of
		// the line's reveal restarts the wait, so the two never pull apart.
		if (RevealPicked && !Picked.empty()) {
			if (PickedReveal == nullptr) {
				PickedReveal = new QTimer{ this };
				PickedReveal->setSingleShot(true);
				PickedReveal->setInterval(120);
				connect(PickedReveal, &QTimer::timeout, this, [this] {
					if (!RevealPicked || OpenCard == nullptr || Picked.empty()) {
						return;
					}
					const auto opened = card_index(Open);
					if (PickedRevealSteps == 0 && opened.has_value() && aligned() && !(Cards[*opened].Placed && Cards[*opened].TargetY >= 0 && Cards[*opened].TargetY < viewport()->height())) {
						return;
					}
					// The code takes a long move in parts: a step that leaves the
					// post outside the view is taken again, while it moves.
					for (auto* const view : OpenCard->posts()) {
						if (view->post().Id != Picked) {
							continue;
						}
						const auto place = QRect{ view->mapTo(viewport(), QPoint{ 0, 0 }), view->size() };
						// Clear of the chips on the top and bottom edges.
						const auto visible = viewport()->rect().adjusted(0, edge_reach + 8, 0, -(edge_reach + 8));
						if (visible.contains(place) || (place.height() > visible.height() && place.top() >= visible.top() && place.top() < visible.bottom())
							|| PickedRevealSteps >= 8 || place.top() == PickedRevealLast) {
							RevealPicked = false;
							return;
						}
						++PickedRevealSteps;
						PickedRevealLast = place.top();
						// The foot of a thread taller than what is left below
						// its line is the notes' own overflow; the code moves
						// only for what the overflow cannot give.
						auto* const bar   = verticalScrollBar();
						const auto  move  = place.bottom() > visible.bottom() ? std::min(place.bottom() - visible.bottom(), place.top() - visible.top())
							: place.top() < visible.top()                     ? place.top() - visible.top()
																			  : 0;
						const auto  taken = std::clamp(bar->value() + move, bar->minimum(), bar->maximum()) - bar->value();
						bar->setValue(bar->value() + taken);
						if (taken != move) {
							reveal_reading(place.translated(0, -taken));
						}
						PickedReveal->start();
						return;
					}
					RevealPicked = false;
				});
			}
			PickedReveal->start();
		}
	}

	void conversation_cards_view::sync_edges()
	{
		sync_pull_request_edge();
		auto above = std::vector<std::size_t>{ };
		auto below = std::vector<std::size_t>{ };
		if (aligned()) {
			const auto height = viewport()->height();
			for (std::size_t index = 0U; index < Cards.size(); ++index) {
				const auto rect = to_viewport(Cards[index].Rect);
				if (rect.bottom() < edge_reach) {
					above.push_back(index);
				} else if (rect.top() > height - edge_reach) {
					below.push_back(index);
				}
			}
			// Nearest first.
			std::ranges::reverse(above);
		}
		const auto colours   = note_colours_of(palette(), Accent, Marker, CodeTheme ? CodeTheme->Variant : core::appearance_variant::light);
		auto       used      = std::size_t{ 0U };
		const auto layoutRow = [&](const std::vector<std::size_t>& aList, const int aY, const bool aDown) {
			if (aList.empty()) {
				return;
			}
			auto       x     = note_margin + 20 + (!aDown && PullRequestChip->isVisible() ? PullRequestChip->width() + 6 : 0);
			const auto right = viewport()->width() - note_margin;
			for (std::size_t shown = 0U; shown <= std::min(chips_each_way, aList.size()); ++shown) {
				const auto more = shown == chips_each_way || shown == aList.size();
				if (more && shown == aList.size()) {
					break;
				}
				if (used == Chips.size()) {
					auto* const chip = new edge_chip{ viewport() };
					connect(chip, &QAbstractButton::clicked, this, [this, chip] {
						const auto id = static_cast<edge_chip*>(chip)->Thread;
						open_thread(id);
						if (ActionDispatch && !Feed) {
							ActionDispatch(card_action::show_line, id);
						}
					});
					chip->installEventFilter(this);
					Chips.push_back(chip);
				}
				auto* const chip = static_cast<edge_chip*>(Chips[used++]);
				chip->Marks      = MarkTheme;
				chip->Colours    = colours;
				chip->More       = more;
				if (more) {
					const auto rest = aList.size() - chips_each_way;
					chip->Thread    = Cards[aList[chips_each_way]].Id;
					chip->Label.reset();
					chip->Draft  = false;
					chip->Unread = false;
					set_if_changed(chip->text(), [chip](const QString& aValue) { chip->setText(aValue); }, QStringLiteral("+%1").arg(rest));
					auto lines = QStringList{ };
					for (auto at = chips_each_way; at < aList.size(); ++at) {
						lines.push_back(QStringLiteral("Line %1").arg(Cards[aList[at]].Line.value_or(0U)));
					}
					set_if_changed(chip->toolTip(), [chip](const QString& aValue) { chip->setToolTip(aValue); }, lines.join(QStringLiteral(", ")));
					set_if_changed(chip->accessibleName(), [chip](const QString& aValue) { chip->setAccessibleName(aValue); }, QStringLiteral("%1 more threads %2").arg(rest).arg(aDown ? QStringLiteral("below") : QStringLiteral("above")));
				} else {
					const auto& card = Cards[aList[shown]];
					chip->Thread     = card.Id;
					chip->Label      = card.Posts.empty() ? std::nullopt : card.Posts.front().Label;
					chip->Emphasis   = card.Posts.empty() ? feedback_mark_emphasis{ } : card.Posts.front().Emphasis;
					chip->Draft      = card.Draft;
					chip->Unread     = card.UnreadCount > 0U;
					set_if_changed(chip->text(), [chip](const QString& aValue) { chip->setText(aValue); }, QString::number(card.Line.value_or(0U)));
					const auto author = card.Posts.empty() ? QString{ } : shown_author(card.Posts.front().Author);
					auto       first  = card.Posts.empty() ? QString{ } : card.Posts.front().Body;
					first.replace(QLatin1Char{ '`' }, QString{ });
					first.replace(QLatin1Char{ '\n' }, QLatin1Char{ ' ' });
					set_if_changed(chip->toolTip(), [chip](const QString& aValue) { chip->setToolTip(aValue); }, QStringLiteral("Line %1, %2: %3").arg(card.Line.value_or(0U)).arg(author, first.size() > 70 ? first.left(70) + QChar{ 0x2026 } : first));
					set_if_changed(chip->accessibleName(), [chip](const QString& aValue) { chip->setAccessibleName(aValue); }, QStringLiteral("Thread on line %1, %2%3%4, %5").arg(card.Line.value_or(0U)).arg(author).arg(card.OutdatedMark ? QStringLiteral(", outdated") : QString{ }).arg(card.UnreadCount > 0U ? QStringLiteral(", %1 new").arg(card.UnreadCount) : QString{ }).arg(aDown ? QStringLiteral("below") : QStringLiteral("above")));
				}
				chip->updateGeometry();
				const auto size = chip->sizeHint();
				if (x + size.width() > right && shown > 0U) {
					chip->hide();
					--used;
					break;
				}
				chip->setGeometry(x, aY, size.width(), chip_height);
				chip->show();
				chip->raise();
				chip->update();
				x += size.width() + 4;
				if (more) {
					break;
				}
			}
		};
		for (auto* const band : { &BandAbove, &BandBelow }) {
			if (*band == nullptr) {
				*band = new edge_fade{ band == &BandBelow, viewport() };
			}
			static_cast<edge_fade*>(*band)->Colours = colours;
			if (Feed) {
				// The fade runs to the ground the notes are on.
				static_cast<edge_fade*>(*band)->Colours.Drawer = colours.Panel;
			}
		}
		BandAbove->setGeometry(0, 0, viewport()->width(), edge_band);
		BandBelow->setGeometry(0, viewport()->height() - edge_band, viewport()->width(), edge_band);
		BandAbove->setVisible(!above.empty());
		BandBelow->setVisible(!below.empty());
		// Over the open thread, under the chips.
		BandAbove->raise();
		BandBelow->raise();
		BandAbove->update();
		BandBelow->update();
		layoutRow(above, (edge_band - chip_height) / 2, false);
		layoutRow(below, viewport()->height() - edge_band + (edge_band - chip_height) / 2, true);
		ChipsShown = used;
		for (auto index = used; index < Chips.size(); ++index) {
			Chips[index]->hide();
		}
	}

	// -------------------------------------------------------------- painting

	void conversation_cards_view::changeEvent(QEvent* const aEvent)
	{
		QAbstractScrollArea::changeEvent(aEvent);
		if (aEvent->type() == QEvent::FontChange || aEvent->type() == QEvent::StyleChange || aEvent->type() == QEvent::PaletteChange) {
			clear_measurements();
			invalidate_cards();
			relayout();
		}
	}

	void conversation_cards_view::paint_closed(QPainter& aPainter, const thread_card& aCard, const bool aHovered, const bool aFocused) const
	{
		const auto  colours = note_colours_of(palette(), Accent, Marker, CodeTheme ? CodeTheme->Variant : core::appearance_variant::light);
		const auto  rect    = to_viewport(aCard.Rect);
		const auto  box     = QRectF{ rect }.adjusted(0.5, 0.5, -0.5, -0.5);
		const auto* measure = closed_measure_of(aCard);
		aPainter.save();
		if (aCard.Resolved && !aHovered && !aFocused) {
			aPainter.setOpacity(0.62);
		}
		const auto frame = aCard.Draft ? std::optional{ draft_frame_of(colours, aCard.Local, aHovered || aFocused, CodeTheme ? CodeTheme->Variant : core::appearance_variant::light) } : std::nullopt;
		if (frame) {
			aPainter.setPen(Qt::NoPen);
			aPainter.setBrush(frame->Ground);
			aPainter.drawRoundedRect(box, 8.0, 8.0);
		}
		if (aFocused || (aHovered && !frame)) {
			// RFC-BPR-0146. On Discuss's page the ground is the panel's own,
			// so a note under the pointer is washed as List's row is; on the
			// drawer's ground it lifts to the panel with a hairline.
			aPainter.setPen(aFocused ? QPen{ colours.Signal, 2.0 } : Feed ? QPen{ Qt::NoPen }
																		  : QPen{ colours.Rule, 1.0 });
			aPainter.setBrush(frame ? QBrush{ Qt::NoBrush } : Feed ? QBrush{ colours.Hover }
																   : QBrush{ colours.Panel });
			aPainter.drawRoundedRect(box, 8.0, 8.0);
		}
		if (frame) {
			// On whole pixels, so each dash is its ink and not a blend of it
			// with the ground; inside the keyboard cursor's ring, so both read.
			const auto inset = aFocused ? 3.0 : 1.0;
			aPainter.setPen(QPen{ frame->Edge, 1.5, Qt::DashLine });
			aPainter.setBrush(Qt::NoBrush);
			aPainter.drawRoundedRect(box.adjusted(inset, inset, -inset, -inset), 8.0 - inset, 8.0 - inset);
		}
		if (aCard.Posts.empty()) {
			aPainter.restore();
			return;
		}
		const auto& root = aCard.Posts.front();
		const auto  rail = rail_rect(aCard);
		paint_feedback_rail(aPainter, rail.right(), rail.top(), rail.bottom(),
							root.Label.has_value() ? MarkTheme.Tints[static_cast<std::size_t>(*root.Label)] : colours.Rule2, root.Emphasis);
		paint_avatar(aPainter, QRectF{ static_cast<qreal>(rect.left() + gut_left), static_cast<qreal>(rect.top() + note_top + 1), avatar_size, avatar_size },
					 root.Author, root.Mine, colours, font());
		if (const auto mark = mark_rect(aCard); !mark.isEmpty()) {
			paint_feedback_mark(aPainter, QRectF{ mark }, *root.Label, root.Emphasis,
								feedback_mark_colours{ .Tint = MarkTheme.Tints[static_cast<std::size_t>(*root.Label)], .Panel = colours.Panel, .Ink = colours.Ink, .Style = MarkTheme.Style });
		}
		const auto bold  = semibold(font());
		const auto small = scaled(font(), 0.92);
		const auto nameH = name_height(font());
		const auto top   = rect.top() + note_top;
		const auto left  = rect.left() + text_left;
		auto       right = rect.right() - note_right;
		// The meta at the right: who replied and how often, what is new, and
		// whether it is resolved; my draft says so instead.
		aPainter.setFont(small);
		const auto smallMetrics = QFontMetrics{ small };
		if (frame) {
			// What it is, in its frame's ink and the name's weight: a draft
			// in the writing blue, pending in my review or not; a Local
			// comment in the quiet ink.
			const auto tag   = draft_tag_rect(aCard);
			const auto words = draft_tag_words(aCard, right - left, QFontMetrics{ semibold(small) });
			aPainter.setFont(semibold(small));
			aPainter.setPen(frame->Ink);
			aPainter.drawText(tag.adjusted(16, 0, 0, 0), Qt::AlignRight | Qt::AlignVCenter, words);
			// RFC-BPR-0127 (owner, Q1): the computer is Local and nothing
			// else; a draft wears its pencil, and no state wears a lock.
			paint_conversation_glyph(aPainter, QRectF{ static_cast<qreal>(tag.left()), top + (nameH - 12) / 2.0, 12.0, 12.0 }, aCard.Local ? conversation_glyph::computer : conversation_glyph::edit, frame->Ink);
			aPainter.setFont(small);
			right = tag.left() - 4;
		} else {
			// [[BPR-1471]], [[BPR-1473]]. The resolved check's slot is kept on
			// every note and the blue count follows it, so the counts line up
			// down the list whatever else a note shows.
			const auto meta = closed_meta(aCard);
			if (!meta.Resolved.isEmpty()) {
				paint_conversation_glyph(aPainter, meta.Resolved, conversation_glyph::resolved, colours.Ok);
			}
			// [[BPR-1374]]. My reply written in this thread and not sent, in
			// the writing blue, at full strength on a resolved note too.
			if (!meta.UnsentReply.isEmpty()) {
				const auto words = QStringLiteral("Draft reply");
				aPainter.save();
				aPainter.setOpacity(1.0);
				aPainter.setPen(colours.SignalInk);
				aPainter.drawText(meta.UnsentReply.adjusted(16.0, 0.0, 1.0, 0.0), Qt::AlignRight | Qt::AlignVCenter, words);
				paint_conversation_glyph(aPainter, QRectF{ meta.UnsentReply.left(), top + (nameH - 12) / 2.0, 12.0, 12.0 }, conversation_glyph::edit, colours.SignalInk);
				aPainter.restore();
			}
			// [[BPR-2493]]. The owner, 2026-12-03: an outdated thread shows a
			// clear Outdated mark on its card. Quiet ink in a hairline
			// outline; on a resolved card it fades with the card.
			if (!meta.Outdated.isEmpty()) {
				const auto pill = meta.Outdated.adjusted(0.5, 0.5, -0.5, -0.5);
				aPainter.save();
				aPainter.setPen(QPen{ colours.Faint, 1.0 });
				aPainter.setBrush(Qt::NoBrush);
				aPainter.drawRoundedRect(pill, pill.height() / 2.0, pill.height() / 2.0);
				aPainter.setPen(colours.Ink2);
				aPainter.drawText(meta.Outdated, Qt::AlignCenter, outdated_mark_words());
				aPainter.restore();
			}
			if (!meta.NewCount.isEmpty()) {
				aPainter.setPen(Qt::NoPen);
				aPainter.setBrush(colours.New);
				aPainter.drawRoundedRect(meta.NewCount, 8.0, 8.0);
				aPainter.setFont(new_count_font(font()));
				aPainter.setPen(colours.OnNew);
				aPainter.drawText(meta.NewCount, Qt::AlignCenter, QString::number(aCard.UnreadCount));
				aPainter.setFont(small);
			}
			right = meta.Replies;
			// RFC-BPR-0128 ([[BPR-2165]]). The agent's claim, in the meta's
			// ordinary ink with the agent glyph in the accent: no height.
			if (const auto claim = Claims.find(aCard.Id); claim != Claims.end()) {
				const auto words = thread_claim_words(claim->second.Claim);
				const auto w     = smallMetrics.horizontalAdvance(words);
				aPainter.save();
				aPainter.setOpacity(1.0);
				aPainter.setPen(colours.Ink);
				aPainter.drawText(QRect{ right - w, top, w + 1, nameH }, Qt::AlignRight | Qt::AlignVCenter, words);
				const auto glyph = QRect{ right - w - 15, top + (nameH - 12) / 2, 12, 12 };
				aPainter.drawPixmap(glyph, agent_glyph(palette()).pixmap(glyph.size()));
				aPainter.restore();
				right -= w + 15 + 8;
			}
			const auto replies = aCard.Posts.size() > 1U ? aCard.Posts.size() - 1U : 0U;
			if (replies > 0U) {
				const auto count = QString::number(replies);
				const auto w     = smallMetrics.horizontalAdvance(count);
				aPainter.setPen(colours.Faint);
				aPainter.drawText(QRect{ right - w, top, w + 1, nameH }, Qt::AlignRight | Qt::AlignVCenter, count);
				right -= w + 3;
				paint_conversation_glyph(aPainter, QRectF{ static_cast<qreal>(right - 12), top + (nameH - 12) / 2.0, 12.0, 12.0 }, conversation_glyph::reply, colours.Faint);
				right -= 12 + 3;
				// Up to three of the people who replied, overlapping.
				auto people = std::vector<const card_post*>{ };
				for (auto post = std::next(aCard.Posts.begin()); post != aCard.Posts.end() && people.size() < 3U; ++post) {
					if (std::ranges::none_of(people, [&post](const card_post* aSeen) { return aSeen->Author == post->Author; })) {
						people.push_back(&*post);
					}
				}
				const auto span = 14 + static_cast<int>(people.size() - 1U) * 9;
				auto       x    = right - span;
				for (const auto* person : people) {
					const auto face = QRectF{ static_cast<qreal>(x), top + (nameH - 14) / 2.0, 14.0, 14.0 };
					// The ring is the ground under the note: the page's in Discuss.
					aPainter.setPen(QPen{ aHovered || aFocused || Feed ? colours.Panel : colours.Drawer, 1.5 });
					aPainter.setBrush(Qt::NoBrush);
					aPainter.drawEllipse(face.adjusted(-0.75, -0.75, 0.75, 0.75));
					paint_avatar(aPainter, face, person->Author, false, colours, font());
					x += 9;
				}
				right -= span + 6;
			}
		}
		aPainter.setFont(bold);
		aPainter.setPen(colours.Ink);
		// [[BPR-1803]]. Mine is named by my login, as anyone's is; a draft
		// says what it is in the meta at the right and its dashed frame.
		const auto who      = shown_author(root.Author);
		const auto shownWho = QFontMetrics{ bold }.elidedText(who, Qt::ElideRight, std::max(0, right - left));
		aPainter.drawText(QRect{ left, top, std::max(0, right - left), nameH }, Qt::AlignLeft | Qt::AlignVCenter, shownWho);
		// Owner look v002 ([[BPR-2158]]): "other comments that are not
		// focused need to show their line numbers". Its line beside its
		// author, as the open card's header names it: the target and the
		// number, in the code's face.
		auto afterName = left + QFontMetrics{ bold }.horizontalAdvance(shownWho) + 8;
		if (aCard.Line.has_value() && *aCard.Line > 0U) {
			const auto words = aCard.FirstLine.has_value() && *aCard.FirstLine < *aCard.Line ? QStringLiteral("%1–%2").arg(*aCard.FirstLine).arg(*aCard.Line)
																							 : QString::number(*aCard.Line);
			auto       mono  = CodeFont;
			mono.setPointSizeF(small.pointSizeF());
			const auto x    = afterName;
			const auto need = 15 + QFontMetrics{ mono }.horizontalAdvance(words);
			if (x + need <= right) {
				aPainter.save();
				paint_conversation_glyph(aPainter, QRectF{ static_cast<qreal>(x), top + (nameH - 11) / 2.0, 11.0, 11.0 }, conversation_glyph::target, colours.Faint);
				aPainter.setFont(mono);
				aPainter.setPen(colours.Ink2);
				aPainter.drawText(QRect{ x + 14, top, need, nameH }, Qt::AlignLeft | Qt::AlignVCenter, words);
				aPainter.restore();
				afterName += need + 8;
			}
		}
		// [[BPR-1806]]. A published tour stop says so beside its author: the
		// tour's route marker, then "Stop 6 of 9".
		if (!aCard.Draft && root.TourStop.has_value()) {
			const auto badge = tour_stop_badge(*root.TourStop, root.TourStopCount);
			const auto x     = afterName;
			const auto room  = right - x - 12;
			if (room > 24) {
				aPainter.save();
				aPainter.setPen(Qt::NoPen);
				aPainter.setBrush(colours.Route);
				aPainter.drawEllipse(QRectF{ static_cast<qreal>(x), top + (nameH - 8) / 2.0, 8.0, 8.0 });
				aPainter.setFont(small);
				aPainter.setPen(colours.Ink2);
				aPainter.drawText(QRect{ x + 12, top, room, nameH }, Qt::AlignLeft | Qt::AlignVCenter, smallMetrics.elidedText(badge, Qt::ElideRight, room));
				aPainter.restore();
			}
		}
		// [[BPR-2171]]. In time order, a review's own comment carries its
		// verdict, and a comment outside a review says when.
		if (!aCard.HeadVerdict.isEmpty() && afterName < right) {
			aPainter.save();
			aPainter.setFont(bold);
			aPainter.setPen(aCard.HeadVerdict == tr("Approved") ? colours.Ok : MarkTheme.Tints[static_cast<std::size_t>(core::feedback_label::issue)]);
			const auto shown = QFontMetrics{ bold }.elidedText(aCard.HeadVerdict, Qt::ElideRight, right - afterName);
			aPainter.drawText(QRect{ afterName, top, right - afterName, nameH }, Qt::AlignLeft | Qt::AlignVCenter, shown);
			afterName += QFontMetrics{ bold }.horizontalAdvance(shown) + 8;
			aPainter.restore();
		}
		if (!aCard.When.isEmpty() && afterName + smallMetrics.horizontalAdvance(aCard.When) <= right) {
			aPainter.save();
			aPainter.setFont(small);
			aPainter.setPen(colours.Faint);
			aPainter.drawText(QRect{ afterName, top, right - afterName, nameH }, Qt::AlignLeft | Qt::AlignVCenter, aCard.When);
			aPainter.restore();
		}
		// [[BPR-1374]]. What became of the thread a reply answers, whole,
		// under the name and above the words.
		auto bodyTop = top + nameH + 1;
		if (!aCard.Verdict.isEmpty()) {
			aPainter.setFont(small);
			aPainter.setPen(aCard.Verdict == tr("Approved") ? colours.Ok : aCard.Verdict == tr("Changes requested") ? MarkTheme.Tints[static_cast<std::size_t>(core::feedback_label::issue)]
																													: colours.Faint);
			aPainter.drawText(QRect{ left, bodyTop, std::max(0, right - left), nameH }, Qt::AlignLeft | Qt::AlignVCenter, aCard.Verdict);
			bodyTop += nameH;
		}
		if (measure != nullptr && measure->NoticeLines > 0) {
			const auto noticeHeight = measure->NoticeLines * notice_line_height(font());
			aPainter.save();
			aPainter.setOpacity(1.0);
			aPainter.setFont(small);
			aPainter.setPen(colours.Ink2);
			aPainter.drawText(QRect{ left, bodyTop, std::max(40, rect.width() - text_left - note_right), noticeHeight }, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextWordWrap, aCard.Notice);
			aPainter.restore();
			bodyTop += noticeHeight;
		}
		if (measure != nullptr && measure->Lines > 0) {
			const auto& preview = preview_for(aCard);
			const auto  wide    = std::max(40, rect.width() - text_left - note_right);
			const auto  reserve = tokens_width(preview.Tokens, font());
			const auto  display = clamp_lines(display_of(root, preview, font(), CodeFont, colours.Hover), preview.Omitted, font(), wide, measure->Lines, reserve);
			auto        layout  = QTextLayout{ display.Text, font() };
			layout.setFormats(display.Formats);
			auto option = QTextOption{ };
			option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
			layout.setTextOption(option);
			layout.beginLayout();
			auto y       = 0.0;
			auto lines   = 0;
			auto lastEnd = 0.0;
			auto lastTop = 0.0;
			for (auto line = layout.createLine(); line.isValid() && lines < measure->Lines; line = layout.createLine()) {
				line.setLineWidth(lines == measure->Lines - 1 ? std::max(40, wide - reserve) : wide);
				line.setPosition(QPointF{ 0.0, y + (body_line_height(font()) - line.height()) / 2.0 });
				lastEnd = line.naturalTextWidth();
				lastTop = y;
				y += body_line_height(font());
				++lines;
			}
			layout.endLayout();
			aPainter.save();
			aPainter.setPen(colours.Ink);
			aPainter.setClipRect(QRect{ left, bodyTop, rect.width() - text_left - note_right + 2, std::max(1, lines) * body_line_height(font()) + 2 }, Qt::IntersectClip);
			layout.draw(&aPainter, QPointF{ static_cast<qreal>(left), static_cast<qreal>(bodyTop) });
			aPainter.restore();
			// [[BPR-2171]]. One quiet word for each kind of block that is not
			// words, after them on the last line.
			if (!preview.Tokens.isEmpty()) {
				const auto tokenFont = token_font(font());
				const auto metrics   = QFontMetrics{ tokenFont };
				auto       x         = left + static_cast<int>(std::ceil(lastEnd)) + (display.Text.isEmpty() ? 0 : token_lead);
				const auto tokenTop  = bodyTop + static_cast<int>(lastTop) + (body_line_height(font()) - token_height) / 2;
				aPainter.save();
				aPainter.setFont(tokenFont);
				for (const auto& token : preview.Tokens) {
					const auto chip = QRectF{ static_cast<qreal>(x) + 0.5, static_cast<qreal>(tokenTop) + 0.5, static_cast<qreal>(metrics.horizontalAdvance(token) + 2 * token_pad) - 1.0, static_cast<qreal>(token_height) - 1.0 };
					aPainter.setPen(QPen{ colours.Rule, 1.0 });
					aPainter.setBrush(Qt::NoBrush);
					aPainter.drawRoundedRect(chip, 3.0, 3.0);
					aPainter.setPen(colours.Faint);
					aPainter.drawText(chip, Qt::AlignCenter, token);
					x += metrics.horizontalAdvance(token) + 2 * token_pad + token_gap;
				}
				aPainter.restore();
			}
		}
		aPainter.restore();
	}

	void conversation_cards_view::paintEvent(QPaintEvent* const aEvent)
	{
		static_cast<void>(aEvent);
		auto painter = QPainter{ viewport() };
		painter.setRenderHint(QPainter::Antialiasing, true);
		const auto colours  = note_colours_of(palette(), Accent, Marker, CodeTheme ? CodeTheme->Variant : core::appearance_variant::light);
		const auto small    = scaled(font(), 0.92);
		auto       lastPath = QString{ };
		auto       first    = true;
		if (timeline()) {
			paint_timeline(painter, viewport()->rect());
		}
		for (const auto& card : Cards) {
			const auto rect = to_viewport(card.Rect);
			if (!aligned() && !timeline() && (card.Path != lastPath || first)) {
				lastPath = card.Path;
				// [[BPR-2171]] ac5: the file's name is on the column's edge,
				// as its threads are (Only this file in Discuss).
				const auto [columnLeft, columnWidth] = column();
				const auto heading                   = QRect{ columnLeft + 4, rect.top() - path_row_height - (first ? 0 : note_gap) + 2, columnWidth - 8, path_row_height };
				if (Feed && !card.Path.isEmpty()) {
					// RFC-BPR-0146. The page's file heading, as List and the
					// whole pull request's cards have it.
					const auto slash = card.Path.lastIndexOf(QLatin1Char{ '/' });
					discuss_page::paint_file_heading(painter, heading, slash < 0 ? card.Path : card.Path.mid(slash + 1), slash < 0 ? QString{ } : card.Path.left(slash + 1), colours, font(), false);
				} else {
					painter.setFont(semibold(small));
					painter.setPen(colours.Faint);
					painter.drawText(heading, Qt::AlignLeft | Qt::AlignVCenter,
									 QFontMetrics{ painter.font() }.elidedText(card.Path.isEmpty() ? QStringLiteral("Pull request") : card.Path, Qt::ElideMiddle, heading.width()));
				}
			}
			first = false;
			if (rect.bottom() < 0 || rect.top() > viewport()->height()) {
				continue;
			}
			if (const auto built = Built.find(card.Id); built != Built.end()) {
				// An open card draws itself; its shadow and the notch that
				// points at its line are drawn here, behind and beside it.
				painter.save();
				painter.setPen(Qt::NoPen);
				for (auto ring = 1; ring <= 4; ++ring) {
					auto shade = QColor{ 0, 0, 0 };
					shade.setAlphaF(static_cast<float>((colours.Dark ? 0.16 : 0.05) / ring));
					painter.setBrush(shade);
					painter.drawRoundedRect(QRectF{ rect }.adjusted(-ring, -ring + 2.0, ring, ring + 3.0), 8.0 + ring, 8.0 + ring);
				}
				if (card.Placed) {
					const auto y     = static_cast<qreal>(rect.top() + built->second->notch());
					auto       notch = QPainterPath{ };
					notch.moveTo(rect.left() - 7.0, y);
					notch.lineTo(rect.left() + 0.5, y - 6.0);
					notch.lineTo(rect.left() + 0.5, y + 6.0);
					notch.closeSubpath();
					// [[BPR-1212]]. Amber is where you read, blue where you write.
					painter.setBrush(card.Writing ? colours.Signal : colours.Route);
					painter.drawPath(notch);
				}
				painter.restore();
				continue;
			}
			const auto focused = HasFocus && card.Id == Current;
			paint_closed(painter, card, card.Id == Hovered, focused);
		}
		// RFC-BPR-0146 ([[BPR-2578]]). A list of my notes alone is not empty.
		if (Cards.empty() && (!timeline() || std::ranges::none_of(TimelineLines, [](const timeline_line& aLine) { return aLine.Kind == timeline_line::kind::note; }))) {
			painter.setFont(font());
			painter.setPen(colours.Faint);
			// In Discuss the words start where the band's chips and the notes
			// do, at the column's edge; elsewhere the column is the whole width.
			const auto [columnLeft, columnWidth] = column();
			// [[BPR-2471]]. Threads you're in says which of its threads the
			// other filters left out, as the core decided.
			const auto mineReason = timeline() ? TimelineSummary.Empty : core::timeline_empty::none;
			const auto mineWords  = mineReason == core::timeline_empty::no_mine ? QStringLiteral("You have not commented in any thread here. Clear filters to show every thread.")
				: mineReason == core::timeline_empty::no_mine_unresolved        ? QStringLiteral("Every thread you're in is resolved. Turn off Hide resolved to show them.")
				: mineReason == core::timeline_empty::no_mine_new               ? QStringLiteral("Nothing new in the threads you're in.")
																				: QStringLiteral("No threads you're in match these filters.");
			painter.drawText(QRect{ columnLeft + 4, note_margin + 4, columnWidth - 8, 60 },
							 Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap,
							 Feed && Filters.RepliesToMe && !Filters.Listed ? QStringLiteral("No new replies to you. Clear filters to show every thread.")
								 : Feed && Filters.Mine && !Filters.Listed  ? mineWords
								 : Filters.UnreadOnly || Filters.UnresolvedOnly || Filters.Listed || Filters.Found || Filters.NotOnAFile
								 ? QStringLiteral("No threads match these filters.")
								 : Scope == cards_scope::this_file ? QStringLiteral("No threads on this file.")
																   : QStringLiteral("No threads on this pull request."));
		}
	}

	void conversation_cards_view::set_label_marks(const feedback_mark_theme& aTheme)
	{
		MarkTheme = aTheme;
		invalidate_cards();
		rebuild_open_card();
		place_cards(true);
		viewport()->update();
	}

	auto conversation_cards_view::label_marks() const noexcept -> const feedback_mark_theme&
	{
		return MarkTheme;
	}

	auto conversation_cards_view::closed_meta(const thread_card& aCard) const -> closed_note_meta
	{
		if (aCard.Draft || aCard.Posts.empty() || aCard.Rect.isEmpty()) {
			return { };
		}
		const auto rect  = to_viewport(aCard.Rect);
		const auto top   = static_cast<qreal>(rect.top() + note_top);
		const auto nameH = name_height(font());
		auto       right = rect.right() - note_right;
		auto       meta  = closed_note_meta{ };
		if (aCard.Resolved) {
			meta.Resolved = QRectF{ static_cast<qreal>(right - resolved_size), top + ((nameH - resolved_size) / 2.0), resolved_size, resolved_size };
		}
		right -= resolved_slot;
		// [[BPR-1473]]. The blue count comes straight after the check's slot,
		// so nothing else on the row moves it.
		if (aCard.UnreadCount > 0U) {
			const auto w  = std::max(16, QFontMetrics{ new_count_font(font()) }.horizontalAdvance(QString::number(aCard.UnreadCount)) + 10);
			meta.NewCount = QRectF{ static_cast<qreal>(right - w), top + ((nameH - 16) / 2.0), static_cast<qreal>(w), 16.0 };
			right -= std::max(w, timeline() ? 22 : 0) + 6;
		} else if (timeline()) {
			// [[BPR-2171]]. In time order the new count keeps its slot, so the
			// replies stand at one place down the column.
			right -= 22 + 6;
		}
		if (aCard.UnsentReply.has_value()) {
			const auto w     = QFontMetrics{ scaled(font(), 0.92) }.horizontalAdvance(QStringLiteral("Draft reply"));
			meta.UnsentReply = QRectF{ static_cast<qreal>(right - w - 16), top, static_cast<qreal>(w + 16), static_cast<qreal>(nameH) };
			right -= w + 16 + 8;
		}
		if (aCard.OutdatedMark) {
			const auto metrics = QFontMetrics{ scaled(font(), 0.92) };
			const auto w       = metrics.horizontalAdvance(outdated_mark_words()) + (2 * outdated_padding);
			const auto h       = std::min(nameH, metrics.height() + 2);
			meta.Outdated      = QRectF{ static_cast<qreal>(right - w), top + ((nameH - h) / 2.0), static_cast<qreal>(w), static_cast<qreal>(h) };
			right -= w + 8;
		}
		meta.Replies = right;
		return meta;
	}

	auto conversation_cards_view::mark_rect(const thread_card& aCard) const -> QRect
	{
		if (aCard.Posts.empty() || !aCard.Posts.front().Label.has_value() || aCard.Rect.isEmpty()) {
			return { };
		}
		const auto rect = to_viewport(aCard.Rect);
		// Centred under the 18 px avatar: one pixel either side at any whole scale.
		return QRect{ rect.left() + gut_left + (avatar_size - mark_size) / 2, rect.top() + note_top + 1 + avatar_size + mark_gap, mark_size, mark_size };
	}

	auto conversation_cards_view::draft_tag_rect(const thread_card& aCard) const -> QRect
	{
		if (!aCard.Draft || aCard.Posts.empty() || aCard.Rect.isEmpty()) {
			return { };
		}
		const auto rect    = to_viewport(aCard.Rect);
		const auto metrics = QFontMetrics{ semibold(scaled(font(), 0.92)) };
		const auto right   = rect.right() - note_right;
		const auto width   = metrics.horizontalAdvance(draft_tag_words(aCard, right - (rect.left() + text_left), metrics));
		return QRect{ right - width - 16, rect.top() + note_top, width + 17, name_height(font()) };
	}

	auto conversation_cards_view::rail_rect(const thread_card& aCard) const -> QRectF
	{
		const auto width = aCard.Posts.empty() ? 2.0 : feedback_rail_width(aCard.Posts.front().Emphasis);
		const auto rect  = to_viewport(aCard.Rect);
		// The rail's right edge stays put, so blocking grows it outward.
		return QRectF{ rect.left() + rail_right - width, static_cast<qreal>(rect.top() + note_top + 3), width,
					   static_cast<qreal>(std::max(0, rect.height() - note_top - note_bottom - 6)) };
	}

	auto conversation_cards_view::viewportEvent(QEvent* const aEvent) -> bool
	{
		if (aEvent->type() == QEvent::ToolTip) {
			const auto* const help  = static_cast<QHelpEvent*>(aEvent);
			const auto        point = help->pos();
			for (const auto& card : Cards) {
				if (card.Id == Open || card.Posts.empty() || !to_viewport(card.Rect).contains(point)) {
					continue;
				}
				// The name sits right below the mark it names ([[BPR-1083]]
				// v004), also when the rail is hovered.
				// [[BPR-2493]]. The Outdated mark says what it means.
				if (const auto outdated = closed_meta(card).Outdated; !outdated.isEmpty() && outdated.contains(QPointF{ point })) {
					show_anchored_tooltip(*viewport(), outdated.toAlignedRect(), outdated_mark_sentence());
					return true;
				}
				const auto mark = mark_rect(card);
				if (mark.contains(point) || rail_rect(card).adjusted(-3.0, 0.0, 3.0, 0.0).contains(QPointF{ point })) {
					show_anchored_tooltip(*viewport(), mark.isEmpty() ? rail_rect(card).toAlignedRect() : mark, card.Posts.front().Name);
					return true;
				}
			}
			hide_anchored_tooltip();
			aEvent->ignore();
			return true;
		}
		if (aEvent->type() == QEvent::Leave) {
			set_hovered({ });
		}
		return QAbstractScrollArea::viewportEvent(aEvent);
	}

	auto conversation_cards_view::field_share() const -> int
	{
		// [[BPR-2273]]. A comment field grows to about 60% of the drawer.
		return viewport()->height() * 3 / 5;
	}

	void conversation_cards_view::resizeEvent(QResizeEvent* const aEvent)
	{
		QAbstractScrollArea::resizeEvent(aEvent);
		for (const auto& [id, built] : Built) {
			built->set_field_maximum(field_share());
		}
		// A new viewport changes wrapping and placement, not the projected
		// cards or their timeline order.
		GeometryPending = true;
		if (isVisible() || !window()->isVisible()) {
			measure_cards();
		}
		if (LayoutObserver) {
			LayoutObserver();
		}
		notify_marks();
		// [[BPR-1740]]. A notice under the drawer takes its height from
		// it: the open thread's focused control stays in view rather than
		// going under the notice, as the Reply field went under a refusal.
		if (aEvent->size().height() < aEvent->oldSize().height() && OpenCard != nullptr) {
			if (auto* const focus = QApplication::focusWidget(); focus != nullptr && OpenCard->isAncestorOf(focus)) {
				reveal_focus(*focus);
			}
		}
	}

	void conversation_cards_view::reveal_focus(QWidget& aWidget)
	{
		auto area = QRect{ aWidget.mapTo(viewport(), QPoint{ 0, 0 }), aWidget.size() };
		if (const auto* const text = qobject_cast<const QTextEdit*>(&aWidget); text != nullptr) {
			area = QRect{ text->viewport()->mapTo(viewport(), text->cursorRect().topLeft()), text->cursorRect().size() };
		} else if (const auto* const source = qobject_cast<const QPlainTextEdit*>(&aWidget); source != nullptr) {
			area = QRect{ source->viewport()->mapTo(viewport(), source->cursorRect().topLeft()), source->cursorRect().size() };
		}
		reveal_reading(area);
	}

	// ------------------------------------------------------------- gestures

	void conversation_cards_view::choose(const std::size_t aCard, const bool aOpen)
	{
		if (aCard >= Cards.size()) {
			return;
		}
		// [[BPR-1374]]. My kept reply opens in place, like a thread, where its
		// words and what can be done with them are; it is not the editor's.
		// [[BPR-1733]]. So does my suggestion from an earlier head.
		// RFC-BPR-0127. So does my Local comment, with Make draft beside it.
		if (Cards[aCard].Draft && (Cards[aCard].UnsentReply.has_value() || Cards[aCard].MovedSuggestion || Cards[aCard].Local)) {
			const auto chosen = Cards[aCard].Id;
			Current           = chosen;
			if (aOpen && Open != chosen) {
				set_open(chosen);
				Picked.clear();
				Replying.clear();
				relayout();
				reveal_opened(chosen);
			}
			viewport()->update();
			return;
		}
		if (Cards[aCard].Draft) {
			// [[BPR-1212]]. Opening my draft makes it editable again, in place.
			// Another line's saved draft ([[BPR-1326]]) is the window's to
			// bring into the editor first, by choosing its line.
			if (aOpen && Cards[aCard].Id == draft_card_id) {
				begin_draft();
			} else if (aOpen && ActionDispatch) {
				const auto id = Cards[aCard].Id;
				ActionDispatch(card_action::edit_draft, id);
			}
			return;
		}
		const auto chosen   = Cards[aCard].Id;
		const auto markRead = aOpen && (PullRequestComments || (Feed && Cards[aCard].UnreadCount > 0U));
		Current             = chosen;
		// [[BPR-1293]]. A pick names its post; any other opening drops it.
		auto picked = std::exchange(PickedNext, std::string{ });
		if (aOpen && (Open != chosen || picked != Picked)) {
			set_open(chosen);
			Picked = std::move(picked);
			if (Replying != chosen) {
				Replying.clear();
			}
			relayout();
			if (Picked.empty()) {
				reveal_opened(chosen);
			}
		}
		if (!aligned()) {
			if (const auto index = card_index(chosen); index.has_value()) {
				ensure_visible(to_viewport(Cards[*index].Rect));
			}
		}
		viewport()->update();
		// [[BPR-1668]]. Opening a new Discuss card uses the same durable read
		// command as its explicit action. Selection and refresh do not open it.
		if (markRead && ActionDispatch) {
			ActionDispatch(card_action::mark_read, chosen);
		}
		if (ThreadDispatch) {
			// [[BPR-1029]]. The dispatch may make another thread current, so it
			// is handed its own copy of the identity rather than a reference
			// into state it can change.
			ThreadDispatch(chosen, aOpen);
		}
	}

	void conversation_cards_view::open_thread(const std::string& aId)
	{
		if (!Feed && !PullRequestComments && std::ranges::any_of(Retained, [&aId](const auto& aNode) { return aNode.Id == aId && aNode.Path.empty() && !aNode.ParentId && !aNode.Deleted && (aNode.Kind == application::github_conversation_kind::issue_comment || aNode.Kind == application::github_conversation_kind::review); })) {
			// [[BPR-1781]]. A comment on the pull request is in its
			// conversation, on Overview; the window takes it there.
			if (PullRequestLinkDispatch) {
				PullRequestLinkDispatch(aId);
			}
			return;
		}
		unfold_for(aId);
		if (const auto index = card_index(aId); index.has_value()) {
			choose(*index, true);
		}
	}

	void conversation_cards_view::unfold_for(const std::string& aId)
	{
		// [[BPR-2171]]. A thread asked for by name (a link, Threads, a key)
		// is never left inside a closed fold: its fold opens.
		if (aId.empty() || card_index(aId).has_value()) {
			return;
		}
		// A post names its thread.
		auto root = aId;
		if (const auto found = RetainedById.find(aId); found != RetainedById.end() && found->second < RetainedRoot.size() && RetainedRoot[found->second] < Retained.size()) {
			root = Retained[RetainedRoot[found->second]].Id;
		}
		if (card_index(root).has_value()) {
			return;
		}
		for (const auto& row : TimelineRows) {
			if (!row.Fold.empty() && !row.Open && std::ranges::find(row.Members, root) != row.Members.end()) {
				Unfolded.insert(row.Fold);
				relayout();
				return;
			}
		}
	}

	void conversation_cards_view::open_thread_at(const std::string& aId, const std::string& aPost)
	{
		unfold_for(aId);
		const auto index = card_index(aId);
		if (!index.has_value()) {
			return;
		}
		const auto& posts = Cards[*index].Posts;
		PickedNext        = std::ranges::any_of(posts, [&aPost](const card_post& aCardPost) { return aCardPost.Id == aPost; }) ? aPost : std::string{ };
		choose(*index, true);
		if (Picked.empty() || OpenCard == nullptr) {
			return;
		}
		// The post is brought into view once the card hangs at its line on
		// screen: the line's own reveal moves the code first.
		RevealPicked      = true;
		PickedRevealSteps = 0;
		PickedRevealLast  = std::numeric_limits<int>::min();
		place_open_card();
	}

	auto conversation_cards_view::picked_post() const noexcept -> const std::string&
	{
		return Picked;
	}

	void conversation_cards_view::mark_arrival()
	{
		if (Picked.empty()) {
			return;
		}
		if (ArrivalAnimation != nullptr) {
			ArrivalAnimation->stop();
			ArrivalAnimation->deleteLater();
		}
		ArrivalPost = Picked;
		// Held, then dissolving to the resting wash: 0.7 s full, 0.65 s out.
		auto* const animation = new QVariantAnimation{ this };
		animation->setDuration(1'350);
		animation->setStartValue(1.0);
		animation->setKeyValueAt(0.52, 1.0);
		animation->setEndValue(0.0);
		const auto apply = [this](const qreal aStrength) {
			if (OpenCard == nullptr) {
				return;
			}
			for (auto* const post : OpenCard->posts()) {
				post->set_arrival(post->post().Id == ArrivalPost ? aStrength : 0.0);
			}
		};
		connect(animation, &QVariantAnimation::valueChanged, this, [apply](const QVariant& aValue) { apply(aValue.toReal()); });
		connect(animation, &QVariantAnimation::finished, this, [this, apply, animation] {
			apply(0.0);
			if (ArrivalAnimation == animation) {
				ArrivalPost.clear();
			}
			animation->deleteLater();
		});
		ArrivalAnimation = animation;
		apply(1.0);
		animation->start();
	}

	auto conversation_cards_view::arrival_post() const -> std::string
	{
		return ArrivalAnimation != nullptr && ArrivalAnimation->state() == QAbstractAnimation::Running ? ArrivalPost : std::string{ };
	}

	auto conversation_cards_view::arrival_strength() const noexcept -> qreal
	{
		return ArrivalAnimation != nullptr && ArrivalAnimation->state() == QAbstractAnimation::Running ? ArrivalAnimation->currentValue().toReal() : 0.0;
	}

	void conversation_cards_view::toggle_thread(const std::string& aId)
	{
		if (!aId.empty() && (Open == aId || Built.contains(aId))) {
			close_card(aId);
		} else {
			open_thread(aId);
		}
	}

	void conversation_cards_view::close_thread()
	{
		if (Open.empty()) {
			return;
		}
		if (const auto index = card_index(Open); index.has_value() && !Cards[*index].Draft) {
			turn_expansion(Open, false);
		}
		set_open({ });
		Picked.clear();
		RevealPicked = false;
		Replying.clear();
		verticalScrollBar()->setValue(Feed ? verticalScrollBar()->value() : 0);
		relayout();
	}

	void conversation_cards_view::begin_reply(const std::string& aThread)
	{
		if (Open != aThread) {
			if (const auto index = card_index(aThread); index.has_value()) {
				set_open(aThread);
				Current = aThread;
				relayout();
			}
		}
		if (OpenCard == nullptr || Open != aThread) {
			return;
		}
		Replying = aThread;
		OpenCard->set_replying(true);
		OpenCard->present_reply(Reply);
		if (auto* const editor = OpenCard->reply_editor(); editor != nullptr) {
			editor->setFocus(Qt::OtherFocusReason);
			place_cards(true);
			ensure_visible(QRect{ editor->mapTo(viewport(), QPoint{ 0, 0 }), editor->size() });
		}
	}

	void conversation_cards_view::present_reply(std::optional<thread_reply_presentation> aReply)
	{
		if (Reply == aReply) {
			return;
		}
		Reply = std::move(aReply);
		if (OpenCard != nullptr) {
			OpenCard->present_reply(Reply);
		}
	}

	void conversation_cards_view::begin_draft()
	{
		if (!writing_draft()) {
			set_open(std::string{ draft_card_id });
			Writing = true;
			Picked.clear();
			Replying.clear();
			relayout();
		}
		if (OpenCard == nullptr || Open != draft_card_id) {
			return;
		}
		OpenCard->present_draft(Composer);
		if (auto* const editor = OpenCard->reply_editor(); editor != nullptr) {
			editor->setFocus(Qt::OtherFocusReason);
			place_cards(true);
			// The owner: "Draft comment on a report barely puts the draft on
			// screen in the comments drawer". The editor alone was brought in,
			// at once, before the finding's words arrived and before the code
			// had moved to the line, so the card grew past the drawer's foot.
			// The whole card is brought in, and again as the drawer settles.
			arm_draft_reveal();
		}
	}

	void conversation_cards_view::end_draft()
	{
		if (!Writing) {
			return;
		}
		Writing = false;
		if (Open == draft_card_id) {
			set_open({ });
		}
		forget_measurements_if([](const std::string& aId) { return aId == draft_card_id; });
		relayout();
	}

	void conversation_cards_view::set_open(std::string aId)
	{
		// The draft is written in the drawer only while its card is open:
		// opening or closing anything else leaves it a closed note with its
		// words, never an empty composer's frame (the owner: "a draft
		// comment sometimes not rendering when I click away from it", and
		// "next comment seems to also break the draft comment").
		Writing = Writing && aId == draft_card_id;
		Open    = std::move(aId);
		// RFC-BPR-0146. A thread opened in Discuss stays open beside the
		// others until it is closed.
		if (!Open.empty()) {
			if (const auto index = card_index(Open); index.has_value() && !Cards[*index].Draft) {
				turn_expansion(Open, true);
			}
		}
	}

	void conversation_cards_view::turn_expansion(const std::string& aId, const bool aOpen)
	{
		if (!Feed) {
			return;
		}
		auto turned = core::turn_discuss_thread(Expansion, aId, aOpen);
		if (turned == Expansion) {
			return;
		}
		Expansion = std::move(turned);
		if (ExpansionObserver) {
			ExpansionObserver();
		}
	}

	void conversation_cards_view::set_expansion(core::discuss_expansion aExpansion)
	{
		if (Expansion == aExpansion) {
			return;
		}
		Expansion = std::move(aExpansion);
		if (Feed && !Open.empty() && !core::discuss_thread_open(Expansion, Open) && card_index(Open).has_value() && !Cards[*card_index(Open)].Draft) {
			// Closed in Tree: its card closes here too, the thread still current.
			set_open({ });
			Picked.clear();
			Replying.clear();
		}
		if (Feed) {
			relayout();
		}
	}

	auto conversation_cards_view::expansion() const noexcept -> const core::discuss_expansion&
	{
		return Expansion;
	}

	void conversation_cards_view::set_expansion_observer(std::function<void()> aObserver)
	{
		ExpansionObserver = std::move(aObserver);
	}

	void conversation_cards_view::expand_all(const bool aOpen)
	{
		Expansion = core::expand_all_discuss(aOpen);
		if (!aOpen && !Open.empty() && !writing_draft()) {
			const auto open = Open;
			set_open({ });
			Picked.clear();
			Replying.clear();
			Current = open;
		}
		relayout();
		if (ExpansionObserver) {
			ExpansionObserver();
		}
	}

	auto conversation_cards_view::expansion_offer() const -> core::discuss_expansion_offer
	{
		auto threads = std::set<std::string>{ };
		for (const auto& card : Cards) {
			if (!card.Draft && !card.Posts.empty()) {
				threads.insert(card.Id);
			}
		}
		return core::offer_discuss_expansion(Expansion, threads);
	}

	auto conversation_cards_view::card_open(const std::string& aId) const -> bool
	{
		return Built.contains(aId);
	}

	auto conversation_cards_view::open_cards() const -> std::vector<std::string>
	{
		auto open = std::vector<std::string>{ };
		for (const auto& card : Cards) {
			if (Built.contains(card.Id)) {
				open.push_back(card.Id);
			}
		}
		return open;
	}

	auto conversation_cards_view::card_widget(const std::string& aId) const -> QWidget*
	{
		const auto found = Built.find(aId);
		return found == Built.end() ? nullptr : found->second;
	}

	void conversation_cards_view::close_card(const std::string& aId)
	{
		if (aId == Open) {
			close_thread();
			return;
		}
		if (!Built.contains(aId)) {
			return;
		}
		turn_expansion(aId, false);
		Current = aId;
		relayout();
	}

	void conversation_cards_view::make_current(const std::size_t aCard)
	{
		// A press in an open card that is not the current one makes it
		// current where it stands: nothing scrolls under the pointer.
		if (aCard >= Cards.size() || Cards[aCard].Id == Open) {
			return;
		}
		const auto chosen   = Cards[aCard].Id;
		const auto markRead = Feed && Cards[aCard].UnreadCount > 0U;
		Current             = chosen;
		set_open(chosen);
		Picked.clear();
		if (Replying != chosen) {
			Replying.clear();
		}
		relayout();
		viewport()->update();
		if (markRead && ActionDispatch) {
			ActionDispatch(card_action::mark_read, chosen);
		}
		if (ThreadDispatch) {
			ThreadDispatch(chosen, true);
		}
	}

	auto conversation_cards_view::writing_draft() const noexcept -> bool
	{
		return Writing && Open == draft_card_id;
	}

	void conversation_cards_view::present_draft(std::optional<draft_composer_presentation> aDraft)
	{
		if (Composer == aDraft) {
			return;
		}
		Composer = std::move(aDraft);
		if (OpenCard != nullptr && Open == draft_card_id) {
			OpenCard->present_draft(Composer);
		}
	}

	void conversation_cards_view::set_draft_text_dispatch(std::function<void(const QString&)> aDispatch)
	{
		DraftTextDispatch = std::move(aDispatch);
	}

	auto conversation_cards_view::draft_editor() const -> QPlainTextEdit*
	{
		return OpenCard != nullptr && writing_draft() ? OpenCard->reply_editor() : nullptr;
	}

	auto conversation_cards_view::draft_identity() -> const std::string&
	{
		static const auto identity = std::string{ draft_card_id };
		return identity;
	}

	void conversation_cards_view::ensure_visible(const QRect& aViewportRect)
	{
		auto* const bar = verticalScrollBar();
		if (aViewportRect.bottom() > viewport()->height()) {
			bar->setValue(bar->value() + aViewportRect.bottom() - viewport()->height() + note_margin);
		} else if (aViewportRect.top() < 0 && !aligned()) {
			bar->setValue(bar->value() + aViewportRect.top() - note_margin);
		}
	}

	void conversation_cards_view::reveal_opened(const std::string& aId)
	{
		// [[BPR-2173]]. The owner, on look v007 of RFC-BPR-0127: with a tall
		// thread open and the drawer scrolled down to the card under it,
		// opening that card closed the tall thread and kept the scroll, so
		// the opened card was cut at the top with empty drawer under it.
		// Beside the code the notes' own scroll moves (never the code's) so
		// the opened card's top is clear of the edge chips, and its foot is
		// in view when the drawer can hold it whole. A card whose line is
		// above the code's top keeps hanging there: the scroll stops at 0.
		const auto index = card_index(aId);
		if (!aligned() || !index.has_value()) {
			return;
		}
		// A card whose line is off the code's view is reached by the code
		// moving to the line (a chip, Next new), not by the notes.
		if (const auto& card = Cards[*index]; card.Placed && (card.TargetY < 0 || card.TargetY >= viewport()->height())) {
			return;
		}
		auto* const bar = verticalScrollBar();
		// First no further than the notes' end needs: the scroll past it
		// ([[BPR-1740]]) is the reader's to take, not what an opening leaves.
		const auto overrun = std::max(0, ContentHeight - viewport()->height());
		const auto from    = std::min(bar->value(), overrun);
		const auto rect    = Cards[*index].Rect.translated(0, -from);
		const auto clear   = edge_reach + note_gap;
		auto       move    = 0;
		if (rect.bottom() > viewport()->height() - note_margin) {
			move = rect.bottom() - (viewport()->height() - note_margin);
		}
		if (rect.top() - move < clear) {
			move = rect.top() - clear;
		}
		const auto value = std::clamp(from + move, bar->minimum(), bar->maximum());
		if (value != bar->value()) {
			bar->setValue(value);
		}
	}

	void conversation_cards_view::reveal_reading(const QRect& aViewportRect)
	{
		const auto room    = fontMetrics().lineSpacing();
		const auto visible = viewport()->rect().adjusted(0, room, 0, -room);
		auto       move    = 0;
		if (aViewportRect.bottom() > visible.bottom()) {
			move = aViewportRect.bottom() - visible.bottom();
		}
		if (aViewportRect.top() - move < visible.top()) {
			move = aViewportRect.top() - visible.top();
		}
		move_notes(move);
	}

	void conversation_cards_view::move_notes(const int aMove)
	{
		if (aMove == 0) {
			return;
		}
		auto* const bar = verticalScrollBar();
		if (!aligned()) {
			bar->setValue(bar->value() + aMove);
			return;
		}
		const auto moving = MovingNotes;
		MovingNotes       = true;
		// The drawer follows the code: move it as a wheel over the notes does.
		const auto centre = QPointF{ viewport()->rect().center() };
		const auto before = OpenCard != nullptr ? OpenCard->y() : 0;
		auto       wheel  = QWheelEvent{ centre, viewport()->mapToGlobal(centre), QPoint{ 0, -aMove }, QPoint{ 0, -aMove }, Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false };
		wheelEvent(&wheel);
		// [[BPR-1740]]. What the code could not take, near the end of a
		// short file, the notes' own overflow does: focus on the Reply field
		// of a thread taller than the drawer left the field out of view.
		const auto moved = OpenCard != nullptr ? before - OpenCard->y() : 0;
		if (const auto rest = aMove - moved; rest != 0 && (rest > 0) == (aMove > 0)) {
			bar->setValue(bar->value() + rest);
		}
		MovingNotes = moving;
	}

	auto conversation_cards_view::view_band() const -> card_view_band
	{
		// Clear of the chips on the top and bottom edges, as a picked post is.
		const auto height = viewport()->height();
		return { .Top = edge_reach + 8, .Bottom = height - (edge_reach + 8), .Rest = height / 3 };
	}

	void conversation_cards_view::reveal_open_card()
	{
		if (OpenCard == nullptr) {
			return;
		}
		if (Feed) {
			// RFC-BPR-0146 ([[BPR-2576]]). Discuss, arriving from List with a
			// thread open under its row: List showed the thread from its
			// top, so Cards does. A card cut at either edge is moved to
			// start at the top of the page; one in view whole stays.
			const auto place = OpenCard->geometry();
			const auto band  = view_band();
			if (place.top() < band.Top || place.bottom() + 1 > viewport()->height()) {
				verticalScrollBar()->setValue(verticalScrollBar()->value() + place.top() - band.Top);
			}
			return;
		}
		if (!aligned()) {
			return;
		}
		arm_draft_reveal(true);
	}

	void conversation_cards_view::arm_draft_reveal(const bool aAnyCard)
	{
		RevealAnyCard = aAnyCard;
		if (DraftReveal == nullptr) {
			DraftReveal = new QTimer{ this };
			DraftReveal->setSingleShot(true);
			DraftReveal->setInterval(120);
			connect(DraftReveal, &QTimer::timeout, this, [this] { step_draft_reveal(true); });
		}
		RevealDraft      = true;
		DraftRevealSteps = 0;
		DraftRevealClock.start();
		if (auto* const editor = OpenCard != nullptr ? OpenCard->reply_editor() : nullptr; editor != nullptr && editor->findChild<QObject*>(QStringLiteral("draftEditorWatch"), Qt::FindDirectChildrenOnly) == nullptr) {
			auto* const watch = new draft_editor_watch{ [this] { RevealDraft = false; }, [this] { DraftTyped.start(); }, editor };
			editor->installEventFilter(watch);
			editor->viewport()->installEventFilter(watch);
		}
		step_draft_reveal(false);
		DraftReveal->start();
	}

	void conversation_cards_view::step_draft_reveal(const bool aSettled)
	{
		// Bounded: the code's move to the line arrives within it; after it,
		// or once the card has settled whole, only the reader moves the notes.
		constexpr auto settling = 1'500;
		if (!RevealDraft || !(writing_draft() || RevealAnyCard) || OpenCard == nullptr || DraftRevealSteps >= 8 || DraftRevealClock.elapsed() > settling) {
			RevealDraft = false;
			return;
		}
		const auto place = OpenCard->geometry();
		const auto move  = whole_card_move(place.top(), place.height(), view_band());
		if (move == 0 && aSettled) {
			RevealDraft = false;
			return;
		}
		if (move != 0) {
			++DraftRevealSteps;
			move_notes(move);
		}
		// A long move of the code is taken in frames: the next placement
		// restarts the wait, and the card is measured again once it is still.
		DraftReveal->start();
	}

	void conversation_cards_view::keep_grown_draft(const QRect& aBefore)
	{
		// While the reveal still waits for the drawer to settle, it is the
		// reveal's to place the card. Only writing grows it into view: words
		// presented to it (a draft read back, a longer one shown) do not
		// move the drawer under the reader.
		constexpr auto typing = 1'000;
		if (RevealDraft || OpenCard == nullptr || !writing_draft() || !DraftTyped.isValid() || DraftTyped.elapsed() > typing) {
			return;
		}
		// Scrolled away from by the reader, it is left where they put it.
		const auto band = view_band();
		if (aBefore.isEmpty() || aBefore.top() < band.Top || aBefore.bottom() + 1 > band.Bottom) {
			return;
		}
		if (OpenCard->geometry().height() <= aBefore.height()) {
			return;
		}
		// The notes' own scroll takes it, as the editor's reveal always did
		// ([[BPR-1740]]): the code is the reader's, and stays where it is.
		const auto place = OpenCard->geometry();
		if (const auto move = grown_card_move(place.top(), place.height(), band); move != 0) {
			verticalScrollBar()->setValue(verticalScrollBar()->value() + move);
		}
	}

	auto conversation_cards_view::draft_reach_limit(const int aHeight) const -> int
	{
		return std::max(0, aHeight + (2 * note_margin) - viewport()->height());
	}

	auto conversation_cards_view::reach_into_draft(const int aDelta) -> bool
	{
		const auto index = card_index(Open);
		if (aDelta == 0 || OpenCard == nullptr || !aligned() || !index.has_value() || !Cards[*index].Writing || !Cards[*index].Placed) {
			return false;
		}
		// Only while it is held under its line, above the drawer's top: hanging
		// at its line, it moves with the code.
		const auto& card = Cards[*index];
		if (card.Rect.top() <= card.TargetY + note_nudge) {
			return false;
		}
		const auto reach = std::clamp(DraftReach - aDelta, 0, draft_reach_limit(card.Rect.height()));
		if (reach == DraftReach) {
			return false;
		}
		DraftReach   = reach;
		DraftReachOf = OpenCard;
		place_cards(true);
		return true;
	}

	auto conversation_cards_view::focusNextPrevChild(const bool aNext) -> bool
	{
		if (aNext && hasFocus() && OpenCard != nullptr && OpenCard->isVisible()) {
			if (auto* const entry = OpenCard->reading_entry(); entry != nullptr) {
				entry->setFocus(Qt::TabFocusReason);
				return true;
			}
		}
		return QAbstractScrollArea::focusNextPrevChild(aNext);
	}

	void conversation_cards_view::set_hovered(const std::string& aId)
	{
		if (Hovered == aId) {
			return;
		}
		Hovered = aId;
		viewport()->update();
		notify_marks();
	}

	void conversation_cards_view::notify_marks()
	{
		if (MarksObserver) {
			MarksObserver();
		}
	}

	void conversation_cards_view::step_new(const int aDirection)
	{
		auto unread = std::vector<const thread_card*>{ };
		for (const auto& card : Cards) {
			if (!card.Draft && card.UnreadCount > 0U) {
				unread.push_back(&card);
			}
		}
		if (unread.empty()) {
			show_anchored_tooltip(*viewport(), QRect{ note_margin, 0, viewport()->width() - 2 * note_margin, 4 }, QStringLiteral("Nothing new in this file."), anchored_tooltip_hold::focus);
			return;
		}
		std::ranges::stable_sort(unread, [](const thread_card* aLeft, const thread_card* aRight) {
			return std::pair{ aLeft->Line.value_or(0U), aLeft->ProjectionOrder } < std::pair{ aRight->Line.value_or(0U), aRight->ProjectionOrder };
		});
		const auto  from = card_index(Open.empty() ? Current : Open);
		const auto  line = from.has_value() ? Cards[*from].Line.value_or(0U) : 0U;
		const auto* next = aDirection > 0 ? unread.front() : unread.back();
		if (aDirection > 0) {
			if (const auto found = std::ranges::find_if(unread, [line](const thread_card* aCard) { return aCard->Line.value_or(0U) > line; }); found != unread.end()) {
				next = *found;
			}
		} else {
			for (auto at = unread.rbegin(); at != unread.rend(); ++at) {
				if ((*at)->Line.value_or(0U) < line) {
					next = *at;
					break;
				}
			}
		}
		const auto id = next->Id;
		open_thread(id);
		if (ActionDispatch && !Feed) {
			ActionDispatch(card_action::show_line, id);
		}
	}

	void conversation_cards_view::mousePressEvent(QMouseEvent* const aEvent)
	{
		RevealDraft = false;
		if (aEvent->button() != Qt::LeftButton) {
			QAbstractScrollArea::mousePressEvent(aEvent);
			return;
		}
		// [[BPR-1779]]. A thread's path and line, in time order, opens it in
		// Review, as its Open in Review does.
		if (const auto* const path = timeline_path_at(aEvent->position().toPoint()); path != nullptr) {
			// [[BPR-2171]]. A bots row, and a file row's resolved count, open
			// and close their fold; the file's name opens it in Review.
			const auto rect = to_viewport(path->Rect);
			// RFC-BPR-0146 ([[BPR-2578]]). A note, or the file row only notes
			// stand under, goes where the note's Tree row goes.
			if (path->Kind == timeline_line::kind::note || std::ranges::contains(DiscussNotes, path->Id, &discuss_note::Id)) {
				const auto id = path->Id;
				if (NoteDispatch) {
					NoteDispatch(id);
				}
				aEvent->accept();
				return;
			}
			if (!path->Fold.empty() && (path->Kind == timeline_line::kind::bots || aEvent->position().x() >= rect.right() - 120)) {
				const auto fold = path->Fold;
				toggle_fold(fold);
				aEvent->accept();
				return;
			}
			if (path->Kind == timeline_line::kind::path && ActionDispatch) {
				const auto id = path->Id;
				ActionDispatch(card_action::open_in_code, id);
			}
			aEvent->accept();
			return;
		}
		const auto hit = hit_test(aEvent->position().toPoint());
		if (!hit.has_value()) {
			QAbstractScrollArea::mousePressEvent(aEvent);
			return;
		}
		setFocus(Qt::MouseFocusReason);
		choose(*hit, true);
		aEvent->accept();
	}

	void conversation_cards_view::mouseMoveEvent(QMouseEvent* const aEvent)
	{
		const auto hit    = hit_test(aEvent->position().toPoint());
		const auto closed = hit.has_value() && !Built.contains(Cards[*hit].Id);
		set_hovered(closed ? Cards[*hit].Id : std::string{ });
		const auto* const path = timeline_path_at(aEvent->position().toPoint());
		viewport()->setCursor(closed || path != nullptr ? Qt::PointingHandCursor : Qt::ArrowCursor);
		if (const auto id = path != nullptr ? path->Id : std::string{ }; id != HoveredPath) {
			HoveredPath = id;
			viewport()->update();
		}
		QAbstractScrollArea::mouseMoveEvent(aEvent);
	}

	void conversation_cards_view::wheelEvent(QWheelEvent* const aEvent)
	{
		if (!MovingNotes) {
			RevealDraft = false;
		}
		if (!aligned()) {
			QAbstractScrollArea::wheelEvent(aEvent);
			return;
		}
		// [[BPR-1290]]. The drawer moves with the code: a wheel over the notes
		// scrolls the code, and only what the code cannot take scrolls the
		// notes' own overflow.
		auto* const bar   = verticalScrollBar();
		const auto  delta = !aEvent->pixelDelta().isNull() ? aEvent->pixelDelta().y() : aEvent->angleDelta().y() / 8 * 3;
		if (!open_thread_hangs()) {
			// [[BPR-1740]]. An open thread with no line to hang from (an
			// outdated one opens among its file's unplaced threads,
			// [[BPR-1581]]) does not move with the code, so the notes take the
			// wheel first and the code only what they cannot. The code took
			// every step of a long file, and the thread never moved.
			const auto before = bar->value();
			bar->setValue(before - delta);
			if (bar->value() == before && ScrollForward) {
				static_cast<void>(ScrollForward(*aEvent));
			}
			aEvent->accept();
			return;
		}
		if (reach_into_draft(delta)) {
			aEvent->accept();
			return;
		}
		if (delta > 0 && bar->value() > bar->minimum()) {
			bar->setValue(bar->value() - delta);
			aEvent->accept();
			return;
		}
		if (ScrollForward && ScrollForward(*aEvent)) {
			aEvent->accept();
			return;
		}
		if (delta < 0) {
			bar->setValue(bar->value() - delta);
		}
		aEvent->accept();
	}

	void conversation_cards_view::focusInEvent(QFocusEvent* const aEvent)
	{
		QAbstractScrollArea::focusInEvent(aEvent);
		HasFocus = true;
		if (Current.empty() || !card_index(Current).has_value()) {
			const auto first = std::ranges::find_if(Cards, [](const thread_card& aCard) { return !aCard.Draft; });
			if (first != Cards.end()) {
				Current = first->Id;
			}
		}
		viewport()->update();
	}

	void conversation_cards_view::focusOutEvent(QFocusEvent* const aEvent)
	{
		QAbstractScrollArea::focusOutEvent(aEvent);
		HasFocus = false;
		viewport()->update();
	}

	namespace {
		/// \brief [[BPR-2158]] correction. The thread keys the notes read ahead of any
		/// window shortcut: N and Shift+N, which the window binds to a Local
		/// comment (RFC-BPR-0127).
		[[nodiscard]] auto thread_key_ahead_of_shortcuts(const QKeyEvent& aEvent) -> bool
		{
			return aEvent.key() == Qt::Key_N && !aEvent.modifiers().testAnyFlags(Qt::ControlModifier | Qt::MetaModifier | Qt::AltModifier);
		}

		/// \brief Whether `aWidget` is a field a letter types into.
		[[nodiscard]] auto takes_typing(const QObject* const aWidget) -> bool
		{
			if (const auto* const plain = qobject_cast<const QPlainTextEdit*>(aWidget)) {
				return !plain->isReadOnly();
			}
			if (const auto* const rich = qobject_cast<const QTextEdit*>(aWidget)) {
				return !rich->isReadOnly();
			}
			if (const auto* const line = qobject_cast<const QLineEdit*>(aWidget)) {
				return !line->isReadOnly();
			}
			return false;
		}
	} // namespace

	auto conversation_cards_view::event(QEvent* const aEvent) -> bool
	{
		if (aEvent->type() == QEvent::ShortcutOverride && thread_key_ahead_of_shortcuts(*static_cast<QKeyEvent*>(aEvent))) {
			aEvent->accept();
			return true;
		}
		return QAbstractScrollArea::event(aEvent);
	}

	auto conversation_cards_view::handle_thread_key(QKeyEvent& aEvent, const bool aTyping) -> bool
	{
		const auto plain = !aEvent.modifiers().testAnyFlags(Qt::ControlModifier | Qt::MetaModifier | Qt::AltModifier);
		if (aTyping) {
			return false;
		}
		switch (aEvent.key()) {
		case Qt::Key_Escape:
			if (writing_draft()) {
				if (ActionDispatch) {
					ActionDispatch(card_action::close_draft, std::string{ draft_card_id });
				}
				return true;
			}
			if (!Open.empty()) {
				const auto open = Open;
				close_thread();
				Current = open;
				setFocus(Qt::OtherFocusReason);
				viewport()->update();
				return true;
			}
			return false;
		case Qt::Key_R:
			if (plain && !aEvent.modifiers().testFlag(Qt::ShiftModifier) && !Open.empty() && !Open.starts_with(draft_card_id) && ActionDispatch) {
				const auto open = Open;
				ActionDispatch(card_action::reply, open);
				return true;
			}
			return false;
		case Qt::Key_N:
			if (plain) {
				step_new(aEvent.modifiers().testFlag(Qt::ShiftModifier) ? -1 : 1);
				return true;
			}
			return false;
		default:
			return false;
		}
	}

	auto conversation_cards_view::step_post_cursor(const QKeyEvent& aEvent, const std::vector<std::size_t>& aThreads) -> bool
	{
		// Owner, 2026-12-09: "Arrow keys in cards view seem to only navigate
		// between threads. I dont think I can navigate within an expanded
		// thread at all." In Discuss the arrows walk post by post through
		// the open thread and card by card past it, as Tree's keys do; the
		// core decides where each key lands.
		auto key = core::discuss_cursor_key::down;
		switch (aEvent.key()) {
		case Qt::Key_Up:
			key = core::discuss_cursor_key::up;
			break;
		case Qt::Key_Down:
			key = core::discuss_cursor_key::down;
			break;
		case Qt::Key_Left:
			key = core::discuss_cursor_key::left;
			break;
		case Qt::Key_Right:
			key = core::discuss_cursor_key::right;
			break;
		case Qt::Key_Space:
			// Owner, 2026-12-09: "I would expect space twice to toggle open
			// and close". The cursor's card, every time.
			key = core::discuss_cursor_key::toggle;
			break;
		default:
			return false;
		}
		auto lines = std::vector<core::discuss_cursor_line>{ };
		auto ids   = std::vector<std::string>{ };
		auto at    = std::optional<std::size_t>{ };
		for (std::size_t place = 0U; place < aThreads.size(); ++place) {
			const auto& card  = Cards[aThreads[place]];
			const auto  built = Built.find(card.Id);
			if (built != Built.end()) {
				// Every open card's posts are lines, the current one's and the rest.
				const auto views = built->second->posts();
				for (std::size_t index = 0U; index < views.size(); ++index) {
					// A post folded under its rail is not a line.
					if (views[index]->isHidden()) {
						continue;
					}
					const auto& post  = views[index]->post();
					const auto  first = index == 0U;
					auto        line  = core::discuss_cursor_line{ .Thread = place, .Post = index, .Open = first, .Replies = first && views.size() > 1U };
					if (!first) {
						const auto parent = std::ranges::find_if(views, [&post](const thread_post_view* aView) { return aView->post().Id == post.ParentId; });
						line.Parent       = parent == views.end() ? std::size_t{ 0U } : static_cast<std::size_t>(parent - views.begin());
					}
					if ((card.Id == Open && post.Id == Picked) || ((card.Id != Open || Picked.empty()) && first && card.Id == Current)) {
						at = lines.size();
					}
					lines.push_back(line);
					ids.push_back(post.Id);
				}
				continue;
			}
			if (card.Id == Current) {
				at = lines.size();
			}
			lines.push_back(core::discuss_cursor_line{ .Thread = place, .Post = 0U, .Open = false, .Replies = card.Posts.size() > 1U });
			ids.push_back(card.Posts.empty() ? card.Id : card.Posts.front().Id);
		}
		const auto step = core::step_discuss_cursor(lines, at, key);
		if (!step.Line.has_value()) {
			return false;
		}
		const auto& line  = lines[*step.Line];
		const auto  index = aThreads[line.Thread];
		if (step.Close) {
			const auto closing = Cards[index].Id;
			close_card(closing);
			Current = closing;
			setFocus(Qt::OtherFocusReason);
			viewport()->update();
			if (const auto shown = card_index(closing); shown.has_value() && !aligned()) {
				ensure_visible(to_viewport(Cards[*shown].Rect));
			}
			return true;
		}
		if (step.Open) {
			choose(index, true);
			return true;
		}
		if (step.Line == at) {
			return true;
		}
		if (Built.contains(Cards[index].Id)) {
			// A post of the open thread: picked, and brought into view.
			open_thread_at(Cards[index].Id, ids[*step.Line]);
			return true;
		}
		choose(index, false);
		return true;
	}

	void conversation_cards_view::keyPressEvent(QKeyEvent* const aEvent)
	{
		if (aEvent->key() == Qt::Key_Menu || (aEvent->key() == Qt::Key_F10 && aEvent->modifiers().testFlag(Qt::ShiftModifier))) {
			show_thread_menu(Current);
			aEvent->accept();
			return;
		}
		if (handle_thread_key(*aEvent, false)) {
			aEvent->accept();
			return;
		}
		auto threads = std::vector<std::size_t>{ };
		for (std::size_t index = 0U; index < Cards.size(); ++index) {
			if (!Cards[index].Draft) {
				threads.push_back(index);
			}
		}
		const auto position = std::ranges::find_if(threads, [this](const std::size_t aIndex) {
			return Cards[aIndex].Id == Current;
		});
		if (Feed && aEvent->modifiers() == Qt::NoModifier && step_post_cursor(*aEvent, threads)) {
			aEvent->accept();
			return;
		}
		switch (aEvent->key()) {
		case Qt::Key_Down:
			if (!threads.empty()) {
				choose(position == threads.end() || std::next(position) == threads.end() ? threads.front() : *std::next(position), false);
			}
			aEvent->accept();
			return;
		case Qt::Key_Up:
			if (!threads.empty()) {
				choose(position == threads.end() || position == threads.begin() ? threads.back() : *std::prev(position), false);
			}
			aEvent->accept();
			return;
		case Qt::Key_Return:
		case Qt::Key_Enter:
		case Qt::Key_Space:
			if (position != threads.end()) {
				choose(*position, true);
			}
			aEvent->accept();
			return;
		default:
			break;
		}
		// [[BPR-1740]]. Home and End, and the platform's document start
		// and end, go to the notes' top and their end, as in the code panes.
		const auto edge = document_edge_for(*aEvent);
		const auto home = edge == document_edge::start || (aEvent->key() == Qt::Key_Home && aEvent->modifiers() == Qt::NoModifier);
		const auto end  = edge == document_edge::end || (aEvent->key() == Qt::Key_End && aEvent->modifiers() == Qt::NoModifier);
		if (home || end) {
			verticalScrollBar()->triggerAction(home ? QAbstractSlider::SliderToMinimum : QAbstractSlider::SliderToMaximum);
			aEvent->accept();
			return;
		}
		QAbstractScrollArea::keyPressEvent(aEvent);
	}

	auto conversation_cards_view::eventFilter(QObject* const aWatched, QEvent* const aEvent) -> bool
	{
		// RFC-BPR-0146, owner amendment of 2026-12-09. A press in an open
		// card that is not the current one makes it current; the press goes on.
		if (aEvent->type() == QEvent::MouseButtonPress && Built.size() > 1U) {
			if (auto* const holder = card_holding(aWatched); holder != nullptr && holder != OpenCard) {
				if (const auto index = card_index(holder->id()); index.has_value()) {
					make_current(*index);
				}
			}
		}
		// Owner, 2026-12-09: Space toggles the card it is pressed in, and the
		// arrows walk the posts, wherever in the card the keyboard is but a
		// field being written or a button.
		if (aEvent->type() == QEvent::KeyPress && Feed && card_holding(aWatched) != nullptr) {
			auto&      key   = *static_cast<QKeyEvent*>(aEvent);
			const auto plain = key.modifiers() == Qt::NoModifier || key.modifiers() == Qt::KeypadModifier;
			const auto arrow = key.key() == Qt::Key_Left || key.key() == Qt::Key_Right;
			// A button keeps Space: it presses the button, as everywhere.
			const auto space = key.key() == Qt::Key_Space && qobject_cast<const QAbstractButton*>(aWatched) == nullptr && qobject_cast<const QComboBox*>(aWatched) == nullptr;
			if (plain && !takes_typing(aWatched) && (space || (arrow && !card_holding(aWatched)->is_reading(aWatched)))) {
				setFocus(Qt::OtherFocusReason);
				keyPressEvent(&key);
				return true;
			}
		}
		// [[BPR-2158]] correction. In an open thread, outside its editor, N and Shift+N
		// are the notes' too.
		if (aEvent->type() == QEvent::ShortcutOverride && OpenCard != nullptr && (aWatched == OpenCard || OpenCard->isAncestorOf(qobject_cast<QWidget*>(aWatched)))
			&& aWatched != OpenCard->reply_editor() && !takes_typing(aWatched) && thread_key_ahead_of_shortcuts(*static_cast<QKeyEvent*>(aEvent))) {
			aEvent->accept();
			return true;
		}
		if (aEvent->type() == QEvent::KeyPress && OpenCard != nullptr && (aWatched == OpenCard || OpenCard->isAncestorOf(qobject_cast<QWidget*>(aWatched)))) {
			auto&      key    = *static_cast<QKeyEvent*>(aEvent);
			auto*      editor = OpenCard->reply_editor();
			const auto typing = editor != nullptr && aWatched == editor;
			if (typing) {
				const auto drafting = OpenCard->id() == draft_card_id;
				if ((key.key() == Qt::Key_Return || key.key() == Qt::Key_Enter) && key.modifiers().testFlag(Qt::ControlModifier)) {
					// [[BPR-1345]] v002 (owner, finish-review v001): on a draft
					// ⌘↩ is the review's action (Start a review, Add review
					// comment, or keep a pending one), ⌘⇧↩ is Add single
					// comment and ⌘⌥↩ is Finish review. In a reply ⌘↩
					// publishes it and the others do nothing.
					const auto single = key.modifiers().testFlag(Qt::ShiftModifier);
					const auto finish = key.modifiers().testFlag(Qt::AltModifier);
					if (OpenCard->Action && drafting) {
						OpenCard->Action(finish ? card_action::finish_review : single ? card_action::publish_draft
																					  : OpenCard->primary_action());
					} else if (OpenCard->Action && !single && !finish) {
						// RFC-BPR-0127. With Local chosen, ⌘↩ saves it.
						OpenCard->Action(OpenCard->local_chosen() ? card_action::save_local : card_action::publish_reply);
					}
					return true;
				}
				if (key.key() == Qt::Key_M && key.modifiers().testFlag(Qt::ControlModifier) && key.modifiers().testFlag(Qt::ShiftModifier)
					&& !key.modifiers().testFlag(Qt::AltModifier)) {
					// [[BPR-1212]]. Maximize takes the draft to Discuss; ⌘⇧M
					// since [[BPR-1345]] v002 gave ⌘⇧↩ to Add single comment.
					if (OpenCard->Action && drafting) {
						OpenCard->Action(card_action::maximize_draft);
					}
					return true;
				}
				if (key.key() == Qt::Key_Escape) {
					if (drafting) {
						if (OpenCard->Action) {
							OpenCard->Action(card_action::close_draft);
						}
						return true;
					}
					if (editor->toPlainText().trimmed().isEmpty() && OpenCard->Action) {
						OpenCard->Action(card_action::cancel_reply);
					} else {
						setFocus(Qt::OtherFocusReason);
					}
					return true;
				}
				return false;
			}
			// In a post's text the arrows move the reading caret; elsewhere in
			// the thread they move between threads.
			if ((key.key() == Qt::Key_Up || key.key() == Qt::Key_Down) && !OpenCard->is_reading(aWatched)) {
				setFocus(Qt::OtherFocusReason);
				keyPressEvent(&key);
				return true;
			}
			return handle_thread_key(key, false);
		}
		if (aEvent->type() == QEvent::FocusIn && card_holding(aWatched) != nullptr && card_holding(aWatched) != aWatched) {
			// Tab reaching a post's text or control brings it into view.
			const auto reason = static_cast<QFocusEvent*>(aEvent)->reason();
			if (reason == Qt::TabFocusReason || reason == Qt::BacktabFocusReason) {
				reveal_focus(*static_cast<QWidget*>(aWatched));
			}
			return false;
		}
		auto* const wheeled = aEvent->type() == QEvent::Wheel ? card_holding(aWatched) : nullptr;
		if (wheeled != nullptr) {
			// The reader's own scroll ends the draft's reveal, even one a
			// field or a latched gesture takes.
			RevealDraft = false;
		}
		if (wheeled != nullptr && wheeled != aWatched) {
			// A sideways wheel is a wide code block's or table's own.
			auto*      wheel = static_cast<QWheelEvent*>(aEvent);
			const auto delta = wheel->pixelDelta().isNull() ? wheel->angleDelta() : wheel->pixelDelta();
			if (std::abs(delta.x()) > std::abs(delta.y())) {
				return false;
			}
			// [[BPR-2273]]. A comment field taller than its share scrolls
			// first; at its end the drawer takes the wheel.
			if (wheeled->scroll_field(aWatched, *wheel)) {
				return true;
			}
			// [[BPR-2279]]. Unless a trackpad gesture is latched to the
			// field: then what it cannot take stays with it, momentum
			// included, and the next gesture moves the drawer.
			if (nested_scroll_latch::delivering()) {
				return false;
			}
			wheelEvent(wheel);
			return true;
		}
		if (wheeled != nullptr && aWatched == wheeled) {
			wheelEvent(static_cast<QWheelEvent*>(aEvent));
			return true;
		}
		return QAbstractScrollArea::eventFilter(aWatched, aEvent);
	}

	void conversation_cards_view::set_enhance_prompts(enhance_prompts aPrompts)
	{
		EnhancePrompts = std::move(aPrompts);
		if (OpenCard != nullptr && EnhanceDispatch) {
			OpenCard->bind_enhance(EnhanceDispatch, EnhanceCancel, EnhanceDecided, EnhancePrompts);
		}
	}

	void conversation_cards_view::set_enhance_dispatch(enhance_dispatch aDispatch, enhance_cancel aCancel, enhance_decided aDecided)
	{
		EnhanceDispatch = std::move(aDispatch);
		EnhanceCancel   = std::move(aCancel);
		EnhanceDecided  = std::move(aDecided);
		if (OpenCard != nullptr) {
			OpenCard->bind_enhance(EnhanceDispatch, EnhanceCancel, EnhanceDecided, EnhancePrompts);
		}
	}

	/// [[BPR-2286]]. Ask about this on the open card's field: its identity
	/// (the thread, or the draft being written) and the field's text.
	void conversation_cards_view::set_ask_about_dispatch(std::function<void(const std::string& aIdentity, const QString& aText)> aDispatch)
	{
		AskAboutDispatch = std::move(aDispatch);
		bind_ask_about();
	}

	void conversation_cards_view::bind_ask_about()
	{
		if (OpenCard == nullptr) {
			return;
		}
		if (!AskAboutDispatch) {
			OpenCard->bind_ask_about({ });
			return;
		}
		OpenCard->bind_ask_about([this, id = Open](const QString& aText) {
			if (AskAboutDispatch) {
				AskAboutDispatch(id, aText);
			}
		});
	}

	auto conversation_cards_view::ask_about_control() const -> QPushButton* { return OpenCard != nullptr ? OpenCard->ask_about_control() : nullptr; }

	auto conversation_cards_view::field_text(const std::string& aIdentity) const -> std::optional<QString>
	{
		if (OpenCard == nullptr || Open != aIdentity) {
			return std::nullopt;
		}
		return OpenCard->field_text();
	}

	auto conversation_cards_view::replace_field_text(const std::string& aIdentity, const QString& aBase, const QString& aText) -> bool
	{
		return OpenCard != nullptr && Open == aIdentity && OpenCard->replace_field_text(aBase, aText);
	}

	auto conversation_cards_view::present_enhancement(const enhance_outcome& aOutcome) -> bool { return OpenCard != nullptr && OpenCard->present_enhancement(aOutcome); }
	auto conversation_cards_view::enhance_control() const -> enhance_button* { return OpenCard != nullptr ? OpenCard->enhance_control() : nullptr; }
	auto conversation_cards_view::enhance_panel() const -> enhance_suggestion* { return OpenCard != nullptr ? OpenCard->enhance_panel() : nullptr; }
} // namespace bpr::qt
