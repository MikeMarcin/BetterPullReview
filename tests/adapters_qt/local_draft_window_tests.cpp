/// \file
/// \brief The owner's notes on the local-draft look of 2026-11-13, each held
/// through the real widgets: the agent's commit-message nib sits beside Commit
/// and wears the agent accent, and it is the only agent control in Local
/// Changes (an accent inventory); the tooltips of the draft's additions and of
/// Local Changes are one short sentence; Home selects one row across its lists
/// and Escape in a list clears it; the draft's additions stand in the pull
/// request window's own slots (Local Changes a tab beside Files and Search).

#include "../support/cut_controls.hpp"
#include "../support/document_tab_stand_in.hpp"
#include "../support/present_while_editing.hpp"
#include "bpr/application/local_changes_host.hpp"
#include "bpr/application/local_draft_workbench.hpp"
#include "bpr/application/window_review_restoration_ports.hpp"
#include "bpr/core/author_source.hpp"
#include "bpr/core/local_changes.hpp"
#include "bpr/core/local_draft.hpp"
#include "bpr/core/local_draft_publication.hpp"
#include "bpr/core/local_presentation.hpp"
#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/author_source_notice_view.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/document_tab_strip.hpp"
#include "bpr/qt/files_tree.hpp"
#include "bpr/qt/local_changes_panel.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/local_draft_workflow_area.hpp"
#include "bpr/qt/tour_publication_surfaces.hpp"
#include "bpr/qt/view_picker.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QAbstractButton>
#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QIcon>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QStyle>
#include <QTabWidget>
#include <QToolButton>
#include <QTreeWidget>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <iostream>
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

	/// The colour the icon paints most, ignoring transparent pixels.
	auto icon_ink(const QIcon& aIcon) -> QColor
	{
		const auto image = aIcon.pixmap(QSize{ 32, 32 }).toImage();
		auto       best  = QColor{ };
		auto       alpha = 0;
		for (int y = 0; y < image.height(); ++y) {
			for (int x = 0; x < image.width(); ++x) {
				const auto pixel = image.pixelColor(x, y);
				if (pixel.alpha() > alpha) {
					alpha = pixel.alpha();
					best  = pixel;
				}
			}
		}
		return best;
	}

	auto close(const QColor& aLeft, const QColor& aRight) -> bool
	{
		return std::abs(aLeft.red() - aRight.red()) <= 24 && std::abs(aLeft.green() - aRight.green()) <= 24 && std::abs(aLeft.blue() - aRight.blue()) <= 24;
	}

	/// Every button, check box and radio button shown is drawn whole.
	void whole_controls(QWidget& aRoot, const std::string_view aWhere)
	{
		const auto cut = tests::cut_controls(aRoot);
		for (const auto& line : cut) {
			std::cerr << "cut control in " << aWhere << ": " << line << '\n';
		}
		expect(cut.empty(), "every control is drawn whole");
	}

	/// One short sentence: at most 60 characters and no second clause.
	void short_tooltips(const QWidget& aRoot, const std::string_view aWhere)
	{
		auto fine = true;
		for (auto* const widget : aRoot.findChildren<QWidget*>()) {
			const auto tip = widget->toolTip();
			// [[BPR-2196]]. A Workflow row's name and state keep their
			// explanation in the tooltip (the accepted rework: one line per
			// action, the explanations in a tooltip); every control's is short.
			const auto name = widget->objectName();
			if (tip.isEmpty() || name == QStringLiteral("localDraftWorkflowState") || name == QStringLiteral("localDraftWorkflowTask")) {
				continue;
			}
			if (tip.size() > 60 || tip.contains(QLatin1Char{ ';' }) || tip.contains(QLatin1Char{ '\n' })) {
				std::cerr << "long tooltip in " << aWhere << " (" << widget->objectName().toStdString() << "): " << tip.toStdString() << '\n';
				fine = false;
			}
		}
		expect(fine, "every tooltip is one short sentence");
	}

	void the_nib_is_beside_commit_in_the_accent()
	{
		auto host  = QWidget{ };
		auto panel = qt::local_changes_panel{ &host };
		host.resize(360, 700);
		host.show();
		QApplication::processEvents();
		auto* const nib    = panel.suggest_button();
		auto* const commit = panel.commit_button();
		expect(nib->parentWidget() == commit->parentWidget() && nib->geometry().right() < commit->geometry().left()
				   && std::abs(nib->geometry().center().y() - commit->geometry().center().y()) <= 4,
			   "the nib sits immediately left of Commit, on its row");
		expect(std::abs(nib->geometry().center().y() - panel.subject()->geometry().center().y()) > 4, "and not beside the subject");
		// The accent inventory: the nib is Local Changes' one agent control, and it wears the accent.
		auto agents = 0;
		for (auto* const widget : panel.findChildren<QWidget*>()) {
			agents += qt::agent_run_control(*widget) ? 1 : 0;
		}
		expect(agents == 1 && qt::agent_run_control(*nib), "the nib is the one agent control");
		const auto accent = qt::agent_accent(panel.palette());
		expect(nib->palette().color(QPalette::Active, QPalette::ButtonText) == accent, "its ink is the agent accent");
		expect(close(icon_ink(nib->icon()), accent), "the nib glyph itself is painted in the agent accent");
		short_tooltips(panel, "Local Changes");
		std::cout << "nib-beside-commit:pass\n";
	}

	void the_draft_parts_stand_in_the_window()
	{
		auto window = qt::workbench_window{ };
		window.resize(1280, 800);
		window.show();
		QApplication::processEvents();
		auto* const parts = window.local_draft();
		expect(parts != nullptr, "the window builds the draft's additions");
		auto* const tabs = window.file_search_tabs();
		expect(tabs->tabText(0) == QStringLiteral("Files") && tabs->tabText(1) == QStringLiteral("Search") && window.local_changes_tab() == 2 && !tabs->isTabVisible(2)
				   && tabs->tabText(2) == QStringLiteral("Changes"),
			   "Changes ([[BPR-2156]]: not \"Local Changes\") is a tab beside Files and Search, shown only in author state");
		expect(parts->files_footer()->parentWidget() != nullptr && tabs->widget(0)->isAncestorOf(parts->files_footer()), "the working files are the Files tab's footer");
		expect(!parts->working()->isVisible(), "behind a disclosure");
		// [[BPR-2156]]. The owner: "Drop the word Save just have the icon
		// … isn't it just QIcon::ThemeIcon::DocumentSave".
		auto* const save         = parts->save_button();
		const auto  documentSave = QIcon::fromTheme(QIcon::ThemeIcon::DocumentSave, save->style()->standardIcon(QStyle::SP_DialogSaveButton, nullptr, save));
		expect(save->text().isEmpty() && save->accessibleName() == QStringLiteral("Save") && save->toolTip().startsWith(QStringLiteral("Save"))
				   && save->icon().pixmap(16).toImage() == documentSave.pixmap(16).toImage() && save->sizeHint().width() <= save->width(),
			   "Edit's Save is the DocumentSave icon alone, named and tipped Save, and fits it");
		std::cout << "SAVE_ICON_FROM_THEME:" << !QIcon::fromTheme(QIcon::ThemeIcon::DocumentSave).isNull() << '\n';
		for (auto* const root : { parts->bar_leading(), parts->bar_trailing(), parts->notice_row(), parts->files_footer(), parts->edit_page(), parts->notes_page(), parts->workflow_page() }) {
			short_tooltips(*root, "the draft's additions");
		}
		std::cout << "draft-parts-in-window:pass\n";
	}

	[[nodiscard]] auto commit_oid(const char aDigit) -> core::git_commit_oid { return core::parse_git_commit_oid(std::string(40U, aDigit)).value(); }

	/// \brief A draft on `feature/search`, opened in the author's own worktree.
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
		return projected;
	}

	/// \brief The author's own worktree, its branch where `aState` says.
	[[nodiscard]] auto worktree_changes(const core::local_push_state aState, const bool aDeclined = false) -> application::local_changes_projection
	{
		auto local             = application::local_changes_projection{ };
		local.Active           = true;
		local.Observed         = true;
		local.Subject.Worktree = "/work/engine";
		local.Subject.Branch   = "feature/search";
		local.Hosted.Observed  = aState != core::local_push_state::unobserved;
		local.Hosted.Ahead     = aState == core::local_push_state::ahead ? 2U : 0U;
		local.Push.State       = aState;
		local.Push.Offered     = aState == core::local_push_state::ahead || aState == core::local_push_state::missing;
		local.Command          = core::local_push_command{ .Directory = "/work/engine",
														   .Url       = "https://ghe.example.test/acme/engine.git",
														   .Branch    = "feature/search",
														   .Arguments = { "push", "https://ghe.example.test/acme/engine.git", "feature/search:refs/heads/feature/search" },
														   .Text      = "git push https://ghe.example.test/acme/engine.git feature/search:refs/heads/feature/search" };
		local.Declined         = aDeclined;
		return local;
	}

	/// A changed file's two counts are told apart by colour, as Files tells
	/// them: what was added in green, what was removed in red.
	void a_files_counts_are_green_and_red()
	{
		auto host  = QWidget{ };
		auto panel = qt::local_changes_panel{ &host };
		host.resize(360, 700);
		host.show();
		auto local            = worktree_changes(core::local_push_state::up_to_date);
		local.Status.Unstaged = { core::local_status_entry{ .Path = "src/net/endpoint.cpp", .Added = 12U, .Removed = 7U } };
		panel.present(local);
		QApplication::processEvents();
		auto* const tree = panel.unstaged();
		auto* const item = *QTreeWidgetItemIterator{ tree, QTreeWidgetItemIterator::NoChildren };
		expect(item != nullptr && item->text(1) == QStringLiteral("+12 −7"), "the row's words hold both counts");
		tree->setCurrentItem(nullptr);
		const auto index = tree->indexFromItem(item, 1);
		const auto place = tree->visualRect(index);
		const auto scale = tree->viewport()->devicePixelRatioF();
		const auto image = tree->viewport()->grab().toImage();
		auto       green = 0;
		auto       red   = 0;
		for (auto y = qRound(place.top() * scale); y < qRound((place.bottom() + 1) * scale) && y < image.height(); ++y) {
			for (auto x = qRound(place.left() * scale); x < qRound((place.right() + 1) * scale) && x < image.width(); ++x) {
				const auto pixel = image.pixelColor(x, y);
				green += pixel.green() > pixel.red() + 40 && pixel.green() > pixel.blue() + 20 ? 1 : 0;
				red += pixel.red() > pixel.green() + 60 && pixel.red() > pixel.blue() + 60 ? 1 : 0;
			}
		}
		expect(green > 0 && red > 0, "added is drawn in green and removed in red: " + std::to_string(green) + " and " + std::to_string(red) + " pixels");
		std::cout << "counts-green-and-red:pass\n";
	}

	/// \brief Every visible widget's words under `aRoot`, labels, buttons and fields alike.
	[[nodiscard]] auto visible_words(const QWidget& aRoot) -> QString
	{
		auto words = QStringList{ };
		for (const auto* const widget : aRoot.findChildren<QWidget*>()) {
			if (!widget->isVisibleTo(&aRoot)) {
				continue;
			}
			if (const auto* const label = qobject_cast<const QLabel*>(widget); label != nullptr) {
				words << label->text();
			} else if (const auto* const button = qobject_cast<const QAbstractButton*>(widget); button != nullptr) {
				words << button->text();
			} else if (const auto* const field = qobject_cast<const QLineEdit*>(widget); field != nullptr) {
				words << field->text();
			}
		}
		return words.join(QLatin1Char{ '\n' });
	}

	/// [[BPR-2507]], [[BPR-2508]]. A draft associated with a pull request
	/// opened from GitHub into its worktree is on GitHub: Author's Workflow
	/// drawer names it by number and offers nothing that publishes it. The
	/// Changes tab's corner no longer holds a second publication area (a
	/// status line, Check Again and the raw push command): where the branch
	/// stands is one Workflow row, Push is offered there only while commits
	/// wait, and the command shows only behind Show command when the push
	/// must be run by hand. An unpublished local draft keeps its publish steps.
	void an_associated_draft_is_on_github()
	{
		auto window = qt::workbench_window{ };
		window.resize(1600, 900);
		window.show();
		QApplication::processEvents();
		auto* const parts    = window.local_draft();
		auto* const workflow = parts->workflow();
		auto* const panel    = parts->local_changes();
		auto        pushes   = 0;
		QObject::connect(panel->push_button(), &QPushButton::clicked, [&pushes] { ++pushes; });

		auto projected               = draft_projection();
		projected.Draft->Association = core::local_draft_association{ .Host = "ghe.example.test", .Owner = "acme", .Name = "engine", .Number = 41U, .HeadRef = "feature/search" };
		projected.Publishing.Checked = true;
		window.show_local_draft(QStringLiteral("Search ranking"));
		window.present_local_draft(projected);
		window.present_local_changes(worktree_changes(core::local_push_state::up_to_date));
		window.choose_modality(qt::review_modality::author);
		QApplication::processEvents();
		expect(window.current_modality() == qt::review_modality::author, "Author shows");

		const auto said = visible_words(*parts->workflow_page());
		// [[BPR-2691]]. Opened into its worktree from GitHub and not read: not
		// guessed to be a draft.
		expect(workflow->headline()->text() == QStringLiteral("Revising my pull request #41"), "the headline names the pull request by number: " + workflow->headline()->text().toStdString());
		expect(workflow->row_text("branch").isEmpty() && workflow->row_text("create").isEmpty(), "an associated draft is offered no publish steps");
		for (const auto* const refused : { "Not on GitHub", "Create draft pull request", "Check GitHub", "Check Again", "What is sent", "git push", "cannot create pull requests" }) {
			expect(!said.contains(QString::fromLatin1(refused)), std::string{ "the Workflow drawer does not say \"" } + refused + "\": " + said.toStdString());
		}
		expect(said.contains(QStringLiteral("The pull request is on GitHub")) && !said.contains(QStringLiteral("draft pull request")) && said.contains(QStringLiteral("Your commits are on GitHub")),
			   "the checklist's on-GitHub row and the push row: " + said.toStdString());

		// The corner of the Changes tab: no status line, Check Again or command.
		const auto corner = visible_words(*panel);
		expect(!panel->push_state()->isVisibleTo(panel) && !panel->push_button()->isVisibleTo(panel) && !panel->command()->isVisibleTo(panel),
			   "the Changes tab holds no second publication area");
		expect(!corner.contains(QStringLiteral("Up to date")) && !corner.contains(QStringLiteral("Check Again")) && !corner.contains(QStringLiteral("git push")),
			   "no status line, Check Again or push command in its corner: " + corner.toStdString());
		auto* const pushRow = workflow->findChild<QWidget*>(QStringLiteral("localDraftChecklist_push"));
		expect(pushRow != nullptr && pushRow->property("bprMark").toString() == QStringLiteral("observed") && workflow->findChild<QPushButton*>(QStringLiteral("localDraftWorkflowPush")) == nullptr,
			   "up to date: the push row is seen and offers nothing");

		// Not read yet (opening reads the worktree only): the row says so and
		// offers to compare, named for what it does; no Check Again.
		window.present_local_changes(worktree_changes(core::local_push_state::unobserved));
		QApplication::processEvents();
		auto* const compare = workflow->findChild<QPushButton*>(QStringLiteral("localDraftWorkflowComparePush"));
		expect(compare != nullptr && compare->text() == QStringLiteral("Compare with GitHub") && !visible_words(*parts->workflow_page()).contains(QStringLiteral("Check Again"))
				   && visible_words(*parts->workflow_page()).contains(QStringLiteral("Not read from GitHub yet")),
			   "an unread branch is offered Compare with GitHub");
		compare->click();
		QApplication::processEvents();
		expect(pushes == 1, "Compare with GitHub presses the Changes tab's own control, which reads GitHub's branch");
		pushes = 0;

		// Commits wait: Push on the row, the one push; still no command.
		window.present_local_changes(worktree_changes(core::local_push_state::ahead));
		QApplication::processEvents();
		auto* const push = workflow->findChild<QPushButton*>(QStringLiteral("localDraftWorkflowPush"));
		expect(push != nullptr && push->isVisibleTo(parts->workflow_page()), "commits to push: the row offers Push");
		push->click();
		QApplication::processEvents();
		expect(pushes == 1, "the row's Push is the Changes tab's own push");
		expect(!visible_words(*parts->workflow_page()).contains(QStringLiteral("git push")) && workflow->findChild<QPushButton*>(QStringLiteral("localDraftWorkflowShowPush")) == nullptr,
			   "no push command is shown by default");

		// Declined: the push is the author's to run, behind Show command.
		window.present_local_changes(worktree_changes(core::local_push_state::ahead, true));
		QApplication::processEvents();
		auto* const show = workflow->findChild<QPushButton*>(QStringLiteral("localDraftWorkflowShowPush"));
		expect(show != nullptr && show->text() == QStringLiteral("Show command") && !visible_words(*parts->workflow_page()).contains(QStringLiteral("git push https://")),
			   "a manual push is behind Show command");
		show->click();
		QApplication::processEvents();
		auto* const command = workflow->findChild<QLineEdit*>(QStringLiteral("localDraftWorkflowPushCommand"));
		expect(command != nullptr && command->isVisibleTo(parts->workflow_page()) && command->text().startsWith(QStringLiteral("git push "))
				   && workflow->findChild<QPushButton*>(QStringLiteral("localDraftWorkflowPushCopy")) != nullptr,
			   "Show command shows it with Copy");

		// A publication plan recorded before the association offers nothing either.
		auto open                              = projected;
		open.Draft->Publication                = core::local_draft_publication{ };
		open.Draft->Publication->Journal.Phase = core::local_publication_phase::prepared;
		window.present_local_draft(open);
		window.present_local_changes(worktree_changes(core::local_push_state::up_to_date));
		QApplication::processEvents();
		expect(workflow->row_text("create").isEmpty() && !visible_words(*parts->workflow_page()).contains(QStringLiteral("Not on GitHub"))
				   && !visible_words(*parts->workflow_page()).contains(QStringLiteral("What is sent")),
			   "an associated draft with a stale publication plan is still not offered one");

		// An unpublished local draft keeps its publish steps.
		window.present_local_draft(draft_projection());
		window.present_local_changes(worktree_changes(core::local_push_state::missing));
		QApplication::processEvents();
		expect(!workflow->row_text("branch").isEmpty() && !workflow->row_text("create").isEmpty() && visible_words(*parts->workflow_page()).contains(QStringLiteral("Not on GitHub")),
			   "an unpublished local draft still shows its publish steps");
		std::cout << "associated-draft-on-github:pass\n";
	}

	/// [[BPR-2511]], [[BPR-2629]]. An unpublished local draft's push prints no
	/// git command by default. When the window pushes for the author (its Git
	/// allowed and commits to push) the branch step offers Push and no command
	/// at all; when the author must push by hand it is behind Show command,
	/// with Copy when pressed, beside Check GitHub.
	void an_unpublished_drafts_push_is_behind_show_command()
	{
		auto window = qt::workbench_window{ };
		window.resize(1600, 900);
		window.show();
		QApplication::processEvents();
		auto* const parts  = window.local_draft();
		auto* const area   = parts->workflow();
		auto* const page   = parts->workflow_page();
		auto        copied = std::string{ };
		area->set_publication_dispatch({ .Check = [] { }, .Copy = [&copied](const std::string& aText) { copied = aText; } });
		const auto shows   = [area](const char* aName) { return area->control(QString::fromLatin1(aName)); };
		const auto command = [area, page] {
			auto* const line = area->findChild<QLineEdit*>(QStringLiteral("localDraftWorkflowPushCommand"));
			return line != nullptr && line->isVisibleTo(page) ? line : nullptr;
		};

		auto projected               = draft_projection();
		projected.Publishing.Checked = true;
		projected.Publishing.Branch  = core::hosted_branch_state::missing;
		projected.Publishing.Push    = core::named_push{ .Directory  = "/work/engine",
														 .Repository = "https://ghe.example.test/acme/engine.git",
														 .Command    = "git -C /work/engine push https://ghe.example.test/acme/engine.git " + std::string(40U, 'a') + ":refs/heads/feature/search" };
		window.show_local_draft(QStringLiteral("Search ranking"));
		window.present_local_draft(projected);
		window.choose_modality(qt::review_modality::author);
		QApplication::processEvents();
		expect(window.current_modality() == qt::review_modality::author && area->row_text("branch") == QStringLiteral("Push feature/search: Not on GitHub. Push it, then check again.")
				   && area->headline()->text() == QStringLiteral("Not on GitHub"),
			   "the unpublished draft's first step is the push: " + area->row_text("branch").toStdString());
		// The state is drawn in its own tone, not the tool bar's button ink.
		const auto* const state = window.findChild<QLabel*>(QStringLiteral("localDraftPublishState"));
		expect(state != nullptr && state->text() == QStringLiteral("● Push needed") && state->palette().color(state->foregroundRole()) == state->palette().color(QPalette::WindowText)
				   && state->palette().color(state->foregroundRole()) != window.palette().color(QPalette::WindowText),
			   "Push needed is drawn in its amber");
		whole_controls(window, "Author on an unpublished draft");

		// No worktree read: the push is the author's, behind Show command.
		auto said = visible_words(*page);
		expect(!said.contains(QStringLiteral("git ")) && command() == nullptr && shows("localDraftWorkflowPushCopy") == nullptr, "no git command is visible by default: " + said.toStdString());
		expect(shows("localDraftWorkflowShowPush") != nullptr && shows("localDraftWorkflowShowPush")->text() == QStringLiteral("Show command") && shows("localDraftPublicationCheck") != nullptr
				   && shows("localDraftWorkflowPush") == nullptr,
			   "the push to run by hand is behind Show command, beside the check that follows it");
		shows("localDraftWorkflowShowPush")->click();
		QApplication::processEvents();
		expect(command() != nullptr && command()->isReadOnly() && command()->text().startsWith(QStringLiteral("git -C ")) && shows("localDraftWorkflowPushCopy") != nullptr
				   && shows("localDraftWorkflowPushCopy")->text() == QStringLiteral("Copy") && shows("localDraftWorkflowShowPush")->text() == QStringLiteral("Hide command"),
			   "Show command shows the read-only push with Copy");
		shows("localDraftWorkflowPushCopy")->click();
		expect(copied == projected.Publishing.Push->Command, "Copy hands the exact push");
		shows("localDraftWorkflowShowPush")->click();
		QApplication::processEvents();
		expect(command() == nullptr && !visible_words(*page).contains(QStringLiteral("git ")), "Hide command hides it again");

		// Commits wait and BetterPullReview's Git may push: Push is the one button, and no command.
		window.present_local_changes(worktree_changes(core::local_push_state::missing));
		QApplication::processEvents();
		said = visible_words(*page);
		expect(shows("localDraftWorkflowPush") != nullptr && shows("localDraftWorkflowShowPush") == nullptr && shows("localDraftPublicationCheck") == nullptr && !said.contains(QStringLiteral("git ")),
			   "the window pushes: the branch step offers Push alone: " + said.toStdString());

		// Declined: the push is the author's again, still hidden until asked for.
		window.present_local_changes(worktree_changes(core::local_push_state::missing, true));
		QApplication::processEvents();
		said = visible_words(*page);
		expect(shows("localDraftWorkflowShowPush") != nullptr && shows("localDraftPublicationCheck") != nullptr && command() == nullptr && !said.contains(QStringLiteral("git ")),
			   "declined: Show command, no command text: " + said.toStdString());
		std::cout << "unpublished-push-behind-show-command:pass\n";
	}

	void home_selects_one_row()
	{
		auto window = qt::workbench_window{ };
		window.resize(1280, 800);
		window.show();
		QApplication::processEvents();
		window.present_local_drafts({ .InPreparation = { { .Id = core::local_draft_id{ "draft-a" }, .Title = "Port parsing", .Repository = "bpr-fixtures/engine", .Branch = "fix/port-parsing", .Updated = 1 } } });
		auto recent = application::recent_reviews_projection{ };
		recent.Entries.push_back({ .Destination = { .Hostname = "github.com", .Repository = { "octo-org", "tools" }, .Number = core::pull_request_number{ 7U } }, .Title = "Recently read" });
		window.publish(recent);
		QApplication::processEvents();
		auto* const drafts  = window.home_drafts_list();
		auto* const recents = window.home_recent_list();
		expect(drafts->count() == 1 && recents->count() == 1, "a local draft row and a Recently viewed row");
		drafts->setFocus(Qt::OtherFocusReason);
		drafts->setCurrentRow(0);
		QApplication::processEvents();
		recents->setFocus(Qt::OtherFocusReason);
		recents->setCurrentRow(0);
		QApplication::processEvents();
		expect(recents->currentItem() != nullptr && recents->currentItem()->isSelected() && drafts->selectedItems().isEmpty() && window.home_selected_rows() == 1,
			   "choosing a Recently viewed row leaves the draft row unselected");
		drafts->setFocus(Qt::OtherFocusReason);
		drafts->setCurrentRow(0);
		QApplication::processEvents();
		expect(drafts->selectedItems().size() == 1 && recents->selectedItems().isEmpty() && window.home_selected_rows() == 1, "and the other way round");
		auto escape = QKeyEvent{ QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier };
		QApplication::sendEvent(drafts, &escape);
		QApplication::processEvents();
		expect(window.home_selected_rows() == 0 && drafts->selectedItems().isEmpty() && recents->selectedItems().isEmpty(), "Escape clears Home's selection");
		std::cout << "home-selects-one-row:pass\n";
	}

	/// RFC-BPR-0136 ([[BPR-2539]]). An answer being typed into an action
	/// that asked a question stays when the draft is presented again.
	void a_workflow_answer_stays_while_presented()
	{
		auto area        = qt::local_draft_workflow_area{ };
		auto handedOff   = std::optional<QString>{ };
		auto dispatch    = qt::local_draft_workflow_dispatch{ };
		dispatch.HandOff = [&handedOff](const std::string& /*aId*/, const std::string& aAnswer) { handedOff = QString::fromStdString(aAnswer); };
		area.set_dispatch(std::move(dispatch));
		auto checklist = core::author_checklist{ };
		auto row       = core::checklist_row{ };
		row.Id         = "context";
		row.Task       = "Gather context";
		row.Mark       = core::checklist_mark::in_hand;
		checklist.Rows.push_back(row);
		checklist.Drafted = true;
		area.present_checklist(checklist, core::author_case::local_draft);
		auto projection    = application::local_draft_workbench_projection{ };
		auto action        = application::local_draft_workflow_action_view{ };
		action.Action.Id   = "context";
		action.Action.Task = "Gather context";
		auto record        = core::workflow_action_record{ };
		record.Action      = "context";
		record.State       = core::workflow_action_state::awaiting_input;
		action.Record      = record;
		projection.Workflow.Actions.push_back(action);
		area.present(projection);
		area.resize(520, 600);
		area.show();
		QApplication::processEvents();
		auto pattern         = bpr::tests::present_while_editing_case{ };
		pattern.View         = "local_draft_workflow_area answer";
		pattern.Editor       = [&area] { return area.findChild<QLineEdit*>(QStringLiteral("localDraftWorkflowAnswer")); };
		pattern.PresentAgain = [&area, &projection] {
			projection.Busy = !projection.Busy;
			area.present(projection);
		};
		pattern.Commit = [&area] {
			if (auto* const proceed = area.findChild<QPushButton*>(QStringLiteral("localDraftWorkflowContinue")); proceed != nullptr) {
				proceed->click();
			}
		};
		pattern.Committed = [&handedOff] { return handedOff; };
		for (const auto& failure : bpr::tests::check_present_while_editing(pattern)) {
			expect(false, failure);
		}
		std::cout << "workflow-answer-present-while-editing:pass\n";
	}

	/// [[BPR-2588]]. Fix and Check the fix on a Local comment are change-run
	/// controls: where the composition gives no dispatch for them (the
	/// author's Git is not qualified, on Windows) they are absent, not offered
	/// to refuse. Resolve, the author's own, stays.
	void fix_is_absent_without_its_dispatch()
	{
		auto window = qt::workbench_window{ };
		window.resize(1280, 800);
		window.show();
		window.present_local_draft(draft_projection());
		QApplication::processEvents();
		auto* const parts = window.local_draft();
		parts->set_dispatch({ .FixNote = [](std::uint64_t) { }, .CheckFix = [](std::uint64_t) { }, .ResolveNote = [](std::uint64_t, bool) { } });
		QApplication::processEvents();
		expect(!parts->note_fix_button()->isHidden() && !parts->note_check_button()->isHidden(), "offered, Fix and Check the fix are shown");
		parts->set_dispatch({ .ResolveNote = [](std::uint64_t, bool) { } });
		QApplication::processEvents();
		expect(parts->note_fix_button()->isHidden() && parts->note_check_button()->isHidden(), "without their dispatch, Fix and Check the fix are absent");
		expect(!parts->notes_page()->findChild<QPushButton*>(QStringLiteral("localDraftNoteResolve"))->isHidden(), "Resolve stays");
		std::cout << "fix-absent-without-dispatch:pass\n";
	}
}

