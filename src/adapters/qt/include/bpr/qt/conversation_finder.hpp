#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_CONVERSATION_FINDER_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_CONVERSATION_FINDER_HPP

#include "bpr/application/github_projection.hpp"
#include "bpr/application/overview_feedback.hpp"
#include "bpr/core/diff_model.hpp"
#include "bpr/core/discuss_layout.hpp"
#include "bpr/core/discuss_preferences.hpp"
#include "bpr/core/discuss_tree.hpp"
#include "bpr/core/view_filter_memory.hpp"
#include "bpr/core/workbench_interaction.hpp"
#include "bpr/qt/conversation_cards_view.hpp"
#include "bpr/qt/feedback_label_marks.hpp"

#include <QColor>
#include <QFont>
#include <QPointer>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

class QAbstractButton;
class QLineEdit;
class QListView;
class QMenu;
class QStackedWidget;
class QTextDocument;

namespace bpr::qt::detail {
	struct note_preview;
}

/// \file
/// \brief [[BPR-1293]] [[BPR-1341]]. Threads: every thread in the pull request
/// that is on a file, grouped by file, for finding one and going to it.
/// \details Presentation only, drawn as the owner's accepted prototype v2
/// (`docs/design/BPR-1290-inline-drawer-v2`) draws its finder. It reads the
/// conversation projection the Comments drawer reads, the ledger's read state
/// and [[BPR-1087]]'s label lists, and decides nothing about any of them: a
/// pick is reported, and the window turns it into the file selection and the
/// thread opening that already exist. [[BPR-1356]]: a pick names the
/// destination its gesture asked for and the core decides where it opens.
///
/// RFC-BPR-0146 ([[BPR-2576]]): this is Discuss's Tree layout (owner
/// amendment, 2026-12-08, accepting `docs/design/discuss-tree-rails-v1`).
/// Every post is one line on the rails the core shapes
/// (`core::shape_discuss_tree`); a thread's first comment is its row, and
/// its counts open the thread. One click opens a post's words under its
/// line, one at a time; a click on a rail folds the post it comes from.
/// Nothing on a line changes the layout, and the row acted on never moves
/// where the list can scroll (`core::keep_list_row`).
namespace bpr::qt {
	/// \brief One post as the finder shows it.
	struct finder_post
	{
		std::string Id;
		QString     Author;
		/// The body as written, for search and the preview.
		QString Body;
		/// The body after its recognized header, as written. [[BPR-2300]]:
		/// the row shows its excerpt, as Discuss's closed note does.
		QString                             Words;
		std::optional<core::feedback_label> Label;
		feedback_mark_emphasis              Emphasis;
		/// The post it answers, by index in its conversation; none for the
		/// first post.
		std::optional<std::size_t> Parent;
		bool                       Unread = false;
		bool                       Mine   = false;
		/// When GitHub says it was written, ISO 8601; empty for none.
		QString At;
	};

	/// \brief [[BPR-2300]]. The words a row shows on its one line, as drawn
	/// at its width.
	struct finder_row_words
	{
		/// The words, ending with an ellipsis when some were left out.
		QString Text;
		/// The runs of `Text` in the code font, in order.
		QStringList Code;
		/// One quiet word per kind of block that is not words.
		QStringList Tokens;
	};

	/// \brief One conversation on a file.
	struct finder_conversation
	{
		/// The thread root's identity; `draft:unpublished` for my draft.
		std::string              Id;
		QString                  Path;
		std::uint32_t            Line     = 0U;
		bool                     Resolved = false;
		bool                     Draft    = false;
		std::vector<finder_post> Posts;
		std::size_t              Unread = 0U;
		/// [[BPR-1779]]. A review that carried no comment, kept for its
		/// verdict: "Approved" or "Changes requested". Its row shows the word;
		/// no comment's body is shown as the review's.
		QString Verdict;
		/// [[BPR-2092]]. One of my saved drafts: its identity, whether the
		/// review carries it, and whether it is a reply. Its `Id` is
		/// `draft:saved:<identity>`.
		std::uint64_t DraftId  = 0U;
		bool          InReview = false;
		bool          Reply    = false;
		/// RFC-BPR-0127 ([[BPR-2159]]). One of my Local comments: `Draft` is
		/// also set (it is mine and unsent); its `Id` is `local:<identity>`.
		bool Local = false;
		/// [[BPR-2504]]. Every post is a bot's, by the rule Discuss folds
		/// bots by (`core::bots_alone`) and this repository's marks. Never
		/// set on one of mine.
		bool BotsAlone = false;
	};

	/// \brief The tree's reading of a conversation's posts.
	[[nodiscard]] auto finder_tree_posts(const std::vector<finder_post>& aPosts) -> std::vector<core::discuss_tree_post>;

