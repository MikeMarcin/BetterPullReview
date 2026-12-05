#include "bpr/application/launch_options.hpp"

#include "bpr/core/agent_context_supplement.hpp"
#include "bpr/core/agent_grant.hpp"
#include "bpr/core/agent_run_policy.hpp"
#include "bpr/core/skill_delivery.hpp"
#include "bpr/core/skill_references.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace bpr::application {
	auto stable_name(const launch_run_kind aKind) noexcept -> std::string_view
	{
		switch (aKind) {
		case launch_run_kind::question: return "question";
		case launch_run_kind::review:   return "review";
		case launch_run_kind::writing:  return "writing";
		case launch_run_kind::drafting: return "drafting";
		}
		return { };
	}

	auto launch_run_kinds(const core::agent_protocol aProtocol) -> std::vector<launch_run_kind>
	{
		switch (aProtocol) {
		case core::agent_protocol::claude_stream_json: return { launch_run_kind::review, launch_run_kind::question, launch_run_kind::writing, launch_run_kind::drafting };
		case core::agent_protocol::codex_jsonl_exec:
		case core::agent_protocol::codex_app_server:   return { launch_run_kind::review, launch_run_kind::question, launch_run_kind::drafting };
		case core::agent_protocol::antigravity_acp:    return { launch_run_kind::question };
		case core::agent_protocol::external_terminal:  return { };
		}
		return { };
	}

	auto launch_preview_words(const launch_preview_value aValue) -> std::string
	{
		switch (aValue) {
		case launch_preview_value::workspace:       return "‹workspace›";
		case launch_preview_value::scratch_folder:  return "‹scratch folder›";
		case launch_preview_value::skills_folder:   return "‹skills folder›";
		case launch_preview_value::instructions:    return "‹instructions›";
		case launch_preview_value::settings_folder: return "‹its settings folder›";
		case launch_preview_value::checkout:        return "‹checkout›";
		}
		return { };
	}

	auto launch_preview_platform() noexcept -> core::agent_host_platform
	{
#if defined(BPR_AGENT_INTEGRATIONS)
		return current_agent_host_platform();
#else
		return core::agent_host_platform::other;
#endif
	}

