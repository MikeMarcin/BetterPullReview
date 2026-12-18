#include "bpr/core/file_manager_reveal.hpp"

#include <algorithm>
#include <ranges>
#include <utility>

namespace bpr::core {
	namespace {
		[[nodiscard]] auto separator(const file_manager aManager) noexcept -> char { return aManager == file_manager::explorer ? '\\' : '/'; }

		[[nodiscard]] auto is_separator(const file_manager aManager, const char aCharacter) noexcept -> bool
		{
			return aCharacter == '/' || (aManager == file_manager::explorer && aCharacter == '\\');
		}

		[[nodiscard]] auto drive_root(const std::string_view aRoot) noexcept -> bool
		{
			const auto letter = aRoot.empty() ? '\0' : aRoot.front();
			return aRoot.size() >= 3U && ((letter >= 'A' && letter <= 'Z') || (letter >= 'a' && letter <= 'z')) && aRoot[1] == ':' && (aRoot[2] == '\\' || aRoot[2] == '/');
		}

		[[nodiscard]] auto absolute_root(const file_manager aManager, const std::string_view aRoot) noexcept -> bool
		{
			if (aManager == file_manager::explorer) {
				return drive_root(aRoot) || aRoot.starts_with("\\\\") || aRoot.starts_with("//");
			}
			return aRoot.starts_with('/');
		}

		/// The shortest a root may be trimmed to: `/`, `C:\` or `\\`.
		[[nodiscard]] auto shortest_root(const file_manager aManager, const std::string_view aRoot) noexcept -> std::size_t
		{
			if (aManager == file_manager::explorer) {
				return drive_root(aRoot) ? 3U : 2U;
			}
			return 1U;
		}

		/// Joins the root and a `/`-separated path beneath it, in native separators.
		[[nodiscard]] auto joined(const file_manager aManager, const std::string_view aRoot, const std::string_view aPath) -> std::string
		{
			auto made = std::string{ aRoot };
			if (!aPath.empty()) {
				if (made.empty() || !is_separator(aManager, made.back())) {
					made.push_back(separator(aManager));
				}
				made.append(aPath);
			}
			if (aManager == file_manager::explorer) {
				std::ranges::replace(made, '/', '\\');
			}
			return made;
		}

		[[nodiscard]] auto unreserved(const unsigned char aByte) noexcept -> bool
		{
			return (aByte >= 'A' && aByte <= 'Z') || (aByte >= 'a' && aByte <= 'z') || (aByte >= '0' && aByte <= '9') || aByte == '-' || aByte == '.' || aByte == '_' || aByte == '~';
		}
	}

	auto reveal_action_text(const file_manager aManager) noexcept -> std::string_view
	{
		switch (aManager) {
		case file_manager::finder:      return "Reveal in Finder";
		case file_manager::explorer:    return "Show in Explorer";
		case file_manager::freedesktop: return "Show in File Manager";
		}
		return "Show in File Manager";
	}

	auto admit_reveal_path(const std::string_view aPath) noexcept -> bool
	{
		if (aPath.empty()) {
			return true;
		}
		if (aPath.size() > maximum_reveal_path_bytes || aPath.find('\\') != std::string_view::npos || aPath.find('\0') != std::string_view::npos) {
			return false;
		}
		return std::ranges::none_of(aPath | std::views::split('/'), [](const auto aPart) {
			const auto part = std::string_view{ aPart.begin(), aPart.end() };
			return part.empty() || part == "." || part == "..";
		});
	}

	auto reveal_offered(const bool aWorktreeBound, const std::string_view aPath, const bool aDeleted) noexcept -> bool
	{
		return aWorktreeBound && !aDeleted && admit_reveal_path(aPath);
	}

