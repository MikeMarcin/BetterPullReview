#include "bpr/core/antigravity_review_scope.hpp"

#include <algorithm>
#include <array>

namespace bpr::core {
	namespace {
		[[nodiscard]] auto printable(const std::string_view aText, const std::size_t aBound) noexcept -> bool
		{
			return !aText.empty() && aText.size() <= aBound
				&& std::ranges::all_of(aText, [](const char aCharacter) { return static_cast<unsigned char>(aCharacter) > 0x20U && static_cast<unsigned char>(aCharacter) < 0x7FU; });
		}

		/// An option token, never a path: `--name` or `--name=value`, with no
		/// separator a path would need.
		[[nodiscard]] auto option_token(const std::string_view aArgument) noexcept -> bool
		{
			return printable(aArgument, maximum_qualified_launch_argument_bytes) && aArgument.starts_with("--") && aArgument.size() > 2U
				&& aArgument.find_first_of("/\\") == std::string_view::npos;
		}

		/// An option that names one of Antigravity's own folders: only the host
		/// names a folder, never a record.
		[[nodiscard]] auto folder_option(const std::string_view aArgument) noexcept -> bool
		{
			const auto name = aArgument.substr(0U, aArgument.find('='));
			return name == "--gemini-dir" || name == "--gemini_dir" || name == "--app-data-dir" || name == "--app_data_dir" || name == "--cli_dir_name";
		}

		/// One word for the platform's shell: as it is when it needs no
		/// quoting, else single-quoted (POSIX) or double-quoted (Windows).
		[[nodiscard]] auto shell_word(const std::string_view aWord, const bool aWindows) -> std::string
		{
			const auto plain = !aWord.empty() && std::ranges::all_of(aWord, [aWindows](const char aCharacter) {
				const auto byte = static_cast<unsigned char>(aCharacter);
				return (byte >= '0' && byte <= '9') || (byte >= 'A' && byte <= 'Z') || (byte >= 'a' && byte <= 'z') || aCharacter == '-' || aCharacter == '_' || aCharacter == '.'
					|| aCharacter == '/' || aCharacter == '=' || aCharacter == ':' || (aWindows && aCharacter == '\\');
			});
			if (plain) {
				return std::string{ aWord };
			}
			auto quoted = std::string{ aWindows ? "\"" : "'" };
			for (const auto character : aWord) {
				if (!aWindows && character == '\'') {
					quoted += "'\\''";
				} else if (aWindows && character == '"') {
					quoted += "\\\"";
				} else {
					quoted += character;
				}
			}
			quoted += aWindows ? '"' : '\'';
			return quoted;
		}

		[[nodiscard]] auto record_for(const std::span<const antigravity_qualification> aQualified, const agent_host_platform aPlatform, const agent_review_scope aScope,
									  const agent_web_search aWebSearch = agent_web_search::off)
			-> std::optional<antigravity_qualification>
		{
			const auto found = std::ranges::find_if(aQualified, [&](const antigravity_qualification& aRecord) {
				return aRecord.Platform == aPlatform && aRecord.Scope == aScope && aRecord.WebSearch == aWebSearch && valid_antigravity_qualification(aRecord);
			});
			return found == aQualified.end() ? std::nullopt : std::optional{ *found };
		}
	} // namespace

	auto stable_name(const agent_review_scope aScope) noexcept -> std::string_view
	{
		switch (aScope) {
		case agent_review_scope::checkout:       return "checkout";
		case agent_review_scope::review_context: return "review_context";
		}
		return "review_context";
	}

	auto agent_review_scope_of(const std::uint8_t aOrdinal) noexcept -> std::optional<agent_review_scope>
	{
		if (aOrdinal > static_cast<std::uint8_t>(agent_review_scope::review_context)) {
			return std::nullopt;
		}
		return static_cast<agent_review_scope>(aOrdinal);
	}

