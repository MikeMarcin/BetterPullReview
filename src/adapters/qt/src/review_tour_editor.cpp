#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/feedback_label_controls.hpp"
#include "bpr/qt/tour_agent_panel.hpp"
#include "bpr/qt/tour_side_chat.hpp"

#include "bpr/core/tour_stop_acceptance.hpp"
#include "bpr/qt/destructive_question.hpp"

#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/drawer_parts.hpp"
#include "bpr/qt/enhance_control.hpp"
#include "bpr/qt/keyboard_focus_ring.hpp"
#include "bpr/qt/keyboard_shortcuts.hpp"
#include "bpr/qt/markdown_body_view.hpp"
#include "bpr/qt/pending_veil.hpp"
#include "bpr/qt/quiet_push_button.hpp"
#include "bpr/qt/quiet_tool_button.hpp"
#include "bpr/qt/text_zoom.hpp"
#include "bpr/qt/tour_publication_surfaces.hpp"
#include "bpr/qt/workbench_drawer.hpp"

#include "conversation_glyphs.hpp"
#include "name_controls_row.hpp"
#include "waiting_panel.hpp"
#include "wrapped_text_field.hpp"
#include "wrapping_row.hpp"

#include <QAbstractButton>
#include <QAbstractScrollArea>
#include <QAbstractTextDocumentLayout>
#include <QAccessible>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDrag>
#include <QDropEvent>
#include <QFontDatabase>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHideEvent>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextDocumentLayout>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QShortcut>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QTabWidget>
#include <QTextEdit>
#include <QTextLayout>
#include <QTextOption>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <set>
#include <vector>
namespace bpr::qt {
	namespace {
		/// [[BPR-2014]]. The stop's `core::tour_acceptance_state`.
		constexpr int acceptance_role = Qt::UserRole + 1;

		/// \brief The outline's rows carry what the route draws of each stop.
		constexpr int number_role  = Qt::UserRole + 2;
		constexpr int source_role  = Qt::UserRole + 3;
		constexpr int excerpt_role = Qt::UserRole + 4;
		/// [[BPR-1936]]. The current stop's card is open over its row (it
		/// draws its own title); collapsed, the row draws it as any other.
		constexpr int card_role      = Qt::UserRole + 5;
		constexpr int current_role   = Qt::UserRole + 7;
		constexpr int attention_role = Qt::UserRole + 8;
		/// [[BPR-1925]]. The turns in a stop's chat, and whether that chat is
		/// the one beside the tour now.
		constexpr int chat_role      = Qt::UserRole + 9;
		constexpr int discussed_role = Qt::UserRole + 10;
		/// [[BPR-1930]]. A structural part waiting on the stop (0 none, 1
		/// removed, 2 merged, 3 split, 4 moved) and its grey pill's words.
		constexpr int revision_role      = Qt::UserRole + 11;
		constexpr int revision_note_role = Qt::UserRole + 12;
		/// The route's measures: the card's left, the circle's column, the
		/// text. [[BPR-2278]]: the card starts at the route's left, the
		/// drawer's content edge (its border a pixel in), with the grip
		/// inside it before the circle.
		constexpr int card_left      = 1;
		constexpr int ring_left      = 16;
		constexpr int base_ring_size = 22;

		/// [[BPR-2459]]. The ring a stop's number is drawn in, at \p aPart's
		/// text zoom: the number grows with the text, and the ring with it.
		[[nodiscard]] auto ring_size_of(const QWidget* const aPart) -> int
		{
			return aPart == nullptr ? base_ring_size : static_cast<int>(std::lround(base_ring_size * text_zoom_factor(*aPart)));
		}

		/// Where a stop's words start, right of its ring.
		[[nodiscard]] auto text_left_of(const QWidget* const aPart) -> int { return ring_left + ring_size_of(aPart) + 10; }

		/// A card's words start right of the ring at the zoom it is drawn at.
		void fit_card_text_left(QWidget& aCard)
		{
			if (auto* const column = aCard.layout(); column != nullptr) {
				auto       margins = column->contentsMargins();
				const auto left    = text_left_of(&aCard) - 6;
				if (margins.left() != left) {
					margins.setLeft(left);
					column->setContentsMargins(margins);
				}
			}
		}
		/// [[BPR-1925]] v002. How far a stop's text box reaches round the
		/// words, into the card's margin: sideways, and up and down (the
		/// fields are six pixels apart).
		constexpr qreal stop_text_room          = 8.0;
		constexpr qreal stop_text_room_vertical = 6.0;
		/// RFC-BPR-0133. In the tour's tab: the room between two stops' cards,
		/// and the widest the document's column gets.
		constexpr int document_card_gap  = 12;
		constexpr int document_max_width = 860;
		constexpr int document_margin    = 24;

		[[nodiscard]] auto mixed(const QColor& aFrom, const QColor& aTo, const qreal aShare) -> QColor
		{
			const auto keep = 1.0 - aShare;
			return QColor::fromRgbF(static_cast<float>(aFrom.redF() * keep + aTo.redF() * aShare), static_cast<float>(aFrom.greenF() * keep + aTo.greenF() * aShare),
									static_cast<float>(aFrom.blueF() * keep + aTo.blueF() * aShare));
		}

		/// \brief [[BPR-1892]], owner 2026-11-06 ("make the tour error a)
		/// stand out more and b) send you there"). A failed agent request,
		/// beside the control that made it: a red card with a red edge and a
		/// warning mark, one line in the Agent tab's own words, the way to
		/// the Agent tab's card for the run, and Dismiss. The red is the
		/// Agent tab's stopped card's, so the two read as one failure; the
		/// button wears the agent accent, as every agent feature does.
		class failure_notice_card final : public QWidget
		{
		public:
			explicit failure_notice_card(QWidget* aParent)
				: QWidget{ aParent }
			{
				setObjectName(QStringLiteral("tourAgentFailure"));
				setAccessibleName(tr("Agent request failed"));
				// The line and Dismiss on top, the way to the Agent tab under
				// the line, so a narrow drawer keeps the line whole.
				auto* const column = new QVBoxLayout{ this };
				// Room on the left for the edge and the mark.
				column->setContentsMargins(mark_left + mark_size + 10, 8, 6, 10);
				column->setSpacing(6);
				auto* const top = new QHBoxLayout{ };
				top->setSpacing(8);
				Line = new QLabel{ this };
				Line->setObjectName(QStringLiteral("tourAgentFailureLine"));
				Line->setTextFormat(Qt::RichText);
				Line->setWordWrap(true);
				Line->setTextInteractionFlags(Qt::TextSelectableByMouse);
				top->addWidget(Line, 1);
				Dismiss = new quiet_tool_button{ this };
				Dismiss->setObjectName(QStringLiteral("tourAgentFailureDismiss"));
				Dismiss->setAutoRaise(true);
				Dismiss->setText(QStringLiteral("\u2715"));
				Dismiss->setToolTip(tr("Dismiss"));
				Dismiss->setAccessibleName(tr("Dismiss"));
				top->addWidget(Dismiss, 0, Qt::AlignTop);
				column->addLayout(top);
				// [[BPR-1900]]. The run is the tour session's, so the way to it
				// is the session's transcript on this tab.
				Open = new quiet_push_button{ tr("Show the run"), this };
				Open->setObjectName(QStringLiteral("tourAgentFailureOpen"));
				Open->setToolTip(tr("Opens the tour session's transcript at this run: what it read and how it ended."));
				Open->setAttribute(Qt::WA_LayoutUsesWidgetRect);
				// [[BPR-2509]]. Its actions wrap in a narrow drawer: Try
				// again, where the request offers it, and Show the run.
				auto* const actions = new QWidget{ this };
				Actions             = new detail::wrapping_row{ actions };
				Actions->setContentsMargins(0, 0, 0, 0);
				Actions->addWidget(Open);
				column->addWidget(actions);
				connect(Dismiss, &QToolButton::clicked, this, &QWidget::hide);
				hide();
			}
			/// \brief [[BPR-2509]]. Offers `aButton` first among its actions.
			void offer(QPushButton* aButton)
			{
				aButton->setParent(Open->parentWidget());
				aButton->setAttribute(Qt::WA_LayoutUsesWidgetRect);
				// The layout keeps its order of adding: the offer first.
				Actions->removeWidget(Open);
				Actions->addWidget(aButton);
				Actions->addWidget(Open);
			}
			void say(const QString& aRequest, const QString& aWhy)
			{
				Text = tr("%1 failed.").arg(aRequest) + (aWhy.isEmpty() ? QString{ } : QStringLiteral(" ") + aWhy);
				Line->setText(QStringLiteral("<b>%1</b>%2").arg(tr("%1 failed.").arg(aRequest).toHtmlEscaped(), aWhy.isEmpty() ? QString{ } : QStringLiteral(" ") + aWhy.toHtmlEscaped()));
				Line->setAccessibleName(Text);
				setAccessibleDescription(Text);
				show();
				update();
			}
			[[nodiscard]] auto    text() const -> const QString& { return Text; }
			QLabel*               Line    = nullptr;
			QPushButton*          Open    = nullptr;
			QToolButton*          Dismiss = nullptr;
			detail::wrapping_row* Actions = nullptr;

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto ground = palette().color(QPalette::Active, QPalette::Window);
				const auto night  = ground.lightness() < 128;
				const auto red    = night ? QColor{ 0xF8, 0x51, 0x49 } : QColor{ 0xCF, 0x22, 0x2E };
				const auto box    = QRectF{ QWidget::rect() }.adjusted(0.5, 0.5, -0.5, -0.5);
				painter.setPen(QPen{ mixed(ground, red, 0.55), 1.0 });
				painter.setBrush(mixed(ground, red, night ? 0.16 : 0.10));
				painter.drawRoundedRect(box, 8.0, 8.0);
				// The edge, solid, so the card reads as a failure at a glance.
				painter.setPen(Qt::NoPen);
				painter.setBrush(red);
				painter.drawRoundedRect(QRectF{ box.left(), box.top(), 4.0, box.height() }, 2.0, 2.0);
				// The mark: a red disc with an exclamation, on the line's first row.
				const auto first = Line->geometry().top() + (Line->fontMetrics().height() - mark_size) / 2;
				const auto disc  = QRectF{ static_cast<qreal>(mark_left), static_cast<qreal>(first), static_cast<qreal>(mark_size), static_cast<qreal>(mark_size) };
				painter.drawEllipse(disc);
				auto pen = QPen{ night ? ground : QColor{ Qt::white }, 2.0 };
				pen.setCapStyle(Qt::RoundCap);
				painter.setPen(pen);
				const auto middle = disc.center().x();
				painter.drawLine(QPointF{ middle, disc.top() + 4.0 }, QPointF{ middle, disc.bottom() - 7.0 });
				painter.drawPoint(QPointF{ middle, disc.bottom() - 4.0 });
			}

		private:
			static constexpr int mark_left = 12;
			static constexpr int mark_size = 16;
			QString              Text;
		};

		/// The route's amber: where you read, as the drawers draw it.
		[[nodiscard]] auto route_amber(const QPalette& aPalette) -> QColor
		{
			const auto dark = aPalette.color(QPalette::Window).lightness() < 128;
			return dark ? QColor{ 0xE3, 0xB3, 0x41 } : QColor{ 0xC3, 0x8A, 0x10 };
		}

		/// \brief [[BPR-1925]] v003. The rail of a part not yet accepted: grey,
		/// readable on either ground, until it is the tour's and turns amber.
		[[nodiscard]] auto route_grey(const QPalette& aPalette) -> QColor
		{
			const auto dark = aPalette.color(QPalette::Window).lightness() < 128;
			return dark ? QColor{ 0x8B, 0x94, 0x9E } : QColor{ 0x6E, 0x77, 0x81 };
		}

		[[nodiscard]] auto route_green(const QPalette& aPalette) -> QColor
		{
			const auto dark = aPalette.color(QPalette::Window).lightness() < 128;
			return dark ? QColor{ 0x3F, 0xB9, 0x50 } : QColor{ 0x1A, 0x7F, 0x37 };
		}

		[[nodiscard]] auto code_font_of(const QFont& aFont) -> QFont
		{
			auto code = QFontDatabase::systemFont(QFontDatabase::FixedFont);
			code.setPointSizeF(std::max(1.0, aFont.pointSizeF() * 0.86));
			return code;
		}

		/// \brief [[BPR-1925]]. Paints the agent's mark under a widget that
		/// shows a part while that part's chat is beside the tour: a faint
		/// wash of the accent and its rule down the left, as the route marks a
		/// stop. It paints before the widget does, so everything the widget
		/// and its children draw stays on top.
		class part_marker final : public QObject
		{
		public:
			part_marker(QObject* aParent, std::function<bool()> aMarked)
				: QObject{ aParent }
				, Marked{ std::move(aMarked) }
			{
			}

		protected:
			bool eventFilter(QObject* aWatched, QEvent* aEvent) override
			{
				if (aEvent->type() == QEvent::Paint && Marked && Marked()) {
					auto* const widget  = static_cast<QWidget*>(aWatched);
					auto        painter = QPainter{ widget };
					painter.setRenderHint(QPainter::Antialiasing, true);
					const auto& palette = widget->palette();
					const auto  base    = palette.color(QPalette::Active, QPalette::Window);
					const auto  agent   = agent_accent(palette);
					const auto  ground  = QRectF{ widget->rect() }.adjusted(0.5, 0.5, -0.5, -0.5);
					painter.setPen(QPen{ mixed(base, agent, 0.45), 1.0 });
					painter.setBrush(mixed(base, agent, 0.10));
					painter.drawRoundedRect(ground, 6.0, 6.0);
					painter.setPen(Qt::NoPen);
					painter.setBrush(agent);
					painter.drawRoundedRect(QRectF{ ground.left(), ground.top() + 4.0, 3.0, std::max(0.0, ground.height() - 8.0) }, 1.5, 1.5);
				}
				return QObject::eventFilter(aWatched, aEvent);
			}

		private:
			std::function<bool()> Marked;
		};

		/// \brief [[BPR-1925]] v002, owner: the blue box on a stop's text "feels
		/// cramping, I dont like it how it is". Edited in place, the text keeps
		/// its place and its width, where it was read; the quiet box is drawn
		/// round it, `stop_text_room` pixels out into the card's own margin, so
		/// the words have room without moving or rewrapping. The box is the
		/// card's ground shifted a shade, with a hairline edge that takes the
		/// focus colour, one pixel either way, while the keyboard is in it.
		/// No native focus rectangle or ring is drawn on the text itself.
		class calm_text_box final : public QObject
		{
		public:
			explicit calm_text_box(QPlainTextEdit& aText)
				: QObject{ &aText }
				, Text{ &aText }
			{
				setObjectName(QStringLiteral("tourStopTextBox"));
				aText.installEventFilter(this);
			}

		protected:
			bool eventFilter(QObject* aWatched, QEvent* aEvent) override
			{
				if (aWatched == Text) {
					switch (aEvent->type()) {
					case QEvent::FocusIn:
					case QEvent::FocusOut:
					case QEvent::Resize:
					case QEvent::Move:
					case QEvent::Show:
					case QEvent::Hide:
					case QEvent::ParentChange:
						if (auto* const holder = host(); holder != nullptr) {
							if (!Hosts.contains(holder)) {
								Hosts.insert(holder);
								holder->installEventFilter(this);
							}
							holder->update();
						}
						break;
					default: break;
					}
				} else if (aEvent->type() == QEvent::Paint && aWatched == host() && Text->isVisible()) {
					auto* const holder  = static_cast<QWidget*>(aWatched);
					auto        painter = QPainter{ holder };
					painter.setRenderHint(QPainter::Antialiasing, true);
					const auto ground  = holder->palette().color(QPalette::Active, QPalette::Window);
					const auto ink     = holder->palette().color(QPalette::Active, QPalette::WindowText);
					const auto focused = Text->hasFocus();
					const auto box     = QRectF{ QRect{ Text->mapTo(holder, QPoint{ 0, 0 }), Text->size() } }.adjusted(-stop_text_room, -stop_text_room_vertical, stop_text_room, stop_text_room_vertical);
					painter.setPen(QPen{ focused ? focus_ring_colour(holder->palette(), QPalette::Window) : mixed(ground, ink, 0.16), 1.0 });
					painter.setBrush(mixed(ground, ink, focused ? 0.05 : 0.03));
					painter.drawRoundedRect(box.adjusted(0.5, 0.5, -0.5, -0.5), 6.0, 6.0);
				}
				return QObject::eventFilter(aWatched, aEvent);
			}

		private:
			/// The card (or page) the stop's fields sit in: it has the margin
			/// the box reaches into.
			[[nodiscard]] auto host() const -> QWidget*
			{
				auto* const fields = Text->parentWidget();
				return fields != nullptr ? fields->parentWidget() : nullptr;
			}
			QPlainTextEdit*          Text = nullptr;
			std::set<const QWidget*> Hosts;
		};

		/// \brief [[BPR-1925]] v003, owner on v002: "Let's put a different
		/// color on the stop rails for stops that aren't accepted, maybe grey
		/// and then turn them back yellow once accepted." A proposed stop on
		/// the route: its number in a grey ring on a grey rail, and its card
		/// (title, file and lines, its text as it will read, Edit text,
		/// Discard and Accept where Ready, next sits on an accepted stop).
		/// Accepted, it is a stop of the tour and wears the amber of the rest.
		class proposed_stop_frame final : public QWidget
		{
		public:
			proposed_stop_frame(const int aNumber, QWidget* aParent)
				: QWidget{ aParent }
				, Number{ aNumber }
			{
				setObjectName(QStringLiteral("tourProposedStop"));
				auto* const column = new QVBoxLayout{ this };
				column->setContentsMargins(text_left_of(this) - 6, 10, 12, 10);
			}
			int Number = 0;

		protected:
			void changeEvent(QEvent* aEvent) override
			{
				QWidget::changeEvent(aEvent);
				if (aEvent->type() == QEvent::FontChange || aEvent->type() == QEvent::ParentChange) {
					fit_card_text_left(*this);
				}
			}
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto base   = palette().color(QPalette::Active, QPalette::Base);
				const auto grey   = route_grey(palette());
				const auto ground = QRectF{ rect().adjusted(card_left, 2, -2, -2) };
				painter.setPen(QPen{ mixed(base, grey, 0.55), 1.0, Qt::DashLine });
				painter.setBrush(Qt::NoBrush);
				painter.drawRoundedRect(ground, 8.0, 8.0);
				painter.setPen(Qt::NoPen);
				painter.setBrush(grey);
				painter.drawRoundedRect(QRectF{ ground.left(), ground.top() + 6.0, 3.0, ground.height() - 12.0 }, 1.5, 1.5);
				// [[BPR-1930]]. A proposed order is about the route, not a stop
				// on it: no ring of its own.
				if (Number <= 0) {
					return;
				}
				// The rail from the stop before, and the ring.
				const auto ringSize = ring_size_of(this);
				const auto centre   = QPointF{ ring_left + ringSize / 2.0, 10.0 + ringSize / 2.0 };
				auto       rail     = grey;
				rail.setAlphaF(0.55F);
				painter.setPen(QPen{ rail, 2.0, Qt::DashLine });
				painter.drawLine(QPointF{ centre.x(), 0.0 }, QPointF{ centre.x(), centre.y() - ringSize / 2.0 });
				painter.drawLine(QPointF{ centre.x(), centre.y() + ringSize / 2.0 }, QPointF{ centre.x(), static_cast<qreal>(height()) });
				const auto ring = QRectF{ centre.x() - ringSize / 2.0, centre.y() - ringSize / 2.0, static_cast<qreal>(ringSize), static_cast<qreal>(ringSize) };
				painter.setPen(QPen{ grey, 1.6 });
				painter.setBrush(base);
				painter.drawEllipse(ring.adjusted(1.0, 1.0, -1.0, -1.0));
				auto number = font();
				number.setWeight(QFont::DemiBold);
				number.setPointSizeF(std::max(1.0, number.pointSizeF() * 0.86));
				painter.setFont(number);
				painter.setPen(grey);
				painter.drawText(ring, Qt::AlignCenter, QString::number(Number));
			}
		};

		/// \brief [[BPR-1936]], owner 2026-11-08: "I'm also not a big fan of
		/// the title going from word wrapped to not in edit mode". The stop's
		/// title written as it reads: wrapped, as tall as its lines, one
		/// paragraph. Return goes on to the explanation; a pasted line break
		/// becomes a space.
		class stop_title_editor final : public QPlainTextEdit
		{
		public:
			explicit stop_title_editor(QWidget* aParent)
				: QPlainTextEdit{ aParent }
			{
				setLineWrapMode(QPlainTextEdit::WidgetWidth);
				setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
				setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
				setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
				setFrameShape(QFrame::NoFrame);
				setAttribute(Qt::WA_MacShowFocusRect, false);
				setTabChangesFocus(true);
				viewport()->setAutoFillBackground(false);
				document()->setDocumentMargin(0);
				setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
				connect(document()->documentLayout(), &QAbstractTextDocumentLayout::documentSizeChanged, this, [this] { fit(); });
				fit();
			}
			[[nodiscard]] auto sizeHint() const -> QSize override { return { 200, height() }; }

		protected:
			void keyPressEvent(QKeyEvent* aEvent) override
			{
				if ((aEvent->key() == Qt::Key_Return || aEvent->key() == Qt::Key_Enter) && (aEvent->modifiers() & ~Qt::KeypadModifier) == Qt::NoModifier) {
					aEvent->accept();
					focusNextChild();
					return;
				}
				QPlainTextEdit::keyPressEvent(aEvent);
			}
			void insertFromMimeData(const QMimeData* aSource) override
			{
				if (aSource != nullptr && aSource->hasText()) {
					insertPlainText(aSource->text().replace(QStringLiteral("\r\n"), QStringLiteral(" ")).replace(QLatin1Char{ '\n' }, QLatin1Char{ ' ' }).replace(QLatin1Char{ '\r' }, QLatin1Char{ ' ' }));
				}
			}
			void resizeEvent(QResizeEvent* aEvent) override
			{
				QPlainTextEdit::resizeEvent(aEvent);
				fit();
			}

		private:
			/// As tall as its wrapped lines at its width.
			void fit()
			{
				// The plain text layout measures its document in lines.
				const auto lines = static_cast<int>(std::ceil(document()->documentLayout()->documentSize().height()));
				const auto tall  = std::max(1, lines) * fontMetrics().lineSpacing() + 2 * frameWidth();
				if (height() != tall || minimumHeight() != tall) {
					setFixedHeight(tall);
				}
			}
		};

		/// \brief [[BPR-1936]] v003, owner: "make trash can red like discords",
		/// then: red only while Shift is held, saying a click will remove
		/// without asking. Discord's own danger red where the ground is dark,
		/// a deeper one on a light ground.
		[[nodiscard]] auto danger_red(const QPalette& aPalette) -> QColor
		{
			const auto dark = aPalette.color(QPalette::Active, QPalette::Window).lightness() < 128;
			return dark ? QColor{ 0xED, 0x42, 0x45 } : QColor{ 0xD2, 0x2D, 0x31 };
		}

		/// [[BPR-2679]]. Holds an in-place reader at the height its content
		/// needs for the row's width: the reader says when that changes, as
		/// when its code arrives.
		class reader_host final : public QWidget
		{
		public:
			reader_host(markdown_body_view* aReader, QWidget* aParent)
				: QWidget{ aParent }
				, Reader{ aReader }
			{
				Reader->setParent(this);
				auto policy = QSizePolicy{ QSizePolicy::Ignored, QSizePolicy::Preferred };
				policy.setHeightForWidth(true);
				setSizePolicy(policy);
				Reader->set_height_observer([this] { updateGeometry(); });
			}

			[[nodiscard]] auto hasHeightForWidth() const -> bool override { return true; }
			[[nodiscard]] auto heightForWidth(const int aWidth) const -> int override { return Reader->heightForWidth(std::max(1, aWidth)); }
			[[nodiscard]] auto sizeHint() const -> QSize override { return { 0, heightForWidth(width() > 16 ? width() : 240) }; }
			[[nodiscard]] auto minimumSizeHint() const -> QSize override { return { 0, 0 }; }

		protected:
			void resizeEvent(QResizeEvent* /*aEvent*/) override { Reader->setGeometry(rect()); }

		private:
			markdown_body_view* Reader;
		};

		/// \brief [[BPR-1936]] v003. A stop's trash: the comments' glyph in the
		/// icons' own ink on no frame, a quiet rounded square behind it under
		/// the pointer, a focus ring for the keyboard. [[BPR-2679]] (owner,
		/// 2026-12-18: "Delete should ask for confirmation, with Shift
		/// bypassing it"): a click asks first. While Shift is held with the
		/// pointer or the keyboard on it, it turns the danger red and says so:
		/// a click now removes without asking. It remembers whether Shift was
		/// held for the press that clicked it. The open stop's and every
		/// card's are this one button.
		class trash_icon_button final : public QToolButton
		{
		public:
			explicit trash_icon_button(QWidget* aParent)
				: QToolButton{ aParent }
			{
				setAttribute(Qt::WA_Hover, true);
				setIconSize(QSize{ 16, 16 });
				setToolButtonStyle(Qt::ToolButtonIconOnly);
				setAutoRaise(true);
				setFocusPolicy(Qt::StrongFocus);
				setCursor(Qt::PointingHandCursor);
				setProperty("danger", false);
				restyle();
			}
			/// Shift was held for the press that clicked it.
			bool Shifted = false;
			void restyle()
			{
				Neutral = conversation_icon(conversation_glyph::trash, palette());
				Danger  = conversation_icon(conversation_glyph::trash, danger_red(palette()));
				refresh();
				update();
			}
			[[nodiscard]] auto sizeHint() const -> QSize override { return { 26, 26 }; }
			/// Drawn red now: Shift held, with the pointer or the keyboard on it.
			[[nodiscard]] auto danger() const noexcept -> bool { return Red; }

		protected:
			bool event(QEvent* aEvent) override
			{
				switch (aEvent->type()) {
				case QEvent::Enter:
				case QEvent::HoverEnter:
				case QEvent::FocusIn:
					// Shift is followed only while the pointer or the
					// keyboard is on the trash.
					follow(true);
					ShiftDown = QGuiApplication::queryKeyboardModifiers().testFlag(Qt::ShiftModifier);
					break;
				case QEvent::Leave:
				case QEvent::HoverLeave:
				case QEvent::FocusOut:
				case QEvent::Hide:       QTimer::singleShot(0, this, [this] { settle(); }); break;
				default:                 break;
				}
				const auto handled = QToolButton::event(aEvent);
				refresh();
				return handled;
			}
			bool eventFilter(QObject* aWatched, QEvent* aEvent) override
			{
				if (aEvent->type() == QEvent::KeyPress || aEvent->type() == QEvent::KeyRelease) {
					const auto* const key = static_cast<const QKeyEvent*>(aEvent);
					ShiftDown             = key->key() == Qt::Key_Shift ? aEvent->type() == QEvent::KeyPress : key->modifiers().testFlag(Qt::ShiftModifier);
					refresh();
				} else if (aEvent->type() == QEvent::ApplicationDeactivate) {
					ShiftDown = false;
					refresh();
				}
				return QToolButton::eventFilter(aWatched, aEvent);
			}
			void mousePressEvent(QMouseEvent* aEvent) override
			{
				Shifted = aEvent->modifiers().testFlag(Qt::ShiftModifier);
				QToolButton::mousePressEvent(aEvent);
			}
			void keyPressEvent(QKeyEvent* aEvent) override
			{
				// Only a key that presses the button says how it was pressed.
				if (aEvent->key() == Qt::Key_Space || aEvent->key() == Qt::Key_Return || aEvent->key() == Qt::Key_Enter || aEvent->key() == Qt::Key_Select) {
					Shifted = aEvent->modifiers().testFlag(Qt::ShiftModifier);
				}
				QToolButton::keyPressEvent(aEvent);
			}
			void changeEvent(QEvent* aEvent) override
			{
				QToolButton::changeEvent(aEvent);
				if (aEvent->type() == QEvent::PaletteChange) {
					restyle();
				}
			}
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto window = palette().color(QPalette::Active, QPalette::Window);
				const auto ink    = palette().color(QPalette::Active, QPalette::WindowText);
				const auto box    = QRectF{ rect() }.adjusted(1.0, 1.0, -1.0, -1.0);
				if (isEnabled() && (underMouse() || isDown() || isChecked())) {
					painter.setPen(Qt::NoPen);
					painter.setBrush(Red ? mixed(window, danger_red(palette()), isDown() ? 0.26 : 0.16) : mixed(window, ink, isDown() ? 0.14 : 0.08));
					painter.drawRoundedRect(box, 5.0, 5.0);
				}
				const auto glyph = (Red ? Danger : Neutral).pixmap(iconSize(), devicePixelRatioF(), isEnabled() ? QIcon::Normal : QIcon::Disabled);
				const auto at    = QPointF{ (width() - iconSize().width()) / 2.0, (height() - iconSize().height()) / 2.0 };
				painter.drawPixmap(at, glyph);
				if (hasFocus()) {
					painter.setPen(QPen{ palette().color(QPalette::Active, QPalette::Highlight), 1.5 });
					painter.setBrush(Qt::NoBrush);
					painter.drawRoundedRect(box, 5.0, 5.0);
				}
			}

		private:
			/// Watches the keyboard while the pointer or the keyboard is on it.
			void follow(const bool aOn)
			{
				if (aOn == Following) {
					return;
				}
				Following = aOn;
				if (aOn) {
					qApp->installEventFilter(this);
				} else {
					qApp->removeEventFilter(this);
				}
			}
			void settle()
			{
				if (!isVisible() || (!underMouse() && !hasFocus())) {
					follow(false);
					ShiftDown = false;
				}
				refresh();
			}
			void refresh()
			{
				const auto red = isVisible() && isEnabled() && ShiftDown && (underMouse() || hasFocus());
				if (red != Red) {
					Red = red;
					setProperty("danger", Red);
					setToolTip(QString::fromUtf8(core::tour_remove_hint(Red)));
					update();
				}
			}
			QIcon Neutral;
			QIcon Danger;
			bool  ShiftDown = false;
			bool  Red       = false;
			bool  Following = false;
		};

		/// \brief [[BPR-1936]], owner 2026-11-08: "I think clicking at least
		/// the number should collapse the card." The ring the route draws
		/// under the open stop's card, as a button: a click, Space or Return
		/// collapses the card. It paints only its focus ring; the route paints
		/// the number.
		class card_ring final : public QAbstractButton
		{
		public:
			explicit card_ring(QWidget* aParent)
				: QAbstractButton{ aParent }
			{
				setObjectName(QStringLiteral("tourStopCollapse"));
				setFocusPolicy(Qt::StrongFocus);
				setCursor(Qt::PointingHandCursor);
				setAccessibleName(tr("Collapse stop"));
				setToolTip(tr("Collapse this stop (Space)"));
			}
			[[nodiscard]] auto sizeHint() const -> QSize override { return { ring_size_of(this) + 4, ring_size_of(this) + 4 }; }

		protected:
			void keyPressEvent(QKeyEvent* aEvent) override
			{
				if (aEvent->key() == Qt::Key_Return || aEvent->key() == Qt::Key_Enter) {
					click();
					return;
				}
				QAbstractButton::keyPressEvent(aEvent);
			}
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				if (!hasFocus()) {
					return;
				}
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				painter.setPen(QPen{ palette().color(QPalette::Active, QPalette::Highlight), 2.0 });
				painter.setBrush(Qt::NoBrush);
				painter.drawEllipse(QRectF{ rect() }.adjusted(1.0, 1.0, -1.0, -1.0));
			}
		};

		/// \brief [[BPR-1936]]. The open stop's card over its route row. A press
		/// in its header's empty space (beside the title, round the ring)
		/// collapses it, as the ring does.
		class stop_card final : public QWidget
		{
		public:
			explicit stop_card(std::function<void()> aToggle, std::function<int()> aHeaderBottom)
				: Toggle{ std::move(aToggle) }
				, HeaderBottom{ std::move(aHeaderBottom) }
			{
				setObjectName(QStringLiteral("tourStopCard"));
				setAutoFillBackground(false);
				Ring = new card_ring{ this };
				connect(Ring, &QAbstractButton::clicked, this, [this] {
					if (Toggle) {
						Toggle();
					}
				});
				place_ring();
			}
			card_ring* Ring = nullptr;

		protected:
			void mousePressEvent(QMouseEvent* aEvent) override
			{
				const auto bottom = std::max(8 + ring_size_of(this) + 4, HeaderBottom ? HeaderBottom() : 0);
				if (aEvent->button() == Qt::LeftButton && aEvent->position().y() <= bottom && Toggle) {
					aEvent->accept();
					Toggle();
					return;
				}
				QWidget::mousePressEvent(aEvent);
			}
			void resizeEvent(QResizeEvent* aEvent) override
			{
				QWidget::resizeEvent(aEvent);
				place_ring();
			}
			void changeEvent(QEvent* aEvent) override
			{
				QWidget::changeEvent(aEvent);
				if (aEvent->type() == QEvent::FontChange || aEvent->type() == QEvent::ParentChange) {
					fit_card_text_left(*this);
					place_ring();
				}
			}
			void contextMenuEvent(QContextMenuEvent* aEvent) override
			{
				// [[BPR-1936]]. The open card's own menu is its row's.
				if (Menu) {
					aEvent->accept();
					Menu(aEvent->globalPos());
					return;
				}
				QWidget::contextMenuEvent(aEvent);
			}

		public:
			std::function<void(const QPoint&)> Menu;

		private:
			void place_ring()
			{
				const auto ringSize = ring_size_of(this);
				Ring->setGeometry(ring_left - 2, 8 - 2, ringSize + 4, ringSize + 4);
				Ring->raise();
			}
			std::function<void()> Toggle;
			std::function<int()>  HeaderBottom;
		};

		/// \brief RFC-BPR-0133 ([[BPR-2446]]). A stop of the tour's tab that is
		/// not the open one: its title, its place, its explanation with its own
		/// lines under it, and its row. A press on it opens the stop; its
		/// pencil opens it written.
		class stop_read_card final : public QWidget
		{
		public:
			explicit stop_read_card(QWidget* aParent = nullptr)
				: QWidget{ aParent }
			{
				setObjectName(QStringLiteral("tourStopReadCard"));
				setAutoFillBackground(false);
				auto* const column = new QVBoxLayout{ this };
				column->setContentsMargins(text_left_of(this) - 6, 10, 12, 10 + document_card_gap);
				column->setSpacing(6);
				auto* const titleRow = new QHBoxLayout{ };
				titleRow->setSpacing(6);
				Title = new QLabel{ this };
				Title->setObjectName(QStringLiteral("tourStopCardTitle"));
				Title->setTextFormat(Qt::PlainText);
				Title->setWordWrap(true);
				auto bold = Title->font();
				bold.setWeight(QFont::DemiBold);
				Title->setFont(bold);
				Title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
				titleRow->addWidget(Title, 1);
				auto* const edit = new quiet_tool_button{ this };
				edit->set_tinted(true);
				Edit = edit;
				Edit->setObjectName(QStringLiteral("tourStopCardEdit"));
				Edit->setIconSize(QSize{ 16, 16 });
				Edit->setToolButtonStyle(Qt::ToolButtonIconOnly);
				Edit->setAutoRaise(true);
				Edit->setFocusPolicy(Qt::StrongFocus);
				Edit->setAccessibleName(tr("Edit stop"));
				Edit->setToolTip(tr("Edit the stop's title and explanation"));
				titleRow->addWidget(Edit, 0, Qt::AlignTop);
				Chat = new part_chat_toggle{ tr("this stop"), this };
				Chat->setObjectName(QStringLiteral("tourStopCardChat"));
				titleRow->addWidget(Chat, 0, Qt::AlignTop);
				column->addLayout(titleRow);
				Place = new QLabel{ this };
				Place->setObjectName(QStringLiteral("tourStopCardPlace"));
				Place->setTextFormat(Qt::RichText);
				Place->setWordWrap(true);
				Place->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
				Place->setAccessibleDescription(tr("Shows the stop's lines in the code"));
				column->addWidget(Place);
				Reader = new markdown_body_view{ this };
				Reader->setObjectName(QStringLiteral("tourStopCardReader"));
				Reader->setAccessibleName(tr("Stop explanation"));
				Reader->set_in_place(true);
				Reader->set_context_controls(true);
				Reader->set_empty_body_text(tr("No explanation yet. Use the pencil to write one."));
				column->addWidget(Reader);
				Lines = new markdown_body_view{ this };
				Lines->setObjectName(QStringLiteral("tourStopCardLines"));
				Lines->setAccessibleName(tr("The stop's code"));
				Lines->set_in_place(true);
				Lines->set_context_controls(true);
				Lines->hide();
				column->addWidget(Lines);
				// [[BPR-2676]]. The stop's actions, one group under its words:
				// Accept, what a moved pull request asks of it, and the trash,
				// side by side, then the line that says where it stands. The
				// owner, 2026-12-18: "The trash can button is on the other
				// side of the universe from the keep/remove options when the
				// window is big"; "I also don't think the trash can should be
				// locked behind the edit anymore now that we're in a report".
				// The line that says where the stop stands is over them; the
				// row wraps in a narrow tab rather than cut a word.
				State = new QLabel{ this };
				State->setObjectName(QStringLiteral("tourStopCardState"));
				State->setTextFormat(Qt::PlainText);
				State->setWordWrap(true);
				State->setForegroundRole(QPalette::PlaceholderText);
				State->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
				State->hide();
				column->addWidget(State);
				auto* const foot = new detail::wrapping_row{ nullptr, 6, 6 };
				foot->set_last_trails(false);
				// [[BPR-2679]]. The trash is the first of them on every stop,
				// whatever else the stop offers, so it is at one place down
				// the whole tour (owner, 2026-12-18: "the trash should sit
				// in a consistent place so deleting several stops needs no
				// hunting"). It asks first; Shift turns it red and skips that.
				Remove = new trash_icon_button{ this };
				Remove->setObjectName(QStringLiteral("tourStopCardRemove"));
				Remove->setAccessibleName(tr("Remove stop"));
				Remove->setToolTip(QString::fromUtf8(core::tour_remove_hint(false)));
				foot->addWidget(Remove);
				// The stop's Accept, as the open stop's is: the default look.
				Accept = new QPushButton{ tr("Accept"), this };
				Accept->setObjectName(QStringLiteral("tourStopCardAccept"));
				Accept->setDefault(true);
				foot->addWidget(Accept);
				KeepHere = new QPushButton{ QString::fromUtf8(core::tour_stop_choice_words(core::tour_stop_choice::keep_here)), this };
				KeepHere->setObjectName(QStringLiteral("tourStopCardKeepHere"));
				KeepHere->hide();
				foot->addWidget(KeepHere);
				PickLines = new quiet_push_button{ QString::fromUtf8(core::tour_stop_choice_words(core::tour_stop_choice::pick_lines)), this };
				PickLines->setObjectName(QStringLiteral("tourStopCardPickLines"));
				PickLines->hide();
				foot->addWidget(PickLines);
				for (auto* const control : std::initializer_list<QWidget*>{ Accept, KeepHere, PickLines }) {
					control->setAttribute(Qt::WA_LayoutUsesWidgetRect);
				}
				column->addLayout(foot);
			}
			QPushButton*        KeepHere  = nullptr;
			QPushButton*        PickLines = nullptr;
			trash_icon_button*  Remove    = nullptr;
			QLabel*             Title     = nullptr;
			QToolButton*        Edit      = nullptr;
			part_chat_toggle*   Chat      = nullptr;
			QLabel*             Place     = nullptr;
			markdown_body_view* Reader    = nullptr;
			markdown_body_view* Lines     = nullptr;
			QLabel*             State     = nullptr;
			QPushButton*        Accept    = nullptr;
			/// The stop it shows, what its place says and its body and lines
			/// as last set.
			core::tour_stop_id                 Stop;
			QString                            PlaceWords;
			std::string                        Body;
			std::string                        Code;
			std::function<void()>              Open;
			std::function<void(const QPoint&)> Menu;

		protected:
			void changeEvent(QEvent* aEvent) override
			{
				QWidget::changeEvent(aEvent);
				if (aEvent->type() == QEvent::FontChange || aEvent->type() == QEvent::ParentChange) {
					fit_card_text_left(*this);
				}
			}
			void mousePressEvent(QMouseEvent* aEvent) override
			{
				if (aEvent->button() == Qt::LeftButton && Open) {
					aEvent->accept();
					Open();
					return;
				}
				QWidget::mousePressEvent(aEvent);
			}
			void contextMenuEvent(QContextMenuEvent* aEvent) override
			{
				if (Menu) {
					aEvent->accept();
					Menu(aEvent->globalPos());
					return;
				}
				QWidget::contextMenuEvent(aEvent);
			}
		};

		/// \brief RFC-BPR-0133. The ground of the tour's tab's head card: the
		/// stops' cards' own, so the head reads as the first of them.
		class document_card final : public QWidget
		{
		public:
			using QWidget::QWidget;

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto base = palette().color(QPalette::Active, QPalette::Base);
				const auto ink  = palette().color(QPalette::Active, QPalette::WindowText);
				painter.setPen(QPen{ mixed(base, ink, 0.16), 1.0 });
				painter.setBrush(mixed(base, ink, 0.035));
				painter.drawRoundedRect(QRectF{ rect() }.adjusted(0.5, 0.5, -0.5, -0.5), 8.0, 8.0);
			}
		};

		/// \brief [[BPR-1925]] v002. Where a stop's chat toggle sits in its
		/// route row: at the right, level with its ring.
		[[nodiscard]] auto route_chat_box(const QRect& aRow, const QFont& aFont, const std::size_t aTurns, const int aRingSize) -> QRectF
		{
			const auto size = chat_toggle_size(aFont, aTurns);
			const auto top  = aRow.top() + 8 + (aRingSize - size.height()) / 2;
			// The open card's own toggle sits 12 in from the right; the rows'
			// share its edge, so no toggle shifts when a stop opens.
			return QRectF{ static_cast<qreal>(aRow.right() + 1 - 12 - size.width()), static_cast<qreal>(top), static_cast<qreal>(size.width()), static_cast<qreal>(size.height()) };
		}

		/// \brief [[BPR-1593]]. RFC-BPR-0085 D4: each stop on the route, a
		/// numbered circle on an amber line, its source in a code chip, its
		/// readiness in its ring. [[BPR-1936]]: no file divider between stops.
		/// Each stop's chip already names its file, and the divider's chip sat
		/// on the rail and opened an empty band above a selected card.
		class route_delegate final : public QStyledItemDelegate
		{
		public:
			using QStyledItemDelegate::QStyledItemDelegate;
			/// RFC-BPR-0133. The tour's tab: every stop is a card on the base
			/// ground, with its own widget over its row.
			bool Document = false;
			/// RFC-BPR-0133. The drawer's follower: a row has no chat toggle,
			/// no grip and no waiting part's mark.
			bool Follow = false;

			[[nodiscard]] auto sizeHint(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const -> QSize override
			{
				// The current stop's card sets its own height.
				if (const auto given = aIndex.data(Qt::SizeHintRole); given.isValid() && given.toSize().height() > 0) {
					return given.toSize();
				}
				const auto metrics = QFontMetrics{ aOption.font };
				const auto code    = QFontMetrics{ code_font_of(aOption.font) };
				// [[BPR-2199]]. An option with no width (`sizeHintForRow`,
				// which the route's height is summed from) measures at the
				// width the list lays its rows out at, its viewport's, not a
				// guess: at a guessed 300 an excerpt one line long in a narrow
				// font wrapped to two at the drawer's real width, the route
				// fell short of its rows and scrolled.
				const auto* const view    = qobject_cast<const QAbstractScrollArea*>(aOption.widget);
				const auto        laidOut = view != nullptr && view->viewport()->width() > 0 ? view->viewport()->width() : 300;
				const auto        width   = std::max(120, aOption.rect.width() > 0 ? aOption.rect.width() : laidOut);
				auto              height  = 8 + std::max(ring_size_of(aOption.widget), metrics.height()) + 4 + code.height() + 6;
				const auto        excerpt = aIndex.data(excerpt_role).toString();
				if (!excerpt.isEmpty()) {
					// The lines `paint` draws it on: the same words, cut to two
					// lines' length, wrapped at the same width by whole words.
					// Its length over the width counts a line too few whenever
					// a word does not fit the end of the first.
					const auto room  = std::max(1, width - text_left_of(aOption.widget) - 11);
					const auto drawn = metrics.boundingRect(QRect{ 0, 0, room, 16'384 }, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, metrics.elidedText(excerpt, Qt::ElideRight, room * 2 - 20));
					const auto lines = std::clamp(static_cast<int>(std::ceil(static_cast<double>(drawn.height()) / std::max(1, metrics.lineSpacing()))), 1, 2);
					height += lines * metrics.lineSpacing() + 2;
				}
				return { width, height + 6 };
			}

			void paint(QPainter* aPainter, const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const override
			{
				aPainter->save();
				aPainter->setRenderHint(QPainter::Antialiasing, true);
				const auto& palette    = aOption.palette;
				const auto  ink        = palette.color(QPalette::Active, QPalette::WindowText);
				const auto  faint      = palette.color(QPalette::Active, QPalette::PlaceholderText);
				const auto  base       = palette.color(QPalette::Active, QPalette::Base);
				const auto  window     = palette.color(QPalette::Active, QPalette::Window);
				const auto  amber      = route_amber(palette);
				const auto  rect       = aOption.rect;
				const auto  current    = aIndex.data(current_role).toBool();
				const auto  selected   = aOption.state.testFlag(QStyle::State_Selected);
				const auto  hovered    = aOption.state.testFlag(QStyle::State_MouseOver);
				const auto  model      = aIndex.model();
				const auto  last       = aIndex.row() + 1 == model->rowCount();
				const auto  first      = aIndex.row() == 0;
				const auto  top        = rect.top();
				const auto  ringSize   = ring_size_of(aOption.widget);
				const auto  ringCentre = QPointF{ rect.left() + ring_left + ringSize / 2.0, top + 8.0 + ringSize / 2.0 };
				// A card's ground: in the route it hugs its row; in the tour's
				// tab the cards stand apart.
				const auto ground = QRectF{ rect.adjusted(card_left, 2, -2, Document ? -document_card_gap : -2) };
				// The route line, through every stop.
				auto line = amber;
				line.setAlphaF(0.55F);
				aPainter->setPen(QPen{ line, 2.0 });
				if (!first) {
					aPainter->drawLine(QPointF{ ringCentre.x(), static_cast<qreal>(rect.top()) }, QPointF{ ringCentre.x(), ringCentre.y() - ringSize / 2.0 });
				}
				if (!last) {
					aPainter->drawLine(QPointF{ ringCentre.x(), ringCentre.y() + ringSize / 2.0 }, QPointF{ ringCentre.x(), static_cast<qreal>(rect.bottom() + 1) });
				}
				// [[BPR-1925]]. The stop whose chat is beside the tour: the agent's
				// rule and a faint wash of its accent, under everything else.
				const auto agent     = agent_accent(palette);
				const auto discussed = !Follow && aIndex.data(discussed_role).toBool();
				if (discussed) {
					aPainter->setPen(QPen{ mixed(base, agent, 0.45), 1.0 });
					aPainter->setBrush(mixed(base, agent, 0.10));
					aPainter->drawRoundedRect(ground, 8.0, 8.0);
					aPainter->setPen(Qt::NoPen);
					aPainter->setBrush(agent);
					aPainter->drawRoundedRect(QRectF{ ground.left(), ground.top() + 6.0, 3.0, ground.height() - 12.0 }, 1.5, 1.5);
				}
				// [[BPR-1930]]. A stop a waiting part would remove, merge, split or
				// move: the proposal's grey, dashed, as a proposed stop is, until
				// the part is accepted.
				const auto revision = current || Follow ? 0 : aIndex.data(revision_role).toInt();
				const auto grey     = route_grey(palette);
				if (!discussed && revision != 0) {
					aPainter->setPen(QPen{ mixed(base, grey, 0.55), 1.0, Qt::DashLine });
					aPainter->setBrush(hovered || selected ? QBrush{ mixed(window, ink, 0.04) } : QBrush{ Qt::NoBrush });
					aPainter->drawRoundedRect(ground, 8.0, 8.0);
					aPainter->setPen(Qt::NoPen);
					aPainter->setBrush(grey);
					aPainter->drawRoundedRect(QRectF{ ground.left(), ground.top() + 6.0, 3.0, ground.height() - 12.0 }, 1.5, 1.5);
				}
				// The current stop's ground, and the selection's.
				if (!discussed && revision == 0 && (current || selected || hovered || Document)) {
					aPainter->setPen(current ? QPen{ mixed(base, amber, 0.55), 1.0 } : Document ? QPen{ mixed(base, ink, 0.16), 1.0 }
																								: QPen{ Qt::NoPen });
					aPainter->setBrush(current && !Document ? base : Document ? mixed(base, ink, 0.035)
																			  : mixed(window, ink, selected ? 0.07 : 0.04));
					aPainter->drawRoundedRect(ground, 8.0, 8.0);
					if (current) {
						aPainter->setPen(Qt::NoPen);
						aPainter->setBrush(amber);
						aPainter->drawRoundedRect(QRectF{ ground.left(), ground.top() + 6.0, 3.0, ground.height() - 12.0 }, 1.5, 1.5);
					}
				}
				// The grip, while it can be taken.
				if (!Document && !Follow && (hovered || selected)) {
					aPainter->setPen(Qt::NoPen);
					aPainter->setBrush(faint);
					for (int row = -1; row <= 1; ++row) {
						for (int column = 0; column <= 1; ++column) {
							aPainter->drawEllipse(QPointF{ rect.left() + 6.0 + column * 4.0, ringCentre.y() + row * 4.0 }, 1.1, 1.1);
						}
					}
				}
				// The ring: its acceptance.
				const auto acceptance = static_cast<core::tour_acceptance_state>(aIndex.data(acceptance_role).toInt());
				const auto ring       = QRectF{ ringCentre.x() - ringSize / 2.0, ringCentre.y() - ringSize / 2.0, static_cast<qreal>(ringSize), static_cast<qreal>(ringSize) };
				const auto number     = aIndex.data(number_role).toString();
				auto       small      = aOption.font;
				small.setWeight(QFont::DemiBold);
				small.setPointSizeF(std::max(1.0, small.pointSizeF() * 0.86));
				aPainter->setFont(small);
				if (revision != 0) {
					// [[BPR-1930]]. The grey ring of a stop a waiting part changes.
					aPainter->setPen(QPen{ grey, 1.6, revision == 1 ? Qt::DashLine : Qt::SolidLine });
					aPainter->setBrush(base);
					aPainter->drawEllipse(ring.adjusted(1.0, 1.0, -1.0, -1.0));
					aPainter->setPen(grey);
					aPainter->drawText(ring, Qt::AlignCenter, number);
				}
				if (revision == 0 && acceptance == core::tour_acceptance_state::accepted) {
					const auto green = route_green(palette);
					aPainter->setPen(QPen{ green, 1.6 });
					aPainter->setBrush(base);
					aPainter->drawEllipse(ring.adjusted(1.0, 1.0, -1.0, -1.0));
					auto       tick  = QPainterPath{ };
					const auto scale = ring.width() / base_ring_size;
					tick.moveTo(ring.left() + 6.5 * scale, ring.center().y() + 0.5 * scale);
					tick.lineTo(ring.left() + 9.5 * scale, ring.center().y() + 3.5 * scale);
					tick.lineTo(ring.right() - 6.0 * scale, ring.center().y() - 3.0 * scale);
					aPainter->setBrush(Qt::NoBrush);
					aPainter->drawPath(tick);
				} else if (revision == 0) {
					// Not accepted yet, or changed since accepted: yellow.
					aPainter->setPen(QPen{ amber, 1.6 });
					aPainter->setBrush(current ? amber : base);
					aPainter->drawEllipse(ring.adjusted(1.0, 1.0, -1.0, -1.0));
					aPainter->setPen(current ? base : mixed(ink, amber, 0.35));
					aPainter->drawText(ring, Qt::AlignCenter, number);
					if (acceptance == core::tour_acceptance_state::changed) {
						// Changed since accepted: a mark on the ring, so the
						// two yellows differ in any colours.
						auto       warn = QPainterPath{ };
						const auto x    = ring.right() - 3.0;
						const auto y    = ring.top() - 2.0;
						warn.moveTo(x, y);
						warn.lineTo(x + 5.0, y + 8.5);
						warn.lineTo(x - 5.0, y + 8.5);
						warn.closeSubpath();
						aPainter->setPen(QPen{ base, 1.5 });
						aPainter->setBrush(amber);
						aPainter->drawPath(warn);
					}
				}
				// A stop with a card over its row (the open stop; in the tour's
				// tab, every stop) writes its own title, source and words there.
				if (aIndex.data(card_role).toBool()) {
					aPainter->restore();
					return;
				}
				// The title, and what is wrong with the stop, at the right.
				auto title = aOption.font;
				title.setWeight(QFont::DemiBold);
				// [[BPR-1930]]. A stop proposed for removal reads struck through.
				title.setStrikeOut(revision == 1);
				const auto left = rect.left() + text_left_of(aOption.widget);
				int        right;
				// [[BPR-1925]] v002. Every stop's chat toggle at the right of its
				// title: pressed while its chat is in the column. A click on
				// it is the outline's (`route_chat_box`).
				if (Follow) {
					right = rect.right() - 10;
				} else {
					const auto turns = static_cast<std::size_t>(std::max(0, aIndex.data(chat_role).toInt()));
					const auto box   = route_chat_box(rect, aOption.font, turns, ringSize);
					aPainter->setFont(aOption.font);
					paint_chat_toggle(*aPainter, box, palette, turns, discussed, hovered && box.contains(aOption.widget != nullptr ? QPointF{ aOption.widget->mapFromGlobal(QCursor::pos()) } : QPointF{ }));
					right = static_cast<int>(box.left()) - 8;
				}
				// [[BPR-1930]]. What the waiting part does to this stop, in a grey
				// pill: Remove, Merges with 3, Split in 2, Moves to 1.
				if (const auto note = aIndex.data(revision_note_role).toString(); revision != 0 && !note.isEmpty()) {
					const auto metrics = QFontMetrics{ small };
					const auto width   = metrics.horizontalAdvance(note) + 14;
					const auto pill    = QRectF{ static_cast<qreal>(right - width), ring.center().y() - (metrics.height() + 4) / 2.0, static_cast<qreal>(width), metrics.height() + 4.0 };
					aPainter->setPen(QPen{ mixed(base, grey, 0.6), 1.0 });
					aPainter->setBrush(mixed(base, grey, 0.12));
					aPainter->drawRoundedRect(pill, pill.height() / 2.0, pill.height() / 2.0);
					aPainter->setFont(small);
					aPainter->setPen(mixed(ink, grey, 0.4));
					aPainter->drawText(pill, Qt::AlignCenter, note);
					right -= width + 8;
				}
				if (aIndex.data(attention_role).toBool()) {
					const auto words        = QObject::tr("Lines changed");
					const auto smallMetrics = QFontMetrics{ small };
					const auto w            = smallMetrics.horizontalAdvance(words);
					aPainter->setFont(small);
					aPainter->setPen(amber);
					aPainter->drawText(QRect{ right - w, static_cast<int>(ring.top()), w + 1, ringSize }, Qt::AlignRight | Qt::AlignVCenter, words);
					auto       warn = QPainterPath{ };
					const auto wx   = right - w - 14.0;
					warn.moveTo(wx + 5.0, ring.center().y() - 5.0);
					warn.lineTo(wx + 10.0, ring.center().y() + 4.0);
					warn.lineTo(wx, ring.center().y() + 4.0);
					warn.closeSubpath();
					aPainter->setBrush(Qt::NoBrush);
					aPainter->setPen(QPen{ amber, 1.2 });
					aPainter->drawPath(warn);
					right -= w + 20;
				}
				aPainter->setFont(title);
				aPainter->setPen(revision == 1 ? faint : ink);
				const auto words = QFontMetrics{ title }.elidedText(aIndex.data(Qt::DisplayRole).toString(), Qt::ElideRight, std::max(10, right - left));
				aPainter->drawText(QRect{ left, static_cast<int>(ring.top()), std::max(10, right - left), ringSize }, Qt::AlignLeft | Qt::AlignVCenter, words);
				// Its source, in the code's figures.
				auto       y      = static_cast<int>(ring.bottom()) + 4;
				const auto source = aIndex.data(source_role).toString();
				if (!source.isEmpty()) {
					const auto code = code_font_of(aOption.font);
					const auto cm   = QFontMetrics{ code };
					const auto chip = QRectF{ static_cast<qreal>(left), static_cast<qreal>(y), static_cast<qreal>(std::min(cm.horizontalAdvance(source) + 12, rect.right() - 10 - left)), static_cast<qreal>(cm.height() + 2) };
					aPainter->setPen(QPen{ mixed(base, ink, 0.18), 1.0 });
					aPainter->setBrush(mixed(window, ink, 0.05));
					aPainter->drawRoundedRect(chip, 4.0, 4.0);
					auto boldCode = code;
					boldCode.setWeight(QFont::DemiBold);
					aPainter->setFont(boldCode);
					aPainter->setPen(mixed(ink, window, 0.15));
					aPainter->drawText(chip, Qt::AlignCenter, cm.elidedText(source, Qt::ElideMiddle, static_cast<int>(chip.width()) - 10));
					y += cm.height() + 6;
				}
				// A line or two of its explanation, on the route.
				const auto excerpt = aIndex.data(excerpt_role).toString();
				if (!excerpt.isEmpty()) {
					aPainter->setFont(aOption.font);
					aPainter->setPen(mixed(ink, window, 0.3));
					const auto bounds = QRect{ left, y, rect.right() - 10 - left, rect.bottom() - y - 4 };
					aPainter->drawText(bounds, Qt::AlignLeft | Qt::AlignTop | Qt::TextWordWrap, QFontMetrics{ aOption.font }.elidedText(excerpt, Qt::ElideRight, bounds.width() * 2 - 20));
				}
				if (aOption.state.testFlag(QStyle::State_HasFocus) && aOption.widget != nullptr && aOption.widget->hasFocus()) {
					aPainter->setPen(QPen{ palette.color(QPalette::Active, QPalette::Highlight), 2.0 });
					aPainter->setBrush(Qt::NoBrush);
					aPainter->drawRoundedRect(QRectF{ rect.adjusted(card_left + 1, 3, -3, -3) }, 8.0, 8.0);
				}
				aPainter->restore();
			}
		};

		/// \brief [[BPR-1784]]. A quiet link, as the agent setup draws Change: words in
		/// the accent, no frame, a focus ring when the keyboard is on it.
		class step_change final : public QPushButton
		{
		public:
			using QPushButton::QPushButton;

			[[nodiscard]] auto sizeHint() const -> QSize override
			{
				const auto metrics = QFontMetrics{ font() };
				return { metrics.horizontalAdvance(text()) + 12, metrics.height() + 6 };
			}

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				auto bold = font();
				bold.setWeight(QFont::DemiBold);
				painter.setFont(bold);
				painter.setPen(palette().color(QPalette::Active, QPalette::Highlight));
				painter.drawText(rect(), Qt::AlignCenter, text());
				if (hasFocus()) {
					painter.setPen(QPen{ palette().color(QPalette::Active, QPalette::Highlight), 1.5 });
					painter.setBrush(Qt::NoBrush);
					painter.drawRoundedRect(QRectF{ rect() }.adjusted(1.0, 1.0, -1.0, -1.0), 5.0, 5.0);
				}
			}
		};

		/// \brief [[BPR-1593]]. The code around the stop's lines, numbered, under
		/// the amber bracket, as the comparison draws the open thread's lines.
		class excerpt_view final : public QWidget
		{
		public:
			explicit excerpt_view(QWidget* aParent)
				: QWidget{ aParent }
			{
				setObjectName(QStringLiteral("tourStopExcerpt"));
				setAccessibleName(tr("The stop's code"));
				setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
			}
			std::optional<tour_excerpt> Shown;

			void present(std::optional<tour_excerpt> aExcerpt)
			{
				const auto hasLines = aExcerpt.has_value() && !aExcerpt->Lines.empty();
				Shown               = std::move(aExcerpt);
				setVisible(hasLines);
				updateGeometry();
				update();
			}
			[[nodiscard]] auto sizeHint() const -> QSize override
			{
				const auto lines = Shown ? static_cast<int>(Shown->Lines.size()) : 0;
				return { 300, 12 + lines * QFontMetrics{ code_font_of(font()) }.lineSpacing() };
			}

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				if (!Shown) {
					return;
				}
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto ink    = palette().color(QPalette::Active, QPalette::WindowText);
				const auto base   = palette().color(QPalette::Active, QPalette::Base);
				const auto amber  = route_amber(palette());
				const auto code   = code_font_of(font());
				const auto cm     = QFontMetrics{ code };
				const auto gutter = cm.horizontalAdvance(QString::number(Shown->First + Shown->Lines.size())) + 20;
				painter.setPen(QPen{ mixed(base, ink, 0.16), 1.0 });
				painter.setBrush(base);
				painter.drawRoundedRect(QRectF{ rect() }.adjusted(0.5, 0.5, -0.5, -0.5), 6.0, 6.0);
				painter.setFont(code);
				for (std::size_t index = 0U; index < Shown->Lines.size(); ++index) {
					const auto number = Shown->First + static_cast<std::uint32_t>(index);
					const auto y      = 6 + static_cast<int>(index) * cm.lineSpacing();
					const auto inside = number >= Shown->StopFirst && number <= Shown->StopLast;
					if (inside) {
						auto wash = amber;
						wash.setAlphaF(0.16F);
						painter.fillRect(QRect{ 1, y, width() - 2, cm.lineSpacing() }, wash);
						painter.fillRect(QRect{ 1, y, 3, cm.lineSpacing() }, amber);
					}
					painter.setPen(inside ? ink : mixed(ink, base, 0.5));
					painter.drawText(QRect{ 8, y, gutter - 14, cm.lineSpacing() }, Qt::AlignRight | Qt::AlignVCenter, QString::number(number));
					painter.setPen(ink);
					painter.drawText(QRect{ gutter, y, width() - gutter - 8, cm.lineSpacing() }, Qt::AlignLeft | Qt::AlignVCenter, cm.elidedText(Shown->Lines[index], Qt::ElideRight, width() - gutter - 8));
				}
			}
		};

		// The list translates a drag to one semantic move. Only the accepted
		// projection may reorder its rows, so a refused drop leaves them intact.
		class tour_outline final : public QListWidget
		{
		public:
			using QListWidget::QListWidget;
			std::function<void(std::size_t)> Move;
			/// [[BPR-1925]] v002. A press on a stop's chat toggle, by row: the
			/// toggle's, not the row's (the row would choose the stop).
			std::function<void(int)> ChatToggle;
			/// [[BPR-1936]]. A press on the current stop's row while its card
			/// is collapsed, or Space on it, opens or closes its card.
			std::function<void()> CardToggle;
			/// RFC-BPR-0133. The follower: no chat toggle to press, no row to drag.
			bool Follow = false;

		protected:
			void mousePressEvent(QMouseEvent* aEvent) override
			{
				if (const auto row = chat_toggle_at(aEvent->position().toPoint()); aEvent->button() == Qt::LeftButton && row >= 0 && ChatToggle) {
					aEvent->accept();
					ChatToggle(row);
					return;
				}
				if (const auto* const item = itemAt(aEvent->position().toPoint()); aEvent->button() == Qt::LeftButton && aEvent->modifiers() == Qt::NoModifier && item != nullptr && item->data(current_role).toBool() && !item->data(card_role).toBool() && !on_handle(aEvent->position().toPoint()) && CardToggle) {
					aEvent->accept();
					CardToggle();
					return;
				}
				DragFromHandle = aEvent->button() == Qt::LeftButton && on_handle(aEvent->position().toPoint());
				QListWidget::mousePressEvent(aEvent);
			}
			void mouseReleaseEvent(QMouseEvent* aEvent) override
			{
				if (chat_toggle_at(aEvent->position().toPoint()) >= 0) {
					aEvent->accept();
					return;
				}
				QListWidget::mouseReleaseEvent(aEvent);
			}
			void keyPressEvent(QKeyEvent* aEvent) override
			{
				if (aEvent->key() == Qt::Key_Space && aEvent->modifiers() == Qt::NoModifier && currentItem() != nullptr && currentItem()->data(current_role).toBool() && CardToggle) {
					aEvent->accept();
					CardToggle();
					return;
				}
				QListWidget::keyPressEvent(aEvent);
			}
			void mouseMoveEvent(QMouseEvent* aEvent) override
			{
				viewport()->setCursor(!Follow && on_handle(aEvent->position().toPoint()) ? Qt::OpenHandCursor : Qt::ArrowCursor);
				QListWidget::mouseMoveEvent(aEvent);
			}
			void startDrag(Qt::DropActions) override
			{
				Dragged = currentItem() ? currentItem()->data(Qt::UserRole).toULongLong() : 0;
				if (Follow || !Dragged || !DragFromHandle || selectedItems().empty()) {
					return;
				}
				// QAbstractItemView's default drag removes source rows after a
				// successful Move. Projection already performed that semantic move.
				auto* drag = new QDrag{ this };
				drag->setMimeData(model()->mimeData(selectedIndexes()));
				drag->exec(Qt::MoveAction, Qt::MoveAction);
				drag->deleteLater();
				Dragged = 0;
			}
			void dropEvent(QDropEvent* aEvent) override
			{
				if (aEvent->source() != this || !Dragged || !currentItem() || currentItem()->data(Qt::UserRole).toULongLong() != Dragged) {
					aEvent->ignore();
					return;
				}
				const auto index       = indexAt(aEvent->position().toPoint());
				auto       destination = index.isValid() ? index.row() : count();
				if (dropIndicatorPosition() == QAbstractItemView::BelowItem) {
					++destination;
				}
				const auto selected  = selectedItems();
				const auto preceding = std::ranges::count_if(selected, [&](auto* aItem) { return row(aItem) < destination; });
				destination -= static_cast<int>(preceding);
				if (destination >= 0 && destination <= count() - selected.size() && Move) {
					Move(static_cast<std::size_t>(destination));
				}
				aEvent->setDropAction(Qt::MoveAction);
				aEvent->accept();
			}

		private:
			/// The row whose painted toggle is under `aPosition`, or -1. The
			/// current stop's toggle is a real button in its card.
			[[nodiscard]] auto chat_toggle_at(const QPoint& aPosition) const -> int
			{
				const auto* item = itemAt(aPosition);
				if (Follow || item == nullptr || item->data(card_role).toBool()) {
					return -1;
				}
				const auto box = route_chat_box(visualItemRect(item), font(), static_cast<std::size_t>(std::max(0, item->data(chat_role).toInt())), ring_size_of(this));
				return box.contains(QPointF{ aPosition }) ? row(item) : -1;
			}
			bool on_handle(const QPoint& aPosition) const
			{
				const auto* item = itemAt(aPosition);
				return item && aPosition.x() - visualItemRect(item).left() < std::max(18, fontMetrics().height()) + 6;
			}
			bool       DragFromHandle = false;
			qulonglong Dragged        = 0;
		};
		/// \brief [[BPR-1991]]. The route between the head and the agent bar.
		/// It asks no more width than the tab itself does (`minimumSizeHint`,
		/// 280), as when the drawer's scroll area held the whole tab: a narrow
		/// drawer narrows the route rather than scrolling it sideways.
		class route_body final : public QWidget
		{
		public:
			using QWidget::QWidget;
			[[nodiscard]] auto minimumSizeHint() const -> QSize override
			{
				const auto natural = QWidget::minimumSizeHint();
				return { std::min(natural.width(), 260), natural.height() };
			}
		};
		auto paragraph(const QString& aText, QWidget* aParent) -> QLabel*
		{
			auto* label = new QLabel{ aText, aParent };
			label->setWordWrap(true);
			label->setTextFormat(Qt::PlainText);
			label->setTextInteractionFlags(Qt::TextSelectableByMouse);
			return label;
		}
		void reveal_focus(QWidget* aWidget)
		{
			for (auto* parent = aWidget->parentWidget(); parent; parent = parent->parentWidget()) {
				if (auto* scroll = qobject_cast<QScrollArea*>(parent)) {
					scroll->ensureWidgetVisible(aWidget, 8, 8);
				}
			}
		}
		void update_text(QPlainTextEdit* aEditor, const std::string& aText)
		{
			// QTextDocument uses paragraph separators internally. A save acknowledgement
			// must not replace an unchanged document just because its raw source uses CRLF.
			const auto text = QString::fromStdString(aText).replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
			if (aEditor->toPlainText() != text) {
				const auto block = QSignalBlocker{ aEditor };
				aEditor->setPlainText(text);
			}
		}
	}

	/// \brief [[BPR-1757]]. A stop's actions on one row that keeps to
	/// the width it is given.
	///
	/// \details Its fixed parts (the writing button and More) always show,
	/// unless something else hid them. Each yielding action shows, in the
	/// order it was added, only while it is wanted and the row has room for
	/// it whole; otherwise it waits behind More, whose menu offers every one
	/// of them. Nothing on the row is squeezed below its words, and the row
	/// asks its parent for no more than its fixed parts.
	class stop_action_row final : public QWidget
	{
	public:
		explicit stop_action_row(QWidget* const aParent)
			: QWidget{ aParent }
			, Row{ new QHBoxLayout{ this } }
		{
			setObjectName(QStringLiteral("tourStopActions"));
			Row->setContentsMargins(0, 0, 0, 0);
			Row->setSpacing(2);
		}

		[[nodiscard]] auto row() const noexcept -> QHBoxLayout*
		{
			return Row;
		}

		/// \brief Makes \p aButton, already on the row, give way before every
		/// yielding action added ahead of it.
		void yield(QAbstractButton* const aButton, const bool aWanted)
		{
			Yielding.push_back({ aButton, aWanted });
			refit();
		}

		void want(const QAbstractButton* const aButton, const bool aWanted)
		{
			for (auto& entry : Yielding) {
				if (entry.Button == aButton) {
					entry.Wanted = aWanted;
				}
			}
			refit();
		}

		[[nodiscard]] auto sizeHint() const -> QSize override
		{
			auto parts = std::vector<const QWidget*>{ };
			fixed_parts(parts);
			for (const auto& entry : Yielding) {
				if (entry.Wanted) {
					parts.push_back(entry.Button);
				}
			}
			return QSize{ width_of(parts), Row->sizeHint().height() };
		}

		[[nodiscard]] auto minimumSizeHint() const -> QSize override
		{
			auto parts = std::vector<const QWidget*>{ };
			fixed_parts(parts);
			return QSize{ width_of(parts), Row->minimumSize().height() };
		}

	protected:
		void resizeEvent(QResizeEvent* const aEvent) override
		{
			QWidget::resizeEvent(aEvent);
			refit();
		}

		auto event(QEvent* const aEvent) -> bool override
		{
			// A part's words changed (Enhance text, Enhance selection).
			if (aEvent->type() == QEvent::LayoutRequest) {
				refit();
			}
			return QWidget::event(aEvent);
		}

	private:
		struct yielding
		{
			QAbstractButton* Button = nullptr;
			bool             Wanted = false;
		};

		[[nodiscard]] auto is_yielding(const QWidget* const aWidget) const -> bool
		{
			return std::ranges::any_of(Yielding, [aWidget](const yielding& aEntry) { return aEntry.Button == aWidget; });
		}

		void fixed_parts(std::vector<const QWidget*>& aParts) const
		{
			for (auto index = 0; index < Row->count(); ++index) {
				if (const auto* const part = Row->itemAt(index)->widget(); part != nullptr && !part->isHidden() && !is_yielding(part)) {
					aParts.push_back(part);
				}
			}
		}

		[[nodiscard]] auto width_of(const std::vector<const QWidget*>& aParts) const -> int
		{
			auto width = 0;
			for (const auto* const part : aParts) {
				width += part->sizeHint().width();
			}
			return width + Row->spacing() * std::max(0, static_cast<int>(aParts.size()) - 1);
		}

		void refit()
		{
			if (Fitting) {
				return;
			}
			Fitting   = true;
			auto used = std::vector<const QWidget*>{ };
			fixed_parts(used);
			auto room = true;
			for (const auto& entry : Yielding) {
				auto show = false;
				if (entry.Wanted && room) {
					used.push_back(entry.Button);
					show = width_of(used) <= width();
					if (!show) {
						used.pop_back();
						room = false;
					}
				}
				if (entry.Button->isHidden() == show) {
					entry.Button->setVisible(show);
				}
			}
			Fitting = false;
		}

		QHBoxLayout*          Row = nullptr;
		std::vector<yielding> Yielding;
		bool                  Fitting = false;
	};

	review_tour_editor::review_tour_editor(QWidget* aParent)
		: QWidget{ aParent }
	{
		setObjectName(QStringLiteral("reviewTourEditor"));
		setAccessibleName(tr("Prepare review tour"));
		// [[BPR-2459]]. Zoomed in the tour's tab, a native button would take
		// the platform's square bezel and stand cut against its card's edge:
		// each keeps the interface's size and look, as a drawer's do.
		keep_native_buttons_at_interface_size(*this);
		connect(qApp, &QGuiApplication::focusWindowChanged, this, [this](QWindow* aWindow) {
			// [[BPR-1900]]. A drafting run goes on in the background.
			if (aWindow != window()->windowHandle() && WritingCancel && !RunningHook && !RunningDraft) {
				WritingCancel();
			}
		});
		// RFC-BPR-0085 D4 and RFC-BPR-0133. One tour, two places: the route
		// in the drawer (layout A) and the document of the tour's own tab in
		// the main pane. Every control is made once and moved between them,
		// so both are the same tour.
		// [[BPR-1991]]. RFC-BPR-0099, three bands: the head, which says where
		// the tour stands and carries its one publication action; the route,
		// the only part that scrolls; and the agent bar, at the bottom at
		// every route length.
		auto* const bands = new QVBoxLayout{ this };
		bands->setContentsMargins(0, 0, 0, 0);
		bands->setSpacing(0);
		Head = new tour_head_bar{ QStringLiteral("tourHead"), this };
		Head->set_dispatch([this](const core::tour_head_action aAction) { trigger_head(aAction); });
		bands->addWidget(Head);
		// RFC-BPR-0133 ([[BPR-2448]]). Edit tour, the follower's one way to
		// the writer's tools: the tour's tab, at the stop the follower is at.
		EditTour = new quiet_push_button{ tr("Edit tour"), Head };
		EditTour->setObjectName(QStringLiteral("tourEditTour"));
		EditTour->setIcon(conversation_icon(conversation_glyph::edit, palette()));
		EditTour->setToolTip(tr("Open the tour in its tab, at this stop, to write it"));
		EditTour->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		connect(EditTour, &QPushButton::clicked, this, [this] {
			if (EditTourDispatch) {
				EditTourDispatch();
			}
		});
		Head->set_trailing(EditTour);
		EditTour->hide();
		RouteScroll = new QScrollArea{ this };
		// The name the drawer's own scroll area had, which the route now owns.
		RouteScroll->setObjectName(QStringLiteral("workbenchTourScroll"));
		RouteScroll->setWidgetResizable(true);
		RouteScroll->setFrameShape(QFrame::NoFrame);
		RouteScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
		// The wheel and the route's own controls scroll it; the area itself
		// takes no keyboard focus, as the drawer's did not inside the tab.
		RouteScroll->setFocusPolicy(Qt::NoFocus);
		auto* const routeBody = new route_body{ RouteScroll };
		routeBody->setObjectName(QStringLiteral("tourRouteBody"));
		auto* layout = new QVBoxLayout{ routeBody };
		layout->setContentsMargins(0, 0, 0, 0);
		layout->setSpacing(0);
		RouteScroll->setWidget(routeBody);
		bands->addWidget(RouteScroll, 1);
		// [[BPR-2180]]. While the private tour loads, its place under the head
		// waits as the stop cards it will show, in either mode.
		auto* const veil = new pending_veil{ *this, pending_shape::cards, tr("Private tour"), RouteScroll };
		veil->setObjectName(QStringLiteral("tourPendingVeil"));
		veil->set_placeholder_count(4);

		// [[BPR-2051]], owner decision 2026-11-11 ("A + footer 1"): no band
		// asks for setup here. The pull request window's footer says when the
		// chosen agent needs setup and leads to Settings.

		// [[BPR-1900]]. The tour's own agent session: Draft the tour, its
		// proposal, and the transcript, which opens only when asked.
		TourAgentPanel = new tour_agent_panel{ this };
		// [[BPR-1914]] v003. The side chats: docked at the window's right edge
		// by the window; until then a window of their own.
		SideChat = new tour_side_chat{ };
		SideChat->setParent(this, Qt::Window);
		SideChat->set_reveal_dispatch([this](const core::tour_thread& aThread) { reveal_part(aThread); });
		// [[BPR-1995]], RFC-BPR-0100 AC04. Review each in the tour: the tour
		// goes to the revision's first part still waiting, marked grey.
		SideChat->set_review_dispatch([this](const core::tour_agent_run_id aRun) { review_revision(aRun); });
		// [[BPR-2014]]. Accept on a stop's own proposal accepts that stop.
		TourAgentPanel->set_own_accept_dispatch([this](const core::tour_stop_id aStop, const std::string& aText) { accept_proposed_stop_text(aStop, aText); });
		SideChat->set_own_accept_dispatch([this](const core::tour_stop_id aStop, const std::string& aText) { accept_proposed_stop_text(aStop, aText); });
		// [[BPR-1925]]. The tour marks the part under discussion and counts
		// each part's chat as the chat changes.
		SideChat->set_change_observer([this] { mark_side_chat(); });
		TourAgentPanel->set_chat_dispatch([this] { toggle_side_chat(core::tour_thread{ }); });
		// [[BPR-1925]] v003, owner on v002: "this whole section probably just
		// goes away and we move the accept into the stops directly". Each
		// pending part of a proposal waits on the part it changes.
		TourAgentPanel->set_proposal_placer([this] { begin_proposals(); }, [this](const std::size_t aIndex, const core::tour_proposal_item& aItem, QWidget* aBox) { return place_proposal(aIndex, aItem, aBox); });
		DraftFailure = new failure_notice_card{ TourAgentPanel };
		connect(static_cast<failure_notice_card*>(DraftFailure)->Open, &QPushButton::clicked, this, [this] { open_failed_run(); });
		// [[BPR-2509]]. Draft Tour's failure is asked again from where it
		// is read: Try again is the draft's own control, pressed.
		DraftRetry = new quiet_push_button{ tr("Try again"), DraftFailure };
		DraftRetry->setObjectName(QStringLiteral("tourDraftRetry"));
		DraftRetry->setToolTip(tr("Asks the drafting agent to draft the tour again."));
		static_cast<failure_notice_card*>(DraftFailure)->offer(DraftRetry);
		connect(DraftRetry, &QPushButton::clicked, this, [this] {
			if (auto* const draft = TourAgentPanel->draft_button(); draft->isEnabled() && !RunningDraft) {
				draft->click();
			}
		});
		// [[BPR-2509]], owner 2026-12-04: "when we click draft tour there is
		// currently no feedback". Under the control that asked: what the
		// agent is doing and for how long while it drafts (the Agent tab's
		// live line), then how it ended; and the way to the whole tour's
		// conversation, where the request and its answer are.
		DraftProgressRow = new QWidget{ TourAgentPanel };
		DraftProgressRow->setObjectName(QStringLiteral("tourDraftProgress"));
		DraftProgressRow->setAccessibleName(tr("Draft Tour progress"));
		{
			auto* const column = new QVBoxLayout{ DraftProgressRow };
			column->setContentsMargins(0, 2, 0, 2);
			column->setSpacing(2);
			DraftLead = paragraph({ }, DraftProgressRow);
			DraftLead->setObjectName(QStringLiteral("tourDraftLead"));
			auto lead = DraftLead->font();
			lead.setWeight(QFont::DemiBold);
			DraftLead->setFont(lead);
			column->addWidget(DraftLead);
			DraftStatus = new agent_run_status_line{ DraftProgressRow };
			DraftStatus->setObjectName(QStringLiteral("tourDraftLiveStatus"));
			auto policy = QSizePolicy{ QSizePolicy::Ignored, QSizePolicy::Preferred };
			policy.setHeightForWidth(true);
			DraftStatus->setSizePolicy(policy);
			column->addWidget(DraftStatus);
			DraftConversation = new quiet_push_button{ tr("Open the conversation"), DraftProgressRow };
			DraftConversation->setObjectName(QStringLiteral("tourDraftConversation"));
			DraftConversation->setFlat(true);
			DraftConversation->setAttribute(Qt::WA_LayoutUsesWidgetRect);
			DraftConversation->setToolTip(tr("Opens the whole tour's conversation, where Draft Tour's request and its answer are."));
			column->addWidget(DraftConversation, 0, Qt::AlignLeft);
			connect(DraftConversation, &QPushButton::clicked, this, [this] { open_side_chat(core::tour_thread{ }); });
		}
		DraftProgressRow->hide();
		TourAgentPanel->set_progress_row(DraftProgressRow);
		TourAgentPanel->set_failure_notice(DraftFailure);
		// RFC-BPR-0133 ([[BPR-2446]]). The tour's tab: over the stops, the
		// document's title and one line of state, then the head card, which
		// takes the agent's row and the head while the tab shows.
		DocHeader = new QWidget{ routeBody };
		DocHeader->setObjectName(QStringLiteral("tourDocumentHeader"));
		{
			auto* const column = new QVBoxLayout{ DocHeader };
			column->setContentsMargins(0, 22, 0, 4);
			column->setSpacing(6);
			DocTitle = new QLabel{ tr("Tour"), DocHeader };
			DocTitle->setObjectName(QStringLiteral("tourDocumentTitle"));
			DocTitle->setTextFormat(Qt::PlainText);
			DocTitle->setWordWrap(true);
			DocTitle->setTextInteractionFlags(Qt::TextSelectableByMouse);
			auto title = DocTitle->font();
			title.setWeight(QFont::DemiBold);
			title.setPointSizeF(title.pointSizeF() * 1.6);
			DocTitle->setFont(title);
			// The owner, 2026-12-08: "I have no idea how to exit prepare tour
			// in author mode". The tab's way out, named, on its own title
			// row: the strip's small cross and Command-W were the only ones.
			// The draft is kept as it is whenever the tab closes.
			// [[BPR-2546]]. The actions keep their words: beside the title
			// while both fit, the title wrapping to give way; under it when
			// the tab is too narrow for the title's longest word beside them.
			auto* const titleRow = new detail::name_controls_row{ nullptr, 12, 6 };
			titleRow->set_controls_whole(true);
			titleRow->addWidget(DocTitle);
			DocTitleRow = new QHBoxLayout{ };
			DocTitleRow->setContentsMargins(0, 0, 0, 0);
			DocTitleRow->setSpacing(12);
			DocClose = new quiet_push_button{ tr("Close tour"), DocHeader };
			DocClose->setObjectName(QStringLiteral("tourDocumentClose"));
			DocClose->setAttribute(Qt::WA_LayoutUsesWidgetRect);
			DocClose->setToolTip(tr("Close the tour's tab and go back to the code. The tour is kept; Prepare review tour opens it again."));
			DocClose->setAccessibleDescription(tr("Closes the tour's tab. The tour is kept."));
			connect(DocClose, &QPushButton::clicked, this, [this] {
				if (CloseDispatch) {
					CloseDispatch();
				}
			});
			DocTitleRow->addWidget(DocClose, 0, Qt::AlignTop);
			titleRow->add_controls_layout(DocTitleRow);
			column->addLayout(titleRow);
			auto* const stateRow = new QHBoxLayout{ };
			stateRow->setSpacing(6);
			DocMark = new QLabel{ DocHeader };
			DocMark->setObjectName(QStringLiteral("tourDocumentMark"));
			DocMark->setFixedSize(16, 16);
			stateRow->addWidget(DocMark, 0, Qt::AlignTop);
			DocState = new QLabel{ DocHeader };
			DocState->setObjectName(QStringLiteral("tourDocumentState"));
			DocState->setTextFormat(Qt::PlainText);
			DocState->setWordWrap(true);
			DocState->setForegroundRole(QPalette::PlaceholderText);
			DocState->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
			stateRow->addWidget(DocState, 1);
			column->addLayout(stateRow);
		}
		DocHeader->hide();
		layout->addWidget(DocHeader);
		HeadCard = new document_card{ routeBody };
		HeadCard->setObjectName(QStringLiteral("tourDocumentHead"));
		HeadCard->setAccessibleName(tr("Tour drafting and publication"));
		{
			auto* const column = new QVBoxLayout{ HeadCard };
			column->setContentsMargins(4, 4, 4, 4);
			column->setSpacing(0);
		}
		HeadCard->hide();
		layout->addWidget(HeadCard);
		layout->addWidget(TourAgentPanel);
		// [[BPR-2676]]. The pull request moved under the tour: said once,
		// here, over the stops, with the one press that brings along every
		// stop whose code is the same and then only the stops that need the
		// author, each with where it was, where its code is now and what may
		// be done about it. The owner, 2026-12-18: "Updating an already
		// published tour after updating a PR is so freaking janky that I
		// want to give up." Before, such a tour said only "Published", and
		// its preview "Complete every stop with an exact available source".
		MovedNotice = new document_card{ routeBody };
		MovedNotice->setObjectName(QStringLiteral("tourMovedNotice"));
		MovedNotice->setAccessibleName(tr("The pull request moved"));
		{
			auto* const column = new QVBoxLayout{ MovedNotice };
			column->setContentsMargins(14, 12, 14, 12);
			column->setSpacing(6);
			MovedTitle = new QLabel{ MovedNotice };
			MovedTitle->setObjectName(QStringLiteral("tourMovedTitle"));
			MovedTitle->setTextFormat(Qt::PlainText);
			MovedTitle->setWordWrap(true);
			MovedTitle->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
			auto strong = MovedTitle->font();
			strong.setWeight(QFont::DemiBold);
			MovedTitle->setFont(strong);
			column->addWidget(MovedTitle);
			MovedDetail = new QLabel{ MovedNotice };
			MovedDetail->setObjectName(QStringLiteral("tourMovedDetail"));
			MovedDetail->setTextFormat(Qt::PlainText);
			MovedDetail->setWordWrap(true);
			MovedDetail->setForegroundRole(QPalette::PlaceholderText);
			MovedDetail->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
			column->addWidget(MovedDetail);
			auto* const actions = new detail::wrapping_row{ nullptr, 6, 6 };
			actions->set_last_trails(false);
			// [[BPR-2679]]. Fix with the agent leads the notice's actions
			// (owner, 2026-12-18: "there's no agentic way to fix up the tour
			// which is what I really want most of the time"). It asks the
			// agent where each stop that needs the author is now and what it
			// should say there; the answer waits in the rows below as a
			// proposal for each stop, with Accept all here.
			MovedFix = new QPushButton{ MovedNotice };
			MovedFix->setObjectName(QStringLiteral("tourMovedFix"));
			MovedFix->setAttribute(Qt::WA_LayoutUsesWidgetRect);
			MovedFix->hide();
			connect(MovedFix, &QPushButton::clicked, this, [this] {
				if (TourFixStart && Shown.Draft && !Shown.Loading && !FixView.Running) {
					TourFixStart();
				}
			});
			actions->addWidget(MovedFix);
			MovedFixAll = new QPushButton{ MovedNotice };
			MovedFixAll->setObjectName(QStringLiteral("tourMovedFixAll"));
			MovedFixAll->setAttribute(Qt::WA_LayoutUsesWidgetRect);
			MovedFixAll->hide();
			connect(MovedFixAll, &QPushButton::clicked, this, [this] {
				if (Shown.Draft && FixView.Proposal) {
					decide_fix(core::acceptable_fixes(*Shown.Draft, *FixView.Proposal), core::tour_fix_decision::accepted);
				} }, Qt::QueuedConnection);
			actions->addWidget(MovedFixAll);
			MovedFixStop = new quiet_push_button{ tr("Stop"), MovedNotice };
			MovedFixStop->setObjectName(QStringLiteral("tourMovedFixStop"));
			MovedFixStop->setAttribute(Qt::WA_LayoutUsesWidgetRect);
			MovedFixStop->setToolTip(tr("Stop the agent. Nothing in the tour changes."));
			MovedFixStop->hide();
			connect(MovedFixStop, &QPushButton::clicked, this, [this] {
				if (TourStop) {
					TourStop();
				}
			});
			actions->addWidget(MovedFixStop);
			MovedFollow = new QPushButton{ QString::fromUtf8(core::tour_follow_head_words()), MovedNotice };
			MovedFollow->setObjectName(QStringLiteral("tourMovedFollow"));
			MovedFollow->setAttribute(Qt::WA_LayoutUsesWidgetRect);
			MovedFollow->setDefault(true);
			MovedFollow->setToolTip(tr("Moves every stop whose code is the same at the new head onto its lines there. Nothing is sent to GitHub; %1 takes it back.").arg(QKeySequence{ QKeySequence::Undo }.toString(QKeySequence::NativeText)));
			connect(MovedFollow, &QPushButton::clicked, this, [this] {
				if (!Dispatch || !Shown.Draft || Shown.Loading) {
					return;
				}
				if (const auto command = core::prepare_tour_follow_head(*Shown.Draft)) {
					hold_scroll();
					Dispatch(*command);
				}
			});
			actions->addWidget(MovedFollow);
			column->addLayout(actions);
			// What the agent is doing, proposed, or why it proposed nothing.
			MovedFixStatus = new QLabel{ MovedNotice };
			MovedFixStatus->setObjectName(QStringLiteral("tourMovedFixStatus"));
			MovedFixStatus->setTextFormat(Qt::PlainText);
			MovedFixStatus->setWordWrap(true);
			MovedFixStatus->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
			MovedFixStatus->hide();
			column->addWidget(MovedFixStatus);
			MovedStops = new QWidget{ MovedNotice };
			MovedStops->setObjectName(QStringLiteral("tourMovedStops"));
			auto* const rows = new QVBoxLayout{ MovedStops };
			rows->setContentsMargins(0, 4, 0, 0);
			rows->setSpacing(10);
			column->addWidget(MovedStops);
		}
		MovedNotice->hide();
		layout->addWidget(MovedNotice);

		// What needs saying before the tour: a GitHub tour to load, a save to
		// retry, a conflict to settle, what changed on the website.
		Notices           = new QWidget{ this };
		auto* const notes = new QVBoxLayout{ Notices };
		notes->setContentsMargins(10, 8, 10, 4);
		notes->setSpacing(6);
		Imports = new QComboBox{ Notices };
		Imports->setObjectName(QStringLiteral("tourImportChoices"));
		Imports->setAccessibleName(tr("GitHub tour index and list"));
		Imports->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
		Import = new quiet_push_button{ tr("Load selected GitHub tour"), Notices };
		Import->setObjectName(QStringLiteral("tourImport"));
		connect(Import, &QPushButton::clicked, this, [this] { trigger(tour_editor_action::import_selected); });
		notes->addWidget(Imports);
		notes->addWidget(Import);
		RevisionChanges = new QLabel{ Notices };
		RevisionChanges->setObjectName(QStringLiteral("tourRevisionChanges"));
		RevisionChanges->setWordWrap(true);
		notes->addWidget(RevisionChanges);
		NextChanged = new QPushButton{ tr("Next changed stop"), Notices };
		NextChanged->setObjectName(QStringLiteral("tourNextChanged"));
		notes->addWidget(NextChanged, 0, Qt::AlignLeft);
		connect(NextChanged, &QPushButton::clicked, this, [this] { next_changed_stop(); });
		Conflict = new QPlainTextEdit{ Notices };
		Conflict->setObjectName(QStringLiteral("tourConflict"));
		Conflict->setAccessibleName(tr("Saved copy from another window"));
		Conflict->setReadOnly(true);
		Conflict->hide();
		notes->addWidget(Conflict);
		auto* const conflictRow = new QHBoxLayout{ };
		Retry                   = new quiet_push_button{ tr("Retry local save"), Notices };
		connect(Retry, &QPushButton::clicked, this, [this] {if(Action){Action(tour_editor_action::retry_save);} });
		conflictRow->addWidget(Retry);
		UseSaved = new QPushButton{ tr("Discard my edits and use saved copy"), Notices };
		connect(UseSaved, &QPushButton::clicked, this, [this] {if(Action){Action(tour_editor_action::use_saved_copy);} });
		conflictRow->addWidget(UseSaved);
		KeepLocalConflict = new QPushButton{ tr("Keep my proposed version"), Notices };
		KeepLocalConflict->setObjectName(QStringLiteral("tourKeepLocalConflict"));
		connect(KeepLocalConflict, &QPushButton::clicked, this, [this] { trigger(tour_editor_action::keep_local_conflict); });
		conflictRow->addWidget(KeepLocalConflict);
		UseRemoteConflict = new QPushButton{ tr("Use website version"), Notices };
		UseRemoteConflict->setObjectName(QStringLiteral("tourUseRemoteConflict"));
		connect(UseRemoteConflict, &QPushButton::clicked, this, [this] { trigger(tour_editor_action::use_remote_conflict); });
		conflictRow->addWidget(UseRemoteConflict);
		conflictRow->addStretch(1);
		notes->addLayout(conflictRow);
		WritingStatus = paragraph({ }, Notices);
		WritingStatus->setObjectName(QStringLiteral("tourWritingStatus"));
		WritingStatus->setForegroundRole(QPalette::PlaceholderText);
		notes->addWidget(WritingStatus);
		WritingStatus->hide();
		// [[BPR-1941]]. A running Draft Tour says what the agent is doing and
		// for how long, with the Agent tab's live line: since [[BPR-2509]]
		// in its own row under the control (`DraftProgressRow`).
		layout->addWidget(Notices);

		// The section stack: the brief's fields, the stop, the local preview.
		// Its tabs are never shown (RFC-BPR-0085 principle 1): the route and
		// the outline choose its page.
		Roadmap = new QTabWidget{ this };
		Roadmap->setObjectName(QStringLiteral("tourRoadmap"));
		Roadmap->setAccessibleName(tr("Review tour sections"));
		Roadmap->tabBar()->hide();
		Roadmap->setDocumentMode(true);
		// Nothing shows the stack itself: the route and the tour's tab draw
		// the stops, and what GitHub will show takes the preview.
		Roadmap->hide();

		// [[BPR-2274]]. A tour is its stops: the route is the tab's one body,
		// with no steps before it.
		Brief = new QWidget{ this };
		Brief->setObjectName(QStringLiteral("tourStops"));
		auto* const briefCol = new QVBoxLayout{ Brief };
		briefCol->setContentsMargins(0, 0, 0, 0);
		briefCol->setSpacing(4);
		StopsSlot        = new QWidget{ Brief };
		auto* const body = new QVBoxLayout{ StopsSlot };
		// [[BPR-2278]]. The route starts at the drawer's left content edge,
		// where Draft Tour starts: no indent is left from the Problem and
		// Solution it once sat under.
		body->setContentsMargins(0, 0, 0, 8);
		body->setSpacing(6);
		briefCol->addWidget(StopsSlot);
		build_stops();
		Preview = new markdown_body_view{ Roadmap };
		Preview->setObjectName(QStringLiteral("tourPreview"));
		auto* previewPage   = new QWidget{ Roadmap };
		auto* previewLayout = new QVBoxLayout{ previewPage };
		previewLayout->setContentsMargins(0, 0, 0, 0);
		previewLayout->addWidget(paragraph(tr("Local preview. Nothing is sent. GitHub may draw HTML and disclosures differently; the Markdown is the source."), previewPage));
		previewLayout->addWidget(Preview, 1);
		Roadmap->addTab(previewPage, tr("Preview"));
		connect(Roadmap, &QTabWidget::currentChanged, this, [this](const int /*aIndex*/) {
			if (WritingCancel) {
				WritingCancel();
			}
			refresh_preview();
		});

		// On GitHub: what publishing sends, and the controls that send it.
		// RFC-BPR-0133: a section of the tour's tab, under its head card,
		// that Publish… opens and its own Close closes.
		PublicationPanel = new document_card{ this };
		PublicationPanel->setObjectName(QStringLiteral("tourPublicationPanel"));
		PublicationPanel->setAccessibleName(tr("What GitHub will show"));
		auto* const publication = new QVBoxLayout{ PublicationPanel };
		publication->setContentsMargins(14, 12, 14, 12);
		publication->setSpacing(8);
		auto* const onGithubRow = new QHBoxLayout{ };
		onGithubRow->setSpacing(6);
		auto* const onGithub = new QLabel{ tr("On GitHub"), PublicationPanel };
		auto        heading  = onGithub->font();
		heading.setWeight(QFont::DemiBold);
		onGithub->setFont(heading);
		onGithubRow->addWidget(onGithub, 1);
		auto* const closePublication = new quiet_tool_button{ PublicationPanel };
		closePublication->set_tinted(true);
		closePublication->setObjectName(QStringLiteral("tourPublicationClose"));
		closePublication->setIcon(drawer_icon(drawer_glyph::close, palette()));
		closePublication->setIconSize(QSize{ 14, 14 });
		closePublication->setToolButtonStyle(Qt::ToolButtonIconOnly);
		closePublication->setAutoRaise(true);
		closePublication->setAccessibleName(tr("Close what GitHub will show"));
		closePublication->setToolTip(tr("Close what GitHub will show. Publish… opens it again."));
		connect(closePublication, &QToolButton::clicked, this, [this] { show_publication(false); });
		onGithubRow->addWidget(closePublication, 0, Qt::AlignTop);
		publication->addLayout(onGithubRow);
		// [[BPR-1992]]. A refusal or failure first, in the error role; then
		// the form the plan chose, with the stops that forced it; then the
		// steps, which advance as GitHub confirms each.
		Banner = new tour_publication_banner_view{ PublicationPanel };
		Banner->set_dispatch([this](const application::tour_publication_remedy aRemedy, const core::tour_stop_id aStop) { follow_remedy(aRemedy, aStop); });
		publication->addWidget(Banner);
		FormSentence = paragraph({ }, PublicationPanel);
		FormSentence->setObjectName(QStringLiteral("tourPublicationForm"));
		FormSentence->hide();
		publication->addWidget(FormSentence);
		KeepOneReview = new quiet_push_button{ tr("Keep it to one review instead"), PublicationPanel };
		KeepOneReview->setObjectName(QStringLiteral("tourKeepOneReview"));
		KeepOneReview->setToolTip(tr("Lists the stops to move onto lines this diff shows. Nothing changes until you move them."));
		KeepOneReview->setCheckable(true);
		KeepOneReview->hide();
		publication->addWidget(KeepOneReview, 0, Qt::AlignLeft);
		KeepOneReviewList = new QLabel{ PublicationPanel };
		KeepOneReviewList->setObjectName(QStringLiteral("tourKeepOneReviewList"));
		KeepOneReviewList->setWordWrap(true);
		KeepOneReviewList->setTextFormat(Qt::RichText);
		KeepOneReviewList->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
		KeepOneReviewList->hide();
		connect(KeepOneReviewList, &QLabel::linkActivated, this, [this](const QString& aLink) {
			go_to_stop(core::tour_stop_id{ aLink.toULongLong() });
		});
		// Keep it to one review instead shows the stops to move and the moves
		// each one has (Re-pin, Move to nearest change); nothing changes until
		// the author uses one.
		connect(KeepOneReview, &QPushButton::toggled, this, [this](const bool aShown) {
			KeepOneReviewList->setVisible(aShown);
			RepairList->setVisible(!ShownRepairs.empty() && (ShownPublication.Markdown.empty() || aShown));
		});
		publication->addWidget(KeepOneReviewList);
		StepCount = paragraph({ }, PublicationPanel);
		StepCount->setObjectName(QStringLiteral("tourPublicationStepCount"));
		StepCount->hide();
		publication->addWidget(StepCount);
		StepList = new tour_step_list{ PublicationPanel };
		StepList->hide();
		publication->addWidget(StepList);
		PublicationPreview = new markdown_body_view{ PublicationPanel };
		PublicationPreview->setObjectName(QStringLiteral("tourPublicationPreview"));
		PublicationPreview->setAccessibleName(tr("Captured publication plan"));
		PublicationPreview->setMinimumHeight(160);
		publication->addWidget(PublicationPreview, 1);
		// [[BPR-1782]]. A publication under way, or one that did not finish, is
		// said in Compose review's waiting panel: the mark, a plain title, what
		// is being sent, and what is safe. Resume and Check status stay below.
		PublicationWorking = new waiting_frame{ PublicationPanel };
		PublicationWorking->setObjectName(QStringLiteral("tourPublicationWorking"));
		{
			auto* const row = new QHBoxLayout{ PublicationWorking };
			row->setContentsMargins(15, 12, 14, 13);
			row->setSpacing(10);
			WorkingMark = new QLabel{ PublicationWorking };
			WorkingMark->setObjectName(QStringLiteral("tourPublicationWorkingMark"));
			WorkingMark->setFixedSize(18, 18);
			WorkingMark->setAccessibleName(tr("Status unknown"));
			row->addWidget(WorkingMark, 0, Qt::AlignTop);
			auto* const text = new QVBoxLayout;
			text->setContentsMargins(0, 0, 0, 0);
			text->setSpacing(4);
			const auto words = [this](const QString& aName) {
				auto* const label = new QLabel{ PublicationWorking };
				label->setObjectName(aName);
				label->setTextFormat(Qt::PlainText);
				label->setWordWrap(true);
				label->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
				label->setMinimumWidth(0);
				label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
				return label;
			};
			WorkingTitle = words(QStringLiteral("tourPublicationWorkingTitle"));
			WorkingTitle->setTextInteractionFlags(Qt::NoTextInteraction);
			auto titleFont = WorkingTitle->font();
			titleFont.setWeight(QFont::DemiBold);
			titleFont.setPointSizeF(titleFont.pointSizeF() * 1.08);
			WorkingTitle->setFont(titleFont);
			text->addWidget(WorkingTitle);
			WorkingStages = words(QStringLiteral("tourPublicationWorkingStages"));
			text->addWidget(WorkingStages);
			WorkingStatus = words(QStringLiteral("tourPublicationWorkingStatus"));
			text->addWidget(WorkingStatus);
			row->addLayout(text, 1);
		}
		PublicationWorking->hide();
		publication->addWidget(PublicationWorking);
		PublicationStatus = paragraph({ }, PublicationPanel);
		PublicationStatus->setObjectName(QStringLiteral("tourPublicationStatus"));
		PublicationStatus->setForegroundRole(QPalette::PlaceholderText);
		publication->addWidget(PublicationStatus);
		PublicationLink = paragraph({ }, PublicationPanel);
		PublicationLink->setObjectName(QStringLiteral("tourPublicationLink"));
		PublicationLink->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
		PublicationLink->setAccessibleName(tr("Where GitHub shows the tour"));
		PublicationLink->hide();
		publication->addWidget(PublicationLink);
		restyle_working();
		auto* const repairScroll = new QScrollArea{ PublicationPanel };
		repairScroll->setWidgetResizable(true);
		repairScroll->setFrameShape(QFrame::NoFrame);
		repairScroll->setMaximumHeight(250);
		RepairList = repairScroll;
		RepairList->setObjectName(QStringLiteral("tourDestinationRepairs"));
		auto* const repairContents = new QWidget{ repairScroll };
		repairScroll->setWidget(repairContents);
		auto* const repairRows = new QVBoxLayout{ repairContents };
		repairRows->setContentsMargins(0, 0, 0, 0);
		// [[BPR-1992]]. Under Keep it to one review instead, the moves for each stop.
		publication->insertWidget(publication->indexOf(KeepOneReviewList) + 1, RepairList);
		RepairPreview = new QWidget{ PublicationPanel };
		RepairPreview->setObjectName(QStringLiteral("tourRepairPreview"));
		auto* const repairPreviewLayout = new QVBoxLayout{ RepairPreview };
		repairPreviewLayout->setContentsMargins(0, 0, 0, 0);
		RepairRange = paragraph({ }, RepairPreview);
		repairPreviewLayout->addWidget(RepairRange);
		RepairText = new QPlainTextEdit{ RepairPreview };
		RepairText->setObjectName(QStringLiteral("tourRepairSourceText"));
		RepairText->setAccessibleName(tr("Source at the proposed destination"));
		RepairText->setReadOnly(true);
		RepairText->setMaximumHeight(150);
		repairPreviewLayout->addWidget(RepairText);
		auto* const repairButtons = new QHBoxLayout;
		ApplyRepair               = new QPushButton{ tr("Apply destination"), RepairPreview };
		ApplyRepair->setObjectName(QStringLiteral("tourApplyRepair"));
		connect(ApplyRepair, &QPushButton::clicked, this, [this] {
			if (Shown.Draft && Shown.Draft->Revision == PreviewRepairRevision && RepairDispatch) {
				RepairDispatch(PreviewRepairStop, tour_repair_action::apply_relocation);
			}
		});
		repairButtons->addWidget(ApplyRepair);
		auto* const cancelRepair = new quiet_push_button{ tr("Cancel"), RepairPreview };
		connect(cancelRepair, &QPushButton::clicked, RepairPreview, &QWidget::hide);
		repairButtons->addWidget(cancelRepair);
		repairButtons->addStretch(1);
		repairPreviewLayout->addLayout(repairButtons);
		RepairPreview->hide();
		publication->insertWidget(publication->indexOf(RepairList) + 1, RepairPreview);
		// Rows that wrap: in a narrow tab each button keeps its words on a
		// row of its own rather than being squeezed.
		auto* const sendRow = new detail::wrapping_row{ nullptr, 6, 6 };
		const auto  button  = [&](const QString& aLabel, const QString& aName, tour_editor_action aAction) {
			QPushButton* value = aAction == tour_editor_action::preview_publication
				? static_cast<QPushButton*>(new quiet_push_button{ aLabel, PublicationPanel })
				: new QPushButton{ aLabel, PublicationPanel };
			value->setObjectName(aName);
			connect(value, &QPushButton::clicked, this, [this, aAction] { trigger(aAction); });
			sendRow->addWidget(value);
			return value;
		};
		PreparePublication = button(tr("Preview"), QStringLiteral("tourPreparePublication"), tour_editor_action::preview_publication);
		PublishTour        = button(tr("Publish tour"), QStringLiteral("tourPublish"), tour_editor_action::publish_publication);
		PublishTour->setDefault(true);
		// [[BPR-2676]]. When a stop keeps the tour from being published the
		// status line names it, and this goes to it.
		PublicationJump = new quiet_push_button{ QString{ }, PublicationPanel };
		PublicationJump->setObjectName(QStringLiteral("tourPublicationJump"));
		PublicationJump->hide();
		connect(PublicationJump, &QPushButton::clicked, this, [this] {
			if (Blockers.First.value() == 0U) {
				return;
			}
			go_to_stop(Blockers.First);
			if (Outline->currentItem() != nullptr) {
				Outline->scrollToItem(Outline->currentItem());
			}
		});
		sendRow->addWidget(PublicationJump);
		publication->addLayout(sendRow);
		auto* const recoverRow = new detail::wrapping_row{ nullptr, 6, 6 };
		const auto  recover    = [&](const QString& aLabel, const QString& aName, tour_editor_action aAction) {
			QPushButton* value = aAction == tour_editor_action::resume_publication ? new QPushButton{ aLabel, PublicationPanel } : static_cast<QPushButton*>(new quiet_push_button{ aLabel, PublicationPanel });
			value->setObjectName(aName);
			value->setFlat(true);
			connect(value, &QPushButton::clicked, this, [this, aAction] { trigger(aAction); });
			recoverRow->addWidget(value);
			return value;
		};
		ResumeTour    = recover(tr("Resume"), QStringLiteral("tourResume"), tour_editor_action::resume_publication);
		ReconcileTour = recover(tr("Check status"), QStringLiteral("tourReconcile"), tour_editor_action::reconcile_publication);
		StopTour      = recover(tr("Stop"), QStringLiteral("tourStop"), tour_editor_action::stop_publication);
		ResumeTour->setToolTip(tr("Resume captured publication"));
		ReconcileTour->setToolTip(tr("Check publication status"));
		StopTour->setToolTip(tr("Stop publication"));
		publication->addLayout(recoverRow);
		present_publication({ });

		// The foot: the private draft's save state. [[BPR-1991]]: Publish… is
		// the head's; the bottom Preview and publish is gone.
		Foot = new QWidget{ this };
		Foot->setObjectName(QStringLiteral("tourFoot"));
		auto* const footRow = new QHBoxLayout{ Foot };
		footRow->setContentsMargins(10, 6, 10, 8);
		footRow->setSpacing(6);
		Status = new QLabel{ tr("Open a pull request with an accepted account to prepare a private tour."), Foot };
		Status->setObjectName(QStringLiteral("tourSaveStatus"));
		Status->setWordWrap(true);
		Status->setTextFormat(Qt::PlainText);
		Status->setForegroundRole(QPalette::PlaceholderText);
		Status->setAccessibleName(tr("Tour save status"));
		footRow->addWidget(Status, 1);
		FootState = Status;

		// The route: the brief, then the stops, in the drawer.
		RouteColumn = new QWidget{ this };
		RouteColumn->setObjectName(QStringLiteral("tourRoute"));
		auto* const routeLayout = new QVBoxLayout{ RouteColumn };
		routeLayout->setContentsMargins(10, 8, 10, 6);
		routeLayout->setSpacing(10);
		layout->addWidget(RouteColumn, 1);
		// The stops, placed once: the same column in the drawer and in the
		// tour's tab, as tall as its stops, scrolled by the area round it.
		routeLayout->addWidget(Brief);
		routeLayout->addStretch(1);
		StopsSlot->layout()->addWidget(ProposedOrder);
		StopsSlot->layout()->addWidget(Outline);
		StopsSlot->layout()->addWidget(ProposedStops);
		StopsSlot->layout()->addWidget(OutlineTools);
		Outline->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		Outline->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		Outline->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);

		PublicationPanel->hide();
		layout->insertWidget(layout->indexOf(RouteColumn), PublicationPanel);
		bands->addWidget(Foot);
		restyle_agent_features();
		refresh_agent_features();

		for (auto* widget : findChildren<QWidget*>()) {
			widget->installEventFilter(this);
			// [[BPR-1925]] v002. The stop's text has its quiet box instead.
			if (widget == Body || Body->isAncestorOf(widget)) {
				continue;
			}
			widget->setAttribute(Qt::WA_MacShowFocusRect);
			if (widget->focusPolicy() & Qt::TabFocus) {
				// Inside the control's bounds, including scroll viewports: some
				// native styles omit button focus when full keyboard access is off.
				new keyboard_focus_ring{ *widget, QStringLiteral("tourKeyboardFocus") };
			}
		}
		// The editor is the document until a window stands it in a drawer.
		Mode = tour_editor_mode::route;
		set_mode(tour_editor_mode::document);
		present({ });
	}
	void review_tour_editor::set_repair_dispatch(std::function<void(core::tour_stop_id, tour_repair_action)> aDispatch)
	{
		RepairDispatch = std::move(aDispatch);
	}
	void review_tour_editor::present_repair_preview(const core::tour_stop_id aStop, const core::tour_source_range& aRange, const std::string_view aText, const std::uint64_t aRevision)
	{
		if (!Shown.Draft || Shown.Draft->Revision != aRevision || aText.empty()) {
			return;
		}
		PreviewRepairStop     = aStop;
		PreviewRepairRevision = aRevision;
		RepairRange->setText(tr("Move to %1, lines %2–%3. The explanation is kept. Undo restores the previous destination.")
								 .arg(QString::fromStdString(aRange.Path))
								 .arg(aRange.First.Line + 1U)
								 .arg(aRange.Last.Line + 1U));
		RepairText->setPlainText(QString::fromUtf8(aText.data(), static_cast<qsizetype>(aText.size())));
		RepairPreview->show();
		ApplyRepair->setFocus();
		reveal_focus(RepairPreview);
	}
	void review_tour_editor::present_publication(const application::tour_publication_presentation& aProjection)
	{
		if (ShownRepairs != aProjection.Repairs) {
			ShownRepairs               = aProjection.Repairs;
			auto* const repairContents = static_cast<QScrollArea*>(RepairList)->widget();
			while (auto* item = repairContents->layout()->takeAt(0)) {
				if (item->widget()) {
					item->widget()->hide();
					item->widget()->deleteLater();
				}
				delete item;
			}
			for (const auto& repair : ShownRepairs) {
				auto* const group        = new QWidget{ repairContents };
				auto* const repairLayout = new QVBoxLayout{ group };
				repairLayout->setContentsMargins(0, 0, 0, 8);
				auto reason   = QString{ };
				using problem = core::tour_destination_problem;
				switch (repair.Problem) {
				case problem::historical_exact:       reason = tr("Earlier head; these lines are byte-identical at the current head."); break;
				case problem::historical_changed:     reason = tr("Earlier head; the source changed. Inspect and choose a destination yourself."); break;
				case problem::historical_ambiguous:   reason = tr("Earlier head; the source mapping is ambiguous. Inspect and choose a destination yourself."); break;
				case problem::historical_missing:     reason = tr("Earlier head; the source range is missing at the current head."); break;
				case problem::historical_unavailable: reason = tr("Earlier head; an exact mapping inside a current diff hunk is unavailable. Keep this source or choose current lines."); break;
				case problem::off_hunk:               reason = tr("Outside the current diff hunks, including their context lines. A pending off-hunk or file comment is not qualified for this destination."); break;
				case problem::unchanged_file:         reason = tr("This file has no current diff destination. Choose a changed range or explicitly use compatibility comments."); break;
				case problem::incompatible_body:      reason = tr("This explanation requires a line comment. Choose a current diff range."); break;
				case problem::source_unavailable:     reason = tr("The exact source is unavailable. Inspect or choose an available destination."); break;
				case problem::operation_unavailable:  reason = tr("A pending comment is not qualified for this destination. Keep preparing locally or use a qualified connection."); break;
				case problem::none:                   break;
				}
				const auto  title = tr("Stop %1 “%2”").arg(repair.Number).arg(QString::fromStdString(repair.Title));
				auto* const label = paragraph({ }, group);
				label->setObjectName(QStringLiteral("tourRepairReason%1").arg(repair.Stop.value()));
				label->setTextFormat(Qt::RichText);
				label->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
				label->setText(QStringLiteral("<a href=\"stop\">%1</a><br/>%2").arg(title.toHtmlEscaped(), reason.toHtmlEscaped()));
				label->setAccessibleName(title + QStringLiteral(". ") + reason);
				connect(label, &QLabel::linkActivated, this, [this, stop = repair.Stop] {
					go_to_stop(stop);
					if (Outline->currentItem()) {
						Outline->scrollToItem(Outline->currentItem());
					}
					reveal_focus(Title);
				});
				repairLayout->addWidget(label);
				auto* const actions   = new QHBoxLayout;
				const auto  addRepair = [&](const QString& aLabel, const QString& aName, tour_repair_action aAction) {
					auto* const control = new quiet_push_button{ aLabel, group };
					control->setObjectName(aName + QString::number(repair.Stop.value()));
					control->setAccessibleName(aLabel + QStringLiteral(" — ") + title);
					connect(control, &QPushButton::clicked, this, [this, stop = repair.Stop, aAction] { if (RepairDispatch) { RepairDispatch(stop, aAction); } });
					actions->addWidget(control);
				};
				if (repair.Repin) {
					addRepair(tr("Re-pin to current head"), QStringLiteral("tourRepin"), tour_repair_action::repin);
				}
				if (repair.Relocation) {
					addRepair(tr("Move to nearest change…"), QStringLiteral("tourRelocate"), tour_repair_action::preview_relocation);
				}
				if (repair.FileComment) {
					addRepair(tr("Publish as file comment"), QStringLiteral("tourFileComment"), tour_repair_action::file_comment);
					repairLayout->addWidget(paragraph(tr("A standalone file comment is a separate visible write. Preview a mixed tour to keep the other stops in one review."), group));
				}
				actions->addStretch(1);
				repairLayout->addLayout(actions);
				repairContents->layout()->addWidget(group);
			}
		}
		RepairList->setVisible(!ShownRepairs.empty() && (aProjection.Markdown.empty() || (KeepOneReview->isChecked() && !aProjection.KeepOneReview.empty())));
		if (!Shown.Draft || Shown.Draft->Revision != PreviewRepairRevision || aProjection.Stop) {
			RepairPreview->hide();
		}
		using phase       = application::tour_publication_phase;
		const auto status = QString::fromStdString(aProjection.Status);
		PublicationPreview->set_body(aProjection.Markdown, "tour-publication");
		// [[BPR-1593]]. What a prepared publication sends; until then the
		// tour's own preview shows what GitHub will show.
		PublicationPreview->setVisible(!aProjection.Markdown.empty());
		if (Preview->parentWidget() == PublicationPanel) {
			Preview->setVisible(aProjection.Markdown.empty());
		}
		// [[BPR-1782]]. As Compose review waits for GitHub: the panel says it,
		// the status line steps aside, and nothing that would change what is
		// being sent can be used meanwhile. Stop stays.
		// [[BPR-2680]]. While the account's unsent review is submitted or
		// discarded the panel waits the same way, under the core's words, and
		// the tour's own steps wait below it.
		const auto clearing   = aProjection.Phase == phase::clearing;
		const auto publishing = aProjection.Phase == phase::publishing || clearing;
		// [[BPR-1992]]. A refusal or failure is the banner, never the status
		// line; while it runs, the waiting panel says so and the checklist
		// advances step by step.
		Banner->present(aProjection.Banner);
		const auto banner = aProjection.Banner.has_value();
		// [[BPR-2680]]. A banner that has just arrived asks for a decision:
		// it is brought into view, since Publish stands at the section's foot
		// and the banner at its head, which a tall preview puts a screen apart.
		if (banner && PublicationOpen && Mode == tour_editor_mode::document && (!ShownPublication.Banner || ShownPublication.Banner->Title != aProjection.Banner->Title)) {
			QMetaObject::invokeMethod(
				this,
				[this] {
					if (Banner->isVisibleTo(this)) {
						if (auto* const page = RouteScroll->widget(); page != nullptr && page->layout() != nullptr) {
							page->layout()->activate();
						}
						RouteScroll->ensureWidgetVisible(Banner, 0, 24);
					}
				},
				Qt::QueuedConnection);
		}
		// A question about a banner that changed or went is no longer the
		// one to answer.
		if (DiscardPendingQuestion != nullptr && DiscardPendingQuestion->isVisible() && (!aProjection.Banner || aProjection.Banner->Discard != DiscardPendingAsked)) {
			DiscardPendingQuestion->reject();
		}
		WorkingTitle->setText(clearing && !aProjection.Working.empty() ? QString::fromStdString(aProjection.Working) : tr("Publishing the tour to GitHub\u2026"));
		WorkingStages->hide();
		WorkingStatus->setText(status);
		PublicationWorking->setVisible(publishing);
		PublicationWorking->setAccessibleName(WorkingTitle->text());
		PublicationWorking->setAccessibleDescription(WorkingStatus->text());
		PublicationStatus->setText(status);
		PublicationStatus->setVisible(!publishing && !banner && !status.isEmpty());
		FormSentence->setText(QString::fromStdString(aProjection.Form));
		FormSentence->setVisible(!aProjection.Form.empty() && !publishing);
		auto keep = QStringList{ };
		for (const auto& [stop, title] : aProjection.KeepOneReview) {
			keep.push_back(QStringLiteral("<a href=\"%1\">%2</a>").arg(stop.value()).arg(QString::fromStdString(title).toHtmlEscaped()));
		}
		KeepOneReviewList->setText(keep.isEmpty() ? QString{ } : tr("To keep one review, move these stops onto lines this diff shows, then preview again:") + QStringLiteral("<br/>") + keep.join(QStringLiteral("<br/>")));
		KeepOneReview->setVisible(!keep.isEmpty() && !publishing);
		if (keep.isEmpty() || publishing) {
			KeepOneReview->setChecked(false);
		}
		KeepOneReviewList->setVisible(KeepOneReview->isVisibleTo(PublicationPanel) && KeepOneReview->isChecked());
		const auto counted = aProjection.Total > 0U && !clearing && (publishing || aProjection.Phase == phase::stopped);
		StepCount->setText(counted ? tr("Step %1 of %2").arg(aProjection.Step).arg(aProjection.Total) : QString{ });
		StepCount->setVisible(counted);
		StepList->present(aProjection.Steps);
		StepList->setVisible(!aProjection.Steps.empty());
		ShownPublication = aProjection;
		HeadProgress     = aProjection.Phase == phase::publishing ? core::tour_head_progress{ core::tour_publication_progress::publishing, aProjection.Step, aProjection.Total }
			: aProjection.Phase == phase::stopped                 ? core::tour_head_progress{ core::tour_publication_progress::stopped, aProjection.Step, aProjection.Total }
																  : core::tour_head_progress{ };
		refresh_foot();
		const auto link = QString::fromStdString(aProjection.Link);
		PublicationLink->setText(link.isEmpty() ? QString{ } : tr("On GitHub: %1").arg(link));
		PublicationLink->setVisible(aProjection.Phase == phase::published && !link.isEmpty());
		// [[BPR-2676]]. The button says what it sends: a published tour's
		// is an update.
		const auto update = Shown.Draft && Shown.Draft->Remote.has_value();
		PublishTour->setText(publishing && !clearing ? tr("Publishing\u2026") : aProjection.Phase == phase::published ? tr("Published")
								 : update                                                                             ? tr("Publish update")
																													  : tr("Publish tour"));
		PublishTour->setEnabled(aProjection.Publish && !publishing);
		PublishTour->setToolTip(aProjection.Publish || publishing || Blockers.Summary.empty() ? QString{ } : QString::fromStdString(Blockers.Summary));
		PreparePublication->setEnabled(!publishing);
		// Resume, Check status and Stop are offered when they can be used:
		// three greyed words under Publish said nothing.
		ResumeTour->setEnabled(aProjection.Resume);
		ResumeTour->setVisible(aProjection.Resume);
		ReconcileTour->setEnabled(aProjection.Reconcile);
		ReconcileTour->setVisible(aProjection.Reconcile);
		StopTour->setEnabled(aProjection.Stop);
		StopTour->setVisible(aProjection.Stop);
	}
	void review_tour_editor::restyle_working()
	{
		const auto attention = waiting_attention_colour(palette());
		static_cast<waiting_frame*>(PublicationWorking)->set_attention(attention);
		WorkingMark->setPixmap(waiting_mark(attention, devicePixelRatioF()));
		auto quiet = WorkingStatus->palette();
		quiet.setColor(QPalette::WindowText, waiting_quiet_text(palette(), attention));
		WorkingStatus->setPalette(quiet);
	}

	void review_tour_editor::set_dispatch(std::function<void(core::tour_command)> aDispatch, std::function<void(tour_editor_action)> aAction)
	{
		Dispatch = std::move(aDispatch);
		Action   = std::move(aAction);
	}
	auto review_tour_editor::import_choice() const -> std::size_t { return static_cast<std::size_t>(Imports->currentIndex()); }
	void review_tour_editor::edit(core::tour_command_kind aKind, const std::string& aText)
	{
		if (Applying || !Shown.Draft || !Dispatch) {
			return;
		}
		EditingKind = aKind;
		Dispatch({ .Draft = Shown.Draft->Id, .Owner = Shown.Draft->Owner, .ExpectedRevision = Shown.Draft->Revision, .Kind = aKind, .Text = aText });
	}
	void review_tour_editor::set_presented_observer(std::function<void()> aObserver)
	{
		PresentedObserver = std::move(aObserver);
	}

	void review_tour_editor::go_to_stop(const core::tour_stop_id aStop)
	{
		show_stops();
		if (!Shown.Draft) {
			return;
		}
		const auto found = std::ranges::find(Shown.Draft->Stops, aStop, &core::tour_stop::Id);
		if (found == Shown.Draft->Stops.end()) {
			return;
		}
		const auto row = static_cast<int>(found - Shown.Draft->Stops.begin());
		if (Outline->currentRow() != row) {
			Outline->setCurrentRow(row, QItemSelectionModel::ClearAndSelect);
			return;
		}
		Selected = aStop;
		place_stop_card();
		arrive_at_stop();
	}

	void review_tour_editor::present(const application::tour_presentation& aProjection)
	{
		// [[BPR-1781]]. Whatever path the presentation leaves by, a summary
		// elsewhere hears of it.
		struct presented
		{
			const std::function<void()>& Observer;
			~presented()
			{
				if (Observer) {
					Observer();
				}
			}
		} const notify{ PresentedObserver };
		// [[BPR-1914]] v003. The side chats name and quote the tour as it is.
		if (SideChat != nullptr) {
			SideChat->set_draft(aProjection.Draft);
		}
		Applying         = true;
		SelectionChanged = false;
		const bool same  = Shown.Draft && aProjection.Draft && Shown.Draft->Owner == aProjection.Draft->Owner && Shown.Draft->Id == aProjection.Draft->Id;
		if (!same) {
			Selected = { };
		}
		if (aProjection.SelectionRevision != Shown.SelectionRevision || aProjection.Selected != Shown.Selected) {
			Selected         = aProjection.Selected;
			SelectionChanged = true;
		}
		if (Shown.ImportChoices != aProjection.ImportChoices || Shown.ImportEntities != aProjection.ImportEntities) {
			const auto block = QSignalBlocker{ Imports };
			Imports->clear();
			for (std::size_t index = 0U; index < aProjection.ImportChoices.size(); ++index) {
				// [[BPR-2676]]. Named in words; GitHub's identity rides as data.
				Imports->addItem(QString::fromStdString(aProjection.ImportChoices[index]), index < aProjection.ImportEntities.size() ? QVariant{ QString::fromStdString(aProjection.ImportEntities[index]) } : QVariant{ });
			}
			// Multiple plausible roots require an explicit choice, even when a link is preferred.
			Imports->setCurrentIndex(Imports->count() == 1 ? 0 : -1);
		}
		Imports->setVisible(!aProjection.ImportChoices.empty());
		Import->setVisible(!aProjection.ImportChoices.empty());
		Shown               = aProjection;
		const bool editable = Shown.Draft && !Shown.Loading && !Shown.Draft->ReadOnly;
		const bool bounded  = same && Shown.Refusal == core::tour_refusal::bounds;
		Title->setReadOnly(!editable || (bounded && EditingKind != core::tour_command_kind::edit_stop));
		Body->setReadOnly(!editable || (bounded && EditingKind != core::tour_command_kind::edit_stop));
		auto status = tr("Open a pull request with an accepted account to prepare a private tour.");
		if (Shown.Loading) {
			status = tr("Loading private tour…");
		} else if (Shown.Refusal != core::tour_refusal::none) {
			status = Shown.Refusal == core::tour_refusal::bounds ? tr("This edit exceeds the local tour limit. Your editor text is retained but has not been saved.") : Shown.Refusal == core::tour_refusal::incomplete ? tr("Add a title, explanation and available source before marking this stop Ready. Incomplete text is saved locally.")
																																																						: tr("This edit was refused because its draft or source changed. Your text is retained.");
		} else if (Shown.Conflict) {
			status = tr("Another window saved this draft. Your edits are retained above; the saved copy is below. Choose which copy to keep.");
		} else if (Shown.Failure) {
			status = tr("Local save unavailable. Your edits remain in this window and are not yet durable. Retry the save.");
		} else if (Shown.Draft) {
			status = Shown.Saving ? tr("Saving locally…") : Shown.SavedRevision == Shown.Draft->Revision ? tr("Saved locally.")
																										 : tr("Private draft.");
		}
		// Owner on the live build, 2026-11-11: "Things are moving around as I
		// click them" and no stray status text in the panel. The routine save
		// state (saving, saved, a private draft) is not said in the panel;
		// the head says where the tour stands. The foot shows only what needs
		// the reviewer: no pull request, a refusal, a conflict, a failed
		// save, an import's notice. It also no longer said "Nothing
		// published." while the tour was being published.
		const auto routine = Shown.Draft && Shown.Refusal == core::tour_refusal::none && !Shown.Conflict && !Shown.Failure && Shown.Draft->ImportNotice.empty() && Shown.ImportNotice.empty();
		if (Shown.Draft && !Shown.Draft->ImportNotice.empty()) {
			status += " " + QString::fromStdString(Shown.Draft->ImportNotice);
		}
		if (!Shown.ImportNotice.empty()) {
			status += " " + QString::fromStdString(Shown.ImportNotice);
		}
		Status->setText(status);
		Foot->setVisible(!routine && !Shown.Loading);
		if (auto* const veil = pending_veil::find(*this, QStringLiteral("tourPendingVeil")); veil != nullptr) {
			if (Shown.Loading) {
				veil->present(core::pending_activity::loading, false, false,
							  { .Loading = tr("Loading private tour…"), .Done = tr("Private tour loaded.") });
			} else {
				veil->present_ready();
			}
		}
		QString changes = tr("No prior local tour version.");
		if (Shown.Draft && Shown.Draft->HasPriorObservation) {
			changes = tr("Changes at the last differing local website observation:");
			if (Shown.Draft->ObservedChanges.empty()) {
				changes = tr("No website differences recorded locally.");
			}
			for (const auto& change : Shown.Draft->ObservedChanges) {
				const auto kind = change.Kind == core::tour_change_kind::added ? tr("Added") : change.Kind == core::tour_change_kind::removed ? tr("Removed")
					: change.Kind == core::tour_change_kind::reordered                                                                        ? tr("Reordered")
					: change.Kind == core::tour_change_kind::source                                                                           ? tr("Source changed")
																																			  : tr("Text changed");
				changes += "\n" + kind + ": " + QString::fromStdString(change.Title);
			}
		}
		RevisionChanges->setText(changes);
		NextChanged->setEnabled(Shown.Draft && !Shown.Draft->ObservedChanges.empty());
		// [[BPR-1593]]. Said only when the website's tour differs.
		RevisionChanges->setVisible(Shown.Draft && Shown.Draft->HasPriorObservation && !Shown.Draft->ObservedChanges.empty());
		NextChanged->setVisible(Shown.Draft && !Shown.Draft->ObservedChanges.empty());

		Retry->setVisible(Shown.Failure.has_value() && !Shown.Conflict);
		UseSaved->setVisible(static_cast<bool>(Shown.Conflict));
		const bool remoteConflict = Shown.Draft && !Shown.Draft->Conflicts.empty();
		KeepLocalConflict->setVisible(remoteConflict && !Shown.Conflict);
		UseRemoteConflict->setVisible(remoteConflict && !Shown.Conflict);
		Conflict->setVisible(static_cast<bool>(Shown.Conflict) || remoteConflict);
		settle_notices();
		if (remoteConflict && !Shown.Conflict) {
			const auto& conflict = Shown.Draft->Conflicts.front();
			update_text(Conflict, "Website conflict — saved versions\n\nBASELINE\n" + conflict.Baseline + "\n\nMY PROPOSAL\n" + conflict.Local + "\n\nWEBSITE\n" + conflict.Remote);
			Conflict->setAccessibleName(tr("Baseline, my proposal and website versions"));
		}
		if (Shown.Conflict) {
			Conflict->setAccessibleName(tr("Saved copy from another window"));
			auto text = std::string{ };
			for (const auto& stop : Shown.Conflict->Stops) {
				text += (text.empty() ? "### " : "\n\n### ") + stop.Title + "\n" + stop.Body;
			}
			update_text(Conflict, text);
		}
		present_stops(!same);
		refresh_preview();
		place_stop_card();
		refresh_excerpt();
		refresh_foot();
		Applying = false;
	}
	void review_tour_editor::refresh_preview()
	{
		// The local preview is drawn while something shows it: its hidden
		// section, or what GitHub will show in the tour's tab.
		if ((Roadmap->currentIndex() != Roadmap->count() - 1 && !(Mode == tour_editor_mode::document && PublicationOpen)) || !Shown.Draft) {
			return;
		}
		auto body = std::string{ "## Tour stops\n" };
		for (std::size_t i = 0; i < Shown.Draft->Stops.size(); ++i) {
			const auto& stop = Shown.Draft->Stops[i];
			body += "\n### " + std::to_string(i + 1) + " — " + stop.Title + "\n\n" + stop.Body + "\n\n";
			if (stop.Original) {
				body += "Source: " + stop.Original->Path + " · " + (stop.Original->First.Side == core::diff_side::left ? "base" : "head") + " lines " + std::to_string(stop.Original->First.Line + 1U) + "–" + std::to_string(stop.Original->Last.Line + 1U) + "\n\n";
			} else if (!stop.Destination) {
				body += "Source unavailable.\n\n";
			}
			if (stop.Destination && !stop.Original) {
				const auto& source = *stop.Destination;
				body += "Pinned source: " + source.Path + " · " + std::string{ core::canonical_hex(source.Commit).view() } + " · lines " + std::to_string(source.FirstLine + 1U) + "–" + std::to_string(source.LastLine + 1U) + "\n\n";
			}
			const auto plan = std::ranges::find(Shown.Destinations, stop.Id, &application::tour_stop_destination::Stop);
			if (plan != Shown.Destinations.end()) {
				if (!plan->SourceLink.empty()) {
					body += "[Original source](" + plan->SourceLink + ")\n\n";
				}
				if (plan->Plan.IncompatibleBody) {
					body += "Publication requires a native line subject for this suggestion.\n\n";
				} else if (plan->Plan.RequiresCompatibility && !plan->Plan.NeedsQualification) {
					body += "This destination requires an explicit compatibility publication plan. It cannot join one pending review.\n\n";
				}
				if (plan->Plan.NeedsQualification) {
					body += "Preview publication to check the available destination for this source.\n\n";
				}
			}
			for (const auto& related : stop.Related) {
				body += "Related: " + related.Path + " · lines " + std::to_string(related.First.Line + 1U) + "–" + std::to_string(related.Last.Line + 1U) + "\n\n";
			}
		}
		Preview->set_body(std::move(body), std::to_string(Shown.Draft->Revision));
	}
	void review_tour_editor::set_writing_dispatch(std::function<void(core::writing_hook, prose_capture)> aRequest, std::function<void()> aCancel)
	{
		WritingRequest = std::move(aRequest);
		WritingCancel  = std::move(aCancel);
	}
	auto review_tour_editor::writing_editor(core::writing_hook aHook) const -> scoped_prose_editor* { return aHook == core::writing_hook::comment ? Body : nullptr; }
	auto review_tour_editor::writing_visible(core::writing_hook aHook) const -> bool
	{
		if (!isVisible() || !window()->isActiveWindow()) {
			return false;
		}
		// [[BPR-1593]]. A field is offered where it shows: open in the route's
		// brief or its stop, or the tour page's section.
		switch (aHook) {
		case core::writing_hook::comment: return selected_stop() && Body->isVisible() && !Body->viewport()->visibleRegion().isEmpty();
		// [[BPR-2013]]. Suggest an outline left the application; the
		// `bpr tour outline` commands keep the hook.
		case core::writing_hook::outline:
		// [[BPR-1090]] No tour field takes the feedback hook.
		case core::writing_hook::feedback:
		// [[BPR-2051]] The Enhance prompts are instructions, not tour fields.
		case core::writing_hook::enhance_stop:
		case core::writing_hook::enhance_writing:
		case core::writing_hook::suggested_comment: // [[BPR-2059]] Not a tour field either.
		case core::writing_hook::local_description: // RFC-BPR-0110 Nor the local-authoring prompts.
		case core::writing_hook::local_discussion:
		case core::writing_hook::local_commit_message:
		case core::writing_hook::review_latest_upload: // RFC-BPR-0116 Nor the returning questions.
		case core::writing_hook::review_proposed_fix:
		case core::writing_hook::review_explain_file: // RFC-BPR-0117 Nor Explain this file.
		case core::writing_hook::review_suggest_change: // RFC-BPR-0118 Nor Suggest the change.
		case core::writing_hook::local_run_check: // RFC-BPR-0120 Nor a local draft's check.
		case core::writing_hook::writing_style: // [[BPR-2264]] Nor the Writing style Feature.
		case core::writing_hook::review_update_from_target:
		case core::writing_hook::reconcile_move: // RFC-BPR-0096 Nor the reconcile prompt.
		case core::writing_hook::review_check_failure: // RFC-BPR-0119 Nor Why a check failed.
		case core::writing_hook::local_self_review: // RFC-BPR-0115 Nor Self-review.
		case core::writing_hook::local_feedback_evaluate: // RFC-BPR-0123 Nor Evaluate feedback.
		case core::writing_hook::local_feedback_reply: // Nor Draft replies.
		case core::writing_hook::comment_labels: // [[BPR-2270]] Nor the Comment labels Feature.
			return false;
		}
		return false;
	}

	void review_tour_editor::add_writing_button(scoped_prose_editor* aEditor, core::writing_hook aHook, QBoxLayout* aLayout)
	{
		auto* button = new quiet_push_button{ aEditor->parentWidget() };
		button->setObjectName(QStringLiteral("tourStopMagic"));
		button->setFocusPolicy(Qt::TabFocus);
		// [[BPR-1776]]. Raised, as the shared chip: flat it read as a label.
		aLayout->addWidget(button, 0, Qt::AlignLeft);
		// Tab from the words reaches their assistance next, before the
		// stop's own lines the tour's tab shows under them (RFC-BPR-0133).
		QWidget::setTabOrder(aEditor, button);
		// [[BPR-1878]]. RFC-BPR-0043's labels: each says what a click does to
		// this field, and its tooltip says how, and that Undo restores it.
		const auto label = [this, aEditor, aHook, button] {
			const auto whole = tr("Enhance comment");
			// [[BPR-1914]] v004, owner look v003: "can we simplify the enhance
			// buttons to just the '<symbol> Enhance' and leave the tooltips in
			// place." The spark and one word; what it rewrites is in the
			// tooltip, and the longer name still names the request.
			// Owner look, 2026-11-10: the tooltip "much shorter and adapt to
			// the context", in the words of every other Enhance.
			// [[BPR-2014]], owner look 2026-11-11: "We also don't need the
			// \"Enhance\" label if we're using the new enhance icon." The nib
			// alone; its name is the accessible name and the tooltip's.
			button->setProperty("enhanceOnly", false);
			if (aEditor->textCursor().hasSelection()) {
				button->setText({ });
				button->setProperty("enhanceOnly", true);
				button->setProperty("requestName", tr("Enhance selection"));
				button->setToolTip(tr("Enhance the selection. The suggestion waits for you to accept it; only the selection changes."));
			} else if (!core::writing_blank(aEditor->raw())) {
				button->setText({ });
				button->setProperty("enhanceOnly", true);
				button->setProperty("requestName", whole);
				button->setToolTip(tr("Enhance this stop. The suggestion waits for you to accept it."));
			} else {
				button->setText(tr("Generate comment"));
				button->setToolTip(tr("Asks the drafting agent to write this stop's comment from its code. Undo removes it."));
			}
			// [[BPR-1900]]. Its drafting run in the background, stopped here.
			if (RunningHook == aHook) {
				button->setText(tr("Stop drafting"));
				button->setToolTip(tr("Drafting in the background from the repository. Stop it; your text is unchanged."));
			}
			// [[BPR-1881]]. Disabled until the agent is set up, saying why.
			if (AgentReadiness != agent_setup_readiness::ready) {
				button->setToolTip(agent_unavailable_reason());
			}
			button->setAccessibleName(button->text().isEmpty() ? button->property("requestName").toString() : button->text());
		};
		AgentLabels.emplace_back(label);
		// [[BPR-1914]] v003, owner 2026-11-06: "On each part I can pop open a
		// side chat". [[BPR-1925]] v002, owner on v001: "The mockup had the
		// chat button on the right side of each of the sections and I prefer
		// that, I also want the chat button to toggle it open and closed."
		// The part's toggle sits at the right of the open stop's title row. With text
		// selected it opens the chat quoting it; on the open part it closes
		// the column. The editor's own menu offers Open side chat too.
		auto* const chat = new part_chat_toggle{ tr("this stop"), aEditor->parentWidget() };
		chat->setObjectName(QStringLiteral("tourStopChat"));
		if (StopTitleRow != nullptr) {
			StopTitleRow->addWidget(chat, 0, Qt::AlignTop);
		} else {
			aLayout->addWidget(chat, 0, Qt::AlignLeft);
		}
		ChatButtons.push_back(chat);
		const auto selected = [this, aEditor, aHook]() -> QString {
			auto cursor = aEditor->textCursor();
			// A stop is read rendered: what is selected there counts too.
			if (!cursor.hasSelection() && aHook == core::writing_hook::comment && StopReader != nullptr && StopReader->isVisible()) {
				cursor = StopReader->rendered_view()->textCursor();
			}
			return cursor.selectedText().replace(QChar::ParagraphSeparator, QLatin1Char('\n')).replace(QChar::LineSeparator, QLatin1Char('\n'));
		};
		const auto openChat = [this, aHook, selected] { open_side_chat_about(aHook, selected()); };
		// [[BPR-1934]] v002, owner on v001: "I want a suggest prompt for
		// explain selection like agent has for code, but mine for the
		// selected block on the tour." The chat hears what is selected in
		// the part, as it changes, and offers Explain the selected block.
		const auto offer = [this, aHook, selected] {
			if (auto subject = subject_about(aHook, selected())) {
				SideChat->offer_selection(subject->Thread, std::move(subject->Passage));
			}
		};
		connect(aEditor, &QPlainTextEdit::selectionChanged, this, offer);
		if (aHook == core::writing_hook::comment && StopReader != nullptr) {
			connect(StopReader->rendered_view(), &QTextEdit::selectionChanged, this, offer);
		}
		connect(chat, &QToolButton::clicked, this, [this, aHook, selected] { toggle_side_chat_about(aHook, selected()); });
		aEditor->setContextMenuPolicy(Qt::CustomContextMenu);
		connect(aEditor, &QWidget::customContextMenuRequested, this, [aEditor, openChat, selected](const QPoint& aAt) {
			auto* const menu = aEditor->createStandardContextMenu(aAt);
			menu->setAttribute(Qt::WA_DeleteOnClose);
			menu->addSeparator();
			menu->addAction(selected().trimmed().isEmpty() ? QObject::tr("Open side chat about this stop") : QObject::tr("Open side chat about this"), openChat);
			menu->popup(aEditor->viewport()->mapToGlobal(aAt));
		});
		connect(aEditor, &QPlainTextEdit::selectionChanged, this, label);
		connect(aEditor, &QPlainTextEdit::textChanged, this, label);
		connect(button, &QPushButton::clicked, this, [this, aEditor, aHook, button] {
			if (RunningHook == aHook) {
				if (WritingCancel) {
					WritingCancel();
				}
				return;
			}
			// [[BPR-1995]], RFC-BPR-0100 AC05, owner note 8. Enhance runs in
			// the part's own conversation: it opens the part's side chat and
			// sends its update turn in that session, with what the chat
			// established and its read-only tools; a selection is rewritten
			// alone. The result is a proposal in the chat; nothing is written
			// to the tour until the author accepts it. The one-shot writing
			// hooks stay for the `bpr tour` CLI and for an empty field's draft.
			if (!aEditor->isReadOnly() && button->property("enhanceOnly").toBool() && !OneShotWriting) {
				clear_agent_failure(aHook);
				const auto chosen = aEditor->textCursor().selectedText().replace(QChar::ParagraphSeparator, QLatin1Char('\n')).replace(QChar::LineSeparator, QLatin1Char('\n'));
				if (auto subject = subject_about(aHook, chosen)) {
					if (subject->Thread.Kind == core::tour_thread_kind::stop) {
						arrive_at_stop();
					}
					// [[BPR-2138]]. A fresh run; its proposal waits on the part.
					static_cast<void>(SideChat->enhance(subject->Thread, std::move(subject->Passage)));
				}
				return;
			}
			if (!aEditor->isReadOnly() && WritingRequest) {
				// [[BPR-1892]]. Made again: the last failure no longer stands.
				const auto named    = button->property("requestName").toString();
				RequestNames[aHook] = button->property("enhanceOnly").toBool() && !named.isEmpty() ? named : button->text();
				clear_agent_failure(aHook);
				if (auto captured = aEditor->capture()) {
					WritingRequest(aHook, std::move(*captured));
				}
			}
		});
		aEditor->Invalidated = [this, label] {
			label();
			if (WritingCancel) {
				WritingCancel();
			}
		};
		label();
	}
	void review_tour_editor::hideEvent(QHideEvent* aEvent)
	{
		if (WritingCancel) {
			WritingCancel();
		}
		QWidget::hideEvent(aEvent);
	}
	bool review_tour_editor::focusNextPrevChild(bool aNext)
	{
		// Cocoa's text-only keyboard preference can otherwise skip every control
		// on a prose page. This form exposes its full visible keyboard route.
		auto* current = QApplication::focusWidget();
		if (!current) {
			return QWidget::focusNextPrevChild(aNext);
		}
		for (auto* next = aNext ? current->nextInFocusChain() : current->previousInFocusChain(); next != current; next = aNext ? next->nextInFocusChain() : next->previousInFocusChain()) {
			if (next->window() == window() && next->isVisible() && next->isEnabled() && (next->focusPolicy() & Qt::TabFocus) && !next->focusProxy()) {
				next->setFocus(aNext ? Qt::TabFocusReason : Qt::BacktabFocusReason);
				if (QApplication::focusWidget() != current) {
					reveal_focus(next);
					return true;
				}
			}
		}
		return false;
	}
	bool review_tour_editor::eventFilter(QObject* aWatched, QEvent* aEvent)
	{
		if (aEvent->type() == QEvent::Wheel && HeldScroll) {
			HeldScroll.reset();
		}
		// [[BPR-1925]] v002. The route narrows when the chat opens beside the
		// tour: the open stop's card takes the new width, or its actions run
		// past the route's edge.
		if (Outline != nullptr && aWatched == Outline->viewport() && aEvent->type() == QEvent::Resize
			&& static_cast<QResizeEvent*>(aEvent)->size().width() != static_cast<QResizeEvent*>(aEvent)->oldSize().width()) {
			QTimer::singleShot(0, this, [this] { place_stop_card_now(); });
		}
		// A part waiting on the open stop's card changed what it shows: its
		// pencil opened its Markdown source, a taller field than its words.
		// The card takes the height that asks for, or the field is cut at its
		// foot by a card still as tall as the words were.
		if (aEvent->type() == QEvent::LayoutRequest && !CardRefitPending && StopFields != nullptr && aWatched->parent() == StopFields
			&& std::ranges::any_of(StopTextProposals, [aWatched](const auto& aEntry) { return aEntry.second == aWatched; })) {
			CardRefitPending = true;
			QTimer::singleShot(0, this, [this] {
				CardRefitPending = false;
				place_stop_card_now();
			});
		}
		if (aEvent->type() == QEvent::InputMethod) {
			// Preedit text is not committed text: another presentation must wait for it, not flush it.
			if (static_cast<QInputMethodEvent*>(aEvent)->preeditString().isEmpty()) {
				Composing.erase(aWatched);
			} else {
				Composing.insert(aWatched);
			}
		} else if (aEvent->type() == QEvent::FocusOut || aEvent->type() == QEvent::Hide) {
			Composing.erase(aWatched);
		}
		if (aEvent->type() == QEvent::ShortcutOverride || aEvent->type() == QEvent::KeyPress) {
			auto* key = static_cast<QKeyEvent*>(aEvent);
			// [[BPR-1805]], [[BPR-1936]]. As the description editor takes them:
			// Return in the read stop writes it; Command/Control+Return saves
			// and Escape cancels.
			const bool enter     = key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter;
			const bool reading   = StopReader != nullptr && aWatched == StopReader->rendered_view() && enter && key->modifiers() == Qt::NoModifier;
			const bool inStop    = (aWatched == Title || aWatched == Body) && !composing();
			const bool finished  = inStop && enter && (key->modifiers() & ~Qt::KeypadModifier) == Qt::ControlModifier;
			const bool cancelled = inStop && key->key() == Qt::Key_Escape && key->modifiers() == Qt::NoModifier;
			if (reading || finished || cancelled) {
				key->accept();
				if (aEvent->type() == QEvent::KeyPress) {
					if (reading) {
						begin_stop_edit();
					} else if (finished) {
						save_stop_edit();
					} else {
						cancel_stop_edit();
					}
				}
				return true;
			}
			if ((key->key() == Qt::Key_Tab || key->key() == Qt::Key_Backtab) && !(key->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))) {
				key->accept();
				if (aEvent->type() == QEvent::KeyPress) {
					focusNextPrevChild(key->key() == Qt::Key_Tab && !(key->modifiers() & Qt::ShiftModifier));
				}
				return true;
			}
			auto* action = key->matches(QKeySequence::Undo) ? UndoStructure : key->matches(QKeySequence::Redo) ? RedoStructure
																											   : nullptr;
			if (action && action->isEnabled() && Shown.Refusal != core::tour_refusal::bounds) {
				// Structural history is newer than native text history: the host
				// clears it on the next text edit. Otherwise native editing owns Undo.
				key->accept();
				if (aEvent->type() == QEvent::KeyPress) {
					action->trigger();
				}
				return true;
			}
		}
		return QWidget::eventFilter(aWatched, aEvent);
	}
	void review_tour_editor::show_writing_notice(const QString& aText)
	{
		// Owner on the live build, 2026-11-11: no stray status text in the
		// panel. What a writing request did is said once in the window's
		// status line; the label keeps it for accessibility and is not shown.
		WritingStatus->setText(aText);
		if (NoticeDispatch && !aText.isEmpty()) {
			NoticeDispatch(aText);
		}
	}
	void review_tour_editor::set_notice_dispatch(std::function<void(const QString&)> aDispatch) { NoticeDispatch = std::move(aDispatch); }
	void review_tour_editor::settle_notices()
	{
		// The notices band takes room only while one of its parts shows.
		auto any = false;
		for (auto* const part : Notices->findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) {
			any = any || !part->isHidden();
		}
		Notices->setVisible(any);
	}
	auto review_tour_editor::add_failure_notice(const core::writing_hook aHook, QWidget* aParent) -> QWidget*
	{
		auto* const notice    = new failure_notice_card{ aParent };
		FailureNotices[aHook] = notice;
		connect(notice->Open, &QPushButton::clicked, this, [this] { open_failed_run(); });
		return notice;
	}
	void review_tour_editor::show_agent_failure(const core::writing_hook aHook, const QString& aWhy)
	{
		const auto found = FailureNotices.find(aHook);
		if (found == FailureNotices.end()) {
			return;
		}
		const auto  named   = RequestNames.find(aHook);
		const auto  request = named != RequestNames.end() && !named->second.isEmpty() ? named->second : tr("The agent request");
		auto* const notice  = static_cast<failure_notice_card*>(found->second);
		notice->say(request, aWhy);
		restyle_agent_features();
	}
	void review_tour_editor::clear_agent_failure(const core::writing_hook aHook)
	{
		if (const auto found = FailureNotices.find(aHook); found != FailureNotices.end()) {
			found->second->hide();
		}
	}
	void review_tour_editor::set_agent_failure_dispatch(std::function<void()> aDispatch) { AgentFailureDispatch = std::move(aDispatch); }
	void review_tour_editor::set_tour_session_dispatch(std::function<void()> aDraft, std::function<void()> aStop, std::function<void(std::size_t, core::tour_proposal_decision, const QString&)> aDecide, std::function<void(std::size_t)> aRelocate)
	{
		TourAgentPanel->set_relocate_dispatch(std::move(aRelocate));
		TourAgentPanel->set_dispatch(
			[this, draft = std::move(aDraft)] {
				clear_tour_draft_failure();
				if (draft) {
					draft();
				}
			},
			aStop, aDecide);
		TourStop   = std::move(aStop);
		TourDecide = std::move(aDecide);
		wire_side_chat();
	}
	void review_tour_editor::set_tour_ask_dispatch(tour_side_chat::ask_dispatch aAsk)
	{
		TourAsk = std::move(aAsk);
		wire_side_chat();
	}
	void review_tour_editor::set_side_chat_visibility_dispatch(std::function<void(bool)> aVisibility) { SideChat->set_visibility_dispatch(std::move(aVisibility)); }
	void review_tour_editor::wire_side_chat()
	{
		SideChat->set_dispatch(
			[this](const tour_ask& aAsk) {
				if (TourAsk) {
					TourAsk(aAsk);
				}
			},
			TourStop, TourDecide);
	}
	void review_tour_editor::open_side_chat(const core::tour_thread& aThread, std::optional<core::tour_passage> aPassage) { SideChat->open(aThread, std::move(aPassage)); }
	void review_tour_editor::toggle_side_chat(const core::tour_thread& aThread)
	{
		// RFC-BPR-0133. A tour's chats are its writer's, beside the tour's
		// tab; the window brings the tab in front as the chat opens.
		if (!WritingOffered) {
			return;
		}
		// [[BPR-1925]] v002. The open part's toggle closes the column; any
		// other part's opens (or switches to) its chat.
		if (SideChat->discussed() == aThread) {
			SideChat->set_column_open(false);
			mark_side_chat();
			return;
		}
		if (aThread.Kind == core::tour_thread_kind::stop) {
			if (const auto* const stop = selected_stop(); stop == nullptr || stop->Id != aThread.Stop) {
				go_to_stop(aThread.Stop);
			}
			arrive_at_stop();
		}
		SideChat->open(aThread);
		mark_side_chat();
	}
	void review_tour_editor::toggle_side_chat_about(const core::writing_hook aHook, const QString& aSelected)
	{
		auto              thread = core::tour_thread{ .Kind = core::tour_thread_kind::stop };
		const auto* const stop   = selected_stop();
		if (stop == nullptr) {
			mark_side_chat();
			return;
		}
		thread.Stop = stop->Id;
		if (SideChat->discussed() == thread) {
			toggle_side_chat(thread);
			return;
		}
		open_side_chat_about(aHook, aSelected);
		mark_side_chat();
	}
	void review_tour_editor::open_side_chat_about(const core::writing_hook aHook, const QString& aSelected)
	{
		auto subject = subject_about(aHook, aSelected);
		if (!subject || !WritingOffered) {
			return;
		}
		// A stop's chat opens with its lines shown in the code beside it.
		if (subject->Thread.Kind == core::tour_thread_kind::stop) {
			arrive_at_stop();
		}
		SideChat->open(subject->Thread, std::move(subject->Passage));
	}
	auto review_tour_editor::subject_about(const core::writing_hook /*aHook*/, const QString& aSelected) const -> std::optional<side_chat_subject>
	{
		auto              passage = std::optional<core::tour_passage>{ };
		auto              thread  = core::tour_thread{ .Kind = core::tour_thread_kind::stop };
		const auto* const stop    = selected_stop();
		if (stop == nullptr || !Shown.Draft) {
			return std::nullopt;
		}
		thread.Stop = stop->Id;
		if (!aSelected.trimmed().isEmpty()) {
			passage        = core::tour_passage{ };
			passage->Text  = aSelected.toStdString();
			passage->Field = core::tour_passage_field::stop;
			{
				passage->Stop      = static_cast<std::size_t>(stop - Shown.Draft->Stops.data());
				passage->StopTitle = stop->Title;
			}
			if (passage->Text.size() > core::maximum_tour_passage_bytes) {
				auto size = core::maximum_tour_passage_bytes;
				while (size > 0U && (static_cast<unsigned char>(passage->Text[size]) & 0xC0U) == 0x80U) {
					--size;
				}
				passage->Text.resize(size);
			}
		}
		auto subject    = side_chat_subject{ };
		subject.Thread  = thread;
		subject.Passage = std::move(passage);
		return subject;
	}
	void review_tour_editor::mark_part(QWidget* aWidget, std::function<std::optional<core::tour_thread>()> aPart)
	{
		aWidget->installEventFilter(new part_marker{ aWidget, [this, aPart] {
														const auto part = aPart();
														return part.has_value() && SideChat != nullptr && SideChat->discussed() == part;
													} });
		PartMarks.emplace_back(aWidget, std::move(aPart));
	}

	void review_tour_editor::mark_side_chat()
	{
		const auto discussed = SideChat->discussed();
		// The glyph beside each part: its chat's turns, and pressed while
		// that chat is the one beside the tour.
		for (auto* const chat : ChatButtons) {
			auto thread = std::optional<core::tour_thread>{ };
			if (const auto* const stop = selected_stop(); stop != nullptr) {
				thread = core::tour_thread{ .Kind = core::tour_thread_kind::stop, .Stop = stop->Id };
			}
			const auto turns = thread ? SideChat->turns_about(*thread) : 0U;
			static_cast<part_chat_toggle*>(chat)->present(turns, thread.has_value() && discussed == thread);
		}
		// The tour's own toggle, by Draft the tour.
		if (TourAgentPanel != nullptr) {
			if (auto* const tour = dynamic_cast<part_chat_toggle*>(TourAgentPanel->chat_button()); tour != nullptr) {
				tour->present(SideChat->turns_about(core::tour_thread{ }), discussed == core::tour_thread{ });
			}
		}
		// The route: each stop's turns, and the stop under discussion.
		if (Outline != nullptr && Shown.Draft) {
			for (int index = 0; index < Outline->count() && static_cast<std::size_t>(index) < Shown.Draft->Stops.size(); ++index) {
				const auto  thread = core::tour_thread{ .Kind = core::tour_thread_kind::stop, .Stop = Shown.Draft->Stops[static_cast<std::size_t>(index)].Id };
				auto* const item   = Outline->item(index);
				item->setData(chat_role, static_cast<int>(SideChat->turns_about(thread)));
				item->setData(discussed_role, discussed == thread);
				if (auto* const card = Outline->itemWidget(item); card != nullptr && card->objectName() == QStringLiteral("tourStopReadCard")) {
					static_cast<stop_read_card*>(card)->Chat->present(SideChat->turns_about(thread), discussed == thread);
				}
			}
			Outline->viewport()->update();
		}
		for (const auto& [widget, part] : PartMarks) {
			widget->update();
		}
		if (SideChatObserver) {
			SideChatObserver();
		}
	}

	void review_tour_editor::reveal_part(const core::tour_thread& aThread)
	{
		switch (aThread.Kind) {
		case core::tour_thread_kind::tour: return;
		case core::tour_thread_kind::stop:
			show_stops();
			go_to_stop(aThread.Stop);
			// Show in code says where it goes: from the tour's tab too.
			trigger(tour_editor_action::navigate_stop);
			return;
		}
	}
	void review_tour_editor::ask_about_code(const std::optional<core::tour_source_range>& aSelected)
	{
		const auto* const stop = selected_stop();
		if (stop == nullptr || !Shown.Draft || !WritingOffered) {
			return;
		}
		const auto& own   = stop->Mapped ? stop->Mapped : stop->Original;
		const auto  range = aSelected ? aSelected : own;
		auto        code  = core::tour_passage{ .Field = core::tour_passage_field::stop_code, .Stop = static_cast<std::size_t>(stop - Shown.Draft->Stops.data()), .StopTitle = stop->Title };
		if (range) {
			code.Path      = range->Path;
			code.FirstLine = range->First.Line + 1U;
			code.LastLine  = range->Last.Line + 1U;
			if (ExcerptSource) {
				if (const auto excerpt = ExcerptSource(*range)) {
					auto lines = QStringList{ };
					for (std::size_t index = 0U; index < excerpt->Lines.size(); ++index) {
						const auto line = excerpt->First + static_cast<std::uint32_t>(index);
						if (line >= code.FirstLine && line <= code.LastLine) {
							lines << excerpt->Lines[index];
						}
					}
					code.Text = lines.join(QLatin1Char('\n')).toStdString();
				}
			}
		} else if (stop->Destination) {
			code.Path      = stop->Destination->Path;
			code.FirstLine = stop->Destination->FirstLine + 1U;
			code.LastLine  = stop->Destination->LastLine + 1U;
		}
		if (code.Text.find_first_not_of(" \t\r\n") == std::string::npos) {
			code.Text = code.Path.empty() ? std::string{ "This stop's code." } : code.Path + ":" + std::to_string(code.FirstLine) + "-" + std::to_string(code.LastLine);
		}
		if (code.Text.size() > core::maximum_tour_passage_bytes) {
			code.Text.resize(core::maximum_tour_passage_bytes);
			while (!code.Text.empty() && (static_cast<unsigned char>(code.Text.back()) & 0xC0U) == 0x80U) {
				code.Text.pop_back();
			}
		}
		if (!aSelected) {
			arrive_at_stop();
		}
		SideChat->open(core::tour_thread{ .Kind = core::tour_thread_kind::stop, .Stop = stop->Id }, std::move(code));
	}
	void review_tour_editor::request_field_writing(const core::writing_hook aHook)
	{
		auto* const button = aHook == core::writing_hook::comment ? findChild<QPushButton*>(QStringLiteral("tourStopMagic")) : nullptr;
		if (button == nullptr) {
			return;
		}
		OneShotWriting = true;
		button->click();
		OneShotWriting = false;
	}
	auto review_tour_editor::shown_stop_body(const core::tour_stop& aStop) const -> std::string
	{
		return !ReferenceFiles || !ReferenceNavigate ? aStop.Body : tour_markdown_with_references(aStop.Body, ReferenceFiles(), ReferencePermalink);
	}
	auto review_tour_editor::own_lines_permalink(const core::tour_stop& aStop) const -> std::optional<std::string>
	{
		if (!ReferencePermalink) {
			return std::nullopt;
		}
		// The most lines one box shows; a longer stop shows its first.
		constexpr auto    most  = std::uint32_t{ 40U };
		const auto* const range = aStop.Mapping == core::tour_mapping::author_selected && aStop.Mapped ? &*aStop.Mapped : aStop.Original ? &*aStop.Original
			: aStop.Mapped                                                                                                               ? &*aStop.Mapped
																																		 : nullptr;
		if (range != nullptr) {
			const auto first = range->First.Line + 1U;
			const auto last  = std::max(first, range->Last.Line + 1U);
			return ReferencePermalink(range->Path, first, std::min(last, first + most - 1U), range->First.Side == core::diff_side::left);
		}
		if (aStop.Destination) {
			const auto first = aStop.Destination->FirstLine + 1U;
			const auto last  = std::max(first, aStop.Destination->LastLine + 1U);
			return ReferencePermalink(aStop.Destination->Path, first, std::min(last, first + most - 1U), aStop.Destination->Side == core::diff_side::left);
		}
		return std::nullopt;
	}
	auto review_tour_editor::readers() const -> std::vector<markdown_body_view*>
	{
		auto all = std::vector<markdown_body_view*>{ };
		for (auto* const reader : { StopReader, StopLines, Preview, PublicationPreview }) {
			if (reader != nullptr) {
				all.push_back(reader);
			}
		}
		for (int index = 0; Outline != nullptr && index < Outline->count(); ++index) {
			if (auto* const reader = stop_card_reader(index); reader != nullptr && reader != StopReader) {
				all.push_back(reader);
			}
			if (auto* const lines = stop_card_lines(index); lines != nullptr && lines != StopLines) {
				all.push_back(lines);
			}
		}
		// [[BPR-2679]]. The code at each place a fix proposes.
		for (const auto& code : MovedFixCode) {
			if (code != nullptr) {
				all.push_back(code);
			}
		}
		return all;
	}
	void review_tour_editor::dress_reader(markdown_body_view& aReader)
	{
		const auto code = ReaderCodeFont.value_or(to_presentation_font(default_typography_settings().Code));
		aReader.set_code_font(code, 4.0 * QFontMetricsF{ code }.horizontalAdvance(QLatin1Char{ ' ' }));
		if (CodeTheme) {
			aReader.set_code_theme(*CodeTheme);
		}
		aReader.set_code_syntax_dispatch(CodeSyntaxDispatch);
		aReader.set_permalink_repository(PermalinkRepository);
		aReader.set_permalink_dispatch(PermalinkDispatch);
		aReader.set_link_dispatch([this](const std::string& aLink) {
			if (!follow_agent_reference(this, QString::fromStdString(aLink), ReferenceNavigate) && OtherLink) {
				OtherLink(aLink);
			}
		});
	}
	void review_tour_editor::refresh_stop_reader()
	{
		const auto* const stop = selected_stop();
		if (stop == nullptr || StopReader == nullptr) {
			return;
		}
		StopReader->set_body(shown_stop_body(*stop), "tour-stop-" + std::to_string(stop->Id.value()));
		if (StopLines != nullptr) {
			const auto lines = Mode == tour_editor_mode::document ? own_lines_permalink(*stop) : std::nullopt;
			StopLines->set_body(lines ? *lines + "\n" : std::string{ }, "tour-stop-lines-" + std::to_string(stop->Id.value()));
			StopLines->setVisible(lines.has_value());
		}
	}
	void review_tour_editor::set_reference_links(agent_reference_files_source aFiles, agent_reference_navigation aNavigate, tour_permalink_source aPermalink, std::function<void(const std::string&)> aOtherLink)
	{
		ReferenceFiles     = std::move(aFiles);
		ReferenceNavigate  = std::move(aNavigate);
		ReferencePermalink = std::move(aPermalink);
		OtherLink          = std::move(aOtherLink);
		// A reference opens its lines in Review; any other link goes where the
		// window sends links.
		StopReader->set_link_dispatch([this](const std::string& aLink) {
			if (!follow_agent_reference(this, QString::fromStdString(aLink), ReferenceNavigate) && OtherLink) {
				OtherLink(aLink);
			}
		});
		// The tab's cards read the same links.
		for (int index = 0; index < Outline->count(); ++index) {
			if (auto* const reader = stop_card_reader(index); reader != nullptr && reader != StopReader) {
				dress_reader(*reader);
			}
		}
	}
	void review_tour_editor::set_permalink_repository(std::optional<core::markdown_repository> aRepository)
	{
		PermalinkRepository = std::move(aRepository);
		for (auto* const reader : readers()) {
			if (reader != Preview && reader != PublicationPreview) {
				reader->set_permalink_repository(PermalinkRepository);
			}
		}
	}
	void review_tour_editor::set_permalink_dispatch(std::function<void(std::vector<application::markdown_blob_snippet_request>)> aDispatch)
	{
		PermalinkDispatch = std::move(aDispatch);
		for (auto* const reader : readers()) {
			if (reader != Preview && reader != PublicationPreview) {
				reader->set_permalink_dispatch(PermalinkDispatch);
			}
		}
	}
	void review_tour_editor::apply_permalink_snippet(const application::markdown_blob_snippet_publication& aSnippet)
	{
		// A reader takes lines only for a permalink its body holds.
		for (auto* const reader : readers()) {
			if (reader != Preview && reader != PublicationPreview) {
				reader->apply_permalink_snippet(aSnippet);
			}
		}
	}
	void review_tour_editor::review_revision(const core::tour_agent_run_id aRun)
	{
		if (!ShownProposal || !Shown.Draft) {
			return;
		}
		const auto first = std::ranges::find_if(ShownProposal->Items, [aRun](const core::tour_proposal_item& aItem) { return aItem.Run == aRun && aItem.Decision == core::tour_proposal_decision::pending; });
		if (first == ShownProposal->Items.end()) {
			return;
		}
		ReviewedRun = aRun;
		switch (first->Part) {
		case core::tour_proposal_part::stop: {
			show_stops();
			if (ProposedStops != nullptr && ProposedStops->isVisible()) {
				reveal_focus(ProposedStops);
			}
			return;
		}
		case core::tour_proposal_part::stop_text:
		case core::tour_proposal_part::remove_stop:
		case core::tour_proposal_part::split_stop:
		case core::tour_proposal_part::merge_stops:
		case core::tour_proposal_part::reorder:     {
			const auto stop = first->StopId.value() != 0U ? first->StopId : first->Stops.empty() ? core::tour_stop_id{ }
																								 : first->Stops.front();
			show_stops();
			if (stop.value() != 0U && std::ranges::find(Shown.Draft->Stops, stop, &core::tour_stop::Id) != Shown.Draft->Stops.end()) {
				go_to_stop(stop);
			}
			return;
		}
		}
	}
	void review_tour_editor::present_tour_session(const core::tour_agent_session& aSession, const std::optional<core::tour_proposal>& aProposal)
	{
		ShownProposal = aProposal;
		ShownSession  = aSession;
		// [[BPR-1930]]. A structural part names the stops by the tour's numbers.
		TourAgentPanel->set_draft(Shown.Draft);
		TourAgentPanel->present(aSession, aProposal);
		SideChat->present(aSession, aProposal, Shown.Draft);
		mark_proposed();
		restyle_agent_features();
		// The window's list of the tour's chats follows the session.
		if (SideChatObserver) {
			SideChatObserver();
		}
	}
	void review_tour_editor::begin_proposals()
	{
		// The boxes themselves are the panel's, and go with it; their frames
		// and places are the tour's.
		for (auto* const frame : ProposedStops->findChildren<QWidget*>(QStringLiteral("tourProposedStop"), Qt::FindDirectChildrenOnly)) {
			frame->hide();
			frame->deleteLater();
		}
		for (auto* const frame : ProposedOrder->findChildren<QWidget*>(QStringLiteral("tourProposedStop"), Qt::FindDirectChildrenOnly)) {
			frame->hide();
			frame->deleteLater();
		}
		StopTextProposals.clear();
		RouteMarks.clear();
		StructureProposed = false;
		ProposedStopCount = 0U;
	}
	void review_tour_editor::set_tour_shape_dispatch(std::function<void()> aClearFocus, std::function<void()> aReset, std::function<void()> aUndoReset)
	{
		TourAgentPanel->set_shape_dispatch(std::move(aClearFocus), std::move(aReset), std::move(aUndoReset));
	}
	void review_tour_editor::present_tour_reset(const core::tour_reset_tally& aTally, const bool aAvailable, const bool aUndoable)
	{
		TourAgentPanel->present_reset(aTally, aAvailable, aUndoable);
	}
	auto review_tour_editor::route_mark(const int aRow) const -> std::pair<int, QString>
	{
		auto* const item = Outline != nullptr && aRow >= 0 && aRow < Outline->count() ? Outline->item(aRow) : nullptr;
		return item == nullptr ? std::pair<int, QString>{ 0, QString{ } } : std::pair<int, QString>{ item->data(revision_role).toInt(), item->data(revision_note_role).toString() };
	}
	void review_tour_editor::apply_route_marks()
	{
		if (Outline == nullptr) {
			return;
		}
		for (int index = 0; index < Outline->count(); ++index) {
			auto* const item  = Outline->item(index);
			const auto  found = RouteMarks.find(item->data(Qt::UserRole).toULongLong());
			item->setData(revision_role, found == RouteMarks.end() ? 0 : found->second.first);
			item->setData(revision_note_role, found == RouteMarks.end() ? QString{ } : found->second.second);
		}
		Outline->viewport()->update();
	}
	auto review_tour_editor::place_proposal(const std::size_t /*aIndex*/, const core::tour_proposal_item& aItem, QWidget* aBox) -> bool
	{
		// [[BPR-1925]] v003, owner on v002: "Missing syntax highlights in this
		// part". Inline code in a proposed text reads in its part's language,
		// as the side chat's does ([[BPR-1914]] v004): a stop's own file, or
		// the language most of the tour's stops are in.
		if (auto* const reader = static_cast<markdown_body_view*>(aBox->findChild<QWidget*>(QStringLiteral("tourProposalRendered"))); reader != nullptr) {
			auto selector = std::string{ };
			if (aItem.Part == core::tour_proposal_part::stop) {
				selector = aItem.Stop.Path;
			} else if (aItem.Part == core::tour_proposal_part::stop_text && Shown.Draft) {
				if (const auto found = std::ranges::find(Shown.Draft->Stops, aItem.StopId, &core::tour_stop::Id); found != Shown.Draft->Stops.end()) {
					const auto& source = found->Mapped ? found->Mapped : found->Original;
					selector           = source ? source->Path : found->Destination ? found->Destination->Path
																					: std::string{ };
				}
			}
			if (selector.empty() && Shown.Draft) {
				auto counts = std::map<std::string, std::size_t>{ };
				auto best   = std::string{ };
				for (const auto& stop : Shown.Draft->Stops) {
					const auto& source = stop.Mapped ? stop.Mapped : stop.Original;
					const auto  path   = source ? source->Path : stop.Destination ? stop.Destination->Path
																				  : std::string{ };
					const auto  dot    = path.rfind('.');
					if (dot == std::string::npos || path.find('/', dot) != std::string::npos) {
						continue;
					}
					const auto kind = path.substr(dot);
					if (++counts[kind] > (best.empty() ? 0U : counts[best])) {
						best = kind;
					}
				}
				selector = best.empty() ? std::string{ } : "code" + best;
			}
			reader->set_inline_code_selector(selector);
		}
		switch (aItem.Part) {
		case core::tour_proposal_part::stop_text: {
			// On that stop's card, where Ready, next is, while it is open.
			if (!Shown.Draft || std::ranges::find(Shown.Draft->Stops, aItem.StopId, &core::tour_stop::Id) == Shown.Draft->Stops.end()) {
				return false;
			}
			aBox->hide();
			aBox->installEventFilter(this);
			StopTextProposals.emplace(aItem.StopId.value(), aBox);
			return true;
		}
		case core::tour_proposal_part::remove_stop:
		case core::tour_proposal_part::merge_stops:
		case core::tour_proposal_part::split_stop:  {
			// [[BPR-1930]], owner: proposals in place. The stops it changes are
			// marked grey on the route; its box, with Remove, Merge or Split
			// where Ready, next is, waits on the card of the stop it leads.
			if (!Shown.Draft) {
				return false;
			}
			const auto number = [this](const core::tour_stop_id aStop) {
				const auto found = std::ranges::find(Shown.Draft->Stops, aStop, &core::tour_stop::Id);
				return found == Shown.Draft->Stops.end() ? 0 : static_cast<int>(found - Shown.Draft->Stops.begin()) + 1;
			};
			const auto lead = aItem.Part == core::tour_proposal_part::merge_stops ? (aItem.Stops.empty() ? core::tour_stop_id{ } : aItem.Stops.front()) : aItem.StopId;
			if (number(lead) == 0) {
				return false;
			}
			if (aItem.Part == core::tour_proposal_part::remove_stop) {
				RouteMarks[lead.value()] = { 1, tr("Remove") };
			} else if (aItem.Part == core::tour_proposal_part::split_stop) {
				RouteMarks[lead.value()] = { 3, tr("Split in %1").arg(aItem.Pieces.size()) };
			} else {
				for (const auto stop : aItem.Stops) {
					auto others = QStringList{ };
					for (const auto other : aItem.Stops) {
						if (other != stop) {
							others << QString::number(number(other));
						}
					}
					RouteMarks[stop.value()] = { 2, stop == lead ? tr("Merge with %1").arg(others.join(QStringLiteral(", "))) : tr("Merges into %1").arg(number(lead)) };
				}
			}
			aBox->hide();
			aBox->installEventFilter(this);
			StopTextProposals.emplace(lead.value(), aBox);
			StructureProposed = true;
			return true;
		}
		case core::tour_proposal_part::reorder: {
			// [[BPR-1930]]. The new order above the route, the moved stops
			// marked on it, and Reorder at the box's right.
			if (!Shown.Draft) {
				return false;
			}
			auto at = 0;
			for (const auto stop : aItem.Stops) {
				const auto found = std::ranges::find(Shown.Draft->Stops, stop, &core::tour_stop::Id);
				if (found == Shown.Draft->Stops.end()) {
					continue;
				}
				++at;
				const auto was = static_cast<int>(found - Shown.Draft->Stops.begin()) + 1;
				if (was != at && !RouteMarks.contains(stop.value())) {
					RouteMarks[stop.value()] = { 4, tr("Moves to %1").arg(at) };
				}
			}
			auto* const frame = new proposed_stop_frame{ 0, ProposedOrder };
			frame->layout()->addWidget(aBox);
			aBox->show();
			static_cast<QVBoxLayout*>(ProposedOrder->layout())->addWidget(frame);
			frame->show();
			StructureProposed = true;
			return true;
		}
		case core::tour_proposal_part::stop: {
			// On the route, after the tour's own stops, numbered on from them.
			++ProposedStopCount;
			const auto  number = static_cast<int>((Shown.Draft ? Shown.Draft->Stops.size() : 0U) + ProposedStopCount);
			auto* const frame  = new proposed_stop_frame{ number, ProposedStops };
			frame->layout()->addWidget(aBox);
			aBox->show();
			static_cast<QVBoxLayout*>(ProposedStops->layout())->addWidget(frame);
			frame->show();
			return true;
		}
		}
		return false;
	}
	void review_tour_editor::mark_proposed()
	{
		// A proposal waits in the tour's tab, on the parts it changes; the
		// follower shows the tour as it is.
		ProposedStops->setVisible(writer() && ProposedStopCount > 0U);
		const auto orders = ProposedOrder->findChildren<QWidget*>(QStringLiteral("tourProposedStop"), Qt::FindDirectChildrenOnly);
		ProposedOrder->setVisible(writer() && std::ranges::any_of(orders, [](const QWidget* aFrame) { return !aFrame->isHidden(); }));
		apply_route_marks();
		place_stop_text_proposal();
	}
	void review_tour_editor::place_stop_text_proposal()
	{
		const auto* const stop  = selected_stop();
		auto              shown = false;
		for (auto& [id, box] : StopTextProposals) {
			if (!box) {
				continue;
			}
			if (writer() && stop != nullptr && stop->Id.value() == id) {
				if (box->parentWidget() != StopFields) {
					// Before the row Ready, next is in: its last row.
					StopFieldsLayout->insertWidget(StopFieldsLayout->count() - 1, box);
				}
				box->show();
				// [[BPR-1930]]. Its parts were shown or hidden while it waited
				// unseen; its size is asked for afresh, or the card keeps room
				// for a hidden editor.
				box->layout()->invalidate();
				box->layout()->activate();
				box->updateGeometry();
				shown = true;
			} else {
				box->hide();
			}
		}
		// One primary action at a time: Accept while the stop's new text is
		// proposed, Ready, next once it is decided.
		const auto changed = ShowsStopProposal != shown;
		ShowsStopProposal  = shown;
		refresh_complete();
		// [[BPR-1930]]. The card is as tall as what it holds now: a box placed
		// on it, or gone from it, refits it once its words have their width.
		if (shown || changed) {
			QTimer::singleShot(0, this, [this] { place_stop_card_now(); });
		}
	}
	void review_tour_editor::refresh_complete()
	{
		if (Complete == nullptr || AcceptReason == nullptr) {
			return;
		}
		const auto* const stop = selected_stop();
		// [[BPR-2014]], RFC-BPR-0106. Accept shows only while the stop is
		// yellow, at rest, with the one line that says why; an accepted stop
		// asks for nothing. While the stop is written Save is the card's one
		// primary action, and while its new text is proposed, the proposal's.
		const auto writing  = StopView.Mode == core::tour_stop_view_mode::edit;
		const auto decision = stop != nullptr && Shown.Draft ? core::decide_tour_stop_acceptance(*Shown.Draft, *stop) : core::tour_acceptance_decision{ };
		// RFC-BPR-0133. Accept is the author's, in the tab and in the follower.
		const auto yellow  = stop != nullptr && Shown.Draft && !Shown.Draft->ReadOnly && (writer() || WritingOffered) && decision.State != core::tour_acceptance_state::accepted;
		const auto offered = yellow && !ShowsStopProposal && !writing;
		// Re-review finding 4: the core's own decision, with the changed files it would be given.
		const auto need = stop != nullptr && Shown.Draft ? core::tour_stop_accept_need(*Shown.Draft, *stop, Shown.ChangedFiles) : core::tour_accept_need::lines;
		const auto can  = need == core::tour_accept_need::nothing;
		// [[BPR-2676]]. A stop whose code changed or is gone in a push is
		// not accepted by a press on Accept: it is kept at its new place,
		// given new lines or dropped, and says where it stands.
		const auto* const update  = stop != nullptr ? stop_update(stop->Id) : nullptr;
		const auto        chooses = [update](const core::tour_stop_choice aChoice) { return update != nullptr && std::ranges::find(update->Choices, aChoice) != update->Choices.end(); };
		const auto        decides = update != nullptr && (update->Standing == core::tour_stop_standing::changed || update->Standing == core::tour_stop_standing::gone);
		if (StopKeepHere != nullptr) {
			if (update != nullptr) {
				StopKeepHere->setText(QString::fromUtf8(core::tour_stop_keep_words(*update)));
			}
			StopKeepHere->setVisible(offered && chooses(core::tour_stop_choice::keep_here));
			StopKeepHere->setToolTip(QString::fromUtf8(core::tour_stop_choice_detail(core::tour_stop_choice::keep_here, stop != nullptr && stop->Remote.has_value())));
			// Lines are picked where a stop is written: in the tour's tab.
			StopPickLines->setVisible(offered && writer() && chooses(core::tour_stop_choice::pick_lines));
			StopPickLines->setToolTip(QString::fromUtf8(core::tour_stop_choice_detail(core::tour_stop_choice::pick_lines, stop != nullptr && stop->Remote.has_value())));
		}
		Complete->setVisible(offered && !decides);
		Complete->setEnabled(can);
		Complete->setDefault(offered && !decides);
		AcceptReason->setVisible(false);
		if (offered && decides) {
			AcceptReason->setText(QString::fromStdString(core::tour_stop_standing_words(*update)) + QStringLiteral(": ") + QString::fromStdString(core::tour_stop_move_words(*update)));
			AcceptReason->setForegroundRole(QPalette::PlaceholderText);
			AcceptReason->setVisible(true);
		} else if (offered) {
			auto reason = LocalWords && LocalWords->Reason ? LocalWords->Reason(stop->Id) : QString{ };
			if (reason.isEmpty()) {
				reason = acceptance_reason(decision);
			}
			if (!can) {
				reason += (reason.isEmpty() ? QString{ } : QStringLiteral(" ")) + (need == core::tour_accept_need::title ? tr("Give it a title to accept it.") : need == core::tour_accept_need::explanation ? tr("Write its explanation to accept it.")
																					   : need == core::tour_accept_need::lines_at_head                                                                       ? tr("Choose its lines again to accept it.")
																					   : need == core::tour_accept_need::changed_files                                                                       ? tr("Accept it once the pull request's files load.")
																																																			 : tr("Choose its lines to accept it."));
			}
			AcceptReason->setText(reason);
			AcceptReason->setForegroundRole(QPalette::PlaceholderText);
			AcceptReason->setVisible(!reason.isEmpty());
			Complete->setAccessibleDescription(reason.isEmpty() ? tr("Accepts this stop as it is now.") : reason);
		}
		Complete->setToolTip(tr("Accept this stop as it is now (%1)").arg(Complete->shortcut().toString(QKeySequence::NativeText)));
	}
	void review_tour_editor::set_local_words(std::optional<tour_local_words> aWords)
	{
		LocalWords = std::move(aWords);
		refresh_complete();
		refresh_foot();
	}
	auto review_tour_editor::acceptance_reason(const core::tour_acceptance_decision& aDecision) const -> QString
	{
		using reason = core::tour_acceptance_reason;
		switch (aDecision.Reason) {
		// Owner look v002: "Not sure why it says \"Not accepted yet.\" next to
		// accept. That feels pretty obvious." A stop never accepted needs no
		// reason beside Accept; only a change since accepting does.
		case reason::none:
		case reason::not_accepted:
		case reason::text_changed:      return { };
		case reason::moved:             return tr("This stop was moved to other lines.");
		case reason::lines_changed:     return tr("The code under this stop changed in the last push.");
		case reason::lines_missing:     return tr("The lines under this stop are no longer in the pull request.");
		case reason::reference_changed: return aDecision.Reference.empty() ? tr("Lines this stop links to changed.") : tr("%1, which this stop links to, changed.").arg(QString::fromStdString(aDecision.Reference));
		case reason::reference_missing: return aDecision.Reference.empty() ? tr("Lines this stop links to are no longer in the pull request.") : tr("%1, which this stop links to, is no longer in the pull request.").arg(QString::fromStdString(aDecision.Reference));
		case reason::unchecked:         return tr("The pull request has a new head; the code under this stop is not compared yet.");
		}
		return { };
	}
	void review_tour_editor::accept_stop(const core::tour_stop_id aStop)
	{
		if (!Dispatch || !Shown.Draft || Shown.Draft->ReadOnly || Shown.Loading || std::ranges::find(Shown.Draft->Stops, aStop, &core::tour_stop::Id) == Shown.Draft->Stops.end()) {
			return;
		}
		hold_scroll();
		Dispatch({ .Draft = Shown.Draft->Id, .Owner = Shown.Draft->Owner, .ExpectedRevision = Shown.Draft->Revision, .Kind = core::tour_command_kind::accept, .Stop = aStop });
		if (Shown.Refusal == core::tour_refusal::incomplete) {
			show_notice(tr("This stop needs a title, an explanation and lines before it can be accepted."));
		}
	}
	void review_tour_editor::accept_proposed_stop_text(const core::tour_stop_id aStop, const std::string& aText)
	{
		// The proposal's Accept on the stop's own text accepts the stop once
		// the tour holds that text; a proposal that could not apply accepts nothing.
		if (!Shown.Draft) {
			return;
		}
		const auto found = std::ranges::find(Shown.Draft->Stops, aStop, &core::tour_stop::Id);
		if (found != Shown.Draft->Stops.end() && found->Body == aText) {
			accept_stop(aStop);
		}
	}
	void review_tour_editor::set_tour_running(const std::optional<core::writing_hook> aHook, const bool aDraftTour, const bool aAsking, const bool aDraftInChat)
	{
		const auto wasDrafting = RunningDraft;
		RunningHook            = aHook;
		RunningDraft           = aDraftTour;
		TourAgentPanel->set_running(aDraftTour, aHook.has_value() || aDraftTour || aAsking);
		SideChat->set_running(aHook.has_value() || aDraftTour || aAsking, aDraftTour && !aDraftInChat);
		if (aDraftTour && !wasDrafting) {
			DraftClock.start();
			DraftSeconds.reset();
			DraftAgent.clear();
		} else if (!aDraftTour) {
			// [[BPR-2509]]. How long it ran and who ran it, for the line
			// that says how it ended.
			if (wasDrafting && DraftClock.isValid()) {
				DraftSeconds = DraftClock.elapsed() / 1000;
				DraftAgent   = DraftLive ? DraftLive->Agent : QString{ };
			}
			DraftClock.invalidate();
			DraftLive.reset();
		}
		show_draft_status();
		refresh_agent_features();
	}

	void review_tour_editor::present_draft_tour(const core::draft_tour_progress& aProgress)
	{
		const auto before = DraftProgress.Phase;
		DraftProgress     = aProgress;
		TourAgentPanel->set_stopping(aProgress.Phase == core::draft_tour_phase::stopping);
		// The failure is read in the notice, with Try again; a new request
		// takes it away.
		if (aProgress.Phase == core::draft_tour_phase::failed) {
			show_tour_draft_failure(QString::fromStdString(aProgress.Failure));
		} else if (aProgress.Phase != core::draft_tour_phase::idle) {
			clear_tour_draft_failure();
		}
		show_draft_status();
		if (before == aProgress.Phase) {
			return;
		}
		// One announcement for each change of phase, never for the tick.
		switch (aProgress.Phase) {
		case core::draft_tour_phase::idle:             return;
		case core::draft_tour_phase::drafting:         announce_draft(tr("Drafting the tour. Stop drafting stops it.")); return;
		case core::draft_tour_phase::stopping:         announce_draft(tr("Stopping the draft.")); return;
		case core::draft_tour_phase::failed:           announce_draft(static_cast<failure_notice_card*>(DraftFailure)->text()); return;
		case core::draft_tour_phase::proposed:
		case core::draft_tour_phase::nothing_proposed:
		case core::draft_tour_phase::stopped:          announce_draft(DraftLead->text()); return;
		}
	}

	void review_tour_editor::announce_draft(const QString& aWords)
	{
		if (aWords.isEmpty()) {
			return;
		}
		DraftAnnounced                      = aWords;
		auto* const                  target = DraftProgressRow->isVisible() ? DraftProgressRow : TourAgentPanel->draft_button();
		QAccessibleAnnouncementEvent event{ target, aWords };
		QAccessible::updateAccessibility(&event);
	}

	void review_tour_editor::set_tour_host_idle(const bool aIdle)
	{
		SideChat->set_host_idle(aIdle);
	}

	void review_tour_editor::present_run_status(std::optional<agent_run_status> aStatus)
	{
		SideChat->present_run_status(aStatus);
		if (RunningDraft && aStatus) {
			DraftLive = std::move(aStatus);
		}
		show_draft_status();
	}

	void review_tour_editor::show_draft_status()
	{
		// A running Draft Tour says so where it was asked: the tour's tab,
		// under its control ([[BPR-2509]]), and then how it ended.
		using phase       = core::draft_tour_phase;
		const auto ended  = DraftProgress.Phase == phase::proposed || DraftProgress.Phase == phase::nothing_proposed || DraftProgress.Phase == phase::stopped;
		const auto agent  = agent_short_name(DraftAgent.isEmpty() ? tr("The agent") : DraftAgent);
		const auto ending = !DraftSeconds ? QString{ } : DraftProgress.Phase == phase::stopped ? agent_run_stopped_words(*DraftSeconds)
																							   : agent_run_answered_words(agent, *DraftSeconds);
		if (!writer() || (!RunningDraft && !ended)) {
			DraftStatus->settle({ }, true);
			DraftLead->clear();
			DraftProgressRow->hide();
			return;
		}
		DraftConversation->setVisible(RunningDraft || DraftProgress.Phase != phase::stopped);
		if (RunningDraft) {
			DraftLead->setText(DraftProgress.Phase == phase::stopping ? tr("Stopping the draft…") : tr("Drafting the tour…"));
			auto shown = DraftLive.value_or(agent_run_status{ });
			if (shown.Agent.isEmpty()) {
				shown.Agent = tr("The tour agent");
			}
			DraftStatus->present(shown, DraftClock);
			DraftStatus->show();
		} else {
			DraftLead->setText(DraftProgress.Phase == phase::proposed               ? (DraftProgress.Proposed == 1U ? tr("One proposed part waits in the tour. Accept, edit or discard it.")
																													: tr("%1 proposed parts wait in the tour. Accept, edit or discard each.").arg(DraftProgress.Proposed))
								   : DraftProgress.Phase == phase::nothing_proposed ? tr("The agent proposed nothing for this tour.")
																					: tr("Drafting stopped. Nothing in the tour changed."));
			DraftStatus->settle(ending, DraftProgress.Phase != phase::stopped);
			DraftStatus->setVisible(!ending.isEmpty() && DraftProgress.Phase != phase::stopped);
		}
		DraftLead->setAccessibleName(DraftLead->text());
		DraftProgressRow->show();
	}
	void review_tour_editor::show_tour_draft_failure(const QString& aWhy)
	{
		static_cast<failure_notice_card*>(DraftFailure)->say(tr("Draft Tour"), aWhy);
		restyle_agent_features();
	}
	void review_tour_editor::clear_tour_draft_failure() { DraftFailure->hide(); }
	auto review_tour_editor::request_name(const core::writing_hook aHook) const -> QString
	{
		const auto named = RequestNames.find(aHook);
		return named != RequestNames.end() && !named->second.isEmpty() ? named->second : tr("The agent request");
	}
	void review_tour_editor::open_failed_run()
	{
		// [[BPR-1892]]'s notice, [[BPR-1900]]: the newest run that did not
		// finish, in the tour session's transcript. Nothing switches tabs.
		auto run = std::optional<core::tour_agent_run_id>{ };
		for (const auto& each : TourAgentPanel->session().Runs) {
			if (each.State == core::tour_agent_run_state::failed) {
				run = each.Id;
			}
		}
		TourAgentPanel->open_transcript(run);
	}
	auto review_tour_editor::agent_failure_notice(const core::writing_hook aHook) const -> QWidget*
	{
		const auto found = FailureNotices.find(aHook);
		return found == FailureNotices.end() ? nullptr : found->second;
	}
	auto review_tour_editor::agent_failure_text(const core::writing_hook aHook) const -> QString
	{
		const auto* const notice = agent_failure_notice(aHook);
		return notice != nullptr && !notice->isHidden() ? static_cast<const failure_notice_card*>(notice)->text() : QString{ };
	}
	void review_tour_editor::set_shown_observer(std::function<void()> aObserver) { ShownObserver = std::move(aObserver); }
	void review_tour_editor::showEvent(QShowEvent* aEvent)
	{
		QWidget::showEvent(aEvent);
		if (ShownObserver) {
			ShownObserver();
		}
	}
	void review_tour_editor::set_agent_readiness(const agent_setup_readiness aReadiness)
	{
		if (AgentReadiness == aReadiness) {
			return;
		}
		AgentReadiness = aReadiness;
		refresh_agent_features();
	}
	auto review_tour_editor::agent_features() const -> std::vector<QWidget*>
	{
		auto features = std::vector<QWidget*>{ };
		for (auto* const widget : { static_cast<QWidget*>(StopMagic), static_cast<QWidget*>(TourAgentPanel != nullptr ? TourAgentPanel->draft_button() : nullptr), static_cast<QWidget*>(MovedFix) }) {
			if (widget != nullptr) {
				features.push_back(widget);
			}
		}
		return features;
	}
	auto review_tour_editor::agent_unavailable_reason() const -> QString
	{
		return AgentReadiness == agent_setup_readiness::checking ? tr("Waiting for the agent setup to find your agents and check this repository.")
																 : tr("Needs the agent, which is not set up yet. Agent settings… in the window's footer sets it up.");
	}
	void review_tour_editor::restyle_agent_features()
	{
		// [[BPR-1881]]. One accent for every agent feature, in every state,
		// and the agent's spark beside its words, so the colour is never the
		// only sign. Only the text roles are set: the rest follows the
		// application's palette, and this runs again when it changes.
		//
		// [[BPR-2000]], RFC-BPR-0101: a control wears the accent exactly when
		// pressing it starts an agent run (Enhance, a stop's Enhance, Suggest
		// an outline, Draft the tour). Opening a chat, showing a run,
		// inserting skeleton stops, the agent picker and Set up the agent are
		// ordinary controls; the spark beside them still says agent.
		const auto ground = palette();
		auto       runs   = std::vector<QWidget*>{ StopMagic, TourAgentPanel != nullptr ? TourAgentPanel->draft_button() : nullptr, MovedFix };
		for (auto* const feature : agent_features()) {
			if (std::ranges::find(runs, feature) != runs.end()) {
				wear_agent_accent(*feature, ground);
			} else {
				wear_ordinary_roles(*feature);
			}
			if (auto* const button = qobject_cast<QPushButton*>(feature); button != nullptr) {
				// The fields' Enhance wears the nib, as every Enhance does.
				const auto writing = button->objectName().endsWith(QStringLiteral("Magic"));
				button->setIcon(writing ? enhance_icon(button->palette()) : drawer_icon(drawer_glyph::agent, button->palette()));
			}
		}
		for (const auto& [hook, notice] : FailureNotices) {
			auto* const open = static_cast<failure_notice_card*>(notice)->Open;
			wear_ordinary_roles(*open);
			open->setIcon(drawer_icon(drawer_glyph::agent, open->palette()));
		}
		SideChat->restyle(ground);
		// [[BPR-1914]] v004 had the side chat buttons in the agent colour;
		// [[BPR-2000]]: opening a chat starts no run, so they are ordinary.
		for (auto* const chat : ChatButtons) {
			wear_ordinary_roles(*chat);
			chat->setIcon(side_chat_icon(chat->palette()));
		}
		if (TourAgentPanel != nullptr) {
			TourAgentPanel->restyle(ground);
			auto* const open = static_cast<failure_notice_card*>(DraftFailure)->Open;
			wear_ordinary_roles(*open);
			open->setIcon(drawer_icon(drawer_glyph::agent, open->palette()));
		}
	}
	void review_tour_editor::refresh_agent_features()
	{
		const auto ready = AgentReadiness == agent_setup_readiness::ready;
		for (auto* const feature : agent_features()) {
			feature->setEnabled(ready);
		}
		for (const auto& label : AgentLabels) {
			label();
		}
		// [[BPR-2679]]. The notice's Fix says why it waits whether or not
		// the notice is shown yet.
		MovedFix->setToolTip(ready ? QString::fromUtf8(core::tour_fix_action_detail()) : agent_unavailable_reason());
		MovedFix->setAccessibleDescription(MovedFix->toolTip());
		TourAgentPanel->set_available(ready, agent_unavailable_reason());
		SideChat->set_available(ready, agent_unavailable_reason());
	}
	void review_tour_editor::show_notice(const QString& aText) { Status->setText(aText); }
	void review_tour_editor::hold_scroll()
	{
		// The scroll area the Tour tab sits in (the drawer's, or the page's).
		// [[BPR-1991]]: the route's own, between the head and the agent bar.
		QScrollArea* const outer = RouteScroll;
		if (outer == nullptr) {
			return;
		}
		auto* const bar = outer->verticalScrollBar();
		// Whatever the click sets off settles over a few turns of the event
		// loop: the cards placed again, the keyboard moved, the window
		// answering with a file and the tour presented again. Until it has,
		// any move the person did not make is put back; dragging the bar or
		// turning the wheel ends the hold at once.
		HeldScroll = bar->value();
		++HeldScrollGeneration;
		const auto generation = HeldScrollGeneration;
		QObject::disconnect(HeldScrollWatch);
		QObject::disconnect(HeldScrollRelease);
		HeldScrollWatch   = connect(bar, &QScrollBar::valueChanged, this, [this, bar](const int aValue) {
			if (HeldScroll && aValue != *HeldScroll && !bar->isSliderDown() && *HeldScroll <= bar->maximum()) {
				const auto block = QSignalBlocker{ bar };
				bar->setValue(*HeldScroll);
			}
		});
		HeldScrollRelease = connect(bar, &QScrollBar::actionTriggered, this, [this](const int) {
			HeldScroll.reset();
		});
		outer->viewport()->installEventFilter(this);
		const auto restore = [this, guard = QPointer<QScrollBar>{ bar }, generation] {
			if (guard && generation == HeldScrollGeneration && HeldScroll && guard->value() != *HeldScroll) {
				guard->setValue(std::min(*HeldScroll, guard->maximum()));
			}
		};
		for (const auto delay : { 0, 30, 90, 200, 400 }) {
			QTimer::singleShot(delay, this, restore);
		}
		QTimer::singleShot(600, this, [this, generation] {
			if (generation == HeldScrollGeneration) {
				HeldScroll.reset();
				QObject::disconnect(HeldScrollWatch);
				QObject::disconnect(HeldScrollRelease);
			}
		});
	}
	void review_tour_editor::trigger(tour_editor_action aAction)
	{
		if (Shown.Refusal == core::tour_refusal::bounds && aAction != tour_editor_action::retry_save && aAction != tour_editor_action::use_saved_copy && aAction != tour_editor_action::navigate_stop && aAction != tour_editor_action::navigate_related) {
			show_notice(tr("Shorten the unsaved text or use native Undo before changing the tour. Your full text is retained."));
			return;
		}
		// [[BPR-1914]] v004, owner look v003: "a single left-click to
		// activate (1) but it scrolls almost all the way off the top of the
		// screen". Going to a stop's code is answered by the window (a file
		// opened, the tour presented again); the Tour tab stays where it was.
		if (aAction == tour_editor_action::navigate_stop || aAction == tour_editor_action::navigate_related) {
			hold_scroll();
		}
		if (Action) {
			Action(aAction);
		}
	}
	void review_tour_editor::arrive_at_stop()
	{
		// RFC-BPR-0133. In the tour's tab a stop shows its own lines: choosing
		// it, or opening its chat, leaves the tab in front. Its place, and
		// Show in code on its chat, are the presses that open its file.
		if (Mode == tour_editor_mode::document) {
			return;
		}
		trigger(tour_editor_action::navigate_stop);
	}
	void review_tour_editor::show_stops()
	{
		Roadmap->setCurrentIndex(0);
		place_stop_card();
		const auto* stop = selected_stop();
		auto* const add  = stop == nullptr ? OutlineTools->findChild<QPushButton*>(QStringLiteral("tourAddStop")) : nullptr;
		if (add != nullptr) {
			// [[BPR-1784]]. No stop yet: the step's first control adds one.
			add->setFocus(Qt::OtherFocusReason);
		} else if (stop != nullptr && StopView.Mode == core::tour_stop_view_mode::read) {
			// [[BPR-1805]]. A read stop: the pencil, so Space writes it.
			EditStop->setFocus();
		} else if (stop != nullptr && stop->Title.empty()) {
			Title->setFocus();
		} else {
			Body->setFocus();
		}
	}
	auto review_tour_editor::selected_stop() const -> const core::tour_stop*
	{
		if (!Shown.Draft) {
			return nullptr;
		}
		const auto found = std::ranges::find(Shown.Draft->Stops, Selected, &core::tour_stop::Id);
		return found == Shown.Draft->Stops.end() ? nullptr : &*found;
	}
	auto review_tour_editor::selected_related() const -> std::optional<core::tour_source_range>
	{
		const auto* stop = selected_stop();
		const auto  row  = Related->currentRow();
		return stop && row >= 0 && static_cast<std::size_t>(row) < stop->Related.size() ? std::optional{ stop->Related[static_cast<std::size_t>(row)] } : std::nullopt;
	}
	void review_tour_editor::build_stops()
	{
		auto* outline = new tour_outline{ this };
		Outline       = outline;
		Outline->setSelectionMode(QAbstractItemView::ExtendedSelection);
		Outline->setItemDelegate(new route_delegate{ Outline });
		Outline->setDragDropMode(QAbstractItemView::InternalMove);
		Outline->setDefaultDropAction(Qt::MoveAction);
		Outline->setMouseTracking(true);
		Outline->setFrameShape(QFrame::NoFrame);
		Outline->viewport()->setAutoFillBackground(false);
		Outline->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
		Outline->setContextMenuPolicy(Qt::CustomContextMenu);
		auto* menu = new QMenu{ Outline };
		menu->setObjectName(QStringLiteral("tourStopMenu"));
		const auto action = [&](const QString& aText, const QString& aName, const QList<QKeySequence>& aKeys, auto aCallback) {
			auto* value = menu->addAction(aText);
			value->setObjectName(aName);
			value->setShortcuts(aKeys);
			value->setShortcutContext(Qt::WidgetShortcut);
			Outline->addAction(value);
			connect(value, &QAction::triggered, this, aCallback);
			return value;
		};
		// [[BPR-2013]], RFC-BPR-0106. The stop's context menu: reading and
		// talking first, then the route's operations, which are here and
		// nowhere on the card, then Mark not accepted and Remove stop.
		action(tr("Edit"), QStringLiteral("tourMenuEdit"), { }, [this] { begin_stop_edit(); });
		action(tr("Open side chat about this stop"), QStringLiteral("tourMenuChat"), { }, [this] {
			if (const auto* const stop = selected_stop(); stop != nullptr) {
				toggle_side_chat(core::tour_thread{ .Kind = core::tour_thread_kind::stop, .Stop = stop->Id });
			}
		});
		menu->addSeparator();
		action(tr("Insert a stop after"), QStringLiteral("tourInsertAfter"), { }, [this] { trigger(tour_editor_action::insert_after); });
		DuplicateStops = action(tr("Duplicate"), QStringLiteral("tourDuplicate"), shortcut_keys(shortcut_command::tour_duplicate), [this] { structural(core::tour_command_kind::duplicate); });
		MergeStops     = action(tr("Merge with next"), QStringLiteral("tourMerge"), { }, [this] { structural(core::tour_command_kind::merge_next); });
		MergeStops->setToolTip(tr("Select two or more adjacent stops to merge in route order."));
		// [[BPR-1241]]. Option-R (Alt+R) is the window's Compose review; a second claim
		// on it in the same window is ambiguous and neither action would run. This
		// repoints the stop at the lines selected in either pane and copies no code,
		// so it is not a diff tool's Copy to Right and takes none of its keys.
		auto* const retarget = action(tr("Use selected lines"), QStringLiteral("tourRetarget"), shortcut_keys(shortcut_command::tour_retarget), [this] { trigger(tour_editor_action::retarget_stop); });
		retarget->setToolTip(tr("Point this stop at the lines selected in the comparison (%1). No code is copied or changed.").arg(retarget->shortcut().toString(QKeySequence::NativeText)));
		menu->setToolTipsVisible(true);
		// Use selected lines keeps its key; the card offers it while the stop is written.
		menu->removeAction(retarget);
		const auto moveSlot = menu->actions().size();
		menu->addSeparator();
		MarkNotAccepted = menu->addAction(tr("Mark not accepted"), this, [this] {
			if (const auto* const stop = selected_stop(); stop != nullptr && Dispatch && Shown.Draft) {
				Dispatch({ .Draft = Shown.Draft->Id, .Owner = Shown.Draft->Owner, .ExpectedRevision = Shown.Draft->Revision, .Kind = core::tour_command_kind::unaccept, .Stop = stop->Id });
			}
		});
		MarkNotAccepted->setObjectName(QStringLiteral("tourMarkNotAccepted"));
		RemoveStops         = action(tr("Remove stop"), QStringLiteral("tourRemove"), shortcut_keys(shortcut_command::tour_remove), [this] { structural(core::tour_command_kind::remove); });
		const auto shortcut = [&](const QString& aName, const shortcut_command aKeys, QWidget* aOwner, auto aCallback) {
			auto* value = new QAction{ aOwner };
			value->setObjectName(aName);
			value->setShortcuts(shortcut_keys(aKeys));
			value->setShortcutContext(Qt::WidgetWithChildrenShortcut);
			aOwner->addAction(value);
			connect(value, &QAction::triggered, this, aCallback);
			return value;
		};
		// Move up and Move down: the route's own keys, in the stop's menu too.
		auto* const moveUp   = shortcut(QStringLiteral("tourMoveUp"), shortcut_command::tour_move_up, Outline, [this] { move_selection(-1); });
		auto* const moveDown = shortcut(QStringLiteral("tourMoveDown"), shortcut_command::tour_move_down, Outline, [this] { move_selection(1); });
		moveUp->setText(tr("Move up"));
		moveDown->setText(tr("Move down"));
		menu->insertActions(menu->actions().value(static_cast<int>(moveSlot)), { moveUp, moveDown });
		UndoStructure = shortcut(QStringLiteral("tourUndo"), shortcut_command::tour_undo, this, [this] { trigger(tour_editor_action::undo_structure); });
		RedoStructure = shortcut(QStringLiteral("tourRedo"), shortcut_command::tour_redo, this, [this] { trigger(tour_editor_action::redo_structure); });
		outline->Move = [this](std::size_t aPosition) { structural(core::tour_command_kind::move, aPosition); };
		// [[BPR-1925]] v003. Proposed stops wait under the route's own.
		ProposedStops = new QWidget{ this };
		ProposedStops->setObjectName(QStringLiteral("tourProposedStops"));
		auto* const proposedColumn = new QVBoxLayout{ ProposedStops };
		proposedColumn->setContentsMargins(0, 0, 0, 0);
		proposedColumn->setSpacing(0);
		ProposedStops->hide();
		// [[BPR-1930]]. A proposed order waits above the route it reorders.
		ProposedOrder = new QWidget{ this };
		ProposedOrder->setObjectName(QStringLiteral("tourProposedOrder"));
		auto* const orderColumn = new QVBoxLayout{ ProposedOrder };
		orderColumn->setContentsMargins(0, 0, 0, 4);
		orderColumn->setSpacing(0);
		ProposedOrder->hide();
		outline->viewport()->installEventFilter(this);
		// [[BPR-1925]] v002. A stop's toggle on the route: its chat, or the
		// column closed when that chat is the one in it.
		outline->CardToggle = [this] { toggle_stop_card(); };
		outline->ChatToggle = [this](const int aRow) {
			if (Shown.Draft && aRow >= 0 && static_cast<std::size_t>(aRow) < Shown.Draft->Stops.size()) {
				toggle_side_chat(core::tour_thread{ .Kind = core::tour_thread_kind::stop, .Stop = Shown.Draft->Stops[static_cast<std::size_t>(aRow)].Id });
			}
		};
		connect(Outline, &QListWidget::itemSelectionChanged, this, [this] { update_stop_actions(); });
		StopMenu = menu;
		connect(Outline, &QListWidget::customContextMenuRequested, this, [this, menu](const QPoint& aPosition) {
			if (auto* item = Outline->itemAt(aPosition); item != nullptr && writer()) {
				Outline->setCurrentItem(item, item->isSelected() ? QItemSelectionModel::NoUpdate : QItemSelectionModel::ClearAndSelect);
				update_stop_actions();
				menu->popup(Outline->viewport()->mapToGlobal(aPosition));
			}
		});
		Outline->setObjectName(QStringLiteral("tourOutline"));
		Outline->setAccessibleName(tr("Ordered tour stops; drag the handles or use Alt+Shift+Up and Alt+Shift+Down to reorder; Shift or Command/Control selects multiple stops"));
		Outline->setWordWrap(true);
		Outline->setTextElideMode(Qt::ElideNone);

		// Add a stop. [[BPR-2013]], RFC-BPR-0106: Suggest an outline left the
		// application; Draft the tour is the one way to ask for a route.
		OutlineTools            = new QWidget{ this };
		auto* const toolsColumn = new QVBoxLayout{ OutlineTools };
		toolsColumn->setContentsMargins(0, 0, 0, 0);
		toolsColumn->setSpacing(6);
		auto* const toolsRow = new QHBoxLayout{ };
		toolsRow->setSpacing(6);
		auto* add = new quiet_push_button{ tr("Add stop"), OutlineTools };
		add->setObjectName(QStringLiteral("tourAddStop"));
		add->setToolTip(tr("Add a stop on the lines selected in the code"));
		toolsRow->addWidget(add);
		connect(add, &QPushButton::clicked, this, [this] { trigger(tour_editor_action::add_stop); });
		toolsRow->addStretch(1);
		toolsColumn->addLayout(toolsRow);

		// The stop, written in place: its title, its source, its explanation.
		StopFields = new QWidget{ this };
		StopFields->setObjectName(QStringLiteral("tourStopFields"));
		// [[BPR-1805]]. On the tour page the stop keeps to its content; the
		// column's spare height stays below it, not between its title and text.
		StopFields->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
		auto* fields = new QVBoxLayout{ StopFields };
		fields->setContentsMargins(0, 0, 0, 0);
		fields->setSpacing(6);
		auto* const titleRow = new QHBoxLayout{ };
		titleRow->setSpacing(6);
		Title = new stop_title_editor{ StopFields };
		Title->setObjectName(QStringLiteral("tourStopTitle"));
		Title->setAccessibleName(tr("Stop title"));
		Title->setPlaceholderText(tr("What should the reviewer notice?"));
		auto titleFont = Title->font();
		titleFont.setWeight(QFont::DemiBold);
		Title->setFont(titleFont);
		// [[BPR-1936]]. The quiet box the explanation has, round the title too.
		new calm_text_box{ *Title };
		Title->installEventFilter(this);
		titleRow->addWidget(Title, 1, Qt::AlignTop);
		// [[BPR-1805]]. Read, the title is text, as a comment's author line
		// is; the pencil beside it opens the title and source.
		ReadTitle = new QLabel{ StopFields };
		ReadTitle->setObjectName(QStringLiteral("tourStopReadTitle"));
		ReadTitle->setTextFormat(Qt::PlainText);
		ReadTitle->setWordWrap(true);
		ReadTitle->setFont(titleFont);
		ReadTitle->setTextInteractionFlags(Qt::TextSelectableByMouse);
		ReadTitle->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
		titleRow->addWidget(ReadTitle, 1);
		// [[BPR-1936]]. No state word beside the title: the ring says Ready,
		// Suggested or Needs attention, and written or read, the title keeps
		// the row.
		auto* const editStop = new quiet_tool_button{ StopFields };
		editStop->set_tinted(true);
		EditStop = editStop;
		EditStop->setObjectName(QStringLiteral("tourStopEdit"));
		// The comments' pencil, as Edit comment draws it.
		EditStop->setIcon(conversation_icon(conversation_glyph::edit, palette()));
		EditStop->setIconSize(QSize{ 16, 16 });
		EditStop->setToolButtonStyle(Qt::ToolButtonIconOnly);
		EditStop->setAutoRaise(true);
		EditStop->setCursor(Qt::ArrowCursor);
		EditStop->setFocusPolicy(Qt::StrongFocus);
		EditStop->setAccessibleName(tr("Edit stop"));
		EditStop->setToolTip(tr("Edit the stop's title and explanation (Return)"));
		titleRow->addWidget(EditStop, 0, Qt::AlignTop);
		// Hidden while the stop is edited, the pencil keeps its room: the
		// title, the chat toggle and everything under them stay where they
		// were (owner on the live build, 2026-11-11).
		{
			auto keep = EditStop->sizePolicy();
			keep.setRetainSizeWhenHidden(true);
			EditStop->setSizePolicy(keep);
		}
		connect(EditStop, &QToolButton::clicked, this, [this] { begin_stop_edit(); });
		// [[BPR-1936]], owner: "Maybe there needs to be another way to remove
		// a stop like trash can button." The comments' trash; it removes this
		// card's stop, and Undo brings it back. v002, owner on v001: "Takes
		// too much space from the title. Move the trashcan to the edit mode
		// down to the left of cancel." It sits at the foot's left while the
		// stop is written, apart from Cancel and Save at the right.
		// v003, owner on v002: "trash can clicks should have a confirmation
		// (unless you shift click it) and show in code shouldnt move, it
		// should go on the right of that and left of cancel"; "also make trash
		// can red like discords". Red always, a quiet square under the
		// pointer; a click asks in place under the foot, a Shift-click
		// removes at once, and Undo brings the stop back either way.
		RemoveStop = new trash_icon_button{ StopFields };
		RemoveStop->setObjectName(QStringLiteral("tourStopRemove"));
		RemoveStop->setAccessibleName(tr("Remove stop"));
		// [[BPR-2679]]. It asks first, at the trash, and a Shift-click removes
		// at once (owner, 2026-12-18: "Delete should ask for confirmation,
		// with Shift bypassing it; otherwise a stop is too easy to delete by
		// accident"). Undo brings the stop back either way. It is offered at
		// rest too: the tour is a report now, not a drawer.
		RemoveStop->setAccessibleDescription(tr("Asks before removing the stop. Shift-click removes it at once; %1 brings it back.").arg(QKeySequence{ QKeySequence::Undo }.toString(QKeySequence::NativeText)));
		RemoveStop->setToolTip(QString::fromUtf8(core::tour_remove_hint(false)));
		connect(RemoveStop, &QToolButton::clicked, this, [this] {
			auto* const trash = static_cast<trash_icon_button*>(RemoveStop);
			if (const auto* const stop = selected_stop(); stop != nullptr) {
				ask_remove_stop(stop->Id, trash, std::exchange(trash->Shifted, false));
			}
		});
		StopTitleRow = titleRow;
		fields->addLayout(titleRow);
		Source = paragraph({ }, StopFields);
		Source->setObjectName(QStringLiteral("tourStopSource"));
		Source->setFont(code_font_of(font()));
		// [[BPR-2013]], RFC-BPR-0106. The stop's file and lines are a link
		// that reveals its lines again after the code was scrolled elsewhere.
		Source->setTextFormat(Qt::RichText);
		Source->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
		Source->setAccessibleDescription(tr("Shows the stop's lines in the code"));
		connect(Source, &QLabel::linkActivated, this, [this] {
			trigger(tour_editor_action::navigate_stop);
		});
		fields->addWidget(Source);
		Related = new QListWidget{ StopFields };
		Related->setObjectName(QStringLiteral("tourRelatedSources"));
		Related->setAccessibleName(tr("Related source destinations"));
		Related->setWordWrap(true);
		Related->setTextElideMode(Qt::ElideNone);
		Related->setFlow(QListView::LeftToRight);
		Related->setWrapping(true);
		Related->setFrameShape(QFrame::NoFrame);
		Related->setFont(code_font_of(font()));
		Related->setMaximumHeight(56);
		Related->viewport()->setAutoFillBackground(false);
		fields->addWidget(Related);
		Body = new scoped_prose_editor{ StopFields };
		Body->setObjectName(QStringLiteral("tourStopBody"));
		Body->setAccessibleName(tr("Stop explanation Markdown source"));
		Body->setPlaceholderText(tr("What would you like checked?"));
		Body->setMinimumHeight(110);
		Body->setTabChangesFocus(true);
		// [[BPR-1925]] v002. No frame, no native focus rectangle and no ring on
		// the words: the card draws a quiet box round them (`calm_text_box`).
		Body->setFrameShape(QFrame::NoFrame);
		Body->setAttribute(Qt::WA_MacShowFocusRect, false);
		Body->viewport()->setAutoFillBackground(false);
		Body->document()->setDocumentMargin(0);
		// Its words wrap at the card's width: nothing to pan to.
		detail::hold_wrapped_text_still(*Body);
		new calm_text_box{ *Body };
		Body->installEventFilter(this);
		fields->addWidget(Body);
		// [[BPR-1224]]. Keep the two text fields together when editing.
		// The title row also owns Remove, constructed before the body.
		QWidget::setTabOrder(Title, Body);
		// [[BPR-1805]]. The explanation as the reviewer will read it, rendered
		// as a comment is. Return in it, like the pencil, opens the source.
		StopReader = new markdown_body_view{ StopFields };
		StopReader->setObjectName(QStringLiteral("tourStopReader"));
		StopReader->setAccessibleName(tr("Stop explanation"));
		StopReader->set_in_place(true);
		StopReader->set_context_controls(true);
		apply_reader_code_font();
		StopReader->set_empty_body_text(tr("No explanation yet. Use the pencil to write one."));
		// Placing the card reparents the reader, which reports a new height:
		// the card is placed again once, after, never from inside itself.
		StopReader->set_height_observer([this] {
			if (!StopPlacePending) {
				StopPlacePending = true;
				QMetaObject::invokeMethod(
					this,
					[this] {
						StopPlacePending = false;
						place_stop_card();
					},
					Qt::QueuedConnection);
			}
		});
		StopReader->rendered_view()->installEventFilter(this);
		fields->addWidget(StopReader);
		// The open stop's own lines, in the tour's tab, where no permalink
		// shows them (a local draft): the code the window has on hand.
		Excerpt = new excerpt_view{ StopFields };
		Excerpt->hide();
		fields->addWidget(Excerpt);
		// Written in the tour's tab, the stop keeps its own lines under its
		// fields (RFC-BPR-0133: "the new stop's fields open over its lines").
		StopLines = new markdown_body_view{ StopFields };
		StopLines->setObjectName(QStringLiteral("tourStopLines"));
		StopLines->setAccessibleName(tr("The stop's code"));
		StopLines->set_in_place(true);
		StopLines->set_context_controls(true);
		StopLines->set_height_observer([this] {
			if (!StopPlacePending) {
				StopPlacePending = true;
				QMetaObject::invokeMethod(
					this,
					[this] {
						StopPlacePending = false;
						place_stop_card();
					},
					Qt::QueuedConnection);
			}
		});
		StopLines->hide();
		fields->addWidget(StopLines);
		const auto button = [this](const QString& aText, const QString& aName, QHBoxLayout* aRow, auto aCallback) {
			// [[BPR-1776]]. Every stop action is the shared chip, raised at
			// rest, so it reads as something to press.
			QPushButton* value = new quiet_push_button{ aText, StopFields };
			value->setObjectName(aName);
			aRow->addWidget(value);
			connect(value, &QPushButton::clicked, this, aCallback);
			return value;
		};
		// [[BPR-1757]]. The row keeps to the stop's width: in a narrow
		// drawer or page an action with no room waits behind More, which
		// offers it too, rather than lose its words.
		StopActions         = new stop_action_row{ StopFields };
		auto* const sources = StopActions->row();
		add_writing_button(Body, core::writing_hook::comment, sources);
		StopMagic = StopFields->findChild<QPushButton*>(QStringLiteral("tourStopMagic"));
		// [[BPR-2686]], owner on BPR-2679's look, 2026-12-18: the written
		// stop's "Use selected lines" / "Link selected lines" pair is "pretty
		// useless". Written, the quiet link after the drafting help is Pick
		// new lines, the mode that says what to do over the code, on every
		// stop, moved or not; read, it is not offered. In a narrow card it
		// waits behind More, whose menu offers it first. Use selected lines
		// keeps its key (`tourRetarget`); Link selected lines is More's.
		EditPickLines = new step_change{ QString::fromUtf8(core::tour_stop_choice_words(core::tour_stop_choice::pick_lines)), StopFields };
		EditPickLines->setObjectName(QStringLiteral("tourEditPickLines"));
		EditPickLines->setCursor(Qt::PointingHandCursor);
		EditPickLines->setAccessibleName(tr("Pick new lines for this stop"));
		EditPickLines->setToolTip(QString::fromUtf8(core::tour_stop_choice_detail(core::tour_stop_choice::pick_lines, false)));
		connect(EditPickLines, &QPushButton::clicked, this, [this] {
			if (const auto* const stop = selected_stop(); stop != nullptr) {
				choose_stop(stop->Id, core::tour_stop_choice::pick_lines);
			}
		});
		sources->addWidget(EditPickLines);
		Retarget = retarget;
		// Owner look v002 of the editing tools: "I don't understand what these
		// do or how to use these at all." Each says what it does to the stop,
		// and its tooltip how to use it. [[BPR-2686]]: Link selected lines is
		// More's alone, never on the row; this hidden button is what its
		// menu item presses.
		QPushButton* const addRelated = new step_change{ tr("Link selected lines"), StopFields };
		addRelated->setObjectName(QStringLiteral("tourAddRelated"));
		addRelated->hide();
		connect(addRelated, &QPushButton::clicked, this, [this] { trigger(tour_editor_action::add_related); });
		addRelated->setToolTip(tr("Select lines in the code first. They are added under Linked code: other code the reader can open from this stop."));
		auto* const removeRelated = button(tr("Unlink"), QStringLiteral("tourRemoveRelated"), sources, [this] {
			if (!selected_related() || !Dispatch || Shown.Refusal == core::tour_refusal::bounds) {
				return;
			}
			auto value = *selected_stop();
			value.Related.erase(value.Related.begin() + Related->currentRow());
			Dispatch({ .Draft = Shown.Draft->Id, .Owner = Shown.Draft->Owner, .ExpectedRevision = Shown.Draft->Revision, .Kind = core::tour_command_kind::edit_stop, .Stop = value.Id, .Value = std::move(value) });
		});
		// [[BPR-1593]]. The rest of the stop's actions, behind More: the
		// route has room for the three a stop is written with.
		auto* const more = new quiet_tool_button{ StopFields };
		more->set_tinted(true);
		more->setObjectName(QStringLiteral("tourStopMore"));
		// [[BPR-1776]]. One sign: the conversation cards' More glyph. An
		// instant-popup menu would add Qt's own arrow beside it, so the menu
		// opens under the button on a press instead.
		more->setIcon(conversation_icon(conversation_glyph::more, palette()));
		more->setIconSize(QSize{ 16, 16 });
		more->setToolButtonStyle(Qt::ToolButtonIconOnly);
		more->setAutoRaise(true);
		more->setCursor(Qt::ArrowCursor);
		more->setToolTip(tr("More ways to change this stop's code"));
		more->setAccessibleName(tr("More stop actions"));
		auto* const moreMenu = new QMenu{ more };
		moreMenu->setObjectName(QStringLiteral("tourStopMoreMenu"));
		moreMenu->setToolTipsVisible(true);
		// [[BPR-2686]]. Pick new lines first, on every stop.
		auto* const pickLines = moreMenu->addAction(EditPickLines->text(), EditPickLines, &QPushButton::click);
		pickLines->setObjectName(QStringLiteral("tourStopMorePickLines"));
		pickLines->setToolTip(EditPickLines->toolTip());
		moreMenu->addSeparator();
		moreMenu->addAction(tr("Link selected lines"), addRelated, &QPushButton::click)->setToolTip(addRelated->toolTip());
		moreMenu->addAction(tr("Unlink the chosen linked code"), removeRelated, &QPushButton::click)->setToolTip(tr("Choose a line under Linked code first."));
		connect(more, &QToolButton::clicked, moreMenu, [more, moreMenu] { moreMenu->popup(more->mapToGlobal(QPoint{ 0, more->height() })); });
		sources->addWidget(more);
		AddRelated    = addRelated;
		RemoveRelated = removeRelated;
		MoreButton    = more;
		sources->addStretch(1);
		fields->addWidget(StopActions);
		// [[BPR-2014]], owner look 2026-11-11 (session 5ea0ce22, `1d39ba1e`):
		// "That text at the bottom is a giant waste of space. No one can or
		// wants to read that." No hint under the tools: each says what it
		// does, and its tooltip how.
		fields->addWidget(add_failure_notice(core::writing_hook::comment, StopFields));
		// [[BPR-1914]] v003. The read stop's own menu opens its side chat,
		// with the selected words; [[BPR-2013]] then the stop's context menu.
		StopReader->set_context_menu_builder([this](QMenu& aMenu) {
			if (!writer()) {
				return;
			}
			aMenu.addSeparator();
			aMenu.addAction(tr("Open side chat about this stop"), this, [this] {
				const auto text = StopReader->rendered_view()->textCursor().selectedText().replace(QChar::ParagraphSeparator, QLatin1Char('\n'));
				open_side_chat_about(core::writing_hook::comment, text);
			});
			aMenu.addSeparator();
			update_stop_actions();
			for (auto* const item : StopMenu != nullptr ? StopMenu->actions() : QList<QAction*>{ }) {
				if (item->objectName() != QStringLiteral("tourMenuChat")) {
					aMenu.addAction(item);
				}
			}
		});
		StopActions->yield(EditPickLines, false);
		StopActions->yield(removeRelated, false);
		connect(Related, &QListWidget::currentRowChanged, removeRelated, [this](const int aRow) { StopActions->want(RemoveRelated, aRow >= 0 && Mode == tour_editor_mode::document); });
		Related->setToolTip(tr("Linked code. Double-click one to open it; choose one, then Unlink, to remove it. The stop's file and lines bring its own lines back."));
		removeRelated->setToolTip(tr("Removes the linked code chosen in the list above. The code itself is not changed."));
		connect(Related, &QListWidget::itemActivated, this, [this] { trigger(tour_editor_action::navigate_related); });
		// The foot: its row, and the trash's question under it, as one item,
		// so a proposal placed before the foot never comes between them.
		auto* const foot = new QVBoxLayout;
		foot->setContentsMargins(0, 0, 0, 0);
		foot->setSpacing(6);
		fields->addLayout(foot);
		auto* nav = new QHBoxLayout;
		nav->setSpacing(6);
		foot->addLayout(nav);
		// [[BPR-2013]], RFC-BPR-0106. No Show in code: arriving at a stop
		// shows its code, and its file-and-lines line is the way back. At
		// rest the foot holds only Accept, with its one-line reason, while
		// the stop is yellow; written, the trash at the left, Cancel and Save.
		StopFieldsLayout = fields;
		RemoveStop->setParent(StopFields);
		// Previous and the next stop: the follower's steps (RFC-BPR-0133).
		Previous = new quiet_push_button{ tr("Previous"), StopFields };
		Previous->setObjectName(QStringLiteral("tourPrevious"));
		connect(Previous, &QPushButton::clicked, this, [this] { next_stop(-1); });
		nav->addWidget(Previous);
		Next = new quiet_push_button{ tr("Next"), StopFields };
		Next->setObjectName(QStringLiteral("tourNext"));
		connect(Next, &QPushButton::clicked, this, [this] { next_stop(1); });
		nav->addWidget(Next);
		Previous->hide();
		Next->hide();
		AcceptReason = new QLabel{ StopFields };
		AcceptReason->setObjectName(QStringLiteral("tourAcceptReason"));
		AcceptReason->setWordWrap(true);
		AcceptReason->setTextFormat(Qt::PlainText);
		AcceptReason->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
		AcceptReason->hide();
		// [[BPR-1936]], owner: "in our other places like the overview
		// description the pencil goes away and we get cancel / save at the
		// bottom". The description editor's foot: Cancel, then Save, the
		// default, at the card's bottom right while the stop is written.
		// Owner look v002: "Cancel is like a different size to save, looks
		// weird" and "It's kind of weird that save turns it green. Maybe save
		// should just be accept then." Both are the platform's own push
		// button, one width; the default one says what it does: it keeps the
		// edit and accepts the stop.
		CancelStop = new QPushButton{ tr("Cancel"), StopFields };
		CancelStop->setObjectName(QStringLiteral("tourStopCancel"));
		CancelStop->setAccessibleDescription(tr("Puts the title and explanation back as they were when you began editing."));
		CancelStop->setToolTip(tr("Undo this edit's text changes (Esc)"));
		// [[BPR-2679]]. The trash leads the stop's actions, written or at
		// rest: one place on every stop.
		nav->addWidget(RemoveStop, 0, Qt::AlignTop);
		nav->addWidget(CancelStop);
		connect(CancelStop, &QPushButton::clicked, this, [this] { cancel_stop_edit(); });
		SaveStop = new QPushButton{ tr("Accept"), StopFields };
		SaveStop->setObjectName(QStringLiteral("tourStopSave"));
		SaveStop->setAccessibleName(tr("Accept the edited stop"));
		SaveStop->setAccessibleDescription(tr("Keeps your edit in your private tour draft and accepts the stop. Nothing is sent to GitHub."));
		SaveStop->setToolTip(tr("Keep this edit and accept the stop (%1)").arg(QKeySequence{ Qt::CTRL | Qt::Key_Return }.toString(QKeySequence::NativeText)));
		nav->addWidget(SaveStop);
		even_stop_foot();
		// [[BPR-2676]]. What a moved pull request asks of the open stop,
		// between Accept and the trash: one group, with no stretch in it.
		StopKeepHere = new QPushButton{ QString::fromUtf8(core::tour_stop_choice_words(core::tour_stop_choice::keep_here)), StopFields };
		StopKeepHere->setObjectName(QStringLiteral("tourStopKeepHere"));
		StopKeepHere->hide();
		connect(StopKeepHere, &QPushButton::clicked, this, [this] {
			if (const auto* const stop = selected_stop(); stop != nullptr) {
				choose_stop(stop->Id, core::tour_stop_choice::keep_here);
			}
		});
		StopPickLines = new quiet_push_button{ QString::fromUtf8(core::tour_stop_choice_words(core::tour_stop_choice::pick_lines)), StopFields };
		StopPickLines->setObjectName(QStringLiteral("tourStopPickLines"));
		StopPickLines->hide();
		connect(StopPickLines, &QPushButton::clicked, this, [this] {
			if (const auto* const stop = selected_stop(); stop != nullptr) {
				choose_stop(stop->Id, core::tour_stop_choice::pick_lines);
			}
		});
		connect(SaveStop, &QPushButton::clicked, this, [this] { save_stop_edit(); });
		// [[BPR-2014]], RFC-BPR-0106. Accept, the files' word: it accepts
		// this stop as it is now (its text, its lines and the code at every
		// reference in its text) and moves nowhere. It keeps Ready, next's key.
		auto* complete = new QPushButton{ tr("Accept"), StopFields };
		complete->setObjectName(QStringLiteral("tourAccept"));
		complete->setDefault(true);
		complete->setShortcut(shortcut_key(shortcut_command::tour_ready_next));
		complete->setToolTip(tr("Accept this stop as it is now (%1)").arg(complete->shortcut().toString(QKeySequence::NativeText)));
		nav->addWidget(complete, 0, Qt::AlignTop);
		Complete = complete;
		nav->addWidget(StopKeepHere, 0, Qt::AlignTop);
		nav->addWidget(StopPickLines, 0, Qt::AlignTop);
		// The reason takes the rest of the row: the actions stay together
		// at the stop's words however wide the tab is. The stretch after it
		// holds them there when no reason shows.
		nav->addWidget(AcceptReason, 100);
		nav->addStretch(1);
		connect(complete, &QPushButton::clicked, this, [this] {
			// An act on the stop on screen: a hidden Accept accepts nothing.
			if (!Complete->isVisibleTo(this) || !isVisible()) {
				return;
			}
			if (const auto* const stop = selected_stop(); stop != nullptr) {
				accept_stop(stop->Id);
			}
		});
		connect(Title, &QPlainTextEdit::textChanged, this, [this] { edit_stop(); });
		connect(Body, &QPlainTextEdit::textChanged, this, [this] {
			edit_stop();
			place_stop_card();
		});

		// The section stack's first page stands for the stops, which the
		// route and the tour's tab draw themselves.
		Roadmap->addTab(new QWidget{ Roadmap }, tr("Tour stops"));

		connect(Outline, &QListWidget::currentRowChanged, this, [this](int aRow) {
			if (Applying || aRow < 0 || !Shown.Draft || static_cast<std::size_t>(aRow) >= Shown.Draft->Stops.size()) {
				return;
			}
			if (Shown.Refusal == core::tour_refusal::bounds) {
				const auto block = QSignalBlocker{ Outline };
				if (const auto* stop = selected_stop()) {
					Outline->setCurrentRow(static_cast<int>(stop - Shown.Draft->Stops.data()), QItemSelectionModel::ClearAndSelect);
				}
				show_notice(tr("Shorten the unsaved text or use native Undo before selecting another stop. Your full text is retained."));
				return;
			}
			if (WritingCancel) {
				WritingCancel();
			}
			// [[BPR-1914]] v004. Choosing a stop opens it where it is: the
			// drawer keeps its place while the cards change.
			hold_scroll();
			Selected         = Shown.Draft->Stops[static_cast<std::size_t>(aRow)].Id;
			SelectionChanged = false;
			if (WrittenWhenLeft != Selected) {
				WrittenWhenLeft = { };
			}
			if (PickingStop != Selected) {
				// [[BPR-2679]]. Another stop was chosen: nothing is picked for this one.
				set_picking({ });
			}
			Applying = true;
			present_stops(false);
			Applying = false;
			place_stop_card();
			refresh_excerpt();
			arrive_at_stop();
		});
	}
	void review_tour_editor::present_stops(bool aOwnerChanged)
	{
		// [[BPR-1593]], [[BPR-1224]]. A moved or removed row loses its
		// widget, so detach the shared fields first. Saves and appends leave
		// existing rows in place. Keep their readers and rendered source.
		const auto keepsRows = [&] {
			if (aOwnerChanged || !Shown.Draft || static_cast<std::size_t>(Outline->count()) > Shown.Draft->Stops.size()) {
				return false;
			}
			for (int row = 0; row < Outline->count(); ++row) {
				if (Outline->item(row)->data(Qt::UserRole).toULongLong() != Shown.Draft->Stops[static_cast<std::size_t>(row)].Id.value()) {
					return false;
				}
			}
			return true;
		};
		if (!keepsRows() && Outline->isAncestorOf(StopFields)) {
			RefocusStop = StopFields->isAncestorOf(QApplication::focusWidget()) ? QPointer<QWidget>{ QApplication::focusWidget() } : QPointer<QWidget>{ };
			StopFields->setParent(this);
			StopFields->hide();
			for (int index = 0; index < Outline->count(); ++index) {
				if (Outline->itemWidget(Outline->item(index)) != nullptr) {
					Outline->removeItemWidget(Outline->item(index));
					Outline->item(index)->setSizeHint({ });
				}
			}
		}
		if (Editing.value()) {
			BodyPositions[Editing] = Body->textCursor().position();
		}
		if (aOwnerChanged) {
			// Detach the native document before destroying another owner's private text.
			auto* blank = new QTextDocument{ Body };
			blank->setDocumentLayout(new QPlainTextDocumentLayout{ blank });
			Body->bind_document(blank);
			for (const auto& [id, document] : BodyDocuments) {
				static_cast<void>(id);
				delete document;
			}
			BodyDocuments.clear();
			BodyPositions.clear();
			Editing = { };
		}
		const auto block = QSignalBlocker{ Outline };
		const auto count = Shown.Draft ? Shown.Draft->Stops.size() : 0U;
		for (std::size_t index = 0; index < count; ++index) {
			const auto& stop  = Shown.Draft->Stops[index];
			const auto  row   = static_cast<int>(index);
			auto        found = row;
			while (found < Outline->count() && Outline->item(found)->data(Qt::UserRole).toULongLong() != stop.Id.value()) {
				++found;
			}
			if (found == Outline->count()) {
				auto* item = new QListWidgetItem;
				item->setFlags(item->flags() & ~Qt::ItemIsDropEnabled);
				item->setData(Qt::UserRole, QVariant::fromValue<qulonglong>(stop.Id.value()));
				Outline->insertItem(row, item);
			} else if (found != row) {
				Outline->insertItem(row, Outline->takeItem(found));
			}
			auto* item = Outline->item(row);
			// [[BPR-2014]], RFC-BPR-0106. The ring is the stop's acceptance, in
			// Review's words for a file: green Accepted, yellow otherwise.
			const auto acceptance = core::decide_tour_stop_acceptance(*Shown.Draft, stop).State;
			const auto state      = acceptance == core::tour_acceptance_state::accepted ? tr("Accepted") : acceptance == core::tour_acceptance_state::changed ? tr("Changed since accepted")
																																							  : tr("Not accepted yet");
			const auto title      = stop.Title.empty() ? tr("Untitled stop") : QString::fromStdString(stop.Title);
			// [[BPR-1593]]. The route draws the number in its ring; the row's
			// text stays "N. Title" for whoever reads it as text.
			item->setText(tr("%1. %2").arg(row + 1).arg(title));
			item->setData(Qt::DisplayRole, title);
			item->setData(number_role, QString::number(row + 1));
			item->setData(acceptance_role, static_cast<int>(acceptance));
			const auto* const range = stop.Mapping == core::tour_mapping::author_selected && stop.Mapped ? &*stop.Mapped : stop.Original ? &*stop.Original
				: stop.Mapped                                                                                                            ? &*stop.Mapped
																																		 : nullptr;
			auto              where = QString{ };
			auto              path  = QString{ };
			if (range != nullptr) {
				path  = QString::fromStdString(range->Path);
				where = range->First.Line == range->Last.Line ? QStringLiteral("%1:%2").arg(path.section(QLatin1Char{ '/' }, -1)).arg(range->First.Line + 1U)
															  : QStringLiteral("%1:%2–%3").arg(path.section(QLatin1Char{ '/' }, -1)).arg(range->First.Line + 1U).arg(range->Last.Line + 1U);
			} else if (stop.Destination) {
				path  = QString::fromStdString(stop.Destination->Path);
				where = QStringLiteral("%1:%2").arg(path.section(QLatin1Char{ '/' }, -1)).arg(stop.Destination->FirstLine + 1U);
			}
			item->setData(source_role, where);
			auto words = QString::fromStdString(stop.Body).simplified();
			item->setData(excerpt_role, words.left(240));
			item->setData(attention_role, false);
			item->setData(current_role, false);
			const auto spoken = tr("%1. %2. %3").arg(row + 1).arg(title, state);
			item->setData(Qt::AccessibleTextRole, spoken);
			item->setToolTip(spoken);
		}
		while (Outline->count() > static_cast<int>(count)) {
			delete Outline->takeItem(Outline->count() - 1);
		}
		// [[BPR-1930]]. The waiting structural parts stay marked on their stops.
		apply_route_marks();
		if (!selected_stop()) {
			Selected         = count ? Shown.Draft->Stops.front().Id : core::tour_stop_id{ };
			SelectionChanged = count != 0;
		}
		const auto* stop = selected_stop();
		StopFields->setEnabled(stop != nullptr && !Shown.Loading);
		UndoStructure->setEnabled(writer() && Shown.CanUndo);
		RedoStructure->setEnabled(writer() && Shown.CanRedo);
		update_stop_actions();
		if (!stop) {
			{
				const QSignalBlocker quiet{ Title };
				Title->clear();
			}
			Body->clear();
			Source->setText(tr("Select source in the comparison, then add a tour stop. You can keep writing the brief while source is unavailable."));
			Related->clear();
			Editing = { };
			view_stop(core::tour_stop_view_event::open);
			return;
		}
		const auto row = static_cast<int>(stop - Shown.Draft->Stops.data());
		Outline->setCurrentRow(row, QItemSelectionModel::NoUpdate);
		if (SelectionChanged) {
			Outline->clearSelection();
			Outline->item(row)->setSelected(true);
		}
		update_stop_actions();
		const bool changed = Editing != stop->Id;
		if (changed) {
			auto& document = BodyDocuments[stop->Id];
			if (!document) {
				document = new QTextDocument{ this };
				document->setDocumentLayout(new QPlainTextDocumentLayout{ document });
				// [[BPR-1925]] v002. The words start where they were read.
				document->setDocumentMargin(0);
				document->setPlainText(QString::fromStdString(stop->Body));
			}
			Body->bind_document(document);
			Editing = stop->Id;
		}
		if (changed || Shown.Refusal == core::tour_refusal::none) {
			if (Title->toPlainText() != QString::fromStdString(stop->Title)) {
				const QSignalBlocker quiet{ Title };
				if (Title->hasFocus()) {
					// Another presentation of the title keeps the author's caret.
					const auto caret = Title->textCursor().position();
					Title->setPlainText(QString::fromStdString(stop->Title));
					auto cursor = Title->textCursor();
					cursor.setPosition(std::min(caret, Title->document()->characterCount() - 1));
					Title->setTextCursor(cursor);
				} else {
					Title->setPlainText(QString::fromStdString(stop->Title));
				}
			}
			Body->present(stop->Body);
		}
		if (changed) {
			auto cursor = Body->textCursor();
			cursor.setPosition(std::min(BodyPositions[stop->Id], Body->document()->characterCount() - 1));
			Body->setTextCursor(cursor);
		}
		// [[BPR-1805]]. Another stop opens to read, unless it has nothing to
		// read yet; the open one keeps its mode, as a save presents it again.
		ReadTitle->setText(stop->Title.empty() ? tr("Untitled stop") : QString::fromStdString(stop->Title));
		ReadTitle->setForegroundRole(stop->Title.empty() ? QPalette::PlaceholderText : QPalette::WindowText);
		// [[BPR-1914]] v004. Its inline code reads as its own file's code.
		if (const auto& source = stop->Mapped ? stop->Mapped : stop->Original; source) {
			StopReader->set_inline_code_selector(source->Path);
		} else if (stop->Destination) {
			StopReader->set_inline_code_selector(stop->Destination->Path);
		}
		refresh_stop_reader();
		view_stop(core::tour_stop_view_event::open);
		// [[BPR-1783]]. A stop with no title yet, a new one above all, takes
		// the keyboard in its title; Tab goes on to the body.
		if (changed && stop->Title.empty() && StopView.Mode == core::tour_stop_view_mode::edit) {
			if (RefocusStop != nullptr) {
				RefocusStop = Title;
			} else if (StopFields->isAncestorOf(QApplication::focusWidget())) {
				Title->setFocus(Qt::OtherFocusReason);
			}
		}
		settle_new_stop_keyboard();
		const auto label = [](const core::tour_source_range& aSource) { return QStringLiteral("%1 · %2:%3–%4 · %5").arg(QString::fromStdString(aSource.Path), aSource.First.Side == core::diff_side::left ? QStringLiteral("base") : QStringLiteral("head")).arg(aSource.First.Line + 1U).arg(aSource.Last.Line + 1U).arg(QString::fromStdString(std::string{ core::canonical_hex(aSource.Commit).view() }).left(12)); };
		for (int index = 0; index < Outline->count(); ++index) {
			Outline->item(index)->setData(current_role, index == row);
		}
		Source->setText(stop->Original ? tr("Original: ") + label(*stop->Original) : tr("Source unavailable — your text remains editable."));
		if (!stop->Original && stop->Destination) {
			const auto& destination = *stop->Destination;
			Source->setText(QStringLiteral("%1 · %2–%3 · %4").arg(QString::fromStdString(destination.Path)).arg(destination.FirstLine + 1U).arg(destination.LastLine + 1U).arg(QString::fromStdString(std::string{ core::canonical_hex(destination.Commit).view() }).left(12)));
		}
		if (stop->Mapped) {
			Source->setText(Source->text() + tr("\nProposed mapping: ") + label(*stop->Mapped));
		}
		if (LocalWords && LocalWords->Source) {
			if (const auto words = LocalWords->Source(stop->Id); !words.isEmpty()) {
				Source->setText(words);
			}
		}
		const auto mapping = stop->Mapping == core::tour_mapping::exact_original ? tr("Exact original") : stop->Mapping == core::tour_mapping::unchanged_material ? tr("Moved with unchanged selected material")
			: stop->Mapping == core::tour_mapping::changed_material                                                                                               ? tr("Changed material")
			: stop->Mapping == core::tour_mapping::ambiguous                                                                                                      ? tr("Ambiguous")
			: stop->Mapping == core::tour_mapping::missing                                                                                                        ? tr("Missing")
			: stop->Mapping == core::tour_mapping::author_selected                                                                                                ? tr("Author-selected replacement")
																																								  : tr("Source unavailable");
		Source->setText(Source->text() + "\n" + mapping);
		const auto sourceStatus = core::project_tour_stop_status(*Shown.Draft, *stop);
		if (sourceStatus.SourceAttention) {
			Source->setText(Source->text() + tr("\nSource needs attention; retained source evidence is shown above."));
		}
		// [[BPR-1593]]. The source in the code's figures; what it means, on
		// request, and said only when something needs doing.
		{
			const auto details = Source->text();
			Source->setToolTip(details);
			const auto chip = Outline->item(row)->data(source_role).toString();
			SourceChip      = chip;
			paint_source_link();
			Source->setAccessibleName(chip.isEmpty() ? tr("Source unavailable") : tr("%1, show its lines in the code").arg(chip));
			Previous->setEnabled(row > 0);
			Next->setEnabled(row + 1 < Outline->count());
			Previous->setText(row > 0 ? tr("Stop %1").arg(row) : tr("Previous"));
			Next->setText(row + 1 < Outline->count() ? tr("Stop %1").arg(row + 2) : tr("Next"));
		}
		for (std::size_t index = 0; index < stop->Related.size(); ++index) {
			if (static_cast<int>(index) >= Related->count()) {
				Related->addItem(label(stop->Related[index]));
			} else {
				Related->item(static_cast<int>(index))->setText(label(stop->Related[index]));
			}
		}
		while (Related->count() > static_cast<int>(stop->Related.size())) {
			delete Related->takeItem(Related->count() - 1);
		}
		for (auto it = BodyDocuments.begin(); it != BodyDocuments.end();) {
			if (std::ranges::find(Shown.Draft->Stops, it->first, &core::tour_stop::Id) == Shown.Draft->Stops.end()) {
				delete it->second;
				BodyPositions.erase(it->first);
				it = BodyDocuments.erase(it);
			} else {
				++it;
			}
		}
	}
	void review_tour_editor::edit_stop()
	{
		if (Applying || !Dispatch || !selected_stop()) {
			return;
		}
		auto value  = *selected_stop();
		value.Title = Title->toPlainText().toUtf8().toStdString();
		value.Body  = Body->raw();
		EditingKind = core::tour_command_kind::edit_stop;
		Dispatch({ .Draft = Shown.Draft->Id, .Owner = Shown.Draft->Owner, .ExpectedRevision = Shown.Draft->Revision, .Kind = core::tour_command_kind::edit_stop, .Stop = value.Id, .Value = std::move(value) });
	}
	void review_tour_editor::view_stop(const core::tour_stop_view_event aEvent)
	{
		const auto* const stop  = selected_stop();
		const auto        title = Title->toPlainText().toUtf8().toStdString();
		// RFC-BPR-0133. A stop is written in the tour's tab alone.
		auto input = core::tour_stop_view_input{ .Stop = stop, .Event = aEvent, .Editable = writer() && Shown.Draft && !Shown.Loading && !Shown.Draft->ReadOnly, .Composing = composing() };
		if (stop != nullptr && Editing == stop->Id) {
			input.Held = core::tour_stop_held_text{ .Title = title, .Body = Body->raw() };
		}
		const auto before = StopView;
		StopView          = core::decide_tour_stop_view(StopView, input);
		if (before.Mode == core::tour_stop_view_mode::edit && StopView.Mode == core::tour_stop_view_mode::read && WritingCancel) {
			// The agent writes into the editor; reading, there is none to write into.
			WritingCancel();
		}
		if (before.Mode == core::tour_stop_view_mode::edit && StopView.Mode == core::tour_stop_view_mode::read && writer()) {
			// [[BPR-2679]]. The stop is no longer written: nothing picks lines for it.
			set_picking({ });
		}
		present_stop_view();
	}
	void review_tour_editor::present_stop_view()
	{
		if (StopReader == nullptr || ReadTitle == nullptr || EditStop == nullptr || SaveStop == nullptr) {
			return;
		}
		const bool writing = StopView.Mode == core::tour_stop_view_mode::edit;
		auto*      focused = QApplication::focusWidget();
		const bool inText  = focused != nullptr && (focused == Title || focused == Body || Body->isAncestorOf(focused));
		const bool onRead  = focused != nullptr && (focused == EditStop || focused == StopReader->rendered_view());
		Title->setVisible(writing);
		Body->setVisible(writing);
		// [[BPR-1936]]. Written: Cancel and Save at the foot, Pick new lines
		// on the row ([[BPR-2686]]); the pencil and Ready, next give way.
		SaveStop->setVisible(writing);
		CancelStop->setVisible(writing);
		// [[BPR-2676]]. The trash is the writer's at rest too. [[BPR-2679]]:
		// it leads the stop's actions in both, so it never changes place.
		RemoveStop->setVisible(writing || (writer() && Shown.Draft && !Shown.Draft->ReadOnly && !Shown.Loading));
		SaveStop->setDefault(writing);
		// [[BPR-2013]], RFC-BPR-0106. At rest a stop is for reading and going:
		// what changes it (Pick new lines, Enhance, its related sources)
		// is offered only while it is written.
		StopActions->setVisible(writing);
		Related->setVisible(writing && Related->count() > 0);
		StopActions->want(EditPickLines, writing);
		if (Retarget != nullptr) {
			// The route's and More's menus offer it only while written too.
			Retarget->setVisible(writing);
		}
		if (StopMagic != nullptr) {
			StopMagic->setVisible(writing);
		}
		ReadTitle->setVisible(!writing);
		StopReader->setVisible(!writing);
		if (StopLines != nullptr) {
			// Read or written, the stop keeps its own lines on its card.
			StopLines->setVisible(writer() && !StopLines->original_body().empty());
		}
		EditStop->setVisible(!writing && writer());
		if (writing && (!EditOrigin || EditOrigin->Stop != StopView.Stop)) {
			// What Cancel puts back: the stop as the editor opened on it.
			if (const auto* const stop = selected_stop(); stop != nullptr) {
				EditOrigin = stop_edit_origin{ .Stop = stop->Id, .Title = stop->Title, .Body = stop->Body };
			}
		} else if (!writing) {
			EditOrigin.reset();
		}
		refresh_complete();
		EditStop->setEnabled(Shown.Draft && !Shown.Loading && !Shown.Draft->ReadOnly);
		// The keyboard stays with the stop as it changes between read and written.
		if (writing && onRead) {
			if (const auto* stop = selected_stop(); stop != nullptr && stop->Title.empty()) {
				Title->setFocus(Qt::OtherFocusReason);
			} else {
				Body->setFocus(Qt::OtherFocusReason);
			}
		} else if (!writing && inText) {
			EditStop->setFocus(Qt::OtherFocusReason);
		}
		if (RefocusStop != nullptr && (RefocusStop == Title || RefocusStop == Body) && !writing) {
			RefocusStop = EditStop;
		}
	}
	void review_tour_editor::begin_stop_edit()
	{
		if (selected_stop() == nullptr || !writer()) {
			return;
		}
		if (StopReader->rendered_view()->hasFocus()) {
			EditStop->setFocus(Qt::OtherFocusReason);
		}
		const bool wasReading = StopView.Mode == core::tour_stop_view_mode::read;
		// [[BPR-1914]] v004. The pencil keeps the tour where it was while the
		// card grows the fields only an edit shows ([[BPR-2013]]).
		hold_scroll();
		view_stop(core::tour_stop_view_event::begin_edit);
		place_stop_card();
		if (wasReading && StopView.Mode == core::tour_stop_view_mode::edit && !Title->hasFocus() && !Body->hasFocus()) {
			(selected_stop()->Title.empty() ? static_cast<QWidget*>(Title) : static_cast<QWidget*>(Body))->setFocus(Qt::OtherFocusReason);
		}
	}
	void review_tour_editor::paint_source_link()
	{
		// [[BPR-2013]]. The file and lines, as a link in the theme's readable
		// link colour, that brings the stop's lines back.
		if (SourceChip.isEmpty()) {
			Source->setText(tr("Source unavailable — your text remains editable.").toHtmlEscaped());
			return;
		}
		Source->setText(QStringLiteral("<a href=\"stop\" style=\"color:%1;\">%2</a>").arg(readable_link_colour(palette()).name(), SourceChip.toHtmlEscaped()));
	}
	void review_tour_editor::save_stop_edit()
	{
		const auto* const stop = selected_stop();
		if (stop == nullptr) {
			return;
		}
		const auto id = stop->Id;
		finish_stop_edit();
		// [[BPR-2014]], RFC-BPR-0106. Save accepts the stop: the edit is the
		// author's, made with its code on screen.
		if (StopView.Mode == core::tour_stop_view_mode::read && Shown.Refusal == core::tour_refusal::none) {
			if (const auto* const now = selected_stop(); now != nullptr && now->Id == id && Shown.Draft && !core::tour_stop_accepted(*Shown.Draft, *now) && core::tour_stop_accept_need(*Shown.Draft, *now, Shown.ChangedFiles) == core::tour_accept_need::nothing) {
				accept_stop(id);
			}
		}
	}
	void review_tour_editor::finish_stop_edit()
	{
		if (selected_stop() == nullptr) {
			return;
		}
		view_stop(core::tour_stop_view_event::finish_edit);
		if (StopView.Mode == core::tour_stop_view_mode::edit) {
			show_notice(tr("This stop's text has not been saved yet, so it stays open. Your full text is retained."));
		}
		place_stop_card();
	}
	auto review_tour_editor::stop_update(const core::tour_stop_id aStop) const -> const core::tour_stop_update*
	{
		const auto found = std::ranges::find(HeadUpdate.Stops, aStop, &core::tour_stop_update::Stop);
		return found == HeadUpdate.Stops.end() ? nullptr : &*found;
	}
	void review_tour_editor::choose_stop(const core::tour_stop_id aStop, const core::tour_stop_choice aChoice)
	{
		if (!Dispatch || !Shown.Draft || Shown.Draft->ReadOnly || Shown.Loading || std::ranges::find(Shown.Draft->Stops, aStop, &core::tour_stop::Id) == Shown.Draft->Stops.end()) {
			return;
		}
		switch (aChoice) {
		case core::tour_stop_choice::keep_here:
			if (const auto command = core::prepare_tour_keep_here(*Shown.Draft, aStop, Shown.ChangedFiles)) {
				hold_scroll();
				Dispatch(*command);
			}
			return;
		case core::tour_stop_choice::pick_lines:
			// The stop, written, with its file in front: the code's menu
			// offers its lines to the stop being written (RFC-BPR-0133), and
			// returns to the tab with the stop still written.
			// [[BPR-2679]]. The owner, of this landing on a plain diff: no
			// idea what to do. The window says the mode over the code, with
			// the stop, what to do, Use these lines and Cancel
			// (`picking_lines`); the code's menu still offers the lines too.
			// [[BPR-2686]]. From the written stop's own row it stays as it
			// is written, unsaved words and all.
			if (stop_being_written() != aStop) {
				go_to_stop(aStop);
			}
			{
				const auto resting = StopView.Mode != core::tour_stop_view_mode::edit;
				begin_stop_edit();
				if (const auto* const stop = selected_stop(); stop != nullptr && stop->Id == aStop && StopView.Mode == core::tour_stop_view_mode::edit) {
					PickOpenedStop = resting;
					set_picking(aStop);
					trigger(tour_editor_action::navigate_stop);
				}
			}
			return;
		case core::tour_stop_choice::drop:   remove_stop(aStop); return;
		case core::tour_stop_choice::accept: accept_stop(aStop); return;
		case core::tour_stop_choice::edit:
			go_to_stop(aStop);
			begin_stop_edit();
			return;
		}
	}
	void review_tour_editor::present_head_update()
	{
		if (MovedNotice == nullptr) {
			return;
		}
		// A local draft's tour follows its candidates, not a pull request's
		// head, and says its own reasons (RFC-BPR-0108): none of this is its.
		const auto live   = Shown.Draft && !Shown.Loading && !Shown.Draft->ReadOnly && !LocalWords;
		auto       update = live ? core::plan_tour_head_update(*Shown.Draft) : core::tour_head_update{ };
		Blockers          = live ? core::decide_tour_publish_blockers(*Shown.Draft) : core::tour_publish_blockers{ };
		if (PublicationJump != nullptr) {
			const auto blocker = std::ranges::find(Blockers.Stops, Blockers.First, &core::tour_publish_blocker::Stop);
			PublicationJump->setVisible(blocker != Blockers.Stops.end());
			if (blocker != Blockers.Stops.end()) {
				PublicationJump->setText(tr("Go to stop %1").arg(blocker->Number));
				PublicationJump->setToolTip(tr("Stop %1: %2").arg(blocker->Number).arg(QString::fromStdString(blocker->Words)));
			}
		}
		const auto published = live && Shown.Draft->Remote.has_value();
		const auto asks      = [](const core::tour_head_update& aUpdate) { return aUpdate.Moved && (aUpdate.Following != 0U || aUpdate.Deciding != 0U || aUpdate.Uncompared != 0U); };
		const auto shown     = writer() && asks(update);
		const auto same      = update == HeadUpdate;
		// A push brings the notice while the author is somewhere down the
		// tour: it is owed one look, taken when the tab can show it.
		MovedArrived = asks(update) && (MovedArrived || !asks(HeadUpdate));
		HeadUpdate   = std::move(update);
		MovedNotice->setVisible(shown);
		if (shown && MovedArrived) {
			MovedArrived = false;
			reveal_moved_notice();
		}
		if (!shown || (same && !FixDirty && !MovedTitle->text().isEmpty())) {
			if (!shown) {
				MovedTitle->clear();
			}
			return;
		}
		FixDirty = false;
		// [[BPR-2679]]. Fix with the agent, for the stops that need the
		// author: offered while none is proposed, Stop while it runs, and
		// Accept all once its proposal waits.
		const auto  request  = core::plan_tour_fix_request(*Shown.Draft);
		const auto* proposal = FixView.Proposal && FixView.Proposal->Head == HeadUpdate.Current ? &*FixView.Proposal : nullptr;
		const auto  usable   = proposal != nullptr ? core::acceptable_fixes(*Shown.Draft, *proposal) : std::vector<core::tour_stop_id>{ };
		const auto  ready    = AgentReadiness == agent_setup_readiness::ready;
		MovedFix->setText(QString::fromStdString(core::tour_fix_action_words(request, agent_short_name(FixView.Agent).toStdString())));
		MovedFix->setVisible(TourFixStart != nullptr && !request.Stops.empty() && !FixView.Running && usable.empty());
		MovedFix->setEnabled(ready);
		MovedFix->setToolTip(ready ? QString::fromUtf8(core::tour_fix_action_detail()) : agent_unavailable_reason());
		MovedFix->setAccessibleDescription(MovedFix->toolTip());
		MovedFixStop->setVisible(FixView.Running);
		MovedFixAll->setVisible(usable.size() > 1U);
		MovedFixAll->setText(QString::fromStdString(core::tour_fix_accept_all_words(usable.size())));
		MovedFixAll->setToolTip(tr("Accept every proposed stop below as it reads there. One step; %1 takes it back.").arg(QKeySequence{ QKeySequence::Undo }.toString(QKeySequence::NativeText)));
		// One default in the notice: what the author most likely wants next.
		MovedFixAll->setDefault(MovedFixAll->isVisibleTo(MovedNotice));
		MovedFix->setDefault(!MovedFixAll->isDefault() && MovedFix->isVisibleTo(MovedNotice));
		MovedFollow->setDefault(!MovedFixAll->isDefault() && !MovedFix->isDefault());
		const auto status = FixView.Running ? tr("%1 is finding these stops' code at the new head\u2026 Nothing changes until you accept what it proposes.").arg(FixView.Agent.isEmpty() ? tr("The agent") : agent_short_name(FixView.Agent))
			: proposal != nullptr           ? QString::fromStdString(core::tour_fix_summary(*proposal))
											: FixView.Ended;
		MovedFixStatus->setText(status);
		MovedFixStatus->setVisible(!status.isEmpty());
		MovedTitle->setText(QString::fromStdString(core::tour_head_update_title(*Shown.Draft, HeadUpdate)));
		MovedDetail->setText(QString::fromStdString(core::tour_head_update_detail(HeadUpdate)));
		MovedNotice->setAccessibleDescription(MovedTitle->text() + QStringLiteral(". ") + MovedDetail->text());
		MovedFollow->setVisible(HeadUpdate.Following != 0U);
		auto* const rows = static_cast<QVBoxLayout*>(MovedStops->layout());
		MovedFixCode.clear();
		while (auto* const item = rows->takeAt(0)) {
			if (item->widget() != nullptr) {
				item->widget()->hide();
				item->widget()->deleteLater();
			}
			delete item;
		}
		auto any = false;
		for (const auto& stop : HeadUpdate.Stops) {
			if (stop.Standing != core::tour_stop_standing::changed && stop.Standing != core::tour_stop_standing::gone) {
				continue;
			}
			any               = true;
			const auto  id    = QString::number(stop.Stop.value());
			auto* const row   = new QWidget{ MovedStops };
			auto* const lines = new QVBoxLayout{ row };
			lines->setContentsMargins(0, 0, 0, 0);
			lines->setSpacing(4);
			row->setObjectName(QStringLiteral("tourMovedStop") + id);
			const auto  name  = tr("Stop %1 \u201C%2\u201D").arg(stop.Number).arg(stop.Title.empty() ? tr("Untitled stop") : QString::fromStdString(stop.Title));
			const auto  state = QString::fromStdString(core::tour_stop_standing_words(stop));
			auto* const title = new QLabel{ row };
			title->setObjectName(QStringLiteral("tourMovedGo") + id);
			title->setTextFormat(Qt::RichText);
			title->setWordWrap(true);
			title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
			title->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
			title->setText(QStringLiteral("<a href=\"stop\" style=\"color:%1;\">%2</a> &nbsp;%3").arg(readable_link_colour(palette()).name(), name.toHtmlEscaped(), state.toHtmlEscaped()));
			title->setAccessibleName(name + QStringLiteral(". ") + state);
			connect(title, &QLabel::linkActivated, this, [this, target = stop.Stop] {
				go_to_stop(target);
				if (Outline->currentItem() != nullptr) {
					Outline->scrollToItem(Outline->currentItem());
				}
			});
			lines->addWidget(title);
			const auto* const fix = proposal != nullptr ? [&]() -> const core::tour_stop_fix* {
				const auto found = std::ranges::find(proposal->Stops, stop.Stop, &core::tour_stop_fix::Stop);
				return found != proposal->Stops.end() && std::ranges::find(usable, stop.Stop) != usable.end() ? &*found : nullptr;
			}()
															 : nullptr;
			const auto* const unplaced = proposal != nullptr ? [&]() -> const core::tour_unplaced_stop* {
				const auto found = std::ranges::find(proposal->Unplaced, stop.Stop, &core::tour_unplaced_stop::Stop);
				return found != proposal->Unplaced.end() ? &*found : nullptr;
			}()
				: nullptr;
			auto* const move = new QLabel{ QString::fromStdString(fix != nullptr ? core::tour_fix_move_words(*fix) : core::tour_stop_move_words(stop)), row };
			move->setObjectName(QStringLiteral("tourMovedPlace") + id);
			move->setTextFormat(Qt::PlainText);
			move->setWordWrap(true);
			move->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
			move->setFont(code_font_of(font()));
			lines->addWidget(move);
			if (unplaced != nullptr) {
				auto* const why = new QLabel{ row };
				why->setObjectName(QStringLiteral("tourMovedUnplaced") + id);
				why->setTextFormat(Qt::PlainText);
				why->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
				why->setWordWrap(true);
				why->setText(QString::fromStdString(core::tour_unplaced_words(*unplaced)));
				why->setForegroundRole(QPalette::PlaceholderText);
				lines->addWidget(why);
			}
			if (fix != nullptr) {
				// [[BPR-2679]]. The agent's proposal for this stop, whole: its
				// new place (above), the code there, what its explanation
				// says now and would say, then Accept and Discard. RFC-BPR-0106:
				// Accept here is the author's own acceptance of the stop.
				row->setProperty("tourFixProposed", true);
				// The policy first: a label's wrapping sets its height for its
				// width in the policy, which a policy set after would undo.
				const auto words = [row](const QString& aText, const QString& aName, const bool aQuiet) {
					auto* const label = new QLabel{ row };
					label->setObjectName(aName);
					label->setTextFormat(Qt::PlainText);
					label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
					label->setWordWrap(true);
					label->setText(aText);
					if (aQuiet) {
						label->setForegroundRole(QPalette::PlaceholderText);
					}
					return label;
				};
				const auto quiet = [&words](const QString& aText, const QString& aName) { return words(aText, aName, true); };
				// The window's link to the code at the proposed place, at the
				// head the proposal is for.
				const auto at = static_cast<std::size_t>(fix - FixView.Proposal->Stops.data());
				if (const auto link = at < FixView.Code.size() ? FixView.Code[at] : std::string{ }; !link.empty()) {
					auto* const code = new markdown_body_view{ row };
					code->setObjectName(QStringLiteral("tourMovedFixCode") + id);
					code->setAccessibleName(tr("The code at stop %1's proposed place").arg(stop.Number));
					code->set_in_place(true);
					dress_reader(*code);
					MovedFixCode.emplace_back(code);
					// The code arrives after the row is laid out: its holder
					// takes the height then.
					auto* const holder = new reader_host{ code, row };
					code->set_body(link + "\n", "tour-fix-code-" + id.toStdString());
					lines->addWidget(holder);
				}
				lines->addWidget(quiet(QString::fromStdString(core::tour_fix_text_words(*fix)), QStringLiteral("tourMovedFixText") + id));
				if (fix->Before != fix->After) {
					// Before over After, each beside its name: the words that
					// would go are quiet, the words that would stand are not.
					auto* const pair = new QGridLayout;
					pair->setContentsMargins(0, 0, 0, 0);
					pair->setHorizontalSpacing(10);
					pair->setVerticalSpacing(4);
					pair->setColumnStretch(1, 1);
					const auto named = [&](const QString& aText, const QString& aName) {
						auto* const label = new QLabel{ aText, row };
						label->setObjectName(aName);
						label->setTextFormat(Qt::PlainText);
						label->setForegroundRole(QPalette::PlaceholderText);
						return label;
					};
					auto* const before = quiet(QString::fromStdString(fix->Before), QStringLiteral("tourMovedFixBefore") + id);
					auto* const after  = words(QString::fromStdString(fix->After), QStringLiteral("tourMovedFixAfter") + id, false);
					before->setAccessibleName(tr("Stop %1's explanation now").arg(stop.Number));
					after->setAccessibleName(tr("Stop %1's proposed explanation").arg(stop.Number));
					pair->addWidget(named(tr("Before"), QStringLiteral("tourMovedFixBeforeLabel") + id), 0, 0, Qt::AlignTop);
					pair->addWidget(before, 0, 1);
					pair->addWidget(named(tr("After"), QStringLiteral("tourMovedFixAfterLabel") + id), 1, 0, Qt::AlignTop);
					pair->addWidget(after, 1, 1);
					lines->addLayout(pair);
				}
				auto* const decide = new detail::wrapping_row{ nullptr, 6, 6 };
				decide->set_last_trails(false);
				auto* const accept = new QPushButton{ tr("Accept"), row };
				accept->setObjectName(QStringLiteral("tourMovedFixAccept") + id);
				accept->setAttribute(Qt::WA_LayoutUsesWidgetRect);
				accept->setDefault(usable.size() == 1U);
				accept->setAccessibleName(tr("Accept the proposal for %1").arg(name));
				accept->setToolTip(std::ranges::any_of(Shown.Draft->Stops, [&stop](const core::tour_stop& aStop) { return aStop.Id == stop.Stop && aStop.Remote.has_value(); }) ? tr("Put this stop on these lines with this explanation, accepted. Publishing the update writes it there and links it with its earlier comment, which stays. %1 takes it back.").arg(QKeySequence{ QKeySequence::Undo }.toString(QKeySequence::NativeText))
																																												: tr("Put this stop on these lines with this explanation, accepted. %1 takes it back.").arg(QKeySequence{ QKeySequence::Undo }.toString(QKeySequence::NativeText)));
				connect(accept, &QPushButton::clicked, this, [this, target = stop.Stop] { decide_fix({ target }, core::tour_fix_decision::accepted); }, Qt::QueuedConnection);
				decide->addWidget(accept);
				auto* const discard = new quiet_push_button{ tr("Discard"), row };
				discard->setObjectName(QStringLiteral("tourMovedFixDiscard") + id);
				discard->setAttribute(Qt::WA_LayoutUsesWidgetRect);
				discard->setAccessibleName(tr("Discard the proposal for %1").arg(name));
				discard->setToolTip(tr("Leave this stop as it is. Keep, pick lines or drop it yourself."));
				connect(discard, &QPushButton::clicked, this, [this, target = stop.Stop] { decide_fix({ target }, core::tour_fix_decision::discarded); }, Qt::QueuedConnection);
				decide->addWidget(discard);
				lines->addLayout(decide);
				rows->addWidget(row);
				continue;
			}
			// One group: the choices side by side, nothing between them.
			auto* const choices = new detail::wrapping_row{ nullptr, 6, 6 };
			choices->set_last_trails(false);
			for (const auto choice : stop.Choices) {
				const auto   words   = QString::fromUtf8(choice == core::tour_stop_choice::keep_here ? core::tour_stop_keep_words(stop) : core::tour_stop_choice_words(choice));
				QPushButton* control = choice == core::tour_stop_choice::keep_here ? new QPushButton{ words, row } : static_cast<QPushButton*>(new quiet_push_button{ words, row });
				control->setObjectName(QStringLiteral("tourMoved%1%2").arg(choice == core::tour_stop_choice::keep_here ? QStringLiteral("Keep") : choice == core::tour_stop_choice::pick_lines ? QStringLiteral("Pick")
																																															   : QStringLiteral("Drop"),
																		   id));
				control->setAttribute(Qt::WA_LayoutUsesWidgetRect);
				control->setToolTip(QString::fromUtf8(core::tour_stop_choice_detail(choice, published && std::ranges::any_of(Shown.Draft->Stops, [&stop](const core::tour_stop& aStop) { return aStop.Id == stop.Stop && aStop.Remote.has_value(); }))));
				control->setAccessibleName(words + QStringLiteral(" \u2014 ") + name);
				if (choice == core::tour_stop_choice::drop) {
					// [[BPR-2679]]. Dropping a stop asks, as its trash does;
					// Shift, read at the press, skips the question.
					connect(control, &QPushButton::clicked, this, [this, target = stop.Stop, held = QPointer{ control }] {
						const auto shift = QGuiApplication::keyboardModifiers().testFlag(Qt::ShiftModifier);
						QMetaObject::invokeMethod(this, [this, target, held, shift] { ask_remove_stop(target, held, shift); }, Qt::QueuedConnection);
					});
				} else {
					connect(control, &QPushButton::clicked, this, [this, target = stop.Stop, choice] { choose_stop(target, choice); }, Qt::QueuedConnection);
				}
				choices->addWidget(control);
			}
			lines->addLayout(choices);
			rows->addWidget(row);
		}
		MovedStops->setVisible(any);
	}
	void review_tour_editor::remove_stop(const core::tour_stop_id aStop)
	{
		if (!Dispatch || !Shown.Draft || Shown.Draft->ReadOnly || Shown.Loading || std::ranges::find(Shown.Draft->Stops, aStop, &core::tour_stop::Id) == Shown.Draft->Stops.end()) {
			return;
		}
		if (Shown.Refusal == core::tour_refusal::bounds) {
			show_notice(tr("Shorten the unsaved text or use native Undo before arranging stops. Your full text is retained."));
			return;
		}
		const auto number = static_cast<int>(std::ranges::find(Shown.Draft->Stops, aStop, &core::tour_stop::Id) - Shown.Draft->Stops.begin()) + 1;
		hold_scroll();
		Dispatch({ .Draft = Shown.Draft->Id, .Owner = Shown.Draft->Owner, .ExpectedRevision = Shown.Draft->Revision, .Kind = core::tour_command_kind::remove, .Stop = aStop, .Selection = { aStop } });
		if (Shown.Refusal == core::tour_refusal::none) {
			show_notice(tr("Removed stop %1. %2 brings it back.").arg(number).arg(QKeySequence{ QKeySequence::Undo }.toString(QKeySequence::NativeText)));
		}
	}
	/// [[BPR-2679]]. A trash or Drop stop was pressed: the core says whether
	/// to ask, and words the question; it opens at the control pressed, so
	/// answering it needs no travel, with Keep under the keyboard.
	void review_tour_editor::ask_remove_stop(const core::tour_stop_id aStop, QWidget* const aAnchor, const bool aShiftHeld)
	{
		if (!Dispatch || !Shown.Draft || Shown.Draft->ReadOnly || Shown.Loading) {
			return;
		}
		if (RemoveQuestion != nullptr) {
			RemoveQuestion->close();
		}
		if (core::decide_tour_remove(aShiftHeld) == core::tour_remove_gesture::at_once) {
			remove_stop(aStop);
			return;
		}
		const auto question = core::plan_tour_remove_question(*Shown.Draft, aStop, QKeySequence{ QKeySequence::Undo }.toString(QKeySequence::NativeText).toStdString());
		if (!question) {
			return;
		}
		auto* const menu = new QMenu{ this };
		menu->setObjectName(QStringLiteral("tourStopRemoveQuestion"));
		menu->setAttribute(Qt::WA_DeleteOnClose);
		menu->setToolTipsVisible(true);
		menu->setAccessibleName(QString::fromStdString(question->Question));
		menu->setAccessibleDescription(QString::fromStdString(question->Detail));
		auto* const asks = menu->addAction(QString::fromStdString(question->Question));
		asks->setObjectName(QStringLiteral("tourStopRemoveAsk"));
		asks->setEnabled(false);
		auto* const detail = menu->addAction(QString::fromStdString(question->Detail));
		detail->setObjectName(QStringLiteral("tourStopRemoveDetail"));
		detail->setEnabled(false);
		menu->addSeparator();
		auto* const yes = menu->addAction(QString::fromStdString(question->Remove));
		yes->setObjectName(QStringLiteral("tourStopRemoveYes"));
		yes->setToolTip(QString::fromStdString(question->Detail));
		auto* const keep = menu->addAction(QString::fromStdString(question->Keep));
		keep->setObjectName(QStringLiteral("tourStopRemoveKeep"));
		// Posted: removing the stop takes away the control the menu hangs on.
		connect(yes, &QAction::triggered, this, [this, aStop] { remove_stop(aStop); }, Qt::QueuedConnection);
		menu->setActiveAction(keep);
		RemoveQuestion = menu;
		menu->popup(aAnchor != nullptr ? aAnchor->mapToGlobal(QPoint{ 0, aAnchor->height() }) : QCursor::pos());
	}
	auto review_tour_editor::remove_question() const -> QMenu* { return RemoveQuestion; }

	void review_tour_editor::set_picking(const core::tour_stop_id aStop)
	{
		if (PickingStop == aStop) {
			return;
		}
		PickingStop = aStop;
		if (aStop.value() == 0U) {
			PickOpenedStop = false;
		}
		if (LinePickObserver) {
			LinePickObserver();
		}
	}
	auto review_tour_editor::picking_lines() const -> std::optional<core::tour_stop_id>
	{
		const auto written = stop_being_written();
		return PickingStop.value() != 0U && written && *written == PickingStop ? written : std::nullopt;
	}
	void review_tour_editor::cancel_line_pick()
	{
		if (PickingStop.value() == 0U) {
			return;
		}
		const auto* const stop   = selected_stop();
		const auto        ours   = stop != nullptr && stop->Id == PickingStop;
		const auto        opened = PickOpenedStop;
		set_picking({ });
		if (!ours || !opened) {
			// A stop the author was writing already stays written.
			return;
		}
		// The stop reads as it did before Pick new lines: at once in the
		// tab, or when the tab comes back in front of the code.
		if (writer()) {
			cancel_stop_edit();
		} else {
			WrittenWhenLeft = { };
		}
	}
	void review_tour_editor::finish_line_pick()
	{
		if (PickingStop.value() == 0U) {
			return;
		}
		const auto* const stop   = selected_stop();
		const auto        ours   = stop != nullptr && stop->Id == PickingStop;
		const auto        id     = PickingStop;
		const auto        opened = PickOpenedStop;
		const auto        number = ours ? static_cast<int>(stop - Shown.Draft->Stops.data()) + 1 : 0;
		set_picking({ });
		if (!ours || !opened) {
			// A stop the author was writing already stays written, on its
			// new lines; Save accepts it.
			return;
		}
		// The author chose these lines with the code on screen: the stop is
		// kept and accepted there, as Save does (RFC-BPR-0106), at once in
		// the tab or with the code still in front of it.
		if (writer()) {
			if (StopView.Mode == core::tour_stop_view_mode::edit) {
				save_stop_edit();
			}
		} else {
			WrittenWhenLeft = { };
			if (const auto* const now = selected_stop(); now != nullptr && now->Id == id && Shown.Refusal == core::tour_refusal::none && !core::tour_stop_accepted(*Shown.Draft, *now)
				&& core::tour_stop_accept_need(*Shown.Draft, *now, Shown.ChangedFiles) == core::tour_accept_need::nothing) {
				accept_stop(id);
			}
		}
		if (Shown.Refusal == core::tour_refusal::none) {
			show_notice(tr("Stop %1 is on its new lines. %2 takes that back.").arg(number).arg(QKeySequence{ QKeySequence::Undo }.toString(QKeySequence::NativeText)));
		}
	}

	void review_tour_editor::set_tour_fix_dispatch(std::function<void()> aStart, std::function<void(const std::vector<core::tour_stop_id>&, core::tour_fix_decision)> aDecided)
	{
		TourFixStart   = std::move(aStart);
		TourFixDecided = std::move(aDecided);
		FixDirty       = true;
		present_head_update();
	}
	void review_tour_editor::present_tour_fix(tour_fix_view aView)
	{
		if (FixView == aView) {
			return;
		}
		FixView  = std::move(aView);
		FixDirty = true;
		present_head_update();
	}
	/// [[BPR-2679]]. Accept or Discard on proposed stops. An Accept is one
	/// edit the core makes for all of them; the window's proposal then
	/// learns what was decided.
	void review_tour_editor::decide_fix(const std::vector<core::tour_stop_id>& aStops, const core::tour_fix_decision aDecision)
	{
		if (!Dispatch || !Shown.Draft || Shown.Loading || !FixView.Proposal || aStops.empty()) {
			return;
		}
		if (aDecision == core::tour_fix_decision::accepted) {
			const auto command = core::prepare_tour_fix_accept(*Shown.Draft, *FixView.Proposal, aStops, Shown.ChangedFiles);
			if (!command) {
				show_notice(tr("The tour changed since this was proposed, so it can't be applied. Nothing changed."));
				return;
			}
			const auto revision = Shown.Draft->Revision;
			hold_scroll();
			Dispatch(*command);
			if (!Shown.Draft || Shown.Draft->Revision == revision || Shown.Refusal != core::tour_refusal::none) {
				show_notice(tr("This proposal could not be applied. Nothing changed."));
				return;
			}
			show_notice(aStops.size() == 1U ? tr("Accepted the proposed stop. %1 takes it back.").arg(QKeySequence{ QKeySequence::Undo }.toString(QKeySequence::NativeText))
											: tr("Accepted %1 proposed stops. %2 takes them back.").arg(aStops.size()).arg(QKeySequence{ QKeySequence::Undo }.toString(QKeySequence::NativeText)));
		}
		if (TourFixDecided) {
			TourFixDecided(aStops, aDecision);
		}
	}

	void review_tour_editor::cancel_stop_edit()
	{
		const auto* const stop = selected_stop();
		if (stop == nullptr || StopView.Mode != core::tour_stop_view_mode::edit) {
			return;
		}
		if (EditOrigin && EditOrigin->Stop == stop->Id && (EditOrigin->Title != stop->Title || EditOrigin->Body != stop->Body || Title->toPlainText().toUtf8().toStdString() != EditOrigin->Title || Body->raw() != EditOrigin->Body)) {
			// The editors take the text back, and the draft with them, as one edit.
			{
				const QSignalBlocker quietTitle{ Title };
				const QSignalBlocker quietBody{ Body };
				Title->setPlainText(QString::fromStdString(EditOrigin->Title));
				Body->present(EditOrigin->Body);
			}
			edit_stop();
		}
		finish_stop_edit();
	}
	void review_tour_editor::structural(core::tour_command_kind aKind, std::size_t aPosition)
	{
		if (!Dispatch || !selected_stop()) {
			return;
		}
		if (Shown.Refusal == core::tour_refusal::bounds) {
			show_notice(tr("Shorten the unsaved text or use native Undo before arranging stops. Your full text is retained."));
			return;
		}
		const bool grouped   = aKind == core::tour_command_kind::move || aKind == core::tour_command_kind::duplicate || aKind == core::tour_command_kind::merge_next || aKind == core::tour_command_kind::remove;
		auto       selection = grouped ? selected_stops() : std::vector<core::tour_stop_id>{ };
		// [[BPR-1936]]. The open stop is what an empty selection means: the
		// route can show a stop open with no row selected.
		if (grouped && selection.empty() && aKind != core::tour_command_kind::merge_next) {
			selection.push_back(Selected);
		}
		if (grouped && selection.empty()) {
			return;
		}
		Dispatch({ .Draft = Shown.Draft->Id, .Owner = Shown.Draft->Owner, .ExpectedRevision = Shown.Draft->Revision, .Kind = aKind, .Stop = Selected, .Position = aPosition, .Selection = selection });
		if (aKind == core::tour_command_kind::move && Shown.Refusal == core::tour_refusal::none) {
			select_stops(selection);
		}
	}
	auto review_tour_editor::selected_stops() const -> std::vector<core::tour_stop_id>
	{
		std::vector<core::tour_stop_id> result;
		for (int row = 0; row < Outline->count(); ++row) {
			const auto* item = Outline->item(row);
			if (item->isSelected()) {
				result.emplace_back(item->data(Qt::UserRole).toULongLong());
			}
		}
		return result;
	}
	void review_tour_editor::select_stops(const std::vector<core::tour_stop_id>& aStops)
	{
		const QSignalBlocker block{ Outline };
		for (int row = 0; row < Outline->count(); ++row) {
			auto* item = Outline->item(row);
			item->setSelected(std::ranges::any_of(aStops, [&](auto aId) { return aId.value() == item->data(Qt::UserRole).toULongLong(); }));
		}
		update_stop_actions();
	}
	void review_tour_editor::update_stop_actions()
	{
		const auto selection = selected_stops();
		// [[BPR-1936]], owner: "'Remove' for a stop appears inconsistently in
		// the context menu". It was disabled whenever no row was selected
		// (a stop opened by the host or the keyboard is current, not
		// selected) and after any refused command, such as Ready refused.
		// Only unsaved text past the limit, a read-only or loading draft,
		// or no stop at all now holds it back.
		// RFC-BPR-0133. The route's operations and their keys are the
		// writer's: the follower changes nothing.
		for (auto* const action : Outline->actions()) {
			action->setEnabled(writer());
		}
		const bool editable = writer() && Shown.Draft && !Shown.Draft->ReadOnly && !Shown.Loading && Shown.Refusal != core::tour_refusal::bounds;
		const bool any      = !selection.empty() || selected_stop() != nullptr;
		DuplicateStops->setEnabled(editable && any);
		RemoveStops->setEnabled(editable && any);
		if (RemoveStop != nullptr) {
			RemoveStop->setEnabled(editable && selected_stop() != nullptr);
		}
		bool adjacent = selection.size() >= 2;
		if (adjacent && Shown.Draft) {
			const auto first = std::ranges::find(Shown.Draft->Stops, selection.front(), &core::tour_stop::Id);
			const auto last  = std::ranges::find(Shown.Draft->Stops, selection.back(), &core::tour_stop::Id);
			adjacent         = first != Shown.Draft->Stops.end() && last != Shown.Draft->Stops.end() && static_cast<std::size_t>(last - first + 1) == selection.size();
		}
		MergeStops->setEnabled(editable && adjacent);
	}
	void review_tour_editor::move_selection(int aOffset)
	{
		const auto selection = selected_stops();
		if (selection.empty() || !Shown.Draft) {
			return;
		}
		const auto first    = std::ranges::find(Shown.Draft->Stops, selection.front(), &core::tour_stop::Id);
		const auto position = first - Shown.Draft->Stops.begin() + aOffset;
		if (position >= 0 && static_cast<std::size_t>(position) <= Shown.Draft->Stops.size() - selection.size()) {
			structural(core::tour_command_kind::move, static_cast<std::size_t>(position));
		}
	}
	void review_tour_editor::next_changed_stop()
	{
		if (!Shown.Draft) {
			return;
		}
		const auto& stops   = Shown.Draft->Stops;
		const auto  current = std::ranges::find(stops, Selected, &core::tour_stop::Id);
		const auto  start   = current == stops.end() ? 0U : static_cast<std::size_t>(current - stops.begin() + 1);
		for (std::size_t offset = 0; offset < stops.size(); ++offset) {
			const auto index   = (start + offset) % stops.size();
			const bool changed = std::ranges::any_of(Shown.Draft->ObservedChanges, [&](const auto& aChange) { return aChange.Stop == stops[index].Id && aChange.Kind != core::tour_change_kind::removed; });
			if (changed) {
				// [[BPR-2013]]. go_to_stop shows its code even when it is current.
				go_to_stop(stops[index].Id);
				return;
			}
		}
	}

	void review_tour_editor::next_stop(int aOffset)
	{
		const auto row = Outline->currentRow() + aOffset;
		if (row >= 0 && row < Outline->count()) {
			Outline->setCurrentRow(row, QItemSelectionModel::ClearAndSelect);
		}
	}
	// [[BPR-2599]]. The drawer's 280, grown with the font as the drawer's
	// floor is, here and in the tour's tab.
	auto review_tour_editor::minimumSizeHint() const -> QSize { return { font_widened_width(*this, 280), 240 }; }

	void review_tour_editor::set_publication_dispatch(std::function<void()> aDispatch) { PublicationDispatch = std::move(aDispatch); }
	void review_tour_editor::set_excerpt_source(std::function<std::optional<tour_excerpt>(const core::tour_source_range&)> aSource)
	{
		ExcerptSource = std::move(aSource);
		refresh_excerpt();
	}

	void review_tour_editor::set_writing_offered(const bool aOffered)
	{
		if (WritingOffered == aOffered) {
			return;
		}
		WritingOffered = aOffered;
		apply_face();
	}

	void review_tour_editor::set_edit_tour_dispatch(std::function<void()> aDispatch) { EditTourDispatch = std::move(aDispatch); }

	void review_tour_editor::set_close_dispatch(std::function<void()> aDispatch) { CloseDispatch = std::move(aDispatch); }

	auto review_tour_editor::stop_being_written() const -> std::optional<core::tour_stop_id>
	{
		const auto* const stop = selected_stop();
		if (stop == nullptr) {
			return std::nullopt;
		}
		if (writer()) {
			return StopView.Mode == core::tour_stop_view_mode::edit ? std::optional{ stop->Id } : std::nullopt;
		}
		return WrittenWhenLeft.value() != 0U && WrittenWhenLeft == stop->Id ? std::optional{ stop->Id } : std::nullopt;
	}

	void review_tour_editor::reveal_open_stop()
	{
		if (!writer() || Outline == nullptr) {
			return;
		}
		// The cards take their sizes over a turn or two of the event loop.
		for (const auto delay : { 0, 80 }) {
			QTimer::singleShot(delay, this, [this] {
				auto* const card = writer() && Outline->currentItem() != nullptr ? Outline->itemWidget(Outline->currentItem()) : nullptr;
				if (card != nullptr && !MovedReveal) {
					HeldScroll.reset();
					RouteScroll->ensureWidgetVisible(card, 0, 24);
				}
			});
		}
	}

	void review_tour_editor::reveal_moved_notice()
	{
		// The notice and the cards take their sizes over a turn or two; until
		// they have, the open stop does not take the view back.
		MovedReveal = true;
		for (const auto delay : { 0, 80, 160 }) {
			QTimer::singleShot(delay, this, [this, last = delay == 160] {
				MovedReveal = MovedReveal && !last;
				if (!MovedNotice->isVisible()) {
					return;
				}
				HeldScroll.reset();
				// From the tab's top when the notice fits under it, else from its own.
				const auto top = MovedNotice->mapTo(RouteScroll->widget(), QPoint{ }).y();
				RouteScroll->verticalScrollBar()->setValue(top + MovedNotice->height() <= RouteScroll->viewport()->height() ? 0 : std::max(0, top - 8));
			});
		}
	}

	void review_tour_editor::apply_face()
	{
		// RFC-BPR-0133. What only one face has: the writer's controls are the
		// document's, and the steps and Edit tour are the follower's.
		const auto follow                                             = !writer();
		static_cast<route_delegate*>(Outline->itemDelegate())->Follow = follow;
		static_cast<tour_outline*>(Outline)->Follow                   = follow;
		Outline->setDragDropMode(follow ? QAbstractItemView::NoDragDrop : QAbstractItemView::InternalMove);
		TourAgentPanel->setVisible(!follow);
		OutlineTools->setVisible(!follow);
		for (auto* const chat : ChatButtons) {
			chat->setVisible(!follow);
		}
		Previous->setVisible(follow);
		Next->setVisible(follow);
		EditTour->setVisible(follow && WritingOffered && Shown.Draft && !Shown.Loading && !Shown.Draft->ReadOnly);
		// Nothing is written in the follower: what was typed stays, read,
		// and the stop that was being written is written again when the tab
		// comes back. An unwritten stop opens to be written there, as ever.
		if (follow) {
			WrittenWhenLeft = StopView.Mode == core::tour_stop_view_mode::edit ? StopView.Stop : core::tour_stop_id{ };
			// [[BPR-2686]]. Cancel, back in the tab, still puts back the stop
			// as its edit began, not as it was when the code came in front.
			if (WrittenWhenLeft.value() != 0U && EditOrigin && EditOrigin->Stop == WrittenWhenLeft) {
				OriginWhenLeft = EditOrigin;
			}
		}
		const auto resume = !follow && WrittenWhenLeft.value() != 0U && selected_stop() != nullptr && selected_stop()->Id == WrittenWhenLeft;
		StopView          = { };
		if (resume && OriginWhenLeft && OriginWhenLeft->Stop == WrittenWhenLeft) {
			EditOrigin = OriginWhenLeft;
		}
		view_stop(resume ? core::tour_stop_view_event::begin_edit : core::tour_stop_view_event::open);
		if (!follow) {
			WrittenWhenLeft = { };
			OriginWhenLeft.reset();
		}
		UndoStructure->setEnabled(writer() && Shown.CanUndo);
		RedoStructure->setEnabled(writer() && Shown.CanRedo);
		update_stop_actions();
		mark_proposed();
		show_draft_status();
		refresh_foot();
		Outline->viewport()->update();
	}

	void review_tour_editor::set_document_title(const QString& aTitle)
	{
		if (DocTitle->text() != aTitle) {
			DocTitle->setText(aTitle);
			DocHeader->setAccessibleName(aTitle);
		}
	}

	void review_tour_editor::show_publication(const bool aShown)
	{
		if (PublicationOpen == aShown) {
			return;
		}
		PublicationOpen = aShown;
		PublicationPanel->setVisible(aShown && Mode == tour_editor_mode::document);
		if (aShown) {
			refresh_preview();
			if (Mode == tour_editor_mode::document) {
				// It opens under the head card: brought into view there.
				RouteScroll->ensureWidgetVisible(PublicationPanel, 0, 24);
			}
		}
	}

	auto review_tour_editor::stop_card_at(const int aRow) const -> QWidget*
	{
		if (Mode != tour_editor_mode::document || Outline == nullptr || aRow < 0 || aRow >= Outline->count()) {
			return nullptr;
		}
		return Outline->itemWidget(Outline->item(aRow));
	}

	auto review_tour_editor::stop_card_reader(const int aRow) const -> markdown_body_view*
	{
		auto* const card = stop_card_at(aRow);
		if (card == nullptr) {
			return nullptr;
		}
		if (card->objectName() == QStringLiteral("tourStopReadCard")) {
			return static_cast<stop_read_card*>(card)->Reader;
		}
		return card->isAncestorOf(StopReader) ? StopReader : nullptr;
	}

	auto review_tour_editor::stop_card_lines(const int aRow) const -> markdown_body_view*
	{
		auto* const card = stop_card_at(aRow);
		if (card == nullptr) {
			return nullptr;
		}
		if (card->objectName() == QStringLiteral("tourStopReadCard")) {
			return static_cast<stop_read_card*>(card)->Lines;
		}
		return card->isAncestorOf(StopLines) ? StopLines : nullptr;
	}

	void review_tour_editor::clear_stop_cards()
	{
		// The stop's fields leave their card before the card goes: removing
		// an item's widget deletes it.
		StopFields->setParent(this);
		StopFields->hide();
		for (int index = 0; index < Outline->count(); ++index) {
			// [[BPR-1757]]. A card is deleted later; until then it must not
			// stand over its row at the other mode's width.
			if (auto* const card = Outline->itemWidget(Outline->item(index)); card != nullptr) {
				card->hide();
			}
			Outline->removeItemWidget(Outline->item(index));
			Outline->item(index)->setSizeHint({ });
			Outline->item(index)->setData(card_role, false);
		}
	}

	void review_tour_editor::set_mode(const tour_editor_mode aMode)
	{
		if (Mode == aMode) {
			return;
		}
		Mode = aMode;
		// The same controls, moved: the head, the agent's row and the stops
		// go where this mode draws them.
		const auto document                                             = aMode == tour_editor_mode::document;
		static_cast<route_delegate*>(Outline->itemDelegate())->Document = document;
		clear_stop_cards();
		// [[BPR-2459]]. The tab's document reads, as a report's page does:
		// Text zoom scales it whole, its code from the code font. The
		// drawer's route is the drawer's chrome and keeps the interface's
		// size.
		if (document) {
			make_text_zoom_root(*this);
		} else {
			end_text_zoom_root(*this);
		}
		auto* const body  = static_cast<QVBoxLayout*>(RouteScroll->widget()->layout());
		auto* const bands = static_cast<QVBoxLayout*>(layout());
		if (document) {
			// The head card: the agent's row over the publication's state.
			// The owner, 2026-12-08: "I don't even see how to publish a tour
			// anymore". Publish… (or Publish update…, Resume, Details) is
			// on the title row beside Close tour, not under Draft Tour in the
			// head card; the head card keeps the agent's row.
			auto* const head = static_cast<QVBoxLayout*>(HeadCard->layout());
			head->addWidget(TourAgentPanel);
			DocTitleRow->insertWidget(DocTitleRow->indexOf(DocClose), Head, 0, Qt::AlignTop);
			Head->set_actions_only(true);
			// What GitHub will show: the local preview until one is captured.
			static_cast<QVBoxLayout*>(PublicationPanel->layout())->insertWidget(1, Preview, 1);
			Preview->setVisible(PublicationPreview->isHidden());
		} else {
			Head->set_actions_only(false);
			bands->insertWidget(0, Head);
			body->insertWidget(body->indexOf(HeadCard) + 1, TourAgentPanel);
			if (auto* const previewPage = Roadmap->widget(Roadmap->count() - 1); previewPage != nullptr && Preview->parentWidget() != previewPage) {
				static_cast<QVBoxLayout*>(previewPage->layout())->addWidget(Preview, 1);
				Preview->show();
			}
		}
		DocHeader->setVisible(document);
		HeadCard->setVisible(document);
		PublicationPanel->setVisible(document && PublicationOpen);
		// The document stands on the base ground, as a report does; the
		// route keeps the drawer's.
		RouteScroll->widget()->setAutoFillBackground(document);
		RouteScroll->widget()->setBackgroundRole(document ? QPalette::Base : QPalette::Window);
		// The drawer's parts keep their own left edge; the document's column
		// gives every part the one edge.
		RouteColumn->layout()->setContentsMargins(document ? 0 : 10, document ? 0 : 8, document ? 0 : 10, 6);
		Notices->layout()->setContentsMargins(document ? 0 : 10, document ? 0 : 8, document ? 0 : 10, document ? 0 : 4);
		if (StopActions != nullptr) {
			StopActions->want(RemoveRelated, document && Related->currentRow() >= 0);
		}
		// The title's line says the counts; the head card, the state alone.
		Head->set_brief(document);
		apply_face();
		refresh_document_head();
		fit_document();
		refresh_stop_reader();
		place_stop_card();
		fit_route();
		refresh_excerpt();
		refresh_foot();
		refresh_preview();
		if (!document) {
			KeyboardAtNewStop = false;
		}
		settle_new_stop_keyboard();
	}

	void review_tour_editor::take_keyboard_at_new_stop()
	{
		KeyboardAtNewStop = true;
		// The stop may already stand there; if it never comes (its lines were
		// refused), a later stop does not take the keyboard for it.
		QTimer::singleShot(0, this, [this] { settle_new_stop_keyboard(); });
		QTimer::singleShot(3'000, this, [this] { KeyboardAtNewStop = false; });
	}

	void review_tour_editor::settle_new_stop_keyboard()
	{
		if (!KeyboardAtNewStop || !writer() || Title == nullptr) {
			return;
		}
		const auto* const stop = selected_stop();
		if (stop == nullptr || !stop->Title.empty() || StopView.Mode != core::tour_stop_view_mode::edit || !Title->isVisibleTo(window())) {
			return;
		}
		KeyboardAtNewStop = false;
		Title->setFocus(Qt::OtherFocusReason);
	}

	void review_tour_editor::refresh_document_head()
	{
		if (DocState == nullptr || Head == nullptr) {
			return;
		}
		// The one line of state: where the tour stands, in the head's words.
		auto words = tour_head_text(DecidedHead);
		if (words.isEmpty()) {
			words = Shown.Loading ? tr("Loading private tour…") : Shown.Draft && Shown.Draft->ReadOnly ? tr("A published tour, read only")
																									   : tr("No tour yet");
		} else if (Shown.Draft && !Shown.Draft->Remote) {
			words += tr(". Nothing is published until you publish it.");
		}
		if (DocState->text() != words) {
			DocState->setText(words);
		}
		DocMark->setPixmap(drawer_icon(drawer_glyph::tour, palette()).pixmap(QSize{ 16, 16 }, devicePixelRatioF()));
	}

	void review_tour_editor::fit_document()
	{
		if (RouteScroll == nullptr || RouteScroll->widget() == nullptr) {
			return;
		}
		// The document's column: as wide as the pane, to its widest, centred.
		auto* const body = static_cast<QVBoxLayout*>(RouteScroll->widget()->layout());
		auto        side = 0;
		auto        foot = 0;
		if (Mode == tour_editor_mode::document) {
			const auto room = RouteScroll->viewport()->width();
			// [[BPR-2597]]. The column is the interface's pixels at every
			// text zoom, as a report's is ([[BPR-2589]]): zoomed, the larger
			// type wraps to more lines in the same column.
			side = std::max(room > 520 ? document_margin : 10, (room - document_max_width) / 2);
			foot = document_margin;
		}
		if (const auto margins = body->contentsMargins(); margins.left() != side || margins.right() != side || margins.bottom() != foot) {
			body->setContentsMargins(side, 0, side, foot);
		}
		body->setSpacing(Mode == tour_editor_mode::document ? 10 : 0);
	}

	void review_tour_editor::place_stop_card()
	{
		place_stop_card_now();
		place_stop_text_proposal();
		// [[BPR-1925]]. While a stop's chat is beside the tour, going to
		// another stop brings that stop's chat: the chat follows the route.
		// The keyboard stays where the reviewer put it.
		if (SideChat != nullptr) {
			const auto discussed = SideChat->discussed();
			if (const auto* const stop = selected_stop(); stop != nullptr && discussed && discussed->Kind == core::tour_thread_kind::stop && discussed->Stop != stop->Id) {
				SideChat->open(core::tour_thread{ .Kind = core::tour_thread_kind::stop, .Stop = stop->Id }, std::nullopt, false);
				return;
			}
			mark_side_chat();
		}
	}

	void review_tour_editor::place_stop_card_now()
	{
		if (Outline == nullptr || StopFields == nullptr) {
			return;
		}
		Related->setVisible(Related->count() > 0);
		// The explanation is as tall as what is written, 110 to 320 pixels,
		// then it scrolls; the document it shows is the stop's own.
		if (auto* const layout = Body->document()->documentLayout(); layout != nullptr) {
			const auto lines  = static_cast<int>(std::ceil(layout->documentSize().height()));
			const auto height = std::clamp(lines * QFontMetrics{ Body->font() }.lineSpacing() + 18, 110, 320);
			if (Body->height() != height || Body->minimumHeight() != height) {
				Body->setFixedHeight(height);
			}
		}
		// [[BPR-1805]]. The read explanation is as tall as it renders at the
		// stop's width: it reads in place, as a comment does, and never scrolls.
		if (StopLines != nullptr && StopLines->isVisibleTo(StopFields)) {
			const auto available = std::max(200, Outline->viewport()->width()) - (text_left_of(this) - 6) - 12;
			const auto height    = StopLines->heightForWidth(available);
			if (StopLines->height() != height || StopLines->minimumHeight() != height) {
				StopLines->setFixedHeight(height);
			}
		}
		if (StopReader->isVisibleTo(StopFields)) {
			const auto available = std::max(200, Outline->viewport()->width()) - (text_left_of(this) - 6) - 12;
			if (available > 0) {
				const auto height = StopReader->heightForWidth(available);
				if (StopReader->height() != height || StopReader->minimumHeight() != height) {
					StopReader->setFixedHeight(height);
				}
			}
		}
		// The current stop opens in place on the route, under its title.
		// [[BPR-1936]]. A collapsed stop keeps its row, current, without its
		// card. RFC-BPR-0133: in the tour's tab every stop has a card, the
		// open stop's with its fields and each other one's to read, and none
		// collapses.
		const auto        document = Mode == tour_editor_mode::document;
		const auto        width    = std::max(200, Outline->viewport()->width());
		const auto* const stop     = selected_stop();
		const auto        row      = stop != nullptr && Shown.Draft && (document || !stop_collapsed()) ? static_cast<int>(stop - Shown.Draft->Stops.data()) : -1;
		for (int index = 0; index < Outline->count(); ++index) {
			auto* const item   = Outline->item(index);
			const auto  carded = index == row || document;
			if (item->data(card_role).toBool() != carded) {
				item->setData(card_role, carded);
			}
			auto* const widget = Outline->itemWidget(item);
			const auto  read   = widget != nullptr && widget->objectName() == QStringLiteral("tourStopReadCard");
			// A card that is no longer this row's kind goes: the open stop's
			// on a row no longer open, a read card on the row now open.
			if (widget != nullptr && (index == row ? read : !(document && read))) {
				if (widget->isAncestorOf(StopFields)) {
					StopFields->setParent(this);
					StopFields->hide();
				}
				widget->hide();
				Outline->removeItemWidget(item);
				item->setSizeHint({ });
			}
			if (document && index != row) {
				place_read_card(index, width);
			}
		}
		if (row < 0 || row >= Outline->count()) {
			StopFields->hide();
			fit_route();
			return;
		}
		auto* const item = Outline->item(row);
		auto*       card = Outline->itemWidget(item);
		if (card == nullptr) {
			card                                = new stop_card{ [this] { toggle_stop_card(); },
																 [this] { return StopTitleRow != nullptr && StopFields->parentWidget() != nullptr ? StopFields->mapToParent(QPoint{ 0, StopTitleRow->geometry().bottom() }).y() : 0; } };
			static_cast<stop_card*>(card)->Menu = [this](const QPoint& aAt) { popup_stop_menu(aAt); };
			auto* const column                  = new QVBoxLayout{ card };
			column->setContentsMargins(text_left_of(Outline) - 6, 10, 12, 10);
			// Owner on the live build, 2026-11-11: "Things are moving around
			// as I click them". Top-aligned, so the fields never ride on the
			// card's spare height when Edit opens them.
			column->addWidget(StopFields, 0, Qt::AlignTop);
			StopFields->show();
			Outline->setItemWidget(item, card);
		}
		// The tour's tab's cards stand apart, and none collapses.
		static_cast<stop_card*>(card)->Ring->setVisible(!document);
		if (const auto margins = card->layout()->contentsMargins(); margins.bottom() != (document ? 10 + document_card_gap : 10)) {
			card->layout()->setContentsMargins(margins.left(), margins.top(), margins.right(), document ? 10 + document_card_gap : 10);
		}
		StopFields->show();
		StopFields->layout()->activate();
		card->layout()->activate();
		// [[BPR-1930]]. Wrapped words in a waiting part's box ask for more
		// height at their size hint than at the card's width; the card takes
		// its height for that width, and never less than its minimum.
		const auto height = card->layout()->hasHeightForWidth() ? std::max(card->layout()->totalHeightForWidth(width), card->layout()->totalMinimumSize().height()) : card->layout()->totalSizeHint().height();
		if (item->sizeHint() != QSize{ width, height }) {
			item->setSizeHint({ width, height });
		}
		fit_route();
		if (RefocusStop != nullptr && RefocusStop->isVisible()) {
			RefocusStop->setFocus(Qt::OtherFocusReason);
			RefocusStop = nullptr;
		}
	}

	void review_tour_editor::place_read_card(const int aRow, const int aWidth)
	{
		if (!Shown.Draft || aRow < 0 || static_cast<std::size_t>(aRow) >= Shown.Draft->Stops.size()) {
			return;
		}
		const auto& stop = Shown.Draft->Stops[static_cast<std::size_t>(aRow)];
		auto* const item = Outline->item(aRow);
		auto*       card = static_cast<stop_read_card*>(Outline->itemWidget(item));
		if (card == nullptr) {
			card = new stop_read_card{ };
			dress_reader(*card->Reader);
			dress_reader(*card->Lines);
			card->Lines->set_height_observer([this] {
				if (!StopPlacePending) {
					StopPlacePending = true;
					QMetaObject::invokeMethod(
						this,
						[this] {
							StopPlacePending = false;
							place_stop_card();
						},
						Qt::QueuedConnection);
				}
			});
			card->Edit->setIcon(conversation_icon(conversation_glyph::edit, palette()));
			card->Place->setFont(code_font_of(font()));
			// The reader says its new height once its code arrives: the card
			// is placed again once, after, never from inside itself.
			card->Reader->set_height_observer([this] {
				if (!StopPlacePending) {
					StopPlacePending = true;
					QMetaObject::invokeMethod(
						this,
						[this] {
							StopPlacePending = false;
							place_stop_card();
						},
						Qt::QueuedConnection);
				}
			});
			const auto open = [this, card] {
				if (card->Stop.value() != 0U && Shown.Draft) {
					const auto found = std::ranges::find(Shown.Draft->Stops, card->Stop, &core::tour_stop::Id);
					if (found != Shown.Draft->Stops.end()) {
						Outline->setCurrentRow(static_cast<int>(found - Shown.Draft->Stops.begin()), QItemSelectionModel::ClearAndSelect);
					}
				}
			};
			card->Open = open;
			card->Menu = [this, open](const QPoint& aAt) {
				open();
				popup_stop_menu(aAt);
			};
			// A posted press: opening the stop replaces this card.
			connect(card->Edit, &QToolButton::clicked, this, [this, open] {
				open();
				begin_stop_edit(); }, Qt::QueuedConnection);
			connect(card->Chat, &QToolButton::clicked, this, [this, card] { toggle_side_chat(core::tour_thread{ .Kind = core::tour_thread_kind::stop, .Stop = card->Stop }); }, Qt::QueuedConnection);
			connect(card->Accept, &QPushButton::clicked, this, [this, card] { accept_stop(card->Stop); }, Qt::QueuedConnection);
			// [[BPR-2676]]. Posted presses: each replaces or removes this card.
			connect(card->KeepHere, &QPushButton::clicked, this, [this, held = QPointer{ card }] {
				if (held != nullptr) {
					choose_stop(held->Stop, core::tour_stop_choice::keep_here);
				} }, Qt::QueuedConnection);
			connect(card->PickLines, &QPushButton::clicked, this, [this, held = QPointer{ card }] {
				if (held != nullptr) {
					choose_stop(held->Stop, core::tour_stop_choice::pick_lines);
				} }, Qt::QueuedConnection);
			// [[BPR-2679]]. It asks at the trash that was pressed; Shift skips that.
			connect(card->Remove, &QToolButton::clicked, this, [this, held = QPointer{ card }] {
				if (held != nullptr) {
					ask_remove_stop(held->Stop, held->Remove, std::exchange(held->Remove->Shifted, false));
				} }, Qt::QueuedConnection);
			connect(card->Place, &QLabel::linkActivated, this, [this, open] {
				open();
				trigger(tour_editor_action::navigate_stop); }, Qt::QueuedConnection);
			Outline->setItemWidget(item, card);
		}
		card->Stop = stop.Id;
		card->Title->setText(stop.Title.empty() ? tr("Untitled stop") : QString::fromStdString(stop.Title));
		card->Title->setForegroundRole(stop.Title.empty() ? QPalette::PlaceholderText : QPalette::WindowText);
		if (const auto place = item->data(source_role).toString(); card->PlaceWords != place || card->Place->text().isEmpty()) {
			card->PlaceWords = place;
			card->Place->setVisible(!place.isEmpty());
			card->Place->setText(QStringLiteral("<a href=\"stop\" style=\"color:%1;\">%2</a>").arg(readable_link_colour(palette()).name(), place.toHtmlEscaped()));
			card->Place->setAccessibleName(tr("%1, show its lines in the code").arg(place));
		}
		if (const auto& source = stop.Mapped ? stop.Mapped : stop.Original; source) {
			card->Reader->set_inline_code_selector(source->Path);
		} else if (stop.Destination) {
			card->Reader->set_inline_code_selector(stop.Destination->Path);
		}
		if (auto body = shown_stop_body(stop); card->Body != body || card->Reader->original_body() != body) {
			card->Body = body;
			card->Reader->set_body(std::move(body), "tour-stop-card-" + std::to_string(stop.Id.value()));
		}
		// Its own lines: their permalink, shown as the code once it arrives.
		{
			const auto lines = own_lines_permalink(stop);
			auto       code  = lines ? *lines + "\n" : std::string{ };
			if (card->Code != code || card->Lines->original_body() != code) {
				card->Code = code;
				card->Lines->set_body(std::move(code), "tour-stop-card-lines-" + std::to_string(stop.Id.value()));
			}
			card->Lines->setVisible(lines.has_value());
		}
		// Its row, as the open stop's ([[BPR-2014]]): Accept while the stop is
		// yellow, with the one line that says why; an accepted stop asks for
		// nothing, and its ring says it is accepted.
		const auto editable = !Shown.Loading && !Shown.Draft->ReadOnly;
		const auto decision = core::decide_tour_stop_acceptance(*Shown.Draft, stop);
		const auto accepted = decision.State == core::tour_acceptance_state::accepted;
		const auto need     = core::tour_stop_accept_need(*Shown.Draft, stop, Shown.ChangedFiles);
		auto       reason   = accepted ? QString{ } : LocalWords && LocalWords->Reason ? LocalWords->Reason(stop.Id)
																					   : QString{ };
		if (!accepted && reason.isEmpty()) {
			reason = acceptance_reason(decision);
		}
		// [[BPR-2676]]. After the pull request moved: where the stop was and
		// where its code is now, what that means, and what the author may do
		// about it, beside Accept and the trash.
		const auto* const update  = stop_update(stop.Id);
		const auto        chooses = [update](const core::tour_stop_choice aChoice) { return update != nullptr && std::ranges::find(update->Choices, aChoice) != update->Choices.end(); };
		const auto        decides = update != nullptr && (update->Standing == core::tour_stop_standing::changed || update->Standing == core::tour_stop_standing::gone || update->Standing == core::tour_stop_standing::follows);
		if (decides) {
			reason = QString::fromStdString(core::tour_stop_standing_words(*update)) + QStringLiteral(": ") + QString::fromStdString(core::tour_stop_move_words(*update));
		}
		card->State->setText(reason);
		card->State->setVisible(!reason.isEmpty());
		if (update != nullptr) {
			card->KeepHere->setText(QString::fromUtf8(core::tour_stop_keep_words(*update)));
		}
		card->KeepHere->setVisible(editable && chooses(core::tour_stop_choice::keep_here));
		card->KeepHere->setToolTip(QString::fromUtf8(core::tour_stop_choice_detail(core::tour_stop_choice::keep_here, stop.Remote.has_value())));
		card->KeepHere->setAccessibleName(tr("Keep stop %1 at its new place").arg(aRow + 1));
		card->PickLines->setVisible(editable && chooses(core::tour_stop_choice::pick_lines));
		card->PickLines->setToolTip(QString::fromUtf8(core::tour_stop_choice_detail(core::tour_stop_choice::pick_lines, stop.Remote.has_value())));
		card->PickLines->setAccessibleName(tr("Pick new lines for stop %1").arg(aRow + 1));
		card->Remove->setVisible(editable);
		card->Remove->setAccessibleName(tr("Remove stop %1").arg(aRow + 1));
		card->Remove->setAccessibleDescription(QString::fromUtf8(core::tour_stop_choice_detail(core::tour_stop_choice::drop, stop.Remote.has_value())));
		card->Accept->setVisible(editable && !accepted && !decides);
		card->Accept->setEnabled(need == core::tour_accept_need::nothing);
		card->Accept->setToolTip(need == core::tour_accept_need::nothing ? tr("Accept this stop as it is now") : tr("Open the stop to see what it needs before it can be accepted."));
		card->Accept->setAccessibleName(tr("Accept stop %1").arg(aRow + 1));
		card->Edit->setVisible(editable);
		const auto thread = core::tour_thread{ .Kind = core::tour_thread_kind::stop, .Stop = stop.Id };
		card->Chat->present(SideChat != nullptr ? SideChat->turns_about(thread) : 0U, SideChat != nullptr && SideChat->discussed() == thread);
		card->Chat->setVisible(editable);
		// As tall as it reads at the document's width.
		const auto available = aWidth - (text_left_of(this) - 6) - 12;
		if (available > 0) {
			const auto height = card->Reader->heightForWidth(available);
			if (card->Reader->height() != height || card->Reader->minimumHeight() != height) {
				card->Reader->setFixedHeight(height);
			}
			if (!card->Lines->isHidden()) {
				const auto code = card->Lines->heightForWidth(available);
				if (card->Lines->height() != code || card->Lines->minimumHeight() != code) {
					card->Lines->setFixedHeight(code);
				}
			}
		}
		card->layout()->activate();
		const auto height = card->layout()->hasHeightForWidth() ? std::max(card->layout()->totalHeightForWidth(aWidth), card->layout()->totalMinimumSize().height()) : card->layout()->totalSizeHint().height();
		if (item->sizeHint() != QSize{ aWidth, height }) {
			item->setSizeHint({ aWidth, height });
		}
	}

	void review_tour_editor::popup_stop_menu(const QPoint& aGlobal)
	{
		// The stop's menu is the writer's: the follower has none.
		if (!writer()) {
			return;
		}
		// [[BPR-1936]]. The open card's stop, selected, so the menu acts on it.
		if (const auto* const item = Outline->currentItem(); item != nullptr && !item->isSelected()) {
			Outline->setCurrentItem(Outline->currentItem(), QItemSelectionModel::ClearAndSelect);
		}
		update_stop_actions();
		StopMenu->popup(aGlobal);
	}

	void review_tour_editor::toggle_stop_card()
	{
		if (Mode != tour_editor_mode::route || selected_stop() == nullptr) {
			return;
		}
		// [[BPR-1936]]. The tour stays where it is; the keyboard goes to the
		// route, or to the card's ring, as the card closes or opens.
		hold_scroll();
		const auto collapsing = !stop_collapsed();
		if (collapsing && StopView.Mode == core::tour_stop_view_mode::edit) {
			// Collapsing is not Cancel: what was typed stays, read.
			view_stop(core::tour_stop_view_event::finish_edit);
			if (StopView.Mode == core::tour_stop_view_mode::edit) {
				show_notice(tr("This stop's text has not been saved yet, so it stays open. Your full text is retained."));
				return;
			}
		}
		const auto refocus = StopFields->isAncestorOf(QApplication::focusWidget()) || (QApplication::focusWidget() != nullptr && QApplication::focusWidget()->objectName() == QStringLiteral("tourStopCollapse"));
		CollapsedStop      = collapsing ? Selected : core::tour_stop_id{ };
		place_stop_card();
		Outline->viewport()->update();
		// [[BPR-2013]], RFC-BPR-0106. Choosing the row that is already
		// current opens its stop and shows its code, like any other arrival.
		if (!collapsing) {
			arrive_at_stop();
		}
		if (collapsing && refocus) {
			Outline->setFocus(Qt::OtherFocusReason);
		} else if (!collapsing && Outline->hasFocus()) {
			if (auto* const card = Outline->currentItem() != nullptr ? Outline->itemWidget(Outline->currentItem()) : nullptr; card != nullptr) {
				static_cast<stop_card*>(card)->Ring->setFocus(Qt::OtherFocusReason);
			}
		}
	}

	auto review_tour_editor::stop_collapse_button() const -> QAbstractButton*
	{
		auto* const card = Outline != nullptr && Outline->currentItem() != nullptr ? Outline->itemWidget(Outline->currentItem()) : nullptr;
		return card != nullptr ? static_cast<stop_card*>(card)->Ring : nullptr;
	}

	void review_tour_editor::fit_route()
	{
		if (Outline == nullptr) {
			return;
		}
		// The route is as tall as its stops: the drawer's column scrolls, the
		// route never does.
		Outline->doItemsLayout();
		auto height = 4;
		for (int index = 0; index < Outline->count(); ++index) {
			height += Outline->sizeHintForRow(index);
		}
		// Empty, the route takes no room, and still takes the keyboard.
		Outline->setFixedHeight(Outline->count() == 0 ? 2 : std::max(height, 40));
		// [[BPR-1784]]. The route sits in step 3's body, several widgets
		// below the column: each says its new size, and the column lays out
		// now, so the step grows with its route rather than a frame later.
		for (auto* widget = Outline->parentWidget(); widget != nullptr && widget != RouteColumn; widget = widget->parentWidget()) {
			widget->updateGeometry();
		}
		if (RouteColumn != nullptr && RouteColumn->layout() != nullptr) {
			RouteColumn->layout()->activate();
		}
	}

	void review_tour_editor::refresh_excerpt()
	{
		auto* const view = static_cast<excerpt_view*>(Excerpt);
		const auto* stop = selected_stop();
		// The tour's tab alone, and only where the stop's permalink does not
		// already show its lines under its explanation.
		if (Mode != tour_editor_mode::document || stop == nullptr || !ExcerptSource || own_lines_permalink(*stop).has_value()) {
			view->present(std::nullopt);
			return;
		}
		const auto* const range = stop->Original ? &*stop->Original : stop->Mapped ? &*stop->Mapped
																				   : nullptr;
		view->present(range != nullptr ? ExcerptSource(*range) : std::nullopt);
	}

	void review_tour_editor::refresh_foot()
	{
		// [[BPR-1991]]. The head: where the tour stands, from the draft and
		// the publication's progress, the same decision Overview shows.
		auto head = core::decide_tour_head(Shown.Loading ? nullptr : Shown.Draft.get(), HeadProgress);
		// RFC-BPR-0110 X04: a local tour's head states its stops and how many
		// are still to accept, with no Publish; creating the pull request
		// belongs to the window's Create Draft PR…. [[BPR-2591]]: a draft
		// associated with the pull request open behind it offers Publish…
		// while it has a stop; the window decides what it publishes.
		const auto localPublish = LocalWords && LocalWords->Publish;
		if (LocalWords) {
			head.Actions.clear();
			head.PublishDisabled = false;
			if (localPublish && head.State != core::tour_head_state::none) {
				head.Actions         = { core::tour_head_action::publish };
				head.PublishDisabled = head.Stops == 0U;
			}
		}
		const auto changed = head != DecidedHead;
		DecidedHead        = head;
		present_head_update();
		// RFC-BPR-0133. The follower says where the tour stands and offers
		// nothing of its publication: Publish… is the tour's tab's.
		if (!writer()) {
			head.Actions.clear();
			head.PublishDisabled = false;
		}
		EditTour->setVisible(!writer() && WritingOffered && Shown.Draft && !Shown.Loading && !Shown.Draft->ReadOnly);
		if (head != Head->shown()) {
			Head->present(head);
		}
		if (auto* const publish = Head->button(core::tour_head_action::publish); publish != nullptr && localPublish && !head.PublishDisabled && !LocalWords->PublishTip.isEmpty()) {
			publish->setToolTip(LocalWords->PublishTip);
		}
		refresh_document_head();
		if (changed && HeadObserver) {
			HeadObserver();
		}
	}
	auto review_tour_editor::head() const -> const core::tour_head&
	{
		return DecidedHead;
	}
	void review_tour_editor::set_head_observer(std::function<void()> aObserver)
	{
		HeadObserver = std::move(aObserver);
	}
	void review_tour_editor::trigger_head(const core::tour_head_action aAction)
	{
		switch (aAction) {
		case core::tour_head_action::publish:
		case core::tour_head_action::update:
			// [[BPR-2591]]. A local tour's Publish… is the window's to decide.
			if (aAction == core::tour_head_action::publish && LocalWords && LocalWords->Publish) {
				LocalWords->Publish();
				return;
			}
			// RFC-BPR-0133. The tour's tab, with what GitHub will show open
			// and its preview already computed.
			if (PublicationDispatch) {
				PublicationDispatch();
			}
			show_publication(true);
			trigger(tour_editor_action::preview_publication);
			return;
		case core::tour_head_action::details:
			if (PublicationDispatch) {
				PublicationDispatch();
			}
			show_publication(true);
			return;
		case core::tour_head_action::resume:    trigger(tour_editor_action::resume_publication); return;
		case core::tour_head_action::on_github: trigger(tour_editor_action::open_published); return;
		}
	}
	void review_tour_editor::follow_remedy(const application::tour_publication_remedy aRemedy, const core::tour_stop_id aStop)
	{
		using remedy = application::tour_publication_remedy;
		switch (aRemedy) {
		case remedy::resume:        trigger(tour_editor_action::resume_publication); return;
		case remedy::check_status:  trigger(tour_editor_action::reconcile_publication); return;
		case remedy::preview_again: trigger(tour_editor_action::preview_publication); return;
		case remedy::move_stops:
			if (aStop.value() != 0U) {
				go_to_stop(aStop);
			}
			return;
		case remedy::other_connection: trigger(tour_editor_action::choose_connection); return;
		case remedy::open_pending:     trigger(tour_editor_action::open_pending_review); return;
		// [[BPR-2680]]. Submit says what it does on its face; Discard asks.
		case remedy::submit_pending:  trigger(tour_editor_action::submit_pending_review); return;
		case remedy::discard_pending: ask_discard_pending(); return;
		}
	}
	/// [[BPR-2680]]. Deleting the unsent review cannot be undone: the
	/// application's own destructive question says what is lost, in the
	/// core's words, with Cancel under the keyboard.
	void review_tour_editor::ask_discard_pending()
	{
		if (!ShownPublication.Banner || !ShownPublication.Banner->Discard) {
			return;
		}
		if (DiscardPendingQuestion != nullptr && DiscardPendingQuestion->isVisible()) {
			DiscardPendingQuestion->reject();
		}
		const auto asked  = *ShownPublication.Banner->Discard;
		auto       detail = QStringList{ };
		for (const auto& lost : asked.Lost) {
			detail.push_back(QString::fromStdString(lost));
		}
		if (!detail.isEmpty()) {
			detail.push_back(QString{ });
		}
		detail.push_back(QString::fromStdString(asked.Detail));
		auto* const box        = new destructive_question{ *window(), QStringLiteral("tourDiscardPendingConfirmation"), QString::fromStdString(asked.Question), detail.join(QLatin1Char{ '\n' }), QString::fromStdString(asked.Confirm) };
		DiscardPendingQuestion = box;
		DiscardPendingAsked    = asked;
		connect(box, &QDialog::accepted, this, [this, asked] {
			// Only the review the question was about is discarded.
			if (ShownPublication.Banner && ShownPublication.Banner->Discard == std::optional{ asked }) {
				trigger(tour_editor_action::discard_pending_review);
			}
		});
		connect(box, &QDialog::finished, this, [this, box] {
			if (DiscardPendingQuestion == box) {
				DiscardPendingAsked.reset();
			}
		});
		box->open();
	}
	auto review_tour_editor::discard_pending_question() const -> destructive_question* { return DiscardPendingQuestion.data(); }

	void review_tour_editor::resizeEvent(QResizeEvent* aEvent)
	{
		QWidget::resizeEvent(aEvent);
		fit_document();
		place_stop_card();
	}

	void review_tour_editor::even_stop_foot()
	{
		// Cancel and Accept, one width: the wider's words at the size they are
		// drawn at now. [[BPR-2459]]: a width taken once, at the interface's
		// size, cut Cancel to "Cance" at twice the text size.
		if (CancelStop == nullptr || SaveStop == nullptr) {
			return;
		}
		CancelStop->setMinimumWidth(0);
		SaveStop->setMinimumWidth(0);
		const auto width = std::max(CancelStop->sizeHint().width(), SaveStop->sizeHint().width());
		CancelStop->setMinimumWidth(width);
		SaveStop->setMinimumWidth(width);
	}

	void review_tour_editor::set_code_font(const QFont& aFont)
	{
		if (ReaderCodeFont == aFont) {
			return;
		}
		ReaderCodeFont = aFont;
		apply_reader_code_font();
		place_stop_card();
	}

	void review_tour_editor::apply_reader_code_font()
	{
		// [[BPR-1805]] repair (owner review, 2026-10-29). Code in a stop reads
		// as code in a comment does: the profile's code font, by default the
		// default typography's, never the platform's bare fixed font, which an
		// offscreen or unconfigured platform resolves to a small serif.
		const auto code = ReaderCodeFont.value_or(to_presentation_font(default_typography_settings().Code));
		const auto tab  = 4.0 * QFontMetricsF{ code }.horizontalAdvance(QLatin1Char{ ' ' });
		for (auto* const reader : readers()) {
			reader->set_code_font(code, tab);
		}
		apply_agent_code_style();
	}

	void review_tour_editor::apply_agent_code_style()
	{
		// [[BPR-1919]]. The agent's proposals and replies set their code as a
		// stop does: the profile's code font, the panes' colours, the diff's
		// highlighter.
		const auto code = ReaderCodeFont.value_or(to_presentation_font(default_typography_settings().Code));
		const auto tab  = 4.0 * QFontMetricsF{ code }.horizontalAdvance(QLatin1Char{ ' ' });
		if (TourAgentPanel != nullptr) {
			TourAgentPanel->set_code_style(code, tab, CodeTheme, CodeSyntaxDispatch);
		}
		if (SideChat != nullptr) {
			SideChat->set_code_style(code, tab, CodeTheme, CodeSyntaxDispatch);
		}
	}

	void review_tour_editor::set_code_theme(const markdown_code_theme& aTheme)
	{
		// [[BPR-1919]]. Fenced code in the tour's rendered text in the panes'
		// colours for the appearance, as the diff draws the same tokens.
		CodeTheme = aTheme;
		for (auto* const reader : readers()) {
			reader->set_code_theme(aTheme);
		}
		apply_agent_code_style();
	}

	void review_tour_editor::set_code_syntax_dispatch(std::function<void(std::vector<application::markdown_code_syntax_request>)> aDispatch)
	{
		for (auto* const reader : readers()) {
			reader->set_code_syntax_dispatch(aDispatch);
			reader->request_code_syntax();
		}
		CodeSyntaxDispatch = std::move(aDispatch);
		apply_agent_code_style();
	}

	void review_tour_editor::apply_code_syntax(const application::markdown_code_syntax_publication& aSpans)
	{
		// A reader takes an answer only for code it shows.
		for (auto* const reader : readers()) {
			reader->apply_code_syntax(aSpans);
		}
		if (TourAgentPanel != nullptr) {
			TourAgentPanel->apply_code_syntax(aSpans);
		}
		if (SideChat != nullptr) {
			SideChat->apply_code_syntax(aSpans);
		}
	}

	void review_tour_editor::changeEvent(QEvent* aEvent)
	{
		QWidget::changeEvent(aEvent);
		if (aEvent->type() == QEvent::FontChange || aEvent->type() == QEvent::PaletteChange) {
			Source->setFont(code_font_of(font()));
			Related->setFont(code_font_of(font()));
			if (Source != nullptr && Source->text().startsWith(QStringLiteral("<a "))) {
				paint_source_link();
			}
			apply_reader_code_font();
			// Once every part has its new font: a zoom reaches the buttons
			// after the editor.
			QTimer::singleShot(0, this, [this] { even_stop_foot(); });
			fit_document();
			place_stop_card();
		}
		// [[BPR-1776]]. More's glyph is drawn in the palette's ink.
		if (aEvent->type() == QEvent::PaletteChange) {
			restyle_working();
			restyle_agent_features();
			if (auto* const more = qobject_cast<QToolButton*>(MoreButton); more != nullptr) {
				more->setIcon(conversation_icon(conversation_glyph::more, palette()));
			}
			EditStop->setIcon(conversation_icon(conversation_glyph::edit, palette()));
			for (auto* const remove : findChildren<QToolButton*>(QStringLiteral("tourStopCardRemove"))) {
				remove->setIcon(conversation_icon(conversation_glyph::trash, palette()));
			}
			refresh_complete();
			refresh_document_head();
			for (auto* const edit : findChildren<QToolButton*>(QStringLiteral("tourStopCardEdit"))) {
				edit->setIcon(conversation_icon(conversation_glyph::edit, palette()));
			}
			// The cards' place links wear the theme's link colour.
			for (auto* const place : findChildren<QLabel*>(QStringLiteral("tourStopCardPlace"))) {
				place->clear();
			}
			place_stop_card();
		}
	}

}
