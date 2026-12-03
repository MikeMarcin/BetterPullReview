#include "bpr/core/launch_profile.hpp"

#include "bpr/core/skill_delivery.hpp"

#include <algorithm>
#include <array>
#include <initializer_list>
#include <ranges>

namespace bpr::core {
	namespace {
		using spec = launch_part_spec;

		/// Claude stream JSON in the order the build before RFC-BPR-0134
		/// wrote: `-p` first ([[BPR-2306]]), the staged folder, then either
		/// a restricted run's set and this app's settings, or the scratch
		/// folder, the rules, MCP off and the session; then the
		/// instructions, the formats, the model, and an unrestricted run's
		/// settings source last.
		constexpr auto claude_catalogue = std::array{
			spec{ .Part = launch_part::print },
			spec{ .Part = launch_part::skills_folder },
			spec{ .Part = launch_part::restrictions },
			spec{ .Part = launch_part::writing_settings, .Hardening = true },
			spec{ .Part = launch_part::scratch_folder },
			spec{ .Part = launch_part::tool_rules },
			spec{ .Part = launch_part::mcp_off },
			spec{ .Part = launch_part::session },
			spec{ .Part = launch_part::instructions },
			spec{ .Part = launch_part::format },
			spec{ .Part = launch_part::model },
			spec{ .Part = launch_part::settings_read },
			spec{ .Part = launch_part::resume },
		};
		constexpr auto codex_jsonl_catalogue = std::array{
			spec{ .Part = launch_part::subcommand },
			spec{ .Part = launch_part::work_folder },
			spec{ .Part = launch_part::model },
			spec{ .Part = launch_part::untrusted_project },
			spec{ .Part = launch_part::restrictions },
			spec{ .Part = launch_part::mcp_off },
			spec{ .Part = launch_part::web_search },
			spec{ .Part = launch_part::sandbox },
			spec{ .Part = launch_part::instructions },
			spec{ .Part = launch_part::session },
			spec{ .Part = launch_part::resume },
			spec{ .Part = launch_part::stdin_marker },
		};
		constexpr auto codex_app_server_catalogue = std::array{
			spec{ .Part = launch_part::subcommand },
			spec{ .Part = launch_part::untrusted_project },
			spec{ .Part = launch_part::mcp_off },
			spec{ .Part = launch_part::web_search },
			spec{ .Part = launch_part::sandbox },
		};
		constexpr auto antigravity_catalogue = std::array{
			spec{ .Part = launch_part::subcommand },
			spec{ .Part = launch_part::settings_folder },
			spec{ .Part = launch_part::restrictions },
			spec{ .Part = launch_part::review_agent },
		};

		constexpr auto part_names = std::array<std::string_view, launch_part_count>{
			"print",
			"skills-folder",
			"restrictions",
			"writing-settings",
			"scratch-folder",
			"tool-rules",
			"mcp-off",
			"session",
			"instructions",
			"format",
			"model",
			"settings-read",
			"subcommand",
			"work-folder",
			"untrusted-project",
			"web-search",
			"sandbox",
			"stdin-marker",
			"settings-folder",
			"review-agent",
			"resume",
		};

		[[nodiscard]] auto in_catalogue(const agent_protocol aProtocol, const launch_part aPart) noexcept -> bool
		{
			return std::ranges::any_of(launch_catalogue(aProtocol), [aPart](const spec& aSpec) { return aSpec.Part == aPart; });
		}

		/// An argument read as an option, `NAME` or `NAME=VALUE`.
		[[nodiscard]] auto names(const std::string_view aArgument, const std::string_view aName) noexcept -> bool
		{
			return aArgument.starts_with(aName) && (aArgument.size() == aName.size() || aArgument[aName.size()] == '=');
		}

		/// Each rule of a list given as commas or spaces outside parentheses.
		[[nodiscard]] auto rules_of(const std::string_view aValue) -> std::vector<std::string_view>
		{
			auto rules = std::vector<std::string_view>{ };
			auto depth = 0;
			auto start = std::size_t{ 0U };
			for (auto at = std::size_t{ 0U }; at < aValue.size(); ++at) {
				const auto character = aValue[at];
				if (character == '(') {
					++depth;
				} else if (character == ')' && depth > 0) {
					--depth;
				} else if (depth == 0 && (character == ',' || character == ' ')) {
					if (at > start) {
						rules.push_back(aValue.substr(start, at - start));
					}
					start = at + 1U;
				}
			}
			if (start < aValue.size()) {
				rules.push_back(aValue.substr(start));
			}
			return rules;
		}

