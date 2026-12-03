/// \file
/// \brief [[BPR-2051]], owner decision 2026-11-11 ("A + footer 1"): the pull
/// request window's agent footer, in its status bar.
///
/// \details One picker for the pull request; the run with where it started,
/// what it does, how long and Stop; several runs as a count whose list has a
/// Stop each; a finished run's ending for a moment; the quiet tone after two
/// minutes without a frame; the session's cost summed across places; and
/// setup as a state of the picker with Agent settings…. The picker and the
/// cost keep their place whatever the run region says.
///
/// `--render DIR` saves the footer's states in a window's status bar (light
/// and dark under `BPR_NATIVE_LOOK`), for the owner's look. `--look` opens a
/// window of status bars, one footer in each state, the first one live: its
/// run ticks, its Stop and picker work, and its run ends after a minute.

#include "bpr/core/agent_activity.hpp"
#include "bpr/core/agent_cost.hpp"
#include "bpr/core/agent_grant.hpp"
#include "bpr/qt/agent_entry_dialog.hpp"
#include "bpr/qt/agent_footer.hpp"
#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/agent_run_settings_picker.hpp"
#include "bpr/qt/agent_tab_view.hpp"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QElapsedTimer>
#include <QLabel>
#include <QMainWindow>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QStatusBar>
#include <QStyleHints>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <array>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>

namespace {
	using namespace bpr;

