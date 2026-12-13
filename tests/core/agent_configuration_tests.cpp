/// \file
/// \brief [[BPR-2016]], RFC-BPR-0107. The portable agent and prompt file:
/// what it carries, what it refuses, and what an import of it changes.

#include "bpr/core/agent_configuration.hpp"
#include "bpr/core/agent_entry.hpp"
#include "bpr/core/review_preparation.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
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

	[[nodiscard]] auto custom(const std::uint32_t aId, std::string aName) -> core::agent_entry
	{
		auto entry      = core::agent_entry{ };
		entry.Id        = aId;
		entry.Name      = std::move(aName);
		entry.Protocol  = core::agent_protocol::claude_stream_json;
		entry.Program   = "/Users/someone/bin/work-claude";
		entry.Arguments = { "--profile", "work" };
		entry.Model     = "opus";
		entry.Effort    = "high";
		entry.Identity  = "0123456789abcdef0123456789abcdef";
		return entry;
	}

	[[nodiscard]] auto prompts() -> std::vector<core::local_prompt>
	{
		auto hook               = core::local_prompt{ };
		hook.Purpose            = "tour.problem";
		hook.BuiltIn            = "Write the problem.";
		hook.BuiltInVersion     = "review-preparation-v1";
		hook.BuiltInDigest      = core::writing_digest(hook.BuiltIn);
		auto feedback           = hook;
		feedback.Purpose        = "enhance.writing";
		feedback.BuiltIn        = "Enhance it.";
		feedback.BuiltInVersion = "enhance-writing-v1";
		feedback.BuiltInDigest  = core::writing_digest(feedback.BuiltIn);
		feedback.Override       = "Enhance it, briefly. /team-style";
		feedback.WrittenAgainst = "enhance-writing-v1";
		auto skill              = core::local_prompt{ };
		skill.Purpose           = "review.skill";
		skill.Kind              = core::prompt_kind::review_skill;
		skill.BuiltIn           = "---\nname: bpr-pr-review\ndescription: Review.\nmetadata:\n  bpr-version: 5\n---\nReview.\n";
		skill.BuiltInVersion    = "bpr-pr-review-v5";
		return { hook, feedback, skill };
	}

	[[nodiscard]] auto exported(const std::vector<core::agent_entry>& aAgents, const std::vector<core::local_prompt>& aPrompts, const bool aBuiltIns) -> std::string
	{
		auto names = std::vector<std::string>{ };
		for (const auto& entry : aAgents) {
			names.push_back(entry.Name);
		}
		const auto ids           = core::portable_ids(names);
		auto       configuration = core::agent_configuration{ .Label = "Team", .ExportedBy = "BetterPullReview test" };
		for (std::size_t index = 0U; index < aAgents.size(); ++index) {
			configuration.Agents.push_back(core::portable_agent_of(aAgents[index], ids[index]));
		}
		for (const auto& prompt : aPrompts) {
			if (aBuiltIns || !prompt.Override.empty()) {
				configuration.Prompts.push_back(core::portable_prompt_of(prompt, aBuiltIns && prompt.Override.empty()));
			}
		}
		auto bytes = core::encode_agent_configuration(configuration);
		expect(bytes.has_value(), "a configuration encodes");
		return *bytes;
	}

	void test_round_trip_carries_only_portable_material()
	{
		auto entry           = custom(3U, "Work Claude");
		entry.ScratchStarts  = false;
		entry.BuildsAndTests = true;
		entry.CheckArguments = { "--version" };
		const auto local     = prompts();
		const auto bytes     = exported({ entry }, local, true);
		// AC02: no path, numeric ID or identity in the bytes.
		expect(bytes.find("/Users/someone") == std::string::npos, "the program's folder is not exported");
		expect(bytes.find("0123456789abcdef0123456789abcdef") == std::string::npos, "the identity is not exported");
		expect(bytes.find("\"id\": 3") == std::string::npos && bytes.find("\"id\": \"work-claude\"") != std::string::npos, "the portable ID is the name's, not the profile's");
		expect(bytes.find("\"program_name\": \"work-claude\"") != std::string::npos, "the program's file name is a binding hint");
		const auto decoded = core::decode_agent_configuration(bytes, local);
		expect(decoded.has_value() && decoded->Label == "Team", "the file reads back");
		expect(decoded->Agents.size() == 1U && !decoded->Agents[0].Problem, "the agent reads back whole");
		const auto& agent = decoded->Agents[0].Agent;
		expect(agent.Name == "Work Claude" && agent.Arguments == entry.Arguments && agent.CheckArguments == entry.CheckArguments && agent.Model == "opus" && agent.Effort == "high",
			   "its settings read back");
		// AC07: both RFC-BPR-0104 settings ride the definition.
		expect(!agent.ScratchStarts && agent.BuildsAndTests, "scratch and builds are carried as requested");
		expect(decoded->Prompts.size() == 3U, "every prompt was chosen, edited or shipped");
		const auto& hook = decoded->Prompts[0].Prompt;
		expect(hook.Origin == core::portable_prompt_origin::built_in && hook.Text == local[0].BuiltIn && hook.WrittenAgainst == "review-preparation-v1"
				   && hook.WrittenAgainstDigest == local[0].BuiltInDigest,
			   "a shipped default is marked built-in with its version and digest");
		const auto& edited = decoded->Prompts[1].Prompt;
		expect(edited.Origin == core::portable_prompt_origin::edited && edited.Text == local[1].Override && edited.WrittenAgainst == "enhance-writing-v1", "an edit carries the version it was written against");
		expect(decoded->Prompts[2].Prompt.Origin == core::portable_prompt_origin::built_in && !decoded->Prompts[2].Problem, "the review skill's default is exportable");
	}

	/// [[BPR-2139]], [[BPR-2140]], RFC-BPR-0107 AC08 (owner, 2026-11-12). An
	/// agent's MCP servers and instructions settings ride its definition.
	/// [[BPR-2198]]: there is one format, so an agent without them is malformed.
	/// [[BPR-2463]] (owner, 2026-12-01). An agent's Skills setting rides its
	/// definition only when it is the deprecated copy, so a file written
	/// before it, or by an agent left native, reads native.
	void test_the_skills_setting_rides_the_agent()
	{
		auto       entry  = custom(3U, "Work Claude");
		const auto local  = prompts();
		const auto native = exported({ entry }, local, false);
		expect(native.find("\"skills\"") == std::string::npos, "a native agent writes no skills setting");
		const auto nativeDecoded = core::decode_agent_configuration(native, local);
		expect(nativeDecoded && nativeDecoded->Agents.size() == 1U && nativeDecoded->Agents[0].Agent.Skills == core::skill_delivery::native, "and reads back native");
		entry.Skills     = core::skill_delivery::copy;
		const auto bytes = exported({ entry }, local, false);
		expect(bytes.find("\"skills\": \"copy\"") != std::string::npos, "the deprecated copy is written by name");
		const auto decoded = core::decode_agent_configuration(bytes, local);
		expect(decoded && decoded->Agents.size() == 1U && decoded->Agents[0].Agent.Skills == core::skill_delivery::copy, "and reads back");
		const auto imported = core::imported_entry(decoded->Agents[0].Agent, core::agent_import_choice{ .Program = "/usr/local/bin/work-claude" }, nullptr);
		expect(imported.Skills == core::skill_delivery::copy, "an import applies it as the file says");
		auto before   = imported;
		before.Skills = core::skill_delivery::native;
		expect(core::agent_differences(before, imported) == std::vector{ core::agent_field::skills } && core::stable_name(core::agent_field::skills) == "skills", "a replacement shows it among its differences");
		auto unknown = bytes;
		unknown.replace(unknown.find("\"skills\": \"copy\""), std::string_view{ "\"skills\": \"copy\"" }.size(), "\"skills\": \"inline\"");
		expect(!core::decode_agent_configuration(unknown, local), "a value this version does not know makes the file malformed");
	}

	void test_mcp_and_instructions_ride_the_agent()
	{
		auto entry         = custom(3U, "Work Claude");
		entry.McpServers   = core::agent_mcp_servers::own;
		entry.Instructions = core::agent_instruction_delivery::message;
		const auto local   = prompts();
		const auto bytes   = exported({ entry }, local, false);
		expect(bytes.find("\"mcp_servers\": \"own\"") != std::string::npos && bytes.find("\"instructions\": \"message\"") != std::string::npos, "both settings are written by name");
		const auto decoded = core::decode_agent_configuration(bytes, local);
		expect(decoded && decoded->Agents.size() == 1U && decoded->Agents[0].Agent.McpServers == core::agent_mcp_servers::own
				   && decoded->Agents[0].Agent.Instructions == core::agent_instruction_delivery::message,
			   "both read back");
		const auto imported = core::imported_entry(decoded->Agents[0].Agent, core::agent_import_choice{ .Program = "/usr/local/bin/work-claude" }, nullptr);
		expect(imported.McpServers == core::agent_mcp_servers::own && imported.Instructions == core::agent_instruction_delivery::message, "an import applies them as the file says");
		const auto before = core::agent_differences(core::agent_entry{ }, imported);
		expect(std::ranges::find(before, core::agent_field::mcp_servers) != before.end() && std::ranges::find(before, core::agent_field::instructions) != before.end(), "a replacement shows them among its differences");
		const auto older = core::decode_agent_configuration(
			R"({"format":"bpr.profile-settings","version":3,"exported_by":"x","agents":[{"id":"c","name":"C","protocol":"claude_stream_json","program_name":"c","arguments":[],"check_arguments":[],"model":"","effort":"","strict_run_checks":true,"scratch_starts":true,"builds_and_tests":false}],"prompts":[]})",
			local);
		expect(!older && older.error() == core::configuration_file_refusal::malformed, "an agent without them is not read as an older format");
		const auto unknown = core::decode_agent_configuration(
			R"({"format":"bpr.profile-settings","version":3,"exported_by":"x","agents":[{"id":"c","name":"C","protocol":"claude_stream_json","program_name":"c","arguments":[],"check_arguments":[],"model":"","effort":"","strict_run_checks":true,"scratch_starts":true,"builds_and_tests":false,"mcp_servers":"all"}],"prompts":[]})",
			local);
		expect(!unknown && unknown.error() == core::configuration_file_refusal::malformed, "a value this version does not know refuses the file");
	}

	void test_file_refusals()
	{
		const auto local = prompts();
		expect(core::decode_agent_configuration(std::string(core::maximum_agent_configuration_bytes + 1U, ' '), local).error() == core::configuration_file_refusal::too_large, "over 1 MiB");
		expect(core::decode_agent_configuration("\xff", local).error() == core::configuration_file_refusal::not_text, "not UTF-8");
		expect(core::decode_agent_configuration("{\"format\":", local).error() == core::configuration_file_refusal::not_a_configuration, "broken JSON that never names the format is not Profile Settings");
		expect(core::decode_agent_configuration("{\"format\":\"bpr.profile-settings\",", local).error() == core::configuration_file_refusal::malformed, "malformed");
		expect(core::decode_agent_configuration(R"({"format":"x","version":1})", local).error() == core::configuration_file_refusal::not_a_configuration, "foreign");
		expect(core::decode_agent_configuration(R"({"format":"bpr.profile-settings","version":7,"future":[]})", local).error() == core::configuration_file_refusal::unsupported_version,
			   "newer");
		expect(core::decode_agent_configuration(R"({"format":"bpr.profile-settings","version":3,"exported_by":"","agents":[],"prompts":[],"secret":"x"})", local).error()
				   == core::configuration_file_refusal::malformed,
			   "a field this version does not know is not silently dropped");
		expect(core::decode_agent_configuration(R"({"format":"bpr.profile-settings","format":"bpr.profile-settings","version":3})", local).error()
				   == core::configuration_file_refusal::malformed,
			   "a duplicate key");
	}

	void test_item_problems()
	{
		const auto local   = prompts();
		const auto bytes   = std::string{ R"({"format":"bpr.profile-settings","version":3,"exported_by":"t","agents":[
			{"id":"a","name":"A","protocol":"future_protocol","arguments":[],"check_arguments":[],"model":"","effort":"","strict_run_checks":true,"scratch_starts":true,"builds_and_tests":false,"mcp_servers":"off","instructions":"system-prompt"},
			{"id":"b","name":"B","protocol":"claude_stream_json","program_name":"b","arguments":[""],"check_arguments":[],"model":"","effort":"","strict_run_checks":true,"scratch_starts":true,"builds_and_tests":false,"mcp_servers":"off","instructions":"system-prompt"},
			{"id":"c","name":"C","protocol":"claude_stream_json","program_name":"c","arguments":[],"check_arguments":[],"model":"","effort":"","strict_run_checks":true,"scratch_starts":true,"builds_and_tests":false,"mcp_servers":"off","instructions":"system-prompt"},
			{"id":"c","name":"C2","protocol":"claude_stream_json","program_name":"c","arguments":[],"check_arguments":[],"model":"","effort":"","strict_run_checks":true,"scratch_starts":true,"builds_and_tests":false,"mcp_servers":"off","instructions":"system-prompt"},
			{"id":"d","name":"D","protocol":"claude_stream_json","program_name":"../d","arguments":[],"check_arguments":[],"model":"","effort":"","strict_run_checks":true,"scratch_starts":true,"builds_and_tests":false,"mcp_servers":"off","instructions":"system-prompt"}],
			"prompts":[
			{"purpose":"release.notes","origin":"edited","text":"later"},
			{"purpose":"enhance.writing","origin":"edited","text":"Once"},
			{"purpose":"enhance.writing","origin":"edited","text":"Twice"},
			{"purpose":"tour.problem","origin":"edited","text":""},
			{"purpose":"review.skill","origin":"edited","text":"not a skill"}]})" };
		const auto decoded = core::decode_agent_configuration(bytes, local);
		expect(decoded.has_value(), "item problems do not refuse the file");
		expect(decoded->Agents[0].Problem == core::configuration_item_problem::unsupported_protocol && decoded->Agents[0].Unsupported == "future_protocol", "an unknown protocol");
		expect(decoded->Agents[1].Problem == core::configuration_item_problem::invalid_agent && decoded->Agents[1].Refusal == core::agent_entry_refusal::invalid_argument,
			   "the profile's own validator speaks");
		expect(!decoded->Agents[2].Problem && decoded->Agents[3].Problem == core::configuration_item_problem::duplicate, "a portable ID twice");
		expect(decoded->Agents[4].Problem == core::configuration_item_problem::invalid_agent, "a program name with a folder");
		expect(decoded->Prompts[0].Problem == core::configuration_item_problem::unsupported_purpose, "a purpose of a later version is unsupported, not an inert success");
		expect(!decoded->Prompts[1].Problem && decoded->Prompts[1].Local == 1U, "a purpose this version has names its prompt");
		expect(decoded->Prompts[2].Problem == core::configuration_item_problem::duplicate, "the same purpose twice");
		expect(decoded->Prompts[3].Problem == core::configuration_item_problem::invalid_prompt, "empty text");
		expect(decoded->Prompts[4].Problem == core::configuration_item_problem::invalid_prompt, "a review skill the skill rules refuse");
		const auto apply = core::apply_agent_configuration({ }, local, *decoded, std::array{ core::agent_import_choice{ .Item = 0U, .Action = core::agent_import_action::add } }, { });
		expect(!apply && apply.error().Refusal == core::configuration_apply_refusal::unusable_item, "an item with a problem cannot be chosen");
	}

	void test_binding_and_checks()
	{
		auto relaxed            = custom(1U, "Relaxed");
		relaxed.StrictRunChecks = false;
		relaxed.BuildsAndTests  = true;
		relaxed.ScratchStarts   = false;
		const auto local        = prompts();
		const auto decoded      = core::decode_agent_configuration(exported({ relaxed }, { }, false), local);
		expect(decoded.has_value(), "decodes");
		// AC03: a custom agent needs a program on this computer.
		auto       choice  = core::agent_import_choice{ .Item = 0U, .Action = core::agent_import_action::add };
		const auto unbound = core::apply_agent_configuration({ }, local, *decoded, std::array{ choice }, { });
		expect(!unbound && unbound.error().Refusal == core::configuration_apply_refusal::unbound_program, "an unbound custom agent is not added");
		choice.Program = "relative/program";
		expect(core::apply_agent_configuration({ }, local, *decoded, std::array{ choice }, { }).error().Refusal == core::configuration_apply_refusal::unbound_program, "a relative program");
		choice.Program   = "/opt/bin/relaxed";
		const auto added = core::apply_agent_configuration({ }, local, *decoded, std::array{ choice }, { });
		expect(added.has_value() && added->Agents.size() == 1U, "bound, it is added");
		const auto& entry = added->Agents[0];
		// AC04, AC07: nothing relaxed or granted without acceptance; Off applied.
		expect(entry.StrictRunChecks && !entry.BuildsAndTests && !entry.ScratchStarts, "strict and no builds unless accepted; scratch Off as requested");
		expect(entry.Identity.empty() && entry.Id == 1U && entry.Program == "/opt/bin/relaxed", "a new entry, its identity left for the host to mint");
		choice.AcceptRelaxedChecks = true;
		choice.AcceptBuilds        = true;
		const auto accepted        = core::apply_agent_configuration({ }, local, *decoded, std::array{ choice }, { });
		expect(!accepted->Agents[0].StrictRunChecks && accepted->Agents[0].BuildsAndTests, "accepted for this entry, they apply");
	}

	/// [[BPR-2307]]. The file carries "Rely on the launcher's sandbox" only
	/// when it is on, and an import applies it only when accepted.
	void test_launcher_sandbox_travels()
	{
		auto launcher                  = custom(1U, "Work Codex");
		launcher.Protocol              = core::agent_protocol::codex_jsonl_exec;
		launcher.Model                 = { };
		launcher.Effort                = { };
		launcher.RelyOnLauncherSandbox = true;
		const auto plain               = custom(2U, "Work Claude");
		const auto local               = prompts();
		const auto bytes               = exported({ launcher, plain }, { }, false);
		expect(bytes.find("\"launcher_sandbox\": true") != std::string::npos, "written when on");
		expect(exported({ plain }, { }, false).find("launcher_sandbox") == std::string::npos, "left out when off, so older files read the same");
		const auto decoded = core::decode_agent_configuration(bytes, local);
		expect(decoded.has_value() && decoded->Agents[0].Agent.RelyOnLauncherSandbox && !decoded->Agents[1].Agent.RelyOnLauncherSandbox, "read back");
		auto       choice = core::agent_import_choice{ .Item = 0U, .Action = core::agent_import_action::add, .Program = "/opt/bin/launcher" };
		const auto added  = core::apply_agent_configuration({ }, local, *decoded, std::array{ choice }, { });
		expect(added.has_value() && !added->Agents[0].RelyOnLauncherSandbox, "Codex's sandbox stays on unless accepted");
		choice.AcceptLauncherSandbox = true;
		const auto accepted          = core::apply_agent_configuration({ }, local, *decoded, std::array{ choice }, { });
		expect(accepted.has_value() && accepted->Agents[0].RelyOnLauncherSandbox, "accepted, it applies");
		expect(core::agent_differences(added->Agents[0], accepted->Agents[0]) == std::vector{ core::agent_field::launcher_sandbox } && core::stable_name(core::agent_field::launcher_sandbox) == "launcher_sandbox",
			   "a difference of its own");
		// A file that asks it of an agent that is not a custom Codex one has
		// an unusable item.
		const auto claudeAsks = std::string{ bytes }.replace(bytes.find("codex_jsonl_exec"), std::string_view{ "codex_jsonl_exec" }.size(), "claude_stream_json");
		const auto refused    = core::decode_agent_configuration(claudeAsks, local);
		expect(refused.has_value() && refused->Agents[0].Problem.has_value(), "a Claude agent asking for it is not usable");
	}

	void test_replace_and_identity()
	{
		auto       existing = custom(2U, "Work Claude");
		const auto local    = prompts();
		auto       other    = existing;
		other.Model         = "sonnet";
		const auto decoded  = core::decode_agent_configuration(exported({ other }, { }, false), local);
		expect(core::colliding_agent(std::array{ existing }, decoded->Agents[0].Agent) != nullptr, "the same name collides");
		// Only the model changes and the program is kept: same identity.
		auto       choice = core::agent_import_choice{ .Item = 0U, .Action = core::agent_import_action::replace, .Target = 2U };
		const auto kept   = core::apply_agent_configuration(std::array{ existing }, local, *decoded, std::array{ choice }, { });
		expect(kept.has_value() && kept->Detached.empty() && kept->Agents[0].Identity == existing.Identity && kept->Agents[0].Model == "sonnet", "a model change keeps conversations");
		expect(core::agent_differences(existing, kept->Agents[0]) == std::vector{ core::agent_field::model }, "the difference is the model");
		choice.Program      = "/usr/local/bin/other";
		const auto detached = core::apply_agent_configuration(std::array{ existing }, local, *decoded, std::array{ choice }, { });
		expect(detached->Detached == std::vector<std::uint32_t>{ 2U } && detached->Agents[0].Identity.empty(), "a program change detaches conversations");
		// Use existing changes nothing.
		choice.Action     = core::agent_import_action::use_existing;
		const auto mapped = core::apply_agent_configuration(std::array{ existing }, local, *decoded, std::array{ choice }, { });
		expect(mapped->Agents == std::vector{ existing } && mapped->AgentsApplied == 1U, "mapping does not update the existing agent");
		// A popular agent meets the one already added.
		const auto claude  = core::preset_agent_entry(core::setup_agent::claude_code, core::codex_protocol_choice::app_server, { });
		auto       mine    = claude;
		mine.Id            = 5U;
		mine.Name          = "My Claude";
		const auto  preset = core::decode_agent_configuration(exported({ claude }, { }, false), local);
		const auto  roster = std::array{ mine };
		const auto* met    = core::colliding_agent(roster, preset->Agents[0].Agent);
		expect(met != nullptr && met->Id == 5U, "an imported Claude Code meets the existing one");
		expect(preset->Agents[0].Agent.ProgramName.empty(), "a popular agent's own program has no binding hint");
	}

	void test_final_profile_limits()
	{
		const auto local  = prompts();
		auto       agents = std::vector<core::agent_entry>{ };
		for (std::uint32_t id = 1U; id <= core::maximum_agent_entries; ++id) {
			agents.push_back(custom(id, "Agent " + std::to_string(id)));
		}
		const auto decoded = core::decode_agent_configuration(exported({ custom(1U, "One more") }, { }, false), local);
		const auto choice  = core::agent_import_choice{ .Item = 0U, .Action = core::agent_import_action::add, .Program = "/bin/more" };
		const auto full    = core::apply_agent_configuration(agents, local, *decoded, std::array{ choice }, { });
		expect(!full && full.error().Entry == core::agent_entry_refusal::too_many_entries, "the import must fit the profile's 16 agents");
		const auto clash = core::apply_agent_configuration(std::array{ custom(4U, "One more") }, local, *decoded, std::array{ choice }, { });
		expect(!clash && clash.error().Entry == core::agent_entry_refusal::duplicate_name, "adding under a name in use is refused");
	}

	void test_prompts_apply()
	{
		auto local                 = prompts();
		auto improved              = local;
		improved[0].Override       = "Write the problem in two sentences.";
		improved[0].WrittenAgainst = "review-preparation-v1";
		const auto decoded         = core::decode_agent_configuration(exported({ }, improved, false), local);
		expect(decoded->Prompts.size() == 2U, "the two edited prompts");
		const auto none = core::apply_agent_configuration({ }, local, *decoded, { }, { });
		expect(none->Prompts == local, "nothing chosen keeps every prompt");
		const auto taken = core::apply_agent_configuration({ }, local, *decoded, { }, std::array{ std::size_t{ 0U } });
		expect(taken->Prompts[0].Override == improved[0].Override && taken->Prompts[0].WrittenAgainst == "review-preparation-v1" && taken->Prompts[1] == local[1],
			   "the chosen prompt becomes the override, the rest are kept");
		// A file whose text is the shipped default restores the default.
		const auto shipped = core::decode_agent_configuration(exported({ }, local, true), local);
		const auto reset   = core::apply_agent_configuration({ }, local, *shipped, { }, std::array{ std::size_t{ 1U } });
		expect(shipped->Prompts[1].Prompt.Origin == core::portable_prompt_origin::edited, "an edited prompt stays edited when built-ins are included");
		auto withBuiltIn = local;
		withBuiltIn[1].Override.clear();
		const auto plain = core::decode_agent_configuration(exported({ }, withBuiltIn, true), local);
		const auto back  = core::apply_agent_configuration({ }, local, *plain, { }, std::array{ std::size_t{ 1U } });
		expect(back->Prompts[1].Override.empty() && !back->Prompts[1].WrittenAgainst, "importing the shipped text restores the default");
		static_cast<void>(reset);
	}

	/// [[BPR-2032]] (design workflow-import-v1, B). The core decides what
	/// each item is here and its starting choice: everything the file can
	/// bring starts chosen, an update included; builds start unaccepted.
	void test_import_plan()
	{
		const auto local     = prompts();
		auto       same      = custom(2U, "Work Claude");
		auto       changed   = custom(3U, "Lint");
		auto       fresh     = custom(4U, "Brand new");
		fresh.BuildsAndTests = true;
		auto theirs          = changed;
		theirs.Model         = "sonnet";
		auto improved        = local;
		improved[0].Override = "Write the problem in two sentences.";
		auto file            = core::agent_configuration{ .Label = "Team" };
		file.Agents          = { core::portable_agent_of(same, "work-claude"), core::portable_agent_of(theirs, "lint"), core::portable_agent_of(fresh, "brand-new") };
		file.Prompts         = { core::portable_prompt_of(improved[0], false), core::portable_prompt_of(local[1], false) };
		auto workflow        = core::workflow_configuration{ .PortableId = "org", .Name = "Org", .Origin = "Org", .Guidance = "Why.", .Actions = { { .Id = "check", .Slot = core::workflow_slot::check_preparation, .Task = "Check", .Binding = core::workflow_binding::command, .ProgramName = "org", .Arguments = { "{request}", "{response}" }, .Effects = { core::workflow_effect::run_check } } } };
		auto newer           = workflow;
		newer.Actions[0].Effects.push_back(core::workflow_effect::change_ticket);
		auto other         = workflow;
		other.PortableId   = "other";
		file.Workflows     = { newer, other };
		const auto decoded = core::decode_agent_configuration(core::encode_agent_configuration(file).value(), local);
		expect(decoded.has_value(), "the planned file reads back");
		const auto mineWorkflows = std::array{ core::local_workflow{ .Workflow = workflow } };
		const auto plan          = core::plan_configuration_import(*decoded, std::array{ same, changed }, local, mineWorkflows);
		expect(plan.Agents.size() == 3U && plan.Prompts.size() == 2U && plan.Workflows.size() == 2U, "one plan per item");
		expect(plan.Agents[0].Standing == core::import_standing::unchanged && plan.Agents[0].Default.Action == core::agent_import_action::leave, "an agent already here as the file says is unchanged");
		expect(plan.Agents[1].Standing == core::import_standing::updated && plan.Agents[1].Default.Action == core::agent_import_action::replace && plan.Agents[1].Default.Target == 3U,
			   "an update starts chosen, replacing the agent of its name");
		expect(plan.Agents[2].Standing == core::import_standing::added && plan.Agents[2].Default.Action == core::agent_import_action::add && plan.Agents[2].NeedsProgram,
			   "a new custom agent starts added and waits for its program");
		expect(!plan.Agents[2].Default.AcceptBuilds && !plan.Agents[2].Default.AcceptRelaxedChecks, "build and run tests starts unaccepted");
		expect(plan.Agents[2].StandIns == std::vector<std::uint32_t>{ 2U, 3U }, "agents of its kind may stand for it");
		expect(plan.Prompts[0].Standing == core::import_standing::updated && plan.Prompts[0].Default, "a different prompt starts chosen");
		expect(plan.Prompts[1].Standing == core::import_standing::unchanged && !plan.Prompts[1].Default, "the same prompt has nothing to choose");
		expect(plan.Workflows[0].Standing == core::import_standing::updated && plan.Workflows[0].Default == core::workflow_import_action::replace && plan.Workflows[0].Local == 0U,
			   "a workflow update starts chosen");
		expect(std::ranges::contains(plan.Workflows[0].Differences, core::workflow_difference{ .Change = core::workflow_change::effects_widened, .Action = "check" }), "its widened effect is marked");
		expect(plan.Workflows[1].Standing == core::import_standing::added && plan.Workflows[1].Default == core::workflow_import_action::add, "a new workflow starts added");
		const auto again = core::plan_configuration_import(*decoded, std::array{ same, changed }, local, std::array{ core::local_workflow{ .Workflow = newer } });
		expect(again.Workflows[0].Standing == core::import_standing::unchanged && again.Workflows[0].Default == core::workflow_import_action::leave, "the same revision is unchanged");
		// An agent of the same name but another kind cannot be updated.
		auto harness     = same;
		harness.Protocol = core::agent_protocol::external_terminal;
		const auto clash = core::plan_configuration_import(*decoded, std::array{ harness }, local, { });
		expect(clash.Agents[0].Standing == core::import_standing::updated && clash.Agents[0].Default.Action == core::agent_import_action::leave, "another kind of the same name starts left out");
	}

	/// [[BPR-2198]] (owner, 2026-11-15). One format marker. [[BPR-2283]]: one
	/// version; a later one is refused as newer, an earlier one, and a theme
	/// document, as not Profile Settings.
	void test_one_format()
	{
		const auto local = prompts();
		const auto bytes = core::encode_agent_configuration(core::agent_configuration{ .Label = "x" }).value();
		expect(bytes.find("\"format\": \"bpr.profile-settings\"") != std::string::npos && bytes.find("\"version\": 6") != std::string::npos, "the file names its one format and version");
		expect(core::decode_agent_configuration(R"({"format":"bpr.profile-settings","version":7,"exported_by":"","agents":[],"prompts":[]})", local).error() == core::configuration_file_refusal::unsupported_version,
			   "a later version is refused");
		// [[BPR-2301]]. Version 3 is version 4 without Review: it still reads,
		// and a Review section in it is not one version 3 could hold.
		const auto three = core::decode_agent_configuration(R"({"format":"bpr.profile-settings","version":3,"exported_by":"","agents":[],"prompts":[]})", local);
		expect(three && !three->Review && three->Version == 3U, "a version 3 file still reads, with no Review");
		expect(core::decode_agent_configuration(R"({"format":"bpr.profile-settings","version":3,"exported_by":"","agents":[],"prompts":[],"review":{"reading_width":"wide"}})", local).error()
				   == core::configuration_file_refusal::malformed,
			   "a version 3 file has no Review section");
		expect(core::decode_agent_configuration(R"({"format":"bpr.agent-configuration","version":1,"exported_by":"","agents":[],"prompts":[]})", local).error() == core::configuration_file_refusal::not_a_configuration,
			   "the unreleased agent-configuration format is not read");
		expect(core::decode_agent_configuration(R"({"format":"bpr.profile-settings","version":1,"exported_by":"","agents":[],"prompts":[]})", local).error() == core::configuration_file_refusal::not_a_configuration,
			   "a version 1 file is not read");
		expect(core::decode_agent_configuration("bpr-theme 2\nbase dark\ncode_background #000000ff\n", local).error() == core::configuration_file_refusal::not_a_configuration,
			   "a .bprtheme document is not Profile Settings");
		expect(core::decode_agent_configuration(R"({"format":"bpr.profile-settings","version":3,)", local).error() == core::configuration_file_refusal::malformed,
			   "broken JSON that names the format is malformed Profile Settings");
		expect(bytes.find("identity") == std::string::npos && bytes.find("repositories") == std::string::npos && bytes.find("workflows") == std::string::npos, "an unchosen section is left out");
	}

	/// [[BPR-2198]]. The sections, their defaults, and Identity and
	/// Repositories carried, planned and applied.
	void test_identity_and_repositories()
	{
		using core::profile_settings_section;
		expect(!core::exported_by_default(profile_settings_section::identity) && core::exported_by_default(profile_settings_section::repositories) && core::exported_by_default(profile_settings_section::agents)
				   && core::exported_by_default(profile_settings_section::prompts) && core::exported_by_default(profile_settings_section::workflows),
			   "Identity starts unticked on export; every other section starts ticked");
		auto mine               = core::profile_facts{ .ProfileName = "Work" };
		mine.SignedIn           = { { .Host = "github.com", .Login = "octo" } };
		mine.Remembered         = { { .Host = "ghe.example.com", .Login = "octo-corp" } };
		mine.Repositories       = { { .Host = "github.com", .Repository = "octo/app", .Saved = true }, { .Host = "github.com", .Repository = "octo/app", .Saved = true }, { .Repository = "octo/lib", .Followed = true } };
		const auto identity     = core::portable_identity_of(mine);
		const auto repositories = core::portable_repositories_of(mine);
		expect(identity.ProfileName == "Work" && identity.Accounts.size() == 2U, "Identity names the profile and each account once");
		expect(repositories.size() == 2U, "each repository once");
		auto file         = core::agent_configuration{ .Label = "Move" };
		file.Identity     = identity;
		file.Repositories = repositories;
		const auto local  = prompts();
		const auto bytes  = core::encode_agent_configuration(file).value();
		expect(bytes.find("\"login\": \"octo\"") != std::string::npos && bytes.find("\"repository\": \"octo/app\"") != std::string::npos, "hosts, logins and names are written");
		const auto decoded = core::decode_agent_configuration(bytes, local);
		expect(decoded && decoded->Identity == identity && decoded->Repositories == repositories, "both sections read back");
		const auto app = static_cast<std::size_t>(std::ranges::find(repositories, std::string{ "octo/app" }, &core::portable_repository::Repository) - repositories.begin());
		const auto lib = static_cast<std::size_t>(std::ranges::find(repositories, std::string{ "octo/lib" }, &core::portable_repository::Repository) - repositories.begin());
		expect(app < 2U && lib < 2U && app != lib, "both repositories are there");

		// On a computer signed in to nothing, in a profile of another name.
		const auto there = core::profile_facts{ .ProfileName = "Default" };
		const auto plan  = core::plan_configuration_import(*decoded, { }, local, { }, there);
		expect(plan.Identity && !plan.Identity->Default && plan.Identity->Renames && plan.Identity->Standing == core::import_standing::updated, "Identity starts unchosen and would rename the profile");
		expect(plan.Identity->Accounts == std::vector{ core::account_standing::sign_in_to_use, core::account_standing::sign_in_to_use }, "an account not signed in here says Sign in to use");
		expect(plan.Repositories.size() == 2U && plan.Repositories[app].SignInToUse && !plan.Repositories[app].Default, "a saved repository with no account on its host waits for a sign-in");
		expect(!plan.Repositories[lib].SignInToUse && plan.Repositories[lib].Default && plan.Repositories[lib].Standing == core::import_standing::added, "a followed one needs no account and starts chosen");
		const auto changes = core::profile_changes(*decoded, plan, true, std::array{ app, lib }, there);
		// Named: GCC 15 misreads a braced temporary inside a && chain as dangling (BPR-2215).
		const auto enterprise = std::vector{ core::portable_account{ .Host = "ghe.example.com", .Login = "octo-corp" } };
		expect(changes.Rename == std::optional<std::string>{ "Work" } && changes.RememberServers == enterprise,
			   "Identity renames the profile and remembers the enterprise server, signing in to nothing");
		expect(changes.Save.empty() && changes.Follow == std::vector<std::string>{ "octo/lib" }, "a repository waiting for a sign-in is not saved; the follow is");
		const auto unchosen = core::profile_changes(*decoded, plan, false, { }, there);
		expect(!unchosen.Rename && unchosen.RememberServers.empty() && unchosen.Follow.empty(), "nothing unchosen changes the profile");

		// Signed in on github.com as someone: the saved repository lands there.
		auto signedIn     = there;
		signedIn.SignedIn = { { .Host = "github.com", .Login = "octo" } };
		const auto ready  = core::plan_configuration_import(*decoded, { }, local, { }, signedIn);
		expect(ready.Identity->Accounts[1] == core::account_standing::signed_in || ready.Identity->Accounts[0] == core::account_standing::signed_in, "the signed-in account says so");
		expect(!ready.Repositories[app].SignInToUse && ready.Repositories[app].Default, "a saved repository on a signed-in host starts chosen");
		const auto saved = core::profile_changes(*decoded, ready, false, std::array{ app }, signedIn);
		expect(saved.Save.size() == 1U && saved.Save[0].Account.Login == "octo" && saved.Save[0].Repository == "octo/app", "it is saved under the account signed in on its host");
		// The same profile again: nothing to change.
		const auto same = core::plan_configuration_import(*decoded, { }, local, { }, mine);
		expect(same.Identity->Standing == core::import_standing::unchanged && same.Repositories[app].Standing == core::import_standing::unchanged
				   && same.Repositories[lib].Standing == core::import_standing::unchanged,
			   "a profile that already is what the file says is unchanged");

		// A credential has no field to ride in: an unknown key refuses the file.
		expect(core::decode_agent_configuration(R"({"format":"bpr.profile-settings","version":3,"exported_by":"","agents":[],"prompts":[],"identity":{"profile_name":"W","accounts":[{"host":"github.com","login":"octo","token":"gho_x"}]}})", local).error()
				   == core::configuration_file_refusal::malformed,
			   "an account with any other field is refused");
		expect(core::decode_agent_configuration(R"({"format":"bpr.profile-settings","version":3,"exported_by":"","agents":[],"prompts":[],"repositories":[{"host":"github.com","repository":"../x","saved":true,"followed":false}]})", local).error()
				   == core::configuration_file_refusal::malformed,
			   "a repository name that is a path is refused");
		expect(core::decode_agent_configuration(R"({"format":"bpr.profile-settings","version":3,"exported_by":"","agents":[],"prompts":[],"repositories":[{"repository":"a/b","saved":true,"followed":false}]})", local).error()
				   == core::configuration_file_refusal::malformed,
			   "a saved repository names its host");
	}

	/// RFC-BPR-0131 AC07 ([[BPR-2422]]). A mixed export with Antigravity CLI
	/// imports here without a program path, and an importer that does not
	/// know the protocol skips only that agent.
	void test_antigravity_shares()
	{
		const auto local       = prompts();
		auto       antigravity = core::preset_agent_entry(core::setup_agent::antigravity_cli, core::codex_protocol_choice::app_server, "/Users/someone/.local/bin/agy");
		antigravity.Id         = 2U;
		antigravity.Model      = "gemini-3-pro";
		antigravity.Effort     = "high";
		antigravity.Identity   = "fedcba9876543210fedcba9876543210";
		const auto bytes       = exported({ custom(1U, "Work Claude"), antigravity }, local, false);
		expect(bytes.find("\"protocol\": \"antigravity_acp\"") != std::string::npos && bytes.find("\"preset\": \"antigravity_cli\"") != std::string::npos,
			   "the agent is written under its stable protocol and preset names");
		expect(bytes.find(".local/bin/agy") == std::string::npos && bytes.find("\"program_name\": \"agy\"") == std::string::npos && bytes.find("fedcba9876543210") == std::string::npos,
			   "its discovered program and identity are not exported");
		const auto decoded = core::decode_agent_configuration(bytes, local);
		expect(decoded && decoded->Agents.size() == 2U && !decoded->Agents[0].Problem && !decoded->Agents[1].Problem, "the new build reads both agents");
		const auto& agent = decoded->Agents[1].Agent;
		expect(agent.Protocol == core::agent_protocol::antigravity_acp && agent.Preset == core::setup_agent::antigravity_cli && agent.Model == "gemini-3-pro" && agent.Effort == "high"
				   && agent.ProgramName.empty(),
			   "the Antigravity agent reads back as itself, its program looked for on the recipient's computer");
		const auto applied = core::apply_agent_configuration({ }, local, *decoded,
															 std::array{ core::agent_import_choice{ .Item = 0U, .Action = core::agent_import_action::add, .Program = "/usr/local/bin/work-claude" },
																		 core::agent_import_choice{ .Item = 1U, .Action = core::agent_import_action::add } },
															 { });
		expect(applied && applied->Agents.size() == 2U && applied->Agents[1].Protocol == core::agent_protocol::antigravity_acp && applied->Agents[1].Program.empty()
				   && !core::inspect_agent_entries(applied->Agents),
			   "both import into a valid list, Antigravity with no program of its own");

		// An importer from before RFC-BPR-0131 knows neither name: its own
		// `protocol_of` finds no match, as here for a name no build knows.
		auto older = bytes;
		for (const auto& [from, to] : { std::pair{ std::string_view{ "\"antigravity_acp\"" }, std::string_view{ "\"later_acp\"" } },
										std::pair{ std::string_view{ "\"antigravity_cli\"" }, std::string_view{ "\"later_cli\"" } } }) {
			older.replace(older.find(from), from.size(), to);
		}
		const auto skipped = core::decode_agent_configuration(older, local);
		expect(skipped && skipped->Agents.size() == 2U && !skipped->Agents[0].Problem && skipped->Agents[1].Problem == core::configuration_item_problem::unsupported_protocol,
			   "an importer that does not know the agent skips only it");
		const auto rest = core::apply_agent_configuration({ }, local, *skipped,
														  std::array{ core::agent_import_choice{ .Item = 0U, .Action = core::agent_import_action::add, .Program = "/usr/local/bin/work-claude" } }, { });
		expect(rest && rest->Agents.size() == 1U && rest->Agents[0].Name == "Work Claude", "and imports the known agent as before");
	}

	void test_portable_ids()
	{
		const auto names = std::vector<std::string>{ "Work Claude", "work  claude!", "", "Ünïcode" };
		const auto ids   = core::portable_ids(names);
		expect(ids == std::vector<std::string>{ "work-claude", "work-claude-2", "agent", "n-code" }, "portable IDs are slugs, unique in the file");
	}
} // namespace

