#ifndef BPR_TESTS_END_TO_END_AGENT_SETUP_READY_HPP
#define BPR_TESTS_END_TO_END_AGENT_SETUP_READY_HPP

/// \file
/// \brief A course finishes the Agent tab's setup as a person does: waits for
/// a check already running, presses Check when it is offered, presses Check
/// again after a failed one, and stops waiting the moment the setup is ready.
///
/// \details [[BPR-2532]]. The courses carried the same steps with fixed waits
/// that a loaded suite outran (0.5.5 build 151, Windows Release; each passed
/// alone):
///
/// - A Fixture agent session checks by itself. The tour-drafting course gave
///   that check 15 seconds, then opened the setup and waited 20 more for a
///   Check button. Under load the session's check was still running: the
///   setup offers Stop, not Check, while it runs and needs no Check once it
///   passes, so the wait could only time out ("the setup offers Check it
///   works on the fixture agent").
/// - A course that pressed Check waited 45 seconds for Ready and then failed
///   without saying how the check ended ("Check it works passes on the
///   fixture codex"). The status and version runs alone are allowed 15
///   seconds each (`application::agent_status_timeout_milliseconds`), and a
///   run that times out fails the check, which a person answers with Check
///   again.
///
/// Here every wait ends on what the setup shows. A check that fails is
/// printed with its rows and detail and pressed again, at most
/// `agent_setup_check_presses` times in all; one that fails every time is a
/// failure that names its rows. The budget only bounds a setup that never
/// settles, and is above the product's own bounds for the checks it allows.

#include "bpr/application/agent_setup_host.hpp"
#include "bpr/core/agent_setup.hpp"
#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/agent_setup_view.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "public_path_poll.hpp"

#include <QPushButton>
#include <QString>

#include <chrono>
#include <cstdint>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>

namespace bpr::e2e {
	/// \brief Who starts the first Check.
	enum class agent_setup_first_check : std::uint8_t {
		/// The course presses Check once the setup offers it.
		course,
		/// The session checks by itself once its agent is saved (a Fixture
		/// agent session, [[BPR-2177]]); the course presses only Check again.
		session,
	};

	/// \brief The most Check presses a course makes, the first included.
	inline constexpr int agent_setup_check_presses = 3;

