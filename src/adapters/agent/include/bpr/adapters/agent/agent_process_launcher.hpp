#ifndef BPR_SRC_ADAPTERS_AGENT_INCLUDE_BPR_ADAPTERS_AGENT_AGENT_PROCESS_LAUNCHER_HPP
#define BPR_SRC_ADAPTERS_AGENT_INCLUDE_BPR_ADAPTERS_AGENT_AGENT_PROCESS_LAUNCHER_HPP

#include "bpr/application/agent_launch.hpp"
#include "bpr/core/agent_wrapper.hpp"

#include <QObject>

#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace bpr::adapters::agent {
	/// \brief [[BPR-1301]]. Whether a Claude process wrapper path names a
	/// program this user may run, under this platform's path rules.
	///
	/// \details The text is read first (`core::inspect_agent_wrapper_text`).
	/// Then the file: it must exist and, after any symbolic links, be a
	/// regular file; on Unix this user must be allowed to execute it, and on
	/// Windows it must be an `.exe`, the only kind `CreateProcessW` starts
	/// without a shell. Asked when a wrapper is saved and again before every
	/// launch through it. Reads metadata only; opens and runs nothing.
	[[nodiscard]] auto inspect_claude_process_wrapper(std::string_view aPath) -> std::optional<core::agent_wrapper_refusal>;

	/// \brief [[BPR-1301]], owner 2026-10-07. The `claude` a Claude launch
	/// with no saved wrapper runs: the first of
	/// `core::claude_search_candidates(aPathVariable, aUsualFolders, this
	/// platform)` that `inspect_claude_process_wrapper` accepts, as that
	/// absolute path.
	///
	/// \details The caller passes the application's own `PATH`; nothing here
	/// reads the environment, starts a shell or runs what it finds. Asked
	/// when Settings shows the row and again before every launch, so a
	/// `claude` removed since is not the one that runs.
	[[nodiscard]] auto locate_claude(std::string_view aPathVariable, std::span<const std::string> aUsualFolders) -> std::optional<core::claude_search_candidate>;

	/// \brief The same over this platform's `core::usual_claude_folders` for
	/// the home folder `aHome`: what a shipped launch searches.
	[[nodiscard]] auto locate_claude(std::string_view aPathVariable, std::string_view aHome) -> std::optional<core::claude_search_candidate>;

	/// \brief [[BPR-1748]], RFC-BPR-0092 Q5. The first of
	/// `core::agent_search_candidates(aProgram, aPathVariable, aUsualFolders,
	/// this platform)` that `inspect_claude_process_wrapper` accepts, under
	/// exactly `locate_claude`'s rules: metadata only, nothing run, asked again
	/// before every launch.
	[[nodiscard]] auto locate_agent_program(core::agent_program aProgram, std::string_view aPathVariable, std::span<const std::string> aUsualFolders)
		-> std::optional<core::agent_search_candidate>;

	/// \brief The same over this platform's usual folders for `aProgram`
	/// (`core::usual_claude_folders`, `core::usual_codex_folders` or
	/// `core::usual_antigravity_folders`) under the home folder `aHome`.
	/// RFC-BPR-0131 ([[BPR-2426]]): on Windows Antigravity's folder is under
	/// `aLocalAppData` (`%LOCALAPPDATA%`), or `aHome\AppData\Local` when
	/// that is empty; the caller reads it, as it reads `PATH`.
	[[nodiscard]] auto locate_agent_program(core::agent_program aProgram, std::string_view aPathVariable, std::string_view aHome, std::string_view aLocalAppData = { })
		-> std::optional<core::agent_search_candidate>;

	/// \brief Owns one bounded child-process and protocol lifecycle.
	///
	/// \details The child environment is constructed empty and receives only
	/// request pairs. Context is written only to stdin. Stdout is decoded a
	/// partial read at a time while stderr is drained independently, with fixed
	/// byte/frame ceilings. On POSIX, a bundled supervisor owns the child group
	/// and terminates it on cancellation, timeout or application lifetime-channel
	/// closure, including forced application death. Windows uses a suspended
	/// native launch assigned to a kill-on-close Job Object before first resume.
	class agent_process_launcher final
		: public QObject,
		  public application::agent_process_port
	{
	public:
		explicit agent_process_launcher(QObject* aParent = nullptr);
		~agent_process_launcher() override;

		agent_process_launcher(const agent_process_launcher&)                    = delete;
		auto operator=(const agent_process_launcher&) -> agent_process_launcher& = delete;
		agent_process_launcher(agent_process_launcher&&)                         = delete;
		auto operator=(agent_process_launcher&&) -> agent_process_launcher&      = delete;

		/// \brief Runs one agent and synchronously emits complete decoded frames.
		///
		/// \details `aSink` executes before more child output is read, providing
		/// natural bounded backpressure. Its events carry the exact session ID;
		/// callers still apply core staleness policy to the terminal result.
		[[nodiscard]] auto run(
			const application::agent_launch_request& aGiven,
			int                                      aTimeoutMilliseconds,
			const application::agent_output_sink&    aSink = { },
			std::stop_token                          aStop = { })
			-> application::agent_run_result override;

		/// \brief Requests cancellation without cross-thread toolkit access.
		///
		/// \details The run loop observes the atomic request and performs all
		/// toolkit and process-tree operations on its owning thread.
		void               cancel() noexcept override;
		[[nodiscard]] auto native_connections_quiescent() const noexcept -> bool override;
		[[nodiscard]] auto release_native_connections(const std::string& aWorkingDirectory) -> bool override;
		/// \brief [[BPR-2153]]. Hands a correction to the turn running on the
		/// kept connection of `aRequest.Conversation`; refuses it when there
		/// is none. Never starts a process.
		void steer(application::agent_steer_request aRequest, application::agent_steer_answer aAnswer) override;
		/// \brief [[BPR-2153]]. The kept connection's answer for the turn
		/// `aRequest` names; `no_connection` when there is none.
		[[nodiscard]] auto steer_support(const application::agent_steer_request& aRequest) const -> core::agent_steer_support override;

#if defined(BPR_BUILD_TESTING) && defined(Q_OS_WIN)
		/// \brief Forces the pre-resume Job Object assignment seam to fail.
		static void force_job_assignment_failure_for_testing(bool aEnabled) noexcept;
#endif

	private:
		struct implementation;
		std::unique_ptr<implementation> Implementation;
	};
} // namespace bpr::adapters::agent

#endif // BPR_SRC_ADAPTERS_AGENT_INCLUDE_BPR_ADAPTERS_AGENT_AGENT_PROCESS_LAUNCHER_HPP