	/// \brief How long ago \p aAt (ISO 8601) was, as a line's time shows it:
	/// "40m", "8h", "3d", "5w", then the date; empty for no time.
	[[nodiscard]] auto finder_age_text(const QString& aAt, std::int64_t aNow) -> QString;

	/// \brief The conversations on a file, from the drawer's forest and the
	/// ledger's read state, in path order and then line order.
	/// \details Pull request comments and review bodies, which are not on a
	/// file, come last under "Not on a file", in time order ([[BPR-1779]]):
	/// a review with no body is listed only for Approved or Changes
	/// requested, its comments being the threads on their files. Until the
	/// read state is known nothing is new.
	[[nodiscard]] auto finder_conversations_of(const std::vector<application::github_conversation_projection>& aForest,
											   const std::vector<thread_read_state>& aReadState, bool aReadStateKnown,
											   const QString& aViewer) -> std::vector<finder_conversation>;

	/// \brief RFC-BPR-0127 ([[BPR-2159]]). The state filter: every row, or
	/// only the published threads, my drafts, or my Local comments.
	enum class finder_state : std::uint8_t {
		all,
		published,
		draft,
		local,
	};

	/// \brief The state filter's words: "All", "Published", "Draft", "Local".
	[[nodiscard]] auto finder_state_text(finder_state aState) -> QString;

	/// \brief What the finder shows: the search and its three filters.
	struct finder_filters
	{
		/// Words, a person, a file or a line number.
		QString Search;
		/// Only conversations with a post newer than what I have read.
		bool OnlyNew = false;
		/// Hide resolved conversations.
		bool HideResolved = false;
		/// [[BPR-2504]]. Hide bot threads with no human comment
		/// (`finder_conversation::BotsAlone`).
		bool HideBots = false;
		/// Only conversations whose label this is ([[BPR-1087]]'s counting).
		std::optional<core::feedback_label> Label;
		/// RFC-BPR-0127 ([[BPR-2159]]), from [[BPR-2092]]'s My drafts. Which
		/// state's rows show. Under Draft or Local no other filter hides one
		/// of mine. A way to find them, not a view to keep: a window starts
		/// on All.
		finder_state State = finder_state::all;
		/// RFC-BPR-0146, owner amendment of 2026-12-09. Discuss's one bar
		/// filters Tree as it filters Cards: Only this file's file (none for
		/// the whole pull request) ...
		std::optional<QString> File;
		/// ... and the threads Threads you're in and Replies to you leave,
		/// by root identity; none while neither is on. My drafts and Local
		/// comments stay, as Cards keeps them.
		std::optional<std::set<std::string>> Within;

		auto operator==(const finder_filters&) const -> bool = default;
	};

	/// \brief Whether one post is found by a search, lowercase and trimmed.
	[[nodiscard]] auto finder_post_found(const finder_post& aPost, const QString& aSearch) -> bool;

	/// \brief My unpublished comment, shown with a lock on its file's group.
	struct finder_draft
	{
		core::file_identity File;
		/// One-based.
		std::uint32_t Line = 0U;
		QString       Body;
		QString       Author;
		/// [[BPR-2092]]. The saved draft it is, or 0 before it is saved.
		std::uint64_t Id = 0U;

		auto operator==(const finder_draft&) const -> bool = default;
	};

	/// \brief [[BPR-2092]]. One of my saved drafts, as the core's roster
	/// places it: Threads lists it in its file's group, labelled Draft.
	struct finder_saved_draft
	{
		std::uint64_t Id = 0U;
		QString       Path;
		/// One-based; 0 for a reply bound to its thread.
		std::uint32_t Line = 0U;
		QString       Body;
		bool          InReview = false;
		bool          Reply    = false;

		auto operator==(const finder_saved_draft&) const -> bool = default;
	};

	/// \brief [[BPR-2092]]. The thread identity a saved draft's row has.
	inline constexpr std::string_view finder_saved_draft_prefix = "draft:saved:";

	/// \brief RFC-BPR-0127 ([[BPR-2159]]). One of my Local comments on a
	/// file: Threads lists it in its file's group, marked Local.
	struct finder_local_comment
	{
		std::uint64_t Id = 0U;
		QString       Path;
		/// One-based; 0 for one on the whole file.
		std::uint32_t Line = 0U;
		QString       Body;
		bool          Reply = false;

		auto operator==(const finder_local_comment&) const -> bool = default;
	};

	/// \brief RFC-BPR-0127. The thread identity a Local comment's row has,
	/// the same as its card's in Comments.
	inline constexpr std::string_view finder_local_prefix = "local:";

	/// \brief Where Review is: the file it shows, the thread open in its
	/// drawer and the post a pick named in it.
	struct finder_reading
	{
		std::optional<core::file_identity> File;
		std::string                        Thread;
		std::string                        Post;

