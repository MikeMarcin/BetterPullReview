#include "bpr/core/discuss_tree.hpp"
#include "bpr/qt/anchored_tooltip.hpp"
#include "bpr/qt/conversation_finder.hpp"

#include "owner_186_fixture.hpp"

#include <QAbstractButton>
#include <QAccessible>
#include <QApplication>
#include <QContextMenuEvent>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QHelpEvent>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QMouseEvent>
#include <QPalette>
#include <QScrollBar>
#include <QStackedWidget>
#include <QStyleFactory>

#include <glaze/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

/// \file
/// \brief [[BPR-1293]]. Threads, the pull request's finder, as prototype
/// v2 draws it: a row per conversation grouped by file, branch rows only where
/// a post has two or more replies that have replies, oldest read posts folded
/// past nine, search over words, people, files and lines, the three filters,
/// the keys, the pick, and the page rendered light and dark.

namespace {
	using namespace bpr;
	using conversation = application::github_conversation_projection;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	struct fixture_json_options : glz::opts
	{
		// Glaze discovers these options by their required member names.
		// NOLINTBEGIN(readability-identifier-naming)
		bool validate_skipped             = true;
		bool validate_trailing_whitespace = true;
		bool escape_control_characters    = true;
		// NOLINTEND(readability-identifier-naming)
		constexpr fixture_json_options()
		{
			null_terminated       = false;
			error_on_missing_keys = true;
			error_on_unknown_keys = false;
		}
	};

	struct node_json
	{
		std::string                  Id;
		std::optional<std::string>   ParentId;
		std::string                  Kind;
		std::string                  AuthorLogin;
		std::string                  Body;
		std::string                  Path;
		std::optional<std::uint32_t> Line;
		struct glaze
		{
			static constexpr auto value = glz::object("Id", &node_json::Id, "ParentId", &node_json::ParentId, "Kind", &node_json::Kind, "AuthorLogin", &node_json::AuthorLogin, "Body", &node_json::Body, "Path", &node_json::Path, "Line", &node_json::Line);
		};
	};

	struct case_json
	{
		std::vector<node_json> Projection;
		struct glaze
		{
			static constexpr auto value = glz::object("projection", &case_json::Projection);
		};
	};

	struct fixture_json
	{
		std::vector<case_json> Cases;
		struct glaze
		{
			static constexpr auto value = glz::object("cases", &fixture_json::Cases);
		};
	};

	/// \brief `branching-thread-v1`: one thread on `src/core/thread_map.cpp`
	/// line 42, a first reply and three branches off it, the third with an
	/// aside off its third reply that nobody answered.
	[[nodiscard]] auto branching_fixture() -> std::vector<conversation>
	{
		auto file = QFile{ QStringLiteral(BPR_BRANCHING_THREAD_FIXTURE) };
		expect(file.open(QIODevice::ReadOnly), "the branching-thread fixture opens");
		const auto bytes   = file.readAll();
		auto       fixture = fixture_json{ };
		expect(!glz::read<fixture_json_options{ }>(fixture, std::string_view{ bytes.constData(), static_cast<std::size_t>(bytes.size()) }),
			   "the fixture has its typed fields");
		auto found = std::vector<conversation>{ };
		for (const auto& entry : fixture.Cases) {
			for (const auto& node : entry.Projection) {
				auto made        = conversation{ };
				made.Id          = node.Id;
				made.ParentId    = node.ParentId;
				made.Kind        = node.Kind == "review_thread" ? application::github_conversation_kind::review_thread : application::github_conversation_kind::review_comment;
				made.AuthorLogin = node.AuthorLogin;
				made.Body        = node.Body;
				made.Path        = node.Path;
				made.Line        = node.Line;
				found.push_back(std::move(made));
			}
		}
		expect(found.size() == 25U, "one root and twenty-four posts");
		return found;
	}

	[[nodiscard]] auto thread(const std::string& aId, const std::string& aPath, const std::uint32_t aLine, const bool aResolved = false) -> conversation
	{
		auto made     = conversation{ };
		made.Id       = "review-thread:" + aId;
		made.Kind     = application::github_conversation_kind::review_thread;
		made.Path     = aPath;
		made.Line     = aLine;
		made.Resolved = aResolved;
		return made;
	}

	[[nodiscard]] auto post(const std::string& aId, const std::string& aParent, const std::string& aAuthor, const std::string& aBody, const std::string& aPath) -> conversation
	{
		auto made        = conversation{ };
		made.Id          = "review-comment:" + aId;
		made.ParentId    = aParent;
		made.Kind        = application::github_conversation_kind::review_comment;
		made.AuthorLogin = aAuthor;
		made.Body        = aBody;
		made.Path        = aPath;
		return made;
	}

	/// \brief A GitHub thread: every reply answers the first comment.
	void add_flat(std::vector<conversation>& aForest, const std::string& aId, const std::string& aPath, const std::uint32_t aLine,
				  const std::vector<std::pair<std::string, std::string>>& aPosts, const bool aResolved = false)
	{
		aForest.push_back(thread(aId, aPath, aLine, aResolved));
		for (std::size_t index = 0U; index < aPosts.size(); ++index) {
			const auto parent = index == 0U ? "review-thread:" + aId : "review-comment:" + aId + "-1";
			aForest.push_back(post(aId + "-" + std::to_string(index + 1U), parent, aPosts[index].first, aPosts[index].second, aPath));
		}
	}

	/// \brief The pull request the tests read: five files, a long flat thread,
	/// a resolved one, the branching one, a pull request comment and a
	/// review summary in Not on a file.
	[[nodiscard]] auto forest() -> std::vector<conversation>
	{
		auto made = std::vector<conversation>{ };
		add_flat(made, "t656", "src/ui/conversation_cards_view.cpp", 656,
				 { { "tbutler", "issue (blocking): `set_current_thread()` keeps a reply's id when no card holds it." },
				   { "fixture-author", "question: Should it clear `Current` instead?" },
				   { "jiayin", "praise: Good catch, this explains the lost highlight." },
				   { "tbutler", "Clear it. I'll push the fix with a test." } });
		add_flat(made, "t38", "src/ui/conversation_cards_view.cpp", 38,
				 { { "jiayin", "nitpick (non-blocking): `card_gap` and `card_margin` are both 8." }, { "fixture-author", "They drift apart at Discuss widths." } }, true);
		auto longPosts = std::vector<std::pair<std::string, std::string>>{ };
		for (auto index = 1; index <= 17; ++index) {
			longPosts.emplace_back(index % 3 == 0 ? "tbutler" : index % 3 == 1 ? "jiayin"
																			   : "fixture-author",
								   index == 1 ? "question: Why an explicit stack and not recursion?" : "Reply " + std::to_string(index) + " about the stack.");
		}
		add_flat(made, "g282", "src/adapters/qt/src/github_thread_map.cpp", 282, longPosts);
		add_flat(made, "r6", "src/engine/renderer.cpp", 6, { { "tbutler", "issue (blocking): draw_scene() runs before the clear finishes." } });
		add_flat(made, "r12", "src/engine/renderer.cpp", 12, { { "jiayin", "suggestion (non-blocking, if-minor): Clamp the width to at least one pixel." } });
		for (auto& node : branching_fixture()) {
			made.push_back(std::move(node));
		}
		auto issue        = conversation{ };
		issue.Id          = "issue-comment:c1";
		issue.Kind        = application::github_conversation_kind::issue_comment;
		issue.AuthorLogin = "tbutler";
		issue.Body        = "note: see the design doc";
		made.push_back(issue);
		auto review        = conversation{ };
		review.Id          = "review:r1";
		review.Kind        = application::github_conversation_kind::review;
		review.AuthorLogin = "jiayin";
		review.Body        = "thought: the shape is right";
		made.push_back(review);
		return made;
	}

	[[nodiscard]] auto read_state() -> std::vector<qt::thread_read_state>
	{
		// An edited early post is new again, among old read ones.
		auto unreadLong = std::vector<std::string>{ "review-comment:g282-3" };
		for (auto index = 13; index <= 17; ++index) {
			unreadLong.push_back("review-comment:g282-" + std::to_string(index));
		}
		return {
			{ .Thread = "review-thread:t656", .UnreadPosts = { "review-comment:t656-3", "review-comment:t656-4" } },
			{ .Thread = "review-thread:g282", .UnreadPosts = unreadLong },
			{ .Thread = "review-thread:branching-thread-v1", .UnreadPosts = { "review-comment:branching-thread-v1-b05" } },
		};
	}

	[[nodiscard]] auto finder_post(const std::string& aId, std::optional<std::size_t> aParent) -> qt::finder_post
	{
		auto made   = qt::finder_post{ };
		made.Id     = aId;
		made.Parent = aParent;
		return made;
	}

	void key(QWidget& aTarget, const int aKey, const QString& aText = { })
	{
		auto event = QKeyEvent{ QEvent::KeyPress, aKey, Qt::NoModifier, aText };
		QApplication::sendEvent(&aTarget, &event);
		QApplication::processEvents();
	}

	void press(QListView& aList, const QPoint aPoint)
	{
		auto event = QMouseEvent{ QEvent::MouseButtonPress, QPointF{ aPoint }, aList.viewport()->mapToGlobal(QPointF{ aPoint }), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier };
		QApplication::sendEvent(aList.viewport(), &event);
		QApplication::processEvents();
	}

	/// [[BPR-1582]]. A double click as Qt delivers it: a press, then the
	/// double-click event.
	void double_click(QListView& aList, const QPoint aPoint, const Qt::KeyboardModifiers aModifiers = Qt::NoModifier)
	{
		auto first = QMouseEvent{ QEvent::MouseButtonPress, QPointF{ aPoint }, aList.viewport()->mapToGlobal(QPointF{ aPoint }), Qt::LeftButton, Qt::LeftButton, aModifiers };
		QApplication::sendEvent(aList.viewport(), &first);
		auto second = QMouseEvent{ QEvent::MouseButtonDblClick, QPointF{ aPoint }, aList.viewport()->mapToGlobal(QPointF{ aPoint }), Qt::LeftButton, Qt::LeftButton, aModifiers };
		QApplication::sendEvent(aList.viewport(), &second);
		QApplication::processEvents();
	}

	void hover(QListView& aList, const QPoint aPoint)
	{
		auto event = QMouseEvent{ QEvent::MouseMove, QPointF{ aPoint }, aList.viewport()->mapToGlobal(QPointF{ aPoint }), Qt::NoButton, Qt::NoButton, Qt::NoModifier };
		QApplication::sendEvent(aList.viewport(), &event);
		QApplication::processEvents();
	}