	auto reveal_refusal_text(const reveal_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case reveal_refusal::no_worktree:   return "This window is not on a worktree of yours.";
		case reveal_refusal::unusable_root: return "The worktree's location is not a full path.";
		case reveal_refusal::unsafe_path:   return "The path does not name a file in the worktree.";
		case reveal_refusal::missing:       return "It is not in the worktree.";
		case reveal_refusal::link:          return "It, or a folder on the way to it, is a link; links are not followed.";
		case reveal_refusal::unsupported:   return "It is not a file or a folder.";
		case reveal_refusal::unreadable:    return "It could not be read.";
		case reveal_refusal::launch_failed: return "The file manager could not show it.";
		}
		return "It could not be shown.";
	}

	auto decide_reveal_target(const file_manager aManager, const std::string_view aRoot, const std::string_view aPath) -> std::expected<reveal_target, reveal_refusal>
	{
		if (aRoot.empty()) {
			return std::unexpected{ reveal_refusal::no_worktree };
		}
		if (aRoot.size() > maximum_reveal_path_bytes || aRoot.find('\0') != std::string_view::npos || !absolute_root(aManager, aRoot)) {
			return std::unexpected{ reveal_refusal::unusable_root };
		}
		if (!admit_reveal_path(aPath) || (aManager == file_manager::explorer && aPath.find(':') != std::string_view::npos)) {
			return std::unexpected{ reveal_refusal::unsafe_path };
		}
		auto root     = aRoot;
		auto shortest = shortest_root(aManager, aRoot);
		while (root.size() > shortest && is_separator(aManager, root.back())) {
			root.remove_suffix(1U);
		}
		return reveal_target{ .Root = std::string{ root }, .Path = std::string{ aPath } };
	}

	auto reveal_native_path(const file_manager aManager, const reveal_target& aTarget) -> std::string { return joined(aManager, aTarget.Root, aTarget.Path); }

	auto reveal_containing_folder(const file_manager aManager, const reveal_target& aTarget) -> std::string
	{
		const auto slash = aTarget.Path.rfind('/');
		return joined(aManager, aTarget.Root, slash == std::string::npos ? std::string_view{ } : std::string_view{ aTarget.Path }.substr(0U, slash));
	}

	auto file_address(const std::string_view aAbsolutePath) -> std::string
	{
		static constexpr auto digits = std::string_view{ "0123456789ABCDEF" };
		auto                  made   = std::string{ "file://" };
		made.reserve(made.size() + (aAbsolutePath.size() * 3U));
		for (const auto character : aAbsolutePath) {
			const auto byte = static_cast<unsigned char>(character);
			if (unreserved(byte) || byte == '/') {
				made.push_back(character);
			} else {
				made.push_back('%');
				made.push_back(digits[byte >> 4U]);
				made.push_back(digits[byte & 0x0FU]);
			}
		}
		return made;
	}

	auto plan_reveal(const file_manager aManager, const reveal_target& aTarget, const bool aFolder, const std::string_view aWindowsDirectory) -> reveal_plan
	{
		auto plan = reveal_plan{ .Manager = aManager, .Item = reveal_native_path(aManager, aTarget) };
		switch (aManager) {
		case file_manager::finder:
			plan.Command = reveal_command{ .Program = "/usr/bin/open", .Arguments = { "-R", plan.Item } };
			break;
		case file_manager::explorer: {
			auto windows = std::string{ aWindowsDirectory };
			while (!windows.empty() && (windows.back() == '\\' || windows.back() == '/')) {
				windows.pop_back();
			}
			if (!windows.empty() && plan.Item.find('"') == std::string::npos && windows.find('"') == std::string::npos) {
				std::ranges::replace(windows, '/', '\\');
				plan.Command = reveal_command{ .Program = windows + "\\explorer.exe", .NativeArguments = "/select,\"" + plan.Item + "\"" };
			}
			break;
		}
		case file_manager::freedesktop:
			plan.Command  = reveal_command{ .Program   = "/usr/bin/dbus-send",
											.Arguments = { "--session", "--print-reply", "--dest=org.freedesktop.FileManager1", "--type=method_call", "/org/freedesktop/FileManager1",
														   "org.freedesktop.FileManager1.ShowItems", "array:string:" + file_address(plan.Item), "string:" } };
			plan.Fallback = aFolder ? plan.Item : reveal_containing_folder(aManager, aTarget);
			break;
		}
		return plan;
	}
}
