#include "bpr/qt/github_conversation_panel.hpp"

#include "bpr/application/workbench_runtime_ports.hpp"
#include "bpr/core/appearance_contrast.hpp"
#include "bpr/core/appearance_model.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/github_conversation_model.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QAccessible>
#include <QApplication>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QDir>
#include <QGuiApplication>
#include <QIcon>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPalette>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QRectF>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStyle>
#include <QStyleFactory>
#include <QStyleHints>
#include <QStyleOptionViewItem>
#include <QTabBar>
#include <QTextEdit>
#include <QToolButton>
#include <QTreeView>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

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

	[[nodiscard]] auto root(std::string aId, std::string aPath) -> conversation
	{
		return conversation{
			.Id       = std::move(aId),
			.Kind     = application::github_conversation_kind::review_thread,
			.Body     = std::string{ "a remark" },
			.Path     = std::move(aPath),
			.Line     = 12U,
			.DiffSide = application::github_conversation_diff_side::right,
			.AnchorAvailability
			= application::github_conversation_anchor_availability::current,
		};
	}

	[[nodiscard]] auto reply(std::string aId, std::string aParent) -> conversation
	{
		return conversation{
			.Id       = std::move(aId),
			.ParentId = std::move(aParent),
			.Kind     = application::github_conversation_kind::review_comment,
			.Body     = std::string{ "a reply" },
		};
	}

	/// \brief Every node the panel is showing, by identity.
	[[nodiscard]] auto shown(const qt::github_conversation_panel& aPanel)
		-> std::vector<std::string>
	{
		auto* const model = aPanel.model();
		auto        found = std::vector<std::string>{ };
		const auto  walk  = [&](const QModelIndex& aParent, auto& aSelf) -> void {
			for (auto row = 0; row < model->rowCount(aParent); ++row) {
				const auto index = model->index(row, 0, aParent);
				found.push_back(model->id_for_index(index));
				aSelf(index, aSelf);
			}
		};
		walk(QModelIndex{ }, walk);
		return found;
	}

	[[nodiscard]] auto contains(
		const std::vector<std::string>& aIds, const std::string_view aId) -> bool
	{
		return std::ranges::find(aIds, aId) != aIds.end();
	}

	/// \brief One review's conversation, spread across two files.
	[[nodiscard]] auto two_files() -> std::vector<conversation>
	{
		return {
			root("left-root", "src/left.cpp"),
			reply("left-reply", "left-root"),
			reply("left-deep", "left-reply"),
			root("right-root", "src/right.cpp"),
			reply("right-reply", "right-root"),
		};
	}

	/// \brief Anchoring keeps one file's threads and drops the other's.
	auto process_events() -> void
	{
		for (auto pass = 0; pass < 4; ++pass) {
			QApplication::processEvents();
		}
	}

	/// \brief [[BPR-1290]]. Beside the code the drawer is the notes, with Only
	/// new and Hide resolved as two icons; Discuss lists the same notes in file
	/// order under its scope, file and filter row.
	auto test_discuss_lists_the_notes_with_its_controls() -> void
	{
		auto panel = qt::github_conversation_panel{ };
		panel.resize(1400, 900);
		panel.show();
		process_events();
		panel.adopt({ root("thread", "src/file.cpp"), reply("c1", "thread") },
					QStringLiteral("1 review thread available."));
		process_events();
		expect(!panel.discuss() && !panel.cards()->feed() && !panel.discuss_controls()->isVisibleTo(&panel)
				   && !panel.view()->isVisibleTo(&panel) && panel.cards()->isVisibleTo(&panel)
				   && panel.read_tools()->isAncestorOf(panel.filter_unread_button())
				   && panel.filter_unread_button()->toolButtonStyle() == Qt::ToolButtonIconOnly,
			   "beside the code the drawer is the notes, its filters two icons, and the selection tree is never shown");
		expect(panel.findChild<QWidget*>(QStringLiteral("githubThreadMap")) == nullptr
				   && panel.findChild<QWidget*>(QStringLiteral("threadMapBranch")) == nullptr
				   && panel.findChild<QWidget*>(QStringLiteral("conversationMarkdownBody")) == nullptr,
			   "no thread map, path line or body pane is composed");
		expect(panel.filter_unread_button()->isCheckable() && !panel.filter_unread_button()->isChecked()
				   && panel.filter_unresolved_button()->accessibleName() == QStringLiteral("Hide resolved"),
			   "Only new and Hide resolved are checkable and off");

		panel.set_discuss(true);
		process_events();
		expect(panel.discuss() && panel.cards()->feed() && panel.discuss_controls()->isVisibleTo(&panel)
				   && panel.discuss_controls()->isAncestorOf(panel.filter_unread_button())
				   && panel.filter_unread_button()->toolButtonStyle() == Qt::ToolButtonTextBesideIcon
				   && panel.filter_unresolved_button()->toolButtonStyle() == Qt::ToolButtonTextBesideIcon
				   && panel.cards()->isVisibleTo(&panel) && !panel.view()->isVisibleTo(&panel),
			   "Discuss shows its band, Only new and Hide resolved with their words, above the same notes");
		expect(panel.discuss_summary()->isVisibleTo(&panel) && panel.discuss_controls()->isAncestorOf(panel.discuss_summary())
				   && panel.discuss_summary()->text() == QStringLiteral("1 thread, 1 unresolved, 0 new"),
			   "the band restates the counts, one conversation in the singular");
		panel.filter_unread_button()->setChecked(true);
		process_events();
		expect(panel.cards()->filters().UnreadOnly && panel.cards()->cards().empty(),
			   "Unread filters the list to what has a post newer than what I read");
		panel.filter_unread_button()->setChecked(false);
		panel.set_discuss(false);
		process_events();
		expect(!panel.discuss() && !panel.cards()->feed() && !panel.discuss_summary()->isVisibleTo(&panel)
				   && panel.read_tools()->isAncestorOf(panel.filter_unread_button()) && panel.cards()->isVisibleTo(&panel),
			   "leaving Discuss gives the filters back to the tab row");
	}

	auto test_anchoring_keeps_one_file() -> void
	{
		qt::github_conversation_panel panel;
		panel.adopt(two_files(), QStringLiteral("five conversations"));
		const auto everything = shown(panel);
		expect(everything.size() == 5U, "unanchored, the panel shows every node");
		const auto rootIndex  = panel.model()->index_for_id("left-root");
		const auto replyIndex = panel.model()->index_for_id("left-reply");
		const auto deepIndex  = panel.model()->index_for_id("left-deep");
		expect(replyIndex.parent() == rootIndex && deepIndex.parent() == replyIndex,
			   "reply rows nest under the root and preserve reply-to-reply depth");

		panel.set_anchor_file(core::file_identity_of("src/left.cpp"));
		const auto anchored = shown(panel);
		expect(
			anchored.size() == 3U,
			"anchoring to one file keeps that file's thread and no other");
		expect(
			contains(anchored, "left-root") && contains(anchored, "left-reply")
				&& contains(anchored, "left-deep"),
			"the whole thread survives, root and every reply under it");
		expect(
			!contains(anchored, "right-root")
				&& !contains(anchored, "right-reply"),
			"the other file's thread is gone entirely");
	}

	/// \brief A reply inherits its root's anchor rather than carrying one.
	///
	/// \details This is the case a per-node filter gets wrong. Replies have no
	/// `Path`, so a filter that asked each node for its own anchor would keep
	/// the root and drop every reply — leaving a thread that looks answered by
	/// nobody — or, matching the other way, keep a reply whose root was dropped
	/// and present it as a top-level remark.
	auto test_replies_have_no_anchor_of_their_own() -> void
	{
		const auto conversations = two_files();
		const auto replies       = std::ranges::count_if(
			conversations,
			[](const conversation& aValue) { return aValue.Path.empty(); });
		expect(
			replies == 3U,
			"the fixture's replies really do carry no path, so inheritance is "
			"what this test measures");

		qt::github_conversation_panel panel;
		panel.adopt(conversations, QStringLiteral("five conversations"));
		panel.set_anchor_file(core::file_identity_of("src/left.cpp"));
		const auto anchored = shown(panel);
		expect(
			contains(anchored, "left-deep"),
			"a reply two levels below the root is kept by its root's anchor");
	}

	/// \brief Changing the anchor re-filters without another projection.
	auto test_anchor_round_trip_preserves_identical_projection() -> void
	{
		qt::github_conversation_panel panel;
		const auto                    projection = std::vector{ root("t", "src/a.cpp"), reply("p", "t") };
		panel.adopt(projection, QStringLiteral("available"));
		panel.view()->setCurrentIndex(panel.model()->index_for_id("p"));
		panel.view()->collapse(panel.model()->index_for_id("t"));
		const auto measurements = panel.cards()->measurements();
		for (auto refresh = 0; refresh < 4; ++refresh) {
			panel.set_anchor_file(core::file_identity_of("src/a.cpp"));
			panel.set_anchor_file(std::nullopt);
		}
		expect(panel.cards()->measurements() == measurements
				   && panel.model()->id_for_index(panel.view()->currentIndex()) == "p"
				   && !panel.view()->isExpanded(panel.model()->index_for_id("t"))
				   && panel.cards()->current_thread() == "t",
			   "equivalent anchor projections retain measurements, selected reply and expansion");
		panel.clear(QStringLiteral("stale"));
		panel.set_anchor_file(core::file_identity_of("src/a.cpp"));
		expect(panel.model()->rowCount() == 0 && panel.cards()->cards().empty(),
			   "anchor changes after authority clear cannot restore retained conversations");
	}

	auto test_anchor_and_unchanged_refresh_measure_cards_once() -> void
	{
		qt::github_conversation_panel panel;
		const auto                    projection = two_files();
		panel.adopt(projection, QStringLiteral("available"));
		const auto layouts      = panel.cards()->layouts();
		const auto measurements = panel.cards()->measurements();
		panel.set_anchor_file(core::file_identity_of("src/left.cpp"));
		expect(panel.cards()->layouts() == layouts + 1U && panel.cards()->thread_count() == 1U
				   && panel.cards()->measurements() == measurements,
			   "changing the file anchor measures the final card forest only once");
		panel.view()->setCurrentIndex(panel.model()->index_for_id("left-reply"));
		panel.adopt(projection, QStringLiteral("updated availability"));
		expect(panel.cards()->layouts() == layouts + 1U
				   && panel.model()->id_for_index(panel.view()->currentIndex()) == "left-reply"
				   && panel.cards()->current_thread() == "left-root",
			   "unchanged refresh retains card measurements and exact selected reply");
	}

	auto test_changing_the_anchor_follows_immediately() -> void
	{
		qt::github_conversation_panel panel;
		panel.adopt(two_files(), QStringLiteral("five conversations"));
		panel.set_anchor_file(core::file_identity_of("src/left.cpp"));
		expect(shown(panel).size() == 3U, "anchored to the first file");

		// No second adopt. A reviewer moving between files expects the drawer
		// to follow them, not to wait for the network.
		panel.set_anchor_file(core::file_identity_of("src/right.cpp"));
		const auto moved = shown(panel);
		expect(
			moved.size() == 2U && contains(moved, "right-root")
				&& contains(moved, "right-reply"),
			"moving the anchor shows the other file's thread with no new "
			"projection");

		panel.set_anchor_file(std::nullopt);
		expect(
			shown(panel).size() == 5U,
			"clearing the anchor returns the review-wide conversation");
	}

	/// \brief A file nobody commented on shows nothing, not everything.
	auto test_a_file_without_threads_is_empty() -> void
	{
		qt::github_conversation_panel panel;
		panel.adopt(two_files(), QStringLiteral("five conversations"));
		panel.set_anchor_file(core::file_identity_of("src/untouched.cpp"));
		expect(
			shown(panel).empty(),
			"a file with no threads shows an empty drawer rather than falling "
			"back to the whole review");
		expect(
			!panel.availability_label()->text().isEmpty(),
			"the availability wording survives an empty anchor, so the reviewer "
			"is told why the drawer is empty");
	}

	/// \brief An orphaned reply is shown rather than silently dropped.
	auto test_an_orphan_is_kept_by_its_own_anchor() -> void
	{
		auto conversations = std::vector<conversation>{
			reply("orphan", "a-root-that-is-not-here"),
		};
		conversations.front().Path = "src/left.cpp";

		qt::github_conversation_panel panel;
		panel.adopt(conversations, QStringLiteral("one conversation"));
		panel.set_anchor_file(core::file_identity_of("src/left.cpp"));
		expect(
			contains(shown(panel), "orphan"),
			"a node whose parent is missing from the projection is judged on "
			"its own anchor, because discarding a comment for having a missing "
			"ancestor loses it silently");
	}

	auto test_exact_source_anchor_filters_file_side_and_line() -> void
	{
		auto conversations = std::vector<conversation>{
			root("right-12", "src/file.cpp"),
			root("left-12", "src/file.cpp"),
			root("right-13", "src/file.cpp"),
		};
		conversations[1].DiffSide = application::github_conversation_diff_side::left;
		conversations[2].Line     = 13U;
		qt::github_conversation_panel panel;
		panel.adopt(conversations, QStringLiteral("three conversations"));
		panel.set_anchor_file(core::file_identity_of("src/file.cpp"));
		const auto rightAccessible = panel.model()
										 ->index_for_id("right-12")
										 .data(Qt::AccessibleTextRole)
										 .toString();
		const auto leftAccessible  = panel.model()
										 ->index_for_id("left-12")
										 .data(Qt::AccessibleTextRole)
										 .toString();
		expect(rightAccessible.contains(QStringLiteral("head/right side"))
				   && leftAccessible.contains(QStringLiteral("base/left side"))
				   && rightAccessible != leftAccessible,
			   "accessible current-line roots name the pane side that selection targets");
		panel.set_anchor_line(core::source_line_ref{
			.Side = core::diff_side::right,
			.Line = 11U,
		});
		expect(
			shown(panel) == std::vector<std::string>{ "right-12" },
			"source selection keeps only the exact file, side, and one-based-to-zero-based line");
	}

	auto test_unplaced_anchor_wording_is_explicit() -> void
	{
		auto outdated = root("outdated", "src/file.cpp");
		outdated.Line.reset();
		outdated.OriginalLine       = 19U;
		outdated.AnchorAvailability = application::github_conversation_anchor_availability::outdated_revision;
		auto file                   = root("file", "src/file.cpp");
		file.Line.reset();
		file.AnchorAvailability = application::github_conversation_anchor_availability::file_level;
		auto missingSide        = root("missing-side", "src/file.cpp");
		missingSide.DiffSide.reset();
		missingSide.AnchorAvailability = application::github_conversation_anchor_availability::missing_side;
		auto missingLine               = root("missing-line", "src/file.cpp");
		missingLine.Line.reset();
		missingLine.AnchorAvailability        = application::github_conversation_anchor_availability::missing_current_line;
		auto                          current = root("current", "src/file.cpp");
		qt::github_conversation_panel panel;
		panel.adopt(
			{ outdated, file, missingSide, missingLine, current },
			QStringLiteral("five conversations"));
		panel.set_current_endpoint_placement(true, false);
		const auto outdatedText = panel.model()->index(0, 0).data().toString();
		const auto fileText     = panel.model()->index(1, 0).data().toString();
		const auto sideText     = panel.model()->index(2, 0).data().toString();
		const auto lineText     = panel.model()->index(3, 0).data().toString();
		const auto currentText  = panel.model()->index(4, 0).data().toString();
		expect(outdatedText.contains(QStringLiteral("outdated revision"))
				   && outdatedText.contains(QStringLiteral("original line 19")),
			   "outdated anchors remain visibly unplaced without guessing a current line");
		expect(fileText.contains(QStringLiteral("File-level thread"))
				   && fileText.contains(QStringLiteral("no source line anchor")),
			   "file-level anchors explicitly explain why no source line can be selected");
		expect(sideText.contains(QStringLiteral("diff side is missing"))
				   && lineText.contains(QStringLiteral("current line is missing")),
			   "missing placement facts remain explicit instead of defaulting a pane or line");
		expect(currentText.contains(
				   QStringLiteral("does not expose the current pull-request diff revision")),
			   "current GitHub coordinates name a selected-revision mismatch instead of appearing placed");
	}

	/// [[BPR-1781]]. Overview's Comments takes a new comment of its own: the
	/// composer asks to open and keep the draft, posts only by Comment, takes
	/// the host's presentation for its own key alone and starts again empty
	/// once the comment is posted.
	void test_a_new_comment_is_written_under_the_conversation()
	{
		bpr::qt::github_conversation_panel panel;
		panel.resize(420, 600);
		panel.show();
		QApplication::processEvents();
		expect(!panel.new_comment()->isVisible(), "the composer waits until it is offered");
		panel.set_new_comment_offered(true);
		QApplication::processEvents();
		expect(panel.new_comment()->isVisible() && !panel.new_comment_send()->isEnabled(), "offered, it shows with Comment off");
		auto asked = std::vector<std::pair<bpr::core::conversation_reply_action, QString>>{ };
		panel.set_new_comment_dispatch([&asked](const bpr::core::conversation_reply_action aAction, const QString& aText) { asked.emplace_back(aAction, aText); });
		panel.new_comment_editor()->setPlainText(QStringLiteral("Looks good"));
		expect(asked.size() == 2U && asked[0].first == bpr::core::conversation_reply_action::open && asked[1].first == bpr::core::conversation_reply_action::edit && asked[1].second == QStringLiteral("Looks good"),
			   "the first words open the draft and keep them");
		const auto key = std::string{ bpr::core::new_pull_request_comment };
		panel.present_new_comment(bpr::qt::thread_reply_presentation{ .Thread = key, .Body = QStringLiteral("Looks good"), .Publishable = true, .Notice = QStringLiteral("Saved locally.") });
		expect(panel.new_comment_send()->isEnabled() && panel.new_comment_status()->text() == QStringLiteral("Saved locally."), "the host's presentation enables Comment and says the draft is saved");
		panel.present_new_comment(bpr::qt::thread_reply_presentation{ .Thread = "issue-comment:other", .Body = QStringLiteral("a reply"), .Publishable = true });
		expect(panel.new_comment_editor()->toPlainText() == QStringLiteral("Looks good"), "another draft's presentation leaves this one's words alone");
		asked.clear();
		panel.new_comment_editor()->setPlainText(QStringLiteral("Looks good to me"));
		expect(!asked.empty() && asked.front().first == bpr::core::conversation_reply_action::open, "written in again after another draft, it is opened again");
		panel.present_new_comment(bpr::qt::thread_reply_presentation{ .Thread = key, .Body = QStringLiteral("Looks good to me"), .Publishable = true });
		asked.clear();
		panel.new_comment_send()->click();
		expect(asked.size() == 1U && asked.front().first == bpr::core::conversation_reply_action::send, "Comment asks to send, once");
		panel.present_new_comment(std::nullopt);
		expect(panel.new_comment_editor()->toPlainText().isEmpty() && !panel.new_comment_send()->isEnabled() && panel.new_comment_status()->text() == QStringLiteral("Comment posted."),
			   "posted, the composer starts again empty and says so");
		panel.set_new_comment_offered(false);
		QApplication::processEvents();
		expect(!panel.new_comment()->isVisible(), "taken away beside the code");
	}

	void test_later_threads_are_hidden_with_their_replies()
	{
		qt::github_conversation_panel panel;
		auto                          later      = root("later", "src/file.cpp");
		auto                          historical = root("historical", "src/file.cpp");
		historical.AnchorAvailability            = application::github_conversation_anchor_availability::outdated_revision;
		historical.Outdated                      = true;
		auto reply                               = later;
		reply.Id                                 = "later-reply";
		reply.ParentId                           = "later";
		panel.adopt({ later, reply, historical }, QStringLiteral("Three posts"));
		expect(panel.model()->index_for_id("later-reply").isValid() && panel.cards()->thread_count() == 2U, "without a selected file the review-wide projection retains every thread");
		panel.set_anchor_file(core::file_identity_of("src/file.cpp"));
		panel.set_current_endpoint_placement(false, false);
		const auto excludesLater = [&] { return !panel.model()->index_for_id("later").isValid() && !panel.model()->index_for_id("later-reply").isValid() && panel.cards()->thread_count() == 1U; };
		expect(excludesLater(), "both views hide the entire later thread and retain explicitly historical unplaced threads");
		expect(panel.current_head_thread_count(core::file_identity_of("src/file.cpp")) == 1U, "notice count uses the unfiltered retained index");
		panel.set_current_endpoint_placement(false, true);
		expect(!excludesLater(), "negative control: the current-head forest fails the older-pair exclusion predicate");
		panel.set_current_endpoint_placement(false, false);
		panel.set_anchor_file(std::nullopt);
		expect(panel.model()->index_for_id("later-reply").isValid() && panel.cards()->thread_count() == 2U, "leaving the file restores the review-wide forest without claiming either endpoint is current");
		panel.set_anchor_file(core::file_identity_of("src/file.cpp"));
		expect(excludesLater(), "returning to the older file restores its exclusion");
		panel.set_discuss(true);
		expect(panel.model()->index_for_id("later-reply").isValid() && panel.cards()->thread_count() == 2U, "Show them's Discuss route restores the complete forest");
	}

	auto test_invalid_projected_side_is_never_guessed_as_right() -> void
	{
		auto invalid     = root("invalid-side", "src/file.cpp");
		invalid.DiffSide = static_cast<application::github_conversation_diff_side>(
			255U);
		qt::github_conversation_panel panel;
		panel.adopt({ invalid }, QStringLiteral("one conversation"));
		panel.set_current_endpoint_placement(true, true);
		const auto index = panel.model()->index_for_id("invalid-side");
		expect(index.isValid()
				   && index.data(qt::github_conversation_model::anchor_availability_role)
						   .toInt()
					   == static_cast<int>(application::
											   github_conversation_anchor_availability::missing_side)
				   && index.data().toString().contains(
					   QStringLiteral("diff side is missing"))
				   && !index.data().toString().contains(
					   QStringLiteral("head/right side")),
			   "an invalid projected side is visibly unplaced instead of guessed as right");
		panel.set_anchor_file(core::file_identity_of("src/file.cpp"));
		panel.set_anchor_line(core::source_line_ref{
			.Side = core::diff_side::right,
			.Line = 11U,
		});
		expect(panel.model()->rowCount() == 0,
			   "an invalid projected side cannot match a right-side source selection");
	}

	void test_pr_wide_index_and_selected_detail()
	{
		qt::github_conversation_panel panel;
		panel.resize(1400, 900);
		panel.set_anchor_file(core::file_identity_of("absent.cpp"));
		panel.set_anchor_line(core::source_line_ref{ .Side = core::diff_side::right, .Line = 99U });
		panel.set_current_endpoint_placement(false, false);
		auto data = two_files();
		data.push_back(conversation{ .Id = "issue", .Kind = application::github_conversation_kind::issue_comment, .Body = "PR-wide comment" });
		data.push_back(conversation{ .Id = "review", .Kind = application::github_conversation_kind::review, .Body = "Review summary" });
		panel.adopt(data, QStringLiteral("Accepted conversations"));
		panel.set_discuss(true);
		panel.show();
		process_events();
		expect(shown(panel).size() == data.size() && panel.cards()->thread_count() == 4U,
			   "Discuss includes both files, PR comments and reviews despite unavailable comparison and absent code anchor");
		expect(panel.reveal_button() == nullptr, "focus-only reveal control is removed");
		panel.view()->setCurrentIndex(panel.model()->index_for_id("right-reply"));
		process_events();
		expect(panel.cards()->current_thread() == "right-root",
			   "exact post selection makes its owning thread current");
		panel.cards()->set_action_dispatch([](const qt::card_action, const std::string&) { });
		const auto openInCode = [&panel](const std::string& aThread) {
			auto* const menu    = panel.cards()->thread_menu(aThread);
			const auto  offered = menu != nullptr && menu->actions().size() > 3 && menu->actions()[3]->isEnabled();
			delete menu;
			return offered;
		};
		// [[BPR-1581]]. A thread on a file is offered Open in Review whether
		// or not its exact endpoint is current: without one it opens among
		// its file's unplaced threads. A PR-wide comment never is.
		expect(openInCode("right-root"), "a thread on a file offers Open in Review without its exact endpoint");
		panel.set_current_endpoint_placement(true, true);
		expect(openInCode("right-root"), "and with it");
		panel.set_current_endpoint_placement(false, false);
		expect(openInCode("right-root"), "losing exact endpoint facts keeps Open in Review");
		expect(!openInCode("issue"), "a PR-wide comment never offers Open in Review");
		// A thread's menu makes its thread current; read the reply again.
		panel.view()->setCurrentIndex(panel.model()->index_for_id("right-reply"));
		panel.scope_this_file_button()->setChecked(true);
		process_events();
		expect(panel.cards()->thread_count() == 1U && panel.discuss_summary()->text().contains(QStringLiteral("pathless")),
			   "explicit file scope excludes and explains pathless content");
		panel.findChild<QToolButton*>(QStringLiteral("conversationClearFilters"))->click();
		expect(panel.cards()->thread_count() == 4U && panel.anchor_file() == core::file_identity_of("absent.cpp"),
			   "clear filters restores all content without changing code anchor");
		panel.set_discuss(false);
		panel.set_discuss(true);
		expect(panel.model()->id_for_index(panel.view()->currentIndex()) == "right-reply", "Discuss round trip restores exact selected post");
		panel.clear(QStringLiteral("Loading replacement"));
		expect(panel.model()->rowCount() == 0 && panel.cards()->cards().empty() && panel.cards()->current_thread().empty(),
			   "authority clear removes every prior conversation identity");
	}

	/// [[BPR-1089]]. An Overview count's drill-down lists exactly its
	/// conversations: the whole pull request in scope, no other filter, the
	/// list kept across a refresh with the current thread, and cleared by the
	/// glyph or by Clear filters.
	void test_an_overview_count_lists_exactly_its_conversations()
	{
		qt::github_conversation_panel panel;
		panel.resize(1400, 900);
		auto data = two_files();
		data.push_back(conversation{ .Id = "issue", .Kind = application::github_conversation_kind::issue_comment, .Body = "PR-wide comment" });
		data.push_back(conversation{ .Id = "review", .Kind = application::github_conversation_kind::review, .Body = "Review summary" });
		panel.adopt(data, QStringLiteral("Accepted conversations"));
		panel.set_discuss(true);
		panel.show();
		process_events();
		auto cleared = 0;
		panel.set_listing_cleared([&] { ++cleared; });
		panel.scope_this_file_button()->setChecked(true);
		panel.filter_unresolved_button()->setChecked(true);
		const auto ids = [&panel] {
			auto result = std::set<std::string>{ };
			for (const auto& card : panel.cards()->cards()) {
				result.insert(card.Id);
			}
			return result;
		};
		panel.list_conversations({ "issue", "left-root" }, QStringLiteral("issue · open · src/left.cpp — 2 threads"), QStringLiteral("Listed from the Overview"));
		process_events();
		expect(ids() == std::set<std::string>{ "issue", "left-root" } && panel.listing().has_value() && panel.listing_caption()->isVisibleTo(&panel)
				   && panel.listing_caption()->text().startsWith(QStringLiteral("issue · open")),
			   "Discuss lists exactly the two counted conversations under the count's caption");
		expect(panel.scope_whole_pull_request_button()->isChecked() && !panel.filter_unresolved_button()->isChecked() && !panel.filter_unread_button()->isChecked(),
			   "the whole pull request is in scope and no other filter narrows the list");
		panel.view()->setCurrentIndex(panel.model()->index_for_id("left-root"));
		process_events();
		auto refreshed = data;
		refreshed.push_back(root("new-root", "src/new.cpp"));
		panel.adopt(refreshed, QStringLiteral("Accepted conversations"));
		process_events();
		expect(ids() == std::set<std::string>{ "issue", "left-root" } && panel.cards()->current_thread() == "left-root",
			   "a refresh keeps the list exact and the current thread");
		panel.list_conversations({ "right-root" }, QStringLiteral("question · open · src/right.cpp — 1 thread"), QStringLiteral("Listed from the Overview"));
		process_events();
		expect(ids() == std::set<std::string>{ "right-root" }, "listing again replaces the list");
		panel.clear_listing_button()->click();
		process_events();
		expect(!panel.listing() && ids().size() == 5U && !panel.listing_caption()->isVisibleTo(&panel) && cleared == 1, "the glyph shows every conversation again");
		panel.list_conversations({ "review" }, QStringLiteral("Not counted · Pull request — 1 thread"), QStringLiteral("Listed from the Overview"));
		panel.findChild<QToolButton*>(QStringLiteral("conversationClearFilters"))->click();
		process_events();
		expect(!panel.listing() && ids().size() == 5U && cleared == 2, "Clear filters clears the list too");
	}

	// [[BPR-1841]]. A resolve changes the thread's one row in place: no
	// reset, no other row, and the projection outlives a re-adopted read.
	void test_a_projected_resolution_changes_one_row_in_place()
	{
		qt::github_conversation_panel panel;
		panel.set_discuss(true);
		panel.adopt(two_files(), QStringLiteral("available"));
		auto changed = std::vector<std::string>{ };
		QObject::connect(panel.model(), &QAbstractItemModel::dataChanged, [&](const QModelIndex& aFirst, const QModelIndex& aLast) {
			for (auto row = aFirst.row(); row <= aLast.row(); ++row) {
				changed.push_back(panel.model()->id_for_index(aFirst.siblingAtRow(row)));
			}
		});
		const auto resolved = [&panel](const std::string_view aId) {
			return panel.model()->index_for_id(aId).data(qt::github_conversation_model::resolved_role).toBool();
		};
		const auto before = panel.model()->statistics();
		panel.present_thread_resolutions({ { "left-root", true }, { "right-root", false } });
		auto after = panel.model()->statistics();
		expect(resolved("left-root") && !resolved("right-root"), "the projected resolution is the row's");
		expect(after.ModelResets == before.ModelResets && after.RowsInserted == before.RowsInserted && after.RowsRemoved == before.RowsRemoved
				   && after.RowsChanged == before.RowsChanged + 1U && changed == std::vector<std::string>{ "left-root" },
			   "exactly the resolved thread's row changes, and nothing is reset");
		changed.clear();
		panel.present_thread_resolutions({ { "left-root", true }, { "right-root", false } });
		expect(changed.empty() && panel.model()->statistics().RowsChanged == after.RowsChanged, "the same projection changes nothing");
		panel.adopt(two_files(), QStringLiteral("refreshed"));
		expect(resolved("left-root"), "a read that has not caught up keeps showing the projection");
		after = panel.model()->statistics();
		panel.present_thread_resolutions({ { "left-root", false }, { "right-root", false } });
		expect(!resolved("left-root") && panel.model()->statistics().RowsChanged == after.RowsChanged + 1U && panel.model()->statistics().ModelResets == before.ModelResets,
			   "a reopen changes the one row back");
	}

	void test_contextual_scope_survives_clear_and_refresh()
	{
		qt::github_conversation_panel panel;
		panel.set_anchor_file(core::file_identity_of("src/left.cpp"));
		panel.adopt(two_files(), QStringLiteral("Accepted"));
		expect(panel.cards()->scope() == qt::cards_scope::this_file && panel.cards()->thread_count() == 1U,
			   "Read begins with contextual cards");
		panel.clear(QStringLiteral("Refreshing"));
		panel.adopt(two_files(), QStringLiteral("Accepted replacement observation"));
		expect(panel.cards()->scope() == qt::cards_scope::this_file && panel.cards()->thread_count() == 1U,
			   "refresh gap does not expose whole-PR cards in contextual Read");
		panel.set_discuss(true);
		expect(panel.cards()->thread_count() == 2U, "entering Discuss establishes PR-wide scope");
		panel.set_discuss(false);
		expect(panel.cards()->thread_count() == 1U, "returning to Read restores contextual scope");
		panel.set_discuss(true);
		expect(panel.cards()->thread_count() == 2U, "returning to Discuss preserves independent PR-wide scope");
	}

	// [[BPR-0972]]. Choosing a file re-filters the retained forest by the
	// file's own conversations: the panel and its cards visit that file's
	// nodes, not the whole review, and hand the cards no new forest.
	void test_choosing_a_file_visits_only_its_conversations()
	{
		for (const auto threads : { 32U, 4096U }) {
			auto conversations = std::vector<conversation>{ };
			for (unsigned thread = 0; thread < threads; ++thread) {
				const auto id = "t" + std::to_string(thread);
				conversations.push_back(root(id, "src/file" + std::to_string(thread % (threads / 4U)) + ".cpp"));
				conversations.push_back(reply(id + "-reply", id));
			}
			qt::github_conversation_panel panel;
			panel.adopt(conversations, QStringLiteral("available"));
			panel.set_anchor_file(core::file_identity_of("src/file0.cpp"));
			const auto nodes   = panel.projection_nodes_visited();
			const auto cards   = panel.cards()->layout_nodes_visited();
			const auto layouts = panel.cards()->layouts();
			panel.set_anchor_file(core::file_identity_of("src/file1.cpp"));
			const auto panelVisits = panel.projection_nodes_visited() - nodes;
			const auto cardVisits  = panel.cards()->layout_nodes_visited() - cards;
			std::cout << "conversation-select threads=" << threads << " panel_nodes_visited=" << panelVisits
					  << " card_nodes_visited=" << cardVisits << " layouts=" << panel.cards()->layouts() - layouts << '\n';
			expect(panelVisits == 8U && cardVisits == 8U && panel.cards()->layouts() == layouts + 1U,
				   "choosing a file visits its four threads and their replies once each");
			const auto kept = shown(panel);
			expect(kept.size() == 8U && contains(kept, "t1") && contains(kept, "t1-reply") && !contains(kept, "t0"),
				   "the chosen file's conversations, and only those, are shown");
		}
	}

	/// \brief Repeated paths share exact identity without retaining an old list's mapping.
	void test_repeated_paths_preserve_exact_file_scope_on_refresh()
	{
		auto conversations = std::vector{
			root("first", "src/file.cpp"), reply("first-post", "first"),
			root("second", "src/file.cpp"), reply("second-post", "second"),
			root("distinct", "Src/file.cpp"), reply("distinct-post", "distinct"),
			root("pathless", "")
		};
		qt::github_conversation_panel panel;
		panel.adopt(conversations, QStringLiteral("available"));
		panel.set_anchor_file(core::file_identity_of("src/file.cpp"));
		auto selected = shown(panel);
		expect(selected.size() == 4U && contains(selected, "first-post") && contains(selected, "second-post")
				   && !contains(selected, "distinct") && !contains(selected, "pathless") && panel.cards()->thread_count() == 2U,
			   "same paths share file scope while case-distinct and empty paths remain separate");
		conversations[0].Path = "src/replaced.cpp";
		panel.adopt(conversations, QStringLiteral("refreshed"));
		selected = shown(panel);
		expect(selected.size() == 2U && contains(selected, "second-post") && !contains(selected, "first")
				   && panel.cards()->thread_count() == 1U,
			   "a new list does not reuse the old path mapping");
		panel.set_anchor_file(core::file_identity_of("src/replaced.cpp"));
		selected = shown(panel);
		expect(selected.size() == 2U && contains(selected, "first-post") && !contains(selected, "second")
				   && panel.cards()->thread_count() == 1U,
			   "the replacement path scopes both the model and cards exactly");
	}

	/// [[BPR-1739]]. A native line thread the core places outside GitHub's
	/// diff says in its support note that GitHub accepted it on this server;
	/// any other native thread has no such note.
	void test_a_thread_accepted_outside_the_diff_says_so()
	{
		qt::github_conversation_panel panel;
		panel.resize(1000, 700);
		const auto thread = root("native-thread", "src/file.cpp");
		const auto post   = reply("native-comment", "native-thread");
		const auto answer = reply("native-reply", "native-comment");
		panel.adopt({ thread, post, answer }, QStringLiteral("available"));
		panel.set_anchor_file(core::file_identity_of("src/file.cpp"));
		panel.set_discuss(true);
		panel.show();
		process_events();
		panel.cards()->open_thread("native-thread");
		process_events();
		const auto note = [&panel]() -> QString {
			auto* const card  = panel.cards()->open_card();
			auto* const label = card != nullptr ? card->findChild<QLabel*>(QStringLiteral("threadSupportNote")) : nullptr;
			return label != nullptr && label->isVisible() ? label->text() : QString{ };
		};
		expect(panel.cards()->open_card() != nullptr && note().isEmpty(), "a native thread inside the diff has no support note");
		const auto card    = QPointer<QWidget>{ panel.cards()->open_card() };
		const auto readers = card->findChildren<QTextEdit*>(QStringLiteral("threadPostBody"));
		expect(readers.size() == 2, "the native thread has a root and reply reader");
		const auto  reader   = QPointer<QTextEdit>{ readers.back() };
		auto* const viewport = reader->viewport();
		auto        context  = QContextMenuEvent{ QContextMenuEvent::Mouse, QPoint{ 5, 5 }, viewport->mapToGlobal(QPoint{ 5, 5 }) };
		QApplication::sendEvent(viewport, &context);
		process_events();
		const auto menu = QPointer<QMenu>{ reader->findChild<QMenu*>(QStringLiteral("markdownReaderContextMenu")) };
		expect(menu && menu->isVisible(), "the reply's context menu is open before the diff observation");
		const auto cursor       = reader->textCursor();
		const auto expectReader = [&] {
			QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
			expect(card && card == panel.cards()->open_card() && reader && menu && menu->isVisible()
					   && reader->textCursor().position() == cursor.position() && reader->textCursor().anchor() == cursor.anchor(),
				   "a diff observation preserves the active reply reader and context menu");
		};
		panel.cards()->present_accepted_outside_diff({ "native-thread" });
		process_events();
		expectReader();
		expect(note() == QStringLiteral("GitHub accepted a comment outside the diff on this server."), "one the core places outside the diff says GitHub accepted it there");
		if (const auto path = qEnvironmentVariable("BPR_QT_RENDER_PATH"); !path.isEmpty()) {
			expect(panel.grab().save(path + QStringLiteral("-accepted-outside-diff.png")), "the accepted thread's support note rendered for inspection");
		}
		panel.cards()->present_accepted_outside_diff({ });
		process_events();
		expectReader();
		expect(note().isEmpty(), "and the note goes once the core no longer places it outside");
		menu->hide();
	}

	void test_compatibility_anchor_refresh()
	{
		qt::github_conversation_panel panel;
		panel.resize(1000, 700);
		auto thread           = root("file-thread", "src/file.cpp");
		thread.RemoteSubject  = application::github_conversation_remote_subject::file;
		thread.SemanticAnchor = core::source_line_ref{ .Side = core::diff_side::right, .Line = 11U };
		auto post             = reply("file-comment", "file-thread");
		post.RemoteSubject    = thread.RemoteSubject;
		post.SemanticAnchor   = thread.SemanticAnchor;
		post.Body             = "Canonical permalink and raw prose";
		post.ReviewerProse    = "Only the reviewer prose";
		panel.adopt({ thread, post }, QStringLiteral("available"));
		panel.set_current_endpoint_placement(false, false);
		panel.set_anchor_file(core::file_identity_of("src/file.cpp"));
		panel.set_anchor_line(thread.SemanticAnchor);
		panel.show();
		process_events();
		const auto index = panel.model()->index_for_id("file-comment");
		expect(index.isValid(), "a retained compatibility anchor does not borrow native-current placement");
		panel.view()->setCurrentIndex(index);
		process_events();
		expect(index.data(qt::github_conversation_model::body_role).toString() == QStringLiteral("Only the reviewer prose"), "normal comment reader projects prose without representation syntax");
		expect(panel.cards()->current_thread() == "file-thread", "the compatibility reply makes its thread current");
		panel.cards()->open_thread("file-thread");
		process_events();
		const auto supportShown = [&panel] {
			auto* const card = panel.cards()->open_card();
			auto* const note = card != nullptr ? card->findChild<QLabel*>(QStringLiteral("threadSupportNote")) : nullptr;
			return note != nullptr && note->isVisible() && note->text().contains(QStringLiteral("file review comment"));
		};
		expect(supportShown(), "the open thread states the honest server representation");
		if (const auto path = qEnvironmentVariable("BPR_QT_RENDER_PATH"); !path.isEmpty()) {
			expect(panel.grab().save(path + QStringLiteral("-semantic-support.png")), "semantic support detail rendered for inspection");
		}
		const auto before = panel.model()->statistics();
		panel.adopt({ thread, post }, QStringLiteral("available"));
		expect(panel.model()->statistics().ModelResets == before.ModelResets, "identical compatibility refresh has no model reset");
		auto other = *thread.SemanticAnchor;
		other.Line = 12U;
		panel.set_anchor_line(other);
		expect(panel.model()->rowCount() == 0, "another source line does not acquire the fallback thread");
		panel.set_anchor_line(std::nullopt);
		thread.SemanticAnchor.reset();
		thread.Line.reset();
		thread.DiffSide.reset();
		thread.AnchorAvailability = application::github_conversation_anchor_availability::file_level;
		post.SemanticAnchor.reset();
		post.ReviewerProse.reset();
		panel.adopt({ thread, post }, QStringLiteral("available"));
		expect(!panel.model()->semantic_anchor(panel.model()->index_for_id("file-thread")), "external removal clears semantic placement without changing identity");
		panel.cards()->open_thread("file-thread");
		process_events();
		expect(!supportShown(), "an external edit withdraws stale support information");
		panel.close();
	}

	/// \brief A palette in the dark scheme's roles, for the theme checks.
	[[nodiscard]] auto dark_palette() -> QPalette
	{
		auto palette = QPalette{ QColor{ 0x16, 0x1B, 0x22 } };
		palette.setColor(QPalette::Base, QColor{ 0x0D, 0x11, 0x17 });
		palette.setColor(QPalette::Text, QColor{ 0xE6, 0xED, 0xF3 });
		palette.setColor(QPalette::WindowText, QColor{ 0xE6, 0xED, 0xF3 });
		palette.setColor(QPalette::ButtonText, QColor{ 0xE6, 0xED, 0xF3 });
		palette.setColor(QPalette::PlaceholderText, QColor{ 0x7D, 0x85, 0x90 });
		palette.setColor(QPalette::Highlight, QColor{ 0x38, 0x8B, 0xFD });
		return palette;
	}

	/// \brief Where a band control sits, in the band's coordinates.
	[[nodiscard]] auto in_band(const QWidget& aBand, const QWidget& aControl) -> QRect
	{
		return QRect{ aControl.mapTo(&aBand, QPoint{ 0, 0 }), aControl.size() };
	}

	/// \brief [[BPR-1337]], RFC-BPR-0146 ([[BPR-2577]]). Discuss's top is one
	/// band: the quick filters in the profile's order, Filters, a pill for
	/// each other filter that is on, Clear filters while anything is chosen,
	/// and the counts at the right end; every chip names whether it is on.
	void test_discuss_top_is_one_named_band()
	{
		auto panel = qt::github_conversation_panel{ };
		panel.resize(1400, 900);
		auto data = two_files();
		data.push_back(conversation{ .Id = "issue", .Kind = application::github_conversation_kind::issue_comment, .Body = "PR-wide comment" });
		data.push_back(conversation{ .Id = "review", .Kind = application::github_conversation_kind::review, .Body = "Review summary" });
		panel.set_availability_ordinary(true);
		panel.adopt(data, QStringLiteral("2 review threads available."));
		panel.set_discuss(true);
		panel.show();
		process_events();
		auto* const band       = panel.discuss_controls();
		auto* const whole      = panel.scope_whole_pull_request_button();
		auto* const file       = panel.scope_this_file_button();
		auto* const choice     = panel.findChild<QComboBox*>(QStringLiteral("conversationFileScope"));
		auto* const unread     = panel.filter_unread_button();
		auto* const unresolved = panel.filter_unresolved_button();
		auto* const bots       = panel.fold_bots_button();
		auto* const replies    = panel.filter_replies_button();
		auto* const mine       = panel.filter_mine_button();
		auto* const filters    = panel.filters_button();
		auto* const clear      = panel.clear_filters_button();
		auto* const summary    = panel.discuss_summary();
		expect(choice != nullptr && clear != nullptr && filters != nullptr, "the band holds the file choice, Filters and Clear filters");

		// A fresh profile's quick filters: Only new, Replies to you, Threads
		// you're in and Hide resolved, then Filters. Nothing is chosen, so
		// there is no pill and no Clear filters.
		expect(panel.quick_filters() == core::default_discuss_quick_filters(), "a fresh profile's quick filters");
		expect(unread->isVisibleTo(&panel) && replies->isVisibleTo(&panel) && mine->isVisibleTo(&panel) && unresolved->isVisibleTo(&panel) && filters->isVisibleTo(&panel)
				   && !bots->isVisibleTo(&panel) && !file->isVisibleTo(&panel) && !clear->isVisibleTo(&panel) && !whole->isVisibleTo(&panel),
			   "the quick filters and Filters show; Hide bots and Only this file are in the menu; Clear waits for a choice");
		const auto row = in_band(*band, *unread).center().y();
		for (auto* const control : std::vector<QWidget*>{ unread, replies, mine, unresolved, filters, summary }) {
			expect(std::abs(in_band(*band, *control).center().y() - row) <= 1, "the band is one row");
		}
		expect(in_band(*band, *unread).right() < in_band(*band, *replies).left() && in_band(*band, *replies).right() < in_band(*band, *mine).left()
				   && in_band(*band, *mine).right() < in_band(*band, *unresolved).left() && in_band(*band, *unresolved).right() < in_band(*band, *filters).left()
				   && in_band(*band, *filters).right() < in_band(*band, *summary).left(),
			   "the quick filters in the profile's order, Filters, then the counts");
		expect(band->width() == panel.width() && in_band(*band, *unread).left() == 14 && in_band(*band, *summary).right() + 1 <= band->width() - 14
				   && in_band(*band, *unread).top() == 9,
			   "the band's chips keep the page's frame: 14 beside them, 9 over them");
		expect(band->height() <= 50 && unread->height() == 30 && filters->height() == 30, "one 30-pixel row of chips in a band under 50 pixels");
		expect(summary->text() == QStringLiteral("4 threads, 2 unresolved, 0 new"), "the counts say the whole sentence");

		// AC07: every chip has a tooltip and an accessible name that say
		// whether it is on.
		const auto says = [](QWidget* const aChip, const QString& aName, const bool aOn) {
			const auto state = aOn ? QStringLiteral("on") : QStringLiteral("off");
			return aChip->accessibleName() == QStringLiteral("%1, %2").arg(aName, state) && aChip->toolTip().endsWith(QStringLiteral(": ") + state);
		};
		expect(says(unread, QStringLiteral("Only new"), false) && says(replies, QStringLiteral("Replies to you"), false) && says(mine, QStringLiteral("Threads you're in"), false)
				   && says(unresolved, QStringLiteral("Hide resolved"), false) && says(bots, QStringLiteral("Hide bots"), false) && says(file, QStringLiteral("Only this file"), false),
			   "each chip's name and tooltip say it is off");
		unresolved->click();
		process_events();
		expect(says(unresolved, QStringLiteral("Hide resolved"), true) && clear->isVisibleTo(&panel) && in_band(*band, *clear).left() > in_band(*band, *filters).right()
				   && !clear->accessibleName().isEmpty() && !clear->toolTip().isEmpty(),
			   "on, Hide resolved says so, and Clear filters follows Filters");
		expect(filters->accessibleName() == QStringLiteral("Filters, none other on") && !filters->toolTip().isEmpty(), "Filters names how many more are on");

		// The ordinary availability line is said by the counts.
		expect(!panel.availability_label()->isVisibleTo(&panel) && summary->toolTip().contains(QStringLiteral("2 review threads available.")),
			   "in Discuss an ordinary availability line moves into the counts' tooltip");

		// A filter that is on and not quick is a pill whose × turns it off.
		bots->click();
		process_events();
		auto* const botsPill = panel.filter_pill(core::discuss_filter::hide_bots);
		expect(botsPill->isVisibleTo(&panel) && !bots->isVisibleTo(&panel) && in_band(*band, *botsPill).left() > in_band(*band, *filters).right()
				   && in_band(*band, *botsPill).right() < in_band(*band, *clear).left() && filters->accessibleName() == QStringLiteral("Filters, 1 more filter is on")
				   && panel.bar_plan().Pills == std::vector{ core::discuss_filter::hide_bots },
			   "Hide bots on shows its pill after Filters, which counts it");
		expect(botsPill->accessibleName() == QStringLiteral("Hide bots, on") && panel.filter_pill_off(core::discuss_filter::hide_bots)->accessibleName() == QStringLiteral("Turn off Hide bots"),
			   "the pill and its × are named");
		panel.filter_pill_off(core::discuss_filter::hide_bots)->click();
		process_events();
		expect(!bots->isChecked() && !botsPill->isVisibleTo(&panel), "its × turns Hide bots off and the pill goes");

		// Only this file, on and not quick: a pill naming the file.
		file->click();
		process_events();
		auto* const filePill = panel.filter_pill(core::discuss_filter::file);
		expect(file->isChecked() && filePill->isVisibleTo(&panel) && filePill->findChild<QLabel*>()->text().startsWith(QStringLiteral("File: ")),
			   "Only this file on shows a pill with the file's name");
		panel.filter_pill_off(core::discuss_filter::file)->click();
		process_events();
		expect(whole->isChecked() && !file->isChecked() && !filePill->isVisibleTo(&panel), "its × is the whole pull request again");

		// Ticked as quick, Only this file stands on the bar with its chooser.
		auto quick = core::pin_quick_filter(panel.quick_filters(), core::discuss_filter::file, true);
		panel.set_quick_filters(quick);
		process_events();
		expect(file->isVisibleTo(&panel) && in_band(*band, *file).left() > in_band(*band, *unresolved).right() && in_band(*band, *file).right() < in_band(*band, *filters).left(),
			   "a quick filter stands where the profile's order puts it");
		file->click();
		process_events();
		expect(choice->isVisibleTo(&panel) && !filePill->isVisibleTo(&panel), "quick and on, its chooser shows and there is no pill");
		file->click();
		process_events();

		// The keyboard walks the band in reading order, then the notes.
		panel.activateWindow();
		unread->setFocus(Qt::TabFocusReason);
		process_events();
		const auto press = [](const Qt::Key aKey) {
			QKeyEvent key{ QEvent::KeyPress, aKey, Qt::NoModifier };
			QApplication::sendEvent(QApplication::focusWidget(), &key);
			process_events();
		};
		const auto walk = [&](const std::vector<QWidget*>& aOrder) {
			for (auto* const next : aOrder) {
				press(Qt::Key_Tab);
				expect(QApplication::focusWidget() == next, "Tab walks the quick filters, Filters, the pills and Clear in reading order, then the notes");
			}
		};
		walk({ replies, mine, unresolved, file, filters, clear, panel.cards() });
		// With no quick filter the bar is Filters and the pills.
		panel.set_quick_filters(core::discuss_quick_filters{ });
		process_events();
		expect(!unread->isVisibleTo(&panel) && !replies->isVisibleTo(&panel) && !mine->isVisibleTo(&panel) && !unresolved->isVisibleTo(&panel) && filters->isVisibleTo(&panel)
				   && panel.filter_pill(core::discuss_filter::hide_resolved)->isVisibleTo(&panel),
			   "with no quick filter, Filters and a pill for Hide resolved");
		// A drill-down's pill sits after the filters' pills, and before Clear.
		panel.list_conversations({ "issue", "left-root" }, QStringLiteral("issue · open · src/left.cpp — 2 threads"), QStringLiteral("Listed from the Overview"));
		process_events();
		auto* const pill = panel.findChild<QWidget*>(QStringLiteral("conversationListingRow"));
		expect(pill->isVisibleTo(&panel) && in_band(*band, *pill).left() > in_band(*band, *filters).right() && in_band(*band, *pill).right() < in_band(*band, *summary).left()
				   && pill->isAncestorOf(panel.listing_caption()) && pill->isAncestorOf(panel.clear_listing_button()),
			   "the drill-down is a pill after Filters, holding its caption and its ×");
		panel.clear_listing_button()->click();
		process_events();
		panel.set_quick_filters(core::default_discuss_quick_filters());
		process_events();

		// Beside the code nothing of the band shows, and the filters are the
		// drawer's two icons again.
		panel.set_discuss(false);
		process_events();
		expect(!band->isVisibleTo(&panel) && panel.read_tools()->isAncestorOf(unread) && unread->autoRaise() && !unread->icon().isNull(),
			   "beside the code the filters are the drawer's icons");
		panel.set_discuss(true);
		process_events();
		expect(band->isAncestorOf(unread) && unread->isVisibleTo(&panel) && in_band(*band, *unread).right() < in_band(*band, *replies).left(), "back in Discuss, the chips are the bar's again");
		panel.close();
	}

	/// \brief RFC-BPR-0146 ([[BPR-2577]]). The Filters menu: every filter,
	/// grouped; choosing keeps it open; a pin ticks a quick filter; it ends
	/// with Clear filters and Edit Quick Filters….
	void test_filters_menu_chooses_and_pins()
	{
		auto panel = qt::github_conversation_panel{ };
		panel.resize(1400, 900);
		panel.adopt(two_files(), QStringLiteral("2 review threads available."));
		panel.set_discuss(true);
		panel.show();
		process_events();
		auto asked  = std::vector<core::discuss_quick_filters>{ };
		auto edited = 0;
		panel.set_quick_filters_dispatch([&asked](const core::discuss_quick_filters& aQuick) { asked.push_back(aQuick); });
		panel.set_edit_quick_filters([&edited] { ++edited; });
		auto told = std::vector<core::view_filter_choice>{ };
		panel.set_filter_choice_dispatch([&told](core::filter_view, const core::view_filter_choice aChoice) { told.push_back(aChoice); });
		panel.filters_button()->click();
		process_events();
		auto* const menu = panel.filters_menu();
		expect(menu != nullptr && menu->isVisible(), "Filters opens its menu");
		const auto  action = [menu](const QString& aName) { return menu->findChild<QAction*>(aName); };
		auto* const bots   = action(QStringLiteral("conversationFiltersMenu_hide-bots"));
		auto* const newer  = action(QStringLiteral("conversationFiltersMenu_only-new"));
		expect(bots != nullptr && newer != nullptr && action(QStringLiteral("conversationEditQuickFilters")) != nullptr && action(QStringLiteral("conversationFiltersMenuClear")) != nullptr,
			   "the menu holds each filter, Clear filters and Edit Quick Filters…");
		auto sections = QStringList{ };
		for (auto* const one : menu->actions()) {
			if (one->isSeparator() && !one->text().isEmpty()) {
				sections << one->text();
			}
		}
		expect(sections == QStringList{ QStringLiteral("Waiting on me"), QStringLiteral("Leave out") }, "grouped as Waiting on me and Leave out, then Label, Show and File");
		// Choosing keeps the menu open.
		const auto release = [menu](QAction* const aAction, const QPoint aAt) {
			QMouseEvent up{ QEvent::MouseButtonRelease, QPointF{ aAt }, menu->mapToGlobal(QPointF{ aAt }), Qt::LeftButton, Qt::NoButton, Qt::NoModifier };
			QApplication::sendEvent(menu, &up);
			static_cast<void>(aAction);
			process_events();
		};
		release(bots, menu->actionGeometry(bots).center());
		expect(menu->isVisible() && panel.fold_bots_button()->isChecked() && bots->isChecked() && !told.empty() && told.back().HideBots,
			   "choosing Hide bots turns it on, is remembered, and keeps the menu open");
		expect(panel.filter_pill(core::discuss_filter::hide_bots)->isVisibleTo(&panel), "and shows its pill");
		// The pin at the row's end ticks the filter as quick.
		const auto pinAt = panel.filters_menu_pin(core::discuss_filter::hide_bots);
		expect(!pinAt.isEmpty() && pinAt.left() > menu->actionGeometry(bots).right(), "the pin sits past the row's words and count");
		release(bots, pinAt.center());
		expect(menu->isVisible() && !asked.empty() && core::is_quick(asked.back(), core::discuss_filter::hide_bots) && core::is_quick(panel.quick_filters(), core::discuss_filter::hide_bots),
			   "its pin makes Hide bots quick, asked of the profile and shown at once");
		expect(panel.fold_bots_button()->isVisibleTo(&panel) && !panel.filter_pill(core::discuss_filter::hide_bots)->isVisibleTo(&panel), "quick, Hide bots is a chip, not a pill");
		release(newer, panel.filters_menu_pin(core::discuss_filter::only_new).center());
		expect(!core::is_quick(panel.quick_filters(), core::discuss_filter::only_new) && !panel.filter_unread_button()->isVisibleTo(&panel),
			   "the pin on a quick filter takes it off the bar");
		action(QStringLiteral("conversationEditQuickFilters"))->trigger();
		process_events();
		expect(edited == 1, "Edit Quick Filters… asks for Settings at the list");
		menu->close();
		process_events();
		panel.close();
	}

	/// \brief Replies to you, Discuss's chip: it lists the conversations
	/// holding a reply to me that still waits (unread, not answered by me, not
	/// resolved; outdated or not), counts them as the Overview does, keeps the
	/// keyboard among them, and follows a read, an answer and a resolve.
	void test_replies_to_you_lists_what_waits()
	{
		auto panel = qt::github_conversation_panel{ };
		panel.resize(1400, 900);
		const auto thread = [](std::string aId, std::string aPath, const std::uint32_t aLine) {
			auto node = root(std::move(aId), std::move(aPath));
			node.Line = aLine;
			return node;
		};
		const auto post = [](std::string aId, std::string aParent, std::string aAuthor, std::string aBody = "a reply") {
			auto node        = reply(std::move(aId), std::move(aParent));
			node.AuthorLogin = std::move(aAuthor);
			node.Body        = std::move(aBody);
			return node;
		};
		auto resolved     = thread("resolved", "src/b.cpp", 5U);
		resolved.Resolved = true;
		auto outdated     = thread("outdated", "src/c.cpp", 9U);
		outdated.Outdated = true;
		const auto data   = std::vector<conversation>{
			thread("waiting", "src/a.cpp", 3U),
			post("w1", "waiting", "mona"),
			post("w2", "waiting", "octo"),
			thread("answered", "src/a.cpp", 8U),
			post("a1", "answered", "mona"),
			post("a2", "answered", "octo"),
			post("a3", "answered", "Mona"),
			resolved,
			post("r1", "resolved", "mona"),
			post("r2", "resolved", "octo"),
			thread("read", "src/b.cpp", 12U),
			post("d1", "read", "mona"),
			post("d2", "read", "octo"),
			outdated,
			post("o1", "outdated", "mona"),
			post("o2", "outdated", "hubot"),
			post("o3", "outdated", "octo"),
			thread("stranger", "src/c.cpp", 20U),
			post("s1", "stranger", "octo"),
			post("s2", "stranger", "hubot"),
			thread("mentioned", "src/d.cpp", 4U),
			post("m1", "mentioned", "octo", "@mona can you look?"),
			conversation{ .Id = "asked", .Kind = application::github_conversation_kind::issue_comment, .AuthorLogin = "octo", .Body = "@mona thoughts?" },
			conversation{ .Id = "chatter", .Kind = application::github_conversation_kind::issue_comment, .AuthorLogin = "octo", .Body = "Rebased." },
		};
		auto* const cards = panel.cards();
		cards->set_viewer_login(QStringLiteral("mona"));
		panel.adopt(data, QStringLiteral("7 review threads available."));
		panel.set_discuss(true);
		panel.show();
		process_events();
		// Each count the observer was told, once, from the first that waits.
		auto told = std::vector<std::size_t>{ };
		panel.set_replies_to_me_observer([&] {
			const auto replies = cards->replies_to_me().Replies;
			if (told.empty() ? replies != 0U : told.back() != replies) {
				told.push_back(replies);
			}
		});
		auto remembered = 0;
		auto changed    = 0;
		auto last       = core::view_filter_choice{ };
		panel.set_filter_choice_dispatch([&](core::filter_view, const core::view_filter_choice aChoice) {
			++remembered;
			last = aChoice;
		});
		panel.set_discuss_filters_changed([&] { ++changed; });
		auto* const chip = panel.filter_replies_button();
		const auto  ids  = [cards] {
			auto result = std::set<std::string>{ };
			for (const auto& card : cards->cards()) {
				result.insert(card.Id);
			}
			return result;
		};
		using waiting = core::replies_to_me_tally;

		// Before the ledger says what is unread, nothing waits.
		expect(cards->replies_to_me() == waiting{ } && chip->isVisibleTo(&panel) && chip->isCheckable() && !chip->isChecked() && chip->text() == QStringLiteral("Replies to you")
				   && chip->toolButtonStyle() == Qt::ToolButtonTextBesideIcon && chip->toolTip() == QStringLiteral("Only unresolved threads with a new reply to you that you have not answered: off")
				   && chip->accessibleDescription().startsWith(QStringLiteral("No new reply to you is waiting.")),
			   "Replies to you is a chip in Discuss's band, off, and nothing waits until the read state is known");
		cards->set_read_state({
			{ .Thread = "waiting", .UnreadPosts = { "w2" } },
			{ .Thread = "answered", .UnreadPosts = { "a2" } },
			{ .Thread = "resolved", .UnreadPosts = { "r2" } },
			{ .Thread = "outdated", .UnreadPosts = { "o2", "o3" } },
			{ .Thread = "stranger", .UnreadPosts = { "s1", "s2" } },
			{ .Thread = "mentioned", .UnreadPosts = { "m1" } },
			{ .Thread = "asked", .UnreadPosts = { "asked" } },
			{ .Thread = "chatter", .UnreadPosts = { "chatter" } },
		});
		process_events();
		expect(cards->replies_to_me() == waiting{ .Replies = 5U, .Conversations = 4U, .From = { "octo", "hubot" } },
			   "an unread reply after my last post waits, in an outdated thread too, and so does an unread mention; an answered, a resolved, a read and a stranger's thread hold none");
		expect(cards->replies_to_me_in("waiting") == 1U && cards->replies_to_me_in("outdated") == 2U && cards->replies_to_me_in("mentioned") == 1U && cards->replies_to_me_in("asked") == 1U
				   && cards->replies_to_me_in("answered") == 0U && cards->replies_to_me_in("resolved") == 0U && cards->replies_to_me_in("read") == 0U
				   && cards->replies_to_me_in("stranger") == 0U && cards->replies_to_me_in("chatter") == 0U,
			   "each conversation's waiting replies are counted on its own");
		expect(cards->replies_to_me_in_navigation_order() == std::vector<std::string>{ "waiting", "outdated", "mentioned", "asked" },
			   "next new walks them as it walks what is new: threads in file order, then what is not on a file");
		expect(chip->accessibleDescription() == QStringLiteral("5 new replies to you are waiting in 4 threads. Shows only those threads") && told == std::vector<std::size_t>{ 5U },
			   "the chip says how many wait, and whoever shows the count is told");
		const auto everything = ids();
		expect(everything.contains("stranger") && everything.contains("chatter") && everything.contains("answered"), "off, Discuss lists every conversation");

		// On: exactly the conversations that hold one.
		chip->click();
		process_events();
		expect(chip->isChecked() && cards->filters().RepliesToMe && ids() == std::set<std::string>{ "waiting", "outdated", "mentioned", "asked" }
				   && chip->toolTip().endsWith(QStringLiteral(": on")) && panel.discuss_view().RepliesToMe && changed == 1 && remembered == 1 && last.RepliesToMe,
			   "on, Discuss lists exactly the conversations holding a reply that waits; [[BPR-2494]] the press is told, to be remembered");
		expect(panel.discuss_summary()->text() == QStringLiteral("4 threads, 3 unresolved, 4 new"), "the band counts what is listed");
		{
			// Only new and Hide resolved cannot hide one of them.
			panel.filter_unread_button()->setChecked(true);
			panel.filter_unresolved_button()->setChecked(true);
			process_events();
			expect(ids() == std::set<std::string>{ "waiting", "outdated", "mentioned", "asked" }, "with Only new and Hide resolved on the same four are listed");
			panel.filter_unread_button()->setChecked(false);
			panel.filter_unresolved_button()->setChecked(false);
			process_events();
		}

		// The keyboard moves among what is listed, and no further. RFC-BPR-0146
		// (owner amendment, 2026-12-09): Cards starts with every thread open
		// and Down walks posts, as Tree does; closed, a thread is one line.
		panel.activateWindow();
		cards->expand_all(false);
		process_events();
		cards->setFocus(Qt::OtherFocusReason);
		auto visited = std::set<std::string>{ };
		// Tree's cursor stops at either end, and so does Cards'.
		for (const auto direction : { Qt::Key_Down, Qt::Key_Up }) {
			for (auto step = 0; step < 6; ++step) {
				QKeyEvent press{ QEvent::KeyPress, direction, Qt::NoModifier };
				QApplication::sendEvent(cards, &press);
				process_events();
				visited.insert(cards->current_thread());
			}
		}
		expect(visited == std::set<std::string>{ "waiting", "outdated", "mentioned", "asked" }, "Down and Up walk the four and no others");

		// Read, answered, resolved: each leaves the list and the count.
		cards->set_thread_read_state("waiting", { });
		process_events();
		expect(cards->replies_to_me().Replies == 4U && ids() == std::set<std::string>{ "outdated", "mentioned", "asked" }, "a thread I read leaves the list and the count");
		cards->set_thread_read_state("outdated", { "o3" });
		process_events();
		expect(cards->replies_to_me().Replies == 3U && cards->replies_to_me_in("outdated") == 1U && ids().contains("outdated"), "one of two replies read: the other still waits");
		auto answered = data;
		answered.insert(std::ranges::find(answered, std::string{ "stranger" }, &conversation::Id), post("o4", "outdated", "mona", "Done."));
		panel.adopt(answered, QStringLiteral("7 review threads available."));
		process_events();
		expect(cards->replies_to_me().Replies == 2U && ids() == std::set<std::string>{ "mentioned", "asked" }, "a thread I answered leaves, though its reply is still unread");
		cards->present_thread_resolutions({ { "mentioned", qt::thread_resolution_presentation{ .Resolved = true } } });
		process_events();
		expect(cards->replies_to_me() == waiting{ .Replies = 1U, .Conversations = 1U, .From = { "octo" } } && ids() == std::set<std::string>{ "asked" }, "a thread I resolved leaves at once, before any read agrees");
		expect(chip->accessibleDescription() == QStringLiteral("1 new reply to you is waiting. Shows only its thread"), "the chip counts down with them");

		// The open thread stays while it is read; then nothing waits.
		cards->open_thread("asked");
		cards->set_thread_read_state("asked", { });
		process_events();
		expect(cards->replies_to_me() == waiting{ } && ids() == std::set<std::string>{ "asked" } && chip->isChecked(), "the open thread is kept while I read it");
		cards->close_thread();
		process_events();
		expect(ids().empty() && chip->isChecked() && chip->accessibleDescription().startsWith(QStringLiteral("No new reply to you is waiting.")), "closed, nothing is left and the chip stays on until it is turned off");
		expect(told == std::vector<std::size_t>{ 5U, 4U, 3U, 2U, 1U, 0U }, "each change was told");

		// Off again by hand; Clear filters and a drill-down turn it off too.
		chip->click();
		process_events();
		expect(!chip->isChecked() && !cards->filters().RepliesToMe && ids().contains("chatter") && remembered == 2 && !last.RepliesToMe, "off, every conversation is listed again, and off is told");
		chip->setChecked(true);
		panel.findChild<QToolButton*>(QStringLiteral("conversationClearFilters"))->click();
		process_events();
		expect(!chip->isChecked(), "Clear filters turns it off");
		chip->setChecked(true);
		panel.list_conversations({ "chatter" }, QStringLiteral("Not counted"), QStringLiteral("Listed from the Overview"));
		process_events();
		expect(!chip->isChecked() && ids() == std::set<std::string>{ "chatter" }, "a drill-down lists exactly its conversations");

		// The Overview's count pressed: the whole pull request, no listing,
		// the chip on; the window's change, so nothing is remembered or told.
		panel.scope_this_file_button()->setChecked(true);
		const auto before = std::pair{ remembered, changed };
		panel.show_replies_to_me();
		process_events();
		expect(chip->isChecked() && panel.scope_whole_pull_request_button()->isChecked() && !panel.listing().has_value() && cards->filters().RepliesToMe
				   && std::pair{ remembered, changed } == before,
			   "the Overview's count opens the whole pull request with Replies to you on and no listing; it is the window's change, so no memory and no notice is told");

		// A thread asked for that holds none: the route turns the chip off.
		panel.clear_discuss_filters(false, false, false, false, true);
		process_events();
		expect(!chip->isChecked() && !panel.discuss_view().RepliesToMe, "the window clears it when a thread it would hide is asked for");

		// Discuss's alone: beside the code it neither shows nor filters, and
		// it is as it was when Discuss shows again.
		chip->setChecked(true);
		panel.set_discuss(false);
		process_events();
		expect(!chip->isVisibleTo(&panel) && !cards->filters().RepliesToMe && panel.discuss_view().RepliesToMe, "beside the code there is no such filter, and Discuss's waits");
		panel.set_discuss(true);
		process_events();
		expect(chip->isVisibleTo(&panel) && chip->isChecked() && cards->filters().RepliesToMe, "back in Discuss it is on as it was left");
		panel.set_discuss(false);
		panel.set_pull_request_conversation(true);
		process_events();
		expect(!chip->isVisibleTo(&panel) && !cards->filters().RepliesToMe, "Overview's Comments has no such filter");
		panel.set_pull_request_conversation(false);
		panel.clear(QStringLiteral("No pull request."));
		panel.set_discuss(true);
		process_events();
		expect(!chip->isChecked() && cards->replies_to_me() == waiting{ }, "another pull request starts with it off and nothing waiting");
		// [[BPR-2494]]. Remembered on, the next pull request opens with it on.
		const auto toldBefore = remembered;
		panel.clear(QStringLiteral("No pull request."));
		panel.adopt(data, QStringLiteral("7 review threads available."));
		panel.open_with_filters({ .RepliesToMe = true }, { });
		process_events();
		expect(chip->isChecked() && cards->filters().RepliesToMe && remembered == toldBefore, "remembered on, the next pull request opens with it on, and opening it is not told");
		panel.close();
	}

	/// \brief [[BPR-2471]]. Threads you're in, Discuss's chip: every thread I
	/// posted in, with or without a reply, outdated, read and resolved ones
	/// included; never a thread I am only mentioned in, nor one where only my
	/// pending review speaks. It combines with Hide resolved and Only new,
	/// and is remembered for the next pull request ([[BPR-2494]]).
	void test_threads_youre_in_lists_mine()
	{
		auto panel = qt::github_conversation_panel{ };
		panel.resize(1400, 900);
		const auto thread = [](std::string aId, std::string aPath, const std::uint32_t aLine, std::string aAuthor, std::string aBody = "a remark") {
			auto node        = root(std::move(aId), std::move(aPath));
			node.Line        = aLine;
			node.AuthorLogin = std::move(aAuthor);
			node.Body        = std::move(aBody);
			return node;
		};
		const auto post = [](std::string aId, std::string aParent, std::string aAuthor, std::string aBody = "a reply") {
			auto node        = reply(std::move(aId), std::move(aParent));
			node.AuthorLogin = std::move(aAuthor);
			node.Body        = std::move(aBody);
			return node;
		};
		auto outdated               = thread("outdated", "src/b.cpp", 9U, "mona");
		outdated.Outdated           = true;
		outdated.AnchorAvailability = application::github_conversation_anchor_availability::outdated_revision;
		auto settled                = thread("settled", "src/c.cpp", 4U, "mona");
		settled.Resolved            = true;
		auto draft                  = post("p1", "pending", "mona", "Not sent yet");
		draft.ReviewId              = "pending-review";
		const auto data             = std::vector<conversation>{
			thread("asked", "src/a.cpp", 3U, "mona"),
			post("q1", "asked", "mona", "Why a copy here?"),
			outdated,
			post("o1", "outdated", "mona", "This leaks on the error path."),
			settled,
			post("c1", "settled", "mona", "Rename?"),
			post("c2", "settled", "octo", "Done."),
			thread("joined", "src/d.cpp", 7U, "octo"),
			post("j1", "joined", "octo", "Should this lock?"),
			post("j2", "joined", "mona", "Yes, see below."),
			post("j3", "joined", "octo", "Fixed."),
			thread("stranger", "src/e.cpp", 2U, "octo"),
			post("s1", "stranger", "octo"),
			post("s2", "stranger", "hubot"),
			thread("mentioned", "src/f.cpp", 5U, "octo"),
			post("m1", "mentioned", "octo", "@mona can you look?"),
			thread("pending", "src/g.cpp", 6U, "mona"),
			draft,
			conversation{ .Id = "pending-review", .Kind = application::github_conversation_kind::review, .AuthorLogin = "mona", .Body = "My pending summary", .ReviewState = application::github_review_state_projection::pending },
			conversation{ .Id = "said", .Kind = application::github_conversation_kind::issue_comment, .AuthorLogin = "mona", .Body = "Is the migration reversible?" },
			conversation{ .Id = "chatter", .Kind = application::github_conversation_kind::issue_comment, .AuthorLogin = "octo", .Body = "Rebased." },
		};
		auto* const cards = panel.cards();
		cards->set_viewer_login(QStringLiteral("mona"));
		panel.adopt(data, QStringLiteral("7 review threads available."));
		panel.set_discuss(true);
		panel.show();
		process_events();
		cards->set_read_state({
			{ .Thread = "joined", .UnreadPosts = { "j3" } },
			{ .Thread = "stranger", .UnreadPosts = { "s2" } },
		});
		process_events();
		auto remembered = 0;
		auto changed    = 0;
		auto last       = core::view_filter_choice{ };
		panel.set_filter_choice_dispatch([&](core::filter_view, const core::view_filter_choice aChoice) {
			++remembered;
			last = aChoice;
		});
		panel.set_discuss_filters_changed([&] { ++changed; });
		auto* const chip       = panel.filter_mine_button();
		auto* const unread     = panel.filter_unread_button();
		auto* const unresolved = panel.filter_unresolved_button();
		const auto  ids        = [cards] {
			auto result = std::set<std::string>{ };
			for (const auto& card : cards->cards()) {
				result.insert(card.Id);
			}
			return result;
		};

		expect(cards->posted_in("asked") && cards->posted_in("outdated") && cards->posted_in("settled") && cards->posted_in("joined") && cards->posted_in("said"),
			   "a thread I asked in with no reply, an outdated one, a resolved one, one I joined and my pull request comment are mine");
		expect(!cards->posted_in("stranger") && !cards->posted_in("mentioned") && !cards->posted_in("pending") && !cards->posted_in("chatter") && !cards->posted_in("pending-review"),
			   "a stranger's thread, a mention, my pending review's comment and its summary are not");
		expect(cards->posted_in_count() == 5U && cards->posted_in_unresolved_count() == 4U, "five threads are mine, four of them open");
		expect(chip->isVisibleTo(&panel) && chip->isCheckable() && !chip->isChecked() && chip->text() == QStringLiteral("Threads you're in")
				   && chip->toolButtonStyle() == Qt::ToolButtonTextBesideIcon
				   && chip->toolTip() == QStringLiteral("Only threads you have commented in, outdated and resolved ones included: off")
				   && chip->accessibleDescription() == QStringLiteral("You have commented in 5 threads, 4 not resolved. Shows only those threads, outdated and resolved ones included"),
			   "Threads you're in is a chip in Discuss's band, off, saying how many threads are mine");

		// On: exactly mine, the resolved one listed rather than folded.
		chip->click();
		process_events();
		expect(chip->isChecked() && cards->filters().Mine && panel.discuss_view().Mine && ids() == std::set<std::string>{ "asked", "outdated", "settled", "joined", "said" }
				   && chip->toolTip().endsWith(QStringLiteral(": on")) && changed == 1 && remembered == 1 && last.Mine,
			   "on, Discuss lists exactly my threads, resolved and outdated ones included; [[BPR-2494]] the press is told, to be remembered");
		// With Hide resolved, the owner's pair: what I asked that is still open.
		unresolved->click();
		process_events();
		expect(ids() == std::set<std::string>{ "asked", "outdated", "joined", "said" }, "Hide resolved, its own control, takes my resolved thread out");
		unread->click();
		process_events();
		expect(ids() == std::set<std::string>{ "joined" }, "and Only new leaves the one with something new");
		unread->click();
		unresolved->click();
		process_events();
		// With Replies to you as well, both must hold.
		panel.filter_replies_button()->setChecked(true);
		process_events();
		expect(ids() == std::set<std::string>{ "joined" }, "with Replies to you as well, only my thread with a reply that waits");
		panel.filter_replies_button()->setChecked(false);
		process_events();

		// The open thread is kept, as every filter keeps it.
		chip->setChecked(false);
		process_events();
		cards->open_thread("stranger");
		chip->setChecked(true);
		process_events();
		expect(ids().contains("stranger"), "the open thread is kept beside them");
		cards->close_thread();
		process_events();
		expect(!ids().contains("stranger"), "closed, it leaves");

		// The Overview's replies to me turn it off: a mention may wait where I
		// never posted.
		panel.show_replies_to_me();
		process_events();
		expect(!chip->isChecked() && panel.filter_replies_button()->isChecked(), "the Overview's Replies to you turns Threads you're in off");
		panel.filter_replies_button()->setChecked(false);

		// Clear filters, the route and a drill-down turn it off.
		chip->setChecked(true);
		panel.findChild<QToolButton*>(QStringLiteral("conversationClearFilters"))->click();
		process_events();
		expect(!chip->isChecked(), "Clear filters turns it off");
		chip->setChecked(true);
		panel.clear_discuss_filters(false, false, false, false, false, true);
		process_events();
		expect(!chip->isChecked() && !panel.discuss_view().Mine, "the window clears it when a thread it would hide is asked for");
		chip->setChecked(true);
		panel.list_conversations({ "chatter" }, QStringLiteral("Not counted"), QStringLiteral("Listed from the Overview"));
		process_events();
		expect(!chip->isChecked() && ids() == std::set<std::string>{ "chatter" }, "a drill-down lists exactly its conversations");
		panel.clear_listing_button()->click();
		process_events();

		// Discuss's alone, and as it was when Discuss shows again.
		chip->setChecked(true);
		panel.set_discuss(false);
		process_events();
		expect(!chip->isVisibleTo(&panel) && !cards->filters().Mine && panel.discuss_view().Mine, "beside the code there is no such filter, and Discuss's waits");
		panel.set_discuss(true);
		process_events();
		expect(chip->isVisibleTo(&panel) && chip->isChecked() && cards->filters().Mine, "back in Discuss it is on as it was left");

		// Someone who posted nowhere: the list says so.
		cards->set_viewer_login(QStringLiteral("nobody"));
		process_events();
		expect(ids().empty() && cards->posted_in_count() == 0U && cards->timeline_summary().Empty == core::timeline_empty::no_mine
				   && chip->accessibleDescription().startsWith(QStringLiteral("You have not commented")),
			   "with no thread of mine nothing is listed, and the core says why");
		cards->set_viewer_login(QStringLiteral("mona"));
		unresolved->setChecked(true);
		auto allSettled = data;
		for (auto& node : allSettled) {
			node.Resolved = node.Kind == application::github_conversation_kind::review_thread;
		}
		allSettled.erase(std::ranges::find(allSettled, std::string{ "said" }, &conversation::Id));
		panel.adopt(allSettled, QStringLiteral("7 review threads available."));
		process_events();
		expect(ids().empty() && cards->timeline_summary().Empty == core::timeline_empty::no_mine_unresolved, "every thread I am in resolved, with Hide resolved: the core says so");
		panel.clear(QStringLiteral("No pull request."));
		panel.set_discuss(true);
		process_events();
		expect(!chip->isChecked() && !last.Mine, "Clear filters was the last choice told: another pull request starts with it off");
		// [[BPR-2494]]. Remembered on, the next pull request opens with it on.
		panel.clear(QStringLiteral("No pull request."));
		panel.adopt(data, QStringLiteral("7 review threads available."));
		panel.open_with_filters({ .Mine = true }, { });
		process_events();
		expect(chip->isChecked() && cards->filters().Mine, "remembered on, the next pull request opens with it on");
		panel.close();
	}

	/// \brief [[BPR-1337]]. Beside the composer the list is narrow: the band
	/// wraps rather than clipping, and every control stays whole inside it.
	void test_discuss_top_wraps_when_narrow()
	{
		auto panel = qt::github_conversation_panel{ };
		panel.set_availability_ordinary(true);
		panel.adopt(two_files(), QStringLiteral("2 review threads available."));
		panel.set_discuss(true);
		panel.resize(300, 700);
		panel.show();
		process_events();
		auto* const band = panel.discuss_controls();
		panel.scope_this_file_button()->click();
		process_events();
		// [[BPR-2577]]. Only this file is on and not quick: its pill shows.
		const auto controls = std::vector<QWidget*>{ panel.filter_unread_button(), panel.filter_replies_button(), panel.filter_mine_button(), panel.filter_unresolved_button(),
													 panel.filters_button(), panel.filter_pill(core::discuss_filter::file), panel.clear_filters_button(), panel.discuss_summary() };
		auto       rows     = std::set<int>{ };
		for (auto* const control : controls) {
			const auto box = in_band(*band, *control);
			expect(control->isVisibleTo(&panel) && band->rect().contains(box), "every control is whole inside the narrow band");
			rows.insert(box.center().y());
			for (auto* const other : controls) {
				expect(other == control || !in_band(*band, *other).intersects(box), "no two controls overlap");
			}
		}
		expect(rows.size() >= 2U && panel.cards()->geometry().top() >= band->geometry().bottom(), "the band wraps onto more rows, and the notes start below it");
		panel.close();
	}

	/// \brief [[BPR-1337]]. The band and its chips follow the theme on screen,
	/// and the Only new glyph's dot is drawn in the glyph's ink: before, it
	/// was always black and vanished in a dark theme.
	void test_discuss_top_follows_the_theme()
	{
		for (const auto dark : { false, true }) {
			auto panel = qt::github_conversation_panel{ };
			if (dark) {
				panel.setPalette(dark_palette());
			}
			panel.adopt(two_files(), QStringLiteral("2 review threads available."));
			panel.set_discuss(true);
			panel.resize(1000, 600);
			panel.show();
			process_events();
			auto* const band  = panel.discuss_controls();
			const auto  image = band->grab().toImage();
			const auto  base  = panel.palette().color(QPalette::Base);
			const auto  fill  = image.pixelColor(QPoint{ image.width() / 2, 2 });
			expect(std::abs(fill.lightness() - base.lightness()) <= 2, "the band is drawn in the palette's base");
			expect((fill.lightness() < 128) == dark, "the band is dark in the dark theme and light in the light one");
			panel.filter_unresolved_button()->setChecked(true);
			process_events();
			const auto chosen = panel.filter_unresolved_button()->grab().toImage();
			expect(chosen.pixelColor(QPoint{ 6, chosen.height() / 2 }) != fill, "a chosen chip is filled, not bare");
			panel.close();

			// The drawer's Only new icon: a ring with a dot, both in its ink.
			auto beside = qt::github_conversation_panel{ };
			if (dark) {
				beside.setPalette(dark_palette());
			}
			beside.relayout();
			const auto icon   = beside.filter_unread_button()->icon().pixmap(QSize{ 48, 48 }, 1.0).toImage();
			const auto centre = icon.pixelColor(QPoint{ 24, 24 });
			const auto ink    = beside.palette().color(QPalette::ButtonText);
			expect(centre.alpha() > 200 && std::abs(centre.lightness() - ink.lightness()) < 40, "the Only new dot is drawn in the glyph's ink");
		}
	}

	/// \brief One of the application's built-in themes.
	struct built_in_theme
	{
		core::appearance_mode Mode;
		const char*           Name;
		bool                  Dark;
	};

	constexpr built_in_theme built_in_themes[] = {
		{ core::appearance_mode::light, "light", false },
		{ core::appearance_mode::dark, "dark", true },
		{ core::appearance_mode::high_contrast_light, "high-contrast-light", false },
		{ core::appearance_mode::high_contrast_dark, "high-contrast-dark", true },
	};

	/// \brief Two threads on the file beside the code: one with a new reply,
	/// one resolved.
	[[nodiscard]] auto drawer_threads() -> std::vector<conversation>
	{
		const auto post = [](std::string aId, std::string aParent, std::string aAuthor, std::string aBody, std::string aAt) {
			auto node        = reply(std::move(aId), std::move(aParent));
			node.AuthorLogin = std::move(aAuthor);
			node.Body        = std::move(aBody);
			node.CreatedAt   = std::move(aAt);
			node.Path        = "src/parser.cpp";
			return node;
		};
		auto open     = root("review-thread:open", "src/parser.cpp");
		auto done     = root("review-thread:done", "src/parser.cpp");
		done.Line     = 48U;
		done.Resolved = true;
		return {
			open,
			post("review-comment:open-first", "review-thread:open", "reviewer-two", "Can this loop end early?", "2026-10-02T09:00:00Z"),
			post("review-comment:open-reply", "review-comment:open-first", "author-one", "Yes, once the buffer is empty.", "2026-10-02T10:00:00Z"),
			done,
			post("review-comment:done-first", "review-thread:done", "reviewer-one", "Rename this to token_count.", "2026-10-03T09:00:00Z"),
		};
	}

	/// \brief The window in Review with its Comments drawer open, in a
	/// built-in theme applied as the application applies it: the drawer the
	/// reviewer has beside the code, with its tab row, tools and notes.
	///
	/// \details What a look of the drawer's tools is drawn from, and what the
	/// checks measure. A tool grabbed out of a bare panel is not what the
	/// window shows: its row has no layout until the window composes it, its
	/// ground is not the drawer's, and a palette made up for the test is not
	/// a theme (a theme's `Highlight` is its pale selection colour, which the
	/// default palette's strong blue made look far plainer than it is).
	void open_review_drawer(qt::workbench_window& aWindow, qt::appearance_profile& aProfile)
	{
		aWindow.resize(1'280, 760);
		aProfile.apply_to(aWindow);
		aWindow.show();
		auto opened   = application::workbench_projection{ };
		auto commands = core::workbench_command_delta{ };
		for (std::size_t index = 0U; index < core::workbench_command_count; ++index) {
			commands.Commands[index] = { .Id = static_cast<core::workbench_command_id>(index), .Enabled = true, .DisabledReason = core::workbench_reason_code::none };
		}
		opened.Commands = commands;
		opened.Drawers  = core::workbench_drawer_delta{ .Files = core::workbench_drawer_state::expanded, .Conversations = core::workbench_drawer_state::expanded };
		opened.Layout   = application::workbench_layout_delta{ .FilesWidth = 260U, .ConversationsWidth = 375U };
		aWindow.publish(opened);
		process_events();
		aWindow.choose_modality(qt::review_modality::review);
		process_events();
		aWindow.conversation_panel()->adopt(drawer_threads(), QStringLiteral("2 review threads available."));
		aWindow.present_read_state({ qt::thread_read_state{ .Thread = "review-thread:open", .UnreadPosts = { "review-comment:open-reply" } } });
		aWindow.tray_tabs()->setCurrentIndex(0);
		// Only an active window's focus widget has focus, and the platform
		// never makes a window active that is kept off screen (the native
		// look), so Qt is told it is.
		QT_WARNING_PUSH
		QT_WARNING_DISABLE_DEPRECATED
		QApplication::setActiveWindow(&aWindow);
		QT_WARNING_POP
		process_events();
	}

	/// \brief The contrast of two colours, as the themes' floors measure it.
	[[nodiscard]] auto contrast(const QColor& aOne, const QColor& aOther) -> double
	{
		return qt::contrast_ratio(qt::to_appearance_color(aOne), qt::to_appearance_color(aOther));
	}

	/// \brief \p aWidget as \p aWindow paints it, in device pixels.
	[[nodiscard]] auto painted(QWidget& aWindow, const QWidget& aWidget) -> QImage
	{
		process_events();
		return aWindow.grab(QRect{ aWidget.mapTo(&aWindow, QPoint{ 0, 0 }), aWidget.size() }).toImage();
	}

	/// \brief The pixel of \p aPart of \p aImage, given in the widget's own
	/// pixels, that reads strongest against \p aAgainst.
	[[nodiscard]] auto strongest(const QImage& aImage, const QRectF& aPart, const QColor& aAgainst) -> QColor
	{
		const auto scale = aImage.devicePixelRatio();
		const auto part  = QRectF{ aPart.x() * scale, aPart.y() * scale, aPart.width() * scale, aPart.height() * scale }.toAlignedRect().intersected(aImage.rect());
		auto       found = aAgainst;
		auto       best  = 1.0;
		for (auto y = part.top(); y <= part.bottom(); ++y) {
			for (auto x = part.left(); x <= part.right(); ++x) {
				const auto colour = aImage.pixelColor(x, y);
				if (const auto measured = contrast(colour, aAgainst); measured > best) {
					best  = measured;
					found = colour;
				}
			}
		}
		return found;
	}

	/// \brief What a drawer toggle shows, read from its picture: its face (a
	/// point inside its box, clear of the glyph and of a focus ring), the
	/// strongest pixel of its left edge, and the strongest of its glyph.
	struct toggle_look
	{
		QColor Ground;
		QColor Face;
		QColor Edge;
		QColor Glyph;
	};

	[[nodiscard]] auto look_of(const QImage& aImage, const QSize aSize) -> toggle_look
	{
		const auto scale  = aImage.devicePixelRatio();
		const auto ground = aImage.pixelColor(0, 0);
		const auto face   = aImage.pixelColor(static_cast<int>(4.5 * scale), static_cast<int>(4.5 * scale));
		const auto middle = QPointF{ aSize.width() / 2.0, aSize.height() / 2.0 };
		return {
			.Ground = ground,
			.Face   = face,
			.Edge   = strongest(aImage, QRectF{ 0.0, middle.y() - 3.0, 2.0, 6.0 }, ground),
			.Glyph  = strongest(aImage, QRectF{ middle.x() - 6.0, middle.y() - 6.0, 12.0, 12.0 }, face),
		};
	}

	/// \brief The owner, of the drawer's filters: "it's not obvious when its
	/// on or off still, there is a dimmed version for off from discuss look
	/// to that for inspiration". Beside the code Only new and Hide resolved
	/// are Discuss's chips at the drawer's size, measured in the window as it
	/// composes them, in each built-in theme. Off is an empty hairline box
	/// around a dimmed glyph; on fills the box toward the accent inside an
	/// accent edge, the glyph in the whole ink; the same glyph on and off
	/// differs by the 3:1 a state is held to. Keyboard focus rings either;
	/// the tooltip and the accessible state say which. The platform style is
	/// never asked to draw them, so the macOS style's square bezel cannot
	/// make off read as on.
	void test_drawer_filters_read_off_when_off()
	{
		const auto indicator = static_cast<double>(core::minimum_contrast_hundredths(core::contrast_kind::indicator, core::appearance_variant::light)) / 100.0;
		auto       styles    = std::vector<QString>{ QString{ } };
		if (QStyleFactory::keys().contains(QStringLiteral("macOS"))) {
			styles.emplace_back(QStringLiteral("macOS"));
		}
		for (const auto& styleName : styles) {
			auto style = std::unique_ptr<QStyle>{ styleName.isEmpty() ? nullptr : QStyleFactory::create(styleName) };
			for (const auto& [mode, name, dark] : built_in_themes) {
				const auto at      = std::string{ " (" } + name + (styleName.isEmpty() ? ", default style)" : ", macOS style)");
				auto       profile = qt::appearance_profile{ };
				expect(profile.select_mode(mode), "the built-in theme is selected" + at);
				auto window = qt::workbench_window{ };
				open_review_drawer(window, profile);
				auto* const panel      = window.conversation_panel();
				auto* const unread     = panel->filter_unread_button();
				auto* const unresolved = panel->filter_unresolved_button();
				auto* const header     = window.findChild<QWidget*>(QStringLiteral("workbenchTrayHeader"));
				if (style) {
					for (auto* const button : { unread, unresolved }) {
						button->setStyle(style.get());
						button->updateGeometry();
					}
					process_events();
				}
				expect(unread->isCheckable() && unresolved->isCheckable() && !unread->isChecked() && !unresolved->isChecked(), "beside the code both filters are toggles, off at first" + at);

				// Each is a square box, whole inside the tab row, clear of the
				// other and of the arrows.
				const auto inHeader = [header](const QWidget* const aWidget) { return QRect{ aWidget->mapTo(header, QPoint{ 0, 0 }), aWidget->size() }; };
				const auto first    = inHeader(unread);
				const auto second   = inHeader(unresolved);
				expect(header != nullptr && unread->isVisible() && unresolved->isVisible() && header->rect().contains(first) && header->rect().contains(second),
					   "both filters are whole inside the drawer's tab row" + at);
				expect(first.width() == first.height() && first.size() == second.size() && first.width() >= 22, "each filter is a square the size of an icon tool" + at);
				expect(second.left() - first.right() > 2 && inHeader(window.previous_comment_button()).left() - second.right() > 2,
					   "the boxes stand clear of each other and of the arrows" + at);

				// Off: an empty hairline box around a dimmed glyph.
				const auto offImage = painted(window, *unread);
				const auto off      = look_of(offImage, unread->size());
				const auto ground   = window.palette().color(QPalette::Active, QPalette::Window);
				const auto ink      = window.palette().color(QPalette::Active, QPalette::WindowText);
				expect(off.Ground.rgb() == ground.rgb() && off.Face.rgb() == ground.rgb(), "off, a filter has no face: inside its box is the drawer's ground" + at);
				expect(contrast(off.Edge, ground) > 1.1 && contrast(off.Edge, ground) < indicator, "off, its box is a hairline, quieter than a mark" + at);
				expect(contrast(off.Glyph, ground) >= indicator && contrast(off.Glyph, ground) < contrast(ink, ground) / 2.0,
					   "off, its glyph is dimmed: under half the ink's contrast, and still a mark (" + std::to_string(contrast(off.Glyph, ground)) + ")" + at);

				// On: the box filled toward the accent inside an accent edge,
				// the glyph in the whole ink.
				unread->setChecked(true);
				const auto onImage = painted(window, *unread);
				const auto on      = look_of(onImage, unread->size());
				expect(onImage != offImage && on.Ground.rgb() == ground.rgb(), "on and off are drawn differently, on the same ground" + at);
				expect(contrast(on.Face, ground) >= 1.2, "on, the box is filled a step anyone can see from the drawer's ground (" + std::to_string(contrast(on.Face, ground)) + ")" + at);
				expect(contrast(on.Edge, ground) >= indicator - 0.25, "on, its edge is the accent at a mark's strength (" + std::to_string(contrast(on.Edge, ground)) + ")" + at);
				expect(contrast(on.Glyph, on.Face) >= 4.5, "on, its glyph is the whole ink on the fill (" + std::to_string(contrast(on.Glyph, on.Face)) + ")" + at);
				expect(contrast(on.Glyph, off.Glyph) >= indicator,
					   "the same glyph on and off differs by what a state is held to (" + std::to_string(contrast(on.Glyph, off.Glyph)) + ")" + at);

				// The tooltip and the accessible state say which, however the
				// state changes: a remembered filter is set with signals blocked.
				auto* const accessible = QAccessible::queryAccessibleInterface(unread);
				expect(accessible != nullptr && accessible->state().checkable && accessible->state().checked, "on, the filter is reported checked" + at);
				expect(unread->toolTip() == QStringLiteral("Only threads with new replies: on"), "on, the tooltip says so" + at);
				{
					const QSignalBlocker blocked{ unread };
					unread->setChecked(false);
				}
				expect(accessible->state().checkable && !accessible->state().checked, "off, the filter is reported not checked" + at);
				expect(unread->toolTip() == QStringLiteral("Only threads with new replies: off"), "off, the tooltip says so, even with signals blocked" + at);
				expect(unresolved->toolTip() == QStringLiteral("Hide resolved threads: off") && unread->accessibleName() == QStringLiteral("Only new")
						   && unresolved->accessibleName() == QStringLiteral("Hide resolved"),
					   "each filter is named for what it does" + at);
				expect(painted(window, *unread) == offImage, "turned off again, it is drawn as it was" + at);

				// Under the pointer an off filter answers in the ink, not the
				// accent: it is still off.
				unread->setAttribute(Qt::WA_UnderMouse, true);
				unread->update();
				const auto hovered = look_of(painted(window, *unread), unread->size());
				unread->setAttribute(Qt::WA_UnderMouse, false);
				unread->update();
				expect(hovered.Face.rgb() != ground.rgb() && contrast(hovered.Face, ground) < contrast(on.Face, ground) && contrast(hovered.Glyph, off.Glyph) >= indicator,
					   "hovered, an off filter shows a quiet face and its glyph in the whole ink" + at);

				// Keyboard focus rings the box, on or off; a click does not.
				unresolved->setFocus(Qt::TabFocusReason);
				const auto ringedOff = look_of(painted(window, *unresolved), unresolved->size());
				expect(unresolved->hasFocus() && contrast(ringedOff.Edge, ground) >= indicator - 0.25 && ringedOff.Face.rgb() == ground.rgb()
						   && contrast(ringedOff.Glyph, ground) < contrast(ink, ground) / 2.0,
					   "keyboard focus rings an off filter, which stays empty and dimmed" + at);
				unresolved->setChecked(true);
				const auto ringedOnImage = painted(window, *unresolved);
				unresolved->clearFocus();
				const auto plainOnImage = painted(window, *unresolved);
				expect(ringedOnImage != plainOnImage && look_of(ringedOnImage, unresolved->size()).Face == look_of(plainOnImage, unresolved->size()).Face,
					   "keyboard focus rings an on filter, which stays filled" + at);
				unresolved->setFocus(Qt::MouseFocusReason);
				expect(unresolved->hasFocus() && painted(window, *unresolved) == plainOnImage, "a click's focus draws no ring" + at);
				unresolved->clearFocus();
				unresolved->setChecked(false);

				// A filter that cannot be used is a bare glyph, as a disabled
				// arrow is: no box says it can be turned.
				unread->setEnabled(false);
				const auto disabled = look_of(painted(window, *unread), unread->size());
				unread->setEnabled(true);
				expect(disabled.Edge.rgb() == ground.rgb() && disabled.Face.rgb() == ground.rgb() && disabled.Glyph.rgb() != ground.rgb(), "disabled, a filter is a bare glyph" + at);

				for (auto* const button : { unread, unresolved }) {
					button->setStyle(nullptr);
				}
				window.close();
			}
		}
	}

	/// \brief With `BPR_DRAWER_FILTER_RENDER_ROOT` set: the drawer's filters
	/// as the window shows them, for a look.
	///
	/// \details The renders go to a directory under the root named for the
	/// platform and style that drew them. Only `cocoa-macos`, made with the
	/// native look (`native_look_startup.cpp`), is what the owner's window
	/// paints; `offscreen-fusion` is layout evidence in another style and
	/// font and is not shown to the owner. Each theme is drawn under the
	/// system appearance it is used in. `QT_SCALE_FACTOR` times the screen's
	/// own ratio is the scale in each file's name.
	void render_drawer_filters(const QString& aRoot)
	{
		const auto folder = QStringLiteral("%1/%2-%3").arg(aRoot, QGuiApplication::platformName(), QApplication::style()->name().toLower());
		expect(QDir{ }.mkpath(folder), "the render directory exists");
		const auto scale = QString::number(qRound(qApp->devicePixelRatio() * 100.0));
		for (const auto& [mode, name, dark] : built_in_themes) {
			QGuiApplication::styleHints()->setColorScheme(dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
			auto profile = qt::appearance_profile{ };
			expect(profile.select_mode(mode), "the built-in theme is selected");
			auto window = qt::workbench_window{ };
			open_review_drawer(window, profile);
			auto* const panel      = window.conversation_panel();
			auto* const unread     = panel->filter_unread_button();
			auto* const unresolved = panel->filter_unresolved_button();
			auto* const drawer     = window.conversations_drawer();
			auto* const header     = window.findChild<QWidget*>(QStringLiteral("workbenchTrayHeader"));
			expect(header != nullptr && drawer->isVisible() && unread->isVisible(), "the drawer shows its tab row and filters");
			const auto stem = QStringLiteral("%1/%2-%3-").arg(folder, QString::fromLatin1(name), scale);
			const auto save = [&](const QString& aState) {
				process_events();
				expect(header->grab().save(stem + QStringLiteral("row-") + aState + QStringLiteral(".png")), "row render saved");
				expect(drawer->grab().save(stem + QStringLiteral("drawer-") + aState + QStringLiteral(".png")), "drawer render saved");
			};
			save(QStringLiteral("1-both-off"));
			unread->setChecked(true);
			save(QStringLiteral("2-only-new-on"));
			unresolved->setChecked(true);
			save(QStringLiteral("3-both-on"));
			unread->setChecked(false);
			save(QStringLiteral("4-hide-resolved-on"));
			unresolved->setChecked(false);
			unread->setAttribute(Qt::WA_UnderMouse, true);
			unread->update();
			save(QStringLiteral("5-off-hovered"));
			unread->setAttribute(Qt::WA_UnderMouse, false);
			unread->setFocus(Qt::TabFocusReason);
			save(QStringLiteral("6-off-keyboard-focus"));
			unread->setChecked(true);
			save(QStringLiteral("7-on-keyboard-focus"));
			window.close();

			// Discuss's band in the same theme: the chips these follow.
			auto discuss = qt::github_conversation_panel{ };
			profile.apply_to(discuss);
			discuss.adopt(drawer_threads(), QStringLiteral("2 review threads available."));
			discuss.set_discuss(true);
			discuss.resize(760, 300);
			discuss.show();
			process_events();
			expect(discuss.discuss_controls()->grab().save(stem + QStringLiteral("discuss-band-1-both-off.png")), "band render saved");
			discuss.filter_unread_button()->setChecked(true);
			process_events();
			expect(discuss.discuss_controls()->grab().save(stem + QStringLiteral("discuss-band-2-only-new-on.png")), "band render saved");
			discuss.close();
		}
		std::cout << "drawer-filter-renders: " << folder.toStdString() << ", device pixel ratio " << qApp->devicePixelRatio() << '\n';
	}

	/// [[BPR-1808]]. The owner: "Seems like I can't show new replies only or
	/// hide resolved threads on the overview comments tab". Overview's
	/// Comments has Discuss's Only new and Hide resolved, the core's counts
	/// and a message with Clear filters when nothing is left, and keeps its
	/// filters apart from Review's.
	[[nodiscard]] auto overview_conversation() -> std::vector<conversation>
	{
		using kind      = application::github_conversation_kind;
		const auto post = [](std::string aId, std::string aParent, std::string aAuthor, std::string aBody, std::string aAt) {
			auto node        = reply(std::move(aId), std::move(aParent));
			node.AuthorLogin = std::move(aAuthor);
			node.Body        = std::move(aBody);
			node.CreatedAt   = std::move(aAt);
			return node;
		};
		auto intro     = conversation{ .Id = "issue-comment:intro", .Kind = kind::issue_comment, .AuthorLogin = "reviewer-one", .Body = "Thanks, reading now.", .CreatedAt = "2026-10-01T09:00:00Z" };
		auto open      = root("review-thread:open", "src/parser.cpp");
		auto done      = root("review-thread:done", "src/lexer.cpp");
		auto later     = root("review-thread:later", "src/lexer.cpp");
		later.Line     = 30U;
		done.Resolved  = true;
		later.Resolved = true;
		return {
			intro,
			open,
			post("review-comment:open-first", "review-thread:open", "reviewer-two", "Can this loop end early?", "2026-10-02T09:00:00Z"),
			post("review-comment:open-reply", "review-comment:open-first", "author-one", "Yes, once the buffer is empty.", "2026-10-02T10:00:00Z"),
			done,
			post("review-comment:done-first", "review-thread:done", "reviewer-one", "Rename this to token_count.", "2026-10-03T09:00:00Z"),
			later,
			post("review-comment:later-first", "review-thread:later", "reviewer-two", "Typo in the comment above.", "2026-10-04T09:00:00Z"),
			post("review-comment:later-reply", "review-comment:later-first", "author-one", "Fixed in the next push.", "2026-10-04T10:00:00Z"),
		};
	}

	[[nodiscard]] auto card_ids(const qt::github_conversation_panel& aPanel) -> std::vector<std::string>
	{
		auto ids = std::vector<std::string>{ };
		for (const auto& card : aPanel.cards()->cards()) {
			ids.push_back(card.Id);
		}
		return ids;
	}

	/// Space on a focused button, as the keyboard presses it.
	void press_space(QWidget* const aWidget)
	{
		auto press   = QKeyEvent{ QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier, QStringLiteral(" ") };
		auto release = QKeyEvent{ QEvent::KeyRelease, Qt::Key_Space, Qt::NoModifier, QStringLiteral(" ") };
		QApplication::sendEvent(aWidget, &press);
		QApplication::sendEvent(aWidget, &release);
	}

	void test_overview_comments_filter_new_and_resolved()
	{
		const auto renderRoot = qEnvironmentVariable("BPR_OVERVIEW_FILTER_RENDER_ROOT");
		for (const auto dark : { false, true }) {
			auto panel = qt::github_conversation_panel{ };
			if (dark) {
				panel.setPalette(dark_palette());
			}
			panel.resize(420, 640);
			panel.show();
			process_events();
			panel.adopt(overview_conversation(), QStringLiteral("3 review threads available."));
			// The reply on the open thread and the later resolved thread are new.
			panel.cards()->set_read_state({ qt::thread_read_state{ .Thread = "review-thread:open", .UnreadPosts = { "review-comment:open-reply" } },
											qt::thread_read_state{ .Thread = "review-thread:later", .UnreadPosts = { "review-comment:later-reply" } } });
			// Review's own Hide resolved is on beside the code.
			panel.filter_unresolved_button()->setChecked(true);
			process_events();
			panel.set_pull_request_conversation(true);
			panel.set_new_comment_offered(true);
			process_events();
			auto* const unread     = panel.filter_unread_button();
			auto* const unresolved = panel.filter_unresolved_button();
			auto* const summary    = panel.discuss_summary();
			expect(panel.pull_request_conversation() && panel.cards()->pull_request_comments_shown() && panel.discuss_controls()->isVisibleTo(&panel)
					   && panel.discuss_controls()->isAncestorOf(unread) && unread->isVisibleTo(&panel) && unresolved->isVisibleTo(&panel)
					   && !panel.scope_whole_pull_request_button()->isVisibleTo(&panel) && !panel.scope_this_file_button()->isVisibleTo(&panel),
				   "Overview's Comments shows Only new and Hide resolved as chips over the conversation, with no scope");
			expect(unread->toolButtonStyle() == Qt::ToolButtonIconOnly && unread->text() == QStringLiteral("Only new") && unresolved->text() == QStringLiteral("Hide resolved")
					   && unread->accessibleName() == QStringLiteral("Only new") && unresolved->accessibleName() == QStringLiteral("Hide resolved")
					   && unread->focusPolicy() == Qt::StrongFocus && unresolved->focusPolicy() == Qt::StrongFocus,
				   "the chips carry their words as names and take the keyboard");
			expect(!unread->isChecked() && !unresolved->isChecked() && card_ids(panel).size() == 4U,
				   "Overview's filters start off; Review's Hide resolved stays Review's");
			expect(summary->text() == QStringLiteral("4 comments, 2 resolved, 2 with new replies") && !panel.clear_filters_button()->isVisibleTo(&panel),
				   "the counts say the whole conversation, and Clear waits for a filter");

			// Only new, by the keyboard: Space on the focused chip.
			unread->setFocus(Qt::TabFocusReason);
			press_space(unread);
			process_events();
			expect(unread->isChecked() && card_ids(panel) == std::vector<std::string>{ "review-thread:open", "review-thread:later" },
				   "Only new lists the two comments with new replies, in time order");
			expect(summary->text() == QStringLiteral("2 of 4 comments shown, 2 with new replies") && panel.clear_filters_button()->isVisibleTo(&panel),
				   "filtered, the counts say how many of the whole are shown, and Clear filters is offered");
			unresolved->click();
			process_events();
			expect(card_ids(panel) == std::vector<std::string>{ "review-thread:open" }, "with Hide resolved too, the resolved new thread goes");
			if (!renderRoot.isEmpty()) {
				expect(panel.grab().save(renderRoot + (dark ? QStringLiteral("/filtered-dark.png") : QStringLiteral("/filtered-light.png"))), "filtered render saved");
			}

			// Read everything: nothing new is left.
			panel.cards()->set_read_state({ });
			unresolved->click();
			process_events();
			expect(panel.conversation_empty()->isVisibleTo(&panel) && !panel.cards()->isVisibleTo(&panel)
					   && panel.conversation_empty_title()->text() == QStringLiteral("No new replies")
					   && panel.conversation_empty()->accessibleName() == QStringLiteral("No new replies")
					   && panel.conversation_empty_clear()->isVisibleTo(&panel) && panel.conversation_empty_clear()->focusPolicy() == Qt::StrongFocus,
				   "with nothing new, the list gives way to No new replies and its Clear filters");
			expect(summary->text() == QStringLiteral("0 of 4 comments shown, 0 with new replies"), "the counts still say the whole conversation");
			if (!renderRoot.isEmpty()) {
				expect(panel.grab().save(renderRoot + (dark ? QStringLiteral("/no-new-replies-dark.png") : QStringLiteral("/no-new-replies-light.png"))), "empty render saved");
			}
			panel.conversation_empty_clear()->setFocus(Qt::TabFocusReason);
			press_space(panel.conversation_empty_clear());
			process_events();
			expect(!unread->isChecked() && !unresolved->isChecked() && card_ids(panel).size() == 4U && !panel.conversation_empty()->isVisibleTo(&panel)
					   && panel.cards()->isVisibleTo(&panel) && panel.cards()->hasFocus(),
				   "Clear filters shows the whole conversation again and puts the keyboard on it");

			// The only new reply on a resolved thread, under both filters.
			panel.cards()->set_read_state({ qt::thread_read_state{ .Thread = "review-thread:later", .UnreadPosts = { "review-comment:later-reply" } } });
			unread->click();
			unresolved->click();
			process_events();
			expect(panel.conversation_empty_title()->text() == QStringLiteral("No new replies on unresolved comments"), "the only new reply is on a resolved thread: the message says so");
			// A link to a comment the filters hide turns them off and says so.
			expect(panel.reveal_in_conversation("review-thread:done") && !unread->isChecked() && !unresolved->isChecked()
					   && panel.notice_label()->text() == QStringLiteral("To show this comment, Overview turned off Only new and Hide resolved."),
				   "a link to a hidden comment widens the filters and names them");
			expect(!panel.reveal_in_conversation("review-thread:done"), "a shown comment needs nothing turned off");
			panel.present_notice(QString{ });
			unread->click();
			unresolved->click();
			process_events();
			panel.clear_filters_button()->click();
			process_events();
			expect(!unread->isChecked() && !unresolved->isChecked() && card_ids(panel).size() == 4U, "the band's Clear filters clears both");

			// Each place keeps its own filters.
			unread->click();
			process_events();
			panel.set_pull_request_conversation(false);
			process_events();
			expect(!panel.pull_request_conversation() && !panel.cards()->pull_request_comments_shown() && !unread->isChecked() && unresolved->isChecked()
					   && panel.read_tools()->isAncestorOf(unread) && unread->toolButtonStyle() == Qt::ToolButtonIconOnly && !panel.discuss_controls()->isVisibleTo(&panel)
					   && panel.scope_this_file_button()->isChecked(),
				   "beside the code, Review's Hide resolved is back, as two icons, its scope unchanged");
			panel.set_pull_request_conversation(true);
			process_events();
			expect(unread->isChecked() && !unresolved->isChecked() && card_ids(panel) == std::vector<std::string>{ "review-thread:later" },
				   "back on Overview, its Only new is still on");
			if (!renderRoot.isEmpty()) {
				unread->click();
				process_events();
				expect(panel.grab().save(renderRoot + (dark ? QStringLiteral("/unfiltered-dark.png") : QStringLiteral("/unfiltered-light.png"))), "unfiltered render saved");
				unread->click();
				process_events();
			}

			// Discuss borrows the panel from Overview and leaves Overview's state.
			panel.set_discuss(true);
			process_events();
			expect(panel.discuss() && !panel.pull_request_conversation() && !unread->isChecked() && panel.filters_button()->isVisibleTo(&panel) && panel.scope_whole_pull_request_button()->isChecked(),
				   "Discuss takes the panel with its own filters and scope");
			panel.set_discuss(false);
			panel.set_pull_request_conversation(true);
			process_events();
			expect(unread->isChecked(), "and Overview's Only new is kept for its return");

			// The drawer's first-filter preference is Review's, even when it
			// arrives while Overview holds the panel.
			panel.filter_unresolved_button()->click();
			panel.apply_first_filter(application::review_comments_filter::unread);
			expect(unread->isChecked() && unresolved->isChecked(), "the preference leaves Overview's filters alone");
			panel.set_pull_request_conversation(false);
			expect(unread->isChecked() && !unresolved->isChecked(), "Review's tray takes the preference");
			panel.set_pull_request_conversation(true);
			expect(unread->isChecked() && unresolved->isChecked(), "and Overview's are as they were");

			// A new pull request starts unfiltered.
			panel.clear(QStringLiteral("No conversation."));
			panel.adopt(overview_conversation(), QStringLiteral("3 review threads available."));
			process_events();
			expect(!unread->isChecked() && !unresolved->isChecked(), "a new pull request's conversation starts unfiltered");
			panel.close();
		}
	}

	/// \brief [[BPR-1844]]. A pull request opens with Discuss's and Review's
	/// remembered filters, each in its own place, and only the reviewer's own
	/// change is told.
	void test_remembered_filters_open_and_only_a_reviewers_change_is_told()
	{
		auto panel = qt::github_conversation_panel{ };
		panel.resize(420, 640);
		panel.show();
		process_events();
		panel.adopt(overview_conversation(), QStringLiteral("3 review threads available."));
		auto told = std::vector<std::pair<core::filter_view, core::view_filter_choice>>{ };
		panel.set_filter_choice_dispatch([&told](const core::filter_view aView, const core::view_filter_choice aChoice) { told.emplace_back(aView, aChoice); });
		auto* const unread     = panel.filter_unread_button();
		auto* const unresolved = panel.filter_unresolved_button();

		panel.open_with_filters({ .OnlyNew = false, .HideResolved = true }, { .OnlyNew = true, .HideResolved = false });
		process_events();
		expect(unread->isChecked() && !unresolved->isChecked() && told.empty(), "beside the code, Review's Comments opens with its own remembered filters, and nothing is told");

		panel.set_discuss(true);
		process_events();
		expect(!unread->isChecked() && unresolved->isChecked() && panel.scope_whole_pull_request_button()->isChecked(),
			   "Discuss opens with its own remembered filters, the whole pull request in scope");
		unread->click();
		process_events();
		expect(told.size() == 1U && told.back().first == core::filter_view::discuss && told.back().second == core::view_filter_choice{ .OnlyNew = true, .HideResolved = true },
			   "a press in Discuss is told as Discuss's choice");
		panel.clear_filters_button()->click();
		process_events();
		expect(told.size() == 2U && told.back() == std::pair{ core::filter_view::discuss, core::view_filter_choice{ } }, "Clear filters is a choice too");
		panel.clear_discuss_filters(true, true, true, true);
		unread->setChecked(true);
		expect(told.size() == 2U, "a change the window makes is not told");
		unread->setChecked(false);

		panel.set_discuss(false);
		process_events();
		expect(unread->isChecked() && !unresolved->isChecked(), "Review's Comments is as it was");
		unresolved->click();
		process_events();
		expect(told.size() == 3U && told.back().first == core::filter_view::review_comments && told.back().second == core::view_filter_choice{ .OnlyNew = true, .HideResolved = true },
			   "a press beside the code is told as Review's Comments' choice");

		// Overview's Comments keeps its filters for itself.
		panel.set_pull_request_conversation(true);
		process_events();
		unread->click();
		process_events();
		expect(told.size() == 3U, "a press on Overview's Comments is not remembered");

		// The next pull request, opened while Overview holds the panel.
		panel.open_with_filters({ .OnlyNew = true, .HideResolved = false }, { .OnlyNew = false, .HideResolved = true });
		panel.set_pull_request_conversation(false);
		process_events();
		expect(!unread->isChecked() && unresolved->isChecked(), "Review's Comments waits in its kept filters and takes them when it returns");
		panel.set_discuss(true);
		process_events();
		expect(unread->isChecked() && !unresolved->isChecked(), "and Discuss shows its own");
		panel.close();
	}
	/// \brief The owner, 2026-12-02: "When I'm opening a PR and going into
	/// discuss (i happened to do it by clicking on the new replies from
	/// overview status) with fold bots already on it doesnt seem to apply
	/// properly until i toggle it off and on again." Whenever Discuss shows,
	/// what it folds is what its chip says: coming from Overview's Comments,
	/// on the next pull request while its conversation is still loading, and
	/// through the Overview's replies row. [[BPR-2492]]: the next pull
	/// request opens with Fold bots as last chosen.
	void test_fold_bots_folds_whenever_its_chip_is_on()
	{
		auto panel = qt::github_conversation_panel{ };
		panel.resize(1400, 900);
		const auto comment = [](std::string aId, std::string aAuthor, std::string aAt) {
			return conversation{ .Id = std::move(aId), .Kind = application::github_conversation_kind::issue_comment, .AuthorLogin = std::move(aAuthor), .Body = "words", .CreatedAt = std::move(aAt) };
		};
		const auto data = std::vector<conversation>{ comment("human-1", "alice", "2026-01-01T00:00:00Z"), comment("bot-1", "ci[bot]", "2026-01-01T00:01:00Z"),
													 comment("bot-2", "lint[bot]", "2026-01-01T00:02:00Z"), comment("human-2", "bob", "2026-01-01T00:03:00Z") };
		panel.set_availability_ordinary(true);
		panel.adopt(data, QStringLiteral("4 comments"));
		panel.set_discuss(true);
		panel.show();
		process_events();
		auto* const bots  = panel.fold_bots_button();
		auto* const cards = panel.cards();
		const auto  folds = [&] { return bots->isChecked() && cards->filters().FoldBots && cards->folded_count() == 2U; };
		bots->click();
		process_events();
		expect(folds(), "Fold bots folds the run of two bot comments");

		// Overview borrows the panel for its Comments, then Discuss takes it
		// back, as the window moves them.
		const auto throughOverview = [&] {
			panel.set_discuss(false);
			panel.set_pull_request_conversation(true);
			process_events();
			panel.set_pull_request_conversation(false);
			panel.set_discuss(true);
			process_events();
		};
		throughOverview();
		expect(folds(), "back from Overview's Comments, Discuss folds the bots its chip says it folds");

		// The next pull request opens on Overview and Discuss is entered
		// before its conversation arrives. [[BPR-2492]]: the reviewer's
		// Fold bots is remembered, so it opens on and folds.
		const auto nextPullRequest = [&](const std::optional<core::view_filter_choice> aRemembered) {
			panel.set_discuss(false);
			panel.set_pull_request_conversation(true);
			panel.clear(QStringLiteral("Loading"));
			process_events();
			panel.set_pull_request_conversation(false);
			panel.set_discuss(true);
			process_events();
			panel.adopt(data, QStringLiteral("4 comments"));
			// The window opens it with the profile's memory once it arrives.
			if (aRemembered) {
				panel.open_with_filters(*aRemembered, { });
			}
			process_events();
		};
		auto told = std::vector<std::pair<core::filter_view, core::view_filter_choice>>{ };
		panel.set_filter_choice_dispatch([&told](const core::filter_view aView, const core::view_filter_choice aChoice) { told.emplace_back(aView, aChoice); });
		bots->click();
		bots->click();
		process_events();
		expect(told.size() == 2U && told.back().first == core::filter_view::discuss && told.back().second.HideBots, "pressing Fold bots is told as Discuss's choice, to be remembered");
		nextPullRequest(std::nullopt);
		expect(folds(), "entered while it loaded, the next pull request's Discuss folds as the reviewer last chose");
		nextPullRequest(core::view_filter_choice{ .HideBots = true });
		expect(folds(), "and folds still once the window opens it with the remembered Fold bots");
		nextPullRequest(core::view_filter_choice{ });
		expect(!bots->isChecked() && !cards->filters().FoldBots && cards->folded_count() == 0U,
			   "remembered off (another window chose last), it opens off, the chip and the list agreeing");
		bots->click();
		process_events();
		expect(folds(), "turned on there, it folds");
		told.clear();
		panel.clear_filters_button()->click();
		process_events();
		expect(!told.empty() && !told.back().second.HideBots && cards->folded_count() == 0U, "Clear filters turns it off and that is remembered");
		bots->click();
		process_events();
		expect(folds(), "on again");
		panel.set_filter_choice_dispatch({ });

		// The Overview's replies row: Replies to you lists what waits, which
		// no fold holds; off again, the bots fold without Fold bots touched.
		panel.set_discuss(false);
		panel.set_pull_request_conversation(true);
		process_events();
		panel.set_pull_request_conversation(false);
		panel.set_discuss(true);
		panel.show_replies_to_me();
		process_events();
		expect(bots->isChecked() && cards->filters().FoldBots && panel.filter_replies_button()->isChecked(), "the replies row keeps Fold bots on");
		panel.filter_replies_button()->click();
		process_events();
		expect(folds(), "Replies to you off, the bots fold");
		panel.close();
	}
} // namespace

auto main(int argc, char** argv) -> int
{
	QApplication application{ argc, argv };
	// A look: the filters' renders, then their checks, and nothing else, so
	// the same binary draws and measures them under the native look too.
	if (const auto root = qEnvironmentVariable("BPR_DRAWER_FILTER_RENDER_ROOT"); !root.isEmpty()) {
		render_drawer_filters(root);
		test_drawer_filters_read_off_when_off();
		std::cout << "drawer-filter-renders:pass\n";
		return EXIT_SUCCESS;
	}
	test_choosing_a_file_visits_only_its_conversations();
	QApplication::setApplicationName(
		QStringLiteral("BetterPullReviewConversationPanelTests"));
	test_repeated_paths_preserve_exact_file_scope_on_refresh();
	test_compatibility_anchor_refresh();
	test_a_thread_accepted_outside_the_diff_says_so();
	test_discuss_lists_the_notes_with_its_controls();
	test_anchoring_keeps_one_file();
	test_replies_have_no_anchor_of_their_own();
	test_changing_the_anchor_follows_immediately();
	test_anchor_and_unchanged_refresh_measure_cards_once();
	test_anchor_round_trip_preserves_identical_projection();
	test_a_file_without_threads_is_empty();
	test_an_orphan_is_kept_by_its_own_anchor();
	test_exact_source_anchor_filters_file_side_and_line();
	test_unplaced_anchor_wording_is_explicit();
	test_later_threads_are_hidden_with_their_replies();
	test_invalid_projected_side_is_never_guessed_as_right();
	test_pr_wide_index_and_selected_detail();
	test_an_overview_count_lists_exactly_its_conversations();
	test_contextual_scope_survives_clear_and_refresh();
	test_a_projected_resolution_changes_one_row_in_place();
	test_discuss_top_is_one_named_band();
	test_filters_menu_chooses_and_pins();
	test_discuss_top_wraps_when_narrow();
	test_replies_to_you_lists_what_waits();
	test_threads_youre_in_lists_mine();
	test_discuss_top_follows_the_theme();
	test_drawer_filters_read_off_when_off();
	test_a_new_comment_is_written_under_the_conversation();
	test_overview_comments_filter_new_and_resolved();
	test_remembered_filters_open_and_only_a_reviewers_change_is_told();
	test_fold_bots_folds_whenever_its_chip_is_on();
	std::cout << "conversation-panel-tests:pass\n";
	return EXIT_SUCCESS;
}