namespace {
	/// Saves the window to `BPR_LOCAL_DRAFT_RENDER_DIR` when it is set, for
	/// the owner's look.
	void capture_render(QWidget& aWindow, const QString& aName)
	{
		const auto directory = qEnvironmentVariable("BPR_LOCAL_DRAFT_RENDER_DIR");
		const auto image     = aWindow.grab().toImage();
		expect(!image.isNull(), "rendered " + aName.toStdString());
		whole_controls(aWindow, aName.toStdString());
		if (!directory.isEmpty()) {
			QDir{ }.mkpath(directory);
			expect(image.save(QDir{ directory }.filePath(aName + QStringLiteral(".png"))), "render saved");
		}
	}

	/// [[BPR-2629]], the owner's choice of 2026-12-14 ("Build A"). An
	/// unpublished draft's push and creation are said once, as the checklist's
	/// rows: each with its own state, button and trouble, What is sent folded
	/// under the creation and open once it can be created, and the headline
	/// saying where the draft stands. A press keeps keyboard focus in its row.
	void the_publish_steps_are_one_checklist()
	{
		auto window = qt::workbench_window{ };
		window.resize(1400, 900);
		window.show();
		window.activateWindow();
		QApplication::processEvents();
		auto* const parts     = window.local_draft();
		auto* const area      = parts->workflow();
		auto* const page      = parts->workflow_page();
		auto        checks    = 0;
		auto        recovers  = 0;
		auto        refreshes = 0;
		auto        pushes    = 0;
		auto        created   = std::vector<std::string>{ };
		auto        linked    = std::vector<std::uint64_t>{ };
		area->set_publication_dispatch({ .Check     = [&checks] { ++checks; },
										 .Refresh   = [&refreshes] { ++refreshes; },
										 .Create    = [&created](const std::string& aDigest) { created.push_back(aDigest); },
										 .Recover   = [&recovers] { ++recovers; },
										 .Associate = [&linked](const std::uint64_t aNumber) { linked.push_back(aNumber); } });
		QObject::connect(parts->local_changes()->push_button(), &QPushButton::clicked, [&pushes] { ++pushes; });
		const auto shows = [area](const char* aName) { return area->control(QString::fromLatin1(aName)); };
		const auto mark  = [area](const char* aRow) {
			const auto* const row = area->findChild<QWidget*>(QStringLiteral("localDraftChecklist_") + QString::fromLatin1(aRow));
			return row == nullptr ? QString{ } : row->property("bprMark").toString();
		};
		const auto folded = [area, page] {
			const auto* const sent = area->findChild<QWidget*>(QStringLiteral("localDraftPublicationSent"));
			expect(sent != nullptr, "What is sent is under the creation");
			return !sent->isVisibleTo(page);
		};
		const auto present = [&window](const application::local_draft_workbench_projection& aProjection, const application::local_changes_projection& aChanges, const char* aName) {
			window.present_local_draft(aProjection);
			window.present_local_changes(aChanges);
			QApplication::processEvents();
			QApplication::processEvents();
			capture_render(window, QStringLiteral("publish-steps-") + QString::fromLatin1(aName));
		};
		const auto once = [page](const char* aWords) { return visible_words(*page).count(QString::fromLatin1(aWords)) == 1; };

		// Two commits to push, one button.
		auto projected                        = draft_projection();
		projected.Publishing.AccountAvailable = true;
		projected.Draft->Preparation.Tour.Stops.push_back({ .Id = 1U, .Title = "Search returns two" });
		window.show_local_draft(QStringLiteral("Search ranking"));
		window.present_local_draft(projected);
		window.choose_modality(qt::review_modality::author);
		// Asked at once, before the new rows are laid out: they are there.
		window.present_local_changes(worktree_changes(core::local_push_state::unobserved));
		expect(area->text().contains(QStringLiteral("Push feature/search")) && shows("localDraftPublicationCheck") != nullptr, "a row is there as soon as it is presented");
		present(projected, worktree_changes(core::local_push_state::unobserved), "unchecked");
		expect(area->row_text("branch") == QStringLiteral("Push feature/search: Not checked on GitHub yet") && shows("localDraftPublicationCheck") != nullptr
				   && shows("localDraftPublicationCheck")->text() == QStringLiteral("Check GitHub") && shows("localDraftWorkflowComparePush") == nullptr,
			   "not read yet: one button reads GitHub");
		shows("localDraftPublicationCheck")->click();
		expect(checks == 1 && pushes == 0, "Check GitHub reads and pushes nothing");
		auto missing               = projected;
		missing.Publishing.Checked = true;
		missing.Publishing.Branch  = core::hosted_branch_state::differs;
		missing.Publishing.Refusal = core::local_publication_refusal::branch_differs;
		missing.Publishing.Push    = core::named_push{ .Command = "git -C /work/engine push" };
		present(missing, worktree_changes(core::local_push_state::ahead), "to-push");
		expect(area->headline()->text() == QStringLiteral("Not on GitHub") && !visible_words(*page).contains(QStringLiteral("Ready")), "commits wait: nothing says Ready");
		expect(area->row_text("branch") == QStringLiteral("Push feature/search: 2 commits to push") && area->row_text("create") == QStringLiteral("Create the draft pull request: After the push")
				   && area->row_text("publish-tour") == QStringLiteral("Publish the tour: After the pull request, from the tour's tab"),
			   "the steps in order: " + area->row_text("branch").toStdString());
		expect(once("Push feature/search") && once("Create the draft pull request") && once("Not on GitHub"), "each is said once: " + visible_words(*page).toStdString());
		expect(shows("localDraftPublicationCreate") == nullptr && shows("localDraftPublicationCheck") == nullptr && folded() && mark("create") == QStringLiteral("waiting"), "Push is the one button of the steps");

		// Pushing, from the keyboard: the press stays in its row, and stops it.
		auto* const push = shows("localDraftWorkflowPush");
		expect(push != nullptr && push->isEnabled(), "Push is offered");
		push->setFocus(Qt::TabFocusReason);
		push->click();
		expect(pushes == 1, "Push is the Changes tab's own push");
		auto running    = worktree_changes(core::local_push_state::ahead);
		running.Running = application::local_changes_operation::pushing;
		present(missing, running, "pushing");
		expect(area->row_text("branch") == QStringLiteral("Push feature/search: Pushing…") && mark("branch") == QStringLiteral("in_hand") && shows("localDraftWorkflowPush") == nullptr
				   && shows("localDraftWorkflowStopPush") != nullptr,
			   "while it pushes the button stops it, and says so");
		expect(window.focusWidget() == shows("localDraftWorkflowStopPush"), "keyboard focus stays in the row");

		// It stopped: on its own row, in Git's words, with Push to try again.
		auto failed    = worktree_changes(core::local_push_state::ahead);
		failed.Failure = application::local_changes_failure{ .Operation = application::local_changes_operation::pushing, .Message = "remote: Permission to acme/engine.git denied.\nfatal: unable to access" };
		present(missing, failed, "push-stopped");
		expect(area->row_text("branch") == QStringLiteral("Push feature/search: The push stopped: remote: Permission to acme/engine.git denied.") && mark("branch") == QStringLiteral("stopped")
				   && shows("localDraftWorkflowPush") != nullptr && window.focusWidget() == shows("localDraftWorkflowPush"),
			   "what stopped the push is on its row: " + area->row_text("branch").toStdString());

		// GitHub has the worktree's newer commits; the candidate is older.
		present(missing, worktree_changes(core::local_push_state::up_to_date), "candidate-behind");
		expect(area->row_text("branch") == QStringLiteral("Refresh the candidate: GitHub has newer commits than this candidate.") && area->row_text("create").endsWith(QStringLiteral("After the refresh"))
				   && shows("localDraftWorkflowPush") == nullptr && shows("localDraftWorkflowShowPush") == nullptr && shows("localDraftPublicationCheck") == nullptr
				   && shows("localDraftPublicationRefresh") != nullptr && window.findChild<QLabel*>(QStringLiteral("localDraftPublishState"))->text().isEmpty(),
			   "nothing to push: the candidate is refreshed, and no older one is offered to push: " + area->row_text("branch").toStdString());
		shows("localDraftPublicationRefresh")->click();
		expect(refreshes == 1 && checks == 1, "Refresh is the host's, which checks GitHub after it");

		// Ready: What is sent is open before Create is pressed.
		auto ready               = projected;
		ready.Publishing.Checked = true;
		ready.Publishing.Branch  = core::hosted_branch_state::matches;
		ready.Publishing.Digest  = "digest-1";
		const auto onGitHub      = worktree_changes(core::local_push_state::up_to_date);
		present(ready, onGitHub, "ready");
		expect(area->headline()->text() == QStringLiteral("Ready to create") && area->row_text("branch") == QStringLiteral("Branch is on GitHub: Seen on GitHub") && mark("branch") == QStringLiteral("observed")
				   && area->row_text("create") == QStringLiteral("Create the draft pull request: A draft, into main"),
			   "pushed and planned: ready to create");
		expect(!folded() && area->sent_text().contains(QStringLiteral("From acme/engine feature/search")) && area->sent_text().contains(QStringLiteral("Into acme/engine main"))
				   && visible_words(*page).contains(QStringLiteral("Local comments and conversations")),
			   "What is sent is open: " + area->sent_text().toStdString());
		auto* const fold = area->findChild<QAbstractButton*>(QStringLiteral("localDraftPublicationSentToggle"));
		fold->click();
		expect(folded(), "the author folds it");
		present(ready, onGitHub, "ready-folded");
		expect(folded(), "and it stays folded when the draft is presented again");
		present(missing, worktree_changes(core::local_push_state::ahead), "to-push-again");
		present(ready, onGitHub, "ready-again");
		expect(!folded(), "a new push opens it again: it is read before Create");

		// Create sends the plan shown, once.
		auto* const create = shows("localDraftPublicationCreate");
		expect(create != nullptr && create->isEnabled() && create->isDefault() && shows("localDraftPublicationCheck")->text() == QStringLiteral("Check Again"), "Create Draft PR is the step's action");
		create->setFocus(Qt::TabFocusReason);
		create->click();
		expect(created == std::vector<std::string>{ "digest-1" }, "Create confirms the plan shown");
		auto creating                = ready;
		creating.Publishing.Creating = true;
		present(creating, onGitHub, "creating");
		expect(area->row_text("create") == QStringLiteral("Create the draft pull request: Creating the draft pull request…") && shows("localDraftPublicationCreate") == nullptr
				   && !shows("localDraftPublicationCheck")->isEnabled(),
			   "creating: no second press");

		// Refused: the reason and the next step, under the step it stopped.
		auto refused                               = ready;
		refused.Draft->Publication                 = core::local_draft_publication{ };
		refused.Draft->Publication->Journal.Phase  = core::local_publication_phase::refused;
		refused.Draft->Publication->Journal.Create = core::local_step_state::failed;
		refused.Draft->Publication->Journal.Reason = "GitHub refused it (HTTP 403).";
		present(refused, onGitHub, "refused");
		expect(area->banner() != nullptr && area->banner()->title()->text() == QStringLiteral("GitHub refused the draft pull request.") && area->banner()->buttons().size() == 1U
				   && area->banner()->buttons().front()->text() == QStringLiteral("Check Again") && mark("create") == QStringLiteral("stopped"),
			   "refused: the failure card is under the creation");
		expect(shows("localDraftPublicationCreate") == nullptr && shows("localDraftPublicationCheck") == nullptr && area->headline()->text() == QStringLiteral("Not on GitHub"),
			   "its Check Again is the only one, and nothing is created from a refused plan");
		expect(window.focusWidget() == area->banner()->buttons().front(), "keyboard focus goes to what moves on");
		area->banner()->buttons().front()->click();
		expect(checks == 2, "Check Again reads GitHub");

		// A lost answer: not known, and only read for.
		auto lost                              = refused;
		lost.Draft->Publication->Journal.Phase = core::local_publication_phase::uncertain;
		present(lost, onGitHub, "answer-lost");
		expect(area->headline()->text() == QStringLiteral("Not known yet") && area->banner() != nullptr && area->banner()->buttons().front()->text() == QStringLiteral("Check GitHub")
				   && shows("localDraftPublicationCreate") == nullptr,
			   "a lost answer is said where it happened");
		area->banner()->buttons().front()->click();
		expect(recovers == 1 && checks == 2 && created.size() == 1U, "it is read for, and nothing is sent");

		// One is open from this branch: it is linked instead.
		auto open                = ready;
		open.Publishing.Refusal  = core::local_publication_refusal::pull_request_exists;
		open.Publishing.Existing = core::local_publication_link{ .Number = 41U };
		present(open, onGitHub, "already-open");
		expect(area->headline()->text() == QStringLiteral("#41 is open from this branch") && area->row_text("link") == QStringLiteral("Link #41 to this draft: Instead of creating one")
				   && area->row_text("create").isEmpty() && shows("localDraftPublicationCreate") == nullptr,
			   "already open: the creation becomes the link");
		shows("localDraftPublicationAssociate")->click();
		expect(linked == std::vector<std::uint64_t>{ 41U }, "and links that one");

		// What else keeps it from being created is said on its step.
		auto barred               = ready;
		barred.Publishing.Refusal = core::local_publication_refusal::no_permission;
		present(barred, onGitHub, "no-permission");
		expect(area->row_text("create") == QStringLiteral("Create the draft pull request: This account cannot push to acme/engine."), "no permission: " + area->row_text("create").toStdString());
		auto signedOut                        = projected;
		signedOut.Publishing.Checked          = true;
		signedOut.Publishing.AccountAvailable = false;
		signedOut.Publishing.Refusal          = core::local_publication_refusal::no_account;
		present(signedOut, onGitHub, "signed-out");
		expect(area->row_text("branch").contains(QStringLiteral("Sign in to GitHub to check it")), "no account: " + area->row_text("branch").toStdString());

		// Linked: the pull request's own row says where it is.
		auto done                                  = ready;
		done.Draft->Association                    = core::local_draft_association{ .Host = "ghe.example.test", .Owner = "acme", .Name = "engine", .Number = 41U, .HeadRef = "feature/search" };
		done.Draft->Publication                    = core::local_draft_publication{ };
		done.Draft->Publication->Plan.Candidate    = 1U;
		done.Draft->Publication->Journal.Phase     = core::local_publication_phase::linked;
		done.Draft->Publication->Journal.Link      = core::local_publication_link{ .Number = 41U, .Draft = true, .Drifted = true };
		done.Draft->Publication->Journal.FollowUps = { { .Kind = core::local_follow_up::association, .State = core::local_step_state::failed, .Reason = "The draft changed meanwhile." } };
		done.Publishing.Linked                     = "https://ghe.example.test/acme/engine/pull/41";
		present(done, onGitHub, "linked");
		expect(area->headline()->text() == QStringLiteral("Draft pull request #41") && visible_words(*page).contains(QStringLiteral("https://ghe.example.test/acme/engine/pull/41"))
				   && area->row_text("pull-request").contains(QStringLiteral("Its head is not candidate 1")) && area->banner() != nullptr
				   && area->banner()->title()->text() == QStringLiteral("The link was not recorded.") && area->row_text("create").isEmpty(),
			   "linked: where it is, its drift and a follow-up that failed: " + visible_words(*page).toStdString());
		std::cout << "publish-steps-one-checklist:pass\n";
	}

