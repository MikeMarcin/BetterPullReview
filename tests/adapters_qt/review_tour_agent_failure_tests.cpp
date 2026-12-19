// [[BPR-1892]], owner 2026-11-06 ("make the tour error a) stand out more and
// b) send you there"). A failed Tour tab agent request says so beside the
// control that made it, in the Agent tab's own words for the failure, with
// the way to the Agent tab's card for the run. It clears when the request is
// made again or succeeds, and Dismiss hides it. Pass a path prefix to save
// renders.
#include "../support/review_tour_fixture.hpp"
#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/tour_agent_panel.hpp"
#include <QApplication>
#include <QLabel>
#include <QPalette>
#include <QPushButton>
#include <QToolButton>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
namespace {
	using namespace bpr;

	void expect(bool aPass, const std::string& aMessage)
	{
		if (!aPass) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}
	template <typename Widget>
	auto child(QWidget& aParent, const char* aName) -> Widget*
	{
		auto* const value = aParent.findChild<Widget*>(QString::fromUtf8(aName));
		expect(value != nullptr, aName);
		return value;
	}
	void render(qt::review_tour_editor& aEditor, const std::string& aPrefix, const char* aName)
	{
		if (aPrefix.empty()) {
			return;
		}
		QApplication::processEvents();
		expect(aEditor.grab().save(QString::fromStdString(aPrefix + aName + ".png")), "render saved");
	}
	auto dark_palette(QPalette aPalette) -> QPalette
	{
		for (const auto group : { QPalette::Active, QPalette::Inactive, QPalette::Disabled }) {
			aPalette.setColor(group, QPalette::Window, QColor{ 0x32, 0x32, 0x32 });
			aPalette.setColor(group, QPalette::Base, QColor{ 0x1E, 0x1E, 0x1E });
			aPalette.setColor(group, QPalette::Button, QColor{ 0x3C, 0x3C, 0x3C });
			aPalette.setColor(group, QPalette::WindowText, QColor{ 0xE6, 0xE6, 0xE6 });
			aPalette.setColor(group, QPalette::ButtonText, QColor{ 0xE6, 0xE6, 0xE6 });
			aPalette.setColor(group, QPalette::Text, QColor{ 0xE6, 0xE6, 0xE6 });
		}
		return aPalette;
	}
}

