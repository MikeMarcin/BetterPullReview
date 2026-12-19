#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_LOCAL_DRAFT_PARTS_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_LOCAL_DRAFT_PARTS_HPP

#include "bpr/application/appearance_runtime_ports.hpp"
#include "bpr/application/file_reveal.hpp"
#include "bpr/application/local_changes_host.hpp"
#include "bpr/application/local_draft_workbench.hpp"
#include "bpr/core/author_mode.hpp"
#include "bpr/core/feedback_evaluation.hpp"
#include "bpr/core/feedback_fix.hpp"
#include "bpr/core/feedback_replies.hpp"
#include "bpr/core/feedback_report.hpp"
#include "bpr/core/file_manager_reveal.hpp"
#include "bpr/core/tour_authoring.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/code_sample_painter.hpp"
#include "bpr/qt/local_changes_panel.hpp"
#include "bpr/qt/local_draft_workflow_area.hpp"
#include "bpr/qt/view_picker.hpp"

#include <QObject>
#include <QPointer>
#include <QString>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

class QAction;
class QComboBox;
class QFont;
class QLabel;
class QLineEdit;
class QListWidget;
class QMenu;
class QPushButton;
class QTimer;
class QToolButton;
class QWidget;

namespace bpr::qt {
	class disclosure_button;
	class local_draft_workflow_area;
	class editor_find;
	class suggestion_editor;

	/// \brief RFC-BPR-0113 AC05. The answer to the unsaved-edits question.
	enum class unsaved_edits_answer : std::uint8_t {
		/// Save, then leave once the save has written.
		save,
		/// Leave; nothing is written.
		discard,
		/// Stay with the edits.
		cancel,
	};

	/// \brief The gestures a local draft's additions send to their host.
	struct local_draft_dispatch
	{
		std::function<void(const std::string&)>                     OpenFile;
		std::function<void(const std::string&, bool)>               Include;
		std::function<void()>                                       Refresh;
		std::function<void(std::uint64_t)>                          ShowCandidate;
		std::function<void(const std::string&, const std::string&)> AddNote;
		std::function<void(std::uint64_t)>                          RemoveNote;
		std::function<void(const std::string&)>                     Rename;
		std::function<void(core::local_draft_target)>               ChooseTarget;
		std::function<void()>                                       Rebind;
		/// The author has confirmed; the host removes the private preparation.
		std::function<void()> Discard;
		std::function<void()> Close;
		/// Author state: opens a file of Local Changes' comparison, or the Edit view's file.
		std::function<void(const std::string&)> OpenLocalFile;
		/// Author state: Save writes the edited bytes if the disk still holds the read ones.
		std::function<void(const std::string&, std::vector<std::uint8_t>, std::vector<std::uint8_t>)> Save;
		/// Create Draft PR…: opens the publishing steps.
		std::function<void()> CreatePullRequest;
		/// RFC-BPR-0115 ([[BPR-2069]]). Fix and Check the fix on a Local
		/// comment, and the author's own Resolve or Reopen. Without FixNote
		/// or CheckFix its button is absent ([[BPR-2588]]).
		std::function<void(std::uint64_t)>       FixNote;
		std::function<void(std::uint64_t)>       CheckFix;
		std::function<void(std::uint64_t, bool)> ResolveNote;
		/// RFC-BPR-0122 ([[BPR-2106]]). A feedback item's private
		/// disposition (none clears it), with what the author had seen; and
		/// where Feedback's conversations are on the latest candidate.
		std::function<void(std::string, std::optional<core::feedback_disposition>, std::string)> SetFeedbackDisposition;
		std::function<void(std::vector<core::feedback_item_anchor>)>                             PlaceFeedback;
		/// RFC-BPR-0123 ([[BPR-2108]]). Evaluate feedback with this brief;
		/// Accept the proposals of these items of the list shown; and Stop the
		/// question with the agent. Without EvaluateFeedback the control is
		/// absent.
		std::function<bool()>                                FeedbackAgentReady;
		std::function<void(core::feedback_evaluation_brief)> EvaluateFeedback;
		/// [[BPR-2634]]. Ask for a suggestion, for one item or for all: the
		/// core's plan of what the ask covers and the brief for its items.
		/// Without it the controls are absent.
		std::function<void(core::feedback_suggestion_plan, core::feedback_evaluation_brief)> SuggestFeedback;
		std::function<std::size_t(const core::feedback_list&, std::vector<std::string>)>     AcceptFeedback;
		/// RFC-BPR-0145 ([[BPR-2571]]). An answer to Needs your answer.
		std::function<void(std::string, std::string)> AnswerFeedback;
		std::function<void()>                         StopAsking;
		/// RFC-BPR-0123 ([[BPR-2109]]). Fix accepted items (or one item's
		/// Fix): a change run with this brief; and Check the fix, a read-only
		/// question. Without FixFeedback, Fix and Implement are absent.
		std::function<void(core::feedback_fix_brief)>      FixFeedback;
		std::function<void(core::feedback_check_question)> CheckFeedback;
		/// RFC-BPR-0123 ([[BPR-2110]]). Draft replies: a read-only question
		/// with this brief. Without it the control is absent.
		std::function<void(core::feedback_reply_brief)> DraftReplies;
		/// [[BPR-2673]]. Reveal a file of the author's worktree in the
		/// platform's file manager, by its path relative to the worktree
		/// (empty: the worktree folder). The host joins it to the worktree it
		/// is bound to. Without it no reveal is offered.
		std::function<void(const std::string&)> Reveal;
		/// [[BPR-2673]]. The file manager that names the action.
		core::file_manager FileManager = core::file_manager::finder;
	};

