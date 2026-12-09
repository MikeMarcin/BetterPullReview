// [[BPR-2591]], owner decision 2026-12-09 (attended session
// e64a709fb9ded6f26b7834b09b1452bb): a pull request opened into its local
// worktree can publish its tour. The local tour's head offers Publish… when
// the window says it may; the warning before publishing lists the stops that
// stay local, with why, and offers Push First only when a push would help.
#include "../support/review_tour_fixture.hpp"
#include "bpr/qt/local_tour_publish_question.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/tour_publication_surfaces.hpp"

#include <QApplication>
#include <QMessageBox>
#include <QPushButton>

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>

namespace {
	using namespace bpr;
	using answer = qt::local_tour_publish_answer;

	void expect(const bool aPass, const std::string& aMessage)
	{
		if (!aPass) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	auto kept(std::string aTitle, const core::local_stop_unpushed aReason) -> core::local_tour_kept_stop { return { .Stop = 9U, .Title = std::move(aTitle), .Reason = aReason }; }

	auto button(QMessageBox& aBox, const char* aName) -> QPushButton* { return aBox.findChild<QPushButton*>(QString::fromUtf8(aName)); }

	auto press(QMessageBox& aBox, QPushButton* aButton) -> answer
	{
		aButton->click();
		return qt::local_tour_publish_answer_of(aBox);
	}

	void test_warning_with_push()
	{
		const auto question = qt::local_tour_publish_question{
			.Number = 42U, .Publishing = 2U, .Kept = { kept("Fields", core::local_stop_unpushed::not_pushed) }, .PushOffered = true, .Replaced = 0U
		};
		const auto box = qt::make_local_tour_publish_box(nullptr, question);
		std::cout << "TEXT " << box->text().toStdString() << "\nINFO " << box->informativeText().toStdString() << '\n';
		expect(box->text() == QStringLiteral("1 of 3 stops is on code pull request #42 doesn’t have yet"), "the warning says how many stops stay local, of how many");
		expect(box->informativeText().contains(QStringLiteral("Publish puts the other 2 stops on the pull request’s tour. This one stays in your local tour, not published:"))
				   && box->informativeText().contains(QStringLiteral("•  Fields (commits not pushed)")) && box->informativeText().contains(QStringLiteral("Push First sends your commits")),
			   "it lists the stop left out, with why, and says what Push First does");
		auto* const push    = button(*box, "localTourPublishPushFirst");
		auto* const publish = button(*box, "localTourPublishPublish");
		auto* const cancel  = button(*box, "localTourPublishCancel");
		expect(push != nullptr && push->text() == QStringLiteral("Push First") && publish != nullptr && publish->text() == QStringLiteral("Publish 2 Stops") && cancel != nullptr
				   && cancel->text() == QStringLiteral("Cancel"),
			   "Push First, Publish 2 Stops and Cancel");
		expect(box->defaultButton() == push && box->escapeButton() == cancel, "the push the warning recommends is the default; Escape cancels");
		expect(press(*box, push) == answer::push_first, "Push First answers push_first");
		const auto again = qt::make_local_tour_publish_box(nullptr, question);
		expect(press(*again, button(*again, "localTourPublishPublish")) == answer::publish, "Publish 2 Stops answers publish");
		const auto third = qt::make_local_tour_publish_box(nullptr, question);
		expect(press(*third, button(*third, "localTourPublishCancel")) == answer::cancel, "Cancel answers cancel");
		expect(qt::local_tour_publish_answer_of(*qt::make_local_tour_publish_box(nullptr, question)) == answer::cancel, "a box closed without a press is cancelled");
	}

	void test_warning_without_push()
	{
		// Only uncommitted changes stay local: a push would not take them.
		auto       question = qt::local_tour_publish_question{ .Number      = 7U,
															   .Publishing  = 1U,
															   .Kept        = { kept("Cache", core::local_stop_unpushed::uncommitted), kept("", core::local_stop_unpushed::uncommitted) },
															   .PushOffered = true,
															   .Replaced    = 3U };
		const auto box      = qt::make_local_tour_publish_box(nullptr, question);
		expect(!qt::local_tour_push_first_offered(question) && button(*box, "localTourPublishPushFirst") == nullptr, "no Push First when no stop is on commits not pushed");
		expect(box->text() == QStringLiteral("2 of 3 stops are on code pull request #7 doesn’t have yet") && box->informativeText().contains(QStringLiteral("These stay in your local tour"))
				   && box->informativeText().contains(QStringLiteral("•  Untitled stop (uncommitted changes)")) && box->informativeText().contains(QStringLiteral("need a commit and a push first"))
				   && box->informativeText().contains(QStringLiteral("The pull request’s unpublished tour has 3 stops now; Publish replaces them.")),
			   "uncommitted stops are named, an untitled one too, and what Publish replaces is said");
		expect(box->defaultButton() == button(*box, "localTourPublishPublish") && button(*box, "localTourPublishPublish")->text() == QStringLiteral("Publish 1 Stop"), "Publish 1 Stop is the default");

		// Nothing on pushed code and nothing to push: the warning only informs.
		question.Publishing  = 0U;
		question.PushOffered = false;
		question.Kept        = { kept("Fields", core::local_stop_unpushed::not_pushed) };
		const auto none      = qt::make_local_tour_publish_box(nullptr, question);
		expect(none->text() == QStringLiteral("No stop is on code pull request #7 has yet") && button(*none, "localTourPublishPublish") == nullptr
				   && button(*none, "localTourPublishPushFirst") == nullptr && button(*none, "localTourPublishCancel")->text() == QStringLiteral("Close"),
			   "with nothing to publish and no push to offer there is only Close");
		question.PushOffered = true;
		const auto pushOnly  = qt::make_local_tour_publish_box(nullptr, question);
		expect(button(*pushOnly, "localTourPublishPublish") == nullptr && button(*pushOnly, "localTourPublishPushFirst") != nullptr
				   && button(*pushOnly, "localTourPublishCancel")->text() == QStringLiteral("Cancel"),
			   "with nothing to publish the push is offered alone");
		question.Kept      = { kept("Fields", core::local_stop_unpushed::head_unavailable) };
		const auto missing = qt::make_local_tour_publish_box(nullptr, question);
		expect(missing->informativeText().contains(QStringLiteral("Pull request #7 has commits this worktree doesn’t.")), "an unmatched head says to fetch");
	}

	void test_words()
	{
		expect(qt::local_tour_kept_notice({ }).isEmpty(), "nothing kept, nothing said");
		expect(qt::local_tour_kept_notice({ kept("Fields", core::local_stop_unpushed::not_pushed), kept("Cache", core::local_stop_unpushed::uncommitted) })
				   == QStringLiteral("Not published, kept in your local tour: “Fields” (commits not pushed), “Cache” (uncommitted changes)."),
			   "the pull request's tour lists the stops kept local");
		expect(qt::local_tour_publish_block_text(core::local_tour_publish_block::published, 42U).startsWith(QStringLiteral("Pull request #42’s tour is already on GitHub.")),
			   "a published tour is said, not overwritten");
		expect(!qt::local_tour_publish_block_text(core::local_tour_publish_block::read_only, 42U).isEmpty() && !qt::local_tour_publish_block_text(core::local_tour_publish_block::no_stops, 42U).isEmpty()
				   && qt::local_tour_publish_block_text(core::local_tour_publish_block::none, 42U).isEmpty(),
			   "every block is said");
	}

	void test_head()
	{
		auto                   draft = tests::review_tour_fixture();
		qt::review_tour_editor editor;
		auto                   actions = 0;
		editor.set_dispatch([](core::tour_command) { }, [&actions](qt::tour_editor_action) { ++actions; });
		editor.set_mode(qt::tour_editor_mode::document);
		editor.resize(720, 620);
		editor.show();
		editor.present({ .Draft = std::make_shared<const core::review_tour>(draft) });
		editor.set_local_words(qt::tour_local_words{ });
		QApplication::processEvents();
		auto* const head = editor.head_bar();
		expect(head->shown_actions().empty() && editor.head().Actions.empty(), "RFC-BPR-0110 X04: a local tour without the window's Publish… offers none");

		auto published = 0;
		editor.set_local_words(qt::tour_local_words{ .Publish = [&published] { ++published; }, .PublishTip = QStringLiteral("On pull request #42’s tour.") });
		QApplication::processEvents();
		auto* const publish = head->button(core::tour_head_action::publish);
		expect(head->shown_actions() == std::vector{ core::tour_head_action::publish } && publish != nullptr && publish->isVisible() && publish->isEnabled()
				   && publish->toolTip() == QStringLiteral("On pull request #42’s tour.") && head->parentWidget() == editor.close_button()->parentWidget(),
			   "[[BPR-2591]]: Publish… on the title row, enabled, with the window's tip");
		publish->click();
		QApplication::processEvents();
		expect(published == 1 && actions == 0, "Publish… asks the window, not the panel's own publication");

		auto empty = draft;
		empty.Stops.clear();
		editor.present({ .Draft = std::make_shared<const core::review_tour>(empty) });
		QApplication::processEvents();
		expect(head->button(core::tour_head_action::publish) != nullptr && !head->button(core::tour_head_action::publish)->isEnabled(), "with no stop Publish… cannot be pressed");
		editor.set_local_words(std::nullopt);
		QApplication::processEvents();
		expect(editor.head() == core::decide_tour_head(&empty, { }), "the pull request's own tour keeps its own head");
	}
}

auto main(int aArgc, char** aArgv) -> int
{
	QApplication application{ aArgc, aArgv };
	test_warning_with_push();
	test_warning_without_push();
	test_words();
	test_head();
	std::cout << "local-tour-publish:pass\n";
	return EXIT_SUCCESS;
}
