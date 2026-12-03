/// \file
/// \brief RFC-BPR-0134 ([[BPR-2479]]). The launch profile renderer, its
/// catalogues and Standards, the checks on a profile, the web search
/// expectation (AC15) and the Antigravity check and standing (AC16). The
/// equivalence of each Standard with the build before RFC-BPR-0134 is
/// `application_agent_launch_equivalence`.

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
	std::cout << "launch-profile-tests:pass\n";
	return EXIT_SUCCESS;
}
