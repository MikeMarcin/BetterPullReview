#include "../git_contract/windows_system_root.hpp"
#include "../sqlite_contract/scratch_root.hpp"
#include "../support/test_expectation.hpp"
#include "../workspace_contract/workspace_fixture.hpp"
#include "bpr/application/manual_executor.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/local_draft_workflow_area.hpp"
#include "bpr/qt/overview_status_drawer.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"
#include "bpr/qt/tour_publication_surfaces.hpp"
#include "bpr/qt/workbench_strip.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "local_draft_desktop.hpp"
#include "local_draft_fixture_remote.hpp"
#include "local_draft_open_diagnostic.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTabBar>
#include <array>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <tuple>
#include <vector>

/// \file
/// \brief RFC-BPR-0111 AC07 and AC04 ([[BPR-2029]], [[BPR-2030]]) through
/// the real workbench window and the real local-draft composition, on a real
/// Git worktree, with a scripted pull request catalog in place of GitHub:
/// Create Draft PR… opens Author's Workflow tab, whose checklist has the
/// publish steps once each ([[BPR-2629]]); the unpushed branch offers Push,
/// and names the push to run by hand once the author declined
/// BetterPullReview's Git; Push sends the branch and GitHub is read when it
/// ends, so what is sent is shown and Create Draft PR is offered with no other
/// press; a lost answer is read for, never resent, and said in the error-role
/// banner under its step with the action that moves on; a creation held in
/// flight leaves the draft's own lane free and says so; released, the pull
/// request's own row says it is linked, with no second creation offered, the
/// window is asked to open the pull request,
/// and the draft's tour is carried onto the pull request's tour draft at its
/// head (and anchors nothing at another head).

namespace {
	using namespace bpr;
	using tests::expect;
	using tests::workspace_contract::git_runner;
	using tests::workspace_contract::write_file;

	void capture(QWidget& aWidget, const QString& aName)
	{
		const auto directory = qEnvironmentVariable("BPR_LOCAL_DRAFT_RENDER_DIR");
		const auto image     = aWidget.grab().toImage();
		expect(!image.isNull(), "rendered window");
		if (!directory.isEmpty()) {
			QDir{ }.mkpath(directory);
			expect(image.save(QDir{ directory }.filePath(aName + QStringLiteral(".png"))), "render saved");
		}
		std::cout << "RENDER " << aName.toStdString() << ' ' << image.width() << 'x' << image.height() << '\n';
	}

	void settle(application::manual_executor& aLanes)
	{
		for (int round = 0; round < 8; ++round) {
			aLanes.drain();
			QApplication::processEvents();
		}
	}

	/// The publication lane is a real thread: wait for its answer.
	void await(application::manual_executor& aLanes, const std::function<bool()>& aDone, const std::string& aWhat)
	{
		const auto until = std::chrono::steady_clock::now() + std::chrono::seconds{ 30 };
		while (!aDone()) {
			expect(std::chrono::steady_clock::now() < until, aWhat);
			settle(aLanes);
			std::this_thread::sleep_for(std::chrono::milliseconds{ 10 });
		}
	}

	void commit(const git_runner& aGit, const std::filesystem::path& aCheckout, const std::string& aPath, const std::string& aBytes, const std::string& aMessage)
	{
		write_file(aCheckout / aPath, aBytes);
		aGit(aCheckout, { "add", "-A" });
		aGit(aCheckout, { "commit", "--quiet", "-m", aMessage });
	}

	/// GitHub as the course scripts it: branch heads and pull requests in memory.
	class scripted_github final : public application::github_publication_port
	{
	public:
		std::mutex                                                Mutex;
		std::map<std::string, core::git_commit_oid>               Branches;
		std::vector<application::github_pull_request_observation> Pulls;
		std::atomic<int>                                          Creates{ 0 };
		std::atomic<bool>                                         LoseRequest{ false };
		std::atomic<bool>                                         Hold{ false };
		std::atomic<bool>                                         Holding{ false };