/// [[BPR-2283]] (owner, 2026-11-19: "Can we unify themes into the same
/// thing"). A theme rides the file as its Theme section: alone, as
/// Appearance's Export… writes it, or beside the rest of the profile.
void test_theme_section()
{
	const auto local   = prompts();
	auto       palette = core::appearance_palette{ };
	for (std::size_t index = 0U; index < core::appearance_role_count; ++index) {
		palette[index] = core::appearance_color{ .Red = static_cast<std::uint8_t>(index), .Green = 0x40U, .Blue = 0x80U, .Alpha = 0xFFU };
	}
	const auto theme = core::portable_theme{ .Base = core::appearance_variant::dark, .Palette = palette };
	expect(core::exported_by_default(core::profile_settings_section::theme) && core::stable_name(core::profile_settings_section::theme) == "theme", "Theme is a section, ticked to begin with");

	// Theme alone.
	const auto alone = core::encode_theme_settings(theme, "BetterPullReview");
	expect(alone && alone->find("\"theme\": {") != std::string::npos && alone->find("\"base\": \"dark\"") != std::string::npos && alone->find("\"code_background\": \"#") != std::string::npos,
		   "a theme-only file names its base and each role's colour");
	const auto aloneRead = core::decode_agent_configuration(*alone, local);
	expect(aloneRead && aloneRead->Agents.empty() && aloneRead->Prompts.empty() && aloneRead->Theme && aloneRead->Theme->Rejections.empty() && aloneRead->Theme->Theme == theme,
		   "a theme-only file round-trips exactly");

	// The whole profile with a theme.
	auto full = core::agent_configuration{ .Label = "Team" };
	full.Agents.push_back(core::portable_agent{ .PortableId = "c", .Name = "C", .ProgramName = "c" });
	full.Theme      = theme;
	const auto both = core::encode_agent_configuration(full);
	const auto read = both ? core::decode_agent_configuration(*both, local) : std::unexpected(core::configuration_file_refusal::malformed);
	expect(read && read->Agents.size() == 1U && read->Theme && read->Theme->Theme == theme, "the profile's file carries the theme beside its agents");
	const auto none = core::encode_agent_configuration(core::agent_configuration{ .Label = "x" });
	expect(none && none->find("\"theme\"") == std::string::npos, "an unchosen Theme is left out");

	// A refused theme is listed; the rest of the file still reads.
	auto broken = *both;
	broken.replace(broken.find("\"code_background\""), 17U, "\"code_backdrop\"");
	const auto refused = core::decode_agent_configuration(broken, local);
	expect(refused && refused->Agents.size() == 1U && refused->Theme && !refused->Theme->Theme && !refused->Theme->Rejections.empty(), "a theme the reader refuses is listed refused, the agents still read");
	expect(std::ranges::any_of(refused->Theme->Rejections, [](const core::theme_import_rejection& aRejection) { return aRejection.Reason == core::theme_import_reason::unknown_field && aRejection.Subject == "code_backdrop"; }),
		   "the refusal names the unknown role");
	auto injected = *alone;
	injected.replace(injected.find("\"base\": \"dark\""), 14U, "\"base\": \"dark\\ncode_background #000000ff\"");
	const auto smuggled = core::decode_agent_configuration(injected, local);
	expect(smuggled && smuggled->Theme && !smuggled->Theme->Theme, "a line break in a value cannot add an entry");

	// The plan against the theme on screen.
	const auto& decoded = *aloneRead->Theme;
	expect(core::plan_theme_import(decoded, palette, palette).Standing == core::import_standing::unchanged, "the same colours: unchanged");
	auto here                                                        = palette;
	here[core::index_of(core::appearance_role::code_background)].Red = 0x99U;
	const auto updated                                               = core::plan_theme_import(decoded, palette, here);
	expect(updated.Standing == core::import_standing::updated && updated.Default, "other colours: updated, starts chosen");
	expect(core::plan_theme_import(decoded, std::nullopt, here).Standing == core::import_standing::refused, "unreadable on a theme: refused");
	expect(core::plan_theme_import(*refused->Theme, palette, here).Standing == core::import_standing::refused, "a refused theme: refused");
}

