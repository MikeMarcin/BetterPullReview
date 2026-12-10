#include "bpr/qt/replies_sheet.hpp"

#include "agent_card_frame.hpp"
#include "bpr/core/feedback_convention.hpp"
#include "bpr/core/feedback_conversation.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/code_sample_painter.hpp"
#include "bpr/qt/feedback_label_marks.hpp"
#include "bpr/qt/identity_avatar.hpp"
#include "bpr/qt/keyboard_focus_ring.hpp"
#include "bpr/qt/quiet_push_button.hpp"
#include "conversation_preview.hpp"

#include <QApplication>
#include <QEvent>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QFontMetricsF>
#include <QFrame>
#include <QGraphicsOpacityEffect>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLinearGradient>
#include <QMetaObject>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QStringList>
#include <QTextEdit>
#include <QTextLayout>
#include <QTextOption>
#include <QVBoxLayout>
#include <QVariant>

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <span>
#include <utility>
#include <vector>

/// \file
/// \brief RFC-BPR-0145 AC07 ([[BPR-2573]]). The replies sheet's widgets.
///
/// \details A reply reads top to bottom as it was written: who raised the
/// conversation and where, their comment, the code it is on, then the draft.
/// Everything a card draws is aligned on one edge, the first letter of the
/// name, so the avatar alone stands in the margin and the eye runs down one
/// line from the comment through the code to the reply. The code is the
/// comparison's own (code ground, gutter, code font, syntax colours); the
/// reply is the one field on the card, sunk into it, and the only part that
/// takes the keyboard's ring.
namespace bpr::qt {
	namespace {
		using agent_card::mixed;

		/// The card's column: the avatar, then the one edge everything else
		/// is aligned on.
		constexpr auto avatar_side = 26;
		constexpr auto avatar_gap  = 10;
		/// The corners of the code and of the reply's field, inside the
		/// card's own eight.
		constexpr auto inner_corner = 6.0;
		/// How much quieter a held-back reply's code and avatar are drawn.
		constexpr auto held_strength = 0.5;

		[[nodiscard]] auto text_of(const std::string& aText) -> QString
		{
			return QString::fromUtf8(aText.data(), static_cast<qsizetype>(aText.size()));
		}

		[[nodiscard]] auto bytes_of(const std::string& aText) -> std::span<const std::uint8_t>
		{
			return { reinterpret_cast<const std::uint8_t*>(aText.data()), aText.size() };
		}

		[[nodiscard]] auto dark(const QWidget& aWidget) -> bool
		{
			return aWidget.palette().color(QPalette::Window).lightness() < 128;
		}

		[[nodiscard]] auto login_words(const std::string& aLogin) -> QString
		{
			return aLogin.empty() ? replies_sheet::tr("Someone") : text_of(aLogin);
		}

		[[nodiscard]] auto disposition_words(const core::feedback_disposition aDisposition) -> QString
		{
			switch (aDisposition) {
			case core::feedback_disposition::fix:                  return replies_sheet::tr("Fix");
			case core::feedback_disposition::reply_only:           return replies_sheet::tr("Reply only");
			case core::feedback_disposition::wont_change:          return replies_sheet::tr("Won't change");
			case core::feedback_disposition::already_addressed:    return replies_sheet::tr("Already addressed");
			case core::feedback_disposition::not_from_this_change: return replies_sheet::tr("Not from this change");
			}
			return { };
		}

		/// The chip's ink: fixing is the green of a change made, a reply the
		/// teal of an answer, declining and the rest the quiet ink.
		[[nodiscard]] auto disposition_ink(const core::feedback_disposition aDisposition, const QWidget& aWidget) -> QColor
		{
			const auto night = dark(aWidget);
			switch (aDisposition) {
			case core::feedback_disposition::fix:               return night ? QColor{ 63, 185, 80 } : QColor{ 26, 127, 55 };
			case core::feedback_disposition::reply_only:        return night ? QColor{ 57, 197, 207 } : QColor{ 10, 116, 128 };
			case core::feedback_disposition::already_addressed: return night ? QColor{ 88, 166, 255 } : QColor{ 9, 105, 218 };
			case core::feedback_disposition::wont_change:
			case core::feedback_disposition::not_from_this_change:
				break;
			}
			return aWidget.palette().color(QPalette::PlaceholderText);
		}

		[[nodiscard]] auto quiet(const QString& aText, QWidget* aParent, const QString& aName) -> QLabel*
		{
			auto* const label = new QLabel{ aText, aParent };
			label->setObjectName(aName);
			label->setTextFormat(Qt::PlainText);
			label->setForegroundRole(QPalette::PlaceholderText);
			return label;
		}

		/// \p aFont a step smaller, for what stands beside the words a card
		/// is read for. Relative, so it follows the interface's size.
		[[nodiscard]] auto smaller(QFont aFont) -> QFont
		{
			aFont.setPointSizeF(aFont.pointSizeF() * 0.92);
			return aFont;
		}

		[[nodiscard]] auto stronger(QFont aFont) -> QFont
		{
			aFont.setWeight(QFont::DemiBold);
			return aFont;
		}

		/// \brief Stands \p aLesser's words on \p aGreater's baseline in a row
		/// that sets both on its foot: the smaller font's shallower descent
		/// is made up under it.
		void share_baseline(const QLabel& aGreater, QLabel& aLesser)
		{
			const auto drop = QFontMetrics{ aGreater.font() }.descent() - QFontMetrics{ aLesser.font() }.descent();
			aLesser.setContentsMargins(0, 0, 0, std::max(0, drop));
		}

		[[nodiscard]] auto role_colour(const code_role_colors& aColours, const core::appearance_role aRole, const QColor& aOtherwise) -> QColor
		{
			const auto& colour = aColours[static_cast<std::size_t>(aRole)];
			return colour.isValid() ? colour : aOtherwise;
		}

		/// \brief A state said in a word inside an outline of its own ink:
		/// the item's disposition, and Held back.
		/// \details Painted, not styled: the outline and the word take one
		/// colour, which the card picks again when the theme changes.
		class state_pill final : public QLabel
		{
		public:
			state_pill(const QString& aName, QWidget* aParent)
				: QLabel{ aParent }
			{
				setObjectName(aName);
				setTextFormat(Qt::PlainText);
				setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
			}

			void set_ink(const QColor& aInk)
			{
				if (Ink != aInk) {
					Ink = aInk;
					update();
				}
			}

