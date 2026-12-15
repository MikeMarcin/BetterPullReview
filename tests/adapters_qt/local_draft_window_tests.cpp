/// \file
/// \brief The owner's notes on the local-draft look of 2026-11-13, each held
/// through the real widgets: the agent's commit-message nib sits beside Commit
/// and wears the agent accent, and it is the only agent control in Local
/// Changes (an accent inventory); the tooltips of the draft's additions and of
/// Local Changes are one short sentence; Home selects one row across its lists
/// and Escape in a list clears it; the draft's additions stand in the pull
/// request window's own slots (Local Changes a tab beside Files and Search).

#include "../support/cut_controls.hpp"
#include "../support/present_while_editing.hpp"
#include "bpr/application/local_changes_host.hpp"
#include "bpr/application/local_draft_workbench.hpp"
#include "bpr/application/window_review_restoration_ports.hpp"
#include "bpr/core/local_changes.hpp"
#include "bpr/core/local_draft.hpp"
#include "bpr/core/local_draft_publication.hpp"
#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/local_changes_panel.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/local_draft_publication_area.hpp"
#include "bpr/qt/local_draft_workflow_area.hpp"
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
		expect(workflow->headline()->text() == QStringLiteral("Draft pull request #41"), "the headline names the pull request by number: " + workflow->headline()->text().toStdString());
		expect(!parts->publication()->isVisibleTo(parts->workflow_page()), "an associated draft is offered no publish steps");
		for (const auto* const refused : { "Not on GitHub", "Create draft pull request", "Check GitHub", "Check Again", "What is sent", "git push", "cannot create pull requests" }) {
			expect(!said.contains(QString::fromLatin1(refused)), std::string{ "the Workflow drawer does not say \"" } + refused + "\": " + said.toStdString());
		}
		expect(said.contains(QStringLiteral("The draft pull request is on GitHub")) && said.contains(QStringLiteral("Your commits are on GitHub")),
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
		expect(!parts->publication()->isVisibleTo(parts->workflow_page()) && !visible_words(*parts->workflow_page()).contains(QStringLiteral("Not on GitHub")),
			   "an associated draft with a stale publication plan is still not offered one");

		// An unpublished local draft keeps its publish steps.
		window.present_local_draft(draft_projection());
		window.present_local_changes(worktree_changes(core::local_push_state::missing));
		QApplication::processEvents();
		expect(parts->publication()->isVisibleTo(parts->workflow_page()) && visible_words(*parts->workflow_page()).contains(QStringLiteral("Not on GitHub")),
			   "an unpublished local draft still shows its publication area");
		std::cout << "associated-draft-on-github:pass\n";
	}

	/// [[BPR-2511]]. An unpublished local draft's publish steps print no git
	/// command by default. When the window pushes for the author (its Git
	/// allowed and commits to push) the area offers no command at all; when
	/// the author must push by hand it is behind Show command, as the
	/// Workflow row's is ([[BPR-2508]]), and shows with Copy when pressed.
	void an_unpublished_drafts_push_is_behind_show_command()
	{
		auto window = qt::workbench_window{ };
		window.resize(1600, 900);
		window.show();
		QApplication::processEvents();
		auto* const parts  = window.local_draft();
		auto* const area   = parts->publication();
		auto* const page   = parts->workflow_page();
		auto        copied = std::string{ };
		area->set_dispatch({ .Copy = [&copied](const std::string& aText) { copied = aText; } });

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
		expect(window.current_modality() == qt::review_modality::author && area->isVisibleTo(page) && visible_words(*page).contains(QStringLiteral("Not on GitHub")),
			   "the unpublished draft shows its publish steps");
		// The state is drawn in its own tone, not the tool bar's button ink.
		const auto* const state = window.findChild<QLabel*>(QStringLiteral("localDraftPublishState"));
		expect(state != nullptr && state->text() == QStringLiteral("● Push needed") && state->palette().color(state->foregroundRole()) == state->palette().color(QPalette::WindowText)
				   && state->palette().color(state->foregroundRole()) != window.palette().color(QPalette::WindowText),
			   "Push needed is drawn in its amber");
		whole_controls(window, "Author on an unpublished draft");

		// No worktree read: the push is the author's, behind Show command.
		auto said = visible_words(*page);
		expect(!said.contains(QStringLiteral("git ")) && !area->push_command()->isVisibleTo(page) && !area->copy_button()->isVisibleTo(page), "no git command is visible by default: " + said.toStdString());
		expect(area->show_push_button()->isVisibleTo(page) && area->show_push_button()->text() == QStringLiteral("Show command"), "the push to run by hand is behind Show command");
		area->show_push_button()->click();
		QApplication::processEvents();
		expect(area->push_command()->isVisibleTo(page) && area->push_command()->isReadOnly() && area->push_command()->text().startsWith(QStringLiteral("git -C "))
				   && area->copy_button()->isVisibleTo(page) && area->copy_button()->text() == QStringLiteral("Copy") && area->show_push_button()->text() == QStringLiteral("Hide command"),
			   "Show command shows the read-only push with Copy");
		area->copy_button()->click();
		expect(copied == area->push_command()->text().toStdString(), "Copy hands the exact push");
		area->show_push_button()->click();
		QApplication::processEvents();
		expect(!area->push_command()->isVisibleTo(page) && !visible_words(*page).contains(QStringLiteral("git ")), "Hide command hides it again");

		// Commits wait and BetterPullReview's Git may push: the row's Push is the push; no command here.
		window.present_local_changes(worktree_changes(core::local_push_state::missing));
		QApplication::processEvents();
		said = visible_words(*page);
		expect(!area->show_push_button()->isVisibleTo(page) && !said.contains(QStringLiteral("git ")) && parts->workflow()->findChild<QPushButton*>(QStringLiteral("localDraftWorkflowPush")) != nullptr,
			   "the window pushes: the branch row offers Push and the publish steps offer no command: " + said.toStdString());

		// Declined: the push is the author's again, still hidden until asked for.
		window.present_local_changes(worktree_changes(core::local_push_state::missing, true));
		QApplication::processEvents();
		said = visible_words(*page);
		expect(area->show_push_button()->isVisibleTo(page) && !area->push_command()->isVisibleTo(page) && !said.contains(QStringLiteral("git ")), "declined: Show command, no command text: " + said.toStdString());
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
} // namespace

auto main(int argc, char** argv) -> int
{
	auto application = QApplication{ argc, argv };
	the_nib_is_beside_commit_in_the_accent();
	a_files_counts_are_green_and_red();
	the_draft_parts_stand_in_the_window();
	home_selects_one_row();
	an_associated_draft_is_on_github();
	an_unpublished_drafts_push_is_behind_show_command();
	a_workflow_answer_stays_while_presented();
	fix_is_absent_without_its_dispatch();
	the_update_row_is_in_author();
	std::cout << "local-draft-window:pass\n";
	return EXIT_SUCCESS;
}
