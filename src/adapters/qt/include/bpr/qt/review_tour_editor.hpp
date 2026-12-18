#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_REVIEW_TOUR_EDITOR_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_REVIEW_TOUR_EDITOR_HPP
#include "bpr/application/markdown_code_syntax.hpp"
#include "bpr/application/review_tour_projection.hpp"
#include "bpr/core/tour_agent_session.hpp"
#include "bpr/core/tour_fix_up.hpp"
#include "bpr/core/tour_head_update.hpp"
#include "bpr/core/tour_publication_head.hpp"
#include "bpr/core/tour_stop_acceptance.hpp"
#include "bpr/core/tour_stop_view.hpp"
#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/agent_reference_links.hpp"
#include "bpr/qt/agent_run_settings_picker.hpp"
#include "bpr/qt/scoped_prose_editor.hpp"
#include "bpr/qt/tour_side_chat.hpp"
#include <QFont>
#include <QPointer>
#include <QWidget>
#include <array>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <vector>
class QAction;
class QMenu;
class QPoint;
class QAbstractButton;
class QHBoxLayout;
class QCheckBox;
class QComboBox;
class QListWidget;
class QLineEdit;
class QTextDocument;
class QPlainTextEdit;
class QTabWidget;
class QLabel;
class QScrollArea;
class QPushButton;
class QToolButton;
class QBoxLayout;
class QHBoxLayout;
class QVBoxLayout;
namespace bpr::qt {
	class destructive_question;
	class markdown_body_view;
	class stop_action_row;
	class tour_agent_panel;
	class tour_head_bar;
	class tour_step_list;
	class tour_publication_banner_view;
	enum class tour_repair_action : std::uint8_t { repin,
												   preview_relocation,
												   apply_relocation,
												   file_comment };
	enum class tour_editor_action : std::uint8_t { import_selected,
												   retry_save,
												   use_saved_copy,
												   keep_local_conflict,
												   use_remote_conflict,
												   add_stop,
												   insert_after,
												   add_related,
												   retarget_stop,
												   navigate_stop,
												   navigate_related,
												   undo_structure,
												   redo_structure,
												   preview_publication,
												   publish_publication,
												   resume_publication,
												   reconcile_publication,
												   stop_publication,
												   /// [[BPR-1991]]. The published tour on GitHub.
												   open_published,
												   /// [[BPR-1992]]. A refusal's Use another connection.
												   choose_connection,
												   /// [[BPR-2676]]. The account's own pending review, on GitHub.
												   open_pending_review,
												   /// [[BPR-2680]]. Submit that review as a comment
												   /// review, or delete it (asked first), then publish.
												   submit_pending_review,
												   discard_pending_review,
												   /// [[BPR-1914]] v002. Ask about the open stop's code: the
												   /// lines selected in the code, or the stop's own.
												   ask_code };
	/// \brief RFC-BPR-0133. A tour's two faces. The document is the tour's
	/// own tab in the main pane, where its author writes it: every writer's
	/// control is here. The route is the drawer's Tour tab (RFC-BPR-0085 D4,
	/// layout A), where anyone follows it beside the code: the stops as
	/// rings on the line, the open stop's explanation, Previous and the next
	/// stop, with none of the writer's controls.
	enum class tour_editor_mode : std::uint8_t {
		route,
		document,
	};

	/// \brief [[BPR-1593]]. Code around a stop's lines, for the open stop of
	/// the tour's tab where no permalink shows them (a local draft).
	struct tour_excerpt
	{
		/// One-based number of the first line shown.
		std::uint32_t        First = 1U;
		std::vector<QString> Lines;
		/// One-based lines the stop is on, under the amber bracket.
		std::uint32_t StopFirst = 1U;
		std::uint32_t StopLast  = 1U;
	};

	/// \brief [[BPR-2679]]. Fix with the agent, as the moved notice shows it:
	/// the agent that would be asked, whether its turn runs, the proposal its
	/// answer made, or the sentence for a turn that ended without one. The
	/// window hands it over; the tab decides nothing of it.
	struct tour_fix_view
	{
		QString                                Agent;
		bool                                   Running = false;
		std::optional<core::tour_fix_proposal> Proposal;
		QString                                Ended;
		/// The code at each proposed place, as a link the tab's reader shows
		/// in a box: one a stop of `Proposal->Stops`, in their order, at the
		/// head the proposal is for. Empty where the window has none.
		std::vector<std::string> Code;
		auto                     operator==(const tour_fix_view&) const -> bool = default;
	};

	/// \brief RFC-BPR-0110 as amended (owner, 2026-11-13: "stick with the PR
	/// view and just augment it"). A local draft's tour in this panel: why a
	/// yellow stop is yellow, and where its lines are, in the draft's own
	/// words (a candidate, never a commit). Empty text keeps the panel's own.
	struct tour_local_words
	{
		std::function<QString(core::tour_stop_id)> Reason;
		std::function<QString(core::tour_stop_id)> Source;
		/// [[BPR-2591]]. A draft associated with the pull request open behind
		/// it: the head offers Publish…, which asks this instead of opening
		/// the panel's own publication. Unset, a local tour has no Publish
		/// (RFC-BPR-0110 X04).
		std::function<void()> Publish;
		/// Publish…'s tooltip while it is offered.
		QString PublishTip;
	};