		auto operator==(const finder_reading&) const -> bool = default;
	};

	/// \brief Where a conversation is: its root, one of its posts, its file.
	struct finder_location
	{
		std::string Thread;
		std::string Post;
		QString     Path;

		auto operator==(const finder_location&) const -> bool = default;
	};

	/// \brief A pick: the conversation, the post to open it at, and where the
	/// gesture asked for it ([[BPR-1356]]): a double click, Return and Open
	/// in Review ask for Review. RFC-BPR-0146: reading a post here is not a
	/// pick; it opens under its line.
	using finder_pick_dispatch = std::function<void(const finder_location&, core::workbench_thread_destination)>;

	/// \brief [[BPR-1582]]. The row menu's Mark as read (true) or Mark as
	/// unread (false) for one thread, by its root's identity.
	using finder_read_dispatch = std::function<void(const std::string&, bool)>;

	/// \brief RFC-BPR-0146 ([[BPR-2576]]). What an open post's actions under
	/// its words ask for.
	enum class finder_post_action : std::uint8_t {
		reply,
		quote,
		resolve,
		open_in_review,
	};

	/// \brief Where an open post's action goes: the post and what it asks.
	using finder_post_action_dispatch = std::function<void(const finder_location&, finder_post_action)>;

	class finder_model;
	class finder_list;
	class finder_chip;

	/// \brief The Threads page.
	class conversation_finder final : public QWidget
	{
	public:
		explicit conversation_finder(QWidget* aParent = nullptr);
		~conversation_finder() override;

		conversation_finder(const conversation_finder&)                    = delete;
		auto operator=(const conversation_finder&) -> conversation_finder& = delete;
		conversation_finder(conversation_finder&&)                         = delete;
		auto operator=(conversation_finder&&) -> conversation_finder&      = delete;

		/// \brief Adopts the drawer's forest. Rebuilt when next shown.
		void adopt(const std::vector<application::github_conversation_projection>& aForest);
		void clear();
		/// \brief The ledger's read state, as the drawer adopts it.
		void set_read_state(std::vector<thread_read_state> aState);
		void set_thread_read_state(const std::string& aThread, std::vector<std::string> aUnreadPosts);
		/// \brief [[BPR-1841]]. Each thread's resolution as the core projects
		/// it now, by thread identity. A built list changes the named rows in
		/// place and filters again; it is not rebuilt.
		void present_thread_resolutions(std::map<std::string, bool> aResolved);
		void set_viewer_login(const QString& aLogin);
		/// \brief [[BPR-2504]]. This repository's bot marks, the ones Discuss
		/// folds by; a built list decides its threads again and filters.
		void set_author_bots(core::author_bot_marks aMarks);
		/// \brief [[BPR-2504]]. Whether Threads treats the login as a bot:
		/// `core::author_is_bot` with the marks it holds.
		[[nodiscard]] auto treats_as_bot(std::string_view aLogin) const -> bool;
		/// \brief [[BPR-1087]]'s conversations per label; none before counts.
		void set_labels(std::optional<application::conversation_labels_projection> aLabels);
		void set_label_marks(const feedback_mark_theme& aTheme);
		/// \brief The blue of what is new and the amber of where you are.
		void set_colours(const QColor& aNew, const QColor& aRoute);
		/// \brief [[BPR-2092]]. The theme's attention amber, which marks a
		/// draft the review does not carry.
		void set_attention_colour(const QColor& aColour);
		void set_code_font(const QFont& aFont);
		void set_draft(std::optional<finder_draft> aDraft);
		/// \brief [[BPR-2092]]. Every saved draft of mine on a file.
		void               set_saved_drafts(std::vector<finder_saved_draft> aDrafts);
		[[nodiscard]] auto saved_drafts() const noexcept -> const std::vector<finder_saved_draft>&;
		/// \brief [[BPR-2092]]. My drafts: shows only my drafts, with the
		/// cursor on the first in \p aPath (a file, or a folder's files), or
		/// on the first of all with an empty path.
		auto show_drafts(const QString& aPath) -> bool;
		/// \brief RFC-BPR-0127 ([[BPR-2159]]). Every Local comment of mine on
		/// a file.
		void               set_local_comments(std::vector<finder_local_comment> aComments);
		[[nodiscard]] auto local_comments() const noexcept -> const std::vector<finder_local_comment>&;
		/// \brief RFC-BPR-0127. The state filter on \p aState, with the
		/// cursor on its first row in \p aPath, as `show_drafts` does.
		auto show_state(finder_state aState, const QString& aPath) -> bool;
		/// \brief RFC-BPR-0127. How many rows each state's choice shows.
		[[nodiscard]] auto state_count(finder_state aState) -> std::size_t;
		void               set_reading(finder_reading aReading);
		/// \brief Shown as the page: the search has focus and the cursor is on
		/// the conversation open in Review, or kept, or on the first row.
		/// RFC-BPR-0146: a switch of layout leaves the keyboard on the list
		/// instead (`aFocusSearch` false).
		void enter(bool aFocusSearch = true);
		/// \brief [[BPR-1586]]. Puts the cursor on a thread's row, at \p aPost
		/// when the row holds it, scrolled into view with the keyboard on the
		/// list. A filter or a folded file that hides the row is cleared, and
		/// \p aCleared says so. False when the finder has no such thread.
		auto reveal(const std::string& aThread, const std::string& aPost, bool* aCleared = nullptr) -> bool;
		void set_pick_dispatch(finder_pick_dispatch aDispatch);
		/// \brief [[BPR-1582]]. Where the row menu's Mark as read and Mark as
		/// unread go.
		void set_read_dispatch(finder_read_dispatch aDispatch);
		/// \brief RFC-BPR-0127 ([[BPR-2159]]). The row menu's Make Draft on
		/// my Local comment (`aKeepLocal` false, its Local identity) or Keep
		/// Local on my saved draft (true, its draft identity).
		void set_move_dispatch(std::function<void(std::uint64_t, bool)> aDispatch);
		/// \brief The row menu's Make Draft or Keep Local, while it is open.
		[[nodiscard]] auto move_action() const noexcept -> QAction*;
		/// \brief [[BPR-1699]]. Where the row menu's Mark All from an
		/// author as Read goes, with the GitHub login, and how many of that
		/// author's posts on the pull request are new; without a count the
		/// rows' own posts are counted.
		void set_author_read_dispatch(std::function<void(const std::string&)> aDispatch, std::function<std::size_t(const QString&)> aUnreadCount = { });
		/// \brief [[BPR-1584]], [[BPR-2299]]. How wide the rows grow on a
		/// wide page: Threads' width as the core resolved it; none for the
		/// whole page. RFC-BPR-0146: narrower than the page, the rows are a
		/// centred column, the one Cards reads its threads in.
		void               set_reading_limit(std::optional<std::uint32_t> aLimit);
		[[nodiscard]] auto reading_limit() const noexcept -> std::optional<std::uint32_t>;
		/// \brief Esc on an empty search.
		void set_leave_dispatch(std::function<void()> aDispatch);