			[[nodiscard]] auto sizeHint() const -> QSize override
			{
				const auto metrics = QFontMetricsF{ font() };
				const auto height  = static_cast<int>(std::ceil(metrics.height())) + 4;
				return { static_cast<int>(std::ceil(metrics.horizontalAdvance(text()))) + height, height };
			}
			[[nodiscard]] auto minimumSizeHint() const -> QSize override { return sizeHint(); }

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto ink = Ink.isValid() ? Ink : palette().color(QPalette::Active, QPalette::PlaceholderText);
				const auto box = QRectF{ rect() }.adjusted(0.5, 0.5, -0.5, -0.5);
				painter.setPen(QPen{ ink, 1.0 });
				painter.setBrush(Qt::NoBrush);
				painter.drawRoundedRect(box, box.height() / 2.0, box.height() / 2.0);
				painter.setFont(font());
				painter.drawText(rect(), Qt::AlignCenter, text());
			}

		private:
			QColor Ink;
		};

		/// \brief Where the conversation is, on one line: a path too long for
		/// the row loses its middle, never its file name or its line.
		/// `text()` stays whole, and the tooltip says it all.
		class place_label final : public QLabel
		{
		public:
			explicit place_label(QWidget* aParent)
				: QLabel{ aParent }
			{
				setObjectName(QStringLiteral("repliesSheetPlace"));
				setTextFormat(Qt::PlainText);
				setForegroundRole(QPalette::PlaceholderText);
				setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
			}

