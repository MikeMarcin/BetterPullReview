#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_AGENT_SETUP_VIEW_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_AGENT_SETUP_VIEW_HPP

#include "bpr/application/agent_setup_host.hpp"
#include "bpr/application/agent_workspace.hpp"
#include "bpr/application/clone_link_host.hpp"
#include "bpr/core/agent_setup.hpp"

#include "bpr/qt/agent_entry_dialog.hpp"
#include "bpr/qt/elapsed_words_label.hpp"
#include <QColor>
#include <QLineEdit>
#include <QPalette>
#include <QPointer>
#include <QString>

#include <QWidget>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

class QLabel;
class QPushButton;
class QVBoxLayout;

namespace bpr::qt {
	/// \brief [[BPR-1753]], RFC-BPR-0092. What the reviewer can do in
	/// the setup; each is a request to the host, never an effect here.
	struct agent_setup_intents
	{
		std::function<void(core::setup_agent)> Choose;
		/// An agent already in the list, chosen for setup by its entry.
		std::function<void(std::uint32_t)> ChooseEntry;
		/// Step-specific metadata searches, neither reruns a check.
		std::function<void()> FindAgents;
		std::function<void()> FindClones;
		std::function<void()> OpenSettings;
		std::function<void()> OpenRepositorySettings;
		/// Opens the agent's install page in the browser, through the host,
		/// which knows the address.
		std::function<void(core::setup_agent)> OpenInstallPage;
		std::function<void(std::string)>       ChooseClone;
		std::function<void(std::string)>       AddCloneFolder;
		/// The whole ordered clone-folder list after an edit in the step.
		std::function<void(std::vector<std::string>)> SetCloneFolders;
		std::function<void()>                         UsePrivateCopy;
		/// [[BPR-1879]]. Let BetterPullReview keep a clone, and stop that
		/// download.
		std::function<void()> KeepClone;
		std::function<void()> CancelKeeping;
		std::function<void()> Check;
		std::function<void()> Stop;
		/// [[BPR-1753]], owner amendment 2026-10-23. A custom agent the
		/// reviewer described in setup: added to the list and chosen.
		std::function<void(core::agent_entry)> AddCustomAgent;
	};

	/// \brief What the setup's words need besides the two projections.
	struct agent_setup_facts
	{
		/// The pull request's repository, `OWNER/NAME`; empty with no review.
		std::string Repository;
		/// The head, seven characters.
		std::string Head;
		/// The review was read sparsely: a private copy holds its files only.
		bool Sparse = false;
		/// Why the last workspace check could not make the workspace.
		std::optional<application::agent_workspace_unavailable_reason> WorkspaceReason;

		auto operator<=>(const agent_setup_facts&) const = default;
	};

	/// \brief [[BPR-1753]], RFC-BPR-0092 (owner answer Q1 A). The
	/// Agent tab's setup, in place of the conversation: Agent, Repository,
	/// Check it works, each folding to one line with **Change** once done.
	///
	/// \details Presentation only. The host's projections say what was found,
	/// chosen and checked; the words for each state are written here. Which
	/// step is open is this view's own: the current one, or the one whose
	/// **Change** was pressed. The setup shows once the host knows a step is
	/// missing (the agents looked for and the repository's link checked), and
	/// keeps showing until both checks pass, so a new window with a saved
	/// agent and link opens on the conversation.
	class agent_setup_view final : public QWidget
	{
	public:
		explicit agent_setup_view(QWidget* aParent = nullptr);

		void set_intents(agent_setup_intents aIntents);
		/// \brief How Custom agent… asks for the entry; a test answers itself.
		void set_entry_editor(agent_entry_editor aEditor);
		/// Called whenever `needed()` or the ready line may have changed.
		void set_change_observer(std::function<void()> aObserver);
		/// \brief [[BPR-2215]]. The clock a running workspace check's time is
		/// read on, the one its start was stamped on; a test's own.
		void set_clock(steady_milliseconds aClock) { Clock = std::move(aClock); }

