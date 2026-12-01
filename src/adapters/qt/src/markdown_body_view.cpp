#include "bpr/qt/markdown_body_view.hpp"

#include "bpr/qt/quiet_push_button.hpp"

#include "markdown_code.hpp"
#include "markdown_code_block.hpp"
#include "markdown_document.hpp"
#include "markdown_github.hpp"
#include "markdown_images.hpp"

#include "bpr/application/github_projection.hpp"
#include "bpr/core/feedback_convention.hpp"
#include "bpr/core/feedback_conversation.hpp"
#include "bpr/qt/anchored_tooltip.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/keyboard_focus_ring.hpp"
#include "bpr/qt/text_zoom.hpp"

#include <QAbstractTextDocumentLayout>
#include <QAccessible>
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QElapsedTimer>
#include <QFocusEvent>
#include <QFontDatabase>
#include <QFontMetricsF>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QStyle>
#include <QTextBlock>
#include <QTextDocumentFragment>
#include <QTextEdit>
#include <QTextFragment>
#include <QTextTable>
#include <QTimer>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace bpr::qt {
	namespace {
		// Conservative source budgets bound parser and document work before Qt
		// allocates a table or recursively interprets nested markup. They count
		// literal syntax too; exceeding a budget always retains the source.
		auto rendering_limit(const std::string_view aBody) -> QString
		{
			if (aBody.size() > 65'536U) {
				return QStringLiteral("Rendered preview is limited to 65,536 UTF-8 bytes. The complete source is available.");
			}
			std::size_t lines = 0, markers = 0, pipeLines = 0, maxPipes = 0;
			std::size_t offset = 0, brackets = 0;
			while (offset < aBody.size()) {
				const auto end  = aBody.find('\n', offset);
				const auto line = aBody.substr(offset, end == std::string_view::npos ? aBody.size() - offset : end - offset);
				offset += line.size() + 1U;
				if (++lines > 2'048U || line.size() > 4'096U) {
					return QStringLiteral("Rendered preview exceeds the 2,048-line or 4,096-byte line limit. The complete source is available.");
				}
				std::size_t pipes = 0, prefix = 0, quotes = 0;
				bool        leading = true;
				for (const auto ch : line) {
					if (leading && (ch == ' ' || ch == '\t' || ch == '>')) {
						prefix += ch == '\t' ? 4U : 1U;
						quotes += ch == '>' ? 1U : 0U;
					} else {
						leading = false;
					}
					brackets += ch == '[' ? 1U : 0U;
					if (ch == ']' && brackets != 0U) {
						--brackets;
					}
					pipes += ch == '|' ? 1U : 0U;
					markers += std::string_view{ "*_~`[]<>|" }.find(ch) != std::string_view::npos ? 1U : 0U;
					if (prefix > 64U || quotes > 8U || brackets > 16U || markers > 8'192U) {
						return QStringLiteral("Rendered preview exceeds the nesting or formatting-work limit. The complete source is available.");
					}
				}
				pipeLines += pipes != 0U ? 1U : 0U;
				maxPipes = std::max(maxPipes, pipes);
				if (maxPipes > 32U || pipeLines * (maxPipes + 1U) > 1'024U) {
					return QStringLiteral("Rendered preview exceeds the table-work limit. The complete source is available.");
				}
			}
			return { };
		}

		struct image_placeholder
		{
			int     Position;
			int     Length;
			QString Alt;
			QString Target;
		};

		struct code_fence
		{
			QChar     Character;
			qsizetype Count  = 0;
			qsizetype Indent = 0;
			QString   Info;
		};

		auto fence_at(const QString& aLine) -> code_fence
		{
			code_fence fence;
			while (fence.Indent < aLine.size() && aLine[fence.Indent] == QLatin1Char{ ' ' }) {
				++fence.Indent;
			}
			if (fence.Indent > 3 || fence.Indent == aLine.size()) {
				return { };
			}
			fence.Character = aLine[fence.Indent];
			if (fence.Character != QLatin1Char{ '`' } && fence.Character != QLatin1Char{ '~' }) {
				return { };
			}
			while (fence.Indent + fence.Count < aLine.size() && aLine[fence.Indent + fence.Count] == fence.Character) {
				++fence.Count;
			}
			fence.Info = aLine.mid(fence.Indent + fence.Count).trimmed();
			return fence.Count >= 3 ? fence : code_fence{ };
		}

		/// \brief A code line as Qt's import leaves it: tabs in its leading
		/// white space expanded to four-column stops, every later tab kept
		/// ([[BPR-1563]]: a diff line's `-\t` kept its tab, so the whole body
		/// fell back to source).
		auto expanded_tabs(const QString& aText) -> QString
		{
			QString result;
			auto    leading = true;
			for (const auto ch : aText) {
				leading = leading && (ch == QLatin1Char{ ' ' } || ch == QLatin1Char{ '\t' });
				if (leading && ch == QLatin1Char{ '\t' }) {
					result += QString(4 - result.size() % 4, QLatin1Char{ ' ' });
				} else {
					result += ch;
				}
			}
			return result;
		}

		// Qt expands a code line's leading tabs during import. Restore them only
		// when a complete top-level fenced-code sequence exactly matches the
		// imported blocks. This is a checked repair, not a second Markdown
		// parser: any ambiguity retains the complete source. [[BPR-1795]]: a
		// tab outside those fences is read as CommonMark reads it (prose, list
		// indentation, a blank line); only an indented code block that starts
		// with whitespace, which an expanded tab could have made, still
		// retains the source.
		bool restore_code_tabs(QTextDocument& aDocument, const QString& aSource)
		{
			if (!aSource.contains(QLatin1Char{ '\t' })) {
				return true;
			}
			QStringList sourceLines;
			code_fence  active;
			auto        outsideTab = false;
			const auto  lines      = aSource.split(QLatin1Char{ '\n' });
			for (qsizetype index = 0; index < lines.size(); ++index) {
				auto line = lines[index];
				if (line.endsWith(QLatin1Char{ '\r' })) {
					line.chop(1);
				}
				const auto fence = fence_at(line);
				if (active.Count == 0) {
					outsideTab = outsideTab || line.contains(QLatin1Char{ '\t' });
					active     = fence;
				} else if (fence.Character == active.Character && fence.Count >= active.Count && fence.Info.isEmpty()) {
					active = { };
				} else if (index + 1 < lines.size() || !line.isEmpty()) {
					qsizetype removed = 0;
					while (removed < active.Indent && removed < line.size() && line[removed] == QLatin1Char{ ' ' }) {
						++removed;
					}
					sourceLines.push_back(line.mid(removed));
				}
			}
			std::vector<QTextBlock> blocks;
			for (auto block = aDocument.begin(); block.isValid(); block = block.next()) {
				const auto format = block.blockFormat();
				if (format.hasProperty(QTextFormat::BlockCodeFence)) {
					blocks.push_back(block);
				} else if (outsideTab && format.hasProperty(QTextFormat::BlockCodeLanguage) && !block.text().isEmpty() && block.text().front().isSpace()) {
					// An indented code line that begins with whitespace: an
					// expanded tab cannot be told from authored spaces.
					return false;
				}
			}
			if (blocks.size() != static_cast<std::size_t>(sourceLines.size())) {
				return false;
			}
			for (std::size_t index = 0; index < blocks.size(); ++index) {
				if (blocks[index].text() != expanded_tabs(sourceLines[static_cast<qsizetype>(index)])) {
					return false;
				}
			}
			for (std::size_t index = 0; index < blocks.size(); ++index) {
				auto cursor = QTextCursor{ blocks[index] };
				cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
				cursor.insertText(sourceLines[static_cast<qsizetype>(index)]);
			}
			return true;
		}

		void replace_images(QTextDocument& aDocument)
		{
			std::vector<image_placeholder> images;
			for (auto block = aDocument.begin(); block.isValid(); block = block.next()) {
				for (auto it = block.begin(); !it.atEnd(); ++it) {
					const auto fragment = it.fragment();
					if (fragment.charFormat().isImageFormat()) {
						const auto format = fragment.charFormat().toImageFormat();
						images.push_back({ fragment.position(), fragment.length(), format.stringProperty(QTextFormat::ImageAltText), format.name() });
					}
				}
			}
			for (auto it = images.rbegin(); it != images.rend(); ++it) {
				auto cursor = QTextCursor{ &aDocument };
				cursor.setPosition(it->Position);
				cursor.setPosition(it->Position + it->Length, QTextCursor::KeepAnchor);
				auto format = QTextCharFormat{ };
				format.setAnchor(true);
				format.setAnchorHref(it->Target);
				cursor.insertText(QStringLiteral("[Image: %1 — open image link]").arg(it->Alt.isEmpty() ? QStringLiteral("no alternative text") : it->Alt), format);
			}
		}

		void style_table_header(QTextTable& aTable)
		{
			for (int column = 0; column < aTable.columns(); ++column) {
				const auto cell   = aTable.cellAt(0, column);
				auto       cursor = cell.firstCursorPosition();
				// Qt can prepend an empty paragraph to the first header cell.
				// Only remove it when another paragraph belongs to this same cell.
				if (cursor.block().text().isEmpty() && cursor.block() != cell.lastCursorPosition().block()) {
					cursor.deleteChar();
				}
				cursor = cell.firstCursorPosition();
				cursor.setPosition(cell.lastCursorPosition().position(), QTextCursor::KeepAnchor);
				auto format = QTextCharFormat{ };
				format.setFontWeight(QFont::Bold);
				cursor.mergeCharFormat(format);
			}
		}

		void style_tables(QTextFrame& aFrame, const QBrush& aBorder)
		{
			for (auto* frame : aFrame.childFrames()) {
				if (auto* table = qobject_cast<QTextTable*>(frame)) {
					auto format = table->format();
					format.setBorder(1);
					format.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
					format.setBorderBrush(aBorder);
					format.setCellPadding(4);
					// [[BPR-1544]]. An HTML table's default spacing drew every
					// border twice; a Markdown table has none.
					format.setCellSpacing(0);
					table->setFormat(format);
					style_table_header(*table);
					// Keep each cell's text readable. Qt otherwise squeezes wide
					// tables into columns only one character across; the reader
					// already owns horizontal overflow for this bounded content.
					for (int row = 0; row < table->rows(); ++row) {
						for (int column = 0; column < table->columns(); ++column) {
							auto cursor = table->cellAt(row, column).firstCursorPosition();
							auto cell   = cursor.blockFormat();
							cell.setNonBreakableLines(true);
							cursor.setBlockFormat(cell);
						}
					}
				}
				style_tables(*frame, aBorder);
			}
		}

		[[nodiscard]] auto mixed(const QColor& aFrom, const QColor& aTo, const qreal aAmount) -> QColor
		{
			const auto blend = [aAmount](const int aA, const int aB) {
				return static_cast<int>(std::lround(aA + (aB - aA) * aAmount));
			};
			return QColor{ blend(aFrom.red(), aTo.red()), blend(aFrom.green(), aTo.green()), blend(aFrom.blue(), aTo.blue()) };
		}

		/// md4c's underline extension (`MD_FLAG_UNDERLINE`) and Qt's YAML front
		/// matter, both in Qt's GitHub dialect.
		constexpr auto md4c_underline  = 0x4000U;
		constexpr auto qt_front_matter = 0x100000U;
		/// md4c's permissive web, email and `www.` autolinks.
		constexpr auto md4c_autolinks = 0x0004U | 0x0008U | 0x0400U;
		// [[BPR-1794]]. Without the underline extension md4c reads `_text_` as
		// emphasis and `__text__` as strong emphasis, as CommonMark and GitHub
		// do; with it both were underline, and the strong form was lost.
		// [[BPR-1795]]. A comment or description has no front matter on
		// GitHub: a body that opens with `---` lines shows them as a rule and
		// a heading, where Qt hid them.
		// [[BPR-1796]]. Preparation makes GFM's autolinks itself.
		const auto markdown_features = QTextDocument::MarkdownFeatures::fromInt((QTextDocument::MarkdownFeatures{ QTextDocument::MarkdownDialectGitHub } | QTextDocument::MarkdownNoHTML).toInt() & ~(md4c_underline | qt_front_matter | md4c_autolinks));
	} // namespace

	void detail::import_github_markdown(QTextDocument& aDocument, const QString& aSource)
	{
		const auto prepared = detail::prepare_github_markdown(aSource);
		aDocument.setMarkdown(prepared.Text, markdown_features);
		if (!restore_code_tabs(aDocument, prepared.Text)) {
			aDocument.setPlainText(aSource);
			return;
		}
		detail::present_github_markdown(aDocument, prepared);
	}

	class markdown_text_view final : public QTextEdit
	{
	public:
		explicit markdown_text_view(QWidget* aParent)
			: QTextEdit{ aParent }
		{
			setReadOnly(true);
			setAcceptRichText(false);
			setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
			setTabChangesFocus(true);
			setMouseTracking(true);
			setDocument(new detail::markdown_document{ this });
			// The caret moved off the keyboard's link (an arrow key, Select
			// All): the keyboard is where the caret is again.
			const auto moved = [this] {
				if (!OnLink) {
					return;
				}
				if (const auto caret = textCursor(); caret.hasSelection() || caret.position() != Links[static_cast<std::size_t>(FocusedLink)].Start) {
					leave_link();
				}
			};
			connect(this, &QTextEdit::cursorPositionChanged, this, moved);
			connect(this, &QTextEdit::selectionChanged, this, moved);
		}

		std::function<void(const QString&)> Activate;
		std::function<void(const QString&)> Describe;
		std::function<void(bool)>           LeaveLinks;
		/// A link reached by Tab, so its destination can be said where it is.
		std::function<void(const QString&)> LinkFocused;
		/// RFC-BPR-0084. The accessible text of an image object at a position.
		std::function<QString(int)> ImageLabel;
		/// In place a vertical wheel belongs to what holds the post.
		bool                        InPlace = false;
		std::function<QMimeData*()> CopySelection;

		/// Reads the document's links again. `aSameBody` says the text is the
		/// body it was, drawn again (an image arrived): the keyboard stays on
		/// its link where the reader still has it.
		void reset_links(const bool aSameBody = false)
		{
			KeySpans        = detail::markdown_keyboard_spans(*document());
			const auto held = aSameBody && OnLink ? std::optional{ std::pair{ FocusedLink, Links[static_cast<std::size_t>(FocusedLink)].Target } } : std::nullopt;
			leave_link();
			FocusedLink = -1;
			LinkPress   = false;
			Pressed.clear();
			Links.clear();
			for (auto block = document()->begin(); block.isValid(); block = block.next()) {
				for (auto it = block.begin(); !it.atEnd(); ++it) {
					const auto fragment = it.fragment();
					const auto format   = fragment.charFormat();
					const auto target   = format.anchorHref();
					const auto internal = format.stringProperty(detail::markdown_internal_target_property);
					if (!target.isEmpty()) {
						if (!Links.empty() && Links.back().End == fragment.position() && Links.back().Target == target && Links.back().Internal == internal) {
							Links.back().End += fragment.length();
						} else {
							Links.push_back({ fragment.position(), fragment.position() + fragment.length(), target, internal, format.anchorNames() });
						}
					}
				}
			}
			if (held && held->first < static_cast<int>(Links.size()) && Links[static_cast<std::size_t>(held->first)].Target == held->second) {
				mark_link(held->first);
			}
		}

		/// The words of the link the keyboard is on (an image's alternative
		/// text); empty when it is on none.
		[[nodiscard]] auto keyboard_link() const -> QString { return OnLink ? words_of(Links[static_cast<std::size_t>(FocusedLink)]) : QString{ }; }

	protected:
		QMimeData* createMimeDataFromSelection() const override
		{
			return CopySelection ? CopySelection() : QTextEdit::createMimeDataFromSelection();
		}
		void wheelEvent(QWheelEvent* aEvent) override
		{
			if (InPlace) {
				const auto delta = aEvent->pixelDelta().isNull() ? aEvent->angleDelta() : aEvent->pixelDelta();
				if (std::abs(delta.y()) >= std::abs(delta.x())) {
					aEvent->ignore();
					return;
				}
				QTextEdit::wheelEvent(aEvent);
				return;
			}
			auto* const vertical   = verticalScrollBar();
			auto* const horizontal = horizontalScrollBar();
			const auto  before     = std::pair{ vertical->value(), horizontal->value() };
			if (!aEvent->pixelDelta().isNull()) {
				vertical->setValue(vertical->value() - aEvent->pixelDelta().y());
				horizontal->setValue(horizontal->value() - aEvent->pixelDelta().x());
			} else {
				QTextEdit::wheelEvent(aEvent);
			}
			// [[BPR-2292]] (owner, 2026-11-19: "Vertical scroll areas that are
			// at their limit should let you initiate a scroll of the outer too
			// if scrolling in the direction that's limited"). A mouse wheel's
			// notch the body cannot take goes to what holds it. A trackpad's
			// gesture stays the body's: Qt, or the nested scroll latch, keeps
			// it where it began.
			if (aEvent->phase() == Qt::NoScrollPhase && std::pair{ vertical->value(), horizontal->value() } == before) {
				aEvent->ignore();
				return;
			}
			aEvent->accept();
		}

		// A press of the pointer on a link is the link's, as a press on a
		// button is the button's: it starts no selection and no drag, and
		// the release on that link follows it, whatever the reader has
		// selected. The owner, 2026-11-25, of a report's link whose words
		// were selected: "I cant actually click go to draft properly until I
		// deselect it and then click it again." A press on selected words
		// is, to Qt, the start of a drag of them. A press with Shift held
		// extends the selection, as it does anywhere in the text.
		void mousePressEvent(QMouseEvent* aEvent) override
		{
			Pressed.clear();
			LinkPress = false;
			if (aEvent->button() == Qt::LeftButton) {
				// The pointer has the reader now; the keyboard is on no link.
				leave_link();
				const auto at = aEvent->position().toPoint();
				if (const auto target = anchorAt(at); !target.isEmpty() && !aEvent->modifiers().testFlag(Qt::ShiftModifier)) {
					LinkPress = true;
					// Tab goes on from the link the pointer pressed.
					if (const auto* const hit = link_at(at); hit != nullptr) {
						FocusedLink = static_cast<int>(hit - Links.data());
					}
					// The third press of a triple click is the same click
					// still: its link was followed at the first.
					if (!DoubleClicked.isValid() || DoubleClicked.elapsed() >= QApplication::doubleClickInterval()) {
						Pressed = target;
					}
					aEvent->accept();
					return;
				}
			}
			QTextEdit::mousePressEvent(aEvent);
		}

		void mouseDoubleClickEvent(QMouseEvent* aEvent) override
		{
			// The second press of a double click on a link: the first click
			// followed it, and its words are not selected.
			if (aEvent->button() == Qt::LeftButton && !anchorAt(aEvent->position().toPoint()).isEmpty() && !aEvent->modifiers().testFlag(Qt::ShiftModifier)) {
				Pressed.clear();
				LinkPress = true;
				DoubleClicked.start();
				aEvent->accept();
				return;
			}
			QTextEdit::mouseDoubleClickEvent(aEvent);
		}

		void mouseReleaseEvent(QMouseEvent* aEvent) override
		{
			if (aEvent->button() != Qt::LeftButton || !LinkPress) {
				QTextEdit::mouseReleaseEvent(aEvent);
				return;
			}
			LinkPress          = false;
			const auto pressed = std::exchange(Pressed, QString{ });
			aEvent->accept();
			// A press dragged off its link follows nothing.
			if (pressed.isEmpty() || anchorAt(aEvent->position().toPoint()) != pressed) {
				return;
			}
			if (const auto* hit = link_at(aEvent->position().toPoint()); hit != nullptr && !hit->Internal.isEmpty()) {
				jump_to(hit->Internal, false);
			} else if (Activate) {
				Activate(pressed);
			}
		}

		void mouseMoveEvent(QMouseEvent* aEvent) override
		{
			// A link's press drags nothing.
			if (!LinkPress || !aEvent->buttons().testFlag(Qt::LeftButton)) {
				QTextEdit::mouseMoveEvent(aEvent);
			}
			const auto target = anchorAt(aEvent->position().toPoint());
			viewport()->setCursor(target.isEmpty() ? Qt::IBeamCursor : Qt::PointingHandCursor);
			if (Describe) {
				Describe(target);
			}
		}

		void keyPressEvent(QKeyEvent* aEvent) override
		{
			if (aEvent->key() == Qt::Key_Return || aEvent->key() == Qt::Key_Enter) {
				// The link the keyboard is on, else the one the caret is in.
				const auto format   = textCursor().charFormat();
				const auto internal = OnLink ? Links[static_cast<std::size_t>(FocusedLink)].Internal : format.stringProperty(detail::markdown_internal_target_property);
				const auto target   = OnLink ? Links[static_cast<std::size_t>(FocusedLink)].Target : format.anchorHref();
				// [[BPR-1543]]. A footnote link moves within the body; only
				// presentation sets its target, never an authored link.
				if (!internal.isEmpty()) {
					jump_to(internal, true);
					aEvent->accept();
					return;
				}
				if (!target.isEmpty() && Activate) {
					Activate(target);
					aEvent->accept();
					return;
				}
			}
			QTextEdit::keyPressEvent(aEvent);
		}

		// The ring shows only while the reader holds the keyboard.
		void focusInEvent(QFocusEvent* aEvent) override
		{
			QTextEdit::focusInEvent(aEvent);
			viewport()->update();
		}

		void focusOutEvent(QFocusEvent* aEvent) override
		{
			QTextEdit::focusOutEvent(aEvent);
			viewport()->update();
		}

		bool focusNextPrevChild(bool aNext) override
		{
			auto next = FocusedLink < 0 ? (aNext ? 0 : static_cast<int>(Links.size()) - 1) : FocusedLink + (aNext ? 1 : -1);
			// [[BPR-1544]]. A link inside a closed section is not visited.
			while (next >= 0 && next < static_cast<int>(Links.size()) && !document()->findBlock(Links[static_cast<std::size_t>(next)].Start).isVisible()) {
				next += aNext ? 1 : -1;
			}
			if (next >= 0 && next < static_cast<int>(Links.size())) {
				focus_link(next);
				return true;
			}
			leave_link();
			FocusedLink      = -1;
			const auto moved = QTextEdit::focusNextPrevChild(aNext);
			// macOS can exclude push buttons from the ordinary Tab chain. Keep
			// the source controls reachable even when this is its only text view.
			if (hasFocus() && LeaveLinks) {
				LeaveLinks(aNext);
			}
			return moved || !hasFocus();
		}

	public:
		/// [[BPR-1543]]. Each alert's blocks and colour, for its bar.
		struct alert_bar
		{
			int    First = 0;
			int    Last  = 0;
			QColor Colour;
		};
		std::vector<alert_bar> AlertBars;
		/// [[BPR-1544]]. Opens or closes a `<details>` section by number.
		std::function<void(int)> ToggleDetails;
		/// [[BPR-1544]]. Each key cap's span and the colour of its edge.
		std::vector<std::pair<int, int>> KeySpans;
		QColor                           KeyEdge;
		/// [[BPR-1564]]. The body's fenced code, whose suggestions it paints.
		const detail::markdown_code_store* Code = nullptr;

	protected:
		void paintEvent(QPaintEvent* aEvent) override
		{
			const auto offset      = QPointF{ static_cast<qreal>(-horizontalScrollBar()->value()), static_cast<qreal>(-verticalScrollBar()->value()) };
			const auto suggestions = Code != nullptr && (Code->suggestions() || Code->snippets());
			if (suggestions) {
				// [[BPR-1564]]. A suggested change's rows are filled under the text.
				auto under = QPainter{ viewport() };
				Code->paint_under(under, *document(), offset);
			}
			QTextEdit::paintEvent(aEvent);
			const auto ringed = OnLink && hasFocus();
			if (AlertBars.empty() && KeySpans.empty() && !suggestions && !ringed) {
				return;
			}
			auto painter = QPainter{ viewport() };
			if (suggestions) {
				Code->paint_over(painter, *document(), offset);
			}
			paint_key_caps(painter);
			auto* const blocks = document()->documentLayout();
			const auto  left   = document()->documentMargin();
			for (const auto& bar : AlertBars) {
				auto top    = std::numeric_limits<qreal>::max();
				auto bottom = std::numeric_limits<qreal>::lowest();
				for (auto block = document()->findBlockByNumber(bar.First); block.isValid() && block.blockNumber() <= bar.Last; block = block.next()) {
					const auto bounds = blocks->blockBoundingRect(block);
					top               = std::min(top, bounds.top());
					bottom            = std::max(bottom, bounds.bottom());
				}
				if (top < bottom) {
					painter.fillRect(QRectF{ left, top, detail::markdown_alert_bar_width, bottom - top }.translated(offset), bar.Colour);
				}
			}
			if (ringed) {
				// The window's focus ring round the keyboard's link, over
				// everything the reader draws.
				const auto& link = Links[static_cast<std::size_t>(FocusedLink)];
				paint_text_focus_ring(painter, *this, text_focus_boxes(*this, link.Start, link.End));
			}
		}

	private:
		/// [[BPR-1544]]. A hairline rounded edge around each `<kbd>` on one
		/// line, as GitHub draws a key; its fill is the text's background.
		void paint_key_caps(QPainter& aPainter)
		{
			aPainter.save();
			aPainter.setRenderHint(QPainter::Antialiasing, true);
			aPainter.setPen(QPen{ KeyEdge, 1.0 });
			aPainter.setBrush(Qt::NoBrush);
			for (const auto& [start, end] : KeySpans) {
				if (!document()->findBlock(start).isVisible()) {
					continue;
				}
				auto cursor = QTextCursor{ document() };
				cursor.setPosition(start);
				const auto first = cursorRect(cursor);
				cursor.setPosition(end);
				const auto last = cursorRect(cursor);
				if (first.top() != last.top()) {
					continue;
				}
				aPainter.drawRoundedRect(QRectF{ static_cast<qreal>(first.left()) + 0.5, static_cast<qreal>(first.top()) + 0.5, static_cast<qreal>(last.left() - first.left()) - 1.0, static_cast<qreal>(first.height()) - 1.0 }, 4.0, 4.0);
			}
			aPainter.restore();
		}

		struct link
		{
			int         Start;
			int         End;
			QString     Target;
			QString     Internal;
			QStringList Names;
		};

		[[nodiscard]] auto link_at(const QPoint& aPosition) const -> const link*
		{
			const auto contents = QPointF{ aPosition } + QPointF{ static_cast<qreal>(horizontalScrollBar()->value()), static_cast<qreal>(verticalScrollBar()->value()) };
			const auto at       = document()->documentLayout()->hitTest(contents, Qt::ExactHit);
			const auto found    = std::ranges::find_if(Links, [at](const link& aLink) { return at >= aLink.Start && at < aLink.End; });
			return found == Links.end() ? nullptr : &*found;
		}

		/// An image link's alternative text; empty for a link of words.
		[[nodiscard]] auto image_of(const link& aLink) const -> QString { return ImageLabel && aLink.End - aLink.Start == 1 ? ImageLabel(aLink.Start) : QString{ }; }

		/// What a link reads as: its words, or its image's alternative text.
		[[nodiscard]] auto words_of(const link& aLink) const -> QString
		{
			if (const auto image = image_of(aLink); !image.isEmpty()) {
				return image;
			}
			auto words = QTextCursor{ document() };
			words.setPosition(aLink.Start);
			words.setPosition(aLink.End, QTextCursor::KeepAnchor);
			return words.selectedText().replace(QChar::Nbsp, QLatin1Char{ ' ' });
		}

		/// The keyboard is on link `aIndex`: the link wears the window's focus
		/// ring while the reader holds the keyboard. None of its words are
		/// selected. A selection is the reader's own to make, and a link that
		/// came up selected took a press of the pointer as a drag of its words.
		void mark_link(const int aIndex)
		{
			if (!OnLink) {
				// The caret's width is its holder's to set: the description
				// shows none at all.
				CaretWidth = cursorWidth();
			}
			FocusedLink = aIndex;
			OnLink      = true;
			// The caret waits at the link, unseen: the ring says where the
			// keyboard is, and an arrow key goes on from here.
			auto caret = textCursor();
			caret.setPosition(Links[static_cast<std::size_t>(aIndex)].Start);
			setTextCursor(caret);
			setCursorWidth(0);
			viewport()->update();
		}

		/// The keyboard is on no link: the caret shows where it is again. Tab
		/// still goes on from the link it left.
		void leave_link()
		{
			if (!std::exchange(OnLink, false)) {
				return;
			}
			setCursorWidth(CaretWidth);
			viewport()->update();
		}

		void focus_link(const int aIndex)
		{
			mark_link(aIndex);
			const auto& link = Links[static_cast<std::size_t>(aIndex)];
			ensureCursorVisible();
			// An image link is announced by its alternative text, then where it
			// goes; a section's summary by whether it is open.
			const auto image = image_of(link);
			// No words are selected for a screen reader to read: it is told
			// the link the keyboard reached.
			if (const auto words = words_of(link); !words.isEmpty() && isVisible()) {
				auto event = QAccessibleAnnouncementEvent{ this, words };
				event.setPoliteness(QAccessible::AnnouncementPoliteness::Polite);
				QAccessible::updateAccessibility(&event);
			}
			if (link.Internal.startsWith(detail::markdown_details_target)) {
				const auto open = detail::markdown_details_open(*document(), link.Internal.mid(detail::markdown_details_target.size()).toInt());
				setAccessibleDescription(open ? QStringLiteral("Expanded section. Enter hides its contents.") : QStringLiteral("Collapsed section. Enter shows its contents."));
			} else {
				setAccessibleDescription(image.isEmpty() ? QStringLiteral("Read-only body. Tab visits links; Enter requests opening the displayed destination. Wide code and tables scroll horizontally.")
														 : image + QStringLiteral(". ") + link.Target);
			}
			if (Describe) {
				Describe(link.Target);
			}
			if (LinkFocused) {
				LinkFocused(link.Target);
			}
		}

		/// Puts the keyboard on the link a footnote link names and brings it
		/// into view, so Enter there leads back: its ring shows where the
		/// jump landed, whichever of the keyboard (`aKeyboard`) and the
		/// pointer made it. A summary opens or closes its section and keeps
		/// the focus; it keeps the keyboard's ring only when the keyboard
		/// pressed it, as a button the pointer pressed wears none.
		void jump_to(const QString& aName, const bool aKeyboard)
		{
			if (aName.startsWith(detail::markdown_details_target)) {
				if (!hasFocus()) {
					setFocus(Qt::OtherFocusReason);
				}
				if (ToggleDetails) {
					ToggleDetails(aName.mid(detail::markdown_details_target.size()).toInt());
				}
				// The summary says "Hide details" now; read the links again.
				reset_links();
				const auto index = std::ranges::find(Links, aName, &link::Internal) - Links.begin();
				if (index < static_cast<std::ptrdiff_t>(Links.size())) {
					if (aKeyboard) {
						focus_link(static_cast<int>(index));
					} else {
						FocusedLink = static_cast<int>(index);
					}
				}
				return;
			}
			const auto found = std::ranges::find_if(Links, [&aName](const link& aLink) { return aLink.Names.contains(aName); });
			if (found == Links.end()) {
				return;
			}
			if (!hasFocus()) {
				setFocus(Qt::OtherFocusReason);
			}
			focus_link(static_cast<int>(found - Links.begin()));
			if (!InPlace) {
				return;
			}
			// In place the reader does not scroll; whatever holds it does.
			const auto target = cursorRect();
			for (auto* holder = parentWidget(); holder != nullptr; holder = holder->parentWidget()) {
				if (auto* area = qobject_cast<QScrollArea*>(holder); area != nullptr && area->widget() != nullptr && area->widget()->isAncestorOf(this)) {
					const auto point = viewport()->mapTo(area->widget(), target.center());
					area->ensureVisible(point.x(), point.y(), 0, target.height() * 2);
					return;
				}
			}
		}

		std::vector<link> Links;
		/// The link Tab goes on from, and whether the keyboard is on it now.
		int  FocusedLink = -1;
		bool OnLink      = false;
		/// The caret's width as it was before the keyboard went onto a link.
		int CaretWidth = 1;
		/// The link a press of the pointer began on and its release follows,
		/// and whether the press in hand is a link's at all.
		QString Pressed;
		bool    LinkPress = false;
		/// Since the last double click on a link.
		QElapsedTimer DoubleClicked;
	};

	class markdown_source_view final : public QPlainTextEdit
	{
	public:
		using QPlainTextEdit::QPlainTextEdit;
		std::function<QMimeData*()> CopySelection;

	protected:
		QMimeData* createMimeDataFromSelection() const override
		{
			return CopySelection ? CopySelection() : QPlainTextEdit::createMimeDataFromSelection();
		}
	};

	markdown_body_view::markdown_body_view(QWidget* aParent)
		: QWidget{ aParent }
		, CodeFont{ QFontDatabase::systemFont(QFontDatabase::FixedFont) }
	{
		TabStopDistance = 4 * QFontMetricsF{ CodeFont }.horizontalAdvance(QLatin1Char{ ' ' });
		auto* layout    = new QVBoxLayout{ this };
		layout->setContentsMargins(0, 0, 0, 0);
		Controls       = new QWidget{ this };
		auto* controls = new QHBoxLayout{ Controls };
		controls->setContentsMargins(0, 0, 0, 0);
		Toggle = new quiet_push_button{ QStringLiteral("View source"), this };
		Toggle->setObjectName(QStringLiteral("markdownSourceToggle"));
		Toggle->setAccessibleName(QStringLiteral("View original Markdown source"));
		auto* copy = new quiet_push_button{ QStringLiteral("Copy source"), this };
		Copy       = copy;
		copy->setAccessibleName(QStringLiteral("Copy original Markdown source"));
		copy->setObjectName(QStringLiteral("markdownCopySource"));
		Mark = new QLabel{ this };
		Mark->setObjectName(QStringLiteral("markdownFeedbackMark"));
		anchor_tooltips(*Mark);
		Mark->hide();
		controls->addWidget(Mark);
		controls->addWidget(Toggle);
		controls->addWidget(copy);
		controls->addStretch();
		layout->addWidget(Controls);
		Notice = new QLabel{ this };
		Notice->setTextFormat(Qt::PlainText);
		Notice->setWordWrap(true);
		layout->addWidget(Notice);
		Pages    = new QStackedWidget{ this };
		Rendered = new markdown_text_view{ Pages };
		// RFC-BPR-0084. Image objects are sized and drawn by the store; the
		// timer moves animated images on while the reader is visible.
		Images = new detail::markdown_image_store{ *Rendered };
		Rendered->document()->documentLayout()->registerHandler(detail::markdown_image_object, Images);
		Code           = std::make_shared<detail::markdown_code_store>();
		Rendered->Code = Code.get();
		// [[BPR-1944]]. Framed code's places are sized by their boxes, which
		// follow them as the document is laid out and the viewport moves.
		Frames                = new detail::markdown_code_block_objects{ *Rendered };
		Frames->HeightChanged = [this] { height_changed(); };
		Rendered->ImageLabel  = [this](const int aPosition) -> QString {
			const auto* slot = Images->slot_at(*Rendered->document(), aPosition);
			return slot == nullptr ? QString{ } : detail::markdown_image_store::placeholder_of(*slot);
		};
		Animation = new QTimer{ this };
		Animation->setSingleShot(true);
		connect(Animation, &QTimer::timeout, this, [this] {
			const auto now     = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
			const auto elapsed = AnimationStarted == 0 ? 0 : now - AnimationStarted;
			AnimationStarted   = now;
			if (Images->advance(elapsed)) {
				Rendered->viewport()->update();
			}
			schedule_animation();
		});
		Rendered->setAccessibleName(QStringLiteral("Rendered Markdown body"));
		Rendered->setAccessibleDescription(QStringLiteral("Read-only body. Tab visits links; Enter requests opening the displayed destination. Wide code and tables scroll horizontally."));
		auto* source = new markdown_source_view{ Pages };
		Source       = source;
		Source->setReadOnly(true);
		Source->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
		Source->setLineWrapMode(QPlainTextEdit::NoWrap);
		Source->setTabChangesFocus(true);
		Source->setAccessibleName(QStringLiteral("Original Markdown source"));
		Pages->addWidget(Rendered);
		Pages->addWidget(Source);
		Rendered->CopySelection = [this] {
			auto*      mime   = new QMimeData;
			const auto cursor = Rendered->textCursor();
			if (cursor.hasSelection()) {
				// Full selection preserves authored bytes; a partial rendered span
				// has no source offsets, so Qt serializes its formatting as Markdown.
				const auto bytes = cursor.selectionStart() == 0 && cursor.selectionEnd() == Rendered->document()->characterCount() - 1
					? QByteArray{ Body.data(), static_cast<qsizetype>(Body.size()) }
					: selected_markdown(cursor).toUtf8();
				mime->setData(QStringLiteral("text/plain"), bytes);
			}
			return mime;
		};
		source->CopySelection = [this] {
			auto*      mime   = new QMimeData;
			const auto cursor = Source->textCursor();
			if (cursor.hasSelection() && cursor.selectionStart() == 0 && cursor.selectionEnd() == Source->document()->characterCount() - 1) {
				mime->setData(QStringLiteral("text/plain"), QByteArray{ Body.data(), static_cast<qsizetype>(Body.size()) });
			} else if (const auto span = selected_source_bytes()) {
				mime->setData(QStringLiteral("text/plain"), QByteArray{ Body.data() + span->first, static_cast<qsizetype>(span->second - span->first) });
			}
			return mime;
		};
		connect(Rendered, &QWidget::customContextMenuRequested, this, [this](const QPoint& aPosition) { show_context_menu(false, aPosition); });
		connect(Source, &QWidget::customContextMenuRequested, this, [this](const QPoint& aPosition) { show_context_menu(true, aPosition); });
		layout->addWidget(Pages, 1);
		Destination = new QLabel{ this };
		Destination->setTextFormat(Qt::PlainText);
		Destination->setWordWrap(true);
		Destination->setAccessibleName(QStringLiteral("Link destination"));
		Destination->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
		layout->addWidget(Destination);
		Rendered->Describe = [this](const QString& aTarget) {
			Destination->setText(aTarget);
			Destination->setToolTip(aTarget);
		};
		// [[BPR-1544]]. A summary's Enter or click opens or closes its
		// section in place; the formats are drawn again, so a table the
		// section shows gets its borders back, and the height follows.
		Rendered->ToggleDetails = [this](const int aId) {
			if (detail::toggle_markdown_details(*Rendered->document(), aId)) {
				refresh_formats();
				height_changed();
			}
		};
		Rendered->Activate = [this](const QString& aTarget) {
			Rendered->Describe(aTarget);
			if (LinkDispatch) {
				LinkDispatch(aTarget.toUtf8().toStdString());
			}
		};
		Rendered->LeaveLinks = [this, copy](const bool aNext) {
			(aNext ? Toggle : copy)->setFocus(aNext ? Qt::TabFocusReason : Qt::BacktabFocusReason);
		};
		connect(Toggle, &QPushButton::clicked, this, [this] { show_source(!source_visible()); });
		connect(copy, &QPushButton::clicked, this, &markdown_body_view::copy_source);
		setFocusProxy(Rendered);
		clear();
	}

	void markdown_body_view::set_body(std::string aBody, std::string aIdentity)
	{
		if (Body == aBody && Identity == aIdentity) {
			return;
		}
		const auto retainSource = source_visible() && Identity == aIdentity;
		if (Identity != aIdentity) {
			Snippets.clear();
			Frames->reset_wrap();
		}
		Body            = std::move(aBody);
		Identity        = std::move(aIdentity);
		const auto text = QString::fromUtf8(Body.data(), static_cast<qsizetype>(Body.size()));
		Source->setPlainText(text);
		// The widest source line in columns, tabs at four, for the in-place
		// height: a line wider than the post gets the sideways scroll bar.
		SourceColumns = 0;
		auto column   = qsizetype{ 0 };
		for (const auto ch : text) {
			if (ch == QLatin1Char{ '\n' }) {
				column = 0;
				continue;
			}
			column        = ch == QLatin1Char{ '\t' } ? column + 4 - column % 4 : column + 1;
			SourceColumns = std::max(SourceColumns, column);
		}
		VisitedSource   = false;
		VisitedRendered = false;
		Destination->clear();
		prepare_rendered();
		show_source(retainSource || !RenderedAvailable);
		height_changed();
	}

	void markdown_body_view::set_rendered_range(std::optional<std::pair<std::size_t, std::size_t>> aShown)
	{
		if (RenderedRange == aShown) {
			return;
		}
		RenderedRange = aShown;
		if (!Body.empty()) {
			prepare_rendered();
			height_changed();
		}
	}

	void markdown_body_view::clear()
	{
		Body.clear();
		Identity.clear();
		Snippets.clear();
		Source->clear();
		VisitedSource   = false;
		VisitedRendered = false;
		Destination->clear();
		prepare_rendered();
		show_source(false);
	}

	void markdown_body_view::set_feedback_marks(const feedback_mark_theme& aTheme)
	{
		// A new tint or style redraws the mark alone. The document renders the
		// body as written either way, so its position and selection stay.
		MarkTheme = aTheme;
		BodyMark  = feedback_body_mark_of(Body);
		refresh_mark();
		height_changed();
	}

	void markdown_body_view::set_empty_body_text(QString aText)
	{
		EmptyBodyText = aText.isEmpty() ? QStringLiteral("No body provided.") : std::move(aText);
		if (Body.empty() && Fallback.isEmpty()) {
			Notice->setText(EmptyBodyText);
			height_changed();
		}
	}

	void markdown_body_view::refresh_mark()
	{
		if (BodyMark.Label.has_value() && MarkTheme.has_value()) {
			const auto colours = feedback_mark_colours_for(*MarkTheme, *BodyMark.Label, palette());
			Mark->setPixmap(feedback_mark_pixmap(*BodyMark.Label, BodyMark.Emphasis, colours, devicePixelRatioF()));
			Mark->setAccessibleName(BodyMark.Name);
			Mark->setToolTip(BodyMark.Name);
		}
		Mark->setVisible(BodyMark.Label.has_value());
		refresh_control_row();
	}

	void markdown_body_view::refresh_control_row()
	{
		// [[BPR-1332]]. In place the row holds only the mark. An empty row
		// left visible still takes the layout's spacing, which the height
		// for a width does not count, so a post lost its last pixels.
		Controls->setVisible(!ContextControls && (!InPlace || BodyMark.Label.has_value()));
	}

	auto markdown_body_view::feedback_mark_label() const noexcept -> QLabel*
	{
		return Mark;
	}

	void markdown_body_view::set_in_place(const bool aInPlace)
	{
		if (InPlace == aInPlace) {
			return;
		}
		InPlace           = aInPlace;
		Rendered->InPlace = aInPlace;
		refresh_controls();
		const auto margin = aInPlace ? 0.0 : 4.0;
		for (auto* const area : { static_cast<QAbstractScrollArea*>(Rendered), static_cast<QAbstractScrollArea*>(Source) }) {
			area->setFrameShape(aInPlace ? QFrame::NoFrame : QFrame::StyledPanel);
			area->setVerticalScrollBarPolicy(aInPlace ? Qt::ScrollBarAlwaysOff : Qt::ScrollBarAsNeeded);
			area->viewport()->setAutoFillBackground(!aInPlace);
		}
		Rendered->document()->setDocumentMargin(margin);
		Source->document()->setDocumentMargin(margin);
		// The holder places the reader at the height its content needs.
		Pages->setSizePolicy(aInPlace ? QSizePolicy::Ignored : QSizePolicy::Preferred, aInPlace ? QSizePolicy::Ignored : QSizePolicy::Preferred);
		auto policy = sizePolicy();
		policy.setHeightForWidth(aInPlace);
		setSizePolicy(policy);
		prepare_rendered();
		height_changed();
	}

	void markdown_body_view::set_context_controls(const bool aContextControls)
	{
		ContextControls = aContextControls;
		refresh_controls();
		Rendered->setContextMenuPolicy(aContextControls || ExtendedMenu ? Qt::CustomContextMenu : Qt::DefaultContextMenu);
		Source->setContextMenuPolicy(aContextControls || ExtendedMenu ? Qt::CustomContextMenu : Qt::DefaultContextMenu);
	}

	void markdown_body_view::set_context_menu_builder(std::function<void(QMenu&)> aBuilder)
	{
		ContextMenuBuilder = std::move(aBuilder);
	}

	void markdown_body_view::set_extended_menu(const bool aExtended)
	{
		ExtendedMenu      = aExtended;
		const auto policy = ContextControls || ExtendedMenu ? Qt::CustomContextMenu : Qt::DefaultContextMenu;
		Rendered->setContextMenuPolicy(policy);
		Source->setContextMenuPolicy(policy);
	}

	void markdown_body_view::refresh_controls()
	{
		refresh_control_row();
		Toggle->setVisible(!InPlace && !ContextControls);
		Copy->setVisible(!InPlace && !ContextControls);
		Destination->setVisible(!InPlace && !ContextControls);
		layout()->setSpacing(ContextControls ? 0 : InPlace ? 4
														   : -1);
		if (InPlace || ContextControls) {
			// The destination the hidden line would say is the link's tooltip:
			// under the pointer, or under the link Tab reached.
			Rendered->LeaveLinks = nullptr;
			anchor_tooltips(*Rendered->viewport(), [this](const QPoint aPosition) -> std::optional<anchored_tooltip_target> {
				const auto target = Rendered->anchorAt(aPosition);
				if (target.isEmpty()) {
					return std::nullopt;
				}
				return anchored_tooltip_target{ .Anchor = Rendered->cursorRect(Rendered->cursorForPosition(aPosition)), .Text = target };
			});
			Rendered->LinkFocused = [this](const QString& aTarget) {
				show_anchored_tooltip(*Rendered->viewport(), Rendered->cursorRect(), aTarget, anchored_tooltip_hold::focus);
			};
		} else {
			Rendered->LeaveLinks = [this](const bool aNext) {
				(aNext ? static_cast<QWidget*>(Toggle) : static_cast<QWidget*>(Copy))->setFocus(aNext ? Qt::TabFocusReason : Qt::BacktabFocusReason);
			};
			Rendered->LinkFocused = nullptr;
		}
	}

	void markdown_body_view::show_context_menu(const bool aSource, const QPoint& aPosition)
	{
		if (!ContextControls && !ExtendedMenu) {
			return;
		}
		auto* menu = aSource ? Source->createStandardContextMenu() : Rendered->createStandardContextMenu();
		menu->setObjectName(QStringLiteral("markdownReaderContextMenu"));
		menu->setAttribute(Qt::WA_DeleteOnClose);
		menu->setParent(aSource ? static_cast<QWidget*>(Source) : static_cast<QWidget*>(Rendered), menu->windowFlags());
		menu->addSeparator();
		auto* toggle = menu->addAction(aSource ? QStringLiteral("Rendered") : QStringLiteral("View source"));
		toggle->setObjectName(QStringLiteral("markdownContextSourceToggle"));
		toggle->setEnabled(RenderedAvailable);
		connect(toggle, &QAction::triggered, this, [this, aSource, body = Body, identity = Identity] {
			if (ContextControls && Body == body && Identity == identity) {
				show_source(!aSource);
				setFocus(Qt::OtherFocusReason);
			}
		});
		if (ContextMenuBuilder) {
			ContextMenuBuilder(*menu);
		}
		auto* viewport = aSource ? Source->viewport() : Rendered->viewport();
		menu->popup(viewport->mapToGlobal(aPosition));
	}

	auto markdown_body_view::in_place() const noexcept -> bool
	{
		return InPlace;
	}

	void markdown_body_view::set_height_observer(std::function<void()> aObserver)
	{
		HeightObserver = std::move(aObserver);
	}

	auto markdown_body_view::header_length() const noexcept -> qsizetype
	{
		return HeaderChars;
	}

	void markdown_body_view::height_changed()
	{
		CachedWidth = -1;
		if (!InPlace) {
			return;
		}
		updateGeometry();
		if (HeightObserver) {
			HeightObserver();
		}
	}

	auto markdown_body_view::hasHeightForWidth() const -> bool
	{
		return InPlace || QWidget::hasHeightForWidth();
	}

	auto markdown_body_view::heightForWidth(const int aWidth) const -> int
	{
		if (!InPlace) {
			return QWidget::heightForWidth(aWidth);
		}
		const auto width = std::max(1, aWidth);
		if (width == CachedWidth) {
			return CachedHeight;
		}
		auto height = 0;
		if (!Controls->isHidden()) {
			height += Controls->sizeHint().height() + layout()->spacing();
		}
		if (!Notice->isHidden()) {
			height += Notice->heightForWidth(width) + layout()->spacing();
		}
		auto wide = false;
		if (source_visible()) {
			const auto metrics = QFontMetricsF{ Source->font() };
			height += static_cast<int>(std::ceil(static_cast<qreal>(std::max(1, Source->document()->blockCount())) * metrics.lineSpacing())) + 2;
			wide = static_cast<qreal>(SourceColumns) * metrics.horizontalAdvance(QLatin1Char{ ' ' }) > width;
		} else {
			auto* const document = Rendered->document();
			const auto  previous = document->textWidth();
			document->setTextWidth(width);
			height += static_cast<int>(std::ceil(document->size().height()));
			// A code box draws its bottom edge in its last row's bottom
			// margin, which the layout gives the document only between
			// blocks: a box that ends the body keeps the room for its edge.
			if (const auto last = document->lastBlock(); last.isValid() && last.blockFormat().hasProperty(detail::markdown_code_ordinal_property)) {
				height += static_cast<int>(std::ceil(last.blockFormat().bottomMargin()));
			}
			wide = document->idealWidth() > width + 0.5;
			document->setTextWidth(previous);
		}
		auto* const page = source_visible() ? static_cast<const QAbstractScrollArea*>(Source) : static_cast<const QAbstractScrollArea*>(Rendered);
		if (wide && page->style()->styleHint(QStyle::SH_ScrollBar_Transient, nullptr, page->horizontalScrollBar()) == 0) {
			height += page->horizontalScrollBar()->sizeHint().height();
		}
		CachedWidth  = width;
		CachedHeight = std::max(height, fontMetrics().height());
		return CachedHeight;
	}

	void markdown_body_view::prepare_rendered()
	{
		// [[BPR-1083]]. The mark leads the body, which reads as written, its
		// header and decorations included (owner, decorations-v003).
		BodyMark = MarkTheme.has_value() ? feedback_body_mark_of(Body) : feedback_body_mark{ };
		refresh_mark();
		// [[BPR-1806]]. A published tour stop renders its narrative alone.
		const auto shown  = RenderedRange.has_value() && RenderedRange->first < RenderedRange->second && RenderedRange->second <= Body.size()
			? std::string_view{ Body }.substr(RenderedRange->first, RenderedRange->second - RenderedRange->first)
			: std::string_view{ Body };
		HeaderChars       = 0;
		HeaderStart       = 0;
		Fallback          = rendering_limit(shown);
		RenderedAvailable = Fallback.isEmpty();
		auto* document    = Rendered->document();
		document->setLayoutEnabled(false);
		Frames->clear();
		document->clear();
		Rendered->AlertBars.clear();
		Standing.clear();
		SnippetsShown = 0U;
		if (RenderedAvailable) {
			const auto source = QString::fromUtf8(shown.data(), static_cast<qsizetype>(shown.size()));
			// [[BPR-1802]]. Each standing permalink in the repository whose
			// lines are held becomes its box; the others keep the compact link.
			auto       snippets   = std::vector<detail::markdown_code_snippet>{ };
			auto       placements = std::vector<core::markdown_blob_snippet_placement>{ };
			auto       rendered   = std::string{ shown };
			const auto held       = [this](const core::markdown_blob_permalink& aPermalink) -> const held_snippet* {
				const auto found = std::ranges::find_if(Snippets, [&](const held_snippet& aHeld) { return core::markdown_blob_permalink_same_lines(aHeld.Permalink, aPermalink); });
				return found == Snippets.end() ? nullptr : &*found;
			};
			const auto add = [&](const std::string& aAddress, const core::markdown_blob_permalink& aPermalink) {
				snippets.push_back({ .Permalink     = aPermalink,
									 .Address       = QString::fromStdString(aAddress),
									 .CommitAddress = QString::fromStdString(core::markdown_blob_permalink_commit_address(aAddress)) });
			};
			if (PermalinkRepository) {
				for (const auto& standing : core::markdown_standalone_permalinks(shown)) {
					if (!core::markdown_blob_permalink_in_repository(standing.Permalink, *PermalinkRepository) || !core::markdown_blob_snippet_range_shown(standing.Permalink)) {
						continue;
					}
					Standing.push_back(standing.Permalink);
					if (const auto* lines = held(standing.Permalink)) {
						placements.push_back({ .Begin = standing.Begin, .End = standing.End, .Ordinal = static_cast<std::uint32_t>(snippets.size()), .Lines = *lines->Lines });
						add(standing.Address, standing.Permalink);
					}
				}
				rendered = core::markdown_with_blob_snippets(shown, placements);
				// A tour stop's pinned source, above its narrative, as a box only.
				if (RenderedLead && RenderedLead->first < RenderedLead->second && RenderedLead->second <= Body.size()) {
					const auto lead = std::string_view{ Body }.substr(RenderedLead->first, RenderedLead->second - RenderedLead->first);
					if (const auto found = core::markdown_standalone_permalinks(lead); found.size() == 1U && core::markdown_blob_permalink_in_repository(found[0].Permalink, *PermalinkRepository)
						&& core::markdown_blob_snippet_range_shown(found[0].Permalink) && rendered.find(core::markdown_blob_snippet_mark) == std::string::npos) {
						Standing.push_back(found[0].Permalink);
						if (const auto* lines = held(found[0].Permalink)) {
							const auto box = core::markdown_blob_snippet_placement{ .Begin = 0U, .End = 0U, .Ordinal = static_cast<std::uint32_t>(snippets.size()), .Lines = *lines->Lines };
							add(found[0].Address, found[0].Permalink);
							rendered = core::markdown_with_blob_snippets({ }, std::span{ &box, 1U }) + "\n" + rendered;
						}
					}
				}
			}
			// [[BPR-1543]]. GitHub's comments, line breaks, alerts and
			// footnotes; the import and its tab repair read the prepared text.
			// Presentation runs before images are placed, which find them in
			// the presented document and name them by ordinal.
			auto prepared = detail::prepare_github_markdown(placements.empty() && snippets.empty() ? source : QString::fromStdString(rendered),
															PermalinkRepository ? &*PermalinkRepository : nullptr);
			// [[BPR-1564]]. An empty suggestion keeps a line for its rows.
			detail::markdown_code_store::prepare(prepared.Text, Suggestions.has_value(), CodeTools);
			document->setMarkdown(prepared.Text, markdown_features);
			if (restore_code_tabs(*document, prepared.Text)) {
				detail::present_github_markdown(*document, prepared);
				// [[BPR-1562]]. Each fenced block found by its lines; suggestions
				// laid out before images are placed.
				Code->place(*document, prepared.Text, Suggestions, snippets, CodeTools);
				Frames->create(*Code);
				SnippetsShown = static_cast<std::size_t>(std::ranges::count_if(Code->blocks(), [](const auto& aBlock) { return aBlock.Snippet.has_value(); }));
				// RFC-BPR-0084. With a holder to ask, images become objects that
				// load; without one they stay the accessible placeholder.
				if (ImageDispatch && ImagesShown) {
					Images->place(*document, dark_palette(), core::markdown_linked_images(shown));
				} else {
					Images->clear();
					replace_images(*document);
				}
				if (InPlace) {
					// [[BPR-1083]]. The recognized header leads the first
					// paragraph as written; rendered, `**praise:**` reads
					// "praise:", so the header is matched as it renders.
					// [[BPR-1086]]. A published tour stop's header leads its
					// narrative, the first paragraph after its heading, so
					// HeaderStart is where that paragraph renders; zero for any
					// other body.
					const auto segment    = core::published_feedback_segment(Body);
					const auto annotation = core::recognize_feedback_body(Body, segment);
					if (annotation.Status == core::feedback_prefix_status::recognized && annotation.Header.has_value()) {
						const auto from  = segment.UserBody.has_value() ? feedback_text_index(Body, segment.UserBody->Begin) : 0;
						auto       probe = QTextDocument{ };
						// [[BPR-1806]]. `source` starts where the shown range does.
						const auto offset = feedback_text_index(Body, static_cast<std::size_t>(shown.data() - Body.data()));
						const auto start  = std::max(from, offset);
						probe.setMarkdown(source.mid(start - offset, feedback_text_index(Body, annotation.Header->End) - start), markdown_features);
						const auto header = probe.toPlainText().trimmed();
						for (auto block = document->begin(); !header.isEmpty() && block.isValid(); block = block.next()) {
							// [[BPR-1802]]. A tour stop's pinned source box comes first.
							if (block.blockFormat().hasProperty(detail::markdown_code_ordinal_property) && SnippetsShown > 0U) {
								continue;
							}
							if (block.text().startsWith(header)) {
								HeaderStart = block.position();
								HeaderChars = header.size();
								break;
							}
							if (!segment.Managed) {
								break;
							}
						}
					}
				}
				refresh_formats();
			} else {
				Fallback          = QStringLiteral("This tab-bearing construct cannot be rendered without changing whitespace. The complete source is available.");
				RenderedAvailable = false;
				Frames->clear();
				document->clear();
				Code->clear();
			}
		}
		document->setLayoutEnabled(true);
		// Replacing a QTextDocument directly leaves its attached view cursor
		// tracking the importer at the end. A new body starts at its beginning.
		Rendered->setTextCursor(QTextCursor{ document });
		Rendered->verticalScrollBar()->setValue(0);
		Rendered->horizontalScrollBar()->setValue(0);
		Rendered->reset_links();
		Notice->setText(!Fallback.isEmpty() ? Fallback : Body.empty() ? EmptyBodyText
																	  : QString{ });
		Notice->setVisible(!Notice->text().isEmpty());
		Toggle->setEnabled(RenderedAvailable);
		if (!RenderedAvailable) {
			Frames->clear();
			Images->clear();
			Code->clear();
		}
		Frames->place();
		dispatch_images();
		dispatch_code();
		dispatch_permalinks();
		schedule_animation();
	}

	void markdown_body_view::refresh_formats()
	{
		if (!Rendered) {
			return;
		}
		auto* document = Rendered->document();
		document->setDefaultFont(font());
		// In place a list indents by half Qt's step: the drawer can be 280 px.
		document->setIndentWidth(InPlace ? 20.0 : 40.0);
		// [[BPR-0970]]. Restyling a fragment can merge it with its neighbour,
		// which invalidates a QTextBlock::iterator standing on it; the parser
		// fuzz target found `[_|_)]()` reading freed fragment nodes. Each
		// block's fragments are therefore read first and restyled after.
		struct fragment_style
		{
			int             Position = 0;
			int             Length   = 0;
			QTextCharFormat Format;
		};
		std::vector<fragment_style> fragments;
		// [[BPR-1290]]. In place a heading keeps to the post's scale: a
		// conversation is read at the drawer's width, not as a document.
		const auto base     = font();
		const auto codeFont = at_text_zoom(CodeFont, *this);
		const auto heading  = [&base](const int aLevel) {
			const auto factor = aLevel == 1 ? 1.25 : aLevel == 2 ? 1.12
																 : 1.0;
			auto       chars  = QTextCharFormat{ };
			chars.setProperty(QTextFormat::FontSizeAdjustment, 0);
			if (base.pointSizeF() > 0.0) {
				chars.setFontPointSize(base.pointSizeF() * factor);
			} else if (base.pixelSize() > 0) {
				chars.setProperty(QTextFormat::FontPixelSize, static_cast<int>(std::lround(base.pixelSize() * factor)));
			}
			chars.setFontWeight(QFont::DemiBold);
			return chars;
		};
		// On a dark panel, a palette's default link blue is too dark to read;
		// it keeps its hue at a readable lightness. [[BPR-1543]]: the
		// overview too, where a footnote's raised number is a link.
		auto link = palette().color(QPalette::Active, QPalette::Link);
		if (palette().color(QPalette::Active, QPalette::Base).lightness() < 128 && link.lightness() < 165) {
			link = QColor::fromHsl(link.hslHue() < 0 ? 210 : link.hslHue(), std::min(link.hslSaturation(), 200), 175);
		}
		for (auto block = document->begin(); block.isValid(); block = block.next()) {
			auto       cursor = QTextCursor{ block };
			auto       format = block.blockFormat();
			const auto code   = format.hasProperty(QTextFormat::BlockCodeFence) || format.hasProperty(QTextFormat::BlockCodeLanguage);
			if (!block.textList() && format.marker() != QTextBlockFormat::MarkerType::NoMarker) {
				format.setMarker(QTextBlockFormat::MarkerType::NoMarker);
				cursor.setBlockFormat(format);
			}
			if (code || format.intProperty(QTextFormat::BlockQuoteLevel) > 0) {
				// An alert's quote fill is cleared again by its own style below.
				format.setBackground(palette().window());
				format.setNonBreakableLines(code);
				cursor.setBlockFormat(format);
			}
			if (InPlace && !code && cursor.currentTable() == nullptr) {
				format.setLineHeight(130.0, QTextBlockFormat::ProportionalHeight);
				if (block.textList() != nullptr) {
					// List items sit close, as one list.
					format.setTopMargin(0.0);
					format.setBottomMargin(2.0);
				}
				if (block == document->begin()) {
					format.setTopMargin(0.0);
				}
				if (block == document->lastBlock()) {
					format.setBottomMargin(0.0);
				}
				cursor.setBlockFormat(format);
			}
			const auto level = InPlace ? format.headingLevel() : 0;
			fragments.clear();
			for (auto it = block.begin(); !it.atEnd(); ++it) {
				const auto fragment = it.fragment();
				auto       chars    = fragment.charFormat();
				if (level > 0) {
					chars.merge(heading(level));
				}
				if (code || chars.fontFixedPitch()) {
					chars.setFontFamilies(codeFont.families());
					chars.setFontFixedPitch(true);
					chars.setFontPointSize(codeFont.pointSizeF());
					chars.setBackground(palette().window());
				}
				if (chars.isAnchor()) {
					chars.setForeground(link);
					chars.setFontUnderline(true);
				}
				fragments.push_back({ .Position = fragment.position(), .Length = fragment.length(), .Format = chars });
			}
			// A character format changes no positions, so each span is still
			// the fragment it was read from.
			for (const auto& fragment : fragments) {
				cursor.setPosition(fragment.Position);
				cursor.setPosition(fragment.Position + fragment.Length, QTextCursor::KeepAnchor);
				cursor.setCharFormat(fragment.Format);
			}
		}
		const auto ink  = palette().color(QPalette::Active, QPalette::Text);
		const auto back = palette().color(QPalette::Active, QPalette::Base);
		style_tables(*document->rootFrame(), InPlace ? QBrush{ mixed(ink, back, 0.74) } : palette().text());
		if (InPlace && HeaderChars > 0 && HeaderStart + HeaderChars < document->characterCount()) {
			// The header in the notes' secondary ink and at least semibold; a
			// header written strong stays bold.
			const auto headerInk = mixed(ink, back, 0.28);
			fragments.clear();
			const auto headerEnd = static_cast<int>(HeaderStart + HeaderChars);
			for (auto it = document->findBlock(static_cast<int>(HeaderStart)).begin(); !it.atEnd(); ++it) {
				const auto fragment = it.fragment();
				if (fragment.position() >= headerEnd) {
					break;
				}
				auto chars = fragment.charFormat();
				chars.setForeground(headerInk);
				chars.setFontWeight(std::max(chars.fontWeight(), static_cast<int>(QFont::DemiBold)));
				const auto end = std::min(fragment.position() + fragment.length(), headerEnd);
				fragments.push_back({ .Position = fragment.position(), .Length = end - fragment.position(), .Format = chars });
			}
			auto cursor = QTextCursor{ document };
			for (const auto& fragment : fragments) {
				cursor.setPosition(fragment.Position);
				cursor.setPosition(fragment.Position + fragment.Length, QTextCursor::KeepAnchor);
				cursor.setCharFormat(fragment.Format);
			}
		}
		// [[BPR-1543]]. Alerts and footnotes, and each alert's bar.
		const auto github = detail::markdown_github_style_of(palette(), font());
		detail::style_github_markdown(*document, github);
		Rendered->AlertBars.clear();
		for (const auto& extent : detail::markdown_alert_extents(*document)) {
			Rendered->AlertBars.push_back({ .First = extent.First, .Last = extent.Last, .Colour = github.Alerts[static_cast<std::size_t>(static_cast<int>(extent.Alert) - 1)] });
		}
		// [[BPR-1544]]. A closed section stays closed through every refresh,
		// its tables with it.
		detail::apply_markdown_details(*document);
		Rendered->KeyEdge = github.KeyEdge;
		// [[BPR-1562]]. Fenced code's colours, last: they are layout formats
		// over whatever the document carries.
		style_code();
		Rendered->viewport()->update();
		// The code font is handed whole, so the reading surface's text zoom
		// reaches it here; the tab stop is measured in its spaces.
		Source->setFont(at_text_zoom(CodeFont, *this));
		if (TabStopDistance > 0) {
			Source->setTabStopDistance(TabStopDistance * text_zoom_factor(*this));
			Rendered->setTabStopDistance(TabStopDistance * text_zoom_factor(*this));
		}
	}

	void markdown_body_view::set_code_font(const QFont& aFont, const qreal aTabStopDistance)
	{
		CodeFont        = aFont;
		TabStopDistance = aTabStopDistance;
		refresh_formats();
		height_changed();
	}

	void markdown_body_view::set_link_dispatch(std::function<void(const std::string&)> aDispatch)
	{
		LinkDispatch = std::move(aDispatch);
	}

	void markdown_body_view::show_source(const bool aSource)
	{
		const auto source   = aSource || !RenderedAvailable;
		auto*      previous = source_visible() ? Source->verticalScrollBar() : Rendered->verticalScrollBar();
		const auto fraction = previous->maximum() > 0 ? static_cast<double>(previous->value()) / previous->maximum() : 0.0;
		Pages->setCurrentWidget(source ? static_cast<QWidget*>(Source) : static_cast<QWidget*>(Rendered));
		auto& visited = source ? VisitedSource : VisitedRendered;
		auto* scroll  = source ? Source->verticalScrollBar() : Rendered->verticalScrollBar();
		if (!visited) {
			scroll->setValue(static_cast<int>(fraction * scroll->maximum()));
			visited = true;
		}
		Toggle->setText(source ? QStringLiteral("Rendered") : QStringLiteral("View source"));
		Toggle->setAccessibleName(source ? QStringLiteral("Show rendered Markdown") : QStringLiteral("View original Markdown source"));
		setFocusProxy(source ? static_cast<QWidget*>(Source) : static_cast<QWidget*>(Rendered));
		height_changed();
	}

	void markdown_body_view::copy_source() const
	{
		auto* mime = new QMimeData;
		mime->setData(QStringLiteral("text/plain"), QByteArray{ Body.data(), static_cast<qsizetype>(Body.size()) });
		QApplication::clipboard()->setMimeData(mime);
	}

	auto markdown_body_view::original_body() const noexcept -> const std::string& { return Body; }
	auto markdown_body_view::source_visible() const noexcept -> bool { return Pages->currentWidget() == Source; }
	auto markdown_body_view::rendered_available() const noexcept -> bool { return RenderedAvailable; }
	auto markdown_body_view::fallback_reason() const -> QString { return Fallback; }
	auto markdown_body_view::rendered_view() const noexcept -> QTextEdit* { return Rendered; }
	auto markdown_body_view::keyboard_link() const -> QString { return Rendered->keyboard_link(); }
	auto markdown_body_view::selected_source_bytes() const -> std::optional<std::pair<std::size_t, std::size_t>>
	{
		const auto cursor = Source->textCursor();
		if (!cursor.hasSelection()) {
			return std::nullopt;
		}
		const auto raw = QString::fromUtf8(Body.data(), static_cast<qsizetype>(Body.size()));
		if (raw.toUtf8().toStdString() != Body) {
			return std::nullopt;
		}
		QString                  normalized;
		std::vector<std::size_t> offsets{ 0 };
		std::size_t              bytes = 0;
		for (qsizetype i = 0; i < raw.size(); ++i) {
			if (raw[i] == '\r') {
				bytes += 1;
				if (i + 1 < raw.size() && raw[i + 1] == '\n') {
					++i;
					++bytes;
				}
				normalized += '\n';
				offsets.push_back(bytes);
			} else if (raw[i].isHighSurrogate() && i + 1 < raw.size() && raw[i + 1].isLowSurrogate()) {
				normalized += raw[i];
				normalized += raw[i + 1];
				offsets.push_back(bytes);
				bytes += 4;
				offsets.push_back(bytes);
				++i;
			} else {
				normalized += raw[i];
				bytes += static_cast<std::size_t>(QString{ raw[i] }.toUtf8().size());
				offsets.push_back(bytes);
			}
		}
		const auto first = static_cast<std::size_t>(cursor.selectionStart());
		const auto last  = static_cast<std::size_t>(cursor.selectionEnd());
		if (normalized != Source->toPlainText() || last >= offsets.size()
			|| (first && offsets[first] == offsets[first - 1]) || (last && offsets[last] == offsets[last - 1])) {
			return std::nullopt;
		}
		return std::pair{ offsets[first], offsets[last] };
	}

	auto markdown_body_view::source_view() const noexcept -> QPlainTextEdit* { return Source; }
	auto markdown_body_view::minimumSizeHint() const -> QSize { return { 0, 0 }; }

	void markdown_body_view::changeEvent(QEvent* aEvent)
	{
		QWidget::changeEvent(aEvent);
		if (aEvent->type() == QEvent::PaletteChange || aEvent->type() == QEvent::ApplicationPaletteChange
			|| aEvent->type() == QEvent::FontChange || aEvent->type() == QEvent::ApplicationFontChange || aEvent->type() == QEvent::StyleChange) {
			refresh_formats();
			// A <picture> shows the source for the current scheme.
			if (Images->choose_scheme(dark_palette())) {
				Rendered->document()->markContentsDirty(0, Rendered->document()->characterCount());
				dispatch_images();
			}
			height_changed();
		}
	}
	auto markdown_body_view::selected_markdown(const QTextCursor& aCursor) const -> QString
	{
		// Qt serializes objects as U+FFFC. Code's layout placeholder adds
		// no text; its hidden lines already serialize as fenced Markdown.
		auto        markdown = QTextDocumentFragment{ aCursor }.toMarkdown(markdown_features);
		auto* const document = Rendered->document();
		auto        from     = qsizetype{ 0 };
		for (auto position = aCursor.selectionStart(); position < aCursor.selectionEnd(); ++position) {
			if (document->characterAt(position) != QChar::ObjectReplacementCharacter) {
				continue;
			}
			const auto at = markdown.indexOf(QChar::ObjectReplacementCharacter, from);
			if (at < 0) {
				continue;
			}
			auto cursor = QTextCursor{ document };
			cursor.setPosition(position);
			cursor.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
			if (cursor.charFormat().objectType() == detail::markdown_code_block_object) {
				markdown.remove(at, 1);
				from = at;
				continue;
			}
			const auto* slot = Images->slot_at(*document, position);
			if (slot == nullptr) {
				from = at + 1;
				continue;
			}
			const auto text = detail::markdown_image_store::markdown_of(*slot);
			markdown.replace(at, 1, text);
			from = at + text.size();
		}
		return markdown;
	}

	auto markdown_body_view::dark_palette() const -> bool
	{
		return palette().color(QPalette::Active, QPalette::Base).lightness() < 128;
	}

	void markdown_body_view::set_image_dispatch(std::function<void(std::vector<core::markdown_image_reference>)> aDispatch)
	{
		const auto first = !ImageDispatch && aDispatch;
		ImageDispatch    = std::move(aDispatch);
		// A body read before there was anyone to ask holds placeholders; render
		// it again so its images can load. Later bindings change nothing shown.
		if (first && ImagesShown && has_images() && RenderedAvailable) {
			prepare_rendered();
			height_changed();
		}
	}

	auto markdown_body_view::has_images() const -> bool
	{
		return Body.find("![") != std::string::npos || Body.find("<img") != std::string::npos
			|| Body.find("<IMG") != std::string::npos || Body.find("<picture") != std::string::npos;
	}

	void markdown_body_view::set_images_shown(const bool aShown)
	{
		if (ImagesShown == aShown) {
			return;
		}
		ImagesShown = aShown;
		// Without a holder to ask the body shows placeholders either way.
		if (!ImageDispatch || !has_images() || !RenderedAvailable) {
			return;
		}
		// Rendering again asks for the images when they are shown.
		prepare_rendered();
		height_changed();
	}

	auto markdown_body_view::images_shown() const noexcept -> bool
	{
		return ImagesShown;
	}

	void markdown_body_view::request_images()
	{
		dispatch_images();
	}

	void markdown_body_view::dispatch_images()
	{
		if (!ImageDispatch || !ImagesShown || !RenderedAvailable) {
			return;
		}
		auto waiting = Images->waiting();
		if (!waiting.empty()) {
			ImageDispatch(std::move(waiting));
		}
	}

	void markdown_body_view::apply_image(const application::markdown_image_projection& aImage)
	{
		auto*      document = Rendered->document();
		auto*      scroll   = Rendered->verticalScrollBar();
		const auto before   = document->size().height();
		const auto position = detail::markdown_image_position(*document, aImage.Ordinal);
		// An image that grows above what is being read pushes it down; keep it in place.
		const auto above = position && document->documentLayout()->blockBoundingRect(document->findBlock(*position)).bottom() < scroll->value();
		if (!Images->apply(*document, aImage)) {
			return;
		}
		Rendered->reset_links(true);
		const auto grown = document->size().height() - before;
		if (above && grown != 0.0) {
			scroll->setValue(scroll->value() + static_cast<int>(std::lround(grown)));
		}
		height_changed();
		schedule_animation();
	}

	auto markdown_body_view::image_store() const noexcept -> const detail::markdown_image_store*
	{
		return Images;
	}

	void markdown_body_view::set_code_theme(const markdown_code_theme& aTheme)
	{
		CodeTheme = aTheme;
		refresh_formats();
	}

	void markdown_body_view::set_code_syntax_dispatch(std::function<void(std::vector<application::markdown_code_syntax_request>)> aDispatch)
	{
		CodeDispatch = std::move(aDispatch);
		dispatch_code();
	}

	void markdown_body_view::request_code_syntax()
	{
		dispatch_code();
	}

	void markdown_body_view::dispatch_code()
	{
		if (!CodeDispatch || !RenderedAvailable) {
			return;
		}
		if (auto requests = Code->requests(); !requests.empty()) {
			CodeDispatch(std::move(requests));
		}
	}

	void markdown_body_view::set_permalink_repository(std::optional<core::markdown_repository> aRepository)
	{
		if (PermalinkRepository == aRepository) {
			return;
		}
		PermalinkRepository = std::move(aRepository);
		Snippets.clear();
		if (!Body.empty()) {
			prepare_rendered();
			height_changed();
		}
	}

	void markdown_body_view::set_permalink_dispatch(std::function<void(std::vector<application::markdown_blob_snippet_request>)> aDispatch)
	{
		PermalinkDispatch = std::move(aDispatch);
		dispatch_permalinks();
	}

	void markdown_body_view::set_rendered_lead(std::optional<std::pair<std::size_t, std::size_t>> aLead)
	{
		if (RenderedLead == aLead) {
			return;
		}
		RenderedLead = aLead;
		if (!Body.empty()) {
			prepare_rendered();
			height_changed();
		}
	}

	auto markdown_body_view::permalink_snippets_shown() const -> std::size_t
	{
		return SnippetsShown;
	}

	void markdown_body_view::request_permalink_snippets()
	{
		dispatch_permalinks();
	}

	void markdown_body_view::dispatch_permalinks()
	{
		if (!PermalinkDispatch || !RenderedAvailable) {
			return;
		}
		auto requests = std::vector<application::markdown_blob_snippet_request>{ };
		for (const auto& permalink : Standing) {
			const auto held = std::ranges::any_of(Snippets, [&](const held_snippet& aHeld) { return core::markdown_blob_permalink_same_lines(aHeld.Permalink, permalink); });
			if (!held) {
				auto request      = application::markdown_blob_snippet_request{ };
				request.Permalink = permalink;
				requests.push_back(std::move(request));
			}
		}
		if (!requests.empty()) {
			PermalinkDispatch(std::move(requests));
		}
	}

	void markdown_body_view::apply_permalink_snippet(const application::markdown_blob_snippet_publication& aSnippet)
	{
		if (!aSnippet.Lines || aSnippet.Lines->empty() || !PermalinkRepository || !core::markdown_blob_permalink_in_repository(aSnippet.Permalink, *PermalinkRepository)) {
			return;
		}
		const auto shows = std::ranges::any_of(Standing, [&](const core::markdown_blob_permalink& aStanding) { return core::markdown_blob_permalink_same_lines(aStanding, aSnippet.Permalink); });
		const auto held  = std::ranges::any_of(Snippets, [&](const held_snippet& aHeld) { return core::markdown_blob_permalink_same_lines(aHeld.Permalink, aSnippet.Permalink); });
		if (!shows || held) {
			return;
		}
		Snippets.push_back({ .Permalink = aSnippet.Permalink, .Lines = aSnippet.Lines });
		// The box replaces its link where it stands; the reading position stays.
		auto*      scroll = Rendered->verticalScrollBar();
		const auto at     = scroll->value();
		prepare_rendered();
		scroll->setValue(at);
		height_changed();
	}

	void markdown_body_view::apply_code_syntax(const application::markdown_code_syntax_publication& aSpans)
	{
		// Colours only: the layout keeps every line where it was, so the
		// scroll position, selection and height stay as they are.
		if (RenderedAvailable && Code->apply(aSpans)) {
			style_code();
			Rendered->viewport()->update();
		}
	}

	auto markdown_body_view::code_theme() const -> markdown_code_theme
	{
		if (CodeTheme) {
			return *CodeTheme;
		}
		const auto variant = dark_palette() ? core::appearance_variant::dark : core::appearance_variant::light;
		return markdown_code_theme{ .Colors = code_role_colors_of(builtin_appearance_palette(variant)), .Variant = variant };
	}

	void markdown_body_view::style_inline_code_of(QTextDocument& aDocument) const
	{
		Code->style_inline(aDocument, code_theme().Colors);
	}

	void markdown_body_view::style_code()
	{
		const auto theme = code_theme();
		const auto code  = at_text_zoom(CodeFont, *this);
		Code->style(*Rendered->document(), detail::markdown_code_colours_of(theme, palette()), theme.Colors, theme.Variant, font(), code);
		Frames->style(*Code, theme.Colors, font(), code, TabStopDistance * text_zoom_factor(*this));
	}

	void markdown_body_view::set_code_first_line(const std::optional<std::uint32_t> aFirst) { Frames->set_first_line(aFirst); }

	void markdown_body_view::set_code_block_tools(const bool aShown)
	{
		if (CodeTools == aShown) {
			return;
		}
		CodeTools = aShown;
		if (!Body.empty()) {
			prepare_rendered();
			height_changed();
		}
	}

	auto markdown_body_view::code_block_tools() const noexcept -> bool
	{
		return CodeTools;
	}

	void markdown_body_view::set_inline_code_selector(std::string aSelector)
	{
		if (Code->inline_selector() == aSelector) {
			return;
		}
		Code->set_inline_selector(std::move(aSelector));
		if (!Body.empty()) {
			prepare_rendered();
			height_changed();
		}
	}

	void markdown_body_view::set_code_context(std::string aAnchor)
	{
		if (Code->anchor() == aAnchor) {
			return;
		}
		Code->set_anchor(std::move(aAnchor));
		if (!Body.empty()) {
			prepare_rendered();
			height_changed();
		}
	}

	void markdown_body_view::set_suggestions(std::optional<markdown_suggestion_presentation> aSuggestions)
	{
		if (Suggestions == aSuggestions) {
			return;
		}
		Suggestions = std::move(aSuggestions);
		if (!Body.empty()) {
			prepare_rendered();
			height_changed();
		}
	}

	auto markdown_body_view::code_store() const noexcept -> const detail::markdown_code_store*
	{
		return Code.get();
	}

	void markdown_body_view::schedule_animation()
	{
		const auto next = isVisible() ? Images->next_frame_ms() : std::nullopt;
		if (!next) {
			Animation->stop();
			AnimationStarted = 0;
			return;
		}
		if (!Animation->isActive()) {
			if (AnimationStarted == 0) {
				AnimationStarted = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
			}
			Animation->start(static_cast<int>(*next));
		}
	}

	void markdown_body_view::showEvent(QShowEvent* aEvent)
	{
		QWidget::showEvent(aEvent);
		schedule_animation();
	}

	void markdown_body_view::hideEvent(QHideEvent* aEvent)
	{
		QWidget::hideEvent(aEvent);
		schedule_animation();
	}
} // namespace bpr::qt