		[[nodiscard]] auto web_tool(const std::string_view aRule) noexcept -> bool
		{
			return aRule == "WebSearch" || aRule == "WebFetch" || aRule.starts_with("WebSearch(") || aRule.starts_with("WebFetch(");
		}

		/// Every `-c KEY=VALUE` (or `--config`) override, in order.
		[[nodiscard]] auto codex_overrides(const std::span<const std::string> aArguments) -> std::vector<std::string_view>
		{
			auto overrides = std::vector<std::string_view>{ };
			for (auto at = std::size_t{ 0U }; at < aArguments.size(); ++at) {
				const std::string_view argument = aArguments[at];
				if ((argument == "-c" || argument == "--config") && at + 1U < aArguments.size()) {
					overrides.emplace_back(aArguments[++at]);
				} else if (argument.starts_with("--config=")) {
					overrides.push_back(argument.substr(std::string_view{ "--config=" }.size()));
				}
			}
			return overrides;
		}

		/// The value the last override of \p aKey gives, spaces around `=`
		/// ignored.
		[[nodiscard]] auto last_override(const std::span<const std::string_view> aOverrides, const std::string_view aKey) -> std::optional<std::string_view>
		{
			auto value = std::optional<std::string_view>{ };
			for (const auto entry : aOverrides) {
				const auto equals = entry.find('=');
				if (equals == std::string_view::npos) {
					continue;
				}
				auto key = entry.substr(0U, equals);
				while (!key.empty() && key.back() == ' ') {
					key.remove_suffix(1U);
				}
				if (key == aKey) {
					auto given = entry.substr(equals + 1U);
					while (!given.empty() && given.front() == ' ') {
						given.remove_prefix(1U);
					}
					value = given;
				}
			}
			return value;
		}

		/// [[BPR-2437]]. A reviewer's argument that turns Codex's web search
		/// on, or that allows Claude a web tool.
		[[nodiscard]] auto widens_web_search(const agent_protocol aProtocol, const std::span<const std::string> aArguments) -> bool
		{
			if (aProtocol == agent_protocol::claude_stream_json) {
				auto allowing = false;
				for (const std::string_view argument : aArguments) {
					if (argument.size() > 1U && argument.front() == '-') {
						allowing          = names(argument, "--allowedTools") || names(argument, "--allowed-tools");
						const auto equals = argument.find('=');
						if (allowing && equals != std::string_view::npos && std::ranges::any_of(rules_of(argument.substr(equals + 1U)), web_tool)) {
							return true;
						}
					} else if (allowing && std::ranges::any_of(rules_of(argument), web_tool)) {
						return true;
					}
				}
				return false;
			}
			if (aProtocol == agent_protocol::codex_jsonl_exec || aProtocol == agent_protocol::codex_app_server) {
				const auto overrides = codex_overrides(aArguments);
				for (const auto entry : overrides) {
					const auto single = std::array{ entry };
					if (const auto tool = last_override(single, "tools.web_search"); tool && *tool != "false") {
						return true;
					}
					if (const auto search = last_override(single, "web_search"); search && *search != "\"disabled\"") {
						return true;
					}
					if (const auto apps = last_override(single, "features.apps"); apps && *apps != "false") {
						return true;
					}
				}
				return std::ranges::any_of(aArguments, [](const std::string_view aArgument) { return aArgument == "--search"; });
			}
			return false;
		}

		/// Options a required Antigravity part uses, and its other folder
		/// options, in either spelling.
		[[nodiscard]] auto antigravity_reserved(const std::string_view aArgument) noexcept -> bool
		{
			constexpr auto reserved = std::array<std::string_view, 6>{ "--gemini-dir", "--app-data-dir", "--cli_dir_name", "--agent", "--sandbox", "--include-default-customizations" };
			return std::ranges::any_of(reserved, [aArgument](const std::string_view aName) { return names(aArgument, aName); });
		}