		void present(const application::agent_setup_projection& aSetup, const application::clone_link_projection& aClones, const agent_setup_facts& aFacts);
		/// **Set up agent…** and **Change repository folder…**: show the
		/// setup with that step open.
		void begin(core::setup_step aStep);

		/// The setup is in place of the conversation.
		[[nodiscard]] auto needed() const noexcept -> bool { return Active; }
		/// The setup just finished; the conversation shows the ready line once.
		[[nodiscard]] auto take_ready() -> bool;
		/// "Claude Code is ready" and its line, for the conversation.
		[[nodiscard]] auto ready_title() const -> QString;
		[[nodiscard]] auto ready_text() const -> QString;
		[[nodiscard]] auto open_step() const noexcept -> core::setup_step { return Open; }
		/// \brief [[BPR-1847]]. The setup as last presented: its step and
		/// checks, which the Agent tab's suggestions wait on.
		[[nodiscard]] auto projection() const noexcept -> const application::agent_setup_projection& { return Setup; }
		[[nodiscard]] auto step_text() const -> QString;
		/// \brief [[BPR-2256]]. The loading state, shown alone while the pull
		/// request's host policy is not yet known.
		[[nodiscard]] auto loading_state() const noexcept -> QWidget* { return Loading; }

	private:
		void               rebuild();
		void               build_agent(QVBoxLayout& aBody);
		void               build_repository(QVBoxLayout& aBody);
		void               build_check(QVBoxLayout& aBody);
		void               build_no_clone_choice(QVBoxLayout& aBody);
		[[nodiscard]] auto agent_name() const -> QString;
		/// The chosen custom agent's own name for its kind, or the plain name.
		[[nodiscard]] auto  name_for(core::setup_agent aAgent) const -> QString;
		void                add_custom_agent();
		agent_entry_editor  Editor = default_agent_entry_editor();
		steady_milliseconds Clock;
		[[nodiscard]] auto  workspace_words() const -> QString;

		agent_setup_intents                 Intents;
		std::function<void()>               Changed;
		application::agent_setup_projection Setup;
		application::clone_link_projection  Clones;
		agent_setup_facts                   Facts;
		std::optional<core::setup_step>     Editing;
		std::optional<core::setup_agent>    Picked;
		/// The entry of the card picked with `Picked`; 0 for a found agent.
		std::uint32_t              PickedEntry = 0U;
		std::optional<std::string> PickedClone;
		/// RFC-BPR-0136 ([[BPR-2539]]). The folder line typed into, kept by a
		/// rebuild for the same card.
		QPointer<QLineEdit> KeptFolder;
		/// [[BPR-1879]]. Which no-clone card the reviewer chose; none chosen
		/// is the first offered (Use my clone when it is).
		enum class no_clone_pick : std::uint8_t { link,
												  keep,
												  pull_request };
		std::optional<no_clone_pick> NoClonePick;
		/// [[BPR-1879]]. The repository whose clone folders the step last
		/// searched by itself, so it searches once, not on every rebuild.
		std::optional<std::string> AutoSearched;
		core::setup_step           Open             = core::setup_step::agent;
		bool                       Active           = false;
		bool                       Ready            = false;
		bool                       AgentDetailsOpen = false;
		bool                       WorkspaceLogOpen = false;
		QVBoxLayout*               Steps            = nullptr;
		QLabel*                    Intro            = nullptr;
		/// [[BPR-2256]], owner amendment 2026-11-18. In place of the title,
		/// steps and footer while no host policy was observed.
		QLabel*  Title   = nullptr;
		QWidget* Footer  = nullptr;
		QWidget* Loading = nullptr;
	};

	/// \brief [[BPR-1753]], RFC-BPR-0092 Ready. What one review
	/// request's brief holds, in numbers and names, for **What the agent gets**.
	struct agent_ready_facts
	{
		std::string                Repository;
		std::uint64_t              Number = 0U;
		std::string                Title;
		std::string                BaseBranch;
		std::string                Base;
		std::string                Head;
		std::size_t                Files      = 0U;
		std::size_t                Threads    = 0U;
		std::size_t                Unresolved = 0U;
		std::optional<std::string> Clone;
		bool                       Sparse = false;
	};

