#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_AUTHOR_WORKTREE_DIALOG_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_AUTHOR_WORKTREE_DIALOG_HPP

#include "bpr/application/author_worktree.hpp"
#include "bpr/core/address_feedback.hpp"

#include <QDialog>
#include <QString>

#include <functional>
#include <optional>
#include <string>
#include <vector>

class QButtonGroup;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QWidget;

namespace bpr::qt {
	/// \brief [[BPR-2460]]. The gestures of Author's worktree row and its
	/// set-up dialog. Each leaves for the host; nothing here reads a folder
	/// or runs Git.
	struct author_worktree_dispatch
	{
		/// Choose Existing…, with the folder the author named.
		std::function<void(const std::string& aLocation)> ChooseExisting;
		/// The dialog's clone and destination changed: ask for the plan.
		/// An empty destination is beside the clone.
		std::function<void(const std::string& aClone, const std::string& aParent)> Plan;
		/// Set Up Worktree: run the plan shown.
		std::function<void()> SetUp;
		/// Stop a set-up that is running.
		std::function<void()> Stop;
		/// The dialog was closed without setting one up.
		std::function<void()> Dismiss;
		/// Open Worktree: the draft already set up for this pull request.
		std::function<void(const core::local_draft_id& aDraft)> Open;
		/// [[BPR-2633]]. Fetch and Update: the update the last refusal planned.
		std::function<void()> Update;
		/// [[BPR-2664]]. Fetch and Update for the worktree at `aLocation`,
		/// already this pull request's and behind it: judged, updated and
		/// judged again on the one press.
		std::function<void(const std::string& aLocation)> UpdateExisting;
	};

	/// \brief Asks the person for a folder: the title, and where to start.
	/// Empty when they cancel. A course replaces the system's dialog with it.
	using author_folder_chooser = std::function<QString(const QString& aTitle, const QString& aStart)>;

	/// \brief What the row says of the worktree, in the author's words:
	/// "Not checked out on this Mac", "Reading the folder…", "Setting up the
	/// worktree…" or "Set up on this Mac".
	[[nodiscard]] auto author_worktree_state_text(const application::author_worktree_projection& aProjection) -> QString;

	/// \brief [[BPR-2510]]. What the row says under its state: why the last
	/// folder was refused, or that the worktree remembered for the pull
	/// request no longer serves and was looked for again. Empty otherwise.
	[[nodiscard]] auto author_worktree_notice_text(const application::author_worktree_projection& aProjection) -> QString;

	/// \brief Owner, 2026-12-08: "it finds my worktree but then it's a bunch
	/// of clicks to use it". The folder Use Found Worktree uses on its own
	/// press, when the core offers the only one found at once; none when the
	/// press opens the set-up dialog to choose.
	[[nodiscard]] auto author_worktree_found_at_once(const application::author_worktree_projection& aProjection) -> std::optional<std::string>;
	/// \brief Use Found Worktree's words: without the ellipsis when its press
	/// uses the worktree, with it when it opens the dialog.
	[[nodiscard]] auto author_use_found_text(const application::author_worktree_projection& aProjection) -> QString;
	[[nodiscard]] auto author_use_found_tip(const application::author_worktree_projection& aProjection) -> QString;

	/// \brief [[BPR-2633]]. Fetch and Update's tip: what it does, and the two
	/// commands it runs; empty when no update is planned.
	[[nodiscard]] auto author_update_worktree_tip(const application::author_worktree_projection& aProjection) -> QString;

	/// \brief [[BPR-2510]]. How the dialog's clone was found, in the author's
	/// words: linked for agent setup, or in their clone folders.
	[[nodiscard]] auto author_worktree_found_text(const application::author_worktree_discovery& aDiscovery) -> QString;

	/// \brief Why a folder was refused or a set-up stopped, and what to do
	/// about it, in plain words; empty for an accepted outcome. Git's own
	/// words follow a refused fetch or add.
	[[nodiscard]] auto author_worktree_refusal_text(const application::author_worktree_outcome& aOutcome, const core::pull_request_checkout& aPullRequest) -> QString;
	/// \brief The same for a clone that gives no plan.
	[[nodiscard]] auto author_worktree_refusal_text(core::worktree_refusal aRefusal, const core::pull_request_checkout& aPullRequest) -> QString;

	/// \brief RFC-BPR-0122 ([[BPR-2105]]). How the worktree stands to the pull
	/// request it answers, in the author's words: a short state and the
	/// sentence under it. Equal and ahead are labelled; behind, diverged and a
	/// missing head are a recovery task naming both commits.
	struct feedback_head_words
	{
		QString State;
		QString Detail;
	};
	[[nodiscard]] auto feedback_head_words_of(const core::feedback_head& aHead, const QString& aBranch, bool aUpdateOffered = false) -> feedback_head_words;

