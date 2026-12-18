#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_WORKBENCH_WINDOW_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_WORKBENCH_WINDOW_HPP
#include "bpr/core/conversation_reply.hpp"
#include "bpr/core/draft_roster.hpp"
#include "bpr/core/identity_avatar_picture.hpp"

#include "bpr/application/commit_filter_projection.hpp"
#include "bpr/application/profile_management_projection.hpp"
#include "bpr/application/setup_destination_projection.hpp"

#include "bpr/application/appearance_runtime_ports.hpp"
#include "bpr/application/babysitting_projection.hpp"
#include "bpr/application/device_authorization_projection.hpp"
#include "bpr/application/document_tabs_projection.hpp"
#include "bpr/application/epoch_projection.hpp"
#include "bpr/application/local_changes_host.hpp"
#include "bpr/application/local_draft_workbench.hpp"
#include "bpr/application/local_presentation.hpp"
#include "bpr/application/public_preview_projection.hpp"
#include "bpr/application/review_ledger_application_host.hpp"
#include "bpr/application/review_queue_enrollment.hpp"
#include "bpr/application/window_review_restoration_ports.hpp"
#include "bpr/application/workbench_runtime_ports.hpp"
#include "bpr/core/address_feedback.hpp"
#include "bpr/core/appearance_model.hpp"
#include "bpr/core/author_mode.hpp"
#include "bpr/core/babysat_status.hpp"
#include "bpr/core/change_session_chat.hpp"
#include "bpr/core/chat_expansion.hpp"
#include "bpr/core/comment_steps.hpp"
#include "bpr/core/comparison_preparation.hpp"
#include "bpr/core/diff_interaction.hpp"
#include "bpr/core/discuss_preferences.hpp"
#include "bpr/core/draft_state.hpp"
#include "bpr/core/drawer_tabs.hpp"
#include "bpr/core/feedback_evaluation.hpp"
#include "bpr/core/feedback_fix.hpp"
#include "bpr/core/feedback_fix_product.hpp"
#include "bpr/core/feedback_implement.hpp"
#include "bpr/core/feedback_items.hpp"
#include "bpr/core/feedback_replies.hpp"
#include "bpr/core/feedback_report.hpp"
#include "bpr/core/feedback_response.hpp"
#include "bpr/core/feedback_workflow.hpp"
#include "bpr/core/home_open.hpp"
#include "bpr/core/off_hunk_fact.hpp"
#include "bpr/core/pull_request_suggestion.hpp"
#include "bpr/core/reference_page.hpp"
#include "bpr/core/refresh_feedback.hpp"
#include "bpr/core/release_maintenance.hpp"
#include "bpr/core/replies_view.hpp"
#include "bpr/core/report_chats.hpp"
#include "bpr/core/review_comment_range.hpp"
#include "bpr/core/review_open_tabs.hpp"
#include "bpr/core/review_round_trip.hpp"
#include "bpr/core/suggest_change.hpp"
#include "bpr/core/tour_authoring.hpp"
#include "bpr/core/unattachable_comment.hpp"
#include "bpr/core/view_filter_memory.hpp"
#include "bpr/core/workbench_interaction.hpp"
#include "bpr/qt/account_setup_view.hpp"
#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/agent_reference_links.hpp"
#include "bpr/qt/agent_report_view.hpp"
#include "bpr/qt/agent_setup_settings.hpp"
#include "bpr/qt/agent_setup_view.hpp"
#include "bpr/qt/agent_suggestion_list.hpp"
#include "bpr/qt/appearance_settings_panel.hpp"
#include "bpr/qt/ask_menu.hpp"
#include "bpr/qt/author_worktree_dialog.hpp"
#include "bpr/qt/claude_wrapper_panel.hpp"
#include "bpr/qt/conversation_finder.hpp"
#include "bpr/qt/defect_card_view.hpp"
#include "bpr/qt/document_tab_strip.hpp"
#include "bpr/qt/enhance_control.hpp"
#include "bpr/qt/explain_file_card.hpp"
#include "bpr/qt/feedback_label_marks.hpp"
#include "bpr/qt/files_tree.hpp"
#include "bpr/qt/flow_prompt_editor.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/github_pull_request_panel.hpp"
#include "bpr/qt/github_session_panel.hpp"
#include "bpr/qt/home_refusal.hpp"
#include "bpr/qt/home_status_line.hpp"
#include "bpr/qt/local_change_card.hpp"
#include "bpr/qt/local_draft_workflow_area.hpp"
#include "bpr/qt/profile_data_reset_views.hpp"
#include "bpr/qt/profiles_settings_panel.hpp"
#include "bpr/qt/progress_mark.hpp"
#include "bpr/qt/prompts_page.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"
#include "bpr/qt/repositories_drawer.hpp"
#include "bpr/qt/resident_filter.hpp"
#include "bpr/qt/review_draft_editor.hpp"
#include "bpr/qt/review_landing_model.hpp"
#include "bpr/qt/review_submission_editor.hpp"
#include "bpr/qt/server_card.hpp"
#include "bpr/qt/settings_window.hpp"
#include "bpr/qt/source_search_panel.hpp"
#include "bpr/qt/unattachable_notice_view.hpp"
#include "bpr/qt/view_picker.hpp"
#include "bpr/qt/workbench_drawer.hpp"
#include "bpr/qt/workbench_landing.hpp"
#include "bpr/qt/workbench_strip.hpp"
#if defined(_WIN32)
	#include "bpr/qt/windows_caption_buttons.hpp"
#endif

#include <QAction>
#include <QColor>
#include <QKeySequence>
#include <QList>
#include <QMainWindow>
#include <QPointer>
#include <QSplitter>
class QAbstractButton;
class QAbstractItemView;
class QTabWidget;
#include <QString>

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

class QCheckBox;
class QComboBox;
class QEvent;
class QElapsedTimer;
class QHBoxLayout;
class QKeyEvent;
class QLabel;
class QLineEdit;
class QDialog;
class QListView;
class QListWidget;
class QMessageBox;
class QMenu;
class QMenuBar;
class QPlainTextEdit;
class QPushButton;
class QScrollArea;
class QSpinBox;
class QStackedWidget;
class QTabBar;
class QTimer;
class QToolBar;
class QToolButton;
class QVBoxLayout;

namespace bpr::core {
	enum class find_key_owner : std::uint8_t;
}

namespace bpr::qt {
	class author_source_notice_view;
	class draft_state_chip;
	class tour_line_pick_band;
	class compose_review_sheet;
	class report_page_find;
	namespace detail {
		class kept_scroll_place;
	}
	class replies_sheet;
	class home_babysitting_section;
	class prepared_answer_mark;
	class babysitting_log_dialog;
	class babysitting_status_dialog;
	class babysitting_options_dialog;
	class babysitting_statement_dialog;
	class discuss_layout_switch;
	class expansion_buttons;
	class author_description_editor;
	class commit_filter_chip;
	class generated_files_row;
	class split_diff_strip;
	class destructive_question;
	class change_session_chat;
	class item_side_chat;
	class report_chats_drawer;
	/// \brief [[BPR-1336]]. Whether an editable text field keeps a typed
	/// Control+Alt character from the window's shortcuts.
	///
	/// \details Windows reports AltGr as Control+Alt, so on a German or Nordic
	/// layout AltGr+0 types `}` and would also match a window shortcut on
	/// Ctrl+Alt+0, as Actual Size's was until [[BPR-1535]] moved it to Ctrl+0.
	/// A field that would type the character claims the key. A key that types
	/// nothing, or a read-only surface such as the code panes, leaves it to the
	/// window.
	[[nodiscard]] auto editor_keeps_typed_text(const QObject* aReceiver, const QKeyEvent& aEvent) -> bool;

	class review_tour_editor;
	enum class dif_clip_id : std::size_t;
	using overview_drawer_tab = core::overview_drawer_tab;
	enum class overview_tour_gesture : std::uint8_t;
	class dif_catalog_provider;
	class identity_avatar_pictures;
	class feedback_mark_preview;
	class feedback_label_columns_editor;
	class discuss_quick_filters_editor;
	class dif_cue_router;
	class dif_widget;
	class home_list;
	class home_filter_field;
	class pending_mark;
	class pending_veil;
	class refresh_note;
	class keyboard_shortcuts_window;
	class home_panel;
	class diff_workbench;
	class epoch_comparison_control;
	// RFC-BPR-0012's two agent surfaces. Declared rather than included: the
	// window places them and hands them out, and nothing in this header needs
	// their shape, so a consumer of the shell does not acquire the finding
	// delivery and chat-scope vocabularies along with it.
	class finding_queue_view;
	class side_chat_panel;
	class private_review_panel;
	class agent_tab_view;
	class agent_footer;
	// RFC-BPR-0016's second way into a profile, declared for the same reason:
	// the window places it and hands it out, and a consumer of the shell does
	// not need the panel's shape to ask for it.
	class device_authorization_panel;
	class local_draft_parts;
	class view_picker;
	class reading_width_dialog;

	/// \brief Carries one semantic workbench gesture out of the presentation layer.
	using workbench_intent_dispatch = std::function<void(core::workbench_interaction_intent)>;
	/// \brief [[BPR-2191]]. A file asked for from a first read's reported
	/// files, by path; the host decides when it opens.
	using workbench_pending_open_dispatch = std::function<void(const QString&)>;

	/// \brief Carries one semantic change-navigation gesture out of the toolbar.
	///
	/// \details Change navigation is an RFC-BPR-0004 diff gesture rather than a
	/// workbench-state gesture, so it leaves through its own sink instead of being
	/// folded into `core::workbench_interaction_intent`.
	using workbench_change_dispatch = std::function<void(core::navigate_diff_change_intent)>;

	/// \brief Carries one already-decided receipt command out of presentation.
	using workbench_receipt_dispatch = std::function<void(core::file_receipt_command)>;
	/// \brief [[BPR-2684]]. Asks the host for the review progress of the pull
	/// request's file at this path: the file in front in its author's
	/// worktree. The host answers by publishing that file's receipt, as it
	/// publishes the selected file's; a path it has no file for is not answered.
	/// An empty path says the worktree was left after an ask: the host
	/// publishes the selected file's own receipt again.
	using workbench_worktree_progress_dispatch = std::function<void(const std::string&)>;
	using workbench_review_draft_dispatch      = std::function<void(core::review_draft_command)>;
	/// [[BPR-0657]]. A card's Reply: the thread identity the next draft answers.
	using workbench_review_reply_dispatch = std::function<void(const std::string&)>;
	/// RFC-BPR-0127 ([[BPR-2158]]). A comment's state change asked from a
	/// card or the composer: Keep local on my draft (`Draft`), Make draft or
	/// Delete on my Local comment (`Local`), or Save the composer's words as
	/// a Local comment. The composition decides it through the core and the
	/// store; nothing here does.
	struct comment_state_gesture
	{
		card_action                          Action = card_action::keep_local;
		std::string                          Identity;
		std::optional<core::review_draft_id> Draft;
		std::optional<std::uint64_t>         Local;
		/// What the composer holds, for Save: its words and where it is.
		std::string                          Body;
		std::optional<core::source_line_ref> Anchor;
		std::optional<std::uint32_t>         StartLine;
		/// The thread the composer's reply answers.
		std::optional<std::string> ReplyToThread;
		/// For an edit in place: the Local comment's revision it began from.
		std::optional<std::uint64_t> Revision;
		/// RFC-BPR-0127 ([[BPR-2159]]). Keep Local from a list (Finish your
		/// review): the draft's file, as the roster has it, when its
		/// comparison is not the one shown.
		std::string Path;
	};
	using workbench_comment_state_dispatch = std::function<void(const comment_state_gesture&)>;
	/// [[BPR-0657]]. A card's Resolve or Unresolve, with what the window knows
	/// of the thread and the server so the composition can decide it.
	struct thread_resolution_gesture
	{
		std::string                   Identity;
		bool                          Resolve    = true;
		bool                          Resolved   = false;
		core::github_capability_state Capability = core::github_capability_state::unknown;

		auto operator<=>(const thread_resolution_gesture&) const = default;
	};
	using workbench_thread_resolution_dispatch = std::function<void(const thread_resolution_gesture&)>;
	/// [[BPR-1741]]. A reaction added or removed on one post, with what
	/// the window shows of it, so the composition can decide it.
	struct reaction_gesture
	{
		/// The post as its card names it ("review-comment:…").
		std::string Post;
		/// The post's GitHub node.
		std::string            Subject;
		core::reaction_content Content = core::reaction_content::thumbs_up;
		/// Add the reaction (the viewer has not made it), or remove it.
		bool Add = true;
		/// The post's reactions were read.
		bool Observed = false;
		/// GitHub's `viewerCanReact` for the post.
		bool ViewerCanReact = false;

		auto operator<=>(const reaction_gesture&) const = default;
	};
	using workbench_reaction_dispatch = std::function<void(const reaction_gesture&)>;
	using workbench_defect_dispatch   = std::function<void(core::defect_command)>;

	/// \brief Carries the exact placeable conversation anchor chosen in Qt.
	struct workbench_defect_classification
	{
		std::string           Conversation;
		core::source_line_ref Anchor;

		auto operator<=>(const workbench_defect_classification&) const = default;
	};

	using workbench_defect_classification_dispatch
		= std::function<void(workbench_defect_classification)>;
	using workbench_queue_rule_dispatch        = std::function<void(application::queue_rule_intent)>;
	using workbench_queue_preferences_dispatch = std::function<void(application::queue_preferences_intent)>;
	/// \brief Mark read for the thread whose root projection identity is given ([[BPR-0656]]).
	using conversation_read_dispatch = std::function<void(const std::string&)>;
	/// \brief [[BPR-1699]]. Mark all comments as read: every post of the
	/// pull request without an author, or only the posts of the GitHub login given.
	using conversations_read_dispatch = std::function<void(const std::optional<std::string>&)>;
	/// \brief [[BPR-1699]]. What one bulk Mark read did: the posts it
	/// made read, and the author's posts it left new behind a newer post by
	/// someone else.
	struct conversations_read_result
	{
		std::uint32_t Marked = 0U;
		std::uint32_t Kept   = 0U;

		auto operator<=>(const conversations_read_result&) const = default;
	};
	/// \brief Save or forget a repository ([[BPR-0659]]).
	using workbench_saved_repository_dispatch = std::function<void(application::saved_repository_intent)>;
	/// \brief [[BPR-0990]]. The local Follow or Unfollow of the open pull request.
	using workbench_queue_follow_dispatch = std::function<void(application::queue_follow_intent)>;
	/// \brief [[BPR-1683]]. Home's Ignore or Unignore of one queue row.
	using workbench_home_ignore_dispatch = std::function<void(core::home_ignore_intent)>;
	/// \brief [[BPR-2249]]. Where the review's Seen leaves the reviewer, as
	/// the core decided once the queue answered; `keep_review` when Seen was
	/// not recorded.
	using workbench_seen_answer = std::function<void(core::review_finish_transition)>;
	/// \brief [[BPR-2049]] [[BPR-2249]]. One Seen. The review's Seen passes an
	/// answer; the Pull Request menu's passes none.
	using workbench_home_seen_dispatch = std::function<void(application::queue_seen_intent, workbench_seen_answer)>;
	/// \brief [[BPR-0990]]. Home's activation and its explicit Refresh.
	using workbench_queue_discovery_dispatch = std::function<void(application::queue_discovery_intent)>;
	/// \brief [[BPR-0660]]. One remember or forget gesture for an enterprise server.
	using workbench_saved_server_dispatch = std::function<void(application::saved_server_intent)>;
	/// \brief Presentation state for the explicit GitHub CLI account inventory.
	enum class github_cli_discovery_state : std::uint8_t {
		idle,
		discovering,
		ready,
		empty,
		unsupported_version,
		process_failed,
		malformed_response,
		ineligible_accounts,
		missing_executable,
		launch_failed,
		timed_out,
		exited_unsuccessfully,
		output_rejected,
	};
	using github_cli_discovery_dispatch = std::function<void()>;
	/// [[BPR-0661]]. The review-behaviour preferences the page dispatches.
	using review_behaviour_dispatch = std::function<void(const application::review_behaviour_settings&)>;

	/// \brief Records directly observable workbench-window presentation activity.
	struct workbench_window_statistics
	{
		std::uint64_t Publications   = 0U;
		std::uint64_t Failures       = 0U;
		std::uint64_t CommandUpdates = 0U;
		std::uint64_t Announcements  = 0U;
		std::uint64_t DrawerUpdates  = 0U;
		std::uint64_t FileRowUpdates = 0U;
		std::uint64_t FileSelections = 0U;
		/// [[BPR-2191]]. Pending opens the host published as opened.
		std::uint64_t PendingOpensOpened    = 0U;
		std::uint64_t LayoutUpdates         = 0U;
		std::uint64_t EpochUpdates          = 0U;
		std::uint64_t FocusOrderUpdates     = 0U;
		std::uint64_t ReceiptUpdates        = 0U;
		std::uint64_t ReceiptFailures       = 0U;
		std::uint64_t ReceiptGestures       = 0U;
		std::uint64_t DefectUpdates         = 0U;
		std::uint64_t DefectIntents         = 0U;
		std::uint64_t DefectClassifications = 0U;
		std::uint64_t DefectNavigation      = 0U;
		std::uint64_t QueueUpdates          = 0U;
		std::uint64_t QueueRuleIntents      = 0U;
		/// \brief Full GitHub presentation resets, which must stay at zero.
		///
		/// \details Carried over from `github_window` because the render probes
		/// assert on it: a projection must reach the panels incrementally rather
		/// than by rebuilding the presentation.
		std::uint64_t GithubFullResets        = 0U;
		std::uint64_t GithubIdentityUpdates   = 0U;
		std::uint64_t GithubDiagnosticUpdates = 0U;

		auto operator<=>(const workbench_window_statistics&) const = default;
	};

	/// \brief The central splitter: three drawers and the centre.
	///
	/// \details [[BPR-0662]]. A drawer's width reaches the host only from a
	/// drag of one of these handles: `QSplitter::splitterMoved` is emitted for
	/// nothing else. A width the splitter merely granted -- a hidden page laid
	/// out at its default size, a window narrower than the persisted widths
	/// -- is a squeeze, not a choice, and is never persisted. `move_handle` is
	/// the same call a handle drag ends in, so a course or a test drives the
	/// user's path rather than resizing a panel directly.
	class workbench_central_splitter final : public QSplitter
	{
	public:
		explicit workbench_central_splitter(QWidget* aParent = nullptr);

		/// \brief Moves handle `aIndex` so its left edge sits at `aPosition`.
		void move_handle(int aIndex, int aPosition);

	protected:
		[[nodiscard]] auto createHandle() -> QSplitterHandle* override;
	};

	/// \brief A central splitter handle that shows where it is.
	///
	/// \details [[BPR-0739]]. The platform style paints the handle in the
	/// window colour, so between the comparison and a drawer the reviewer saw
	/// nothing to aim at and read the comparison's scroll bar as the border;
	/// the resize cursor showed only while the pointer crossed the seven
	/// pixels. The handle draws the drawer's edge rule from the design asset:
	/// a one pixel `Mid` line, the rule the collapsed rail draws, at one
	/// constant weight. [[BPR-0749]] centres that rule within the native hot
	/// zone so aiming at it leaves space on both sides: column 3 at macOS's
	/// width 7, column 1 at Fusion's width 4 (the left middle column for even
	/// widths). The hot zone retains the style's width; the rule stays one pixel.
	///
	/// It brightened to `Highlight` under the pointer until 2026-09-12, when
	/// the owner chose the asset's constant weight in the v009 attended
	/// session: "Drop it: draw the rule at one constant weight, as the asset
	/// does. We don't need it anymore now that the cursor is fixed, it wasn't
	/// drawn in the right location anyways." The brightening had been added on
	/// the theory that the hot zone was too narrow to find; his own v008
	/// screenshot refuted that theory, which is [[BPR-0746]].
	///
	/// The two-state pen was sound while it lasted, and `qt_workbench_window`
	/// keeps the measurement that says so: `Qt::WA_Hover` is set on the handle
	/// and the pointer's arrival and departure each repaint it, so a rule drawn
	/// from `underMouse()` witnessed where the pointer was. BPR-0746 rests on
	/// that, because it admits a screenshot of a lit rule as proof the handle
	/// held the pointer while the cursor was wrong.
	class workbench_splitter_handle final : public QSplitterHandle
	{
	public:
		workbench_splitter_handle(Qt::Orientation aOrientation, QSplitter* aParent);

		/// \brief The column the rule is drawn in, in the handle's coordinates.
		[[nodiscard]] auto rule_edge() const -> int;

	protected:
		void paintEvent(QPaintEvent* aEvent) override;
	};

	/// \brief [[BPR-1580]]. The submenus of Home's View menu, top to bottom.
	enum class home_view_choice : std::uint8_t {
		group,
		sort,
		role,
		added_by,
		quiet,
	};

	/// \brief Presents the native workbench shell and its focused review row.
	///
	/// \details The window is an event and action adapter, never a controller. Each
	/// toolbar action translates one gesture into a semantic intent and every
	/// enabled state arrives as a decided projection; the window contains no
	/// navigation legality of its own and performs no GitHub, Git, SQLite,
	/// filesystem, network, or process work.
	///
	/// All four primary actions follow one `core::workbench_command_delta`: entry
	/// `i` of that delta decides navigation action `i`, and the delta's retained
	/// stop-versus-wrap policy travels back out with the gesture it offered. The
	/// window holds no second carrier for any command's legality.
	///
	/// One compact icon-only row presents the Files drawer at the far left, then
	/// previous/next file and previous/next change, bounded secondary review
	/// controls, a flexible spacer, and the Conversations drawer at the far right.
	/// All six primary actions stay top-level at every supported width. Their text
	/// remains available through stable tooltips, accessibility, and shortcuts,
	/// never as persistent toolbar width.
	///
	/// The central surface is a splitter holding the two review drawers and the
	/// centre. Collapsed and expanded arrive in the core's drawer delta and drawer
	/// widths arrive in the host's layout delta; the window applies both and
	/// reports an observed width back out, so neither meaning gains a second
	/// carrier. The centre holds RFC-BPR-0003's review-history control above
	/// RFC-BPR-0004's comparison workbench, both composed unchanged, and the
	/// detail pane spans the central width.
	///
	/// The window owns placement, one declared focus order, and one combined
	/// status line. Review-history loading, failure, cancellation, and empty
	/// wording is the composed control's decision; the window quotes it rather
	/// than restating it, so no state gains a second vocabulary.
	/// \brief RFC-BPR-0089 M4. Where a comment on the selected line of a
	/// commit-filtered diff goes, as the host's core decided it (owner
	/// decision Q1). Qt words it; it decides nothing.
	struct filtered_comment_presentation
	{
		/// The selected line the decision is for.
		core::source_line_ref         Selection;
		core::filtered_comment_target Target;
		/// The diff's right commit, abbreviated, to name an earlier commit.
		QString Commit;
		/// [[BPR-1736]]. On the Whole PR diff, for a line outside every hunk:
		/// what this profile learned about GitHub taking a comment there, which
		/// the notice says. Absent on a filtered diff.
		std::optional<core::off_hunk_creation_capability> Learned;
		/// Why GitHub takes no comment on the line and what the reviewer is
		/// offered, as the host's core decided it; none when it takes one.
		std::optional<core::unattachable_comment_decision> Unattachable;

		auto operator==(const filtered_comment_presentation&) const -> bool = default;
	};

	class workbench_window final
		: public QMainWindow,
		  public application::workbench_projection_port,
		  public application::epoch_projection_port,
		  public application::github_projection_port,
		  public application::public_preview_projection_port,
		  public application::queue_landing_projection_port
	{
	public:
		explicit workbench_window(
			workbench_intent_dispatch                       aDispatch       = { },
			workbench_change_dispatch                       aChangeDispatch = { },
			workbench_drawer_width_dispatch                 aWidthDispatch  = { },
			std::vector<application::github_profile_option> aProfiles       = { },
			application::github_intent_dispatch             aGithubDispatch = { },
			QWidget*                                        aParent         = nullptr,
			std::shared_ptr<dif_catalog_provider>           aDifCatalog     = { });
		~workbench_window() override;

		workbench_window(const workbench_window&)                    = delete;
		auto operator=(const workbench_window&) -> workbench_window& = delete;
		workbench_window(workbench_window&&)                         = delete;
		auto operator=(workbench_window&&) -> workbench_window&      = delete;

		void publish(const application::workbench_projection& aProjection) override;
		/// \brief Adopts one decided review-history presentation update.
		///
		/// \details This is the window's single review-history entry point. The
		/// update reaches the composed control unchanged, and the window then
		/// refreshes its combined status line so the review-history state the
		/// control decided is also stated in the shell's own text.
		void publish(const application::epoch_presentation_update& aUpdate) override;

		/// \brief Adopts one GitHub presentation update.
		///
		/// \details BPR-0191: the shell is the window, so it is the window that
		/// implements RFC-BPR-0002's projection port. The work is delegation —
		/// the session chrome, the pull-request metadata and the conversation
		/// each own their own region — which is what extracting those three
		/// panels bought.
		void publish(
			const application::github_presentation_update& aUpdate) override;
		void publish(
			const application::queue_landing_projection& aProjection) override;
		/// \brief Adopts one public-preview presentation.
		///
		/// \details The mode is named in all three places it is named — the
		/// host picker entry, the window title and the review header — from
		/// this one publication, so no two of them can disagree. It also
		/// decides what the mode cannot do: triage, queue role, viewed state,
		/// resolution and publishing are disabled with an explanation rather
		/// than hidden, and the inline review conversation is shown read-only
		/// when it was observed and named unobservable when it was not.
		void publish(
			const application::public_preview_presentation& aPresentation)
			override;
		/// \brief Adopts the instant public-preview text is measured from.
		///
		/// \details The window is given a now; it never reads a clock. A
		/// presentation that carries the host's own instant overrides this.
		void set_public_preview_now(std::uint64_t aNowUnixSeconds);
		void fail(
			const application::workbench_failure_publication& aFailure) override;
		/// \brief [[BPR-1871]]. Presents the core's decision for a file the
		/// reviewer opened that is not on screen yet: loading it by name
		/// (`aHistory` while the pull request's history is still fetched), or
		/// the sentence for `aFailure` in its place, or nothing waiting.
		void present_opened_file(core::opened_file_wait aWait, const QString& aPath, bool aHistory,
								 std::optional<application::workbench_host_failure> aFailure);
		/// \brief [[BPR-2291]]. Says the fetch a waiting file waits on: which
		/// commits, from which host and how much has come, with Cancel doing
		/// `aCancel`; none takes it away.
		void present_history_fetch(const std::optional<application::epoch_history_fetch>& aFetch, std::function<void()> aCancel);
		/// \brief Adopts the selected file's core-decided private receipt actions.
		void publish(
			const application::file_receipt_action_projection& aProjection);
		/// \brief Adopts the host-decided overview of the open pull request.
		///
		/// \details [[BPR-0647]]. The Overview modality shows it in the centre
		/// beneath the epoch line, in place of the comparison; the other
		/// modalities keep the comparison. Start enters Review, Continue follows
		/// its preference, and file rows enter Read at the core-selected file.
		void publish(const application::pull_request_overview_projection& aProjection);
		/// \brief [[BPR-1849]]. Adopts a change to the presented overview's
		/// review requests, their note and the status alone: People and Needs
		/// attention redraw, and no file row, tree or check is visited. An
		/// overview not yet presented is published whole.
		void publish_review_requests(const application::pull_request_overview_projection& aProjection);
		/// \brief [[BPR-1852]]. Adopts a change to the presented overview's
		/// draft state and merge assessment alone: the title row's chip,
		/// Overview's chip, banner and Merge redraw, and nothing else is
		/// visited. An overview not yet presented is published whole.
		void publish_draft_state(const application::pull_request_overview_projection& aProjection);
		/// \brief [[BPR-2329]]. Adopts a change to the presented overview's
		/// auto-merge alone: Merge redraws and nothing else is visited. An
		/// overview not yet presented is published whole.
		void publish_auto_merge(const application::pull_request_overview_projection& aProjection);
		/// \brief [[BPR-1852]]. The draft chip beside the pull request's name
		/// in the title row: shown while the pull request is an open draft
		/// (the read's state, or the viewer's change it has not caught up with).
		void               present_strip_draft(bool aDraft);
		[[nodiscard]] auto strip_draft_chip() const noexcept -> QWidget*;
		/// \brief Whether the title row shows the chip, as its action says it:
		/// the toolbar lays the widget out on its next pass.
		[[nodiscard]] auto strip_draft_shown() const noexcept -> bool;
		/// \brief [[BPR-1852]]. Offers the author's draft-state change: in
		/// Overview and as Pull Request > Mark Ready for Review or Convert to
		/// Draft. None withdraws both.
		void set_draft_state_offer(std::optional<core::draft_state_change> aOffered);
		/// \brief [[BPR-1852]]. Where the change goes, from Overview or the menu.
		void               set_draft_state_dispatch(std::function<void(core::draft_state_change)> aDispatch);
		[[nodiscard]] auto draft_state_action() const noexcept -> QAction*;
		/// \brief [[BPR-0972]]. Adopts receipt changes to the presented overview.
		///
		/// \details Only the changed file rows, the progress and the one action
		/// move; the page's table and the drawer tree signal those rows alone.
		/// Without a presented overview there is nothing to change.
		void publish(const application::overview_receipt_update& aUpdate);
		void publish(const application::overview_history_update& aUpdate);
		/// \brief [[BPR-1089]]. Adopts the host's label counts for the
		/// Overview's request: its chips, mode and sort.
		void publish(const application::overview_feedback_projection& aFeedback);
		/// \brief RFC-BPR-0089. Presents the commit filter: the Commits tab and
		/// the chips above the Overview's files and in the Files drawer.
		void publish(const application::commit_filter_projection& aProjection);
		/// \brief The Commits tab's and the chips' gestures.
		void set_commit_filter_dispatch(std::function<void(const application::commit_filter_gesture&)> aDispatch);
		/// \brief The Commits tab first showed, so its trees are wanted.
		void set_commit_filter_shown_dispatch(std::function<void()> aDispatch);
		/// \brief Open on GitHub for one commit.
		void set_commit_open_dispatch(std::function<void(const std::string&)> aDispatch);
		/// \brief [[BPR-2327]]. Resolve on GitHub pressed in the Overview's Merge.
		void set_conflicts_page_dispatch(std::function<void()> aDispatch);
		/// \brief RFC-BPR-0089 M3. A rematch offer chosen in a chip or the
		/// Commits tab, after a force push.
		void set_commit_rematch_dispatch(std::function<void(const application::commit_filter_rematch_gesture&)> aDispatch);
		/// \brief RFC-BPR-0089 M3 (owner, Q2). The strip over a split file's
		/// diff, or none to hide it.
		void present_split_diff(std::optional<application::split_diff_projection> aProjection);
		/// \brief RFC-BPR-0089 M4. Whether the diff on screen is commit
		/// filtered, and where a comment on its selected line goes. With a
		/// filter and no decision for the selected line, Publish waits for one.
		void present_filtered_comment(bool aFiltered, std::optional<filtered_comment_presentation> aPlacement);
		/// \brief The words above Publish for the selected line, and whether
		/// they are why Publish is unavailable; empty off a filtered diff.
		[[nodiscard]] auto filtered_comment_notice() const -> std::pair<QString, bool>;
		/// \brief The placement the host last gave, for whichever line: on a
		/// filtered diff its own, otherwise the Whole PR diff's ([[BPR-1735]]).
		[[nodiscard]] auto filtered_comment_placement() const noexcept -> const std::optional<filtered_comment_presentation>&;
		/// \brief [[BPR-1735]]. Where a comment on the selected line of the
		/// Whole PR diff goes, as the host's core placed it from GitHub's own
		/// diff, when that is not the line itself: a file comment, or a range
		/// refused. None while the diff is unread or the line is in a hunk;
		/// then Publish is as it always was.
		void present_whole_diff_comment(std::optional<filtered_comment_presentation> aPlacement);
		/// \brief [[BPR-1735]]. A comment pending in the review that the core
		/// placed outside GitHub's diff: GitHub refuses a review carrying it.
		struct unplaceable_review_comment
		{
			core::filtered_comment_target Target;
			std::optional<std::uint32_t>  StartLine;
			/// The commit its permalink names, abbreviated.
			QString Commit;
			/// The core's decision: why, and the actions Finish your review
			/// and the comment offer.
			std::optional<core::unattachable_comment_decision> Decision;
			/// [[BPR-2323]]. Its words hold a suggested change, which goes on
			/// the file only as a code block.
			bool Suggestion = false;

			auto operator==(const unplaceable_review_comment&) const -> bool = default;
		};
		/// \brief A corrective action on a draft GitHub cannot attach to its
		/// line, for the host to perform on the draft shown: Move to the
		/// nearest changed line, or Ask the agent to place it. Post on the
		/// file is the drawer's own Publish, explicitly chosen.
		/// [[BPR-2457]]. While Post on file joins the review in progress, it
		/// is dispatched here too, for any draft, shown or held.
		void set_unattachable_dispatch(std::function<void(core::review_draft_id, core::unattachable_action, const core::unattachable_comment_decision&)> aDispatch);
		/// \brief [[BPR-2457]]. Whether Post on file adds the comment to the
		/// review in progress (`core::decide_file_comment_destination`, the
		/// host's to decide) rather than posting it now on its own.
		void               set_post_on_file_joins_review(bool aJoins);
		[[nodiscard]] auto post_on_file_joins_review() const noexcept -> bool { return PostOnFileJoinsReview; }
		/// \brief What the agent's placement of `aDraft` came to: running, or
		/// why nothing moved (`aOutcome`); empty forgets it.
		void present_placement_outcome(core::review_draft_id aDraft, bool aRunning, const QString& aOutcome);
		/// \brief The warning block the draft `aDraft` shows now, worded; empty
		/// when it is attachable or not known.
		[[nodiscard]] auto unattachable_notice(core::review_draft_id aDraft) const -> unattachable_notice_presentation;
		/// \brief Performs one corrective action on the draft shown, as its
		/// button does.
		void act_on_unattachable(core::unattachable_action aAction);
		/// \brief [[BPR-1735]]. The review's held comments, by draft: each is
		/// marked on Finish your review and on the comment, with Publish as
		/// file comment (owner, 2026-10-22), and the review waits for them.
		void               present_unplaceable_review_comments(std::map<core::review_draft_id, unplaceable_review_comment> aHeld);
		[[nodiscard]] auto unplaceable_review_comments() const noexcept -> const std::map<core::review_draft_id, unplaceable_review_comment>&;
		/// \brief One of the split file's diffs chosen, by its position.
		void               set_split_segment_dispatch(std::function<void(std::size_t)> aDispatch);
		[[nodiscard]] auto split_strip() const noexcept -> split_diff_strip*;
		/// \brief Shows the Overview's Commits tab, from wherever the window is.
		void               show_commits();
		[[nodiscard]] auto files_commit_chip() const noexcept -> commit_filter_chip*;
		/// \brief RFC-BPR-0089 M2. "Hide files these commits changed" from the
		/// Commits tab.
		void set_file_filter_dispatch(std::function<void(const std::vector<std::string>&)> aDispatch);
		/// \brief RFC-BPR-0089 M2. A generated-file gesture from a file's
		/// context menu, in the Overview, the Files drawer or a generated row.
		void set_generated_dispatch(std::function<void(const application::generated_file_gesture&)> aDispatch);
		/// \brief [[BPR-1693]]. A set-aside file's diff asked for from a
		/// generated row, by path. From the Overview, Review is entered first.
		void set_generated_open_dispatch(std::function<void(const std::string&)> aDispatch);
		/// \brief The generated row that ends the Files drawer's tree.
		[[nodiscard]] auto files_generated_row() const noexcept -> generated_files_row*;
		/// \brief [[BPR-1089]]. Where the Overview's request goes: whenever its
		/// chips (from Settings), its mode or its sort change.
		void set_overview_feedback_dispatch(std::function<void(const application::overview_feedback_request&)> aDispatch);
		/// \brief [[BPR-1089]]. Where an Overview count's activation goes.
		void set_overview_drill_down_dispatch(std::function<void(const application::overview_drill_down&)> aDispatch);
		/// \brief [[BPR-1089]]. Lists exactly the conversations one Overview
		/// count counted, in Discuss. With \p aReveal, Discuss is shown and
		/// takes focus; without it (a refresh of the same count) the list
		/// changes in place and focus stays where it is.
		void list_conversations(const application::overview_drill_down_listing& aListing, bool aReveal);
		/// \brief Whether Discuss still lists an Overview count's conversations.
		[[nodiscard]] auto conversation_listing_active() const -> bool;
		/// \brief [[BPR-0733]]. Adopts the window's recently viewed pull requests.
		///
		/// \details Home lists them between the open bar and the review queue,
		/// in the order they were given, most recent first. The composition has
		/// already filtered the list for the session this window has, so the
		/// section follows what it was given rather than the account: a
		/// signed-out Home lists whatever public entries it was handed.
		/// Publishing never moves keyboard focus.
		void publish(const application::recent_reviews_projection& aProjection);
		/// \brief [[BPR-0733]]. Where a recently viewed row's open or resume goes.
		void set_recent_review_dispatch(
			std::function<void(application::recent_review_intent)> aDispatch);
		/// \brief Where a recently viewed row's Remove goes.
		void               set_recent_removal_dispatch(std::function<void(application::recent_review_row)> aDispatch);
		void               clear_overview();
		[[nodiscard]] auto overview_page() const noexcept -> pull_request_overview_page*;
		/// \brief Whether the centre shows the overview rather than the comparison.
		[[nodiscard]] auto showing_overview() const -> bool;
		/// \brief [[BPR-1781]]. Shows Overview with `aTab` open in its drawer.
		void open_overview_tab(overview_drawer_tab aTab);
		/// \brief [[BPR-1781]]. Where Overview's Start tour goes: the
		/// composition imports the published tour if it must, then opens
		/// Review at its first stop.
		void set_tour_start_dispatch(std::function<void()> aDispatch);
		/// \brief [[BPR-1781]]. Opens Review's Tour tab at the tour's first
		/// stop and goes to its lines, once the tour has one.
		void start_tour_at_first_stop();
		/// \brief [[BPR-1806]]. Where a published tour stop's Open in tour
		/// goes: the composition imports the published tour if it must, then
		/// opens Review at that stop. Without one, the window's own tour is used.
		void set_tour_stop_dispatch(std::function<void(const std::string&, const core::published_tour_stop&)> aDispatch);
		/// \brief [[BPR-1806]]. Opens Review's Tour tab at the stop the
		/// published comment `aPost` is (`core::find_published_tour_stop`), or
		/// on the tour as it was when the window's tour has no such stop.
		void start_tour_at_published_stop(const std::string& aPost, const core::published_tour_stop& aStop);
		/// \brief Presents one typed receipt refusal without changing the model.
		void fail(const application::receipt_failure_publication& aFailure);
		/// \brief Retires receipt actions, optionally naming unavailable storage.
		void clear_review_ledger(bool aUnavailable = false);
		/// \brief [[BPR-0742]]. Adopts whether this window's saved layout is unavailable.
		///
		/// \details Composition decides it once, from the one store open it does
		/// not keep. The status line then carries the settings-unavailable sentence
		/// for as long as it is set; unlike a host failure, a later workbench
		/// projection does not clear it.
		void set_saved_layout_unavailable(bool aUnavailable);
		/// \brief [[BPR-0817]]. Adopts whether this profile's disposable agent
		/// workspaces are unavailable because startup recovery refused them.
		///
		/// \details Retained like the saved-layout sentence. The refusal is decided
		/// once, at startup, and holds while the profile runs, so the status line
		/// says it on Home and on every other surface. RFC-BPR-0033's
		/// owner-delegated amendment routes it here, as B3 routes a profile failure.
		void set_agent_workspaces_unavailable(bool aUnavailable);
		/// \brief [[BPR-1857]]. The same, saying why and what to do: the
		/// sentence names the check that refused and its folder. An empty
		/// \p aReason keeps the general sentence.
		void set_agent_workspaces_unavailable(bool aUnavailable, QString aReason);
		/// \brief [[BPR-1857]]. The sentence the status line and Home say while
		/// disposable workspaces are unavailable; empty while they are not.
		[[nodiscard]] auto agent_workspaces_problem_text() const -> QString;

		void add_setup_profile(application::github_profile_option aProfile);
		void set_setup_destination_dispatch(application::setup_destination_dispatch aDispatch);
		void present_setup_destination(const application::setup_destination_projection& aProjection);
		/// \brief [[BPR-0987]]. Says, beside the Home bar and in the status bar,
		/// why a pasted link's location was not shown.
		void present_link_location_notice(const QString& aText);
		/// \brief [[BPR-0987]]. Reveals one conversation of the open pull request
		/// in Discuss, as a press on its row would; false when the window does
		/// not list it. [[BPR-1293]]: a conversation on a file opens in Review
		/// instead, in place at the named post, as a pick in Threads does.
		[[nodiscard]] auto reveal_conversation(const std::string& aIdentity) -> bool;
		/// \brief [[BPR-1293]]. Opens a conversation on a file in Review: the
		/// file through the files drawer's intent, Review in the arrangement
		/// it last had, the Comments drawer if it is closed (a manual open),
		/// and the thread in place at \p aPost, once the file's comparison
		/// shows it. False when the window has no such conversation.
		auto open_conversation_in_review(const std::string& aThread, const std::string& aPost, bool aFocus = false) -> bool;
		/// \brief [[BPR-1293]]. Opens a conversation on a file in Review, named
		/// by its root or any of its posts; false for one that is not on a file.
		auto reveal_conversation_in_review(const std::string& aIdentity) -> bool;
		/// \brief [[BPR-1356]]. Opens a thread picked in Threads where the core
		/// routes it: the pick's destination, the thread's facts and the
		/// filters Discuss would hide it with go to
		/// `core::route_workbench_thread`, and the window performs the route.
		/// False when the window has no such thread.
		auto open_thread_from_threads(const std::string& aThread, const std::string& aPost, core::workbench_thread_destination aDestination) -> bool;
		/// \brief [[BPR-1581]]. Moves one thread, named by its root or one of
		/// its posts, to Review or Discuss where the core routes it, from a
		/// gesture made in \p aOrigin. The window observes the facts (a draft,
		/// on a file, at a current line, which of Discuss's filters hide it),
		/// `core::route_workbench_thread` decides, and the window performs:
		/// the thread opens at the post, selected, in view and focused, and
		/// the post's arrival is marked briefly. False when nothing moved; the
		/// status bar says why.
		/// RFC-BPR-0146 ([[BPR-2576]]): a route to Discuss opens \p aLayout;
		/// in List the thread opens under its row.
		auto move_thread(const std::string& aIdentity, core::workbench_thread_origin aOrigin, core::workbench_thread_destination aDestination,
						 core::discuss_layout aLayout = core::discuss_layout::cards) -> bool;
		/// \brief [[BPR-1581]]. Show in Discuss (⌥⌘3) or Show in Review (⌥⌘2)
		/// for what the window holds selected, as
		/// `core::choose_workbench_thread_target` chooses it.
		auto               show_selected_thread(core::workbench_thread_destination aDestination) -> bool;
		[[nodiscard]] auto show_thread_in_discuss_action() const noexcept -> QAction*;
		[[nodiscard]] auto show_thread_in_review_action() const noexcept -> QAction*;
		/// \brief [[BPR-1293]]. Discuss's List layout (Threads' page until
		/// RFC-BPR-0146), the pull request's finder.
		[[nodiscard]] auto finder() const noexcept -> conversation_finder*;
		/// \brief [[BPR-1293]], RFC-BPR-0146. Command-J (Ctrl+J): in Discuss
		/// the List | Cards switch; elsewhere Discuss's List with the search
		/// focused, which Esc on the empty search leaves.
		[[nodiscard]] auto show_threads_action() const noexcept -> QAction*;
		/// \brief RFC-BPR-0146 ([[BPR-2576]]). The layout Discuss shows, or
		/// would show on returning to it in this window.
		[[nodiscard]] auto discuss_layout_shown() const noexcept -> core::discuss_layout;
		/// \brief RFC-BPR-0146. Whether Discuss's List is the page shown.
		[[nodiscard]] auto discuss_list_shown() const -> bool;
		/// \brief RFC-BPR-0146. The List | Cards switch in each layout's bar.
		[[nodiscard]] auto discuss_layout_switch_in(core::discuss_layout aLayout) const noexcept -> discuss_layout_switch*;
		/// \brief RFC-BPR-0146, owner amendment of 2026-12-09. Discuss's one
		/// bar, the same widget whichever layout shows, and its Collapse all
		/// and Expand all.
		[[nodiscard]] auto discuss_bar() const -> QWidget*;
		[[nodiscard]] auto discuss_expansion_buttons() const noexcept -> expansion_buttons*;
		/// \brief Command-F in Discuss: the bar's Find a thread.
		[[nodiscard]] auto discuss_find_action() const noexcept -> QAction*;
		/// \brief RFC-BPR-0146. The reviewer chose \p aLayout, by its switch:
		/// Discuss shows it, the selection kept, and it is remembered.
		void switch_discuss_layout(core::discuss_layout aLayout);
		/// \brief RFC-BPR-0146. Command-3 and the Discuss segment: Discuss in
		/// the remembered layout; nothing while Discuss shows.
		void choose_discuss();
		/// \brief [[BPR-1293]]. [[BPR-1087]]'s conversations per label, for
		/// the finder's label filter.
		void set_conversation_labels(std::optional<application::conversation_labels_projection> aLabels);

		/// \brief Routes profile gestures and desktop management/quit to their composition owner.
		void set_profile_management_dispatch(application::profile_management_dispatch aDispatch,
											 std::function<void()> aManage, std::function<void()> aQuit = { });
		/// \brief Updates native menu rows and Settings › Profiles by profile ID
		/// and marks this window's profile; `aWindowCounts` is what each open
		/// profile's row says.
		void adopt_profile_management(const application::profile_management_projection& aProjection,
									  core::bpr_profile_id                              aCurrentProfile,
									  const std::map<core::bpr_profile_id, int>&        aWindowCounts = { });
		/// \brief [[BPR-2198]]. Settings › Profiles, which Manage Profiles… opens.
		[[nodiscard]] auto profiles_settings() const noexcept -> profiles_settings_panel* { return ProfilesSettings; }
		/// \brief Opens Settings on Profiles with this window's profile selected.
		void present_profiles_settings();
		/// \brief Sends a profile gesture to the composition owner, as the
		/// Profiles menu and page do.
		void               dispatch_profile_management(application::profile_management_intent aIntent);
		[[nodiscard]] auto profiles_menu() const noexcept -> QMenu*;

		void set_dispatch(workbench_intent_dispatch aDispatch);
		/// \brief [[BPR-2191]]. Where a click on a reported file, or a file
		/// double-clicked on the Overview while the review loads, is sent.
		void set_pending_open_dispatch(workbench_pending_open_dispatch aDispatch);
		/// \brief Window PR Search commands; the composition owns query effects and exact opens.
		void               set_pr_search_dispatch(std::function<void(source_find_gesture)> aDispatch);
		[[nodiscard]] auto pr_search() const -> source_search_panel*;
		void               set_change_dispatch(workbench_change_dispatch aChangeDispatch);
		void               set_width_dispatch(workbench_drawer_width_dispatch aWidthDispatch);
		void               set_receipt_dispatch(workbench_receipt_dispatch aReceiptDispatch);
		/// \brief [[BPR-2684]]. Where the window asks for a worktree file's
		/// review progress (see `workbench_worktree_progress_dispatch`).
		void set_worktree_progress_dispatch(workbench_worktree_progress_dispatch aDispatch);
		void set_review_draft_dispatch(
			workbench_review_draft_dispatch aDraftDispatch);
		void set_review_submission_dispatch(review_submission_editor_dispatch aDispatch);
		/// \brief [[BPR-1345]]. Where Start a review and Add review comment go:
		/// the composition keeps the shown draft pending in the review and
		/// answers whether it took it. Nothing is published.
		void set_start_review_dispatch(std::function<bool()> aDispatch);
		/// \brief [[BPR-1374]]. What a kept reply's note asks of the
		/// composition: keep its words as a new comment on its line, or, once
		/// the window has asked, discard it. Nothing is published.
		enum class unsent_reply_action : std::uint8_t {
			keep_as_comment,
			discard,
		};
		void set_unsent_reply_dispatch(std::function<void(core::review_draft_id, unsent_reply_action)> aDispatch);
		/// \brief [[BPR-1345]] v002. Where a confirmed Delete of a pending
		/// comment on Finish your review goes: the composition deletes that
		/// draft at the revision the page listed. Nothing is published.
		void set_comment_draft_unavailable(QString aReason);
		void set_pending_comment_delete_dispatch(std::function<void(core::review_draft_id, std::uint64_t)> aDispatch);
		/// \brief [[BPR-2092]] [[BPR-2093]] [[BPR-2094]]. Every unsent draft
		/// of mine, as the core's roster places and stands it: Threads lists
		/// them, Overview's Comments column counts them per file, and Finish
		/// your review lists those the review does not carry.
		void               present_draft_roster(core::draft_roster aRoster);
		[[nodiscard]] auto draft_roster() const noexcept -> const core::draft_roster&;
		/// \brief [[BPR-2092]]. Goes to one draft: its lines in Review with it
		/// open beside them, or a reply's thread.
		/// \details Every Go to draft ends here (a Threads row, Finish your
		/// review's list, a report finding's and an Agent answer's), so each
		/// arrives alike: the file's own tab in front, of a report too; the
		/// right tray on Comments with the drawer open; and the draft open in
		/// its composer, whole in the drawer and holding the keyboard, never
		/// left a closed note. The owner, of a report's Go to draft: "How come
		/// when I clicked goto draft it didnt switch to the comments tab? Then
		/// goto draft went to the comment but didn't select it, it was still
		/// collapsed so it was hard to even tell it was the draft."
		/// \returns False when the draft is not among the pull request's
		/// drafts now, or its file is not known; nothing is opened then.
		auto open_roster_draft(core::review_draft_id aDraft) -> bool;
		/// \brief [[BPR-2093]]. Threads with My drafts on, at the first draft
		/// in \p aPath (a file or a folder; empty for all).
		auto show_drafts_in_threads(const QString& aPath) -> bool;
		/// \brief RFC-BPR-0127 ([[BPR-2159]]). Threads on a state (Local),
		/// at its first row in \p aPath (a file, a folder, or all).
		auto show_state_in_threads(finder_state aState, const QString& aPath) -> bool;
		/// \brief [[BPR-2094]]. Where Add (true) and Leave out (false) go.
		void set_draft_review_dispatch(std::function<void(std::vector<core::review_draft_id>, bool)> aDispatch);
		/// \brief [[BPR-1733]]. My kept suggestions written on an earlier head
		/// of the file shown, as the core decided them at this head: each a
		/// note at its lines, offering Carry to the new head or Copy change.
		void present_moved_suggestions(std::vector<moved_suggestion_card> aMoved);
		/// \brief [[BPR-1733]]. Where the draft a carried suggestion came from
		/// goes once the carried one is saved: the composition deletes it at
		/// the revision its note showed. Nothing is published.
		void set_carried_suggestion_dispatch(std::function<void(core::review_draft_id, std::uint64_t)> aDispatch);
		/// \brief [[BPR-0657]]. Adopts the sink a card's Reply names its thread to.
		void set_review_reply_dispatch(workbench_review_reply_dispatch aDispatch);
		/// \brief [[BPR-1745]]. Adopts the sink an outdated thread's
		/// Reply names its thread to: the composition opens a reply bound to
		/// the thread, since the thread has no line to select.
		void set_thread_reply_dispatch(workbench_review_reply_dispatch aDispatch);
		/// \brief [[BPR-0657]]. Adopts the sink a card's Resolve or Unresolve goes to.
		void set_thread_resolution_dispatch(workbench_thread_resolution_dispatch aDispatch);
		/// \brief [[BPR-1773]]. Where a thread's Ask agent goes, by the
		/// thread's card identity.
		void set_conversation_ask_dispatch(std::function<void(const std::string&)> aDispatch);
		/// \brief RFC-BPR-0127 ([[BPR-2158]]). Where Keep local, Make draft,
		/// Delete and Save of a Local comment go.
		void set_comment_state_dispatch(workbench_comment_state_dispatch aDispatch);
		/// \brief RFC-BPR-0127. My Local comments, as the composition placed
		/// them against the comparison shown.
		void present_local_comments(std::vector<local_comment_card> aComments);
		/// \brief RFC-BPR-0127. A refused state change, said where it was asked.
		void refuse_comment_state(const QString& aWhy);
		/// \brief RFC-BPR-0127. Closes the drawer's composer after its words
		/// were saved as a Local comment.
		void close_drawer_composer(bool aDiscard);
		/// \brief RFC-BPR-0127. My Local comment's edit in place was refused:
		/// why, and its words are kept in the editor.
		void refuse_local_edit(const QString& aWhy);
		/// \brief RFC-BPR-0116 ([[BPR-2074]]). A thread's Was this addressed?,
		/// on the threads named here.
		void set_conversation_addressed_dispatch(std::function<void(const std::string&)> aDispatch);
		void set_addressed_threads(std::set<std::string> aThreads);
		/// \brief RFC-BPR-0116 ([[BPR-2073]]). The Pull Request menu's What
		/// Changed Since My Review, beside Seen, and the Agent tab's
		/// suggestion: offered, unavailable with why, or not shown.
		void               present_latest_upload(const core::latest_upload_offer& aOffer);
		void               set_what_changed_dispatch(std::function<void()> aDispatch);
		[[nodiscard]] auto what_changed_action() const noexcept -> QAction* { return WhatChangedPullRequest; }
		/// \brief [[BPR-2049]]. The head I said Seen on, for the open pull
		/// request's queue item; empty when never said.
		[[nodiscard]] auto open_pull_request_seen_head() const -> std::string;
		/// \brief [[BPR-1773]]. Opens the drawer on the Agent tab with the
		/// keyboard in its question field; nothing is sent.
		void open_agent_question();
		/// \brief [[BPR-2051]]. The Agent tab's setup, at its first unfinished
		/// step, shown: what the Tour tab's Set up the agent did before the
		/// footer took the setup state.
		void open_agent_setup();
		/// \brief [[BPR-1773]]. Lines `aFirst` to `aLast` (one-based,
		/// clamped to the document) of the compared file `aPath` on `aSide`,
		/// with the number of the first; none when that file is not the one
		/// compared.
		[[nodiscard]] auto compared_lines(const std::string& aPath, core::diff_side aSide, std::uint32_t aFirst, std::uint32_t aLast) const
			-> std::optional<std::pair<std::uint32_t, std::vector<std::string>>>;
		/// \brief [[BPR-1773]]. Draft comment on an agent's answer about a
		/// review thread: opens the thread's reply, as Reply does, and writes
		/// `aText` in it once it is open (after any words already there).
		/// `aDone` says whether it was written; when the reply never opens the
		/// words go on the clipboard. Nothing is published.
		void draft_thread_reply(const std::string& aIdentity, const QString& aText, std::function<void(bool)> aDone = { });
		/// \brief [[BPR-1773]]. Go to draft for a thread reply: opens it.
		void open_thread_reply(const std::string& aIdentity);
		/// \brief [[BPR-1773]]. Draft comment on an answer with no line or
		/// thread: Overview's new pull request comment ([[BPR-1781]]), with
		/// `aText` written in it as if typed (after any words already there),
		/// so it is kept as that composer's private draft. False when the
		/// composer could not be shown. Nothing is published.
		auto draft_pull_request_comment(const QString& aText) -> bool;
		/// \brief [[BPR-1773]]. Go to draft for it: Overview's composer.
		void open_pull_request_comment();
		/// \brief [[BPR-1741]]. Where a post's reaction goes.
		void set_reaction_dispatch(workbench_reaction_dispatch aDispatch);
		/// \brief [[BPR-1741]]. The posts' reactions, by GitHub node,
		/// and each thread's resolution as the viewer should see them.
		void present_conversation_state(std::map<std::string, core::reaction_summary> aReactions, std::map<std::string, thread_resolution_presentation> aResolutions);
		/// \brief [[BPR-1739]]. The native line threads, by thread identity,
		/// that the core places outside GitHub's diff: their support notes say
		/// GitHub accepted them there.
		void present_accepted_outside_diff(std::set<std::string> aThreads);
		/// \brief [[BPR-0657]]. Whether the composed provider resolves threads; with
		/// the server's capability this is what offers Resolve on the cards.
		void set_thread_resolution_provider(bool aResolves);
		/// \brief [[BPR-1824]]. Why the composition cannot resolve this pull
		/// request's threads (sign-in, no write connection), or `none`
		/// with `aResolves` naming whether its provider resolves threads.
		void set_thread_resolution_connection(core::thread_resolution_refusal aRefusal, bool aResolves);
		void set_defect_dispatch(workbench_defect_dispatch aDefectDispatch);
		void set_agent_dispatch(agent_intent_dispatch aAgentDispatch);
		/// \brief [[BPR-1179]]. Takes every agent control off this window for its life.
		///
		/// \details For a composition built without agent integrations, which
		/// has nothing to answer them with. The launch panel, side chat and
		/// finding queue and their buttons, the comment workshop, tour writing
		/// assistance, the private Ask agent and agent-assisted composition,
		/// and the Agents settings page are withdrawn; private notes,
		/// private history and every stored record stay. Presentation only:
		/// the window starts nothing either way.
		void withdraw_agent_surfaces();
		/// \brief Adopts the sink the mounted device-sign-in panel dispatches to.
		///
		/// \details On the same terms as `set_agent_dispatch`: the window
		/// mounts the panel because the review header is where sign-in lives,
		/// and supplies no sink of its own. Until the composition sets one,
		/// every gesture on the panel goes nowhere — which is exactly what the
		/// construction cut leaves behind.
		void set_device_authorization_dispatch(
			application::device_authorization_gesture_dispatch aDispatch);
		/// \brief [[BPR-0771]]. Where the public-preview ring's sign-in gesture
		/// leaves, from whichever card carries the ring.
		void set_public_preview_dispatch(
			application::public_preview_gesture_dispatch aDispatch);
		void set_defect_classification_dispatch(
			workbench_defect_classification_dispatch aClassificationDispatch);
		void set_queue_rule_dispatch(workbench_queue_rule_dispatch aDispatch);
		void set_queue_preferences_dispatch(
			workbench_queue_preferences_dispatch aDispatch);
		/// \brief Where Save and Forget go, from the tree and from Settings.
		void set_saved_repository_dispatch(workbench_saved_repository_dispatch aDispatch);
		/// \brief The final Add gesture, correlated with its displayed accepted session.
		void set_repository_addition_dispatch(std::function<void(application::repository_addition_intent)> aDispatch);
		/// \brief Opens the shared Home/Settings draft; effects remain host-owned.
		void open_repository_addition();
		/// \brief Settings › Repositories' new-repository card; shown while a
		/// repository is being added. There is no dialog (RFC-BPR-0062, owner
		/// verdict 2026-10-08).
		[[nodiscard]] auto repository_addition_draft() const noexcept -> QWidget*;
		/// \brief [[BPR-0990]]. Where the Pull Request menu's Follow goes.
		void set_queue_follow_dispatch(workbench_queue_follow_dispatch aDispatch);
		/// \brief [[BPR-1683]]. Where Home's Ignore and Unignore go: the
		/// profile's queue, never a provider.
		void set_home_ignore_dispatch(workbench_home_ignore_dispatch aDispatch);
		/// \brief [[BPR-2049]] [[BPR-2217]]. Where the review's Seen goes:
		/// the profile's queue, never a provider.
		void set_home_seen_dispatch(workbench_home_seen_dispatch aDispatch);
		/// \brief [[BPR-1683]]. The row menu's Ignore, named Unignore on an ignored row.
		[[nodiscard]] auto home_ignore_action() const noexcept -> QAction*;
		/// \brief The row menu's Mark New Commits Seen: the review's Seen,
		/// from Home, shown only while the core offers it on the row.
		[[nodiscard]] auto home_mark_seen_action() const noexcept -> QAction*;
		/// \brief RFC-BPR-0138 ([[BPR-2553]]). Where Babysit, Stop
		/// babysitting, Pause babysitting and looking go: the profile's
		/// babysitting, which answers a refused Babysit with its reason.
		void set_babysitting_dispatch(std::function<std::optional<core::babysit_refusal>(const application::babysitting_intent&)> aDispatch);
		/// \brief RFC-BPR-0138 ([[BPR-2553]]). The profile's babysitting, as
		/// every window shows it.
		void               present_babysitting(const application::babysitting_projection& aProjection);
		[[nodiscard]] auto babysitting() const noexcept -> const application::babysitting_projection&;
		/// \brief RFC-BPR-0138. The Home row menu's Babysit, named Stop
		/// Babysitting on a babysat row; offered on an open pull request of mine.
		[[nodiscard]] auto home_babysit_action() const noexcept -> QAction*;
		/// \brief RFC-BPR-0138 ([[BPR-2553]]). The row menu's Babysitting
		/// Options… and Babysitting Log…, on a babysat row.
		[[nodiscard]] auto home_babysitting_options_action() const noexcept -> QAction*;
		[[nodiscard]] auto home_babysitting_log_action() const noexcept -> QAction*;
		[[nodiscard]] auto home_show_as_new_action() const noexcept -> QAction*;
		/// \brief RFC-BPR-0138 as amended 2026-12-08. Home's Babysitting
		/// section, its log and Babysitting Options.
		[[nodiscard]] auto babysitting_section() const noexcept -> home_babysitting_section*;
		[[nodiscard]] auto babysitting_log() const noexcept -> babysitting_log_dialog*;
		[[nodiscard]] auto babysitting_options() const noexcept -> babysitting_options_dialog*;
		/// \brief RFC-BPR-0141 ([[BPR-2561]]). What preparation starts, said once
		/// at the profile's first Babysit.
		[[nodiscard]] auto babysitting_statement() const noexcept -> babysitting_statement_dialog*;
		/// \brief Opens a babysat pull request's activity log, which counts as
		/// looking at it.
		void open_babysitting_log(const core::pull_request_ref& aRef);
		/// \brief Opens Babysitting Options… for a babysat pull request.
		void open_babysitting_options(const core::pull_request_ref& aRef);
		/// \brief Selects a babysat pull request's row in its Home section and
		/// scrolls to it ([[BPR-2557]]).
		void show_babysat_in_home(const core::pull_request_ref& aRef);
		/// \brief Stop Babysitting from the Babysitting section's line.
		void stop_babysitting(const core::pull_request_ref& aRef);
		/// \brief Remove from Babysitting on an ended line of the section.
		void remove_babysitting(const core::pull_request_ref& aRef);
		/// \brief RFC-BPR-0144 ([[BPR-2567]]). Opens a babysat pull request's
		/// status, which counts as looking at it: from its line on Home, a
		/// raise's notification and the Pull Request menu. False for a pull
		/// request that is not babysat.
		auto               open_babysitting_status(const core::pull_request_ref& aRef) -> bool;
		[[nodiscard]] auto babysitting_status() const noexcept -> babysitting_status_dialog*;
		/// \brief The status the core assembles for a babysat pull request now.
		[[nodiscard]] auto babysat_status_for(const core::pull_request_ref& aRef) const -> std::optional<core::babysat_status>;
		/// \brief The Pull Request menu's and the Home row menu's Babysitting Status.
		[[nodiscard]] auto babysitting_status_pull_request_action() const noexcept -> QAction*;
		[[nodiscard]] auto home_babysitting_status_action() const noexcept -> QAction*;
		/// \brief [[BPR-0990]]. Where Home's refresh glyph and Home's
		/// activation go: the profile's discovery, never a provider.
		void set_queue_discovery_dispatch(workbench_queue_discovery_dispatch aDispatch);
		/// \brief [[BPR-1848]]. Where coming back to Home from a pull request
		/// goes, naming that pull request as the queue does: the profile's
		/// discovery decides what it reads. Arriving at Home from anything else
		/// is the discovery dispatch's activation.
		void set_home_return_dispatch(std::function<void(const core::pull_request_ref&)> aDispatch);
		/// \brief [[BPR-1407]]. The host's clock, read when the queue is
		/// projected, that a Home row's age is measured to. The window reads no
		/// clock of its own; without one no age is drawn. [[BPR-2244]]: the
		/// Commits tab measures each commit's age to the same clock.
		void set_home_clock(std::function<std::optional<std::int64_t>()> aClock);
		/// \brief [[BPR-0660]], [[BPR-0774]]. Receives the enterprise servers the
		/// reviewer keeps: Add enterprise server, a card's Remember switch and
		/// its confirmed Forget server.
		void set_saved_server_dispatch(workbench_saved_server_dispatch aDispatch);
		/// \brief Adopts the explicit `Use GitHub CLI` gesture; absent means hidden.
		void set_github_cli_discovery_dispatch(github_cli_discovery_dispatch aDispatch);
		/// \brief RFC-BPR-0032 amendment r1. Where Home's account setup sends
		/// its gestures. Once set, a signed-out Home shows the setup in place of
		/// the first-launch card and begins it; absent keeps the card and its
		/// shared sign-in dialog.
		void set_account_setup_intents(account_setup_intents aIntents);
		/// \brief RFC-BPR-0032 amendment r1. Opens Home's account setup and
		/// begins it, unless it is already doing what is asked: Settings' Add
		/// account (no server), a card's Sign in, Use another account and a
		/// pasted link all come here. Settings gives way to Home.
		void begin_account_setup(std::optional<core::account_setup_server> aServer = std::nullopt, std::string aHostname = { },
								 std::optional<core::account_setup_way> aWay = std::nullopt);
		/// \brief RFC-BPR-0032 amendment r1. The setup host's projection.
		void present_account_setup(const application::account_setup_projection& aProjection);
		/// \brief [[BPR-1373]]. Where a card's Check gh again goes: the same
		/// inventory, without opening sign-in or connecting.
		void set_github_cli_check_dispatch(github_cli_discovery_dispatch aDispatch);
		/// \brief [[BPR-1373]]. Every gh account by hostname, from the last check.
		void present_cli_accounts(std::map<std::string, std::vector<server_card_cli_account>, std::less<>> aAccounts);
		/// \brief [[BPR-1739]]. What each profile learned about a comment
		/// outside the diff, as the core found it current; a profile absent
		/// has learned nothing. Said in its server card's Details.
		void present_off_hunk_facts(std::map<core::host_profile_id, server_card_off_hunk_fact> aFacts);
		/// \brief Presents the bounded result of an explicitly requested CLI inventory.
		void present_github_cli_discovery(github_cli_discovery_state aState, std::size_t aAccounts = 0U);
		/// \brief RFC-BPR-0032 amendment r1. Settings' Add account: Home's account setup.
		[[nodiscard]] auto add_account_button() const noexcept -> QPushButton*;
		[[nodiscard]] auto github_cli_discovery_status() const noexcept -> QLabel*;
		/// \brief The open Forget server confirmation; null while none is open.
		[[nodiscard]] auto forget_server_confirmation() const noexcept -> QMessageBox*;
		/// \brief The records the review queue last published as kept, exactly.
		[[nodiscard]] auto kept_servers() const noexcept -> const std::vector<application::saved_server>&;
		/// \brief Settings › Repositories: the saved repositories of the displayed
		/// account and host, Add repository and Remove (RFC-BPR-0062, owner
		/// direction 2026-10-07).
		[[nodiscard]] auto saved_repositories_editor() const noexcept -> QWidget*;
		/// \brief The page's list: one row per saved repository of the displayed
		/// account and host, in the order the queue host keeps them.
		[[nodiscard]] auto saved_repository_list() const noexcept -> QListWidget*;
		/// \brief The page's empty state, shown instead of the list.
		[[nodiscard]] auto saved_repositories_empty() const noexcept -> QWidget*;
		[[nodiscard]] auto saved_repository_name() const noexcept -> QLineEdit*;
		[[nodiscard]] auto add_saved_repository_action() const noexcept -> QAction*;
		[[nodiscard]] auto remove_saved_repository_action() const noexcept -> QAction*;
		/// \brief Home's first-repository call to action: shown signed in, with the
		/// queue ready and no saved repository for the displayed account and host.
		[[nodiscard]] auto home_repository_onboarding() const noexcept -> QWidget*;
		[[nodiscard]] auto home_repository_onboarding_button() const noexcept -> QPushButton*;
		/// \brief Where a card's Mark read goes: the composition, then the ledger host.
		void set_conversation_reply_dispatch(std::function<void(core::conversation_reply_action, core::conversation_reply_draft)> aDispatch);
		void present_conversation_reply(std::optional<thread_reply_presentation> aReply);
		void set_conversation_read_dispatch(conversation_read_dispatch aDispatch);
		/// \brief [[BPR-1582]]. Where Threads' Mark as unread goes.
		void set_conversation_unread_dispatch(conversation_read_dispatch aDispatch);
		/// \brief [[BPR-1699]]. Where Mark All Comments as Read and
		/// Mark all from an author as read go: the composition, then the
		/// ledger host. Nothing reaches GitHub.
		void set_conversations_read_dispatch(conversations_read_dispatch aDispatch);
		/// \brief [[BPR-1699]]. Says in the status bar what a bulk mark
		/// did, once it is durable; none when the ledger refused it, and then
		/// nothing changed.
		void present_conversations_read(std::optional<conversations_read_result> aResult, const std::optional<std::string>& aAuthor);
		/// \brief [[BPR-1699]]. The Pull Request menu's Mark All Comments as Read.
		[[nodiscard]] auto mark_all_comments_read_action() const noexcept -> QAction*;
		/// \brief [[BPR-0661]]. Adopts the sink the Review and Comments preference rows dispatch to.
		void set_behaviour_dispatch(review_behaviour_dispatch aDispatch);
		/// \brief The review-behaviour preferences the host last published.
		[[nodiscard]] auto behaviour() const noexcept -> const application::review_behaviour_settings&;
		/// \brief [[BPR-1844]]. Where this window reads the profile's
		/// remembered Discuss, Threads and Review Comments filters when it
		/// opens a pull request, and tells a reviewer's own choice. The
		/// memory is never pushed into a window: each keeps its own filters.
		void set_view_filter_memory(std::function<core::view_filter_defaults()> aDefaults, std::function<void(const core::view_filter_remember&)> aRemember);
		/// \brief [[BPR-2171]]. The profile's Discuss preferences: what they
		/// are now, and a Mark as bot or Not a bot in a repository. The window
		/// shows them on each pull request and each time Discuss shows.
		void set_discuss_preferences(std::function<core::discuss_preferences()> aRead, std::function<void(const std::string&, const std::string&, bool)> aMark);
		/// \brief [[BPR-2171]]. Shows the profile's Discuss preferences again.
		void apply_discuss_preferences();
		/// \brief [[BPR-2299]]. Settings › Review › Reading width › Advanced:
		/// opens it, made the first time, showing the preferences as they are.
		void open_reading_width_advanced();
		/// \brief [[BPR-2299]]. The Advanced dialog; none until first opened.
		[[nodiscard]] auto reading_width_advanced() const noexcept -> reading_width_dialog* { return ReadingAdvanced; }
		/// \brief [[BPR-1844]]. This window's filters, view by view, as the
		/// pull request opened with them and the reviewer then chose; a
		/// filter the window cleared by itself (a reveal, a count's listing)
		/// is the widgets' alone.
		[[nodiscard]] auto view_filters() const noexcept -> const core::view_filter_state&;
		/// \brief The Settings › Review preference editor ([[BPR-0661]], [[BPR-1597]]).
		[[nodiscard]] auto behaviour_editor() const noexcept -> QWidget*;
		/// \brief [[BPR-1816]]. Settings › Review › Finishing a review: the
		/// box that closes the review and goes Home after that verdict.
		[[nodiscard]] auto finish_review_switch(core::review_disposition aDisposition) const noexcept -> QCheckBox*;
		/// \brief [[BPR-1083]]. The marks beside Comment labels › Label marks.
		[[nodiscard]] auto feedback_marks_preview() const noexcept -> feedback_mark_preview*;
		/// \brief [[BPR-1088]]. The label helper's switch: since [[BPR-1565]]
		/// only whether comment workshop requests carry the Review feedback
		/// guidance ([[BPR-1091]]); since [[BPR-1597]] Comments ›
		/// Comment workshop › Feedback guidance.
		[[nodiscard]] auto label_helper_switch() const noexcept -> QCheckBox*;
		/// \brief [[BPR-1568]]. Comment workshop › Guidance text, which opens
		/// Agents with Review feedback chosen.
		[[nodiscard]] auto workshop_guidance_link() const noexcept -> QToolButton*;
		/// \brief [[BPR-1088]]. Comment labels › Overview chips.
		[[nodiscard]] auto label_columns_editor() const noexcept -> feedback_label_columns_editor*;
		/// \brief [[BPR-2577]]. Settings › Comments › Discuss › Quick filters,
		/// and what it says when the stored list had to be repaired.
		[[nodiscard]] auto quick_filters_editor() const noexcept -> discuss_quick_filters_editor* { return QuickFiltersEditor; }
		[[nodiscard]] auto quick_filters_recovery() const noexcept -> QLabel* { return QuickFiltersRecovery; }
		/// \brief [[BPR-2577]]. Edit Quick Filters…: Settings at the list.
		void edit_quick_filters();
		/// \brief [[BPR-1088]]. What the Overview chips row says when the stored
		/// list named labels it left out; hidden otherwise.
		[[nodiscard]] auto label_columns_recovery() const noexcept -> QLabel*;
		/// \brief [[BPR-1088]]. Comment labels › Mark colours, which opens
		/// Appearance with its colour filter set to "label".
		[[nodiscard]] auto mark_colours_link() const noexcept -> QToolButton*;
		/// \brief [[BPR-1566]]. Comment labels' first line: the sentence that
		/// says where the labels come from, and About Conventional Comments,
		/// which asks the application to open that page in the browser.
		[[nodiscard]] auto conventional_comments_caption() const noexcept -> QLabel*;
		[[nodiscard]] auto conventional_comments_link() const noexcept -> QToolButton*;
		/// \brief [[BPR-1566]]. Why the page did not open, under the link;
		/// hidden after an open and before any.
		[[nodiscard]] auto conventional_comments_status() const noexcept -> QLabel*;
		/// \brief Adopts the read state of the review's conversations.
		///
		/// \details [[BPR-0656]]. The cards draw it, the gutter marks a new
		/// thread's line blue, and "next new comment" walks the unread threads
		/// in file order. [[BPR-1129]]: the title row's comments toggle carries
		/// the selected file's count. Next new comment remains review-wide.
		void present_read_state(std::vector<thread_read_state> aState);
		/// \brief [[BPR-1601]]. The host's unread PR-comment and review-summary count.
		void present_new_conversation_comments(std::uint32_t aCount);
		/// \brief [[BPR-1326]]. My unpublished drafts as they are saved. Each
		/// on the shown comparison is a dashed note at its line with its
		/// gutter marker and scroll-bar tick, whichever line is selected; the
		/// selected line's draft is drawn as the editor holds it.
		void present_saved_drafts(std::vector<core::review_comment_draft> aDrafts);
		/// \brief [[BPR-1374]]. As above, with where each unsent reply stands
		/// against the server's threads, as the core decided: on its thread's
		/// note, or kept as a note of its own when its thread is gone.
		void present_saved_drafts(std::vector<core::review_comment_draft> aDrafts, std::vector<core::reply_draft_decision> aReplies);
		/// \brief [[BPR-0972]]. Adopts one thread's read state; empty means read.
		///
		/// \details The cards, the map and the gutter change for that thread
		/// alone; the unread-thread count follows without walking the review.
		void update_read_state(const std::string& aThread, std::vector<std::string> aUnreadPosts);
		/// \brief Next new comment: window-owned, with its key, and no presenter
		/// in the title row ([[BPR-1129]]).
		[[nodiscard]] auto next_new_comment_action() const noexcept -> QAction*;
		/// \brief Owner look v002 ([[BPR-2158]]). Previous and Next comment:
		/// the Comments tab's tools, and their keys.
		[[nodiscard]] auto previous_comment_action() const noexcept -> QAction* { return PreviousCommentAction; }
		[[nodiscard]] auto next_comment_action() const noexcept -> QAction* { return NextCommentAction; }
		[[nodiscard]] auto previous_comment_button() const noexcept -> QToolButton* { return PreviousCommentButton; }
		[[nodiscard]] auto next_comment_button() const noexcept -> QToolButton* { return NextCommentButton; }
		/// \brief Adopts the complete bounded local defect queue.
		void present_defects(std::vector<core::defect_history> aDefects, std::map<core::defect_id, std::string> aThreads = { });
		void clear_defects();

		/// \brief The title row: the window, the pull request and the modality.
		[[nodiscard]] auto primary_toolbar() const noexcept -> QToolBar*;
		/// \brief [[BPR-1129]]. The review bar under the title row.
		///
		/// \details RFC-BPR-0052's bar, full width over the review surface: from
		/// its left, Updates and the comparison with its dates and menu, the
		/// change and file navigation with their positions and private
		/// progress; at its right Compose review and Comment. Home has none.
		[[nodiscard]] auto review_bar() const noexcept -> QToolBar*;
		/// \brief [[BPR-1134]]. The right tray's tabs: Comments, Tour and Agent.
		/// [[BPR-2458]]: beside a report only the first shows, named Chats;
		/// beside the tour's tab only Tour.
		[[nodiscard]] auto tray_tabs() const noexcept -> QTabBar*;
		/// \brief [[BPR-2458]]. The right drawer's tabs as the core decided
		/// them for the document tab in front, and the tab the code's
		/// context shows when a file is in front again.
		[[nodiscard]] auto drawer_tabs() const noexcept -> const core::drawer_tabs& { return DrawerTabs; }
		[[nodiscard]] auto code_drawer_tab() const noexcept -> core::drawer_tab { return CodeDrawerTab; }
		/// \brief [[BPR-2458]]. Asks for a tab of the right drawer. The core
		/// routes it (`core::route_drawer_tab`): beside a document that does
		/// not hold the tab it is remembered for the code, and a gesture
		/// brings a file's tab in front.
		void request_drawer_tab(core::drawer_tab aTab, core::drawer_tab_ask aAsk);
		/// \brief [[BPR-1134]]. Each tab's own scrolled column.
		[[nodiscard]] auto comments_tab_scroll() const noexcept -> QScrollArea*;
		[[nodiscard]] auto findings_tab_scroll() const noexcept -> QScrollArea*;
		/// \brief [[BPR-1134]]. Next new comment, the Comments tab's tool.
		[[nodiscard]] auto next_new_comment_button() const noexcept -> QToolButton*;
		/// \brief [[BPR-1134]]. The count the Comments tab carries; empty for none.
		[[nodiscard]] auto comments_count_text() const -> QString;
		/// \brief [[BPR-1130]]. The bar's Updates disclosure, before the
		/// comparison: it folds the Updates line's timeline and opens it.
		[[nodiscard]] auto updates_disclosure_button() const noexcept -> updates_disclosure*;
		/// \brief [[BPR-1130]]. The fold's command, in the View menu and on the
		/// disclosure; checked while the line is open.
		[[nodiscard]] auto updates_line_action() const noexcept -> QAction*;
		/// \brief [[BPR-1130]]. Whether the Updates line's timeline is open.
		[[nodiscard]] auto updates_line_open() const noexcept -> bool;
		/// \brief [[BPR-1129]]. Compose review: Option-R (Alt+R), window-owned,
		/// marked while a review draft is kept.
		[[nodiscard]] auto compose_review_action() const noexcept -> QAction*;
		/// \brief [[BPR-2503]]. The review bar's Seen, beside Compose review:
		/// shown while the core offers Seen on the open pull request and no
		/// review of it is being submitted. One press marks the new commits
		/// seen and, once the queue has recorded it, closes the review as a
		/// confirmed Approve does ([[BPR-2249]]). [[BPR-2513]]. Shown from the
		/// opening request on; a press before the review is read waits for it.
		[[nodiscard]] auto review_seen_action() const noexcept -> QAction*;
		/// \brief [[BPR-2513]]. Whether a Seen press waits for the review.
		[[nodiscard]] auto review_seen_held() const noexcept -> bool;
		[[nodiscard]] auto review_seen_button() const noexcept -> QToolButton*;
		/// \brief [[BPR-1345]]. The review bar's "Review · N pending" chip
		/// with Finish review; hidden with no review in progress.
		[[nodiscard]] auto review_chip() const noexcept -> QToolButton*;
		[[nodiscard]] auto review_chip_action() const noexcept -> QAction*;
		/// \brief [[BPR-1345]] v002. Finish review: ⌘⌥↩ (Ctrl+Alt+Return),
		/// window-owned, enabled while a review is in progress and not being
		/// submitted; it opens the review's summary in Discuss.
		[[nodiscard]] auto finish_review_action() const noexcept -> QAction*;
		/// \brief [[BPR-1345]] v002. The drawer draft's Delete question while
		/// it is open, or null.
		[[nodiscard]] auto delete_draft_confirmation() const noexcept -> destructive_question*;
		/// \brief [[BPR-1862]]. Says that a confirmed Delete comment did not
		/// delete the draft, and why. A delete never ends in silence.
		void present_draft_delete_refusal(const QString& aReason);
		/// \brief [[BPR-1345]] v002. Goes to a pending comment from Finish
		/// your review: Review, its file, and its line selected once that
		/// file's comparison shows. Navigation only.
		void reveal_pending_comment(const QString& aPath, core::diff_side aSide, std::uint32_t aLine, std::optional<core::review_draft_id> aDraft = std::nullopt,
									core::workbench_thread_destination aDestination = core::workbench_thread_destination::review);
		/// \brief [[BPR-1590]] v003. Opens a pending comment from Finish your
		/// review where Threads' gestures send it: in Review, its note opened
		/// in the drawer and focused; in Discuss, in its composer; in Threads,
		/// its row. Finish your review closes first (the sheet, or the
		/// expanded page). The route is [[BPR-1581]]'s shared decision.
		void open_pending_comment(const core::review_submission_comment& aComment, core::workbench_thread_destination aDestination);
		/// \brief [[BPR-1345]]. Where the shown draft stands with the review.
		[[nodiscard]] auto draft_review() const -> draft_review_state;
		/// \brief RFC-BPR-0127. Why the core would refuse to keep this draft
		/// local now, in words; empty when Local is offered.
		[[nodiscard]] static auto local_refusal_words(const core::review_comment_draft& aDraft) -> QString;
		[[nodiscard]] auto        prepare_tour_action() const noexcept -> QAction*;
		[[nodiscard]] auto        add_tour_stop_action() const noexcept -> QAction*;
		/// \brief Close review tour, in the Pull Request menu under Prepare
		/// review tour: offered while the tour's tab is open.
		[[nodiscard]] auto close_tour_action() const noexcept -> QAction* { return CloseTourAction; }
		[[nodiscard]] auto tour_editor() const noexcept -> review_tour_editor*;
		/// \brief [[RFC-BPR-0105]]. The composition is opening a pull request
		/// in this window, from Home, a link or a restored review: the review
		/// surface returns to its default now, so a tab chosen while the pull
		/// request loads is kept, and a refresh never resets it.
		/// \details [[BPR-2505]]. Overview's drawer opens on Status too, never
		/// on the tab the last pull request was left on. A link's or a
		/// command's place (a comment, the Agent) is applied after this.
		void begin_review_open();
		/// \brief RFC-BPR-0133 ([[BPR-2446]], [[BPR-2449]]). An entry point of
		/// tour writing, as the core decides it (`core::decide_tour_entry`):
		/// for the pull request's author the tour's tab comes in front
		/// ("Tour of #N" in the strip the files' tabs are in, its document
		/// where the comparison stands, both drawers kept) and the window
		/// goes to Author. A second use brings the same tab in front. For
		/// anyone else nothing of tour writing exists and nothing happens.
		void open_tour_tab(core::tour_entry_point aPoint = core::tour_entry_point::prepare);
		/// \brief The tour's tab's way out (owner, 2026-12-08): the tab's
		/// Close tour, and Close review tour in the Pull Request menu, close
		/// the tour's tab as its cross does. The draft is kept; the window
		/// stays in Author with the tab that comes in front. Nothing happens
		/// while no tour's tab is open.
		void close_tour_tab();
		/// \brief RFC-BPR-0133 ([[BPR-2448]]). Follows the tour in the
		/// drawer's Tour tab, beside the code: the drawer open on Tour, in
		/// Review. [[BPR-2653]]: Author's drawer has no Tour tab, so a tour
		/// followed from Author is followed in Review
		/// (`core::tour_follow_mode`).
		/// \param aKeepStep Arriving from the tour's own surface (the
		/// follower, or a stop's place in the tour's tab): the keyboard stays
		/// where it is, and in Author the window stays there with no
		/// follower.
		void follow_tour(bool aKeepStep = false);
		/// \brief RFC-BPR-0133. Whether tour writing is offered to the
		/// viewer: `core::tour_writing_offered` of the window's author case.
		[[nodiscard]] auto tour_writing_offered() const -> bool;
		/// \brief RFC-BPR-0133 ([[BPR-2448]]). What the drawer's Tour tab
		/// holds now, as the core decided.
		[[nodiscard]] auto tour_drawer_content() const noexcept -> core::tour_drawer_content { return TourContent; }
		/// \brief RFC-BPR-0133. The author's invitation: one sentence and
		/// Prepare review tour, while there is no tour.
		[[nodiscard]] auto tour_invitation() const noexcept -> QWidget* { return TourInvitation; }
		/// \brief RFC-BPR-0133. The tour's tab is the document in front.
		[[nodiscard]] auto tour_tab_shown() const noexcept -> bool { return TourShown; }
		/// \brief RFC-BPR-0133. Where the tour's document stands while its
		/// tab is in front: in the comparison's place.
		[[nodiscard]] auto tour_document() const noexcept -> QWidget* { return TourDocument; }
		/// \brief RFC-BPR-0133 ([[BPR-2447]]). The tour's chats in the drawer's
		/// Tour tab, beside the tour's tab.
		[[nodiscard]] auto tour_chats() const noexcept -> report_chats_drawer* { return TourChats; }
		/// \brief RFC-BPR-0133. The tab's title: "Tour of #22", or "Tour of
		/// this draft" for a local draft.
		[[nodiscard]] auto tour_tab_title() const -> QString;
		/// \brief [[BPR-1594]]. The Agent tab, and its two keys' actions.
		[[nodiscard]] auto agent_tab() const noexcept -> agent_tab_view* { return AgentTab; }
		/// \brief [[BPR-2051]], owner decision 2026-11-11 ("A + footer 1").
		/// The pull request window's agent footer in the status bar: the one
		/// agent picker, what runs and where it started with Stop, and what
		/// this pull request's agent work has cost.
		[[nodiscard]] auto agent_footer_widget() const noexcept -> agent_footer* { return AgentFooter; }
		/// \brief [[BPR-1753]], owner decision 2026-10-23. Opens one of
		/// the pull request's files in Review, as choosing it in Files does, for
		/// a finding card's draft or note at its lines. False when the path is
		/// not one of the pull request's files now.
		auto open_file_in_review(const QString& aPath) -> bool;
		/// \brief Owner look v004 ("This should be a link to the file and line
		/// I can click"). The pull request's file a reference names: the path
		/// itself, or the one file whose path ends with it; nothing when no
		/// file, or more than one, is it.
		[[nodiscard]] auto review_file_named(const QString& aPath) const -> std::optional<QString>;
		/// \brief Opens the file in Review and selects its one-based line, at
		/// the head or (`aBefore`) the base, once its comparison is shown.
		/// False, and the status line says so, when the path is not one of the
		/// pull request's files.
		/// [[BPR-1998]]: with `aLast` after `aLine`, the range is selected
		/// and revealed.
		auto go_to_file_line(const QString& aPath, std::uint32_t aLine, bool aBefore, std::uint32_t aLast = 0U) -> bool;
		/// \brief [[BPR-1998]]. Every changed file of the pull request, by path.
		[[nodiscard]] auto review_changed_files() const -> std::vector<std::string>;
		/// \brief Owner look v004 ("After save as note it should turn into Go
		/// to note"): opens one Local comment's card in Comments (RFC-BPR-0127).
		void go_to_private_note(std::uint64_t aId);
		/// \brief Go to comment: one Local comment's card, arrived at as every
		/// Go to draft arrives at its draft (`open_roster_draft`). Its file's
		/// own tab in front, of a report too; the right tray on Comments with
		/// the drawer open; the card open, whole in the drawer and holding
		/// the keyboard, not left a closed note beside its line. A Local
		/// comment on the pull request opens where it is, on Overview's
		/// Comments tab.
		/// \returns False when the pull request holds no such Local comment
		/// now, or its file cannot be opened; nothing is opened then.
		auto               open_local_comment(std::uint64_t aId) -> bool;
		[[nodiscard]] auto open_agent_action() const noexcept -> QAction* { return OpenAgentAction; }
		[[nodiscard]] auto ask_agent_action() const noexcept -> QAction* { return AskAgentAction; }
		/// \brief [[BPR-1129]]. Comment: Option-C (Alt+C), window-owned.
		///
		/// \details [[BPR-1133]]. It answers the selected review thread when
		/// there is one, and comments on the current line otherwise; its text
		/// and tooltip name that target ("Comment on line 431…", "Reply to
		/// tbutler's thread…").
		[[nodiscard]] auto comment_action() const noexcept -> QAction*;
		/// \brief [[BPR-1132]]. Shows the window's document tabs, as the host
		/// published them, in the comparison's header.
		void publish(const application::document_tabs_projection& aProjection);
		/// \brief [[BPR-1132]]. Where every tab gesture goes: the strip, the
		/// Files tree's Cmd-click and Open in New Tab, the tab keys and the
		/// older-pair notice's Show them.
		void set_document_tab_dispatch(document_tab_dispatch aDispatch);
		/// \brief [[BPR-1132]]. The comparison's header: the document tabs.
		[[nodiscard]] auto document_tabs() const noexcept -> document_tab_strip*;
		/// \brief RFC-BPR-0117 ([[BPR-2076]]). Explain this file, at the
		/// comparison's header and in a tab's menu: where a press goes, with
		/// the active tab's file.
		void set_explain_file_dispatch(std::function<void(const QString& aPath)> aDispatch);
		/// \brief RFC-BPR-0117. Whether a press can be sent now (the agent is
		/// set up and not answering); the control stays where it is either way.
		void set_explain_file_offered(bool aOffered);
		/// \brief RFC-BPR-0128 ([[BPR-2164]]): the file header's Ask, in
		/// Explain this file's place (Q3).
		[[nodiscard]] auto explain_file_button() const noexcept -> QToolButton* { return ExplainFileButton; }
		/// \brief RFC-BPR-0128 ([[BPR-2164]]). The Ask controls: the review
		/// bar's, the file header's and each thread's (its reply row and its
		/// right-click menu), and a file tab's right-click Ask. The source
		/// decides the rows when a menu opens; a press goes to the dispatch.
		void set_quick_ask(ask_menu_source aSource, ask_menu_dispatch aDispatch);
		/// \brief RFC-BPR-0128 ([[BPR-2166]]). Opens an agent's report as a
		/// tab beside the files (owner, Q8), its title and Markdown as given.
		void               open_report(const std::string& aKey, const agent_report_document& aReport);
		[[nodiscard]] auto report_view() const noexcept -> agent_report_view* { return ReportView; }
		/// \brief [[BPR-2322]]. The side chat about one review item (a
		/// report's finding or a finding card, a draft, a thread), the column
		/// beside the report or the code. Hidden until an item is asked about.
		[[nodiscard]] auto item_side_chat() const noexcept -> qt::item_side_chat* { return ItemSideChat; }
		/// \brief [[BPR-2337]]. The document tab the open side chat belongs
		/// to: the one it was opened in, or none while it waits for the tab it
		/// was opened toward (or while it is closed).
		[[nodiscard]] auto item_side_chat_tab() const noexcept -> std::optional<core::document_tab_id> { return SideChatTab; }
		/// \brief The one chat expanded over the code, if any: core's
		/// `chat_expansion`, kept by this window for as long as it is open.
		[[nodiscard]] auto chat_expansion() const noexcept -> const core::chat_expansion& { return ChatExpansion; }
		/// \brief Which chats show where Expand reaches them, as laid out now.
		[[nodiscard]] auto chat_columns_shown() const -> core::chat_columns_shown;
		/// \brief View's Expand Chat, Restore Chat while a chat is expanded.
		[[nodiscard]] auto expand_chat_action() const noexcept -> QAction* { return ExpandChatAction; }
		/// \brief What the expanded item chat covers: the code, the report and
		/// what stands over them, beside the item's chat.
		[[nodiscard]] auto document_column() const noexcept -> QWidget* { return DocumentColumn; }
		/// \brief Opens the item's side chat where it belongs (owner,
		/// 2026-11-30: "when a report is open maybe the drawer should just
		/// contain the side chat sessions"): with a report in front in
		/// Review, in the Comments drawer, which opens on Comments if it was
		/// not; otherwise as the column beside the code. True when it shows
		/// (or will, in the drawer); false when no page holds it yet.
		auto open_item_side_chat() -> bool;
		/// \brief The Comments drawer's page beside a report: the report's
		/// chats, or the one open (`core::decide_report_chats_page`).
		[[nodiscard]] auto report_chats() const noexcept -> report_chats_drawer* { return ReportChats; }
		/// \brief Every item chat the host holds, in brief: the report in
		/// front lists its findings' (`core::plan_report_chats`).
		void present_item_chats(std::vector<core::item_chat_summary> aChats);
		/// \brief [[BPR-2663]] (owner, 2026-12-17: "This should start a
		/// session in the chats drawer so I can follow the transcript"). The
		/// local draft's Changes session, a chat of the drawer beside
		/// Feedback's report: the agent's runs that change the worktree, each
		/// a turn, the run going now live. A feedback fix run that starts
		/// while the report is in front opens it
		/// (`core::change_session_reveals`); its row in the list opens it
		/// again.
		[[nodiscard]] auto change_session_chat() const noexcept -> qt::change_session_chat* { return ChangeSessionChat; }
		/// \brief Opens the Changes session as the page of the drawer beside
		/// Feedback's report, which comes open on its chats if it was not.
		/// False when Feedback's report is not in front or no draft is shown.
		auto open_change_session_chat() -> bool;
		/// \brief The host's run as the session last read it.
		[[nodiscard]] auto change_session_run_shown() const noexcept -> const core::change_session_run& { return ChangeSessionRun; }
		/// \brief The key a report finding's chat has, as its Ask follow-up
		/// opens it, and where a row of the report's chats goes.
		void set_report_chat_keys(std::function<std::string(const report_draft&)> aKeys);
		void set_report_chat_dispatch(std::function<void(const std::string& aKey)> aOpen);
		/// \brief Whether the active tab is a report.
		[[nodiscard]] auto report_shown() const noexcept -> bool { return ReportShown; }
		/// \brief [[BPR-2258]], owner 2026-11-18: "I'd rather stay on the
		/// report". While held, the report on screen stays there and the
		/// files' strip stays as it was last drawn, whichever tab the host
		/// makes active underneath to put a finding's draft at its line;
		/// [[BPR-2475]] so does the drawer beside it, the report's chat open
		/// there included. Released, the window draws the tabs as they are
		/// and places the chat by the tab then active. Holds only while a
		/// report is shown.
		void               hold_report(bool aHeld);
		[[nodiscard]] auto report_held() const noexcept -> bool { return ReportHeld; }
		[[nodiscard]] auto review_ask_button() const noexcept -> ask_menu_button* { return ReviewAskButton; }
		[[nodiscard]] auto file_ask_button() const noexcept -> ask_menu_button* { return FileAskButton; }
		/// \brief What an Ask menu of `aAnchor` is about now: the active file
		/// and the Comments drawer's open thread.
		[[nodiscard]] auto ask_request(core::quick_ask_anchor aAnchor) const -> ask_menu_request;
		/// \brief Fills `aMenu` for `aRequest`, as each Ask control does.
		void fill_quick_ask(QMenu& aMenu, const ask_menu_request& aRequest);
		/// \brief RFC-BPR-0117. The answer's card at the file's header; shown
		/// while it holds a turn for the active tab's file.
		[[nodiscard]] auto explain_card() const noexcept -> explain_file_card* { return ExplainCard; }
		void               present_explain_file(const explain_file_progress& aProgress);
		void               dismiss_explain_file();
		/// \brief RFC-BPR-0118 ([[BPR-2078]]). One press of Suggest the change
		/// on the drawer draft: its lines, the head as the press read it, and
		/// the reviewer's words.
		struct suggest_change_press
		{
			core::review_draft_id        Draft;
			core::source_line_ref        Anchor;
			std::uint32_t                First = 0U;
			std::uint32_t                Last  = 0U;
			std::vector<core::text_line> Head;
			std::string                  Prose;
		};
		/// \brief RFC-BPR-0118. Where a press goes, and where Stop goes.
		void set_suggest_change_dispatch(std::function<void(const suggest_change_press&)> aDispatch, std::function<void()> aCancel);
		/// \brief RFC-BPR-0118. Whether an agent is set up; a press without
		/// one says so in the panel.
		void set_suggest_change_ready(bool aReady);
		/// \brief RFC-BPR-0118. The press was not sent, or the run ended
		/// without an answer: \p aWords, in the panel.
		void refuse_suggest_change(const QString& aWords);
		/// \brief RFC-BPR-0118. The agent's answer to the running press. The
		/// core decides (`core::decide_suggested_change`) against the head
		/// now: an accepted reply opens in the head pane, unsaved; a refused
		/// one says which check failed and keeps the reply as text.
		/// \returns The core's refusal, `none` when it opened.
		auto offer_suggested_change(const std::string& aAnswer) -> core::suggest_change_refusal;
		/// \brief RFC-BPR-0118. The panel's state, for tests and the composition.
		[[nodiscard]] auto agent_suggestion_presentation_now() const -> agent_suggestion_presentation;
		/// \brief RFC-BPR-0118. The card actions, as the drawer's buttons send them.
		void act_on_agent_suggestion(card_action aAction);
		/// \brief The active tab's file; empty when no tab is open.
		[[nodiscard]] auto active_document_path() const -> QString;
		/// \brief [[BPR-1132]]. Ctrl+Tab and Ctrl+Shift+Tab (the Control key on
		/// macOS too), window-owned.
		[[nodiscard]] auto next_tab_action() const noexcept -> QAction*;
		[[nodiscard]] auto previous_tab_action() const noexcept -> QAction*;
		/// \brief [[BPR-1132]]. Cmd-W (Ctrl+W): closes the active tab.
		[[nodiscard]] auto close_tab_action() const noexcept -> QAction*;
		/// \brief [[BPR-1132]]. The Comments tab's notice for a tab over an
		/// older pair: how many threads are on later updates, and Show them.
		[[nodiscard]] auto older_pair_notice() const noexcept -> QWidget*;
		[[nodiscard]] auto older_pair_notice_text() const -> QString;
		[[nodiscard]] auto show_later_threads_button() const noexcept -> QPushButton*;
#if defined(_WIN32)
		/// \brief Which part of the Windows title row a window point falls on.
		///
		/// \details [[BPR-0653]]. The strip is the title row on Windows. Its bare
		/// surface is the caption, the three caption buttons are their own parts,
		/// and every control is client. Presentation answers; the host turns the
		/// answer into the platform's hit-test code.
		[[nodiscard]] auto title_row_part_at(QPoint aWindowPoint) const -> title_row_part;
		/// \brief Minimise, maximise-or-restore and close, the strip's last three stops.
		[[nodiscard]] auto caption_buttons() const noexcept -> windows_caption_buttons*;
		/// \brief The compact menu control at the strip's left, standing in for the menu bar.
		[[nodiscard]] auto strip_menu_button() const noexcept -> QToolButton*;
#endif
		/// \brief The title row's modality control, at its right beside refresh.
		///
		/// \details [[BPR-0646]]. Overview, Read, Review and Discuss are
		/// presets for which drawers are open. Choosing one dispatches the
		/// core's exact set-drawer intents; the control shows the last chosen
		/// preset until the next, whatever a manual toggle did in between.
		[[nodiscard]] auto modality() const noexcept -> modality_control*;
		/// \brief Home's landing while nothing is open: sign in, or choose.
		[[nodiscard]] auto home_landing() const noexcept -> workbench_landing*;
		/// \brief RFC-BPR-0032 amendment r1. Home's account setup.
		[[nodiscard]] auto account_setup() const noexcept -> account_setup_view*;
		/// \brief The decorative Home presentation, absent when assets were refused.
		[[nodiscard]] auto dif() const noexcept -> dif_widget*;
		/// \brief The explicit action that reveals the Agent tab.
		[[nodiscard]] auto ai_tools_action() const noexcept -> QAction*;
		/// \brief Compose's illustration slot for the currently offered workshop revision.
		[[nodiscard]] auto dif_workshop_slot() const noexcept -> QWidget*;
		/// \brief [[BPR-0775]]. Dif's resting place at the start of the status line.
		///
		/// \details Mandate r2: Dif greets on the first-launch card and otherwise
		/// rests in the window's bottom-left corner. The slot reserves the status
		/// line's leading edge while Home shows him there; the sprite itself is a
		/// window child laid over the slot's bottom-left, with no pointer or
		/// focus path.
		[[nodiscard]] auto dif_corner_slot() const noexcept -> QWidget*;
		/// \brief Applies the profile's accepted visibility and motion resolution.
		void adopt_dif(core::dif_resolution aResolution);
		/// \brief Primes the exact accepted review whose AI projections may cue Dif.
		void observe_dif_context(
			core::application_session_id aSession,
			core::pull_request_authority aAuthority,
			core::agent_revision_binding aBinding);
		void clear_dif_context();
		/// \brief Offers already-presented accepted AI facts to the Qt-local router.
		void admit_dif_invocation(
			const application::agent_invocation_projection_identity& aIdentity);
		void start_dif_invocation(
			const application::agent_invocation_projection_identity& aIdentity);
		void present_dif_agent_delivery(
			const application::agent_invocation_projection_identity& aIdentity,
			const application::agent_finding_delivery&               aDelivery,
			bool                                                     aReplyPresented,
			bool                                                     aFindingsPresented);
		void finish_dif_invocation(
			const application::agent_invocation_projection_identity& aIdentity,
			application::agent_run_outcome                           aOutcome);
		void present_dif_workshop(
			const core::agent_session& aSession,
			std::uint64_t              aActionGeneration,
			core::review_draft_id      aDraft,
			std::uint64_t              aRevision,
			std::string_view           aProposed);
		void begin_dif_draft(
			const core::revisioned_review_draft_command& aCommand);
		void accept_dif_draft(
			const core::revisioned_review_draft_command& aCommand,
			const core::revisioned_review_draft&         aAccepted);
		void cancel_dif_draft(
			const core::revisioned_review_draft_command& aCommand);
		void present_dif_continuation(
			const core::agent_session&            aSession,
			const core::agent_continuation_offer& aOffer);
		/// \brief The strip's Home button: Home on demand, checked while shown.
		///
		/// \details While Home shows over an open review it is that review's
		/// way back instead: unchecked and uncheckable, a return arrow, and
		/// named "Return to #123 …" in its text, tooltip and accessible name.
		[[nodiscard]] auto home_action() const noexcept -> QAction*;
		/// \brief True while the Home button is the way back to an open review.
		[[nodiscard]] auto home_action_returns() const noexcept -> bool;
		/// \brief [[BPR-2216]]. True while a pull request opened from a Home row
		/// is loading and the core has made it this window's own: Home shows
		/// over it with the way back, and its read goes on.
		[[nodiscard]] auto listed_opening() const -> bool;
		/// \brief Shows Home, or returns to the review when Home was asked for.
		void choose_home(bool aHome);
		/// \brief Home: the whole centre while nothing is open.
		///
		/// \details [[BPR-0646]] [[BPR-0650]]. Home carries the landing card and
		/// the review queue; the review workbench (drawers, epoch line, panes,
		/// review editor) is shown only once a pull request, a comparison or an
		/// active workbench exists. Nothing of the workbench makes sense before.
		[[nodiscard]] auto home_page() const noexcept -> QWidget*;
		[[nodiscard]] auto showing_home() const -> bool;

		/// \brief The Home rows selected now, in every list: one at most.
		[[nodiscard]] auto home_selected_rows() const -> int;
		/// \brief RFC-BPR-0108 as amended by the owner, 2026-11-13: a local
		/// draft is shown in this window's own review surface, with only the
		/// additions `local_draft_parts` names. Built with the window.
		[[nodiscard]] auto local_draft() const noexcept -> local_draft_parts*;
		/// \brief Shows the local draft in the review surface, titled in the
		/// title row with its Local draft badge. A pull request open behind it
		/// returns when the draft is left.
		void show_local_draft(const QString& aTitle);
		/// \brief Returns to Home or to the open pull request.
		void               leave_local_draft();
		[[nodiscard]] auto showing_local_draft() const noexcept -> bool;
		/// \brief [[BPR-2196]]. Create Draft PR… opens Author at its Workflow
		/// tab, where the publish steps are (a local draft has no Status tab
		/// until its pull request exists).
		void show_local_publication();
		/// \brief [[BPR-2196]]. The host's word on the pull request shown: the
		/// viewer's own case (the core's `author_case_of`), or none.
		void set_pull_request_author_case(std::optional<core::author_case> aCase);
		/// \brief [[BPR-2196]]. The case the window shows: Author is offered when there is one.
		[[nodiscard]] auto author_case() const -> std::optional<core::author_case>;
		/// \brief [[BPR-2460]]. Where the gestures of Author's worktree row,
		/// its left-drawer ask and the set-up dialog go.
		void set_author_worktree_dispatch(author_worktree_dispatch aDispatch);
		/// \brief [[BPR-2602]], owner 2026-12-09. The host's offer of Update
		/// from target with agent for the shown pull request's own worktree:
		/// Author's checklist has its row while the offer names a target.
		void               set_author_update(author_update_offer aOffer);
		[[nodiscard]] auto author_update() const noexcept -> const author_update_offer& { return AuthorUpdate; }
		/// \brief [[BPR-2602]]. Overview Status's shortcut: Author, on its
		/// Workflow tab, with the update started there. False, and nothing
		/// changes, when Author offers no update.
		auto start_author_update() -> bool;
		/// \brief [[BPR-2460]]. The host's word on the shown pull request's
		/// worktree: the row, the ask and the dialog follow it.
		void present_author_worktree(const application::author_worktree_projection& aWorktree);
		/// \brief Replaces the system's folder dialog, for a course that cannot answer one.
		void set_author_folder_chooser(author_folder_chooser aChooser);
		/// \brief The set-up dialog while it is open; null otherwise.
		[[nodiscard]] auto author_worktree_setup() const noexcept -> author_worktree_dialog*;
		/// \brief The worktree last presented.
		[[nodiscard]] auto author_worktree() const noexcept -> const application::author_worktree_projection& { return WorktreeShown; }
		/// \brief RFC-BPR-0122 ([[BPR-2105]]). The host's word on whether the
		/// shown pull request's header offers Address feedback (the core's
		/// `address_feedback_offered`): the Overview's title line and Pull
		/// Request > Address Feedback follow it.
		void set_address_feedback_offer(bool aOffered);
		/// \brief RFC-BPR-0122. Address feedback pressed on the shown pull
		/// request: its associated draft opens on Feedback, or the worktree is
		/// asked for and judged (`core::decide_address_feedback`). Then opens
		/// the current stage, with evaluation available as amendment A8 allows.
		void address_feedback(bool aWithoutAgent = false);
		/// \brief RFC-BPR-0122. Address feedback pressed on a Home row: the pull
		/// request opens, so its conversations are read ([[BPR-2106]]), and once
		/// its head is read its associated draft opens on Feedback, or its
		/// worktree is asked for.
		void               address_feedback_from_home(const core::queue_item& aItem, bool aWithoutAgent = false);
		[[nodiscard]] auto address_feedback_action() const noexcept -> QAction* { return AddressFeedbackAction; }
		/// \brief RFC-BPR-0122. Feedback's report's page, and the head state it shows.
		[[nodiscard]] auto author_feedback_page() const noexcept -> QWidget* { return AuthorFeedbackPage; }
		/// \brief [[BPR-2634]]. Feedback is a report in a document tab
		/// (`core::feedback_report_key`): `author_feedback_page` is that
		/// report's page, in front while its tab is. A chat is the report's
		/// item chat, opened through `set_feedback_chat_dispatch` with the
		/// item as its subject; the drawer beside the report lists them
		/// ("Chats about this feedback").
		///
		/// [[BPR-2653]]. Author's drawer has no Feedback tab (owner,
		/// 2026-12-16: "Both could just be opened from a button in
		/// workflow"). Workflow's Feedback row says the stage and what is
		/// left in one line (`core::feedback_row_words`), the branch's
		/// standing under it when that is a recovery task, and holds Open
		/// Feedback Report, which opens the tab as Address feedback does.
		/// `feedback_open_report_button` is that row's button: the rows are
		/// made anew by a presentation, so ask again after one. Null while
		/// the row is not shown.
		///
		/// [[BPR-2639]]. The page's head offers Address all (one ask about
		/// every item not decided and not suggested for) and Close report;
		/// each item has its own ask as a glyph beside its disposition
		/// (`workbenchFeedbackItemSuggest`). The report's tab is Author's: it
		/// leaves the strip when the window leaves Author and is back when
		/// the window returns, if it was open (`core::decide_feedback_report_tab`).
		[[nodiscard]] auto feedback_open_report_button() const -> QPushButton*;
		[[nodiscard]] auto feedback_report_shown() const noexcept -> bool { return FeedbackReportShown; }
		[[nodiscard]] auto feedback_address_all_button() const noexcept -> QPushButton* { return FeedbackAddressAllButton; }
		[[nodiscard]] auto feedback_close_report_button() const noexcept -> QPushButton* { return FeedbackCloseButton; }
		/// \brief [[BPR-2643]]. What is left to decide, and the way to it.
		///
		/// \details The owner, 2026-12-15: "I wish I could jump to next not
		/// decided. Right now it seems I have no way to even know that there
		/// is one that wants my answer still unless I'm looking at it." The
		/// head's counts row says how many items have no disposition ("3
		/// undecided", "All decided"); Next undecided, and its key, scroll to
		/// the next of them in the report's order and put the keyboard on
		/// its disposition, beginning again at the top past the last
		/// (`core::next_undecided_feedback_item`).
		[[nodiscard]] auto feedback_undecided_label() const noexcept -> QLabel* { return FeedbackUndecidedLabel; }
		[[nodiscard]] auto feedback_next_undecided_button() const noexcept -> QPushButton* { return FeedbackNextUndecidedButton; }
		[[nodiscard]] auto feedback_next_undecided_action() const noexcept -> QAction* { return FeedbackNextUndecidedAction; }
		/// \brief The item Next undecided last went to; empty before any.
		[[nodiscard]] auto feedback_undecided_at() const noexcept -> const std::string& { return FeedbackUndecidedAt; }
		/// \brief [[BPR-2643]]. Find on the report's page ("I wish cmd+f
		/// find worked on this page"): the pane's Find bar in its page scope,
		/// opened by View > Find while the report's page stands. Null until
		/// the page is built.
		[[nodiscard]] auto feedback_find_bar() const -> source_find_bar*;
		[[nodiscard]] auto feedback_find_shown() const -> bool;
		[[nodiscard]] auto feedback_find_matches() const -> std::size_t;
		/// \brief The ordinal of the match in front, and the widget and
		/// words it marks.
		[[nodiscard]] auto feedback_find_current() const -> std::optional<std::size_t>;
		[[nodiscard]] auto feedback_find_part() const -> QWidget*;
		[[nodiscard]] auto feedback_find_text() const -> QString;
		void               open_feedback_report();
		void               set_feedback_chat_dispatch(std::function<void(core::follow_up_subject)> aOpen);
		/// \brief The subject of the item a feedback chat's key names, as the
		/// report holds it now; none when the key is no item's of this report.
		[[nodiscard]] auto feedback_chat_subject(const std::string& aKey) const -> std::optional<core::follow_up_subject>;
		/// \brief Puts a feedback chat's proposed reply where the item's reply
		/// waits unsent: a conversation's among the pull request's replies.
		/// \return False when the key names no conversation of this report,
		/// or nothing takes replies; the words are then left with the caller.
		auto draft_feedback_chat_reply(const std::string& aKey, const QString& aText) -> bool;
		/// \brief The unsent reply a feedback chat's proposal would replace:
		/// the conversation's, as Replies holds it, or empty with none; none
		/// when the key names no item of this report that takes a reply.
		[[nodiscard]] auto feedback_chat_reply_text(const std::string& aKey) const -> std::optional<std::string>;
		/// \brief Shows the lines of the candidate a feedback chat's item is on, when they are placed.
		void               reveal_feedback_chat(const std::string& aKey);
		[[nodiscard]] auto feedback_head_shown() const noexcept -> const core::feedback_head& { return FeedbackHeadShown; }
		/// \brief [[BPR-2664]] (owner, 2026-12-17: "I never got to see any
		/// work product of addressing the feedback to fix"). What a branch its
		/// pull request is ahead of can do, as the core decided it; the
		/// report's **Fetch and Update**, shown while that is the step; what
		/// its last press came to; and the fix run's result, said above its
		/// changes ("The run changed no file and made no commit.").
		[[nodiscard]] auto feedback_recovery_shown() const noexcept -> const core::feedback_recovery& { return FeedbackRecoveryShown; }
		[[nodiscard]] auto feedback_update_button() const noexcept -> QPushButton* { return FeedbackUpdateButton; }
		[[nodiscard]] auto feedback_update_outcome() const noexcept -> QLabel* { return FeedbackUpdateOutcome; }
		[[nodiscard]] auto feedback_product_label() const noexcept -> QLabel* { return FeedbackProduct; }
		/// \brief RFC-BPR-0122 ([[BPR-2106]]). The accepted read of the
		/// viewer's own pull request, as Feedback needs it, or none. Feedback
		/// lists its items when the shown draft is associated with that pull
		/// request.
		[[nodiscard]] auto feedback_prepared_mark() const noexcept -> prepared_answer_mark* { return FeedbackPrepared; }
		void               set_feedback_source(std::optional<core::feedback_source> aSource);
		/// \brief RFC-BPR-0122. The items Feedback shows, as the core selected
		/// them, and where each conversation is on the candidate.
		[[nodiscard]] auto feedback_shown() const noexcept -> const core::feedback_list& { return FeedbackShown; }
		[[nodiscard]] auto feedback_placements_shown() const noexcept -> const std::vector<core::feedback_placement>& { return FeedbackPlacementsShown; }
		/// \brief RFC-BPR-0122. Conversations asked about whose place on the
		/// candidate has not come back yet.
		[[nodiscard]] auto feedback_placing() const noexcept -> bool { return FeedbackPlacementsShown.size() < FeedbackAnchorsAsked.size(); }
		/// \brief RFC-BPR-0145 AC07 ([[BPR-2573]]). What the replies view knows
		/// of the shown pull request besides the roster: its number, the
		/// signed-in login, its review conversations and its files' patches,
		/// from the accepted read. Sent for every pull request, mine or one I
		/// review.
		struct replies_context
		{
			std::uint64_t                                    Number = 0U;
			std::string                                      Viewer;
			std::vector<core::feedback_thread_input>         Threads;
			std::vector<std::pair<std::string, std::string>> Patches;

			auto operator==(const replies_context&) const -> bool = default;
		};
		void set_replies_context(replies_context aContext);
		/// \brief Where the replies view's gestures go: one draft command at
		/// the revision the view listed (edit, hold back, discard).
		void set_replies_dispatch(std::function<void(core::revisioned_review_draft_command)> aDispatch);
		/// \brief Opens the replies sheet over the window, or closes it
		/// keeping what was written. Nothing is sent.
		void               open_replies();
		void               close_replies();
		[[nodiscard]] auto replies_open() const -> bool;
		[[nodiscard]] auto replies_view_sheet() const noexcept -> replies_sheet* { return RepliesSheet; }
		[[nodiscard]] auto replies_shown() const noexcept -> const core::replies_view& { return RepliesShown; }
		/// \brief Feedback's Replies button.
		[[nodiscard]] auto feedback_replies_button() const noexcept -> QPushButton* { return FeedbackRepliesButton; }
		/// \brief RFC-BPR-0123 ([[BPR-2108]]). The line that says what the
		/// evaluation did, and Accept all.
		[[nodiscard]] auto feedback_evaluation_line() const noexcept -> QLabel* { return FeedbackEvaluationLine; }
		/// \brief RFC-BPR-0145 ([[BPR-2571]]). The workflow's stages and their
		/// decisions: Address feedback (Fix the failure; an agent control while
		/// it starts Evaluate feedback) with Without an agent in its menu;
		/// Iterate… and Implement on the proposal; Stop while the agent works;
		/// Iterate…'s one-line field and what it is about.
		[[nodiscard]] auto feedback_stage_shown() const noexcept -> core::feedback_stage { return FeedbackStageShown; }
		[[nodiscard]] auto feedback_stages_label() const noexcept -> QLabel* { return FeedbackStages; }
		[[nodiscard]] auto feedback_address_button() const noexcept -> QToolButton* { return FeedbackAddressButton; }
		[[nodiscard]] auto feedback_without_agent_action() const noexcept -> QAction* { return FeedbackWithoutAgentAction; }
		[[nodiscard]] auto feedback_iterate_button() const noexcept -> QPushButton* { return FeedbackIterateButton; }
		[[nodiscard]] auto feedback_implement_button() const noexcept -> QPushButton* { return FeedbackImplementButton; }
		/// \brief [[BPR-2683]]. Implement as the core decided it
		/// (`core::decide_feedback_implement`), and the line that stands over
		/// the foot's row whenever it may not be pressed: why and what to do,
		/// the items in the way by name, and the one action that mends it
		/// (go to the first of those items, or Fetch and Update). The owner,
		/// 2026-12-18: "the implement button is disabled, not clickable. So
		/// I'm stuck." A disabled Implement is never without that line.
		[[nodiscard]] auto feedback_implement_shown() const noexcept -> const core::feedback_implement& { return FeedbackImplementShown; }
		[[nodiscard]] auto feedback_implement_reason() const noexcept -> QLabel* { return FeedbackImplementWhy; }
		[[nodiscard]] auto feedback_implement_reason_button() const noexcept -> QPushButton* { return FeedbackImplementGo; }
		[[nodiscard]] auto feedback_stop_button() const noexcept -> QPushButton* { return FeedbackStopButton; }
		[[nodiscard]] auto feedback_iterate_field() const noexcept -> QLineEdit* { return FeedbackIterateField; }
		[[nodiscard]] auto feedback_iterate_about() const noexcept -> QLabel* { return FeedbackIterateAbout; }
		[[nodiscard]] auto feedback_selected() const noexcept -> const std::vector<std::string>& { return FeedbackSelected; }
		/// \brief Select or clear an item for Iterate…, or for a first
		/// evaluation ([[BPR-2607]]), as clicking its card or its Select box does.
		void toggle_feedback_selection(const std::string& aItem);
		/// \brief Pull Request › Address Feedback Without an Agent.
		[[nodiscard]] auto address_feedback_plain_action() const noexcept -> QAction* { return AddressFeedbackPlainAction; }
		/// \brief [[BPR-2632]]. A press of Address feedback waiting in Author
		/// for the worktree of the pull request shown.
		[[nodiscard]] auto address_feedback_asking() const noexcept -> bool { return FeedbackWorktreeAsked.has_value(); }
		[[nodiscard]] auto feedback_accept_all_button() const noexcept -> QPushButton* { return FeedbackAcceptAllButton; }
		/// \brief RFC-BPR-0123 ([[BPR-2109]]). Fix accepted items: the
		/// composition's change run as it stands, whether a fix run may start
		/// now and why not. Feedback shows the run's changes with the items
		/// the agent attributes each file to, each item's report, Fix on an
		/// item decided Fix, Check the fix per item and for every fixed item.
		void present_feedback_fix(const application::local_change_projection& aProjection, bool aAvailable, const QString& aWhy);
		/// \brief Keep, Revert and Show on Feedback's copy of the run's changes.
		void               set_feedback_change_dispatch(local_change_card_dispatch aDispatch);
		[[nodiscard]] auto feedback_fix_button() const noexcept -> QPushButton* { return FeedbackFixButton; }
		[[nodiscard]] auto feedback_check_all_button() const noexcept -> QPushButton* { return FeedbackCheckAllButton; }
		[[nodiscard]] auto feedback_change_card() const noexcept -> local_change_card* { return FeedbackChangeCard; }
		/// \brief Implement: the proposal accepted as shown, then the fix run,
		/// then Draft replies once the run's report is kept (RFC-BPR-0145 A8).
		void implement_feedback();
		/// \brief RFC-BPR-0123 ([[BPR-2110]]). Draft replies: one read-only
		/// question for every item with a disposition and no reply yet (or the
		/// items named). Its answer comes back through
		/// `feedback_replies_drafted`.
		void               draft_feedback_replies(std::vector<std::string> aItems);
		[[nodiscard]] auto feedback_draft_replies_button() const noexcept -> QPushButton* { return FeedbackDraftRepliesButton; }
		/// \brief The items that have a reply: unsent in this pull request's
		/// drafts or the author's last word in the conversation, and the
		/// reviews whose reply was written in the pull request's comment.
		[[nodiscard]] auto feedback_answered() const -> std::vector<std::string>;
		/// \brief The replies Draft replies' answer drafted: conversations'
		/// go to the pull request's own unsent replies through the dispatch,
		/// a review's into the pull request's comment, unsent. Nothing is posted.
		void feedback_replies_drafted(std::vector<core::feedback_drafted_reply> aReplies);
		/// RFC-BPR-0145 ([[BPR-2572]]). With replace, a redraft: an unsent
		/// reply takes the new words in place of its own.
		using feedback_reply_dispatch = std::function<void(std::vector<std::pair<std::string, std::string>>, bool, std::function<void(std::optional<std::size_t>)>)>;
		void set_feedback_reply_dispatch(feedback_reply_dispatch aDispatch);
		/// \brief RFC-BPR-0124 as amended by A8 ([[BPR-2112]]). Push and post
		/// replies: the result page is the exact plan, and one press carries
		/// it out in order. The author's own Git makes the commit and the push
		/// through the worktree's host; the response is kept on the draft.
		struct feedback_response_local
		{
			std::function<void(core::local_commit_request)>                                Commit;
			std::function<void(core::git_commit_oid)>                                      Push;
			std::function<void()>                                                          CheckAgain;
			std::function<void(core::feedback_response_record, std::function<void(bool)>)> Record;
		};
		void set_feedback_response_local(feedback_response_local aDispatch);
		/// \brief Each GitHub step answers once: done, failed (known not to
		/// have happened) or unknown (the answer was lost), with why.
		using feedback_response_answer = std::function<void(core::response_outcome, std::string)>;
		/// \brief The pull request's own GitHub paths: GitHub's head read
		/// until it is the commit pushed; a reply posted through the existing
		/// reply path (the step, and its words as posted); a resolution; a
		/// review request; and a read of what GitHub has, before resuming.
		struct feedback_response_github
		{
			std::function<void(std::string, feedback_response_answer)>                      Observe;
			std::function<void(core::response_step, std::string, feedback_response_answer)> Reply;
			std::function<void(std::string, feedback_response_answer)>                      Resolve;
			std::function<void(std::string, feedback_response_answer)>                      Request;
			/// The read finds, for the response it is given, each reply already
			/// in its conversation, each conversation resolved and each review
			/// requested; none when GitHub could not be read.
			std::function<void(const core::feedback_response_record&, std::function<void(std::optional<core::response_observed>)>)> Read;
		};
		void set_feedback_response_github(feedback_response_github aDispatch);
		void follow_feedback_replies(std::string_view aHead, std::span<const core::thread_reply_carry> aCarried);
		/// \brief The GitHub steps as bound: what the press calls, for a
		/// course that drives the application's own steps.
		[[nodiscard]] auto feedback_response_github_bound() const noexcept -> const feedback_response_github& { return FeedbackResponseGitHub; }
		/// \brief The press: a new response from the plan shown, or the
		/// remainder of a stopped one.
		void publish_feedback_response();
		/// \brief The plan as the page shows it now; none off the stage.
		[[nodiscard]] auto feedback_response_plan() const -> std::optional<core::response_plan>;
		/// \brief The response pressed, as it stands.
		[[nodiscard]] auto feedback_response_shown() const noexcept -> const std::optional<core::feedback_response_record>& { return FeedbackResponse; }
		[[nodiscard]] auto feedback_respond_button() const noexcept -> QPushButton* { return FeedbackRespondButton; }
		[[nodiscard]] auto feedback_response_part() const noexcept -> QWidget* { return FeedbackResponsePart; }
		[[nodiscard]] auto feedback_response_subject() const noexcept -> QLineEdit* { return FeedbackResponseSubject; }
		[[nodiscard]] auto feedback_response_description() const noexcept -> QPlainTextEdit* { return FeedbackResponseDescription; }
		/// \brief A tick box of the plan: `resolve:<thread>` or `request:<login>`.
		[[nodiscard]] auto feedback_response_tick(const std::string& aName) const -> QCheckBox*;
		/// \brief The words the page says about the response (what failed, what to do).
		[[nodiscard]] auto feedback_response_note() const noexcept -> QLabel* { return FeedbackResponseNote; }
		/// \brief [[BPR-2196]]. Author's drawer tabs: Workflow and Agent.
		/// [[BPR-2653]]: its Tour and Feedback tabs are gone; Workflow's rows
		/// open the tour's tab and Feedback's report.
		[[nodiscard]] auto author_tabs() const noexcept -> QTabBar*;
		/// \brief [[BPR-2280]]. The pull request's description in Author's
		/// Workflow tab: read, edited and saved by its author.
		[[nodiscard]] auto author_description() const noexcept -> author_description_editor* { return AuthorDescription; }
		/// \brief [[BPR-2280]]. The host's word on whether the viewer can save
		/// the description on this connection: the Author editor's Edit and
		/// Draft Description follow it.
		void set_author_description_editable(bool aEditable);
		/// \brief The draft's projection: its files fill the Files tree and
		/// Overview, its parts are presented.
		void present_local_draft(const application::local_draft_workbench_projection& aProjection);
		/// \brief Author state's projection: the Local Changes tab, the Edit
		/// view and the branch.
		void present_local_changes(const application::local_changes_projection& aProjection);
		/// \brief Shows one local comparison in the diff viewer, as a pull
		/// request's file is shown. A presentation already shown is not shown again.
		void present_local_comparison(const std::shared_ptr<const application::local_presentation>& aPresentation);
		/// \brief The comparison the diff viewer shows for the draft, if any.
		[[nodiscard]] auto local_comparison() const noexcept -> const std::shared_ptr<const application::local_presentation>&;
		/// \brief Where a local draft's syntax requests go: a comparison's sides
		/// and the Edit view's text are classified by the window's own definitions.
		void set_local_syntax_dispatch(std::function<void(const std::string& aPath, const std::string& aDocument)> aDispatch);
		/// \brief Adopts a classification for any local text it describes:
		/// either side of the shown comparison, or the Edit view's text.
		void adopt_local_syntax(const std::string& aDocument, const application::shared_token_spans& aSpans);
		/// \brief The Files tab and the Local Changes tab, for courses.
		[[nodiscard]] auto file_search_tabs() const noexcept -> QTabWidget*;
		/// \brief Chooses a draft file's row in the Files tree, as a click on it does.
		/// \returns Whether the draft has that file.
		auto open_local_file(const QString& aPath) -> bool;
		/// \brief Where Stage Change and Unstage Change on the code's menu go:
		/// the path, the change, and whether it is staged (true) or unstaged.
		void set_local_change_dispatch(std::function<void(const std::string&, core::local_change_hunk, bool)> aDispatch);
		/// \brief Told when a local draft starts or stops being shown, so the
		/// Search tab's results go to the draft's search or the pull request's.
		void set_local_draft_observer(std::function<void(bool)> aObserver);
		/// \brief RFC-BPR-0113 AC05. What closing the window or quitting asks
		/// first (the Edit view's unsaved edits): true leaves now; false
		/// stays, and the continuation runs once a chosen Save has written.
		void set_leave_guard(std::function<bool(std::function<void()>)> aGuard);
		/// \brief [[BPR-2674]]. What the window's Refresh does for a local
		/// draft: its worktree and GitHub's branch are read again. While a
		/// draft shows, Refresh is offered whether or not a pull request was
		/// read from GitHub, and a press reaches this beside the pull
		/// request's own refresh.
		void set_local_refresh_dispatch(std::function<void()> aDispatch);
		/// \brief [[BPR-2677]]. The notice over Author's diff, shown only
		/// while the diff is not current, for courses.
		[[nodiscard]] auto author_source_notice() const noexcept -> qt::author_source_notice_view* { return AuthorSource; }
		/// \brief [[BPR-2679]]. The band that says a tour stop's lines are
		/// being picked; null until the mode was first entered.
		[[nodiscard]] auto tour_line_pick() const noexcept -> qt::tour_line_pick_band* { return TourLinePick; }
		/// \brief [[BPR-2679]]. Where the code's selection is in the pull
		/// request, as a place a tour stop can take; nothing when no line
		/// that can take one is selected. The host knows; the window asks
		/// while a stop's lines are picked.
		void set_tour_line_pick_source(std::function<std::optional<core::tour_code_destination>()> aSelection);
		/// \brief [[BPR-2679]]. The selection or the tab in front changed:
		/// the picking band follows.
		void refresh_tour_line_pick() { present_tour_line_pick(); }
		/// \brief Asks the leave guard, when there is one: whether the window
		/// may be left now; `aThen` leaves later, after a chosen Save.
		[[nodiscard]] auto may_leave(std::function<void()> aThen = { }) -> bool;
		/// \brief The tab index of Local Changes, or -1 when it is not in the tabs.
		[[nodiscard]] auto local_changes_tab() const -> int;
		/// \brief Home's author entry: Prepare pull request… and In
		/// preparation, above Home's sections (X01), and the marks on pull
		/// request rows a draft became (X02).
		void present_local_drafts(const application::local_draft_home_projection& aHome);
		/// \brief Home variant 1: a local draft row's age, as Home's rows say theirs.
		[[nodiscard]] auto home_draft_age(std::int64_t aUpdated) const -> QString;
		void               set_local_draft_entry_dispatch(std::function<void()> aPrepare, std::function<void(const core::local_draft_id&)> aResume);
		[[nodiscard]] auto home_prepare_button() const noexcept -> QPushButton*;
		[[nodiscard]] auto home_drafts_list() const noexcept -> QListWidget*;
		[[nodiscard]] auto home_open_preparation_action() const noexcept -> QAction*;
		/// [[BPR-0727]]. The reason of the last gesture the core refused, as
		/// published; `none` until one is.
		[[nodiscard]] auto last_refusal() const noexcept -> core::workbench_reason_code;
		[[nodiscard]] auto current_modality() const noexcept -> review_modality;
		/// \brief Enters a modality, or chooses it as the strip or its key does.
		///
		/// \details [[BPR-1295]]. Every path that lands in a modality enters
		/// it, and Review then keeps the arrangement it last had in this
		/// window. `choose` is the strip's button and key: choosing Review
		/// while it shows applies its preset.
		void choose_modality(review_modality aModality, core::workbench_modality_entry aEntry = core::workbench_modality_entry::enter);
		/// \brief [[BPR-1295]]. Hide Drawers: hides every open drawer, or
		/// shows the ones it hid; Command-B (Ctrl+B), the View menu and the
		/// title row's button beside the Comments toggle.
		[[nodiscard]] auto toggle_drawers_action() const noexcept -> QAction*;
		/// \brief The strip's account button: sign-in while signed out,
		/// the accounts settings page once signed in.
		[[nodiscard]] auto account_action() const noexcept -> QAction*;
		/// \brief The repository and pull request identity at the strip's left.
		[[nodiscard]] auto identity_label() const noexcept -> QLabel*;
		/// \brief [[BPR-1338]]. Open on GitHub: the open pull request's page, or on
		/// Home the current row's. Command-Shift-O (Ctrl+Shift+O), the Pull Request
		/// menu, the title row's button and Home's row menus.
		[[nodiscard]] auto open_on_github_action() const noexcept -> QAction*;
		/// \brief [[BPR-1338]]. The icon button right after the pull request's name.
		[[nodiscard]] auto open_on_github_button() const noexcept -> QToolButton*;
		/// \brief [[BPR-1338]]. The menu a Home row opens on a right click.
		[[nodiscard]] auto home_row_menu() const noexcept -> QMenu*;
		/// \brief [[BPR-1342]]. Open Review: the Home row the menu was opened on,
		/// in this window (Return). The menu's default.
		[[nodiscard]] auto home_open_review_action() const noexcept -> QAction*;
		/// \brief [[BPR-1342]]. Open Review in New Window: that row in a new
		/// window of this profile (⌘Return, Ctrl+Return off macOS).
		[[nodiscard]] auto home_open_review_window_action() const noexcept -> QAction*;
		/// \brief "change 3 of 11", derived from the comparison the surface holds.
		[[nodiscard]] auto change_position_label() const noexcept -> QLabel*;
		/// \brief "file 3 of 40", from the core's navigation cursor.
		[[nodiscard]] auto file_position_label() const noexcept -> QLabel*;
		[[nodiscard]] auto previous_file_action() const noexcept -> QAction*;
		[[nodiscard]] auto next_file_action() const noexcept -> QAction*;
		/// \brief The review window's single View > Go to header/source command.
		[[nodiscard]] auto header_source_action() const noexcept -> QAction*;
		void               set_header_source_dispatch(std::function<void()> aDispatch);
		/// \brief Presents one command result, announcing no-op reasons or focusing the source.
		void present_header_source_result(core::header_source_resolution aResult);
		/// \brief Routes a navigation press through exact Review restoration; empty cancels retained entry work.
		void set_review_navigation_dispatch(std::function<void(std::optional<core::workbench_command_id>)> aDispatch);
		/// \brief Applies one navigation command after the host has restored Review's exact context.
		void perform_review_navigation(core::workbench_command_id aCommand);
		/// \brief Focuses visible Review content or the originating navigation control.
		void focus_review_navigation(core::workbench_command_id aCommand);
		/// \brief [[BPR-1539]]. Says that a retained navigation press took no
		/// step because the active tab's exact view is unavailable, then focuses
		/// as `focus_review_navigation` does.
		void               refuse_review_navigation(core::workbench_command_id aCommand);
		[[nodiscard]] auto previous_change_action() const noexcept -> QAction*;
		[[nodiscard]] auto next_change_action() const noexcept -> QAction*;
		/// \brief [[BPR-1532]]. View > First change, Option-Shift-Up (Alt+Shift+Up).
		[[nodiscard]] auto first_change_action() const noexcept -> QAction*;
		/// \brief [[BPR-1532]]. View > Last change, Option-Shift-Down (Alt+Shift+Down).
		[[nodiscard]] auto last_change_action() const noexcept -> QAction*;
		[[nodiscard]] auto seen_action() const noexcept -> QAction*;
		[[nodiscard]] auto read_action() const noexcept -> QAction*;
		[[nodiscard]] auto accept_action() const noexcept -> QAction*;
		[[nodiscard]] auto exclude_action() const noexcept -> QAction*;
		/// \brief Opens the bounded secondary private-progress action menu.
		[[nodiscard]] auto review_controls_button() const noexcept
			-> QToolButton*;
		[[nodiscard]] auto review_controls_menu() const noexcept -> QMenu*;
		[[nodiscard]] auto menu_bar() const noexcept -> QMenuBar*;
		/// \brief [[BPR-1588]]. Collapses or expands the Overview's Status drawer.
		[[nodiscard]] auto toggle_status_drawer_action() const noexcept -> QAction*;
		[[nodiscard]] auto view_menu() const noexcept -> QMenu*;
		[[nodiscard]] auto line_numbers_action() const noexcept -> QAction*;
		/// [[BPR-1334]]. View > Line Details.
		[[nodiscard]] auto line_details_action() const noexcept -> QAction*;
		[[nodiscard]] auto one_pane_action() const noexcept -> QAction*;
		/// \brief The review bar's view picker (two panes, one pane; Edit in author state).
		[[nodiscard]] auto review_view_picker() const noexcept -> view_picker* { return ReviewViewPicker; }
		/// \brief [[BPR-1336]]. View > Zoom In, Zoom Out and Actual Size.
		[[nodiscard]] auto zoom_in_action() const noexcept -> QAction*;
		[[nodiscard]] auto zoom_out_action() const noexcept -> QAction*;
		[[nodiscard]] auto actual_size_action() const noexcept -> QAction*;
		/// \brief [[BPR-1336]]. Where a zoom step from the menu, a key, ⌘-scroll
		/// or pinch goes: the profile's appearance host, which decides.
		void set_code_zoom_dispatch(std::function<void(core::code_zoom_step)> aDispatch);
		/// \brief [[BPR-1336]]. Adopts the accepted code record: the commands'
		/// state and reasons, and the comparison's indicator when the zoom moved.
		void adopt_code_zoom(const core::code_font_settings& aCode);
		/// \brief Where a text zoom step from the menu, a key, ⌘-scroll or
		/// pinch over a conversation or report goes: the profile's appearance
		/// host, which decides.
		void set_text_zoom_dispatch(std::function<void(core::zoom_step)> aDispatch);
		/// \brief Adopts the accepted interface record: the reading surfaces
		/// drawn at its text zoom, the commands' state and reasons, and the
		/// text's indicator when the zoom moved.
		void adopt_text_zoom(const core::ui_font_settings& aUi);
		/// \brief What View > Zoom In, Zoom Out and Actual Size step now: the
		/// text when the keyboard is in a conversation or report, or one is
		/// the page in front; the comparison's code otherwise.
		[[nodiscard]] auto zoom_target() const -> core::zoom_target;
		/// \brief The indicator shown for a moment over the text that zoomed.
		[[nodiscard]] auto text_zoom_indicator() const noexcept -> QWidget*;
		[[nodiscard]] auto files_drawer() const noexcept
			-> workbench_drawer_panel*;
		/// \brief [[BPR-0658]]. The files drawer's tree and its order and filter.
		[[nodiscard]] auto files_tree() const noexcept -> files_tree_view*;
		[[nodiscard]] auto files_order_selector() const noexcept -> QComboBox*;
		[[nodiscard]] auto files_filter() const noexcept -> QLineEdit*;
		/// \brief [[BPR-0981]]. The files drawer's empty state under a filter.
		[[nodiscard]] auto files_filter_notice() const noexcept -> filter_empty_notice*;
		[[nodiscard]] auto central_splitter() const noexcept
			-> workbench_central_splitter*;
		[[nodiscard]] auto conversations_drawer() const noexcept
			-> workbench_drawer_panel*;

		/// \brief The threaded conversation the conversations drawer hosts.
		///
		/// \details BPR-0191 route 2: the drawer shows a forest of review
		/// threads rather than a list, so it has no `contents()` model of its
		/// own. This is what it shows instead.
		[[nodiscard]] auto conversation_panel() const noexcept
			-> github_conversation_panel*;
		[[nodiscard]] auto agent_panel() const noexcept -> agent_launch_panel*;
		[[nodiscard]] auto flow_editor() const noexcept -> flow_prompt_editor* { return WritingHooks; }
		/// \brief [[BPR-2179]]. Settings › Prompts: Surfaces and the Prompt
		/// library, the system prompts among them.
		[[nodiscard]] auto prompts() const noexcept -> prompts_page* { return Prompts; }
		/// \brief The profile's suggested prompts reach Settings; the Agent
		/// tab's chips and the tour chats show their sources' offers again
		/// ([[BPR-2181]] AC13: decided outside the window).
		void present_prompt_macros(const application::prompt_macro_projection& aProjection);
		/// \brief Edit Quick Asks…: Settings › Prompts, brought into view.
		void reveal_prompt_macros();
		/// \brief [[BPR-2148]], RFC-BPR-0125 AC22. A chip's menu, from the
		/// Agent tab or a tour chat: Edit this prompt… opens Settings ›
		/// Prompts on it; Turn off turns it off through Settings › Prompts'
		/// own editor and the status bar offers Undo; Suggested prompts
		/// settings… opens the section.
		void act_on_prompt_chip(const agent_suggestion& aPrompt, agent_suggestion_menu_action aAction);
		/// \brief The status bar's Undo after Turn off, while it is offered.
		[[nodiscard]] auto prompt_turn_off_undo() const noexcept -> QToolButton* { return PromptUndo; }
		/// [[BPR-1301]]. Settings > Agents: its Claude process wrapper.
		[[nodiscard]] auto claude_wrapper() const noexcept -> claude_wrapper_panel* { return ClaudeWrapper; }
		/// [[BPR-1753]], RFC-BPR-0092. The Agent tab's setup and its
		/// Settings rows; an agent build adopts the setup into the tab.
		[[nodiscard]] auto agent_setup() const noexcept -> agent_setup_view* { return AgentSetup; }
		[[nodiscard]] auto agent_programs() const noexcept -> agent_programs_panel* { return AgentPrograms; }
		[[nodiscard]] auto clone_folders() const noexcept -> clone_folders_panel* { return CloneFolders; }
		/// \brief The side chat, placed beside the agent launcher it belongs to.
		///
		/// \details BPR-0513. The panel is composed here because the drawer is
		/// where a reviewer can see it; the window supplies no dispatch, so
		/// until the application sets one every gesture on it goes nowhere.
		/// Placement adds nothing to what the panel holds — the aggregate its
		/// own tests bind by name is untouched.
		[[nodiscard]] auto side_chat() const noexcept -> side_chat_panel*;
		[[nodiscard]] auto private_review() const noexcept -> private_review_panel* { return PrivateReview; }
		/// \brief [[BPR-2051]]. Where Enhance on a draft comment, a reply or
		/// a Local comment goes, and how a run it started is stopped.
		void set_enhance_dispatch(enhance_dispatch aDispatch, enhance_cancel aCancel, enhance_decided aDecided = { });
		/// \brief [[BPR-2227]], RFC-BPR-0129 (AC14). What Enhance on a comment
		/// being written offers: the shipped prompt, then each of the
		/// person's own with Rewrite text.
		void set_enhance_prompts(enhance_prompts aPrompts);
		/// \brief [[BPR-2051]]. The answer to one Enhance press, to the field
		/// that asked; false when none still does.
		auto present_enhancement(const enhance_outcome& aOutcome) -> bool;
		/// \brief The finding queue, placed above the draft the promotion fills.
		///
		/// \details BPR-0513, on the same terms as `side_chat()`. Its
		/// conversion actions are offered as buttons in this drawer, and the
		/// workshop those promotions reach is the one already inside
		/// `review_editor()`, one widget below it.
		[[nodiscard]] auto finding_queue() const noexcept -> finding_queue_view*;
		[[nodiscard]] auto review_submission_editor_view() const noexcept -> review_submission_editor*;
		[[nodiscard]] auto review_editor() const noexcept -> review_draft_editor*;
		/// \brief [[BPR-1083]]. The label tints of the theme on screen. With the
		/// mark style the reviewer chose on Settings › Comments, they reach every
		/// surface in this window that draws a label mark.
		void set_label_tints(const feedback_label_tints& aTints);
		/// \brief Applies the composed source-side chip colours to Go to line.
		void set_go_to_line_colours(const QColor& aLeft, const QColor& aRight, const QColor& aText);
		/// \brief [[BPR-1085]]. The theme's attention amber (`state_attention`),
		/// for Approve's dot while my blocking feedback is open.
		void set_attention_colour(const QColor& aColour);
		/// \brief [[BPR-1331]] v003. The private progress marks' colours in
		/// the theme on screen, for the review bar's button and its menu.
		void set_progress_mark_colours(const progress_mark_colours& aColours);
		/// \brief The colours the progress marks are painted in: the theme's
		/// once the composition supplies them, else the built-in light or dark
		/// variant, whichever the window's palette is.
		[[nodiscard]] auto shown_progress_mark_colours() const -> progress_mark_colours;
		/// \brief The tints and mark style this window draws marks with.
		[[nodiscard]] auto label_marks() const -> feedback_mark_theme;
		/// \brief Opens a retained draft for writing without changing or
		/// publishing it.
		/// \details [[BPR-1212]]. The draft on the selected line opens in the
		/// drawer at its line while the code shows; otherwise, and for the
		/// whole-review summary, the full composer opens in Discuss.
		void open_review_composition(bool aInline = false);
		/// \brief [[BPR-1590]]. Finish your review as a sheet at the review
		/// area's right edge over the current surface (RFC-BPR-0085 D6); the
		/// expanded review page restores to it.
		void open_review_sheet(bool aFocus = true);
		/// \brief [[BPR-1590]]. Closes the sheet; nothing else changes.
		void close_review_sheet();
		/// \brief [[BPR-2175]]. Where the lightbox's dimmed area begins.
		[[nodiscard]] auto review_sheet_top() const -> int;
		/// \brief [[BPR-1590]]. The sheet's Expand: the same review as the
		/// focused page in Discuss, its text, caret and scroll kept.
		void               expand_review_sheet();
		[[nodiscard]] auto review_sheet() const noexcept -> compose_review_sheet*;
		/// \brief [[BPR-1590]]. Whether the sheet is open over the surface.
		[[nodiscard]] auto review_sheet_open() const noexcept -> bool;
		/// \brief [[BPR-1212]]. Opens the draft on the selected line in
		/// Discuss's full composer (Maximize, ⌘⇧↩): a workshop proposal's
		/// before and after needs its room.
		void open_draft_in_discuss();
		/// \brief Returns to the invoking surface and focus without submitting.
		/// \details [[BPR-1212]]. A draft maximized from the drawer goes back
		/// to the drawer, writing, with its text and caret.
		/// \details [[BPR-1590]]. The expanded review page restores to its
		/// sheet unless `aRestoreSheet` is false (a submitted or discarded
		/// review, which closes both).
		void close_review_composition(bool aRestoreSheet = true);
		/// \brief [[BPR-1212]]. Starts a new comment on the selected line (or
		/// a suggested change on it) as a draft in the drawer.
		/// \returns Whether the draft opened, in the drawer or in Discuss.
		auto begin_new_comment(bool aSuggestion = false) -> bool;
		/// \brief [[BPR-1477]]. Opens the editor's new comment at its line in
		/// the drawer again, as choosing its card does, locked or not: a
		/// comment whose publication answer was lost shows its Retry there.
		/// \details Only while Review shows the code with the Comments drawer
		/// open; nothing else is opened, expanded or changed.
		/// \returns Whether the draft is being written in the drawer.
		auto reopen_draft_in_drawer() -> bool;
		/// \brief [[BPR-1212]]. Add comment (or Suggest change) on the selected
		/// lines: Return and Shift+Return in a focused code pane, the code's
		/// right-click items and the gutter's "+".
		/// \details The core decides the selection (`decide_comment_range`);
		/// a refusal opens nothing and the status line gives its reason.
		/// Otherwise the range's last line is selected, the draft there takes
		/// the range's first line in one edit, and `begin_new_comment` opens
		/// it in the drawer. Return always takes the selection, so one line
		/// narrows a range draft ending on it (coordinator, 2026-10-07).
		/// \returns Whether a draft opened or is opening once its line's draft
		/// arrives.
		auto comment_on_selected_lines(bool aSuggestion = false) -> bool;
		/// \brief [[BPR-1212]]. The code's Add comment and Suggest change, as
		/// the right-click menu offers them.
		[[nodiscard]] auto add_comment_action() const noexcept -> QAction*;
		/// \brief RFC-BPR-0127 ([[BPR-2158]]). N: a Local comment on the
		/// selected lines, the composer in Comments opened on Local.
		[[nodiscard]] auto local_comment_action() const noexcept -> QAction*;
		/// \brief RFC-BPR-0127. The composer in Comments is on Local.
		[[nodiscard]] auto composing_local() const noexcept -> bool;
		[[nodiscard]] auto suggest_change_action() const noexcept -> QAction*;
		/// \brief [[BPR-1212]]. The menu a right-click on the code opens at a
		/// point of a pane, built as the gesture builds it; the caller owns it.
		[[nodiscard]] auto code_context_menu(QPlainTextEdit* aPane, QPoint aPosition) -> QMenu*;
		[[nodiscard]] auto defect_card() const noexcept -> defect_card_view*;
		[[nodiscard]] auto classify_defect_action() const noexcept -> QAction*;
		[[nodiscard]] auto previous_defect_action() const noexcept -> QAction*;
		[[nodiscard]] auto next_defect_action() const noexcept -> QAction*;
		[[nodiscard]] auto defect_count_label() const noexcept -> QLabel*;
		[[nodiscard]] auto shown_defect_index() const noexcept -> std::optional<std::size_t>;
		[[nodiscard]] auto defect_count() const noexcept -> std::size_t;
		[[nodiscard]] auto queue_landing() const noexcept -> review_landing_model*;
		[[nodiscard]] auto queue_filter_model() const noexcept
			-> review_landing_filter_model*;
		/// \brief [[BPR-0776]]. Home's list: a panel per state in state order, and
		/// Recently viewed last.
		[[nodiscard]] auto home_list() const noexcept -> qt::home_list*;
		/// \brief [[BPR-0783]]. Where this window's Home view leaves for the host,
		/// which validates it and persists it beside the window's layout.
		///
		/// \details Sent whole on every change: Group, State headers, the collapse
		/// of the panels that carry no name, and the window's own Filter once it
		/// owns one. A group panel's collapse is not in it (Decisions (a)).
		void set_home_view_dispatch(std::function<void(application::home_view_state)> aDispatch);
		void set_geometry_dispatch(std::function<void(application::workbench_window_geometry)> aDispatch);
		/// \brief [[BPR-0783]]. The Home view this window shows.
		[[nodiscard]] auto home_view() const noexcept -> const application::home_view_state&;
		/// \brief [[BPR-1580]]. Home's one strip control, shown while Home is and an
		/// account can fill it: View, whose menu holds Group by, Sort by, State
		/// headers, My role, Added by, Quiet items and Reset to defaults.
		[[nodiscard]] auto home_view_button() const noexcept -> QToolButton*;
		[[nodiscard]] auto home_view_menu() const noexcept -> QMenu*;
		/// \brief One of the View menu's submenus.
		[[nodiscard]] auto home_view_submenu(home_view_choice aChoice) const noexcept -> QMenu*;
		/// \brief Restores every View choice to its default.
		[[nodiscard]] auto home_view_reset_action() const noexcept -> QAction*;
		[[nodiscard]] auto home_group_action(application::home_grouping aGrouping) const noexcept -> QAction*;
		[[nodiscard]] auto home_state_headers_action() const noexcept -> QAction*;
		/// \brief The View menu's way to Settings › Home & queue, where the
		/// saved repositories and the observer rules are.
		[[nodiscard]] auto home_filter_settings_action() const noexcept -> QAction*;
		/// \brief [[BPR-0776]]. The current queue row on Home, whichever state holds it.
		[[nodiscard]] auto selected_queue_item() const -> std::optional<core::queue_item>;
		/// \brief [[BPR-0650]]. Home's open bar.
		[[nodiscard]] auto home_open_bar() const noexcept -> QLineEdit*;
		/// \brief [[BPR-0775]]. The bar's own label, "Open", inside its frame.
		[[nodiscard]] auto home_open_label() const noexcept -> QLabel*;
		/// \brief [[BPR-0775]]. The bordered frame that holds the label, the field and its shortcut.
		[[nodiscard]] auto home_open_frame() const noexcept -> QWidget*;
		/// \brief [[BPR-0775]]. Command-L: Home, with the bar focused and its text selected.
		[[nodiscard]] auto home_focus_bar_action() const noexcept -> QAction*;
		/// \brief [[BPR-1865]]. Home's filter, under the bar.
		[[nodiscard]] auto home_filter_box() const noexcept -> home_filter_field*;
		/// \brief [[BPR-1865]]. Command-F on Home: the filter, focused with its text selected.
		[[nodiscard]] auto home_filter_action() const noexcept -> QAction*;
		/// \brief The window's one status line; on Home it is the session line.
		[[nodiscard]] auto status_label() const noexcept -> QLabel*;
		/// \brief [[BPR-0669]]. Opens what the bar names; disabled until it names one.
		[[nodiscard]] auto home_open_action() const noexcept -> QAction*;
		/// \brief [[BPR-0669]]. States a refusal beside the bar rather than doing nothing.
		[[nodiscard]] auto home_open_notice() const noexcept -> QLabel*;
		/// \brief [[BPR-0771]]. Copy details, beside a load refusal under the bar.
		[[nodiscard]] auto home_open_details_button() const noexcept -> QPushButton*;
		/// \brief [[BPR-1200]]. The card under the bar that says a pull request
		/// was refused on this connection and offers what could open it.
		[[nodiscard]] auto home_refusal_card() const noexcept -> home_refusal*;
		/// \brief [[BPR-1357]]. Home's status band under the bar: what the bar
		/// asked for, then Home's general status, at body size behind a mark.
		[[nodiscard]] auto home_status_line() const noexcept -> qt::home_status_line*;
		/// \brief [[BPR-1357]]. Home's general status in the band: a problem the
		/// window has, a connection under way, or what was just done. Hidden
		/// while Home is quiet; the session line stays in the status bar.
		[[nodiscard]] auto home_status_text() const noexcept -> QLabel*;
		/// \brief [[BPR-1381]]. Whether Home's band, docked above the status bar,
		/// is saying the status bar's own message, which the status bar then
		/// does not draw a second time.
		[[nodiscard]] auto home_status_echoes_bar() const -> bool;
		/// \brief [[BPR-1357]]. Cancel and Retry for an opening the band says.
		[[nodiscard]] auto home_open_cancel_button() const noexcept -> QPushButton*;
		[[nodiscard]] auto home_open_retry_button() const noexcept -> QPushButton*;
		/// \brief [[BPR-1357]]. The pull request Home asked to open, as the
		/// application's Home-open host decided it, in the gesture's own turn.
		///
		/// \details The row that asked shows it; the band under the bar shows it
		/// when no shown row does. Cancel and Retry are offered only where the
		/// projection says the core offers them.
		void               present(const application::home_open_projection& aProjection);
		[[nodiscard]] auto home_open() const noexcept -> const std::optional<application::home_open_projection>&;
		void               set_home_open_dispatch(application::home_open_dispatch aDispatch);
		/// \brief [[BPR-1573]]. Close review on Home: the composition releases
		/// this window's review, as the core decides.
		void set_close_review_dispatch(std::function<void()> aDispatch);
		/// \brief [[BPR-1573]]. Close review's gesture, as the button gives it.
		///
		/// \details Only over an open review. Once the review is gone, Home has
		/// nothing to return to: the status bar says what was closed and the bar
		/// takes focus, since the button that had it is gone.
		void close_review();
		/// \brief [[BPR-1816]]. Whether a confirmed review's close and return
		/// Home is still to run: it runs on the next turn of the event loop,
		/// after the workflow that confirmed the review has returned.
		[[nodiscard]] auto finishing_at_home() const noexcept -> bool;
		/// \brief [[BPR-1357]]. The theme's failure ink for Home's marks.
		/// \details [[BPR-1576]]. Every pane's failure in the loading pattern
		/// takes it too.
		void set_home_failure_ink(const QColor& aInk);
		/// \brief [[BPR-1576]]. Whether the theme on screen is a high-contrast
		/// one: waiting panes then drop their veil's wash and draw stronger
		/// placeholders.
		void set_pending_high_contrast(bool aHigh);
		/// \brief [[BPR-1576]]. The loading-state presenters the window lays
		/// over its own panes, for courses: the review's content while it is
		/// refreshed, the Files drawer, conversations, Threads, the
		/// repositories drawer and Home's list. [[BPR-2180]]: conversations
		/// and Threads wait as thread cards, and the status bar's line turns
		/// the pattern's mark while it says a load.
		struct pending_panes
		{
			pending_veil* Content       = nullptr;
			pending_veil* Files         = nullptr;
			pending_veil* Conversations = nullptr;
			pending_veil* Threads       = nullptr;
			pending_veil* Repositories  = nullptr;
			pending_veil* HomeList      = nullptr;
			pending_mark* Status        = nullptr;
		};
		[[nodiscard]] auto pending_veils() const noexcept -> const pending_panes&;
		/// \brief [[BPR-1576]]. Whether waits are drawn turning: only when the
		/// system has been observed not to ask for reduced motion.
		[[nodiscard]] auto pending_full_motion() const noexcept -> bool;
		/// \brief [[BPR-0771]]. Says the composition's review-restoration notice under the bar.
		///
		/// \details The window is the one writer of the notice under the bar: a
		/// setup stage's notice speaks first, then this, then a load refusal. An
		/// empty text withdraws it.
		void present_home_restoration_notice(const QString& aText);
		/// \brief [[BPR-0733]] [[BPR-0776]]. Home's Recently viewed panel, its
		/// list, its Resume and Remove actions and its rows' Open on GitHub button.
		///
		/// \details The panel is shown only while entries were published; an
		/// empty list is no panel at all. Resume is in the row's menu and on
		/// Shift and Return. [[BPR-1843]]: the row button is Open on GitHub, the
		/// queue row's chip, on the hovered row and on the current row while
		/// the list has focus.
		[[nodiscard]] auto home_recent_panel() const noexcept -> home_panel*;
		[[nodiscard]] auto home_recent_list() const noexcept -> QListWidget*;
		[[nodiscard]] auto home_recent_resume_action() const noexcept -> QAction*;
		[[nodiscard]] auto home_recent_remove_action() const noexcept -> QAction*;
		[[nodiscard]] auto home_recent_row_action() const noexcept -> QToolButton*;
		/// \brief Selects and focuses one exact visible local-queue identity.
		///
		/// \details A hidden or absent identity reports a visible local failure and
		/// leaves queue preferences and provider navigation untouched.
		[[nodiscard]] auto select_queue_item(
			const core::pull_request_ref& aRef) -> bool;
		[[nodiscard]] auto queue_role_filter() const noexcept -> QComboBox*;
		[[nodiscard]] auto queue_observer_filter() const noexcept -> QComboBox*;
		[[nodiscard]] auto queue_bucket_filter() const noexcept -> QComboBox*;
		[[nodiscard]] auto queue_repository_filter() const noexcept -> QComboBox*;
		[[nodiscard]] auto queue_quiet_filter() const noexcept -> QComboBox*;
		[[nodiscard]] auto queue_sort_selector() const noexcept -> QComboBox*;
		void               set_storage_location(const QString& aPath);
		void               set_profile_label(const QString& aLabel);
		/// \brief [[BPR-1602]]. Where a confirmed Troubleshooting reset goes.
		void set_saved_update_drafts_dispatch(std::function<void()> aOpen);
		void present_saved_update_draft_count(std::size_t aCount);
		void set_profile_data_reset_dispatch(profile_reset_panel::dispatch aDispatch);
		/// \brief [[BPR-1602]]. Says on the status bar what a reset did, once
		/// the profile has reopened.
		void present_profile_data_reset(const core::profile_data_reset_outcome& aOutcome, const QString& aCopyFolder);
		/// \brief [[BPR-1602]]. Says on the Troubleshooting group why a reset
		/// could not start; the profile stays open.
		void               refuse_profile_data_reset(const QString& aReason);
		[[nodiscard]] auto profile_reset_panel_widget() const noexcept -> profile_reset_panel*;
		void               set_notification_preview_dispatch(std::function<bool(const core::pull_request_ref&)> aDispatch);
		/// \brief [[BPR-1850]]. Where Settings › Notifications' activity switch
		/// goes; without one the switch is disabled.
		void set_activity_notifications_dispatch(std::function<void(bool)> aDispatch);
		/// \brief [[BPR-1850]]. Shows the activity setting and what it is doing.
		void               present_activity_notifications(bool aEnabled, const QString& aStatus);
		[[nodiscard]] auto activity_notifications_switch() const noexcept -> QCheckBox*;
		[[nodiscard]] auto activity_notifications_status() const noexcept -> QLabel*;
		/// \brief [[BPR-1850]]. The ⓘ that holds the full explanation.
		[[nodiscard]] auto activity_notifications_info() const noexcept -> QToolButton*;
		/// \brief [[BPR-1850]]. The pull request this window shows while it is
		/// the active window; none otherwise.
		[[nodiscard]] auto focused_pull_request() const -> std::optional<core::pull_request_ref>;
		/// \brief [[BPR-1850]]. Brings the window forward on \p aRef: shown
		/// already, it stays; otherwise it is opened on Overview. Never on
		/// GitHub. None only brings the window forward on what it shows.
		auto open_notified_pull_request(const std::optional<core::pull_request_ref>& aRef) -> bool;
		/// \brief [[BPR-1867]]. The pull request this window shows under its
		/// account session, in front or not; none for Home or a public preview.
		[[nodiscard]] auto shown_pull_request() const -> std::optional<core::pull_request_ref>;
		/// \brief [[BPR-1867]]. Whether the reviewer is writing: the keyboard
		/// focus is in one of this window's multi-line editors (not a browser).
		[[nodiscard]] auto composing() const -> bool;
		/// \brief [[BPR-1867]]. Called when the window comes back in front on a
		/// pull request it shows under its account session, with the refresh
		/// clock's reading; the composition decides whether it is read again.
		void               set_pull_request_return_dispatch(std::function<void(std::int64_t)> aDispatch);
		[[nodiscard]] auto queue_rule_kind_selector() const noexcept -> QComboBox*;
		[[nodiscard]] auto queue_rule_pattern_editor() const noexcept -> QLineEdit*;
		[[nodiscard]] auto queue_rule_exclusion() const noexcept -> QCheckBox*;
		[[nodiscard]] auto add_queue_rule_action() const noexcept -> QAction*;
		[[nodiscard]] auto remove_queue_rule_action() const noexcept -> QAction*;
		[[nodiscard]] auto queue_status_label() const noexcept -> QLabel*;

		[[nodiscard]] auto session_panel() const noexcept -> github_session_panel*;
		/// \brief The device sign-in panel, mounted beside the token prompt.
		///
		/// \details [[BPR-0526]]. Sign-in has two ways in and they belong in
		/// one place: this sits directly under the session panel's host picker
		/// and Connect control, in the review header column, and is bound to
		/// whichever profile that picker currently names. The composition
		/// publishes device presentations straight to it and reads its gestures
		/// through `set_device_authorization_dispatch`.
		[[nodiscard]] auto device_authorization() const noexcept
			-> device_authorization_panel*;
		[[nodiscard]] auto pull_request_panel() const noexcept
			-> github_pull_request_panel*;
		[[nodiscard]] auto github_connect_action() const noexcept -> QAction*;
		[[nodiscard]] auto github_open_action() const noexcept -> QAction*;
		[[nodiscard]] auto github_refresh_action() const noexcept -> QAction*;
		/// \brief [[BPR-0990]]. Home's refresh glyph: the profile's discovery.
		[[nodiscard]] auto queue_refresh_action() const noexcept -> QAction*;
		/// \brief [[BPR-1575]]. Runs `aDispatch`, a read of the open pull
		/// request the application makes by itself (after publishing, after
		/// resolving a thread), so the read it starts is presented as automatic
		/// rather than as the reviewer's Refresh. [[BPR-2315]]: `aCause` says
		/// what asked for it, for the read's diagnostic line, and such a read
		/// stays quiet while it runs (`core::refresh_quiet`).
		void run_automatic_refresh(core::refresh_cause aCause, const std::function<void()>& aDispatch);
		/// \brief [[BPR-2315]]. What asked for the read being started now: the
		/// cause `run_automatic_refresh` runs under, or none for a read the
		/// reviewer started.
		[[nodiscard]] auto automatic_refresh_cause() const noexcept -> std::optional<core::refresh_cause>;
		/// \brief [[BPR-1575]]. The open pull request's refresh, as presented.
		[[nodiscard]] auto pull_request_refresh() const noexcept -> const core::refresh_state&;
		/// \brief [[BPR-2316]]. GitHub said nothing changed since the shown
		/// update: its age starts again (`core::confirm_refresh`), so the next
		/// return is five minutes on. Nothing is veiled, noted or announced.
		void confirm_pull_request_current();
		/// \brief [[BPR-1575]]. Home's discovery refresh, as presented.
		[[nodiscard]] auto home_refresh() const noexcept -> const core::refresh_state&;
		/// \brief [[BPR-1575]]. The note under the refresh button.
		[[nodiscard]] auto refresh_note_widget() const noexcept -> refresh_note*;
		/// \brief [[BPR-1575]]. The status bar's freshness: "Updated 2 min ago".
		[[nodiscard]] auto refresh_freshness_label() const noexcept -> QLabel*;
		/// \brief [[BPR-1575]]. The freshness words for the surface shown, at
		/// the window clock's reading now.
		[[nodiscard]] auto refresh_freshness_text() const -> QString;
		/// \brief [[BPR-0990]]. The one sentence Home says about discovery.
		[[nodiscard]] auto home_discovery_status() const noexcept -> QLabel*;
		/// \brief [[BPR-0990]]. The Pull Request menu and its two local gestures.
		[[nodiscard]] auto pull_request_menu() const noexcept -> QMenu*;
		[[nodiscard]] auto follow_pull_request_action() const noexcept -> QAction*;
		/// \brief RFC-BPR-0138 ([[BPR-2553]]). Beside Follow: Babysit, or Stop Babysitting.
		[[nodiscard]] auto babysit_pull_request_action() const noexcept -> QAction*;
		[[nodiscard]] auto save_pull_request_repository_action() const noexcept -> QAction*;
		[[nodiscard]] auto show_review_threads_action() const noexcept -> QAction*;

		/// \brief RFC-BPR-0002's session wording, which the shell now presents.
		///
		/// \details Named apart from `status_text()`, which is the workbench's
		/// own status and a different string in a different type. Two windows
		/// each having a `status_text` was survivable; one window with two is
		/// not, and silently returning the wrong one would be worse than the
		/// longer name.
		[[nodiscard]] auto github_status_text() const -> std::string;
		[[nodiscard]] auto github_diagnostic_text() const -> std::string;
		[[nodiscard]] auto active_host_text() const -> std::string;
		[[nodiscard]] auto active_account_text() const -> std::string;

		/// \brief The composed conversation's view and model.
		[[nodiscard]] auto conversation_view() const noexcept -> QTreeView*;
		[[nodiscard]] auto conversation_model() const noexcept
			-> github_conversation_model*;
		/// \brief [[BPR-0771]], [[BPR-0772]]. Accounts & hosts' cards, one per
		/// configured server (hostname), in the order their hosts were first
		/// configured.
		[[nodiscard]] auto server_cards() const -> std::vector<server_card*>;
		/// \brief The card of the server one host profile is a way in to; null
		/// when the profile is not configured.
		[[nodiscard]] auto server_card_for(core::host_profile_id aProfile) const
			-> server_card*;
		/// \brief The public-preview hourly-limit ring, on the card of the host
		/// being read.
		[[nodiscard]] auto usage_indicator() const noexcept -> usage_ring*;
		[[nodiscard]] auto public_preview_signed_out() const noexcept -> bool;
		/// \brief The refusal wording currently shown, empty when none is.
		[[nodiscard]] auto public_preview_refusal_text() const -> QString;

		/// \brief The appearance surface, composed beside the review it governs.
		/// \brief Shows the Settings window on a page; a no-op before composition.
		/// \brief Lets the profile owner route every Settings gesture to its single shell.
		void set_insights_presenter(std::function<void()> aPresenter);
		void set_settings_presenter(std::function<void(std::optional<settings_page>)> aPresenter);
		/// \brief Routes direct Help exports to the profile-owned maintenance host.
		void set_diagnostic_exporter(std::function<void(core::diagnostic_export_policy)> aExporter);
		/// \brief Mounts this live window's pages into a profile-owned shell.
		/// \details The shell must outlive this mount; unmount its previous session first.
		/// Destruction restores pages before destroying their callback-owning workbench.
		void mount_settings(settings_window& aSettings);
		void unmount_settings();

		/// \brief Opens Settings on a page, or with none on the page it last
		/// showed ([[BPR-2514]]; `settings_window::present_last_shown`).
		void open_settings(std::optional<settings_page> aPage);
		/// \brief Opens the account setup for a host (empty: from its first step).
		void open_sign_in(std::string aHostname = { }, bool aCliOnly = false);
		void connect_github_profile(core::host_profile_id aProfile);
		/// \brief [[BPR-2502]]. What the core decided Home says about the
		/// window's account: signed out, connecting, signed in, or chosen but
		/// unreachable, with the cause.
		[[nodiscard]] auto home_account() const -> core::home_account_decision;
		/// \brief [[BPR-2502]]. Connects the unreachable account again, as Try
		/// again and Home's own recheck do. Does nothing while it is not.
		void retry_unreachable_account();
		/// \brief [[BPR-2502]]. Home's own recheck of an account the network
		/// could not reach; inactive otherwise.
		[[nodiscard]] auto account_recheck_timer() const noexcept -> QTimer*;
		[[nodiscard]] auto settings() const noexcept -> settings_window*;
		[[nodiscard]] auto settings_action() const noexcept -> QAction*;
		/// \brief [[BPR-1567]]. Help → Keyboard Shortcuts, on Command-/ (Ctrl+/).
		[[nodiscard]] auto keyboard_shortcuts_action() const noexcept -> QAction*;
		/// \brief [[BPR-1567]]. Opens the window's Keyboard Shortcuts, or raises it.
		void show_keyboard_shortcuts();
		/// \brief [[BPR-1567]]. The window's Keyboard Shortcuts, once opened.
		[[nodiscard]] auto keyboard_shortcuts() const noexcept -> keyboard_shortcuts_window*;
		[[nodiscard]] auto appearance_settings() const noexcept
			-> appearance_settings_panel*;
		[[nodiscard]] auto files_drawer_toggle_action() const noexcept -> QAction*;
		/// \brief [[BPR-0651]]. The repositories drawer, left of the files.
		[[nodiscard]] auto repositories_drawer() const noexcept -> workbench_drawer_panel*;
		[[nodiscard]] auto repositories_drawer_toggle_action() const noexcept -> QAction*;
		[[nodiscard]] auto repositories_tree() const noexcept -> repositories_tree_view*;
		/// \brief [[BPR-0981]]. The repositories drawer's filter and its empty state.
		[[nodiscard]] auto repositories_filter() const noexcept -> QLineEdit*;
		[[nodiscard]] auto repositories_filter_notice() const noexcept -> filter_empty_notice*;
		/// \brief [[BPR-0652]]. The observer-rule editor, on Home & queue.
		[[nodiscard]] auto rules_editor() const noexcept -> QWidget*;
		[[nodiscard]] auto conversations_drawer_toggle_action() const noexcept
			-> QAction*;
		/// \brief Shows or hides secondary review metadata around the comparison.
		///
		/// \details The action stays visible while the metadata is hidden, so a
		/// focused reviewer can return the vertical space to the code panes without
		/// losing access to session, queue, pull-request, epoch, appearance, or
		/// selected-change details.
		[[nodiscard]] auto review_details_toggle_action() const noexcept -> QAction*;

		/// \brief Presents the composed independent left and right epoch selectors.
		///
		/// \details RFC-BPR-0003 stays the sole owner of review-history identity,
		/// legality, and wording. The window composes its control unchanged above
		/// the panes, so the exact copyable OIDs, the arbitrary retained-epoch
		/// selection, and the review-history state text keep one owner and the
		/// shell adds no second epoch authority.
		[[nodiscard]] auto epoch_selectors() const noexcept
			-> epoch_comparison_control*;

		/// \brief Reports the window's declared deterministic focus order.
		///
		/// \details The order is rebuilt from live widget identities and declares
		/// the shell-owned structural sequence: the compact icon row, the file
		/// drawer, the two
		/// epoch selectors with their exact OIDs, the composed comparison
		/// surface, the conversation drawer, and the status line. The composed
		/// surface contributes one stop, because ordering inside it stays
		/// RFC-BPR-0004's decision and the shell must not restate it. Evidence for
		/// the currently available chain filters this declaration by visibility,
		/// enabled state, and `Qt::TabFocus` rather than creating another order.
		[[nodiscard]] auto focus_order() const -> QList<QWidget*>;

		/// \brief Presents the composed RFC-BPR-0004 comparison surface.
		///
		/// \details RFC-BPR-0004 stays the sole owner of semantic diff, mapping,
		/// grouping, and linked-scroll behaviour. The window owns placement only,
		/// so the composed surface keeps its one shared vertical scrollbar, its one
		/// link map, and its natural-layout documents. The window adds no second
		/// mapping, no presentation-side regrouping, no follower-scroll coupling,
		/// and no synthetic alignment rows.
		[[nodiscard]] auto comparison_surface() const noexcept -> diff_workbench*;
		/// \brief Binds GitHub current-line placement to the selected endpoints.
		void set_conversation_endpoint_placement(
			bool aLeftHasCurrentDiffRevision,
			bool aRightHasCurrentDiffRevision);
		/// \brief [[BPR-1212]]. Whether the left side is numbered as GitHub's
		/// base, so a base line takes threads and new comments.
		[[nodiscard]] auto left_conversation_endpoint_current() const noexcept -> bool;
		/// \brief Returns the composed full-width line-over-line detail pane.
		///
		/// \details This forwards to RFC-BPR-0004's comparison surface, which
		/// owns the pane and resolves its rows from the one canonical semantic
		/// mapping. The window adds no second detail authority.
		[[nodiscard]] auto detail_pane() const noexcept -> QPlainTextEdit*;

		[[nodiscard]] auto status_text() const -> QString;
		[[nodiscard]] auto statistics() const noexcept
			-> workbench_window_statistics;

		/// \brief Binds explicit reader gestures to current-context application policy.
		void set_markdown_link_dispatch(std::function<core::markdown_link_result(const core::markdown_link_intent&)> aDispatch);
		/// \brief Binds the effect-free admission that names a body gesture's full address.
		/// \details An activated body or check link first asks this for the exact
		/// address, shows it in an Open or Cancel question, and only on Open sends
		/// the gesture to `set_markdown_link_dispatch`, which admits it again before
		/// anything opens. Without it a link answers unavailable and opens nothing.
		void set_markdown_link_address_dispatch(std::function<std::expected<std::string, core::markdown_link_result>(const core::markdown_link_intent&)> aDispatch);
		/// \brief Asked first when a body link is clicked: true when the
		/// composition showed it in the window (a published tour, a place in
		/// this pull request), so no link question is asked and nothing opens
		/// in the browser; false keeps the question.
		void set_markdown_in_app_link_dispatch(std::function<bool(const core::markdown_link_intent&)> aDispatch);
		/// \brief The open link question, while one is shown.
		[[nodiscard]] auto external_link_confirmation() const noexcept -> QDialog*;
		/// \brief RFC-BPR-0084. Sends a rendered body's image references, with this
		/// window's accepted Markdown context, to the application.
		void set_markdown_image_dispatch(std::function<void(const core::markdown_image_intent&)> aDispatch);
		/// \brief [[BPR-1807]]. Sends the people's pictures this window's faces ask
		/// for, as logins and device sizes, to the application.
		void set_identity_avatar_dispatch(std::function<void(std::vector<core::identity_avatar_intent>)> aDispatch);
		/// \brief [[BPR-1807]]. Applies the profile's accepted avatar style.
		void adopt_avatar_style(core::identity_avatar_style aStyle);
		/// \brief [[BPR-1807]]. The pictures every face in this window is drawn from.
		[[nodiscard]] auto identity_avatar_pictures() const noexcept -> qt::identity_avatar_pictures*;
		/// \brief [[BPR-1562]]. Sends the fenced code of the description and
		/// the open thread's posts to the application's classification host.
		void set_markdown_code_dispatch(std::function<void(std::vector<application::markdown_code_syntax_request>)> aDispatch);
		/// \brief Colours every reader of this window that shows the answer's code.
		void apply_markdown_code_syntax(const application::markdown_code_syntax_publication& aSpans);
		/// \brief [[BPR-1802]]. Sends the standing blob permalinks of the
		/// description and the open thread's posts to the application's
		/// snippet host.
		void set_markdown_permalink_dispatch(std::function<void(std::vector<application::markdown_blob_snippet_request>)> aDispatch);
		/// \brief [[BPR-1996]]. The permalinks a tour stop's references are
		/// shown as (snippets), made by the host at the tour's pinned head.
		void set_tour_permalink_source(tour_permalink_source aSource) { TourPermalinkSource = std::move(aSource); }
		/// \brief Shows the answer's lines in every reader that holds the permalink.
		void apply_markdown_permalink_snippet(const application::markdown_blob_snippet_publication& aSnippet);
		/// \brief Asks every reader again for the permalinks it does not show
		/// yet, after the review's objects changed.
		void request_markdown_permalinks();
		/// \brief [[BPR-1338]]. Binds Open on GitHub to the host, which admits the
		/// named pull request and builds its address.
		void set_pull_request_page_dispatch(std::function<core::markdown_link_result(const application::pull_request_page_intent&)> aDispatch);
		/// \brief [[BPR-1566]]. Binds About Conventional Comments, in Settings
		/// and in every label menu of this window, to the application, which
		/// admits the named page and opens it. Unset, neither is offered.
		void set_reference_page_dispatch(std::function<core::markdown_link_result(core::reference_page)> aDispatch);
		/// \brief [[BPR-1342]]. Binds Open Review in New Window to the host, which
		/// admits the named row and asks the profile for a new window that opens
		/// it. True when the new window was asked for.
		void set_review_window_dispatch(std::function<bool(const application::review_window_intent&)> aDispatch);

	protected:
		void changeEvent(QEvent* aEvent) override;
		void resizeEvent(QResizeEvent* aEvent) override;
		void moveEvent(QMoveEvent* aEvent) override;
		void showEvent(QShowEvent* aEvent) override;
		/// \brief [[BPR-0733]]. Reads Return on Home's recently viewed list.
		///
		/// \details Return opens the current row and Shift+Return resumes its
		/// saved reading. Both are read here rather than left to the view,
		/// which activates a row on Return on some platforms and treats the
		/// key as an editing gesture on others.
		[[nodiscard]] auto eventFilter(QObject* aWatched, QEvent* aEvent) -> bool override;

	private:
		void                                                        restore_geometry(const application::workbench_window_geometry& aGeometry);
		void                                                        dispatch_geometry();
		std::function<void(application::workbench_window_geometry)> GeometryDispatch;
		bool                                                        GeometryReady    = false;
		bool                                                        ApplyingGeometry = false;
		QString                                                     ProfileLabel     = QStringLiteral("Default");
		/// [[BPR-1864]]. How many profiles exist, from the profile projection.
		std::size_t ProfileCount = 0U;
		/// \brief Binds one primary action to its presentation wording.
		///
		/// \details `Name` is retained action wording for native menus and platform
		/// affordances; the persistent toolbar presenter is always icon-only.
		/// `Accessible` stays unique inside the assembled window.
		struct navigation_entry
		{
			QAction* Action = nullptr;
			QString  Name;
			QString  Accessible;
			QString  Purpose;
		};

		/// \brief Binds one drawer to its toggle action and presentation wording.
		///
		/// \details `Accessible` names the toggle rather than the drawer, because
		/// the composed drawer panel and its list view already answer to the
		/// drawer's own name.
		struct drawer_entry
		{
			workbench_drawer_panel* Panel  = nullptr;
			QAction*                Toggle = nullptr;
			QString                 Name;
			QString                 Accessible;
			QString                 Collapse;
			QString                 Expand;
		};

		void build_primary_toolbar();
#if defined(_WIN32)
		/// \brief Opens the strip's application menu under its control.
		///
		/// \details [[BPR-1028]]. The one way that menu opens. It is a heap child
		/// of the window that deletes itself when it closes, shown with
		/// `popup()`: nothing waits for it, so a Quit or close that destroys the
		/// window while it is open takes the menu with it and leaves no frame of
		/// the window's on the stack. [[BPR-1022]]'s keyboard path opens it here
		/// too and is handed the menu to highlight its first entry.
		auto open_strip_menu() -> QMenu*;
		/// \brief Reads the platform's menu keys from the window's own input.
		///
		/// \details [[BPR-1022]]. Alt pressed and released alone, or F10, opens
		/// the strip's application menu with its first menu highlighted, as the
		/// hidden menu bar would have. Measured on the Windows station, Qt's
		/// key mapper consumes both keys, so the platform never enters its own
		/// menu mode and Qt's hidden bar does nothing: the gesture is read here,
		/// from the key and mouse events the window receives before any of its
		/// widgets. Any other key, a shortcut, a mouse button, a wheel turn or a
		/// change of focus between Alt's press and release makes Alt a modifier,
		/// and a modifier opens nothing. Returns whether the event was taken.
		[[nodiscard]] auto read_strip_menu_key(const QEvent& aEvent) -> bool;
		/// \brief Opens the strip's application menu with its first menu highlighted.
		void open_strip_menu_from_keyboard();
#endif
		/// [[BPR-0981]]. Shows each drawer's empty state when its filter
		/// leaves nothing, and hides it otherwise.
		void refresh_filter_notices();
		void build_central_surface();
		void build_github_header();
		void apply_github_transition(
			const application::github_transition_projection& aTransition);
		void apply_github_pull_request(
			const application::github_pull_request_projection& aPullRequest, bool aPreserveWindowNavigation);
		void apply_github_content_command(
			const core::github_command_projection& aCommand);
		void apply_github_host_diagnostic(
			const application::github_host_diagnostic_projection& aDiagnostic);
		void clear_github_pull_request();
		void update_github_presentation_state();
		void update_review_readiness();
		/// [[BPR-1576]]. Builds the window's own pane veils once the panes exist.
		void build_pending_veils();
		/// [[BPR-1575]]. Follows the open pull request's refresh from the read
		/// the core named in a transition; the outcome is settled once the
		/// whole update is applied.
		void observe_refresh_read(const core::pull_request_read_delta& aRead);
		/// [[BPR-1575]]. Settles a refresh that ended in this update.
		void settle_pull_request_refresh(const application::github_presentation_update& aUpdate);
		/// [[BPR-1575]]. Follows Home's discovery from one queue projection to the next.
		void observe_home_refresh(const application::queue_discovery_status& aBefore, const application::queue_landing_projection& aAfter);
		/// [[BPR-1575]]. Applies one event to a refresh and presents and
		/// announces what it changed.
		void apply_refresh_event(bool aHome, const core::refresh_event& aEvent);
		/// [[BPR-1575]]. The buttons, the note and the freshness, from both refreshes.
		void present_refresh();
		/// [[BPR-1600]]. Puts the Refresh key on Home's refresh while Home
		/// shows and on the pull request's otherwise.
		void               apply_refresh_key(bool aHome);
		[[nodiscard]] auto refresh_clock() const -> std::int64_t;
		[[nodiscard]] auto refresh_result_text(bool aHome, const core::refresh_state& aState) const -> QString;
		/// [[BPR-1576]]. Puts each window pane's veil in the look its facts give.
		void update_pending_panes();
		/// [[BPR-1576]]. Motion, contrast and failure ink to every veil.
		void apply_pending_appearance();
		/// [[BPR-1576]]. The read's current step in words: "the changed files,
		/// page 3"; empty with no read under way.
		[[nodiscard]] auto read_stage_words() const -> QString;
		/// \brief Disables what the signed-out mode cannot do, with wording.
		void apply_public_preview_availability();
		/// \brief Presents the observed inline conversation, or says it was not.
		void apply_public_preview_conversation();
		void update_window_title();
		void announce_github_presentation_update();
		void dispatch_navigation(std::size_t aIndex);
		/// \brief Owner amendment, 2026-12-09. Next or Previous file while
		/// Discuss shows: the shown layout's next file; Review's file stays.
		void step_discuss_file(bool aForward);
		/// \brief Offers Expand all and Collapse all as the tree's threads stand.
		void update_discuss_expansion();
		/// \brief The files Discuss steps through and where it stands, for
		/// File N of M while Discuss shows.
		[[nodiscard]] auto discuss_file_position() const -> std::pair<std::optional<std::size_t>, std::size_t>;
		/// \brief [[BPR-1532]]. Binds First and Last change's keys unless the
		/// focused widget takes typed text or binds the same key itself.
		void update_change_end_keys();
		/// \brief [[BPR-1532]]. Enables and describes First and Last change
		/// from the core's projection.
		void describe_change_ends();
		void dispatch_drawer_toggle(std::size_t aIndex);
		void observe_drawer_width(
			core::workbench_drawer aDrawer,
			std::uint32_t          aWidth);
		void apply_drawer_layout();
		void apply_drawer_widths();
		void observe_handle_drag();
		void configure_tool_buttons();
		void refresh_toolbar_icons();
		/// \brief Presents the Home button for where the window is: Home,
		/// checked on Home, or the return to the review open behind Home.
		void present_home_action(bool aHome);
		/// \brief A local draft's slots, review bar and centre, after any change.
		void apply_local_draft_surface();
		/// \brief Places the draft's parts in the window's slots, once.
		void build_local_draft_slots();
		/// \brief [[BPR-2196]]. Author's drawer header, Workflow page and worktree ask, once.
		void build_author_slots();
		/// \brief [[BPR-2196]]. Shows or removes Author in the switcher, as the core decides.
		void apply_author_offer();
		/// \brief [[BPR-2652]]. Whether Discuss is offered where the window
		/// stands, as the core decides from the draft shown and the pull
		/// request whose conversation the window read.
		[[nodiscard]] auto discuss_refusal() const -> core::discuss_refusal;
		/// \brief [[BPR-2652]]. Offers Discuss in the switcher, or disables
		/// its segment and key and says why; leaves a Discuss no longer offered.
		void apply_discuss_offer();
		/// \brief [[BPR-2684]]. How the title row names what the window
		/// shows, as the core decides: a pull request on GitHub is never a
		/// local draft, whatever worktree shows over it.
		[[nodiscard]] auto title_identity() const -> core::title_identity;
		/// \brief [[BPR-2684]]. The title row names the worktree's pull
		/// request by the window's own read of it (`title_identity().Read`).
		[[nodiscard]] auto titled_as_pull_request() const -> bool;
		/// \brief [[BPR-2684]]. Whether per-file review progress is kept
		/// where the window stands, as the core decides.
		[[nodiscard]] auto progress_refusal() const -> core::progress_refusal;
		/// \brief [[BPR-2684]]. The pull request's file at the path in front
		/// in its author's worktree; none when it lists no such path.
		[[nodiscard]] auto worktree_progress_file() const -> std::optional<core::workbench_file_id>;
		/// \brief [[BPR-2684]]. Where the bar's Seen, Read and Accept stand
		/// for the file in front, as the core decides.
		[[nodiscard]] auto file_progress() const -> core::file_progress;
		/// \brief [[BPR-2684]]. Shows or hides the bar's track, gives its
		/// steps the receipt of the file in front or none, and asks the host
		/// for a worktree file's receipt once per file.
		void settle_file_progress();
		/// \brief [[BPR-2684]]. Overview and Files for the draft shown: the
		/// draft's own files, wearing the pull request's marks by path while
		/// progress is kept.
		void present_local_overview();
		/// \brief [[BPR-2684]]. What follows the pull request the window has
		/// read while a draft shows: its name in the title row, its files'
		/// marks and the bar's track. Called when that read arrives or goes.
		void apply_worktree_standing();
		/// \brief [[BPR-2196]]. Author's left drawer, drawer tabs and bar, or the other modes'.
		void apply_author_surface();
		/// \brief [[BPR-2196]]. The case's handoff and checklist, from the core, to the parts.
		void               present_author_mode();
		void               enter_author_mode();
		void               remember_author_mode();
		void               show_author_tab(int aIndex);
		void               note_mode_left_in(review_modality aModality);
		[[nodiscard]] auto author_key() const -> QString;
		[[nodiscard]] auto local_opening_modality() -> review_modality;
		void               open_local_draft_mode();
		void               pick_author_file();
		/// \brief Owner, Home 1 accept with a note (2026-11-13): one row is
		/// selected across Home's lists, and Escape in a list clears it.
		void build_home_selection();
		/// \brief Clears every Home list's selection but `aKept`'s.
		void clear_home_selection(const QAbstractItemView* aKept);
		/// \brief Stage Change or Unstage Change for the change on a line, in Local Changes' uncommitted comparison.
		void add_local_change_items(QMenu& aMenu, core::diff_side aSide, std::uint32_t aLine);
		/// \brief The status bar's line for a local draft.
		[[nodiscard]] auto local_draft_status() const -> QString;
		/// \brief Steps the Files tree to the previous or next draft file.
		void step_local_file(bool aNext);
		/// \brief Shows the comparison of the source the open tab names.
		void apply_local_comparison();
		/// \brief [[BPR-2642]]. A local draft's file has a document tab.
		///
		/// \details The owner, 2026-12-15: "then I have a file open without
		/// a document tab." A draft's file is presented by the draft's own
		/// host and never reached the tab host, so the strip had no tab for
		/// it and a report had nothing to stand beside. The core holds the
		/// tab (`core::show_local_file_tab_intent`); these perform it.
		/// `show_local_code` is a person's gesture for \p aPath: its tab
		/// comes in front once the draft shows it, and a tab the author
		/// closed opens again. `sync_local_file_tab` names the tab after the
		/// file the draft shows, behind whatever is in front.
		/// `settle_local_file_tab` reads what the host published: a tab the
		/// author closed leaves the comparison with no file open.
		void               show_local_code(const std::string& aPath);
		void               sync_local_file_tab();
		void               settle_local_file_tab();
		[[nodiscard]] auto local_file_path() const -> std::string;
		[[nodiscard]] auto local_file_tab() const -> const application::document_tab_entry*;
		/// The path asked of the tab host and not yet published; the path a
		/// person asked for and the draft does not show yet; the path whose
		/// tab the author closed; and the stray tab told to close.
		std::optional<std::string>           LocalTabAsked;
		std::optional<std::string>           LocalFrontWanted;
		std::string                          LocalTabClosedFor;
		std::optional<core::document_tab_id> LocalTabClosing;
		bool                                 LocalTabSeen = false;
		/// \brief [[BPR-2642]]. What stands in the document column: a
		/// document whose tab is in front, else Author's Edit view, else the
		/// comparison. One place, so the three never disagree.
		void               place_document_column();
		[[nodiscard]] auto local_edit_shown() const -> bool;
		/// \brief [[BPR-2672]]. Author's Edit view stands in the document
		/// column: Edit is picked and no report or tour is in front of it.
		[[nodiscard]] auto edit_view_in_front() const -> bool;
		/// \brief The mode a local draft's code is read in when a person
		/// asks for it now (`core::local_code_mode`).
		[[nodiscard]] auto local_code_modality() const -> review_modality;
		/// \brief The mode code is read in when a command asks for it: a
		/// local draft's by `local_code_modality`, a pull request's in Review.
		[[nodiscard]] auto code_modality() const -> review_modality;
		/// \brief Whether the comparison's panes are what the centre shows:
		/// Review, or Author on a local draft with no document or Edit view
		/// over them. The pane's Find and Go to line read this.
		[[nodiscard]] auto reading_code() const -> bool;
		/// [[BPR-2642]]. The left drawer's tabs as the core last decided
		/// them: the mode's own tab comes in front when they change.
		std::optional<core::left_drawer_tabs> LeftTabsApplied;
		/// \brief [[BPR-1331]] v003. Paints the review bar's progress button
		/// with the selected file's mark and each of its menu's actions with
		/// the mark it names, all from one painter in the theme's colours.
		void refresh_progress_icons();
		void update_strip_positions();
		void update_idle_direction();
		void update_strip_identity();
		void update_account_action();
		void apply_strip_width();
		/// \brief [[BPR-1129]]. What yields on the review bar as it narrows:
		/// Compose review's words to "Approve…" ([[BPR-1700]]), the
		/// comparison's dates, the positions' words and numbers, the steps'
		/// names, and last "Approve…". Nothing folds away.
		void apply_review_bar_width();
		/// \brief [[BPR-1129]]. Marks Compose review while a review draft is kept.
		void update_compose_mark();
		/// \brief [[BPR-1700]]. Compose review's face: "Approve or
		/// comment…" beside its pencil on the accent's edge while no review is
		/// in progress and the bar has room, its icon otherwise; its name and
		/// description to match.
		void present_compose_entry();
		/// \brief [[BPR-2503]]. Shows the review bar's Seen exactly when the
		/// core offers Seen on the open pull request, a Seen dispatch is
		/// wired, no review of it is being submitted, and the reviewer's own
		/// controls show (not Author, not a local draft); its words and tip
		/// are the core's. [[BPR-2513]]. From the opening request on, by the
		/// Home row's facts (`reviewing_queue_ref`); a press before the
		/// review is read waits for it (`core::decide_review_seen_bar`).
		void present_review_seen();
		/// \brief [[BPR-2513]]. Presses the review bar's Seen: records it, or
		/// keeps the press until the review is read.
		void press_review_seen();
		/// \brief [[BPR-2513]]. Records a waiting press once the core says so,
		/// on the next turn, if it still waits on the same pull request.
		void release_held_review_seen(const core::pull_request_ref& aRef);
		/// \brief Compose review is a toggle: it opens the review sheet while
		/// no review composer shows and closes the sheet, or the expanded
		/// review page, while one does. Closing only hides; the draft stays.
		void toggle_review_composition();
		/// \brief Checks Compose review while the review sheet or the expanded
		/// review page shows, so its bar button, menu item and key read as the
		/// toggle they are.
		void present_compose_toggle();
		/// [[BPR-1345]]. The chip counts what the saved drafts say.
		void update_review_chip();
		/// \brief [[BPR-1133]]. The review thread Comment answers: the one the
		/// reviewer chose, or the one on the line they selected.
		[[nodiscard]] auto comment_reply_thread() const -> std::optional<std::string>;
		/// \brief [[BPR-1133]]. What Comment would start, in words; empty when
		/// neither a thread nor a line is selected.
		[[nodiscard]] auto comment_target_text() const -> QString;
		/// \brief [[BPR-1133]]. Names Comment's target on the command, its
		/// tooltip and its presenter.
		void update_comment_target();
		/// \brief [[BPR-1133]]. Comment's gesture: a reply to the selected
		/// thread, or a comment on the current line.
		void comment_or_reply();
		/// \brief The one Reply path, from a card or from Comment.
		/// \brief [[BPR-1290]]. In place when the gesture came from the thread's
		/// note beside the code; on the composition page otherwise.
		void reply_to_thread(const std::string& aIdentity, bool aInPlace = false);
		/// \brief [[BPR-1132]]. Gives the strip the words for the published tabs.
		void present_document_tabs();
		/// \brief [[BPR-1132]]. The tab keys follow how many tabs there are.
		void update_tab_actions();
		/// \brief [[BPR-1132]]. Shows or hides the older-pair notice.
		void update_older_pair_notice();
		/// \brief [[BPR-1132]]. Show them: the file's threads where they sit.
		void show_later_threads();
		/// \brief [[BPR-1132]]. A pair in words: "Feb 4 → Feb 9", or short,
		/// "Feb 4 → 9", for a tab's pill.
		[[nodiscard]] auto pair_text(const core::comparison_pair& aPair, bool aShort) const -> QString;
		/// \brief [[BPR-1132]]. A file's path, as the files drawer lists it.
		[[nodiscard]] auto path_of(const core::file_identity& aFile) const -> QString;
		/// \brief [[BPR-1132]]. Whether the comparison shown is off the pull
		/// request's current head, where no new comment may start.
		[[nodiscard]] auto comparing_off_current_head() const -> bool;
		void               apply_review_details_visibility();
		void               update_home_landing();
		/// \brief [[BPR-2502]]. The unreachable account card's words and Home's recheck.
		void present_unreachable_account(const core::home_account_decision& aAccount);
		/// \brief [[BPR-0775]]. Puts the landing above the bar as the return row,
		/// or under it as the first-launch card.
		void place_home_landing();
		/// \brief [[BPR-1865]]. Filters Home by the filter's query: the list, the
		/// Active review card.
		void apply_home_filter();
		/// \brief [[BPR-1865]]. Whether the open review's card matches the filter.
		[[nodiscard]] auto home_landing_matches() const -> bool;
		/// \brief [[BPR-0775]]. Home with the bar focused and its text selected.
		void focus_home_bar();
		void update_dif_presentation();
		/// \brief [[BPR-0775]]. Lays the corner sprite over its status-line slot.
		void               place_dif_corner();
		void               play_dif_cue(std::optional<dif_clip_id> aCue);
		[[nodiscard]] auto showing_ai_tools() const -> bool;
		[[nodiscard]] auto showing_dif_workshop() const -> bool;
		/// \brief [[BPR-0733]]. Rebuilds Home's recently viewed rows and shows
		/// or hides the section by whether there are any.
		void apply_recent_reviews();
		/// \brief [[BPR-0733]]. Offers Resume only while the current row kept a reading.
		void update_recent_resume_action();
		/// \brief [[BPR-0776]]. Shows the queue surface, its controls, its status and
		/// the list's state panels by account, readiness and recent entries.
		void update_home_surface();
		/// \brief [[BPR-0733]]. Sends one recently viewed row out, to open or to resume.
		void dispatch_recent_review(int aRow, bool aResume);
		void remove_recent_review(int aRow);
		/// RFC-BPR-0108. Resumes the In preparation row `aRow`.
		void resume_home_draft(int aRow);
		/// [[BPR-1365]]. Home's lists: the queue (every arrangement's rows)
		/// and Recently viewed.
		enum class home_selection_list : std::uint8_t {
			queue,
			recent,
			/// RFC-BPR-0108 (owner, 2026-11-13): In preparation's local drafts.
			drafts,
		};
		/// \brief [[BPR-1365]]. Makes one Home list the one that shows a
		/// selection: its current row is selected, natively, and every other
		/// list keeps its current row but selects nothing.
		void claim_home_selection(home_selection_list aList);

		/// [[BPR-0722]]. Pixels the other visible strip items leave the identity.
		[[nodiscard]] auto strip_identity_budget() const -> int;
		/// [[BPR-0722]]. Least width the identity's number-and-fragment form needs.
		[[nodiscard]] auto strip_identity_minimum() const -> int;
		/// [[BPR-2197]], [[BPR-2512]]. Widths the identity needs for the whole
		/// name, for the name with the title's share and with the row's
		/// minimum title; none while it is hidden.
		[[nodiscard]] auto strip_identity_name_widths() const -> switcher_name_widths;
		/// \brief Shows the overview or the comparison for the current modality.
		void apply_modality_surface();
		/// \brief [[BPR-1599]]. Enters the modality an opening pull request
		/// lands on, unless the reviewer chose one while it was loading.
		void enter_opening_modality(review_modality aModality);
		void refresh_open_count_mark();
		/// \brief [[BPR-0648]]. Re-aligns the comment cards and the gutter marks.
		void refresh_cards();
		/// \brief Scopes the comments drawer to the window's conversation anchor.
		void apply_conversation_anchor();
		/// \brief [[BPR-0818]]. Applies the anchor on its own event-loop turn.
		void schedule_conversation_anchor();
		void apply_thread_marks();

	public:
		/// \brief RFC-BPR-0089 M1. Marks no thread on the diff while its sides
		/// are commits a filter chose rather than the comparison's.
		void set_thread_marks_suspended(bool aSuspended);

	private:
		bool ThreadMarksSuspended = false;
		/// RFC-BPR-0089 M4. See `present_filtered_comment`.
		bool                                         FilteredComments = false;
		std::optional<filtered_comment_presentation> FilteredPlacement;
		void                                         present_filtered_notice();
		/// RFC-BPR-0089. The Files drawer's commit filter chip, and the
		/// gestures it shares with the Commits tab.
		commit_filter_chip*                                            FilesCommitChip = nullptr;
		split_diff_strip*                                              SplitStrip      = nullptr;
		std::function<void(const application::commit_filter_gesture&)> CommitFilterDispatch;
		/// RFC-BPR-0089 M2. The Files drawer's generated row, the projection
		/// the file menus read their gestures from, and where gestures go.
		generated_files_row*                                            FilesGeneratedRow = nullptr;
		std::optional<application::commit_filter_projection>            FilterProjection;
		std::function<void(const application::generated_file_gesture&)> GeneratedDispatch;
		/// \brief [[BPR-1290]]. The thread a gutter marker or scroll-bar tick
		/// marks, with the drawer shown on its Comments tab; none when no
		/// placed thread is on that zero-based line.
		[[nodiscard]] auto thread_on_line(core::diff_side aSide, std::uint32_t aLine) -> std::optional<std::string>;
		/// \brief [[BPR-1290]]. A thread's gutter marker opens or closes the
		/// thread it marks.
		void toggle_thread_at(core::diff_side aSide, std::uint32_t aLine);
		/// \brief [[BPR-1290]]. Shift-click on a thread's scroll-bar tick:
		/// opens that thread, as pressing its note does, and brings its line
		/// into view even when it was already current.
		void go_to_thread_at(core::diff_side aSide, std::uint32_t aLine);
		/// \brief [[BPR-1290]]. Show line: reveals a thread's exact line.
		void reveal_thread_line(const std::string& aIdentity);
		/// \brief [[BPR-1290]]. The reply written in place is the draft
		/// editor's text: each edit goes through the editor's one edit path.
		void write_inline_reply(const std::string& aThread, const QString& aText);
		/// \brief [[BPR-1290]]. Tells the notes what the draft editor holds
		/// for the reply in place.
		void present_inline_reply();
		/// \brief [[BPR-1212]]. The draft written in the drawer is the draft
		/// editor's text, as the reply in place is.
		void write_inline_draft(const QString& aText);
		/// \brief [[BPR-1212]]. Tells the drawer's composer what the draft
		/// editor holds for the new comment.
		void present_inline_draft();
		/// \brief [[BPR-1212]]. Opens the drawer draft once the drawer shows.
		void resume_pending_draft();
		/// \brief [[BPR-1212]]. What the selection allows as a new comment's
		/// lines, or the reason it allows none.
		/// \details `aShort`, when given, receives the reason in the few words
		/// the right-click menu shows under its items.
		[[nodiscard]] auto decide_selected_lines(QString& aReason, QString* aShort = nullptr) const -> std::optional<core::comment_range_decision>;
		/// \brief [[BPR-1212]]. Why the selection takes no new comment, or
		/// nothing. With `aDraftRequired` false a draft that has not arrived
		/// yet is no reason: the host answers a line selected just now, as a
		/// right-click selects one.
		[[nodiscard]] auto comment_target_reason(bool aDraftRequired, QString* aShort = nullptr) const -> QString;
		/// \brief [[BPR-1212]]. Says why a waiting comment did not open, when
		/// its line's draft has not come within the wait.
		void report_line_comment_wait(core::source_line_ref aAnchor);
		/// \brief [[BPR-1212]]. Sets the range on the shown draft and opens it,
		/// once the shown draft is the waiting comment's; true when it did.
		auto resume_line_comment() -> bool;
		/// \brief [[BPR-1212]]. Leaves the drawer draft: a written draft is
		/// kept at its line, an empty one dropped, and focus goes to the code.
		void leave_drawer_draft(bool aDiscard);
		/// [[BPR-1345]] v002. Delete in the drawer asks first when the draft
		/// has words.
		void confirm_delete_drawer_draft();
		/// \brief [[BPR-1212]]. Maximize: the drawer draft goes to Discuss.
		void maximize_drawer_draft();
		/// \brief [[BPR-1212]]. The exact head lines the shown draft is on.
		[[nodiscard]] auto draft_source_lines() const -> std::optional<std::vector<std::string>>;
		/// \brief [[RFC-BPR-0090]]. Why Suggest change cannot open on lines the
		/// comment rules took (`core::decide_suggestion_range`), or nothing;
		/// `aWords` receives the menu's few words.
		[[nodiscard]] auto suggestion_range_reason(const core::comment_range_decision& aDecision, QString* aWords = nullptr) const -> QString;
		/// \brief [[RFC-BPR-0090]]. Opens the shown draft's lines for writing
		/// in the head pane (Suggest change, owner Q1 and Q5): a kept
		/// suggestion opens with its block, words stay in the drawer.
		/// \details `aFocusCode` puts the keyboard in the code, as Suggest
		/// change does; reopening a kept suggestion by its card or its line
		/// leaves it in the drawer's words.
		/// \returns Whether the edit opened.
		auto begin_pane_suggestion(bool aFocusCode = true) -> bool;
		/// \brief [[RFC-BPR-0090]]. Ends the head pane's edit; the draft keeps
		/// what was written, and the drawer still holds only its words.
		void end_pane_suggestion();
		/// \brief [[RFC-BPR-0090]]. Ends the edit and the drawer's link to it.
		void release_pane_suggestion();
		/// \brief [[RFC-BPR-0090]]. The core's plan for the head pane's edit now.
		[[nodiscard]] auto pane_suggestion_plan() const -> std::optional<core::pull_request_suggestion_plan>;
		/// \brief [[RFC-BPR-0090]]. Writes the plan's body to the draft.
		void compose_pane_suggestion();
		/// \brief [[RFC-BPR-0090]]. Why GitHub cannot apply the plan's
		/// suggestion and Convert's words, or nothing when it can.
		[[nodiscard]] auto suggestion_hold(const core::pull_request_suggestion_plan& aPlan) const -> std::pair<QString, QString>;
		/// \brief [[RFC-BPR-0090]]. Convert (owner, Q3): the drawer draft's
		/// held suggestion becomes text at the same lines, its words first.
		void convert_pane_suggestion();
		/// \brief [[RFC-BPR-0090]]. Tells Finish your review which of its
		/// comments are held suggestions.
		void present_held_suggestions();
		/// [[BPR-1084]]. Tells the draft editor where the reply it shows is attached.
		void present_reply_placement();
		void update_new_comment_group();
		void step_to_next_new_comment();
		/// Owner look v002. The comment before or after the one open (or the
		/// first or last in view), in Comments' order, within the file shown
		/// (the owner, 2026-11-24: "stop when it reaches either end").
		void step_comment(bool aForward);
		/// Their enablement and tooltips follow the comments.
		void update_comment_steps();
		/// The core's steps through the comments Comments lists on the file
		/// shown, after its filters.
		[[nodiscard]] auto file_comment_steps() const -> core::comment_steps;
		/// \brief [[BPR-1601, BPR-1810]]. Goes to one conversation where the
		/// reader is, as Next new comment does: a comment on the pull request
		/// in its conversation, a thread on another file at its line, and
		/// opens it in place.
		void go_to_conversation(const std::string& aIdentity);
		/// \brief [[BPR-1588]]. The pull request the Overview shows, as owner/name#number.
		[[nodiscard]] auto overview_review_key() const -> QString;
		/// \brief Selects a file-row or thread path and enters Review.
		void enter_review_at(const QString& aPath);
		/// [[BPR-0657]]. Selects a thread's line on the comparison, as a click on
		/// it would, so the draft a card starts anchors on the thread's line.
		[[nodiscard]] auto select_thread_line(const std::string& aIdentity) -> bool;
		/// [[BPR-0657]]. Where a thread's reply would be anchored, as the
		/// conversation panel holds it.
		struct thread_reply_anchor
		{
			QString                        Path;
			std::optional<core::diff_side> Side;
			std::uint64_t                  Line    = 0U;
			bool                           Current = false;
			bool                           Known   = false;
			/// [[BPR-1745]]. GitHub reports the thread outdated.
			bool Outdated = false;
		};
		[[nodiscard]] auto thread_reply_anchor_of(const std::string& aIdentity) const -> thread_reply_anchor;
		/// [[BPR-1740]]. Says why a thread's reply cannot start, in
		/// words that are true of it, and offers Show in code when its own
		/// file would let it.
		void refuse_thread_reply(const std::string& aIdentity);
		/// [[BPR-1740]]. Takes a reply's refusal back once it may no
		/// longer be true: a reply starts, a pick opens its thread, Show in
		/// code is used or the modality changes.
		void clear_reply_refusal();
		/// [[BPR-1046]]. Whether the comparison of a current thread's own file
		/// has been asked for and has not arrived, so its line cannot be
		/// selected yet but will be.
		[[nodiscard]] auto thread_comparison_loading(const std::string& aIdentity) const -> bool;
		/// [[BPR-1046]]. Selects a thread's line and only then names the thread
		/// to the composition, so the draft on that line answers it; refuses
		/// with a notice when the line cannot be selected.
		void begin_thread_reply(const std::string& aIdentity, bool aInPlace);
		/// [[BPR-1046]]. Completes or refuses a reply that waited for its
		/// thread's comparison, once a comparison has arrived.
		void resume_deferred_reply();
		/// \brief [[BPR-1293]], RFC-BPR-0146. ⌘J: switches layout in Discuss,
		/// else opens List with its search.
		void toggle_threads();
		/// \brief [[BPR-1589]]. Tells the Status drawer how many threads have
		/// new posts, and opens Threads with Only new for its Go to them.
		void present_new_threads();
		void show_new_threads();
		/// \brief Tells the Status drawer the replies to me that still wait,
		/// as the conversation counts them, and opens Discuss with Replies to
		/// you on for its row.
		void present_replies_to_me();
		void show_replies_to_me();
		/// \brief [[BPR-1293]]. Back to the modality Threads was entered from.
		void leave_threads();
		/// \brief [[BPR-1293]]. Opens a waiting pick once its file's
		/// comparison shows its thread; drops it once another file shows.
		void resume_conversation_pick();
		/// [[BPR-1345]] v002. Selects a pending comment's line once its file's
		/// comparison is the one shown.
		void resume_pending_comment_pick();
		/// \brief [[BPR-1293]]. Tells the finder where Review is.
		void present_finder_reading();
		/// \brief [[BPR-1356]]. Discuss with the route's filters cleared and
		/// the thread's card open at \p aPost, selected, in view and focused.
		auto open_conversation_in_discuss(const std::string& aThread, const std::string& aPost, const core::workbench_discuss_filters& aClear,
										  core::discuss_layout aLayout = core::discuss_layout::cards) -> bool;
		/// RFC-BPR-0146. Whether Discuss's page, List or Cards, is the one
		/// shown (not a composer, not Home): the surface last applied.
		[[nodiscard]] auto discuss_surface_shown() const -> bool;
		// [[BPR-0661]]. The preference rows and what honours them.
		/// [[BPR-1597]]. The review rows go on Settings › Review, the comment
		/// rows on Settings › Comments.
		void               build_behaviour_editor(QWidget* aReviewPage, QVBoxLayout* aReviewColumn, QWidget* aCommentsPage, QVBoxLayout* aCommentsColumn);
		void               apply_behaviour_controls();
		void               apply_label_marks();
		void               dispatch_behaviour_from_controls();
		[[nodiscard]] auto behaviour_from_controls() const -> application::review_behaviour_settings;
		[[nodiscard]] auto opening_modality() const -> review_modality;
		void               apply_first_comments_filter();
		void               choose_view_filter(core::filter_view aView, core::view_filter_choice aChoice);
		void               honour_return_comparison();
		void               consider_mark_read_when_fully_seen();
		[[nodiscard]] auto file_for_path(const QString& aPath) const
			-> std::optional<core::workbench_file_id>;
		void               update_rail_summaries();
		void               infer_modality_from_drawers();
		[[nodiscard]] auto presented_files_state() const -> core::workbench_drawer_state;
		[[nodiscard]] auto presented_repositories_state() const -> core::workbench_drawer_state;
		/// \brief Whether a local draft shows on Overview. Its modality never
		/// reaches the core, so Overview's rule (every drawer closed) is kept
		/// here: Review's drawers leave while it shows.
		[[nodiscard]] auto local_overview() const -> bool;
		void               apply_focus_order();
		void               update_action_state();
		void               update_header_source_action();
		void               update_go_to_line_action();
		void               show_go_to_line();
		void               build_menu_bar();
		void               dispatch_line_numbers_toggle();
		/// [[BPR-1334]]. View > Line Details: dispatches the profile's
		/// behaviour with Line details flipped.
		void dispatch_line_details_toggle();
		/// [[BPR-1334]]. Shows or hides Line details as published.
		void apply_line_details();
		/// RFC-BPR-0084 Q3. Shows or hides images in descriptions and comments.
		void apply_markdown_images();
		/// [[BPR-1584]]. Threads', Discuss's and ([[BPR-2299]]) reports' reading
		/// width; never the code.
		void apply_reading_width();
		/// [[BPR-1581]]. My draft in Discuss's composer, as Maximize opens it.
		auto show_draft_in_discuss(const std::string& aCard) -> bool;
		/// [[BPR-1581]]. The thread the drawer holds on a line, without
		/// opening the drawer.
		[[nodiscard]] auto thread_card_on_line(core::diff_side aSide, std::uint32_t aLine) const -> std::optional<std::string>;
		/// [[BPR-1581]]. Updates Show in Discuss and Show in Review.
		void update_show_thread_actions();
		/// [[BPR-1586]]. Discuss's List with the thread's row the cursor's, at
		/// its post (RFC-BPR-0146: an entry that landed in Threads).
		auto show_thread_in_threads(const std::string& aThread, const std::string& aPost) -> bool;
		/// RFC-BPR-0146. What `core::decide_discuss_layout` is told.
		[[nodiscard]] auto discuss_layout_facts() const -> core::discuss_layout_facts;
		/// RFC-BPR-0146. Discuss's List, for ⌘J (`find`) or an entry that
		/// landed in Threads (`list_entry`).
		void enter_discuss_list(core::discuss_gesture aGesture);
		/// RFC-BPR-0146. Shows \p aLayout while Discuss shows, keeping the
		/// selected conversation and post and the keyboard in the list.
		void show_discuss_layout(core::discuss_layout aLayout);
		/// RFC-BPR-0146. Remembers \p aLayout with Discuss's filters.
		void remember_discuss_layout(core::discuss_layout aLayout);
		/// RFC-BPR-0146. An open post's Reply, Quote or Resolve in Tree.
		void act_on_tree_post(const finder_location& aLocation, finder_post_action aAction);
		void apply_line_numbers();
		void dispatch_one_pane_toggle();
		void apply_one_pane();
		/// \brief [[BPR-1295]]. Re-asserts the drawers the core decided and
		/// sends the hide-and-show gesture.
		void dispatch_drawers_toggle();
		/// \brief [[BPR-2645]]. A local draft's drawers, and what Hide Drawers
		/// hid of them, as a core state the core's own transition decides.
		[[nodiscard]] auto local_drawers_state() const -> core::workbench_interaction_state;
		/// \brief [[BPR-1295]]. The command's check, glyph, words and
		/// enablement, from the core's projection.
		void apply_drawers_toggle();
		/// \brief [[BPR-1295]]. The drawer panel holding focus, if one does.
		[[nodiscard]] auto drawer_holding_focus() const -> QWidget*;
		/// \brief [[BPR-1295]]. A drawer that hid the focused control gives
		/// focus to the comparison rather than to whatever is next.
		void keep_focus_out_of_hidden_drawers(QWidget* aHeld);
		/// \brief [[BPR-1130]]. The disclosure's gesture: re-asserts the fold
		/// the core holds and sends the toggle.
		void dispatch_updates_line_toggle();
		/// \brief [[BPR-1130]]. Shows the fold the core decided: the timeline's
		/// row, the disclosure's arrow and mark, and the command's check.
		void apply_updates_line();
		void update_drawer_action(
			std::size_t                  aIndex,
			core::workbench_command_id   aId,
			core::workbench_drawer_state aState);
		void update_status_text();
		/// \brief [[BPR-2180]]. The status line's words and whether they say a
		/// load, decided together so the mark beside them never disagrees.
		struct status_line_words
		{
			QString Text;
			bool    Waits = false;
		};
		/// \brief The status line for what the window shows now, computed without side effects.
		[[nodiscard]] auto status_line() const -> status_line_words;
		/// \brief [[BPR-2180]]. Shows the status line and turns its mark while it says a load.
		void present_status_line();
		/// \brief [[BPR-2180]]. A first read's reported files as the file rows,
		/// through the ordinary file-row path; an empty list withdraws them.
		void present_provisional_files(const std::vector<application::github_provisional_file>& aFiles);
		/// \brief [[BPR-2191]]. Presents the host's pending open: the file's
		/// wait while it is pending, kept when it opened, taken back when it
		/// was cancelled.
		void present_pending_open(const application::workbench_pending_open_projection& aPending);
		/// \brief [[BPR-2180]]. A file asked for while its review still loads:
		/// Review at once, and the file asked of the host, which opens it when
		/// the review lists it ([[BPR-2191]]).
		void wait_for_review_at(const QString& aPath);
		/// \brief [[BPR-0775]]. Home's session line.
		[[nodiscard]] auto home_session_line() const -> QString;
		/// \brief Whether the session is signed in, with or without an account.
		[[nodiscard]] auto session_signed_in() const -> bool;
		void               announce_update();
		void               apply_file_rows(
			const std::vector<application::workbench_file_projection>& aFiles);
		void               apply_file_delta(const application::workbench_files_delta& aDelta);
		[[nodiscard]] auto conversation_anchor_file() const -> std::optional<core::file_identity>;
		void               apply_file_selection();
		void               dispatch_file_selection(const QModelIndex& aIndex);
		void               dispatch_receipt(std::size_t aIndex);
		void               update_receipt_actions();
		/// [[BPR-1578]]. Whether a click on the Seen or Read step does
		/// something. [[BPR-1701]]: a reached step unchecks, through the
		/// inverse command the projection put in its slot.
		[[nodiscard]] auto progress_step_offered(std::size_t aIndex) const -> bool;
		void               take_progress_step(std::size_t aIndex);
		void               update_progress_track();
		void               update_accept_file_shortcut();
		/// [[BPR-1536]]. Re-reads whether the keyboard is in a widget that
		/// takes typed text; when that changed, refreshes Accept file's key
		/// and, on macOS, lifts the menu bar's Option+character keys while it
		/// is and restores them after.
		void update_typing_keys();
		/// [[BPR-1536]]. An action's key as its tooltip names it, also while
		/// typing has lifted the key from the menu bar.
		[[nodiscard]] auto presented_key(const QAction* aAction) const -> QString;
		void               classify_selected_conversation();
		void               navigate_defect(int aDirection);
		void               update_defect_surface();
		void               update_defect_badges();
		void               append_thread_defect_menu(QMenu& aMenu, const std::string& aThread);
		void               show_defect_dialog(core::defect_id aDefect);
		[[nodiscard]] auto selected_conversation_classification() const
			-> std::optional<workbench_defect_classification>;
		/// \brief The current conversation if the reviewer chose it, else none.
		[[nodiscard]] auto chosen_conversation() const -> QModelIndex;
		void               synchronize_selected_conversation(const QModelIndex& aIndex);
		void               build_queue_landing(QWidget* aParent, QVBoxLayout& aLayout);
		/// \brief Points device sign-in at the host profile last chosen.
		void rebind_device_authorization_profile();
		/// \brief [[BPR-0773]]. Lays the device sign-in into the account row of
		/// the card holding the profile it is bound to.
		void place_device_sign_in();
		/// \brief [[BPR-0771]]. Makes one host the one a Connect or sign-in means.
		void select_github_profile(core::host_profile_id aProfile);
		void add_server_card(const application::github_profile_option& aOption);
		/// \brief Decides each card's presentation from the session and the host
		/// last chosen.
		void update_server_cards();
		/// \brief Says the setup notice, or a pull request's load refusal, under the bar.
		void update_home_open_notice();
		/// \brief [[BPR-1357]]. Re-presents the opening on its row and the band.
		void refresh_home_open();
		/// \brief [[BPR-1357]]. What the opening says now: "Opening #42…", then
		/// the step it is on, or why it failed. `aRow` drops the repository,
		/// which the row already shows.
		[[nodiscard]] auto home_open_text(bool aRow) const -> QString;
		/// \brief [[BPR-1357]]. Home's general status in the band, and its tone.
		void               update_home_status();
		void               dispatch_home_open_action();
		[[nodiscard]] auto home_refusal_text() const -> QString;
		/// \brief [[BPR-1200]]. The core's words for the refusal Home is showing, if it has its own.
		[[nodiscard]] auto home_refusal_wording() const -> std::optional<core::pull_request_refusal_wording>;
		void               take_refusal_action(core::pull_request_refusal_action aAction);
		/// \brief The card of the host the session is on, or of the chosen host
		/// while none is.
		[[nodiscard]] auto current_server_card() const -> server_card*;
		void               begin_selected_sign_in();
		/// \brief [[BPR-0775]]. The first-launch card's enterprise way in: the
		/// account setup with GitHub Enterprise Server picked.
		void begin_enterprise_server_from_home();
		void dispatch_queue_rule(application::queue_rule_action aAction);
		void update_queue_rule_actions();
		void open_pull_request_item(const core::queue_item& aItem);
		/// \brief [[BPR-2609]]. A Home row's Open: back to the review this
		/// window shows when the row names it, otherwise the ordinary open.
		void open_home_item(const core::queue_item& aItem);
		/// \brief [[BPR-2609]]. Goes back to the review a Home gesture names
		/// when the core decides it is this window's, saying a moved head;
		/// false when the gesture should read.
		[[nodiscard]] auto return_from_home(const core::home_reopen_facts& aFacts) -> bool;
		/// \brief [[BPR-1338]]. What Open on GitHub names now: on Home the row
		/// last made current, elsewhere the open pull request.
		[[nodiscard]] auto pull_request_page_target() const -> std::optional<application::pull_request_page_intent>;
		void               open_pull_request_page(const application::pull_request_page_intent& aIntent);
		void               update_open_on_github_action();
		/// [[BPR-1566]]. Hands the named page to the application and says what
		/// became of it: in the status bar, and from Settings under its link.
		void open_reference_page(core::reference_page aPage, bool aFromSettings);
		/// \brief [[BPR-1342]]. The Home row Open Review and Open Review in New
		/// Window name: the row last made current, in whichever list.
		[[nodiscard]] auto home_review_target() const -> std::optional<std::variant<core::queue_item, application::recent_review_row>>;
		void               update_home_review_actions();
		void               open_home_review(bool aNewWindow);
		void               request_review_window(const application::review_window_intent& aIntent);
		/// \brief [[BPR-1342]]. Shows the one row menu for a queue or a Recently
		/// viewed row the right click made current.
		void popup_home_row_menu(const QPoint& aGlobal);
		/// \brief [[BPR-1683]]. Ignores a queue row, or unignores an ignored one.
		void dispatch_home_ignore(const core::queue_item& aItem);
		/// \brief [[BPR-2049]] [[BPR-2217]]. Seen on the open pull request's
		/// new commits, from its review or the Pull Request menu, when the
		/// core offers it. Nothing is submitted to GitHub.
		void mark_new_commits_seen(const core::queue_item& aItem);
		/// \brief Seen from a Home row, by its menu or its key: as
		/// `mark_new_commits_seen`, and a row with nothing to mark says so.
		void mark_home_row_seen(const core::queue_item& aItem);
		/// \brief [[BPR-2249]] [[BPR-2503]]. The review bar's Seen: once the
		/// queue has recorded it, the review leaves exactly as a confirmed
		/// Approve does.
		void see_new_commits_from_review(const core::queue_item& aItem);
		/// \brief [[BPR-2249]]. What Seen's answer does to the review it was
		/// pressed in, named by its identity line.
		void finish_seen(const QString& aIdentity, const QString& aSaid, core::review_finish_transition aTransition);
		/// \brief [[BPR-1345]] v003 [[BPR-1816]] [[BPR-2249]]. Closes the
		/// review page after a confirmed finish (a submitted review, or Seen)
		/// and says `aSaid`; with `close_review_and_go_home` the review closes
		/// and Home shows on the next turn.
		void leave_review_page(const QString& aSaid, core::review_finish_transition aTransition);
		void open_from_home_bar();
		/// \brief Builds Settings › Repositories and adopts it on its page.
		void build_repositories_page();
		/// \brief Lists the displayed account's saved repositories, keeping
		/// unchanged rows and the selection where the record still exists.
		void update_saved_repository_list();
		/// \brief Shows Home's first-repository call to action or its ordinary row.
		void update_home_repository_onboarding();
		void build_account_additions(QWidget* aParent, QVBoxLayout& aLayout);
		/// RFC-BPR-0032 amendment r1. The account setup is begun and not finished.
		[[nodiscard]] auto account_setup_shown() const -> bool;
		void               begin_github_cli_from_home();
		void               remember_enterprise_server(const std::string& aHostname);
		void               confirm_forget_server(const application::saved_server& aServer);
		void               dispatch_saved_repository(application::saved_repository_action aAction);
		void               update_saved_repository_actions();
		void               update_repository_destination();
		void               present_repository_addition(const application::repository_addition_result& aResult);
		void               repository_addition_notice(const QString& aText);
		/// \brief Discards the new-repository draft without saving.
		void close_repository_draft();
		/// \brief Sends the draft as one repository-addition gesture.
		void submit_repository_addition();
		// [[BPR-0990]]. Discovery's glyph and sentence, and the open pull
		// request's Follow and Save repository.
		void               update_discovery_controls();
		void               update_pull_request_queue_actions();
		[[nodiscard]] auto open_queue_ref() const -> std::optional<core::pull_request_ref>;
		/// \brief [[BPR-2216]]. The queue row the window is reading: the open
		/// review's, or the one the core makes the window's own while it opens.
		[[nodiscard]] auto reviewing_queue_ref() const -> std::optional<core::pull_request_ref>;
		/// \brief [[BPR-2216]]. What the core decides an opening is to this window.
		[[nodiscard]] auto opening_presence() const -> core::home_open_presence;
		/// \brief [[BPR-2216]]. Names a pull request opened from a Home row as
		/// the row names it, until GitHub's first answer does.
		void name_listed_open(const core::home_open_listed& aListed, const QString& aTitle, bool aDraft);
		void dispatch_queue_preferences(QComboBox* aSource);
		void build_queue_settings(QWidget* aReviews, QVBoxLayout* aColumn);
		// [[BPR-0783]], [[BPR-1580]]. Home's view: the strip's one View menu over
		// the arrangement and the four surviving typed preferences, and the
		// window's own view.
		void build_home_strip_controls();
		void build_home_filter_menus();
		/// \brief Adds one View submenu, named and explained, and returns it.
		[[nodiscard]] auto add_home_view_submenu(home_view_choice aChoice, const QString& aName, const QString& aPurpose) -> QMenu*;
		/// \brief [[BPR-1580]]. Restores the defaults: the whole view, or only the
		/// three filters that hide rows (My role, Added by, Quiet items).
		void restore_home_view_defaults(bool aWholeView);
		/// \brief Shows the view the window holds, reporting nothing back out.
		void apply_home_view();
		/// \brief Shows what Home is filtered by on the View control.
		///
		/// \details [[BPR-0783]]. Separate from `apply_home_view` because a window
		/// that never filtered follows the profile: an accepted preference arrives
		/// without any view of its own changing, and the control must still say so.
		void apply_home_filter_controls();
		/// \brief Sends the whole view to the host, for a change the reviewer made.
		void dispatch_home_view();
		/// \brief Adopts a published view; equal to what Home shows, it does nothing
		/// at all, so focus, selection and scroll are undisturbed.
		void adopt_home_view(const application::home_view_state& aView);
		/// \brief One Filter gesture: the profile's typed intent, and from now on
		/// this window's own four values.
		void choose_home_filter(
			application::queue_preference_field aField, const application::home_filter& aFilter);
		/// \brief What Home filters by, whoever owns it.
		[[nodiscard]] auto home_filter() const -> application::home_filter;
		void               update_notification_controls();
		void               build_capability_settings();
		void               apply_queue_preferences(
			const application::queue_presentation_preferences& aPreferences);
		void rebuild_queue_repositories(
			std::span<const core::queue_item> aItems,
			const std::string&                aSelectedRepository);
		void update_queue_status(
			const application::queue_landing_projection& aProjection);

		[[nodiscard]] auto command(core::workbench_command_id aId) const
			-> std::optional<core::workbench_command_projection>;
		[[nodiscard]] auto central_sizes() const -> QList<int>;

		workbench_intent_dispatch                Dispatch;
		workbench_pending_open_dispatch          PendingOpenDispatch;
		workbench_change_dispatch                ChangeDispatch;
		workbench_drawer_width_dispatch          WidthDispatch;
		workbench_receipt_dispatch               ReceiptDispatch;
		workbench_review_draft_dispatch          ReviewDraftDispatch;
		review_submission_editor_dispatch        ReviewSubmissionDispatch;
		review_submission_editor*                ReviewSubmissionEditor = nullptr;
		workbench_defect_dispatch                DefectDispatch;
		workbench_defect_classification_dispatch DefectClassificationDispatch;
		workbench_queue_rule_dispatch            QueueRuleDispatch;
		workbench_queue_preferences_dispatch     QueuePreferencesDispatch;

		QToolBar*         PrimaryToolbar      = nullptr;
		workbench_strip*  Strip               = nullptr;
		modality_control* Modality            = nullptr;
		QAction*          AccountAction       = nullptr;
		QLabel*           IdentityLabel       = nullptr;
		QLabel*           ChangePositionLabel = nullptr;
		QLabel*           FilePositionLabel   = nullptr;
		QWidget*          StripInset          = nullptr;
		/// [[BPR-1129]]. The review bar, its Updates disclosure ([[BPR-1130]])
		/// and its two commands.
		workbench_strip*    ReviewBar           = nullptr;
		updates_disclosure* UpdatesDisclosure   = nullptr;
		QAction*            UpdatesLineAction   = nullptr;
		QAction*            ComposeReviewAction = nullptr;
		/// [[BPR-2503]]. Seen, beside Compose review.
		QAction* ReviewSeenAction = nullptr;
		/// [[BPR-2513]]. The pull request a Seen pressed before its review
		/// was read waits on, and whether its release is already scheduled.
		std::optional<core::pull_request_ref> HeldReviewSeen;
		bool                                  HeldReviewSeenReleasing = false;
		QAction*                              CommentAction           = nullptr;
		/// [[BPR-1345]]. The review in progress: its chip, the action that
		/// shows it in the bar, Start a review's sink, and how many of my
		/// saved drafts are pending in it or held by its submission.
		QToolButton*          ReviewChip       = nullptr;
		QAction*              ReviewChipAction = nullptr;
		std::function<bool()> StartReviewDispatch;
		std::size_t           PendingReviewComments = 0U;
		std::size_t           HeldReviewComments    = 0U;
		/// [[BPR-1345]] v002. Finish review's key, the pending row Delete's
		/// sink and the drawer Delete's question.
		QAction*                                                  FinishReviewAction = nullptr;
		std::function<void(core::review_draft_id, std::uint64_t)> PendingCommentDeleteDispatch;
		/// [[BPR-2092]].
		core::draft_roster DraftRoster;
		/// RFC-BPR-0127 ([[BPR-2159]]). My Local comments counted by file, and
		/// all of them, beside the drafts.
		std::map<QString, std::size_t> LocalByPath;
		std::size_t                    LocalTotal = 0U;
		/// Overview's Comments column: my drafts and Local comments by file.
		void present_mine_counts();
		/// Threads' Local rows, the counts and Finish your review's line.
		void present_local_found(const std::vector<local_comment_card>& aComments);
		/// [[BPR-1293]]. The draft open in the drawer, as a Threads row.
		void present_finder_draft();
		/// Keep Local on a listed draft (Finish your review, Threads).
		void keep_listed_draft_local(core::review_draft_id aDraft);
		/// A Local row of Threads: its card in Review; then Make Draft.
		void                                                          open_local_from_threads(std::uint64_t aLocal, bool aMakeDraft);
		std::function<void(std::vector<core::review_draft_id>, bool)> DraftReviewDispatch;
		std::function<void(core::review_draft_id, std::uint64_t)>     CarriedSuggestionDispatch;
		/// [[BPR-1733]]. The moved suggestions the composition last presented.
		std::vector<moved_suggestion_card> MovedSuggestions;
		/// [[BPR-1733]]. A suggestion being carried to this head: the draft it
		/// came from and its revision, the lines it goes to, and its body,
		/// which the new draft takes once Suggest change opens there.
		struct carried_suggestion
		{
			core::review_draft_id        From;
			std::uint64_t                Revision = 0U;
			core::source_line_ref        Anchor;
			std::optional<std::uint32_t> StartLine;
			std::string                  Body;
			bool                         Written = false;
		};
		std::optional<carried_suggestion> Carrying;
		void                              carry_moved_suggestion(const std::string& aIdentity);
		/// [[BPR-1733]]. Writes the carried body into the draft Suggest change
		/// opened on its lines, and opens the edit again on its block.
		void write_carried_suggestion();
		/// [[BPR-1733]]. Once the carried draft is saved, the earlier one goes.
		void                           settle_carried_suggestion(const std::vector<core::review_comment_draft>& aDrafts);
		QPointer<destructive_question> DeleteDraftConfirmation;
		/// [[BPR-1374]]. A kept reply's actions, and Discard's question.
		std::function<void(core::review_draft_id, unsent_reply_action)> UnsentReplyDispatch;
		QPointer<destructive_question>                                  DiscardReplyConfirmation;
		void                                                            act_on_kept_reply(card_action aAction, const std::string& aIdentity);
		/// [[BPR-1133]]. Comment's arrow menu.
		/// [[BPR-1132]]. The document tabs: the strip, where their gestures go,
		/// the tabs the host last published, the tab keys and the older-pair
		/// notice.
		document_tab_strip* DocumentTabs = nullptr;
		/// RFC-BPR-0118. Suggest the change: where a press and Stop go, and
		/// the press under way or its outcome, for the draft it was made on.
		std::function<void(const suggest_change_press&)> SuggestChangeDispatch;
		std::function<void()>                            SuggestChangeCancel;
		bool                                             SuggestChangeReady = false;
		struct agent_suggestion_state
		{
			core::review_draft_id        Draft;
			core::source_line_ref        Anchor;
			std::uint32_t                First = 0U;
			std::uint32_t                Last  = 0U;
			std::vector<core::text_line> Asked;
			agent_suggestion_phase       Phase = agent_suggestion_phase::idle;
			QString                      Line;
			QString                      Reply;
			/// Kept: the draft's body before Keep, which Undo restores.
			QString BodyBefore;
			/// The head pane's edit was open before the agent's change.
			bool WasOpen = false;
		};
		std::optional<agent_suggestion_state> AgentSuggestion;
		[[nodiscard]] auto                    suggest_change_offered() const -> bool;
		void                                  press_suggest_change();
		/// RFC-BPR-0117. Explain this file's control, its card and where a
		/// press goes.
		QToolButton*        ExplainFileButton = nullptr;
		ask_menu_button*    FileAskButton     = nullptr;
		ask_menu_button*    ReviewAskButton   = nullptr;
		ask_menu_source     QuickAskSource;
		ask_menu_dispatch   QuickAskDispatch;
		agent_report_view*  ReportView   = nullptr;
		qt::item_side_chat* ItemSideChat = nullptr;
		/// [[BPR-2337]] (owner, attended review b64bbc23: "side chat is
		/// staying open when i switch off that tab. it should be part of that
		/// tab"). The tab the side chat was opened in; it shows only while
		/// that tab is active and closes with it. `SideChatAdopts`: it was
		/// opened while no tab showed it, so the next active tab is its own.
		std::optional<core::document_tab_id> SideChatTab;
		bool                                 SideChatAdopts = false;
		void                                 adopt_side_chat_tab();
		void                                 place_item_side_chat();
		/// The row the item chat stands in beside the code, and the drawer
		/// beside a report that holds it while it is a report's.
		QHBoxLayout*         ItemChatColumn = nullptr;
		report_chats_drawer* ReportChats    = nullptr;
		/// What the host holds, how many rounds of each chat the reviewer
		/// has had on screen, and where a report finding's key comes from.
		std::vector<core::item_chat_summary>            ItemChats;
		std::map<std::string, std::size_t>              ItemChatsSeen;
		std::function<std::string(const report_draft&)> ReportChatKeys;
		std::function<void(const std::string& aKey)>    ReportChatDispatch;
		/// [[BPR-2663]]. The Changes session's chat, held by the drawer's
		/// chat page with the item chat; the run it last read; and whether a
		/// draft's session is there to list.
		qt::change_session_chat* ChangeSessionChat = nullptr;
		core::change_session_run ChangeSessionRun;
		bool                     ChangeSessionHeld = false;
		/// Reads the draft's session and the host's run again, and opens the
		/// chat when core says the run that started brings it in front.
		void present_change_session();
		/// The session's chat on screen has been read: its rounds are seen.
		void note_change_session_seen();
		/// The draft whose session is held; null while none is.
		[[nodiscard]] auto change_session_draft() const -> const core::local_draft*;
		/// Stands the item chat in the drawer (`aDrawer`) or beside the code.
		void home_item_side_chat(bool aDrawer);
		/// The chat on screen has been read: its rounds are seen.
		void note_item_chat_seen();
		/// The report's chats and the page the drawer beside it shows.
		void                                         refresh_report_chats();
		[[nodiscard]] auto                           drawer_content_now() const -> core::comments_drawer_content;
		bool                                         ReportShown = false;
		bool                                         ReportHeld  = false;
		std::map<std::string, agent_report_document> Reports;
		/// The file controls' enabled states while a report is shown (Q9).
		std::vector<std::pair<QPointer<QWidget>, bool>> ReportDisabled;
		void                                            apply_report_surface();
		/// The Comments drawer holds what the core decides for the drawer's
		/// context: beside a report its chats, and no file's comments.
		void                                                 apply_comments_drawer_content();
		void                                                 refresh_ask_controls();
		void                                                 activate_document_path(const QString& aPath);
		explain_file_card*                                   ExplainCard = nullptr;
		std::function<void(const QString&)>                  ExplainFileDispatch;
		bool                                                 ExplainFileOffered = false;
		void                                                 refresh_explain_file();
		document_tab_dispatch                                DocumentTabDispatch;
		std::optional<application::document_tabs_projection> TabsProjection;
		QAction*                                             NextTabAction     = nullptr;
		QAction*                                             PreviousTabAction = nullptr;
		QAction*                                             CloseTabAction    = nullptr;
		QWidget*                                             OlderPairNotice   = nullptr;
		QLabel*                                              OlderPairText     = nullptr;
		QPushButton*                                         ShowLaterThreads  = nullptr;
		/// [[BPR-1129]]. The positions' short form, "3/11", taken when the bar is narrow.
		bool ReviewBarCompact        = false;
		bool ReviewBarPositionsShown = true;
		/// [[BPR-1700]]. Compose review's words: "Approve or comment…",
		/// shortened to "Approve…" first of the bar's yields, and the pencil
		/// alone after every other.
		enum class compose_words : std::uint8_t {
			full,
			brief,
			none,
		};
		compose_words ComposeReviewWords = compose_words::full;
		/// [[BPR-1853]]. Whether the review page was last told the viewer
		/// opened this pull request: Compose review then offers Comment.
		[[nodiscard]] auto own_pull_request_review() const -> bool;
#if defined(_WIN32)
		QToolButton*             StripMenuButton = nullptr;
		windows_caption_buttons* CaptionButtons  = nullptr;
		/// [[BPR-1022]]. Alt is down, and nothing has yet made it a modifier.
		bool StripMenuAltAlone = false;
#endif
		core::workbench_reason_code LastRefusal = core::workbench_reason_code::none;
		workbench_landing*          HomeLanding = nullptr;
		/// RFC-BPR-0032 amendment r1. Home's account setup, beside the card.
		account_setup_view*                            AccountSetup = nullptr;
		std::function<void(core::account_setup_event)> AccountSetupDispatch;
		/// A begin is being dispatched; its own publication must not begin again.
		bool                                  AccountSetupBeginning = false;
		std::shared_ptr<dif_catalog_provider> DifCatalog;
		std::unique_ptr<dif_cue_router>       DifCues;
		std::unique_ptr<QElapsedTimer>        DifCueClock;
		dif_widget*                           Dif                = nullptr;
		QWidget*                              DifWorkshopSlot    = nullptr;
		QWidget*                              WorkshopHeader     = nullptr;
		QWidget*                              DifCornerSlot      = nullptr;
		QAction*                              AiToolsAction      = nullptr;
		QScrollArea*                          ConversationScroll = nullptr;
		bool                                  AiToolsSelected    = false;
		core::dif_resolution                  DifResolution;
		bool                                  DifResolutionReady = false;
		QWidget*                              HomePage           = nullptr;
		/// The title the title row shows for a local draft.
		QString LocalPageTitle;
		/// RFC-BPR-0108.
		local_draft_parts* LocalDraft = nullptr;
		/// The comparison the diff viewer shows for the draft.
		std::shared_ptr<const application::local_presentation> LocalShown;
		/// Which source the diff viewer shows: Local Changes' file (true) or the candidate's.
		bool                                                                   LocalChangesShown = false;
		std::function<void(const std::string&, const std::string&)>            LocalSyntaxDispatch;
		std::function<void(const std::string&, core::local_change_hunk, bool)> LocalChangeDispatch;
		std::function<void(bool)>                                              LocalDraftObserver;
		std::function<bool(std::function<void()>)>                             LeaveGuard;
		/// What a pull request open behind the draft had, restored on leaving.
		std::optional<application::pull_request_overview_projection> OverviewBehindDraft;
		bool                                                         DescriptionEditableBehindDraft = false;
		/// Lines a tour stop asked for, selected once their file shows.
		struct local_reveal
		{
			std::string   Path;
			std::uint32_t First = 0U;
			std::uint32_t Last  = 0U;
		};
		std::optional<local_reveal>                         LocalReveal;
		void                                                apply_local_reveal();
		std::vector<application::workbench_file_projection> FilesBehindDraft;
		/// The draft's own rows, by path, in the Files tree's order.
		std::vector<std::string> LocalFiles;
		/// The review bar's actions a draft hides, and its own slots.
		QAction* LocalBarLeadingAction  = nullptr;
		QAction* LocalBarTrailingAction = nullptr;
		/// [[BPR-2196]]. Author: the host's case for a pull request, the
		/// drawer's own header and tabs, the Workflow page's holder among the
		/// tray's pages, the worktree ask, and what Author remembers per pull
		/// request (the comparison, the file and the drawer tab) and the mode
		/// each was left in.
		struct author_memory
		{
			std::optional<core::local_comparison> Comparison;
			std::string                           File;
			int                                   Tab = 0;
			/// Edit, one pane or two (Author's file pane offers all three).
			std::optional<review_view> View;
		};
		/// \brief Chooses a view as the picker's segment would, once the event that asked has finished.
		void                             pick_author_view(review_view aView);
		std::optional<core::author_case> PullRequestAuthorCase;
		QWidget*                         AuthorHeader              = nullptr;
		QTabBar*                         AuthorTabs                = nullptr;
		QWidget*                         AuthorWorkflowHolder      = nullptr;
		author_description_editor*       AuthorDescription         = nullptr;
		bool                             AuthorDescriptionEditable = false;
		QString                          AuthorDescriptionFor;
		void                             present_author_description_offer();
		QWidget*                         AuthorAskPage = nullptr;
		/// [[BPR-2460]]. The left drawer's ask, drawn from the same offer as the row.
		QLabel*      AuthorAskState  = nullptr;
		QLabel*      AuthorAskReason = nullptr;
		QPushButton* AuthorAskSetUp  = nullptr;
		/// [[BPR-2510]]. Use Found Worktree…: the same dialog, on the found one.
		QPushButton* AuthorAskUseFound = nullptr;
		QPushButton* AuthorAskChoose   = nullptr;
		QPushButton* AuthorAskOpen     = nullptr;
		/// [[BPR-2633]]. Fetch and Update, beside the refusal it mends.
		QPushButton*                            AuthorAskUpdate = nullptr;
		author_worktree_dispatch                WorktreeDispatch;
		author_update_offer                     AuthorUpdate;
		author_folder_chooser                   WorktreeFolderChooser;
		application::author_worktree_projection WorktreeShown;
		QPointer<author_worktree_dialog>        WorktreeDialog;
		void                                    begin_worktree_setup();
		void                                    use_found_worktree();
		void                                    update_author_worktree();
		void                                    choose_existing_worktree();
		void                                    open_author_worktree();
		void                                    present_author_ask();
		void                                    apply_worktree_row_dispatch();
		std::map<QString, author_memory>        AuthorMemory;
		/// RFC-BPR-0122 ([[BPR-2105]]). Address feedback: the header's offer,
		/// the menu's action, a press waiting for the pull request's head (by
		/// repository and number), and the Feedback tab the next associated
		/// draft shown opens on.
		enum class author_destination : std::uint8_t { feedback,
													   conflict,
													   folder };
		struct address_feedback_wait
		{
			core::pull_request_ref Ref;
			bool                   WithoutAgent = false;
			author_destination     Destination  = author_destination::feedback;
		};
		bool                                 AddressFeedbackOffered = false;
		QAction*                             AddressFeedbackAction  = nullptr;
		std::optional<address_feedback_wait> AddressFeedbackWaiting;
		bool                                 FeedbackTabWanted = false;
		/// [[BPR-2632]]. The pull request whose press Author is asking a
		/// worktree for: a folder given while it is shown opens on Feedback.
		std::optional<core::pull_request_checkout> FeedbackWorktreeAsked;
		QWidget*                                   AuthorFeedbackPage = nullptr;
		QLabel*                                    FeedbackHeading    = nullptr;
		QLabel*                                    FeedbackHeadState  = nullptr;
		QLabel*                                    FeedbackHeadDetail = nullptr;
		QLabel*                                    FeedbackItemsNote  = nullptr;
		/// RFC-BPR-0122 ([[BPR-2106]]). The read Feedback's items come from,
		/// the items and placements shown, the anchors last asked about (for
		/// which candidate), and the list's widgets.
		std::optional<core::feedback_source>    FeedbackSource;
		core::feedback_list                     FeedbackShown;
		std::vector<core::feedback_placement>   FeedbackPlacementsShown;
		std::vector<core::feedback_item_anchor> FeedbackAnchorsAsked;
		std::uint64_t                           FeedbackAskedFor = 0U;
		bool                                    FeedbackBuilt    = false;
		QLabel*                                 FeedbackCounts   = nullptr;
		QWidget*                                FeedbackItems    = nullptr;
		void                                    present_feedback_items();
		void                                    build_feedback_items(const core::feedback_list& aList);
		core::feedback_head                     FeedbackHeadShown;
		void                                    build_author_feedback_page();
		void                                    present_address_feedback_offer();
		void                                    present_author_feedback();
		void                                    open_feedback_tab();
		/// [[BPR-2653]]. Workflow's Feedback row, as the window knows it.
		[[nodiscard]] auto feedback_row_view() const -> local_draft_feedback_view;
		/// [[BPR-2634]]. The report's tab, the asks and an item's chat.
		void               close_feedback_report();
		[[nodiscard]] auto feedback_report_title() const -> QString;
		void               set_feedback_reading_limit(std::optional<std::uint32_t> aLimit);
		void               suggest_feedback(const std::string& aItem);
		void               suggest_all_feedback();
		/// [[BPR-2639]]. Performs `core::decide_feedback_report_tab` for the
		/// mode the window is in: the report's tab is Author's.
		void               settle_feedback_report_tab();
		[[nodiscard]] auto feedback_report_in_author() const -> bool;
		void               chat_feedback(const std::string& aItem);
		void               present_feedback_suggestions();
		QLabel*            FeedbackTitle            = nullptr;
		QPushButton*       FeedbackAddressAllButton = nullptr;
		QPushButton*       FeedbackCloseButton      = nullptr;
		/// [[BPR-2643]]. The undecided count, the way to the next of them,
		/// the item last gone to, and the page's Find.
		QLabel*           FeedbackUndecidedLabel      = nullptr;
		QPushButton*      FeedbackNextUndecidedButton = nullptr;
		QAction*          FeedbackNextUndecidedAction = nullptr;
		std::string       FeedbackUndecidedAt;
		report_page_find* FeedbackFind = nullptr;
		void              present_feedback_undecided();
		void              go_to_next_undecided();
		/// [[BPR-2683]]. Scrolls the report to an item's card and puts the
		/// keyboard on its disposition; false for an item with no card.
		auto go_to_feedback_item(const std::string& aItem) -> bool;
		/// [[BPR-2683]]. The item I am in, kept where it stands on the page
		/// while the report's cards are rebuilt (`build_feedback_items`).
		detail::kept_scroll_place* FeedbackPlace = nullptr;
		/// \brief Who Find's key belongs to now (`core::decide_find_key`).
		[[nodiscard]] auto find_key_owner() const -> core::find_key_owner;
		/// [[BPR-2639]], [[BPR-2644]]. What the window keeps of an Author
		/// document's tab (Feedback's report, the tour) across a leave of
		/// Author: the pull request or draft (`author_key`) whose tab was
		/// open when Author was left, whether it stood behind the code
		/// ([[BPR-2643]]) and where among the code's tabs; the close this
		/// window sent and the host has not yet published; and the guard
		/// against settling within a settle.
		struct author_tab_keeping
		{
			bool                                    Kept = false;
			QString                                 KeptFor;
			bool                                    KeptBehind = false;
			std::optional<core::document_tab_place> KeptPlace;
			std::optional<core::document_tab_id>    Closing;
			bool                                    Settling = false;
		};
		/// The two Author documents a tab can hold.
		enum class author_document : std::uint8_t {
			feedback_report,
			tour,
		};
		/// \brief Performs `core::decide_author_tab` for one Author
		/// document's tab, through the tab host.
		void                                         settle_author_tab(author_document aDocument);
		author_tab_keeping                           FeedbackReportKeeping;
		author_tab_keeping                           TourTabKeeping;
		std::vector<QWidget*>                        FeedbackMeasured;
		std::optional<std::uint32_t>                 FeedbackReadingLimit;
		bool                                         FeedbackReportShown = false;
		std::function<void(core::follow_up_subject)> FeedbackChatDispatch;
		void                                         follow_address_feedback();
		void                                         open_author_destination(const core::queue_item& aItem, author_destination aDestination);
		void                                         offer_babysat_folder(const core::queue_item& aItem);
		void                                         observe_babysat_feedback(bool aRunning);
		std::optional<core::pull_request_ref>        ConflictWanted;
		std::optional<core::babysat_workflow>        LastWorkflow;
		std::uint64_t                                DeliveredFeedbackRun = 0U;
		[[nodiscard]] auto                           feedback_tab_offered() const -> bool;
		std::map<QString, review_modality>           ModeLeftIn;
		QString                                      AuthorOpenedFor;
		QString                                      LocalOpenedFor;
		QString                                      AuthorFilePickedFor;
		QString                                      AuthorComparisonPickedFor;
		bool                                         AuthorPicking  = false;
		bool                                         AuthorApplying = false;
		/// Author's surface is the one applied.
		bool AuthorShown = false;
		/// The centre's Edit page holder and the draft's notice row holder.
		QWidget* LocalEditHolder   = nullptr;
		QWidget* LocalNoticeHolder = nullptr;
		/// [[BPR-2674]]. The window's Refresh for a local draft, and whether
		/// the Refresh action is enabled for it alone (no pull request's
		/// refresh is offered): the words it wore before are put back.
		std::function<void()> LocalRefreshDispatch;
		bool                  LocalRefreshLent = false;
		QString               LocalRefreshToolTip;
		QString               LocalRefreshStatusTip;
		void                  apply_local_refresh_offer();
		/// [[BPR-2677]]. The notice over Author's diff, shown only while
		/// `core::decide_author_source` names one.
		qt::author_source_notice_view* AuthorSource = nullptr;
		/// [[BPR-2674]]. Whether the diff viewer shows the worktree's own
		/// comparison (the file on disk on the right) rather than the draft's
		/// captured one: `core::decide_author_diff`.
		[[nodiscard]] auto local_disk_shown() const -> bool;
		void               build_author_source();
		void               present_author_source();
		/// [[BPR-2679]]. The band over the code while a tour stop's new lines
		/// are picked (`review_tour_editor::picking_lines`): which stop, what
		/// to do, what is selected, Use these lines and Cancel, in
		/// `core::plan_tour_line_pick`'s words. The host says where the
		/// code's selection is in the pull request.
		qt::tour_line_pick_band*                                    TourLinePick = nullptr;
		std::function<std::optional<core::tour_code_destination>()> TourLinePickSource;
		void                                                        build_tour_line_pick();
		void                                                        present_tour_line_pick();
		void                                                        use_tour_line_pick();
		/// Home variant 1: the Open row, where Prepare Pull Request… stands.
		QHBoxLayout*                                     HomePrepareSlot           = nullptr;
		bool                                             LocalDraftShown           = false;
		QWidget*                                         HomeAuthor                = nullptr;
		QPushButton*                                     HomePrepare               = nullptr;
		QWidget*                                         HomeDrafts                = nullptr;
		QListWidget*                                     HomeDraftsList            = nullptr;
		QAction*                                         HomeOpenPreparationAction = nullptr;
		application::local_draft_home_projection         DraftHome;
		std::function<void()>                            PrepareDispatch;
		std::function<void(const core::local_draft_id&)> ResumeDraftDispatch;
		bool                                             StripHome     = false;
		bool                                             HomeRequested = false;
		bool                                             HomeFocused   = false;
		/// [[BPR-1134]]. The right tray: its tabs, their pages, and the
		/// Comments tab's column, tool and count. ConversationScroll is the
		/// agent's legacy hidden column.
		QTabBar*        TrayTabs             = nullptr;
		QStackedWidget* TrayPages            = nullptr;
		QScrollArea*    CommentsScroll       = nullptr;
		QToolButton*    NextNewCommentButton = nullptr;
		QWidget*        DefectRow            = nullptr;
		QWidget*        CommentsTools        = nullptr;
		/// The Tour tab's holder: the follower, the tour's chats or the
		/// author's invitation (RFC-BPR-0133).
		QWidget* TourHolder = nullptr;
		/// [[BPR-1781]]. The homes in Review's tray of what Overview's drawer
		/// borrows: the conversation panel and the agent's page. While
		/// Overview shows they are in its holders.
		QWidget*              ConversationHome     = nullptr;
		QWidget*              AgentHome            = nullptr;
		QWidget*              AgentBody            = nullptr;
		bool                  ConversationTabsLent = false;
		std::function<void()> TourStartDispatch;
		/// [[BPR-1806]].
		std::function<void(const std::string&, const core::published_tour_stop&)> TourStopDispatch;
		void                                                                      refresh_tour_open_offer();
		void                                                                      lend_conversation_tabs(bool aToOverview);
		void                                                                      refresh_overview_tour();
		void                                                                      follow_overview_tour(overview_tour_gesture aGesture);
		/// \brief [[BPR-1781]]. Opens the pull request's conversation on
		/// Overview, and the comment `aIdentity` in it when one is named.
		void open_pull_request_conversation(const std::string& aIdentity);
		/// RFC-BPR-0133. The tour's tab: where its document stands, whether it
		/// is in front, and what the drawer's Tour tab says meanwhile.
		QWidget* TourDocument = nullptr;
		bool     TourShown    = false;
		/// RFC-BPR-0133 ([[BPR-2447]]). Beside the tour's tab the drawer's Tour
		/// tab holds the tour's chats, in the pages a report's chats have: how
		/// to start one, a row for each part with a chat, or the one chat.
		report_chats_drawer* TourChats = nullptr;
		/// How many of each part's answers were seen, by the part's key
		/// (`core::tour_chat_key`), for the tour these chats are about.
		std::map<std::string, std::size_t> TourChatSeen;
		std::optional<core::tour_owner>    TourChatSeenFor;
		void                               refresh_tour_chats();
		void                               show_tour_drawer_tab();
		/// [[BPR-2458]]. The part whose chat was open when the tour's tab
		/// left the front: it is open again when the tab is back.
		std::optional<core::tour_thread> TourChatLeftOpen;
		bool                             TourChatReturning = false;
		/// RFC-BPR-0133 ([[BPR-2448]]). What the Tour tab holds, and the
		/// invitation it shows the author who has no tour. Until a pull
		/// request's tour is first decided the tab stands as it is built, on
		/// the follower: a window with nothing to decide from keeps its tab.
		QWidget*                  TourInvitation = nullptr;
		core::tour_drawer_content TourContent    = core::tour_drawer_content::follower;
		core::overview_tour_kind  TourKind       = core::overview_tour_kind::hidden;
		void                      apply_tour_drawer_content();
		void                      show_followed_stop();
		/// \brief RFC-BPR-0133, as built. In a local draft, showing the
		/// draft's code closes the tour's tab and the drawer follows the
		/// tour. [[BPR-2642]]: the file shown has a tab of its own.
		/// [[BPR-2643]]: Feedback's report stays beside it; the tour's tab is
		/// unchanged.
		void close_local_tour_tab();
		/// \brief [[BPR-2644]]. The tour's tab is Author's, as Feedback's
		/// report is: it leaves the strip when the window leaves Author and
		/// is back where it stood when the window returns, if it was open.
		void settle_tour_tab();
		/// RFC-BPR-0133 ([[BPR-2449]]). Tour writing is the author's: the
		/// entry points exist for them alone.
		void apply_tour_authoring();
		/// The pull request's tour, at `aStop`: the tour's tab for its
		/// writer, the follower for anyone else.
		void go_to_tour_stop(core::tour_stop_id aStop);
		void apply_tour_surface(bool aShown);
		void wire_tour_surfaces();
		/// [[BPR-2051]]. The footer's setup state, from the Agent tab's setup.
		void present_agent_footer_setup();
		/// \brief [[RFC-BPR-0105]]. A pull request opened in this window
		/// starts on the default review surface: the tour's side chat and
		/// page closed, and the drawers on the tabs the core decides
		/// (`core::decide_review_open_tabs`, [[BPR-2505]]: Overview's Status
		/// and the tray's Comments). Filters, drawer widths and collapsed
		/// states, sessions and drafts are kept.
		void reset_review_surface();
		/// [[BPR-2505]]. Puts the drawers on `aTabs` for an opening: the tray
		/// on its Code tab where the drawer has it, Overview's drawer on its
		/// Overview tab, without opening a collapsed drawer.
		void open_drawers_on(const core::review_open_tabs& aTabs);
		/// [[BPR-1594]]. The Agent tab, and its keys.
		agent_tab_view* AgentTab        = nullptr;
		agent_footer*   AgentFooter     = nullptr;
		QAction*        OpenAgentAction = nullptr;
		QAction*        AskAgentAction  = nullptr;
		/// [[BPR-1594]]. Opens the drawer on the Agent tab; with \p aAsk, the
		/// selected lines go with the question and the keyboard goes to it.
		void show_agent(bool aAsk);
		/// [[BPR-1592]]. A note on another file, opened once its file shows.
		std::optional<std::uint64_t> PendingNoteOpen;
		/// RFC-BPR-0127 ([[BPR-2159]]). Make Draft once the pending Local
		/// comment is open in its file.
		bool PendingLocalMakeDraft = false;
		/// Go to comment (`open_local_comment`): the pending Local comment
		/// arrives in Comments, whole in the drawer and holding the keyboard;
		/// and it was asked for with a report in front, so it waits for its
		/// file's tab as a draft gone to does.
		bool PendingLocalArrives    = false;
		bool PendingLocalFromReport = false;
		/// Whether a file's tab is in front with its own reading restored: a
		/// tab made active is given back the line it remembered, and what is
		/// chosen before that is given up to it.
		[[nodiscard]] auto file_tab_settled() const -> bool;
		/// Owner look v004. A line a link asked for, selected once its file's
		/// comparison is shown and measured; tried again until then, ten seconds at most.
		struct pending_line_go
		{
			core::file_identity File;
			core::diff_side     Side = core::diff_side::right;
			std::uint32_t       Line = 0U;
			/// Zero-based last line of a range; equal to `Line` for one line.
			std::uint32_t Last  = 0U;
			int           Tries = 0;
		};
		std::optional<pending_line_go> PendingLineGo;
		void                           resume_line_go();
		/// Owner look v006. The Agent tab's suggestions, read once the
		/// selection gesture that changed them has finished.
		QTimer* AgentSuggestionsTimer = nullptr;
		void    schedule_agent_suggestions();
		/// [[BPR-1592]]. The tray's header, whose width decides whether its
		/// tabs show their names.
		QWidget* TrayHeader = nullptr;
		/// [[BPR-2458]]. The drawer's tabs follow the document tab in front
		/// (owner, 2026-12-01: "the drawer's tabs need to get swapped out
		/// depending on which document tab is active"). `DrawerTabs` is what
		/// the core decided last; `CodeDrawerTab` is the tab the code's
		/// context was last turned to in the tray's header, which comes back
		/// when a file's tab does (Author's own header keeps its own).
		core::drawer_tabs  DrawerTabs;
		core::drawer_tab   CodeDrawerTab      = core::drawer_tab::comments;
		bool               DrawerTabsApplying = false;
		[[nodiscard]] auto drawer_tab_facts_now() const -> core::drawer_tab_facts;
		/// The tray tab at a place in its row, and a tab's place (-1: the
		/// tray's row has no such tab).
		[[nodiscard]] auto drawer_tab_at(int aIndex) const noexcept -> core::drawer_tab;
		/// Asks the core and swaps the drawer's tabs: which header the
		/// drawer wears, which tabs it has and which one is in front.
		void apply_drawer_tabs();
		/// The tray's tab changed: routed by the core, then presented.
		void tray_tab_changed(int aIndex);
		/// The tray's page, tools and marks for the tab now in front.
		void present_tray_tab(int aIndex);
		void turn_drawer_to(core::drawer_tab aTab);
		void remember_code_drawer_tab(core::drawer_tab aTab);
		/// A gesture asked for a tab of the code's: a file's tab comes in front.
		void leave_document_for_code(core::drawer_tab aTab);
		/// [[BPR-1684]]. Every tab's name while the row has room for
		/// them; then the open tab's glyph and name and the others' glyphs;
		/// then glyphs only. A tab without its name says it in its tooltip.
		void fit_tray_tabs(bool aRepaint = false);
		/// RFC-BPR-0127. Opens one Local comment's card in Comments.
		void show_private_note(std::uint64_t aId);
		/// [[BPR-1592]]. Opens a note waiting for its file once it shows.
		void resume_private_note_open();
		/// RFC-BPR-0127. Delete on my Local comment, once asked.
		void                           confirm_delete_local(const std::string& aIdentity);
		QPointer<destructive_question> DeleteLocalConfirmation;
		void                           open_local_elsewhere(const std::string& aIdentity);
		QWidget*                       TrayCommentsCount = nullptr;

		/// RFC-BPR-0145 AC07 ([[BPR-2573]]). The replies view: what the read
		/// says, the view shown, the sheet over the window and its backdrop,
		/// Feedback's button, the dispatch and Discard's question.
		replies_context    RepliesContext;
		core::replies_view RepliesShown;
		QWidget*           RepliesOverlay        = nullptr;
		replies_sheet*     RepliesSheet          = nullptr;
		QPushButton*       FeedbackRepliesButton = nullptr;
		// RFC-BPR-0123 ([[BPR-2108]]). Evaluate feedback.
		prepared_answer_mark*                    FeedbackPrepared        = nullptr;
		QLabel*                                  FeedbackEvaluationLine  = nullptr;
		QPushButton*                             FeedbackAcceptAllButton = nullptr;
		std::optional<core::feedback_evaluation> FeedbackEvaluationShown;
		void                                     present_feedback_evaluation(bool aOurs);
		// RFC-BPR-0123 ([[BPR-2109]]). Fix accepted items and Check the fix.
		QPushButton*                         FeedbackFixButton      = nullptr;
		QPushButton*                         FeedbackCheckAllButton = nullptr;
		local_change_card*                   FeedbackChangeCard     = nullptr;
		local_change_card_dispatch           FeedbackChangeDispatch;
		application::local_change_projection FeedbackFixShown;
		bool                                 FeedbackFixAvailable = false;
		QString                              FeedbackFixWhy;
		/// [[BPR-2664]]. What the host says of a fix run's availability,
		/// before the branch's standing is counted: a branch its pull
		/// request is ahead of starts no run (`core::decide_feedback_recovery`).
		bool                    FeedbackFixHostAvailable = false;
		QString                 FeedbackFixHostWhy;
		core::feedback_recovery FeedbackRecoveryShown;
		/// [[BPR-2677]]. Fetch and Update is the recovery's step and can run in
		/// this worktree, whether or not something else is running now.
		bool FeedbackUpdatePossible = false;
		/// Fetch and Update in the report's head, what its last press came
		/// to, and the run's result above its changes.
		QPushButton* FeedbackUpdateButton  = nullptr;
		QLabel*      FeedbackUpdateOutcome = nullptr;
		QLabel*      FeedbackProduct       = nullptr;
		/// A press of Fetch and Update is with the host: when it ends,
		/// GitHub's branch and the worktree are read again.
		bool FeedbackUpdatePressed = false;
		void present_feedback_recovery();
		void present_feedback_product();
		void update_feedback_worktree();
		/// The run's result as the report and its session say it; none
		/// unless a feedback fix run ended on the draft shown.
		[[nodiscard]] auto feedback_product_shown() const -> std::optional<core::feedback_run_product>;
		/// What the draft keeps of its last fix run, when the host holds no
		/// run of it: the result is not lost with the run's card.
		[[nodiscard]] auto                       feedback_product_kept() const -> std::optional<core::feedback_run_product>;
		std::optional<core::feedback_fix_record> FeedbackFixRecordShown;
		void                                     fix_feedback(std::vector<std::string> aItems);
		void                                     check_feedback(std::vector<std::string> aItems);
		void                                     present_feedback_fix_controls();
		/// [[BPR-2663]]. Stop, from the report's row and from the Changes
		/// session's chat: a fix run stops where it is, a question ends, and
		/// nothing is drafted after a stopped run.
		void               stop_feedback_agent();
		[[nodiscard]] auto feedback_item_words(const std::string& aItem) const -> QString;
		// RFC-BPR-0123 ([[BPR-2110]]). Draft replies, and Implement's wait for
		// its fix run's report (the record's run before it started).
		QPushButton*                 FeedbackDraftRepliesButton = nullptr;
		feedback_reply_dispatch      FeedbackReplyDispatch;
		std::optional<std::uint64_t> FeedbackImplementPending;
		// RFC-BPR-0145 ([[BPR-2572]]). Iterate… on the result waits for its
		// run's report (the record's run before it started) and the items I
		// selected, then redrafts the replies it affected; a redraft's
		// replies take the place of the agent's earlier ones.
		struct feedback_redraft
		{
			std::uint64_t            Run = 0U;
			std::vector<std::string> Selected;
		};
		std::optional<feedback_redraft> FeedbackRedraftPending;
		// RFC-BPR-0124 ([[BPR-2112]]). The response: its part on the result
		// page, the press, the dispatches, the response pressed and the
		// author's ticks and commit words.
		enum class feedback_response_phase : std::uint8_t {
			none,
			committing,
			pushing,
			checking,
			github,
		};
		QWidget*                                      FeedbackResponsePart        = nullptr;
		QLabel*                                       FeedbackResponseHeading     = nullptr;
		QWidget*                                      FeedbackResponseCommit      = nullptr;
		QLineEdit*                                    FeedbackResponseSubject     = nullptr;
		QPlainTextEdit*                               FeedbackResponseDescription = nullptr;
		QLabel*                                       FeedbackResponseFiles       = nullptr;
		QLabel*                                       FeedbackResponsePush        = nullptr;
		QWidget*                                      FeedbackResponseLines       = nullptr;
		QLabel*                                       FeedbackResponseNote        = nullptr;
		QPushButton*                                  FeedbackRespondButton       = nullptr;
		feedback_response_local                       FeedbackResponseLocal;
		feedback_response_github                      FeedbackResponseGitHub;
		std::optional<core::feedback_response_record> FeedbackResponse;
		std::vector<std::string>                      FeedbackResolveTicked;
		std::optional<std::vector<std::string>>       FeedbackRerequestTicked;
		std::uint64_t                                 FeedbackResponseSuggestion  = 0U;
		bool                                          FeedbackResponseWordsEdited = false;
		feedback_response_phase                       FeedbackResponsePhase       = feedback_response_phase::none;
		bool                                          FeedbackResponseLocalRan    = false;
		std::optional<core::git_commit_oid>           FeedbackResponseHeadBefore;
		bool                                          FeedbackResponseNewPress = false;
		QString                                       FeedbackResponseWords;
		std::string                                   FeedbackResponseLinesShown;
		void                                          build_feedback_response(QVBoxLayout& aList, QWidget& aContent);
		void                                          present_feedback_response();
		void                                          advance_feedback_response();
		void                                          run_feedback_response_step(std::size_t aStep);
		void                                          perform_feedback_response_step(std::size_t aStep, bool aChecked);
		std::string                                   FeedbackResponseDraft;
		std::string                                   FeedbackManualHead;
		std::vector<std::string>                      FeedbackManualFiles;
		void                                          settle_feedback_response(std::size_t aStep, core::response_outcome aOutcome, std::string aWhy, std::string aMade = { });
		void                                          follow_feedback_response_local();
		[[nodiscard]] auto                            feedback_response_answer_for(std::size_t aStep) -> feedback_response_answer;
		[[nodiscard]] auto                            feedback_manual_files() const -> bool;
		bool                                          FeedbackRepliesReplace = false;
		void                                          iterate_feedback_result();
		void                                          redraft_feedback_replies(const std::vector<std::string>& aSelected);
		std::vector<std::string>                      FeedbackReviewsAnswered;
		// RFC-BPR-0145 ([[BPR-2571]]). The stages and their decisions.
		QLabel*      FeedbackStages             = nullptr;
		QToolButton* FeedbackAddressButton      = nullptr;
		QAction*     FeedbackWithoutAgentAction = nullptr;
		QPushButton* FeedbackIterateButton      = nullptr;
		QPushButton* FeedbackImplementButton    = nullptr;
		/// [[BPR-2683]]. Implement as decided, its reason line and the line's action.
		core::feedback_implement FeedbackImplementShown;
		QWidget*                 FeedbackImplementWhyRow = nullptr;
		QLabel*                  FeedbackImplementWhy    = nullptr;
		QPushButton*             FeedbackImplementGo     = nullptr;
		void                     present_feedback_implement();
		QPushButton*             FeedbackStopButton         = nullptr;
		QWidget*                 FeedbackIterateRow         = nullptr;
		QLineEdit*               FeedbackIterateField       = nullptr;
		QLabel*                  FeedbackIterateAbout       = nullptr;
		QAction*                 AddressFeedbackPlainAction = nullptr;
		core::feedback_stage     FeedbackStageShown         = core::feedback_stage::feedback;
		bool                     FeedbackOurs               = false;
		std::vector<std::string> FeedbackSelected;
		/// [[BPR-2607]]. The cards were built with a face that selects
		/// (while an agent can be asked).
		bool FeedbackSelectable = false;
		/// [[BPR-2607]]. The stage's rail, beside its name.
		QWidget* FeedbackStageRail = nullptr;
		/// Only an agent press waits for evaluation. Its target survives
		/// opening the worktree, and cannot follow the user into another draft.
		std::optional<core::local_draft_association>               FeedbackEvaluationWanted;
		void                                                       press_address_feedback(bool aWithoutAgent);
		void                                                       send_feedback_iteration();
		void                                                       present_feedback_stage(bool aOurs);
		std::function<void(core::revisioned_review_draft_command)> RepliesDispatch;
		QPointer<destructive_question>                             DiscardListedReply;
		void                                                       build_replies();
		void                                                       present_replies();
		void                                                       place_replies();
		void                                                       act_on_listed_reply(core::review_draft_id aDraft, std::optional<std::string> aWords, std::optional<bool> aHeldBack, bool aDiscard);

		/// The Home button is the way back to the review behind Home.
		bool HomeActionReturns = false;

		/// [[BPR-0775]]. Where focus was in the review when Home covered it.
		QPointer<QWidget> FocusBeforeHome;
		QAction*          HomeAction           = nullptr;
		QVBoxLayout*      HomeColumn           = nullptr;
		QHBoxLayout*      HomeSetupRow         = nullptr;
		QWidget*          QueueSurface         = nullptr;
		QVBoxLayout*      DrawerTopColumn      = nullptr;
		QStackedWidget*   CentralStack         = nullptr;
		bool              ModalityChosen       = false;
		std::size_t       ReviewThreadTotal    = 0U;
		QAction*          IdentityAction       = nullptr;
		QAction*          ChangePositionAction = nullptr;
		QAction*          FilePositionAction   = nullptr;
		QString           IdentityText;
		QString           IdentityOwner;
		QString           IdentityRepository;
		QString           IdentityNumber;
		/// \brief [[BPR-1842]]. The title row's name for a pull request still
		/// loading, from GitHub's first answer: shown until the review is
		/// accepted or the read ends, never compared as the open one.
		struct loading_identity
		{
			QString Text;
			QString Owner;
			QString Repository;
			QString Number;
			/// [[BPR-1864]]. The title alone, for the window's title.
			QString Title;
			/// [[BPR-1852]]. GitHub's first answer named an open draft.
			bool Draft = false;
		};
		std::optional<loading_identity> LoadingIdentity;
		/// [[BPR-2216]]. What the status bar says the pull request's read is on;
		/// the Updates line does not repeat it.
		QString ReadWording;
		/// [[BPR-2216]]. The Home row the last open was asked from.
		std::optional<core::home_open_listed> ListedOpen;
		/// [[BPR-2216]]. The Active review card stood for an opening, not a review.
		bool LandingFromOpening = false;
		/// [[BPR-1852]]. The accepted pull request is an open draft, as the
		/// title row's chip shows it; its chip and the menu's draft-state action.
		bool                                          IdentityDraft        = false;
		draft_state_chip*                             StripDraftChip       = nullptr;
		QAction*                                      StripDraftChipAction = nullptr;
		QAction*                                      DraftStateAction     = nullptr;
		std::optional<core::draft_state_change>       DraftStateOffer;
		std::function<void(core::draft_state_change)> DraftStateDispatch;
		QMenuBar*                                     PrimaryMenuBar       = nullptr;
		QMenu*                                        ViewMenu             = nullptr;
		QMenu*                                        ProfilesMenu         = nullptr;
		QAction*                                      NewBprWindowAction   = nullptr;
		QAction*                                      ManageProfilesAction = nullptr;
		QAction*                                      QuitProfilesAction   = nullptr;
		std::map<core::bpr_profile_id, QAction*>      ProfileActions;
		core::bpr_profile_id                          CurrentBprProfile;
		application::profile_management_dispatch      ProfileManagementDispatch;
		std::function<void()>                         ManageProfiles;
		std::function<void()>                         QuitProfiles;
		/// [[BPR-0777]]. RFC-BPR-0033 B3 reports a profile refusal in the window that
		/// has one, so these carry it in the Profiles menu beside the status line.
		QAction*                                               ProfileStatusAction    = nullptr;
		QAction*                                               ProfileStatusSeparator = nullptr;
		std::optional<application::profile_management_failure> ProfileFailure;

		QAction* LineNumbersAction = nullptr;
		QAction* OnePaneAction     = nullptr;
		/// Owner, 2026-11-12: the review bar's view picker.
		view_picker* ReviewViewPicker = nullptr;
		/// [[BPR-1336]]. The zoom commands, their sink, and the accepted code record.
		QAction*                                  ZoomInAction     = nullptr;
		QAction*                                  ZoomOutAction    = nullptr;
		QAction*                                  ActualSizeAction = nullptr;
		std::function<void(core::code_zoom_step)> CodeZoomDispatch;
		std::function<void()>                     HeaderSourceDispatch;
		QAction*                                  HeaderSourceAction = nullptr;
		QAction*                                  GoToLineAction     = nullptr;
		std::function<void()>                     RefreshGoToLineDialog;
		QColor                                    GoToLineLeftFill;
		QColor                                    GoToLineRightFill;
		QColor                                    GoToLineInk;
		std::array<QAction*, 3>                   SourceFindActions{ };
		/// [[BPR-2672]]. View > Find > Find and Replace: the Edit view's file.
		QAction*                                 SourceReplaceAction = nullptr;
		std::array<QAction*, 3>                  SourceFilesActions{ };
		source_search_panel*                     SearchPanel    = nullptr;
		QTabWidget*                              FileSearchTabs = nullptr;
		std::function<void(source_find_gesture)> PrSearchDispatch;
		bool                                     SearchWasCollapsed = false;
		int                                      SearchPreviousTab  = 0;
		void                                     update_source_find_actions();
		std::optional<core::code_font_settings>  CodeZoom;
		void                                     dispatch_code_zoom(core::code_zoom_step aStep);
		void                                     apply_code_zoom();
		/// The text zoom's sink, the accepted interface record, and the pill
		/// that reports a step over the text it scaled.
		std::function<void(core::zoom_step)>  TextZoomDispatch;
		std::optional<core::ui_font_settings> TextZoom;
		QWidget*                              TextZoomIndicator      = nullptr;
		QTimer*                               TextZoomIndicatorTimer = nullptr;
		/// A command's step, to the zoom `zoom_target` names.
		void dispatch_zoom(core::zoom_step aStep);
		void dispatch_text_zoom(core::zoom_step aStep);
		/// What \p aWidget reads as, for zooming: in a conversation or
		/// report, in the comparison, or neither.
		[[nodiscard]] auto zoom_place_of(const QWidget* aWidget) const -> core::zoom_place;
		/// [[BPR-2459]]. Whether the text zoom the commands step is the tour's
		/// tab's: the keyboard in it, or the tab in front with the keyboard
		/// nowhere that decides.
		[[nodiscard]] auto text_zoom_scales_the_tour() const -> bool;
		/// The text the zoom commands scale now, to show the indicator over.
		[[nodiscard]] auto text_zoom_anchor() const -> QWidget*;
		void               show_text_zoom(std::uint32_t aPercent);

		std::function<void(std::optional<core::workbench_command_id>)> ReviewNavigationDispatch;
		/// [[BPR-1334]]. View > Line Details.
		QAction* LineDetailsAction = nullptr;
		/// [[BPR-1295]]. Hide Drawers, and the filter by which an editable
		/// multi-line editor keeps its key.
		QAction* ToggleDrawersAction = nullptr;
		QObject* EditorKeyYield      = nullptr;
		/// [[BPR-1536]]. Whether the keyboard was last in a widget that takes
		/// typed text, and the menu-bar keys lifted while it is.
		bool                                                           TypingFocus = false;
		std::vector<std::pair<QPointer<QAction>, QList<QKeySequence>>> LiftedOptionKeys;
		QAction*                                                       ReviewDetailsAction = nullptr;
		QToolButton*                                                   AcceptFileButton    = nullptr;
		/// [[BPR-1578]]. The review bar's progress track and its two steps.
		progress_track*                                  ProgressTrack        = nullptr;
		QToolButton*                                     SeenStepButton       = nullptr;
		QToolButton*                                     ReadStepButton       = nullptr;
		QToolButton*                                     ReviewControlsButton = nullptr;
		QMenu*                                           ReviewControlsMenu   = nullptr;
		QWidget*                                         ToolbarSpacer        = nullptr;
		QLabel*                                          StatusLabel          = nullptr;
		QWidget*                                         ReviewSurface        = nullptr;
		std::optional<application::github_read_progress> ReadProgress;
		workbench_central_splitter*                      CentralSplitter = nullptr;
		pending_panes                                    PendingPanes;
		/// [[BPR-1575]]. Both refreshes and what their presentation holds.
		core::refresh_state                          PullRefresh;
		core::refresh_state                          HomeRefresh;
		core::pull_request_refresh_observation       RefreshBaseline;
		core::pull_request_refresh_observation       RefreshLatest;
		std::optional<core::pull_request_read_delta> RefreshEnded;
		std::optional<core::provider_snapshot_id>    RefreshSnapshot;
		std::optional<std::uint32_t>                 RefreshRetryAfter;
		std::vector<core::pull_request_ref>          HomeRefs;
		std::vector<core::pull_request_ref>          HomeBaseline;
		std::optional<core::refresh_cause>           AutomaticRefreshCause;
		bool                                         RefreshReadSeen = false;
		std::optional<core::refresh_changes>         ElsewhereChanges;
		/// [[BPR-2502]]. Checks an unreachable account again by itself.
		QTimer*                                                      AccountRecheckTimer = nullptr;
		QTimer*                                                      HomeSlowTimer       = nullptr;
		bool                                                         HomeRefreshAsked    = false;
		bool                                                         PullSettledCue      = false;
		bool                                                         HomeSettledCue      = false;
		int                                                          RefreshFrame        = 0;
		QTimer*                                                      RefreshFrames       = nullptr;
		QTimer*                                                      PullCueTimer        = nullptr;
		QTimer*                                                      HomeCueTimer        = nullptr;
		QTimer*                                                      RefreshAgeTimer     = nullptr;
		QTimer*                                                      RefreshSlowTimer    = nullptr;
		refresh_note*                                                RefreshNote         = nullptr;
		QLabel*                                                      RefreshFreshness    = nullptr;
		bool                                                         PendingHighContrast = false;
		QColor                                                       PendingFailureInk;
		QWidget*                                                     CentreSurface     = nullptr;
		diff_workbench*                                              ComparisonSurface = nullptr;
		pull_request_overview_page*                                  OverviewPage      = nullptr;
		std::optional<application::pull_request_overview_projection> PresentedOverview;
		/// [[BPR-0972]]. The presented overview's first row for each path.
		std::unordered_map<std::string, std::size_t> PresentedOverviewRows;
		bool                                         OverviewFileFactsDirty = true;
		QStackedWidget*                              CentreStack            = nullptr;
		QWidget*                                     ComparisonPage         = nullptr;
		QWidget*                                     DiscussPage            = nullptr;
		/// [[BPR-1293]]. Threads' page and its finder.
		QWidget*             ThreadsPage       = nullptr;
		conversation_finder* Finder            = nullptr;
		QAction*             ShowThreadsAction = nullptr;
		/// [[BPR-1581]]. ⌥⌘3 and ⌥⌘2.
		QAction* ShowInDiscussAction = nullptr;
		QAction* ShowInReviewAction  = nullptr;
		/// The modality and layout List was entered from by ⌘J or an entry,
		/// and where focus was.
		std::optional<review_modality> ThreadsReturn;
		core::discuss_layout           ThreadsReturnLayout = core::discuss_layout::cards;
		QPointer<QWidget>              ThreadsReturnFocus;
		/// RFC-BPR-0146 ([[BPR-2576]]). The layout Discuss shows; the one
		/// remembered is `ViewFilters.Discuss.Layout`.
		core::discuss_layout DiscussShowing = core::discuss_layout::cards;
		/// The layout the next entry into Discuss shows; Cards when unset.
		std::optional<core::discuss_layout> EnteringLayout;
		/// List shows for a look that Esc ends; ⌘J or the switch ends it in
		/// Cards.
		bool Finding = false;
		/// Whether List's search takes the keyboard when List shows.
		bool ListFocusSearch = true;
		/// Owner amendment, 2026-12-09 ("the top bar im talking about is the
		/// one for cards and tree under discuss"): Discuss has one bar, the
		/// very widget in both layouts, with one Tree | Cards switch and
		/// Overview's Collapse all and Expand all beside it.
		discuss_layout_switch* DiscussLayoutSwitch = nullptr;
		expansion_buttons*     DiscussExpansion    = nullptr;
		/// Moves the one bar to the layout shown.
		void place_discuss_bar();
		/// Command-F on Home's filter, Discuss's Find a thread or the file's Find.
		void place_find_key(bool aHome);
		/// Tree lists what Cards' filters on the bar leave, and Cards what
		/// Tree's Find, Label and Show leave.
		void sync_discuss_filters();
		bool SyncingDiscussFilters = false;
		/// Command-F: Discuss's Find a thread while Discuss shows.
		QAction* DiscussFindAction = nullptr;
		/// A pick waiting for its file's comparison to show the thread.
		struct conversation_pick
		{
			std::string                                 Thread;
			std::string                                 Post;
			core::file_identity                         File{ };
			std::optional<core::file_comparison_digest> Before;
			/// [[BPR-1581]]. The notes take the keyboard once it opens.
			bool Focus = false;
		};
		std::optional<conversation_pick> PendingPick;
		/// [[BPR-1345]] v002. A pending comment waiting for its file's
		/// comparison.
		struct pending_comment_pick
		{
			core::file_identity                         File{ };
			core::diff_side                             Side = core::diff_side::right;
			std::uint32_t                               Line = 0U;
			std::optional<core::file_comparison_digest> Before;
			/// [[BPR-1590]] v003. The draft to open once the line shows, and where.
			std::optional<core::review_draft_id> Draft;
			core::workbench_thread_destination   Destination = core::workbench_thread_destination::review;
			/// Asked for with a report in front: the file's tab comes in
			/// front first, and its own reading is restored before the line
			/// is chosen.
			bool FromReport = false;
		};
		std::optional<pending_comment_pick> PendingCommentPick;
		/// [[BPR-1590]] v003. Opens the picked draft where it was asked for.
		void finish_pending_comment_pick(const pending_comment_pick& aPick);
		/// [[BPR-1590]] v003. A picked draft whose line is chosen, waiting for
		/// the workflow to bring it into the drawer.
		std::optional<pending_comment_pick> PendingCommentOpen;
		/// [[BPR-1590]] v003. Opens the waiting draft once the drawer holds it;
		/// drops it once another file shows.
		void resume_pending_comment_open();
		/// [[BPR-1356]]. Discuss's notice says which filters a Threads pick
		/// cleared, until the reviewer changes one or picks again.
		bool ThreadsRevealNotice = false;
		/// [[BPR-1740]]. The notice says why a reply was refused. It
		/// stayed after the thread opened in Review, and said the reviewer
		/// was not in the code while they were.
		bool         ReplyRefusalShown  = false;
		QVBoxLayout* ConversationLayout = nullptr;
		QScrollArea* ComposeReviewPage  = nullptr;
		/// [[BPR-1590]]. Finish your review over the surface, and whether it is
		/// open; the review composer lives in it or in the expanded page.
		compose_review_sheet* ReviewSheet     = nullptr;
		bool                  ReviewSheetOpen = false;
		/// Set while Expand opens the review as a page.
		bool              ExpandingReviewSheet = false;
		QPointer<QWidget> SheetReturnFocus;
		/// [[BPR-1590]]. Moves the review composer into the sheet or into the
		/// expanded page, keeping its scroll position.
		void move_review_composer(bool aToSheet);
		void place_review_sheet();
		/// [[BPR-1590]] v002. Centres the expanded review's column, and says
		/// which pull request it is for and how its rows reveal their lines.
		void              centre_review_page();
		void              present_review_context(bool aInSheet);
		QScrollArea*      ComposeInlinePage = nullptr;
		QWidget*          CompositionPage   = nullptr;
		QPointer<QWidget> CompositionReturnFocus;
		/// [[BPR-1212]]. Discuss's composer column, which shows one of the
		/// two composition pages beside the conversations.
		QWidget* DiscussComposer = nullptr;
		/// [[BPR-1212]]. The draft excerpt above Discuss's inline composer.
		QWidget* DraftExcerpt = nullptr;
		/// [[BPR-1212]]. Where the full composer returns to, and whether the
		/// draft goes back to the drawer, writing, at its caret.
		std::optional<review_modality> CompositionReturnModality;
		bool                           CompositionReturnsToDrawer = false;
		int                            CompositionCaret           = -1;
		/// [[BPR-1212]]. A new comment waiting for the drawer to open, and
		/// whether it is a suggested change.
		std::optional<bool> PendingDraft;
		/// [[BPR-1212]]. A comment on the selected lines waiting for the
		/// draft on its last line: the range's first line, and whether it is
		/// a suggested change.
		struct pending_line_comment
		{
			core::source_line_ref        Anchor;
			std::optional<std::uint32_t> StartLine;
			bool                         Suggestion = false;
		};
		std::optional<pending_line_comment> PendingLineComment;
		/// [[RFC-BPR-0090]]. The drawer draft whose suggestion is written in
		/// the head pane: its lines, the head's own text of them, and the
		/// reviewer's words, which the drawer field holds while the block
		/// lives in the code. It stays linked after the edit closes, for as
		/// long as the drawer writes that draft, so the block never moves into
		/// the field (owner, Q5).
		struct pane_suggestion
		{
			core::source_line_ref        Anchor;
			std::optional<std::uint32_t> StartLine;
			std::vector<core::text_line> Original;
			QString                      Prose;
			/// The words held a suggestion block of their own when the edit opened.
			bool OwnBlock = false;
			/// The head pane's edit is open.
			bool Open = false;
			/// RFC-BPR-0118. The agent's change is in the edit and not in the
			/// draft: the body keeps `Kept`, the lines before it, until Keep.
			bool                         Proposed = false;
			std::vector<core::text_line> Kept;
		};
		std::optional<pane_suggestion> PaneSuggestion;
		/// [[RFC-BPR-0090]]. Suggestions GitHub cannot apply where they go, by
		/// draft, as the window last planned them: why, Convert's words and
		/// the text Convert writes. Finish your review holds them back.
		struct held_suggestion
		{
			QString     Reason;
			QString     Convert;
			std::string Body;
		};
		std::map<core::review_draft_id, held_suggestion> HeldSuggestions;
		/// A held draft Finish your review asked to convert, once it shows.
		std::optional<core::review_draft_id> PendingConvert;
		/// [[BPR-1735]]. The Whole PR diff's placement of the selected line,
		/// the review's comments GitHub cannot place, and the one Finish your
		/// review asked to publish as a file comment, once it shows placed.
		std::optional<filtered_comment_presentation>                WholeDiffPlacement;
		std::map<core::review_draft_id, unplaceable_review_comment> UnplaceableComments;
		std::optional<core::review_draft_id>                        PendingFilePublish;
		/// The draft whose Post on the file the reviewer chose: its Publish
		/// is offered although GitHub takes no line comment there.
		std::optional<core::review_draft_id> FilePostConsent;
		/// [[BPR-2457]]. Post on file goes into the review in progress.
		bool PostOnFileJoinsReview = false;
		/// An action chosen on Finish your review, for when its comment shows.
		std::optional<std::pair<core::review_draft_id, core::unattachable_action>>                                        PendingUnattachable;
		std::function<void(core::review_draft_id, core::unattachable_action, const core::unattachable_comment_decision&)> UnattachableDispatch;
		std::map<core::review_draft_id, std::pair<bool, QString>>                                                         PlacementOutcomes;
		[[nodiscard]] auto                                                                                                shown_unattachable() const -> std::optional<core::unattachable_comment_decision>;
		[[nodiscard]] auto                                                                                                agent_name_now() const -> QString;
		void                                                                                                              resume_pending_unattachable();
		[[nodiscard]] auto                                                                                                unplaceable_hold(const unplaceable_review_comment& aComment) const -> std::pair<QString, QString>;
		void                                                                                                              publish_pending_file_comment();
		/// [[BPR-2323]]. The shown draft's suggested change made a code block
		/// in its file's language, as one edit of the field, before it goes
		/// on the file; a draft without one is left as it is. True when it
		/// changed the field.
		[[nodiscard]] auto make_shown_suggestion_code() -> bool;
		/// [[BPR-2323]]. Publish of `aDraft` once the field's edit is kept and
		/// its words are portable, while it is the draft shown.
		void                                 publish_when_ready(core::review_draft_id aDraft);
		QMetaObject::Connection              PublishWhenReady;
		QString                              CommentDraftUnavailable;
		std::optional<core::source_line_ref> WritingAnchor;
		QAction*                             AddCommentAction   = nullptr;
		QAction*                             LocalCommentAction = nullptr;
		/// RFC-BPR-0127. The drawer's composer opens, or was switched, on Local.
		bool              ComposeLocal        = false;
		QAction*          SuggestChangeAction = nullptr;
		QPointer<QWidget> DiscussReturnFocus;
		/// [[BPR-1089]]. Where focus was on the Overview when a count opened
		/// Discuss, so going back to the Overview finds the same cell.
		QPointer<QWidget> OverviewReturnFocus;

		epoch_comparison_control* EpochSelectors = nullptr;

		std::array<navigation_entry, 4> Navigation{ };
		/// [[BPR-1532]]. First and Last change; menu and keys only, no
		/// review-bar button.
		std::array<navigation_entry, 2>                                                      ChangeEnds{ };
		QAction*                                                                             NextNewCommentAction  = nullptr;
		QAction*                                                                             PreviousCommentAction = nullptr;
		QAction*                                                                             NextCommentAction     = nullptr;
		QToolButton*                                                                         PreviousCommentButton = nullptr;
		QToolButton*                                                                         NextCommentButton     = nullptr;
		conversation_read_dispatch                                                           ConversationReadDispatch;
		std::function<void(core::conversation_reply_action, core::conversation_reply_draft)> ConversationReplyDispatch;
		std::optional<thread_reply_presentation>                                             ConversationReply;
		std::uint32_t                                                                        NewConversationComments = 0;
		bool                                                                                 dispatch_conversation_reply(core::conversation_reply_action aAction, const std::string& aIdentity, const QString& aText = { });
		conversation_read_dispatch                                                           ConversationUnreadDispatch;
		conversations_read_dispatch                                                          ConversationsReadDispatch;
		QAction*                                                                             MarkAllCommentsRead = nullptr;
		std::array<QAction*, 4>                                                              ReceiptActions{ };
		/// RFC-BPR-0140 AC07. Show as new on a file babysitting carried; shown
		/// only then, below the four.
		QAction*                    ReceiptShowAsNew          = nullptr;
		QAction*                    ReceiptShowAsNewSeparator = nullptr;
		std::array<drawer_entry, 3> Drawers{ };
		files_tree_view*            FilesTree                = nullptr;
		QComboBox*                  FilesOrderSelector       = nullptr;
		QLineEdit*                  FilesFilter              = nullptr;
		filter_empty_notice*        FilesFilterNotice        = nullptr;
		repositories_tree_view*     RepositoriesTree         = nullptr;
		QLineEdit*                  RepositoriesFilter       = nullptr;
		filter_empty_notice*        RepositoriesFilterNotice = nullptr;
		std::vector<server_card*>   ServerCards;
		QVBoxLayout*                ServerCardColumn = nullptr;
		QWidget*                    RulesEditor      = nullptr;
		/// Set when a pull request was chosen from the repositories tree, so
		/// it opens on its overview when it arrives.
		bool OpenOnOverview = false;
		/// [[BPR-1599]]. The modality the reviewer chose while the pull request
		/// was loading. The loading Overview, a cached overview and the arrival
		/// enter the opening modality only when there is none: the reviewer's
		/// later choice wins over the window's earlier default.
		std::optional<review_modality> LoadingChoice;
		/// [[BPR-1599]]. Set while the window itself enters the opening
		/// modality, so that entry is not taken for the reviewer's choice.
		bool                       EnteringOpeningModality = false;
		github_conversation_panel* ConversationPanel       = nullptr;
		/// Prevents the drawer refilter from clearing the anchor that triggered it.
		bool                ApplyingConversationAnchor       = false;
		bool                LeftConversationEndpointCurrent  = false;
		bool                RightConversationEndpointCurrent = false;
		agent_launch_panel* AgentPanel                       = nullptr;
		review_tour_editor* TourEditor                       = nullptr;
		/// [[BPR-1925]]. How many parts have a chat, on the Tour tab.
		QWidget* TrayTourCount = nullptr;
		/// Expand and Restore of a chat with an agent. Expanded, the Agent
		/// tab or the Tour tab's chat widens the right drawer over the centre
		/// (the code, or the tour's tab the tour's chat stands beside) up to
		/// the drawers on the left, and the item's chat covers the document
		/// column beside it; what each covered is put back exactly.
		core::chat_expansion ChatExpansion;
		QList<int>           ChatExpansionSizes;
		int                  ChatExpansionSplitterWidth = 0;
		/// The centre's own minimum width while the item's chat covers the
		/// document column, which the centre kept as its floor.
		int                ChatExpansionCentreMinimum = 0;
		QAction*           ExpandChatAction           = nullptr;
		QWidget*           DocumentColumn             = nullptr;
		bool               SettlingChatExpansion      = false;
		void               wire_chat_expansion();
		void               chat_expansion_gesture(core::chat_column aColumn, core::chat_expansion_gesture aGesture);
		void               settle_chat_expansion();
		void               present_chat_expansion(const core::chat_expansion& aWas);
		void               update_expand_chat_action();
		[[nodiscard]] auto drawer_chat_expanded() const -> bool;
		[[nodiscard]] auto keyboard_chat() const -> std::optional<core::chat_column>;
		[[nodiscard]] auto item_chat_shown(bool aDrawerOpen) const -> bool;
		[[nodiscard]] auto tour_chat_shown(bool aDrawerOpen) const -> bool;
		/// RFC-BPR-0133. A part's chat opened or closed: opened, the tour's
		/// tab is in front, the drawer is open on its Tour tab and the chat
		/// is its page; closed, the list of the tour's chats is. The drawer's
		/// width is not changed.
		void                                   show_tour_chat(bool aShown);
		void                                   update_tour_chat_badge();
		QAction*                               PrepareTourAction = nullptr;
		QAction*                               AddTourStopAction = nullptr;
		QAction*                               CloseTourAction   = nullptr;
		private_review_panel*                  PrivateReview     = nullptr;
		side_chat_panel*                       SideChat          = nullptr;
		finding_queue_view*                    FindingQueue      = nullptr;
		review_draft_editor*                   ReviewEditor      = nullptr;
		defect_card_view*                      DefectCard        = nullptr;
		QLabel*                                DefectCountLabel  = nullptr;
		QAction*                               ClassifyDefect    = nullptr;
		QAction*                               PreviousDefect    = nullptr;
		QAction*                               NextDefect        = nullptr;
		std::vector<core::defect_history>      Defects;
		std::map<core::defect_id, std::string> DefectThreads;
		std::optional<std::string>             PendingDefectDialog;
		QDialog*                               DefectDialog         = nullptr;
		QToolButton*                           PreviousDefectButton = nullptr;
		QToolButton*                           NextDefectButton     = nullptr;
		std::optional<std::size_t>             ShownDefectIndex;
		review_landing_model*                  QueueLanding     = nullptr;
		review_landing_filter_model*           QueueFilterModel = nullptr;
		qt::home_list*                         HomeList         = nullptr;
		// [[BPR-0783]]. This window's Home view and the strip controls over it.
		application::home_view_state                      HomeView;
		std::function<void(application::home_view_state)> HomeViewDispatch;
		QToolButton*                                      HomeViewButton = nullptr;
		QMenu*                                            HomeViewMenu   = nullptr;
		QAction*                                          HomeViewItem   = nullptr;
		/// [[BPR-1580]]. The View menu's submenus, by `home_view_choice`.
		std::array<QMenu*, 5>   HomeViewSubmenus{ };
		std::array<QAction*, 4> HomeGroupActions{ };
		QAction*                HomeStateHeaders   = nullptr;
		QAction*                HomeViewReset      = nullptr;
		QAction*                HomeFilterSettings = nullptr;
		/// The four filter choices: My role, Added by, Quiet items and Sort
		/// within a group, each holding every typed value of its vocabulary.
		std::array<std::vector<QAction*>, 4> HomeFilterSections{ };
		/// Each filter value's short name, which its submenu's own item shows.
		std::map<const QAction*, QString> HomeFilterShortNames;
		/// Set while the window is showing a view it was given, so adopting one
		/// is never reported back out as the reviewer's own gesture.
		bool                                               ApplyingHomeView      = false;
		QComboBox*                                         QueueRoleFilter       = nullptr;
		QComboBox*                                         QueueObserverFilter   = nullptr;
		QComboBox*                                         QueueBucketFilter     = nullptr;
		QComboBox*                                         QueueRepositoryFilter = nullptr;
		QComboBox*                                         QueueQuietFilter      = nullptr;
		QComboBox*                                         QueueSort             = nullptr;
		QCheckBox*                                         NotificationsEnabled  = nullptr;
		QCheckBox*                                         NotificationsPaused   = nullptr;
		QPushButton*                                       NotificationPreview   = nullptr;
		QPushButton*                                       NotificationReset     = nullptr;
		QAbstractButton*                                   QueueDefaultsReset    = nullptr;
		QLabel*                                            NotificationStatus    = nullptr;
		QLineEdit*                                         StorageLocation       = nullptr;
		QAction*                                           SavedUpdateDrafts     = nullptr;
		profile_reset_panel*                               ProfileReset          = nullptr;
		std::function<bool(const core::pull_request_ref&)> NotificationPreviewDispatch;
		QCheckBox*                                         ActivityNotifications = nullptr;
		QLabel*                                            ActivityStatus        = nullptr;
		QToolButton*                                       ActivityInfo          = nullptr;
		std::function<void(bool)>                          ActivityDispatch;
		bool                                               PresentingActivity        = false;
		QComboBox*                                         QueueRuleSelector         = nullptr;
		QComboBox*                                         QueueRuleKind             = nullptr;
		QLineEdit*                                         QueueRulePattern          = nullptr;
		QCheckBox*                                         QueueRuleExcluding        = nullptr;
		QAction*                                           AddQueueRule              = nullptr;
		QAction*                                           RemoveQueueRule           = nullptr;
		QToolButton*                                       AddQueueRuleButton        = nullptr;
		QToolButton*                                       RemoveQueueRuleButton     = nullptr;
		QLabel*                                            QueueStatus               = nullptr;
		QLabel*                                            HomeDiscoveryStatus       = nullptr;
		QWidget*                                           HomeRepositoryRow         = nullptr;
		QToolButton*                                       HomeAddRepositoryButton   = nullptr;
		QWidget*                                           HomeOnboarding            = nullptr;
		QPushButton*                                       HomeOnboardingButton      = nullptr;
		QAction*                                           QueueRefreshAction        = nullptr;
		QMenu*                                             PullRequestMenu           = nullptr;
		QAction*                                           FollowPullRequest         = nullptr;
		QAction*                                           SeenPullRequest           = nullptr;
		QAction*                                           WhatChangedPullRequest    = nullptr;
		QAction*                                           SavePullRequestRepository = nullptr;
		workbench_queue_follow_dispatch                    QueueFollowDispatch;
		workbench_home_ignore_dispatch                     HomeIgnoreDispatch;
		workbench_home_seen_dispatch                       HomeSeenDispatch;
		QAction*                                           HomeIgnoreAction   = nullptr;
		QAction*                                           HomeMarkSeenAction = nullptr;
		// RFC-BPR-0138 ([[BPR-2553]]).
		std::function<std::optional<core::babysit_refusal>(const application::babysitting_intent&)> BabysittingDispatch;
		application::babysitting_projection                                                         Babysitting;
		std::optional<core::pull_request_ref>                                                       BabysitLooked;
		QAction*                                                                                    HomeBabysitAction      = nullptr;
		QAction*                                                                                    BabysitPullRequest     = nullptr;
		QAction*                                                                                    HomeBabysittingOptions = nullptr;
		QAction*                                                                                    HomeBabysittingLog     = nullptr;
		/// RFC-BPR-0140 ([[BPR-2559]]). Show as New on a row babysitting marked seen.
		QAction* HomeShowAsNew = nullptr;
		// RFC-BPR-0144 ([[BPR-2567]]).
		QAction*                   HomeBabysittingStatus        = nullptr;
		QAction*                   BabysittingStatusPullRequest = nullptr;
		babysitting_status_dialog* BabysittingStatus            = nullptr;
		void                       press_babysat_button(const core::babysat_status& aStatus);
		void                       refresh_babysitting_status();
		home_babysitting_section*  BabysittingSection = nullptr;
		/// [[BPR-2557]]. The section's wait, in the application's one loading look.
		pending_veil*                 BabysittingVeil      = nullptr;
		babysitting_log_dialog*       BabysittingLog       = nullptr;
		babysitting_options_dialog*   BabysittingOptions   = nullptr;
		babysitting_statement_dialog* BabysittingStatement = nullptr;
		/// Home's queue as the profile projected it, before babysitting's better facts.
		std::vector<core::queue_item> QueueSourceItems;
		void                          build_babysitting_section();
		void                          update_babysitting_section();
		[[nodiscard]] auto            babysat_queue_items() const -> std::vector<core::queue_item>;
		void                          dispatch_babysit(const core::queue_item& aItem);
		void                          update_babysitting_actions();
		void                          build_babysitting_actions();
		void                          build_babysit_pull_request_action(QMenu& aMenu);

		workbench_queue_discovery_dispatch QueueDiscoveryDispatch;
		/// [[BPR-1867]]. Coming back in front on the pull request shown.
		std::function<void(std::int64_t)>                  PullRequestReturnDispatch;
		std::function<void(const core::pull_request_ref&)> HomeReturnDispatch;
		/// [[BPR-1848]]. The pull request the review surface last showed, as the
		/// queue names it, for the return to Home that leaves it.
		std::optional<core::pull_request_ref>        ReviewShownRef;
		std::function<std::optional<std::int64_t>()> HomeClock;
		// The open pull request as the queue names it: owner/name, number and
		// title, and whether it was read signed out.
		std::string  OpenQueueRepository;
		std::int64_t OpenQueueNumber = 0;
		std::string  OpenQueueTitle;
		bool         OpenQueuePublicPreview = false;
		QLabel*      SettingsQueueStatus    = nullptr;
		QLineEdit*   HomeOpenBar            = nullptr;
		QLabel*      HomeOpenLabel          = nullptr;
		QWidget*     HomeOpenFrame          = nullptr;
		/// [[BPR-1381]]. The bar's row, where the way back to a review stands.
		QHBoxLayout*                                     HomeOpenRow        = nullptr;
		QLabel*                                          HomeOpenShortcut   = nullptr;
		QWidget*                                         HomeOpenActivity   = nullptr;
		QAction*                                         HomeFocusBarAction = nullptr;
		QAction*                                         HomeOpenAction     = nullptr;
		QLabel*                                          HomeOpenNotice     = nullptr;
		QPushButton*                                     HomeOpenDetails    = nullptr;
		qt::home_status_line*                            HomeStatus         = nullptr;
		QLabel*                                          HomeStatusText     = nullptr;
		QPushButton*                                     HomeOpenCancel     = nullptr;
		QPushButton*                                     HomeOpenRetry      = nullptr;
		std::optional<application::home_open_projection> HomeOpen;
		/// [[BPR-1843]]. The Active review card's height, held empty on Home
		/// while a pull request asked for there is being opened, so the rows
		/// under the pointer do not move when the review it named is let go.
		int HomeLandingHold = 0;
		/// [[BPR-1865]]. The filter under the bar, its Command-F, and whether
		/// it hides the Active review card.
		home_filter_field* HomeFilter          = nullptr;
		QAction*           HomeFilterAction    = nullptr;
		bool               HomeLandingFiltered = false;
		/// [[BPR-1843]]. Set while Close review lets the review go: the card
		/// then leaves at once, since nothing is being opened in its place.
		bool                            ReleasingReview = false;
		application::home_open_dispatch HomeOpenDispatch;
		std::function<void()>           CloseReviewDispatch;
		/// Whether a shown Home row carries the opening, so the band does not.
		bool                                                         HomeOpenOnRow = false;
		QString                                                      LastHomeOpenAnnouncement;
		QString                                                      LastHomeStatusAnnouncement;
		home_refusal*                                                HomeRefusal = nullptr;
		QString                                                      HomeSetupNotice;
		QString                                                      HomeRestorationNotice;
		QString                                                      HomeRefusalDetails;
		QString                                                      DismissedHomeRefusal;
		std::vector<core::observer_rule>                             QueueRules;
		application::queue_landing_projection                        QueueProjection;
		workbench_saved_repository_dispatch                          SavedRepositoryDispatch;
		std::function<void(application::repository_addition_intent)> RepositoryAdditionDispatch;
		QWidget*                                                     RepositoryDraft          = nullptr;
		QPushButton*                                                 RepositoryCancelButton   = nullptr;
		QLabel*                                                      RepositoriesConfirmation = nullptr;
		QLabel*                                                      RepositoryDestination    = nullptr;
		QLabel*                                                      RepositoryAdditionStatus = nullptr;
		QPushButton*                                                 RepositoryAddButton      = nullptr;
		QPushButton*                                                 RepositoryPrepareButton  = nullptr;
		application::queue_session_id                                RepositoryDisplayedDestination;
		std::uint64_t                                                RepositoryGesture        = 0U;
		std::uint64_t                                                RepositoryPendingGesture = 0U;
		bool                                                         RepositorySaving         = false;
		bool                                                         RepositoryPreparing      = false;
		bool                                                         RepositoryDraftOpen      = false;
		workbench_saved_server_dispatch                              SavedServerDispatch;
		workbench_review_reply_dispatch                              ReviewReplyDispatch;
		workbench_review_reply_dispatch                              ThreadReplyDispatch;
		/// [[BPR-1046]]. A Reply pressed while its thread's comparison was
		/// loading; the next comparison to arrive completes or refuses it.
		std::optional<std::string>              DeferredReply;
		bool                                    DeferredReplyInPlace = false;
		workbench_thread_resolution_dispatch    ThreadResolutionDispatch;
		std::function<void(const std::string&)> ConversationAskDispatch;
		workbench_comment_state_dispatch        CommentStateDispatch;
		void                                    dispatch_comment_state(card_action aAction, const std::string& aIdentity);
		std::function<void(const std::string&)> ConversationAddressedDispatch;
		std::function<void()>                   WhatChangedDispatch;
		/// [[BPR-1773]]. Words waiting for a thread's reply to open, and how
		/// many more times to look for it.
		std::optional<std::pair<std::string, QString>> PendingReplyText;
		std::function<void(bool)>                      PendingReplyDone;
		int                                            PendingReplyTries = 0;
		void                                           write_pending_reply();
		workbench_reaction_dispatch                    ReactionDispatch;
		bool                                           ProviderResolvesThreads    = false;
		core::thread_resolution_refusal                ThreadResolutionConnection = core::thread_resolution_refusal::no_write_connection;
		void                                           present_thread_resolution_offer();
		core::github_capabilities                      Capabilities;
		// [[BPR-0661]].
		review_behaviour_dispatch                 BehaviourDispatch;
		application::review_behaviour_settings    Behaviour;
		QWidget*                                  BehaviourEditor = nullptr;
		QWidget*                                  CommentsEditor  = nullptr;
		std::array<std::vector<QToolButton*>, 12> BehaviourOptions{ };
		feedback_mark_preview*                    FeedbackMarksPreview = nullptr;
		/// [[BPR-1088]]. The rest of Comment labels: the helper's switch, the
		/// Overview chips, what a load left out of them, and Mark colours.
		QCheckBox* LabelHelperSwitch = nullptr;
		/// [[BPR-1816]]. Comment, Approve, Request changes: close and go Home.
		std::array<QCheckBox*, 3> FinishReviewSwitches{ };
		/// [[BPR-1816]]. The review a confirmed finish closes, by its identity
		/// line, while the close waits for the next turn.
		std::optional<QString> FinishingAtHome;
		/// [[BPR-1573]]. Releases the open review through the host, as Close
		/// review on Home does; its short name ("" if unknown) once released.
		[[nodiscard]] auto             release_review() -> std::optional<QString>;
		void                           finish_review_at_home(QString aSaid);
		QSpinBox*                      CenterRibbonWidth    = nullptr;
		feedback_label_columns_editor* LabelColumnsEditor   = nullptr;
		discuss_quick_filters_editor*  QuickFiltersEditor   = nullptr;
		QLabel*                        QuickFiltersRecovery = nullptr;
		QLabel*                        LabelColumnsRecovery = nullptr;
		QToolButton*                   MarkColoursLink      = nullptr;
		QToolButton*                   WorkshopGuidanceLink = nullptr;
		/// [[BPR-1566]]. Comment labels' first line and its outcome.
		QWidget*     ConventionalCommentsRow     = nullptr;
		QLabel*      ConventionalCommentsCaption = nullptr;
		QToolButton* ConventionalCommentsLink    = nullptr;
		QLabel*      ConventionalCommentsStatus  = nullptr;
		/// [[BPR-1088]]. The record last asked of the host and not yet
		/// answered by a publication, so a gesture that returns to the
		/// published record while an earlier one is in flight is still sent.
		std::optional<application::review_behaviour_settings> AskedBehaviour;
		/// [[BPR-1083]]. The label tints of the theme on screen, once the
		/// composition supplies them; the mark style is `Behaviour`'s.
		std::optional<feedback_label_tints> LabelTints;
		/// [[BPR-1085]]. The theme's attention amber, once the composition
		/// supplies it.
		std::optional<QColor> AttentionColour;
		/// [[BPR-1331]] v003. The theme's progress mark colours, once the
		/// composition supplies them.
		std::optional<progress_mark_colours> ProgressMarkColours;
		bool                                 ApplyingBehaviour = false;
		std::optional<review_modality>       LastUsedModality;
		bool                                 ReturnComparisonPending = false;
		/// [[BPR-1844]]. This window's Discuss, Threads and Review Comments
		/// filters, and the profile's memory it opens with and tells.
		core::view_filter_state                     ViewFilters;
		std::function<core::view_filter_defaults()> ViewFilterDefaults;
		/// [[BPR-2171]].
		std::function<core::discuss_preferences()>                        DiscussPreferencesRead;
		std::function<void(const std::string&, const std::string&, bool)> DiscussMark;
		std::string                                                       DiscussRepository;
		/// [[BPR-2299]].
		reading_width_dialog*                                  ReadingAdvanced = nullptr;
		std::function<void(const core::view_filter_remember&)> ViewFilterRemember;
		/// Set once the host has published the preferences; until then a pull
		/// request that opens takes the defaults and is revisited when they land.
		bool                                                                     BehaviourPublished    = false;
		bool                                                                     FirstFilterApplied    = false;
		bool                                                                     ReturnComparisonAsked = false;
		std::optional<core::file_receipt_command>                                MarkedReadWhenSeen;
		QWidget*                                                                 SavedRepositoriesEditor      = nullptr;
		QLabel*                                                                  SavedRepositoriesDestination = nullptr;
		QListWidget*                                                             SavedRepositoryList          = nullptr;
		QWidget*                                                                 SavedRepositoriesEmpty       = nullptr;
		QLineEdit*                                                               SavedRepositoryName          = nullptr;
		QAction*                                                                 AddSavedRepository           = nullptr;
		QAction*                                                                 RemoveSavedRepository        = nullptr;
		QPushButton*                                                             AddSavedRepositoryButton     = nullptr;
		QPushButton*                                                             RemoveSavedRepositoryButton  = nullptr;
		QPushButton*                                                             AddAccountButton             = nullptr;
		QLabel*                                                                  GithubCliDiscoveryStatus     = nullptr;
		github_cli_discovery_dispatch                                            GithubCliDiscoveryDispatch;
		github_cli_discovery_dispatch                                            GithubCliCheckDispatch;
		std::map<std::string, std::vector<server_card_cli_account>, std::less<>> CliAccountsByHost;
		std::map<core::host_profile_id, server_card_off_hunk_fact>               OffHunkFactsByProfile;
		github_cli_discovery_state                                               GithubCliDiscoveryState = github_cli_discovery_state::idle;
		QPointer<QMessageBox>                                                    ForgetServerConfirmation;
		/// [[BPR-0773]]. The hostname a device flow was last asked for; its
		/// terminal sentence is said only on that host's card.
		std::optional<std::string>                         DeviceFlowHost;
		github_session_panel*                              SessionPanel = nullptr;
		device_authorization_panel*                        DevicePanel  = nullptr;
		application::device_authorization_gesture_dispatch DeviceDispatch;
		application::public_preview_gesture_dispatch       PublicPreviewDispatch;
		github_pull_request_panel*                         PullRequestPanel   = nullptr;
		appearance_settings_panel*                         AppearanceSettings = nullptr;
		QPointer<settings_window>                          MountedSettings;
		flow_prompt_editor*                                WritingHooks = nullptr;
		prompts_page*                                      Prompts      = nullptr;
		/// [[BPR-2148]]. Undo after a chip's Turn off, in the status bar
		/// beside its message, and the prompt it turns back on.
		QToolButton*                                      PromptUndo = nullptr;
		std::string                                       PromptUndone;
		QString                                           PromptUndoMessage;
		claude_wrapper_panel*                             ClaudeWrapper    = nullptr;
		agent_setup_view*                                 AgentSetup       = nullptr;
		agent_programs_panel*                             AgentPrograms    = nullptr;
		profiles_settings_panel*                          ProfilesSettings = nullptr;
		clone_folders_panel*                              CloneFolders     = nullptr;
		std::function<void()>                             InsightsPresenter;
		std::function<void(std::optional<settings_page>)> SettingsPresenter;
		settings_window*                                  SettingsWindow          = nullptr;
		QWidget*                                          AccountsPanel           = nullptr;
		QAction*                                          SettingsAction          = nullptr;
		QAction*                                          KeyboardShortcutsAction = nullptr;
		keyboard_shortcuts_window*                        KeyboardShortcuts       = nullptr;
		QStackedWidget*                                   PullRequestStack        = nullptr;
		QLabel*                                           EmptyStateTitleLabel    = nullptr;
		QLabel*                                           EmptyStateBodyLabel     = nullptr;
		QString                                           LastGithubAnnouncement;
		QAction*                                          GithubConnectAction = nullptr;
		QAction*                                          GithubOpenAction    = nullptr;
		QAction*                                          GithubRefreshAction = nullptr;
		application::setup_destination_dispatch           SetupDestinationDispatch;
		std::optional<core::setup_request_id>             SetupDestinationRequest;
		bool                                              SetupDestinationNeedsHome = false;
		QPushButton*                                      SetupContinueButton       = nullptr;
		QPushButton*                                      SetupCancelButton         = nullptr;
		bool                                              ApplyingSetupProjection   = false;
		std::vector<application::github_profile_option>   GithubProfiles;
		application::github_intent_dispatch               GithubDispatch;
		application::public_preview_presentation          PublicPreview;
		std::uint64_t                                     PublicPreviewNow       = 0;
		bool                                              PublicPreviewSignedOut = false;
		bool                                              HasGithubPullRequest   = false;
		bool                                              HasCachedOverview      = false;
		/// [[BPR-1200]]. The read in progress has shown its overview, so this
		/// connection can read what it names.
		bool LoadingOverviewShown = false;
		/// [[BPR-1851]]. The refresh under way has already brought the review's
		/// conversation: the file on screen is up to date, the rest is coming.
		bool RefreshConversationCurrent = false;
		/// [[BPR-1200]]. The first read the core last refused; cleared by the next read.
		std::optional<core::pull_request_refusal> PullRequestRefusal;

		std::function<void(core::diagnostic_export_policy)> DiagnosticExporter;

		/// Shows the question for one link gesture, then opens it only on Open.
		void confirm_markdown_link(const core::markdown_link_intent& aIntent);

		std::function<core::markdown_link_result(const core::markdown_link_intent&)>                             MarkdownDispatch;
		std::function<std::expected<std::string, core::markdown_link_result>(const core::markdown_link_intent&)> MarkdownAddressDispatch;
		QPointer<QDialog>                                                                                        LinkConfirmation;
		std::function<bool(const core::markdown_link_intent&)>                                                   MarkdownInAppDispatch;
		std::function<void(const core::markdown_image_intent&)>                                                  MarkdownImageDispatch;
		qt::identity_avatar_pictures*                                                                            AvatarPictures = nullptr;
		/// [[BPR-1807]]. The profile, host and account the pictures were asked under.
		std::string                                                                 AvatarScope;
		std::function<void(std::vector<application::markdown_code_syntax_request>)> MarkdownCodeDispatch;
		std::string                                                                 MarkdownAuthority;
		/// [[BPR-1802]]. The standing permalinks' lane to the snippet host.
		std::function<void(std::vector<application::markdown_blob_snippet_request>)> MarkdownPermalinkDispatch;
		tour_permalink_source                                                        TourPermalinkSource;
		/// [[BPR-1338]]. Open on GitHub and what it names.
		std::function<core::markdown_link_result(const application::pull_request_page_intent&)> PageDispatch;
		std::function<core::markdown_link_result(core::reference_page)>                         ReferenceDispatch;
		std::optional<core::markdown_context>                                                   PageContext;
		QAction*                                                                                OpenOnGithubAction = nullptr;
		/// [[BPR-1588]]. The Overview's Status drawer toggle (Alt+Shift+6).
		QAction* ToggleStatusDrawerAction = nullptr;
		/// [[BPR-1588]]. The pull request this window last entered Review for.
		QString      ReviewEnteredFor;
		QToolButton* OpenOnGithubButton       = nullptr;
		QAction*     OpenOnGithubButtonAction = nullptr;
		QMenu*       HomeRowMenu              = nullptr;
		/// [[BPR-1342]]. Open Review and Open Review in New Window, in Home's row menu.
		QAction*                                                      HomeOpenReviewAction       = nullptr;
		QAction*                                                      HomeOpenReviewWindowAction = nullptr;
		std::function<bool(const application::review_window_intent&)> ReviewWindowDispatch;
		/// Which of Home's lists last took the keyboard. Its current row is
		/// Home's one selection, and the row Home's actions name.
		home_selection_list HomeSelection = home_selection_list::queue;

		/// [[BPR-0668]]. Whether the comparison gave the drawer any files.
		bool                          FileRowsPresent          = false;
		bool                          ApplyingQueuePreferences = false;
		core::workbench_command_delta Commands;
		core::workbench_drawer_delta  DrawerStates;
		/// [[BPR-1295]]. What showing the drawers would open, as published.
		core::workbench_drawer_restore_delta DrawerRestore;
		/// [[BPR-2645]]. A local draft's drawers are the window's own, so the
		/// drawers Hide Drawers hid there are held here, as the core holds a
		/// pull request's.
		std::optional<core::workbench_drawer_delta> LocalHiddenDrawers;
		core::workbench_line_numbers_delta          LineNumberState;
		/// [[BPR-1130]]. The fold the core decided; folded until it says otherwise.
		core::workbench_updates_line_delta                    UpdatesLineState;
		core::workbench_one_pane_delta                        OnePaneState;
		std::optional<application::workbench_layout_delta>    LayoutWidths;
		std::optional<core::workbench_navigation_cursor>      Cursor;
		std::optional<application::workbench_request_context> LastWorkbenchContext;
		/// Visual scope during a same-session observation gap; never a selection.
		std::optional<core::file_identity>                    RefreshConversationAnchor;
		std::optional<application::workbench_request_context> RefreshConversationContext;
		QTimer*                                               ConversationAnchorTimer = nullptr;
		std::optional<application::workbench_host_failure>    Failure;
		/// [[BPR-2684]]. The receipt of the file in front: what the bar's
		/// track, the receipt menu and Accept's key read. On a pull request's
		/// own surface it is `HeldReceipt`; in its author's worktree it is
		/// `HeldReceipt` only while that is the receipt of the pull request's
		/// file at the path in front (`settle_file_progress`).
		std::optional<application::file_receipt_action_projection> Receipt;
		/// [[BPR-2684]]. The receipt the host last published, whichever file
		/// it is of.
		std::optional<application::file_receipt_action_projection> HeldReceipt;
		workbench_worktree_progress_dispatch                       WorktreeProgressDispatch;
		/// [[BPR-2684]]. The worktree path whose receipt was last asked for.
		std::optional<std::string> ProgressAskedFor;
		/// [[BPR-2684]]. How often that path was asked for, and whether
		/// another file's receipt has replaced the one asked for since.
		int  ProgressAsks     = 0;
		bool ProgressAskAgain = false;
		/// [[BPR-2684]]. Whether this showing of the worktree asked for any:
		/// leaving it then asks for the selected file's receipt back.
		bool WorktreeProgressAsked = false;
		/// [[BPR-2684]]. Why the track rests in a worktree; empty while live.
		QString ProgressWhy;
		/// [[BPR-2684]]. The identity the title row last showed for a draft.
		core::title_identity                                    TitleIdentityApplied;
		std::optional<application::receipt_failure_publication> ReceiptFailure;
		bool                                                    LedgerUnavailable          = false;
		bool                                                    SavedLayoutUnavailable     = false;
		bool                                                    AgentWorkspacesUnavailable = false;
		QString                                                 AgentWorkspacesReason;
		bool                                                    HasCommands           = false;
		bool                                                    ApplyingLayout        = false;
		bool                                                    ApplyingFileSelection = false;
		/// The draft's own rows are being applied; a pull request's are kept aside.
		bool ApplyingLocalRows = false;
		/// [[BPR-2180]]. The read lane's account of the first read, as published.
		core::github_loading_readiness LoadingReadiness;
		/// [[BPR-2180]]. The file rows are a first read's reported files, not yet
		/// the accepted review's; and ([[BPR-2191]]) the path the host has
		/// pending, as it published it.
		std::vector<application::workbench_file_projection> ProvisionalFiles;
		QString                                             PendingOpenPath;
		/// The file rows last published for a pull request, kept while a draft shows.
		std::vector<application::workbench_file_projection> PublishedFiles;
		bool                                                QueueReady = false;
		/// [[BPR-0776]]. Whether the window has an account to list a queue for.
		/// Until the session decides, the queue is shown, as its surface always was.
		bool HomeAccount = true;
		/// [[BPR-0776]]. Whether the queue status says something Home's panels do not.
		bool QueueStatusNotable = true;
		// Set by the first published review-history update. Before one arrives
		// the shell has no review-history state to state, and quoting the
		// control's idle wording would report activity that never happened.
		bool                        HasEpochState = false;
		QString                     LastAnnouncement;
		workbench_window_statistics Statistics;
		// [[BPR-0733]]. Home's recently viewed section and the list it was
		// given. The entries are the window's only record of what it shows:
		// a row's index into them is what leaves through the dispatch.
		QListWidget*                                           HomeRecentList         = nullptr;
		QAction*                                               HomeRecentResumeAction = nullptr;
		QAction*                                               HomeRecentRemoveAction = nullptr;
		std::function<void(application::recent_review_row)>    RecentRemovalDispatch;
		application::recent_reviews_projection                 RecentReviews;
		std::function<void(application::recent_review_intent)> RecentReviewDispatch;
	};
} // namespace bpr::qt

#endif // BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_WORKBENCH_WINDOW_HPP
