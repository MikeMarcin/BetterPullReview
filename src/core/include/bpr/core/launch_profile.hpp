#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_LAUNCH_PROFILE_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_LAUNCH_PROFILE_HPP

#include "bpr/core/agent_profile.hpp"
#include "bpr/core/agent_run_policy.hpp"
#include "bpr/core/skill_delivery.hpp"

#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief RFC-BPR-0134 ([[BPR-2479]]). How an agent's command line is
/// written, as data: a launch profile kept with the agent entry, rendered
/// with what one run needs by one pure function.
///
/// \details The core still decides what a launch must say (print mode, the
/// folders a run was granted, the rules, the restrictions, the instructions,
/// the model): that is the `launch_intent`. The profile decides only how it
/// is written: the order of its parts, the spelling a catalogue offers for
/// an option, whether a hardening part is sent, and the reviewer's own
/// arguments between parts. The argument checks
/// (`inspect_claude_arguments`, `inspect_codex_sandbox_arguments`,
/// `inspect_codex_web_search_arguments`, `inspect_antigravity_arguments`)
/// run on the rendering, whatever the profile.
namespace bpr::core {
	/// \brief One unit of meaning in a launch. The stable names are the ids a
	/// profile refers to. `fixed` (the entry's own Arguments, always first)
	/// and `yours` (the reviewer's groups between parts) are not parts: they
	/// have no place in an order.
	enum class launch_part : std::uint8_t {
		/// Claude: `-p`.
		print,
		/// Claude: the staged skills folder for the file tools and as the
		/// one plugin ([[BPR-2463]]).
		skills_folder,
		/// A restricted run's fixed set: Claude's tool-free or read-only
		/// restrictions, which carry their own settings source, MCP-off and
		/// session options; Codex `exec`'s read-only sandbox; Antigravity's
		/// record options other than the review agent.
		restrictions,
		/// Claude: this app's `--settings` on a restricted run. The one
		/// hardening part: a custom agent's Standard does not send it
		/// ([[BPR-2259]]).
		writing_settings,
		/// Claude: the scratch folder a grant gives.
		scratch_folder,
		/// Claude: one allow list and one deny list, the grant's rules and
		/// the Web search setting's merged ([[BPR-2437]]).
		tool_rules,
		/// No MCP server loads on an unrestricted run.
		mcp_off,
		/// Claude `--no-session-persistence`; Codex `--ephemeral`.
		session,
		/// Claude `--append-system-prompt`; Codex `developer_instructions`.
		instructions,
		/// Claude: the stream JSON formats.
		format,
		/// The model and effort.
		model,
		/// Claude: the user-only settings source of an unrestricted run in a
		/// pull request's checkout. A restricted run names it inside its
		/// restrictions: the one order cannot place both ([[BPR-2242]]).
		settings_read,
		/// Codex `exec --json` or `app-server`; Antigravity `acp`.
		subcommand,
		/// Codex `exec`: `--cd` and the folder the host starts it in.
		work_folder,
		/// Codex: the pull request's checkout named untrusted.
		untrusted_project,
		/// Codex: the web search overrides of a run whose web search is Off.
		web_search,
		/// Codex: the sandbox a granted run is given ([[BPR-2307]]).
		sandbox,
		/// Codex `exec`: `-`, the prompt on standard input.
		stdin_marker,
		/// Antigravity: BetterPullReview's own settings folder ([[BPR-2429]]).
		settings_folder,
		/// Antigravity: the review agent file ([[BPR-2431]]).
		review_agent,
		/// Claude `--resume ID`, last; Codex `exec`'s `resume ID` before
		/// `-`. Split from `session`, which stands elsewhere in both.
		resume,
	};
	inline constexpr std::size_t launch_part_count = 21U;
	static_assert(static_cast<std::size_t>(launch_part::resume) + 1U == launch_part_count, "launch_part_count must cover every part");
	[[nodiscard]] auto stable_name(launch_part aPart) noexcept -> std::string_view;
	[[nodiscard]] auto parse_launch_part(std::string_view aName) noexcept -> std::optional<launch_part>;

	/// \brief The built-in profiles. A profile names one as its base and
	/// keeps only what differs from it.
	enum class launch_standard : std::uint8_t {
		/// Claude Code added as itself.
		claude_code,
		/// Every custom Claude agent: Standard with `writing_settings` not
		/// sent, what `drop_writing_settings` did before RFC-BPR-0134.
		claude_launcher,
		codex_jsonl,
		codex_app_server,
		/// Antigravity CLI added as itself, and a custom agent that speaks
		/// its ACP.
		antigravity_acp,
	};
	[[nodiscard]] auto stable_name(launch_standard aStandard) noexcept -> std::string_view;
	[[nodiscard]] auto parse_launch_standard(std::string_view aName) noexcept -> std::optional<launch_standard>;
	/// \brief The protocol a Standard writes for.
	[[nodiscard]] auto protocol_of(launch_standard aStandard) noexcept -> agent_protocol;
	/// \brief A Standard's revision. The release that changes one says so in
	/// its notes; a profile made from a later revision is refused whole.
	[[nodiscard]] auto launch_standard_revision(launch_standard aStandard) noexcept -> std::uint32_t;
	/// \brief The Standard an entry of \p aProtocol starts on; none for the
	/// plain-text harness, which is given no arguments.
	[[nodiscard]] auto standard_for(agent_protocol aProtocol, bool aCustom) noexcept -> std::optional<launch_standard>;