	/// \brief [[BPR-2196]]. What the window decided for Author, through the core.
	struct local_draft_author_mode
	{
		core::author_case    Case    = core::author_case::local_draft;
		core::author_handoff Handoff = core::author_handoff::create_draft_pull_request;
		/// Ready for review and Publish update…: whether they can be pressed now.
		bool                   HandoffEnabled = false;
		core::author_checklist Checklist;
		/// RFC-BPR-0133. Where the tour stands, for the checklist's Review
		/// tour row.
		core::tour_workflow_row Tour;
		/// [[BPR-2653]]. Where Feedback stands, for the checklist's Feedback row.
		local_draft_feedback_view Feedback;
	};

	/// \brief Lines chosen in the window's comparison: a file of the latest
	/// candidate and its new-side lines.
	struct local_draft_lines
	{
		std::string   Path;
		std::uint32_t First = 0;
		std::uint32_t Last  = 0;
	};

	/// \brief What the parts lend: the comparison's selection, and arriving
	/// at lines there.
	struct local_draft_page_links
	{
		std::function<std::optional<local_draft_lines>()>                     Selection;
		std::function<void(const std::string&, std::uint32_t, std::uint32_t)> Reveal;
	};

	/// \brief What a local draft adds to the pull request window (RFC-BPR-0108
	/// as amended by the owner, 2026-11-13: "augment the real PR window, do not
	/// rebuild it").
	///
	/// \details Not a page. The window shows a draft in its own review surface,
	/// with its own Files tree, Search tab, diff viewer, Overview, drawers and
	/// status bar; these are the only parts a draft adds, each placed by the
	/// window in a slot of its own:
	///
	/// - the review bar's leading controls: the candidate pop-up and, in author
	///   state, the branch with its ahead and behind counts;
	/// - the review bar's trailing controls: where publishing stands and
	///   Create Draft PR…;
	/// - a notice row for a recovery or a target choice, shown only when there
	///   is one;
	/// - the Files tab's footer: the working files a candidate can include,
	///   behind a disclosure;
	/// - the Local Changes tab (author state only, always present then);
	/// - the Edit view's page (the view picker's third view);
	/// - the Notes tab's page;
	/// - Author's Workflow tab page: the author's checklist and the publish
	///   steps ([[BPR-2196]]; a local draft has no Status tab until its pull
	///   request exists).
	///
	/// The Tour tab is the window's own Tour panel, and the description is
	/// Overview's own (RFC-BPR-0110 as amended, owner 2026-11-13: "stick with
	/// the PR view and just augment it"); the composition presents the
	/// draft's tour and description in them.
	///
	/// It decides nothing and performs no effect: gestures leave through
	/// `local_draft_dispatch`.
	class local_draft_parts final : public QObject
	{
	public:
		explicit local_draft_parts(QWidget* aOwner);
		~local_draft_parts() override;

