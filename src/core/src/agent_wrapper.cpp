#include "bpr/core/agent_wrapper.hpp"

#include <algorithm>
#include <array>

namespace bpr::core {
	static_assert(maximum_agent_wrapper_bytes == 1024U, "describe(too_long) names the bound");

	namespace {
		/// The file a searched-for program is: its own name, with `.exe` on
		/// Windows.
		[[nodiscard]] constexpr auto agent_program_file_name(const agent_program aProgram, const bool aWindows) noexcept -> std::string_view
		{
			switch (aProgram) {
			case agent_program::claude:      return aWindows ? "claude.exe" : "claude";
			case agent_program::codex:       return aWindows ? "codex.exe" : "codex";
			case agent_program::antigravity: return aWindows ? "agy.exe" : "agy";
			}
			return aWindows ? "claude.exe" : "claude";
		}

		[[nodiscard]] auto control(const char aCharacter) noexcept -> bool
		{
			const auto byte = static_cast<unsigned char>(aCharacter);
			return byte < 0x20U || byte == 0x7FU;
		}

		[[nodiscard]] auto letter(const char aCharacter) noexcept -> bool
		{
			return (aCharacter >= 'a' && aCharacter <= 'z') || (aCharacter >= 'A' && aCharacter <= 'Z');
		}

		[[nodiscard]] auto separator(const char aCharacter) noexcept -> bool
		{
			return aCharacter == '\\' || aCharacter == '/';
		}

		/// A drive path (`C:\`) or a UNC or device path (`\\server`, `\\?\`).
		[[nodiscard]] auto windows_absolute(const std::string_view aPath) noexcept -> bool
		{
			return (aPath.size() >= 3U && letter(aPath[0]) && aPath[1] == ':' && separator(aPath[2]))
				|| (aPath.size() >= 2U && separator(aPath[0]) && separator(aPath[1]));
		}

		/// The final name's extension, dot included; empty when the name has
		/// none. "x.exe." and "x.exe " have none that matches, so a name
		/// Windows would trim is refused rather than trimmed.
		[[nodiscard]] auto extension(const std::string_view aPath) noexcept -> std::string_view
		{
			const auto name = aPath.substr(aPath.find_last_of("\\/") + 1U);
			const auto dot  = name.rfind('.');
			return dot == std::string_view::npos ? std::string_view{ } : name.substr(dot);
		}

		[[nodiscard]] auto same_letters(const std::string_view aText, const std::string_view aLower) noexcept -> bool
		{
			return std::ranges::equal(aText, aLower, [](const char aLeft, const char aRight) {
				return (aLeft >= 'A' && aLeft <= 'Z' ? static_cast<char>(aLeft - 'A' + 'a') : aLeft) == aRight;
			});
		}
	}

	auto inspect_agent_wrapper_text(const std::string_view aPath, const agent_wrapper_platform aPlatform) noexcept
		-> std::optional<agent_wrapper_refusal>
	{
		if (std::ranges::any_of(aPath, control)) {
			return agent_wrapper_refusal::control_character;
		}
		if (aPath.size() > maximum_agent_wrapper_bytes) {
			return agent_wrapper_refusal::too_long;
		}
		if (aPath.starts_with('~')) {
			return agent_wrapper_refusal::home_relative;
		}
		if (aPlatform == agent_wrapper_platform::posix) {
			return aPath.starts_with('/') ? std::nullopt : std::optional{ agent_wrapper_refusal::relative };
		}
		if (!windows_absolute(aPath)) {
			return agent_wrapper_refusal::relative;
		}
		const auto name = extension(aPath);
		if (same_letters(name, ".bat") || same_letters(name, ".cmd")) {
			return agent_wrapper_refusal::windows_script;
		}
		// A colon in the final name selects an alternate data stream, never
		// the file the name reads as.
		const auto file = aPath.substr(aPath.find_last_of("\\/") + 1U);
		if (!same_letters(name, ".exe") || file.find(':') != std::string_view::npos) {
			return agent_wrapper_refusal::windows_not_program;
		}
		return std::nullopt;
	}

