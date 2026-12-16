#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_LOCAL_DRAFT_WORKFLOW_AREA_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_LOCAL_DRAFT_WORKFLOW_AREA_HPP

#include "bpr/application/author_worktree.hpp"
#include "bpr/application/local_draft_workbench.hpp"
#include "bpr/core/author_mode.hpp"
#include "bpr/core/feedback_workflow.hpp"
#include "bpr/core/tour_authoring.hpp"

#include <QLineEdit>
#include <QPointer>
#include <QWidget>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

class QButtonGroup;
class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QRadioButton;
class QVBoxLayout;

namespace bpr::qt {
	class tour_publication_banner_view;

	/// \brief RFC-BPR-0111. The gestures of a local draft's publish steps.
	struct local_draft_publication_dispatch
	{
		/// Reads GitHub for the plan, and the worktree against the same branch.
		std::function<void()> Check;
		/// Takes the worktree's newer commits as a candidate, then checks GitHub for it.
		std::function<void()> Refresh;
		/// The author's confirmation of the plan shown, by its digest.
		std::function<void(const std::string&)> Create;
		/// Reads GitHub for a creation whose answer was lost.
		std::function<void()> Recover;
		/// Links the pull request already open from the branch, by number.
		std::function<void(std::uint64_t)> Associate;
		/// Copies the named push for the author's terminal.
		std::function<void(const std::string&)> Copy;
	};

	/// \brief [[BPR-2629]]. The author's push as the Changes host has it, for
	/// the step that offers it.
	struct local_draft_push_view
	{
		/// The author must push by hand: the window offers no Push of its own
		/// (no worktree read, BetterPullReview's Git declined, or nothing it
		/// may push). Only then is Show command offered.
		bool ByHand = true;
		/// The push to run by hand once BetterPullReview's Git was declined;
		/// empty otherwise.
		QString Command;
		/// The worktree is not being read or written, so Push can start.
		bool Idle = true;
		/// What Git said when the last push stopped.
		QString Failure;

		auto operator==(const local_draft_push_view&) const -> bool = default;
	};

	/// \brief The gestures the Workflow tab sends to its host.
	struct local_draft_workflow_dispatch
	{
		/// A workflow by ID, or none.
		std::function<void(std::optional<std::string>)> Select;
		std::function<void()>                           AcceptUpdate;
		std::function<void(core::workflow_publisher)>   Publisher;
		/// A preparation action handed off, with the author's answer when continuing.
		std::function<void(const std::string&, const std::string&)> HandOff;
		/// An agent action asked of its agent.
		std::function<void(const std::string&)> Ask;
		std::function<void(const std::string&)> ReadAnswer;
		std::function<void(const std::string&)> Lost;
		/// The recorded plan handed to the workflow's publisher, by its digest.
		std::function<void(const std::string&, const std::string&)> Publish;
		std::function<void(const std::string&)>                     Reconcile;
		std::function<void(const std::string&)>                     FollowUp;
		std::function<void(const std::string&)>                     ReconcileFollowUp;
		/// Copies a handoff's command for the author's terminal.
		std::function<void(const std::string&)> Copy;
	};

	/// \brief [[BPR-2460]]. The worktree row's buttons, as gestures: each is
	/// drawn only while the core offers it and its gesture has somewhere to
	/// go, so no button of the row can be pressed to no effect.
	struct local_draft_worktree_dispatch
	{
		/// Set Up a Worktree…
		std::function<void()> SetUp;
		/// Choose Existing…
		std::function<void()> ChooseExisting;
		/// Open Worktree: the one already set up for this pull request.
		std::function<void()> Open;
		/// Use Found Worktree: the only one found at once, or the dialog to choose.
		std::function<void()> UseFound;
		/// [[BPR-2633]]. Fetch and Update, beside a refusal it can mend.
		std::function<void()> Update;
	};

	/// \brief [[BPR-2602]], owner 2026-12-09. Update from target with agent, as
	/// the host offers it for the shown pull request's own worktree: the row
	/// is drawn while `Target` is not empty, its button only with `Start`.
	struct author_update_offer
	{
		/// The pull request's target branch; empty: not offered here.
		std::string Target;
		/// It may start now; otherwise `Why` says what to do first.
		bool    Enabled = false;
		QString Why;
		/// What the run does, for the button's tooltip.
		QString Tip;
		/// The update runs now.
		bool                  Running = false;
		std::function<void()> Start;
		/// [[BPR-2602]], owner 2026-12-10: "check box is right after you
		/// start the merge. Where the push will show up... like github
		/// auto-merge option". This run's choice, shown while it runs and
		/// changeable until it ends: push the clean merge when it finishes.
		bool                      PushWhenDone = false;
		std::function<void(bool)> SetPushWhenDone;
		/// How the last update ended, and what became of its push.
		QString Outcome;
	};