	[[nodiscard]] auto shown_rows(const qt::conversation_finder& aFinder) -> std::vector<std::string>
	{
		auto rows = std::vector<std::string>{ };
		for (const auto& entry : aFinder.shown_keys()) {
			if (entry.starts_with("row:")) {
				rows.push_back(entry);
			}
		}
		return rows;
	}

	/// Brings a line into view.
	void scroll_to(qt::conversation_finder& aFinder, const std::string& aKey, const QAbstractItemView::ScrollHint aHint = QAbstractItemView::EnsureVisible)
	{
		const auto keys = aFinder.shown_keys();
		const auto at   = std::ranges::find(keys, aKey);
		expect(at != keys.end(), "the line to scroll to is shown");
		aFinder.list()->scrollTo(aFinder.list()->model()->index(static_cast<int>(at - keys.begin()), 0), aHint);
		QApplication::processEvents();
	}

	[[nodiscard]] auto has_row_of(const qt::conversation_finder& aFinder, const std::string& aThread) -> bool
	{
		const auto rows = shown_rows(aFinder);
		return std::ranges::any_of(rows, [&aThread](const std::string& aRow) { return aRow.starts_with("row:review-thread:" + aThread + "/"); });
	}

	/// \brief RFC-BPR-0146, owner amendment 2026-12-08. The tree reads a
	/// conversation's posts as GitHub gives them: one line per post, an
	/// unexpected parent answering the first, none lost.
	void test_tree_reads_every_post()
	{
		auto flat = std::vector<qt::finder_post>{ finder_post("p0", std::nullopt) };
		for (std::size_t index = 1U; index < 6U; ++index) {
			flat.push_back(finder_post("p" + std::to_string(index), 0U));
		}
		const auto flatLines = core::shape_discuss_tree(qt::finder_tree_posts(flat), { });
		expect(flatLines.size() == 6U && std::ranges::all_of(flatLines | std::views::drop(1), [](const core::discuss_tree_line& aLine) { return aLine.Column == 1U; }),
			   "a GitHub thread is one line per post, its replies one step in");
		auto       hostile = std::vector<qt::finder_post>{ finder_post("h0", std::nullopt), finder_post("h1", 5U), finder_post("h2", 2U), finder_post("h3", std::nullopt) };
		const auto tree    = qt::finder_tree_posts(hostile);
		expect(tree.size() == 4U && core::discuss_tree_parent(tree, 1U) == 0U && core::discuss_tree_parent(tree, 2U) == 0U && core::discuss_tree_parent(tree, 3U) == 0U,
			   "posts that name no earlier parent answer the first");
		expect(core::shape_discuss_tree(tree, { }).size() == 4U, "and none is lost");
		expect(qt::finder_age_text(QStringLiteral("2026-12-08T10:00:00Z"), QDateTime::fromString(QStringLiteral("2026-12-08T12:30:00Z"), Qt::ISODate).toSecsSinceEpoch()) == QStringLiteral("2h"),
			   "a post's time is its age");
	}

	/// \brief Only conversations on a file, read as the drawer reads them.
	void test_conversations_are_the_ones_on_a_file()
	{
		const auto listed = qt::finder_conversations_of(forest(), read_state(), true, QStringLiteral("fixture-author"));
		expect(listed.size() == 8U && listed[6].Path.isEmpty() && listed[7].Path.isEmpty(), "six file conversations followed by the PR comment and review summary");
		expect(listed[0].Path == QStringLiteral("src/adapters/qt/src/github_thread_map.cpp") && listed[1].Path == QStringLiteral("src/core/thread_map.cpp")
				   && listed[2].Line == 6U && listed[3].Line == 12U && listed[4].Line == 38U && listed[5].Line == 656U,
			   "grouped by path, then in line order");
		const auto& t656 = listed[5];
		expect(t656.Posts.size() == 4U && t656.Posts.front().Id == "review-comment:t656-1", "a thread's root holds the thread, not a post");
		expect(t656.Unread == 2U && !t656.Posts[1].Unread && t656.Posts[2].Unread, "the ledger's unread posts are new");
		expect(t656.Posts[0].Label == core::feedback_label::issue && t656.Posts[0].Words.startsWith(QStringLiteral("`set_current_thread()`")),
			   "the mark is the recognized label, and the words follow its header");
		expect(t656.Posts[1].Mine && !t656.Posts[0].Mine, "my posts are mine");
		expect(listed[4].Resolved, "a resolved thread says so");
		const auto unknown = qt::finder_conversations_of(forest(), read_state(), false, QStringLiteral("fixture-author"));
		expect(std::ranges::none_of(unknown, [](const qt::finder_conversation& aConversation) { return aConversation.Unread > 0U; }),
			   "until the read state is known nothing is new");
		const auto& branching = listed[1];
		expect(branching.Posts.size() == 24U && std::ranges::any_of(branching.Posts, [](const qt::finder_post& aPost) { return aPost.Parent.has_value() && *aPost.Parent != 0U; }),
			   "branching-thread-v1: every post, its replies answering replies");
	}

	struct page
	{
		qt::conversation_finder                         Finder;
		std::vector<qt::finder_location>                Picks;
		std::vector<core::workbench_thread_destination> Destinations;
		int                                             Leaves = 0;

		/// \brief The page as Discuss shows it, every thread open; the older
		/// courses start from Collapse all (owner amendment, 2026-12-09).
		explicit page(const bool aCollapsed = true)
		{
			Finder.resize(1000, 640);
			Finder.set_viewer_login(QStringLiteral("fixture-author"));
			Finder.adopt(forest());
			Finder.set_read_state(read_state());
			Finder.set_pick_dispatch([this](const qt::finder_location& aLocation, const core::workbench_thread_destination aDestination) {
				Picks.push_back(aLocation);
				Destinations.push_back(aDestination);
			});
			Finder.set_leave_dispatch([this] { ++Leaves; });
			Finder.show();
			QApplication::processEvents();
			Finder.enter();
			QApplication::processEvents();
			if (aCollapsed) {
				Finder.expand_all(false);
				QApplication::processEvents();
			}
		}
	};

	/// \brief Owner amendment, 2026-12-09. Tree starts with every thread
	/// open; Expand all and Collapse all act on every thread; a name is
	/// never cut while its line has room, the label is its mark; a file's
	/// heading is a band taller than a post's line; a closed thread shows
	/// its replies' stub, and the rail to a stub unfolds it.
	void test_reads_whole_from_the_start()
	{
		auto       shown  = page{ false };
		auto&      finder = shown.Finder;
		const auto thread = std::string{ "review-thread:branching-thread-v1" };
		const auto mine   = [&] { return std::ranges::count_if(shown_rows(finder), [&](const std::string& aRow) { return aRow.starts_with("row:" + thread + "/"); }); };
		expect(finder.thread_open(thread) && mine() == 24, "Tree starts with every thread open");
		expect(finder.expansion_offer().CollapseAll && !finder.expansion_offer().ExpandAll, "with all open, only Collapse all has work");
		auto told = 0;
		finder.set_expansion_observer([&told] { ++told; });
		finder.expand_all(false);
		QApplication::processEvents();
		expect(!finder.thread_open(thread) && mine() == 1 && told == 1, "Collapse all closes every thread and says so");
		expect(finder.expansion_offer().ExpandAll && !finder.expansion_offer().CollapseAll, "then only Expand all has work");
		const auto first = std::string{ "row:" } + thread + "/review-comment:branching-thread-v1-c01";
		const auto stubs = std::ranges::count_if(finder.shown_keys(), [](const std::string& aKey) { return aKey.starts_with("more:"); });
		expect(stubs > 0, "a closed thread with replies shows a stub that says so");
		auto stub = std::string{ };
		for (const auto& key : finder.shown_keys()) {
			if (key == "more:" + thread + "/review-comment:branching-thread-v1-c01") {
				stub = key;
			}
		}
		expect(!stub.empty() && finder.row_text(stub).contains(QStringLiteral("Thread closed")), "the closed thread's stub counts its replies");
		scroll_to(finder, stub, QAbstractItemView::PositionAtCenter);
		const auto rail = finder.rail_rect(first);
		expect(!rail.isEmpty(), "a rail runs to the stub");
		press(*finder.list(), rail.center());
		expect(finder.thread_open(thread) && mine() == 24, "a press on the rail to the stub opens what it holds");
		finder.expand_all(true);
		QApplication::processEvents();
		// Names keep their width; the label is its mark, its word the tooltip.
		auto labelled = 0;
		for (const auto& row : shown_rows(finder)) {
			scroll_to(finder, row, QAbstractItemView::PositionAtCenter);
			const auto name = finder.shown_name(row);
			expect(!name.isEmpty() && !name.endsWith(QChar{ 0x2026 }), "a name is never cut while its line has room");
			if (const auto label = finder.label_rect(row); !label.isEmpty()) {
				++labelled;
				expect(label.width() == 16 && label.height() == 16 && label.left() > finder.name_rect(row).right(), "the label is its 16 px mark after the name");
			}
		}
		expect(labelled > 0, "labelled posts show their mark");
		// The heading is a band, taller than a post's line.
		const auto keys   = finder.shown_keys();
		auto       header = std::ranges::find_if(keys, [](const std::string& aKey) { return aKey.starts_with("file:"); });
		expect(header != keys.end(), "a file heads its threads");
		// The second file's heading: the band, and the space parting it
		// from the file before.
		header = std::find_if(std::next(header), keys.end(), [](const std::string& aKey) { return aKey.starts_with("file:"); });
		expect(header != keys.end(), "a second file heads its threads");
		scroll_to(finder, *header);
		const auto heading = finder.row_rect(*header);
		expect(heading.height() >= 40 && heading.height() > finder.row_rect(first).height(), "a file's heading stands taller than a post's line");
		const auto files = finder.listed_files();
		expect(files.size() >= 2U, "Tree lists the files its threads are on");
		expect(finder.show_file(files[1]) && finder.current_file() == files[1], "Next file puts the next file's heading under the keys");
	}

