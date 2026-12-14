#include "bpr/qt/agent_tab_view.hpp"

#include "agent_card_frame.hpp"

#include "bpr/application/writing_hooks.hpp"
#include "bpr/core/agent_entry.hpp"
#include "bpr/core/agent_report.hpp"
#include "bpr/qt/agent_pending_list.hpp"
#include "bpr/qt/agent_steered_words.hpp"
#include "bpr/qt/ask_menu.hpp"
#include "bpr/qt/launch_remedy_words.hpp"

#include "bpr/qt/quiet_push_button.hpp"
#include "bpr/qt/quiet_tool_button.hpp"
#include "bpr/qt/skill_completer.hpp"

#include "bpr/core/agent_answer_findings.hpp"
#include "bpr/core/agent_finding.hpp"
#include "bpr/core/agent_queue.hpp"
#include "bpr/core/chat_header.hpp"
#include "bpr/core/chat_transcript.hpp"
#include "bpr/core/defect_workflow.hpp"
#include "bpr/core/feedback_convention.hpp"
#include "bpr/core/hex.hpp"
#include "bpr/core/local_comment.hpp"
#include "bpr/core/prompt_features.hpp"
#include "bpr/core/prompt_surfaces.hpp"
#include "bpr/core/review_preparation.hpp"
#include "bpr/qt/agent_setup_view.hpp"
#include "bpr/qt/anchored_tooltip.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/code_sample_painter.hpp"
#include "bpr/qt/disclosure_button.hpp"
#include "bpr/qt/drawer_parts.hpp"
#include "bpr/qt/finding_queue_view.hpp"
#include "bpr/qt/home_babysitting_section.hpp"
#include "bpr/qt/line_bounded_label.hpp"
#include "bpr/qt/markdown_body_view.hpp"
#include "bpr/qt/side_chat_panel.hpp"
#include "bpr/qt/stick_to_bottom.hpp"
#include "bpr/qt/text_zoom.hpp"
#include "bpr/qt/transcript_edge.hpp"
#include "conversation_glyphs.hpp"
#include "pull_request_overview_support.hpp"
#include "side_chat_parts.hpp"
#include "wrapped_text_field.hpp"
#include "wrapping_row.hpp"

#include <QAbstractItemModel>
#include <QAbstractTextDocumentLayout>
#include <QAccessible>
#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDrag>
#include <QDragEnterEvent>
#include <QEnterEvent>
#include <QEvent>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLayoutItem>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QPoint>
#include <QPushButton>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStyleOptionToolButton>
#include <QStylePainter>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextLayout>
#include <QTextOption>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <limits>
#include <optional>
#include <tuple>
#include <utility>

namespace bpr::qt {
	namespace {
		using agent_card::reply_left_margin;
		using agent_card::reply_right_margin;
		/// Over a report's attachment row where it follows the answer, and
		/// over its summary where that stands first: the donut and its
		/// legend read on from the answer, so they stand nearer to it than
		/// the bordered row does.
		constexpr auto report_row_gap     = 9;
		constexpr auto report_summary_gap = 5;
		/// RFC-BPR-0125 (AC07). A sent question longer than this many lines
		/// folds behind Show all.
		constexpr qsizetype folded_question_lines = 6;
		/// RFC-BPR-0116. The returning prompts' keys among the chips.
		[[nodiscard]] auto latest_upload_key() -> QString { return QStringLiteral("returning.latest-upload"); }
		[[nodiscard]] auto proposed_fix_key() -> QString { return QStringLiteral("returning.proposed-fix"); }

		[[nodiscard]] auto suggestion_of(const core::prompt_offer& aOffer) -> agent_suggestion
		{
			return { .Key = QString::fromStdString(aOffer.Id), .Label = QString::fromStdString(aOffer.Label), .Expansion = QString::fromStdString(aOffer.Expansion.Text), .Finish = aOffer.finish(), .Editable = true };
		}

		/// The caret's place in a drafted expansion: at `{cursor}`, or at
		/// its end.
		[[nodiscard]] auto caret_of(const core::prompt_expansion& aExpansion) -> int
		{
			const auto at = aExpansion.Cursor.value_or(aExpansion.Text.size());
			return static_cast<int>(QString::fromUtf8(aExpansion.Text.data(), static_cast<qsizetype>(at)).size());
		}

		using agent_card::dark;
		using agent_card::mixed;
		using agent_card::rounded;

		/// \brief [[BPR-2059]]. A finding's file and lines, shortened in the
		/// middle when the card is narrow so the severity and kind beside it
		/// keep their words. Its text stays whole: the accessible name, and the
		/// tooltip the card sets.
		class eliding_anchor final : public QLabel
		{
		public:
			using QLabel::QLabel;
			[[nodiscard]] auto minimumSizeHint() const -> QSize override
			{
				return QSize{ fontMetrics().horizontalAdvance(QStringLiteral("…:9")), QLabel::minimumSizeHint().height() };
			}
			/// It asks for its least and takes what its row has left, so the
			/// severity and kind before it are placed first.
			[[nodiscard]] auto sizeHint() const -> QSize override { return QSize{ minimumSizeHint().width(), QLabel::sizeHint().height() }; }
			[[nodiscard]] auto shown_text() const -> QString { return fontMetrics().elidedText(text(), Qt::ElideMiddle, std::max(0, contentsRect().width())); }

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				style()->drawItemText(&painter, contentsRect(), static_cast<int>(alignment()), palette(), isEnabled(), shown_text(), foregroundRole());
			}
		};