	/// \brief The same words for a drawer's label: a zero-width break after
	/// each path and name separator and inside any long unbroken run, so a
	/// folder, a branch or Git's own words wrap at the drawer's edge instead
	/// of widening it. No drawer pans sideways.
	[[nodiscard]] auto author_worktree_wrappable(const QString& aWords) -> QString;

	/// \brief [[BPR-2460]]. Set Up a Worktree: the clone of the pull
	/// request's repository to add a worktree to, the folder it goes in, and
	/// the exact Git commands that run when Set Up Worktree is pressed.
	///
	/// \details The dialog decides nothing. The core plans (the remote, the
	/// folder's name, the commands) and the host answers each change of the
	/// two folders with a projection; the dialog shows the plan or the reason
	/// there is none, and enables Set Up Worktree only while a plan is shown.
	/// It closes itself when a set-up is accepted. [[BPR-2510]]. It opens on
	/// the clone the host found for the pull request, saying how it was
	/// found; while that clone already has a worktree on the pull request the
	/// dialog lists it (or each, to choose among) with Use This Worktree in
	/// place of the set-up. The author can still name another clone.
	class author_worktree_dialog final : public QDialog
	{
	public:
		explicit author_worktree_dialog(QWidget* aParent = nullptr);

		void set_dispatch(author_worktree_dispatch aDispatch);
		void set_folder_chooser(author_folder_chooser aChooser);
		/// \brief The host's latest word: the plan, the activity, the outcome.
		void present(const application::author_worktree_projection& aProjection);
		/// \brief Opens on a pull request: its clone the one the host found,
		/// if any, and the destination empty.
		void begin(const application::author_worktree_projection& aProjection);

		[[nodiscard]] auto clone_field() const noexcept -> QLineEdit* { return Clone; }
		[[nodiscard]] auto parent_field() const noexcept -> QLineEdit* { return Parent; }
		[[nodiscard]] auto clone_state() const noexcept -> QLabel* { return CloneState; }
		[[nodiscard]] auto destination() const noexcept -> QLabel* { return Destination; }
		[[nodiscard]] auto commands() const noexcept -> QPlainTextEdit* { return Commands; }
		[[nodiscard]] auto result_label() const noexcept -> QLabel* { return Result; }
		[[nodiscard]] auto set_up_button() const noexcept -> QPushButton* { return SetUp; }
		[[nodiscard]] auto cancel_button() const noexcept -> QPushButton* { return Cancel; }
		/// [[BPR-2510]]. How the clone was found, the worktrees already on
		/// the pull request, and Use This Worktree.
		[[nodiscard]] auto found_label() const noexcept -> QLabel* { return Found; }
		[[nodiscard]] auto candidates() const noexcept -> QWidget* { return Candidates; }
		[[nodiscard]] auto use_button() const noexcept -> QPushButton* { return Use; }
		/// \brief Everything the dialog says, as one block for a course.
		[[nodiscard]] auto text() const -> QString;

	protected:
		void done(int aResult) override;

	private:
		void ask_plan();
		void choose(QLineEdit& aField, const QString& aTitle);
		/// [[BPR-2510]]. Lists the clone's worktrees on the pull request, one
		/// choice each; the only one is chosen already.
		void present_existing(const core::worktree_selection& aExisting);
		void use_chosen();

		author_worktree_dispatch                Dispatch;
		author_folder_chooser                   Chooser;
		application::author_worktree_projection Projection;
		QLabel*                                 Intro       = nullptr;
		QLabel*                                 CloneLabel  = nullptr;
		QLineEdit*                              Clone       = nullptr;
		QLabel*                                 CloneState  = nullptr;
		QLabel*                                 Found       = nullptr;
		QWidget*                                Candidates  = nullptr;
		QButtonGroup*                           Choices     = nullptr;
		QLabel*                                 ParentLabel = nullptr;
		QPushButton*                            ParentPick  = nullptr;
		QLineEdit*                              Parent      = nullptr;
		QLabel*                                 Destination = nullptr;
		QLabel*                                 RunsCaption = nullptr;
		QPlainTextEdit*                         Commands    = nullptr;
		QLabel*                                 RunsNote    = nullptr;
		QLabel*                                 Result      = nullptr;
		QPushButton*                            SetUp       = nullptr;
		QPushButton*                            Use         = nullptr;
		QPushButton*                            Cancel      = nullptr;
		/// [[BPR-2510]]. The worktrees the choices stand for, in their order.
		std::vector<std::string> Listed;
		/// The folders the last plan was asked for.
		QString AskedClone;
		QString AskedParent;
		/// The folder the Set Up last pressed was to make: its outcome is
		/// this dialog's to show, whatever the host's plan has become since.
		QString RunningPath;
		bool    Began = false;
	};
} // namespace bpr::qt

#endif // BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_AUTHOR_WORKTREE_DIALOG_HPP
