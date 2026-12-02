#include "bpr/qt/item_side_chat.hpp"

#include "agent_card_frame.hpp"
#include "side_chat_parts.hpp"
#include "wrapping_row.hpp"

#include "bpr/qt/resize_handle_cursor.hpp"

#include "bpr/core/chat_header.hpp"
#include "bpr/core/chat_notice.hpp"
#include "bpr/core/epoch_model.hpp"
#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/agent_run_status.hpp"
#include "bpr/qt/chat_transcript_view.hpp"
#include "bpr/qt/markdown_body_view.hpp"
#include "bpr/qt/quiet_push_button.hpp"
#include "bpr/qt/skill_completer.hpp"
#include "bpr/qt/tour_agent_panel.hpp"
#include "bpr/qt/tour_side_chat.hpp"

#include <QAccessible>
#include <QAction>
#include <QCheckBox>
#include <QClipboard>
#include <QEvent>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QResizeEvent>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <utility>

namespace bpr::qt {
	namespace {
		using side_chat::quiet;
		using side_chat::small;
		using side_chat::words;

		[[nodiscard]] auto place_words(const core::follow_up_subject& aSubject) -> QString
		{
			if (aSubject.Path.empty()) {
				return QObject::tr("the pull request");
			}
			auto file = QString::fromStdString(aSubject.Path).section(QLatin1Char{ '/' }, -1);
			if (aSubject.First == 0U) {
				return file;
			}
			if (aSubject.Last <= aSubject.First) {
				return QStringLiteral("%1:%2").arg(file).arg(aSubject.First);
			}
			return QStringLiteral("%1:%2–%3").arg(file).arg(aSubject.First).arg(aSubject.Last);
		}

		/// \brief [[BPR-2333]]. The column's left-edge seam: dragging it left
		/// widens the column, a double-click returns it to the default width.
		class side_chat_width_handle final : public QWidget
		{
		public:
			explicit side_chat_width_handle(item_side_chat& aChat)
				: QWidget{ &aChat }
				, Chat{ aChat }
			{
				setObjectName(QStringLiteral("itemSideChatResizeHandle"));
				setAccessibleName(QObject::tr("Resize the side chat"));
				setToolTip(QObject::tr("Drag to resize the side chat; double-click for its default width"));
				setCursor(Qt::SizeHorCursor);
				setAttribute(Qt::WA_Hover, true);
				hold_resize_cursor(*this);
			}

			/// Wide enough to aim at, from the font so it scales with it.
			[[nodiscard]] auto sizeHint() const -> QSize override { return { std::max(6, fontMetrics().lineSpacing() / 3), 0 }; }

		protected:
			void mousePressEvent(QMouseEvent* aEvent) override
			{
				if (aEvent->button() != Qt::LeftButton) {
					QWidget::mousePressEvent(aEvent);
					return;
				}
				Origin = aEvent->globalPosition().x();
				Start  = Chat.width();
				aEvent->accept();
			}
			void mouseMoveEvent(QMouseEvent* aEvent) override
			{
				if (!Origin || (aEvent->buttons() & Qt::LeftButton) == 0) {
					QWidget::mouseMoveEvent(aEvent);
					return;
				}
				// The seam is the column's left edge: left makes it wider.
				Chat.setFixedWidth(std::clamp(Start + static_cast<int>(std::lround(*Origin - aEvent->globalPosition().x())), item_side_chat::minimum_column_width, Chat.maximum_width()));
				aEvent->accept();
			}
			void mouseReleaseEvent(QMouseEvent* aEvent) override
			{
				if (!Origin || aEvent->button() != Qt::LeftButton) {
					QWidget::mouseReleaseEvent(aEvent);
					return;
				}
				Origin.reset();
				const auto chosen = Chat.width();
				Chat.setMinimumWidth(item_side_chat::minimum_column_width);
				Chat.setMaximumWidth(QWIDGETSIZE_MAX);
				Chat.resize_to(chosen);
				aEvent->accept();
			}
			void mouseDoubleClickEvent(QMouseEvent* aEvent) override
			{
				if (aEvent->button() == Qt::LeftButton) {
					Chat.reset_width();
					aEvent->accept();
					return;
				}
				QWidget::mouseDoubleClickEvent(aEvent);
			}

		private:
			item_side_chat&       Chat;
			std::optional<double> Origin;
			int                   Start = 0;
		};

		/// What the item is, as the top of the chat names it before quoting it.
		[[nodiscard]] auto item_heading(const core::follow_up_subject_kind aKind) -> QString
		{
			switch (aKind) {
			case core::follow_up_subject_kind::suggested_comment: return QObject::tr("The suggested comment");
			case core::follow_up_subject_kind::draft:             return QObject::tr("Your draft");
			case core::follow_up_subject_kind::thread:            return QObject::tr("The conversation");
			}
			return { };
		}

		[[nodiscard]] auto invite_words(const core::follow_up_subject& aSubject) -> QString
		{
			switch (aSubject.Kind) {
			case core::follow_up_subject_kind::suggested_comment:
				// [[BPR-2465]]. A report's finding can be moved and changed.
				return aSubject.Finding ? QObject::tr("Ask about this finding, or ask the agent to move it, change it or rewrite its comment.") : QObject::tr("Ask about this finding, or ask the agent to rewrite its comment.");
			case core::follow_up_subject_kind::draft: return QObject::tr("Ask about your draft, or ask the agent to update it.");
			case core::follow_up_subject_kind::thread:
				return aSubject.Replies ? QObject::tr("Ask about this conversation, or ask the agent to draft your reply.") : QObject::tr("Ask about this conversation.");
			}
			return { };
		}

		[[nodiscard]] auto placeholder_words(const core::follow_up_subject_kind aKind) -> QString
		{
			switch (aKind) {
			case core::follow_up_subject_kind::suggested_comment: return QObject::tr("Ask about this finding");
			case core::follow_up_subject_kind::draft:             return QObject::tr("Ask about your draft");
			case core::follow_up_subject_kind::thread:            return QObject::tr("Ask about this conversation");
			}
			return { };
		}

		[[nodiscard]] auto proposal_words(const core::follow_up_apply aApply) -> QString
		{
			switch (aApply) {
			case core::follow_up_apply::update_suggestion: return QObject::tr("Proposed suggested comment");
			case core::follow_up_apply::update_draft:      return QObject::tr("Proposed draft");
			case core::follow_up_apply::draft_reply:       return QObject::tr("Proposed reply");
			case core::follow_up_apply::edit_finding:      return QObject::tr("Proposed change");
			}
			return { };
		}

		[[nodiscard]] auto item_words(const core::follow_up_subject& aSubject) -> QString
		{
			if (aSubject.Kind != core::follow_up_subject_kind::thread) {
				return QString::fromStdString(aSubject.Text);
			}
			auto lines = QStringList{ };
			for (const auto& post : aSubject.Thread) {
				lines << QStringLiteral("%1: %2").arg(post.Author.empty() ? QObject::tr("Someone") : QString::fromStdString(post.Author), QString::fromStdString(post.Body).trimmed());
			}
			return lines.join(QStringLiteral("\n\n"));
		}
	} // namespace

	auto item_chat_apply_words(const core::follow_up_apply aApply) -> QString { return QString::fromStdString(core::follow_up_apply_words(aApply)); }