		/// A placeholder of `{…}` form: only the two the host binds, and only
		/// at the end of an argument.
		[[nodiscard]] auto placeholders_bound(const std::string_view aArgument) noexcept -> bool
		{
			const auto open = aArgument.find('{');
			if (open == std::string_view::npos) {
				return aArgument.find('}') == std::string_view::npos;
			}
			const auto tail = aArgument.substr(open);
			return tail == launch_workspace_placeholder || tail == launch_scratch_placeholder;
		}

		[[nodiscard]] auto printable(const std::string_view aArgument) noexcept -> bool
		{
			return std::ranges::none_of(aArgument, [](const char aCharacter) {
				const auto byte = static_cast<unsigned char>(aCharacter);
				return byte < 0x20U || byte == 0x7FU;
			});
		}

		/// Writes one part.
		class part_writer
		{
		public:
			part_writer(const launch_profile& aProfile, const launch_intent& aIntent, launch_rendering& aOut) noexcept
				: Profile{ aProfile }
				, Intent{ aIntent }
				, Out{ aOut }
			{ }

			void write(const launch_part aPart)
			{
				Part = aPart;
				switch (aPart) {
				case launch_part::print:            print(); break;
				case launch_part::skills_folder:    skills_folder(); break;
				case launch_part::restrictions:     all(Intent.Restrictions); break;
				case launch_part::writing_settings: writing_settings(); break;
				case launch_part::scratch_folder:   scratch_folder(); break;
				case launch_part::tool_rules:       tool_rules(); break;
				case launch_part::mcp_off:          mcp_off(); break;
				case launch_part::session:          session(); break;
				case launch_part::instructions:     instructions(); break;
				case launch_part::format:           format(); break;
				case launch_part::model:            model(); break;
				case launch_part::settings_read:    settings_read(); break;
				case launch_part::subcommand:       subcommand(); break;
				case launch_part::work_folder:      work_folder(); break;
				case launch_part::untrusted_project:
					if (Intent.UntrustedProjects) {
						add({ "-c", *Intent.UntrustedProjects });
					}
					break;
				case launch_part::web_search:
					if (Intent.WebSearchOff) {
						add({ "-c", "tools.web_search=false", "-c", "web_search=\"disabled\"", "-c", "features.apps=false" });
					}
					break;
				case launch_part::sandbox:      all(Intent.Sandbox); break;
				case launch_part::stdin_marker: add({ "-" }); break;
				case launch_part::settings_folder:
					if (Intent.SettingsFolder) {
						add({ "--gemini-dir=" + *Intent.SettingsFolder });
					}
					break;
				case launch_part::review_agent: all(Intent.ReviewAgent); break;
				case launch_part::resume:       resume(); break;
				}
			}

		private:
			[[nodiscard]] auto claude() const noexcept -> bool { return Intent.Protocol == agent_protocol::claude_stream_json; }

