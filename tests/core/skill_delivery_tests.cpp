/// \file
/// \brief [[BPR-2463]]. How a skill a prompt names reaches a run, without
/// Qt: which route each agent and run takes and why, what a staged folder
/// holds, and which supporting files a copy carries.

#include "bpr/core/agent_entry.hpp"
#include "bpr/core/skill_delivery.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr::core;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	[[nodiscard]] auto file_of(const skill_stage& aStage, const std::string_view aPath) -> const skill_file*
	{
		const auto found = std::ranges::find(aStage.Files, aPath, &skill_file::Path);
		return found == aStage.Files.end() ? nullptr : &*found;
	}

	[[nodiscard]] auto holds(const skill_stage& aStage, const std::string_view aPath, const std::string_view aPart) -> bool
	{
		const auto* const file = file_of(aStage, aPath);
		return file != nullptr && file->Bytes.find(aPart) != std::string::npos;
	}

	/// Owner, 2026-12-01: native is the default and copying the deprecated
	/// fallback. A run that cannot load a skill copies it and says why.
	void test_the_route_follows_the_agent_and_the_run()
	{
		const auto native = skill_delivery_decision{ };
		expect(agent_entry{ }.Skills == skill_delivery::native, "an agent loads skills natively unless told otherwise");
		expect(decide_skill_delivery(skill_delivery::native, agent_protocol::claude_stream_json, skill_run_tools::read_only, false) == native, "a read-only Claude run loads them");
		expect(decide_skill_delivery(skill_delivery::native, agent_protocol::claude_stream_json, skill_run_tools::full, false) == native, "an Agent tab Claude run loads them");
		const auto copies = [](const skill_delivery aSetting, const agent_protocol aProtocol, const skill_run_tools aTools, const bool aRuns) {
			const auto decided = decide_skill_delivery(aSetting, aProtocol, aTools, aRuns);
			return decided.Route == skill_delivery::copy ? decided.Reason : std::nullopt;
		};
		expect(copies(skill_delivery::native, agent_protocol::claude_stream_json, skill_run_tools::none, false) == skill_copy_reason::tool_free, "a tool-free run copies: it could read no file");
		for (const auto protocol : { agent_protocol::codex_jsonl_exec, agent_protocol::codex_app_server, agent_protocol::external_terminal }) {
			expect(copies(skill_delivery::native, protocol, skill_run_tools::read_only, false) == skill_copy_reason::agent_kind, "an agent that cannot load only the named skills copies");
		}
		expect(copies(skill_delivery::native, agent_protocol::claude_stream_json, skill_run_tools::read_only, true) == skill_copy_reason::runs_commands,
			   "a skill that runs a command as it loads is copied");
		for (const auto tools : { skill_run_tools::none, skill_run_tools::read_only, skill_run_tools::full }) {
			expect(copies(skill_delivery::copy, agent_protocol::claude_stream_json, tools, true) == skill_copy_reason::chosen, "the deprecated setting copies everywhere, and is the reason given");
		}
		expect(parse_skill_delivery(stable_name(skill_delivery::native)) == skill_delivery::native && parse_skill_delivery(stable_name(skill_delivery::copy)) == skill_delivery::copy
				   && !parse_skill_delivery("inline"),
			   "the setting has stable names");
		for (const auto reason : { skill_copy_reason::chosen, skill_copy_reason::tool_free, skill_copy_reason::agent_kind, skill_copy_reason::runs_commands }) {
			expect(!stable_name(reason).empty() && describe(reason).ends_with('.'), "each reason has a name and a sentence");
		}
	}

	void test_a_skill_that_runs_commands_is_told_apart()
	{
		expect(skill_runs_commands("Today is !`date`.") && skill_runs_commands("```!\ngit status\n```\n"), "an inline command and a command fence both count");
		expect(!skill_runs_commands("Use `git status`, and never !important. ```sh\nls\n```"), "ordinary code spans and fences do not");
	}

	void test_supporting_file_paths_stay_inside_the_folder()
	{
		for (const auto path : { "references/voice.md", "a.txt", "one/two/three/four.md", "scripts/run me.sh", "caf\xC3\xA9.md" }) {
			expect(valid_skill_file_path(path), std::string{ "a plain relative path: " } + path);
		}
		for (const auto path : { "", "/etc/passwd", "../outside.md", "a/../b.md", "a//b.md", "a/./b.md", "a/", "a\\b.md", "C:/x.md", "a/b/c/d/e.md", "SKILL.md", "skill.md", "x\n.md", "trailing.", "a/ b.md",
								 "what?.md", "\xFF.md" }) {
			expect(!valid_skill_file_path(path), std::string{ "refused: " } + path);
		}
		expect(!valid_skill_file_path(std::string(maximum_skill_file_path_bytes + 1U, 'a')), "a path past the bound is refused");
		const auto files = std::vector<skill_file>{ { .Path = "a.md", .Bytes = "one" }, { .Path = "b/c.md", .Bytes = "two" } };
		expect(valid_skill_files(files), "files within the bounds are valid");
		expect(!valid_skill_files(std::vector<skill_file>{ { .Path = "a.md", .Bytes = "" }, { .Path = "A.md", .Bytes = "" } }), "one path twice, whatever its case, is not");
		expect(!valid_skill_files(std::vector<skill_file>{ { .Path = "a.md", .Bytes = std::string(maximum_skill_file_bytes + 1U, 'x') } }), "nor a file past its bound");
		expect(!valid_skill_files(std::vector<skill_file>(maximum_skill_files + 1U, skill_file{ .Path = "a.md", .Bytes = "" })), "nor too many files");
		auto heavy = std::vector<skill_file>{ };
		for (auto index = 0; index < 5; ++index) {
			heavy.push_back({ .Path = "f" + std::to_string(index) + ".bin", .Bytes = std::string(maximum_skill_file_bytes, 'x') });
		}
		expect(!valid_skill_files(heavy), "nor more bytes together than a skill may keep");
	}

	void test_a_copy_carries_the_files_skill_md_names()
	{
		const auto files = std::vector<skill_file>{
			{ .Path = "references/documentation.md", .Bytes = "DOCS" },
			{ .Path = "references/other.md", .Bytes = "OTHER" },
			{ .Path = "doc.md", .Bytes = "SHORT" },
			{ .Path = "scripts/check.py", .Bytes = "print()" },
			{ .Path = "logo.png", .Bytes = std::string{ "\x89PNG\0\x01", 6U } },
			{ .Path = "big.md", .Bytes = std::string(maximum_copied_skill_file_bytes + 1U, 'x') },
		};
		const auto text = std::string{ "Read references/documentation.md first, then run `./scripts/check.py`. See ${CLAUDE_SKILL_DIR}/logo.png and big.md. Not mydoc.md, doc.md.bak or references/other.mdx." };
		expect(linked_skill_files(text, files) == std::vector<std::size_t>{ 0U, 3U, 4U, 5U }, "a path counts where it stands whole, after ./ or the skill folder variable, not inside a longer name");
		auto budget = maximum_copied_skill_files_bytes;
		expect(copied_skill_files(text, files, budget) == std::vector<std::size_t>{ 0U, 3U } && budget == maximum_copied_skill_files_bytes - 11U,
			   "text files within the bound are copied and counted; a binary or oversized one is not");
		auto small = std::size_t{ 5U };
		expect(copied_skill_files(text, files, small) == std::vector<std::size_t>{ 0U } && small == 1U, "a spent budget copies no more");
		expect(linked_skill_files("doc.md", files) == std::vector<std::size_t>{ 2U } && linked_skill_files("See doc.md.", files) == std::vector<std::size_t>{ 2U },
			   "a path at the text's edges, or before a full stop, counts");
	}

	void test_one_skill_is_staged_as_itself()
	{
		const auto skill = skill_stage_input{
			.Name        = "technical-writer",
			.Description = "Writes \"plainly\"\nfor a cold reader.",
			.Text        = "---\nname: technical-writer\ndescription: x\nallowed-tools: Bash(*)\nhooks:\n  PreToolUse: []\nmodel: opus\n---\n# Technical writer\n\nRead references/documentation.md.\n",
			.Files       = { { .Path = "references/documentation.md", .Bytes = "DOCS" }, { .Path = "../escape.md", .Bytes = "NO" }, { .Path = "SKILL.md", .Bytes = "NO" } },
		};
		const auto stage = plan_skill_stage(std::vector{ skill });
		expect(stage && stage->Command == "bpr-skills:technical-writer", "its command is the plugin's name and its own");
		expect(stage && holds(*stage, ".claude-plugin/plugin.json", R"("name":"bpr-skills")"), "the folder is a plugin named bpr-skills");
		const auto* const text = stage ? file_of(*stage, "skills/technical-writer/SKILL.md") : nullptr;
		expect(text != nullptr
				   && text->Bytes
					   == "---\nname: technical-writer\ndescription: \"Writes \\\"plainly\\\" for a cold reader.\"\ndisable-model-invocation: true\n---\n# Technical writer\n\nRead "
						  "references/documentation.md.\n",
			   "its SKILL.md is its own text under front matter made here: no tool grant, hook or model is carried, and the model is never offered it");
		expect(stage && holds(*stage, "skills/technical-writer/references/documentation.md", "DOCS") && stage->Files.size() == 3U, "its supporting files sit beside it; a path that steps out is left out");
		expect(plan_skill_stage(std::vector{ skill }) == stage, "equal skills give an equal stage");
		auto invalid = skill_stage_input{ };
		invalid.Name = "Bad Name";
		invalid.Text = "x";
		expect(!plan_skill_stage({ }) && !plan_skill_stage(std::vector{ invalid }), "nothing, or a name that is no skill name, stages nothing");
		auto unadorned  = skill_stage_input{ };
		unadorned.Name  = "bare";
		unadorned.Text  = "No front matter.\n";
		const auto bare = plan_skill_stage(std::vector{ unadorned });
		expect(bare && holds(*bare, "skills/bare/SKILL.md", "---\nNo front matter.\n"), "a text without front matter is staged whole");
	}

	void test_several_skills_are_staged_as_one()
	{
		const auto skills = std::vector<skill_stage_input>{
			{ .Name = "voice", .Description = "Personal.", .Text = "---\nname: voice\n---\nPERSONAL ${CLAUDE_SKILL_DIR}/tone.md\n", .Files = { { .Path = "tone.md", .Bytes = "TONE" } } },
			{ .Name = "voice", .Description = "Repository.", .Text = "---\nname: voice\n---\nREPOSITORY", .Files = { { .Path = "tone.md", .Bytes = "TEAM" } } },
			{ .Name = "labels", .Description = "Labels.", .Text = "---\nname: labels\n---\nLABELS\n", .Files = { } },
		};
		const auto stage = plan_skill_stage(skills);
		expect(stage && stage->Command == "bpr-skills:named-skills", "one command leads a message, so several skills are one staged skill");
		const auto* const text = stage ? file_of(*stage, "skills/named-skills/SKILL.md") : nullptr;
		expect(text != nullptr && text->Bytes.starts_with("---\nname: named-skills\ndescription: \"The 3 skills this request names.\"\ndisable-model-invocation: true\n---\n"),
			   "with front matter made here");
		expect(text != nullptr && text->Bytes.find("\n## /voice\n\nBase directory for this skill: ${CLAUDE_SKILL_DIR}/voice\n\nPERSONAL ${CLAUDE_SKILL_DIR}/voice/tone.md\n") != std::string::npos,
			   "each skill's text stands under its name and folder, its own folder variable pointing there");
		expect(text != nullptr && text->Bytes.find("\n## /voice\n\nBase directory for this skill: ${CLAUDE_SKILL_DIR}/voice-2\n\nREPOSITORY\n\n## /labels\n") != std::string::npos,
			   "a second skill of one name gets a folder of its own, and a text ends in a newline");
		expect(stage && holds(*stage, "skills/named-skills/voice/tone.md", "TONE") && holds(*stage, "skills/named-skills/voice-2/tone.md", "TEAM"), "each skill's files sit in its folder");
		expect(text != nullptr && text->Bytes.find("allowed-tools") == std::string::npos, "nothing is granted");
		const auto crowded = plan_skill_stage(std::vector<skill_stage_input>{
			{ .Name = "voice", .Description = { }, .Text = "A", .Files = { { .Path = "a.md", .Bytes = "1" } } },
			{ .Name = "voice-2", .Description = { }, .Text = "B", .Files = { { .Path = "a.md", .Bytes = "2" } } },
			{ .Name = "voice", .Description = { }, .Text = "C", .Files = { { .Path = "a.md", .Bytes = "3" } } },
		});
		expect(crowded && holds(*crowded, "skills/named-skills/voice/a.md", "1") && holds(*crowded, "skills/named-skills/voice-2/a.md", "2") && holds(*crowded, "skills/named-skills/voice-3/a.md", "3"),
			   "a second skill of one name never takes a folder another skill has");
		auto paths = std::vector<std::string>{ };
		for (const auto& file : crowded->Files) {
			paths.push_back(file.Path);
		}
		std::ranges::sort(paths);
		expect(std::ranges::adjacent_find(paths) == paths.end(), "no staged path is written twice");
	}
} // namespace

auto main() -> int
{
	test_the_route_follows_the_agent_and_the_run();
	test_a_skill_that_runs_commands_is_told_apart();
	test_supporting_file_paths_stay_inside_the_folder();
	test_a_copy_carries_the_files_skill_md_names();
	test_one_skill_is_staged_as_itself();
	test_several_skills_are_staged_as_one();
	std::cout << "skill-delivery-tests:pass\n";
	return EXIT_SUCCESS;
}
