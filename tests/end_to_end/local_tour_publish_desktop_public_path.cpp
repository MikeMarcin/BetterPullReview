#include "../git_contract/windows_system_root.hpp"
#include "../sqlite_contract/scratch_root.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "../workspace_contract/workspace_fixture.hpp"
#include "bpr/application/manual_executor.hpp"
#include "bpr/core/local_draft_publication.hpp"
#include "bpr/core/tour_stop_acceptance.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/local_tour_publish_question.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/tour_publication_surfaces.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "local_draft_desktop.hpp"
#include "local_draft_open_diagnostic.hpp"

#include <QApplication>
#include <QDir>
#include <QMessageBox>
#include <QPushButton>

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

/// \file
/// \brief [[BPR-2591]], owner decision 2026-12-09 (attended session
/// e64a709fb9ded6f26b7834b09b1452bb): "publish the stops on pushed code and
/// keep the rest local, listed as not published"; "Warn first and offer to
/// push." Through the real workbench window and the real local-draft
/// composition, on a real Git worktree whose GitHub remote is a local bare
/// repository (`url.<bare>.insteadOf`), with the window's pull request tour in
/// place of GitHub's: a draft associated with pull request #7 offers Publish…
/// on its tour's title row; with one stop on pushed code and one on a commit
/// not pushed, Publish… warns first, naming the stop that stays local, and
/// offers Push First; Publish 1 Stop hands the pull request's tour only the
/// pushed stop, anchored at its head and still accepted, and names the kept
/// one; Push First runs the author's own push and reads the pull request
/// again; at the pushed head Publish… asks nothing and carries both stops.

namespace {
	using namespace bpr;
	using tests::expect;
	using tests::workspace_contract::git_runner;
	using tests::workspace_contract::write_file;

	void capture(QWidget& aWidget, const QString& aName)
	{
		const auto directory = qEnvironmentVariable("BPR_LOCAL_DRAFT_RENDER_DIR");
		const auto image     = aWidget.grab().toImage();
		expect(!image.isNull(), "rendered");
		if (!directory.isEmpty()) {
			QDir{ }.mkpath(directory);
			expect(image.save(QDir{ directory }.filePath(aName + QStringLiteral(".png"))), "render saved");
		}
		std::cout << "RENDER " << aName.toStdString() << ' ' << image.width() << 'x' << image.height() << '\n';
	}

	/// Runs what the manual lanes hold, and the window's events.
	void settle(application::manual_executor& aLanes)
	{
		for (int round = 0; round < 8; ++round) {
			aLanes.drain();
			QApplication::processEvents();
		}
	}

	void commit(const git_runner& aGit, const std::filesystem::path& aCheckout, const std::string& aPath, const std::string& aBytes, const std::string& aMessage)
	{
		write_file(aCheckout / aPath, aBytes);
		aGit(aCheckout, { "add", "-A" });
		aGit(aCheckout, { "commit", "--quiet", "-m", aMessage });
	}

	auto oid(const std::string& aText) -> core::git_commit_oid
	{
		const auto parsed = core::parse_git_commit_oid(aText);
		expect(parsed.has_value(), "a commit id: " + aText);
		return *parsed;
	}

	struct applied
	{
		core::review_tour                       Tour;
		std::vector<core::local_tour_kept_stop> Kept;
	};
}

