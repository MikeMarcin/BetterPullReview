/// \file
/// \brief [[BPR-2673]]. Author's reveal, through the real window: the Files
/// tree's menu, This update's lists, a draft file's document tab and the
/// branch menu (the worktree folder) each offer it, named as the platform
/// names it, and send the file's worktree path (empty for the folder) to the
/// draft's host. The host is a stand-in that records the request; nothing is
/// shown and no process starts. A deleted file, a window on no worktree of the
/// author's, and a window whose host offers no reveal are offered none.

#include "../support/document_tab_stand_in.hpp"
#include "bpr/application/file_reveal.hpp"
#include "bpr/application/local_changes_host.hpp"
#include "bpr/application/local_draft_workbench.hpp"
#include "bpr/core/file_manager_reveal.hpp"
#include "bpr/core/local_changes.hpp"
#include "bpr/core/local_draft.hpp"
#include "bpr/core/local_presentation.hpp"
#include "bpr/qt/document_tab_strip.hpp"
#include "bpr/qt/files_tree.hpp"
#include "bpr/qt/local_changes_panel.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QAction>
#include <QApplication>
#include <QMenu>
#include <QStatusBar>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>

#include <cstdlib>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	[[nodiscard]] auto commit_oid(const char aDigit) -> core::git_commit_oid { return core::parse_git_commit_oid(std::string(40U, aDigit)).value(); }

	/// \brief A draft on `feature/search` in the author's own worktree, three files changed.
	[[nodiscard]] auto draft_projection() -> application::local_draft_workbench_projection
	{
		auto first                     = core::local_draft_candidate{ };
		first.Head                     = commit_oid('a');
		first.TargetTip                = commit_oid('b');
		first.Base                     = commit_oid('c');
		auto worktree                  = core::local_draft_worktree{ };
		worktree.Location              = "/work/engine";
		worktree.Repository            = { .Volume = 1, .ObjectLow = 10 };
		worktree.Worktree              = { .Volume = 1, .ObjectLow = 11 };
		auto target                    = core::chosen_target{ };
		target.Target.Remote           = "origin";
		target.Target.Repository.Host  = "ghe.example.test";
		target.Target.Repository.Owner = "acme";
		target.Target.Repository.Name  = "engine";
		target.Target.Branch           = "main";
		auto made                      = core::create_local_draft({ }, { std::string(32U, '1') }, worktree, "feature/search", target, { }, first, 100);
		expect(made.has_value(), "the draft is created");
		auto projected     = application::local_draft_workbench_projection{ };
		projected.Stage    = application::local_draft_stage::open;
		projected.Outcome  = application::local_draft_open_outcome::resumed;
		projected.Location = made->Worktree.Location;
		projected.Shown    = 1U;
		projected.Branch   = made->Branch;
		projected.Source   = core::source_state::branch;
		projected.Draft    = std::move(*made);
		for (const auto* const path : { "src/first.cpp", "src/second.cpp", "README.md" }) {
			projected.Draft->Candidates.back().Changes.push_back({ .Path = path });
		}
		return projected;
	}

	/// \brief The author's own worktree: one edited file and one deleted, unstaged.
	[[nodiscard]] auto worktree_changes(const bool aActive = true) -> application::local_changes_projection
	{
		auto local             = application::local_changes_projection{ };
		local.Active           = aActive;
		local.Observed         = true;
		local.Subject.Worktree = aActive ? "/work/engine" : "";
		local.Subject.Branch   = "feature/search";
		local.Status.Unstaged  = { { .Path = "src/first.cpp", .Status = core::local_file_status::modified, .Added = 2U },
								   { .Path = "src/old.cpp", .Status = core::local_file_status::deleted, .Removed = 4U } };
		return local;
	}

	[[nodiscard]] auto named(QMenu* const aMenu, const QString& aName) -> QAction*
	{
		if (aMenu == nullptr) {
			return nullptr;
		}
		for (auto* const action : aMenu->actions()) {
			if (action->objectName() == aName) {
				return action;
			}
		}
		return nullptr;
	}

	[[nodiscard]] auto row(QTreeWidget& aTree, const QString& aText) -> QTreeWidgetItem*
	{
		for (auto it = QTreeWidgetItemIterator{ &aTree }; *it != nullptr; ++it) {
			if ((*it)->text(0) == aText) {
				return *it;
			}
		}
		return nullptr;
	}

	struct course
	{
		qt::workbench_window                          Window;
		std::shared_ptr<core::document_tabs_state>    Tabs;
		application::local_draft_workbench_projection Projected = draft_projection();
		std::vector<std::string>                      Revealed;

		explicit course(const core::file_manager aManager, const bool aOffered = true)
		{
			Window.resize(1400, 860);
			Window.show();
			QApplication::processEvents();
			Tabs              = tests::stand_in_for_document_tabs(Window);
			auto dispatch     = qt::local_draft_dispatch{ };
			dispatch.OpenFile = [this](const std::string& aPath) {
				Projected.File = application::local_draft_file_view{ .Path = aPath };
				Window.present_local_draft(Projected);
			};
			if (aOffered) {
				dispatch.Reveal = [this](const std::string& aPath) { Revealed.push_back(aPath); };
			}
			dispatch.FileManager = aManager;
			Window.local_draft()->set_dispatch(dispatch);
			Window.show_local_draft(QStringLiteral("Search ranking"));
			Window.present_local_draft(Projected);
			Window.present_local_changes(worktree_changes());
			Window.choose_modality(qt::review_modality::author);
			QApplication::processEvents();
		}

		[[nodiscard]] auto files_menu(const char* const aPath) -> std::unique_ptr<QMenu>
		{
			const auto index = Window.files_tree()->tree_model()->index_for_file(core::local_presentation_file(Projected.Draft->Id.Value, aPath));
			expect(index.isValid(), std::string{ "Files lists " } + aPath);
			return std::unique_ptr<QMenu>{ Window.files_tree()->make_file_menu(index, &Window) };
		}
	};

	void each_platform_names_it_and_every_place_sends_the_path(const core::file_manager aManager, const QString& aWords)
	{
		auto       run   = course{ aManager };
		auto*      parts = run.Window.local_draft();
		const auto label = aWords.toStdString();

		// The branch menu: the worktree folder.
		auto* const branch = parts->branch_button();
		expect(branch->isVisibleTo(&run.Window), "Author shows the branch with its menu");
		auto* const folder = named(branch->menu(), QStringLiteral("localDraftRevealWorktree"));
		expect(folder != nullptr && folder->text() == aWords && folder->isEnabled(), "the branch menu offers " + label + " for the worktree folder");
		folder->trigger();
		expect(run.Revealed == std::vector<std::string>{ "" }, "it asks the host for the worktree folder: the empty path");

		// The Files tree's menu: the file.
		{
			const auto  menu   = run.files_menu("src/second.cpp");
			auto* const reveal = named(menu.get(), QStringLiteral("filesTreeReveal"));
			expect(reveal != nullptr && reveal->text() == aWords, "Files offers " + label + " for a file");
			const auto actions = menu->actions();
			const auto copy    = actions.indexOf(named(menu.get(), QStringLiteral("filesTreeCopyRelativePath")));
			expect(copy >= 0 && actions.indexOf(reveal) == copy + 1, "beside Copy Relative Path");
			reveal->trigger();
			expect(run.Revealed.back() == "src/second.cpp", "and sends the file's worktree path");
		}

		// This update: a listed file, and its folder; a deleted file is offered none.
		{
			auto* const tree = parts->local_changes()->unstaged();
			auto* const file = row(*tree, QStringLiteral("first.cpp"));
			expect(file != nullptr, "This update lists the edited file");
			const auto  menu   = std::unique_ptr<QMenu>{ parts->local_changes()->make_row_menu(file, tree) };
			auto* const reveal = named(menu.get(), QStringLiteral("localChangesReveal"));
			expect(reveal != nullptr && reveal->text() == aWords, "This update offers " + label + " for a file");
			reveal->trigger();
			expect(run.Revealed.back() == "src/first.cpp", "and sends its path");
			auto* const src          = row(*tree, QStringLiteral("src"));
			const auto  folderMenu   = std::unique_ptr<QMenu>{ parts->local_changes()->make_row_menu(src, tree) };
			auto* const folderReveal = named(folderMenu.get(), QStringLiteral("localChangesReveal"));
			expect(folderReveal != nullptr, "a folder row offers it too");
			folderReveal->trigger();
			expect(run.Revealed.back() == "src", "and sends the folder's path");
			auto* const gone = row(*tree, QStringLiteral("old.cpp"));
			expect(gone != nullptr && parts->local_changes()->make_row_menu(gone, tree) == nullptr, "a deleted file is not on disk: no menu");
		}

		// The file's document tab.
		{
			const auto index = run.Window.files_tree()->tree_model()->index_for_file(core::local_presentation_file(run.Projected.Draft->Id.Value, "README.md"));
			run.Window.files_tree()->setCurrentIndex(index);
			QApplication::processEvents();
			auto local = std::optional<qt::document_tab_presentation>{ };
			for (const auto& tab : run.Window.document_tabs()->tabs()) {
				if (tab.Local) {
					local = tab;
				}
			}
			expect(local.has_value() && local->Path == QStringLiteral("README.md"), "the file chosen has its tab");
			const auto  menu   = std::unique_ptr<QMenu>{ run.Window.document_tabs()->make_tab_menu(local->Id, &run.Window) };
			auto* const reveal = named(menu.get(), QStringLiteral("documentTabReveal"));
			expect(reveal != nullptr && reveal->text() == aWords, "the file's tab offers " + label);
			expect(named(menu.get(), QStringLiteral("documentTabAsk")) == nullptr, "and no pull request's Ask");
			reveal->trigger();
			expect(run.Revealed.back() == "README.md", "and sends the tab's path");
		}

		// The host's answer reaches the status bar: why it failed, or nothing.
		{
			const auto failed = qt::local_draft_parts::reveal_outcome_text({ .Path = "src/old.cpp", .Refusal = core::reveal_refusal::missing }, aManager);
			expect(failed.contains(QStringLiteral("src/old.cpp")) && failed.contains(QStringLiteral("not in the worktree")), "a refusal says what and why: " + failed.toStdString());
			expect(qt::local_draft_parts::reveal_outcome_text({ .Path = "a", .Revealed = true }, aManager).isEmpty(), "a shown item says nothing");
			expect(qt::local_draft_parts::reveal_outcome_text({ .Path = "a", .OpenedFolder = true }, aManager).contains(QStringLiteral("Opened the folder")), "a fallback says the folder was opened");
		}
		std::cout << "reveal-" << label << ":pass\n";
	}

	void nothing_is_offered_without_a_worktree_or_a_host()
	{
		{
			auto run = course{ core::file_manager::finder, false };
			expect(named(run.Window.local_draft()->branch_button()->menu(), QStringLiteral("localDraftRevealWorktree")) == nullptr, "no host reveal: the branch menu offers none");
			expect(named(run.files_menu("src/second.cpp").get(), QStringLiteral("filesTreeReveal")) == nullptr, "no host reveal: Files offers none");
		}
		{
			auto run = course{ core::file_manager::finder };
			run.Window.present_local_changes(worktree_changes(false));
			QApplication::processEvents();
			expect(named(run.files_menu("src/second.cpp").get(), QStringLiteral("filesTreeReveal")) == nullptr, "not on the author's worktree: Files offers none");
			expect(run.Revealed.empty(), "and nothing was sent");
		}
	}
}

auto main(int argc, char** argv) -> int
{
	auto application = QApplication{ argc, argv };
	each_platform_names_it_and_every_place_sends_the_path(core::file_manager::finder, QStringLiteral("Reveal in Finder"));
	each_platform_names_it_and_every_place_sends_the_path(core::file_manager::explorer, QStringLiteral("Show in Explorer"));
	each_platform_names_it_and_every_place_sends_the_path(core::file_manager::freedesktop, QStringLiteral("Show in File Manager"));
	nothing_is_offered_without_a_worktree_or_a_host();
	std::cout << "file-reveal-menu:pass\n";
	return EXIT_SUCCESS;
}