		[[nodiscard]] auto filters() const noexcept -> const finder_filters&;
		/// \brief The threads Find, Label and Show leave, by root identity,
		/// for Cards to list the same; none while none of the three is on.
		/// \details A saved draft names its card's identity in Cards (its
		/// thread for a reply), a Local comment its Local card's.
		[[nodiscard]] auto found_threads() const -> std::optional<std::set<std::string>>;
		/// \brief RFC-BPR-0146 ([[BPR-2578]]). My drafts and Local comments
		/// that Tree lists under every filter, as Cards' notes, labelled as
		/// their rows are.
		[[nodiscard]] auto listed_notes() const -> std::vector<conversation_cards_view::discuss_note>;
		/// \brief RFC-BPR-0146 ([[BPR-2578]]). Goes where Return on my row \p aId
		/// goes; false when it has nowhere to go (a comment on no file).
		auto open_mine(const std::string& aId) -> bool;
		/// \brief Told after every change of what Tree lists.
		void set_filters_observer(std::function<void()> aObserver);
		/// \brief The search field's frame: its lens, the field, Clear and
		/// the key, which Discuss's one bar shows in both layouts.
		[[nodiscard]] auto search_box() const -> QWidget*;
		void               set_filters(finder_filters aFilters);
		/// \brief [[BPR-1844]]. Told when the reviewer, by hand, changes Only
		/// new or Hide resolved, or shows all threads again: what they are
		/// now. `set_filters` is the window's change and is not told.
		void               set_filter_choice_dispatch(std::function<void(core::view_filter_choice)> aDispatch);
		[[nodiscard]] auto conversations() const -> const std::vector<finder_conversation>&;
		/// \brief The shown rows' keys, in order: `file:<path>` for a file's
		/// header, `row:<thread>/<post>` for a post's line (the first post's
		/// is the thread's row), `more:<thread>/<post>` for a folded post's
		/// "N replies".
		[[nodiscard]] auto shown_keys() const -> std::vector<std::string>;
		/// \brief The row under the keyboard cursor, by key.
		[[nodiscard]] auto cursor_key() const -> std::string;
		/// \brief The post under the keyboard cursor on its row, or empty.
		[[nodiscard]] auto cursor_post() const -> std::string;
		/// \brief A row's rectangle in the list's viewport.
		[[nodiscard]] auto row_rect(const std::string& aRowKey) const -> QRect;
		/// \brief RFC-BPR-0146. A post's avatar on its line.
		/// \brief The counts, the new post's dot and the time at a line's
		/// right end.
		[[nodiscard]] auto trailing_rect(const std::string& aRowKey) const -> QRect;
		[[nodiscard]] auto avatar_rect(const std::string& aRowKey) const -> QRect;
		/// \brief RFC-BPR-0146. "N posts · N new" and its caret at the end of
		/// a thread's first line, which open and close the thread; empty on
		/// any other line and on a thread of one post.
		[[nodiscard]] auto disclosure_rect(const std::string& aRowKey) const -> QRect;
		/// \brief RFC-BPR-0146. The column a click on the rail of the post on
		/// \p aRowKey folds it by, beside the line under it; empty when that
		/// post has no rail to fold by.
		[[nodiscard]] auto rail_rect(const std::string& aRowKey) const -> QRect;
		/// \brief RFC-BPR-0146. A folded post's "N replies" button, on its
		/// `more:` line.
		[[nodiscard]] auto folded_replies_rect(const std::string& aMoreKey) const -> QRect;
		/// \brief RFC-BPR-0146. An action under an open post's words; empty
		/// while the post is closed or does not offer it.
		[[nodiscard]] auto action_rect(const std::string& aRowKey, finder_post_action aAction) const -> QRect;
		/// \brief RFC-BPR-0146. The posts whose avatars are ringed: the lit
		/// branch, by row key, first comment first.
		[[nodiscard]] auto lit_rows() const -> std::vector<std::string>;
		/// \brief RFC-BPR-0146. The rail under the pointer, by the row key of
		/// the post it belongs to; empty for none.
		[[nodiscard]] auto hovered_rail() const -> std::string;
		/// \brief RFC-BPR-0146. The page's column in the list's viewport, its
		/// left edge and its width: the one Cards reads its threads in.
		[[nodiscard]] auto column() const -> std::pair<int, int>;
		/// \brief RFC-BPR-0146. The page's bar: the search, the filters and,
		/// at its right end, the List | Cards switch.
		[[nodiscard]] auto bar() const noexcept -> QWidget*;
		/// \brief RFC-BPR-0146. The line-number tag at the start of a thread's
		/// first line; empty on a line without one.
		[[nodiscard]] auto line_number_rect(const std::string& aRowKey) const -> QRect;
		/// \brief [[BPR-1356]]. The row menu while it is open, or null: Open in
		/// Review, the default, and Open Thread or Close Thread (RFC-BPR-0146),
		/// each showing its key. It
		/// and its items are made for each opening and go when it closes, as
		/// the code's menu does, so its keys are never a window's.
		[[nodiscard]] auto row_menu() const noexcept -> QMenu*;
		[[nodiscard]] auto open_in_review_action() const noexcept -> QAction*;
		[[nodiscard]] auto read_here_action() const noexcept -> QAction*;
		/// \brief RFC-BPR-0146. Where an open post's Reply, Quote, Resolve and
		/// Open in Review go.
		void set_post_action_dispatch(finder_post_action_dispatch aDispatch);
		/// \brief RFC-BPR-0146. Puts \p aWidget at the bar's right end, where
		/// Cards' bar has it: the window's Tree | Cards switch.
		void add_bar_widget(QWidget* aWidget);
		/// \brief RFC-BPR-0146. Opens or closes a thread, as its counts do:
		/// open, every post is a line on its rails.
		void               toggle_thread(const std::string& aThread);
		[[nodiscard]] auto thread_open(const std::string& aThread) const -> bool;
		/// \brief Owner amendment, 2026-12-09. Expand all (true) or Collapse
		/// all (false): every thread, the line under the keys kept in place.
		void expand_all(bool aOpen);
		/// \brief What Expand all and Collapse all would change among the
		/// threads shown.
		[[nodiscard]] auto expansion_offer() const -> core::discuss_expansion_offer;
		/// \brief Told when a thread opens or closes, so the window can offer
		/// Expand all and Collapse all again.
		void set_expansion_observer(std::function<void()> aObserver);
		/// \brief RFC-BPR-0146. Which threads are open: the one rule Cards
		/// keeps too, so switching layout opens and closes nothing.
		[[nodiscard]] auto expansion() const noexcept -> const core::discuss_expansion&;
		void               set_expansion(core::discuss_expansion aExpansion);
		/// \brief Owner amendment, 2026-12-09. Discuss's one bar, the very
		/// widget Cards shows, at Tree's top in place of Tree's own bar; null
		/// gives it back and shows Tree's own again.
		void host_bar(QWidget* aBar);
		/// \brief Owner amendment, 2026-12-09. A line's name and its label's
		/// mark (the label's Conventional Comments icon, its word in the
		/// tooltip); empty without one.
		[[nodiscard]] auto name_rect(const std::string& aRowKey) const -> QRect;
		[[nodiscard]] auto label_rect(const std::string& aRowKey) const -> QRect;
		/// \brief The name a line shows, cut only when its line has no room.
		[[nodiscard]] auto shown_name(const std::string& aRowKey) const -> QString;
		/// \brief The files Discuss lists in Tree, in order, by path; pull
		/// request comments are the empty path.
		[[nodiscard]] auto listed_files() const -> std::vector<QString>;
		/// \brief Owner amendment, 2026-12-09. Next or Previous file: the
		/// heading of \p aPath to the list's top, the keys on it.
		auto show_file(const QString& aPath) -> bool;
		/// \brief The file of the line under the keys, or of the first line
		/// in view; none with nothing listed.
		[[nodiscard]] auto current_file() const -> std::optional<QString>;
		/// \brief RFC-BPR-0146. Opens or closes the post on \p aRowKey under
		/// its line, as a click and Space do; one at a time, and the row stays
		/// where it is while the list can scroll.
		void toggle_post(const std::string& aRowKey);
		/// \brief The post open under its line, by row key, or empty.
		[[nodiscard]] auto opened_post() const -> std::string;
		/// \brief RFC-BPR-0146. Folds or unfolds the post on \p aRowKey, as a
		/// click on its rail or its "N replies" does. A thread's first post
		/// closes its thread instead.
		void               toggle_fold_post(const std::string& aRowKey);
		[[nodiscard]] auto post_folded(const std::string& aRowKey) const -> bool;
		/// \brief RFC-BPR-0146 AC12. The space under the last row that keeps
		/// the row acted on in place.
		[[nodiscard]] auto list_space() const noexcept -> core::discuss_list_space;
		/// \brief [[BPR-1582]]. Mark as read or Mark as unread, as the
		/// thread's read state decides, while the menu is open.
		[[nodiscard]] auto read_action() const noexcept -> QAction*;
		/// \brief [[BPR-1699]]. Mark All from the row's or the picked
		/// post's author as Read, while the menu is open; none for my post.
		[[nodiscard]] auto author_read_action() const noexcept -> QAction*;
		/// \brief Opens the row menu for one line at a point of the list's
		/// viewport.
		void popup_row_menu(const std::string& aRowKey, QPoint aPosition);
		/// \brief How many conversations each label counts among those shown.
		[[nodiscard]] auto label_counts() const -> std::map<core::feedback_label, std::size_t>;
		/// \brief [[BPR-2300]]. The words a line shows, at its width now.
		[[nodiscard]] auto row_words(const std::string& aRowKey) const -> finder_row_words;
		/// \brief The accessible text of one row.
		[[nodiscard]] auto row_text(const std::string& aRowKey) const -> QString;
		[[nodiscard]] auto search_field() const noexcept -> QLineEdit*;
		[[nodiscard]] auto only_new_button() const noexcept -> QAbstractButton*;
		[[nodiscard]] auto hide_resolved_button() const noexcept -> QAbstractButton*;
		/// \brief [[BPR-2504]]. Hide bot threads, beside Hide resolved.
		[[nodiscard]] auto hide_bots_button() const noexcept -> QAbstractButton*;
		/// \brief RFC-BPR-0127 ([[BPR-2159]]), once My drafts: the state
		/// filter, naming its choice and its count; it opens the four choices.
		[[nodiscard]] auto drafts_button() const noexcept -> QAbstractButton*;
		/// \brief The state filter's menu, while it is open.
		[[nodiscard]] auto state_menu() const noexcept -> QMenu*;
		[[nodiscard]] auto label_button() const noexcept -> QAbstractButton*;
		/// \brief [[BPR-2577]]. Fills \p aMenu with the Label menu's or the
		/// Show menu's choices, for Discuss's Filters menu.
		void               fill_label_menu(QMenu& aMenu);
		void               fill_state_menu(QMenu& aMenu);
		[[nodiscard]] auto list() const noexcept -> QListView*;
		/// \brief Where a conversation on a file is, named by its root or by
		/// one of its posts; the root names its first post. Nothing for a
		/// conversation that is absent. Pathless comments have an empty Path.
		[[nodiscard]] auto locate(const std::string& aIdentity) -> std::optional<finder_location>;
		/// \brief Rebuilds now if anything changed, shown or not.
		void refresh();
		/// \brief Times the conversations were rebuilt from a forest.
		[[nodiscard]] auto rebuilds() const noexcept -> std::uint64_t;