		local_draft_parts(const local_draft_parts&)                    = delete;
		auto operator=(const local_draft_parts&) -> local_draft_parts& = delete;
		local_draft_parts(local_draft_parts&&)                         = delete;
		auto operator=(local_draft_parts&&) -> local_draft_parts&      = delete;

		void set_dispatch(local_draft_dispatch aDispatch);
		/// \brief How a tour stop reads the lines selected in the window's
		/// comparison and reveals a stop's lines there.
		void set_comparison_links(std::function<std::optional<local_draft_lines>()> aSelection, std::function<void(const std::string&, std::uint32_t, std::uint32_t)> aReveal);
		void present(const application::local_draft_workbench_projection& aProjection);
		/// \brief Author state's projection, from its own host.
		void present_local(const application::local_changes_projection& aProjection);
		void set_code_font(const QFont& aFont);
		/// \brief The Edit view's syntax colours, adopted when they describe the text it holds.
		/// \details [[BPR-2675]]. The text it holds now, edited or not: an
		/// answer for any other text is stale and dropped.
		void adopt_edit_syntax(const std::string& aDocument, application::shared_token_spans aSpans);
		/// \brief [[BPR-2675]]. Asks for the colours of the Edit view's text
		/// (its path and its text), once typing pauses after an edit.
		void set_edit_syntax_dispatch(std::function<void(const std::string&, const std::string&)> aDispatch);
		/// \brief How long typing pauses before the edited text's colours are asked for.
		static constexpr int edit_syntax_pause_ms = 120;
		/// \brief The panes' code colours, variant and font, so the Edit view reads as Review does.
		void adopt_appearance(const appearance_profile& aProfile);

		// The window's slots.
		[[nodiscard]] auto bar_leading() const noexcept -> QWidget*;
		[[nodiscard]] auto bar_trailing() const noexcept -> QWidget*;
		[[nodiscard]] auto notice_row() const noexcept -> QWidget*;
		[[nodiscard]] auto files_footer() const noexcept -> QWidget*;
		[[nodiscard]] auto local_changes() const noexcept -> local_changes_panel*;
		[[nodiscard]] auto edit_page() const noexcept -> QWidget*;
		[[nodiscard]] auto notes_page() const noexcept -> QWidget*;
		[[nodiscard]] auto workflow_page() const noexcept -> QWidget*;
		/// \brief [[BPR-2196]]. Author's case, handoff and checklist, as the core decided them.
		void               present_author_mode(const local_draft_author_mode& aAuthorMode);
		[[nodiscard]] auto author_mode() const noexcept -> const local_draft_author_mode& { return AuthorMode; }

		// What the window reads.
		[[nodiscard]] auto projection() const noexcept -> const application::local_draft_workbench_projection&;
		[[nodiscard]] auto local_projection() const noexcept -> const application::local_changes_projection&;
		/// \brief Author state: the window is on the author's own worktree.
		[[nodiscard]] auto author() const noexcept -> bool;
		/// \brief The title row's text: the repository, the number when there is one, the title.
		[[nodiscard]] auto window_title() const -> QString;
		[[nodiscard]] auto title_text() const -> QString;
		/// \brief The status bar's draft part (rich text): candidate, uncommitted and to push.
		[[nodiscard]] auto status_text(int aFile, int aFiles) const -> QString;
		/// \brief Why the Edit view is refused for the file shown, or empty.
		[[nodiscard]] auto edit_refusal() const -> QString;
		/// \brief The Edit view's file, when one is open.
		[[nodiscard]] auto edit_path() const -> const std::string&;
		/// \brief The Edit view's text as read, for its syntax request.
		[[nodiscard]] auto edit_document() const -> std::string;