			void add(const std::initializer_list<std::string> aArguments)
			{
				for (const auto& argument : aArguments) {
					one(argument);
				}
			}
			void one(std::string aArgument)
			{
				Out.Arguments.push_back(std::move(aArgument));
				Out.Origins.push_back({ .Kind = launch_origin::kind::part, .Part = Part });
			}
			void all(const std::span<const std::string> aArguments)
			{
				for (const auto& argument : aArguments) {
					one(argument);
				}
			}
			void folder(const std::string_view aOption, const std::string_view aPath, const launch_value_form aForm)
			{
				if (aForm == launch_value_form::joined) {
					one(std::string{ aOption } + "=" + std::string{ aPath });
				} else {
					one(std::string{ aOption });
					one(std::string{ aPath });
				}
			}
			void print()
			{
				if (claude()) {
					one(Profile.LongPrint.value_or(false) ? "--print" : "-p");
				}
			}
			void skills_folder()
			{
				if (claude() && Intent.SkillStage) {
					const auto form = Profile.Folders.value_or(launch_value_form::joined);
					folder("--add-dir", skill_stage_placeholder, form);
					folder("--plugin-dir", skill_stage_placeholder, form);
				}
			}
			void writing_settings()
			{
				if (Intent.WritingSettings && sends_writing_settings(Profile)) {
					add({ "--settings", *Intent.WritingSettings });
				}
			}
			void scratch_folder()
			{
				if (claude() && !Intent.ScratchFolder.empty()) {
					folder("--add-dir", Intent.ScratchFolder, Profile.Folders.value_or(launch_value_form::joined));
				}
			}
			void rule_list(const std::string_view aOption, const std::span<const std::string> aRules)
			{
				if (aRules.empty()) {
					return;
				}
				one(std::string{ aOption });
				if (Profile.Rules.value_or(launch_list_form::one_per_argument) == launch_list_form::one_per_argument) {
					all(aRules);
					return;
				}
				auto joined = std::string{ };
				for (const auto& rule : aRules) {
					joined += (joined.empty() ? "" : ",") + rule;
				}
				one(std::move(joined));
			}
			void tool_rules()
			{
				if (claude()) {
					rule_list("--allowedTools", Intent.AllowedTools);
					rule_list("--disallowedTools", Intent.DisallowedTools);
				}
			}
			void mcp_off()
			{
				if (!Intent.McpOff) {
					return;
				}
				if (claude()) {
					add({ "--strict-mcp-config", "--mcp-config", std::string{ claude_empty_mcp_configuration } });
				} else {
					add({ "-c", "mcp_servers={}" });
				}
			}
			void session()
			{
				if (Intent.Fresh) {
					one(claude() ? "--no-session-persistence" : "--ephemeral");
				}
			}
			void instructions()
			{
				if (!Intent.Instructions) {
					return;
				}
				if (claude()) {
					add({ "--append-system-prompt", *Intent.Instructions });
				} else if (Intent.Protocol == agent_protocol::codex_jsonl_exec) {
					add({ "-c", "developer_instructions=" + toml_basic_string(*Intent.Instructions) });
				}
			}
			void format()
			{
				if (claude()) {
					add({ "--input-format", "stream-json", "--output-format", "stream-json", "--verbose" });
				}
			}
			void model()
			{
				if (claude()) {
					if (Intent.Model) {
						add({ "--model", *Intent.Model });
					}
					if (Intent.Effort) {
						add({ "--effort", *Intent.Effort });
					}
				} else if (Intent.Protocol == agent_protocol::codex_jsonl_exec) {
					if (Intent.Model) {
						add({ "-m", *Intent.Model });
					}
					if (Intent.Effort) {
						add({ "-c", "model_reasoning_effort=\"" + *Intent.Effort + "\"" });
					}
				}
			}
			void settings_read()
			{
				if (claude() && Intent.UserSettingsOnly) {
					add({ "--setting-sources", "user" });
				}
			}
			void subcommand()
			{
				switch (Intent.Protocol) {
				case agent_protocol::codex_jsonl_exec:   add({ "exec", "--json" }); break;
				case agent_protocol::codex_app_server:   add({ "app-server" }); break;
				case agent_protocol::antigravity_acp:    add({ "acp" }); break;
				case agent_protocol::claude_stream_json:
				case agent_protocol::external_terminal:  break;
				}
			}
			void resume()
			{
				if (!Intent.Resume) {
					return;
				}
				if (claude()) {
					add({ "--resume", *Intent.Resume });
				} else if (Intent.Protocol == agent_protocol::codex_jsonl_exec) {
					add({ "resume", *Intent.Resume });
				}
			}
			void work_folder()
			{
				if (Intent.Protocol == agent_protocol::codex_jsonl_exec) {
					folder("--cd", launch_workspace_placeholder, Profile.WorkFolder.value_or(launch_value_form::separate));
				}
			}

			const launch_profile& Profile;
			const launch_intent&  Intent;
			launch_rendering&     Out;
			launch_part           Part = launch_part::print;
		};
	} // namespace

	auto stable_name(const launch_part aPart) noexcept -> std::string_view
	{
		const auto index = static_cast<std::size_t>(aPart);
		return index < part_names.size() ? part_names.at(index) : std::string_view{ };
	}

	auto parse_launch_part(const std::string_view aName) noexcept -> std::optional<launch_part>
	{
		const auto found = std::ranges::find(part_names, aName);
		if (found == part_names.end()) {
			return std::nullopt;
		}
		return static_cast<launch_part>(found - part_names.begin());
	}

	auto stable_name(const launch_standard aStandard) noexcept -> std::string_view
	{
		switch (aStandard) {
		case launch_standard::claude_code:      return "claude-code";
		case launch_standard::claude_launcher:  return "claude-launcher";
		case launch_standard::codex_jsonl:      return "codex-jsonl";
		case launch_standard::codex_app_server: return "codex-app-server";
		case launch_standard::antigravity_acp:  return "antigravity-acp";
		}
		return { };
	}