	protected:
		void changeEvent(QEvent* aEvent) override;
		void showEvent(QShowEvent* aEvent) override;
		void hideEvent(QHideEvent* aEvent) override;
		auto eventFilter(QObject* aWatched, QEvent* aEvent) -> bool override;

	private:
		friend class finder_model;
		friend class finder_list;
		friend class finder_delegate;

		struct item;
		struct row_geometry;

		void rebuild();
		/// [[BPR-2504]]. Each conversation's `BotsAlone`, from the marks.
		void decide_bots();
		void apply_filters(bool aKeepCursor = true);
		/// The items the filters, the folded files, the closed threads and
		/// the folded posts leave shown, in order.
		[[nodiscard]] auto shown_items() const -> std::vector<std::size_t>;
		/// Shows exactly those items, with the cursor kept on its row.
		void                  show_items(const std::vector<std::size_t>& aShown);
		[[nodiscard]] auto    matches(const finder_conversation& aConversation) const -> bool;
		[[nodiscard]] auto    matches(const finder_conversation& aConversation, const finder_filters& aFilters) const -> bool;
		[[nodiscard]] auto    label_members() const -> const std::set<std::string>*;
		[[nodiscard]] auto    label_members(const finder_filters& aFilters) const -> const std::set<std::string>*;
		std::function<void()> FiltersObserver;
		void                  refresh_bar();
		void                  refresh_colours();
		void                  open_label_menu();
		void                  open_state_menu();
		[[nodiscard]] auto    count_of(finder_state aState) const -> std::size_t;
		void                  tell_filter_choice() const;
		void                  pick(std::size_t aItem, core::workbench_thread_destination aDestination);
		/// RFC-BPR-0146. The page's column in an item's rectangle: its left
		/// edge and its width (`discuss_page::column`).
		[[nodiscard]] auto column_of(const QRect& aRect) const -> std::pair<int, int>;
		void               reset_space();
		void               popup_menu(std::size_t aItem, QPoint aGlobal);
		void               toggle_fold(const QString& aPath);
		[[nodiscard]] auto handle_key(QKeyEvent& aEvent, bool aInSearch) -> bool;
		[[nodiscard]] auto item_index(const std::string& aKey) const -> std::optional<std::size_t>;
		[[nodiscard]] auto item_key(std::size_t aItem) const -> std::string;
		[[nodiscard]] auto geometry_of(std::size_t aItem, const QRect& aRect) const -> row_geometry;
		[[nodiscard]] auto accessible_text(std::size_t aItem) const -> QString;
		/// [[BPR-2300]]. A post's excerpt, made when first drawn and kept
		/// while its words are unchanged.
		[[nodiscard]] auto excerpt_of(const finder_post& aPost) const -> const detail::note_preview&;
		[[nodiscard]] auto open_conversation() const -> std::optional<std::size_t>;
		void               paint_item(QPainter& aPainter, std::size_t aItem, const QRect& aRect, bool aHovered, bool aFocused) const;
		void               paint_header(QPainter& aPainter, const QString& aPath, const QRect& aRect, bool aHovered, bool aFocused) const;
		/// RFC-BPR-0146. The bead on the hovered rail, over the rows.
		void paint_overlay(QPainter& aPainter) const;