			[[nodiscard]] auto minimumSizeHint() const -> QSize override { return { 1, QLabel::minimumSizeHint().height() }; }

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.setPen(palette().color(foregroundRole()));
				painter.setFont(font());
				const auto shown = fontMetrics().elidedText(text(), Qt::ElideMiddle, contentsRect().width());
				painter.drawText(contentsRect(), static_cast<int>(Qt::AlignVCenter | Qt::AlignLeft) | Qt::TextSingleLine, shown);
			}
		};

		/// \brief How an excerpt is drawn: the theme's role colours, the code
		/// font and its tab stops.
		struct code_dress
		{
			code_role_colors Colours{ };
			QFont            Font;
			qreal            TabStop = 0.0;
		};

		/// \brief The code a conversation is on, drawn as the comparison
		/// draws it: the theme's code ground and gutter, the code font, each
		/// token in its role's colour, and the commented line under the
		/// thread marks' amber.
		/// \details The colours of a token are the classifier's: the excerpt
		/// asks for its text by its file's path (`request`) and takes the
		/// spans published for exactly that text and path (`take`), through
		/// `code_syntax_format_ranges_at`, as a suggestion's rows do. It lays
		/// each line out once and never wraps one: a line longer than the
		/// column fades out at its edge, so the sheet keeps its width.
		class code_excerpt final : public QWidget
		{
		public:
			explicit code_excerpt(QWidget* aParent)
				: QWidget{ aParent }
			{
				setObjectName(QStringLiteral("repliesSheetCode"));
				setAccessibleName(replies_sheet::tr("The code the comment is on"));
				setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
			}

			void set_code(const std::string& aPath, const std::vector<core::reply_code_line>& aLines)
			{
				if (Path == aPath && Lines == aLines && Text != nullptr) {
					return;
				}
				Path      = aPath;
				Lines     = aLines;
				auto text = std::string{ };
				Starts.clear();
				for (const auto& line : Lines) {
					if (!Starts.empty()) {
						text += '\n';
					}
					Starts.push_back(text.size());
					text += line.Text;
				}
				Text       = std::make_shared<const std::string>(std::move(text));
				Classified = classify_text_lines(bytes_of(*Text), nullptr);
				auto said  = QStringList{ };
				for (const auto& line : Lines) {
					said.push_back(replies_sheet::tr("Line %1: %2").arg(line.Number).arg(text_of(line.Text).trimmed()));
				}
				setAccessibleDescription(said.join(QLatin1Char{ '\n' }));
				lay_out();
			}

			void set_dress(code_dress aDress)
			{
				Dress = std::move(aDress);
				lay_out();
			}

			void set_held(const bool aHeld)
			{
				if (Held != aHeld) {
					Held = aHeld;
					update();
				}
			}

			/// \brief What to ask the highlighter: this text, read as its
			/// file's language, borrowing the names the file's own
			/// classification gave ([[BPR-2351]]).
			[[nodiscard]] auto request() const -> std::optional<application::markdown_code_syntax_request>
			{
				if (Lines.empty() || Path.empty() || Text == nullptr) {
					return std::nullopt;
				}
				return application::markdown_code_syntax_request{ .Selector = Path, .Text = Text, .Anchor = Path };
			}

			/// \brief Takes the spans of this excerpt's text and path, the
			/// first or a newer one; any other answer is not this excerpt's.
			auto take(const application::markdown_code_syntax_publication& aSpans) -> bool
			{
				if (Text == nullptr || !aSpans.Text || !aSpans.Spans || aSpans.Selector != Path || aSpans.Anchor != Path || *aSpans.Text != *Text || Classified.Spans == aSpans.Spans) {
					return false;
				}
				Classified.Spans = aSpans.Spans;
				lay_out();
				return true;
			}

			[[nodiscard]] auto coloured_tokens() const noexcept -> std::size_t { return Coloured; }

			[[nodiscard]] auto sizeHint() const -> QSize override
			{
				return { 320, static_cast<int>(std::ceil(2.0 * edge + static_cast<qreal>(Lines.size()) * row_height())) };
			}
			[[nodiscard]] auto minimumSizeHint() const -> QSize override { return { 1, sizeHint().height() }; }

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				if (Rows.empty()) {
					return;
				}
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				if (Held) {
					painter.setOpacity(held_strength);
				}
				const auto ground  = role_colour(Dress.Colours, core::appearance_role::code_background, palette().color(QPalette::Active, QPalette::Base));
				const auto ink     = role_colour(Dress.Colours, core::appearance_role::syntax_normal, palette().color(QPalette::Active, QPalette::Text));
				const auto margin  = role_colour(Dress.Colours, core::appearance_role::code_gutter_background, ground);
				const auto numbers = role_colour(Dress.Colours, core::appearance_role::code_line_number_text, mixed(ground, ink, 0.5));
				// The thread marks' amber, by the ground it is laid on.
				const auto amber  = ground.lightness() < 128 ? QColor{ 0xE3, 0xB3, 0x41 } : QColor{ 0xC3, 0x8A, 0x10 };
				const auto washed = mixed(ground, amber, 0.16);
				const auto box    = QRectF{ rect() }.adjusted(0.5, 0.5, -0.5, -0.5);
				auto       shape  = QPainterPath{ };
				shape.addRoundedRect(box, inner_corner, inner_corner);

				painter.save();
				painter.setClipPath(shape);
				painter.fillRect(rect(), ground);
				const auto gutter = gutter_width();
				const auto tall   = row_height();
				painter.fillRect(QRectF{ 0.0, 0.0, gutter, static_cast<qreal>(height()) }, margin);
				auto plain     = std::vector<code_gutter_row>{ };
				auto commented = std::vector<code_gutter_row>{ };
				for (std::size_t index = 0U; index < Lines.size(); ++index) {
					const auto top = edge + static_cast<qreal>(index) * tall;
					if (Lines[index].Commented) {
						painter.fillRect(QRectF{ 0.0, top, static_cast<qreal>(width()), tall }, washed);
						painter.fillRect(QRectF{ 0.0, top, bracket, tall }, amber);
						commented.push_back({ .Top = top, .Height = tall, .Number = Lines[index].Number });
					} else {
						plain.push_back({ .Top = top, .Height = tall, .Number = Lines[index].Number });
					}
				}
				painter.setFont(Dress.Font);
				const auto column = QRectF{ 0.0, 0.0, gutter, static_cast<qreal>(height()) };
				paint_code_gutter(painter, column, plain, QColor{ }, numbers);
				// The commented line's number in the code's own ink: it is
				// the line the place above names.
				paint_code_gutter(painter, column, commented, QColor{ }, ink);

				const auto left  = gutter + lead;
				const auto right = static_cast<qreal>(width()) - trail;
				painter.setClipRect(QRectF{ left, 0.0, std::max(0.0, right - left), static_cast<qreal>(height()) }, Qt::IntersectClip);
				painter.setPen(ink);
				for (std::size_t index = 0U; index < Rows.size(); ++index) {
					const auto& row = Rows[index];
					const auto  top = edge + static_cast<qreal>(index) * tall;
					row.Layout->draw(&painter, QPointF{ left, top + (tall - row.Height) / 2.0 });
					if (row.Width > right - left) {
						// Longer than the column: it fades out, not cut mid-glyph.
						const auto under = Lines[index].Commented ? washed : ground;
						auto       clear = under;
						clear.setAlpha(0);
						auto fade = QLinearGradient{ QPointF{ right - fade_width, 0.0 }, QPointF{ right, 0.0 } };
						fade.setColorAt(0.0, clear);
						fade.setColorAt(1.0, under);
						painter.fillRect(QRectF{ right - fade_width, top, fade_width, tall }, fade);
					}
				}
				painter.restore();

				painter.setPen(QPen{ mixed(ground, ink, 0.16), 1.0 });
				painter.setBrush(Qt::NoBrush);
				painter.drawRoundedRect(box, inner_corner, inner_corner);
			}

		private:
			struct row
			{
				std::unique_ptr<QTextLayout> Layout;
				qreal                        Width  = 0.0;
				qreal                        Height = 0.0;
			};

			/// Room above the first line and under the last.
			static constexpr auto edge = 5.0;
			/// The commented line's bracket, at the excerpt's left edge.
			static constexpr auto bracket = 3.0;
			/// From the gutter to the code, and from the code to the edge.
			static constexpr auto lead       = 12.0;
			static constexpr auto trail      = 10.0;
			static constexpr auto fade_width = 32.0;

			[[nodiscard]] auto row_height() const -> qreal { return std::ceil(QFontMetricsF{ Dress.Font }.lineSpacing()) + 3.0; }

			[[nodiscard]] auto gutter_width() const -> qreal
			{
				const auto widest = Lines.empty() ? 0U : std::ranges::max(Lines, { }, &core::reply_code_line::Number).Number;
				const auto digits = QString::number(widest).size();
				// The gutter painter keeps six pixels right of the numbers.
				return 12.0 + QFontMetricsF{ Dress.Font }.horizontalAdvance(QString(digits, QLatin1Char('0'))) + 6.0;
			}

			void lay_out()
			{
				Rows.clear();
				Coloured    = 0U;
				auto option = QTextOption{ };
				option.setWrapMode(QTextOption::NoWrap);
				option.setTabStopDistance(Dress.TabStop > 0.0 ? Dress.TabStop : 4.0 * QFontMetricsF{ Dress.Font }.horizontalAdvance(QLatin1Char{ ' ' }));
				for (std::size_t index = 0U; index < Lines.size(); ++index) {
					const auto& line    = Lines[index];
					auto        made    = row{ .Layout = std::make_unique<QTextLayout>(text_of(line.Text), Dress.Font) };
					const auto  formats = code_syntax_format_ranges_at(Classified, Starts[index], bytes_of(line.Text), Dress.Colours);
					Coloured += static_cast<std::size_t>(formats.size());
					made.Layout->setTextOption(option);
					made.Layout->setFormats(formats);
					made.Layout->beginLayout();
					if (auto laid = made.Layout->createLine(); laid.isValid()) {
						laid.setLineWidth(1.0e6);
						laid.setPosition(QPointF{ 0.0, 0.0 });
						made.Width  = laid.naturalTextWidth();
						made.Height = laid.height();
					}
					made.Layout->endLayout();
					Rows.push_back(std::move(made));
				}
				updateGeometry();
				update();
			}

			std::string                        Path;
			std::vector<core::reply_code_line> Lines;
			/// The excerpt's lines joined by LF, as it is asked about, and
			/// where each begins in it.
			std::shared_ptr<const std::string> Text;
			std::vector<std::uint64_t>         Starts;
			classified_text                    Classified;
			code_dress                         Dress;
			std::vector<row>                   Rows;
			std::size_t                        Coloured = 0U;
			bool                               Held     = false;
		};

		/// \brief The reply's field: the one sunken part of a card, which
		/// takes the keyboard's ring while the reply is being written.
		class draft_field final : public QWidget
		{
		public:
			explicit draft_field(QWidget* aParent)
				: QWidget{ aParent }
			{
				setObjectName(QStringLiteral("repliesSheetDraft"));
			}

			/// The editor whose keyboard the ring follows.
			QTextEdit* Editor = nullptr;

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto base    = palette().color(QPalette::Active, QPalette::Base);
				const auto window  = palette().color(QPalette::Active, QPalette::Window);
				const auto ink     = palette().color(QPalette::Active, QPalette::Text);
				const auto writing = Editor != nullptr && Editor->hasFocus();
				// A well in the card, down to the sheet's own ground; the
				// card's ground again, in the window's focus ring, while it
				// is written in.
				painter.setBrush(writing ? base : window);
				if (writing) {
					const auto half = focus_ring_width / 2.0;
					painter.setPen(QPen{ focus_ring_colour(palette(), QPalette::Base), focus_ring_width });
					painter.drawRoundedRect(QRectF{ rect() }.adjusted(half, half, -half, -half), inner_corner, inner_corner);
				} else {
					painter.setPen(QPen{ mixed(base, ink, 0.16), 1.0 });
					painter.drawRoundedRect(QRectF{ rect() }.adjusted(0.5, 0.5, -0.5, -0.5), inner_corner, inner_corner);
				}
			}
		};

		/// \brief The reply's words, as tall as they are at the field's width.
		class reply_editor final : public QTextEdit
		{
		public:
			using QTextEdit::QTextEdit;
			/// Called when its width, and so its words' height, changed.
			std::function<void()> Widened;

		protected:
			void resizeEvent(QResizeEvent* aEvent) override
			{
				QTextEdit::resizeEvent(aEvent);
				if (aEvent->size().width() != aEvent->oldSize().width() && Widened) {
					Widened();
				}
			}
		};

		/// \brief How much of a comment's start is its Conventional Comments
		/// header ("question:", "nitpick (style):"), which a closed note sets
		/// in semibold; nothing for a body without one.
		[[nodiscard]] auto header_length_of(const std::string& aBody) -> qsizetype
		{
			const auto segment = core::published_feedback_segment(aBody);
			if (segment.Managed) {
				return 0;
			}
			const auto annotation = core::recognize_feedback_body(aBody, segment);
			if (annotation.Status != core::feedback_prefix_status::recognized || !annotation.Header.has_value()) {
				return 0;
			}
			return std::max<qsizetype>(0, feedback_text_index(aBody, annotation.Header->End));
		}

		/// \brief The comment answered, as a closed note shows a comment: its
		/// first paragraph's words, its header in semibold, inline code in
		/// the code font on a ground of its own, and a word for each block
		/// that is not words ("Suggestion", "C++"). Cut to a reading length.
		[[nodiscard]] auto answered_words(const core::reply_view_entry& aEntry, const QWidget& aCard, const QFont& aCode) -> QString
		{
			if (aEntry.AnsweredBody.empty()) {
				return { };
			}
			constexpr auto most    = qsizetype{ 360 };
			auto           preview = detail::preview_of(text_of(aEntry.AnsweredBody), header_length_of(aEntry.AnsweredBody));
			if (preview.Text.size() > most) {
				const auto space = preview.Text.lastIndexOf(QLatin1Char{ ' ' }, most);
				preview.Text     = preview.Text.left(space > most / 2 ? space : most).trimmed();
				preview.Omitted  = true;
			}
			const auto base  = aCard.palette().color(QPalette::Active, QPalette::Base);
			const auto ink   = aCard.palette().color(QPalette::Active, QPalette::Text);
			const auto code  = QStringLiteral("<span style=\"font-family:'%1'; font-size:%2pt; background-color:%3;\">")
								   .arg(aCode.family().toHtmlEscaped())
								   .arg(aCard.font().pointSizeF() * 0.94, 0, 'f', 2)
								   .arg(mixed(base, ink, 0.08).name());
			auto       words = QString{ };
			// Someone else spoke last: the comment answered is theirs.
			if (aEntry.AnsweredAuthor != aEntry.RaisedBy) {
				words += QStringLiteral("<span style=\"font-weight:600;\">%1:</span> ").arg(login_words(aEntry.AnsweredAuthor).toHtmlEscaped());
			}
			for (const auto& run : detail::preview_runs(preview)) {
				const auto text = run.Text.toHtmlEscaped();
				if (run.Code) {
					words += code + text + QStringLiteral("</span>");
				} else if (run.Strong) {
					words += QStringLiteral("<span style=\"font-weight:600;\">") + text + QStringLiteral("</span>");
				} else {
					words += text;
				}
			}
			if (preview.Omitted && !preview.Text.endsWith(QChar{ 0x2026 })) {
				words += QChar{ 0x2026 };
			}
			if (!preview.Tokens.isEmpty()) {
				words += QStringLiteral("%1<span style=\"color:%2;\">%3</span>")
							 .arg(preview.Text.isEmpty() ? QString{ } : QStringLiteral("&nbsp; "), aCard.palette().color(QPalette::Active, QPalette::PlaceholderText).name(),
								  preview.Tokens.join(QStringLiteral(", ")).toHtmlEscaped());
			}
			return words;
		}

		/// Sends unsaved words when the keyboard leaves the reply, and draws
		/// the field's ring as it comes and goes.
		class focus_filter final : public QObject
		{
		public:
			focus_filter(QObject* aParent, QWidget* aField, std::function<void()> aOnLeave)
				: QObject(aParent)
				, Field(aField)
				, OnLeave(std::move(aOnLeave))
			{
			}

		protected:
			auto eventFilter(QObject* aWatched, QEvent* aEvent) -> bool override
			{
				if (aEvent->type() == QEvent::FocusOut && OnLeave) {
					OnLeave();
				}
				if (aEvent->type() == QEvent::FocusIn || aEvent->type() == QEvent::FocusOut) {
					Field->update();
				}
				return QObject::eventFilter(aWatched, aEvent);
			}

		private:
			QWidget*              Field = nullptr;
			std::function<void()> OnLeave;
		};
	} // namespace

	/// The theme as last handed, or nothing yet.
	struct replies_sheet::look
	{
		std::optional<code_role_colors> Colours;
		std::optional<QFont>            CodeFont;
		qreal                           TabStop = 0.0;

		[[nodiscard]] auto dress_for(const QWidget& aWidget) const -> code_dress
		{
			return code_dress{
				.Colours = Colours ? *Colours : code_role_colors_of(builtin_appearance_palette(dark(aWidget) ? core::appearance_variant::dark : core::appearance_variant::light)),
				.Font    = CodeFont ? *CodeFont : QFontDatabase::systemFont(QFontDatabase::FixedFont),
				.TabStop = TabStop,
			};
		}
	};

	struct replies_sheet::card
	{
		core::reply_view_entry Entry;
		agent_card::rounded*   Frame       = nullptr;
		identity_avatar_view*  Avatar      = nullptr;
		QLabel*                Author      = nullptr;
		place_label*           Place       = nullptr;
		state_pill*            Disposition = nullptr;
		QLabel*                Answered    = nullptr;
		code_excerpt*          Code        = nullptr;
		draft_field*           Draft       = nullptr;
		QLabel*                DraftLabel  = nullptr;
		state_pill*            Held        = nullptr;
		reply_editor*          Editor      = nullptr;
		quiet_push_button*     Hold        = nullptr;
		quiet_push_button*     Discard     = nullptr;
	};

	replies_sheet::replies_sheet(QWidget* aParent)
		: QWidget(aParent)
		, Look(std::make_unique<look>())
	{
		setObjectName(QStringLiteral("repliesSheet"));
		setAccessibleName(tr("Replies"));
		// Hung from the window's top edge: its sides and rounded foot are
		// painted here, so nothing under it fills the corners.
		auto* const column = new QVBoxLayout{ this };
		column->setContentsMargins(1, 0, 1, 1);
		column->setSpacing(0);

		// The sheet's head: its name, what it holds and what will be sent, Done.
		Head = new QWidget{ this };
		Head->setObjectName(QStringLiteral("repliesSheetHead"));
		Head->setAutoFillBackground(true);
		Head->setBackgroundRole(QPalette::Base);
		auto* const headRow = new QHBoxLayout{ Head };
		headRow->setContentsMargins(20, 12, 14, 12);
		headRow->setSpacing(12);
		Title = new QLabel{ tr("Replies"), Head };
		Title->setObjectName(QStringLiteral("repliesSheetTitle"));
		headRow->addWidget(Title, 0, Qt::AlignBottom);
		Summary = quiet(QString{ }, Head, QStringLiteral("repliesSheetSummary"));
		Summary->setWordWrap(true);
		headRow->addWidget(Summary, 1, Qt::AlignBottom);
		// A face it paints from the palette: the platform's bezel wears the
		// system's appearance, which a theme of the other lightness does not.
		DoneButton = new quiet_push_button{ tr("Done"), Head };
		DoneButton->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		DoneButton->setObjectName(QStringLiteral("repliesSheetDone"));
		DoneButton->setToolTip(tr("Close the replies. What you wrote is kept; nothing is sent."));
		connect(DoneButton, &QPushButton::clicked, this, [this] {
			commit_edits();
			if (Dispatch.Done) {
				Dispatch.Done();
			}
		});
		headRow->addWidget(DoneButton, 0, Qt::AlignVCenter);
		column->addWidget(Head);
		auto* const rule = new QFrame{ this };
		rule->setFrameShape(QFrame::HLine);
		rule->setFrameShadow(QFrame::Plain);
		rule->setForegroundRole(QPalette::Mid);
		column->addWidget(rule);

		auto* const scroll = new QScrollArea{ this };
		scroll->setObjectName(QStringLiteral("repliesSheetScroll"));
		scroll->setWidgetResizable(true);
		scroll->setFrameShape(QFrame::NoFrame);
		scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		Cards = new QWidget{ scroll };
		Cards->setObjectName(QStringLiteral("repliesSheetCards"));
		CardColumn = new QVBoxLayout{ Cards };
		CardColumn->setContentsMargins(20, 16, 20, 20);
		CardColumn->setSpacing(12);
		Empty = quiet(tr("No draft replies on this pull request. A reply you write in a conversation shows here, ready to read with the rest."), Cards,
					  QStringLiteral("repliesSheetEmpty"));
		Empty->setWordWrap(true);
		CardColumn->addWidget(Empty);
		CardColumn->addStretch(1);
		scroll->setWidget(Cards);
		// What it holds growing or shrinking is told to whoever places it.
		Viewport = scroll->viewport();
		Cards->installEventFilter(this);
		Viewport->installEventFilter(this);
		// The sheet's own ground shows through, down to its rounded foot.
		Cards->setAutoFillBackground(false);
		scroll->viewport()->setAutoFillBackground(false);
		column->addWidget(scroll, 1);
		dress_head();
	}

	replies_sheet::~replies_sheet() = default;

	auto replies_sheet::fitting_height(const int aWidth) const -> int
	{
		const auto margins = layout()->contentsMargins();
		const auto inner   = std::max(aWidth - margins.left() - margins.right(), 0);
		const auto replies = CardColumn->hasHeightForWidth() ? CardColumn->totalHeightForWidth(inner) : CardColumn->totalSizeHint().height();
		// Laid out at this width, what stands round the replies is measured:
		// all of the sheet that is not their room.
		if (width() == aWidth && Viewport->height() > 0 && Viewport->height() < height()) {
			return height() - Viewport->height() + replies;
		}
		// Before that, the head and its rule by their hints and the edge
		// under them; the first layout corrects it.
		auto around = margins.top() + margins.bottom();
		for (auto index = 0; index + 1 < layout()->count(); ++index) {
			const auto* const item = layout()->itemAt(index);
			around += item->hasHeightForWidth() ? item->heightForWidth(inner) : item->sizeHint().height();
		}
		return around + replies;
	}

	void replies_sheet::queue_refit()
	{
		if (!Refit || RefitQueued) {
			return;
		}
		// After this turn's layout, once for however many replies changed.
		RefitQueued = true;
		QMetaObject::invokeMethod(
			this,
			[this] {
				RefitQueued = false;
				if (Refit) {
					Refit();
				}
			},
			Qt::QueuedConnection);
	}

	void replies_sheet::set_refit(std::function<void()> aRefit)
	{
		Refit = std::move(aRefit);
	}

	auto replies_sheet::eventFilter(QObject* const aWatched, QEvent* const aEvent) -> bool
	{
		// What the replies need changed, or the room they were given did.
		if ((aWatched == Cards && aEvent->type() == QEvent::LayoutRequest) || (aWatched == Viewport && aEvent->type() == QEvent::Resize)) {
			queue_refit();
		}
		return QWidget::eventFilter(aWatched, aEvent);
	}

	void replies_sheet::set_dispatch(dispatch aDispatch)
	{
		Dispatch = std::move(aDispatch);
	}

	auto replies_sheet::summary() const -> QString
	{
		return Summary->text();
	}

	void replies_sheet::dress_head()
	{
		auto titleFont = font();
		titleFont.setPointSizeF(titleFont.pointSizeF() * 1.25);
		titleFont.setWeight(QFont::DemiBold);
		Title->setFont(titleFont);
		share_baseline(*Title, *Summary);
		// Done at its words' height with room either side, not the height
		// the platform's bezel would take.
		DoneButton->setFixedHeight(QFontMetrics{ DoneButton->font() }.height() + 10);
		DoneButton->setMinimumWidth(DoneButton->sizeHint().width() + 16);
	}

	void replies_sheet::present(const core::replies_view& aView, const std::uint64_t aNumber)
	{
		Shown            = aView;
		Number           = aNumber;
		const auto total = static_cast<int>(aView.Entries.size());
		auto       words = Number == 0U ? tr("%n draft replies", nullptr, total) : tr("%n draft replies on #%1", nullptr, total).arg(Number);
		if (total > 0) {
			words += QStringLiteral(": ") + tr("%n will be sent", nullptr, static_cast<int>(aView.ToSend));
			if (aView.HeldBack > 0U) {
				words += QStringLiteral(", ") + tr("%n held back", nullptr, static_cast<int>(aView.HeldBack));
			}
		}
		Summary->setText(words + QLatin1Char{ '.' });
		Empty->setVisible(aView.Entries.empty());

		// Cards no longer listed go; the rest are updated where they are.
		for (auto at = CardsById.begin(); at != CardsById.end();) {
			const auto listed = std::ranges::any_of(aView.Entries, [&](const core::reply_view_entry& aEntry) { return aEntry.Id.value() == at->first; });
			if (listed) {
				++at;
				continue;
			}
			auto* const frame = at->second->Frame;
			CardColumn->removeWidget(frame);
			frame->hide();
			frame->deleteLater();
			at = CardsById.erase(at);
		}
		// In the view's order: taken out of the column and put back, so the
		// widget with the keyboard keeps it.
		for (const auto& [id, held] : CardsById) {
			CardColumn->removeWidget(held->Frame);
		}
		auto index = 1;
		auto asked = std::vector<application::markdown_code_syntax_request>{ };
		for (const auto& entry : aView.Entries) {
			const auto found  = CardsById.find(entry.Id.value());
			auto&      shown  = found == CardsById.end() ? make_card(entry) : *found->second;
			const auto before = shown.Code->request();
			update_card(shown, entry);
			CardColumn->insertWidget(index++, shown.Frame);
			// Code not asked about yet: a new card's, or a card whose code changed.
			if (auto request = shown.Code->request(); request && (found == CardsById.end() || !before || *before->Text != *request->Text || before->Selector != request->Selector)) {
				asked.push_back(std::move(*request));
			}
		}
		if (!asked.empty() && CodeDispatch) {
			CodeDispatch(std::move(asked));
		}
		// Tab walks the replies in the order they are read.
		QWidget* previous = DoneButton;
		for (const auto& entry : aView.Entries) {
			auto& shown = *CardsById.at(entry.Id.value());
			for (QWidget* const next : { static_cast<QWidget*>(shown.Editor), static_cast<QWidget*>(shown.Hold), static_cast<QWidget*>(shown.Discard) }) {
				setTabOrder(previous, next);
				previous = next;
			}
		}
	}

	auto replies_sheet::make_card(const core::reply_view_entry& aEntry) -> card&
	{
		auto  made  = std::make_unique<card>();
		auto& shown = *made;
		shown.Entry = aEntry;
		shown.Frame = new agent_card::rounded{ agent_card::card_look::card, Cards };
		shown.Frame->setObjectName(QStringLiteral("repliesSheetReply"));
		shown.Frame->setProperty("bprDraft", QVariant::fromValue<qulonglong>(aEntry.Id.value()));
		auto* const across = new QHBoxLayout{ shown.Frame };
		across->setContentsMargins(14, 14, 16, 16);
		across->setSpacing(avatar_gap);
		// The avatar alone in the margin; everything else on one edge.
		shown.Avatar = new identity_avatar_view{ avatar_side, shown.Frame };
		shown.Avatar->setObjectName(QStringLiteral("repliesSheetAvatar"));
		across->addWidget(shown.Avatar, 0, Qt::AlignTop);
		auto* const lines = new QVBoxLayout{ };
		lines->setContentsMargins(0, 0, 0, 0);
		lines->setSpacing(0);
		across->addLayout(lines, 1);

		// Who raised it and where, the disposition at the right.
		auto* const top = new QHBoxLayout{ };
		top->setSpacing(8);
		shown.Author = new QLabel{ shown.Frame };
		shown.Author->setObjectName(QStringLiteral("repliesSheetRaisedBy"));
		shown.Author->setTextFormat(Qt::PlainText);
		top->addWidget(shown.Author, 0, Qt::AlignBottom);
		shown.Place = new place_label{ shown.Frame };
		top->addWidget(shown.Place, 1, Qt::AlignBottom);
		shown.Disposition = new state_pill{ QStringLiteral("repliesSheetDisposition"), shown.Frame };
		top->addWidget(shown.Disposition, 0, Qt::AlignVCenter);
		lines->addLayout(top);

		// The comment answered, then the code it is on.
		shown.Answered = new QLabel{ shown.Frame };
		shown.Answered->setObjectName(QStringLiteral("repliesSheetAnswered"));
		shown.Answered->setTextFormat(Qt::RichText);
		shown.Answered->setWordWrap(true);
		// Its height is its words' at the width it is given. Left to its
		// hint, a wrapped label asks for the height of its narrowest column,
		// and the sheet would scroll on into nothing.
		shown.Answered->setMinimumSize(1, 1);
		shown.Answered->setTextInteractionFlags(Qt::TextSelectableByMouse);
		auto wrapped = QSizePolicy{ QSizePolicy::Preferred, QSizePolicy::Minimum };
		wrapped.setHeightForWidth(true);
		shown.Answered->setSizePolicy(wrapped);
		lines->addSpacing(3);
		lines->addWidget(shown.Answered);
		shown.Code = new code_excerpt{ shown.Frame };
		lines->addSpacing(10);
		lines->addWidget(shown.Code);

		// The draft beneath: the card's one field, with its gestures.
		shown.Draft            = new draft_field{ shown.Frame };
		auto* const draftLines = new QVBoxLayout{ shown.Draft };
		draftLines->setContentsMargins(12, 6, 6, 9);
		draftLines->setSpacing(1);
		auto* const draftTop = new QHBoxLayout{ };
		draftTop->setSpacing(4);
		shown.DraftLabel = quiet(tr("Your reply"), shown.Draft, QStringLiteral("repliesSheetDraftLabel"));
		draftTop->addWidget(shown.DraftLabel);
		draftTop->addSpacing(4);
		shown.Held = new state_pill{ QStringLiteral("repliesSheetHeldBack"), shown.Draft };
		shown.Held->setText(tr("Held back"));
		shown.Held->setToolTip(tr("Stays a draft and is not sent with the rest."));
		draftTop->addWidget(shown.Held);
		draftTop->addStretch(1);
		shown.Hold = new quiet_push_button{ tr("Send with the rest"), shown.Draft };
		shown.Hold->setObjectName(QStringLiteral("repliesSheetHold"));
		shown.Discard = new quiet_push_button{ tr("Discard"), shown.Draft };
		shown.Discard->setObjectName(QStringLiteral("repliesSheetDiscard"));
		shown.Discard->setToolTip(tr("Delete this reply. It was never sent."));
		for (auto* const button : { shown.Hold, shown.Discard }) {
			button->setFlat(true);
			button->setCursor(Qt::PointingHandCursor);
			// It keeps the focus policy the platform gives a push button, so
			// Tab reaches it where the platform walks every control and
			// passes to the next reply's words where it walks only text
			// (macOS without full keyboard access).
			// Laid out by the face it paints, not the platform's bezel.
			button->setAttribute(Qt::WA_LayoutUsesWidgetRect);
			draftTop->addWidget(button);
		}
		draftLines->addLayout(draftTop);
		shown.Editor = new reply_editor{ shown.Draft };
		shown.Editor->setObjectName(QStringLiteral("repliesSheetEditor"));
		shown.Editor->setAcceptRichText(false);
		shown.Editor->setTabChangesFocus(true);
		shown.Editor->setFrameShape(QFrame::NoFrame);
		// The field draws the ground and the ring; the words stand on it.
		shown.Editor->viewport()->setAutoFillBackground(false);
		shown.Editor->setAttribute(Qt::WA_MacShowFocusRect, false);
		shown.Editor->document()->setDocumentMargin(2.0);
		shown.Editor->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
		shown.Editor->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		shown.Editor->setAccessibleDescription(tr("Edit the reply here. It is saved when you leave it."));
		shown.Editor->Widened = [this, editor = shown.Editor] { fit_editor(*editor); };
		shown.Draft->Editor   = shown.Editor;
		// The label over the words' first letter.
		draftTop->setContentsMargins(2, 0, 0, 0);
		draftLines->addWidget(shown.Editor);
		lines->addSpacing(10);
		lines->addWidget(shown.Draft);

		const auto id = aEntry.Id;
		connect(shown.Editor->document(), &QTextDocument::contentsChanged, shown.Editor, [this, editor = shown.Editor] { fit_editor(*editor); });
		// Leaving the reply saves its words: the keyboard gone from its words,
		// its Hold back and its Discard (which carry or drop them) together.
		auto* const leave = new focus_filter{ shown.Frame, shown.Draft, [this, id] {
												 const auto found = CardsById.find(id.value());
												 if (found == CardsById.end()) {
													 return;
												 }
												 auto* const next = QApplication::focusWidget();
												 const auto& held = *found->second;
												 if (next != held.Editor && next != held.Hold && next != held.Discard) {
													 commit(*found->second);
												 }
											 } };
		for (QWidget* const part : { static_cast<QWidget*>(shown.Editor), static_cast<QWidget*>(shown.Hold), static_cast<QWidget*>(shown.Discard) }) {
			part->installEventFilter(leave);
		}
		connect(shown.Hold, &QPushButton::clicked, this, [this, id] {
			const auto found = CardsById.find(id.value());
			if (found == CardsById.end() || !Dispatch.HoldBack) {
				return;
			}
			Dispatch.HoldBack(id, !found->second->Entry.HeldBack, found->second->Editor->toPlainText().toStdString());
		});
		connect(shown.Discard, &QPushButton::clicked, this, [this, id] {
			if (Dispatch.Discard) {
				Dispatch.Discard(id);
			}
		});
		shown.Editor->setPlainText(text_of(aEntry.Body));
		auto& kept = *made;
		CardsById.emplace(aEntry.Id.value(), std::move(made));
		return kept;
	}

	void replies_sheet::update_card(card& aCard, const core::reply_view_entry& aEntry)
	{
		aCard.Entry      = aEntry;
		const auto held  = aEntry.HeldBack;
		const auto dress = Look->dress_for(*this);
		// Fonts from the sheet's own, each time: they follow the interface's.
		aCard.Author->setFont(stronger(font()));
		aCard.Place->setFont(smaller(font()));
		share_baseline(*aCard.Author, *aCard.Place);
		aCard.Disposition->setFont(stronger(smaller(font())));
		aCard.Held->setFont(stronger(smaller(font())));
		aCard.DraftLabel->setFont(stronger(smaller(font())));
		for (auto* const button : { aCard.Hold, aCard.Discard }) {
			button->setFont(smaller(font()));
			// As tall as its words and their face, not the platform's bezel:
			// the label beside them and the words under them stay close.
			button->setFixedHeight(QFontMetrics{ button->font() }.height() + 8);
		}

		aCard.Avatar->set_identity(aEntry.ThreadRead ? text_of(aEntry.RaisedBy) : QString{ });
		aCard.Author->setText(aEntry.ThreadRead ? login_words(aEntry.RaisedBy) : tr("A conversation this read does not hold"));
		auto place = text_of(aEntry.Path);
		if (aEntry.FileLevel) {
			place += place.isEmpty() ? tr("the file") : tr(", the file");
		} else if (aEntry.Line) {
			place += QStringLiteral(":%1").arg(*aEntry.Line);
		} else if (aEntry.Outdated) {
			place += (place.isEmpty() ? QString{ } : QStringLiteral(", ")) + tr("outdated");
		}
		aCard.Place->setText(place);
		aCard.Place->setToolTip(place);
		aCard.Place->setVisible(!place.isEmpty());
		if (aEntry.Disposition) {
			aCard.Disposition->setText(disposition_words(*aEntry.Disposition));
			const auto ink = disposition_ink(*aEntry.Disposition, *this);
			aCard.Disposition->set_ink(held ? mixed(palette().color(QPalette::Active, QPalette::Base), ink, 0.6) : ink);
			aCard.Disposition->setToolTip(tr("Your plan for this item, chosen in Feedback."));
			aCard.Disposition->updateGeometry();
		}
		aCard.Disposition->setVisible(aEntry.Disposition.has_value());
		const auto answered = answered_words(aEntry, *this, dress.Font);
		aCard.Answered->setText(answered);
		aCard.Answered->setVisible(!answered.isEmpty());

		aCard.Code->set_dress(dress);
		aCard.Code->set_code(aEntry.Path, aEntry.Code);
		aCard.Code->set_held(held);
		aCard.Code->setVisible(!aEntry.Code.empty());

		// Held back: marked in amber, and everything around the mark quieter;
		// the reply is still there to edit.
		aCard.Held->setVisible(held);
		aCard.Held->set_ink(agent_card::warning_ink(palette()));
		// Wide enough for either of its words, so letting a reply go never
		// cuts them or moves Discard.
		aCard.Hold->setText(tr("Send with the rest"));
		aCard.Hold->setMinimumWidth(aCard.Hold->sizeHint().width());
		aCard.Hold->setText(held ? tr("Send with the rest") : tr("Hold back"));
		aCard.Hold->setToolTip(held ? tr("Send this reply with the rest when you post replies.") : tr("Keep this reply as a draft; it is not sent with the rest."));
		aCard.Hold->setAccessibleName(held ? tr("Send this reply with the rest") : tr("Hold this reply back"));
		aCard.Discard->setAccessibleName(tr("Discard this reply"));
		aCard.Editor->setAccessibleName(aEntry.ThreadRead ? tr("Reply to %1").arg(login_words(aEntry.RaisedBy)) : tr("Reply"));
		aCard.Frame->setProperty("bprHeldBack", held);
		aCard.Author->setForegroundRole(held ? QPalette::PlaceholderText : QPalette::WindowText);
		aCard.Answered->setForegroundRole(held ? QPalette::PlaceholderText : QPalette::WindowText);
		if (held && aCard.Avatar->graphicsEffect() == nullptr) {
			auto* const faded = new QGraphicsOpacityEffect{ aCard.Avatar };
			faded->setOpacity(held_strength);
			aCard.Avatar->setGraphicsEffect(faded);
		} else if (!held && aCard.Avatar->graphicsEffect() != nullptr) {
			aCard.Avatar->setGraphicsEffect(nullptr);
		}
		// A reply let go takes the theme's own ink again, so it follows a
		// change of theme; a held one is drawn quieter in the theme's ink.
		if (held) {
			auto draftPalette = QPalette{ };
			draftPalette.setColor(QPalette::Text, palette().color(QPalette::PlaceholderText));
			aCard.Editor->setPalette(draftPalette);
		} else {
			aCard.Editor->setPalette(QPalette{ });
		}
		// The saved words, unless the reply is being written here.
		if (!aCard.Editor->hasFocus() && aCard.Editor->toPlainText() != text_of(aEntry.Body)) {
			aCard.Editor->setPlainText(text_of(aEntry.Body));
		}
		fit_editor(*aCard.Editor);
	}

	void replies_sheet::fit_editor(QTextEdit& aEditor) const
	{
		// As tall as its words, from one line to ten; past that it scrolls.
		const auto line  = aEditor.fontMetrics().lineSpacing();
		const auto width = std::max(120, aEditor.viewport()->width() > 40 ? aEditor.viewport()->width() : Cards->width() - 120);
		aEditor.document()->setTextWidth(width);
		const auto words  = static_cast<int>(std::ceil(aEditor.document()->size().height()));
		const auto margin = static_cast<int>(aEditor.document()->documentMargin());
		aEditor.setFixedHeight(std::clamp(words, line + 2 * margin, 10 * line + 2 * margin) + 2);
	}

	void replies_sheet::commit(card& aCard)
	{
		auto words = aCard.Editor->toPlainText().toStdString();
		if (words == aCard.Entry.Body || !Dispatch.Edit) {
			return;
		}
		Dispatch.Edit(aCard.Entry.Id, std::move(words));
	}

	void replies_sheet::commit_edits()
	{
		for (const auto& entry : Shown.Entries) {
			if (const auto found = CardsById.find(entry.Id.value()); found != CardsById.end()) {
				commit(*found->second);
			}
		}
	}

	void replies_sheet::focus_first()
	{
		if (!Shown.Entries.empty()) {
			if (auto* const editor = editor_for(Shown.Entries.front().Id); editor != nullptr) {
				editor->setFocus(Qt::TabFocusReason);
				return;
			}
		}
		DoneButton->setFocus(Qt::TabFocusReason);
	}

	void replies_sheet::adopt_appearance(const appearance_profile& aProfile)
	{
		Look->Colours  = code_role_colors_of(aProfile.palette());
		Look->CodeFont = aProfile.code_font();
		Look->TabStop  = aProfile.code_tab_stop_distance();
		redress();
	}

	void replies_sheet::set_code_syntax_dispatch(std::function<void(std::vector<application::markdown_code_syntax_request>)> aDispatch)
	{
		CodeDispatch = std::move(aDispatch);
		request_code_syntax();
	}

	void replies_sheet::request_code_syntax()
	{
		if (!CodeDispatch) {
			return;
		}
		auto asked = std::vector<application::markdown_code_syntax_request>{ };
		for (const auto& [id, shown] : CardsById) {
			if (auto request = shown->Code->request()) {
				asked.push_back(std::move(*request));
			}
		}
		if (!asked.empty()) {
			CodeDispatch(std::move(asked));
		}
	}

	void replies_sheet::apply_code_syntax(const application::markdown_code_syntax_publication& aSpans)
	{
		// Two replies on one line show the same code: each takes the answer.
		for (const auto& [id, shown] : CardsById) {
			static_cast<void>(shown->Code->take(aSpans));
		}
	}

	void replies_sheet::redress()
	{
		dress_head();
		for (auto& [id, shown] : CardsById) {
			const auto entry = shown->Entry;
			update_card(*shown, entry);
		}
	}

	void replies_sheet::keyPressEvent(QKeyEvent* aEvent)
	{
		if (aEvent->key() == Qt::Key_Escape) {
			DoneButton->click();
			aEvent->accept();
			return;
		}
		QWidget::keyPressEvent(aEvent);
	}

	void replies_sheet::changeEvent(QEvent* aEvent)
	{
		QWidget::changeEvent(aEvent);
		// What a card picked from the theme and the interface's font is picked
		// again when either changes (light, dark or high contrast; a new size).
		if (aEvent->type() == QEvent::PaletteChange || aEvent->type() == QEvent::StyleChange || aEvent->type() == QEvent::FontChange) {
			if (Look != nullptr && Title != nullptr) {
				redress();
			}
		}
	}

	void replies_sheet::paintEvent(QPaintEvent* /*aEvent*/)
	{
		// The sheet's ground and edge: square where it hangs from the window's
		// top, rounded at its foot.
		auto painter = QPainter{ this };
		painter.setRenderHint(QPainter::Antialiasing, true);
		constexpr auto foot   = 10.0;
		const auto     box    = QRectF{ rect() }.adjusted(0.5, -foot, -0.5, -0.5);
		const auto     window = palette().color(QPalette::Active, QPalette::Window);
		painter.setPen(QPen{ mixed(window, palette().color(QPalette::Active, QPalette::WindowText), 0.22), 1.0 });
		painter.setBrush(window);
		painter.drawRoundedRect(box, foot, foot);
	}

	auto replies_sheet::card_for(const core::review_draft_id aDraft) const -> QWidget*
	{
		const auto found = CardsById.find(aDraft.value());
		return found == CardsById.end() ? nullptr : found->second->Frame;
	}

	auto replies_sheet::editor_for(const core::review_draft_id aDraft) const -> QTextEdit*
	{
		const auto found = CardsById.find(aDraft.value());
		return found == CardsById.end() ? nullptr : found->second->Editor;
	}

	auto replies_sheet::hold_button_for(const core::review_draft_id aDraft) const -> QPushButton*
	{
		const auto found = CardsById.find(aDraft.value());
		return found == CardsById.end() ? nullptr : found->second->Hold;
	}

	auto replies_sheet::discard_button_for(const core::review_draft_id aDraft) const -> QPushButton*
	{
		const auto found = CardsById.find(aDraft.value());
		return found == CardsById.end() ? nullptr : found->second->Discard;
	}

	auto replies_sheet::code_for(const core::review_draft_id aDraft) const -> QWidget*
	{
		const auto found = CardsById.find(aDraft.value());
		return found == CardsById.end() ? nullptr : found->second->Code;
	}

	auto replies_sheet::coloured_code_tokens_for(const core::review_draft_id aDraft) const -> std::size_t
	{
		const auto found = CardsById.find(aDraft.value());
		return found == CardsById.end() ? 0U : found->second->Code->coloured_tokens();
	}
} // namespace bpr::qt