	/// \brief Native Markdown interaction and inert projections for private tour preparation.
	class review_tour_editor final : public QWidget
	{
	public:
		explicit review_tour_editor(QWidget* aParent = nullptr);
		/// \brief The route, or the tour's tab's document (RFC-BPR-0133).
		void               set_mode(tour_editor_mode aMode);
		[[nodiscard]] auto mode() const noexcept -> tour_editor_mode { return Mode; }
		/// \brief RFC-BPR-0133 ([[BPR-2448]]). Whether tour writing is offered
		/// to the viewer (`core::tour_writing_offered`): the follower's Accept
		/// and Edit tour are the author's.
		void               set_writing_offered(bool aOffered);
		[[nodiscard]] auto writing_offered() const noexcept -> bool { return WritingOffered; }
		/// \brief RFC-BPR-0133. Edit tour, in the follower: asks the window for
		/// the tour's tab at the stop the follower is at.
		void               set_edit_tour_dispatch(std::function<void()> aDispatch);
		[[nodiscard]] auto edit_tour_button() const noexcept -> QPushButton* { return EditTour; }
		/// \brief RFC-BPR-0133 ([[BPR-2451]]). The stop being written: the one
		/// whose fields are open in the tour's tab, or were when the tab was
		/// left for the code. The code's menu offers its lines to it.
		[[nodiscard]] auto stop_being_written() const -> std::optional<core::tour_stop_id>;
		/// \brief [[BPR-2679]]. The stop whose new lines are being picked in
		/// the code: set by Pick new lines, and over when its lines are used,
		/// the pick is cancelled or the stop's edit ends. The window shows the
		/// mode over the code while this names a stop.
		[[nodiscard]] auto picking_lines() const -> std::optional<core::tour_stop_id>;
		/// \brief [[BPR-2679]]. Cancel in the picking mode: the stop is left
		/// as it was before Pick new lines.
		void cancel_line_pick();
		/// \brief [[BPR-2679]]. The lines were used: the mode is over and the
		/// stop stays open, written, with its new lines.
		void finish_line_pick();
		/// \brief Called when `picking_lines` changes.
		void set_line_pick_observer(std::function<void()> aObserver) { LinePickObserver = std::move(aObserver); }
		/// \brief [[BPR-2679]]. Fix with the agent in the moved notice: asks
		/// for the fix, and tells of the stops the author accepted or
		/// discarded (the accept's edit itself goes through `set_dispatch`).
		void               set_tour_fix_dispatch(std::function<void()> aStart, std::function<void(const std::vector<core::tour_stop_id>&, core::tour_fix_decision)> aDecided);
		void               present_tour_fix(tour_fix_view aView);
		[[nodiscard]] auto tour_fix() const noexcept -> const tour_fix_view& { return FixView; }
		/// \brief [[BPR-2679]]. The question a trash asks before it removes,
		/// while it is open; null otherwise. Its actions are
		/// `tourStopRemoveYes` and `tourStopRemoveKeep`.
		[[nodiscard]] auto remove_question() const -> QMenu*;
		/// \brief [[BPR-2680]]. The question open before the account's unsent
		/// review is discarded, or null.
		[[nodiscard]] auto discard_pending_question() const -> destructive_question*;
		/// \brief RFC-BPR-0133. Brings the open stop's card into view in the
		/// tour's tab.
		void reveal_open_stop();
		/// \brief RFC-BPR-0133 ([[BPR-2451]]). A stop is being added from the
		/// code: once it stands in the tour's tab with its fields open, its
		/// title takes the keyboard, wherever the keyboard was.
		void take_keyboard_at_new_stop();
		/// \brief RFC-BPR-0133. The follower's steps: Previous and the next stop.
		[[nodiscard]] auto previous_button() const noexcept -> QPushButton* { return Previous; }
		[[nodiscard]] auto next_button() const noexcept -> QPushButton* { return Next; }
		/// \brief RFC-BPR-0133. Publish…, Publish update… and Details ask
		/// the window for the tour's tab, where what GitHub will show opens.
		void set_publication_dispatch(std::function<void()> aDispatch);
		/// \brief RFC-BPR-0133. Opens (or closes) what GitHub will show, in
		/// the tour's tab under its head card.
		void               show_publication(bool aShown);
		[[nodiscard]] auto publication_open() const noexcept -> bool { return PublicationOpen; }
		/// \brief RFC-BPR-0133. The tab's title: "Tour of #22", or "Tour of
		/// this draft" for a local draft with no number yet.
		void               set_document_title(const QString& aTitle);
		[[nodiscard]] auto document_title() const noexcept -> QLabel* { return DocTitle; }
		/// \brief The tour's tab's way out (owner, 2026-12-08): Close tour,
		/// on the title row, asks the window to close the tab. The draft is
		/// kept as it is whenever the tab closes.
		void               set_close_dispatch(std::function<void()> aDispatch);
		[[nodiscard]] auto close_button() const noexcept -> QPushButton* { return DocClose; }
		/// \brief RFC-BPR-0133. The one line of state under the title.
		[[nodiscard]] auto document_state() const noexcept -> QLabel* { return DocState; }
		/// \brief RFC-BPR-0133. The head card: Draft Tour, the whole tour's
		/// chat toggle, the focus chip, Reset tour, and the publication state
		/// with Publish….
		[[nodiscard]] auto head_card() const noexcept -> QWidget* { return HeadCard; }
		/// \brief RFC-BPR-0133. The card of the stop at `aRow` in the tour's
		/// tab; null in the route, where only the open stop has one.
		[[nodiscard]] auto stop_card_at(int aRow) const -> QWidget*;
		/// \brief RFC-BPR-0133. The reader of the stop at `aRow` in the tour's
		/// tab: its explanation.
		[[nodiscard]] auto stop_card_reader(int aRow) const -> markdown_body_view*;
		/// \brief RFC-BPR-0133. The stop's own lines on its card, under its
		/// explanation (or its fields): their permalink, which shows as the
		/// code once its lines arrive. Code keeps its lines, so this part
		/// alone may scroll sideways in a narrow tab.
		[[nodiscard]] auto stop_card_lines(int aRow) const -> markdown_body_view*;
		/// \brief [[BPR-1593]]. The code around a stop's lines, when the window
		/// has it.
		void set_excerpt_source(std::function<std::optional<tour_excerpt>(const core::tour_source_range&)> aSource);
		/// \brief What GitHub will show and the controls that send it.
		[[nodiscard]] auto publication_panel() const noexcept -> QWidget* { return PublicationPanel; }
		/// \brief [[BPR-1593]]. The private draft's save state.
		[[nodiscard]] auto foot() const noexcept -> QWidget* { return Foot; }
		/// \brief [[BPR-1991]]. The head band: where the tour stands and its
		/// one publication action; the route's scroll area; the agent bar.
		[[nodiscard]] auto head_bar() const noexcept -> tour_head_bar* { return Head; }
		[[nodiscard]] auto route_scroll() const noexcept -> QScrollArea* { return RouteScroll; }
		/// \brief [[BPR-1991]]. The head as last decided, which Overview shows
		/// too: the tour's own, with its publication's actions, whichever of
		/// the tour's faces this editor draws (RFC-BPR-0133: the follower's
		/// head bar draws it without them).
		[[nodiscard]] auto head() const -> const core::tour_head&;
		/// \brief [[BPR-1991]]. Told when the head's decision changes.
		void set_head_observer(std::function<void()> aObserver);
		/// \brief [[BPR-1991]]. Does what the head's action does, from the head
		/// or from Overview.
		void trigger_head(core::tour_head_action aAction);
		/// \brief [[BPR-1992]]. The publication panel's banner and checklist.
		[[nodiscard]] auto publication_banner() const noexcept -> tour_publication_banner_view* { return Banner; }
		[[nodiscard]] auto publication_steps() const noexcept -> tour_step_list* { return StepList; }
		[[nodiscard]] auto publication_shown() const noexcept -> const application::tour_publication_presentation& { return ShownPublication; }
		[[nodiscard]] auto excerpt() const noexcept -> QWidget* { return Excerpt; }
		void               set_dispatch(std::function<void(core::tour_command)> aDispatch, std::function<void(tour_editor_action)> aAction);
		void               present(const application::tour_presentation& aProjection);
		void               set_writing_dispatch(std::function<void(core::writing_hook, prose_capture)> aRequest, std::function<void()> aCancel);
		[[nodiscard]] auto writing_editor(core::writing_hook aHook) const -> scoped_prose_editor*;
		[[nodiscard]] auto writing_visible(core::writing_hook aHook) const -> bool;
		void               present_publication(const application::tour_publication_presentation& aProjection);
		void               set_repair_dispatch(std::function<void(core::tour_stop_id, tour_repair_action)>);
		void               present_repair_preview(core::tour_stop_id, const core::tour_source_range&, std::string_view, std::uint64_t);
		/// \brief RFC-BPR-0110. A local draft's words while its tour shows;
		/// none for a pull request's.
		void               set_local_words(std::optional<tour_local_words> aWords);
		[[nodiscard]] auto local_words() const noexcept -> bool { return LocalWords.has_value(); }
		[[nodiscard]] auto import_choice() const -> std::size_t;
		void               show_notice(const QString& aText);
		void               show_writing_notice(const QString& aText);
		/// \brief [[BPR-1892]], owner 2026-11-06. A failed agent request,
		/// beside the control that made it: "<request> failed." and
		/// `aWhy`, the Agent tab's own words for the failure, with the way
		/// to the Agent tab's card for the run. Nothing switches tabs.
		void show_agent_failure(core::writing_hook aHook, const QString& aWhy);
		/// \brief [[BPR-1892]]. Clears it: its request made again, or
		/// succeeded.
		void clear_agent_failure(core::writing_hook aHook);
		/// \brief [[BPR-1892]]. Show on the Agent tab: asks the window for
		/// the Agent tab at the failed run's card.
		void set_agent_failure_dispatch(std::function<void()> aDispatch);
		/// \brief [[BPR-1900]]. The tour session's gestures: Draft the tour,
		/// Stop (a drafting run, from the control that started it), and one
		/// proposed part's Accept, with the author's edit, or Discard.
		void set_tour_session_dispatch(std::function<void()> aDraft, std::function<void()> aStop, std::function<void(std::size_t, core::tour_proposal_decision, const QString&)> aDecide, std::function<void(std::size_t)> aRelocate = { });
		/// \brief [[BPR-1900]]. The tour session and its proposal, as last
		/// decided.
		void present_tour_session(const core::tour_agent_session& aSession, const std::optional<core::tour_proposal>& aProposal);
		/// \brief RFC-BPR-0133. The session and proposal last presented: what
		/// the drawer's list of the tour's chats is planned from.
		[[nodiscard]] auto tour_session() const noexcept -> const core::tour_agent_session& { return ShownSession; }
		[[nodiscard]] auto tour_proposal() const noexcept -> const std::optional<core::tour_proposal>& { return ShownProposal; }
		/// \brief [[BPR-1995]], RFC-BPR-0100 AC04. Review each in the tour on a
		/// revision card in the chat: shows that run's first waiting part.
		void review_revision(core::tour_agent_run_id aRun);
		/// \brief [[BPR-1995]]. The one-shot writing request a field's Enhance
		/// made before RFC-BPR-0100 moved Enhance into the part's side chat:
		/// the field's text, or its selection, rewritten by the writing hook
		/// in place, with one native undo. RFC-BPR-0100 keeps the one-shot
		/// hooks for the `bpr tour` CLI and RFC-BPR-0051's convention hooks;
		/// the composed courses drive the restricted writing launch with it.
		void request_field_writing(core::writing_hook aHook);
		/// \brief The run whose revision Review each last showed, if any.
		[[nodiscard]] auto reviewed_revision() const noexcept -> std::optional<core::tour_agent_run_id> { return ReviewedRun; }
		/// \brief [[BPR-1930]], [[BPR-1931]]. The focus chip's ×, Reset tour
		/// (confirmed) and Undo reset; the host performs each.
		void set_tour_shape_dispatch(std::function<void()> aClearFocus, std::function<void()> aReset, std::function<void()> aUndoReset);
		/// \brief [[BPR-1931]]. What Reset tour would clear, whether it can
		/// (an editable draft), and whether the last reset can be undone.
		void present_tour_reset(const core::tour_reset_tally& aTally, bool aAvailable, bool aUndoable);
		/// \brief [[BPR-1930]]. The proposed order of the stops, above the
		/// route, while one waits.
		[[nodiscard]] auto proposed_order() const noexcept -> QWidget* { return ProposedOrder; }
		/// \brief [[BPR-1930]]. How a route row is marked by a structural
		/// part waiting on it: 0 none, 1 removed, 2 merged, 3 split, 4 moved;
		/// and the words of its grey pill.
		[[nodiscard]] auto route_mark(int aRow) const -> std::pair<int, QString>;
		/// \brief [[BPR-1900]]. A drafting run is running: started by the
		/// control of `aHook` (Draft from PR context, Suggest an outline), or
		/// by Draft the tour. Its control says Stop drafting and stops it;
		/// nothing else waits on it, and leaving the window does not stop it.
		/// [[BPR-2509]]. `aDraftInChat`: the draft is itself a turn of the
		/// whole tour's chat (a local draft's), which says it runs there, so
		/// the chat draws no Draft Tour run of its own.
		void set_tour_running(std::optional<core::writing_hook> aHook, bool aDraftTour, bool aAsking = false, bool aDraftInChat = false);
		/// \brief [[BPR-2040]]. Whether the composed invocation host retired.
		void set_tour_host_idle(bool aIdle);
		/// \brief [[BPR-1941]]. What the tour session's running request is
		/// doing now, from its run events; none once it ends. The side chat's
		/// running turn says it, and Draft Tour says it under the tab's
		/// notice, with the Agent tab's live line.
		void               present_run_status(std::optional<agent_run_status> aStatus);
		[[nodiscard]] auto draft_status_line() const noexcept -> agent_run_status_line* { return DraftStatus; }
		/// \brief [[BPR-2509]], owner 2026-12-04: "when we click draft tour
		/// there is currently no feedback". Where Draft Tour stands, as the
		/// core decided it, said under its control in the tab: drafting with
		/// the live line and Open the conversation; Stopping…; what it
		/// proposed; stopped; or failed, in the failure notice with Try
		/// again. Each change of phase is announced once.
		void               present_draft_tour(const core::draft_tour_progress& aProgress);
		[[nodiscard]] auto draft_tour_progress() const noexcept -> const core::draft_tour_progress& { return DraftProgress; }
		/// \brief The row under Draft Tour: the line and Open the conversation.
		[[nodiscard]] auto draft_progress_row() const noexcept -> QWidget* { return DraftProgressRow; }
		[[nodiscard]] auto draft_conversation_button() const noexcept -> QPushButton* { return DraftConversation; }
		/// \brief Draft Tour's failure notice and its Try again.
		[[nodiscard]] auto draft_failure_notice() const noexcept -> QWidget* { return DraftFailure; }
		[[nodiscard]] auto draft_retry_button() const noexcept -> QPushButton* { return DraftRetry; }
		/// \brief What the last change of Draft Tour's phase announced.
		[[nodiscard]] auto draft_announcement() const noexcept -> const QString& { return DraftAnnounced; }
		/// \brief [[BPR-1914]] v003. Every side chat's composer and Update send
		/// here: the one entry point a reviewer's `/skill` references
		/// ([[BPR-1916]]) are resolved through.
		void set_tour_ask_dispatch(tour_side_chat::ask_dispatch aAsk);
		/// \brief Shows (true) or closes (false) a part's chat; the window
		/// stands it in the drawer's Tour tab, beside the tour's tab
		/// (RFC-BPR-0133).
		void set_side_chat_visibility_dispatch(std::function<void(bool)> aVisibility);
		/// \brief [[BPR-1925]]. Told after the tour has marked the part under
		/// discussion and counted the chats: the window's Tour tab badge.
		void set_side_chat_observer(std::function<void()> aObserver) { SideChatObserver = std::move(aObserver); }
		/// \brief The one chat, for the window to stand in the drawer.
		[[nodiscard]] auto side_chat() const noexcept -> tour_side_chat* { return SideChat; }
		/// \brief [[BPR-1996]], RFC-BPR-0100 AC06. A stop's references: which
		/// files they may name, where a link goes, the permalink a reference
		/// alone on its line is shown as (a snippet), and where other links of
		/// the stop go.
		void set_reference_links(agent_reference_files_source aFiles, agent_reference_navigation aNavigate, tour_permalink_source aPermalink, std::function<void(const std::string&)> aOtherLink);
		/// \brief [[BPR-1996]]. The stop's snippets, as the conversation's are
		/// read: the pull request's repository, the request and the answer.
		void set_permalink_repository(std::optional<core::markdown_repository> aRepository);
		void set_permalink_dispatch(std::function<void(std::vector<application::markdown_blob_snippet_request>)> aDispatch);
		void apply_permalink_snippet(const application::markdown_blob_snippet_publication& aSnippet);
		/// \brief Opens the side chat about `aThread`, quoting `aPassage`.
		void open_side_chat(const core::tour_thread& aThread, std::optional<core::tour_passage> aPassage = std::nullopt);
		/// \brief [[BPR-1925]] v002. What a part's chat toggle does: opens the
		/// chat about `aThread` (a stop's with its lines in the code), or
		/// closes the column when that chat is the one in it.
		void toggle_side_chat(const core::tour_thread& aThread);
		/// \brief Opens the open stop's side chat on its code: `aSelected` (the
		/// lines selected in the code) or the stop's own.
		void ask_about_code(const std::optional<core::tour_source_range>& aSelected);
		/// \brief Brings the tour to a chat's part, and a stop's lines into
		/// the code.
		void reveal_part(const core::tour_thread& aThread);
		/// \brief [[BPR-1919]]. The panes' code colours for rendered tour text.
		void set_code_theme(const markdown_code_theme& aTheme);
		/// \brief [[BPR-1900]]. Draft the tour failed, in BPR-1892's notice.
		void show_tour_draft_failure(const QString& aWhy);
		void clear_tour_draft_failure();
		/// \brief [[BPR-1900]]. What a request's control said when pressed.
		[[nodiscard]] auto request_name(core::writing_hook aHook) const -> QString;
		[[nodiscard]] auto tour_agent() const noexcept -> tour_agent_panel* { return TourAgentPanel; }
		/// \brief [[BPR-1892]]. The notice for a request's control, shown or
		/// not, and the line it says.
		[[nodiscard]] auto agent_failure_notice(core::writing_hook aHook) const -> QWidget*;
		[[nodiscard]] auto agent_failure_text(core::writing_hook aHook) const -> QString;
		/// \brief [[BPR-1881]], owner 2026-11-06. The Agent tab's setup
		/// readiness. Until it is `ready` the tab's top says to set the agent
		/// up (only while `unfinished`), and every agent feature is disabled
		/// with a tooltip saying why ([[BPR-2051]]: the window's footer, not
		/// this tab, asks for setup). Agent features wear `agent_accent`
		/// in every state. Ready until told otherwise.
		/// \brief Owner on the live build, 2026-11-11 ("no stray status text
		/// in the panel"). Where a writing request's notice is said: the
		/// window's status line. The panel's own label is never shown.
		void               set_notice_dispatch(std::function<void(const QString&)> aDispatch);
		void               set_agent_readiness(agent_setup_readiness aReadiness);
		[[nodiscard]] auto agent_readiness() const noexcept -> agent_setup_readiness { return AgentReadiness; }
		/// \brief [[BPR-1881]]. Told each time the tab shows, so the setup
		/// may look for agents and say whether it has finished.
		void set_shown_observer(std::function<void()> aObserver);
		/// \brief [[BPR-1881]]. Every agent feature on the tab: the drafting
		/// helpers, Suggest an outline and its Insert, and the agent bar.
		[[nodiscard]] auto agent_features() const -> std::vector<QWidget*>;
		/// \brief [[BPR-1881]]. What a disabled agent feature's tooltip says.
		[[nodiscard]] auto agent_unavailable_reason() const -> QString;
		void               show_stops();
		/// \brief [[BPR-1781]]. Shows the stops with `aStop` current, and goes
		/// to its lines as choosing it on the route does.
		void go_to_stop(core::tour_stop_id aStop);
		/// \brief [[BPR-1781]]. Told after every presentation, so a summary of
		/// the tour elsewhere follows the same projection.
		void               set_presented_observer(std::function<void()> aObserver);
		void               trigger(tour_editor_action aAction);
		[[nodiscard]] auto selected_stop() const -> const core::tour_stop*;
		[[nodiscard]] auto selected_related() const -> std::optional<core::tour_source_range>;
		/// \brief [[BPR-1805]]. The open stop, and whether it is read or written.
		[[nodiscard]] auto stop_view() const noexcept -> const core::tour_stop_view& { return StopView; }
		/// \brief [[BPR-1805]]. The pencil: opens the stop's title and source,
		/// with the keyboard in them. Refused while the draft cannot be written.
		void begin_stop_edit();
		/// \brief [[BPR-1805]], [[BPR-1936]]. Save: reads the stop again, unless
		/// the editors hold text the draft has not taken. The text is saved in
		/// the private draft as it is typed; Save closes the editor.
		void finish_stop_edit();
		/// \brief [[BPR-2014]]. Save: finishes the edit and accepts the stop.
		void save_stop_edit();
		/// \brief [[BPR-2014]]. Accept: the author accepts `aStop` as it is now.
		void accept_stop(core::tour_stop_id aStop);
		/// \brief [[BPR-1936]]. Cancel: the title and explanation go back to
		/// what they were when the editor opened, and the stop reads again.
		void cancel_stop_edit();
		/// \brief [[BPR-1936]]. The open stop's card is collapsed: its row
		/// stays current on the route without its card.
		[[nodiscard]] auto stop_collapsed() const noexcept -> bool { return CollapsedStop.value() != 0U && CollapsedStop == Selected; }
		/// \brief [[BPR-1936]]. The open card's ring, which collapses it; null
		/// while no card is open.
		[[nodiscard]] auto stop_collapse_button() const -> QAbstractButton*;
		/// \brief [[BPR-1936]]. The open card's trash: removes that stop.
		[[nodiscard]] auto stop_remove_button() const -> QToolButton* { return RemoveStop; }
		/// \brief [[BPR-1805]]. The stop's rendered explanation.
		[[nodiscard]] auto stop_reader() const -> markdown_body_view* { return StopReader; }
		[[nodiscard]] auto outline() const -> QListWidget* { return Outline; }
		/// [[BPR-1936]]. A wrapping editor: a long title stays whole while written.
		[[nodiscard]] auto stop_title() const -> QPlainTextEdit* { return Title; }
		[[nodiscard]] auto stop_body() const -> QPlainTextEdit* { return Body; }
		/// [[BPR-2014]]. The open stop's Accept and its one-line reason,
		/// shown while the stop is yellow and read.
		[[nodiscard]] auto accept_button() const -> QPushButton* { return Complete; }
		[[nodiscard]] auto accept_reason() const -> QLabel* { return AcceptReason; }
		/// [[BPR-2013]]. The stop's context menu.
		[[nodiscard]] auto stop_menu() const -> QMenu* { return StopMenu; }
		[[nodiscard]] auto roadmap() const -> QTabWidget* { return Roadmap; }
		[[nodiscard]] auto preview() const -> markdown_body_view* { return Preview; }
		[[nodiscard]] auto publication_preview() const -> markdown_body_view* { return PublicationPreview; }
		/// \brief [[BPR-1805]] repair. The code typography the stop's reader
		/// and the previews set code in, as comments set theirs; the default
		/// typography's code font until the window hands the profile's.
		void set_code_font(const QFont& aFont);
		/// \brief [[BPR-1805]] repair. Where the readers ask for their fenced
		/// code's colours, as comments do; answered by `apply_code_syntax`.
		void               set_code_syntax_dispatch(std::function<void(std::vector<application::markdown_code_syntax_request>)> aDispatch);
		void               apply_code_syntax(const application::markdown_code_syntax_publication& aSpans);
		[[nodiscard]] auto shown() const -> const application::tour_presentation& { return Shown; }
		/// \brief True while an input method holds uncommitted preedit text in any field; committed text is unaffected.
		[[nodiscard]] auto composing() const -> bool { return !Composing.empty(); }
		[[nodiscard]] auto minimumSizeHint() const -> QSize override;

