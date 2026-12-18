#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_CHANGE_SESSION_CHAT_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_CHANGE_SESSION_CHAT_HPP

#include "bpr/application/markdown_code_syntax.hpp"
#include "bpr/core/agent_activity.hpp"
#include "bpr/core/change_session_chat.hpp"
#include "bpr/core/chat_transcript.hpp"
#include "bpr/qt/chat_header_view.hpp"

#include <QElapsedTimer>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <functional>
#include <optional>
#include <string>
#include <vector>

class QLabel;
class QPushButton;
class QToolButton;

/// \file
/// \brief [[BPR-2663]] (owner, 2026-12-17: "This should start a session in
/// the chats drawer so I can follow the transcript"). A local draft's Changes
/// session as a chat in the drawer beside Feedback's report: the runs that
/// change the worktree, each a turn of the one transcript
/// (`chat_transcript_view`) under the one header row (`chat_header_view`),
/// the run going now with the live line every chat's running turn has, and
/// Stop while it goes.
///
/// \details It is read here and written from the report: Implement, Fix and
/// Iterate… start its turns, so it has no composer. `core::project_change_session`
/// says what each turn holds; this keeps what only a window sees of a run (how
/// long it took, and what its runtime last reported) and hands that back as
/// the projector's facts. It runs nothing: Stop and Close leave as intents.
namespace bpr::qt {
	class chat_transcript_view;
	class quiet_push_button;

	/// \brief What a press asks for.
	struct change_session_chat_intents
	{
		/// Stop the run going now.
		std::function<void()> Stop;
		/// The chat was closed from its header; the session is kept.
		std::function<void()> Closed;
	};

	class change_session_chat final : public QWidget
	{
	public:
		explicit change_session_chat(QWidget* aParent = nullptr);

		void set_intents(change_session_chat_intents aIntents);
		/// \brief The accounts' code is coloured as the other chats' is.
		void set_code_syntax_dispatch(std::function<void(std::vector<application::markdown_code_syntax_request>)> aDispatch);
		void apply_code_syntax(const application::markdown_code_syntax_publication& aSpans);

		/// \brief Shows the session of `aDraft` with the host's run: only the
		/// turns that changed are drawn again. `aDoing` is what the running
		/// agent last reported; `aBranch` is the worktree's branch, said under
		/// the title.
		void present(const core::local_draft& aDraft, const core::change_session_run& aRun, const std::optional<core::agent_turn_activity>& aDoing, const QString& aBranch);
		/// \brief No draft is shown: the chat empties and closes.
		void clear();
		/// \brief [[BPR-2664]]. Why no run starts on this branch now and
		/// what to do (the pull request has commits it lacks), said above
		/// Stop where the run is read; empty says nothing.
		void               set_standing(const QString& aWords);
		[[nodiscard]] auto standing_label() const noexcept -> QLabel* { return Standing; }

		/// \brief Opens the chat as the drawer's page, or closes it; closed,
		/// the session is kept and its row opens it again.
		void               set_open(bool aOpen);
		[[nodiscard]] auto open() const noexcept -> bool { return Open; }
		/// \brief Whether Feedback's report, which the open chat stands
		/// beside, is the tab in front: off, the chat hides and stays open.
		void               set_tab_shown(bool aShown);
		[[nodiscard]] auto tab_shown() const noexcept -> bool { return TabShown; }

		[[nodiscard]] auto header() const noexcept -> chat_header_view* { return Header; }
		[[nodiscard]] auto transcript() const noexcept -> chat_transcript_view* { return Transcript; }
		[[nodiscard]] auto stop_button() const noexcept -> QPushButton*;
		[[nodiscard]] auto close_button() const noexcept -> QToolButton*;
		[[nodiscard]] auto copy_button() const noexcept -> QToolButton*;
		/// \brief What the chat says where it has no turn yet; hidden once it has one.
		[[nodiscard]] auto invitation() const noexcept -> QLabel* { return Invite; }
		/// \brief Beside Stop, what the host does where no turn says it: it
		/// records the worktree before the agent starts, and reads what
		/// changed after it ends. Hidden otherwise.
		[[nodiscard]] auto step_label() const noexcept -> QLabel* { return Step; }
		[[nodiscard]] auto running() const noexcept -> bool { return Running; }
		/// \brief The run's own turn while the draft does not keep it yet.
		[[nodiscard]] auto live_turn() const noexcept -> const std::string& { return LiveTurn; }
		/// \brief The author's turns and the agent's accounts shown, in order.
		[[nodiscard]] auto questions() const -> QStringList;
		[[nodiscard]] auto answers() const -> QStringList;
		/// \brief The session as plain text that reads as Markdown: what Copy
		/// conversation puts on the clipboard.
		[[nodiscard]] auto chat_text() const -> QString;

	protected:
		void paintEvent(QPaintEvent* aEvent) override;
		void changeEvent(QEvent* aEvent) override;

	private:
		void present_header(const QString& aBranch);

		change_session_chat_intents                                                 Intents;
		std::function<void(std::vector<application::markdown_code_syntax_request>)> CodeDispatch;
		/// The draft whose session is shown, and what this window saw of its runs.
		std::string                Draft;
		core::change_session_facts Facts;
		/// The running run's clock, where it started on the activity clock,
		/// what its runtime last reported, and the turn that is its own.
		QElapsedTimer                            Clock;
		qint64                                   StartedMs = 0;
		std::optional<core::agent_turn_activity> Doing;
		std::string                              LiveTurn;
		QString                                  Agent;
		bool                                     Running    = false;
		bool                                     Open       = false;
		bool                                     TabShown   = true;
		chat_header_view*                        Header     = nullptr;
		chat_transcript_view*                    Transcript = nullptr;
		QLabel*                                  Invite     = nullptr;
		QLabel*                                  Step       = nullptr;
		QLabel*                                  Standing   = nullptr;
		quiet_push_button*                       Stop       = nullptr;
	};
} // namespace bpr::qt

#endif // BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_CHANGE_SESSION_CHAT_HPP