	/// \brief One part of a protocol's catalogue.
	struct launch_part_spec
	{
		launch_part Part = launch_part::print;
		/// A hardening part may be not sent, by a custom agent only. Every
		/// other part is rendered whenever the run needs it.
		bool Hardening = false;
	};
	/// \brief A protocol's parts in its Standard order; empty for the
	/// plain-text harness.
	[[nodiscard]] auto launch_catalogue(agent_protocol aProtocol) noexcept -> std::span<const launch_part_spec>;

	/// \brief How an option and its value are written.
	enum class launch_value_form : std::uint8_t {
		/// `--add-dir=PATH`, one argument ([[BPR-2467]]).
		joined,
		/// `--add-dir PATH`, two.
		separate,
	};
	/// \brief How a list of rules is written after its option.
	enum class launch_list_form : std::uint8_t {
		one_per_argument,
		commas,
	};

	/// \brief The reviewer's own arguments, after a part (decision 3). They
	/// may end in `{workspace}` or `{scratch}`, which the agent adapter
	/// binds to folders the host made for the launch.
	struct launch_yours
	{
		launch_part              After = launch_part::print;
		std::vector<std::string> Arguments;
		auto                     operator<=>(const launch_yours&) const = default;
	};

	inline constexpr std::size_t      maximum_launch_yours_groups         = 4U;
	inline constexpr std::size_t      maximum_launch_yours_arguments      = 16U;
	inline constexpr std::size_t      maximum_launch_yours_argument_bytes = 1024U;
	inline constexpr std::string_view launch_workspace_placeholder        = "{workspace}";
	inline constexpr std::string_view launch_scratch_placeholder          = "{scratch}";

	/// \brief A launch profile, stored as its differences from its base.
	///
	/// \details Every field is optional and overrides its base. An entry
	/// that differs in nothing follows its base, so it changes when a
	/// release improves the built-in. A part a later release adds takes its
	/// place from the built-in's order (`resolved_launch_order`).
	struct launch_profile
	{
		launch_standard Base         = launch_standard::claude_code;
		std::uint32_t   BaseRevision = 1U;
		/// The parts first to last; empty is the base's order.
		std::vector<launch_part> Order;
		/// Claude's folder options (`skills_folder`, `scratch_folder`).
		std::optional<launch_value_form> Folders;
		/// Codex `exec`'s `--cd`.
		std::optional<launch_value_form> WorkFolder;
		/// Claude's allow and deny lists.
		std::optional<launch_list_form> Rules;
		/// Claude's print mode written `--print`.
		std::optional<bool> LongPrint;
		/// Whether `writing_settings` is sent.
		std::optional<bool> WritingSettings;
		/// Delivery (decision 2, [[BPR-2481]]): where a built-in prompt's
		/// instructions go and how a named skill reaches the run. An agent
		/// entry keeps them as its Instructions and Skills settings
		/// (`entry_launch_profile`); a profile on its own (a shared one)
		/// carries them here.
		std::optional<agent_instruction_delivery> Instructions;
		std::optional<skill_delivery>             Skills;
		std::vector<launch_yours>                 Yours;

		auto operator<=>(const launch_profile&) const = default;
	};

	/// \brief A Standard with no differences.
	[[nodiscard]] auto standard_launch_profile(launch_standard aStandard) -> launch_profile;
	/// \brief The profile's order with every catalogue part it does not name
	/// placed after the part the Standard puts before it.
	[[nodiscard]] auto resolved_launch_order(const launch_profile& aProfile) -> std::vector<launch_part>;
	/// \brief Whether `writing_settings` is sent under \p aProfile.
	[[nodiscard]] auto sends_writing_settings(const launch_profile& aProfile) noexcept -> bool;
	/// \brief [[BPR-2481]]. \p aProfile with every value its base would
	/// give anyway taken out: an order that is the base's, a form, a
	/// sending or a delivery equal to the Standard's. Equal to
	/// `standard_launch_profile(Base)` exactly when it differs in nothing.
	[[nodiscard]] auto launch_profile_differences(launch_profile aProfile) -> launch_profile;
	/// \brief [[BPR-2481]]. Whether \p aProfile says anything its Standard
	/// does not. An entry whose profile does not is stored as no row.
	[[nodiscard]] auto launch_profile_differs(const launch_profile& aProfile) -> bool;