		/// \brief Arrives at lines: Review, that file, those lines selected, on
		/// candidate `aCandidate` (0: the latest).
		void reveal(const std::string& aPath, std::uint32_t aFirst, std::uint32_t aLast, std::uint64_t aCandidate = 0U);
		/// \brief RFC-BPR-0122 ([[BPR-2106]]). Feedback's gestures, through the dispatch.
		void set_feedback_disposition(std::string aItem, std::optional<core::feedback_disposition> aDisposition, std::string aSeen);
		void place_feedback(std::vector<core::feedback_item_anchor> aAnchors);
		/// \brief RFC-BPR-0123 ([[BPR-2108]]). Evaluate feedback, Accept and
		/// Stop, through the dispatch.
		[[nodiscard]] auto evaluation_offered() const -> bool;
		/// \brief Whether the composed evaluation runner has a selected eligible agent.
		[[nodiscard]] auto feedback_agent_ready() const -> bool;
		void               evaluate_feedback(core::feedback_evaluation_brief aBrief);
		/// \brief [[BPR-2634]]. Ask for a suggestion, through the dispatch.
		[[nodiscard]] auto suggestions_offered() const -> bool;
		void               suggest_feedback(core::feedback_suggestion_plan aPlan, core::feedback_evaluation_brief aBrief);
		auto               accept_feedback(const core::feedback_list& aList, std::vector<std::string> aItems) -> std::size_t;
		void               answer_feedback(std::string aItem, std::string aText);
		void               stop_asking();
		/// \brief RFC-BPR-0123 ([[BPR-2109]]). Fix and Check the fix on
		/// feedback items, through the dispatch.
		[[nodiscard]] auto feedback_fix_offered() const -> bool;
		void               fix_feedback(core::feedback_fix_brief aBrief);
		void               check_feedback(core::feedback_check_question aQuestion);
		[[nodiscard]] auto feedback_replies_offered() const -> bool;
		void               draft_replies(core::feedback_reply_brief aBrief);
		/// \brief The lines selected in the window's comparison of the latest
		/// candidate, for a tour stop.
		[[nodiscard]] auto selected_lines() const -> std::optional<local_draft_lines>;
		/// \brief The window opened a file of the candidate (Files or Search);
		/// in the Edit view the same file opens in the editor too.
		void open_file(const std::string& aPath, bool aEditing);
		/// \brief Replaces the discard question, for a course that cannot answer one.
		void set_discard_question(std::function<bool()> aQuestion);
		/// \brief RFC-BPR-0113 AC05. The Edit view holds edits not yet saved.
		[[nodiscard]] auto unsaved_edits() const noexcept -> bool;
		/// \brief RFC-BPR-0113 AC05. Before the Edit view's file is replaced
		/// (by `aNext`, or by nothing when the draft, window or application is
		/// left): asks first when edits are unsaved, Save, Discard or Cancel.
		/// True: leave now (nothing unsaved, or Discard, which writes nothing).
		/// False: stay; after Save, `aThen` runs once the save has written,
		/// and not at all when the file changed on disk meanwhile.
		[[nodiscard]] auto settle_unsaved_edits(const std::string& aNext = { }, std::function<void()> aThen = { }) -> bool;
		/// \brief Replaces the unsaved-edits question, for a course.
		void set_unsaved_question(std::function<unsaved_edits_answer(const QString&)> aQuestion);
		/// \brief Replaces Rename…'s question, for a course: the title chosen, or none.
		void set_rename_question(std::function<std::optional<QString>(const QString&)> aQuestion);
		/// \brief Rename… in the candidate pop-up: the pull request's title.
		void ask_rename();
		/// \brief [[BPR-2673]]. Adds the reveal ("Reveal in Finder", "Show
		/// in Explorer", "Show in File Manager") for a worktree path (empty:
		/// the worktree folder) to a menu, when the core offers it: the window
		/// is on the author's own worktree, the path is admitted and the file
		/// is not deleted. Null when it is not offered.
		auto add_reveal_action(QMenu& aMenu, const std::string& aPath, const QString& aObjectName, bool aDeleted = false) -> QAction*;
		/// \brief [[BPR-2673]]. What the status bar says of a reveal: why it
		/// failed, or that a folder was opened instead; empty when the item
		/// was shown.
		[[nodiscard]] static auto reveal_outcome_text(const application::file_reveal_outcome& aOutcome, core::file_manager aManager) -> QString;