	protected:
		void hideEvent(QHideEvent* aEvent) override;
		void showEvent(QShowEvent* aEvent) override;
		void resizeEvent(QResizeEvent* aEvent) override;
		void changeEvent(QEvent* aEvent) override;
		void restyle_working();
		bool eventFilter(QObject* aWatched, QEvent* aEvent) override;
		bool focusNextPrevChild(bool aNext) override;

	private:
		std::function<void()>                                  PresentedObserver;
		std::optional<tour_local_words>                        LocalWords;
		void                                                   edit(core::tour_command_kind aKind, const std::string& aText);
		void                                                   add_writing_button(scoped_prose_editor* aEditor, core::writing_hook aHook, QBoxLayout* aLayout);
		std::function<void(core::writing_hook, prose_capture)> WritingRequest;
		std::function<void()>                                  WritingCancel;
		void                                                   refresh_preview();
		void                                                   build_stops();
		void                                                   present_stops(bool aOwnerChanged);
		void                                                   edit_stop();
		void                                                   view_stop(core::tour_stop_view_event aEvent);
		void                                                   present_stop_view();
		void                                                   structural(core::tour_command_kind aKind, std::size_t aPosition = 0);
		void                                                   accept_proposed_stop_text(core::tour_stop_id aStop, const std::string& aText);
		[[nodiscard]] auto                                     acceptance_reason(const core::tour_acceptance_decision& aDecision) const -> QString;
		[[nodiscard]] auto                                     selected_stops() const -> std::vector<core::tour_stop_id>;
		void                                                   select_stops(const std::vector<core::tour_stop_id>& aStops);
		void                                                   update_stop_actions();
		void                                                   move_selection(int aOffset);
		void                                                   next_stop(int aOffset);
		void                                                   next_changed_stop();
		/// \brief RFC-BPR-0133. A stop arrived at: beside the follower its code
		/// shows; in the tour's tab nothing moves.
		void                  arrive_at_stop();
		void                  place_stop_card();
		void                  place_stop_card_now();
		void                  fit_route();
		void                  toggle_stop_card();
		void                  fit_document();
		void                  clear_stop_cards();
		void                  place_read_card(int aRow, int aWidth);
		void                  dress_reader(markdown_body_view& aReader);
		void                  refresh_stop_reader();
		void                  refresh_document_head();
		[[nodiscard]] auto    own_lines_permalink(const core::tour_stop& aStop) const -> std::optional<std::string>;
		[[nodiscard]] auto    readers() const -> std::vector<markdown_body_view*>;
		void                  refresh_excerpt();
		void                  refresh_foot();
		tour_editor_mode      Mode = tour_editor_mode::route;
		QPointer<QWidget>     RefocusStop;
		stop_action_row*      StopActions   = nullptr;
		QPushButton*          AddRelated    = nullptr;
		QPushButton*          RemoveRelated = nullptr;
		QWidget*              MoreButton    = nullptr;
		std::function<void()> PublicationDispatch;
		std::function<void()> EditTourDispatch;
		QPushButton*          EditTour          = nullptr;
		bool                  WritingOffered    = true;
		bool                  KeyboardAtNewStop = false;
		void                  settle_new_stop_keyboard();
		/// The stop whose fields were open when the tab was left for the code.
		core::tour_stop_id WrittenWhenLeft;
		/// The tour's tab's document: where the writer's controls are.
		[[nodiscard]] auto writer() const noexcept -> bool { return Mode == tour_editor_mode::document; }
		/// Shows or hides what only one of the tour's two faces has.
		void                                                                       apply_face();
		std::function<std::optional<tour_excerpt>(const core::tour_source_range&)> ExcerptSource;
		QWidget*                                                                   Brief = nullptr;
		/// [[BPR-2274]]. The route's body in the drawer.
		QWidget* StopsSlot   = nullptr;
		QWidget* RouteColumn = nullptr;
		/// RFC-BPR-0133. The tour's tab: its title and line of state, the head
		/// card, and whether what GitHub will show is open under it.
		QWidget*                                                                     DocHeader = nullptr;
		QLabel*                                                                      DocTitle  = nullptr;
		QPushButton*                                                                 DocClose  = nullptr;
		std::function<void()>                                                        CloseDispatch;
		QHBoxLayout*                                                                 DocTitleRow     = nullptr;
		QLabel*                                                                      DocState        = nullptr;
		QLabel*                                                                      DocMark         = nullptr;
		QWidget*                                                                     HeadCard        = nullptr;
		bool                                                                         PublicationOpen = false;
		std::optional<core::markdown_repository>                                     PermalinkRepository;
		std::function<void(std::vector<application::markdown_blob_snippet_request>)> PermalinkDispatch;
		/// The place link pressed: the one gesture of the tour's tab that
		/// opens a stop's file.
		QWidget* Excerpt = nullptr;
		/// RFC-BPR-0133. The open stop's own lines in the tour's tab, under
		/// its explanation or, while it is written, its fields.
		markdown_body_view* StopLines        = nullptr;
		QWidget*            PublicationPanel = nullptr;
		QWidget*            OutlineTools     = nullptr;
		QWidget*            Notices          = nullptr;
		/// [[BPR-1878]]. The tab's bottom bar, its field, and the picker in it.
		/// [[BPR-1881]]. The call to action, its button, and the setup's
		/// readiness; the helpers' labels, run again when it changes.
		std::function<void()>              ShownObserver;
		agent_setup_readiness              AgentReadiness = agent_setup_readiness::ready;
		std::vector<std::function<void()>> AgentLabels;
		tour_side_chat*                    SideChat = nullptr;
		std::vector<QToolButton*>          ChatButtons;
		std::function<void()>              SideChatObserver;
		/// [[BPR-1925]]. The widgets that show a part, each with the part it
		/// shows (empty while it shows none): marked with the agent's rule
		/// while that part's chat is in the column.
		std::vector<std::pair<QWidget*, std::function<std::optional<core::tour_thread>()>>> PartMarks;
		void                                                                                mark_part(QWidget* aWidget, std::function<std::optional<core::tour_thread>()> aPart);
		/// [[BPR-1925]]. Marks the part under discussion, counts each part's
		/// turns on its glyph, and has the chat follow the route between stops.
		void                                                                           mark_side_chat();
		tour_side_chat::ask_dispatch                                                   TourAsk;
		std::function<void()>                                                          TourStop;
		std::function<void(std::size_t, core::tour_proposal_decision, const QString&)> TourDecide;
		std::optional<markdown_code_theme>                                             CodeTheme;
		std::function<void(std::vector<application::markdown_code_syntax_request>)>    CodeSyntaxDispatch;
		void                                                                           wire_side_chat();
		/// [[BPR-1914]] v004. Keeps the Tour tab's scroll position through what a
		/// click sets off.
		void                    hold_scroll();
		std::optional<int>      HeldScroll;
		std::uint64_t           HeldScrollGeneration = 0U;
		QMetaObject::Connection HeldScrollWatch;
		QMetaObject::Connection HeldScrollRelease;
		void                    open_side_chat_about(core::writing_hook aHook, const QString& aSelected);
		/// [[BPR-1934]] v002. The chat about `aHook`'s part, and `aSelected`
		/// quoted as its passage when there is any; none for a stop's part
		/// while no stop is open.
		struct side_chat_subject
		{
			core::tour_thread                 Thread;
			std::optional<core::tour_passage> Passage;
		};
		[[nodiscard]] auto subject_about(core::writing_hook aHook, const QString& aSelected) const -> std::optional<side_chat_subject>;
		/// [[BPR-1925]] v002. A part's toggle: opens its chat, switches to it,
		/// or, on the part whose chat is open, closes the column.
		void         toggle_side_chat_about(core::writing_hook aHook, const QString& aSelected);
		QHBoxLayout* StopTitleRow = nullptr;
		void         apply_agent_code_style();
		/// [[BPR-1892]]. Each request's failure notice, what its control
		/// said when it was pressed, and where Show on the Agent tab goes.
		std::map<core::writing_hook, QWidget*> FailureNotices;
		std::map<core::writing_hook, QString>  RequestNames;
		std::function<void()>                  AgentFailureDispatch;
		/// [[BPR-1900]]. The tour session's panel, Draft the tour's failure
		/// notice, and the drafting run in flight.
		tour_agent_panel* TourAgentPanel = nullptr;
		QWidget*          DraftFailure   = nullptr;
		/// [[BPR-1925]] v003. The proposal waits in the tour, on the parts it
		/// changes: proposed stops under the route, grey until accepted; a
		/// stop's new explanation on its card.
		QWidget* ProposedStops = nullptr;
		/// [[BPR-1930]]. A stop's waiting parts (a new explanation, its
		/// removal, a merge or a split it leads), shown on its card while open.
		std::multimap<std::uint64_t, QPointer<QWidget>> StopTextProposals;
		/// A part on the open stop's card asked for another height, and the
		/// card's refit is posted.
		bool CardRefitPending = false;
		/// [[BPR-1930]]. The proposed order, above the route; each stop's mark
		/// on the route: its kind and its pill's words.
		QWidget*                                                    ProposedOrder = nullptr;
		std::map<std::uint64_t, std::pair<int, QString>>            RouteMarks;
		bool                                                        StructureProposed = false;
		void                                                        apply_route_marks();
		std::size_t                                                 ProposedStopCount = 0U;
		bool                                                        ShowsStopProposal = false;
		QVBoxLayout*                                                StopFieldsLayout  = nullptr;
		QPushButton*                                                Complete          = nullptr;
		QLabel*                                                     AcceptReason      = nullptr;
		QString                                                     SourceChip;
		void                                                        paint_source_link();
		QAction*                                                    MarkNotAccepted = nullptr;
		void                                                        begin_proposals();
		[[nodiscard]] auto                                          place_proposal(std::size_t aIndex, const core::tour_proposal_item& aItem, QWidget* aBox) -> bool;
		void                                                        mark_proposed();
		void                                                        place_stop_text_proposal();
		void                                                        refresh_complete();
		std::optional<core::writing_hook>                           RunningHook;
		bool                                                        RunningDraft = false;
		void                                                        open_failed_run();
		auto                                                        add_failure_notice(core::writing_hook aHook, QWidget* aParent) -> QWidget*;
		void                                                        refresh_agent_features();
		void                                                        restyle_agent_features();
		QWidget*                                                    Foot          = nullptr;
		QLabel*                                                     FootState     = nullptr;
		QPushButton*                                                Previous      = nullptr;
		QPushButton*                                                Next          = nullptr;
		QWidget*                                                    RepairList    = nullptr;
		QWidget*                                                    RepairPreview = nullptr;
		QLabel*                                                     RepairRange   = nullptr;
		QPlainTextEdit*                                             RepairText    = nullptr;
		QPushButton*                                                ApplyRepair   = nullptr;
		core::tour_stop_id                                          PreviewRepairStop;
		std::uint64_t                                               PreviewRepairRevision = 0U;
		std::vector<core::tour_destination_repair>                  ShownRepairs;
		std::function<void(core::tour_stop_id, tour_repair_action)> RepairDispatch;
		/// [[BPR-1991]], [[BPR-1992]]. The head, the route's scroll area, and
		/// the panel's banner, form sentence, one-review offer and steps.
		tour_head_bar*                             Head              = nullptr;
		QScrollArea*                               RouteScroll       = nullptr;
		tour_publication_banner_view*              Banner            = nullptr;
		QLabel*                                    FormSentence      = nullptr;
		QPushButton*                               KeepOneReview     = nullptr;
		QLabel*                                    KeepOneReviewList = nullptr;
		QLabel*                                    StepCount         = nullptr;
		tour_step_list*                            StepList          = nullptr;
		application::tour_publication_presentation ShownPublication;
		core::tour_head_progress                   HeadProgress;
		core::tour_head                            DecidedHead;
		std::function<void()>                      HeadObserver;
		void                                       follow_remedy(application::tour_publication_remedy aRemedy, core::tour_stop_id aStop);
		QLabel*                                    PublicationStatus  = nullptr;
		markdown_body_view*                        PublicationPreview = nullptr;
		QPushButton*                               PublishTour        = nullptr;
		QPushButton*                               ResumeTour         = nullptr;
		QPushButton*                               ReconcileTour      = nullptr;
		QPushButton*                               StopTour           = nullptr;
		/// [[BPR-1782]]. Compose review's waiting panel, for the tour's Publish:
		/// what is being sent while it runs, and why it did not finish.
		QWidget*             PublicationWorking = nullptr;
		QLabel*              WorkingMark        = nullptr;
		QLabel*              WorkingTitle       = nullptr;
		QLabel*              WorkingStages      = nullptr;
		QLabel*              WorkingStatus      = nullptr;
		QLabel*              PublicationLink    = nullptr;
		QPushButton*         PreparePublication = nullptr;
		QComboBox*           Imports            = nullptr;
		QPushButton*         Import             = nullptr;
		QListWidget*         Outline            = nullptr;
		QListWidget*         Related            = nullptr;
		QPlainTextEdit*      Title              = nullptr;
		scoped_prose_editor* Body               = nullptr;
		QLabel*              Source             = nullptr;
		/// [[BPR-1805]]. The stop read: its title, its rendered explanation,
		/// the pencil. [[BPR-1936]]: written, Cancel and Save at its foot, as
		/// the overview's description editor has them.
		core::tour_stop_view                    StopView;
		QLabel*                                 ReadTitle  = nullptr;
		markdown_body_view*                     StopReader = nullptr;
		std::optional<core::tour_proposal>      ShownProposal;
		core::tour_agent_session                ShownSession;
		bool                                    OneShotWriting = false;
		agent_reference_files_source            ReferenceFiles;
		agent_reference_navigation              ReferenceNavigate;
		tour_permalink_source                   ReferencePermalink;
		std::function<void(const std::string&)> OtherLink;
		/// The open stop's text as it is shown: its references made links
		/// and snippets.
		[[nodiscard]] auto                     shown_stop_body(const core::tour_stop& aStop) const -> std::string;
		std::optional<core::tour_agent_run_id> ReviewedRun;
		QToolButton*                           EditStop   = nullptr;
		QPushButton*                           SaveStop   = nullptr;
		QPushButton*                           CancelStop = nullptr;
		/// [[BPR-2686]]. Written, the row's Pick new lines, offered on every
		/// stop, moved or not; Use selected lines keeps only its key.
		QPushButton* EditPickLines = nullptr;
		QAction*     Retarget      = nullptr;
		/// [[BPR-1936]]. The card's trash, and the stop menu its card and row share.
		/// [[BPR-2679]]. It asks first, and a Shift-click removes at once; it
		/// is the first of the stop's actions, written or at rest, so it is
		/// in one place on every stop.
		QToolButton* RemoveStop = nullptr;
		/// [[BPR-2679]]. The question a trash or Drop stop asks, anchored at
		/// the control that was pressed.
		QPointer<QMenu> RemoveQuestion;
		/// [[BPR-2680]]. Asks before the unsent review is deleted; what it
		/// asked, so a banner that changes under it closes it.
		void                                          ask_discard_pending();
		QPointer<destructive_question>                DiscardPendingQuestion;
		std::optional<core::leftover_review_question> DiscardPendingAsked;
		void                                          ask_remove_stop(core::tour_stop_id aStop, QWidget* aAnchor, bool aShiftHeld);
		/// [[BPR-2679]]. Picking a stop's new lines in the code.
		core::tour_stop_id PickingStop;
		/// Pick new lines opened the stop to be written; it was at rest
		/// before, and reads again when the pick ends.
		bool                  PickOpenedStop = false;
		std::function<void()> LinePickObserver;
		void                  set_picking(core::tour_stop_id aStop);
		/// [[BPR-2679]]. Fix with the agent: its button, Stop and line in the
		/// moved notice, Accept all, and what the window last handed over.
		tour_fix_view FixView;
		bool          FixDirty       = false;
		QPushButton*  MovedFix       = nullptr;
		QPushButton*  MovedFixStop   = nullptr;
		QPushButton*  MovedFixAll    = nullptr;
		QLabel*       MovedFixStatus = nullptr;
		/// The readers that show the code at each proposed place; they take
		/// snippets as every reader of the tab does.
		std::vector<QPointer<markdown_body_view>>                                            MovedFixCode;
		std::function<void()>                                                                TourFixStart;
		std::function<void(const std::vector<core::tour_stop_id>&, core::tour_fix_decision)> TourFixDecided;
		void                                                                                 decide_fix(const std::vector<core::tour_stop_id>& aStops, core::tour_fix_decision aDecision);
		/// [[BPR-2676]]. The open stop's Keep at its new place and Pick new
		/// lines, beside Accept and the trash, after its pull request moved.
		QPushButton* StopKeepHere  = nullptr;
		QPushButton* StopPickLines = nullptr;
		/// [[BPR-2676]]. The tour against the pull request's current head and
		/// what keeps it from being published, as the core decides them; the
		/// notice that says the pull request moved, with its one press and
		/// the stops that need the author; and the publication section's way
		/// to the first stop that blocks.
		core::tour_head_update      HeadUpdate;
		core::tour_publish_blockers Blockers;
		/// The moved notice has come and has not been brought into view yet.
		bool MovedArrived = false;
		/// The view is being taken to the moved notice.
		bool               MovedReveal     = false;
		QWidget*           MovedNotice     = nullptr;
		QLabel*            MovedTitle      = nullptr;
		QLabel*            MovedDetail     = nullptr;
		QPushButton*       MovedFollow     = nullptr;
		QWidget*           MovedStops      = nullptr;
		QPushButton*       PublicationJump = nullptr;
		void               present_head_update();
		void               reveal_moved_notice();
		void               choose_stop(core::tour_stop_id aStop, core::tour_stop_choice aChoice);
		[[nodiscard]] auto stop_update(core::tour_stop_id aStop) const -> const core::tour_stop_update*;
		QMenu*             StopMenu = nullptr;
		void               remove_stop(core::tour_stop_id aStop);
		void               popup_stop_menu(const QPoint& aGlobal);
		/// [[BPR-1936]]. The stop's title and explanation as the editor opened
		/// on them, for Cancel.
		struct stop_edit_origin
		{
			core::tour_stop_id Stop;
			std::string        Title;
			std::string        Body;
		};
		std::optional<stop_edit_origin> EditOrigin;
		/// [[BPR-2686]]. What Cancel puts back on the stop written when the
		/// tab was left for the code (Pick new lines), kept for its return.
		std::optional<stop_edit_origin> OriginWhenLeft;
		/// [[BPR-1936]]. The stop whose card is collapsed on the route.
		core::tour_stop_id CollapsedStop;
		QWidget*           StopMagic        = nullptr;
		bool               StopPlacePending = false;
		/// [[BPR-1805]] repair. The readers' code font, once the window
		/// hands the profile's; and applying it to every reader.
		std::optional<QFont> ReaderCodeFont;
		void                 apply_reader_code_font();
		/// Cancel and Accept under a written stop at one width, the wider's.
		void                                         even_stop_foot();
		QWidget*                                     StopFields     = nullptr;
		QAction*                                     MergeStops     = nullptr;
		QAction*                                     DuplicateStops = nullptr;
		QAction*                                     RemoveStops    = nullptr;
		QAction*                                     UndoStructure  = nullptr;
		QAction*                                     RedoStructure  = nullptr;
		core::tour_stop_id                           Selected;
		core::tour_stop_id                           Editing;
		std::optional<core::tour_command_kind>       EditingKind;
		std::map<core::tour_stop_id, QTextDocument*> BodyDocuments;
		std::map<core::tour_stop_id, int>            BodyPositions;
		application::tour_presentation               Shown;
		std::function<void(core::tour_command)>      Dispatch;
		std::function<void(tour_editor_action)>      Action;
		QPlainTextEdit*                              Conflict        = nullptr;
		QTabWidget*                                  Roadmap         = nullptr;
		markdown_body_view*                          Preview         = nullptr;
		QLabel*                                      RevisionChanges = nullptr;
		QPushButton*                                 NextChanged     = nullptr;
		QLabel*                                      WritingStatus   = nullptr;
		std::function<void(const QString&)>          NoticeDispatch;
		void                                         settle_notices();
		agent_run_status_line*                       DraftStatus = nullptr;
		/// [[BPR-2509]]. Draft Tour's row under its control, its link to the
		/// whole tour's conversation, its Try again, its state and what was
		/// last announced.
		QWidget*                        DraftProgressRow  = nullptr;
		QLabel*                         DraftLead         = nullptr;
		QPushButton*                    DraftConversation = nullptr;
		QPushButton*                    DraftRetry        = nullptr;
		core::draft_tour_progress       DraftProgress;
		QString                         DraftAnnounced;
		std::optional<qint64>           DraftSeconds;
		QString                         DraftAgent;
		void                            announce_draft(const QString& aWords);
		void                            show_draft_status();
		std::optional<agent_run_status> DraftLive;
		QElapsedTimer                   DraftClock;
		QLabel*                         Status            = nullptr;
		QPushButton*                    Retry             = nullptr;
		QPushButton*                    UseSaved          = nullptr;
		QPushButton*                    KeepLocalConflict = nullptr;
		QPushButton*                    UseRemoteConflict = nullptr;
		std::set<const QObject*>        Composing;
		bool                            SelectionChanged = false;
		bool                            Applying         = false;
	};
}
#endif