auto main(int aArgc, char** aArgv) -> int
try {
	QApplication app{ aArgc, aArgv };
	const auto   git = tests::workspace_contract::git_from(aArgc, aArgv);
	if (!git) {
		std::cout << "local-tour-publish-desktop-public-path:skipped (no Git)\n";
		return EXIT_SUCCESS;
	}
	const auto gitExecutable = std::filesystem::canonical(std::filesystem::path{ aArgv[2] });
	auto       profileRoot   = tests::sqlite_contract::scratch_root{ "local-tour-publish-profile" };
	auto       scratchRoot   = tests::sqlite_contract::scratch_root{ "local-tour-publish-worktrees" };
	const auto root          = std::filesystem::canonical(scratchRoot.path());
	const auto seed          = root / "seed";
	const auto hosted        = root / "hosted.git";
	const auto worktree      = root / "engine";
	const auto scratch       = root / "git-output.txt";
	std::filesystem::create_directories(seed);
	(*git)(seed, { "init", "--quiet", "-b", "main" });
	commit(*git, seed, "README.md", "engine\n", "initial");
	(*git)(root, { "clone", "--quiet", "--bare", seed.string(), hosted.string() });
	(*git)(root, { "clone", "--quiet", hosted.string(), worktree.string() });
	// GitHub's address, answered by the bare repository beside it.
	(*git)(worktree, { "remote", "set-url", "origin", "https://github.com/acme/engine.git" });
	(*git)(worktree, { "config", "url." + hosted.string() + ".insteadOf", "https://github.com/acme/engine.git" });
	(*git)(worktree, { "checkout", "--quiet", "-b", "feature/cancel" });
	// Pull request #7's head: the pushed search change.
	commit(*git, worktree, "src/search.cpp", "int search() { return 2; }\n", "search");
	(*git)(worktree, { "push", "--quiet", "origin", "feature/cancel" });
	const auto pushed = oid(git->output(worktree, { "rev-parse", "HEAD" }, scratch));
	// A commit the pull request does not have yet.
	commit(*git, worktree, "src/cache.cpp", "int cache() { return 3; }\n", "cache");
	const auto local = oid(git->output(worktree, { "rev-parse", "HEAD" }, scratch));

	auto lanes  = application::manual_executor{ };
	auto window = std::make_unique<qt::workbench_window>();
	window->resize(1280, 860);
	window->show();
	auto drafts = std::make_unique<app::local_draft_desktop>(*window, profileRoot.path(), gitExecutable, bpr::tests::git_contract::windows_system_root(), lanes, lanes, app::local_draft_syntax{ }, &lanes);
	drafts->set_folder_chooser([&worktree] { return QString::fromStdString(worktree.string()); });
	drafts->set_consent_question([] { return true; });
	settle(lanes);
	window->home_prepare_button()->click();
	settle(lanes);
	auto* const page = window->local_draft();
	if (page != nullptr && !page->projection().Draft) {
		bpr::tests::end_to_end::print_local_draft_open(page->projection());
	}
	expect(page != nullptr && page->projection().Draft, "the worktree opens as a local draft");

	// The window's pull request and its private tour draft: at the head
	// GitHub has, while the draft is associated with #7.
	auto       head    = pushed;
	const auto owner   = core::tour_owner{ core::bpr_profile_id{ 1U }, core::git_host_id{ 1U }, core::host_authority_fingerprint{ std::array<std::uint8_t, 32>{ 3U } }, core::github_account_id{ 7U },
										   core::repository_id{ 1U }, core::pull_request_id{ 7U } };
	auto       targets = 0;
	auto       refresh = 0;
	auto       carried = std::optional<applied>{ };
	drafts->set_pull_request_tour({
		.Target = [&](const core::local_draft& aDraft) -> std::optional<core::review_tour> {
			++targets;
			if (core::draft_pull_request_number(aDraft) != 7U) {
				return std::nullopt;
			}
			return core::review_tour{ .Id = core::tour_draft_id{ 1U }, .Owner = owner, .Base = page->projection().Draft->Candidates.back().Base, .Head = head };
		},
		.Apply   = [&](core::review_tour aTour, std::vector<core::local_tour_kept_stop> aKept) { carried = applied{ .Tour = std::move(aTour), .Kept = std::move(aKept) }; },
		.Refresh = [&] { ++refresh; },
	});
	auto asked  = std::optional<qt::local_tour_publish_question>{ };
	auto answer = qt::local_tour_publish_answer::cancel;
	drafts->set_publish_question([&](const qt::local_tour_publish_question& aQuestion) {
		asked = aQuestion;
		return answer;
	});

	drafts->host().add_stop("src/search.cpp", 1U, 1U, "Search returns two", "The answer is two now.");
	settle(lanes);
	drafts->host().add_stop("src/cache.cpp", 1U, 1U, "Cache returns three", "Not pushed yet.");
	settle(lanes);
	const auto stops = page->projection().Draft->Preparation.Tour.Stops;
	expect(stops.size() == 2U, "two stops");
	drafts->host().accept_stop(stops.at(0).Id);
	settle(lanes);

	auto* const editor  = window->tour_editor();
	auto* const headBar = editor->head_bar();
	const auto  offered = [&] {
		auto* const button = headBar->button(core::tour_head_action::publish);
		return button != nullptr && headBar->shown_actions() == std::vector{ core::tour_head_action::publish } && button->isEnabled();
	};
	expect(!core::draft_on_github(*page->projection().Draft) && headBar->shown_actions().empty(), "RFC-BPR-0110 X04: a draft not on GitHub offers no Publish… on its tour");

	// The tour's tab, as the window's tab host shows it (this course composes
	// no tab host): the writer, whose title row carries the head's actions.
	editor->set_mode(qt::tour_editor_mode::document);
	settle(lanes);
	expect(headBar->shown_actions().empty() && editor->head().Actions.empty(), "still no Publish… in the tour's tab for a draft not on GitHub");

	// The pull request is opened into this worktree: the draft is associated.
	drafts->associate_for_look(7U);
	tests::wait_for_state(
		[&] {
			settle(lanes);
			return page->projection().Draft && core::draft_associated_only(*page->projection().Draft) && drafts->tour_shown() && offered();
		},
		"the associated draft's tour offers Publish…",
		[&] {
			const auto& draft = page->projection().Draft;
			std::cout << "DIAG draft=" << (draft ? 1 : 0) << " associated=" << (draft && core::draft_associated_only(*draft) ? 1 : 0) << " number=" << (draft ? core::draft_pull_request_number(*draft) : 0U)
					  << " shown=" << (drafts->tour_shown() ? 1 : 0) << " local=" << (editor->local_words() ? 1 : 0) << " targets=" << targets << " actions=" << headBar->shown_actions().size()
					  << " state=" << static_cast<int>(editor->head().State) << " stops=" << editor->head().Stops << '\n';
		});
	expect(headBar->button(core::tour_head_action::publish)->toolTip().contains(QStringLiteral("pull request #7")), "Publish… says where it puts the stops");
	capture(*editor, QStringLiteral("local-tour-publish-offered"));

	// The author's push is offered once GitHub's branch is read.
	tests::wait_for_state(
		[&] {
			settle(lanes);
			const auto& changes = drafts->changes().projection();
			return changes.Active && changes.Push.Offered && changes.Running == application::local_changes_operation::none;
		},
		"Author's push is offered", [&] { std::cout << "PUSH state=" << core::name(drafts->changes().projection().Push.State) << '\n'; });

	// Publish…: one stop is on a commit not pushed. Warned first; Publish 1 Stop.
	answer = qt::local_tour_publish_answer::publish;
	headBar->button(core::tour_head_action::publish)->click();
	tests::wait_for_state(
		[&] {
			settle(lanes);
			return carried.has_value();
		},
		"Publish 1 Stop carries the pushed stop");
	expect(asked && asked->Number == 7U && asked->Publishing == 1U && asked->PushOffered && asked->Kept.size() == 1U && asked->Kept[0].Title == "Cache returns three"
			   && asked->Kept[0].Reason == core::local_stop_unpushed::not_pushed && qt::local_tour_push_first_offered(*asked),
		   "warned first: the stop on the commit not pushed is named, and Push First is offered");
	{
		auto box = qt::make_local_tour_publish_box(window.get(), *asked);
		box->show();
		QApplication::processEvents();
		std::cout << "WARNING " << box->text().toStdString() << " / " << box->informativeText().toStdString() << '\n';
		expect(box->text() == QStringLiteral("1 of 2 stops is on code pull request #7 doesn’t have yet")
				   && box->informativeText().startsWith(QStringLiteral("Publish puts the other stop on the pull request’s tour. This one stays in your local tour, not published:")),
			   "the warning's words");
		capture(*box, QStringLiteral("local-tour-publish-warning"));
		box->hide();
	}
	expect(carried->Tour.Stops.size() == 1U && carried->Tour.Stops[0].Title == "Search returns two" && carried->Tour.Stops[0].Destination
			   && carried->Tour.Stops[0].Destination->Commit == pushed && carried->Tour.Stops[0].Destination->Path == "src/search.cpp" && carried->Tour.Stops[0].Destination->FirstLine == 0U,
		   "only the stop on pushed code goes onto the pull request's tour, at its head");
	expect(core::decide_tour_stop_acceptance(carried->Tour, carried->Tour.Stops[0]).State == core::tour_acceptance_state::accepted, "accepted there as it was here");
	expect(carried->Kept.size() == 1U && carried->Kept[0].Title == "Cache returns three"
			   && qt::local_tour_kept_notice(carried->Kept) == QStringLiteral("Not published, kept in your local tour: “Cache returns three” (commits not pushed)."),
		   "the stop kept local is listed as not published");
	expect(page->projection().Draft->Preparation.Tour.Stops.size() == 2U, "the local tour keeps every stop");

	// Cancel publishes nothing.
	carried.reset();
	asked.reset();
	answer = qt::local_tour_publish_answer::cancel;
	headBar->button(core::tour_head_action::publish)->click();
	tests::wait_for_state(
		[&] {
			settle(lanes);
			return asked.has_value();
		},
		"asked again");
	settle(lanes);
	expect(!carried, "Cancel carries nothing");

	// Push First: the author's own push, then the pull request read again.
	asked.reset();
	answer = qt::local_tour_publish_answer::push_first;
	headBar->button(core::tour_head_action::publish)->click();
	tests::wait_for_state(
		[&] {
			settle(lanes);
			return refresh == 1;
		},
		"Push First pushes and reads the pull request again",
		[&] {
			const auto& changes = drafts->changes().projection();
			std::cout << "PUSH running=" << application::name(changes.Running) << " failure=" << (changes.Failure ? changes.Failure->Message : std::string{ "none" }) << '\n';
		});
	expect(!carried, "Push First publishes nothing by itself");
	expect(oid(git->output(hosted, { "rev-parse", "refs/heads/feature/cancel" }, scratch)) == local, "the branch on GitHub is the worktree's head");

	// GitHub's pull request now has the pushed head: Publish… asks nothing
	// and carries both stops.
	head = local;
	drafts->pull_request_tour_changed();
	asked.reset();
	headBar->button(core::tour_head_action::publish)->click();
	tests::wait_for_state(
		[&] {
			settle(lanes);
			return carried.has_value();
		},
		"at the pushed head both stops are published");
	expect(!asked, "nothing stays local, so nothing is asked");
	expect(carried->Tour.Stops.size() == 2U && carried->Kept.empty() && carried->Tour.Stops[1].Destination && carried->Tour.Stops[1].Destination->Commit == local
			   && carried->Tour.Stops[1].Destination->Path == "src/cache.cpp",
		   "both stops, at the pushed head");
	expect(targets > 0, "the pull request's tour was asked for");

	drafts->shutdown();
	settle(lanes);
	std::cout << "local-tour-publish-desktop-public-path:pass\n";
	return EXIT_SUCCESS;
} catch (const std::exception& aError) {
	std::cerr << "local-tour-publish-desktop-public-path:fail " << aError.what() << '\n';
	return EXIT_FAILURE;
}