		// Controls, for courses.
		[[nodiscard]] auto identity() const noexcept -> QLabel*;
		[[nodiscard]] auto notice() const noexcept -> QLabel*;
		[[nodiscard]] auto working() const noexcept -> QListWidget*;
		[[nodiscard]] auto working_disclosure() const noexcept -> disclosure_button*;
		[[nodiscard]] auto notes() const noexcept -> QListWidget*;
		[[nodiscard]] auto note_editor() const noexcept -> QLineEdit*;
		/// \brief RFC-BPR-0115 ([[BPR-2069]]). The selected Local comment's
		/// Fix, Check the fix and Resolve (or Reopen).
		[[nodiscard]] auto note_fix_button() const noexcept -> QPushButton*;
		[[nodiscard]] auto note_check_button() const noexcept -> QPushButton*;
		[[nodiscard]] auto note_resolve_button() const noexcept -> QPushButton*;
		/// \brief Whether a Fix (a change run) and a Check the fix (a
		/// read-only question) may start now, and why not.
		void               set_note_agent_state(bool aFix, const QString& aFixWhy, bool aCheck, const QString& aCheckWhy);
		[[nodiscard]] auto refresh_button() const noexcept -> QPushButton*;
		[[nodiscard]] auto discard_button() const noexcept -> QPushButton*;
		[[nodiscard]] auto close_button() const noexcept -> QPushButton*;
		/// \brief The candidate pop-up; its menu lists the candidates, Refresh and Discard….
		[[nodiscard]] auto candidates() const noexcept -> QToolButton*;
		[[nodiscard]] auto candidate_actions() const -> QList<QAction*>;
		[[nodiscard]] auto target_repository() const noexcept -> QComboBox*;
		[[nodiscard]] auto target_branch() const noexcept -> QComboBox*;
		[[nodiscard]] auto use_target_button() const noexcept -> QPushButton*;
		[[nodiscard]] auto rebind_button() const noexcept -> QPushButton*;
		[[nodiscard]] auto editor() const noexcept -> suggestion_editor*;
		/// \brief [[BPR-2672]]. Find and replace in the Edit view's file.
		[[nodiscard]] auto edit_find() const noexcept -> editor_find*;
		/// \brief Whether the Edit view holds a file's text, editable or not.
		[[nodiscard]] auto edit_file_open() const noexcept -> bool;
		[[nodiscard]] auto save_button() const noexcept -> QPushButton*;
		[[nodiscard]] auto create_button() const noexcept -> QPushButton*;
		[[nodiscard]] auto branch_button() const noexcept -> QToolButton*;
		/// \brief The author's checklist: the optional workflow (RFC-BPR-0112)
		/// and the draft's publish steps (RFC-BPR-0111), one row per step.
		[[nodiscard]] auto workflow() const noexcept -> local_draft_workflow_area*;

		/// \brief Called after any presentation, so the window lays its slots out again.
		std::function<void()> Changed;
		/// \brief [[BPR-2196]]. Ready for review or Publish update… pressed: the window's to perform.
		std::function<void(core::author_handoff)> HandedOff;

	protected:
		/// \brief [[BPR-2587]]. The Local comments page's palette changed: Fix
		/// and Check the fix wear the accent of the appearance now on screen.
		auto eventFilter(QObject* aWatched, QEvent* aEvent) -> bool override;

