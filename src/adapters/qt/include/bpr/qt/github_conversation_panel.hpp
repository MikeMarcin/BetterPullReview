#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_GITHUB_CONVERSATION_PANEL_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_GITHUB_CONVERSATION_PANEL_HPP

#include "bpr/application/github_projection.hpp"
#include "bpr/application/workbench_runtime_ports.hpp"
#include "bpr/core/conversation_reply.hpp"
#include "bpr/core/diff_model.hpp"
#include "bpr/core/discuss_bar.hpp"
#include "bpr/core/known_file_identities.hpp"
#include "bpr/core/view_filter_memory.hpp"
#include "bpr/qt/conversation_cards_view.hpp"
#include "bpr/qt/feedback_label_marks.hpp"

#include <array>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>

#include <QPixmap>
#include <QPointer>
#include <QRect>
#include <QString>
#include <QWidget>

#include <cstdint>
#include <utility>
#include <vector>

class QAction;
class QComboBox;
class QHBoxLayout;
class QLabel;
class QMenu;
class QModelIndex;
class QPlainTextEdit;
class QPushButton;
class QStackedWidget;
class QToolButton;
class QTreeView;
class QVBoxLayout;

namespace bpr::qt {
	class discuss_filters_menu;
	class discuss_flow_layout;
	class github_conversation_model;
	class appearance_profile;

	/// \brief Presents the review conversation, on its own.
	///
	/// \details Extracted from `github_window` so the conversation can be
	/// composed somewhere other than that window. BPR-0191 puts it in the
	/// workbench shell's conversations drawer, which RFC-BPR-0005 says is where
	/// comments belong.
	///
	/// The shape it presents is a **forest of trees**, not a general graph.
	/// `github_conversation_projection` carries a single optional parent, so no
	/// node has two parents and no two edges can cross.
	///
	/// [[BPR-1290]]. The drawer is inline only (owner verdict on the inline
	/// drawer prototype, 2026-10-06: "I like it"): the notes beside the code
	/// are everything it shows, and each thread opens in place. The thread map,
	/// the path caption, the post list and the body pane are gone from it.
	/// Selection still has one owner: the conversation model's current index,
	/// held by a tree that is never shown, which the code reveal, the anchor
	/// marker, the reply target and the defect surface read. Discuss lists the
	/// same notes in file order with its scope and filters.
	///
	/// It owns no wording about GitHub capability. The availability line is
	/// composed by whoever knows whether review threads were retrievable, which
	/// is RFC-BPR-0002's business, and handed in.
	class github_conversation_panel final : public QWidget
	{
	public:
		explicit github_conversation_panel(QWidget* aParent = nullptr);

		github_conversation_panel(const github_conversation_panel&) = delete;
		auto operator=(const github_conversation_panel&)
			-> github_conversation_panel&                      = delete;
		github_conversation_panel(github_conversation_panel&&) = delete;
		auto operator=(github_conversation_panel&&)
			-> github_conversation_panel& = delete;

		/// \brief Shows one projection's conversations.
		///
		/// \details The current selection is preserved across the update by
		/// identity rather than by row, because a projection can insert a reply
		/// above the selected node and a row-indexed restore would silently move
		/// the reviewer somewhere else.
		void adopt(
			const std::vector<application::github_conversation_projection>&
					aConversations,
			QString aAvailabilityText);

		/// \brief [[BPR-1841]]. Each thread's resolution as the core projects it
		/// now (the accepted read with the viewer's own changes), by thread
		/// identity. A thread named here shows that state over the read's; the
		/// rows that change are updated in place, no read and no reset.
		void present_thread_resolutions(std::map<std::string, bool> aResolved);

		/// \brief Returns to the empty state, keeping the availability wording.
		void clear(QString aAvailabilityText);

