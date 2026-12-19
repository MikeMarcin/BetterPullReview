// [[BPR-1936]], owner 2026-11-08, on the author's Tour tab: the stop card
// collapses by its number or its header's empty space without moving the
// tour; it edits as the overview's
// description does (the title wrapped and whole, no mode label, Cancel and
// Save at the foot); the written stop's tools share the foot's row; Accept
// (RFC-BPR-0106, once Ready, next) is never a permanently disabled primary button; no file chip sits on the
// rail and the open card has no empty band at its top; and every stop can be
// removed, from its menu and from its card's trash. Pass a path prefix to save
// renders.
#include "../support/review_tour_fixture.hpp"
#include "../support/window_system_keys.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/tour_agent_panel.hpp"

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
#include <QScrollArea>
#include <QScrollBar>
#include <QTextDocument>
#include <QToolButton>
#include <QVBoxLayout>

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

namespace {
	using namespace bpr;

	void expect(const bool aPass, const std::string& aMessage)
	{
		if (!aPass) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}
	void wait(const int aMilliseconds)
	{
		auto timer = QElapsedTimer{ };
		timer.start();
		while (timer.elapsed() < aMilliseconds) {
			QApplication::processEvents(QEventLoop::AllEvents, 20);
		}
	}
	void settle()
	{
		for (int round = 0; round < 8; ++round) {
			QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
			QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
			QApplication::processEvents();
		}
		wait(120);
		QApplication::processEvents();
	}
	void click(QWidget* aWidget, const QPoint& aAt)
	{
		auto press   = QMouseEvent{ QEvent::MouseButtonPress, QPointF{ aAt }, aWidget->mapToGlobal(QPointF{ aAt }), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier };
		auto release = QMouseEvent{ QEvent::MouseButtonRelease, QPointF{ aAt }, aWidget->mapToGlobal(QPointF{ aAt }), Qt::LeftButton, Qt::NoButton, Qt::NoModifier };
		QApplication::sendEvent(aWidget, &press);
		QApplication::sendEvent(aWidget, &release);
		settle();
	}
	void press(QWidget* aTarget, const Qt::Key aKey)
	{
		auto down = QKeyEvent{ QEvent::KeyPress, aKey, Qt::NoModifier };
		QApplication::sendEvent(aTarget, &down);
		settle();
	}
	[[nodiscard]] auto stop(const std::uint64_t aId, std::string aTitle, std::string aBody, std::string aPath) -> core::tour_stop
	{
		auto value                 = tests::review_tour_fixture().Stops.front();
		value.Id                   = core::tour_stop_id{ aId };
		value.Title                = std::move(aTitle);
		value.Body                 = std::move(aBody);
		value.Preparation          = core::tour_preparation::editing;
		value.Related              = { };
		value.Original->Path       = std::move(aPath);
		value.Original->First.Line = static_cast<std::uint32_t>(aId * 10U);
		value.Original->Last.Line  = static_cast<std::uint32_t>(aId * 10U + 2U);
		return value;
	}
	[[nodiscard]] auto card_of(qt::review_tour_editor& aEditor) -> QWidget*
	{
		auto* const outline = aEditor.outline();
		return outline->currentItem() != nullptr ? outline->itemWidget(outline->currentItem()) : nullptr;
	}
}

