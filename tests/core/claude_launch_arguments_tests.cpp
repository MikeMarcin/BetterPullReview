/// \file
/// \brief [[BPR-2304]]. The rules a Claude stream-JSON launch's own
/// arguments keep, as the owner's harness audits established them.

#include "bpr/core/agent_run_policy.hpp"
#include "bpr/core/skill_delivery.hpp"

#include <cstdlib>
#include <iostream>
#include <optional>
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

	[[nodiscard]] auto problem_of(const arguments& aArguments, const core::claude_argument_expectation aExpected = { }) -> std::optional<core::claude_argument_problem>
	{
		return core::inspect_claude_arguments(aArguments, aExpected);
	}

	/// The shape the audit recommends, less the prompt, which rides stdin.
	[[nodiscard]] auto isolated() -> arguments
	{
		return { "-p", "--append-system-prompt", "Answer briefly.", "--setting-sources", "user", "--mcp-config", std::string{ core::claude_empty_mcp_configuration }, "--strict-mcp-config", "--input-format",
				 "stream-json", "--output-format", "stream-json", "--verbose" };
	}

	void test_the_recommended_shape_passes()
	{
		expect(!problem_of(isolated(), { .UserSettingsOnly = true, .McpOff = true }), "the isolated shape keeps every rule");
		expect(!problem_of({ "-p", "--input-format", "stream-json", "--output-format", "stream-json", "--verbose" }), "a plain run with nothing expected passes");
		expect(!problem_of({ "--print", "--verbose" }), "--print is print mode too");
		expect(problem_of({ "--input-format", "stream-json", "--verbose" }) == core::claude_argument_problem::no_print_mode, "a launch with no -p would be interactive");
	}

	void test_instructions_are_never_given_as_a_file()
	{
		for (const auto& file : { arguments{ "--append-system-prompt-file", "/tmp/rules.md", "-p" }, arguments{ "--append-system-prompt-file=/tmp/rules.md", "-p" }, arguments{ "--system-prompt-file", "/tmp/rules.md", "-p" } }) {
			expect(problem_of(file) == core::claude_argument_problem::instructions_file, "the file form, which a wrapper drops, is refused: " + file.front());
		}
		expect(!problem_of({ "--append-system-prompt", "rules", "-p" }), "the inline form passes");
	}

	/// RFC-BPR-0104 AC11, amended 2026-11-19: the owner's harness audit
	/// found the order makes no difference, so only being closed counts.
	void test_several_valued_options_are_closed_wherever_they_stand()
	{
		for (const auto& option : core::claude_variadic_options) {
			const auto name = std::string{ option };
			expect(!problem_of({ name, "a", "b", "--verbose", "-p" }), "followed by another option before -p: " + name);
			expect(!problem_of({ name, "a", "-p" }), "closed by -p itself: " + name);
			expect(!problem_of({ "-p", name, "a", "--verbose" }), "closed after -p (RFC-BPR-0104 AC11, amended 2026-11-19): " + name);
			expect(!problem_of({ "-p", name + "=a", "--verbose" }), "the = spelling closed after -p: " + name);
			expect(problem_of({ "-p", name, "a" }) == core::claude_argument_problem::open_variadic, "left open after -p, it would take the prompt: " + name);
			expect(problem_of({ "-p", name }) == core::claude_argument_problem::open_variadic, "left open with no value yet: " + name);
			expect(problem_of({ "-p", name + "=a" }) == core::claude_argument_problem::open_variadic, "the = spelling left open too: " + name);
			expect(problem_of({ "-p", "--verbose", name, "a", "b" }) == core::claude_argument_problem::open_variadic, "the last option given is the open one: " + name);
		}
		expect(!problem_of({ "-p", "--file-limit", "3" }), "an option that only starts like one is not it");
	}

	void test_a_scoped_write_carries_its_edit_rule()
	{
		const auto write = std::string{ "Write(//tmp/scratch/**)" };
		const auto edit  = std::string{ "Edit(//tmp/scratch/**)" };
		expect(problem_of({ "--allowedTools", write, "-p" }) == core::claude_argument_problem::write_rule_without_edit, "a Write rule alone writes nothing");
		expect(problem_of({ "--allowedTools", write, "Edit(//tmp/other/**)", "-p" }) == core::claude_argument_problem::write_rule_without_edit, "the Edit rule names the same path");
		expect(!problem_of({ "--allowedTools", write, edit, "Bash(python3 /tmp/scratch/*)", "-p" }), "Write beside its Edit passes");
		expect(!problem_of({ "--allowedTools", edit, "-p" }), "Edit alone is the rule that works");
		expect(!problem_of({ "--allowed-tools", write + "," + edit, "-p" }), "comma-separated rules in one value, the other spelling");
		expect(!problem_of({ "--allowedTools", "Edit(//tmp/a b/**) Write(//tmp/a b/**)", "-p" }), "a space inside a rule's parentheses does not split it");
		expect(!problem_of({ "--allowedTools", edit, "--allowedTools", write, "-p" }), "rules from every --allowedTools count together");
		expect(!problem_of({ "--disallowedTools", "Write", "-p" }), "a denial needs no Edit rule");
	}

	void test_only_the_users_settings_load()
	{
		expect(problem_of({ "-p", "--setting-sources", "user,project" }) == core::claude_argument_problem::project_settings, "the working folder's settings never load");
		expect(problem_of({ "-p", "--setting-sources=local" }) == core::claude_argument_problem::project_settings, "the = spelling too");
		expect(!problem_of({ "-p", "--setting-sources", "user" }, { .UserSettingsOnly = true }), "user only passes");
		expect(problem_of({ "-p" }, { .UserSettingsOnly = true }) == core::claude_argument_problem::settings_not_user_only, "a checkout's run that names no source would read the project's");
		expect(problem_of({ "-p", "--setting-sources", "" }, { .UserSettingsOnly = true }) == core::claude_argument_problem::settings_not_user_only, "no source at all loses the user's sign-in");
		expect(!problem_of({ "-p" }), "the reviewer's own folder reads its settings");
	}

	void test_mcp_off_is_strict_and_empty()
	{
		const auto empty = std::string{ core::claude_empty_mcp_configuration };
		expect(!problem_of({ "--strict-mcp-config", "--mcp-config", empty, "-p" }, { .McpOff = true }), "strict and empty passes");
		expect(problem_of({ "--mcp-config", empty, "-p" }, { .McpOff = true }) == core::claude_argument_problem::mcp_not_off, "without --strict-mcp-config the agent's own servers still load");
		expect(problem_of({ "--strict-mcp-config", "-p" }, { .McpOff = true }) == core::claude_argument_problem::mcp_not_off, "strict needs the empty configuration named");
		expect(problem_of({ "--strict-mcp-config", "--mcp-config", empty, R"({"mcpServers":{"x":{}}})", "-p" }, { .McpOff = true }) == core::claude_argument_problem::mcp_not_off, "no other configuration rides along");
		expect(!problem_of({ "-p" }), "with the agent's own servers nothing is expected");
	}

	/// [[BPR-2463]]. Named skills load from the one staged folder, by the
	/// command that leads the request; never through the Skill tool.
	void test_skills_load_only_from_the_staged_folder()
	{
		const auto stage = std::string{ core::skill_stage_placeholder };
		const auto run   = arguments{ "-p", "--add-dir", stage, "--plugin-dir", stage, "--tools", "Read,Grep,Glob,Bash", "--allowedTools", "Read", "Grep", "--verbose" };
		expect(!problem_of(run, { .SkillStage = true }), "the staged folder as the one plugin, readable, passes");
		for (const auto& given : { arguments{ "-p", "--tools", "Read,Skill", "--verbose" }, arguments{ "-p", "--allowedTools", "Read", "Skill", "--verbose" },
								   arguments{ "-p", "--allowedTools", "Skill(bpr-skills:technical-writer)", "--verbose" }, arguments{ "-p", "--allowed-tools=Read,Skill(x)", "--verbose" } }) {
			expect(problem_of(given) == core::claude_argument_problem::skill_tool, "no launch gives the Skill tool or allows it: " + given[2]);
		}
		expect(!problem_of({ "-p", "--disallowedTools", "Skill", "--verbose" }), "denying it is no problem");
		expect(problem_of({ "-p", "--plugin-dir", stage, "--add-dir", stage, "--verbose" }) == core::claude_argument_problem::plugin_source, "a plugin folder where nothing is staged is refused");
		expect(problem_of({ "-p", "--plugin-dir=/tmp/other", "--verbose" }) == core::claude_argument_problem::plugin_source, "in the = spelling too");
		expect(problem_of({ "-p", "--plugin-url", "https://example.invalid/p.zip", "--verbose" }, { .SkillStage = true }) == core::claude_argument_problem::plugin_source, "a plugin is never fetched");
		expect(problem_of({ "-p", "--add-dir", "/tmp/other", "--plugin-dir", "/tmp/other", "--verbose" }, { .SkillStage = true }) == core::claude_argument_problem::plugin_source,
			   "only the folder the adapter stages may be the plugin");
		expect(problem_of({ "-p", "--add-dir", stage, "--plugin-dir", stage, "--plugin-dir", stage, "--verbose" }, { .SkillStage = true }) == core::claude_argument_problem::plugin_source, "and only once");
		expect(problem_of({ "-p", "--plugin-dir", stage, "--verbose" }, { .SkillStage = true }) == core::claude_argument_problem::plugin_source, "the file tools are given the staged folder");
		expect(problem_of({ "-p", "--verbose" }, { .SkillStage = true }) == core::claude_argument_problem::plugin_source, "a staged run names its folder");
		auto silenced = run;
		silenced.insert(silenced.end() - 1, "--disable-slash-commands");
		expect(problem_of(silenced, { .SkillStage = true }) == core::claude_argument_problem::slash_commands, "with slash commands off the leading command could not load the skills");
		// [[BPR-2467]]. The launch gives each folder as one argument, the
		// staged folder included.
		const auto joined = arguments{ "-p", "--add-dir=" + stage, "--plugin-dir=" + stage, "--tools", "Read,Grep,Glob,Bash", "--allowedTools", "Read", "Grep", "--verbose" };
		expect(!problem_of(joined, { .SkillStage = true }), "the staged folder in the = spelling, readable, passes");
		expect(!problem_of({ "-p", "--add-dir=/tmp/scratch", "--add-dir=" + stage, "--plugin-dir=" + stage, "--verbose" }, { .SkillStage = true }), "beside a scratch folder given the same way");
		expect(problem_of({ "-p", "--add-dir=" + stage, "--plugin-dir=" + stage, "--plugin-dir=" + stage, "--verbose" }, { .SkillStage = true }) == core::claude_argument_problem::plugin_source,
			   "a second plugin folder in the = spelling is refused");
		expect(problem_of({ "-p", "--add-dir=" + stage, "--plugin-dir=" + stage, "--plugin-dir", stage, "--verbose" }, { .SkillStage = true }) == core::claude_argument_problem::plugin_source,
			   "and in the spaced spelling beside it");
		expect(problem_of({ "-p", "--add-dir=/tmp/other", "--plugin-dir=/tmp/other", "--verbose" }, { .SkillStage = true }) == core::claude_argument_problem::plugin_source,
			   "only the staged folder may be the plugin in the = spelling too");
		expect(problem_of({ "-p", "--plugin-dir=" + stage, "--verbose" }, { .SkillStage = true }) == core::claude_argument_problem::plugin_source, "and the file tools are given it");
		expect(problem_of({ "-p", "--verbose" }, { .SlashCommandsOff = true }) == core::claude_argument_problem::slash_commands, "a restricted run that stages nothing keeps slash commands off");
		expect(!problem_of({ "-p", "--disable-slash-commands", "--verbose" }, { .SlashCommandsOff = true }), "as it always did");
		expect(core::stable_name(core::claude_argument_problem::skill_tool) == "skill-tool" && core::stable_name(core::claude_argument_problem::plugin_source) == "plugin-source"
				   && core::stable_name(core::claude_argument_problem::slash_commands) == "slash-commands",
			   "each new problem has a stable name");
	}

	void test_the_first_problem_is_reported_deterministically()
	{
		const auto broken = arguments{ "--append-system-prompt-file", "/tmp/rules.md", "--allowedTools", "Write(//tmp/x/**)", "-p", "--add-dir", "/tmp/x", "--setting-sources", "project" };
		expect(problem_of(broken, { .UserSettingsOnly = true, .McpOff = true }) == core::claude_argument_problem::instructions_file, "the first rule in order is the one named");
		expect(problem_of(broken) == problem_of(broken), "equal arguments give equal answers");
		expect(core::stable_name(core::claude_argument_problem::open_variadic) == "open-variadic" && core::stable_name(core::claude_argument_problem::write_rule_without_edit) == "write-rule-without-edit",
			   "each problem has a stable name");
	}
} // namespace

auto main() -> int
{
	test_the_recommended_shape_passes();
	test_skills_load_only_from_the_staged_folder();
	test_instructions_are_never_given_as_a_file();
	test_several_valued_options_are_closed_wherever_they_stand();
	test_a_scoped_write_carries_its_edit_rule();
	test_only_the_users_settings_load();
	test_mcp_off_is_strict_and_empty();
	test_the_first_problem_is_reported_deterministically();
	std::cout << "claude-launch-arguments-tests:pass\n";
	return EXIT_SUCCESS;
}
