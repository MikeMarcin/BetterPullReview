/// \file
/// \brief [[BPR-2498]]. The Agent tab's Fetch the full head: a question the
/// agent answered from only the pull request's files because what the linked
/// clone lacks was over the per-file limit, or one that stopped for it, offers
/// the fetch on its card; pressing it asks the window, Stop asks it to stop,
/// and the card follows what the clone link host says of the fetch.

#include "bpr/application/agent_launch.hpp"
#include "bpr/application/agent_workspace.hpp"
#include "bpr/core/chat_notice.hpp"
#include "bpr/core/operation_diagnosis.hpp"
#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/agent_tab_run.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <QPushButton>
#include <QTabWidget>

#include <cstdlib>
#include <iostream>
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
		opened.Layout   = application::workbench_layout_delta{ .FilesWidth = 260U, .ConversationsWidth = 520U };
		aWindow.publish(opened);
		settle();
		aWindow.choose_modality(qt::review_modality::review);
		settle();
		aWindow.tray_tabs()->setCurrentIndex(2);
		auto profile        = core::agent_profile{ };
		profile.Id          = core::agent_profile_id{ 7U };
		profile.DisplayName = "Claude Code";
		profile.Executable  = "/usr/local/bin/claude";
		profile.Protocol    = core::agent_protocol::claude_stream_json;
		aWindow.agent_panel()->offer_profiles(std::vector{ profile });
		settle();
		auto* const selector = aWindow.agent_panel()->profile_selector();
		selector->setCurrentIndex(selector->findData(QVariant::fromValue<qulonglong>(profile.Id.value())));
		settle();
		aWindow.agent_tab()->refresh();
		settle();
	}

	[[nodiscard]] auto identity_for(const std::uint64_t aGeneration) -> application::agent_invocation_projection_identity
	{
		auto identity                 = application::agent_invocation_projection_identity{ };
		identity.ApplicationSession   = core::application_session_id{ 1U };
		identity.Session.Id           = core::agent_session_id{ 40U + aGeneration };
		identity.InvocationGeneration = aGeneration;
		return identity;
	}

	/// One turn that answers from a workspace whose delta failed so.
	void answer(qt::workbench_window& aWindow, const std::uint64_t aGeneration, const core::workspace_delta_failure aDelta)
	{
		const auto identity = identity_for(aGeneration);
		aWindow.agent_panel()->admit(identity);
		aWindow.agent_panel()->start(identity, application::prepared_workspace{ .Path = "/tmp/workspace", .Shallow = aDelta != core::workspace_delta_failure::none, .DeltaFailure = aDelta });
		aWindow.agent_panel()->stream(identity, application::agent_stream_event{ .Session = identity.Session.Id, .Sequence = 1U, .Text = "Here is the answer." });
		auto result    = application::agent_run_result{ };
		result.Outcome = application::agent_run_outcome::success;
		result.Session = identity.Session.Id;
		aWindow.agent_panel()->finish(identity, result);
		settle();
	}

	[[nodiscard]] auto banner(const qt::workbench_window& aWindow) -> QWidget*
	{
		auto* const found = aWindow.findChild<QWidget*>(QStringLiteral("agentStateBanner"));
		return found != nullptr && found->isVisibleTo(&aWindow) ? found : nullptr;
	}

	[[nodiscard]] auto first_choice(const qt::workbench_window& aWindow) -> QPushButton*
	{
		auto* const found = aWindow.findChild<QPushButton*>(QStringLiteral("agentStateFirst"));
		return found != nullptr && found->isVisibleTo(&aWindow) ? found : nullptr;
	}

	[[nodiscard]] auto title(const qt::workbench_window& aWindow) -> QString
	{
		auto* const found = aWindow.findChild<QLabel*>(QStringLiteral("agentStateTitle"));
		return found != nullptr ? found->text() : QString{ };
	}

	void test_an_answer_over_the_limit_offers_the_fetch()
	{
		qt::workbench_window window;
		open_review(window);
		auto* const tab     = window.agent_tab();
		auto        fetches = 0;
		auto        stops   = 0;
		tab->set_full_head_intents({ .Fetch = [&fetches] { ++fetches; }, .Stop = [&stops] { ++stops; } });

		// A delta that was used, or failed for another reason, offers nothing.
		answer(window, 1U, core::workspace_delta_failure::connection);
		expect(first_choice(window) == nullptr || first_choice(window)->text() != QStringLiteral("Fetch the full head"), "a connection failure is not repaired by lifting the limit");

		answer(window, 2U, core::workspace_delta_failure::too_large);
		expect(banner(window) != nullptr && title(window) == QStringLiteral("The agent saw only this pull request's files"), "an answer over the limit says what the agent saw");
		auto* const fetch = first_choice(window);
		expect(fetch != nullptr && fetch->text() == QStringLiteral("Fetch the full head") && fetch->isEnabled(), "and offers Fetch the full head");
		fetch->click();
		settle();
		expect(fetches == 1 && stops == 0, "pressing it asks the window for the fetch, once");

		tab->present_full_head(core::full_head_fetch_state::fetching);
		settle();
		auto* const stop = first_choice(window);
		expect(title(window) == QStringLiteral("Fetching the full head") && stop != nullptr && stop->text() == QStringLiteral("Stop fetching"), "while it fetches, the card offers Stop");
		stop->click();
		settle();
		expect(stops == 1 && fetches == 1, "Stop asks the window to stop it");

		tab->present_full_head(core::full_head_fetch_state::failed);
		settle();
		expect(first_choice(window) != nullptr && first_choice(window)->text() == QStringLiteral("Fetch the full head again"), "a failed fetch is offered again");

		// [[BPR-NNNN]]. The fetch goes into the linked clone: a clone another
		// Git command holds a lock in offers it again, and one that cannot
		// take the head offers nothing to press.
		tab->present_full_head(core::full_head_fetch_state::busy);
		settle();
		expect(title(window) == QStringLiteral("Your linked clone is busy") && first_choice(window) != nullptr
				   && first_choice(window)->text() == QStringLiteral("Fetch the full head again"),
			   "a busy clone says so and offers the fetch again");
		first_choice(window)->click();
		settle();
		expect(fetches == 2, "and pressing it asks the window again");
		tab->present_full_head(core::full_head_fetch_state::unsuitable);
		settle();
		expect(title(window) == QStringLiteral("Your linked clone cannot take the head") && first_choice(window) == nullptr,
			   "a clone that cannot take the head says so, with no fetch to press");

		tab->present_full_head(core::full_head_fetch_state::fetched);
		settle();
		expect(banner(window) != nullptr && title(window) == QStringLiteral("The full head is fetched") && first_choice(window) == nullptr, "a fetched head says to ask again");

		// The next question finds the head in the linked clone.
		answer(window, 3U, core::workspace_delta_failure::none);
		expect(banner(window) == nullptr || title(window) != QStringLiteral("The full head is fetched"), "an answer from the whole head offers nothing more");
	}

	void test_a_stop_over_the_limit_offers_the_fetch_in_resends_place()
	{
		qt::workbench_window window;
		open_review(window);
		auto* const tab     = window.agent_tab();
		auto        fetches = 0;
		tab->set_full_head_intents({ .Fetch = [&fetches] { ++fetches; }, .Stop = { } });
		const auto identity = identity_for(9U);
		window.agent_panel()->admit(identity);
		auto stopped            = application::agent_run_result{ };
		stopped.Outcome         = application::agent_run_outcome::workspace_unavailable;
		stopped.WorkspaceReason = application::agent_workspace_unavailable_reason::too_large;
		stopped.Session         = identity.Session.Id;
		window.agent_panel()->finish(identity, stopped);
		settle();
		tab->refresh();
		settle();
		auto* const fetch = first_choice(window);
		expect(banner(window) != nullptr && fetch != nullptr && fetch->text() == QStringLiteral("Fetch the full head"), "a stop over the limit offers the fetch where Resend was");
		fetch->click();
		settle();
		expect(fetches == 1, "and pressing it asks the window");
		tab->present_full_head(core::full_head_fetch_state::fetched);
		settle();
		expect(first_choice(window) != nullptr && first_choice(window)->text() == QStringLiteral("Resend"), "once fetched, Resend is back");
	}
} // namespace

auto main(int aArgc, char** aArgv) -> int
{
	QApplication application{ aArgc, aArgv };
	test_an_answer_over_the_limit_offers_the_fetch();
	test_a_stop_over_the_limit_offers_the_fetch_in_resends_place();
	std::cout << "agent-full-head-fetch:pass\n";
	return EXIT_SUCCESS;
}