	auto parse_launch_standard(const std::string_view aName) noexcept -> std::optional<launch_standard>
	{
		for (const auto standard : { launch_standard::claude_code, launch_standard::claude_launcher, launch_standard::codex_jsonl, launch_standard::codex_app_server, launch_standard::antigravity_acp }) {
			if (stable_name(standard) == aName) {
				return standard;
			}
		}
		return std::nullopt;
	}

	auto protocol_of(const launch_standard aStandard) noexcept -> agent_protocol
	{
		switch (aStandard) {
		case launch_standard::claude_code:
		case launch_standard::claude_launcher:  return agent_protocol::claude_stream_json;
		case launch_standard::codex_jsonl:      return agent_protocol::codex_jsonl_exec;
		case launch_standard::codex_app_server: return agent_protocol::codex_app_server;
		case launch_standard::antigravity_acp:  return agent_protocol::antigravity_acp;
		}
		return agent_protocol::external_terminal;
	}

	auto launch_standard_revision(const launch_standard) noexcept -> std::uint32_t { return 1U; }

	auto standard_for(const agent_protocol aProtocol, const bool aCustom) noexcept -> std::optional<launch_standard>
	{
		switch (aProtocol) {
		case agent_protocol::claude_stream_json: return aCustom ? launch_standard::claude_launcher : launch_standard::claude_code;
		case agent_protocol::codex_jsonl_exec:   return launch_standard::codex_jsonl;
		case agent_protocol::codex_app_server:   return launch_standard::codex_app_server;
		case agent_protocol::antigravity_acp:    return launch_standard::antigravity_acp;
		case agent_protocol::external_terminal:  return std::nullopt;
		}
		return std::nullopt;
	}

	auto launch_catalogue(const agent_protocol aProtocol) noexcept -> std::span<const launch_part_spec>
	{
		switch (aProtocol) {
		case agent_protocol::claude_stream_json: return claude_catalogue;
		case agent_protocol::codex_jsonl_exec:   return codex_jsonl_catalogue;
		case agent_protocol::codex_app_server:   return codex_app_server_catalogue;
		case agent_protocol::antigravity_acp:    return antigravity_catalogue;
		case agent_protocol::external_terminal:  return { };
		}
		return { };
	}

	auto launch_part_pinned(const agent_protocol aProtocol, const launch_part aPart) noexcept -> launch_pin
	{
		if (!in_catalogue(aProtocol, aPart)) {
			return launch_pin::none;
		}
		if (aPart == launch_part::subcommand) {
			return launch_pin::first;
		}
		return aPart == launch_part::stdin_marker ? launch_pin::last : launch_pin::none;
	}

	auto standard_launch_profile(const launch_standard aStandard) -> launch_profile
	{
		return { .Base = aStandard, .BaseRevision = launch_standard_revision(aStandard) };
	}

	auto sends_writing_settings(const launch_profile& aProfile) noexcept -> bool
	{
		return aProfile.WritingSettings.value_or(aProfile.Base != launch_standard::claude_launcher);
	}

	auto launch_profile_differences(launch_profile aProfile) -> launch_profile
	{
		const auto standard = standard_launch_profile(aProfile.Base);
		if (!aProfile.Order.empty() && resolved_launch_order(aProfile) == resolved_launch_order(standard)) {
			aProfile.Order.clear();
		}
		if (aProfile.Folders == launch_value_form::joined) {
			aProfile.Folders.reset();
		}
		if (aProfile.WorkFolder == launch_value_form::separate) {
			aProfile.WorkFolder.reset();
		}
		if (aProfile.Rules == launch_list_form::one_per_argument) {
			aProfile.Rules.reset();
		}
		if (aProfile.LongPrint.has_value() && !*aProfile.LongPrint) {
			aProfile.LongPrint.reset();
		}
		if (aProfile.WritingSettings == sends_writing_settings(standard)) {
			aProfile.WritingSettings.reset();
		}
		if (aProfile.Instructions == agent_instruction_delivery::system_prompt) {
			aProfile.Instructions.reset();
		}
		if (aProfile.Skills == skill_delivery::native) {
			aProfile.Skills.reset();
		}
		return aProfile;
	}