	auto storable_agent_wrapper(const std::string_view aPath) noexcept -> bool
	{
		return aPath.size() <= maximum_agent_wrapper_bytes && std::ranges::none_of(aPath, control);
	}

	auto valid_claude_model(const std::string_view aModel) noexcept -> bool
	{
		const auto alphanumeric = [](const char aByte) { return (aByte >= 'a' && aByte <= 'z') || (aByte >= 'A' && aByte <= 'Z') || (aByte >= '0' && aByte <= '9'); };
		return !aModel.empty() && aModel.size() <= maximum_claude_model_bytes && alphanumeric(aModel.front())
			&& std::ranges::all_of(aModel, [&](const char aByte) { return alphanumeric(aByte) || std::string_view{ "._-:@/[]" }.find(aByte) != std::string_view::npos; });
	}

	auto storable_claude_model(const std::string_view aModel) noexcept -> bool
	{
		return aModel.empty() || valid_claude_model(aModel);
	}

	auto valid_agent_effort(const agent_program aProgram, const std::string_view aEffort) noexcept -> bool
	{
		if (aProgram == agent_program::antigravity) {
			const auto alphanumeric = [](const char aByte) { return (aByte >= 'a' && aByte <= 'z') || (aByte >= 'A' && aByte <= 'Z') || (aByte >= '0' && aByte <= '9'); };
			return !aEffort.empty() && aEffort.size() <= maximum_acp_option_token_bytes && alphanumeric(aEffort.front())
				&& std::ranges::all_of(aEffort, [&](const char aByte) { return alphanumeric(aByte) || std::string_view{ "._-:" }.find(aByte) != std::string_view::npos; });
		}
		return !aEffort.empty() && aEffort.size() <= 16U && std::ranges::all_of(aEffort, [](const char aByte) { return aByte >= 'a' && aByte <= 'z'; });
	}

	auto known_agent_efforts(const agent_program aProgram) -> std::vector<std::string>
	{
		if (aProgram == agent_program::antigravity) {
			return { };
		}
		// Claude Code 2.1 and Codex 0.163 share these five; each harness's own
		// list replaces them once it has said it.
		return { "low", "medium", "high", "xhigh", "max" };
	}

