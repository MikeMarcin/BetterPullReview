/// \file
/// \brief [[BPR-2684]]. A pull request that is on GitHub is never a local
/// draft, whatever worktree its author has: its title row names the pull
/// request, and its files keep their Seen, Read and Accepted marks and the
/// bar's controls. A local draft with no pull request wears the chip Local.
///
/// The owner, 2026-12-18: "I have a PR that I'm the author of and yes I do
/// have a workspace locally but it is on GitHub already so I don't understand
/// why it says local draft in my title header And even if it was properly a
/// local draft, I don't understand why that's not a chip like draft is And it
/// should probably just say local at that point. But the bigger issue is my
/// accept and read States for each file and controls seem to be completely
/// missing."
///
/// Each case runs the window on the real core, as the host does: the pull
/// request is read from GitHub, then its author's worktree is shown over it.
///
/// [[BPR-2691]]. Nor is it called a draft unless GitHub says so: the Workflow
/// drawer names an open pull request's worktree as the pull request being
/// revised, and Home's In preparation rows say Local, in its chip, only for a
/// draft with no pull request.

#include "../support/document_tab_stand_in.hpp"
#include "bpr/application/github_projection.hpp"
#include "bpr/application/local_draft_workbench.hpp"
#include "bpr/application/pull_request_overview.hpp"
#include "bpr/application/review_ledger_application_host.hpp"
#include "bpr/application/workbench_runtime_ports.hpp"
#include "bpr/core/local_draft.hpp"
#include "bpr/core/local_presentation.hpp"
#include "bpr/core/workbench_interaction.hpp"
#include "bpr/qt/files_tree.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/local_draft_workflow_area.hpp"
#include "bpr/qt/workbench_strip.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QAction>
#include <QApplication>
#include <QLabel>
#include <QListWidget>
#include <QPixmap>
#include <QPushButton>
#include <QToolButton>
#include <QWidget>

#include <array>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

namespace {
	using namespace bpr;

	constexpr auto accepted_path = "src/search.cpp";
	constexpr auto seen_path     = "docs/ranking.md";
	/// Committed in the worktree and not pushed: the pull request has no such file.
	constexpr auto unpushed_path = "src/unpushed.cpp";