		/// \brief Restricts the drawer to one file's threads.
		///
		/// \details Matching is by `core::file_identity_of`, which
		/// `snapshot_workbench_observation` names as the only way to identify a
		/// file. Whole threads survive or none of one does: a reply carries no
		/// anchor of its own, only its root does. Absent means show everything.
		void set_anchor_file(std::optional<core::file_identity> aFile);
		/// \brief Restricts the selection authority to the exact selected diff
		/// side and line; the notes keep showing the whole file.
		void               set_anchor_line(std::optional<core::source_line_ref> aLine);
		[[nodiscard]] auto has_semantic_anchor(const core::source_line_ref& aLine) const -> bool;
		/// \brief States which selected endpoints expose current PR-diff coordinates.
		///
		/// \details A GitHub current line is meaningful only against the current
		/// pull-request diff. Retained comparisons may contain the same file and
		/// numeric line at unrelated revisions, so an endpoint mismatch remains
		/// visible but is never treated as a placeable source anchor.
		void set_current_endpoint_placement(
			bool aLeftHasCurrentDiffRevision,
			bool aRightHasCurrentDiffRevision);

		[[nodiscard]] auto anchor_file() const noexcept
			-> const std::optional<core::file_identity>&;
		[[nodiscard]] auto anchor_line() const noexcept
			-> const std::optional<core::source_line_ref>&;
		/// \brief [[BPR-1132]]. How many review threads of one file are
		/// anchored on the pull request's current head, placed or not.
		[[nodiscard]] auto current_head_thread_count(const core::file_identity& aFile) const -> std::size_t;

		/// \brief [[BPR-0985]]. Whether the current row is the one the panel
		/// made current by itself, rather than one the reviewer chose.
		[[nodiscard]] auto current_is_default() const noexcept -> bool;
		/// \brief Makes one thread current as the reviewer's choice.
		void choose(const QModelIndex& aIndex);

		/// \brief Compatibility no-op; accepted conversations reveal automatically.
		void set_reveal_action(QAction* aAction);

		/// \brief Re-lays the notes after a palette or font change.
		void relayout();
		/// \brief Link destinations in a post, with the post's identity.
		void set_link_dispatch(std::function<void(const std::string&, const std::string&)> aDispatch);
		/// \brief [[BPR-1566]]. Where a reply's label menu sends About Conventional Comments.
		void set_reference_dispatch(std::function<void(core::reference_page)> aDispatch);
		/// \brief RFC-BPR-0084. Image requests and answers for the open thread's posts.
		void set_image_dispatch(std::function<void(const std::string&, std::vector<core::markdown_image_reference>)> aDispatch);
		void apply_markdown_image(const application::markdown_image_projection& aImage);
		void request_images();
		/// \brief RFC-BPR-0084 Q3. Shows or hides images in the conversation's posts.
		void set_images_shown(bool aShown);
		/// \brief [[BPR-1562]]. Code classification for the open thread's posts.
		void set_code_syntax_dispatch(std::function<void(std::vector<application::markdown_code_syntax_request>)> aDispatch);
		/// \brief [[BPR-1802]]. See `conversation_cards_view::set_permalink_repository`.
		void set_permalink_repository(std::optional<core::markdown_repository> aRepository);
		void set_permalink_dispatch(std::function<void(std::vector<application::markdown_blob_snippet_request>)> aDispatch);
		void apply_markdown_permalink_snippet(const application::markdown_blob_snippet_publication& aSnippet);
		void request_permalink_snippets();
		void apply_markdown_code_syntax(const application::markdown_code_syntax_publication& aSpans);
		void adopt_appearance(const appearance_profile& aProfile);
		/// \brief [[BPR-1083]]. The label tints and mark style for the notes.
		void set_label_marks(const feedback_mark_theme& aTheme);

