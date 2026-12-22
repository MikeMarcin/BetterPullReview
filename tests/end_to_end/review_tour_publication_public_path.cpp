#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../../src/app/src/review_submission_fixture.hpp"
#include "../support/diagnostic_files.hpp"
#include "agent_setup_ready.hpp"
#include "bpr/adapters/sqlite/review_ledger_store.hpp"
#include "bpr/adapters/sqlite/review_tour_store.hpp"
#include "bpr/adapters/sqlite/workbench_settings_store.hpp"
#include "bpr/application/release_diagnostic_snapshot.hpp"
#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/destructive_question.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/document_tab_strip.hpp"
#include "bpr/qt/files_tree.hpp"
#include "bpr/qt/markdown_body_view.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"
#include "bpr/qt/review_submission_editor.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/server_card.hpp"
#include "bpr/qt/settings_window.hpp"
#include "bpr/qt/tour_line_pick_band.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "cli_publication_course.hpp"
#include "private_data_root.hpp"
#include "public_path_poll.hpp"
#include "stub_claude_search.hpp"

#include "bpr/core/operation_diagnosis.hpp"
#include "bpr/core/review_tour_markdown.hpp"
#include "bpr/core/review_tour_reconciliation.hpp"
#include "bpr/core/review_tour_update.hpp"
#include "bpr/core/tour_fix_up.hpp"
#include "bpr/core/tour_head_update.hpp"
#include "bpr/core/tour_publication_head.hpp"
#include "bpr/core/tour_stop_acceptance.hpp"
#include "bpr/qt/tour_publication_surfaces.hpp"
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QInputMethodEvent>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStatusBar>
#include <QTabBar>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTimer>
#include <QToolButton>
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <set>
#include <stdexcept>

