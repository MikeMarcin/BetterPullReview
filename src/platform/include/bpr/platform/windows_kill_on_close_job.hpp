#ifndef BPR_PLATFORM_WINDOWS_KILL_ON_CLOSE_JOB_HPP
#define BPR_PLATFORM_WINDOWS_KILL_ON_CLOSE_JOB_HPP

// [[BPR-1265]], [[BPR-2603]]. The kill-on-close job a Windows Git launch is
// created in, shared by the review's installed Git runner and the author's
// own Git runner, which [[BPR-2603]] moved here from the review runner so the
// two keep one copy.
//
// The job exists before the launch, and the launch names it in its creation
// list (`windows_standard_handles::launch_restriction::place_in_job`), so
// process creation puts the child in it or creates nothing. Assigning the
// started child by its process id instead raced it: a Git that had already
// finished could no longer be assigned (`ERROR_ACCESS_DENIED`). Terminating
// the job ends Git and everything it started (hooks, a credential helper,
// `ssh`); closing it does the same, so nothing a stopped or finished launch
// started outlives the object.
//
// Header-only and free of Qt. It decides nothing about what runs.

#if defined(_WIN32)
	#if !defined(NOMINMAX)
		#define NOMINMAX
	#endif
	#if !defined(WIN32_LEAN_AND_MEAN)
		#define WIN32_LEAN_AND_MEAN
	#endif
	#include <Windows.h>

	#include <cstdint>

namespace bpr::platform {
	/// \brief One launch's kill-on-close job.
	class windows_kill_on_close_job final
	{
	public:
		windows_kill_on_close_job() noexcept                                           = default;
		windows_kill_on_close_job(const windows_kill_on_close_job&)                    = delete;
		auto operator=(const windows_kill_on_close_job&) -> windows_kill_on_close_job& = delete;
		windows_kill_on_close_job(windows_kill_on_close_job&&)                         = delete;
		auto operator=(windows_kill_on_close_job&&) -> windows_kill_on_close_job&      = delete;
		~windows_kill_on_close_job()
		{
			if (Handle != nullptr) {
				static_cast<void>(::CloseHandle(Handle));
			}
		}

		/// \brief Creates the job, before the launch.
		[[nodiscard]] auto create() noexcept -> bool
		{
			Handle = ::CreateJobObjectW(nullptr, nullptr);
			if (Handle == nullptr) {
				return false;
			}
			JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{ };
			limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
			return ::SetInformationJobObject(Handle, JobObjectExtendedLimitInformation, &limits, sizeof(limits)) != 0;
		}

		/// \brief The job's handle, for `launch_restriction::place_in_job`.
		[[nodiscard]] auto native() const noexcept -> HANDLE
		{
			return Handle;
		}

		/// \brief Whether the started child is in this job.
		///
		/// \details Process creation added it or created nothing, so this is a
		/// check, not an assignment. The launcher still holds the child's
		/// handle, so its process id names this child even after it has
		/// exited. A child found outside the job, or one that cannot be
		/// checked, is terminated and refused; one that has finished inside
		/// it is not a failure.
		[[nodiscard]] auto holds(const std::int64_t aProcessId) noexcept -> bool
		{
			if (Handle == nullptr) {
				return false;
			}
			const auto process = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_TERMINATE, FALSE, static_cast<DWORD>(aProcessId));
			if (process == nullptr) {
				return false;
			}
			auto       inside  = FALSE;
			const auto checked = ::IsProcessInJob(process, Handle, &inside) != 0;
			if (!checked || inside == FALSE) {
				static_cast<void>(::TerminateProcess(process, 1U));
			}
			static_cast<void>(::CloseHandle(process));
			return checked && inside != FALSE;
		}

		/// \brief Ends every process in the job.
		void terminate() noexcept
		{
			if (Handle != nullptr) {
				static_cast<void>(::TerminateJobObject(Handle, 1U));
			}
		}

	private:
		HANDLE Handle = nullptr;
	};
} // namespace bpr::platform
#endif // defined(_WIN32)

#endif // BPR_PLATFORM_WINDOWS_KILL_ON_CLOSE_JOB_HPP