	auto launch_profile_differs(const launch_profile& aProfile) -> bool
	{
		// The revision a profile was made from is not a difference: an entry
		// on its Standard follows the Standard a release ships.
		auto differences         = launch_profile_differences(aProfile);
		differences.BaseRevision = launch_standard_revision(aProfile.Base);
		return differences != standard_launch_profile(aProfile.Base);
	}

	auto resolved_launch_order(const launch_profile& aProfile) -> std::vector<launch_part>
	{
		const auto catalogue = launch_catalogue(protocol_of(aProfile.Base));
		auto       order     = std::vector<launch_part>{ };
		for (const auto part : aProfile.Order) {
			if (in_catalogue(protocol_of(aProfile.Base), part) && std::ranges::find(order, part) == order.end()) {
				order.push_back(part);
			}
		}
		// A part the profile does not name goes after the part the Standard
		// puts before it, or first.
		for (auto at = std::size_t{ 0U }; at < catalogue.size(); ++at) {
			const auto part = catalogue[at].Part;
			if (std::ranges::find(order, part) != order.end()) {
				continue;
			}
			auto place = order.begin();
			for (auto before = at; before > 0U; --before) {
				const auto found = std::ranges::find(order, catalogue[before - 1U].Part);
				if (found != order.end()) {
					place = found + 1;
					break;
				}
			}
			order.insert(place, part);
		}
		return order;
	}

	auto stable_name(const launch_profile_problem aProblem) noexcept -> std::string_view
	{
		switch (aProblem) {
		case launch_profile_problem::newer_revision:       return "newer-revision";
		case launch_profile_problem::unknown_part:         return "unknown-part";
		case launch_profile_problem::repeated_part:        return "repeated-part";
		case launch_profile_problem::form_not_offered:     return "form-not-offered";
		case launch_profile_problem::hardening_not_custom: return "hardening-not-custom";
		case launch_profile_problem::yours_too_large:      return "yours-too-large";
		case launch_profile_problem::placeholder:          return "placeholder";
		case launch_profile_problem::widens_web_search:    return "widens-web-search";
		case launch_profile_problem::antigravity_option:   return "antigravity-option";
		case launch_profile_problem::pinned_part:          return "pinned-part";
		}
		return { };
	}

	auto inspect_launch_profile(const launch_profile& aProfile) -> std::optional<launch_profile_problem>
	{
		const auto protocol = protocol_of(aProfile.Base);
		if (aProfile.BaseRevision > launch_standard_revision(aProfile.Base)) {
			return launch_profile_problem::newer_revision;
		}
		const auto known = [protocol](const launch_part aPart) { return in_catalogue(protocol, aPart); };
		if (!std::ranges::all_of(aProfile.Order, known) || !std::ranges::all_of(aProfile.Yours, [&known](const launch_yours& aGroup) { return known(aGroup.After); })) {
			return launch_profile_problem::unknown_part;
		}
		for (auto at = aProfile.Order.begin(); at != aProfile.Order.end(); ++at) {
			if (std::find(at + 1, aProfile.Order.end(), *at) != aProfile.Order.end()) {
				return launch_profile_problem::repeated_part;
			}
		}
		// [[BPR-2483]]. The subcommand stays first and Codex's `-` last.
		{
			const auto order = resolved_launch_order(aProfile);
			for (auto at = std::size_t{ 0U }; at < order.size(); ++at) {
				const auto pin = launch_part_pinned(protocol, order[at]);
				if ((pin == launch_pin::first && at != 0U) || (pin == launch_pin::last && at + 1U != order.size())) {
					return launch_profile_problem::pinned_part;
				}
			}
			if (std::ranges::any_of(aProfile.Yours, [protocol](const launch_yours& aGroup) { return launch_part_pinned(protocol, aGroup.After) == launch_pin::last; })) {
				return launch_profile_problem::pinned_part;
			}
		}
		const auto claude = protocol == agent_protocol::claude_stream_json;
		if ((!claude && (aProfile.Folders || aProfile.Rules || aProfile.LongPrint || aProfile.WritingSettings)) || (protocol != agent_protocol::codex_jsonl_exec && aProfile.WorkFolder)) {
			return launch_profile_problem::form_not_offered;
		}
		if (aProfile.Base == launch_standard::claude_code && !sends_writing_settings(aProfile)) {
			return launch_profile_problem::hardening_not_custom;
		}
		auto count = std::size_t{ 0U };
		for (const auto& group : aProfile.Yours) {
			count += group.Arguments.size();
			if (group.Arguments.empty() || group.Arguments.size() > maximum_launch_yours_arguments
				|| !std::ranges::all_of(group.Arguments, [](const std::string& aArgument) { return !aArgument.empty() && aArgument.size() <= maximum_launch_yours_argument_bytes && printable(aArgument); })) {
				return launch_profile_problem::yours_too_large;
			}
		}
		if (aProfile.Yours.size() > maximum_launch_yours_groups || count > maximum_launch_yours_groups * maximum_launch_yours_arguments) {
			return launch_profile_problem::yours_too_large;
		}
		for (const auto& group : aProfile.Yours) {
			if (!std::ranges::all_of(group.Arguments, [](const std::string& aArgument) { return placeholders_bound(aArgument); })) {
				return launch_profile_problem::placeholder;
			}
		}
		for (const auto& group : aProfile.Yours) {
			if (widens_web_search(protocol, group.Arguments)) {
				return launch_profile_problem::widens_web_search;
			}
		}
		if (protocol == agent_protocol::antigravity_acp) {
			for (const auto& group : aProfile.Yours) {
				if (std::ranges::any_of(group.Arguments, [](const std::string& aArgument) { return antigravity_reserved(aArgument); })) {
					return launch_profile_problem::antigravity_option;
				}
			}
		}
		return std::nullopt;
	}