	/// \brief Search, the three filters and the label lists.
	void test_search_and_filters()
	{
		auto  shown  = page{ };
		auto& finder = shown.Finder;
		expect(finder.search_field()->hasFocus(), "entering focuses the search");
		expect(shown_rows(finder).size() == 8U, "every conversation is its first comment's line while closed");
		expect(finder.shown_keys().front() == "file:src/adapters/qt/src/github_thread_map.cpp", "a file's header comes before its rows");
		expect(finder.cursor_key().starts_with("row:review-thread:g282/"), "with nothing open the cursor starts on the first row");

		finder.search_field()->setText(QStringLiteral("656"));
		expect(shown_rows(finder) == std::vector<std::string>{ "row:review-thread:t656/review-comment:t656-1" }, "a line number finds its conversation");
		finder.search_field()->setText(QStringLiteral("renderer"));
		expect(has_row_of(finder, "r6") && has_row_of(finder, "r12") && shown_rows(finder).size() == 2U, "a file's name finds its conversations");
		finder.search_field()->setText(QStringLiteral("highlight"));
		expect(shown_rows(finder).size() == 1U && has_row_of(finder, "t656"), "words find a conversation by any of its posts");
		// [[BPR-1803]]. My posts are named by my login, as anyone's are.
		finder.search_field()->setText(QStringLiteral("fixture-author"));
		expect(has_row_of(finder, "t656") && has_row_of(finder, "t38") && has_row_of(finder, "g282") && !has_row_of(finder, "r6"), "my login finds my posts");
		finder.search_field()->setText(QStringLiteral("observer-three"));
		expect(shown_rows(finder).size() == 1U && shown_rows(finder).front().starts_with("row:review-thread:branching-thread-v1/"),
			   "a person finds the conversations they posted in");
		finder.search_field()->setText(QStringLiteral("nothing anybody wrote"));
		expect(shown_rows(finder).empty(), "no match shows no row");
		key(*finder.search_field(), Qt::Key_Escape);
		expect(finder.search_field()->text().isEmpty() && shown_rows(finder).size() == 8U && shown.Leaves == 0, "Esc clears the search first");
		key(*finder.search_field(), Qt::Key_Escape);
		expect(shown.Leaves == 1, "and then leaves");

		finder.only_new_button()->click();
		expect(finder.filters().OnlyNew && shown_rows(finder).size() == 3U && has_row_of(finder, "t656") && has_row_of(finder, "g282") && !has_row_of(finder, "r6"),
			   "Only new keeps conversations with new posts");
		expect(finder.only_new_button()->accessibleName() == QStringLiteral("Only threads with new replies (3)"), "its count names the new threads");
		finder.only_new_button()->click();
		finder.hide_resolved_button()->click();
		expect(!has_row_of(finder, "t38") && shown_rows(finder).size() == 7U, "Hide resolved");
		finder.hide_resolved_button()->click();

		// [[BPR-1087]]'s lists: a conversation is its root's label.
		auto labels = application::conversation_labels_projection{ .Generation = 3U };
		labels.Labels.push_back({ .Label = core::feedback_label::issue, .Conversations = { "review-thread:r6", "review-thread:t656", "review:r9" } });
		labels.Labels.push_back({ .Label = core::feedback_label::question, .Conversations = { "review-thread:g282" } });
		finder.set_labels(labels);
		const auto counts = finder.label_counts();
		expect(counts.at(core::feedback_label::issue) == 2U && counts.at(core::feedback_label::question) == 1U && counts.size() == 2U,
			   "the label menu counts only the conversations on a file");
		auto label  = finder.filters();
		label.Label = core::feedback_label::issue;
		finder.set_filters(label);
		expect(shown_rows(finder) == std::vector<std::string>{ "row:review-thread:r6/review-comment:r6-1", "row:review-thread:t656/review-comment:t656-1" },
			   "one label keeps the conversations it counts");
		expect(finder.label_button()->accessibleName() == QStringLiteral("Only threads with a issue"), "the chip names the label");
		finder.set_filters({ });
		expect(shown_rows(finder).size() == 8U, "Show all clears everything");
	}

	/// \brief [[BPR-2092]]. My saved drafts are rows in their files' groups,
	/// labelled Draft, amber when not in the review; My drafts shows only
	/// them; a draft row's pick names the draft; show_drafts finds a file's.
	[[nodiscard]] auto saved_drafts() -> std::vector<qt::finder_saved_draft>
	{
		return {
			{ .Id = 41U, .Path = QStringLiteral("src/core/thread_map.cpp"), .Line = 3U, .Body = QStringLiteral("question: Is this map ever empty?"), .InReview = true },
			{ .Id = 42U, .Path = QStringLiteral("src/core/thread_map.cpp"), .Line = 20U, .Body = QStringLiteral("nitpick: name this `entries`."), .InReview = false },
			{ .Id = 43U, .Path = QStringLiteral("src/new/file.cpp"), .Line = 1U, .Body = QStringLiteral("A file with no thread yet."), .InReview = false },
			{ .Id = 44U, .Path = QStringLiteral("src/renderer.cpp"), .Line = 0U, .Body = QStringLiteral("Agreed, will follow up."), .Reply = true },
		};
	}

	/// \brief RFC-BPR-0127 ([[BPR-2159]]). My Local comments: one on a line
	/// of a file with drafts, and a Local reply in a thread's file.
	[[nodiscard]] auto local_comments() -> std::vector<qt::finder_local_comment>
	{
		return {
			{ .Id = 7U, .Path = QStringLiteral("src/core/thread_map.cpp"), .Line = 12U, .Body = QStringLiteral("Ask at standup whether the map can shrink.") },
			{ .Id = 8U, .Path = QStringLiteral("src/renderer.cpp"), .Line = 0U, .Body = QStringLiteral("Check retained() after a resize."), .Reply = true },
			// None on the pull request: Threads lists file comments.
			{ .Id = 9U, .Body = QStringLiteral("Overall: fine once the map is sorted.") },
		};
	}

	[[nodiscard]] auto rows_starting(const std::vector<std::string>& aRows, const std::string_view aPrefix) -> std::size_t
	{
		return static_cast<std::size_t>(std::ranges::count_if(aRows, [aPrefix](const std::string& aRow) { return aRow.starts_with(aPrefix); }));
	}

	void choose_state(qt::conversation_finder& aFinder, const qt::finder_state aState)
	{
		aFinder.drafts_button()->click();
		QApplication::processEvents();
		auto* const menu = aFinder.state_menu();
		expect(menu != nullptr && menu->isVisible(), "the state filter opens its four choices");
		if (menu == nullptr) {
			return;
		}
		auto* const action = menu->findChild<QAction*>(QStringLiteral("threadFinderState%1").arg(qt::finder_state_text(aState)));
		expect(action != nullptr && action->isCheckable(), "each choice is an exclusive menu item");
		if (action != nullptr) {
			action->trigger();
		}
		menu->close();
		QApplication::processEvents();
	}

	/// \brief [[BPR-2092]], RFC-BPR-0127 ([[BPR-2159]], AC07). My saved
	/// drafts and Local comments are rows in their files' groups; the state
	/// filter's four choices show exactly their rows, with matching counts;
	/// under Draft or Local no other filter hides one of mine; a window
	/// starts on All; a draft row's pick names the draft; show_drafts and
	/// show_state find a file's.
	void test_my_drafts()
	{
		auto  shown  = page{ };
		auto& finder = shown.Finder;
		expect(finder.state_count(qt::finder_state::draft) == 0U && finder.state_count(qt::finder_state::local) == 0U, "nothing of mine yet");
		finder.set_saved_drafts(saved_drafts());
		finder.set_local_comments(local_comments());
		QApplication::processEvents();
		const auto rows = shown_rows(finder);
		expect(rows.size() == 14U, "every thread's line, four draft lines and two Local lines");
		expect(finder.local_comments().size() == 2U, "a Local comment on the pull request is not a Threads row");
		const auto keys = finder.shown_keys();
		expect(std::ranges::find(keys, std::string{ "file:src/new/file.cpp" }) != keys.end(), "a draft opens its file's group when no thread does");
		const auto local7 = std::string{ "row:local:7/local:7" };
		const auto at     = [&rows](const std::string& aRow) { return std::ranges::find(rows, aRow) - rows.begin(); };
		expect(std::ranges::find(rows, local7) != rows.end() && at(local7) > at("row:draft:saved:41/draft:saved:41") && at(local7) < at("row:draft:saved:42/draft:saved:42"),
			   "a Local comment is in its file's group, in line order");
		expect(finder.row_text(local7).contains(QStringLiteral("your local comment, only on this computer")), "a Local row says it is Local");
		expect(finder.row_text("row:local:8/local:8").contains(QStringLiteral("your local reply")), "a Local reply says it is one");
		expect(finder.state_count(qt::finder_state::all) == finder.state_count(qt::finder_state::published) + 6U, "All counts every row");
		expect(finder.drafts_button()->accessibleName() == QStringLiteral("Show: All (%1)").arg(finder.state_count(qt::finder_state::all)), "the filter names its choice and count");
		expect(finder.drafts_button()->toolTip().size() <= 60, "its tooltip is short");
		const auto width = finder.drafts_button()->width();

		choose_state(finder, qt::finder_state::draft);
		expect(finder.filters().State == qt::finder_state::draft, "Draft filters");
		const auto drafts = shown_rows(finder);
		expect(drafts.size() == 4U && rows_starting(drafts, "row:draft:saved:") == 4U && finder.state_count(qt::finder_state::draft) == 4U, "Draft shows only my drafts, as many as it counts");
		expect(finder.drafts_button()->width() == width, "the filter keeps its width whatever it shows");
		expect(finder.row_text("row:draft:saved:42/draft:saved:42").contains(QStringLiteral("not in your review")), "a draft not in the review says so");
		expect(finder.row_text("row:draft:saved:41/draft:saved:41").contains(QStringLiteral("in your review")), "a draft in the review says so");
		expect(finder.row_text("row:draft:saved:44/draft:saved:44").contains(QStringLiteral("draft reply")), "a reply says it is one");
		finder.only_new_button()->click();
		expect(shown_rows(finder).size() == 4U, "no other filter hides a draft under Draft");
		finder.only_new_button()->click();

		choose_state(finder, qt::finder_state::local);
		const auto local = shown_rows(finder);
		expect(finder.filters().State == qt::finder_state::local && local.size() == 2U && rows_starting(local, "row:local:") == 2U && finder.state_count(qt::finder_state::local) == 2U,
			   "Local shows only my Local comments, as many as it counts");
		finder.only_new_button()->click();
		finder.hide_resolved_button()->click();
		expect(shown_rows(finder).size() == 2U, "under Local, Only new and Hide resolved hide no Local comment");
		finder.only_new_button()->click();
		finder.hide_resolved_button()->click();
		finder.search_field()->setText(QStringLiteral("standup"));
		expect(shown_rows(finder) == std::vector<std::string>{ local7 }, "Find a thread searches Local comments");
		finder.search_field()->clear();

		choose_state(finder, qt::finder_state::published);
		const auto published = shown_rows(finder);
		expect(rows_starting(published, "row:draft:") == 0U && rows_starting(published, "row:local:") == 0U && published.size() == 8U, "Published shows only published threads");

		choose_state(finder, qt::finder_state::all);
		expect(shown_rows(finder).size() == 14U && !finder.drafts_button()->isChecked(), "All shows every row again");

		// Make Draft and Keep Local in my own rows' menus; none on a thread.
		auto moves = std::vector<std::pair<std::uint64_t, bool>>{ };
		finder.set_move_dispatch([&moves](const std::uint64_t aId, const bool aKeepLocal) { moves.emplace_back(aId, aKeepLocal); });
		const auto menuOf = [&finder](const std::string& aRow) {
			finder.popup_row_menu(aRow, finder.row_rect(aRow).center());
			QApplication::processEvents();
			auto* const action = finder.move_action();
			const auto  text   = action != nullptr ? action->text() : QString{ };
			if (action != nullptr) {
				action->trigger();
			}
			if (finder.row_menu() != nullptr) {
				finder.row_menu()->close();
			}
			return text;
		};
		expect(menuOf(local7) == QStringLiteral("Make Draft") && moves.back() == std::pair<std::uint64_t, bool>{ 7U, false }, "a Local row's menu offers Make Draft");
		expect(menuOf("row:draft:saved:42/draft:saved:42") == QStringLiteral("Keep Local") && moves.back() == std::pair<std::uint64_t, bool>{ 42U, true }, "a draft row's menu offers Keep Local");
		const auto thread = std::ranges::find_if(rows, [](const std::string& aRow) { return !aRow.starts_with("row:draft:") && !aRow.starts_with("row:local:"); });
		expect(thread != rows.end() && menuOf(*thread).isEmpty(), "a published thread offers neither");

		expect(finder.show_drafts(QStringLiteral("src/core/thread_map.cpp")) && finder.filters().State == qt::finder_state::draft && finder.cursor_key() == "row:draft:saved:41/draft:saved:41",
			   "a file's drafts: Draft on, the cursor on its first");
		expect(finder.show_drafts(QStringLiteral("src/new")) && finder.cursor_key() == "row:draft:saved:43/draft:saved:43", "a folder's drafts: its files' first");
		expect(!finder.show_drafts(QStringLiteral("src/none")), "no drafts there");
		expect(finder.show_state(qt::finder_state::local, QStringLiteral("src/core")) && finder.cursor_key() == local7, "a folder's Local comments: Local on, its first");
		expect(!finder.show_state(qt::finder_state::local, QStringLiteral("src/new")), "no Local comments there");
		finder.set_filters({ });
		const auto row = finder.row_rect("row:draft:saved:42/draft:saved:42");
		press(*finder.list(), row.center());
		key(*finder.list(), Qt::Key_Return);
		expect(!shown.Picks.empty() && shown.Picks.back().Thread == "draft:saved:42" && shown.Destinations.back() == core::workbench_thread_destination::review,
			   "Return on a draft row picks the draft, in Review");
		press(*finder.list(), finder.row_rect(local7).center());
		key(*finder.list(), Qt::Key_Return);
		expect(shown.Picks.back().Thread == "local:7", "Return on a Local row picks it");

		// Not a view to keep: a pull request opened again starts on All.
		finder.set_filters({ .State = qt::finder_state::local });
		finder.clear();
		finder.adopt(forest());
		expect(finder.filters().State == qt::finder_state::all, "the filter is not restored on reopening");
		if (const auto directory = qEnvironmentVariable("BPR_QT_FINDER_DRAFTS_RENDER"); !directory.isEmpty()) {
			QDir{ }.mkpath(directory);
			finder.set_saved_drafts(saved_drafts());
			finder.set_local_comments(local_comments());
			QApplication::processEvents();
			static_cast<void>(finder.grab().save(directory + QStringLiteral("/threads-drafts-all.png"), "PNG"));
			finder.set_filters({ .State = qt::finder_state::local });
			QApplication::processEvents();
			static_cast<void>(finder.grab().save(directory + QStringLiteral("/threads-local-only.png"), "PNG"));
		}
	}

