/// \file
/// \brief [[BPR-2652]]. Command-3 (Ctrl+3) and Discuss's segment enter
/// Discuss from every mode wherever Discuss is meaningful, and where it is
/// not, both are disabled and say why.
///
/// The owner, on a frozen build of a pull request opened as a local draft
/// with a worktree, in Author with Feedback's report in front: "discuss
/// (cmd+3) doesn't work at all." Each case runs the window on the real core,
/// as the host does, and sends the key through the window system.

#include "../support/document_tab_stand_in.hpp"
#include "../support/window_system_keys.hpp"
#include "bpr/application/github_projection.hpp"
#include "bpr/application/local_draft_workbench.hpp"
#include "bpr/application/workbench_runtime_ports.hpp"
#include "bpr/core/feedback_items.hpp"
#include "bpr/core/local_draft.hpp"
#include "bpr/core/workbench_interaction.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"
#include "bpr/qt/workbench_drawer.hpp"
#include "bpr/qt/workbench_strip.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QAction>
#include <QApplication>
#include <QToolButton>
#include <QWidget>

#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>

namespace {
	using namespace bpr;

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

	/// One key as the window system reports it: through the shortcut map
	/// and the focus, as a hand presses it.
	void deliver_key(qt::workbench_window& aWindow, const int aKey)
	{
		tests::window_system_key(aWindow, aKey, Qt::ControlModifier);
		settle();
	}

	[[nodiscard]] auto name_of(const qt::review_modality aMode) -> std::string { return qt::review_modality_title(aMode).toStdString(); }

	[[nodiscard]] auto key_of(const qt::review_modality aMode) -> int
	{
		switch (aMode) {
		case qt::review_modality::overview: return Qt::Key_1;
		case qt::review_modality::review:   return Qt::Key_2;
		case qt::review_modality::discuss:  return Qt::Key_3;
		case qt::review_modality::author:   return Qt::Key_4;
		}
		return Qt::Key_2;
	}

	[[nodiscard]] auto oid(const char aDigit) -> core::git_commit_oid { return core::parse_git_commit_oid(std::string(40U, aDigit)).value(); }

	/// A draft on `feature/search`; associated with its pull request #41
	/// when \p aAssociated, as Address feedback opens it.
	[[nodiscard]] auto draft(const bool aAssociated) -> application::local_draft_workbench_projection
	{
		auto first                     = core::local_draft_candidate{ };
		first.Head                     = oid('a');
		first.TargetTip                = oid('b');
		first.Base                     = oid('c');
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
		auto made                      = core::create_local_draft({ }, { std::string(32U, '1') }, worktree, "feature/search", target, { }, first, 100);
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
		return projected;
	}

	[[nodiscard]] auto feedback_source() -> core::feedback_source
	{
		auto source    = core::feedback_source{ .Host = "github.com", .Repository = "synthetic-owner/synthetic-repository", .Number = 41U, .Viewer = "synthetic-author", .Head = std::string(40U, 'a'), .ThreadsRead = true };
		source.Threads = { { .Id = "T1", .Path = "src/search.cpp", .Line = 4U, .OriginalLine = 4U, .Posts = { { .Id = "c1", .Author = "synthetic-reviewer", .Body = "issue: The rank is read before it is set." } } } };
		return source;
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

		/// Pull request #41 read from GitHub, with one review thread.
		void read_pull_request()
		{
			Window.publish(application::github_presentation_update{
				.PullRequest = application::github_pull_request_projection{
					.Owner                  = "synthetic-owner",
					.RepositoryName         = "synthetic-repository",
					.Number                 = core::pull_request_number{ 41U },
					.Title                  = "Search ranking",
					.AuthorLogin            = "synthetic-author",
					.ReviewThreadCount      = 1U,
					.ReviewThreadsAvailable = true,
					.Conversations          = {
						application::github_conversation_projection{
							.Id                 = "review-thread:T1",
							.Kind               = application::github_conversation_kind::review_thread,
							.Body               = "issue: The rank is read before it is set.",
							.Path               = "src/search.cpp",
							.Line               = 4U,
							.DiffSide           = application::github_conversation_diff_side::right,
							.AnchorAvailability = application::github_conversation_anchor_availability::current,
						},
					},
				},
			});
			settle();
		}

		core::workbench_interaction_state State{ };
		qt::workbench_window              Window;
	};