	/// [[BPR-2602]], owner 2026-12-09: "I think we should move this option into
	/// the Author tab and I think we should use the workspace of the author";
	/// "let's remove it from overview, but we can have status still have a
	/// shortcut that takes you to author tab and does it". Author's Workflow
	/// has the Update from target row while the host offers it, just before
	/// the push row; its Update with Agent is an agent control that starts
	/// the host's run, disabled with the reason while it cannot start, and
	/// gone while it runs. Status's shortcut (`start_author_update`) brings
	/// Author forward on Workflow and starts the same run; with no offer it
	/// does nothing.
	void the_update_row_is_in_author()
	{
		auto window = qt::workbench_window{ };
		window.resize(1600, 900);
		window.show();
		QApplication::processEvents();
		auto* const parts            = window.local_draft();
		auto* const workflow         = parts->workflow();
		auto        projected        = draft_projection();
		projected.Draft->Association = core::local_draft_association{ .Host = "github.com", .Owner = "acme", .Name = "engine", .Number = 41U, .HeadRef = "feature/search" };
		window.show_local_draft(QStringLiteral("Search ranking"));
		window.present_local_draft(projected);
		window.present_local_changes(worktree_changes(core::local_push_state::up_to_date));
		window.choose_modality(qt::review_modality::author);
		QApplication::processEvents();
		expect(workflow->findChild<QWidget*>(QStringLiteral("localDraftChecklist_update-from-target")) == nullptr, "no offer: no update row");
		expect(!window.start_author_update(), "no offer: Status's shortcut does nothing");

		auto starts = 0;
		window.set_author_update({ .Target = "main", .Enabled = true, .Tip = QStringLiteral("Fixture agent fetches main and merges it. Nothing is pushed."), .Start = [&starts] { ++starts; } });
		QApplication::processEvents();
		auto* const row = workflow->findChild<QWidget*>(QStringLiteral("localDraftChecklist_update-from-target"));
		expect(row != nullptr && row->isVisibleTo(parts->workflow_page()), "offered: Author's Workflow has the update row");
		const auto said = visible_words(*parts->workflow_page());
		expect(said.contains(QStringLiteral("Update from main")) && said.contains(QStringLiteral("Merges main here; you push it")), "the row names the target and that nothing is pushed: " + said.toStdString());
		const auto rows = workflow->action_rows()->findChildren<QWidget*>(QString{ }, Qt::FindDirectChildrenOnly);
		const auto at   = std::ranges::find(rows, row);
		expect(at != rows.end() && at + 1 != rows.end() && (*(at + 1))->objectName() == QStringLiteral("localDraftChecklist_push"), "it sits just before the push row");
		auto* const start = workflow->findChild<QPushButton*>(QStringLiteral("authorUpdateFromTarget"));
		expect(start != nullptr && start->text() == QStringLiteral("Update with Agent") && start->isEnabled() && qt::agent_run_control(*start), "Update with Agent, an agent control");
		expect(start->toolTip().contains(QStringLiteral("Nothing is pushed")), "its tooltip says it pushes nothing");
		start->click();
		QApplication::processEvents();
		expect(starts == 1, "the press starts the host's run");

		window.set_author_update({ .Target = "main", .Enabled = false, .Why = QStringLiteral("Commit or discard the uncommitted changes to tracked files first."), .Start = [&starts] { ++starts; } });
		QApplication::processEvents();
		auto* const blocked = workflow->findChild<QPushButton*>(QStringLiteral("authorUpdateFromTarget"));
		expect(blocked != nullptr && !blocked->isEnabled() && blocked->toolTip().startsWith(QStringLiteral("Commit or discard")), "blocked: disabled, saying why");
		expect(visible_words(*parts->workflow_page()).contains(QStringLiteral("Commit or discard the uncommitted changes")), "and the row says it");

		// Owner, 2026-12-10: "check box is right after you start the merge.
		// Where the push will show up... like github auto-merge option".
		auto chosen = std::vector<bool>{ };
		window.set_author_update({ .Target = "main", .Enabled = false, .Running = true, .Start = [&starts] { ++starts; }, .SetPushWhenDone = [&chosen](const bool aOn) { chosen.push_back(aOn); } });
		QApplication::processEvents();
		auto* const box = workflow->findChild<QCheckBox*>(QStringLiteral("authorUpdatePushWhenDone"));
		expect(box != nullptr && box->isVisibleTo(parts->workflow_page()) && !box->isChecked() && box->text() == QStringLiteral("Push when the merge finishes"),
			   "running: this run's choice, off, where its push shows up");
		expect(box->focusPolicy() != Qt::NoFocus && !qt::agent_run_control(*box) && box->toolTip().contains(QStringLiteral("never forces")), "a keyboard control of the author's, not the agent's");
		auto* const rowWidget = workflow->findChild<QWidget*>(QStringLiteral("localDraftChecklist_update-from-target"));
		expect(rowWidget != nullptr && rowWidget->isAncestorOf(box), "the choice sits on the update row, just above the push row");
		box->click();
		QApplication::processEvents();
		expect(chosen == std::vector<bool>{ true } && workflow->findChild<QCheckBox*>(QStringLiteral("authorUpdatePushWhenDone")) == box, "turned on while it runs, in place");
		window.set_author_update({ .Target = "main", .Enabled = false, .Running = true, .Start = [&starts] { ++starts; }, .PushWhenDone = true, .SetPushWhenDone = [&chosen](const bool aOn) { chosen.push_back(aOn); } });
		QApplication::processEvents();
		expect(workflow->findChild<QCheckBox*>(QStringLiteral("authorUpdatePushWhenDone")) == box && box->isChecked(), "the host's echo keeps the same box, checked");
		box->click();
		QApplication::processEvents();
		expect(chosen == std::vector<bool>{ true, false }, "and can be turned off again before it ends");
		capture_render(window, QStringLiteral("update-row-running"));
		window.set_author_update({ .Target = "main", .Enabled = true, .Start = [&starts] { ++starts; }, .Outcome = QStringLiteral("Merged main. Push it below when you are ready.") });
		QApplication::processEvents();
		expect(workflow->findChild<QCheckBox*>(QStringLiteral("authorUpdatePushWhenDone")) == nullptr && visible_words(*parts->workflow_page()).contains(QStringLiteral("Merged main. Push it below")),
			   "ended: the choice goes and the row says how it ended");
		capture_render(window, QStringLiteral("update-row-finished"));

		window.set_author_update({ .Target = "main", .Enabled = false, .Running = true, .Start = [&starts] { ++starts; } });
		QApplication::processEvents();
		expect(workflow->findChild<QPushButton*>(QStringLiteral("authorUpdateFromTarget")) == nullptr && visible_words(*parts->workflow_page()).contains(QStringLiteral("The agent is merging main in")),
			   "running: no second press, and the row says the agent is merging");
		expect(workflow->findChild<QWidget*>(QStringLiteral("localDraftChecklist_update-from-target"))->property("bprMark").toString() == QStringLiteral("in_hand"), "running: in hand");

		// Status's shortcut, from Overview: Author on Workflow, and the run started.
		window.set_author_update({ .Target = "main", .Enabled = true, .Start = [&starts] { ++starts; } });
		window.choose_modality(qt::review_modality::overview);
		QApplication::processEvents();
		expect(window.current_modality() == qt::review_modality::overview, "Overview shows");
		expect(window.start_author_update() && starts == 2, "the shortcut starts the same run");
		QApplication::processEvents();
		expect(window.current_modality() == qt::review_modality::author && parts->workflow_page()->isVisible(), "and Author shows, on its Workflow tab");

		window.set_author_update({ });
		QApplication::processEvents();
		expect(workflow->findChild<QWidget*>(QStringLiteral("localDraftChecklist_update-from-target")) == nullptr && !window.start_author_update() && starts == 2,
			   "offer withdrawn (no author worktree, Windows): no row and no shortcut");
	}

