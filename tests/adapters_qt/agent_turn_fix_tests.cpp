/// \file
/// \brief RFC-BPR-0134 ([[BPR-2485]], AC09, AC10). The failure card of an
/// added agent's run whose cause is its launch: the Fix row names the
/// setting, Try this fix asks again with it once, a run that answers offers
/// Keep this fix, and a failure with no shape remedy offers no Fix and says
/// so. The launch report is copied without the reviewer's own arguments
/// unless asked.

#include "bpr/application/agent_launch.hpp"
#include "bpr/application/agent_workspace.hpp"
#include "bpr/application/launch_options.hpp"
#include "bpr/core/agent_entry.hpp"
#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/agent_tab_run.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/text_zoom.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QTabWidget>

#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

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

	const auto work_claude = core::entry_profile_id(core::agent_protocol::claude_stream_json, 1U);

	void open_review(qt::workbench_window& aWindow)
	{
		aWindow.resize(1'440, 900);
		aWindow.show();
		auto opened   = application::workbench_projection{ };
		auto commands = core::workbench_command_delta{ };
		for (std::size_t index = 0U; index < core::workbench_command_count; ++index) {
			commands.Commands[index] = { .Id = static_cast<core::workbench_command_id>(index), .Enabled = true, .DisabledReason = core::workbench_reason_code::none };
		}
		opened.Commands = commands;
		opened.Drawers  = core::workbench_drawer_delta{ .Files = core::workbench_drawer_state::expanded, .Conversations = core::workbench_drawer_state::expanded };
		opened.Layout   = application::workbench_layout_delta{ .FilesWidth = 260U, .ConversationsWidth = 280U };
		aWindow.publish(opened);
		settle();
		aWindow.choose_modality(qt::review_modality::review);
		settle();
		aWindow.tray_tabs()->setCurrentIndex(2);
		auto profile        = core::agent_profile{ };
		profile.Id          = work_claude;
		profile.DisplayName = "Work Claude";
		profile.Executable  = "/usr/local/bin/work-claude";
		profile.Protocol    = core::agent_protocol::claude_stream_json;
		aWindow.agent_panel()->offer_profiles(std::vector{ profile });
		settle();
		auto* const selector = aWindow.agent_panel()->profile_selector();
		selector->setCurrentIndex(selector->findData(QVariant::fromValue<qulonglong>(profile.Id.value())));
		expect(selector->currentData().toULongLong() == profile.Id.value(), "Work Claude is the agent asked");
		settle();
		aWindow.agent_tab()->refresh();
		settle();
	}

	/// One turn that ends with `aResult`.
	void run_turn(qt::workbench_window& aWindow, const std::uint64_t aGeneration, application::agent_run_result aResult)
	{
		auto identity                 = application::agent_invocation_projection_identity{ };
		identity.ApplicationSession   = core::application_session_id{ 1U };
		identity.Session.Id           = core::agent_session_id{ 40U + aGeneration };
		identity.InvocationGeneration = aGeneration;
		aWindow.agent_panel()->admit(identity);
		aWindow.agent_panel()->start(identity, application::prepared_workspace{ .Path = "/tmp/workspace" });
		if (aResult.Outcome == application::agent_run_outcome::success) {
			aWindow.agent_panel()->stream(identity, application::agent_stream_event{ .Session = identity.Session.Id, .Sequence = 1U, .Text = "Here is the answer." });
		}
		aResult.Session = identity.Session.Id;
		aWindow.agent_panel()->finish(identity, aResult);
		settle();
	}

	template <typename T>
	[[nodiscard]] auto shown(const QWidget* aBox, const QString& aName) -> T*
	{
		auto* const found = aBox == nullptr ? nullptr : aBox->findChild<T*>(aName);
		return found != nullptr && found->isVisibleTo(aBox->window()) ? found : nullptr;
	}

	void test_the_fix_row_tries_and_keeps_a_fix()
	{
		qt::workbench_window window;
		open_review(window);
		auto* const tab     = window.agent_tab();
		auto        offered = std::vector<core::launch_remedy>{ core::launch_remedy::rules_before_print };
		auto        tried   = std::optional<core::launch_remedy>{ };
		auto        kept    = std::optional<core::launch_remedy>{ };
		auto        opened  = 0;
		auto        own     = std::optional<bool>{ };
		tab->set_fix_intents({ .Remedies          = [&offered](core::agent_profile_id, core::launch_failure) { return offered; },
							   .TryFix            = [&tried](core::agent_profile_id, const core::launch_remedy aRemedy) { tried = aRemedy; },
							   .KeepFix           = [&kept](core::agent_profile_id, const core::launch_remedy aRemedy) {
								   kept = aRemedy;
								   return true; },
							   .OpenLaunchOptions = [&opened](core::agent_profile_id) { ++opened; },
							   .LaunchReport      = [&own](core::agent_profile_id, const application::launch_report_facts&, const bool aOwn) {
								   own = aOwn;
								   return QStringLiteral("launch report"); } });

		// [[BPR-2142]]: the launcher took the question into an open list.
		auto failed          = application::agent_run_result{ };
		failed.Outcome       = application::agent_run_outcome::nonzero_exit;
		failed.ExitCode      = 1;
		failed.StandardError = "Error: Input must be provided either through stdin or as a prompt argument";
		run_turn(window, 1U, failed);
		expect(tab->turn_count() == 1U, "the failed turn settles");
		auto* const box = tab->turn_fix(0U);
		expect(box != nullptr && box->isVisibleTo(&window), "a launch failure of an added agent shows the fix box");
		auto* const setting = shown<QLabel>(box, QStringLiteral("agentTurnFixSetting"));
		auto* const tryFix  = shown<QPushButton>(box, QStringLiteral("agentTurnTryFix"));
		expect(setting != nullptr && setting->text().contains(QStringLiteral("Fix")) && tryFix != nullptr && tryFix->isEnabled(), "the Fix row names the setting with Try this fix");
		auto* const options = shown<QPushButton>(box, QStringLiteral("agentTurnOpenLaunchOptions"));
		auto* const copy    = shown<QPushButton>(box, QStringLiteral("agentTurnCopyLaunchReport"));
		auto* const include = shown<QCheckBox>(box, QStringLiteral("agentTurnReportOwnArguments"));
		expect(options != nullptr && copy != nullptr && include != nullptr, "Open Launch Options, Copy launch report and the opt-in stay");
		auto* const scroll = tab->findChild<QScrollArea*>(QStringLiteral("agentConversationScroll"));
		expect(scroll != nullptr && scroll->widget() != nullptr, "the Agent tab has its transcript");
		const auto fits = [&] {
			return window.conversations_drawer()->width() == 280 && scroll->horizontalScrollBar()->maximum() == 0 && scroll->widget()->width() <= scroll->viewport()->width()
				&& box->rect().contains(options->geometry()) && box->rect().contains(copy->geometry()) && box->rect().contains(include->geometry());
		};
		expect(fits(), "the launch fix and report controls fit the narrow drawer");
		expect(qt::set_text_zoom(window, 200U), "the conversation text zooms");
		settle();
		expect(fits(), "the launch fix and report controls fit with text at 200%");
		expect(qt::set_text_zoom(window, core::actual_text_zoom_percent), "the conversation returns to actual size");
		settle();
		expect(!include->isChecked(), "including arguments is off by default");
		copy->click();
		expect(own == false && QGuiApplication::clipboard()->text() == QStringLiteral("launch report"), "AC10: the report leaves the reviewer's own arguments out unless asked");
		include->click();
		copy->click();
		expect(own == true, "AC10: explicitly including arguments reaches the report intent");
		options->click();
		expect(opened == 1, "Open Launch Options asks for the agent's editor");

		tryFix->click();
		settle();
		expect(tried == core::launch_remedy::rules_before_print, "AC09: Try this fix asks for one run with the edit");

		// The question asked again answers.
		auto answered    = application::agent_run_result{ };
		answered.Outcome = application::agent_run_outcome::success;
		run_turn(window, 2U, answered);
		const auto last = tab->turn_count() - 1U;
		auto*      keep = shown<QPushButton>(tab->turn_fix(last), QStringLiteral("agentTurnKeepFix"));
		expect(last >= 1U && keep != nullptr && shown<QLabel>(tab->turn_fix(last), QStringLiteral("agentTurnFixWorked")) != nullptr, "a tried run that answers offers Keep this fix");
		keep->click();
		settle();
		expect(kept == core::launch_remedy::rules_before_print && shown<QLabel>(tab->turn_fix(last), QStringLiteral("agentTurnFixKept")) != nullptr, "AC09: Keep this fix saves the edit and says so");

		// AC10: a failure with no shape remedy offers no Fix and says so.
		offered = { core::launch_remedy::workspace_option };
		run_turn(window, 3U, failed);
		auto* const none = tab->turn_fix(tab->turn_count() - 1U);
		expect(shown<QPushButton>(none, QStringLiteral("agentTurnTryFix")) == nullptr && shown<QLabel>(none, QStringLiteral("agentTurnNoFix")) != nullptr
				   && shown<QPushButton>(none, QStringLiteral("agentTurnOpenLaunchOptions")) != nullptr,
			   "no edit: no Fix row, plain words, the buttons remain");

		// [[BPR-2495]]: Antigravity's check at start refused a start whose
		// folder was not used, on a command line that already puts it first:
		// no edit, and the card says why.
		offered                 = { };
		auto refused            = application::agent_run_result{ };
		refused.Outcome         = application::agent_run_outcome::protocol_failure;
		refused.ProtocolFailure = application::agent_protocol_failure::start_refused;
		refused.StartRefusal    = core::antigravity_start_refusal::folder_not_used;
		refused.RefusalReason   = std::string{ core::antigravity_start_refusal_words(core::antigravity_start_refusal::folder_not_used) };
		expect(application::launch_failure_of(refused) == core::launch_failure::antigravity_folder_not_used, "the check at start reads as the table's fact");
		run_turn(window, 4U, refused);
		auto* const start = tab->turn_fix(tab->turn_count() - 1U);
		auto* const words = shown<QLabel>(start, QStringLiteral("agentTurnNoFix"));
		expect(shown<QPushButton>(start, QStringLiteral("agentTurnTryFix")) == nullptr && words != nullptr && words->text().contains(QStringLiteral("does not pass the folder on, or cannot reach it")),
			   "a refused start with no move left says its launcher does not pass the folder on");
		window.hide();
	}
} // namespace

auto main(int argc, char** argv) -> int
{
	auto application = QApplication{ argc, argv };
	test_the_fix_row_tries_and_keeps_a_fix();
	std::cout << "agent-turn-fix:pass\n";
	return EXIT_SUCCESS;
}
