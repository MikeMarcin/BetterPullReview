#include "../git_contract/windows_system_root.hpp"
#include "../sqlite_contract/scratch_root.hpp"
#include "../support/cut_controls.hpp"
#include "../support/fixture_shell.hpp"
#include "../support/row_colours.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "../workspace_contract/workspace_fixture.hpp"
#include "bpr/adapters/sqlite/storage_root.hpp"
#include "bpr/adapters/syntax/packaged_syntax_classifier.hpp"
#include "bpr/app/worker_executor.hpp"
#include "bpr/application/author_git_port.hpp"
#include "bpr/application/manual_executor.hpp"
#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/disclosure_button.hpp"
#include "bpr/qt/event_loop_executor.hpp"
#include "bpr/qt/files_tree.hpp"
#include "bpr/qt/local_changes_panel.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/overview_status_drawer.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"
#include "bpr/qt/source_find_bar.hpp"
#include "bpr/qt/source_search_panel.hpp"
#include "bpr/qt/suggestion_editor.hpp"
#include "bpr/qt/view_picker.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "local_draft_desktop.hpp"
#include "local_draft_open_diagnostic.hpp"

#include <QAbstractButton>
#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QElapsedTimer>
#include <QEvent>
#include <QGuiApplication>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScopeGuard>
#include <QStyleHints>
#include <QTabBar>
#include <QTabWidget>
#include <QThread>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>

/// \file
/// \brief The owner's redesign through the real workbench window and
/// composition on a real worktree (RFC-BPR-0108, 0113 and 0114 as amended;
/// owner 2026-11-13, "augment the real PR window, do not rebuild it"): a
/// local draft opens in the pull request window's own review surface (its
/// Files tree and Search tab, its diff viewer with syntax colours, Overview
/// and status bar) in author state, with Local Changes as a tab;
/// Check Again reads the "hosted" branch, a local bare repository the
/// worktree's own configuration names for GitHub's URL; Local Changes lists
/// Unstaged and Staged; Stage Change stages one change; the agent fills the
/// commit's subject and description and commits nothing; Commit N Files with
/// the one-time question; Push sends the branch, never forced; another
/// author's push turns the line red and refuses before anything runs; Edit
/// and Save write the file; Home shows the draft as one line. Renders are
/// written for the owner's look (native when run with BPR_NATIVE_LOOK=1).

namespace {
	using namespace bpr;
	using tests::expect;
	using tests::workspace_contract::git_runner;
	using tests::workspace_contract::read_file;
	using tests::workspace_contract::write_file;

	void settle(application::manual_executor& aLanes)
	{
		for (int round = 0; round < 10; ++round) {
			aLanes.drain();
			QApplication::processEvents();
		}
	}

	/// Settles until `aDone`, for work on a real thread (the agent's lane).
	template <typename TDone>
	void settle_until(application::manual_executor& aLanes, TDone aDone)
	{
		auto timer = QElapsedTimer{ };
		timer.start();
		while (!aDone() && timer.elapsed() < 20'000) {
			settle(aLanes);
			QThread::msleep(10);
		}
		settle(aLanes);
	}

	void capture(QWidget& aWidget, const QString& aName)
	{
		const auto directory = qEnvironmentVariable("BPR_LOCAL_DRAFT_RENDER_DIR");
		const auto image     = aWidget.grab().toImage();
		expect(!image.isNull(), "rendered window");
		if (!directory.isEmpty()) {
			QDir{ }.mkpath(directory);
			const auto scheme = qEnvironmentVariable("BPR_NATIVE_LOOK_SCHEME");
			expect(image.save(QDir{ directory }.filePath(aName + (scheme.isEmpty() ? QString{ } : QLatin1Char{ '-' } + scheme) + QStringLiteral(".png"))), "render saved");
		}
		std::cout << "RENDER " << aName.toStdString() << ' ' << image.width() << 'x' << image.height() << '\n';
		tests::expect_whole_controls(aWidget, aName.toStdString());
		tests::expect_rows_keep_colours(aWidget, aName.toStdString(), 0);
	}

	// [[BPR-2066]]. Answer the real question in its event loop, first
	// declining Push, then allowing Commit for this local draft.
	class git_question final : public QObject
	{
	public:
		unsigned Shown = 0U;

	private:
		auto eventFilter(QObject* aObject, QEvent* aEvent) -> bool override
		{
			if (aEvent->type() == QEvent::Show) {
				if (auto* const box = qobject_cast<QMessageBox*>(aObject); box != nullptr) {
					QTimer::singleShot(0, box, [this, box] {
						const tests::exit_on_failure inTheEventLoop;
						// macOS can omit the title. The body carries the permission and scope.
						expect(box->text().contains(QStringLiteral("Git hooks")) && box->text().contains(QStringLiteral("your Git configuration"))
								   && box->text().contains(QStringLiteral("this local draft")),
							   "the question names hooks, configuration and scope");
						expect(box->button(QMessageBox::Yes) != nullptr && box->button(QMessageBox::No) != nullptr, "the draft asks for explicit consent");
						expect(box->defaultButton() == box->button(QMessageBox::No), "the permission question defaults to No");
						++Shown;
						expect(Shown <= 2U, "the draft remembers consent after Yes");
						if (Shown == 1U) {
							capture(*box, QStringLiteral("local-changes-consent"));
						}
						box->button(Shown == 1U ? QMessageBox::No : QMessageBox::Yes)->click();
					});
				}
			}
			return false;
		}
	};