auto main(int argc, char** argv) -> int
{
	QApplication application{ argc, argv };
	const auto   prefix = argc > 1 ? std::string{ argv[1] } : std::string{ };

	// [[BPR-2274]]. A tour is its stops: the request is a stop's own.
	auto draft               = tests::review_tour_fixture();
	draft.Stops.front().Body = { };
	qt::review_tour_editor editor;
	editor.set_dispatch([](core::tour_command) { }, [](qt::tour_editor_action) { });
	auto asked = 0;
	editor.set_writing_dispatch([&asked](core::writing_hook, qt::prose_capture) { ++asked; }, [] { });
	auto opened = 0;
	editor.set_agent_failure_dispatch([&opened] { ++opened; });
	editor.resize(380, 760);
	editor.show();
	editor.present({ .Draft = std::make_shared<const core::review_tour>(draft) });
	editor.show_stops();
	editor.go_to_stop(draft.Stops.front().Id);
	editor.begin_stop_edit();
	QApplication::processEvents();

	auto* const magic  = child<QPushButton>(editor, "tourStopMagic");
	auto* const notice = editor.agent_failure_notice(core::writing_hook::comment);
	expect(notice != nullptr && !notice->isVisible() && editor.agent_failure_text(core::writing_hook::comment).isEmpty(), "nothing is said before a request fails");
	expect(editor.agent_failure_notice(core::writing_hook::outline) == nullptr, "[[BPR-2274]] only a stop's request has a notice");

	// AC1. A failure: one line beside the helper, in the Agent tab's words.
	magic->click();
	expect(asked == 1, "the helper asks");
	const auto why = qt::agent_tab_view::run_failure_words(application::agent_run_outcome::nonzero_exit, QStringLiteral("Claude Code"));
	editor.show_agent_failure(core::writing_hook::comment, why);
	QApplication::processEvents();
	expect(notice->isVisible(), "a failed request shows its notice on the Tour tab");
	const auto said = editor.agent_failure_text(core::writing_hook::comment);
	expect(said == QStringLiteral("Generate comment failed. ") + why, "it names the request as its control did and says why in the Agent tab's own words: " + said.toStdString());
	// [[BPR-2274]]. The stop's notice sits in the stop's fields, with its helper.
	expect(notice->parentWidget()->isAncestorOf(magic), "the notice sits with the helper that made the request");
	// [[BPR-2693]]. Since [[BPR-2687]] the helper ends the stop's one row of
	// controls, so the notice is directly above that row, read just before
	// the control that failed: under the explanation, over the helper, with
	// nothing of the card between them, and across the same columns.
	const auto noticeBottom = notice->mapTo(&editor, QPoint{ 0, notice->height() }).y();
	const auto magicTop     = magic->mapTo(&editor, QPoint{ 0, 0 }).y();
	const auto gap          = magicTop - noticeBottom;
	expect(gap >= 0 && gap <= 16, "it sits directly above the helper's row: " + std::to_string(gap) + " px between them");
	auto* const accept = child<QPushButton>(editor, "tourStopSave");
	expect(accept->isVisible() && std::abs(accept->mapTo(&editor, QPoint{ 0, accept->height() / 2 }).y() - magic->mapTo(&editor, QPoint{ 0, magic->height() / 2 }).y()) <= 2, "the helper is on the stop's one row, with Accept");
	auto* const body       = child<QWidget>(editor, "tourStopBody");
	const auto  bodyBottom = [&] { return body->mapTo(&editor, QPoint{ 0, body->height() }).y(); };
	expect(notice->mapTo(&editor, QPoint{ 0, 0 }).y() >= bodyBottom(), "it sits under the explanation it would have changed, not over it");
	// The card grows for the notice: its words and Show the run are whole.
	auto* const open = child<QPushButton>(*notice, "tourAgentFailureOpen");
	expect(open->mapTo(notice, QPoint{ 0, open->height() }).y() <= notice->height() && notice->height() >= notice->heightForWidth(notice->width()),
		   "the notice is as tall as its words and its way to the run");
	const auto shownGap    = magicTop - bodyBottom();
	const auto noticeRight = notice->mapTo(&editor, QPoint{ notice->width(), 0 }).x();
	const auto magicRight  = magic->mapTo(&editor, QPoint{ magic->width(), 0 }).x();
	expect(noticeRight >= magicRight, "it spans over the helper, not beside it");
	auto* const show = child<QPushButton>(*notice, "tourAgentFailureOpen");
	// [[BPR-2000]]: showing the run starts none, so it is ordinary; the spark says agent.
	expect(show->palette().color(QPalette::Active, QPalette::ButtonText) != qt::agent_accent(editor.palette()) && !show->icon().isNull(), "the way to the Agent tab is ordinary and keeps the spark");
	render(editor, prefix, "failure-light");

	// AC2, [[BPR-1900]] AC5. The run is the tour session's: Show the run
	// opens the session's transcript on this tab, and the Agent tab is not
	// asked for.
	auto       session = core::tour_agent_session{ };
	const auto run     = core::begin_tour_run(session, core::tour_agent_request::rewrite, core::tour_agent_tools::none, "Generate comment");
	static_cast<void>(core::finish_tour_run(session, *run, core::tour_agent_run_state::failed, why.toStdString()));
	editor.present_tour_session(session, std::nullopt);
	expect(show->text() == QStringLiteral("Show the run"), "the notice's way is to the run");
	expect(!editor.tour_agent()->transcript()->isVisible(), "the transcript is never shown by itself");
	show->click();
	expect(opened == 0 && editor.tour_agent()->transcript()->isVisible() && editor.tour_agent()->transcript()->isWindow(), "Show the run opens the tour session's transcript, not the Agent tab");
	expect(editor.tour_agent()->shown_run() == run, "[[BPR-1913]] in its own window, at the run that failed");
	expect(editor.tour_agent()->transcript_text().contains(why), "the transcript says how the run ended, in the same words");
	expect(notice->isVisible(), "following it leaves the notice until it is dismissed or the request is made again");

	// AC3. Dismiss hides it; making the request again clears it.
	child<QToolButton>(*notice, "tourAgentFailureDismiss")->click();
	expect(!notice->isVisible() && editor.agent_failure_text(core::writing_hook::comment).isEmpty(), "Dismiss hides it");
	QApplication::processEvents();
	expect(magic->mapTo(&editor, QPoint{ 0, 0 }).y() - bodyBottom() < shownGap, "[[BPR-2693]] and the row closes up under the explanation");
	editor.show_agent_failure(core::writing_hook::comment, why);
	expect(notice->isVisible(), "a second failure shows again");
	magic->click();
	expect(asked == 2 && !notice->isVisible(), "making the request again clears it");
	editor.show_agent_failure(core::writing_hook::comment, why);
	editor.clear_agent_failure(core::writing_hook::comment);
	expect(!notice->isVisible(), "a success clears it");

	// [[BPR-2013]], RFC-BPR-0106. Suggest an outline left the application,
	// and with it its control's notice.
	editor.show_stops();
	QApplication::processEvents();
	expect(editor.findChild<QPushButton*>(QStringLiteral("tourSuggestOutline")) == nullptr && editor.agent_failure_notice(core::writing_hook::outline) == nullptr, "no Suggest an outline, and no notice for it");

	editor.go_to_stop(draft.Stops.front().Id);
	editor.begin_stop_edit();
	editor.show_agent_failure(core::writing_hook::comment, why);
	QApplication::setPalette(dark_palette(QApplication::palette()));
	QApplication::processEvents();
	expect(child<QPushButton>(*notice, "tourAgentFailureOpen")->palette().color(QPalette::Active, QPalette::ButtonText) == editor.palette().color(QPalette::Active, QPalette::ButtonText),
		   "the ordinary way to the run follows the palette");
	expect(magic->palette().color(QPalette::Active, QPalette::ButtonText) == qt::agent_accent(editor.palette()), "the helper, which starts a run, keeps the accent in the new palette");
	render(editor, prefix, "failure-dark");

	std::cout << "review-tour-agent-failure:pass\n";
	return EXIT_SUCCESS;
}