	/// \brief A file's header folds its threads; a thread opens and closes by
	/// its counts; a post folds by its rail and unfolds by its "N replies".
	void test_folding()
	{
		auto       shown  = page{ };
		auto&      finder = shown.Finder;
		const auto thread = std::string{ "review-thread:branching-thread-v1" };
		const auto mine   = [&] { return std::ranges::count_if(shown_rows(finder), [&](const std::string& aRow) { return aRow.starts_with("row:" + thread + "/"); }); };
		expect(mine() == 1, "closed, a thread is its first comment's line");
		const auto rows  = shown_rows(finder);
		const auto first = *std::ranges::find_if(rows, [&](const std::string& aRow) { return aRow.starts_with("row:" + thread + "/"); });
		finder.list()->scrollTo(finder.list()->model()->index(0, 0));
		QApplication::processEvents();
		const auto counts = finder.disclosure_rect(first);
		expect(!counts.isEmpty() && finder.row_rect(first).contains(counts), "its counts sit on its line");
		press(*finder.list(), counts.center());
		expect(finder.thread_open(thread) && mine() == 24 && shown.Picks.empty(), "a press on the counts opens every post, each on its line, and picks nothing");
		// A post with replies folds by its rail: the post stays, its replies
		// go, and one elbow down says how many.
		auto folded = std::string{ };
		for (const auto& row : shown_rows(finder)) {
			if (row.starts_with("row:" + thread + "/") && row != first && !finder.rail_rect(row).isEmpty()) {
				folded = row;
				break;
			}
		}
		expect(!folded.empty(), "a reply with replies has a rail to fold by");
		scroll_to(finder, folded);
		QApplication::processEvents();
		const auto before = mine();
		const auto top    = finder.row_rect(folded).top();
		press(*finder.list(), finder.rail_rect(folded).center());
		const auto more = "more:" + folded.substr(4U);
		const auto keys = finder.shown_keys();
		expect(finder.post_folded(folded) && mine() < before && std::ranges::find(keys, folded) != keys.end() && std::ranges::find(keys, more) != keys.end(),
			   "a press on its rail folds it: it stays, with its \"N replies\" under it");
		expect(std::abs(finder.row_rect(folded).top() - top) <= 1, "the folded post keeps its place");
		expect(finder.row_text(more).contains(QStringLiteral("replies, folded")) || finder.row_text(more).contains(QStringLiteral("reply")), "the stub says how many it holds");
		expect(finder.row_text(folded).contains(QStringLiteral("folded")), "the post says it is folded");
		press(*finder.list(), finder.folded_replies_rect(more).center());
		expect(!finder.post_folded(folded) && mine() == before, "a press on \"N replies\" unfolds them");
		// The first comment's rail closes the thread.
		finder.toggle_fold_post(first);
		expect(!finder.thread_open(thread) && mine() == 1, "the first comment's rail closes the thread");
		// A file's header folds its threads.
		const auto header = std::string{ "file:src/engine/renderer.cpp" };
		scroll_to(finder, header);
		QApplication::processEvents();
		press(*finder.list(), finder.row_rect(header).center());
		expect(!has_row_of(finder, "r6"), "a header folds its file");
		key(*finder.list(), Qt::Key_Right);
		expect(has_row_of(finder, "r6"), "Right unfolds it");
		key(*finder.list(), Qt::Key_Left);
		expect(!has_row_of(finder, "r6"), "Left folds it");
		finder.search_field()->setText(QStringLiteral("draw_scene"));
		expect(has_row_of(finder, "r6"), "a search opens folded files");
	}

	/// \brief The keys: Up and Down move by line, Left to the post answered,
	/// Right to the first reply, Space opens the post under its line, Return
	/// picks it for Review; the pointer opens on one click.
	void test_keys_and_pick()
	{
		auto        shown  = page{ };
		auto&       finder = shown.Finder;
		auto* const search = finder.search_field();
		key(*search, Qt::Key_Down);
		expect(finder.list()->hasFocus() && finder.cursor_key() == finder.shown_keys().front(), "Down from the search goes to the first line");
		key(*finder.list(), Qt::Key_Down);
		const auto g282 = std::string{ "row:review-thread:g282/review-comment:g282-1" };
		expect(finder.cursor_key() == g282, "Down moves between lines");
		key(*finder.list(), Qt::Key_Right);
		expect(finder.thread_open("review-thread:g282") && finder.cursor_key() == g282, "Right on a closed thread's first comment opens it");
		key(*finder.list(), Qt::Key_Right);
		expect(finder.cursor_key() == "row:review-thread:g282/review-comment:g282-2", "Right again goes to the first reply");
		key(*finder.list(), Qt::Key_Down);
		expect(finder.cursor_key() == "row:review-thread:g282/review-comment:g282-3", "Down to the next post");
		key(*finder.list(), Qt::Key_Left);
		expect(finder.cursor_key() == g282, "Left goes to the post it answers");
		key(*finder.list(), Qt::Key_Left);
		expect(!finder.thread_open("review-thread:g282") && finder.cursor_key() == g282, "Left on the first comment closes the thread");
		key(*finder.list(), Qt::Key_Space, QStringLiteral(" "));
		expect(finder.opened_post() == g282 && shown.Picks.empty(), "Space opens the post under its line and picks nothing");
		expect(finder.row_text(g282).endsWith(QStringLiteral(", open")), "the open post says so");
		key(*finder.list(), Qt::Key_Space, QStringLiteral(" "));
		expect(finder.opened_post().empty(), "Space again closes it");
		key(*finder.list(), Qt::Key_Return);
		expect(shown.Picks.size() == 1U && shown.Picks.back().Post == "review-comment:g282-1" && shown.Picks.back().Thread == "review-thread:g282"
				   && shown.Picks.back().Path == QStringLiteral("src/adapters/qt/src/github_thread_map.cpp") && shown.Destinations.back() == core::workbench_thread_destination::review,
			   "Return picks the post for Review");
		auto shiftReturn = QKeyEvent{ QEvent::KeyPress, Qt::Key_Return, Qt::ShiftModifier };
		QApplication::sendEvent(finder.list(), &shiftReturn);
		expect(finder.opened_post() == g282 && shown.Picks.size() == 1U, "Shift+Return opens it under its line instead");
		key(*finder.list(), Qt::Key_Up);
		key(*finder.list(), Qt::Key_Up);
		expect(search->hasFocus() && finder.cursor_key().empty(), "Up past the first line goes back to the search");
		key(*finder.list(), Qt::Key_D, QStringLiteral("d"));
		key(*finder.list(), Qt::Key_Down);
		key(*finder.list(), Qt::Key_R, QStringLiteral("r"));
		expect(search->hasFocus() && search->text() == QStringLiteral("dr"), "typing in the list goes to the search");
		search->clear();
		key(*search, Qt::Key_Space, QStringLiteral(" "));
		expect(search->text() == QStringLiteral(" "), "Space in the search types");
		search->clear();

		// The pointer: one click opens a post, a second closes it; a double
		// click picks it for Review.
		const auto row = std::string{ "row:review-thread:t656/review-comment:t656-1" };
		finder.list()->scrollTo(finder.list()->model()->index(0, 0));
		QApplication::processEvents();
		const auto box = finder.row_rect(row);
		const auto at  = QPoint{ box.left() + 200, box.top() + 10 };
		press(*finder.list(), at);
		expect(finder.opened_post() == row && finder.cursor_key() == row && shown.Picks.size() == 1U, "one click opens a post and picks nothing");
		press(*finder.list(), QPoint{ at.x(), finder.row_rect(row).top() + 10 });
		expect(finder.opened_post().empty(), "a second click closes it");
		double_click(*finder.list(), QPoint{ at.x(), finder.row_rect(row).top() + 10 });
		expect(shown.Picks.size() == 2U && shown.Picks.back().Post == "review-comment:t656-1" && shown.Destinations.back() == core::workbench_thread_destination::review,
			   "a double click picks it for Review");

		// Reopening starts on the conversation open in Review.
		finder.set_reading({ .Thread = "review-thread:t656", .Post = "review-comment:t656-3" });
		finder.enter();
		expect(finder.cursor_key().starts_with("row:review-thread:t656/") && search->hasFocus(), "the cursor starts on the open conversation, the search focused");
		expect(finder.row_text(row).startsWith(QStringLiteral("Line 656: tbutler, issue, ")) && finder.row_text(row).contains(QStringLiteral(", 4 posts, 2 new")),
			   "a first comment reads its line, author, label, words, posts and new count");
		expect(finder.row_text("row:review-thread:t38/review-comment:t38-1").contains(QStringLiteral(", resolved")), "and resolved");
	}