		/// RFC-BPR-0146. The tree, as the core shapes each conversation now.
		void reshape(std::size_t aConversation);
		void reshape_all();
		/// The shaped line an item draws, or none while it is not shown.
		[[nodiscard]] auto line_of(std::size_t aItem) const -> const core::discuss_tree_line*;
		/// The post open under its line in \p aItem, its words laid out at
		/// \p aWidth; null for a closed post.
		[[nodiscard]] auto body_of(std::size_t aItem, int aWidth) const -> QTextDocument*;
		[[nodiscard]] auto item_height(std::size_t aItem, int aWidth) const -> int;
		[[nodiscard]] auto viewport_width(int aFallback) const -> int;
		[[nodiscard]] auto post_key(std::size_t aConversation, std::size_t aPost) const -> std::string;
		[[nodiscard]] auto item_of(std::size_t aConversation, std::size_t aPost, bool aMore) const -> std::optional<std::size_t>;
		/// The post a rail belongs to under the point, as (conversation,
		/// post); none off every rail.
		[[nodiscard]] auto rail_at(QPoint aPoint) const -> std::optional<std::pair<std::size_t, std::size_t>>;
		void               toggle_thread_at(std::size_t aConversation, const std::string& aKeep);
		void               toggle_post_at(std::size_t aItem);
		void               toggle_rail(std::size_t aConversation, std::size_t aPost, const std::string& aKeep);
		void               act(std::size_t aItem, finder_post_action aAction);
		void               set_hover(std::optional<std::size_t> aItem, std::optional<std::pair<std::size_t, std::size_t>> aRail);
		/// The conversation whose branch is lit, and its post.
		[[nodiscard]] auto lit_post() const -> std::optional<std::pair<std::size_t, std::size_t>>;
		/// Moves the cursor to an item, keeping it in view, as the keys do.
		void move_cursor(std::size_t aShown);