	/// [[BPR-2642]]. The owner, 2026-12-15, on a pull request opened as a
	/// local draft with a worktree: "If I click open first file it goes to
	/// review tab, not author, and then I have a file open without a document
	/// tab", and "I also seemingly don't have files or search in author
	/// anymore." A draft's file is a document tab; asking for one keeps the
	/// author in Author; Author has Files and Search beside This update.
	void a_drafts_file_is_a_tab_and_author_keeps_files_and_search()
	{
		auto window = qt::workbench_window{ };
		window.resize(1600, 900);
		window.show();
		QApplication::processEvents();
		const auto state     = tests::stand_in_for_document_tabs(window);
		auto       projected = draft_projection();
		for (const auto* const path : { "src/first.cpp", "src/second.cpp", "src/third.cpp" }) {
			projected.Draft->Candidates.back().Changes.push_back({ .Path = path });
		}
		// The draft's host, standing in: a file asked for is the file shown.
		auto asked        = std::vector<std::string>{ };
		auto dispatch     = qt::local_draft_dispatch{ };
		dispatch.OpenFile = [&](const std::string& aPath) {
			asked.push_back(aPath);
			projected.File = application::local_draft_file_view{ .Path = aPath };
			window.present_local_draft(projected);
		};
		window.local_draft()->set_dispatch(dispatch);
		window.show_local_draft(QStringLiteral("Search ranking"));
		window.present_local_draft(projected);
		window.present_local_changes(worktree_changes(core::local_push_state::up_to_date));
		QApplication::processEvents();
		const auto local_tabs = [&] {
			auto found = std::vector<qt::document_tab_presentation>{ };
			for (const auto& tab : window.document_tabs()->tabs()) {
				if (tab.Local) {
					found.push_back(tab);
				}
			}
			return found;
		};
		expect(local_tabs().empty(), "no file open: no tab");

		// Author's left drawer: This update in front, Files and Search beside it.
		window.choose_modality(qt::review_modality::author);
		QApplication::processEvents();
		auto* const left = window.file_search_tabs();
		auto        said = QStringList{ };
		for (auto index = 0; index < left->count(); ++index) {
			if (left->isTabVisible(index)) {
				said.push_back(left->tabText(index));
			}
		}
		expect(said == QStringList{ QStringLiteral("Files"), QStringLiteral("Search"), QStringLiteral("This update") }, "Author has Files, Search and This update: " + said.join(QLatin1Char{ ',' }).toStdString());
		expect(left->tabText(left->currentIndex()) == QStringLiteral("This update"), "This update is the tab Author opens on");
		left->setCurrentIndex(1);
		QApplication::processEvents();
		window.present_local_changes(worktree_changes(core::local_push_state::up_to_date));
		QApplication::processEvents();
		expect(left->tabText(left->currentIndex()) == QStringLiteral("Search") && window.current_modality() == qt::review_modality::author, "the author's pick of Search stays while Author is presented again");
		left->setCurrentIndex(0);
		QApplication::processEvents();

		// Open first file, from Author: Author stays, and the file has a tab.
		auto* const first = window.comparison_surface()->idle_open_first_button();
		expect(first != nullptr && first->isVisibleTo(&window) && first->isEnabled(), "with no file open the comparison offers Open first file");
		first->click();
		QApplication::processEvents();
		expect(window.current_modality() == qt::review_modality::author, "Open first file keeps Author");
		expect(asked == std::vector<std::string>{ "src/first.cpp" }, "it asks the draft for its first file");
		{
			const auto tabs = local_tabs();
			expect(tabs.size() == 1U && tabs.front().Active && tabs.front().Path == QStringLiteral("src/first.cpp") && tabs.front().Name == QStringLiteral("first.cpp"), "the file has a document tab, in front");
			expect(window.document_tabs()->isVisibleTo(&window), "and the strip shows it");
		}

		// A file chosen in Files, from Author: the same tab names it.
		{
			const auto subject = projected.Draft->Id.Value;
			const auto index   = window.files_tree()->tree_model()->index_for_file(core::local_presentation_file(subject, "src/third.cpp"));
			expect(index.isValid(), "Files lists the draft's files in Author");
			window.files_tree()->setCurrentIndex(index);
			QApplication::processEvents();
			const auto tabs = local_tabs();
			expect(window.current_modality() == qt::review_modality::author && asked.back() == "src/third.cpp", "a file chosen in Files stays in Author");
			expect(tabs.size() == 1U && tabs.front().Active && tabs.front().Path == QStringLiteral("src/third.cpp"), "one tab, now naming the file chosen");
		}

		// The tab closed: no file is open, and Open first file opens the first.
		{
			auto* const cross = window.document_tabs()->close_button_of(state->Tabs.front().Id);
			expect(cross != nullptr && cross->isVisibleTo(&window), "the file's tab has its close control");
			cross->click();
			QApplication::processEvents();
			expect(local_tabs().empty() && window.local_comparison() == nullptr && first->isVisibleTo(&window), "closing the tab leaves no file open");
			window.present_local_draft(projected);
			window.present_local_changes(worktree_changes(core::local_push_state::up_to_date));
			QApplication::processEvents();
			expect(local_tabs().empty(), "and a presentation does not open it again");
			first->click();
			QApplication::processEvents();
			const auto tabs = local_tabs();
			expect(tabs.size() == 1U && tabs.front().Active && tabs.front().Path == QStringLiteral("src/first.cpp") && window.current_modality() == qt::review_modality::author,
				   "Open first file opens the first file again, in Author");
		}

		// From Review: Open first file and Next file make and keep the tab.
		window.choose_modality(qt::review_modality::review);
		QApplication::processEvents();
		window.document_tabs()->close_button_of(state->Tabs.front().Id)->click();
		QApplication::processEvents();
		expect(local_tabs().empty() && first->isVisibleTo(&window), "Review, no file open");
		first->click();
		QApplication::processEvents();
		expect(window.current_modality() == qt::review_modality::review && local_tabs().size() == 1U && local_tabs().front().Active, "Review's Open first file has a tab too");
		window.next_file_action()->trigger();
		QApplication::processEvents();
		expect(local_tabs().size() == 1U && local_tabs().front().Path == QStringLiteral("src/second.cpp"), "Next file names the same tab after the next file");

		// Overview shows no code: there a file is read in Review.
		window.choose_modality(qt::review_modality::overview);
		QApplication::processEvents();
		window.next_file_action()->trigger();
		QApplication::processEvents();
		expect(window.current_modality() == qt::review_modality::review && local_tabs().front().Path == QStringLiteral("src/third.cpp"), "from Overview, Next file reads in Review");

		// Author's Edit view stands under the tabs, not over them.
		window.choose_modality(qt::review_modality::author);
		QApplication::processEvents();
		window.review_view_picker()->segment(qt::review_view::edit)->click();
		QApplication::processEvents();
		expect(window.review_view_picker()->view() == qt::review_view::edit, "Author's Edit view is picked");
		expect(window.local_draft()->edit_page()->isVisibleTo(&window) && !window.comparison_surface()->isVisible() && window.document_tabs()->isVisibleTo(&window),
			   "the Edit view stands in the comparison's place, under the document tabs");
		expect(window.document_column()->isAncestorOf(window.local_draft()->edit_page()) && local_tabs().size() == 1U, "in the document column, its file's tab over it");
		window.choose_modality(qt::review_modality::review);
		QApplication::processEvents();
		expect(!window.local_draft()->edit_page()->isVisible() && window.comparison_surface()->isVisibleTo(&window), "Review reads the comparison again");
		window.choose_modality(qt::review_modality::author);
		QApplication::processEvents();

		// Leaving the draft takes its tab.
		window.leave_local_draft();
		QApplication::processEvents();
		expect(local_tabs().empty(), "the draft's file tab leaves with the draft");
	}