	/// \brief RFC-BPR-0146. An open post's actions and the line menu.
	void test_post_actions_and_menu()
	{
		auto       shown   = page{ };
		auto&      finder  = shown.Finder;
		auto       actions = std::vector<std::pair<qt::finder_location, qt::finder_post_action>>{ };
		const auto t656    = std::string{ "row:review-thread:t656/review-comment:t656-1" };
		finder.set_post_action_dispatch([&actions](const qt::finder_location& aLocation, const qt::finder_post_action aAction) { actions.emplace_back(aLocation, aAction); });
		expect(finder.action_rect(t656, qt::finder_post_action::reply).isEmpty(), "a closed post offers nothing under its line");
		finder.toggle_post(t656);
		scroll_to(finder, t656);
		QApplication::processEvents();
		for (const auto action : { qt::finder_post_action::reply, qt::finder_post_action::quote, qt::finder_post_action::resolve, qt::finder_post_action::open_in_review }) {
			expect(finder.row_rect(t656).contains(finder.action_rect(t656, action)), "the open first comment offers Reply, Quote, Resolve and Open in Review");
		}
		press(*finder.list(), finder.action_rect(t656, qt::finder_post_action::quote).center());
		expect(actions.size() == 1U && actions.back().second == qt::finder_post_action::quote && actions.back().first.Post == "review-comment:t656-1", "Quote goes to the window");
		const auto picks = shown.Picks.size();
		press(*finder.list(), finder.action_rect(t656, qt::finder_post_action::open_in_review).center());
		expect(shown.Picks.size() == picks + 1U && shown.Destinations.back() == core::workbench_thread_destination::review, "Open in Review picks it for Review");

		// The line menu: Open in Review, Open Thread, then the read command.
		auto reads = std::vector<std::pair<std::string, bool>>{ };
		finder.set_read_dispatch([&reads](const std::string& aThread, const bool aRead) { reads.emplace_back(aThread, aRead); });
		const auto box = finder.row_rect(t656);
		finder.popup_row_menu(t656, QPoint{ box.left() + 80, box.top() + 10 });
		auto* menu = finder.row_menu();
		expect(menu != nullptr && menu->isVisible() && menu->defaultAction() == finder.open_in_review_action() && finder.read_here_action()->text() == QStringLiteral("Open Thread")
				   && finder.read_action() != nullptr && finder.read_action()->text() == QStringLiteral("Mark as Read"),
			   "the menu opens with Open in Review as its default, Open Thread and Mark as Read");
		menu->hide();
		finder.read_here_action()->trigger();
		expect(finder.thread_open("review-thread:t656"), "Open Thread opens the thread");
		finder.read_action()->trigger();
		expect(reads.size() == 1U && reads.back() == std::pair{ std::string{ "review-thread:t656" }, true }, "Mark as Read asks for the thread to be read");
		auto menuKey = QKeyEvent{ QEvent::KeyPress, Qt::Key_Menu, Qt::NoModifier };
		finder.list()->setFocus(Qt::OtherFocusReason);
		QApplication::sendEvent(finder.list(), &menuKey);
		menu = finder.row_menu();
		expect(menu != nullptr && menu->isVisible(), "the menu key opens the cursor's menu");
		menu->hide();
		finder.set_read_dispatch({ });
		finder.popup_row_menu(t656, QPoint{ box.left() + 80, box.top() + 10 });
		expect(finder.read_action() != nullptr && !finder.read_action()->isEnabled(), "without a read path the read command is disabled");
		finder.row_menu()->hide();
	}

	/// \brief RFC-BPR-0146 AC12, as the owner amended it on 2026-12-08:
	/// opening posts never walks the list. With nothing to scroll the list
	/// moves up and makes no blank space; where it can scroll, the line
	/// clicked keeps its place.
	void test_opening_posts_never_walks_the_list()
	{
		auto  shown  = page{ };
		auto& finder = shown.Finder;
		finder.resize(1000, 640);
		finder.toggle_thread("review-thread:g282");
		QApplication::processEvents();
		auto* const bar = finder.list()->verticalScrollBar();
		bar->setValue(0);
		QApplication::processEvents();
		const auto first = finder.shown_keys().front();
		const auto a     = std::string{ "row:review-thread:g282/review-comment:g282-1" };
		const auto b     = std::string{ "row:review-thread:g282/review-comment:g282-2" };
		const auto top   = finder.row_rect(first).top();
		const auto click = [&finder](const std::string& aKey) { press(*finder.list(), QPoint{ finder.row_rect(aKey).left() + 220, finder.row_rect(aKey).top() + 10 }); };
		for (auto round = 0; round < 12; ++round) {
			click(round % 2 == 0 ? a : b);
			expect(finder.row_rect(first).top() == top, "alternating two posts near the top never moves the first line");
			expect(bar->minimum() == 0 && bar->value() == 0, "and makes no space above it");
		}
		expect(bar->value() == 0 && bar->minimum() == 0, "the list is still at its top");

		// Scrolled: the line clicked holds within a pixel.
		finder.toggle_post(finder.opened_post());
		finder.toggle_thread("review-thread:branching-thread-v1");
		QApplication::processEvents();
		bar->setValue(bar->maximum() / 2);
		QApplication::processEvents();
		auto held = std::string{ };
		for (const auto& row : shown_rows(finder)) {
			const auto rect = finder.row_rect(row);
			if (rect.top() > 120 && rect.bottom() < finder.list()->viewport()->height() - 40) {
				held = row;
				break;
			}
		}
		expect(!held.empty(), "a line in the middle of a scrolled list");
		for (auto round = 0; round < 6; ++round) {
			const auto before = finder.row_rect(held).top();
			click(held);
			expect(std::abs(finder.row_rect(held).top() - before) <= 1, "the line clicked holds within a pixel");
		}
	}

	/// \brief RFC-BPR-0146. The rails as drawn: the first comment's rail
	/// down its avatar's column, the elbows into each reply, the stub's bead,
	/// and the branch under the pointer lit to the first comment.
	void test_rails_as_drawn()
	{
		auto       shown  = page{ };
		auto&      finder = shown.Finder;
		const auto thread = std::string{ "review-thread:t656" };
		finder.toggle_thread(thread);
		const auto rows = std::vector<std::string>{ "row:review-thread:t656/review-comment:t656-1", "row:review-thread:t656/review-comment:t656-2", "row:review-thread:t656/review-comment:t656-3",
													"row:review-thread:t656/review-comment:t656-4" };
		scroll_to(finder, rows.front(), QAbstractItemView::PositionAtTop);
		hover(*finder.list(), QPoint{ 2, 2 });
		QApplication::processEvents();
		const auto image  = finder.list()->viewport()->grab().toImage();
		const auto scale  = image.devicePixelRatio();
		const auto pixel  = [&](const QPoint aPoint) { return image.pixelColor(QPoint{ static_cast<int>(aPoint.x() * scale), static_cast<int>(aPoint.y() * scale) }); };
		const auto ground = pixel(QPoint{ finder.row_rect(rows[1]).right() - 4, finder.row_rect(rows[1]).bottom() - 2 });
		const auto avatar = finder.avatar_rect(rows.front());
		const auto centre = avatar.center().x();
		// The first comment's rail runs down past each reply to the last.
		for (std::size_t at = 1U; at < rows.size(); ++at) {
			const auto line = finder.row_rect(rows[at]);
			expect(pixel(QPoint{ centre, line.top() + 2 }) != ground, "the first comment's rail runs beside each reply");
			const auto replyAvatar = finder.avatar_rect(rows[at]);
			expect(pixel(QPoint{ replyAvatar.left() - 4, replyAvatar.center().y() + 1 }) != ground || pixel(QPoint{ replyAvatar.left() - 3, replyAvatar.center().y() }) != ground,
				   "an elbow comes into each reply's avatar");
		}
		const auto lastLine = finder.row_rect(rows.back());
		expect(pixel(QPoint{ centre, lastLine.bottom() - 1 }) == ground, "the rail stops at its last reply's elbow");
		expect(finder.rail_rect(rows.front()).contains(QPoint{ centre, finder.row_rect(rows[1]).center().y() }), "the rail is where a click folds it");

		// Hovering a reply lights its branch: its ring and the first comment's.
		hover(*finder.list(), QPoint{ finder.row_rect(rows[2]).left() + 300, finder.row_rect(rows[2]).center().y() });
		expect(finder.lit_rows() == std::vector<std::string>{ rows[0], rows[2] }, "the branch under the pointer is its post and the first comment");
		const auto lit = finder.list()->viewport()->grab().toImage();
		const auto at  = [&](const QPoint aPoint) { return lit.pixelColor(QPoint{ static_cast<int>(aPoint.x() * scale), static_cast<int>(aPoint.y() * scale) }); };
		expect(at(QPoint{ centre, finder.row_rect(rows[1]).top() + 2 }) != pixel(QPoint{ centre, finder.row_rect(rows[1]).top() + 2 }), "the rail up to the lit reply is lit");
		expect(at(QPoint{ centre, finder.row_rect(rows[3]).top() + 2 }) == pixel(QPoint{ centre, finder.row_rect(rows[3]).top() + 2 }), "past it the rail stays grey");

		// Hovering the rail shows its bead and lights nothing.
		hover(*finder.list(), QPoint{ centre, finder.row_rect(rows[1]).center().y() });
		expect(finder.hovered_rail() == rows.front() && finder.lit_rows().empty(), "the rail under the pointer is the first comment's, and nothing is lit");
	}