		/// \brief The selection authority: the conversation model's current
		/// index. Never shown ([[BPR-1290]]).
		[[nodiscard]] auto view() const noexcept -> QTreeView*;
		[[nodiscard]] auto model() const noexcept -> github_conversation_model*;
		[[nodiscard]] auto availability_label() const noexcept -> QLabel*;
		[[nodiscard]] auto reveal_button() const noexcept -> QToolButton*;
		/// \brief [[BPR-0648]], [[BPR-1290]]. The threads as notes beside the code.
		[[nodiscard]] auto cards() const noexcept -> conversation_cards_view*;
		[[nodiscard]] auto scope_this_file_button() const noexcept -> QToolButton*;
		[[nodiscard]] auto scope_whole_pull_request_button() const noexcept -> QToolButton*;
		/// \brief Discuss: every thread in file order, with its scope and filters.
		void set_discuss(bool aDiscuss);
		/// \brief [[BPR-1808]]. Overview's Comments: the pull request's
		/// conversation in time order (`conversation_cards_view::show_pull_request_comments`)
		/// with Only new and Hide resolved as chips over it, its counts, and a
		/// message with Clear filters when the filters leave nothing. Its
		/// filters are its own, kept while Review's tray holds the panel and
		/// given back when Overview takes it again; Review's are kept the same
		/// way. Ignored while Discuss holds the panel.
		void               set_pull_request_conversation(bool aShown);
		[[nodiscard]] auto pull_request_conversation() const noexcept -> bool;
		/// \brief [[BPR-1808]]. Turns off Overview's Only new and Hide resolved.
		void clear_conversation_filters();
		/// \brief [[BPR-1808]]. Before a link opens `aIdentity` on Overview's
		/// Comments: when the filters hide it, turns them off and says so in
		/// the notice. Whether it turned any off.
		auto               reveal_in_conversation(const std::string& aIdentity) -> bool;
		[[nodiscard]] auto conversation_empty() const noexcept -> QWidget*;
		[[nodiscard]] auto conversation_empty_title() const noexcept -> QLabel*;
		[[nodiscard]] auto conversation_empty_clear() const noexcept -> QPushButton*;
		[[nodiscard]] auto clear_filters_button() const noexcept -> QToolButton*;
		/// \brief [[BPR-1337]]. Whether the availability line says only how many
		/// review threads there are. Discuss's counts then say it, and the line
		/// is shown only when it says something else. Off until told.
		void               set_availability_ordinary(bool aOrdinary);
		[[nodiscard]] auto discuss() const noexcept -> bool;
		/// \brief [[BPR-0661]]. Sets the drawer's first filter as the preference names it.
		void apply_first_filter(application::review_comments_filter aFilter);
		/// \brief [[BPR-1844]]. The filters a pull request opens with: Discuss's
		/// Only new, Hide resolved, Fold bots ([[BPR-2492]]), Replies to you and
		/// Threads you're in ([[BPR-2494]]), shown when
		/// Discuss is next entered (or now, while it shows), and Review's
		/// Comments' Only new and Hide resolved. Each place keeps its own, as
		/// it does for a reviewer's change; Overview's Comments is untouched.
		void open_with_filters(core::view_filter_choice aDiscuss, core::view_filter_choice aReviewComments);
		/// \brief [[BPR-1844]]. Told when the reviewer, by hand, changes Only
		/// new or Hide resolved in Discuss or Review's Comments, or Discuss's
		/// Fold bots, Replies to you or Threads you're in, or clears them: the view and what it shows now. A change the window makes is
		/// not told.
		void set_filter_choice_dispatch(std::function<void(core::filter_view, core::view_filter_choice)> aDispatch);
		/// \brief Only new.
		[[nodiscard]] auto filter_unread_button() const noexcept -> QToolButton*;
		/// \brief Hide resolved.
		[[nodiscard]] auto filter_unresolved_button() const noexcept -> QToolButton*;
		/// \brief [[BPR-1290]]. The filters as the tab row shows them beside
		/// the code: two icons. Discuss borrows the buttons for its own row.
		[[nodiscard]] auto read_tools() const noexcept -> QWidget*;
		[[nodiscard]] auto discuss_summary() const noexcept -> QLabel*;
		/// \brief [[BPR-0657]]. Says what a thread gesture came to: a refusal
		/// named before any provider, or the provider's answer. Empty hides it.
		void present_notice(const QString& aNotice);
		/// \brief [[BPR-1740]]. The same, with a button after the words
		/// that does what the refusal needs: one click instead of an
		/// instruction. Another notice, or an empty one, takes it away.
		void               present_notice(const QString& aNotice, const QString& aAction, std::function<void()> aDispatch);
		[[nodiscard]] auto notice_label() const noexcept -> QLabel*;
		[[nodiscard]] auto notice_action() const noexcept -> QToolButton*;
		/// \brief Discuss's scope, file and filter row.
		[[nodiscard]] auto discuss_controls() const noexcept -> QWidget*;
		/// \brief Owner amendment, 2026-12-09 ("Next file and previous file
		/// shouldn't take me out of discuss"). With Only this file on, the
		/// chosen file follows; otherwise the next file's heading comes to
		/// the top. False at the end of the list.
		auto step_discuss_file(bool aForward) -> bool;
		/// \brief The files Discuss steps through, and where it stands: the
		/// chosen file with Only this file on, else the heading at the top.
		[[nodiscard]] auto discuss_files() const -> std::vector<QString>;
		[[nodiscard]] auto discuss_file_at() const -> std::optional<std::size_t>;
		/// \brief [[BPR-1089]]. Lists exactly these conversations, the ones an
		/// Overview count counted, under a caption that says which count. The
		/// whole pull request is in scope and the other filters are off, so
		/// nothing narrows the list further. Listing again replaces it; the
		/// current thread is kept while it is listed.
		void list_conversations(std::vector<std::string> aConversations, const QString& aCaption, const QString& aDescription, const QPixmap& aMark = { });
		/// \brief Shows every conversation again.
		void               clear_listing();
		[[nodiscard]] auto listing() const noexcept -> const std::optional<std::set<std::string>>&;
		[[nodiscard]] auto listing_caption() const noexcept -> QLabel*;
		[[nodiscard]] auto clear_listing_button() const noexcept -> QToolButton*;
		/// \brief While set, the drawer holds no file's comments: Review shows
		/// a report, and the file behind it is not on screen
		/// (`core::decide_comments_drawer_content`). It holds the page given
		/// to `set_beside_report_content` (the report's chats), or says why
		/// in their place. The notes are kept as they were and come back when
		/// it is cleared.
		void               set_beside_report(bool aBeside);
		[[nodiscard]] auto beside_report() const noexcept -> bool { return BesideReport; }
		/// \brief What the drawer holds beside a report: `aContent` in place
		/// of the words that say why no file's comments show.
		void set_beside_report_content(QWidget& aContent);
		/// \brief What the drawer says in place of a file's comments beside a
		/// report when it is given nothing to hold.
		[[nodiscard]] auto beside_report_label() const noexcept -> QLabel* { return BesideReportLabel; }
		/// \brief Told when the reviewer clears the listing.
		void set_listing_cleared(std::function<void()> aCleared);
		/// \brief [[BPR-1356]]. Discuss's own scope and filters, as they are
		/// while Discuss shows and as it will restore them while it does not.
		struct discuss_view_state
		{
			cards_scope                        Scope = cards_scope::whole_pull_request;
			std::optional<core::file_identity> File;
			bool                               OnlyNew      = false;
			bool                               HideResolved = false;
			bool                               RepliesToMe  = false;
			/// [[BPR-2471]]. Threads you're in.
			bool                                 Mine = false;
			std::optional<std::set<std::string>> Listing;
		};
		[[nodiscard]] auto discuss_view() const -> discuss_view_state;
		/// \brief [[BPR-1356]]. While Discuss shows: the whole pull request
		/// for `aScope`, Only new and Hide resolved off, the listing cleared,
		/// Replies to you and [[BPR-2471]] Threads you're in off; each only
		/// when asked.
		void clear_discuss_filters(bool aScope, bool aOnlyNew, bool aHideResolved, bool aListing, bool aRepliesToMe = false, bool aMine = false);
		/// \brief RFC-BPR-0146. Puts \p aWidget at the right end of Discuss's
		/// bar, where List's bar has it: the window's List | Cards switch.
		void add_discuss_control(QWidget* aWidget);
		/// \brief RFC-BPR-0146, owner amendment of 2026-12-09: "the top bar im
		/// talking about is the one for cards and tree under discuss". The
		/// band is Discuss's one bar in both layouts: Tree's Find a thread
		/// first, its Label and Show after Replies to you. They show only on
		/// Discuss's page.
		void set_discuss_bar_extras(QWidget* aFind, QWidget* aLabel, QWidget* aShow);
		/// \brief The band back in its place at the top of the threads, after
		/// Tree has shown it.
		void restore_discuss_bar();
		/// \brief What Tree hides that Cards hides: Only new, Hide resolved
		/// and Hide bots as the band has them, Only this file's file, and the
		/// threads Threads you're in, Replies to you and a count's listing
		/// leave.
		/// RFC-BPR-0146 ([[BPR-2578]]): an empty path for Not on a file.
		[[nodiscard]] auto discuss_file_path() const -> std::optional<QString>;
		/// \brief RFC-BPR-0146 ([[BPR-2578]]). File is on, on Not on a file.
		[[nodiscard]] auto discuss_not_on_a_file() const -> bool;
		[[nodiscard]] auto discuss_within() const -> std::optional<std::set<std::string>>;
		/// \brief What Tree's Find, Label and Show leave, for Cards.
		void set_found(std::optional<std::set<std::string>> aFound);
		/// \brief Told after each change of the band's filters, the window's
		/// or the reviewer's.
		void set_discuss_filter_observer(std::function<void()> aObserver);
		/// \brief What Clear filters clears beyond the band's own toggles:
		/// Find, Label and Show.
		void set_discuss_clear_extras(std::function<void()> aClear);
		/// \brief [[BPR-2471]]. Threads you're in, Discuss's chip before
		/// Replies to you: only the threads I posted in, resolved, outdated
		/// and answered ones included, so it combines with Hide resolved.
		/// Remembered for the next pull request ([[BPR-2494]]).
		[[nodiscard]] auto filter_mine_button() const noexcept -> QToolButton*;
		/// \brief Replies to you, Discuss's chip beside Hide resolved: only
		/// the threads holding a reply to me that still waits (unread, not
		/// answered by me, not resolved), with their count for the whole pull
		/// request. Remembered for the next pull request ([[BPR-2494]]).
		[[nodiscard]] auto filter_replies_button() const noexcept -> QToolButton*;
		/// \brief The Overview's count pressed, while Discuss shows: the
		/// whole pull request, no listing, Replies to you on. The window's
		/// change, so the reviewer's filter memory and notices are not told.
		void show_replies_to_me();
		/// \brief Reads the waiting replies again: the chip's count, and the
		/// observer.
		void present_replies_to_me();
		/// \brief Told whenever the notes are laid out, and after
		/// `present_replies_to_me`: the waiting replies may have changed.
		void set_replies_to_me_observer(std::function<void()> aObserver);
		/// \brief [[BPR-1356]]. Told when the reviewer changes a Discuss scope
		/// or filter by hand.
		void set_discuss_filters_changed(std::function<void()> aChanged);
		/// \brief [[BPR-2171]]. Fold bots, the quick filter beside Hide
		/// resolved in Discuss.
		[[nodiscard]] auto fold_bots_button() const noexcept -> QToolButton*;
		/// \brief [[BPR-2171]]. Only this file, the one toggle that replaced
		/// the Pull request and File choice.
		[[nodiscard]] auto only_this_file_button() const noexcept -> QToolButton*;