/// [[BPR-2301]] (owner, 2026-11-19: "I think the review settings should be
/// in exported bprsettings as an optional group"). The Review section: every
/// Settings › Review preference round-trips; a member or value this version
/// does not know is ignored and named; a width out of bounds is held to it;
/// nothing in it refuses the file.
void test_review_section()
{
	const auto local = prompts();
	expect(core::exported_by_default(core::profile_settings_section::review) && core::stable_name(core::profile_settings_section::review) == "review", "Review is a section, ticked to begin with");
	expect(core::review_choice_names(core::review_setting::open_in).size() == 3U && core::review_choice_names(core::review_setting::reading_width).empty(), "choices have names, others none");

	auto review = core::portable_review{ };
	for (std::size_t index = 0U; index < core::review_choice_count; ++index) {
		review.Choices[index] = static_cast<std::uint8_t>(core::review_choice_names(static_cast<core::review_setting>(index)).size() - 1U);
	}
	review.ReadingWidth      = core::reading_width::medium;
	review.Surfaces          = { core::reading_override{ }, core::reading_override_of(1480U), core::reading_override{ .Kind = core::reading_override_kind::full } };
	const auto labels        = std::array{ core::feedback_label::issue, core::feedback_label::question };
	review.LabelColumns      = core::make_feedback_label_columns(labels).value();
	review.CenterRibbonWidth = 40U;
	review.FinishReview      = { core::review_finish_return::home, core::review_finish_return::pull_request, core::review_finish_return::home };

	// Round trip, beside an agent.
	auto file = core::agent_configuration{ .Label = "Team" };
	file.Agents.push_back(core::portable_agent{ .PortableId = "c", .Name = "C", .ProgramName = "c" });
	file.Review      = review;
	const auto bytes = core::encode_agent_configuration(file);
	expect(bytes && bytes->find("\"review\": {") != std::string::npos && bytes->find("\"reading_width\": \"medium\"") != std::string::npos && bytes->find("\"discuss_width\": 1480") != std::string::npos
			   && bytes->find("\"reports_width\": \"full\"") != std::string::npos && bytes->find("\"open_in\": \"last_used\"") != std::string::npos,
		   "the Review section names each setting and value");
	const auto read = core::decode_agent_configuration(*bytes, local);
	expect(read && read->Agents.size() == 1U && read->Review && read->Review->Review == review && read->Review->Ignored.empty() && read->Review->Adjusted.empty(), "the Review section round-trips exactly");
	expect(core::plan_review_import(*read->Review, 0U).Standing == core::import_standing::unchanged, "nothing to change: unchanged");
	const auto updated = core::plan_review_import(*read->Review, 3U);
	expect(updated.Standing == core::import_standing::updated && updated.Default, "settings to change: updated, starts chosen");
	const auto none = core::encode_agent_configuration(core::agent_configuration{ .Label = "x" });
	expect(none && none->find("\"review\"") == std::string::npos, "an unchosen Review is left out");

	// A file without Review reads with none.
	const auto without = core::decode_agent_configuration(*none, local);
	expect(without && !without->Review, "a file without Review has none");

	// Out of bounds, unknown and of the wrong kind.
	const auto odd = core::decode_agent_configuration(
		R"({"format":"bpr.profile-settings","version":4,"exported_by":"","agents":[],"prompts":[],"review":{"reading_width":"enormous","threads_width":300,"discuss_width":99999,"reports_width":-4,"open_in":"sideways","mark_read":7,"label_columns":["issue","nonsense","issue"],"center_ribbon_width":-1,"finish_approve":"pull_request","future_setting":{"x":1}}})",
		local);
	expect(odd.has_value() && odd->Review, "odd values never refuse the file");
	const auto& oddReview = odd->Review->Review;
	expect(!oddReview.ReadingWidth && !oddReview.Choices[0] && !oddReview.Choices[1] && !oddReview.CenterRibbonWidth, "an unknown value, or one of the wrong kind, is left out");
	expect(oddReview.Surfaces[0] == core::reading_override_of(720U) && oddReview.Surfaces[1] == core::reading_override_of(3840U) && oddReview.Surfaces[2] == core::reading_override_of(720U),
		   "a width below Narrow's is held to 720, one above the bound to 3840");
	expect(oddReview.LabelColumns && core::labels_of(*oddReview.LabelColumns).size() == 1U && oddReview.FinishReview[1] == core::review_finish_return::pull_request,
		   "the known labels are kept once; a known value still applies");
	const auto& ignored = odd->Review->Ignored;
	expect(ignored.size() == 5U && std::ranges::contains(ignored, std::string{ "future_setting" }) && std::ranges::contains(ignored, std::string{ "reading_width" }), "each left-out member is named");
	expect(odd->Review->Adjusted
			   == std::vector{ core::review_setting::threads_width, core::review_setting::discuss_width, core::review_setting::reports_width, core::review_setting::label_columns },
		   "each held width and the trimmed labels are named");
	const auto empty = core::decode_agent_configuration(R"({"format":"bpr.profile-settings","version":4,"exported_by":"","agents":[],"prompts":[],"review":{"open_in":"sideways"}})", local);
	expect(empty && empty->Review && core::plan_review_import(*empty->Review, 0U).Standing == core::import_standing::refused, "a Review that sets nothing usable cannot be imported");
	expect(core::decode_agent_configuration(R"({"format":"bpr.profile-settings","version":4,"exported_by":"","agents":[],"prompts":[],"review":[]})", local).error() == core::configuration_file_refusal::malformed,
		   "a Review that is not an object is malformed");

	// [[BPR-2326]]. Home's Others' drafts rides the section as a choice; a
	// file written before it (without the member) leaves it alone.
	expect(core::stable_name(core::review_setting::others_drafts) == "others_drafts" && core::review_choice_names(core::review_setting::others_drafts).size() == 2U
			   && core::review_choice_names(core::review_setting::others_drafts)[0] == "following" && core::review_choice_names(core::review_setting::others_drafts)[1] == "needs_me",
		   "Others' drafts is a choice of following or needs_me");
	expect(bytes->find("\"others_drafts\": \"needs_me\"") != std::string::npos, "the export names the drafts placement");
	const auto drafts = core::decode_agent_configuration(R"({"format":"bpr.profile-settings","version":4,"exported_by":"","agents":[],"prompts":[],"review":{"others_drafts":"following"}})", local);
	expect(drafts && drafts->Review && drafts->Review->Review.Choices[static_cast<std::size_t>(core::review_setting::others_drafts)] == std::optional<std::uint8_t>{ std::uint8_t{ 0U } }
			   && drafts->Review->Ignored.empty(),
		   "a file's Following reads as the first choice");
	expect(read->Review->Review.Choices[static_cast<std::size_t>(core::review_setting::others_drafts)].has_value() && !odd->Review->Review.Choices[static_cast<std::size_t>(core::review_setting::others_drafts)].has_value(),
		   "a file without the member carries no placement");
}