	/// \brief **What the agent gets**, one line per part of the brief.
	[[nodiscard]] auto agent_ready_gets(const agent_ready_facts& aFacts) -> QString;

	/// \brief [[BPR-1753]]. The words for a workspace that could not be
	/// made: what happened, then what to do ([[BPR-1738]]).
	/// Include the head when the review supplies it.
	[[nodiscard]] auto workspace_unavailable_words(application::agent_workspace_unavailable_reason aReason, const QString& aHead = { }) -> QString;

	/// \brief [[BPR-1753]]. The words for a setup check that failed,
	/// for the setup and for a later Ask that failed for the same reason.
	[[nodiscard]] auto setup_failure_words(core::agent_setup_failure aFailure, const QString& aAgent, const QString& aDetail) -> QString;

	/// \brief [[BPR-2256]]. A pull request's server maps no agent policy, so
	/// no agent is allowed there: the send refusal and the setup's cards say
	/// it in these words.
	[[nodiscard]] auto host_not_mapped_words() -> QString;

	/// \brief [[BPR-2256]]. What an agent's card says about its host's
	/// verdict, every view that shows setup rows using this one mapping:
	/// nothing while it is permitted; that the pull request is still loading
	/// while no policy was observed (`agent_setup_projection::PolicyPending`),
	/// however the core refused it then; otherwise the refusal's own reason.
	[[nodiscard]] auto agent_verdict_words(const core::agent_invocation_verdict& aVerdict, bool aPolicyObserved) -> QString;

	/// \brief The command a reviewer runs to sign the agent in.
	[[nodiscard]] auto sign_in_command(core::setup_agent aAgent) -> QString;
	/// [[BPR-2500]]. The checked entry's program and folder only.
	[[nodiscard]] auto check_sign_in_command(const application::agent_setup_projection& aSetup) -> QString;
	/// \brief The command the check runs, as the setup names it.
	[[nodiscard]] auto status_command(core::setup_agent aAgent) -> QString;

	/// \brief [[BPR-1859]]. The chosen entry's own name for an agent of
	/// its kind, else the agent's plain name; the setup and Settings' Check
	/// agent say the same.
	[[nodiscard]] auto setup_agent_name(const application::agent_setup_projection& aSetup, core::setup_agent aAgent) -> QString;

	/// \brief [[BPR-1859]]. What the agent row of Check it works proves:
	/// "Claude Code is signed in", "… is available" or the wrapper's line.
	/// [[BPR-2320]]. For the entry the check ran on, by its own name: a
	/// custom agent's row says what its check ran ("… check command passes",
	/// "… instructions reach the model"), never that it is signed in.
	/// `aAgent` names the agent when no entry is known.
	[[nodiscard]] auto agent_check_words(const application::agent_setup_projection& aSetup, const QString& aAgent) -> QString;

	/// \brief [[BPR-2320]]. The name of the entry the shown or running check
	/// is for, else `aFallback`.
	[[nodiscard]] auto checked_agent_name(const application::agent_setup_projection& aSetup, const QString& aFallback) -> QString;

	/// \brief [[BPR-2320]]. The words for the shown check's failure, naming
	/// the entry it checked and the step that failed; `aFallback` names the
	/// agent when no entry is known.
	[[nodiscard]] auto agent_check_failure_words(const application::agent_setup_projection& aSetup, const QString& aFallback) -> QString;

	/// \brief [[BPR-1859]]. A check row's mark and its colour, from the
	/// palette: a ring not run, a part-filled ring running, a tick passed, a
	/// cross failed.
	/// \brief [[BPR-2051]]. The setup's passed and failed colours, for a mark
	/// drawn elsewhere (the Agents roster's rings, the footer's setup state).
	[[nodiscard]] auto setup_passed_colour(const QPalette& aPalette) -> QColor;
	[[nodiscard]] auto setup_failed_colour(const QPalette& aPalette) -> QColor;
	[[nodiscard]] auto setup_check_mark(core::setup_check_state aState, const QPalette& aPalette) -> std::pair<QString, QColor>;
} // namespace bpr::qt

#endif // BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_AGENT_SETUP_VIEW_HPP
