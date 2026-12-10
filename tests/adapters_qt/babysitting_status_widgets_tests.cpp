// RFC-BPR-0144 ([[BPR-2567]]). The status dialog and the raised line's button,
// held to the core's words: what is wrong with an agent's answer shown as its
// claim and opening in full, where it stands, what the button will do, one
// primary default button beside Check now, and a raised Babysitting line that
// carries the button without hover. `--render PREFIX` saves each surface,
// light and dark, for an attended look.
#include "../support/test_expectation.hpp"
#include "bpr/core/babysat_status.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/home_babysitting_section.hpp"

#include <QApplication>
#include <QGuiApplication>
#include <QLabel>
#include <QPushButton>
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
			settle();
			expect(aWidget.grab().save(QString::fromStdString(aPrefix + aName + "-" + suffix + ".png")), "render saved");
		}
		aWidget.setPalette(saved);
		QApplication::setPalette(application);
		settle();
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
		emit(*claim)->linkActivated(QStringLiteral("full"));
		settle();
		expect((*full)->isVisible(), "AC01: and opens in full");
		render(dialog, aPrefix, "status-rerun-open");
		expect(dialog.primary()->text() == QStringLiteral("Rerun") && dialog.primary()->isDefault() && dialog.primary()->isEnabled()
				   && dialog.will()->text().toStdString() == rerun.Will && dialog.check_now()->isVisible(),
			   "one primary button, what it will do, and Check now beside it");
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
} // namespace

auto main(int argc, char** argv) -> int
try {
	QApplication application{ argc, argv };
	const auto   prefix = argc > 2 && std::string_view{ argv[1] } == "--render" ? std::string{ argv[2] } : std::string{ };
	test_dialog(prefix);
	test_line(prefix);
	std::cout << "babysitting-status-widgets:pass\n";
	return EXIT_SUCCESS;
} catch (...) {
	std::cerr << "FAILED: unexpected exception\n";
	return EXIT_FAILURE;
}