	/// [[BPR-2674]], [[BPR-2677]]. The owner, 2026-12-18: "I am currently
	/// looking at the diff of a file and it doesn't match what's on GitHub. It
	/// matches an earlier commit and refreshing doesn't seem to update what
	/// I'm seeing in the app." [[BPR-2674]] stood a line over every diff that
	/// named both sides by commit; the owner accepted what it flagged and
	/// rejected the line ("This is garbage ux"). A diff that is current wears
	/// nothing. One that is behind its branch, or whose branch lacks GitHub's
	/// commits, wears one row between the tabs and the code: a sentence with
	/// no commit in it, the commits as its tooltip, and one push button. In a
	/// pull request's worktree Files shows the file on disk, and the window's
	/// Refresh is the draft's own while one shows.
	void the_diff_says_when_it_is_not_current()
	{
		auto window = qt::workbench_window{ };
		window.resize(1600, 900);
		window.show();
		QApplication::processEvents();
		auto refreshes = 0;
		window.set_local_refresh_dispatch([&refreshes] { ++refreshes; });
		auto* const refresh = window.findChild<QAction*>(QStringLiteral("refreshPullRequestAction"));
		expect(refresh != nullptr, "the window has its Refresh action");
		const auto before = refresh->isEnabled();

		auto projected = draft_projection();
		projected.Draft->Candidates.back().Changes.push_back({ .Path = "src/first.cpp" });
		projected.File        = application::local_draft_file_view{ .Path = "src/first.cpp" };
		projected.Head        = commit_oid('a');
		auto local            = worktree_changes(core::local_push_state::up_to_date);
		local.Status.Head     = commit_oid('a');
		local.Hosted.Tip      = commit_oid('a');
		local.Hosted.TipKnown = true;
		window.show_local_draft(QStringLiteral("Search ranking"));
		window.present_local_draft(projected);
		window.present_local_changes(local);
		window.choose_modality(qt::review_modality::author);
		window.file_search_tabs()->setCurrentIndex(0);
		QApplication::processEvents();

		// Everything agrees: nothing stands over the diff.
		auto* const notice = window.author_source_notice();
		expect(notice != nullptr && window.document_column()->isAncestorOf(notice), "the notice belongs to the document column");
		expect(notice->isHidden() && !notice->isVisibleTo(&window) && notice->text().isEmpty() && notice->offer_button()->isHidden(), "a diff that is current wears no notice: " + notice->text().toStdString());
		expect(notice->source().View == core::author_source_view::captured && !notice->source().attention(), "and the core asked for none");
		const auto codeTop = window.comparison_surface()->mapTo(&window, QPoint{ 0, 0 }).y();

		// The window's Refresh is the draft's own, with no pull request read.
		expect(refresh->isEnabled(), "Refresh is offered on a local draft");
		refresh->trigger();
		expect(refreshes == 1, "and reads the worktree: " + std::to_string(refreshes));

		// A commit made since: the diff is behind, in one row, with Refresh.
		local.Status.Head        = commit_oid('d');
		local.Hosted.Tip         = commit_oid('d');
		projected.Head           = commit_oid('d');
		projected.RefreshOffered = true;
		window.present_local_draft(projected);
		window.present_local_changes(local);
		QApplication::processEvents();
		expect(notice->isVisibleTo(&window) && notice->source().Notice == core::author_source_notice::capture_behind, "a diff behind its branch wears the notice");
		expect(notice->text() == QStringLiteral("This diff is behind your branch.") && notice->words()->text() == notice->text() && notice->words()->font().bold(),
			   "card C's headline, in bold: " + notice->text().toStdString());
		expect(notice->line() == QStringLiteral("This diff shows your branch at aaaaaaa. It is now at ddddddd.") && notice->line_label()->text() == notice->line() && notice->line_label()->isVisibleTo(&window)
				   && !notice->line_label()->font().bold() && notice->toolTip().isEmpty(),
			   "card C's second line under it, on the face and not a tooltip: " + notice->line().toStdString());
		expect(notice->line_label()->palette().color(QPalette::WindowText) != notice->words()->palette().color(QPalette::WindowText)
				   && notice->line_label()->mapTo(notice, QPoint{ 0, 0 }).y() > notice->words()->mapTo(notice, QPoint{ 0, 0 }).y(),
			   "in the secondary ink, below the headline");
		expect(notice->accessibleDescription() == notice->text() + QLatin1Char{ ' ' } + notice->line(), "and read after the headline");
		expect(!notice->mark()->pixmap().isNull() && notice->mark()->isVisibleTo(&window), "the warning mark stands before the words");
		auto* const offer = notice->offer_button();
		expect(offer->isVisibleTo(&window) && offer->text() == QStringLiteral("Refresh") && offer->isEnabled() && offer->isDefault() && !offer->isFlat(), "with Refresh as its one push button, the default");
		expect(notice->findChildren<QAbstractButton*>().size() == 1, "and no other control");
		// Between the tabs and the code, as wide as the code.
		const auto top = notice->mapTo(&window, QPoint{ 0, 0 }).y();
		expect(top >= window.document_tabs()->mapTo(&window, QPoint{ 0, 0 }).y() + window.document_tabs()->height()
				   && top + notice->height() <= window.comparison_surface()->mapTo(&window, QPoint{ 0, 0 }).y() && notice->width() == window.comparison_surface()->width(),
			   "the row stands between the document tabs and the code");
		// The warning's ground, not the window's.
		expect(notice->grab().toImage().pixelColor(3, 3) != window.palette().color(QPalette::Window), "on the warning's ground");
		expect(notice->words()->wordWrap() && notice->words()->sizePolicy().hasHeightForWidth() && notice->words()->heightForWidth(60) > notice->words()->heightForWidth(600)
				   && notice->line_label()->wordWrap() && notice->line_label()->heightForWidth(60) > notice->line_label()->heightForWidth(600),
			   "both lines wrap in a narrow column, and the row grows with them");
		whole_controls(*notice, "the diff notice");
		offer->click();
		expect(refreshes == 2, "which reads the worktree");

		// While the read runs the button stays where it is, and waits.
		projected.Busy = true;
		window.present_local_draft(projected);
		QApplication::processEvents();
		expect(notice->isVisibleTo(&window) && offer->isVisibleTo(&window) && !offer->isEnabled(), "while a read runs the notice keeps its button, which cannot be pressed");
		projected.Busy = false;
		window.present_local_draft(projected);
		QApplication::processEvents();
		expect(offer->isEnabled(), "and can again once it ends");

		// The Edit view shows the file on disk: nothing is said of the diff there.
		window.review_view_picker()->segment(qt::review_view::edit)->click();
		QApplication::processEvents();
		expect(window.review_view_picker()->view() == qt::review_view::edit && notice->isHidden(), "over the Edit view a diff behind its branch is not said");
		window.review_view_picker()->segment(qt::review_view::two_panes)->click();
		QApplication::processEvents();
		expect(notice->isVisibleTo(&window), "and is said again over the diff");

		// An unpublished draft's Files keeps its capture even with the file read from disk.
		auto disk       = application::local_changes_file{ .Comparison = core::local_comparison::whole_pull_request, .Path = "src/first.cpp" };
		disk.LeftCommit = commit_oid('c');
		local.File      = disk;
		window.present_local_changes(local);
		QApplication::processEvents();
		expect(notice->source().View == core::author_source_view::captured, "a local draft's Files shows its capture");

		// A pull request's worktree compares itself: the file on disk, and
		// nothing to say of it.
		projected.Draft->Association = core::local_draft_association{ .Host = "ghe.example.test", .Owner = "acme", .Name = "engine", .Number = 41U, .HeadRef = "feature/search" };
		window.present_local_draft(projected);
		window.present_local_changes(local);
		QApplication::processEvents();
		expect(notice->source().View == core::author_source_view::whole_pull_request && notice->source().OnDisk && !notice->source().attention(),
			   "in a pull request's worktree Files shows the file on disk: " + std::string{ core::stable_name(notice->source().View) });
		expect(notice->isHidden() && notice->text().isEmpty() && window.comparison_surface()->mapTo(&window, QPoint{ 0, 0 }).y() == codeTop,
			   "and the notice is gone, the code back where it was: " + notice->text().toStdString());

		// GitHub's head is ahead: said whatever is shown, and over Edit too.
		local.Hosted.Tip      = commit_oid('e');
		local.Hosted.TipKnown = true;
		local.Hosted.Behind   = 3U;
		window.present_local_changes(local);
		QApplication::processEvents();
		expect(notice->isVisibleTo(&window) && notice->source().Notice == core::author_source_notice::github_ahead && notice->text() == QStringLiteral("GitHub has commits your branch does not."),
			   "GitHub ahead of the branch is said in card C's headline: " + notice->text().toStdString());
		expect(notice->line() == QStringLiteral("Your branch is at ddddddd. GitHub's is at eeeeeee."), "its commits on the second line: " + notice->line().toStdString());
		// No worktree host is composed here, so Fetch and Update cannot run:
		// the notice offers nothing it could not do.
		expect(offer->isHidden() && notice->source().Offer == core::author_source_offer::none, "where Fetch and Update cannot run the notice has no button");
		window.review_view_picker()->segment(qt::review_view::edit)->click();
		QApplication::processEvents();
		expect(notice->isVisibleTo(&window), "GitHub ahead is said over the Edit view too");
		window.review_view_picker()->segment(qt::review_view::two_panes)->click();
		QApplication::processEvents();

		// Leaving the draft gives Refresh back as it was.
		window.leave_local_draft();
		QApplication::processEvents();
		expect(refresh->isEnabled() == before && notice->isHidden() && notice->text().isEmpty(), "outside a draft Refresh is the pull request's again, and the notice is gone");
		std::cout << "source-notice:pass\n";
	}
} // namespace

