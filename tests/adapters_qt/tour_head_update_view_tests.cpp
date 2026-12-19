// [[BPR-2676]]. The tour's tab after the pull request moved. The notice says
// it once, over the stops, and lists only the stops that need the author,
// each with where it was, where its code is now and what may be done; a
// stop's actions (Accept, Keep, Pick new lines, the trash) are one group
// beside its words however wide the tab is; the trash is on every stop at
// rest and removes at once, with Undo; and a published tour's head names what
// keeps its update back.
//
// [[BPR-2679]]. And fixed by the agent or by hand: Fix with the agent leads
// the notice and its answer waits there as a proposal for each stop, accepted
// stop by stop or all at once and undone as one edit; the trash is the first
// of every stop's actions, asks before it removes and turns red under Shift,
// when a click removes at once; Pick new lines begins a mode the window is
// told of, which Cancel leaves with the stop as it was.
//
// `--render PREFIX` saves the tab at 1100 and 2560 pixels, light and dark.
#include "../support/review_tour_fixture.hpp"
#include "bpr/core/review_tour_destination.hpp"
#include "bpr/core/review_tour_update.hpp"
#include "bpr/core/tour_fix_up.hpp"
#include "bpr/core/tour_head_update.hpp"
#include "bpr/core/tour_stop_acceptance.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/destructive_question.hpp"
#include "bpr/qt/quiet_push_button.hpp"
#include "bpr/qt/review_tour_editor.hpp"

#include <QAction>
#include <QApplication>
#include <QElapsedTimer>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QToolButton>

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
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

	/// A click with Shift held, as a person makes it.
	void shift_click(QWidget& aControl)
	{
		const auto at     = QPointF{ aControl.rect().center() };
		const auto global = QPointF{ aControl.mapToGlobal(aControl.rect().center()) };
		auto       press  = QMouseEvent{ QEvent::MouseButtonPress, at, global, Qt::LeftButton, Qt::LeftButton, Qt::ShiftModifier };
		QApplication::sendEvent(&aControl, &press);
		auto release = QMouseEvent{ QEvent::MouseButtonRelease, at, global, Qt::LeftButton, Qt::NoButton, Qt::ShiftModifier };
		QApplication::sendEvent(&aControl, &release);
	}

	// NOLINTBEGIN(bugprone-throwing-static-initialization): fixed fixture revisions; a failure ends the test.
	const auto after = *core::parse_git_commit_oid("2222222222222222222222222222222222222222");
	// NOLINTEND(bugprone-throwing-static-initialization)

	/// A published tour of four stops, as it stands before any push.
	[[nodiscard]] auto published() -> core::review_tour
	{
		auto       draft = tests::review_tour_fixture();
		const auto base  = draft.Stops.front();
		draft.Stops.clear();
		const auto titles = std::vector<std::string>{ "Where the change starts", "The pool hands back the last frame", "Marking layers dirty", "What the test pins down" };
		for (std::uint64_t id = 1U; id <= 4U; ++id) {
			auto stop                 = base;
			stop.Id                   = core::tour_stop_id{ id };
			stop.Title                = titles[id - 1U];
			stop.Body                 = "The draw loop clears the target first now, so what was kept is not erased.";
			stop.Original->Path       = id == 4U ? "src/renderer_test.cpp" : "src/renderer.cpp";
			stop.Original->First.Line = static_cast<std::uint32_t>(id * 20U);
			stop.Original->Last.Line  = static_cast<std::uint32_t>(id * 20U + 5U);
			stop.Related.clear();
			stop.Acceptance.reset();
			draft.Stops.push_back(std::move(stop));
		}
		draft.LastStopId    = 4U;
		draft               = tests::accept_tour_fixture(std::move(draft));
		draft.Remote        = core::tour_remote_binding{ .Kind = core::tour_remote_kind::review, .DatabaseId = 501U, .Entity = "PRR_501", .Actor = "octo", .WebUrl = "https://example.invalid/o/r/pull/5#pullrequestreview-501", .Own = true };
		draft.IndexBaseline = core::tour_field_baseline{ .Raw = "Tour" };
		for (auto& stop : draft.Stops) {
			stop.Remote   = core::tour_remote_binding{ .Kind = core::tour_remote_kind::line_comment, .DatabaseId = 600U + stop.Id.value(), .Entity = "PRRC_" + std::to_string(stop.Id.value()), .Actor = "octo", .WebUrl = "https://example.invalid/o/r/pull/5#discussion_r" + std::to_string(600U + stop.Id.value()), .Review = "PRR_501", .Own = true };
			stop.Baseline = core::tour_field_baseline{ .Raw = stop.Body };
		}
		expect(core::validate(draft) == core::tour_refusal::none, "the published fixture tour is valid");
		return draft;
	}

	/// That tour after a push: the first stop's code moved down two lines
	/// unchanged, the second's changed where it stood, the third's is gone,
	/// the fourth's file was not touched.
	[[nodiscard]] auto pushed() -> core::review_tour
	{
		auto draft = published();
		auto moved = core::apply(draft, { .Draft = draft.Id, .Owner = draft.Owner, .ExpectedRevision = draft.Revision, .Kind = core::tour_command_kind::observe_head, .Head = after });
		expect(moved.Refusal == core::tour_refusal::none, "the head moves");
		draft               = std::move(moved.Accepted);
		const auto compared = [&](const std::size_t aIndex, const core::tour_mapping aMapping, const std::uint32_t aShift) {
			auto& stop   = draft.Stops[aIndex];
			stop.Mapping = aMapping;
			stop.Mapped.reset();
			if (aMapping != core::tour_mapping::missing) {
				stop.Mapped         = *stop.Original;
				stop.Mapped->Commit = after;
				stop.Mapped->Blob   = std::nullopt;
				stop.Mapped->First.Line += aShift;
				stop.Mapped->Last.Line += aShift;
			}
			for (auto& material : stop.Acceptance->Material) {
				material.CheckedAt = after;
				material.Verdict   = aMapping == core::tour_mapping::unchanged_material ? core::tour_material_verdict::unchanged : aMapping == core::tour_mapping::changed_material ? core::tour_material_verdict::changed
																																													: core::tour_material_verdict::missing;
			}
		};
		compared(0U, core::tour_mapping::unchanged_material, 2U);
		compared(1U, core::tour_mapping::changed_material, 0U);
		compared(2U, core::tour_mapping::missing, 0U);
		compared(3U, core::tour_mapping::unchanged_material, 0U);
		expect(core::validate(draft) == core::tour_refusal::none, "the fixture tour is valid");
		return draft;
	}
}