	void expect(const bool aCondition, const std::string& aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	void settle()
	{
		for (int pass = 0; pass < 4; ++pass) {
			QApplication::processEvents();
		}
	}

	auto Now = qint64{ 1'000'000 };

	[[nodiscard]] auto status(const qt::agent_run_stage aStage, std::optional<core::agent_turn_activity> aActivity = std::nullopt) -> qt::agent_run_status
	{
		auto shown              = qt::agent_run_status{ };
		shown.Agent             = QStringLiteral("Claude Code");
		shown.Stage             = aStage;
		shown.Activity          = std::move(aActivity);
		shown.ActivityStartedMs = Now;
		return shown;
	}

	[[nodiscard]] auto waiting_on_helpers() -> core::agent_turn_activity
	{
		auto activity  = core::agent_turn_activity{ };
		activity.Doing = core::agent_doing::waiting;
		activity.Helpers.push_back({ .Id = "a", .Description = "read the pool" });
		activity.Helpers.push_back({ .Id = "b", .Description = "read the tests" });
		return activity;
	}

	void render(QMainWindow& aWindow, const std::string& aRoot, const char* aName)
	{
		if (aRoot.empty()) {
			return;
		}
		const auto native = qEnvironmentVariable("BPR_NATIVE_LOOK") == QStringLiteral("1");
		for (const auto& [suffix, scheme] : { std::pair{ "light", Qt::ColorScheme::Light }, std::pair{ "dark", Qt::ColorScheme::Dark } }) {
			if (native) {
				QGuiApplication::styleHints()->setColorScheme(scheme);
				settle();
			}
			const auto bar = aWindow.statusBar()->grab();
			expect(bar.save(QString::fromStdString(aRoot + "/footer-" + aName + "-" + suffix + ".png")), "render saved");
		}
	}
}

namespace {
	/// The owner's look: each state in its own status bar, the first live.
	auto look(const std::shared_ptr<qt::agent_run_settings_source>& aSource) -> int
	{
		qt::set_agent_activity_clock({ });
		QWidget window;
		window.setWindowTitle(QStringLiteral("Agent footer: live run, quiet, several, answered, needs setup, idle"));
		auto* const column = new QVBoxLayout{ &window };
		column->setSpacing(14);
		const auto add = [&](const QString& aCaption) {
			auto* const caption = new QLabel{ aCaption, &window };
			auto        bold    = caption->font();
			bold.setWeight(QFont::DemiBold);
			caption->setFont(bold);
			column->addWidget(caption);
			auto* const bar    = new QStatusBar{ &window };
			auto* const review = new QLabel{ QStringLiteral("Actionable file 2 of 4. Private progress: seen, not accepted. Review history is ready."), bar };
			review->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
			bar->addWidget(review, 1);
			auto* const footer = new qt::agent_footer{ aSource, bar };
			bar->addPermanentWidget(footer);
			footer->present_cost(qt::agent_footer_place::agent_tab, core::parse_agent_cost("0.12"));
			footer->present_cost(qt::agent_footer_place::draft_tour, core::parse_agent_cost("0.41"));
			column->addWidget(bar);
			return footer;
		};
		auto started = QElapsedTimer{ };
		started.start();
		auto* const live       = add(QStringLiteral("One run, live: it ticks; Stop ends it; the picker's menu chooses the agent"));
		auto        busy       = status(qt::agent_run_stage::thinking, waiting_on_helpers());
		busy.ActivityStartedMs = qt::agent_activity_clock_ms();
		const auto stop        = [live, &started] { live->present_finished(qt::agent_footer_place::agent_tab, QStringLiteral("stopped after %1").arg(qt::agent_elapsed_words(started.elapsed() / 1000))); };
		live->present_run(qt::agent_footer_place::agent_tab, qt::agent_footer_run{ .Status = busy, .Started = started, .Stop = stop });
		QTimer::singleShot(60'000, live, [live, &started] { live->present_finished(qt::agent_footer_place::agent_tab, QStringLiteral("answered in %1 · $1.84 · 2 findings").arg(qt::agent_elapsed_words(started.elapsed() / 1000))); });
		auto quiet              = busy;
		quiet.ActivityStartedMs = qt::agent_activity_clock_ms() - 130'000;
		add(QStringLiteral("Quiet for two minutes: the tone changes; nothing else moves"))->present_run(qt::agent_footer_place::agent_tab, qt::agent_footer_run{ .Status = quiet, .Started = started, .Stop = [] { } });
		auto* const several = add(QStringLiteral("Several runs: a count that opens the list, each with its own Stop"));
		several->present_run(qt::agent_footer_place::agent_tab, qt::agent_footer_run{ .Status = busy, .Started = started, .Stop = [] { } });
		several->present_run(qt::agent_footer_place::enhance, qt::agent_footer_run{ .Status = status(qt::agent_run_stage::writing), .Started = started, .Stop = [] { } });
		auto* const answered = add(QStringLiteral("Just answered (here held; in the app for a few seconds)"));
		answered->set_finished_hold(24 * 60 * 60 * 1000);
		answered->present_finished(qt::agent_footer_place::tour_chat, QStringLiteral("answered in 0:21 · $0.04"));
		add(QStringLiteral("The chosen agent needs setup: it says what is missing; Agent settings… leads to Settings"))->present_setup(QStringLiteral("not signed in"));
		add(QStringLiteral("Idle: the pull request's agent and what this session has cost. Its menu holds the grant: Claude writes only in its scratch folder; Codex may build here"));
		// [[BPR-2008]]. The question a pull request asks once, before the first build.
		auto* const ask = new QPushButton{ QStringLiteral("Show the build question…"), &window };
		ask->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
		QObject::connect(ask, &QPushButton::clicked, &window, [&window] { static_cast<void>(qt::ask_build_question(&window)); });
		column->addWidget(ask);
		column->addStretch(1);
		window.resize(1100, 560);
		window.show();
		return QApplication::exec();
	}
}

auto main(int argc, char** argv) -> int
{
	QApplication application{ argc, argv };
	const auto   root = argc > 2 && std::string_view{ argv[1] } == "--render" ? std::string{ argv[2] } : std::string{ };
	qt::set_agent_activity_clock([] { return Now; });

	qt::agent_launch_panel panel;
	const auto             profiles = std::array{ core::agent_profile{ .Id = core::agent_profile_id{ 1U }, .DisplayName = "Claude Code" }, core::agent_profile{ .Id = core::agent_profile_id{ 2U }, .DisplayName = "Codex" } };
	panel.offer_profiles(profiles);
	auto source    = std::make_shared<qt::agent_run_settings_source>(panel);
	auto chosen    = 0U;
	source->Choose = [&chosen, &panel](const std::uint64_t aProfile) {
		chosen = static_cast<unsigned>(aProfile);
		panel.profile_selector()->setCurrentIndex(panel.profile_selector()->findData(QVariant::fromValue<qulonglong>(aProfile)));
		return true;
	};
	auto claude            = qt::agent_run_settings{ };
	claude.Profile         = 1U;
	claude.Agent           = QStringLiteral("Claude Code");
	claude.ModelChoosable  = true;
	claude.EffortChoosable = true;
	claude.Model           = "claude-opus-5-5";
	claude.Effort          = "high";
	// [[BPR-2007]], [[BPR-2008]], RFC-BPR-0104 as amended. Claude with its
	// scratch folder on and builds off; Codex allowed to build here.
	const auto presentGrant = [](qt::agent_run_settings& aSettings, const core::agent_grant_facts& aFacts) {
		const auto grant          = core::resolve_agent_grant(aFacts);
		aSettings.GrantApplies    = grant.Applies;
		aSettings.ScratchText     = QString::fromStdString(core::agent_scratch_toggle_text(grant));
		aSettings.ScratchOn       = core::agent_scratch_toggle_checked(grant);
		aSettings.ScratchEnabled  = core::agent_scratch_toggle_enabled(grant);
		aSettings.ScratchTip      = QString::fromStdString(core::agent_scratch_tooltip(grant, aFacts.Program, 256U));
		aSettings.BuildsOn        = core::agent_builds_toggle_checked(grant);
		aSettings.BuildsEnabled   = core::agent_builds_toggle_enabled(grant);
		aSettings.BuildsTip       = QString::fromStdString(core::agent_builds_tooltip(grant, aFacts.Program));
		aSettings.ScratchOpenable = core::scratch_granted(grant);
		aSettings.ModelHint       = QStringLiteral("Or type /model NAME in the Agent tab's question field.");
	};
	presentGrant(claude, { .Program = core::agent_program::claude });
	auto codex    = claude;
	codex.Profile = 2U;
	codex.Agent   = QStringLiteral("Codex");
	codex.Model.clear();
	codex.Effort.clear();
	presentGrant(codex, { .Program = core::agent_program::codex, .Builds = true, .BuildAnswer = true });
	source->present({ claude, codex });
	panel.profile_selector()->setCurrentIndex(panel.profile_selector()->findData(QVariant::fromValue<qulonglong>(1U)));
	if (argc > 1 && std::string_view{ argv[1] } == "--look") {
		return look(source);
	}

	QMainWindow window;
	auto* const review = new QLabel{ QStringLiteral("Actionable file 2 of 4. Private progress: seen, not accepted. Review history is ready."), &window };
	review->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	window.statusBar()->addWidget(review, 1);
	auto* const footer = new qt::agent_footer{ source, &window };
	window.statusBar()->addPermanentWidget(footer);
	auto settingsAsked = 0;
	footer->set_settings_dispatch([&settingsAsked] { ++settingsAsked; });
	window.resize(1100, 200);
	window.show();
	settle();

	auto* const picker   = footer->picker();
	const auto  pickerAt = [&] { return picker->mapTo(&window, QPoint{ 0, 0 }); };

	// [[BPR-2190]]. The footer fits the status line: with it the bar is as tall
	// as with the review's line alone, so the comparison above keeps its
	// height floor. The parts' heights are printed for the record.
	QMainWindow lineOnly;
	auto* const lineAlone = new QLabel{ review->text(), &lineOnly };
	lineAlone->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
	lineOnly.statusBar()->addWidget(lineAlone, 1);
	lineOnly.resize(1100, 200);
	lineOnly.show();
	settle();
	const auto statusLine = lineOnly.statusBar()->height();
	lineOnly.hide();
	std::cout << "agent-footer:heights status_line=" << statusLine << " with_footer=" << window.statusBar()->height() << " footer=" << footer->height()
			  << " picker=" << picker->sizeHint().height() << " stop=" << footer->stop_button()->sizeHint().height() << " runs=" << footer->runs_button()->sizeHint().height()
			  << " settings=" << footer->settings_button()->sizeHint().height() << " cost=" << footer->cost_label()->sizeHint().height() << " words_fm=" << picker->fontMetrics().height() << " words_pt=" << picker->font().pointSizeF() << " line_fm=" << lineOnly.statusBar()->fontMetrics().height() << " line_pt=" << lineOnly.statusBar()->font().pointSizeF() << '\n';
	const auto fitsStatusLine = [&](const std::string& aState) {
		expect(window.statusBar()->height() == statusLine,
			   aState + ": the footer keeps the status bar at the line's height, " + std::to_string(window.statusBar()->height()) + " against " + std::to_string(statusLine));
	};
	fitsStatusLine("idle");

	// Idle: the picker, nothing running, no cost yet.
	expect(picker->isVisible() && picker->full_text().startsWith(QStringLiteral("Claude Code · Opus 5.5")) && !footer->stop_button()->isVisible() && !footer->runs_button()->isVisible() && footer->cost_label()->text().isEmpty(),
		   "idle: the chosen agent in the picker, nothing running, no cost");
	expect(!footer->settings_button()->isVisible(), "a set-up agent needs no Agent settings… beside it");
	render(window, root, "idle-no-cost");

	// The session's cost: every place's conversation summed.
	footer->present_cost(qt::agent_footer_place::agent_tab, core::parse_agent_cost("0.12"));
	footer->present_cost(qt::agent_footer_place::tour_chat, core::parse_agent_cost("0.04"));
	footer->present_cost(qt::agent_footer_place::draft_tour, core::parse_agent_cost("0.37"));
	settle();
	expect(footer->cost_label()->text() == QStringLiteral("$0.53") && footer->cost_label()->toolTip().contains(QStringLiteral("Agent tab $0.12")) && footer->cost_label()->toolTip().contains(QStringLiteral("Draft the tour $0.37")),
		   "the cost is this pull request's total, each place in its tooltip");
	render(window, root, "idle");
	const auto idleAt = pickerAt();

	// One run: where it started, what it does, how long, and Stop.
	auto stopped = std::string{ };
	auto started = QElapsedTimer{ };
	started.start();
	footer->present_run(qt::agent_footer_place::agent_tab, qt::agent_footer_run{ .Status = status(qt::agent_run_stage::thinking, waiting_on_helpers()), .Started = started, .Stop = [&stopped] { stopped += "agent;"; } });
	settle();
	expect(footer->run_where()->text() == QStringLiteral("Agent tab") && footer->run_doing()->text() == QStringLiteral("working") && footer->run_doing()->toolTip() == QStringLiteral("waiting on 2 helpers")
			   && footer->run_elapsed()->text() == QStringLiteral("0:00") && footer->stop_button()->isVisible(),
		   "one run: Agent tab, working (waiting on 2 helpers in its tooltip), its time, Stop: " + footer->run_doing()->text().toStdString());
	// Look prompts-v002: one stop and one time; the run's stop is Stop all.
	expect(footer->stop_button()->text() == QStringLiteral("Stop all") && footer->stop_all_button() == footer->stop_button(), "one stop control, Stop all, beside the one time");
	expect(pickerAt() == idleAt, "the picker keeps its place while a run shows");
	render(window, root, "one-run");

	// [[BPR-2285]], owner 2026-11-19: "Just one of 'thinking' or 'working' is
	// enough so it stays out." The tool it runs is never the word, and the
	// word never moves Stop all or the picker.
	{
		const auto stopAt   = [&] { return footer->stop_button()->mapTo(&window, QPoint{ 0, 0 }); };
		const auto workedAt = stopAt();
		auto       running  = core::agent_turn_activity{ };
		running.Doing       = core::agent_doing::running;
		running.Subject     = "git log --oneline --format='%h %an %s' --since='two weeks ago' -- src/adapters/qt/src/agent_footer.cpp";
		footer->present_run(qt::agent_footer_place::agent_tab, qt::agent_footer_run{ .Status = status(qt::agent_run_stage::thinking, running), .Started = started, .Stop = [&stopped] { stopped += "agent;"; } });
		settle();
		expect(footer->run_doing()->text() == QStringLiteral("working") && footer->run_doing()->toolTip().contains(QStringLiteral("git log")), "running a command says working; the command is in the tooltip");
		expect(stopAt() == workedAt && pickerAt() == idleAt, "a long command moves nothing");
		running.Doing = core::agent_doing::thinking;
		running.Subject.clear();
		footer->present_run(qt::agent_footer_place::agent_tab, qt::agent_footer_run{ .Status = status(qt::agent_run_stage::thinking, running), .Started = started, .Stop = [&stopped] { stopped += "agent;"; } });
		settle();
		expect(footer->run_doing()->text() == QStringLiteral("thinking") && stopAt() == workedAt && pickerAt() == idleAt, "thinking, in the same place");
		footer->present_run(qt::agent_footer_place::agent_tab, qt::agent_footer_run{ .Status = status(qt::agent_run_stage::writing), .Started = started, .Stop = [&stopped] { stopped += "agent;"; } });
		settle();
		expect(footer->run_doing()->text() == QStringLiteral("working") && stopAt() == workedAt, "writing, with no activity reported, is working too");
		footer->present_run(qt::agent_footer_place::agent_tab, qt::agent_footer_run{ .Status = status(qt::agent_run_stage::thinking), .Started = started, .Stop = [&stopped] { stopped += "agent;"; } });
		settle();
		expect(footer->run_doing()->text() == QStringLiteral("thinking") && stopAt() == workedAt, "and the thinking stage is thinking");

		// [[BPR-2285]]: "The status bar is also seemingly not showing cost
		// until it's finished it'd be nice to update that dynamically." The
		// running turn's cost so far joins the settled total as it arrives.
		auto costing = status(qt::agent_run_stage::thinking, running);
		costing.Cost = core::parse_agent_cost("0.20");
		footer->present_run(qt::agent_footer_place::agent_tab, qt::agent_footer_run{ .Status = costing, .Started = started, .Stop = [&stopped] { stopped += "agent;"; } });
		settle();
		expect(footer->cost_label()->text() == QStringLiteral("$0.73") && footer->cost_label()->toolTip().contains(QStringLiteral("this turn so far $0.20")),
			   "the turn's cost so far joins the total while it runs: " + footer->cost_label()->text().toStdString() + " / " + footer->cost_label()->toolTip().toStdString());
		costing.Cost = core::parse_agent_cost("0.35");
		footer->present_run(qt::agent_footer_place::agent_tab, qt::agent_footer_run{ .Status = costing, .Started = started, .Stop = [&stopped] { stopped += "agent;"; } });
		settle();
		expect(footer->cost_label()->text() == QStringLiteral("$0.88"), "and moves with it: " + footer->cost_label()->text().toStdString());
		// The turn settles: the place's total holds it, counted once.
		footer->present_cost(qt::agent_footer_place::agent_tab, core::parse_agent_cost("0.47"));
		settle();
		expect(footer->cost_label()->text() == QStringLiteral("$0.88"), "the settled total holds the turn once, while the run still shows: " + footer->cost_label()->text().toStdString());
		footer->present_cost(qt::agent_footer_place::agent_tab, core::parse_agent_cost("0.12"));
		footer->present_run(qt::agent_footer_place::agent_tab, qt::agent_footer_run{ .Status = status(qt::agent_run_stage::thinking, waiting_on_helpers()), .Started = started, .Stop = [&stopped] { stopped += "agent;"; } });
		settle();
		expect(footer->cost_label()->text() == QStringLiteral("$0.53"), "back to the settled total");
	}
	footer->stop_button()->click();
	expect(stopped == "agent;", "Stop all stops that run");

	// Quiet for two minutes: the tone and the words change, nothing moves.
	auto quiet = status(qt::agent_run_stage::thinking, waiting_on_helpers());
	Now += 125'000;
	footer->present_run(qt::agent_footer_place::agent_tab, qt::agent_footer_run{ .Status = quiet, .Started = started, .Stop = [&stopped] { stopped += "agent;"; } });
	settle();
	expect(footer->run_doing()->text() == QStringLiteral("no activity for 2 min") && pickerAt() == idleAt, "quiet: no activity for 2 min, in place");
	render(window, root, "quiet");
	Now -= 125'000;

	// Several: a count that opens the list, each run with its own Stop.
	footer->present_run(qt::agent_footer_place::enhance, qt::agent_footer_run{ .Status = status(qt::agent_run_stage::writing), .Started = started, .Stop = [&stopped] { stopped += "enhance;"; } });
	settle();
	// Look prompts-v003 (owner: "Just have the same button with the stop
	// icon for everything"): the same Stop all with several runs.
	expect(footer->runs_button()->isVisible() && footer->stop_button()->isVisible() && footer->stop_button()->text() == QStringLiteral("Stop all") && footer->runs_button()->text().contains(QStringLiteral("2 running")) && footer->runs_button()->text().contains(QStringLiteral("Agent tab, Enhance")),
		   "two runs: a count naming where each started");
	expect(pickerAt() == idleAt, "the picker keeps its place with two runs");
	fitsStatusLine("two runs");
	emit footer->runs_menu()->aboutToShow();
	auto stops = 0;
	for (auto* const item : footer->runs_menu()->actions()) {
		if (item->objectName() == QStringLiteral("agentFooterStopRun")) {
			++stops;
			if (item->text().startsWith(QStringLiteral("Stop Enhance"))) {
				item->trigger();
			}
		}
	}
	expect(stops == 2 && stopped == "agent;enhance;", "the list has a Stop for each run, and each stops its own");
	render(window, root, "several");

	// Finished: its ending for a moment, then idle again.
	footer->set_finished_hold(30);
	footer->present_run(qt::agent_footer_place::enhance, std::nullopt);
	footer->present_finished(qt::agent_footer_place::agent_tab, QStringLiteral("answered in 7:03 · $1.84 · 2 findings"));
	settle();
	expect(footer->running() == 0U && footer->run_where()->isVisible() && footer->run_where()->text() == QStringLiteral("Agent tab") && footer->run_doing()->text().startsWith(QStringLiteral("answered in 7:03")) && !footer->stop_button()->isVisible(),
		   "just answered: where, and how it ended");
	render(window, root, "answered");
	QElapsedTimer wait;
	wait.start();
	while (footer->run_where()->isVisible() && wait.elapsed() < 2000) {
		QApplication::processEvents();
	}
	expect(!footer->run_where()->isVisible() && pickerAt() == idleAt, "then idle, the picker where it was");

	// Setup: the picker says what is missing, and Agent settings… leads on.
	footer->present_setup(QStringLiteral("not signed in"));
	settle();
	expect(picker->full_text() == QStringLiteral("Claude Code · not signed in") && picker->attention() == QStringLiteral("not signed in") && footer->settings_button()->isVisible() && footer->settings_button()->text() == QStringLiteral("Agent settings…"),
		   "setup: the picker names what is missing, and Agent settings… shows");
	expect(picker->width() >= picker->sizeHint().width(), "the picker keeps its whole words: " + std::to_string(picker->width()) + " of " + std::to_string(picker->sizeHint().width()));
	footer->settings_button()->click();
	expect(settingsAsked == 1, "Agent settings… asks for Settings");
	// Owner note on the footer look ("Why is it red?"): a failed check is
	// drawn in the failed check's colour; an agent not checked yet is quiet.
	expect(!picker->attention_failed(), "a need given without a failed check is drawn quiet");
	fitsStatusLine("setup");
	render(window, root, "needs-setup");
	footer->present_setup(QStringLiteral("check failed"), true);
	settle();
	expect(picker->attention_failed(), "a failed check keeps the failed check's colour");
	render(window, root, "check-failed");
	footer->present_setup({ });
	settle();
	expect(!footer->settings_button()->isVisible() && picker->full_text().startsWith(QStringLiteral("Claude Code · Opus 5.5")), "set up again: the picker as before");

	// [[BPR-2007]], RFC-BPR-0104 AC05, AC09 as amended 2026-11-11 (owner look
	// e97c6a3d). Under the model and effort, two toggles for this pull
	// request; every explanation is a tooltip, and no line explains.
	auto toggled          = std::string{ };
	auto opened           = 0;
	source->ToggleScratch = [&toggled](const std::uint64_t aProfile, const bool aOn) { toggled += std::to_string(aProfile) + (aOn ? ":on;" : ":off;"); };
	source->ToggleBuilds  = [&toggled](const std::uint64_t aProfile, const bool aOn) { toggled += std::to_string(aProfile) + (aOn ? ":build;" : ":nobuild;"); };
	source->OpenScratch   = [&opened](const std::uint64_t) { ++opened; };
	const auto find       = [&](const char* aName) -> QAction* {
		for (auto* const item : picker->menu()->actions()) {
			if (item->objectName() == QString::fromLatin1(aName)) {
				return item;
			}
		}
		return nullptr;
	};
	{
		emit        picker->menu()->aboutToShow();
		auto* const scratch = find("agentRunSettingsScratch");
		auto* const builds  = find("agentRunSettingsBuilds");
		auto* const open    = find("agentRunSettingsOpenScratch");
		expect(scratch != nullptr && scratch->text() == QStringLiteral("Use scratch folder") && scratch->isCheckable() && scratch->isChecked() && scratch->isEnabled(), "Use scratch folder is checked while on");
		expect(scratch->toolTip().contains(QStringLiteral("permission rule")) && !scratch->toolTip().contains(QStringLiteral("sandbox")), "its tooltip: Claude's grant is never called a sandbox");
		expect(builds != nullptr && builds->text() == QStringLiteral("Allow build and run tests") && builds->isCheckable() && !builds->isChecked() && builds->isEnabled(), "Allow build and run tests, off");
		expect(picker->menu()->toolTipsVisible(), "the menu shows its tooltips");
		for (auto* const item : picker->menu()->actions()) {
			expect(item->isEnabled() || item->isSeparator() || item == builds || item == scratch, "no disabled explainer line in the menu: " + item->text().toStdString());
			expect(!item->text().contains(QStringLiteral("/model")) && !item->text().contains(QStringLiteral(" runs ")), "no /model line and no runs line");
		}
		expect(picker->menu()->findChild<QMenu*>(QStringLiteral("agentRunSettingsModels"))->menuAction()->toolTip().contains(QStringLiteral("/model")), "the /model hint is the Model menu's tooltip");
		expect(picker->menu()->findChild<QMenu*>(QStringLiteral("agentRunSettingsEfforts"))->menuAction()->toolTip().isEmpty() || !picker->menu()->findChild<QMenu*>(QStringLiteral("agentRunSettingsEfforts"))->menuAction()->toolTip().contains(QStringLiteral("/effort")),
			   "no /effort hint where it was not said to be true");
		auto actions = picker->menu()->actions();
		expect(actions.indexOf(scratch) > actions.indexOf(picker->menu()->findChild<QMenu*>(QStringLiteral("agentRunSettingsEfforts"))->menuAction()), "the toggles sit under the model and effort");
		expect(open != nullptr, "Open scratch folder once the session has one");
		// [[BPR-2007]]. For the owner's look: the menu with the toggles, the
		// agent's sheet with its two settings, and the question.
		if (!root.empty()) {
			const auto native = qEnvironmentVariable("BPR_NATIVE_LOOK") == QStringLiteral("1");
			const auto scheme = native ? qEnvironmentVariable("BPR_NATIVE_LOOK_SCHEME", QStringLiteral("light")) : QStringLiteral("offscreen");
			if (native) {
				QGuiApplication::styleHints()->setColorScheme(scheme == QStringLiteral("dark") ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
				settle();
			}
			picker->menu()->adjustSize();
			expect(picker->menu()->grab().save(QString::fromStdString(root) + QStringLiteral("/grant-menu-") + scheme + QStringLiteral(".png")), "menu render saved");
			auto codexEntry           = core::preset_agent_entry(core::setup_agent::codex, core::codex_protocol_choice::app_server, "/opt/homebrew/bin/codex");
			codexEntry.Id             = 2U;
			codexEntry.BuildsAndTests = true;
			auto sheet                = qt::agent_entry_dialog{ codexEntry, &window };
			sheet.adjustSize();
			expect(sheet.grab().save(QString::fromStdString(root) + QStringLiteral("/agent-sheet-") + scheme + QStringLiteral(".png")), "sheet render saved");
			const auto question = qt::make_build_question(&window);
			question->adjustSize();
			expect(question->grab().save(QString::fromStdString(root) + QStringLiteral("/build-question-") + scheme + QStringLiteral(".png")), "question render saved");
		}
		open->trigger();
		scratch->trigger();
		expect(toggled == "1:off;" && opened == 1, "unchecking turns it off for this pull request and agent; Open opens it");
	}
	{
		emit picker->menu()->aboutToShow();
		find("agentRunSettingsBuilds")->trigger();
		expect(toggled == "1:off;1:build;", "checking Allow build and run tests turns builds on for this pull request and agent");
	}
	presentGrant(claude, { .Program = core::agent_program::claude, .ScratchChoice = false });
	source->present({ claude, codex });
	settle();
	{
		emit picker->menu()->aboutToShow();
		expect(!find("agentRunSettingsScratch")->isChecked() && find("agentRunSettingsScratch")->toolTip().contains(QStringLiteral("its own settings allow")), "off: unchecked, and its tooltip says what still applies");
	}
	// Review finding 4: a full folder is named full; a grant the launch will
	// not carry reads unavailable, never on.
	presentGrant(claude, { .Program = core::agent_program::claude, .ScratchFull = true });
	source->present({ claude, codex });
	settle();
	{
		emit picker->menu()->aboutToShow();
		expect(find("agentRunSettingsScratch")->text() == QStringLiteral("Use scratch folder (full)") && find("agentRunSettingsScratch")->toolTip().contains(QStringLiteral("256 MiB")), "full: named full, with its limit");
	}
	presentGrant(claude, { .Program = core::agent_program::claude, .ScratchPlace = false });
	source->present({ claude, codex });
	settle();
	{
		emit picker->menu()->aboutToShow();
		expect(!find("agentRunSettingsScratch")->isChecked() && !find("agentRunSettingsScratch")->isEnabled(), "no place for a folder: unchecked and unavailable");
	}
	presentGrant(claude, { .Program = core::agent_program::claude });
	source->present({ claude, codex });
	settle();

	// One choice: the picker's menu chooses the agent every feature uses.
	emit picker->menu()->aboutToShow();
	for (auto* const item : picker->menu()->actions()) {
		if (item->objectName() == QStringLiteral("agentRunSettingsAgent") && item->text() == QStringLiteral("Codex")) {
			// The choice rebuilds the menu, so nothing of it is read after.
			item->trigger();
			break;
		}
	}
	settle();
	expect(chosen == 2U && picker->full_text().startsWith(QStringLiteral("Codex")), "choosing in the footer chooses the agent");
	emit picker->menu()->aboutToShow();
	expect(find("agentRunSettingsBuilds")->isChecked() && find("agentRunSettingsBuilds")->toolTip().contains(QStringLiteral("Codex's sandbox holds")), "Codex allowed to build: checked, and its tooltip says Codex's sandbox holds it");

	// [[BPR-2365]]. A saved Codex entry is asking even before dispatch.
	{
		auto catalogAsks     = std::vector<std::uint64_t>{ };
		source->Catalog      = [&catalogAsks](const std::uint64_t aProfile) { catalogAsks.push_back(aProfile); };
		const auto modelMenu = [picker] {
			for (auto* const action : picker->menu()->actions()) {
				if (auto* const submenu = action->menu(); submenu != nullptr && submenu->objectName() == QStringLiteral("agentRunSettingsModels")) {
					return submenu;
				}
			}
			return static_cast<QMenu*>(nullptr);
		};
		const auto modelAction = [&modelMenu](const QString& aText) -> QAction* {
			auto* const models = modelMenu();
			expect(models != nullptr, "Codex has a Model menu");
			for (auto* const action : models->actions()) {
				if (action->text() == aText) {
					return action;
				}
			}
			return nullptr;
		};
		codex.Models.clear();
		codex.Listing = qt::agent_model_listing::asking;
		source->present({ claude, codex });
		const auto* const asking = modelAction(QStringLiteral("Asking Codex for its models…"));
		expect(asking != nullptr && !asking->isEnabled() && catalogAsks.empty(), "before dispatch, the Model menu already says it is asking");
		codex.Listing = qt::agent_model_listing::failed;
		source->present({ claude, codex });
		const auto* const failed = modelAction(QStringLiteral("Codex did not list its models."));
		auto* const       again  = modelAction(QStringLiteral("Ask again"));
		expect(failed != nullptr && !failed->isEnabled() && again != nullptr && again->isEnabled() && modelAction(QStringLiteral("Other…")) != nullptr,
			   "the failed list says so and offers retry and a custom model");
		emit modelMenu() -> aboutToShow();
		settle();
		expect(catalogAsks == std::vector<std::uint64_t>{ codex.Profile }, "opening the failed Model menu asks the host to retry");
		again->trigger();
		expect(catalogAsks == std::vector<std::uint64_t>{ codex.Profile, codex.Profile }, "Ask again dispatches for the same agent");
		codex.Listing = qt::agent_model_listing::ready;
		codex.Models.emplace_back("fixture-model", QStringLiteral("Fixture Model"));
		source->present({ claude, codex });
		expect(modelAction(QStringLiteral("Fixture Model")) != nullptr && modelAction(QStringLiteral("Ask again")) == nullptr,
			   "a successful response fills the menu and replaces the failure");
		source->Catalog = { };
	}

	// RFC-BPR-0126 AC09 ([[BPR-2151]], owner Q10/AC09): one Stop all beside
	// the picker, shown while any turn runs or any message is queued; it
	// stops every run and asks the window to pause every queue.
	{
		auto stoppedAll = std::string{ };
		auto pausedAll  = 0;
		footer->set_stop_all_dispatch([&pausedAll] { ++pausedAll; });
		footer->present_run(qt::agent_footer_place::agent_tab, std::nullopt);
		footer->present_run(qt::agent_footer_place::tour_chat, std::nullopt);
		footer->present_run(qt::agent_footer_place::draft_tour, std::nullopt);
		footer->present_queued(0U);
		settle();
		expect(footer->stop_all_button() != nullptr && !footer->stop_all_button()->isVisible(), "Stop all hides while nothing runs and nothing waits");
		footer->present_queued(2U);
		settle();
		expect(footer->stop_all_button()->isVisible() && footer->stop_all_button()->accessibleName() == QStringLiteral("Stop all"), "a queued message shows Stop all, named");
		auto started2 = QElapsedTimer{ };
		started2.start();
		footer->present_run(qt::agent_footer_place::agent_tab, qt::agent_footer_run{ .Status = status(qt::agent_run_stage::thinking, waiting_on_helpers()), .Started = started2, .Stop = [&stoppedAll] { stoppedAll += "agent;"; } });
		footer->present_run(qt::agent_footer_place::tour_chat, qt::agent_footer_run{ .Status = status(qt::agent_run_stage::thinking, waiting_on_helpers()), .Started = started2, .Stop = [&stoppedAll] { stoppedAll += "tour;"; } });
		settle();
		expect(footer->stop_all_button()->isVisible() && footer->stop_all_button()->focusPolicy() != Qt::NoFocus, "and so does a running turn; it takes keyboard focus");
		footer->stop_all_button()->click();
		expect(stoppedAll == "agent;tour;" && pausedAll == 1, "it stops every run and pauses every queue: " + stoppedAll);
		footer->present_run(qt::agent_footer_place::agent_tab, std::nullopt);
		footer->present_run(qt::agent_footer_place::tour_chat, std::nullopt);
		footer->present_queued(0U);
		settle();
	}
	// Look ask-v005 (owner, 2026-11-14: "I don't know why it says setup
	// agent on launch if the agent is already set up"): the window shows its
	// footer before the agents are known, so the picker is hidden and the
	// footer offers Set up an agent…; once the agent is known the picker shows,
	// and that offer must go.
	{
		qt::agent_launch_panel laterPanel;
		laterPanel.offer_profiles(profiles);
		laterPanel.profile_selector()->setCurrentIndex(laterPanel.profile_selector()->findData(QVariant::fromValue<qulonglong>(1U)));
		auto        later = std::make_shared<qt::agent_run_settings_source>(laterPanel);
		QMainWindow launch;
		auto* const early = new qt::agent_footer{ later, &launch };
		launch.statusBar()->addPermanentWidget(early);
		launch.resize(1100, 200);
		launch.show();
		settle();
		expect(early->settings_button()->isVisible() && early->settings_button()->text() == QStringLiteral("Set up an agent…"), "before the agents are known: Set up an agent…");
		later->present({ claude });
		settle();
		expect(early->picker()->isVisible() && !early->settings_button()->isVisible(), "once the agent is known the picker shows and Set up an agent… goes");
	}
	// [[BPR-2438]], RFC-BPR-0132 AC04: the Agent tab's scope line and the
	// footer picker tooltip name the current web search value before the first
	// send (and describe own configuration as "the agent's own settings decide").
	{
		qt::agent_launch_panel scopePanel;
		const auto             scopeProfiles = std::array{
			core::agent_profile{ .Id = core::agent_profile_id{ 1U }, .DisplayName = "Claude Code" },
			core::agent_profile{ .Id = core::agent_profile_id{ 2U }, .DisplayName = "Codex" },
			core::agent_profile{ .Id = core::agent_profile_id{ 3U }, .DisplayName = "Antigravity CLI" },
			core::agent_profile{ .Id = core::agent_profile_id{ 4U }, .DisplayName = "Plain harness" },
		};
		scopePanel.offer_profiles(scopeProfiles);
		auto scopeSource = std::make_shared<qt::agent_run_settings_source>(scopePanel);
		auto scopePicker = qt::agent_run_settings_picker{ scopeSource };
		auto tab         = qt::agent_tab_view{ scopeSource };
		tab.present_run(qt::agent_tab_run{ .Offered = 4U }, qt::agent_tab_run_change::agent);
		tab.show();
		settle();

		auto claudeSearch             = claude;
		claudeSearch.Profile          = 1U;
		claudeSearch.WebSearchApplies = true;
		claudeSearch.WebSearch        = core::agent_web_search::search_only;

		auto codexOwn             = codex;
		codexOwn.Profile          = 2U;
		codexOwn.WebSearchApplies = true;
		codexOwn.WebSearch        = core::agent_web_search::own;

		auto agyUnqualified             = qt::agent_run_settings{ };
		agyUnqualified.Profile          = 3U;
		agyUnqualified.Agent            = QStringLiteral("Antigravity CLI");
		agyUnqualified.ReviewScoped     = true;
		agyUnqualified.ScopePlatform    = core::agent_host_platform::macos_arm64;
		agyUnqualified.ScopeQualified   = { core::antigravity_qualification{
			.Platform          = core::agent_host_platform::macos_arm64,
			.Scope             = core::agent_review_scope::review_context,
			.Versions          = { "1.5.20" },
			.LaunchArguments   = { "--include-default-customizations=false", "--sandbox", "--agent=bpr-review" },
			.OwnSettingsFolder = true,
			.WebSearch         = core::agent_web_search::off,
		} };
		agyUnqualified.WebSearchApplies = true;
		agyUnqualified.WebSearch        = core::agent_web_search::search_only;

		auto harness             = qt::agent_run_settings{ };
		harness.Profile          = 4U;
		harness.Agent            = QStringLiteral("Plain harness");
		harness.WebSearchApplies = false;

		const auto select = [&](const std::uint64_t aId) {
			scopePanel.profile_selector()->setCurrentIndex(scopePanel.profile_selector()->findData(QVariant::fromValue<qulonglong>(aId)));
			tab.refresh();
			settle();
		};
		tab.present_run_settings({ claudeSearch, codexOwn, agyUnqualified, harness });
		select(1U);
		expect(scopePicker.toolTip().contains(QStringLiteral("Web search: search only")), "footer tooltip names Search only for Claude");
		expect(tab.review_scope_notice()->isVisible() && tab.review_scope_notice()->text().contains(QStringLiteral("Web search: search only."))
				   && tab.review_scope_notice()->property("webSearch").toString() == QStringLiteral("search_only"),
			   "Agent tab scope line names Search only before first send");

		select(2U);
		expect(scopePicker.toolTip().contains(QStringLiteral("Web search: the agent's own settings decide")), "footer tooltip describes own configuration for Codex");
		expect(tab.review_scope_notice()->isVisible() && tab.review_scope_notice()->text().contains(QStringLiteral("the agent's own settings decide"))
				   && tab.review_scope_notice()->property("webSearch").toString() == QStringLiteral("own"),
			   "Agent tab scope line describes own configuration before first send");

		select(3U);
		expect(scopePicker.toolTip().contains(QStringLiteral("Web search: search only")), "footer tooltip names Search only for Antigravity");
		expect(tab.review_scope_notice()->isVisible() && tab.review_scope_notice()->text().contains(QStringLiteral("isn't qualified for web search"))
				   && tab.review_scope_notice()->text().contains(QStringLiteral("Web search: search only."))
				   && tab.review_scope_notice()->property("scopeRefusal").toString() == QStringLiteral("not_qualified"),
			   "Antigravity Search only without a search qualification record says so before first send");

		agyUnqualified.WebSearch = core::agent_web_search::off;
		tab.present_run_settings({ claudeSearch, codexOwn, agyUnqualified, harness });
		settle();
		expect(scopePicker.toolTip().contains(QStringLiteral("Web search: off")), "footer tooltip names Off for Antigravity");
		expect(tab.review_scope_notice()->isVisible() && tab.review_scope_notice()->text().contains(QStringLiteral("Review context only"))
				   && tab.review_scope_notice()->text().contains(QStringLiteral("Web search: off."))
				   && tab.review_scope_notice()->property("reviewScope").toString() == QStringLiteral("review_context"),
			   "Antigravity Off shows qualified Review context only with Web search: off");
		expect(tab.review_scope_notice()->property("launchStanding").toString().isEmpty(), "with no standing given, the line says none");

		// RFC-BPR-0134 AC16 ([[BPR-2488]]). The scope line says whether the
		// launch is the qualified one.
		agyUnqualified.ScopeStanding         = core::antigravity_launch_standing::qualified;
		agyUnqualified.ScopeQualifiedVersion = QStringLiteral("1.5.20");
		tab.present_run_settings({ claudeSearch, codexOwn, agyUnqualified, harness });
		settle();
		expect(tab.review_scope_notice()->text().contains(QStringLiteral("The qualified launch for 1.5.20."))
				   && tab.review_scope_notice()->property("launchStanding").toString() == QStringLiteral("qualified"),
			   "a qualified launch is said on the scope line");
		agyUnqualified.ScopeStanding = core::antigravity_launch_standing::not_qualified_as_written;
		tab.present_run_settings({ claudeSearch, codexOwn, agyUnqualified, harness });
		settle();
		expect(tab.review_scope_notice()->text().contains(QStringLiteral("not qualified as written")) && tab.review_scope_notice()->text().contains(QStringLiteral("checked each time it starts"))
				   && tab.review_scope_notice()->property("launchStanding").toString() == QStringLiteral("not-qualified-as-written"),
			   "a launch written another way, or a custom agent's, is said as not qualified as written");

		select(4U);
		expect(!scopePicker.toolTip().contains(QStringLiteral("Web search:")), "plain-text harness omits web search line from tooltip");
		expect(!tab.review_scope_notice()->isVisible(), "plain-text harness hides scope line");
	}
	std::cout << "agent-footer:pass\n";
	return EXIT_SUCCESS;
}
