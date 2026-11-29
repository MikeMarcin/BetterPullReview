#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_AGENT_WRAPPER_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_AGENT_WRAPPER_HPP

#include "bpr/core/agent_profile.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace bpr::core {
	/// \brief [[BPR-1301]]. Why a Claude process wrapper path is refused.
	///
	/// \details A wrapper is one absolute path to a program a person chose to
	/// run in place of `claude`. It is a path, never a command line: nothing
	/// splits, quotes or expands it, and no shell runs it. The first five
	/// reasons are read from the text alone; the rest need the file, and only
	/// the agent adapter, which owns agent launches, looks at one.
	enum class agent_wrapper_refusal : std::uint8_t {
		/// A NUL, line break or other control character.
		control_character,
		/// Longer than `maximum_agent_wrapper_bytes`.
		too_long,
		/// Begins with `~`, which only a shell would expand.
		home_relative,
		/// Not an absolute path on this platform.
		relative,
		/// [[BPR-1301]], owner 2026-10-06 ("Accept (.exe only)"). A Windows
		/// `.bat` or `.cmd` file, which `CreateProcessW` runs through
		/// `cmd.exe`, a shell.
		windows_script,
		/// Any other Windows file that is not an `.exe`.
		windows_not_program,
		/// Nothing exists at the path, or the path cannot be reached.
		missing,
		/// The path names a folder.
		directory,
		/// The path names something other than a regular file.
		not_regular_file,
		/// A regular file this user may not execute.
		not_executable,
	};

	/// \brief Which path rules the text is read under. The core knows no
	/// platform; the adapter that checks a file names its own.
	enum class agent_wrapper_platform : std::uint8_t {
		posix,
		windows,
	};

	/// \brief The longest wrapper path stored or launched, in UTF-8 bytes.
	inline constexpr std::size_t maximum_agent_wrapper_bytes = maximum_agent_text_bytes;

	/// \brief Refuses what the text alone shows is not a wrapper path.
	///
	/// \details Empty text is "no wrapper", which callers handle before
	/// asking; asked anyway, it is `relative`.
	[[nodiscard]] auto inspect_agent_wrapper_text(std::string_view aPath, agent_wrapper_platform aPlatform) noexcept
		-> std::optional<agent_wrapper_refusal>;

	/// \brief Whether the text may be stored: empty, or bounded and free of
	/// control characters. A stored path is checked again before each launch.
	[[nodiscard]] auto storable_agent_wrapper(std::string_view aPath) noexcept -> bool;

	/// \brief [[BPR-1375]]. The longest Claude model name stored or launched.
	inline constexpr std::size_t maximum_claude_model_bytes = 128U;

	/// \brief [[BPR-1375]]. Whether text names a model the way Claude's
	/// `--model` takes one.
	///
	/// \details ASCII letters and digits, and `.`, `_`, `-`, `:`, `@`, `/`,
	/// `[` and `]`, at most `maximum_claude_model_bytes`, starting with a
	/// letter or digit. So a name is never empty, never read as an option,
	/// and never carries a space, quote or control character: it is passed as
	/// one argument after `--model`, which is all Claude does with it. Whether
	/// the account may use that model is Claude's answer, not this one.
	[[nodiscard]] auto valid_claude_model(std::string_view aModel) noexcept -> bool;

	/// \brief [[BPR-1375]]. Whether the text may be stored: empty, for
	/// Claude's own default, or a valid model name.
	[[nodiscard]] auto storable_claude_model(std::string_view aModel) noexcept -> bool;

	/// \brief One line saying why, without the path.
	[[nodiscard]] auto describe(agent_wrapper_refusal aRefusal) noexcept -> std::string_view;

	/// \brief [[BPR-1301]]. Where a `claude` used without a wrapper was found.
	enum class claude_found_in : std::uint8_t {
		/// An absolute entry of the application's own `PATH`.
		path,
		/// One of the fixed usual install folders, searched after `PATH`.
		usual_folder,
	};

	/// \brief [[BPR-1301]]. One place to look for `claude`, in search order.
	struct claude_search_candidate
	{
		std::string     Path;
		claude_found_in Origin = claude_found_in::path;

		auto operator<=>(const claude_search_candidate&) const = default;
	};

	/// \brief [[BPR-1301]]. The fixed usual install folders searched after
	/// `PATH`, in order.
	///
	/// \details A macOS application opened from the Finder or the Dock gets
	/// launchd's `PATH` (`/usr/bin:/bin:/usr/sbin:/sbin`), which holds none
	/// of the places `claude` is installed, and no shell is ever started to
	/// ask for a login `PATH`. So, on POSIX: `HOME/.local/bin` (the native
	/// installer), `HOME/.claude/local` (the older local install),
	/// `/opt/homebrew/bin` and `/usr/local/bin` (Homebrew, and npm's global
	/// folder under a Homebrew or installer Node) and `HOME/.npm-global/bin`.
	/// On Windows, where an application gets the user's whole `PATH`,
	/// `HOME\.local\bin`, the native installer's folder. A `HOME` folder is
	/// left out when `aHome` is not absolute.
	[[nodiscard]] auto usual_claude_folders(std::string_view aHome, agent_wrapper_platform aPlatform) -> std::vector<std::string>;

	/// \brief [[BPR-1301]], owner 2026-10-07 ("Yes, search PATH
	/// (Recommended)"). The ordered places a Claude launch with no saved
	/// wrapper looks for `claude`.
	///
	/// \details First each entry of `aPathVariable` (split on `:`, or `;` on
	/// Windows), then each of `aUsualFolders`, joined with `claude`
	/// (`claude.exe` on Windows; no `PATHEXT` script, as a wrapper may not be
	/// one either). An empty, relative or `~` folder, the current directory
	/// included, is skipped, as is one with a control character or a result
	/// over the wrapper bound. A path already listed is not listed again.
	/// Nothing here reads a file: the caller checks each in turn and takes
	/// the first that is an executable regular file.
	[[nodiscard]] auto claude_search_candidates(std::string_view aPathVariable, std::span<const std::string> aUsualFolders, agent_wrapper_platform aPlatform)
		-> std::vector<claude_search_candidate>;

	/// \brief [[BPR-1748]], RFC-BPR-0092 Q5 (owner, 2026-10-22). The
	/// programs a launch with no saved path looks for. The plain-text harness
	/// is not one: it runs only a program path the reviewer chose.
	enum class agent_program : std::uint8_t {
		claude,
		codex,
		/// RFC-BPR-0131 ([[BPR-2422]]). Antigravity CLI, `agy` (`agy.exe`
		/// on Windows).
		antigravity,
	};

	/// \brief [[BPR-2422]]. The longest Antigravity session option value a
	/// model or effort may name. ACP option values are opaque tokens the
	/// agent reports in its `configOptions`, not words BPR chooses.
	inline constexpr std::size_t maximum_acp_option_token_bytes = 64U;

	/// \brief [[BPR-1753]], owner look v002 ("Not having a model/effort
	/// picker in this window bothers the hell out of me"). Whether text can
	/// name an effort for the agent's own command line: one lowercase word of
	/// at most 16 letters, so it is one argument and never an option. Owner
	/// look v006 ("its effort is missing max"): which words a harness takes
	/// is the harness's to say (Codex's `model/list`, Claude Code's
	/// `--help`), not a list kept here.
	///
	/// \details [[BPR-2422]]. Antigravity's thinking level is an ACP option
	/// value, sent in a JSON request and never on a command line: an opaque
	/// token of at most `maximum_acp_option_token_bytes`, a letter or digit
	/// followed by letters, digits, `.`, `_`, `-` or `:`, kept as reported
	/// rather than folded into Claude's and Codex's one-word form.
	[[nodiscard]] auto valid_agent_effort(agent_program aProgram, std::string_view aEffort) noexcept -> bool;

	/// \brief The effort levels offered before a harness has said its own:
	/// Claude Code 2.1's `--effort` levels and Codex's reasoning efforts as
	/// its 0.163 catalog lists them, lowest first. None for Antigravity
	/// ([[BPR-2422]]): its thinking levels come only from the signed-in
	/// session's options.
	[[nodiscard]] auto known_agent_efforts(agent_program aProgram) -> std::vector<std::string>;

	/// \brief Where a searched-for program was found. One answer for every
	/// program, so `claude_found_in` keeps its name for the Claude rows.
	using agent_found_in = claude_found_in;

	/// \brief One place to look for a program, in search order.
	using agent_search_candidate = claude_search_candidate;

	/// \brief [[BPR-1748]]. The fixed usual install folders a Codex
	/// launch searches after `PATH`, in order.
	///
	/// \details As for Claude, a macOS application opened from the Finder gets
	/// a `PATH` that holds none of them. On POSIX: `HOME/.local/bin`,
	/// `/opt/homebrew/bin` and `/usr/local/bin` (Homebrew, and npm's global
	/// folder under a Homebrew or installer Node) and `HOME/.npm-global/bin`.
	/// On Windows `HOME\.local\bin`; npm's `codex.cmd` is a script and never
	/// runs. A `HOME` folder is left out when `aHome` is not absolute.
	[[nodiscard]] auto usual_codex_folders(std::string_view aHome, agent_wrapper_platform aPlatform) -> std::vector<std::string>;

	/// \brief RFC-BPR-0131 ([[BPR-2426]]). The usual install folder an
	/// Antigravity CLI launch searches after `PATH`: where Google's installer
	/// puts `agy`.
	///
	/// \details On POSIX `HOME/.local/bin`. On Windows
	/// `LOCALAPPDATA\agy\bin`, the official `install.ps1`'s folder, or
	/// `HOME\AppData\Local\agy\bin` when `aLocalAppData` is empty or not
	/// absolute (existing discovery is given only the home folder). A folder
	/// whose base is not absolute is left out.
	[[nodiscard]] auto usual_antigravity_folders(std::string_view aHome, std::string_view aLocalAppData, agent_wrapper_platform aPlatform) -> std::vector<std::string>;

	/// \brief [[BPR-1748]]. The ordered places a launch of `aProgram`
	/// with no saved path looks for it: `aPathVariable`'s entries, then
	/// `aUsualFolders`, under exactly the rules `claude_search_candidates`
	/// states, with the program's own name (`claude`, `codex` or `agy`, with
	/// `.exe` on Windows).
	[[nodiscard]] auto agent_search_candidates(agent_program aProgram, std::string_view aPathVariable, std::span<const std::string> aUsualFolders,
											   agent_wrapper_platform aPlatform) -> std::vector<agent_search_candidate>;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_AGENT_WRAPPER_HPP