	private:
		void build();
		void present_header();
		void present_recovery();
		void present_working();
		void present_notes();
		void present_note_actions();
		void present_bar();
		void present_edit();
		void present_handoff();
		void ask_discard();
		void changed();

		QWidget*                                            Owner = nullptr;
		local_draft_dispatch                                Dispatch;
		application::local_draft_workbench_projection       Projection;
		application::local_changes_projection               LocalProjection;
		std::function<bool()>                               DiscardQuestion;
		std::function<unsaved_edits_answer(const QString&)> UnsavedQuestion;
		/// After Save in the unsaved-edits question: what leaving does once
		/// the save of `PendingPath` has written (a save count above `PendingSaves`).
		std::function<void()> PendingLeave;
		std::string           PendingPath;
		std::uint64_t         PendingSaves = 0U;
		/// The local changes' save count last presented.
		std::uint64_t                                         SavesPresented = 0U;
		std::function<std::optional<QString>(const QString&)> RenameQuestion;
		bool                                                  Presenting = false;

		QPointer<QWidget>             BarLeading;
		QPointer<QWidget>             BarTrailing;
		QPointer<QWidget>             NoticeRow;
		QPointer<QWidget>             FilesFooter;
		QPointer<local_changes_panel> LocalChanges;
		QPointer<QWidget>             EditPage;
		QPointer<QWidget>             NotesPage;
		QPointer<QWidget>             StatusPage;

		QLabel*                                                               Identity          = nullptr;
		QLabel*                                                               Notice            = nullptr;
		QWidget*                                                              TargetRow         = nullptr;
		QComboBox*                                                            TargetRepository  = nullptr;
		QComboBox*                                                            TargetBranch      = nullptr;
		QPushButton*                                                          UseTarget         = nullptr;
		QPushButton*                                                          Rebind            = nullptr;
		QToolButton*                                                          Candidates        = nullptr;
		QMenu*                                                                CandidateMenu     = nullptr;
		QToolButton*                                                          Branch            = nullptr;
		QLabel*                                                               PublishState      = nullptr;
		QPushButton*                                                          Create            = nullptr;
		QPushButton*                                                          Refresh           = nullptr;
		QPushButton*                                                          Discard           = nullptr;
		QPushButton*                                                          Close             = nullptr;
		disclosure_button*                                                    WorkingDisclosure = nullptr;
		QListWidget*                                                          Working           = nullptr;
		QListWidget*                                                          Notes             = nullptr;
		QLineEdit*                                                            NoteEditor        = nullptr;
		QPushButton*                                                          NoteFix           = nullptr;
		QPushButton*                                                          NoteCheck         = nullptr;
		QPushButton*                                                          NoteResolve       = nullptr;
		bool                                                                  NoteFixReady      = false;
		QString                                                               NoteFixWhy;
		bool                                                                  NoteCheckReady = false;
		QString                                                               NoteCheckWhy;
		QLabel*                                                               EditName     = nullptr;
		QLabel*                                                               EditState    = nullptr;
		QPushButton*                                                          Save         = nullptr;
		suggestion_editor*                                                    Editor       = nullptr;
		editor_find*                                                          EditFind     = nullptr;
		local_draft_workflow_area*                                            WorkflowArea = nullptr;
		local_draft_page_links                                                Links;
		local_draft_author_mode                                               AuthorMode;
		std::function<void(const std::string&, std::uint32_t, std::uint32_t)> RevealInComparison;

		/// The Edit view's file, the bytes it read or last wrote, and its edits.
		std::string               EditPath;
		std::vector<std::uint8_t> EditRead;
		bool                      EditDirty = false;
		code_role_colors          SyntaxColors;
		/// The draft last presented; another draft opens on Review.
		std::string PresentedDraft;

		/// [[BPR-2675]]. Asks for the edited text's colours when typing pauses.
		QTimer*                                                     EditSyntaxPause = nullptr;
		std::function<void(const std::string&, const std::string&)> EditSyntaxDispatch;
	};
}

#endif
