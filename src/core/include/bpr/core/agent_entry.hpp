#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_AGENT_ENTRY_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_AGENT_ENTRY_HPP

#include "bpr/core/agent_profile.hpp"
#include "bpr/core/agent_run_policy.hpp"
#include "bpr/core/agent_setup.hpp"
#include "bpr/core/agent_wrapper.hpp"
#include "bpr/core/launch_profile.hpp"
#include "bpr/core/skill_delivery.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace bpr::core {
	/// \brief [[BPR-1753]], owner amendment 2026-10-23 ("I should be
	/// able to define more than one custom agent"). The bounds of a profile's
	/// agent list.
	inline constexpr std::size_t   maximum_agent_entries              = 16U;
	inline constexpr std::uint32_t maximum_agent_entry_id             = 64U;
	inline constexpr std::size_t   maximum_agent_entry_name_bytes     = 64U;
	inline constexpr std::size_t   maximum_agent_entry_arguments      = 16U;
	inline constexpr std::size_t   maximum_agent_entry_argument_bytes = 256U;

	/// \brief One agent the reviewer added: a name they chose, the protocol it
	/// speaks, the program that runs it and the fixed arguments it is always
	/// given, and the model and effort it runs with by default.
	///
	/// \details Two entries may run the same program: a wrapper given nothing
	/// for Claude models and `--codex` for Codex ones is "Work Claude" and
	/// "Work Codex". The arguments are fixed per entry and come before the
	/// protocol's own; nothing from a pull request, a question or a
	/// preference is put into them, and no shell runs them. An empty program
	/// is a preset's own (`claude` or `codex`), looked for at each launch as
	/// before. No field could hold a credential.
	struct agent_entry
	{
		/// Stable while the entry exists, from 1 to `maximum_agent_entry_id`.
		std::uint32_t            Id = 0U;
		std::string              Name;
		agent_protocol           Protocol = agent_protocol::claude_stream_json;
		std::string              Program;
		std::vector<std::string> Arguments;
		/// Empty: the agent's own default.
		std::string Model;
		std::string Effort;
		/// The popular agent it was added as (Claude Code or Codex); none for
		/// a custom agent.
		std::optional<setup_agent> Preset;
		/// Owner decision 2026-10-23: a custom agent's own check, fixed
		/// arguments its program is run with by setup and must exit 0 to; none
		/// checks only that the program can be launched. A popular agent keeps
		/// its sign-in status check and has none.
		std::vector<std::string> CheckArguments;
		/// [[BPR-1918]] (owner, 2026-11-06: "If we're going to build
		/// something strict which should have an opt out for custom agents at
		/// least"). Off, a writing or read-only run of this custom agent
		/// reports what a wrapper's or policy's settings let it do instead of
		/// ending on it (`application::agent_run_checks::relaxed`). A popular
		/// agent keeps strict checks: only a custom agent may turn them off.
		bool StrictRunChecks = true;
		/// [[BPR-2007]], RFC-BPR-0104 (owner, 2026-11-10: "Should start on,
		/// can have that initial state be a setting in the agent settings").
		/// Whether a pull request the reviewer has not changed starts with the
		/// scratch folder on. On for a new agent and one carried over.
		bool ScratchStarts = true;
		/// [[BPR-2008]]. Build and run tests: off until the reviewer turns it
		/// on; then a disposable checkout asks once per pull request.
		bool BuildsAndTests = false;
		/// [[BPR-2139]], RFC-BPR-0104 (owner, 2026-11-12). Off for a new
		/// agent and one carried over.
		agent_mcp_servers McpServers = agent_mcp_servers::off;
		/// RFC-BPR-0132 ([[BPR-2436]], owner, 2026-11-30). Off for a new
		/// agent and a carried-over Antigravity CLI entry; own configuration
		/// for a carried-over Claude Code or Codex entry.
		agent_web_search WebSearch = agent_web_search::off;
		/// RFC-BPR-0143 ([[BPR-2565]]). Check tools: names of servers, or of
		/// one tool of a server, from the agent's own MCP configuration, as
		/// the reviewer wrote them (`server`, `server/tool`). Empty for a new
		/// agent and one carried over; only a protocol that can limit a
		/// launch to them takes any (`check_tools_supported`). Names only:
		/// never a server's definition, address or credential.
		std::vector<std::string> CheckTools;
		/// [[BPR-2140]], RFC-BPR-0107. Where a built-in prompt's
		/// instructions go; the message is the fallback for a wrapper that
		/// drops the system prompt.
		agent_instruction_delivery Instructions = agent_instruction_delivery::system_prompt;
		/// [[BPR-2463]] (owner, 2026-12-01: "Lets make native skill loading
		/// the default and keep copying as a deprecated fallback setting in
		/// case the agent doesn't support it."). How a skill a prompt names
		/// reaches this agent's runs. Native for a new agent and one carried
		/// over; a run that cannot load one copies it and says why
		/// (`decide_skill_delivery`).
		skill_delivery Skills = skill_delivery::native;
		/// [[BPR-2307]] (owner, 2026-11-19: "Sure", to "May a custom agent
		/// turn off Codex's own sandbox and rely on the launcher's?"). Off by
		/// default. On, a granted run of this custom Codex agent turns Codex's
		/// own sandbox off (`core::codex_sandbox_mode::launcher`), so the
		/// grant is held only by the launcher its program runs Codex in. A
		/// read-only run stays read-only. A popular agent, and any agent that
		/// does not speak a Codex protocol, may not turn it on.
		bool RelyOnLauncherSandbox = false;
		/// RFC-BPR-0134 ([[BPR-2481]]). How this entry's command line is
		/// written where it differs from its Standard (`standard_for` its
		/// protocol, custom or not); none for an entry on its Standard, which
		/// is every new and every carried-over one. Its Delivery is
		/// `Instructions` and `Skills` above, never held here twice
		/// (`entry_launch_profile` joins them). A launch profile is not a
		/// capability: Scratch folder starts, MCP servers, Web search, Strict
		/// run checks and Rely on the launcher's sandbox stay the entry's own.
		std::optional<launch_profile> Launch;
		/// RFC-BPR-0134 ([[BPR-2484]]). The kept result of Test this agent:
		/// the profile it tested, the version the agent reported and when.
		/// None until tested. Not a setting: a Profile Settings file never
		/// carries it.
		std::optional<launch_test_record> LastTest;
		/// Host-minted incarnation; replacement/reset never inherits a reused slot.
		std::string Identity;

		auto operator<=>(const agent_entry&) const = default;
	};

	enum class agent_entry_refusal : std::uint8_t {
		invalid_name,
		duplicate_name,
		/// A program that is not an absolute path the wrapper rules accept.
		invalid_program,
		/// A custom agent, or the plain-text harness, needs a program.
		no_program,
		invalid_argument,
		too_many_arguments,
		invalid_model,
		/// An effort the protocol's agent does not take.
		invalid_effort,
		too_many_entries,
		unknown_entry,
		/// [[BPR-1918]]. A popular agent keeps strict run checks.
		relaxed_popular_agent,
		/// [[BPR-2307]]. Only a custom Codex agent may rely on its
		/// launcher's sandbox.
		launcher_sandbox_not_custom_codex,
		/// RFC-BPR-0132 ([[BPR-2436]]). This protocol does not offer that
		/// Web search setting (for example own configuration on Antigravity
		/// CLI, or Search only on Codex).
		unsupported_web_search,
		/// [[BPR-2254]]. The saved agents could not be read, so no change to
		/// them can be kept.
		settings_unreadable,
		/// RFC-BPR-0134 ([[BPR-2481]], AC15). The entry's launch profile is
		/// not its Standard's, holds its Delivery twice, or says something
		/// `inspect_launch_profile` refuses (a reviewer's argument that
		/// widens web search among them). It cannot be saved.
		invalid_launch_profile,
		/// RFC-BPR-0134 ([[BPR-2483]], AC04). Rendered for some kind of run,
		/// the entry's command line breaks one of the argument checks
		/// (`application::inspect_entry_launches` names which). It cannot be
		/// saved.
		launch_breaks_checks,
		/// RFC-BPR-0143 ([[BPR-2565]]). A Check tools name that cannot be
		/// read, given twice or past the bound, or names on an agent whose
		/// protocol cannot limit a launch to them (`inspect_check_tools`).
		invalid_check_tools,
	};
	[[nodiscard]] auto stable_name(agent_entry_refusal aRefusal) noexcept -> std::string_view;
	/// \brief One line for the reviewer.
	[[nodiscard]] auto describe(agent_entry_refusal aRefusal) noexcept -> std::string_view;

	/// \brief Which program's model and effort names a protocol takes:
	/// Claude's, Codex's, Antigravity's, or none (the plain-text harness
	/// takes neither).
	///
	/// \details Only the model and effort pickers follow this. Whether a
	/// protocol takes BetterPullReview's other per-agent settings is
	/// `protocol_capabilities`' to say ([[BPR-2422]]).
	[[nodiscard]] auto entry_settings_program(agent_protocol aProtocol) noexcept -> std::optional<agent_program>;

	/// \brief RFC-BPR-0131 ([[BPR-2422]]). The per-agent settings a
	/// protocol's launches carry, each decided apart, so enabling one never
	/// enables another.
	///
	/// \details Claude's stream JSON and both Codex protocols take all four;
	/// the plain-text harness takes none. Antigravity's ACP takes a model and
	/// effort and nothing else yet: scratch writes, builds, the agent's own MCP
	/// servers and system-prompt delivery are deferred until each qualifies
	/// against its workspace, grant, MCP and run-mode contracts, so a stored
	/// setting for one of them never applies. Its instructions go in the
	/// message.
	struct agent_protocol_capabilities
	{
		/// Whose model and effort names it takes (`entry_settings_program`).
		std::optional<agent_program> Settings;
		/// The scratch folder and Build and run tests grants (RFC-BPR-0104),
		/// for this program; none when no grant applies.
		std::optional<agent_program> Grants;
		/// The agent's own MCP servers when its setting says so.
		bool PersonalMcp = false;
		/// A built-in prompt's instructions as a system prompt or developer
		/// instructions, when the setting says so.
		bool SystemPrompt = false;

		auto operator<=>(const agent_protocol_capabilities&) const = default;
	};

	[[nodiscard]] auto protocol_capabilities(agent_protocol aProtocol) noexcept -> agent_protocol_capabilities;

	/// \brief RFC-BPR-0132 ([[BPR-2436]]). Whether `aProtocol` offers
	/// `aWebSearch`: Claude Code offers Off, Search only and own
	/// configuration; Codex offers Off and own configuration (its native
	/// web_search tool bundles open_page page fetches); Antigravity CLI offers
	/// Off and Search only (never own configuration); the plain-text harness
	/// offers Off only.
	[[nodiscard]] auto web_search_supported(agent_protocol aProtocol, agent_web_search aWebSearch) noexcept -> bool;

	/// \brief RFC-BPR-0132 ([[BPR-2436]]). The Web search value assigned to an
	/// entry carried over from before RFC-BPR-0132: own configuration for
	/// Claude Code and Codex, Off for Antigravity CLI and the plain-text
	/// harness.
	[[nodiscard]] auto migrated_web_search_for(agent_protocol aProtocol) noexcept -> agent_web_search;

	/// \brief RFC-BPR-0134 ([[BPR-2481]]). The launch profile \p aEntry
	/// launches with: its `Launch`, or its Standard, with its Instructions
	/// and Skills settings as the profile's Delivery. None for the
	/// plain-text harness, which is given no arguments. An entry with the
	/// system prompt and native skills on its Standard gives a profile that
	/// differs in nothing (`launch_profile_differs`).
	[[nodiscard]] auto entry_launch_profile(const agent_entry& aEntry) -> std::optional<launch_profile>;
	/// \brief RFC-BPR-0134 ([[BPR-2481]]). \p aEntry with its `Launch` kept
	/// to what its protocol and kind allow, after an edit changed either: a
	/// profile of another protocol is dropped, one of the same protocol moves
	/// to the entry's Standard, an agent added as itself sends the hardening
	/// part (decision 6), and a profile left saying nothing is none.
	[[nodiscard]] auto fit_entry_launch(agent_entry aEntry) -> agent_entry;

	/// \brief RFC-BPR-0134 ([[BPR-2485]], AC09). \p aEntry with
	/// \p aRemedy's edit made, as Keep this fix saves it: a delivery remedy
	/// becomes its Instructions or Skills setting, any other its `Launch`,
	/// fitted (`fit_entry_launch`). Its identity, and so its conversations,
	/// are kept. None when the remedy is not an edit or not one for it, or
	/// the result is refused (`inspect_agent_entry`).
	[[nodiscard]] auto entry_with_launch_remedy(agent_entry aEntry, launch_remedy aRemedy) -> std::optional<agent_entry>;

	/// \brief Why one entry may not be kept, or nothing.
	[[nodiscard]] auto inspect_agent_entry(const agent_entry& aEntry) -> std::optional<agent_entry_refusal>;
	/// \brief Why a list may not be kept: an entry it refuses, a name twice,
	/// an identity twice, or more entries than its bound.
	[[nodiscard]] auto inspect_agent_entries(std::span<const agent_entry> aEntries) -> std::optional<agent_entry_refusal>;

	/// \brief The profile an entry launches as: one fixed slot per protocol
	/// and identity, so every host is told every slot once, at composition.
	[[nodiscard]] auto entry_profile_id(agent_protocol aProtocol, std::uint32_t aId) noexcept -> agent_profile_id;
	[[nodiscard]] auto entry_profile_id(const agent_entry& aEntry) noexcept -> agent_profile_id;
	/// \brief Whether a profile is an entry's slot rather than a built-in one.
	[[nodiscard]] auto is_agent_entry_profile(agent_profile_id aProfile) noexcept -> bool;
	/// \brief The entry a profile is the slot of, in `aEntries`, or none.
	[[nodiscard]] auto entry_of_profile(std::span<const agent_entry> aEntries, agent_profile_id aProfile) noexcept -> const agent_entry*;
	/// \brief Every entry slot: for each protocol, one profile per identity,
	/// with the built-in profile's environment and program name.
	[[nodiscard]] auto agent_entry_profiles() -> std::vector<agent_profile>;
	/// \brief An entry's slot, named as the reviewer named the entry.
	[[nodiscard]] auto entry_profile(const agent_entry& aEntry) -> agent_profile;

	/// \brief Adds `aEntry` at the end under the smallest free identity.
	[[nodiscard]] auto add_agent_entry(std::vector<agent_entry> aEntries, agent_entry aEntry) -> std::expected<std::vector<agent_entry>, agent_entry_refusal>;
	/// \brief Replaces the entry with `aEntry`'s identity, in its place.
	[[nodiscard]] auto update_agent_entry(std::vector<agent_entry> aEntries, agent_entry aEntry) -> std::expected<std::vector<agent_entry>, agent_entry_refusal>;
	[[nodiscard]] auto remove_agent_entry(std::vector<agent_entry> aEntries, std::uint32_t aId) -> std::expected<std::vector<agent_entry>, agent_entry_refusal>;
	/// \brief Moves one entry up (`aDelta` -1) or down (1), staying in the list.
	[[nodiscard]] auto move_agent_entry(std::vector<agent_entry> aEntries, std::uint32_t aId, int aDelta) -> std::expected<std::vector<agent_entry>, agent_entry_refusal>;

	/// \brief A popular agent as an entry: Claude Code, or Codex speaking the
	/// chosen protocol, under its plain name, running `aProgram` (empty: its
	/// own program, looked for).
	[[nodiscard]] auto preset_agent_entry(setup_agent aPreset, codex_protocol_choice aCodex, std::string aProgram) -> agent_entry;
	/// \brief The entry in `aEntries` that is the preset, if any.
	[[nodiscard]] auto find_preset_entry(std::span<const agent_entry> aEntries, setup_agent aPreset) noexcept -> const agent_entry*;

	/// \brief One card of the setup's Agent step: an agent in the list, or a
	/// popular agent found on this computer and not added yet.
	struct agent_setup_choice
	{
		/// The entry it is; 0 for a found agent not in the list.
		std::uint32_t Entry = 0U;
		setup_agent   Agent = setup_agent::claude_code;
		std::string   Name;
		/// The program it runs: an entry's own, else where its popular agent
		/// was found. Empty when a popular agent's program was not found.
		std::string Path;
		/// How the program is known; none when it was not found.
		std::optional<agent_found_how> How;
		/// The host policy's verdict for the protocol it speaks.
		agent_invocation_verdict Verdict;
		/// It is the agent the setup has chosen.
		bool Chosen = false;

		auto operator<=>(const agent_setup_choice&) const = default;
	};

	/// \brief What the Agent step's cards are decided from, as the host knows it.
	struct agent_setup_choice_facts
	{
		std::span<const agent_entry> Entries;
		/// The entry setup chose, or 0.
		std::uint32_t Preferred = 0U;
		/// The kind of agent setup chose, if any.
		std::optional<setup_agent> Chosen;
		/// What detection found for the rows (a saved program wins).
		std::span<const agent_detection> Found;
		/// Where each popular agent's own program was found by searching,
		/// whatever program setup saved for its kind.
		std::span<const agent_detection> Located;
		std::span<const agent_profile>   Profiles;
		std::optional<agent_host_policy> Policy;
		codex_protocol_choice            Codex = codex_protocol_choice::app_server;
	};

	/// \brief The Agent step's cards, from the agent list and what was found.
	///
	/// \details Owner report ("If I add an agent through agent settings, the
	/// agent setup wizard doesn't update to show it"): the step offers every
	/// entry, in list order, so an agent added, edited or removed in Settings
	/// is what the step shows. An entry with a program of its own shows that
	/// program; a popular agent's entry shows where `Located` found its
	/// program, or none. After the entries come the popular agents in
	/// `Located` that have no entry yet (picking one adds it), Claude Code,
	/// Codex then Antigravity CLI ([[BPR-2426]]), then a saved
	/// plain-text harness in `Found` that no entry runs. Each card carries the
	/// verdict for its protocol's built-in profile; one with no such profile is
	/// refused as unknown. The chosen card is the `Preferred` entry when it is
	/// of the `Chosen` kind, else that kind's popular entry, else that kind's
	/// found card; none when `Chosen` is none. A path that is empty or longer
	/// than `maximum_agent_text_bytes` is not a found program.
	[[nodiscard]] auto agent_setup_choices(const agent_setup_choice_facts& aFacts) -> std::vector<agent_setup_choice>;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_AGENT_ENTRY_HPP