	/// \brief The page as drawn: light and dark, the high-contrast palettes,
	/// larger text and the narrowest window, nothing clipped.
	void test_renders()
	{
		const auto expected = qEnvironmentVariable("BPR_EXPECTED_QT_SCALE");
		const auto prefix   = qEnvironmentVariable("BPR_QT_FINDER_RENDER_PATH");
		struct variant
		{
			const char* Name;
			QColor      Base;
			QColor      Text;
			int         Width;
			qreal       Font;
		};
		const auto variants = std::array{
			variant{ "light", QColor{ 0xFF, 0xFF, 0xFF }, QColor{ 0x1F, 0x23, 0x28 }, 1000, 1.0 },
			variant{ "dark", QColor{ 0x22, 0x27, 0x2E }, QColor{ 0xE6, 0xED, 0xF3 }, 1000, 1.0 },
			variant{ "contrast-light", QColor{ 0xFF, 0xFF, 0xFF }, QColor{ 0x00, 0x00, 0x00 }, 640, 1.3 },
			variant{ "contrast-dark", QColor{ 0x00, 0x00, 0x00 }, QColor{ 0xFF, 0xFF, 0xFF }, 640, 1.3 },
		};
		for (const auto& entry : variants) {
			auto  shown   = page{ };
			auto& finder  = shown.Finder;
			auto  palette = QApplication::palette();
			palette.setColor(QPalette::Base, entry.Base);
			palette.setColor(QPalette::Window, entry.Base);
			palette.setColor(QPalette::Text, entry.Text);
			palette.setColor(QPalette::WindowText, entry.Text);
			palette.setColor(QPalette::ButtonText, entry.Text);
			palette.setColor(QPalette::PlaceholderText, entry.Base.lightness() < 128 ? QColor{ 0x9B, 0xA4, 0xAE } : QColor{ 0x6E, 0x77, 0x81 });
			finder.setPalette(palette);
			auto font = finder.font();
			font.setPointSizeF(font.pointSizeF() * entry.Font);
			finder.setFont(font);
			finder.resize(entry.Width, 700);
			finder.set_reading({ .Thread = "review-thread:t656", .Post = "review-comment:t656-3" });
			QApplication::processEvents();
			if (!expected.isEmpty()) {
				expect(std::abs(finder.devicePixelRatioF() - expected.toDouble()) < 0.01, "the page renders at the scale the row asked for");
			}
			// Nothing clipped: every line's avatar, counts and time sit inside
			// it, and the words keep room at the narrowest width.
			for (const auto& key : shown_rows(finder)) {
				const auto rect = finder.row_rect(key);
				if (rect.bottom() < 0 || rect.top() > finder.list()->viewport()->height()) {
					continue;
				}
				const auto avatar   = finder.avatar_rect(key);
				const auto trailing = finder.trailing_rect(key);
				expect(rect.contains(avatar) && (trailing.isEmpty() || (rect.contains(trailing) && trailing.left() > avatar.right() + 60)),
					   std::string{ "a line's parts sit inside it, clear of each other: " } + entry.Name);
			}
			const auto image = finder.grab().toImage();
			expect(!image.isNull(), "the page renders");
			// RFC-BPR-0146 (owner, 2026-12-08): no line is washed, the
			// selection's included; the avatar is drawn on the page's ground.
			const auto open   = finder.row_rect("row:review-thread:t656/review-comment:t656-1");
			const auto avatar = finder.avatar_rect("row:review-thread:t656/review-comment:t656-1");
			const auto at     = finder.list()->viewport()->mapTo(&finder, QPoint{ avatar.left() + 3, avatar.center().y() }) * finder.devicePixelRatioF();
			const auto ground = finder.list()->viewport()->mapTo(&finder, QPoint{ open.right() - 2, open.bottom() - 1 }) * finder.devicePixelRatioF();
			const auto plain  = finder.list()->viewport()->mapTo(&finder, QPoint{ open.right() - 2, open.bottom() + 40 }) * finder.devicePixelRatioF();
			if (open.isValid() && image.rect().contains(at) && image.rect().contains(plain)) {
				expect(image.pixelColor(at) != image.pixelColor(plain), std::string{ "the avatar is drawn: " } + entry.Name);
				expect(image.pixelColor(ground) == image.pixelColor(plain), std::string{ "and the line is not washed: " } + entry.Name);
			}
			if (!prefix.isEmpty()) {
				expect(image.save(prefix + QStringLiteral("-%1.png").arg(QString::fromLatin1(entry.Name))), "the render is saved");
			}
		}
	}