auto main(int argc, char** argv) -> int
{
	auto application = QApplication{ argc, argv };
	if (argc > 1 && std::string_view{ argv[1] } == "--publish-steps") {
		// The publish steps alone, for a run in the platform's own style.
		the_publish_steps_are_one_checklist();
		std::cout << "local-draft-window:pass\n";
		return EXIT_SUCCESS;
	}
	if (argc > 1 && std::string_view{ argv[1] } == "--source-notice") {
		// [[BPR-2677]]. The notice alone, for a run in the platform's own
		// style: its push button is the platform's.
		the_diff_says_when_it_is_not_current();
		std::cout << "local-draft-window:pass\n";
		return EXIT_SUCCESS;
	}
	the_nib_is_beside_commit_in_the_accent();
	a_files_counts_are_green_and_red();
	the_draft_parts_stand_in_the_window();
	home_selects_one_row();
	an_associated_draft_is_on_github();
	an_unpublished_drafts_push_is_behind_show_command();
	the_publish_steps_are_one_checklist();
	a_workflow_answer_stays_while_presented();
	fix_is_absent_without_its_dispatch();
	the_update_row_is_in_author();
	a_drafts_file_is_a_tab_and_author_keeps_files_and_search();
	the_diff_says_when_it_is_not_current();
	std::cout << "local-draft-window:pass\n";
	return EXIT_SUCCESS;
}