/// RFC-BPR-0132 ([[BPR-2436]], AC05). Web search travels with the agent,
/// protocol-unsupported values are refused, older exports without the
/// field read Off, and an agent with an unknown future field skips only
/// the unknown field.
void test_web_search_shares()
{
	const auto local      = prompts();
	auto       claude     = custom(1U, "Work Claude");
	claude.WebSearch      = core::agent_web_search::search_only;
	auto codex            = core::preset_agent_entry(core::setup_agent::codex, core::codex_protocol_choice::app_server, "");
	codex.Id              = 2U;
	codex.WebSearch       = core::agent_web_search::own;
	auto antigravity      = core::preset_agent_entry(core::setup_agent::antigravity_cli, core::codex_protocol_choice::app_server, "");
	antigravity.Id        = 3U;
	antigravity.WebSearch = core::agent_web_search::search_only;
	const auto bytes      = exported({ claude, codex, antigravity }, local, false);
	expect(bytes.find("\"web_search\": \"search_only\"") != std::string::npos && bytes.find("\"web_search\": \"own\"") != std::string::npos, "web_search is exported by stable name");
	const auto decoded = core::decode_agent_configuration(bytes, local);
	expect(decoded && decoded->Agents.size() == 3U && !decoded->Agents[0].Problem && !decoded->Agents[1].Problem && !decoded->Agents[2].Problem, "all three valid settings round-trip");
	expect(decoded->Agents[0].Agent.WebSearch == core::agent_web_search::search_only
			   && decoded->Agents[1].Agent.WebSearch == core::agent_web_search::own
			   && decoded->Agents[2].Agent.WebSearch == core::agent_web_search::search_only,
		   "decoded values match");
	const auto imported = core::imported_entry(decoded->Agents[0].Agent, core::agent_import_choice{ .Program = "/usr/local/bin/work-claude" }, nullptr);
	expect(imported.WebSearch == core::agent_web_search::search_only, "import applies web_search");
	const auto diffs = core::agent_differences(core::agent_entry{ }, imported);
	expect(std::ranges::find(diffs, core::agent_field::web_search) != diffs.end() && core::stable_name(core::agent_field::web_search) == "web_search", "agent_differences reports web_search");
	// Older export omitting web_search defaults to Off.
	const auto omitted = core::decode_agent_configuration(
		R"({"format":"bpr.profile-settings","version":4,"exported_by":"x","agents":[{"id":"c","name":"C","protocol":"claude_stream_json","program_name":"c","arguments":[],"check_arguments":[],"model":"","effort":"","strict_run_checks":true,"scratch_starts":true,"builds_and_tests":false,"mcp_servers":"off","instructions":"system-prompt"}],"prompts":[]})",
		local);
	expect(omitted && omitted->Agents.size() == 1U && !omitted->Agents[0].Problem && omitted->Agents[0].Agent.WebSearch == core::agent_web_search::off, "omitted web_search reads as off");
	// Unknown field on an agent object is skipped (AC05 older-importer behavior).
	const auto extraField = core::decode_agent_configuration(
		R"({"format":"bpr.profile-settings","version":4,"exported_by":"x","agents":[{"id":"c","name":"C","protocol":"claude_stream_json","program_name":"c","arguments":[],"check_arguments":[],"model":"","effort":"","strict_run_checks":true,"scratch_starts":true,"builds_and_tests":false,"mcp_servers":"off","web_search":"search_only","instructions":"system-prompt","future_field":"ignored"}],"prompts":[]})",
		local);
	expect(extraField && extraField->Agents.size() == 1U && !extraField->Agents[0].Problem && extraField->Agents[0].Agent.WebSearch == core::agent_web_search::search_only,
		   "unknown field on an agent object is skipped");
	// [[BPR-2606]] AC1. A file an earlier build exported with Check tools
	// (RFC-BPR-0143, withdrawn) still reads; the names are dropped, and an
	// export never writes them.
	const auto checkTools = core::decode_agent_configuration(
		R"({"format":"bpr.profile-settings","version":4,"exported_by":"x","agents":[{"id":"c","name":"C","protocol":"claude_stream_json","program_name":"c","arguments":[],"check_arguments":[],"model":"","effort":"","strict_run_checks":true,"scratch_starts":true,"builds_and_tests":false,"mcp_servers":"own","web_search":"off","check_tools":["teamcity/get_build_log","jenkins"],"instructions":"system-prompt"}],"prompts":[]})",
		local);
	expect(checkTools && checkTools->Agents.size() == 1U && !checkTools->Agents[0].Problem && checkTools->Agents[0].Agent.McpServers == core::agent_mcp_servers::own,
		   "a stored check_tools list is dropped on read without error");
	const auto rewritten = core::encode_agent_configuration(core::agent_configuration{ .Label = "x", .Agents = { checkTools->Agents[0].Agent } });
	expect(rewritten && rewritten->find("check_tools") == std::string::npos, "and is never written");
	// Unsupported per-protocol values are refused at item validation.
	const auto badProtocolCombo = core::decode_agent_configuration(
		R"({"format":"bpr.profile-settings","version":4,"exported_by":"x","agents":[
			{"id":"cx","name":"Codex","protocol":"codex_app_server","preset":"codex","arguments":[],"check_arguments":[],"model":"","effort":"","strict_run_checks":true,"scratch_starts":true,"builds_and_tests":false,"mcp_servers":"off","web_search":"search_only","instructions":"system-prompt"},
			{"id":"ag","name":"Antigravity CLI","protocol":"antigravity_acp","preset":"antigravity_cli","arguments":[],"check_arguments":[],"model":"","effort":"","strict_run_checks":true,"scratch_starts":true,"builds_and_tests":false,"mcp_servers":"off","web_search":"own","instructions":"system-prompt"}
		],"prompts":[]})",
		local);
	expect(badProtocolCombo && badProtocolCombo->Agents.size() == 2U
			   && badProtocolCombo->Agents[0].Problem == core::configuration_item_problem::invalid_agent
			   && badProtocolCombo->Agents[0].Refusal == core::agent_entry_refusal::unsupported_web_search
			   && badProtocolCombo->Agents[1].Problem == core::configuration_item_problem::invalid_agent
			   && badProtocolCombo->Agents[1].Refusal == core::agent_entry_refusal::unsupported_web_search,
		   "Codex search_only and Antigravity own are refused");
	// Unknown web_search value refuses the file as malformed.
	const auto badValue = core::decode_agent_configuration(
		R"({"format":"bpr.profile-settings","version":4,"exported_by":"x","agents":[{"id":"c","name":"C","protocol":"claude_stream_json","program_name":"c","arguments":[],"check_arguments":[],"model":"","effort":"","strict_run_checks":true,"scratch_starts":true,"builds_and_tests":false,"mcp_servers":"off","web_search":"all","instructions":"system-prompt"}],"prompts":[]})",
		local);
	expect(!badValue && badValue.error() == core::configuration_file_refusal::malformed, "unknown web_search value refuses the file");
}