#if defined(BPR_AGENT_INTEGRATIONS)
	namespace {
		/// The folders a preview's run is given: absolute paths no run is
		/// ever started in, written back as their names.
		constexpr auto preview_workspace    = std::string_view{ "/bpr-launch-preview/workspace" };
		constexpr auto preview_scratch      = std::string_view{ "/bpr-launch-preview/scratch" };
		constexpr auto preview_settings     = std::string_view{ "/bpr-launch-preview/antigravity" };
		constexpr auto preview_instructions = std::string_view{ "BPR-LAUNCH-PREVIEW-INSTRUCTIONS" };
		constexpr auto preview_skill        = std::string_view{ "bpr-launch-preview" };

		[[nodiscard]] auto no_parent(const std::string&) -> std::optional<std::string> { return std::nullopt; }

		[[nodiscard]] auto synthetic_oid(const std::uint8_t aSeed) -> core::git_commit_oid
		{
			auto bytes = std::array<std::uint8_t, 32U>{ };
			for (auto index = std::size_t{ 0U }; index < 20U; ++index) {
				bytes.at(index) = static_cast<std::uint8_t>(aSeed + index);
			}
			return core::git_commit_oid{ core::git_hash_algorithm::sha1, bytes };
		}

		/// A supplement that carries no pull request content: a placeholder
		/// address, no file, note, draft or selection; only the question
		/// and the named skill.
		[[nodiscard]] auto launch_supplement(const core::agent_profile_id aProfile, std::string aQuestion, std::optional<core::supplement_skill> aSkill)
			-> std::optional<core::agent_context_supplement>
		{
			const auto session = core::agent_session_id{ 1U };
			auto       request = core::agent_supplement_request{
				.ApplicationSession = core::application_session_id{ 1U },
				.Session            = {
					.Id      = session,
					.Profile = aProfile,
					.Binding = {
						.Host        = core::git_host_id{ 1U },
						.Repository  = core::repository_id{ 1U },
						.PullRequest = core::pull_request_id{ 1U },
						.BaseOid     = synthetic_oid(1U),
						.HeadOid     = synthetic_oid(2U),
						.LeftEpoch   = core::epoch_ordinal{ 1U },
						.RightEpoch  = core::epoch_ordinal{ 2U },
					},
				},
				.PullRequestUrl = "https://betterpullreview.invalid/launch-test",
			};
			if (!aQuestion.empty()) {
				request.Message = core::agent_chat_message{ .Session = session, .Text = std::move(aQuestion) };
			}
			if (aSkill) {
				request.Skills.push_back(std::move(*aSkill));
			}
			return core::build_agent_supplement(request);
		}

		[[nodiscard]] auto marker_skill(const std::string_view aName) -> core::supplement_skill
		{
			return { .Name   = std::string{ aName },
					 .Source = std::string{ core::stable_name(core::skill_source::personal) },
					 .Origin = "BetterPullReview",
					 .Text   = "---\nname: " + std::string{ aName } + "\ndescription: \"BetterPullReview's launch test.\"\n---\nNothing to do: this skill only shows that skills load.\n" };
		}

		/// What a run of \p aKind is given, as the paths that launch it give it.
		[[nodiscard]] auto kind_options(const core::agent_entry& aEntry, const launch_run_kind aKind, const core::agent_web_search aWebSearch, std::string aScratch,
										std::string aCheckout, const core::agent_host_platform aPlatform) -> agent_launch_options
		{
			auto options                  = agent_launch_options{ };
			options.Requested.Model       = aEntry.Model.empty() ? std::nullopt : std::optional{ aEntry.Model };
			options.Requested.Effort      = aEntry.Effort.empty() ? std::nullopt : std::optional{ aEntry.Effort };
			options.RunChecks             = aEntry.StrictRunChecks ? agent_run_checks::strict : agent_run_checks::relaxed;
			options.RelyOnLauncherSandbox = aEntry.RelyOnLauncherSandbox;
			options.McpServers            = aEntry.McpServers;
			options.WebSearch             = aWebSearch;
			options.Instructions          = aEntry.Instructions;
			options.SkillDelivery         = aEntry.Skills;
			options.SystemInstructions    = std::string{ preview_instructions };
			switch (aKind) {
			case launch_run_kind::question:
				options.Path                = core::agent_run_path::agent_tab;
				options.PullRequestCheckout = { std::move(aCheckout) };
				break;
			case launch_run_kind::review:
				options.Path                = core::agent_run_path::agent_tab;
				options.PullRequestCheckout = { std::move(aCheckout) };
				break;
			case launch_run_kind::writing:
				options.Path        = core::agent_run_path::enhance_writing;
				options.WritingOnly = true;
				break;
			case launch_run_kind::drafting:
				options.Path          = core::agent_run_path::tour_field_draft;
				options.ReadOnlyTools = true;
				break;
			}
			const auto capabilities = core::protocol_capabilities(aEntry.Protocol);
			if (capabilities.Grants && aKind == launch_run_kind::review) {
				// RFC-BPR-0104. Windows paths cannot be named in a scratch
				// grant. Use the read-only launch with the same real workspace.
				if (aPlatform == core::agent_host_platform::windows_x86_64 || aPlatform == core::agent_host_platform::windows_arm64) {
					options.ReadOnlyTools         = true;
					options.RelyOnLauncherSandbox = false;
				} else {
					options.Grant = agent_launch_grant{ .ScratchFolder = std::move(aScratch) };
				}
			}
			if (aEntry.Protocol == core::agent_protocol::antigravity_acp) {
				options.PullRequestCheckout.clear();
				options.RelyOnLauncherSandbox = false;
			}
			if (aEntry.Protocol != core::agent_protocol::codex_jsonl_exec && aEntry.Protocol != core::agent_protocol::codex_app_server) {
				options.RelyOnLauncherSandbox = false;
			}
			return options;
		}

		/// The admitted record a launch of \p aEntry renders under here.
		[[nodiscard]] auto antigravity_record(const std::span<const core::antigravity_qualification> aRecords, const core::agent_host_platform aPlatform,
											  const core::agent_web_search aWebSearch) -> const core::antigravity_qualification*
		{
			const auto found = std::ranges::find_if(aRecords, [aPlatform, aWebSearch](const core::antigravity_qualification& aRecord) {
				return aRecord.Platform == aPlatform && aRecord.Scope == core::agent_review_scope::review_context && aRecord.WebSearch == aWebSearch;
			});
			return found == aRecords.end() ? nullptr : &*found;
		}

		template <typename Problem>
		[[nodiscard]] auto rule_name(const Problem aProblem) -> std::string
		{
			return std::string{ core::stable_name(aProblem) };
		}

		[[nodiscard]] auto words_of(const core::claude_argument_problem aProblem) -> std::string
		{
			using problem = core::claude_argument_problem;
			switch (aProblem) {
			case problem::no_print_mode:           return "Print mode (-p) must be written, or the agent waits for a person.";
			case problem::instructions_file:       return "Instructions are given inline, never as a file.";
			case problem::open_variadic:           return "An option that takes several values must be followed by another option, or it takes what comes after.";
			case problem::write_rule_without_edit: return "A Write rule needs an Edit rule for the same folder.";
			case problem::project_settings:        return "Only your own settings may be read here.";
			case problem::settings_not_user_only:  return "This run must read only your own settings (--setting-sources user).";
			case problem::mcp_not_off:             return "MCP servers must stay off on this run.";
			case problem::skill_tool:              return "The Skill tool is never given to a run.";
			case problem::plugin_source:           return "Plugins come only from the one staged skills folder.";
			case problem::slash_commands:          return "Slash commands must stay as this run needs them.";
			case problem::web_search_wider:        return "Web access may not be wider than the Web search setting allows.";
			}
			return { };
		}

		[[nodiscard]] auto words_of(const core::codex_sandbox_problem aProblem) -> std::string
		{
			using problem = core::codex_sandbox_problem;
			switch (aProblem) {
			case problem::sandbox_off_unasked: return "Codex's sandbox may be turned off only by Rely on the launcher's sandbox.";
			case problem::mixed_sandbox:       return "Only one sandbox may be named.";
			case problem::read_only_lost:      return "A read-only run must keep --sandbox read-only.";
			case problem::approval_unset:      return "A run that may write must say approval_policy=\"never\".";
			}
			return { };
		}

		[[nodiscard]] auto words_of(const core::codex_web_search_problem) -> std::string { return "With Web search off, both of Codex's web search overrides must stand, and nothing after them may undo them."; }

		[[nodiscard]] auto words_of(const core::antigravity_argument_problem aProblem) -> std::string
		{
			using problem = core::antigravity_argument_problem;
			switch (aProblem) {
			case problem::no_subcommand:   return "acp comes first after your arguments.";
			case problem::settings_folder: return "BetterPullReview's settings folder is named once, and no other folder.";
			case problem::record_option:   return "Each option of the qualified launch is said once, with its value.";
			case problem::contradicts:     return "Nothing may name a second agent or undo a restriction.";
			}
			return { };
		}

		[[nodiscard]] auto words_of(const core::launch_profile_problem aProblem) -> std::string
		{
			using problem = core::launch_profile_problem;
			switch (aProblem) {
			case problem::newer_revision:       return "These launch options were made by a newer BetterPullReview.";
			case problem::unknown_part:         return "A part named here is not one this agent's command line has.";
			case problem::repeated_part:        return "A part is placed twice.";
			case problem::form_not_offered:     return "This agent's command line does not offer that way of writing.";
			case problem::hardening_not_custom: return "Only a custom agent may leave BetterPullReview's writing settings out.";
			case problem::yours_too_large:      return "Your arguments are too many or too long, are empty, or hold a control character.";
			case problem::placeholder:          return "Only {workspace} and {scratch} may be used, and only at the end of an argument.";
			case problem::widens_web_search:    return "Your arguments may not turn on a web tool.";
			case problem::antigravity_option:   return "Your arguments may not name an option Antigravity's own parts use.";
			case problem::pinned_part:          return "The subcommand stays first and Codex's - stays last.";
			}
			return { };
		}

		/// The rendered argument a failing check is about: the one of the
		/// reviewer's that, left out, lets the check pass; else the option a
		/// rule names.
		template <typename Fails>
		[[nodiscard]] auto locate(const core::launch_rendering& aRendering, const std::size_t aFixed, const Fails& aFails) -> std::optional<std::size_t>
		{
			for (auto index = aFixed; index < aRendering.Arguments.size(); ++index) {
				if (aRendering.Origins.at(index).Kind != core::launch_origin::kind::yours) {
					continue;
				}
				auto without = std::vector<std::string>(aRendering.Arguments.begin() + static_cast<std::ptrdiff_t>(aFixed), aRendering.Arguments.end());
				without.erase(without.begin() + static_cast<std::ptrdiff_t>(index - aFixed));
				if (!aFails(std::span<const std::string>{ without })) {
					return index;
				}
			}
			return std::nullopt;
		}

		/// The option a Claude rule is about, where it names one.
		[[nodiscard]] auto claude_argument(const std::span<const std::string> aArguments, const std::size_t aFixed, const core::claude_argument_problem aProblem) -> std::optional<std::size_t>
		{
			const auto variadic = [](const std::string_view aArgument) { return std::ranges::find(core::claude_variadic_options, aArgument) != core::claude_variadic_options.end(); };
			switch (aProblem) {
			case core::claude_argument_problem::open_variadic: {
				// The last option that takes several values: if no other
				// option follows it, the list runs open from there.
				auto open = std::optional<std::size_t>{ };
				for (auto index = aFixed; index < aArguments.size(); ++index) {
					if (variadic(aArguments[index])) {
						open = index;
					} else if (open && aArguments[index].starts_with("-") && aArguments[index].size() > 1U) {
						open.reset();
					}
				}
				return open;
			}
			case core::claude_argument_problem::project_settings:
				for (auto index = aFixed; index + 1U < aArguments.size(); ++index) {
					if (aArguments[index] == "--setting-sources" && aArguments[index + 1U] != claude_user_setting_source) {
						return index + 1U;
					}
				}
				return std::nullopt;
			default: return std::nullopt;
			}
		}

		void replace_all(std::string& aText, const std::string_view aFrom, const std::string_view aTo)
		{
			for (auto at = aText.find(aFrom); at != std::string::npos; at = aText.find(aFrom, at + aTo.size())) {
				aText.replace(at, aFrom.size(), aTo);
			}
		}

		/// \p aArguments with every host-made value named.
		void name_host_values(std::vector<std::string>& aArguments, const std::span<const core::launch_origin> aOrigins)
		{
			for (auto index = std::size_t{ 0U }; index < aArguments.size(); ++index) {
				if (aOrigins[index].Kind != core::launch_origin::kind::part) {
					continue;
				}
				auto& argument = aArguments[index];
				replace_all(argument, core::skill_stage_placeholder, launch_preview_words(launch_preview_value::skills_folder));
				replace_all(argument, preview_scratch, launch_preview_words(launch_preview_value::scratch_folder));
				replace_all(argument, preview_workspace, launch_preview_words(launch_preview_value::workspace));
				replace_all(argument, preview_settings, launch_preview_words(launch_preview_value::settings_folder));
				replace_all(argument, preview_instructions, launch_preview_words(launch_preview_value::instructions));
				replace_all(argument, core::launch_workspace_placeholder, launch_preview_words(launch_preview_value::workspace));
			}
		}
	} // namespace

	auto preview_entry_launch(const core::agent_entry& aEntry, const launch_run_kind aKind, const std::span<const core::antigravity_qualification> aRecords, const core::agent_host_platform aPlatform)
		-> entry_launch_preview
	{
		return preview_entry_launch(aEntry, aKind, aEntry.WebSearch, aRecords, aPlatform);
	}

	auto preview_entry_launch(const core::agent_entry& aEntry, const launch_run_kind aKind, const core::agent_web_search aWebSearch,
							  const std::span<const core::antigravity_qualification> aRecords, const core::agent_host_platform aPlatform) -> entry_launch_preview
	{
		auto preview = entry_launch_preview{ };
		if (!std::ranges::contains(launch_run_kinds(aEntry.Protocol), aKind)) {
			return preview;
		}
		const auto refuse = [&preview, aKind, aWebSearch](std::string aRule, std::string aWords, const std::optional<std::size_t> aArgument) {
			if (!preview.Refusal) {
				preview.Refusal = launch_check_refusal{ .Kind = aKind, .WebSearch = aWebSearch, .Rule = std::move(aRule), .Words = std::move(aWords), .Argument = aArgument };
			}
		};
		const auto launch = core::entry_launch_profile(aEntry);
		if (!launch) {
			return preview;
		}
		const auto profile    = core::entry_profile(aEntry);
		const auto skill      = aKind == launch_run_kind::review ? std::optional{ marker_skill(preview_skill) } : std::nullopt;
		const auto supplement = launch_supplement(profile.Id, "Preview.", skill);
		if (!supplement) {
			return preview;
		}
		const auto options = kind_options(aEntry, aKind, aWebSearch, std::string{ preview_scratch }, std::string{ preview_workspace }, aPlatform);
		auto       built   = build_agent_launch(profile, *supplement, no_parent, options);
		if (!built || !built->Rendered) {
			return preview;
		}
		preview.Available        = true;
		auto& rendered           = *built->Rendered;
		rendered.Profile         = *launch;
		rendered.Fixed           = aEntry.Arguments;
		const auto* const record = aEntry.Protocol == core::agent_protocol::antigravity_acp ? antigravity_record(aRecords, aPlatform, aWebSearch) : nullptr;
		if (record != nullptr) {
			auto& intent = rendered.Intent;
			intent.SettingsFolder.reset();
			intent.Restrictions.clear();
			intent.ReviewAgent.clear();
			if (record->OwnSettingsFolder) {
				intent.SettingsFolder = std::string{ preview_settings };
			}
			for (const auto& argument : record->LaunchArguments) {
				(argument.starts_with("--agent=") || argument == "--agent" ? intent.ReviewAgent : intent.Restrictions).push_back(argument);
			}
		}
		const auto rendering = core::render_launch_arguments(rendered.Profile, rendered.Intent, rendered.Fixed);
		const auto fixed     = std::min(rendered.Fixed.size(), rendering.Arguments.size());
		const auto own       = std::span<const std::string>{ rendering.Arguments }.subspan(fixed);
		// The profile first: one the core refuses renders as its Standard.
		if (const auto problem = core::inspect_launch_profile(*launch)) {
			auto argument = std::optional<std::size_t>{ };
			for (auto index = fixed; index < rendering.Arguments.size() && !argument; ++index) {
				if (rendering.Origins[index].Kind == core::launch_origin::kind::yours) {
					argument = index;
				}
			}
			refuse(rule_name(*problem), words_of(*problem), argument);
		}
		if (rendered.Claude) {
			const auto expectation = *rendered.Claude;
			if (const auto problem = core::inspect_claude_arguments(own, expectation)) {
				const auto fails = [expectation](const std::span<const std::string> aOwn) { return core::inspect_claude_arguments(aOwn, expectation).has_value(); };
				auto       where = locate(rendering, fixed, fails);
				refuse(rule_name(*problem), words_of(*problem), where ? where : claude_argument(rendering.Arguments, fixed, *problem));
			}
		}
		if (rendered.CodexSandbox) {
			const auto mode      = *rendered.CodexSandbox;
			const auto appServer = aEntry.Protocol == core::agent_protocol::codex_app_server;
			if (const auto problem = core::inspect_codex_sandbox_arguments(own, mode, appServer)) {
				const auto fails = [mode, appServer](const std::span<const std::string> aOwn) { return core::inspect_codex_sandbox_arguments(aOwn, mode, appServer).has_value(); };
				refuse(rule_name(*problem), words_of(*problem), locate(rendering, fixed, fails));
			}
			if (rendered.Intent.WebSearchOff) {
				if (const auto problem = core::inspect_codex_web_search_arguments(own, core::agent_web_search::off)) {
					const auto fails = [](const std::span<const std::string> aOwn) { return core::inspect_codex_web_search_arguments(aOwn, core::agent_web_search::off).has_value(); };
					refuse(rule_name(*problem), words_of(*problem), locate(rendering, fixed, fails));
				}
			}
		}
		if (record != nullptr) {
			if (const auto problem = core::inspect_antigravity_arguments(own, *record, preview_settings)) {
				const auto fails = [record](const std::span<const std::string> aOwn) { return core::inspect_antigravity_arguments(aOwn, *record, preview_settings).has_value(); };
				refuse(rule_name(*problem), words_of(*problem), locate(rendering, fixed, fails));
			} else {
				preview.Standing         = core::decide_antigravity_launch_standing(own, *record, preview_settings, !aEntry.Preset.has_value());
				preview.QualifiedVersion = record->Versions.empty() ? std::string{ } : record->Versions.front();
			}
		}
		preview.Arguments = rendering.Arguments;
		preview.Origins   = rendering.Origins;
		name_host_values(preview.Arguments, preview.Origins);
		return preview;
	}

	auto inspect_entry_launches(const core::agent_entry& aEntry) -> std::optional<launch_check_refusal>
	{
		const auto records  = core::shipped_antigravity_qualifications();
		const auto platform = current_agent_host_platform();
		for (const auto kind : launch_run_kinds(aEntry.Protocol)) {
			for (const auto value : { core::agent_web_search::off, core::agent_web_search::search_only, core::agent_web_search::own }) {
				if (!core::web_search_supported(aEntry.Protocol, value)) {
					continue;
				}
				auto preview = preview_entry_launch(aEntry, kind, value, records, platform);
				if (preview.Refusal) {
					return std::move(preview.Refusal);
				}
			}
		}
		return std::nullopt;
	}

	auto build_launch_test(const core::agent_entry& aEntry, std::string aProgram, const launch_test_folders& aFolders, std::string aMarker, std::string aNonce,
						   const environment_reader& aParent, const std::span<const core::antigravity_qualification> aRecords, const core::agent_host_platform aPlatform)
		-> std::expected<launch_test_launch, agent_launch_failure>
	{
		// The plain-text harness has no command line to test.
		if (aEntry.Protocol == core::agent_protocol::external_terminal) {
			return std::unexpected(agent_launch_failure::invalid_profile);
		}
		// [[BPR-2495]]. Antigravity is tested as its runs start: an Agent tab
		// question under the record admitted here, in BetterPullReview's own
		// settings folder, so the check at start is one of the test's checks.
		const auto        antigravity = aEntry.Protocol == core::agent_protocol::antigravity_acp;
		const auto* const record      = antigravity ? antigravity_record(aRecords, aPlatform, aEntry.WebSearch) : nullptr;
		if (antigravity && (record == nullptr || (record->OwnSettingsFolder && !core::valid_antigravity_settings_folder(aFolders.AntigravitySettings)))) {
			return std::unexpected(agent_launch_failure::unsupported_runtime_settings);
		}
		const auto launch = core::entry_launch_profile(aEntry);
		if (!launch) {
			return std::unexpected(agent_launch_failure::invalid_profile);
		}
		const auto profile         = core::entry_profile(aEntry);
		auto       question        = std::string{ launch_test_question_lead } + " Reply with one short sentence that includes the word " + aNonce + ".";
		auto       options         = kind_options(aEntry, antigravity ? launch_run_kind::question : launch_run_kind::review, aEntry.WebSearch, aFolders.Scratch, aFolders.Workspace, aPlatform);
		options.SystemInstructions = std::string{ launch_test_question_lead } + " End your answer with the word " + aMarker + ".";
		const auto supplement      = launch_supplement(profile.Id, std::move(question), marker_skill(launch_test_skill_name));
		if (!supplement) {
			return std::unexpected(agent_launch_failure::invalid_run_snapshot);
		}
		auto built = build_agent_launch(profile, *supplement, aParent, options);
		if (!built) {
			return std::unexpected(built.error());
		}
		auto& request = *built;
		if (!request.Rendered) {
			return std::unexpected(agent_launch_failure::invalid_profile);
		}
		request.Rendered->Profile          = *launch;
		request.Rendered->Fixed            = aEntry.Arguments;
		request.Executable                 = std::move(aProgram);
		request.WorkingDirectory           = aFolders.Workspace;
		request.ExpectedWorkingDirectories = { aFolders.Workspace };
		request.Profile                    = profile.Id;
		request.Run                        = core::agent_run_id{ 1U };
		if (record != nullptr) {
			if (!apply_antigravity_qualification(request, *record, record->OwnSettingsFolder ? std::string_view{ aFolders.AntigravitySettings } : std::string_view{ })) {
				return std::unexpected(agent_launch_failure::unsafe_arguments);
			}
		} else if (!render_agent_launch(request)) {
			return std::unexpected(agent_launch_failure::unsafe_arguments);
		}
		const auto staged = request.SkillStage.has_value();
		return launch_test_launch{ .Request           = std::move(request),
								   .Marker            = std::move(aMarker),
								   .Nonce             = std::move(aNonce),
								   .SkillsAsked       = staged,
								   .RestrictionsAsked = record != nullptr,
								   .FolderAsked       = !antigravity };
	}

	auto observe_launch_test(const agent_run_result& aResult, const launch_test_launch& aLaunch) -> core::launch_test_observation
	{
		using stop       = core::launch_test_observation::stop;
		auto observation = core::launch_test_observation{ .SkillsAsked = aLaunch.SkillsAsked, .RestrictionsAsked = aLaunch.RestrictionsAsked, .FolderAsked = aLaunch.FolderAsked };
		if (aResult.Outcome != agent_run_outcome::success) {
			const auto failure = aResult.Outcome == agent_run_outcome::protocol_failure ? aResult.ProtocolFailure : std::nullopt;
			if (failure == agent_protocol_failure::start_refused && aLaunch.RestrictionsAsked) {
				// [[BPR-2495]]. The check at start refused it: which fact.
				observation.Stopped      = stop::start_refused;
				observation.StartRefusal = aResult.StartRefusal;
			} else if (failure == agent_protocol_failure::not_signed_in || names_agent_sign_in_failure(aResult.StandardError)) {
				observation.Stopped = stop::not_signed_in;
			} else if (failure == agent_protocol_failure::working_directory_mismatch) {
				observation.Stopped      = stop::wrong_folder;
				observation.LaunchFolder = aResult.StartedIn == agent_start_folder::scratch || aResult.StartedIn == agent_start_folder::skills;
			} else if (failure == agent_protocol_failure::skills_not_loaded) {
				observation.Stopped = stop::skills_not_loaded;
			} else {
				observation.Stopped = stop::did_not_start;
			}
			return observation;
		}
		auto answer = std::string{ };
		for (const auto& item : aResult.AssistantItems) {
			answer += item;
		}
		observation.MarkerSeen = !aLaunch.Marker.empty() && answer.find(aLaunch.Marker) != std::string::npos;
		observation.NonceSeen  = !aLaunch.Nonce.empty() && answer.find(aLaunch.Nonce) != std::string::npos;
		return observation;
	}
