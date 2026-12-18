// [[BPR-2013]], [[BPR-2014]], RFC-BPR-0106. The tour stop in the Tour tab:
// every way of arriving at a stop shows its code (AC01), a stop at rest offers
// only reading and going, and what changes it appears only while it is
// edited (AC06), and the author accepts a stop the way a file is accepted,
// with the ring green or yellow from what was accepted and Accept, with its
// one-line reason, only while it is yellow (AC02, AC03).
//
// The fixture is one stop in each state after a push: 1 Accepted, 2 Changed
// since accepted (its lines), 3 Changed since accepted (a link in its text),
// 4 Not accepted yet (drafted by the agent). `--render PREFIX` saves light and
// dark pictures of each; `--look` leaves the window open for a person.
#include "../support/review_tour_fixture.hpp"
#include "bpr/core/tour_agent_session.hpp"
#include "bpr/core/tour_stop_acceptance.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/review_tour_editor.hpp"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QElapsedTimer>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStyleHints>
#include <QToolButton>

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr;

	void expect(const bool aPass, const std::string& aMessage)
	{
		if (!aPass) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}
	void settle()
	{
		for (int round = 0; round < 6; ++round) {
			QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
			QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
			QApplication::processEvents();
		}
		auto timer = QElapsedTimer{ };
		timer.start();
		while (timer.elapsed() < 60) {
			QApplication::processEvents(QEventLoop::AllEvents, 10);
		}
	}
	void click(QWidget* aWidget, const QPoint& aAt)
	{
		auto press   = QMouseEvent{ QEvent::MouseButtonPress, QPointF{ aAt }, aWidget->mapToGlobal(QPointF{ aAt }), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier };
		auto release = QMouseEvent{ QEvent::MouseButtonRelease, QPointF{ aAt }, aWidget->mapToGlobal(QPointF{ aAt }), Qt::LeftButton, Qt::NoButton, Qt::NoModifier };
		QApplication::sendEvent(aWidget, &press);
		QApplication::sendEvent(aWidget, &release);
		settle();
	}
	void key(QWidget* aWidget, const int aKey)
	{
		auto press   = QKeyEvent{ QEvent::KeyPress, aKey, Qt::NoModifier };
		auto release = QKeyEvent{ QEvent::KeyRelease, aKey, Qt::NoModifier };
		QApplication::sendEvent(aWidget, &press);
		QApplication::sendEvent(aWidget, &release);
		settle();
	}

	// NOLINTBEGIN(bugprone-throwing-static-initialization): fixed fixture revisions; a failure ends the test.
	const auto before = *core::parse_git_commit_oid("1111111111111111111111111111111111111111");
	const auto after  = *core::parse_git_commit_oid("2222222222222222222222222222222222222222");
	// NOLINTEND(bugprone-throwing-static-initialization)

	[[nodiscard]] auto written(const std::uint64_t aId, std::string aTitle, std::string aBody, const std::uint32_t aFirst) -> core::tour_stop
	{
		auto value                 = tests::review_tour_fixture().Stops.front();
		value.Id                   = core::tour_stop_id{ aId };
		value.Title                = std::move(aTitle);
		value.Body                 = std::move(aBody);
		value.Original->First.Line = aFirst;
		value.Original->Last.Line  = aFirst + 5U;
		value.Original->Path       = "src/renderer.cpp";
		value.Related.clear();
		value.Acceptance.reset();
		return value;
	}

	/// The fixture after a push: what was accepted at `before`, checked at `after`.
	[[nodiscard]] auto pushed() -> core::review_tour
	{
		auto       draft = tests::review_tour_fixture();
		const auto files = std::vector<std::string>{ "src/renderer.cpp", "src/frame_pool.cpp" };
		draft.Stops      = {
			written(1, "Where the change starts", "The draw loop clears the target first now. `begin_frame()` hands back the retained frame, so clearing after it would erase what was kept.", 2U),
			written(2, "The pool hands back the last frame", "The pool keeps one frame and hands it back on the next draw.", 20U),
			written(3, "Marking layers dirty", "A layer is dirty until it is painted (`src/frame_pool.cpp:41-47`), and only dirty layers are drawn.", 40U),
		};
		for (auto& stop : draft.Stops) {
			stop.Acceptance = core::accept_tour_stop(draft, stop, files);
		}
		auto drafted = core::tour_stop_of({ .Path = "src/renderer_test.cpp", .FirstLine = 40U, .LastLine = 70U, .Title = "What the test pins down", .Explanation = "An idle second frame paints no layers. The test fails if `dirty_layers()` ever returns a clean layer." }, after);
		drafted.Id   = core::tour_stop_id{ 4 };
		draft.Stops.push_back(drafted);
		draft.LastStopId = 4;
		auto moved       = core::apply(draft, { .Draft = draft.Id, .Owner = draft.Owner, .ExpectedRevision = draft.Revision, .Kind = core::tour_command_kind::observe_head, .Head = after });
		expect(moved.Refusal == core::tour_refusal::none, "the head moves");
		draft = std::move(moved.Accepted);
		// What the comparison of `before` against `after` found.
		for (auto& stop : draft.Stops) {
			if (!stop.Acceptance) {
				continue;
			}
			for (auto& material : stop.Acceptance->Material) {
				const auto changed = (stop.Id.value() == 2U && !material.Reference) || (stop.Id.value() == 3U && material.Reference);
				material.CheckedAt = after;
				material.Verdict   = changed ? core::tour_material_verdict::changed : core::tour_material_verdict::unchanged;
			}
		}
		// The comparison mapped stop 2's changed lines to the new head, as a
		// push that edits lines in place does.
		auto& changed          = draft.Stops[1];
		changed.Mapped         = *changed.Original;
		changed.Mapped->Commit = after;
		changed.Mapped->Blob   = std::nullopt;
		changed.Mapping        = core::tour_mapping::changed_material;
		expect(core::validate(draft) == core::tour_refusal::none, "the fixture tour is valid");
		return draft;
	}

	void render(qt::review_tour_editor& aEditor, const std::string& aPrefix, const char* aName)
	{
		if (aPrefix.empty()) {
			return;
		}
		// Under BPR_NATIVE_LOOK (native_look_startup.cpp) the appearance is the
		// platform's own, as in the owner's window; offscreen it is only derived.
		const auto native = qEnvironmentVariable("BPR_NATIVE_LOOK") == QStringLiteral("1");
		const auto saved  = aEditor.palette();
		for (const auto& [suffix, appearance] : { std::pair{ "light", core::appearance_mode::light }, std::pair{ "dark", core::appearance_mode::dark } }) {
			if (native) {
				QGuiApplication::styleHints()->setColorScheme(appearance == core::appearance_mode::dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
				settle();
			}
			auto profile = qt::appearance_profile{ };
			profile.select_mode(appearance);
			aEditor.setPalette(profile.derive(QApplication::palette()));
			settle();
			expect(aEditor.grab().save(QString::fromStdString(aPrefix + aName + "-" + suffix + ".png")), "render saved");
		}
		aEditor.setPalette(saved);
		settle();
	}
}