	auto item_chat_refusal_words(const core::follow_up_refusal aRefusal) -> QString
	{
		switch (aRefusal) {
		case core::follow_up_refusal::none:            return { };
		case core::follow_up_refusal::busy:            return QObject::tr("The agent is still answering. Wait for it, or press Stop.");
		case core::follow_up_refusal::empty_question:  return QObject::tr("Write a question first.");
		case core::follow_up_refusal::not_offered:     return QObject::tr("That cannot be applied to this item.");
		case core::follow_up_refusal::too_many_rounds: return QObject::tr("This session is as long as one item's chat keeps. Apply what it settled, or choose New session in History.");
		case core::follow_up_refusal::stale:           return QObject::tr("That proposal is no longer the one shown. Nothing changed.");
		case core::follow_up_refusal::no_proposal:     return QObject::tr("There is no proposal to use.");
		case core::follow_up_refusal::empty_answer:    return QObject::tr("The agent answered nothing. Nothing changed.");
		case core::follow_up_refusal::unchanged:       return QObject::tr("The agent proposed the same text. Nothing changed.");
		case core::follow_up_refusal::too_long:        return QObject::tr("The agent's text is longer than GitHub keeps. Nothing changed.");
		case core::follow_up_refusal::target_changed:  return QObject::tr("The text changed since the agent proposed this. Nothing was replaced; ask for the update again.");
		case core::follow_up_refusal::failed:          return QObject::tr("The agent did not answer. Nothing changed.");
		}
		return { };
	}

	auto item_chat_edit_refusal_words(const core::finding_edit_refusal aRefusal) -> QString
	{
		switch (aRefusal) {
		case core::finding_edit_refusal::none:                return { };
		case core::finding_edit_refusal::unreadable:          return QObject::tr("The agent tried to propose a change, but it could not be read. Nothing changed; ask again.");
		case core::finding_edit_refusal::nothing_changes:     return QObject::tr("The agent proposed the finding as it already is. Nothing changed.");
		case core::finding_edit_refusal::too_long:            return QObject::tr("The agent's change is longer than a finding keeps. Nothing changed.");
		case core::finding_edit_refusal::bad_place:           return QObject::tr("The agent named a place that is not a file and its lines. Nothing changed.");
		case core::finding_edit_refusal::stale:               return QObject::tr("That proposal is no longer the one shown. Nothing changed.");
		case core::finding_edit_refusal::no_proposal:         return QObject::tr("There is no proposed change to apply.");
		case core::finding_edit_refusal::nothing_chosen:      return QObject::tr("Choose the finding, its comment or both to apply the change to.");
		case core::finding_edit_refusal::target_changed:      return QObject::tr("The finding changed since the agent proposed this. Nothing was applied; ask for the change again.");
		case core::finding_edit_refusal::not_in_pull_request: return QObject::tr("That file is not one this pull request changes, so the finding cannot go there. Nothing changed.");
		case core::finding_edit_refusal::no_such_line:        return QObject::tr("The file has no such line at the revision under review. Nothing changed.");
		case core::finding_edit_refusal::reading:             return QObject::tr("The file's lines are still being read. Apply again in a moment.");
		}
		return { };
	}

	namespace {
		/// A place as a card names it: the file's name and its lines.
		[[nodiscard]] auto edit_place_words(const core::finding_place& aPlace) -> QString
		{
			if (aPlace.Path.empty()) {
				return QObject::tr("The pull request");
			}
			const auto file = QString::fromStdString(aPlace.Path).section(QLatin1Char{ '/' }, -1);
			if (aPlace.First == 0U) {
				return QString{ file };
			}
			return aPlace.Last <= aPlace.First ? QStringLiteral("%1:%2").arg(file).arg(aPlace.First) : QStringLiteral("%1:%2\u2013%3").arg(file).arg(aPlace.First).arg(aPlace.Last);
		}

		[[nodiscard]] auto edit_lines_words(const core::finding_place& aPlace) -> QString
		{
			return aPlace.Last <= aPlace.First ? QObject::tr("line %1").arg(aPlace.First) : QObject::tr("lines %1 to %2").arg(aPlace.First).arg(aPlace.Last);
		}
	} // namespace

	auto item_chat_target_words(const core::finding_edit_proposal& aProposal) -> QString
	{
		if (!aProposal.Changes.Place) {
			return { };
		}
		const auto& place  = aProposal.After.Place;
		const auto& target = aProposal.Target;
		switch (target.Standing) {
		case core::finding_target_standing::attachable: return QObject::tr("GitHub can attach a comment to %1.").arg(edit_lines_words(place));
		case core::finding_target_standing::unattachable:
			if (target.Placement == core::github_diff_placement::range_outside_diff) {
				return QObject::tr("GitHub can't attach a comment to these lines: some of them are not near a change. You can still move the finding there; its draft will say so and offer its fixes.");
			}
			return target.Nearest ? QObject::tr("GitHub can't attach a comment to %1: no change in this pull request is near it. The nearest line it takes is %2. You can still move the finding here; its draft will offer Move, Place nearby and Post on file.")
										.arg(edit_lines_words(place))
										.arg(*target.Nearest)
								  : QObject::tr("GitHub can't attach a comment to %1: no change in this pull request is near it. You can still move the finding here; its draft will offer Place nearby and Post on file.").arg(edit_lines_words(place));
		case core::finding_target_standing::file:       return QObject::tr("A finding on the file, with no line: its comment is kept locally, not drafted on a line.");
		case core::finding_target_standing::unverified: return QObject::tr("This file's lines could not be checked against GitHub's diff. The line is checked when its comment is drafted.");
		case core::finding_target_standing::reading:    return QObject::tr("Checking the file's lines\u2026");
		case core::finding_target_standing::refused:
			switch (target.Refusal) {
			case core::finding_target_refusal::not_in_pull_request: return QObject::tr("%1 is not a file this pull request changes, so the finding cannot go there.").arg(QString::fromStdString(place.Path));
			case core::finding_target_refusal::no_such_line:        {
				const auto file = QString::fromStdString(place.Path).section(QLatin1Char{ '/' }, -1);
				return target.HeadLines == 1U ? QObject::tr("%1 has 1 line at the revision under review, so it has no %2.").arg(file, edit_lines_words(place))
											  : QObject::tr("%1 has %2 lines at the revision under review, so it has no %3.").arg(file).arg(target.HeadLines).arg(edit_lines_words(place));
			}
			case core::finding_target_refusal::bad_place:
			case core::finding_target_refusal::none:      break;
			}
			return QObject::tr("That is not a place a finding can go.");
		}
		return { };
	}

	namespace {
		/// The header's first line: what kind of item the chat is about.
		[[nodiscard]] auto subject_kind_words(const core::follow_up_subject_kind aKind) -> QString
		{
			switch (aKind) {
			case core::follow_up_subject_kind::suggested_comment: return QObject::tr("Suggested comment");
			case core::follow_up_subject_kind::draft:             return QObject::tr("Your draft");
			case core::follow_up_subject_kind::thread:            return QObject::tr("Conversation");
			}
			return { };
		}