	auto stable_name(const agent_host_platform aPlatform) noexcept -> std::string_view
	{
		switch (aPlatform) {
		case agent_host_platform::macos_arm64:    return "macos_arm64";
		case agent_host_platform::macos_x86_64:   return "macos_x86_64";
		case agent_host_platform::linux_x86_64:   return "linux_x86_64";
		case agent_host_platform::linux_arm64:    return "linux_arm64";
		case agent_host_platform::windows_x86_64: return "windows_x86_64";
		case agent_host_platform::windows_arm64:  return "windows_arm64";
		case agent_host_platform::other:          return "other";
		}
		return "other";
	}

	auto valid_antigravity_qualification(const antigravity_qualification& aRecord) -> bool
	{
		if (aRecord.WebSearch == agent_web_search::own) {
			return false;
		}
		// RFC-BPR-0132 AC03: Search only requires a record naming the search
		// agent file (`--agent=bpr-review-search`).
		if (aRecord.WebSearch == agent_web_search::search_only
			&& !std::ranges::contains(aRecord.LaunchArguments, "--agent=" + std::string{ antigravity_review_search_agent_name })) {
			return false;
		}
		return aRecord.Platform != agent_host_platform::other && !aRecord.Versions.empty() && aRecord.Versions.size() <= maximum_qualified_versions
			&& aRecord.LaunchArguments.size() <= maximum_qualified_launch_arguments
			&& std::ranges::all_of(aRecord.Versions, [](const std::string& aVersion) { return printable(aVersion, maximum_qualified_version_bytes); })
			&& std::ranges::all_of(aRecord.LaunchArguments, [](const std::string& aArgument) { return option_token(aArgument) && !folder_option(aArgument); });
	}