	auto render_launch_arguments(const launch_profile& aProfile, const launch_intent& aIntent, const std::span<const std::string> aFixed) -> launch_rendering
	{
		auto rendering = launch_rendering{ };
		for (const auto& argument : aFixed) {
			rendering.Arguments.push_back(argument);
			rendering.Origins.push_back({ .Kind = launch_origin::kind::fixed });
		}
		const auto& profile = inspect_launch_profile(aProfile) ? standard_launch_profile(aProfile.Base) : aProfile;
		if (protocol_of(profile.Base) != aIntent.Protocol) {
			return rendering;
		}
		auto writer = part_writer{ profile, aIntent, rendering };
		for (const auto part : resolved_launch_order(profile)) {
			writer.write(part);
			for (const auto& group : profile.Yours) {
				if (group.After != part) {
					continue;
				}
				for (const auto& argument : group.Arguments) {
					rendering.Arguments.push_back(argument);
					rendering.Origins.push_back({ .Kind = launch_origin::kind::yours, .Part = part });
				}
			}
		}
		return rendering;
	}

	auto toml_basic_string(const std::string_view aText) -> std::string
	{
		auto result = std::string{ "\"" };
		for (const auto character : aText) {
			const auto byte = static_cast<unsigned char>(character);
			if (character == '\\' || character == '"') {
				result += '\\';
				result += character;
			} else if (byte < 0x20U || byte == 0x7FU) {
				constexpr auto digits = std::string_view{ "0123456789ABCDEF" };
				result += "\\u00";
				result += digits[byte >> 4U];
				result += digits[byte & 0x0FU];
			} else {
				result += character;
			}
		}
		return result + "\"";
	}

	auto stable_name(const codex_web_search_problem aProblem) noexcept -> std::string_view
	{
		switch (aProblem) {
		case codex_web_search_problem::tool_not_off:        return "tool-not-off";
		case codex_web_search_problem::search_not_disabled: return "search-not-disabled";
		}
		return { };
	}

	auto inspect_codex_web_search_arguments(const std::span<const std::string> aArguments, const agent_web_search aEffective) -> std::optional<codex_web_search_problem>
	{
		if (aEffective != agent_web_search::off) {
			return std::nullopt;
		}
		const auto overrides = codex_overrides(aArguments);
		if (last_override(overrides, "tools.web_search") != std::optional<std::string_view>{ "false" }) {
			return codex_web_search_problem::tool_not_off;
		}
		if (last_override(overrides, "web_search") != std::optional<std::string_view>{ "\"disabled\"" } || std::ranges::find(aArguments, "--search") != aArguments.end()) {
			return codex_web_search_problem::search_not_disabled;
		}
		return std::nullopt;
	}
} // namespace bpr::core