		/// The header's second line: the item's file and lines, as the
		/// tour's chat writes a stop's.
		[[nodiscard]] auto subject_place_words(const core::follow_up_subject& aSubject) -> QString
		{
			if (aSubject.Path.empty()) {
				return QObject::tr("The pull request");
			}
			const auto file = QString::fromStdString(aSubject.Path).section(QLatin1Char{ '/' }, -1);
			if (aSubject.First == 0U) {
				return QString{ file };
			}
			return aSubject.Last <= aSubject.First ? QObject::tr("%1, line %2").arg(file).arg(aSubject.First) : QObject::tr("%1, lines %2 to %3").arg(file).arg(aSubject.First).arg(aSubject.Last);
		}
	}

	auto item_chat_subject_words(const core::follow_up_subject& aSubject) -> QString
	{
		switch (aSubject.Kind) {
		case core::follow_up_subject_kind::suggested_comment: return QObject::tr("Suggested comment at %1").arg(place_words(aSubject));
		case core::follow_up_subject_kind::draft:             return QObject::tr("Your draft at %1").arg(place_words(aSubject));
		case core::follow_up_subject_kind::thread:            return QObject::tr("Conversation at %1").arg(place_words(aSubject));
		}
		return { };
	}

	item_side_chat::item_side_chat(QWidget* const aParent)
		: QWidget{ aParent }
	{
		setObjectName(QStringLiteral("itemSideChat"));
		setAccessibleName(tr("Side chat with the agent about one review item"));
		setMinimumWidth(minimum_column_width);
		// [[BPR-2333]]. The page beside it bounds its width; a page resize
		// asks the layout for the column's width again.
		Page = aParent;
		if (aParent != nullptr) {
			aParent->installEventFilter(this);
		}
		auto* const column = new QVBoxLayout{ this };
		column->setContentsMargins(10, 8, 10, 10);
		column->setSpacing(6);

		// The header (RFC-BPR-0130, header A): the one row every chat with
		// an agent wears. Here it is the kind of item and its place, Show,
		// History and close. Stage 7 (owner, 2026-11-25: "sure seems like
		// they should right"): an item's chat keeps sessions, so core gives
		// it History, with Copy conversation in it, as a tour part's chat has;
		// the agent's glyph that stood before the subject is gone (the seam
		// down the column's edge says whose column it is).
		Header = new chat_header_view{ {
										   .Row     = QStringLiteral("itemSideChatHeader"),
										   .Subject = QStringLiteral("itemSideChatSubject"),
										   .Place   = QStringLiteral("itemSideChatQuote"),
										   .Show    = QStringLiteral("itemSideChatShow"),
										   .History = QStringLiteral("itemSideChatHistory"),
										   .Copy    = QStringLiteral("itemSideChatCopy"),
										   .Close   = QStringLiteral("itemSideChatClose"),
										   .Expand  = QStringLiteral("itemSideChatExpand"),
									   },
									   this };
		Header->set_tips({
			.Show  = tr("Show the item's place in the code"),
			.Close = tr("Close the chat. It is kept; asking about the item again opens it."),
		});
		Header->set_dispatch({
			.Show             = [this] {
				if (Shown && Intents.Reveal) {
					Intents.Reveal(Shown->Subject);
				} },
			.CopyConversation = [this] {
				if (auto* const clipboard = QGuiApplication::clipboard(); clipboard != nullptr) {
					clipboard->setText(chat_text());
				} },
			.Close            = [this] { set_column_open(false); },
		});
		ShowItem    = Header->show_button();
		CopyChat    = Header->copy_tool();
		ClosePane   = Header->close_tool();
		HistoryTool = Header->history_tool();
		column->addWidget(Header);
		// Everything under the header row, which an expanded chat holds to a
		// readable measure while the row keeps the column's width.
		auto* const body  = new QWidget{ this };
		auto* const under = new QVBoxLayout{ body };
		body->setObjectName(QStringLiteral("itemSideChatBody"));
		under->setContentsMargins(0, 0, 0, 0);
		under->setSpacing(column->spacing());
		column->addWidget(body, 1);
		Header->set_measured_body(body);
		// The one History menu, the Agent tab's and the tour chat's: New
		// session first, the item's sessions (rename, delete, and their turns
		// and cost under the i), Delete all sessions…, Copy conversation and
		// the revision read.
		HistoryMenu        = new chat_history_menu{ core::chat_history_kind::review_item, *this, *HistoryTool, QStringLiteral("itemChat") };
		const auto history = [this](std::optional<std::string> aChoice) {
			if (Shown && Intents.History) {
				Intents.History(std::move(aChoice));
			}
		};
		HistoryMenu->set_dispatch({
			.AboutToShow      = [history] { history(std::nullopt); },
			.NewSession       = [history] { history(std::string{ }); },
			.Open             = [history](const std::string& aId) { history(aId); },
			.CarryOver        = [history](const std::string& aId) { history("replay:" + aId); },
			.ViewOther        = { },
			.Edit             = [this](const std::string& aId, std::optional<std::string> aName) {
                if (Shown && Intents.EditSession) {
                    Intents.EditSession(aId, std::move(aName));
                } },
			.CopyConversation = [this] {
                if (auto* const clipboard = QGuiApplication::clipboard(); clipboard != nullptr) {
                    clipboard->setText(chat_text());
                } },
			.ShowEveryRun     = { },
			.ResetAgents      = { },
		});
		// What History offers is core's, from what this chat is doing when asked.
		HistoryMenu->set_state_source([this] {
			return chat_history_menu::chat_state{
				.AgentReady  = Shown.has_value() && !Agent.isEmpty(),
				.Closed      = !Shown.has_value(),
				.Running     = Running,
				.Busy        = false,
				.ShownTurns  = Shown ? Shown->Rounds.size() : 0U,
				.Pinned      = RevisionStale,
				.EveryRun    = false,
				.ResetAgents = false,
				.Agent       = Agent,
			};
		});

		// The chat (RFC-BPR-0130 stage 3): the one transcript, the item it is
		// about quoted at its top, each round a turn, a proposal its own turn's
		// attachment.
		Transcript = new chat_transcript_view{ {
												   .Scroll       = QStringLiteral("itemSideChatScroll"),
												   .Bubble       = QStringLiteral("itemSideChatBubble"),
												   .Question     = QStringLiteral("itemSideChatQuestion"),
												   .Steered      = QStringLiteral("itemSideChatSteered"),
												   .Reply        = QStringLiteral("itemSideChatReply"),
												   .Failure      = QStringLiteral("itemSideChatFailure"),
												   .Ending       = QStringLiteral("itemSideChatEnding"),
												   .CopyReply    = QStringLiteral("itemSideChatCopyReply"),
												   .Resend       = QStringLiteral("itemSideChatResend"),
												   .Delete       = QStringLiteral("itemSideChatDelete"),
												   .QuestionNote = QStringLiteral("itemSideChatQuestionNote"),
												   .Activity     = QStringLiteral("itemSideChatActivity"),
											   },
											   this };
		Transcript->set_parts({
			.DressReader =
				[this](markdown_body_view& aReader) {
					if (CodeDispatch) {
						aReader.set_code_syntax_dispatch(CodeDispatch);
					}
				},
			.MakeAttachment =
				[this](const core::chat_turn& /*aTurn*/, const core::chat_attachment& aAttachment, QWidget* aHolder) -> QWidget* {
				// [[BPR-2465]]. A proposed change to the finding itself.
				if (const auto* const edit = std::get_if<core::chat_finding_edit_proposal>(&aAttachment.Payload); edit != nullptr) {
					return make_edit_proposal(*edit, aHolder);
				}
				const auto* const proposal = std::get_if<core::chat_follow_up_proposal>(&aAttachment.Payload);
				return proposal != nullptr ? make_proposal(*proposal, aHolder) : nullptr;
			},
			.Act = { },
		});
		auto* const item   = new QWidget{ Transcript->widget() };
		auto* const inItem = new QVBoxLayout{ item };
		item->setObjectName(QStringLiteral("itemSideChatItem"));
		inItem->setContentsMargins(0, 0, 0, 0);
		inItem->setSpacing(2);
		ItemHeading = quiet(small(words({ }, item)));
		inItem->addWidget(ItemHeading);
		ItemQuote = words({ }, item);
		ItemQuote->setObjectName(QStringLiteral("itemSideChatItemText"));
		auto italic = ItemQuote->font();
		italic.setItalic(true);
		ItemQuote->setFont(italic);
		inItem->addWidget(ItemQuote);
		Transcript->lead()->addWidget(item);
		Invite = quiet(small(words({ }, Transcript->widget())));
		Invite->setObjectName(QStringLiteral("itemSideChatEmpty"));
		Transcript->lead()->addWidget(Invite);
		Transcript->viewport()->installEventFilter(this);
		under->addWidget(Transcript, 1);

		// Under the transcript: a notice only when there is something to say,
		// the composer with the item as its chip, then the apply action.
		// RFC-BPR-0130 stage 6: the one notice every chat draws. Stage 7: the
		// open session's line (carried over, or one the agent cannot pick
		// up) and the pinned-revision card, as a tour part's chat has them.
		SessionLine = new chat_notice_view{ core::chat_notice_form::line, { .Notice = QStringLiteral("itemSessionNoticeLine"), .Words = QStringLiteral("itemSessionNotice") }, this };
		under->addWidget(SessionLine);
		HeadMovedCard = new chat_notice_view{ core::chat_notice_form::card,
											  { .Notice  = QStringLiteral("itemHeadMovedCard"),
												.Title   = QStringLiteral("itemHeadMovedTitle"),
												.Words   = QStringLiteral("itemHeadMovedText"),
												.Dismiss = QStringLiteral("itemHeadMovedDismiss"),
												.First   = QStringLiteral("itemHeadMovedFirst"),
												.Second  = QStringLiteral("itemHeadMovedSecond") },
											  this };
		under->addWidget(HeadMovedCard);
		HeadMovedCard->set_dispatch({ .Chose = [this](const core::chat_notice_action aAction) {
			if (Running || HistoryLoading || !RevisionChoiceRequired) {
				return;
			}
			if (aAction == core::chat_notice_action::new_session) {
				// History's own New session.
				if (auto* const fresh = HistoryMenu->new_session_action(); fresh != nullptr && fresh->isEnabled()) {
					fresh->trigger();
				}
			} else if (aAction == core::chat_notice_action::continue_at && Intents.Continue) {
				Intents.Continue();
			}
		} });
		StatusLine = new chat_notice_view{ core::chat_notice_form::line, { .Notice = QStringLiteral("itemSideChatStatusLine"), .Words = QStringLiteral("itemSideChatStatus") }, this };
		Status     = StatusLine->words_label();
		Status->setTextInteractionFlags(Qt::TextSelectableByMouse);
		under->addWidget(StatusLine);
		// [[BPR-2337]] (owner, attended review b64bbc23: "The send button on
		// both the side chats (report and tour) should be positioned more
		// like the agent tab"): the Agent tab's composer, its insets, its
		// rule and Send at the right end of the row under it.
		// RFC-BPR-0130 stage 2: the one composer every chat places.
		Field               = new chat_composer{ { .Field = QStringLiteral("itemSideChatField"), .Text = QStringLiteral("itemSideChatComposer"), .Send = QStringLiteral("itemSideChatSend"), .Stop = QStringLiteral("itemSideChatStop") }, this };
		auto* const chip    = new passage_chip{ Field };
		auto* const chipRow = new QHBoxLayout{ chip };
		chipRow->setContentsMargins(8, 1, 8, 1);
		chip->setObjectName(QStringLiteral("itemSideChatChip"));
		Chip = small(new QLabel{ chip });
		Chip->setObjectName(QStringLiteral("itemSideChatChipText"));
		Chip->setTextFormat(Qt::PlainText);
		Chip->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
		chipRow->addWidget(Chip, 1);
		Field->chips()->addWidget(chip);
		Composer = Field->text();
		Composer->setAccessibleName(tr("Message to the agent"));
		SkillCompletion = Field->skills();
		Send            = Field->send_button();
		// One round at a time, and no follow-ups: Send is Stop while it runs.
		Field->set_dispatch({
			.Send =
				[this](const bool /*aOpposite*/) {
					if (!Running) {
						send();
					}
				},
			.Stop =
				[this] {
					if (Intents.Stop) {
						Intents.Stop();
					}
				},
		});
		under->addWidget(Field);
		// The one thing the chat can apply, where the tour's chat keeps its
		// session line: it asks for the text, which shows in the chat first.
		auto* const footer = new QHBoxLayout{ };
		footer->setContentsMargins(0, 0, 0, 0);
		ApplyButton = new quiet_push_button{ this };
		ApplyButton->setObjectName(QStringLiteral("itemSideChatApply"));
		ApplyButton->setFlat(true);
		ApplyButton->setFocusPolicy(Qt::TabFocus);
		footer->addWidget(ApplyButton, 0, Qt::AlignVCenter);
		footer->addStretch(1);
		under->addLayout(footer);

		connect(ApplyButton, &QPushButton::clicked, this, [this] {
			const auto offers = Shown ? core::follow_up_offers(Shown->Subject) : std::vector<core::follow_up_apply>{ };
			if (!Running && !offers.empty() && Intents.Propose) {
				Intents.Propose(offers.front());
			}
		});
		ResizeHandle = new side_chat_width_handle{ *this };
		hide();
		present_lead();
		restyle();
	}

