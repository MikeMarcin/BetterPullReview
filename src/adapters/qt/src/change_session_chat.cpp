#include "bpr/qt/change_session_chat.hpp"

#include "side_chat_parts.hpp"

#include "bpr/core/chat_header.hpp"
#include "bpr/qt/agent_run_status.hpp"
#include "bpr/qt/chat_transcript_view.hpp"
#include "bpr/qt/markdown_body_view.hpp"
#include "bpr/qt/quiet_push_button.hpp"
#include "bpr/qt/quiet_tool_button.hpp"

#include <QClipboard>
#include <QEvent>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

#include <utility>

namespace bpr::qt {
	namespace {
		using side_chat::quiet;
		using side_chat::small;
		using side_chat::words;
	} // namespace

	change_session_chat::change_session_chat(QWidget* const aParent)
		: QWidget{ aParent }
	{
		setObjectName(QStringLiteral("changeSessionChat"));
		setAccessibleName(tr("The agent's changes to this worktree"));
		auto* const column = new QVBoxLayout{ this };
		column->setContentsMargins(10, 8, 10, 10);
		column->setSpacing(6);

		// The one header row every chat with an agent wears (RFC-BPR-0130).
		// The session is one conversation with no History, so its tool is
		// Copy conversation, as a local draft's discussion has it.
		Header = new chat_header_view{ {
										   .Row     = QStringLiteral("changeSessionChatHeader"),
										   .Subject = QStringLiteral("changeSessionChatSubject"),
										   .Place   = QStringLiteral("changeSessionChatPlace"),
										   .Show    = QStringLiteral("changeSessionChatShow"),
										   .History = QStringLiteral("changeSessionChatHistory"),
										   .Copy    = QStringLiteral("changeSessionChatCopy"),
										   .Close   = QStringLiteral("changeSessionChatClose"),
										   .Expand  = QStringLiteral("changeSessionChatExpand"),
									   },
									   this };
		Header->set_tips({
			.Show  = { },
			.Close = tr("Close the session. It is kept; its row in the list opens it again."),
		});
		Header->set_dispatch({
			.Show             = { },
			.CopyConversation = [this] {
				if (auto* const clipboard = QGuiApplication::clipboard(); clipboard != nullptr) {
					clipboard->setText(chat_text());
				} },
			.Close            = [this] {
				set_open(false);
				if (Intents.Closed) {
					Intents.Closed();
				} },
		});
		column->addWidget(Header);

		Transcript = new chat_transcript_view{ {
												   .Scroll       = QStringLiteral("changeSessionChatScroll"),
												   .Bubble       = QStringLiteral("changeSessionChatBubble"),
												   .Question     = QStringLiteral("changeSessionChatQuestion"),
												   .Steered      = QStringLiteral("changeSessionChatSteered"),
												   .Reply        = QStringLiteral("changeSessionChatReply"),
												   .Failure      = QStringLiteral("changeSessionChatFailure"),
												   .Ending       = QStringLiteral("changeSessionChatEnding"),
												   .CopyReply    = QStringLiteral("changeSessionChatCopyReply"),
												   .Resend       = QStringLiteral("changeSessionChatResend"),
												   .Delete       = QStringLiteral("changeSessionChatDelete"),
												   .QuestionNote = QStringLiteral("changeSessionChatQuestionNote"),
												   .Activity     = QStringLiteral("changeSessionChatActivity"),
											   },
											   this };
		Transcript->set_parts({
			.DressReader =
				[this](markdown_body_view& aReader) {
					if (CodeDispatch) {
						aReader.set_code_syntax_dispatch(CodeDispatch);
					}
				},
			.MakeAttachment = { },
			.Act            = { },
			.DressBubble    = { },
			.ReplyBody      = { },
			// A run gone quiet offers Stop where its line stands.
			.Stop =
				[this] {
					if (Intents.Stop) {
						Intents.Stop();
					}
				},
		});
		Invite = quiet(small(words({ }, Transcript->widget())));
		Invite->setObjectName(QStringLiteral("changeSessionChatEmpty"));
		Transcript->lead()->addWidget(Invite);
		column->addWidget(Transcript, 1);

		// [[BPR-2664]]. Where the branch stands, when that stops a run.
		Standing = small(words({ }, this));
		Standing->setObjectName(QStringLiteral("changeSessionChatStanding"));
		Standing->hide();
		column->addWidget(Standing);
		// The session is written from the report, so nothing is typed here:
		// under the transcript stands Stop alone, while a run goes.
		auto* const footer = new QHBoxLayout{ };
		footer->setContentsMargins(0, 0, 0, 0);
		footer->setSpacing(8);
		Step = quiet(small(words({ }, this)));
		Step->setObjectName(QStringLiteral("changeSessionChatStep"));
		Step->hide();
		footer->addWidget(Step, 1, Qt::AlignVCenter);
		Stop = new quiet_push_button{ tr("Stop"), this };
		Stop->setObjectName(QStringLiteral("changeSessionChatStop"));
		Stop->setToolTip(tr("Stop the agent. The files it already changed stay in your worktree; the report lists them, each with Revert."));
		Stop->setAccessibleDescription(Stop->toolTip());
		Stop->hide();
		footer->addWidget(Stop, 0, Qt::AlignVCenter);
		column->addLayout(footer);
		connect(Stop, &QPushButton::clicked, this, [this] {
			if (Running && Intents.Stop) {
				Intents.Stop();
			}
		});
		present_header({ });
		hide();
	}