	void expect(const bool aCondition, const std::string& aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	void settle()
	{
		for (int pass = 0; pass < 6; ++pass) {
			QApplication::processEvents();
		}
	}

	[[nodiscard]] auto oid(const char aDigit) -> core::git_commit_oid { return core::parse_git_commit_oid(std::string(40U, aDigit)).value(); }
	[[nodiscard]] auto entry(const char aDigit) -> core::git_entry_oid { return core::parse_git_entry_oid(std::string(40U, aDigit)).value(); }

	[[nodiscard]] auto material(const std::uint8_t aSeed) -> core::file_material_id
	{
		auto bytes    = std::array<std::uint8_t, 32U>{ };
		bytes.front() = aSeed;
		bytes.back()  = static_cast<std::uint8_t>(aSeed ^ 0xA5U);
		return core::file_material_id{ bytes };
	}

	const auto draft_id = std::string(32U, '1');

	/// A draft on `feature/search` showing \p aShown; associated with its
	/// pull request #41 when \p aAssociated, as Open Worktree opens it.
	[[nodiscard]] auto draft(const bool aAssociated, const std::string& aShown) -> application::local_draft_workbench_projection
	{
		auto first      = core::local_draft_candidate{ };
		first.Head      = oid('a');
		first.TargetTip = oid('b');
		first.Base      = oid('c');
		auto digit      = '2';
		for (const auto* const path : { seen_path, accepted_path, unpushed_path }) {
			first.Changes.push_back({ .Path   = path,
									  .Change = core::draft_change::modified,
									  .Left   = core::draft_side{ .Mode = 0100644, .Object = entry(digit) },
									  .Right  = core::draft_side{ .Mode = 0100644, .Object = entry(static_cast<char>(digit + 1)) } });
			digit = static_cast<char>(digit + 2);
		}
		auto worktree                  = core::local_draft_worktree{ };
		worktree.Location              = "/work/engine";
		worktree.Repository            = { .Volume = 1, .ObjectLow = 10 };
		worktree.Worktree              = { .Volume = 1, .ObjectLow = 11 };
		auto target                    = core::chosen_target{ };
		target.Target.Remote           = "origin";
		target.Target.Repository.Host  = "github.com";
		target.Target.Repository.Owner = "synthetic-owner";
		target.Target.Repository.Name  = "synthetic-repository";
		target.Target.Branch           = "main";
		auto made                      = core::create_local_draft({ }, { draft_id }, worktree, "feature/search", target, { }, first, 100);
		expect(made.has_value(), "the draft is created");
		if (aAssociated) {
			made->Association = core::local_draft_association{ .Host = "github.com", .Owner = "synthetic-owner", .Name = "synthetic-repository", .Number = 41U, .HeadRef = "feature/search" };
		}
		auto projected     = application::local_draft_workbench_projection{ };
		projected.Stage    = application::local_draft_stage::open;
		projected.Outcome  = application::local_draft_open_outcome::resumed;
		projected.Location = made->Worktree.Location;
		projected.Shown    = 1U;
		projected.Branch   = made->Branch;
		projected.Source   = core::source_state::branch;
		projected.Draft    = std::move(*made);
		if (!aShown.empty()) {
			projected.File = application::local_draft_file_view{ .Path = aShown };
		}
		return projected;
	}

	/// The pull request's own file rows, as its overview says them: one
	/// accepted, one seen.
	[[nodiscard]] auto overview(const core::file_progress_mark aSearch) -> application::pull_request_overview_projection
	{
		auto shown           = application::pull_request_overview_projection{ };
		shown.Owner          = "synthetic-owner";
		shown.RepositoryName = "synthetic-repository";
		shown.Number         = core::pull_request_number{ 41U };
		shown.Title          = "Search ranking";
		shown.AuthorLogin    = "synthetic-author";
		shown.Files          = {
			application::overview_file_row{ .Path = seen_path, .Folder = "docs", .Name = "ranking.md", .Read = core::file_read_state::seen, .Mark = core::file_progress_mark::seen },
			application::overview_file_row{ .Path   = accepted_path,
											.Folder = "src",
											.Name   = "search.cpp",
											.Read   = aSearch == core::file_progress_mark::unread ? core::file_read_state::unread : core::file_read_state::read,
											.Mark   = aSearch },
		};
		return shown;
	}

	/// A window on the real core.
	class core_window
	{
	public:
		core_window()
			: Window{ [this](core::workbench_interaction_intent aIntent) {
				const auto output = core::transition(State, aIntent);
				publish(output.Reason == core::workbench_reason_code::none ? std::nullopt : std::optional{ output.Reason });
			} }
		{
			Window.resize(1'440, 900);
			Window.show();
			Window.activateWindow();
			settle();
			auto first   = application::workbench_projection{ };
			first.Layout = application::workbench_layout_delta{ .FilesWidth = 280U, .ConversationsWidth = 380U, .RepositoriesWidth = 280U };
			Window.publish(first);
			publish(std::nullopt);
			tests::stand_in_for_document_tabs(Window);
			Window.set_receipt_dispatch([this](core::file_receipt_command aCommand) { Commands.push_back(aCommand); });
			Window.set_worktree_progress_dispatch([this](const std::string& aPath) { Asked.push_back(aPath); });
			settle();
		}

		void publish(const std::optional<core::workbench_reason_code> aRefusal)
		{
			auto projection          = application::workbench_projection{ };
			projection.Drawers       = core::workbench_drawer_delta{ .Files = State.FilesDrawer, .Conversations = State.ConversationsDrawer, .Repositories = State.RepositoriesDrawer };
			projection.DrawerRestore = core::project_workbench_drawer_restore(State);
			projection.Commands      = core::project_workbench_commands(State);
			projection.Refusal       = aRefusal;
			Window.publish(projection);
		}

		/// Pull request #41 read from GitHub: the viewer's own, with two
		/// files and their review progress.
		void read_pull_request(const bool aDraft)
		{
			Window.publish(application::github_presentation_update{
				.PullRequest = application::github_pull_request_projection{
					.Owner          = "synthetic-owner",
					.RepositoryName = "synthetic-repository",
					.Number         = core::pull_request_number{ 41U },
					.Title          = "Search ranking",
					.Draft          = aDraft,
					.AuthorLogin    = "synthetic-author",
				},
			});
			auto files  = application::workbench_projection{ };
			files.Files = std::vector<application::workbench_file_projection>{
				{ .File = core::file_identity_of(seen_path), .Path = seen_path },
				{ .File = core::file_identity_of(accepted_path), .Path = accepted_path },
			};
			Window.publish(files);
			Window.publish(overview(core::file_progress_mark::accepted));
			Window.set_pull_request_author_case(aDraft ? core::author_case::draft_pull_request : core::author_case::open_pull_request);
			settle();
		}

		/// The author's worktree over what was read, as Open Worktree shows it.
		void show_worktree(const bool aAssociated, const std::string& aShown)
		{
			Window.show_local_draft(aAssociated ? QStringLiteral("synthetic-owner/synthetic-repository  #41 Search ranking") : QStringLiteral("synthetic-owner/synthetic-repository  Search ranking"));
			Window.present_local_draft(draft(aAssociated, aShown));
			settle();
		}

		core::workbench_interaction_state       State{ };
		std::vector<core::file_receipt_command> Commands;
		std::vector<std::string>                Asked;
		qt::workbench_window                    Window;
	};

	[[nodiscard]] auto title_of(const qt::workbench_window& aWindow) -> QString { return aWindow.identity_label()->text(); }

	[[nodiscard]] auto chip_of(const qt::workbench_window& aWindow) -> QLabel* { return qobject_cast<QLabel*>(aWindow.strip_draft_chip()); }

	[[nodiscard]] auto track_shown(const qt::workbench_window& aWindow) -> bool
	{
		const auto* const track = aWindow.findChild<QAction*>(QStringLiteral("workbenchProgressTrackAction"));
		const auto* const seen  = aWindow.findChild<QToolButton*>(QStringLiteral("workbenchProgressSeenStep"));
		return track != nullptr && track->isVisible() && seen != nullptr && seen->isVisible();
	}

	[[nodiscard]] auto step(const qt::workbench_window& aWindow, const char* const aName) -> QToolButton*
	{
		return aWindow.findChild<QToolButton*>(QString::fromLatin1(aName));
	}

	/// The mark the Files tree draws on a worktree file's row; -1 for none.
	[[nodiscard]] auto tree_mark(const qt::workbench_window& aWindow, const char* const aPath) -> int
	{
		const auto* const model = aWindow.files_tree()->tree_model();
		const auto        index = model->index_for_file(core::local_presentation_file(draft_id, aPath));
		return index.isValid() ? index.data(qt::files_tree_model::progress_role).toInt() : -2;
	}

	[[nodiscard]] auto as_int(const core::file_progress_mark aMark) -> int { return static_cast<int>(aMark); }

	/// The owner's case: their pull request is on GitHub and has a worktree.
	void a_published_pull_request_with_a_worktree()
	{
		auto  shown  = core_window{ };
		auto& window = shown.Window;
		shown.read_pull_request(false);
		const auto named = title_of(window);
		// On the pull request itself, Author keeps the track beside its handoff.
		window.choose_modality(qt::review_modality::author);
		settle();
		expect(window.current_modality() == qt::review_modality::author && track_shown(window), "Author on the pull request itself has Seen, Read and Accept");
		expect(window.local_draft()->create_button()->isVisibleTo(&window), "and its handoff still fits beside them");
		window.choose_modality(qt::review_modality::review);
		settle();
		shown.show_worktree(true, accepted_path);
		window.choose_modality(qt::review_modality::author);
		settle();
		expect(window.showing_local_draft() && window.current_modality() == qt::review_modality::author, "the pull request's worktree shows, in Author");

		// Defect 2. It is not a local draft, and is named as its pull request.
		expect(!title_of(window).contains(QStringLiteral("Local"), Qt::CaseInsensitive), "a pull request on GitHub is not called local (" + title_of(window).toStdString() + ")");
		expect(title_of(window).contains(QStringLiteral("#41")) && title_of(window) == named, "the title row names the pull request as GitHub does (" + title_of(window).toStdString() + ")");
		expect(!window.strip_draft_shown(), "an open pull request wears no chip");

		// [[BPR-2691]]. Workflow does not call the open pull request a draft.
		auto* const workflow = window.local_draft()->workflow();
		expect(workflow->headline()->text() == QStringLiteral("Revising my pull request #41"), "Workflow names the pull request being revised (" + workflow->headline()->text().toStdString() + ")");
		expect(workflow->row_text("pull-request").contains(QStringLiteral("The pull request is on GitHub")) && !workflow->text().contains(QStringLiteral("draft pull request"), Qt::CaseInsensitive),
			   "and its step says the pull request is on GitHub, not a draft (" + workflow->text().toStdString() + ")");
		expect(window.local_draft()->create_button()->text() == QStringLiteral("Publish update…"), "its handoff publishes an update, not Ready for review (" + window.local_draft()->create_button()->text().toStdString() + ")");

		// Defect 1. Its files keep their marks, and the bar its controls.
		expect(tree_mark(window, accepted_path) == as_int(core::file_progress_mark::accepted), "the accepted file is marked accepted in Files (" + std::to_string(tree_mark(window, accepted_path)) + ")");
		expect(tree_mark(window, seen_path) == as_int(core::file_progress_mark::seen), "the seen file is marked seen in Files (" + std::to_string(tree_mark(window, seen_path)) + ")");
		expect(tree_mark(window, unpushed_path) == -1, "a file the pull request does not have yet has no mark");
		expect(track_shown(window), "Author's bar has Seen, Read and Accept");
		window.choose_modality(qt::review_modality::review);
		settle();
		expect(track_shown(window), "Review's bar has Seen, Read and Accept");
		window.choose_modality(qt::review_modality::author);
		settle();

		// The controls are the pull request's file's at the path in front.
		auto* const seen   = step(window, "workbenchProgressSeenStep");
		auto* const read   = step(window, "workbenchProgressReadStep");
		auto* const accept = step(window, "workbenchAcceptFileButton");
		expect(shown.Asked == std::vector<std::string>{ accepted_path }, "the window asks once for the progress of the file in front");
		expect(!seen->isEnabled() && !accept->isEnabled() && seen->toolTip().contains(QStringLiteral("Reading")), "until it is answered the steps rest and say why (" + seen->toolTip().toStdString() + ")");
		auto receipt     = core::file_receipt{ .File = core::file_identity_of(accepted_path), .Material = material(7U) };
		receipt.Read     = core::file_read_state::read;
		receipt.Accepted = true;
		window.publish(application::project_file_receipt_actions(receipt));
		settle();
		expect(seen->isChecked() && read->isChecked() && accept->isEnabled() && accept->defaultAction()->isChecked(), "answered, the track shows the file read and accepted");
		accept->click();
		settle();
		expect(shown.Commands == std::vector{ core::file_receipt_command{ .File = receipt.File, .Material = receipt.Material, .Kind = core::file_receipt_command_kind::revoke_acceptance } },
			   "Accept acts on the pull request's file, by its own material");
		// The ledger answers; the pull request's overview moves its row, and
		// the worktree's tree follows it.
		receipt.Accepted = false;
		window.publish(application::project_file_receipt_actions(receipt));
		const auto moved = overview(core::file_progress_mark::read);
		window.publish(application::overview_receipt_update{ .Rows = { moved.Files[1] } });
		settle();
		expect(!accept->defaultAction()->isChecked() && tree_mark(window, accepted_path) == as_int(core::file_progress_mark::read), "the revoked file is read, not accepted, on the bar and in Files");

		// Another file in front: its progress is asked for, and the receipt
		// of the file before never stands in for it.
		window.present_local_draft(draft(true, seen_path));
		settle();
		expect(shown.Asked.size() == 2U && shown.Asked.back() == seen_path, "the next file's progress is asked for");
		expect(!seen->isEnabled() && !seen->isChecked() && !accept->isEnabled(), "the track rests until that file's receipt arrives");
		accept->click();
		settle();
		expect(shown.Commands.size() == 1U, "a resting Accept sends nothing");
		auto other = core::file_receipt{ .File = core::file_identity_of(seen_path), .Material = material(9U) };
		other.Read = core::file_read_state::seen;
		window.publish(application::project_file_receipt_actions(other));
		settle();
		expect(seen->isChecked() && !read->isChecked() && read->isEnabled(), "that file is seen, and Read is offered");
		read->click();
		settle();
		expect(shown.Commands.size() == 2U && shown.Commands.back() == core::file_receipt_command{ .File = other.File, .Material = other.Material, .Kind = core::file_receipt_command_kind::mark_read },
			   "Read marks the pull request's file read");

		// The pull request's own selection is read again behind the
		// worktree and its receipt replaces this one: this file's is asked
		// for again, and the other never reaches the steps.
		window.publish(application::project_file_receipt_actions(receipt));
		settle();
		expect(shown.Asked.size() == 3U && shown.Asked.back() == seen_path && !seen->isEnabled() && !seen->isChecked(), "another file's receipt rests the track and this file's is asked for again");
		window.publish(application::project_file_receipt_actions(other));
		settle();
		expect(seen->isChecked() && shown.Asked.size() == 3U, "answered again, the track is this file's");
		// Two answers cannot chase each other: the asks are bounded.
		for (auto round = 0; round < 8; ++round) {
			window.publish(application::project_file_receipt_actions(receipt));
			settle();
		}
		expect(shown.Asked.size() == 5U, "a receipt that keeps being replaced is asked for four times in all, no more (" + std::to_string(shown.Asked.size()) + ")");
		window.publish(application::project_file_receipt_actions(other));
		settle();

		// A file committed here and not pushed: the pull request has none.
		window.present_local_draft(draft(true, unpushed_path));
		settle();
		expect(shown.Asked.size() == 5U, "nothing is asked for a file the pull request does not have");
		expect(track_shown(window) && !seen->isEnabled() && !accept->isEnabled() && seen->toolTip().contains(QStringLiteral("not in the pull request")),
			   "its track rests and says why (" + seen->toolTip().toStdString() + ")");

		// Leaving the worktree, the pull request is as it was.
		window.leave_local_draft();
		settle();
		expect(title_of(window) == named && track_shown(window), "the worktree left, the pull request's own title and track stand");
		expect(shown.Asked.size() == 6U && shown.Asked.back().empty(), "and the selected file's own receipt is asked back, once");
		expect(!step(window, "workbenchProgressSeenStep")->isChecked(), "a worktree file's receipt does not stand in for the selected file's");
		std::cout << "published-pull-request-worktree:pass\n";
	}

	/// A draft pull request's worktree wears GitHub's own chip.
	void a_draft_pull_requests_worktree()
	{
		auto  shown  = core_window{ };
		auto& window = shown.Window;
		shown.read_pull_request(true);
		expect(window.strip_draft_shown() && chip_of(window)->text() == QStringLiteral("Draft"), "a draft pull request wears Draft");
		shown.show_worktree(true, accepted_path);
		expect(!title_of(window).contains(QStringLiteral("Local"), Qt::CaseInsensitive), "its worktree is not called local (" + title_of(window).toStdString() + ")");
		expect(window.strip_draft_shown() && chip_of(window)->text() == QStringLiteral("Draft"), "its worktree wears Draft, as GitHub says");
		auto* const workflow = window.local_draft()->workflow();
		expect(workflow->headline()->text() == QStringLiteral("Draft pull request #41") && workflow->row_text("pull-request").contains(QStringLiteral("The draft pull request is on GitHub")),
			   "[[BPR-2691]]: GitHub says it is a draft, and Workflow says so (" + workflow->text().toStdString() + ")");
		std::cout << "draft-pull-request-worktree:pass\n";
	}

	/// Defect 3. A local draft with no pull request wears the chip Local.
	void a_local_draft()
	{
		auto  shown  = core_window{ };
		auto& window = shown.Window;
		shown.show_worktree(false, accepted_path);
		window.choose_modality(qt::review_modality::author);
		settle();
		expect(window.showing_local_draft(), "the local draft shows");
		expect(!title_of(window).contains(QStringLiteral("Local draft")) && !title_of(window).contains(QChar{ 0x00B7 }), "the title row has no trailing words (" + title_of(window).toStdString() + ")");
		expect(title_of(window).contains(QStringLiteral("Search ranking")), "it is named by its title");
		auto* const chip = chip_of(window);
		expect(window.strip_draft_shown() && chip != nullptr && chip->isVisible(), "a chip stands beside the name, where Draft stands");
		expect(chip->text() == QStringLiteral("Local"), "the chip says Local (" + chip->text().toStdString() + ")");
		expect(chip->accessibleName().contains(QStringLiteral("Local draft")) && chip->toolTip().contains(QStringLiteral("only on this computer")), "and says what that means to a screen reader and on hover");
		// Decided: nothing is on GitHub to keep progress against.
		expect(!track_shown(window), "a local draft has no Seen, Read and Accept");
		expect(tree_mark(window, accepted_path) == -1, "and no marks in Files");
		expect(shown.Asked.empty(), "and asks for no progress");
		// Read later, the draft is still local: another pull request's
		// progress is not its own.
		shown.read_pull_request(false);
		expect(chip_of(window)->text() == QStringLiteral("Local") && window.strip_draft_shown() && !track_shown(window) && tree_mark(window, accepted_path) == -1,
			   "a pull request read behind it changes nothing");
		window.leave_local_draft();
		settle();
		expect(!window.strip_draft_shown(), "the draft left, the open pull request wears no chip");
		expect(shown.Asked.empty(), "nothing was asked, so nothing is asked back");
		std::cout << "local-draft-chip:pass\n";
	}

	/// A worktree whose pull request the window has not read names it from
	/// the draft and waits for the read.
	void a_worktree_whose_pull_request_is_not_read()
	{
		auto  shown  = core_window{ };
		auto& window = shown.Window;
		shown.show_worktree(true, accepted_path);
		window.choose_modality(qt::review_modality::author);
		settle();
		expect(!title_of(window).contains(QStringLiteral("Local"), Qt::CaseInsensitive) && title_of(window).contains(QStringLiteral("#41")), "it is named as its pull request (" + title_of(window).toStdString() + ")");
		expect(!window.strip_draft_shown(), "and wears no chip: GitHub has not said it is a draft");
		expect(track_shown(window) && !step(window, "workbenchProgressSeenStep")->isEnabled() && tree_mark(window, accepted_path) == -1, "its progress waits for the read");
		expect(step(window, "workbenchProgressSeenStep")->toolTip().contains(QStringLiteral("until the pull request is read")), "and says so");
		expect(shown.Asked.empty(), "nothing is asked before the read");
		shown.read_pull_request(false);
		expect(tree_mark(window, accepted_path) == as_int(core::file_progress_mark::accepted) && shown.Asked == std::vector<std::string>{ accepted_path },
			   "read, the marks arrive and the file's progress is asked for");
		std::cout << "worktree-before-its-read:pass\n";
	}

	/// [[BPR-2691]]. Home's In preparation rows: Local, in its chip, only for
	/// a draft with no pull request; a draft on GitHub is named as its pull
	/// request.
	void home_in_preparation_rows()
	{
		auto window = qt::workbench_window{ };
		window.resize(1280, 800);
		window.show();
		settle();
		auto local                           = draft(false, { }).Draft.value();
		auto published                       = local;
		published.Id                         = core::local_draft_id{ std::string(32U, '2') };
		published.Title                      = "Published ranking";
		published.Publication                = core::local_draft_publication{ };
		published.Publication->Journal.Phase = core::local_publication_phase::linked;
		published.Publication->Journal.Link  = core::local_publication_link{ .Number = 418U, .Draft = false };
		const auto row                       = [](const core::local_draft& aDraft) {
			return application::local_draft_home_row{ .Id         = aDraft.Id,
													  .Title      = "Search ranking",
													  .Repository = "synthetic-owner/synthetic-repository",
													  .Branch     = aDraft.Branch,
													  .Updated    = 1,
													  .Shown      = core::decide_preparation_row(aDraft) };
		};
		window.present_local_drafts({ .InPreparation = { row(local), row(published) } });
		settle();
		auto* const rows = window.home_drafts_list();
		expect(rows->count() == 2, "two rows in preparation");
		const auto first  = rows->item(0);
		const auto second = rows->item(1);
		expect(first->text().endsWith(QStringLiteral("Local draft, not on GitHub")) && first->data(Qt::UserRole + 14).toBool() && first->data(Qt::UserRole + 15).toString() == QStringLiteral("Local"),
			   "a local draft wears the Local chip (" + first->text().toStdString() + ")");
		expect(!second->text().contains(QStringLiteral("Local"), Qt::CaseInsensitive) && !second->text().contains(QStringLiteral("draft"), Qt::CaseInsensitive)
				   && second->text().endsWith(QStringLiteral("Pull request #418, on GitHub")) && !second->data(Qt::UserRole + 14).toBool()
				   && second->data(Qt::UserRole + 15).toString() == QStringLiteral("Pull request #418") && second->toolTip().startsWith(QStringLiteral("Pull request #418, on GitHub")),
			   "a draft on GitHub is named as its pull request, never Local or a draft (" + second->text().toStdString() + " / " + second->toolTip().toStdString() + ")");
		// The rows paint: the chip and the words, at 26 px.
		const auto picture = rows->viewport()->grab();
		expect(!picture.isNull() && rows->visualItemRect(first).height() == 26, "the rows paint, one 26 px line each");
		if (const auto folder = qEnvironmentVariable("BPR_ATTENDED_SAMPLE_RENDERS"); !folder.isEmpty()) {
			static_cast<void>(window.grab().save(folder + QStringLiteral("/home-in-preparation.png"), "PNG"));
		}
		std::cout << "home-in-preparation:pass\n";
	}
} // namespace

auto main(int argc, char** argv) -> int
{
	auto application = QApplication{ argc, argv };
	// `--only NAME` runs one case, for a look at one defect alone.
	const auto arguments = QApplication::arguments();
	const auto only      = arguments.size() == 3 && arguments[1] == QStringLiteral("--only") ? arguments[2] : QString{ };
	const auto wanted    = [&only](const char* const aName) { return only.isEmpty() || only == QLatin1String{ aName }; };
	if (wanted("published")) {
		a_published_pull_request_with_a_worktree();
	}
	if (wanted("draft-pull-request")) {
		a_draft_pull_requests_worktree();
	}
	if (wanted("local-draft")) {
		a_local_draft();
	}
	if (wanted("unread")) {
		a_worktree_whose_pull_request_is_not_read();
	}
	if (wanted("home")) {
		home_in_preparation_rows();
	}
	std::cout << "published-worktree:pass\n";
	return EXIT_SUCCESS;
}
