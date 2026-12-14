#include "conversation_open_card.hpp"

#include "bpr/qt/ask_menu.hpp"

#include "bpr/core/appearance_contrast.hpp"
#include "bpr/core/comment_edit.hpp"
#include "bpr/core/markdown_code.hpp"
#include "bpr/core/workbench_interaction.hpp"
#include "bpr/qt/quiet_push_button.hpp"
#include "bpr/qt/quiet_tool_button.hpp"
#include "bpr/qt/scoped_prose_editor.hpp"

#include "button_surface.hpp"
#include "comment_state_toggle.hpp"
#include "composer_code_layout.hpp"
#include "conversation_glyphs.hpp"
#include "conversation_reactions.hpp"
#include "discuss_tree_paint.hpp"
#include "fenced_code_highlighter.hpp"

#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/anchored_tooltip.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/code_sample_painter.hpp"
#include "bpr/qt/drawer_parts.hpp"
#include "bpr/qt/feedback_label_controls.hpp"
#include "bpr/qt/identity_avatar.hpp"
#include "bpr/qt/keyboard_focus_ring.hpp"
#include "bpr/qt/keyboard_shortcuts.hpp"
#include "bpr/qt/markdown_body_view.hpp"
#include "bpr/qt/nested_scroll_latch.hpp"
#include "bpr/qt/suggestion_mark.hpp"
#include "bpr/qt/thread_pick_gestures.hpp"

#include <QAccessible>
#include <QAccessibleAnnouncementEvent>
#include <QAction>
#include <QApplication>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QFrame>
#include <QPushButton>
#include <QTextEdit>

#include <QAbstractScrollArea>
#include <QAbstractTextDocumentLayout>
#include <QContextMenuEvent>
#include <QEvent>
#include <QFocusEvent>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QHelpEvent>
#include <QIcon>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPlainTextEdit>
#include <QPointer>
#include <QResizeEvent>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStyle>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextLayout>
#include <QTextOption>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <map>
#include <optional>
#include <set>
#include <utility>
#include <vector>

namespace bpr::qt {
	namespace {
		/// The draft action row's gap between its parts, where it has room.
		constexpr int draft_action_spacing = 6;

		/// The prototype's measures: the rail's right edge, the avatar column,
		/// where a post's text starts, and its padding.
		constexpr int rail_right   = 8;
		constexpr int gut_left     = 12;
		constexpr int avatar_size  = 18;
		constexpr int mark_gap     = 3;
		constexpr int mark_size    = 16;
		constexpr int text_left    = gut_left + avatar_size + 9;
		constexpr int text_right   = 10;
		constexpr int post_padding = 8;
		/// [[BPR-1741]]. Between a post's body and its reactions.
		constexpr int reaction_gap       = 6;
		constexpr int header_height      = 34;
		constexpr int reply_minimum      = 54;
		constexpr int reply_maximum      = 220;
		constexpr int composer_tab_width = 4;
		/// The most `SignalInk` may turn from the writing blue's hue, in
		/// degrees, and still be the writing blue.
		constexpr int signal_ink_hue_shift = 30;

		[[nodiscard]] auto mix(const QColor& aFrom, const QColor& aTo, const qreal aAmount) -> QColor
		{
			const auto blend = [aAmount](const int aA, const int aB) {
				return static_cast<int>(std::lround(aA + (aB - aA) * aAmount));
			};
			return QColor{ blend(aFrom.red(), aTo.red()), blend(aFrom.green(), aTo.green()), blend(aFrom.blue(), aTo.blue()) };
		}

		[[nodiscard]] auto with_alpha(QColor aColour, const qreal aAlpha) -> QColor
		{
			aColour.setAlphaF(static_cast<float>(aAlpha));
			return aColour;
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

		/// \brief [[BPR-1086]]. Where a published tour stop's label line is in
		/// the post, as the reader shows it now: the stop opens with its pinned
		/// source and generated heading, so its narrative's label is further
		/// down and its mark goes beside it. Nothing for any other post, or
		/// when the label is not found as shown.
		[[nodiscard]] auto narrative_label_line(const card_post& aPost, const markdown_body_view& aReader, const QWidget& aPostView) -> std::optional<QRect>
		{
			if (aPost.Lead <= 0 || aPost.HeaderLength <= 0) {
				return std::nullopt;
			}
			// The source shows the body as written, so the label is looked for
			// from the narrative on; the rendered body has no pinned source or
			// heading markup before it, only their text.
			const auto header = aPost.Body.mid(aPost.Lead, aPost.HeaderLength).trimmed();
			const auto source = aReader.source_visible();
			auto       found  = source ? aReader.source_view()->document()->find(header, static_cast<int>(aPost.Lead)) : aReader.rendered_view()->document()->find(header);
			if (found.isNull()) {
				return std::nullopt;
			}
			found.setPosition(found.selectionStart());
			const auto  line = source ? aReader.source_view()->cursorRect(found) : aReader.rendered_view()->cursorRect(found);
			const auto* view = source ? static_cast<const QAbstractScrollArea*>(aReader.source_view()) : aReader.rendered_view();
			if (line.isEmpty()) {
				return std::nullopt;
			}
			return QRect{ view->viewport()->mapTo(&aPostView, line.topLeft()), line.size() };
		}

		[[nodiscard]] auto mark_colours(const open_card_style& aStyle, const core::feedback_label aLabel) -> feedback_mark_colours
		{
			return feedback_mark_colours{ .Tint  = aStyle.Marks.Tints[static_cast<std::size_t>(aLabel)],
										  .Panel = aStyle.Colours.Panel,
										  .Ink   = aStyle.Colours.Ink,
										  .Style = aStyle.Marks.Style };
		}

		/// \brief A one-line state beside Show line: an icon and its words.
		class state_label final : public QWidget
		{
		public:
			state_label(const QString& aText, std::optional<conversation_glyph> aGlyph, QColor aInk, QWidget* aParent)
				: QWidget{ aParent }
				, Text{ aText }
				, Glyph{ aGlyph }
				, Ink{ std::move(aInk) }
			{
				setObjectName(QStringLiteral("threadState"));
				setAccessibleName(aText);
				setFont(scaled(font(), 0.92));
				setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
			}

			[[nodiscard]] auto sizeHint() const -> QSize override
			{
				const auto metrics = QFontMetrics{ font() };
				return { (Glyph ? 16 : 0) + metrics.horizontalAdvance(Text) + 6, std::max(18, metrics.height()) };
			}

			[[nodiscard]] auto minimumSizeHint() const -> QSize override
			{
				return { Glyph ? 16 : 8, sizeHint().height() };
			}

			void set_text(const QString& aText)
			{
				if (Text == aText) {
					return;
				}
				Text = aText;
				setAccessibleName(aText);
				updateGeometry();
				update();
			}

			/// \brief [[BPR-1212]] v002. Shows the words whole or not at all:
			/// where they do not fit, the glyph alone, with the sentence as its
			/// tooltip (owner, publish-draft-v001: "just noticed this 'only
			/// you see it unti...' doesnt fit.").
			void show_whole_or_glyph(const QString& aSentence)
			{
				Whole = true;
				setToolTip(aSentence);
				setAccessibleDescription(aSentence);
				update();
			}

			/// \brief Whether the words are painted, not only the glyph.
			[[nodiscard]] auto words_shown() const -> bool
			{
				return !Whole || QFontMetrics{ font() }.horizontalAdvance(Text) <= width() - text_left();
			}

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				if (Glyph) {
					paint_conversation_glyph(painter, QRectF{ 2.0, (height() - 12) / 2.0, 12.0, 12.0 }, *Glyph, Ink);
				}
				// Kept beside the paint, so a reader of the card can tell what
				// the reader of the screen sees.
				setProperty("wordsShown", words_shown());
				if (!words_shown()) {
					return;
				}
				const auto x = text_left();
				painter.setPen(Ink);
				painter.drawText(QRect{ x, 0, width() - x, height() }, Qt::AlignLeft | Qt::AlignVCenter,
								 QFontMetrics{ font() }.elidedText(Text, Qt::ElideRight, std::max(0, width() - x)));
			}

		private:
			[[nodiscard]] auto text_left() const -> int
			{
				return Glyph ? 18 : 2;
			}

			QString                           Text;
			std::optional<conversation_glyph> Glyph;
			QColor                            Ink;
			bool                              Whole = false;
		};

		/// \brief RFC-BPR-0146 ([[BPR-2576]]). Where a folded post's
		/// replies were: one elbow down from its rail, a bead with a plus and
		/// "N replies, N new". A press unfolds them.
		class tree_fold_stub final : public QAbstractButton
		{
		public:
			tree_fold_stub(const note_colours& aColours, QWidget* const aParent)
				: QAbstractButton{ aParent }
				, Colours{ aColours }
			{
				setObjectName(QStringLiteral("threadTreeFoldStub"));
				setCursor(Qt::PointingHandCursor);
				setFocusPolicy(Qt::StrongFocus);
				setAttribute(Qt::WA_Hover, true);
				setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
				hide();
			}

			void set_line(const core::discuss_tree_line& aLine, const std::optional<std::size_t> aHoveredRail)
			{
				Line             = aLine;
				HoveredRail      = aHoveredRail;
				const auto words = words_of();
				setText(words);
				setAccessibleName(QStringLiteral("Folded: %1. Press to unfold.").arg(words));
				update();
			}

			[[nodiscard]] auto pill_rect() const -> QRect
			{
				const auto bead = bead_rect();
				return QRect{ bead.left() - 3, (height() - 20) / 2, 3 + bead.width() + 5 + QFontMetrics{ font() }.horizontalAdvance(words_of()) + 7, 20 };
			}

			[[nodiscard]] auto sizeHint() const -> QSize override
			{
				return QSize{ 200, 30 };
			}

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto tree = discuss_tree_colours_of(Colours);
				paint_discuss_tree_line(painter, Line, gut_left, 0, height(), discuss_tree_full, tree, HoveredRail);
				const auto pill = pill_rect();
				if (underMouse() || hasFocus()) {
					painter.setPen(hasFocus() ? QPen{ tree.Lit, 2.0 } : Qt::NoPen);
					painter.setBrush(tree.PillHover);
					painter.drawRoundedRect(QRectF{ pill }.adjusted(1.0, 1.0, -1.0, -1.0), 9.0, 9.0);
				}
				const auto bead = bead_rect();
				paint_discuss_tree_bead(painter, bead, true, tree.New, Colours.Panel);
				painter.setPen(tree.New);
				painter.setFont(font());
				painter.drawText(QRect{ bead.right() + 1 + 5, pill.top(), pill.right() - bead.right(), pill.height() }, Qt::AlignLeft | Qt::AlignVCenter, words_of());
			}

			auto hitButton(const QPoint& aPoint) const -> bool override
			{
				return pill_rect().contains(aPoint);
			}

		private:
			[[nodiscard]] auto bead_rect() const -> QRect
			{
				const auto owner = discuss_tree_centre(gut_left, Line.Column == 0U ? 0U : Line.Column - 1U, discuss_tree_full);
				const auto left  = owner + discuss_tree_full.Indent - discuss_tree_full.Avatar / 2;
				return QRect{ left, (height() - 12) / 2, 12, 12 };
			}

			[[nodiscard]] auto words_of() const -> QString
			{
				auto words = Line.Hidden == 1U ? QStringLiteral("1 reply") : QStringLiteral("%1 replies").arg(Line.Hidden);
				if (Line.HiddenUnread > 0U) {
					words += QStringLiteral(", %1 new").arg(Line.HiddenUnread);
				}
				return words;
			}

			note_colours               Colours;
			core::discuss_tree_line    Line;
			std::optional<std::size_t> HoveredRail;
		};

		/// \brief The "New" rule between a read post and the first new one.
		///
		/// \details Never a thread's first element: when the first post is
		/// already new, the header's `new_pill` says so instead (the owner,
		/// rejecting the built drawer v002: a rule under the header "kind of
		/// looks like it belongs to the thread above it"). It takes the place
		/// of the hairline between the two posts and is inset from both sides,
		/// so the card's border and amber edge run through it unbroken; its
		/// word sits at the right end, a marker on the line, not a heading.
		class new_rule final : public QWidget
		{
		public:
			new_rule(QColor aInk, QWidget* aParent)
				: QWidget{ aParent }
				, Ink{ std::move(aInk) }
			{
				setObjectName(QStringLiteral("threadNewRule"));
				setAccessibleName(QStringLiteral("New posts follow"));
				auto small = semibold(scaled(font(), 0.82));
				small.setWeight(QFont::Bold);
				setFont(small);
				setFixedHeight(QFontMetrics{ font() }.height() + 4);
			}

			/// \brief Where the line runs, in the rule's coordinates: inside
			/// the card's edge on the left and short of the word on the right.
			[[nodiscard]] auto line_span() const -> std::pair<int, int>
			{
				return { gut_left, word_left() - 6 };
			}

			[[nodiscard]] auto word_left() const -> int
			{
				return width() - text_right - QFontMetrics{ font() }.horizontalAdvance(QStringLiteral("New"));
			}

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto       painter    = QPainter{ this };
				const auto words      = QStringLiteral("New");
				const auto [from, to] = line_span();
				painter.setPen(QPen{ with_alpha(Ink, 0.6), 1.0 });
				painter.drawLine(QPointF{ static_cast<qreal>(from), height() / 2.0 }, QPointF{ static_cast<qreal>(to), height() / 2.0 });
				painter.setPen(Ink);
				painter.drawText(QRect{ word_left(), 0, width() - word_left(), height() }, Qt::AlignLeft | Qt::AlignVCenter, words);
			}