	void item_side_chat::set_in_drawer(const bool aInDrawer)
	{
		InDrawer = aInDrawer;
		setMinimumWidth(aInDrawer ? 0 : minimum_column_width);
		setMaximumWidth(QWIDGETSIZE_MAX);
		ResizeHandle->setVisible(!aInDrawer && Expansion != core::chat_expansion_offer::restore);
		updateGeometry();
	}

	auto item_side_chat::sizeHint() const -> QSize
	{
		// In the drawer the drawer's width is the chat's.
		if (InDrawer) {
			return QWidget::sizeHint();
		}
		const auto wanted = PreferredWidth ? static_cast<int>(*PreferredWidth) : default_width();
		return { std::clamp(wanted, minimum_column_width, maximum_width()), QWidget::sizeHint().height() };
	}

	auto item_side_chat::default_width() const -> int
	{
		const auto page = Page ? Page->width() : 0;
		return page <= 0 ? default_column_width : std::clamp(page * 3 / 10, minimum_column_width, default_column_width);
	}

	auto item_side_chat::maximum_width() const -> int
	{
		const auto page = Page ? Page->width() : 0;
		return page <= 0 ? QWIDGETSIZE_MAX : std::max(minimum_column_width, page * 6 / 10);
	}

	void item_side_chat::set_preferred_width(const std::optional<std::uint32_t> aWidth)
	{
		if (aWidth && *aWidth == 0U) {
			return;
		}
		PreferredWidth = aWidth;
		updateGeometry();
	}