	auto describe(const agent_wrapper_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case agent_wrapper_refusal::control_character:
			return "The path contains a line break or another control character.";
		case agent_wrapper_refusal::too_long:
			return "The path is longer than 1024 bytes.";
		case agent_wrapper_refusal::home_relative:
			return "The path starts with ~; write the full path, because no shell expands it.";
		case agent_wrapper_refusal::relative:
			return "The path is not absolute; write the full path from the root.";
		case agent_wrapper_refusal::windows_script:
			return "A .bat or .cmd file runs only through cmd.exe, a shell; choose an .exe.";
		case agent_wrapper_refusal::windows_not_program:
			return "The file is not an .exe program.";
		case agent_wrapper_refusal::missing:
			return "Nothing exists at this path.";
		case agent_wrapper_refusal::directory:
			return "The path names a folder, not a program.";
		case agent_wrapper_refusal::not_regular_file:
			return "The path names something other than a regular file.";
		case agent_wrapper_refusal::not_executable:
			return "You do not have permission to run this file.";
		}
		return "The path cannot be used.";
	}

	namespace {
		[[nodiscard]] auto absolute_folder(const std::string_view aFolder, const bool aWindows) noexcept -> bool
		{
			return !aFolder.empty() && !aFolder.starts_with('~') && std::ranges::none_of(aFolder, control)
				&& (aWindows ? windows_absolute(aFolder) : aFolder.starts_with('/'));
		}

		/// "/usr/bin/" and "/usr/bin" name one folder; either joins with one separator.
		[[nodiscard]] auto below(std::string aFolder, const std::string_view aName, const bool aWindows) -> std::string
		{
			if (!(aWindows ? separator(aFolder.back()) : aFolder.back() == '/')) {
				aFolder.push_back(aWindows ? '\\' : '/');
			}
			return aFolder.append(aName);
		}
	}

	auto usual_claude_folders(const std::string_view aHome, const agent_wrapper_platform aPlatform) -> std::vector<std::string>
	{
		const auto windows = aPlatform == agent_wrapper_platform::windows;
		const auto home    = absolute_folder(aHome, windows);
		auto       folders = std::vector<std::string>{ };
		const auto inHome  = [&](const std::string_view aBelow) {
			if (home) {
				folders.push_back(below(std::string{ aHome }, aBelow, windows));
			}
		};
		if (windows) {
			inHome(".local\\bin");
			return folders;
		}
		inHome(".local/bin");
		inHome(".claude/local");
		folders.emplace_back("/opt/homebrew/bin");
		folders.emplace_back("/usr/local/bin");
		inHome(".npm-global/bin");
		return folders;
	}

	auto usual_codex_folders(const std::string_view aHome, const agent_wrapper_platform aPlatform) -> std::vector<std::string>
	{
		const auto windows = aPlatform == agent_wrapper_platform::windows;
		const auto home    = absolute_folder(aHome, windows);
		auto       folders = std::vector<std::string>{ };
		const auto inHome  = [&](const std::string_view aBelow) {
			if (home) {
				folders.push_back(below(std::string{ aHome }, aBelow, windows));
			}
		};
		if (windows) {
			inHome(".local\\bin");
			return folders;
		}
		inHome(".local/bin");
		folders.emplace_back("/opt/homebrew/bin");
		folders.emplace_back("/usr/local/bin");
		inHome(".npm-global/bin");
		return folders;
	}

	auto usual_antigravity_folders(const std::string_view aHome, const std::string_view aLocalAppData, const agent_wrapper_platform aPlatform) -> std::vector<std::string>
	{
		const auto windows = aPlatform == agent_wrapper_platform::windows;
		auto       folders = std::vector<std::string>{ };
		if (!windows) {
			if (absolute_folder(aHome, false)) {
				folders.push_back(below(std::string{ aHome }, ".local/bin", false));
			}
			return folders;
		}
		if (absolute_folder(aLocalAppData, true)) {
			folders.push_back(below(std::string{ aLocalAppData }, "agy\\bin", true));
		} else if (absolute_folder(aHome, true)) {
			folders.push_back(below(std::string{ aHome }, "AppData\\Local\\agy\\bin", true));
		}
		return folders;
	}

	auto claude_search_candidates(const std::string_view aPathVariable, const std::span<const std::string> aUsualFolders, const agent_wrapper_platform aPlatform)
		-> std::vector<claude_search_candidate>
	{
		return agent_search_candidates(agent_program::claude, aPathVariable, aUsualFolders, aPlatform);
	}

	auto agent_search_candidates(const agent_program aProgram, const std::string_view aPathVariable, const std::span<const std::string> aUsualFolders,
								 const agent_wrapper_platform aPlatform) -> std::vector<agent_search_candidate>
	{
		const auto windows = aPlatform == agent_wrapper_platform::windows;
		const auto name    = agent_program_file_name(aProgram, windows);
		auto       found   = std::vector<claude_search_candidate>{ };
		const auto add     = [&](const std::string_view aFolder, const claude_found_in aOrigin) {
			if (!absolute_folder(aFolder, windows)) {
				return;
			}
			auto path = below(std::string{ aFolder }, name, windows);
			if (path.size() > maximum_agent_wrapper_bytes || std::ranges::contains(found, path, &claude_search_candidate::Path)) {
				return;
			}
			found.push_back({ .Path = std::move(path), .Origin = aOrigin });
		};
		for (auto rest = aPathVariable;;) {
			const auto end = rest.find(windows ? ';' : ':');
			add(rest.substr(0U, end), claude_found_in::path);
			if (end == std::string_view::npos) {
				break;
			}
			rest.remove_prefix(end + 1U);
		}
		for (const auto& folder : aUsualFolders) {
			add(folder, claude_found_in::usual_folder);
		}
		return found;
	}
} // namespace bpr::core