	/// \brief [[BPR-2653]]. Feedback's row of the checklist: the core's row,
	/// and the words the window has for what the row's one line leaves out.
	struct local_draft_feedback_view
	{
		core::feedback_workflow_row Row;
		/// The read's counts in full ("4 to answer, 1 waiting on the
		/// reviewer, 1 resolved."), or why there are none: the line's tooltip.
		QString Counts;
		/// The branch's standing and what to do about it, said under the
		/// row while it is a recovery task (`Row.Recovery`).
		QString Standing;
		QString StandingDetail;

		auto operator==(const local_draft_feedback_view&) const -> bool = default;
	};

	/// \brief [[BPR-2196]], RFC-BPR-0112. Author's Workflow tab: the author's
	/// checklist, one row per step.
	///
	/// \details The owner chose this shape on 2026-11-15 (design
	/// `local-draft-workflow-v2`): a filled mark is something BetterPullReview
	/// saw itself; an outlined mark, worded Reported, is something a companion
	/// reported, and nothing a companion returns is drawn filled. Who runs a
	/// row is one glyph whose tooltip says the run model once; the agent
	/// accent is on agent rows alone (X11). The explanations live in tooltips,
	/// so a row is its name, a short state and one small button. The rows and
	/// their marks are the core's (`core::decide_author_checklist`); this
	/// presents them and decides nothing, and every gesture leaves through
	/// `local_draft_workflow_dispatch`.
	///
	/// [[BPR-2629]], RFC-BPR-0111. An unpublished draft's publish steps are
	/// rows here too, and nowhere else (the owner's choice, 2026-12-14, design
	/// `local-draft-publish-steps-v1`, A): the branch with Push, or Show
	/// command and Copy when the author must push by hand, and Check GitHub;
	/// the creation with Create Draft PR, what stopped it in the error role
	/// (X18) and What is sent folded under it, open once it can be created;
	/// the link to a pull request already open instead; and the tour.
	///
	/// [[BPR-2653]]. Author's two documents are opened from here and nowhere
	/// else in the drawer (the owner, 2026-12-16: "Both could just be opened
	/// from a button in workflow"): the Review tour row, with Prepare tour or
	/// Open tour, and for a draft on GitHub the Feedback row, with Open
	/// Feedback Report. Each says where its document stands in one line.
	class local_draft_workflow_area final : public QWidget
	{
	public:
		explicit local_draft_workflow_area(QWidget* aParent = nullptr);

		void set_dispatch(local_draft_workflow_dispatch aDispatch);
		/// \brief The draft's workflow, actions and publishing view.
		void present(const application::local_draft_workbench_projection& aProjection);
		/// \brief The core's checklist for the window's case.
		void present_checklist(const core::author_checklist& aChecklist, core::author_case aCase);
		/// \brief RFC-BPR-0133. Where the tour stands, for the checklist's
		/// Review tour row. Call before `present_checklist`.
		void present_tour(const core::tour_workflow_row& aTour);
		/// \brief RFC-BPR-0133. What the Review tour row says: "Not started",
		/// "Draft, 2 stops, 1 to accept" or "Published".
		[[nodiscard]] static auto tour_state_words(const core::tour_workflow_row& aTour) -> QString;
		/// \brief [[BPR-2460]]. Without a worktree: what the row's buttons do.
		void set_worktree_dispatch(local_draft_worktree_dispatch aDispatch);
		/// \brief [[BPR-2460]]. Where the pull request's worktree stands: the
		/// row's words, its buttons (the core's offer) and the reason a
		/// folder was refused.
		void present_worktree(const application::author_worktree_projection& aWorktree);
		/// \brief RFC-BPR-0133. The Review tour row's Prepare tour or Open tour.
		void set_tour_dispatch(std::function<void()> aOpen);
		/// \brief [[BPR-2653]]. Where Feedback stands, for the checklist's
		/// Feedback row. Call before `present_checklist`.
		void present_feedback(const local_draft_feedback_view& aFeedback);
		/// \brief [[BPR-2653]]. The Feedback row's Open Feedback Report.
		void set_feedback_dispatch(std::function<void()> aOpen);
		/// \brief [[BPR-2508]]. The push row's Push and Compare with GitHub:
		/// the Changes tab's one push control, which pushes when commits wait
		/// and reads GitHub's branch otherwise (the branch menu and Publish
		/// update press it too).
		void set_push_dispatch(std::function<void()> aPush);
		/// \brief [[BPR-2508]], [[BPR-2511]]. The author's push: whether it is
		/// run by hand, and what stopped the last one. A command to run by
		/// hand stays behind Show command until asked for.
		void present_push(local_draft_push_view aPush);
		/// \brief [[BPR-2629]]. The publish steps' Check GitHub, Create Draft
		/// PR, Link to this draft and the failure card's actions.
		void set_publication_dispatch(local_draft_publication_dispatch aDispatch);
		/// \brief [[BPR-2602]]. The Update from target row's button and state.
		void               present_update(author_update_offer aOffer);
		[[nodiscard]] auto update_offer() const noexcept -> const author_update_offer& { return UpdateOffer; }