		/// \brief RFC-BPR-0146 ([[BPR-2577]]). The quick filters the profile
		/// keeps on Discuss's bar, in its order. The bar shows each quick
		/// filter's chip there, Filters after them, then a pill for each other
		/// filter that is on, then Clear filters while anything narrows the list.
		void               set_quick_filters(const core::discuss_quick_filters& aQuick);
		[[nodiscard]] auto quick_filters() const noexcept -> const core::discuss_quick_filters&;
		/// \brief Told when a pin in the Filters menu ticks or unticks a quick
		/// filter: the profile's new selection, already shown here.
		void set_quick_filters_dispatch(std::function<void(const core::discuss_quick_filters&)> aDispatch);
		/// \brief Told when Edit Quick Filters… is chosen.
		void set_edit_quick_filters(std::function<void()> aEdit);
		/// \brief Tree's Find, Label and Show as the bar presents them.
		struct discuss_extras
		{
			bool    Label = false;
			QString LabelText;
			bool    Show = false;
			QString ShowText;
			/// Find a thread holds words.
			bool Finding = false;

			auto operator==(const discuss_extras&) const -> bool = default;
		};
		void present_discuss_extras(const discuss_extras& aExtras);
		/// \brief Fills the Filters menu's Label and Show menus.
		void set_discuss_extra_menus(std::function<void(core::discuss_filter, QMenu&)> aFill);
		/// \brief Turns Label or Show off, for its pill's ×.
		void               set_discuss_extra_clear(std::function<void(core::discuss_filter)> aClear);
		[[nodiscard]] auto filters_button() const noexcept -> QToolButton*;
		/// \brief The Filters menu while it is open.
		[[nodiscard]] auto filters_menu() const noexcept -> QMenu*;
		/// \brief Where \p aFilter's pin is in the open Filters menu, in its
		/// coordinates; empty while it is closed.
		[[nodiscard]] auto filters_menu_pin(core::discuss_filter aFilter) const -> QRect;
		void               open_filters_menu();
		[[nodiscard]] auto filter_pill(core::discuss_filter aFilter) const noexcept -> QWidget*;
		[[nodiscard]] auto filter_pill_off(core::discuss_filter aFilter) const noexcept -> QToolButton*;
		/// \brief What the bar shows, as last arranged.
		[[nodiscard]] auto bar_plan() const noexcept -> const core::discuss_bar_plan&;
		/// \brief How many rows the bar took when last laid out.
		[[nodiscard]] auto bar_rows() const noexcept -> int;
		/// \brief Whether \p aFilter is on.
		[[nodiscard]] auto filter_on(core::discuss_filter aFilter) const -> bool;