	void change_session_chat::set_intents(change_session_chat_intents aIntents) { Intents = std::move(aIntents); }

	void change_session_chat::set_code_syntax_dispatch(std::function<void(std::vector<application::markdown_code_syntax_request>)> aDispatch)
	{
		CodeDispatch = std::move(aDispatch);
		for (auto* const reader : Transcript->readers()) {
			reader->set_code_syntax_dispatch(CodeDispatch);
			reader->request_code_syntax();
		}
	}

	void change_session_chat::apply_code_syntax(const application::markdown_code_syntax_publication& aSpans)
	{
		for (auto* const reader : Transcript->readers()) {
			reader->apply_code_syntax(aSpans);
		}
	}

	void change_session_chat::present(const core::local_draft& aDraft, const core::change_session_run& aRun, const std::optional<core::agent_turn_activity>& aDoing, const QString& aBranch)
	{
		if (Draft != aDraft.Id.Value) {
			// Another draft's session: nothing seen of the last one's runs is its.
			Draft = aDraft.Id.Value;
			Facts = { };
			LiveTurn.clear();
			Doing.reset();
			Clock.invalidate();
			Running = false;
			Transcript->pin();
		}
		const auto running = core::change_session_running(aRun);
		const auto live    = core::change_session_live_turn(aDraft, aRun);
		if (running && !Running) {
			Clock.start();
			StartedMs = agent_activity_clock_ms();
			Doing.reset();
			LiveTurn.clear();
			// A run that starts is read from its end.
			Transcript->pin();
		}
		if (running) {
			if (aDoing) {
				Doing = aDoing;
			}
			if (live) {
				LiveTurn = *live;
			}
		} else if (Running) {
			// The run ended: how long this window saw it take, and what its
			// runtime last reported, stay with its turn.
			if (const auto& turn = live ? *live : LiveTurn; !turn.empty() && Clock.isValid()) {
				const auto seconds  = Clock.elapsed() / 1000;
				Facts.Seconds[turn] = seconds;
				if (Doing) {
					Facts.Activity[turn] = core::chat_activity{ .Activity = *Doing, .Seconds = seconds };
				}
			}
			Clock.invalidate();
			Doing.reset();
		}
		Running = running;
		Agent   = QString::fromStdString(aRun.Agent);
		present_header(aBranch);
		Transcript->present_live(agent_run_status{ .Agent = Agent.isEmpty() ? tr("The agent") : Agent, .Activity = Doing, .ActivityStartedMs = StartedMs }, Clock);
		Transcript->present(core::project_change_session(aDraft, aRun, Facts));
		Invite->setText(tr("No run yet. Implement or Fix in the report starts one, and its work is read here."));
		Invite->setVisible(Transcript->turn_count() == 0U && !Running);
		// The steps around the agent's own work have no turn to say them.
		Step->setText(aRun.Stage == core::change_session_stage::starting      ? tr("Recording your worktree first, so each file the agent changes can be reverted…")
						  : aRun.Stage == core::change_session_stage::reading ? tr("The agent ended. Reading what changed in your worktree…")
																			  : QString{ });
		Step->setVisible(!Step->text().isEmpty());
		Stop->setVisible(Running);
	}

