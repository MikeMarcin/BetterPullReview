/// \file
/// \brief RFC-BPR-0131 ([[BPR-2422]]). Antigravity CLI in the core
/// vocabulary: its protocol, program, setup agent and built-in profile, the
/// identities that stay as they were, what an Antigravity entry may hold, and
/// the deferred settings that never apply to it. [[BPR-2427]]: the review
/// scope a recorded qualification admits, its binding to a conversation, and
/// the refusal every agent permission request gets.

#include "bpr/core/agent_entry.hpp"
#include "bpr/core/agent_grant.hpp"
#include "bpr/core/agent_profile.hpp"
#include "bpr/core/agent_session_options.hpp"
#include "bpr/core/agent_setup.hpp"
#include "bpr/core/agent_steering.hpp"
#include "bpr/core/agent_wrapper.hpp"
#include "bpr/core/antigravity_review_scope.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	void test_names_and_values()
	{
		expect(static_cast<int>(core::agent_protocol::antigravity_acp) == 4 && core::agent_protocol_count == 5U && core::stable_name(core::agent_protocol::antigravity_acp) == "antigravity_acp",
			   "the protocol is appended as 4 under its stable name");
		expect(static_cast<int>(core::agent_program::antigravity) == 2, "the program is appended as 2");
		expect(static_cast<int>(core::setup_agent::antigravity_cli) == 3 && static_cast<int>(core::setup_agent::plain_text_harness) == 2 && core::setup_agent_count == 4U,
			   "the setup agent is appended as 3, the plain-text harness keeps 2");
		expect(core::stable_name(core::setup_agent::antigravity_cli) == "antigravity_cli" && core::plain_name(core::setup_agent::antigravity_cli) == "Antigravity CLI",
			   "its stable and plain names");
		expect(core::setup_agent_of(core::agent_protocol::antigravity_acp) == core::setup_agent::antigravity_cli, "the protocol belongs to the setup agent");
		expect(core::setup_profile(core::setup_agent::antigravity_cli, core::codex_protocol_choice::jsonl) == core::antigravity_acp_profile_id && core::antigravity_acp_profile_id.value() == 5U,
			   "the setup agent launches built-in profile 5");
		expect(static_cast<int>(core::agent_setup_failure::unsupported_version) == 13 && core::stable_name(core::agent_setup_failure::unsupported_version) == "unsupported_version",
			   "the unsupported version failure is appended");

		// What was there keeps its meaning.
		expect(core::codex_app_server_profile_id.value() == 1U && core::codex_jsonl_profile_id.value() == 2U && core::claude_stream_json_profile_id.value() == 3U
				   && core::external_terminal_profile_id.value() == 4U,
			   "the earlier built-in profiles keep their IDs");
		expect(core::entry_profile_id(core::agent_protocol::claude_stream_json, 7U).value() == 1207U && core::entry_profile_id(core::agent_protocol::external_terminal, 1U).value() == 1301U,
			   "earlier entries keep their profile slots");
		const auto slot = core::entry_profile_id(core::agent_protocol::antigravity_acp, 64U);
		expect(slot.value() == 1464U && core::is_agent_entry_profile(slot) && !core::is_agent_entry_profile(core::agent_profile_id{ 1465U }), "an Antigravity entry has a slot of its own");
	}

	void test_built_in_profile()
	{
		const auto profiles = core::built_in_agent_profiles();
		const auto found    = std::ranges::find(profiles, core::antigravity_acp_profile_id, &core::agent_profile::Id);
		expect(found != profiles.end() && core::valid(*found), "the built-in profile is valid");
		expect(found->Executable == "agy" && found->Protocol == core::agent_protocol::antigravity_acp && found->Workspace == core::agent_workspace_policy::disposable_review_workspace,
			   "it runs agy in a disposable review workspace");
		expect(core::harness_name(*found) == "Antigravity", "a person calls the harness Antigravity");
		expect(std::ranges::all_of(found->AllowedEnvironment, core::permitted_agent_environment_name), "its environment names are each permitted");
		// [[BPR-2432]]. The Windows language server needs the location of
		// the operating system for local name resolution.
		expect(core::windows_only_agent_environment_name("SYSTEMROOT") && !core::windows_only_agent_environment_name("HOME"), "the Windows-only name follows environment case folding");
		expect(std::ranges::contains(found->AllowedEnvironment, "SystemRoot"), "Antigravity admits SystemRoot for Windows localhost resolution");
		for (const auto& profile : profiles) {
			expect(!std::ranges::contains(profile.AllowedEnvironment, "SystemRoot") || profile.Id == found->Id, "other profiles retain their own environment");
		}
		for (const auto kind : { core::built_in_agent_host_kind::github_com, core::built_in_agent_host_kind::explicit_ghes }) {
			const auto policy = core::built_in_agent_policy(core::git_host_id{ 1U }, kind);
			expect(std::ranges::contains(policy.Allowed, core::antigravity_acp_profile_id) && std::ranges::contains(policy.Allowed, core::entry_profile_id(core::agent_protocol::antigravity_acp, 1U)),
				   "an explicit host policy allows it and its entries as it does the other built-in profiles");
		}
		auto narrowed    = core::built_in_agent_policy(core::git_host_id{ 1U }, core::built_in_agent_host_kind::explicit_ghes);
		narrowed.Allowed = { core::claude_stream_json_profile_id };
		expect(!core::decide_agent_invocation(*found, narrowed).Permitted, "a host policy that leaves it out refuses it");
	}

	void test_program_and_efforts()
	{
		const auto posix = core::agent_search_candidates(core::agent_program::antigravity, "/usr/bin", std::vector<std::string>{ "/Users/a/.local/bin" }, core::agent_wrapper_platform::posix);
		expect(posix.size() == 2U && posix[0].Path == "/usr/bin/agy" && posix[1].Path == "/Users/a/.local/bin/agy", "agy is searched for on PATH, then the usual folders");
		const auto windows = core::agent_search_candidates(core::agent_program::antigravity, "C:\\Tools", { }, core::agent_wrapper_platform::windows);
		expect(windows.size() == 1U && windows[0].Path == "C:\\Tools\\agy.exe", "agy.exe on Windows");
		const auto codex = core::agent_search_candidates(core::agent_program::codex, "/usr/bin", { }, core::agent_wrapper_platform::posix);
		expect(codex.size() == 1U && codex[0].Path == "/usr/bin/codex", "Codex still searches for codex");

		// An ACP option value is an opaque token, kept as reported.
		for (const auto* const token : { "high", "THINKING_HIGH", "level-2", "gemini.thinking:medium", "a" }) {
			expect(core::valid_agent_effort(core::agent_program::antigravity, token), "an ACP thinking-level token is an Antigravity effort");
		}
		const auto longest = std::string(core::maximum_acp_option_token_bytes, 'x');
		expect(core::valid_agent_effort(core::agent_program::antigravity, longest) && !core::valid_agent_effort(core::agent_program::antigravity, longest + "x"), "bounded at 64 bytes");
		for (const auto* const token : { "", "-high", "high level", "high\n", "high/low", "_x" }) {
			expect(!core::valid_agent_effort(core::agent_program::antigravity, token), "a token is a letter or digit, then letters, digits, dots, dashes, underscores or colons");
		}
		expect(!core::valid_agent_effort(core::agent_program::claude, "THINKING_HIGH") && !core::valid_agent_effort(core::agent_program::codex, longest),
			   "Claude's and Codex's efforts keep their one-word form");
		expect(core::known_agent_efforts(core::agent_program::antigravity).empty() && !core::known_agent_efforts(core::agent_program::claude).empty(),
			   "Antigravity's levels are known only from its session");
	}

	[[nodiscard]] auto antigravity_entry() -> core::agent_entry
	{
		auto entry = core::preset_agent_entry(core::setup_agent::antigravity_cli, core::codex_protocol_choice::app_server, { });
		entry.Id   = 1U;
		return entry;
	}

	void test_entries()
	{
		auto entry = antigravity_entry();
		expect(entry.Protocol == core::agent_protocol::antigravity_acp && entry.Preset == core::setup_agent::antigravity_cli && entry.Name == "Antigravity CLI" && entry.Program.empty(),
			   "Antigravity CLI added as itself looks for its own program");
		expect(!core::inspect_agent_entry(entry), "and is a valid entry");
		entry.Model  = "gemini-3-pro-preview";
		entry.Effort = "THINKING_HIGH";
		expect(!core::inspect_agent_entry(entry), "a model and an ACP thinking level are kept");
		entry.Effort = "high level";
		expect(core::inspect_agent_entry(entry) == core::agent_entry_refusal::invalid_effort, "an effort that is not a token is refused");
		entry          = antigravity_entry();
		entry.Protocol = core::agent_protocol::claude_stream_json;
		expect(core::inspect_agent_entry(entry).has_value(), "Antigravity CLI added as itself speaks only its ACP");
		entry                       = antigravity_entry();
		entry.RelyOnLauncherSandbox = true;
		expect(core::inspect_agent_entry(entry) == core::agent_entry_refusal::launcher_sandbox_not_custom_codex, "it cannot rely on a launcher's sandbox");
		auto custom = core::agent_entry{ .Id = 2U, .Name = "Work Antigravity", .Protocol = core::agent_protocol::antigravity_acp, .Program = "/opt/work/bin/agy-wrapper" };
		expect(!core::inspect_agent_entry(custom), "a custom program may speak the protocol");
		custom.RelyOnLauncherSandbox = true;
		expect(core::inspect_agent_entry(custom) == core::agent_entry_refusal::launcher_sandbox_not_custom_codex, "nor may a custom one rely on a launcher's sandbox");
		const auto profile = core::entry_profile(antigravity_entry());
		expect(profile.Protocol == core::agent_protocol::antigravity_acp && profile.Executable == "agy" && profile.DisplayName == "Antigravity CLI", "its slot is the built-in profile's under its name");
	}

	void test_deferred_settings_never_apply()
	{
		const auto capabilities = core::protocol_capabilities(core::agent_protocol::antigravity_acp);
		expect(capabilities.Settings == core::agent_program::antigravity && core::entry_settings_program(core::agent_protocol::antigravity_acp) == core::agent_program::antigravity,
			   "the model and effort pickers are enabled");
		expect(!capabilities.Grants && !capabilities.PersonalMcp && !capabilities.SystemPrompt, "no grant, personal MCP or system prompt is enabled with them");
		for (const auto protocol : { core::agent_protocol::claude_stream_json, core::agent_protocol::codex_app_server, core::agent_protocol::codex_jsonl_exec }) {
			const auto other = core::protocol_capabilities(protocol);
			expect(other.Settings && other.Grants == other.Settings && other.PersonalMcp && other.SystemPrompt, "Claude and Codex keep every setting");
		}
		expect(core::protocol_capabilities(core::agent_protocol::external_terminal) == core::agent_protocol_capabilities{ }, "the plain-text harness takes none");

		// `ScratchStarts` defaults to on and an entry may carry Build and run
		// tests from an import: neither applies.
		auto entry           = antigravity_entry();
		entry.BuildsAndTests = true;
		entry.McpServers     = core::agent_mcp_servers::own;
		expect(entry.ScratchStarts && !core::inspect_agent_entry(entry), "the stored settings are kept as they are");
		const auto grant = core::resolve_agent_grant({ .Program = capabilities.Grants, .ScratchStarts = entry.ScratchStarts, .ScratchChoice = true, .Builds = entry.BuildsAndTests, .BuildAnswer = true });
		expect(!grant.Applies && !core::scratch_granted(grant) && !core::builds_granted(grant) && core::grant_level(grant) == core::agent_grant_level::reads_only,
			   "grant resolution keeps Applies false, so no scratch or build is granted");
		expect(core::agent_scratch_tooltip(grant, capabilities.Grants, 512U) == "This agent takes no allowance from BetterPullReview.", "and says so");
		expect(core::agent_steer_support_of(core::agent_protocol::antigravity_acp, true, "1.5.20") == core::agent_steer_support::protocol, "steering is unavailable; a follow-up queues");
	}

	[[nodiscard]] auto fixture_options(const std::string& aModel, const std::string& aLevel) -> std::vector<core::agent_session_option>
	{
		auto model   = core::agent_session_option{ .Id = "model", .Kind = core::agent_session_option_kind::model, .Current = aModel };
		model.Values = { { .Value = "gemini-pro", .Name = "Gemini Pro" }, { .Value = "gemini-flash", .Name = "Gemini Flash" } };
		auto level   = core::agent_session_option{ .Id = "thought_level", .Kind = core::agent_session_option_kind::thinking_level, .Current = aLevel };
		// Assigned per branch: GCC 15 reports a dangling pointer for a
		// conditional between two vector temporaries.
		if (aModel == "gemini-flash") {
			level.Values = { { .Value = "minimal", .Name = "minimal" }, { .Value = "low", .Name = "low" } };
		} else {
			level.Values = { { .Value = "low", .Name = "low" }, { .Value = "high", .Name = "high" } };
		}
		auto mode = core::agent_session_option{ .Id = "mode", .Current = "review" };
		return { model, level, mode };
	}

	/// [[BPR-2425]], RFC-BPR-0131 AC06. The model goes first; the effort is
	/// checked against what the model change answered with; a choice the
	/// session does not offer is refused by name; nothing asked keeps the
	/// agent's default; a value set that did not take is never set again.
	void test_session_options()
	{
		const auto none = std::vector<std::string>{ };
		expect(core::valid_agent_session_options(fixture_options("gemini-pro", "high")), "the reported options are within their bounds");
		auto twice = fixture_options("gemini-pro", "high");
		twice.push_back(twice.front());
		expect(!core::valid_agent_session_options(twice), "an option reported twice is refused");
		auto longValue = fixture_options("gemini-pro", "high");
		longValue[0].Values.push_back({ .Value = std::string(core::maximum_agent_session_option_bytes + 1U, 'm'), .Name = "long" });
		expect(!core::valid_agent_session_options(longValue), "an option value past its bound is refused");

		expect(core::plan_agent_session_options(fixture_options("gemini-pro", "high"), { }, none).Kind == core::agent_session_option_step_kind::ready, "nothing asked: the agent's default, no step");
		const auto model = core::plan_agent_session_options(fixture_options("gemini-pro", "high"), { .Model = "gemini-flash", .Effort = "low" }, none);
		expect(model.Kind == core::agent_session_option_step_kind::set && model.Option == "model" && model.Value == "gemini-flash", "the model is set first, before the effort");
		const auto set   = std::vector<std::string>{ "model" };
		const auto level = core::plan_agent_session_options(fixture_options("gemini-flash", "minimal"), { .Model = "gemini-flash", .Effort = "low" }, set);
		expect(level.Kind == core::agent_session_option_step_kind::set && level.Option == "thought_level" && level.Value == "low", "then the effort, against the options the model change answered with");
		const auto stale = core::plan_agent_session_options(fixture_options("gemini-flash", "minimal"), { .Model = "gemini-flash", .Effort = "high" }, set);
		expect(stale.Kind == core::agent_session_option_step_kind::refused && stale.Refusal.starts_with("\xE2\x80\x9C"
																										"high"
																										"\xE2\x80\x9D is not a thinking level"),
			   "an effort the model change made unavailable is refused by name: " + stale.Refusal);
		const auto unknown = core::plan_agent_session_options(fixture_options("gemini-pro", "high"), { .Model = "gemini-ultra" }, none);
		expect(unknown.Kind == core::agent_session_option_step_kind::refused && unknown.Refusal.starts_with("\xE2\x80\x9C"
																											"gemini-ultra"
																											"\xE2\x80\x9D is not a model"),
			   "a model the session does not offer is refused by name");
		const auto absent = core::plan_agent_session_options({ }, { .Effort = "high" }, none);
		expect(absent.Kind == core::agent_session_option_step_kind::refused && absent.Refusal.find("offers no thinking level") != std::string::npos, "a choice with no option to carry it is refused");
		const auto ignored = core::plan_agent_session_options(fixture_options("gemini-pro", "low"), { .Effort = "high" }, std::vector<std::string>{ "thought_level" });
		expect(ignored.Kind == core::agent_session_option_step_kind::refused && ignored.Refusal.find("did not take") != std::string::npos, "a value set that did not take is refused, never set again");
		expect(core::current_agent_session_option(fixture_options("gemini-pro", "high"), core::agent_session_option_kind::model) == "gemini-pro"
				   && !core::current_agent_session_option({ }, core::agent_session_option_kind::model),
			   "the current value, when reported");
	}

	/// [[BPR-2426]], AC01 and AC09. Where `agy` is looked for after `PATH`.
	void test_usual_folders()
	{
		using platform = core::agent_wrapper_platform;
		expect(core::usual_antigravity_folders("/Users/a", "", platform::posix) == std::vector<std::string>{ "/Users/a/.local/bin" }, "macOS and Linux: the installer's ~/.local/bin");
		expect(core::usual_antigravity_folders("/Users/a/", R"(C:\Users\a\AppData\Local)", platform::posix) == std::vector<std::string>{ "/Users/a/.local/bin" },
			   "POSIX ignores LOCALAPPDATA and joins a home ending in / once");
		expect(core::usual_antigravity_folders("relative", "", platform::posix).empty() && core::usual_antigravity_folders("~", "", platform::posix).empty(), "no folder under a home that is not absolute");
		expect(core::usual_antigravity_folders(R"(C:\Users\a)", R"(D:\Local)", platform::windows) == std::vector<std::string>{ R"(D:\Local\agy\bin)" },
			   "Windows: %LOCALAPPDATA%\\agy\\bin, as the official install.ps1 puts it");
		for (const auto* const unset : { "", "Local", "~\\Local" }) {
			expect(core::usual_antigravity_folders(R"(C:\Users\a)", unset, platform::windows) == std::vector<std::string>{ R"(C:\Users\a\AppData\Local\agy\bin)" },
				   "an unset or relative LOCALAPPDATA falls back to %USERPROFILE%\\AppData\\Local");
		}
		expect(core::usual_antigravity_folders("", "", platform::windows).empty(), "neither absolute: no folder");
		// With a minimal PATH (the system folders only), the usual folder is
		// where agy.exe is found.
		const auto windows = core::agent_search_candidates(core::agent_program::antigravity, R"(C:\Windows\system32;C:\Windows)",
														   core::usual_antigravity_folders(R"(C:\Users\a)", R"(C:\Users\a\AppData\Local)", platform::windows), platform::windows);
		expect(windows.size() == 3U && windows[2].Path == R"(C:\Users\a\AppData\Local\agy\bin\agy.exe)" && windows[2].Origin == core::agent_found_in::usual_folder,
			   "agy.exe under LOCALAPPDATA comes after a minimal PATH");
		const auto posix = core::agent_search_candidates(core::agent_program::antigravity, "/usr/bin:/bin", core::usual_antigravity_folders("/Users/a", "", platform::posix), platform::posix);
		expect(posix.size() == 3U && posix[2].Path == "/Users/a/.local/bin/agy", "~/.local/bin/agy comes after launchd's PATH");
	}

	/// [[BPR-2426]]. Antigravity CLI is offered after Claude Code and Codex.
	void test_setup_order()
	{
		const auto profiles = core::built_in_agent_profiles();
		const auto policy   = core::built_in_agent_policy(core::git_host_id{ 1U }, core::built_in_agent_host_kind::github_com);
		const auto found    = std::vector<core::agent_detection>{
			{ .Agent = core::setup_agent::antigravity_cli, .Path = "/Users/a/.local/bin/agy", .How = core::agent_found_how::usual_folder },
			{ .Agent = core::setup_agent::plain_text_harness, .Path = "/opt/h", .How = core::agent_found_how::saved_program },
			{ .Agent = core::setup_agent::codex, .Path = "/usr/local/bin/codex" },
			{ .Agent = core::setup_agent::claude_code, .Path = "/usr/local/bin/claude" },
		};
		const auto rows = core::agent_setup_rows(found, profiles, policy, core::codex_protocol_choice::app_server);
		expect(rows.size() == 4U && rows[0].Agent == core::setup_agent::claude_code && rows[1].Agent == core::setup_agent::codex && rows[2].Agent == core::setup_agent::antigravity_cli
				   && rows[3].Agent == core::setup_agent::plain_text_harness,
			   "rows: Claude Code, Codex, Antigravity CLI, then the harness");
		expect(rows[2].Profile == core::antigravity_acp_profile_id && rows[2].Verdict.Permitted, "its row runs profile 5, allowed on an explicit host");
		expect(!core::choose_setup_agent(rows, std::nullopt), "several found: the reviewer picks");
		const auto alone = core::agent_setup_rows(std::span{ found }.first(1U), profiles, policy, core::codex_protocol_choice::app_server);
		expect(core::choose_setup_agent(alone, std::nullopt) == core::setup_agent::antigravity_cli, "found alone, it is chosen");
		expect(core::searched_setup_agents(profiles, policy, core::codex_protocol_choice::app_server)
				   == std::vector{ core::setup_agent::claude_code, core::setup_agent::codex, core::setup_agent::antigravity_cli },
			   "the none-found state names all three, in order");
		auto narrowed    = policy;
		narrowed.Allowed = { core::claude_stream_json_profile_id };
		expect(core::searched_setup_agents(profiles, narrowed, core::codex_protocol_choice::app_server) == std::vector{ core::setup_agent::claude_code }, "a host that forbids it does not name it");

		const auto choices = core::agent_setup_choices({ .Located = found, .Profiles = profiles, .Policy = policy });
		auto       names   = std::vector<std::string>{ };
		for (const auto& choice : choices) {
			names.push_back(choice.Name);
		}
		expect(names == std::vector<std::string>{ "Claude Code", "Codex", "Antigravity CLI" }, "the Agent step's found cards, in order");
		expect(choices[2].Path == "/Users/a/.local/bin/agy" && choices[2].How == core::agent_found_how::usual_folder && choices[2].Verdict.Permitted, "its card says where it was found");
		auto entries       = std::vector{ core::preset_agent_entry(core::setup_agent::antigravity_cli, core::codex_protocol_choice::app_server, { }) };
		entries.front().Id = 1U;
		const auto added   = core::agent_setup_choices({ .Entries = entries, .Located = found, .Profiles = profiles, .Policy = policy });
		expect(added.size() == 3U && added[0].Entry == 1U && added[0].Agent == core::setup_agent::antigravity_cli && added[0].Path == "/Users/a/.local/bin/agy",
			   "once added it is an entry, shown where it was found, and not offered again");
	}

	/// [[BPR-2426]]. The version its check reads, and whether it speaks ACP.
	void test_version()
	{
		expect(core::antigravity_version_of("1.5.20\n") == "1.5.20" && core::antigravity_version_of("agy v1.5.20 (darwin arm64)") == "1.5.20"
				   && core::antigravity_version_of("Antigravity CLI 1.5.20-fixture") == "1.5.20-fixture",
			   "the first dotted number, without its v");
		expect(!core::antigravity_version_of("") && !core::antigravity_version_of("agy version unknown") && !core::antigravity_version_of("15 v. 2") && !core::antigravity_version_of("1."),
			   "no dotted number: no version");
		expect(!core::antigravity_version_of("1." + std::string(80U, '1')), "an over-long word is not a version");
		for (const auto* const supported : { "1.5.0", "1.5.20", "1.5.20-fixture", "1.10", "2.0.0", "1.6" }) {
			expect(core::antigravity_version_supported(supported), std::string{ "supported: " } + supported);
		}
		for (const auto* const unsupported : { "1.4.99", "1.4", "0.9.9", "1.4.9-fixture", "", "v1.5.0", "abc" }) {
			expect(!core::antigravity_version_supported(unsupported), std::string{ "not supported: " } + unsupported);
		}
	}

	[[nodiscard]] auto record(const core::agent_host_platform aPlatform, const core::agent_review_scope aScope, std::vector<std::string> aVersions = { "1.5.20" }, std::vector<std::string> aArguments = { })
		-> core::antigravity_qualification
	{
		return { .Platform = aPlatform, .Scope = aScope, .Versions = std::move(aVersions), .LaunchArguments = std::move(aArguments) };
	}

	void test_review_scope()
	{
		using core::agent_review_scope;
		using refusal          = core::antigravity_scope_refusal;
		constexpr auto mac     = core::agent_host_platform::macos_arm64;
		const auto     nothing = std::vector<core::antigravity_qualification>{ };
		// BPR-2429, BPR-2431 (2026-11-30): macOS arm64 and Linux x86_64
		// qualify Review context only on 1.5.20 in BetterPullReview's own
		// settings folder with `--agent=bpr-review` (which drops `search_web`
		// and other disallowed tools). Every other platform stays unqualified.
		const auto shipped = core::shipped_antigravity_qualifications();
		expect(shipped.size() == 2U, "two shipped qualifications: macOS arm64 and Linux x86_64");
		for (const auto qualifiedPlatform : { mac, core::agent_host_platform::linux_x86_64 }) {
			const auto decided = core::decide_antigravity_scope({ .Platform = qualifiedPlatform, .Qualified = shipped });
			expect(decided.Refusal == refusal::none && decided.Record && decided.Record->Scope == agent_review_scope::review_context && decided.Record->OwnSettingsFolder
					   && core::admit_antigravity_runtime(*decided.Record, "1.5.20") && !core::admit_antigravity_runtime(*decided.Record, "1.5.21")
					   && decided.Record->LaunchArguments == std::vector<std::string>{ "--include-default-customizations=false", "--sandbox", "--agent=bpr-review" },
				   std::string{ "Review context only on 1.5.20 with bpr-review is qualified on " } + std::string{ core::stable_name(qualifiedPlatform) });
		}
		for (const auto other : { core::agent_host_platform::macos_x86_64, core::agent_host_platform::linux_arm64, core::agent_host_platform::windows_x86_64,
								  core::agent_host_platform::windows_arm64, core::agent_host_platform::other }) {
			expect(core::decide_antigravity_scope({ .Platform = other, .Qualified = shipped }).Refusal == refusal::not_qualified,
				   std::string{ "nothing is qualified, so nothing is sent, on " } + std::string{ core::stable_name(other) });
		}
		expect(core::stable_name(agent_review_scope::checkout) == "checkout" && core::stable_name(agent_review_scope::review_context) == "review_context"
				   && core::agent_review_scope_of(1U) == agent_review_scope::review_context && !core::agent_review_scope_of(2U),
			   "the scopes' names and stored ordinals");

		const auto both      = std::vector{ record(mac, agent_review_scope::review_context), record(mac, agent_review_scope::checkout) };
		const auto context   = std::vector{ record(mac, agent_review_scope::review_context) };
		const auto elsewhere = std::vector{ record(core::agent_host_platform::linux_x86_64, agent_review_scope::checkout) };
		expect(core::decide_antigravity_scope({ .Platform = mac, .Qualified = both }).Record->Scope == agent_review_scope::checkout, "the checkout is preferred where it is qualified");
		expect(core::decide_antigravity_scope({ .Platform = mac, .Qualified = context }).Record->Scope == agent_review_scope::review_context,
			   "with no qualified checkout, Review context only when it is qualified on its own");
		expect(core::decide_antigravity_scope({ .Platform = mac, .Qualified = elsewhere }).Refusal == refusal::not_qualified, "another platform's record qualifies nothing here");
		expect(core::decide_antigravity_scope({ .Platform = core::agent_host_platform::other, .Qualified = both }).Refusal == refusal::not_qualified, "an unknown platform is never qualified");

		// A conversation keeps its scope or is refused; it never moves.
		auto bound = core::decide_antigravity_scope({ .Platform = mac, .Qualified = context, .Bound = agent_review_scope::checkout });
		expect(bound.Refusal == refusal::bound_unavailable && !bound.Record && bound.Available == agent_review_scope::review_context,
			   "a checkout conversation whose checkout is no longer qualified is refused, naming what is");
		bound = core::decide_antigravity_scope({ .Platform = mac, .Qualified = nothing, .Bound = agent_review_scope::review_context });
		expect(bound.Refusal == refusal::bound_unavailable && !bound.Available, "with nothing qualified the bound conversation is refused");
		expect(core::decide_antigravity_scope({ .Platform = mac, .Qualified = both, .Bound = agent_review_scope::review_context }).Record->Scope == agent_review_scope::review_context,
			   "a bound Review context only conversation stays there even where the checkout is qualified");

		expect(core::decide_antigravity_scope({ .Platform = mac, .Qualified = both, .OwnMcpConfiguration = true }).Refusal == refusal::own_mcp_configuration,
			   "an entry using the agent's own MCP configuration must choose Off first");
		expect(core::decide_antigravity_scope({ .Platform = mac, .Qualified = both, .OwnMcpConfiguration = true, .DeferredCapability = true }).Refusal == refusal::deferred_capability,
			   "a deferred run mode or grant is refused before anything else");

		// A record is bounded, and its arguments are option tokens, never paths.
		expect(!core::valid_antigravity_qualification(record(mac, agent_review_scope::checkout, { })), "a record names a version");
		expect(!core::valid_antigravity_qualification(record(mac, agent_review_scope::checkout, { "1.5.20" }, { "--gemini-dir=/tmp/x" })), "an argument is never a path");
		expect(!core::valid_antigravity_qualification(record(mac, agent_review_scope::checkout, { "1.5.20" }, { "acp" })), "an argument is an option");
		expect(!core::valid_antigravity_qualification(record(mac, agent_review_scope::checkout, { "1.5 .20" })), "a version is one printable token");
		expect(core::valid_antigravity_qualification(record(mac, agent_review_scope::checkout, { "1.5.20" }, { "--include-default-customizations=false" })), "a bounded record");
		const auto invalid = std::vector{ record(mac, agent_review_scope::checkout, { }), record(mac, agent_review_scope::review_context) };
		expect(core::decide_antigravity_scope({ .Platform = mac, .Qualified = invalid }).Record->Scope == agent_review_scope::review_context, "an invalid record qualifies nothing");

		// The runtime that answered is the one recorded, exactly.
		expect(core::admit_antigravity_runtime(both.front(), "1.5.20") && !core::admit_antigravity_runtime(both.front(), "1.5.21") && !core::admit_antigravity_runtime(both.front(), "1.5.20-fixture"),
			   "only a recorded version is admitted");
		expect(core::antigravity_check_qualification(both, mac)->Scope == core::agent_review_scope::review_context && !core::antigravity_check_qualification(elsewhere, mac)
				   && core::antigravity_check_qualification(elsewhere, core::agent_host_platform::linux_x86_64)->Scope == core::agent_review_scope::checkout,
			   "a Check starts under Review context only's record where there is one, else the checkout's, else none");
	}

	void test_settings_folder()
	{
		using core::agent_review_scope;
		constexpr auto mac       = core::agent_host_platform::macos_arm64;
		auto           folder    = record(mac, agent_review_scope::review_context, { "1.5.20" }, { "--sandbox" });
		folder.OwnSettingsFolder = true;
		const auto here          = std::string_view{ "/Users/someone/Library/Application Support/BetterPullReview/BetterPullReview/antigravity-v1" };
		expect(core::antigravity_launch_arguments(folder, here) == std::vector<std::string>{ "--gemini-dir=" + std::string{ here }, "--sandbox" },
			   "the host's folder is named first, then the record's own restrictions");
		for (const auto bad : { std::string_view{ }, std::string_view{ ".bpr-gemini" }, std::string_view{ "relative/folder" }, std::string_view{ "/a/../b" },
								std::string_view{ "/a/./b" }, std::string_view{ "/a\nb" } }) {
			expect(!core::antigravity_launch_arguments(folder, bad), std::string{ "a record naming a folder starts nothing without an absolute one: " } + std::string{ bad });
		}
		expect(core::valid_antigravity_settings_folder("C:\\Users\\x\\AppData\\Local\\BetterPullReview\\antigravity-v1") && core::valid_antigravity_settings_folder("\\\\server\\share\\x")
				   && !core::valid_antigravity_settings_folder("C:relative") && !core::valid_antigravity_settings_folder(std::string(core::maximum_antigravity_settings_folder_bytes + 1U, '/')),
			   "Windows drive and UNC folders are absolute; a drive-relative or over-long one is not");
		expect(core::antigravity_launch_arguments(record(mac, agent_review_scope::review_context, { "1.5.20" }, { "--sandbox" }), "relative") == std::vector<std::string>{ "--sandbox" },
			   "a record that names no folder ignores the one given");
		for (const auto named : { "--gemini-dir=x", "--gemini_dir=x", "--app-data-dir=x", "--app_data_dir=x", "--cli_dir_name=x", "--gemini-dir" }) {
			expect(!core::valid_antigravity_qualification(record(mac, agent_review_scope::review_context, { "1.5.20" }, { named })),
				   std::string{ "only the host names a folder, never a record: " } + named);
		}
		const auto document = core::antigravity_settings_document();
		expect(document.contains("\"toolPermission\": \"strict\"") && document.contains("\"allowNonWorkspaceAccess\": false") && document.contains("\"agentMode\": \"\"")
				   && document.contains("\"includeDefaultCustomizations\": false") && document.contains("\"command(*)\"") && document.contains("\"write_file(*)\"")
				   && document.contains("\"read_file(*)\"") && document.contains("\"read_url(*)\"") && document.contains("\"mcp(*)\"") && document.contains("\"unsandboxed(*)\"")
				   && document.contains("\"execute_url(*)\"") && document.contains("\"download_url(*)\""),
			   "the settings BetterPullReview writes: every tool asks, nothing outside the workspace, Default mode, no default customizations");
		expect(core::antigravity_settings_file == "antigravity-cli/settings.json" && core::antigravity_settings_folder_name == "antigravity-v1", "where the settings go");
		const auto agent = core::antigravity_review_agent_document();
		expect(core::antigravity_review_agent_name == "bpr-review" && core::antigravity_review_agent_file == "config/agents/bpr-review/agent.md",
			   "where BetterPullReview's review agent goes");
		expect(agent.contains("name: bpr-review") && agent.contains("inheritCustomizations: false") && agent.contains("  - read_file\n") && !agent.contains("search_web")
				   && !agent.contains("read_url_content") && !agent.contains("run_command") && !agent.contains("write_file"),
			   "the review agent drops web search, URL fetch, shell and write tools and inherits no customizations");

		expect(core::antigravity_sign_in_command("/Users/someone/.local/bin/agy", here, mac) == "/Users/someone/.local/bin/agy acp --login",
			   "on macOS the sign-in is the shared Keychain entry: the plain login");
		expect(core::antigravity_sign_in_command("/home/someone/.local/bin/agy", "/home/someone/.local/share/BetterPullReview/BetterPullReview/antigravity-v1", core::agent_host_platform::linux_x86_64)
				   == "/home/someone/.local/bin/agy acp --login --gemini-dir=/home/someone/.local/share/BetterPullReview/BetterPullReview/antigravity-v1",
			   "elsewhere the folder is named");
		expect(core::antigravity_sign_in_command("/opt/my agy/agy", "/data/it's here", core::agent_host_platform::linux_arm64) == "'/opt/my agy/agy' acp --login '--gemini-dir=/data/it'\\''s here'",
			   "a word that needs it is quoted for the shell");
		expect(core::antigravity_sign_in_command("C:\\Users\\x\\AppData\\Local\\agy\\bin\\agy.exe", "C:\\Users\\x\\My Data\\antigravity-v1", core::agent_host_platform::windows_x86_64)
				   == "C:\\Users\\x\\AppData\\Local\\agy\\bin\\agy.exe acp --login \"--gemini-dir=C:\\Users\\x\\My Data\\antigravity-v1\"",
			   "on Windows a word with a space is double-quoted");
		expect(core::antigravity_sign_in_command("", "", mac) == "agy acp --login", "with no program known, agy");
	}

	void test_permission_requests()
	{
		using verdict     = core::acp_request_verdict;
		using reason      = core::acp_request_reason;
		const auto inTurn = core::acp_request_facts{ .WellFormed = true, .SessionMatches = true, .TurnOpen = true, .RejectOffered = true };
		expect(core::decide_acp_request(inTurn) == core::acp_request_decision{ verdict::reject_once, reason::out_of_scope }, "an in-turn request is refused: nothing is granted");
		auto facts           = inTurn;
		facts.SessionMatches = false;
		expect(core::decide_acp_request(facts) == core::acp_request_decision{ verdict::reject_once, reason::stale }, "another session's request is stale");
		facts          = inTurn;
		facts.TurnOpen = false;
		expect(core::decide_acp_request(facts) == core::acp_request_decision{ verdict::reject_once, reason::stale }, "a request with no prompt open is stale");
		facts            = inTurn;
		facts.WellFormed = false;
		expect(core::decide_acp_request(facts) == core::acp_request_decision{ verdict::reject_once, reason::malformed }, "a malformed request is refused");
		facts               = inTurn;
		facts.RejectOffered = false;
		expect(core::decide_acp_request(facts) == core::acp_request_decision{ verdict::cancel_and_retire, reason::out_of_scope }, "no way to refuse: cancelled and the connection retired");
		facts.WellFormed = false;
		expect(core::decide_acp_request(facts).Verdict == verdict::cancel_and_retire, "malformed with no refusal offered retires the connection");
		facts            = inTurn;
		facts.Cancelling = true;
		expect(core::decide_acp_request(facts) == core::acp_request_decision{ verdict::cancelled, reason::stopping }, "while Stop cancels, a request is answered cancelled");
		facts.RejectOffered = false;
		expect(core::decide_acp_request(facts).Verdict == verdict::cancelled, "cancelled needs no offered option");
	}
	/// RFC-BPR-0131 amendment of 2026-11-29 ([[BPR-2429]]): Antigravity 1.5.20
	/// ends its turn on a refusal and reports end_turn with no answer.
	void test_turn_ending()
	{
		using ending = core::acp_turn_ending;
		expect(core::decide_acp_turn_end({ .Answered = true }) == ending::answered && core::acp_turn_ending_words(ending::answered).empty(), "an answer with no refusal is shown as answered");
		expect(core::decide_acp_turn_end({ }) == ending::answered, "an empty answer with no refusal is the agent's own, not a refusal's");
		expect(core::decide_acp_turn_end({ .Refused = true }) == ending::stopped_after_refusal
				   && core::acp_turn_ending_words(ending::stopped_after_refusal).starts_with("Stopped: Antigravity tried an action this review doesn't allow"),
			   "no answer after a refusal is a stop with its reason, never a silent empty answer");
		expect(core::decide_acp_turn_end({ .Answered = true, .Refused = true }) == ending::cut_short_after_refusal
				   && core::acp_turn_ending_words(ending::cut_short_after_refusal).find("may be incomplete") != std::string_view::npos,
			   "an answer cut short by a refusal is kept, with a note");
		expect(core::stable_name(ending::stopped_after_refusal) == "stopped_after_refusal", "the ending's stable name");
	}

	/// RFC-BPR-0132 ([[BPR-2437]], AC03). Antigravity offers Off and Search
	/// only, never own configuration; Search only needs its own qualification
	/// record naming `--agent=bpr-review-search`, and Off keeps existing
	/// records valid.
	void test_web_search_scope()
	{
		using core::agent_review_scope;
		using core::agent_web_search;
		using refusal      = core::antigravity_scope_refusal;
		constexpr auto mac = core::agent_host_platform::macos_arm64;

		expect(core::web_search_supported(core::agent_protocol::antigravity_acp, agent_web_search::off)
				   && core::web_search_supported(core::agent_protocol::antigravity_acp, agent_web_search::search_only)
				   && !core::web_search_supported(core::agent_protocol::antigravity_acp, agent_web_search::own),
			   "Antigravity offers Off and Search only, never own");
		expect(core::antigravity_review_search_agent_document().find("name: bpr-review-search") != std::string_view::npos
				   && core::antigravity_review_search_agent_document().find("  - read_file\n  - search_web\n") != std::string_view::npos
				   && core::antigravity_review_search_agent_document().find("inheritCustomizations: false") != std::string_view::npos,
			   "search agent file adds search_web only and keeps inheritCustomizations false");

		// Shipped Off records stay valid for Off and do not qualify Search only.
		const auto shipped    = core::shipped_antigravity_qualifications();
		const auto shippedOff = core::decide_antigravity_scope({ .Platform = mac, .Qualified = shipped, .WebSearch = agent_web_search::off });
		expect(shippedOff.Record.has_value() && shippedOff.Record->Scope == agent_review_scope::review_context && shippedOff.Record->WebSearch == agent_web_search::off,
			   "existing shipped Off records remain valid");
		const auto shippedSearch = core::decide_antigravity_scope({ .Platform = mac, .Qualified = shipped, .WebSearch = agent_web_search::search_only });
		expect(!shippedSearch.Record && shippedSearch.Refusal == refusal::not_qualified, "Search only refuses before sending when no search record exists");
		const auto shippedOwn = core::decide_antigravity_scope({ .Platform = mac, .Qualified = shipped, .WebSearch = agent_web_search::own });
		expect(!shippedOwn.Record && shippedOwn.Refusal == refusal::own_web_search, "own configuration is refused on Antigravity");

		// A search_only record must name `--agent=bpr-review-search`.
		auto badSearch      = record(mac, agent_review_scope::review_context, { "1.5.20" }, { "--include-default-customizations=false", "--sandbox", "--agent=bpr-review" });
		badSearch.WebSearch = agent_web_search::search_only;
		expect(!core::valid_antigravity_qualification(badSearch), "search_only record without --agent=bpr-review-search is invalid");
		auto ownRecord      = record(mac, agent_review_scope::review_context, { "1.5.20" }, { "--agent=bpr-review" });
		ownRecord.WebSearch = agent_web_search::own;
		expect(!core::valid_antigravity_qualification(ownRecord), "own record is never valid");

		auto goodSearch              = record(mac, agent_review_scope::review_context, { "1.5.20" }, { "--include-default-customizations=false", "--sandbox", "--agent=bpr-review-search" });
		goodSearch.OwnSettingsFolder = true;
		goodSearch.WebSearch         = agent_web_search::search_only;
		expect(core::valid_antigravity_qualification(goodSearch), "search_only record naming --agent=bpr-review-search is valid");
		const auto mixed  = std::vector<core::antigravity_qualification>{ shipped.front(), goodSearch };
		const auto picked = core::decide_antigravity_scope({ .Platform = mac, .Qualified = mixed, .WebSearch = agent_web_search::search_only });
		expect(picked.Record.has_value() && picked.Record->WebSearch == agent_web_search::search_only
				   && std::ranges::contains(picked.Record->LaunchArguments, std::string{ "--agent=bpr-review-search" }),
			   "Search only selects the search_only qualification record");
		const auto checkRecord = core::antigravity_check_qualification(mixed, mac);
		expect(checkRecord.has_value() && checkRecord->WebSearch == agent_web_search::off, "Check uses the Off record");
	}

	/// RFC-BPR-0134 AC18 ([[BPR-2488]]). The check at each start: the
	/// course's own start gates, from booleans and the reported mode.
	void test_start_check()
	{
		using refusal = core::antigravity_start_refusal;
		auto record   = core::shipped_antigravity_qualifications().front();
		expect(record.OwnSettingsFolder && std::ranges::contains(record.LaunchArguments, std::string{ "--agent=bpr-review" }), "the shipped record names its folder and agent");
		const auto good = core::antigravity_start_log_facts{ .Written = true, .AgentLoaded = true };
		expect(!core::admit_antigravity_start(record, good, std::optional<std::string_view>{ "default" }), "a start that used the folder, loaded the settings and the agent, in Default mode, is admitted");
		expect(!core::admit_antigravity_start(record, good, std::nullopt), "a session that reports no mode is not in auto");
		expect(core::admit_antigravity_start(record, { }, std::optional<std::string_view>{ "default" }) == refusal::folder_not_used, "no start log since the launch began: the folder was not used");
		auto fell           = good;
		fell.FolderFellBack = true;
		expect(core::admit_antigravity_start(record, fell, std::nullopt) == refusal::folder_not_used, "a log that says the folder fell back");
		auto unloaded              = good;
		unloaded.SettingsNotLoaded = true;
		expect(core::admit_antigravity_start(record, unloaded, std::nullopt) == refusal::settings_not_loaded, "settings that did not load");
		expect(core::admit_antigravity_start(record, { .Written = true }, std::nullopt) == refusal::agent_not_loaded, "no line says the agent loaded");
		auto agentFell          = good;
		agentFell.AgentFellBack = true;
		expect(core::admit_antigravity_start(record, agentFell, std::nullopt) == refusal::agent_not_loaded, "the default agent runs instead");
		expect(core::admit_antigravity_start(record, good, std::optional<std::string_view>{ "auto" }) == refusal::auto_mode, "auto mode approves on its own");
		auto both              = fell;
		both.SettingsNotLoaded = true;
		expect(core::admit_antigravity_start(record, both, std::optional<std::string_view>{ "auto" }) == refusal::folder_not_used, "the first gate that fails is named, in the course's order");
		auto noAgent            = record;
		noAgent.LaunchArguments = { "--sandbox" };
		expect(!core::admit_antigravity_start(noAgent, { .Written = true }, std::nullopt), "a record naming no agent asks no agent of the log");
		auto noFolder              = record;
		noFolder.OwnSettingsFolder = false;
		expect(!core::admit_antigravity_start(noFolder, { }, std::nullopt) && core::admit_antigravity_start(noFolder, { }, std::optional<std::string_view>{ "auto" }) == refusal::auto_mode,
			   "a record naming no folder of BetterPullReview's reads no log, and its mode is still checked");
		for (const auto each : { refusal::folder_not_used, refusal::settings_not_loaded, refusal::agent_not_loaded, refusal::auto_mode }) {
			expect(!core::stable_name(each).empty() && core::antigravity_start_refusal_words(each).ends_with("so nothing was sent."), "each refusal is named and says nothing was sent");
		}
		expect(core::antigravity_start_refusal_words(refusal::folder_not_used).starts_with("Antigravity did not use BetterPullReview's settings folder"), "in the RFC's words");
		const auto phrases = core::antigravity_start_log_phrases_of();
		expect(phrases.AgentNotFound.ends_with(phrases.FellBack), "an agent's fall back reads as one, and the reader tells it from the folder's");
	}
} // namespace

auto main() -> int
{
	test_names_and_values();
	test_built_in_profile();
	test_program_and_efforts();
	test_entries();
	test_deferred_settings_never_apply();
	test_session_options();
	test_usual_folders();
	test_setup_order();
	test_version();
	test_review_scope();
	test_settings_folder();
	test_permission_requests();
	test_turn_ending();
	test_web_search_scope();
	test_start_check();
	std::cout << "antigravity-agent-tests:pass\n";
	return EXIT_SUCCESS;
}