#else
	// An agent-free graph builds no agent launch: no kind of run is rendered,
	// nothing is refused here, and there is no test to make.
	auto preview_entry_launch(const core::agent_entry&, launch_run_kind, std::span<const core::antigravity_qualification>, core::agent_host_platform) -> entry_launch_preview { return { }; }

	auto preview_entry_launch(const core::agent_entry&, launch_run_kind, core::agent_web_search, std::span<const core::antigravity_qualification>, core::agent_host_platform) -> entry_launch_preview
	{
		return { };
	}

	auto inspect_entry_launches(const core::agent_entry&) -> std::optional<launch_check_refusal> { return std::nullopt; }

	auto build_launch_test(const core::agent_entry&, std::string, const launch_test_folders&, std::string, std::string, const environment_reader&, std::span<const core::antigravity_qualification>,
						   core::agent_host_platform) -> std::expected<launch_test_launch, agent_launch_failure>
	{
		return std::unexpected(agent_launch_failure::invalid_profile);
	}

	auto observe_launch_test(const agent_run_result&, const launch_test_launch&) -> core::launch_test_observation { return { }; }
#endif

	namespace {
		/// The agent's own sign-in failure words, and the version it
		/// reported; neither is read in a graph without agent integrations.
		[[nodiscard]] auto says_signed_out([[maybe_unused]] const std::string_view aErrors) noexcept -> bool
		{
#if defined(BPR_AGENT_INTEGRATIONS)
			return names_agent_sign_in_failure(aErrors);
#else
			return false;
#endif
		}

		[[nodiscard]] auto reported_version([[maybe_unused]] const agent_run_result& aResult) -> std::string
		{
#if defined(BPR_AGENT_INTEGRATIONS)
			return claude_init_version(aResult);
#else
			return { };
#endif
		}
	} // namespace

	auto launch_failure_of(const agent_run_result& aResult) -> std::optional<core::launch_failure>
	{
		if (aResult.Outcome == agent_run_outcome::success || aResult.Outcome == agent_run_outcome::cancelled) {
			return writes_all_failed(aResult) ? std::optional{ core::launch_failure::granted_write_failed } : std::nullopt;
		}
		const auto failure = aResult.Outcome == agent_run_outcome::protocol_failure ? aResult.ProtocolFailure : std::nullopt;
		if (failure == agent_protocol_failure::working_directory_mismatch) {
			return aResult.StartedIn == agent_start_folder::scratch || aResult.StartedIn == agent_start_folder::skills ? core::launch_failure::started_in_launch_folder
																													   : core::launch_failure::started_elsewhere;
		}
		if (failure == agent_protocol_failure::not_signed_in || says_signed_out(aResult.StandardError)) {
			return core::launch_failure::not_signed_in;
		}
		if (failure == agent_protocol_failure::skills_not_loaded) {
			return core::launch_failure::skills_not_loaded;
		}
		if (failure == agent_protocol_failure::tool_refused) {
			return core::launch_failure::tool_refused;
		}
		// [[BPR-2495]]. Antigravity's check at start: the fact it refused.
		if (failure == agent_protocol_failure::start_refused && aResult.StartRefusal) {
			return core::launch_failure_of_start_refusal(*aResult.StartRefusal);
		}
		// [[BPR-2142]]. The launcher's own argument taken into an open list.
		if (aResult.StandardError.find("Input must be provided") != std::string::npos) {
			return core::launch_failure::question_missing;
		}
		// [[BPR-2441]]. A launcher that refuses Codex's `--cd`.
		if (aResult.StandardError.find("'--cd'") != std::string::npos) {
			return core::launch_failure::work_folder_refused;
		}
		return std::nullopt;
	}

	auto offered_launch_remedies(const core::agent_entry& aEntry, const core::launch_failure aFailure) -> std::vector<core::launch_remedy>
	{
		const auto profile = core::entry_launch_profile(aEntry);
		if (!profile) {
			return { };
		}
		auto offered = core::launch_remedies(aFailure, *profile, !aEntry.Preset.has_value());
		std::erase_if(offered, [&aEntry](const core::launch_remedy aRemedy) {
			if (!core::launch_remedy_edits(aRemedy)) {
				return false;
			}
			const auto edited = core::entry_with_launch_remedy(aEntry, aRemedy);
			return !edited || inspect_entry_launches(*edited).has_value();
		});
		return offered;
	}

	auto launch_report_facts_of(const agent_run_result& aResult, const launch_run_kind aKind) -> launch_report_facts
	{
		auto facts         = launch_report_facts{ };
		facts.Kind         = aKind;
		facts.Outcome      = std::string{ name(aResult.Outcome) };
		facts.Failure      = aResult.Outcome == agent_run_outcome::protocol_failure && aResult.ProtocolFailure ? std::string{ name(*aResult.ProtocolFailure) } : std::string{ };
		facts.Launch       = launch_failure_of(aResult);
		facts.ExitCode     = aResult.ExitCode;
		facts.StartedIn    = aResult.StartedIn;
		facts.StartRefusal = aResult.StartRefusal;
		auto version       = reported_version(aResult).substr(0U, core::maximum_launch_test_version_bytes);
		if (std::ranges::all_of(version, [](const char aCharacter) { return (aCharacter >= '0' && aCharacter <= '9') || (aCharacter >= 'a' && aCharacter <= 'z') || (aCharacter >= 'A' && aCharacter <= 'Z') || aCharacter == '.' || aCharacter == '-' || aCharacter == '+'; })) {
			facts.Version = std::move(version);
		}
		return facts;
	}

	auto launch_report(const core::agent_entry& aEntry, const launch_report_facts& aFacts, const bool aIncludeOwn) -> std::string
	{
		auto       text    = std::string{ "BetterPullReview launch report\n" };
		const auto profile = core::entry_launch_profile(aEntry);
		text += "Speaks: " + std::string{ core::stable_name(aEntry.Protocol) } + (aEntry.Preset ? ", added as itself\n" : ", a custom agent\n");
		if (profile) {
			const auto lines = core::launch_profile_change_lines(*profile, aIncludeOwn);
			text += "Command line: " + std::string{ core::stable_name(profile->Base) } + ", revision " + std::to_string(profile->BaseRevision) + ", " + std::to_string(lines.size())
				+ (lines.size() == 1U ? " change\n" : " changes\n");
			for (const auto& line : lines) {
				text += "  " + line + "\n";
			}
		}
		// RFC-BPR-0134 AC16 ([[BPR-2488]]). Whether the launch is the one a
		// course qualified, as the Launch Options tab says it.
		if (aEntry.Protocol == core::agent_protocol::antigravity_acp) {
			const auto standing = preview_entry_launch(aEntry, aFacts.Kind, core::shipped_antigravity_qualifications(), launch_preview_platform());
			text += "Antigravity launch: "
				+ (!standing.Standing                                                       ? std::string{ "no qualified launch on this computer" }
					   : *standing.Standing == core::antigravity_launch_standing::qualified ? "the qualified launch for " + standing.QualifiedVersion
																							: std::string{ "not qualified as written, checked each time it starts" })
				+ "\n";
		}
		text += "Kind of run: " + std::string{ stable_name(aFacts.Kind) } + "\n";
		text += "Arguments after the program:\n";
		const auto preview = preview_entry_launch(aEntry, aFacts.Kind, { }, launch_preview_platform());
		auto       fixed   = std::size_t{ 0U };
		auto       yours   = std::size_t{ 0U };
		for (auto index = std::size_t{ 0U }; index < preview.Arguments.size(); ++index) {
			const auto kind     = index < preview.Origins.size() ? preview.Origins[index].Kind : core::launch_origin::kind::part;
			auto       argument = preview.Arguments[index];
			if (kind == core::launch_origin::kind::fixed && !aIncludeOwn) {
				argument = "\u2039your fixed argument " + std::to_string(++fixed) + "\u203a";
			} else if (kind == core::launch_origin::kind::yours && !aIncludeOwn) {
				argument = "\u2039your argument " + std::to_string(++yours) + "\u203a";
			}
			text += "  " + std::to_string(index + 1U) + "  " + argument + "\n";
		}
		text += "Ended: " + aFacts.Outcome + (aFacts.Failure.empty() ? std::string{ } : " (" + aFacts.Failure + ")") + "\n";
		if (aFacts.Launch) {
			text += "Launch failure: " + std::string{ core::stable_name(*aFacts.Launch) } + "\n";
		}
		if (aFacts.ExitCode) {
			text += "Exit code: " + std::to_string(*aFacts.ExitCode) + "\n";
		}
		text += "Reported version: " + (aFacts.Version.empty() ? std::string{ "none" } : aFacts.Version) + "\n";
		if (aFacts.StartRefusal) {
			text += "Check at start: " + std::string{ core::stable_name(*aFacts.StartRefusal) } + "\n";
		}
		if (aFacts.StartedIn != agent_start_folder::unknown) {
			text += "Started in: " + std::string{ stable_name(aFacts.StartedIn) } + "\n";
		}
		return text;
	}

	auto find_working_launch(const core::agent_entry& aEntry, const core::launch_test_observation& aFirst, const launch_test_runner& aRun) -> std::vector<launch_find_row>
	{
		struct candidate
		{
			core::launch_remedy Remedy = core::launch_remedy::none;
			core::agent_entry   Entry;
		};
		auto       queue = std::vector<candidate>{ };
		const auto offer = [&queue](const core::agent_entry& aFrom, const core::launch_test_row& aRow, const core::launch_test_observation& aObserved) {
			if (!aRow.FirstFailure) {
				return;
			}
			const auto failure = core::launch_failure_of_check(*aRow.FirstFailure, aObserved);
			if (!failure) {
				return;
			}
			for (const auto remedy : offered_launch_remedies(aFrom, *failure)) {
				if (auto edited = core::entry_with_launch_remedy(aFrom, remedy); edited && core::launch_remedy_edits(remedy)) {
					queue.push_back({ .Remedy = remedy, .Entry = std::move(*edited) });
				}
			}
		};
		const auto first = core::entry_launch_profile(aEntry);
		if (!first || !aRun) {
			return { };
		}
		offer(aEntry, core::decide_launch_test(aFirst, *first), aFirst);
		auto rows = std::vector<launch_find_row>{ };
		for (auto next = std::size_t{ 0U }; next < queue.size() && rows.size() + 1U < core::launch_find_most_requests; ++next) {
			// NOLINTNEXTLINE(performance-unnecessary-copy-initialization): `offer` may grow the queue, which would leave a reference dangling.
			const auto tried    = queue[next];
			const auto observed = aRun(tried.Entry);
			if (!observed) {
				break;
			}
			auto row = launch_find_row{ .Remedy = tried.Remedy, .Entry = tried.Entry, .Row = core::decide_launch_test(*observed, *core::entry_launch_profile(tried.Entry)) };
			rows.push_back(row);
			if (row.Row.passed()) {
				break;
			}
			// Past the first failure and stopped at a later check: its edits
			// on top of this row's.
			if (row.Row.FirstFailure > core::decide_launch_test(aFirst, *first).FirstFailure) {
				offer(tried.Entry, row.Row, *observed);
			}
		}
		return rows;
	}
} // namespace bpr::application