	void item_side_chat::set_width_sink(std::function<void(std::optional<std::uint32_t>)> aSink) { WidthSink = std::move(aSink); }

	void item_side_chat::resize_to(const int aWidth)
	{
		const auto width = std::clamp(aWidth, minimum_column_width, std::max(minimum_column_width, maximum_width()));
		PreferredWidth   = static_cast<std::uint32_t>(width);
		updateGeometry();
		if (WidthSink) {
			WidthSink(PreferredWidth);
		}
	}

	void item_side_chat::reset_width()
	{
		PreferredWidth.reset();
		updateGeometry();
		if (WidthSink) {
			WidthSink(std::nullopt);
		}
	}

	void item_side_chat::set_intents(item_side_chat_intents aIntents) { Intents = std::move(aIntents); }

	void item_side_chat::present_skills(std::vector<core::skill_entry> aSkills) { SkillCompletion->present(std::move(aSkills)); }

	void item_side_chat::set_code_syntax_dispatch(std::function<void(std::vector<application::markdown_code_syntax_request>)> aDispatch)
	{
		CodeDispatch = std::move(aDispatch);
		for (auto* const reader : Transcript->readers()) {
			reader->set_code_syntax_dispatch(CodeDispatch);
			reader->request_code_syntax();
		}
	}

	void item_side_chat::apply_code_syntax(const application::markdown_code_syntax_publication& aSpans)
	{
		for (auto* const reader : Transcript->readers()) {
			reader->apply_code_syntax(aSpans);
		}
	}

	void item_side_chat::set_column_open(const bool aOpen)
	{
		const auto was = ColumnOpen;
		ColumnOpen     = aOpen;
		if (aOpen) {
			TabShown = true;
		}
		setVisible(aOpen);
		if (aOpen) {
			Composer->setFocus(Qt::OtherFocusReason);
		}
		if (OpenObserver && (aOpen || was)) {
			OpenObserver(aOpen);
		}
		if (!aOpen && was && Intents.Closed) {
			Intents.Closed();
		}
	}

	void item_side_chat::set_tab_shown(const bool aShown)
	{
		TabShown = aShown;
		setVisible(ColumnOpen && TabShown);
	}

	void item_side_chat::present(const core::follow_up_state& aState, const QString& aAgent, const QString& aFailure)
	{
		const auto another = !Shown || Shown->Subject.Key != aState.Subject.Key;
		if (another) {
			Composer->clear();
			Seconds.clear();
		}
		const auto wasRunning = Running && !another;
		Running               = aState.Phase != core::follow_up_phase::idle;
		if (Running && !wasRunning) {
			Clock.start();
		}
		if (!Running && wasRunning && Clock.isValid()) {
			if (aState.Rounds.size() > (Shown ? Shown->Rounds.size() : 0U)) {
				Seconds.resize(aState.Rounds.size());
				Seconds.back() = Clock.elapsed() / 1000;
			}
			Clock.invalidate();
		}
		const auto proposalWas = !another && Shown && Shown->Proposal.has_value() && aState.Proposal && Shown->Proposal->Id == aState.Proposal->Id;
		const auto editWas     = !another && Shown && Shown->Edit.has_value() && aState.Edit && Shown->Edit->Id == aState.Edit->Id;
		Agent                  = aAgent;
		Shown                  = aState;
		present_header();
		ChipWords = item_words(aState.Subject).simplified();
		Chip->setText(ChipWords);
		Chip->setToolTip(item_words(aState.Subject));
		Composer->setPlaceholderText(placeholder_words(aState.Subject.Kind));
		present_lead();
		// [[BPR-2296]]. Another item's chat opens at its end; at its end, the
		// chat follows what arrives, and one scrolled up stays put.
		if (another) {
			Transcript->pin();
		}
		// RFC-BPR-0130 stage 3. Only the turns that changed are drawn again.
		Transcript->present_live(agent_run_status{ .Agent = Agent.isEmpty() ? tr("The agent") : Agent }, Clock);
		Transcript->present(core::project_follow_up(aState, { .Agent = Agent.toStdString(), .Seconds = Seconds }));
		if (!aState.Proposal) {
			// The card goes with its turn, later; it is no longer the one shown.
			ProposalCard  = nullptr;
			ProposalText  = nullptr;
			UseButton     = nullptr;
			DiscardButton = nullptr;
		}
		const auto offers = core::follow_up_offers(aState.Subject);
		ApplyButton->setVisible(!offers.empty());
		if (!offers.empty()) {
			ApplyButton->setText(item_chat_apply_words(offers.front()));
			const auto tip = offers.front() == core::follow_up_apply::draft_reply ? tr("The agent writes a reply from this chat. You see it here first; it goes in the reply composer only if you use it. Nothing is posted.")
																				  : tr("The agent rewrites the text from this chat. You see it here first; it replaces the text only if you use it. Nothing is posted.");
			ApplyButton->setToolTip(tip);
			ApplyButton->setAccessibleDescription(tip);
		}
		present_composer();
		HistoryMenu->refresh();
		present_head_moved_card();
		if (!aState.Edit) {
			EditCard    = nullptr;
			EditApply   = nullptr;
			EditDiscard = nullptr;
			EditFinding = nullptr;
			EditComment = nullptr;
			EditTarget  = nullptr;
		}
		// [[BPR-2465]]. Why a proposed change was not made or not applied.
		const auto refused = item_chat_refusal_words(aState.Refused);
		show_status(!aFailure.isEmpty() ? aFailure : !refused.isEmpty() ? refused
																		: item_chat_edit_refusal_words(aState.EditRefused));
		restyle();
		QTimer::singleShot(0, this, [this] { fit_chip(); });
		if (UseButton && !proposalWas) {
			UseButton->setFocus(Qt::OtherFocusReason);
		} else if (EditApply && !editWas) {
			// The safe answer where the change cannot be applied.
			(EditApply->isEnabled() ? EditApply : EditDiscard)->setFocus(Qt::OtherFocusReason);
		}
	}

	void item_side_chat::present_header()
	{
		if (!Shown) {
			return;
		}
		// What the row says is this chat's; what it holds is core's. The
		// session's name and the revision it read are History's.
		Header->present(core::plan_chat_header({
			.Kind         = core::chat_kind::review_item,
			.Subject      = subject_kind_words(Shown->Subject.Kind).toStdString(),
			.Place        = subject_place_words(Shown->Subject).toStdString(),
			.CanShow      = !Shown->Subject.Path.empty() && Shown->Subject.First != 0U,
			.About        = Shown->Subject.Title,
			.SessionName  = OpenSessionName,
			.RevisionRead = RevisionRead.empty() ? OpenSessionRevision : RevisionRead,
			.Cost         = std::nullopt,
			.Expansion    = Expansion,
		}));
	}

	void item_side_chat::set_expansion(const core::chat_expansion_offer aOffer)
	{
		if (Expansion == aOffer) {
			return;
		}
		Expansion = aOffer;
		// Expanded, the column fills the page: there is no width to drag; in
		// the drawer the drawer's handle is the chat's.
		ResizeHandle->setVisible(!InDrawer && Expansion != core::chat_expansion_offer::restore);
		present_header();
	}