auto main(int argc, char** argv) -> int
{
	QApplication application{ argc, argv };
	const auto   prefix = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QString{ };

	const auto longTitle = std::string{ "Why the snapshot is taken before the reader lock is released, and what a concurrent delete can still observe afterwards" };
	auto       draft     = tests::review_tour_fixture();
	draft.Stops          = { stop(1, "Where the cache is filled", "The parser fills the cache once.", "src/cache.cpp"),
							 stop(2, longTitle, "A reset empties the cache so the next read parses again.", "src/renderer.cpp"),
							 stop(3, "Where it is read", "Readers borrow the cached copy.", "src/main.cpp"),
							 stop(4, "Where it is reset", "Reset clears the cache.", "src/main.cpp") };
	draft.LastStopId     = 4;
	auto selection       = std::uint64_t{ 1 };
	auto selected        = core::tour_stop_id{ 2 };
	auto refusal         = core::tour_refusal::none;

	auto        scroll = QScrollArea{ };
	auto* const holder = new QWidget{ };
	auto* const column = new QVBoxLayout{ holder };
	auto* const top    = new QWidget{ holder };
	top->setFixedHeight(500);
	column->addWidget(top);
	auto* const editor = new qt::review_tour_editor{ holder };
	column->addWidget(editor);
	// Room below, as a long drawer has, so a shorter tour need not scroll back.
	auto* const below = new QWidget{ holder };
	below->setFixedHeight(1200);
	column->addWidget(below);
	scroll.setWidget(holder);
	scroll.setWidgetResizable(true);
	scroll.resize(440, 900);
	const auto show = [&] { editor->present({ .Draft = std::make_shared<const core::review_tour>(draft), .Refusal = refusal, .Selected = selected, .SelectionRevision = selection, .SavedRevision = draft.Revision }); };
	editor->set_dispatch(
		[&](const core::tour_command aCommand) {
			auto outcome = core::apply(draft, aCommand);
			refusal      = outcome.Refusal;
			if (outcome.Refusal == core::tour_refusal::none) {
				draft = std::move(outcome.Accepted);
				if (outcome.Selected.value() != 0U && outcome.Selected != selected) {
					selected = outcome.Selected;
					++selection;
				}
			}
			show();
		},
		[](qt::tour_editor_action) { });
	scroll.show();
	show();
	editor->show_stops();
	settle();
	auto* const outline = editor->outline();
	auto* const bar     = scroll.verticalScrollBar();

	// [[BPR-2278]] (owner, 2026-11-19: "stops are still started off shifted
	// to the right like they were when there was a parent section, they can
	// start on the left of the drawer now"). The route, its rail, cards and
	// Add stop, starts at the drawer's left content edge, where Draft Tour
	// starts.
	{
		auto* const draftTour = editor->findChild<QWidget*>(QStringLiteral("tourDraftTour"));
		auto* const addStop   = editor->findChild<QWidget*>(QStringLiteral("tourAddStop"));
		auto* const panel     = editor->tour_agent();
		expect(draftTour != nullptr && addStop != nullptr && addStop->isVisible() && panel != nullptr && panel->layout() != nullptr, "the route offers Add stop under the tour's agent row");
		// RFC-BPR-0133. In the tour's tab Draft Tour is in the head card, and
		// the stops' cards start at the card's own left edge: the document's
		// one column.
		const auto edge   = editor->head_card()->mapTo(editor, QPoint{ 0, 0 }).x();
		const auto route  = outline->viewport()->mapTo(editor, QPoint{ 0, 0 }).x() + outline->visualItemRect(outline->item(0)).left();
		const auto adding = addStop->mapTo(editor, QPoint{ 0, 0 }).x();
		std::cout << "BPR-2278 left edges: the head card " << edge << ", route " << route << ", Add stop " << adding << '\n';
		expect(editor->head_card()->isVisible() && editor->head_card()->isAncestorOf(draftTour), "Draft Tour is in the tour's tab's head card");
		expect(route == edge, "the stops' rail starts at the document's left edge, where the head card starts (" + std::to_string(route) + " vs " + std::to_string(edge) + ")");
		auto* const opened = card_of(*editor);
		expect(opened != nullptr && opened->mapTo(editor, QPoint{ 0, 0 }).x() == edge, "and the open stop's card");
		expect(adding == edge, "Add stop starts there too (" + std::to_string(adding) + " vs " + std::to_string(edge) + ")");
	}

	// AC6. The open card starts at its row's top: its title at the ring's
	// height, no band above it.
	auto* card = card_of(*editor);
	expect(card != nullptr && card->isVisible(), "stop 2 opens in place on the route");
	auto* const readTitle = editor->findChild<QLabel*>(QStringLiteral("tourStopReadTitle"));
	const auto  titleTop  = readTitle->mapTo(card, QPoint{ 0, 0 }).y();
	expect(titleTop <= 14, "the open card has no empty space above its title (title at " + std::to_string(titleTop) + ")");
	expect(card->geometry().top() == outline->visualItemRect(outline->currentItem()).top(), "the card sits at its row's top");
	// AC1. No file chip between stops: rows in a new file are as tall as rows in the same file.
	expect(outline->sizeHintForRow(2) == outline->sizeHintForRow(3), "a stop entering a new file has no divider band (" + std::to_string(outline->sizeHintForRow(2)) + " vs " + std::to_string(outline->sizeHintForRow(3)) + ")");
	if (!prefix.isEmpty()) {
		expect(scroll.grab().save(prefix + QStringLiteral("card-read.png")), "render saved");
	}

	// AC3, as RFC-BPR-0106 ([[BPR-2014]]) amends it: Accept shows only while
	// the stop is yellow, and never as a permanently disabled button.
	auto* const complete = editor->accept_button();
	expect(complete->isVisible() && complete->isEnabled() && complete->isDefault(), "a stop not accepted yet offers Accept");
	{
		auto unconfirmed = draft;
		unconfirmed.Stops[1].Original.reset();
		unconfirmed.Stops[1].Mapping     = core::tour_mapping::unavailable;
		unconfirmed.Stops[1].Destination = core::tour_code_destination{ .Commit = draft.Head, .Path = "src/renderer.cpp", .Side = core::diff_side::right, .FirstLine = 3U, .LastLine = 5U };
		std::swap(draft, unconfirmed);
		show();
		settle();
		auto* const source = editor->findChild<QLabel*>(QStringLiteral("tourStopSource"));
		expect(complete->isVisible() && complete->isEnabled() && editor->findChild<QPushButton*>(QStringLiteral("tourReturn")) == nullptr, "an agent's stop offers Accept, which confirms the lines it shows; no Show in code");
		expect(!source->text().contains(QStringLiteral("Lines not confirmed")) && source->text().contains(QStringLiteral("<a ")), "the location is the link to its lines: " + source->text().toStdString());
		std::swap(draft, unconfirmed);
		show();
		settle();
	}

	// AC4. The stop's tools (Enhance, and More with Pick new lines) only
	// while the stop is written ([[BPR-2687]]); no Use selected lines in any
	// form.
	auto* const tools = editor->findChild<QToolButton*>(QStringLiteral("tourStopMore"));
	expect(tools != nullptr && !tools->isVisible(), "More is not offered on a read stop");
	expect(editor->findChild<QPushButton*>(QStringLiteral("tourUseSelectedLines")) == nullptr && editor->findChild<QAction*>(QStringLiteral("tourRetarget")) == nullptr, "no Use selected lines link or key");

	// AC5. Editing: the pencil goes, the title stays wrapped and whole, no mode
	// label, Cancel and Save at the foot.
	editor->begin_stop_edit();
	settle();
	auto* const title  = editor->stop_title();
	auto* const save   = editor->findChild<QPushButton*>(QStringLiteral("tourStopSave"));
	auto* const cancel = editor->findChild<QPushButton*>(QStringLiteral("tourStopCancel"));
	expect(editor->stop_view().Mode == core::tour_stop_view_mode::edit && !editor->findChild<QToolButton*>(QStringLiteral("tourStopEdit"))->isVisible(), "editing hides the pencil");
	expect(title->isVisible() && title->toPlainText() == QString::fromStdString(longTitle), "the title editor holds the whole title");
	expect(title->lineWrapMode() == QPlainTextEdit::WidgetWidth && title->height() >= 2 * title->fontMetrics().lineSpacing(), "the long title wraps onto more lines while written (" + std::to_string(title->height()) + "px)");
	expect(title->document()->size().height() >= 2.0, "its lines are all shown");
	expect(editor->findChild<QLabel*>(QStringLiteral("tourStopState")) == nullptr && editor->findChild<QPushButton*>(QStringLiteral("tourStopDone")) == nullptr, "no Editing label and no Done beside the title");
	const auto titleBox    = QRect{ title->mapTo(card, QPoint{ 0, 0 }), title->size() };
	const auto fieldsWidth = editor->findChild<QWidget*>(QStringLiteral("tourStopFields"))->width();
	expect(titleBox.width() * 10 >= fieldsWidth * 7, "the title keeps most of the row (" + std::to_string(titleBox.width()) + " of " + std::to_string(fieldsWidth) + ")");
	for (auto* const control : card->findChildren<QAbstractButton*>()) {
		if (control->isVisible() && control->objectName() != QStringLiteral("tourStopCollapse")) {
			const auto box = QRect{ control->mapTo(card, QPoint{ 0, 0 }), control->size() };
			expect(!box.intersects(titleBox), "nothing covers the title being written: " + control->objectName().toStdString());
		}
	}
	expect(save->isVisible() && cancel->isVisible() && save->isDefault() && cancel->x() < save->x() && save->mapTo(card, QPoint{ }).y() > editor->stop_body()->mapTo(card, QPoint{ }).y(), "Cancel and Save at the card's foot, Save the default");
	expect(tools->isVisible() && tools->mapTo(card, QPoint{ }).x() > save->mapTo(card, QPoint{ }).x() && std::abs(tools->mapTo(card, QPoint{ 0, tools->height() / 2 }).y() - save->mapTo(card, QPoint{ 0, save->height() / 2 }).y()) <= 2,
		   "written, More ends Save's row");
	expect(!complete->isVisible(), "and no Accept while written");
	if (!prefix.isEmpty()) {
		expect(scroll.grab().save(prefix + QStringLiteral("card-edit.png")), "render saved");
	}
	save->click();
	settle();
	expect(editor->stop_view().Mode == core::tour_stop_view_mode::read, "Save reads the stop again");

	// AC2. The number collapses and expands the card, by mouse and key, and the
	// tour stays where it was. RFC-BPR-0133: on the drawer's route, where the
	// tour is followed; a card of the tour's tab does not collapse.
	expect(editor->stop_collapse_button() == nullptr || !editor->stop_collapse_button()->isVisible(), "in the tour's tab a card has no collapse control");
	editor->set_mode(qt::tour_editor_mode::route);
	settle();
	bar->setValue(std::min(bar->maximum(), 420));
	settle();
	const auto before = bar->value();
	static_cast<void>(card_of(*editor));
	auto* ring = editor->stop_collapse_button();
	expect(ring != nullptr && ring->isVisible() && !ring->accessibleName().isEmpty(), "the card's number is a named button");
	click(ring, ring->rect().center());
	expect(editor->stop_collapsed() && card_of(*editor) == nullptr && editor->selected_stop()->Id == core::tour_stop_id{ 2 }, "a click on the number collapses the card; the stop stays current");
	expect(std::abs(bar->value() - before) <= 4, "collapsing keeps the tour where it was (" + std::to_string(before) + " to " + std::to_string(bar->value()) + ")");
	const auto row = outline->visualItemRect(outline->item(1));
	click(outline->viewport(), QPoint{ 22 + 11, row.top() + 8 + 11 });
	expect(!editor->stop_collapsed() && card_of(*editor) != nullptr, "a click on its number opens it again");
	expect(std::abs(bar->value() - before) <= 4, "and the tour still stays (" + std::to_string(bar->value()) + ")");
	card = card_of(*editor);
	click(card, QPoint{ card->width() - 60, 10 });
	expect(editor->stop_collapsed(), "a click in the header's empty space collapses it too");
	outline->setFocus(Qt::OtherFocusReason);
	press(outline, Qt::Key_Space);
	expect(!editor->stop_collapsed(), "Space on the route opens it");
	ring = editor->stop_collapse_button();
	ring->setFocus(Qt::OtherFocusReason);
	press(ring, Qt::Key_Return);
	expect(editor->stop_collapsed(), "Return on the number collapses it");
	outline->setCurrentRow(2, QItemSelectionModel::ClearAndSelect);
	settle();
	expect(!editor->stop_collapsed() && card_of(*editor) != nullptr, "another stop opens expanded");
	editor->show_stops();
	settle();
	expect(outline->isVisible(), "showing the stops shows them");
	// The follower offers no stop menu; the tour's tab does.
	Q_EMIT outline->customContextMenuRequested(outline->visualItemRect(outline->item(0)).center());
	settle();
	expect(!editor->findChild<QMenu*>(QStringLiteral("tourStopMenu"))->isVisible(), "the follower has no stop menu");
	editor->set_mode(qt::tour_editor_mode::document);
	settle();

	// AC9. Remove is in every stop's menu, enabled, and the trash removes its own stop.
	auto* const menu   = editor->findChild<QMenu*>(QStringLiteral("tourStopMenu"));
	auto*       remove = editor->findChild<QAction*>(QStringLiteral("tourRemove"));
	for (int index = 0; index < outline->count(); ++index) {
		outline->clearSelection();
		const auto at = outline->visualItemRect(outline->item(index)).center();
		Q_EMIT outline->customContextMenuRequested(at);
		settle();
		expect(menu->isVisible() && menu->actions().contains(remove) && remove->isEnabled(), "stop " + std::to_string(index + 1) + "'s menu offers Remove");
		menu->hide();
	}
	// With nothing selected (a stop opened by the host), Remove still acts on the open stop.
	selected = core::tour_stop_id{ 3 };
	++selection;
	show();
	settle();
	outline->clearSelection();
	editor->findChild<QToolButton*>(QStringLiteral("tourStopMore"))->click();
	settle();
	expect(remove->isEnabled(), "Remove is offered with no row selected");
	if (auto* const more = editor->findChild<QMenu*>(QStringLiteral("tourStopMoreMenu")); more != nullptr) {
		more->hide();
	}
	// After a refused command (Ready refused), Remove stays.
	refusal = core::tour_refusal::incomplete;
	show();
	settle();
	expect(remove->isEnabled() && editor->stop_remove_button()->isEnabled(), "a refused command does not take Remove away");
	refusal = core::tour_refusal::none;
	show();
	settle();
	auto* const trash  = editor->stop_remove_button();
	auto* const fields = editor->findChild<QWidget*>(QStringLiteral("tourStopFields"));
	// v002, owner: the trash takes no room from the title. [[BPR-2676]], the
	// owner: "I also don't think the trash can should be locked behind the
	// edit anymore": at rest it stands in the stop's foot, under its text.
	expect(trash != nullptr && trash->isVisible() && trash->mapTo(fields, QPoint{ 0, 0 }).y() > editor->findChild<QWidget*>(QStringLiteral("tourStopReadTitle"))->mapTo(fields, QPoint{ 0, 0 }).y() + editor->findChild<QWidget*>(QStringLiteral("tourStopReadTitle"))->height(),
		   "a read stop's trash stands in its foot, not by its title");
	editor->begin_stop_edit();
	settle();
	{
		// v003, owner: "show in code shouldnt move, it should go on the right
		// of that and left of cancel".
		auto* const cancelButton = editor->findChild<QPushButton*>(QStringLiteral("tourStopCancel"));
		auto* const saveButton   = editor->findChild<QPushButton*>(QStringLiteral("tourStopSave"));
		const auto  trashAt      = trash->mapTo(fields, QPoint{ 0, 0 });
		const auto  cancelAt     = cancelButton->mapTo(fields, QPoint{ 0, 0 });
		expect(trash->isVisible() && trash->accessibleName() == QStringLiteral("Remove stop") && trash->toolTip() == QStringLiteral("Remove stop\u2026 (Shift-click removes without asking)"), "written, the trash is named Remove stop and its tooltip says a Shift-click does not ask: " + trash->toolTip().toStdString());
		// [[BPR-2013]]. Show in code is gone. [[BPR-2690]]: Cancel, then
		// Save, and the trash ends the row, after Enhance and More.
		auto* const moreButton = editor->findChild<QToolButton*>(QStringLiteral("tourStopMore"));
		expect(std::abs((trashAt.y() + trash->height() / 2) - (cancelAt.y() + cancelButton->height() / 2)) <= 4 && cancelAt.x() < saveButton->mapTo(fields, QPoint{ 0, 0 }).x() && moreButton->mapTo(fields, QPoint{ moreButton->width(), 0 }).x() <= trashAt.x(),
			   "Cancel, then Save, and the trash after More on their row");
		const auto titleRight = editor->stop_title()->mapTo(fields, QPoint{ editor->stop_title()->width(), 0 }).x();
		// Owner on the live build, 2026-11-11: the pencil keeps its room while
		// the stop is edited, so nothing in the row moves.
		expect(titleRight >= fields->width() - 50 - editor->findChild<QToolButton*>(QStringLiteral("tourStopEdit"))->width() - 6, "the title has the row but for the pencil's room and the chat toggle (" + std::to_string(titleRight) + " of " + std::to_string(fields->width()) + ")");
		// [[BPR-2679]]. The trash is red only while Shift is held with the
		// pointer or the keyboard on it: held while the stop's text has the
		// keyboard, it is drawn as the other icons are.
		editor->stop_body()->setFocus(Qt::OtherFocusReason);
		settle();
		auto shiftDown = QKeyEvent{ QEvent::KeyPress, Qt::Key_Shift, Qt::ShiftModifier };
		QApplication::sendEvent(editor->stop_body(), &shiftDown);
		settle();
		expect(!trash->property("danger").toBool(), "Shift held while writing does not turn the trash red");
		auto shiftUp = QKeyEvent{ QEvent::KeyRelease, Qt::Key_Shift, Qt::NoModifier };
		QApplication::sendEvent(editor->stop_body(), &shiftUp);
		settle();
		if (!prefix.isEmpty()) {
			expect(card_of(*editor)->grab().save(prefix + QStringLiteral("card-edit-whole.png")), "render saved");
		}
	}
	const auto count = draft.Stops.size();
	// [[BPR-2679]]. A click asks, at the trash, and removes its own stop
	// only when the author says so (owner, 2026-12-18: "Delete should ask
	// for confirmation, with Shift bypassing it").
	expect(editor->remove_question() == nullptr, "nothing is asked before a press");
	const auto answer = [&](const char* const aName) {
		auto* const question = editor->remove_question();
		auto* const action   = question != nullptr ? question->findChild<QAction*>(QString::fromLatin1(aName)) : nullptr;
		expect(action != nullptr, std::string{ "the question offers " } + aName);
		if (action != nullptr) {
			action->trigger();
			question->close();
		}
		QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		settle();
	};
	click(trash, trash->rect().center());
	settle();
	expect(draft.Stops.size() == count && editor->remove_question() != nullptr && editor->remove_question()->isVisible(), "a click asks before it removes");
	answer("tourStopRemoveKeep");
	expect(draft.Stops.size() == count && editor->remove_question() == nullptr, "Keep stop leaves the tour as it was");
	click(trash, trash->rect().center());
	settle();
	answer("tourStopRemoveYes");
	expect(draft.Stops.size() == count - 1U && std::ranges::find(draft.Stops, core::tour_stop_id{ 3 }, &core::tour_stop::Id) == draft.Stops.end(), "a click removes exactly its own stop");
	expect(std::ranges::find(draft.Stops, core::tour_stop_id{ 2 }, &core::tour_stop::Id) != draft.Stops.end() && std::ranges::find(draft.Stops, core::tour_stop_id{ 4 }, &core::tour_stop::Id) != draft.Stops.end(), "and no other");
	// A Shift-click removes at once, with no question.
	const auto shiftTarget = editor->selected_stop()->Id;
	editor->begin_stop_edit();
	settle();
	expect(trash->isVisible(), "the next stop, written, has its trash");
	{
		const auto at      = trash->rect().center();
		auto       press   = QMouseEvent{ QEvent::MouseButtonPress, QPointF{ at }, trash->mapToGlobal(QPointF{ at }), Qt::LeftButton, Qt::LeftButton, Qt::ShiftModifier };
		auto       release = QMouseEvent{ QEvent::MouseButtonRelease, QPointF{ at }, trash->mapToGlobal(QPointF{ at }), Qt::LeftButton, Qt::NoButton, Qt::ShiftModifier };
		QApplication::sendEvent(trash, &press);
		QApplication::sendEvent(trash, &release);
		settle();
	}
	expect(draft.Stops.size() == count - 2U && std::ranges::find(draft.Stops, shiftTarget, &core::tour_stop::Id) == draft.Stops.end(), "a Shift-click removes the stop at once");
	expect(editor->remove_question() == nullptr, "and asks nothing");

	std::cout << "tour-stop-card-cleanup:pass\n";
	return EXIT_SUCCESS;
}