		auto observe_repository(const application::github_publication_target& aTarget, std::stop_token) -> application::github_publication_result<application::github_publication_capability> override
		{
			return application::github_publication_capability{ .Owner = aTarget.Owner, .Repository = aTarget.Repository, .CanPush = true, .DefaultBranch = "main" };
		}
		auto observe_branch(const application::github_publication_target&, const std::string& aBranch, std::stop_token)
			-> application::github_publication_result<std::optional<core::git_commit_oid>> override
		{
			const auto lock  = std::scoped_lock{ Mutex };
			const auto found = Branches.find(aBranch);
			return found == Branches.end() ? std::nullopt : std::optional{ found->second };
		}
		auto observe_commit(const application::github_publication_target&, const core::git_commit_oid&, std::stop_token)
			-> application::github_publication_result<std::optional<application::github_publication_commit>> override
		{
			return std::unexpected{ application::github_publication_error{ } };
		}
		auto observe_tree(const application::github_publication_target&, const core::git_tree_oid&, std::stop_token) -> application::github_publication_result<bool> override
		{
			return std::unexpected{ application::github_publication_error{ } };
		}
		auto observe_blob(const application::github_publication_target&, const core::git_entry_oid&, std::stop_token) -> application::github_publication_result<bool> override
		{
			return std::unexpected{ application::github_publication_error{ } };
		}
		auto create_blob(const application::github_publication_target&, std::span<const std::uint8_t>, const core::git_entry_oid&, std::stop_token)
			-> application::github_publication_result<void> override
		{
			return std::unexpected{ application::github_publication_error{ } };
		}
		auto create_tree(const application::github_publication_target&, const core::git_tree_oid&, const std::vector<core::git_tree_entry>&, const std::vector<std::string>&,
						 const core::git_tree_oid&, std::stop_token) -> application::github_publication_result<void> override
		{
			return std::unexpected{ application::github_publication_error{ } };
		}
		auto create_commit(const application::github_publication_target&, const core::git_commit_content&, const core::git_commit_oid&, std::stop_token)
			-> application::github_publication_result<void> override
		{
			return std::unexpected{ application::github_publication_error{ } };
		}
		auto create_branch(const application::github_publication_target&, const std::string&, const core::git_commit_oid&, std::stop_token)
			-> application::github_publication_result<application::github_branch_creation> override
		{
			return std::unexpected{ application::github_publication_error{ } };
		}
		auto create_pull_request(const application::github_publication_target& aTarget, const application::github_pull_request_draft& aDraft, std::stop_token)
			-> application::github_publication_result<application::github_pull_request_observation> override
		{
			++Creates;
			if (LoseRequest.exchange(false)) {
				return std::unexpected{ application::github_publication_error{ .Transmission = application::github_publication_transmission::indeterminate } };
			}
			Holding = true;
			while (Hold.load()) {
				std::this_thread::sleep_for(std::chrono::milliseconds{ 5 });
			}
			Holding         = false;
			const auto lock = std::scoped_lock{ Mutex };
			auto       pull = application::github_pull_request_observation{ .Number         = 7U,
																			.NodeId         = "PR_7",
																			.Url            = "https://github.com/acme/engine/pull/7",
																			.State          = "open",
																			.Draft          = aDraft.Draft,
																			.Title          = aDraft.Title,
																			.HeadRef        = aDraft.Head,
																			.HeadOwner      = aTarget.Owner,
																			.HeadRepository = aTarget.Repository,
																			.HeadCommit     = Branches.at(aDraft.Head),
																			.BaseRef        = aDraft.Base,
																			.Author         = aTarget.Login };
			Pulls.push_back(pull);
			return pull;
		}
		auto find_pull_requests(const application::github_publication_target&, const std::string& aHead, const std::string& aBase, std::stop_token)
			-> application::github_publication_result<std::vector<application::github_pull_request_observation>> override
		{
			const auto lock = std::scoped_lock{ Mutex };
			auto       out  = std::vector<application::github_pull_request_observation>{ };
			for (const auto& pull : Pulls) {
				if (pull.HeadRef == aHead && pull.BaseRef == aBase) {
					out.push_back(pull);
				}
			}
			return out;
		}
		auto observe_pull_request(const application::github_publication_target&, const std::uint64_t, std::stop_token)
			-> application::github_publication_result<std::optional<application::github_pull_request_observation>> override
		{
			return std::optional<application::github_pull_request_observation>{ };
		}
	};
}