	void item_side_chat::present_composer()
	{
		const auto held = HistoryLoading || RevisionChoiceRequired;
		ApplyButton->setEnabled(!Running && !held);
		// The one rule (`core::decide_chat_send`): an item's chat takes no
		// follow-ups, so Send is Stop while its round runs. While History is
		// read, or the pinned-revision card asks, nothing is sent.
		Field->present(core::decide_chat_send({ .Running = Running }));
		Send->setEnabled(Running || !held);
		Send->setToolTip(Running                      ? tr("Stop the agent's answer")
							 : RevisionChoiceRequired ? QString::fromStdString(core::chat_moved_head_wait_words(RevisionRead))
							 : HistoryLoading         ? tr("Wait until the sessions are read.")
													  : tr("Send the question to the agent. Nothing is posted."));
	}

	void item_side_chat::present_native_history(const application::native_agent_history_projection& aView)
	{
		if (aView.ReadOnly) {
			return;
		}
		HistoryLoading = aView.Loading;
		HistoryTool->setProperty("loading", aView.Loading);
		if (!aView.Loading) {
			// A notice only when the session does not go on in the ordinary
			// way, in the words every chat says it with.
			CarriedOver    = aView.Replay;
			CannotContinue = !aView.Replay && !aView.NativeSupported;
			auto tip       = aView.Replay ? chat_history_menu::carry_over_tip(aView.ReplayTurnsOmitted, aView.ReplayTextCutBytes > 0U) : QString{ };
			SessionLine->present(core::plan_session_notice(core::chat_continuation_of(CarriedOver, !CannotContinue), Agent.toStdString(), tip.toStdString()));
			const auto open     = std::ranges::find(aView.Entries, aView.Selected, &application::native_agent_history_entry::Id);
			const auto found    = !aView.Selected.empty() && open != aView.Entries.end();
			OpenSessionName     = found ? open->Name : std::string{ };
			OpenSessionRevision = found && open->Binding.HeadOid != core::git_commit_oid{ } ? std::string{ core::canonical_hex(open->Binding.HeadOid).view() } : std::string{ };
		}
		HistoryMenu->present(aView);
		present_header();
		present_composer();
		present_head_moved_card();
	}

	void item_side_chat::present_session_edit(const QString& aStatus) { HistoryMenu->present_status(aStatus); }

	void item_side_chat::present_revision_continuation(std::optional<core::agent_continuation_offer> aOffer, const bool aContinued)
	{
		const auto stale       = aOffer && aOffer->Required;
		RevisionStale          = stale;
		RevisionChoiceRequired = stale && !aContinued;
		// Once Continue is chosen the session goes on at the revision it
		// read, which History's last line names; the card has been answered.
		RevisionRead = stale && aOffer->ContinueAgainst.HeadOid != core::git_commit_oid{ } ? std::string{ core::canonical_hex(aOffer->ContinueAgainst.HeadOid).view() } : std::string{ };
		HistoryMenu->refresh();
		present_header();
		present_composer();
		present_head_moved_card();
	}

	void item_side_chat::present_head_moved_card()
	{
		if (!RevisionChoiceRequired) {
			HeadMovedCard->clear();
			return;
		}
		// RFC-BPR-0130 stage 6 (AC08): the card every chat draws, in its
		// words. Its New session is History's, offered while History offers
		// it and greyed with History's reason while not.
		auto* const fresh = HistoryMenu->new_session_action();
		auto        why   = HistoryMenu->new_session_reason();
		if (why.isEmpty() && fresh != nullptr && !fresh->isEnabled()) {
			why = tr("Wait until the sessions are read.");
		}
		HeadMovedCard->present(core::plan_moved_head_notice({ .Read = RevisionRead, .NewSessionRefused = why.toStdString() }));
	}

	auto item_side_chat::new_session_action() const noexcept -> QAction* { return HistoryMenu->new_session_action(); }

	auto item_side_chat::session_notice_text() const -> QString { return SessionLine->words_label()->text(); }

	void item_side_chat::present_lead()
	{
		const auto quoted = Shown ? item_words(Shown->Subject) : QString{ };
		ItemHeading->setText(Shown ? item_heading(Shown->Subject.Kind) : QString{ });
		ItemQuote->setText(quoted.isEmpty() ? tr("(empty)") : quoted);
		ItemQuote->parentWidget()->setVisible(Shown.has_value());
		Invite->setText(Shown ? invite_words(Shown->Subject) : QString{ });
		Invite->setVisible(Shown && Shown->Rounds.empty() && !Running);
	}

	void item_side_chat::show_status(const QString& aText)
	{
		StatusLine->present(core::plan_said_notice(aText.toStdString()));
		if (!aText.isEmpty() && isVisible()) {
			auto event = QAccessibleAnnouncementEvent{ Status, aText };
			event.setPoliteness(QAccessible::AnnouncementPoliteness::Polite);
			QAccessible::updateAccessibility(&event);
		}
	}

	auto item_side_chat::proposal_text() const -> QString { return ProposalText != nullptr ? ProposalText->text() : QString{ }; }

	auto item_side_chat::status_text() const -> QString { return Status->text(); }

	auto item_side_chat::subject_text() const -> QString { return Shown ? item_chat_subject_words(Shown->Subject) : QString{ }; }

	auto item_side_chat::item_text() const -> QString { return Shown ? ItemQuote->text() : QString{ }; }

	auto item_side_chat::chip_text() const -> QString { return ChipWords; }

	auto item_side_chat::questions() const -> QStringList
	{
		auto shown = QStringList{ };
		for (std::size_t turn = 0U; turn < Transcript->turn_count(); ++turn) {
			if (const auto* const asked = Transcript->question(turn); asked != nullptr) {
				shown << asked->text();
			}
		}
		return shown;
	}

	auto item_side_chat::answers() const -> QStringList
	{
		auto shown = QStringList{ };
		for (std::size_t turn = 0U; turn < Transcript->turn_count(); ++turn) {
			if (const auto* const reply = Transcript->reply(turn); reply != nullptr) {
				shown << QString::fromStdString(reply->original_body());
			}
		}
		return shown;
	}

	// The rounds are the transcript's first turns.
	auto item_side_chat::status_line(const std::size_t aRound) const -> agent_run_status_line* { return Shown && aRound < Shown->Rounds.size() ? Transcript->ending(aRound) : nullptr; }

	auto item_side_chat::chat_text() const -> QString
	{
		if (!Shown) {
			return { };
		}
		auto lines = QStringList{ tr("**%1**").arg(item_chat_subject_words(Shown->Subject)), QString{ } };
		for (const auto& line : item_words(Shown->Subject).split(QLatin1Char('\n'))) {
			lines << QStringLiteral("> %1").arg(line);
		}
		lines << QString{ };
		const auto agent = Agent.isEmpty() ? tr("Agent") : agent_short_name(Agent);
		for (const auto& round : Shown->Rounds) {
			lines << tr("**You:** %1").arg(QString::fromStdString(round.Question)) << QString{ } << tr("**%1:**").arg(agent) << QString{ } << QString::fromStdString(round.Answer) << QString{ };
		}
		return lines.join(QLatin1Char('\n')).trimmed();
	}