	auto tree_paths(QTreeWidget& aTree) -> QStringList
	{
		auto paths = QStringList{ };
		for (auto iterator = QTreeWidgetItemIterator{ &aTree }; *iterator != nullptr; ++iterator) {
			if (const auto path = (*iterator)->data(0, Qt::UserRole + 1).toString(); !path.isEmpty()) {
				paths << path;
			}
		}
		return paths;
	}

	auto item_of(QTreeWidget& aTree, const QString& aPath) -> QTreeWidgetItem*
	{
		for (auto iterator = QTreeWidgetItemIterator{ &aTree }; *iterator != nullptr; ++iterator) {
			if ((*iterator)->data(0, Qt::UserRole + 1).toString() == aPath) {
				return *iterator;
			}
		}
		return nullptr;
	}

	// A plain clone with one tracked edit and no branch commits, through the
	// same author worker used by the desktop. Candidate Refresh and staging
	// are separate from finding uncommitted files.
	void open_dirty_clone(const git_runner& aGit, const std::filesystem::path& aGitExecutable, const std::filesystem::path& aScratch, const std::filesystem::path& aHosted)
	{
		const auto     clone       = aScratch / "dirty-clone";
		auto           profileRoot = tests::sqlite_contract::scratch_root{ "local-draft-dirty-profile" };
		const auto     profile     = profileRoot.path() / "data";
		const auto     branch      = std::string{ "fix/dirty-clone" };
		constexpr auto url         = "https://github.com/bpr-fixtures/engine.git";
		aGit(aScratch, { "clone", "--quiet", "--branch", "main", aHosted.string(), clone.string() });
		aGit(clone, { "checkout", "--quiet", "-b", branch });
		aGit(clone, { "remote", "set-url", "origin", url });
		aGit(clone, { "config", "url." + aHosted.generic_string() + ".insteadOf", url });
		write_file(clone / "docs/addresses.md", "# Addresses\n\nAn address can include an IPv6 host.\n");
		expect(aGit.output(clone, { "status", "--porcelain", "--untracked-files=no" }, aScratch / "dirty-status.txt") == " M docs/addresses.md",
			   "the clone has precisely one unstaged tracked edit before Prepare Pull Request");

		auto effects   = app::worker_executor{ };
		auto decisions = qt::event_loop_executor{ };
		auto window    = qt::workbench_window{ };
		window.resize(1280, 800);
		window.show();
		expect(adapters::sqlite::create_storage_root_owner_private(profile), "create the private draft store root");
		auto       drafts = app::local_draft_desktop{ window, profile, aGitExecutable, tests::git_contract::windows_system_root(), effects, decisions };
		const auto stop   = qScopeGuard([&] {
			drafts.shutdown();
			effects.close_and_drain();
			QApplication::processEvents();
		});
		drafts.set_folder_chooser([chosen = QString::fromStdString(clone.generic_string())] { return chosen; });

		window.home_prepare_button()->click();
		auto&      page     = *window.local_draft();
		auto&      changes  = *page.local_changes();
		const auto idle     = [&] { return page.local_projection().Observed && page.local_projection().Running == application::local_changes_operation::none; };
		const auto diagnose = [&] {
			tests::end_to_end::print_local_draft_open(page.projection());
			const auto& local = page.local_projection();
			std::cout << "LOCAL_CHANGES active=" << local.Active << " observed=" << local.Observed << " running=" << application::name(local.Running)
					  << " failure=" << (local.Failure ? local.Failure->Message : std::string{ }) << '\n';
		};
		tests::wait_for_state(idle, "Author to finish listing the tracked edit", diagnose, 20'000);
		expect(window.showing_local_draft() && window.current_modality() == qt::review_modality::author && page.projection().Outcome == application::local_draft_open_outcome::created
				   && page.projection().Draft && idle() && !page.local_projection().Failure,
			   "Prepare Pull Request opens the new draft and completes the installed author-Git read");
		expect(!page.refresh_button()->isEnabled() && changes.pick(core::local_comparison::uncommitted)->text() == QStringLiteral("Uncommitted  1")
				   && tree_paths(*changes.unstaged()) == QStringList{ QStringLiteral("docs/addresses.md") },
			   "Author lists the dirty tracked file before checking GitHub or refreshing the candidate");
		expect(changes.commit_button()->text() == QStringLiteral("Commit 0 Files"), "the tracked edit is listed and stays unstaged");

		write_file(clone / "src/endpoint.cpp", read_file(clone / "src/endpoint.cpp") + "\n// An edit made after the draft opened.\n");
		expect(changes.push_button()->isEnabled() && changes.push_button()->text() == QStringLiteral("Check Again"), "Check Again is available in the dirty clone");
		changes.push_button()->click();
		tests::wait_for_state(idle, "Check Again to finish reading the worktree and hosted branch", diagnose, 20'000);
		expect(idle() && page.local_projection().Hosted.Observed && !page.local_projection().Failure
				   && changes.pick(core::local_comparison::uncommitted)->text() == QStringLiteral("Uncommitted  2")
				   && tree_paths(*changes.unstaged()).contains(QStringLiteral("src/endpoint.cpp")),
			   "Check Again notices the second tracked edit and observes the local stand-in for GitHub");

		page.close_button()->click();
		tests::wait_for_state([&] { return window.showing_home(); }, "close the dirty draft and return Home", 20'000);
		window.home_prepare_button()->click();
		tests::wait_for_state(idle, "the resumed draft to finish reading the worktree", diagnose, 20'000);
		expect(window.showing_local_draft() && page.projection().Outcome == application::local_draft_open_outcome::resumed && idle()
				   && changes.pick(core::local_comparison::uncommitted)->text() == QStringLiteral("Uncommitted  2"),
			   "reopening the folder resumes the draft with both uncommitted edits");

		changes.unstaged()->setCurrentItem(item_of(*changes.unstaged(), QStringLiteral("docs/addresses.md")));
		changes.stage_button()->click();
		changes.subject()->setText(QStringLiteral("Document IPv6 addresses"));
		tests::wait_for_state(idle, "Stage to finish reading the updated index", diagnose, 20'000);
		expect(idle() && changes.commit_button()->text() == QStringLiteral("Commit 1 File") && changes.commit_button()->isEnabled()
				   && tree_paths(*changes.staged()) == QStringList{ QStringLiteral("docs/addresses.md") },
			   "staging the displayed tracked edit readies exactly one file to commit");
		std::cout << "bpr-2603-dirty-clone:pass\n";
	}

	struct session
	{
		application::manual_executor                  Lanes;
		std::unique_ptr<qt::workbench_window>         Window;
		std::unique_ptr<app::local_draft_desktop>     Drafts;
		adapters::syntax::packaged_definition_catalog Definitions;

		session(const std::filesystem::path& aProfile, const std::filesystem::path& aGit, const QString& aChosen)
		{
			Window = std::make_unique<qt::workbench_window>();
			Window->resize(1280, 800);
			Window->show();
			Drafts = std::make_unique<app::local_draft_desktop>(*Window, aProfile, aGit, bpr::tests::git_contract::windows_system_root(), Lanes, Lanes, app::local_draft_syntax{ .Definitions = &Definitions, .Effects = &Lanes }, &Lanes);
			// The platform's scheme, as the application observes it, on the window and the panes.
			const auto scheme     = QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark ? core::os_color_scheme::dark : core::os_color_scheme::light;
			auto       appearance = qt::appearance_profile{ qt::default_appearance_settings(), { .Scheme = scheme } };
			appearance.apply_to(*Window);
			Window->comparison_surface()->adopt_appearance(appearance);
			Drafts->adopt_appearance(appearance);
			// As the composition routes it: the Search tab's gestures reach the draft's search.
			Window->set_pr_search_dispatch([this](const qt::source_find_gesture aGesture) { Drafts->search(static_cast<int>(aGesture)); });
			Window->set_local_draft_observer([this](const bool aShown) {
				if (aShown) {
					Drafts->attach_search();
				}
			});
			Drafts->set_folder_chooser([aChosen] { return aChosen; });
			settle(Lanes);
		}
		~session()
		{
			Drafts->shutdown();
			settle(Lanes);
		}
		session(const session&)                    = delete;
		auto operator=(const session&) -> session& = delete;
		session(session&&)                         = delete;
		auto operator=(session&&) -> session&      = delete;
	};
}

auto main(int aArgc, char** aArgv) -> int
try {
	// Keep the question in Qt so the course can exercise its real buttons offscreen.
	QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
	QApplication app{ aArgc, aArgv };
	const auto   git = tests::workspace_contract::git_from(aArgc, aArgv);
	if (!git || aArgc < 5) {
		std::cout << "local-draft-author-desktop-public-path:skipped (no Git)\n";
		return EXIT_SUCCESS;
	}
	const auto gitExecutable = std::filesystem::canonical(std::filesystem::path{ aArgv[2] });
	const auto script        = std::filesystem::path{ aArgv[4] };
	auto       profileRoot   = tests::sqlite_contract::scratch_root{ "local-draft-author-profile" };
	auto       scratchRoot   = tests::sqlite_contract::scratch_root{ "local-draft-author-worktrees" };
	const auto scratch       = std::filesystem::canonical(scratchRoot.path());
	const auto refused       = bpr::tests::run_fixture_script(script, scratch);
	expect(!refused, "the author-state fixture is made: " + refused.value_or(std::string{ }));
	const auto worktree = scratch / "engine";
	const auto hosted   = scratch / "hosted.git";
	open_dirty_clone(*git, gitExecutable, scratch, hosted);

	auto  s      = session{ profileRoot.path(), gitExecutable, QString::fromStdString(worktree.string()) };
	auto& window = *s.Window;
	window.home_prepare_button()->click();
	settle(s.Lanes);
	auto* const page    = window.local_draft();
	auto* const changes = page->local_changes();
	auto* const tabs    = window.file_search_tabs();
	auto* const viewer  = window.comparison_surface();
	// [[BPR-2196]]. A local draft opens in Author, the author's mode, on This
	// update (the Changes tab), with the picker's Edit.
	// [[BPR-2642]]. Files and Search stand beside it (the owner, 2026-12-15:
	// "I also seemingly don't have files or search in author anymore").
	expect(window.showing_local_draft() && page->projection().Draft && window.current_modality() == qt::review_modality::author,
		   "the local draft opens in the pull request window's own review surface, in Author");
	expect(window.local_changes_tab() > 1 && tabs->isTabVisible(window.local_changes_tab()) && tabs->currentIndex() == window.local_changes_tab()
			   && tabs->tabText(window.local_changes_tab()) == QStringLiteral("This update") && tabs->isTabVisible(0) && tabs->isTabVisible(1) && tabs->tabText(0) == QStringLiteral("Files")
			   && tabs->tabText(1) == QStringLiteral("Search"),
		   "Author's left drawer opens on This update, with Files and Search beside it");
	expect(window.review_view_picker()->author() && page->branch_button()->isVisible(), "author state: the branch and the picker's Edit");
	// Review is for reading again: the pull request's Files and Search, no Changes and no Edit.
	window.choose_modality(qt::review_modality::review, core::workbench_modality_entry::choose);
	settle(s.Lanes);
	expect(tabs->tabText(0) == QStringLiteral("Files") && tabs->tabText(1) == QStringLiteral("Search") && tabs->isTabVisible(0) && !tabs->isTabVisible(window.local_changes_tab())
			   && !window.review_view_picker()->author(),
		   "Review has the pull request's Files and Search tabs; Changes and Edit are Author's");
	expect(!page->working_disclosure()->isChecked() && !page->working()->isVisible(), "working files wait behind a disclosure");
	settle_until(s.Lanes, [&] { return page->projection().File && window.local_comparison() && viewer->current_result(); });
	expect(window.local_comparison() && viewer->current_result() && viewer->current_context() == window.local_comparison()->Context,
		   "the candidate's file is shown by the pull request's own diff viewer");
	settle_until(s.Lanes, [&] { return viewer->token_spans(core::diff_side::right) != nullptr; });
	expect(viewer->token_spans(core::diff_side::right) != nullptr, "the viewer colours the draft's code as it colours a pull request's");
	expect(page->local_projection().Observed && !page->local_projection().Hosted.Observed && changes->push_button()->text() == QStringLiteral("Check Again"),
		   "opening reads the worktree only; GitHub is not read yet");

	// Find in files: the pull request's Search tab over the candidate; a result opens in the viewer.
	auto* const findAction = window.findChild<QAction*>(QStringLiteral("sourceFilesAction"));
	expect(findAction != nullptr && findAction->isEnabled(), "Find in files is offered for the draft");
	findAction->trigger();
	settle(s.Lanes);
	auto* const search = window.pr_search();
	expect(tabs->currentWidget() == search && search->isVisible(), "it opens the Search tab");
	search->bar()->query_editor()->setPlainText(QStringLiteral("parse_port"));
	search->bar()->flush();
	settle_until(s.Lanes, [&] { return search->projection().Status != core::source_search_status::searching && search->projection().Summary.Matches > 0U; });
	expect(search->projection().Summary.Matches > 0U && search->projection().Scope && search->projection().Corpus, "the candidate's files are searched");
	capture(window, QStringLiteral("search"));
	const auto& matches = *search->projection().Matches;
	const auto  hit     = std::ranges::find_if(matches, [&](const application::source_search_match& aMatch) {
		const auto entry = std::ranges::find(search->projection().Corpus->Entries, aMatch.File, &application::source_corpus_entry::File);
		return entry != search->projection().Corpus->Entries.end() && entry->path() == "src/endpoint.cpp";
	});
	expect(hit != matches.end(), "a match in src/endpoint.cpp");
	search->Activate(static_cast<std::uint32_t>(std::distance(matches.begin(), hit)));
	settle_until(s.Lanes, [&] { return window.local_comparison() && window.local_comparison()->Path == "src/endpoint.cpp" && viewer->current_result(); });
	expect(window.local_comparison() && window.local_comparison()->Path == "src/endpoint.cpp", "a result opens its file in the viewer");
	tabs->setCurrentIndex(0);
	settle(s.Lanes);

	// Check Again reads the hosted branch through the author's Git.
	changes->push_button()->click();
	settle(s.Lanes);
	expect(page->local_projection().Hosted.Observed && page->local_projection().Hosted.Ahead == 2U && changes->push_state()->text() == QStringLiteral("2 ahead of GitHub"),
		   "2 ahead of GitHub");
	expect(page->branch_button()->text().contains(QStringLiteral("fix/port-parsing")) && page->branch_button()->text().contains(QStringLiteral("↑2")), "the branch says it is 2 ahead");
	expect(page->status_text(1, 3).contains(QStringLiteral("4 uncommitted, 2 to push")), "the status bar counts what GitHub lacks");
	capture(window, QStringLiteral("a-review"));
	window.choose_modality(qt::review_modality::overview);
	settle(s.Lanes);
	expect(window.overview_page()->isVisible() && window.overview_page()->status_drawer()->status_page() == nullptr && window.overview_page()->description_editable(),
		   "Overview is the pull request's: its description editable; the publish steps are Author's ([[BPR-2196]])");
	capture(window, QStringLiteral("a-overview"));
	window.choose_modality(qt::review_modality::author, core::workbench_modality_entry::choose);
	settle(s.Lanes);

	// This update: Unstaged over Staged.
	expect(tabs->currentIndex() == window.local_changes_tab(), "Author comes back to This update");
	expect(tree_paths(*changes->unstaged()) == QStringList{ QStringLiteral("NOTES.txt"), QStringLiteral("docs/addresses.md"), QStringLiteral("tests/net/endpoint_test.cpp") },
		   "Unstaged: the two edits and the untracked note");
	expect(tree_paths(*changes->staged()) == QStringList{ QStringLiteral("docs/ports.md") }, "Staged: the ports page");
	expect(changes->pick(core::local_comparison::uncommitted)->text() == QStringLiteral("Uncommitted  4") && changes->pick(core::local_comparison::not_pushed)->isEnabled(),
		   "the pick counts each comparison");

	// Stage Change: one change of the test file, from the code's menu.
	changes->unstaged()->setCurrentItem(item_of(*changes->unstaged(), QStringLiteral("tests/net/endpoint_test.cpp")));
	settle(s.Lanes);
	expect(window.local_comparison() && window.local_comparison()->Path == "tests/net/endpoint_test.cpp" && viewer->current_result(), "Local Changes' file is in the same viewer");
	const auto changeAction = [&](const std::size_t aBand, const QString& aName) -> QAction* {
		const auto& bands = page->local_projection().File->Bands;
		if (aBand >= bands.size() || !viewer->select_conversation_line(core::diff_side::right, bands[aBand].Shown.RightBegin)) {
			return nullptr;
		}
		auto* const menu = window.code_context_menu(nullptr, QPoint{ });
		for (auto* const action : menu->actions()) {
			if (action->objectName() == aName) {
				return action;
			}
		}
		return nullptr;
	};
	expect(page->local_projection().File->Bands.size() == 2U && changeAction(0U, QStringLiteral("localStageChangeAction")) != nullptr
			   && changeAction(1U, QStringLiteral("localStageChangeAction")) != nullptr,
		   "two changes, each with Stage Change on the code's menu");
	capture(window, QStringLiteral("local-changes-uncommitted"));

	// [[BPR-2508]]. The old push button is hidden. Use the branch menu,
	// which the window rebuilds on each accepted worktree observation.
	const auto branchPush = [&]() -> QAction* {
		auto* const branch = page->branch_button();
		expect(branch->isVisible() && branch->isEnabled() && branch->menu() != nullptr, "the author can open the branch menu");
		for (auto* const action : branch->menu()->actions()) {
			if (action->text() == QStringLiteral("Push") && action->isVisible()) {
				return action;
			}
		}
		return nullptr;
	};
	git_question consent;
	app.installEventFilter(&consent);
	const auto previousHead = git->output(hosted, { "rev-parse", "refs/heads/fix/port-parsing" }, scratch / "before.txt");
	expect(branchPush() && branchPush()->isEnabled(), "the branch menu offers Push while commits wait");
	branchPush()->trigger();
	settle(s.Lanes);
	expect(consent.Shown == 1U && page->local_projection().Declined && changes->banner()->isVisible()
			   && changes->banner()->text().contains(QStringLiteral(" commit")) && changes->banner()->text().contains(QStringLiteral(" push --no-follow-tags")),
		   "declining Push offers the named commit and push commands");
	expect(git->output(hosted, { "rev-parse", "refs/heads/fix/port-parsing" }, scratch / "declined.txt") == previousHead, "declining Push leaves the remote unchanged");
	capture(window, QStringLiteral("local-changes-declined"));

	changeAction(0U, QStringLiteral("localStageChangeAction"))->trigger();
	settle(s.Lanes);
	const auto cached = git->output(worktree, { "diff", "--cached", "-U0", "--", "tests/net/endpoint_test.cpp" }, scratch / "cached.txt");
	expect(cached.find("0080") != std::string::npos && cached.find("rejects what atoi") == std::string::npos, "Stage Change staged exactly the first change");
	expect(tree_paths(*changes->staged()).contains(QStringLiteral("tests/net/endpoint_test.cpp")) && tree_paths(*changes->unstaged()).contains(QStringLiteral("tests/net/endpoint_test.cpp")),
		   "a partly staged file is in both lists");
	expect(changeAction(0U, QStringLiteral("localUnstageChangeAction")) != nullptr, "the staged change offers Unstage Change");
	capture(window, QStringLiteral("local-changes-staged-change"));

	// The agent fills the commit: one fresh, tool-free run of the footer's agent.
	auto prompts = std::make_shared<std::vector<std::string>>();
	s.Drafts->set_agent(
		[prompts](const application::local_draft_agent_run& aRun, std::stop_token) {
			expect(aRun.Path == core::agent_run_path::local_commit_message && aRun.Instructions == "Write the commit message." && aRun.Handle.empty(),
				   "[[BPR-2138]] [[BPR-2140]] the commit message is a fresh run whose purpose text travels apart");
			prompts->push_back(aRun.Prompt);
			return application::local_draft_agent_answer{ .Answered = true, .Text = "Subject: Test leading zeros and document ports\n\nA port with leading zeros parses to its value." };
		},
		&s.Lanes,
		[] {
			return std::optional{ app::local_draft_desktop::agent_choice{
				.Identity = "scripted", .Name = "Claude (scripted)", .Profile = 0U, .CommitMessage = "Write the commit message." } };
		});
	settle(s.Lanes);
	expect(qt::agent_run_control(*changes->suggest_button()) && changes->suggest_button()->isEnabled(), "the agent's control wears the accent");
	expect(changes->suggest_button()->parentWidget() == changes->commit_button()->parentWidget()
			   && changes->suggest_button()->geometry().right() < changes->commit_button()->geometry().left()
			   && std::abs(changes->suggest_button()->geometry().center().y() - changes->commit_button()->geometry().center().y()) <= 4,
		   "the nib sits beside Commit, not the subject");
	changes->suggest_button()->click();
	settle_until(s.Lanes, [&] { return changes->subject()->text().contains(QStringLiteral("leading zeros")); });
	expect(changes->subject()->text() == QStringLiteral("Test leading zeros and document ports") && changes->description()->toPlainText() == QStringLiteral("A port with leading zeros parses to its value."),
		   "the suggestion fills subject and description");
	expect(prompts->size() == 1U && prompts->front().find("Write the commit message.") == std::string::npos && prompts->front().find("0080") != std::string::npos,
		   "the request is the staged diff; the purpose's text is its instructions");
	expect(git->output(worktree, { "rev-list", "--count", "HEAD" }, scratch / "count.txt") == "4", "a suggestion commits nothing");
	capture(window, QStringLiteral("local-changes-agent-message"));

	// Commit N Files, after the one-time question.
	expect(changes->commit_button()->text() == QStringLiteral("Commit 2 Files") && changes->commit_button()->isEnabled() && changes->amend()->isEnabled(), "Commit 2 Files; Amend offered");
	changes->commit_button()->click();
	settle(s.Lanes);
	expect(git->output(worktree, { "log", "-1", "--format=%s" }, scratch / "subject.txt") == "Test leading zeros and document ports", "committed with the edited suggestion");
	expect(page->local_projection().Status.Staged.empty() && tree_paths(*changes->unstaged()).contains(QStringLiteral("tests/net/endpoint_test.cpp")), "the unstaged change is as it was");
	expect(changes->push_state()->text() == QStringLiteral("3 ahead of GitHub"), "3 ahead");

	// Push: the branch to the hosted repository, never forced.
	expect(changes->command()->text().startsWith(QStringLiteral("git push --no-follow-tags https://github.com/bpr-fixtures/engine.git refs/heads/fix/port-parsing:refs/heads/fix/port-parsing")),
		   "the push line shows the push exactly as it runs");
	expect(branchPush() && branchPush()->isEnabled(), "the branch menu offers Push while commits wait");
	branchPush()->trigger();
	settle(s.Lanes);
	app.removeEventFilter(&consent);
	expect(consent.Shown == 2U && !page->local_projection().Declined, "allowing Commit covers the next Push on this draft");
	expect(git->output(hosted, { "rev-parse", "refs/heads/fix/port-parsing" }, scratch / "tip.txt") == git->output(worktree, { "rev-parse", "HEAD" }, scratch / "head.txt"),
		   "GitHub has the branch's head");
	expect(changes->push_state()->text() == QStringLiteral("Up to date with GitHub") && changes->push_button()->text() == QStringLiteral("Check Again") && !changes->amend()->isEnabled(),
		   "up to date: Check Again; Amend withdrawn");
	capture(window, QStringLiteral("local-changes-pushed"));

	// Another author pushes: the line turns red and Push is refused.
	const auto other = scratch / "other";
	(*git)(scratch, { "clone", "--quiet", "-b", "fix/port-parsing", hosted.string(), other.string() });
	write_file(other / "src/other.cpp", "int other;\n");
	(*git)(other, { "add", "-A" });
	(*git)(other, { "-c", "user.name=Other", "-c", "user.email=other@example.invalid", "commit", "--quiet", "-m", "Another author" });
	(*git)(other, { "push", "--quiet", "origin", "fix/port-parsing" });
	changes->push_button()->click(); // Check Again
	settle(s.Lanes);
	expect(page->local_projection().Push.State == core::local_push_state::unknown_tip && changes->push_button()->text() == QStringLiteral("Check Again")
			   && changes->banner()->isVisible() && changes->banner()->text().contains(QStringLiteral("has commits this branch does not")) && changes->banner()->text().contains(QStringLiteral("Nothing was sent; nothing is forced."))
			   && !changes->banner()->text().startsWith(QStringLiteral("Push refused")),
		   "BPR-2664: GitHub ahead with no push pressed is said as the branch's standing and its recovery, not as a refused push: red line, banner, Check Again");
	expect(branchPush() && !branchPush()->isEnabled(), "the branch menu refuses Push when GitHub has another commit");
	capture(window, QStringLiteral("local-changes-refused"));

	// Edit: the worktree's file, editable; Save writes it.
	changes->unstaged()->setCurrentItem(item_of(*changes->unstaged(), QStringLiteral("docs/addresses.md")));
	settle(s.Lanes);
	window.review_view_picker()->segment(qt::review_view::edit)->click();
	settle(s.Lanes);
	expect(page->editor()->isVisible() && QString::fromStdString(page->editor()->text()).contains(QStringLiteral("fails the whole address")), "Edit shows the file on disk");
	settle_until(s.Lanes, [&] { return page->editor()->syntax_lines() > 0U; });
	expect(page->editor()->syntax_lines() > 0U, "the Edit view has the panes' syntax colours");
	capture(window, QStringLiteral("edit-syntax"));
	// A file of the candidate opened another way updates the Edit pane.
	expect(window.open_local_file(QStringLiteral("src/endpoint.cpp")), "the candidate's file opens");
	settle(s.Lanes);
	expect(page->editor()->isVisible() && page->edit_path() == "src/endpoint.cpp" && QString::fromStdString(page->editor()->text()).contains(QStringLiteral("parse_port")),
		   "a file chosen in Files opens in the Edit pane");
	capture(window, QStringLiteral("edit-follows-files"));
	// RFC-BPR-0113 AC03 through the window: a file holding a NUL byte is
	// refused with that reason, and nothing of it is opened.
	expect(window.open_local_file(QStringLiteral("docs/diagram.bin")), "the binary file of the candidate opens");
	settle(s.Lanes);
	expect(page->edit_path() == "docs/diagram.bin" && page->edit_refusal() == QStringLiteral("it holds a NUL byte") && page->editor()->text().empty()
			   && !window.review_view_picker()->segment(qt::review_view::edit)->isEnabled()
			   && window.review_view_picker()->segment(qt::review_view::edit)->toolTip() == QStringLiteral("Not editable: it holds a NUL byte."),
		   "Edit refuses a NUL-bearing file with its reason: the icon dims and says why");
	capture(window, QStringLiteral("edit-not-editable"));
	tabs->setCurrentIndex(window.local_changes_tab());
	changes->unstaged()->setCurrentItem(item_of(*changes->unstaged(), QStringLiteral("docs/addresses.md")));
	settle(s.Lanes);
	expect(page->edit_path() == "docs/addresses.md", "and one chosen in Local Changes");
	page->editor()->set_text("# Addresses\n\nAn address is a host and a port.\n\nA port is 1 to 65535; anything else fails the whole address.\nIPv6 needs brackets.\n");
	if (page->editor()->Changed) {
		page->editor()->Changed();
	}
	settle(s.Lanes);
	expect(page->save_button()->isEnabled(), "an edit enables Save");
	capture(window, QStringLiteral("edit-not-saved"));
	settle_until(s.Lanes, [&] { return !page->projection().Busy; });
	const auto beforeSave = *page->projection().Draft;
	page->save_button()->click();
	settle(s.Lanes);
	expect(read_file(worktree / "docs/addresses.md").find("IPv6 needs brackets.") != std::string::npos && !page->save_button()->isEnabled(), "Save wrote the file");
	capture(window, QStringLiteral("edit-saved"));

	// RFC-BPR-0113 AC04. The save offers one refresh with the saved file
	// selected; until it is accepted the draft (its candidates, notes,
	// evidence and tour) is exactly as it was.
	settle_until(s.Lanes, [&] { return !page->projection().Busy && std::ranges::find(page->projection().Included, std::string{ "docs/addresses.md" }) != page->projection().Included.end(); });
	expect(std::ranges::find(page->projection().Included, std::string{ "docs/addresses.md" }) != page->projection().Included.end() && page->projection().RefreshOffered,
		   "after a save Refresh is offered with the saved file selected");
	expect(*page->projection().Draft == beforeSave, "before Refresh the draft, its candidates, notes, evidence and tour are unchanged");
	auto* refreshAction = static_cast<QAction*>(nullptr);
	for (auto* const action : page->candidates()->menu()->actions()) {
		if (action->objectName() == QStringLiteral("localDraftRefreshAction")) {
			refreshAction = action;
		}
	}
	expect(refreshAction != nullptr && refreshAction->isEnabled(), "the candidate menu's Refresh is enabled");
	refreshAction->trigger();
	settle_until(s.Lanes, [&] { return !page->projection().Busy && page->projection().Draft->Candidates.size() == beforeSave.Candidates.size() + 1U; });
	const auto& refreshed = *page->projection().Draft;
	expect(refreshed.Candidates.size() == beforeSave.Candidates.size() + 1U && std::equal(beforeSave.Candidates.begin(), beforeSave.Candidates.end(), refreshed.Candidates.begin()),
		   "Refresh records one successor and keeps the previous candidates");
	const auto& successor = refreshed.Candidates.back();
	const auto  saved     = std::ranges::find(successor.Changes, std::string{ "docs/addresses.md" }, &core::draft_path_change::Path);
	expect(saved != successor.Changes.end() && saved->Right && saved->Right->Origin == core::draft_material_origin::working
			   && std::string{ core::canonical_hex(saved->Right->Object).view() } == git->output(worktree, { "hash-object", "--", "docs/addresses.md" }, scratch / "saved-object.txt"),
		   "the successor holds the saved bytes");
	std::cout << "SAVE_THEN_REFRESH candidates " << beforeSave.Candidates.size() << " -> " << refreshed.Candidates.size() << '\n';

	// RFC-BPR-0113 AC05. Leaving the editor, the draft or the window with
	// unsaved edits asks first; Cancel stays, Discard writes nothing, Save writes and then leaves.
	auto asked  = std::make_shared<QStringList>();
	auto answer = std::make_shared<qt::unsaved_edits_answer>(qt::unsaved_edits_answer::cancel);
	page->set_unsaved_question([asked, answer](const QString& aName) {
		asked->push_back(aName);
		return *answer;
	});
	const auto onDisk = read_file(worktree / "docs/addresses.md");
	const auto edit   = [&] {
		page->editor()->set_text(onDisk + "Unsaved line.\n");
		if (page->editor()->Changed) {
			page->editor()->Changed();
		}
		settle(s.Lanes);
	};
	tabs->setCurrentIndex(window.local_changes_tab());
	settle(s.Lanes);
	edit();
	expect(page->unsaved_edits() && page->edit_path() == "docs/addresses.md", "an unsaved edit");
	changes->unstaged()->setCurrentItem(item_of(*changes->unstaged(), QStringLiteral("tests/net/endpoint_test.cpp")));
	settle(s.Lanes);
	expect(asked->size() == 1 && asked->back() == QStringLiteral("docs/addresses.md") && page->edit_path() == "docs/addresses.md" && page->unsaved_edits()
			   && page->editor()->text().ends_with("Unsaved line.\n"),
		   "another file asks first; Cancel keeps the file and its edits");
	expect(!window.may_leave() && asked->size() == 2 && page->unsaved_edits(), "closing the window or quitting asks first; Cancel keeps it open");
	page->close_button()->click();
	settle(s.Lanes);
	expect(asked->size() == 3 && window.showing_local_draft() && page->unsaved_edits(), "closing the draft asks first; Cancel stays in it");
	*answer = qt::unsaved_edits_answer::discard;
	changes->unstaged()->setCurrentItem(item_of(*changes->unstaged(), QStringLiteral("NOTES.txt")));
	settle(s.Lanes);
	expect(asked->size() == 4 && page->edit_path() == "NOTES.txt" && !page->unsaved_edits() && read_file(worktree / "docs/addresses.md") == onDisk,
		   "Discard opens the other file and writes nothing");
	expect(window.may_leave() && asked->size() == 4, "with nothing unsaved, leaving asks nothing");
	changes->unstaged()->setCurrentItem(item_of(*changes->unstaged(), QStringLiteral("docs/addresses.md")));
	settle(s.Lanes);
	edit();
	expect(window.may_leave() && asked->size() == 5 && !page->unsaved_edits() && read_file(worktree / "docs/addresses.md") == onDisk, "Discard on leaving the window writes nothing");
	// Save: the edit is written, then the other file opens.
	*answer = qt::unsaved_edits_answer::save;
	edit();
	changes->unstaged()->setCurrentItem(item_of(*changes->unstaged(), QStringLiteral("NOTES.txt")));
	settle(s.Lanes);
	settle_until(s.Lanes, [&] { return page->edit_path() == "NOTES.txt"; });
	expect(asked->size() == 6 && read_file(worktree / "docs/addresses.md") == onDisk + "Unsaved line.\n" && page->edit_path() == "NOTES.txt" && !page->unsaved_edits(),
		   "Save writes the edits, then the other file opens");
	write_file(worktree / "docs/addresses.md", onDisk);
	*answer = qt::unsaved_edits_answer::discard;
	changes->unstaged()->setCurrentItem(item_of(*changes->unstaged(), QStringLiteral("docs/addresses.md")));
	settle(s.Lanes);
	settle_until(s.Lanes, [&] { return page->edit_path() == "docs/addresses.md" && page->editor()->text() == onDisk; });

	// RFC-BPR-0113 AC02 through the window: a file changed on disk since it
	// was read is not overwritten; the author's text stays and Reload is offered.
	edit();
	write_file(worktree / "docs/addresses.md", onDisk + "Changed by another editor.\n");
	page->save_button()->click();
	settle(s.Lanes);
	expect(read_file(worktree / "docs/addresses.md") == onDisk + "Changed by another editor.\n" && page->editor()->text() == onDisk + "Unsaved line.\n"
			   && page->save_button()->accessibleName() == QStringLiteral("Reload") && page->save_button()->isEnabled() && page->unsaved_edits(),
		   "changed on disk: nothing written, the author's text kept, Reload offered");
	capture(window, QStringLiteral("edit-changed-on-disk"));
	page->save_button()->click();
	settle(s.Lanes);
	expect(page->editor()->text() == onDisk + "Changed by another editor.\n" && !page->unsaved_edits() && page->save_button()->accessibleName() == QStringLiteral("Save"),
		   "Reload reads the disk's text");
	write_file(worktree / "docs/addresses.md", onDisk);

	// Home: one line per draft, beside Prepare Pull Request… in the Open row.
	window.home_action()->trigger();
	settle(s.Lanes);
	expect(window.showing_home() && window.home_drafts_list()->count() == 1 && window.home_drafts_list()->item(0)->sizeHint().height() == 26, "Home 1: one 26 px line");
	capture(window, QStringLiteral("home-1"));
	std::cout << "local-draft-author-desktop-public-path:pass\n";
	return EXIT_SUCCESS;
} catch (const bpr::tests::expectation_failed&) {
	return bpr::tests::failing_exit();
} catch (const std::exception& aError) {
	std::cerr << "local-draft-author-desktop-public-path:fail " << aError.what() << '\n';
	return EXIT_FAILURE;
}
