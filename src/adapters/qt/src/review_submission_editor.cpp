#include "bpr/qt/review_submission_editor.hpp"

#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/destructive_question.hpp"
#include "bpr/qt/disclosure_button.hpp"
#include "bpr/qt/drawer_parts.hpp"
#include "bpr/qt/keyboard_shortcuts.hpp"
#include "bpr/qt/pending_veil.hpp"
#include "bpr/qt/quiet_tool_button.hpp"
#include "bpr/qt/thread_pick_gestures.hpp"
#include "comment_state_toggle.hpp"
#include "conversation_glyphs.hpp"
#include "waiting_panel.hpp"

#include <QAbstractButton>
#include <QAbstractTextDocumentLayout>
#include <QAccessible>
#include <QAction>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QFocusEvent>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QImage>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPolygonF>
#include <QProgressBar>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpacerItem>
#include <QStyleOptionToolButton>
#include <QStylePainter>
#include <QTextCharFormat>
#include <QTextDocument>
#include <QTextEdit>
#include <QTextLayout>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>

#include <utility>
#include <vector>

namespace bpr::qt {
	namespace {
		/// [[BPR-2180]]. How many comment rows hold the pending comments'
		/// place while they are read.
		constexpr int  pending_placeholder_rows = 3;
		constexpr auto decision_order           = std::array{ core::review_disposition::comment, core::review_disposition::approve, core::review_disposition::request_changes };

		[[nodiscard]] auto decision_index(const core::review_disposition aDisposition) noexcept -> std::size_t
		{
			switch (aDisposition) {
			case core::review_disposition::comment:         return 0U;
			case core::review_disposition::approve:         return 1U;
			case core::review_disposition::request_changes: return 2U;
			}
			return 0U;
		}

		[[nodiscard]] auto text_of(const std::string& aText) -> QString
		{
			return QString::fromUtf8(aText.data(), static_cast<qsizetype>(aText.size()));
		}

		/// [[BPR-1085]]. A 16 px icon drawn in one ink, on the marks' own
		/// geometry (BPR-1083): the round "unknown" state (states are round,
		/// labels square), or the attention dot.
		enum class preflight_icon : std::uint8_t {
			unknown,
			attention,
		};
		[[nodiscard]] auto preflight_pixmap(const preflight_icon aIcon, const QPalette& aPalette, const qreal aRatio, const QColor& aAttention = { }) -> QPixmap
		{
			const auto ratio  = std::max<qreal>(1.0, aRatio);
			const auto pixels = static_cast<int>(std::ceil(feedback_mark_size * ratio));
			auto       image  = QImage{ pixels, pixels, QImage::Format_ARGB32_Premultiplied };
			image.fill(Qt::transparent);
			image.setDevicePixelRatio(ratio);
			{
				auto painter = QPainter{ &image };
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto ink   = aPalette.color(QPalette::WindowText);
				const auto inset = feedback_mark_border / 2.0;
				const auto frame = QRectF{ inset, inset, feedback_mark_size - feedback_mark_border, feedback_mark_size - feedback_mark_border };
				switch (aIcon) {
				case preflight_icon::unknown: {
					painter.setPen(QPen{ ink, feedback_mark_border });
					painter.setBrush(Qt::NoBrush);
					painter.drawEllipse(frame);
					auto font = painter.font();
					font.setPixelSize(10);
					font.setBold(true);
					painter.setFont(font);
					painter.drawText(QRectF{ 0.0, 0.0, feedback_mark_size, feedback_mark_size }, Qt::AlignCenter, QStringLiteral("?"));
					break;
				}
				case preflight_icon::attention: {
					painter.setPen(Qt::NoPen);
					painter.setBrush(aAttention);
					painter.drawEllipse(QRectF{ 4.0, 4.0, 8.0, 8.0 });
					break;
				}
				}
			}
			return QPixmap::fromImage(image);
		}

		/// [[BPR-1085]]. One chip, several marks each with its count (owner,
		/// preflight B). Drawn rather than composed from labels so it stays
		/// one keyboard stop with one accessible name.
		class preflight_chip final : public QToolButton
		{
		public:
			using QToolButton::QToolButton;

			void set_segments(std::vector<std::pair<QPixmap, QString>> aSegments)
			{
				Segments   = std::move(aSegments);
				auto words = QStringList{ };
				for (const auto& [mark, count] : Segments) {
					words.push_back(count);
				}
				setText(words.join(QLatin1Char{ ' ' }));
				updateGeometry();
				update();
			}
			[[nodiscard]] auto sizeHint() const -> QSize override
			{
				const auto metrics = fontMetrics();
				auto       width   = padding * 2 + arrow;
				for (const auto& [mark, count] : Segments) {
					width += (mark.isNull() ? 0 : static_cast<int>(feedback_mark_size) + gap) + metrics.horizontalAdvance(count) + spacing;
				}
				return { width, std::max(static_cast<int>(feedback_mark_size) + 8, metrics.height() + 8) };
			}
			[[nodiscard]] auto minimumSizeHint() const -> QSize override { return sizeHint(); }

		protected:
			void paintEvent(QPaintEvent*) override
			{
				auto painter = QStylePainter{ this };
				auto option  = QStyleOptionToolButton{ };
				initStyleOption(&option);
				option.text.clear();
				option.icon = QIcon{ };
				painter.drawComplexControl(QStyle::CC_ToolButton, option);
				const auto metrics = fontMetrics();
				auto       x       = padding;
				const auto middle  = height() / 2;
				painter.setPen(palette().color(isEnabled() ? QPalette::Active : QPalette::Disabled, QPalette::ButtonText));
				for (const auto& [mark, count] : Segments) {
					const auto side = static_cast<int>(feedback_mark_size);
					if (!mark.isNull()) {
						painter.drawPixmap(QRect{ x, middle - side / 2, side, side }, mark);
						x += side + gap;
					}
					painter.setPen(palette().color(isEnabled() ? QPalette::Active : QPalette::Disabled, mark.isNull() ? QPalette::PlaceholderText : QPalette::ButtonText));
					const auto advance = metrics.horizontalAdvance(count);
					painter.drawText(QRect{ x, 0, advance, height() }, Qt::AlignVCenter | Qt::AlignLeft, count);
					x += advance + spacing;
				}
			}

		private:
			static constexpr int                     padding = 6;
			static constexpr int                     gap     = 3;
			static constexpr int                     spacing = 8;
			static constexpr int                     arrow   = 10;
			std::vector<std::pair<QPixmap, QString>> Segments;
		};

		[[nodiscard]] auto collection_words(const core::feedback_collection aCollection) -> QString
		{
			switch (aCollection) {
			case core::feedback_collection::complete:    return { };
			case core::feedback_collection::partial:     return review_submission_editor::tr("Not every comment was read");
			case core::feedback_collection::stale:       return review_submission_editor::tr("Comments are from an earlier read");
			case core::feedback_collection::unavailable: return review_submission_editor::tr("Comments could not be read");
			}
			return { };
		}

		[[nodiscard]] auto uncertainty_lines(const core::review_preflight& aPreflight) -> QStringList
		{
			const auto& doubt = aPreflight.Uncertain;
			auto        lines = QStringList{ };
			if (const auto words = collection_words(doubt.Collection); !words.isEmpty()) {
				lines.push_back(words);
			}
			if (doubt.ResolutionUnknown > 0U) {
				lines.push_back(review_submission_editor::tr("%n of yours: GitHub didn't say if resolved", nullptr, static_cast<int>(doubt.ResolutionUnknown)));
			}
			if (doubt.Unclassified > 0U) {
				lines.push_back(review_submission_editor::tr("%n of yours: label not readable", nullptr, static_cast<int>(doubt.Unclassified)));
			}
			if (doubt.UnknownAuthor > 0U) {
				lines.push_back(review_submission_editor::tr("%n blocking or unreadable, author unknown", nullptr, static_cast<int>(doubt.UnknownAuthor)));
			}
			return lines;
		}

		[[nodiscard]] auto guidance_line(const core::review_preflight_guidance& aGuidance) -> QString
		{
			return review_submission_editor::tr("%n %1, not marked blocking", nullptr, static_cast<int>(aGuidance.Published + aGuidance.Pending)).arg(feedback_label_text(aGuidance.Label));
		}

		[[nodiscard]] auto decisions_name(const core::review_disposition aDisposition) -> QString
		{
			switch (aDisposition) {
			case core::review_disposition::comment:         return review_submission_editor::tr("Comment");
			case core::review_disposition::approve:         return review_submission_editor::tr("Approve");
			case core::review_disposition::request_changes: return review_submission_editor::tr("Request changes");
			}
			return { };
		}

		[[nodiscard]] auto blend(const QColor& aFrom, const QColor& aTo, const qreal aAmount) -> QColor
		{
			return QColor::fromRgbF(static_cast<float>(aFrom.redF() + (aTo.redF() - aFrom.redF()) * aAmount),
									static_cast<float>(aFrom.greenF() + (aTo.greenF() - aFrom.greenF()) * aAmount),
									static_cast<float>(aFrom.blueF() + (aTo.blueF() - aFrom.blueF()) * aAmount));
		}

		[[nodiscard]] auto luminance(const QColor& aColour) -> double
		{
			const auto channel = [](const double aValue) { return aValue <= 0.03928 ? aValue / 12.92 : std::pow((aValue + 0.055) / 1.055, 2.4); };
			return 0.2126 * channel(aColour.redF()) + 0.7152 * channel(aColour.greenF()) + 0.0722 * channel(aColour.blueF());
		}

		/// [[BPR-1345]] v002. The highlight as ink for words on the text
		/// ground: as it is where it reads (4.5:1), else moved toward the
		/// text's own ink just until it does, so it keeps its hue where it can.
		/// A high-contrast theme's highlight is a fill, not a colour for words.
		/// [[BPR-1590]] v002. The same for any hue: the amber of the lines.
		[[nodiscard]] auto accent_ink(const QPalette& aPalette, const std::optional<QColor>& aHue = std::nullopt) -> QColor
		{
			const auto ground    = aPalette.color(QPalette::Active, QPalette::Base);
			const auto highlight = aHue.value_or(aPalette.color(QPalette::Active, QPalette::Highlight));
			const auto text      = aPalette.color(QPalette::Active, QPalette::Text);
			const auto reads     = [&ground](const QColor& aInk) {
				const auto light = std::max(luminance(ground), luminance(aInk));
				const auto dark  = std::min(luminance(ground), luminance(aInk));
				return (light + 0.05) / (dark + 0.05) >= 4.5;
			};
			for (auto step = 0; step <= 10; ++step) {
				if (const auto ink = blend(highlight, text, step / 10.0); reads(ink)) {
					return ink;
				}
			}
			return text;
		}

		/// [[BPR-1345]] v002. One of the three verdicts that finish a review:
		/// an outlined pill in the drawer's own shape (6 px corners, the
		/// palette's rule for its edge), the highlight's tint under the
		/// pointer and its ring on focus. No verdict is coloured: on this
		/// page colour is not a judgement, and none is nudged.
		class verdict_button final : public QToolButton
		{
		public:
			explicit verdict_button(QWidget* aParent)
				: QToolButton{ aParent }
			{
				setAttribute(Qt::WA_Hover, true);
				setCursor(Qt::PointingHandCursor);
				setFocusPolicy(Qt::StrongFocus);
				setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
				setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
			}

			[[nodiscard]] auto sizeHint() const -> QSize override
			{
				const auto metrics = QFontMetrics{ font() };
				return { metrics.horizontalAdvance(text()) + 32 + (icon().isNull() ? 0 : 20), std::max(30, metrics.height() + 14) };
			}

			[[nodiscard]] auto minimumSizeHint() const -> QSize override
			{
				return sizeHint();
			}

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto        painter = QPainter{ this };
				const auto& colours = palette();
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto box       = QRectF{ rect() }.adjusted(1.0, 1.0, -1.0, -1.0);
				const auto ink       = colours.color(QPalette::Active, QPalette::ButtonText);
				const auto ground    = colours.color(QPalette::Active, QPalette::Base);
				const auto highlight = colours.color(QPalette::Active, QPalette::Highlight);
				const auto hovered   = isEnabled() && (underMouse() || isDown());
				painter.setOpacity(isEnabled() ? 1.0 : 0.45);
				painter.setPen(QPen{ hovered ? highlight : blend(ground, ink, 0.28), 1.0 });
				painter.setBrush(hovered ? blend(ground, highlight, isDown() ? 0.22 : 0.12) : ground);
				painter.drawRoundedRect(box, 6.0, 6.0);
				const auto metrics = QFontMetrics{ font() };
				const auto glyph   = icon().isNull() ? 0 : 20;
				auto       x       = (width() - metrics.horizontalAdvance(text()) - glyph) / 2;
				if (glyph > 0) {
					icon().paint(&painter, QRect{ x, (height() - 16) / 2, 16, 16 });
					x += glyph;
				}
				painter.setPen(ink);
				painter.drawText(QRect{ x, 0, width() - x, height() }, Qt::AlignLeft | Qt::AlignVCenter, text());
				painter.setOpacity(1.0);
				if (hasFocus()) {
					painter.setPen(QPen{ highlight, 2.0 });
					painter.setBrush(Qt::NoBrush);
					painter.drawRoundedRect(box, 6.0, 6.0);
				}
			}
		};

		/// [[BPR-1541]] v002. Check status, the panel's one action: the
		/// highlight's tint and edge, as a verdict is drawn under the pointer.
		class panel_action_button final : public QToolButton
		{
		public:
			explicit panel_action_button(QWidget* aParent)
				: QToolButton{ aParent }
			{
				setAttribute(Qt::WA_Hover, true);
				setCursor(Qt::PointingHandCursor);
				setFocusPolicy(Qt::StrongFocus);
				setToolButtonStyle(Qt::ToolButtonTextOnly);
				setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
			}

			[[nodiscard]] auto sizeHint() const -> QSize override
			{
				const auto metrics = QFontMetrics{ font() };
				return { metrics.horizontalAdvance(text()) + 28, std::max(30, metrics.height() + 14) };
			}