		/// \brief [[BPR-2059]]. The suggested comment's inset: a faint wash
		/// and a rule down its left, so the words that would be posted read as
		/// a quotation apart from the agent's own claim and evidence.
		class suggestion_inset final : public QWidget
		{
		public:
			explicit suggestion_inset(QWidget* aParent)
				: QWidget{ aParent }
			{
			}

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto base = palette().color(QPalette::Active, QPalette::Base);
				const auto ink  = palette().color(QPalette::Active, QPalette::WindowText);
				painter.setPen(Qt::NoPen);
				painter.setBrush(mixed(base, ink, 0.04));
				painter.drawRoundedRect(QRectF{ rect() }, 6.0, 6.0);
				painter.setBrush(mixed(base, ink, 0.26));
				painter.drawRoundedRect(QRectF{ 0.0, 0.0, 2.0, static_cast<qreal>(height()) }, 1.0, 1.0);
			}
		};

		/// \brief docs/design/report-card-v4 (round 1's C, Attachment, chosen
		/// 2026-11-14): the report as an attachment under its summary. A row
		/// on the window's surface colour, a one point border, 7 point corners,
		/// 7 by 8 padding: a 24 by 30 page carrying the agent glyph, the title
		/// in semibold (two lines at most) over a 12 point line, a chevron. The
		/// whole row is Open report; while the report's tab is active it is
		/// selected (a 1.5 point outline and the selection tint).
		class report_attachment_row final : public QPushButton
		{
		public:
			explicit report_attachment_row(QWidget* aParent)
				: QPushButton{ aParent }
			{
				setCursor(Qt::PointingHandCursor);
				setFocusPolicy(Qt::StrongFocus);
				// Look ask-v007 ("Why is your mockup report attachment cutting
				// of text"): the row was given one height, from whatever width it
				// had when first asked; a narrower drawer wrapped the title into
				// that and cut it. Its height now follows its width.
				auto policy = QSizePolicy{ QSizePolicy::Expanding, QSizePolicy::Preferred };
				policy.setHeightForWidth(true);
				setSizePolicy(policy);
				setAttribute(Qt::WA_Hover, true);
				auto* const row = new QHBoxLayout{ this };
				row->setContentsMargins(8 + 24 + 10, 7, 8 + 16, 7);
				auto* const words = new QVBoxLayout{ };
				words->setSpacing(1);
				// [[BPR-2297]]. Two whole lines at most, the second ending in
				// "…" when the title goes on. A maximum height of two lines,
				// taken before the title was made semibold, let a title that
				// is its answer's whole first line wrap to three lines in a
				// two-line box, which cut the first and last through.
				Title = new line_bounded_label{ 2, this };
				Title->setObjectName(QStringLiteral("agentTurnReportTitle"));
				Title->setAttribute(Qt::WA_TransparentForMouseEvents, true);
				auto semibold = Title->font();
				semibold.setWeight(QFont::DemiBold);
				Title->setFont(semibold);
				Meta = new QLabel{ this };
				Meta->setObjectName(QStringLiteral("agentTurnReportMeta"));
				Meta->setForegroundRole(QPalette::PlaceholderText);
				Meta->setAttribute(Qt::WA_TransparentForMouseEvents, true);
				// The secondary line, a point under the title's size.
				auto small = Meta->font();
				small.setPointSizeF(std::max(9.0, small.pointSizeF() - 1.0));
				Meta->setFont(small);
				words->addWidget(Title);
				words->addWidget(Meta);
				row->addLayout(words, 1);
				// [[BPR-2215]]. The page icon's height, so the layout that
				// places the row never gives it less than the icon needs.
				row->addStrut(30);
				// [[BPR-2297]]. A shortened title is whole in the tooltip,
				// anchored to the row ([[BPR-1354]]); a title shown whole
				// keeps the row's own "Open report".
				anchor_tooltips(*this, [this](QPoint) -> std::optional<anchored_tooltip_target> {
					const auto shortened = Title->elided(Title->contentsRect().width());
					return anchored_tooltip_target{ .Anchor = rect(), .Text = shortened ? tr("Open report: %1").arg(Title->text()) : toolTip() };
				});
			}

			[[nodiscard]] auto title() const noexcept -> line_bounded_label* { return Title; }
			[[nodiscard]] auto meta() const noexcept -> QLabel* { return Meta; }

			void set_selected(const bool aSelected)
			{
				if (Selected != aSelected) {
					Selected = aSelected;
					setProperty("bprReportSelected", aSelected);
					update();
				}
			}

			[[nodiscard]] auto hasHeightForWidth() const -> bool override { return true; }

			/// The title's lines at `aWidth` (two at most), its second line and
			/// the padding; never less than the page icon needs.
			/// \details [[BPR-2215]]. A parent layout asks the row's own layout,
			/// not this, for the height at a width, so this answers what that
			/// layout does: on Windows a separate sum here asked one pixel
			/// more than the row was given (44 against 43).
			[[nodiscard]] auto heightForWidth(const int aWidth) const -> int override { return layout()->totalHeightForWidth(aWidth); }

			[[nodiscard]] auto sizeHint() const -> QSize override { return { 200, heightForWidth(width() > 0 ? width() : 320) }; }

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto box  = QRectF{ rect() }.adjusted(1.0, 1.0, -1.0, -1.0);
				auto       fill = palette().color(QPalette::Window);
				auto       edge = palette().color(QPalette::WindowText);
				edge.setAlphaF(underMouse() || hasFocus() ? 0.35F : 0.18F);
				if (Selected) {
					auto tint = palette().color(QPalette::Highlight);
					tint.setAlphaF(0.14F);
					painter.setBrush(fill);
					painter.setPen(Qt::NoPen);
					painter.drawRoundedRect(box, 7.0, 7.0);
					painter.setBrush(tint);
					painter.setPen(QPen{ palette().color(QPalette::Highlight), 1.5 });
				} else {
					painter.setBrush(isDown() ? fill.darker(106) : fill);
					painter.setPen(QPen{ edge, 1.0 });
				}
				painter.drawRoundedRect(box, 7.0, 7.0);
				// The page, its corner folded, carrying the glyph.
				const auto page = QRectF{ 8.0, (height() - 30) / 2.0, 24.0, 30.0 };
				auto       ink  = palette().color(QPalette::WindowText);
				ink.setAlphaF(0.55F);
				auto sheet = QPainterPath{ };
				sheet.moveTo(page.topLeft());
				sheet.lineTo(page.right() - 7.0, page.top());
				sheet.lineTo(page.right(), page.top() + 7.0);
				sheet.lineTo(page.bottomRight());
				sheet.lineTo(page.bottomLeft());
				sheet.closeSubpath();
				painter.setBrush(palette().color(QPalette::Base));
				painter.setPen(QPen{ ink, 1.2 });
				painter.drawPath(sheet);
				painter.drawLine(QPointF{ page.right() - 7.0, page.top() }, QPointF{ page.right() - 7.0, page.top() + 7.0 });
				painter.drawLine(QPointF{ page.right() - 7.0, page.top() + 7.0 }, QPointF{ page.right(), page.top() + 7.0 });
				agent_glyph(palette()).paint(&painter, QRect{ static_cast<int>(page.left()) + 5, static_cast<int>(page.center().y()) - 6, 14, 14 });
				// The chevron.
				const auto middle  = QPointF{ width() - 13.0, height() / 2.0 };
				auto       chevron = QPainterPath{ };
				chevron.moveTo(middle + QPointF{ -2.0, -4.0 });
				chevron.lineTo(middle + QPointF{ 2.0, 0.0 });
				chevron.lineTo(middle + QPointF{ -2.0, 4.0 });
				painter.setBrush(Qt::NoBrush);
				painter.setPen(QPen{ ink, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin });
				painter.drawPath(chevron);
			}

			void keyPressEvent(QKeyEvent* aEvent) override
			{
				if (aEvent->key() == Qt::Key_Return || aEvent->key() == Qt::Key_Enter) {
					click();
					return;
				}
				QPushButton::keyPressEvent(aEvent);
			}

		private:
			line_bounded_label* Title    = nullptr;
			QLabel*             Meta     = nullptr;
			bool                Selected = false;
		};

		/// \brief Owner look v003 ("Timestamp would also be nice"): a time
		/// as near words, the whole of it on hover.
		[[nodiscard]] auto relative_time(const QDateTime& aWhen) -> QString
		{
			if (!aWhen.isValid()) {
				return { };
			}
			const auto now     = QDateTime::currentDateTime();
			const auto seconds = aWhen.secsTo(now);
			if (seconds < 60) {
				return QObject::tr("just now");
			}
			if (seconds < 3600) {
				return QObject::tr("%n min ago", nullptr, static_cast<int>(seconds / 60));
			}
			const auto local = aWhen.toLocalTime();
			if (local.date() == now.date()) {
				return QLocale{ }.toString(local.time(), QLocale::ShortFormat);
			}
			return QLocale{ }.toString(local, QLocale::ShortFormat);
		}

		void show_time(QLabel& aLabel, const QDateTime& aWhen)
		{
			aLabel.setText(relative_time(aWhen));
			aLabel.setToolTip(aWhen.isValid() ? QLocale{ }.toString(aWhen.toLocalTime(), QLocale::LongFormat) : QString{ });
			aLabel.setVisible(aWhen.isValid());
		}

		/// \brief A quiet chip: the agent's head, the scope, a context.
		[[nodiscard]] auto chip_label(QWidget* aParent, const QString& aName) -> QLabel*
		{
			auto* const chip = new QLabel{ aParent };
			chip->setObjectName(aName);
			chip->setTextFormat(Qt::PlainText);
			chip->setMargin(3);
			chip->setForegroundRole(QPalette::WindowText);
			return chip;
		}

		[[nodiscard]] auto confidence_words(const core::agent_finding_confidence aConfidence) -> QString
		{
			switch (aConfidence) {
			case core::agent_finding_confidence::high:     return QObject::tr("likely");
			case core::agent_finding_confidence::medium:   return QObject::tr("possible");
			case core::agent_finding_confidence::low:      return QObject::tr("unsure");
			case core::agent_finding_confidence::unstated: break;
			}
			return QObject::tr("unrated");
		}

		[[nodiscard]] auto capitalised(std::string_view aName) -> QString
		{
			auto words = QString::fromUtf8(aName.data(), static_cast<qsizetype>(aName.size()));
			words.replace(QLatin1Char{ '_' }, QLatin1Char{ ' ' });
			if (!words.isEmpty()) {
				words[0] = words[0].toUpper();
			}
			return words;
		}

		/// RFC-BPR-0096, owner continue-at-latest amendment: "Updated to
		/// <new> — <n> commits", "— history rewritten", or with the reconcile
		/// that carried the reviewer's work.
		[[nodiscard]] auto move_notice_words(const application::agent_conversation_move& aMove) -> QString
		{
			const auto to    = QString::fromUtf8(core::canonical_hex(aMove.To).view().substr(0U, 7U));
			auto       words = !aMove.Linear          ? QObject::tr("Updated to %1 — history rewritten").arg(to)
				: aMove.Listed && aMove.Commits == 1U ? QObject::tr("Updated to %1 — 1 commit").arg(to)
				: aMove.Listed                        ? QObject::tr("Updated to %1 — %2 commits").arg(to).arg(aMove.Commits)
													  : QObject::tr("Updated to %1").arg(to);
			if (aMove.Reconcile == core::conversation_reconcile::rebase) {
				words += QStringLiteral(". ") + QObject::tr("Your changes were rebased onto it.");
			} else if (!aMove.SavedBranch.empty()) {
				words += QStringLiteral(". ") + QObject::tr("Your changes are kept on %1.").arg(QString::fromStdString(aMove.SavedBranch));
			}
			return words;
		}
	} // namespace

	auto agent_model_display_name(const QString& aModel) -> QString
	{
		auto       name    = aModel.trimmed();
		auto       context = QString{ };
		const auto bracket = name.indexOf(QLatin1Char{ '[' });
		if (bracket > 0 && name.endsWith(QLatin1Char{ ']' })) {
			// `claude-opus-5-5[1m]`: the window the agent asked for.
			context = name.mid(bracket + 1, name.size() - bracket - 2).toUpper();
			name    = name.left(bracket);
		}
		const auto        family  = [](const QString& aWord) { return aWord.left(1).toUpper() + aWord.mid(1).toLower(); };
		const auto        with    = [&context](QString aShown) { return context.isEmpty() ? aShown : aShown + QStringLiteral(" (") + context + QLatin1Char{ ')' }; };
		static const auto aliases = QStringList{ QStringLiteral("opus"), QStringLiteral("sonnet"), QStringLiteral("haiku"), QStringLiteral("fable") };
		if (aliases.contains(name.toLower())) {
			return with(QObject::tr("%1 (newest)").arg(family(name)));
		}
		// `claude-<family>-<major>[-<minor>][-<date>]`.
		auto parts = name.split(QLatin1Char{ '-' });
		if (parts.size() >= 3 && parts.front().compare(QStringLiteral("claude"), Qt::CaseInsensitive) == 0) {
			if (parts.size() >= 4 && parts.back().size() == 8) {
				parts.removeLast();
			}
			auto       majorOk = false;
			const auto major   = parts[2].toUInt(&majorOk);
			if (majorOk && parts[1].size() > 1 && parts.size() <= 4) {
				auto version = QString::number(major);
				if (parts.size() == 4) {
					auto       minorOk = false;
					const auto minor   = parts[3].toUInt(&minorOk);
					if (!minorOk || parts[3].size() > 2) {
						return aModel.trimmed();
					}
					version += QLatin1Char{ '.' } + QString::number(minor);
				}
				return with(family(parts[1]) + QLatin1Char{ ' ' } + version);
			}
		}
		return aModel.trimmed();
	}

	agent_tab_view::agent_tab_view(std::shared_ptr<agent_run_settings_source> aRunSettings, QWidget* aParent)
		: QWidget{ aParent }
		, RunSettingsSource{ std::move(aRunSettings) }
	{
		setObjectName(QStringLiteral("agentTab"));
		setAccessibleName(tr("Agent"));
		auto* const column = new QVBoxLayout{ this };
		column->setContentsMargins(0, 0, 0, 0);
		column->setSpacing(0);

		// The header (RFC-BPR-0130, header A as the owner amended it): the
		// one row every chat with an agent wears. Here it is the pull
		// request's title, ending in an ellipsis where it does not fit, and
		// History, whose first item is New session (owner, 2026-11-24: "move
		// new session into that menu as the top item so it doesn't take up
		// extra space on the drawer"). The revision the session reads is
		// History's last line and, when the head has moved, the card on the
		// question field; no chip says it while there is nothing to say.
		Header = new chat_header_view{ {
										   .Row     = QStringLiteral("agentContextRow"),
										   .Subject = QStringLiteral("agentSessionTitle"),
										   .Place   = QStringLiteral("agentSessionPlace"),
										   .Show    = QStringLiteral("agentSessionShow"),
										   .History = QStringLiteral("agentHistory"),
										   .Copy    = QStringLiteral("agentCopyConversation"),
										   .Close   = QStringLiteral("agentCloseChat"),
										   .Expand  = QStringLiteral("agentExpandChat"),
									   },
									   this };
		Header->row()->setContentsMargins(10, 8, 8, 8);
		Header->row()->setSpacing(5);
		SessionTitle = Header->subject();
		History      = Header->history_tool();
		// [[BPR-2377]], RFC-BPR-0130. The one History menu, the tour chat's
		// too: New session, a row a session (pencil, trash can, i), carrying
		// the open one over, Delete all sessions…, Copy conversation, Show
		// every run…, Reset agents…, the revision read.
		HistoryItems = new chat_history_menu{ core::chat_history_kind::agent_tab, *this, *History, QStringLiteral("agent") };
		HistoryMenu  = HistoryItems->menu();
		SessionMenu  = HistoryItems->rows();
		HistoryItems->set_dispatch({
			.AboutToShow      = [this] { if (NativeHistoryDispatch) { NativeHistoryDispatch(std::nullopt); } },
			.NewSession       = [this] { clear_session(); },
			.Open             = [this](const std::string& aId) { if (NativeHistoryDispatch) { NativeHistoryDispatch(aId); } },
			.CarryOver        = [this](const std::string& aId) { if (NativeHistoryDispatch) { NativeHistoryDispatch("replay:" + aId); } },
			.ViewOther        = { },
			.Edit             = [this](const std::string& aId, std::optional<std::string> aName) { if (SessionEditDispatch) { SessionEditDispatch(aId, std::move(aName)); } },
			.CopyConversation = [this] { copy_chat(); },
			.ShowEveryRun     = [this] { show_history(true); },
			.ResetAgents      = [this] { reset_agents(); },
		});
		// What History offers is core's, from what the tab is doing when asked.
		HistoryItems->set_state_source([this] {
			return chat_history_menu::chat_state{
				.AgentReady  = alive() && State != agent_tab_state::not_set_up && State != agent_tab_state::setting_up,
				.Closed      = false,
				.Running     = State == agent_tab_state::working,
				.Busy        = false,
				.ShownTurns  = Turns.size(),
				.Pinned      = State == agent_tab_state::head_moved,
				.EveryRun    = true,
				.ResetAgents = SetupView != nullptr,
				.Agent       = agent_name(),
			};
		});
		column->addWidget(Header);
		show_session_title();
		// The header is that one row (RFC-BPR-0130, header A): nothing is
		// said between it and the transcript. The "Native continuation"
		// heading that stood here is gone, as the owner accepted and then
		// asked again (2026-11-25: "I thought we were getting rid of 'Native
		// continuation' altogether"); what a session has to say of itself is
		// a notice on the question field.

		// Everything under the header row: an expanded tab holds it to a
		// readable measure while the row keeps the drawer's width.
		auto* const body       = new QWidget{ this };
		auto* const bodyColumn = new QVBoxLayout{ body };
		body->setObjectName(QStringLiteral("agentChatBody"));
		bodyColumn->setContentsMargins(0, 0, 0, 0);
		bodyColumn->setSpacing(0);
		Pages = new QStackedWidget{ body };
		bodyColumn->addWidget(Pages, 1);
		column->addWidget(body, 1);
		Header->set_measured_body(body);

		// Not set up: one sentence and one action.
		auto* const setup = new QAction{ tr("Set up an agent"), this };
		setup->setObjectName(QStringLiteral("agentSetUpAction"));
		connect(setup, &QAction::triggered, this, [this] {
			if (Setup) {
				Setup();
			}
		});
		Empty = new drawer_empty_state{ drawer_icon(drawer_glyph::agent, palette()), tr("Ask an agent about this pull request. Nothing it says is published unless you make it a comment."), setup, Pages };
		Empty->setObjectName(QStringLiteral("agentEmpty"));
		Pages->addWidget(Empty);

		// The conversation: the state's callout, the replies, the findings.
		Conversation     = new QWidget{ Pages };
		auto* const talk = new QVBoxLayout{ Conversation };
		talk->setContentsMargins(0, 0, 0, 0);
		talk->setSpacing(0);
		// RFC-BPR-0130 stage 5. The one transcript, in the Agent tab's card
		// look: the state's card, the ready card and the empty line lead it;
		// the turns; then the replies, the findings, the suggested prompts
		// and the queue. It keeps itself at its end and edged at its top.
		Transcript = new chat_transcript_view{ chat_transcript_view::names{
												   .Scroll        = QStringLiteral("agentConversationScroll"),
												   .Bubble        = QStringLiteral("agentTurnQuestion"),
												   .Question      = QStringLiteral("agentTurnQuestionText"),
												   .Steered       = QStringLiteral("agentTurnSteered"),
												   .Reply         = QStringLiteral("agentTurnAnswer"),
												   .Failure       = { },
												   .Ending        = QStringLiteral("agentTurnFooter"),
												   .CopyReply     = QStringLiteral("agentTurnCopy"),
												   .Resend        = { },
												   .Delete        = QStringLiteral("agentTurnDelete"),
												   .QuestionNote  = { },
												   .Activity      = QStringLiteral("agentTurnActivity"),
												   .Turns         = QStringLiteral("agentThread"),
												   .Turn          = QStringLiteral("agentTurn"),
												   .AskedTime     = QStringLiteral("agentTurnAskedTime"),
												   .SteeredColumn = QStringLiteral("agentTurnSteeredMessages"),
												   .Card          = QStringLiteral("agentTurnReply"),
												   .Recovery      = QStringLiteral("agentTurnRecovery"),
												   .AnsweredTime  = QStringLiteral("agentTurnAnsweredTime"),
											   },
											   Conversation, chat_transcript_look::card };
		Transcript->set_parts({
			// Owner decision (a): the answer reads as the agent wrote it, its
			// code coloured as comments' are; a reference the answer makes a
			// link opens its file at its line; any other link does nothing.
			.DressReader = [this](markdown_body_view& aReader) {
				aReader.set_link_dispatch([this](const std::string& aLink) { follow_link(QString::fromStdString(aLink)); });
				dress_answer(aReader); },
			.MakeAttachment =
				[this](const core::chat_turn& aTurn, const core::chat_attachment& aAttachment, QWidget* aHolder) {
					auto* const kept = record_of(aTurn.Id);
					return kept != nullptr ? make_attachment(*kept, aAttachment, aHolder) : nullptr;
				},
			.Act = [this](const std::string& aTurn, const chat_turn_gesture aGesture) { act_on_turn(aTurn, aGesture); },
			.DressBubble =
				[this](const core::chat_turn& aTurn, QWidget& aBubble, QVBoxLayout& aColumn, QLabel& aQuestion) {
					if (auto* const kept = record_of(aTurn.Id); kept != nullptr) {
						dress_question(*kept, aBubble, aColumn, aQuestion);
					}
				},
			.ReplyBody =
				[this](const core::chat_turn& aTurn) {
					auto* const kept = record_of(aTurn.Id);
					return kept != nullptr ? kept->Body.toStdString() : aTurn.Reply;
				},
			.Stop =
				[this] {
					if (Run.Stoppable) {
						stop_run();
					}
				},
			.ReplyIdentity =
				[this](const core::chat_turn& aTurn) {
					auto* const kept = record_of(aTurn.Id);
					return kept != nullptr && !kept->BodyKey.empty() ? kept->BodyKey : aTurn.Id;
				},
			.DressCard =
				[this](const core::chat_turn& aTurn, const chat_transcript_view::card_slots& aSlots) {
					if (auto* const kept = record_of(aTurn.Id); kept != nullptr) {
						dress_card(*kept, aSlots);
					}
				},
			.DressFoot =
				[this](const core::chat_turn& aTurn, QWidget& aCard, QLayout& aActions) {
					if (auto* const kept = record_of(aTurn.Id); kept != nullptr) {
						dress_foot(*kept, aCard, aActions);
					}
				},
			.DressEnding =
				[this](const core::chat_turn& aTurn, agent_run_status_line& aEnding) {
					if (const auto* const kept = record_of(aTurn.Id); kept != nullptr) {
						aEnding.setToolTip(kept->LineTip);
					}
				},
		});
		// The cards fit the drawer's width, not the other way round.
		Viewport = Transcript->viewport();
		Viewport->installEventFilter(this);
		auto* const content = Transcript->widget();
		auto* const lead    = Transcript->lead();
		auto* const trail   = Transcript->trail();
		// The state's card. A report of a run working or finished heads the
		// thread, here. A choice the next question waits on, and the report
		// of a run that stopped, stand on the question field instead
		// (`dock_banner`).
		BannerThread = lead;
		// RFC-BPR-0130 stage 6: the one notice card every chat draws.
		Banner        = new chat_notice_view{ core::chat_notice_form::card,
											  { .Notice  = QStringLiteral("agentStateBanner"),
												.Title   = QStringLiteral("agentStateTitle"),
												.Words   = QStringLiteral("agentStateText"),
												.Dismiss = QStringLiteral("agentStateDismiss"),
												.First   = QStringLiteral("agentStateFirst"),
												.Second  = QStringLiteral("agentStateSecond") },
											  content };
		BannerTitle   = Banner->title_label();
		BannerText    = Banner->words_label();
		BannerDismiss = Banner->dismiss_button();
		BannerFirst   = Banner->choice_button(0U);
		BannerSecond  = Banner->choice_button(1U);
		Banner->set_dispatch({ .Chose = [this](const core::chat_notice_action aAction) { choose_on_banner(aAction); },
							   .Dismissed =
								   [this] {
									   StoppedDismissed = true;
									   present_banner();
								   } });
		auto bold = BannerTitle->font();
		// RFC-BPR-0096, owner continue-at-latest amendment: "a few
		// non-agentic options and then a system prompt to just fix it". The
		// reconcile choices wrap on their own row, so the card never pans.
		BannerReconcile        = new QWidget{ Banner };
		auto* const reconciles = new detail::wrapping_row{ BannerReconcile };
		// Every choice on the card is the same chip: the three ways to carry
		// the work, then the card's own two. A choice that is a sentence, or
		// names an agent, takes a second line in a drawer narrower than its
		// words; none is cut.
		const auto reconcile = [&](const QString& aName, const bool aWraps) {
			auto* const choice = new quiet_push_button{ BannerReconcile };
			choice->setObjectName(aName);
			choice->set_word_wrap(aWraps);
			// A chip paints its whole rect, and is laid out by it.
			choice->setAttribute(Qt::WA_LayoutUsesWidgetRect);
			reconciles->addWidget(choice);
			return choice;
		};
		BannerRebase = reconcile(QStringLiteral("agentStateRebase"), false);
		BannerSave   = reconcile(QStringLiteral("agentStateSaveAndMove"), true);
		BannerAsk    = reconcile(QStringLiteral("agentStateAskToReconcile"), true);
		connect(BannerRebase, &QPushButton::clicked, this, [this] { choose_reconcile(core::conversation_reconcile::rebase); });
		connect(BannerSave, &QPushButton::clicked, this, [this] { choose_reconcile(core::conversation_reconcile::save_and_move); });
		connect(BannerAsk, &QPushButton::clicked, this, [this] { choose_reconcile(core::conversation_reconcile::ask_agent); });
		BannerReconcile->hide();
		Banner->add_above_choices(BannerReconcile);
		// What the stopped run wrote. It can be twenty lines of the agent's
		// errors, and the card stands on the question field: the log is as
		// tall as its lines up to `stopped_log_lines` and scrolls inside the
		// card past that. A line with no space in it (a path, a token) wraps
		// where it must, so the card never pans.
		LogBox             = new QWidget{ Banner };
		auto* const logCol = new QVBoxLayout{ LogBox };
		logCol->setContentsMargins(0, 4, 0, 0);
		logCol->setSpacing(0);
		Log = new QPlainTextEdit{ LogBox };
		Log->setObjectName(QStringLiteral("agentStateLog"));
		Log->setAccessibleName(tr("What the agent wrote"));
		Log->setReadOnly(true);
		Log->setFrameShape(QFrame::NoFrame);
		Log->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
		detail::hold_wrapped_text_still(*Log);
		Log->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
		Log->document()->setDocumentMargin(0);
		// The card's own ground shows through.
		Log->viewport()->setAutoFillBackground(false);
		Log->installEventFilter(this);
		logCol->addWidget(Log);
		LogBox->hide();
		Banner->add_below_choices(LogBox);
		lead->addWidget(Banner);
		// [[BPR-1753]]. The ready line once setup finishes, and what
		// the agent gets with each question.
		ReadyCard = new rounded{ rounded::look::ready, content };
		ReadyCard->setObjectName(QStringLiteral("agentReadyCard"));
		auto* const readyCol = new QVBoxLayout{ ReadyCard };
		readyCol->setContentsMargins(12, 10, 12, 10);
		readyCol->setSpacing(4);
		auto* const readyTop = new QHBoxLayout{ };
		ReadyTitle           = new QLabel{ ReadyCard };
		ReadyTitle->setObjectName(QStringLiteral("agentReadyTitle"));
		ReadyTitle->setFont(bold);
		ReadyTitle->setWordWrap(true);
		readyTop->addWidget(ReadyTitle, 1);
		auto* const dismiss = new quiet_tool_button{ ReadyCard };
		dismiss->setObjectName(QStringLiteral("agentReadyDismiss"));
		dismiss->setAutoRaise(true);
		dismiss->setText(QString{ QChar{ 0x2715 } });
		dismiss->setAccessibleName(tr("Dismiss"));
		connect(dismiss, &QToolButton::clicked, ReadyCard, &QWidget::hide);
		// [[BPR-1877]]. The suggestions show beside the Ready line; closing it
		// gives its place back to the empty tab's line.
		connect(dismiss, &QToolButton::clicked, this, [this] { refresh(); });
		readyTop->addWidget(dismiss, 0, Qt::AlignTop);
		readyCol->addLayout(readyTop);
		// Owner look v001: the ready line alone; the check's details and what
		// the agent gets wait, folded, under one disclosure.
		auto* const gets = new disclosure_button{ ReadyCard };
		gets->setObjectName(QStringLiteral("agentReadyGetsToggle"));
		gets->setText(tr("Details and what the agent gets"));
		gets->setCheckable(true);
		gets->setChecked(false);
		readyCol->addWidget(gets, 0, Qt::AlignLeft);
		ReadyText = new QLabel{ ReadyCard };
		ReadyText->setObjectName(QStringLiteral("agentReadyText"));
		ReadyText->setWordWrap(true);
		ReadyText->setTextFormat(Qt::PlainText);
		ReadyText->hide();
		readyCol->addWidget(ReadyText);
		ReadyGets = new QLabel{ ReadyCard };
		ReadyGets->setObjectName(QStringLiteral("agentReadyGets"));
		ReadyGets->setWordWrap(true);
		ReadyGets->setTextFormat(Qt::PlainText);
		ReadyGets->setTextInteractionFlags(Qt::TextSelectableByMouse);
		ReadyGets->hide();
		readyCol->addWidget(ReadyGets);
		connect(gets, &QToolButton::toggled, this, [this](const bool aOpen) {
			ReadyText->setVisible(aOpen);
			ReadyGets->setVisible(aOpen);
		});
		ReadyCard->hide();
		lead->addWidget(ReadyCard);
		// RFC-BPR-0141 ([[BPR-2562]]). What babysitting prepared waits here,
		// each answer marked as prepared, until discarded.
		Prepared = new prepared_answers_view{ content };
		Prepared->set_ask_more_dispatch([this](const QString& aQuestion, const QString& aAnswer, const bool aCheckAnswer) {
			if (AskMoreDispatch) {
				AskMoreDispatch(aQuestion, aAnswer, aCheckAnswer);
			}
			Composer->setPlaceholderText(tr("Ask more about this answer…"));
			Composer->setFocus(Qt::OtherFocusReason);
		});
		lead->addWidget(Prepared);
		// Owner look v003: with nothing asked, an icon and a line, as the
		// agent drawers show it; the suggested prompts wait above the field.
		EmptyIntro              = new QWidget{ content };
		auto* const introColumn = new QVBoxLayout{ EmptyIntro };
		introColumn->setContentsMargins(0, 36, 0, 12);
		introColumn->setSpacing(6);
		auto* const introIcon = new QLabel{ EmptyIntro };
		introIcon->setObjectName(QStringLiteral("agentEmptyIcon"));
		introIcon->setPixmap(drawer_icon(drawer_glyph::agent, palette()).pixmap(32, 32));
		introColumn->addWidget(introIcon, 0, Qt::AlignHCenter);
		auto* const introTitle = new QLabel{ tr("Ask about this pull request"), EmptyIntro };
		introTitle->setObjectName(QStringLiteral("agentEmptyTitle"));
		introTitle->setFont(bold);
		introColumn->addWidget(introTitle, 0, Qt::AlignHCenter);
		auto* const introText = new QLabel{ tr("The agent reads the pull request at its head. Nothing it says is published unless you make it a comment."), EmptyIntro };
		introText->setWordWrap(true);
		introText->setAlignment(Qt::AlignHCenter);
		introText->setForegroundRole(QPalette::PlaceholderText);
		introColumn->addWidget(introText);
		EmptyIntro->hide();
		lead->addWidget(EmptyIntro);
		// The thread, each question and its answer oldest first, is the
		// transcript's own; what follows it is its trail.
		Cards      = new QWidget{ content };
		CardColumn = new QVBoxLayout{ Cards };
		CardColumn->setContentsMargins(0, 0, 0, 0);
		CardColumn->setSpacing(8);
		trail->addWidget(Cards);
		// Owner decision (a) 2026-10-23: suggested prompts, each sent as
		// written. Owner look v005 ("I want the suggestions to draw more like
		// they're in the chat window rather than attached to the bottom pane.
		// That way they show up after the last chat message not overtop of
		// it"): they are the thread's last item and scroll with it.
		// [[BPR-1934]]. One component, which the tour chats show too.
		Suggestions = new agent_suggestion_list{ tr("Ask about this pull request, or try:"), content };
		Suggestions->set_choose_dispatch([this](const QString& aKey, const bool aEditFirst) { choose_prompt(aKey, aEditFirst); });
		trail->addWidget(Suggestions);
		// RFC-BPR-0128 with RFC-BPR-0126's queue (owner, 2026-11-14: "a plain
		// click queues it"). What waits its turn, in words.
		QueueNote = new QLabel{ content };
		QueueNote->setObjectName(QStringLiteral("agentQueueNote"));
		QueueNote->setWordWrap(true);
		QueueNote->setTextFormat(Qt::PlainText);
		QueueNote->hide();
		trail->addWidget(QueueNote);
		// RFC-BPR-0126 ([[BPR-2151]]). The session's waiting messages, each
		// with Edit (a typed one, held while edited), Remove and Move up and
		// down, and Pause or Resume for the queue.
		QueueList = new agent_pending_list{ content };
		QueueList->setObjectName(QStringLiteral("agentQueueList"));
		trail->addWidget(QueueList);
		// [[BPR-1847]], owner 2026-11-03: "doesn't make sense to show
		// suggested prompts before the wizard completes." While the setup
		// is unfinished and not on screen, its way in stands where they would.
		SetupPrompt = new QWidget{ content };
		SetupPrompt->setObjectName(QStringLiteral("agentSuggestionsSetup"));
		auto* const setupRow = new QHBoxLayout{ SetupPrompt };
		setupRow->setContentsMargins(0, 2, 0, 0);
		setupRow->setSpacing(6);
		auto* const setupLine = new QLabel{ tr("Suggested prompts appear once the agent is set up."), SetupPrompt };
		setupLine->setObjectName(QStringLiteral("agentSuggestionsSetupLine"));
		setupLine->setForegroundRole(QPalette::PlaceholderText);
		setupLine->setWordWrap(true);
		setupRow->addWidget(setupLine, 1);
		auto* const finish = new quiet_push_button{ tr("Finish setup"), SetupPrompt };
		finish->setObjectName(QStringLiteral("agentSuggestionsSetupFinish"));
		finish->setFlat(true);
		connect(finish, &QPushButton::clicked, this, [this] { open_setup(); });
		setupRow->addWidget(finish, 0, Qt::AlignTop);
		SetupPrompt->hide();
		trail->addWidget(SetupPrompt);
		talk->addWidget(Transcript, 1);

		// The question field: the words, its context chips, Context and Ask.
		auto* const ask = new QWidget{ Conversation };
		ask->setObjectName(QStringLiteral("agentQuestion"));
		auto* const askCol = new QVBoxLayout{ ask };
		askCol->setContentsMargins(10, 8, 10, 10);
		askCol->setSpacing(6);
		BannerDock = askCol;
		// Owner look v003 ("This bottom menu area is a big mess") and the
		// Claude Code and Codex composers: one rounded field. Any added
		// context, the words, a thin rule, and one row: Context and
		// Suggestions as icons and what the agent may read on the left; the
		// agent · model · effort pill and Send on the right.
		// RFC-BPR-0130 stage 2: the one composer every chat places, its
		// words the tab's own (stage 5).
		auto* const field    = new chat_composer{ { .Field = QStringLiteral("agentQuestionField"), .Text = QStringLiteral("agentQuestionText"), .Send = QStringLiteral("agentAsk"), .Stop = QStringLiteral("agentStop") }, ask };
		Field                = field;
		Composer             = field->text();
		auto* const composer = Composer;
		composer->setAccessibleName(tr("Message to the agent"));
		auto* const fieldCol = field->chips();
		field->installEventFilter(this);
		Chips = chip_label(field, QStringLiteral("agentContextChips"));
		Chips->setForegroundRole(QPalette::PlaceholderText);
		Chips->setWordWrap(true);
		Chips->hide();
		fieldCol->addWidget(Chips);
		// [[BPR-1773]]. The conversation the next questions are about: what
		// it is, and a close button. It stays until it is closed, so a
		// follow-up is about the same conversation.
		ConversationChip = new rounded{ rounded::look::card, field };
		ConversationChip->setObjectName(QStringLiteral("agentConversationChip"));
		auto* const chipRow = new QHBoxLayout{ ConversationChip };
		chipRow->setContentsMargins(8, 3, 2, 3);
		chipRow->setSpacing(4);
		ConversationText = new QLabel{ ConversationChip };
		ConversationText->setObjectName(QStringLiteral("agentConversationChipText"));
		ConversationText->setTextFormat(Qt::PlainText);
		ConversationText->setWordWrap(true);
		chipRow->addWidget(ConversationText, 1);
		ConversationClose = make_drawer_tool(ConversationChip, drawer_icon(drawer_glyph::close, palette()), tr("Stop asking about this conversation"), QStringLiteral("agentConversationChipClose"));
		ConversationClose->set_surface(QPalette::Base);
		connect(ConversationClose, &QToolButton::clicked, this, [this] {
			if (ConversationDismiss) {
				ConversationDismiss();
			}
		});
		chipRow->addWidget(ConversationClose, 0, Qt::AlignTop);
		ConversationChip->hide();
		fieldCol->addWidget(ConversationChip);
		// [[BPR-2002]], RFC-BPR-0102. The selected lines, attached: the
		// question is about them. Its close button detaches them from the
		// next questions and leaves the diff's selection alone.
		LinesChip = new rounded{ rounded::look::card, field };
		LinesChip->setObjectName(QStringLiteral("agentLinesChip"));
		auto* const linesRow = new QHBoxLayout{ LinesChip };
		linesRow->setContentsMargins(8, 3, 2, 3);
		linesRow->setSpacing(4);
		LinesText = new QLabel{ LinesChip };
		LinesText->setObjectName(QStringLiteral("agentLinesChipText"));
		LinesText->setTextFormat(Qt::PlainText);
		linesRow->addWidget(LinesText, 1);
		LinesClose = make_drawer_tool(LinesChip, drawer_icon(drawer_glyph::close, palette()), tr("Don't attach these lines"), QStringLiteral("agentLinesChipClose"));
		LinesClose->setAccessibleName(tr("Detach the selected lines"));
		connect(LinesClose, &QToolButton::clicked, this, [this] {
			LinesDetached = true;
			refresh_suggestions();
		});
		linesRow->addWidget(LinesClose, 0, Qt::AlignTop);
		LinesChip->setToolTip(tr("The question is about these lines. The agent can still read the whole pull request."));
		LinesChip->hide();
		// RFC-BPR-0125 (Q2). Beside the lines chip, the suggested prompt the
		// field holds as a draft: the question keeps its subject and kind
		// until this is closed or the field is emptied.
		MacroChip = new rounded{ rounded::look::card, field };
		MacroChip->setObjectName(QStringLiteral("agentMacroChip"));
		auto* const macroRow = new QHBoxLayout{ MacroChip };
		macroRow->setContentsMargins(8, 3, 2, 3);
		macroRow->setSpacing(4);
		MacroText = new QLabel{ MacroChip };
		MacroText->setObjectName(QStringLiteral("agentMacroChipText"));
		MacroText->setTextFormat(Qt::PlainText);
		macroRow->addWidget(MacroText, 1);
		MacroClose = make_drawer_tool(MacroChip, drawer_icon(drawer_glyph::close, palette()), tr("Send what you wrote as a typed question"), QStringLiteral("agentMacroChipClose"));
		MacroClose->setAccessibleName(tr("Remove the suggested prompt"));
		connect(MacroClose, &QToolButton::clicked, this, [this] {
			DraftedMacro.reset();
			present_macro_chip();
			Composer->setFocus(Qt::OtherFocusReason);
		});
		macroRow->addWidget(MacroClose, 0, Qt::AlignTop);
		MacroChip->hide();
		auto* const attachedRow = new QHBoxLayout{ };
		attachedRow->setContentsMargins(0, 0, 0, 0);
		attachedRow->setSpacing(4);
		attachedRow->addWidget(LinesChip);
		attachedRow->addWidget(MacroChip);
		attachedRow->addStretch(1);
		fieldCol->addLayout(attachedRow);
		composer->setPlaceholderText(tr("Ask about this pull request…"));
		composer->setToolTip(send_tip());
		// [[BPR-1916]]. `/name` completion of the person's own skills, the
		// composer's own.
		SkillCompletion = field->skills();
		// [[BPR-2148]] (Q6). `/p ` lists the prompts a press would find now.
		SkillCompletion->set_prompt_names(
			[this] {
				return alive() && PromptSource ? PromptSource(prompt_view()).Pressable : std::vector<core::prompt_offer>{ };
			},
			[this](const QString& aKey) { draft_prompt_here(aKey); });
		// RFC-BPR-0125 (Q2). An emptied field holds no suggested prompt.
		connect(composer, &QPlainTextEdit::textChanged, this, [this] {
			if (DraftedMacro && Composer->toPlainText().trimmed().isEmpty()) {
				DraftedMacro.reset();
				present_macro_chip();
			}
			// Words typed while a turn runs would follow it: Send says how.
			present_send();
		});
		Notice = new QLabel{ field };
		Notice->setObjectName(QStringLiteral("agentComposerNotice"));
		Notice->setWordWrap(true);
		Notice->setForegroundRole(QPalette::PlaceholderText);
		Notice->hide();
		field->under_text()->addWidget(Notice);
		auto* const askRow = field->tools();
		AskRow             = field->send_row();
		// [[BPR-2002]]. Attaches the lines selected in the code again, after
		// the chip's close button detached them.
		Context = make_drawer_tool(field, drawer_icon(drawer_glyph::plus, palette()), tr("Attach the lines selected in the code"), QStringLiteral("agentAddContext"));
		Context->set_surface(QPalette::Base);
		connect(Context, &QToolButton::clicked, this, [this] { attach_lines(); });
		askRow->addWidget(Context);
		// Owner look v004 ("I would like the suggestions to come back where
		// they were in the chat window... maybe turn the suggestion prompts
		// into a toggle to show/hide them instead of a drop down"): the
		// prompts stay above the field, and this shows or hides them; the
		// host keeps the choice.
		SuggestionsMenu = make_drawer_tool(field, drawer_icon(drawer_glyph::agent, palette()), tr("Hide the suggested prompts"), QStringLiteral("agentSuggestionsToggle"));
		SuggestionsMenu->set_surface(QPalette::Base);
		SuggestionsMenu->setCheckable(true);
		SuggestionsMenu->setChecked(true);
		SuggestionsMenu->setAccessibleName(tr("Suggested prompts"));
		connect(SuggestionsMenu, &QToolButton::toggled, this, [this](const bool aShown) {
			SuggestionsMenu->setToolTip(aShown ? tr("Hide the suggested prompts") : tr("Show the suggested prompts"));
			refresh_suggestions();
			if (SuggestionsObserver) {
				SuggestionsObserver(aShown);
			}
		});
		askRow->addWidget(SuggestionsMenu);
		// [[BPR-2002]], RFC-BPR-0102: no scope list. It bounded nothing; the
		// lines chip is the one thing that differs between questions.
		// Owner decision (c) and amendment 2026-10-23: the agent, model and
		// effort as a pill in the field. [[BPR-1924]]: a row of its own under
		// the tools when the field is too narrow for it whole.
		// [[BPR-1878]]: one source behind this pill and the Tour tab's.
		RunSettingsSource->Choose   = [this](const std::uint64_t aProfile) { return choose_agent(aProfile); };
		RunSettingsSource->Dispatch = [this](const std::uint64_t aProfile, std::optional<std::string> aModel, std::optional<std::string> aEffort) {
			return RunSettingsDispatch && RunSettingsDispatch(aProfile, std::move(aModel), std::move(aEffort));
		};
		RunSettingsSource->Catalog = [this](const std::uint64_t aProfile) {
			if (CatalogDispatch) {
				CatalogDispatch(aProfile);
			}
		};
		RunSettingsSource->Setup = [this] {
			if (Setup) {
				Setup();
			}
		};
		RunSettingsSource->Refused = [this](const QString& aWhy) {
			Notice->setText(aWhy);
			Notice->show();
		};
		// [[BPR-2051]], owner decision 2026-11-11 ("A + footer 1"): the
		// picker left the drawers for the pull request window's footer, one
		// choice for the Agent tab, the tour chat, Enhance and Draft the tour.
		// A bare /model or /effort opens that picker (`agent_tab_intents::OpenRunSettings`).
		Ask = field->send_button();
		Ask->setToolTip(send_tip());
		// Send, or Stop while the agent works (`core::decide_chat_send`):
		// Return and Send ask; Command+Return asks the other way, so a slash
		// command is read the same way from either.
		field->set_dispatch({
			.Send =
				[this](const bool aOpposite) {
					Opposite = aOpposite;
					this->ask();
					Opposite = false;
				},
			.Stop = [this] { stop_run(); },
		});
		PickerRow = new QHBoxLayout{ };
		PickerRow->setSpacing(0);
		PickerRow->addStretch(1);
		field->under_row()->addLayout(PickerRow);
		// [[BPR-1817]]. Why the last send produced no turn, said directly
		// above the field it came from, in the danger look the stopped
		// banner uses, until the reviewer sends again or closes it.
		Refusal     = new chat_notice_view{ core::chat_notice_form::strip,
											{ .Notice = QStringLiteral("agentSendRefusal"), .Words = QStringLiteral("agentSendRefusalText"), .Dismiss = QStringLiteral("agentSendRefusalClose") },
											ask };
		RefusalText = Refusal->words_label();
		Refusal->set_dispatch({ .Dismissed = [this] { hide_send_refusal(); } });
		// The session's notices, as the tour's chat places its own: under the
		// transcript and over the field, said only when there is something to
		// say, in the quiet ink. RFC-BPR-0130: "That a conversation was
		// carried over, or cannot be continued by the chosen agent: a
		// notice, only then." The card that asks which revision to go on
		// with stands under them, on the field (`dock_banner`).
		SessionLine   = new chat_notice_view{ core::chat_notice_form::line, { .Notice = QStringLiteral("agentSessionNoticeLine"), .Words = QStringLiteral("agentSessionNotice") }, ask };
		SessionNotice = SessionLine->words_label();
		askCol->addWidget(SessionLine);
		// RFC-BPR-0096, owner continue-at-latest amendment (owner, 2026-11-24:
		// "a session in the same PR? yes single checkout"). A conversation
		// whose shared checkout another one's turn moved says so when opened;
		// nothing was sent to it, and its next question tells the agent.
		ConversationMoved = side_chat::quiet(side_chat::small(new QLabel{ ask }));
		ConversationMoved->setObjectName(QStringLiteral("agentConversationMoved"));
		ConversationMoved->setWordWrap(true);
		ConversationMoved->setTextFormat(Qt::PlainText);
		ConversationMoved->hide();
		askCol->addWidget(ConversationMoved);
		// RFC-BPR-0131 ([[BPR-2427]]). What an Antigravity agent may see,
		// said before the first send.
		ReviewScope = side_chat::quiet(side_chat::small(new QLabel{ ask }));
		ReviewScope->setObjectName(QStringLiteral("agentReviewScope"));
		ReviewScope->setWordWrap(true);
		ReviewScope->setTextFormat(Qt::PlainText);
		ReviewScope->hide();
		askCol->addWidget(ReviewScope);
		askCol->addWidget(Refusal);
		askCol->addWidget(field);
		// [[BPR-2002]]. What is true about what the agent reads, said once:
		// [[BPR-2038]], owner look on RFC-BPR-0101 AC08 ("this agent can read
		// whole PR thing is way too long ... needs to be a tooltip"), in the
		// field's tooltip, which its chips and buttons override with their own.
		field->setToolTip(tr("The agent can read the whole pull request; attached lines only tell it where you are looking."));
		talk->addWidget(ask);
		Pages->addWidget(Conversation);

		// History: the private history, with the way back.
		HistoryPage         = new QWidget{ Pages };
		auto* const histCol = new QVBoxLayout{ HistoryPage };
		histCol->setContentsMargins(0, 0, 0, 0);
		auto* const back = new quiet_push_button{ tr("Back to the conversation"), HistoryPage };
		back->setObjectName(QStringLiteral("agentHistoryBack"));
		back->setFlat(true);
		connect(back, &QPushButton::clicked, this, [this] { show_history(false); });
		histCol->addWidget(back, 0, Qt::AlignLeft);
		EveryRun = histCol;
		Pages->addWidget(HistoryPage);

		// The turns' times read as near words; a minute refreshes them.
		auto* const minutes = new QTimer{ this };
		minutes->setInterval(60'000);
		connect(minutes, &QTimer::timeout, this, [this] { refresh_times(); });
		minutes->start();
		Ticker = new QTimer{ this };
		Ticker->setInterval(1000);
		connect(Ticker, &QTimer::timeout, this, [this] {
			present_banner();
			update_turn();
		});
		AnswerPacer = new QTimer{ this };
		AnswerPacer->setSingleShot(true);
		AnswerPacer->setInterval(100);
		connect(AnswerPacer, &QTimer::timeout, this, [this] {
			if (AnswerPending && alive()) {
				AnswerPending = false;
				update_turn();
				AnswerPacer->start();
			}
		});
		refresh();
	}

	agent_tab_view::~agent_tab_view()
	{
		Dying = true;
		// [[BPR-1878]]. Another picker on this source may outlive the tab.
		if (RunSettingsSource) {
			RunSettingsSource->Choose        = { };
			RunSettingsSource->Dispatch      = { };
			RunSettingsSource->Catalog       = { };
			RunSettingsSource->Setup         = { };
			RunSettingsSource->Refused       = { };
			RunSettingsSource->ToggleScratch = { };
			RunSettingsSource->OpenScratch   = { };
		}
	}

	void agent_tab_view::present_run(agent_tab_run aRun, const agent_tab_run_change aChange)
	{
		Run = std::move(aRun);
		switch (aChange) {
		case agent_tab_run_change::quiet: return;
		// [[BPR-1753]], owner look v001 ("no indication anything
		// happened"). The working line follows the request as it moves, with
		// the time it has taken, so a long run never looks like nothing.
		case agent_tab_run_change::progressed: progress(); return;
		case agent_tab_run_change::actions:    refresh(); return;
		case agent_tab_run_change::agent:
			refresh();
			// Another agent is another question: what refused the last one
			// may not refuse this one.
			hide_send_refusal();
			return;
		}
	}

	void agent_tab_view::present_chat(const side_chat_projection& aChat)
	{
		// What the session's chat says moves the tab when its replies, or
		// whether it may be sent to or waits on a choice, change.
		const auto before  = std::pair{ chat_sendable(), continuation_required() };
		const auto replies = !ChatShown || ChatShown->Session.Id != aChat.Session.Id || ChatShown->Replies != aChat.Replies;
		ChatShown          = aChat;
		if (replies || before != std::pair{ chat_sendable(), continuation_required() }) {
			refresh();
		}
	}

	void agent_tab_view::present_findings(const application::agent_finding_delivery& aDelivery)
	{
		FindingsShown = aDelivery;
		++FindingsPresented;
		refresh();
	}

	void agent_tab_view::set_intents(agent_tab_intents aIntents) { Intents = std::move(aIntents); }

	void agent_tab_view::adopt_every_run(QWidget& aRuns)
	{
		aRuns.setParent(HistoryPage);
		EveryRun->addWidget(&aRuns, 1);
		aRuns.show();
	}

	auto agent_tab_view::chat_sendable() const -> bool { return ChatShown && !ChatShown->Continuations.Required; }

	auto agent_tab_view::continuation_required() const -> bool { return ChatShown && ChatShown->Continuations.Required && !ChatShown->Continuations.Choices.empty(); }

	auto agent_tab_view::chat_head_text() const -> QString
	{
		if (!ChatShown) {
			return { };
		}
		const auto head = core::canonical_hex(ChatShown->Session.Binding.HeadOid);
		return QString::fromUtf8(head.view().data(), static_cast<qsizetype>(head.view().size()));
	}

	void agent_tab_view::start_review()
	{
		if (Run.Startable && Intents.Start) {
			Intents.Start();
		}
	}

	void agent_tab_view::stop_run()
	{
		if (Run.Stoppable && Intents.Stop) {
			Intents.Stop();
		}
	}

	void agent_tab_view::send_question(const QString& aText)
	{
		if (!chat_sendable()) {
			return;
		}
		if (Intents.Send) {
			Intents.Send({ .Text = aText, .Question = LastQuestion, .SkillText = SendingMacro ? SendingMacro->SkillText : std::nullopt });
		}
		// [[BPR-2227]], RFC-BPR-0129. The block Features this question
		// declares, read as the launch reads them: a suggested prompt's own
		// text or the typed words, never a value filled into them.
		{
			const auto declaration = application::agent_tab_turn_declaration_of(LastQuestion ? LastQuestion->EntryPoint : core::agent_entry_point::ask_about_selection,
																				LastQuestion ? LastQuestion->Operation : std::nullopt, LastQuestion ? LastQuestion->Result : std::nullopt);
			const auto own         = SendingMacro && SendingMacro->SkillText ? *SendingMacro->SkillText : aText.toStdString();
			const auto texts       = std::array{ std::string_view{ own } };
			PendingDeclared        = declaration.OwnWords ? application::declared_block_features(declaration.Result, texts) : std::vector<std::string>{ };
		}
		// What was asked is read once it is sent, by Send or by the keyboard.
		PendingQuestion   = aText.trimmed();
		PendingName       = SendingMacro && SendingMacro->Name != *PendingQuestion ? SendingMacro->Name : QString{ };
		PendingEdited     = !PendingName.isEmpty() && !core::prompt_sent_unedited(PendingQuestion->toStdString(), SendingMacro->Expansion.toStdString());
		PendingReview     = false;
		PendingKeepsField = KeepingDraft;
		PendingAbout      = ConversationShown;
		PendingReturning  = SendingReturning;
		PendingExplain    = SendingExplain;
		// RFC-BPR-0143 AC09. A check question, by the chip or the menu.
		PendingCheck   = SendingCheck || (ConversationShown.has_value() && ConversationShown->Check);
		PendingSuggest = SendingSuggest;
		PendingPlace   = SendingPlace;
		// [[BPR-1773]]. Where its answer's Draft comment would go is
		// decided now, while what it was asked on is on screen.
		PendingDraftTarget = DraftTargetSource ? std::optional{ DraftTargetSource() } : std::nullopt;
	}

	void agent_tab_view::choose_continuation(const core::agent_continuation aChoice)
	{
		if (continuation_required() && std::ranges::contains(ChatShown->Continuations.Choices, aChoice) && Intents.Continue) {
			Intents.Continue(aChoice);
		}
	}

	void agent_tab_view::act_on_finding(const std::size_t aOrdinal, const finding_queue_action aAction)
	{
		if (Intents.Finding) {
			Intents.Finding(aOrdinal, aAction);
		}
	}

	void agent_tab_view::set_setup_dispatch(std::function<void()> aDispatch) { Setup = std::move(aDispatch); }

	void agent_tab_view::open_setup()
	{
		// At the setup's first unfinished step, not pinned to it, so the
		// setup closes on its Ready line once that step is done.
		if (SetupView != nullptr) {
			SetupView->begin(core::setup_step::ready);
		} else if (Setup) {
			Setup();
		}
	}

	auto agent_tab_view::setup_readiness() const -> agent_setup_readiness
	{
		if (SetupView != nullptr && !SetupView->projection().Detected) {
			return agent_setup_readiness::checking;
		}
		const auto verdict = suggestions_verdict();
		return verdict == core::agent_suggestions_verdict::no_agent || verdict == core::agent_suggestions_verdict::setup_unfinished ? agent_setup_readiness::unfinished : agent_setup_readiness::ready;
	}

	void agent_tab_view::set_readiness_observer(std::function<void()> aObserver)
	{
		ReadinessObserver = std::move(aObserver);
		ToldReadiness.reset();
		refresh_suggestions();
	}

	void agent_tab_view::focus_question()
	{
		if (!alive()) {
			return;
		}
		show_history(false);
		if (Composer->isVisible()) {
			Composer->setFocus(Qt::OtherFocusReason);
		}
	}

	void agent_tab_view::show_history(const bool aShown)
	{
		if (aShown) {
			Pages->setCurrentWidget(HistoryPage);
			return;
		}
		Pages->setCurrentWidget(State == agent_tab_state::setting_up       ? static_cast<QWidget*>(SetupView)
									: State == agent_tab_state::not_set_up ? static_cast<QWidget*>(Empty)
																		   : Conversation);
	}

	void agent_tab_view::adopt_setup(agent_setup_view& aSetup)
	{
		SetupView = &aSetup;
		Pages->addWidget(SetupView);
		SetupView->set_change_observer([this] { refresh(); });
		// Owner look v006 ("I dont think we should have this option to go back
		// to the wizard, actually we can keep it if it's a "reset agents"
		// which clears all settings and goes back to the wizard fresh"):
		// History's Reset agents…, offered once there is a setup to reset.
		refresh();
	}

	void agent_tab_view::present_ready(const QString& aTitle, const QString& aText, const QString& aGets)
	{
		ReadyTitle->setText(aTitle);
		ReadyText->setText(aText);
		ReadyGets->setText(aGets);
		ReadyCard->setVisible(!aTitle.isEmpty());
		// [[BPR-1877]]. The whole tab, so the Ready line takes the empty tab's
		// line's place at once and the suggestions follow straight under it.
		refresh();
	}

	void agent_tab_view::refresh()
	{
		if (!alive()) {
			return;
		}
		for (const auto& entry : CardEntries) {
			show_card_keep(entry);
		}
		// The agent the tab asks may have changed: the notice names it, and
		// ([[BPR-2427]]) the scope line says what it may see.
		present_session_notice();
		present_review_scope();
		const auto setUp      = Run.Offered > 0U;
		const auto running    = Run.Stoppable;
		const auto status     = Run.Status;
		const auto failed     = status.startsWith(QStringLiteral("Finished:")) && !status.contains(QStringLiteral("success"));
		const auto moved      = continuation_required();
		const auto setting    = SetupView != nullptr && SetupView->needed();
		const auto wasWorking = State == agent_tab_state::working;
		State                 = setting ? agent_tab_state::setting_up
			: !setUp                    ? agent_tab_state::not_set_up
			: running                   ? agent_tab_state::working
			: moved                     ? agent_tab_state::head_moved
			: failed                    ? agent_tab_state::stopped
										: agent_tab_state::idle;
		if (State == agent_tab_state::working && !wasWorking) {
			StoppedDismissed = false;
			Started.start();
			Ticker->start();
			ReadyCard->hide();
		} else if (State != agent_tab_state::working && wasWorking) {
			Ticker->stop();
			// [[BPR-1817]]. "Still answering" no longer is.
			if (ShownRefusal == core::agent_send_refusal::request_in_flight) {
				hide_send_refusal();
			}
			// A request that just ended says so, whatever it found.
			Finished = Run.Outcome == application::agent_run_outcome::success;
			// [[BPR-2495]]. A turn that settled while the run still counted as
			// working drew its fix with Try this fix off; the run has ended
			// now, so the press is offered.
			if (!Turns.empty() && Turns.back().Fix != turn::fix_stage::none) {
				show_fix(Turns.back());
			}
		}
		if (State == agent_tab_state::working) {
			Finished = false;
		}
		if ((State == agent_tab_state::working) != wasWorking) {
			if (auto* const scroll = qobject_cast<QScrollArea*>(Viewport != nullptr ? Viewport->parentWidget() : nullptr); scroll != nullptr) {
				stick_to_bottom::attach(*scroll).set_turn_running(State == agent_tab_state::working);
			}
		}
		if (Pages->currentWidget() != HistoryPage || setting) {
			Pages->setCurrentWidget(setting ? static_cast<QWidget*>(SetupView) : State == agent_tab_state::not_set_up ? static_cast<QWidget*>(Empty)
																													  : Conversation);
		}
		refresh_send_label();
		// The added context, above the words, only when there is some.
		Chips->setText(side_chat_chips_words(ChatShown));
		Chips->setVisible((ChatShown ? ChatShown->Chips.size() : 0U) > 0U);
		present_send();
		present_banner();
		rebuild_findings();
		EmptyIntro->setVisible(Turns.empty() && (State == agent_tab_state::idle || State == agent_tab_state::stopped) && !ReadyCard->isVisible());
		refresh_history();
		// Claude's effort list is fetched when the tab can show it.
		if (isVisible() && CatalogDispatch && State != agent_tab_state::setting_up && State != agent_tab_state::not_set_up) {
			if (const auto* const settings = RunSettingsSource->current(); settings != nullptr && settings->Listing == agent_model_listing::not_offered) {
				CatalogDispatch(settings->Profile);
			}
		}
		refresh_suggestions();
		update_turn();
		present_turn_actions();
	}

	void agent_tab_view::progress()
	{
		if (!alive()) {
			return;
		}
		// RFC-BPR-0130 stage 5. The core folds what the run is seen doing and
		// says when a turn begins.
		const auto step = core::reduce_agent_live_turn(Live, observe_run());
		Live            = step.Turn;
		if (step.PhaseChanged) {
			if (step.Began) {
				begin_turn();
			}
			// A phase change renders now, through refresh, and owes nothing.
			AnswerPending = false;
			refresh();
			return;
		}
		present_banner();
		if (AnswerPacer->isActive()) {
			AnswerPending = true;
		} else {
			update_turn();
			AnswerPacer->start();
		}
		// [[BPR-1817]]. A refusal the host named after a send, before any
		// turn began, is said beside the composer rather than only on the
		// hidden launch panel. A refusal for some other surface's request is
		// not this composer's.
		if (Run.Refusals != RefusalsSeen) {
			RefusalsSeen = Run.Refusals;
			if (PendingQuestion || PendingReview) {
				refuse_send(core::agent_send_refusal::launch_refused, Run.LastRefusal);
			}
		}
	}

	auto agent_tab_view::observe_run() const -> core::agent_live_observation
	{
		auto seen = core::agent_live_observation{ };
		switch (Run.Phase) {
		case agent_tab_run_phase::idle:      seen.Phase = core::agent_live_phase::idle; break;
		case agent_tab_run_phase::preparing: seen.Phase = core::agent_live_phase::preparing; break;
		case agent_tab_run_phase::running:   seen.Phase = core::agent_live_phase::running; break;
		}
		seen.WorkspaceChecking = Run.WorkspaceChecking;
		seen.Written           = Run.Output.trimmed().toStdString();
		seen.LatestLine        = Run.LatestLine.toStdString();
		seen.Steered           = Run.Steered;
		seen.Cost              = Run.RunningCost;
		if (Run.ActivityReported) {
			seen.Activity          = Run.Activity;
			seen.ActivityStartedMs = Run.ActivityStartedMs;
		}
		seen.FilesOnly = Run.FilesOnly;
		return seen;
	}

	void agent_tab_view::begin_turn()
	{
		hide_send_refusal();
		auto next = turn{ };
		if (PendingReview || !PendingQuestion) {
			next.Review   = true;
			next.Question = tr("Review this pull request");
		} else {
			next.Question    = *PendingQuestion;
			next.Name        = PendingName;
			next.Edited      = PendingEdited;
			next.About       = PendingAbout;
			next.DraftTarget = PendingDraftTarget;
			next.Returning   = PendingReturning;
			next.Explain     = PendingExplain;
			next.Check       = PendingCheck;
			if (!next.Explain.isEmpty()) {
				next.ContextFile = next.Explain;
			}
			next.SuggestChange = PendingSuggest;
			next.PlaceComment  = std::exchange(PendingPlace, false);
			next.Declared      = std::move(PendingDeclared);
			if (!next.SuggestChange.isEmpty()) {
				next.ContextFile = next.SuggestChange;
			}
			// Sent: the field is ready for the next question, unless it
			// holds what the reviewer typed before a suggestion was sent.
			if (!PendingKeepsField) {
				Composer->clear();
			}
		}
		PendingKeepsField = false;
		PendingDeclared.clear();
		PendingQuestion.reset();
		PendingAbout.reset();
		PendingName.clear();
		PendingEdited = false;
		PendingDraftTarget.reset();
		PendingReturning.reset();
		PendingExplain.clear();
		PendingCheck = false;
		PendingSuggest.clear();
		PendingReview  = false;
		FindingsAtTurn = FindingsPresented;
		next.AskedAt   = QDateTime::currentDateTime();
		next.Serial    = NextSerial++;
		// [[BPR-2485]]. The question Try this fix asked again runs with it.
		next.Tried = std::exchange(PendingTry, std::nullopt);
		Turns.push_back(std::move(next));
		present_transcript();
		if (!Turns.back().Explain.isEmpty()) {
			auto status  = agent_run_status{ };
			status.Agent = Run.Agent;
			status.Stage = agent_run_stage::preparing;
			publish_explain(Turns.size() - 1U, status, { }, false, 0);
		}
	}

	auto agent_tab_view::entries() const -> std::vector<core::agent_thread_entry>
	{
		auto made = std::vector<core::agent_thread_entry>{ };
		made.reserve(Turns.size());
		// [[BPR-1876]]. Where the setup's two checks stand now; none without
		// a setup, so no cause is ever taken as cleared.
		const auto* const setup = SetupView != nullptr ? &SetupView->projection() : nullptr;
		for (const auto& kept : Turns) {
			auto entry     = core::agent_thread_entry{ };
			entry.Serial   = kept.Serial;
			entry.Question = kept.Question.toStdString();
			entry.Steered  = kept.Steered;
			entry.Answer   = kept.AnswerText.toStdString();
			entry.Done     = kept.Done;
			entry.Outcome  = kept.Outcome;
			entry.Line     = kept.Line.toStdString();
			entry.Activity = kept.Ran;
			if (kept.ReportShown) {
				entry.Report = core::chat_agent_report{ .Title = kept.ReportTitleText.toStdString(), .Sections = kept.ReportSections };
			}
			if (!kept.VerdictWord.empty()) {
				entry.Verdict = core::chat_agent_verdict{ .Word = kept.VerdictWord, .Tone = kept.VerdictTone };
			}
			const auto at = made.size();
			for (const auto& card : CardEntries) {
				if (card.Turn == std::optional{ at }) {
					entry.Cards.push_back(card.Id);
				}
			}
			if (setup != nullptr && kept.CauseRechecked) {
				switch (core::agent_turn_cause_of(kept.Outcome)) {
				case core::agent_turn_cause::none:            break;
				case core::agent_turn_cause::agent_check:     entry.CausePassedSince = setup->State.AgentCheck.State == core::setup_check_state::passed; break;
				case core::agent_turn_cause::workspace_check: entry.CausePassedSince = setup->State.WorkspaceCheck.State == core::setup_check_state::passed; break;
				}
			}
			made.push_back(std::move(entry));
		}
		return made;
	}

	void agent_tab_view::present_transcript()
	{
		if (Transcript == nullptr) {
			return;
		}
		const auto pinned = Run.Pinned;
		Transcript->present(core::project_agent_thread(entries(), { .Working = State == agent_tab_state::working, .RevisionChoice = pinned && pinned->Pinned && PinnedDispatch }));
	}

	auto agent_tab_view::record_of(const std::string& aId) -> turn*
	{
		const auto found = std::ranges::find_if(Turns, [&aId](const turn& aTurn) { return aId == "agent-turn-" + std::to_string(aTurn.Serial); });
		return found == Turns.end() ? nullptr : &*found;
	}

	auto agent_tab_view::place_of(const turn& aTurn) const -> std::size_t { return static_cast<std::size_t>(&aTurn - Turns.data()); }

	auto agent_tab_view::reader_of(const turn& aTurn) const -> markdown_body_view*
	{
		const auto at = place_of(aTurn);
		return Transcript != nullptr && at < Turns.size() ? Transcript->reply(at) : nullptr;
	}

	void agent_tab_view::act_on_turn(const std::string& aId, const chat_turn_gesture aGesture)
	{
		auto* const kept = record_of(aId);
		if (kept == nullptr) {
			return;
		}
		switch (aGesture) {
		case chat_turn_gesture::resend:
		case chat_turn_gesture::agent_settings: recover(*kept); return;
		case chat_turn_gesture::remove:         delete_turn(place_of(*kept)); return;
		}
	}

	void agent_tab_view::dress_question(turn& aTurn, QWidget& aBubble, QVBoxLayout& aColumn, QLabel& aQuestion)
	{
		auto* const asked = &aBubble;
		// [[BPR-1773]], owner look 2026-10-27 ("I don't even understand what
		// the question I asked was"). A question about a conversation names
		// it first, in the question's own colour and a heavier weight, so the
		// bubble reads "About <conversation>: <question>".
		auto at = aColumn.indexOf(&aQuestion);
		if (aTurn.About) {
			auto* const about = new QLabel{ tr("About %1").arg(aTurn.About->Text), asked };
			about->setObjectName(QStringLiteral("agentTurnAbout"));
			about->setTextFormat(Qt::PlainText);
			about->setWordWrap(true);
			auto strong = about->font();
			strong.setWeight(QFont::DemiBold);
			about->setFont(strong);
			about->setToolTip(aTurn.About->Detail);
			aColumn.insertWidget(at++, about);
		}
		// RFC-BPR-0125 (AC07). A suggested prompt's turn shows what was sent
		// under the prompt's name, in the weight About uses.
		// Look review-report-v002 (owner: "I wish the option when it's
		// collapsed took a little less space"): the name and its Show prompt
		// share one row.
		auto* nameRow = static_cast<QHBoxLayout*>(nullptr);
		if (!aTurn.Name.isEmpty()) {
			auto* const name = new QLabel{ aTurn.Name, asked };
			name->setObjectName(QStringLiteral("agentTurnName"));
			name->setTextFormat(Qt::PlainText);
			name->setWordWrap(true);
			auto strong = name->font();
			strong.setWeight(QFont::DemiBold);
			name->setFont(strong);
			nameRow = new QHBoxLayout{ };
			nameRow->setContentsMargins(0, 0, 0, 0);
			nameRow->setSpacing(6);
			// Look review-report-v003 (owner, 2026-11-16: "I would add the
			// little indigo ai symbol next to anything coming from an app
			// prompt in the transcript"): the agent glyph in the Agent
			// accent, before the prompt's name.
			auto* const glyph = new QLabel{ asked };
			glyph->setObjectName(QStringLiteral("agentTurnPromptGlyph"));
			glyph->setPixmap(agent_glyph(palette()).pixmap(QSize{ 14, 14 }));
			glyph->setToolTip(tr("Sent from a prompt"));
			nameRow->addWidget(glyph, 0, Qt::AlignVCenter);
			nameRow->addWidget(name, 1);
			aColumn.insertLayout(at, nameRow);
		}
		const auto spoken = aTurn.Name.isEmpty() ? aTurn.Question : tr("%1: %2").arg(aTurn.Name, aTurn.Question);
		asked->setAccessibleName(aTurn.About ? tr("About %1: %2").arg(aTurn.About->Text, spoken) : spoken);
		auto* const question = &aQuestion;
		// Owner look v004: a file and line the question names is a link to it.
		connect(question, &QLabel::linkActivated, this, [this](const QString& aLink) { follow_link(aLink); });
		aTurn.QuestionLabel = question;
		// [[BPR-2219]], look review-report-v001 (owner, 2026-11-16: "All of
		// this extra context from a prompt we select should be hidden.. it's
		// just noise. Maybe you can see it with a click or disclosure"): a
		// turn sent under a prompt's name shows the name; what was sent is
		// behind Show prompt.
		// [[BPR-2237]]. Unless the reviewer changed the prompt's text: then it
		// is theirs, shown as written under the name.
		const auto named = !aTurn.Name.isEmpty() && !aTurn.Edited;
		if (named || aTurn.Question.count(QLatin1Char{ '\n' }) >= folded_question_lines) {
			// RFC-BPR-0125 (AC07). Text past six lines folds behind Show all.
			auto* const showAll = new quiet_push_button{ named ? tr("Show prompt") : tr("Show all"), asked };
			showAll->setObjectName(QStringLiteral("agentTurnShowAll"));
			showAll->setFlat(true);
			connect(showAll, &QPushButton::clicked, this, [this, serial = aTurn.Serial] {
				const auto found = std::ranges::find(Turns, serial, &turn::Serial);
				if (found == Turns.end() || found->ShowAll == nullptr) {
					return;
				}
				found->Unfolded = !found->Unfolded;
				found->ShowAll->setText(!found->Name.isEmpty() && !found->Edited ? (found->Unfolded ? tr("Hide prompt") : tr("Show prompt")) : found->Unfolded ? tr("Show less")
																																							   : tr("Show all"));
				show_question(*found);
			});
			aTurn.ShowAll = showAll;
		}
		show_question(aTurn);
		if (aTurn.Review) {
			auto italic = question->font();
			italic.setItalic(true);
			question->setFont(italic);
		}
		if (aTurn.ShowAll != nullptr && nameRow != nullptr) {
			nameRow->addWidget(aTurn.ShowAll, 0, Qt::AlignRight | Qt::AlignTop);
		} else if (aTurn.ShowAll != nullptr) {
			aColumn.addWidget(aTurn.ShowAll, 0, Qt::AlignLeft);
		}
		aTurn.Asked = asked;
	}

	void agent_tab_view::dress_card(turn& aTurn, const chat_transcript_view::card_slots& aSlots)
	{
		auto* const reply  = aSlots.Card;
		auto* const before = aSlots.BeforeReply;
		aTurn.AskedTime    = aSlots.AskedTime;
		aTurn.AnsweredTime = aSlots.AnsweredTime;
		show_time(*aSlots.AskedTime, aTurn.AskedAt);
		// [[BPR-1876]]. Over an error whose cause has cleared since: that it
		// is fixed, ahead of the old cause, which then reads as history.
		auto* const fixedNote = new QLabel{ reply };
		fixedNote->setObjectName(QStringLiteral("agentTurnFixedSince"));
		fixedNote->setTextFormat(Qt::RichText);
		fixedNote->setWordWrap(true);
		fixedNote->hide();
		before->addWidget(fixedNote);
		aTurn.FixedNote = fixedNote;
		// RFC-BPR-0096, owner continue-at-latest amendment: "maybe drop a
		// notice in the transcript that it happened". One quiet line over the
		// answer, said once the turn ends.
		auto* const moveNotice = new QLabel{ reply };
		moveNotice->setObjectName(QStringLiteral("agentTurnMoved"));
		moveNotice->setForegroundRole(QPalette::PlaceholderText);
		moveNotice->setWordWrap(true);
		moveNotice->hide();
		before->addWidget(moveNotice);
		aTurn.MoveNotice = moveNotice;
		// RFC-BPR-0116 ([[BPR-2074]]). Was this addressed?'s lead word, said
		// as the agent's claim above its answer; nothing follows from it.
		auto* const claim = new QLabel{ reply };
		claim->setObjectName(QStringLiteral("agentTurnClaim"));
		claim->setForegroundRole(QPalette::PlaceholderText);
		claim->hide();
		before->addWidget(claim);
		aTurn.Claim = claim;
		// RFC-BPR-0134 ([[BPR-2485]]). Under a failed run: the fix the core
		// offers, then the launch report.
		auto* const fix = new QWidget{ reply };
		fix->setObjectName(QStringLiteral("agentTurnFix"));
		fix->setAccessibleName(tr("Launch fix"));
		auto* const fixColumn = new QVBoxLayout{ fix };
		fixColumn->setContentsMargins(0, 6, 0, 0);
		fixColumn->setSpacing(6);
		fix->hide();
		aSlots.AfterReply->addWidget(fix);
		aTurn.FixBox = fix;
		show_fix(aTurn);
		// [[BPR-2227]], RFC-BPR-0129. Each Feature block of the answer is
		// its own box, named and with its action; under the answer, what a
		// declared block lacks.
		if (aSlots.Reader != nullptr) {
			aSlots.Reader->set_code_block_dresser([this, serial = aTurn.Serial](const core::markdown_fenced_code& aFence) { return dress_feature_block(serial, aFence); });
		}
		auto* const warning = new agent_card::rounded{ agent_card::card_look::warning, reply };
		auto* const column  = new QVBoxLayout{ warning };
		column->setContentsMargins(8, 6, 8, 6);
		auto* const details = new disclosure_button{ warning };
		details->setObjectName(QStringLiteral("agentTurnFeatureDetails"));
		column->addWidget(details);
		auto* const featureNote = new QLabel{ warning };
		featureNote->setObjectName(QStringLiteral("agentTurnFeatureNote"));
		featureNote->setTextFormat(Qt::PlainText);
		featureNote->setWordWrap(true);
		featureNote->hide();
		column->addWidget(featureNote);
		connect(details, &QToolButton::toggled, featureNote, &QWidget::setVisible);
		warning->hide();
		aSlots.AfterReply->addWidget(warning);
		aTurn.FeatureNote    = featureNote;
		aTurn.FeatureDetails = details;
		show_feature_note(aTurn);
	}

	namespace {
		/// [[BPR-2227]]. Why a declared block unlocks nothing, as the line
		/// under the answer says it.
		[[nodiscard]] auto feature_block_problem_words(const core::feature_block_problem aProblem) -> QString
		{
			switch (aProblem) {
			case core::feature_block_problem::none:
			case core::feature_block_problem::undeclared:  return { };
			case core::feature_block_problem::unclosed:    return agent_tab_view::tr("unclosed block");
			case core::feature_block_problem::empty:       return agent_tab_view::tr("empty block");
			case core::feature_block_problem::bad_place:   return agent_tab_view::tr("invalid file or line range");
			case core::feature_block_problem::no_place:    return agent_tab_view::tr("missing line range");
			case core::feature_block_problem::not_a_patch: return agent_tab_view::tr("invalid unified diff");
			}
			return { };
		}

		[[nodiscard]] auto feature_label(const std::string_view aFeature) -> QString
		{
			const auto* const feature = core::find_prompt_feature(aFeature);
			return feature != nullptr ? QString::fromUtf8(feature->Label.data(), static_cast<qsizetype>(feature->Label.size())) : QString::fromUtf8(aFeature.data(), static_cast<qsizetype>(aFeature.size()));
		}

		[[nodiscard]] auto place_words(const core::feature_block_place& aPlace) -> QString
		{
			return aPlace.First == aPlace.Last ? QStringLiteral("%1:%2").arg(QString::fromStdString(aPlace.Path)).arg(aPlace.First)
											   : QStringLiteral("%1:%2\u2013%3").arg(QString::fromStdString(aPlace.Path)).arg(aPlace.First).arg(aPlace.Last);
		}

		/// What a block's press has made: 0 offered, 1 under way, 2 kept,
		/// 3 refused.
		constexpr auto block_offered = 0;
		constexpr auto block_working = 1;
		constexpr auto block_kept    = 2;
		constexpr auto block_refused = 3;
	} // namespace

	void agent_tab_view::show_feature_note(turn& aTurn)
	{
		if (aTurn.FeatureNote == nullptr) {
			return;
		}
		auto lines = QStringList{ };
		auto title = QString{ };
		// Only once the answer has ended: a block still arriving is not missing.
		if (aTurn.Done && aTurn.Outcome == core::agent_turn_outcome::answered) {
			for (const auto& missing : aTurn.Blocks.Missing) {
				const auto unread = std::ranges::find_if(aTurn.Blocks.Blocks, [&missing](const core::feature_block& aBlock) { return aBlock.Feature == missing && aBlock.Declared; });
				title             = unread == aTurn.Blocks.Blocks.end() ? tr("Missing %1").arg(feature_label(missing)) : tr("%1 unavailable").arg(feature_label(missing));
				lines << (unread != aTurn.Blocks.Blocks.end() ? tr("%1 — %2.").arg(feature_label(missing), feature_block_problem_words(unread->Problem))
															  : tr("The answer omitted the requested %1 block.").arg(feature_label(missing)));
			}
		}
		for (const auto& [index, state] : aTurn.BlockStates) {
			if (state.first == block_refused && index < aTurn.Blocks.Blocks.size()) {
				const auto& block = aTurn.Blocks.Blocks[index];
				title             = tr("%1 not kept").arg(feature_label(block.Feature));
				lines << (block.Place ? tr("%1 at %2 not kept: %3").arg(feature_label(block.Feature), place_words(*block.Place), state.second) : tr("%1 not kept: %2").arg(feature_label(block.Feature), state.second));
			}
		}
		aTurn.FeatureNote->setText(lines.join(QLatin1Char{ '\n' }));
		if (lines.size() > 1) {
			title = tr("%1 blocks unavailable").arg(lines.size());
		}
		aTurn.FeatureDetails->setText(title);
		aTurn.FeatureDetails->setAccessibleName(title);
		aTurn.FeatureDetails->setAccessibleDescription(aTurn.FeatureNote->text());
		aTurn.FeatureNote->parentWidget()->setVisible(!lines.isEmpty());
	}

	auto agent_tab_view::dress_feature_block(const std::uint64_t aSerial, const core::markdown_fenced_code& aFence) -> std::optional<markdown_code_block_dress>
	{
		const auto found = std::ranges::find(Turns, aSerial, &turn::Serial);
		if (found == Turns.end() || !found->Done || found->Blocks.Blocks.empty()) {
			return std::nullopt;
		}
		const auto body  = found->Body.toStdString();
		const auto by    = core::feature_blocks_by_fence(found->Blocks, core::scan_markdown_fenced_code(body));
		const auto index = aFence.Ordinal < by.size() ? by[aFence.Ordinal] : std::nullopt;
		if (!index) {
			return std::nullopt;
		}
		const auto& block = found->Blocks.Blocks[*index];
		// AC15: a block its request did not declare, or one that does not
		// read, is plain code with no action.
		if (block.Action == core::feature_block_action::none) {
			return std::nullopt;
		}
		auto       dress = markdown_code_block_dress{ .Title = feature_label(block.Feature), .Place = block.Place ? place_words(*block.Place) : QString{ } };
		const auto state = found->BlockStates.contains(*index) ? found->BlockStates.at(*index) : std::pair{ block_offered, QString{ } };
		if (block.Action == core::feature_block_action::copy_patch) {
			// Q4: Apply waits for a folder the app may write to; the box's
			// Copy copies the patch.
			const auto why = QString::fromUtf8(core::proposed_fix_apply_refusal().data(), static_cast<qsizetype>(core::proposed_fix_apply_refusal().size()));
			dress.Actions.push_back({ .Text = tr("Apply"), .Tip = why, .ObjectName = QStringLiteral("agentFeatureBlockApply"), .Enabled = false, .Explain = true });
			return dress;
		}
		if (block.Action == core::feature_block_action::draft_suggestion && block.Place) {
			dress.SyntaxPath = block.Place->Path;
		}
		if (!FeatureBlockDispatch) {
			return dress;
		}
		const auto keep   = press_keep(*found, block);
		const auto local  = keep && keep->Kind == core::keep_kind::local;
		auto       text   = local ? tr("Keep local") : block.Action == core::feature_block_action::draft_suggestion ? tr("Draft suggestion")
																													: tr("Draft comment");
		auto       tip    = local ? tr("Keeps it as a Local comment on this computer. Nothing is sent.")
			: block.Place         ? tr("Drafts it at %1. Nothing is posted until you publish.").arg(place_words(*block.Place))
								  : tr("Drafts it where this answer would be drafted. Nothing is posted until you publish.");
		auto       usable = keep.has_value();
		if (!keep) {
			// Nothing here takes it: offered, struck, saying why.
			tip = tr("Nothing here takes a draft of it. Copy it instead.");
		} else if (state.first == block_working) {
			text   = local ? tr("Keeping\u2026") : tr("Drafting\u2026");
			usable = false;
		} else if (state.first == block_kept) {
			text   = local ? tr("Kept") : tr("Drafted");
			tip    = local ? tr("Kept as a Local comment.") : tr("Drafted. Find it in Comments.");
			usable = false;
		}
		dress.Actions.push_back({ .Text       = text,
								  .Tip        = tip,
								  .ObjectName = QStringLiteral("agentFeatureBlockKeep"),
								  .Enabled    = usable,
								  .Press      = [this, aSerial, at = *index] { press_feature_block(aSerial, at); } });
		return dress;
	}

	auto agent_tab_view::press_keep(const turn& aTurn, const core::feature_block& aBlock) const -> std::optional<core::keep_choice>
	{
		// RFC-BPR-0127's rule over what the host says of the block's place:
		// a line of the pull request takes a draft; with no place, the
		// answer's own draft place does.
		auto facts = core::keep_facts{ };
		if (aBlock.Place) {
			auto finding            = core::agent_finding{ };
			finding.Path            = aBlock.Place->Path;
			finding.Lines           = core::line_span{ .Begin = aBlock.Place->First - 1U, .End = aBlock.Place->Last };
			facts.LineTakesDraft    = FindingPlaceable ? FindingPlaceable(finding) : true;
			facts.FileInPullRequest = facts.LineTakesDraft;
		} else {
			facts.ThreadReply = !(aTurn.DraftTarget && aTurn.DraftTarget->Local);
		}
		return core::feature_block_keep(aBlock, facts);
	}

	void agent_tab_view::press_feature_block(const std::uint64_t aSerial, const std::size_t aBlock)
	{
		const auto found = std::ranges::find(Turns, aSerial, &turn::Serial);
		if (found == Turns.end() || aBlock >= found->Blocks.Blocks.size() || !FeatureBlockDispatch) {
			return;
		}
		const auto& block = found->Blocks.Blocks[aBlock];
		const auto  keep  = press_keep(*found, block);
		if (!keep || (found->BlockStates.contains(aBlock) && found->BlockStates.at(aBlock).first != block_refused)) {
			return;
		}
		auto request = agent_feature_block_request{ .Feature = block.Feature, .Text = QString::fromStdString(block.Text), .Place = block.Place, .Keep = *keep };
		if (block.Action == core::feature_block_action::draft_suggestion) {
			// A Suggested change is a draft comment's suggestion at its lines.
			auto body = block.Text;
			if (!body.ends_with('\n')) {
				body += '\n';
			}
			request.Text = QString::fromStdString("```suggestion\n" + body + "```");
		}
		request.DraftKey           = found->DraftTarget ? found->DraftTarget->Key : std::string{ };
		found->BlockStates[aBlock] = { block_working, QString{ } };
		if (auto* const reader = reader_of(*found)) {
			reader->redress_code_blocks();
		}
		FeatureBlockDispatch(request, [this, aSerial, aBlock, alive = QPointer<agent_tab_view>{ this }](const bool aKept, const QString& aWhy) {
			if (alive == nullptr) {
				return;
			}
			const auto again = std::ranges::find(Turns, aSerial, &turn::Serial);
			if (again == Turns.end()) {
				return;
			}
			again->BlockStates[aBlock] = { aKept ? block_kept : block_refused, aWhy };
			if (auto* const reader = reader_of(*again)) {
				reader->redress_code_blocks();
			}
			show_feature_note(*again);
		});
	}

	auto agent_tab_view::turn_feature_note(const std::size_t aTurn) const -> QLabel*
	{
		return aTurn < Turns.size() && Turns[aTurn].FeatureNote != nullptr && !Turns[aTurn].FeatureNote->parentWidget()->isHidden() ? Turns[aTurn].FeatureNote.data() : nullptr;
	}

	auto agent_tab_view::turn_declared_features(const std::size_t aTurn) const -> std::vector<std::string> { return aTurn < Turns.size() ? Turns[aTurn].Declared : std::vector<std::string>{ }; }

	void agent_tab_view::show_fix(turn& aTurn)
	{
		auto* const box = aTurn.FixBox.data();
		if (box == nullptr) {
			return;
		}
		auto* const column = static_cast<QVBoxLayout*>(box->layout());
		while (auto* const item = column->takeAt(0)) {
			if (auto* const widget = item->widget(); widget != nullptr) {
				widget->deleteLater();
			} else if (auto* const inner = item->layout(); inner != nullptr) {
				while (auto* const child = inner->takeAt(0)) {
					if (child->widget() != nullptr) {
						child->widget()->deleteLater();
					}
					delete child;
				}
			}
			delete item;
		}
		if (aTurn.Fix == turn::fix_stage::none || aTurn.Fix == turn::fix_stage::dismissed || !aTurn.FixAgent) {
			box->hide();
			return;
		}
		const auto agent  = aTurn.FixAgent;
		const auto serial = aTurn.Serial;
		const auto name   = agent_short_name(Run.Agent.isEmpty() ? tr("The agent") : Run.Agent);
		const auto line   = [box, column](const QString& aText, const QString& aObject, const bool aQuiet) {
			auto* const label = new QLabel{ aText, box };
			label->setObjectName(aObject);
			label->setTextFormat(Qt::PlainText);
			label->setWordWrap(true);
			if (aQuiet) {
				label->setForegroundRole(QPalette::PlaceholderText);
			}
			column->addWidget(label);
			return label;
		};
		// [[BPR-2500]]. The review can lose its sign-in after Check.
		// Give this entry the same outside-the-app step as setup.
		const auto login = aTurn.Facts && aTurn.Facts->Launch == core::launch_failure::not_signed_in && FixIntents.SignInCommand
			? FixIntents.SignInCommand(*agent)
			: QString{ };
		if (!login.isEmpty()) {
			line(tr("Sign in for BetterPullReview"), QStringLiteral("agentTurnSignInTitle"), false);
			line(tr("Copy this command into a terminal. Sign in once for this profile, then check again. Your usual Antigravity sign-in stays separate."), QStringLiteral("agentTurnSignInHelp"), false);
			auto* const command = line(login, QStringLiteral("agentTurnSignInCommand"), false);
			command->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
			command->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
			auto* const controls = new detail::wrapping_row{ };
			auto* const copy     = new quiet_push_button{ tr("Copy command"), box };
			copy->setObjectName(QStringLiteral("agentTurnCopySignIn"));
			copy->setAccessibleName(tr("Copy Antigravity sign-in command"));
			connect(copy, &QPushButton::clicked, this, [this, agent, login] {
				if (FixIntents.SignInCommand && FixIntents.SignInCommand(*agent) == login) {
					QGuiApplication::clipboard()->setText(login);
				}
			});
			controls->addWidget(copy);
			auto* const check = new quiet_push_button{ tr("Check again"), box };
			check->setObjectName(QStringLiteral("agentTurnCheckSignIn"));
			connect(check, &QPushButton::clicked, this, [this, agent, login] {
				if (FixIntents.CheckAgain && FixIntents.SignInCommand && FixIntents.SignInCommand(*agent) == login) {
					FixIntents.CheckAgain(*agent);
				}
			});
			controls->addWidget(check);
			column->addLayout(controls);
			box->show();
			return;
		}
		const auto edit = std::ranges::find_if(aTurn.Remedies, core::launch_remedy_edits);
		if (aTurn.Fix == turn::fix_stage::worked && aTurn.Tried) {
			line(tr("That worked: %1 answered with this change: %2.").arg(name, launch_remedy_setting(*aTurn.Tried)), QStringLiteral("agentTurnFixWorked"), false);
			auto* const row  = new detail::wrapping_row{ };
			auto* const keep = new quiet_push_button{ tr("Keep this fix for %1").arg(name), box };
			keep->setObjectName(QStringLiteral("agentTurnKeepFix"));
			keep->setAttribute(Qt::WA_LayoutUsesWidgetRect);
			keep->set_short_text(tr("Keep this fix"));
			keep->setToolTip(keep->text());
			keep->setAccessibleDescription(tr("Saves the change to the agent. Its conversations continue."));
			auto* const later = new quiet_push_button{ tr("Not now"), box };
			later->setObjectName(QStringLiteral("agentTurnFixNotNow"));
			later->setAttribute(Qt::WA_LayoutUsesWidgetRect);
			row->addWidget(keep);
			row->addWidget(later);
			column->addLayout(row);
			connect(keep, &QPushButton::clicked, this, [this, serial, agent] {
				const auto found = std::ranges::find(Turns, serial, &turn::Serial);
				if (found == Turns.end() || !found->Tried || !FixIntents.KeepFix) {
					return;
				}
				if (FixIntents.KeepFix(*agent, *found->Tried)) {
					found->Fix = turn::fix_stage::kept;
				}
				show_fix(*found);
			});
			connect(later, &QPushButton::clicked, this, [this, serial] {
				const auto found = std::ranges::find(Turns, serial, &turn::Serial);
				if (found != Turns.end()) {
					found->Fix = turn::fix_stage::dismissed;
					show_fix(*found);
				}
			});
			box->show();
			return;
		}
		if (aTurn.Fix == turn::fix_stage::kept && aTurn.Tried) {
			line(tr("Kept: %1 now runs with this change: %2.").arg(name, launch_remedy_setting(*aTurn.Tried)), QStringLiteral("agentTurnFixKept"), true);
			box->show();
			return;
		}
		// Offered: the Fix row, or plainly none, then the buttons.
		if (edit != aTurn.Remedies.end()) {
			auto* const row = new detail::wrapping_row{ };
			row->set_last_trails(true);
			auto* const label = new QLabel{ box };
			label->setObjectName(QStringLiteral("agentTurnFixSetting"));
			label->setTextFormat(Qt::RichText);
			label->setWordWrap(true);
			label->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
			label->setText(QStringLiteral("<b>%1</b>&nbsp;&nbsp;%2").arg(tr("Fix").toHtmlEscaped(), launch_remedy_setting(*edit).toHtmlEscaped()));
			row->addWidget(label);
			auto* const tryFix = new QPushButton{ tr("Try this fix"), box };
			tryFix->setObjectName(QStringLiteral("agentTurnTryFix"));
			tryFix->setAccessibleDescription(tr("Asks your question again with this one change. Nothing is saved."));
			tryFix->setEnabled(State != agent_tab_state::working && &aTurn == &Turns.back());
			row->addWidget(tryFix);
			column->addLayout(row);
			line(tr("Asks your question again with this one change. Nothing is saved until you keep it."), QStringLiteral("agentTurnFixCost"), true);
			connect(tryFix, &QPushButton::clicked, this, [this, serial, agent, remedy = *edit] {
				const auto found = std::ranges::find(Turns, serial, &turn::Serial);
				if (found == Turns.end() || State == agent_tab_state::working || !FixIntents.TryFix) {
					return;
				}
				FixIntents.TryFix(*agent, remedy);
				// The turn the resend makes carries it, as the window's next
				// question to this agent does.
				PendingTry = remedy;
				resend(*found);
			});
		} else {
			auto words = tr("No change to its command line is known to fix this.");
			// [[BPR-2495]]. Why, where the table says: Antigravity's check at
			// start with no move left.
			if (const auto why = aTurn.Facts && aTurn.Facts->Launch ? launch_failure_without_fix(*aTurn.Facts->Launch) : QString{ }; !why.isEmpty()) {
				words += QLatin1Char{ ' ' } + why;
			}
			if (const auto pointer = std::ranges::find_if(aTurn.Remedies, [](const core::launch_remedy aRemedy) { return !core::launch_remedy_edits(aRemedy); }); pointer != aTurn.Remedies.end()) {
				words += QLatin1Char{ ' ' } + launch_remedy_hint(*pointer);
			}
			line(words, QStringLiteral("agentTurnNoFix"), true);
		}
		// Let each control keep its label without widening the transcript.
		auto* const buttons = new detail::wrapping_row{ };
		auto* const open    = new quiet_push_button{ tr("Open Launch Options…"), box };
		open->setObjectName(QStringLiteral("agentTurnOpenLaunchOptions"));
		open->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		open->set_word_wrap(true);
		connect(open, &QPushButton::clicked, this, [this, agent] {
			if (FixIntents.OpenLaunchOptions) {
				FixIntents.OpenLaunchOptions(*agent);
			}
		});
		buttons->addWidget(open);
		if (aTurn.Facts) {
			auto* const copy = new quiet_push_button{ tr("Copy launch report"), box };
			copy->setObjectName(QStringLiteral("agentTurnCopyLaunchReport"));
			copy->setAttribute(Qt::WA_LayoutUsesWidgetRect);
			copy->set_word_wrap(true);
			auto* const own = new QCheckBox{ tr("Include my own arguments"), box };
			own->setObjectName(QStringLiteral("agentTurnReportOwnArguments"));
			own->setAttribute(Qt::WA_LayoutUsesWidgetRect);
			// The native check box cannot wrap its caption at larger text zoom.
			keep_interface_size(*own);
			own->setToolTip(tr("Off, your agent's arguments are written as ‹your argument 1› and so on. No path, prompt or instructions are ever in the report."));
			connect(copy, &QPushButton::clicked, this, [this, serial, agent, own] {
				const auto found = std::ranges::find(Turns, serial, &turn::Serial);
				if (found == Turns.end() || !found->Facts || !FixIntents.LaunchReport) {
					return;
				}
				QGuiApplication::clipboard()->setText(FixIntents.LaunchReport(*agent, *found->Facts, own->isChecked()));
			});
			buttons->addWidget(copy);
			buttons->addWidget(own);
		}
		column->addLayout(buttons);
		box->show();
	}

	auto agent_tab_view::make_attachment(turn& aTurn, const core::chat_attachment& aAttachment, QWidget* const aParent) -> QWidget*
	{
		if (std::holds_alternative<core::chat_agent_verdict>(aAttachment.Payload)) {
			// [[BPR-2236]]. A report's verdict, over its summary, as the page
			// shows it.
			auto* const verdict = new QLabel{ aParent };
			verdict->setObjectName(QStringLiteral("agentTurnReportVerdict"));
			verdict->setTextFormat(Qt::RichText);
			verdict->hide();
			aTurn.Verdict = verdict;
			show_verdict(aTurn);
			return verdict;
		}
		if (const auto* const report = std::get_if<core::chat_agent_report>(&aAttachment.Payload); report != nullptr) {
			return make_report_row(aTurn, *report, aParent);
		}
		if (std::holds_alternative<core::chat_agent_draft_all>(aAttachment.Payload)) {
			return make_draft_all(aTurn, aParent);
		}
		if (const auto* const findings = std::get_if<core::chat_agent_findings>(&aAttachment.Payload); findings != nullptr) {
			return make_turn_cards(aTurn, *findings, aParent);
		}
		return nullptr;
	}

	auto agent_tab_view::make_report_row(turn& aTurn, const core::chat_agent_report& aReport, QWidget* const aParent) -> QWidget*
	{
		// RFC-BPR-0128 ([[BPR-2166]]) as the owner chose it on 2026-11-14
		// (docs/design/report-card-v4, round 1's C, Attachment): the reply
		// card is the only surface. The report's summary shows as the answer
		// does; under it, one attachment row names the report and opens it.
		// Opening runs nothing, so the row wears no accent but the glyph.
		auto* const card = new QWidget{ aParent };
		card->setObjectName(QStringLiteral("agentTurnReportCard"));
		auto* const cardColumn = new QVBoxLayout{ card };
		cardColumn->setContentsMargins(0, report_row_gap, 0, 0);
		// The summary keeps its own room over the row: the style's
		// spacing differs by platform and by which control stands first.
		cardColumn->setSpacing(0);
		const auto serial = aTurn.Serial;
		// [[BPR-2331]]. The report's tally as a donut ([[BPR-2344]]); a
		// slice or a legend row opens the report at the first it counts.
		// Owner, 2026-11-25: "I'm thinking that I want to move the report
		// findings donut & counts above the attachment." It reads on from
		// the summary, and the attachment closes the reply. Made before
		// the row: Tab reaches the counts first, as they are read (the
		// view puts its rows where its legend is in the focus order).
		auto* const tally = new report_tally_view{ card };
		tally->set_tones(tones());
		tally->set_open([this, serial](const std::uint32_t aFirst) {
			if (const auto at = turn_of(serial)) {
				open_report(*at, aFirst);
			}
		});
		cardColumn->addWidget(tally);
		aTurn.Tally     = tally;
		auto* const row = new report_attachment_row{ card };
		row->setObjectName(QStringLiteral("agentTurnReportOpen"));
		connect(row, &QPushButton::clicked, this, [this, serial] {
			const auto found = std::ranges::find(Turns, serial, &turn::Serial);
			if (found != Turns.end()) {
				open_report(static_cast<std::size_t>(std::distance(Turns.begin(), found)));
			}
		});
		cardColumn->addWidget(row);
		aTurn.ReportCard  = card;
		aTurn.ReportTitle = row->title();
		aTurn.ReportMeta  = row->meta();
		aTurn.ReportOpen  = row;
		aTurn.ReportTitle->setText(QString::fromStdString(aReport.Title));
		// Round 1's wording; defect 2: "1 section", counted without the
		// title.
		aTurn.ReportMeta->setText(aReport.Sections == 0U ? tr("Report") : aReport.Sections == 1U ? tr("Report, 1 section")
																								 : tr("Report, %1 sections").arg(aReport.Sections));
		row->setAccessibleName(tr("Open report: %1").arg(aTurn.ReportTitle->text()));
		row->setToolTip(tr("Open report"));
		row->set_selected(OpenReport == aTurn.Serial);
		tally->set_counts(aTurn.ReportTally);
		cardColumn->setContentsMargins(0, aTurn.ReportTally.empty() ? report_row_gap : report_summary_gap, 0, 0);
		return card;
	}

	auto agent_tab_view::make_draft_all(turn& aTurn, QWidget* const aParent) -> QWidget*
	{
		// [[BPR-2061]], owner 2026-11-10. A reply with several suggested
		// comments drafts them all at once: one quiet action over its cards,
		// what the last press did, and the Undo of that batch. It starts no
		// run, so it wears no Agent accent.
		auto* const draftAllRow = new QWidget{ aParent };
		draftAllRow->setObjectName(QStringLiteral("agentTurnDraftAllRow"));
		// The action on its own line; what the last press did under it, with
		// its Undo beside the sentence it takes back.
		auto* const draftAllColumn = new QVBoxLayout{ draftAllRow };
		draftAllColumn->setContentsMargins(0, 4, 0, 0);
		draftAllColumn->setSpacing(4);
		auto* const draftAllLine = new QHBoxLayout{ };
		draftAllLine->setSpacing(6);
		auto* const draftAll = new quiet_push_button{ draftAllRow };
		draftAll->setObjectName(QStringLiteral("agentTurnDraftAll"));
		draftAll->setToolTip(tr("Make each suggested comment below a private draft at its lines, as Add as draft comment does. Nothing is published."));
		draftAllLine->addWidget(draftAll);
		draftAllLine->addStretch(1);
		draftAllColumn->addLayout(draftAllLine);
		auto* const draftAllSaid = new QHBoxLayout{ };
		draftAllSaid->setSpacing(6);
		auto* const draftAllState = new QLabel{ draftAllRow };
		draftAllState->setObjectName(QStringLiteral("agentTurnDraftAllState"));
		draftAllState->setForegroundRole(QPalette::PlaceholderText);
		draftAllState->setWordWrap(true);
		draftAllState->hide();
		draftAllSaid->addWidget(draftAllState, 1);
		auto* const draftAllUndo = new quiet_push_button{ tr("Undo"), draftAllRow };
		draftAllUndo->setObjectName(QStringLiteral("agentTurnDraftAllUndo"));
		draftAllUndo->setFlat(true);
		draftAllUndo->setToolTip(tr("Remove the drafts this made. A draft you have edited since is kept."));
		draftAllUndo->hide();
		draftAllSaid->addWidget(draftAllUndo, 0, Qt::AlignTop);
		draftAllColumn->addLayout(draftAllSaid);
		draftAllRow->hide();
		aTurn.DraftAllRow   = draftAllRow;
		aTurn.DraftAll      = draftAll;
		aTurn.DraftAllState = draftAllState;
		aTurn.DraftAllUndo  = draftAllUndo;
		connect(draftAll, &QPushButton::clicked, this, [this, draftAll] {
			if (const auto turn = turn_of_widget(draftAll)) {
				draft_all(*turn);
			}
		});
		connect(draftAllUndo, &QPushButton::clicked, this, [this, draftAllUndo] {
			if (const auto turn = turn_of_widget(draftAllUndo)) {
				undo_draft_all(*turn);
			}
		});
		refresh_draft_all(place_of(aTurn));
		return draftAllRow;
	}

	auto agent_tab_view::make_turn_cards(turn& aTurn, const core::chat_agent_findings& aFindings, QWidget* const aParent) -> QWidget*
	{
		// Owner decision 2026-10-23: the turn's findings, as cards, under its
		// answer. Made again from their records whenever the turn's cards
		// change, each as it stands.
		auto* const holder = new QWidget{ aParent };
		holder->setObjectName(QStringLiteral("agentTurnFindings"));
		auto* const cards = new QVBoxLayout{ holder };
		cards->setContentsMargins(0, 0, 0, 0);
		cards->setSpacing(8);
		for (const auto id : aFindings.Cards) {
			const auto found = std::ranges::find(CardEntries, id, &card_entry::Id);
			if (found == CardEntries.end()) {
				continue;
			}
			found->Texts.clear();
			auto* const card = make_card(*found, holder);
			card->setVisible(!found->Held);
			cards->addWidget(card);
		}
		aTurn.Findings = holder;
		show_turn_cards(aTurn);
		return holder;
	}

	void agent_tab_view::show_turn_cards(const turn& aTurn)
	{
		if (aTurn.Findings == nullptr) {
			return;
		}
		const auto cards = aTurn.Findings->findChildren<QWidget*>(QStringLiteral("agentFindingCard"), Qt::FindDirectChildrenOnly);
		aTurn.Findings->setVisible(std::ranges::any_of(cards, [](const QWidget* aCard) { return !aCard->isHidden(); }));
		// The holder is a level of layout the cards had not: it and the reply
		// take their size now, so the reply is laid out for them as soon as
		// it was when they stood in its column.
		for (auto* const widget : { static_cast<QWidget*>(aTurn.Findings.data()), aTurn.Findings->parentWidget() }) {
			if (auto* const column = widget != nullptr ? widget->layout() : nullptr; column != nullptr) {
				column->activate();
			}
		}
	}

	void agent_tab_view::dress_foot(turn& aTurn, QWidget& aCard, QLayout& aActions)
	{
		auto* const reply = &aCard;
		// RFC-BPR-0127. One keep action: Keep local where no thread or line
		// takes a draft (`core::decide_keep`), else Draft comment below. Keep
		// local keeps the whole reply, or the part selected in it, as a Local
		// comment on the pull request.
		auto* const save = new quiet_push_button{ tr("Keep local"), reply };
		save->setObjectName(QStringLiteral("agentTurnKeepLocal"));
		save->setFlat(true);
		save->setToolTip(tr("Keep this reply, or the part of it you selected, as a local comment on the pull request. Only on this computer."));
		save->hide();
		aActions.addWidget(save);
		// [[BPR-1773]], owner look 2026-10-27 ("let you turn anything into a
		// note or draft comment directly"). Draft comment, in Keep local's
		// place and style: the whole reply, or the part selected, as a
		// private draft where the host decided when it was asked (the
		// conversation's reply or the lines asked on). Nothing is published.
		// Once drafted it goes to the draft.
		// Owner, look v006 ("That's too subtle in the agent context" and
		// "Don't have keep local there, just draft is fine, they can move it
		// to local after"): the answer's one keep action is Draft, a raised
		// button with the pencil and its name, as large as the footer's
		// others; where no line or thread takes a draft it is disabled with
		// the pencil struck through and says why in its tooltip.
		auto* const draft = new quiet_push_button{ tr("Draft"), reply };
		draft->setObjectName(QStringLiteral("agentTurnDraftComment"));
		draft->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		draft->setFlat(false);
		draft->setIcon(conversation_icon(conversation_glyph::edit, palette()));
		draft->hide();
		aActions.addWidget(draft);
		// [[BPR-2138]], RFC-BPR-0116. Ask more on a returning question's
		// fresh answer: the next question here opens with it.
		auto* const askMore = new quiet_push_button{ tr("Ask more"), reply };
		askMore->setObjectName(QStringLiteral("agentTurnAskMore"));
		askMore->setFlat(true);
		askMore->hide();
		aActions.addWidget(askMore);
		aTurn.AskMore  = askMore;
		aTurn.SaveNote = save;
		aTurn.Draft    = draft;
		connect(askMore, &QPushButton::clicked, this, [this, askMore] {
			for (const auto& kept : Turns) {
				if (kept.AskMore == askMore) {
					if (AskMoreDispatch) {
						AskMoreDispatch(kept.Question, kept.AnswerText, kept.Check);
					}
					Composer->setPlaceholderText(tr("Ask more about this answer…"));
					Composer->setFocus(Qt::OtherFocusReason);
					return;
				}
			}
		});
		connect(draft, &QPushButton::clicked, this, [this, draft] {
			for (auto& kept : Turns) {
				if (kept.Draft != draft) {
					continue;
				}
				const auto key = kept.DraftTarget ? kept.DraftTarget->Key : std::string{ };
				// As Go to comment does: once drafted, the button opens the draft.
				if (kept.Drafted) {
					if (DraftNavigate) {
						DraftNavigate(key);
					}
					return;
				}
				if (!DraftDispatch) {
					return;
				}
				auto       text     = kept.AnswerText;
				const auto selected = reader_of(kept) != nullptr ? reader_of(kept)->rendered_view()->textCursor().selectedText() : QString{ };
				if (!selected.trimmed().isEmpty()) {
					text = selected;
					text.replace(QChar::ParagraphSeparator, QLatin1Char{ '\n' });
				}
				draft->setEnabled(false);
				DraftDispatch(key, text, [this, guarded = QPointer{ draft }](const bool aDrafted, const QString& aWhy) {
					if (guarded == nullptr) {
						return;
					}
					if (!aDrafted) {
						guarded->setText(tr("Not drafted: %1").arg(aWhy));
						guarded->setEnabled(true);
						for (auto& turn : Turns) {
							if (turn.Draft == guarded) {
								present_keep(turn);
							}
						}
						return;
					}
					for (auto& turn : Turns) {
						if (turn.Draft == guarded) {
							turn.Drafted = true;
						}
					}
					const auto navigable = static_cast<bool>(DraftNavigate);
					guarded->setText(navigable ? tr("Go to draft") : tr("Drafted"));
					guarded->setToolTip(navigable ? tr("Open the draft this reply was written into") : QString{ });
					guarded->setEnabled(navigable);
					for (auto& turn : Turns) {
						if (turn.Draft == guarded) {
							present_keep(turn);
						}
					}
				});
				return;
			}
		});
		connect(save, &QPushButton::clicked, this, [this, save] {
			for (auto& kept : Turns) {
				if (kept.SaveNote != save) {
					continue;
				}
				// Owner look v004: once kept, the button goes to the comment.
				if (kept.Note != 0U) {
					if (NoteNavigate) {
						NoteNavigate(kept.Note);
					}
					return;
				}
				if (!NoteDispatch) {
					return;
				}
				auto       text     = kept.AnswerText;
				const auto selected = reader_of(kept) != nullptr ? reader_of(kept)->rendered_view()->textCursor().selectedText() : QString{ };
				if (!selected.trimmed().isEmpty()) {
					text = selected;
					text.replace(QChar::ParagraphSeparator, QLatin1Char{ '\n' });
				}
				save->setEnabled(false);
				NoteDispatch(text, [this, guarded = QPointer{ save }](const bool aSaved, const QString& aWhy, const std::uint64_t aNote) {
					if (guarded == nullptr) {
						return;
					}
					if (!aSaved) {
						guarded->setText(tr("Not kept: %1").arg(aWhy));
						guarded->setEnabled(true);
						for (auto& turn : Turns) {
							if (turn.SaveNote == guarded) {
								present_keep(turn);
							}
						}
						return;
					}
					for (auto& turn : Turns) {
						if (turn.SaveNote == guarded) {
							turn.Note = aNote;
						}
					}
					const auto navigable = aNote != 0U && NoteNavigate;
					guarded->setText(navigable ? tr("Go to comment") : tr("Kept local"));
					guarded->setToolTip(navigable ? tr("Open the local comment this reply was kept as") : QString{ });
					guarded->setEnabled(navigable);
					for (auto& turn : Turns) {
						if (turn.SaveNote == guarded) {
							present_keep(turn);
						}
					}
				});
				return;
			}
		});
	}

	void agent_tab_view::set_answer(turn& aTurn, const QString& aText)
	{
		if (aTurn.AnswerSet && aText == aTurn.AnswerText && aTurn.BodyEmpty == aText.isEmpty()) {
			return;
		}
		aTurn.AnswerSet  = true;
		aTurn.AnswerText = aText;
		aTurn.FindingsBlock.clear();
		// The findings block is for the cards; the reply shows without it.
		// [[BPR-1861]]. The core ends the block where its JSON ends, so a
		// suggested comment's code fence cannot cut it in half, and shows a
		// block it cannot read whole, as code, never as a torn Markdown tail.
		if (aTurn.AnswerText.contains(QLatin1StringView{ core::agent_findings_fence.data(), static_cast<qsizetype>(core::agent_findings_fence.size()) })) {
			auto split = core::split_agent_answer(aTurn.AnswerText.toStdString());
			if (split.Block != core::agent_findings_block::absent) {
				aTurn.AnswerText = QString::fromStdString(split.Prose);
			}
			if (split.Block == core::agent_findings_block::complete) {
				aTurn.FindingsBlock = std::move(split.Payload);
			}
		}
		show_answer(aTurn);
		if (aTurn.Claim != nullptr) {
			const auto claim = aTurn.Returning == core::returning_operation::proposed_fix ? core::read_addressed_claim(aTurn.AnswerText.toStdString()) : std::nullopt;
			aTurn.Claim->setText(claim ? tr("Agent's claim: %1").arg(QString::fromUtf8(core::claim_words(*claim).data(), static_cast<qsizetype>(core::claim_words(*claim).size()))) : QString{ });
			aTurn.Claim->setVisible(claim.has_value());
			// RFC-BPR-0128 ([[BPR-2165]]). The claim reaches its thread's chip.
			// (A claim's answer is never folded into a report card.)
			if (claim && aTurn.About && ClaimObserver) {
				ClaimObserver(aTurn.About->Key, *claim, Turns.empty() ? 0U : static_cast<std::size_t>(&aTurn - Turns.data()));
			}
		}
		// RFC-BPR-0128 as amended (look ask-v005): one ask about several
		// threads lists a claim a thread; each reaches its thread's chip, and
		// the answer shows its prose with what the claims came to.
		if (aTurn.Returning == core::returning_operation::addressed_threads) {
			const auto claims = core::read_addressed_claims(aTurn.AnswerText.toStdString());
			if (ClaimObserver) {
				for (const auto& [thread, claim] : claims) {
					ClaimObserver(thread, claim, Turns.empty() ? 0U : static_cast<std::size_t>(&aTurn - Turns.data()));
				}
			}
			const auto fence = aTurn.AnswerText.indexOf(QLatin1StringView{ core::addressed_claims_fence.data(), static_cast<qsizetype>(core::addressed_claims_fence.size()) });
			if (fence >= 0 && !claims.empty()) {
				auto       prose = aTurn.AnswerText.left(fence).trimmed();
				const auto close = aTurn.AnswerText.indexOf(QStringLiteral("\n```"), fence + 3);
				if (close >= 0) {
					const auto after = aTurn.AnswerText.mid(close + 4).trimmed();
					if (!after.isEmpty()) {
						prose += QStringLiteral("\n\n") + after;
					}
				}
				auto counts = std::array<int, core::addressed_claim_count>{ };
				for (const auto& [thread, claim] : claims) {
					++counts[static_cast<std::size_t>(claim)];
				}
				auto parts = QStringList{ };
				for (std::size_t index = 0U; index < counts.size(); ++index) {
					if (counts[index] > 0) {
						const auto words = core::claim_words(static_cast<core::addressed_claim>(index));
						parts << QStringLiteral("%1 %2").arg(counts[index]).arg(QString::fromUtf8(words.data(), static_cast<qsizetype>(words.size())).toLower());
					}
				}
				// What the claims came to belongs with the summary, before the
				// first thread's section.
				const auto said = tr("Claims on %n thread(s): %1. Each is on its thread in Comments.", nullptr, static_cast<int>(claims.size())).arg(parts.join(QStringLiteral(", ")));
				// The first heading after the answer's first line (a title on
				// the first line stays the title).
				const auto heading = prose.indexOf(QRegularExpression{ QStringLiteral("\n#{1,6} ") });
				aTurn.AnswerText   = heading >= 0 ? prose.left(heading).trimmed() + QStringLiteral("\n\n") + said + QStringLiteral("\n\n") + prose.mid(heading + 1) : prose + QStringLiteral("\n\n") + said;
				show_answer(aTurn);
			}
		}
	}

	void agent_tab_view::show_answer(turn& aTurn)
	{
		// RFC-BPR-0128 ([[BPR-2166]]), Q7. A report by its shape: the card
		// stands in the answer's place; the answer stays the turn's text.
		const auto answer = aTurn.AnswerText.toStdString();
		// Q4: Explain this file and What changed since my review answer as
		// reports whatever their length.
		// Look ask-v007 ("Why does asking was this addressed on the PR ...
		// not show an attachment report?"): it was left out on purpose, as a
		// claim's answer; one about several threads is a report too, a section
		// a thread, with its claims on the threads.
		const auto many   = aTurn.Returning == core::returning_operation::addressed_threads;
		const auto always = !aTurn.Explain.isEmpty() || aTurn.Returning == core::returning_operation::latest_upload || many;
		// [[BPR-2246]]. A turn that ended without an answer has no report:
		// its text is why it stopped, shown in the thread.
		const auto report = aTurn.Returning != core::returning_operation::proposed_fix
			&& core::shows_report_attachment({ .AlwaysReport = always, .Ended = aTurn.Done, .Answered = aTurn.Outcome == core::agent_turn_outcome::answered }, answer);
		auto summary = QString{ };
		// RFC-BPR-0130 stage 5. The report's row and its verdict are the
		// turn's attachments: the projector hangs them on it from these.
		if (report) {
			const auto named = !always     ? QString{ }
				: many                     ? aTurn.Question
				: !aTurn.Explain.isEmpty() ? tr("Explain %1").arg(aTurn.Explain)
										   : tr("What changed since your review");
			// [[BPR-2219]]. The card reads the report, not what the agent said
			// while it worked.
			const auto card       = core::report_card_of(core::read_report_answer(answer).Report, named.toStdString());
			aTurn.ReportTitleText = QString::fromStdString(card.Title);
			aTurn.ReportSections  = card.Sections;
			summary               = QString::fromStdString(card.Summary);
			aTurn.VerdictWord     = card.Verdict;
			aTurn.VerdictTone     = card.VerdictTone;
		} else {
			aTurn.VerdictWord.clear();
			aTurn.VerdictTone = core::report_tone::neutral;
		}
		aTurn.ReportShown = report;

		// Owner look v004: the files and lines the answer names are links;
		// Copy and Keep local keep the answer as the agent wrote it.
		// [[BPR-1998]]: the core's one recogniser, for every agent reply.
		// A report shows its summary here, rendered (defect 3); the whole
		// report is its tab.
		const auto body = report ? summary : aTurn.AnswerText;
		// RFC-BPR-0130 stage 5. The transcript's reader shows it, under the
		// turn's identity, as tall as it reads.
		aTurn.Body      = LineNavigate && LineResolve ? agent_markdown_with_reference_links(body, LineResolve(), aTurn.ContextFile) : body;
		aTurn.BodyKey   = "agent-turn-" + std::to_string(aTurn.Serial) + (report ? "-summary" : "");
		aTurn.BodyEmpty = body.isEmpty();
		// [[BPR-2227]]. The answer's Feature blocks, as its request declared
		// them; the reader dresses each from these.
		aTurn.Blocks      = core::read_feature_blocks(answer, aTurn.Declared);
		const auto serial = aTurn.Serial;
		present_transcript();
		if (const auto at = turn_of(serial)) {
			Transcript->refresh_reply(*at);
			place_report_findings(*at);
			if (auto* const reader = reader_of(Turns[*at])) {
				reader->redress_code_blocks();
			}
			show_feature_note(Turns[*at]);
		}
	}

	void agent_tab_view::show_question(turn& aTurn)
	{
		if (aTurn.QuestionLabel == nullptr) {
			return;
		}
		// [[BPR-1998]]. The question's references, by the same recogniser,
		// each a link to what it opens; offsets are the text's UTF-8 bytes.
		struct shown_reference
		{
			qsizetype              Begin  = 0;
			qsizetype              Length = 0;
			agent_reference_target Target;
		};
		auto refs = std::vector<shown_reference>{ };
		if (LineNavigate && LineResolve) {
			const auto files = LineResolve();
			const auto bytes = aTurn.Question.toUtf8();
			for (const auto& found : core::find_agent_references(std::string_view{ bytes.constData(), static_cast<std::size_t>(bytes.size()) }, false)) {
				const auto paths = core::resolve_agent_reference(found.Path, files);
				if (paths.empty()) {
					continue;
				}
				auto target = agent_reference_target{ .First = found.First, .Last = found.Last, .Before = found.Before };
				for (const auto& path : paths) {
					target.Paths << QString::fromStdString(path);
				}
				const auto begin = QString::fromUtf8(bytes.left(static_cast<qsizetype>(found.Begin))).size();
				refs.push_back({ .Begin = begin, .Length = QString::fromUtf8(bytes.mid(static_cast<qsizetype>(found.Begin), static_cast<qsizetype>(found.Length))).size(), .Target = std::move(target) });
			}
		}
		// The one file the question names is where its answer's bare lines are.
		aTurn.ContextFile.clear();
		for (const auto& ref : refs) {
			if (ref.Target.Paths.size() != 1) {
				aTurn.ContextFile.clear();
				break;
			}
			if (aTurn.ContextFile.isEmpty()) {
				aTurn.ContextFile = ref.Target.Paths.front();
			} else if (aTurn.ContextFile != ref.Target.Paths.front()) {
				aTurn.ContextFile.clear();
				break;
			}
		}
		// RFC-BPR-0125 (AC07). Folded, the first six lines show, and only
		// the references within them are links.
		// [[BPR-2219]]. A named turn's text shows whole, or not at all.
		if (aTurn.QuestionLabel != nullptr) {
			aTurn.QuestionLabel->setVisible(aTurn.Name.isEmpty() || aTurn.Edited || aTurn.Unfolded);
		}
		auto shown = aTurn.Question;
		if (aTurn.ShowAll != nullptr && !aTurn.Unfolded && (aTurn.Name.isEmpty() || aTurn.Edited)) {
			shown = aTurn.Question.section(QLatin1Char{ '\n' }, 0, folded_question_lines - 1) + QStringLiteral("…");
			std::erase_if(refs, [cut = shown.size() - 1](const shown_reference& aRef) { return aRef.Begin + aRef.Length > cut; });
		}
		auto html = QString{ };
		auto at   = qsizetype{ 0 };
		for (const auto& ref : refs) {
			html += shown.mid(at, ref.Begin - at).toHtmlEscaped();
			html += QStringLiteral("<a href=\"%1\">%2</a>").arg(agent_reference_link_text(ref.Target).toHtmlEscaped(), shown.mid(ref.Begin, ref.Length).toHtmlEscaped());
			at = ref.Begin + ref.Length;
		}
		html += shown.mid(at).toHtmlEscaped();
		html.replace(QLatin1Char{ '\n' }, QStringLiteral("<br>"));
		aTurn.QuestionLabel->setTextFormat(refs.empty() ? Qt::PlainText : Qt::RichText);
		aTurn.QuestionLabel->setText(refs.empty() ? shown : html);
		aTurn.QuestionLabel->setTextInteractionFlags(refs.empty() ? Qt::TextSelectableByMouse : Qt::TextSelectableByMouse | Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
		aTurn.QuestionLabel->setAccessibleName(aTurn.Question);
		aTurn.QuestionLabel->setToolTip(refs.empty() ? QString{ } : tr("Click a file and line to open it in Review"));
	}

	void agent_tab_view::follow_link(const QString& aLink)
	{
		if (LineNavigate && LineResolve) {
			static_cast<void>(follow_agent_reference(this, aLink, LineNavigate, ReferenceChooser));
		}
	}

	void agent_tab_view::set_note_navigation(agent_note_navigation aNavigate) { NoteNavigate = std::move(aNavigate); }

	void agent_tab_view::set_catalog_dispatch(std::function<void(std::uint64_t)> aDispatch) { CatalogDispatch = std::move(aDispatch); }

	void agent_tab_view::set_reset_dispatch(std::function<void()> aReset, std::function<bool()> aConfirm)
	{
		ResetDispatch = std::move(aReset);
		ResetConfirm  = std::move(aConfirm);
	}

	void agent_tab_view::reset_agents()
	{
		if (ResetRoute) {
			ResetRoute();
			return;
		}
		if (!alive() || State == agent_tab_state::working || !ResetDispatch) {
			return;
		}
		const auto confirmed = ResetConfirm ? ResetConfirm()
											: QMessageBox::warning(this, tr("Reset agents?"),
																   tr("This removes every agent you added and its model, effort and check, the clone folders and the clones linked to repositories, "
																	  "and your edited review skill (a copy is saved to Downloads first). Notes, drafts and agent conversations stay. Setup then starts again."),
																   QMessageBox::Reset | QMessageBox::Cancel, QMessageBox::Cancel)
				== QMessageBox::Reset;
		if (!confirmed) {
			return;
		}
		ResetDispatch();
		if (SetupView != nullptr) {
			SetupView->begin(core::setup_step::agent);
		}
		refresh();
	}

	void agent_tab_view::set_line_links(agent_reference_files_source aFiles, agent_reference_navigation aNavigate)
	{
		LineResolve  = std::move(aFiles);
		LineNavigate = std::move(aNavigate);
		for (auto& kept : Turns) {
			show_question(kept);
			show_answer(kept);
		}
	}

	void agent_tab_view::set_inline_code_file(const QString& aFileName)
	{
		if (InlineCodeFile == aFileName) {
			return;
		}
		InlineCodeFile = aFileName;
		for (const auto& kept : Turns) {
			if (auto* const reader = reader_of(kept); reader != nullptr) {
				reader->set_inline_code_selector(InlineCodeFile.toStdString());
			}
		}
	}

	auto agent_tab_view::turn_question_label(const std::size_t aTurn) const -> QLabel* { return aTurn < Turns.size() ? Turns[aTurn].QuestionLabel.data() : nullptr; }

	auto agent_tab_view::turn_answer_view(const std::size_t aTurn) const -> markdown_body_view* { return aTurn < Turns.size() ? Transcript->reply(aTurn) : nullptr; }

	void agent_tab_view::present_thread(const std::vector<agent_thread_turn>& aTurns)
	{
		// Owner report 2026-11-10. A turn shown again gets its cards back.
		retain_turn_cards();
		// The thread is drawn again from what was kept: every turn's widgets
		// go, with its cards.
		Transcript->present(core::chat_transcript{ });
		// [[BPR-2184]] (review N5). A turn drawn again in its place keeps its
		// identity and ending, so a report keyed by it still finds it.
		auto before = std::vector<std::tuple<QString, std::uint64_t, QString>>{ };
		before.reserve(Turns.size());
		for (const auto& kept : Turns) {
			before.emplace_back(kept.Question, kept.Serial, kept.Ending);
		}
		Turns.clear();
		// A turn's cards went with its widgets.
		std::erase_if(CardEntries, [](const card_entry& aEntry) { return aEntry.Turn.has_value(); });
		for (const auto& shown : aTurns) {
			auto next = turn{ };
			// [[BPR-2241]]. A turn kept with how it ended as an outcome
			// rather than the line it settled with (a native session's, or
			// one no window saw end) is said as the live turn said it.
			const auto worded = shown.Footer.contains(QLatin1Char{ ' ' });
			const auto ending = worded ? shown.Footer.section(QStringLiteral(" · "), 0, 0)
									   : agent_turn_ending_words(Run.Agent, shown.Outcome, shown.Seconds);
			const auto footer = worded ? shown.Footer : ending + QLatin1Char{ '.' };
			if (const auto at = Turns.size(); at < before.size() && std::get<0>(before[at]) == shown.Question) {
				next.Serial = std::get<1>(before[at]);
				next.Ending = std::get<2>(before[at]);
			} else {
				next.Ending = ending;
			}
			next.Question   = shown.Question;
			next.Name       = shown.Name;
			next.Edited     = shown.Edited;
			next.Done       = true;
			next.AskedAt    = shown.AskedAt;
			next.AnsweredAt = shown.AnsweredAt;
			next.Outcome    = shown.Outcome;
			next.Steered    = shown.Steered;
			next.Line       = footer;
			if (next.Serial == 0U) {
				next.Serial = NextSerial++;
			}
			// [[BPR-1860]]. Kept before its answer is shown: the code host
			// answers a text it has seen from its cache inside the ask, and
			// `apply_code_syntax` hands spans only to the turns kept here.
			Turns.push_back(std::move(next));
			auto& kept = Turns.back();
			present_transcript();
			set_answer(kept, shown.Answer);
			// [[BPR-2005]]. A turn this window saw end keeps its line and its
			// folded block when the thread is drawn again.
			// The same question in the same order: the latest such turn not
			// already matched.
			const auto asked   = std::ranges::count_if(Turns, [&kept](const turn& aEarlier) { return aEarlier.Question == kept.Question; });
			auto       seen    = EndedTurns.end();
			auto       matched = decltype(asked){ 0 };
			for (auto at = EndedTurns.begin(); at != EndedTurns.end(); ++at) {
				if (at->Question == kept.Question && ++matched == asked) {
					seen = at;
				}
			}
			if (seen != EndedTurns.end()) {
				if (!worded) {
					kept.Line = seen->Footer;
				}
				if (!seen->Ending.isEmpty()) {
					set_answer(kept, seen->Ending);
				}
				kept.Ran = core::chat_activity{ .Activity = seen->Activity, .Seconds = seen->Seconds };
			}
			settle_reply_footer(kept);
			// The cards this view still holds are the freshest; otherwise
			// those the host read from the stored answer, as they were left.
			if (!restore_turn_cards(Turns.size() - 1U)) {
				make_restored_cards(Turns.size() - 1U, shown.Cards);
			}
		}
		Finished = false;
		present_session_cost(std::nullopt);
		refresh();
	}

	void agent_tab_view::set_footer_observers(agent_tab_run_observer aRun, std::function<void(const QString&)> aEnded, std::function<void(std::optional<core::agent_cost>)> aCost)
	{
		RunObserver   = std::move(aRun);
		EndedObserver = std::move(aEnded);
		CostObserver  = std::move(aCost);
	}

	void agent_tab_view::present_session_cost(const std::optional<core::agent_cost> aTotal)
	{
		SessionTotal = aTotal;
		if (CostObserver) {
			CostObserver(aTotal);
		}
	}

	auto agent_tab_view::send_tip() const -> QString
	{
		return tr("Send the question to the agent (Return). Shift+Return starts a new line.");
	}

	void agent_tab_view::make_restored_cards(const std::size_t aTurn, const std::vector<agent_restored_finding_card>& aCards)
	{
		if (aTurn >= Turns.size() || aCards.empty()) {
			return;
		}
		for (const auto& restored : aCards) {
			CardEntries.push_back(card_entry{
				.Id       = NextCardId++,
				.Session  = restored.Session,
				.Ordinal  = restored.Ordinal,
				.Finding  = restored.Finding,
				.Anchored = false,
				// A card that was being worked on when the application closed
				// is open again.
				.State = restored.State == agent_finding_card_state::working ? agent_finding_card_state::open : restored.State,
				.Why   = restored.Why,
				.Note  = restored.State == agent_finding_card_state::noted || restored.State == agent_finding_card_state::drafted ? restored.Note : 0U,
				.Turn  = aTurn,
			});
		}
		// The turn's cards are its attachment, made from these records.
		present_transcript();
		place_report_findings(aTurn);
	}

	void agent_tab_view::observe_card_state(const std::string& aFindingsBlock, const card_entry& aEntry) const
	{
		if (!CardObserver || aFindingsBlock.empty() || aEntry.State == agent_finding_card_state::working) {
			return;
		}
		CardObserver({ .FindingsBlock = aFindingsBlock, .Ordinal = aEntry.Ordinal, .State = aEntry.State, .Why = aEntry.Why, .Note = aEntry.Note });
	}

	void agent_tab_view::retain_turn_cards()
	{
		for (std::size_t index = 0U; index < Turns.size(); ++index) {
			auto kept = retained_cards{ .Answer = Turns[index].AnswerText.trimmed(), .FindingsBlock = Turns[index].FindingsBlock, .Cards = { } };
			for (const auto& entry : CardEntries) {
				if (entry.Turn == std::optional{ index }) {
					auto card   = entry;
					card.Turn   = std::nullopt;
					card.Widget = nullptr;
					kept.Cards.push_back(std::move(card));
				}
			}
			if (!kept.Cards.empty() && (!kept.Answer.isEmpty() || !kept.FindingsBlock.empty())) {
				RetainedCards.push_back(std::move(kept));
			}
		}
		if (RetainedCards.size() > maximum_retained_card_turns) {
			RetainedCards.erase(RetainedCards.begin(), RetainedCards.end() - static_cast<std::ptrdiff_t>(maximum_retained_card_turns));
		}
	}

	auto agent_tab_view::restore_turn_cards(const std::size_t aTurn) -> bool
	{
		if (aTurn >= Turns.size()) {
			return false;
		}
		const auto& shown  = Turns[aTurn];
		const auto  answer = shown.AnswerText.trimmed();
		// The findings block names the cards exactly. The answer's words do
		// when the block is not there: findings that came without one, or the
		// kept thread, which keeps the answer as shown.
		const auto found = std::ranges::find_if(RetainedCards, [&shown, &answer](const retained_cards& aKept) {
			return (!aKept.FindingsBlock.empty() && aKept.FindingsBlock == shown.FindingsBlock) || (!answer.isEmpty() && aKept.Answer == answer);
		});
		if (found == RetainedCards.end()) {
			return false;
		}
		auto cards = std::move(found->Cards);
		RetainedCards.erase(found);
		for (auto& card : cards) {
			card.Turn = aTurn;
			card.Texts.clear();
			CardEntries.push_back(std::move(card));
		}
		present_transcript();
		place_report_findings(aTurn);
		return true;
	}

	void agent_tab_view::set_thread_observer(std::function<void(std::vector<agent_thread_turn>)> aObserver) { ThreadObserver = std::move(aObserver); }

	auto agent_tab_view::thread_turns() const -> std::vector<agent_thread_turn>
	{
		auto result = std::vector<agent_thread_turn>{ };
		for (const auto& kept : Turns) {
			if (kept.Done) {
				// Owner report 2026-11-10, after BPR-2052. The kept thread keeps
				// the findings block its cards come from, so they are made again
				// when it is read back after a restart. Shown again here, the
				// answer shows without it. A block the kept text could not hold
				// whole is left off rather than torn.
				auto answer = kept.AnswerText;
				if (!kept.FindingsBlock.empty()) {
					auto withBlock = answer + QStringLiteral("\n\n") + QLatin1StringView{ core::agent_findings_fence.data(), static_cast<qsizetype>(core::agent_findings_fence.size()) }
						+ QLatin1Char{ '\n' } + QString::fromStdString(kept.FindingsBlock) + QStringLiteral("\n```");
					if (static_cast<std::size_t>(withBlock.toUtf8().size()) <= application::maximum_conversation_text_bytes) {
						answer = std::move(withBlock);
					}
				}
				result.push_back({ .Question   = kept.Question,
								   .Name       = kept.Name,
								   .Edited     = kept.Edited,
								   .Answer     = answer,
								   .Footer     = kept.Line,
								   .AskedAt    = kept.AskedAt,
								   .AnsweredAt = kept.AnsweredAt,
								   .Outcome    = kept.Outcome,
								   .Steered    = kept.Steered });
			}
		}
		return result;
	}

	void agent_tab_view::set_clear_session_dispatch(std::function<void()> aDispatch) { ClearDispatch = std::move(aDispatch); }

	void agent_tab_view::set_clear_confirmation(std::function<bool(std::size_t)> aConfirm) { ClearConfirm = std::move(aConfirm); }

	void agent_tab_view::clear_session()
	{
		if (!alive() || State == agent_tab_state::working) {
			return;
		}
		if (ClearDispatch) {
			ClearDispatch();
		}
	}

	auto agent_tab_view::new_session_action() const noexcept -> QAction* { return HistoryItems->new_session_action(); }

	void agent_tab_view::refresh_history()
	{
		HistoryItems->refresh();
	}

	void agent_tab_view::present_session_notice()
	{
		// While the sessions are read again the line stays as it was.
		if (SessionNotice == nullptr || NativeHistoryView.Loading) {
			return;
		}
		// RFC-BPR-0130's accepted words, naming the agent the tab asks now. A
		// session that goes on in the ordinary way says nothing, and the line
		// is then empty as well as hidden.
		const auto& view = NativeHistoryView;
		// [[BPR-2059]], owner 2026-11-10: a carried-over conversation's counts
		// are a diagnostic, not words for the reviewer. They stay on the line
		// for diagnostics and tests, and its tooltip says what was left out
		// only when something was.
		SessionNotice->setProperty("replayTurnsOmitted", QVariant::fromValue<qulonglong>(view.ReplayTurnsOmitted));
		SessionNotice->setProperty("replayTextCutBytes", QVariant::fromValue<qulonglong>(view.ReplayTextCutBytes));
		auto tip = view.Replay ? chat_history_menu::carry_over_tip(view.ReplayTurnsOmitted, view.ReplayTextCutBytes > 0U) : QString{ };
		if (view.Replay && !view.ReplaySource.empty()) {
			tip += tr(" Source history: %1").arg(QString::fromStdString(view.ReplaySource));
		}
		SessionLine->present(core::plan_session_notice(core::chat_continuation_of(view.Replay, view.NativeSupported), agent_name().toStdString(), tip.toStdString()));
	}

	void agent_tab_view::present_review_scope()
	{
		if (ReviewScope == nullptr) {
			return;
		}
		const auto* const settings = RunSettingsSource->current();
		if (settings == nullptr || (!settings->ReviewScoped && !settings->WebSearchApplies)) {
			ReviewScope->setProperty("reviewScope", QString{ });
			ReviewScope->setProperty("scopeRefusal", QString{ });
			ReviewScope->setProperty("webSearch", QString{ });
			ReviewScope->setProperty("launchStanding", QString{ });
			ReviewScope->clear();
			ReviewScope->hide();
			return;
		}
		const auto webSearchWords = [](const core::agent_web_search aWebSearch) {
			switch (aWebSearch) {
			case core::agent_web_search::off:         return tr("Web search: off.");
			case core::agent_web_search::search_only: return tr("Web search: search only.");
			case core::agent_web_search::own:         return tr("Web search: the agent's own settings decide.");
			}
			return QString{ };
		};
		if (!settings->ReviewScoped) {
			ReviewScope->setProperty("reviewScope", QString{ });
			ReviewScope->setProperty("scopeRefusal", QString{ });
			ReviewScope->setProperty("webSearch", QString::fromUtf8(core::stable_name(settings->WebSearch).data()));
			ReviewScope->setProperty("launchStanding", QString{ });
			ReviewScope->setText(webSearchWords(settings->WebSearch));
			ReviewScope->show();
			return;
		}
		// The core decides, from the same facts a turn's launch is decided
		// from; the line only says it.
		const auto bound    = NativeHistoryView.Loading ? std::nullopt : NativeHistoryView.SelectedScope;
		const auto decision = core::decide_antigravity_scope({ .Platform = settings->ScopePlatform, .Qualified = settings->ScopeQualified, .Bound = bound, .OwnMcpConfiguration = settings->OwnMcp, .WebSearch = settings->WebSearch });
		const auto agent    = settings->Agent.isEmpty() ? agent_name() : settings->Agent;
		const auto scope    = [](const core::agent_review_scope aScope) { return aScope == core::agent_review_scope::checkout ? tr("this pull request's read-only checkout") : tr("Review context only"); };
		auto       words    = QString{ };
		if (decision.Record && decision.Record->Scope == core::agent_review_scope::checkout) {
			words = settings->WebSearch == core::agent_web_search::search_only
				? tr("%1 reads this pull request's checkout, read-only. It can't change files, run commands or fetch pages. Web search: search only.").arg(agent)
				: tr("%1 reads this pull request's checkout, read-only. It can't change files, run commands or reach the network. Web search: off.").arg(agent);
		} else if (decision.Record) {
			words = tr("Review context only: %1 answers from the description, the changed files' diffs, the review threads and the lines you select. It can't open files or run anything.").arg(agent) + QStringLiteral(" ")
				+ webSearchWords(settings->WebSearch);
		} else if (decision.Refusal == core::antigravity_scope_refusal::own_mcp_configuration) {
			words = tr("%1 runs with MCP Off. Set this agent's MCP servers to Off in Settings › Agents & context before you ask.").arg(agent) + QStringLiteral(" ") + webSearchWords(settings->WebSearch);
		} else if (decision.Refusal == core::antigravity_scope_refusal::own_web_search) {
			words = tr("%1 doesn't use its own web search configuration. Set Web search to Off or Search only in Settings › Agents & context before you ask.").arg(agent) + QStringLiteral(" ") + webSearchWords(settings->WebSearch);
		} else if (decision.Refusal == core::antigravity_scope_refusal::bound_unavailable) {
			words = tr("This conversation runs in %1, which %2 isn't qualified for on this computer now. Its history is kept.").arg(scope(bound.value_or(core::agent_review_scope::checkout)), agent)
				+ (decision.Available ? QStringLiteral(" ") + tr("Start a new session to ask in %1.").arg(scope(*decision.Available)) : QString{ }) + QStringLiteral(" ") + webSearchWords(settings->WebSearch);
		} else if (settings->WebSearch == core::agent_web_search::search_only) {
			words = tr("%1 isn't qualified for web search on this computer yet, so nothing is sent to it. Web search: search only.").arg(agent);
		} else {
			words = tr("%1 isn't qualified for review on this computer yet, so nothing is sent to it. Web search: off.").arg(agent);
		}
		// RFC-BPR-0134 AC16 ([[BPR-2488]]). Whether the launch is the
		// qualified one, said where the reviewer decides.
		if (decision.Record && settings->ScopeStanding) {
			words += QStringLiteral(" ")
				+ (*settings->ScopeStanding == core::antigravity_launch_standing::qualified ? tr("The qualified launch for %1.").arg(settings->ScopeQualifiedVersion)
																							: tr("Its launch is not qualified as written: it says what the qualified launch says, written another way, and is checked each time it starts."));
		}
		ReviewScope->setProperty("launchStanding", decision.Record && settings->ScopeStanding ? QString::fromUtf8(core::stable_name(*settings->ScopeStanding).data()) : QString{ });
		ReviewScope->setProperty("reviewScope", decision.Record ? QString::fromUtf8(core::stable_name(decision.Record->Scope).data()) : QString{ });
		ReviewScope->setProperty("scopeRefusal", QString::fromUtf8(core::stable_name(decision.Refusal).data()));
		ReviewScope->setProperty("webSearch", QString::fromUtf8(core::stable_name(settings->WebSearch).data()));
		ReviewScope->setText(words);
		ReviewScope->show();
	}

	void agent_tab_view::present_native_history(const application::native_agent_history_projection& aView)
	{
		NativeHistoryView = aView;
		if (aView.Loading) {
			HistoryItems->present(aView);
			return;
		}
		show_session_title();
		if (aView.SelectedMove) {
			const auto from = QString::fromUtf8(core::canonical_hex(aView.SelectedMove->first).view().substr(0U, 7U));
			const auto to   = QString::fromUtf8(core::canonical_hex(aView.SelectedMove->second).view().substr(0U, 7U));
			ConversationMoved->setText(tr("Updated to %1 — this pull request's checkout moved from %2 while another session asked. The agent is told with your next question.").arg(to, from));
		}
		ConversationMoved->setVisible(aView.SelectedMove.has_value());
		present_session_notice();
		present_review_scope();
		// [[BPR-2377]], RFC-BPR-0130. The sessions, in the one History menu.
		HistoryItems->present(aView);
		refresh_history();
	}

	void agent_tab_view::set_suggestion_context(std::function<agent_suggestion_context()> aContext)
	{
		SuggestionContext = std::move(aContext);
		refresh_suggestions();
	}

	auto agent_tab_view::suggestions() const -> QStringList { return Suggestions->prompts(); }

	auto agent_tab_view::suggestion_buttons() const -> std::vector<QPushButton*> { return Suggestions->buttons(); }

	void agent_tab_view::send_prompt(const QString& aPrompt) { choose_prompt(aPrompt, false); }

	void agent_tab_view::set_prompt_source(prompt_source aSource)
	{
		PromptSource = std::move(aSource);
		refresh_suggestions();
	}

	auto agent_tab_view::prompt_view() const -> core::prompt_chat_view
	{
		const auto context = current_suggestion_context();
		const auto check   = ConversationShown && ConversationShown->Check;
		auto       view    = core::prompt_chat_view{ .Place = ConversationShown && !check ? core::prompt_place::conversation : core::prompt_place::agent_tab, .ChatEmpty = Turns.empty() };
		if (check) {
			view.Check = ConversationShown->Key;
		} else if (ConversationShown) {
			view.Thread       = ConversationShown->Key;
			view.TakesReplies = ConversationShown->Replies;
		}
		if (!context.OpenFile.isEmpty()) {
			view.OpenFile = context.OpenFile.toStdString();
		}
		if (context.Lines) {
			view.Lines = core::prompt_line_range{ .First = context.Lines->first, .Last = context.Lines->second };
		}
		return view;
	}

	auto agent_tab_view::offered(const QString& aKeyOrLabel) const -> const core::prompt_offer*
	{
		const auto key   = aKeyOrLabel.toStdString();
		const auto found = std::ranges::find_if(Offered, [&key](const core::prompt_offer& aOffer) { return aOffer.Id == key; });
		if (found != Offered.end()) {
			return &*found;
		}
		const auto named = std::ranges::find(Offered, key, &core::prompt_offer::Label);
		return named != Offered.end() ? &*named : nullptr;
	}

	void agent_tab_view::choose_prompt(const QString& aPrompt, const bool aEditFirst)
	{
		if (!alive()) {
			return;
		}
		// RFC-BPR-0116. A returning suggestion asks its own question.
		const auto returning = ReturningPrompts.find(aPrompt);
		const auto byLabel   = std::ranges::find_if(ReturningPrompts, [&aPrompt](const auto& aEntry) {
			return (aEntry.first == latest_upload_key() ? tr("What changed since my review") : tr("Was this addressed?")) == aPrompt;
		});
		if (const auto chosen = returning != ReturningPrompts.end() ? returning : byLabel; chosen != ReturningPrompts.end()) {
			if (!aEditFirst) {
				// [[BPR-2251]]. What changed since my review reads the change
				// at the press; the host asks once it has.
				if (chosen->second == core::returning_operation::latest_upload && LatestUploadDispatch) {
					LatestUploadDispatch();
				} else {
					ask_returning(chosen->second);
				}
			}
			return;
		}
		// RFC-BPR-0125. A press expands against the facts at the press: the
		// list is decided again, and a prompt that no longer applies does
		// nothing.
		refresh_suggestions();
		const auto* const found = offered(aPrompt);
		if (found == nullptr) {
			return;
		}
		press_offer(*found, aEditFirst);
	}

	auto agent_tab_view::send_decided_prompt(const core::prompt_offer& aOffer) -> release_outcome
	{
		if (!alive()) {
			return release_outcome::refused;
		}
		Released = release_outcome::refused;
		press_offer(aOffer, false);
		return Released;
	}

	void agent_tab_view::press_offer(const core::prompt_offer& aChosen, const bool aEditFirst)
	{
		// NOLINTNEXTLINE(performance-unnecessary-copy-initialization): aChosen can point into Offered, which ask() rebuilds.
		const auto offer    = aChosen;
		const auto text     = QString::fromStdString(offer.Expansion.Text);
		auto*      composer = Composer;
		const auto draft    = composer->toPlainText();
		const auto press    = core::decide_agent_suggestion_press({
			.EditFirst = aEditFirst || offer.finish(),
			.DraftHeld = !draft.trimmed().isEmpty(),
			.Usable    = core::decide_agent_suggestion_use({ .Sendable = chat_sendable() && State != agent_tab_state::working, .RevisionChoice = revision_choice_waits() }) == core::agent_suggestion_block::none,
		});
		auto       carried  = macro_send{
			.Key       = QString::fromStdString(offer.Id),
			.Name      = QString::fromStdString(offer.Label),
			.Subject   = core::suggested_subject_of(offer.Subject),
			.Review    = offer.Result == core::prompt_result::findings_report,
			.Result    = offer.Result,
			.Expansion = text,
		};
		const auto toEnd = [composer] {
			auto cursor = composer->textCursor();
			cursor.movePosition(QTextCursor::End);
			composer->setTextCursor(cursor);
		};
		switch (press) {
		case core::agent_suggestion_press::ignored:            return;
		case core::agent_suggestion_press::send:
		case core::agent_suggestion_press::send_keeping_draft: {
			// AC09. Sent as offered: skills only from the template's own
			// text, and never read as a command.
			const auto kept   = press == core::agent_suggestion_press::send_keeping_draft;
			carried.SkillText = core::prompt_skill_text(offer.Expansion);
			composer->setPlainText(text);
			// Sent alone, as if typed and sent; what the reviewer had typed
			// is put back, and its turn's start leaves it there.
			KeepingDraft = kept;
			SendingMacro = std::move(carried);
			ask();
			SendingMacro.reset();
			KeepingDraft = false;
			if (kept) {
				composer->setPlainText(draft);
				toEnd();
			}
			return;
		}
		case core::agent_suggestion_press::edit: {
			composer->setPlainText(text);
			auto cursor = composer->textCursor();
			cursor.setPosition(caret_of(offer.Expansion));
			composer->setTextCursor(cursor);
			break;
		}
		case core::agent_suggestion_press::edit_after_draft: {
			// Added, never replacing: on its own line after the words there,
			// and undone in one step.
			toEnd();
			const auto lead = draft.endsWith(QLatin1Char('\n')) ? QString{ } : QStringLiteral("\n");
			const auto from = composer->textCursor().position() + static_cast<int>(lead.size());
			composer->textCursor().insertText(lead + text);
			auto cursor = composer->textCursor();
			cursor.setPosition(from + caret_of(offer.Expansion));
			composer->setTextCursor(cursor);
			break;
		}
		}
		// Q2. A drafted prompt keeps its subject and kind, shown as a chip.
		DraftedMacro = std::move(carried);
		present_macro_chip();
		composer->setFocus(Qt::OtherFocusReason);
	}

	void agent_tab_view::draft_prompt_here(const QString& aKey)
	{
		if (!alive()) {
			return;
		}
		// RFC-BPR-0125 AC23 (Q6). Expanded against the facts at the choice,
		// as a press is; one that no longer applies does nothing.
		refresh_suggestions();
		const auto* const found = offered(aKey);
		if (found == nullptr) {
			return;
		}
		const auto offer = *found;
		const auto text  = QString::fromStdString(offer.Expansion.Text);
		auto       at    = Composer->textCursor();
		const auto from  = at.position();
		at.insertText(text);
		at.setPosition(from + caret_of(offer.Expansion));
		Composer->setTextCursor(at);
		// Q2. Drafted, it keeps its subject and kind behind its chip.
		DraftedMacro = macro_send{
			.Key       = QString::fromStdString(offer.Id),
			.Name      = QString::fromStdString(offer.Label),
			.Subject   = core::suggested_subject_of(offer.Subject),
			.Review    = offer.Result == core::prompt_result::findings_report,
			.Result    = offer.Result,
			.Expansion = text,
		};
		present_macro_chip();
		Composer->setFocus(Qt::OtherFocusReason);
	}

	void agent_tab_view::set_prompt_menu_dispatch(agent_suggestion_list::menu_dispatch aDispatch)
	{
		if (Suggestions != nullptr) {
			Suggestions->set_menu_dispatch(std::move(aDispatch));
		}
	}

	void agent_tab_view::present_macro_chip()
	{
		if (MacroChip == nullptr) {
			return;
		}
		if (DraftedMacro) {
			MacroText->setText(DraftedMacro->Name);
			const auto as = DraftedMacro->Review                                         ? tr("Sent as a review")
				: DraftedMacro->Subject == core::agent_suggested_subject::open_file      ? tr("Sent as a question about the open file")
				: DraftedMacro->Subject == core::agent_suggested_subject::selected_lines ? tr("Sent as a question about the selected lines")
				: ConversationShown && ConversationShown->Check                          ? tr("Sent as a question about the check")
				: ConversationShown                                                      ? tr("Sent as a question about the conversation")
																						 : tr("Sent as a question about the pull request");
			MacroChip->setToolTip(tr("%1, as the suggested prompt %2 is. Remove this to send what you wrote as a typed question.").arg(as, DraftedMacro->Name));
			MacroChip->setAccessibleName(tr("Suggested prompt %1").arg(DraftedMacro->Name));
		}
		MacroChip->setVisible(DraftedMacro.has_value());
	}

	auto agent_tab_view::macro_chip_text() const -> QString { return MacroChip == nullptr || MacroChip->isHidden() ? QString{ } : MacroText->text(); }

	void agent_tab_view::refresh_suggestions()
	{
		if (!alive() || Suggestions == nullptr) {
			return;
		}
		const auto context = current_suggestion_context();
		present_lines_chip(context);
		// RFC-BPR-0125; [[BPR-2181]] (AC13). The offers are decided outside
		// the tab, from what it shows and what the window holds; this
		// presents them. Owner decision (a): the pull request, the open file
		// when one is open, what the change could break, and the selected
		// lines when lines are selected.
		const auto offers = PromptSource ? PromptSource(prompt_view()) : core::chat_prompts{ };
		Offered           = offers.Pressable;
		auto chips        = std::vector<agent_suggestion>{ };
		auto more         = std::vector<agent_suggestion>{ };
		ReturningPrompts.clear();
		// RFC-BPR-0116 ([[BPR-2073]], [[BPR-2074]]). First when commits
		// followed my review, or on a thread I commented in once they did.
		// They are the host's questions, not suggested prompts.
		if (ConversationShown ? ConversationShown->Addressed : LatestUpload.State == core::latest_upload_state::offered) {
			const auto key   = ConversationShown ? proposed_fix_key() : latest_upload_key();
			const auto label = ConversationShown ? tr("Was this addressed?") : tr("What changed since my review");
			chips.push_back({ .Key = key, .Label = label, .Expansion = label });
			ReturningPrompts[key] = ConversationShown ? core::returning_operation::proposed_fix : core::returning_operation::latest_upload;
		}
		for (const auto& offer : offers.Chips) {
			chips.push_back(suggestion_of(offer));
		}
		for (const auto& offer : offers.More) {
			more.push_back(suggestion_of(offer));
		}
		// A prompt is a question sent by a press, held to what a typed one
		// is: while the card asks which revision to go on with it waits, and
		// says what to choose first. The core decides.
		const auto block = core::decide_agent_suggestion_use({ .Sendable = chat_sendable() && State != agent_tab_state::working, .RevisionChoice = revision_choice_waits() });
		Suggestions->present(std::move(chips), std::move(more));
		Suggestions->set_usable(block == core::agent_suggestion_block::none, block == core::agent_suggestion_block::revision_choice ? revision_choice_words() : QString{ });
		const auto conversing = State != agent_tab_state::not_set_up && State != agent_tab_state::setting_up;
		Suggestions->lead()->setVisible(Turns.empty());
		// [[BPR-1755]], the owner's accept of look v007 ("Hide
		// suggestions until the the agent is done thinking"): none while a
		// turn runs; they return when it has finished. [[BPR-1847]]: none
		// before the setup has finished either; the core decides. A passed
		// check's Ready line does not hold them back ([[BPR-1877]]).
		const auto verdict = suggestions_verdict();
		Suggestions->setVisible(verdict == core::agent_suggestions_verdict::shown);
		SuggestionsMenu->setVisible(conversing && verdict != core::agent_suggestions_verdict::setup_unfinished);
		// The setup's way in, unless the setup is on screen. Only once the
		// setup knows what is missing: not while agents are still being
		// looked for. [[BPR-1877]]: an unfinished setup always says why the
		// prompts are not there, whatever else is on screen.
		const auto known = SetupView == nullptr || SetupView->projection().Detected;
		SetupPrompt->setVisible(conversing && known && verdict == core::agent_suggestions_verdict::setup_unfinished);
		// [[BPR-1881]]. The Tour tab's agent features follow the same verdict.
		if (const auto readiness = setup_readiness(); ReadinessObserver && ToldReadiness != readiness) {
			ToldReadiness = readiness;
			ReadinessObserver();
		}
		if (AvailabilityObserver) {
			AvailabilityObserver(false);
		}
	}

	void agent_tab_view::draft_prompt(const QString& aPrompt) { choose_prompt(aPrompt, true); }

	auto agent_tab_view::ready_to_send() const -> bool { return State != agent_tab_state::working && chat_sendable(); }

	void agent_tab_view::return_unqueued(const QString& aText, const QString& aWhy)
	{
		if (!alive()) {
			return;
		}
		const auto typed = Composer->toPlainText();
		draft_text(typed.trimmed().isEmpty() ? aText : aText + QStringLiteral("\n\n") + typed);
		Notice->setText(aWhy);
		Notice->show();
	}

	void agent_tab_view::draft_text(const QString& aText)
	{
		if (!alive()) {
			return;
		}
		auto* const composer = Composer;
		composer->setPlainText(aText);
		auto cursor = composer->textCursor();
		cursor.movePosition(QTextCursor::End);
		composer->setTextCursor(cursor);
		composer->setFocus(Qt::OtherFocusReason);
	}

	void agent_tab_view::set_follow_up_steer(const bool aSteer)
	{
		FollowUpSteer = aSteer;
		refresh_send_label();
	}

	/// While a turn runs or messages wait, Send says what Return will do.
	void agent_tab_view::refresh_send_label()
	{
		const auto following = FollowUp && core::decide_follow_up({ .TurnShown = State == agent_tab_state::working, .QueueHolds = QueueOccupied }) != core::follow_up::send;
		const auto other     = QStringLiteral("%1Return").arg(QKeySequence{ Qt::ControlModifier }.toString(QKeySequence::NativeText));
		const auto words     = !following ? tr("Send")
			: FollowUpSteer               ? tr("Steer (Return) · Queue (%1)").arg(other)
										  : tr("Queue (Return) · Steer (%1)").arg(other);
		SendWords            = words;
		present_send();
	}

	void agent_tab_view::present_send()
	{
		if (Field == nullptr || Ask == nullptr) {
			return;
		}
		// RFC-BPR-0130 stage 2. The one Send and Stop rule of every chat:
		// Send is Stop while a turn runs and nothing typed could follow it;
		// words that would follow it make Send Queue or Steer, with Stop
		// beside. [[BPR-2000]], RFC-BPR-0101: Send wears the agent's accent,
		// Stop the ordinary roles (the composer draws both).
		const auto working  = State == agent_tab_state::working;
		const auto follows  = FollowUp && core::decide_follow_up({ .TurnShown = working, .QueueHolds = QueueOccupied }) != core::follow_up::send;
		const auto controls = core::decide_chat_send({ .Running = working, .FollowsUp = follows, .Typed = !Composer->toPlainText().trimmed().isEmpty(), .SteerFirst = FollowUpSteer });
		const auto loading  = Ask->property("conversationLoading").toBool();
		Field->present(controls);
		switch (controls.Send) {
		case core::chat_send_face::stop:
			Ask->setToolTip(tr("Stop the agent"));
			Ask->setAccessibleDescription({ });
			Ask->setEnabled(Run.Stoppable);
			break;
		case core::chat_send_face::queue:
		case core::chat_send_face::steer:
			Ask->setToolTip(SendWords);
			Ask->setAccessibleDescription({ });
			Ask->setEnabled(!loading);
			break;
		case core::chat_send_face::send: {
			// [[BPR-1817]]. A Send that cannot be pressed says why.
			const auto blocked = send_blocked();
			Ask->setToolTip(blocked == core::agent_send_refusal::none ? send_tip() : send_refusal_words(blocked, agent_name()));
			Ask->setAccessibleDescription(blocked == core::agent_send_refusal::none ? QString{ } : Ask->toolTip());
			Ask->setEnabled(chat_sendable() && !loading);
			break;
		}
		}
		Field->stop_button()->setToolTip(tr("Stop the agent. Queued messages wait, paused."));
		Field->stop_button()->setEnabled(Run.Stoppable);
	}

	auto agent_tab_view::send_released(const QString& aText) -> release_outcome
	{
		if (!alive()) {
			return release_outcome::refused;
		}
		auto* const composer = Composer;
		const auto  draft    = composer->toPlainText();
		composer->setPlainText(aText);
		KeepingDraft = !draft.trimmed().isEmpty();
		Releasing    = true;
		Released     = release_outcome::refused;
		ask();
		Releasing = false;
		if (KeepingDraft) {
			composer->setPlainText(draft);
		}
		KeepingDraft = false;
		return Released;
	}

	void agent_tab_view::present_queue_rows(std::vector<queue_row> aRows, const QString& aState, const bool aPaused)
	{
		// AC10: a released message whose turn does not show yet holds the
		// session too.
		QueueOccupied = !aRows.empty();
		refresh_send_label();
		if (QueueList == nullptr) {
			return;
		}
		const auto any = !aRows.empty();
		QueueList->present(std::move(aRows), aState, aPaused);
		if (any && QueueNote != nullptr) {
			// The panel says what waits; the line above it would repeat it.
			QueueNote->hide();
		}
	}

	void agent_tab_view::set_queue_dispatch(queue_dispatch aDispatch)
	{
		if (QueueList != nullptr) {
			QueueList->set_dispatch(std::move(aDispatch));
		}
	}

	void agent_tab_view::drop_queued(const std::uint64_t aId, const int aAt)
	{
		if (QueueList != nullptr) {
			QueueList->land(aId, aAt);
		}
	}

	void agent_tab_view::present_queue(const QStringList& aWaiting, const QString& aState)
	{
		if (QueueNote == nullptr) {
			return;
		}
		QueueNote->setText(aWaiting.isEmpty() ? QString{ } : tr("Queued (%1): %2").arg(aState, aWaiting.join(QStringLiteral(", "))));
		QueueNote->setAccessibleName(QueueNote->text());
		QueueNote->setVisible(!aWaiting.isEmpty() && (QueueList == nullptr || QueueList->isHidden()));
	}

	auto agent_tab_view::suggestions_verdict() const -> core::agent_suggestions_verdict
	{
		// No setup adopted: nothing to wait on, as before it was composed.
		const auto* const setup = SetupView != nullptr ? &SetupView->projection() : nullptr;
		return core::decide_agent_suggestions({
			.AgentOffered   = State != agent_tab_state::not_set_up,
			.SetupShowing   = State == agent_tab_state::setting_up,
			.SetupStep      = setup != nullptr ? setup->Step : core::setup_step::ready,
			.AgentCheck     = setup != nullptr ? setup->State.AgentCheck.State : core::setup_check_state::passed,
			.WorkspaceCheck = setup != nullptr ? setup->State.WorkspaceCheck.State : core::setup_check_state::passed,
			.Working        = State == agent_tab_state::working,
			.Toggled        = SuggestionsMenu->isChecked(),
		});
	}

	void agent_tab_view::present_latest_upload(const core::latest_upload_offer& aOffer)
	{
		if (aOffer == LatestUpload) {
			return;
		}
		LatestUpload = aOffer;
		refresh_suggestions();
	}

	void agent_tab_view::ask_returning(const core::returning_operation aOperation, const std::size_t aThreads)
	{
		if (!alive() || State == agent_tab_state::working || !chat_sendable()) {
			return;
		}
		auto* const composer = Composer;
		const auto  draft    = composer->toPlainText();
		composer->setPlainText(aOperation == core::returning_operation::latest_upload           ? tr("What changed since my review")
								   : aOperation == core::returning_operation::addressed_threads ? tr("Was this addressed? (%1 threads)").arg(aThreads)
																								: tr("Was this addressed?"));
		// Sent alone, as a suggestion is; what the reviewer had typed stays.
		KeepingDraft     = !draft.trimmed().isEmpty();
		SendingReturning = aOperation;
		ask();
		SendingReturning.reset();
		if (KeepingDraft) {
			composer->setPlainText(draft);
		}
		KeepingDraft = false;
	}

	auto agent_tab_view::ask_explain_file(const QString& aPath) -> QString
	{
		if (!alive() || aPath.isEmpty()) {
			return tr("Not sent.");
		}
		if (State == agent_tab_state::working) {
			return tr("Not sent. The agent is answering another question.");
		}
		auto* const composer = Composer;
		const auto  draft    = composer->toPlainText();
		composer->setPlainText(tr("Explain %1").arg(aPath));
		// Sent alone, as a suggestion is; what the reviewer had typed stays.
		KeepingDraft   = !draft.trimmed().isEmpty();
		SendingExplain = aPath;
		ask();
		SendingExplain.clear();
		if (KeepingDraft) {
			composer->setPlainText(draft);
		} else if (!send_refusal_text().isEmpty()) {
			composer->clear();
		}
		KeepingDraft = false;
		return send_refusal_text();
	}

	auto agent_tab_view::ask_check_failure(const QString& aQuestion) -> QString
	{
		if (!alive() || aQuestion.isEmpty()) {
			return tr("Not sent.");
		}
		if (State == agent_tab_state::working) {
			return tr("Not sent. The agent is answering another question.");
		}
		auto* const composer = Composer;
		const auto  draft    = composer->toPlainText();
		composer->setPlainText(aQuestion);
		// Sent alone, as a suggestion is; what the reviewer had typed stays.
		KeepingDraft = !draft.trimmed().isEmpty();
		SendingCheck = true;
		ask();
		SendingCheck = false;
		if (KeepingDraft) {
			composer->setPlainText(draft);
		} else if (!send_refusal_text().isEmpty()) {
			composer->clear();
		}
		KeepingDraft = false;
		return send_refusal_text();
	}

	auto agent_tab_view::turn_explain(const std::size_t aTurn) const -> QString { return aTurn < Turns.size() ? Turns[aTurn].Explain : QString{ }; }

	auto agent_tab_view::ask_suggest_change(const QString& aPath, const std::uint32_t aFirst, const std::uint32_t aLast) -> QString
	{
		if (!alive() || aPath.isEmpty()) {
			return tr("Not sent.");
		}
		if (State == agent_tab_state::working) {
			return tr("Not sent. The agent is answering another question.");
		}
		auto* const composer = Composer;
		const auto  draft    = composer->toPlainText();
		composer->setPlainText(aFirst == aLast ? tr("Suggest the change on line %1 of %2").arg(aLast + 1U).arg(aPath)
											   : tr("Suggest the change on lines %1–%2 of %3").arg(aFirst + 1U).arg(aLast + 1U).arg(aPath));
		// Sent alone, as a suggestion is; what the reviewer had typed stays.
		KeepingDraft   = !draft.trimmed().isEmpty();
		SendingSuggest = aPath;
		ask();
		SendingSuggest.clear();
		if (KeepingDraft) {
			composer->setPlainText(draft);
		} else if (!send_refusal_text().isEmpty()) {
			composer->clear();
		}
		KeepingDraft = false;
		return send_refusal_text();
	}

	auto agent_tab_view::ask_place_comment(const QString& aQuestion) -> QString
	{
		if (!alive() || aQuestion.isEmpty()) {
			return tr("Not sent.");
		}
		if (State == agent_tab_state::working) {
			return tr("Not sent. The agent is answering another question.");
		}
		auto* const composer = Composer;
		const auto  draft    = composer->toPlainText();
		composer->setPlainText(aQuestion);
		// Sent alone; what the reviewer had typed stays.
		KeepingDraft = !draft.trimmed().isEmpty();
		SendingPlace = true;
		ask();
		SendingPlace = false;
		if (KeepingDraft) {
			composer->setPlainText(draft);
		} else if (!send_refusal_text().isEmpty()) {
			composer->clear();
		}
		KeepingDraft = false;
		return send_refusal_text();
	}

	auto agent_tab_view::turn_suggest_change(const std::size_t aTurn) const -> QString { return aTurn < Turns.size() ? Turns[aTurn].SuggestChange : QString{ }; }

	void agent_tab_view::reveal_turn(const std::size_t aTurn)
	{
		if (aTurn >= Turns.size() || Transcript->turn_widget(aTurn) == nullptr) {
			return;
		}
		Transcript->ensureWidgetVisible(Transcript->turn_widget(aTurn), 0, 12);
	}

	void agent_tab_view::publish_explain(const std::size_t aTurn, std::optional<agent_run_status> aRunning, const QString& aEnding, const bool aAnswered, const qint64 aSeconds)
	{
		if (!ExplainObserver || aTurn >= Turns.size()) {
			return;
		}
		const auto& kept     = Turns[aTurn];
		auto        progress = explain_file_progress{ .Path = kept.Explain, .Turn = aTurn, .Running = std::move(aRunning), .Started = Started, .Seconds = aSeconds, .AnswerText = kept.AnswerText, .Ending = aEnding, .Answered = aAnswered };
		if (Run.ActivityReported) {
			progress.Activity = Run.Activity;
			if (progress.Running) {
				progress.Running->Activity          = Run.Activity;
				progress.Running->ActivityStartedMs = Run.ActivityStartedMs;
			}
		}
		progress.Answer = LineNavigate && LineResolve ? agent_markdown_with_reference_links(kept.AnswerText, LineResolve(), kept.ContextFile) : kept.AnswerText;
		ExplainObserver(progress);
	}

	auto agent_tab_view::report_markdown(const std::size_t aTurn) const -> QString
	{
		const auto& turn = Turns[aTurn];
		// References are links in the report as they are in the answer.
		return LineNavigate && LineResolve ? agent_markdown_with_reference_links(turn.AnswerText, LineResolve(), turn.ContextFile) : turn.AnswerText;
	}

	auto agent_tab_view::report_suggestions(const std::size_t aTurn) const -> std::vector<core::report_suggested_comment>
	{
		auto suggested = std::vector<core::report_suggested_comment>{ };
		for (const auto& entry : CardEntries) {
			if (entry.Turn == std::optional{ aTurn } && entry.Ordinal <= std::numeric_limits<std::uint32_t>::max()) {
				suggested.push_back({ .Path    = entry.Finding.Path,
									  .First   = entry.Finding.Lines.Begin + 1U,
									  .Last    = std::max(entry.Finding.Lines.End, entry.Finding.Lines.Begin + 1U),
									  .Comment = entry.Finding.SuggestedComment ? *entry.Finding.SuggestedComment : std::string{ } });
			}
		}
		return suggested;
	}

	void agent_tab_view::place_report_findings(const std::size_t aTurn)
	{
		if (aTurn >= Turns.size()) {
			return;
		}
		auto&      turn   = Turns[aTurn];
		const auto report = turn.ReportShown && turn.Done;
		auto       held   = std::vector<bool>{ };
		auto       tally  = std::vector<core::dressed_count>{ };
		if (report) {
			// The report as its tab reads it (`agent_report_view::present`).
			const auto text      = core::read_report_answer(report_markdown(aTurn).toStdString()).Report;
			const auto dressed   = core::dress_report(text, turn.ReportTitleText.toStdString());
			const auto suggested = report_suggestions(aTurn);
			held                 = core::report_held_cards(core::report_findings(dressed, suggested), suggested.size());
			tally                = dressed.Tally;
		}
		auto position = std::size_t{ 0U };
		for (auto& entry : CardEntries) {
			if (entry.Turn != std::optional{ aTurn } || entry.Ordinal > std::numeric_limits<std::uint32_t>::max()) {
				continue;
			}
			entry.Held = position < held.size() && held[position];
			++position;
			if (entry.Widget != nullptr) {
				entry.Widget->setVisible(!entry.Held);
			}
		}
		show_turn_cards(turn);
		turn.ReportTally = tally;
		if (turn.Tally != nullptr) {
			turn.Tally->set_counts(tally);
		}
		if (turn.ReportCard != nullptr && turn.ReportCard->layout() != nullptr) {
			turn.ReportCard->layout()->setContentsMargins(0, tally.empty() ? report_row_gap : report_summary_gap, 0, 0);
		}
		refresh_draft_all(aTurn);
	}

	auto agent_tab_view::turn_report_tally(const std::size_t aTurn) const -> report_tally_view* { return aTurn < Turns.size() ? Turns[aTurn].Tally.data() : nullptr; }

	auto agent_tab_view::finding_card_held(const std::size_t aCard) const -> bool { return aCard < CardEntries.size() && CardEntries[aCard].Held; }

	void agent_tab_view::keep_report_in_view(const std::uint64_t aSerial)
	{
		const auto at     = turn_of(aSerial);
		auto*      scroll = qobject_cast<QScrollArea*>(Viewport != nullptr ? Viewport->parentWidget() : nullptr);
		if (!at || scroll == nullptr || scroll->widget() == nullptr) {
			return;
		}
		auto* const card  = Turns[*at].ReportCard.data();
		auto* const stick = stick_to_bottom::of(*scroll);
		if (card == nullptr || card->isHidden() || !Turns[*at].ReportShown || stick == nullptr || !stick->pinned()) {
			return;
		}
		// Laid out now, inner first, so the range is the ended turn's.
		if (auto* const layout = scroll->widget()->layout(); layout != nullptr) {
			layout->activate();
		}
		QEvent request{ QEvent::LayoutRequest };
		QCoreApplication::sendEvent(scroll, &request);
		// Followed to the end, the conversation can stand past the report's
		// summary and attachment; it comes back to show them, with a little
		// of what is above. The attachment opens the report, so where the
		// conversation is too short for both it is the one kept whole.
		auto* const bar  = scroll->verticalScrollBar();
		auto* const open = Turns[*at].ReportOpen.data();
		auto        top  = std::max(0, card->mapTo(scroll->widget(), QPoint{ }).y() - 12);
		if (open != nullptr) {
			const auto attachmentTop = open->mapTo(scroll->widget(), QPoint{ }).y();
			const auto paddedEnd     = attachmentTop + open->height() + 12;
			// The bottom padding can concede space when the viewport is short.
			top = std::min(attachmentTop, std::max(top, paddedEnd - scroll->viewport()->height()));
		}
		if (bar->value() > top) {
			bar->setValue(top);
		}
	}

	void agent_tab_view::open_report(const std::size_t aTurn, const std::uint32_t aHeading)
	{
		if (aTurn >= Turns.size() || !ReportDispatch) {
			return;
		}
		const auto& turn  = Turns[aTurn];
		const auto  shown = report_markdown(aTurn);
		// [[BPR-2219]]. The comments the agent suggested for this turn's
		// findings, by place: the report's findings draft from them.
		// [[BPR-2231]]: every card of the turn, so a report finding at a
		// card's place is that card and shares its one state.
		auto       suggested = report_suggestions(aTurn);
		auto       cards     = std::vector<agent_report_card>{ };
		const auto block     = core::digest_agent_findings(turn.FindingsBlock);
		for (const auto& entry : CardEntries) {
			if (entry.Turn == std::optional{ aTurn } && entry.Ordinal <= std::numeric_limits<std::uint32_t>::max()) {
				cards.push_back({ .Session = entry.Session, .Ordinal = entry.Ordinal, .Finding = entry.Finding, .Key = { .Findings = block, .Ordinal = static_cast<std::uint32_t>(entry.Ordinal) } });
			}
		}
		// [[BPR-2184]] (review N5): keyed by the turn's stable identity, its
		// byline handed over as data.
		ReportDispatch(agent_report_document{
			.Turn     = turn.Serial,
			.Title    = turn.ReportTitleText,
			.Markdown = shown,
			// [[BPR-2219]]. A turn sent under a name (a review prompt, whose
			// question is its whole body) is said by that name.
			.Question  = turn.Name.isEmpty() ? turn.Question : turn.Name,
			.Byline    = { .Ending = turn.Ending, .When = relative_time(turn.AnsweredAt.isValid() ? turn.AnsweredAt : turn.AskedAt), .Head = read_revision() },
			.Suggested = std::move(suggested),
			.Cards     = std::move(cards),
			.Answer    = turn.AnswerText.trimmed(),
			.Heading   = aHeading,
		});
	}

	void agent_tab_view::mark_open_report(const std::optional<std::uint64_t> aTurn)
	{
		OpenReport = aTurn;
		for (const auto& each : Turns) {
			if (auto* const row = static_cast<report_attachment_row*>(each.ReportOpen.data()); row != nullptr) {
				row->set_selected(aTurn == each.Serial);
			}
		}
	}

	auto agent_tab_view::turn_of(const std::uint64_t aTurn) const -> std::optional<std::size_t>
	{
		const auto found = std::ranges::find(Turns, aTurn, &turn::Serial);
		return found == Turns.end() ? std::nullopt : std::optional{ static_cast<std::size_t>(std::distance(Turns.begin(), found)) };
	}

	auto agent_tab_view::turn_report_card(const std::size_t aTurn) const -> QWidget* { return aTurn < Turns.size() ? Turns[aTurn].ReportCard.data() : nullptr; }

	auto agent_tab_view::turn_claim(const std::size_t aTurn) const -> QLabel* { return aTurn < Turns.size() ? Turns[aTurn].Claim.data() : nullptr; }

	auto agent_tab_view::turn_verdict(const std::size_t aTurn) const -> QLabel* { return aTurn < Turns.size() ? Turns[aTurn].Verdict.data() : nullptr; }

	auto agent_tab_view::turn_ask_more_button(const std::size_t aTurn) const -> QPushButton* { return aTurn < Turns.size() ? Turns[aTurn].AskMore.data() : nullptr; }

	auto agent_tab_view::turn_returning(const std::size_t aTurn) const -> std::optional<core::returning_operation> { return aTurn < Turns.size() ? Turns[aTurn].Returning : std::nullopt; }

	void agent_tab_view::set_suggestions_shown(const bool aShown)
	{
		// The host's choice is not a new one: it is not said back.
		const auto quiet = QSignalBlocker{ SuggestionsMenu };
		SuggestionsMenu->setChecked(aShown);
		SuggestionsMenu->setToolTip(aShown ? tr("Hide the suggested prompts") : tr("Show the suggested prompts"));
		refresh_suggestions();
	}

	void agent_tab_view::set_suggestions_observer(std::function<void(bool)> aObserver) { SuggestionsObserver = std::move(aObserver); }

	auto agent_tab_view::suggestions_shown() const -> bool { return SuggestionsMenu->isChecked(); }

	void agent_tab_view::update_turn()
	{
		if (Turns.empty() || Turns.back().Done) {
			return;
		}
		auto& current = Turns.back();
		// RFC-BPR-0130 stage 5. The running turn as the core folds what its
		// run is seen doing now. (Whether a turn began or ended is the fold
		// `progress` keeps.)
		const auto live = core::reduce_agent_live_turn(Live, observe_run()).Turn;
		// [[BPR-2153]]. The running turn's steered messages, as its run's
		// turn events said them, and how each ended.
		if (live.Phase != core::agent_live_phase::idle && current.Steered != live.Steered) {
			current.Steered = live.Steered;
			present_transcript();
		}
		const auto agent   = Run.Agent;
		const auto seconds = Started.isValid() ? Started.elapsed() / 1000 : 0;
		const auto written = QString::fromStdString(live.Answer);
		if (live.Phase != core::agent_live_phase::idle) {
			set_answer(current, written);
			// [[BPR-1941]]. The words the tour chats' running turns say too.
			auto status  = agent_run_status{ };
			status.Agent = agent;
			switch (live.Stage) {
			case core::agent_live_stage::preparing: status.Stage = agent_run_stage::preparing; break;
			case core::agent_live_stage::checking:  status.Stage = agent_run_stage::checking; break;
			case core::agent_live_stage::thinking:  status.Stage = agent_run_stage::thinking; break;
			case core::agent_live_stage::writing:   status.Stage = agent_run_stage::writing; break;
			}
			if (live.Phase == core::agent_live_phase::running) {
				status.Latest    = QString::fromStdString(live.Latest);
				status.FilesOnly = live.FilesOnly;
				// [[BPR-2252]]. What the turn has cost so far, once the agent
				// said.
				status.Cost = live.Cost;
				// [[BPR-2005]]. What the runtime says it is doing, when it says.
				status.Activity          = live.Activity;
				status.ActivityStartedMs = live.ActivityStartedMs;
			}
			Transcript->present_live(status, Started);
			if (RunObserver) {
				RunObserver(status, Started);
			}
			if (!current.Explain.isEmpty()) {
				publish_explain(Turns.size() - 1U, status, { }, false, seconds);
			}
			return;
		}
		// The request ended: say what came of it.
		current.Done = true;
		if (const auto& moved = Run.Move; moved && current.MoveNotice != nullptr) {
			current.MoveNotice->setText(move_notice_words(*moved));
			current.MoveNotice->setToolTip(tr("This conversation's workspace moved from %1 to %2 before this question; the agent was told.")
											   .arg(QString::fromUtf8(core::canonical_hex(moved->From).view()), QString::fromUtf8(core::canonical_hex(moved->To).view())));
			current.MoveNotice->show();
			// The turn told the agent; the opened conversation's line is said.
			ConversationMoved->hide();
		}
		const auto findings   = (FindingsShown ? FindingsShown->Findings.size() : 0U);
		const auto succeeded  = Run.Outcome == application::agent_run_outcome::success;
		current.Outcome       = application::turn_outcome(Run.Outcome.value_or(application::agent_run_outcome::failed_to_start));
		const auto stopReason = Run.StopReason;
		// [[BPR-2005]]. The block folds under the answer.
		current.Ran           = core::chat_activity{ .Activity = Run.Activity, .Seconds = seconds };
		const auto kept       = Run.Kept.trimmed();
		const auto unfinished = Run.Failure == application::agent_protocol_failure::helpers_unfinished;
		// RFC-BPR-0130 stage 5. What the answer is made of is the core's.
		auto facts              = core::agent_live_end_facts{ };
		facts.Outcome           = current.Outcome;
		facts.Written           = written.toStdString();
		facts.Kept              = kept.toStdString();
		facts.HelpersUnfinished = unfinished;
		facts.FailedWrites      = Run.FailedWrites;
		const auto end          = core::decide_agent_live_end(facts);
		if (end == core::agent_live_end::writes_failed) {
			// [[BPR-2305]]. Every file change failed: the turn says so with
			// the paths, never as a normal answer that implies it wrote them.
			auto paths = QStringList{ };
			for (const auto& path : Run.FailedWrites) {
				paths << QStringLiteral("“%1”").arg(QString::fromStdString(path));
			}
			const auto more   = Run.FailedWriteCount > static_cast<std::uint32_t>(paths.size()) ? tr(" and %1 more").arg(Run.FailedWriteCount - static_cast<std::uint32_t>(paths.size())) : QString{ };
			const auto ending = tr("%1 changed files, but every change failed, so nothing was written: %2%3.").arg(agent_short_name(agent), paths.join(QStringLiteral(", ")), more);
			set_answer(current, (written.isEmpty() ? QString{ } : written + QStringLiteral("\n\n")) + QStringLiteral("*") + ending + QStringLiteral("*"));
		} else if (end == core::agent_live_end::answered || end == core::agent_live_end::answered_silently) {
			set_answer(current, end == core::agent_live_end::answered_silently ? tr("%1 finished without writing an answer.").arg(agent) : written);
		} else if (end == core::agent_live_end::kept_on_helpers || end == core::agent_live_end::kept_on_stop) {
			// [[BPR-2004]], RFC-BPR-0103. Stopped, or the runtime ended under
			// its helpers: what arrived is kept, and the ending is said
			// under it, never as an answer that promises more.
			auto names = QStringList{ };
			for (const auto& name : Run.UnfinishedHelpers) {
				names << (name.empty() ? tr("a helper") : QStringLiteral("“%1”").arg(QString::fromStdString(name)));
			}
			const auto ending = end == core::agent_live_end::kept_on_helpers ? (names.size() == 1 ? tr("%1 stopped before its remaining helper finished").arg(agent_short_name(agent)) : tr("%1 stopped before its %2 remaining helpers finished").arg(agent_short_name(agent)).arg(names.size())) + (names.isEmpty() ? QString{ } : QStringLiteral(": ") + names.join(QStringLiteral(", "))) + QStringLiteral(". ") + tr("What arrived is kept.")
																			 : tr("Stopped. What arrived is kept.");
			set_answer(current, (kept.isEmpty() ? QString{ } : kept + QStringLiteral("\n\n")) + QStringLiteral("*") + ending + QStringLiteral("*"));
		} else {
			// [[BPR-1817]]. A run that ended without an answer is an error
			// entry in the thread: what happened in words, then the tail of
			// what the agent wrote to its error stream.
			const auto separateLogin = Run.LaunchFailure == core::launch_failure::not_signed_in && Run.Profile && FixIntents.SignInCommand
				&& !FixIntents.SignInCommand(*Run.Profile).isEmpty();
			auto answer = separateLogin ? tr("Antigravity needs a separate sign-in for this BetterPullReview profile.") : stopReason.isEmpty() ? run_failure_words(Run.Outcome.value_or(application::agent_run_outcome::failed_to_start), agent)
																																			   : stopReason;
			// A question the application refused before any agent ran has
			// only the refusal for output: it is said once, above, and not
			// again as what the agent wrote, in a code block that pans.
			if (auto said = Run.Output.trimmed(); !separateLogin && !said.isEmpty() && said != answer.trimmed() && Run.Outcome != application::agent_run_outcome::cancelled) {
				// The last lines, which say why; the log keeps all of it.
				auto lines = said.split(QLatin1Char{ '\n' });
				if (lines.size() > 12) {
					lines = lines.mid(lines.size() - 12);
				}
				said = lines.join(QLatin1Char{ '\n' }).right(1200);
				said.replace(QStringLiteral("~~~~"), QStringLiteral("~ ~ ~ ~"));
				// [[BPR-2467]]. Its box wraps, so the line it ended at (an
				// init frame's working folder) reads whole at the card's width.
				answer += QStringLiteral("\n\n") + tr("It wrote:") + QStringLiteral("\n\n~~~~text wrap\n") + said + QStringLiteral("\n~~~~");
			}
			set_answer(current, answer);
		}
		// [[BPR-2227]]. The answer may have arrived whole while the turn was
		// still working, so set_answer had nothing new to show: its blocks
		// are dressed and its note said now that the turn has ended.
		if (auto* const reader = reader_of(current)) {
			reader->redress_code_blocks();
		}
		show_feature_note(current);
		auto ran = agent;
		if (const auto reported = Run.ReportedModel; succeeded && !reported.isEmpty()) {
			ran = tr("%1 (%2)").arg(agent, agent_model_display_name(reported));
			if (const auto profile = Run.Profile) {
				RunSettingsSource->report_model(profile->value(), reported);
			}
		}
		// [[BPR-1999]], RFC-BPR-0101. The turn's cost after its duration, in
		// dollars and cents: "Claude answered in 1:12 · $0.41". None when the
		// agent reported none. [[BPR-2038]], owner look on AC08: "one line
		// for both turn and session status lines at this default width".
		// The line names the agent short and counts the findings; the model
		// and what the agent could see are in its tooltip.
		const auto cost      = Run.TurnCost;
		const auto spent     = cost ? QString::fromStdString(core::agent_cost_words(*cost)) : QString{ };
		const auto delivered = succeeded && findings > 0U && FindingsPresented != FindingsAtTurn;
		auto       parts     = QStringList{ agent_turn_ending_words(agent, succeeded, seconds) };
		auto       tip       = QStringList{ succeeded ? agent_run_answered_words(ran, seconds) : parts.front() };
		if (cost) {
			parts << spent;
			tip << spent;
		}
		if (delivered) {
			parts << (findings == 1U ? tr("1 finding") : tr("%1 findings").arg(findings));
		}
		// RFC-BPR-0130 stage 3. The one ending line of every chat.
		auto said         = core::chat_ending{ };
		said.Agent        = agent.toStdString();
		said.Outcome      = succeeded ? core::agent_turn_outcome::answered : core::agent_turn_outcome::stopped;
		said.Seconds      = seconds;
		said.Cost         = cost;
		said.Findings     = delivered ? findings : 0U;
		const auto footer = QString::fromStdString(core::chat_ending_words(said));
		auto       detail = tip.join(QStringLiteral(" · ")) + QLatin1Char{ '.' };
		if (succeeded && Run.FilesOnly) {
			detail += QLatin1Char{ ' ' } + tr("It saw only this pull request's files.");
		}
		if (delivered) {
			detail += QLatin1Char{ ' ' } + (findings == 1U ? tr("1 finding, above.") : tr("%1 findings, above.").arg(findings));
		}
		// The session's total: the conversation's own, when kept with it,
		// else this thread's turns added up.
		if (const auto total = Run.SessionCost) {
			present_session_cost(total);
		} else if (cost) {
			present_session_cost(SessionTotal.value_or(0U) + *cost);
		}
		current.Line    = footer;
		current.LineTip = detail;
		current.Ending  = parts.front();
		// RFC-BPR-0134 ([[BPR-2485]]). A run Try this fix asked again that
		// answered offers to keep the fix; a failed run of an added agent
		// whose cause is its launch offers what the core has.
		if (const auto profile = Run.Profile; profile && core::is_agent_entry_profile(*profile)) {
			const auto launched = Run.Outcome == application::agent_run_outcome::failed_to_start || Run.Outcome == application::agent_run_outcome::nonzero_exit || Run.LaunchFailure.has_value();
			if (succeeded && current.Tried) {
				current.FixAgent = profile;
				current.Fix      = turn::fix_stage::worked;
			} else if (!succeeded && launched && Run.Outcome != application::agent_run_outcome::cancelled) {
				current.FixAgent = profile;
				current.Facts    = Run.LaunchFacts;
				current.Remedies = Run.LaunchFailure && FixIntents.Remedies ? FixIntents.Remedies(*profile, *Run.LaunchFailure) : std::vector<core::launch_remedy>{ };
				current.Fix      = turn::fix_stage::offered;
			}
			show_fix(current);
		}
		// [[BPR-2051]]. The window's footer says how it ended, for a moment,
		// after where it started: "answered in 1:12 · $0.41 · 2 findings".
		// RFC-BPR-0126: a settled turn may release the next queued input.
		if (AvailabilityObserver) {
			QMetaObject::invokeMethod(this, [this] { if (AvailabilityObserver) { AvailabilityObserver(true); } }, Qt::QueuedConnection);
		}
		if (EndedObserver) {
			auto ending    = parts;
			ending.front() = succeeded ? tr("answered in %1").arg(agent_elapsed_words(seconds)) : tr("stopped after %1").arg(agent_elapsed_words(seconds));
			EndedObserver(ending.join(QStringLiteral(" · ")));
		}
		EndedTurns.push_back({ .Question = current.Question, .Ending = succeeded ? QString{ } : current.AnswerText, .Footer = footer, .Activity = Run.Activity, .Seconds = seconds });
		if (EndedTurns.size() > 32U) {
			EndedTurns.erase(EndedTurns.begin());
		}
		current.AnsweredAt = QDateTime::currentDateTime();
		settle_reply_footer(current);
		if (succeeded && FindingsPresented != FindingsAtTurn) {
			claim_findings(Turns.size() - 1U);
		} else {
			// A report that came whole while the turn ran, with no finding
			// card: nothing shows the answer again at the end, so its
			// summary is counted here, now that the turn has ended.
			place_report_findings(Turns.size() - 1U);
		}
		// [[BPR-2331]]. Once the end's own growth is laid out.
		QTimer::singleShot(0, this, [this, serial = current.Serial] { keep_report_in_view(serial); });
		refresh_history();
		if (!current.Explain.isEmpty()) {
			publish_explain(Turns.size() - 1U, std::nullopt, footer, succeeded, seconds);
		}
		// RFC-BPR-0118. The window offers the answer to the core.
		if (!current.SuggestChange.isEmpty() && SuggestObserver) {
			SuggestObserver(suggest_change_turn{ .Turn = Turns.size() - 1U, .Ended = true, .Answered = succeeded, .AnswerText = current.AnswerText, .Ending = footer });
		}
		if (current.PlaceComment && PlaceObserver) {
			PlaceObserver(suggest_change_turn{ .Turn = Turns.size() - 1U, .Ended = true, .Answered = succeeded, .AnswerText = current.AnswerText, .Ending = footer });
		}
		if (ThreadObserver) {
			ThreadObserver(thread_turns());
		}
	}

	void agent_tab_view::settle_reply_footer(turn& aTurn)
	{
		if (aTurn.AnsweredTime != nullptr) {
			show_time(*aTurn.AnsweredTime, aTurn.AnsweredAt);
		}
		present_turn_actions();
	}

	void agent_tab_view::present_turn_actions()
	{
		// [[BPR-1876]]. Where the setup's two checks stand now; none without
		// a setup, so no cause is ever taken as cleared.
		const auto* const setup      = SetupView != nullptr ? &SetupView->projection() : nullptr;
		const auto        checkState = [setup](const core::agent_turn_cause aCause) -> std::optional<core::setup_check_state> {
			if (setup == nullptr) {
				return std::nullopt;
			}
			switch (aCause) {
			case core::agent_turn_cause::none:            return std::nullopt;
			case core::agent_turn_cause::agent_check:     return setup->State.AgentCheck.State;
			case core::agent_turn_cause::workspace_check: return setup->State.WorkspaceCheck.State;
			}
			return std::nullopt;
		};
		// A pass counts as made since the turn ended only once its check was
		// seen not passed after it: a pass from before the failure says
		// nothing about it.
		for (auto& kept : Turns) {
			if (const auto check = checkState(core::agent_turn_cause_of(kept.Outcome)); kept.Done && check && *check != core::setup_check_state::passed) {
				kept.CauseRechecked = true;
			}
		}
		// [[BPR-1847]], owner 2026-11-03: "Agent wizard errors shouldn't get
		// the save as note and draft comment treatment." The core decides
		// from how each turn ended (`core::project_agent_thread`); the
		// transcript draws its card, Copy, recovery and Delete, and the tab
		// its own parts of it.
		present_transcript();
		const auto& shown = Transcript->shown().Turns;
		for (auto index = std::size_t{ 0U }; index < Turns.size() && index < shown.size(); ++index) {
			auto& kept = Turns[index];
			if (!kept.Done) {
				continue;
			}
			const auto& actions = shown[index].Actions;
			const auto  latest  = index + 1U == Turns.size();
			if (kept.FixedNote != nullptr) {
				if (actions.FixedSince) {
					const auto [glyph, colour] = setup_check_mark(core::setup_check_state::passed, palette());
					const auto what            = core::agent_turn_cause_of(kept.Outcome) == core::agent_turn_cause::workspace_check ? tr("Fixed since: the workspace check passed.") : tr("Fixed since: %1 passed its check.").arg(agent_name().toHtmlEscaped());
					const auto next            = actions.Recovery == core::agent_turn_recovery::resend ? QStringLiteral(" ") + tr("Resend to try it now.") : QString{ };
					kept.FixedNote->setText(QStringLiteral("<span style=\"color:%1\">%2</span>&nbsp; <b>%3</b>%4").arg(colour.name(), glyph, what, next.toHtmlEscaped()));
				}
				kept.FixedNote->setVisible(actions.FixedSince);
			}
			// RFC-BPR-0127. One keep action: Keep local where the host found
			// no thread or line to take a draft (or none was decided).
			kept.KeepOffered = actions.Keep;
			present_keep(kept);
			if (kept.AskMore != nullptr) {
				kept.AskMore->setVisible((kept.Returning.has_value() || !kept.Explain.isEmpty() || !kept.SuggestChange.isEmpty() || kept.Check) && actions.Keep);
			}
			kept.RecoveryKind = actions.Recovery;
			if (latest && LatestFixedSince != actions.FixedSince) {
				LatestFixedSince = actions.FixedSince;
				present_banner();
			}
		}
		if (Turns.empty() && LatestFixedSince) {
			LatestFixedSince = false;
			present_banner();
		}
	}

	void agent_tab_view::recover(const turn& aTurn)
	{
		if (!alive() || State == agent_tab_state::working) {
			return;
		}
		switch (aTurn.RecoveryKind) {
		case core::agent_turn_recovery::none: return;
		case core::agent_turn_recovery::resend:
			resend(aTurn);
			return;
		case core::agent_turn_recovery::agent_settings:
			if (Setup) {
				Setup();
			}
			return;
		}
	}

	void agent_tab_view::resend(const turn& aTurn)
	{
		if (aTurn.Review) {
			start_review();
		} else if (chat_sendable()) {
			// The question as it was asked, not a suggestion looked up by
			// its words: a typed question is offered by no list. What the
			// reviewer is typing is put back after it.
			auto* const composer = Composer;
			const auto  draft    = composer->toPlainText();
			const auto  kept     = !draft.trimmed().isEmpty();
			composer->setPlainText(aTurn.Question);
			KeepingDraft = kept;
			ask();
			KeepingDraft = false;
			if (kept) {
				composer->setPlainText(draft);
				auto cursor = composer->textCursor();
				cursor.movePosition(QTextCursor::End);
				composer->setTextCursor(cursor);
			}
		}
	}

	void agent_tab_view::delete_turn(const std::size_t aTurn)
	{
		if (!alive() || aTurn >= Turns.size() || State == agent_tab_state::working || !Turns[aTurn].Done || Turns[aTurn].Outcome == core::agent_turn_outcome::answered) {
			return;
		}
		const auto latest = aTurn + 1U == Turns.size();
		Turns.erase(Turns.begin() + static_cast<std::ptrdiff_t>(aTurn));
		// The cards under later turns follow them down one place, so each
		// turn still holds its own.
		std::erase_if(CardEntries, [aTurn](const card_entry& aEntry) { return aEntry.Turn == std::optional{ aTurn }; });
		for (auto& entry : CardEntries) {
			if (entry.Turn && *entry.Turn > aTurn) {
				--*entry.Turn;
			}
		}
		// Its widgets leave the transcript; every other turn keeps its own.
		present_transcript();
		// The stopped run was this message's: nothing is left to say it.
		if (latest && State == agent_tab_state::stopped) {
			StoppedDismissed = true;
		}
		refresh();
		if (ThreadObserver) {
			ThreadObserver(thread_turns());
		}
	}

	void agent_tab_view::refresh_times()
	{
		for (const auto& kept : Turns) {
			if (kept.AskedTime != nullptr) {
				show_time(*kept.AskedTime, kept.AskedAt);
			}
			if (kept.AnsweredTime != nullptr && kept.Done) {
				show_time(*kept.AnsweredTime, kept.AnsweredAt);
			}
		}
	}

	auto agent_tab_view::turn_copy_button(const std::size_t aTurn) const -> QToolButton* { return aTurn < Turns.size() ? Transcript->copy_reply(aTurn) : nullptr; }

	auto agent_tab_view::turn_time(const std::size_t aTurn) const -> QLabel* { return aTurn < Turns.size() ? Turns[aTurn].AnsweredTime.data() : nullptr; }

	void agent_tab_view::set_session_title(const QString& aTitle)
	{
		DefaultSessionTitle = aTitle;
		show_session_title();
	}

	void agent_tab_view::show_session_title()
	{
		// [[BPR-2377]]. The open session's own name, when it has one; core
		// decides what the row then says and which tools it holds.
		const auto entry = std::ranges::find(NativeHistoryView.Entries, NativeHistoryView.Selected, &application::native_agent_history_entry::Id);
		const auto open  = entry != NativeHistoryView.Entries.end() && !NativeHistoryView.Selected.empty();
		Header->present(core::plan_chat_header({
			.Kind         = core::chat_kind::agent_tab,
			.Subject      = (DefaultSessionTitle.isEmpty() ? tr("Agent") : DefaultSessionTitle).toStdString(),
			.Place        = { },
			.CanShow      = false,
			.About        = { },
			.SessionName  = open ? entry->Name : std::string{ },
			.RevisionRead = open && entry->Binding.HeadOid != decltype(entry->Binding.HeadOid){ } ? std::string{ core::canonical_hex(entry->Binding.HeadOid).view() } : std::string{ },
			.Cost         = std::nullopt,
			.Expansion    = Expansion,
		}));
	}

	void agent_tab_view::set_expansion(const core::chat_expansion_offer aOffer)
	{
		if (Expansion != aOffer) {
			Expansion = aOffer;
			show_session_title();
		}
	}

	auto agent_tab_view::read_revision() const -> QString
	{
		// The head the session reads, as every chat writes a revision.
		auto head = chat_head_text().trimmed();
		if (head.contains(QLatin1Char{ ':' })) {
			head = head.section(QLatin1Char{ ':' }, -1).trimmed();
		}
		return head == QStringLiteral("—") ? QString{ } : QString::fromStdString(core::chat_revision_words(head.toStdString()));
	}

	auto agent_tab_view::chat_text() const -> QString
	{
		auto lines = QStringList{ tr("## Agent chat: %1").arg(DefaultSessionTitle.isEmpty() ? tr("Agent") : DefaultSessionTitle), QString{ } };
		for (const auto& kept : Turns) {
			lines << tr("**You:** %1").arg(kept.Question) << QString{ };
			if (!kept.Done) {
				continue;
			}
			// How it ended, as its footer says it: who answered and in how
			// long, or why there was no answer.
			if (const auto ending = kept.Line.trimmed(); !ending.isEmpty()) {
				lines << QStringLiteral("**%1**").arg(ending) << QString{ };
			}
			if (!kept.AnswerText.trimmed().isEmpty()) {
				lines << kept.AnswerText << QString{ };
			}
		}
		return lines.join(QLatin1Char('\n'));
	}

	void agent_tab_view::copy_chat() const
	{
		if (auto* const clipboard = QGuiApplication::clipboard(); clipboard != nullptr) {
			clipboard->setText(chat_text());
		}
	}

	void agent_tab_view::set_session_edit_dispatch(session_edit_dispatch aDispatch)
	{
		SessionEditDispatch = std::move(aDispatch);
	}

	void agent_tab_view::present_session_edit(const QString& aStatus)
	{
		HistoryItems->present_status(aStatus);
	}

	void agent_tab_view::dress_answer(markdown_body_view& aAnswer) const
	{
		if (CodeFont) {
			aAnswer.set_code_font(*CodeFont, 4.0 * QFontMetricsF{ *CodeFont }.horizontalAdvance(QLatin1Char{ ' ' }));
		}
		if (CodeTheme) {
			aAnswer.set_code_theme(*CodeTheme);
		}
		aAnswer.set_inline_code_selector(InlineCodeFile.toStdString());
		if (CodeDispatch) {
			aAnswer.set_code_syntax_dispatch(CodeDispatch);
		}
	}

	void agent_tab_view::set_code_syntax_dispatch(std::function<void(std::vector<application::markdown_code_syntax_request>)> aDispatch)
	{
		CodeDispatch = std::move(aDispatch);
		for (const auto& kept : Turns) {
			if (auto* const reader = reader_of(kept); reader != nullptr) {
				reader->set_code_syntax_dispatch(CodeDispatch);
				reader->request_code_syntax();
			}
		}
	}

	void agent_tab_view::apply_code_syntax(const application::markdown_code_syntax_publication& aSpans)
	{
		for (const auto& kept : Turns) {
			if (auto* const reader = reader_of(kept); reader != nullptr) {
				reader->apply_code_syntax(aSpans);
			}
		}
	}

	void agent_tab_view::adopt_appearance(const appearance_profile& aProfile)
	{
		CodeFont  = aProfile.code_font();
		CodeTheme = markdown_code_theme{ .Colors = code_role_colors_of(aProfile.palette()), .Variant = aProfile.variant() };
		Tones     = tone_colours_of(aProfile);
		for (const auto& kept : Turns) {
			if (auto* const reader = reader_of(kept); reader != nullptr) {
				dress_answer(*reader);
			}
			show_verdict(kept);
			if (kept.Tally != nullptr) {
				kept.Tally->set_tones(tones());
			}
		}
		for (const auto& entry : CardEntries) {
			colour_card(entry);
		}
	}

	auto agent_tab_view::tones() const -> tone_colours { return Tones.value_or(builtin_tone_colours(dark(palette()))); }

	void agent_tab_view::colour_card(const card_entry& aEntry) const
	{
		// A card's widget is always its `rounded` frame (`make_card`).
		auto* const card = static_cast<rounded*>(aEntry.Widget.data());
		if (card == nullptr) {
			return;
		}
		const auto colours = tones();
		const auto quiet   = palette().color(QPalette::Active, QPalette::PlaceholderText);
		const auto tone    = tone_colour(core::report_tone_of(aEntry.Finding.Severity), colours);
		card->Edge         = tone.value_or(quiet);
		card->update();
		const auto paint = [](QLabel* aLabel, const std::optional<QColor>& aColour) {
			if (aLabel == nullptr) {
				return;
			}
			if (aColour) {
				auto coloured = aLabel->palette();
				coloured.setColor(QPalette::WindowText, *aColour);
				aLabel->setForegroundRole(QPalette::WindowText);
				aLabel->setPalette(coloured);
			} else {
				aLabel->setForegroundRole(QPalette::PlaceholderText);
			}
		};
		paint(card->findChild<QLabel*>(QStringLiteral("agentFindingSeverity")), tone.value_or(quiet));
		if (auto* const label = card->findChild<QLabel*>(QStringLiteral("agentFindingSuggestionLabel")); label != nullptr) {
			paint(label, tone_colour(core::report_tone_of(label->property("bprToneLabel").toString().toStdString()), colours));
		}
	}

	void agent_tab_view::show_verdict(const turn& aTurn) const
	{
		if (aTurn.Verdict == nullptr) {
			return;
		}
		if (aTurn.VerdictWord.empty()) {
			aTurn.Verdict->clear();
			aTurn.Verdict->hide();
			return;
		}
		// The report page's mark: "Verdict", quiet, then the verdict filled
		// with its tone and lettered in the ground.
		const auto ground = palette().color(QPalette::Active, QPalette::Base);
		const auto quiet  = palette().color(QPalette::Active, QPalette::PlaceholderText);
		const auto words  = QString::fromStdString(aTurn.VerdictWord).toHtmlEscaped();
		const auto tone   = tone_colour(aTurn.VerdictTone, tones());
		aTurn.Verdict->setText(tone ? QStringLiteral("<span style=\"color:%1\">%2</span>&nbsp;&nbsp;<span style=\"background-color:%3;color:%4;font-weight:600\">&nbsp;%5&nbsp;</span>")
										  .arg(quiet.name(), tr("Verdict").toHtmlEscaped(), tone->name(), ground.name(), words)
									: QStringLiteral("<span style=\"color:%1\">%2</span>&nbsp;&nbsp;<b>%3</b>").arg(quiet.name(), tr("Verdict").toHtmlEscaped(), words));
		aTurn.Verdict->setAccessibleName(tr("Verdict: %1").arg(QString::fromStdString(aTurn.VerdictWord)));
		aTurn.Verdict->show();
	}

	auto agent_tab_view::turn_answer(const std::size_t aTurn) const -> QString
	{
		return aTurn < Turns.size() ? Turns[aTurn].AnswerText : QString{ };
	}

	auto agent_tab_view::turn_question(const std::size_t aTurn) const -> QString { return aTurn < Turns.size() ? Turns[aTurn].Question : QString{ }; }

	auto agent_tab_view::turn_activity(const std::size_t aTurn) const -> agent_activity_view*
	{
		return aTurn < Turns.size() ? Transcript->activity(aTurn) : nullptr;
	}

	auto agent_tab_view::turn_footer(const std::size_t aTurn) const -> QString
	{
		return aTurn < Turns.size() && Transcript->ending(aTurn) != nullptr ? Transcript->ending(aTurn)->text() : QString{ };
	}

	auto agent_tab_view::stopped_for_good() const noexcept -> bool { return Run.StoppedForGood; }

	void agent_tab_view::present_banner()
	{
		if (!alive()) {
			return;
		}
		BannerReconcile->hide();
		// Only the report of a run that stopped for a reason of its own shows
		// what the run wrote.
		auto logShown = false;
		auto docked   = false;
		auto notice   = core::chat_notice{ };
		switch (State) {
		case agent_tab_state::not_set_up:
		case agent_tab_state::setting_up: Banner->hide(); return;
		case agent_tab_state::idle:       {
			// [[BPR-2498]]. An answer from only the pull request's files,
			// because the delta was over the per-file limit, offers the fetch
			// of the full head on the question field until it is dismissed.
			if (auto full = core::plan_full_head_notice({ .Delta = Run.DeltaFailure, .State = FullHead }); full.says() && !StoppedDismissed && Finished) {
				docked = true;
				notice = std::move(full);
				break;
			}
			if (!Finished || !Turns.empty()) {
				Banner->hide();
				return;
			}
			// The tab's own report of its run, in its own words.
			const auto count = (FindingsShown ? FindingsShown->Findings.size() : 0U);
			const auto words = count > 0U                    ? (count == 1U ? tr("1 finding below. Draft a comment from it, or ask a follow-up.") : tr("%1 findings below. Draft a comment from one, or ask a follow-up.").arg(count))
				: (ChatShown && !ChatShown->Replies.empty()) ? tr("Its answer is below. Ask a follow-up in the question field.")
															 : tr("It found nothing to report. Ask a question below.");
			notice           = { .Form = core::chat_notice_form::card, .Tone = core::chat_notice_tone::ready, .Title = tr("%1 finished").arg(Run.Agent).toStdString(), .Words = words.toStdString() };
			break;
		}
		case agent_tab_state::working: {
			// Owner look v003: the turn's own quiet line says it works, and
			// Stop is the field's Send; a turn shown makes the banner needless.
			if (!Turns.empty()) {
				Banner->hide();
				return;
			}
			const auto seconds = Started.isValid() ? Started.elapsed() / 1000 : 0;
			const auto elapsed = agent_elapsed_words(seconds);
			auto       line    = Run.Phase == agent_tab_run_phase::running
				? tr("Running, %1. The answer and any findings appear here when it finishes.").arg(elapsed)
				: tr("Making the agent's workspace at the head, %1.").arg(elapsed);
			const auto latest  = Run.LatestLine;
			if (!latest.isEmpty()) {
				line += QStringLiteral("\n") + tr("Latest: %1").arg(latest.left(160));
			}
			notice = {
				.Form    = core::chat_notice_form::card,
				.Tone    = core::chat_notice_tone::callout,
				.Title   = tr("%1 is working").arg(Run.Agent).toStdString(),
				.Words   = line.toStdString(),
				.Choices = { { .Action = core::chat_notice_action::stop, .Words = tr("Stop").toStdString() } },
			};
			break;
		}
		case agent_tab_state::head_moved: {
			docked = true;
			// RFC-BPR-0130 stage 6: the pinned-revision card every chat
			// draws, in core's words. Owner, 2026-11-24, of a new session
			// that left the old transcript, title and History tick in place:
			// "you click it and it does nothing which feels broken". The
			// card's New session is History's, under core's one rule for it:
			// offered while it can be chosen, greyed with core's reason while
			// not. The host opens the empty session at the head under review
			// at once.
			HistoryItems->refresh();
			notice = core::plan_moved_head_notice({
				.Read              = read_revision().toStdString(),
				.NewSessionRefused = HistoryItems->new_session_reason().toStdString(),
				.KeepsFindings     = true,
			});
			break;
		}
		case agent_tab_state::stopped: {
			// [[BPR-1876]]. The latest turn says its cause is fixed since:
			// a banner still saying it stopped would read as how things stand.
			// [[BPR-1876]]. Nor once the stopped run's turn is deleted.
			if (LatestFixedSince || StoppedDismissed) {
				Banner->hide();
				return;
			}
			// [[BPR-1738]], [[BPR-1817]]. A stop with a reason says it and
			// what to do, in words; the log keeps the raw text. The card
			// stands on the question field, directly under the stopped turn,
			// which is the thread's last and says why: the card says the
			// reason only when no turn does, so it is not read twice a hand's
			// width apart.
			const auto reason     = Run.StopReason.isEmpty() ? run_failure_words(Run.Outcome.value_or(application::agent_run_outcome::failed_to_start), Run.Agent)
															 : Run.StopReason;
			const auto saidByTurn = !Turns.empty() && Turns.back().Done && Turns.back().Outcome != core::agent_turn_outcome::answered;
			// Owner, 2026-11-25, of the card that asks which revision to go
			// on with: "it being at the top of the transcript is weird since
			// we auto scroll to the bottom." The same holds for a run that
			// stopped: it stands on the question field, with its log bounded
			// so that the field and its choices stay in view.
			docked = true;
			// Owner, 2026-11-24: "There doesn't appear to be an option
			// anywhere to continue like it suggests". A conversation pinned
			// to another revision offers, here, exactly the ways back the
			// core decided and its reason names; each resends the message.
			if (const auto& pinned = Run.Pinned; pinned && pinned->Pinned && PinnedDispatch) {
				notice = core::plan_moved_head_notice({
					.Read            = std::string{ core::canonical_hex(pinned->PinnedHead).view() },
					.Asked           = true,
					.Reason          = saidByTurn ? std::string{ } : Run.StopReason.toStdString(),
					.ContinueOffered = pinned->ContinueOffered,
				});
				// RFC-BPR-0096, owner continue-at-latest amendment. Work in
				// the way of the move: the ways to carry it come first.
				if (const auto& move = Run.MoveRefusal; move && ReconcileDispatch && (move->RebaseOffered || move->SaveAndMoveOffered || move->AskAgentOffered)) {
					const auto observed = QString::fromUtf8(core::canonical_hex(pinned->ObservedHead).view().substr(0U, 7U));
					const auto name     = agent_short_name(Run.Agent);
					BannerRebase->setText(tr("Rebase onto %1").arg(observed));
					BannerRebase->setToolTip(tr("Replay this conversation's commits and edits onto %1; on a conflict nothing changes").arg(observed));
					BannerSave->setText(tr("Keep my changes on a branch and move"));
					BannerSave->setToolTip(tr("Keep the work on a saved branch, move to %1 and send your message").arg(observed));
					BannerAsk->setText(tr("Ask %1 to reconcile").arg(name));
					BannerAsk->setToolTip(tr("Keep the work on a saved branch, move to %1, and ask %2 to bring it over").arg(observed, name));
					for (auto* const button : { BannerRebase, BannerSave, BannerAsk }) {
						// [[BPR-2000]]. Each choice starts a run.
						wear_agent_accent(*button, palette());
					}
					BannerRebase->setVisible(move->RebaseOffered);
					BannerSave->setVisible(move->SaveAndMoveOffered);
					BannerAsk->setVisible(move->AskAgentOffered);
					BannerReconcile->show();
				}
				break;
			}
			// [[BPR-1876]], superseding [[BPR-1753]]'s Check again here: an
			// Ask that ended for a setup reason is resent too. [[BPR-2295]]. A
			// stop that would stop the same way again is not offered a Resend
			// as its fix; the reason says what would change it.
			notice = core::plan_stopped_notice({
				.Agent         = Run.Agent.toStdString(),
				.Reason        = saidByTurn ? std::string{ } : reason.toStdString(),
				.ResendOffered = !Run.StoppedForGood,
				.LogShown      = LogShown,
				.FullHead      = { .Delta = Run.DeltaFailure, .State = FullHead },
			});
			if (LogShown) {
				const auto wrote = Run.Output.isEmpty() ? tr("The agent wrote nothing.") : Run.Output;
				if (Log->toPlainText() != wrote) {
					Log->setPlainText(wrote);
				}
				logShown = true;
			}
			break;
		}
		}
		Banner->present(notice);
		if (State == agent_tab_state::head_moved) {
			BannerSecond->setEnabled(HistoryItems->new_session_action()->isEnabled());
		}
		LogBox->setVisible(logShown);
		dock_banner(docked);
		Banner->show();
		fit_log();
	}

	void agent_tab_view::choose_on_banner(const core::chat_notice_action aAction)
	{
		switch (aAction) {
		case core::chat_notice_action::continue_at:
		case core::chat_notice_action::new_session: {
			const auto choice = aAction == core::chat_notice_action::continue_at ? core::agent_continuation::continue_against_old_revision : core::agent_continuation::start_new_session;
			if (State == agent_tab_state::head_moved) {
				choose_continuation(choice);
			} else {
				choose_pinned(choice);
			}
			return;
		}
		case core::chat_notice_action::resend:
			// Owner, 2026-11-24. Resend sends the kept message again, as the
			// stopped turn's own Resend does; with no such turn it starts
			// the run the launch gesture would.
			if (!Turns.empty() && Turns.back().Done && Turns.back().RecoveryKind == core::agent_turn_recovery::resend) {
				recover(Turns.back());
			} else {
				start_review();
			}
			return;
		case core::chat_notice_action::toggle_log:
			LogShown = !LogShown;
			present_banner();
			return;
		case core::chat_notice_action::stop: stop_run(); return;
		// [[BPR-2498]]. The window reaches the clone link host, which runs
		// the fetch and says how it stands (`present_full_head`).
		case core::chat_notice_action::fetch_full_head:
			if (FullHeadIntents.Fetch) {
				FullHeadIntents.Fetch();
			}
			return;
		case core::chat_notice_action::stop_full_head_fetch:
			if (FullHeadIntents.Stop) {
				FullHeadIntents.Stop();
			}
			return;
		}
	}

	void agent_tab_view::present_full_head(const core::full_head_fetch_state aState)
	{
		if (!alive() || FullHead == aState) {
			return;
		}
		FullHead = aState;
		// A fetch that ends says so even after the card was closed.
		if (aState != core::full_head_fetch_state::none) {
			StoppedDismissed = false;
		}
		present_banner();
	}

	void agent_tab_view::fit_log()
	{
		if (Log == nullptr || LogBox->isHidden()) {
			return;
		}
		// Its lines as they wrap at the card's width, counted only as far as
		// the card shows them.
		auto        lines  = 0;
		auto* const layout = Log->document()->documentLayout();
		for (auto block = Log->document()->begin(); block.isValid() && lines < stopped_log_lines; block = block.next()) {
			static_cast<void>(layout->blockBoundingRect(block));
			lines += std::max(1, block.layout() != nullptr ? block.layout()->lineCount() : 1);
		}
		const auto height = std::clamp(lines, 1, stopped_log_lines) * Log->fontMetrics().lineSpacing() + 2;
		if (Log->height() != height || Log->minimumHeight() != height) {
			Log->setFixedHeight(height);
		}
	}

	auto agent_tab_view::revision_choice_waits() const -> bool
	{
		if (ChoosingRevision || !alive()) {
			return false;
		}
		if (State == agent_tab_state::head_moved) {
			return true;
		}
		// The card of a refused question, while it shows.
		const auto& pinned = Run.Pinned;
		return State == agent_tab_state::stopped && !LatestFixedSince && !StoppedDismissed && pinned && pinned->Pinned && PinnedDispatch;
	}

	auto agent_tab_view::revision_choice_words() const -> QString
	{
		// The card's own choices, by the words on its chips.
		if (State == agent_tab_state::head_moved) {
			return QString::fromStdString(core::chat_moved_head_wait_words(read_revision().toStdString()));
		}
		const auto& pinned = Run.Pinned;
		if (!pinned) {
			return { };
		}
		if (const auto& move = Run.MoveRefusal; move && ReconcileDispatch && (move->RebaseOffered || move->SaveAndMoveOffered || move->AskAgentOffered)) {
			return tr("Choose how to go on, on the card over the question field, first.");
		}
		return QString::fromStdString(core::chat_moved_head_wait_words(core::canonical_hex(pinned->PinnedHead).view(), pinned->ContinueOffered));
	}

	void agent_tab_view::dock_banner(const bool aDocked)
	{
		if (BannerDocked == aDocked) {
			return;
		}
		// Owner, attended review 2026-11-25, of the card that asks which
		// revision to go on with: "it being at the top of the transcript is
		// weird since we auto scroll to the bottom." A choice the next
		// question waits on stands on the question field, outside the
		// scrolled thread, so it is in view wherever the thread is scrolled.
		BannerDocked = aDocked;
		(aDocked ? BannerThread : BannerDock)->removeWidget(Banner);
		// On the field, under the session's notices and over a send's refusal.
		(aDocked ? BannerDock : BannerThread)->insertWidget(aDocked ? BannerDock->indexOf(Refusal) : 0, Banner);
	}

	auto agent_tab_view::banner_text() const -> QString { return BannerText != nullptr ? BannerText->text() : QString{ }; }

	void agent_tab_view::choose_pinned(const core::agent_continuation aChoice)
	{
		if (!alive() || State != agent_tab_state::stopped || Turns.empty() || !PinnedDispatch) {
			return;
		}
		const auto& pinned = Run.Pinned;
		if (!pinned || !pinned->Pinned
			|| (aChoice == core::agent_continuation::continue_against_old_revision ? !pinned->ContinueOffered : !pinned->NewSessionOffered)) {
			return;
		}
		const auto refused = Turns.back().Done && Turns.back().Outcome != core::agent_turn_outcome::answered;
		if (aChoice == core::agent_continuation::start_new_session) {
			// Owner, 2026-11-24, of the card before a question: "you click it
			// and it does nothing which feels broken". After a refused one
			// the press did do something, and it read as wrong: the kept
			// message was sent again under the old transcript, title and
			// History tick, while the agent answered it in a session nothing
			// showed. New session is History's New session here too: the host
			// opens an empty session at the head under review, the tab shows
			// it, and the message is sent there as its first turn
			// (`send_kept_message`). Held before the host is asked, since
			// taking the choice replaces the thread.
			KeptForNewSession = refused ? std::optional{ kept_message{ .Question = Turns.back().Question, .Review = Turns.back().Review } } : std::nullopt;
			if (!PinnedDispatch(aChoice)) {
				KeptForNewSession.reset();
				return;
			}
			// The card asked and was answered: it goes at the press.
			StoppedDismissed = true;
			present_banner();
			refresh_suggestions();
			return;
		}
		if (!PinnedDispatch(aChoice)) {
			return;
		}
		// The kept message, as a turn's Resend sends it.
		if (refused) {
			ChoosingRevision = true;
			resend(Turns.back());
			ChoosingRevision = false;
		}
	}

	void agent_tab_view::send_kept_message()
	{
		const auto kept = std::exchange(KeptForNewSession, std::nullopt);
		if (!alive() || !kept) {
			return;
		}
		if (kept->Review) {
			start_review();
			return;
		}
		// As a turn's Resend sends it, with one difference: the turn that
		// held the message went with the session left behind, so a message
		// that cannot leave must stay in the field. What the reviewer was
		// typing is put back after it either way.
		auto* const composer = Composer;
		const auto  draft    = composer->toPlainText();
		const auto  held     = !draft.trimmed().isEmpty();
		composer->setPlainText(kept->Question);
		KeepingDraft     = held;
		ChoosingRevision = true;
		ask();
		ChoosingRevision = false;
		KeepingDraft     = false;
		if (!held) {
			return;
		}
		composer->setPlainText(ShownRefusal == core::agent_send_refusal::none ? draft : kept->Question + QStringLiteral("\n\n") + draft);
		auto cursor = composer->textCursor();
		cursor.movePosition(QTextCursor::End);
		composer->setTextCursor(cursor);
	}

	void agent_tab_view::abandon_kept_message()
	{
		if (!alive() || !KeptForNewSession) {
			return;
		}
		KeptForNewSession.reset();
		StoppedDismissed = false;
		present_banner();
		refresh_suggestions();
	}

	void agent_tab_view::choose_reconcile(const core::conversation_reconcile aChoice)
	{
		if (!alive() || State != agent_tab_state::stopped || Turns.empty() || !ReconcileDispatch) {
			return;
		}
		const auto& move = Run.MoveRefusal;
		using reconcile  = core::conversation_reconcile;
		if (!move
			|| !(aChoice == reconcile::rebase              ? move->RebaseOffered
					 : aChoice == reconcile::save_and_move ? move->SaveAndMoveOffered
					 : aChoice == reconcile::ask_agent     ? move->AskAgentOffered
														   : false)) {
			return;
		}
		if (!ReconcileDispatch(aChoice)) {
			return;
		}
		// The kept message, as a turn's Resend sends it.
		if (Turns.back().Done && Turns.back().Outcome != core::agent_turn_outcome::answered) {
			ChoosingRevision = true;
			resend(Turns.back());
			ChoosingRevision = false;
		}
	}

	auto agent_tab_view::turn_move_notice(const std::size_t aTurn) const -> QLabel* { return aTurn < Turns.size() ? Turns[aTurn].MoveNotice.data() : nullptr; }

	auto agent_tab_view::finding_cards() const -> std::vector<QWidget*>
	{
		auto result = std::vector<QWidget*>{ };
		for (const auto& entry : CardEntries) {
			if (entry.Widget != nullptr) {
				result.push_back(entry.Widget);
			}
		}
		return result;
	}

	auto agent_tab_view::turn_cards(const std::size_t aTurn) const -> std::vector<QWidget*>
	{
		auto result = std::vector<QWidget*>{ };
		for (const auto& entry : CardEntries) {
			if (entry.Turn == std::optional{ aTurn } && entry.Widget != nullptr) {
				result.push_back(entry.Widget);
			}
		}
		return result;
	}

	auto agent_tab_view::finding_card_state(const std::size_t aCard) const -> agent_finding_card_state
	{
		return aCard < CardEntries.size() ? CardEntries[aCard].State : agent_finding_card_state::open;
	}

	void agent_tab_view::set_finding_card_dispatch(agent_finding_card_dispatch aDispatch) { CardDispatch = std::move(aDispatch); }

	void agent_tab_view::set_answer_note_dispatch(agent_answer_note_dispatch aDispatch) { NoteDispatch = std::move(aDispatch); }

	void agent_tab_view::set_conversation_chip(std::optional<agent_conversation_chip> aChip)
	{
		if (aChip == ConversationShown) {
			return;
		}
		ConversationShown = std::move(aChip);
		ConversationChip->setVisible(ConversationShown.has_value());
		ConversationText->setText(ConversationShown ? ConversationShown->Text : QString{ });
		ConversationChip->setToolTip(ConversationShown ? ConversationShown->Detail : QString{ });
		const auto check = ConversationShown && ConversationShown->Check;
		Composer->setPlaceholderText(check ? tr("Ask about this check…") : ConversationShown ? tr("Ask about this conversation…")
																							 : tr("Ask about this pull request…"));
		ConversationClose->setToolTip(check ? tr("Stop asking about this check") : tr("Stop asking about this conversation"));
		ConversationClose->setAccessibleName(ConversationClose->toolTip());
		refresh_suggestions();
	}

	void agent_tab_view::set_conversation_dismiss(std::function<void()> aDismiss)
	{
		ConversationDismiss = std::move(aDismiss);
	}

	auto agent_tab_view::conversation_chip_text() const -> QString
	{
		return ConversationShown ? ConversationShown->Text : QString{ };
	}

	void agent_tab_view::set_answer_draft_target(std::function<agent_answer_draft_target()> aTarget) { DraftTargetSource = std::move(aTarget); }

	void agent_tab_view::set_answer_draft_dispatch(agent_answer_draft_dispatch aDispatch) { DraftDispatch = std::move(aDispatch); }

	void agent_tab_view::set_draft_navigation(agent_answer_draft_navigation aNavigate) { DraftNavigate = std::move(aNavigate); }

	void agent_tab_view::release_answer_draft(const std::string& aKey)
	{
		for (auto& turn : Turns) {
			if (!turn.Drafted || !turn.DraftTarget || turn.DraftTarget->Key != aKey || turn.Draft == nullptr) {
				continue;
			}
			turn.Drafted = false;
			turn.Draft->setText(tr("Draft"));
			turn.Draft->setEnabled(true);
			present_keep(turn);
		}
	}

	void agent_tab_view::present_keep(turn& aTurn)
	{
		if (aTurn.SaveNote == nullptr || aTurn.Draft == nullptr) {
			return;
		}
		// Owner, look v006: no Keep local on the agent's answer; Draft alone.
		aTurn.SaveNote->setVisible(aTurn.KeepOffered && aTurn.Note != 0U);
		// RFC-BPR-0127 (`core::decide_keep`): Draft where the host found a
		// thread or line to take a draft; else the struck pencil says why.
		const auto canDraft = aTurn.DraftTarget.has_value() && !aTurn.DraftTarget->Local;
		const auto said     = aTurn.Drafted || aTurn.Draft->text().startsWith(tr("Not drafted"));
		if (!said) {
			aTurn.Draft->setText(tr("Draft"));
			aTurn.Draft->setEnabled(canDraft);
			aTurn.Draft->setToolTip(canDraft ? tr("Draft it where you asked; nothing is posted") : tr("No line or thread here takes a draft"));
		}
		const auto refused = !canDraft && !aTurn.Drafted;
		aTurn.Draft->setIcon(conversation_icon(refused ? conversation_glyph::edit_refused : conversation_glyph::edit, palette()));
		aTurn.Draft->setProperty("draftRefused", refused);
		aTurn.Draft->setAccessibleDescription(aTurn.Draft->toolTip());
		aTurn.Draft->setVisible(aTurn.KeepOffered);
	}

	auto agent_tab_view::turn_draft_button(const std::size_t aTurn) const -> QPushButton* { return aTurn < Turns.size() ? Turns[aTurn].Draft.data() : nullptr; }

	auto agent_tab_view::turn_asked(const std::size_t aTurn) const -> QString
	{
		if (aTurn >= Turns.size()) {
			return { };
		}
		return Turns[aTurn].Asked != nullptr ? Turns[aTurn].Asked->accessibleName() : Turns[aTurn].Question;
	}

	auto agent_tab_view::turn_name(const std::size_t aTurn) const -> QString { return aTurn < Turns.size() ? Turns[aTurn].Name : QString{ }; }

	auto agent_tab_view::turn_show_all(const std::size_t aTurn) const -> QPushButton* { return aTurn < Turns.size() ? Turns[aTurn].ShowAll.data() : nullptr; }

	auto agent_tab_view::turn_about(const std::size_t aTurn) const -> QString
	{
		return aTurn < Turns.size() && Turns[aTurn].About ? Turns[aTurn].About->Text : QString{ };
	}

	auto agent_tab_view::turn_note_button(const std::size_t aTurn) const -> QPushButton* { return aTurn < Turns.size() ? Turns[aTurn].SaveNote.data() : nullptr; }

	auto agent_tab_view::turn_fix(const std::size_t aTurn) const -> QWidget* { return aTurn < Turns.size() ? Turns[aTurn].FixBox.data() : nullptr; }

	auto agent_tab_view::turn_recovery_button(const std::size_t aTurn) const -> QPushButton* { return aTurn < Turns.size() ? Transcript->recovery(aTurn) : nullptr; }

	auto agent_tab_view::turn_delete_button(const std::size_t aTurn) const -> QPushButton* { return aTurn < Turns.size() ? Transcript->remove(aTurn) : nullptr; }

	auto agent_tab_view::turn_reply(const std::size_t aTurn) const -> QWidget* { return aTurn < Turns.size() ? Transcript->card(aTurn) : nullptr; }

	auto agent_tab_view::turn_outcome(const std::size_t aTurn) const -> std::optional<core::agent_turn_outcome>
	{
		return aTurn < Turns.size() && Turns[aTurn].Done ? std::optional{ Turns[aTurn].Outcome } : std::nullopt;
	}

	void agent_tab_view::present_finding_card_state(const std::uint64_t aSession, const std::size_t aOrdinal, const agent_finding_card_state aState, const QString& aWhy, const std::uint64_t aNote)
	{
		const auto settle = [aState, &aWhy, aNote](card_entry& aEntry) {
			aEntry.State = aState;
			aEntry.Why   = aWhy;
			aEntry.Note  = aState == agent_finding_card_state::noted || aState == agent_finding_card_state::drafted ? aNote : 0U;
		};
		for (auto& entry : CardEntries) {
			if (entry.Session == aSession && entry.Ordinal == aOrdinal) {
				settle(entry);
				show_card_state(entry);
				// Owner report 2026-11-10, after BPR-2052: kept past a restart.
				if (entry.Turn && *entry.Turn < Turns.size()) {
					observe_card_state(Turns[*entry.Turn].FindingsBlock, entry);
				}
			}
		}
		// A card whose turn the thread stopped showing while the host worked
		// on it takes the state too, so it comes back with it.
		for (auto& kept : RetainedCards) {
			for (auto& entry : kept.Cards) {
				if (entry.Session == aSession && entry.Ordinal == aOrdinal) {
					settle(entry);
					observe_card_state(kept.FindingsBlock, entry);
				}
			}
		}
	}

	auto agent_tab_view::reopen_drafted_finding(const core::agent_findings_digest& aFindings, const std::size_t aOrdinal) -> bool
	{
		const auto reopen = [](card_entry& aEntry) {
			aEntry.State = agent_finding_card_state::open;
			aEntry.Why.clear();
			aEntry.Note = 0U;
		};
		auto reopened = false;
		for (auto& entry : CardEntries) {
			if (entry.Ordinal == aOrdinal && entry.State == agent_finding_card_state::drafted && entry.Turn && *entry.Turn < Turns.size()
				&& !Turns[*entry.Turn].FindingsBlock.empty() && core::digest_agent_findings(Turns[*entry.Turn].FindingsBlock) == aFindings) {
				reopen(entry);
				show_card_state(entry);
				observe_card_state(Turns[*entry.Turn].FindingsBlock, entry);
				reopened = true;
			}
		}
		for (auto& kept : RetainedCards) {
			if (kept.FindingsBlock.empty() || core::digest_agent_findings(kept.FindingsBlock) != aFindings) {
				continue;
			}
			for (auto& entry : kept.Cards) {
				if (entry.Ordinal == aOrdinal && entry.State == agent_finding_card_state::drafted) {
					reopen(entry);
					observe_card_state(kept.FindingsBlock, entry);
					reopened = true;
				}
			}
		}
		return reopened;
	}

	void agent_tab_view::rebuild_findings()
	{
		if (!alive()) {
			return;
		}
		// The cards no turn brought: a delivery shown before any turn, or one
		// a turn has not claimed. Cards under a turn stay with it.
		for (auto entry = CardEntries.begin(); entry != CardEntries.end();) {
			if (entry->Turn) {
				++entry;
				continue;
			}
			if (entry->Widget != nullptr) {
				// Gone from view now; deleted once any press on it returns.
				entry->Widget->hide();
				CardColumn->removeWidget(entry->Widget);
				entry->Widget->deleteLater();
			}
			entry = CardEntries.erase(entry);
		}
		const auto* const delivery = (FindingsShown ? &*FindingsShown : nullptr);
		if (delivery == nullptr || ClaimedSession == std::optional{ delivery->Session.value() }) {
			Cards->hide();
			return;
		}
		for (std::size_t ordinal = 0U; ordinal < delivery->Findings.size(); ++ordinal) {
			auto entry = card_entry{
				.Session  = delivery->Session.value(),
				.Ordinal  = ordinal,
				.Finding  = delivery->Findings[ordinal].Finding,
				.Anchored = delivery->Findings[ordinal].Verdict.State == core::agent_finding_anchor_state::anchored,
			};
			CardEntries.push_back(std::move(entry));
			auto* const card = make_card(CardEntries.back(), Cards);
			CardColumn->addWidget(card);
		}
		Cards->setVisible(!delivery->Findings.empty());
	}

	void agent_tab_view::claim_findings(const std::size_t aTurn)
	{
		const auto* const delivery = (FindingsShown ? &*FindingsShown : nullptr);
		if (delivery == nullptr || aTurn >= Turns.size() || delivery->Findings.empty()) {
			return;
		}
		ClaimedSession = delivery->Session.value();
		// The loose cards were this delivery's; they move under the turn.
		rebuild_findings();
		for (std::size_t ordinal = 0U; ordinal < delivery->Findings.size(); ++ordinal) {
			auto entry = card_entry{
				.Id       = NextCardId++,
				.Session  = delivery->Session.value(),
				.Ordinal  = ordinal,
				.Finding  = delivery->Findings[ordinal].Finding,
				.Anchored = delivery->Findings[ordinal].Verdict.State == core::agent_finding_anchor_state::anchored,
				.Turn     = aTurn,
			};
			CardEntries.push_back(std::move(entry));
		}
		// Under the turn they are its attachment, made from these records.
		present_transcript();
		place_report_findings(aTurn);
	}

	auto agent_tab_view::make_card(card_entry& aEntry, QWidget* aParent) -> QWidget*
	{
		const auto& finding = aEntry.Finding;
		auto* const card    = new rounded{ rounded::look::card, aParent };
		card->setObjectName(QStringLiteral("agentFindingCard"));
		auto* const col = new QVBoxLayout{ card };
		col->setContentsMargins(14, 10, 12, 10);
		col->setSpacing(5);
		// A row that wraps inside the card, as its choices below do: the
		// severity and kind, which keep their words, are wider than the
		// narrowest drawer leaves a card. The anchor takes what its row has
		// left, shortened in the middle, and a row of its own when the
		// others leave it none.
		auto* const meta     = new detail::wrapping_row{ nullptr, 6, 2 };
		auto* const severity = new QLabel{ capitalised(core::name(finding.Severity)), card };
		auto        sevFont  = severity->font();
		sevFont.setWeight(QFont::DemiBold);
		severity->setFont(sevFont);
		// [[BPR-2236]]. Its colour, and the card's edge, are its tone's
		// (`colour_card`), as the report page draws the same finding.
		severity->setObjectName(QStringLiteral("agentFindingSeverity"));
		meta->addWidget(severity);
		auto* const kind = new QLabel{ QStringLiteral("%1 · %2").arg(confidence_words(finding.Confidence), QString::fromUtf8(core::name(finding.Category).data(), static_cast<qsizetype>(core::name(finding.Category).size()))), card };
		kind->setObjectName(QStringLiteral("agentFindingKind"));
		kind->setForegroundRole(QPalette::PlaceholderText);
		// [[BPR-2059]], owner 2026-11-10: the chips were cut to "possible ·
		// correctn" while the path kept its width. The severity and kind keep
		// their words; the anchor gives way and shortens in the middle.
		kind->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
		meta->addWidget(kind);
		// Lines are shown one-based, first and last, as an editor numbers them.
		const auto  first = finding.Lines.Begin + 1U;
		const auto  last  = std::max(first, finding.Lines.End);
		auto* const where = new eliding_anchor{ first == last ? QStringLiteral("%1:%2").arg(QString::fromStdString(finding.Path).section(QLatin1Char{ '/' }, -1)).arg(first)
															  : QStringLiteral("%1:%2–%3").arg(QString::fromStdString(finding.Path).section(QLatin1Char{ '/' }, -1)).arg(first).arg(last),
												card };
		where->setObjectName(QStringLiteral("agentFindingAnchor"));
		where->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
		where->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
		where->setMinimumWidth(where->minimumSizeHint().width());
		auto code = QFont{ QStringLiteral("Menlo") };
		code.setStyleHint(QFont::Monospace);
		code.setPointSizeF(std::max(1.0, font().pointSizeF() * 0.86));
		code.setWeight(QFont::DemiBold);
		where->setFont(code);
		where->setToolTip(aEntry.Anchored ? QString::fromStdString(finding.Path) : tr("%1 (not the file open when the agent answered)").arg(QString::fromStdString(finding.Path)));
		where->setAccessibleName(where->text());
		meta->addWidget(where);
		col->addLayout(meta);
		// A card made again from its record keeps its identity.
		if (aEntry.Id == 0U) {
			aEntry.Id = NextCardId++;
		}
		// [[BPR-2059]], owner 2026-11-10 ("just a big wall of text"): the
		// claim, the evidence and the suggested comment are each Markdown, so
		// code reads as code, each in its own block with room between them.
		// The suggested comment is set upright in an inset: it is the text a
		// draft starts from, shown as it would read once posted, its leading
		// Conventional Comments label drawn as the label mark comments wear.
		const auto cardText = [this, &aEntry](QWidget* aHolder, const std::string& aBody, const QString& aName, const int aInset) {
			auto* const view = new markdown_body_view{ aHolder };
			view->setObjectName(aName);
			view->set_in_place(true);
			// Its width is the card's: a long line wraps rather than widening it.
			auto policy = view->sizePolicy();
			policy.setHorizontalPolicy(QSizePolicy::Ignored);
			view->setSizePolicy(policy);
			view->setMinimumWidth(0);
			view->setFocusPolicy(Qt::NoFocus);
			view->setProperty("agentCardText", true);
			view->setProperty("agentCardInset", aInset);
			dress_answer(*view);
			view->set_height_observer([this, view] { fit_card_text(*view); });
			view->installEventFilter(this);
			view->set_body(aBody, "agent-card-" + std::to_string(aEntry.Id) + "-" + aName.toStdString());
			aEntry.Texts.emplace_back(view);
			return view;
		};
		auto* const claim     = cardText(card, finding.Claim, QStringLiteral("agentFindingClaim"), 0);
		auto        claimFont = font();
		claimFont.setWeight(QFont::DemiBold);
		claim->setFont(claimFont);
		col->addWidget(claim);
		if (!finding.Evidence.empty()) {
			col->addSpacing(2);
			auto* const evidence = cardText(card, finding.Evidence, QStringLiteral("agentFindingEvidence"), 0);
			auto        quiet    = evidence->palette();
			quiet.setColor(QPalette::Text, palette().color(QPalette::PlaceholderText));
			quiet.setColor(QPalette::WindowText, palette().color(QPalette::PlaceholderText));
			evidence->setPalette(quiet);
			col->addWidget(evidence);
		}
		// [[BPR-2286]]. The inset is built for every card and shown while the
		// card has a suggested comment, so a follow-up's update can show in a
		// card that had none.
		{
			auto* const inset = new suggestion_inset{ card };
			inset->setObjectName(QStringLiteral("agentFindingSuggestion"));
			auto* const insetColumn = new QVBoxLayout{ inset };
			insetColumn->setContentsMargins(12, 7, 10, 8);
			insetColumn->setSpacing(3);
			// The caption and the comment's label: on one row with the label
			// at its right end, and the label under the caption where a long
			// one ("suggestion (non-blocking)") does not fit beside it.
			auto* const captionRow = new detail::wrapping_row{ nullptr, 8, 2 };
			captionRow->set_last_trails(true);
			auto* const caption = new QLabel{ tr("Suggested comment"), inset };
			caption->setObjectName(QStringLiteral("agentFindingSuggestionCaption"));
			caption->setForegroundRole(QPalette::PlaceholderText);
			auto small = caption->font();
			small.setPointSizeF(std::max(1.0, small.pointSizeF() * 0.86));
			caption->setFont(small);
			captionRow->addWidget(caption);
			auto* const labelled = new QLabel{ inset };
			labelled->setObjectName(QStringLiteral("agentFindingSuggestionLabel"));
			// [[BPR-2236]]. In its tone, as the report page draws the label.
			labelled->setForegroundRole(QPalette::PlaceholderText);
			labelled->setFont(small);
			labelled->setToolTip(tr("The label the agent gave it. A draft opens with it chosen in the label control."));
			captionRow->addWidget(labelled);
			insetColumn->addLayout(captionRow);
			auto* const comment = cardText(inset, std::string{ }, QStringLiteral("agentFindingComment"), 22);
			insetColumn->addWidget(comment);
			col->addSpacing(6);
			col->addWidget(inset);
			show_card_suggestion(aEntry, *inset);
		}
		col->addSpacing(2);
		// No drawer pans sideways: the card's choices and what it says of
		// itself are a row that wraps inside the card. Three buttons side by
		// side needed 256 px, more than a 280 px drawer leaves a card, and the
		// Agent tab panned under open cards. What the card says takes the
		// rest of a row that holds it and a row of its own when none does.
		auto* const actions = new detail::wrapping_row{ nullptr, 6, 4 };
		const auto  index   = aEntry.Id;
		// RFC-BPR-0127. One keep action, in one place: Draft comment where
		// its line takes a draft, Keep local where none does
		// (`core::decide_keep`; `show_card_state` shows the one).
		// Owner, look v006 ("Don't have keep local there, just draft is
		// fine"): the card's one keep action is Draft, raised, with the
		// pencil; struck through and disabled where its line takes no draft.
		auto* const draft = new quiet_push_button{ tr("Draft"), card };
		draft->setObjectName(QStringLiteral("agentFindingDraftComment"));
		draft->setIcon(conversation_icon(conversation_glyph::edit, palette()));
		connect(draft, &QPushButton::clicked, this, [this, index] { act_on_card(index, agent_finding_card_action::draft_comment); });
		// Each chip of the row paints its whole rect and is laid out by it:
		// by a bezel it does not have, it is drawn over the one beside it.
		draft->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		actions->addWidget(draft);
		auto* const dismiss = new quiet_push_button{ tr("Dismiss"), card };
		dismiss->setObjectName(QStringLiteral("agentFindingDismiss"));
		dismiss->setFlat(true);
		connect(dismiss, &QPushButton::clicked, this, [this, index] { act_on_card(index, agent_finding_card_action::dismiss); });
		dismiss->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		actions->addWidget(dismiss);
		// A drafted card whose draft the reviewer changed before a follow-up
		// updated its suggested comment: Update draft, as a report's finding
		// offers it. What it is and why stand under the row, at the card's
		// whole width (`show_card_state`).
		auto* const update = new quiet_push_button{ tr("Update draft"), card };
		update->setObjectName(QStringLiteral("agentFindingUpdateDraft"));
		update->setToolTip(tr("Replace the draft with the updated suggested comment. Nothing is posted."));
		update->setAccessibleDescription(update->toolTip());
		update->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		update->hide();
		connect(update, &QPushButton::clicked, this, [this, index] {
			const auto found = std::ranges::find(CardEntries, index, &card_entry::Id);
			if (found != CardEntries.end() && DraftUpdateDispatch) {
				DraftUpdateDispatch(found->Session, found->Ordinal);
			}
		});
		actions->addWidget(update);
		// [[BPR-2286]]. Ask follow-up: a conversation about this finding, in
		// its own window; it sends nothing by itself.
		auto* const followUp = new quiet_push_button{ tr("Ask follow-up"), card };
		followUp->setObjectName(QStringLiteral("agentFindingFollowUp"));
		followUp->setFlat(true);
		followUp->setToolTip(tr("Ask the agent about this finding, and have it rewrite the suggested comment if you want. Nothing is posted."));
		followUp->setAccessibleDescription(followUp->toolTip());
		followUp->setVisible(static_cast<bool>(FollowUpDispatch));
		followUp->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		connect(followUp, &QPushButton::clicked, this, [this, index] {
			const auto found = std::ranges::find(CardEntries, index, &card_entry::Id);
			if (found != CardEntries.end() && FollowUpDispatch) {
				FollowUpDispatch({ .Session = found->Session, .Ordinal = found->Ordinal, .Finding = found->Finding, .Action = agent_finding_card_action::draft_comment });
			}
		});
		actions->addWidget(followUp);
		auto* const state = new QLabel{ card };
		state->setObjectName(QStringLiteral("agentFindingState"));
		state->setForegroundRole(QPalette::PlaceholderText);
		state->setWordWrap(true);
		state->hide();
		actions->addWidget(state);
		auto* const undo = new quiet_push_button{ tr("Undo"), card };
		undo->setObjectName(QStringLiteral("agentFindingUndo"));
		undo->setFlat(true);
		undo->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		undo->hide();
		connect(undo, &QPushButton::clicked, this, [this, index] { act_on_card(index, agent_finding_card_action::undo_dismiss); });
		actions->addWidget(undo);
		// Owner look v004: a finding kept local goes to its comment.
		auto* const goToNote = new quiet_push_button{ tr("Go to comment"), card };
		goToNote->setObjectName(QStringLiteral("agentFindingGoToComment"));
		goToNote->setToolTip(tr("Open the local comment this finding was kept as"));
		goToNote->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		goToNote->hide();
		connect(goToNote, &QPushButton::clicked, this, [this, index] {
			const auto found = std::ranges::find(CardEntries, index, &card_entry::Id);
			if (found != CardEntries.end() && found->Note != 0U && NoteNavigate) {
				NoteNavigate(found->Note);
			}
		});
		actions->addWidget(goToNote);
		col->addLayout(actions);
		auto* const differs = new QLabel{ tr("Drafted. The draft differs from the updated suggested comment. Nothing is published."), card };
		differs->setObjectName(QStringLiteral("agentFindingDraftDiffers"));
		differs->setForegroundRole(QPalette::PlaceholderText);
		differs->setWordWrap(true);
		differs->hide();
		col->addWidget(differs);
		// Choosing a card selects its finding and shows its lines.
		card->installEventFilter(this);
		card->setProperty("agentFindingCard", QVariant::fromValue<qulonglong>(index));
		card->setCursor(Qt::PointingHandCursor);
		aEntry.Widget = card;
		colour_card(aEntry);
		show_card_state(aEntry);
		return card;
	}

	/// [[BPR-2286]]. The card's suggested comment, as it is now: its label
	/// said once beside the caption, the comment from its subject.
	void agent_tab_view::show_card_suggestion(card_entry& aEntry, QWidget& aInset)
	{
		const auto suggested = aEntry.Finding.SuggestedComment.value_or(std::string{ });
		aInset.setVisible(!suggested.empty());
		const auto read  = core::recognize_feedback_prefix(suggested);
		auto       shown = suggested;
		auto       label = QString{ };
		if (read.Status == core::feedback_prefix_status::recognized && read.Header && read.Subject && read.Subject->Begin <= suggested.size() && read.Header->End <= suggested.size()) {
			label = QString::fromStdString(suggested.substr(read.Header->Begin, read.Header->End - read.Header->Begin)).trimmed();
			if (label.endsWith(QLatin1Char{ ':' })) {
				label.chop(1);
			}
			shown = suggested.substr(read.Subject->Begin);
		}
		if (auto* const labelled = aInset.findChild<QLabel*>(QStringLiteral("agentFindingSuggestionLabel")); labelled != nullptr) {
			labelled->setText(label);
			labelled->setProperty("bprToneLabel", label);
			labelled->setVisible(!label.isEmpty());
		}
		if (auto* const comment = dynamic_cast<markdown_body_view*>(aInset.findChild<QWidget*>(QStringLiteral("agentFindingComment"))); comment != nullptr) {
			comment->set_body(shown, "agent-card-" + std::to_string(aEntry.Id) + "-agentFindingComment");
			fit_card_text(*comment);
		}
	}

	void agent_tab_view::set_follow_up_dispatch(agent_finding_card_dispatch aDispatch)
	{
		FollowUpDispatch = std::move(aDispatch);
		for (const auto& entry : CardEntries) {
			if (auto* const button = entry.Widget ? entry.Widget->findChild<QPushButton*>(QStringLiteral("agentFindingFollowUp")) : nullptr; button != nullptr) {
				button->setVisible(static_cast<bool>(FollowUpDispatch));
			}
		}
	}

	auto agent_tab_view::finding_card_draft(const std::uint64_t aSession, const std::size_t aOrdinal) const -> std::uint64_t
	{
		const auto drafted = [aSession, aOrdinal](const card_entry& aEntry) { return aEntry.Session == aSession && aEntry.Ordinal == aOrdinal && aEntry.State == agent_finding_card_state::drafted && aEntry.Note != 0U; };
		if (const auto found = std::ranges::find_if(CardEntries, drafted); found != CardEntries.end()) {
			return found->Note;
		}
		return 0U;
	}

	void agent_tab_view::present_finding_draft_outdated(const std::uint64_t aSession, const std::size_t aOrdinal, const bool aOutdated)
	{
		for (auto& entry : CardEntries) {
			if (entry.Session == aSession && entry.Ordinal == aOrdinal && entry.Outdated != aOutdated) {
				entry.Outdated = aOutdated;
				show_card_state(entry);
			}
		}
	}

	void agent_tab_view::set_draft_update_dispatch(std::function<void(std::uint64_t, std::size_t)> aDispatch)
	{
		DraftUpdateDispatch = std::move(aDispatch);
		for (auto& entry : CardEntries) {
			show_card_state(entry);
		}
	}

	auto agent_tab_view::revise_finding(const std::uint64_t aSession, const std::size_t aOrdinal, const QString& aComment) -> bool
	{
		auto revised = false;
		for (auto& entry : CardEntries) {
			if (entry.Session != aSession || entry.Ordinal != aOrdinal) {
				continue;
			}
			entry.Finding.SuggestedComment = aComment.toStdString();
			if (auto* const inset = entry.Widget ? entry.Widget->findChild<QWidget*>(QStringLiteral("agentFindingSuggestion")) : nullptr; inset != nullptr) {
				show_card_suggestion(entry, *inset);
				colour_card(entry);
			}
			revised = true;
		}
		return revised;
	}

	void agent_tab_view::show_card_state(card_entry& aEntry)
	{
		if (aEntry.Widget == nullptr) {
			return;
		}
		auto* const card  = aEntry.Widget.data();
		auto* const state = card->findChild<QLabel*>(QStringLiteral("agentFindingState"));
		auto* const undo  = card->findChild<QPushButton*>(QStringLiteral("agentFindingUndo"));
		const auto  open  = aEntry.State == agent_finding_card_state::open || aEntry.State == agent_finding_card_state::refused;
		show_card_keep(aEntry);
		if (auto* const button = card->findChild<QPushButton*>(QStringLiteral("agentFindingDismiss")); button != nullptr) {
			button->setVisible(open);
		}
		undo->setVisible(aEntry.State == agent_finding_card_state::dismissed);
		if (auto* const goToNote = card->findChild<QPushButton*>(QStringLiteral("agentFindingGoToComment")); goToNote != nullptr) {
			goToNote->setVisible(aEntry.State == agent_finding_card_state::noted && aEntry.Note != 0U && NoteNavigate);
		}
		// A draft that differs from the comment a follow-up updated: Update
		// draft in the row, and what is so under it, in place of the state
		// beside the buttons.
		aEntry.Outdated     = aEntry.Outdated && aEntry.State == agent_finding_card_state::drafted;
		const auto outdated = aEntry.Outdated && DraftUpdateDispatch;
		if (auto* const update = card->findChild<QPushButton*>(QStringLiteral("agentFindingUpdateDraft")); update != nullptr) {
			update->setVisible(outdated);
		}
		if (auto* const differs = card->findChild<QLabel*>(QStringLiteral("agentFindingDraftDiffers")); differs != nullptr) {
			differs->setVisible(outdated);
		}
		// [[BPR-2298]]. A draft whose lines need saying (a range widened to
		// its suggestion's lines, or one to check) says so.
		switch (aEntry.State) {
		case agent_finding_card_state::open:    state->clear(); break;
		case agent_finding_card_state::working: state->setText(tr("Working…")); break;
		case agent_finding_card_state::drafted:
			state->setText(outdated ? QString{ } : aEntry.Why.isEmpty() ? tr("Drafted. It is a private draft until you publish it.")
																		: aEntry.Why);
			break;
		case agent_finding_card_state::noted:     state->setText(tr("Kept local.")); break;
		case agent_finding_card_state::dismissed: state->setText(tr("Dismissed.")); break;
		case agent_finding_card_state::refused:   state->setText(aEntry.Why.isEmpty() ? tr("That could not be done.") : aEntry.Why); break;
		}
		state->setVisible(!state->text().isEmpty());
		card->setProperty("agentFindingStateName", static_cast<int>(aEntry.State));
		card->setEnabled(true);
		card->update();
		if (aEntry.Turn) {
			refresh_draft_all(*aEntry.Turn);
		}
	}

	void agent_tab_view::show_card_keep(const card_entry& aEntry) const
	{
		if (aEntry.Widget == nullptr) {
			return;
		}
		// RFC-BPR-0127. The one keep action `core::decide_keep` chooses: a
		// card whose line takes a draft offers Draft comment, one whose line
		// is known not to (gone, or a file the pull request does not change,
		// or past the end of the file shown) Keep local. Asked again on each
		// refresh, so a card follows what the host knows now.
		const auto open      = aEntry.State == agent_finding_card_state::open || aEntry.State == agent_finding_card_state::refused;
		const auto placeable = !aEntry.Gone && (!FindingPlaceable || FindingPlaceable(aEntry.Finding));
		const auto keep      = core::decide_keep({ .ThreadReply = false, .LineTakesDraft = placeable, .FileInPullRequest = false }).Kind;
		if (auto* const draft = aEntry.Widget->findChild<QPushButton*>(QStringLiteral("agentFindingDraftComment")); draft != nullptr) {
			const auto allowed = keep == core::keep_kind::draft;
			draft->setVisible(open);
			draft->setEnabled(allowed);
			draft->setIcon(conversation_icon(allowed ? conversation_glyph::edit : conversation_glyph::edit_refused, palette()));
			draft->setProperty("draftRefused", !allowed);
			draft->setToolTip(allowed ? tr("Draft it at its line; nothing is posted") : tr("No line here takes a draft"));
			draft->setAccessibleDescription(draft->toolTip());
		}
	}

	void agent_tab_view::fit_card_text(markdown_body_view& aView) const
	{
		// Before the card is laid out its width is a guess: the viewport less
		// the thread's, the reply's and the card's margins, and the inset's.
		constexpr auto margins = 12 + 12 + reply_left_margin + reply_right_margin + 14 + 12;
		const auto     guess   = (Viewport == nullptr ? 360 : Viewport->width()) - margins - aView.property("agentCardInset").toInt();
		const auto     width   = aView.isVisible() && aView.width() > 16 ? aView.width() : guess;
		aView.setFixedHeight(aView.heightForWidth(std::max(1, width)));
	}

	auto agent_tab_view::turn_of_widget(const QObject* const aWidget) const -> std::optional<std::size_t>
	{
		for (std::size_t index = 0U; index < Turns.size(); ++index) {
			if (Turns[index].DraftAll == aWidget || Turns[index].DraftAllUndo == aWidget) {
				return index;
			}
		}
		return std::nullopt;
	}

	void agent_tab_view::set_draft_all_dispatch(agent_draft_all_dispatch aDispatch, agent_draft_all_undo aUndo)
	{
		DraftAllDispatch = std::move(aDispatch);
		DraftAllUndo     = std::move(aUndo);
		for (std::size_t index = 0U; index < Turns.size(); ++index) {
			refresh_draft_all(index);
		}
	}

	void agent_tab_view::set_finding_placeability(agent_finding_placeability aPlaceable)
	{
		FindingPlaceable = std::move(aPlaceable);
		for (auto& entry : CardEntries) {
			show_card_state(entry);
		}
		for (std::size_t index = 0U; index < Turns.size(); ++index) {
			refresh_draft_all(index);
		}
	}

	void agent_tab_view::mark_finding_gone(const std::uint64_t aSession, const std::size_t aOrdinal)
	{
		for (auto& entry : CardEntries) {
			if (entry.Session == aSession && entry.Ordinal == aOrdinal) {
				entry.Gone = true;
				// RFC-BPR-0127. Its line is gone: it offers Keep local now.
				show_card_state(entry);
			}
		}
	}

	auto agent_tab_view::turn_draft_all_button(const std::size_t aTurn) const -> QPushButton* { return aTurn < Turns.size() ? Turns[aTurn].DraftAll.data() : nullptr; }

	auto agent_tab_view::turn_draft_all_state(const std::size_t aTurn) const -> QLabel* { return aTurn < Turns.size() ? Turns[aTurn].DraftAllState.data() : nullptr; }

	auto agent_tab_view::turn_draft_all_undo(const std::size_t aTurn) const -> QPushButton* { return aTurn < Turns.size() ? Turns[aTurn].DraftAllUndo.data() : nullptr; }

	namespace {
		[[nodiscard]] auto draft_all_state_of(const agent_finding_card_state aState) noexcept -> core::draft_all_card_state
		{
			switch (aState) {
			case agent_finding_card_state::working:   return core::draft_all_card_state::working;
			case agent_finding_card_state::drafted:   return core::draft_all_card_state::drafted;
			case agent_finding_card_state::noted:     return core::draft_all_card_state::kept_local;
			case agent_finding_card_state::dismissed: return core::draft_all_card_state::dismissed;
			case agent_finding_card_state::open:
			case agent_finding_card_state::refused:   return core::draft_all_card_state::open;
			}
			return core::draft_all_card_state::open;
		}
	}

	namespace {
		/// "1 draft", "3 drafts": the count and the one or the other word.
		[[nodiscard]] auto counted(const std::size_t aCount, const QString& aOne, const QString& aMany) -> QString
		{
			return QStringLiteral("%1 %2").arg(aCount).arg(aCount == 1U ? aOne : aMany);
		}
	}

	auto agent_tab_view::draft_all_words(const core::draft_all_outcome& aOutcome) -> QString
	{
		auto reasons = QStringList{ };
		if (aOutcome.AlreadyDrafted > 0U) {
			reasons << tr("%1 already drafted").arg(aOutcome.AlreadyDrafted);
		}
		if (aOutcome.NotInDiff > 0U) {
			reasons << tr("%1 no longer in the diff").arg(aOutcome.NotInDiff);
		}
		if (aOutcome.Dismissed > 0U) {
			reasons << tr("%1 dismissed").arg(aOutcome.Dismissed);
		}
		if (aOutcome.Busy > 0U) {
			reasons << tr("%1 still being drafted or saved").arg(aOutcome.Busy);
		}
		if (aOutcome.KeptLocal > 0U) {
			reasons << tr("%1 kept local").arg(aOutcome.KeptLocal);
		}
		if (aOutcome.Refused > 0U) {
			reasons << (aOutcome.Refused == 1U ? tr("1 could not be drafted; its card says why") : tr("%1 could not be drafted; their cards say why").arg(aOutcome.Refused));
		}
		auto drafted = aOutcome.Drafted == 0U ? tr("Nothing drafted.") : tr("Drafted %1.").arg(counted(aOutcome.Drafted, tr("private draft"), tr("private drafts")));
		if (reasons.isEmpty()) {
			return drafted;
		}
		return drafted + QLatin1Char{ ' ' } + tr("Skipped %1: %2.").arg(aOutcome.skipped()).arg(reasons.join(QStringLiteral(", ")));
	}

	auto agent_tab_view::draft_all_undo_words(const std::size_t aRemoved, const std::size_t aKept) -> QString
	{
		const auto removed = aRemoved == 0U ? tr("Nothing removed.") : tr("Removed %1.").arg(counted(aRemoved, tr("draft"), tr("drafts")));
		return aKept == 0U ? removed : removed + QLatin1Char{ ' ' } + tr("Kept %1 you changed since.").arg(counted(aKept, tr("draft"), tr("drafts")));
	}

	void agent_tab_view::refresh_draft_all(const std::size_t aTurn)
	{
		if (aTurn >= Turns.size() || Turns[aTurn].DraftAll == nullptr) {
			return;
		}
		auto& turn  = Turns[aTurn];
		auto  cards = std::vector<core::draft_all_candidate>{ };
		for (const auto& entry : CardEntries) {
			if (entry.Turn == std::optional{ aTurn }) {
				cards.push_back({ .State     = draft_all_state_of(entry.State),
								  .Suggested = entry.Finding.SuggestedComment && !core::writing_blank(*entry.Finding.SuggestedComment),
								  .Placeable = !entry.Gone && (FindingPlaceable ? FindingPlaceable(entry.Finding) : entry.Anchored) });
			}
		}
		const auto offered = core::draft_all_offer(cards);
		const auto several = core::draft_all_suggestions(cards) >= core::minimum_draft_all_suggestions;
		turn.DraftAll->setText(tr("Draft all (%1)").arg(offered));
		turn.DraftAll->setVisible(offered > 0U || turn.DraftAllBusy);
		turn.DraftAll->setEnabled(offered > 0U && !turn.DraftAllBusy && DraftAllDispatch != nullptr);
		// [[BPR-2331]]. A report that holds the turn's cards offers its own
		// Draft all ([[BPR-2232]]).
		const auto held = std::ranges::any_of(CardEntries, [aTurn](const card_entry& aEntry) { return aEntry.Turn == std::optional{ aTurn } && aEntry.Held; });
		turn.DraftAllRow->setVisible(!held && DraftAllDispatch != nullptr && (several || !turn.DraftAllState->isHidden()));
	}

	void agent_tab_view::draft_all(const std::size_t aTurn)
	{
		if (aTurn >= Turns.size() || !DraftAllDispatch || Turns[aTurn].DraftAllBusy || !alive()) {
			return;
		}
		auto indices = std::vector<std::size_t>{ };
		auto cards   = std::vector<core::draft_all_candidate>{ };
		for (std::size_t index = 0U; index < CardEntries.size(); ++index) {
			const auto& entry = CardEntries[index];
			if (entry.Turn == std::optional{ aTurn }) {
				indices.push_back(index);
				cards.push_back({ .State     = draft_all_state_of(entry.State),
								  .Suggested = entry.Finding.SuggestedComment && !core::writing_blank(*entry.Finding.SuggestedComment),
								  .Placeable = !entry.Gone && (FindingPlaceable ? FindingPlaceable(entry.Finding) : entry.Anchored) });
			}
		}
		const auto plan    = core::plan_draft_all(cards);
		auto       request = agent_draft_all_request{ .Batch = NextDraftAllBatch++, .Planned = core::start_draft_all(plan) };
		// A suggestion skipped as not in the diff stays skipped: the file on
		// screen changes as the batch drafts, and with it what the host can
		// tell of another file's lines.
		for (std::size_t position = 0U; position < cards.size(); ++position) {
			if (cards[position].Suggested && !cards[position].Placeable) {
				CardEntries[indices[position]].Gone = true;
			}
		}
		auto& turn = Turns[aTurn];
		turn.DraftAllCards.clear();
		for (const auto position : plan.Draft) {
			auto& entry = CardEntries[indices[position]];
			request.Cards.push_back({ .Session = entry.Session, .Ordinal = entry.Ordinal, .Finding = entry.Finding, .Action = agent_finding_card_action::draft_comment });
			turn.DraftAllCards.push_back(entry.Id);
		}
		if (request.Cards.empty()) {
			return;
		}
		turn.DraftAllBusy  = true;
		turn.DraftAllBatch = request.Batch;
		turn.DraftAllUndo->hide();
		turn.DraftAllState->setText(tr("Drafting %1…").arg(counted(request.Cards.size(), tr("suggested comment"), tr("suggested comments"))));
		turn.DraftAllState->show();
		for (const auto id : turn.DraftAllCards) {
			if (const auto found = std::ranges::find(CardEntries, id, &card_entry::Id); found != CardEntries.end()) {
				found->State = agent_finding_card_state::working;
				show_card_state(*found);
			}
		}
		refresh_draft_all(aTurn);
		const auto batch = request.Batch;
		DraftAllDispatch(std::move(request), [this, alive = QPointer<agent_tab_view>{ this }, batch](const core::draft_all_outcome& aOutcome, const bool aUndoable) {
			if (alive == nullptr) {
				return;
			}
			for (std::size_t index = 0U; index < Turns.size(); ++index) {
				auto& kept = Turns[index];
				if (kept.DraftAllBatch != batch || kept.DraftAll == nullptr) {
					continue;
				}
				kept.DraftAllBusy = false;
				kept.DraftAllState->setText(draft_all_words(aOutcome));
				kept.DraftAllState->show();
				kept.DraftAllUndo->setVisible(aUndoable && DraftAllUndo != nullptr);
				refresh_draft_all(index);
			}
		});
	}

	void agent_tab_view::undo_draft_all(const std::size_t aTurn)
	{
		if (aTurn >= Turns.size() || !DraftAllUndo || Turns[aTurn].DraftAllBusy || Turns[aTurn].DraftAllBatch == 0U) {
			return;
		}
		auto& turn = Turns[aTurn];
		turn.DraftAllUndo->hide();
		turn.DraftAllBusy = true;
		refresh_draft_all(aTurn);
		const auto batch = turn.DraftAllBatch;
		DraftAllUndo(batch, [this, alive = QPointer<agent_tab_view>{ this }, batch](const std::size_t aRemoved, const std::size_t aKept) {
			if (alive == nullptr) {
				return;
			}
			for (std::size_t index = 0U; index < Turns.size(); ++index) {
				auto& kept = Turns[index];
				if (kept.DraftAllBatch != batch || kept.DraftAll == nullptr) {
					continue;
				}
				kept.DraftAllBusy  = false;
				kept.DraftAllBatch = 0U;
				// The host opened each card whose draft it removed, through
				// present_finding_card_state; a kept draft's card stays drafted.
				kept.DraftAllCards.clear();
				kept.DraftAllState->setText(draft_all_undo_words(aRemoved, aKept));
				kept.DraftAllState->show();
				refresh_draft_all(index);
			}
		});
	}

	void agent_tab_view::act_on_card(const std::uint64_t aCard, const agent_finding_card_action aAction)
	{
		const auto found = std::ranges::find(CardEntries, aCard, &card_entry::Id);
		if (found == CardEntries.end() || !alive()) {
			return;
		}
		auto& entry = *found;
		if (aAction == agent_finding_card_action::undo_dismiss) {
			// A dismissal made nothing, so taking it back is the card's alone.
			entry.State = agent_finding_card_state::open;
			show_card_state(entry);
			if (CardDispatch) {
				CardDispatch({ .Session = entry.Session, .Ordinal = entry.Ordinal, .Finding = entry.Finding, .Action = aAction });
			}
			return;
		}
		if (CardDispatch) {
			entry.State = aAction == agent_finding_card_action::dismiss ? agent_finding_card_state::dismissed : agent_finding_card_state::working;
			show_card_state(entry);
			CardDispatch({ .Session = entry.Session, .Ordinal = entry.Ordinal, .Finding = entry.Finding, .Action = aAction });
			return;
		}
		// Without a host the queue's own actions are asked, as before.
		const auto* const delivery = (FindingsShown ? &*FindingsShown : nullptr);
		if (delivery == nullptr || delivery->Session.value() != entry.Session) {
			return;
		}
		const auto queued = aAction == agent_finding_card_action::draft_comment ? finding_queue_action::convert_to_draft_comment
			: aAction == agent_finding_card_action::keep_local                  ? finding_queue_action::keep_local
																				: finding_queue_action::dismiss;
		act_on_finding(entry.Ordinal, queued);
		entry.State = aAction == agent_finding_card_action::draft_comment ? agent_finding_card_state::drafted
			: aAction == agent_finding_card_action::keep_local            ? agent_finding_card_state::noted
																		  : agent_finding_card_state::dismissed;
		show_card_state(entry);
	}

	void agent_tab_view::ask()
	{
		if (!alive()) {
			return;
		}
		const auto text = Composer->toPlainText().trimmed();
		// RFC-BPR-0125 (AC09). A suggested prompt sent as offered is never
		// read as `/model` or `/effort`: it is sent as text.
		const auto direct = SendingMacro && SendingMacro->SkillText;
		if (!direct && run_slash_command(text)) {
			Released = release_outcome::answered;
			return;
		}
		// RFC-BPR-0126 Q4/Q5 as answered: while a turn runs or messages wait,
		// a typed message is a follow-up (Queue by default, Steer by the
		// setting; Cmd+Return the other for one message).
		const auto typed = !SendingMacro && !SendingReturning && SendingExplain.isEmpty() && !SendingCheck && SendingSuggest.isEmpty() && !SendingPlace && !DraftedMacro && !Releasing;
		// AC10: the core decides, over the run the tab shows and the queue.
		const auto followUp = core::decide_follow_up({ .TurnShown = State == agent_tab_state::working, .QueueHolds = QueueOccupied, .Empty = text.isEmpty(), .SteerByDefault = FollowUpSteer, .Opposite = Opposite });
		if (typed && FollowUp && followUp != core::follow_up::send) {
			if (FollowUp(text, followUp == core::follow_up::steer)) {
				Composer->clear();
				return;
			}
		}
		Notice->hide();
		hide_send_refusal();
		// [[BPR-1817]]. Asked of the core before anything is sent: a send
		// it refuses here is said here, never dropped by a disabled action.
		RefusalsSeen = Run.Refusals;
		if (const auto refused = core::decide_agent_send(send_facts(text.isEmpty())); refused != core::agent_send_refusal::none) {
			refuse_send(refused);
			return;
		}
		// [[BPR-2002]], RFC-BPR-0102. The core decides what the question is
		// about from what the reviewer did: a suggestion's own subject, the
		// attached lines, or else the pull request.
		// RFC-BPR-0125 (Q2, AC10). A drafted suggested prompt, its chip still
		// in the field, keeps its subject and kind; its edited words are the
		// reviewer's, so skills are read from all of them.
		const auto drafted = !SendingMacro && !SendingReturning && DraftedMacro.has_value();
		if (drafted) {
			SendingMacro            = DraftedMacro;
			SendingMacro->SkillText = std::nullopt;
		}
		const auto context = current_suggestion_context();
		const auto facts   = core::agent_question_facts{
			.LinesAttached        = lines_attached(),
			.LinesSelected        = context.Lines.has_value(),
			.ConversationAttached = ConversationShown.has_value() && !ConversationShown->Check,
			.CheckAttached        = (ConversationShown.has_value() && ConversationShown->Check) || SendingCheck,
			.Suggested            = SendingMacro ? SendingMacro->Subject : std::nullopt,
			.Review               = SendingMacro && SendingMacro->Review,
			.OpenFile             = context.OpenFile.toStdString(),
			.Returning            = SendingReturning,
			.Explain              = SendingExplain.toStdString(),
			.SuggestChange        = SendingSuggest.toStdString(),
		};
		LastQuestion = core::decide_agent_question(facts);
		if (!LastQuestion) {
			// Not offered as it stands; sent as a question about the pull
			// request rather than refused after the press.
			LastQuestion = core::decide_agent_question(core::agent_question_facts{ .ConversationAttached = facts.ConversationAttached, .CheckAttached = facts.CheckAttached });
		}
		// [[BPR-2227]], RFC-BPR-0129 (AC03). A suggested prompt's Result goes
		// with it, so its contract rides the turn.
		if (LastQuestion && SendingMacro) {
			LastQuestion->Result = SendingMacro->Result;
		}
		Released = release_outcome::sent;
		send_question(Composer->toPlainText());
		if (drafted) {
			SendingMacro.reset();
		}
	}

	auto agent_tab_view::current_suggestion_context() const -> agent_suggestion_context
	{
		return SuggestionContext ? SuggestionContext() : agent_suggestion_context{ };
	}

	void agent_tab_view::present_lines_chip(const agent_suggestion_context& aContext)
	{
		if (LinesChip == nullptr || Context == nullptr) {
			return;
		}
		// A new selection attaches again; the same one stays as it was left.
		const auto seen = aContext.Lines ? std::optional{ std::pair{ aContext.OpenFile, *aContext.Lines } } : std::nullopt;
		if (seen != LinesSeen) {
			LinesSeen     = seen;
			LinesDetached = false;
		}
		const auto shown = lines_attached();
		if (shown) {
			const auto [first, last] = LinesSeen->second;
			const auto name          = LinesSeen->first.section(QLatin1Char{ '/' }, -1);
			const auto range         = first == last ? QString::number(first) : QStringLiteral("%1–%2").arg(first).arg(last);
			LinesText->setText(name.isEmpty() ? tr("Lines %1").arg(range) : QStringLiteral("%1 %2").arg(name, range));
		}
		LinesChip->setVisible(shown);
		Context->setEnabled(LinesSeen.has_value() && LinesDetached && !ConversationShown);
		if (!ConversationShown) {
			Composer->setPlaceholderText(shown ? tr("Ask about these lines…") : tr("Ask about this pull request…"));
		}
	}

	auto agent_tab_view::lines_attached() const -> bool { return LinesSeen.has_value() && !LinesDetached && !ConversationShown; }

	auto agent_tab_view::lines_chip_text() const -> QString { return LinesChip->isHidden() ? QString{ } : LinesText->text(); }

	void agent_tab_view::attach_lines()
	{
		LinesDetached = false;
		refresh_suggestions();
	}

	auto agent_tab_view::send_facts(const bool aMessageEmpty) const -> core::agent_send_facts
	{
		const auto required = continuation_required();
		return {
			.ReviewOpen = chat_sendable() || required,
			// After a refused question the card asks the same thing as
			// before one: the choice comes first there too, and a question
			// typed meanwhile stays in the field.
			.ContinuationRequired = required || revision_choice_waits(),
			.AgentChosen          = Run.Profile.has_value(),
			.AgentUnavailable     = !Run.UnavailableAgent.isEmpty(),
			.MessageEmpty         = aMessageEmpty,
			.InFlight             = State == agent_tab_state::working,
		};
	}

	auto agent_tab_view::agent_name() const -> QString
	{
		const auto unavailable = Run.UnavailableAgent;
		return unavailable.isEmpty() ? Run.Agent : unavailable;
	}

	auto agent_tab_view::send_blocked() const -> core::agent_send_refusal
	{
		// Only what stops the button itself; an empty field is said on a press.
		const auto refused = core::decide_agent_send(send_facts(false));
		return refused == core::agent_send_refusal::no_review || refused == core::agent_send_refusal::session_stale ? refused : core::agent_send_refusal::none;
	}

	void agent_tab_view::reveal_run_failure()
	{
		refresh();
		if (!alive() || Banner == nullptr || Banner->isHidden()) {
			return;
		}
		if (auto* const scroll = qobject_cast<QScrollArea*>(Viewport != nullptr ? Viewport->parentWidget() : nullptr); scroll != nullptr) {
			if (BannerDocked) {
				// A card on the question field is in view already. The turn
				// that says why is the thread's last: the thread goes to its
				// end, and follows from there.
				stick_to_bottom::attach(*scroll).pin();
			} else {
				scroll->ensureWidgetVisible(Banner);
			}
		}
		if (BannerFirst != nullptr && !BannerFirst->isHidden()) {
			BannerFirst->setFocus(Qt::OtherFocusReason);
		}
	}

	auto agent_tab_view::run_failure_words(const application::agent_run_outcome aOutcome, const QString& aAgent) -> QString
	{
		const auto agent = aAgent.isEmpty() ? tr("The agent") : aAgent;
		switch (aOutcome) {
		case application::agent_run_outcome::failed_to_start:         return tr("%1 didn't start.").arg(agent);
		case application::agent_run_outcome::nonzero_exit:            return tr("%1 exited with an error before answering.").arg(agent);
		case application::agent_run_outcome::protocol_failure:        return tr("%1 answered in a form this app can't read.").arg(agent);
		case application::agent_run_outcome::workspace_unavailable:   return tr("%1's workspace couldn't be made, so it didn't start.").arg(agent);
		case application::agent_run_outcome::private_storage_failure: return tr("Private history couldn't record the run, so %1 didn't start.").arg(agent);
		case application::agent_run_outcome::cancelled:               return tr("Stopped before %1 answered.").arg(agent);
		case application::agent_run_outcome::timeout:                 return tr("%1 ran out of time before answering.").arg(agent);
		case application::agent_run_outcome::stale_result:            return tr("The pull request moved on while %1 worked, so its answer was set aside.").arg(agent);
		case application::agent_run_outcome::success:                 return { };
		}
		return { };
	}

	auto agent_tab_view::send_refusal_words(const core::agent_send_refusal aRefusal, const QString& aAgent) -> QString
	{
		const auto agent = aAgent.isEmpty() ? tr("The agent") : aAgent;
		switch (aRefusal) {
		case core::agent_send_refusal::none:                     return { };
		case core::agent_send_refusal::no_review:                return tr("Open a pull request's changes to ask an agent about them.");
		case core::agent_send_refusal::no_agent:                 return tr("Choose an agent in the agent menu, then send.");
		case core::agent_send_refusal::empty_message:            return tr("Type a question, then send.");
		case core::agent_send_refusal::request_in_flight:        return tr("%1 is still answering. Wait for its answer, or stop it and send again.").arg(agent);
		case core::agent_send_refusal::session_stale:            return tr("The pull request has moved on. Choose Continue or New session, then send.");
		case core::agent_send_refusal::agent_unknown:            return tr("%1 is no longer set up. Choose another agent, or add it again in Settings › Agents.").arg(agent);
		case core::agent_send_refusal::host_not_mapped:          return host_not_mapped_words();
		case core::agent_send_refusal::agent_forbidden_on_host:  return tr("%1 isn't allowed for this pull request's server. Choose an agent the server allows.").arg(agent);
		case core::agent_send_refusal::agent_not_required_one:   return tr("This pull request's server requires a different agent. Choose it in the agent menu.");
		case core::agent_send_refusal::session_profile_mismatch: return tr("This conversation is with another agent. Choose New session in History to ask %1.").arg(agent);
		case core::agent_send_refusal::selection_required:       return tr("Select the lines to ask about in the diff, then send.");
		case core::agent_send_refusal::unknown_action:           return tr("This question can't be asked here.");
		case core::agent_send_refusal::scope_invalid:            return tr("What this question is about is no longer in the review. Choose its context again.");
		case core::agent_send_refusal::private_context_refused:  return tr("The local comments or draft chosen belong to another conversation. Choose them again.");
		case core::agent_send_refusal::launch_refused:           return tr("%1 didn't start.").arg(agent);
		case core::agent_send_refusal::agent_unavailable:        return tr("%1 isn't available. Choose an agent in the agent menu, then send.").arg(agent);
		}
		return { };
	}

	namespace {
		/// The launch path's own refusals, which arrive as its stable names,
		/// said as the composer says the core's.
		[[nodiscard]] auto launch_refusal_of(const QString& aReason) -> std::optional<core::agent_send_refusal>
		{
			const auto has = [&aReason](const char* aName) { return aReason.contains(QLatin1String{ aName }); };
			if (has("already_running")) {
				return core::agent_send_refusal::request_in_flight;
			}
			if (has("profile_forbidden_on_host")) {
				return core::agent_send_refusal::agent_forbidden_on_host;
			}
			if (has("host_not_mapped")) {
				return core::agent_send_refusal::host_not_mapped;
			}
			if (has("profile_not_required_one")) {
				return core::agent_send_refusal::agent_not_required_one;
			}
			if (has("profile_unknown") || has("profile_invalid")) {
				return core::agent_send_refusal::agent_unknown;
			}
			if (has("selection_required")) {
				return core::agent_send_refusal::selection_required;
			}
			if (has("session_profile_mismatch")) {
				return core::agent_send_refusal::session_profile_mismatch;
			}
			return std::nullopt;
		}
	} // namespace

	void agent_tab_view::present_skills(std::vector<core::skill_entry> aSkills)
	{
		if (SkillCompletion != nullptr) {
			SkillCompletion->present(std::move(aSkills));
		}
	}

	void agent_tab_view::refuse_send(core::agent_send_refusal aRefusal, const QString& aDetail)
	{
		if (!alive() || aRefusal == core::agent_send_refusal::none) {
			return;
		}
		// RFC-BPR-0117. An Explain this file refused says so on its card.
		const auto explained = !SendingExplain.isEmpty() ? SendingExplain : PendingExplain;
		PendingExplain.clear();
		PendingCheck = false;
		// RFC-BPR-0118. So does a Suggest the change, in its panel.
		const auto suggested = !SendingSuggest.isEmpty() || !PendingSuggest.isEmpty();
		PendingSuggest.clear();
		const auto placing = SendingPlace || PendingPlace;
		PendingPlace       = false;
		// Refused: the question stays in the field, and no turn waits for it.
		PendingDeclared.clear();
		PendingQuestion.reset();
		PendingAbout.reset();
		PendingDraftTarget.reset();
		PendingReview = false;
		auto detail   = aDetail.trimmed();
		if (aRefusal == core::agent_send_refusal::launch_refused && !detail.isEmpty()) {
			if (const auto known = launch_refusal_of(detail)) {
				aRefusal = *known;
				detail.clear();
			}
		}
		// The host's words, with its stable names made readable.
		detail.replace(QLatin1Char{ '_' }, QLatin1Char{ ' ' });
		const auto notice = core::plan_send_refused_notice(send_refusal_words(aRefusal, agent_name()).toStdString(), detail.toStdString());
		const auto text   = QString::fromStdString(notice.Words);
		if (!explained.isEmpty() && ExplainObserver) {
			ExplainObserver(explain_file_progress{ .Path = explained, .Turn = Turns.size(), .Ending = text, .Answered = false });
		}
		if (suggested && SuggestObserver) {
			SuggestObserver(suggest_change_turn{ .Turn = Turns.size(), .Ended = true, .Answered = false, .Ending = text });
		}
		if (placing && PlaceObserver) {
			PlaceObserver(suggest_change_turn{ .Turn = Turns.size(), .Ended = true, .Answered = false, .Ending = text });
		}
		ShownRefusal = aRefusal;
		Refusal->present(notice);
		RefusalText->setAccessibleName(text);
		auto alert = QAccessibleEvent{ RefusalText, QAccessible::Alert };
		QAccessible::updateAccessibility(&alert);
	}

	void agent_tab_view::hide_send_refusal()
	{
		ShownRefusal = core::agent_send_refusal::none;
		if (Refusal != nullptr) {
			Refusal->hide();
		}
	}

	auto agent_tab_view::send_refusal_text() const -> QString { return Refusal != nullptr && !Refusal->isHidden() ? RefusalText->text() : QString{ }; }

	void agent_tab_view::present_run_settings(std::vector<agent_run_settings> aSettings)
	{
		RunSettingsSource->present(std::move(aSettings));
		present_review_scope();
	}

	void agent_tab_view::set_run_settings_dispatch(agent_run_settings_dispatch aDispatch) { RunSettingsDispatch = std::move(aDispatch); }

	auto agent_tab_view::current_run_settings() const -> const agent_run_settings* { return RunSettingsSource->current(); }

	void agent_tab_view::present_run_settings_button()
	{
		RunSettingsSource->refresh();
		present_review_scope();
	}

	auto agent_tab_view::choose_agent(const std::uint64_t aProfile) -> bool
	{
		if (!alive() || State == agent_tab_state::working) {
			return false;
		}
		if (!Intents.ChooseAgent || !Intents.ChooseAgent(aProfile)) {
			return false;
		}
		present_run_settings_button();
		return true;
	}

	auto agent_tab_view::run_slash_command(const QString& aText) -> bool
	{
		if (!aText.startsWith(QLatin1Char{ '/' })) {
			return false;
		}
		const auto words   = aText.mid(1).split(QLatin1Char{ ' ' }, Qt::SkipEmptyParts);
		const auto command = words.isEmpty() ? QString{ } : words.front().toLower();
		if (command != QStringLiteral("model") && command != QStringLiteral("effort")) {
			return false;
		}
		const auto* const settings = current_run_settings();
		const auto        isModel  = command == QStringLiteral("model");
		Notice->show();
		if (settings == nullptr || (isModel ? !settings->ModelChoosable : !settings->EffortChoosable)) {
			Notice->setText(isModel ? tr("This agent chooses its own model.") : tr("This agent has no effort setting."));
			return true;
		}
		if (words.size() < 2) {
			if (Intents.OpenRunSettings) {
				Intents.OpenRunSettings();
			}
			Notice->setText(isModel ? tr("Choose a model, or type /model NAME.") : tr("Choose an effort, or type /effort LEVEL."));
			return true;
		}
		auto value = words.at(1).toStdString();
		if (value == "default") {
			value.clear();
		}
		// An effort is one the harness offers, as its menu lists them.
		const auto offered = isModel || value.empty() || settings->Efforts.empty() || std::ranges::contains(settings->Efforts, value);
		const auto taken   = offered && RunSettingsDispatch && (isModel ? RunSettingsDispatch(settings->Profile, value, std::nullopt) : RunSettingsDispatch(settings->Profile, std::nullopt, value));
		if (!taken) {
			Notice->setText(isModel ? tr("%1 isn't a model name the agent takes.").arg(words.at(1)) : tr("%1 isn't an effort this agent takes. It takes %2.").arg(words.at(1), QString::fromStdString([&settings] {
																																									  auto list = std::string{ };
																																									  for (const auto& effort : settings->Efforts) {
																																										  list += (list.empty() ? "" : ", ") + effort;
																																									  }
																																									  return list;
																																								  }())));
			return true;
		}
		Composer->clear();
		Notice->setText(isModel ? (value.empty() ? tr("The next question runs on the agent's own model.") : tr("The next question runs on %1.").arg(QString::fromStdString(value)))
								: (value.empty() ? tr("The next question runs at the agent's own effort.") : tr("The next question runs at %1 effort.").arg(QString::fromStdString(value))));
		return true;
	}

	auto agent_tab_view::eventFilter(QObject* aWatched, QEvent* aEvent) -> bool
	{
		// The log wraps again at the card's new width.
		if (aEvent->type() == QEvent::Resize && aWatched == Log) {
			fit_log();
		}
		// A resize, or a control in the field changing its size (the
		// picker's words, the scope's, the picker shown or hidden).
		if ((aEvent->type() == QEvent::Resize || aEvent->type() == QEvent::LayoutRequest) && aWatched == Field) {
			return false;
		}
		// [[BPR-2059]]. A card's Markdown text takes the height its new width needs.
		if (aEvent->type() == QEvent::Resize && aWatched->property("agentCardText").toBool()) {
			if (auto* const view = dynamic_cast<markdown_body_view*>(aWatched); view != nullptr && static_cast<QResizeEvent*>(aEvent)->size().width() != static_cast<QResizeEvent*>(aEvent)->oldSize().width()) {
				fit_card_text(*view);
			}
			return false;
		}
		if (aEvent->type() == QEvent::MouseButtonRelease && aWatched->objectName() == QStringLiteral("agentFindingCard")) {
			const auto id    = static_cast<std::uint64_t>(aWatched->property("agentFindingCard").toULongLong());
			const auto found = std::ranges::find(CardEntries, id, &card_entry::Id);
			// Its lines are shown while its delivery is the one the queue holds.
			if (const auto* const delivery = (FindingsShown ? &*FindingsShown : nullptr); found != CardEntries.end() && delivery != nullptr && delivery->Session.value() == found->Session) {
				act_on_finding(found->Ordinal, finding_queue_action::open_evidence);
			}
			for (const auto& entry : CardEntries) {
				if (entry.Widget != nullptr) {
					static_cast<rounded*>(entry.Widget.data())->Selected = entry.Widget == aWatched;
					entry.Widget->update();
				}
			}
			return true;
		}
		return QWidget::eventFilter(aWatched, aEvent);
	}

	void agent_tab_view::showEvent(QShowEvent* aEvent)
	{
		QWidget::showEvent(aEvent);
		if (FirstShown) {
			const auto observer = std::exchange(FirstShown, { });
			observer();
		}
		refresh();
	}

	void agent_tab_view::look_for_agents()
	{
		if (FirstShown) {
			const auto observer = std::exchange(FirstShown, { });
			observer();
		}
	}

	void agent_tab_view::set_first_shown(std::function<void()> aObserver)
	{
		FirstShown = std::move(aObserver);
		if (FirstShown && isVisible()) {
			const auto observer = std::exchange(FirstShown, { });
			observer();
		}
	}

	void agent_tab_view::changeEvent(QEvent* aEvent)
	{
		QWidget::changeEvent(aEvent);
		if (aEvent->type() == QEvent::PaletteChange && Empty != nullptr) {
			repaint_glyphs();
			rebuild_findings();
		}
	}

	void agent_tab_view::repaint_glyphs()
	{
		// [[BPR-1773]], owner look 2026-10-27 ("The copy to clipboard icon is
		// nearly unseeable on dark mode"). A glyph is painted in the ink of
		// the palette it was made with, so a theme change paints each again.
		Header->repaint_glyphs();
		ConversationClose->setIcon(drawer_icon(drawer_glyph::close, palette()));
		LinesClose->setIcon(drawer_icon(drawer_glyph::close, palette()));
		Context->setIcon(drawer_icon(drawer_glyph::plus, palette()));
		SuggestionsMenu->setIcon(drawer_icon(drawer_glyph::agent, palette()));
		if (auto* const introIcon = EmptyIntro->findChild<QLabel*>(QStringLiteral("agentEmptyIcon"))) {
			introIcon->setPixmap(drawer_icon(drawer_glyph::agent, palette()).pixmap(32, 32));
		}
		// The prompt turns' glyphs follow the palette; the composer draws
		// Send and Stop itself, and the transcript each turn's Copy and
		// recovery.
		for (auto* const glyph : findChildren<QLabel*>(QStringLiteral("agentTurnPromptGlyph"))) {
			glyph->setPixmap(agent_glyph(palette()).pixmap(QSize{ 14, 14 }));
		}
	}
} // namespace bpr::qt