		[[nodiscard]] auto chooser() const noexcept -> QComboBox* { return Chooser; }
		[[nodiscard]] auto summary() const noexcept -> QLabel* { return Summary; }
		[[nodiscard]] auto headline() const noexcept -> QLabel* { return Headline; }
		[[nodiscard]] auto action_rows() const noexcept -> QWidget* { return Actions; }
		[[nodiscard]] auto built_in_publisher() const noexcept -> QRadioButton* { return BuiltIn; }
		[[nodiscard]] auto external_publisher() const noexcept -> QRadioButton* { return External; }
		/// \brief The core's checklist last presented.
		[[nodiscard]] auto checklist() const noexcept -> const core::author_checklist& { return Checklist; }
		/// \brief A button the rows offer now, by its object name; null when
		/// it is not offered. A presentation makes the rows anew: ask again
		/// after one.
		[[nodiscard]] auto control(const QString& aName) const -> QPushButton*;
		/// \brief A row's name and state, "Push fix/port: 2 commits to push";
		/// empty for no such row.
		[[nodiscard]] auto row_text(std::string_view aId) const -> QString;
		/// \brief The failure card under a publish step; null when none shows.
		[[nodiscard]] auto banner() const -> tour_publication_banner_view*;
		/// \brief What is sent, one "Label value" line per row, folded or not.
		[[nodiscard]] auto sent_text() const -> QString;
		/// \brief The tab's text, tooltips included, as one block for a course
		/// and an accessible reading.
		[[nodiscard]] auto text() const -> QString;

	private:
		/// \brief Where keyboard focus stood in the rows before they were made anew.
		struct held_focus
		{
			QString Row;
			QString Control;
		};
		void rebuild();
		void present_footer();
		void hold_focus();
		void give_focus_back();
		void add_sent(QWidget& aGroup, QVBoxLayout& aRows);
		/// The command to run by hand for a push step; empty when it offers none.
		[[nodiscard]] auto manual_push(const core::checklist_row& aRow) const -> QString;

		local_draft_workflow_dispatch           Dispatch;
		local_draft_publication_dispatch        Publication;
		local_draft_push_view                   Push;
		std::optional<held_focus>               HeldFocus;
		local_draft_worktree_dispatch           Worktree;
		application::author_worktree_projection WorktreeShown;
		std::function<void()>                   OpenTour;
		std::function<void()>                   OpenFeedback;
		std::function<void()>                   PushDispatch;
		bool                                    ManualPushShown = false;
		/// What is sent, opened or closed by the author for this draft and
		/// this readiness; without a choice it is open once Create is offered.
		std::optional<bool> SentOpen;
		bool                SentReady = false;
		std::string         PresentedDraft;
		author_update_offer UpdateOffer;
		/// This run's Push when the merge finishes, updated in place.
		QPointer<QCheckBox> UpdatePushBox;
		/// RFC-BPR-0136 ([[BPR-2539]]). Answers typed into an action that
		/// waits for one, kept by a rebuild for the same action.
		std::vector<QPointer<QLineEdit>>              KeptAnswers;
		application::local_draft_workbench_projection Projection;
		core::author_checklist                        Checklist;
		core::tour_workflow_row                       TourRow;
		local_draft_feedback_view                     Feedback;
		core::author_case                             Case           = core::author_case::local_draft;
		QLabel*                                       HeadlineMark   = nullptr;
		QLabel*                                       Headline       = nullptr;
		QLabel*                                       HeadlineAside  = nullptr;
		QLabel*                                       Summary        = nullptr;
		QWidget*                                      Actions        = nullptr;
		QVBoxLayout*                                  Rows           = nullptr;
		QWidget*                                      PublisherRow   = nullptr;
		QButtonGroup*                                 PublisherGroup = nullptr;
		QRadioButton*                                 BuiltIn        = nullptr;
		QRadioButton*                                 External       = nullptr;
		QWidget*                                      Footer         = nullptr;
		QComboBox*                                    Chooser        = nullptr;
		QLabel*                                       Revision       = nullptr;
		QPushButton*                                  Update         = nullptr;
		bool                                          Presenting     = false;
		bool                                          PublisherShown = false;
	};

	/// \brief What an action's state says, from the author's side, in full
	/// (a row's tooltip).
	[[nodiscard]] auto workflow_state_text(const application::local_draft_workflow_action_view& aAction) -> QString;
} // namespace bpr::qt

#endif
