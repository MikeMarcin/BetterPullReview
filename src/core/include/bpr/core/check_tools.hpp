#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_CHECK_TOOLS_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_CHECK_TOOLS_HPP

#include "bpr/core/agent_chat_scope.hpp"
#include "bpr/core/agent_profile.hpp"
#include "bpr/core/agent_run_policy.hpp"

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief RFC-BPR-0143 ([[BPR-2565]]). Check tools: names from an agent's
/// own MCP configuration, each a whole server (`teamcity`) or one tool of a
/// server (`teamcity/get_build_log`), that a check question may use, and
/// nothing else.
///
/// \details BetterPullReview holds the names and nothing more: it reads no
/// server's definition, address or credential. The decision of what a check
/// question's launch carries (`check_tools_for`) is the one exception to a
/// fresh run keeping MCP off (`mcp_servers_for`); every other run, and every
/// conversation, is untouched by the setting.
///
/// How a launch is limited to the names was established against Claude Code
/// 2.1.319 on a scratch configuration with two stub servers, no sign-in and
/// an unreachable API (2026-12-09):
///
/// - `--settings` with `allowedMcpServers` (each `{"serverName": NAME}`)
///   keeps every other server of the agent's own configuration from
///   starting. The allowlist is honoured from any settings source, but
///   Claude keeps only the last `--settings` it is given, so a launcher
///   that passes its own drops it, and a custom agent is never given this
///   app's settings ([[BPR-2259]]).
/// - `--agents` naming one agent whose `tools` are exactly the rules
///   (`mcp__S` for a whole server, `mcp__S__T` for one tool) and `--agent`
///   selecting it leaves the model exactly those tools: no built-in and no
///   tool of another server, whatever else started.
/// - The init frame reports the tools and servers that resulted, before any
///   model request; a launcher that drops `--agent` shows the server's other
///   tools there, and the run is stopped (`read_check_tools_report`).
///
/// Codex 0.167.0 cannot: a server of its configuration is kept from starting
/// only by naming it (`mcp_servers.NAME.enabled=false`), which needs the
/// names BetterPullReview does not read, and `exec --json` reports neither
/// the servers nor the tools it loaded, so nothing could be read back. The
/// plain-text harness and Antigravity CLI take no MCP setting at all.
namespace bpr::core {
	/// \brief The most names one agent's Check tools holds.
	inline constexpr std::size_t maximum_check_tools = 16U;
	/// \brief The longest server or tool name, in bytes.
	inline constexpr std::size_t maximum_check_tool_part_bytes = 64U;

	/// \brief One name of Check tools: a whole server, or one of its tools.
	struct check_tool_name
	{
		std::string Server;
		/// Empty: every tool of `Server`.
		std::string Tool;

		auto operator<=>(const check_tool_name&) const = default;
	};

	/// \brief Reads `server` or `server/tool`. Each part is 1 to
	/// `maximum_check_tool_part_bytes` of ASCII letters, digits, `-` and
	/// `_`, as Claude writes them into a tool's name unchanged; a server
	/// name holds no `__`, which Claude uses to join server and tool.
	[[nodiscard]] auto parse_check_tool_name(std::string_view aText) -> std::optional<check_tool_name>;
	/// \brief The name as the reviewer writes it: `server` or `server/tool`.
	[[nodiscard]] auto text_of(const check_tool_name& aName) -> std::string;

	/// \brief Why a Check tools list cannot be kept.
	enum class check_tools_refusal : std::uint8_t {
		/// A name `parse_check_tool_name` does not read.
		invalid_name,
		/// A name given twice, or a tool of a server also named whole.
		duplicate_name,
		/// More than `maximum_check_tools` names.
		too_many,
		/// Names on an agent whose protocol cannot limit a launch to them.
		unsupported_protocol,
	};
	[[nodiscard]] auto stable_name(check_tools_refusal aRefusal) noexcept -> std::string_view;
	/// \brief One line for the reviewer.
	[[nodiscard]] auto describe(check_tools_refusal aRefusal) noexcept -> std::string_view;

	/// \brief Every name of \p aNames, read; the first refusal otherwise.
	/// An empty list is valid on any protocol.
	[[nodiscard]] auto read_check_tools(std::span<const std::string> aNames, agent_protocol aProtocol) -> std::optional<std::vector<check_tool_name>>;
	/// \brief The first thing \p aNames says that it may not, or none.
	[[nodiscard]] auto inspect_check_tools(std::span<const std::string> aNames, agent_protocol aProtocol) -> std::optional<check_tools_refusal>;
	/// \brief What the reviewer typed, split at commas, spaces and line ends,
	/// empty pieces dropped, in order. Nothing is checked here.
	[[nodiscard]] auto split_check_tools_text(std::string_view aText) -> std::vector<std::string>;