	void item_side_chat::send()
	{
		const auto text = Composer->toPlainText().trimmed();
		if (text.isEmpty()) {
			show_status(item_chat_refusal_words(core::follow_up_refusal::empty_question));
			return;
		}
		// The pinned-revision card asks first; the sessions are read first.
		if (RevisionChoiceRequired) {
			show_status(QString::fromStdString(core::chat_moved_head_wait_words(RevisionRead)));
			return;
		}
		if (HistoryLoading) {
			show_status(tr("Wait until the sessions are read."));
			return;
		}
		if (Intents.Ask) {
			Composer->clear();
			// The reviewer's own question takes the chat to its end, as the
			// tour's chat does.
			Transcript->pin();
			Intents.Ask(text);
		}
	}

	auto item_side_chat::make_proposal(const core::chat_follow_up_proposal& aProposal, QWidget* aParent) -> QWidget*
	{
		// A proposal waits in the chat beside what it replaces, as the tour's
		// chat shows a part's proposal; nothing changes until Use.
		const auto& proposal = aProposal.Proposal;
		auto* const card     = new side_chat::proposal_frame{ aParent };
		card->setObjectName(QStringLiteral("itemSideChatProposal"));
		auto* const lines = new QVBoxLayout{ card };
		lines->setContentsMargins(12, 8, 8, 8);
		lines->setSpacing(4);
		auto* const title = small(words(proposal_words(proposal.Apply), card));
		auto        heavy = title->font();
		heavy.setWeight(QFont::DemiBold);
		title->setFont(heavy);
		apply_agent_accent(*title, palette());
		lines->addWidget(title);
		const auto before = QString::fromStdString(proposal.Base).trimmed();
		const auto said   = proposal.Apply == core::follow_up_apply::draft_reply ? (before.isEmpty() ? QString{ } : tr("Goes after what the reply composer holds:\n%1").arg(before)) : tr("Replaces:\n%1").arg(before);
		if (!said.isEmpty()) {
			auto* const replaced = quiet(small(words(said, card)));
			replaced->setObjectName(QStringLiteral("itemSideChatProposalBefore"));
			lines->addWidget(replaced);
		}
		ProposalText = words(QString::fromStdString(proposal.Text), card);
		ProposalText->setObjectName(QStringLiteral("itemSideChatProposalText"));
		lines->addWidget(ProposalText);
		auto* const buttons = new QHBoxLayout{ };
		buttons->setSpacing(6);
		const auto reply = proposal.Apply == core::follow_up_apply::draft_reply;
		UseButton        = make_tour_action(reply ? tr("Put in reply") : tr("Use this"), card);
		UseButton->setObjectName(QStringLiteral("itemSideChatUse"));
		UseButton->setToolTip(reply ? tr("Puts the reply in the conversation's reply composer. Nothing is posted.") : tr("Replaces the text with the proposal. Nothing is posted."));
		UseButton->setAccessibleDescription(UseButton->toolTip());
		UseButton->setEnabled(aProposal.Usable);
		DiscardButton = make_tour_action(tr("Discard"), card);
		DiscardButton->setObjectName(QStringLiteral("itemSideChatDiscard"));
		DiscardButton->setToolTip(tr("Drops the proposal. Nothing changes."));
		buttons->addWidget(UseButton);
		buttons->addWidget(DiscardButton);
		buttons->addStretch(1);
		lines->addLayout(buttons);
		connect(UseButton, &QPushButton::clicked, this, [this, id = proposal.Id] {
			if (Intents.Use) {
				Intents.Use(id);
			}
		});
		connect(DiscardButton, &QPushButton::clicked, this, [this, id = proposal.Id] {
			if (Intents.Discard) {
				Intents.Discard(id);
			}
		});
		ProposalCard = card;
		return card;
	}