/// RFC-BPR-0134 ([[BPR-2486]], AC11, AC04, AC05). An agent's launch profile
/// travels in version 5 beside its instructions and skills and renders the
/// same arguments where it is imported; a launch profile on its own applies
/// to another agent of its protocol and brings only how the command line is
/// written; one naming something this version lacks, or breaking a rule, is
/// refused whole with its reason; a version 4 file reads as before.
void test_launch_profiles_travel()
{
	const auto local    = prompts();
	auto       claude   = custom(1U, "Work Claude");
	claude.Instructions = core::agent_instruction_delivery::message;
	claude.Launch       = core::launch_profile{ .Base    = core::launch_standard::claude_launcher,
												.Folders = core::launch_value_form::separate,
												.Rules   = core::launch_list_form::commas,
												.Yours   = { { .After = core::launch_part::print, .Arguments = { "--acme-workdir={workspace}" } } } };
	claude              = core::fit_entry_launch(claude);
	const auto bytes    = exported({ claude }, local, false);
	expect(bytes.find("\"launch\": {\n            \"schema\": 1,\n            \"base\": \"claude-launcher\"") != std::string::npos, "the agent carries its launch");
	expect(bytes.find("\"instructions\": \"message\"") != std::string::npos && bytes.find("--acme-workdir={workspace}") != std::string::npos,
		   "instructions stay beside launch, and the reviewer's own arguments are written in full");
	const auto decoded = core::decode_agent_configuration(bytes, local);
	expect(decoded && decoded->Version == 6U && decoded->Agents.size() == 1U && !decoded->Agents[0].Problem && decoded->Agents[0].Agent.Launch == claude.Launch,
		   "the profile reads back as it was written");

	// AC11: the same arguments where it is imported, the hardening part ticked.
	const auto intent   = core::launch_intent{ .Protocol        = core::agent_protocol::claude_stream_json,
											   .ScratchFolder   = "/tmp/scratch",
											   .AllowedTools    = { "Read", "Grep" },
											   .DisallowedTools = { "Bash" },
											   .Fresh           = true,
											   .Instructions    = "Be brief." };
	const auto rendered = [&intent](const core::agent_entry& aEntry) { return core::render_launch_arguments(*core::entry_launch_profile(aEntry), intent, aEntry.Arguments).Arguments; };
	auto       ticked   = core::imported_entry(decoded->Agents[0].Agent, { .Program = "/usr/local/bin/work-claude", .AcceptHardening = true }, nullptr);
	expect(core::launch_needs_tick(*core::entry_launch_profile(ticked)) && ticked.Launch == claude.Launch && rendered(ticked) == rendered(claude),
		   "AC11: imported with its tick, it renders the same arguments");
	const auto unticked = core::imported_entry(decoded->Agents[0].Agent, { .Program = "/usr/local/bin/work-claude" }, nullptr);
	expect(core::sends_writing_settings(*core::entry_launch_profile(unticked)), "AC05: unticked, the hardening part is sent");
	const auto fields = core::agent_differences(claude, unticked);
	expect(std::ranges::find(fields, core::agent_field::launch) != fields.end() && core::stable_name(core::agent_field::launch) == "launch", "the launch is a difference an import shows");
	const auto plan = core::plan_configuration_import(*decoded, std::vector{ claude }, local, { });
	expect(plan.Agents.size() == 1U && plan.Agents[0].Standing == core::import_standing::unchanged, "the same agent with the same profile is unchanged");

	// AC11: refused whole with the reason.
	const auto with = [&bytes](const std::string_view aFrom, const std::string_view aTo) {
		auto       changed = bytes;
		const auto at      = changed.find(aFrom);
		expect(at != std::string::npos, std::string{ "the file holds " } + std::string{ aFrom });
		changed.replace(at, aFrom.size(), aTo);
		return changed;
	};
	const auto problem = [&local](const std::string& aBytes) {
		const auto read = core::decode_agent_configuration(aBytes, local);
		expect(read && read->Agents.size() == 1U, "the file still reads");
		return std::pair{ read->Agents[0].Problem, read->Agents[0].LaunchProblem };
	};
	using core::configuration_item_problem;
	expect(problem(with("\"folders\": \"separate\"", "\"folders\": \"sideways\"")).first == configuration_item_problem::newer_launch_profile, "an unknown form is a newer version's");
	expect(problem(with("\"schema\": 1", "\"schema\": 2")).first == configuration_item_problem::newer_launch_profile, "a higher schema is a newer version's");
	expect(problem(with("\"revision\": 1", "\"revision\": 99")).first == configuration_item_problem::newer_launch_profile, "a later revision of its Standard is a newer version's");
	expect(problem(with("\"after\": \"print\"", "\"after\": \"teleport\"")).first == configuration_item_problem::newer_launch_profile, "an unknown part is a newer version's");
	expect(problem(with("\"schema\": 1", "\"colour\": \"red\", \"schema\": 1")).first == configuration_item_problem::newer_launch_profile, "an unknown member is a newer version's");
	const auto placeholder = problem(with("--acme-workdir={workspace}", "--acme={workspace}-dir"));
	expect(placeholder.first == configuration_item_problem::refused_launch_profile && placeholder.second == core::launch_profile_problem::placeholder,
		   "AC04: a rule it breaks refuses it, naming the rule");
	// AC06: an imported profile's own arguments meet the application's checks.
	const auto widening = problem(with("\"--acme-workdir={workspace}\"", "\"--allowedTools\",\"WebFetch\""));
	expect(widening.first == configuration_item_problem::refused_launch_profile && widening.second == core::launch_profile_problem::widens_web_search,
		   "AC06: an argument of its own that would allow a web tool is refused");
	expect(!core::describe(configuration_item_problem::newer_launch_profile).empty() && core::stable_name(configuration_item_problem::refused_launch_profile) == "refused_launch_profile",
		   "each reason has words");
	expect(problem(with("\"instructions\": \"message\"", "\"instructions\": \"system-prompt\"")).first != configuration_item_problem::newer_launch_profile, "the agent's own delivery is not the profile's to refuse");

	// A version 4 file reads as before; a launch in one is not version 4's.
	const auto four = with("\"version\": 6", "\"version\": 4");
	expect(!core::decode_agent_configuration(four, local) && core::decode_agent_configuration(four, local).error() == core::configuration_file_refusal::malformed, "a launch in a version 4 file refuses it");
	const auto plainFour = exported({ custom(1U, "Work Claude") }, local, false);
	auto       older     = plainFour;
	older.replace(older.find("\"version\": 6"), 12U, "\"version\": 4");
	const auto readFour = core::decode_agent_configuration(older, local);
	expect(readFour && !readFour->Agents[0].Problem && !readFour->Agents[0].Agent.Launch, "a version 4 agent reads with no launch");
	auto onTheirs       = custom(1U, "Work Claude");
	onTheirs.Launch     = claude.Launch;
	const auto replaced = core::imported_entry(readFour->Agents[0].Agent, { .Action = core::agent_import_action::replace, .Target = 1U }, &onTheirs);
	expect(!replaced.Launch, "replaced from a file without a launch, the agent is on its Standard");

	// A launch profile on its own applies to an agent of its protocol.
	auto other         = custom(2U, "Team Claude");
	other.Arguments    = { "--team" };
	other.WebSearch    = core::agent_web_search::search_only;
	auto configuration = core::agent_configuration{ .Label = "Profiles", .ExportedBy = "test" };
	configuration.LaunchProfiles.push_back(*core::portable_launch_profile_of(claude));
	expect(configuration.LaunchProfiles[0].Name == "Work Claude" && configuration.LaunchProfiles[0].Profile.Instructions == core::agent_instruction_delivery::message,
		   "a profile on its own carries its delivery");
	const auto sectionBytes = core::encode_agent_configuration(configuration);
	expect(sectionBytes && sectionBytes->find("\"launch_profiles\"") != std::string::npos, "the eighth section is written");
	const auto section = core::decode_agent_configuration(*sectionBytes, local);
	expect(section && section->LaunchProfiles.size() == 1U && !section->LaunchProfiles[0].Problem && section->LaunchProfiles[0].Item == configuration.LaunchProfiles[0], "and reads back");
	const auto codex       = core::preset_agent_entry(core::setup_agent::codex, core::codex_protocol_choice::app_server, "");
	auto       here        = std::vector{ other, codex };
	here[1].Id             = 3U;
	const auto sectionPlan = core::plan_configuration_import(*section, here, local, { });
	expect(sectionPlan.LaunchProfiles.size() == 1U && sectionPlan.LaunchProfiles[0].Standing == core::import_standing::added && sectionPlan.LaunchProfiles[0].Targets == std::vector{ 2U },
		   "it may go to the agent of its protocol only");
	const auto choice  = core::launch_profile_import_choice{ .Item = 0U, .Target = 2U, .AcceptHardening = true };
	const auto applied = core::apply_agent_configuration(here, local, *section, { }, { }, std::span{ &choice, 1U });
	expect(applied && applied->LaunchProfilesApplied == 1U, "applied");
	const auto& after = applied->Agents[0];
	expect(after.Arguments == other.Arguments && after.WebSearch == other.WebSearch && after.Identity == other.Identity && after.Instructions == core::agent_instruction_delivery::message
			   && after.Launch == claude.Launch,
		   "it brings order, spelling, delivery and the reviewer's own arguments; the fixed arguments, capabilities and identity stay");
	expect(core::keeps_agent_identity(other, after), "so its conversations continue");
	const auto wrong = core::launch_profile_import_choice{ .Item = 0U, .Target = 3U };
	expect(!core::apply_agent_configuration(here, local, *section, { }, { }, std::span{ &wrong, 1U }), "not to an agent of another protocol");
	auto newerSection = *sectionBytes;
	newerSection.replace(newerSection.find("\"folders\": \"separate\""), 21U, "\"folders\": \"sideways\"");
	const auto refusedSection = core::decode_agent_configuration(newerSection, local);
	expect(refusedSection && refusedSection->LaunchProfiles[0].Problem == configuration_item_problem::newer_launch_profile
			   && core::plan_configuration_import(*refusedSection, here, local, { }).LaunchProfiles[0].Standing == core::import_standing::refused,
		   "a profile on its own naming something this version lacks is refused");
	auto fourSection = *sectionBytes;
	fourSection.replace(fourSection.find("\"version\": 6"), 12U, "\"version\": 4");
	expect(core::decode_agent_configuration(fourSection, local).error() == core::configuration_file_refusal::malformed, "version 4 has no launch profiles section");
	expect(core::stable_name(core::profile_settings_section::launch_profiles) == "launch_profiles" && core::profile_settings_section_count == 8U, "launch profiles are the eighth section");
}

