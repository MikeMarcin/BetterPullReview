#include "bpr/qt/anchored_tooltip.hpp"
#include "bpr/qt/conversation_finder.hpp"

#include "owner_186_fixture.hpp"

#include <QAbstractButton>
#include <QAccessible>
#include <QApplication>
#include <QContextMenuEvent>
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

	[[nodiscard]] auto has_row_of(const qt::conversation_finder& aFinder, const std::string& aThread) -> bool
	{
		const auto rows = shown_rows(aFinder);
		return std::ranges::any_of(rows, [&aThread](const std::string& aRow) { return aRow.starts_with("row:review-thread:" + aThread + "/"); });
	}

	/// \brief The row rule: a GitHub thread is one row; branches only where a
	/// post has two or more replies that have replies; an unexpected shape
	/// costs nesting, never a post.
	void test_rows_branch_only_where_replies_have_replies()
	{
		// A flat thread: every reply answers the first.
		auto flat = std::vector<qt::finder_post>{ finder_post("p0", std::nullopt) };
		for (std::size_t index = 1U; index < 6U; ++index) {
			flat.push_back(finder_post("p" + std::to_string(index), 0U));
		}
		const auto flatRows = qt::finder_rows_of(flat);
		expect(flatRows.size() == 1U && flatRows.front().Posts.size() == 6U && !flatRows.front().Forks, "a GitHub thread is one row of every post");

		// The prototype's deep thread: three branches off the first comment,
		// and the third forks after its third reply into two that each have
		// replies.
		auto       deep  = std::vector<qt::finder_post>{ finder_post("r", std::nullopt) };
		const auto chain = [&deep](const std::string& aName, const std::size_t aFrom, const std::size_t aLength) {
			auto parent = aFrom;
			for (std::size_t index = 0U; index < aLength; ++index) {
				deep.push_back(finder_post(aName + std::to_string(index + 1U), parent));
				parent = deep.size() - 1U;
			}
		};
		chain("a", 0U, 8U);
		chain("b", 0U, 7U);
		chain("c", 0U, 3U);
		const auto c3 = deep.size() - 1U;
		chain("d", c3, 4U);
		chain("x", c3, 3U);
		const auto rows = qt::finder_rows_of(deep);
		expect(rows.size() == 6U, "the first comment, three branches, and the third's continuation and aside: six rows");
		const auto firstOf = [&deep](const qt::finder_row& aRow) { return deep[aRow.Posts.front()].Id; };
		expect(firstOf(rows[0]) == "r" && rows[0].Posts.size() == 1U && rows[0].Forks && rows[0].Level == 0U, "the first comment alone on its row, with rows under it");
		expect(firstOf(rows[1]) == "a1" && rows[1].Posts.size() == 8U && rows[1].Level == 1U
				   && rows[1].Connectors == std::vector{ qt::finder_connector::tee },
			   "branch A is one row of eight, a tee");
		expect(firstOf(rows[2]) == "b1" && rows[2].Posts.size() == 7U && rows[2].Connectors == std::vector{ qt::finder_connector::tee }, "branch B");
		expect(firstOf(rows[3]) == "c1" && rows[3].Posts.size() == 3U && rows[3].Forks && rows[3].Connectors == std::vector{ qt::finder_connector::end },
			   "branch C to its fork, the last branch");
		expect(firstOf(rows[4]) == "d1" && rows[4].Level == 2U
				   && rows[4].Connectors == (std::vector{ qt::finder_connector::blank, qt::finder_connector::tee }),
			   "C's continuation, one step in, under a finished outline");
		expect(firstOf(rows[5]) == "x1" && rows[5].Connectors == (std::vector{ qt::finder_connector::blank, qt::finder_connector::end }), "and the aside last");
		auto counted = std::size_t{ 0U };
		for (const auto& row : rows) {
			counted += row.Posts.size();
			expect(std::ranges::is_sorted(row.Posts), "a row's posts are in posting order");
		}
		expect(counted == deep.size(), "every post is on exactly one row");

		// A reply nobody answered stays on its parent's row.
		auto leaf = deep;
		leaf.push_back(finder_post("aside", c3));
		const auto leafRows = qt::finder_rows_of(leaf);
		expect(leafRows.size() == 6U && std::ranges::find(leafRows[3].Posts, leaf.size() - 1U) != leafRows[3].Posts.end(),
			   "an unanswered reply at a fork stays on its parent's row");

		// An unexpected shape: a parent that is later, itself or absent.
		auto       hostile     = std::vector<qt::finder_post>{ finder_post("h0", std::nullopt), finder_post("h1", 5U), finder_post("h2", 2U), finder_post("h3", std::nullopt) };
		const auto hostileRows = qt::finder_rows_of(hostile);
		expect(hostileRows.size() == 1U && hostileRows.front().Posts.size() == 4U, "posts that name no earlier parent answer the first, and none is lost");

		// A hostile depth costs memory, never the call stack.
		auto tall = std::vector<qt::finder_post>{ finder_post("t0", std::nullopt) };
		for (std::size_t index = 1U; index < 20'000U; ++index) {
			tall.push_back(finder_post("t" + std::to_string(index), index - 1U));
			if (index % 2U == 0U) {
				tall.push_back(finder_post("u" + std::to_string(index), index - 1U));
				tall.push_back(finder_post("v" + std::to_string(index), tall.size() - 1U));
			}
		}
		expect(!qt::finder_rows_of(tall).empty(), "a ten-thousand-deep forking chain lays out");

		// Negative control: a rule that put every reply on its own row would
		// have given the flat thread six rows.
		expect(flatRows.size() != flat.size(), "the control: one row is not one row per post");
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
		expect(branching.Rows.size() == 4U && branching.Rows[3].Posts.size() == 8U,
			   "branching-thread-v1: the first comment and three branches, C's unanswered aside on C's row");
	}

	/// \brief RFC-BPR-0146. A stand-in for the open card a window lends: a
	/// fixed height at any width.
	class fake_card final : public QWidget
	{
	public:
		explicit fake_card(const int aHeight)
			: Height{ aHeight }
		{ }

		[[nodiscard]] auto hasHeightForWidth() const -> bool override
		{
			return true;
		}

		[[nodiscard]] auto heightForWidth(int /*aWidth*/) const -> int override
		{
			return Height;
		}

		int Height;
	};

	struct page
	{
		qt::conversation_finder                         Finder;
		std::vector<qt::finder_location>                Picks;
		std::vector<core::workbench_thread_destination> Destinations;
		int                                             Leaves = 0;
		/// RFC-BPR-0146. What the expand gesture asked for, and the card a
		/// window would lend for it.
		std::vector<std::pair<qt::finder_location, bool>> Expands;
		std::unique_ptr<fake_card>                        Card;
		int                                               CardHeight = 300;

		page()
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
			Finder.set_expand_dispatch([this](const qt::finder_location& aLocation, const bool aOpen) {
				Expands.emplace_back(aLocation, aOpen);
				auto previous = std::move(Card);
				if (aOpen) {
					Card = std::make_unique<fake_card>(CardHeight);
				}
				Finder.present_expansion(aOpen ? aLocation.Thread : std::string{ }, Card.get());
			});
			Finder.show();
			QApplication::processEvents();
			Finder.enter();
			QApplication::processEvents();
		}
	};

	/// \brief Search, the three filters and the label lists.
	void test_search_and_filters()
	{
		auto  shown  = page{ };
		auto& finder = shown.Finder;
		expect(finder.search_field()->hasFocus(), "entering focuses the search");
		expect(shown_rows(finder).size() == 11U, "every row: four of the branching thread and seven single rows");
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
		expect(shown_rows(finder).size() == 4U && shown_rows(finder).front().starts_with("row:review-thread:branching-thread-v1/"),
			   "a person finds the conversations they posted in");
		finder.search_field()->setText(QStringLiteral("nothing anybody wrote"));
		expect(shown_rows(finder).empty(), "no match shows no row");
		key(*finder.search_field(), Qt::Key_Escape);
		expect(finder.search_field()->text().isEmpty() && shown_rows(finder).size() == 11U && shown.Leaves == 0, "Esc clears the search first");
		key(*finder.search_field(), Qt::Key_Escape);
		expect(shown.Leaves == 1, "and then leaves");

		finder.only_new_button()->click();
		expect(finder.filters().OnlyNew && shown_rows(finder).size() == 6U && has_row_of(finder, "t656") && has_row_of(finder, "g282") && !has_row_of(finder, "r6"),
			   "Only new keeps conversations with new posts");
		expect(finder.only_new_button()->accessibleName() == QStringLiteral("Only threads with new replies (3)"), "its count names the new threads");
		finder.only_new_button()->click();
		finder.hide_resolved_button()->click();
		expect(!has_row_of(finder, "t38") && shown_rows(finder).size() == 10U, "Hide resolved");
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
		expect(shown_rows(finder).size() == 11U, "Show all clears everything");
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
		expect(rows.size() == 17U, "every thread row, four draft rows and two Local rows");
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
		expect(rows_starting(published, "row:draft:") == 0U && rows_starting(published, "row:local:") == 0U && published.size() == 11U, "Published shows only published threads");

		choose_state(finder, qt::finder_state::all);
		expect(shown_rows(finder).size() == 17U && !finder.drafts_button()->isChecked(), "All shows every row again");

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

	/// \brief Folding: a file's header, and a row's oldest read posts past nine.
	void test_folding()
	{
		auto       shown   = page{ };
		auto&      finder  = shown.Finder;
		const auto longRow = std::string{ "row:review-thread:g282/review-comment:g282-1" };
		const auto beads   = finder.shown_beads(longRow);
		expect(beads.size() == 9U && finder.folded_posts(longRow) == 8U, "seventeen posts show nine and fold eight into +8");
		for (const auto index : { 3, 13, 14, 15, 16, 17 }) {
			expect(std::ranges::find(beads, "review-comment:g282-" + std::to_string(index)) != beads.end(), "new posts never fold, an early one among read ones included");
		}
		expect(std::ranges::find(beads, std::string{ "review-comment:g282-1" }) == beads.end() && std::ranges::find(beads, std::string{ "review-comment:g282-12" }) != beads.end(),
			   "the oldest read posts fold; the latest read ones stay");
		// The picked post never folds either.
		finder.set_reading({ .Thread = "review-thread:g282", .Post = "review-comment:g282-2" });
		const auto picked = finder.shown_beads(longRow);
		expect(std::ranges::find(picked, std::string{ "review-comment:g282-2" }) != picked.end() && std::ranges::find(picked, std::string{ "review-comment:g282-1" }) != picked.end(),
			   "the picked post and the path to it stay");
		finder.set_reading({ });
		// +n unfolds the row.
		const auto rect = finder.row_rect(longRow);
		const auto pill = finder.bead_rect(longRow, beads.front()).translated(-24, 0);
		press(*finder.list(), QPoint{ pill.center().x(), rect.center().y() });
		expect(finder.shown_beads(longRow).size() == 17U && finder.folded_posts(longRow) == 0U && shown.Picks.empty(), "+n shows every post and picks nothing");
		// A file's header folds its rows.
		const auto header = std::string{ "file:src/engine/renderer.cpp" };
		press(*finder.list(), finder.row_rect(header).center());
		const auto keys = finder.shown_keys();
		expect(!has_row_of(finder, "r6") && std::ranges::find(keys, header) != keys.end(), "a header folds its file");
		key(*finder.list(), Qt::Key_Right);
		expect(has_row_of(finder, "r6"), "Right unfolds it");
		key(*finder.list(), Qt::Key_Left);
		expect(!has_row_of(finder, "r6"), "Left folds it");
		finder.search_field()->setText(QStringLiteral("draw_scene"));
		expect(has_row_of(finder, "r6"), "a search opens folded files");
	}

	/// \brief The keys and the pick.
	void test_keys_and_pick()
	{
		auto        shown  = page{ };
		auto&       finder = shown.Finder;
		auto* const search = finder.search_field();
		key(*search, Qt::Key_Down);
		expect(finder.list()->hasFocus() && finder.cursor_key() == finder.shown_keys().front(), "Down from the search goes to the first row");
		key(*finder.list(), Qt::Key_Down);
		expect(finder.cursor_key().starts_with("row:review-thread:g282/"), "Down moves between rows");
		key(*finder.list(), Qt::Key_Right);
		key(*finder.list(), Qt::Key_Right);
		const auto second = finder.shown_beads(finder.cursor_key())[1];
		expect(finder.cursor_post() == second, "Right moves along a row's posts");
		expect(second == "review-comment:g282-10" && finder.preview() != nullptr && finder.preview()->accessibleName() == QStringLiteral("jiayin: Reply 10 about the stack."),
			   "and previews the post: the second shown bead, past the eight folded");
		key(*finder.list(), Qt::Key_Return);
		expect(shown.Picks.size() == 1U && shown.Picks.back().Post == second && shown.Picks.back().Thread == "review-thread:g282"
				   && shown.Picks.back().Path == QStringLiteral("src/adapters/qt/src/github_thread_map.cpp"),
			   "Return picks the post under the cursor");
		key(*finder.list(), Qt::Key_Left);
		key(*finder.list(), Qt::Key_Left);
		key(*finder.list(), Qt::Key_Return);
		expect(shown.Picks.back().Post == "review-comment:g282-1", "with no post chosen, Return picks the row's first post");
		key(*finder.list(), Qt::Key_Up);
		key(*finder.list(), Qt::Key_Up);
		expect(search->hasFocus() && finder.cursor_key().empty(), "Up past the first row goes back to the search");
		key(*finder.list(), Qt::Key_D, QStringLiteral("d"));
		key(*finder.list(), Qt::Key_Down);
		key(*finder.list(), Qt::Key_R, QStringLiteral("r"));
		expect(search->hasFocus() && search->text() == QStringLiteral("dr"), "typing in the list goes to the search");
		search->clear();

		// [[BPR-1582]]. The pointer: a click selects, as everywhere else,
		// and opens nothing; a double click on a bead picks its post, on the
		// rest of a row its first post; Shift with it asks for Discuss.
		const auto row    = std::string{ "row:review-thread:t656/review-comment:t656-1" };
		const auto rowBox = finder.row_rect(row);
		finder.list()->scrollTo(finder.list()->model()->index(0, 0));
		const auto third = finder.bead_rect(row, "review-comment:t656-3");
		expect(!third.isEmpty() && rowBox.contains(third), "the third post's bead is on its row");
		hover(*finder.list(), third.center());
		expect(finder.preview() != nullptr && finder.preview()->accessibleName().startsWith(QStringLiteral("jiayin: praise")), "hovering a bead previews its post");
		const auto picksBefore = shown.Picks.size();
		press(*finder.list(), third.center());
		expect(shown.Picks.size() == picksBefore && finder.cursor_key() == row && finder.cursor_post() == "review-comment:t656-3",
			   "a click on a bead selects its row and post and picks nothing");
		press(*finder.list(), QPoint{ finder.row_rect(row).left() + 120, finder.row_rect(row).center().y() });
		expect(shown.Picks.size() == picksBefore && finder.cursor_key() == row && finder.cursor_post().empty(), "a click on the row selects the row alone and picks nothing");
		double_click(*finder.list(), third.center());
		expect(shown.Picks.size() == picksBefore + 1U && shown.Picks.back().Post == "review-comment:t656-3", "a double click on a bead picks that post");
		double_click(*finder.list(), QPoint{ finder.row_rect(row).left() + 120, finder.row_rect(row).center().y() });
		expect(shown.Picks.back().Post == "review-comment:t656-1" && shown.Picks.back().Thread == "review-thread:t656", "a double click on a row picks its first post");
		// A branch row picks its own first post.
		const auto branchC = std::string{ "row:review-thread:branching-thread-v1/review-comment:branching-thread-v1-cc01" };
		finder.list()->scrollTo(finder.list()->model()->index(1, 0));
		QApplication::processEvents();
		double_click(*finder.list(), QPoint{ finder.row_rect(branchC).left() + 140, finder.row_rect(branchC).center().y() });
		expect(shown.Picks.back().Post == "review-comment:branching-thread-v1-cc01", "a branch row picks the branch's first post");
		expect(std::ranges::all_of(shown.Destinations, [](const core::workbench_thread_destination aDestination) { return aDestination == core::workbench_thread_destination::review; }),
			   "a double click and Return ask for Review");
		const auto picked = shown.Picks.size();
		double_click(*finder.list(), QPoint{ finder.row_rect(branchC).left() + 140, finder.row_rect(branchC).center().y() }, Qt::ShiftModifier);
		expect(shown.Picks.size() == picked && !shown.Expands.empty() && shown.Expands.back().second && shown.Expands.back().first.Thread == "review-thread:branching-thread-v1",
			   "Shift and a double click open the thread under its row (RFC-BPR-0146)");
		// Open, its branches are read in its card: their rows fold into its
		// first row until it closes.
		expect(finder.row_rect(branchC).isEmpty() && finder.cursor_key().starts_with("row:review-thread:branching-thread-v1/") && finder.cursor_key() != branchC,
			   "the branch's row folds into the thread's first row, which takes the cursor");
		finder.toggle_expansion(finder.cursor_key());
		expect(finder.expanded_thread().empty() && !finder.row_rect(branchC).isEmpty(), "closed, the branch has its row again");

		// Reopening starts on the conversation open in Review.
		finder.set_reading({ .Thread = "review-thread:t656", .Post = "review-comment:t656-3" });
		finder.enter();
		expect(finder.cursor_key() == row && search->hasFocus(), "the cursor starts on the open conversation, the search focused");
		expect(finder.row_text(row).startsWith(QStringLiteral("Line 656: tbutler, issue, ")) && finder.row_text(row).endsWith(QStringLiteral(", 4 posts, 2 new")),
			   "a row reads its line, author, label, words, posts and new count");
		expect(finder.row_text("row:review-thread:t38/review-comment:t38-1").endsWith(QStringLiteral(", resolved")), "and resolved");
		expect(finder.row_text(branchC).startsWith(QStringLiteral("Branch: reviewer-four")), "a branch row says so");
	}

	/// \brief RFC-BPR-0146 ([[BPR-2576]]) AC05. Reading a thread under its
	/// row: the arrow, Space, Shift+Return and the menu's Read Here; one
	/// thread open at a time; my draft is never read here.
	void test_disclosure_space_shift_return_and_menu()
	{
		auto        shown  = page{ };
		auto&       finder = shown.Finder;
		const auto  t656   = std::string{ "row:review-thread:t656/review-comment:t656-1" };
		const auto& first  = finder.cursor_key();
		expect(!finder.disclosure_rect(first).isEmpty() && !finder.disclosure_rect(t656).isEmpty(), "every thread's first row has its arrow");
		for (const auto& entry : finder.shown_keys()) {
			if (entry.starts_with("file:")) {
				expect(finder.disclosure_rect(entry).isEmpty(), "a file's header has no arrow");
			}
		}
		finder.list()->scrollTo(finder.list()->model()->index(0, 0));
		const auto box   = finder.row_rect(t656);
		const auto arrow = finder.disclosure_rect(t656);
		expect(box.contains(arrow), "the arrow sits inside its row");
		for (const auto& bead : finder.shown_beads(t656)) {
			expect(finder.bead_rect(t656, bead).left() > arrow.right(), "the arrow sits left of the people");
		}
		const auto picks = shown.Picks.size();
		press(*finder.list(), arrow.center());
		expect(shown.Picks.size() == picks && shown.Expands.size() == 1U && shown.Expands.back().second && shown.Expands.back().first.Thread == "review-thread:t656",
			   "a press on the arrow opens the thread under its row and picks nothing");
		expect(finder.expanded_thread() == "review-thread:t656" && finder.expansion() == shown.Card.get() && shown.Card->isVisible(), "the card shows under the row");
		expect(finder.expansion()->geometry().top() > finder.row_rect(t656).bottom(), "below the row");
		press(*finder.list(), finder.disclosure_rect(t656).center());
		expect(shown.Expands.size() == 2U && !shown.Expands.back().second && finder.expanded_thread().empty(), "a second press closes it");

		// Space and Shift+Return, from the list.
		finder.list()->setFocus(Qt::OtherFocusReason);
		finder.reveal("review-thread:t656", "review-comment:t656-1");
		key(*finder.list(), Qt::Key_Space, QStringLiteral(" "));
		expect(shown.Expands.size() == 3U && shown.Expands.back().second && finder.expanded_thread() == "review-thread:t656", "Space opens the cursor's thread");
		key(*finder.list(), Qt::Key_Space, QStringLiteral(" "));
		expect(shown.Expands.size() == 4U && !shown.Expands.back().second, "and Space again closes it");
		auto shiftReturn = QKeyEvent{ QEvent::KeyPress, Qt::Key_Return, Qt::ShiftModifier };
		QApplication::sendEvent(finder.list(), &shiftReturn);
		expect(shown.Expands.size() == 5U && shown.Expands.back().second && shown.Picks.size() == picks, "Shift+Return opens it too, and picks nothing");
		// In the search Space is a space.
		finder.search_field()->setFocus(Qt::OtherFocusReason);
		key(*finder.search_field(), Qt::Key_Space, QStringLiteral(" "));
		expect(shown.Expands.size() == 5U, "Space in the search types");
		finder.search_field()->clear();

		// The row menu: Read Here, beside Open in Review.
		const auto bead = finder.bead_rect(t656, "review-comment:t656-3");
		finder.popup_row_menu(t656, bead.center());
		auto* menu = finder.row_menu();
		expect(menu != nullptr && menu->isVisible() && menu->defaultAction() == finder.open_in_review_action() && finder.read_here_action()->isEnabled()
				   && finder.read_here_action()->objectName() == QStringLiteral("threadFinderReadHereAction"),
			   "the row menu opens with Open in Review as its default and offers Read Here");
		menu->hide();
		finder.read_here_action()->trigger();
		expect(shown.Expands.back().first.Thread == "review-thread:t656" && !shown.Expands.back().second, "Read Here on the open thread closes it");
		auto right = QContextMenuEvent{ QContextMenuEvent::Mouse, QPoint{ box.left() + 80, box.center().y() }, finder.list()->viewport()->mapToGlobal(QPoint{ box.left() + 80, box.center().y() }) };
		QApplication::sendEvent(finder.list()->viewport(), &right);
		menu = finder.row_menu();
		expect(menu != nullptr && menu->isVisible() && finder.cursor_key() == t656, "a right click on a row opens its menu and makes it the cursor's");
		menu->hide();
		finder.open_in_review_action()->trigger();
		expect(shown.Destinations.back() == core::workbench_thread_destination::review && shown.Picks.back().Post == "review-comment:t656-1",
			   "Open in Review asks for Review at the row's first post");

		// My draft: written beside its line, so never read here.
		finder.set_draft(qt::finder_draft{ .File = core::file_identity_of("src/engine/renderer.cpp"), .Line = 20U, .Body = QStringLiteral("draft words"), .Author = QStringLiteral("fixture-author") });
		finder.refresh();
		const auto draft = std::string{ "row:draft:unpublished/draft:unpublished" };
		const auto keys  = finder.shown_keys();
		expect(std::ranges::find(keys, draft) != keys.end(), "my draft has its row");
		finder.list()->scrollTo(finder.list()->model()->index(static_cast<int>(std::ranges::find(keys, draft) - keys.begin()), 0));
		QApplication::processEvents();
		const auto draftBox = finder.row_rect(draft);
		expect(finder.disclosure_rect(draft).isEmpty(), "my draft's row has no arrow");
		finder.popup_row_menu(draft, QPoint{ draftBox.left() + 80, draftBox.center().y() });
		menu = finder.row_menu();
		expect(menu != nullptr && menu->isVisible() && !finder.read_here_action()->isEnabled() && finder.open_in_review_action()->isEnabled(), "and its menu offers Review alone");
		menu->hide();
	}

	/// \brief RFC-BPR-0146 AC12. The row acted on keeps its place: with a
	/// thread open above and room to scroll, above with no room, below, and
	/// at the end of the list; one thread open at most; and the space made
	/// above the first row goes as the list scrolls down, for good.
	void test_expansion_keeps_the_row_in_place()
	{
		auto  shown  = page{ };
		auto& finder = shown.Finder;
		finder.resize(1000, 420);
		QApplication::processEvents();
		auto* const bar  = finder.list()->verticalScrollBar();
		const auto  rows = shown_rows(finder);
		expect(rows.size() >= 6U, "enough rows to scroll with a thread open");
		const auto top = [&finder](const std::string& aKey) { return finder.row_rect(aKey).top(); };
		const auto act = [&finder](const std::string& aKey) { press(*finder.list(), finder.disclosure_rect(aKey).center()); };

		// Below: nothing above moves, so the row stays without scrolling.
		bar->setValue(0);
		const auto first  = rows.front();
		const auto before = top(first);
		act(first);
		expect(std::abs(top(first) - before) <= 1 && finder.expanded_thread() == shown.Expands.back().first.Thread, "a row opened at the top stays where it was");
		expect(bar->value() == 0 && finder.list_space().Top == 0, "nothing scrolled");
		{
			// The row is drawn in its own place, above its card: its pixels
			// are not one blank colour.
			const auto image = finder.list()->viewport()->grab().toImage();
			const auto row   = finder.row_rect(first).intersected(image.rect());
			auto       inked = false;
			for (auto y = row.top(); y <= row.bottom() && !inked; ++y) {
				for (auto x = row.left(); x <= row.right() && !inked; ++x) {
					inked = image.pixelColor(x, y) != image.pixelColor(row.left(), row.top());
				}
			}
			expect(!row.isEmpty() && inked, "the row with its thread open is drawn where it stands");
			expect(shown.Card != nullptr && shown.Card->geometry().top() > finder.row_rect(first).bottom(), "its card is under it");
		}

		// Another thread open above, with no room to scroll: the list makes
		// room above the first row.
		const auto second = rows[1];
		const auto at     = top(second);
		act(second);
		expect(std::abs(top(second) - at) <= 1, "a row under an open thread stays where it was when that thread closes");
		expect(finder.expanded_thread() == shown.Expands.back().first.Thread && shown.Expands.back().first.Thread != shown.Expands.front().first.Thread, "one thread open at most");
		const auto space = finder.list_space().Top;
		expect(space > 0 && bar->minimum() == -space && bar->value() == -space, "the space above the first row is the closed thread's height");
		// Scrolling down spends that space and the rows move only by what
		// was scrolled; scrolling back does not bring it back.
		const auto scrolled = std::min(60, space);
		const auto then     = top(second);
		bar->setValue(bar->value() + scrolled);
		QApplication::processEvents();
		expect(finder.list_space().Top == space - scrolled && std::abs(top(second) - (then - scrolled)) <= 1, "scrolling down shrinks the space by what was scrolled");
		bar->setValue(bar->minimum() - 100);
		QApplication::processEvents();
		expect(bar->minimum() == -(space - scrolled) && finder.list_space().Top == space - scrolled, "scrolling back up does not bring it back");

		// With room to scroll: the list scrolls by what closed above.
		bar->setValue(bar->maximum());
		QApplication::processEvents();
		const auto last = rows.back();
		const auto end  = top(last);
		act(last);
		expect(std::abs(top(last) - end) <= 1, "a row at the end of the list stays where it was");
		const auto previous = rows[rows.size() - 2U];
		const auto under    = top(previous);
		act(previous);
		expect(std::abs(top(previous) - under) <= 1, "a row above an open thread stays where it was");
		const auto count = std::ranges::count_if(shown.Expands, [](const auto& aEntry) { return aEntry.second; });
		expect(count >= 4, "each press opened a thread");
	}

	/// \brief RFC-BPR-0146 ([[BPR-2576]]). A branched thread open under its
	/// row is read once, in its card: its branches' rows fold into its first
	/// row while it is open and are listed again when it closes. The owner,
	/// of the tree's rows over the card that repeats them (2026-12-08):
	/// "certainly not when there are multiple branches".
	void test_branches_fold_into_the_open_thread()
	{
		auto       shown  = page{ };
		auto&      finder = shown.Finder;
		const auto thread = std::string{ "review-thread:branching-thread-v1" };
		const auto mine   = [&] { return std::ranges::count_if(shown_rows(finder), [&](const std::string& aRow) { return aRow.starts_with("row:" + thread + "/"); }); };
		const auto all    = shown_rows(finder);
		const auto first  = *std::ranges::find_if(all, [&](const std::string& aRow) { return aRow.starts_with("row:" + thread + "/"); });
		const auto branch = std::string{ "row:review-thread:branching-thread-v1/review-comment:branching-thread-v1-cc01" };
		const auto t656   = std::string{ "row:review-thread:t656/review-comment:t656-1" };
		const auto top    = [&finder](const std::string& aKey) { return finder.row_rect(aKey).top(); };
		expect(mine() == 4 && first != branch, "closed, the thread lists its first comment and three branches");

		// Opened from a branch's row: the cursor and the place kept are the
		// thread's first row, and the branches are gone from the list.
		finder.list()->setFocus(Qt::OtherFocusReason);
		expect(finder.reveal(thread, "review-comment:branching-thread-v1-cc01") && finder.cursor_key() == branch, "the cursor is on a branch's row");
		const auto firstTop = top(first);
		const auto under    = top(t656);
		key(*finder.list(), Qt::Key_Space, QStringLiteral(" "));
		expect(finder.expanded_thread() == thread && finder.expansion() == shown.Card.get(), "Space on a branch's row opens its thread");
		expect(mine() == 1 && shown_rows(finder).size() == all.size() - 3U, "open, the thread is one row: its branches are read in its card");
		expect(finder.cursor_key() == first, "the cursor moves to the thread's first row");
		expect(std::abs(top(first) - firstTop) <= 1, "which stays where it was");
		expect(shown.Card->geometry().top() > finder.row_rect(first).bottom() && shown.Card->geometry().top() - finder.row_rect(first).bottom() <= 12, "its card is right under it");
		expect(finder.row_rect(branch).isEmpty() && finder.disclosure_rect(branch).isEmpty(), "a folded branch has no row");
		// The rows under it moved by the card less the three rows folded.
		expect(top(t656) > under, "the rows below make room for the card");

		// A filter change while it is open keeps the fold.
		finder.search_field()->setText(QStringLiteral("observer-three"));
		expect(mine() == 1, "searching while it is open keeps its branches folded");
		finder.search_field()->clear();
		expect(mine() == 1 && shown_rows(finder).size() == all.size() - 3U, "and clearing the search does too");

		// A branch's post is revealed on the thread's first row.
		expect(finder.reveal(thread, "review-comment:branching-thread-v1-cc01") && finder.cursor_key() == first, "revealing a folded branch lands on the thread's row");

		// Another thread opening closes this one: its branches come back.
		press(*finder.list(), finder.disclosure_rect(t656).center());
		expect(finder.expanded_thread() == "review-thread:t656" && mine() == 4, "opening another thread unfolds the branches of the one that closed");
		press(*finder.list(), finder.disclosure_rect(t656).center());
		expect(finder.expanded_thread().empty() && shown_rows(finder) == all, "closed, every row is listed as before");

		// Opened and closed from its first row.
		press(*finder.list(), finder.disclosure_rect(first).center());
		expect(finder.expanded_thread() == thread && mine() == 1, "the arrow folds the branches too");
		press(*finder.list(), finder.disclosure_rect(first).center());
		expect(finder.expanded_thread().empty() && mine() == 4 && shown_rows(finder) == all, "and its second press lists them again");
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
			// Nothing clipped: every bead and state sits inside its row, and
			// the words keep room at the narrowest width.
			for (const auto& key : shown_rows(finder)) {
				const auto rect = finder.row_rect(key);
				if (rect.bottom() < 0 || rect.top() > finder.list()->viewport()->height()) {
					continue;
				}
				for (const auto& bead : finder.shown_beads(key)) {
					const auto box = finder.bead_rect(key, bead);
					expect(box.left() > rect.left() + 120 && box.right() < rect.right() && box.top() >= rect.top() && box.bottom() <= rect.bottom(),
						   std::string{ "a bead sits inside its row, clear of the words: " } + entry.Name);
				}
			}
			// RFC-BPR-0146. The cursor's row shows its arrow, inside the row
			// and clear of the people, at every width.
			const auto cursor = finder.cursor_key();
			const auto button = finder.disclosure_rect(cursor);
			expect(!button.isEmpty() && finder.row_rect(cursor).contains(button), std::string{ "the arrow sits inside its row: " } + entry.Name);
			for (const auto& bead : finder.shown_beads(cursor)) {
				expect(finder.bead_rect(cursor, bead).left() > button.right(), std::string{ "and left of the people: " } + entry.Name);
			}
			const auto image = finder.grab().toImage();
			expect(!image.isNull(), "the page renders");
			// The open conversation's row is washed amber, unlike the page.
			const auto open  = finder.row_rect("row:review-thread:t656/review-comment:t656-1");
			const auto at    = finder.list()->viewport()->mapTo(&finder, QPoint{ open.left() + 30, open.top() + 4 }) * finder.devicePixelRatioF();
			const auto plain = finder.list()->viewport()->mapTo(&finder, QPoint{ open.right() - 2, open.bottom() + 40 }) * finder.devicePixelRatioF();
			if (open.isValid() && image.rect().contains(at)) {
				expect(image.pixelColor(at) != image.pixelColor(plain), std::string{ "the open conversation's row is washed: " } + entry.Name);
			}
			if (!prefix.isEmpty()) {
				expect(image.save(prefix + QStringLiteral("-%1.png").arg(QString::fromLatin1(entry.Name))), "the render is saved");
			}
		}
	}

	/// \brief [[BPR-1582]]. The Review button beside the Discuss button, and
	/// the row menu's Mark as read or Mark as unread.
	void test_review_button_and_read_menu()
	{
		auto        shown  = page{ };
		auto&       finder = shown.Finder;
		auto        reads  = std::vector<std::pair<std::string, bool>>{ };
		const auto  t656   = std::string{ "row:review-thread:t656/review-comment:t656-1" };
		const auto  t38    = std::string{ "row:review-thread:t38/review-comment:t38-1" };
		const auto& first  = finder.cursor_key();
		finder.set_read_dispatch([&reads](const std::string& aThread, const bool aRead) { reads.emplace_back(aThread, aRead); });
		expect(!finder.review_button_rect(first).isEmpty() && finder.review_button_rect(t656).isEmpty(), "the cursor's row shows its Review button; another row does not");
		for (const auto& entry : finder.shown_keys()) {
			if (entry.starts_with("file:")) {
				expect(finder.review_button_rect(entry).isEmpty(), "a file's header has no Review button");
			}
		}
		finder.list()->scrollTo(finder.list()->model()->index(0, 0));
		const auto box = finder.row_rect(t656);
		hover(*finder.list(), QPoint{ box.left() + 80, box.center().y() });
		const auto review = finder.review_button_rect(t656);
		expect(!review.isEmpty() && box.contains(review), "hovering a row shows Review inside the row; RFC-BPR-0146 removed Discuss beside it");
		for (const auto& bead : finder.shown_beads(t656)) {
			expect(finder.bead_rect(t656, bead).left() > review.right(), "Review sits left of the people");
		}
		qt::hide_anchored_tooltip();
		QHelpEvent help{ QEvent::ToolTip, review.center(), finder.list()->viewport()->mapToGlobal(review.center()) };
		QApplication::sendEvent(finder.list()->viewport(), &help);
		const auto* const tip = qobject_cast<const QLabel*>(qt::anchored_tooltip());
		expect(tip != nullptr && tip->text() == QStringLiteral("Open in Review (%1)").arg(QKeySequence{ Qt::Key_Return }.toString(QKeySequence::NativeText)),
			   "the Review button's tooltip names it and its key");
		qt::hide_anchored_tooltip();
		const auto picks = shown.Picks.size();
		press(*finder.list(), review.center());
		expect(shown.Picks.size() == picks + 1U && shown.Destinations.back() == core::workbench_thread_destination::review && shown.Picks.back().Thread == "review-thread:t656",
			   "a press on the Review button opens the row in Review at once");

		// The row menu: Open in Review, Read Here, then the read command.
		finder.popup_row_menu(t656, QPoint{ box.left() + 80, box.center().y() });
		auto* menu = finder.row_menu();
		expect(menu != nullptr && finder.read_action() != nullptr && finder.read_action()->text() == QStringLiteral("Mark as Read") && finder.read_action()->isEnabled()
				   && menu->actions().indexOf(finder.read_action()) > menu->actions().indexOf(finder.read_here_action()),
			   "a thread with new posts offers Mark as Read after the two destinations");
		menu->hide();
		finder.read_action()->trigger();
		expect(reads.size() == 1U && reads.back() == std::pair{ std::string{ "review-thread:t656" }, true }, "Mark as Read asks for the thread to be read");
		const auto boxRead = finder.row_rect(t38);
		finder.popup_row_menu(t38, QPoint{ boxRead.left() + 80, boxRead.center().y() });
		menu = finder.row_menu();
		expect(menu != nullptr && finder.read_action()->text() == QStringLiteral("Mark as Unread") && finder.read_action()->isEnabled(),
			   "a read thread someone else wrote in offers Mark as Unread");
		menu->hide();
		finder.read_action()->trigger();
		expect(reads.size() == 2U && reads.back() == std::pair{ std::string{ "review-thread:t38" }, false }, "Mark as Unread asks for it to be new again");
		// By keyboard: the menu key on the cursor's row.
		auto menuKey = QKeyEvent{ QEvent::KeyPress, Qt::Key_Menu, Qt::NoModifier };
		finder.list()->setFocus(Qt::OtherFocusReason);
		QApplication::sendEvent(finder.list(), &menuKey);
		menu = finder.row_menu();
		expect(menu != nullptr && menu->isVisible() && finder.read_action() != nullptr, "the menu key opens the row menu with its read command");
		menu->hide();
		// Negative control: with nobody to hear it, the command is offered
		// disabled rather than doing nothing.
		finder.set_read_dispatch({ });
		finder.popup_row_menu(t38, QPoint{ boxRead.left() + 80, boxRead.center().y() });
		expect(finder.read_action() != nullptr && !finder.read_action()->isEnabled(), "without a read path the command is disabled");
		finder.row_menu()->hide();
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
	test_rows_branch_only_where_replies_have_replies();
	test_conversations_are_the_ones_on_a_file();
	test_search_and_filters();
	test_my_drafts();
	test_folding();
	test_keys_and_pick();
	test_disclosure_space_shift_return_and_menu();
	test_expansion_keeps_the_row_in_place();
	test_branches_fold_into_the_open_thread();
	test_review_button_and_read_menu();
	test_rows_fill_the_reading_width();
	test_rows_show_one_clean_line();
	test_renders();
	test_hide_bot_threads();
	test_nothing_on_a_file();
	test_a_projected_resolution_changes_the_row_without_a_rebuild();
	std::cout << "conversation-finder-tests:pass\n";
	return EXIT_SUCCESS;
}
