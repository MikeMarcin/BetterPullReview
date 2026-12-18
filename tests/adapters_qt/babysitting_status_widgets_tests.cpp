// RFC-BPR-0144 ([[BPR-2567]]). The status dialog and the raised line's button,
// held to the core's words: what is wrong with an agent's answer shown as its
// claim and opening in full, where it stands with Check now by the time it was
// read, what the button will do, one primary default button, and a raised
// Babysitting line that carries the button without hover. The dialog's own
// shape is held too: every label whole at its width, the dialog as tall as
// what it shows, and an opened answer kept open while the same pull request is
// presented again. `--render PREFIX` saves each surface, light and dark, for
// an attended look.
#include "../support/cut_controls.hpp"
#include "../support/test_expectation.hpp"
#include "bpr/core/babysat_status.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/home_babysitting_section.hpp"

#include <QAbstractButton>
#include <QAbstractScrollArea>
#include <QAction>
#include <QApplication>
#include <QGuiApplication>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QScrollBar>
#include <QStyleHints>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;
	using tests::expect;

	constexpr std::int64_t start   = 1'800'000'000;
	constexpr std::int64_t day     = 24 * 60 * 60;
	const auto             ref     = core::pull_request_ref{ .Host = "github.com", .Account = "me", .Repository = "octo-org/review-repository", .Number = 17 };
	const auto             head    = std::string{ "aaaaaaa1111111111111111111111111111111111" };
	const auto             heading = QStringLiteral("#17 Fix the cache key on Windows\nocto-org/review-repository");

	void settle()
	{
		QApplication::processEvents();
		QApplication::processEvents();
	}

	void render(QWidget& aWidget, const std::string& aPrefix, const std::string& aName, const std::function<void()>& aPresent = { }, const bool aFit = true)
	{
		tests::expect_whole_controls(aWidget, aName);
		if (aPrefix.empty()) {
			return;
		}
		const auto native      = qEnvironmentVariable("BPR_NATIVE_LOOK") == QStringLiteral("1");
		const auto saved       = aWidget.palette();
		const auto application = QApplication::palette();
		for (const auto& [suffix, appearance] : { std::pair{ "light", core::appearance_mode::light }, std::pair{ "dark", core::appearance_mode::dark } }) {
			if (native) {
				QGuiApplication::styleHints()->setColorScheme(appearance == core::appearance_mode::dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
				settle();
			}
			auto profile = qt::appearance_profile{ };
			profile.select_mode(appearance);
			// The application's too: rich text names palette(text), which is the application's.
			const auto derived = profile.derive(application);
			QApplication::setPalette(derived);
			aWidget.setPalette(derived);
			if (aPresent) {
				aPresent();
			}
			if (aFit) {
				aWidget.adjustSize();
			}
			if (native) {
				// A window kept off screen is never made active, and the window a
				// person looks at is: its default button wears its accent.
				QT_WARNING_PUSH
				QT_WARNING_DISABLE_DEPRECATED
				QApplication::setActiveWindow(&aWidget);
				QT_WARNING_POP
			}
			settle();
			expect(aWidget.grab().save(QString::fromStdString(aPrefix + aName + "-" + suffix + ".png")), "render saved");
		}
		aWidget.setPalette(saved);
		QApplication::setPalette(application);
		settle();
	}

	/// Every label the dialog shows is as tall as its words at its width, no
	/// button is narrower than its words, and nothing is laid outside the dialog.
	void expect_whole(const QWidget& aDialog, const std::string& aWhen)
	{
		for (const auto* const label : aDialog.findChildren<QLabel*>()) {
			if (!label->isVisible()) {
				continue;
			}
			const auto name = label->objectName().toStdString() + " \"" + label->text().left(24).toStdString() + "\" " + aWhen;
			expect(!label->wordWrap() || label->height() >= label->heightForWidth(label->width()), "a wrapped label is as tall as its words: " + name);
			// An answer scrolls inside its card; everything else is inside the dialog.
			const auto corner = label->mapTo(&aDialog, QPoint{ 0, 0 });
			expect(label->objectName() == QStringLiteral("babysittingStatusClaimFull") || aDialog.rect().contains(QRect{ corner, label->size() }), "a label is inside the dialog: " + name);
		}
		for (const auto* const button : aDialog.findChildren<QAbstractButton*>()) {
			if (button->isVisible()) {
				expect(button->width() >= button->sizeHint().width() && aDialog.rect().contains(QRect{ button->mapTo(&aDialog, QPoint{ 0, 0 }), button->size() }),
					   "a button is as wide as its words, inside the dialog: " + button->text().toStdString() + " " + aWhen);
			}
		}
	}

	/// The dialog's label of that name, looked up in its last presentation.
	auto wrong_named(const qt::babysitting_status_dialog& aDialog, const QString& aName) -> QLabel*
	{
		const auto wrong = aDialog.wrong();
		const auto found = std::ranges::find_if(wrong, [&](const QLabel* aLine) { return aLine->objectName() == aName; });
		return found == wrong.end() ? nullptr : *found;
	}

	/// One line of what is wrong, written by hand.
	auto wrong_line(std::string aText, const bool aClaim = false, std::string aFull = { }) -> core::babysat_status_line
	{
		auto line  = core::babysat_status_line{ };
		line.Text  = std::move(aText);
		line.Claim = aClaim;
		line.Full  = std::move(aFull);
		return line;
	}

	auto check(std::string aName, const core::babysat_check_conclusion aConclusion) -> core::babysat_check
	{
		return { .Name = std::move(aName), .Required = true, .Conclusion = aConclusion, .OnBase = std::nullopt, .Rerun = "4242" };
	}

	auto read() -> core::babysat_read
	{
		auto value               = core::babysat_read{ };
		value.Head               = head;
		value.Base               = "main";
		value.BaseHead           = "bbbbbbb1111111111111111111111111111111111";
		value.HeadPushedAt       = start - 60;
		value.Checks             = { check("build-linux", core::babysat_check_conclusion::passed), check("lint", core::babysat_check_conclusion::passed) };
		value.Merge              = core::queue_merge_state::blocked;
		value.Decision           = core::queue_review_decision::review_required;
		value.MayRerun           = true;
		value.DismissesApprovals = false;
		return value;
	}

	auto after(const core::babysat_read& aRead, const std::int64_t aAt = start + 70, const core::babysat_read& aBaseline = read()) -> core::babysat_pull_request
	{
		auto state = core::start_babysitting({ }, ref, true, true, { }, start).State;
		state      = core::apply_babysat_observation(std::move(state), ref, { .At = start + 10, .Read = aBaseline }).State;
		state      = core::apply_babysat_observation(std::move(state), ref, { .At = aAt, .Read = aRead }).State;
		return state.PullRequests.front();
	}

	/// build-linux failed, and the agent says it is flaky: Rerun.
	auto flaky() -> core::babysat_status
	{
		auto now                 = read();
		now.Checks.front()       = check("build-linux", core::babysat_check_conclusion::failed);
		const auto        answer = core::babysat_prepared_answer{ .Kind    = core::babysat_preparation_kind::check_failure,
																  .Subject = "build-linux",
																  .Head    = head,
																  .Verdict = core::babysat_failure_verdict::flaky,
																  .Summary = "the runner lost its network during npm ci",
																  .Text    = "The job failed in npm ci with ECONNRESET fetching a tarball. Nothing in this change touches the install step, and the same job passed on main an hour ago." };
		const std::vector answers{ answer };
		auto              status = core::babysat_status_of(after(now), now, answers, { }, std::nullopt, start + 80);
		status.Title             = "Fix the cache key on Windows";
		return status;
	}

	/// Behind main, approved by alice, and the repository dismisses approvals.
	auto behind() -> core::babysat_status
	{
		auto now               = read();
		now.Decision           = core::queue_review_decision::approved;
		now.Activity           = { { .Id = "r1", .Login = "alice", .Kind = core::babysat_activity_kind::approval, .Mine = false, .Bot = false, .At = start - 30 } };
		now.Merge              = core::queue_merge_state::behind;
		now.DismissesApprovals = true;
		return core::babysat_status_of(after(now), now, { }, { }, std::nullopt, start + 80);
	}

	/// Waiting on carol and bob for four days.
	auto waiting() -> core::babysat_status
	{
		auto baseline             = read();
		baseline.AwaitedReviewers = { "carol", "bob" };
		const auto later          = start + 4 * day;
		return core::babysat_status_of(after(baseline, later, baseline), baseline, { }, { }, std::nullopt, later + 60);
	}

	void test_dialog(const std::string& aPrefix)
	{
		auto dialog  = qt::babysitting_status_dialog{ };
		auto pressed = std::vector<core::babysat_button>{ };
		auto checked = 0;
		dialog.set_button_dispatch([&](const core::babysat_status& aStatus) { pressed.push_back(aStatus.Button); });
		dialog.set_check_now_dispatch([&](const core::pull_request_ref&) { ++checked; });

		const auto rerun = flaky();
		dialog.present(rerun, heading, QStringLiteral("Read 1 min ago"), false);
		dialog.show();
		settle();
		expect(dialog.heading()->text() == QStringLiteral("#17 Fix the cache key on Windows") && dialog.read_label()->text() == QStringLiteral("Read 1 min ago"),
			   "the status is headed by its pull request and says when it was read");
		render(dialog, aPrefix, "status-rerun", [&] { dialog.present(rerun, heading, QStringLiteral("Read 1 min ago"), false); });
		// The labels are the last presentation's.
		const auto wrong = dialog.wrong();
		expect(std::ranges::any_of(wrong, [](const QLabel* aLine) { return aLine->text() == QStringLiteral("build-linux failed"); }), "what is wrong names the failed check");
		const auto claim = std::ranges::find_if(wrong, [](const QLabel* aLine) { return aLine->objectName() == QStringLiteral("babysittingStatusClaim"); });
		expect(claim != wrong.end() && (*claim)->text().contains(QStringLiteral("<i>")) && (*claim)->accessibleName().startsWith(QStringLiteral("Agent's claim: The agent says it is flaky")),
			   "AC01: the agent's answer is shown as its claim");
		const auto full = std::ranges::find_if(wrong, [](const QLabel* aLine) { return aLine->objectName() == QStringLiteral("babysittingStatusClaimFull"); });
		expect(full != wrong.end() && (*full)->isHidden() && (*full)->text().startsWith(QStringLiteral("The job failed in npm ci")), "its answer in full is there, closed");
		expect((*claim)->text().contains(QStringLiteral("Read the agent's answer")), "and the claim offers to read it");
		expect(dialog.callout()->isVisible() && dialog.callout()->accessibleName() == QStringLiteral("What is wrong"), "what is wrong is the dialog's one card");
		expect_whole(dialog, "with the answer closed");
		const auto closed = dialog.height();
		emit(*claim)->linkActivated(QStringLiteral("full"));
		settle();
		expect((*full)->isVisible(), "AC01: and opens in full");
		expect((*claim)->text().contains(QStringLiteral("Hide the agent's answer")), "the link then says it puts the answer away");
		expect(dialog.height() > closed, "the dialog grows by the answer it opened: " + std::to_string(dialog.height()) + " after " + std::to_string(closed));
		expect_whole(dialog, "with the answer open");
		render(dialog, aPrefix, "status-rerun-open");
		// RFC-BPR-0136: a later read of the same pull request leaves the answer I opened open.
		dialog.present(rerun, heading, QStringLiteral("Read 2 min ago"), false);
		settle();
		expect(wrong_named(dialog, QStringLiteral("babysittingStatusClaimFull")) != nullptr && wrong_named(dialog, QStringLiteral("babysittingStatusClaimFull"))->isVisible()
				   && dialog.read_label()->text() == QStringLiteral("Read 2 min ago"),
			   "an answer I opened stays open when the status is presented again");
		emit wrong_named(dialog, QStringLiteral("babysittingStatusClaim"))->linkActivated(QStringLiteral("full"));
		settle();
		expect(wrong_named(dialog, QStringLiteral("babysittingStatusClaimFull"))->isHidden() && dialog.height() == closed, "and closes again, the dialog as tall as it was: " + std::to_string(dialog.height()) + " after " + std::to_string(closed));
		emit wrong_named(dialog, QStringLiteral("babysittingStatusClaim"))->linkActivated(QStringLiteral("full"));
		auto other       = rerun;
		other.Ref.Number = 18;
		dialog.present(other, QStringLiteral("#18 Document the cache settings\nocto-org/review-repository"), QStringLiteral("Read just now"), false);
		settle();
		expect(wrong_named(dialog, QStringLiteral("babysittingStatusClaimFull"))->isHidden(), "another pull request's answer starts closed");
		dialog.present(rerun, heading, QStringLiteral("Read 1 min ago"), false);
		settle();
		expect(dialog.primary()->text() == QStringLiteral("Rerun") && dialog.primary()->isDefault() && dialog.primary()->isEnabled()
				   && dialog.will()->text().toStdString() == rerun.Will && dialog.check_now()->isVisible() && dialog.check_now()->isEnabled(),
			   "one primary button, what it will do, and Check now by the time it was read");
		{
			const auto standing = dialog.standing();
			expect(standing.size() == rerun.Standing.size() && std::ranges::equal(standing, rerun.Standing, [](const QLabel* aLine, const std::string& aText) { return aLine->text().toStdString() == aText; }),
				   "where it stands is the core's lines, each whole in its label's text");
			expect(std::ranges::all_of(standing, [&](const QLabel* aLine) { return aLine->x() == standing.front()->x() && aLine->width() == standing.front()->width(); }), "drawn as rows of one ledger");
		}
		dialog.primary()->click();
		dialog.check_now()->click();
		expect(pressed == std::vector{ core::babysat_button::rerun } && checked == 1, "the dialog reports the press and Check now, deciding nothing");
		dialog.present(rerun, heading, QStringLiteral("Read 1 min ago"), true);
		expect(!dialog.primary()->isEnabled() && dialog.will()->text().startsWith(QStringLiteral("Reading GitHub")), "a press on its way is not pressed again");

		const auto merge = behind();
		dialog.present(merge, heading, QStringLiteral("Read just now"), false);
		settle();
		expect(dialog.primary()->text() == QStringLiteral("Merge the base in") && dialog.will()->text().endsWith(QStringLiteral("alice's approval will be dismissed.")),
			   "AC03: what a merge of the base will cost is said before it is pressed");
		expect_whole(dialog, "for Merge the base in");
		render(dialog, aPrefix, "status-merge", [&] { dialog.present(merge, heading, QStringLiteral("Read just now"), false); });

		const auto again = waiting();
		dialog.present(again, heading, QStringLiteral("Read 3 min ago"), false);
		settle();
		expect(dialog.primary()->text() == QStringLiteral("Ask again") && dialog.will()->text() == QStringLiteral("Asks bob and carol again for their reviews."), "Ask again says whom it asks");
		render(dialog, aPrefix, "status-ask-again", [&] { dialog.present(again, heading, QStringLiteral("Read 3 min ago"), false); });

		const auto quiet = core::babysat_status_of(after(read()), read(), { }, { }, std::nullopt, start + 80);
		dialog.present(quiet, heading, QStringLiteral("Read just now"), false);
		settle();
		expect(dialog.wrong().empty() && dialog.primary()->text() == QStringLiteral("Check now") && dialog.check_now()->isHidden(), "nothing wrong: Check now is the button, once");
		expect(dialog.callout()->isHidden(), "and the card of what is wrong is not shown");
		expect_whole(dialog, "with nothing wrong");
		render(dialog, aPrefix, "status-quiet", [&] { dialog.present(quiet, heading, QStringLiteral("Read just now"), false); });

		// An answer of any length: the dialog shows a part of it and the rest
		// scrolls inside the card, so the button never leaves the screen.
		auto lengthy = rerun;
		for (auto& line : lengthy.Wrong) {
			for (auto times = 0; line.Claim && times < 60; ++times) {
				line.Full += " The same job passed on main an hour ago, and nothing in this change touches the install step.";
			}
		}
		dialog.present(lengthy, heading, QStringLiteral("Read 1 min ago"), false);
		emit wrong_named(dialog, QStringLiteral("babysittingStatusClaim"))->linkActivated(QStringLiteral("full"));
		settle();
		const auto* const answer = wrong_named(dialog, QStringLiteral("babysittingStatusClaimFull"));
		const auto* const scroll = qobject_cast<QAbstractScrollArea*>(answer->parentWidget()->parentWidget());
		expect(scroll != nullptr && answer->isVisible() && answer->height() > scroll->viewport()->height() && scroll->verticalScrollBar()->maximum() > 0, "a long answer scrolls inside the card");
		expect(scroll->horizontalScrollBar()->maximum() == 0 && answer->width() <= scroll->viewport()->width(), "and never sideways");
		expect(dialog.height() <= closed + (13 * answer->fontMetrics().lineSpacing()), "the dialog shows at most twelve lines of it: " + std::to_string(dialog.height()) + " after " + std::to_string(closed));
		expect_whole(dialog, "with a long answer open");

		// The card's other looks, each status written by hand: the dialog
		// draws what it is given and decides none of it.
		auto ready   = quiet;
		ready.Raised = true;
		ready.Raise  = core::babysat_reason::ready;
		ready.Wrong  = { wrong_line("Ready to merge") };
		ready.Button = core::babysat_button::open_on_github;
		ready.Will   = "Opens the pull request on GitHub; merging it stays there.";
		dialog.present(ready, heading, QStringLiteral("Read just now"), false);
		settle();
		expect(dialog.callout()->isVisible() && dialog.primary()->text() == QStringLiteral("Open on GitHub"), "ready is said in the card");
		expect_whole(dialog, "when ready");
		render(dialog, aPrefix, "status-ready", [&] { dialog.present(ready, heading, QStringLiteral("Read just now"), false); });

		auto proposal            = quiet;
		proposal.Wrong           = { wrong_line("A proposal is ready: 2 questions need your answer") };
		proposal.Standing.back() = "Response: a proposal is ready for your decision";
		proposal.Button          = core::babysat_button::address_feedback;
		proposal.Will            = "Opens Address feedback on the proposal.";
		dialog.present(proposal, heading, QStringLiteral("Read 5 min ago"), false);
		settle();
		expect(dialog.callout()->isVisible() && dialog.check_now()->isVisible(), "what waits for me with nothing raised is said in the card too");
		expect_whole(dialog, "with a proposal waiting");
		render(dialog, aPrefix, "status-proposal", [&] { dialog.present(proposal, heading, QStringLiteral("Read 5 min ago"), false); });

		auto failures   = rerun;
		failures.Wrong  = { wrong_line("build-windows failed, and also fails on main; it is the last thing in the way"),
							wrong_line("build-linux failed"),
							wrong_line("The agent says this change caused it: the cache key now includes the drive letter, which the Linux runner does not have", true,
									   "The key is built from the absolute path, and on Linux there is no drive letter to strip, so the lookup misses every time."),
							wrong_line("lint did not finish") };
		failures.Button = core::babysat_button::fix_failure;
		failures.Will   = "Opens Fix the failure on build-linux in Address feedback.";
		dialog.present(failures, heading, QStringLiteral("Read 2 h ago"), false);
		settle();
		expect(dialog.wrong().size() == 5U && wrong_named(dialog, QStringLiteral("babysittingStatusClaimFull"))->isHidden(), "several things wrong, a line each, and the claim under the one it is about");
		expect_whole(dialog, "with several things wrong");
		render(dialog, aPrefix, "status-failures", [&] { dialog.present(failures, heading, QStringLiteral("Read 2 h ago"), false); });
		// A press on its way, as the dialog shows it between the press and GitHub's answer.
		render(dialog, aPrefix, "status-pressing", [&] { dialog.present(rerun, heading, QStringLiteral("Read 1 min ago"), true); });
	}

	void test_line(const std::string& aPrefix)
	{
		auto host    = QWidget{ };
		auto layout  = new QVBoxLayout{ &host };
		auto section = new qt::home_babysitting_section{ &host };
		layout->addWidget(section);
		host.setAutoFillBackground(true);
		host.setBackgroundRole(QPalette::Base);
		auto pressed = std::vector<core::pull_request_ref>{ };
		auto opened  = std::vector<core::pull_request_ref>{ };
		section->set_button_dispatch([&](const core::pull_request_ref& aRef) { pressed.push_back(aRef); });
		section->set_status_dispatch([&](const core::pull_request_ref& aRef) { opened.push_back(aRef); });
		auto raised       = qt::home_babysat_line{ };
		raised.Ref        = ref;
		raised.Number     = QStringLiteral("#17");
		raised.Title      = QStringLiteral("Fix the cache key on Windows");
		raised.Repository = QStringLiteral("octo-org/review-repository");
		raised.Move       = QStringLiteral("Fix");
		raised.Latest     = QStringLiteral("build-linux failed");
		raised.When       = QStringLiteral("2 min");
		raised.Unseen     = true;
		raised.Raised     = true;
		raised.Tone       = QColor{ 0xd0, 0x3a, 0x2f };
		raised.Button     = QStringLiteral("Rerun");
		raised.ButtonTip  = QString::fromStdString(flaky().Will);
		auto quiet        = qt::home_babysat_line{ };
		quiet.Ref         = core::pull_request_ref{ ref.Host, ref.Account, ref.Repository, 18 };
		quiet.Number      = QStringLiteral("#18");
		quiet.Title       = QStringLiteral("Document the cache settings");
		quiet.Repository  = raised.Repository;
		quiet.Move        = QStringLiteral("Waiting");
		quiet.Latest      = QStringLiteral("alice approved");
		quiet.When        = QStringLiteral("1 h");
		// Before: the same raised line as it was without the button.
		auto bare   = raised;
		bare.Button = { };
		section->set_lines({ bare, quiet });
		host.resize(640, 80);
		host.show();
		settle();
		expect(section->action_button(0U) == nullptr, "a line given no button shows none");
		// The line is drawn in the palette it was built under: build it again in each.
		const auto again = [section](std::vector<qt::home_babysat_line> aLines) {
			return [section, lines = std::move(aLines)] {
				section->set_lines({ });
				section->set_lines(lines);
			};
		};
		render(host, aPrefix, "line-before", again({ bare, quiet }), false);
		section->set_lines({ raised, quiet });
		settle();
		auto* const button = section->action_button(0U);
		expect(button != nullptr && button->isVisible() && button->text() == QStringLiteral("Rerun") && button->toolTip() == raised.ButtonTip, "AC08: the raised line shows its button, without hover");
		expect(section->action_button(1U) == nullptr, "a line with nothing raised has none");
		button->click();
		expect(pressed == std::vector{ ref }, "the button reports its pull request");
		section->set_lines({ [&] {
								auto pressing     = raised;
								pressing.Pressing = true;
								return pressing;
							}(),
							 quiet });
		settle();
		expect(!section->action_button(0U)->isEnabled(), "a press on its way is not pressed again");
		section->set_lines({ raised, quiet });
		settle();
		render(host, aPrefix, "line-button", again({ raised, quiet }), false);
	}

	// [[BPR-2662]]. The owner, 2026-12-17: "I should be able to go to the
	// GitHub pr page from a babysitted context menu on home." A line's menu
	// offers Open on GitHub, worded as a Home row's, on a babysat line and an
	// ended one, and names that line's pull request.
	void test_line_menu_opens_on_github()
	{
		auto host    = QWidget{ };
		auto layout  = new QVBoxLayout{ &host };
		auto section = new qt::home_babysitting_section{ &host };
		layout->addWidget(section);
		auto babysat       = qt::home_babysat_line{ };
		babysat.Ref        = ref;
		babysat.Number     = QStringLiteral("#17");
		babysat.Title      = QStringLiteral("Fix the cache key on Windows");
		babysat.Repository = QStringLiteral("octo-org/review-repository");
		babysat.Move       = QStringLiteral("Waiting");
		auto ended         = babysat;
		ended.Ref          = core::pull_request_ref{ ref.Host, ref.Account, ref.Repository, 18 };
		ended.Number       = QStringLiteral("#18");
		ended.Move         = QStringLiteral("Merged");
		ended.Ended        = true;
		section->set_lines({ babysat, ended });
		host.show();
		settle();
		auto* const menu = section->line_menu();
		auto* const page = menu->findChild<QAction*>(QStringLiteral("homeBabysatLineOpenOnGithub"));
		expect(page != nullptr && page->text() == QStringLiteral("Open on GitHub"), "the line's menu has Open on GitHub, worded as a Home row's");
		const auto shown = menu->actions();
		const auto at    = [&shown](const QString& aName) { return std::ranges::find_if(shown, [&aName](const QAction* aAction) { return aAction->objectName() == aName; }) - shown.begin(); };
		expect(at(QStringLiteral("homeBabysatLineShow")) + 1 == at(QStringLiteral("homeBabysatLineOpenOnGithub")), "it follows Show in Home, with the line's other ways to the pull request");
		expect(section->show_line_menu(0U, QPoint{ 10, 10 }), "the babysat line's menu opens");
		menu->hide();
		expect(!page->isEnabled(), "with no way to open a page it is not offered");
		auto opened = std::vector<core::pull_request_ref>{ };
		section->set_page_dispatch([&opened](const core::pull_request_ref& aRef) { opened.push_back(aRef); });
		expect(section->show_line_menu(0U, QPoint{ 10, 10 }), "the babysat line's menu opens again");
		menu->hide();
		expect(page->isEnabled(), "Open on GitHub is offered on a babysat line");
		page->trigger();
		expect(opened == std::vector{ babysat.Ref }, "it names the line's pull request");
		expect(section->show_line_menu(1U, QPoint{ 10, 10 }), "the ended line's menu opens");
		menu->hide();
		const auto* const show = menu->findChild<QAction*>(QStringLiteral("homeBabysatLineShow"));
		expect(page->isEnabled() && !show->isEnabled(), "an ended line, gone from Home, still opens its page on GitHub");
		page->trigger();
		expect(opened == std::vector{ babysat.Ref, ended.Ref }, "and names the ended line's pull request");
	}

	// The owner, 2026-12-17: "I should be able to remove something from
	// babysitting once it's merged. Right now it seems that it's just stuck
	// there." An ended line's menu offers Remove from Babysitting in Stop
	// Babysitting's place and names that line's pull request; a babysat line
	// offers Stop Babysitting and no Remove.
	void test_ended_line_offers_remove()
	{
		auto host    = QWidget{ };
		auto layout  = new QVBoxLayout{ &host };
		auto section = new qt::home_babysitting_section{ &host };
		layout->addWidget(section);
		auto babysat       = qt::home_babysat_line{ };
		babysat.Ref        = ref;
		babysat.Number     = QStringLiteral("#17");
		babysat.Title      = QStringLiteral("Fix the cache key on Windows");
		babysat.Repository = QStringLiteral("octo-org/review-repository");
		babysat.Move       = QStringLiteral("Waiting");
		auto merged        = babysat;
		merged.Ref         = core::pull_request_ref{ ref.Host, ref.Account, ref.Repository, 18 };
		merged.Number      = QStringLiteral("#18");
		merged.Move        = QStringLiteral("Merged");
		merged.Ended       = true;
		auto closed        = merged;
		closed.Ref         = core::pull_request_ref{ ref.Host, ref.Account, ref.Repository, 19 };
		closed.Number      = QStringLiteral("#19");
		closed.Move        = QStringLiteral("Closed");
		section->set_lines({ babysat, merged, closed });
		host.show();
		settle();
		auto* const menu   = section->line_menu();
		auto* const remove = menu->findChild<QAction*>(QStringLiteral("homeBabysatLineRemove"));
		auto* const stop   = menu->findChild<QAction*>(QStringLiteral("homeBabysatLineStop"));
		expect(remove != nullptr && remove->text() == QStringLiteral("Remove from Babysitting"), "the line's menu has Remove from Babysitting");
		const auto shown = menu->actions();
		const auto at    = [&shown](const QAction* aAction) { return std::ranges::find(shown, aAction) - shown.begin(); };
		expect(at(stop) + 1 == at(remove) && at(remove) + 1 == shown.size(), "it ends the menu, in Stop Babysitting's place");
		auto stopped = std::vector<core::pull_request_ref>{ };
		auto removed = std::vector<core::pull_request_ref>{ };
		section->set_stop_dispatch([&stopped](const core::pull_request_ref& aRef) { stopped.push_back(aRef); });
		expect(section->show_line_menu(1U, QPoint{ 10, 10 }), "the merged line's menu opens");
		menu->hide();
		expect(!remove->isEnabled() && !stop->isVisible(), "with no way to remove it, Remove is not offered, and Stop is not on an ended line");
		section->set_remove_dispatch([&removed](const core::pull_request_ref& aRef) { removed.push_back(aRef); });
		expect(section->show_line_menu(0U, QPoint{ 10, 10 }), "the babysat line's menu opens");
		menu->hide();
		expect(stop->isVisible() && stop->isEnabled() && !remove->isVisible() && !remove->isEnabled(), "a babysat line offers Stop Babysitting, not Remove");
		expect(section->show_line_menu(1U, QPoint{ 10, 10 }), "the merged line's menu opens again");
		menu->hide();
		expect(remove->isVisible() && remove->isEnabled() && !stop->isVisible(), "a merged line offers Remove from Babysitting");
		remove->trigger();
		expect(section->show_line_menu(2U, QPoint{ 10, 10 }), "the closed line's menu opens");
		menu->hide();
		expect(remove->isVisible() && remove->isEnabled(), "and so does a closed line");
		remove->trigger();
		expect(removed == std::vector{ merged.Ref, closed.Ref } && stopped.empty(), "each names its line's pull request and stops nothing");
	}
} // namespace

auto main(int argc, char** argv) -> int
try {
	QApplication application{ argc, argv };
	const auto   prefix = argc > 2 && std::string_view{ argv[1] } == "--render" ? std::string{ argv[2] } : std::string{ };
	test_dialog(prefix);
	test_line(prefix);
	test_line_menu_opens_on_github();
	test_ended_line_offers_remove();
	std::cout << "babysitting-status-widgets:pass\n";
	return EXIT_SUCCESS;
} catch (...) {
	std::cerr << "FAILED: unexpected exception\n";
	return EXIT_FAILURE;
}
