#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_FILE_MANAGER_REVEAL_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_FILE_MANAGER_REVEAL_HPP

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief [[BPR-2673]]. Revealing a file of the author's bound worktree, or
/// the worktree folder itself, in the platform's file manager.
/// \details Lexical only: which items are offered the action, what it is
/// called, which path it names and the launch that shows it. Whether the path
/// is there, and is no link, is the host's observation; the launch is the
/// host's effect.
namespace bpr::core {
	/// \brief The platform's file manager, which names the action.
	enum class file_manager : std::uint8_t {
		/// macOS: Reveal in Finder, the item selected.
		finder,
		/// Windows: Show in Explorer, the item selected.
		explorer,
		/// Linux: Show in File Manager, through
		/// `org.freedesktop.FileManager1.ShowItems`, else its folder opened.
		freedesktop,
	};

	/// \brief The action's words: "Reveal in Finder", "Show in Explorer" or
	/// "Show in File Manager".
	[[nodiscard]] auto reveal_action_text(file_manager aManager) noexcept -> std::string_view;

	/// \brief The longest root-relative path, and the longest worktree root,
	/// a reveal admits.
	inline constexpr std::size_t maximum_reveal_path_bytes = 4096U;

	/// \brief Whether `aPath` is an admitted worktree-relative path: empty
	/// (the worktree folder) or `/`-separated components, none of them empty,
	/// `.` or `..`, with no backslash or NUL, and no longer than
	/// `maximum_reveal_path_bytes`. Explorer further refuses a colon
	/// (`decide_reveal_target`), which on Windows names a drive or a stream.
	[[nodiscard]] auto admit_reveal_path(std::string_view aPath) noexcept -> bool;

	/// \brief Whether an item is offered the reveal: the window is on the
	/// author's own worktree (`aWorktreeBound`), the path is admitted, and
	/// the item is not known to be gone from the worktree (`aDeleted`).
	[[nodiscard]] auto reveal_offered(bool aWorktreeBound, std::string_view aPath, bool aDeleted = false) noexcept -> bool;

	/// \brief Why a reveal did not show its item.
	enum class reveal_refusal : std::uint8_t {
		/// The window is on no worktree of the author's.
		no_worktree,
		/// The worktree's location is not an absolute path.
		unusable_root,
		/// The path is not an admitted worktree-relative path.
		unsafe_path,
		/// Nothing is at the path in the worktree.
		missing,
		/// The path, or a folder on the way, is a link or leaves the worktree's volume.
		link,
		/// The item is a device, socket, pipe or other unsupported kind.
		unsupported,
		/// The worktree or the item could not be read.
		unreadable,
		/// The file manager could not be started, or said it failed.
		launch_failed,
	};

	/// \brief The reason, as a sentence ending in a full stop.
	[[nodiscard]] auto reveal_refusal_text(reveal_refusal aRefusal) noexcept -> std::string_view;

	/// \brief One item to reveal: the bound worktree's root as its location
	/// names it, and an admitted path beneath it (empty: the root).
	struct reveal_target
	{
		std::string Root;
		std::string Path;
		auto        operator<=>(const reveal_target&) const = default;
	};

	/// \brief The item, when the root is an absolute path for this file
	/// manager and the path is admitted.
	/// \details A root is absolute on Windows with a drive (`C:\`, `C:/`) or
	/// a UNC prefix (`\\server\share`), elsewhere with a leading `/`. A
	/// trailing separator is dropped, except the one a root of only a
	/// separator or a drive needs.
	[[nodiscard]] auto decide_reveal_target(file_manager aManager, std::string_view aRoot, std::string_view aPath) -> std::expected<reveal_target, reveal_refusal>;

	/// \brief The item's absolute path, in the file manager's own separators.
	[[nodiscard]] auto reveal_native_path(file_manager aManager, const reveal_target& aTarget) -> std::string;

	/// \brief The folder that holds the item, in native separators: the
	/// root itself for the root or a file at the top.
	[[nodiscard]] auto reveal_containing_folder(file_manager aManager, const reveal_target& aTarget) -> std::string;

	/// \brief A `file://` address for an absolute POSIX path: every byte
	/// other than an unreserved one or `/` percent-encoded, so the address
	/// holds no comma, space or quote.
	[[nodiscard]] auto file_address(std::string_view aAbsolutePath) -> std::string;

	/// \brief One program to run, with no shell.
	/// \details `NativeArguments` is the Windows command line's tail, passed
	/// as it stands; empty elsewhere, where `Arguments` are passed one by one.
	struct reveal_command
	{
		std::string              Program;
		std::vector<std::string> Arguments;
		std::string              NativeArguments;
		auto                     operator<=>(const reveal_command&) const = default;
	};

	/// \brief How the host shows one item.
	struct reveal_plan
	{
		file_manager Manager = file_manager::finder;
		/// The item, absolute, in native separators.
		std::string Item;
		/// The launch that shows it selected; none when it cannot be named.
		std::optional<reveal_command> Command;
		/// Linux: the folder opened with the desktop's own handler when the
		/// file manager does not answer `ShowItems`. Empty elsewhere.
		std::string Fallback;
		auto        operator<=>(const reveal_plan&) const = default;
	};

	/// \brief The launch for one item.
	/// \param aFolder The item is a folder: on Linux its fallback opens the
	/// folder itself rather than the one that holds it.
	/// \param aWindowsDirectory The Windows directory (`C:\Windows`), where
	/// Explorer is named from; ignored elsewhere. Without it, or with an item
	/// holding a quote, Explorer is not named and the plan has no command.
	/// \details macOS: `/usr/bin/open -R <item>`. Windows:
	/// `<windows>\explorer.exe /select,"<item>"`. Linux:
	/// `/usr/bin/dbus-send --session --print-reply
	/// --dest=org.freedesktop.FileManager1 --type=method_call
	/// /org/freedesktop/FileManager1 org.freedesktop.FileManager1.ShowItems
	/// array:string:<file address> string:`.
	[[nodiscard]] auto plan_reveal(file_manager aManager, const reveal_target& aTarget, bool aFolder, std::string_view aWindowsDirectory = { }) -> reveal_plan;
}

#endif