		/// [[BPR-1844]].
		std::function<void(core::view_filter_choice)> FilterChoiceDispatch;

		std::vector<application::github_conversation_projection>   Forest;
		std::vector<thread_read_state>                             ReadState;
		std::map<std::string, bool>                                ProjectedResolutions;
		bool                                                       ReadStateKnown = false;
		QString                                                    Viewer;
		core::author_bot_marks                                     BotMarks;
		std::optional<application::conversation_labels_projection> Labels;
		std::map<core::feedback_label, std::set<std::string>>      LabelMembers;
		feedback_mark_theme                                        MarkTheme;
		std::optional<finder_draft>                                Draft;
		std::vector<finder_saved_draft>                            SavedDrafts;
		std::vector<finder_local_comment>                          LocalComments;
		finder_reading                                             Reading;
		QColor                                                     New{ 0x2F, 0x6F, 0xD6 };
		QColor                                                     Route{ 0xC9, 0x8F, 0x12 };
		QFont                                                      CodeFont;
		bool                                                       Dirty    = true;
		std::uint64_t                                              Rebuilds = 0U;

		/// [[BPR-2300]]. Each post's excerpt, by its words.
		mutable std::map<QString, std::shared_ptr<const detail::note_preview>> Excerpts;

		std::vector<finder_conversation> Conversations;
		/// RFC-BPR-0146. Each conversation's lines as the core shaped them,
		/// and which line each post and folded post's "N replies" is.
		std::vector<std::vector<core::discuss_tree_line>> Shapes;
		std::vector<std::map<std::size_t, std::size_t>>   PostLines;
		std::vector<std::map<std::size_t, std::size_t>>   MoreLines;
		/// Every item the conversations could show, in order; the model holds
		/// the shown subsequence.
		std::vector<std::unique_ptr<item>> Items;
		finder_filters                     Filters;
		std::set<QString>                  Folded;
		/// RFC-BPR-0146. The threads open (owner amendment, 2026-12-09: all
		/// of them from the start); the posts folded by their rail and the
		/// one open under its line, by row key.
		core::discuss_expansion Expansion;
		[[nodiscard]] auto      shown_anywhere() const -> bool;
		std::function<void()>   ExpansionObserver;
		std::set<std::string>   FoldedPosts;
		std::string             OpenPost;
		/// The open post's words, laid out at the width last asked for.
		mutable std::unique_ptr<QTextDocument> Body;
		mutable std::string                    BodyKey;
		mutable int                            BodyWidth = 0;
		std::string                            Cursor;
		std::optional<std::size_t>             HoveredItem;
		/// RFC-BPR-0146. The rail under the pointer: (conversation, post).
		std::optional<std::pair<std::size_t, std::size_t>> HoveredRail;
		/// The pointer is on the hovered line's counts or an action.
		bool                              HoveredDisclosure = false;
		std::optional<finder_post_action> HoveredAction;
		bool                              HoveredMore = false;
		/// The cursor's post is ringed while it moves by the keys.
		bool KeyboardRing = false;
		/// [[BPR-1356]]. The row menu, and the row it was opened on.
		QPointer<QMenu> RowMenu;
		/// RFC-BPR-0127. The state filter's four choices, while open.
		QPointer<QMenu>   StateMenu;
		QPointer<QAction> OpenReview;
		QPointer<QAction> ReadHere;
		QPointer<QAction> ReadAction;
		QPointer<QAction> MoveAction;
		QPointer<QAction> AuthorReadAction;
		std::string       MenuRow;
		/// The clock a line's time is read against, taken at each rebuild.
		std::int64_t Now = 0;