auto main(int argc, char** argv) -> int
{
	QApplication application{ argc, argv };
	const auto   look   = argc > 1 && std::string_view{ argv[1] } == "--look";
	const auto   prefix = argc > 2 && std::string_view{ argv[1] } == "--render" ? std::string{ argv[2] } : std::string{ };

	auto draft   = pushed();
	auto history = std::vector<core::review_tour>{ };
	auto actions = std::vector<qt::tour_editor_action>{ };
	auto files   = std::vector<std::string>{ "src/renderer.cpp", "src/renderer_test.cpp" };

	qt::review_tour_editor editor;
	const auto             show = [&] { editor.present({ .Draft = std::make_shared<const core::review_tour>(draft), .SavedRevision = draft.Revision, .ChangedFiles = files }); };
	editor.set_dispatch(
		[&](const core::tour_command aCommand) {
			auto command = aCommand;
			if (command.Kind == core::tour_command_kind::accept || command.Kind == core::tour_command_kind::complete) {
				command.Files = files;
			}
			auto outcome = core::apply(draft, command);
			expect(outcome.Refusal == core::tour_refusal::none, "the editor's command applies");
			history.push_back(draft);
			draft = std::move(outcome.Accepted);
			show();
		},
		[&](const qt::tour_editor_action aAction) {
			actions.push_back(aAction);
			// As the host does: Undo restores the tour before the last edit.
			if (aAction == qt::tour_editor_action::undo_structure && !history.empty()) {
				auto restored     = history.back();
				restored.Revision = draft.Revision + 1U;
				history.pop_back();
				draft = std::move(restored);
				show();
			}
		});
	editor.set_agent_readiness(qt::agent_setup_readiness::ready);
	editor.set_mode(qt::tour_editor_mode::document);
	editor.resize(1100, 2400);
	editor.show();
	show();
	editor.show_stops();
	settle();
	if (look) {
		editor.setWindowTitle(QStringLiteral("A published tour after a push: 1 moved, 2 changed, 3 gone, 4 untouched"));
		return QApplication::exec();
	}
	const auto render = [&](const char* aName) {
		if (prefix.empty()) {
			return;
		}
		const auto saved = editor.palette();
		for (const auto& [suffix, appearance] : { std::pair{ "light", core::appearance_mode::light }, std::pair{ "dark", core::appearance_mode::dark } }) {
			auto profile = qt::appearance_profile{ };
			profile.select_mode(appearance);
			editor.setPalette(profile.derive(QApplication::palette()));
			settle();
			expect(editor.grab().save(QString::fromStdString(prefix + aName + "-" + suffix + ".png")), "render saved");
		}
		editor.setPalette(saved);
		settle();
	};
	const auto shown = [&](const QString& aName) {
		auto* const widget = editor.findChild<QWidget*>(aName);
		return widget != nullptr && widget->isVisibleTo(&editor);
	};
	const auto words = [&](const QString& aName) {
		const auto* const value = editor.findChild<QLabel*>(aName);
		return value != nullptr && value->isVisibleTo(&editor) ? value->text().toStdString() : std::string{ };
	};
	const auto button = [&](const QString& aName) { return editor.findChild<QPushButton*>(aName); };

	// The notice: said once, with what needs nothing and what needs the author.
	expect(shown(QStringLiteral("tourMovedNotice")) && words(QStringLiteral("tourMovedTitle")) == "The pull request moved since this tour was published", "the tab says the pull request moved: " + words(QStringLiteral("tourMovedTitle")));
	expect(words(QStringLiteral("tourMovedDetail")) == "Its stops were placed at 1111111; the pull request is at 2222222 now. 2 published stops have the same code there and need nothing. 2 stops need your decision.", "and what that means: " + words(QStringLiteral("tourMovedDetail")));
	expect(!shown(QStringLiteral("tourMovedFollow")), "no press is offered when GitHub carries the unchanged stops itself");
	expect(!shown(QStringLiteral("tourMovedStop1")) && shown(QStringLiteral("tourMovedStop2")) && shown(QStringLiteral("tourMovedStop3")) && !shown(QStringLiteral("tourMovedStop4")), "only the stops that need the author are listed");
	expect(words(QStringLiteral("tourMovedPlace2")) == "src/renderer.cpp:41-46, the same lines at the new head" && words(QStringLiteral("tourMovedPlace3")) == "src/renderer.cpp:61-66 \xE2\x86\x92 no longer in the file", "each says where it was and where its code is: " + words(QStringLiteral("tourMovedPlace2")) + " / " + words(QStringLiteral("tourMovedPlace3")));
	expect(editor.findChild<QLabel*>(QStringLiteral("tourMovedGo2"))->text().contains(QStringLiteral("Its code changed in the push")) && editor.findChild<QLabel*>(QStringLiteral("tourMovedGo3"))->text().contains(QStringLiteral("Its lines are no longer in the file")), "and its state in words");
	expect(button(QStringLiteral("tourMovedKeep2"))->text() == QStringLiteral("Keep on these lines") && button(QStringLiteral("tourMovedPick2"))->text() == QStringLiteral("Pick new lines") && button(QStringLiteral("tourMovedDrop2"))->text() == QStringLiteral("Drop stop"), "a changed stop: keep, pick or drop");
	expect(button(QStringLiteral("tourMovedKeep3")) == nullptr && button(QStringLiteral("tourMovedPick3")) != nullptr && button(QStringLiteral("tourMovedDrop3")) != nullptr, "a stop whose lines are gone: pick or drop");
	expect(button(QStringLiteral("tourMovedDrop2"))->toolTip().contains(QStringLiteral("stay on GitHub")), "dropping a published stop says its comment stays");

	// The head names what keeps the update back, on a real button.
	expect(editor.head().State == core::tour_head_state::published_changed && editor.head().PublishDisabled && editor.head().Why == "Stops 2 and 3 need a decision first.", "the head names the stops: " + editor.head().Why);
	auto* const update = button(QStringLiteral("tourHeadUpdate"));
	expect(update != nullptr && update->isVisibleTo(&editor) && update->text() == QStringLiteral("Publish update…") && !update->isEnabled() && !update->isFlat() && update->toolTip() == QStringLiteral("Stops 2 and 3 need a decision first."), "Publish update… is a push button, off, and says why");
	expect(words(QStringLiteral("tourDocumentState")).find("Stops 2 and 3 need a decision first.") != std::string::npos, "the tab's state line says it too: " + words(QStringLiteral("tourDocumentState")));
	render("moved-1100");

	// One group, at 1100 and at 2560 pixels: each choice within a few pixels
	// of the one before it, at the start of the row.
	const auto grouped = [&](const std::vector<QWidget*>& aControls, const QWidget& aWithin, const std::string& aWhat) {
		auto previous = -1;
		for (auto* const control : aControls) {
			expect(control != nullptr && control->isVisibleTo(&editor), aWhat + ": a control of the group shows");
			const auto left = control->mapTo(&aWithin, QPoint{ 0, 0 }).x();
			if (previous >= 0) {
				expect(left - previous >= 0 && left - previous <= 12, aWhat + ": controls sit side by side (" + std::to_string(left - previous) + " pixels apart at " + std::to_string(editor.width()) + ")");
			} else {
				expect(left <= 80, aWhat + ": the group starts at the stop's words (" + std::to_string(left) + " at " + std::to_string(editor.width()) + ")");
			}
			previous = left + control->width();
		}
	};
	const auto cardOf = [&](const std::uint64_t aStop) -> QWidget* {
		for (auto* const card : editor.findChildren<QWidget*>(QStringLiteral("tourStopReadCard"))) {
			auto* const title = card->findChild<QLabel*>(QStringLiteral("tourStopCardTitle"));
			if (card->isVisibleTo(&editor) && title != nullptr && title->text().toStdString() == std::ranges::find(draft.Stops, core::tour_stop_id{ aStop }, &core::tour_stop::Id)->Title) {
				return card;
			}
		}
		return nullptr;
	};
	for (const auto width : { 1100, 2560 }) {
		editor.resize(width, 2400);
		settle();
		auto* const row = editor.findChild<QWidget*>(QStringLiteral("tourMovedStop2"));
		grouped({ button(QStringLiteral("tourMovedKeep2")), button(QStringLiteral("tourMovedPick2")), button(QStringLiteral("tourMovedDrop2")) }, *row, "the notice's choices");
		// A stop at rest: Keep and Pick new lines together at its words, and
		// the trash at the row's right end ([[BPR-2690]]), with no stop
		// being written.
		editor.go_to_stop(core::tour_stop_id{ 4 });
		settle();
		auto* const changed = cardOf(2U);
		expect(changed != nullptr, "the changed stop's card shows at rest");
		grouped({ changed->findChild<QPushButton*>(QStringLiteral("tourStopCardKeepHere")), changed->findChild<QPushButton*>(QStringLiteral("tourStopCardPickLines")) }, *changed, "a stop's own actions");
		expect(!changed->findChild<QPushButton*>(QStringLiteral("tourStopCardAccept"))->isVisibleTo(&editor), "a changed stop is kept, given lines or dropped, not accepted as it was");
		expect(changed->findChild<QLabel*>(QStringLiteral("tourStopCardState"))->text() == QStringLiteral("Its code changed in the push: src/renderer.cpp:41-46, the same lines at the new head"), "its card says where it stands: " + changed->findChild<QLabel*>(QStringLiteral("tourStopCardState"))->text().toStdString());
		auto* const fine = cardOf(1U);
		expect(fine != nullptr && fine->findChild<QToolButton*>(QStringLiteral("tourStopCardRemove"))->isVisibleTo(&editor) && !fine->findChild<QPushButton*>(QStringLiteral("tourStopCardKeepHere"))->isVisibleTo(&editor), "a stop that needs nothing has its trash and no decision");
		// The open stop: its own group, the same.
		editor.go_to_stop(core::tour_stop_id{ 2 });
		settle();
		auto* const fields = editor.findChild<QWidget*>(QStringLiteral("tourStopCard"));
		expect(fields != nullptr && editor.stop_view().Mode != core::tour_stop_view_mode::edit, "the open stop is at rest");
		grouped({ button(QStringLiteral("tourStopKeepHere")), button(QStringLiteral("tourStopPickLines")) }, *fields, "the open stop's actions");
		// [[BPR-2679]]. One place for the trash on every stop, whatever else
		// the stop offers, so the trashes of the tour stand in one column.
		// [[BPR-2690]]: that place is the row's right end.
		const auto column = [&](QWidget* const aTrash) { return aTrash->mapTo(&editor, QPoint{ aTrash->width(), 0 }).x(); };
		expect(column(editor.stop_remove_button()) >= fields->mapTo(&editor, QPoint{ fields->width(), 0 }).x() - 40, "the open stop's trash ends its row (" + std::to_string(column(editor.stop_remove_button())) + " of " + std::to_string(fields->mapTo(&editor, QPoint{ fields->width(), 0 }).x()) + ")");
		const auto here = column(editor.stop_remove_button());
		// Looked up again: opening stop 2 replaced the cards.
		for (const auto stop : { 1U, 3U, 4U }) {
			auto* const card = cardOf(stop);
			expect(card != nullptr, "stop " + std::to_string(stop) + "'s card shows at rest");
			const auto there = column(card->findChild<QToolButton*>(QStringLiteral("tourStopCardRemove")));
			expect(std::abs(there - here) <= 2, "every stop's trash is in one column (" + std::to_string(there) + " against " + std::to_string(here) + " at " + std::to_string(editor.width()) + ")");
		}
		if (width == 2560) {
			render("moved-2560");
		}
	}
	editor.resize(1100, 2400);
	settle();

	// [[BPR-2679]]. The trash asks first, at the trash; Keep keeps, Remove
	// removes, and Undo brings the stop back.
	editor.go_to_stop(core::tour_stop_id{ 1 });
	settle();
	expect(shown(QStringLiteral("tourStopRemove")) && editor.stop_view().Mode != core::tour_stop_view_mode::edit, "the open stop's trash shows at rest");
	{
		// [[BPR-2690]]. Alone on its row, the trash keeps the row's right end.
		auto* const card  = editor.findChild<QWidget*>(QStringLiteral("tourStopCard"));
		const auto  right = editor.stop_remove_button()->mapTo(card, QPoint{ editor.stop_remove_button()->width(), 0 }).x();
		expect(right >= card->width() - 40, "alone on its row, the trash keeps its right end (" + std::to_string(right) + " of " + std::to_string(card->width()) + ")");
	}
	expect(editor.stop_remove_button()->toolTip() == QStringLiteral("Remove stop\u2026 (Shift-click removes without asking)") && !editor.stop_remove_button()->property("danger").toBool(), "the trash says a click asks, and is drawn as the other icons are");
	const auto answer = [&](const char* const aName) {
		auto* const question = editor.remove_question();
		expect(question != nullptr && question->isVisible(), "the question is open");
		auto* const action = question->findChild<QAction*>(QString::fromLatin1(aName));
		expect(action != nullptr && action->isEnabled(), std::string{ aName } + " is offered");
		action->trigger();
		question->close();
		settle();
	};
	auto* const fourth = cardOf(4U)->findChild<QToolButton*>(QStringLiteral("tourStopCardRemove"));
	fourth->click();
	settle();
	expect(draft.Stops.size() == 4U && editor.remove_question() != nullptr, "a card's trash asks before it removes");
	{
		const auto* const question = editor.remove_question();
		const auto* const asks     = question->findChild<QAction*>(QStringLiteral("tourStopRemoveAsk"));
		const auto* const detail   = question->findChild<QAction*>(QStringLiteral("tourStopRemoveDetail"));
		const auto* const yes      = question->findChild<QAction*>(QStringLiteral("tourStopRemoveYes"));
		const auto* const keep     = question->findChild<QAction*>(QStringLiteral("tourStopRemoveKeep"));
		expect(asks != nullptr && !asks->isEnabled() && asks->text().startsWith(QStringLiteral("Remove stop 4")) && asks->text().endsWith(QLatin1Char{ '?' }), "the question names the stop: " + (asks != nullptr ? asks->text().toStdString() : std::string{ }));
		expect(detail != nullptr && !detail->isEnabled() && detail->text().contains(QStringLiteral("stay on GitHub")) && detail->text().contains(QStringLiteral("brings the stop back")), "it says what stays and how to take it back");
		expect(yes != nullptr && yes->text() == QStringLiteral("Remove stop 4") && keep != nullptr && keep->text() == QStringLiteral("Keep stop") && question->activeAction() == keep, "Remove and Keep, with Keep under the keyboard");
		// Where the screen has room for it there; a platform moves a menu
		// that would leave the screen. [[BPR-2690]]: the trash ends its
		// row, so the question hangs under it, right edge on its right edge.
		const auto anchor = fourth->mapToGlobal(QPoint{ fourth->width(), fourth->height() });
		const auto placed = QRect{ QPoint{ anchor.x() - question->width(), anchor.y() }, question->size() };
		if (const auto* const screen = QGuiApplication::screenAt(anchor); screen != nullptr && screen->availableGeometry().contains(placed)) {
			const auto under = question->geometry().topRight() - placed.topRight();
			expect(std::abs(under.x()) <= 40 && std::abs(under.y()) <= 40, "the question opens at the trash that was pressed (" + std::to_string(under.x()) + ", " + std::to_string(under.y()) + ")");
		}
	}
	if (!prefix.empty()) {
		// The question is a window of its own: drawn by itself, beside the tab.
		expect(editor.remove_question()->grab().save(QString::fromStdString(prefix + "moved-trash-question.png")), "the question's render is saved");
	}
	answer("tourStopRemoveKeep");
	expect(draft.Stops.size() == 4U && draft.Retired.empty() && editor.remove_question() == nullptr, "Keep leaves the stop in the tour");
	cardOf(4U)->findChild<QToolButton*>(QStringLiteral("tourStopCardRemove"))->click();
	settle();
	answer("tourStopRemoveYes");
	expect(draft.Stops.size() == 3U && draft.Retired.size() == 1U && draft.Retired.front().Id == core::tour_stop_id{ 4 }, "Remove takes exactly its own stop out");
	editor.trigger(qt::tour_editor_action::undo_structure);
	settle();
	expect(draft.Stops.size() == 4U && draft.Retired.empty(), "Undo brings it back");
	// A Shift-click removes at once, on a card and on the open stop.
	shift_click(*cardOf(4U)->findChild<QToolButton*>(QStringLiteral("tourStopCardRemove")));
	settle();
	expect(draft.Stops.size() == 3U && editor.remove_question() == nullptr, "a Shift-click on a card's trash removes its stop with no question");
	editor.trigger(qt::tour_editor_action::undo_structure);
	settle();
	editor.go_to_stop(core::tour_stop_id{ 1 });
	settle();
	editor.stop_remove_button()->click();
	settle();
	expect(draft.Stops.size() == 4U && editor.remove_question() != nullptr, "the open stop's trash asks as well");
	answer("tourStopRemoveKeep");
	shift_click(*editor.stop_remove_button());
	settle();
	expect(draft.Stops.size() == 3U && draft.Retired.front().Id == core::tour_stop_id{ 1 } && editor.remove_question() == nullptr, "and a Shift-click removes the open stop at once");
	editor.trigger(qt::tour_editor_action::undo_structure);
	settle();
	expect(draft.Stops.size() == 4U && draft.Retired.empty(), "Undo brings that back too");
	// Shift held with the keyboard on the trash turns it red and says why.
	{
		editor.go_to_stop(core::tour_stop_id{ 1 });
		settle();
		auto* const trash = editor.stop_remove_button();
		editor.activateWindow();
		trash->setFocus(Qt::TabFocusReason);
		settle();
		if (trash->hasFocus()) {
			auto down = QKeyEvent{ QEvent::KeyPress, Qt::Key_Shift, Qt::ShiftModifier };
			QApplication::sendEvent(trash, &down);
			settle();
			expect(trash->property("danger").toBool() && trash->toolTip() == QStringLiteral("Remove stop now, without asking"), "Shift turns the trash red and says a click will not ask");
			if (!prefix.empty()) {
				render("moved-trash-shift");
			}
			auto up = QKeyEvent{ QEvent::KeyRelease, Qt::Key_Shift, Qt::NoModifier };
			QApplication::sendEvent(trash, &up);
			settle();
			expect(!trash->property("danger").toBool() && trash->toolTip() == QStringLiteral("Remove stop\u2026 (Shift-click removes without asking)"), "and it is drawn as before once Shift is let go");
		} else {
			std::cout << "tour-head-update-view:note the platform gave the trash no keyboard focus; the Shift cue is not judged here\n";
		}
	}

	// Keep on these lines: one press, accepted there, and the stop is gone from the notice.
	button(QStringLiteral("tourMovedKeep2"))->click();
	settle();
	expect(core::tour_stop_accepted(draft, draft.Stops[1]) && core::needs_tour_destination(draft.Stops[1]), "Keep accepts the stop on its lines at the new head, to be published again there");
	expect(!shown(QStringLiteral("tourMovedStop2")) && shown(QStringLiteral("tourMovedStop3")) && editor.head().Why == "Stop 3 needs a decision first.", "the notice and the head keep only what is left: " + editor.head().Why);
	// Pick new lines: the stop opens written and its file is asked for.
	actions.clear();
	auto       picks       = 0;
	const auto before_pick = draft.Stops[2];
	editor.set_line_pick_observer([&] { ++picks; });
	button(QStringLiteral("tourMovedPick3"))->click();
	settle();
	expect(editor.shown().Selected == core::tour_stop_id{ 3 } || editor.selected_stop()->Id == core::tour_stop_id{ 3 }, "Pick new lines opens its stop");
	expect(editor.stop_view().Mode == core::tour_stop_view_mode::edit && std::ranges::count(actions, qt::tour_editor_action::navigate_stop) == 1 && editor.stop_being_written() == core::tour_stop_id{ 3 }, "written, with its file asked for");
	// [[BPR-2679]]. It begins a mode the window is told of and shows over the
	// code; Cancel leaves it with the stop as it was.
	expect(editor.picking_lines() == core::tour_stop_id{ 3 } && picks == 1, "Pick new lines begins picking for its stop, and says so once");
	editor.cancel_line_pick();
	settle();
	expect(!editor.picking_lines() && picks == 2 && editor.stop_view().Mode != core::tour_stop_view_mode::edit && draft.Stops[2] == before_pick, "Cancel ends the mode and leaves the stop as it was");
	// An edit that ends by itself ends the mode too.
	button(QStringLiteral("tourMovedPick3"))->click();
	settle();
	expect(editor.picking_lines() == core::tour_stop_id{ 3 }, "picking again");
	editor.cancel_stop_edit();
	settle();
	expect(!editor.picking_lines(), "the stop is no longer written, so nothing is picked for it");
	// Drop stop asks as a trash does, at its button; Remove removes it, and
	// nothing keeps the update back.
	button(QStringLiteral("tourMovedDrop3"))->click();
	settle();
	expect(draft.Stops.size() == 4U && editor.remove_question() != nullptr, "Drop stop asks first");
	answer("tourStopRemoveYes");
	expect(draft.Stops.size() == 3U && draft.Retired.size() == 1U && !shown(QStringLiteral("tourMovedNotice")), "Drop stop removes it and the notice goes");
	expect(editor.head().State == core::tour_head_state::published_changed && !editor.head().PublishDisabled && editor.head().Why.empty() && update->isEnabled() && update->isDefault(), "the head offers the update, on its default button");

	// [[BPR-2679]]. Fix with the agent: it leads the notice, its answer waits
	// there as a proposal for each stop, and Accept is the author's own.
	draft = pushed();
	history.clear();
	show();
	editor.show_stops();
	settle();
	{
		auto       started  = 0;
		auto       proposal = std::optional<core::tour_fix_proposal>{ };
		auto       decided  = std::vector<std::pair<std::vector<core::tour_stop_id>, core::tour_fix_decision>>{ };
		const auto hand     = [&](const bool aRunning, const QString& aEnded = { }) { editor.present_tour_fix({ .Agent = QStringLiteral("Fixture agent"), .Running = aRunning, .Proposal = proposal, .Ended = aEnded }); };
		editor.set_tour_fix_dispatch(
			[&] { ++started; },
			[&](const std::vector<core::tour_stop_id>& aStops, const core::tour_fix_decision aDecision) {
				decided.emplace_back(aStops, aDecision);
				// As the host does: the proposal learns of it, and is let go
				// once nothing of it waits.
				for (const auto stop : aStops) {
					static_cast<void>(core::decide_tour_fix(*proposal, stop, aDecision));
				}
				if (!core::waiting(*proposal)) {
					proposal.reset();
				}
				hand(false);
			});
		hand(false);
		settle();
		auto* const fix  = button(QStringLiteral("tourMovedFix"));
		auto* const all  = button(QStringLiteral("tourMovedFixAll"));
		auto* const stop = button(QStringLiteral("tourMovedFixStop"));
		expect(fix != nullptr && fix->isVisibleTo(&editor) && fix->isEnabled() && fix->text() == QStringLiteral("Fix 2 stops with Fixture agent") && fix->isDefault(), "Fix with the agent is offered, counts its stops, names the agent and is the notice's default: " + (fix != nullptr ? fix->text().toStdString() : std::string{ }));
		expect(fix->toolTip().contains(QStringLiteral("Nothing in the tour changes")) && !all->isVisibleTo(&editor) && !stop->isVisibleTo(&editor) && !shown(QStringLiteral("tourMovedFixStatus")), "it says what it does; nothing else of it shows yet");
		{
			auto* const row   = editor.findChild<QWidget*>(QStringLiteral("tourMovedNotice"));
			const auto  first = fix->mapTo(row, QPoint{ 0, 0 }).x();
			expect(first <= 40, "it leads the notice's actions (" + std::to_string(first) + ")");
		}
		render("moved-fix-offered");
		// Without the agent set up, it is there and says what it needs.
		editor.set_agent_readiness(qt::agent_setup_readiness::unfinished);
		settle();
		expect(fix->isVisibleTo(&editor) && !fix->isEnabled(), "without an agent it cannot be pressed");
		editor.set_agent_readiness(qt::agent_setup_readiness::ready);
		settle();
		fix->click();
		settle();
		expect(started == 1, "a press asks the window for the fix, once");
		hand(true);
		settle();
		expect(!fix->isVisibleTo(&editor) && stop->isVisibleTo(&editor) && words(QStringLiteral("tourMovedFixStatus")).find("Fixture agent is finding these stops' code at the new head") != std::string::npos, "while it runs: Stop, and what the agent is doing: " + words(QStringLiteral("tourMovedFixStatus")));
		expect(shown(QStringLiteral("tourMovedStop2")) && button(QStringLiteral("tourMovedKeep2"))->isVisibleTo(&editor), "the author's own choices stay while it runs");
		// A turn that ends with no proposal says so, and the fix is offered again.
		hand(false, QStringLiteral("Stopped. Nothing in the tour changed."));
		settle();
		expect(fix->isVisibleTo(&editor) && words(QStringLiteral("tourMovedFixStatus")) == "Stopped. Nothing in the tour changed.", "a stopped turn says so: " + words(QStringLiteral("tourMovedFixStatus")));

		// The proposal: stop 2 on new lines with new words, stop 3 placed
		// with its words kept.
		const auto anchors = std::vector{ core::tour_anchor_file{ .Path = "src/renderer.cpp", .OnHead = true, .HeadLines = 400U } };
		const auto moves   = std::vector<core::proposed_stop_move>{
			{ .Stop = 2U, .Path = "src/renderer.cpp", .FirstLine = 43U, .LastLine = 48U, .Explanation = "The fixture's new words for the changed code." },
			{ .Stop = 3U, .Path = "src/renderer.cpp", .FirstLine = 70U, .LastLine = 72U, .Explanation = "" },
		};
		proposal = core::propose_tour_fix(draft, draft, moves, anchors);
		expect(proposal->Stops.size() == 2U && proposal->Unplaced.empty(), "the fixture proposal places both stops");
		hand(false);
		settle();
		expect(!fix->isVisibleTo(&editor) && all->isVisibleTo(&editor) && all->text() == QStringLiteral("Accept all 2") && all->isDefault(), "its proposal waits: Accept all, the notice's default");
		expect(words(QStringLiteral("tourMovedFixStatus")) == "The agent proposes new places for stops 2 and 3. Nothing changes until you accept.", "the notice says what is proposed: " + words(QStringLiteral("tourMovedFixStatus")));
		expect(words(QStringLiteral("tourMovedPlace2")) == "src/renderer.cpp:41-46 \xE2\x86\x92 src/renderer.cpp:43-48" && words(QStringLiteral("tourMovedPlace3")) == "src/renderer.cpp:61-66 \xE2\x86\x92 src/renderer.cpp:70-72", "each row says the old place and the proposed one: " + words(QStringLiteral("tourMovedPlace2")) + " / " + words(QStringLiteral("tourMovedPlace3")));
		expect(words(QStringLiteral("tourMovedFixText2")) == "The agent rewrote its explanation." && words(QStringLiteral("tourMovedFixBefore2")) == draft.Stops[1].Body && words(QStringLiteral("tourMovedFixAfter2")) == "The fixture's new words for the changed code.", "a rewritten explanation shows before and after");
		expect(words(QStringLiteral("tourMovedFixText3")) == "Its explanation is kept as it is." && !shown(QStringLiteral("tourMovedFixBefore3")) && !shown(QStringLiteral("tourMovedFixAfter3")), "a kept explanation says so and is not shown twice");
		expect(button(QStringLiteral("tourMovedFixAccept2"))->isVisibleTo(&editor) && button(QStringLiteral("tourMovedFixDiscard2"))->isVisibleTo(&editor) && button(QStringLiteral("tourMovedFixAccept3"))->isVisibleTo(&editor), "each proposed stop has its own Accept and Discard");
		expect(button(QStringLiteral("tourMovedKeep2")) == nullptr && button(QStringLiteral("tourMovedPick3")) == nullptr, "a proposed stop's row holds the proposal, not the choices it answers");
		expect(button(QStringLiteral("tourMovedFixAccept2"))->toolTip().contains(QStringLiteral("links it with its earlier comment")), "accepting a published stop says what publishing does with it");
		for (const auto width : { 1100, 2560 }) {
			editor.resize(width, 2400);
			settle();
			grouped({ button(QStringLiteral("tourMovedFixAccept2")), button(QStringLiteral("tourMovedFixDiscard2")) }, *editor.findChild<QWidget*>(QStringLiteral("tourMovedStop2")), "a proposal's Accept and Discard");
			render(width == 1100 ? "moved-fix-proposal-1100" : "moved-fix-proposal-2560");
		}
		editor.resize(1100, 2400);
		settle();

		// Accept one: that stop stands where the agent put it, accepted, as
		// one edit; the other still waits, now the default.
		const auto before = draft;
		button(QStringLiteral("tourMovedFixAccept2"))->click();
		settle();
		expect(decided.size() == 1U && decided[0].first == std::vector{ core::tour_stop_id{ 2 } } && decided[0].second == core::tour_fix_decision::accepted, "the window is told which stop was accepted");
		expect(draft.Revision == before.Revision + 1U && draft.Stops[1].Body == "The fixture's new words for the changed code." && core::publication_source(draft.Stops[1])->FirstLine == 42U && core::publication_source(draft.Stops[1])->LastLine == 47U && core::publication_source(draft.Stops[1])->Commit == after, "the stop stands on the proposed lines with the proposed words");
		expect(core::tour_stop_accepted(draft, draft.Stops[1]) && draft.Stops[1].Remote.has_value() && draft.Stops[2] == before.Stops[2], "accepted there, still bound to its comment, and no other stop changed");
		expect(!shown(QStringLiteral("tourMovedStop2")) && shown(QStringLiteral("tourMovedStop3")) && !all->isVisibleTo(&editor) && button(QStringLiteral("tourMovedFixAccept3"))->isDefault() && editor.head().Why == "Stop 3 needs a decision first.", "the notice keeps the stop that still waits: " + editor.head().Why);
		// Discard: the stop is the author's to decide again.
		button(QStringLiteral("tourMovedFixDiscard3"))->click();
		settle();
		expect(decided.size() == 2U && decided[1].second == core::tour_fix_decision::discarded && draft.Stops[2] == before.Stops[2] && !proposal, "Discard changes nothing in the tour");
		expect(button(QStringLiteral("tourMovedPick3")) != nullptr && button(QStringLiteral("tourMovedPick3"))->isVisibleTo(&editor) && button(QStringLiteral("tourMovedFixAccept3")) == nullptr && fix->isVisibleTo(&editor) && fix->text() == QStringLiteral("Fix stop 3 with Fixture agent"), "its own choices are back, and the fix is offered for what is left: " + fix->text().toStdString());
		editor.trigger(qt::tour_editor_action::undo_structure);
		settle();
		expect(draft.Stops[1].Body == before.Stops[1].Body && shown(QStringLiteral("tourMovedStop2")), "Undo takes the accepted stop back");

		// Accept all: both stops, one edit, and nothing keeps the update back.
		draft = pushed();
		history.clear();
		decided.clear();
		show();
		proposal = core::propose_tour_fix(draft, draft, moves, anchors);
		hand(false);
		settle();
		button(QStringLiteral("tourMovedFixAll"))->click();
		settle();
		expect(history.size() == 1U && decided.size() == 1U && decided[0].first.size() == 2U && core::tour_stop_accepted(draft, draft.Stops[1]) && core::tour_stop_accepted(draft, draft.Stops[2]), "Accept all accepts both stops as one edit");
		expect(!shown(QStringLiteral("tourMovedNotice")) && !editor.head().PublishDisabled && editor.head().Why.empty(), "nothing is left to decide and the update can be published: " + editor.head().Why);
		editor.trigger(qt::tour_editor_action::undo_structure);
		settle();
		expect(shown(QStringLiteral("tourMovedStop2")) && shown(QStringLiteral("tourMovedStop3")), "one Undo takes both back");

		// A stop the agent could not place says so and keeps its choices.
		draft = pushed();
		history.clear();
		show();
		proposal = core::propose_tour_fix(draft, draft, std::span{ moves }.first(1U), anchors);
		hand(false);
		settle();
		expect(words(QStringLiteral("tourMovedUnplaced3")) == "The agent found no place for it. Pick new lines or drop it." && button(QStringLiteral("tourMovedPick3"))->isVisibleTo(&editor) && button(QStringLiteral("tourMovedDrop3"))->isVisibleTo(&editor), "an unplaced stop says why and what to do: " + words(QStringLiteral("tourMovedUnplaced3")));
		expect(!all->isVisibleTo(&editor) && button(QStringLiteral("tourMovedFixAccept2"))->isDefault() && words(QStringLiteral("tourMovedFixStatus")) == "The agent proposes a new place for stop 2. Nothing changes until you accept. It could not place stop 3: pick new lines or drop it.", "one proposal has no Accept all: " + words(QStringLiteral("tourMovedFixStatus")));
		render("moved-fix-unplaced");
		proposal.reset();
		editor.present_tour_fix({ });
		editor.set_tour_fix_dispatch({ }, { });
		settle();
	}

	// The publication section: what blocks, and the way to it.
	draft = pushed();
	show();
	editor.show_publication(true);
	editor.present_publication({ .Status = core::decide_tour_publish_blockers(draft).Summary });
	settle();
	auto* const jump = button(QStringLiteral("tourPublicationJump"));
	expect(jump != nullptr && jump->isVisibleTo(&editor) && jump->text() == QStringLiteral("Go to stop 2") && words(QStringLiteral("tourPublicationStatus")) == "Stops 2 and 3 need a decision first.", "the section names the stops and offers the way to the first");
	expect(button(QStringLiteral("tourPublish"))->text() == QStringLiteral("Publish update") && !button(QStringLiteral("tourPublish"))->isEnabled() && button(QStringLiteral("tourPublish"))->toolTip() == QStringLiteral("Stops 2 and 3 need a decision first."), "Publish update is off and says why");
	for (const auto* const name : { "tourResume", "tourReconcile", "tourStop" }) {
		expect(!shown(QString::fromLatin1(name)), std::string{ name } + " is offered only when it can be used");
	}
	render("moved-publication");
	jump->click();
	settle();
	expect(editor.selected_stop() != nullptr && editor.selected_stop()->Id == core::tour_stop_id{ 2 }, "Go to stop 2 opens it");
	// [[BPR-2676]], [[BPR-2680]]. A pending review on GitHub: what to do
	// about it, in the core's words, with both ways out offered here and the
	// way to it on GitHub kept.
	const auto holds    = core::leftover_review{ .Comments = 3U, .Summary = false, .Excerpts = { "nit: this name hides what it counts", "Why is the limit 8 here?", "Could this reuse the parser's buffer?" } };
	const auto leftover = [&holds](const std::optional<core::leftover_review_attempt> aAttempt = std::nullopt) { return application::tour_leftover_banner(core::decide_leftover_review(holds, aAttempt), core::plan_leftover_discard_question(holds)); };
	editor.present_publication({ .Status = "x", .Phase = application::tour_publication_phase::attention, .Banner = leftover() });
	settle();
	render("leftover-review");
	actions.clear();
	expect(words(QStringLiteral("tourPublicationBannerTitle")) == "Submit or discard your unsent review to publish this tour" && words(QStringLiteral("tourPublicationBannerChoices")).starts_with("Submit posts its 3 comments for everyone to see") && shown(QStringLiteral("tourPublicationBannerChoices")), "the banner leads with what to do and says what each choice does");
	auto* const submit  = button(QStringLiteral("tourBannerSubmitPending"));
	auto* const discard = button(QStringLiteral("tourBannerDiscardPending"));
	auto* const open    = button(QStringLiteral("tourBannerOpenPending"));
	expect(submit != nullptr && submit->isVisibleTo(&editor) && submit->text() == QStringLiteral("Submit review and publish") && dynamic_cast<qt::quiet_push_button*>(submit) == nullptr, "Submit, which loses nothing, is the banner's main action");
	expect(discard != nullptr && discard->isVisibleTo(&editor) && discard->text() == QStringLiteral("Discard review and publish\u2026") && dynamic_cast<qt::quiet_push_button*>(discard) != nullptr, "Discard is offered beside it, quieter, and says it asks first");
	expect(open != nullptr && open->isVisibleTo(&editor) && open->text() == QStringLiteral("Open my review on GitHub"), "the banner still offers the review on GitHub");
	open->click();
	settle();
	expect(actions == std::vector{ qt::tour_editor_action::open_pending_review }, "and asks the host to open it");
	// Discard asks first: what is lost, in the application's own destructive
	// question, with Cancel under the keyboard.
	actions.clear();
	discard->click();
	settle();
	auto* asked = editor.discard_pending_question();
	expect(asked != nullptr && asked->isVisible() && actions.empty(), "Discard opens a question and does nothing yet");
	expect(asked->question() == QStringLiteral("Discard your unsent review and its 3 comments?") && asked->confirm_button()->text() == QStringLiteral("Discard review and publish") && asked->confirm_button()->role() == qt::question_button_role::destructive, "the question counts what is deleted, and its red button says what follows");
	expect(asked->detail().contains(QStringLiteral("\u201cnit: this name hides what it counts\u201d")) && asked->detail().contains(QStringLiteral("\u201cWhy is the limit 8 here?\u201d")) && asked->detail().endsWith(QStringLiteral("This cannot be undone.")), "it quotes what is lost and says it cannot be undone: " + asked->detail().toStdString());
	expect(asked->cancel_button()->hasFocus() || asked->cancel_button()->isDefault(), "Cancel is the default");
	if (!prefix.empty()) {
		expect(asked->grab().save(QString::fromStdString(prefix + "leftover-discard-question.png")), "question render saved");
	}
	asked->cancel_button()->click();
	settle();
	expect(actions.empty(), "Cancel discards nothing");
	discard->click();
	settle();
	asked = editor.discard_pending_question();
	expect(asked != nullptr && asked->isVisible(), "asked again");
	// The review changed under the question: it is no longer the one asked about.
	auto fewer     = holds;
	fewer.Comments = 2U;
	fewer.Excerpts.pop_back();
	editor.present_publication({ .Status = "x", .Phase = application::tour_publication_phase::attention, .Banner = application::tour_leftover_banner(core::decide_leftover_review(fewer), core::plan_leftover_discard_question(fewer)) });
	settle();
	expect((editor.discard_pending_question() == nullptr || !editor.discard_pending_question()->isVisible()) && actions.empty(), "a question about a review that changed closes without deleting");
	editor.present_publication({ .Status = "x", .Phase = application::tour_publication_phase::attention, .Banner = leftover() });
	settle();
	button(QStringLiteral("tourBannerDiscardPending"))->click();
	settle();
	editor.discard_pending_question()->confirm_button()->click();
	settle();
	expect(actions == std::vector{ qt::tour_editor_action::discard_pending_review }, "the red button asks the host to discard it");
	actions.clear();
	button(QStringLiteral("tourBannerSubmitPending"))->click();
	settle();
	expect(actions == std::vector{ qt::tour_editor_action::submit_pending_review } && (editor.discard_pending_question() == nullptr || !editor.discard_pending_question()->isVisible()), "Submit asks the host at once, with no question");
	// While the host carries it out: the waiting panel, in the core's words.
	const auto working = core::leftover_review_working(core::leftover_review_choice::discard);
	editor.present_publication({ .Status = working.Status, .Phase = application::tour_publication_phase::clearing, .Working = working.Title, .Stop = true });
	settle();
	expect(shown(QStringLiteral("tourPublicationWorking")) && words(QStringLiteral("tourPublicationWorkingTitle")) == "Discarding your unsent review\xE2\x80\xA6" && !shown(QStringLiteral("tourPublicationBannerTitle")) && shown(QStringLiteral("tourStop")) && button(QStringLiteral("tourPublish"))->text() != QStringLiteral("Publishing\u2026"), "while it is discarded the panel waits and says so, with Stop");
	render("leftover-discarding");
	// What the last attempt did leads the banner.
	editor.present_publication({ .Status = "x", .Phase = application::tour_publication_phase::attention, .Banner = leftover(core::leftover_review_attempt{ core::leftover_review_choice::submit, core::leftover_review_outcome::refused }) });
	settle();
	expect(words(QStringLiteral("tourPublicationBannerWhy")).starts_with("GitHub refused to submit your review. It is still unsent."), "a refusal is said first: " + words(QStringLiteral("tourPublicationBannerWhy")));
	render("leftover-refused");

	// A tour not published yet: its unchanged stops follow the pull request
	// with one press, undone as one edit, and only the others are listed.
	draft = pushed();
	draft.Remote.reset();
	draft.IndexBaseline.reset();
	for (auto& stop : draft.Stops) {
		stop.Remote.reset();
		stop.Baseline.reset();
	}
	expect(core::validate(draft) == core::tour_refusal::none, "the unpublished fixture tour is valid");
	history.clear();
	editor.show_publication(false);
	editor.present_publication({ });
	show();
	editor.show_stops();
	settle();
	auto* const follow = button(QStringLiteral("tourMovedFollow"));
	expect(words(QStringLiteral("tourMovedTitle")) == "The pull request moved since this tour was written" && follow != nullptr && follow->isVisibleTo(&editor) && follow->text() == QStringLiteral("Update tour to the new head") && follow->isDefault(), "a tour not published yet offers one press: " + words(QStringLiteral("tourMovedTitle")));
	expect(words(QStringLiteral("tourMovedDetail")).find("move with one press") != std::string::npos && !shown(QStringLiteral("tourMovedStop1")) && shown(QStringLiteral("tourMovedStop2")) && shown(QStringLiteral("tourMovedStop3")), "and says what the press does, listing only the stops to decide: " + words(QStringLiteral("tourMovedDetail")));
	render("moved-draft");
	follow->click();
	settle();
	expect(draft.Stops[0].Original->Commit == after && draft.Stops[0].Original->First.Line == 22U && draft.Stops[3].Original->Commit == after && core::tour_stop_accepted(draft, draft.Stops[0]) && core::tour_stop_accepted(draft, draft.Stops[3]), "the press puts the unchanged stops on their lines at the new head, accepted as they were");
	expect(!follow->isVisibleTo(&editor) && shown(QStringLiteral("tourMovedStop2")) && shown(QStringLiteral("tourMovedStop3")) && history.size() == 1U, "one edit, and the stops to decide stay listed");
	editor.trigger(qt::tour_editor_action::undo_structure);
	settle();
	expect(draft.Stops[0].Original->Commit != after && follow->isVisibleTo(&editor), "Undo takes the press back");

	// A push that arrives while the author is down the tour: the notice is
	// brought into view once, and the author's own scrolling is left alone
	// after it.
	draft = published();
	history.clear();
	editor.resize(1100, 420);
	show();
	editor.show_stops();
	settle();
	auto* const scroll = editor.findChild<QScrollArea*>(QStringLiteral("workbenchTourScroll"));
	auto* const bar    = scroll != nullptr ? scroll->verticalScrollBar() : nullptr;
	const auto  paced  = [&] {
		for (int round = 0; round < 5; ++round) {
			settle();
		}
	};
	expect(bar != nullptr && !shown(QStringLiteral("tourMovedNotice")) && bar->maximum() > 0, "before the push there is no notice, and the tour is longer than its tab");
	bar->triggerAction(QAbstractSlider::SliderToMaximum);
	paced();
	expect(bar->value() > 0, "the author reads the tour's end");
	draft = pushed();
	show();
	paced();
	auto* const notice = editor.findChild<QWidget*>(QStringLiteral("tourMovedNotice"));
	expect(shown(QStringLiteral("tourMovedNotice")) && !notice->visibleRegion().isEmpty() && notice->mapTo(scroll->viewport(), QPoint{ 0, 0 }).y() >= 0, "the push's notice is brought into view from its top");
	bar->triggerAction(QAbstractSlider::SliderToMaximum);
	paced();
	show();
	paced();
	expect(bar->value() == bar->maximum(), "and it does not take the view again");

	std::cout << "tour-head-update-view:pass\n";
	return EXIT_SUCCESS;
}
