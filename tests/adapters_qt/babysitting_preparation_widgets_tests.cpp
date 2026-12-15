// RFC-BPR-0141 ([[BPR-2561]]). The Qt surfaces of preparation runs, held to
// the core's words: Agent preparation in Babysitting Options… and its
// statement, with or without an agent; the statement said at the first
// Babysit; the budget's numbers as settings; the log's run list; and the
// prepared mark with the moved head and Discard. `--render PREFIX` saves each
// surface, light and dark, for an attended look.
#include "../support/cut_controls.hpp"
#include "../support/test_expectation.hpp"
#include "bpr/core/babysitting_preparation.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/home_babysitting_section.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QGuiApplication>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QStyleHints>
#include <QTableWidget>
#include <QToolButton>
#include <QWidget>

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

	const auto ref  = core::pull_request_ref{ .Host = "github.com", .Account = "me", .Repository = "octo-org/review-repository", .Number = 17 };
	const auto head = std::string{ "aaaaaaa1111111111111111111111111111111111" };

	void settle()
	{
		QApplication::processEvents();
		QApplication::processEvents();
	}

	/// \brief A sized window (the log) keeps its own size; the rest fit.
	void render(QWidget& aWidget, const std::string& aPrefix, const char* aName, const bool aFit = true, const std::function<void()>& aPresent = { })
	{
		tests::expect_whole_controls(aWidget, aName);
		if (aPrefix.empty()) {
			return;
		}
		const auto native = qEnvironmentVariable("BPR_NATIVE_LOOK") == QStringLiteral("1");
		const auto saved  = aWidget.palette();
		for (const auto& [suffix, appearance] : { std::pair{ "light", core::appearance_mode::light }, std::pair{ "dark", core::appearance_mode::dark } }) {
			if (native) {
				QGuiApplication::styleHints()->setColorScheme(appearance == core::appearance_mode::dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
				settle();
			}
			auto profile = qt::appearance_profile{ };
			profile.select_mode(appearance);
			aWidget.setPalette(profile.derive(QApplication::palette()));
			// A surface that takes its colours when presented is presented
			// again in this appearance.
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
		settle();
	}

	auto claude() -> core::babysat_preparation_agent { return { .Name = "Claude Code", .ReportsCost = true }; }

	auto codex() -> core::babysat_preparation_agent { return { .Name = "Codex", .ReportsCost = false }; }

	auto run(const std::uint64_t aId, const core::babysat_preparation_kind aKind, std::string aSubject, const std::int64_t aStarted, const std::int64_t aEnded,
			 const core::babysat_preparation_outcome aOutcome, std::optional<core::agent_cost> aCost, std::optional<std::int64_t> aCause) -> core::babysat_preparation_run
	{
		auto value      = core::babysat_preparation_run{ };
		value.Id        = aId;
		value.Ref       = ref;
		value.Kind      = aKind;
		value.Subject   = std::move(aSubject);
		value.Head      = head;
		value.Agent     = "Fixture agent";
		value.StartedAt = aStarted;
		value.EndedAt   = aEnded;
		value.Outcome   = aOutcome;
		value.Cost      = aCost;
		value.Cause     = aCause;
		return value;
	}

	void test_options(const std::string& aPrefix)
	{
		auto       dialog  = qt::babysitting_options_dialog{ };
		const auto options = core::babysat_options{ };
		const auto words   = core::babysat_preparation_statement(claude(), { });
		dialog.present(ref, QStringLiteral("#17 Fix the cache key on Windows"), options, QStringLiteral("main"), QString::fromStdString(words));
		dialog.show();
		settle();
		auto* const prepare = dialog.form()->prepare();
		expect(prepare->isVisible() && prepare->isChecked() && prepare->text() == QStringLiteral("Let an agent prepare answers") && prepare->accessibleName() == QStringLiteral("Agent preparation"),
			   "AC01: Agent preparation is on in Babysitting Options");
		expect(dialog.preparation()->isVisible() && dialog.preparation()->text().toStdString() == words, "AC01: the sheet says what preparation starts, in the core's words");
		expect(words.find("Claude Code") != std::string::npos && words.find("Why the check failed") != std::string::npos && words.find("$5.00") != std::string::npos,
			   "naming the agent, the questions and the budget: " + words);
		render(dialog, aPrefix, "options-claude");
		prepare->setChecked(false);
		settle();
		expect(dialog.preparation()->isHidden() && !dialog.options().Prepare, "turned off, the words go and the option is off");
		prepare->setChecked(true);

		// AC06: an agent that does not report cost.
		const auto unknown = core::babysat_preparation_statement(codex(), { });
		dialog.present(ref, QStringLiteral("#17 Fix the cache key on Windows"), options, QStringLiteral("main"), QString::fromStdString(unknown));
		settle();
		expect(dialog.preparation()->text().contains(QStringLiteral("The cost is not known")) && dialog.preparation()->text().contains(QStringLiteral("only the run limits apply")),
			   "AC06: the options say the cost is not known and the counts still apply");
		render(dialog, aPrefix, "options-codex");

		// AC01: no agent set up; the options say why nothing runs, even off.
		const auto none = core::babysat_preparation_statement(std::nullopt, { });
		dialog.present(ref, QStringLiteral("#17 Fix the cache key on Windows"), options, QStringLiteral("main"), QString::fromStdString(none));
		settle();
		expect(dialog.preparation()->text().startsWith(QStringLiteral("No agent is set up")), "AC01: with no agent, the options say why nothing runs");
		prepare->setChecked(false);
		settle();
		expect(dialog.preparation()->isVisible(), "and still say so with the option off");
		render(dialog, aPrefix, "options-no-agent");
		dialog.close();
	}

	void test_defaults()
	{
		auto form = qt::babysitting_options_form{ };
		expect(form.prepare()->isChecked() && form.options().Prepare, "a Settings default starts with Agent preparation on");
		auto told = 0;
		form.set_change_observer([&] { ++told; });
		form.prepare()->setChecked(false);
		expect(told == 1 && !form.options().Prepare, "turning it off for new ones is told once");
		auto options    = core::babysat_options{ };
		options.Prepare = false;
		form.set_options(options);
		expect(!form.prepare()->isChecked() && told == 1, "a presented default is not told back");
	}

	void test_statement(const std::string& aPrefix)
	{
		auto       dialog = qt::babysitting_statement_dialog{ };
		const auto words  = core::babysat_preparation_statement(claude(), { });
		dialog.present(QString::fromStdString(words));
		dialog.show();
		settle();
		expect(dialog.statement()->text().toStdString() == words, "AC01: the first Babysit's statement is the core's");
		render(dialog, aPrefix, "statement");
		dialog.close();
	}

	void test_budget(const std::string& aPrefix)
	{
		auto form = qt::babysitting_budget_form{ };
		form.set_budget({ });
		form.show();
		settle();
		expect(form.per_pull_request()->value() == 6 && form.per_profile()->value() == 20 && form.minutes()->value() == 5 && form.spend()->value() == 5.0,
			   "the proposed numbers: 6 per pull request, 20 per profile, 5 minutes and $5.00");
		auto told = 0;
		form.set_change_observer([&] { ++told; });
		form.per_profile()->setValue(12);
		form.spend()->setValue(1.25);
		form.minutes()->setValue(3);
		const auto budget = form.budget();
		expect(told == 3 && budget.PerProfile == 12U && budget.Spend == 1'250'000'000ULL && budget.TimeoutSeconds == 180 && budget.PerPullRequest == 6U && budget.WindowSeconds == 86'400,
			   "each changed number is a setting");
		form.set_budget({ });
		expect(told == 3 && form.per_profile()->value() == 20, "a presented budget is not told back");
		render(form, aPrefix, "budget");
		form.close();
	}

	void test_log(const std::string& aPrefix)
	{
		auto dialog     = qt::babysitting_log_dialog{ };
		auto pull       = core::babysat_pull_request{ .Ref = ref };
		pull.Log        = { { .At = 1'000, .Kind = core::babysat_log_kind::lifecycle, .Reason = core::babysat_reason::started, .Text = "Babysitting started" },
							{ .At = 3'000, .Kind = core::babysat_log_kind::raise, .Reason = core::babysat_reason::failing, .Text = "Failing: build-linux" },
							{ .At = 3'047, .Kind = core::babysat_log_kind::quiet, .Reason = core::babysat_reason::prepared, .Text = "Agent prepared Why the check failed (build-linux) about aaaaaaa" } };
		const auto runs = std::vector<core::babysat_preparation_run>{
			run(1U, core::babysat_preparation_kind::check_failure, "build-linux", 3'005, 3'047, core::babysat_preparation_outcome::answered, core::agent_cost{ 120'000'000ULL }, 3'000),
			run(2U, core::babysat_preparation_kind::what_changed, { }, 3'100, 3'400, core::babysat_preparation_outcome::timed_out, std::nullopt, std::nullopt),
			run(3U, core::babysat_preparation_kind::was_addressed, "Use a stable key", 3'500, 3'530, core::babysat_preparation_outcome::usage_limited, std::nullopt, std::nullopt),
		};
		dialog.present(pull, QStringLiteral("#17 Fix the cache key on Windows"), std::int64_t{ 3'100 }, runs, { });
		dialog.show();
		settle();
		const auto* const entries = dialog.entries();
		auto              raised  = QString{ };
		for (auto row = 0; row < entries->rowCount(); ++row) {
			if (entries->item(row, 1) != nullptr && entries->item(row, 1)->text().contains(QStringLiteral("Failing: build-linux"))) {
				raised = entries->item(row, 1)->text();
			}
		}
		expect(raised.contains(QStringLiteral("Prepared: Why the check failed")), "AC10: the raise names the answer prepared for it: " + raised.toStdString());
		auto* const table = dialog.runs();
		expect(table->isVisible() && table->rowCount() == 3 && table->columnCount() == 6, "AC10: every run is listed");
		expect(table->item(2, 2)->text() == QStringLiteral("Fixture agent") && table->item(2, 3)->text() == QStringLiteral("42 s") && table->item(2, 4)->text() == QStringLiteral("$0.12")
				   && table->item(2, 5)->text() == QStringLiteral("Answered"),
			   "AC10: with its agent, duration, reported cost and result");
		expect(table->item(1, 4)->text() == QStringLiteral("Not reported") && table->item(1, 5)->text() == QStringLiteral("Stopped after 5 minutes"), "a cost not reported says so");
		expect(table->item(0, 5)->text() == QString::fromStdString(std::string{ core::babysat_preparation_outcome_words(core::babysat_preparation_outcome::usage_limited, { }) }),
			   "a usage-limited run says so in the core's words");
		// Presented again, as a new entry does, it keeps the same fit.
		dialog.present(pull, QStringLiteral("#17 Fix the cache key on Windows"), std::int64_t{ 3'100 }, runs, { });
		settle();
		expect(dialog.width() >= 760, "with runs the log is wide enough for their columns");
		expect(table->horizontalHeader()->length() <= table->viewport()->width(), "and they fit without scrolling sideways");
		// The newest entry is one line at the laid-out width, so its row is
		// one line tall, not as tall as its words wrapped in a narrow column.
		expect(entries->rowHeight(0) < 2 * entries->fontMetrics().lineSpacing() + 8, "a message's row is as tall as its text at the laid-out width");
		render(dialog, aPrefix, "log", false, [&] { dialog.present(pull, QStringLiteral("#17 Fix the cache key on Windows"), std::int64_t{ 3'100 }, runs, { }); });
		dialog.close();
	}

	void test_mark(const std::string& aPrefix)
	{
		auto       mark     = qt::prepared_answer_mark{ };
		const auto answered = run(1U, core::babysat_preparation_kind::check_failure, "build-linux", 1'800'000'005, 1'800'000'047, core::babysat_preparation_outcome::answered,
								  core::agent_cost{ 120'000'000ULL }, 1'800'000'000);
		auto       gone     = std::uint64_t{ 0U };
		mark.set_discard_dispatch([&](const std::uint64_t aRun) { gone = aRun; });
		mark.present(answered, head);
		mark.show();
		settle();
		expect(mark.mark()->text().startsWith(QStringLiteral("Prepared by babysitting about aaaaaaa at ")) && mark.moved()->isHidden(), "AC09: marked with its commit and time");
		mark.present(answered, "ccccccc2222222222222222222222222222222222");
		settle();
		expect(!mark.moved()->isHidden() && mark.moved()->text().toStdString() == core::babysat_prepared_moved(answered, "ccccccc2222222222222222222222222222222222"),
			   "AC09: it says when the head has moved since");
		expect(mark.discard_button()->accessibleName().contains(QStringLiteral("Discard")), "Discard is named for assistive technology");
		render(mark, aPrefix, "mark");
		mark.discard_button()->click();
		expect(gone == 1U, "AC09: one press discards it");
	}

	/// [[BPR-2604]], [[BPR-2606]]. Ask more on a prepared answer says whether
	/// it answers a failed check, so the window takes the check's chip away
	/// and the next question is an Agent tab turn; another prepared answer's
	/// does not.
	void test_prepared_ask_more()
	{
		auto view      = qt::prepared_answers_view{ };
		auto check     = run(1U, core::babysat_preparation_kind::check_failure, "build-linux", 1'800'000'005, 1'800'000'047, core::babysat_preparation_outcome::answered, std::nullopt, 1'800'000'000);
		check.Answer   = "The log says tonemap.frag:3.";
		auto changed   = run(2U, core::babysat_preparation_kind::what_changed, { }, 1'800'000'100, 1'800'000'140, core::babysat_preparation_outcome::answered, std::nullopt, std::nullopt);
		changed.Answer = "Two files changed.";
		view.present({ check, changed }, head);
		auto told = std::vector<std::pair<QString, bool>>{ };
		view.set_ask_more_dispatch([&](const QString&, const QString& aAnswer, const bool aCheckAnswer) { told.emplace_back(aAnswer, aCheckAnswer); });
		view.show();
		settle();
		for (auto index = std::size_t{ 0U }; index < view.count(); ++index) {
			view.ask_more_button(index)->click();
		}
		expect(told.size() == 2U && told[0] == std::pair{ QStringLiteral("The log says tonemap.frag:3."), true } && told[1] == std::pair{ QStringLiteral("Two files changed."), false },
			   "Ask more on the check's answer says it is one; on What changed it does not");
	}
} // namespace

auto main(int argc, char** argv) -> int
try {
	QApplication application{ argc, argv };
	const auto   prefix = argc > 2 && std::string_view{ argv[1] } == "--render" ? std::string{ argv[2] } : std::string{ };
	test_options(prefix);
	test_defaults();
	test_statement(prefix);
	test_budget(prefix);
	test_log(prefix);
	test_mark(prefix);
	test_prepared_ask_more();
	std::cout << "babysitting-preparation-widgets:pass\n";
	return EXIT_SUCCESS;
} catch (...) {
	std::cerr << "FAILED: unexpected exception\n";
	return EXIT_FAILURE;
}