auto main(int aArgc, char** aArgv) -> int
try {
	QApplication app{ aArgc, aArgv };
	const auto   git = tests::workspace_contract::git_from(aArgc, aArgv);
	if (!git) {
		std::cout << "local-draft-publication-desktop-public-path:skipped (no Git)\n";
		return EXIT_SUCCESS;
	}
	const auto gitExecutable = std::filesystem::canonical(std::filesystem::path{ aArgv[2] });
	auto       profileRoot   = tests::sqlite_contract::scratch_root{ "local-draft-publication-profile" };
	auto       scratchRoot   = tests::sqlite_contract::scratch_root{ "local-draft-publication-worktrees" };
	const auto root          = std::filesystem::canonical(scratchRoot.path());
	const auto seed          = root / "seed";
	const auto hosted        = root / "hosted.git";
	const auto worktree      = root / "engine";
	std::filesystem::create_directories(seed);
	(*git)(seed, { "init", "--quiet" });
	commit(*git, seed, "README.md", "engine\n", "initial");
	(*git)(root, { "clone", "--quiet", "--bare", seed.string(), hosted.string() });
	(*git)(root, { "clone", "--quiet", hosted.string(), worktree.string() });
	e2e::set_local_draft_fixture_remote(*git, worktree, hosted, "https://github.com/acme/engine.git");
	(*git)(worktree, { "checkout", "--quiet", "-b", "feature/cancel" });
	commit(*git, worktree, "src/search.cpp", "int search() { return 2; }\n", "search");

	auto lanes  = application::manual_executor{ };
	auto window = std::make_unique<qt::workbench_window>();
	window->resize(1280, 860);
	window->show();
	auto drafts = std::make_unique<app::local_draft_desktop>(*window, profileRoot.path(), gitExecutable, bpr::tests::git_contract::windows_system_root(), lanes, lanes, app::local_draft_syntax{ }, &lanes);
	auto github = std::make_shared<scripted_github>();
	auto copied = std::string{ };
	drafts->set_folder_chooser([&worktree] { return QString::fromStdString(worktree.string()); });
	drafts->set_copier([&copied](const std::string& aText) { copied = aText; });
	drafts->set_publishing([github]() -> std::optional<application::github_publication_account> {
		return application::github_publication_account{ .Provider = github, .Account = core::github_account_id{ 7U }, .Login = "author", .Host = "github.com" };
	});
	settle(lanes);
	window->home_prepare_button()->click();
	settle(lanes);
	auto* const page = window->local_draft();
	if (page != nullptr && !page->projection().Draft) {
		bpr::tests::end_to_end::print_local_draft_open(page->projection());
	}
	expect(page != nullptr && page->projection().Draft, "the worktree opens as a local draft");
	expect(window->current_modality() == qt::review_modality::author, "[[BPR-2196]]: a local draft opens in Author");
	// The tour goes with the pull request: one accepted stop on the pushed file.
	auto opened = std::optional<std::tuple<std::string, std::string, std::string, std::uint64_t>>{ };
	drafts->set_pull_request_opener([&opened](const std::string& aHost, const std::string& aOwner, const std::string& aName, const std::uint64_t aNumber) { opened = std::tuple{ aHost, aOwner, aName, aNumber }; });
	drafts->host().add_stop("src/search.cpp", 1U, 1U, "Search returns two", "The answer is two now.");
	settle(lanes);
	drafts->host().accept_stop(page->projection().Draft->Preparation.Tour.Stops.at(0).Id);
	settle(lanes);
	expect(core::decide_local_stop(page->projection().Draft->Preparation.Tour.Stops.at(0)).State == core::tour_acceptance_state::accepted, "the stop is accepted");

	// [[BPR-2196]]. A local draft opens in Author; Create Draft PR… is the
	// handoff at the right end of its bar and opens the Workflow tab, where
	// the publish steps are; GitHub is read for the plan.
	// A tour stop's lines are shown in Review; the author comes back with Command-5.
	window->modality()->action(qt::review_modality::author)->trigger();
	settle(lanes);
	expect(window->current_modality() == qt::review_modality::author, "Command-5 is Author");
	expect(page->create_button()->text() == QStringLiteral("Create Draft PR…") && page->create_button()->isVisible(), "Create Draft PR… in Author's bar");
	page->create_button()->click();
	settle(lanes);
	auto* const area   = page->workflow();
	auto* const status = window->overview_page()->status_drawer();
	expect(window->current_modality() == qt::review_modality::author && window->author_tabs()->currentIndex() == 0 && page->workflow_page()->isVisible() && area->isVisible()
			   && status->status_page() == nullptr,
		   "the publish steps are Author's Workflow tab, not Overview's Status");
	const auto shows = [area](const char* aName) { return area->control(QString::fromLatin1(aName)); };
	const auto idle  = [page] { return page->local_projection().Observed && page->local_projection().Running == application::local_changes_operation::none; };
	const auto say   = [area] {
		for (const auto* const id : { "branch", "create", "link", "publish-tour", "pull-request" }) {
			if (const auto row = area->row_text(id); !row.isEmpty()) {
				std::cout << "STEP " << row.toStdString() << '\n';
			}
		}
	};

	// AC01, AC07: the branch is not on GitHub; the one press is Push, and
	// nothing is offered to create. [[BPR-2629]]: each step is one row.
	await(lanes, [&] { return page->projection().Publishing.Checked && !page->projection().Publishing.Checking && idle() && page->local_projection().Hosted.Observed; }, "GitHub is read");
	capture(*window, QStringLiteral("status-push"));
	say();
	expect(area->headline()->text() == QStringLiteral("Not on GitHub") && area->row_text("branch") == QStringLiteral("Push feature/cancel: Not on GitHub yet")
			   && area->row_text("create") == QStringLiteral("Create the draft pull request: After the push")
			   && area->row_text("publish-tour") == QStringLiteral("Publish the tour: After the pull request, from the tour's tab"),
		   "AC01: the steps in order, the branch not on GitHub: " + area->text().toStdString());
	expect(shows("localDraftWorkflowPush") != nullptr && shows("localDraftPublicationCreate") == nullptr && shows("localDraftWorkflowShowPush") == nullptr && shows("localDraftPublicationCheck") == nullptr,
		   "AC01: Push is the one button, and Create Draft PR is not offered");
	expect(area->text().count(QStringLiteral("Push feature/cancel")) == 1 && area->text().count(QStringLiteral("Create the draft pull request")) == 1, "each step is said once");

	// The author declines BetterPullReview's Git: the push is theirs to run,
	// behind Show command with Copy ([[BPR-2511]]), and nothing is sent.
	auto asked = 0;
	auto allow = false;
	drafts->set_consent_question([&asked, &allow] {
		++asked;
		return allow;
	});
	shows("localDraftWorkflowPush")->click();
	await(lanes, [&] { return page->local_projection().Declined && idle(); }, "the one-time question is declined");
	settle(lanes);
	expect(asked == 1 && git->output(hosted, { "for-each-ref", "refs/heads/feature/cancel" }, root / "declined.txt").empty(), "declined: nothing was pushed");
	const auto command = [area, page] {
		auto* const line = area->findChild<QLineEdit*>(QStringLiteral("localDraftWorkflowPushCommand"));
		return line != nullptr && line->isVisibleTo(page->workflow_page()) ? line : nullptr;
	};
	expect(command() == nullptr && shows("localDraftWorkflowPushCopy") == nullptr && shows("localDraftWorkflowShowPush") != nullptr
			   && shows("localDraftWorkflowShowPush")->text() == QStringLiteral("Show command") && shows("localDraftPublicationCheck") != nullptr,
		   "the push is behind Show command, beside the check that follows it");
	shows("localDraftWorkflowShowPush")->click();
	settle(lanes);
	expect(command() != nullptr && shows("localDraftWorkflowPushCopy") != nullptr && shows("localDraftWorkflowShowPush")->text() == QStringLiteral("Hide command")
			   && command()->text().startsWith(QStringLiteral("git -C ")) && command()->text().contains(QStringLiteral("https://github.com/acme/engine.git")),
		   "AC01: Show command names the push, with Copy");
	shows("localDraftWorkflowPushCopy")->click();
	expect(copied == command()->text().toStdString(), "Copy hands the exact command to the clipboard");
	capture(*window, QStringLiteral("status-push-by-hand"));

	// The author allows it after all: Push sends the branch with their own
	// Git, and GitHub is read when it ends, with no other press.
	const auto head = page->projection().Draft->Candidates.back().Head;
	{
		const auto lock = std::scoped_lock{ github->Mutex };
		github->Branches.emplace("feature/cancel", head);
	}
	allow = true;
	shows("localDraftWorkflowPush")->click();
	await(lanes, [&] { return idle() && !page->projection().Publishing.Checking && page->projection().Publishing.Branch == core::hosted_branch_state::matches; }, "the pushed branch is checked by itself");
	settle(lanes);
	expect(asked == 2 && git->output(hosted, { "rev-parse", "refs/heads/feature/cancel" }, root / "pushed.txt") == std::string{ core::canonical_hex(head).view() }, "Push sent the candidate");
	say();
	std::cout << "SENT " << area->sent_text().toStdString() << '\n';
	const auto* const sent = area->findChild<QWidget*>(QStringLiteral("localDraftPublicationSent"));
	expect(area->headline()->text() == QStringLiteral("Ready to create") && shows("localDraftPublicationCreate") != nullptr && shows("localDraftPublicationCreate")->isEnabled()
			   && shows("localDraftWorkflowPush") == nullptr && shows("localDraftWorkflowShowPush") == nullptr && command() == nullptr && sent != nullptr && sent->isVisibleTo(page->workflow_page())
			   && area->sent_text().contains(QStringLiteral("As author")) && area->sent_text().contains(QStringLiteral("From acme/engine feature/cancel"))
			   && area->sent_text().contains(QStringLiteral("Into acme/engine main")) && area->row_text("branch") == QStringLiteral("Branch is on GitHub: Seen on GitHub"),
		   "AC02: what is sent is shown and Create Draft PR is offered");
	capture(*window, QStringLiteral("status-ready"));

	// [[BPR-2629]]. A commit made since and pushed, with the candidate older:
	// the step's Refresh takes it and GitHub is checked, in one press.
	commit(*git, worktree, "src/stop.cpp", "int stop();\n", "stop");
	(*git)(worktree, { "push", "--quiet", "origin", "feature/cancel" });
	{
		const auto pushed = git->output(worktree, { "rev-parse", "HEAD" }, root / "newer.txt");
		const auto lock   = std::scoped_lock{ github->Mutex };
		github->Branches.insert_or_assign("feature/cancel", *core::parse_git_commit_oid(pushed));
	}
	shows("localDraftPublicationCheck")->click();
	await(lanes, [&] { return idle() && !page->projection().Publishing.Checking && shows("localDraftPublicationRefresh") != nullptr; }, "GitHub has newer commits than the candidate");
	settle(lanes);
	say();
	expect(shows("localDraftWorkflowPush") == nullptr && shows("localDraftWorkflowShowPush") == nullptr && shows("localDraftPublicationCreate") == nullptr, "nothing to push, and the older candidate is not created");
	capture(*window, QStringLiteral("status-candidate-behind"));
	shows("localDraftPublicationRefresh")->click();
	await(lanes, [&] { return page->projection().Draft->Candidates.size() == 2U && idle() && !page->projection().Publishing.Checking && shows("localDraftPublicationCreate") != nullptr; }, "refreshed and checked: the creation is offered");

	// [[BPR-2629]]. A commit made since, taken as a new candidate: the read
	// was of the earlier one, so the creation is no longer offered and the
	// branch waits for a push again. Before, the earlier read still counted.
	commit(*git, worktree, "src/cancel.cpp", "int cancel();\n", "cancel");
	drafts->host().refresh();
	await(lanes, [&] { return page->projection().Draft->Candidates.size() == 3U && !page->projection().Busy && idle(); }, "the third candidate");
	settle(lanes);
	say();
	expect(!page->projection().Publishing.Checked && shows("localDraftPublicationCreate") == nullptr && area->headline()->text() == QStringLiteral("Not on GitHub")
			   && !area->row_text("branch").contains(QStringLiteral("Branch is on GitHub")),
		   "a newer candidate was not checked: nothing is ready from the earlier read: " + area->text().toStdString());
	capture(*window, QStringLiteral("status-newer-candidate"));
	if (shows("localDraftWorkflowPush") == nullptr) {
		shows("localDraftPublicationCheck")->click();
		await(lanes, [&] { return idle() && !page->projection().Publishing.Checking && shows("localDraftWorkflowPush") != nullptr; }, "the new commit is there to push");
	}
	{
		const auto lock = std::scoped_lock{ github->Mutex };
		github->Branches.insert_or_assign("feature/cancel", page->projection().Draft->Candidates.back().Head);
	}
	expect(area->row_text("branch") == QStringLiteral("Push feature/cancel: 1 commit to push"), "the step counts what waits: " + area->row_text("branch").toStdString());
	shows("localDraftWorkflowPush")->click();
	await(lanes, [&] { return idle() && !page->projection().Publishing.Checking && page->projection().Publishing.Branch == core::hosted_branch_state::matches; }, "the newer candidate is pushed and checked");
	settle(lanes);
	expect(asked == 2 && shows("localDraftPublicationCreate") != nullptr, "the second push asks nothing again, and the creation is offered");

	// AC04, AC07: a lost answer is read for, said in the error role and never resent.
	github->LoseRequest = true;
	shows("localDraftPublicationCreate")->click();
	await(lanes, [&] { return !page->projection().Publishing.Creating && page->projection().Draft->Publication->Journal.Phase == core::local_publication_phase::prepared; }, "the lost answer is read for");
	settle(lanes);
	capture(*window, QStringLiteral("status-lost-answer"));
	expect(github->Creates == 1 && area->banner() != nullptr && area->banner()->isVisibleTo(page->workflow_page())
			   && area->banner()->title()->text() == QStringLiteral("The draft pull request was not created.") && area->banner()->buttons().size() == 1U
			   && area->banner()->buttons().front()->text() == QStringLiteral("Check Again") && shows("localDraftPublicationCreate") == nullptr,
		   "AC07: nothing found after the lost answer: an error-role banner with its recovering action, and nothing resent");
	std::cout << "BANNER " << area->banner()->title()->text().toStdString() << " / " << area->banner()->why()->text().toStdString() << " / "
			  << area->banner()->on_github()->text().toStdString() << '\n';
	area->banner()->buttons().front()->click();
	await(lanes, [&] { return idle() && !page->projection().Publishing.Checking && shows("localDraftPublicationCreate") != nullptr && shows("localDraftPublicationCreate")->isEnabled(); }, "checked again");
	expect(area->banner() == nullptr && area->headline()->text() == QStringLiteral("Ready to create"), "checked again: the failure is gone and the creation is offered");

	// AC07: a creation in flight holds up nothing else on the page.
	github->Hold = true;
	shows("localDraftPublicationCreate")->click();
	await(lanes, [&] { return github->Holding.load(); }, "the creation is in flight");
	settle(lanes);
	expect(page->projection().Publishing.Creating && shows("localDraftPublicationCreate") == nullptr && !shows("localDraftPublicationCheck")->isEnabled()
			   && area->row_text("create") == QStringLiteral("Create the draft pull request: Creating the draft pull request…"),
		   "Creating: no second press");
	const auto notes = page->projection().Draft->Notes.size();
	drafts->host().add_note("Written while GitHub was creating it.", "");
	settle(lanes);
	expect(page->projection().Draft->Notes.size() == notes + 1U, "AC07: the page's own lane works while the creation is in flight");
	github->Hold = false;
	await(lanes, [&] { return !page->projection().Publishing.Creating && page->projection().Draft->Publication->Journal.Phase == core::local_publication_phase::linked; }, "the creation answers");
	settle(lanes);
	say();
	const auto* const link = area->findChild<QLabel*>(QStringLiteral("localDraftPublicationLink"));
	expect(github->Creates == 2 && area->headline()->text() == QStringLiteral("Draft pull request #7") && area->row_text("pull-request").contains(QStringLiteral("Linked to this draft"))
			   && link != nullptr && link->text() == QStringLiteral("https://github.com/acme/engine/pull/7"),
		   "AC07: the pull request's own row says it is on GitHub, linked, and where: " + area->text().toStdString());
	expect(area->row_text("create").isEmpty() && area->row_text("branch").isEmpty() && shows("localDraftPublicationCreate") == nullptr && shows("localDraftPublicationCheck") == nullptr && area->banner() == nullptr
			   && area->findChild<QWidget*>(QStringLiteral("localDraftPublicationSent")) == nullptr,
		   "AC05: linked, and no second creation offered");
	expect(page->projection().Draft->Association && page->projection().Draft->Association->Number == 7U, "the draft is associated");
	expect(opened == std::tuple{ std::string{ "github.com" }, std::string{ "acme" }, std::string{ "engine" }, std::uint64_t{ 7U } }, "on creation the window opens the pull request");

	// The tour follow-up's private half: the draft's tour as the pull
	// request's own tour draft, anchored at its head (RFC-BPR-0110 "On publication").
	auto target  = core::review_tour{ .Id = core::tour_draft_id{ 1U }, .Owner = { core::bpr_profile_id{ 1U }, core::git_host_id{ 1U }, core::host_authority_fingerprint{ std::array<std::uint8_t, 32>{ 3U } }, core::github_account_id{ 7U }, core::repository_id{ 1U }, core::pull_request_id{ 7U } }, .Base = page->projection().Draft->Candidates.back().Base, .Head = page->projection().Draft->Candidates.back().Head };
	auto carried = std::optional<core::local_tour_carry>{ };
	drafts->host().carry_tour(page->projection().Draft->Id, target, [&carried](core::local_tour_carry aCarry) { carried = std::move(aCarry); });
	await(lanes, [&] { return carried.has_value(); }, "the tour is carried");
	std::cout << "CARRIED stops=" << carried->Tour.Stops.size() << " unresolved=" << carried->Mapping.Unresolved << " correspondence="
			  << (carried->Mapping.Stops.empty() ? std::string{ "none" } : std::string{ core::name(carried->Mapping.Stops[0].Correspondence) }) << '\n';
	expect(carried->Tour.Stops.size() == 1U && carried->Tour.Stops[0].Destination && carried->Tour.Stops[0].Destination->Commit == target.Head
			   && carried->Tour.Stops[0].Destination->Path == "src/search.cpp" && carried->Tour.Stops[0].Destination->FirstLine == 0U && carried->Mapping.Unresolved == 0U,
		   "the stop anchors at the pull request's head");
	expect(core::decide_tour_stop_acceptance(carried->Tour, carried->Tour.Stops[0]).State == core::tour_acceptance_state::accepted, "and stays Accepted there");
	// The window applies the carry to the pull request's tour draft as a
	// restore (`carry_local_tour`); the core must accept it there, or the
	// window opens the pull request with an empty tour.
	{
		const auto applied = core::apply(target, { .Draft = target.Id, .Owner = target.Owner, .ExpectedRevision = target.Revision, .Kind = core::tour_command_kind::restore, .Restore = carried->Tour });
		std::cout << "RESTORE refusal=" << static_cast<int>(applied.Refusal) << " changed=" << (applied.Changed ? "yes" : "no") << " stops=" << applied.Accepted.Stops.size() << '\n';
		expect(applied.Refusal == core::tour_refusal::none && applied.Changed && applied.Accepted.Stops.size() == 1U
				   && core::decide_tour_stop_acceptance(applied.Accepted, applied.Accepted.Stops[0]).State == core::tour_acceptance_state::accepted,
			   "the carried tour restores onto the pull request's tour draft, Accepted");
	}
	auto moved = target;
	moved.Head = page->projection().Draft->Candidates.back().Base;
	carried.reset();
	drafts->host().carry_tour(page->projection().Draft->Id, moved, [&carried](core::local_tour_carry aCarry) { carried = std::move(aCarry); });
	await(lanes, [&] { return carried.has_value(); }, "the tour is carried to another head");
	expect(carried->Tour.Stops.size() == 1U && !carried->Tour.Stops[0].Destination && carried->Mapping.Unresolved == 1U && carried->Tour.Stops[0].Title == "Search returns two",
		   "a head that is not the candidate anchors nothing; the stop comes without lines, not dropped");

	drafts->shutdown();
	settle(lanes);
	std::cout << "local-draft-publication-desktop-public-path:pass\n";
	return EXIT_SUCCESS;
} catch (const std::exception& aError) {
	std::cerr << "local-draft-publication-desktop-public-path:fail " << aError.what() << '\n';
	return EXIT_FAILURE;
}