	void change_session_chat::clear()
	{
		Draft.clear();
		Facts = { };
		LiveTurn.clear();
		Doing.reset();
		Clock.invalidate();
		Running = false;
		Transcript->present({ });
		Invite->setVisible(true);
		Step->hide();
		Stop->hide();
		set_open(false);
	}

	void change_session_chat::set_standing(const QString& aWords)
	{
		Standing->setText(aWords);
		Standing->setVisible(!aWords.isEmpty());
	}

	void change_session_chat::set_open(const bool aOpen)
	{
		Open = aOpen;
		if (aOpen) {
			TabShown = true;
		}
		setVisible(Open && TabShown);
	}

	void change_session_chat::set_tab_shown(const bool aShown)
	{
		TabShown = aShown;
		setVisible(Open && TabShown);
	}

	void change_session_chat::present_header(const QString& aBranch)
	{
		Header->present(core::plan_chat_header({
			.Kind    = core::chat_kind::local_draft_discussion,
			.Subject = std::string{ core::change_session_words },
			.Place   = aBranch.isEmpty() ? std::string{ } : tr("On %1").arg(aBranch).toStdString(),
			.CanShow = false,
			.About   = tr("Every run in which the agent changed files in this worktree, oldest first.").toStdString(),
		}));
	}

	auto change_session_chat::stop_button() const noexcept -> QPushButton* { return Stop; }

	auto change_session_chat::close_button() const noexcept -> QToolButton* { return Header->close_tool(); }

	auto change_session_chat::copy_button() const noexcept -> QToolButton* { return Header->copy_tool(); }

	auto change_session_chat::questions() const -> QStringList
	{
		auto shown = QStringList{ };
		for (std::size_t turn = 0U; turn < Transcript->turn_count(); ++turn) {
			if (const auto* const asked = Transcript->question(turn); asked != nullptr) {
				shown << asked->text();
			}
		}
		return shown;
	}

	auto change_session_chat::answers() const -> QStringList
	{
		auto shown = QStringList{ };
		for (std::size_t turn = 0U; turn < Transcript->turn_count(); ++turn) {
			if (const auto* const reply = Transcript->reply(turn); reply != nullptr) {
				shown << QString::fromStdString(reply->original_body());
			}
		}
		return shown;
	}

	auto change_session_chat::chat_text() const -> QString
	{
		auto lines = QStringList{ tr("**%1**").arg(QString::fromUtf8(core::change_session_words.data(), static_cast<qsizetype>(core::change_session_words.size()))), QString{ } };
		for (const auto& turn : Transcript->shown().Turns) {
			lines << tr("**You:** %1").arg(QString::fromStdString(turn.Question)) << QString{ };
			if (turn.Running) {
				continue;
			}
			const auto agent = turn.Ending && !turn.Ending->Agent.empty() ? agent_short_name(QString::fromStdString(turn.Ending->Agent)) : tr("Agent");
			lines << tr("**%1:**").arg(agent) << QString{ } << QString::fromStdString(turn.Reply.empty() ? turn.Failure : turn.Reply) << QString{ };
		}
		return lines.join(QLatin1Char('\n')).trimmed();
	}

	void change_session_chat::paintEvent(QPaintEvent* /*aEvent*/) { side_chat::paint_seam(*this); }

	void change_session_chat::changeEvent(QEvent* aEvent)
	{
		QWidget::changeEvent(aEvent);
		if (aEvent->type() == QEvent::PaletteChange && Header != nullptr) {
			Header->repaint_glyphs();
			update();
		}
	}
} // namespace bpr::qt