	/// \brief [[BPR-1584]]. The rows fill the page up to the reading width;
	/// the people, counts and state stay at the row's right end.
	void test_rows_fill_the_reading_width()
	{
		auto       shown  = page{ };
		auto&      finder = shown.Finder;
		const auto t656   = std::string{ "row:review-thread:t656/review-comment:t656-1" };
		const auto prefix = qEnvironmentVariable("BPR_QT_FINDER_RENDER_PATH");
		const auto page   = [&finder] { return finder.list()->viewport()->width(); };
		struct width_case
		{
			int                 Window;
			core::reading_width Width;
		};
		for (const auto& [window, width] : { width_case{ 1'280, core::reading_width::wide }, width_case{ 1'900, core::reading_width::wide }, width_case{ 3'440, core::reading_width::wide },
											 width_case{ 1'900, core::reading_width::narrow }, width_case{ 3'440, core::reading_width::medium },
											 width_case{ 3'440, core::reading_width::full } }) {
			finder.set_reading_limit(core::reading_width_limit(width));
			finder.resize(window, 700);
			QApplication::processEvents();
			finder.list()->scrollTo(finder.list()->model()->index(0, 0));
			QApplication::processEvents();
			const auto row            = finder.row_rect(t656);
			const auto column         = static_cast<int>(core::reading_column_width(width, static_cast<std::uint32_t>(page() - 16)));
			const auto trailing       = finder.trailing_rect(t656);
			const auto [left, across] = finder.column();
			expect(row.width() == page(), "the row's rectangle is the page's width");
			expect(across == column && trailing.right() == row.left() + left + column - 1 && trailing.right() <= row.right(),
				   "the people, counts and state end at the reading column's right edge: " + std::to_string(window) + " " + std::to_string(static_cast<int>(width)));
			if (const auto limit = core::reading_width_limit(width); !limit.has_value() || static_cast<int>(*limit) >= page() - 16) {
				expect(left == 8 && trailing.right() >= page() - 8 - 1, "rows narrower than the reading width reach the page's edges");
			} else {
				// RFC-BPR-0146 ([[BPR-2576]]). The column Cards reads in:
				// centred on the list, not kept at the page's left.
				const auto whole = finder.list()->width() - 2 * finder.list()->frameWidth();
				expect(left > 8 && std::abs(left - (whole - (left + across))) <= 1, "a page wider than the reading width centres its rows, as Cards centres its cards: " + std::to_string(window) + " " + std::to_string(static_cast<int>(width)));
			}
			if (width != core::reading_width::full && window == 3'440) {
				expect(trailing.right() < page() - 400, "an ultra-wide window's rows stop at the reading width");
			}
		}
		// Negative control: the 880-pixel cap the rows had would fail here.
		finder.set_reading_limit(core::reading_width_limit(core::reading_width::wide));
		finder.resize(1'900, 700);
		QApplication::processEvents();
		expect(finder.trailing_rect(t656).right() > 880 + 200, "a 1900-pixel window's rows run past the old 880-pixel cap");
		// [[BPR-1584]]. Each reading width at an ordinary and an ultra-wide
		// window, for the owner's look.
		for (const auto& [option, label] : { std::pair{ core::reading_width::narrow, "narrow" }, std::pair{ core::reading_width::medium, "medium" },
											 std::pair{ core::reading_width::wide, "wide" }, std::pair{ core::reading_width::full, "full" } }) {
			finder.set_reading_limit(core::reading_width_limit(option));
			for (const auto window : { 1'900, 3'440 }) {
				finder.resize(window, 520);
				QApplication::processEvents();
				const auto image = finder.grab().toImage();
				if (!prefix.isEmpty()) {
					expect(image.save(prefix + QStringLiteral("-width-%1-%2.png").arg(QString::fromLatin1(label)).arg(window)), "the width render is saved");
				}
			}
		}
		finder.set_reading_limit(core::reading_width_limit(core::reading_width::wide));
		// Renders, hover and selected rows, Light and Dark, ordinary and
		// ultra-wide.
		for (const auto& [name, base, text] : { std::tuple{ "light", QColor{ 0xFF, 0xFF, 0xFF }, QColor{ 0x1F, 0x23, 0x28 } }, std::tuple{ "dark", QColor{ 0x22, 0x27, 0x2E }, QColor{ 0xE6, 0xED, 0xF3 } } }) {
			auto palette = QApplication::palette();
			palette.setColor(QPalette::Base, base);
			palette.setColor(QPalette::Window, base);
			palette.setColor(QPalette::Text, text);
			palette.setColor(QPalette::WindowText, text);
			palette.setColor(QPalette::ButtonText, text);
			finder.setPalette(palette);
			for (const auto window : { 1'900, 3'440 }) {
				finder.resize(window, 520);
				finder.set_reading({ .Thread = "review-thread:t656", .Post = "review-comment:t656-3" });
				finder.enter();
				QApplication::processEvents();
				finder.list()->scrollTo(finder.list()->model()->index(0, 0));
				const auto other = std::string{ "row:review-thread:t38/review-comment:t38-1" };
				const auto box   = finder.row_rect(other);
				hover(*finder.list(), QPoint{ box.left() + 90, box.center().y() });
				const auto image = finder.grab().toImage();
				expect(!image.isNull(), "the rows render");
				if (!prefix.isEmpty()) {
					expect(image.save(prefix + QStringLiteral("-rows-%1-%2.png").arg(QString::fromLatin1(name)).arg(window)), "the rows render is saved");
				}
			}
		}
	}

	/// \brief [[BPR-2300]]. Each row is one line of its first post's
	/// excerpt, read as Discuss reads a closed note: no Markdown marks, code
	/// in the code font, blocks named, cut at a whole word.
	void test_rows_show_one_clean_line()
	{
		auto       made = std::vector<conversation>{ };
		const auto file = std::string{ "src/net/retry_policy.cpp" };
		add_flat(made, "m1", file, 10, { { "jiayin", "## Backoff\n\nThe delay **doubles** each time, see [the notes](https://example.invalid/notes).\n\n- one\n- two" } });
		add_flat(made, "m2", file, 20, { { "tbutler", "```suggestion\nconst auto delay = std::min(aDelay * 2, aCap);\n```" } });
		add_flat(made, "m3", file, 30, { { "jiayin", "> Is the cap ever zero?\n\nNo, `retry_cap()` is at least one." } });
		add_flat(made, "m4", file, 40, { { "tbutler", "<!-- bot: keep -->\n![chart](https://example.invalid/chart.png)\n\nThe chart shows it settle :tada:" } });
		add_flat(made, "m5", file, 50,
				 { { "jiayin", "nitpick: Prefer `std::chrono::milliseconds` over a bare integer here, because a reader of this retry loop cannot tell whether the delay is counted in milliseconds or in seconds, and the "
							   "next change to it will guess.\nSecond line of the same paragraph." } });
		add_flat(made, "m6", file, 60, { { "tbutler", "Plain words." } });
		auto finder = qt::conversation_finder{ };
		finder.resize(1'000, 640);
		finder.adopt(made);
		finder.show();
		QApplication::processEvents();
		const auto key    = [](const std::string& aId) { return "row:review-thread:" + aId + "/review-comment:" + aId + "-1"; };
		const auto leaked = [](const QString& aText) {
			return aText.contains(QLatin1Char{ '`' }) || aText.contains(QLatin1Char{ '#' }) || aText.contains(QLatin1String{ "**" }) || aText.contains(QLatin1String{ "](" })
				|| aText.contains(QLatin1String{ "<!--" }) || aText.contains(QLatin1String{ "![" }) || aText.startsWith(QLatin1Char{ '>' }) || aText.startsWith(QLatin1String{ "- " })
				|| aText.contains(QLatin1Char{ '\n' });
		};
		const auto plainHeight = finder.row_rect(key("m6")).height();
		for (const auto* const id : { "m1", "m2", "m3", "m4", "m5" }) {
			const auto words = finder.row_words(key(id));
			std::cerr << "ROW_WORDS " << id << " [" << words.Text.toStdString() << "] code [" << words.Code.join(QLatin1Char{ '|' }).toStdString() << "] tokens ["
					  << words.Tokens.join(QLatin1Char{ ',' }).toStdString() << "]\n";
			expect(!leaked(words.Text), std::string{ "no Markdown mark leaks into the row: " } + id);
			expect(!leaked(finder.row_text(key(id))), std::string{ "nor into its accessible text: " } + id);
			expect(finder.row_rect(key(id)).height() == plainHeight, std::string{ "the row stays one line: " } + id);
		}
		const auto heading = finder.row_words(key("m1"));
		expect(heading.Text == QStringLiteral("Backoff The delay doubles each time, see the notes.") + QChar{ 0x2026 } || heading.Text == QStringLiteral("Backoff The delay doubles each time, see the notes."),
			   "a heading and its paragraph read as words, the link as its text");
		expect(heading.Tokens == QStringList{ QStringLiteral("List") }, "the list after it is named");
		const auto suggestion = finder.row_words(key("m2"));
		expect(suggestion.Text.isEmpty() && suggestion.Tokens == QStringList{ QStringLiteral("Suggestion") }, "a suggested change alone is named, its fence and code not shown");
		const auto quoted = finder.row_words(key("m3"));
		expect(quoted.Text == QStringLiteral("No, retry_cap() is at least one.") && quoted.Code == QStringList{ QStringLiteral("retry_cap()") } && quoted.Tokens == QStringList{ QStringLiteral("Quote") },
			   "a reply under a quote reads its own words, inline code in the code font");
		const auto imaged = finder.row_words(key("m4"));
		expect(imaged.Text == QStringLiteral("The chart shows it settle \U0001F389") && imaged.Tokens == QStringList{ QStringLiteral("Image") }, "an HTML comment is hidden, an image named, an emoji drawn");
		const auto ellipsis = QChar{ 0x2026 };
		for (const auto width : { 1'000, 640 }) {
			finder.resize(width, 640);
			QApplication::processEvents();
			const auto words = finder.row_words(key("m5"));
			expect(words.Code == QStringList{ QStringLiteral("std::chrono::milliseconds") }, "the long note's code stays whole and in the code font");
			expect(words.Text.startsWith(QStringLiteral("Prefer std::chrono::milliseconds over")) && words.Text.endsWith(ellipsis), "a long note is cut with an ellipsis, after its header");
			const auto shown = words.Text.chopped(1);
			const auto full  = QStringLiteral("Prefer std::chrono::milliseconds over a bare integer here, because a reader of this retry loop cannot tell whether the delay is counted in milliseconds or in seconds, and the next change to it will guess. Second line of the same paragraph.");
			expect(full.startsWith(shown) && (full.at(shown.size()).isSpace() || QStringView{ u".,;:" }.contains(full.at(shown.size()))), "it is cut at a whole word: " + std::to_string(width));
		}
		const auto prefix = qEnvironmentVariable("BPR_QT_FINDER_RENDER_PATH");
		if (!prefix.isEmpty()) {
			finder.resize(1'000, 360);
			QApplication::processEvents();
			expect(finder.grab().toImage().save(prefix + QStringLiteral("-markdown-rows.png")), "the Markdown rows render is saved");
		}
	}

	/// \brief [[BPR-2504]]. Hide bot threads: beside Hide resolved, off at
	/// first, it hides exactly the threads no person wrote in, by the rule
	/// and marks Discuss folds bots by, and is told when pressed.
	void test_hide_bot_threads()
	{
		const auto path = std::string{ "src/engine/renderer.cpp" };
		auto       made = std::vector<conversation>{ };
		add_flat(made, "b1", path, 10, { { "fixture-lint[bot]", "warning: `<vector>` is included and unused." } });
		add_flat(made, "b2", path, 20, { { "fixture-lint[bot]", "warning: a long line." }, { "Fixture-Coverage[BOT]", "Coverage of this line fell to 40%." } });
		add_flat(made, "m1", path, 30, { { "fixture-lint[bot]", "warning: shadowed `width`." }, { "jiayin", "Renamed it." } });
		add_flat(made, "h1", path, 40, { { "tbutler", "question: Why clear twice?" } });
		add_flat(made, "g1", path, 50, { { "fixture-lint[bot]", "warning: magic number." }, { "", "It is the frame budget." } });
		add_flat(made, "k1", path, 60, { { "release-helper", "Release notes updated." } });
		auto issue        = conversation{ };
		issue.Id          = "issue-comment:bot";
		issue.Kind        = application::github_conversation_kind::issue_comment;
		issue.AuthorLogin = "fixture-coverage[bot]";
		issue.Body        = "Coverage report: 81%.";
		made.push_back(issue);

		auto finder = qt::conversation_finder{ };
		auto told   = std::vector<core::view_filter_choice>{ };
		finder.set_filter_choice_dispatch([&told](const core::view_filter_choice aChoice) { told.push_back(aChoice); });
		finder.resize(900, 600);
		finder.adopt(made);
		finder.show();
		QApplication::processEvents();
		auto* const chip = finder.hide_bots_button();
		expect(chip != nullptr && chip->objectName() == QStringLiteral("threadFinderHideBots") && chip->isCheckable() && !chip->isChecked() && chip->isVisible(),
			   "Hide bot threads is a chip on the bar, off at first");
		expect(chip->focusPolicy() == Qt::StrongFocus && chip->accessibleName() == QStringLiteral("Hide bot threads with no human comment (3)") && chip->toolTip() == chip->accessibleName()
				   && chip->accessibleDescription().contains(QStringLiteral("GitHub App")),
			   "it names itself and how many threads it hides, to the pointer and to a screen reader");
		const auto all = std::vector<std::string>{ "b1", "b2", "m1", "h1", "g1", "k1" };
		expect(std::ranges::all_of(all, [&finder](const std::string& aId) { return has_row_of(finder, aId); }), "off, every thread is listed");

		chip->click();
		QApplication::processEvents();
		expect(finder.filters().HideBots && !told.empty() && told.back() == core::view_filter_choice{ .HideBots = true }, "a press hides them and is told, to be remembered");
		expect(!has_row_of(finder, "b1") && !has_row_of(finder, "b2"), "a thread only bots wrote in is hidden, one bot or two, in any case");
		expect(has_row_of(finder, "m1") && has_row_of(finder, "h1"), "a bot's thread a person answered stays, as does a person's");
		expect(has_row_of(finder, "g1"), "a reply from a deleted account counts as a person's");
		expect(has_row_of(finder, "k1"), "an author GitHub does not call a bot stays");
		if (const auto prefix = qEnvironmentVariable("BPR_QT_FINDER_RENDER_PATH"); !prefix.isEmpty()) {
			expect(finder.grab().toImage().save(prefix + QStringLiteral("-hide-bots.png")), "the Hide bot threads render is saved");
		}
		const auto pathless = finder.shown_keys();
		expect(std::ranges::none_of(pathless, [](const std::string& aKey) { return aKey.starts_with("row:issue-comment:bot/"); }), "a bot's pull request comment is hidden under Not on a file too");

		// Discuss's marks: an author marked as a bot is one here too.
		const auto repository = core::repository_mark_key("github.com", "bpr-fixtures", "engine");
		const auto marked     = core::mark_author({ }, repository, "release-helper", true);
		finder.set_author_bots(core::marks_of(marked, repository));
		QApplication::processEvents();
		expect(finder.treats_as_bot("release-helper") && !has_row_of(finder, "k1") && chip->accessibleName().endsWith(QStringLiteral("(4)")), "Mark as bot in Discuss hides that author's threads here");
		finder.set_author_bots({ });
		QApplication::processEvents();
		expect(has_row_of(finder, "k1"), "and the mark undone lists them again");

		// The keyboard toggles it as it does the other chips.
		chip->setFocus(Qt::OtherFocusReason);
		key(*chip, Qt::Key_Space, QStringLiteral(" "));
		auto release = QKeyEvent{ QEvent::KeyRelease, Qt::Key_Space, Qt::NoModifier, QStringLiteral(" ") };
		QApplication::sendEvent(chip, &release);
		QApplication::processEvents();
		expect(!chip->isChecked() && !finder.filters().HideBots && has_row_of(finder, "b1") && told.back() == core::view_filter_choice{ }, "Space turns it off and that is told");

		// Nothing left: the empty page's Show all threads turns it off too.
		auto filters     = finder.filters();
		filters.HideBots = true;
		filters.Search   = QStringLiteral("Coverage of this line");
		finder.set_filters(filters);
		QApplication::processEvents();
		auto* const pages = finder.findChild<QStackedWidget*>(QStringLiteral("threadFinderPages"));
		expect(chip->isChecked() && pages != nullptr && pages->currentWidget()->objectName() == QStringLiteral("threadFinderEmpty"), "a search only a hidden bot thread matches shows the empty page");
		auto* const reset = finder.findChild<QAbstractButton*>(QStringLiteral("threadFinderEmptyReset"));
		expect(reset != nullptr, "the empty page offers Show all threads");
		reset->click();
		QApplication::processEvents();
		expect(!chip->isChecked() && !finder.filters().HideBots && has_row_of(finder, "b2") && told.back() == core::view_filter_choice{ }, "Show all threads shows the bots' threads again");

		// A thread a link asks for is shown even when the filter hid it.
		finder.set_filters({ .HideBots = true });
		QApplication::processEvents();
		auto cleared = false;
		expect(finder.reveal("review-thread:b1", { }, &cleared) && cleared && !finder.filters().HideBots, "revealing a hidden bot thread clears the filter");
	}

	/// \brief Nothing on a file: the page says so and where the rest is read.
	void test_nothing_on_a_file()
	{
		auto finder = qt::conversation_finder{ };
		auto only   = std::vector<conversation>{ };
		auto issue  = conversation{ };
		issue.Id    = "issue-comment:c1";
		issue.Kind  = application::github_conversation_kind::issue_comment;
		issue.Body  = "A pull request comment";
		only.push_back(issue);
		finder.adopt(only);
		finder.show();
		QApplication::processEvents();
		expect(finder.conversations().size() == 1U && finder.shown_keys().size() == 2U && finder.shown_keys().front() == "file:", "a PR comment has a row under Not on a file");
		finder.set_read_state({ { .Thread = issue.Id, .UnreadPosts = { issue.Id } } });
		finder.refresh();
		expect(finder.conversations().front().Unread == 1U && finder.list()->model()->index(0, 0).data(Qt::AccessibleTextRole).toString().contains(QStringLiteral("1 new")), "the pathless header carries the new count accessibly");
		const auto row = finder.shown_keys().back();
		finder.popup_row_menu(row, finder.row_rect(row).center());
		expect(!finder.open_in_review_action()->isEnabled() && finder.read_here_action()->isEnabled() && finder.row_menu()->defaultAction() == finder.read_here_action(),
			   "pathless comments are read here, with Review unavailable");
		finder.row_menu()->close();
		// Rebuilt only when shown: a hidden finder adopting a forest reads nothing.
		finder.hide();
		const auto before = finder.rebuilds();
		finder.adopt(forest());
		expect(finder.rebuilds() == before, "a hidden finder rebuilds nothing");
		finder.show();
		QApplication::processEvents();
		expect(finder.rebuilds() == before + 1U && finder.conversations().size() == 8U, "and rebuilds once when shown");
	}
	/// [[BPR-1841]]. A resolve in Threads: the row says it at once, Hide
	/// resolved drops it, and the list is not rebuilt.
	void test_a_projected_resolution_changes_the_row_without_a_rebuild()
	{
		auto finder = qt::conversation_finder{ };
		finder.adopt(forest());
		finder.show();
		QApplication::processEvents();
		const auto resolved = [&finder](const std::string& aId) {
			const auto found = std::ranges::find(finder.conversations(), aId, &qt::finder_conversation::Id);
			return found != finder.conversations().end() && found->Resolved;
		};
		auto filters         = finder.filters();
		filters.HideResolved = true;
		finder.set_filters(filters);
		const auto hidden = [&finder] {
			const auto keys = finder.shown_keys();
			return std::ranges::none_of(keys, [](const std::string& aKey) { return aKey.find("t656") != std::string::npos; });
		};
		expect(!resolved("review-thread:t656") && !hidden(), "an open thread is listed under Hide resolved");
		const auto before = finder.rebuilds();
		finder.present_thread_resolutions({ { "review-thread:t656", true } });
		expect(resolved("review-thread:t656") && hidden() && finder.rebuilds() == before, "resolved in place: Hide resolved drops it, nothing rebuilt");
		finder.present_thread_resolutions({ { "review-thread:t656", false } });
		expect(!resolved("review-thread:t656") && !hidden() && finder.rebuilds() == before, "reopened in place");
		finder.hide();
		finder.present_thread_resolutions({ { "review-thread:t656", true } });
		finder.adopt(forest());
		finder.show();
		QApplication::processEvents();
		expect(resolved("review-thread:t656"), "a rebuild lays the projection over the read");
	}

	/// [[BPR-1779]]. #186's shape in Threads: the file comments are rows on
	/// their files; under Not on a file the body-less Commented reviews add
	/// nothing, and the approvals stay as their verdicts, in time order.
	void test_reviews_are_rows_only_for_a_body_or_a_verdict()
	{
		auto forest = test::owner_186_forest();
		auto later  = conversation{ .Id = "issue-comment:early", .Kind = application::github_conversation_kind::issue_comment, .AuthorLogin = "jmarcin", .Body = "Rebased on main.", .CreatedAt = "2026-10-21T00:00:00Z" };
		forest.insert(forest.begin(), later);
		const auto conversations = qt::finder_conversations_of(forest, { }, true, { });
		auto       ids           = std::vector<std::string>{ };
		for (const auto& conversation : conversations) {
			ids.push_back(conversation.Id);
		}
		expect(ids == std::vector<std::string>{ "review-thread:h", "review-thread:cpp", "issue-comment:early", "review:csw", "review:sau" },
			   "file comments by file; then, in time order, the comment and the two approvals, and no body-less Commented review");
		expect(conversations[3].Verdict == QStringLiteral("Approved") && conversations[3].Posts.front().Words == QStringLiteral("Approved")
				   && conversations[3].Posts.front().Body.isEmpty() && conversations[2].Verdict.isEmpty(),
			   "an approval's row says Approved; no comment's body is shown as its words");
	}

	/// [[BPR-1779]]. Offscreen renders of #186's shape in Threads, light and
	/// dark: `<dir>/<phase>-threads-<theme>.png`.
	void render_owner_186(const QString& aDirectory, const QString& aPhase)
	{
		for (const auto dark : { false, true }) {
			auto palette = QApplication::palette();
			if (dark) {
				palette.setColor(QPalette::Base, QColor{ 0x0D, 0x11, 0x17 });
				palette.setColor(QPalette::Window, QColor{ 0x16, 0x1B, 0x22 });
				palette.setColor(QPalette::Text, QColor{ 0xE6, 0xED, 0xF3 });
				palette.setColor(QPalette::WindowText, QColor{ 0xE6, 0xED, 0xF3 });
				palette.setColor(QPalette::ButtonText, QColor{ 0xE6, 0xED, 0xF3 });
				palette.setColor(QPalette::Button, QColor{ 0x21, 0x26, 0x2D });
				palette.setColor(QPalette::PlaceholderText, QColor{ 0x8B, 0x94, 0x9E });
			} else {
				palette.setColor(QPalette::Base, Qt::white);
				palette.setColor(QPalette::Text, QColor{ 0x1F, 0x23, 0x28 });
			}
			auto finder = qt::conversation_finder{ };
			finder.setPalette(palette);
			finder.resize(640, 480);
			finder.adopt(test::owner_186_forest());
			finder.show();
			QApplication::processEvents();
			finder.grab().save(aDirectory + QStringLiteral("/%1-threads-%2.png").arg(aPhase, dark ? QStringLiteral("dark") : QStringLiteral("light")));
			finder.hide();
		}
	}
} // namespace

int main(int aArgc, char** aArgv)
{
	QApplication::setStyle(QStyleFactory::create(QStringLiteral("Windows")));
	QApplication application{ aArgc, aArgv };
	// [[BPR-2092]]. The owner's look of Threads with my drafts, all rows and
	// My drafts on, without the course's focus checks.
	if (aArgc > 2 && std::string_view{ aArgv[1] } == "--render-bpr-2092") {
		auto  shown  = page{ };
		auto& finder = shown.Finder;
		finder.resize(1100, 560);
		finder.set_saved_drafts(saved_drafts());
		const auto directory = QString::fromLocal8Bit(aArgv[2]);
		QDir{ }.mkpath(directory);
		QApplication::processEvents();
		static_cast<void>(finder.grab().save(directory + QStringLiteral("/threads-drafts-all.png"), "PNG"));
		finder.set_local_comments(local_comments());
		finder.set_filters({ .State = qt::finder_state::draft });
		QApplication::processEvents();
		static_cast<void>(finder.grab().save(directory + QStringLiteral("/threads-drafts-only.png"), "PNG"));
		finder.set_filters({ .State = qt::finder_state::local });
		QApplication::processEvents();
		static_cast<void>(finder.grab().save(directory + QStringLiteral("/threads-local-only.png"), "PNG"));
		std::cout << "render-bpr-2092:pass\n";
		return EXIT_SUCCESS;
	}
	if (aArgc > 3 && std::string_view{ aArgv[1] } == "--render-bpr-1779") {
		render_owner_186(QString::fromLocal8Bit(aArgv[2]), QString::fromLocal8Bit(aArgv[3]));
		std::cout << "render-bpr-1779:pass\n";
		return EXIT_SUCCESS;
	}
	test_reviews_are_rows_only_for_a_body_or_a_verdict();
	test_tree_reads_every_post();
	test_reads_whole_from_the_start();
	test_conversations_are_the_ones_on_a_file();
	test_search_and_filters();
	test_my_drafts();
	test_folding();
	test_keys_and_pick();
	test_post_actions_and_menu();
	test_opening_posts_never_walks_the_list();
	test_rails_as_drawn();
	test_rows_fill_the_reading_width();
	test_rows_show_one_clean_line();
	test_renders();
	test_hide_bot_threads();
	test_nothing_on_a_file();
	test_a_projected_resolution_changes_the_row_without_a_rebuild();
	std::cout << "conversation-finder-tests:pass\n";
	return EXIT_SUCCESS;
}
