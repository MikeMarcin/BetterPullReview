/// \file
/// \brief [[BPR-2645]]. Command-B (Ctrl+B) hides and shows the drawers in
/// every mode that has them, with the comparison or a report's tab in front
/// and the keyboard in it.
///
/// The owner, on a frozen build of a local draft in Author with Feedback's
/// report in front: "it seems like cmd+b is completely broken for hiding and
/// showing drawers." Each case runs the window on the real core, as the
/// host does: every gesture is a transition and what the core decided comes
/// back as the host would publish it, so the command is enabled only where
/// the core offers it.

#include "../support/document_tab_stand_in.hpp"
#include "../support/window_system_keys.hpp"
#include "bpr/application/local_draft_workbench.hpp"
#include "bpr/application/workbench_runtime_ports.hpp"
#include "bpr/core/feedback_items.hpp"
#include "bpr/core/local_draft.hpp"
#include "bpr/core/workbench_interaction.hpp"
#include "bpr/qt/agent_report_view.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/workbench_drawer.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QAction>
#include <QApplication>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QWidget>

#include <array>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <variant>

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
	void deliver_key(qt::workbench_window& aWindow, const int aKey, const Qt::KeyboardModifiers aModifiers)
	{
		tests::window_system_key(aWindow, aKey, aModifiers);
		settle();
	}

	[[nodiscard]] auto oid(const char aDigit) -> core::git_commit_oid { return core::parse_git_commit_oid(std::string(40U, aDigit)).value(); }

	/// A draft on `feature/search`, associated with its pull request #41.
	[[nodiscard]] auto associated_draft() -> application::local_draft_workbench_projection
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
		made->Association  = core::local_draft_association{ .Host = "github.com", .Owner = "synthetic-owner", .Name = "synthetic-repository", .Number = 41U, .HeadRef = "feature/search" };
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
				Toggles += std::holds_alternative<core::toggle_workbench_drawers_intent>(aIntent) ? 1 : 0;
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

		/// The drawers open on screen: Files, Comments, Repositories.
		[[nodiscard]] auto open_drawers() const -> std::array<bool, 3>
		{
			const auto open = [](const qt::workbench_drawer_panel* aPanel) {
				return aPanel->state() == core::workbench_drawer_state::expanded && aPanel->isVisible();
			};
			return { open(Window.files_drawer()), open(Window.conversations_drawer()), open(Window.repositories_drawer()) };
		}

		[[nodiscard]] auto any_open() const -> bool
		{
			const auto open = open_drawers();
			return open[0] || open[1] || open[2];
		}

		core::workbench_interaction_state State{ };
		int                               Toggles = 0;
		/// A local draft's drawers are the window's own: no gesture of them
		/// reaches the core.
		bool                 Local = false;
		qt::workbench_window Window;
	};

	/// The part itself when it takes the keyboard, or its first shown part
	/// that does.
	[[nodiscard]] auto keyboard_stop(QWidget& aPage) -> QWidget*
	{
		if (aPage.focusPolicy() != Qt::NoFocus) {
			return &aPage;
		}
		for (auto* const part : aPage.findChildren<QWidget*>()) {
			if (part->focusPolicy() != Qt::NoFocus && part->isVisible() && part->isEnabled()) {
				return part;
			}
		}
		return nullptr;
	}

	/// Command-B hides every open drawer, and again shows exactly those; the
	/// keyboard stays where it was. A pull request's gesture goes to the
	/// core; a local draft's stays in the window.
	void hides_and_shows(core_window& aWindow, const std::string& aWhere)
	{
		auto* const action   = aWindow.Window.toggle_drawers_action();
		const auto  open     = aWindow.open_drawers();
		auto* const keyboard = QApplication::focusWidget();
		const auto  inDrawer = keyboard != nullptr
			&& (aWindow.Window.files_drawer()->isAncestorOf(keyboard) || aWindow.Window.conversations_drawer()->isAncestorOf(keyboard));
		expect(aWindow.any_open(), aWhere + ": a drawer is open to begin with");
		expect(action->isEnabled() && !action->isChecked(), aWhere + ": Hide Drawers is offered (" + action->toolTip().toStdString() + ")");
		const auto before = aWindow.Toggles;
		const auto step   = aWindow.Local ? 0 : 1;
		deliver_key(aWindow.Window, Qt::Key_B, Qt::ControlModifier);
		expect(aWindow.Toggles == before + step && !aWindow.any_open() && action->isChecked(), aWhere + ": Command-B hides every drawer");
		expect(action->isEnabled() && action->toolTip().startsWith(QStringLiteral("Show ")), aWhere + ": hidden, the command offers to show them (" + action->toolTip().toStdString() + ")");
		// A drawer that held the keyboard hands it to the page in front.
		auto* const after = QApplication::focusWidget();
		expect(inDrawer ? after != nullptr && after->isVisible() && aWindow.Window.document_column()->isAncestorOf(after) : after == keyboard,
			   aWhere + ": the keyboard is in the page in front");
		deliver_key(aWindow.Window, Qt::Key_B, Qt::ControlModifier);
		expect(aWindow.Toggles == before + 2 * step && aWindow.open_drawers() == open && !action->isChecked(), aWhere + ": Command-B again shows exactly those drawers");
		expect(QApplication::focusWidget() == after, aWhere + ": showing them leaves the keyboard where it was");
	}

	/// Command-B with the keyboard in \p aPage hides every open drawer, and
	/// again shows them.
	void hides_and_shows(core_window& aWindow, QWidget& aPage, const std::string& aWhere)
	{
		auto* const stop = keyboard_stop(aPage);
		expect(stop != nullptr, aWhere + ": the page in front takes the keyboard");
		stop->setFocus(Qt::OtherFocusReason);
		settle();
		expect(QApplication::focusWidget() == stop, aWhere + ": the keyboard is in the page in front");
		hides_and_shows(aWindow, aWhere);
	}

	/// A pull request of the viewer's in Review and in Author, with the code
	/// in front and then an agent's report.
	void a_pull_request_in_each_mode()
	{
		for (const auto mode : { qt::review_modality::review, qt::review_modality::author }) {
			const auto where  = std::string{ "pull request in " } + (mode == qt::review_modality::review ? "Review" : "Author");
			auto       shown  = core_window{ };
			auto&      window = shown.Window;
			window.set_pull_request_author_case(core::author_case::open_pull_request);
			window.choose_modality(qt::review_modality::overview);
			settle();
			expect(!window.toggle_drawers_action()->isEnabled(), where + ": Overview keeps the drawers closed");
			window.choose_modality(mode);
			settle();
			expect(window.current_modality() == mode, where + ": the mode shows");
			hides_and_shows(shown, *window.comparison_surface()->right_pane(), where + " with the code in front");
			auto report     = qt::agent_report_document{ };
			report.Turn     = 1U;
			report.Title    = QStringLiteral("Review of #41");
			report.Markdown = QStringLiteral("# Review of #41\n\nA summary.\n");
			window.open_report("turn:1", report);
			settle();
			expect(window.report_shown() && window.report_view()->isVisible(), where + ": the report's tab is in front");
			hides_and_shows(shown, *window.report_view(), where + " with a report in front");
			hides_and_shows(shown, *window.conversations_drawer(), where + " with a report in front and the keyboard in its chats");
		}
		std::cout << "pull-request-every-mode:pass\n";
	}

	/// The owner's case: a pull request read in Overview, Address feedback
	/// opens its local draft, and Feedback's report is in front. Then the
	/// draft's Review.
	void a_local_draft_in_each_mode()
	{
		for (const auto mode : { qt::review_modality::author, qt::review_modality::review }) {
			const auto where  = std::string{ "local draft in " } + (mode == qt::review_modality::review ? "Review" : "Author");
			auto       shown  = core_window{ };
			auto&      window = shown.Window;
			window.choose_modality(qt::review_modality::overview);
			settle();
			shown.Local = true;
			window.show_local_draft(QStringLiteral("Search ranking"));
			window.set_feedback_source(feedback_source());
			window.present_local_draft(associated_draft());
			settle();
			window.choose_modality(qt::review_modality::review);
			window.choose_modality(mode);
			settle();
			expect(window.current_modality() == mode, where + ": the mode shows");
			hides_and_shows(shown, *window.comparison_surface()->right_pane(), where + " with the comparison in front");
			// Open Feedback Report pressed in the Workflow's Feedback row
			// ([[BPR-2653]]): the keyboard is wherever the press left it.
			if (mode == qt::review_modality::author) {
				window.author_tabs()->setCurrentIndex(0);
				settle();
				auto* const open = window.feedback_open_report_button();
				expect(window.author_tabs()->count() == 2 && open != nullptr && open->isVisible(), where + ": the Workflow's Feedback row offers Open Feedback Report");
				open->setFocus(Qt::MouseFocusReason);
				open->click();
			} else {
				window.open_feedback_report();
			}
			settle();
			expect(window.feedback_report_shown() && window.author_feedback_page()->isVisible(), where + ": Feedback's report is in front");
			hides_and_shows(shown, where + " with Feedback's report just opened");
			hides_and_shows(shown, *window.author_feedback_page(), where + " with Feedback's report in front and the keyboard in it");
			hides_and_shows(shown, *window.conversations_drawer(), where + " with Feedback's report in front and the keyboard in its chats");
			// The draft's Overview shows no drawer, as a pull request's keeps
			// every one closed, and says so.
			const auto before = shown.open_drawers();
			window.choose_modality(qt::review_modality::overview);
			settle();
			auto* const action = window.toggle_drawers_action();
			expect(!action->isEnabled() && action->toolTip() == QStringLiteral("Overview keeps every drawer closed"), where + ": the draft's Overview disables the command and says why");
			deliver_key(window, Qt::Key_B, Qt::ControlModifier);
			window.choose_modality(mode);
			settle();
			expect(action->isEnabled() && shown.open_drawers() == before, where + ": a key pressed there changed nothing, and back in the mode it is offered again");
		}
		std::cout << "local-draft-every-mode:pass\n";
	}
}

auto main(int argc, char** argv) -> int
{
	auto application = QApplication{ argc, argv };
	a_pull_request_in_each_mode();
	a_local_draft_in_each_mode();
	std::cout << "hide-drawers-every-mode:pass\n";
	return EXIT_SUCCESS;
}
