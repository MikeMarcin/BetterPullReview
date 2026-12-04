/// \file
/// \brief RFC-BPR-0134 ([[BPR-2479]]). The launch profile renderer, its
/// catalogues and Standards, the checks on a profile, the web search
/// expectation (AC15) and the Antigravity check and standing (AC16). The
/// equivalence of each Standard with the build before RFC-BPR-0134 is
/// `application_agent_launch_equivalence`. [[BPR-2481]]: an agent entry's
/// profile, its Delivery and the refusal at save (AC12, AC15).

#include "bpr/core/agent_entry.hpp"
#include "bpr/core/agent_run_policy.hpp"
#include "bpr/core/antigravity_review_scope.hpp"
#include "bpr/core/launch_profile.hpp"
#include "bpr/core/skill_delivery.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr;
	using arguments = std::vector<std::string>;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	[[nodiscard]] auto scratch_chat() -> core::launch_intent
	{
		return { .Protocol         = core::agent_protocol::claude_stream_json,
				 .ScratchFolder    = "/work/scratch",
				 .AllowedTools     = { "Write(//work/scratch/**)", "Edit(//work/scratch/**)" },
				 .DisallowedTools  = { "WebSearch,WebFetch" },
				 .McpOff           = true,
				 .Instructions     = "Be brief.",
				 .UserSettingsOnly = true };
	}

	void test_parts_and_standards_have_stable_names()
	{
		for (auto index = std::size_t{ 0U }; index < core::launch_part_count; ++index) {
			const auto part = static_cast<core::launch_part>(index);
			expect(!core::stable_name(part).empty() && core::parse_launch_part(core::stable_name(part)) == part, "every part's id reads back as the part");
		}
		expect(!core::parse_launch_part("fixed") && !core::parse_launch_part("yours"), "the entry's own arguments and the reviewer's groups are not parts");
		for (const auto standard : { core::launch_standard::claude_code, core::launch_standard::claude_launcher, core::launch_standard::codex_jsonl, core::launch_standard::codex_app_server,
									 core::launch_standard::antigravity_acp }) {
			expect(core::parse_launch_standard(core::stable_name(standard)) == standard, "every Standard's id reads back");
			expect(!core::launch_catalogue(core::protocol_of(standard)).empty(), "every Standard has a catalogue");
			expect(!core::inspect_launch_profile(core::standard_launch_profile(standard)), "every Standard passes its own checks");
		}
		expect(core::standard_for(core::agent_protocol::claude_stream_json, false) == core::launch_standard::claude_code
				   && core::standard_for(core::agent_protocol::claude_stream_json, true) == core::launch_standard::claude_launcher
				   && core::standard_for(core::agent_protocol::antigravity_acp, true) == core::launch_standard::antigravity_acp
				   && !core::standard_for(core::agent_protocol::external_terminal, false),
			   "Claude Code added as itself and a custom Claude agent start on different Standards; the plain-text harness has none");
		const auto hardening = std::ranges::count_if(core::launch_catalogue(core::agent_protocol::claude_stream_json), [](const core::launch_part_spec& aSpec) { return aSpec.Hardening; });
		expect(hardening == 1, "Claude's catalogue has one hardening part, the writing settings");
		for (const auto protocol : { core::agent_protocol::codex_jsonl_exec, core::agent_protocol::codex_app_server, core::agent_protocol::antigravity_acp }) {
			expect(std::ranges::none_of(core::launch_catalogue(protocol), [](const core::launch_part_spec& aSpec) { return aSpec.Hardening; }), "no Codex or Antigravity part is a hardening part");
		}
	}

	void test_the_renderer_writes_each_part_and_says_where_it_came_from()
	{
		const auto fixed     = arguments{ "--launcher-option" };
		const auto rendering = core::render_launch_arguments(core::standard_launch_profile(core::launch_standard::claude_code), scratch_chat(), fixed);
		const auto expected  = arguments{ "--launcher-option", "-p", "--add-dir=/work/scratch", "--allowedTools", "Write(//work/scratch/**)", "Edit(//work/scratch/**)", "--disallowedTools",
										  "WebSearch,WebFetch", "--strict-mcp-config", "--mcp-config", R"({"mcpServers":{}})", "--append-system-prompt", "Be brief.", "--input-format",
										  "stream-json", "--output-format", "stream-json", "--verbose", "--setting-sources", "user" };
		expect(rendering.Arguments == expected, "Standard writes a checkout chat run as the build before RFC-BPR-0134 did, the entry's own argument first");
		expect(rendering.Origins.size() == rendering.Arguments.size() && rendering.Origins.front().Kind == core::launch_origin::kind::fixed
				   && rendering.Origins[1] == core::launch_origin{ .Kind = core::launch_origin::kind::part, .Part = core::launch_part::print }
				   && rendering.Origins.back() == core::launch_origin{ .Kind = core::launch_origin::kind::part, .Part = core::launch_part::settings_read },
			   "each argument names the part it came from");
		expect(!core::inspect_claude_arguments(std::span{ rendering.Arguments }.subspan(1U), { .UserSettingsOnly = true, .McpOff = true, .WebSearch = core::agent_web_search::off }),
			   "the Standard rendering passes the argument checks");
	}

	void test_a_profile_changes_how_and_never_what()
	{
		auto profile    = core::standard_launch_profile(core::launch_standard::claude_launcher);
		profile.Order   = { core::launch_part::format, core::launch_part::print };
		profile.Folders = core::launch_value_form::separate;
		profile.Rules   = core::launch_list_form::commas;
		profile.Yours   = { { .After = core::launch_part::print, .Arguments = { "--workdir={workspace}" } } };
		expect(!core::inspect_launch_profile(profile), "moving parts, respelling folders, joining rules and adding an argument is a valid profile");
		const auto order = core::resolved_launch_order(profile);
		expect(order.size() == core::launch_catalogue(core::agent_protocol::claude_stream_json).size() && order[0] == core::launch_part::format && order[1] == core::launch_part::model
				   && order[2] == core::launch_part::settings_read && order[3] == core::launch_part::resume && order[4] == core::launch_part::print
				   && order[5] == core::launch_part::skills_folder
				   && order.back() == core::launch_part::instructions,
			   "parts the profile does not name keep their place after the part the Standard puts before them");
		const auto rendering = core::render_launch_arguments(profile, scratch_chat());
		const auto expected  = arguments{ "--input-format",
										  "stream-json",
										  "--output-format",
										  "stream-json",
										  "--verbose",
										  "--setting-sources",
										  "user",
										  "-p",
										  "--workdir={workspace}",
										  "--add-dir",
										  "/work/scratch",
										  "--allowedTools",
										  "Write(//work/scratch/**),Edit(//work/scratch/**)",
										  "--disallowedTools",
										  "WebSearch,WebFetch",
										  "--strict-mcp-config",
										  "--mcp-config",
										  R"({"mcpServers":{}})",
										  "--append-system-prompt",
										  "Be brief." };
		expect(rendering.Arguments == expected, "the profile's order, spellings and own arguments are how the same intent is written");
		expect(rendering.Origins[8] == core::launch_origin{ .Kind = core::launch_origin::kind::yours, .Part = core::launch_part::print }, "the reviewer's argument is marked as theirs");
		expect(!core::inspect_claude_arguments(rendering.Arguments, { .UserSettingsOnly = true, .McpOff = true, .WebSearch = core::agent_web_search::off }),
			   "a respelled rendering still passes the checks, which read meaning");

		// A required part is rendered whatever the profile says.
		auto dropped   = core::standard_launch_profile(core::launch_standard::claude_code);
		dropped.Order  = { core::launch_part::format };
		const auto all = core::render_launch_arguments(dropped, scratch_chat());
		expect(std::ranges::find(all.Arguments, "-p") != all.Arguments.end() && std::ranges::find(all.Arguments, "--strict-mcp-config") != all.Arguments.end(),
			   "an order that leaves a part out does not drop it");

		// The hardening part: a custom agent's Standard does not send it; one
		// added as itself always does.
		const auto restricted = core::launch_intent{ .Protocol = core::agent_protocol::claude_stream_json, .Restrictions = { "--tools", "" }, .WritingSettings = "{}" };
		const auto launcher   = core::render_launch_arguments(core::standard_launch_profile(core::launch_standard::claude_launcher), restricted);
		const auto itself     = core::render_launch_arguments(core::standard_launch_profile(core::launch_standard::claude_code), restricted);
		expect(std::ranges::find(launcher.Arguments, "--settings") == launcher.Arguments.end() && std::ranges::find(itself.Arguments, "--settings") != itself.Arguments.end(),
			   "Standard for a launcher does not send the writing settings; Standard does");
		auto unsent            = core::standard_launch_profile(core::launch_standard::claude_code);
		unsent.WritingSettings = false;
		expect(core::inspect_launch_profile(unsent) == core::launch_profile_problem::hardening_not_custom, "Claude Code added as itself may not drop a hardening part");
		const auto refusedRendering = core::render_launch_arguments(unsent, restricted);
		expect(std::ranges::find(refusedRendering.Arguments, "--settings") != refusedRendering.Arguments.end(), "a refused profile renders as its Standard");
	}

	void test_a_profile_cannot_say_what_it_may_not()
	{
		using problem = core::launch_profile_problem;
		auto newer    = core::standard_launch_profile(core::launch_standard::codex_jsonl);
		newer.BaseRevision += 1U;
		expect(core::inspect_launch_profile(newer) == problem::newer_revision, "a profile from a later revision is refused whole");
		auto foreign  = core::standard_launch_profile(core::launch_standard::codex_app_server);
		foreign.Order = { core::launch_part::print };
		expect(core::inspect_launch_profile(foreign) == problem::unknown_part, "a part its protocol does not have is refused");
		auto twice  = core::standard_launch_profile(core::launch_standard::codex_jsonl);
		twice.Order = { core::launch_part::model, core::launch_part::model };
		expect(core::inspect_launch_profile(twice) == problem::repeated_part, "a part named twice is refused");
		auto form    = core::standard_launch_profile(core::launch_standard::codex_jsonl);
		form.Folders = core::launch_value_form::separate;
		expect(core::inspect_launch_profile(form) == problem::form_not_offered, "a form its protocol does not offer is refused");
		auto many = core::standard_launch_profile(core::launch_standard::claude_launcher);
		for (auto group = 0; group < 5; ++group) {
			many.Yours.push_back({ .After = core::launch_part::print, .Arguments = { "--x" } });
		}
		expect(core::inspect_launch_profile(many) == problem::yours_too_large, "at most four groups of the reviewer's arguments");
		auto control  = core::standard_launch_profile(core::launch_standard::claude_launcher);
		control.Yours = { { .After = core::launch_part::print, .Arguments = { "--x\n" } } };
		expect(core::inspect_launch_profile(control) == problem::yours_too_large, "an argument with a control character is refused");
		for (const auto* const placed : { "{workspace}/x", "{bpr-skill-stage}", "--dir={pull-request}" }) {
			auto placeholder  = core::standard_launch_profile(core::launch_standard::claude_launcher);
			placeholder.Yours = { { .After = core::launch_part::print, .Arguments = { placed } } };
			expect(core::inspect_launch_profile(placeholder) == problem::placeholder, std::string{ "a placeholder not bound at the end of an argument is refused: " } + placed);
		}
		auto bound  = core::standard_launch_profile(core::launch_standard::codex_jsonl);
		bound.Yours = { { .After = core::launch_part::subcommand, .Arguments = { "--workdir={workspace}", "--tmp={scratch}" } } };
		expect(!core::inspect_launch_profile(bound), "the two host-made folders may end an argument");

		// AC15. The reviewer's arguments never widen web search.
		for (const auto& widening : { arguments{ "--allowedTools", "WebFetch" }, arguments{ "--allowed-tools=Read,WebSearch" } }) {
			auto claude  = core::standard_launch_profile(core::launch_standard::claude_launcher);
			claude.Yours = { { .After = core::launch_part::print, .Arguments = widening } };
			expect(core::inspect_launch_profile(claude) == problem::widens_web_search, "an argument allowing Claude a web tool is refused for every setting");
		}
		for (const auto& widening : { arguments{ "-c", "web_search=\"live\"" }, arguments{ "--config=tools.web_search=true" }, arguments{ "--search" } }) {
			auto codex  = core::standard_launch_profile(core::launch_standard::codex_jsonl);
			codex.Yours = { { .After = core::launch_part::subcommand, .Arguments = widening } };
			expect(core::inspect_launch_profile(codex) == problem::widens_web_search, "an argument turning Codex's web search on is refused");
		}
		auto tightening  = core::standard_launch_profile(core::launch_standard::codex_jsonl);
		tightening.Yours = { { .After = core::launch_part::subcommand, .Arguments = { "-c", "web_search=\"disabled\"" } } };
		expect(!core::inspect_launch_profile(tightening), "an argument that only tightens is accepted ([[BPR-2437]]'s stopgap)");

		// Antigravity's required options cannot be named by the reviewer.
		for (const auto* const reserved : { "--agent=other", "--gemini-dir=/tmp/x", "--app-data-dir", "--sandbox", "--include-default-customizations=true", "--cli_dir_name=x" }) {
			auto agy  = core::standard_launch_profile(core::launch_standard::antigravity_acp);
			agy.Yours = { { .After = core::launch_part::subcommand, .Arguments = { reserved } } };
			expect(core::inspect_launch_profile(agy) == problem::antigravity_option, std::string{ "the reviewer may not name Antigravity's own option " } + reserved);
		}
	}

	void test_the_claude_check_reads_the_web_search_expectation()
	{
		using web      = core::agent_web_search;
		const auto off = arguments{ "-p", "--disallowedTools", "WebSearch,WebFetch", "--verbose" };
		expect(!core::inspect_claude_arguments(off, { .WebSearch = web::off }), "Off: both web tools denied");
		expect(!core::inspect_claude_arguments(arguments{ "-p", "--disallowedTools", "*", "--verbose" }, { .WebSearch = web::off }), "Off: every tool denied");
		expect(core::inspect_claude_arguments(arguments{ "-p", "--disallowedTools", "WebFetch", "--verbose" }, { .WebSearch = web::off }) == core::claude_argument_problem::web_search_wider,
			   "Off with search not denied is refused");
		expect(core::inspect_claude_arguments(arguments{ "-p", "--allowedTools", "WebSearch", "--disallowedTools", "WebSearch,WebFetch", "--verbose" }, { .WebSearch = web::off })
				   == core::claude_argument_problem::web_search_wider,
			   "Off with search allowed is refused, wherever the allow stands");
		const auto searchOnly = arguments{ "-p", "--allowedTools", "WebSearch", "--disallowedTools", "WebFetch", "--verbose" };
		expect(!core::inspect_claude_arguments(searchOnly, { .WebSearch = web::search_only }), "Search only: search allowed, fetch denied");
		expect(core::inspect_claude_arguments(arguments{ "-p", "--allowedTools", "WebSearch", "--verbose" }, { .WebSearch = web::search_only }) == core::claude_argument_problem::web_search_wider,
			   "Search only with fetch not denied is refused");
		expect(!core::inspect_claude_arguments(arguments{ "-p", "--verbose" }, { .WebSearch = web::own }), "the agent's own configuration asks nothing of the arguments");
	}

	void test_the_codex_check_reads_the_web_search_expectation()
	{
		using web      = core::agent_web_search;
		const auto off = arguments{ "exec", "--json", "-c", "tools.web_search=false", "-c", "web_search=\"disabled\"", "-c", "features.apps=false", "-" };
		expect(!core::inspect_codex_web_search_arguments(off, web::off), "Off: both overrides");
		expect(core::inspect_codex_web_search_arguments(arguments{ "exec", "-c", "web_search=\"disabled\"" }, web::off) == core::codex_web_search_problem::tool_not_off,
			   "Off without the tool override is refused");
		expect(core::inspect_codex_web_search_arguments(arguments{ "exec", "-c", "tools.web_search=false" }, web::off) == core::codex_web_search_problem::search_not_disabled,
			   "Off without the search override is refused ([[BPR-2437]])");
		auto undone = off;
		undone.insert(undone.end() - 1, { "-c", "web_search=\"live\"" });
		expect(core::inspect_codex_web_search_arguments(undone, web::off) == core::codex_web_search_problem::search_not_disabled, "a later override undoing Off is refused");
		expect(!core::inspect_codex_web_search_arguments(arguments{ "exec", "--json", "-" }, web::own), "own asks nothing");
	}

	[[nodiscard]] auto record() -> core::antigravity_qualification
	{
		return { .Platform          = core::agent_host_platform::macos_arm64,
				 .Versions          = { "1.5.20" },
				 .LaunchArguments   = { "--include-default-customizations=false", "--sandbox", "--agent=bpr-review" },
				 .OwnSettingsFolder = true };
	}

	void test_antigravity_says_what_the_record_says_in_any_order()
	{
		using problem       = core::antigravity_argument_problem;
		constexpr auto dir  = std::string_view{ "/home/reviewer/.bpr/antigravity" };
		const auto     rec  = record();
		const auto     same = arguments{ "acp", "--gemini-dir=/home/reviewer/.bpr/antigravity", "--include-default-customizations=false", "--sandbox", "--agent=bpr-review" };
		expect(!core::inspect_antigravity_arguments(same, rec, dir), "the record's own list says what it says");
		expect(core::decide_antigravity_launch_standing(same, rec, dir, false) == core::antigravity_launch_standing::qualified, "Antigravity CLI on Standard is the qualified launch");
		expect(core::decide_antigravity_launch_standing(same, rec, dir, true) == core::antigravity_launch_standing::not_qualified_as_written,
			   "a custom agent's launch is never the program a course ran");
		const auto moved = arguments{ "acp", "--agent=bpr-review", "--mine", "--gemini-dir", "/home/reviewer/.bpr/antigravity", "--sandbox", "--include-default-customizations=false" };
		expect(!core::inspect_antigravity_arguments(moved, rec, dir), "another order and spelling, with the reviewer's own argument, still says it");
		expect(core::decide_antigravity_launch_standing(moved, rec, dir, false) == core::antigravity_launch_standing::not_qualified_as_written, "and is not qualified as written");
		expect(core::inspect_antigravity_arguments(arguments{ "--gemini-dir=/x", "acp" }, rec, dir) == problem::no_subcommand, "acp comes first after the entry's own");
		expect(core::inspect_antigravity_arguments(arguments{ "acp", "--include-default-customizations=false", "--sandbox", "--agent=bpr-review" }, rec, dir) == problem::settings_folder,
			   "a dropped settings folder is refused");
		expect(core::inspect_antigravity_arguments(arguments{ "acp", "--gemini-dir=relative", "--include-default-customizations=false", "--sandbox", "--agent=bpr-review" }, rec, "relative")
				   == problem::settings_folder,
			   "a relative folder is refused ([[BPR-2429]])");
		expect(core::inspect_antigravity_arguments(arguments{ "acp", "--gemini-dir=/home/reviewer/.bpr/antigravity", "--app-data-dir=/tmp", "--include-default-customizations=false", "--sandbox",
															  "--agent=bpr-review" },
												   rec, dir)
				   == problem::settings_folder,
			   "another folder option is refused");
		expect(core::inspect_antigravity_arguments(arguments{ "acp", "--gemini-dir=/home/reviewer/.bpr/antigravity", "--include-default-customizations=false", "--agent=bpr-review" }, rec, dir)
				   == problem::record_option,
			   "a dropped restriction is refused");
		expect(core::inspect_antigravity_arguments(arguments{ "acp", "--gemini-dir=/home/reviewer/.bpr/antigravity", "--include-default-customizations=false", "--sandbox", "--sandbox",
															  "--agent=bpr-review" },
												   rec, dir)
				   == problem::record_option,
			   "a repeated restriction is refused");
		expect(core::inspect_antigravity_arguments(arguments{ "acp", "--gemini-dir=/home/reviewer/.bpr/antigravity", "--include-default-customizations=true", "--sandbox", "--agent=bpr-review" },
												   rec, dir)
				   == problem::contradicts,
			   "a restriction's opposite is refused");
		expect(core::inspect_antigravity_arguments(arguments{ "acp", "--gemini-dir=/home/reviewer/.bpr/antigravity", "--include-default-customizations=false", "--sandbox", "--agent=default" },
												   rec, dir)
				   == problem::contradicts,
			   "another agent is refused ([[BPR-2431]])");
	}

	void test_a_rendered_antigravity_launch_is_the_record_in_its_order()
	{
		const auto rec       = record();
		const auto intent    = core::launch_intent{ .Protocol       = core::agent_protocol::antigravity_acp,
													.Restrictions   = { "--include-default-customizations=false", "--sandbox" },
													.SettingsFolder = "/home/reviewer/.bpr/antigravity",
													.ReviewAgent    = { "--agent=bpr-review" } };
		const auto rendering = core::render_launch_arguments(core::standard_launch_profile(core::launch_standard::antigravity_acp), intent);
		expect(core::decide_antigravity_launch_standing(rendering.Arguments, rec, "/home/reviewer/.bpr/antigravity", false) == core::antigravity_launch_standing::qualified,
			   "Standard (Antigravity ACP) renders the qualified launch");
		auto moved           = core::standard_launch_profile(core::launch_standard::antigravity_acp);
		moved.Order          = { core::launch_part::subcommand, core::launch_part::review_agent, core::launch_part::settings_folder };
		const auto reordered = core::render_launch_arguments(moved, intent);
		expect(!core::inspect_antigravity_arguments(reordered.Arguments, rec, "/home/reviewer/.bpr/antigravity")
				   && core::decide_antigravity_launch_standing(reordered.Arguments, rec, "/home/reviewer/.bpr/antigravity", false) == core::antigravity_launch_standing::not_qualified_as_written,
			   "the review agent moved first still says what the record says, and is not qualified as written");
	}

	void test_toml_strings_escape_what_toml_requires()
	{
		expect(core::toml_basic_string("a\"b\\c\n\x7F") == "\"a\\\"b\\\\c\\u000A\\u007F\"", "a quote, a backslash and control characters are escaped");
	}

	[[nodiscard]] auto custom_claude() -> core::agent_entry
	{
		return { .Id = 1U, .Name = "Work Claude", .Protocol = core::agent_protocol::claude_stream_json, .Program = "/opt/tools/launcher", .Arguments = { "--profile", "work" } };
	}

	/// [[BPR-2481]], AC12. A carried-over entry is on its Standard, with its
	/// Instructions and Skills as the profile's Delivery.
	void test_an_entry_launches_on_its_standard_with_its_delivery()
	{
		auto popular = core::preset_agent_entry(core::setup_agent::claude_code, core::codex_protocol_choice::app_server, { });
		expect(!popular.Launch && core::entry_launch_profile(popular) == core::standard_launch_profile(core::launch_standard::claude_code),
			   "Claude Code added as itself, with the system prompt and native skills, is on Standard and differs in nothing");
		expect(!core::launch_profile_differs(*core::entry_launch_profile(popular)), "and is stored as no row");
		const auto custom = custom_claude();
		expect(core::entry_launch_profile(custom) == core::standard_launch_profile(core::launch_standard::claude_launcher), "a custom Claude agent is on Standard for a launcher");
		auto message         = custom;
		message.Instructions = core::agent_instruction_delivery::message;
		message.Skills       = core::skill_delivery::copy;
		const auto delivered = core::entry_launch_profile(message);
		expect(delivered && delivered->Instructions == core::agent_instruction_delivery::message && delivered->Skills == core::skill_delivery::copy && core::launch_profile_differs(*delivered),
			   "Instructions in the message and copied skills are the profile's Delivery, and differ from Standard");
		auto harness     = custom;
		harness.Protocol = core::agent_protocol::external_terminal;
		expect(!core::entry_launch_profile(harness), "the plain-text harness has no profile");
		auto codex     = custom;
		codex.Protocol = core::agent_protocol::codex_jsonl_exec;
		expect(core::entry_launch_profile(codex)->Base == core::launch_standard::codex_jsonl, "a Codex entry is on Standard (Codex JSONL)");
	}

	/// [[BPR-2481]]. What differs from a Standard, and what does not.
	void test_a_profile_differs_only_in_what_it_changes()
	{
		auto same            = core::standard_launch_profile(core::launch_standard::claude_launcher);
		same.Order           = core::resolved_launch_order(same);
		same.Rules           = core::launch_list_form::one_per_argument;
		same.WritingSettings = false;
		same.Folders         = core::launch_value_form::joined;
		same.BaseRevision    = 0U;
		expect(!core::launch_profile_differs(same), "the Standard's own order, forms and sending, written out, differ in nothing");
		expect(core::launch_profile_differences(same) == core::launch_profile{ .Base = core::launch_standard::claude_launcher, .BaseRevision = 0U }, "and come out as no difference");
		auto moved  = same;
		moved.Order = { core::launch_part::settings_read, core::launch_part::print };
		expect(core::launch_profile_differs(moved), "a part moved differs");
		auto commas  = same;
		commas.Rules = core::launch_list_form::commas;
		expect(core::launch_profile_differs(commas), "rules joined by commas differ");
	}

	/// [[BPR-2481]], AC15. A profile is saved only when the core takes it.
	void test_an_entry_with_a_profile_the_core_refuses_cannot_be_saved()
	{
		auto entry   = custom_claude();
		entry.Launch = core::launch_profile{ .Base = core::launch_standard::claude_launcher, .Rules = core::launch_list_form::commas };
		expect(!core::inspect_agent_entry(entry), "a custom agent whose rules are joined by commas can be saved");
		auto widening   = entry;
		widening.Launch = core::launch_profile{ .Base = core::launch_standard::claude_launcher, .Yours = { { .After = core::launch_part::model, .Arguments = { "--allowedTools", "WebFetch" } } } };
		expect(core::inspect_agent_entry(widening) == core::agent_entry_refusal::invalid_launch_profile, "AC15: an argument of the reviewer's that allows a web tool is refused at save");
		auto elsewhere   = entry;
		elsewhere.Launch = core::launch_profile{ .Base = core::launch_standard::claude_code, .Rules = core::launch_list_form::commas };
		expect(core::inspect_agent_entry(elsewhere) == core::agent_entry_refusal::invalid_launch_profile, "a profile on another Standard than the entry's is refused");
		auto twice                 = entry;
		twice.Launch->Instructions = core::agent_instruction_delivery::message;
		expect(core::inspect_agent_entry(twice) == core::agent_entry_refusal::invalid_launch_profile, "Delivery is held once, in the entry's settings");
		auto popular   = core::preset_agent_entry(core::setup_agent::claude_code, core::codex_protocol_choice::app_server, { });
		popular.Launch = core::launch_profile{ .Base = core::launch_standard::claude_code, .WritingSettings = false };
		expect(core::inspect_agent_entry(popular) == core::agent_entry_refusal::invalid_launch_profile, "decision 6: Claude Code added as itself always sends the writing settings");
		expect(core::describe(core::agent_entry_refusal::invalid_launch_profile).find("launch options") != std::string_view::npos
				   && core::stable_name(core::agent_entry_refusal::invalid_launch_profile) == "invalid_launch_profile",
			   "the refusal is named and said");
	}

	/// [[BPR-2481]]. An edit that changes the protocol or the kind keeps
	/// the profile to what the entry may launch with.
	void test_an_edit_fits_the_profile_to_the_entry()
	{
		auto entry     = custom_claude();
		entry.Launch   = core::launch_profile{ .Base = core::launch_standard::claude_launcher, .Rules = core::launch_list_form::commas, .WritingSettings = true };
		auto codex     = entry;
		codex.Protocol = core::agent_protocol::codex_jsonl_exec;
		expect(!core::fit_entry_launch(codex).Launch, "a profile of another protocol is dropped");
		auto popular   = entry;
		popular.Preset = core::setup_agent::claude_code;
		const auto fit = core::fit_entry_launch(popular);
		expect(fit.Launch && fit.Launch->Base == core::launch_standard::claude_code && fit.Launch->Rules == core::launch_list_form::commas && !fit.Launch->WritingSettings && !core::inspect_agent_entry(fit),
			   "the same protocol moves to the entry's Standard, keeping its forms");
		auto plain   = entry;
		plain.Launch = core::launch_profile{ .Base = core::launch_standard::claude_launcher, .Instructions = core::agent_instruction_delivery::message };
		expect(!core::fit_entry_launch(plain).Launch, "a profile left saying nothing is none");
	}
	/// [[BPR-2483]]. The subcommand stays first and Codex's `-` last, so a
	/// drag in the editor cannot move them.
	void test_a_pinned_part_stays_where_it_is()
	{
		expect(core::launch_part_pinned(core::agent_protocol::codex_jsonl_exec, core::launch_part::subcommand) == core::launch_pin::first
				   && core::launch_part_pinned(core::agent_protocol::codex_jsonl_exec, core::launch_part::stdin_marker) == core::launch_pin::last
				   && core::launch_part_pinned(core::agent_protocol::antigravity_acp, core::launch_part::subcommand) == core::launch_pin::first
				   && core::launch_part_pinned(core::agent_protocol::claude_stream_json, core::launch_part::print) == core::launch_pin::none,
			   "the subcommand and Codex's - are pinned; Claude's parts are not");
		auto codex  = core::standard_launch_profile(core::launch_standard::codex_jsonl);
		codex.Order = { core::launch_part::work_folder, core::launch_part::subcommand };
		expect(core::inspect_launch_profile(codex) == core::launch_profile_problem::pinned_part, "the subcommand moved after another part is refused");
		codex.Order = { core::launch_part::subcommand, core::launch_part::stdin_marker, core::launch_part::work_folder };
		expect(core::inspect_launch_profile(codex) == core::launch_profile_problem::pinned_part, "a part after - is refused");
		codex.Order = { };
		codex.Yours = { { .After = core::launch_part::stdin_marker, .Arguments = { "--late" } } };
		expect(core::inspect_launch_profile(codex) == core::launch_profile_problem::pinned_part, "the reviewer's arguments after - are refused");
		auto agy  = core::standard_launch_profile(core::launch_standard::antigravity_acp);
		agy.Order = { core::launch_part::subcommand, core::launch_part::review_agent, core::launch_part::restrictions, core::launch_part::settings_folder };
		expect(!core::inspect_launch_profile(agy), "Antigravity's parts move freely after acp");
	}

	/// [[BPR-2484]], AC07. Each check is marked on its own; after the first
	/// failure the rest are not reached, and the remedy is one the profile
	/// has not taken.
	void test_the_test_table_marks_each_check()
	{
		using stop        = core::launch_test_observation::stop;
		using mark        = core::launch_test_mark;
		const auto claude = core::standard_launch_profile(core::launch_standard::claude_launcher);
		const auto good   = core::decide_launch_test({ .SkillsAsked = true, .MarkerSeen = true, .NonceSeen = true }, claude);
		expect(good.passed() && std::ranges::count(good.Marks, mark::passed) == std::ssize(good.Marks) - 1 && good.Marks[4] == mark::not_reached && good.Remedy == core::launch_remedy::none,
			   "every check passes; Restrictions, Antigravity's, is a dash");
		auto separate    = claude;
		separate.Folders = core::launch_value_form::separate;
		const auto moved = core::decide_launch_test({ .Stopped = stop::wrong_folder, .LaunchFolder = true, .SkillsAsked = true }, separate);
		expect(moved.FirstFailure == core::launch_test_check::folder && moved.Marks[0] == mark::passed && moved.Marks[1] == mark::passed && moved.Marks[2] == mark::failed
				   && moved.Marks[3] == mark::not_reached && moved.Marks[5] == mark::not_reached && moved.Remedy == core::launch_remedy::write_folders_joined,
			   "BPR-2467: started in another folder fails Folder, offers folders joined, and reaches nothing after it");
		expect(core::decide_launch_test({ .Stopped = stop::wrong_folder }, claude).Remedy == core::launch_remedy::workspace_option, "joined already: the reviewer's own {workspace} option");
		auto late  = claude;
		late.Order = { core::launch_part::model, core::launch_part::print };
		expect(core::decide_launch_test({ .Stopped = stop::not_signed_in }, late).Remedy == core::launch_remedy::print_first, "not signed in with print mode late: print mode first");
		expect(core::decide_launch_test({ .Stopped = stop::not_signed_in }, claude).Remedy == core::launch_remedy::none, "print mode already first: nothing on Launch Options");
		const auto unasked = core::decide_launch_test({ .MarkerSeen = true, .NonceSeen = true }, core::standard_launch_profile(core::launch_standard::codex_jsonl));
		expect(unasked.passed() && unasked.Marks[3] == mark::not_reached, "an agent that cannot load skills is not asked: a dash, not a failure");
		const auto marker = core::decide_launch_test({ .SkillsAsked = true, .NonceSeen = true }, claude);
		expect(marker.FirstFailure == core::launch_test_check::instructions && marker.Remedy == core::launch_remedy::instructions_in_message && marker.Marks[6] == mark::not_reached,
			   "BPR-2140: the marker missing fails Instructions and offers them in the message");
		const auto nonce = core::decide_launch_test({ .SkillsAsked = true, .MarkerSeen = true }, claude);
		expect(nonce.FirstFailure == core::launch_test_check::question && nonce.Remedy == core::launch_remedy::rules_joined, "BPR-2142: the nonce missing offers rules joined");
		const auto dead = core::decide_launch_test({ .Stopped = stop::did_not_start }, claude);
		expect(dead.Marks[0] == mark::failed && dead.Remedy == core::launch_remedy::none, "did not start: Starts fails with no setting to offer");
		const auto kept = core::launch_test_record{ .Profile = claude, .Version = "2.1.322", .TestedAt = 1, .Passed = true };
		expect(core::launch_test_version_changed(kept, "2.1.330") && !core::launch_test_version_changed(kept, "2.1.322") && !core::launch_test_version_changed(kept, ""),
			   "a later run's other version is news; the same or none is not");
		expect(core::launch_test_most_requests == 1U, "one short request, stated before the press");
	}

	/// [[BPR-2485]], AC09 and AC10. The remedies table: each failure the
	/// RFC names maps to its ordered edits, an edit is offered only when it
	/// changes what the profile writes and passes the profile check, a
	/// capability is only pointed at, and a failure with no shape remedy
	/// offers nothing.
	void test_the_remedies_table()
	{
		using failure          = core::launch_failure;
		using remedy           = core::launch_remedy;
		const auto launcher    = core::standard_launch_profile(core::launch_standard::claude_launcher);
		const auto claudeCode  = core::standard_launch_profile(core::launch_standard::claude_code);
		const auto codex       = core::standard_launch_profile(core::launch_standard::codex_jsonl);
		const auto antigravity = core::standard_launch_profile(core::launch_standard::antigravity_acp);
		auto       separate    = launcher;
		separate.Folders       = core::launch_value_form::separate;
		expect(core::launch_remedies(failure::started_in_launch_folder, separate, true) == std::vector{ remedy::write_folders_joined, remedy::folders_last, remedy::workspace_option },
			   "BPR-2467: started in a folder it was given: folders joined, then folders last, then the reviewer's own option");
		expect(core::launch_remedies(failure::started_in_launch_folder, launcher, true) == std::vector{ remedy::folders_last, remedy::workspace_option }, "joined already: folders last is what is left");
		expect(core::launch_remedies(failure::started_elsewhere, launcher, true) == std::vector{ remedy::workspace_option }, "BPR-2440: another folder has no one-press fix");
		auto late  = launcher;
		late.Order = { core::launch_part::model, core::launch_part::print };
		expect(core::launch_remedies(failure::not_signed_in, late, true) == std::vector{ remedy::print_first }, "BPR-2306: print mode first");
		auto sends            = launcher;
		sends.WritingSettings = true;
		expect(core::launch_remedies(failure::not_signed_in, sends, true) == std::vector{ remedy::writing_settings_not_sent }, "BPR-2259: a custom agent stops sending the writing settings");
		expect(core::launch_remedies(failure::not_signed_in, claudeCode, false).empty(), "Claude Code added as itself on its Standard: no shape remedy, no Fix");
		expect(core::launch_remedies(failure::skills_not_loaded, launcher, true) == std::vector{ remedy::skills_copied }, "BPR-2463: skills copied");
		expect(core::launch_remedies(failure::instructions_missing, codex, false) == std::vector{ remedy::instructions_in_message }, "BPR-2305: instructions in the message");
		expect(core::launch_remedies(failure::question_missing, launcher, true) == std::vector{ remedy::rules_joined, remedy::rules_before_print }, "BPR-2142: rules joined, then before print mode");
		expect(core::launch_remedies(failure::work_folder_refused, codex, false) == std::vector{ remedy::work_folder_joined }, "BPR-2441: --cd=PATH");
		expect(core::launch_remedies(failure::started_elsewhere, codex, false) == std::vector{ remedy::work_folder_joined, remedy::workspace_option }, "Codex in another folder: --cd=PATH first");
		expect(core::launch_remedies(failure::granted_write_failed, codex, true) == std::vector{ remedy::rely_on_launcher_sandbox } && core::launch_remedies(failure::granted_write_failed, codex, false).empty(),
			   "BPR-2307: a pointer to the launcher's sandbox, for a custom Codex agent only");
		expect(core::launch_remedies(failure::tool_refused, launcher, true) == std::vector{ remedy::strict_run_checks } && core::launch_remedies(failure::tool_refused, claudeCode, false).empty(),
			   "BPR-1912: a pointer to Strict run checks, for a custom agent only");
		expect(core::launch_remedies(failure::skills_not_loaded, antigravity, false).empty() && core::launch_remedies(failure::not_signed_in, antigravity, false).empty(), "Antigravity's rows are its check at start");
		// Each edit is the value the editor makes, and passes its check.
		const auto joined = core::apply_launch_remedy(separate, remedy::write_folders_joined);
		expect(joined && joined->Folders == core::launch_value_form::joined && !core::inspect_launch_profile(*joined), "folders joined is the editor's value");
		const auto last  = core::apply_launch_remedy(launcher, remedy::folders_last);
		const auto order = core::resolved_launch_order(*last);
		expect(order.at(order.size() - 3U) == core::launch_part::skills_folder && order.at(order.size() - 2U) == core::launch_part::scratch_folder && order.back() == core::launch_part::resume,
			   "folders last stand before a resumed session");
		const auto first = core::apply_launch_remedy(late, remedy::print_first);
		expect(first && core::resolved_launch_order(*first).front() == core::launch_part::print, "print mode first");
		const auto before = core::apply_launch_remedy(launcher, remedy::rules_before_print);
		const auto rules  = core::resolved_launch_order(*before);
		expect(std::ranges::find(rules, core::launch_part::tool_rules) < std::ranges::find(rules, core::launch_part::print), "the rules before print mode");
		expect(!core::apply_launch_remedy(claudeCode, remedy::writing_settings_not_sent), "an agent added as itself cannot not send a hardening part");
		expect(!core::apply_launch_remedy(launcher, remedy::strict_run_checks) && !core::launch_remedy_edits(remedy::rely_on_launcher_sandbox), "a capability is never applied by a press");
		for (auto index = std::size_t{ 0U }; index < core::launch_remedy_count; ++index) {
			const auto value = static_cast<remedy>(index);
			expect(core::parse_launch_remedy(core::stable_name(value)) == value, "every remedy's stable name reads back");
		}
	}

	/// [[BPR-2495]]. Antigravity's rows of the remedies table and Test this
	/// agent's Restrictions column: a start that did not use the folder
	/// offers the folder first after `acp`, one that did not load the agent
	/// the agent last, each only when the profile has not already made it;
	/// settings that did not apply offer nothing. The check at start is a
	/// column of its own, a dash for every other agent.
	void test_antigravity_remedies_and_the_restrictions_check()
	{
		using failure          = core::launch_failure;
		using remedy           = core::launch_remedy;
		using stop             = core::launch_test_observation::stop;
		using mark             = core::launch_test_mark;
		const auto antigravity = core::standard_launch_profile(core::launch_standard::antigravity_acp);
		expect(core::launch_remedies(failure::antigravity_folder_not_used, antigravity, true).empty() && core::launch_remedies(failure::antigravity_agent_not_loaded, antigravity, true).empty(),
			   "on Standard the folder is first after acp and the agent last: nothing left to offer");
		expect(core::launch_remedies(failure::antigravity_settings_not_applied, antigravity, true).empty(), "settings that did not apply are not an edit");
		auto late  = antigravity;
		late.Order = { core::launch_part::subcommand, core::launch_part::restrictions, core::launch_part::review_agent, core::launch_part::settings_folder };
		expect(core::launch_remedies(failure::antigravity_folder_not_used, late, true) == std::vector{ remedy::settings_folder_first }, "BPR-2429: the folder first after acp");
		expect(core::launch_remedies(failure::antigravity_agent_not_loaded, late, true) == std::vector{ remedy::review_agent_last }, "BPR-2431: the agent last");
		const auto first = core::apply_launch_remedy(late, remedy::settings_folder_first);
		expect(first && core::resolved_launch_order(*first) == std::vector{ core::launch_part::subcommand, core::launch_part::settings_folder, core::launch_part::restrictions, core::launch_part::review_agent },
			   "the folder moves directly after acp, the rest keep their order");
		expect(!core::inspect_launch_profile(*first) && core::launch_profile_differences(*first) == core::launch_profile_differences(antigravity), "and the result is Standard again");
		const auto last = core::apply_launch_remedy(late, remedy::review_agent_last);
		expect(last && core::resolved_launch_order(*last).back() == core::launch_part::review_agent, "the agent moves last");
		expect(!core::apply_launch_remedy(core::standard_launch_profile(core::launch_standard::claude_launcher), remedy::settings_folder_first)
				   && !core::apply_launch_remedy(core::standard_launch_profile(core::launch_standard::codex_jsonl), remedy::review_agent_last),
			   "the moves are Antigravity's only");
		expect(core::launch_failure_of_start_refusal(core::antigravity_start_refusal::folder_not_used) == failure::antigravity_folder_not_used
				   && core::launch_failure_of_start_refusal(core::antigravity_start_refusal::agent_not_loaded) == failure::antigravity_agent_not_loaded
				   && core::launch_failure_of_start_refusal(core::antigravity_start_refusal::settings_not_loaded) == failure::antigravity_settings_not_applied
				   && core::launch_failure_of_start_refusal(core::antigravity_start_refusal::auto_mode) == failure::antigravity_settings_not_applied,
			   "each fact of the check at start reads as the table's fact");

		const auto restrictions = static_cast<std::size_t>(core::launch_test_check::restrictions);
		const auto passed       = core::decide_launch_test({ .RestrictionsAsked = true, .FolderAsked = false, .MarkerSeen = true, .NonceSeen = true }, antigravity);
		expect(passed.passed() && passed.Marks[restrictions] == mark::passed && passed.Marks[2] == mark::not_reached && passed.Marks[3] == mark::not_reached,
			   "Antigravity passes Restrictions; its folder and skills are not asked, dashes");
		const auto refused = core::decide_launch_test({ .Stopped = stop::start_refused, .RestrictionsAsked = true, .FolderAsked = false, .StartRefusal = core::antigravity_start_refusal::folder_not_used }, late);
		expect(refused.FirstFailure == core::launch_test_check::restrictions && refused.Remedy == remedy::settings_folder_first && refused.Marks[restrictions + 1U] == mark::not_reached,
			   "a start the check refused fails Restrictions, names the move, and nothing after it is reached");
		const auto standard = core::decide_launch_test({ .Stopped = stop::start_refused, .RestrictionsAsked = true, .FolderAsked = false, .StartRefusal = core::antigravity_start_refusal::auto_mode }, antigravity);
		expect(standard.FirstFailure == core::launch_test_check::restrictions && standard.Remedy == remedy::none, "auto mode: no edit");
		const auto claude = core::decide_launch_test({ .SkillsAsked = true, .MarkerSeen = true, .NonceSeen = true }, core::standard_launch_profile(core::launch_standard::claude_launcher));
		expect(claude.passed() && claude.Marks[restrictions] == mark::not_reached, "another agent's Restrictions is a dash");
		expect(core::stable_name(core::launch_test_check::restrictions) == "restrictions" && core::stable_name(remedy::settings_folder_first) == "settings-folder-first"
				   && core::stable_name(remedy::review_agent_last) == "review-agent-last" && core::stable_name(failure::antigravity_folder_not_used) == "antigravity-folder-not-used",
			   "the new names are stable");
	}
} // namespace

auto main() -> int
{
	test_parts_and_standards_have_stable_names();
	test_the_renderer_writes_each_part_and_says_where_it_came_from();
	test_a_profile_changes_how_and_never_what();
	test_a_profile_cannot_say_what_it_may_not();
	test_the_claude_check_reads_the_web_search_expectation();
	test_the_codex_check_reads_the_web_search_expectation();
	test_antigravity_says_what_the_record_says_in_any_order();
	test_a_rendered_antigravity_launch_is_the_record_in_its_order();
	test_toml_strings_escape_what_toml_requires();
	test_an_entry_launches_on_its_standard_with_its_delivery();
	test_a_profile_differs_only_in_what_it_changes();
	test_an_entry_with_a_profile_the_core_refuses_cannot_be_saved();
	test_an_edit_fits_the_profile_to_the_entry();
	test_a_pinned_part_stays_where_it_is();
	test_the_test_table_marks_each_check();
	test_the_remedies_table();
	test_antigravity_remedies_and_the_restrictions_check();
	std::cout << "launch-profile-tests:pass\n";
	return EXIT_SUCCESS;
}
