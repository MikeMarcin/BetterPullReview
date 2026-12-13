#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_AGENT_SETUP_HOST_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_AGENT_SETUP_HOST_HPP

#include "bpr/application/agent_launch.hpp"
#include "bpr/application/agent_program_resolution.hpp"
#include "bpr/application/agent_setup_preferences.hpp"
#include "bpr/application/claude_process_wrapper.hpp"
#include "bpr/application/diagnostic_log_port.hpp"
#include "bpr/application/launch_options.hpp"
#include "bpr/application/port.hpp"
#include "bpr/core/agent_entry.hpp"
#include "bpr/core/agent_profile.hpp"
#include "bpr/core/agent_setup.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace bpr::application {
	/// \brief [[BPR-2320]]. What the last step of a settled check ran, so
	/// its result says what was checked.
	enum class agent_check_step : std::uint8_t {
		/// Not known: a result kept from an earlier session.
		unknown,
		/// A popular agent's sign-in status.
		sign_in,
		/// A custom agent's program was looked at; nothing ran.
		program,
		/// A custom agent's own check arguments.
		check_command,
		/// A custom Codex JSONL agent's instructions probe ([[BPR-2305]]).
		instructions_probe,
		/// A custom Claude agent's one short stream JSON turn.
		protocol_probe,
		/// RFC-BPR-0131 ([[BPR-2426]]). Antigravity CLI's version command and
		/// its bounded ACP `initialize` and `session/new`; no prompt.
		acp_session,
	};

	/// \brief What the presentation is given, as values.
	struct agent_setup_projection
	{
		core::agent_setup_state State;
		core::setup_step        Step = core::setup_step::agent;
		/// The Agent step's cards: every agent in the list, then the popular
		/// agents found and not added (`core::agent_setup_choices`).
		std::vector<core::agent_setup_choice> Choices;
		/// The agents a search looked for under the current host's policy;
		/// the none-found state names these.
		std::vector<core::setup_agent> Searched;
		agent_setup_preferences        Preferences;
		/// Detection has run at least once since setup showed.
		bool Detected  = false;
		bool Detecting = false;
		bool Checking  = false;
		/// The chosen preset uses a saved Claude wrapper, whose own status
		/// command reports sign-in for its configured provider.
		bool ChecksWrapper = false;
		/// Only preset Claude/Codex checks actually ask for sign-in status.
		bool ChecksSignIn = true;
		/// Bounded text for Show details after a failed check: the run's
		/// outcome name and its last output.
		std::string CheckDetail;
		/// [[BPR-2500]]. Only a qualified Linux session using a separate
		/// folder needs a login there. Never derived from process output.
		struct login_location
		{
			core::agent_host_platform Platform;
			std::string               Folder;
			auto                      operator<=>(const login_location&) const = default;
		};
		std::optional<login_location> SeparateAntigravityLogin;
		/// The entry whose current Check received a matching working directory.
		std::optional<std::uint32_t> VerifiedWorkingDirectoryEntry;
		/// Bounded, adapter-redacted workspace diagnostic text, local to this
		/// setup window and separate from the agent's output.
		std::string WorkspaceDetail;
		/// [[BPR-2215]] (owner, 0.5.0 build 76). When the running workspace
		/// check started, in `agent_setup_dependencies::SteadyMilliseconds`;
		/// none while none runs. Shown as its running time.
		std::optional<std::int64_t> WorkspaceCheckStartedMs;
		/// Owner look v006. What each added agent's harness said it offers,
		/// by entry id, once asked; an entry being asked is in `Cataloguing`.
		std::map<std::uint32_t, agent_harness_catalog> Catalogs;
		std::vector<std::uint32_t>                     Cataloguing;
		/// [[BPR-2051]]. The added agent a check runs on now, by entry id;
		/// none while no check runs or a check's agent is not in the list.
		std::optional<std::uint32_t> CheckingEntry;
		/// [[BPR-2320]]. The added agent whose result `State.AgentCheck`
		/// shows, by entry id, and what its check ran last. A result names
		/// this entry, never the preferred one or the setup agent's kind.
		std::optional<std::uint32_t> CheckedEntry;
		agent_check_step             CheckStep = agent_check_step::unknown;
		/// [[BPR-2305]]. The custom Codex whose last check found its
		/// developer instructions ignored and the start of the prompt
		/// followed: setup offers to switch its Instructions setting.
		std::optional<std::uint32_t> InstructionsSwitch;
		/// [[BPR-2177]], look ask-v003 ("The footer does not say fixture
		/// agent"). What each popular agent is called where it is named, when
		/// not its plain name: a tests-on build's fixture agent.
		std::map<core::setup_agent, std::string> Names;
		/// [[BPR-2254]]. The saved agent settings could not be read, so
		/// `Preferences` are defaults and not the reviewer's: every surface
		/// that shows agents says so, naming `SettingsFile`, and every change
		/// to them is refused rather than kept only until the app quits.
		bool        SettingsUnreadable = false;
		std::string SettingsFile;
		/// [[BPR-2256]]. No host policy has been observed for the review
		/// being set up. Every row is then refused
		/// (`core::decide_agent_invocation` permits nothing without a policy),
		/// but nothing was decided: the presentation shows the pull request
		/// still loading, not an agent refused. A host starts pending; a
		/// projection built by hand is not.
		bool PolicyPending = false;
		/// [[BPR-2365]]. Failed Codex attempts by entry ID and completion time
		/// in monotonic milliseconds, used to bound menu-driven retries.
		std::map<std::uint32_t, std::int64_t> CatalogFailures;
		/// Raised by every published change.
		std::uint64_t Generation = 0U;

		auto operator<=>(const agent_setup_projection&) const = default;
	};

	using agent_setup_sink = std::function<void(const agent_setup_projection&)>;

	/// [[BPR-2500]]. Command for the permitted executable that serves the
	/// specified entry (or the detected preset before it has an entry).
	/// A stale, missing or unrelated entry supplies no command.
	[[nodiscard]] auto separate_antigravity_login(const agent_setup_projection& aSetup, std::optional<std::uint32_t> aEntry) -> std::string;

	/// \brief [[BPR-1859]]. What Settings' Check agent is decided from,
	/// read from a published projection; `aReviewOpen` says whether a review
	/// is open whose workspace can be made.
	[[nodiscard]] auto agent_check_facts_of(const agent_setup_projection& aProjection, bool aReviewOpen) -> core::agent_check_facts;

	/// \brief The longest a status or version run may take, in milliseconds.
	inline constexpr int agent_status_timeout_milliseconds = 15'000;

	/// \brief The longest a check's details may be, in bytes.
	inline constexpr std::size_t maximum_agent_check_detail_bytes = 4U * 1024U;

	/// \brief Everything one setup host uses, named.
	struct agent_setup_dependencies
	{
		agent_setup_store_port* Store = nullptr;
		/// [[BPR-2254]]. The store's file as the reviewer finds it, named
		/// when it cannot be read.
		std::string StoreFile;
		/// The check's own process port, never the agent host's.
		agent_process_port*     Process = nullptr;
		agent_program_locator   Locate;
		agent_wrapper_inspector Inspect;
		/// Written whenever the saved programs change, so every launch of the
		/// window runs what setup saved.
		std::shared_ptr<agent_program_source> Programs;
		environment_reader                    Parent;
		std::vector<core::agent_profile>      Profiles;
		/// [[BPR-2177]]. Names the popular agents go by (`agent_setup_projection::Names`).
		std::map<core::setup_agent, std::string> Names;
		/// Metadata reads and store writes.
		effect_executor* Effects = nullptr;
		/// The check's runs, which may take their whole bound: a lane of
		/// their own, so they never hold up other effects.
		effect_executor*   Checks   = nullptr;
		decision_executor* Decision = nullptr;
		agent_setup_sink   Publish;
		/// [[BPR-1828]]. Each check's start and end, as `agent.setup_check`
		/// records of its kind, typed failure, last run outcome, exit code,
		/// run count and duration; never its program, output or detail.
		/// Optional.
		std::shared_ptr<diagnostic_log_port> Log;
		/// A monotonic clock in milliseconds for workspace-check starts and
		/// catalog retry intervals. Optional: the steady clock.
		std::function<std::int64_t()> SteadyMilliseconds;
		/// Optional process admission for review-free catalog probes. Applies
		/// the host's configured executable boundary on the check lane.
		std::function<std::optional<std::string>(const std::string&)> AdmitCatalogProgram;
		/// RFC-BPR-0131 ([[BPR-2426]]). Optional admission for every program
		/// Antigravity CLI's Check and catalog probe start (its version
		/// command and `agy acp`): the program to run, or none, and nothing
		/// starts. A tests-on build admits only its fixture `agy`.
		std::function<std::optional<std::string>(const std::string&)> AdmitAntigravityProgram;
		/// RFC-BPR-0131 ([[BPR-2427]]). The recorded qualifications Antigravity
		/// CLI's Check and catalog probe start under, read for `Platform`
		/// (`core::antigravity_check_qualification`). With none for the
		/// platform no `agy acp` starts: the Check says it is not qualified
		/// here. A shipped build carries the shipped table, empty until
		/// BPR-2429; a tests-on composition, its fixture's.
		std::vector<core::antigravity_qualification> AntigravityQualifications{ core::shipped_antigravity_qualifications().begin(), core::shipped_antigravity_qualifications().end() };
		core::agent_host_platform                    Platform = current_agent_host_platform();
		/// RFC-BPR-0131 amendment of 2026-11-29 ([[BPR-2429]]). The profile's
		/// own Antigravity settings folder, for a record that names one. A
		/// signed-out Check's detail starts `sign in: ` and the command.
		std::filesystem::path AntigravitySettingsFolder;
	};

	/// \brief [[BPR-1749]], RFC-BPR-0092 M2. The host half of agent
	/// setup: detection, the bounded status check and the saved choice.
	///
	/// \details State lives on the decision lane. Detection (Q2) reads file
	/// metadata on the effect lane and starts no process: the saved Claude
	/// wrapper, Codex program and harness program are inspected again, and
	/// `claude` and `codex` are looked for when none is saved. The check
	/// (Q3 A) runs the chosen agent's own status command and `--version` on
	/// the check lane through the host's own process port, each bounded by
	/// `agent_status_timeout_milliseconds`, with no review context; Stop
	/// cancels it. RFC-BPR-0131 ([[BPR-2426]]): Antigravity CLI is found at
	/// its saved program, else on `PATH`, else in its installer's folder, and
	/// its check runs `agy --version` and a bounded ACP `initialize` and
	/// `session/new` (closed when advertised) in an empty folder of its own,
	/// all within that one bound and never a prompt; the session's options
	/// are its catalog. The plain-text harness has no status command: its check
	/// passes when its program can be run. The core decides rows, the choice
	/// and the step; this host never rewrites a verdict.
	///
	/// The choice is saved when the reviewer makes it and when a check of an
	/// agent setup chose passes. Shut down, then wait for quiescence, before
	/// the store, the process port or any lane ends.
	class agent_setup_host final
	{
	public:
		explicit agent_setup_host(agent_setup_dependencies aDependencies);
		~agent_setup_host();
		agent_setup_host(const agent_setup_host&)                    = delete;
		auto operator=(const agent_setup_host&) -> agent_setup_host& = delete;

		/// Reads the stored preferences and publishes the saved programs.
		void load();
		/// \brief The current review's host policy, as soon as its host is
		/// known; absent when that host maps none, which refuses every agent.
		void observe_policy(std::optional<core::agent_host_policy> aPolicy);
		/// \brief [[BPR-2256]]. No review's host is known (none is open):
		/// no policy, and none observed, so no row reads as refused by one.
		void forget_policy();
		/// Looks for the agents again (Q2, and Look again).
		void detect();
		void choose(core::setup_agent aAgent);
		/// \brief Chooses an agent already in the list for setup, as Custom
		/// agent… chooses the one it adds: its kind is chosen, the checks start
		/// over and the agents are looked for again with its program. An entry
		/// not in the list, or the one already chosen, changes nothing.
		void choose_entry(std::uint32_t aId);
		/// Runs Check it works' agent row.
		void check();
		/// \brief [[BPR-2051]], owner decision 2026-11-11 ("A + footer 1").
		/// Checks every added agent in turn, each as Check it works checks the
		/// chosen one, and keeps each one's result for the Agents roster. The
		/// chosen agent stays chosen.
		void check_all();
		/// \brief [[BPR-2051]]. Checks one added agent, from its sheet.
		void check_entry(std::uint32_t aId);
		void stop();
		/// Saves a program path for Codex or the plain-text harness after the
		/// adapter inspected it; empty clears it. Answers on the decision lane.
		void set_program(core::setup_agent aAgent, std::string aPath, std::function<void(std::optional<core::agent_wrapper_refusal>)> aAnswered = { });
		void set_codex_protocol(core::codex_protocol_choice aChoice);
		/// \brief [[BPR-1753]], owner look v002. Saves the model and
		/// effort a Codex launch runs with, or the effort of a Claude launch
		/// (Claude's model has its own setting); empty is the agent's own
		/// default. Text the agent's command line would not take is refused
		/// and nothing changes.
		[[nodiscard]] auto set_run_settings(core::setup_agent aAgent, std::string aModel, std::string aEffort) -> bool;
		/// RFC-BPR-0092 Repository: the repository has a linked clone or a
		/// recorded choice of the private copy.
		/// \brief [[BPR-1753]], owner amendment 2026-10-23. The agent
		/// list: add (and, with `aPrefer`, choose it for setup), edit, remove,
		/// reorder and choose. A refused change answers why and keeps nothing.
		using agent_entry_answer = std::function<void(std::optional<core::agent_entry_refusal>)>;
		void add_agent(core::agent_entry aEntry, bool aPrefer = false, agent_entry_answer aAnswered = { });
		void update_agent(core::agent_entry aEntry, agent_entry_answer aAnswered = { });
		/// \brief RFC-BPR-0134 ([[BPR-2484]], AC07). Test this agent: one
		/// launch of a review's real shape for \p aEntry as it stands in Edit
		/// agent (saved or not), on its own Program and model, in temporary
		/// folders removed afterwards. Answers on the decision lane with the
		/// row and the kept result; nothing is saved. Only when asked: never
		/// on save, import or startup. One test at a time, and none while a
		/// check runs; `stop_test` ends it.
		using launch_test_answer = std::function<void(launch_test_outcome)>;
		void test_entry(core::agent_entry aEntry, launch_test_answer aAnswered);
		/// \brief RFC-BPR-0134 ([[BPR-2485]], decision 5). Find a command
		/// line that works, after a failed test of \p aEntry that showed
		/// \p aFirst: the offered edits tried in order, one short request
		/// each, at most `core::launch_find_most_requests` in all with the
		/// failed test, stopping at the first row that passes
		/// (`find_working_launch`). Only when asked; nothing is saved.
		/// Answers on the decision lane with the rows tried (none when
		/// nothing could run).
		using launch_find_answer = std::function<void(std::vector<launch_find_row>)>;
		void find_command_line(core::agent_entry aEntry, core::launch_test_observation aFirst, launch_find_answer aAnswered);
		void stop_test();
		void remove_agent(std::uint32_t aId);
		void move_agent(std::uint32_t aId, int aDelta);
		void prefer_agent(std::uint32_t aId);
		/// \brief Owner decision 2026-10-23: the run time limit in minutes,
		/// 0 for none. Answers whether it was taken.
		[[nodiscard]] auto set_run_limit(std::uint32_t aMinutes) -> bool;
		/// \brief RFC-BPR-0104 as amended 2026-11-11. The scratch folder
		/// limit in MiB and the days an unused folder is kept (0: until
		/// cleared). Answers whether they were taken.
		[[nodiscard]] auto set_scratch_policy(std::uint32_t aLimitMiB, std::uint32_t aKeepDays) -> bool;
		/// \brief [[BPR-2293]]. The days an unused retained agent workspace
		/// is kept (0: until removed) and the GB they may hold together.
		/// Answers whether they were taken.
		[[nodiscard]] auto set_workspace_policy(std::uint32_t aKeepDays, std::uint32_t aCapGb) -> bool;
		[[nodiscard]] auto set_pull_request_cleanup(core::agent_cleanup_policy aPolicy) -> bool;
		/// \brief Owner look v004: the Agent tab's Suggestions toggle, kept.
		void set_suggestions_hidden(bool aHidden);
		/// \brief RFC-BPR-0126 Q4/Q5: Queue (false, the default) or Steer.
		void set_follow_up_steer(bool aSteer);
		/// \brief Asks for an added agent's catalog. A successful Codex
		/// probe is cached; a failed or empty one can be retried after a
		/// minute. Claude Code's effort list is fetched once on demand.
		void load_catalog(std::uint32_t aEntry);
		/// \brief Owner look v006 ("reset agents which clears all settings and
		/// goes back to the wizard fresh"). Every added agent, its settings and
		/// the setup's choices go back to their defaults, and the setup starts
		/// again at Agent; the list is not moved in from the old settings again.
		void reset();
		void set_repository_chosen(bool aChosen);
		/// RFC-BPR-0092 Check it works: the worktree row's result.
		void set_workspace_check(core::setup_check aCheck, std::string aDetail = { });
		/// \brief [[BPR-2261]]. The workspace row's result for the pull
		/// request workspace kept under \p aKey: a pass is kept across
		/// restarts, a failure forgets one kept before.
		void settle_workspace_check(const std::string& aKey, core::setup_check aCheck, std::string aDetail = { });
		/// \brief [[BPR-2261]]. The review on screen is the workspace kept
		/// under \p aKey: a row not run takes the pass kept for it, if any.
		void restore_workspace_check(const std::string& aKey);
		/// Asks for setup again: the chosen agent stays selected, the checks
		/// start over and detection runs again.
		void restart();

		[[nodiscard]] auto projection() const -> agent_setup_projection;
		void               shutdown() noexcept;
		[[nodiscard]] auto is_quiescent() const noexcept -> bool;

	private:
		/// The program a test of \p aEntry starts, or none after answering
		/// \p aAnswered why nothing can be tested now.
		[[nodiscard]] auto test_program(const core::agent_entry& aEntry, launch_test_answer& aAnswered) -> std::optional<std::string>;
		struct implementation;
		std::shared_ptr<implementation> Implementation;
	};
} // namespace bpr::application

#endif // BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_AGENT_SETUP_HOST_HPP