static void test_flow_settings_versions()
{
	auto local            = prompts();
	local[0].RecoveryOnly = true;
	local[0].Override     = "Save this former edit.";
	local[1].Purpose      = "flow.enhance.writing";
	local[1].Kind         = core::prompt_kind::flow;
	local[2].RecoveryOnly = true;
	auto question         = core::local_prompt{ .Purpose = "flow.agent-tab.question", .Kind = core::prompt_kind::question };
	question.Override     = std::string(65536U, 'q');
	local.push_back(question);
	const auto bytes   = exported({ }, local, true);
	const auto current = core::decode_agent_configuration(bytes, local);
	expect(current && current->Version == 6U && current->Prompts[0].Problem == core::configuration_item_problem::unsupported_purpose && !current->Prompts[1].Problem && current->Prompts[2].Problem && !current->Prompts[3].Problem && current->Prompts[3].Prompt.Text == question.Override, "version 6 accepts flows including a full question but cannot install a retired edit");
	for (const auto version : { 3U, 4U, 5U }) {
		auto old = bytes;
		old.replace(old.find("\"version\": 6"), 12U, "\"version\": " + std::to_string(version));
		const auto decoded = core::decode_agent_configuration(old, local);
		expect(decoded && !decoded->Prompts[0].Problem && decoded->Prompts[1].Problem && !decoded->Prompts[2].Problem && decoded->Prompts[3].Problem, "older settings may contain hooks and skills but no flows");
		const auto plan = core::plan_configuration_import(*decoded, { }, local, { });
		expect(plan.Prompts[0].Default && !plan.Prompts[2].Default, "only edited text needs a recovery file");
		const auto choices = std::vector<std::size_t>{ 0U };
		const auto applied = core::apply_agent_configuration({ }, local, *decoded, { }, choices);
		expect(applied && applied->Recovered.size() == 1U && applied->Recovered[0].Text == local[0].Override && applied->Prompts == local && applied->PromptsApplied == 0U, "confirmed recovery never installs the old text");
	}
}

auto main() -> int
{
	test_flow_settings_versions();
	test_round_trip_carries_only_portable_material();
	test_file_refusals();
	test_item_problems();
	test_binding_and_checks();
	test_launcher_sandbox_travels();
	test_replace_and_identity();
	test_final_profile_limits();
	test_prompts_apply();
	test_portable_ids();
	test_import_plan();
	test_mcp_and_instructions_ride_the_agent();
	test_the_skills_setting_rides_the_agent();
	test_one_format();
	test_identity_and_repositories();
	test_theme_section();
	test_review_section();
	test_antigravity_shares();
	test_web_search_shares();
	test_launch_profiles_travel();
	std::cout << "agent-configuration-tests:pass\n";
	return EXIT_SUCCESS;
}