		finder_pick_dispatch                       PickDispatch;
		finder_read_dispatch                       ReadDispatch;
		std::function<void(std::uint64_t, bool)>   MoveDispatch;
		std::function<void(const std::string&)>    AuthorReadDispatch;
		std::function<std::size_t(const QString&)> AuthorUnreadCount;
		std::optional<std::uint32_t>               ReadingLimit = core::reading_width_limit(core::default_reading_width);
		std::function<void()>                      LeaveDispatch;

		QWidget*              Bar          = nullptr;
		QLineEdit*            Search       = nullptr;
		finder_chip*          OnlyNew      = nullptr;
		finder_chip*          HideResolved = nullptr;
		finder_chip*          HideBots     = nullptr;
		finder_chip*          LabelChip    = nullptr;
		finder_chip*          DraftsChip   = nullptr;
		std::optional<QColor> Attention;
		QStackedWidget*       Pages      = nullptr;
		finder_list*          List       = nullptr;
		finder_model*         Model      = nullptr;
		QWidget*              Empty      = nullptr;
		QWidget*              NoneOnFile = nullptr;

		/// RFC-BPR-0146 ([[BPR-2576]]).
		finder_post_action_dispatch PostActionDispatch;
		core::discuss_list_space    Space;
	};
} // namespace bpr::qt

#endif
