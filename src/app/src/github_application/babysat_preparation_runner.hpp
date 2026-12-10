#ifndef BPR_APP_GITHUB_APPLICATION_BABYSAT_PREPARATION_RUNNER_HPP
#define BPR_APP_GITHUB_APPLICATION_BABYSAT_PREPARATION_RUNNER_HPP
#if defined(BPR_AGENT_INTEGRATIONS)
	#include "bpr/application/babysitting_host.hpp"
	#include "bpr/application/diagnostic_log_port.hpp"
	#include "bpr/application/epoch_application_host.hpp"
	#include "bpr/application/github_application_host.hpp"
	#include "bpr/application/github_epoch_handoff.hpp"
	#include "bpr/application/github_provider_port.hpp"
	#include "bpr/application/github_window_read_host.hpp"
	#include "bpr/application/insights_host.hpp"
	#include "bpr/application/native_agent_session.hpp"
	#include "bpr/application/port.hpp"
	#include "bpr/application/profile_epoch_actor_registry.hpp"
	#include "bpr/core/agent_entry.hpp"
	#include "bpr/core/agent_profile.hpp"
	#include "bpr/core/babysitting.hpp"
	#include "bpr/core/review_preparation.hpp"
	#include "github_application/review_agent_stack.hpp"

	#include <cstdint>
	#include <filesystem>
	#include <functional>
	#include <memory>
	#include <mutex>
	#include <optional>
	#include <string>
	#include <vector>

/// \file
/// \brief RFC-BPR-0141 ([[BPR-2562]]). The production preparation port: a
/// preparation run launched with no window, as the pressed control of its
/// kind.
namespace bpr::app {
	/// \brief The agent babysitting would run, as a window composed its
	/// setup: the stack's seed (without a review's stores, which the runner
	/// names per pull request), the agent's entry and the settings a press
	/// would ask with.
	struct babysat_preparation_agent_context
	{
		review_agent_stack_seed   Seed;
		core::agent_entry         Entry;
		core::agent_profile_id    Profile;
		core::agent_setting_facts Requested;
	};

	/// \brief The profile's ports and lanes a run is composed on; all outlive
	/// the runner.
	struct babysat_preparation_runner_ports
	{
		application::github_application_host&             Host;
		application::github_pull_request_port&            Reads;
		application::decision_executor&                   DecisionLane;
		application::profile_epoch_actor_registry&        Actors;
		application::epoch_catalog_port&                  Catalogs;
		application::epoch_entropy_port&                  Entropy;
		application::epoch_clock_port&                    Clock;
		application::effect_executor&                     EpochEffects;
		application::effect_executor&                     AgentEffects;
		application::effect_executor&                     LedgerEffects;
		std::mutex&                                       LedgerFile;
		std::filesystem::path                             WorkspaceParent;
		std::filesystem::path                             ApplicationDataRoot;
		application::native_agent_session_store_port*     NativeSessions = nullptr;
		std::shared_ptr<application::diagnostic_log_port> Log;
		std::shared_ptr<application::insights_observer>   Insights;
		core::bpr_profile_id                              Profile;
	};

	/// \brief What the runner reads of the profile when a run is asked for.
	struct babysat_preparation_runner_sources
	{
		/// The profile's ports, or none while it has not composed them yet.
		std::function<std::optional<babysat_preparation_runner_ports>()> Ports;
		/// The agent a window last composed for babysitting; none without one.
		std::function<std::optional<babysat_preparation_agent_context>()> Agent;
		/// The profile's saved prompts and their switches.
		std::function<core::writing_hook_settings()> Hooks;
		/// The babysat pull request as babysitting holds it now.
		std::function<std::optional<core::babysat_pull_request>(const core::pull_request_ref&)> Babysat;
	};

	/// \brief Runs What changed and Was this addressed for a reviewed babysat
	/// pull request, read-only and tool-free, as their presses do.
	///
	/// \details One run at a time (the babysitting host admits one). Each run
	/// reads its pull request the review window's way, under the profile's
	/// accepted session and into the same Git cache, composes the pressed
	/// question's material from that read (the change since my returning
	/// point, less the files the update decision found uninteresting; or one
	/// conversation's lines then and now), and launches it as the press's
	/// fresh first answer on a review agent stack of its own, lent the read
	/// in the run's name. The answer goes to the completion and nowhere
	/// else; the run writes to no review store, conversation or GitHub.
	/// Why the check failed and Evaluate feedback are not launched here
	/// ([[BPR-2563]]): they end failed.
	class babysat_preparation_runner final : public application::babysat_preparation_port
	{
	public:
		explicit babysat_preparation_runner(babysat_preparation_runner_sources aSources);
		~babysat_preparation_runner() override;
		babysat_preparation_runner(const babysat_preparation_runner&)                    = delete;
		auto operator=(const babysat_preparation_runner&) -> babysat_preparation_runner& = delete;

		void prepare(application::babysat_preparation_launch aLaunch, application::babysat_preparation_completion aCompletion) override;
		void cancel(std::uint64_t aRun) override;

		void               shutdown();
		[[nodiscard]] auto is_quiescent() const -> bool;
		/// \brief Lets go of runs whose machinery has gone quiet; the profile's
		/// shutdown poll calls it.
		void retry_cleanup();
		/// \brief Where the last run stopped, for a course's diagnostics.
		[[nodiscard]] auto stopped() const -> const std::string&;

		struct job;

	private:
		void reap();

		babysat_preparation_runner_sources Sources;
		std::unique_ptr<job>               Active;
		std::vector<std::unique_ptr<job>>  Retiring;
		std::shared_ptr<bool>              Alive       = std::make_shared<bool>(true);
		std::uint64_t                      LastSession = 0U;
		std::string                        Stopped;
		bool                               Closing = false;
	};
} // namespace bpr::app
#endif
#endif