namespace bpr::core {
	auto stable_name(const launch_test_check aCheck) noexcept -> std::string_view
	{
		switch (aCheck) {
		case launch_test_check::starts:       return "starts";
		case launch_test_check::signed_in:    return "signed-in";
		case launch_test_check::folder:       return "folder";
		case launch_test_check::skills:       return "skills";
		case launch_test_check::instructions: return "instructions";
		case launch_test_check::question:     return "question";
		}
		return { };
	}

	auto stable_name(const launch_test_remedy aRemedy) noexcept -> std::string_view
	{
		switch (aRemedy) {
		case launch_test_remedy::none:                    return "none";
		case launch_test_remedy::write_folders_joined:    return "write-folders-joined";
		case launch_test_remedy::workspace_option:        return "workspace-option";
		case launch_test_remedy::print_first:             return "print-first";
		case launch_test_remedy::skills_copied:           return "skills-copied";
		case launch_test_remedy::instructions_in_message: return "instructions-in-message";
		case launch_test_remedy::rules_joined:            return "rules-joined";
		}
		return { };
	}

	namespace {
		/// The remedy for \p aCheck failing under \p aProfile that the
		/// profile has not already taken.
		[[nodiscard]] auto remedy_for(const launch_test_check aCheck, const launch_profile& aProfile) -> launch_test_remedy
		{
			const auto claude = protocol_of(aProfile.Base) == agent_protocol::claude_stream_json;
			switch (aCheck) {
			case launch_test_check::starts: return launch_test_remedy::none;
			case launch_test_check::signed_in:
				return claude && resolved_launch_order(aProfile).front() != launch_part::print ? launch_test_remedy::print_first : launch_test_remedy::none;
			case launch_test_check::folder:
				return claude && aProfile.Folders == launch_value_form::separate ? launch_test_remedy::write_folders_joined : launch_test_remedy::workspace_option;
			case launch_test_check::skills:
				return aProfile.Skills == skill_delivery::copy ? launch_test_remedy::none : launch_test_remedy::skills_copied;
			case launch_test_check::instructions:
				return aProfile.Instructions == agent_instruction_delivery::message ? launch_test_remedy::none : launch_test_remedy::instructions_in_message;
			case launch_test_check::question:
				return claude && aProfile.Rules != launch_list_form::commas ? launch_test_remedy::rules_joined : launch_test_remedy::none;
			}
			return launch_test_remedy::none;
		}
	} // namespace

	auto decide_launch_test(const launch_test_observation& aObserved, const launch_profile& aProfile) -> launch_test_row
	{
		using stop       = launch_test_observation::stop;
		auto       row   = launch_test_row{ };
		const auto fails = [&aObserved](const launch_test_check aCheck) -> std::optional<bool> {
			switch (aCheck) {
			case launch_test_check::starts:    return aObserved.Stopped == stop::did_not_start;
			case launch_test_check::signed_in: return aObserved.Stopped == stop::not_signed_in;
			case launch_test_check::folder:    return aObserved.Stopped == stop::wrong_folder;
			case launch_test_check::skills:
				if (!aObserved.SkillsAsked) {
					return std::nullopt;
				}
				return aObserved.Stopped == stop::skills_not_loaded;
			case launch_test_check::instructions: return !aObserved.MarkerSeen;
			case launch_test_check::question:     return !aObserved.NonceSeen;
			}
			return std::nullopt;
		};
		for (auto index = std::size_t{ 0U }; index < launch_test_check_count; ++index) {
			const auto check = static_cast<launch_test_check>(index);
			if (row.FirstFailure) {
				row.Marks.at(index) = launch_test_mark::not_reached;
				continue;
			}
			const auto failed = fails(check);
			if (!failed) {
				row.Marks.at(index) = launch_test_mark::not_reached;
			} else if (*failed) {
				row.Marks.at(index) = launch_test_mark::failed;
				row.FirstFailure    = check;
				row.Remedy          = remedy_for(check, aProfile);
			} else {
				row.Marks.at(index) = launch_test_mark::passed;
			}
		}
		return row;
	}

	auto launch_test_version_changed(const launch_test_record& aKept, const std::string_view aReported) noexcept -> bool
	{
		return !aKept.Version.empty() && !aReported.empty() && aKept.Version != aReported;
	}
} // namespace bpr::core