	/// \brief How long a setup may take to become ready.
	///
	/// \details Above three checks at the product's own status and version
	/// bounds (15 seconds each), and inside every course's run budget.
	inline constexpr auto agent_setup_budget = std::chrono::milliseconds{ 120'000 };

	[[nodiscard]] inline auto agent_setup_check_state_name(const core::setup_check_state aState) -> std::string_view
	{
		switch (aState) {
		case core::setup_check_state::not_run: return "not_run";
		case core::setup_check_state::running: return "running";
		case core::setup_check_state::passed:  return "passed";
		case core::setup_check_state::failed:  return "failed";
		}
		return "unknown";
	}

	[[nodiscard]] inline auto agent_setup_readiness_name(const qt::agent_setup_readiness aReadiness) -> std::string_view
	{
		switch (aReadiness) {
		case qt::agent_setup_readiness::checking:   return "checking";
		case qt::agent_setup_readiness::unfinished: return "unfinished";
		case qt::agent_setup_readiness::ready:      return "ready";
		}
		return "unknown";
	}

	/// \brief One line naming the setup's state: readiness, step, each row
	/// and why it failed, and the check's bounded detail.
	[[nodiscard]] inline auto agent_setup_facts(const qt::workbench_window& aWindow) -> std::string
	{
		const auto* const tab   = aWindow.agent_tab();
		const auto* const setup = aWindow.agent_setup();
		auto              facts = std::string{ "readiness=" } + std::string{ tab != nullptr ? agent_setup_readiness_name(tab->setup_readiness()) : "absent" };
		if (setup == nullptr) {
			return facts + " setup=absent";
		}
		const auto& shown = setup->projection();
		const auto  row   = [](const core::setup_check& aCheck) {
			auto said = std::string{ agent_setup_check_state_name(aCheck.State) };
			if (aCheck.Failure) {
				said += "(" + std::string{ core::stable_name(*aCheck.Failure) } + ")";
			}
			return said;
		};
		facts += " step=" + std::string{ core::stable_name(shown.Step) };
		facts += " detected=" + std::string{ shown.Detected ? "yes" : "no" };
		facts += " checking=" + std::string{ shown.Checking ? "yes" : "no" };
		facts += " saved_agents=" + std::to_string(shown.Preferences.Agents.size());
		facts += " agent_check=" + row(shown.State.AgentCheck);
		facts += " workspace_check=" + row(shown.State.WorkspaceCheck);
		if (!shown.CheckDetail.empty()) {
			facts += " check_detail=\"" + shown.CheckDetail.substr(0, 400) + "\"";
		}
		if (!shown.WorkspaceDetail.empty()) {
			facts += " workspace_detail=\"" + shown.WorkspaceDetail.substr(0, 400) + "\"";
		}
		return facts;
	}

	/// \brief Brings the Agent tab's setup to ready and leaves the question
	/// showing.
	///
	/// \returns Nothing when the setup is ready; otherwise what the course
	/// reports, ending with `agent_setup_facts`.
	[[nodiscard]] inline auto finish_agent_setup(qt::workbench_window& aWindow, const agent_setup_first_check aFirst, const std::string_view aAgent)
		-> std::optional<std::string>
	{
		aWindow.open_agent_question();
		auto* const tab = aWindow.agent_tab();
		if (tab == nullptr) {
			return std::string{ "the window has no Agent tab" };
		}
		auto presses   = 0;
		auto opened    = false;
		auto exhausted = false;
		// The setup's generation when Check was last pressed: until the setup
		// publishes again, the press has not been taken and is not repeated.
		auto pressed = std::optional<std::uint64_t>{ };
		// The press whose failure has been printed, so each is printed once.
		auto       told  = 0;
		const auto ready = [tab] { return tab->setup_readiness() == qt::agent_setup_readiness::ready; };
		const auto step  = [&] {
			if (ready()) {
				return true;
			}
			auto* const setup = aWindow.agent_setup();
			if (tab->setup_readiness() == qt::agent_setup_readiness::checking || setup == nullptr) {
				return false;
			}
			const auto& shown = setup->projection();
			if (pressed == shown.Generation) {
				return false;
			}
			const auto& agent   = shown.State.AgentCheck;
			const auto& place   = shown.State.WorkspaceCheck;
			const auto  running = shown.Checking || agent.State == core::setup_check_state::running || place.State == core::setup_check_state::running;
			if (running) {
				return false;
			}
			const auto failed = agent.State == core::setup_check_state::failed || place.State == core::setup_check_state::failed;
			const auto notRun = agent.State == core::setup_check_state::not_run && place.State == core::setup_check_state::not_run;
			if (failed && told < presses + 1) {
				told = presses + 1;
				std::cerr << "agent-setup: Check on the " << aAgent << " failed after " << presses << " press(es): " << agent_setup_facts(aWindow) << '\n';
			}
			if (failed && presses >= agent_setup_check_presses) {
				exhausted = true;
				return true;
			}
			// A session's own check starts once its agent is saved.
			const auto press = failed || (notRun && (aFirst == agent_setup_first_check::course || !shown.Preferences.Agents.empty()));
			if (!press) {
				return false;
			}
			if (!opened) {
				aWindow.open_agent_setup();
				opened = true;
			}
			auto* const button = setup->findChild<QPushButton*>(QStringLiteral("agentSetupCheck"));
			if (shown.Step != core::setup_step::check || button == nullptr || !button->isVisible() || !button->isEnabled()) {
				return false;
			}
			pressed = shown.Generation;
			button->click();
			++presses;
			return false;
		};
		const auto settled = wait_until_plain(step, agent_setup_budget);
		if (opened) {
			aWindow.open_agent_question();
		}
		if (settled && !exhausted && ready()) {
			if (presses > 1) {
				std::cerr << "agent-setup: the " << aAgent << " is ready after " << presses << " Check presses\n";
			}
			return std::nullopt;
		}
		const auto why = exhausted ? "Check failed " + std::to_string(presses) + " times on the " + std::string{ aAgent }
								   : "the setup on the " + std::string{ aAgent } + " is not ready after " + std::to_string(agent_setup_budget.count()) + " ms and " + std::to_string(presses) + " Check press(es)";
		return why + ": " + agent_setup_facts(aWindow);
	}
} // namespace bpr::e2e

#endif // BPR_TESTS_END_TO_END_AGENT_SETUP_READY_HPP