	/// Discuss is the page: the mode shows, its conversation fills the
	/// centre, and neither the code nor the Overview shows.
	[[nodiscard]] auto discuss_shown(const qt::workbench_window& aWindow) -> bool
	{
		auto* const panel = aWindow.conversation_panel();
		return aWindow.current_modality() == qt::review_modality::discuss && panel->isVisible() && !aWindow.conversations_drawer()->isAncestorOf(panel)
			&& !aWindow.comparison_surface()->isVisible() && !aWindow.overview_page()->isVisible();
	}

	[[nodiscard]] auto offered(const qt::workbench_window& aWindow) -> bool
	{
		auto* const strip = aWindow.modality();
		return strip->action(qt::review_modality::discuss)->isEnabled() && strip->button(qt::review_modality::discuss)->isEnabled();
	}

	/// From \p aFrom, Command-3 enters Discuss; its key back returns there.
	void enters_from(core_window& aShown, const qt::review_modality aFrom, const std::string& aWhere)
	{
		auto& window = aShown.Window;
		deliver_key(window, key_of(aFrom));
		expect(window.current_modality() == aFrom, aWhere + ": " + name_of(aFrom) + "'s key shows " + name_of(aFrom));
		expect(offered(window), aWhere + " in " + name_of(aFrom) + ": Discuss is offered (" + window.modality()->button(qt::review_modality::discuss)->toolTip().toStdString() + ")");
		deliver_key(window, Qt::Key_3);
		expect(discuss_shown(window), aWhere + ": Command-3 from " + name_of(aFrom) + " shows Discuss");
		expect(window.modality()->button(qt::review_modality::discuss)->isChecked(), aWhere + ": Discuss's segment is the open one");
		expect(window.conversation_panel()->cards()->cards().size() == 1U, aWhere + ": Discuss lists the pull request's thread");
		expect(!window.toggle_drawers_action()->isEnabled(), aWhere + ": in Discuss the conversation is the page, and Hide Drawers says so");
		deliver_key(window, key_of(aFrom));
		expect(window.current_modality() == aFrom && !discuss_shown(window), aWhere + ": back from Discuss to " + name_of(aFrom));
		// Author shows the code, or Feedback's report where it stood in front.
		const auto page = aFrom == qt::review_modality::overview ? window.overview_page()->isVisible()
																 : window.comparison_surface()->isVisible() || (aFrom == qt::review_modality::author && window.feedback_report_shown() && window.author_feedback_page()->isVisible());
		expect(page, aWhere + ": " + name_of(aFrom) + "'s page shows again");
	}

	/// The segment enters Discuss as the key does.
	void the_segment_enters(core_window& aShown, const std::string& aWhere)
	{
		auto& window = aShown.Window;
		deliver_key(window, Qt::Key_2);
		window.modality()->button(qt::review_modality::discuss)->click();
		settle();
		expect(discuss_shown(window), aWhere + ": Discuss's segment shows Discuss");
		deliver_key(window, Qt::Key_2);
	}

	/// A pull request read from GitHub: anyone's, and the viewer's own in
	/// Author too.
	void a_pull_request_in_every_mode()
	{
		for (const auto own : { false, true }) {
			const auto where  = std::string{ own ? "my pull request" : "someone's pull request" };
			auto       shown  = core_window{ };
			auto&      window = shown.Window;
			shown.read_pull_request();
			if (own) {
				window.set_pull_request_author_case(core::author_case::open_pull_request);
				settle();
			}
			for (const auto from : { qt::review_modality::overview, qt::review_modality::review, qt::review_modality::author }) {
				if (from == qt::review_modality::author && !own) {
					continue;
				}
				enters_from(shown, from, where);
			}
			the_segment_enters(shown, where);
		}
		std::cout << "pull-request-every-mode:pass\n";
	}