			[[nodiscard]] auto minimumSizeHint() const -> QSize override
			{
				return sizeHint();
			}

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto        painter = QPainter{ this };
				const auto& colours = palette();
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto box       = QRectF{ rect() }.adjusted(1.0, 1.0, -1.0, -1.0);
				const auto ink       = colours.color(QPalette::Active, QPalette::ButtonText);
				const auto ground    = colours.color(QPalette::Active, QPalette::Base);
				const auto highlight = colours.color(QPalette::Active, QPalette::Highlight);
				const auto hovered   = isEnabled() && underMouse();
				painter.setOpacity(isEnabled() ? 1.0 : 0.5);
				painter.setPen(QPen{ highlight, 1.0 });
				painter.setBrush(blend(ground, highlight, isDown() ? 0.34 : hovered ? 0.26
																					: 0.16));
				painter.drawRoundedRect(box, 6.0, 6.0);
				auto medium = font();
				medium.setWeight(QFont::Medium);
				painter.setFont(medium);
				painter.setPen(ink);
				painter.drawText(rect(), Qt::AlignCenter, text());
				painter.setOpacity(1.0);
				if (hasFocus()) {
					painter.setPen(QPen{ highlight, 2.0 });
					painter.setBrush(Qt::NoBrush);
					painter.drawRoundedRect(box, 6.0, 6.0);
				}
			}
		};

		/// [[BPR-1345]] v002. The box the pending comments sit in: the text
		/// ground with a hairline edge, the one boxed thing on the page
		/// besides the summary.
		class pending_box final : public QWidget
		{
		public:
			explicit pending_box(QWidget* aParent)
				: QWidget{ aParent }
			{ }

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto        painter = QPainter{ this };
				const auto& colours = palette();
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto ground = colours.color(QPalette::Active, QPalette::Base);
				painter.setPen(QPen{ blend(ground, colours.color(QPalette::Active, QPalette::Text), 0.16), 1.0 });
				painter.setBrush(ground);
				painter.drawRoundedRect(QRectF{ rect() }.adjusted(0.5, 0.5, -0.5, -0.5), 6.0, 6.0);
			}
		};

		/// [[BPR-1590]] v003. The field the summary is written in: the text
		/// ground with a clear edge, and the window's focus colour round it while
		/// the cursor is in it, so it reads as a field and not as a row.
		class summary_field final : public QWidget
		{
		public:
			explicit summary_field(QWidget* aParent)
				: QWidget{ aParent }
			{
				setObjectName(QStringLiteral("wholeReviewSummaryBox"));
			}

			void watch(QWidget* aEditor)
			{
				Editor = aEditor;
				aEditor->installEventFilter(this);
			}

		protected:
			auto eventFilter(QObject* aWatched, QEvent* aEvent) -> bool override
			{
				if (aWatched == Editor && (aEvent->type() == QEvent::FocusIn || aEvent->type() == QEvent::FocusOut)) {
					update();
				}
				return QWidget::eventFilter(aWatched, aEvent);
			}

			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto        painter = QPainter{ this };
				const auto& colours = palette();
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto ground  = colours.color(QPalette::Active, QPalette::Base);
				const auto focused = Editor != nullptr && Editor->hasFocus();
				const auto edge    = focused ? colours.color(QPalette::Active, QPalette::Highlight) : blend(ground, colours.color(QPalette::Active, QPalette::Text), 0.34);
				painter.setPen(QPen{ edge, focused ? 2.0 : 1.0 });
				painter.setBrush(ground);
				const auto inset = focused ? 1.0 : 0.5;
				painter.drawRoundedRect(QRectF{ rect() }.adjusted(inset, inset, -inset, -inset), 6.0, 6.0);
			}

		private:
			QPointer<QWidget> Editor;
		};

		/// [[BPR-1590]] v002. A hairline between the box's parts.
		class box_rule final : public QWidget
		{
		public:
			explicit box_rule(QWidget* aParent)
				: QWidget{ aParent }
			{
				setFixedHeight(1);
				setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
			}

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto        painter = QPainter{ this };
				const auto& colours = palette();
				painter.fillRect(rect(), blend(colours.color(QPalette::Active, QPalette::Base), colours.color(QPalette::Active, QPalette::Text), 0.12));
			}
		};

		/// [[BPR-1590]] v003. One pending comment on one line, as the chosen
		/// layouts draw it (the owner: "the comments in the mockup are
		/// contained to one line"): the label's mark, the file and its lines in
		/// amber, then the words, cut to the line however long they are; the
		/// whole comment is in the tooltip. Show and its chevron at the end say
		/// the row goes to the comment. It takes Threads' gestures ([[BPR-1582]],
		/// shared in `thread_pick_gestures`): a click selects it, a double click
		/// or Return opens it in Review, with Shift in Discuss, and its menu adds
		/// Show in Threads.
		class pending_row final : public QAbstractButton
		{
		public:
			pending_row(QString aFile, QString aLines, QString aBody, const feedback_mark_theme& aTheme, QWidget* aParent)
				: QAbstractButton{ aParent }
				, File{ std::move(aFile) }
				, Lines{ std::move(aLines) }
				, Theme{ aTheme }
			{
				setObjectName(QStringLiteral("wholeReviewPendingOpen"));
				setAttribute(Qt::WA_Hover, true);
				setCursor(Qt::PointingHandCursor);
				setFocusPolicy(Qt::StrongFocus);
				setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
				Mark = feedback_body_mark_of(aBody.toStdString());
				// One line of words: fenced blocks become "suggests a change",
				// paragraphs run together.
				auto words      = QStringList{ };
				auto fence      = false;
				auto suggestion = false;
				for (const auto& line : aBody.split(QLatin1Char{ '\n' })) {
					const auto trimmed = line.trimmed();
					if (trimmed.startsWith(QStringLiteral("```"))) {
						suggestion = !fence && trimmed.startsWith(QStringLiteral("```suggestion"));
						Suggests   = Suggests || suggestion;
						fence      = !fence;
						continue;
					}
					// [[BPR-2175]]. The suggested lines, for the full form.
					if (fence && suggestion) {
						Suggested.push_back(line);
					}
					if (!fence && !trimmed.isEmpty()) {
						words.push_back(trimmed);
					}
				}
				Words = words.join(QLatin1Char{ ' ' });
				if (Words.isEmpty()) {
					Words = Suggests ? review_submission_editor::tr("suggests a change") : review_submission_editor::tr("(no text yet)");
				}
			}

			void set_repeat(const bool aRepeat)
			{
				Repeat = aRepeat;
				update();
			}

			void set_columns(const int aFile, const int aLines, const QFont& aCode)
			{
				FileColumn  = aFile;
				LinesColumn = aLines;
				Code        = aCode;
				Code.setWeight(QFont::DemiBold);
				update();
			}

			[[nodiscard]] auto file_width() const -> int
			{
				auto bold = font();
				bold.setWeight(QFont::DemiBold);
				return QFontMetrics{ bold }.horizontalAdvance(File) + 2;
			}

			[[nodiscard]] static auto lines_width(const QString& aLines, QFont aCode) -> int
			{
				aCode.setWeight(QFont::DemiBold);
				return QFontMetrics{ aCode }.horizontalAdvance(aLines) + 2;
			}

			/// \brief One line, whatever the comment's length; [[BPR-2175]] in
			/// the full form, the file and lines over the words.
			[[nodiscard]] auto sizeHint() const -> QSize override
			{
				if (Full) {
					return { FileColumn + LinesColumn + 240, heightForWidth(width() > 0 ? width() : 560) };
				}
				return { FileColumn + LinesColumn + 240, std::max(32, QFontMetrics{ font() }.height() + 14) };
			}

			/// \brief [[BPR-2175]] (the owner's option D): each comment's words
			/// in full up to four lines, and a suggestion's lines under them.
			void set_full(const bool aFull)
			{
				if (Full == aFull) {
					return;
				}
				Full        = aFull;
				auto policy = sizePolicy();
				policy.setVerticalPolicy(aFull ? QSizePolicy::Preferred : QSizePolicy::Fixed);
				policy.setHeightForWidth(aFull);
				setSizePolicy(policy);
				updateGeometry();
				update();
			}

			[[nodiscard]] auto full() const noexcept -> bool
			{
				return Full;
			}

			[[nodiscard]] auto hasHeightForWidth() const -> bool override
			{
				return Full;
			}

			[[nodiscard]] auto heightForWidth(const int aWidth) const -> int override
			{
				if (!Full) {
					return sizeHint().height();
				}
				const auto shape = full_shape(aWidth);
				return shape.Height;
			}

			[[nodiscard]] auto minimumSizeHint() const -> QSize override
			{
				// [[BPR-2175]]. The full form's height follows its width; its
				// least is the first line and one line of words.
				if (Full) {
					return { 120, 8 + std::max(20, QFontMetrics{ font() }.height() + 4) + 2 + QFontMetrics{ font() }.lineSpacing() + 10 };
				}
				return { 120, sizeHint().height() };
			}

			/// Where an opening goes.
			std::function<void(core::workbench_thread_destination)> Open;
			/// [[BPR-1719]]. The selection's gestures; the page decides
			/// what each selects. A click with its modifiers, Up or Down with or
			/// without Shift, Select All, Copy, the row taking focus, a menu
			/// about to open on it, and the menu's own items.
			std::function<void(Qt::KeyboardModifiers)> Pick;
			std::function<void(bool, bool)>            Step;
			std::function<void()>                      SelectAll;
			std::function<void()>                      Copy;
			std::function<void()>                      Focused;
			std::function<void()>                      MenuOpening;
			std::function<void(QMenu&)>                ExtendMenu;

			void set_selected(const bool aSelected)
			{
				if (Selected != aSelected) {
					Selected = aSelected;
					update();
				}
			}

			[[nodiscard]] auto selected() const noexcept -> bool
			{
				return Selected;
			}

		protected:
			// A click selects the row and opens nothing; with Shift or Command
			// (Ctrl) it selects more ([[BPR-1719]]).
			void mousePressEvent(QMouseEvent* aEvent) override
			{
				if (aEvent->button() == Qt::LeftButton) {
					setFocus(Qt::MouseFocusReason);
					if (Pick) {
						Pick(aEvent->modifiers());
					}
					update();
				}
				aEvent->accept();
			}

			void focusInEvent(QFocusEvent* aEvent) override
			{
				QAbstractButton::focusInEvent(aEvent);
				if (Focused) {
					Focused();
				}
			}

			// Copy and Select All are the row's while it has the keyboard,
			// ahead of any window shortcut.
			auto event(QEvent* aEvent) -> bool override
			{
				if (aEvent->type() == QEvent::ShortcutOverride) {
					auto* const key = static_cast<QKeyEvent*>(aEvent);
					if (key->matches(QKeySequence::Copy) || key->matches(QKeySequence::SelectAll)) {
						key->accept();
						return true;
					}
				}
				return QAbstractButton::event(aEvent);
			}

			void mouseReleaseEvent(QMouseEvent* aEvent) override
			{
				aEvent->accept();
			}

			void mouseDoubleClickEvent(QMouseEvent* aEvent) override
			{
				if (aEvent->button() == Qt::LeftButton && Open) {
					Open(thread_pick_destination(aEvent->modifiers()));
				}
				aEvent->accept();
			}

			void keyPressEvent(QKeyEvent* aEvent) override
			{
				if (const auto destination = thread_open_key(*aEvent); destination.has_value()) {
					if (Open) {
						Open(*destination);
					}
					return;
				}
				// [[BPR-1719]]. Copy, Select All, Up and Down (with Shift,
				// selecting more), and the menu key or Shift+F10 for the menu.
				if (aEvent->matches(QKeySequence::Copy)) {
					if (Copy) {
						Copy();
					}
					return;
				}
				if (aEvent->matches(QKeySequence::SelectAll)) {
					if (SelectAll) {
						SelectAll();
					}
					return;
				}
				const auto modifiers = aEvent->modifiers() & ~Qt::KeypadModifier;
				if ((aEvent->key() == Qt::Key_Up || aEvent->key() == Qt::Key_Down) && (modifiers == Qt::NoModifier || modifiers == Qt::ShiftModifier) && Step) {
					Step(aEvent->key() == Qt::Key_Down, modifiers == Qt::ShiftModifier);
					return;
				}
				if ((aEvent->key() == Qt::Key_Menu && modifiers == Qt::NoModifier) || (aEvent->key() == Qt::Key_F10 && modifiers == Qt::ShiftModifier)) {
					if (MenuOpening) {
						MenuOpening();
					}
					open_menu(mapToGlobal(QPoint{ gutter, height() }));
					return;
				}
				QAbstractButton::keyPressEvent(aEvent);
			}

			void contextMenuEvent(QContextMenuEvent* aEvent) override
			{
				setFocus(Qt::MouseFocusReason);
				if (MenuOpening) {
					MenuOpening();
				}
				open_menu(aEvent->globalPos());
				aEvent->accept();
			}

			void open_menu(const QPoint& aGlobal)
			{
				const auto row = make_thread_row_menu(this, QStringLiteral("wholeReviewPendingMenu"), QStringLiteral("Pending comment"), QStringLiteral("Open this comment beside its code"),
													  QStringLiteral("Open this comment in Discuss, in its composer"), true);
				const auto go  = [this](const core::workbench_thread_destination aDestination) {
					if (Open) {
						Open(aDestination);
					}
				};
				QObject::connect(row.OpenReview, &QAction::triggered, this, [go] { go(core::workbench_thread_destination::review); });
				QObject::connect(row.OpenDiscuss, &QAction::triggered, this, [go] { go(core::workbench_thread_destination::discuss); });
				QObject::connect(row.ShowThreads, &QAction::triggered, this, [go] { go(core::workbench_thread_destination::threads); });
				if (ExtendMenu) {
					row.Menu->addSeparator();
					ExtendMenu(*row.Menu);
				}
				LastMenu = row.Menu;
				row.Menu->popup(aGlobal);
			}

			/// \brief Where the full form's parts go at a width.
			struct shape final
			{
				int                          Top   = 0;
				int                          Line  = 0;
				int                          Words = 0;
				int                          Room  = 0;
				std::vector<QTextLine>       Lines;
				std::shared_ptr<QTextLayout> Layout;
				bool                         Cut    = false;
				int                          Code   = 0;
				int                          Height = 0;
			};

			[[nodiscard]] auto full_shape(const int aWidth) const -> shape
			{
				auto       made     = shape{ };
				const auto metrics  = QFontMetrics{ font() };
				made.Top            = 8;
				made.Line           = std::max(20, metrics.height() + 4);
				made.Words          = gutter + 16 + spacing;
				made.Room           = std::max(40, aWidth - made.Words - gutter - 16 - 8);
				auto [prefix, rest] = split_words();
				const auto text     = prefix.isEmpty() ? rest : prefix + QLatin1Char{ ' ' } + rest;
				made.Layout         = std::make_shared<QTextLayout>(text, font());
				if (!prefix.isEmpty()) {
					auto bold = QTextCharFormat{ };
					bold.setFontWeight(QFont::DemiBold);
					made.Layout->setFormats({ QTextLayout::FormatRange{ .start = 0, .length = static_cast<int>(prefix.size()), .format = bold } });
				}
				made.Layout->beginLayout();
				auto y = 0.0;
				while (true) {
					auto line = made.Layout->createLine();
					if (!line.isValid()) {
						break;
					}
					line.setLineWidth(made.Room);
					line.setPosition(QPointF{ 0.0, y });
					y += metrics.lineSpacing();
					if (made.Lines.size() == max_lines) {
						made.Cut = true;
						break;
					}
					made.Lines.push_back(line);
				}
				made.Layout->endLayout();
				const auto code = QFontMetrics{ Code }.lineSpacing();
				made.Code       = Suggested.isEmpty() ? 0 : (static_cast<int>(std::min<qsizetype>(Suggested.size(), max_lines)) * code) + 12;
				made.Height     = made.Top + made.Line + 2 + (static_cast<int>(made.Lines.size()) * metrics.lineSpacing()) + (made.Code > 0 ? made.Code + 6 : 0) + 10;
				return made;
			}

			[[nodiscard]] auto split_words() const -> std::pair<QString, QString>
			{
				auto prefix = QString{ };
				auto rest   = Words;
				if (Mark.Label) {
					const auto colon = Words.indexOf(QLatin1Char{ ':' });
					if (colon > 0) {
						prefix = Words.left(colon + 1);
						rest   = Words.mid(colon + 1);
					}
				}
				return { prefix, rest.trimmed() };
			}

			void paint_full(QPainter& aPainter, const QColor& aInk, const QColor& aFaint, const bool aHovered)
			{
				const auto& colours = palette();
				const auto  made    = full_shape(width());
				const auto  middle  = made.Top + (made.Line / 2);
				auto        x       = gutter;
				if (Mark.Label) {
					paint_feedback_mark(aPainter, QRectF{ static_cast<qreal>(x), middle - 8.0, 16.0, 16.0 }, *Mark.Label, Mark.Emphasis, feedback_mark_colours_for(Theme, *Mark.Label, colours));
				} else {
					aPainter.drawPixmap(QPointF{ static_cast<qreal>(x), middle - 8.0 }, feedback_plain_mark_pixmap(colours, devicePixelRatioF()));
				}
				x += 16 + spacing;
				auto bold = font();
				bold.setWeight(QFont::DemiBold);
				aPainter.setFont(bold);
				aPainter.setPen(Repeat ? aFaint : aInk);
				const auto fileWidth = std::min(FileColumn, QFontMetrics{ bold }.horizontalAdvance(File) + 2);
				aPainter.drawText(QRect{ x, made.Top, FileColumn, made.Line }, Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics{ bold }.elidedText(File, Qt::ElideMiddle, FileColumn));
				x += std::max(fileWidth, FileColumn) + spacing;
				aPainter.setFont(Code);
				aPainter.setPen(accent_ink(colours, drawer_card_colours{ }.Reading));
				aPainter.drawText(QRect{ x, made.Top, LinesColumn, made.Line }, Qt::AlignLeft | Qt::AlignVCenter, Lines);
				{
					auto       chevron = QPainterPath{ };
					const auto cx      = static_cast<qreal>(width() - gutter - 4);
					chevron.moveTo(cx - 3.0, middle - 4.0);
					chevron.lineTo(cx + 1.0, middle);
					chevron.lineTo(cx - 3.0, middle + 4.0);
					aPainter.setBrush(Qt::NoBrush);
					aPainter.setPen(QPen{ aHovered ? accent_ink(colours) : aFaint, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin });
					aPainter.drawPath(chevron);
				}
				// The words, up to four lines; the fourth ends in an ellipsis
				// when there is more.
				aPainter.setPen(aInk);
				aPainter.setFont(font());
				const auto origin  = QPointF{ static_cast<qreal>(made.Words), static_cast<qreal>(made.Top + made.Line + 2) };
				const auto metrics = QFontMetrics{ font() };
				for (std::size_t index = 0U; index < made.Lines.size(); ++index) {
					const auto& line = made.Lines[index];
					if (made.Cut && index + 1U == made.Lines.size()) {
						const auto text = made.Layout->text().mid(line.textStart());
						aPainter.drawText(QRectF{ origin.x(), origin.y() + line.y(), static_cast<qreal>(made.Room), static_cast<qreal>(metrics.lineSpacing()) }, Qt::AlignLeft | Qt::AlignVCenter,
										  metrics.elidedText(text, Qt::ElideRight, made.Room));
						continue;
					}
					line.draw(&aPainter, origin);
				}
				// A suggestion's lines, in the code font on a quiet ground.
				if (made.Code > 0) {
					const auto top  = static_cast<int>(origin.y()) + (static_cast<int>(made.Lines.size()) * metrics.lineSpacing()) + 6;
					const auto area = QRectF{ static_cast<qreal>(made.Words), static_cast<qreal>(top), static_cast<qreal>(made.Room), static_cast<qreal>(made.Code) };
					aPainter.setPen(Qt::NoPen);
					aPainter.setBrush(blend(colours.color(QPalette::Active, QPalette::Base), aInk, 0.06));
					aPainter.drawRoundedRect(area, 4.0, 4.0);
					auto code = Code;
					code.setWeight(QFont::Normal);
					aPainter.setFont(code);
					aPainter.setPen(aInk);
					const auto codeMetrics = QFontMetrics{ code };
					auto       y           = top + 6;
					for (qsizetype index = 0; index < Suggested.size() && index < static_cast<qsizetype>(max_lines); ++index) {
						aPainter.drawText(QRect{ made.Words + 12, y, made.Room - 24, codeMetrics.lineSpacing() }, Qt::AlignLeft | Qt::AlignVCenter,
										  codeMetrics.elidedText(Suggested[index], Qt::ElideRight, made.Room - 24));
						y += codeMetrics.lineSpacing();
					}
				}
			}

			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto        painter = QPainter{ this };
				const auto& colours = palette();
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto ground    = colours.color(QPalette::Active, QPalette::Base);
				const auto ink       = colours.color(QPalette::Active, QPalette::Text);
				const auto faint     = colours.color(QPalette::Active, QPalette::PlaceholderText);
				const auto highlight = colours.color(QPalette::Active, QPalette::Highlight);
				const auto box       = QRectF{ rect() }.adjusted(1.0, 1.0, -1.0, -1.0);
				const auto hovered   = underMouse() || isDown() || hasFocus();
				if (Selected) {
					// [[BPR-1719]]. Selected: a firmer wash than the
					// pointer's and a bar at the leading edge, so a selection
					// reads apart from the focus ring and in either theme.
					painter.setPen(Qt::NoPen);
					painter.setBrush(blend(ground, highlight, hovered ? 0.26 : 0.20));
					painter.drawRoundedRect(box, 4.0, 4.0);
					painter.setBrush(highlight);
					painter.drawRoundedRect(QRectF{ box.left() + 1.0, box.top() + 5.0, 3.0, box.height() - 10.0 }, 1.5, 1.5);
				} else if (hovered) {
					painter.setPen(Qt::NoPen);
					painter.setBrush(blend(ground, highlight, isDown() ? 0.18 : 0.08));
					painter.drawRoundedRect(box, 4.0, 4.0);
				}
				if (Full) {
					paint_full(painter, ink, faint, hovered);
					if (hasFocus()) {
						painter.setPen(QPen{ highlight, 2.0 });
						painter.setBrush(Qt::NoBrush);
						painter.drawRoundedRect(box, 4.0, 4.0);
					}
					return;
				}
				const auto metrics = QFontMetrics{ font() };
				const auto middle  = height() / 2;
				auto       x       = gutter;
				// The label's mark, or the plain one.
				if (Mark.Label) {
					paint_feedback_mark(painter, QRectF{ static_cast<qreal>(x), middle - 8.0, 16.0, 16.0 }, *Mark.Label, Mark.Emphasis, feedback_mark_colours_for(Theme, *Mark.Label, colours));
				} else {
					painter.drawPixmap(QPointF{ static_cast<qreal>(x), middle - 8.0 }, feedback_plain_mark_pixmap(colours, devicePixelRatioF()));
				}
				x += 16 + spacing;
				// The file, then its lines in amber in the code font.
				auto bold = font();
				bold.setWeight(QFont::DemiBold);
				painter.setFont(bold);
				painter.setPen(Repeat ? faint : ink);
				painter.drawText(QRect{ x, 0, FileColumn, height() }, Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics{ bold }.elidedText(File, Qt::ElideMiddle, FileColumn));
				x += FileColumn + spacing;
				painter.setFont(Code);
				painter.setPen(accent_ink(colours, drawer_card_colours{ }.Reading));
				painter.drawText(QRect{ x, 0, LinesColumn, height() }, Qt::AlignLeft | Qt::AlignVCenter, Lines);
				x += LinesColumn + spacing;
				// The chevron at the end, stronger while the row is under the
				// pointer or the keyboard; no words (owner, compose-sheet v003).
				painter.setFont(font());
				{
					auto       chevron = QPainterPath{ };
					const auto cx      = static_cast<qreal>(width() - gutter - 4);
					chevron.moveTo(cx - 3.0, middle - 4.0);
					chevron.lineTo(cx + 1.0, middle);
					chevron.lineTo(cx - 3.0, middle + 4.0);
					painter.setBrush(Qt::NoBrush);
					painter.setPen(QPen{ hovered ? accent_ink(colours) : faint, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin });
					painter.drawPath(chevron);
				}
				// The words: the label's header in bold, then the rest, cut to
				// the one line at the chevron.
				const auto room   = std::max(0, width() - gutter - 16 - 8 - x);
				auto       prefix = QString{ };
				auto       rest   = Words;
				if (Mark.Label) {
					const auto colon = Words.indexOf(QLatin1Char{ ':' });
					if (colon > 0) {
						prefix = Words.left(colon + 1);
						rest   = Words.mid(colon + 1);
					}
				}
				rest = rest.trimmed();
				painter.setFont(bold);
				painter.setPen(ink);
				// Whole while it fits: the label is never cut for the words.
				const auto prefixWidth = prefix.isEmpty() ? 0 : std::min(room, QFontMetrics{ bold }.horizontalAdvance(prefix) + 2);
				painter.drawText(QRect{ x, 0, prefixWidth, height() }, Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics{ bold }.elidedText(prefix, Qt::ElideRight, prefixWidth));
				painter.setFont(font());
				const auto gap      = prefix.isEmpty() ? 0 : metrics.horizontalAdvance(QLatin1Char{ ' ' });
				const auto restRoom = std::max(0, room - prefixWidth - gap);
				painter.drawText(QRect{ x + prefixWidth + gap, 0, restRoom, height() }, Qt::AlignLeft | Qt::AlignVCenter, metrics.elidedText(rest, Qt::ElideRight, restRoom));
				if (hasFocus()) {
					painter.setPen(QPen{ highlight, 2.0 });
					painter.setBrush(Qt::NoBrush);
					painter.drawRoundedRect(box, 4.0, 4.0);
				}
			}

		private:
			static constexpr int         gutter    = 10;
			static constexpr int         spacing   = 12;
			static constexpr std::size_t max_lines = 4U;
			QStringList                  Suggested;
			bool                         Full = false;
			QString                      File;
			QString                      Lines;
			QString                      Words;
			feedback_body_mark           Mark;
			feedback_mark_theme          Theme;
			QFont                        Code;
			int                          FileColumn  = 0;
			int                          LinesColumn = 0;
			bool                         Suggests    = false;
			bool                         Repeat      = false;
			bool                         Selected    = false;

		public:
			/// The last menu opened, while it is open (for courses).
			QPointer<QMenu> LastMenu;
		};

	} // namespace

	auto review_preflight_summary(const std::optional<core::review_preflight>& aPreflight) -> QString
	{
		if (!aPreflight) {
			return review_submission_editor::tr("Your feedback on this revision has not been read: unknown, not none.");
		}
		auto lines = QStringList{ review_submission_editor::tr("Yours on GitHub: %n open blocking", nullptr, static_cast<int>(aPreflight->Blockers.size())) };
		if (!aPreflight->Pending.empty()) {
			lines.push_back(review_submission_editor::tr("Yours, not sent: %n blocking", nullptr, static_cast<int>(aPreflight->Pending.size())));
		}
		for (const auto& guidance : aPreflight->Guidance) {
			lines.push_back(guidance_line(guidance));
		}
		lines.append(uncertainty_lines(*aPreflight));
		if (aPreflight->Others > 0U) {
			lines.push_back(review_submission_editor::tr("Others: %n open blocking (not yours)", nullptr, static_cast<int>(aPreflight->Others)));
		}
		return lines.join(QLatin1Char{ '\n' });
	}

	auto review_comments_copy_text(const std::span<const core::review_submission_comment> aComments) -> QString
	{
		// [[BPR-1719]]. Plain text to keep or paste: where, then the
		// comment as written, whole.
		auto blocks = QStringList{ };
		for (const auto& comment : aComments) {
			auto header = text_of(comment.Path) + QLatin1Char{ ':' };
			if (comment.StartLine && *comment.StartLine != comment.Line) {
				header += QStringLiteral("%1-%2").arg(*comment.StartLine + 1U).arg(comment.Line + 1U);
			} else {
				header += QString::number(comment.Line + 1U);
			}
			if (comment.Side == core::diff_side::left) {
				header += QStringLiteral(" (LEFT)");
			}
			// [[BPR-2457]]. Posted on the file, linking that line.
			if (comment.FileSubject) {
				header += QStringLiteral(" (file)");
			}
			auto body = text_of(comment.Body);
			while (body.endsWith(QLatin1Char{ '\n' }) || body.endsWith(QLatin1Char{ '\r' })) {
				body.chop(1);
			}
			blocks.push_back(body.isEmpty() ? header : header + QLatin1Char{ '\n' } + body);
		}
		return blocks.join(QStringLiteral("\n\n"));
	}

	auto review_submission_unknown_text(const core::review_submission_unknown_notice& aNotice) -> QString
	{
		// [[BPR-1541]]. What happened, then what to do, in a reviewer's words.
		// Only the counts the notice carries; never a host, repository,
		// account, path or comment.
		using reason        = core::review_submission_unknown_reason;
		const auto comments = [](const std::uint16_t aCount) {
			return aCount == 1U ? review_submission_editor::tr("1 comment") : review_submission_editor::tr("%1 comments").arg(aCount);
		};
		switch (aNotice.Reason) {
		case reason::review_not_listed:
			return review_submission_editor::tr("GitHub hasn't listed this review yet. Check status again in a moment.");
		case reason::several_reviews_listed:
			return review_submission_editor::tr("GitHub lists more than one matching review from you, so this one can't be picked out. Look at the pull request on GitHub.");
		case reason::review_list_unreadable:
			return review_submission_editor::tr("GitHub's list of reviews couldn't be read. Check status again; if this repeats, look at the pull request on GitHub.");
		case reason::review_list_too_large:
			return review_submission_editor::tr("This pull request's list of reviews is too large to read here. Look at the pull request on GitHub.");
		case reason::review_list_paged:
			return review_submission_editor::tr("This pull request has more than 100 reviews, more than can be read here. Look at the pull request on GitHub.");
		case reason::comment_page_unreadable:
			return review_submission_editor::tr("A page of this pull request's comments couldn't be read. Check status again; if this repeats, look at the pull request on GitHub.");
		case reason::comment_page_too_large:
			return review_submission_editor::tr("A page of this pull request's comments is too large to read here. Look at the pull request on GitHub.");
		case reason::comment_page_link_refused:
			return review_submission_editor::tr("GitHub pointed to a next page of comments that isn't this pull request's, so it wasn't read. Look at the pull request on GitHub.");
		case reason::comment_collection_too_long:
			return review_submission_editor::tr("This pull request has more than 1,000 comments, more than can be read here. Look at the pull request on GitHub.");
		case reason::comments_mismatch:
			if (aNotice.Count == core::review_submission_unknown_count::matched_of_carried) {
				return review_submission_editor::tr("A new review from you was found, but only %1 of %2 matched. Look at it on GitHub before submitting anything.").arg(aNotice.Value).arg(comments(aNotice.Of));
			}
			if (aNotice.Count == core::review_submission_unknown_count::held_of_carried) {
				return review_submission_editor::tr("A new review from you was found, but it holds %1 and this one has %2. Look at it on GitHub before submitting anything.").arg(comments(aNotice.Value), comments(aNotice.Of));
			}
			return review_submission_editor::tr("A new review from you was found, but its comments don't match this one. Look at it on GitHub before submitting anything.");
		case reason::comment_moved_without_original_position:
			return review_submission_editor::tr("A comment moved after a new commit, and GitHub doesn't say where it was written. Look at the review on GitHub.");
		case reason::http_status:
			if (aNotice.StatusClass == 5U) {
				return review_submission_editor::tr("GitHub had a server error. Check status again in a few minutes.");
			}
			if (aNotice.StatusClass == 4U) {
				return review_submission_editor::tr("GitHub refused to show this pull request's reviews. Make sure you can still open it, then check status again.");
			}
			return review_submission_editor::tr("GitHub answered with an error. Check status again.");
		case reason::rate_limited:
			return review_submission_editor::tr("GitHub's rate limit for your account was reached. Check status again later.");
		case reason::timeout:
			return review_submission_editor::tr("GitHub took too long to answer. Check status again.");
		case reason::network:
			return review_submission_editor::tr("GitHub couldn't be reached. Check your connection, then check status again.");
		case reason::account_mismatch:
			return review_submission_editor::tr("The account signed in now isn't the one that submitted this review. Sign in with that account, then check status.");
		case reason::pull_request_mismatch:
			return review_submission_editor::tr("This pull request no longer matches the one the review was sent to. Look at the pull request on GitHub.");
		case reason::connection_unavailable:
			return review_submission_editor::tr("There's no connection to GitHub for this account right now. Sign in again, then check status.");
		case reason::local_record_unavailable:
			return review_submission_editor::tr("This computer's record of the submission couldn't be read. Look at the pull request on GitHub.");
		case reason::cancelled:
			return review_submission_editor::tr("The check stopped before it finished. Check status again.");
		}
		return { };
	}

	review_submission_editor::review_submission_editor(review_submission_editor_dispatch aDispatch, QWidget* aParent)
		: QWidget{ aParent }
		, Dispatch{ std::move(aDispatch) }
	{
		// [[BPR-1345]] v002. Finish your review, made calm (owner,
		// discard-review v001: "Make this page beautiful, and remove some of
		// this duplicate text and reduce the wall of text feel."): the title,
		// the pending comments in one box, the summary, and the three
		// verdicts that submit it; what is published is said once; the host,
		// head and account wait behind a disclosure. One column, no wider
		// than a comfortable line, left aligned on the page.
		setObjectName(QStringLiteral("wholeReviewEditor"));
		setMaximumWidth(760);
		auto* layout = new QVBoxLayout{ this };
		layout->setContentsMargins(0, 0, 0, 0);
		layout->setSpacing(10);
		Title = new QLabel{ tr("Compose review"), this };
		Title->setObjectName(QStringLiteral("wholeReviewTitle"));
		auto titleFont = Title->font();
		titleFont.setPointSizeF(titleFont.pointSizeF() * 1.3);
		titleFont.setWeight(QFont::DemiBold);
		Title->setFont(titleFont);
		layout->addWidget(Title);
		// [[BPR-1541]] v002. A review awaiting GitHub's confirmation is the
		// page's news, so it is said first, in one calm panel: the mark and a
		// plain title, why, what is safe, and the one thing to do. The draft
		// below is only context while it waits.
		auto* const panel = new waiting_frame{ this };
		Waiting           = panel;
		Waiting->setObjectName(QStringLiteral("wholeReviewWaiting"));
		auto* const panelRow = new QHBoxLayout{ Waiting };
		panelRow->setContentsMargins(15, 12, 14, 13);
		panelRow->setSpacing(10);
		WaitingMark = new QLabel{ Waiting };
		WaitingMark->setObjectName(QStringLiteral("wholeReviewWaitingMark"));
		WaitingMark->setFixedSize(18, 18);
		WaitingMark->setAccessibleName(tr("Status unknown"));
		panelRow->addWidget(WaitingMark, 0, Qt::AlignTop);
		auto* const panelText = new QVBoxLayout;
		panelText->setContentsMargins(0, 0, 0, 0);
		panelText->setSpacing(4);
		WaitingTitle = new QLabel{ Waiting };
		WaitingTitle->setObjectName(QStringLiteral("wholeReviewWaitingTitle"));
		WaitingTitle->setTextFormat(Qt::PlainText);
		WaitingTitle->setWordWrap(true);
		auto waitingFont = WaitingTitle->font();
		waitingFont.setWeight(QFont::DemiBold);
		waitingFont.setPointSizeF(waitingFont.pointSizeF() * 1.08);
		WaitingTitle->setFont(waitingFont);
		WaitingTitle->setMinimumWidth(0);
		WaitingTitle->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
		panelText->addWidget(WaitingTitle);
		const auto words = [this](const QString& aName) {
			auto* const label = new QLabel{ Waiting };
			label->setObjectName(aName);
			label->setTextFormat(Qt::PlainText);
			label->setWordWrap(true);
			label->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
			label->setMinimumWidth(0);
			label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
			return label;
		};
		// [[BPR-1541]]. Why the review is still unknown, the panel's body.
		UnknownReason = words(QStringLiteral("wholeReviewUnknownReason"));
		UnknownReason->setAccessibleName(tr("Why the review status is unknown"));
		UnknownReason->setVisible(false);
		panelText->addWidget(UnknownReason);
		WaitingFallback = words(QStringLiteral("wholeReviewWaitingFallback"));
		panelText->addWidget(WaitingFallback);
		WaitingAssure = words(QStringLiteral("wholeReviewWaitingAssurance"));
		WaitingAssure->setText(tr("Nothing will be sent twice. Your review may already be on GitHub."));
		panelText->addWidget(WaitingAssure);
		// [[RFC-BPR-0105]]. While the review is being sent, one thin running
		// line under the words: it moves only while something is happening.
		auto* const sending = new QProgressBar{ Waiting };
		sending->setObjectName(QStringLiteral("wholeReviewSending"));
		sending->setRange(0, 0);
		sending->setTextVisible(false);
		sending->setFixedHeight(3);
		sending->setAccessibleName(tr("Sending"));
		sending->hide();
		Sending = sending;
		panelText->addWidget(Sending);
		panelText->addSpacing(6);
		panelRow->addLayout(panelText, 1);
		Waiting->hide();
		layout->addWidget(Waiting);
		// [[BPR-1590]] v002. The pull request this review is for, in a quiet
		// line under the title, as the chosen layouts draw it.
		Context = new QLabel{ this };
		Context->setObjectName(QStringLiteral("wholeReviewContext"));
		Context->setTextFormat(Qt::PlainText);
		Context->setForegroundRole(QPalette::PlaceholderText);
		Context->setWordWrap(true);
		Context->setMinimumWidth(0);
		Context->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
		Context->hide();
		layout->insertWidget(layout->indexOf(Title) + 1, Context);
		DraftState = new QLabel{ this };
		DraftState->setObjectName(QStringLiteral("wholeReviewDraftState"));
		DraftState->setWordWrap(true);
		DraftState->setTextFormat(Qt::PlainText);
		layout->addWidget(DraftState);
		// [[BPR-2175]] (the owner's option D). The comments and the summary
		// with its verdicts stand in two columns in the lightbox, the
		// comments on the left and the summary and the actions on the right;
		// elsewhere one column in today's order.
		Columns = new QBoxLayout{ QBoxLayout::TopToBottom };
		Columns->setSpacing(10);
		LeftColumn = new QVBoxLayout{ };
		LeftColumn->setSpacing(10);
		RightColumn = new QVBoxLayout{ };
		RightColumn->setSpacing(10);
		Columns->addLayout(LeftColumn);
		Columns->addLayout(RightColumn, 1);
		layout->addLayout(Columns, 1);
		// [[BPR-1590]] v002. One box, as the chosen layouts draw it: its
		// heading (how many comments, and my blocking feedback's chip at its
		// end), the pending comments, then the summary beneath them.
		auto* const whole = new pending_box{ this };
		whole->setObjectName(QStringLiteral("wholeReviewBox"));
		auto* const inside = new QVBoxLayout{ whole };
		inside->setContentsMargins(1, 1, 1, 1);
		inside->setSpacing(0);
		Heading = new QWidget{ whole };
		Heading->setObjectName(QStringLiteral("wholeReviewHeading"));
		auto* const heading = new QHBoxLayout{ Heading };
		heading->setContentsMargins(14, 8, 10, 8);
		heading->setSpacing(8);
		Carries = new QLabel{ Heading };
		Carries->setObjectName(QStringLiteral("wholeReviewCarries"));
		Carries->setTextFormat(Qt::PlainText);
		auto headingFont = Carries->font();
		headingFont.setWeight(QFont::DemiBold);
		Carries->setFont(headingFont);
		Carries->hide();
		heading->addWidget(Carries);
		heading->addStretch();
		Preflight = new preflight_chip{ Heading };
		Preflight->setObjectName(QStringLiteral("wholeReviewPreflight"));
		Preflight->setFocusPolicy(Qt::StrongFocus);
		Preflight->setAccessibleName(tr("Your blocking feedback"));
		Preflight->setPopupMode(QToolButton::InstantPopup);
		PreflightMenu = new QMenu{ Preflight };
		PreflightMenu->setObjectName(QStringLiteral("wholeReviewPreflightMenu"));
		PreflightMenu->setToolTipsVisible(true);
		Preflight->setMenu(PreflightMenu);
		heading->addWidget(Preflight);
		inside->addWidget(Heading);
		HeadingRule = new box_rule{ whole };
		inside->addWidget(HeadingRule);
		// [[BPR-1345]]. The comments the review carries, each where it is and
		// what it says; v002: each goes to its comment, and can be deleted.
		Pending = new QWidget{ whole };
		Pending->setObjectName(QStringLiteral("wholeReviewPending"));
		Pending->setAccessibleName(tr("Pending in this review"));
		PendingRows = new QVBoxLayout{ Pending };
		PendingRows->setContentsMargins(4, 2, 4, 2);
		PendingRows->setSpacing(0);
		Pending->hide();
		inside->addWidget(Pending);
		// [[BPR-2180]]. While the pending comments are read, their place holds
		// comment rows under the heading, which already says they are loading.
		{
			// The veil takes its ground from the place it covers: the box's.
			Pending->setBackgroundRole(QPalette::Base);
			auto* const veil = new pending_veil{ *Pending, pending_shape::rows, tr("Pending comments") };
			veil->setObjectName(QStringLiteral("wholeReviewPendingVeil"));
			veil->set_words_beside(true);
			veil->set_announces(false);
			veil->set_placeholder_count(pending_placeholder_rows);
		}
		// [[BPR-2094]]. My drafts the review does not carry: a heading that
		// counts them, with Add all, then each with its file and lines and
		// its own Add. The owner: "finish review should note draft comments
		// that haven't been added to the review."
		OutsideRule = new box_rule{ whole };
		OutsideRule->hide();
		inside->addWidget(OutsideRule);
		Outside = new QWidget{ whole };
		Outside->setObjectName(QStringLiteral("wholeReviewOutside"));
		Outside->setAccessibleName(tr("Drafts not in this review"));
		auto* const outside = new QVBoxLayout{ Outside };
		outside->setContentsMargins(0, 0, 0, 2);
		outside->setSpacing(0);
		auto* const outsideHeading = new QWidget{ Outside };
		auto* const outsideTop     = new QHBoxLayout{ outsideHeading };
		outsideTop->setContentsMargins(14, 8, 10, 4);
		outsideTop->setSpacing(8);
		OutsideHeading = new QLabel{ outsideHeading };
		OutsideHeading->setObjectName(QStringLiteral("wholeReviewOutsideHeading"));
		OutsideHeading->setTextFormat(Qt::PlainText);
		OutsideHeading->setFont(headingFont);
		outsideTop->addWidget(OutsideHeading);
		outsideTop->addStretch();
		auto* const addAll = new quiet_tool_button{ outsideHeading };
		addAll->setObjectName(QStringLiteral("wholeReviewOutsideAddAll"));
		addAll->setToolButtonStyle(Qt::ToolButtonTextOnly);
		addAll->setFocusPolicy(Qt::StrongFocus);
		addAll->setText(tr("Add all"));
		OutsideAddAll = addAll;
		connect(addAll, &QToolButton::clicked, this, [this] {
			auto ids = std::vector<core::review_draft_id>{ };
			for (const auto& draft : OutsideListed) {
				if (draft.Addable) {
					ids.push_back(draft.Id);
				}
			}
			if (OutsideAdd && !ids.empty()) {
				OutsideAdd(std::move(ids));
			}
		});
		outsideTop->addWidget(addAll);
		outside->addWidget(outsideHeading);
		OutsideRows = new QVBoxLayout{ };
		OutsideRows->setContentsMargins(4, 0, 4, 0);
		OutsideRows->setSpacing(0);
		outside->addLayout(OutsideRows);
		Outside->hide();
		inside->addWidget(Outside);
		// RFC-BPR-0127 ([[BPR-2159]]). My Local comments are never in this
		// review: one quiet line says how many stay on this computer, with
		// Show, which lists them in Threads.
		LocalLine = new QWidget{ whole };
		LocalLine->setObjectName(QStringLiteral("wholeReviewLocalLine"));
		auto* const localRow = new QHBoxLayout{ LocalLine };
		localRow->setContentsMargins(14, 4, 10, 6);
		localRow->setSpacing(8);
		LocalLabel = new QLabel{ LocalLine };
		LocalLabel->setObjectName(QStringLiteral("wholeReviewLocalWords"));
		LocalLabel->setTextFormat(Qt::PlainText);
		LocalLabel->setForegroundRole(QPalette::PlaceholderText);
		localRow->addWidget(LocalLabel, 1);
		auto* const show = new quiet_tool_button{ LocalLine };
		show->setObjectName(QStringLiteral("wholeReviewLocalShow"));
		show->setToolButtonStyle(Qt::ToolButtonTextOnly);
		show->setFocusPolicy(Qt::StrongFocus);
		show->setText(tr("Show"));
		show->setToolTip(tr("List your local comments in Threads"));
		LocalShowButton = show;
		connect(show, &QToolButton::clicked, this, [this] {
			if (LocalShow) {
				LocalShow();
			}
		});
		localRow->addWidget(show, 0, Qt::AlignVCenter);
		LocalLine->hide();
		inside->addWidget(LocalLine);
		SummaryRule = new box_rule{ whole };
		SummaryRule->hide();
		inside->addWidget(SummaryRule);
		LeftColumn->addWidget(whole);
		LeftSpace = new QSpacerItem{ 0, 0, QSizePolicy::Minimum, QSizePolicy::Fixed };
		LeftColumn->addItem(LeftSpace);
		// [[BPR-1590]] v003. The summary is its own section, never read as the
		// last comment (the owner: "At first I thought I was reading or
		// editing the last comment"): space, a heading, and a bordered field
		// to write in, where the comments above are read-only rows.
		SummaryHeading = new QLabel{ tr("Review summary"), this };
		SummaryHeading->setObjectName(QStringLiteral("wholeReviewSummaryHeading"));
		SummaryHeading->setTextFormat(Qt::PlainText);
		SummaryHeading->setFont(headingFont);
		RightColumn->addWidget(SummaryHeading);
		auto* const summaryBox = new summary_field{ this };
		summaryBox->setObjectName(QStringLiteral("wholeReviewSummaryBox"));
		auto* const summaryRows = new QVBoxLayout{ summaryBox };
		summaryRows->setContentsMargins(8, 6, 8, 6);
		Body = new QPlainTextEdit{ summaryBox };
		Body->setObjectName(QStringLiteral("wholeReviewSummary"));
		Body->setAccessibleName(tr("Review summary"));
		Body->setPlaceholderText(tr("Write a review summary…"));
		Body->setTabChangesFocus(true);
		Body->setFrameShape(QFrame::NoFrame);
		Body->viewport()->setAutoFillBackground(false);
		// Room for a paragraph or two; the page, not the field, takes what is
		// left, so an empty summary is not a wall.
		Body->setMinimumHeight(120);
		// [[BPR-1590]] v002. The field is as tall as what is written, from
		// 120 pixels up to 320, then it scrolls: no empty wall under a short
		// summary, as the chosen layouts draw it.
		Body->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
		const auto fit = [this] {
			const auto lines  = static_cast<int>(std::ceil(Body->document()->size().height()));
			const auto height = (lines * Body->fontMetrics().lineSpacing()) + static_cast<int>(2.0 * Body->document()->documentMargin()) + (2 * Body->frameWidth()) + 8;
			Body->setFixedHeight(std::clamp(height, 120, 320));
		};
		connect(Body->document()->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged, this, fit);
		Body->setFixedHeight(120);
		summaryRows->addWidget(Body);
		static_cast<summary_field*>(summaryBox)->watch(Body);
		RightColumn->addWidget(summaryBox);
		RevealHint = new QLabel{ tr("Double-click a comment to open it in Review; Shift+double-click opens it in Discuss."), this };
		RevealHint->setObjectName(QStringLiteral("wholeReviewRevealHint"));
		RevealHint->setTextFormat(Qt::PlainText);
		RevealHint->setForegroundRole(QPalette::PlaceholderText);
		RevealHint->setWordWrap(true);
		RevealHint->setMinimumWidth(0);
		RevealHint->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
		RevealHint->hide();
		RightColumn->addWidget(RevealHint);
		// [[BPR-2217]]. Where my approval stands, said once, above the
		// verdicts it bears on.
		FollowupNote = new QLabel{ this };
		FollowupNote->setObjectName(QStringLiteral("wholeReviewFollowup"));
		FollowupNote->setTextFormat(Qt::PlainText);
		FollowupNote->setWordWrap(true);
		FollowupNote->setMinimumWidth(0);
		FollowupNote->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
		FollowupNote->hide();
		RightColumn->addWidget(FollowupNote);
		// The three verdicts, and Discard at the far end, quiet.
		auto* decision = new QHBoxLayout;
		decision->setSpacing(8);
		const auto names = std::array{ tr("Comment"), tr("Approve"), tr("Request changes") };
		const auto ids   = std::array{ QStringLiteral("wholeReviewComment"), QStringLiteral("wholeReviewApprove"), QStringLiteral("wholeReviewRequestChanges") };
		for (std::size_t index = 0U; index < Decisions.size(); ++index) {
			auto* button = new verdict_button{ this };
			button->setObjectName(ids[index]);
			button->setText(names[index]);
			button->setAccessibleName(names[index]);
			decision->addWidget(button);
			Decisions[index] = button;
			connect(button, &QToolButton::clicked, this, [this, index] { submit_as(decision_order[index]); });
			// [[BPR-2217]]. Seen sits beside Approve: the other answer to
			// commits that followed my approval.
			if (decision_order[index] == core::review_disposition::approve) {
				SeenButton = new verdict_button{ this };
				SeenButton->setObjectName(QStringLiteral("wholeReviewSeen"));
				SeenButton->hide();
				decision->addWidget(SeenButton);
				connect(SeenButton, &QToolButton::clicked, this, [this] {
					if (SeenDispatch && !Followup.Seen.empty()) {
						SeenDispatch();
					}
				});
			}
		}
		decision->addStretch();
		Submit    = new QAction{ tr("Submit review"), this };
		Discard   = new QAction{ tr("Discard"), this };
		Reconcile = new QAction{ tr("Check status"), this };
		RightColumn->addLayout(decision);
		// Said once, briefly (owner: "nothing is published until..." twice),
		// with Discard at the far end of the same line, quiet.
		auto* const after = new QHBoxLayout;
		after->setSpacing(8);
		Purpose = new QLabel{ tr("Nothing is published until you submit."), this };
		Purpose->setObjectName(QStringLiteral("wholeReviewPurpose"));
		Purpose->setTextFormat(Qt::PlainText);
		Purpose->setForegroundRole(QPalette::PlaceholderText);
		Purpose->setWordWrap(true);
		Purpose->setMinimumWidth(0);
		Purpose->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
		after->addWidget(Purpose, 1);
		// [[BPR-1345]] v003. Discard review deletes, so it is drawn as the
		// question's deleting button is, quieter: red words, no fill at rest
		// (owner, discard-review v002: "Style the discard button similar to
		// the feedback I gave on delete comment.").
		DiscardButton = new danger_tool_button{ this };
		DiscardButton->setObjectName(QStringLiteral("wholeReviewDiscard"));
		DiscardButton->setDefaultAction(Discard);
		DiscardButton->setAccessibleName(Discard->text());
		after->addWidget(DiscardButton);
		RightColumn->addLayout(after);
		Status = new QLabel{ this };
		Status->setObjectName(QStringLiteral("wholeReviewStatus"));
		Status->setAccessibleName(tr("Review submission status"));
		Status->setTextFormat(Qt::PlainText);
		Status->setWordWrap(true);
		Status->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
		Status->setMinimumWidth(0);
		Status->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
		RightColumn->addWidget(Status);
		// [[RFC-BPR-0105]]. A review that was not published offers the same
		// verdict again, under the reason, until it is sent or changed.
		auto* const retryRow = new QHBoxLayout;
		retryRow->setContentsMargins(0, 0, 0, 0);
		RetryButton = new panel_action_button{ this };
		RetryButton->setObjectName(QStringLiteral("wholeReviewRetry"));
		RetryButton->setText(tr("Retry"));
		RetryButton->setAccessibleName(tr("Retry"));
		RetryButton->hide();
		connect(RetryButton, &QToolButton::clicked, this, [this] {
			if (Draft) {
				submit_as(Draft->Disposition);
			}
		});
		retryRow->addWidget(RetryButton);
		retryRow->addStretch();
		RightColumn->addLayout(retryRow);
		// Recovery appears only when it can be used: Check status is the
		// waiting panel's own action ([[BPR-1541]] v002).
		Recovery            = new QWidget{ Waiting };
		auto* const recover = new QHBoxLayout{ Recovery };
		recover->setContentsMargins(0, 0, 0, 0);
		auto* const check = new panel_action_button{ Recovery };
		check->setObjectName(QStringLiteral("wholeReviewReconcile"));
		check->setDefaultAction(Reconcile);
		check->setAccessibleName(Reconcile->text());
		ReconcileButton = check;
		recover->addWidget(ReconcileButton);
		recover->addStretch();
		panelText->addWidget(Recovery);
		// The host, the head and the account, behind a disclosure closed by
		// default (owner: "These details on finish review should be hidden by
		// default.").
		// [[BPR-1579]]. A disclosure bar drawn from the theme, not the style.
		Details = new disclosure_button{ this };
		Details->setObjectName(QStringLiteral("wholeReviewDetails"));
		Details->setText(tr("Pull request and account"));
		Details->setFocusPolicy(Qt::StrongFocus);
		Details->setAccessibleName(tr("Pull request and account"));
		Details->setToolTip(tr("Show the host, the pull request, its head and the account that submits"));
		// [[BPR-1590]] v002. Saved comments stays, quietly, beside the details.
		auto* const lastRow = new QHBoxLayout;
		lastRow->setSpacing(8);
		lastRow->addWidget(Details);
		lastRow->addStretch();
		auto* savedComments = new quiet_tool_button(this);
		savedComments->setObjectName(QStringLiteral("wholeReviewSavedComments"));
		savedComments->setText(tr("Saved comments…"));
		savedComments->setAutoRaise(true);
		savedComments->setFocusPolicy(Qt::StrongFocus);
		savedComments->setToolTip(tr("Inspect comments saved under this pull request, including earlier revisions."));
		lastRow->addWidget(savedComments);
		connect(savedComments, &QToolButton::clicked, this, [this] { if (SavedCommentsReveal) { SavedCommentsReveal(); } });
		RightColumn->addLayout(lastRow);
		Target = new QTextEdit{ this };
		Target->setObjectName(QStringLiteral("wholeReviewTarget"));
		Target->setReadOnly(true);
		Target->setAcceptRichText(false);
		Target->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
		Target->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		Target->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		Target->setFrameShape(QFrame::NoFrame);
		Target->setForegroundRole(QPalette::PlaceholderText);
		Target->viewport()->setAutoFillBackground(false);
		Target->setAccessibleName(tr("Review target and acting account"));
		Target->setMinimumWidth(0);
		Target->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
		connect(Target->document()->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged,
				this, [this](QSizeF aSize) { Target->setFixedHeight(static_cast<int>(std::ceil(aSize.height())) + 2 * Target->frameWidth()); });
		Target->hide();
		RightColumn->addWidget(Target);
		connect(Details, &QToolButton::toggled, this, [this](const bool aOpen) { Target->setVisible(aOpen && !Shown.TargetDescription.isEmpty()); });
		RightColumn->addStretch(1);
		connect(Body, &QPlainTextEdit::textChanged, this, [this] { emit_command(core::review_submission_command_kind::edit); });
		connect(Submit, &QAction::triggered, this, [this] {
			// [[RFC-BPR-0090]]. Nothing is submitted while a suggestion is held.
			if (Draft.has_value() && std::ranges::any_of(Draft->Comments, [this](const core::review_submission_comment& aComment) { return Held.contains(aComment.Draft); })) {
				return;
			}
			emit_command(core::review_submission_command_kind::begin_submit);
		});
		connect(Discard, &QAction::triggered, this, [this] { confirm_discard(); });
		connect(Reconcile, &QAction::triggered, this, [this] { emit_operation(review_submission_editor_operation::reconcile); });
		setFocusProxy(Body);
		restyle_waiting();
		present({ .Status = tr("Sign in and open an active pull request to write a review. Back returns to the pull request.") });
	}
	void review_submission_editor::present(const review_submission_editor_projection& aProjection)
	{
		const QSignalBlocker bodyBlock{ Body };
		Draft           = aProjection.Draft;
		Shown           = aProjection;
		const auto text = Draft ? QString::fromUtf8(Draft->Body) : QString{ };
		if (Body->toPlainText() != text) {
			Body->setPlainText(text);
		}
		if (Target->toPlainText() != aProjection.TargetDescription) {
			Target->setPlainText(aProjection.TargetDescription);
		}
		Details->setVisible(!aProjection.TargetDescription.isEmpty());
		Target->setVisible(Details->isChecked() && !aProjection.TargetDescription.isEmpty());
		// [[BPR-1541]] v002. While GitHub may hold the review, an empty
		// summary is not offered as a field to write in.
		const auto awaiting = Draft.has_value() && Draft->State == core::review_submission_state::submitting;
		Body->parentWidget()->setVisible(Draft.has_value() && !(awaiting && text.isEmpty()));
		Body->setVisible(Draft.has_value());
		for (auto* button : Decisions) {
			button->setVisible(Draft.has_value());
		}
		Preflight->setVisible(Draft.has_value());
		present_pending();
		// What the draft is, said only when it is not simply being written.
		QString    state;
		const auto drafting = Draft.has_value() && Draft->State == core::review_submission_state::drafting;
		if (!Draft) {
			state = tr("No review draft is available.");
		} else {
			switch (Draft->State) {
			case core::review_submission_state::drafting:
				state = Draft->Comments.empty() && core::kept(*Draft) ? tr("Your review draft is kept.") : QString{ };
				break;
			case core::review_submission_state::submitting:
			case core::review_submission_state::submitted:
			case core::review_submission_state::discarded:
				// [[BPR-1541]] v002. A review awaiting confirmation is said in
				// the waiting panel. [[BPR-1345]] v003. A finished review is
				// not shown: the page closes, and the next review starts at once.
				break;
			}
		}
		DraftState->setText(state);
		DraftState->setVisible(!state.isEmpty());
		Purpose->setVisible(drafting);
		// [[BPR-1541]] v002. A review awaiting GitHub's confirmation is told in
		// the waiting panel, not in the status line: its title, why, what is
		// safe, and Check status when it can be used.
		const auto waiting   = Draft.has_value() && Draft->State == core::review_submission_state::submitting;
		const auto checkable = waiting && aProjection.Controls.Reconcile;
		Status->setText(aProjection.Status);
		Status->setVisible(!aProjection.Status.isEmpty() && !waiting);
		const auto unknown = aProjection.Unknown && waiting ? review_submission_unknown_text(*aProjection.Unknown) : QString{ };
		UnknownReason->setText(unknown);
		UnknownReason->setVisible(!unknown.isEmpty());
		Status->setAccessibleDescription(unknown);
		// [[RFC-BPR-0105]]. Before GitHub answers, the panel says which of
		// two things is happening: waiting to start, and for what; or sending.
		const auto phase  = waiting ? aProjection.Phase : review_submission_phase::none;
		const auto before = phase == review_submission_phase::waiting;
		WaitingTitle->setText(before                                          ? tr("Waiting to send your review")
								  : phase == review_submission_phase::sending ? tr("Sending your review to GitHub…")
								  : checkable                                 ? tr("We couldn't confirm this review")
																			  : tr("Waiting for GitHub to confirm this review…"));
		WaitingAssure->setText(before ? tr("Nothing has been sent. Your review is kept.") : tr("Nothing will be sent twice. Your review may already be on GitHub."));
		WaitingMark->setAccessibleName(before ? tr("Waiting") : phase == review_submission_phase::sending ? tr("Sending")
																										  : tr("Status unknown"));
		Sending->setVisible(phase == review_submission_phase::sending);
		const auto fallback = before                                                   ? aProjection.Waiting
			: phase == review_submission_phase::none && checkable && unknown.isEmpty() ? tr("GitHub didn't say whether it arrived.")
																					   : QString{ };
		WaitingFallback->setText(fallback);
		WaitingFallback->setVisible(!fallback.isEmpty());
		Waiting->setVisible(waiting);
		Waiting->setAccessibleName(WaitingTitle->text());
		Waiting->setAccessibleDescription((unknown.isEmpty() ? fallback : unknown) + QStringLiteral(" ") + WaitingAssure->text());
		const auto connected = Draft.has_value() && static_cast<bool>(Dispatch);
		Body->setReadOnly(!connected || !aProjection.Controls.Edit);
		Discard->setEnabled(connected && aProjection.Controls.Discard);
		const auto carried = Draft.has_value() && !Draft->Comments.empty();
		Discard->setText(carried ? tr("Discard review") : tr("Discard"));
		DiscardButton->setAccessibleName(Discard->text());
		// Nothing can be discarded while GitHub may hold the review.
		DiscardButton->setVisible(Draft.has_value() && !waiting);
		// [[RFC-BPR-0105]]. Nothing to check while it waits to start or sends.
		Reconcile->setEnabled(connected && aProjection.Controls.Reconcile && phase == review_submission_phase::none);
		RetryButton->setVisible(connected && aProjection.Retry && !waiting && core::submits_as(aProjection.Controls, Draft->Disposition));
		RetryButton->setToolTip(tr("Submit this review again as %1.").arg(Draft ? decisions_name(Draft->Disposition) : QString{ }));
		ReconcileButton->setVisible(Reconcile->isEnabled());
		Recovery->setVisible(Reconcile->isEnabled());
		Body->setToolTip(Body->isReadOnly() ? aProjection.Status : tr("Your summary is kept as a draft until you submit it."));
		present_preflight(aProjection);
		present_verdicts();
		present_followup();
		Discard->setToolTip(Discard->isEnabled() ? (carried ? tr("Delete this review's pending comments and its summary. You are asked first.")
															: tr("Discard this unpublished review draft."))
												 : tr("Only an editable, unpublished draft can be discarded. %1").arg(aProjection.Status));
		Reconcile->setToolTip(Reconcile->isEnabled() ? tr("Check whether this exact review was submitted.") : tr("Check status is available only for a review awaiting confirmation."));
		const auto chosen       = Draft ? decisions_name(Draft->Disposition) : QString{ };
		const auto announcement = aProjection.TargetDescription + QStringLiteral("\n") + chosen + QStringLiteral(". ")
			+ (waiting ? WaitingTitle->text() + QStringLiteral(". ") + Waiting->accessibleDescription() : aProjection.Status);
		if (announcement != LastAnnouncement) {
			LastAnnouncement = announcement;
			QAccessibleAnnouncementEvent event{ this, announcement };
			event.setPoliteness(QAccessible::AnnouncementPoliteness::Polite);
			QAccessible::updateAccessibility(&event);
		}
		if (PresentationObserver) {
			PresentationObserver();
		}
	}
	void review_submission_editor::present_preflight(const review_submission_editor_projection& aProjection)
	{
		const auto& preflight = aProjection.Preflight;
		const auto  ratio     = devicePixelRatioF();
		const auto  theme     = MarkTheme.value_or(default_feedback_mark_theme(palette()));
		const auto  mark      = [&](core::feedback_label aLabel, feedback_mark_emphasis aEmphasis) {
			return feedback_mark_pixmap(aLabel, aEmphasis, feedback_mark_colours_for(theme, aLabel, palette()), ratio);
		};
		const auto blocking = feedback_mark_emphasis{ .Weight = feedback_mark_weight::blocking };
		const auto summary  = review_preflight_summary(preflight);
		auto       segments = std::vector<std::pair<QPixmap, QString>>{ };
		if (preflight) {
			// [[BPR-1605]]. Lead with the same total as Approve's dot. The
			// unsent part explains that total without leading with a false zero.
			segments.emplace_back(mark(core::feedback_label::issue, blocking), QString::number(core::open_blocking(*preflight)));
			if (!preflight->Pending.empty()) {
				segments.emplace_back(QPixmap{ }, preflight->Blockers.empty() ? tr("(not sent)") : tr("(%n not sent)", nullptr, static_cast<int>(preflight->Pending.size())));
			}
			if (!preflight->Exact) {
				// An incomplete read shows its mark even when it counts nothing.
				segments.emplace_back(preflight_pixmap(preflight_icon::unknown, palette(), ratio), QString::number(core::uncertain(*preflight)));
			}
		} else {
			segments.emplace_back(preflight_pixmap(preflight_icon::unknown, palette(), ratio), QString{ });
		}
		static_cast<preflight_chip*>(Preflight)->set_segments(std::move(segments));
		Preflight->setToolTip(summary);
		Preflight->setAccessibleDescription(summary);

		// Approve keeps working while I have open blocking feedback; its dot
		// and tooltip say what approving does not do (owner, preflight B).
		auto* approve = Decisions[decision_index(core::review_disposition::approve)];
		if (const auto open = preflight ? core::open_blocking(*preflight) : 0U; open > 0U) {
			approve->setIcon(QIcon{ preflight_pixmap(preflight_icon::attention, palette(), ratio, attention_colour()) });
			approve->setToolTip(tr("Approve. You have %n open blocking comment(s) of your own; approving does not resolve them.", nullptr, static_cast<int>(open)));
		} else {
			approve->setIcon(QIcon{ });
			approve->setToolTip(Followup.ApproveTip.empty() ? tr("Approve this pull request.") : QString::fromUtf8(Followup.ApproveTip.data(), static_cast<qsizetype>(Followup.ApproveTip.size())));
		}
		approve->setAccessibleDescription(approve->toolTip());

		PreflightMenu->clear();
		const auto reveal = [this](QAction* aAction, const std::string& aId) {
			connect(aAction, &QAction::triggered, this, [this, aId] {
				if (Reveal) {
					Reveal(aId);
				}
			});
		};
		const auto row = [&](const std::string& aId, const QPixmap& aMark, const QString& aState) {
			const auto found = aProjection.References.find(aId);
			const auto words = found == aProjection.References.end() ? text_of(aId) : found->second.Where + QStringLiteral(" · ") + found->second.Subject;
			auto*      added = PreflightMenu->addAction(QIcon{ aMark }, aState.isEmpty() ? words : words + QStringLiteral(" · ") + aState);
			added->setToolTip(tr("Show it"));
			reveal(added, aId);
		};
		const auto note = [&](const QPixmap& aMark, const QString& aWords) {
			auto* added = aMark.isNull() ? PreflightMenu->addAction(aWords) : PreflightMenu->addAction(QIcon{ aMark }, aWords);
			added->setEnabled(false);
		};
		if (!preflight) {
			note(preflight_pixmap(preflight_icon::unknown, palette(), ratio), summary);
			return;
		}
		PreflightMenu->addSection(tr("Yours, on GitHub"));
		for (const auto& blocker : preflight->Blockers) {
			row(blocker.Conversation, mark(blocker.Label, blocking), blocker.Resolution == core::feedback_resolution::unknown ? tr("state unknown") : QString{ });
		}
		if (preflight->Blockers.empty()) {
			note({ }, preflight->Exact ? tr("None open") : tr("None found"));
		}
		if (!preflight->Pending.empty()) {
			PreflightMenu->addSection(tr("Yours, not sent"));
			for (const auto& pending : preflight->Pending) {
				row(pending.Draft, mark(pending.Label, blocking), { });
			}
		}
		if (!preflight->Guidance.empty() || !preflight->Exact || preflight->Others > 0U) {
			PreflightMenu->addSeparator();
		}
		for (const auto& guidance : preflight->Guidance) {
			note(mark(guidance.Label, { }), guidance_line(guidance));
		}
		for (const auto& line : uncertainty_lines(*preflight)) {
			note(preflight_pixmap(preflight_icon::unknown, palette(), ratio), line);
		}
		if (preflight->Others > 0U) {
			note({ }, tr("Others: %n open blocking (not yours)", nullptr, static_cast<int>(preflight->Others)));
		}
	}
	void review_submission_editor::present_pending()
	{
		// [[BPR-1345]]. The title, the heading and the list follow the
		// comments the review carries.
		const auto  carried  = Draft.has_value() ? Draft->Comments : std::vector<core::review_submission_comment>{ };
		const auto& comments = carried;
		Title->setText(comments.empty() ? tr("Compose review") : tr("Finish your review"));
		const auto previous = std::exchange(Listed, comments);
		const auto relist   = previous != comments || ListedRows.size() != static_cast<qsizetype>(comments.size());
		// [[BPR-1719]]. A relisted page keeps each comment's selection by
		// its draft, and where a Shift gesture extends from.
		auto keptSelected = std::vector<core::review_draft_id>{ };
		auto keptAnchor   = std::optional<core::review_draft_id>{ };
		if (relist) {
			for (std::size_t index = 0U; index < previous.size() && index < PendingSelected.size(); ++index) {
				if (PendingSelected[index]) {
					keptSelected.push_back(previous[index].Draft);
				}
			}
			if (PendingAnchor && *PendingAnchor < previous.size()) {
				keptAnchor = previous[*PendingAnchor].Draft;
			}
			PendingButtons.clear();
			PendingSelected.assign(comments.size(), false);
			PendingAnchor.reset();
			PendingCurrent.reset();
		}
		while (relist && PendingRows->count() > 0) {
			auto* const item = PendingRows->takeAt(0);
			if (auto* const widget = item->widget(); widget != nullptr) {
				widget->hide();
				widget->deleteLater();
			}
			delete item;
		}
		if (relist) {
			ListedRows.clear();
			auto code = QFontDatabase::systemFont(QFontDatabase::FixedFont);
			code.setPointSizeF(font().pointSizeF() * 0.95);
			auto shown = std::vector<std::pair<QString, QString>>{ };
			for (const auto& comment : comments) {
				const auto name  = text_of(comment.Path).section(QLatin1Char{ '/' }, -1);
				const auto lines = comment.StartLine ? QStringLiteral("%1–%2").arg(*comment.StartLine + 1U).arg(comment.Line + 1U) : QString::number(comment.Line + 1U);
				// [[BPR-2457]]. A file comment goes on the file and links its line.
				const auto at = comment.Side == core::diff_side::left ? tr("base %1").arg(lines) : lines;
				shown.emplace_back(name, comment.FileSubject ? tr("file, %1").arg(at) : at);
			}
			const auto theme       = MarkTheme.value_or(default_feedback_mark_theme(palette()));
			auto       fileColumn  = 0;
			auto       linesColumn = pending_row::lines_width(QStringLiteral("0000"), code);
			auto       made        = std::vector<pending_row*>{ };
			for (std::size_t index = 0U; index < comments.size(); ++index) {
				const auto& comment       = comments[index];
				const auto  path          = text_of(comment.Path);
				const auto& [name, where] = shown[index];
				const auto lines          = comment.StartLine ? QStringLiteral("%1–%2").arg(*comment.StartLine + 1U).arg(comment.Line + 1U) : QString::number(comment.Line + 1U);
				auto       first          = text_of(comment.Body).section(QLatin1Char{ '\n' }, 0, 0).trimmed();
				if (first.isEmpty()) {
					first = tr("(no text yet)");
				}
				const auto spoken = comment.FileSubject ? (comment.Side == core::diff_side::left ? tr("%1, on the file, linking base line %2: %3") : tr("%1, on the file, linking line %2: %3"))
					: comment.Side == core::diff_side::left
					? (comment.StartLine ? tr("%1, base lines %2: %3") : tr("%1, base line %2: %3"))
					: (comment.StartLine ? tr("%1, lines %2: %3") : tr("%1, line %2: %3"));
				const auto said   = spoken.arg(name, lines, first);
				if (index != 0U) {
					PendingRows->addWidget(new box_rule{ Pending });
				}
				auto* const row = new QWidget{ Pending };
				row->setObjectName(QStringLiteral("wholeReviewPendingItem"));
				auto* const across = new QHBoxLayout{ row };
				across->setContentsMargins(0, 0, 4, 0);
				across->setSpacing(2);
				auto* const open = new pending_row{ name, where, text_of(comment.Body), theme, row };
				open->set_repeat(index > 0U && comments[index - 1U].Path == comment.Path);
				fileColumn  = std::max(fileColumn, std::min(open->file_width(), 200));
				linesColumn = std::max(linesColumn, pending_row::lines_width(where, code));
				made.push_back(open);
				open->setAccessibleName(said);
				// The whole comment is the tooltip: the row is one line however long.
				open->setToolTip(tr("Double-click to open in Review, Shift+double-click in Discuss.\n%1, %2\n\n%3").arg(path, where, text_of(comment.Body)));
				open->Open = [this, comment](const core::workbench_thread_destination aDestination) {
					if (PendingOpen) {
						PendingOpen(comment, aDestination);
					} else if (aDestination == core::workbench_thread_destination::review && PendingReveal) {
						PendingReveal(comment);
					}
				};
				// [[BPR-1719]]. The selection is the page's; a row only
				// reports its gestures.
				open->Pick        = [this, index](const Qt::KeyboardModifiers aModifiers) { pick_pending(index, aModifiers); };
				open->Step        = [this, index](const bool aDown, const bool aExtend) { step_pending(index, aDown, aExtend); };
				open->SelectAll   = [this] { select_all_pending(); };
				open->Copy        = [this] { copy_pending(); };
				open->Focused     = [this, index] { PendingCurrent = index; };
				open->MenuOpening = [this, index] { prepare_pending_menu(index); };
				open->ExtendMenu  = [this, comment](QMenu& aMenu) {
					auto* const copy = aMenu.addAction(tr("Copy"));
					copy->setObjectName(QStringLiteral("wholeReviewPendingCopy"));
					copy->setShortcut(shortcut_key(shortcut_command::copy_pending_comments));
					copy->setShortcutContext(Qt::WidgetShortcut);
					copy->setShortcutVisibleInContextMenu(true);
					copy->setToolTip(tr("Copy the selected comments with their files and lines"));
					copy->setEnabled(!pending_copy_text().isEmpty());
					connect(copy, &QAction::triggered, this, [this] { copy_pending(); });
					// [[BPR-2094]]. Leave out: out of the review, still a draft.
					auto* const leave = aMenu.addAction(tr("Leave Out of Review"));
					leave->setObjectName(QStringLiteral("wholeReviewPendingLeaveOut"));
					leave->setToolTip(tr("Take this comment out of your review. It stays saved as a draft."));
					leave->setEnabled(static_cast<bool>(PendingLeaveOut) && Draft.has_value() && Draft->State == core::review_submission_state::drafting);
					connect(leave, &QAction::triggered, this, [this, comment] {
						if (PendingLeaveOut) {
							PendingLeaveOut(comment);
						}
					});
				};
				if (std::ranges::find(keptSelected, comment.Draft) != keptSelected.end()) {
					PendingSelected[index] = true;
				}
				if (keptAnchor == comment.Draft) {
					PendingAnchor = index;
				}
				PendingButtons.emplace_back(open);
				// [[RFC-BPR-0090]]. A held suggestion says why under its row
				// and offers Convert beside Delete (owner, Q3).
				const auto held = Held.find(comment.Draft);
				if (held != Held.end() && held->second.Unattachable.says()) {
					// The comment GitHub cannot attach: the same warning, with
					// the same actions, as the comment itself shows.
					auto* const column = new QVBoxLayout{ };
					column->setContentsMargins(0, 0, 0, 2);
					column->setSpacing(4);
					column->addWidget(open);
					auto* const notice = new unattachable_notice_view{ QStringLiteral("wholeReviewPendingUnattachable"), row };
					notice->present(held->second.Unattachable);
					notice->set_dispatch([this, comment](const core::unattachable_action aAction) {
						if (PendingUnattachable) {
							PendingUnattachable(comment, aAction);
						}
					});
					column->addWidget(notice);
					across->addLayout(column, 1);
					open->setAccessibleDescription(held->second.Unattachable.Reason);
				} else if (held != Held.end()) {
					auto* const column = new QVBoxLayout{ };
					column->setContentsMargins(0, 0, 0, 0);
					column->setSpacing(1);
					column->addWidget(open);
					auto* const why = new QLabel{ held->second.Reason, row };
					why->setObjectName(QStringLiteral("wholeReviewPendingHeld"));
					why->setWordWrap(true);
					why->setTextFormat(Qt::PlainText);
					why->setContentsMargins(6, 0, 0, 2);
					auto ink = why->palette();
					ink.setColor(QPalette::WindowText, held->second.Ink.isValid() ? held->second.Ink : palette().color(QPalette::PlaceholderText));
					why->setPalette(ink);
					column->addWidget(why);
					across->addLayout(column, 1);
					open->setAccessibleDescription(held->second.Reason);
				} else {
					across->addWidget(open, 1);
				}
				if (held != Held.end() && !held->second.Unattachable.says() && !held->second.Convert.isEmpty()) {
					auto* const convert = new quiet_tool_button{ row };
					convert->setObjectName(QStringLiteral("wholeReviewPendingConvert"));
					convert->setText(held->second.Convert);
					convert->setToolButtonStyle(Qt::ToolButtonTextOnly);
					convert->setFocusPolicy(Qt::StrongFocus);
					convert->setToolTip(held->second.Kind == held_kind::unplaceable_line
											? tr("%1. It is posted now on its own, on the file with a link to its line, and leaves this review.").arg(held->second.Convert)
											: tr("%1. Your words and the change become text on the same lines.").arg(held->second.Convert));
					convert->setAccessibleName(tr("%1: %2").arg(held->second.Convert, said));
					connect(convert, &QToolButton::clicked, this, [this, comment] {
						if (PendingConvert) {
							PendingConvert(comment);
						}
					});
					across->addWidget(convert, 0, Qt::AlignVCenter);
				}
				auto* const remove = new quiet_tool_button{ row };
				remove->set_tinted(true);
				remove->setObjectName(QStringLiteral("wholeReviewPendingDelete"));
				remove->setAutoRaise(true);
				remove->setFocusPolicy(Qt::StrongFocus);
				remove->setIcon(conversation_icon(conversation_glyph::trash, palette()));
				remove->setIconSize(QSize{ 16, 16 });
				remove->setToolTip(tr("Delete this comment from your review"));
				remove->setAccessibleName(tr("Delete comment: %1").arg(said));
				connect(remove, &QToolButton::clicked, this, [this, comment] { confirm_delete(comment); });
				across->addWidget(remove, 0, Qt::AlignVCenter);
				ListedRows.push_back(said);
				PendingRows->addWidget(row);
			}
			for (auto* const open : made) {
				open->set_columns(fileColumn, linesColumn, code);
				open->set_full(TwoColumns);
			}
			align_pending_tools();
			restyle_pending_selection();
		}
		// [[BPR-1715]]. A comment can be deleted from a review being
		// written only. While a submission may hold them, the rows offer no
		// Delete: nothing would be deleted, and the question would say it was.
		const auto writing = Draft.has_value() && Draft->State == core::review_submission_state::drafting;
		for (auto* const remove : Pending->findChildren<QToolButton*>(QStringLiteral("wholeReviewPendingDelete"))) {
			remove->setVisible(writing);
			remove->setEnabled(writing);
		}

		// The owner, 2026-11-11. Comments not read yet are not "none": the
		// heading says they are loading, and the count replaces it once read.
		const auto loading = Draft.has_value() && Draft->State == core::review_submission_state::drafting && Shown.Controls.CommentsUnknown;
		// [[BPR-2180]]. Their place is held while they load, with rows in it.
		const auto holding = loading && comments.empty();
		const auto row     = QFontMetrics{ font() }.height() * 2;
		Pending->setMinimumHeight(holding ? (row * pending_placeholder_rows) + (row / 2) : 0);
		if (auto* const veil = pending_veil::find(*Pending, QStringLiteral("wholeReviewPendingVeil")); veil != nullptr) {
			veil->set_row_height(row);
			if (holding) {
				veil->present(core::pending_activity::loading, false, false, { .Loading = tr("Loading pending comments…") });
			} else {
				veil->present_ready();
			}
		}
		Pending->setVisible(!comments.empty() || holding);
		// The heading holds my blocking feedback's chip whenever there is a
		// draft, and the count when the review carries comments.
		Heading->setVisible(Draft.has_value());
		RevealHint->setVisible(HintWanted && !comments.empty());
		HeadingRule->setVisible(Draft.has_value() && (!comments.empty() || holding));
		SummaryRule->setVisible(false);
		SummaryHeading->setVisible(Draft.has_value());
		Carries->setText(loading ? tr("Loading pending comments…") : comments.size() == 1U ? tr("1 pending comment")
																						   : tr("%1 pending comments").arg(comments.size()));
		Carries->setVisible(loading || !comments.empty());
		Body->setPlaceholderText(!comments.empty() ? tr("Leave a summary (optional)") : tr("Write a review summary…"));
		present_outside();
	}
	void review_submission_editor::present_verdicts()
	{
		// [[BPR-1345]] v002. Each verdict submits as itself, when the core
		// says it can; a disabled one says why.
		const auto connected = Draft.has_value() && static_cast<bool>(Dispatch);
		// The owner, 2026-11-11. While the comments are unread no verdict
		// explains itself by a summary: the status says what it waits for.
		const auto editable = connected && Shown.Controls.Edit && !Shown.Controls.CommentsUnknown;
		const auto carried  = Draft.has_value() && !Draft->Comments.empty();
		const auto blank    = Draft.has_value() && QString::fromUtf8(Draft->Body).trimmed().isEmpty();
		const auto count    = Draft.has_value() ? Draft->Comments.size() : 0U;
		const auto blocked  = Shown.Status.isEmpty() ? tr("This review cannot be submitted now.") : Shown.Status;
		// [[RFC-BPR-0090]]. A held suggestion keeps the review back until it
		// is converted or deleted (owner, Q3).
		const auto held = Draft.has_value() ? static_cast<std::size_t>(std::ranges::count_if(Draft->Comments, [this](const core::review_submission_comment& aComment) {
			return Held.contains(aComment.Draft);
		}))
											: 0U;
		// [[BPR-1735]]. A comment GitHub cannot place is held the same way.
		const auto placed    = Draft.has_value() ? static_cast<std::size_t>(std::ranges::count_if(Draft->Comments, [this](const core::review_submission_comment& aComment) {
			const auto found = Held.find(aComment.Draft);
			return found != Held.end() && found->second.Kind == held_kind::unplaceable_line;
		}))
												 : 0U;
		const auto heldWords = placed == held ? (held == 1U ? tr("1 comment GitHub can't attach to its line is held. Move it, post it on the file, or delete it first.")
															: tr("%1 comments GitHub can't attach to their lines are held. Move each, post it on the file, or delete it first.").arg(held))
			: placed == 0U                    ? (held == 1U ? tr("1 suggestion GitHub cannot apply is held. Convert it or delete it first.")
															: tr("%1 suggestions GitHub cannot apply are held. Convert them or delete them first.").arg(held))
											  : tr("%1 comments are held. Convert or publish each one, or delete it, first.").arg(held);
		for (const auto disposition : decision_order) {
			auto* const button  = Decisions[decision_index(disposition)];
			const auto  enabled = connected && core::submits_as(Shown.Controls, disposition) && held == 0U;
			button->setEnabled(enabled);
			auto tip = QString{ };
			switch (disposition) {
			case core::review_disposition::comment:
				tip = enabled                       ? (count == 1U   ? tr("Submit your review with its comment, without approving.")
														   : carried ? tr("Submit your review with its %1 comments, without approving.").arg(count)
																	 : tr("Submit your review as a comment, without approving."))
					: editable && blank && !carried ? tr("Comment needs a summary when the review has no line comments.")
													: blocked;
				break;
			case core::review_disposition::approve:
				// The preflight's words: what approving does not do.
				tip = enabled ? button->toolTip() : blocked;
				break;
			case core::review_disposition::request_changes:
				tip = enabled           ? tr("Submit your review and request changes.")
					: editable && blank ? tr("Request changes needs a summary. Write one above first.")
										: blocked;
				break;
			}
			if (held > 0U) {
				tip = heldWords;
			}
			// [[BPR-1853]]. The core says the reviewer opened this pull
			// request: GitHub takes only a comment from its author, so that
			// reason outlasts every other.
			if (Shown.Controls.Authored && disposition == core::review_disposition::approve) {
				tip = tr("You can't approve your own pull request. GitHub lets its author leave only a comment.");
			} else if (Shown.Controls.Authored && disposition == core::review_disposition::request_changes) {
				tip = tr("You can't request changes on your own pull request. GitHub lets its author leave only a comment.");
			}
			button->setToolTip(tip);
			button->setAccessibleDescription(tip);
		}
		Submit->setEnabled(connected && Shown.Controls.Submit && held == 0U);
		Submit->setToolTip(held > 0U                 ? heldWords
							   : Submit->isEnabled() ? tr("Publish this review with the displayed account and revision.")
													 : (Shown.Status.isEmpty() ? tr("This review cannot be submitted as it is.") : Shown.Status));
		if (!Submit->isEnabled() && Shown.Controls.Authored && Draft && Draft->Disposition != core::review_disposition::comment) {
			Submit->setToolTip(Decisions[decision_index(Draft->Disposition)]->toolTip());
		}
	}
	void review_submission_editor::set_followup(const core::review_followup_words& aWords)
	{
		if (aWords == Followup) {
			return;
		}
		Followup = aWords;
		present_preflight(Shown);
		present_verdicts();
		present_followup();
		if (PresentationObserver) {
			PresentationObserver();
		}
	}

	auto review_submission_editor::followup() const noexcept -> const core::review_followup_words&
	{
		return Followup;
	}

	void review_submission_editor::set_seen_dispatch(std::function<void()> aDispatch)
	{
		SeenDispatch = std::move(aDispatch);
		present_followup();
	}

	auto review_submission_editor::seen_button() const noexcept -> QToolButton*
	{
		return SeenButton;
	}

	auto review_submission_editor::followup_label() const noexcept -> QLabel*
	{
		return FollowupNote;
	}

	void review_submission_editor::present_followup()
	{
		const auto  words   = [](const std::string_view aWords) { return QString::fromUtf8(aWords.data(), static_cast<qsizetype>(aWords.size())); };
		auto* const approve = Decisions[decision_index(core::review_disposition::approve)];
		if (const auto name = words(Followup.Approve); approve->text() != name) {
			approve->setText(name);
			approve->setAccessibleName(name);
			approve->updateGeometry();
		}
		// Only while a review is being written: a review GitHub may hold is
		// not the place to say the commits are seen.
		const auto drafting = Draft.has_value() && Draft->State == core::review_submission_state::drafting;
		const auto note     = words(Followup.Note);
		FollowupNote->setText(note);
		FollowupNote->setVisible(Draft.has_value() && !note.isEmpty());
		const auto seen = words(Followup.Seen);
		SeenButton->setText(seen);
		SeenButton->setAccessibleName(seen);
		SeenButton->setToolTip(words(Followup.SeenTip));
		SeenButton->setAccessibleDescription(SeenButton->toolTip());
		SeenButton->updateGeometry();
		SeenButton->setVisible(drafting && !seen.isEmpty() && static_cast<bool>(SeenDispatch));
	}

	void review_submission_editor::submit_as(const core::review_disposition aDisposition)
	{
		if (!Draft || !Dispatch || !core::submits_as(Shown.Controls, aDisposition)) {
			return;
		}
		// [[RFC-BPR-0090]]. Nothing is submitted while a suggestion is held.
		if (std::ranges::any_of(Draft->Comments, [this](const core::review_submission_comment& aComment) { return Held.contains(aComment.Draft); })) {
			return;
		}
		if (Draft->Disposition != aDisposition) {
			emit_command(core::review_submission_command_kind::choose_disposition, aDisposition);
		}
		// The verdict pressed is the one submitted, or nothing is.
		if (!Draft || Draft->Disposition != aDisposition || !core::submits_as(Shown.Controls, aDisposition)) {
			return;
		}
		emit_command(core::review_submission_command_kind::begin_submit);
	}
	void review_submission_editor::choose_disposition(const core::review_disposition aDisposition)
	{
		emit_command(core::review_submission_command_kind::choose_disposition, aDisposition);
	}
	void review_submission_editor::confirm_discard()
	{
		if (!Draft || !Dispatch || !Shown.Controls.Discard) {
			return;
		}
		// [[BPR-1345]] v002. "Discard review should delete all the review
		// comments and should come with a confirmation so it's not done
		// accidentally." A draft with nothing in it goes without asking.
		const auto count   = Draft->Comments.size();
		const auto summary = !QString::fromUtf8(Draft->Body).trimmed().isEmpty();
		if (count == 0U && !summary) {
			discard_now();
			return;
		}
		if (DiscardQuestion != nullptr) {
			DiscardQuestion->close();
		}
		// [[BPR-1345]] v003. The shared question, its title naming what goes
		// and its words only that it cannot be undone (owner, delete-comment
		// v002: "The cannot be undone warning is sufficient").
		const auto  text = count == 0U ? tr("Discard your review summary?")
			: count == 1U              ? tr("Discard your review and its 1 pending comment?")
									   : tr("Discard your review and its %1 pending comments?").arg(count);
		auto* const box  = new destructive_question{ *window(), QStringLiteral("discardReviewConfirmation"), text, tr("This cannot be undone."), count == 0U ? tr("Discard") : tr("Discard review") };
		DiscardQuestion  = box;
		const auto id    = Draft->Id;
		connect(box, &QDialog::accepted, this, [this, id] {
			if (Draft && Draft->Id == id) {
				discard_now();
			}
		});
		box->open();
	}
	void review_submission_editor::discard_now()
	{
		if (!Draft) {
			return;
		}
		const auto id = Draft->Id;
		emit_command(core::review_submission_command_kind::discard);
		// Discarded, the page has nothing left to show: the window closes it.
		if (DiscardObserver && (!Draft || Draft->Id != id || Draft->State == core::review_submission_state::discarded)) {
			DiscardObserver();
		}
	}
	void review_submission_editor::pick_pending(const std::size_t aIndex, const Qt::KeyboardModifiers aModifiers)
	{
		if (aIndex >= PendingSelected.size()) {
			return;
		}
		// [[BPR-1719]]. Shift selects from the anchor to the row
		// (keeping the rest with Command too); Command (Ctrl) adds or takes
		// out one row; a plain click selects that row alone.
		const auto extend = aModifiers.testFlag(Qt::ShiftModifier);
		const auto toggle = aModifiers.testFlag(Qt::ControlModifier);
		if (extend && PendingAnchor && *PendingAnchor < PendingSelected.size()) {
			if (!toggle) {
				std::ranges::fill(PendingSelected, false);
			}
			for (auto index = std::min(*PendingAnchor, aIndex); index <= std::max(*PendingAnchor, aIndex); ++index) {
				PendingSelected[index] = true;
			}
		} else if (toggle) {
			PendingSelected[aIndex] = !PendingSelected[aIndex];
			PendingAnchor           = aIndex;
		} else {
			std::ranges::fill(PendingSelected, false);
			PendingSelected[aIndex] = true;
			PendingAnchor           = aIndex;
		}
		PendingCurrent = aIndex;
		restyle_pending_selection();
	}
	void review_submission_editor::step_pending(const std::size_t aIndex, const bool aDown, const bool aExtend)
	{
		const auto count = PendingSelected.size();
		if (aIndex >= count) {
			return;
		}
		// Up and Down go row to row and stop at the ends; with Shift they
		// select from the anchor to the row they reach.
		const auto target = aDown ? std::min(aIndex + 1U, count - 1U) : (aIndex == 0U ? 0U : aIndex - 1U);
		std::ranges::fill(PendingSelected, false);
		if (aExtend) {
			const auto anchor = PendingAnchor && *PendingAnchor < count ? *PendingAnchor : aIndex;
			PendingAnchor     = anchor;
			for (auto index = std::min(anchor, target); index <= std::max(anchor, target); ++index) {
				PendingSelected[index] = true;
			}
		} else {
			PendingSelected[target] = true;
			PendingAnchor           = target;
		}
		PendingCurrent = target;
		if (auto* const button = PendingButtons[target].data(); button != nullptr) {
			button->setFocus(Qt::OtherFocusReason);
		}
		restyle_pending_selection();
	}
	void review_submission_editor::select_all_pending()
	{
		std::ranges::fill(PendingSelected, true);
		restyle_pending_selection();
	}
	void review_submission_editor::prepare_pending_menu(const std::size_t aIndex)
	{
		if (aIndex < PendingSelected.size() && !PendingSelected[aIndex]) {
			pick_pending(aIndex, Qt::NoModifier);
		}
		PendingCurrent = aIndex;
	}
	void review_submission_editor::restyle_pending_selection()
	{
#if defined(Q_OS_MACOS)
		const auto command = tr("Command");
#else
		const auto command = tr("Ctrl");
#endif
		const auto keys = tr("Double-click or Return opens it in Review; with Shift, in Discuss. Shift or %1 with a click, or Shift with an arrow, selects more; %2 selects every comment and %3 copies the selected ones with their files and lines. Shift+F10 or the menu key shows its actions.")
							  .arg(command, spoken_key(shortcut_key(shortcut_command::select_pending_comments)), spoken_key(shortcut_key(shortcut_command::copy_pending_comments)));
		for (std::size_t index = 0U; index < PendingButtons.size() && index < PendingSelected.size(); ++index) {
			auto* const row = static_cast<pending_row*>(PendingButtons[index].data());
			if (row == nullptr) {
				continue;
			}
			row->set_selected(PendingSelected[index]);
			const auto description = PendingSelected[index] ? tr("Selected. %1").arg(keys) : keys;
			if (row->accessibleDescription() != description) {
				row->setAccessibleDescription(description);
			}
		}
	}
	auto review_submission_editor::selected_pending() const -> std::vector<core::review_submission_comment>
	{
		auto chosen = std::vector<core::review_submission_comment>{ };
		for (std::size_t index = 0U; index < Listed.size() && index < PendingSelected.size(); ++index) {
			if (PendingSelected[index]) {
				chosen.push_back(Listed[index]);
			}
		}
		return chosen;
	}
	auto review_submission_editor::pending_copy_text() const -> QString
	{
		auto chosen = selected_pending();
		if (chosen.empty() && PendingCurrent && *PendingCurrent < Listed.size()) {
			chosen.push_back(Listed[*PendingCurrent]);
		}
		return review_comments_copy_text(chosen);
	}
	void review_submission_editor::copy_pending() const
	{
		// The clipboard write is the page's one effect of a selection; no
		// draft, command or question follows it.
		if (const auto text = pending_copy_text(); !text.isEmpty()) {
			if (auto* const clipboard = QGuiApplication::clipboard(); clipboard != nullptr) {
				clipboard->setText(text);
			}
		}
	}
	void review_submission_editor::confirm_delete(const core::review_submission_comment& aComment)
	{
		if (!PendingDelete || !Draft || Draft->State != core::review_submission_state::drafting) {
			return;
		}
		if (DeleteQuestion != nullptr) {
			DeleteQuestion->close();
		}
		// [[BPR-1345]] v003. Where the comment is, then the comment itself in
		// a box as the drawer reads it, apart from the question's words.
		auto* const box  = new destructive_question{ *window(), QStringLiteral("deleteCommentConfirmation"), tr("Delete this comment from your review?"), tr("This cannot be undone."), tr("Delete comment") };
		auto        code = QFontDatabase::systemFont(QFontDatabase::FixedFont);
		code.setPointSizeF(font().pointSizeF() * 0.95);
		box->set_subject(text_of(aComment.Path).section(QLatin1Char{ '/' }, -1), comment_lines(aComment.Side, aComment.Line, aComment.StartLine), aComment.Body,
						 "pending:" + std::to_string(aComment.Draft.value()) + ":" + std::to_string(aComment.DraftRevision), MarkTheme.value_or(default_feedback_mark_theme(palette())), code);
		DeleteQuestion = box;
		connect(box, &QDialog::accepted, this, [this, aComment] {
			if (PendingDelete) {
				PendingDelete(aComment);
			}
		});
		box->open();
	}
	void review_submission_editor::changeEvent(QEvent* const aEvent)
	{
		QWidget::changeEvent(aEvent);
		if (aEvent->type() == QEvent::PaletteChange) {
			restyle_waiting();
		}
		// A theme change redraws the icons in the new ink.
		if (aEvent->type() == QEvent::PaletteChange && Pending != nullptr) {
			for (auto* const remove : Pending->findChildren<QToolButton*>(QStringLiteral("wholeReviewPendingDelete"))) {
				remove->setIcon(conversation_icon(conversation_glyph::trash, palette()));
			}
		}
	}
	auto review_submission_editor::title_label() const noexcept -> QLabel* { return Title; }
	auto review_submission_editor::pending_list() const noexcept -> QWidget* { return Pending; }
	auto review_submission_editor::context_label() const noexcept -> QLabel* { return Context; }
	void review_submission_editor::set_two_columns(const bool aTwo)
	{
		if (TwoColumns == aTwo || Columns == nullptr) {
			return;
		}
		TwoColumns = aTwo;
		Columns->setDirection(aTwo ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
		Columns->setSpacing(aTwo ? 28 : 10);
		Columns->setStretch(0, aTwo ? 3 : 0);
		Columns->setStretch(1, aTwo ? 2 : 1);
		// The left column keeps to its top beside the right; one column has
		// no gap between the box and the summary.
		LeftSpace->changeSize(0, 0, QSizePolicy::Minimum, aTwo ? QSizePolicy::Expanding : QSizePolicy::Fixed);
		// How a row opens: under the comments box beside the summary; under
		// the summary in one column, as today.
		if (RevealHint != nullptr) {
			if (auto* const from = RevealHint->parentWidget() != nullptr ? RevealHint->parentWidget()->layout() : nullptr; from != nullptr) {
				LeftColumn->removeWidget(RevealHint);
				RightColumn->removeWidget(RevealHint);
			}
			if (aTwo) {
				LeftColumn->insertWidget(LeftColumn->indexOf(Pending->parentWidget()) + 1, RevealHint);
			} else {
				RightColumn->insertWidget(RightColumn->indexOf(Body->parentWidget()) + 1, RevealHint);
			}
		}
		setMaximumWidth(aTwo ? QWIDGETSIZE_MAX : 760);
		for (const auto& button : PendingButtons) {
			if (auto* const row = static_cast<pending_row*>(button.data()); row != nullptr) {
				row->set_full(aTwo);
			}
		}
		align_pending_tools();
		updateGeometry();
	}

	auto review_submission_editor::two_columns() const noexcept -> bool
	{
		return TwoColumns;
	}

	void review_submission_editor::align_pending_tools()
	{
		// In the full form a row's tools sit on its first line.
		for (auto* const item : Pending->findChildren<QWidget*>(QStringLiteral("wholeReviewPendingItem"))) {
			if (auto* const across = qobject_cast<QHBoxLayout*>(item->layout()); across != nullptr) {
				for (auto index = 0; index < across->count(); ++index) {
					if (auto* const widget = across->itemAt(index)->widget(); widget != nullptr && qobject_cast<QToolButton*>(widget) != nullptr) {
						across->setAlignment(widget, TwoColumns ? (Qt::AlignTop | Qt::AlignRight) : Qt::AlignVCenter);
					}
				}
				across->setContentsMargins(0, TwoColumns ? 4 : 0, 4, 0);
			}
		}
	}

	void review_submission_editor::set_reveal_hint(const bool aShown)
	{
		HintWanted = aShown;
		RevealHint->setVisible(HintWanted && Draft.has_value() && !Draft->Comments.empty());
	}
	void review_submission_editor::set_context(const QString& aContext)
	{
		Context->setText(aContext);
		Context->setVisible(!aContext.isEmpty());
	}
	auto review_submission_editor::carries_label() const noexcept -> QLabel* { return Carries; }
	auto review_submission_editor::note_label() const noexcept -> QLabel* { return Purpose; }
	auto review_submission_editor::details_toggle() const noexcept -> QToolButton* { return Details; }
	auto review_submission_editor::discard_confirmation() const noexcept -> destructive_question* { return DiscardQuestion.data(); }
	auto review_submission_editor::discard_button() const noexcept -> danger_tool_button* { return DiscardButton; }
	void review_submission_editor::confirm_submitted(const core::review_submission_draft& aSubmitted, const core::review_finish_transition aTransition)
	{
		LastSubmitted = aSubmitted;
		LastFinish    = aTransition;
		++Confirmed;
		if (SubmittedObserver) {
			SubmittedObserver(aSubmitted.Comments.size(), aTransition);
		}
	}
	void review_submission_editor::set_submitted_observer(submitted_observer aObserver)
	{
		SubmittedObserver = std::move(aObserver);
	}
	auto review_submission_editor::last_finish() const noexcept -> core::review_finish_transition { return LastFinish; }
	auto review_submission_editor::last_submitted() const noexcept -> const std::optional<core::review_submission_draft>& { return LastSubmitted; }
	auto review_submission_editor::confirmed_submissions() const noexcept -> std::size_t { return Confirmed; }
	auto review_submission_editor::delete_confirmation() const noexcept -> destructive_question* { return DeleteQuestion.data(); }
	void review_submission_editor::set_pending_reveal(std::function<void(const core::review_submission_comment&)> aReveal)
	{
		PendingReveal = std::move(aReveal);
	}
	void review_submission_editor::set_pending_open(std::function<void(const core::review_submission_comment&, core::workbench_thread_destination)> aOpen)
	{
		PendingOpen = std::move(aOpen);
	}
	void review_submission_editor::set_pending_delete(std::function<void(const core::review_submission_comment&)> aDelete)
	{
		PendingDelete = std::move(aDelete);
	}
	void review_submission_editor::set_held_comments(std::map<core::review_draft_id, held_comment> aHeld)
	{
		if (Held == aHeld) {
			return;
		}
		Held = std::move(aHeld);
		// The rows say why and the verdicts wait: list again.
		Listed.clear();
		present_pending();
		present_verdicts();
	}
	auto review_submission_editor::held_comments() const noexcept -> const std::map<core::review_draft_id, held_comment>&
	{
		return Held;
	}
	void review_submission_editor::set_pending_convert(std::function<void(const core::review_submission_comment&)> aConvert)
	{
		PendingConvert = std::move(aConvert);
	}
	void review_submission_editor::set_pending_unattachable(std::function<void(const core::review_submission_comment&, core::unattachable_action)> aAct)
	{
		PendingUnattachable = std::move(aAct);
	}
	void review_submission_editor::set_discard_observer(std::function<void()> aObserver)
	{
		DiscardObserver = std::move(aObserver);
	}
	auto review_submission_editor::pending_rows() const -> QStringList
	{
		return ListedRows;
	}
	void review_submission_editor::set_presentation_observer(std::function<void()> aObserver)
	{
		PresentationObserver = std::move(aObserver);
	}
	void review_submission_editor::set_item_reveal(std::function<void(const std::string&)> aReveal)
	{
		Reveal = std::move(aReveal);
	}
	void review_submission_editor::set_label_marks(const feedback_mark_theme& aTheme)
	{
		MarkTheme = aTheme;
		present_preflight(Shown);
		present_verdicts();
	}
	void review_submission_editor::set_attention_colour(const QColor& aColour)
	{
		if (Attention == aColour) {
			return;
		}
		Attention = aColour;
		present_preflight(Shown);
		present_verdicts();
		restyle_waiting();
	}
	void review_submission_editor::restyle_waiting()
	{
		if (Waiting == nullptr) {
			return;
		}
		const auto attention = attention_colour();
		static_cast<waiting_frame*>(Waiting)->set_attention(attention);
		WaitingMark->setPixmap(waiting_mark(attention, devicePixelRatioF()));
		// What is safe, said more quietly than why.
		auto colours = WaitingAssure->palette();
		colours.setColor(QPalette::WindowText, waiting_quiet_text(palette(), attention));
		WaitingAssure->setPalette(colours);
	}
	auto review_submission_editor::attention_colour() const -> QColor
	{
		if (Attention.has_value()) {
			return *Attention;
		}
		return waiting_attention_colour(palette());
	}
	void review_submission_editor::emit_command(core::review_submission_command_kind aKind, const std::optional<core::review_disposition> aDisposition)
	{
		if (!Draft || !Dispatch) {
			return;
		}
		auto command = core::review_submission_command{ .Id = Draft->Id, .Kind = aKind };
		if (aKind == core::review_submission_command_kind::edit) {
			command.Body = Body->toPlainText().toUtf8().toStdString();
		}
		if (aKind == core::review_submission_command_kind::choose_disposition) {
			command.Disposition = aDisposition.value_or(Draft->Disposition);
		}
		auto intent = review_submission_editor_intent{ .Command = std::move(command) };
		if (aKind == core::review_submission_command_kind::begin_submit) {
			intent.Prepared = Shown.Prepared;
		}
		Dispatch(std::move(intent));
	}
	void review_submission_editor::emit_operation(review_submission_editor_operation aOperation)
	{
		if (Draft && Dispatch) {
			Dispatch({ .Operation = aOperation, .Command = { .Id = Draft->Id } });
		}
	}
	void review_submission_editor::set_saved_comments_reveal(std::function<void()> aReveal) { SavedCommentsReveal = std::move(aReveal); }

	void review_submission_editor::set_outside_drafts(std::vector<outside_draft> aDrafts)
	{
		if (OutsideDrafts == aDrafts) {
			return;
		}
		OutsideDrafts = std::move(aDrafts);
		present_outside();
	}

	auto review_submission_editor::outside_drafts() const noexcept -> const std::vector<outside_draft>&
	{
		return OutsideDrafts;
	}

	void review_submission_editor::set_outside_dispatch(std::function<void(std::vector<core::review_draft_id>)> aAdd, std::function<void(const outside_draft&)> aOpen)
	{
		OutsideAdd  = std::move(aAdd);
		OutsideOpen = std::move(aOpen);
	}

	void review_submission_editor::set_pending_leave_out(std::function<void(const core::review_submission_comment&)> aLeaveOut)
	{
		PendingLeaveOut = std::move(aLeaveOut);
	}

	auto review_submission_editor::outside_list() const noexcept -> QWidget*
	{
		return Outside;
	}

	auto review_submission_editor::outside_heading() const noexcept -> QLabel*
	{
		return OutsideHeading;
	}

	auto review_submission_editor::outside_add_all() const noexcept -> QToolButton*
	{
		return OutsideAddAll;
	}

	auto review_submission_editor::outside_rows() const -> QStringList
	{
		return OutsideRowWords;
	}

	void review_submission_editor::present_outside()
	{
		// [[BPR-2094]]. Only while a review is written: a submitted review's
		// page changes nothing, so it offers nothing to add.
		const auto writing = Draft.has_value() && Draft->State == core::review_submission_state::drafting;
		const auto drafts  = writing ? OutsideDrafts : std::vector<outside_draft>{ };
		if (drafts != OutsideListed || (drafts.empty() && OutsideRows->count() != 0)) {
			OutsideListed = drafts;
			OutsideRowWords.clear();
			while (OutsideRows->count() > 0) {
				auto* const item = OutsideRows->takeAt(0);
				if (auto* const widget = item->widget(); widget != nullptr) {
					widget->hide();
					widget->deleteLater();
				}
				delete item;
			}
			auto code = QFontDatabase::systemFont(QFontDatabase::FixedFont);
			code.setPointSizeF(font().pointSizeF() * 0.95);
			const auto theme       = MarkTheme.value_or(default_feedback_mark_theme(palette()));
			auto       fileColumn  = 0;
			auto       linesColumn = pending_row::lines_width(QStringLiteral("0000"), code);
			auto       made        = std::vector<pending_row*>{ };
			for (std::size_t index = 0U; index < drafts.size(); ++index) {
				const auto& draft = drafts[index];
				const auto  name  = draft.Path.section(QLatin1Char{ '/' }, -1);
				const auto  lines = draft.Reply ? tr("reply")
					: draft.StartLine           ? QStringLiteral("%1–%2").arg(*draft.StartLine + 1U).arg(draft.Line + 1U)
												: QString::number(draft.Line + 1U);
				const auto  where = !draft.Reply && draft.Side == core::diff_side::left ? tr("base %1").arg(lines) : lines;
				auto        first = draft.Body.section(QLatin1Char{ '\n' }, 0, 0).trimmed();
				const auto  said  = draft.Reply ? tr("%1, reply: %2").arg(name, first)
					: draft.StartLine           ? tr("%1, lines %2: %3").arg(name, lines, first)
												: tr("%1, line %2: %3").arg(name, lines, first);
				auto* const row   = new QWidget{ Outside };
				row->setObjectName(QStringLiteral("wholeReviewOutsideItem"));
				auto* const across = new QHBoxLayout{ row };
				across->setContentsMargins(0, 0, 4, 0);
				across->setSpacing(2);
				auto* const open = new pending_row{ name, where, draft.Body, theme, row };
				open->setObjectName(QStringLiteral("wholeReviewOutsideOpen"));
				open->set_repeat(index > 0U && drafts[index - 1U].Path == draft.Path);
				fileColumn  = std::max(fileColumn, std::min(open->file_width(), 200));
				linesColumn = std::max(linesColumn, pending_row::lines_width(where, code));
				made.push_back(open);
				open->setAccessibleName(said);
				open->setToolTip(tr("Click to go to this draft.\n%1, %2\n\n%3").arg(draft.Path, where, draft.Body));
				const auto go = [this, draft](const auto&...) {
					if (OutsideOpen) {
						OutsideOpen(draft);
					}
				};
				open->Open = go;
				open->Pick = go;
				// RFC-BPR-0127 ([[BPR-2159]]). Keep Local in the row's menu: it
				// becomes a Local comment and leaves this list.
				open->ExtendMenu = [this, draft](QMenu& aMenu) {
					auto* const keep = aMenu.addAction(conversation_icon(conversation_glyph::computer, palette()), tr("Keep Local"));
					keep->setObjectName(QStringLiteral("wholeReviewOutsideKeepLocal"));
					keep->setToolTip(tr("Only on this computer"));
					keep->setEnabled(static_cast<bool>(OutsideKeepLocal));
					connect(keep, &QAction::triggered, this, [this, draft] {
						if (OutsideKeepLocal) {
							OutsideKeepLocal(draft);
						}
					});
				};
				if (draft.Addable) {
					across->addWidget(open, 1);
					auto* const add = new quiet_tool_button{ row };
					add->setObjectName(QStringLiteral("wholeReviewOutsideAdd"));
					add->setToolButtonStyle(Qt::ToolButtonTextOnly);
					add->setFocusPolicy(Qt::StrongFocus);
					add->setText(tr("Add"));
					add->setToolTip(tr("Add this draft to your review. It is sent when you submit."));
					add->setAccessibleName(tr("Add to review: %1").arg(said));
					connect(add, &QToolButton::clicked, this, [this, id = draft.Id] {
						if (OutsideAdd) {
							OutsideAdd({ id });
						}
					});
					across->addWidget(add, 0, Qt::AlignVCenter);
				} else {
					auto* const column = new QVBoxLayout{ };
					column->setContentsMargins(0, 0, 0, 0);
					column->setSpacing(1);
					column->addWidget(open);
					auto* const why = new QLabel{ draft.Why, row };
					why->setObjectName(QStringLiteral("wholeReviewOutsideWhy"));
					why->setWordWrap(true);
					why->setTextFormat(Qt::PlainText);
					why->setContentsMargins(6, 0, 0, 2);
					why->setForegroundRole(QPalette::PlaceholderText);
					column->addWidget(why);
					across->addLayout(column, 1);
					open->setAccessibleDescription(draft.Why);
				}
				// RFC-BPR-0127, owner look v004. The row's state is the same
				// control every comment of mine has: Draft is on, and Local
				// keeps it only on this computer (it leaves this list).
				auto* const state = new comment_state_toggle{ QPalette::Window, row };
				state->setObjectName(QStringLiteral("wholeReviewOutsideState"));
				state->local_button()->setObjectName(QStringLiteral("wholeReviewOutsideLocal"));
				state->draft_button()->setObjectName(QStringLiteral("wholeReviewOutsideDraft"));
				state->set_names(tr("Keep local: %1").arg(said), tr("Draft, not in your review"));
				state->set_local(static_cast<bool>(OutsideKeepLocal), tr("Keep it only on this computer"));
				state->set_draft(true, tr("Draft, not in your review"));
				state->set_state(comment_state_toggle::state::draft);
				state->LocalChosen = [this, draft] {
					if (OutsideKeepLocal) {
						OutsideKeepLocal(draft);
					}
				};
				across->addWidget(state, 0, Qt::AlignVCenter);
				OutsideRowWords.push_back(said);
				OutsideRows->addWidget(row);
			}
			for (auto* const open : made) {
				open->set_columns(fileColumn, linesColumn, code);
			}
		}
		const auto addable = static_cast<std::size_t>(std::ranges::count_if(drafts, &outside_draft::Addable));
		OutsideHeading->setText(drafts.size() == 1U ? tr("1 draft isn't in this review") : tr("%1 drafts aren't in this review").arg(drafts.size()));
		OutsideAddAll->setVisible(addable > 1U || (addable == 1U && drafts.size() > 1U));
		OutsideAddAll->setEnabled(addable != 0U && static_cast<bool>(OutsideAdd));
		OutsideAddAll->setToolTip(addable == drafts.size() ? tr("Add every draft listed here to your review.")
														   : tr("Add the %1 drafts a review can take; the rest stay saved as they are.").arg(addable));
		OutsideAddAll->setAccessibleName(tr("Add all %1 to your review").arg(addable));
		Outside->setVisible(!drafts.empty());
		OutsideRule->setVisible(!drafts.empty() && Pending->isVisibleTo(this));
		const auto local = writing ? LocalCount : 0U;
		const auto words = local == 1U ? tr("1 local comment stays on this computer") : tr("%1 local comments stay on this computer").arg(local);
		LocalLabel->setText(words);
		LocalLabel->setAccessibleName(words);
		LocalShowButton->setAccessibleName(tr("Show your local comments in Threads"));
		LocalLine->setVisible(local != 0U);
	}

	void review_submission_editor::set_outside_keep_local(std::function<void(const outside_draft&)> aKeepLocal)
	{
		OutsideKeepLocal = std::move(aKeepLocal);
		// Rows already listed offer Local once there is somewhere to send it.
		for (auto* const state : Outside->findChildren<QWidget*>(QStringLiteral("wholeReviewOutsideState"))) {
			static_cast<comment_state_toggle*>(state)->set_local(static_cast<bool>(OutsideKeepLocal), tr("Keep it only on this computer"));
		}
	}

	void review_submission_editor::set_local_count(const std::size_t aCount)
	{
		if (LocalCount == aCount) {
			return;
		}
		LocalCount = aCount;
		present_outside();
	}

	void review_submission_editor::set_local_show(std::function<void()> aShow)
	{
		LocalShow = std::move(aShow);
	}

	auto review_submission_editor::local_line() const noexcept -> QWidget* { return LocalLine; }
	auto review_submission_editor::local_line_label() const noexcept -> QLabel* { return LocalLabel; }
	auto review_submission_editor::local_show_button() const noexcept -> QToolButton* { return LocalShowButton; }
	auto review_submission_editor::body_editor() const noexcept -> QPlainTextEdit* { return Body; }
	auto review_submission_editor::disposition_button(core::review_disposition aDisposition) const noexcept -> QToolButton* { return Decisions[decision_index(aDisposition)]; }
	auto review_submission_editor::preflight_button() const noexcept -> QToolButton* { return Preflight; }
	auto review_submission_editor::preflight_menu() const noexcept -> QMenu* { return PreflightMenu; }
	auto review_submission_editor::submit_action() const noexcept -> QAction* { return Submit; }
	auto review_submission_editor::discard_action() const noexcept -> QAction* { return Discard; }
	auto review_submission_editor::reconcile_action() const noexcept -> QAction* { return Reconcile; }
	auto review_submission_editor::status_label() const noexcept -> QLabel* { return Status; }
	auto review_submission_editor::unknown_reason_label() const noexcept -> QLabel* { return UnknownReason; }
	auto review_submission_editor::waiting_panel() const noexcept -> QWidget* { return Waiting; }
	auto review_submission_editor::sending_progress() const noexcept -> QWidget* { return Sending; }
	auto review_submission_editor::retry_button() const noexcept -> QToolButton* { return RetryButton; }
	auto review_submission_editor::waiting_title_label() const noexcept -> QLabel* { return WaitingTitle; }
	auto review_submission_editor::waiting_assurance_label() const noexcept -> QLabel* { return WaitingAssure; }
	auto review_submission_editor::reconcile_button() const noexcept -> QToolButton* { return ReconcileButton; }
	auto review_submission_editor::target_editor() const noexcept -> QTextEdit* { return Target; }
	auto review_submission_editor::shown_draft() const noexcept -> const std::optional<core::review_submission_draft>& { return Draft; }
	auto review_submission_editor::shown_projection() const noexcept -> const review_submission_editor_projection& { return Shown; }
}