	auto antigravity_settings_document() noexcept -> std::string_view
	{
		// BEGIN ANTIGRAVITY SETTINGS (scripts/antigravity_qualification.py reads this text)
		return R"json({
  "agentMode": "",
  "toolPermission": "strict",
  "allowNonWorkspaceAccess": false,
  "includeDefaultCustomizations": false,
  "permissions": {
    "ask": ["command(*)", "unsandboxed(*)", "write_file(*)", "read_file(*)", "read_url(*)", "execute_url(*)", "download_url(*)", "mcp(*)"]
  }
}
)json";
		// END ANTIGRAVITY SETTINGS
	}

	auto antigravity_review_agent_document() noexcept -> std::string_view
	{
		// BEGIN ANTIGRAVITY REVIEW AGENT (scripts/antigravity_qualification.py reads this text)
		return R"md(---
name: bpr-review
description: BetterPullReview review agent without web search.
mainAgent: true
subagent: false
inheritCustomizations: false
tools:
  - read_file
---
Follow the user's instructions and answer from the provided review context.
)md";
		// END ANTIGRAVITY REVIEW AGENT
	}

	auto antigravity_review_search_agent_document() noexcept -> std::string_view
	{
		// BEGIN ANTIGRAVITY REVIEW SEARCH AGENT (scripts/antigravity_qualification.py reads this text)
		return R"md(---
name: bpr-review-search
description: BetterPullReview review agent with web search only.
mainAgent: true
subagent: false
inheritCustomizations: false
tools:
  - read_file
  - search_web
---
Follow the user's instructions and answer from the provided review context.
)md";
		// END ANTIGRAVITY REVIEW SEARCH AGENT
	}

	auto valid_antigravity_settings_folder(const std::string_view aFolder) noexcept -> bool
	{
		if (aFolder.empty() || aFolder.size() > maximum_antigravity_settings_folder_bytes
			|| std::ranges::any_of(aFolder, [](const char aCharacter) { return static_cast<unsigned char>(aCharacter) < 0x20U || aCharacter == 0x7F; })) {
			return false;
		}
		const auto posix = aFolder.front() == '/';
		const auto drive = aFolder.size() >= 3U && ((aFolder[0] >= 'A' && aFolder[0] <= 'Z') || (aFolder[0] >= 'a' && aFolder[0] <= 'z')) && aFolder[1] == ':' && aFolder[2] == '\\';
		const auto unc   = aFolder.starts_with("\\\\");
		if (!posix && !drive && !unc) {
			return false;
		}
		auto start = std::size_t{ 0U };
		while (start <= aFolder.size()) {
			const auto stop      = aFolder.find_first_of("/\\", start);
			const auto component = aFolder.substr(start, stop == std::string_view::npos ? std::string_view::npos : stop - start);
			if (component == "." || component == "..") {
				return false;
			}
			if (stop == std::string_view::npos) {
				break;
			}
			start = stop + 1U;
		}
		return true;
	}

	auto antigravity_launch_arguments(const antigravity_qualification& aRecord, const std::string_view aFolder) -> std::optional<std::vector<std::string>>
	{
		if (!valid_antigravity_qualification(aRecord)) {
			return std::nullopt;
		}
		auto arguments = std::vector<std::string>{ };
		if (aRecord.OwnSettingsFolder) {
			if (!valid_antigravity_settings_folder(aFolder)) {
				return std::nullopt;
			}
			arguments.push_back("--gemini-dir=" + std::string{ aFolder });
		}
		arguments.insert(arguments.end(), aRecord.LaunchArguments.begin(), aRecord.LaunchArguments.end());
		return arguments;
	}

	auto stable_name(const antigravity_argument_problem aProblem) noexcept -> std::string_view
	{
		switch (aProblem) {
		case antigravity_argument_problem::no_subcommand:   return "no-subcommand";
		case antigravity_argument_problem::settings_folder: return "settings-folder";
		case antigravity_argument_problem::record_option:   return "record-option";
		case antigravity_argument_problem::contradicts:     return "contradicts";
		}
		return { };
	}

	auto inspect_antigravity_arguments(const std::span<const std::string> aArguments, const antigravity_qualification& aRecord, const std::string_view aFolder)
		-> std::optional<antigravity_argument_problem>
	{
		if (aArguments.empty() || aArguments.front() != "acp") {
			return antigravity_argument_problem::no_subcommand;
		}
		const auto rest = aArguments.subspan(1U);
		// Each option's value: its `=` spelling's, or the next argument when
		// that is not an option.
		const auto valueAt = [&rest](const std::size_t aAt) -> std::optional<std::string_view> {
			const std::string_view argument = rest[aAt];
			if (const auto equals = argument.find('='); equals != std::string_view::npos) {
				return argument.substr(equals + 1U);
			}
			if (aAt + 1U < rest.size() && !rest[aAt + 1U].starts_with("-")) {
				return std::string_view{ rest[aAt + 1U] };
			}
			return std::nullopt;
		};
		const auto nameOf  = [](const std::string_view aArgument) { return aArgument.substr(0U, aArgument.find('=')); };
		auto       folders = 0U;
		for (auto at = std::size_t{ 0U }; at < rest.size(); ++at) {
			if (!folder_option(rest[at])) {
				continue;
			}
			const auto name = nameOf(rest[at]);
			if ((name != "--gemini-dir" && name != "--gemini_dir") || !aRecord.OwnSettingsFolder || valueAt(at) != std::optional<std::string_view>{ aFolder } || ++folders > 1U) {
				return antigravity_argument_problem::settings_folder;
			}
		}
		if (aRecord.OwnSettingsFolder && (folders != 1U || !valid_antigravity_settings_folder(aFolder))) {
			return antigravity_argument_problem::settings_folder;
		}
		for (const std::string_view option : aRecord.LaunchArguments) {
			const auto name   = nameOf(option);
			const auto wanted = option.size() > name.size() ? std::optional{ option.substr(name.size() + 1U) } : std::nullopt;
			auto       found  = 0U;
			for (auto at = std::size_t{ 0U }; at < rest.size(); ++at) {
				if (nameOf(rest[at]) != name) {
					continue;
				}
				++found;
				// A valued option gives the record's value; a flag stands
				// alone (`--sandbox`, never `--sandbox=false`).
				if (wanted ? valueAt(at) != wanted : rest[at].size() != name.size()) {
					return antigravity_argument_problem::contradicts;
				}
			}
			if (found != 1U) {
				return antigravity_argument_problem::record_option;
			}
		}
		// A second agent, or a restriction's opposite, under a name the
		// record does not use.
		constexpr auto guarded = std::array<std::string_view, 3>{ "--agent", "--sandbox", "--include-default-customizations" };
		for (const std::string_view argument : rest) {
			const auto name = nameOf(argument);
			if (std::ranges::contains(guarded, name)
				&& !std::ranges::any_of(aRecord.LaunchArguments, [&name, &nameOf](const std::string_view aOption) { return nameOf(aOption) == name; })) {
				return antigravity_argument_problem::contradicts;
			}
		}
		return std::nullopt;
	}

	auto stable_name(const antigravity_launch_standing aStanding) noexcept -> std::string_view
	{
		switch (aStanding) {
		case antigravity_launch_standing::qualified:                return "qualified";
		case antigravity_launch_standing::not_qualified_as_written: return "not-qualified-as-written";
		}
		return { };
	}

	auto decide_antigravity_launch_standing(const std::span<const std::string> aArguments, const antigravity_qualification& aRecord, const std::string_view aFolder, const bool aCustom)
		-> antigravity_launch_standing
	{
		const auto qualified = antigravity_launch_arguments(aRecord, aFolder);
		if (aCustom || !qualified || aArguments.empty() || aArguments.front() != "acp" || !std::ranges::equal(aArguments.subspan(1U), *qualified)) {
			return antigravity_launch_standing::not_qualified_as_written;
		}
		return antigravity_launch_standing::qualified;
	}

	auto antigravity_sign_in_command(const std::string_view aProgram, const std::string_view aFolder, const agent_host_platform aPlatform) -> std::string
	{
		const auto windows = aPlatform == agent_host_platform::windows_x86_64 || aPlatform == agent_host_platform::windows_arm64;
		auto       command = shell_word(aProgram.empty() ? std::string_view{ "agy" } : aProgram, windows) + " acp --login";
		// [[BPR-2429]]: on macOS Antigravity CLI 1.5.20 keeps one Keychain
		// sign-in for every folder, so the plain login signs the review in.
		const auto shared = aPlatform == agent_host_platform::macos_arm64 || aPlatform == agent_host_platform::macos_x86_64;
		if (!shared && valid_antigravity_settings_folder(aFolder)) {
			command += " " + shell_word("--gemini-dir=" + std::string{ aFolder }, windows);
		}
		return command;
	}

	auto shipped_antigravity_qualifications() -> std::span<const antigravity_qualification>
	{
		// BPR-2429, BPR-2431. Each platform, scope and exact version a
		// qualification course passed, as
		// `scripts/antigravity_qualification.py record` writes it from the
		// kept results in `docs/verification/antigravity-qualifications/`.
		// macOS arm64 and Linux x86_64 qualify Review context only on 1.5.20
		// in BetterPullReview's own settings folder with `--agent=bpr-review`
		// (removing `search_web`, URL fetch, shell and write tools); the
		// checkout remains unqualified (its workspace MCP server starts).
		// clang-format off
		// Begin recorded qualifications (scripts/antigravity_qualification.py record; do not edit by hand)
		static const auto recorded = std::vector<antigravity_qualification>{
			{ .Platform        = agent_host_platform::macos_arm64,
			  .Scope           = agent_review_scope::review_context,
			  .Versions        = { "1.5.20" },
			  .LaunchArguments = { "--include-default-customizations=false", "--sandbox", "--agent=bpr-review" },
			  .OwnSettingsFolder = true },
			{ .Platform        = agent_host_platform::linux_x86_64,
			  .Scope           = agent_review_scope::review_context,
			  .Versions        = { "1.5.20" },
			  .LaunchArguments = { "--include-default-customizations=false", "--sandbox", "--agent=bpr-review" },
			  .OwnSettingsFolder = true },
		};
		// End recorded qualifications
		// clang-format on
		return recorded;
	}

	auto stable_name(const antigravity_scope_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case antigravity_scope_refusal::none:                  return "none";
		case antigravity_scope_refusal::not_qualified:         return "not_qualified";
		case antigravity_scope_refusal::bound_unavailable:     return "bound_unavailable";
		case antigravity_scope_refusal::own_mcp_configuration: return "own_mcp_configuration";
		case antigravity_scope_refusal::own_web_search:        return "own_web_search";
		case antigravity_scope_refusal::deferred_capability:   return "deferred_capability";
		}
		return "not_qualified";
	}

	auto decide_antigravity_scope(const antigravity_scope_facts& aFacts) -> antigravity_scope_decision
	{
		auto decision = antigravity_scope_decision{ };
		if (aFacts.DeferredCapability) {
			decision.Refusal = antigravity_scope_refusal::deferred_capability;
			return decision;
		}
		if (aFacts.OwnMcpConfiguration) {
			decision.Refusal = antigravity_scope_refusal::own_mcp_configuration;
			return decision;
		}
		if (aFacts.WebSearch == agent_web_search::own) {
			decision.Refusal = antigravity_scope_refusal::own_web_search;
			return decision;
		}
		auto checkout = record_for(aFacts.Qualified, aFacts.Platform, agent_review_scope::checkout, aFacts.WebSearch);
		auto context  = record_for(aFacts.Qualified, aFacts.Platform, agent_review_scope::review_context, aFacts.WebSearch);
		if (aFacts.Bound) {
			auto& bound = *aFacts.Bound == agent_review_scope::checkout ? checkout : context;
			if (bound) {
				decision.Record = std::move(bound);
				return decision;
			}
			decision.Refusal = antigravity_scope_refusal::bound_unavailable;
			if (checkout || context) {
				decision.Available = checkout ? agent_review_scope::checkout : agent_review_scope::review_context;
			}
			return decision;
		}
		if (checkout) {
			decision.Record = std::move(checkout);
		} else if (context) {
			decision.Record = std::move(context);
		} else {
			decision.Refusal = antigravity_scope_refusal::not_qualified;
		}
		return decision;
	}

	auto admit_antigravity_runtime(const antigravity_qualification& aRecord, const std::string_view aReportedVersion) -> bool
	{
		return valid_antigravity_qualification(aRecord) && std::ranges::contains(aRecord.Versions, aReportedVersion);
	}

	auto antigravity_start_log_phrases_of() noexcept -> antigravity_start_log_phrases { return { }; }

	auto stable_name(const antigravity_start_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case antigravity_start_refusal::folder_not_used:     return "folder-not-used";
		case antigravity_start_refusal::settings_not_loaded: return "settings-not-loaded";
		case antigravity_start_refusal::agent_not_loaded:    return "agent-not-loaded";
		case antigravity_start_refusal::auto_mode:           return "auto-mode";
		}
		return { };
	}

	auto antigravity_start_refusal_words(const antigravity_start_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case antigravity_start_refusal::folder_not_used:     return "Antigravity did not use BetterPullReview's settings folder, so nothing was sent.";
		case antigravity_start_refusal::settings_not_loaded: return "Antigravity did not load BetterPullReview's settings, so nothing was sent.";
		case antigravity_start_refusal::agent_not_loaded:    return "Antigravity did not load BetterPullReview's review agent, so nothing was sent.";
		case antigravity_start_refusal::auto_mode:           return "Antigravity started in a mode that approves on its own, so nothing was sent.";
		}
		return { };
	}

	auto admit_antigravity_start(const antigravity_qualification& aRecord, const antigravity_start_log_facts& aLog, const std::optional<std::string_view> aReportedMode)
		-> std::optional<antigravity_start_refusal>
	{
		if (aRecord.OwnSettingsFolder) {
			if (!aLog.Written || aLog.FolderFellBack) {
				return antigravity_start_refusal::folder_not_used;
			}
			if (aLog.SettingsNotLoaded) {
				return antigravity_start_refusal::settings_not_loaded;
			}
			const auto named = std::ranges::any_of(aRecord.LaunchArguments, [](const std::string_view aOption) { return aOption == "--agent" || aOption.starts_with("--agent="); });
			if (named && (!aLog.AgentLoaded || aLog.AgentFellBack)) {
				return antigravity_start_refusal::agent_not_loaded;
			}
		}
		if (aReportedMode == std::optional<std::string_view>{ "auto" }) {
			return antigravity_start_refusal::auto_mode;
		}
		return std::nullopt;
	}

	auto antigravity_check_qualification(const std::span<const antigravity_qualification> aQualified, const agent_host_platform aPlatform)
		-> std::optional<antigravity_qualification>
	{
		auto context = record_for(aQualified, aPlatform, agent_review_scope::review_context);
		return context ? std::move(context) : record_for(aQualified, aPlatform, agent_review_scope::checkout);
	}

	auto stable_name(const acp_request_verdict aVerdict) noexcept -> std::string_view
	{
		switch (aVerdict) {
		case acp_request_verdict::reject_once:       return "reject_once";
		case acp_request_verdict::cancelled:         return "cancelled";
		case acp_request_verdict::cancel_and_retire: return "cancel_and_retire";
		}
		return "cancel_and_retire";
	}

	auto stable_name(const acp_request_reason aReason) noexcept -> std::string_view
	{
		switch (aReason) {
		case acp_request_reason::malformed:    return "malformed";
		case acp_request_reason::stale:        return "stale";
		case acp_request_reason::out_of_scope: return "out_of_scope";
		case acp_request_reason::stopping:     return "stopping";
		}
		return "malformed";
	}

	auto decide_acp_request(const acp_request_facts& aFacts) noexcept -> acp_request_decision
	{
		const auto reason = !aFacts.WellFormed           ? acp_request_reason::malformed
			: !aFacts.SessionMatches || !aFacts.TurnOpen ? acp_request_reason::stale
			: aFacts.Cancelling                          ? acp_request_reason::stopping
														 : acp_request_reason::out_of_scope;
		if (reason == acp_request_reason::stopping) {
			return { .Verdict = acp_request_verdict::cancelled, .Reason = reason };
		}
		return { .Verdict = aFacts.RejectOffered ? acp_request_verdict::reject_once : acp_request_verdict::cancel_and_retire, .Reason = reason };
	}

	auto stable_name(const acp_turn_ending aEnding) noexcept -> std::string_view
	{
		switch (aEnding) {
		case acp_turn_ending::answered:                return "answered";
		case acp_turn_ending::stopped_after_refusal:   return "stopped_after_refusal";
		case acp_turn_ending::cut_short_after_refusal: return "cut_short_after_refusal";
		}
		return "answered";
	}

	auto decide_acp_turn_end(const acp_turn_end_facts& aFacts) noexcept -> acp_turn_ending
	{
		if (!aFacts.Refused) {
			return acp_turn_ending::answered;
		}
		return aFacts.Answered ? acp_turn_ending::cut_short_after_refusal : acp_turn_ending::stopped_after_refusal;
	}

	auto acp_turn_ending_words(const acp_turn_ending aEnding) noexcept -> std::string_view
	{
		switch (aEnding) {
		case acp_turn_ending::answered: return { };
		case acp_turn_ending::stopped_after_refusal:
			return "Stopped: Antigravity tried an action this review doesn't allow, and ended its turn without answering. Nothing it asked for ran. "
				   "Send your question again; it can answer from the review without changing files, running commands or fetching anything.";
		case acp_turn_ending::cut_short_after_refusal:
			return "Antigravity tried an action this review doesn't allow and ended its turn there, so this answer may be incomplete. Nothing it asked for ran.";
		}
		return { };
	}
} // namespace bpr::core