	/// The owner's case: a pull request read, Address feedback opens its
	/// local draft, and Feedback's report is in front in Author.
	void address_feedbacks_draft_in_every_mode()
	{
		const auto where  = std::string{ "Address feedback's draft" };
		auto       shown  = core_window{ };
		auto&      window = shown.Window;
		shown.read_pull_request();
		window.choose_modality(qt::review_modality::overview);
		settle();
		window.show_local_draft(QStringLiteral("Search ranking"));
		window.set_feedback_source(feedback_source());
		window.present_local_draft(draft(true));
		settle();
		window.choose_modality(qt::review_modality::author);
		settle();
		window.open_feedback_report();
		settle();
		expect(window.current_modality() == qt::review_modality::author && window.feedback_report_shown() && window.author_feedback_page()->isVisible(),
			   where + ": in Author with Feedback's report in front");
		expect(offered(window), where + ": Discuss is offered (" + window.modality()->button(qt::review_modality::discuss)->toolTip().toStdString() + ")");
		window.author_feedback_page()->setFocus(Qt::OtherFocusReason);
		deliver_key(window, Qt::Key_3);
		expect(discuss_shown(window), where + ": Command-3 from Author with Feedback's report in front shows Discuss");
		deliver_key(window, Qt::Key_4);
		expect(window.current_modality() == qt::review_modality::author && window.feedback_report_shown() && window.author_feedback_page()->isVisible(),
			   where + ": Command-4 returns to Author, the report in front");
		for (const auto from : { qt::review_modality::author, qt::review_modality::review, qt::review_modality::overview }) {
			enters_from(shown, from, where);
		}
		the_segment_enters(shown, where);
		// Discuss's two layouts: Command-J switches them in the draft's
		// Discuss as in a pull request's, and Review shows the code after.
		deliver_key(window, Qt::Key_3);
		expect(discuss_shown(window) && !window.discuss_list_shown(), where + ": Discuss opens on Cards");
		deliver_key(window, Qt::Key_J);
		expect(window.current_modality() == qt::review_modality::discuss && window.discuss_list_shown(), where + ": Command-J shows Discuss's Tree");
		deliver_key(window, Qt::Key_J);
		expect(discuss_shown(window) && !window.discuss_list_shown(), where + ": Command-J again shows Cards");
		deliver_key(window, Qt::Key_2);
		expect(window.current_modality() == qt::review_modality::review && window.comparison_surface()->isVisible() && !window.discuss_list_shown(), where + ": Review shows the code");
		std::cout << "address-feedback-draft-every-mode:pass\n";
	}

	/// Where Discuss means nothing the key and the segment are disabled and
	/// say why; the key changes nothing.
	void refused(core_window& aShown, const QString& aReason, const std::string& aWhere)
	{
		auto&       window = aShown.Window;
		auto* const strip  = window.modality();
		for (const auto from : { qt::review_modality::author, qt::review_modality::review, qt::review_modality::overview }) {
			window.choose_modality(from);
			settle();
			expect(!strip->action(qt::review_modality::discuss)->isEnabled() && !strip->button(qt::review_modality::discuss)->isEnabled(),
				   aWhere + " in " + name_of(from) + ": Discuss's key and segment are disabled");
			expect(strip->button(qt::review_modality::discuss)->toolTip() == aReason && strip->action(qt::review_modality::discuss)->toolTip() == aReason,
				   aWhere + ": they say why (" + strip->button(qt::review_modality::discuss)->toolTip().toStdString() + ")");
			deliver_key(window, Qt::Key_3);
			expect(window.current_modality() == from, aWhere + ": Command-3 in " + name_of(from) + " changes nothing");
		}
	}

	void a_draft_without_its_conversation()
	{
		{
			auto shown = core_window{ };
			shown.Window.show_local_draft(QStringLiteral("Search ranking"));
			shown.Window.present_local_draft(draft(false));
			settle();
			refused(shown, QStringLiteral("Discuss waits until the pull request exists."), "a draft with no pull request");
		}
		{
			auto shown = core_window{ };
			shown.Window.show_local_draft(QStringLiteral("Search ranking"));
			shown.Window.present_local_draft(draft(true));
			settle();
			refused(shown, QStringLiteral("Discuss waits until the pull request's conversation is read."), "a draft whose pull request is not read");
			// Read now, Discuss is offered; and the draft left, the pull
			// request's Discuss is as it was.
			shown.read_pull_request();
			enters_from(shown, qt::review_modality::review, "a draft whose pull request was read after");
			shown.Window.leave_local_draft();
			settle();
			expect(offered(shown.Window) && shown.Window.modality()->button(qt::review_modality::discuss)->toolTip().contains(QStringLiteral("threads")),
				   "the draft left, Discuss is offered with its own tooltip");
		}
		std::cout << "draft-without-conversation:pass\n";
	}
} // namespace

auto main(int argc, char** argv) -> int
{
	auto application = QApplication{ argc, argv };
	a_pull_request_in_every_mode();
	address_feedbacks_draft_in_every_mode();
	a_draft_without_its_conversation();
	std::cout << "discuss-every-mode:pass\n";
	return EXIT_SUCCESS;
}