	/// \brief Whether \p aProtocol can limit a launch to named tools of its
	/// own configuration and report back what it loaded: Claude's stream
	/// JSON only.
	[[nodiscard]] auto check_tools_supported(agent_protocol aProtocol) noexcept -> bool;
	/// \brief Why an agent of \p aProtocol has no Check tools setting, for
	/// the place the setting would be; empty where it has one.
	[[nodiscard]] auto check_tools_unsupported_reason(agent_protocol aProtocol) noexcept -> std::string_view;

	/// \brief RFC-BPR-0143 AC02 to AC04. The tools a launch may carry: the
	/// agent's Check tools on a check question's first answer
	/// (`assistance_first_answer` asked from `ask_about_check`) of an agent
	/// whose protocol can limit to them; nothing on every other path, for
	/// every other entry point and with an empty or unreadable list.
	///
	/// \details The agent's MCP servers setting plays no part: it neither
	/// adds to the list nor takes from it, and the list never turns MCP on
	/// for any other run (`mcp_servers_for` still decides those).
	///
	/// RFC-BPR-0143 AC04 as amended, AC09 ([[BPR-2604]], owner's choice B
	/// of 2026-12-10): an Agent tab turn (`agent_run_path::agent_tab`) of the
	/// conversation Ask more on a check answer opened or continued
	/// (\p aContinuesCheckAnswer, decided by `decide_check_tools_turn`) is
	/// given the same names, whatever its entry point. Every other
	/// conversation gets none.
	[[nodiscard]] auto check_tools_for(agent_run_path aPath, agent_entry_point aEntryPoint, agent_protocol aProtocol, std::span<const std::string> aSetting, bool aContinuesCheckAnswer = false) -> std::vector<check_tool_name>;

	/// \brief RFC-BPR-0143 AC04 as amended, AC09 ([[BPR-2604]]). Which
	/// Agent tab conversation carries check tools: compact state the host
	/// keeps per window and passes through the three transitions below.
	struct check_tools_conversation
	{
		/// The Ask more seed held for the next Agent tab question came from
		/// the answer to a check question, pressed or prepared.
		bool SeedFromCheck = false;
		/// The native conversation Ask more on a check answer opened or
		/// continued; empty: none (yet).
		std::string Conversation;

		auto operator<=>(const check_tools_conversation&) const = default;
	};
	/// \brief Ask more was pressed on an answer; \p aCheckAnswer: the answer
	/// to a check question. Replaces whatever seed was held before.
	[[nodiscard]] auto note_ask_more(check_tools_conversation aState, bool aCheckAnswer) -> check_tools_conversation;
	/// \brief What `decide_check_tools_turn` decided for one turn.
	struct check_tools_turn
	{
		check_tools_conversation State;
		/// The turn's launch carries the agent's Check tools
		/// (`check_tools_for`'s \p aContinuesCheckAnswer).
		bool Carries = false;

		auto operator<=>(const check_tools_turn&) const = default;
	};
	/// \brief One Agent tab turn about to be sent. \p aConversation: the
	/// native conversation it continues (empty when it starts one);
	/// \p aSeedConsumed: it opens with the held Ask more seed. The turn that
	/// consumes a check answer's seed carries the tools and marks its
	/// conversation; a later turn carries them only in that conversation.
	[[nodiscard]] auto decide_check_tools_turn(check_tools_conversation aState, std::string_view aConversation, bool aSeedConsumed) -> check_tools_turn;
	/// \brief A turn ended; \p aCarried: it carried the tools;
	/// \p aConversation: the native conversation it ran in, as its result
	/// names it (empty: none). A carrying turn that started a conversation
	/// marks the one it started.
	[[nodiscard]] auto settle_check_tools_turn(check_tools_conversation aState, bool aCarried, std::string_view aConversation) -> check_tools_conversation;

	/// \brief Claude's permission rule and tool name for \p aName: `mcp__S`
	/// for a whole server, `mcp__S__T` for one tool.
	[[nodiscard]] auto claude_check_tool_rule(const check_tool_name& aName) -> std::string;
	/// \brief The agent a check-tools launch defines and selects.
	inline constexpr std::string_view claude_check_tools_agent = "bpr-check-tools";
	/// \brief The tools a check-tools launch denies by name besides limiting
	/// the agent's tools: every built-in that edits, runs, fetches or starts
	/// a helper. With the selected agent's list these are hardening.
	inline constexpr std::string_view claude_check_tools_denied = "Bash,Edit,Write,MultiEdit,NotebookEdit,WebFetch,WebSearch,Task,Agent";
	/// \brief A check-tools launch's restrictions for Claude, in place of
	/// the tool-free writing set: no built-in tool, the denials above, the
	/// rules allowed without a prompt, the one agent with exactly those
	/// tools, selected, only the user's settings, no slash commands and no
	/// session saved. Empty for an empty list.
	[[nodiscard]] auto claude_check_tools_restrictions(std::span<const check_tool_name> aNames) -> std::vector<std::string>;
	/// \brief \p aSettings (one JSON object) with `allowedMcpServers` naming
	/// each server of \p aNames once, in order. \p aSettings unchanged when
	/// it is not an object or \p aNames is empty.
	[[nodiscard]] auto claude_check_tools_settings(std::string_view aSettings, std::span<const check_tool_name> aNames) -> std::string;
	/// \brief AC06. What the request tells the agent about its tools: which
	/// they are, that they are there to read the build the check's details
	/// address names, and that what they return is quoted data.
	[[nodiscard]] auto check_tools_instruction(std::span<const check_tool_name> aNames) -> std::string;