		private:
			QColor Ink;
		};

		/// \brief The header's "N new": the closed note's blue count, kept
		/// beside the line number while the thread is open.
		class new_pill final : public QWidget
		{
		public:
			new_pill(const std::size_t aCount, QColor aFill, QColor aInk, QWidget* aParent)
				: QWidget{ aParent }
				, Words{ QStringLiteral("%1 new").arg(aCount) }
				, Fill{ std::move(aFill) }
				, Ink{ std::move(aInk) }
			{
				setObjectName(QStringLiteral("threadNewPill"));
				const auto spoken = aCount == 1U ? QStringLiteral("1 new post") : QStringLiteral("%1 new posts").arg(aCount);
				setAccessibleName(spoken);
				setToolTip(spoken);
				auto small = semibold(scaled(font(), 0.8));
				small.setWeight(QFont::Bold);
				setFont(small);
				setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
			}

			[[nodiscard]] auto text() const -> const QString&
			{
				return Words;
			}

			[[nodiscard]] auto sizeHint() const -> QSize override
			{
				const auto metrics = QFontMetrics{ font() };
				return { metrics.horizontalAdvance(Words) + 12, std::max(16, metrics.height() + 2) };
			}

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				painter.setPen(Qt::NoPen);
				painter.setBrush(Fill);
				painter.drawRoundedRect(QRectF{ rect() }, height() / 2.0, height() / 2.0);
				painter.setPen(Ink);
				painter.drawText(rect(), Qt::AlignCenter, Words);
			}

		private:
			QString Words;
			QColor  Fill;
			QColor  Ink;
		};

		/// \brief The header row: Show line, the state, the actions, and a rule
		/// under them. A press on its empty space closes the thread.
		class card_header final : public QWidget
		{
		public:
			explicit card_header(QColor aRule, QWidget* aParent)
				: QWidget{ aParent }
				, Rule{ std::move(aRule) }
			{
				setObjectName(QStringLiteral("threadHeader"));
				setFixedHeight(header_height);
				setCursor(Qt::PointingHandCursor);
			}
			std::function<void()> Pressed;

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.setPen(QPen{ Rule, 1.0 });
				painter.drawLine(QPointF{ 0.0, height() - 0.5 }, QPointF{ static_cast<qreal>(width()), height() - 0.5 });
			}
			void mousePressEvent(QMouseEvent* aEvent) override
			{
				if (aEvent->button() == Qt::LeftButton && childAt(aEvent->position().toPoint()) == nullptr && Pressed) {
					Pressed();
					aEvent->accept();
					return;
				}
				QWidget::mousePressEvent(aEvent);
			}

		private:
			QColor Rule;
		};

		/// \brief The reply's editor: plain text, growing with what is typed.
		/// \details A `QPlainTextEdit`, as the composer's body is, so the
		/// composer's own label controls work on it ([[BPR-1083]]).
		class reply_text final : public QPlainTextEdit
		{
		public:
			explicit reply_text(QWidget* aParent)
				: QPlainTextEdit{ aParent }
			{
				// [[BPR-2354]]. One plain text document, laid out so its
				// fenced blocks are unwrapped boxes with their own sideways
				// scroll; everything else about the field is a plain field's.
				auto* const text = new QTextDocument{ this };
				Code             = new composer_code_layout{ text };
				text->setDocumentLayout(Code);
				setDocument(text);
				setProperty(nested_scroll_latch::wheel_axis_without_range_property, static_cast<int>(Qt::Horizontal));
				setLineWrapMode(QPlainTextEdit::WidgetWidth);
				setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
				setObjectName(QStringLiteral("threadReplyText"));
				setFrameShape(QFrame::NoFrame);
				setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
				setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
				setTabChangesFocus(true);
				document()->setDocumentMargin(0.0);
				viewport()->setAutoFillBackground(false);
				setAutoFillBackground(false);
				setPlaceholderText(QStringLiteral("Reply. Start with a label, as in question: or issue (blocking):"));
				fit();
				connect(this, &QPlainTextEdit::textChanged, this, [this] { fit(); });
				Code->set_bar_extent(style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, this));
				// The caret stays in sight inside its block, and each block's
				// bar follows the field as it scrolls and changes.
				connect(this, &QPlainTextEdit::cursorPositionChanged, this, [this] { reveal_caret(); });
				connect(this, &QPlainTextEdit::updateRequest, this, [this] { sync_bars(); });
				// [[BPR-2355]]. A block's colours are asked for once typing
				// pauses.
				SyntaxTimer = new QTimer{ this };
				SyntaxTimer->setSingleShot(true);
				SyntaxTimer->setInterval(syntax_pause_ms);
				connect(SyntaxTimer, &QTimer::timeout, this, [this] { request_syntax(); });
				connect(this, &QPlainTextEdit::textChanged, this, [this] {
					if (SyntaxDispatch) {
						SyntaxTimer->start();
					}
				});
			}

			/// \brief How long typing pauses before a block's colours are
			/// asked for.
			static constexpr int syntax_pause_ms = 300;

			/// \brief [[BPR-2355]] (owner, 2026-11-21: "can we do syntax
			/// highlighting?"). Colours each block's code as the reader colours
			/// it: its text is classified by the reader's syntax service
			/// (`aDispatch`), by the file name its language names, or by
			/// `aSuggestionSelector`, the commented file, for a suggestion;
			/// the answers come back by `apply_code_syntax`, and `aTheme` is
			/// the review panes' colours. [[BPR-2351]]: `aAnchor`, the
			/// commented file, is the file whose names the code borrows, as
			/// the thread's posts do; empty for none.
			void set_syntax(std::function<void(std::vector<application::markdown_code_syntax_request>)> aDispatch, std::optional<markdown_code_theme> aTheme, std::string aSuggestionSelector,
							std::string aAnchor)
			{
				SyntaxDispatch     = std::move(aDispatch);
				Theme              = std::move(aTheme);
				SuggestionSelector = std::move(aSuggestionSelector);
				Anchor             = std::move(aAnchor);
				if (Fences != nullptr) {
					Fences->set_code_colours([this](const QTextBlock& aBlock) { return colours_of(aBlock); });
				}
				if (SyntaxDispatch) {
					SyntaxTimer->start();
				}
			}

			/// \brief Takes the classification of a block's text this field
			/// asked for, under its anchor, or a newer one of a block it
			/// holds ([[BPR-2351]]: once the file's names arrive); any other
			/// is not this field's.
			void apply_code_syntax(const application::markdown_code_syntax_publication& aSpans)
			{
				if (!aSpans.Text || !aSpans.Spans || aSpans.Anchor != Anchor) {
					return;
				}
				const auto asked = std::ranges::find_if(Asked, [&aSpans](const std::pair<std::string, std::string>& aAsked) { return aAsked.first == aSpans.Selector && aAsked.second == *aSpans.Text; });
				const auto known = std::ranges::find_if(Known, [&aSpans](const classified_block& aKnown) { return aKnown.Selector == aSpans.Selector && aKnown.Text == *aSpans.Text; });
				if (asked != Asked.end()) {
					Asked.erase(asked);
				} else if (known != Known.end()) {
					Known.erase(known);
				} else {
					return;
				}
				auto entry     = classified_block{ .Selector = aSpans.Selector, .Text = *aSpans.Text };
				entry.Lines    = lines_of(*aSpans.Text);
				entry.Classify = classify_text_lines(bytes_of(*aSpans.Text), aSpans.Spans);
				Known.insert(Known.begin(), std::move(entry));
				if (Known.size() > known_blocks) {
					Known.pop_back();
				}
				if (Fences != nullptr) {
					Fences->rehighlight();
				}
			}

			/// \brief The languages the header's picker offers: the info
			/// string written, and the name shown.
			static constexpr auto picker_languages = std::array<std::pair<const char*, const char*>, 16>{ {
				{ "cpp", "C++" },
				{ "c", "C" },
				{ "csharp", "C#" },
				{ "go", "Go" },
				{ "java", "Java" },
				{ "javascript", "JavaScript" },
				{ "typescript", "TypeScript" },
				{ "python", "Python" },
				{ "rust", "Rust" },
				{ "swift", "Swift" },
				{ "shell", "Shell" },
				{ "cmake", "CMake" },
				{ "json", "JSON" },
				{ "yaml", "YAML" },
				{ "diff", "Diff" },
				{ "", "Plain text" },
			} };

			/// \brief [[BPR-2355]]. Writes `aInfo` as block `aRun`'s
			/// language, in its opening fence, as one undoable edit.
			auto set_language(const std::size_t aRun, const QString& aInfo) -> bool
			{
				const auto& runs = Code->runs();
				if (aRun >= runs.size() || isReadOnly()) {
					return false;
				}
				const auto fence = document()->findBlockByNumber(runs[aRun].First);
				const auto text  = fence.text();
				auto       at    = qsizetype{ 0 };
				while (at < text.size() && text[at] == QLatin1Char{ ' ' }) {
					++at;
				}
				const auto mark = at < text.size() ? text[at] : QChar{ };
				while (at < text.size() && text[at] == mark) {
					++at;
				}
				auto cursor = QTextCursor{ fence };
				cursor.setPosition(fence.position() + static_cast<int>(at));
				cursor.setPosition(fence.position() + static_cast<int>(text.size()), QTextCursor::KeepAnchor);
				if (cursor.selectedText() == aInfo) {
					return false;
				}
				cursor.insertText(aInfo);
				return true;
			}

			void fit()
			{
				// Owner look v005 ("a lot of overlap"). A fit resizes the
				// field, and a resize asks for a fit: once at a time. The
				// scrollbar is shown only when the text is taller than the
				// field may grow, so showing it cannot rewrap the text into a
				// different height (the field swung between two heights,
				// left a minimum above its maximum, and the rows under it
				// were drawn over it).
				if (Fitting) {
					return;
				}
				Fitting = true;
				// The plain layout measures the document in lines, wrapped
				// lines included. [[BPR-2353]] A fenced block's lines are in
				// the code font, whose lines may be taller: the blocks' own
				// heights count when they come to more.
				const auto measure = [this] {
					const auto lines = std::max<qreal>(1.0, document()->size().height());
					return static_cast<int>(std::ceil(std::max(lines * fontMetrics().lineSpacing(), laid_out_height()))) + 2;
				};
				auto pixels = measure();
				if (pixels > Maximum && verticalScrollBarPolicy() != Qt::ScrollBarAsNeeded) {
					setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
				} else if (pixels <= Maximum && verticalScrollBarPolicy() != Qt::ScrollBarAlwaysOff) {
					setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
					pixels = measure();
				}
				const auto height = std::clamp(pixels, reply_minimum, Maximum);
				if (height != this->height() || minimumHeight() != height || maximumHeight() != height) {
					const auto changed = minimumHeight() != height || maximumHeight() != height;
					setMinimumHeight(0);
					setMaximumHeight(height);
					setMinimumHeight(height);
					// The card is told after this layout pass, so the rows
					// under the field are laid out apart from it.
					if (changed && Refit) {
						QTimer::singleShot(0, this, [this] {
							if (Refit) {
								Refit();
							}
						});
					}
				}
				Fitting = false;
			}

			/// The field's own height changed.
			std::function<void()> Refit;

			/// \brief [[BPR-2353]]. A fenced code block, of any language
			/// or a suggestion, is code on its own lines only; the words
			/// around it keep the field's font and wrap as they always do.
			void set_code_font(const QFont& aFont)
			{
				CodeFont = aFont;
				setTabStopDistance(QFontMetricsF{ CodeFont }.horizontalAdvance(QLatin1Char{ ' ' }) * composer_tab_width);
				if (Fences == nullptr) {
					Fences = new fenced_code_highlighter{ document(), CodeFont, quiet() };
				} else {
					Fences->set_style(CodeFont, quiet());
				}
				fit();
			}

			/// \brief Text that arrives, not typed, reads from its first
			/// column: each block shows its lines from their start, wherever
			/// the caret was put. A suggestion's caret goes to the end of its
			/// last line, which in a line wider than the box left the box
			/// showing the line's tail to a reviewer who came to read it. The
			/// block scrolls to the caret once the reviewer moves it or presses a key.
			void show_line_starts()
			{
				Code->show_line_starts();
				sync_bars();
			}

			/// \brief [[BPR-2273]]. The tallest the field grows before it
			/// scrolls: about 60% of the drawer, as the drawer says.
			void set_maximum(const int aMaximum)
			{
				const auto maximum = std::max(reply_minimum, aMaximum);
				if (Maximum == maximum) {
					return;
				}
				Maximum = maximum;
				fit();
			}

		private:
			[[nodiscard]] auto selected_code_lines(const QTextCursor& aSelection) const -> std::optional<std::pair<QTextBlock, QTextBlock>>
			{
				if (isReadOnly() || !aSelection.hasSelection()) {
					return std::nullopt;
				}
				const auto first = document()->findBlock(aSelection.selectionStart());
				// The last selected character may be the preceding line's newline.
				const auto last = document()->findBlock(aSelection.selectionEnd() - 1);
				using role      = fenced_code_highlighter::line_role;
				if (fenced_code_highlighter::role_of(first) != role::code || fenced_code_highlighter::role_of(last) != role::code
					|| Code->run_of(first.blockNumber()) != Code->run_of(last.blockNumber())) {
					return std::nullopt;
				}
				return std::pair{ first, last };
			}

			[[nodiscard]] static auto leading_indent_to_remove(const QString& aLine) -> int
			{
				auto count = 0;
				while (count < composer_tab_width && count < aLine.size() && aLine[count] == QLatin1Char{ ' ' }) {
					++count;
				}
				// A tab before the first stop completes one indentation step.
				if (count < composer_tab_width && count < aLine.size() && aLine[count] == QLatin1Char{ '\t' }) {
					++count;
				}
				return count;
			}

			void shift_code_lines(const QTextBlock& aFirst, const QTextBlock& aLast, const bool aOutdent)
			{
				auto       selection = textCursor();
				const auto forward   = selection.position() > selection.anchor();
				auto       start     = QTextCursor{ document() };
				auto       end       = start;
				start.setPosition(selection.selectionStart());
				start.setKeepPositionOnInsert(true);
				end.setPosition(selection.selectionEnd());

				const auto indent = QString(composer_tab_width, QLatin1Char{ ' ' });
				auto       edit   = QTextCursor{ document() };
				edit.beginEditBlock();
				const auto pastLast = aLast.next();
				for (auto block = aFirst; block != pastLast; block = block.next()) {
					const auto position = block.position();
					edit.setPosition(position);
					if (!aOutdent) {
						edit.insertText(indent);
					} else if (const auto remove = leading_indent_to_remove(block.text()); remove > 0) {
						edit.setPosition(position + remove, QTextCursor::KeepAnchor);
						edit.removeSelectedText();
					}
				}
				edit.endEditBlock();

				selection.setPosition(forward ? start.position() : end.position());
				selection.setPosition(forward ? end.position() : start.position(), QTextCursor::KeepAnchor);
				setTextCursor(selection);
			}

			[[nodiscard]] auto quiet() const -> QColor
			{
				return palette().color(QPalette::Active, QPalette::PlaceholderText);
			}

			/// The laid-out blocks' heights, in pixels.
			[[nodiscard]] auto laid_out_height() const -> qreal
			{
				auto height = qreal{ 0.0 };
				for (auto block = document()->firstBlock(); block.isValid(); block = block.next()) {
					height += blockBoundingRect(block).height();
				}
				return height;
			}

			/// The box's colours: the agent reply's code box's, from the
			/// field's palette.
			struct box_colours
			{
				QColor Back;
				QColor Header;
				QColor Rule;
			};

			[[nodiscard]] auto colours() const -> box_colours
			{
				const auto back = palette().color(QPalette::Active, QPalette::Window);
				const auto ink  = palette().color(QPalette::Active, QPalette::Text);
				return { .Back = back, .Header = mix(back, ink, 0.045), .Rule = mix(back, ink, 0.18) };
			}

			/// A block's box in the viewport, its header row's bottom, and the
			/// rows its code moves in.
			struct box_shape
			{
				QRectF        Box;
				qreal         HeaderBottom = 0.0;
				QList<QRectF> CodeRows;
				qreal         CodeBottom = 0.0;
			};

			[[nodiscard]] auto shape_of(const composer_code_layout::code_run& aRun) const -> box_shape
			{
				auto       shape  = box_shape{ };
				const auto offset = contentOffset();
				const auto width  = static_cast<qreal>(viewport()->width());
				auto       top    = 0.0;
				auto       bottom = 0.0;
				for (auto block = document()->findBlockByNumber(aRun.First); block.isValid() && block.blockNumber() <= aRun.Last; block = block.next()) {
					const auto rect = blockBoundingGeometry(block).translated(offset);
					if (block.blockNumber() == aRun.First) {
						top                = rect.top();
						shape.HeaderBottom = rect.bottom();
					}
					if (fenced_code_highlighter::role_of(block) == fenced_code_highlighter::line_role::code) {
						shape.CodeRows.push_back(QRectF{ 0.0, rect.top(), width, rect.height() });
						shape.CodeBottom = rect.bottom();
					}
					bottom = rect.bottom();
				}
				shape.Box = QRectF{ 0.5, top + 0.5, std::max(1.0, width - 1.0), std::max(1.0, bottom - top - 1.0) };
				return shape;
			}

			/// \brief Paints each fenced block's box: under the text, its
			/// ground and header band; over it, the gutters its scrolled code
			/// may not show in, and its outline.
			void paint_boxes(const bool aOver)
			{
				auto       painter = QPainter{ viewport() };
				const auto ink     = colours();
				const auto visible = QRectF{ viewport()->rect() };
				painter.setRenderHint(QPainter::Antialiasing, true);
				for (const auto& run : Code->runs()) {
					const auto shape = shape_of(run);
					if (!shape.Box.intersects(visible)) {
						continue;
					}
					auto path = QPainterPath{ };
					path.addRoundedRect(shape.Box, 6.0, 6.0);
					if (!aOver) {
						painter.fillPath(path, ink.Back);
						painter.save();
						painter.setClipPath(path);
						painter.fillRect(QRectF{ shape.Box.left(), shape.Box.top(), shape.Box.width(), shape.HeaderBottom - shape.Box.top() }, ink.Header);
						painter.restore();
						painter.setPen(QPen{ ink.Rule, 1.0 });
						painter.drawLine(QPointF{ shape.Box.left(), shape.HeaderBottom - 0.5 }, QPointF{ shape.Box.right(), shape.HeaderBottom - 0.5 });
						continue;
					}
					painter.save();
					painter.setClipPath(path);
					const auto side = composer_code_layout::inset - 2.0;
					for (const auto& row : shape.CodeRows) {
						painter.fillRect(QRectF{ shape.Box.left(), row.top(), side, row.height() }, ink.Back);
						painter.fillRect(QRectF{ shape.Box.right() - side, row.top(), side, row.height() }, ink.Back);
					}
					painter.restore();
					painter.setPen(QPen{ ink.Rule, 1.0 });
					painter.setBrush(Qt::NoBrush);
					painter.drawPath(path);
				}
			}

			/// \brief One sideways bar under each block wider than its box,
			/// placed under its last code row.
			void sync_bars()
			{
				const auto& runs = Code->runs();
				auto        used = std::size_t{ 0U };
				for (auto index = std::size_t{ 0U }; index < runs.size(); ++index) {
					const auto& run = runs[index];
					if (run.Room <= 0.0) {
						continue;
					}
					if (used == Bars.size()) {
						auto* const bar = new QScrollBar{ Qt::Horizontal, viewport() };
						bar->setObjectName(QStringLiteral("threadCodeBlockScroll"));
						bar->setFocusPolicy(Qt::NoFocus);
						Bars.push_back(bar);
						BarRuns.push_back(0U);
						connect(bar, &QScrollBar::valueChanged, this, [this, bar](const int aValue) {
							const auto at = static_cast<std::size_t>(std::ranges::find(Bars, bar) - Bars.begin());
							if (at < BarRuns.size()) {
								Code->set_scroll(BarRuns[at], aValue);
							}
						});
					}
					auto* const bar  = Bars[used];
					BarRuns[used]    = index;
					const auto shape = shape_of(run);
					const auto inner = std::max(1, viewport()->width() - 2 * static_cast<int>(composer_code_layout::inset));
					const auto block = QSignalBlocker{ bar };
					bar->setRange(0, static_cast<int>(std::ceil(run.Room)));
					bar->setPageStep(inner);
					bar->setSingleStep(std::max(1, QFontMetrics{ CodeFont }.horizontalAdvance(QLatin1Char{ '0' }) * 2));
					bar->setValue(static_cast<int>(std::lround(run.Scroll)));
					const auto extent = style()->pixelMetric(QStyle::PM_ScrollBarExtent, nullptr, this);
					bar->setGeometry(static_cast<int>(composer_code_layout::inset), static_cast<int>(std::lround(shape.CodeBottom - composer_code_layout::pad - extent)), inner, extent);
					bar->show();
					++used;
				}
				for (auto index = used; index < Bars.size(); ++index) {
					Bars[index]->hide();
				}
				sync_pickers();
			}

			/// \brief The name a block's language shows under in its picker.
			[[nodiscard]] static auto language_name(const std::string& aInfo) -> QString
			{
				const auto language = core::markdown_code_language_of(aInfo);
				if (language.Kind == core::markdown_code_kind::suggestion) {
					return QStringLiteral("Suggested change");
				}
				if (!language.Name.empty()) {
					return QString::fromUtf8(language.Name.data(), static_cast<qsizetype>(language.Name.size()));
				}
				const auto word = QString::fromStdString(aInfo).section(QLatin1Char{ ' ' }, 0, 0);
				return word.isEmpty() ? QStringLiteral("Plain text") : word;
			}

			/// \brief [[BPR-2355]] (owner, 2026-11-21: "if we could make the
			/// language into a picker"). Each block's language as a picker at
			/// the right end of its header row; a choice rewrites the opening
			/// fence's language as one undoable edit. The fence stays the
			/// draft's own text.
			void sync_pickers()
			{
				const auto& runs   = Code->runs();
				const auto  ink    = colours();
				const auto  offset = contentOffset();
				for (auto index = std::size_t{ 0U }; index < runs.size(); ++index) {
					if (index == Pickers.size()) {
						auto* const picker = new quiet_tool_button{ viewport() };
						picker->setObjectName(QStringLiteral("threadCodeBlockLanguage"));
						picker->setFocusPolicy(Qt::NoFocus);
						picker->setToolButtonStyle(Qt::ToolButtonTextOnly);
						picker->setPopupMode(QToolButton::InstantPopup);
						auto* const menu = new QMenu{ picker };
						menu->setObjectName(QStringLiteral("threadCodeBlockLanguages"));
						const auto add = [this, menu, picker](const QString& aName, const QString& aInfo) {
							auto* const action = menu->addAction(aName);
							connect(action, &QAction::triggered, this, [this, picker, aInfo] {
								const auto at = static_cast<std::size_t>(std::ranges::find(Pickers, picker) - Pickers.begin());
								if (at < PickerRuns.size()) {
									static_cast<void>(set_language(PickerRuns[at], aInfo));
								}
							});
						};
						add(QStringLiteral("Suggested change"), QStringLiteral("suggestion"));
						menu->addSeparator();
						for (const auto& [info, name] : picker_languages) {
							add(QString::fromUtf8(name), QString::fromUtf8(info));
						}
						picker->setMenu(menu);
						Pickers.push_back(picker);
						PickerRuns.push_back(0U);
					}
					auto* const picker = Pickers[index];
					PickerRuns[index]  = index;
					const auto fence   = document()->findBlockByNumber(runs[index].First);
					const auto name    = language_name(info_of(fence.text()));
					picker->setText(name);
					picker->setAccessibleName(QStringLiteral("Language: %1").arg(name));
					picker->setToolTip(QStringLiteral("Change the block's language"));
					picker->set_surface_colours(ink.Header, palette().color(QPalette::Active, QPalette::PlaceholderText));
					picker->setEnabled(!isReadOnly());
					const auto row    = blockBoundingGeometry(fence).translated(offset);
					const auto height = std::max(16, static_cast<int>(row.height()) - 4);
					const auto width  = picker->sizeHint().width();
					picker->setGeometry(viewport()->width() - static_cast<int>(composer_code_layout::inset) - width, static_cast<int>(row.top()) + (static_cast<int>(row.height()) - height) / 2, width, height);
					picker->show();
				}
				for (auto index = runs.size(); index < Pickers.size(); ++index) {
					Pickers[index]->hide();
				}
			}

			/// One block's classification, as it came: the selector and text
			/// it was asked for, its lines, and its spans.
			struct classified_block
			{
				std::string              Selector;
				std::string              Text;
				std::vector<std::string> Lines;
				classified_text          Classify;
			};

			/// The classifications kept, newest first: a line keeps its
			/// colours while the block around it changes, until the new
			/// answer comes.
			static constexpr std::size_t known_blocks = 16U;

			[[nodiscard]] static auto bytes_of(const std::string& aText) -> std::span<const std::uint8_t>
			{
				return { reinterpret_cast<const std::uint8_t*>(aText.data()), aText.size() };
			}

			[[nodiscard]] static auto lines_of(const std::string& aText) -> std::vector<std::string>
			{
				auto lines = std::vector<std::string>{ };
				auto begin = std::size_t{ 0U };
				for (auto end = aText.find('\n'); end != std::string::npos; end = aText.find('\n', begin)) {
					lines.push_back(aText.substr(begin, end - begin));
					begin = end + 1U;
				}
				lines.push_back(aText.substr(begin));
				return lines;
			}

			/// \brief The info string of an opening fence line.
			[[nodiscard]] static auto info_of(const QString& aFence) -> std::string
			{
				const auto bare = aFence.trimmed();
				auto       at   = qsizetype{ 0 };
				while (at < bare.size() && bare[at] == bare.front()) {
					++at;
				}
				return bare.mid(at).trimmed().toStdString();
			}

			/// \brief The file name a block's language is classified as: its
			/// language's, or for a suggestion the commented file's.
			[[nodiscard]] auto selector_of(const std::string& aInfo) const -> std::string
			{
				const auto language = core::markdown_code_language_of(aInfo);
				switch (language.Kind) {
				case core::markdown_code_kind::language:   return std::string{ language.Selector };
				case core::markdown_code_kind::suggestion: return SuggestionSelector;
				case core::markdown_code_kind::plain:
				case core::markdown_code_kind::diff:       break;
				}
				return { };
			}

			/// \brief Asks for the classification of each block whose text
			/// has none yet.
			void request_syntax()
			{
				if (!SyntaxDispatch || !Theme) {
					return;
				}
				auto requests = std::vector<application::markdown_code_syntax_request>{ };
				for (const auto& run : Code->runs()) {
					const auto selector = selector_of(info_of(document()->findBlockByNumber(run.First).text()));
					auto       text     = std::string{ };
					const auto last     = run.Closed ? run.Last - 1 : run.Last;
					for (auto block = document()->findBlockByNumber(run.First + 1); block.isValid() && block.blockNumber() <= last; block = block.next()) {
						text += (block.blockNumber() == run.First + 1 ? "" : "\n") + block.text().toStdString();
					}
					const auto same = [&](const auto& aEntry) { return aEntry.first == selector && aEntry.second == text; };
					if (selector.empty() || text.empty() || std::ranges::any_of(Asked, same)
						|| std::ranges::any_of(Known, [&](const classified_block& aKnown) { return aKnown.Selector == selector && aKnown.Text == text; })) {
						continue;
					}
					Asked.emplace_back(selector, text);
					requests.push_back({ .Selector = selector, .Text = std::make_shared<const std::string>(std::move(text)), .Anchor = Anchor });
				}
				while (Asked.size() > known_blocks * 2U) {
					Asked.erase(Asked.begin());
				}
				if (!requests.empty()) {
					SyntaxDispatch(std::move(requests));
				}
			}

			/// \brief A code line's colours, from the newest classification
			/// of its block that has this line at this place.
			[[nodiscard]] auto colours_of(const QTextBlock& aBlock) const -> QList<QTextLayout::FormatRange>
			{
				if (!Theme) {
					return { };
				}
				auto index = std::size_t{ 0U };
				auto fence = aBlock.previous();
				while (fence.isValid() && fenced_code_highlighter::role_of(fence) == fenced_code_highlighter::line_role::code) {
					++index;
					fence = fence.previous();
				}
				if (!fence.isValid() || fenced_code_highlighter::role_of(fence) != fenced_code_highlighter::line_role::opening_fence) {
					return { };
				}
				const auto selector = selector_of(info_of(fence.text()));
				const auto line     = aBlock.text().toStdString();
				for (const auto& entry : Known) {
					if (entry.Selector != selector || index >= entry.Lines.size() || entry.Lines[index] != line) {
						continue;
					}
					auto begin = std::uint64_t{ 0U };
					for (auto at = std::size_t{ 0U }; at < index; ++at) {
						begin += entry.Lines[at].size() + 1U;
					}
					return code_syntax_format_ranges_at(entry.Classify, begin, bytes_of(line), Theme->Colors);
				}
				return { };
			}

			/// \brief Brings the caret into its block's box when it is in
			/// code.
			void reveal_caret()
			{
				const auto cursor = textCursor();
				const auto block  = cursor.block();
				if (!Code->run_of(block.blockNumber()) || block.layout()->lineCount() == 0) {
					return;
				}
				const auto line = block.layout()->lineForTextPosition(cursor.positionInBlock());
				if (line.isValid()) {
					Code->reveal(block, line.cursorToX(cursor.positionInBlock()));
				}
			}

			bool                     Fitting = false;
			int                      Maximum = reply_maximum;
			fenced_code_highlighter* Fences  = nullptr;
			composer_code_layout*    Code    = nullptr;
			/// The block a sideways gesture began over.
			std::optional<std::size_t> WheelRun;
			/// [[BPR-2355]]. The header's language pickers, by block.
			std::vector<quiet_tool_button*> Pickers;
			std::vector<std::size_t>        PickerRuns;
			/// [[BPR-2355]]. Syntax colouring.
			std::function<void(std::vector<application::markdown_code_syntax_request>)> SyntaxDispatch;
			std::optional<markdown_code_theme>                                          Theme;
			std::string                                                                 SuggestionSelector;
			std::string                                                                 Anchor;
			QTimer*                                                                     SyntaxTimer = nullptr;
			std::vector<std::pair<std::string, std::string>>                            Asked;
			std::vector<classified_block>                                               Known;
			std::vector<QScrollBar*>                                                    Bars;
			std::vector<std::size_t>                                                    BarRuns;
			QFont                                                                       CodeFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);

		public:
			/// RFC-BPR-0118. Adds the field's own items to its right-click menu.
			std::function<void(QMenu&)> ExtendMenu;

		protected:
			// [[BPR-2358]]. Claim Tab before the focus chain can handle it.
			auto event(QEvent* aEvent) -> bool override
			{
				if (aEvent->type() == QEvent::ShortcutOverride || aEvent->type() == QEvent::KeyPress) {
					const auto* const key = static_cast<QKeyEvent*>(aEvent);
					if ((key->key() == Qt::Key_Tab || key->key() == Qt::Key_Backtab)
						&& (key->modifiers() & ~Qt::ShiftModifier) == Qt::NoModifier) {
						if (const auto lines = selected_code_lines(textCursor())) {
							if (aEvent->type() == QEvent::KeyPress) {
								shift_code_lines(lines->first, lines->second, key->key() == Qt::Key_Backtab || key->modifiers().testFlag(Qt::ShiftModifier));
							}
							aEvent->accept();
							return true;
						}
					}
				}
				return QPlainTextEdit::event(aEvent);
			}

			void resizeEvent(QResizeEvent* aEvent) override
			{
				QPlainTextEdit::resizeEvent(aEvent);
				Code->set_box_width(viewport()->width());
				fit();
			}

			auto viewportEvent(QEvent* aEvent) -> bool override
			{
				const auto handled = QPlainTextEdit::viewportEvent(aEvent);
				if (aEvent->type() == QEvent::Resize) {
					Code->set_box_width(viewport()->width());
					sync_bars();
				}
				return handled;
			}

			void paintEvent(QPaintEvent* aEvent) override
			{
				paint_boxes(false);
				QPlainTextEdit::paintEvent(aEvent);
				paint_boxes(true);
			}

			/// [[BPR-2354]] (owner, 2026-11-21: "my sideways scrolling
			/// gestures are not scrolling it"). A sideways wheel or trackpad
			/// over a block wider than its box moves that block; a trackpad
			/// gesture stays with the block it began over, momentum
			/// included. It is taken only when it moved the block, so the
			/// drawer's latch passes a block at its end over. Anything else
			/// is the field's.
			void wheelEvent(QWheelEvent* aEvent) override
			{
				const auto pixels = aEvent->pixelDelta();
				const auto delta  = pixels.isNull() ? aEvent->angleDelta() : pixels;
				const auto phase  = aEvent->phase();
				if (phase == Qt::NoScrollPhase || phase == Qt::ScrollBegin || !WheelRun) {
					WheelRun.reset();
					const auto block = cursorForPosition(aEvent->position().toPoint()).block();
					if (const auto run = Code->run_of(block.blockNumber()); run && Code->runs()[*run].Room > 0.0) {
						WheelRun = run;
					}
				}
				if (std::abs(delta.x()) > std::abs(delta.y()) && WheelRun && *WheelRun < Code->runs().size()) {
					const auto before = Code->runs()[*WheelRun].Scroll;
					const auto step   = pixels.isNull() ? static_cast<qreal>(delta.x()) / 120.0 * 3.0 * QFontMetricsF{ CodeFont }.horizontalAdvance(QLatin1Char{ '0' }) : static_cast<qreal>(delta.x());
					Code->set_scroll(*WheelRun, before - step);
					aEvent->setAccepted(Code->runs()[*WheelRun].Scroll != before);
					return;
				}
				if (phase == Qt::ScrollBegin && delta.isNull()) {
					// A trackpad's gesture begins without movement; it is
					// decided by its first one.
					aEvent->ignore();
					return;
				}
				QPlainTextEdit::wheelEvent(aEvent);
			}

			/// A key that leaves the caret where it is still brings it into
			/// sight: End at the end of a line whose block shows its start,
			/// as a block does whose text arrived. A modifier alone is no
			/// such key.
			void keyPressEvent(QKeyEvent* aEvent) override
			{
				const auto key  = aEvent->key();
				const auto here = QPointer<QPlainTextEdit>{ this };
				QPlainTextEdit::keyPressEvent(aEvent);
				switch (key) {
				case Qt::Key_Shift:
				case Qt::Key_Control:
				case Qt::Key_Meta:
				case Qt::Key_Alt:
				case Qt::Key_AltGr:
				case Qt::Key_CapsLock: return;
				default:               break;
				}
				if (here != nullptr) {
					reveal_caret();
				}
			}

			void changeEvent(QEvent* aEvent) override
			{
				QPlainTextEdit::changeEvent(aEvent);
				if (Fences != nullptr && aEvent->type() == QEvent::PaletteChange) {
					Fences->set_style(CodeFont, quiet());
				}
			}

			void contextMenuEvent(QContextMenuEvent* aEvent) override
			{
				if (!ExtendMenu) {
					QPlainTextEdit::contextMenuEvent(aEvent);
					return;
				}
				auto* const menu = createStandardContextMenu(aEvent->pos());
				menu->setAttribute(Qt::WA_DeleteOnClose);
				ExtendMenu(*menu);
				menu->popup(aEvent->globalPos());
			}
		};

		/// \brief [[BPR-1775]]. ⌘↩ saves and Esc cancels in the comment
		/// editor, ahead of the window's own keys for them.
		class comment_edit_keys final : public QObject
		{
		public:
			comment_edit_keys(std::function<void()> aSave, std::function<void()> aCancel, QObject* aParent)
				: QObject{ aParent }
				, Save{ std::move(aSave) }
				, Cancel{ std::move(aCancel) }
			{
			}

		protected:
			auto eventFilter(QObject* aWatched, QEvent* aEvent) -> bool override
			{
				if (aEvent->type() != QEvent::ShortcutOverride && aEvent->type() != QEvent::KeyPress) {
					return QObject::eventFilter(aWatched, aEvent);
				}
				const auto* const key    = static_cast<QKeyEvent*>(aEvent);
				const auto        save   = (key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) && (key->modifiers() & Qt::ControlModifier) != 0;
				const auto        cancel = key->key() == Qt::Key_Escape && key->modifiers() == Qt::NoModifier;
				if (!save && !cancel) {
					return QObject::eventFilter(aWatched, aEvent);
				}
				if (aEvent->type() == QEvent::ShortcutOverride) {
					aEvent->accept();
					return true;
				}
				const auto act = save ? Save : Cancel;
				if (act) {
					act();
				}
				return true;
			}

		private:
			std::function<void()> Save;
			std::function<void()> Cancel;
		};

		/// \brief The editor's frame: a signal border with a soft glow.
		class reply_frame final : public QWidget
		{
		public:
			reply_frame(QColor aSignal, QColor aSurface, QWidget* aParent)
				: QWidget{ aParent }
				, Signal{ std::move(aSignal) }
				, Surface{ std::move(aSurface) }
			{
				setObjectName(QStringLiteral("threadReplyEditor"));
			}

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto box = QRectF{ rect() }.adjusted(3.0, 3.0, -3.0, -3.0);
				painter.setPen(QPen{ with_alpha(Signal, 0.22), 4.0 });
				painter.setBrush(Qt::NoBrush);
				painter.drawRoundedRect(box, 7.0, 7.0);
				painter.setPen(QPen{ Signal, 1.0 });
				painter.setBrush(Surface);
				painter.drawRoundedRect(box, 7.0, 7.0);
			}

		private:
			QColor Signal;
			QColor Surface;
		};

		/// \brief Draws the composer's label chip as the drawer's quiet pill:
		/// a hairline in the rule colour on a tint of the panel, its mark and
		/// name in the secondary ink, and the signal colour when it has focus.
		/// \brief [[BPR-2271]]. A suggestion draft's rows: unwrapped, and
		/// scrolling sideways by themselves as a post's wide code does (the
		/// owner: "Suggested changes diffs in the comments drawer should
		/// scroll like code blocks there do").
		/// \details A sideways wheel, Shift-wheel or trackpad moves the rows,
		/// and Left, Right, Home and End do while they have focus; a vertical
		/// wheel belongs to the drawer. Only rows wider than the box take focus.
		class suggestion_change_rows final : public QAbstractScrollArea
		{
		public:
			suggestion_change_rows(const open_card_style& aStyle, QWidget* aParent)
				: QAbstractScrollArea{ aParent }
				, Style{ aStyle }
			{
				setObjectName(QStringLiteral("threadDraftChangeRows"));
				setAccessibleName(QStringLiteral("Changed lines"));
				setFrameShape(QFrame::NoFrame);
				setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
				setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
				setAutoFillBackground(false);
				viewport()->setAutoFillBackground(false);
				setFocusPolicy(Qt::NoFocus);
				horizontalScrollBar()->setSingleStep(std::max(1, 2 * QFontMetrics{ Style.CodeFont }.horizontalAdvance(QLatin1Char{ '0' })));
			}

			void present(const std::optional<core::suggested_change>& aChange, const bool aInCode)
			{
				Change = aChange;
				InCode = aInCode;
				Texts.clear();
				if (Change.has_value() && !Change->unchanged()) {
					for (const auto* const side : { &Change->Removed, &Change->Added }) {
						for (const auto& line : *side) {
							auto text = QString::fromStdString(line);
							text.replace(QLatin1Char{ '\t' }, QStringLiteral("    "));
							Texts.push_back(text);
						}
					}
				}
				refresh_range();
				viewport()->update();
			}

			/// \brief The rows' height: one code line each.
			[[nodiscard]] auto rows_height() const -> int
			{
				const auto rows = !Change.has_value() || Change->unchanged() ? 1 : static_cast<int>(Texts.size());
				return std::max(1, rows) * row_height();
			}

			/// \brief The room a horizontal scroll bar takes at a box width,
			/// as a post's reader counts it: its height when the rows are
			/// wider and it takes room, a little when it lies over them.
			[[nodiscard]] auto bar_room(const int aWidth) const -> int
			{
				if (content_width() <= aWidth) {
					return 0;
				}
				const auto transient = style()->styleHint(QStyle::SH_ScrollBar_Transient, nullptr, horizontalScrollBar()) != 0;
				return transient ? 4 : horizontalScrollBar()->sizeHint().height();
			}

			/// \brief The widest row with its sign and margins.
			[[nodiscard]] auto content_width() const -> int
			{
				if (!Change.has_value() || Change->unchanged()) {
					return 0;
				}
				const auto metrics = QFontMetrics{ Style.CodeFont };
				auto       widest  = 0;
				for (const auto& text : Texts) {
					widest = std::max(widest, metrics.horizontalAdvance(text));
				}
				return text_left + widest + text_margin;
			}

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				if (!Change.has_value()) {
					return;
				}
				auto        painter = QPainter{ viewport() };
				const auto& colours = Style.Colours;
				const auto  width   = viewport()->width();
				const auto  row     = row_height();
				auto        y       = 0;
				if (Change->unchanged()) {
					const auto caption = scaled(font(), 0.92);
					painter.setFont(caption);
					painter.setPen(colours.Faint);
					painter.drawText(QRect{ 8, y, width - 16, row }, Qt::AlignLeft | Qt::AlignVCenter,
									 QFontMetrics{ caption }.elidedText(InCode ? QStringLiteral("No change yet. Type it in the code; it shows here.")
																			   : QStringLiteral("Edit the lines in the block above; the change shows here."),
																		Qt::ElideRight, std::max(0, width - 16)));
					return;
				}
				// The rows scroll; their fills run the whole row, at least
				// the box's width.
				const auto shift = -horizontalScrollBar()->value();
				const auto span  = std::max(width, content_width());
				painter.setFont(Style.CodeFont);
				// Red and green held to the panel, as a diff's own rows are.
				const auto removedInk = colours.Dark ? QColor{ 0xFF, 0x9C, 0x94 } : QColor{ 0xB4, 0x23, 0x18 };
				const auto addedInk   = colours.Dark ? QColor{ 0x6F, 0xD5, 0x8A } : QColor{ 0x1A, 0x7F, 0x37 };
				auto       index      = std::size_t{ 0U };
				const auto line       = [&](const QColor& aInk, const QChar aSign) {
					auto fill = aInk;
					fill.setAlphaF(colours.Dark ? 0.16F : 0.10F);
					painter.fillRect(QRect{ shift, y, span, row }, fill);
					painter.setPen(aInk);
					painter.drawText(QRect{ shift + 8, y, 12, row }, Qt::AlignLeft | Qt::AlignVCenter, QString{ aSign });
					painter.drawText(QRect{ shift + text_left, y, span - text_left, row }, Qt::AlignLeft | Qt::AlignVCenter, Texts[index++]);
					y += row;
				};
				for (std::size_t removed = 0U; removed < Change->Removed.size(); ++removed) {
					line(removedInk, QChar{ 0x2212 });
				}
				for (std::size_t added = 0U; added < Change->Added.size(); ++added) {
					line(addedInk, QLatin1Char{ '+' });
				}
			}

			void resizeEvent(QResizeEvent* aEvent) override
			{
				QAbstractScrollArea::resizeEvent(aEvent);
				refresh_range();
			}

			void scrollContentsBy(int /*aX*/, int /*aY*/) override { viewport()->update(); }

			void wheelEvent(QWheelEvent* aEvent) override
			{
				// As a post's reader in place: a vertical wheel is the drawer's.
				const auto delta = aEvent->pixelDelta().isNull() ? aEvent->angleDelta() : aEvent->pixelDelta();
				if (std::abs(delta.y()) >= std::abs(delta.x())) {
					aEvent->ignore();
					return;
				}
				auto* const bar = horizontalScrollBar();
				if (!aEvent->pixelDelta().isNull()) {
					bar->setValue(bar->value() - aEvent->pixelDelta().x());
					aEvent->accept();
					return;
				}
				QAbstractScrollArea::wheelEvent(aEvent);
				aEvent->accept();
			}

			void keyPressEvent(QKeyEvent* aEvent) override
			{
				auto* const bar = horizontalScrollBar();
				switch (aEvent->key()) {
				case Qt::Key_Home:
					bar->setValue(bar->minimum());
					aEvent->accept();
					return;
				case Qt::Key_End:
					bar->setValue(bar->maximum());
					aEvent->accept();
					return;
				default:
					QAbstractScrollArea::keyPressEvent(aEvent);
				}
			}

			void focusInEvent(QFocusEvent* aEvent) override
			{
				QAbstractScrollArea::focusInEvent(aEvent);
				if (parentWidget() != nullptr) {
					parentWidget()->update();
				}
			}

			void focusOutEvent(QFocusEvent* aEvent) override
			{
				QAbstractScrollArea::focusOutEvent(aEvent);
				if (parentWidget() != nullptr) {
					parentWidget()->update();
				}
			}

		private:
			static constexpr int text_left   = 22;
			static constexpr int text_margin = 8;

			[[nodiscard]] auto row_height() const -> int { return QFontMetrics{ Style.CodeFont }.lineSpacing() + 2; }

			void refresh_range()
			{
				auto* const bar   = horizontalScrollBar();
				const auto  room  = viewport()->width();
				const auto  range = std::max(0, content_width() - room);
				bar->setRange(0, range);
				bar->setPageStep(std::max(1, room));
				// Only rows that scroll are worth a stop for the keyboard.
				setFocusPolicy(range > 0 ? Qt::StrongFocus : Qt::NoFocus);
			}

			open_card_style                       Style;
			std::optional<core::suggested_change> Change;
			std::vector<QString>                  Texts;
			bool                                  InCode = false;
		};

		/// \brief [[BPR-1212]]. What a suggestion draft changes: the lines its
		/// block removes and the lines it adds, under the draft's field.
		/// \details [[BPR-2271]]. Its caption and box are painted here; its
		/// rows are their own sideways scrolling area inside the box.
		class suggestion_change_view final : public QWidget
		{
		public:
			suggestion_change_view(const open_card_style& aStyle, QWidget* aParent)
				: QWidget{ aParent }
				, Style{ aStyle }
				, Rows{ new suggestion_change_rows{ aStyle, this } }
			{
				setObjectName(QStringLiteral("threadDraftChange"));
				setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
				setFocusPolicy(Qt::NoFocus);
			}

			void present(const std::optional<core::suggested_change>& aChange, const QString& aLines, const bool aInCode = false)
			{
				if (Change == aChange && Lines == aLines && InCode == aInCode) {
					return;
				}
				Change     = aChange;
				Lines      = aLines;
				InCode     = aInCode;
				auto words = QString{ };
				if (Change.has_value()) {
					if (Change->unchanged()) {
						// [[RFC-BPR-0090]]. Written in the code, the change is typed there.
						words = InCode ? QStringLiteral("Suggests a change to %1. Type it in the code; the change shows here.").arg(Lines.toLower())
									   : QStringLiteral("Suggests a change to %1. Edit the lines in the block; the change shows here.").arg(Lines.toLower());
					} else {
						words = QStringLiteral("What it changes in %1: removes %2, adds %3.").arg(Lines.toLower()).arg(Change->Removed.size()).arg(Change->Added.size());
					}
				}
				setAccessibleName(QStringLiteral("What it changes"));
				setAccessibleDescription(words);
				setToolTip(words);
				Rows->setAccessibleDescription(words);
				Rows->present(Change, InCode);
				setVisible(Change.has_value());
				arrange();
				updateGeometry();
				update();
			}

			[[nodiscard]] auto hasHeightForWidth() const -> bool override
			{
				return true;
			}

			[[nodiscard]] auto heightForWidth(int aWidth) const -> int override
			{
				if (!Change.has_value()) {
					return 0;
				}
				return caption_height() + 6 + 1 + Rows->rows_height() + Rows->bar_room(std::max(0, aWidth - 2)) + 1;
			}

			[[nodiscard]] auto sizeHint() const -> QSize override
			{
				return { 200, heightForWidth(200) };
			}

		protected:
			void resizeEvent(QResizeEvent* aEvent) override
			{
				QWidget::resizeEvent(aEvent);
				arrange();
			}

			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				if (!Change.has_value()) {
					return;
				}
				auto        painter = QPainter{ this };
				const auto& colours = Style.Colours;
				painter.setRenderHint(QPainter::Antialiasing, true);
				auto caption = scaled(font(), 0.92);
				painter.setFont(caption);
				painter.setPen(colours.Faint);
				paint_conversation_glyph(painter, QRectF{ 0.0, (caption_height() - 12) / 2.0, 12.0, 12.0 }, conversation_glyph::suggest, colours.Faint);
				const auto title = Change->unchanged() ? QStringLiteral("Suggests a change to %1").arg(Lines.toLower())
													   : QStringLiteral("What it changes in %1").arg(Lines.toLower());
				painter.drawText(QRect{ 16, 0, width() - 16, caption_height() }, Qt::AlignLeft | Qt::AlignVCenter,
								 QFontMetrics{ caption }.elidedText(title, Qt::ElideRight, std::max(0, width() - 16)));
				const auto top = caption_height() + 6;
				const auto box = QRectF{ 0.5, top + 0.5, width() - 1.0, height() - top - 1.0 };
				// The box, in the signal colour while its rows have focus.
				painter.setPen(QPen{ Rows->hasFocus() ? colours.Signal : colours.Rule, 1.0 });
				painter.setBrush(colours.CodeBackground.isValid() ? colours.CodeBackground : colours.Panel);
				painter.drawRoundedRect(box, 6.0, 6.0);
			}

		private:
			[[nodiscard]] auto caption_height() const -> int
			{
				return std::max(16, QFontMetrics{ scaled(font(), 0.92) }.height());
			}

			void arrange()
			{
				// Inside the box's hairline; its rounded corners are the
				// rows' first and last fills' only overlap, a pixel each.
				const auto top = caption_height() + 6 + 1;
				Rows->setGeometry(1, top, std::max(1, width() - 2), std::max(1, height() - top - 1));
			}

			open_card_style                       Style;
			suggestion_change_rows*               Rows = nullptr;
			std::optional<core::suggested_change> Change;
			QString                               Lines;
			bool                                  InCode = false;
		};

		void style_reply_chip(QToolButton& aChip, const open_card_style& aStyle)
		{
			const auto& colours = aStyle.Colours;
			aChip.setAutoRaise(false);
			aChip.setFont(semibold(scaled(aChip.font(), 0.92)));
			aChip.setStyleSheet(QStringLiteral("QToolButton { border: 1px solid %1; border-radius: 6px; background: %2; color: %3; padding: 2px 8px 2px 4px; }"
											   "QToolButton:hover { background: %4; }"
											   "QToolButton:pressed { background: %4; }"
											   "QToolButton:focus { border-color: %5; }"
											   "QToolButton:disabled { color: %6; }")
									.arg(colours.Rule.name(), mix(colours.Panel, colours.Ink, 0.04).name(), colours.Ink2.name(),
										 mix(colours.Panel, colours.Ink, 0.09).name(), colours.Signal.name(), colours.Faint.name()));
		}

		/// \brief A quiet button on the card's own colour.
		/// \details The owner, 2026-11-10: under the macOS style a plain
		/// auto-raise tool button wore a native bezel in the system
		/// appearance's grey, so a dark profile on a light system showed
		/// light marks on pale squares. Its faces come from the card's
		/// palette instead, in every style.
		[[nodiscard]] auto card_button(QWidget* const aParent) -> quiet_tool_button*
		{
			auto* const button = new quiet_tool_button{ aParent };
			button->set_surface(QPalette::Base);
			return button;
		}

		[[nodiscard]] auto tool(QWidget* aParent, const QString& aName, const QString& aTip, const conversation_glyph aGlyph, const QPalette& aPalette) -> QToolButton*
		{
			auto* const button = card_button(aParent);
			button->setObjectName(aName);
			button->setAutoRaise(true);
			button->setFocusPolicy(Qt::StrongFocus);
			button->setIcon(conversation_icon(aGlyph, aPalette));
			button->setProperty("conversationGlyph", static_cast<int>(aGlyph));
			button->setIconSize(QSize{ 16, 16 });
			button->setToolButtonStyle(Qt::ToolButtonIconOnly);
			button->setToolTip(aTip);
			button->setAccessibleName(aTip.section(QStringLiteral("  "), 0, 0));
			button->setCursor(Qt::ArrowCursor);
			return button;
		}

		/// \brief The header's line link: "Line 40", or a thread's number,
		/// with the target glyph before it.
		///
		/// \details The owner, 2026-11-10, on macOS in Dark: the draft's
		/// "Line 329" was blue on a light grey face. A plain `QToolButton`
		/// is drawn by the platform style, and macOS gives it a native
		/// bezel in the system appearance's grey, whatever the profile's
		/// ink. The link draws itself on the card instead, in every style:
		/// no face at rest, hovered or pressed (the words are underlined),
		/// so its ink reads on the card's own colour, and a focus ring
		/// while keyboard focus is on it. Qt still owns its signals, focus,
		/// keyboard activation and accessibility.
		class line_link final : public QToolButton
		{
		public:
			explicit line_link(QWidget* const aParent)
				: QToolButton{ aParent }
			{
				setAttribute(Qt::WA_Hover, true);
				setAutoRaise(true);
				setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
			}

			/// \brief The words' ink; the palette's button text when unset.
			void set_ink(const QColor& aInk)
			{
				Ink = aInk;
				update();
			}

			[[nodiscard]] auto sizeHint() const -> QSize override
			{
				const auto content = chip_content_size(*this, iconSize(), !icon().isNull());
				return QSize{ (2 * chip_padding) + content.width(), content.height() + 6 };
			}

			[[nodiscard]] auto minimumSizeHint() const -> QSize override
			{
				return sizeHint();
			}

		protected:
			void focusInEvent(QFocusEvent* const aEvent) override
			{
				update_button_keyboard_focus(KeyboardFocus, *aEvent);
				QToolButton::focusInEvent(aEvent);
			}

			void changeEvent(QEvent* const aEvent) override
			{
				QToolButton::changeEvent(aEvent);
				if (aEvent->type() == QEvent::FontChange || aEvent->type() == QEvent::StyleChange) {
					updateGeometry();
				}
			}

			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto box = QRectF{ rect() }.adjusted(0.5, 0.5, -0.5, -0.5);
				if (isEnabled() && hasFocus() && KeyboardFocus) {
					const auto inset = focus_ring_width / 2.0;
					painter.setPen(QPen{ focus_ring_colour(palette(), QPalette::Base), focus_ring_width });
					painter.setBrush(Qt::NoBrush);
					painter.drawRoundedRect(box.adjusted(inset, inset, -inset, -inset), 3.0, 3.0);
				}
				const auto content = rect().adjusted(chip_padding, 0, -chip_padding, 0);
				const auto extent  = chip_content_size(*this, iconSize(), !icon().isNull());
				auto       place   = QRect{ content.left() + std::max(0, (content.width() - extent.width()) / 2), content.top(), extent.width(), content.height() };
				if (!icon().isNull()) {
					const auto image = icon().pixmap(iconSize(), devicePixelRatioF(), isEnabled() ? QIcon::Normal : QIcon::Disabled);
					const auto spot  = QRect{ place.left(), place.top() + ((place.height() - iconSize().height()) / 2), iconSize().width(), iconSize().height() };
					style()->drawItemPixmap(&painter, QStyle::visualRect(layoutDirection(), rect(), spot), Qt::AlignCenter, image);
					place.setLeft(place.left() + iconSize().width() + chip_icon_gap);
				}
				auto words = font();
				words.setUnderline(isEnabled() && (underMouse() || isDown()));
				painter.setFont(words);
				painter.setPen(!isEnabled() ? palette().color(QPalette::Disabled, QPalette::ButtonText) : Ink.value_or(palette().color(QPalette::Active, QPalette::ButtonText)));
				painter.drawText(QStyle::visualRect(layoutDirection(), rect(), place), static_cast<int>(Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine | Qt::TextHideMnemonic), text());
			}

		private:
			std::optional<QColor> Ink;
			bool                  KeyboardFocus = false;
		};

		/// \brief [[BPR-1757]]. A header word that gives up its room
		/// before the words beside it: it elides, says itself whole in its
		/// tooltip while shortened, and shows nothing rather than a lone
		/// ellipsis. Its text and accessible name stay whole.
		class yielding_label final : public QLabel
		{
		public:
			yielding_label(const QString& aText, QWidget* const aParent)
				: QLabel{ aText, aParent }
			{
				setTextFormat(Qt::PlainText);
				setAccessibleName(aText);
			}

			[[nodiscard]] auto minimumSizeHint() const -> QSize override
			{
				return QSize{ 0, QLabel::minimumSizeHint().height() };
			}

		protected:
			void resizeEvent(QResizeEvent* const aEvent) override
			{
				QLabel::resizeEvent(aEvent);
				setToolTip(shown() == text() ? QString{ } : text());
			}

			void paintEvent(QPaintEvent* const /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				style()->drawItemText(&painter, contentsRect(), static_cast<int>(alignment()), palette(), isEnabled(), shown(), foregroundRole());
			}

		private:
			[[nodiscard]] auto shown() const -> QString
			{
				const auto words = fontMetrics().elidedText(text(), Qt::ElideRight, std::max(0, contentsRect().width()));
				return words == QStringLiteral("…") ? QString{ } : words;
			}
		};
	} // namespace

	auto note_colours_of(const QPalette& aPalette, const QColor& aNew, const QColor& aRoute, const core::appearance_variant aVariant) -> note_colours
	{
		auto       colours = note_colours{ };
		const auto ink     = aPalette.color(QPalette::Active, QPalette::Text);
		const auto base    = aPalette.color(QPalette::Active, QPalette::Base);
		colours.Dark       = base.lightness() < 128;
		colours.Ink        = ink;
		colours.Ink2       = mix(ink, base, 0.28);
		colours.Faint      = aPalette.color(QPalette::Active, QPalette::PlaceholderText);
		colours.Rule       = mix(ink, base, 0.86);
		colours.Rule2      = mix(ink, base, 0.74);
		colours.Panel      = base;
		colours.Drawer     = aPalette.color(QPalette::Active, QPalette::Window);
		colours.Hover      = mix(base, ink, 0.035);
		colours.New        = aNew;
		colours.OnNew      = aNew.lightness() > 150 ? QColor{ 0x0D, 0x11, 0x17 } : QColor{ Qt::white };
		colours.Route      = aRoute;
		colours.RouteSoft  = with_alpha(aRoute, colours.Dark ? 0.24 : 0.16);
		colours.RouteLine  = mix(aRoute, base, 0.55);
		colours.Ok         = colours.Dark ? QColor{ 0x3F, 0xB9, 0x50 } : QColor{ 0x1A, 0x7F, 0x37 };
		colours.Signal     = aPalette.color(QPalette::Active, QPalette::Highlight);
		{
			// Chosen 15% above the floor: the words are small and thin, and
			// under grayscale antialiasing (Linux) no pixel of a stem reaches
			// the colour itself; drawn, they read about 10% below the colour
			// chosen ("Draft" at 4.5:1 drew at 4.14:1, at 7.63:1 at 6.89:1).
			const auto text    = core::minimum_contrast_hundredths(core::contrast_kind::text, aVariant);
			const auto floor   = text + (text * 15U) / 100U;
			const auto grounds = std::array{
				core::contrast_ground{ .Colour = to_appearance_color(colours.Drawer), .MinimumHundredths = floor },
				core::contrast_ground{ .Colour = to_appearance_color(colours.Panel), .MinimumHundredths = floor },
			};
			auto signal         = to_appearance_color(colours.Signal);
			signal.Alpha        = 255U;
			const auto readable = to_presentation_color(core::readable_signal_ink(signal, grounds));
			// A blue stays a blue. High Contrast Light's selection yellow
			// would turn the defect red, a different state's colour, so the
			// words take the drawer's own ink there instead.
			const auto from   = colours.Signal.hslHue();
			const auto to     = readable.hslHue();
			const auto shift  = from < 0 || to < 0 ? 0 : std::min(std::abs(from - to), 360 - std::abs(from - to));
			colours.SignalInk = shift <= signal_ink_hue_shift ? readable : aPalette.color(QPalette::Active, QPalette::WindowText);
		}
		return colours;
	}

	void paint_avatar(QPainter& aPainter, const QRectF& aBox, const QString& aLogin, const bool aMine, const note_colours& aColours, const QFont& aFont)
	{
		// [[BPR-1583]]. The one avatar every surface draws a person with.
		paint_identity_avatar(aPainter, aBox, { .Identity = aLogin, .Ring = aMine ? aColours.Faint : QColor{ } },
							  { .Window = aColours.Drawer, .Base = aColours.Panel }, aFont);
	}

	auto shown_author(const QString& aLogin) -> QString
	{
		return aLogin.isEmpty() ? QStringLiteral("Unknown author") : aLogin;
	}

	post_tool::post_tool(const conversation_glyph aGlyph, const note_colours& aColours, QWidget* const aParent)
		: QAbstractButton{ aParent }
		, Glyph{ aGlyph }
		, Colours{ aColours }
	{
		setFocusPolicy(Qt::StrongFocus);
		setCursor(Qt::PointingHandCursor);
		setAttribute(Qt::WA_Hover, true);
		anchor_tooltips(*this);
	}

	void post_tool::set_glyph(const conversation_glyph aGlyph)
	{
		Glyph = aGlyph;
		update();
	}

	void post_tool::set_revealed(const bool aRevealed)
	{
		if (Revealed != aRevealed) {
			Revealed = aRevealed;
			update();
		}
	}

	void post_tool::set_on(const bool aOn)
	{
		if (On != aOn) {
			On = aOn;
			update();
		}
	}

	auto post_tool::revealed() const noexcept -> bool
	{
		return Revealed || On || hasFocus();
	}

	auto post_tool::sizeHint() const -> QSize
	{
		return { 22, 22 };
	}

	void post_tool::paintEvent(QPaintEvent* /*aEvent*/)
	{
		// Out of the way until the post is hovered or holds focus: every post
		// has them, and the conversation is what is read.
		if (!revealed()) {
			return;
		}
		auto painter = QPainter{ this };
		painter.setRenderHint(QPainter::Antialiasing, true);
		const auto box = QRectF{ rect() }.adjusted(1.0, 1.0, -1.0, -1.0);
		if (On || underMouse() || isDown()) {
			painter.setPen(Qt::NoPen);
			painter.setBrush(On ? with_alpha(Colours.Signal, Colours.Dark ? 0.26 : 0.14) : Colours.Hover);
			painter.drawRoundedRect(box, 5.0, 5.0);
		}
		const auto ink  = On ? Colours.Signal : (underMouse() ? Colours.Ink : Colours.Faint);
		const auto side = 14.0;
		paint_conversation_glyph(painter, QRectF{ (width() - side) / 2.0, (height() - side) / 2.0, side, side }, Glyph, ink);
		if (hasFocus()) {
			painter.setPen(QPen{ Colours.Signal, 1.5 });
			painter.setBrush(Qt::NoBrush);
			painter.drawRoundedRect(box, 5.0, 5.0);
		}
	}

	namespace {
		/// [[BPR-1806]]. The plate's measures: its padding, the route
		/// marker's diameter, and the gap before the title.
		constexpr int   plate_padding = 8;
		constexpr int   plate_marker  = 22;
		constexpr int   plate_gap     = 10;
		constexpr int   plate_text    = plate_padding + plate_marker + plate_gap;
		constexpr int   plate_below   = 6;
		constexpr qreal plate_radius  = 6.0;

		/// \brief [[BPR-1806]]. Open in tour: quiet words that answer the
		/// pointer and show focus, as the post's tools do.
		class tour_open_button final : public QAbstractButton
		{
		public:
			tour_open_button(const note_colours& aColours, QWidget* aParent)
				: QAbstractButton{ aParent }
				, Colours{ aColours }
			{
				setObjectName(QStringLiteral("threadPostTourOpen"));
				setText(QStringLiteral("Open in tour"));
				setFocusPolicy(Qt::StrongFocus);
				setCursor(Qt::PointingHandCursor);
				setAttribute(Qt::WA_Hover, true);
				anchor_tooltips(*this);
			}
			[[nodiscard]] auto sizeHint() const -> QSize override
			{
				const auto metrics = QFontMetrics{ semibold(scaled(font(), 0.92)) };
				return { metrics.horizontalAdvance(text()) + 16, metrics.height() + 6 };
			}

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto box = QRectF{ rect() }.adjusted(1.0, 1.0, -1.0, -1.0);
				painter.setPen(QPen{ Colours.RouteLine, 1.0 });
				painter.setBrush(underMouse() || isDown() ? Colours.Hover : Colours.Panel);
				painter.drawRoundedRect(box, 5.0, 5.0);
				painter.setFont(semibold(scaled(font(), 0.92)));
				painter.setPen(underMouse() ? Colours.Ink : Colours.Ink2);
				painter.drawText(rect(), Qt::AlignCenter, text());
				if (hasFocus()) {
					painter.setPen(QPen{ Colours.Signal, 1.5 });
					painter.setBrush(Qt::NoBrush);
					painter.drawRoundedRect(box, 5.0, 5.0);
				}
			}

		private:
			note_colours Colours;
		};

		/// [[BPR-1810]]. The stepper's chevrons: round ends of the pill that
		/// holds the badge.
		constexpr int plate_step = 22;

		/// \brief [[BPR-1810]]. A chevron at one end of the stop's stepper: a
		/// quiet round wash under the pointer, the focus ring the post's tools
		/// draw, and faint ink while there is no stop to step to.
		class tour_step_button final : public QAbstractButton
		{
		public:
			tour_step_button(const bool aForward, const note_colours& aColours, QWidget* aParent)
				: QAbstractButton{ aParent }
				, Forward{ aForward }
				, Colours{ aColours }
			{
				setObjectName(aForward ? QStringLiteral("threadPostTourNext") : QStringLiteral("threadPostTourPrevious"));
				setFocusPolicy(Qt::StrongFocus);
				setCursor(Qt::PointingHandCursor);
				setAttribute(Qt::WA_Hover, true);
				anchor_tooltips(*this);
			}
			[[nodiscard]] auto sizeHint() const -> QSize override
			{
				return { plate_step, plate_step };
			}

		protected:
			void keyPressEvent(QKeyEvent* const aEvent) override
			{
				// Return steps as Space does: the chevron is a link along the route.
				if (aEvent->key() == Qt::Key_Return || aEvent->key() == Qt::Key_Enter) {
					if (isEnabled()) {
						click();
					}
					aEvent->accept();
					return;
				}
				QAbstractButton::keyPressEvent(aEvent);
			}
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto box = QRectF{ rect() }.adjusted(2.0, 2.0, -2.0, -2.0);
				if (isEnabled() && (underMouse() || isDown())) {
					painter.setPen(Qt::NoPen);
					painter.setBrush(isDown() ? with_alpha(Colours.Route, Colours.Dark ? 0.30 : 0.22) : with_alpha(Colours.Route, Colours.Dark ? 0.20 : 0.14));
					painter.drawEllipse(box);
				}
				const auto ink = !isEnabled() ? with_alpha(Colours.Ink2, 0.32) : underMouse() ? Colours.Ink
																							  : Colours.Ink2;
				auto       pen = QPen{ ink, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin };
				painter.setPen(pen);
				painter.setBrush(Qt::NoBrush);
				const auto centre = QRectF{ rect() }.center();
				const auto arm    = 3.4;
				const auto lean   = Forward ? 1.0 : -1.0;
				// The chevron's point leads the way it steps.
				auto chevron = QPainterPath{ };
				chevron.moveTo(centre.x() - lean * arm * 0.55, centre.y() - arm);
				chevron.lineTo(centre.x() + lean * arm * 0.55, centre.y());
				chevron.lineTo(centre.x() - lean * arm * 0.55, centre.y() + arm);
				painter.drawPath(chevron);
				if (hasFocus()) {
					painter.setPen(QPen{ Colours.Signal, 1.5 });
					painter.drawEllipse(QRectF{ rect() }.adjusted(1.0, 1.0, -1.0, -1.0));
				}
			}

		private:
			bool         Forward = false;
			note_colours Colours;
		};

		/// [[BPR-1810]]. What a chevron says: the stop it reaches, or why it
		/// reaches none.
		void describe_step(QAbstractButton& aButton, const bool aForward, const core::published_tour_stop& aStop, const std::optional<tour_stop_neighbour>& aReached)
		{
			const auto direction = aForward ? QStringLiteral("Next stop") : QStringLiteral("Previous stop");
			if (aReached.has_value()) {
				const auto title = QString::fromStdString(aReached->Title);
				aButton.setToolTip(QStringLiteral("%1: %2").arg(direction, title));
				aButton.setAccessibleName(QStringLiteral("%1: %2").arg(direction, title));
				aButton.setAccessibleDescription(QStringLiteral("Opens stop %1 of the tour").arg(aReached->Ordinal));
				aButton.setEnabled(true);
				return;
			}
			const auto linked = aForward ? aStop.Next.has_value() : aStop.Previous.has_value();
			const auto why    = !linked ? (aForward ? QStringLiteral("This is the tour's last stop") : QStringLiteral("This is the tour's first stop"))
										: QStringLiteral("Stop %1 is not among these comments").arg(aForward ? aStop.Ordinal + 1U : aStop.Ordinal - 1U);
			aButton.setToolTip(why);
			aButton.setAccessibleName(direction);
			aButton.setAccessibleDescription(why);
			aButton.setEnabled(false);
		}
	}

	tour_stop_plate::tour_stop_plate(const core::published_tour_stop& aStop, const std::optional<std::size_t> aCount, const std::optional<tour_stop_neighbour>& aPrevious,
									 const std::optional<tour_stop_neighbour>& aNext, const note_colours& aColours, const bool aOpenOffered, QWidget* const aParent)
		: QWidget{ aParent }
		, Stop{ aStop }
		, Count{ aCount }
		, Colours{ aColours }
	{
		setObjectName(QStringLiteral("threadPostTourStop"));
		const auto badge = tour_stop_badge(Stop, Count);
		setAccessibleName(QStringLiteral("Tour stop: %1").arg(QString::fromStdString(Stop.Title)));
		setAccessibleDescription(badge);
		setToolTip(QStringLiteral("%1 of the pull request's tour").arg(badge));
		setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
		// [[BPR-1810]]. A stop of a longer tour steps along it; created
		// before Open in tour, so Tab reaches Previous, Next, then Open.
		if (Stop.Previous.has_value() || Stop.Next.has_value()) {
			Previous = new tour_step_button{ false, Colours, this };
			Next     = new tour_step_button{ true, Colours, this };
			describe_step(*Previous, false, Stop, aPrevious);
			describe_step(*Next, true, Stop, aNext);
			for (auto* const button : { Previous, Next }) {
				connect(button, &QAbstractButton::clicked, this, [this, forward = button == Next] {
					const auto requested = StepRequested;
					if (requested) {
						requested(forward);
					}
				});
			}
		}
		if (aOpenOffered) {
			Open = new tour_open_button{ Colours, this };
			Open->setToolTip(QStringLiteral("Open this stop in the Tour tab, beside its code"));
			Open->setAccessibleName(QStringLiteral("Open stop %1 in the tour").arg(Stop.Ordinal));
			connect(Open, &QAbstractButton::clicked, this, [this] {
				const auto requested = OpenRequested;
				if (requested) {
					requested();
				}
			});
		}
	}

	auto tour_stop_plate::title_font() const -> QFont
	{
		return semibold(font());
	}

	auto tour_stop_plate::badge_font() const -> QFont
	{
		return scaled(font(), 0.92);
	}

	auto tour_stop_plate::hasHeightForWidth() const -> bool
	{
		return true;
	}

	auto tour_stop_plate::heightForWidth(const int aWidth) const -> int
	{
		const auto text   = std::max(40, aWidth - plate_text - plate_padding);
		const auto title  = QFontMetrics{ title_font() }.boundingRect(QRect{ 0, 0, text, 10000 }, Qt::TextWordWrap, QString::fromStdString(Stop.Title)).height();
		const auto button = Open != nullptr ? Open->sizeHint().height() : 0;
		const auto step   = Previous != nullptr ? plate_step : 0;
		const auto badge  = std::max({ QFontMetrics{ badge_font() }.height(), button, step });
		return std::max(plate_padding + title + 2 + badge + plate_padding, plate_padding * 2 + plate_marker);
	}

	auto tour_stop_plate::badge_top() const -> int
	{
		const auto text = std::max(40, width() - plate_text - plate_padding);
		return plate_padding + QFontMetrics{ title_font() }.boundingRect(QRect{ 0, 0, text, 10000 }, Qt::TextWordWrap, QString::fromStdString(Stop.Title)).height() + 2;
	}

	auto tour_stop_plate::stepper_rect() const -> QRect
	{
		if (Previous == nullptr) {
			return { };
		}
		const auto row  = height() - plate_padding - badge_top();
		const auto end  = Open != nullptr ? Open->x() - 8 : width() - plate_padding;
		const auto room = std::max(0, end - plate_text - 2 * plate_step);
		const auto text = std::min(room, QFontMetrics{ badge_font() }.horizontalAdvance(tour_stop_badge(Stop, Count)) + 4);
		return { plate_text - 2, badge_top() + (row - plate_step) / 2, 2 * plate_step + text, plate_step };
	}

	auto tour_stop_plate::previous_button() const noexcept -> QAbstractButton*
	{
		return Previous;
	}

	auto tour_stop_plate::next_button() const noexcept -> QAbstractButton*
	{
		return Next;
	}

	auto tour_stop_plate::sizeHint() const -> QSize
	{
		const auto width = std::max(200, this->width());
		return { width, heightForWidth(width) };
	}

	auto tour_stop_plate::marker_rect() const -> QRectF
	{
		return QRectF{ static_cast<qreal>(plate_padding), static_cast<qreal>(plate_padding), static_cast<qreal>(plate_marker), static_cast<qreal>(plate_marker) };
	}

	auto tour_stop_plate::open_button() const noexcept -> QAbstractButton*
	{
		return Open;
	}

	void tour_stop_plate::place_children()
	{
		if (Open != nullptr) {
			const auto size = Open->sizeHint();
			Open->setGeometry(width() - plate_padding - size.width(), height() - plate_padding - size.height(), size.width(), size.height());
		}
		if (Previous != nullptr) {
			const auto pill = stepper_rect();
			Previous->setGeometry(pill.left(), pill.top(), plate_step, plate_step);
			Next->setGeometry(pill.right() + 1 - plate_step, pill.top(), plate_step, plate_step);
		}
	}

	void tour_stop_plate::resizeEvent(QResizeEvent* const aEvent)
	{
		QWidget::resizeEvent(aEvent);
		place_children();
	}

	void tour_stop_plate::changeEvent(QEvent* const aEvent)
	{
		QWidget::changeEvent(aEvent);
		if (aEvent->type() == QEvent::FontChange) {
			updateGeometry();
			place_children();
		}
	}

	void tour_stop_plate::paintEvent(QPaintEvent* /*aEvent*/)
	{
		auto painter = QPainter{ this };
		painter.setRenderHint(QPainter::Antialiasing, true);
		const auto box = QRectF{ rect() }.adjusted(0.5, 0.5, -0.5, -0.5);
		painter.setPen(QPen{ Colours.RouteLine, 1.0 });
		painter.setBrush(with_alpha(Colours.Route, Colours.Dark ? 0.13 : 0.08));
		painter.drawRoundedRect(box, plate_radius, plate_radius);
		// The route through the marker: up to the stop before it, down to the
		// one after it.
		const auto marker = marker_rect();
		auto       route  = QPen{ Colours.Route, 2.0, Qt::DotLine, Qt::RoundCap };
		painter.setPen(route);
		if (Stop.Previous.has_value()) {
			painter.drawLine(QPointF{ marker.center().x(), 1.0 }, QPointF{ marker.center().x(), marker.top() - 2.0 });
		}
		if (Stop.Next.has_value()) {
			painter.drawLine(QPointF{ marker.center().x(), marker.bottom() + 2.0 }, QPointF{ marker.center().x(), static_cast<qreal>(height()) - 1.0 });
		}
		painter.setPen(QPen{ Colours.Route, 2.0 });
		painter.setBrush(Colours.Panel);
		painter.drawEllipse(marker.adjusted(1.0, 1.0, -1.0, -1.0));
		auto number = semibold(scaled(font(), Stop.Ordinal >= 100U ? 0.72 : 0.85));
		painter.setFont(number);
		painter.setPen(Colours.Ink);
		painter.drawText(marker, Qt::AlignCenter, QString::number(Stop.Ordinal));
		const auto text  = std::max(40, width() - plate_text - plate_padding);
		const auto title = QFontMetrics{ title_font() }.boundingRect(QRect{ 0, 0, text, 10000 }, Qt::TextWordWrap, QString::fromStdString(Stop.Title)).height();
		painter.setFont(title_font());
		painter.drawText(QRect{ plate_text, plate_padding, text, title }, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, QString::fromStdString(Stop.Title));
		painter.setFont(badge_font());
		const auto badgeTop = plate_padding + title + 2;
		if (Previous != nullptr) {
			// [[BPR-1810]]. The stepper: a hairline pill on the panel, its
			// chevrons at the round ends and the badge between them.
			const auto pill   = QRectF{ stepper_rect() }.adjusted(0.5, 0.5, -0.5, -0.5);
			const auto radius = pill.height() / 2.0;
			painter.setPen(QPen{ Colours.RouteLine, 1.0 });
			painter.setBrush(Colours.Panel);
			painter.drawRoundedRect(pill, radius, radius);
			const auto words = stepper_rect().adjusted(plate_step, 0, -plate_step, 0);
			painter.setPen(Colours.Ink2);
			painter.drawText(words, Qt::AlignCenter, QFontMetrics{ badge_font() }.elidedText(tour_stop_badge(Stop, Count), Qt::ElideRight, std::max(1, words.width())));
			return;
		}
		painter.setPen(Colours.Ink2);
		const auto room = std::max(1, (Open != nullptr ? Open->x() - 8 : width() - plate_padding) - plate_text);
		painter.drawText(QRect{ plate_text, badgeTop, room, height() - badgeTop - plate_padding }, Qt::AlignLeft | Qt::AlignVCenter,
						 QFontMetrics{ badge_font() }.elidedText(tour_stop_badge(Stop, Count), Qt::ElideRight, room));
	}

	thread_post_view::thread_post_view(const card_post& aPost, const open_card_style& aStyle, const bool aRuleAbove, QWidget* const aParent)
		: QWidget{ aParent }
		, Post{ aPost }
		, Style{ aStyle }
		, RuleAbove{ aRuleAbove }
	{
		setObjectName(QStringLiteral("threadPost"));
		setProperty("postIdentity", QString::fromStdString(aPost.Id));
		setAccessibleName(aPost.Name.isEmpty() ? shown_author(aPost.Author) : aPost.Name);
		setAccessibleDescription(aPost.Unread ? QStringLiteral("New") : QString{ });
		if (aPost.Local) {
			// Owner look v002: its words name the tag, not the whole post,
			// so they are answered at the tag (`event`), never as the
			// post's own tooltip, which anchors to the whole post.
			setAccessibleDescription(comment_state_words(true, false, false));
		} else if (aPost.DraftReply) {
			setAccessibleDescription(QStringLiteral("Draft reply, not sent"));
		}
		setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
		// RFC-BPR-0036. The body reads through the shared Markdown reader, in
		// place: as tall as its content, its links through the application's
		// admission, its source a press away.
		Reader = new markdown_body_view{ this };
		Reader->setObjectName(QStringLiteral("threadPostReader"));
		Reader->set_in_place(true);
		Reader->set_context_controls(aStyle.Feed);
		Reader->set_code_font(aStyle.CodeFont, 4.0 * QFontMetricsF{ aStyle.CodeFont }.horizontalAdvance(QLatin1Char{ ' ' }));
		if (aStyle.CodeTheme.has_value()) {
			Reader->set_code_theme(*aStyle.CodeTheme);
		}
		// [[BPR-1564]]. Before the body, so it is read once.
		Reader->set_suggestions(aStyle.Suggestions);
		// [[BPR-2351]]. Likewise the file its code borrows names from.
		Reader->set_code_context(aStyle.CodeContext);
		// [[BPR-1802]]. Likewise the repository its permalinks are judged by.
		Reader->set_permalink_repository(aStyle.PermalinkRepository);
		// [[BPR-1806]]. A published tour stop reads as one: its plate over
		// its narrative alone; View source and Copy source keep every byte.
		if (aPost.TourStop.has_value()) {
			Reader->set_rendered_range(std::pair{ aPost.TourStop->Narrative.Begin, aPost.TourStop->Narrative.End });
			// [[BPR-1802]]. Its pinned source shows as its snippet box above
			// the narrative once the lines are read, and never as a link.
			if (aPost.TourStop->PinnedSource.has_value()) {
				Reader->set_rendered_lead(std::pair{ aPost.TourStop->PinnedSource->Begin, aPost.TourStop->PinnedSource->End });
			}
			TourPlate                = new tour_stop_plate{ *aPost.TourStop, aPost.TourStopCount, aPost.TourPrevious, aPost.TourNext, aStyle.Colours, aStyle.TourOpenOffered, this };
			TourPlate->OpenRequested = [this] {
				const auto requested = TourOpenRequested;
				if (requested) {
					requested();
				}
			};
			// [[BPR-1810]]. Stepping along the tour.
			TourPlate->StepRequested = [this](const bool aForward) {
				const auto requested = TourStepRequested;
				if (requested) {
					requested(aForward);
				}
			};
			setAccessibleName(QStringLiteral("%1, %2: %3").arg(accessibleName(), tour_stop_badge(*aPost.TourStop, aPost.TourStopCount), QString::fromStdString(aPost.TourStop->Title)));
		}
		Reader->set_body(aPost.Body.toStdString(), aPost.Id);
		auto* const rendered = Reader->rendered_view();
		rendered->setObjectName(QStringLiteral("threadPostBody"));
		rendered->setAccessibleName(QStringLiteral("Post by %1").arg(shown_author(aPost.Author)));
		rendered->setAccessibleDescription(QStringLiteral("Read-only post. Tab visits its links; Return opens the link. Wide code and tables scroll sideways."));
		auto* const source = Reader->source_view();
		source->setObjectName(QStringLiteral("threadPostSourceText"));
		source->setAccessibleName(QStringLiteral("Source of the post by %1").arg(shown_author(aPost.Author)));
		Reader->set_height_observer([this] {
			updateGeometry();
			place_children();
			// [[BPR-1086]]. A tour stop's mark follows its label line.
			update();
			if (HeightChanged) {
				HeightChanged();
			}
		});
		SourceButton = new post_tool{ conversation_glyph::source, aStyle.Colours, this };
		SourceButton->setObjectName(QStringLiteral("threadPostSource"));
		connect(SourceButton, &QAbstractButton::clicked, this, [this] {
			Reader->show_source(!Reader->source_visible());
			refresh_source_button();
		});
		CopyButton = new post_tool{ conversation_glyph::copy, aStyle.Colours, this };
		CopyButton->setObjectName(QStringLiteral("threadPostCopySource"));
		CopyButton->setToolTip(QStringLiteral("Copy source"));
		CopyButton->setAccessibleName(QStringLiteral("Copy original Markdown source"));
		connect(CopyButton, &QAbstractButton::clicked, this, [this] {
			Reader->copy_source();
			show_anchored_tooltip(*CopyButton, CopyButton->rect(), QStringLiteral("Source copied"));
		});
		// A fallback body already shows its source; there is nothing to switch to.
		SourceButton->setEnabled(Reader->rendered_available());
		// [[BPR-1741]]. Add reaction, as GitHub's comment header has
		// it, beside the post's other tools; and the post's reactions under
		// its body.
		ReactButton = new post_tool{ conversation_glyph::react, aStyle.Colours, this };
		ReactButton->setObjectName(QStringLiteral("threadPostReact"));
		ReactButton->setToolTip(QStringLiteral("Add reaction"));
		ReactButton->setAccessibleName(QStringLiteral("Add reaction"));
		ReactButton->hide();
		connect(ReactButton, &QAbstractButton::clicked, this, [this] { open_reaction_picker(); });
		// [[BPR-1775]]. Edit, on my own published comment, beside the
		// post's other tools.
		EditButton = new post_tool{ conversation_glyph::edit, aStyle.Colours, this };
		EditButton->setObjectName(QStringLiteral("threadPostEdit"));
		EditButton->setToolTip(QStringLiteral("Edit comment"));
		EditButton->setAccessibleName(QStringLiteral("Edit your comment"));
		EditButton->hide();
		connect(EditButton, &QAbstractButton::clicked, this, [this] {
			const auto requested = EditRequested;
			if (requested) {
				requested();
			}
		});
		Reactions          = new reaction_bar{ aStyle.Colours, this };
		Reactions->Toggled = [this](const core::reaction_content aContent) {
			const auto requested = ReactionRequested;
			if (requested) {
				requested(aContent);
			}
		};
		connect(qApp, &QApplication::focusChanged, this, [this] { refresh_tools(); });
		refresh_source_button();
	}

	void thread_post_view::set_reactions(const std::optional<core::reaction_summary>& aSummary)
	{
		if (Summary == aSummary) {
			return;
		}
		Summary = aSummary;
		Reactions->set_reactions(aSummary, Style.Viewer);
		ReactButton->setVisible(EditPanel == nullptr && aSummary.has_value() && aSummary->ViewerCanReact);
		refresh_tools();
		updateGeometry();
		place_children();
		if (HeightChanged) {
			HeightChanged();
		}
	}

	auto thread_post_view::reactions() const noexcept -> const std::optional<core::reaction_summary>&
	{
		return Summary;
	}

	auto thread_post_view::react_button() const noexcept -> post_tool*
	{
		return ReactButton;
	}

	auto thread_post_view::reaction_chips() const noexcept -> reaction_bar*
	{
		return Reactions;
	}

	auto thread_post_view::open_reaction_picker() -> reaction_picker*
	{
		if (!Summary.has_value() || !Summary->ViewerCanReact) {
			return nullptr;
		}
		auto* const picker = new reaction_picker{ Summary, Style.Colours, this };
		picker->Chosen     = [this](const core::reaction_content aContent) {
			const auto requested = ReactionRequested;
			if (requested) {
				requested(aContent);
			}
		};
		picker->popup_at(ReactButton->mapToGlobal(QPoint{ 0, ReactButton->height() + 2 }));
		return picker;
	}

	void thread_post_view::refresh_source_button()
	{
		const auto source = Reader->source_visible() && Reader->rendered_available();
		SourceButton->set_glyph(source ? conversation_glyph::rendered : conversation_glyph::source);
		SourceButton->set_on(source);
		SourceButton->setToolTip(source ? QStringLiteral("Show rendered") : QStringLiteral("View source"));
		SourceButton->setAccessibleName(source ? QStringLiteral("Show rendered Markdown") : QStringLiteral("View original Markdown source"));
	}

	auto thread_post_view::name_height() const -> int
	{
		return std::max(19, QFontMetrics{ semibold(font()) }.height());
	}

	void thread_post_view::place_children()
	{
		const auto name  = name_height();
		const auto width = std::max(1, this->width() - text_x() - text_right);
		const auto size  = SourceButton->sizeHint();
		const auto top   = post_padding + (name - size.height()) / 2;
		CopyButton->setGeometry(this->width() - text_right + 4 - size.width(), top, size.width(), size.height());
		SourceButton->setGeometry(CopyButton->x() - 2 - size.width(), top, size.width(), size.height());
		ReactButton->setGeometry(SourceButton->x() - 2 - size.width(), top, size.width(), size.height());
		EditButton->setGeometry((ReactButton->isVisibleTo(this) ? ReactButton->x() : SourceButton->x()) - 2 - size.width(), top, size.width(), size.height());
		// [[BPR-1775]]. While the post is edited, the editor takes the body's
		// place and the reactions wait under it.
		if (EditPanel != nullptr) {
			const auto panel = EditPanel->hasHeightForWidth() ? EditPanel->heightForWidth(width) : EditPanel->sizeHint().height();
			EditPanel->setGeometry(text_x() - 4, post_padding + name + 1, width + 8, panel);
			return;
		}
		const auto plate = plate_height(width);
		if (TourPlate != nullptr) {
			TourPlate->setGeometry(text_x(), post_padding + name + 3, width, plate - 2 - plate_below);
		}
		const auto body = Reader->heightForWidth(width);
		Reader->setGeometry(text_x(), post_padding + name + 1 + plate, width, body);
		const auto chips = Reactions->chips().empty() ? 0 : Reactions->heightForWidth(width);
		Reactions->setGeometry(text_x(), post_padding + name + 1 + plate + body + reaction_gap, width, chips);
	}

	void thread_post_view::set_editable(const bool aEditable)
	{
		Editable = aEditable;
		EditButton->setVisible(aEditable && EditPanel == nullptr);
		place_children();
		refresh_tools();
	}

	auto thread_post_view::edit_button() const noexcept -> post_tool*
	{
		return EditButton;
	}

	void thread_post_view::set_edit_panel(QWidget* const aPanel)
	{
		if (EditPanel == aPanel) {
			return;
		}
		EditPanel = aPanel;
		if (EditPanel != nullptr) {
			EditPanel->setParent(this);
			EditPanel->show();
		}
		Reader->setVisible(EditPanel == nullptr);
		if (TourPlate != nullptr) {
			TourPlate->setVisible(EditPanel == nullptr);
		}
		Reactions->setVisible(EditPanel == nullptr);
		SourceButton->setVisible(EditPanel == nullptr);
		CopyButton->setVisible(EditPanel == nullptr);
		ReactButton->setVisible(EditPanel == nullptr && Summary.has_value() && Summary->ViewerCanReact);
		EditButton->setVisible(Editable && EditPanel == nullptr);
		refresh_edit_geometry();
	}

	auto thread_post_view::edit_panel() const noexcept -> QWidget*
	{
		return EditPanel;
	}

	void thread_post_view::refresh_edit_geometry()
	{
		updateGeometry();
		place_children();
		update();
		if (HeightChanged) {
			HeightChanged();
		}
	}

	void thread_post_view::refresh_tools()
	{
		const auto revealed = Hovered || isAncestorOf(QApplication::focusWidget());
		SourceButton->set_revealed(revealed);
		CopyButton->set_revealed(revealed);
		ReactButton->set_revealed(revealed);
		EditButton->set_revealed(revealed);
	}

	auto thread_post_view::text_x() const -> int
	{
		return Tree.has_value() ? avatar_rect().right() + 1 + discuss_tree_full.Gap : text_left;
	}

	auto thread_post_view::avatar_rect() const -> QRect
	{
		if (Tree.has_value()) {
			return QRect{ gut_left + static_cast<int>(Tree->Column) * discuss_tree_full.Indent, discuss_tree_full.Top, discuss_tree_full.Avatar, discuss_tree_full.Avatar };
		}
		return QRect{ gut_left, post_padding + 1, avatar_size, avatar_size };
	}

	void thread_post_view::set_tree_line(const std::optional<core::discuss_tree_line>& aLine, const std::optional<std::size_t> aHoveredRail)
	{
		const auto moved = Tree.has_value() != aLine.has_value() || (Tree.has_value() && Tree->Column != aLine->Column);
		if (Tree == aLine && HoveredRail == aHoveredRail) {
			return;
		}
		Tree        = aLine;
		HoveredRail = aHoveredRail;
		setMouseTracking(Tree.has_value());
		if (moved) {
			place_children();
			updateGeometry();
		}
		update();
	}

	auto thread_post_view::tree_line() const noexcept -> const std::optional<core::discuss_tree_line>&
	{
		return Tree;
	}

	auto thread_post_view::tree_rail_at(const QPoint aPoint) const -> std::optional<std::size_t>
	{
		if (!Tree.has_value()) {
			return std::nullopt;
		}
		// The rails crossing the post, and its own under its avatar.
		for (const auto& cell : Tree->Cells) {
			const auto hit = discuss_tree_rail_hit(discuss_tree_centre(gut_left, cell.Column, discuss_tree_full), 0, height());
			if (!cell.Stub && hit.contains(aPoint)) {
				return cell.Rail;
			}
		}
		if (Tree->Folds || Tree->Folded) {
			const auto own = discuss_tree_rail_hit(discuss_tree_centre(gut_left, Tree->Column, discuss_tree_full), avatar_rect().bottom() + 1, height());
			if (own.contains(aPoint)) {
				return Tree->Post;
			}
		}
		return std::nullopt;
	}

	auto thread_post_view::tree_rail_rect(const std::size_t aRail) const -> QRect
	{
		if (!Tree.has_value()) {
			return { };
		}
		for (const auto& cell : Tree->Cells) {
			if (cell.Rail == aRail && !cell.Stub) {
				return discuss_tree_rail_hit(discuss_tree_centre(gut_left, cell.Column, discuss_tree_full), 0, height());
			}
		}
		if (aRail == Tree->Post && (Tree->Folds || Tree->Folded)) {
			return discuss_tree_rail_hit(discuss_tree_centre(gut_left, Tree->Column, discuss_tree_full), avatar_rect().bottom() + 1, height());
		}
		return { };
	}

	void thread_post_view::mousePressEvent(QMouseEvent* const aEvent)
	{
		if (const auto rail = tree_rail_at(aEvent->position().toPoint()); rail.has_value() && aEvent->button() == Qt::LeftButton) {
			if (const auto pressed = RailPressed; pressed) {
				pressed(*rail);
			}
			aEvent->accept();
			return;
		}
		QWidget::mousePressEvent(aEvent);
	}

	void thread_post_view::mouseMoveEvent(QMouseEvent* const aEvent)
	{
		if (Tree.has_value()) {
			const auto rail = tree_rail_at(aEvent->position().toPoint());
			setCursor(rail.has_value() ? Qt::PointingHandCursor : Qt::ArrowCursor);
			if (const auto hovered = TreeHover; hovered) {
				hovered(Tree->Post, rail);
			}
		}
		QWidget::mouseMoveEvent(aEvent);
	}

	void thread_post_view::enterEvent(QEnterEvent* const aEvent)
	{
		QWidget::enterEvent(aEvent);
		Hovered = true;
		refresh_tools();
	}

	void thread_post_view::leaveEvent(QEvent* const aEvent)
	{
		QWidget::leaveEvent(aEvent);
		Hovered = false;
		refresh_tools();
		if (const auto hovered = TreeHover; hovered && Tree.has_value()) {
			hovered(std::nullopt, std::nullopt);
		}
	}

	auto thread_post_view::hasHeightForWidth() const -> bool
	{
		return true;
	}

	auto thread_post_view::heightForWidth(const int aWidth) const -> int
	{
		const auto width = std::max(1, aWidth - text_x() - text_right);
		const auto chips = Reactions->chips().empty() ? 0 : Reactions->heightForWidth(width);
		const auto body  = EditPanel != nullptr ? (EditPanel->hasHeightForWidth() ? EditPanel->heightForWidth(width) : EditPanel->sizeHint().height())
												: plate_height(width) + Reader->heightForWidth(width) + (chips > 0 ? reaction_gap + chips : 0);
		const auto text  = name_height() + 1 + body;
		const auto gut   = Post.Label && !Tree.has_value() ? avatar_size + mark_gap + mark_size + 1 : avatar_rect().height() + 1;

		return post_padding + std::max(text, gut) + post_padding;
	}

	auto thread_post_view::sizeHint() const -> QSize
	{
		const auto width = std::max(200, this->width());
		return { width, heightForWidth(width) };
	}

	auto thread_post_view::reader() const noexcept -> markdown_body_view*
	{
		return Reader;
	}

	auto thread_post_view::tour_plate() const noexcept -> tour_stop_plate*
	{
		return TourPlate;
	}

	auto thread_post_view::plate_height(const int aWidth) const -> int
	{
		// The plate, and the room around it, while the body shows.
		return TourPlate == nullptr || EditPanel != nullptr ? 0 : 2 + TourPlate->heightForWidth(aWidth) + plate_below;
	}

	auto thread_post_view::source_button() const noexcept -> post_tool*
	{
		return SourceButton;
	}

	auto thread_post_view::copy_button() const noexcept -> post_tool*
	{
		return CopyButton;
	}

	auto thread_post_view::post() const noexcept -> const card_post&
	{
		return Post;
	}

	void thread_post_view::present_read_state(const bool aUnread, const bool aRuleAbove)
	{
		Post.Unread = aUnread;
		RuleAbove   = aRuleAbove;
		setAccessibleDescription(aUnread ? QStringLiteral("New") : QString{ });
		update();
	}

	auto thread_post_view::mark_rect() const -> QRect
	{
		if (!Post.Label || Tree.has_value()) {
			return { };
		}
		// [[BPR-1086]]. A labelled tour stop's mark sits beside its
		// narrative's label line, below the pinned source and heading.
		const auto beneath = post_padding + 1 + avatar_size + mark_gap;
		if (const auto label = narrative_label_line(Post, *Reader, *this)) {
			return QRect{ gut_left + (avatar_size - mark_size) / 2, std::max(beneath, label->center().y() - mark_size / 2 + 1), mark_size, mark_size };
		}
		return QRect{ gut_left + (avatar_size - mark_size) / 2, beneath, mark_size, mark_size };
	}

	void thread_post_view::set_arrival(const qreal aStrength)
	{
		const auto strength = std::clamp(aStrength, 0.0, 1.0);
		if (strength == Arrival) {
			return;
		}
		Arrival = strength;
		update();
	}

	auto thread_post_view::arrival() const noexcept -> qreal
	{
		return Arrival;
	}

	auto thread_post_view::rail_rect() const -> QRectF
	{
		const auto width = feedback_rail_width(Post.Emphasis);
		return QRectF{ rail_right - width, 10.0, width, static_cast<qreal>(std::max(0, height() - 16)) };
	}

	auto thread_post_view::name_rect() const -> QRect
	{
		const auto tools = (EditButton->isVisibleTo(this) ? EditButton->x() : ReactButton->isVisibleTo(this) ? ReactButton->x()
																											 : SourceButton->x())
			- 4;
		return QRect{ text_x(), post_padding, std::max(0, tools - text_x()), std::max(19, QFontMetrics{ semibold(font()) }.height()) };
	}

	void thread_post_view::resizeEvent(QResizeEvent* const aEvent)
	{
		QWidget::resizeEvent(aEvent);
		place_children();
	}

	void thread_post_view::paintEvent(QPaintEvent* /*aEvent*/)
	{
		auto        painter = QPainter{ this };
		const auto& colours = Style.Colours;
		painter.setRenderHint(QPainter::Antialiasing, true);
		// [[BPR-1293]]. The post picked in Threads is washed amber with
		// an amber edge, as the prototype marks it.
		if (!Style.Picked.empty() && Style.Picked == Post.Id) {
			painter.fillRect(rect(), colours.RouteSoft);
			painter.fillRect(QRect{ 0, 0, 3, height() }, colours.Route);
		}
		// [[BPR-1581]]. Arrival: the same amber, stronger, ringed, settling
		// into the resting wash. A dissolve, not motion.
		if (Arrival > 0.0) {
			auto wash = colours.Route;
			wash.setAlphaF(static_cast<float>(0.22 * Arrival));
			painter.fillRect(rect(), wash);
			auto ring = colours.Route;
			ring.setAlphaF(static_cast<float>(Arrival));
			painter.setPen(QPen{ ring, 1.5 });
			painter.setBrush(Qt::NoBrush);
			painter.drawRoundedRect(QRectF{ rect() }.adjusted(1.5, 1.5, -1.5, -1.5), 4.0, 4.0);
			painter.fillRect(QRect{ 0, 0, 3, height() }, colours.Route);
		}
		if (RuleAbove && !Tree.has_value()) {
			// Owner look v002 ([[BPR-2158]]): "these lines between comments
			// are slightly too subtle, compare it to slack's". The stronger
			// rule, whole, as Slack's are.
			painter.setPen(QPen{ colours.Rule2, 1.0 });
			painter.drawLine(QPointF{ 0.0, 0.5 }, QPointF{ static_cast<qreal>(width()), 0.5 });
		}
		if (Tree.has_value()) {
			// RFC-BPR-0146 ([[BPR-2576]]). The thread's tree: the rails this
			// post hangs from and its own, the branch under the pointer lit.
			const auto tree = discuss_tree_colours_of(colours);
			paint_discuss_tree_line(painter, *Tree, gut_left, 0, height(), discuss_tree_full, tree, HoveredRail);
			if (Tree->Ring) {
				paint_discuss_tree_ring(painter, avatar_rect(), discuss_tree_full, tree);
			}
			if (HoveredRail.has_value() && *HoveredRail == Tree->Post && Tree->Folds) {
				// The bead by the post's foot, inside it: what a click does.
				const auto centre = discuss_tree_centre(gut_left, Tree->Column, discuss_tree_full);
				paint_discuss_tree_bead(painter, discuss_tree_bead_rect(centre, std::max(avatar_rect().bottom() + 3, height() - 14), discuss_tree_full), false, tree.Bead, tree.BeadMark);
			}
		} else {
			const auto rail = rail_rect();
			paint_feedback_rail(painter, rail.right(), rail.top(), rail.bottom(),
								Post.Label ? Style.Marks.Tints[static_cast<std::size_t>(*Post.Label)] : colours.Rule2, Post.Emphasis);
		}
		paint_avatar(painter, QRectF{ avatar_rect() }, Post.Author, Post.Mine, colours, Tree.has_value() ? semibold(font()) : font());
		if (Post.Label) {
			paint_feedback_mark(painter, QRectF{ mark_rect() }, *Post.Label, Post.Emphasis, mark_colours(Style, *Post.Label));
		}
		const auto bold  = semibold(font());
		const auto room  = name_rect();
		const auto name  = room.height();
		auto       x     = room.left();
		const auto tools = room.right() + 1;
		// [[BPR-1757]]. A long name elides before the post's tools
		// and says itself whole in its tooltip.
		const auto who = QFontMetrics{ bold }.elidedText(shown_author(Post.Author), Qt::ElideRight, std::max(0, tools - x));
		painter.setFont(bold);
		painter.setPen(colours.Ink);
		painter.drawText(QRect{ x, post_padding, std::max(0, tools - x), name }, Qt::AlignLeft | Qt::AlignVCenter, who);
		x += QFontMetrics{ bold }.horizontalAdvance(who) + 7;
		// RFC-BPR-0146. In the tree the label is a word after the name, in
		// its tint, and the answered post is where the branch leads.
		if (Tree.has_value() && Post.Label.has_value() && x < tools) {
			const auto label = QFontMetrics{ bold }.elidedText(feedback_label_text(*Post.Label), Qt::ElideRight, tools - x);
			painter.setPen(Style.Marks.Tints[static_cast<std::size_t>(*Post.Label)]);
			painter.drawText(QRect{ x, post_padding, std::max(0, tools - x), name }, Qt::AlignLeft | Qt::AlignVCenter, label);
			x += QFontMetrics{ bold }.horizontalAdvance(label) + 7;
		}
		if (!Tree.has_value() && !Post.ReplyingTo.isEmpty() && x < tools) {
			const auto small = scaled(font(), 0.92);
			const auto words = QFontMetrics{ small }.elidedText(QStringLiteral("↩ %1").arg(Post.ReplyingTo), Qt::ElideRight, tools - x);
			painter.setFont(small);
			painter.setPen(colours.Faint);
			painter.drawText(QRect{ x, post_padding, std::max(0, tools - x), name }, Qt::AlignLeft | Qt::AlignVCenter, words);
			x += QFontMetrics{ small }.horizontalAdvance(words) + 7;
		}
		if (Post.Unread) {
			painter.setPen(Qt::NoPen);
			painter.setBrush(colours.New);
			painter.drawEllipse(QRectF{ static_cast<qreal>(x), post_padding + name / 2.0 - 3.5, 7.0, 7.0 });
		}
		// RFC-BPR-0127 ([[BPR-2158]]). My Local reply wears the computer and
		// says Local reply: only on this computer, never sent.
		if (Post.Local && x + 16 < tools) {
			const auto small = scaled(font(), 0.92);
			const auto words = QFontMetrics{ small }.elidedText(QStringLiteral("Local reply"), Qt::ElideRight, std::max(0, tools - x - 16));
			paint_conversation_glyph(painter, QRectF{ static_cast<qreal>(x), post_padding + (name - 12) / 2.0, 12.0, 12.0 }, conversation_glyph::computer, colours.Ink2);
			painter.setFont(small);
			painter.setPen(colours.Ink2);
			painter.drawText(QRect{ x + 16, post_padding, std::max(0, tools - x - 16), name }, Qt::AlignLeft | Qt::AlignVCenter, words);
			LocalTag = QRect{ x, post_padding, 16 + QFontMetrics{ small }.horizontalAdvance(words), name };
		} else if (Post.DraftReply && x + 16 < tools) {
			// [[BPR-2174]]. My draft reply wears the pencil and says Draft
			// reply in the draft ink, as the state control's Draft does.
			const auto small = semibold(scaled(font(), 0.92));
			const auto words = QFontMetrics{ small }.elidedText(QStringLiteral("Draft reply"), Qt::ElideRight, std::max(0, tools - x - 16));
			paint_conversation_glyph(painter, QRectF{ static_cast<qreal>(x), post_padding + (name - 12) / 2.0, 12.0, 12.0 }, conversation_glyph::edit, colours.SignalInk);
			painter.setFont(small);
			painter.setPen(colours.SignalInk);
			painter.drawText(QRect{ x + 16, post_padding, std::max(0, tools - x - 16), name }, Qt::AlignLeft | Qt::AlignVCenter, words);
			LocalTag = QRect{ x, post_padding, 16 + QFontMetrics{ small }.horizontalAdvance(words), name };
		} else {
			LocalTag = QRect{ };
		}
	}

	auto thread_post_view::event(QEvent* const aEvent) -> bool
	{
		if (aEvent->type() == QEvent::ToolTip) {
			const auto* const help  = static_cast<QHelpEvent*>(aEvent);
			const auto        point = help->pos();
			const auto        mark  = mark_rect();
			// [[BPR-1083]] v004: the name sits right below the mark it names,
			// also when the rail is hovered.
			if (Tree.has_value() && tree_rail_at(point).has_value()) {
				show_anchored_tooltip(*this, QRect{ point, QSize{ 1, 1 } }, QStringLiteral("Fold"));
				return true;
			}
			if (mark.contains(point) || (!Tree.has_value() && rail_rect().adjusted(-3.0, 0.0, 3.0, 0.0).contains(QPointF{ point }))) {
				show_anchored_tooltip(*this, mark.isEmpty() ? rail_rect().toAlignedRect() : mark, Post.Name);
				return true;
			}
			if (avatar_rect().contains(point)) {
				show_anchored_tooltip(*this, avatar_rect(), shown_author(Post.Author));
				return true;
			}
			// Owner look v002 ([[BPR-2158]]). "Local reply" says what it
			// means right under itself.
			if (!LocalTag.isEmpty() && LocalTag.contains(point)) {
				show_anchored_tooltip(*this, LocalTag, Post.DraftReply ? QStringLiteral("Not sent yet. Edit to change it.") : QStringLiteral("Only on this computer. Never sent."));
				return true;
			}
			// [[BPR-1757]]. A name cut short says itself whole.
			if (const auto room = name_rect(); room.contains(point)
				&& QFontMetrics{ semibold(font()) }.horizontalAdvance(shown_author(Post.Author)) > room.width()) {
				show_anchored_tooltip(*this, room, shown_author(Post.Author));
				return true;
			}
			hide_anchored_tooltip();
			aEvent->ignore();
			return true;
		}
		return QWidget::event(aEvent);
	}

	note_button::note_button(const kind aKind, const QString& aText, QWidget* const aParent)
		: QAbstractButton{ aParent }
		, Kind{ aKind }
	{
		setText(aText);
		setFocusPolicy(Qt::StrongFocus);
		setCursor(aKind == kind::reply_field ? Qt::IBeamCursor : Qt::PointingHandCursor);
		if (aKind == kind::primary || aKind == kind::secondary || aKind == kind::split) {
			setFont(semibold(font()));
		}
		setSizePolicy(aKind == kind::reply_field ? QSizePolicy::Expanding : QSizePolicy::Maximum, QSizePolicy::Fixed);
		setAttribute(Qt::WA_Hover, true);
	}

	void note_button::set_style(const open_card_style& aStyle)
	{
		Style = aStyle;
		update();
	}

	void note_button::set_joined(const bool aJoined)
	{
		if (Joined == aJoined) {
			return;
		}
		Joined = aJoined;
		update();
	}

	auto note_button::minimumSizeHint() const -> QSize
	{
		// [[BPR-1753]], owner look v003: a pill is never cut short.
		return Kind == kind::reply_field ? QSize{ 80, sizeHint().height() } : sizeHint();
	}

	auto note_button::sizeHint() const -> QSize
	{
		const auto metrics = QFontMetrics{ font() };
		if (Kind == kind::reply_field) {
			return { 200, std::max(32, metrics.height() + 12) };
		}
		if (Kind == kind::split) {
			return { 24, std::max(26, metrics.height() + 8) };
		}
		return { metrics.horizontalAdvance(text()) + (icon().isNull() ? 22 : 42), std::max(26, metrics.height() + 8) };
	}

	void note_button::paintEvent(QPaintEvent* /*aEvent*/)
	{
		auto        painter = QPainter{ this };
		const auto& colours = Style.Colours;
		painter.setRenderHint(QPainter::Antialiasing, true);
		const auto box = QRectF{ rect() }.adjusted(1.0, 1.0, -1.0, -1.0);
		if (Kind == kind::split) {
			// [[BPR-1345]] v002. The primary pill's own fill, its left edge
			// square against the pill, a hairline between, and a chevron.
			auto fill = colours.Signal;
			if (underMouse() && isEnabled()) {
				fill = fill.lighter(107);
			}
			const auto ink = colours.Signal.lightness() > 150 ? QColor{ 0x0D, 0x11, 0x17 } : QColor{ Qt::white };
			painter.setOpacity(isEnabled() ? 1.0 : 0.45);
			painter.setPen(Qt::NoPen);
			painter.setBrush(fill);
			painter.drawRoundedRect(box.adjusted(-1.0, 0.0, 0.0, 0.0), 6.0, 6.0);
			painter.drawRect(QRectF{ box.left() - 1.0, box.top(), 7.0, box.height() });
			auto divider = ink;
			divider.setAlphaF(0.35F);
			painter.setPen(QPen{ divider, 1.0 });
			painter.drawLine(QPointF{ box.left(), box.top() + 5.0 }, QPointF{ box.left(), box.bottom() - 5.0 });
			const auto middle = QPointF{ box.center().x() + 0.5, box.center().y() };
			auto       arrow  = QPainterPath{ };
			arrow.moveTo(middle + QPointF{ -3.5, -1.5 });
			arrow.lineTo(middle + QPointF{ 0.0, 2.0 });
			arrow.lineTo(middle + QPointF{ 3.5, -1.5 });
			painter.setPen(QPen{ ink, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin });
			painter.setBrush(Qt::NoBrush);
			painter.drawPath(arrow);
			painter.setOpacity(1.0);
		} else if (Kind == kind::primary) {
			auto fill = colours.Signal;
			if (underMouse() && isEnabled()) {
				fill = fill.lighter(107);
			}
			painter.setOpacity(isEnabled() ? 1.0 : 0.45);
			painter.setPen(Qt::NoPen);
			painter.setBrush(fill);
			painter.drawRoundedRect(Joined ? box.adjusted(0.0, 0.0, 1.0, 0.0) : box, 6.0, 6.0);
			if (Joined) {
				// Joined to its split arrow: the right edge is square.
				painter.drawRect(QRectF{ box.right() - 6.0, box.top(), 7.0, box.height() });
			}
			const auto ink     = colours.Signal.lightness() > 150 ? QColor{ 0x0D, 0x11, 0x17 } : QColor{ Qt::white };
			const auto metrics = QFontMetrics{ font() };
			auto       x       = (width() - metrics.horizontalAdvance(text()) - (icon().isNull() ? 0 : 20)) / 2;
			if (!icon().isNull()) {
				paint_conversation_glyph(painter, QRectF{ static_cast<qreal>(x), (height() - 14) / 2.0, 14.0, 14.0 }, conversation_glyph::send, ink);
				x += 20;
			}
			painter.setPen(ink);
			painter.drawText(QRect{ x, 0, width() - x, height() }, Qt::AlignLeft | Qt::AlignVCenter, text());
			painter.setOpacity(1.0);
		} else if (Kind == kind::secondary) {
			// [[BPR-1345]]. The same pill, outlined: the panel's own ground,
			// the rule for its edge and the ink for its words.
			painter.setOpacity(isEnabled() ? 1.0 : 0.45);
			painter.setPen(QPen{ underMouse() && isEnabled() ? colours.Faint : colours.Rule2, 1.0 });
			painter.setBrush(colours.Panel);
			painter.drawRoundedRect(box, 6.0, 6.0);
			const auto metrics = QFontMetrics{ font() };
			const auto x       = (width() - metrics.horizontalAdvance(text())) / 2;
			painter.setPen(colours.Ink);
			painter.drawText(QRect{ x, 0, width() - x, height() }, Qt::AlignLeft | Qt::AlignVCenter, text());
			painter.setOpacity(1.0);
		} else {
			painter.setPen(QPen{ underMouse() ? colours.Faint : colours.Rule2, 1.0 });
			painter.setBrush(colours.CodeBackground.isValid() ? colours.CodeBackground : colours.Panel);
			painter.drawRoundedRect(box, 7.0, 7.0);
			paint_avatar(painter, QRectF{ 9.0, (height() - 18) / 2.0, 18.0, 18.0 }, Style.Viewer, true, colours, font());
			painter.setPen(colours.Faint);
			painter.drawText(QRect{ 36, 0, width() - 70, height() }, Qt::AlignLeft | Qt::AlignVCenter, text());
			const auto small   = semibold(scaled(font(), 0.84));
			const auto metrics = QFontMetrics{ small };
			const auto key     = QStringLiteral("R");
			const auto keyBox  = QRectF{ width() - 9.0 - metrics.horizontalAdvance(key) - 11.0, (height() - metrics.height() - 2) / 2.0,
										 metrics.horizontalAdvance(key) + 11.0, metrics.height() + 2.0 };
			painter.setPen(QPen{ colours.Rule2, 1.0 });
			painter.setBrush(Qt::NoBrush);
			painter.drawRoundedRect(keyBox, 4.0, 4.0);
			painter.setFont(small);
			painter.setPen(colours.Faint);
			painter.drawText(keyBox, Qt::AlignCenter, key);
		}
		if (hasFocus()) {
			painter.setPen(QPen{ colours.Signal, 2.0 });
			painter.setBrush(Qt::NoBrush);
			painter.drawRoundedRect(box.adjusted(0.0, 0.0, 0.0, 0.0), 7.0, 7.0);
		}
	}

	open_thread_card::open_thread_card(const thread_card& aCard, const open_card_style& aStyle, QWidget* const aParent)
		: QWidget{ aParent }
		, Id{ aCard.Id }
		, Style{ aStyle }
		, Draft{ aCard.Draft }
		, Writing{ aCard.Writing }
		, UnreadCount{ aCard.UnreadCount }
	{
		setObjectName(QStringLiteral("openThreadCard"));
		// [[BPR-1212]]. A draft on the base side says so.
		const auto base = aCard.Side == core::diff_side::left ? QStringLiteral("base ") : QString{ };
		// [[BPR-1721]]. A published thread on several lines names them.
		const auto spanned = thread_first_line(aCard);
		setAccessibleName(Writing                     ? (aCard.Line && aCard.FirstLine ? QStringLiteral("Your draft on %1lines %2–%3").arg(base).arg(*aCard.FirstLine).arg(*aCard.Line)
															 : aCard.Line              ? QStringLiteral("Your draft on %1line %2").arg(base).arg(*aCard.Line)
																					   : QStringLiteral("Your draft"))
							  : aCard.Line && spanned ? QStringLiteral("Thread on lines %1–%2").arg(*spanned).arg(*aCard.Line)
							  : aCard.Line            ? QStringLiteral("Thread on line %1").arg(*aCard.Line)
													  : QStringLiteral("Thread"));
		setAttribute(Qt::WA_StyledBackground, false);
		setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
		build(aCard);
	}

	void open_thread_card::build_tree(const thread_card& aCard, QVBoxLayout& aColumn)
	{
		// The posts in the tree's reading order, each folded post's stub
		// right under it, where its replies were.
		TreePosts.clear();
		auto byId = std::map<std::string, std::size_t>{ };
		for (std::size_t index = 0U; index < aCard.Posts.size(); ++index) {
			byId.emplace(aCard.Posts[index].Id, index);
		}
		for (std::size_t index = 0U; index < aCard.Posts.size(); ++index) {
			const auto parent = byId.find(aCard.Posts[index].ParentId);
			TreePosts.push_back(core::discuss_tree_post{
				.Parent = index == 0U ? std::nullopt : std::optional{ parent != byId.end() && parent->second < index ? parent->second : std::size_t{ 0U } },
				.Unread = aCard.Posts[index].Unread,
			});
		}
		if (Posts.size() != TreePosts.size() || Posts.empty()) {
			TreePosts.clear();
			return;
		}
		auto at = aColumn.indexOf(Posts.front());
		TreeStubs.assign(Posts.size(), nullptr);
		for (const auto& line : core::shape_discuss_tree(TreePosts, core::discuss_tree_options{ })) {
			if (line.Kind != core::discuss_tree_line_kind::post || line.Post >= Posts.size()) {
				continue;
			}
			auto* const view = Posts[line.Post];
			if (aColumn.indexOf(view) != at) {
				aColumn.removeWidget(view);
				aColumn.insertWidget(at, view);
			}
			++at;
			if (!core::discuss_tree_replies(TreePosts, line.Post).empty()) {
				auto* const stub = new tree_fold_stub{ Style.Colours, this };
				stub->setProperty("postIdentity", QString::fromStdString(aCard.Posts[line.Post].Id));
				connect(stub, &QAbstractButton::clicked, this, [this, post = line.Post] { toggle_tree_fold(post); });
				aColumn.insertWidget(at, stub);
				++at;
				TreeStubs[line.Post] = stub;
			}
		}
		refresh_tree(false);
	}

	void open_thread_card::refresh_tree(const bool aRelayout)
	{
		if (TreePosts.empty()) {
			return;
		}
		auto options     = core::discuss_tree_options{ .Folded = TreeFolded };
		options.Lit      = TreeRail.has_value() ? std::nullopt : TreeLit;
		const auto all   = core::shape_discuss_tree(TreePosts, options);
		auto       posts = std::vector<std::optional<core::discuss_tree_line>>(Posts.size());
		auto       stubs = std::vector<std::optional<core::discuss_tree_line>>(Posts.size());
		for (const auto& line : all) {
			if (line.Post < Posts.size()) {
				(line.Kind == core::discuss_tree_line_kind::post ? posts : stubs)[line.Post] = line;
			}
		}
		for (std::size_t index = 0U; index < Posts.size(); ++index) {
			if (posts[index].has_value()) {
				Posts[index]->set_tree_line(posts[index], TreeRail);
			}
			Posts[index]->setVisible(posts[index].has_value());
			if (auto* const stub = static_cast<tree_fold_stub*>(TreeStubs[index]); stub != nullptr) {
				if (stubs[index].has_value()) {
					stub->set_line(*stubs[index], TreeRail);
				}
				stub->setVisible(stubs[index].has_value());
			}
		}
		if (aRelayout) {
			layout()->invalidate();
			layout()->activate();
			updateGeometry();
			if (HeightChanged) {
				HeightChanged();
			}
		}
	}

	void open_thread_card::toggle_tree_fold(const std::size_t aPost)
	{
		if (aPost >= TreePosts.size() || core::discuss_tree_replies(TreePosts, aPost).empty()) {
			return;
		}
		if (!TreeFolded.erase(aPost)) {
			TreeFolded.insert(aPost);
		}
		TreeRail.reset();
		refresh_tree(true);
		const auto                   hidden = core::discuss_tree_descendants(TreePosts, aPost).first;
		QAccessibleAnnouncementEvent event{ this, TreeFolded.contains(aPost) ? QStringLiteral("Folded, %1 replies.").arg(hidden) : QStringLiteral("Unfolded.") };
		event.setPoliteness(QAccessible::AnnouncementPoliteness::Polite);
		QAccessible::updateAccessibility(&event);
	}

	auto open_thread_card::tree_folded(const std::size_t aPost) const -> bool
	{
		return TreeFolded.contains(aPost);
	}

	auto open_thread_card::tree_stub(const std::size_t aPost) const -> QAbstractButton*
	{
		return aPost < TreeStubs.size() ? TreeStubs[aPost] : nullptr;
	}

	void open_thread_card::hover_tree(const std::optional<std::size_t> aPost, const std::optional<std::size_t> aRail)
	{
		if (TreeLit == aPost && TreeRail == aRail) {
			return;
		}
		TreeLit  = aPost;
		TreeRail = aRail;
		refresh_tree(false);
	}

	void open_thread_card::build(const thread_card& aCard)
	{
		auto* const column = new QVBoxLayout{ this };
		column->setContentsMargins(0, 0, 0, 0);
		column->setSpacing(0);
		auto* const header = new card_header{ Style.Colours.Rule, this };
		Header             = header;
		// A press on the header's empty space closes the thread.
		header->Pressed = [this] {
			if (CloseRequested) {
				CloseRequested();
			}
		};
		auto* const row = new QHBoxLayout{ header };
		HeaderRow       = row;
		row->setContentsMargins(8, 0, 4, 0);
		row->setSpacing(2);
		const auto& palette = this->palette();
		// Owner look v002 ([[BPR-2158]]): "I dont understand why this comment
		// says \"pull request\"". Only a comment on the pull request says so;
		// my Local comments and drafts on a file never do.
		const auto onPullRequest = aCard.Local ? aCard.LocalComment.Place == local_comment_place::pull_request : aCard.Path.isEmpty() && !aCard.Draft;
		if (onPullRequest) {
			// [[BPR-1757]]. In a narrow drawer the scope gives way to
			// the verdict, which stays whole.
			auto* const scope = new yielding_label{ QStringLiteral("Pull request"), header };
			scope->setObjectName(QStringLiteral("conversationPullRequestHeader"));
			row->addWidget(scope);
		}
		if (!aCard.Verdict.isEmpty()) {
			auto* const verdict = new QLabel{ aCard.Verdict, header };
			verdict->setObjectName(QStringLiteral("conversationReviewVerdict"));
			verdict->setTextFormat(Qt::PlainText);
			verdict->setFont(semibold(font()));
			row->addWidget(verdict);
		}
		if (aCard.Line.has_value()) {
			auto* const where = new line_link{ header };
			where->setObjectName(QStringLiteral("threadShowLine"));
			where->setFocusPolicy(Qt::StrongFocus);
			where->setIcon(conversation_icon(conversation_glyph::target, palette));
			where->setProperty("conversationGlyph", static_cast<int>(conversation_glyph::target));
			where->setIconSize(QSize{ 12, 12 });
			auto mono = semibold(Style.CodeFont);
			mono.setPointSizeF(font().pointSizeF() > 0.0 ? font().pointSizeF() * 0.92 : mono.pointSizeF());
			if (!Style.Feed) {
				where->setFont(mono);
			}
			// [[BPR-1721]]. A thread on several lines shows them all.
			const auto spanned = aCard.Writing ? std::optional<std::uint32_t>{ } : thread_first_line(aCard);
			const auto lines   = spanned ? QStringLiteral("lines %1–%2").arg(*spanned).arg(*aCard.Line) : QStringLiteral("line %1").arg(*aCard.Line);
			where->setText(Style.Feed ? QStringLiteral("Open in Review") : spanned ? QStringLiteral("%1–%2").arg(*spanned).arg(*aCard.Line)
																				   : QString::number(*aCard.Line));
			where->setToolTip(Style.Feed ? QStringLiteral("Open in Review at %1:%2").arg(aCard.Path).arg(*aCard.Line) : QStringLiteral("Show %1 in the code").arg(lines));
			where->setAccessibleName(Style.Feed ? QStringLiteral("Open in Review at %1:%2").arg(aCard.Path).arg(*aCard.Line) : QStringLiteral("Show %1").arg(lines));
			where->setCursor(Qt::ArrowCursor);
			connect(where, &QToolButton::clicked, this, [this] { if (Action) { Action(card_action::show_line); } });
			row->addWidget(where);
			if (Style.Feed && !aCard.Path.isEmpty()) {
				auto* const location = new QLabel{ QStringLiteral("%1:%2").arg(aCard.Path.section(QLatin1Char{ '/' }, -1)).arg(*aCard.Line), header };
				location->setObjectName(QStringLiteral("threadReviewLocation"));
				location->setTextFormat(Qt::PlainText);
				location->setFont(mono);
				location->setToolTip(QStringLiteral("%1:%2").arg(aCard.Path).arg(*aCard.Line));
				row->addWidget(location);
			}
			if (aCard.Writing) {
				// [[BPR-1212]]. The lines being written on, in the writing blue.
				Where = where;
				where->set_ink(Style.Colours.SignalInk);
				where->setIcon(conversation_icon(conversation_glyph::target, Style.Colours.SignalInk));
				where->setProperty("conversationGlyph", QVariant{ });
				// [[BPR-1212]] slice 1. "Lines a–b" for a draft on several.
				// [[BPR-1212]]. "Base line N" for a draft on the base side.
				const auto words = aCard.FirstLine ? QStringLiteral("Lines %1–%2").arg(*aCard.FirstLine).arg(*aCard.Line) : QStringLiteral("Line %1").arg(*aCard.Line);
				where->setText(aCard.Side == core::diff_side::left ? QStringLiteral("Base %1").arg(words.toLower()) : words);
			}
		}
		NewPillPosition = row->count();
		if (!aCard.Draft && aCard.UnreadCount > 0U) {
			row->addSpacing(4);
			NewPill = new new_pill{ aCard.UnreadCount, Style.Colours.New, Style.Colours.OnNew, header };
			row->addWidget(NewPill, 0, Qt::AlignVCenter);
			row->addSpacing(4);
		}
		// RFC-BPR-0127 (owner, Q1). The computer is Local and nothing else; a
		// draft wears its pencil; no state wears a lock. Each state is said
		// in words to assistive technology.
		if (aCard.Writing) {
			auto* const state = new state_label{ QStringLiteral("Draft"), conversation_glyph::edit, Style.Colours.SignalInk, header };
			state->setAccessibleName(comment_state_words(false, true, aCard.Pending));
			DraftState = state;
			row->addWidget(state);
		} else if (aCard.Local) {
			auto* const state = new state_label{ QStringLiteral("Local"), conversation_glyph::computer, Style.Colours.Ink2, header };
			state->setObjectName(QStringLiteral("threadLocalState"));
			state->setAccessibleName(comment_state_words(true, false, false));
			state->setToolTip(QStringLiteral("Only on this computer"));
			row->addWidget(state);
		} else if (aCard.Draft && aCard.Pending) {
			// [[BPR-1345]]. Sent with the review when it is finished.
			auto* const state = new state_label{ QStringLiteral("Pending in your review"), conversation_glyph::edit, Style.Colours.SignalInk, header };
			state->setAccessibleName(comment_state_words(false, true, true));
			row->addWidget(state);
		} else if (aCard.Draft) {
			auto* const state = new state_label{ QStringLiteral("Draft, not in your review"), conversation_glyph::edit, Style.Colours.Faint, header };
			state->setAccessibleName(comment_state_words(false, true, false));
			row->addWidget(state);
		} else if (aCard.ResolutionPending) {
			// [[BPR-1741]]. Shown at once; GitHub's answer settles it.
			row->addWidget(new state_label{ aCard.Resolved ? QStringLiteral("Resolving…") : QStringLiteral("Reopening…"), std::nullopt, Style.Colours.Faint, header });
		} else if (aCard.Resolved) {
			row->addWidget(new state_label{ aCard.Outdated ? QStringLiteral("Resolved, outdated") : QStringLiteral("Resolved"), conversation_glyph::resolved, Style.Colours.Ok, header });

		} else if (aCard.Outdated) {
			row->addWidget(new state_label{ QStringLiteral("Outdated"), std::nullopt, Style.Colours.Faint, header });
		}
		row->addStretch(1);
		// Owner look v005 ("a lot of overlap"): a draft being written has its
		// own way there (Open in Discuss, below); one glyph, one action.
		if (aCard.Path.isEmpty() && !aCard.Writing) {
			auto* const show = tool(header, QStringLiteral("conversationShowInDiscuss"), QStringLiteral("Show in Discuss"), conversation_glyph::maximize, palette);
			connect(show, &QToolButton::clicked, this, [this] { const auto dispatch=ShowInDiscussRequested;const auto id=Id;if(dispatch){dispatch(id);} });
			row->addWidget(show);
		}

		if (!aCard.Draft) {
			if (Style.ResolutionOffered && aCard.Kind == QStringLiteral("Inline thread") && aCard.ResolutionPermitted) {
				auto* const resolve = tool(header, QStringLiteral("threadResolve"), aCard.Resolved ? QStringLiteral("Unresolve conversation") : QStringLiteral("Resolve conversation"),
										   aCard.Resolved ? conversation_glyph::unresolve : conversation_glyph::resolve, palette);
				resolve->setEnabled(!aCard.ResolutionPending);

				connect(resolve, &QToolButton::clicked, this, [this, resolved = aCard.Resolved] {
					if (Action) {
						Action(resolved ? card_action::unresolve : card_action::resolve);
					}
				});
				row->addWidget(resolve);
			}
			// RFC-BPR-0128 ([[BPR-2164]]). Ask agent and Was this addressed? left
			// the header for the thread's Ask, where a reply is written.
			// RFC-BPR-0128 ([[BPR-2165]]), Q14. The agent's claim is one chip in
			// the header, in ordinary roles with the glyph in the accent, at the
			// header's tool height: it moves nothing. A press shows the lines.
			if (Style.Claim) {
				auto* const chip = card_button(header);
				chip->setObjectName(QStringLiteral("threadClaimChip"));
				chip->setAutoRaise(true);
				chip->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
				chip->setIcon(agent_glyph(palette));
				chip->setIconSize(QSize{ 12, 12 });
				chip->setText(thread_claim_words(Style.Claim->Claim));
				chip->setAccessibleName(QStringLiteral("Agent's claim: %1").arg(chip->text()));
				chip->setAccessibleDescription(QStringLiteral("Show the lines as the thread started and as they are now. Nothing was resolved or posted."));
				chip->setToolTip(QStringLiteral("Agent's claim: %1. Show the lines then and now").arg(chip->text()));
				chip->setFocusPolicy(Qt::StrongFocus);
				chip->setCursor(Qt::ArrowCursor);
				connect(chip, &QToolButton::clicked, this, [this, chip] { show_claim_evidence(*chip); });
				row->addWidget(chip);
			}
			const auto  unread = aCard.UnreadCount;
			auto* const read   = tool(header, QStringLiteral("threadMarkRead"),
									  unread == 0U ? QStringLiteral("Nothing new") : unread == 1U ? QStringLiteral("Mark 1 new as read")
																								  : QStringLiteral("Mark %1 new as read").arg(unread),
									  conversation_glyph::read, palette);
			read->setEnabled(unread > 0U);
			MarkRead = read;
			if (auto* const chip = header->findChild<QToolButton*>(QStringLiteral("threadClaimChip")); chip != nullptr) {
				chip->setFixedHeight(read->sizeHint().height());
			}
			connect(read, &QToolButton::clicked, this, [this] { if (Action) { Action(card_action::mark_read); } });
			row->addWidget(read);
			auto* const more = tool(header, QStringLiteral("threadMore"), QStringLiteral("More: reply, mark read, resolve, classify"), conversation_glyph::more, palette);
			connect(more, &QToolButton::clicked, this, [this, more] {
				if (MoreRequested) {
					MoreRequested(more->mapToGlobal(QPoint{ 0, more->height() }));
				}
			});
			row->addWidget(more);
		}
		if (aCard.Writing) {
			// [[BPR-1212]]. Maximize: the same draft in Discuss, with room.
			// [[BPR-1345]] v002. ⌘⇧↩ is Add single comment now; Maximize
			// is ⌘⇧M.
			const auto  key      = QKeySequence{ Qt::CTRL | Qt::SHIFT | Qt::Key_M }.toString(QKeySequence::NativeText);
			auto* const maximize = tool(header, QStringLiteral("threadMaximizeDraft"), QStringLiteral("Open in Discuss, with room to write  %1").arg(key), conversation_glyph::maximize, palette);
			maximize->setAccessibleName(QStringLiteral("Open in Discuss"));
			connect(maximize, &QToolButton::clicked, this, [this] { if (Action) { Action(card_action::maximize_draft); } });
			row->addWidget(maximize);
		}
		auto* const close = tool(header, QStringLiteral("threadClose"), aCard.Writing ? QStringLiteral("Close; the draft is kept  Esc") : QStringLiteral("Close  Esc"), conversation_glyph::collapse, palette);
		connect(close, &QToolButton::clicked, this, [this] { if (CloseRequested) { CloseRequested(); } });
		row->addWidget(close);
		column->addWidget(header);

		if (!aCard.DefectBadge.isEmpty()) {
			auto* const badgeRow = new QHBoxLayout{ };
			badgeRow->setContentsMargins(text_left - 4, 6, text_right, 0);
			auto* const badge = card_button(this);
			badge->setObjectName(QStringLiteral("threadDefectBadge"));
			badge->setText(aCard.DefectBadge);
			badge->setAccessibleName(aCard.DefectBadge);
			badge->setAccessibleDescription(aCard.DefectDescription);
			badge->setToolTip(aCard.DefectDescription);
			badge->setFocusPolicy(Qt::StrongFocus);
			connect(badge, &QToolButton::clicked, this, [this, badge] {
				if (MoreRequested) {
					MoreRequested(badge->mapToGlobal(QPoint{ 0, badge->height() }));
				}
			});
			badgeRow->addWidget(badge);
			badgeRow->addStretch(1);
			column->addLayout(badgeRow);
		}
		// [[BPR-1739]]. A native thread the core places outside the diff
		// says, in the same quiet note, that GitHub took it there.
		SupportNote = new QLabel{ this };
		SupportNote->setObjectName(QStringLiteral("threadSupportNote"));
		SupportNote->setTextFormat(Qt::PlainText);
		SupportNote->setWordWrap(true);
		SupportNote->setFont(scaled(font(), 0.9));
		SupportNote->setContentsMargins(text_left, 6, text_right, 0);
		SupportNote->hide();
		column->addWidget(SupportNote);
		present_support_note(aCard);
		if (Style.Feed && !aCard.Excerpt.isEmpty()) {
			auto* const excerpt = new QLabel{ this };
			excerpt->setObjectName(QStringLiteral("threadExcerpt"));
			excerpt->setTextFormat(Qt::PlainText);
			excerpt->setFont(Style.CodeFont);
			excerpt->setText(aCard.Excerpt);
			excerpt->setContentsMargins(text_left, 8, text_right, 0);
			column->addWidget(excerpt);
		}
		// [[BPR-1699]]. A post someone else wrote offers Mark all from
		// them as read in its body menu, after the menu's own items.
		const auto addAuthorRead = [this](QMenu& aMenu, const QString& aLogin) {
			if (aLogin.isEmpty()) {
				return;
			}
			const auto  unread = AuthorUnread ? AuthorUnread(aLogin) : std::nullopt;
			auto* const action = add_author_read_action(aMenu, aLogin, unread.value_or(0U), unread.has_value(), false);
			action->setObjectName(QStringLiteral("postMarkAuthorRead"));
			action->setEnabled(action->isEnabled() && static_cast<bool>(AuthorReadRequested));
			connect(action, &QAction::triggered, this, [this, aLogin] {
				const auto dispatch = AuthorReadRequested;
				if (dispatch) {
					dispatch(aLogin);
				}
			});
		};
		// The New rule goes only where a read post is followed by the first
		// new one; a thread whose first post is new says so in its header.
		auto seenNew = false;
		auto first   = true;
		// RFC-BPR-0146 ([[BPR-2576]]). Discuss's Cards draws a thread as its
		// tree: no rules between posts, the new ones marked by their dots.
		const auto tree = Style.Feed && !aCard.Draft && !aCard.Local;
		for (const auto& post : aCard.Posts) {
			auto ruleAbove = !first && !tree;
			if (post.Unread && !seenNew && !aCard.Draft && !tree) {
				seenNew = true;
				if (!first) {
					NewRule = new new_rule{ Style.Colours.New, this };
					column->addWidget(NewRule);
					ruleAbove = false;
				}
			}
			auto* const view = new thread_post_view{ post, Style, ruleAbove, this };
			// [[BPR-1806]]. Open in tour names the post and the stop it is.
			if (post.TourStop.has_value()) {
				view->TourOpenRequested = [this, id = post.Id, stop = *post.TourStop] {
					const auto requested = TourOpenRequested;
					if (requested) {
						requested(id, stop);
					}
				};
				// [[BPR-1810]]. And its chevrons step along the tour.
				view->TourStepRequested = [this](const bool aForward) {
					const auto requested = TourStepRequested;
					if (requested) {
						requested(aForward);
					}
				};
			}
			// [[BPR-1775]]. Edit on my own published comment: its tool and
			// its body menu, as the core decides from the read's "Mine".
			// RFC-BPR-0127. My Local comment is edited in place, only on this
			// computer.
			const auto editable = post.Local || (Style.CommentEditOffered && !aCard.Draft && core::comment_edit_offered(post.Id, post.Mine, false));
			if (editable) {
				view->set_editable(true);
				view->EditRequested = [this, id = post.Id] {
					const auto requested = EditRequested;
					if (requested) {
						requested(id);
					}
				};
			}
			const auto addEdit = [this, editable, id = post.Id](QMenu& aMenu) {
				if (!editable) {
					return;
				}
				auto* const edit = aMenu.addAction(QStringLiteral("Edit"));
				edit->setObjectName(QStringLiteral("postEdit"));
				edit->setToolTip(QStringLiteral("Edit your comment in place. Nothing is sent until you save."));
				edit->setEnabled(static_cast<bool>(EditRequested));
				connect(edit, &QAction::triggered, this, [this, id] {
					const auto requested = EditRequested;
					if (requested) {
						requested(id);
					}
				});
			};
			if (!aCard.Draft) {
				// [[BPR-1741]]. A reaction names its post.
				view->ReactionRequested = [this, id = post.Id](const core::reaction_content aContent) {
					const auto requested = Reaction;
					if (requested) {
						requested(id, aContent);
					}
				};
			}
			// [[BPR-1667]]. A review's missing body is said, never borrowed.
			// [[BPR-1779]]: in time order a body-less review has no card; its
			// comments are listed in their own right under its line.
			if (!aCard.Verdict.isEmpty()) {
				view->reader()->set_empty_body_text(QStringLiteral("No overall review comment."));
			}
			if (Style.Feed && !aCard.Draft) {
				view->reader()->set_context_menu_builder([this, id = post.Id, author = post.Mine ? QString{ } : post.Author, addAuthorRead, addEdit](QMenu& aMenu) {
					aMenu.addSeparator();
					aMenu.setToolTipsVisible(true);
					addEdit(aMenu);
					auto* const open = aMenu.addAction(QStringLiteral("Open in Review"));
					open->setObjectName(QStringLiteral("postOpenInReview"));
					// [[BPR-1581]]. The core's route decides: any comment on a
					// file has a place in Review, an outdated one among its
					// file's threads without a line.
					const auto route = core::route_workbench_thread(core::open_workbench_thread_intent{
						.Destination = core::workbench_thread_destination::review,
						.Origin      = core::workbench_thread_origin::discuss,
						.OnFile      = Style.OnFile,
						.Placed      = Style.HasCodeAnchor,
					});
					open->setEnabled(route.Available && static_cast<bool>(OpenInReviewRequested));
					open->setToolTip(route.Available ? QStringLiteral("Open this comment inline in Review") : QStringLiteral("This comment is not on a file; Review shows a file's threads beside its code."));
					connect(open, &QAction::triggered, this, [this, id] {
						// The navigation can replace this card; keep the callback alive.
						const auto dispatch = OpenInReviewRequested;
						if (dispatch) {
							dispatch(id);
						}
					});
					addAuthorRead(aMenu, author);
				});
			} else if (!aCard.Draft) {
				// [[BPR-1581]]. In Review a comment's own menu shows it in
				// Discuss, with the rest of the conversation; its tools stay
				// in its name row.
				view->reader()->set_extended_menu(true);
				view->reader()->set_context_menu_builder([this, id = post.Id, author = post.Mine ? QString{ } : post.Author, addAuthorRead, addEdit](QMenu& aMenu) {
					aMenu.addSeparator();
					aMenu.setToolTipsVisible(true);
					addEdit(aMenu);
					auto* const show = aMenu.addAction(QStringLiteral("Show in Discuss"));
					show->setObjectName(QStringLiteral("postShowInDiscuss"));
					show->setEnabled(static_cast<bool>(ShowInDiscussRequested));
					show->setToolTip(QStringLiteral("Show this comment in Discuss, with the rest of the conversation"));
					connect(show, &QAction::triggered, this, [this, id] {
						const auto dispatch = ShowInDiscussRequested;
						if (dispatch) {
							dispatch(id);
						}
					});
					addAuthorRead(aMenu, author);
				});
			}
			view->reader()->set_link_dispatch([this, id = post.Id](const std::string& aDestination) {
				if (Link) {
					Link(id, QString::fromStdString(aDestination));
				}
			});
			// RFC-BPR-0084. A published post's images load; a draft's stay text.
			// [[BPR-1562]]. Its fenced code is classified, likewise.
			if (!aCard.Draft) {
				view->reader()->set_images_shown(ImagesShown);
				view->reader()->set_code_syntax_dispatch([this](std::vector<application::markdown_code_syntax_request> aRequests) {
					if (CodeRequest) {
						CodeRequest(std::move(aRequests));
					}
				});
				view->reader()->set_image_dispatch([this, id = post.Id](std::vector<core::markdown_image_reference> aReferences) {
					if (ImageRequest) {
						ImageRequest(id, std::move(aReferences));
					}
				});
				view->reader()->set_permalink_dispatch([this](std::vector<application::markdown_blob_snippet_request> aRequests) {
					if (PermalinkRequest) {
						PermalinkRequest(std::move(aRequests));
					}
				});
			}
			view->HeightChanged = [this] {
				if (HeightChanged) {
					HeightChanged();
				}
			};
			Posts.push_back(view);
			column->addWidget(view);
			if (tree) {
				view->RailPressed = [this](const std::size_t aRail) { toggle_tree_fold(aRail); };
				view->TreeHover   = [this](const std::optional<std::size_t> aPost, const std::optional<std::size_t> aRail) { hover_tree(aPost, aRail); };
			}
			// RFC-BPR-0127 ([[BPR-2158]]). My Local reply inside a published
			// thread: Make draft moves it to my draft reply here, its words
			// can be copied, or it is deleted once the window has asked.
			if (post.Local && !aCard.Local) {
				auto* const localRow = new QHBoxLayout{ };
				localRow->setContentsMargins(text_left, 0, text_right, 4);
				localRow->setSpacing(4);
				// Owner look v005: the state control every comment of mine has;
				// a refused Draft is the struck pencil, its reason the tooltip.
				auto* const state = new comment_state_toggle{ QPalette::Base, this };
				state->setObjectName(QStringLiteral("threadLocalReplyState"));
				state->setProperty("postIdentity", QString::fromStdString(post.Id));
				state->local_button()->setObjectName(QStringLiteral("threadLocalReplyLocal"));
				state->draft_button()->setObjectName(QStringLiteral("threadLocalReplyMakeDraft"));
				state->draft_button()->setText(post.LocalMakeDraft.isEmpty() ? QStringLiteral("Make draft") : post.LocalMakeDraft);
				state->set_names(QStringLiteral("Local reply, only on this computer"), post.LocalMakeDraft.isEmpty() ? QStringLiteral("Make draft") : post.LocalMakeDraft);
				state->set_local(true, QStringLiteral("Only on this computer"));
				state->set_draft(!post.LocalMakeDraft.isEmpty(), post.LocalMakeDraft.isEmpty() ? post.LocalMakeDraftWhy : QStringLiteral("Make it your draft reply here"));
				state->set_state(comment_state_toggle::state::local);
				state->DraftChosen = [this, id = post.Id] { if (PostAction) { PostAction(card_action::make_draft, id); } };
				localRow->addWidget(state);
				auto* const copy = card_button(this);
				copy->setObjectName(QStringLiteral("threadLocalReplyCopy"));
				copy->setAutoRaise(true);
				copy->setText(QStringLiteral("Copy text"));
				copy->setToolTip(QStringLiteral("Copy the reply as written"));
				copy->setIcon(conversation_icon(conversation_glyph::copy, palette));
				copy->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
				copy->setFocusPolicy(Qt::StrongFocus);
				connect(copy, &QToolButton::clicked, this, [this, id = post.Id] { if (PostAction) { PostAction(card_action::copy_local, id); } });
				localRow->addWidget(copy);
				localRow->addStretch(1);
				auto* const remove = tool(this, QStringLiteral("threadLocalReplyDelete"), QStringLiteral("Delete local reply"), conversation_glyph::trash, palette);
				remove->setProperty("postIdentity", QString::fromStdString(post.Id));
				connect(remove, &QToolButton::clicked, this, [this, id = post.Id] { if (PostAction) { PostAction(card_action::delete_local, id); } });
				localRow->addWidget(remove);
				column->addLayout(localRow);
			}
			first = false;
		}
		if (tree) {
			build_tree(aCard, *column);
		}

		Foot                = new QWidget{ this };
		auto* const footRow = new QVBoxLayout{ Foot };
		// [[BPR-1374]]. What became of the thread my unsent reply answers,
		// said once, above what can be done about it.
		auto* notice = static_cast<QLabel*>(nullptr);
		if (!aCard.Notice.isEmpty()) {
			notice = new QLabel{ aCard.Notice, Foot };
			notice->setObjectName(QStringLiteral("threadReplyNotice"));
			notice->setWordWrap(true);
			notice->setTextFormat(Qt::PlainText);
			notice->setAccessibleName(aCard.Notice);
			auto ink = notice->palette();
			ink.setColor(QPalette::WindowText, Style.Colours.Ink2);
			notice->setPalette(ink);
		}
		if (aCard.Writing) {
			build_composer(aCard, *footRow);
		} else if (aCard.Draft && aCard.UnsentReply.has_value()) {
			// [[BPR-1374]]. My kept reply: its thread is gone, so it is never
			// sent there. Its words can become a comment on its line, be
			// copied, or be discarded; nothing here publishes.
			footRow->setContentsMargins(text_left, 2, text_right, 10);
			footRow->setSpacing(8);
			if (notice != nullptr) {
				footRow->addWidget(notice);
			}
			auto* const actions = new QHBoxLayout{ };
			actions->setSpacing(4);
			if (aCard.KeepableAsComment) {
				auto* const keep = new note_button{ note_button::kind::primary, QStringLiteral("Keep as comment"), Foot };
				keep->setObjectName(QStringLiteral("threadKeepReplyAsComment"));
				keep->setIcon(conversation_icon(conversation_glyph::edit, palette));
				keep->setToolTip(aCard.Line ? QStringLiteral("Keep these words as a new comment on line %1. Nothing is published.").arg(*aCard.Line)
											: QStringLiteral("Keep these words as a new comment on their line. Nothing is published."));
				keep->set_style(Style);
				connect(keep, &QAbstractButton::clicked, this, [this] { if (Action) { Action(card_action::keep_reply_as_comment); } });
				actions->addWidget(keep);
			}
			auto* const copy = card_button(Foot);
			copy->setObjectName(QStringLiteral("threadCopyReply"));
			copy->setAutoRaise(true);
			copy->setText(QStringLiteral("Copy text"));
			copy->setToolTip(QStringLiteral("Copy the reply as written"));
			copy->setIcon(conversation_icon(conversation_glyph::copy, palette));
			copy->setProperty("conversationGlyph", static_cast<int>(conversation_glyph::copy));
			copy->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
			copy->setFocusPolicy(Qt::StrongFocus);
			connect(copy, &QToolButton::clicked, this, [this] { if (Action) { Action(card_action::copy_reply); } });
			actions->addWidget(copy);
			actions->addStretch(1);
			auto* const discard = tool(Foot, QStringLiteral("threadDiscardReply"), QStringLiteral("Discard reply"), conversation_glyph::trash, palette);
			connect(discard, &QToolButton::clicked, this, [this] { if (Action) { Action(card_action::discard_reply); } });
			actions->addWidget(discard);
			footRow->addLayout(actions);
		} else if (aCard.Local) {
			// RFC-BPR-0127 ([[BPR-2158]]). My Local comment: only on this
			// computer. Make draft moves it (the same words and place, not in
			// the review); its words can be copied or it can be deleted.
			// Nothing here sends it.
			footRow->setContentsMargins(text_left, 2, text_right, 10);
			footRow->setSpacing(8);
			if (notice != nullptr) {
				footRow->addWidget(notice);
			}
			auto* const actions = new QHBoxLayout{ };
			actions->setSpacing(4);
			auto* const state = new comment_state_toggle{ QPalette::Base, Foot };
			state->setObjectName(QStringLiteral("threadLocalStateControl"));
			state->local_button()->setObjectName(QStringLiteral("threadLocalStateLocal"));
			state->draft_button()->setObjectName(QStringLiteral("threadMakeDraft"));
			const auto offer = aCard.LocalComment.MakeDraft.isEmpty() ? QStringLiteral("Make draft") : aCard.LocalComment.MakeDraft;
			state->draft_button()->setText(offer);
			state->set_names(comment_state_words(true, false, false), offer);
			state->set_local(true, QStringLiteral("Only on this computer"));
			state->set_draft(!aCard.LocalComment.MakeDraft.isEmpty(), aCard.LocalComment.MakeDraft.isEmpty() ? aCard.LocalComment.MakeDraftWhy : offer == QStringLiteral("Make draft") ? QStringLiteral("Make it a draft here, not in your review")
																																													   : QStringLiteral("%1, not in your review").arg(offer));
			state->set_state(comment_state_toggle::state::local);
			state->DraftChosen = [this] { if (Action) { Action(card_action::make_draft); } };
			actions->addWidget(state);
			auto* const copy = card_button(Foot);
			copy->setObjectName(QStringLiteral("threadCopyLocal"));
			copy->setAutoRaise(true);
			copy->setText(QStringLiteral("Copy text"));
			copy->setToolTip(QStringLiteral("Copy the comment as written"));
			copy->setIcon(conversation_icon(conversation_glyph::copy, palette));
			copy->setProperty("conversationGlyph", static_cast<int>(conversation_glyph::copy));
			copy->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
			copy->setFocusPolicy(Qt::StrongFocus);
			connect(copy, &QToolButton::clicked, this, [this] { if (Action) { Action(card_action::copy_local); } });
			actions->addWidget(copy);
			actions->addStretch(1);
			auto* const discard = tool(Foot, QStringLiteral("threadDeleteLocal"), QStringLiteral("Delete local comment"), conversation_glyph::trash, palette);
			connect(discard, &QToolButton::clicked, this, [this] { if (Action) { Action(card_action::delete_local); } });
			actions->addWidget(discard);
			footRow->addLayout(actions);
		} else if (aCard.Draft && aCard.MovedSuggestion) {
			// [[BPR-1733]]. My kept suggestion from an earlier head: written
			// again at its lines here when the core carries it, or its change
			// copied. Nothing here publishes.
			footRow->setContentsMargins(text_left, 2, text_right, 10);
			footRow->setSpacing(8);
			if (notice != nullptr) {
				footRow->addWidget(notice);
			}
			auto* const actions = new QHBoxLayout{ };
			actions->setSpacing(4);
			if (aCard.Carryable) {
				auto* const carry = new note_button{ note_button::kind::primary, QStringLiteral("Carry to the new head"), Foot };
				carry->setObjectName(QStringLiteral("threadCarrySuggestion"));
				carry->setIcon(conversation_icon(conversation_glyph::edit, palette));
				carry->setToolTip(QStringLiteral("Write this suggestion again on these lines of this head. The draft from the earlier head is deleted once the new one is saved. Nothing is published."));
				carry->set_style(Style);
				connect(carry, &QAbstractButton::clicked, this, [this] { if (Action) { Action(card_action::carry_suggestion); } });
				actions->addWidget(carry);
			}
			auto* const copy = card_button(Foot);
			copy->setObjectName(QStringLiteral("threadCopyChange"));
			copy->setAutoRaise(true);
			copy->setText(QStringLiteral("Copy change"));
			copy->setEnabled(!aCard.Change.isEmpty());
			copy->setToolTip(aCard.Change.isEmpty() ? QStringLiteral("This suggestion deletes its lines, so there is no text to copy") : QStringLiteral("Copy the suggested lines"));
			copy->setIcon(conversation_icon(conversation_glyph::copy, palette));
			copy->setProperty("conversationGlyph", static_cast<int>(conversation_glyph::copy));
			copy->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
			copy->setFocusPolicy(Qt::StrongFocus);
			connect(copy, &QToolButton::clicked, this, [this] { if (Action) { Action(card_action::copy_change); } });
			actions->addWidget(copy);
			actions->addStretch(1);
			footRow->addLayout(actions);
		} else if (aCard.Draft) {
			footRow->setContentsMargins(text_left, 4, text_right, 10);
			auto* const actions = new QHBoxLayout{ };
			actions->setSpacing(4);
			auto* const publish = new note_button{ note_button::kind::primary, QStringLiteral("Publish"), Foot };
			publish->setObjectName(QStringLiteral("threadPublishDraft"));
			publish->setIcon(conversation_icon(conversation_glyph::send, palette));
			publish->set_style(Style);
			connect(publish, &QAbstractButton::clicked, this, [this] { if (Action) { Action(card_action::publish_draft); } });
			auto* const edit = card_button(Foot);
			edit->setObjectName(QStringLiteral("threadEditDraft"));
			edit->setAutoRaise(true);
			edit->setText(QStringLiteral("Edit"));
			edit->setIcon(conversation_icon(conversation_glyph::edit, palette));
			edit->setProperty("conversationGlyph", static_cast<int>(conversation_glyph::edit));
			edit->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
			edit->setFocusPolicy(Qt::StrongFocus);
			connect(edit, &QToolButton::clicked, this, [this] { if (Action) { Action(card_action::edit_draft); } });
			auto* const remove = tool(Foot, QStringLiteral("threadDeleteDraft"), QStringLiteral("Delete draft"), conversation_glyph::trash, palette);
			connect(remove, &QToolButton::clicked, this, [this] { if (Action) { Action(card_action::delete_draft); } });
			// RFC-BPR-0127 ([[BPR-2158]]). Keep local: the same words and place,
			// out of the review, only on this computer.
			auto* const keep = new comment_state_toggle{ QPalette::Base, Foot };
			keep->setObjectName(QStringLiteral("threadDraftState"));
			keep->local_button()->setObjectName(QStringLiteral("threadKeepLocal"));
			keep->draft_button()->setObjectName(QStringLiteral("threadDraftStateDraft"));
			keep->local_button()->setText(QStringLiteral("Keep local"));
			keep->set_names(QStringLiteral("Keep local"), comment_state_words(false, true, aCard.Pending));
			keep->set_local(true, QStringLiteral("Keep it only on this computer"));
			keep->set_draft(true, aCard.Pending ? QStringLiteral("Draft, in your review") : QStringLiteral("Draft, not in your review"));
			keep->set_state(comment_state_toggle::state::draft);
			keep->LocalChosen = [this] { if (Action) { Action(card_action::keep_local); } };
			// [[BPR-1345]]. A pending draft goes with the review; it is opened
			// to change it, and nothing here publishes it on its own.
			actions->addWidget(keep);
			if (aCard.Pending) {
				publish->hide();
			} else {
				actions->addWidget(publish);
			}
			actions->addWidget(edit);
			actions->addStretch(1);
			actions->addWidget(remove);
			footRow->addLayout(actions);
		} else if (aCard.Kind == QStringLiteral("Inline thread") || aCard.Path.isEmpty()) {
			footRow->setContentsMargins(gut_left, 8, text_right, 10);
			if (notice != nullptr) {
				notice->setContentsMargins(text_left - gut_left, 0, 0, 0);
				footRow->addWidget(notice);
			}
			// [[BPR-1746]]. A thread GitHub says this viewer cannot reply
			// in has no Reply field: one quiet line in its place says why, as
			// the outdated note does, in the card's secondary ink.
			if (aCard.ReplyRefusal != core::thread_reply_refusal::none) {
				auto* const refusal = new QLabel{ thread_reply_refusal_text(aCard.ReplyRefusal), Foot };
				refusal->setObjectName(QStringLiteral("threadReplyRefusal"));
				refusal->setWordWrap(true);
				refusal->setTextFormat(Qt::PlainText);
				refusal->setFont(scaled(font(), 0.92));
				refusal->setAccessibleName(refusal->text());
				auto ink = refusal->palette();
				ink.setColor(QPalette::WindowText, Style.Colours.Ink2);
				refusal->setPalette(ink);
				footRow->addWidget(refusal, 1);
				add_ask(*footRow, Foot, QStringLiteral("threadAsk"));
			} else {
				// [[BPR-1374]]. My unsent reply in this thread is opened by Reply.
				ReplyField = new note_button{ note_button::kind::reply_field, aCard.UnsentReply.has_value() ? QStringLiteral("Continue your reply") : QStringLiteral("Reply"), Foot };
				ReplyField->setObjectName(QStringLiteral("threadReplyField"));
				ReplyField->setToolTip(QStringLiteral("Reply  R"));
				ReplyField->setAccessibleName(QStringLiteral("Reply"));
				ReplyField->set_style(Style);
				connect(ReplyField, &QAbstractButton::clicked, this, [this] { if (Action) { Action(card_action::reply); } });
				// [[BPR-2174]] (owner, look v007 of RFC-BPR-0127: "why is this
				// draft reply minimized like that?"). My draft reply is a post
				// of mine after the thread's posts, its words whole, with Edit
				// among its tools; under it the state control every comment of
				// mine has (owner look v005): Local keeps it here.
				DraftReplyBlock   = new QWidget{ this };
				auto* const block = new QVBoxLayout{ DraftReplyBlock };
				DraftReplyBlock->setObjectName(QStringLiteral("threadDraftReply"));
				block->setContentsMargins(0, 0, 0, 0);
				block->setSpacing(0);
				auto* const stateRow = new QHBoxLayout{ };
				stateRow->setContentsMargins(text_left, 0, text_right, 4);
				stateRow->setSpacing(4);
				DraftReplyState = new comment_state_toggle{ QPalette::Base, DraftReplyBlock };
				DraftReplyState->setObjectName(QStringLiteral("threadDraftReplyState"));
				DraftReplyState->local_button()->setObjectName(QStringLiteral("threadDraftReplyKeepLocal"));
				DraftReplyState->draft_button()->setObjectName(QStringLiteral("threadDraftReplyDraft"));
				DraftReplyState->set_names(QStringLiteral("Keep local"), QStringLiteral("Draft reply, not sent"));
				DraftReplyState->set_local(true, QStringLiteral("Keep it only on this computer"));
				DraftReplyState->set_draft(true, QStringLiteral("Your draft reply, not sent"));
				DraftReplyState->set_state(comment_state_toggle::state::draft);
				DraftReplyState->LocalChosen = [this] {
					if (DraftReplyId.has_value() && PostAction) {
						PostAction(card_action::keep_local, "draft:unpublished:" + std::to_string(DraftReplyId->value()));
					}
				};
				stateRow->addWidget(DraftReplyState);
				// Edit, as my draft comment's card has it: the words open in
				// the Reply field.
				auto* const edit = card_button(DraftReplyBlock);
				edit->setObjectName(QStringLiteral("threadDraftReplyEdit"));
				edit->setAutoRaise(true);
				edit->setText(QStringLiteral("Edit"));
				edit->setToolTip(QStringLiteral("Edit your draft reply  R"));
				edit->setIcon(conversation_icon(conversation_glyph::edit, palette));
				edit->setProperty("conversationGlyph", static_cast<int>(conversation_glyph::edit));
				edit->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
				edit->setFocusPolicy(Qt::StrongFocus);
				connect(edit, &QToolButton::clicked, this, [this] { if (Action) { Action(card_action::reply); } });
				stateRow->addWidget(edit);
				stateRow->addStretch(1);
				block->addLayout(stateRow);
				DraftReplyBlock->hide();
				auto* const field = new QHBoxLayout{ };
				field->setContentsMargins(0, 0, 0, 0);
				field->setSpacing(6);
				field->addWidget(ReplyField, 1);
				add_ask(*field, Foot, QStringLiteral("threadAsk"));
				footRow->addLayout(field);
				present_unsent_reply(aCard);
			}
			// [[BPR-1741]]. Where GitHub puts it: at the thread's end,
			// beside Reply, for a viewer GitHub lets resolve the thread.
			if (Style.ResolutionOffered && aCard.Kind == QStringLiteral("Inline thread") && aCard.ResolutionPermitted) {
				ResolveConversation = new note_button{ note_button::kind::secondary, aCard.Resolved ? QStringLiteral("Unresolve conversation") : QStringLiteral("Resolve conversation"), Foot };
				ResolveConversation->setObjectName(QStringLiteral("threadResolveConversation"));
				ResolveConversation->setAccessibleName(ResolveConversation->text());
				ResolveConversation->setToolTip(aCard.Resolved ? QStringLiteral("Reopen this conversation on GitHub") : QStringLiteral("Mark this conversation resolved on GitHub"));
				ResolveConversation->setEnabled(!aCard.ResolutionPending);
				ResolveConversation->set_style(Style);
				connect(ResolveConversation, &QAbstractButton::clicked, this, [this, resolved = aCard.Resolved] {
					if (Action) {
						Action(resolved ? card_action::unresolve : card_action::resolve);
					}
				});
				footRow->addWidget(ResolveConversation);
			}

			Editor             = new reply_frame{ Style.Colours.Signal, Style.Colours.CodeBackground.isValid() ? Style.Colours.CodeBackground : Style.Colours.Panel, Foot };
			auto* const editor = new QVBoxLayout{ Editor };
			editor->setContentsMargins(12, 11, 12, 11);
			editor->setSpacing(7);
			// [[BPR-1745]]. An outdated thread's reply goes to the thread,
			// not a line; one quiet line above the field says so, in the
			// card's secondary ink, and nothing else changes.
			if (aCard.ReplyOnThread) {
				auto* const outdated = new QLabel{ tr("Outdated: this thread's line has changed since it was written"), Editor };
				outdated->setObjectName(QStringLiteral("threadReplyOutdatedNote"));
				outdated->setWordWrap(true);
				outdated->setTextFormat(Qt::PlainText);
				outdated->setFont(scaled(font(), 0.92));
				outdated->setAccessibleName(outdated->text());
				auto ink = outdated->palette();
				ink.setColor(QPalette::WindowText, Style.Colours.Ink2);
				outdated->setPalette(ink);
				editor->addWidget(outdated);
			}
			ReplyBox                                  = new reply_text{ Editor };
			static_cast<reply_text*>(ReplyBox)->Refit = [this] {
				if (HeightChanged) {
					HeightChanged();
				}
			};
			static_cast<reply_text*>(ReplyBox)->set_maximum(FieldMaximum);
			static_cast<reply_text*>(ReplyBox)->set_code_font(Style.CodeFont);
			bind_code_syntax(aCard);
			ReplyBox->viewport()->installEventFilter(this);
			ReplyBox->setAccessibleName(aCard.ReplyOnThread ? QStringLiteral("Reply to the outdated thread")
											: aCard.Line    ? QStringLiteral("Reply to the thread on line %1").arg(*aCard.Line)
															: QStringLiteral("Reply"));
			editor->addWidget(ReplyBox);
			auto* const controls = new QHBoxLayout{ };
			controls->setSpacing(6);
			// The composer's own label controls ([[BPR-1083]]): the chip and
			// its menu, and ⌘L. The drawer is too narrow for the decoration
			// toggles; they stay in the menu, and the chip's mark shows them.
			Labels = new feedback_label_controls{ ReplyBox, Editor };
			Labels->setObjectName(QStringLiteral("threadReplyLabels"));
			Labels->set_decoration_toggles(false);
			Labels->set_theme(Style.Marks);
			style_reply_chip(*Labels->chip(), Style);
			controls->addWidget(Labels);
			// RFC-BPR-0128 ([[BPR-2164]]). The thread's Ask beside the label
			// picker: Plain, Ask, Publish.
			add_ask(*controls, Editor, QStringLiteral("threadReplyAsk"));
			// [[BPR-1084]]. A small mark beside the chip, shown only for a
			// suggested change; its tooltip says what GitHub will do with it.
			Placement  = aCard.Suggestion;
			Suggestion = new suggestion_mark{ Editor };
			Suggestion->setObjectName(QStringLiteral("threadReplySuggestionMark"));
			// [[BPR-2051]], owner look 2026-11-10 ("placed pretty consistently
			// across the whole app surface"): Enhance is the first control
			// of the row under the field, on every surface that has it.
			build_enhance(*controls, enhance_surface::reply);
			build_ask_about(*controls);
			controls->addWidget(Suggestion);
			controls->addStretch(1);
			// Owner look v002 ([[BPR-2158]]): "this compose looks like a
			// mess". The writing tools keep the first row; the state and
			// the sending actions take a row of their own under them, so
			// nothing is cut to a letter in a narrow drawer.
			auto* const actions = new QHBoxLayout{ };
			actions->setSpacing(6);
			// RFC-BPR-0127 ([[BPR-2158]]). In a thread the state control is
			// Local and Reply: Local keeps the reply only on this computer,
			// inside this thread, with Save (⌘↩) in Send's place.
			{
				auto* const states = new comment_state_toggle{ QPalette::Base, Editor };
				states->setObjectName(QStringLiteral("threadReplyState"));
				states->setAccessibleName(QStringLiteral("Reply state"));
				StateToggle = states;
				StateLocal  = states->local_button();
				StateDraft  = states->draft_button();
				StateLocal->setObjectName(QStringLiteral("threadReplyStateLocal"));
				StateDraft->setObjectName(QStringLiteral("threadReplyStateReply"));
				StateDraft->setText(QStringLiteral("Reply"));
				states->set_names(QStringLiteral("Local reply, only on this computer"), QStringLiteral("Reply, sent to the thread"));
				states->set_draft(true, QStringLiteral("A reply you send to the thread"));
				states->set_state(comment_state_toggle::state::draft);
				states->LocalChosen = [this] { choose_local(true, false); };
				states->DraftChosen = [this] { choose_local(false, false); };
				actions->addWidget(states);
				actions->addStretch(1);
			}
			auto* const cancel = new quiet_tool_button{ Editor };
			cancel->setObjectName(QStringLiteral("threadReplyCancel"));
			cancel->setAutoRaise(true);
			cancel->setText(QStringLiteral("Cancel"));
			cancel->setFocusPolicy(Qt::StrongFocus);
			connect(cancel, &QToolButton::clicked, this, [this] { if (Action) { Action(card_action::cancel_reply); } });
			actions->addWidget(cancel);
			Publish = new note_button{ note_button::kind::primary, aCard.Path.isEmpty() ? QStringLiteral("Send") : QStringLiteral("Publish"), Editor };
			Publish->setObjectName(QStringLiteral("threadReplyPublish"));
			Publish->setIcon(conversation_icon(conversation_glyph::send, palette));
			Publish->setToolTip(QStringLiteral("Publish reply  %1").arg(QKeySequence{ Qt::CTRL | Qt::Key_Return }.toString(QKeySequence::NativeText)));
			Publish->set_style(Style);
			connect(Publish, &QAbstractButton::clicked, this, [this] { if (Action) { Action(card_action::publish_reply); } });
			actions->addWidget(Publish);
			SaveLocal = new note_button{ note_button::kind::primary, QStringLiteral("Save"), Editor };
			SaveLocal->setObjectName(QStringLiteral("threadReplySaveLocal"));
			SaveLocal->setAccessibleName(QStringLiteral("Save local reply"));
			SaveLocal->setToolTip(QStringLiteral("Keep it only on this computer  %1").arg(QKeySequence{ Qt::CTRL | Qt::Key_Return }.toString(QKeySequence::NativeText)));
			SaveLocal->setAccessibleDescription(QStringLiteral("Saves this reply only on this computer, inside this thread. It is never sent."));
			SaveLocal->set_style(Style);
			SaveLocal->hide();
			connect(SaveLocal, &QAbstractButton::clicked, this, [this] { if (Action) { Action(card_action::save_local); } });
			actions->addWidget(SaveLocal);
			editor->addLayout(controls);
			editor->addLayout(actions);
			editor->addWidget(EnhancePanel);
			ReplyStatus = new QLabel{ Editor };
			ReplyStatus->setObjectName(QStringLiteral("threadReplyStatus"));
			ReplyStatus->setWordWrap(true);
			ReplyStatus->setTextFormat(Qt::PlainText);
			ReplyStatus->setFont(scaled(font(), 0.92));
			ReplyStatus->hide();
			editor->addWidget(ReplyStatus);
			Labels->set_status_sink([this](const QString& aText) {
				ReplyStatus->setText(aText);
				ReplyStatus->setAccessibleName(aText);
				ReplyStatus->setVisible(!aText.isEmpty());
				if (HeightChanged) {
					HeightChanged();
				}
			});
			footRow->addWidget(Editor);
			Editor->hide();
			connect(ReplyBox, &QPlainTextEdit::textChanged, this, [this] {
				if (!ReplyStatus->isHidden()) {
					ReplyStatus->hide();
				}
				refresh_reply_controls();
				if (!Applying && ReplyText) {
					ReplyText(ReplyBox->toPlainText());
				}
				if (HeightChanged) {
					HeightChanged();
				}
			});
		}
		if (notice != nullptr && footRow->indexOf(notice) < 0) {
			delete notice;
		}
		if (DraftReplyBlock != nullptr) {
			column->addWidget(DraftReplyBlock);
		}
		column->addWidget(Foot);
		refresh_reply_controls();
	}

	void open_thread_card::build_composer(const thread_card& aCard, QVBoxLayout& aFoot)
	{
		// [[BPR-1212]]. The new comment, written in place at its line: the
		// field, the label chip and its codes, what a suggestion changes, and
		// a foot that says who sees it, with Discard and Publish.
		const auto& palette = this->palette();
		aFoot.setContentsMargins(10, 8, text_right, 10);
		aFoot.setSpacing(7);
		Editor = new reply_frame{ Style.Colours.Signal, Style.Colours.CodeBackground.isValid() ? Style.Colours.CodeBackground : Style.Colours.Panel, Foot };
		Editor->setObjectName(QStringLiteral("threadDraftEditor"));
		auto* const editor = new QVBoxLayout{ Editor };
		editor->setContentsMargins(12, 11, 12, 11);
		editor->setSpacing(7);
		ReplyBox = new reply_text{ Editor };
		ReplyBox->setObjectName(QStringLiteral("threadDraftText"));
		static_cast<reply_text*>(ReplyBox)->Refit = [this] {
			if (HeightChanged) {
				HeightChanged();
			}
		};
		static_cast<reply_text*>(ReplyBox)->set_maximum(FieldMaximum);
		static_cast<reply_text*>(ReplyBox)->set_code_font(Style.CodeFont);
		bind_code_syntax(aCard);
		ReplyBox->viewport()->installEventFilter(this);
		const auto line = aCard.Line.value_or(0U);
		ReplyBox->setAccessibleName(QStringLiteral("Comment on line %1").arg(line));
		ReplyBox->setPlaceholderText(QStringLiteral("Comment on line %1. Type : at the start for a label.").arg(line));
		editor->addWidget(ReplyBox);
		auto* const controls = new QHBoxLayout{ };
		controls->setSpacing(6);
		Labels = new feedback_label_controls{ ReplyBox, Editor };
		Labels->setObjectName(QStringLiteral("threadDraftLabels"));
		Labels->set_decoration_toggles(false);
		Labels->set_theme(Style.Marks);
		style_reply_chip(*Labels->chip(), Style);
		controls->addWidget(Labels);
		// [[BPR-2172]]. The owner, on look v007 of RFC-BPR-0127: "Can we
		// make this warning take less space, maybe it's just a warning sign
		// on the row above and expands a disclosure on click". The notice
		// is a mark beside the label chip; pressing it (or Space) shows its
		// sentence under the row and pressing it again hides it.
		NoticeMark = tool(Editor, QStringLiteral("threadDraftNoticeMark"), QString{ }, conversation_glyph::warning, palette);
		NoticeMark->setCheckable(true);
		NoticeMark->hide();
		controls->addWidget(NoticeMark, 0, Qt::AlignVCenter);
		connect(NoticeMark, &QToolButton::toggled, this, [this](bool) {
			present_notice_mark();
			if (HeightChanged) {
				HeightChanged();
			}
		});
		Placement  = aCard.Suggestion;
		Suggestion = new suggestion_mark{ Editor };
		Suggestion->setObjectName(QStringLiteral("threadDraftSuggestionMark"));
		// [[BPR-2051]]. Enhance first in the field's own tool row, as on every
		// surface; its suggestion under that row.
		build_enhance(*controls, enhance_surface::comment);
		build_ask_about(*controls);
		// RFC-BPR-0118 ([[BPR-2078]]). Suggest the change is on the field's
		// right-click menu, where its lines can take a suggestion (the
		// coordinator, 2026-11-12: no new visible control while the owner's
		// Ask model is designed); what came of it shows under Enhance's panel.
		SuggestAction = new QAction{ QStringLiteral("Suggest the Change"), this };
		SuggestAction->setObjectName(QStringLiteral("threadDraftSuggestChange"));
		SuggestAction->setToolTip(QStringLiteral("Ask the agent to write this change in the code"));
		SuggestAction->setVisible(false);
		connect(SuggestAction, &QAction::triggered, this, [this] { if (Action) { Action(card_action::suggest_change); } });
		static_cast<reply_text*>(ReplyBox)->ExtendMenu = [this](QMenu& aMenu) {
			if (SuggestAction->isVisible()) {
				aMenu.addSeparator();
				aMenu.addAction(SuggestAction);
			}
		};
		controls->addWidget(Suggestion);
		controls->addStretch(1);
		editor->addLayout(controls);
		editor->addWidget(EnhancePanel);
		SuggestPanel       = new suggest_change_panel{ Editor };
		auto* const first  = new note_button{ note_button::kind::primary, QStringLiteral("Keep change"), SuggestPanel };
		auto* const second = new note_button{ note_button::kind::secondary, QStringLiteral("Discard"), SuggestPanel };
		first->setObjectName(QStringLiteral("suggestChangeFirst"));
		second->setObjectName(QStringLiteral("suggestChangeSecond"));
		first->set_style(Style);
		second->set_style(Style);
		SuggestPanel->set_buttons(first, second);
		connect(first, &QAbstractButton::clicked, this, [this] {
			switch (SuggestPanel->phase()) {
			case agent_suggestion_phase::proposed:
				if (Action) {
					Action(card_action::keep_suggested_change);
				}
				break;
			case agent_suggestion_phase::kept:
				if (Action) {
					Action(card_action::undo_suggested_change);
				}
				break;
			case agent_suggestion_phase::refused:
				SuggestPanel->toggle_reply();
				if (HeightChanged) {
					HeightChanged();
				}
				break;
			case agent_suggestion_phase::running:
			case agent_suggestion_phase::idle:    break;
			}
		});
		connect(second, &QAbstractButton::clicked, this, [this] {
			if (Action) {
				Action(SuggestPanel->phase() == agent_suggestion_phase::proposed ? card_action::discard_suggested_change : card_action::close_suggested_change);
			}
		});
		editor->addWidget(SuggestPanel);
		ReplyStatus = new QLabel{ Editor };
		ReplyStatus->setObjectName(QStringLiteral("threadDraftStatus"));
		ReplyStatus->setWordWrap(true);
		ReplyStatus->setTextFormat(Qt::PlainText);
		ReplyStatus->setFont(scaled(font(), 0.92));
		ReplyStatus->hide();
		editor->addWidget(ReplyStatus);
		Labels->set_status_sink([this](const QString& aText) {
			ReplyStatus->setText(aText);
			ReplyStatus->setAccessibleName(aText);
			ReplyStatus->setVisible(!aText.isEmpty());
			if (HeightChanged) {
				HeightChanged();
			}
		});
		aFoot.addWidget(Editor);
		Change = new suggestion_change_view{ Style, Foot };
		Change->hide();
		aFoot.addWidget(Change);
		// The owner, 2026-12-01: a line GitHub cannot attach the comment to is
		// a warning of its own, apart from the draft's words, with what to do.
		Unattachable = new unattachable_notice_view{ QStringLiteral("threadDraftUnattachable"), Foot };
		Unattachable->set_dispatch([this](const core::unattachable_action aAction) {
			if (!Action) {
				return;
			}
			switch (aAction) {
			case core::unattachable_action::move_to_line:         Action(card_action::move_unattachable); break;
			case core::unattachable_action::ask_agent:            Action(card_action::ask_unattachable); break;
			case core::unattachable_action::post_as_file_comment: Action(card_action::post_unattachable); break;
			}
		});
		aFoot.addWidget(Unattachable);
		// [[BPR-1345]] v002. One row (owner, discard-review v001: "I don't
		// like this button layout, stacked buttons is too much space"): who
		// sees it, Delete, then Add single comment beside the main action.
		// Where the two do not fit, the main action keeps the row and its
		// split arrow carries Add single comment.
		DraftActions = new QBoxLayout{ QBoxLayout::LeftToRight };
		DraftActions->setSpacing(draft_action_spacing);
		// RFC-BPR-0127 ([[BPR-2158]]). Where "Private until you publish"
		// stood, the comment's state: Local or Draft, two segments joined.
		// Local is only on this computer; Draft is meant to be sent.
		// Owner look v005: the same control as every card's (icons only).
		auto* const states = new comment_state_toggle{ QPalette::Base, Foot };
		states->setObjectName(QStringLiteral("threadCommentState"));
		StateToggle = states;
		StateLocal  = states->local_button();
		StateDraft  = states->draft_button();
		StateLocal->setObjectName(QStringLiteral("threadStateLocal"));
		StateDraft->setObjectName(QStringLiteral("threadStateDraft"));
		states->set_names(comment_state_words(true, false, false), QStringLiteral("Draft"));
		states->set_draft(true, QStringLiteral("A draft you can add to your review or post"));
		states->set_state(comment_state_toggle::state::draft);
		states->LocalChosen = [this] { choose_local(true, true); };
		states->DraftChosen = [this] { choose_local(false, true); };
		Privacy             = states;
		DraftActions->addWidget(states);
		LocalWords = new QLabel{ QStringLiteral("Only on this computer. Never sent."), Foot };
		LocalWords->setObjectName(QStringLiteral("threadLocalWords"));
		LocalWords->setTextFormat(Qt::PlainText);
		LocalWords->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
		{
			auto ink = LocalWords->palette();
			ink.setColor(QPalette::WindowText, Style.Colours.Faint);
			LocalWords->setPalette(ink);
		}
		LocalWords->hide();
		DraftActions->addWidget(LocalWords, 1);
		DraftActions->addStretch(0);
		auto* const discard = tool(Foot, QStringLiteral("threadDeleteDraft"), QStringLiteral("Delete this comment"), conversation_glyph::trash, palette);
		discard->setAccessibleName(QStringLiteral("Delete comment"));
		connect(discard, &QToolButton::clicked, this, [this] { if (Action) { Action(card_action::delete_draft); } });
		DraftActions->addWidget(discard);
		// The owner, 2026-10-08: "I don't know how to publish my draft
		// comment". Add single comment says what it does: this one comment,
		// now, exactly as Publish did; Start a review keeps it pending.
		Publish = new note_button{ note_button::kind::secondary, QStringLiteral("Add single comment"), Foot };
		Publish->setObjectName(QStringLiteral("threadPublishDraft"));
		Publish->setAccessibleName(QStringLiteral("Add single comment"));
		Publish->setAccessibleDescription(QStringLiteral("Posts this one comment to the pull request now, on its own. No review is submitted."));
		Publish->set_style(Style);
		connect(Publish, &QAbstractButton::clicked, this, [this] { if (Action) { Action(card_action::publish_draft); } });
		DraftActions->addWidget(Publish);
		ReviewAction = new note_button{ note_button::kind::primary, QStringLiteral("Start a review"), Foot };
		ReviewAction->setObjectName(QStringLiteral("threadReviewDraft"));
		ReviewAction->set_style(Style);
		connect(ReviewAction, &QAbstractButton::clicked, this, [this] {
			if (Action) {
				Action(Review == draft_review_state::pending ? card_action::close_draft : card_action::review_draft);
			}
		});
		// The arrow sits flush against the pill it belongs to.
		auto* const pair = new QHBoxLayout{ };
		pair->setSpacing(0);
		pair->addWidget(ReviewAction);
		SplitAction = new note_button{ note_button::kind::split, QString{ }, Foot };
		SplitAction->setObjectName(QStringLiteral("threadReviewDraftMore"));
		SplitAction->setAccessibleName(QStringLiteral("More ways to send this comment"));
		SplitAction->setToolTip(QStringLiteral("More ways to send this comment"));
		SplitAction->set_style(Style);
		SplitAction->hide();
		connect(SplitAction, &QAbstractButton::clicked, this, [this] {
			auto* const menu = new QMenu{ this };
			menu->setObjectName(QStringLiteral("threadReviewDraftMenu"));
			menu->setAttribute(Qt::WA_DeleteOnClose);
			auto* const single = menu->addAction(Publish->text());
			single->setObjectName(QStringLiteral("threadReviewDraftSingle"));
			single->setShortcuts(shortcut_keys(shortcut_command::draft_single));
			single->setShortcutContext(Qt::WidgetShortcut);
			single->setShortcutVisibleInContextMenu(true);
			single->setToolTip(Publish->toolTip());
			single->setEnabled(Publish->isEnabled());
			connect(single, &QAction::triggered, this, [this] { if (Action) { Action(card_action::publish_draft); } });
			menu->popup(SplitAction->mapToGlobal(QPoint{ SplitAction->width() - menu->sizeHint().width(), SplitAction->height() }));
		});
		pair->addWidget(SplitAction);
		DraftActions->addLayout(pair);
		// [[RFC-BPR-0090]]. A suggestion GitHub cannot apply is held: Convert
		// takes the sending buttons' place (owner, Q3).
		ConvertAction = new note_button{ note_button::kind::primary, QString{ }, Foot };
		ConvertAction->setObjectName(QStringLiteral("threadConvertDraft"));
		ConvertAction->set_style(Style);
		ConvertAction->hide();
		connect(ConvertAction, &QAbstractButton::clicked, this, [this] { if (Action) { Action(card_action::convert_draft); } });
		DraftActions->addWidget(ConvertAction);
		// RFC-BPR-0127. Local's one action: Save (⌘↩). Nothing here can send it.
		SaveLocal = new note_button{ note_button::kind::primary, QStringLiteral("Save"), Foot };
		SaveLocal->setObjectName(QStringLiteral("threadSaveLocal"));
		SaveLocal->setAccessibleName(QStringLiteral("Save local comment"));
		SaveLocal->setToolTip(QStringLiteral("Keep it only on this computer  %1").arg(QKeySequence{ Qt::CTRL | Qt::Key_Return }.toString(QKeySequence::NativeText)));
		SaveLocal->setAccessibleDescription(QStringLiteral("Saves this comment only on this computer. It is never sent."));
		SaveLocal->set_style(Style);
		SaveLocal->hide();
		connect(SaveLocal, &QAbstractButton::clicked, this, [this] { if (Action) { Action(card_action::save_local); } });
		DraftActions->addWidget(SaveLocal);
		aFoot.addLayout(DraftActions);
		present_review_state();
		connect(ReplyBox, &QPlainTextEdit::textChanged, this, [this] {
			if (!ReplyStatus->isHidden() && LastNotice.isEmpty()) {
				ReplyStatus->hide();
			}
			refresh_reply_controls();
			if (!Applying && DraftText) {
				DraftText(ReplyBox->toPlainText());
			}
			if (HeightChanged) {
				HeightChanged();
			}
		});
	}

	void open_thread_card::show_claim_evidence(const QWidget& aChip)
	{
		if (!Style.Claim) {
			return;
		}
		auto* const popup = new QFrame{ this, Qt::Popup };
		popup->setObjectName(QStringLiteral("threadClaimEvidence"));
		popup->setAttribute(Qt::WA_DeleteOnClose);
		popup->setFrameShape(QFrame::StyledPanel);
		popup->setAccessibleName(QStringLiteral("The lines then and now"));
		auto* const column = new QVBoxLayout{ popup };
		column->setContentsMargins(12, 10, 12, 10);
		column->setSpacing(6);
		auto* const lead = new QLabel{ QStringLiteral("Agent's claim: %1. A claim: nothing was resolved or posted.").arg(thread_claim_words(Style.Claim->Claim)), popup };
		lead->setWordWrap(true);
		column->addWidget(lead);
		const auto block = [popup, column](const QString& aTitle, const std::optional<core::returning_lines>& aLines, const QString& aName) {
			auto* const title = new QLabel{ popup };
			title->setTextFormat(Qt::PlainText);
			auto bold = title->font();
			bold.setBold(true);
			title->setFont(bold);
			auto* const text = new QPlainTextEdit{ popup };
			text->setObjectName(aName);
			text->setReadOnly(true);
			text->setLineWrapMode(QPlainTextEdit::NoWrap);
			text->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
			text->setAccessibleName(aTitle);
			if (aLines) {
				title->setText(QStringLiteral("%1, %2").arg(aTitle, QString::fromStdString(aLines->Commit.substr(0U, 7U))));
				auto body = QStringList{ };
				auto line = aLines->FirstLine;
				for (const auto& each : aLines->Lines) {
					body << QStringLiteral("%1  %2").arg(line++, 4).arg(QString::fromStdString(each));
				}
				text->setPlainText(body.join(QLatin1Char('\n')));
			} else {
				title->setText(aTitle);
				text->setPlainText(QStringLiteral("These lines can't be read here."));
			}
			text->setMinimumWidth(480);
			text->setFixedHeight(text->fontMetrics().lineSpacing() * std::min<int>(static_cast<int>(aLines ? aLines->Lines.size() : 1U) + 1, 14) + 12);
			column->addWidget(title);
			column->addWidget(text);
		};
		block(QStringLiteral("When the thread started"), Style.Claim->Then, QStringLiteral("threadClaimThen"));
		block(QStringLiteral("Now"), Style.Claim->Now, QStringLiteral("threadClaimNow"));
		auto* const open = new QPushButton{ QStringLiteral("Open the answer"), popup };
		open->setObjectName(QStringLiteral("threadClaimOpenAnswer"));
		open->setEnabled(static_cast<bool>(Style.ClaimAnswer));
		connect(open, &QPushButton::clicked, popup, [popup, dispatch = Style.ClaimAnswer, turn = Style.Claim->Turn] {
			popup->close();
			if (dispatch) {
				dispatch(turn);
			}
		});
		column->addWidget(open, 0, Qt::AlignRight);
		popup->adjustSize();
		popup->move(aChip.mapToGlobal(QPoint{ aChip.width() - popup->width(), aChip.height() }));
		popup->show();
		open->setFocus(Qt::PopupFocusReason);
	}

	void open_thread_card::add_ask(QBoxLayout& aRow, QWidget* const aParent, const QString& aName)
	{
		if (!Style.AskMenu) {
			return;
		}
		auto* const ask = new ask_menu_button{ aParent };
		ask->setObjectName(aName);
		ask->setAccessibleDescription(tr("Ask the agent a quick question about this thread"));
		ask->set_filler(Style.AskMenu);
		// Look ask-v006: the comments' own button, as the tab's Ask wears it.
		ask->wear_comment_look();
		// The height of the comments' own buttons beside it.
		ask->setFixedHeight(std::max(26, QFontMetrics{ ask->font() }.height() + 8));
		aRow.addWidget(ask, 0, Qt::AlignVCenter);
	}

	void open_thread_card::build_enhance(QBoxLayout& aControls, const enhance_surface aSurface)
	{
		// [[BPR-2051]]. The field's Enhance: an icon in its tool row, and under
		// the field the run, then the suggestion with Use and Discard drawn as
		// this card's own buttons. Nothing changes the field until Use.
		EnhanceButton = new enhance_button{ aSurface, Editor };
		aControls.insertWidget(0, EnhanceButton, 0, Qt::AlignVCenter);
		EnhancePanel    = new enhance_suggestion{ aSurface, Editor };
		auto* const use = new note_button{ note_button::kind::primary, QStringLiteral("Use suggestion"), EnhancePanel };
		use->setObjectName(QStringLiteral("commentEnhanceUse"));
		use->set_style(Style);
		auto* const discard = new note_button{ note_button::kind::secondary, QStringLiteral("Discard"), EnhancePanel };
		discard->setObjectName(QStringLiteral("commentEnhanceDiscard"));
		discard->setAccessibleName(QStringLiteral("Discard suggestion"));
		discard->set_style(Style);
		EnhancePanel->set_buttons(use, discard);
		EnhancePanel->set_text_maximum(FieldMaximum / 2);
		Enhance          = new enhance_binding{ *ReplyBox, aSurface, *EnhanceButton, *EnhancePanel, this };
		EnhanceSurface   = aSurface;
		Enhance->Changed = [this] {
			if (HeightChanged) {
				HeightChanged();
			}
		};
	}

	/// [[BPR-2286]] (owner, 2026-11-19: "I also want to ask about a comment
	/// from a comment or draft composer"). Ask about this, after Enhance in
	/// the field's tool row: a conversation about what is written here, in its
	/// own window. It opens the window and sends nothing, so it wears the
	/// ordinary roles.
	void open_thread_card::build_ask_about(QBoxLayout& aControls)
	{
		AskAbout = new quiet_push_button{ QStringLiteral("Ask about this"), Editor };
		AskAbout->setObjectName(QStringLiteral("commentAskAbout"));
		AskAbout->setFlat(true);
		AskAbout->setToolTip(QStringLiteral("Talk this through with the agent; it can rewrite your draft or write a reply. Nothing is posted."));
		AskAbout->setAccessibleDescription(AskAbout->toolTip());
		AskAbout->hide();
		aControls.insertWidget(EnhanceButton != nullptr ? aControls.indexOf(EnhanceButton) + 1 : 0, AskAbout, 0, Qt::AlignVCenter);
		connect(AskAbout, &QPushButton::clicked, this, [this] {
			if (AskAboutDispatch && ReplyBox != nullptr) {
				AskAboutDispatch(ReplyBox->toPlainText());
			}
		});
	}

	void open_thread_card::bind_ask_about(std::function<void(const QString& aText)> aDispatch)
	{
		AskAboutDispatch = std::move(aDispatch);
		if (AskAbout != nullptr) {
			AskAbout->setVisible(static_cast<bool>(AskAboutDispatch));
		}
	}

	auto open_thread_card::field_text() const -> QString { return ReplyBox != nullptr ? ReplyBox->toPlainText() : QString{ }; }

	auto open_thread_card::replace_field_text(const QString& aBase, const QString& aText) -> bool
	{
		if (ReplyBox == nullptr || ReplyBox->isReadOnly() || ReplyBox->toPlainText() != aBase) {
			return false;
		}
		// One edit Undo takes back, as Enhance's Use is.
		auto cursor = ReplyBox->textCursor();
		cursor.beginEditBlock();
		cursor.select(QTextCursor::Document);
		cursor.insertText(aText);
		cursor.endEditBlock();
		ReplyBox->setTextCursor(cursor);
		ReplyBox->setFocus(Qt::OtherFocusReason);
		return true;
	}

	void open_thread_card::present_agent_suggestion(const agent_suggestion_presentation& aSuggestion)
	{
		if (SuggestAction == nullptr || SuggestPanel == nullptr) {
			return;
		}
		const auto running = aSuggestion.Phase == agent_suggestion_phase::running;
		SuggestAction->setText(running ? QStringLiteral("Stop Suggesting the Change") : QStringLiteral("Suggest the Change"));
		SuggestAction->setVisible(aSuggestion.Offered || running);
		SuggestAction->setEnabled(running || (aSuggestion.Offered && aSuggestion.Phase != agent_suggestion_phase::proposed));
		const auto before     = SuggestPanel->isVisibleTo(Editor);
		const auto lineBefore = SuggestPanel->line_text();
		SuggestPanel->present(aSuggestion);
		if (HeightChanged && (before != SuggestPanel->isVisibleTo(Editor) || lineBefore != SuggestPanel->line_text())) {
			HeightChanged();
		}
	}

	void open_thread_card::bind_enhance(enhance_dispatch aDispatch, enhance_cancel aCancel, enhance_decided aDecided, enhance_prompts aPrompts)
	{
		if (Enhance != nullptr) {
			Enhance->set_prompts(std::move(aPrompts));
			Enhance->set_dispatch(std::move(aDispatch), std::move(aCancel), std::move(aDecided));
		}
	}

	auto open_thread_card::present_enhancement(const enhance_outcome& aOutcome) -> bool { return Enhance != nullptr && Enhance->present(aOutcome); }

	void open_thread_card::present_draft(const std::optional<draft_composer_presentation>& aDraft)
	{
		if (!Writing || ReplyBox == nullptr) {
			return;
		}
		// [[BPR-1329]]. A draft that is publishing is not written, but a retry
		// of that same publication is still offered.
		Publishable = aDraft.has_value() && aDraft->Publishable && (aDraft->Editable || aDraft->Retry);
		ReplyBox->setReadOnly(!aDraft.has_value() || !aDraft->Editable);
		if (Enhance != nullptr) {
			Enhance->refresh();
		}
		if (aDraft.has_value() && ReplyBox->toPlainText() != aDraft->Body) {
			// The draft editor's text arrives. A suggestion's caret goes to
			// the end of the last line inside its block; any other to the end.
			Applying = true;
			ReplyBox->setPlainText(aDraft->Body);
			auto cursor = ReplyBox->textCursor();
			cursor.movePosition(QTextCursor::End);
			// [[BPR-2353]]. Words may follow the block: the caret goes to
			// the line before the block's closing fence, not the text's last.
			if (aDraft->Change.has_value() && !aDraft->InCode && !aDraft->Body.isEmpty()) {
				const auto opening = aDraft->Body.lastIndexOf(QStringLiteral("```suggestion"));
				const auto closing = opening < 0 ? qsizetype{ -1 } : aDraft->Body.indexOf(QStringLiteral("\n```"), opening);
				if (const auto last = closing > 0 ? closing : aDraft->Body.lastIndexOf(QLatin1Char{ '\n' }); last > 0) {
					cursor.setPosition(static_cast<int>(last));
				}
			}
			ReplyBox->setTextCursor(cursor);
			static_cast<reply_text*>(ReplyBox)->show_line_starts();
			Applying = false;
		}
		// [[BPR-2353]] (owner, 2026-11-21). A suggestion no longer turns
		// the whole field into code: the field keeps its font and wraps, and
		// its highlighter sets only a fenced block's own lines in the code
		// font. The exact lines, unwrapped, are the change view's under it,
		// and the drawer never pans sideways.
		// [[RFC-BPR-0090]]. Written in the code, the field holds words only.
		const auto inCode    = aDraft.has_value() && aDraft->InCode;
		const auto suggested = aDraft.has_value() && (aDraft->Change.has_value() || inCode);
		const auto fenced    = aDraft.has_value() && aDraft->Change.has_value() && !inCode;
		const auto lines     = aDraft.has_value() && !aDraft->Lines.isEmpty() ? aDraft->Lines : ReplyBox->accessibleName().section(QLatin1Char{ ' ' }, 2, -1);
		if (aDraft.has_value() && !aDraft->Lines.isEmpty()) {
			ReplyBox->setAccessibleName(QStringLiteral("%1 on %2").arg(suggested ? QStringLiteral("Suggested change") : QStringLiteral("Comment"), aDraft->Lines.toLower()));
			ReplyBox->setPlaceholderText(inCode       ? QStringLiteral("Say why, if you like. The change is written in the code.")
											 : fenced ? QStringLiteral("Edit the lines in the block. Say why above it.")
													  : QStringLiteral("Comment on %1. Type : at the start for a label.").arg(aDraft->Lines.toLower()));
			if (Where != nullptr) {
				Where->setText(aDraft->Lines);
				Where->setAccessibleName(QStringLiteral("Show %1").arg(aDraft->Lines.toLower()));
			}
		}
		if (DraftState != nullptr) {
			static_cast<state_label*>(DraftState)->set_text(suggested ? QStringLiteral("Suggested change") : QStringLiteral("Draft"));
		}
		// RFC-BPR-0127. N opens the composer on Local; the choice is not
		// remembered between comments.
		if (aDraft.has_value() && aDraft->Local != LocalChosen) {
			choose_local(aDraft->Local, false);
		}
		// RFC-BPR-0127. A draft a submitted review holds, or one being
		// published, cannot be kept local: Local is disabled and says why.
		if (StateLocal != nullptr) {
			const auto refusal = aDraft.has_value() ? aDraft->LocalRefusal : QString{ };
			const auto tip     = refusal.isEmpty() ? QStringLiteral("Only on this computer") : refusal;
			StateLocal->setEnabled(refusal.isEmpty());
			if (StateLocal->toolTip() != tip) {
				StateLocal->setToolTip(tip);
				StateLocal->setAccessibleDescription(tip);
			}
		}
		static_cast<suggestion_change_view*>(Change)->present(aDraft.has_value() ? aDraft->Change : std::nullopt, lines, inCode);
		present_agent_suggestion(aDraft.has_value() ? aDraft->AgentSuggestion : agent_suggestion_presentation{ });
		// [[RFC-BPR-0090]]. The code's change counts as content, and a held
		// suggestion offers Convert in place of the sending buttons.
		CodeChange      = inCode && aDraft->Change.has_value() && !aDraft->Change->unchanged();
		const auto held = aDraft.has_value() ? aDraft->Convert : QString{ };
		if (held != ConvertWords && ConvertAction != nullptr && Publish != nullptr && ReviewAction != nullptr && SplitAction != nullptr) {
			ConvertWords = held;
			ConvertAction->setText(held);
			ConvertAction->setAccessibleName(held);
			ConvertAction->setToolTip(held.isEmpty() ? QString{ } : QStringLiteral("GitHub cannot apply this suggestion where it goes. %1 keeps your words and the change, as text on the same lines.").arg(held));
			ConvertAction->setVisible(!held.isEmpty());
			ReviewAction->setVisible(held.isEmpty());
			if (!held.isEmpty()) {
				Publish->hide();
				SplitAction->hide();
			} else {
				Publish->show();
				SplitAction->hide();
				ReviewAction->set_joined(false);
				fit_draft_actions();
			}
			if (HeightChanged) {
				HeightChanged();
			}
		}
		const auto former      = std::exchange(LastNotice, aDraft.has_value() ? aDraft->Notice : QString{ });
		const auto noticeShown = !ReplyStatus->isHidden();
		const auto noticeWords = ReplyStatus->text();
		const auto folded      = std::exchange(NoticeFolds, NoticeMark != nullptr && aDraft.has_value() && aDraft->NoticeFolds && !LastNotice.isEmpty());
		if (NoticeMark != nullptr && (former != LastNotice || folded != NoticeFolds)) {
			// A changed notice starts closed.
			const auto blocker = QSignalBlocker{ NoticeMark };
			NoticeMark->setChecked(false);
		}
		if (NoticeFolds) {
			// [[BPR-2172]]. The notice is the mark; its sentence shows only
			// while the mark is pressed.
			if (!former.isEmpty() && ReplyStatus->text() == former) {
				ReplyStatus->hide();
			}
			present_notice_mark();
		} else if (!LastNotice.isEmpty()) {
			if (NoticeMark != nullptr) {
				NoticeMark->hide();
			}
			ReplyStatus->setText(LastNotice);
			ReplyStatus->setAccessibleName(LastNotice);
			ReplyStatus->show();
		} else {
			if (NoticeMark != nullptr) {
				NoticeMark->hide();
			}
			if (!former.isEmpty() && ReplyStatus->text() == former) {
				// [[BPR-1329]]. A notice that no longer holds goes with it.
				ReplyStatus->hide();
			}
		}
		// Owner look v005 ("a lot of overlap"): a notice that comes or goes
		// changes the composer's height; the card is told, so its rows are
		// laid out apart and none is drawn over the field.
		if ((noticeShown != !ReplyStatus->isHidden() || noticeWords != ReplyStatus->text()) && HeightChanged) {
			HeightChanged();
		}
		Review = aDraft.has_value() ? aDraft->Review : draft_review_state::none;
		present_review_state();
		if (Unattachable != nullptr) {
			const auto unplaced = aDraft.has_value() && aDraft->Unattachable.says();
			Unattachable->present(unplaced && !LocalChosen ? aDraft->Unattachable : unattachable_notice_presentation{ });
			if (unplaced != Unplaced) {
				Unplaced = unplaced;
				present_sending();
			}
		}
		if (Publish != nullptr && aDraft.has_value() && aDraft->Retry) {
			Publish->setText(QStringLiteral("Retry"));
			Publish->setAccessibleName(QStringLiteral("Retry publishing this comment"));
			Publish->updateGeometry();
		}
		if (DraftState != nullptr && Review == draft_review_state::pending) {
			static_cast<state_label*>(DraftState)->set_text(QStringLiteral("Pending"));
		}
		refresh_reply_controls();
		fit_draft_actions();
		if (former != LastNotice) {
			// Invalidate only the changed notice's parent measurement chain. The
			// LayoutRequest below also places the final settled preferred height.
			Editor->layout()->invalidate();
			Foot->layout()->invalidate();
			layout()->invalidate();
		}
		if (HeightChanged) {
			HeightChanged();
		}
	}

	void open_thread_card::present_sending()
	{
		if (Publish == nullptr || ReviewAction == nullptr || SplitAction == nullptr) {
			return;
		}
		// The warning's actions say where the comment goes; Add single
		// comment and Start a review would send it nowhere GitHub takes.
		if (Unplaced || !ConvertWords.isEmpty() || LocalChosen) {
			Publish->hide();
			SplitAction->hide();
			// A pending comment keeps its close.
			ReviewAction->setVisible(!LocalChosen && ConvertWords.isEmpty() && (!Unplaced || Review == draft_review_state::pending));
		} else {
			Publish->show();
			SplitAction->hide();
			ReviewAction->show();
			ReviewAction->set_joined(false);
			fit_draft_actions();
		}
		if (HeightChanged) {
			HeightChanged();
		}
	}

	void open_thread_card::present_notice_mark()
	{
		if (NoticeMark == nullptr || ReplyStatus == nullptr) {
			return;
		}
		const auto has = NoticeFolds && !LastNotice.isEmpty();
		NoticeMark->setVisible(has);
		if (!has) {
			return;
		}
		const auto open = NoticeMark->isChecked();
		// Its name says what it is and what pressing it does; the sentence
		// is its description, so assistive technology reads it whole
		// without opening it.
		NoticeMark->setAccessibleName(open ? QStringLiteral("Placement warning, shown") : QStringLiteral("Placement warning"));
		NoticeMark->setAccessibleDescription(LastNotice);
		NoticeMark->setToolTip(open ? QStringLiteral("Hide the warning") : QStringLiteral("GitHub may not place this comment on its line. Show why"));
		if (open) {
			ReplyStatus->setText(LastNotice);
			ReplyStatus->setAccessibleName(LastNotice);
			ReplyStatus->show();
		} else if (ReplyStatus->text() == LastNotice) {
			ReplyStatus->hide();
		}
	}

	auto open_thread_card::writing() const noexcept -> bool
	{
		return Writing;
	}

	auto open_thread_card::local_chosen() const noexcept -> bool
	{
		return LocalChosen;
	}

	void open_thread_card::choose_local(const bool aLocal, const bool aDispatch)
	{
		if (StateLocal == nullptr || StateDraft == nullptr) {
			return;
		}
		if (StateToggle != nullptr) {
			StateToggle->set_state(aLocal ? comment_state_toggle::state::local : comment_state_toggle::state::draft);
		}
		const auto changed = LocalChosen != aLocal;
		LocalChosen        = aLocal;
		// [[BPR-2192]]. Enhance on a Local comment or reply asks as a note:
		// the agent writes for the reviewer, not for the author.
		if (Enhance != nullptr) {
			Enhance->ask_as(aLocal ? enhance_surface::note : EnhanceSurface);
		}
		// Local's foot: Delete and Save, and the sentence. Draft's is today's.
		if (Publish != nullptr && ReviewAction != nullptr && SplitAction != nullptr) {
			ReviewAction->setVisible(!aLocal && ConvertWords.isEmpty() && !Unplaced);
			if (aLocal) {
				Publish->hide();
				SplitAction->hide();
			} else {
				Publish->setVisible(ConvertWords.isEmpty() && !Unplaced);
				SplitAction->hide();
			}
		}
		// A Local comment is never sent: where GitHub would attach it is moot.
		if (Unattachable != nullptr && aLocal) {
			Unattachable->hide();
		}
		if (ConvertAction != nullptr && aLocal) {
			ConvertAction->hide();
		}
		// In a thread: Save in Send's place.
		if (ReviewAction == nullptr && Publish != nullptr) {
			Publish->setVisible(!aLocal);
		}
		if (SaveLocal != nullptr) {
			SaveLocal->setVisible(aLocal);
		}
		if (LocalWords != nullptr) {
			LocalWords->setVisible(aLocal);
		}
		if (!aLocal) {
			fit_draft_actions();
		}
		if (changed && aDispatch && Action) {
			Action(aLocal ? card_action::compose_local : card_action::compose_draft);
		}
		if (changed && HeightChanged) {
			HeightChanged();
		}
	}

	auto open_thread_card::primary_action() const noexcept -> card_action
	{
		if (LocalChosen) {
			return card_action::save_local;
		}
		switch (Review) {
		case draft_review_state::none:
		case draft_review_state::in_progress: return card_action::review_draft;
		case draft_review_state::pending:     return card_action::close_draft;
		}
		return card_action::review_draft;
	}

	void open_thread_card::present_review_state()
	{
		// [[BPR-1345]]. The frames' two ways out. v002: ⌘↩ is the review's
		// action in every state (Start a review, Add review comment, or on a
		// pending draft the close that keeps it pending), ⌘⇧↩ is Add single
		// comment, and each tooltip names its key.
		if (Publish == nullptr || ReviewAction == nullptr) {
			return;
		}
		const auto key    = QKeySequence{ Qt::CTRL | Qt::Key_Return }.toString(QKeySequence::NativeText);
		const auto single = QKeySequence{ Qt::CTRL | Qt::SHIFT | Qt::Key_Return }.toString(QKeySequence::NativeText);
		Publish->setText(QStringLiteral("Add single comment"));
		Publish->setAccessibleName(QStringLiteral("Add single comment"));
		switch (Review) {
		case draft_review_state::none:
			Publish->setToolTip(QStringLiteral("Post this one comment to the pull request now  %1").arg(single));
			ReviewAction->setText(QStringLiteral("Start a review"));
			ReviewAction->setToolTip(QStringLiteral("Keep this comment pending in a review you finish later  %1").arg(key));
			ReviewAction->setAccessibleDescription(QStringLiteral("Keeps this comment pending, unpublished, in a review you finish later from the review bar."));
			break;
		case draft_review_state::in_progress:
			Publish->setToolTip(QStringLiteral("Post this one comment to the pull request now, outside your review  %1").arg(single));
			ReviewAction->setText(QStringLiteral("Add review comment"));
			ReviewAction->setToolTip(QStringLiteral("Add this comment to your pending review  %1").arg(key));
			ReviewAction->setAccessibleDescription(QStringLiteral("Adds this comment to your review, pending until you finish the review. Nothing is published."));
			break;
		case draft_review_state::pending:
			Publish->setToolTip(QStringLiteral("Take this comment out of your review and post it now on its own  %1").arg(single));
			ReviewAction->setText(QStringLiteral("Update review comment"));
			ReviewAction->setToolTip(QStringLiteral("Keep this comment pending in your review  %1").arg(key));
			ReviewAction->setAccessibleDescription(QStringLiteral("Closes this comment; it stays pending in your review with what you wrote."));
			break;
		}
		Publish->setAccessibleDescription(Review == draft_review_state::pending
											  ? QStringLiteral("Takes this comment out of your review and posts it to the pull request now, on its own.")
											  : QStringLiteral("Posts this one comment to the pull request now, on its own. No review is submitted."));
		ReviewAction->setAccessibleName(ReviewAction->text());
		if (StateDraft != nullptr) {
			StateDraft->setAccessibleName(comment_state_words(false, true, Review == draft_review_state::pending));
		}
		Publish->updateGeometry();
		ReviewAction->updateGeometry();
	}

	void open_thread_card::fit_draft_actions()
	{
		if (DraftActions == nullptr || Publish == nullptr || ReviewAction == nullptr || SplitAction == nullptr || Foot == nullptr || !ConvertWords.isEmpty() || LocalChosen || Unplaced) {
			return;
		}
		// Room for the lock, Delete and both pills side by side, or the
		// main pill and its arrow; never a second row.
		const auto margins      = Foot->layout() != nullptr ? Foot->layout()->contentsMargins() : QMargins{ };
		const auto available    = Foot->width() - margins.left() - margins.right();
		const auto lock         = Privacy != nullptr ? Privacy->minimumSizeHint().width() : 0;
		auto*      trash        = Foot->findChild<QToolButton*>(QStringLiteral("threadDeleteDraft"));
		const auto discardWidth = trash != nullptr ? trash->sizeHint().width() : 0;
		const auto fixed        = lock + discardWidth + 3 * draft_action_spacing + 2;
		const auto needed       = fixed + Publish->sizeHint().width() + ReviewAction->sizeHint().width();
		const auto split        = available > 0 && needed > available;
		// Split, the row closes its two gaps (down to 2 px) before it would
		// squeeze the main pill below its words: with Linux's wider type a
		// 260 px drawer was two pixels short.
		const auto pair    = lock + discardWidth + ReviewAction->sizeHint().width() + SplitAction->sizeHint().width();
		const auto spacing = split && available > 0 ? std::clamp((available - pair) / 2, 2, draft_action_spacing) : draft_action_spacing;
		if (DraftActions->spacing() != spacing) {
			DraftActions->setSpacing(spacing);
		}
		if (split == !SplitAction->isHidden()) {
			return;
		}
		Publish->setVisible(!split);
		SplitAction->setVisible(split);
		ReviewAction->set_joined(split);
		if (HeightChanged) {
			HeightChanged();
		}
	}

	void open_thread_card::resizeEvent(QResizeEvent* const aEvent)
	{
		QWidget::resizeEvent(aEvent);
		fit_draft_actions();
	}

	auto open_thread_card::event(QEvent* const aEvent) -> bool
	{
		const auto handled = QWidget::event(aEvent);
		// Qt settles nested wrapped-label measurements after presentation. The
		// drawer places cards itself, so it must adopt that new preferred height.
		if (aEvent->type() == QEvent::LayoutRequest && HeightChanged) {
			HeightChanged();
		}
		return handled;
	}

	auto open_thread_card::change_view() const noexcept -> QWidget*
	{
		return Change;
	}

	auto open_thread_card::id() const noexcept -> const std::string&
	{
		return Id;
	}

	auto open_thread_card::hasHeightForWidth() const -> bool
	{
		return true;
	}

	auto open_thread_card::heightForWidth(const int aWidth) const -> int
	{
		if (layout() == nullptr) {
			return 0;
		}
		// [[BPR-1212]]. A draft's composer holds no post, and a layout with no
		// height-for-width child answers -1; its size hint is its height.
		return layout()->hasHeightForWidth() ? layout()->totalHeightForWidth(aWidth) : layout()->totalSizeHint().height();
	}

	void open_thread_card::set_replying(const bool aReplying)
	{
		if (Draft || ReplyField == nullptr || Replying == aReplying) {
			return;
		}
		Replying = aReplying;
		// [[BPR-2174]]. While it is written its words are the field's; the
		// post and the Reply field stand again when the field folds.
		show_draft_reply();
		Editor->setVisible(aReplying);
		refresh_reply_controls();
		if (HeightChanged) {
			HeightChanged();
		}
	}

	auto open_thread_card::replying() const noexcept -> bool
	{
		return Replying;
	}

	void open_thread_card::present_reply(const std::optional<thread_reply_presentation>& aReply)
	{
		if (Draft || ReplyBox == nullptr) {
			return;
		}
		const auto ours = aReply.has_value() && aReply->Thread == Id;
		Publishable     = ours && aReply->Publishable;
		ReplyBox->setReadOnly(ours && !aReply->Editable);
		if (Enhance != nullptr) {
			Enhance->refresh();
		}

		if (ours && ReplyBox->toPlainText() != aReply->Body) {
			// The draft editor's text arrives; a caret at the end keeps typing
			// where it was.
			Applying = true;
			ReplyBox->setPlainText(aReply->Body);
			auto cursor = ReplyBox->textCursor();
			cursor.movePosition(QTextCursor::End);
			ReplyBox->setTextCursor(cursor);
			static_cast<reply_text*>(ReplyBox)->show_line_starts();
			Applying = false;
		}
		if (ReplyStatus) {
			const auto notice  = ours ? aReply->Notice : QString{ };
			const auto changed = ReplyStatus->text() != notice || ReplyStatus->isHidden() == !notice.isEmpty();
			ReplyStatus->setText(notice);
			ReplyStatus->setAccessibleName(notice);
			ReplyStatus->setVisible(!notice.isEmpty());
			if (changed && HeightChanged) {
				HeightChanged();
			}
		}
		refresh_reply_controls();
	}

	void open_thread_card::refresh_reply_controls()
	{
		// [[RFC-BPR-0090]]. A change written in the code is content too.
		const auto written = ReplyBox != nullptr && (CodeChange || !ReplyBox->toPlainText().trimmed().isEmpty());
		if (Publish != nullptr && ReplyBox != nullptr) {
			Publish->setEnabled(Publishable && written);
		}
		if (SaveLocal != nullptr && ReplyBox != nullptr && ReviewAction == nullptr) {
			SaveLocal->setEnabled(written);
		}
		// [[BPR-1345]]. A review takes a comment with words; closing a
		// pending one is always possible.
		if (ReviewAction != nullptr && ReplyBox != nullptr) {
			ReviewAction->setEnabled(ConvertWords.isEmpty() && (Review == draft_review_state::pending || (!ReplyBox->isReadOnly() && written)));
		}
		if (Suggestion != nullptr && ReplyBox != nullptr) {
			Suggestion->present(core::decide_suggestion_applicability(ReplyBox->toPlainText().toStdString(), Placement));
		}
	}

	auto open_thread_card::reply_editor() const noexcept -> QPlainTextEdit*
	{
		return Replying || Writing ? ReplyBox : nullptr;
	}

	auto open_thread_card::label_controls() const noexcept -> feedback_label_controls*
	{
		return Labels;
	}

	auto open_thread_card::suggestion_mark_widget() const noexcept -> suggestion_mark*
	{
		return Suggestion;
	}

	auto open_thread_card::reply_field() const noexcept -> QAbstractButton*
	{
		return ReplyField;
	}

	void open_thread_card::present_comment_edit(const std::optional<comment_edit_presentation>& aEdit)
	{
		const auto viewOf = [this](const std::string& aPost) -> thread_post_view* {
			const auto found = std::ranges::find_if(Posts, [&aPost](const thread_post_view* aView) { return aView->post().Id == aPost; });
			return found == Posts.end() ? nullptr : *found;
		};
		auto* const target = aEdit.has_value() ? viewOf(aEdit->Post) : nullptr;
		if (EditPanel != nullptr && (target == nullptr || EditPost != aEdit->Post)) {
			if (auto* const previous = viewOf(EditPost); previous != nullptr) {
				previous->set_edit_panel(nullptr);
			}
			EditPanel->hide();
			EditPanel->deleteLater();
			EditPanel        = nullptr;
			EditEditor       = nullptr;
			EditStatus       = nullptr;
			EditSaveButton   = nullptr;
			EditCancelButton = nullptr;
			EditNewerButton  = nullptr;
			EditPost.clear();
		}
		if (target == nullptr) {
			return;
		}
		auto created = false;
		if (EditPanel == nullptr) {
			// [[BPR-1775]]. The reply's own frame and buttons, in the post's
			// body place; the Markdown prose editor keeps the body's untouched
			// bytes (CRLF included), so a save changes only what was typed.
			created   = true;
			EditPost  = aEdit->Post;
			EditPanel = new reply_frame{ Style.Colours.Signal, Style.Colours.CodeBackground.isValid() ? Style.Colours.CodeBackground : Style.Colours.Panel, target };
			EditPanel->setObjectName(QStringLiteral("threadCommentEditor"));
			EditPanel->setAccessibleName(QStringLiteral("Edit your comment"));
			auto* const column = new QVBoxLayout{ EditPanel };
			column->setContentsMargins(12, 11, 12, 11);
			column->setSpacing(7);
			EditPanel->setAccessibleName(aEdit->Local ? QStringLiteral("Edit your local comment") : QStringLiteral("Edit your comment"));
			auto* const hint = new QLabel{ aEdit->Local ? QStringLiteral("Only on this computer. Never sent.") : QStringLiteral("Markdown. Nothing is sent to GitHub until you save."), EditPanel };
			hint->setObjectName(QStringLiteral("threadCommentEditHint"));
			hint->setWordWrap(true);
			hint->setTextFormat(Qt::PlainText);
			hint->setFont(scaled(font(), 0.92));
			auto ink = hint->palette();
			ink.setColor(QPalette::WindowText, Style.Colours.Ink2);
			hint->setPalette(ink);
			column->addWidget(hint);
			EditEditor = new scoped_prose_editor{ EditPanel };
			EditEditor->setObjectName(QStringLiteral("threadCommentEditText"));
			EditEditor->setAccessibleName(QStringLiteral("Your comment's Markdown source"));
			EditEditor->setFrameShape(QFrame::NoFrame);
			EditEditor->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
			EditEditor->setTabChangesFocus(true);
			EditEditor->document()->setDocumentMargin(0.0);
			EditEditor->viewport()->setAutoFillBackground(false);
			EditEditor->setAutoFillBackground(false);
			const auto lines = EditEditor->fontMetrics().lineSpacing();
			EditEditor->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
			EditEditor->setFixedHeight(std::clamp(8 * lines + 2, reply_minimum, reply_maximum + 2 * lines));
			EditEditor->viewport()->installEventFilter(this);
			column->addWidget(EditEditor);
			auto* const controls = new QHBoxLayout{ };
			controls->setSpacing(6);
			controls->addStretch(1);
			auto* const newer = new quiet_tool_button{ EditPanel };
			newer->setObjectName(QStringLiteral("threadCommentEditNewer"));
			newer->setAutoRaise(true);
			newer->setText(QStringLiteral("Edit GitHub's newer text"));
			newer->setToolTip(QStringLiteral("Replace your text with the comment GitHub has now, so you can edit from it."));
			newer->setFocusPolicy(Qt::StrongFocus);
			newer->hide();
			EditNewerButton = newer;
			controls->addWidget(newer);
			auto* const cancel = new quiet_tool_button{ EditPanel };
			cancel->setObjectName(QStringLiteral("threadCommentEditCancel"));
			cancel->setAutoRaise(true);
			cancel->setText(QStringLiteral("Cancel"));
			cancel->setToolTip(QStringLiteral("Stop editing. Nothing is sent.  Esc"));
			cancel->setFocusPolicy(Qt::StrongFocus);
			EditCancelButton = cancel;
			controls->addWidget(cancel);
			auto* const save = new note_button{ note_button::kind::primary, QStringLiteral("Save"), EditPanel };
			save->setObjectName(QStringLiteral("threadCommentEditSave"));
			save->setToolTip((aEdit->Local ? QStringLiteral("Save it only on this computer  %1") : QStringLiteral("Save your comment to GitHub  %1")).arg(QKeySequence{ Qt::CTRL | Qt::Key_Return }.toString(QKeySequence::NativeText)));
			save->set_style(Style);
			EditSaveButton = save;
			controls->addWidget(save);
			column->addLayout(controls);
			EditStatus = new QLabel{ EditPanel };
			EditStatus->setObjectName(QStringLiteral("threadCommentEditStatus"));
			EditStatus->setWordWrap(true);
			EditStatus->setTextFormat(Qt::PlainText);
			EditStatus->setFont(scaled(font(), 0.92));
			EditStatus->hide();
			column->addWidget(EditStatus);
			const auto saveNow = [this] {
				const auto requested = EditSave;
				if (requested) {
					requested();
				}
			};
			const auto cancelNow = [this] {
				const auto requested = EditCancel;
				if (requested) {
					requested();
				}
			};
			connect(save, &QAbstractButton::clicked, this, saveNow);
			connect(cancel, &QAbstractButton::clicked, this, cancelNow);
			connect(newer, &QAbstractButton::clicked, this, [this] {
				const auto requested = EditNewer;
				if (requested) {
					requested();
				}
			});
			EditEditor->installEventFilter(new comment_edit_keys{ saveNow, cancelNow, EditEditor });
			connect(EditEditor, &QPlainTextEdit::textChanged, this, [this] {
				fit_comment_editor();
				if (!EditApplying && EditEditor != nullptr && EditText) {
					EditText(EditEditor->raw());
				}
			});
			target->set_edit_panel(EditPanel);
		}
		if (EditEditor->raw() != aEdit->Text) {
			EditApplying = true;
			EditEditor->present(aEdit->Text, created);
			EditApplying = false;
		}
		fit_comment_editor();
		EditEditor->setReadOnly(aEdit->Saving);
		EditSaveButton->setEnabled(!aEdit->Saving);
		EditCancelButton->setEnabled(!aEdit->Saving);
		EditNewerButton->setVisible(aEdit->Newer && !aEdit->Saving);
		EditStatus->setText(aEdit->Status);
		EditStatus->setAccessibleName(aEdit->Status);
		EditStatus->setVisible(!aEdit->Status.isEmpty());
		target->refresh_edit_geometry();
		if (created) {
			EditEditor->setFocus(Qt::OtherFocusReason);
		}
	}

	auto open_thread_card::comment_editor() const noexcept -> scoped_prose_editor*
	{
		return EditEditor;
	}

	void open_thread_card::set_field_maximum(const int aMaximum)
	{
		const auto maximum = std::max(2 * reply_minimum, aMaximum);
		if (FieldMaximum == maximum) {
			return;
		}
		FieldMaximum = maximum;
		if (ReplyBox != nullptr) {
			static_cast<reply_text*>(ReplyBox)->set_maximum(maximum);
		}
		// A suggestion under the field takes half the field's share and
		// scrolls past it, so its Use and Discard stay in reach of a small
		// drawer.
		if (EnhancePanel != nullptr) {
			EnhancePanel->set_text_maximum(maximum / 2);
		}
		fit_comment_editor();
	}

	void open_thread_card::fit_comment_editor()
	{
		// [[BPR-2273]]. As the composer's field: it grows with the comment
		// from its eight lines to the drawer's share, then scrolls. The
		// scroll bar shows only past that share, so showing it cannot rewrap
		// the text into a different height.
		if (EditEditor == nullptr || FittingEdit) {
			return;
		}
		FittingEdit         = true;
		const auto line     = EditEditor->fontMetrics().lineSpacing();
		const auto minimum  = std::clamp(8 * line + 2, reply_minimum, reply_maximum + 2 * line);
		const auto maximum  = std::max(minimum, FieldMaximum);
		const auto measure  = [this, line] { return static_cast<int>(std::ceil(std::max<qreal>(1.0, EditEditor->document()->size().height()) * line)) + 2; };
		auto       pixels   = measure();
		const auto overflow = pixels > maximum;
		if (overflow && EditEditor->verticalScrollBarPolicy() != Qt::ScrollBarAsNeeded) {
			EditEditor->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
		} else if (!overflow && EditEditor->verticalScrollBarPolicy() != Qt::ScrollBarAlwaysOff) {
			EditEditor->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
			pixels = measure();
		}
		const auto height = std::clamp(pixels, minimum, maximum);
		if (EditEditor->height() != height || EditEditor->minimumHeight() != height || EditEditor->maximumHeight() != height) {
			EditEditor->setFixedHeight(height);
			const auto post = std::ranges::find_if(Posts, [this](const thread_post_view* aView) { return aView->post().Id == EditPost; });
			if (post != Posts.end()) {
				(*post)->refresh_edit_geometry();
			}
		}
		FittingEdit = false;
	}

	auto open_thread_card::scroll_field(const QObject* const aWatched, QWheelEvent& aEvent) -> bool
	{
		// [[BPR-2273]]. The owner: "A long draft comment neither scrolls
		// with 2 finger MacBook gestures (scroll wheel) nor expands to fit
		// the contents". A field taller than its share moves by the wheel
		// and the trackpad first; at its end the drawer takes the rest.
		QPlainTextEdit* field = nullptr;
		for (auto* const candidate : { ReplyBox, static_cast<QPlainTextEdit*>(EditEditor) }) {
			if (candidate != nullptr && (aWatched == candidate || aWatched == candidate->viewport())) {
				field = candidate;
				break;
			}
		}
		if (field == nullptr) {
			// A long Enhance suggestion scrolls the same way.
			return EnhancePanel != nullptr && EnhancePanel->scroll_text(aWatched, aEvent);
		}
		const auto pixels = aEvent.pixelDelta();
		const auto delta  = pixels.isNull() ? aEvent.angleDelta() : pixels;
		if (delta.y() == 0 || std::abs(delta.x()) > std::abs(delta.y())) {
			return false;
		}
		auto* const bar  = field->verticalScrollBar();
		const auto  down = delta.y() < 0;
		if (bar->maximum() <= bar->minimum() || (down ? bar->value() >= bar->maximum() : bar->value() <= bar->minimum())) {
			WheelLines = 0.0;
			return false;
		}
		// The field's bar counts lines: a trackpad's pixels add up to
		// them, and a wheel's notches step the platform's lines each.
		const auto lines = pixels.isNull() ? -static_cast<double>(delta.y()) / 120.0 * QApplication::wheelScrollLines()
										   : -static_cast<double>(delta.y()) / std::max(1, field->fontMetrics().lineSpacing());
		WheelLines += lines;
		const auto steps = static_cast<int>(WheelLines);
		WheelLines -= steps;
		if (steps != 0) {
			bar->setValue(bar->value() + steps);
		}
		aEvent.accept();
		return true;
	}

	auto open_thread_card::eventFilter(QObject* const aWatched, QEvent* const aEvent) -> bool
	{
		if (aEvent->type() == QEvent::Wheel && scroll_field(aWatched, *static_cast<QWheelEvent*>(aEvent))) {
			return true;
		}
		if (aEvent->type() == QEvent::Resize && EditEditor != nullptr && aWatched == EditEditor->viewport()) {
			fit_comment_editor();
		}
		return QWidget::eventFilter(aWatched, aEvent);
	}

	auto open_thread_card::comment_edit_save_button() const noexcept -> QAbstractButton*
	{
		return EditSaveButton;
	}

	auto open_thread_card::comment_edit_cancel_button() const noexcept -> QAbstractButton*
	{
		return EditCancelButton;
	}

	auto open_thread_card::comment_edit_newer_button() const noexcept -> QAbstractButton*
	{
		return EditNewerButton;
	}

	auto open_thread_card::comment_edit_status() const noexcept -> QLabel*
	{
		return EditStatus;
	}

	auto open_thread_card::posts() const -> std::vector<thread_post_view*>
	{
		return Posts;
	}

	void open_thread_card::present_reactions(const std::function<std::optional<core::reaction_summary>(const std::string&)>& aLookup)
	{
		if (Draft) {
			return;
		}
		for (auto* const post : Posts) {
			post->set_reactions(aLookup ? aLookup(post->post().Id) : std::nullopt);
		}
	}

	auto open_thread_card::resolve_conversation() const noexcept -> QAbstractButton*
	{
		return ResolveConversation;
	}

	void open_thread_card::present_unsent_reply(const thread_card& aCard)
	{
		if (ReplyField == nullptr || DraftReplyBlock == nullptr) {
			return;
		}
		const auto body = aCard.UnsentReplyDraft.has_value() && !aCard.UnsentReplyBody.simplified().isEmpty() ? aCard.UnsentReplyBody : QString{ };
		DraftReplyId    = body.isEmpty() ? std::nullopt : aCard.UnsentReplyDraft;
		ReplyField->setText(aCard.UnsentReply.has_value() ? QStringLiteral("Continue your reply") : QStringLiteral("Reply"));
		ReplyField->setToolTip(QStringLiteral("Reply  R"));
		ReplyField->setAccessibleName(QStringLiteral("Reply"));
		if (body != DraftReplyBody || (DraftReplyPost == nullptr) != body.isEmpty()) {
			DraftReplyBody = body;
			if (DraftReplyPost != nullptr) {
				// Out of the card at once; deleted once its own events are done.
				DraftReplyPost->hide();
				DraftReplyPost->setParent(nullptr);
				DraftReplyPost->deleteLater();
				DraftReplyPost = nullptr;
			}
			if (!body.isEmpty()) {
				// As a post of mine shows: my name, its label's mark, its
				// words through the reader, and Edit, which opens it in the
				// Reply field. A draft's images and code stay text.
				const auto mark = feedback_body_mark_of(body.toStdString());
				DraftReplyPost  = new thread_post_view{ card_post{
															.Id           = "draft:unpublished:" + std::to_string(DraftReplyId->value()),
															.Author       = Style.Viewer,
															.Body         = body,
															.Mine         = true,
															.DraftReply   = true,
															.Label        = mark.Label,
															.Emphasis     = mark.Emphasis,
															.Name         = feedback_post_name(Style.Viewer, mark),
															.HeaderLength = aCard.UnsentReplyHeaderLength,
														},
														Style, !Posts.empty(), DraftReplyBlock };
				DraftReplyPost->setObjectName(QStringLiteral("threadDraftReplyPost"));
				DraftReplyPost->HeightChanged = [this] {
					if (HeightChanged) {
						HeightChanged();
					}
				};
				static_cast<QVBoxLayout*>(DraftReplyBlock->layout())->insertWidget(0, DraftReplyPost);
			}
		}
		show_draft_reply();
	}

	void open_thread_card::show_draft_reply()
	{
		if (ReplyField == nullptr || DraftReplyBlock == nullptr) {
			return;
		}
		// Its Edit continues it, so the Reply field steps aside meanwhile.
		const auto shown   = !Replying && DraftReplyPost != nullptr;
		const auto field   = !Replying && !shown;
		const auto changed = DraftReplyBlock->isVisibleTo(this) != shown || ReplyField->isVisibleTo(this) != field;
		DraftReplyBlock->setVisible(shown);
		ReplyField->setVisible(field);
		if (changed && HeightChanged) {
			HeightChanged();
		}
	}

	void open_thread_card::present_read_state(const thread_card& aCard)
	{
		if (Draft || (UnreadCount == aCard.UnreadCount && std::ranges::equal(Posts, aCard.Posts, [](const thread_post_view* aView, const card_post& aPost) { return aView->post().Unread == aPost.Unread; }))) {
			return;
		}
		// [[BPR-1668]]. A durable read result changes marks, not the reader
		// holding the current selection, context menu or unsent reply.
		UnreadCount = aCard.UnreadCount;
		if (NewPill != nullptr) {
			HeaderRow->removeWidget(NewPill);
			delete NewPill;
			NewPill = nullptr;
			delete HeaderRow->takeAt(NewPillPosition);
			delete HeaderRow->takeAt(NewPillPosition);
		}
		if (UnreadCount > 0U) {
			NewPill = new new_pill{ UnreadCount, Style.Colours.New, Style.Colours.OnNew, Header };
			HeaderRow->insertSpacing(NewPillPosition, 4);
			HeaderRow->insertWidget(NewPillPosition + 1, NewPill, 0, Qt::AlignVCenter);
			HeaderRow->insertSpacing(NewPillPosition + 2, 4);
			NewPill->show();
		}
		if (MarkRead != nullptr) {
			const auto tip = UnreadCount == 0U ? QStringLiteral("Nothing new") : UnreadCount == 1U ? QStringLiteral("Mark 1 new as read")
																								   : QStringLiteral("Mark %1 new as read").arg(UnreadCount);
			MarkRead->setToolTip(tip);
			MarkRead->setAccessibleName(tip);
			MarkRead->setEnabled(UnreadCount > 0U);
		}
		delete NewRule;
		NewRule              = nullptr;
		auto* const column   = static_cast<QVBoxLayout*>(layout());
		const auto  firstNew = std::ranges::find_if(aCard.Posts, &card_post::Unread);
		const auto  boundary = firstNew == aCard.Posts.end() ? aCard.Posts.size() : static_cast<std::size_t>(firstNew - aCard.Posts.begin());
		for (std::size_t index = 0U; index < Posts.size(); ++index) {
			// RFC-BPR-0146. The tree marks new posts by their dots alone.
			const auto rule = TreePosts.empty() && index > 0U && index == boundary;
			if (rule) {
				NewRule = new new_rule{ Style.Colours.New, this };
				column->insertWidget(column->indexOf(Posts[index]), NewRule);
				NewRule->show();
			}
			Posts[index]->present_read_state(aCard.Posts[index].Unread, TreePosts.empty() && index > 0U && !rule);
			if (index < TreePosts.size()) {
				TreePosts[index].Unread = aCard.Posts[index].Unread;
			}
		}
		refresh_tree(false);
		column->invalidate();
		column->activate();
		updateGeometry();
	}

	void open_thread_card::present_support_note(const thread_card& aCard)
	{
		const auto words = aCard.FileLevel ? QStringLiteral("GitHub stores this as a file review comment. The code link in its first post places the thread at this line.")
			: aCard.AcceptedOutsideDiff    ? QStringLiteral("GitHub accepted a comment outside the diff on this server.")
										   : QString{ };
		if (SupportNote->text() == words) {
			return;
		}
		SupportNote->setText(words);
		SupportNote->setVisible(!words.isEmpty());
	}

	auto open_thread_card::is_reading(const QObject* const aWatched) const -> bool
	{
		if (aWatched != nullptr && EnhancePanel != nullptr && EnhancePanel->holds_text(aWatched)) {
			return true;
		}
		return aWatched != nullptr && std::ranges::any_of(Posts, [aWatched](const thread_post_view* aPost) {
				   return aWatched == aPost->reader()->rendered_view() || aWatched == aPost->reader()->source_view();
			   });
	}

	auto open_thread_card::reading_entry() const -> QWidget*
	{
		return Posts.empty() ? nullptr : Posts.front()->reader();
	}

	void open_thread_card::set_notch(const int aY)
	{
		Notch = aY;
	}

	auto open_thread_card::notch() const noexcept -> int
	{
		return Notch;
	}

	void open_thread_card::paintEvent(QPaintEvent* /*aEvent*/)
	{
		auto        painter = QPainter{ this };
		const auto& colours = Style.Colours;
		painter.setRenderHint(QPainter::Antialiasing, true);
		const auto box = QRectF{ rect() }.adjusted(0.5, 0.5, -0.5, -0.5);
		painter.setBrush(colours.Panel);
		// [[BPR-1212]]. A draft being written is ringed and edged in the
		// writing blue: amber is where you read, blue is where you write.
		auto ring = colours.Signal;
		ring.setAlphaF(0.55F);
		painter.setPen(Writing ? QPen{ ring, 1.5 } : Draft ? QPen{ colours.Rule2, 1.5 }
														   : QPen{ colours.RouteLine, 1.0 });
		painter.drawRoundedRect(box, 8.0, 8.0);
		// The amber edge down the left: the thread being read.
		auto edge = QPainterPath{ };
		edge.addRoundedRect(QRectF{ -1.0, 6.0, 4.0, static_cast<qreal>(std::max(0, height() - 12)) }, 1.5, 1.5);
		painter.setPen(Qt::NoPen);
		painter.setBrush(Writing ? colours.Signal : colours.Route);
		painter.drawPath(edge);
	}

	void open_thread_card::mousePressEvent(QMouseEvent* const aEvent)
	{
		aEvent->accept();
	}

	void open_thread_card::changeEvent(QEvent* const aEvent)
	{
		QWidget::changeEvent(aEvent);
		// The icons are drawn in the palette's ink, so a theme change redraws them.
		if (aEvent->type() == QEvent::PaletteChange) {
			for (auto* const button : findChildren<QToolButton*>()) {
				if (const auto glyph = button->property("conversationGlyph"); glyph.isValid()) {
					button->setIcon(conversation_icon(static_cast<conversation_glyph>(glyph.toInt()), palette()));
				}
			}
		}
	}
	void open_thread_card::apply_code_syntax(const application::markdown_code_syntax_publication& aSpans)
	{
		for (auto* const view : posts()) {
			view->reader()->apply_code_syntax(aSpans);
		}
		if (auto* const field = dynamic_cast<reply_text*>(ReplyBox); field != nullptr) {
			field->apply_code_syntax(aSpans);
		}
	}

	void open_thread_card::bind_code_syntax(const thread_card& aCard)
	{
		// [[BPR-2355]]. The field's code blocks are classified through the
		// card's own request, as its posts' are; a suggestion by the
		// commented file, and its code borrowing that file's names
		// ([[BPR-2351]]).
		auto* const field = dynamic_cast<reply_text*>(ReplyBox);
		if (field == nullptr) {
			return;
		}
		field->set_syntax(
			[this](std::vector<application::markdown_code_syntax_request> aRequests) {
				if (CodeRequest) {
					CodeRequest(std::move(aRequests));
				}
			},
			Style.CodeTheme, Style.Suggestions ? Style.Suggestions->Path : aCard.Path.toStdString(), Style.CodeContext);
	}

	void open_thread_card::request_code_syntax()
	{
		for (auto* const view : posts()) {
			view->reader()->request_code_syntax();
		}
	}

	void open_thread_card::set_code_theme(const markdown_code_theme& aTheme)
	{
		Style.CodeTheme = aTheme;
		for (auto* const view : posts()) {
			view->reader()->set_code_theme(aTheme);
		}
	}

	void open_thread_card::apply_permalink_snippet(const application::markdown_blob_snippet_publication& aSnippet)
	{
		for (auto* const view : posts()) {
			view->reader()->apply_permalink_snippet(aSnippet);
		}
	}

	void open_thread_card::request_permalink_snippets()
	{
		for (auto* const view : posts()) {
			view->reader()->request_permalink_snippets();
		}
	}

	void open_thread_card::set_permalink_repository(const std::optional<core::markdown_repository>& aRepository)
	{
		Style.PermalinkRepository = aRepository;
		for (auto* const view : posts()) {
			view->reader()->set_permalink_repository(aRepository);
		}
	}

	void open_thread_card::apply_image(const application::markdown_image_projection& aImage)
	{
		for (auto* const view : Posts) {
			if (view->post().Id == aImage.Body) {
				view->reader()->apply_image(aImage);
			}
		}
	}

	void open_thread_card::request_images()
	{
		for (auto* const view : Posts) {
			view->reader()->request_images();
		}
	}

	void open_thread_card::set_images_shown(const bool aShown)
	{
		ImagesShown = aShown;
		for (auto* const view : Posts) {
			view->reader()->set_images_shown(aShown);
		}
	}
} // namespace bpr::qt
