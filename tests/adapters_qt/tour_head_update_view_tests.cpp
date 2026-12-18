// [[BPR-2676]]. The tour's tab after the pull request moved. The notice says
// it once, over the stops, and lists only the stops that need the author,
// each with where it was, where its code is now and what may be done; a
// stop's actions (Accept, Keep, Pick new lines, the trash) are one group
// beside its words however wide the tab is; the trash is on every stop at
// rest and removes at once, with Undo; and a published tour's head names what
// keeps its update back.
//
// `--render PREFIX` saves the tab at 1100 and 2560 pixels, light and dark.
#include "../support/review_tour_fixture.hpp"
#include "bpr/core/review_tour_destination.hpp"
#include "bpr/core/review_tour_update.hpp"
#include "bpr/core/tour_head_update.hpp"
#include "bpr/core/tour_stop_acceptance.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/review_tour_editor.hpp"

#include <QApplication>
#include <QElapsedTimer>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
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
		// A stop at rest: Keep, Pick new lines and the trash together, with
		// no stop being written.
		editor.go_to_stop(core::tour_stop_id{ 4 });
		settle();
		auto* const changed = cardOf(2U);
		expect(changed != nullptr, "the changed stop's card shows at rest");
		grouped({ changed->findChild<QPushButton*>(QStringLiteral("tourStopCardKeepHere")), changed->findChild<QPushButton*>(QStringLiteral("tourStopCardPickLines")), changed->findChild<QToolButton*>(QStringLiteral("tourStopCardRemove")) }, *changed, "a stop's own actions");
		expect(!changed->findChild<QPushButton*>(QStringLiteral("tourStopCardAccept"))->isVisibleTo(&editor), "a changed stop is kept, given lines or dropped, not accepted as it was");
		expect(changed->findChild<QLabel*>(QStringLiteral("tourStopCardState"))->text() == QStringLiteral("Its code changed in the push: src/renderer.cpp:41-46, the same lines at the new head"), "its card says where it stands: " + changed->findChild<QLabel*>(QStringLiteral("tourStopCardState"))->text().toStdString());
		auto* const fine = cardOf(1U);
		expect(fine != nullptr && fine->findChild<QToolButton*>(QStringLiteral("tourStopCardRemove"))->isVisibleTo(&editor) && !fine->findChild<QPushButton*>(QStringLiteral("tourStopCardKeepHere"))->isVisibleTo(&editor), "a stop that needs nothing has its trash and no decision");
		// The open stop: its own group, the same.
		editor.go_to_stop(core::tour_stop_id{ 2 });
		settle();
		auto* const fields = editor.findChild<QWidget*>(QStringLiteral("tourStopCard"));
		expect(fields != nullptr && editor.stop_view().Mode != core::tour_stop_view_mode::edit, "the open stop is at rest");
		grouped({ button(QStringLiteral("tourStopKeepHere")), button(QStringLiteral("tourStopPickLines")), editor.stop_remove_button() }, *fields, "the open stop's actions");
		if (width == 2560) {
			render("moved-2560");
		}
	}
	editor.resize(1100, 2400);
	settle();

	// The trash, at rest, removes at once; Undo brings the stop back.
	editor.go_to_stop(core::tour_stop_id{ 1 });
	settle();
	expect(shown(QStringLiteral("tourStopRemove")) && editor.stop_view().Mode != core::tour_stop_view_mode::edit && editor.findChild<QWidget*>(QStringLiteral("tourStopRemoveConfirm")) == nullptr, "the open stop's trash shows at rest and asks nothing");
	expect(editor.stop_remove_button()->mapTo(editor.findChild<QWidget*>(QStringLiteral("tourStopCard")), QPoint{ 0, 0 }).x() <= 80, "alone on its row, the trash stays at the stop's words (" + std::to_string(editor.stop_remove_button()->mapTo(editor.findChild<QWidget*>(QStringLiteral("tourStopCard")), QPoint{ 0, 0 }).x()) + ")");
	cardOf(4U)->findChild<QToolButton*>(QStringLiteral("tourStopCardRemove"))->click();
	settle();
	expect(draft.Stops.size() == 3U && draft.Retired.size() == 1U && draft.Retired.front().Id == core::tour_stop_id{ 4 }, "a card's trash removes its own stop at once");
	editor.trigger(qt::tour_editor_action::undo_structure);
	settle();
	expect(draft.Stops.size() == 4U && draft.Retired.empty(), "Undo brings it back");

	// Keep on these lines: one press, accepted there, and the stop is gone from the notice.
	button(QStringLiteral("tourMovedKeep2"))->click();
	settle();
	expect(core::tour_stop_accepted(draft, draft.Stops[1]) && core::needs_tour_destination(draft.Stops[1]), "Keep accepts the stop on its lines at the new head, to be published again there");
	expect(!shown(QStringLiteral("tourMovedStop2")) && shown(QStringLiteral("tourMovedStop3")) && editor.head().Why == "Stop 3 needs a decision first.", "the notice and the head keep only what is left: " + editor.head().Why);
	// Pick new lines: the stop opens written, its file is asked for, and the notice says what to do.
	actions.clear();
	button(QStringLiteral("tourMovedPick3"))->click();
	settle();
	expect(editor.shown().Selected == core::tour_stop_id{ 3 } || editor.selected_stop()->Id == core::tour_stop_id{ 3 }, "Pick new lines opens its stop");
	expect(editor.stop_view().Mode == core::tour_stop_view_mode::edit && std::ranges::count(actions, qt::tour_editor_action::navigate_stop) == 1 && editor.stop_being_written() == core::tour_stop_id{ 3 }, "written, with its file asked for");
	editor.cancel_stop_edit();
	settle();
	// Drop stop: removed, and nothing keeps the update back.
	button(QStringLiteral("tourMovedDrop3"))->click();
	settle();
	expect(draft.Stops.size() == 3U && draft.Retired.size() == 1U && !shown(QStringLiteral("tourMovedNotice")), "Drop stop removes it and the notice goes");
	expect(editor.head().State == core::tour_head_state::published_changed && !editor.head().PublishDisabled && editor.head().Why.empty() && update->isEnabled() && update->isDefault(), "the head offers the update, on its default button");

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
	// A pending review on GitHub: its own words and the way to it.
	using remedy = application::tour_publication_remedy;
	editor.present_publication({ .Status = "x", .Phase = application::tour_publication_phase::attention, .Banner = application::tour_publication_banner{ .Title = "You have an unsent review on this pull request", .Why = "GitHub keeps one unsent review per person on a pull request.", .OnGitHub = "Nothing was sent. Your draft is kept.", .Actions = { remedy::open_pending, remedy::preview_again } } });
	settle();
	render("moved-pending-review");
	actions.clear();
	auto* const open = button(QStringLiteral("tourBannerOpenPending"));
	expect(open != nullptr && open->isVisibleTo(&editor) && open->text() == QStringLiteral("Open my review on GitHub"), "the banner offers the review on GitHub");
	open->click();
	settle();
	expect(actions == std::vector{ qt::tour_editor_action::open_pending_review }, "and asks the host to open it");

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