	/// \brief The first thing a profile says that it may not.
	enum class launch_profile_problem : std::uint8_t {
		/// Made from a later revision of its Standard than this build has.
		newer_revision,
		/// A part its protocol's catalogue does not list.
		unknown_part,
		/// A part named twice in its order.
		repeated_part,
		/// A form this protocol does not offer.
		form_not_offered,
		/// A hardening part not sent by an agent added as itself (decision 6).
		hardening_not_custom,
		/// More groups, arguments or bytes than the bounds allow, or an
		/// argument with a control character.
		yours_too_large,
		/// A placeholder anywhere but at the end of an argument, or one the
		/// host does not bind.
		placeholder,
		/// One of the reviewer's arguments allows a web tool or turns
		/// Codex's web search on (AC15), for every setting.
		widens_web_search,
		/// One of the reviewer's arguments names an option a required
		/// Antigravity part uses, or another folder option of Antigravity's.
		antigravity_option,
	};
	[[nodiscard]] auto stable_name(launch_profile_problem aProblem) noexcept -> std::string_view;
	/// \brief Checks a profile on its own. Pure: the first problem in the
	/// enum's order, or none. The rendered list is checked again at every
	/// launch by the argument checks.
	[[nodiscard]] auto inspect_launch_profile(const launch_profile& aProfile) -> std::optional<launch_profile_problem>;

	/// \brief What one run needs said, whatever the profile. Each field is
	/// what a part says; a part whose field is empty is not rendered.
	struct launch_intent
	{
		agent_protocol Protocol = agent_protocol::claude_stream_json;
		/// Claude: the run stages its skills (`skill_stage_placeholder`).
		bool SkillStage = false;
		/// A restricted run's fixed set, written as given.
		std::vector<std::string> Restrictions;
		/// Claude: this app's settings on a restricted run.
		std::optional<std::string> WritingSettings;
		/// Claude: the granted scratch folder.
		std::string ScratchFolder;
		/// Claude: the merged allow and deny lists.
		std::vector<std::string> AllowedTools;
		std::vector<std::string> DisallowedTools;
		bool                     McpOff = false;
		/// Claude: no session saved; Codex: `--ephemeral`.
		bool                       Fresh = false;
		std::optional<std::string> Instructions;
		std::optional<std::string> Model;
		std::optional<std::string> Effort;
		/// Claude: only the user's settings read on an unrestricted run.
		bool UserSettingsOnly = false;
		/// Codex: the `projects={…}` value naming the checkout untrusted.
		std::optional<std::string> UntrustedProjects;
		/// Codex: the run's effective web search is Off.
		bool WebSearchOff = false;
		/// Codex: the sandbox arguments `decide_codex_sandbox` chose.
		std::vector<std::string> Sandbox;
		/// Antigravity: the host's settings folder.
		std::optional<std::string> SettingsFolder;
		/// Antigravity: the admitted record's `--agent` options.
		std::vector<std::string> ReviewAgent;
		/// The native session a turn resumes ([[BPR-2308]]).
		std::optional<std::string> Resume;

		auto operator<=>(const launch_intent&) const = default;
	};

	/// \brief Where a rendered argument came from.
	struct launch_origin
	{
		enum class kind : std::uint8_t {
			fixed,
			part,
			yours,
		};
		kind        Kind                                    = kind::part;
		launch_part Part                                    = launch_part::print;
		auto        operator<=>(const launch_origin&) const = default;
	};

	/// \brief A rendered launch: its arguments and, for each, its origin.
	struct launch_rendering
	{
		std::vector<std::string>   Arguments;
		std::vector<launch_origin> Origins;
	};

	/// \brief RFC-BPR-0134. Renders \p aIntent as \p aProfile writes it,
	/// after \p aFixed. Pure and deterministic. A profile
	/// `inspect_launch_profile` refuses renders as its Standard would.
	[[nodiscard]] auto render_launch_arguments(const launch_profile& aProfile, const launch_intent& aIntent, std::span<const std::string> aFixed = { }) -> launch_rendering;

	/// \brief A TOML basic string: a quote, a backslash and every control
	/// character escaped ([[BPR-2007]]).
	[[nodiscard]] auto toml_basic_string(std::string_view aText) -> std::string;

	/// \brief The first rule a Codex launch's web search overrides break.
	enum class codex_web_search_problem : std::uint8_t {
		/// Effective Off and the last `tools.web_search` given is not `false`.
		tool_not_off,
		/// Effective Off and the last `web_search` given is not `"disabled"`
		/// ([[BPR-2437]]: a user's `web_search = "live"` searches otherwise).
		search_not_disabled,
	};
	[[nodiscard]] auto stable_name(codex_web_search_problem aProblem) noexcept -> std::string_view;
	/// \brief RFC-BPR-0134 AC15. Checks a Codex launch against the run's
	/// effective web search. Only Off asks anything of the arguments.
	[[nodiscard]] auto inspect_codex_web_search_arguments(std::span<const std::string> aArguments, agent_web_search aEffective) -> std::optional<codex_web_search_problem>;
} // namespace bpr::core

#endif