		/// \brief [[BPR-1781]]. What the new-comment composer asks: open the
		/// draft, keep its text, or send it. The window decides each.
		using new_comment_dispatch = std::function<void(core::conversation_reply_action, const QString&)>;
		/// \brief [[BPR-1781]]. Offers the composer for a new comment on the
		/// pull request under the conversation (Overview's Comments), or
		/// takes it away (Review, Discuss). Its text is kept either way.
		void set_new_comment_offered(bool aOffered);
		void set_new_comment_dispatch(new_comment_dispatch aDispatch);
		/// \brief [[BPR-1781]]. The host's presentation of the conversation's
		/// open draft; the composer takes the one for a new comment, and an
		/// end after Send clears it.
		void               present_new_comment(const std::optional<thread_reply_presentation>& aDraft);
		[[nodiscard]] auto new_comment() const noexcept -> QWidget* { return NewComment; }
		[[nodiscard]] auto new_comment_editor() const noexcept -> QPlainTextEdit* { return NewCommentEdit; }
		[[nodiscard]] auto new_comment_send() const noexcept -> QPushButton* { return NewCommentSend; }
		[[nodiscard]] auto new_comment_status() const noexcept -> QLabel* { return NewCommentStatus; }

	private:
		/// \brief Tells the notes which thread the selection authority is on.
		void synchronize_current();
		void show_loaded_page();
		void refresh_summary();
		void refresh_conversation_summary();
		void refresh_projection();
		void arrange_filters();

