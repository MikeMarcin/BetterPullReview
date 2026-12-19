#include "file_manager_launcher.hpp"

#include "bpr/adapters/process_support/process_supervision.hpp"

#include <QDesktopServices>
#include <QProcess>
#include <QString>
#include <QStringList>
#include <QUrl>

#include <chrono>
#include <utility>

#if defined(_WIN32)
	#include "bpr/platform/windows_standard_handles.hpp"
#else
	#include "bpr/platform/unix_descriptor_sweep.hpp"
#endif

namespace bpr::app {
	namespace {
		/// \brief How long a file manager's launch may take before it is killed.
		constexpr auto launch_bound = std::chrono::seconds{ 10 };
		/// \brief How much of a failing launch's standard error is kept.
		constexpr qsizetype detail_bytes = 512;

		struct launch_result
		{
			bool        Started = false;
			bool        Exited  = false;
			int         Code    = -1;
			std::string Detail;
		};

		/// \brief Runs one program with no shell, its standard handles alone
		/// inherited, under `launch_bound`.
		[[nodiscard]] auto run(const core::reveal_command& aCommand) -> launch_result
		{
			auto process   = QProcess{ };
			auto arguments = QStringList{ };
			for (const auto& argument : aCommand.Arguments) {
				arguments.push_back(QString::fromStdString(argument));
			}
			process.setProgram(QString::fromStdString(aCommand.Program));
			process.setArguments(arguments);
			process.setStandardInputFile(QProcess::nullDevice());
			process.setProcessChannelMode(QProcess::SeparateChannels);
#if defined(_WIN32)
			// Explorer reads `/select,"item"` as it stands; Qt would quote it whole.
			process.setNativeArguments(QString::fromStdString(aCommand.NativeArguments));
			platform::windows_standard_handles::launch_restriction inheritance;
			process.setCreateProcessArgumentsModifier([&inheritance](QProcess::CreateProcessArguments* aArguments) { inheritance.apply(aArguments->startupInfo, aArguments->flags, aArguments->inheritHandles); });
#else
			process.setUnixProcessParameters(QProcess::UnixProcessFlag::CloseFileDescriptors | QProcess::UnixProcessFlag::ResetSignalHandlers | QProcess::UnixProcessFlag::CreateNewSession);
			process.setChildProcessModifier([] { platform::unix_descriptor_sweep::bound(); });
#endif
			process.start();
			auto result = launch_result{ };
			if (!process.waitForStarted(static_cast<int>(std::chrono::milliseconds{ launch_bound }.count()))) {
				result.Detail = process.errorString().toStdString();
				return result;
			}
			result.Started = true;
#if defined(_WIN32)
			if (!inheritance.restricted()) {
				static_cast<void>(adapters::process_support::kill_process_group_and_reap(process, 0, std::chrono::seconds{ 2 }));
				result.Detail = "the launch's handle restriction was not applied";
				return result;
			}
#endif
			if (!process.waitForFinished(static_cast<int>(std::chrono::milliseconds{ launch_bound }.count()))) {
				static_cast<void>(adapters::process_support::kill_process_group_and_reap(process, 0, std::chrono::seconds{ 2 }));
				result.Detail = "it did not finish";
				return result;
			}
			result.Exited = process.exitStatus() == QProcess::NormalExit;
			result.Code   = process.exitCode();
			result.Detail = QString::fromUtf8(process.readAllStandardError().left(detail_bytes)).trimmed().toStdString();
			return result;
		}
	}

	auto system_file_manager::reveal(const core::reveal_plan& aPlan) -> application::file_manager_launch
	{
		auto launched = application::file_manager_launch{ };
		if (aPlan.Command) {
			const auto result = run(*aPlan.Command);
			// Explorer's exit code says nothing: it is 1 when the item is shown.
			const auto answered = aPlan.Manager == core::file_manager::explorer ? result.Exited : result.Exited && result.Code == 0;
			if (answered) {
				launched.Shown = true;
				return launched;
			}
			launched.Detail = result.Detail;
		}
		if (!aPlan.Fallback.empty()) {
			// No ShowItems on this desktop: its own handler opens the folder.
			launched.OpenedFolder = QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromStdString(aPlan.Fallback)));
		}
		return launched;
	}

	auto windows_directory(const std::optional<std::filesystem::path>& aSystemRoot) -> std::string
	{
		if (!aSystemRoot) {
			return { };
		}
		const auto spelled = aSystemRoot->u8string();
		return { spelled.begin(), spelled.end() };
	}
}