	/// [[BPR-2465]]. A proposed change to the finding waits in the chat: each
	/// part that changes, as it is and as it would be; what the place it
	/// moves to takes; what Apply changes (the finding, its comment or both);
	/// Apply and Discard. Nothing changes until Apply.
	auto item_side_chat::make_edit_proposal(const core::chat_finding_edit_proposal& aProposal, QWidget* aParent) -> QWidget*
	{
		const auto& proposal = aProposal.Proposal;
		auto* const card     = new side_chat::proposal_frame{ aParent };
		// The card before this one is deleted later; its place line is not
		// this card's.
		EditTarget = nullptr;
		card->setObjectName(QStringLiteral("itemSideChatEdit"));
		card->setAccessibleName(tr("Proposed change to the finding"));
		auto* const lines = new QVBoxLayout{ card };
		lines->setContentsMargins(12, 8, 8, 8);
		lines->setSpacing(4);
		auto* const title = small(words(tr("Proposed change"), card));
		title->setObjectName(QStringLiteral("itemSideChatEditTitle"));
		auto heavy = title->font();
		heavy.setWeight(QFont::DemiBold);
		title->setFont(heavy);
		apply_agent_accent(*title, palette());
		lines->addWidget(title);
		// One part: what it is, as it is (quiet) and as it would be.
		const auto part = [&](const QString& aName, const QString& aPart, const QString& aBefore, const QString& aAfter) {
			auto* const name = small(words(aPart, card));
			name->setObjectName(QStringLiteral("itemSideChatEdit%1").arg(aName));
			auto strong = name->font();
			strong.setWeight(QFont::DemiBold);
			name->setFont(strong);
			lines->addSpacing(2);
			lines->addWidget(name);
			auto* const before = quiet(small(words(tr("Before: %1").arg(aBefore.trimmed().isEmpty() ? tr("(none)") : aBefore.trimmed()), card)));
			before->setObjectName(QStringLiteral("itemSideChatEdit%1Before").arg(aName));
			lines->addWidget(before);
			auto* const after = words(tr("After: %1").arg(aAfter.trimmed().isEmpty() ? tr("(none)") : aAfter.trimmed()), card);
			after->setObjectName(QStringLiteral("itemSideChatEdit%1After").arg(aName));
			lines->addWidget(after);
		};
		const auto& before = proposal.Before;
		const auto& after  = proposal.After;
		if (proposal.Changes.Place) {
			part(QStringLiteral("Place"), tr("Place"), edit_place_words(before.Place) + (before.CommentPlace != before.Place ? tr(" (its comment at %1)").arg(edit_place_words(before.CommentPlace)) : QString{ }),
				 edit_place_words(after.Place));
			EditTarget = small(words(item_chat_target_words(proposal), card));
			EditTarget->setObjectName(QStringLiteral("itemSideChatEditTarget"));
			const auto standing = proposal.Target.Standing;
			if (standing == core::finding_target_standing::unattachable || standing == core::finding_target_standing::refused) {
				// The warning's ink, as the draft's own warning wears.
				auto inked = EditTarget->palette();
				inked.setColor(QPalette::WindowText, agent_card::warning_ink(palette()));
				EditTarget->setPalette(inked);
				EditTarget->setProperty("warning", true);
			} else {
				quiet(EditTarget);
			}
			lines->addWidget(EditTarget);
			if (proposal.SuggestionMoves) {
				auto* const moved = quiet(small(words(tr("Its comment's suggested change was written for %1. Check it fits the new lines before you publish.").arg(edit_place_words(before.CommentPlace)), card)));
				moved->setObjectName(QStringLiteral("itemSideChatEditSuggestion"));
				lines->addWidget(moved);
			}
		}
		if (proposal.Changes.Label) {
			part(QStringLiteral("Label"), tr("Label"), QString::fromStdString(before.Label), QString::fromStdString(after.Label));
		}
		if (proposal.Changes.Title) {
			part(QStringLiteral("Heading"), tr("Title"), QString::fromStdString(before.Title), QString::fromStdString(after.Title));
		}
		if (proposal.Changes.Body) {
			part(QStringLiteral("Body"), tr("Explanation"), QString::fromStdString(before.Body), QString::fromStdString(after.Body));
		}
		if (proposal.Changes.Comment) {
			part(QStringLiteral("Comment"), tr("Comment"), QString::fromStdString(before.Comment), QString::fromStdString(after.Comment));
		}
		// What Apply changes: both by default, either alone by choice. Where
		// the proposal changes only one of them there is nothing to choose.
		const auto  offered = core::finding_edit_scopes(proposal.Changes);
		const auto  both    = std::ranges::find(offered, core::finding_edit_scope::finding_and_comment) != offered.end();
		auto* const choice  = new QWidget{ card };
		choice->setObjectName(QStringLiteral("itemSideChatEditScope"));
		auto* const inChoice = new detail::wrapping_row{ choice, 12, 2 };
		inChoice->setContentsMargins(0, 0, 0, 0);
		EditFinding = new QCheckBox{ tr("Finding in the report"), choice };
		EditFinding->setObjectName(QStringLiteral("itemSideChatEditFinding"));
		EditFinding->setToolTip(tr("Apply changes the finding as the report shows it. The report says you changed it, and Restore original brings the agent's own back."));
		EditFinding->setAccessibleDescription(EditFinding->toolTip());
		EditComment = new QCheckBox{ tr("Its comment"), choice };
		EditComment->setObjectName(QStringLiteral("itemSideChatEditComment"));
		EditComment->setToolTip(tr("Apply changes the comment Draft comment drafts, and moves or updates the draft already made from it. Nothing is posted."));
		EditComment->setAccessibleDescription(EditComment->toolTip());
		// The macOS style lays a check box out by a rect smaller than the
		// widget: laid out by its own rect, neither is cut by the row nor
		// drawn over the other where the row wraps.
		EditFinding->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		EditComment->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		EditFinding->setChecked(proposal.Changes.finding() && proposal.Suggested != core::finding_edit_scope::comment);
		EditComment->setChecked(proposal.Changes.comment() && proposal.Suggested != core::finding_edit_scope::finding);
		inChoice->addWidget(EditFinding);
		inChoice->addWidget(EditComment);
		choice->setVisible(both);
		lines->addSpacing(2);
		lines->addWidget(choice);
		auto* const buttons = new QHBoxLayout{ };
		buttons->setSpacing(6);
		EditApply = make_tour_action(tr("Apply"), card);
		EditApply->setObjectName(QStringLiteral("itemSideChatEditApply"));
		EditDiscard = make_tour_action(tr("Discard"), card);
		EditDiscard->setObjectName(QStringLiteral("itemSideChatEditDiscard"));
		EditDiscard->setToolTip(tr("Drops the proposed change. Nothing changes."));
		EditDiscard->setAccessibleDescription(EditDiscard->toolTip());
		EditDiscard->setEnabled(aProposal.Usable);
		buttons->addWidget(EditApply);
		buttons->addWidget(EditDiscard);
		buttons->addStretch(1);
		lines->addLayout(buttons);
		EditCard = card;
		card->setProperty("usable", aProposal.Usable);
		card->setProperty("applies", !proposal.Changes.Place || proposal.Target.applies());
		connect(EditFinding, &QCheckBox::toggled, this, [this] { present_edit_choice(); });
		connect(EditComment, &QCheckBox::toggled, this, [this] { present_edit_choice(); });
		connect(EditApply, &QPushButton::clicked, this, [this, id = proposal.Id] {
			if (!Intents.ApplyEdit || !EditFinding || !EditComment) {
				return;
			}
			const auto finding = EditFinding->isChecked();
			const auto comment = EditComment->isChecked();
			if (finding || comment) {
				Intents.ApplyEdit(id, finding && comment ? core::finding_edit_scope::finding_and_comment : finding ? core::finding_edit_scope::finding
																												   : core::finding_edit_scope::comment);
			}
		});
		connect(EditDiscard, &QPushButton::clicked, this, [this, id = proposal.Id] {
			if (Intents.DiscardEdit) {
				Intents.DiscardEdit(id);
			}
		});
		present_edit_choice();
		return card;
	}

	/// Apply says what it changes, and waits where it can change nothing: no
	/// part chosen, a run going, or a place the finding cannot go.
	void item_side_chat::present_edit_choice()
	{
		if (!EditCard || !EditApply || !EditFinding || !EditComment) {
			return;
		}
		const auto finding = EditFinding->isChecked();
		const auto comment = EditComment->isChecked();
		const auto applies = EditCard->property("applies").toBool();
		EditApply->setEnabled(EditCard->property("usable").toBool() && applies && (finding || comment));
		const auto tip = !applies ? (EditTarget ? EditTarget->text() : QString{ })
			: finding && comment  ? tr("Changes the finding in the report and its comment together. Nothing is posted.")
			: finding             ? tr("Changes the finding in the report and leaves its comment as it is. Nothing is posted.")
			: comment             ? tr("Changes the comment and leaves the finding in the report as it is. Nothing is posted.")
								  : tr("Choose the finding, its comment or both.");
		EditApply->setToolTip(tip);
		EditApply->setAccessibleDescription(tip);
	}

	auto item_side_chat::edit_target_text() const -> QString { return EditTarget ? EditTarget->text() : QString{ }; }

	auto item_side_chat::edit_text() const -> QString
	{
		auto lines = QStringList{ };
		if (EditCard) {
			for (const auto* const label : EditCard->findChildren<QLabel*>()) {
				lines << label->text();
			}
		}
		return lines.join(QLatin1Char{ '\n' });
	}

	/// The apply action starts runs and wears the Agent accent; the composer
	/// draws Send and Stop itself.
	void item_side_chat::restyle()
	{
		Header->repaint_glyphs();
		wear_agent_accent(*ApplyButton, palette());
		update();
	}

	void item_side_chat::fit_chip() { Chip->setText(Chip->fontMetrics().elidedText(ChipWords, Qt::ElideRight, std::max(40, Chip->width()))); }

	void item_side_chat::paintEvent(QPaintEvent* /*aEvent*/) { side_chat::paint_seam(*this); }

	void item_side_chat::changeEvent(QEvent* aEvent)
	{
		QWidget::changeEvent(aEvent);
		if (aEvent->type() == QEvent::PaletteChange && Send != nullptr) {
			restyle();
		}
	}

	void item_side_chat::resizeEvent(QResizeEvent* aEvent)
	{
		QWidget::resizeEvent(aEvent);
		ResizeHandle->setGeometry(0, 0, ResizeHandle->sizeHint().width(), height());
		ResizeHandle->raise();
	}

	bool item_side_chat::eventFilter(QObject* aWatched, QEvent* aEvent)
	{
		if (aEvent->type() == QEvent::Resize && aWatched == Page && !InDrawer) {
			updateGeometry();
		}
		if (aEvent->type() == QEvent::Resize && aWatched == Transcript->viewport()) {
			QTimer::singleShot(0, this, [this] { fit_chip(); });
		}
		return QWidget::eventFilter(aWatched, aEvent);
	}
} // namespace bpr::qt