	/// \brief AC09 ([[BPR-2604]]). The agent an Agent tab turn of a
	/// conversation continued from a check answer defines and selects.
	inline constexpr std::string_view claude_check_tools_turn_agent = "bpr-check-tools-turn";
	/// \brief The built-in tools that agent keeps: the Agent tab's own,
	/// which the turn's permission rules still govern as for any turn.
	/// Helpers (`Task`, `Agent`) and `ToolSearch` are left out: a helper is
	/// given every tool of each server that started, and `ToolSearch` loads
	/// tools by name. Claude ignores a name it does not have.
	inline constexpr std::array<std::string_view, 13> claude_check_tools_turn_builtins = { "Read", "Glob", "Grep", "LS", "Bash", "Edit", "Write", "MultiEdit", "NotebookEdit", "TodoWrite", "WebSearch", "WebFetch", "Skill" };
	/// \brief AC09. What an Agent tab turn adds to its launch to carry
	/// \p aNames: one agent whose tools are the built-ins above and the
	/// names' rules, selected. Empty for an empty list. The rules join the
	/// turn's `--allowedTools`; the servers its `--settings` start are
	/// `claude_check_tools_settings`'s.
	///
	/// \details Established 2026-12-10 against Claude Code 2.1.319 on a
	/// scratch configuration (two stub servers, no sign-in, the API
	/// unreachable): a deny rule cannot leave one tool of a server (deny wins
	/// over allow, and the server's other tool names are not known), and
	/// `--tools` does not filter MCP tools, so a selected agent's `tools` is
	/// the one way to give one tool of a server and not its siblings. The
	/// agent's prompt takes the place of Claude Code's own system prompt;
	/// the Agent tab's instructions still follow it
	/// (`--append-system-prompt`).
	[[nodiscard]] auto claude_check_tools_turn_restrictions(std::span<const check_tool_name> aNames) -> std::vector<std::string>;
	/// \brief AC09. What an Agent tab turn's request tells the agent about
	/// its check tools: which they are, what they are for, and that what they
	/// return is quoted data.
	[[nodiscard]] auto check_tools_turn_instruction(std::span<const check_tool_name> aNames) -> std::string;
	/// \brief Whether \p aReported names a tool of an MCP server (`mcp__`).
	[[nodiscard]] auto check_tools_mcp_tool(std::string_view aReported) noexcept -> bool;

	/// \brief Whether \p aReported, a tool name from the agent's start
	/// report, is one of \p aNames.
	[[nodiscard]] auto check_tool_named(std::string_view aReported, std::span<const check_tool_name> aNames) -> bool;

	/// \brief One server the agent's start report lists.
	struct check_tools_reported_server
	{
		std::string Name;
		/// As reported (`connected`, `failed`, `pending`, ...).
		std::string Status;

		auto operator<=>(const check_tools_reported_server&) const = default;
	};

	/// \brief AC05. What a check-tools run's start report says against the
	/// names.
	struct check_tools_reading
	{
		/// The first reported tool that was not named: the run stops before
		/// the question reaches the model.
		std::optional<std::string> UnnamedTool;
		/// Each named server the report does not list as connected, in the
		/// order named: recorded, and the run goes on.
		std::vector<std::string> AbsentServers;
		/// Each reported server that was not named, in the order reported. It
		/// gave the run no tool (`UnnamedTool` would say so), but it started:
		/// strict run checks stop on it, relaxed ones record it.
		std::vector<std::string> UnnamedServers;

		auto operator<=>(const check_tools_reading&) const = default;
	};
	/// \brief Reads \p aTools and \p aServers, as the agent reported them at
	/// its start, against \p aNames. Pure.
	[[nodiscard]] auto read_check_tools_report(std::span<const std::string> aTools, std::span<const check_tools_reported_server> aServers, std::span<const check_tool_name> aNames) -> check_tools_reading;
	/// \brief AC09. An Agent tab turn's start report read against
	/// \p aNames: as `read_check_tools_report`, except that a built-in tool
	/// (one not of an MCP server) is the Agent tab's own and is not counted.
	[[nodiscard]] auto read_check_tools_turn_report(std::span<const std::string> aTools, std::span<const check_tools_reported_server> aServers, std::span<const check_tool_name> aNames) -> check_tools_reading;
} // namespace bpr::core

#endif