namespace {
	using namespace bpr;
	using access = app::detail::github_application_fixture_access;
	template <typename Predicate>
	void wait(Predicate aPredicate, const char* aMessage)
	{
		if (!e2e::wait_until_plain(aPredicate, e2e::default_queue_budget)) {
			throw std::runtime_error{ aMessage };
		}
	}
	void expect(bool aCondition, const char* aMessage)
	{
		if (!aCondition) {
			throw std::runtime_error{ aMessage };
		}
	}
	void expect(bool aCondition, const std::string& aMessage)
	{
		if (!aCondition) {
			throw std::runtime_error{ aMessage };
		}
	}
	void open(app::github_application& aApp, e2e::cli_publication_course& aCli)
	{
		aApp.show();
		auto& window = aApp.window();
		aCli.connect(window);
		wait([&] { return window.github_status_text() == "GitHub account connected." && window.github_open_action()->isEnabled(); }, "connected controls");
		window.home_open_bar()->setText(QStringLiteral("octo-org/review-repository#17"));
		window.home_open_action()->trigger();
		wait([&] { return window.prepare_tour_action()->isEnabled() && !window.tour_editor()->shown().Loading; }, "ordinary PR open composes tour host");
		window.prepare_tour_action()->trigger();
		QApplication::processEvents();
		expect(window.tour_tab_shown() && window.tour_editor()->isVisible() && window.tour_editor()->mode() == qt::tour_editor_mode::document, "RFC-BPR-0133: Prepare review tour opens the composed tour's tab");
	}
	void shutdown(app::github_application& aApp)
	{
		aApp.begin_shutdown();
		wait([&] { return aApp.status().ShutdownComplete; }, "tour saves drain during application shutdown");
	}
	void saved(qt::review_tour_editor& aEditor)
	{
		wait([&] { const auto& p = aEditor.shown(); return p.Draft && !p.Saving && p.SavedRevision == p.Draft->Revision; }, "tour saved through admitted SQLite store");
	}
	/// [[BPR-2014]], RFC-BPR-0106. Publication requires every stop Accepted:
	/// before each preview the author accepts what the course wrote, as the
	/// stop's Accept does (without moving the code: the courses' windows stay
	/// where they are).
	void accept_every_stop(qt::review_tour_editor& aEditor)
	{
		const auto draft = aEditor.shown().Draft;
		if (!draft || draft->ReadOnly) {
			return;
		}
		for (const auto& stop : draft->Stops) {
			const auto now   = aEditor.shown().Draft;
			const auto found = std::ranges::find(now->Stops, stop.Id, &core::tour_stop::Id);
			if (found == now->Stops.end() || core::tour_stop_accepted(*now, *found) || core::tour_stop_accept_need(*now, *found) != core::tour_accept_need::nothing) {
				continue;
			}
			aEditor.accept_stop(stop.Id);
			saved(aEditor);
		}
	}
	void select_file(qt::workbench_window& aWindow, const std::string& aPath)
	{
		auto*       files = aWindow.files_drawer()->contents_view();
		QModelIndex selected;
		wait([&] {for(int row=0;row<files->model()->rowCount();++row){const auto index=files->model()->index(row,0);if(index.data(Qt::DisplayRole).toString().toStdString()==aPath){selected=index;return true;}}return false; }, "exact fixture file is available");
		files->selectionModel()->setCurrentIndex(selected, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
		wait([&] {auto* surface=aWindow.comparison_surface();return surface->current_result() && surface->current_context() && surface->current_context()->Key.File==core::file_identity_of(aPath) && surface->current_semantic_index() && !surface->geometry_pending(); }, "installed Git/cache produces exact selected file");
	}
	void select_range(qt::workbench_window& aWindow, core::diff_side aSide, int aFirst, int aLast)
	{
		auto* surface = aWindow.comparison_surface();
		if (!surface->select_conversation_line(aSide, static_cast<std::uint32_t>(aFirst))) {
			std::cerr << "source-range first=" << aFirst << " last=" << aLast << " left-blocks=" << surface->left_pane()->blockCount() << " right-blocks=" << surface->right_pane()->blockCount() << "\n";
			throw std::runtime_error{ "source line exists" };
		}
		auto* pane = aSide == core::diff_side::left ? surface->left_pane() : surface->right_pane();
		pane->setFocus();
		auto cursor = pane->textCursor();
		cursor.setPosition(pane->document()->findBlockByNumber(aFirst).position());
		cursor.setPosition(pane->document()->findBlockByNumber(aLast).position() + 1, QTextCursor::KeepAnchor);
		pane->setTextCursor(cursor);
		expect(surface->selected_source_range() && surface->selected_source_range()->first.Line == static_cast<std::uint32_t>(aFirst) && surface->selected_source_range()->second.Line == static_cast<std::uint32_t>(aLast), "native text selection is an actual inclusive source range");
	}
}

namespace {
	/// [[BPR-2679]]. The moved tour, fixed by the agent. The tab lists stops
	/// 2 and 3; Fix 2 stops with Fixture agent asks the whole tour's chat for
	/// their new places; its answer waits in the notice as a proposal for
	/// each stop, with the old place, the new one and the words before and
	/// after; Accept all is one edit that accepts both stops; the update is
	/// then published with every stop kept, the two again on their new lines.
	void fixed_by_agent(app::github_application& aApplication, app::detail::review_submission_fixture_state& aServer, const std::vector<core::tour_stop_id>& aIds, const core::git_commit_oid& aHead, const QString& aRender)
	{
		auto&      window = aApplication.window();
		auto&      editor = *window.tour_editor();
		const auto draft  = [&]() -> const core::review_tour& { return *editor.shown().Draft; };
		const auto named  = [&](const QString& aName) {
			QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
			return editor.findChild<QPushButton*>(aName);
		};
		const auto text = [&](const QString& aName) {
			// A row the notice rebuilt is deleted when the loop next runs;
			// this course's waits do not run it.
			QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
			const auto* const value = editor.findChild<QLabel*>(aName);
			return value != nullptr && value->isVisibleTo(&editor) ? value->text().toStdString() : std::string{ };
		};
		const auto reach = [&](const auto& aReady, const char* aWhat) {
			if (!e2e::wait_until_plain(aReady, e2e::default_queue_budget)) {
				std::cerr << "FAILED: " << aWhat << "\n  fix status: " << text(QStringLiteral("tourMovedFixStatus")) << '\n';
				throw std::runtime_error{ aWhat };
			}
		};
		const auto id = [&](const std::size_t aIndex) { return QString::number(aIds[aIndex].value()); };
		if (const auto failure = e2e::finish_agent_setup(window, e2e::agent_setup_first_check::session, "fixture agent")) {
			throw std::runtime_error{ *failure };
		}
		if (auto* const selector = window.agent_panel()->profile_selector(); selector->findText(QStringLiteral("Fixture agent"), Qt::MatchStartsWith) >= 0) {
			selector->setCurrentIndex(selector->findText(QStringLiteral("Fixture agent"), Qt::MatchStartsWith));
		}
		window.open_tour_tab();
		auto* const fix = named(QStringLiteral("tourMovedFix"));
		reach([&] { return fix != nullptr && fix->isVisibleTo(&editor) && fix->isEnabled(); }, "fixed: Fix with the agent is offered in the notice");
		expect(fix->text() == QStringLiteral("Fix 2 stops with Fixture agent") && fix->isDefault(), "it counts its stops, names the agent and is the notice's default: " + fix->text().toStdString());
		expect(window.grab().save(aRender + "-fix-offered.png"), "the offered fix's render is saved");
		const auto before = draft();
		auto       writes = std::size_t{ 0U };
		{
			const auto lock = std::scoped_lock{ aServer.Mutex };
			writes          = aServer.StagedWrites;
		}
		fix->click();
		// Its answer waits in the notice: a proposal for each stop.
		auto* const all = named(QStringLiteral("tourMovedFixAll"));
		// [[BPR-NNNB]]. The notice's new rows are shown by an event their layout
		// queues, which a turn that ran long leaves for the next one (Windows
		// Debug): wait for each stop's row, not only for the proposal.
		const auto placed = [&](const std::size_t aIndex) { return !text(QStringLiteral("tourMovedPlace") + id(aIndex)).empty(); };
		reach([&] { return all != nullptr && all->isVisibleTo(&editor) && all->isEnabled() && editor.tour_fix().Proposal.has_value() && placed(1) && placed(2); }, "fixed: the agent's proposal waits in the notice, a row for each stop");
		const auto& proposal = *editor.tour_fix().Proposal;
		expect(proposal.Head == aHead && proposal.Stops.size() == 2U && proposal.Unplaced.empty() && proposal.Stops[0].Stop == aIds[1] && proposal.Stops[1].Stop == aIds[2], "it proposes a place at the new head for each of the two stops");
		expect(all->text() == QStringLiteral("Accept all 2") && all->isDefault() && !fix->isVisibleTo(&editor), "Accept all is the notice's default now");
		expect(text(QStringLiteral("tourMovedFixStatus")) == "The agent proposes new places for stops 2 and 3. Nothing changes until you accept.", "the notice says what is proposed: " + text(QStringLiteral("tourMovedFixStatus")));
		expect(text(QStringLiteral("tourMovedPlace") + id(1)) == "review.cpp:5-6 \xE2\x86\x92 review.cpp:6-7" && text(QStringLiteral("tourMovedPlace") + id(2)) == "review.cpp:8 \xE2\x86\x92 review.cpp:7", "each row says the old place and the proposed one: " + text(QStringLiteral("tourMovedPlace") + id(1)) + " / " + text(QStringLiteral("tourMovedPlace") + id(2)));
		expect(text(QStringLiteral("tourMovedFixBefore") + id(1)) == before.Stops[1].Body && text(QStringLiteral("tourMovedFixAfter") + id(1)).starts_with("Fixture fix: this stop's code moved in the push"), "with its explanation before and after: " + text(QStringLiteral("tourMovedFixAfter") + id(1)));
		for (const auto index : { std::size_t{ 1U }, std::size_t{ 2U } }) {
			expect(named(QStringLiteral("tourMovedFixAccept") + id(index)) != nullptr && named(QStringLiteral("tourMovedFixAccept") + id(index))->isVisibleTo(&editor) && named(QStringLiteral("tourMovedFixDiscard") + id(index))->isVisibleTo(&editor), "each proposed stop has its own Accept and Discard");
			expect(editor.findChild<QWidget*>(QStringLiteral("tourMovedFixCode") + id(index)) != nullptr, "and a box for the code at its proposed place");
		}
		expect(draft() == before, "nothing in the tour changed while the proposal waits");
		{
			const auto lock = std::scoped_lock{ aServer.Mutex };
			expect(aServer.StagedWrites == writes, "and nothing was sent to GitHub");
		}
		expect(editor.head().PublishDisabled && editor.head().Why == "Stops 2 and 3 need a decision first.", "the update still waits on the author: " + editor.head().Why);
		QApplication::processEvents();
		// The code at each proposed place arrives and takes its room.
		reach([&] {
			auto* const code = editor.findChild<QWidget*>(QStringLiteral("tourMovedFixCode") + id(1));
			return code != nullptr && code->isVisibleTo(&editor) && code->height() > 20;
		},
			  "fixed: the code at the proposed place is shown");
		expect(window.grab().save(aRender + "-fix-proposal.png"), "the proposal's render is saved");
		// Accept all: one edit, both stops accepted where the agent put them.
		all->click();
		reach([&] { return core::decide_tour_publish_blockers(draft()).Summary.empty(); }, "fixed: Accept all leaves nothing to decide");
		expect(draft().Revision == before.Revision + 1U && draft().Stops.size() == 4U, "Accept all is one edit, and every stop is kept");
		for (const auto index : { std::size_t{ 1U }, std::size_t{ 2U } }) {
			const auto& stop = draft().Stops[index];
			expect(core::tour_stop_accepted(draft(), stop) && core::needs_tour_destination(stop) && stop.Remote.has_value() && core::publication_source(stop)->Commit == aHead, "stop " + std::to_string(index + 1U) + " is accepted at the new head, still bound to its comment");
			expect(stop.Body.starts_with("Fixture fix: ") && stop.Title == before.Stops[index].Title, "with the agent's explanation and its own title");
		}
		expect(core::publication_source(draft().Stops[1])->FirstLine == 5U && core::publication_source(draft().Stops[1])->LastLine == 6U && core::publication_source(draft().Stops[2])->FirstLine == 6U && core::publication_source(draft().Stops[2])->LastLine == 6U, "on the proposed lines");
		expect(draft().Stops[0] == before.Stops[0] && draft().Stops[3] == before.Stops[3], "the stops that needed nothing are untouched");
		reach([&] { return !editor.findChild<QWidget*>(QStringLiteral("tourMovedNotice"))->isVisibleTo(&editor) && !editor.tour_fix().Proposal; }, "fixed: the notice goes once nothing is left to decide");
		expect(editor.head().State == core::tour_head_state::published_changed && !editor.head().PublishDisabled && editor.head().Why.empty(), "the head offers the update");
		// One Undo takes the whole acceptance back; Redo makes it again.
		editor.findChild<QAction*>(QStringLiteral("tourUndo"))->trigger();
		reach([&] { return !core::decide_tour_publish_blockers(draft()).Summary.empty() && draft().Stops[1].Body == before.Stops[1].Body && draft().Stops[2].Body == before.Stops[2].Body; }, "fixed: one Undo takes both stops back");
		editor.findChild<QAction*>(QStringLiteral("tourRedo"))->trigger();
		reach([&] { return core::decide_tour_publish_blockers(draft()).Summary.empty() && draft().Stops[1].Body.starts_with("Fixture fix: "); }, "fixed: Redo makes the acceptance again");
		// The update: the two stops again on their new lines, with their
		// new words, over the comments GitHub left outdated.
		editor.show_publication(true);
		editor.findChild<QPushButton*>(QStringLiteral("tourPreparePublication"))->click();
		reach([&] { return editor.findChild<QPushButton*>(QStringLiteral("tourPublish"))->isEnabled(); }, "fixed: the update previews");
		editor.findChild<QPushButton*>(QStringLiteral("tourPublish"))->click();
		reach([&] { return std::ranges::none_of(draft().Stops, core::needs_tour_destination) && core::tour_unpublished_changes(draft()) == 0U && draft().Retired.empty(); }, "fixed: the update is published");
		{
			const auto lock = std::scoped_lock{ aServer.Mutex };
			expect(aServer.StagedCreates == 2U && aServer.StagedSubmits == 2U, "the update is one more review, submitted once");
			expect(aServer.StagedComments.size() == 2U, "with the two stops on their new lines");
			expect(std::ranges::all_of(aServer.StagedComments, [](const auto& aComment) { return aComment.Body.contains("Fixture fix: "); }), "and their new explanations");
			expect(std::ranges::none_of(aServer.PreviousComments, [](const auto& aComment) { return aComment.Body.empty(); }), "no earlier comment is deleted or emptied");
		}
		expect(editor.head().State == core::tour_head_state::published && draft().Stops.size() == 4U, "published, with every stop kept");
	}
}

auto main(int argc, char** argv) -> int
{
	QApplication qtApplication{ argc, argv };
	QApplication::setQuitOnLastWindowClosed(false);
	const auto                  cliMode = argc > 1 && std::string_view{ argv[1] } == "--cli";
	e2e::cli_publication_course cli{ cliMode };
	const std::string           mode = cliMode ? (argc > 2 ? argv[2] : "native") : (argc > 1 ? argv[1] : "native");
	QTemporaryDir               data;
	const auto                  dataRoot = e2e::private_data_root(data);
	if (!dataRoot) {
		std::cerr << "private data root refused\n";
		return EXIT_FAILURE;
	}
	QTemporaryDir coldData;
	auto          currentDataRoot = dataRoot;
	auto          server          = std::make_shared<app::detail::review_submission_fixture_state>();
	server->CliStrictCourse       = cliMode;
	// [[BPR-2088]]. The home-open course holds the refresh that follows the
	// publication, so Home's open is asked while it is still under way.
	auto delay = std::make_shared<app::detail::github_read_delay_fixture>();
	// [[BPR-2679]]. The fixed course asks the Fixture agent, its program
	// given as the third argument; no real agent program is ever started.
	const auto fixtureAgent    = mode == "fixed" && argc > 3 ? std::filesystem::path{ argv[3] } : std::filesystem::path{ };
	const auto agentSearchRoot = std::filesystem::path{ data.path().toStdString() } / "fixture-agent-search";
	auto       agentSearch     = std::optional<app::detail::claude_search_environment>{ };
	if (mode == "fixed") {
		agentSearch = fixtureAgent.empty() ? std::nullopt : e2e::stub_claude_search(agentSearchRoot, fixtureAgent);
		if (!agentSearch) {
			std::cerr << "usage: review_tour_publication_public_path fixed RENDER FIXTURE_AGENT\n";
			return EXIT_FAILURE;
		}
	}
	auto              make             = [&] {std::unique_ptr<app::github_application> started;bool terminal=false;auto options=app::detail::github_public_path_fixture_options{.ApplicationDataRoot=currentDataRoot,.ReviewSubmissionServer=server,.RepeatReadSessions=true,.WindowMutationLease=!cliMode};if(mode=="home-open"){options.ReadDelay=delay;options.IndependentWindowReads=true;}if(mode=="held-read"){options.ReadDelay=delay;}options.ViewerAuthors=true;options.TourDestinationRepairsCourse=mode=="repairs" || mode=="mixed" || mode=="file" || mode=="compat";options.TourPushCourse=mode=="push";options.TourMovedCourse=mode=="moved" || mode=="fixed";if(mode=="fixed"){options.ClaudeAgentExecutable=agentSearchRoot / ("claude" + fixtureAgent.extension().string());options.ClaudeSearch=agentSearch;options.FixtureAgentSession=true;}if(mode=="push" || mode=="moved" || mode=="fixed"){options.EpochPhase=app::detail::github_epoch_fixture_phase::seed;options.RepeatReadSessions=false;}cli.configure(options);auto startup=access::start(app::detail::github_public_path_fixture::profile_window_restoration_v1,options,[&](auto aResult){terminal=true;if(aResult){started=std::move(*aResult);
}});wait([&]{return terminal && startup && startup->is_quiescent();},"publication app starts");expect(started!=nullptr,"publication startup accepted");return started; };
	const std::string originalTemplate = "# Existing template\r\n\r\nKeep [the ticket](https://example.invalid/123) and this checklist.\r\n- [ ] Original check\r\n";
	if (mode != "description") {
		server->StagedDescription = originalTemplate;
	}
	server->DraftPullRequest    = mode == "manual";
	server->StagedQualified     = mode != "unsupported";
	server->StagedFileQualified = mode == "file";
	auto application            = make();
	try {
		if (mode == "compat") {
			// [[BPR-1992]]. The plan chooses compatibility comments only for a
			// tour no review can carry: both stops point at an earlier head, so
			// one review cannot hold them and a mixed tour has no review stop.
			open(*application, cli);
			{
				auto& seedWindow = application->window();
				auto& seedEditor = *seedWindow.tour_editor();
				wait([&] { return seedEditor.findChild<QLabel*>(QStringLiteral("tourPublicationStatus"))->text().contains(QStringLiteral("Saved locally")) && seedEditor.shown().Draft != nullptr; }, "compatibility seed draft opens");
				select_file(seedWindow, "review.cpp");
				select_range(seedWindow, core::diff_side::right, 2, 4);
				seedWindow.add_tour_stop_action()->trigger();
				seedEditor.stop_title()->setPlainText(QStringLiteral("Capture the original"));
				seedEditor.stop_body()->setPlainText(QStringLiteral("Retain this exact source interval."));
				select_file(seedWindow, "secondary.cpp");
				select_range(seedWindow, core::diff_side::right, 1, 3);
				seedWindow.add_tour_stop_action()->trigger();
				seedEditor.stop_title()->setPlainText(QStringLiteral("Use the retained source"));
				seedEditor.stop_body()->setPlainText(QStringLiteral("Connect the explanation to the original decision."));
				saved(seedEditor);
				auto       fixtureDraft = *seedEditor.shown().Draft;
				const auto expected     = fixtureDraft.Revision;
				for (std::size_t index = 0U; index < fixtureDraft.Stops.size(); ++index) {
					auto& source      = *fixtureDraft.Stops[index].Original;
					source            = *fixtureDraft.Stops.front().Original;
					source.Commit     = *core::parse_git_commit_oid("d7d2f5c3e8762bbddc4e9e3444aa21a2fa74c3b7");
					source.First.Line = index == 0U ? 4U : 5U;
					source.Last.Line  = 5U;
					// Its explanation stands at the head the pull request is read at.
					fixtureDraft.Stops[index].ReaffirmedHead = fixtureDraft.ObservedHead.value_or(fixtureDraft.Head);
					// [[BPR-2014]]. And the author accepted it there.
					fixtureDraft.Stops[index].Acceptance = core::accept_tour_stop(fixtureDraft, fixtureDraft.Stops[index], { });
				}
				++fixtureDraft.Revision;
				shutdown(*application);
				application.reset();
				auto store = adapters::sqlite::make_review_tour_store(*dataRoot, fixtureDraft.Owner.Profile);
				expect(store->save(fixtureDraft, expected, { }).has_value(), "compatibility fixture saves through ordinary store");
			}
			application = make();
		}
		open(*application, cli);
		auto&      window = application->window();
		auto&      editor = *window.tour_editor();
		const auto button = [&](const char* aName) {auto* value=editor.findChild<QPushButton*>(QString::fromUtf8(aName));expect(value!=nullptr,"normal publication control exists");return value; };
		auto*      status = editor.findChild<QLabel*>(QStringLiteral("tourPublicationStatus"));
		wait([&] { return status->text().contains(QStringLiteral("Saved locally")); }, "read-only recovery discovery completes");
		// [[BPR-2117]], RFC-BPR-0106 AC04. Three stops accepted at the first
		// head; a push changes one stop's own lines and the lines a second
		// stop links to. Through the window, exactly those two turn Changed
		// since accepted, each with its reason, the third stays Accepted, and
		// Accept at the new head turns the first green.
		if (mode == "push") {
			const auto add = [&](const char* aFile, const int aFirst, const int aLast, const char* aTitle, const char* aBody) {
				select_file(window, aFile);
				select_range(window, core::diff_side::right, aFirst, aLast);
				window.add_tour_stop_action()->trigger();
				editor.stop_title()->setPlainText(QString::fromUtf8(aTitle));
				editor.stop_body()->setPlainText(QString::fromUtf8(aBody));
				saved(editor);
			};
			add("review.cpp", 1, 2, "Its own lines change", "The second line is pushed again.");
			add("review.cpp", 3, 4, "It links to lines that change", "These lines read `secondary.cpp:5-6`.");
			add("secondary.cpp", 0, 1, "Nothing of it changes", "Neither these lines nor `review.cpp:6` change.");
			const auto first = *editor.shown().Draft;
			expect(first.Stops.size() == 3U, "three stops");
			for (const auto& stop : first.Stops) {
				const auto& range = stop.Original;
				std::cout << "tour-push-stop: " << stop.Title << " " << (range ? range->Path + ":" + std::to_string(range->First.Line + 1U) + "-" + std::to_string(range->Last.Line + 1U) : std::string{ "none" }) << '\n';
			}
			expect(first.Stops[0].Original && first.Stops[0].Original->Path == "review.cpp" && first.Stops[0].Original->First.Line == 1U && first.Stops[0].Original->Last.Line == 2U, "the first stop is review.cpp lines 2 to 3");
			expect(first.Stops[1].Original && first.Stops[1].Original->First.Line == 3U && first.Stops[2].Original && first.Stops[2].Original->Path == "secondary.cpp" && first.Stops[2].Original->Last.Line == 1U, "the other stops are review.cpp 4 to 5 and secondary.cpp 1 to 2");
			accept_every_stop(editor);
			const auto decided = [&](const std::size_t aIndex) {
				const auto& draft = *editor.shown().Draft;
				return core::decide_tour_stop_acceptance(draft, draft.Stops[aIndex]);
			};
			for (std::size_t i = 0U; i < 3U; ++i) {
				expect(decided(i).State == core::tour_acceptance_state::accepted, "each stop is accepted at the first head");
			}
			const auto spoken = [&](const int aRow) { return editor.outline()->item(aRow)->data(Qt::AccessibleTextRole).toString(); };
			// The push is GitHub's: a refresh reads the pull request at its new head.
			window.github_refresh_action()->trigger();
			const auto observed   = [&] { const auto& d = editor.shown().Draft; return d && d->ObservedHead ? std::string{ core::canonical_hex(*d->ObservedHead).view() } : std::string{ "none" }; };
			const auto pushedHead = *core::parse_git_commit_oid("c8a86ccf72f2c7f7f325d053ad9a2a3241c0c933");
			try {
				wait([&] { return observed() == core::canonical_hex(pushedHead).view(); }, "the tour observes the pushed head");
			} catch (...) {
				std::cerr << "tour-push-observed: " << observed() << " head=" << core::canonical_hex(editor.shown().Draft->Head).view() << " status=" << application->window().github_status_text() << '\n';
				throw;
			}
			// The comparison of the new head on screen is what the window
			// checks the accepted code against.
			const auto show = [&](const std::size_t aIndex, const char* aPath) {
				editor.go_to_stop(editor.shown().Draft->Stops[aIndex].Id);
				// RFC-BPR-0133. In the tour's tab a stop's place opens its
				// file; pressed while the refresh is still settling, it opens
				// once the window is on the pushed head.
				editor.trigger(qt::tour_editor_action::navigate_stop);
				const auto file = [](const std::optional<core::file_identity>& aFile) -> std::string {
					for (const char* known : { "review.cpp", "secondary.cpp" }) {
						if (aFile == core::file_identity_of(known)) {
							return known;
						}
					}
					return aFile ? "other" : "none";
				};
				const auto head = [](const std::optional<core::comparison_pair>& aPair) {
					return aPair ? std::string{ core::canonical_hex(aPair->Right.Commit).view() } : std::string{ "none" };
				};
				// [[BPR-2582]]. The file's tab the press first brought in front.
				auto opened = std::string{ "none" };
				try {
					wait([&] {
						const auto comparison = access::epoch_refresh_identity(*application);
						if (const auto& tab = comparison.ActiveTab; tab && !tab->Tour) {
							if (opened == "none") {
								opened = file(tab->View.File) + "@" + head(tab->View.Comparison);
							}
							// Never first at the earlier head and then moved: a
							// place pressed before the window adopts the push
							// waits for it.
							if (tab->View.Comparison.Right.Commit != pushedHead) {
								throw std::runtime_error{ "the stop opens its file at the earlier head" };
							}
						}
						return comparison.PublishedFile == core::file_identity_of(aPath)
							&& comparison.PublishedComparison && comparison.PublishedComparison->Right.Commit == pushedHead
							&& comparison.PublicationDisplayed && !window.comparison_surface()->geometry_pending();
					},
						 "the stop opens its file at the pushed head");
				} catch (...) {
					// [[BPR-2582]]. A miss names the file and head the stop
					// opened, and what the window was still waiting on.
					const auto comparison = access::epoch_refresh_identity(*application);
					std::cerr << "tour-push-opened: want=" << aPath << "@" << core::canonical_hex(pushedHead).view() << " first-opened=" << opened
							  << " active-tab=" << (comparison.ActiveTab ? (comparison.ActiveTab->Tour ? std::string{ "tour" } : file(comparison.ActiveTab->View.File) + "@" + head(comparison.ActiveTab->View.Comparison)) : std::string{ "none" })
							  << " published=" << file(comparison.PublishedFile) << "@" << head(comparison.PublishedComparison) << " displayed=" << comparison.PublicationDisplayed
							  << " geometry-pending=" << window.comparison_surface()->geometry_pending() << " selected=" << file(comparison.SelectedFile)
							  << " accepted-head=" << head(comparison.AcceptedComparison) << " comparison-pending=" << comparison.ComparisonPending
							  << " tab-pending=" << comparison.TabPending << " tab-load=" << comparison.TabLoad << '\n';
					throw;
				}
			};
			show(2U, "secondary.cpp");
			show(0U, "review.cpp");
			try {
				wait([&] { return decided(0).Reason != core::tour_acceptance_reason::unchecked && decided(1).Reason != core::tour_acceptance_reason::unchecked && decided(2).Reason != core::tour_acceptance_reason::unchecked; }, "every stop is compared with the pushed head");
			} catch (...) {
				// [[BPR-2343]]. A miss names the checks and publications the
				// stops saw, so it shows which one they never did.
				for (const auto& line : access::tour_material_trace(*application)) {
					std::cerr << "tour-material: " << line << '\n';
				}
				throw;
			}
			for (int row = 0; row < 3; ++row) {
				std::cout << "tour-push-after: " << spoken(row).toStdString() << " reason=" << static_cast<int>(decided(static_cast<std::size_t>(row)).Reason) << " reference=" << decided(static_cast<std::size_t>(row)).Reference << '\n';
			}
			expect(decided(0).State == core::tour_acceptance_state::changed && decided(0).Reason == core::tour_acceptance_reason::lines_changed && spoken(0).contains(QStringLiteral("Changed since accepted")), "the stop whose lines changed is Changed since accepted: its lines");
			expect(decided(1).State == core::tour_acceptance_state::changed && decided(1).Reason == core::tour_acceptance_reason::reference_changed && decided(1).Reference == "secondary.cpp:5-6" && spoken(1).contains(QStringLiteral("Changed since accepted")),
				   "the stop that links to changed lines is Changed since accepted: the link");
			expect(decided(2).State == core::tour_acceptance_state::accepted && spoken(2).contains(QStringLiteral("Accepted")) && !spoken(2).contains(QStringLiteral("Changed")), "the stop nothing of which changed stays Accepted");
			// Accept at the new head: its lines chosen there, then Accept.
			show(0U, "review.cpp");
			select_range(window, core::diff_side::right, 1, 2);
			// As Use these lines does ([[BPR-2687]]: no Use selected lines key).
			editor.trigger(qt::tour_editor_action::retarget_stop);
			saved(editor);
			editor.accept_stop(editor.shown().Draft->Stops[0].Id);
			saved(editor);
			expect(decided(0).State == core::tour_acceptance_state::accepted && spoken(0).contains(QStringLiteral("Accepted")) && !spoken(0).contains(QStringLiteral("Changed")), "Accept at the new head turns the first stop green");
			expect(decided(2).State == core::tour_acceptance_state::accepted, "the unchanged stop is still Accepted");
			{
				std::scoped_lock lock{ server->Mutex };
				expect(server->StagedWrites == 0U, "the push and accepting write nothing to GitHub");
			}
			cli.check();
			shutdown(*application);
			std::cout << "review-tour-publication:push:pass\n";
			return EXIT_SUCCESS;
		}
		// [[BPR-2676]]. A published tour after its pull request moves, the
		// course the owner could not finish (2026-12-18: "Updating an already
		// published tour after updating a PR is so freaking janky that I
		// want to give up"). Published at the first head; a push then adds a
		// line above, edits one and removes one. With the tour's own tab in
		// front and no file opened, every stop is compared with the new head;
		// the tab says the pull request moved and lists only the two stops
		// that need the author; one is kept at its new place and one given
		// new lines; the update is published over comments GitHub moved or
		// left outdated. Then the owner's second road: every stop removed, a
		// new tour drafted and published over the earlier one, with a review
		// already pending on GitHub said in plain words first.
		// [[BPR-2679]]. `fixed` is the same push, fixed by the agent: Fix 2
		// stops with Fixture agent, its proposal for each stop, Accept all,
		// and the update published with every stop kept.
		if (mode == "moved" || mode == "fixed") {
			const auto add = [&](const char* aFile, const int aFirst, const int aLast, const char* aTitle, const char* aBody) {
				select_file(window, aFile);
				select_range(window, core::diff_side::right, aFirst, aLast);
				window.add_tour_stop_action()->trigger();
				editor.stop_title()->setPlainText(QString::fromUtf8(aTitle));
				editor.stop_body()->setPlainText(QString::fromUtf8(aBody));
				saved(editor);
			};
			add("review.cpp", 1, 2, "Lines that only move", "These two lines move down by one.");
			add("review.cpp", 4, 5, "Lines that move and change", "The first of these is edited.");
			add("review.cpp", 7, 7, "A line that is removed", "The push takes this line out.");
			add("secondary.cpp", 0, 1, "A file the push leaves alone", "Neither of these lines change.");
			accept_every_stop(editor);
			const auto draft     = [&]() -> const core::review_tour& { return *editor.shown().Draft; };
			const auto label     = [&](const QString& aName) { return editor.findChild<QLabel*>(aName); };
			const auto named     = [&](const QString& aName) { return editor.findChild<QPushButton*>(aName); };
			const auto shownText = [&](const QString& aName) { const auto* const value = label(aName); return value != nullptr && value->isVisibleTo(&editor) ? value->text().toStdString() : std::string{ }; };
			const auto failed    = [&](const std::string& aWhat) {
				std::cerr << "FAILED: " << aWhat << "\n  status: " << status->text().toStdString() << "\n  banner: " << shownText(QStringLiteral("tourPublicationBannerTitle")) << " | " << shownText(QStringLiteral("tourPublicationBannerWhy")) << " | " << shownText(QStringLiteral("tourPublicationBannerOnGitHub")) << '\n';
				std::cerr << "  selected: " << (editor.selected_stop() != nullptr ? editor.selected_stop()->Id.value() : 0U) << " mode: " << static_cast<int>(editor.stop_view().Mode) << " view stop: " << editor.stop_view().Stop.value() << " stops: " << editor.shown().Draft->Stops.size() << '\n';
				std::cerr << "  tour tab: " << window.tour_tab_shown() << " picking: " << editor.picking_lines().has_value() << " written: " << editor.stop_being_written().has_value() << " band: " << (window.tour_line_pick() != nullptr && window.tour_line_pick()->isVisibleTo(&window)) << '\n';
			};
			const auto reach = [&](const auto& aReady, const char* aWhat) {
				if (!e2e::wait_until_plain(aReady, e2e::default_queue_budget)) {
					failed(aWhat);
					throw std::runtime_error{ aWhat };
				}
			};
			const auto publish = [&](const char* aWhat) {
				editor.show_publication(true);
				button("tourPreparePublication")->click();
				reach([&] { return button("tourPublish")->isEnabled(); }, aWhat);
				button("tourPublish")->click();
			};
			publish("moved: the first publication previews");
			reach([&] { const auto& shown = editor.shown().Draft; return shown && shown->Remote && std::ranges::all_of(shown->Stops, [](const auto& aStop) { return aStop.Remote.has_value(); }); }, "moved: the tour is published");
			saved(editor);
			const auto ids = [&] {
				auto result = std::vector<core::tour_stop_id>{ };
				for (const auto& stop : draft().Stops) {
					result.push_back(stop.Id);
				}
				return result;
			}();
			{
				// GitHub after the push (BPR-1538): the comment on lines that
				// only moved follows them to the new head, one line down; the
				// comments on the edited and the removed line are left
				// outdated, with no line, at the head they were written at.
				const auto lock = std::scoped_lock{ server->Mutex };
				expect(server->StagedCreates == 1U && server->StagedSubmits == 1U, "the first publication is one review");
				server->PushedComments[draft().Stops[0].Remote->DatabaseId] = { .Outdated = false, .Shift = 1 };
				server->PushedComments[draft().Stops[1].Remote->DatabaseId] = { .Outdated = true };
				server->PushedComments[draft().Stops[2].Remote->DatabaseId] = { .Outdated = true };
			}
			// The publication's own reread finds the pushed head. The tour's
			// tab is in front and no file is opened: the stops are compared.
			const auto pushedHead = *core::parse_git_commit_oid("79eb06371ec3e761ef4348d0b3cb36a337488241");
			window.open_tour_tab();
			reach([&] { const auto& shown = editor.shown().Draft; return shown && shown->ObservedHead && *shown->ObservedHead == pushedHead; }, "moved: the tour observes the pushed head");
			reach([&] { return core::plan_tour_head_update(draft()).Uncompared == 0U; }, "moved: every stop is compared with the new head with no file opened");
			saved(editor);
			{
				const auto plan = core::plan_tour_head_update(draft());
				expect(plan.Moved && plan.Carried == 2U && plan.Following == 0U && plan.Deciding == 2U, "two published stops kept their code; two need the author");
				expect(draft().Stops[0].Mapped && draft().Stops[0].Mapped->First.Line == 2U && draft().Stops[0].Mapped->Last.Line == 3U, "the lines that only moved are found one line down");
				expect(plan.Stops.size() == 2U && plan.Stops[0].Stop == ids[1] && plan.Stops[0].Standing == core::tour_stop_standing::changed && plan.Stops[1].Stop == ids[2] && plan.Stops[1].Standing == core::tour_stop_standing::gone, "the changed and the removed stop are the two");
			}
			// The tab says so, and lists only those two.
			reach([&] { return shownText(QStringLiteral("tourMovedTitle")) == "The pull request moved since this tour was published"; }, "moved: the tab says the pull request moved");
			const auto id = [&](const std::size_t aIndex) { return QString::number(ids[aIndex].value()); };
			expect(shownText(QStringLiteral("tourMovedDetail")).ends_with("2 published stops have the same code there and need nothing. 2 stops need your decision."), "the notice says what needs nothing and what needs the author: " + shownText(QStringLiteral("tourMovedDetail")));
			expect(shownText(QStringLiteral("tourMovedPlace") + id(1)) == "review.cpp:5-6 \xE2\x86\x92 review.cpp:6-7" && shownText(QStringLiteral("tourMovedPlace") + id(2)) == "review.cpp:8 \xE2\x86\x92 no longer in the file", "each says where it was and where its code is now: " + shownText(QStringLiteral("tourMovedPlace") + id(1)) + " / " + shownText(QStringLiteral("tourMovedPlace") + id(2)));
			expect(label(QStringLiteral("tourMovedGo") + id(0)) == nullptr && label(QStringLiteral("tourMovedGo") + id(3)) == nullptr, "the stops that need nothing are not listed");
			expect(named(QStringLiteral("tourMovedKeep") + id(1)) != nullptr && named(QStringLiteral("tourMovedPick") + id(1)) != nullptr && named(QStringLiteral("tourMovedDrop") + id(1)) != nullptr, "a changed stop: keep, pick or drop");
			expect(named(QStringLiteral("tourMovedKeep") + id(2)) == nullptr && named(QStringLiteral("tourMovedPick") + id(2)) != nullptr && named(QStringLiteral("tourMovedDrop") + id(2)) != nullptr, "a removed line: pick or drop");
			expect(!named(QStringLiteral("tourMovedFollow"))->isVisibleTo(&editor), "no press is asked for stops GitHub carries itself");
			expect(editor.head().State == core::tour_head_state::published_changed && editor.head().PublishDisabled && editor.head().Why == "Stops 2 and 3 need a decision first.", "the head names what keeps the update back: " + editor.head().Why);
			if (mode == "fixed") {
				fixed_by_agent(*application, *server, ids, pushedHead, QString::fromUtf8(argv[2]));
				shutdown(*application);
				std::cout << "review-tour-publication:fixed:pass\n";
				return EXIT_SUCCESS;
			}
			// The publication section names the stops and goes to the first.
			editor.show_publication(true);
			button("tourPreparePublication")->click();
			reach([&] { return status->text() == QStringLiteral("Stops 2 and 3 need a decision first."); }, "moved: the preview names the stops that block");
			expect(!button("tourPublish")->isEnabled() && button("tourPublish")->text() == QStringLiteral("Publish update") && button("tourPublish")->toolTip() == QStringLiteral("Stops 2 and 3 need a decision first."), "Publish update is off and says why");
			expect(button("tourPublicationJump")->isVisibleTo(&editor) && button("tourPublicationJump")->text() == QStringLiteral("Go to stop 2"), "and offers the way to the first");
			button("tourPublicationJump")->click();
			reach([&] { return editor.selected_stop() != nullptr && editor.selected_stop()->Id == ids[1]; }, "moved: Go to stop 2 opens that stop");
			{
				const auto lock = std::scoped_lock{ server->Mutex };
				expect(server->StagedCreates == 1U && server->StagedSubmits == 1U, "nothing was sent meanwhile");
			}
			// Keep at its new place: one press, and the stop is accepted there.
			named(QStringLiteral("tourMovedKeep") + id(1))->click();
			reach([&] { return core::tour_stop_accepted(draft(), draft().Stops[1]) && core::needs_tour_destination(draft().Stops[1]); }, "moved: the changed stop is kept at its new place and accepted");
			expect(core::publication_source(draft().Stops[1])->FirstLine == 5U && core::publication_source(draft().Stops[1])->LastLine == 6U && core::publication_source(draft().Stops[1])->Commit == pushedHead, "it stands on lines 6-7 at the new head");
			// [[BPR-2679]]. Pick new lines is a mode the window says it is
			// in: the stop's file comes in front under a band that names the
			// stop, says what to do and holds Use these lines and Cancel.
			const auto bandText = [&](const char* const aName) {
				const auto* const band  = window.tour_line_pick();
				const auto* const value = band != nullptr ? band->findChild<QLabel*>(QString::fromLatin1(aName)) : nullptr;
				return value != nullptr && value->isVisibleTo(&window) ? value->text().toStdString() : std::string{ };
			};
			const auto picking = [&] { return window.tour_line_pick() != nullptr && window.tour_line_pick()->isVisibleTo(&window); };
			const auto before  = draft().Stops[2];
			named(QStringLiteral("tourMovedPick") + id(2))->click();
			reach([&] { return editor.stop_being_written() == ids[2] && !window.tour_tab_shown() && picking(); }, "moved: Pick new lines brings the stop's file in front, under the band that says so");
			wait([&] { auto* const surface = window.comparison_surface(); return surface->current_context() && surface->current_context()->Key.File == core::file_identity_of("review.cpp") && !surface->geometry_pending(); }, "moved: the stop's file is the one in front");
			expect(bandText("tourLinePickHeading") == "Picking new lines for stop 3 \xE2\x80\x9C"
													  "A line that is removed\xE2\x80\x9D",
				   "the band names the stop: " + bandText("tourLinePickHeading"));
			expect(bandText("tourLinePickInstruction") == "Click a line in the code below, or drag across several, then choose Use these lines. The stop keeps its words.", "and says what to do: " + bandText("tourLinePickInstruction"));
			expect(bandText("tourLinePickWas") == "It was at review.cpp:8, which is no longer in the file.", "and where the stop was: " + bandText("tourLinePickWas"));
			auto* const use    = window.tour_line_pick()->use_button();
			auto* const cancel = window.tour_line_pick()->cancel_button();
			expect(use->isVisibleTo(&window) && cancel->isVisibleTo(&window) && cancel->text() == QStringLiteral("Cancel") && use->text() == QStringLiteral("Use these lines for stop 3"), "with its two ways out: " + use->text().toStdString());
			expect(window.grab().save(QString::fromUtf8(argv[2]) + "-picking.png"), "the picking mode's render is saved");
			// Cancel: back on the tour, with the stop as it was.
			cancel->click();
			reach([&] { return window.tour_tab_shown() && !editor.picking_lines() && editor.stop_view().Mode != core::tour_stop_view_mode::edit; }, "moved: Cancel returns to the tour with nothing written");
			expect(draft().Stops[2] == before && !picking(), "Cancel leaves the stop as it was, and the band goes");
			// Again, to the end: select a line, and Use these lines.
			named(QStringLiteral("tourMovedPick") + id(2))->click();
			reach([&] { return editor.stop_being_written() == ids[2] && !window.tour_tab_shown() && picking(); }, "moved: picking again");
			select_file(window, "review.cpp");
			window.comparison_surface()->left_pane()->setTextCursor(QTextCursor{ window.comparison_surface()->left_pane()->document() });
			select_range(window, core::diff_side::right, 7, 7);
			reach([&] { return use->isEnabled() && bandText("tourLinePickSelected") == "Selected: review.cpp:8"; }, "moved: the band says what is selected, and Use can be pressed");
			expect(window.grab().save(QString::fromUtf8(argv[2]) + "-picked.png"), "the picked lines' render is saved");
			use->click();
			reach([&] { return draft().Stops[2].Mapping == core::tour_mapping::author_selected && draft().Stops[2].Mapped && draft().Stops[2].Mapped->Commit == pushedHead; }, "moved: Use these lines gives the stop lines at the new head");
			reach([&] { return window.tour_tab_shown() && !editor.picking_lines() && !picking() && editor.stop_view().Mode != core::tour_stop_view_mode::edit && core::tour_stop_accepted(draft(), draft().Stops[2]); }, "moved: back on the tour the stop is saved and accepted on its new lines");
			expect(draft().Stops[2].Title == before.Title && draft().Stops[2].Body == before.Body, "the stop keeps its words");
			// [[BPR-2686]], [[BPR-2687]]. Pick new lines is in a written stop's
			// More menu on every stop, here the one the push left alone: the same band,
			// saying where the stop is now, and Cancel returns to the stop
			// still written, with the words being written and its lines.
			{
				const auto good = draft().Stops[3];
				editor.go_to_stop(ids[3]);
				editor.begin_stop_edit();
				reach([&] { return editor.stop_being_written() == ids[3]; }, "good: the stop is written");
				editor.stop_body()->setPlainText(QString::fromStdString(good.Body + " Unsaved."));
				auto* const more = editor.findChild<QWidget*>(QStringLiteral("tourStopMore"));
				auto* const item = editor.findChild<QAction*>(QStringLiteral("tourStopMorePickLines"));
				expect(more != nullptr && more->isVisibleTo(&editor) && item != nullptr && item->text() == QStringLiteral("Pick new lines"), "good: the written stop's More offers Pick new lines");
				item->trigger();
				reach([&] { return editor.picking_lines() == ids[3] && !window.tour_tab_shown() && picking(); }, "good: Pick new lines brings the stop's file in front, under the band");
				expect(bandText("tourLinePickWas").starts_with("It is at secondary.cpp:"), "good: the band says where the stop is now: " + bandText("tourLinePickWas"));
				window.tour_line_pick()->cancel_button()->click();
				reach([&] { return window.tour_tab_shown() && !editor.picking_lines() && !picking() && editor.stop_being_written() == ids[3]; }, "good: Cancel returns to the stop, still written");
				expect(editor.stop_body()->toPlainText().endsWith(QStringLiteral(" Unsaved.")), "good: its unsaved words are kept: " + editor.stop_body()->toPlainText().toStdString());
				expect(draft().Stops[3].Mapping == good.Mapping && draft().Stops[3].Mapped == good.Mapped, "good: its lines are as they were");
				editor.cancel_stop_edit();
				reach([&] { return editor.stop_view().Mode != core::tour_stop_view_mode::edit && draft().Stops[3].Title == good.Title && draft().Stops[3].Body == good.Body && draft().Stops[3].Mapped == good.Mapped; }, "good: Cancel puts back the words the edit began with");
			}
			reach([&] { return core::decide_tour_publish_blockers(draft()).Summary.empty(); }, "moved: nothing keeps the update back");
			saved(editor);
			reach([&] { return !editor.findChild<QWidget*>(QStringLiteral("tourMovedNotice"))->isVisibleTo(&editor); }, "moved: the notice goes once nothing is left to decide");
			expect(editor.head().State == core::tour_head_state::published_changed && !editor.head().PublishDisabled && editor.head().Why.empty() && editor.head().Changes == 2U, "the head offers the update");
			// The update: the two stops again on their new lines, over
			// comments GitHub moved or left outdated.
			publish("moved: the update previews");
			reach([&] { return std::ranges::none_of(draft().Stops, core::needs_tour_destination) && core::tour_unpublished_changes(draft()) == 0U && draft().Retired.empty(); }, "moved: the update is published");
			saved(editor);
			{
				const auto lock = std::scoped_lock{ server->Mutex };
				expect(server->StagedCreates == 2U && server->StagedSubmits == 2U, "the update is one more review, submitted once");
				expect(server->StagedComments.size() == 2U, "with the two stops on their new lines");
				const auto old = std::ranges::find(server->PreviousComments, std::uint64_t{ 602U }, &application::staged_review_comment::Id);
				expect(old != server->PreviousComments.end() && old->Body.contains("Continued at"), "the earlier comment stays and says where the stop continues");
			}
			expect(editor.head().State == core::tour_head_state::published && shownText(QStringLiteral("tourPublicationBannerTitle")).empty(), "published, with no failure: state " + std::to_string(static_cast<int>(editor.head().State)) + " / " + editor.head().Why + " / " + shownText(QStringLiteral("tourPublicationBannerTitle")) + " / changes " + std::to_string(editor.head().Changes));

			// The owner's second road: every stop removed, a new tour drafted.
			// The trash is on each stop at rest. [[BPR-2679]]. It asks first,
			// and Remove removes; Undo brings the stop back; a Shift-click
			// removes without asking.
			window.open_tour_tab();
			const auto trash = [&]() -> QToolButton* {
				// A card a rebuilt row left is deleted when the loop next
				// runs; this course's waits do not run it.
				QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
				for (auto* const candidate : editor.findChildren<QToolButton*>(QStringLiteral("tourStopCardRemove"))) {
					if (candidate->isVisibleTo(&editor)) {
						return candidate;
					}
				}
				auto* const open = editor.findChild<QToolButton*>(QStringLiteral("tourStopRemove"));
				return open != nullptr && open->isVisibleTo(&editor) ? open : nullptr;
			};
			expect(trash() != nullptr && !editor.findChild<QPushButton*>(QStringLiteral("tourStopSave"))->isVisibleTo(&editor), "a stop at rest has its trash, with no stop being written");
			trash()->click();
			reach([&] { return editor.remove_question() != nullptr && editor.remove_question()->isVisible(); }, "moved: the trash asks before it removes");
			expect(draft().Stops.size() == 4U && draft().Retired.empty(), "nothing is removed while it asks");
			{
				auto* const question = editor.remove_question();
				auto* const keep     = question->findChild<QAction*>(QStringLiteral("tourStopRemoveKeep"));
				expect(keep != nullptr && question->activeAction() == keep, "Keep stop is the answer under the keyboard");
				keep->trigger();
				question->close();
			}
			reach([&] { return editor.remove_question() == nullptr; }, "moved: Keep closes the question");
			expect(draft().Stops.size() == 4U && draft().Retired.empty(), "and keeps the stop");
			trash()->click();
			reach([&] { return editor.remove_question() != nullptr && editor.remove_question()->isVisible(); }, "moved: the trash asks again");
			{
				auto* const question = editor.remove_question();
				question->findChild<QAction*>(QStringLiteral("tourStopRemoveYes"))->trigger();
				question->close();
			}
			reach([&] { return draft().Stops.size() == 3U && draft().Retired.size() == 1U; }, "moved: Remove removes the stop");
			editor.findChild<QAction*>(QStringLiteral("tourUndo"))->trigger();
			reach([&] { return draft().Stops.size() == 4U && draft().Retired.empty(); }, "moved: Undo brings the stop back");
			for (auto left = std::size_t{ 4U }; left > 0U; --left) {
				reach([&] { return trash() != nullptr; }, "moved: a stop to remove");
				// Shift-click: at once, with no question.
				auto* const control = trash();
				const auto  at      = QPointF{ control->rect().center() };
				const auto  global  = QPointF{ control->mapToGlobal(control->rect().center()) };
				auto        press   = QMouseEvent{ QEvent::MouseButtonPress, at, global, Qt::LeftButton, Qt::LeftButton, Qt::ShiftModifier };
				QApplication::sendEvent(control, &press);
				auto release = QMouseEvent{ QEvent::MouseButtonRelease, at, global, Qt::LeftButton, Qt::NoButton, Qt::ShiftModifier };
				QApplication::sendEvent(control, &release);
				reach([&] { return draft().Stops.size() == left - 1U; }, "moved: a Shift-click removes the stop at once");
				expect(editor.remove_question() == nullptr, "with no question");
			}
			expect(draft().Retired.size() == 4U && core::decide_tour_publish_blockers(draft()).Summary == "Add a stop first: an update needs at least one.", "an emptied published tour says what it needs");
			add("review.cpp", 2, 3, "A new first stop", "Drafted again at the new head.");
			add("secondary.cpp", 3, 4, "A new second stop", "And a second one.");
			window.open_tour_tab();
			accept_every_stop(editor);
			saved(editor);
			// A review already pending on GitHub: said in plain words, before anything is sent.
			auto writes = std::size_t{ 0U };
			{
				const auto lock        = std::scoped_lock{ server->Mutex };
				server->StagedConflict = true;
				writes                 = server->StagedWrites;
			}
			publish("moved: the new tour previews");
			reach([&] { return shownText(QStringLiteral("tourPublicationBannerTitle")) == "Submit or discard your unsent review to publish this tour"; }, "moved: a pending review leads with what to do");
			expect(shownText(QStringLiteral("tourPublicationBannerWhy")).contains("It holds 2 comments that only you can see.") && shownText(QStringLiteral("tourPublicationBannerChoices")).starts_with("Submit posts its 2 comments for everyone to see") && shownText(QStringLiteral("tourPublicationBannerOnGitHub")) == "Nothing of the tour was sent. Your tour draft is kept.", "with what it holds and what each choice does: " + shownText(QStringLiteral("tourPublicationBannerWhy")));
			reach([&] { return named(QStringLiteral("tourBannerOpenPending")) != nullptr && named(QStringLiteral("tourBannerOpenPending"))->isVisibleTo(&editor) && named(QStringLiteral("tourBannerDiscardPending")) != nullptr && named(QStringLiteral("tourBannerSubmitPending")) != nullptr; }, "moved: the way to it on GitHub is kept beside Submit and Discard");
			{
				const auto lock = std::scoped_lock{ server->Mutex };
				expect(server->StagedWrites == writes && server->LeftoverSubmits == 0U, "nothing is sent while a review is pending");
			}
			// [[BPR-2680]]. Submit sends it as a comment review, and the new
			// tour publishes over the old one with no second preview.
			named(QStringLiteral("tourBannerSubmitPending"))->click();
			expect(editor.discard_pending_question() == nullptr, "Submit deletes nothing, so it asks nothing");
			reach([&] { return draft().Stops.size() == 2U && std::ranges::all_of(draft().Stops, [](const auto& aStop) { return aStop.Remote.has_value(); }) && draft().Retired.empty() && core::tour_unpublished_changes(draft()) == 0U; }, "moved: the new tour is published over the earlier one");
			saved(editor);
			{
				const auto lock = std::scoped_lock{ server->Mutex };
				expect(server->StagedCreates == 3U && server->StagedSubmits == 3U && server->StagedComments.size() == 2U, "the new tour is one review, submitted once");
				expect(server->LeftoverSubmits == 1U && server->LeftoverDiscards == 0U && server->LeftoverSubmitted, "the unsent review was submitted once, as a comment review, and nothing of it was deleted");
				expect(std::ranges::none_of(server->PreviousComments, [](const auto& aComment) { return aComment.Body.empty(); }), "no earlier comment is deleted or emptied");
			}
			for (const auto& choice : editor.shown().ImportChoices) {
				expect(!choice.contains("PRR_") && !choice.contains(" \xC2\xB7 "), "a GitHub tour to load is named in words: " + choice);
			}
			expect(editor.head().State == core::tour_head_state::published && shownText(QStringLiteral("tourPublicationBannerTitle")).empty(), "published, with no failure: state " + std::to_string(static_cast<int>(editor.head().State)) + " / " + editor.head().Why + " / " + shownText(QStringLiteral("tourPublicationBannerTitle")) + " / changes " + std::to_string(editor.head().Changes));
			shutdown(*application);
			std::cout << "review-tour-publication:moved:pass\n";
			return EXIT_SUCCESS;
		}
		// [[BPR-2274]]. With no Problem or Solution to write, a tour whose
		// stops are accepted is finished; the course goes on to its mode.
		if (mode == "compat") {
			wait([&] { return editor.shown().Draft && editor.shown().Draft->Stops.size() == 2U; }, "compatibility fixture opens with its two stops");
			select_file(window, "review.cpp");
		} else {
			select_file(window, "review.cpp");
			select_range(window, core::diff_side::right, 2, 4);
			window.add_tour_stop_action()->trigger();
			editor.stop_title()->setPlainText(QStringLiteral("Capture the original"));
			editor.stop_body()->setPlainText(QStringLiteral("Retain this exact source interval."));
			select_file(window, "secondary.cpp");
			select_range(window, core::diff_side::right, mode == "mixed" ? 2U : 1U, mode == "mixed" ? 4U : 3U);
			window.add_tour_stop_action()->trigger();
			editor.stop_title()->setPlainText(QStringLiteral("Use the retained source"));
			editor.stop_body()->setPlainText(mode == "native" ? QStringLiteral("Connect the explanation to the original decision (`review.cpp:2-4`).\n\nsecondary.cpp:1-3\n\nNot in this change: elsewhere.cpp:9.")
															  : QStringLiteral("Connect the explanation to the original decision."));
		}
		saved(editor);

		// [[BPR-1502]]. A tour draft written through gh shows again after a
		// restart whose window reconnects through gh to the same account: the
		// account setup asks gh for its accounts again, and Accounts & hosts'
		// Use for this profile connects the account gh reported, each with the
		// remembered profile, so the draft's host authority owner is unchanged.
		if (mode == "reconnect") {
			const auto written = *editor.shown().Draft;
			expect(cliMode && written.Stops.size() == 2U, "the gh course writes a two-stop draft");
			shutdown(*application);
			application.reset();
			application      = make();
			auto&      again = application->window();
			auto*      panel = again.session_panel();
			const auto card  = [&]() -> qt::server_card& {
				again.open_settings(qt::settings_page::accounts_and_hosts);
				QApplication::processEvents();
				const auto cards = again.server_cards();
				return **std::ranges::find_if(cards, [](const auto* aCard) { return aCard->hostname() == "github.com"; });
			};
			const auto use = [&]() -> QPushButton* {
				for (auto* const account : card().cli_accounts()->findChildren<QWidget*>(QStringLiteral("serverCardCliAccount"))) {
					if (!account->isHidden() && account->property("login").toString() == QStringLiteral("octo-reviewer")) {
						return account->findChild<QPushButton*>(QStringLiteral("serverCardCliAccountUse"));
					}
				}
				return nullptr;
			};
			application->show();
			wait([&] { return panel->status() == core::github_status::session_ready; }, "the restarted application restores the gh account");
			const auto remembered = panel->active_profile();
			card().sign_out_button()->click();
			wait([&] { return panel->status() == core::github_status::no_profile; }, "Sign out ends the restored session");
			cli.connect(again);
			wait([&] { return panel->status() == core::github_status::session_ready && !again.account_setup()->isVisible(); }, "the account setup reconnects the gh account");
			expect(panel->active_profile() == remembered, "the account setup's gh reconnection takes the remembered profile");
			card().sign_out_button()->click();
			wait([&] { return panel->status() == core::github_status::no_profile; }, "Sign out ends the reconnected session");
			wait([&] { return use() != nullptr; }, "Accounts & hosts offers the gh account gh reported");
			use()->click();
			wait([&] { return panel->status() == core::github_status::session_ready; }, "Use for this profile reconnects through gh");
			expect(remembered.has_value() && panel->active_profile() == remembered, "each gh reconnection takes the remembered profile");
			open(*application, cli);
			auto& restored = *again.tour_editor();
			wait([&] { return restored.shown().Draft != nullptr && !restored.shown().Loading; }, "the reconnected window loads its tour draft");
			const auto shown = *restored.shown().Draft;
			std::cout << "tour-reconnect: stops=" << shown.Stops.size() << " revision=" << shown.Revision << " written-revision=" << written.Revision << " same-owner=" << (shown.Owner == written.Owner) << '\n';
			expect(shown.Owner == written.Owner, "the reconnected window's tour owner is the one the draft was written under");
			expect(shown.Stops.size() == 2U && shown.Revision == written.Revision && shown.Stops.front().Title == written.Stops.front().Title,
				   "the draft written before the restart shows in the reconnected window");
			shutdown(*application);
			std::cout << "review-tour-publication:reconnect:pass\n";
			return EXIT_SUCCESS;
		}

		if (mode == "file") {
			auto       fixtureDraft                    = *editor.shown().Draft;
			const auto expected                        = fixtureDraft.Revision;
			fixtureDraft.Stops[1].Original->First.Line = 1;
			fixtureDraft.Stops[1].Original->Last.Line  = 1;
			++fixtureDraft.Revision;
			shutdown(*application);
			application.reset();
			{
				auto store = adapters::sqlite::make_review_tour_store(*dataRoot, fixtureDraft.Owner.Profile);
				expect(store->save(fixtureDraft, expected, { }).has_value(), "file choice fixture saves");
			}
			application = make();
			open(*application, cli);
			auto& fileWindow = application->window();
			auto& fileEditor = *fileWindow.tour_editor();
			wait([&] { return fileEditor.shown().Draft && fileEditor.shown().Draft->Stops.size() == 2; }, "file draft opens");
			select_file(fileWindow, "review.cpp");
			fileWindow.open_tour_tab();
			fileWindow.tour_editor()->show_publication(true);
			fileWindow.resize(1200, 760);
			fileEditor.roadmap()->setCurrentIndex(fileEditor.roadmap()->count() - 1);
			auto find = [&](const char* aName) { return fileEditor.findChild<QPushButton*>(QString::fromUtf8(aName)); };
			// Unknown exact operation facts do not expose a file choice, even though ordinary tour publishing is qualified.
			server->StagedFileQualified = false;
			accept_every_stop(fileEditor);
			find("tourPreparePublication")->click();
			wait([&] { return fileEditor.findChild<QLabel*>(QStringLiteral("tourRepairReason2")); }, "unknown operations project reason");
			expect(!fileEditor.findChild<QPushButton*>(QStringLiteral("tourFileComment2")) && server->StagedWrites == 0, "general qualification grants no file operation");
			// [[BPR-1992]]. With no file comment on offer, the off-hunk stop goes as a
			// conversation comment, and no review can carry the tour: the plan chooses
			// compatibility comments and says which stop forced it.
			wait([&] { return find("tourPublish")->isEnabled(); }, "the plan chooses the form that carries every stop");
			expect(fileEditor.findChild<QLabel*>(QStringLiteral("tourPublicationForm"))->text().contains(QStringLiteral("Stop 2 sits outside the lines GitHub shows in this diff")) && fileEditor.findChild<QLabel*>(QStringLiteral("tourPublicationForm"))->text().contains(QStringLiteral("own conversation comment")), "the form sentence names the stop that forced it");
			// A fresh revision asks the provider again. Only this exact commit/path/range has recorded support.
			server->StagedFileQualified = true;
			fileEditor.outline()->setCurrentRow(0);
			fileEditor.findChild<QToolButton*>(QStringLiteral("tourStopEdit"))->click();
			fileEditor.stop_title()->setPlainText("Exact file capability course");
			saved(fileEditor);
			accept_every_stop(fileEditor);
			find("tourPreparePublication")->click();
			wait([&] { return find("tourFileComment2"); }, "exact standalone support exposes explicit file choice");
			find("tourFileComment2")->click();
			expect(fileEditor.shown().Draft->Stops[1].FileCommentRequested, "file choice is an ordinary local edit");
			fileEditor.findChild<QAction*>(QStringLiteral("tourUndo"))->trigger();
			expect(!fileEditor.shown().Draft->Stops[1].FileCommentRequested, "file choice can be undone");
			fileEditor.findChild<QAction*>(QStringLiteral("tourRedo"))->trigger();
			expect(fileEditor.shown().Draft->Stops[1].FileCommentRequested, "file choice can be redone");
			saved(fileEditor);
			accept_every_stop(fileEditor);
			find("tourPreparePublication")->click();
			wait([&] { return find("tourPublish")->isEnabled() && fileEditor.findChild<QLabel*>(QStringLiteral("tourPublicationForm"))->text().contains(QStringLiteral("file comment")); }, "with a file comment on offer, the plan chooses the mixed tour");
			expect(fileEditor.findChild<QLabel*>(QStringLiteral("tourPublicationForm"))->text().contains(QStringLiteral("One stop goes in one review. Stop 2 sits outside the lines GitHub shows in this diff, so it is sent as a file comment.")), "the mixed form's sentence names the file-comment stop");
			expect(fileEditor.publication_preview()->original_body().contains("standalone file comment, a separate visible write outside the pending review"), "file preview states true membership and visible sequence");
			fileEditor.outline()->setCurrentRow(1);
			QApplication::processEvents();
			expect(fileEditor.publication_preview()->height() >= 160, "file plan retains a readable viewport");
			if (argc > 2) {
				expect(fileWindow.grab().save(QString::fromUtf8(argv[2]) + "-file.png"), "file full-window render");
			}
			// Interrupt the separate file write after its durable receipt, reopen, and resume only by command.
			{
				const auto lock  = std::scoped_lock{ server->Mutex };
				server->Boundary = [state = server.get()](std::size_t aIndex, std::string_view aBoundary) {if(aIndex==1 && aBoundary=="applied"){state->StagedBlockNext=true;} };
			}
			find("tourPublish")->click();
			wait([&] {const auto lock=std::scoped_lock{server->Mutex};return server->StagedBlocked; }, "file write is interrupted after transmission");
			find("tourStop")->click();
			wait([&] { return !find("tourStop")->isEnabled(); }, "file stop drains");
			shutdown(*application);
			application.reset();
			{
				const auto lock         = std::scoped_lock{ server->Mutex };
				server->Boundary        = { };
				server->StagedBlockNext = false;
			}
			application = make();
			open(*application, cli);
			auto& resumed = *application->window().tour_editor();
			auto  rb      = [&](const char* aName) { return resumed.findChild<QPushButton*>(QString::fromUtf8(aName)); };
			wait([&] { return resumed.findChild<QLabel*>(QStringLiteral("tourPublicationStatus"))->text().contains("Partially published") || resumed.findChild<QLabel*>(QStringLiteral("tourPublicationStatus"))->text().contains("Staged"); }, "file restart reconciles read-only");
			{
				const auto lock = std::scoped_lock{ server->Mutex };
				expect(server->StagedWrites == 2 && server->FileComments.size() == 1 && server->StagedComments.size() == 1, "standalone file is retained separately from pending membership");
			}
			accept_every_stop(resumed);
			auto* const preview        = rb("tourPreparePublication");
			auto* const resume         = rb("tourResume");
			const auto  reportRecovery = [&] {
				std::cerr << "file recovery: panel-visible=" << resumed.publication_panel()->isVisible()
						  << " preview-visible=" << preview->isVisible() << " preview-enabled=" << preview->isEnabled()
						  << " resume-visible=" << resume->isVisible() << " resume-enabled=" << resume->isEnabled()
						  << " publication-state=" << resumed.publication_shown().Status << '\n';
			};
			if (!resumed.publication_panel()->isVisible()) {
				auto* const details = resumed.head_bar()->button(core::tour_head_action::details);
				if (details == nullptr || !details->isVisible() || !details->isEnabled()) {
					reportRecovery();
					throw std::runtime_error{ "file recovery Details opens the publication panel" };
				}
				details->click();
			}
			if (!preview->isVisible() || !preview->isEnabled()) {
				reportRecovery();
				throw std::runtime_error{ "file recovery offers Preview" };
			}
			expect(!resume->isEnabled(), "file recovery requires previewing the captured plan");
			preview->click();
			// Preview can read the pinned comparisons before enabling Resume.
			if (!e2e::wait_until_plain([&] { return resume->isVisible() && resume->isEnabled(); }, e2e::default_queue_budget)) {
				reportRecovery();
				throw std::runtime_error{ "file recovery needs explicit Resume" };
			}
			{
				const auto lock = std::scoped_lock{ server->Mutex };
				expect(server->StagedWrites == 2 && server->FileComments.size() == 1 && server->StagedComments.size() == 1, "recovery Preview sends no new writes");
			}
			resume->click();
			wait([&] { return resumed.findChild<QLabel*>(QStringLiteral("tourPublicationStatus"))->text().startsWith("Published:"); }, "file mixed Resume completes");
			saved(resumed);
			expect(resumed.shown().Draft->Stops[1].Remote->Kind == core::tour_remote_kind::file_comment, "file binding keeps its remote kind");
			resumed.outline()->setCurrentRow(1);
			resumed.findChild<QAction*>(QStringLiteral("tourMoveUp"))->trigger();
			saved(resumed);
			accept_every_stop(resumed);
			rb("tourPreparePublication")->click();
			wait([&] { return rb("tourPublish")->isEnabled(); }, "file maintenance preview");
			rb("tourPublish")->click();
			wait([&] { return resumed.findChild<QLabel*>(QStringLiteral("tourPublicationStatus"))->text().startsWith("Published:"); }, "file maintenance completes");
			{
				const auto lock = std::scoped_lock{ server->Mutex };
				expect(server->StagedCreates == 1 && server->StagedSubmits == 1 && server->FileComments.size() == 1 && server->CompatibilityComments.empty(), "file recovery and maintenance never repost or pretend it joined the pending batch");
			}
			shutdown(*application);
			std::cout << "review-tour-publication:file:pass\n";
			return EXIT_SUCCESS;
		}
		if (mode == "mixed") {
			auto       fixtureDraft         = *editor.shown().Draft;
			const auto expected             = fixtureDraft.Revision;
			auto       historical           = fixtureDraft.Stops.front();
			historical.Id                   = core::tour_stop_id{ 3 };
			historical.Title                = "Keep the historical discussion";
			historical.Original->Commit     = *core::parse_git_commit_oid("d7d2f5c3e8762bbddc4e9e3444aa21a2fa74c3b7");
			historical.Original->First.Line = 4U;
			historical.Original->Last.Line  = 5U;
			fixtureDraft.Stops.insert(fixtureDraft.Stops.begin() + 1, historical);
			fixtureDraft.LastStopId = 3;
			++fixtureDraft.Revision;
			shutdown(*application);
			application.reset();
			{
				auto store = adapters::sqlite::make_review_tour_store(*dataRoot, fixtureDraft.Owner.Profile);
				expect(store->save(fixtureDraft, expected, { }).has_value(), "mixed fixture saves through ordinary store");
			}
			application = make();
			open(*application, cli);
			auto& mixedWindow = application->window();
			auto& mixedEditor = *mixedWindow.tour_editor();
			wait([&] { return mixedEditor.shown().Draft && mixedEditor.shown().Draft->Stops.size() == 3; }, "mixed fixture opens");
			select_file(mixedWindow, "review.cpp");
			mixedWindow.open_tour_tab();
			mixedWindow.tour_editor()->show_publication(true);
			mixedWindow.resize(1200, 760);
			mixedEditor.roadmap()->setCurrentIndex(mixedEditor.roadmap()->count() - 1);
			auto find = [&](const char* aName) { return mixedEditor.findChild<QPushButton*>(QString::fromUtf8(aName)); };
			accept_every_stop(mixedEditor);
			find("tourPreparePublication")->click();
			wait([&] { return mixedEditor.findChild<QPushButton*>(QStringLiteral("tourRepin3")); }, "repair remains the first offered option");
			// [[BPR-1992]]. No mode list: the plan chooses the mixed tour, says so with
			// the stop that forced it, and offers the repairs under Keep it to one review.
			expect(mixedEditor.findChild<QComboBox*>(QStringLiteral("tourPublicationMode")) == nullptr, "no mode list is offered");
			accept_every_stop(mixedEditor);
			find("tourPreparePublication")->click();
			wait([&] { return find("tourPublish")->isEnabled(); }, "the chosen mixed preview is publishable");
			auto* const form = mixedEditor.findChild<QLabel*>(QStringLiteral("tourPublicationForm"));
			expect(form->text().contains(QStringLiteral("Two stops go in one review. Stop 2 points at an earlier version of the code, so it is sent as a conversation comment.")), "the form sentence names the stop that forced the mixed tour");
			auto* const keep = find("tourKeepOneReview");
			expect(keep->isVisible(), "a mixed tour offers Keep it to one review instead");
			keep->click();
			QApplication::processEvents();
			expect(mixedEditor.findChild<QLabel*>(QStringLiteral("tourKeepOneReviewList"))->text().contains(QStringLiteral("Keep the historical discussion")) && find("tourPublish")->isEnabled(), "Keep it to one review lists the stop to move and changes nothing");
			keep->click();
			const auto preview = mixedEditor.publication_preview()->original_body();
			expect(preview.contains("non-atomic") && preview.contains("Stops outside Files changed:") && preview.contains("Stop 2: Keep the historical discussion") && preview.contains("one COMMENT submission"), "preview identifies exact outside-diff stops and visible sequence");
			expect(server->StagedWrites == 0, "mixed preview sends nothing");
			mixedEditor.outline()->setCurrentRow(1);
			QApplication::processEvents();
			expect(mixedEditor.publication_preview()->height() >= 160, "mixed plan retains a readable viewport");
			if (argc > 2) {
				expect(mixedWindow.grab().save(QString::fromUtf8(argv[2]) + "-mixed.png"), "mixed full-window render");
			}
			find("tourPublish")->click();
			wait([&] { return mixedEditor.findChild<QLabel*>(QStringLiteral("tourPublicationStatus"))->text().contains("Published:"); }, "mixed tour publishes");
			saved(mixedEditor);
			{
				const auto lock = std::scoped_lock{ server->Mutex };
				expect(server->StagedCreates == 1 && server->StagedSubmits == 1 && server->StagedComments.size() == 2 && server->CompatibilityComments.size() == 1 && server->StagedWrites == 6, "mixed route creates exactly one review and only its one conversation remainder");
				expect(server->StagedReview->Body.find("/files#r601") < server->StagedReview->Body.find("#issuecomment-701") && server->StagedReview->Body.find("#issuecomment-701") < server->StagedReview->Body.find("/files#r602"), "mixed overview follows original interleaved order");
				expect(server->CompatibilityComments.front().Body.contains("/files#r601") && server->CompatibilityComments.front().Body.contains("/files#r602"), "cross-kind previous and next use returned identities");
			}
			const auto original = *mixedEditor.shown().Draft;
			expect(original.Remote && original.Stops[1].Remote->Kind == core::tour_remote_kind::conversation_comment && original.Stops[2].Remote->DatabaseId == 602, "composed receipt binds one tour in route order");
			mixedEditor.outline()->setCurrentRow(1);
			mixedEditor.findChild<QAction*>(QStringLiteral("tourMoveUp"))->trigger();
			saved(mixedEditor);
			accept_every_stop(mixedEditor);
			find("tourPreparePublication")->click();
			expect(find("tourPublish")->isEnabled(), "mixed tour can later preview ordinary maintenance");
			find("tourPublish")->click();
			wait([&] { return mixedEditor.findChild<QLabel*>(QStringLiteral("tourPublicationStatus"))->text().contains("Published:"); }, "mixed maintenance completes");
			saved(mixedEditor);
			{
				const auto lock = std::scoped_lock{ server->Mutex };
				expect(server->StagedCreates == 1 && server->StagedSubmits == 1 && server->CompatibilityComments.size() == 1 && server->StagedWritePaths.back().ends_with("/reviews/501"), "maintenance retains all cross-kind identities and writes original overview last");
			}
			shutdown(*application);
			std::cout << "review-tour-publication:mixed:pass\n";
			return EXIT_SUCCESS;
		}
		if (mode == "repairs") {
			// Fixture preparation uses the same admitted store. The running
			// course below obtains all mapping/material itself through Git.
			auto       fixtureDraft                         = *editor.shown().Draft;
			const auto expected                             = fixtureDraft.Revision;
			fixtureDraft.Stops.front().Original->Commit     = *core::parse_git_commit_oid("d7d2f5c3e8762bbddc4e9e3444aa21a2fa74c3b7");
			fixtureDraft.Stops.front().Original->First.Line = 4U;
			fixtureDraft.Stops.front().Original->Last.Line  = 5U;
			fixtureDraft.Stops.back().Original->First.Line  = 1U;
			fixtureDraft.Stops.back().Original->Last.Line   = 1U;
			fixtureDraft.Stops.back().Title                 = "Inspect the off-hunk source";
			const auto ordinary                             = fixtureDraft.Stops.front();
			for (std::uint64_t number = 3U; number <= 10U; ++number) {
				auto stop             = ordinary;
				stop.Id               = core::tour_stop_id{ number };
				stop.Title            = "Explain valid destination " + std::to_string(number);
				stop.Original->Commit = fixtureDraft.Head;
				fixtureDraft.Stops.push_back(std::move(stop));
			}
			fixtureDraft.LastStopId = 10U;
			++fixtureDraft.Revision;
			shutdown(*application);
			application.reset();
			{
				auto store = adapters::sqlite::make_review_tour_store(*dataRoot, fixtureDraft.Owner.Profile);
				expect(store->save(fixtureDraft, expected, { }).has_value(), "repair fixture persists without a UI backdoor");
			}
			application = make();
			open(*application, cli);
			auto& repairedWindow = application->window();
			auto& repairedEditor = *repairedWindow.tour_editor();
			auto  find           = [&](const char* aName) -> QPushButton* {
				for (auto* control : repairedEditor.findChildren<QPushButton*>(QString::fromUtf8(aName))) {
					if (control->isVisible()) {
						return control;
					}
				}
				return nullptr;
			};
			wait([&] { return repairedEditor.shown().Draft && repairedEditor.shown().Draft->Stops.size() == 10U; }, "ten-stop saved fixture loads");
			select_file(repairedWindow, "review.cpp");
			repairedWindow.open_tour_tab();
			repairedWindow.tour_editor()->show_publication(true);
			repairedWindow.resize(1200, 760);
			accept_every_stop(repairedEditor);
			find("tourPreparePublication")->click();
			// [[BPR-1992]]. The plan carries the tour as it can; the moves that keep it
			// to one review are under Keep it to one review instead.
			wait([&] { return find("tourKeepOneReview") != nullptr; }, "the plan offers Keep it to one review instead");
			find("tourKeepOneReview")->click();
			wait([&] { return find("tourRepin1") && find("tourRelocate2"); }, "public preview reads exact historical mapping and off-hunk range");
			expect(repairedEditor.findChild<QLabel*>(QStringLiteral("tourRepairReason1"))->text().contains(QStringLiteral("byte-identical")), "historical exact reason is visible");
			expect(repairedEditor.findChild<QLabel*>(QStringLiteral("tourRepairReason2"))->text().contains(QStringLiteral("Outside")), "off-hunk reason is visible");
			auto* reason = repairedEditor.findChild<QLabel*>(QStringLiteral("tourRepairReason2"));
			expect(QMetaObject::invokeMethod(reason, "linkActivated", Q_ARG(QString, QStringLiteral("stop"))), "repair reason's public link activates");
			expect(repairedEditor.selected_stop() && repairedEditor.selected_stop()->Id == core::tour_stop_id{ 2U }, "reason selects the affected stop");
			repairedWindow.open_tour_tab();
			repairedWindow.tour_editor()->show_publication(true);
			QApplication::processEvents();
			if (argc > 2) {
				expect(repairedWindow.grab().save(QString::fromUtf8(argv[2]) + QStringLiteral("-repairs.png")), "per-stop full-window capture");
			}
			find("tourRepin1")->click();
			expect(repairedEditor.shown().Draft->Stops.front().Mapping == core::tour_mapping::author_selected && repairedEditor.shown().Draft->Stops.front().Body == ordinary.Body, "one re-pin preserves the explanation");
			QPushButton* relocate = nullptr;
			wait([&] {
				relocate = find("tourRelocate2");
				return relocate && relocate->isEnabled();
			},
				 "off-hunk relocation is available after re-pinning");
			relocate->click();
			auto* sourceText = repairedEditor.findChild<QPlainTextEdit*>(QStringLiteral("tourRepairSourceText"));
			expect(sourceText->isVisible() && sourceText->toPlainText().contains(QStringLiteral("secondary_line_3 = 0")), "nearest accepted context is previewed from exact Git material");
			expect(!repairedEditor.shown().Draft->Stops[1].Mapped, "preview changes no source");
			QApplication::processEvents();
			if (argc > 2) {
				expect(repairedWindow.grab().save(QString::fromUtf8(argv[2]) + QStringLiteral("-relocation.png")), "relocation source capture");
			}
			// Editing after preview invalidates its captured ordinary command.
			repairedEditor.findChild<QToolButton*>(QStringLiteral("tourStopEdit"))->click();
			repairedEditor.stop_title()->setPlainText(QStringLiteral("Inspect the off-hunk source carefully"));
			expect(!sourceText->isVisible(), "an intervening edit expires the source preview");
			repairedEditor.findChild<QPushButton*>(QStringLiteral("tourApplyRepair"))->click();
			expect(!repairedEditor.shown().Draft->Stops[1].Mapped, "expired preview cannot apply its captured source");
			QApplication::processEvents();
			find("tourRelocate2")->click();
			find("tourApplyRepair")->click();
			expect(repairedEditor.selected_stop() && repairedEditor.selected_stop()->Id == core::tour_stop_id{ 2U } && repairedEditor.shown().Draft->Stops[1].Mapped->First.Line == 2U, "apply keeps selection and clamps into three lines of context");
			repairedEditor.findChild<QAction*>(QStringLiteral("tourUndo"))->trigger();
			QApplication::processEvents();
			expect(!repairedEditor.shown().Draft->Stops[1].Mapped && find("tourRelocate2"), "ordinary Undo restores the blocker and re-plans");
			repairedEditor.findChild<QAction*>(QStringLiteral("tourRedo"))->trigger();
			expect(repairedEditor.shown().Draft->Stops[1].Mapped.has_value(), "ordinary Redo restores the repair");
			accept_every_stop(repairedEditor);
			find("tourPreparePublication")->click();
			wait([&] { return find("tourPublish")->isEnabled(); }, "both repairs re-plan as one review");
			const auto beforePublicationSnapshot = access::window_read_progress(*application).Snapshot;
			find("tourPublish")->click();
			wait([&] { return repairedEditor.findChild<QLabel*>(QStringLiteral("tourPublicationStatus"))->text().contains(QStringLiteral("Published:")); }, "repaired tour publishes");
			{
				const auto lock = std::scoped_lock{ server->Mutex };
				expect(server->StagedCreates == 1U && server->StagedSubmits == 1U && server->Submissions == 0U && server->StagedComments.size() == 10U && server->CompatibilityComments.empty(), "ten repaired stops publish in one COMMENT review with zero compatibility writes");
			}
			saved(repairedEditor);
			const auto published = *repairedEditor.shown().Draft;
			for (std::size_t i = 0; i < 2; ++i) {
				expect(!core::needs_tour_destination(published.Stops[i]), "published repairs are no longer pending retargets");
				expect(published.Stops[i].Original == fixtureDraft.Stops[i].Original && published.Stops[i].Mapped && published.Stops[i].Mapped->Blob, "publication preserves original and repaired byte identities");
				expect(published.Stops[i].Destination == core::publication_source(published.Stops[i]), "receipt retains the actual published source separately");
			}
			accept_every_stop(repairedEditor);
			wait([&] {
				const auto progress = access::window_read_progress(*application);
				return progress.Snapshot.has_value() && progress.Snapshot != beforePublicationSnapshot && !progress.Reading;
			},
				 "published pull request snapshot settles before maintenance preview");
			find("tourPreparePublication")->click();
			// The window may still be checking the receipt it just took; Preview is
			// pressed again until the publication accepts it.
			wait([&] {
				const auto done = repairedEditor.findChild<QLabel*>(QStringLiteral("tourPublicationStatus"))->text().contains("No published changes");
				if (!done && repairedEditor.findChild<QPushButton*>(QStringLiteral("tourPreparePublication"))->isEnabled()) {
					accept_every_stop(repairedEditor);
					repairedEditor.findChild<QPushButton*>(QStringLiteral("tourPreparePublication"))->click();
				}
				return done;
			},
				 "second preview of repaired tour completes");
			expect(!repairedEditor.findChild<QPushButton*>(QStringLiteral("tourPublish"))->isEnabled(), "second preview of repaired tour offers no duplicate destinations or writes");
			repairedEditor.outline()->setCurrentRow(0);
			repairedEditor.findChild<QToolButton*>(QStringLiteral("tourStopEdit"))->click();
			repairedEditor.stop_body()->setPlainText(QStringLiteral("A maintained explanation at the repaired source."));
			saved(repairedEditor);
			accept_every_stop(repairedEditor);
			find("tourPreparePublication")->click();
			expect(find("tourPublish")->isEnabled(), "repaired discussion supports an explicit text maintenance preview");
			find("tourPublish")->click();
			wait([&] { return repairedEditor.findChild<QLabel*>(QStringLiteral("tourPublicationStatus"))->text().startsWith("Published:"); }, "repaired source maintenance completes");
			saved(repairedEditor);
			{
				const auto lock = std::scoped_lock{ server->Mutex };
				expect(server->StagedWrites == 13U && server->StagedCreates == 1U && server->StagedSubmits == 1U && server->StagedComments.size() == 10U && server->CompatibilityComments.empty(), "text maintenance adds only one edit after twelve initial writes ([[BPR-2274]] no description write)");
				expect(server->StagedComments.front().Body.contains("A maintained explanation at the repaired source.") && server->StagedWritePaths.back().ends_with("/pulls/comments/601"), "maintenance edits the repaired discussion rather than replacing it");
			}
			for (std::size_t i = 0; i < published.Stops.size(); ++i) {
				expect(repairedEditor.shown().Draft->Stops[i].Remote == published.Stops[i].Remote && repairedEditor.shown().Draft->Stops[i].Original == published.Stops[i].Original && repairedEditor.shown().Draft->Stops[i].Mapped == published.Stops[i].Mapped, "maintenance preserves every original, repaired range and remote identity");
			}
			shutdown(*application);
			std::cout << "review-tour-publication:repairs:pass\n";
			return EXIT_SUCCESS;
		}
		if (mode == "manual") {
			editor.outline()->setCurrentRow(1);
			editor.findChild<QAction*>(QStringLiteral("tourMoveUp"))->trigger();
			saved(editor);
			expect(editor.shown().Draft->Stops.front().Title == "Use the retained source", "manual route reorder precedes publication");
			// BPR-1852 moved the draft state from summary text to the title chip.
			wait([&] {auto* chip=window.overview_page()->draft_chip();return chip && !chip->isHidden() && chip->accessibleName() == QStringLiteral("Draft pull request"); }, "actual provider snapshot renders draft PR status");
		}
		// [[BPR-2014]], RFC-BPR-0106. The author goes to each stop, whose code
		// shows, and accepts it there: publication requires every stop Accepted.
		{
			const auto ids = [&] {
				auto value = std::vector<core::tour_stop_id>{ };
				for (const auto& stop : editor.shown().Draft->Stops) {
					value.push_back(stop.Id);
				}
				return value;
			}();
			for (const auto id : ids) {
				editor.go_to_stop(id);
				QApplication::processEvents();
				if (editor.stop_view().Mode == core::tour_stop_view_mode::edit) {
					editor.save_stop_edit();
				} else if (editor.accept_button()->isVisible()) {
					editor.accept_button()->click();
				}
				saved(editor);
				const auto found = std::ranges::find(editor.shown().Draft->Stops, id, &core::tour_stop::Id);
				expect(found != editor.shown().Draft->Stops.end() && core::tour_stop_accepted(*editor.shown().Draft, *found), "the author accepts each stop where its code shows");
			}
		}
		editor.roadmap()->setCurrentIndex(editor.roadmap()->count() - 1);
		// [[BPR-2274]]. A tour is its stops: nothing offers to write the description.
		expect(editor.findChild<QCheckBox*>(QStringLiteral("tourDescriptionEdit")) == nullptr, "no description option");
		const bool describing = false;
		accept_every_stop(editor);
		button("tourPreparePublication")->click();
		if (mode == "unsupported") {
			// [[BPR-1992]], AC06. No form carries the tour on this connection: refused
			// before any write, naming the stops, the operation and both ways out.
			auto* const banner = editor.findChild<QWidget*>(QStringLiteral("tourPublicationBanner"));
			expect(!button("tourPublish")->isEnabled() && banner != nullptr && !banner->isHidden(), "unqualified batching cannot authorize publication; the refusal is a banner");
			const auto why = editor.findChild<QLabel*>(QStringLiteral("tourPublicationBannerWhy"))->text();
			expect(editor.findChild<QLabel*>(QStringLiteral("tourPublicationBannerTitle"))->text() == QStringLiteral("This connection cannot publish this tour") && why.contains(QStringLiteral("Stops 1 and 2 need review comments on their lines")) && why.contains(QStringLiteral("this connection cannot create them")), "the refusal names the stops and the operation");
			expect(editor.findChild<QLabel*>(QStringLiteral("tourPublicationBannerOnGitHub"))->text().startsWith(QStringLiteral("Nothing was sent.")) && button("tourBannerMoveStops") && button("tourBannerOtherConnection") && status->isHidden(), "both ways out, and never a status line");
			{
				std::scoped_lock lock{ server->Mutex };
				expect(server->StagedWrites == 0, "unsupported preview performs zero writes");
			}
			shutdown(*application);
			std::cout << "review-tour-publication:unsupported:pass\n";
			return EXIT_SUCCESS;
		}
		// A historical stop's source is read before its destination is planned.
		wait([&] { return button("tourPublish")->isEnabled(); }, "complete qualified route exposes Publish only after preview");
		if (mode == "compat") {
			expect(editor.findChild<QLabel*>(QStringLiteral("tourPublicationForm"))->text().contains(QStringLiteral("Every stop goes as its own conversation comment. Stops 1 and 2 point at an earlier version of the code, so no single review can carry the tour.")), "[[BPR-1992]]: the plan chose compatibility comments and says why");
		}
		if (argc > (cliMode ? 3 : 2)) {
			expect(window.grab().save(QString::fromUtf8(argv[cliMode ? 3 : 2])), "publication preview capture saved");
		}
		auto* preview = editor.publication_preview();
		expect(preview->original_body().contains("Actor:") && preview->original_body().contains("Head:"), "preview freezes identity");
		expect(preview->original_body().contains("The PR description will not be edited.") && !preview->original_body().contains("## Problem") && !preview->original_body().contains("Problem and Solution"), "[[BPR-2274]] the preview says the description is not edited");
		if (mode == "compat") {
			expect(preview->original_body().contains("non-atomic"), "explicit compatibility preview describes visible partial sequence");
		}
		{
			std::scoped_lock lock{ server->Mutex };
			expect(server->StagedWrites == 0 && server->Submissions == 0, "draft editing autosave navigation and preview perform zero remote writes");
			server->StagedConflict  = mode == "conflict";
			server->StagedBlockNext = mode == "stop";
		}
		if (mode == "compat" && !cliMode) {
			expect(window.review_submission_editor_view()->shown_projection().Controls.Authored, "compatibility course publishes as the pull request author");
			{
				const auto lock            = std::scoped_lock{ server->Mutex };
				server->TourFactoryFailure = application::review_mutation_failure::unavailable;
			}
			button("tourPublish")->click();
			wait([&] { return !button("tourStop")->isEnabled(); }, "factory refusal terminates");
			expect(status->text().contains("Publication could not start") && server->StagedWrites == 0U, "pre-provider refusal is actionable and sends nothing");
			{
				const auto lock = std::scoped_lock{ server->Mutex };
				server->TourFactoryFailure.reset();
			}
			for (const auto http : { 403, 429, 500, 200 }) {
				accept_every_stop(editor);
				button("tourPreparePublication")->click();
				wait([&] { return button("tourPublish")->isEnabled() || button("tourResume")->isEnabled(); }, "the compatibility preview is ready");
				{
					const auto lock                 = std::scoped_lock{ server->Mutex };
					server->StagedBaselineStatus    = http == 200 ? 0 : http;
					server->StagedMalformedBaseline = http == 200;
				}
				button("tourPublish")->click();
				wait([&] { return !button("tourStop")->isEnabled(); }, "baseline refusal terminates");
				expect(status->text().contains("Could not read existing pull request comments") && status->text().contains(QStringLiteral("HTTP %1").arg(http)) && status->text().contains("This attempt sent nothing") && server->StagedWrites == 0U, "actual baseline failure keeps its bounded status and zero-write truth");
				if (http == 403 && argc > 2) {
					window.open_tour_tab();
					window.tour_editor()->show_publication(true);
					QApplication::processEvents();
					expect(window.grab().save(QString::fromUtf8(argv[2]) + "-refused.png"), "baseline failure render saved");
				}
			}
			{
				const auto lock                 = std::scoped_lock{ server->Mutex };
				server->StagedBaselineStatus    = 0;
				server->StagedMalformedBaseline = false;
				server->StagedLargeBaseline     = true;
			}
			accept_every_stop(editor);
			button("tourPreparePublication")->click();
			wait([&] { return button("tourPublish")->isEnabled() || button("tourResume")->isEnabled(); }, "the compatibility preview is ready");
			for (const auto http : { 200, 403 }) {
				{
					const auto lock                 = std::scoped_lock{ server->Mutex };
					server->StagedBaselineStatus    = http == 200 ? 0 : http;
					server->StagedMalformedBaseline = http == 200;
					server->StagedFaultAtRead       = server->StagedBaselineReads + (http == 200 ? 2U : 1U);
				}
				button(http == 200 ? "tourPublish" : "tourResume")->click();
				wait([&] { return !button("tourStop")->isEnabled(); }, "failed verification read terminates");
				expect(status->text().contains("Could not check pull request comments") && status->text().contains(QStringLiteral("HTTP %1").arg(http)) && !status->text().contains("Publication conflict") && server->StagedWrites == 0U, "a malformed or denied second read is explained without inventing a remote change");
				if (http == 403 && argc > 2) {
					expect(window.grab().save(QString::fromUtf8(argv[2]) + "-verification-refused.png"), "verification failure render saved");
				}
				{
					const auto lock                 = std::scoped_lock{ server->Mutex };
					server->StagedBaselineStatus    = 0;
					server->StagedMalformedBaseline = false;
					server->StagedFaultAtRead       = 0U;
				}
				button("tourReconcile")->click();
				wait([&] { return !button("tourStop")->isEnabled(); }, "repaired verification is checked read-only");
				expect(server->StagedWrites == 0U, "Check status cannot publish the ready journal");
				accept_every_stop(editor);
				button("tourPreparePublication")->click();
				wait([&] { return button("tourPublish")->isEnabled() || button("tourResume")->isEnabled(); }, "the compatibility preview is ready");
				expect(button("tourResume")->isEnabled() && !button("tourPublish")->isEnabled(), "verification failure retains its exact journal for explicit Resume");
			}
		}
		if (cliMode) {
			cli.Strict->store(false);
			button("tourPublish")->click();
			expect(server->StagedWrites == 0U && status->text().contains(QStringLiteral("draft is kept")), "missing strict capability refuses tour without a popup or a write");
			cli.Strict->store(true);
		}
		if (cliMode) {
			for (const auto failure : { application::review_mutation_failure::credential_unavailable, application::review_mutation_failure::credential_tool_failed, application::review_mutation_failure::cancelled }) {
				{
					std::scoped_lock lock{ server->Mutex };
					server->CliAcquisitionFailure = failure;
				}
				button("tourPublish")->click();
				wait([&] { return !button("tourStop")->isEnabled() && status->text().contains(QStringLiteral("draft is kept")); }, "typed tour acquisition refusal retains private draft");
				expect(server->StagedWrites == 0U, "tour acquisition failure performs zero writes and keeps prose");
				if (failure != application::review_mutation_failure::cancelled) {
					expect(status->text().contains(QStringLiteral("octo-reviewer")) && status->text().contains(QStringLiteral("github.com")), "tour failure names its captured account and host");
				}
				accept_every_stop(editor);
				button("tourPreparePublication")->click();
			}
			{
				std::scoped_lock lock{ server->Mutex };
				server->CliAcquisitionFailure.reset();
			}
		}
		if (mode == "compat" && !cliMode) {
			const auto lock                 = std::scoped_lock{ server->Mutex };
			server->StagedMalformedBaseline = true;
			server->StagedFaultAtRead       = server->StagedBaselineReads + 2U;
		}
		if (mode == "home-open") {
			delay->RefreshMilliseconds = 4'000U;
		}
		// [[BPR-2628]]. The pull request is read again while the publication
		// is held: its identity check, then after its first write. Each
		// reread is accepted with the same account and pull request and
		// keeps the lease the running publication holds, which then runs
		// on to Published. Before the fix each reread revoked it and the
		// publication's next request was refused before it was sent.
		const auto rereadWhileHeld = [&](const std::size_t aHold, const char* aWhere) {
			wait([&] { const auto lock = std::scoped_lock{ server->Mutex }; return server->StagedBlocked && server->StagedHolds == aHold; }, aWhere);
			const auto before = access::window_read_progress(*application);
			expect(before.Lease != nullptr, "the window holds the publishing lease the running publication holds");
			expect(access::reread_pull_request(*application), "the pull request is read again mid-publication");
			wait([&] { const auto progress = access::window_read_progress(*application); return progress.Snapshot != before.Snapshot && !progress.Reading; }, "the mid-publication reread is accepted");
			expect(access::window_read_progress(*application).Lease == before.Lease, "a reread of the same pull request by the same account keeps the publication's lease");
			{
				const auto lock       = std::scoped_lock{ server->Mutex };
				server->StagedBlocked = false;
			}
			server->StagedWait.notify_all();
		};
		if (mode == "native" && !cliMode) {
			const auto lock            = std::scoped_lock{ server->Mutex };
			server->StagedHoldIdentity = true;
			server->StagedBlockNext    = true;
		}
		// [[BPR-2628]]. The window's lease is revoked, as a changed account
		// revokes it, just before the second write is admitted.
		auto revokedLease = application::review_mutation_transport{ };
		if (mode == "revoked") {
			revokedLease = access::window_read_progress(*application).Lease;
			expect(revokedLease != nullptr, "the window holds a publishing lease to revoke");
			const auto lock  = std::scoped_lock{ server->Mutex };
			server->Boundary = [revokedLease](const std::size_t aIndex, const std::string_view aAt) {
				if (aIndex == 1U && aAt == "prepared") {
					revokedLease->revoke();
				}
			};
		}
		button(mode == "compat" && !cliMode ? "tourResume" : "tourPublish")->click();
		// [[BPR-1782]]. From the press until GitHub answers, Publish reads as
		// working, names the captured plan's stages, and Stop stays.
		auto* working = editor.findChild<QWidget*>(QStringLiteral("tourPublicationWorking"));
		expect(working && button("tourPublish")->text() == QStringLiteral("Publishing\u2026") && !button("tourPublish")->isEnabled() && button("tourStop")->isEnabled() && !button("tourPreparePublication")->isEnabled(), "pressed Publish reads as working with Stop available");
		// [[BPR-1992]]. The plan's own steps, the first sending and the rest waiting
		// until GitHub confirms each; the head says the same count.
		const auto rows = editor.publication_steps()->row_texts();
		expect(!working->isHidden() && status->isHidden() && rows.size() >= 4 && rows.front().startsWith(QStringLiteral("Sending: ")) && rows.front().contains(mode == "compat" ? QStringLiteral("Stop 1, \u201cCapture the original\u201d, as a conversation comment") : QStringLiteral("Stops 1 and 2, in the pending review")) && rows.contains(QStringLiteral("Waiting: Links for stop 2")) && (!describing || rows.back() == QStringLiteral("Waiting: The description link")), "the checklist names the plan's own steps in order");
		expect(editor.head().State == core::tour_head_state::publishing && editor.head().Step == editor.publication_shown().Step && editor.head().Steps == editor.publication_shown().Total && editor.head().Steps == static_cast<std::size_t>(mode == "compat" ? (describing ? 6 : 5) : (describing ? 5 : 4)), "the head's count is the panel's");
		if (mode == "stop") {
			wait([&] {std::scoped_lock lock{server->Mutex};return server->StagedBlocked; }, "production session reaches first durable staged effect");
			expect(button("tourPublish")->text() == QStringLiteral("Publishing\u2026") && button("tourStop")->isEnabled() && !working->isHidden(), "working state holds while GitHub has not answered");
			// [[BPR-1992]]. The first write was authorized and is on its way: it is
			// the step sending, and nothing is marked sent before GitHub confirms it.
			wait([&] { return editor.publication_steps()->row_texts().size() >= 4 && editor.publication_steps()->row_texts().front().startsWith(QStringLiteral("Sending: ")); }, "the first step reads as sending");
			expect(std::ranges::none_of(editor.publication_steps()->row_texts(), [](const QString& aRow) { return aRow.startsWith(QStringLiteral("Sent: ")); }) && editor.head().State == core::tour_head_state::publishing && editor.head().Step == 1U, "nothing is sent until GitHub confirms it; the head is at step 1");
			if (argc > (cliMode ? 3 : 2)) {
				// The tour page, where the head's Details takes the author.
				button("tourHeadDetails")->click();
				QApplication::processEvents();
				expect(window.tour_tab_shown() && !working->isHidden(), "the tour's tab shows the working panel");
				expect(window.grab().save(QString::fromUtf8(argv[cliMode ? 3 : 2]) + "-working.png"), "in-flight publication capture saved");
			}
			button("tourStop")->click();
			wait([&] { return !button("tourStop")->isEnabled(); }, "Stop drains the active grouped grant");
			std::size_t before;
			{
				std::scoped_lock lock{ server->Mutex };
				before = server->StagedWrites;
				expect(before == 1, "Stop preserves one exact pending creation");
			}
			shutdown(*application);
			application.reset();
			application = make();
			open(*application, cli);
			auto& restored       = *application->window().tour_editor();
			auto* restoredStatus = restored.findChild<QLabel*>(QStringLiteral("tourPublicationStatus"));
			wait([&] { return restoredStatus->text().contains(QStringLiteral("Staged on GitHub")); }, "restarted real app reconciles pending review before Resume");
			// [[BPR-1991]]. The head says the publication stopped part-way, with Resume.
			expect(restored.head().State == core::tour_head_state::stopped && restored.head().Actions.front() == core::tour_head_action::resume && restored.head().Step == 2U && !restored.publication_banner()->isHidden() && restored.publication_banner()->title()->text() == QStringLiteral("Publishing stopped at step 2 of 4") && restored.publication_banner()->buttons().front()->text() == QStringLiteral("Resume"), "the restarted head says where publishing stopped, with Resume");
			{
				std::scoped_lock lock{ server->Mutex };
				expect(server->StagedWrites == before, "reopening and reconciliation emit zero writes");
			}
			auto* prepare = restored.findChild<QPushButton*>(QStringLiteral("tourPreparePublication"));
			prepare->click();
			auto* resume = restored.findChild<QPushButton*>(QStringLiteral("tourResume"));
			expect(resume->isEnabled(), "captured-plan preview authorizes explicit Resume control");
			if (!cliMode) {
				{
					const auto lock            = std::scoped_lock{ server->Mutex };
					server->TourFactoryFailure = application::review_mutation_failure::unavailable;
				}
				resume->click();
				wait([&] { return !restored.findChild<QPushButton*>(QStringLiteral("tourStop"))->isEnabled(); }, "resume factory refusal terminates");
				expect(restoredStatus->text().contains("Publication could not start") && server->StagedWrites == before, "resume failure sends nothing and retains staged prefix");
				{
					const auto lock = std::scoped_lock{ server->Mutex };
					server->TourFactoryFailure.reset();
				}
				prepare->click();
				expect(resume->isEnabled(), "pre-provider failure retains the original resumable journal state");
			}

			if (cliMode) {
				{
					std::scoped_lock lock{ server->Mutex };
					server->CliAcquisitionFailure = application::review_mutation_failure::credential_unavailable;
				}
				resume->click();
				wait([&] { return restoredStatus->text().startsWith(QStringLiteral("No further publication.")); }, "partial tour retains prior staged work when credential becomes unavailable");
				expect(server->StagedWrites == before && static_cast<bool>(restored.shown().Draft), "partial resume refusal performs zero new writes and retains draft");
				{
					std::scoped_lock lock{ server->Mutex };
					server->CliAcquisitionFailure.reset();
				}
				prepare->click();
				expect(resume->isEnabled(), "the retained original partial plan still permits explicit Resume after repreview");
			}
			resume->click();
			expect(resume->isEnabled() == false && restored.findChild<QPushButton*>(QStringLiteral("tourPublish"))->text() == QStringLiteral("Publishing\u2026") && restored.findChild<QPushButton*>(QStringLiteral("tourStop"))->isEnabled(), "Resume reads as working too");
			wait([&] { return restoredStatus->text().startsWith(QStringLiteral("Published:")); }, "Resume completes the original pending review");
			expect(restored.findChild<QPushButton*>(QStringLiteral("tourPublish"))->text() == QStringLiteral("Published") && !restoredStatus->isHidden() && restored.findChild<QLabel*>(QStringLiteral("tourPublicationLink"))->text().contains(QStringLiteral("#pullrequestreview-")), "resumed success says Published with where GitHub shows it");
			if (argc > (cliMode ? 3 : 2)) {
				application->window().open_tour_tab();
				application->window().tour_editor()->show_publication(true);
				QApplication::processEvents();
				expect(application->window().tour_tab_shown(), "the tour's tab shows the published state");
				expect(application->window().grab().save(QString::fromUtf8(argv[cliMode ? 3 : 2]) + "-done.png"), "published capture saved");
			}
		} else if (mode == "revoked") {
			// [[BPR-2628]]. Refused before it was sent; the banner and the
			// step's row say the connection was replaced.
			wait([&] { return !button("tourStop")->isEnabled(); }, "a revoked lease stops the publication");
			auto* const banner  = editor.publication_banner();
			const auto  stopped = editor.publication_steps()->row_texts();
			std::cout << "revoked-banner: " << banner->why()->text().toStdString() << "\nrevoked-row: " << (stopped.size() > 1 ? stopped[1].toStdString() : std::string{ }) << '\n';
			expect(!banner->isHidden() && banner->title()->text() == QStringLiteral("Publishing stopped at step 2 of 4") && banner->why()->text().contains(QStringLiteral("stopped: the publishing connection was replaced")) && !banner->why()->text().contains(QStringLiteral("not known")),
				   "the stopped banner names the replaced connection");
			expect(stopped.size() == 4 && stopped[0].startsWith(QStringLiteral("Sent: ")) && stopped[1].startsWith(QStringLiteral("Failed: ")) && stopped[1].endsWith(QStringLiteral("Connection replaced")),
				   "the refused step's row is failed with its reason");
			{
				const auto lock = std::scoped_lock{ server->Mutex };
				expect(server->StagedWrites == 1U, "nothing is sent on the revoked lease");
				server->Boundary = { };
			}
			// A reread takes a new lease, and Resume finishes the tour.
			const auto before = access::window_read_progress(*application);
			expect(access::reread_pull_request(*application), "the pull request is read again");
			wait([&] { const auto progress = access::window_read_progress(*application); return progress.Snapshot != before.Snapshot && !progress.Reading && progress.Lease != nullptr; }, "the reread takes a new publishing lease");
			expect(access::window_read_progress(*application).Lease != revokedLease, "the revoked lease is never used again");
			accept_every_stop(editor);
			button("tourPreparePublication")->click();
			wait([&] { return button("tourResume")->isEnabled(); }, "the stopped tour offers Resume");
			button("tourResume")->click();
			wait([&] { return status->text().startsWith(QStringLiteral("Published:")); }, "Resume on the new lease finishes the tour");
		} else if (mode == "conflict") {
			// [[BPR-2676]], [[BPR-2680]]. A review of the account's own already
			// pending on GitHub: found before anything is sent, and the banner
			// says what to do about it and offers to do it here.
			auto* const banner = editor.publication_banner();
			editor.show_publication(true);
			wait([&] { return banner->isVisibleTo(&editor) && banner->title()->text() == QStringLiteral("Submit or discard your unsent review to publish this tour") && banner->buttons().size() == 3U; }, "the banner leads with what to do, and offers three things");
			const auto said = banner->title()->text() + banner->why()->text() + banner->choices()->text() + banner->on_github()->text();
			std::cout << "leftover-banner: " << banner->title()->text().toStdString() << " | " << banner->why()->text().toStdString() << " | " << banner->choices()->text().toStdString() << " | " << banner->on_github()->text().toStdString() << '\n';
			expect(working->isHidden() && banner->why()->text() == QStringLiteral("You started a review of this pull request on GitHub and have not sent it. It holds 2 comments that only you can see. GitHub keeps one unsent review per person on a pull request, and a tour is published as a review."), "why says what the review holds and why it is in the way");
			expect(banner->choices()->isVisibleTo(&editor) && banner->choices()->text() == QStringLiteral("Submit posts its 2 comments for everyone to see, as a comment review with no approval and no request for changes. Discard deletes them. Either way the tour is published straight after."), "each choice says what it does");
			expect(banner->on_github()->text() == QStringLiteral("Nothing of the tour was sent. Your tour draft is kept.") && !said.contains(QStringLiteral("PRR_")) && !said.contains(QStringLiteral("99")), "nothing was sent, and no identifier is shown");
			auto texts = QStringList{ };
			for (const auto* const offered : banner->buttons()) {
				texts.push_back(offered->text());
			}
			expect(texts == QStringList{ QStringLiteral("Submit review and publish"), QStringLiteral("Discard review and publish\u2026"), QStringLiteral("Open my review on GitHub") }, "Submit, Discard and the way to it on GitHub are offered: " + texts.join(QStringLiteral(" | ")).toStdString());
			expect(button("tourPublish")->text() == QStringLiteral("Publish tour") && !button("tourStop")->isEnabled() && !button("tourReconcile")->isEnabled(), "nothing is working, and there is no status to check");
			{
				const auto lock = std::scoped_lock{ server->Mutex };
				expect(server->StagedWrites == 0 && server->LeftoverSubmits == 0U && server->LeftoverDiscards == 0U, "the pending review is found before any write and is not touched");
			}
			const auto capture = [&](const char* aSuffix) {
				if (argc > 2) {
					// The card's wrapped words settle over a few layout passes.
					for (auto pass = 0; pass < 8; ++pass) {
						QApplication::processEvents();
					}
					expect(application->window().grab().save(QString::fromUtf8(argv[2]) + QString::fromUtf8(aSuffix)), "leftover capture saved");
				}
			};
			capture("-banner.png");
			// Discard asks first, and says what is lost; Cancel deletes nothing.
			const auto ask = [&] {
				button("tourBannerDiscardPending")->click();
				auto* const question = editor.discard_pending_question();
				expect(question != nullptr && question->isVisible(), "Discard asks before anything is deleted");
				return question;
			};
			auto* question = ask();
			std::cout << "leftover-question: " << question->question().toStdString() << " | " << question->detail().replace(QLatin1Char{ '\n' }, QStringLiteral(" / ")).toStdString() << " | " << question->confirm_button()->text().toStdString() << '\n';
			expect(question->question() == QStringLiteral("Discard your unsent review and its 2 comments?") && question->confirm_button()->text() == QStringLiteral("Discard review and publish"), "the question counts what is deleted and its button says what follows");
			expect(question->detail().contains(QStringLiteral("\u201cnit: this name hides what it counts\u201d")) && question->detail().contains(QStringLiteral("\u201cWhy is the limit 8 here?\u201d")) && question->detail().endsWith(QStringLiteral("They are deleted from GitHub. Nobody else has seen them. The tour is published straight after. This cannot be undone.")), "it quotes the comments that are lost and says they cannot be brought back");
			expect(question->cancel_button()->isDefault() || question->cancel_button()->hasFocus(), "Cancel is under the keyboard");
			if (argc > 2) {
				QApplication::processEvents();
				expect(question->grab().save(QString::fromUtf8(argv[2]) + QStringLiteral("-question.png")), "question capture saved");
			}
			question->cancel_button()->click();
			QApplication::processEvents();
			{
				const auto lock = std::scoped_lock{ server->Mutex };
				expect(server->LeftoverDiscards == 0U && server->StagedConflict && !banner->isHidden(), "Cancel deletes nothing and the banner stays");
				server->RefuseLeftover = true;
			}
			// GitHub refuses once: the review is still there, and the banner says so.
			ask()->confirm_button()->click();
			wait([&] { return !banner->isHidden() && banner->why()->text().startsWith(QStringLiteral("GitHub refused to discard your review. It is still there.")) && banner->buttons().size() == 3U; }, "a refusal says the review is still there, and the choices are offered again");
			{
				const auto lock = std::scoped_lock{ server->Mutex };
				expect(server->LeftoverDiscards == 0U && server->StagedWrites == 0, "nothing was deleted or sent");
			}
			// Confirmed: the review is deleted and the same publication goes on.
			ask()->confirm_button()->click();
			expect(!working->isHidden() && banner->isHidden() && button("tourStop")->isEnabled() && editor.findChild<QLabel*>(QStringLiteral("tourPublicationWorkingTitle"))->text() == QStringLiteral("Discarding your unsent review\u2026"), "while it is discarded the panel says so, with Stop");
			capture("-discarding.png");
			wait([&] { return status->text().startsWith(QStringLiteral("Published:")); }, "the tour is published with no further press");
			expect(working->isHidden() && banner->isHidden() && button("tourPublish")->text() == QStringLiteral("Published"), "and reads as published");
			const auto lock = std::scoped_lock{ server->Mutex };
			expect(server->LeftoverDiscards == 1U && server->LeftoverSubmits == 0U && !server->StagedConflict, "the unsent review was deleted once and never submitted");
		} else {
			if (mode == "compat" && !cliMode) {
				wait([&] { return !button("tourStop")->isEnabled(); }, "post-write read failure terminates with its witness");
				expect(status->text().contains("result is still unknown") && status->text().contains("Could not check pull request comments") && !status->text().contains("This attempt sent nothing") && !status->text().contains("Publication conflict") && !button("tourResume")->isEnabled() && server->StagedWrites == 1U, "unknown UI keeps its failed read reason without authorizing a blind retry");
				{
					const auto lock                 = std::scoped_lock{ server->Mutex };
					server->StagedMalformedBaseline = false;
					server->StagedFaultAtRead       = 0U;
				}
				button("tourReconcile")->click();
				wait([&] { return !button("tourStop")->isEnabled(); }, "unknown compatibility receipt reconciles read-only");
				expect(server->StagedWrites == 1U, "unknown recovery never reposts the first comment");
				accept_every_stop(editor);
				button("tourPreparePublication")->click();
				wait([&] { return button("tourResume")->isEnabled(); }, "reconciled exact prefix permits explicit Resume");
				std::size_t holds = 0U;
				{
					const auto lock         = std::scoped_lock{ server->Mutex };
					server->StagedBlockNext = true;
					holds                   = server->StagedHolds;
				}
				button("tourResume")->click();
				rereadWhileHeld(holds + 1U, "the resumed compatibility tour is held after its next comment");
			}
			if (mode == "native" && !cliMode) {
				rereadWhileHeld(1U, "the native tour is held in its identity check");
				rereadWhileHeld(2U, "the native tour is held after its first write");
			}
			wait([&] { return status->text().startsWith(mode == "compat" ? QStringLiteral("Published as compatibility") : QStringLiteral("Published:")); }, "normal Publish reaches verified success");
			expect(working->isHidden() && !status->isHidden() && button("tourPublish")->text() == QStringLiteral("Published") && !button("tourStop")->isEnabled() && editor.findChild<QLabel*>(QStringLiteral("tourPublicationLink"))->text().contains(mode == "compat" ? QStringLiteral("#issuecomment-") : QStringLiteral("#pullrequestreview-")), "success says Published with where GitHub shows it");
		}
		{
			std::scoped_lock lock{ server->Mutex };
			if (mode == "compat") {
				expect(server->StagedCreates == 0 && server->StagedSubmits == 0 && server->CompatibilityComments.size() == 3 && server->StagedWrites == 5, "explicit compatibility emits three visible comments and two link edits, and [[BPR-2274]] no description");
			} else {
				expect(server->StagedCreates == 1 && server->StagedSubmits == 1 && server->StagedComments.size() == 2 && server->StagedWrites == (describing ? 5U : 4U), "native app submits exactly one review after two navigation patches");
				// [[BPR-1785]]. Each published stop says what to do when Next does not jump.
				for (const auto& comment : server->StagedComments) {
					const auto stop = core::map_tour_stop(comment.Body);
					expect(stop.Heading && comment.Body.substr(stop.Heading->Begin, stop.Heading->End - stop.Heading->Begin).starts_with("### PR Tour · "), "the comment published to GitHub is headed PR Tour");
					expect(stop.Footer && comment.Body.ends_with(")\n" + std::string{ core::tour_navigation_note } + "\n"), "each published stop carries the navigation note directly under its links");
				}
				// [[BPR-1996]], RFC-BPR-0100 AC06. A stop's references are
				// published as commit-pinned permalinks: inline a Markdown
				// link, alone on its line the bare permalink GitHub draws as a
				// snippet; one naming no file of the pull request as written.
				if (mode == "native") {
					const auto cited = std::ranges::find_if(server->StagedComments, [](const auto& aComment) { return aComment.Body.find("original decision") != std::string::npos; });
					expect(cited != server->StagedComments.end(), "the citing stop was published");
					const auto& body = cited->Body;
					std::cout << "tour-references-published: " << QString::fromStdString(body).replace(QLatin1Char('\n'), QStringLiteral(" | ")).toStdString() << '\n';
					expect(body.find("([`review.cpp:2-4`](https://github.com/") != std::string::npos && body.find("#L2-L4)") != std::string::npos, "the inline reference is a Markdown link to the commit-pinned permalink");
					expect(body.find("\n\nhttps://github.com/") != std::string::npos && body.find("secondary.cpp#L1-L3\n") != std::string::npos, "the reference alone on its line is the bare permalink");
					expect(body.find("Not in this change: elsewhere.cpp:9.") != std::string::npos, "a reference naming no file of the pull request is published as written");
				}
			}
			// [[BPR-1787]]. The brief is published in exactly one place.
			const auto& tourBody = mode == "compat" ? server->CompatibilityComments.back().Body : server->StagedReview->Body;
			expect(server->StagedDescription == originalTemplate, "[[BPR-2274]] the description is never written");
			expect(tourBody.starts_with(std::string{ core::tour_comment_lead } + "\n\n## Review tour") && !tourBody.contains("## Problem") && !tourBody.contains("## Solution"), "the tour comment is one line and the route");
		}

		// [[BPR-2088]], RFC-BPR-0105. An open asked from Home while the window
		// still refreshes the pull request after the tour's publication takes:
		// the refresh gives way to it, and the log says so. Before the fix the
		// core refused the open as a load in progress and nothing said it.
		if (mode == "home-open") {
			wait([&] { return window.github_status_text() == "Refreshing the pull request."; }, "the publication's refresh is under way");
			const auto refreshesBefore = delay->RefreshesSeen.load();
			window.choose_home(true);
			wait([&] { return window.showing_home(); }, "Home shows over the review");
			expect(window.github_status_text() == "Refreshing the pull request.", "the refresh is still under way on Home");
			window.home_open_bar()->setText(QStringLiteral("octo-org/review-repository#18"));
			expect(window.home_open_action()->isEnabled(), "Home's Open is offered while the window refreshes");
			window.home_open_action()->trigger();
			const auto opened = [&] {
				const auto& projection = window.overview_page()->projection();
				return window.github_status_text() == "Pull request ready." && projection.has_value() && projection->Number.value() == 18U;
			};
			if (!e2e::wait_until_plain(opened, e2e::default_queue_budget)) {
				const auto& projection = window.overview_page()->projection();
				std::cerr << "home-open: status=" << window.github_status_text() << " shown=" << (projection ? std::to_string(projection->Number.value()) : std::string{ "none" })
						  << " home=" << (window.showing_home() ? "yes" : "no") << " statusbar=" << window.statusBar()->currentMessage().toStdString()
						  << " notice=" << window.home_open_notice()->text().toStdString() << '\n';
				throw std::runtime_error{ "the open asked from Home during the refresh takes" };
			}
			expect(!window.showing_home(), "the opened pull request is shown");
			wait([&] { return tests::read_diagnostic_logs(*dataRoot).contains("cancel_cause=superseded"); }, "the log names the refresh the open superseded");
			std::cout << "home-open: refreshes seen " << refreshesBefore << " -> " << delay->RefreshesSeen.load() << '\n';
			shutdown(*application);
			std::cout << "review-tour-publication:home-open:pass\n";
			return EXIT_SUCCESS;
		}

		// [[BPR-2275]]. A website edit to a published stop, reconciled with a
		// local edit to the same stop. Before [[BPR-2274]] this course ran on
		// the Problem and Solution in the description.
		if (mode == "reconciliation" || mode == "held-read") {
			saved(editor);
			// [[BPR-2339]]. The publication's own reread settles before the
			// website's edits: a Refresh asked while it is under way is that
			// read, which began before them.
			wait([&] { return !access::window_read_progress(*application).Reading; }, "the publication's reread settles before the website's edits");
			const auto rootEntity = editor.shown().Draft->Remote->Entity;
			const auto stopOf     = [](const core::review_tour& aTour, const std::uint64_t aComment) -> const core::tour_stop* {
				const auto found = std::ranges::find_if(aTour.Stops, [aComment](const core::tour_stop& aStop) { return aStop.Remote && aStop.Remote->DatabaseId == aComment; });
				return found == aTour.Stops.end() ? nullptr : &*found;
			};
			const auto showComment = [&](qt::review_tour_editor& aEditor, const std::uint64_t aComment) {
				const auto& stops = aEditor.shown().Draft->Stops;
				for (std::size_t row = 0; row < stops.size(); ++row) {
					if (stops[row].Remote && stops[row].Remote->DatabaseId == aComment) {
						aEditor.outline()->setCurrentRow(static_cast<int>(row));
					}
				}
				QApplication::processEvents();
			};
			showComment(editor, 602);
			wait([&] { return editor.stop_title()->toPlainText() == QStringLiteral("Use the retained source"); }, "the second published stop is open");
			editor.stop_body()->setPlainText(QStringLiteral("Local overlapping stop."));
			saved(editor);
			{
				std::scoped_lock lock{ server->Mutex };
				for (auto& comment : server->StagedComments) {
					if (comment.Id == 602) {
						const auto at = comment.Body.find("Connect the explanation to the original decision.");
						expect(at != std::string::npos, "the second stop's comment holds its published explanation");
						comment.Body.replace(at, std::string{ "Connect the explanation to the original decision." }.size(), "Website overlapping stop.");
					} else if (comment.Id == 601) {
						comment.Body.insert(0, "Website raw prefix.\n\n");
					}
				}
				auto route = core::map_tour_markdown(server->StagedReview->Body).Lists.front();
				std::reverse(route.Entries.begin(), route.Entries.end());
				server->StagedReview->Body.replace(route.Source.Begin, route.Source.End - route.Source.Begin, *core::render_tour_index(route.Entries));
			}
			window.github_refresh_action()->trigger();
			wait([&] { return editor.shown().Draft && editor.shown().Draft->Conflicts.size() == 1; }, "website/local overlap arrives through real snapshot parser");
			expect(stopOf(*editor.shown().Draft, 602) != nullptr && stopOf(*editor.shown().Draft, 602)->Body == "Local overlapping stop.", "the conflict keeps the local stop text");
			expect(editor.shown().Draft->Stops.front().Remote->DatabaseId == 602 && editor.shown().Draft->Stops.back().Baseline->Raw.starts_with("Website raw prefix."), "website index reorders stable comments and raw prefix survives");
			expect(editor.shown().Draft->HasPriorObservation && !editor.shown().Draft->ObservedChanges.empty() && editor.findChild<QLabel*>(QStringLiteral("tourRevisionChanges"))->text().contains("Reordered"), "actual website observation exposes retained revision differences");
			const auto beforeNavigation = access::review_mutation_evidence(*application);
			editor.findChild<QPushButton*>(QStringLiteral("tourNextChanged"))->click();
			expect(editor.selected_stop() != nullptr, "changed-stop action navigates actual outline");
			const auto afterNavigation = access::review_mutation_evidence(*application);
			expect(beforeNavigation.Submissions == afterNavigation.Submissions && beforeNavigation.Resolutions == afterNavigation.Resolutions && !access::review_ledger_receipt_present(*application), "changed-stop navigation has no review-status effect");
			showComment(editor, 602);
			wait([&] { const auto* conflict = editor.findChild<QPlainTextEdit*>(QStringLiteral("tourConflict")); return conflict != nullptr && conflict->toPlainText().contains("Website overlapping stop."); }, "editor exposes the exact remote conflict version");
			saved(editor);
			window.resize(1440, 1000);
			QApplication::processEvents();
			if (argc > 2) {
				expect(window.grab().save(QString::fromUtf8(argv[2]) + "-conflict.png"), "actual B/L/R conflict capture saved");
			}
			if (argc > 3 && std::string_view{ argv[3] } == "--attended") {
				window.resize(1440, 1000);
				window.setWindowTitle(QStringLiteral("Review tour conflict — synthetic website — close to finish"));
				QApplication::setQuitOnLastWindowClosed(true);
				QTimer::singleShot(30 * 60 * 1000, &qtApplication, &QApplication::quit);
				std::cout << "review-tour-conflict-attended:ready\n"
						  << std::flush;
				const auto result = QApplication::exec();
				shutdown(*application);
				return result;
			}
			shutdown(*application);
			application.reset();
			application = make();
			open(*application, cli);
			auto& restored = *application->window().tour_editor();
			wait([&] { return restored.shown().Draft && restored.shown().Draft->Conflicts.size() == 1; }, "unresolved B/L/R conflict survives real application restart");
			showComment(restored, 602);
			wait([&] { return restored.findChild<QPushButton*>(QStringLiteral("tourKeepLocalConflict")) != nullptr; }, "the conflicting stop offers Keep local");
			restored.findChild<QPushButton*>(QStringLiteral("tourKeepLocalConflict"))->click();
			saved(restored);
			// A published stop's text is the comment's narrative span, blank
			// lines around it included; only the words are compared.
			expect(restored.shown().Draft->Conflicts.empty() && stopOf(*restored.shown().Draft, 602)->Body.contains("Local overlapping stop.") && !stopOf(*restored.shown().Draft, 602)->Body.contains("Website overlapping stop."), "explicit local choice retains desired text");
			application->window().github_refresh_action()->trigger();
			wait([&] { return restored.shown().Draft && !restored.shown().Draft->RemoteStale; }, "resolved versions require fresh website observation");
			saved(restored);
			expect(access::agent_invocation_evidence(*application).AgentProcessLauncherInvocations == 0, "refresh and conflict choice invoke no AI");
			shutdown(*application);
			application.reset();
			currentDataRoot = e2e::private_data_root(coldData);
			expect(currentDataRoot.has_value(), "clean private profile admitted");
			application = make();
			open(*application, cli);
			auto& cold    = *application->window().tour_editor();
			auto* choices = cold.findChild<QComboBox*>(QStringLiteral("tourImportChoices"));
			wait([&] { return choices->count() > 0; }, "clean profile discovers the actual shared published index");
			int selected = -1;
			for (int i = 0; i < choices->count(); ++i) {
				if (choices->itemData(i).toString() == QString::fromStdString(rootEntity) && !choices->itemText(i).contains(QString::fromStdString(rootEntity))) {
					selected = i;
				}
			}
			expect(selected >= 0, "cold profile selects exact published root");
			choices->setCurrentIndex(selected);
			cold.findChild<QPushButton*>(QStringLiteral("tourImport"))->click();
			wait([&] { return cold.shown().Draft && cold.shown().Draft->Remote; }, "explicit cold import fills editors");
			const auto* const website = stopOf(*cold.shown().Draft, 602);
			expect(website != nullptr && website->Body.contains("Website overlapping stop.") && !website->Body.contains("Local overlapping stop.") && cold.shown().Draft->Stops.front().Remote->DatabaseId == 602, "cold import uses website truth and authoritative route");
			expect(!cold.shown().Draft->HasPriorObservation && cold.shown().Draft->ObservedChanges.empty() && cold.findChild<QLabel*>(QStringLiteral("tourRevisionChanges"))->text().contains("No prior local"), "clean profile explicitly has unknown private tour history");
			expect(!cold.shown().Draft->Stops.front().Original && cold.shown().Draft->Stops.front().Destination && cold.shown().Draft->Stops.front().Preparation == core::tour_preparation::editing, "cold profile fabricates no private preparation provenance");
			saved(cold);
			expect(access::agent_invocation_evidence(*application).AgentProcessLauncherInvocations == 0, "cold reconstruction uses no inference");
			{
				std::scoped_lock lock{ server->Mutex };
				expect(server->StagedWrites == 4 && server->StagedCreates == 1 && server->StagedSubmits == 1, "refresh conflict resolution restart and cold import produce zero server mutations");
			}
			accept_every_stop(cold);
			cold.findChild<QPushButton*>(QStringLiteral("tourPreparePublication"))->click();
			expect(!cold.findChild<QPushButton*>(QStringLiteral("tourPublish"))->isEnabled(), "unchanged cold reimport cannot publish normalization edits");
			showComment(cold, 602);
			wait([&] { return cold.stop_title()->toPlainText() == QStringLiteral("Use the retained source"); }, "the cold profile opens the website-edited stop");
			if (cold.stop_view().Mode == core::tour_stop_view_mode::read) {
				cold.begin_stop_edit();
				QApplication::processEvents();
			}
			cold.stop_body()->setPlainText(QStringLiteral("Cold-profile deliberate revision."));
			saved(cold);
			std::string coldReview;
			{
				std::scoped_lock lock{ server->Mutex };
				coldReview = server->StagedReview->Body;
			}
			accept_every_stop(cold);
			cold.findChild<QPushButton*>(QStringLiteral("tourPreparePublication"))->click();
			expect(cold.publication_preview()->original_body().contains("The PR description will not be edited."), "the update preview says the description is left alone");
			expect(cold.findChild<QPushButton*>(QStringLiteral("tourPublish"))->isEnabled(), "cold-profile author can explicitly edit the existing tour");
			// [[BPR-2339]]. A read that began before the app's own publication
			// and lands after it: the fixture answers its review threads as
			// they stand, before the edit, and holds the read open across the
			// publication and a push. When it lands it is no observation of the
			// tour: the stop keeps its published words and the pushed head stays.
			if (mode == "held-read") {
				const auto pre             = cold.shown().Draft->ObservedHead.value_or(cold.shown().Draft->Head);
				delay->ThreadAnswersToHold = 1U;
				application->window().github_refresh_action()->trigger();
				wait([&] { return delay->ThreadAnswersHeld.load() == 1U; }, "a refresh is held over the website's text before the publication");
				cold.findChild<QPushButton*>(QStringLiteral("tourPublish"))->click();
				wait([&] { return cold.findChild<QLabel*>(QStringLiteral("tourPublicationStatus"))->text().startsWith("Published:"); }, "the cold-profile edit publishes while the older read is held");
				saved(cold);
				expect(stopOf(*cold.shown().Draft, 602) != nullptr && stopOf(*cold.shown().Draft, 602)->Body.contains("Cold-profile deliberate revision."), "the published stop holds its published words");
				// The reread the publication owes is held too, so what the
				// older read did is seen before anything newer lands.
				delay->ThreadAnswersToHold = 1U;
				expect(access::reaccept_fixture_revision(*application, true), "a push is accepted while the older read is held");
				wait([&] { return cold.shown().Draft && cold.shown().Draft->ObservedHead && *cold.shown().Draft->ObservedHead != pre; }, "the tour observes the pushed head");
				const auto pushedHead        = *cold.shown().Draft->ObservedHead;
				const auto heldFrom          = access::window_read_progress(*application).Snapshot;
				delay->ThreadAnswersReleased = 1U;
				wait([&] { return delay->ThreadAnswersHeld.load() == 2U && access::window_read_progress(*application).Snapshot != heldFrom; }, "the older read lands and the publication's reread starts after it");
				QApplication::processEvents();
				saved(cold);
				const auto* const kept     = stopOf(*cold.shown().Draft, 602);
				const auto        verdict  = kept ? core::decide_tour_stop_acceptance(*cold.shown().Draft, *kept) : core::tour_acceptance_decision{ };
				const auto        observed = cold.shown().Draft->ObservedHead;
				std::cout << "held read landed: observed=" << (observed ? std::string{ core::canonical_hex(*observed).view() } : std::string{ "none" }) << " pushed=" << core::canonical_hex(pushedHead).view()
						  << " body=[" << (kept ? kept->Body : std::string{ "-" }) << "] verdict=" << core::stable_name(verdict.State) << "/" << core::stable_name(verdict.Reason) << '\n';
				expect(observed == std::optional{ pushedHead }, "a read that began before the publication does not move the tour's observed head back");
				expect(kept != nullptr && kept->Body.contains("Cold-profile deliberate revision.") && !kept->Body.contains("Website overlapping stop.") && verdict.Reason != core::tour_acceptance_reason::text_changed,
					   "a read that began before the publication is no website edit of the stop");
				{
					std::scoped_lock lock{ server->Mutex };
					expect(server->StagedWrites == 5, "the held read and the push write nothing");
				}
				// The publication's own reread stays held; shutdown cancels it.
				shutdown(*application);
				std::cout << "review-tour-publication:held-read:pass\n";
				return EXIT_SUCCESS;
			}
			const auto beforePublicationSnapshot = access::window_read_progress(*application).Snapshot;
			cold.findChild<QPushButton*>(QStringLiteral("tourPublish"))->click();
			wait([&] { return cold.findChild<QLabel*>(QStringLiteral("tourPublicationStatus"))->text().startsWith("Published:"); }, "cold-profile stop update preserves imported actor and source binding");
			// The fixture's injected handoff leaves the server on its original head.
			// Finish the publication's real reread before injecting the push.
			wait([&] {
				const auto progress = access::window_read_progress(*application);
				return progress.Snapshot.has_value() && progress.Snapshot != beforePublicationSnapshot && !progress.Reading;
			},
				 "published cold-profile pull request snapshot settles before the push");
			saved(cold);
			{
				std::scoped_lock lock{ server->Mutex };
				const auto       edited = std::ranges::find_if(server->StagedComments, [](const auto& aComment) { return aComment.Id == 602; });
				expect(server->StagedWrites == 5 && server->StagedCreates == 1 && server->StagedSubmits == 1 && edited != server->StagedComments.end() && edited->Body.contains("Cold-profile deliberate revision.") && server->StagedWritePaths.back().ends_with("/pulls/comments/602"),
					   "one narrow cold-profile edit of the stop's comment keeps every comment identity");
				expect(server->StagedReview->Body == coldReview && server->StagedDescription == originalTemplate, "the tour comment and the description are unchanged");
			}
			const auto originalStops = cold.shown().Draft->Stops;
			const auto prePush       = cold.shown().Draft->ObservedHead.value_or(cold.shown().Draft->Head);
			expect(access::reaccept_fixture_revision(*application, true), "changed-head fixture enters actual accepted-revision path");
			// Keyed on the pushed head itself, as the sibling course is: an
			// observation of the head before the push is not the push.
			wait([&] { return cold.shown().Draft && cold.shown().Draft->ObservedHead && *cold.shown().Draft->ObservedHead != prePush && cold.shown().Draft->Stops.front().Preparation == core::tour_preparation::needs_attention; },
				 "changed head exposes explanation attention");
			cold.outline()->setCurrentRow(0);
			// [[BPR-2014]], RFC-BPR-0106. The stop was accepted before the push.
			// This fixture's second head is a new handoff with no readable
			// content, so the window cannot compare the accepted code with it:
			// the stop stays yellow, "not compared yet", and is never left
			// green on evidence nobody read.
			const auto decided = [&] { return core::decide_tour_stop_acceptance(*cold.shown().Draft, cold.shown().Draft->Stops.front()); };
			expect(originalStops.front().Acceptance.has_value(), "the stop was accepted before the push");
			cold.go_to_stop(cold.shown().Draft->Stops.front().Id);
			saved(cold);
			const auto& pushed     = cold.shown().Draft->Stops.front();
			const auto  uncompared = "an uncompared push leaves the stop Changed since accepted, not compared yet: " + std::string{ core::stable_name(decided().State) } + "/"
				+ std::string{ core::stable_name(decided().Reason) } + " title=[" + pushed.Title + "] accepted-title=[" + (pushed.Acceptance ? pushed.Acceptance->Title : std::string{ "-" })
				+ "] body=[" + pushed.Body + "] accepted-body=[" + (pushed.Acceptance ? pushed.Acceptance->Body : std::string{ "-" }) + "] head="
				+ std::string{ core::canonical_hex(cold.shown().Draft->Head).view() } + " observed="
				+ (cold.shown().Draft->ObservedHead ? std::string{ core::canonical_hex(*cold.shown().Draft->ObservedHead).view() } : std::string{ "none" })
				+ " preparation=" + std::to_string(static_cast<int>(pushed.Preparation)) + " material="
				+ (pushed.Acceptance && !pushed.Acceptance->Material.empty() ? std::string{ core::canonical_hex(pushed.Acceptance->Material.front().Range.Commit).view() } + "@"
						   + std::string{ core::canonical_hex(pushed.Acceptance->Material.front().CheckedAt).view() }
																			 : std::string{ "none" });
			expect(decided().State == core::tour_acceptance_state::changed && decided().Reason == core::tour_acceptance_reason::unchecked, uncompared.c_str());
			// The stop's Accept, which replaces the Head changed chip. Critical
			// review finding 3: pressed while its lines are not compared yet,
			// it keeps them to compare and is never green on unread evidence.
			cold.accept_stop(cold.shown().Draft->Stops.front().Id);
			saved(cold);
			const auto& kept = cold.shown().Draft->Stops.front();
			expect(decided().Reason == core::tour_acceptance_reason::unchecked && kept.Acceptance && std::ranges::any_of(kept.Acceptance->Material, [](const auto& aMaterial) { return !aMaterial.Reference; }),
				   "Accept while the stop's lines are not compared yet keeps them to compare");
			expect(kept.Remote == originalStops.front().Remote && kept.Destination == originalStops.front().Destination, "accepting preserves the original imported subject and comment");
			{
				std::scoped_lock lock{ server->Mutex };
				expect(server->StagedWrites == 5, "a new head and accepting a stop issue zero remote writes");
			}
		}

		if (mode == "maintenance" || mode == "manual") {
			saved(editor);
			{
				std::scoped_lock lock{ server->Mutex };
				auto             reply    = server->StagedComments.front();
				server->ReplyParents[699] = reply.Id;
				reply.Id                  = 699;
				reply.NodeId              = "reply699";
				reply.WebUrl              = reply.WebUrl.substr(0, reply.WebUrl.find('#')) + "#discussion_r699";
				reply.Body                = "Website reviewer discussion must survive.";
				reply.Reply               = true;
				server->StagedComments.push_back(reply);
				if (mode == "manual") {
					server->StagedComments.front().Body.insert(0, "Website explanation prefix.\n\n");
				}
			}
			if (mode == "manual") {
				shutdown(*application);
				application.reset();
				application = make();
				open(*application, cli);
			}
			auto&      activeWindow  = application->window();
			auto&      activeEditor  = *activeWindow.tour_editor();
			const auto activeButton  = [&](const char* aName) { return activeEditor.findChild<QPushButton*>(QString::fromUtf8(aName)); };
			auto*      activeStatus  = activeEditor.findChild<QLabel*>(QStringLiteral("tourPublicationStatus"));
			auto*      activePreview = activeEditor.publication_preview();
			if (mode == "manual") {
				wait([&] { return activeEditor.shown().Draft && activeEditor.shown().Draft->Stops.front().Baseline->Raw.starts_with("Website explanation prefix."); }, "reopened application adopts website text and raw stop bytes");
				saved(activeEditor);
				std::scoped_lock lock{ server->Mutex };
				expect(server->StagedWrites == 4, "website reopen remains read-only");
			}

			// [[BPR-2265]]. Two rereads that keep the pull request each renew
			// the window's publishing lease; the tour's Publish below still
			// reaches the server.
			for (auto round = 0; round < 2; ++round) {
				const auto snapshot = access::window_read_progress(*application).Snapshot;
				expect(access::reread_pull_request(*application), "the pull request is read again");
				wait([&] { const auto progress = access::window_read_progress(*application); return progress.Snapshot != snapshot && !progress.Reading; }, "the reread installs the pull request again, renewing the publishing lease");
			}
			activeEditor.outline()->setCurrentRow(1);
			activeEditor.findChild<QAction*>(QStringLiteral("tourMoveUp"))->trigger();
			saved(activeEditor);
			accept_every_stop(activeEditor);
			activeButton("tourPreparePublication")->click();
			expect(activeButton("tourPublish")->isEnabled(), "published reorder offers explicit update preview");
			expect(activePreview->original_body().contains("non-atomic"), "maintenance preview is honest about separate writes");
			activeButton("tourPublish")->click();
			wait([&] { return activeStatus->text().startsWith(QStringLiteral("Published:")); }, "published reorder completes");
			saved(activeEditor);
			{
				std::scoped_lock lock{ server->Mutex };
				expect(server->StagedWrites == 7 && server->StagedCreates == 1 && server->StagedSubmits == 1, "pure reorder only edits two bodies and original root");
				expect(server->StagedComments.size() == 3 && server->StagedComments.back().Body == "Website reviewer discussion must survive.", "replies retain identity and bytes");
				expect(server->StagedWritePaths.back().ends_with("/reviews/501"), "root update occurs last");
			}
			accept_every_stop(activeEditor);
			activeButton("tourPreparePublication")->click();
			expect(!activeButton("tourPublish")->isEnabled() && activeStatus->text().contains("No published changes"), "equal-body update offers no writes");
			select_file(activeWindow, "review.cpp");
			select_range(activeWindow, core::diff_side::right, 2, 4);
			activeWindow.add_tour_stop_action()->trigger();
			activeEditor.stop_title()->setPlainText("Later batch insertion");
			activeEditor.stop_body()->setPlainText("A later idea preserves the original discussion.");
			saved(activeEditor);
			// RFC-BPR-0133. Add tour stop from the code adds the stop at the
			// tour's end; moved up twice it leads the tour.
			activeEditor.findChild<QAction*>(QStringLiteral("tourMoveUp"))->trigger();
			saved(activeEditor);
			activeEditor.findChild<QAction*>(QStringLiteral("tourMoveUp"))->trigger();
			saved(activeEditor);
			expect(activeEditor.shown().Draft->Stops.front().Title == "Later batch insertion", "the later stop leads the tour");
			accept_every_stop(activeEditor);
			activeButton("tourPreparePublication")->click();
			expect(activeButton("tourPublish")->isEnabled(), "later insertion has an explicit publication preview");
			{
				std::scoped_lock lock{ server->Mutex };
				server->StagedBlockNext = true;
			}
			activeButton("tourPublish")->click();
			wait([&] {std::scoped_lock lock{server->Mutex};return server->StagedBlocked; }, "new batch creation reaches durable witness");
			activeButton("tourStop")->click();
			wait([&] { return !activeButton("tourStop")->isEnabled(); }, "maintenance stop drains effects");
			{
				std::scoped_lock lock{ server->Mutex };
				expect(server->StagedWrites == 8 && server->StagedCreates == 2, "new destination created once before interruption");
			}
			shutdown(*application);
			application.reset();
			application = make();
			open(*application, cli);
			auto& restored       = *application->window().tour_editor();
			auto* restoredStatus = restored.findChild<QLabel*>(QStringLiteral("tourPublicationStatus"));
			wait([&] { return restoredStatus->text().contains("Staged on GitHub"); }, "restart reconciles insertion read-only");
			{
				std::scoped_lock lock{ server->Mutex };
				expect(server->StagedWrites == 8, "restart does not resume writes");
			}
			accept_every_stop(restored);
			restored.findChild<QPushButton*>(QStringLiteral("tourPreparePublication"))->click();
			auto* resume = restored.findChild<QPushButton*>(QStringLiteral("tourResume"));
			expect(resume->isEnabled(), "captured maintenance can explicitly resume");
			resume->click();
			wait([&] { return restoredStatus->text().startsWith("Published:"); }, "maintenance resume finishes original index");
			saved(restored);
			{
				std::scoped_lock lock{ server->Mutex };
				expect(server->StagedCreates == 2 && server->StagedSubmits == 2 && server->StagedWrites == 13, "insertion creates one later batch then minimum navigation and original root edits");
				expect(server->PreviousReviews.size() == 1 && server->PreviousReviews.front().Body.contains("Later batch insertion") && server->StagedWritePaths.back().ends_with("/reviews/501"), "route spans reviews and original index remains authoritative");
				expect(std::ranges::any_of(server->PreviousComments, [](const auto& aC) { return aC.Id == 699 && aC.Body == "Website reviewer discussion must survive."; }), "interruption preserves existing reply");
			}
			auto&       restoredWindow = application->window();
			auto* const strip          = restoredWindow.document_tabs();
			const auto  source         = QStringLiteral("secondary.cpp");
			const auto  file           = core::file_identity_of("secondary.cpp");
			// Open the file's own tab through Review's visible Files drawer.
			// A comparison restored underneath Tour may have no file tab yet.
			auto step  = app::detail::course_modality_step{ };
			step.Needs = app::detail::course_surfaces{ .FilesDrawer = true };
			wait([&] { return access::enter_course_modality(*application, step) != app::detail::course_modality_result::pending; }, "the course enters Review");
			expect(step.Result == app::detail::course_modality_result::entered, "Review shows the Files drawer");
			auto* const files = restoredWindow.files_tree();
			wait([&] { return files->tree_model()->index_for_file(file).isValid(); }, "the secondary file is listed");
			select_file(restoredWindow, "secondary.cpp");
			const auto lastTab = [&] {
				const auto tab = std::ranges::max_element(strip->tabs(), { }, &qt::document_tab_presentation::Id);
				return tab == strip->tabs().end() ? core::document_tab_id{ } : tab->Id;
			}();
			{
				const auto menu = std::unique_ptr<QMenu>{ files->make_file_menu(files->tree_model()->index_for_file(file), &restoredWindow) };
				expect(menu != nullptr, "the secondary file has a menu");
				auto* const openTab = menu->findChild<QAction*>(QStringLiteral("filesTreeOpenInNewTab"));
				expect(openTab != nullptr && openTab->isEnabled(), "the file's menu can open a new tab");
				openTab->trigger();
			}
			std::optional<core::document_tab_id> fileTab;
			wait([&] {
				const auto tab = std::ranges::find_if(strip->tabs(), [&](const qt::document_tab_presentation& aTab) { return aTab.Id > lastTab && aTab.Path == source; });
				if (tab != strip->tabs().end()) {
					fileTab = tab->Id;
				}
				return fileTab.has_value();
			},
				 "the Files menu opens a new tab for the secondary file");
			// RFC-BPR-0133. The stop is written in the tour's tab; its new
			// lines are chosen in the code, whose menu offers them for the
			// stop being written and returns to the tab.
			restoredWindow.open_tour_tab();
			wait([&] { return restoredWindow.tour_tab_shown() && restored.mode() == qt::tour_editor_mode::document; }, "the tour's tab opens on the restored tour");
			restored.go_to_stop(restored.shown().Draft->Stops.front().Id);
			restored.begin_stop_edit();
			wait([&] { return restored.stop_being_written() == std::optional{ restored.shown().Draft->Stops.front().Id }; }, "the first stop is being written");
			const auto replacedId = restored.shown().Draft->Stops.front().Remote->DatabaseId;
			// The authored draft's file tab is one press back from the tour.
			// The comparison underneath can already hold this same file.
			auto* const bar   = strip->tab_bar();
			const auto  index = strip->index_of(*fileTab);
			expect(index && bar->isVisible() && bar->currentIndex() != *index, "the file's tab remains visible beside the tour");
			const auto centre = QPointF{ bar->tabRect(*index).center() };
			strip->scroll_area()->ensureVisible(centre.toPoint().x(), centre.toPoint().y());
			expect(strip->scroll_area()->viewport()->rect().contains(bar->mapTo(strip->scroll_area()->viewport(), centre.toPoint())),
				   "the selected file tab is in the visible strip");
			const auto global = bar->mapToGlobal(centre);
			auto       press  = QMouseEvent{ QEvent::MouseButtonPress, centre, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier };
			auto       lift   = QMouseEvent{ QEvent::MouseButtonRelease, centre, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier };
			QApplication::sendEvent(bar, &press);
			QApplication::sendEvent(bar, &lift);
			wait([&] {
				const auto* comparison = restoredWindow.comparison_surface();
				return !restoredWindow.tour_tab_shown() && restoredWindow.active_document_path() == source && comparison->isVisible()
					&& comparison->current_context() && comparison->current_context()->Key.File == file
					&& comparison->current_result() && comparison->current_semantic_index() && !comparison->geometry_pending();
			},
				 "the file's tab comes in front of the tour's");
			select_range(restoredWindow, core::diff_side::right, 1, 3);
			{
				auto* const surface = restoredWindow.comparison_surface();
				auto* const pane    = surface->right_pane();
				auto* const menu    = restoredWindow.code_context_menu(pane, pane->viewport()->mapFrom(surface, surface->line_rect(core::diff_side::right, 2U).center()));
				const auto  actions = menu->actions();
				const auto  use     = std::ranges::find_if(actions, [](const QAction* aAction) { return aAction->objectName() == QStringLiteral("useLinesForTourStopAction"); });
				expect(use != actions.end() && (*use)->text() == QStringLiteral("Use these lines for stop 1"), "the code's menu offers these lines for the stop being written");
				(*use)->trigger();
				delete menu;
			}
			wait([&] { return restoredWindow.tour_tab_shown(); }, "Use these lines returns to the tour's tab");
			restored.findChild<QPushButton*>(QStringLiteral("tourStopSave"))->click();
			QApplication::processEvents();
			saved(restored);
			accept_every_stop(restored);
			restored.findChild<QPushButton*>(QStringLiteral("tourPreparePublication"))->click();
			expect(restored.findChild<QPushButton*>(QStringLiteral("tourPublish"))->isEnabled(), "explicit source replacement can publish a new native subject");
			restored.findChild<QPushButton*>(QStringLiteral("tourPublish"))->click();
			wait([&] { return restoredStatus->text().startsWith("Published:"); }, "source replacement completes");
			saved(restored);
			{
				std::scoped_lock lock{ server->Mutex };
				expect(server->StagedCreates == 3 && server->StagedSubmits == 3 && server->StagedWrites == 19, "retarget creates only one replacement and minimal old-route edits");
				expect(std::ranges::any_of(server->PreviousComments, [replacedId](const auto& aC) { return aC.Id == replacedId && aC.Body.contains("replacement stop"); }) && server->StagedComments.front().Body.contains("original discussion"), "old and new immutable subjects visibly link without deleting discussion");
			}
			restored.outline()->setCurrentRow(2);
			restored.findChild<QAction*>(QStringLiteral("tourRemove"))->trigger();
			saved(restored);
			accept_every_stop(restored);
			restored.findChild<QPushButton*>(QStringLiteral("tourPreparePublication"))->click();
			restored.findChild<QPushButton*>(QStringLiteral("tourPublish"))->click();
			wait([&] { return restoredStatus->text().startsWith("Published:"); }, "replied-to retirement completes");
			saved(restored);
			{
				std::scoped_lock lock{ server->Mutex };
				expect(server->StagedWrites == 22 && server->StagedCreates == 3 && server->StagedSubmits == 3, "retirement edits membership/navigation without remote deletion");
				expect(std::ranges::any_of(server->PreviousComments, [](const auto& aC) { return aC.Id == 699 && aC.Body == "Website reviewer discussion must survive."; }), "retiring root comment preserves its website reply");
			}
			if (mode == "manual") {
				const auto completed = *restored.shown().Draft;
				expect(access::agent_invocation_evidence(*application).AgentProcessLauncherInvocations == 0 && !access::review_ledger_receipt_present(*application), "complete manual update has no AI or review receipt dependency");
				shutdown(*application);
				application.reset();
				currentDataRoot = e2e::private_data_root(coldData);
				expect(currentDataRoot.has_value(), "new clean profile admitted");
				application = make();
				open(*application, cli);
				auto& cold    = *application->window().tour_editor();
				auto* choices = cold.findChild<QComboBox*>(QStringLiteral("tourImportChoices"));
				wait([&] { return choices->count() > 0; }, "clean profile discovers shared website roots");
				int selected = -1;
				for (int i = 0; i < choices->count(); ++i) {
					if (choices->itemData(i).toString() == QString::fromStdString(completed.Remote->Entity) && !choices->itemText(i).contains(QString::fromStdString(completed.Remote->Entity))) {
						selected = i;
					}
				}
				expect(selected >= 0, "complete manual root survives across all batches");
				choices->setCurrentIndex(selected);
				cold.findChild<QPushButton*>(QStringLiteral("tourImport"))->click();
				wait([&] { return cold.shown().Draft && cold.shown().Draft->Remote && cold.shown().Draft->Stops.size() == completed.Stops.size(); }, "cold profile reconstructs complete maintained route");
				const auto imported = *cold.shown().Draft;
				for (std::size_t i = 0; i < completed.Stops.size(); ++i) {
					expect(imported.Stops[i].Remote->Entity == completed.Stops[i].Remote->Entity && imported.Stops[i].Baseline->Raw == completed.Stops[i].Baseline->Raw, "cold route preserves exact remote ids/order/bodies across batches");
				}
				expect(!imported.HasPriorObservation && imported.ObservedChanges.empty(), "cold profile uses shared brief and declares unknown private history");
				accept_every_stop(cold);
				cold.findChild<QPushButton*>(QStringLiteral("tourPreparePublication"))->click();
				expect(!cold.findChild<QPushButton*>(QStringLiteral("tourPublish"))->isEnabled(), "cold maintained route offers no normalization writes");
				cold.outline()->setCurrentRow(0);
				cold.trigger(qt::tour_editor_action::navigate_stop); // [[BPR-2013]] the file-and-lines link
				expect(access::agent_invocation_evidence(*application).AgentProcessLauncherInvocations == 0 && !access::review_ledger_receipt_present(*application), "cold import/navigation starts no AI or review receipt");
				if (argc > 2) {
					expect(application->window().grab().save(QString::fromUtf8(argv[2]) + "-cold.png"), "complete maintained cold route render");
				}
				saved(cold);
				std::scoped_lock lock{ server->Mutex };
				expect(server->StagedWrites == 22 && server->StagedCreates == 3 && server->StagedSubmits == 3 && server->DraftPullRequest && server->StagedDescription == originalTemplate, "independent server counts preserve draft status and website template through complete manual course");
			}
		}
		if ((mode == "native" || mode == "compat") && !cliMode) {
			saved(*application->window().tour_editor());
			shutdown(*application);
			application.reset();
			application = make();
			open(*application, cli);
			auto& restored = *application->window().tour_editor();
			wait([&] {const auto& draft=restored.shown().Draft;return draft && draft->Remote && draft->Stops.size()==2 && draft->Stops[0].Remote && draft->Stops[1].Remote; }, "completed publication attribution survives app restart");
			accept_every_stop(restored);
			restored.findChild<QPushButton*>(QStringLiteral("tourPreparePublication"))->click();
			expect(!restored.findChild<QPushButton*>(QStringLiteral("tourPublish"))->isEnabled(), "published draft cannot offer a duplicate publication");
			std::scoped_lock lock{ server->Mutex };
			expect(server->StagedWrites == (mode == "compat" ? 5 : 4), "completed restart and preview perform zero writes");
		}
		// [[BPR-2116]], RFC-BPR-0100 AC06. A tour update that edits a published
		// stop writes its references as a first publication does, and the
		// published baseline keeps the author's text, so a restart sees no
		// change.
		if (mode == "native" && !cliMode) {
			auto&      edited      = *application->window().tour_editor();
			const auto press       = [&](const char* aName) { return edited.findChild<QPushButton*>(QString::fromUtf8(aName)); };
			auto*      shownStatus = edited.findChild<QLabel*>(QStringLiteral("tourPublicationStatus"));
			edited.outline()->setCurrentRow(1);
			wait([&] { return edited.stop_title()->toPlainText() == QStringLiteral("Use the retained source"); }, "the citing published stop is open");
			edited.stop_body()->setPlainText(QStringLiteral("Edited after publishing (`review.cpp:3-4`).\n\nsecondary.cpp:2-3"));
			saved(edited);
			accept_every_stop(edited);
			press("tourPreparePublication")->click();
			expect(press("tourPublish")->isEnabled(), "an edited published stop offers an update");
			std::size_t before = 0U;
			{
				std::scoped_lock lock{ server->Mutex };
				before = server->StagedWrites;
			}
			press("tourPublish")->click();
			wait([&] { return shownStatus->text().startsWith(QStringLiteral("Published:")); }, "the update of an edited published stop completes");
			saved(edited);
			{
				std::scoped_lock lock{ server->Mutex };
				const auto       cited = std::ranges::find_if(server->StagedComments, [](const auto& aComment) { return aComment.Body.find("Edited after publishing") != std::string::npos; });
				expect(cited != server->StagedComments.end(), "the edited stop's comment was updated on GitHub");
				const auto& body = cited->Body;
				std::cout << "tour-references-updated: " << QString::fromStdString(body).replace(QLatin1Char('\n'), QStringLiteral(" | ")).toStdString() << '\n';
				expect(body.find("(`review.cpp:3-4`).") == std::string::npos, "the updated comment does not keep the reference as written");
				expect(body.find("([`review.cpp:3-4`](https://github.com/") != std::string::npos && body.find("#L3-L4)") != std::string::npos, "the updated inline reference is a Markdown link to the commit-pinned permalink");
				expect(body.find("\n\nhttps://github.com/") != std::string::npos && body.find("secondary.cpp#L2-L3\n") != std::string::npos, "the updated reference alone on its line is the bare permalink");
				expect(server->StagedWrites > before, "the update wrote to GitHub");
				before = server->StagedWrites;
			}
			expect(edited.shown().Draft && edited.shown().Draft->Stops.size() == 2U && edited.shown().Draft->Stops[1].Body == "Edited after publishing (`review.cpp:3-4`).\n\nsecondary.cpp:2-3", "the author's text stays as written");
			shutdown(*application);
			application.reset();
			application = make();
			open(*application, cli);
			auto& again = *application->window().tour_editor();
			wait([&] {const auto& draft=again.shown().Draft;return draft && draft->Remote && draft->Stops.size()==2 && draft->Stops[1].Remote && draft->Stops[1].Body.starts_with("Edited after publishing"); }, "the updated tour survives a restart");
			expect(core::tour_unpublished_changes(*again.shown().Draft) == 0U, "a restarted app sees the updated tour as unchanged");
			accept_every_stop(again);
			again.findChild<QPushButton*>(QStringLiteral("tourPreparePublication"))->click();
			expect(!again.findChild<QPushButton*>(QStringLiteral("tourPublish"))->isEnabled(), "a restarted app offers no update for the published edit");
			std::scoped_lock lock{ server->Mutex };
			expect(server->StagedWrites == before, "the restart and its preview write nothing");
		}
		if (mode == "compat" && !cliMode) {
			wait([&] { return tests::read_diagnostic_logs(*dataRoot).contains("tour_state=published"); }, "normal app diagnostic log contains publication terminal");
			const auto            logs = tests::read_diagnostic_logs(*dataRoot);
			std::set<std::string> attempts;
			bool                  verificationMalformed = false, verificationDenied = false;
			for (const auto& line : QString::fromStdString(logs).split('\n')) {
				const auto detail = QJsonDocument::fromJson(line.toUtf8()).object()["detail"].toString().toStdString();
				if (const auto diagnosis = core::parse_operation_diagnosis(detail); diagnosis && diagnosis->Tour && diagnosis->Tour->Attempt != "none") {
					attempts.insert(diagnosis->Tour->Attempt);
					if (diagnosis->Tour->Stage == core::tour_publication_stage::verification) {
						verificationMalformed = verificationMalformed || diagnosis->Failure == core::operation_failure::malformed_response;
						verificationDenied    = verificationDenied || (diagnosis->Failure == core::operation_failure::refused_by_server && diagnosis->Tour->HttpStatus == 403U);
					}
				}
			}
			expect(verificationMalformed && verificationDenied, "normal app logs preserve classified verification errors after baseline admission");
			expect(logs.contains("tour_state=outcome_unknown") && logs.contains("tour_stage=recovery"), "post-write failure and read-only recovery are retained in the same correlated trace");
			expect(attempts.size() == 1U && attempts.begin()->size() == 64U, "preview admission refusals wire operations and restart correlate to this exact authority/attempt");
			for (const auto stage : { "preview", "admission", "publish", "factory", "baseline_read", "list_issue_comments", "create_issue_comment", "update_issue_comment", "terminal" }) {
				expect(logs.contains(std::string{ "tour_stage=" } + stage), "normal logs retain every relevant lifecycle stage");
			}
			expect(logs.contains("failure=refused_by_server") && logs.contains("tour_http=403") && logs.contains("failure=malformed_response") && !logs.contains("Avoid losing the original explanation.") && !logs.contains(originalTemplate), "logs keep classified refusal but omit private prose");
			const auto exported = application::prepare_diagnostic_export(logs, core::release_maintenance_revision{ 1 }, { core::diagnostic_export_policy::anonymized }, { }, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
			expect(exported && exported->Bytes.contains("tour_stage=baseline_read") && exported->Bytes.contains("tour_state=published") && exported->Bytes.contains("tour_http=403") && !exported->Bytes.contains("Avoid losing the original explanation."), "product diagnostic export retains sanitized failure and success lifecycle");
		}
		if (mode == "stop" && !cliMode) {
			wait([&] { return tests::read_diagnostic_logs(*dataRoot).contains("tour_state=published"); }, "recovery terminal reaches normal app diagnostics");
			const auto logs     = tests::read_diagnostic_logs(*dataRoot);
			const auto exported = application::prepare_diagnostic_export(logs, core::release_maintenance_revision{ 1 }, { core::diagnostic_export_policy::anonymized }, { }, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
			expect(exported && exported->Bytes.contains("tour_stage=recovery") && exported->Bytes.contains("tour_stage=stop") && exported->Bytes.contains("tour_state=staged") && exported->Bytes.contains("tour_state=published"), "real diagnostic export retains Stop restart reconciliation explicit Resume and success");
		}
		cli.check();
		shutdown(*application);
		std::cout << "review-tour-publication:" << mode << ":pass\n";
		return EXIT_SUCCESS;
	} catch (const std::exception& error) {
		const auto evidence = access::evidence(*application);
		std::cerr << "read operation=" << evidence.LastReadOperation << " count=" << evidence.AccountReadCount << " recording-failure=" << evidence.RecordingFailure << "\n";
		std::cerr << "publication-status: " << application->window().tour_editor()->findChild<QLabel*>(QStringLiteral("tourPublicationStatus"))->text().toStdString() << "\n";
		std::cerr << "read-status: " << application->window().github_status_text() << " writes=" << server->StagedWrites << "\n";
		std::cerr << "review-tour-publication:fail " << error.what() << '\n';
		shutdown(*application);
		return EXIT_FAILURE;
	}
}
