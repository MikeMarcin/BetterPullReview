#ifndef BPR_SRC_APP_SRC_FILE_MANAGER_LAUNCHER_HPP
#define BPR_SRC_APP_SRC_FILE_MANAGER_LAUNCHER_HPP

#include "bpr/application/file_reveal.hpp"

#include <filesystem>
#include <optional>
#include <string>

namespace bpr::app {
	/// \brief [[BPR-2673]]. The production file manager port: runs the core's
	/// launch, and on Linux opens the fallback folder with the desktop's own
	/// handler when the file manager does not answer `ShowItems`.
	/// \details The launch is one program with no shell: `/usr/bin/open -R`,
	/// Explorer from the Windows directory with `/select,`, or `dbus-send` on
	/// the session bus. Each child inherits its standard handles alone (the
	/// platform launch restriction on Windows, the descriptor sweep on Unix),
	/// reads no input and is waited for under a bound; one that outlives it is
	/// killed and reaped through the shared process supervision. Explorer
	/// exits with 1 when it has shown the item, so on Windows a started
	/// Explorer that exits by itself is the answer.
	class system_file_manager final : public application::file_manager_port
	{
	public:
		auto reveal(const core::reveal_plan& aPlan) -> application::file_manager_launch override;
	};

	/// \brief The Windows directory Explorer is named from: the system root's
	/// parent's `Windows` when the system root is known, else empty.
	[[nodiscard]] auto windows_directory(const std::optional<std::filesystem::path>& aSystemRoot) -> std::string;
}

#endif