auto main(int argc, char** argv) -> int
{
	QApplication application{ argc, argv };
	const auto   look   = argc > 1 && std::string_view{ argv[1] } == "--look";
	const auto   prefix = argc > 2 && std::string_view{ argv[1] } == "--render" ? std::string{ argv[2] } : std::string{ };

	auto draft   = pushed();
	auto refusal = core::tour_refusal::none;
	auto actions = std::vector<qt::tour_editor_action>{ };
	auto sent    = std::vector<core::tour_command_kind>{ };
	// The window showing the pull request knows its changed files.
	auto files = std::vector<std::string>{ "src/renderer.cpp", "src/frame_pool.cpp", "src/renderer_test.cpp" };

	qt::review_tour_editor editor;
	const auto             show = [&] { editor.present({ .Draft = std::make_shared<const core::review_tour>(draft), .Refusal = refusal, .SavedRevision = draft.Revision, .ChangedFiles = files }); };
	editor.set_dispatch(
		[&](const core::tour_command aCommand) {
			sent.push_back(aCommand.Kind);
			auto command = aCommand;
			// As the window does: the changed files it knows go with Accept.
			if (command.Kind == core::tour_command_kind::accept || command.Kind == core::tour_command_kind::complete) {
				command.Files = files;
			}
			auto outcome = core::apply(draft, command);
			refusal      = outcome.Refusal;
			if (outcome.Refusal == core::tour_refusal::none) {
				draft = std::move(outcome.Accepted);
			}
			show();
		},
		[&](const qt::tour_editor_action aAction) { actions.push_back(aAction); });
	editor.set_agent_readiness(qt::agent_setup_readiness::ready);
	// Tall enough for the tour's tab's whole document: nothing here scrolls.
	editor.resize(440, 1600);
	editor.show();
	show();
	editor.show_stops();
	settle();
	if (look) {
		editor.setWindowTitle(QStringLiteral("Tour stops after a push: 1 Accepted, 2 its lines changed, 3 a link changed, 4 not accepted yet"));
		return QApplication::exec();
	}

	auto* const outline = editor.outline();
	auto* const source  = editor.findChild<QLabel*>(QStringLiteral("tourStopSource"));
	auto* const accept  = editor.accept_button();
	auto* const reason  = editor.accept_reason();
	expect(outline != nullptr && outline->count() == 4 && source != nullptr && accept != nullptr && reason != nullptr, "the route and the card's parts exist");
	const auto navigations = [&] { return std::ranges::count(actions, qt::tour_editor_action::navigate_stop); };
	const auto shown       = [&](const char* aName) {
		auto* const widget = editor.findChild<QWidget*>(QString::fromLatin1(aName));
		return widget != nullptr && widget->isVisibleTo(&editor);
	};
	const auto stopAt = [&](const std::uint64_t aId) { return *std::ranges::find(draft.Stops, core::tour_stop_id{ aId }, &core::tour_stop::Id); };
	const auto state  = [&](const std::uint64_t aId) { return core::decide_tour_stop_acceptance(draft, stopAt(aId)).State; };

	// AC02. Each state from the core, and its ring.
	expect(state(1) == core::tour_acceptance_state::accepted && state(2) == core::tour_acceptance_state::changed && state(3) == core::tour_acceptance_state::changed && state(4) == core::tour_acceptance_state::not_accepted, "the fixture holds one stop in each state");
	const auto ring = [&](const int aRow) { return static_cast<core::tour_acceptance_state>(outline->item(aRow)->data(Qt::UserRole + 1).toInt()); };
	expect(ring(0) == core::tour_acceptance_state::accepted && ring(1) == core::tour_acceptance_state::changed && ring(2) == core::tour_acceptance_state::changed && ring(3) == core::tour_acceptance_state::not_accepted, "each ring draws its stop's state");
	expect(outline->item(0)->data(Qt::AccessibleTextRole).toString().contains(QStringLiteral("Accepted")) && outline->item(1)->data(Qt::AccessibleTextRole).toString().contains(QStringLiteral("Changed since accepted")) && outline->item(3)->data(Qt::AccessibleTextRole).toString().contains(QStringLiteral("Not accepted yet")), "each row says its state in Review's words");
	expect(!outline->item(3)->text().contains(QStringLiteral("Suggested")), "no Suggested word");

	// AC06 and AC07. Gone from the application.
	for (const auto* name : { "tourReturn", "tourComplete", "tourHeadChip", "tourHeadConfirm", "tourSuggestOutline", "tourSuggestedOutline", "tourInsertOutline" }) {
		expect(editor.findChild<QWidget*>(QString::fromLatin1(name)) == nullptr, std::string{ name } + " is gone");
	}
	for (auto* const button : editor.findChildren<QAbstractButton*>()) {
		const auto text = button->text();
		expect(!text.contains(QStringLiteral("Ready, next")) && !text.contains(QStringLiteral("Show in code")) && !text.contains(QStringLiteral("Suggest an outline")) && !text.contains(QStringLiteral("Head changed")), "no button reads " + text.toStdString());
	}

	// AC06. Stop 1 at rest, accepted: its title, ring, lines link, text,
	// Edit and its chat; nothing that changes it, and no Accept.
	editor.go_to_stop(core::tour_stop_id{ 1 });
	settle();
	render(editor, prefix, "stop-accepted");
	expect(shown("tourStopReadTitle") && shown("tourStopEdit") && shown("tourStopReader") && shown("tourStopSource") && source->text().contains(QStringLiteral("<a ")), "at rest: title, Edit, text and the file-and-lines link");
	for (const auto* name : { "tourStopTitle", "tourStopBody", "tourStopMagic", "tourStopCancel", "tourStopSave", "tourStopMore" }) {
		expect(!shown(name), std::string{ name } + " is not offered at rest");
	}
	// [[BPR-2676]], the owner: "I also don't think the trash can should be
	// locked behind the edit anymore". Remove is on every stop at rest.
	expect(shown("tourStopRemove"), "the trash is offered at rest");
	expect(!accept->isVisibleTo(&editor) && !reason->isVisibleTo(&editor), "an accepted stop asks for nothing");

	// Each yellow stop at rest: Accept, with its reason.
	const auto yellow = [&](const std::uint64_t aId, const QString& aReason, const char* aName) {
		editor.go_to_stop(core::tour_stop_id{ aId });
		settle();
		render(editor, prefix, aName);
		expect(accept->isVisibleTo(&editor) && accept->isEnabled() && accept->text() == QStringLiteral("Accept") && reason->isVisibleTo(&editor) == !aReason.isEmpty() && (aReason.isEmpty() || reason->text() == aReason), "stop " + std::to_string(aId) + " offers Accept, saying: " + reason->text().toStdString());
		for (const auto* name : { "tourStopCancel", "tourStopSave", "tourStopMore", "tourStopMagic" }) {
			expect(!shown(name), std::string{ name } + " is not offered at rest on a yellow stop");
		}
	};
	// [[BPR-2676]]. A stop whose own code the push changed is kept where its
	// code is, given other lines or removed: its foot offers those in
	// Accept's place and says where it stands.
	editor.go_to_stop(core::tour_stop_id{ 2 });
	settle();
	render(editor, prefix, "stop-changed-lines");
	auto* const keep = editor.findChild<QPushButton*>(QStringLiteral("tourStopKeepHere"));
	auto* const pick = editor.findChild<QPushButton*>(QStringLiteral("tourStopPickLines"));
	expect(!accept->isVisibleTo(&editor) && keep != nullptr && keep->isVisibleTo(&editor) && keep->text() == QStringLiteral("Keep on these lines") && pick != nullptr && pick->isVisibleTo(&editor) && pick->text() == QStringLiteral("Pick new lines") && shown("tourStopRemove"),
		   "stop 2 offers Keep on these lines, Pick new lines and the trash in Accept's place");
	expect(reason->isVisibleTo(&editor) && reason->text().startsWith(QStringLiteral("Its code changed in the push")), "and says where it stands: " + reason->text().toStdString());
	yellow(3, QStringLiteral("src/frame_pool.cpp:41-47, which this stop links to, changed."), "stop-changed-link");
	// Owner look v002: a stop never accepted needs no reason beside Accept.
	yellow(4, QString{ }, "stop-not-accepted");

	// Owner on the live build, 2026-11-11: "Things are moving around as I
	// click them". Opening the stop for editing moves neither its chat
	// toggle, its title's place nor its file-and-lines link, and the panel
	// says no routine save state.
	const auto at = [&](const char* aName) {
		auto* const widget = editor.findChild<QWidget*>(QString::fromLatin1(aName));
		return widget != nullptr ? widget->mapTo(&editor, QPoint{ 0, 0 }) : QPoint{ -1, -1 };
	};
	const auto chatAtRest   = at("tourStopChat");
	const auto sourceAtRest = at("tourStopSource");
	expect(!shown("tourSaveStatus") && !shown("tourWritingStatus") && !shown("tourFoot"), "no routine status text in the panel");
	// AC06. Edited: the fields, Enhance, More, Remove, Cancel and Save.
	editor.begin_stop_edit();
	settle();
	render(editor, prefix, "stop-editing");
	expect(at("tourStopChat") == chatAtRest && at("tourStopSource") == sourceAtRest,
		   "editing the stop moves neither its chat toggle nor its lines link: the toggle from " + std::to_string(chatAtRest.x()) + "," + std::to_string(chatAtRest.y()) + " to " + std::to_string(at("tourStopChat").x()) + "," + std::to_string(at("tourStopChat").y())
			   + ", the link from " + std::to_string(sourceAtRest.x()) + "," + std::to_string(sourceAtRest.y()) + " to " + std::to_string(at("tourStopSource").x()) + "," + std::to_string(at("tourStopSource").y()));
	for (const auto* name : { "tourStopTitle", "tourStopBody", "tourStopMagic", "tourStopMore", "tourStopRemove", "tourStopCancel", "tourStopSave" }) {
		expect(shown(name), std::string{ name } + " is offered while the stop is edited");
	}
	expect(!accept->isVisibleTo(&editor), "while it is edited the editor's Accept is the card's action");
	// Owner look v002: Save is Accept (it accepts), Cancel the same native
	// button at the same size, and every tool says what it does.
	auto* const editAccept = editor.findChild<QPushButton*>(QStringLiteral("tourStopSave"));
	auto* const editCancel = editor.findChild<QPushButton*>(QStringLiteral("tourStopCancel"));
	expect(editAccept->text() == QStringLiteral("Accept") && editAccept->isDefault() && editCancel->text() == QStringLiteral("Cancel"), "the edited stop's foot reads Cancel and Accept");
	expect(editCancel->metaObject() == &QPushButton::staticMetaObject && editCancel->size() == editAccept->size(), "Cancel and Accept are one kind of button at one size");
	// Owner look 2026-11-11 (`1d39ba1e`): no hint under the tools, and Enhance
	// is its nib alone, named for the keyboard and in its tooltip.
	expect(editor.findChild<QLabel*>(QStringLiteral("tourStopToolsHint")) == nullptr, "no hint text under the editing tools");
	auto* const enhance = editor.findChild<QPushButton*>(QStringLiteral("tourStopMagic"));
	expect(enhance != nullptr && enhance->text().isEmpty() && !enhance->icon().isNull() && enhance->accessibleName().startsWith(QStringLiteral("Enhance")) && !enhance->toolTip().isEmpty(), "Enhance is the icon alone, with its name and tooltip");
	// [[BPR-2687]], owner on BPR-2686's look: Pick new lines in More's menu
	// alone, the written stop's controls on one row, and no link options.
	// The row is the trash, Cancel and Accept, with Enhance and More at its
	// end; nothing of the stop's sits between the explanation and that row
	// but its lines.
	{
		const auto top    = [&](const char* aName) { return editor.findChild<QWidget*>(QString::fromLatin1(aName))->mapTo(&editor, QPoint{ 0, 0 }).y(); };
		const auto middle = [&](const char* aName) {
			auto* const widget = editor.findChild<QWidget*>(QString::fromLatin1(aName));
			return widget->mapTo(&editor, QPoint{ 0, widget->height() / 2 }).y();
		};
		const auto row = middle("tourStopSave");
		for (const auto* name : { "tourStopRemove", "tourStopCancel", "tourStopMagic", "tourStopMore" }) {
			expect(std::abs(middle(name) - row) <= 2, std::string{ name } + " is on Accept's row: " + std::to_string(middle(name)) + " against " + std::to_string(row));
		}
		expect(editor.findChild<QWidget*>(QStringLiteral("tourStopMore"))->mapTo(&editor, QPoint{ 0, 0 }).x() > editor.findChild<QWidget*>(QStringLiteral("tourStopSave"))->mapTo(&editor, QPoint{ 0, 0 }).x()
				   && top("tourStopSave") > top("tourStopBody"),
			   "Enhance and More end the row under the explanation, after Accept");
		// [[BPR-2690]], owner on BPR-2687's look: "now the trashcan belongs in
		// that right group. And the enhance button should get sized to match
		// the trash button, so all 3 match style." Enhance, More, then the
		// trash, side by side at the row's right end, one square each.
		{
			const auto left  = [&](const char* aName) { return editor.findChild<QWidget*>(QString::fromLatin1(aName))->mapTo(&editor, QPoint{ 0, 0 }).x(); };
			const auto right = [&](const char* aName) {
				auto* const widget = editor.findChild<QWidget*>(QString::fromLatin1(aName));
				return widget->mapTo(&editor, QPoint{ widget->width(), 0 }).x();
			};
			expect(right("tourStopSave") < left("tourStopMagic") && right("tourStopMagic") <= left("tourStopMore") && right("tourStopMore") <= left("tourStopRemove"), "Accept, then Enhance, More and the trash, left to right");
			expect(left("tourStopMore") - right("tourStopMagic") <= 6 && left("tourStopRemove") - right("tourStopMore") <= 6, "the three stand together as one group");
			auto* const fields = editor.findChild<QWidget*>(QStringLiteral("tourStopFields"));
			expect(right("tourStopRemove") >= fields->mapTo(&editor, QPoint{ fields->width(), 0 }).x() - 40, "the trash ends the row, at the explanation's right edge");
			const auto side = editor.findChild<QWidget*>(QStringLiteral("tourStopRemove"))->size();
			for (const auto* name : { "tourStopMagic", "tourStopMore" }) {
				expect(editor.findChild<QWidget*>(QString::fromLatin1(name))->size() == side, std::string{ name } + " is the trash's size: " + std::to_string(editor.findChild<QWidget*>(QString::fromLatin1(name))->width()) + "x" + std::to_string(editor.findChild<QWidget*>(QString::fromLatin1(name))->height()) + " against " + std::to_string(side.width()) + "x" + std::to_string(side.height()));
			}
		}
		for (const auto* name : { "tourEditPickLines", "tourAddRelated", "tourRemoveRelated", "tourRelatedSources", "tourUseSelectedLines" }) {
			expect(editor.findChild<QWidget*>(QString::fromLatin1(name)) == nullptr, std::string{ name } + " is gone");
		}
		for (auto* const button : editor.findChild<QWidget*>(QStringLiteral("tourStopFields"))->findChildren<QAbstractButton*>()) {
			expect(!button->isVisibleTo(&editor) || button->text() != QStringLiteral("Pick new lines") || button->objectName() == QStringLiteral("tourStopPickLines"), "no Pick new lines words drawn on the written stop: " + button->objectName().toStdString());
		}
		auto* const more = editor.findChild<QMenu*>(QStringLiteral("tourStopMoreMenu"));
		auto        menu = QStringList{ };
		for (auto* const item : more != nullptr ? more->actions() : QList<QAction*>{ }) {
			if (!item->isSeparator()) {
				menu << item->text();
			}
		}
		expect(menu == QStringList{ QStringLiteral("Pick new lines") }, "More offers Pick new lines alone: " + menu.join(QStringLiteral(", ")).toStdString());
		if (!prefix.empty() && more != nullptr) {
			// The menu as More opens it, for the look's still.
			editor.findChild<QToolButton*>(QStringLiteral("tourStopMore"))->click();
			settle();
			expect(more->isVisible() && more->grab().save(QString::fromStdString(prefix + "stop-editing-more-menu.png")), "More's menu render saved");
			more->hide();
			settle();
		}
		auto* const pickLines = editor.findChild<QAction*>(QStringLiteral("tourStopMorePickLines"));
		expect(pickLines != nullptr && pickLines->toolTip().startsWith(QStringLiteral("Opens this stop's file")), "Pick new lines says what it does");
		// A stop the push left alone, written: Pick new lines picks for it,
		// and it stays written, unsaved words and all, when the pick ends.
		const auto written = editor.stop_being_written();
		editor.stop_body()->setPlainText(editor.stop_body()->toPlainText() + QStringLiteral(" Unsaved."));
		pickLines->trigger();
		settle();
		expect(written && editor.picking_lines() == written && editor.stop_view().Mode == core::tour_stop_view_mode::edit, "Pick new lines picks for the stop being written");
		editor.cancel_line_pick();
		settle();
		expect(!editor.picking_lines() && editor.stop_being_written() == written && editor.stop_body()->toPlainText().endsWith(QStringLiteral(" Unsaved.")), "and ending the pick leaves it written with its words");
		editor.stop_body()->setPlainText(editor.stop_body()->toPlainText().chopped(9));
		settle();
	}

	// AC06. Every operation offered before is still reachable: the stop's
	// context menu holds the route's operations and Mark not accepted.
	auto texts = QStringList{ };
	for (auto* const item : editor.stop_menu()->actions()) {
		if (!item->isSeparator()) {
			texts << item->text();
		}
	}
	for (const auto& wanted : { QStringLiteral("Edit"), QStringLiteral("Open side chat about this stop"), QStringLiteral("Insert a stop after"), QStringLiteral("Duplicate"), QStringLiteral("Merge with next"), QStringLiteral("Move up"), QStringLiteral("Move down"), QStringLiteral("Mark not accepted"), QStringLiteral("Remove stop") }) {
		expect(texts.contains(wanted), "the stop's context menu offers " + wanted.toStdString());
	}
	expect(editor.findChild<QAction*>(QStringLiteral("tourRetarget")) == nullptr, "Use selected lines and its key are gone");

	// AC03. Save of an edit accepts the stop.
	editor.stop_body()->setPlainText(QString::fromStdString(stopAt(4).Body + " It runs in CI."));
	settle();
	expect(state(4) == core::tour_acceptance_state::not_accepted, "typing accepts nothing");
	editor.findChild<QPushButton*>(QStringLiteral("tourStopSave"))->click();
	settle();
	expect(state(4) == core::tour_acceptance_state::accepted && !accept->isVisibleTo(&editor), "the editor's Accept accepts the stop it kept");
	render(editor, prefix, "stop-saved");

	// AC03. Keep on the current stop accepts it, and moves nowhere.
	editor.go_to_stop(core::tour_stop_id{ 2 });
	settle();
	keep->click();
	settle();
	expect(state(2) == core::tour_acceptance_state::accepted && editor.selected_stop()->Id == core::tour_stop_id{ 2 } && !accept->isVisibleTo(&editor) && !keep->isVisibleTo(&editor), "Keep accepts the current stop and stays on it");

	// AC03. Opening a stop and clicking its ring accept nothing. RFC-BPR-0133:
	// on the drawer's route, where a stop is arrived at and its card opens and
	// closes; arriving there shows its code.
	const auto accepts = std::ranges::count(sent, core::tour_command_kind::accept);
	editor.set_mode(qt::tour_editor_mode::route);
	settle();
	editor.go_to_stop(core::tour_stop_id{ 3 });
	settle();
	editor.stop_collapse_button()->click();
	settle();
	expect(editor.stop_collapsed(), "the ring closes the stop");
	const auto rect = outline->visualItemRect(outline->item(2));
	const auto was  = navigations();
	click(outline->viewport(), QPoint{ rect.left() + 120, rect.top() + 12 });
	expect(!editor.stop_collapsed() && std::ranges::count(sent, core::tour_command_kind::accept) == accepts && state(3) == core::tour_acceptance_state::changed, "opening the stop and its ring accept nothing");

	// AC01. Choosing the row already current shows its code too.
	expect(navigations() == was + 1, "choosing the row that is already current shows its code");

	// AC01. Every other arrival: another row, the keyboard, a link to a
	// stop (a notice's, a proposal's, Overview's) even to the current one,
	// Next changed stop's path, and the stop's file-and-lines link.
	auto       count = navigations();
	const auto other = outline->visualItemRect(outline->item(0));
	click(outline->viewport(), QPoint{ other.left() + 120, other.top() + 12 });
	expect(navigations() == count + 1 && editor.selected_stop()->Id == core::tour_stop_id{ 1 }, "choosing another row shows its code");
	count = navigations();
	outline->setFocus();
	key(outline, Qt::Key_Down);
	expect(navigations() == count + 1 && editor.selected_stop()->Id == core::tour_stop_id{ 2 }, "the stop keys show its code");
	count = navigations();
	editor.go_to_stop(core::tour_stop_id{ 2 });
	settle();
	expect(navigations() == count + 1, "a link to the current stop shows its code");
	count = navigations();
	editor.go_to_stop(core::tour_stop_id{ 4 });
	settle();
	expect(navigations() == count + 1, "a link to another stop shows its code");
	count = navigations();
	emit source->linkActivated(QStringLiteral("stop"));
	settle();
	expect(navigations() == count + 1, "the file-and-lines link brings the lines back");

	// Mark not accepted turns a stop yellow again.
	auto* const mark = editor.findChild<QAction*>(QStringLiteral("tourMarkNotAccepted"));
	expect(mark != nullptr, "Mark not accepted exists");
	mark->trigger();
	settle();
	expect(state(4) == core::tour_acceptance_state::not_accepted && accept->isVisibleTo(&editor), "Mark not accepted");

	// Critical review finding 3. Its lines changed and none are mapped at the
	// new head: Accept cannot record them, so it asks for its lines there
	// rather than turning green with nothing to compare.
	auto& unmapped = *std::ranges::find(draft.Stops, core::tour_stop_id{ 3 }, &core::tour_stop::Id);
	for (auto& material : unmapped.Acceptance->Material) {
		material.Verdict = material.Reference ? core::tour_material_verdict::unchanged : core::tour_material_verdict::missing;
	}
	show();
	editor.go_to_stop(core::tour_stop_id{ 3 });
	settle();
	// [[BPR-2676]]. It says so, with no Accept and no Keep, which have
	// nothing to stand on. This is the drawer's follower: lines are picked
	// and stops removed in the tour's tab, where a stop is written.
	expect(!accept->isVisibleTo(&editor) && !keep->isVisibleTo(&editor) && !pick->isVisibleTo(&editor) && !shown("tourStopRemove") && reason->text() == QStringLiteral("Its lines are no longer in the file: src/renderer.cpp:41-46 \u2192 no longer in the file"),
		   "a stop whose lines are gone at the new head asks for its lines there: " + reason->text().toStdString());
	const auto acceptsBefore = std::ranges::count(sent, core::tour_command_kind::accept);
	editor.accept_stop(core::tour_stop_id{ 3 });
	settle();
	expect(std::ranges::count(sent, core::tour_command_kind::accept) == acceptsBefore + 1 && state(3) == core::tour_acceptance_state::changed, "an Accept that reaches the core anyway is refused");

	// Re-review finding 4. A stop whose text names another file is accepted
	// with the pull request's changed files; while the window does not know
	// them the button says so, as the core decides, instead of being refused.
	auto& naming = *std::ranges::find(draft.Stops, core::tour_stop_id{ 4 }, &core::tour_stop::Id);
	naming.Body  = "The pool hands back the frame (`src/frame_pool.cpp:41-47`), so clear first.";
	naming.Acceptance.reset();
	const auto known = files;
	files.clear();
	show();
	editor.go_to_stop(core::tour_stop_id{ 4 });
	settle();
	expect(accept->isVisibleTo(&editor) && !accept->isEnabled() && reason->text() == QStringLiteral("Accept it once the pull request's files load."), "without the changed files Accept is disabled and says why: " + reason->text().toStdString());
	files = known;
	show();
	settle();
	expect(accept->isVisibleTo(&editor) && accept->isEnabled() && !reason->isVisibleTo(&editor), "with them Accept is offered, with nothing beside it: " + reason->text().toStdString());
	accept->click();
	settle();
	expect(state(4) == core::tour_acceptance_state::accepted, "and accepts the stop with its reference");
	std::cout << "tour-stop-card:pass\n";
	return EXIT_SUCCESS;
}