		QLabel*         AvailabilityLabel = nullptr;
		QToolButton*    RevealButton      = nullptr;
		QStackedWidget* Stack             = nullptr;
		/// The page the stack shows in place of a file's comments beside a
		/// report, and whether it does.
		QLabel*                    BesideReportLabel = nullptr;
		bool                       BesideReport      = false;
		QTreeView*                 View              = nullptr;
		github_conversation_model* Model             = nullptr;
		conversation_cards_view*   Cards             = nullptr;
		QWidget*                   DiscussControls   = nullptr;
		/// [[BPR-1337]]. The band's wrapping row, the filters' place in it and
		/// Clear filters.
		discuss_flow_layout* DiscussFlow  = nullptr;
		QToolButton*         ClearFilters = nullptr;
		/// [[BPR-2577]]. Filters, its menu while open, the pills, the quick
		/// filters, Tree's extras as presented, and the last plan.
		QToolButton*                   FiltersButton = nullptr;
		QPointer<discuss_filters_menu> FiltersMenu;
		struct pill_widgets
		{
			QWidget*     Pill    = nullptr;
			QLabel*      Caption = nullptr;
			QToolButton* Off     = nullptr;
		};
		std::array<pill_widgets, core::discuss_filter_count>    Pills{ };
		core::discuss_quick_filters                             Quick = core::default_discuss_quick_filters();
		discuss_extras                                          Extras;
		core::discuss_bar_plan                                  Plan;
		std::function<void(const core::discuss_quick_filters&)> QuickFiltersDispatch;
		std::function<void()>                                   EditQuickFilters;
		std::function<void(core::discuss_filter, QMenu&)>       DiscussExtraMenus;
		std::function<void(core::discuss_filter)>               DiscussExtraClear;
		void                                                    arrange_bar();
		void                                                    turn_off(core::discuss_filter aFilter);
		[[nodiscard]] auto                                      face_of(core::discuss_filter aFilter) const -> QWidget*;
		[[nodiscard]] auto                                      pill_text(core::discuss_filter aFilter) const -> QString;
		bool                                                    AvailabilityOrdinary = false;
		QWidget*                                                ReadTools            = nullptr;
		QHBoxLayout*                                            ReadToolsRow         = nullptr;
		QWidget*                                                ScopeBox             = nullptr;
		QToolButton*                                            ScopeThisFile        = nullptr;
		QToolButton*                                            ScopeWholePr         = nullptr;
		QComboBox*                                              DiscussFileChoice    = nullptr;
		QToolButton*                                            FilterUnread         = nullptr;
		QToolButton*                                            FilterUnresolved     = nullptr;
		/// [[BPR-2171]]. Fold bots, Discuss's quick filter, remembered with
		/// Only new and Hide resolved ([[BPR-2492]]).
		QToolButton* FilterBots = nullptr;
		/// Replies to you, Discuss's, and who is told what waits.
		QToolButton* FilterReplies = nullptr;
		/// [[BPR-2471]]. Threads you're in, Discuss's.
		QToolButton*          FilterMine = nullptr;
		std::function<void()> RepliesObserver;
		/// RFC-BPR-0146. Puts the band on the page's bar frame in Discuss
		/// (`discuss_page`), and on its own margins elsewhere.
		void align_band();
		/// RFC-BPR-0146. The window's List | Cards switch, at the bar's right end.
		QPointer<QWidget>                    LayoutControl;
		std::vector<QPointer<QWidget>>       BarExtras;
		QVBoxLayout*                         DiscussColumn = nullptr;
		std::optional<std::set<std::string>> Found;
		std::function<void()>                DiscussFilterObserver;
		std::function<void()>                DiscussClearExtras;
		QLabel*                              DiscussSummary = nullptr;
		/// [[BPR-1089]]. The drill-down's caption and its clear button.
		QWidget*                             ListingRow     = nullptr;
		QLabel*                              ListingMark    = nullptr;
		QLabel*                              ListingCaption = nullptr;
		QToolButton*                         ClearListing   = nullptr;
		std::optional<std::set<std::string>> Listing;
		std::function<void()>                ListingCleared;
		std::function<void()>                DiscussFiltersChanged;
		void                                 apply_filters();
		QWidget*                             NewComment       = nullptr;
		QPlainTextEdit*                      NewCommentEdit   = nullptr;
		QPushButton*                         NewCommentSend   = nullptr;
		QLabel*                              NewCommentStatus = nullptr;
		new_comment_dispatch                 NewCommentDispatch;
		bool                                 NewCommentOpened   = false;
		bool                                 NewCommentSent     = false;
		bool                                 NewCommentApplying = false;
		QWidget*                             NoticeRow          = nullptr;
		QLabel*                              Notice             = nullptr;
		QToolButton*                         NoticeAction       = nullptr;
		std::function<void()>                NoticeDispatch;
		bool                                 Discuss            = false;
		bool                                 HasThreads         = false;
		bool                                 DiscussInitialized = false;
		std::set<core::source_line_ref>      SemanticAnchors;
		std::string                          DiscussSelection;
		cards_scope                          DiscussScope = cards_scope::whole_pull_request;
		discuss_filters                      DiscussFilters;
		discuss_filters                      ReadFilters;
		/// [[BPR-1844]]. Where a reviewer's own filter change is told, and
		/// the Discuss filters a pull request opens with.
		std::function<void(core::filter_view, core::view_filter_choice)> FilterChoiceDispatch;
		core::view_filter_choice                                         DiscussOpening;
		void                                                             tell_filter_choice();
		/// [[BPR-1808]]. Overview's Comments: shown, its filters while it does
		/// not show, and its filtered-empty message.
		bool            Conversation = false;
		discuss_filters ConversationFilters;
		QWidget*        ConversationEmpty       = nullptr;
		QLabel*         ConversationEmptyTitle  = nullptr;
		QLabel*         ConversationEmptyDetail = nullptr;
		QPushButton*    ConversationEmptyClear  = nullptr;
		/// [[BPR-0985]]. The panel made the current row current by itself;
		/// the reviewer did not choose it.
		bool DefaultCurrent = false;
		/// [[BPR-1682]]. A snapshot is adopted, so the notes' page is
		/// the one to show whenever it has a note, my draft included.
		bool Adopted = false;
		/// The file whose threads are shown, or nothing for all of them.
		std::optional<core::file_identity>   AnchorFile;
		std::optional<core::file_identity>   DiscussFile;
		std::optional<core::source_line_ref> AnchorLine;
		bool                                 LeftHasCurrentDiffRevision  = true;
		bool                                 RightHasCurrentDiffRevision = true;
		/// Retained so a change of anchor file re-filters without waiting for
		/// the next projection.
		std::vector<application::github_conversation_projection> Retained;
		/// [[BPR-0673]]. The file identity of each retained node's path, index
		/// for index. Derived once per adopted forest.
		std::vector<core::file_identity> RetainedFiles;
		/// Path identities already derived, kept between conversation lists.
		core::known_file_identities                              KnownFiles;
		std::vector<application::github_conversation_projection> Shown;
		/// [[BPR-1841]]. The core's projected resolution per thread, laid over
		/// the retained read whenever the shown forest is made.
		std::map<std::string, bool> ProjectedResolutions;
		/// [[BPR-0972]]. Per adopted forest: every node that has a root, by its
		/// root's file, so anchoring to a file visits that file's nodes only.
		std::vector<std::pair<core::file_identity, std::size_t>> RetainedByRootFile;
		std::vector<std::optional<std::size_t>>                  RetainedRoot;
		/// [[BPR-0972]]. The retained forest with the current endpoint
		/// placement, handed to the notes only when either changes.
		std::vector<application::github_conversation_projection> PlacedRetained;
		std::vector<application::github_conversation_projection> EarlierRetained;
		std::map<core::file_identity, std::size_t>               CurrentThreadCounts;
		bool                                                     PlacedStale            = true;
		std::uint64_t                                            ProjectionNodesVisited = 0U;

		void               index_retained();
		[[nodiscard]] auto anchored() -> std::vector<application::github_conversation_projection>;

	public:
		/// \brief [[BPR-0972]]. Retained nodes visited while re-filtering.
		[[nodiscard]] auto projection_nodes_visited() const noexcept -> std::uint64_t;
	};
} // namespace bpr::qt

#endif // BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_GITHUB_CONVERSATION_PANEL_HPP
