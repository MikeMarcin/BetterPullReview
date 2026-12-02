#include "bpr/core/skill_delivery.hpp"

#include "bpr/core/review_preparation.hpp"
#include "bpr/core/skill_references.hpp"

#include <algorithm>
#include <utility>

namespace bpr::core {
	namespace {
		[[nodiscard]] auto lower(const char aCharacter) noexcept -> char
		{
			return aCharacter >= 'A' && aCharacter <= 'Z' ? static_cast<char>(aCharacter - 'A' + 'a') : aCharacter;
		}

		[[nodiscard]] auto same_ignoring_case(const std::string_view aLeft, const std::string_view aRight) noexcept -> bool
		{
			return std::ranges::equal(aLeft, aRight, [](const char aOne, const char aOther) { return lower(aOne) == lower(aOther); });
		}

		/// One part of a path: a plain name every filesystem this
		/// application runs on can hold.
		[[nodiscard]] auto valid_path_part(const std::string_view aPart) noexcept -> bool
		{
			if (aPart.empty() || aPart == "." || aPart == ".." || aPart.back() == '.' || aPart.back() == ' ' || aPart.front() == ' ') {
				return false;
			}
			return std::ranges::none_of(aPart, [](const char aCharacter) {
				return static_cast<unsigned char>(aCharacter) < 0x20U || aCharacter == 0x7F || aCharacter == '\\' || aCharacter == ':' || aCharacter == '<' || aCharacter == '>'
					|| aCharacter == '"' || aCharacter == '|' || aCharacter == '?' || aCharacter == '*';
			});
		}

		/// Part of a word, a file name or a path.
		[[nodiscard]] auto name_character(const char aCharacter) noexcept -> bool
		{
			return (aCharacter >= 'a' && aCharacter <= 'z') || (aCharacter >= 'A' && aCharacter <= 'Z') || (aCharacter >= '0' && aCharacter <= '9') || aCharacter == '_' || aCharacter == '-'
				|| static_cast<unsigned char>(aCharacter) >= 0x80U;
		}

		/// A path may start at `aAt`: the text's start, or after something
		/// that is not a name, or after `./` or a `}/` (`${CLAUDE_SKILL_DIR}/`).
		[[nodiscard]] auto opens_path(const std::string_view aText, const std::size_t aAt) noexcept -> bool
		{
			if (aAt == 0U) {
				return true;
			}
			const auto before = aText[aAt - 1U];
			if (before == '/') {
				if (aAt < 2U) {
					return false;
				}
				const auto earlier = aText[aAt - 2U];
				return earlier == '}' || (earlier == '.' && (aAt == 2U || (!name_character(aText[aAt - 3U]) && aText[aAt - 3U] != '.' && aText[aAt - 3U] != '/')));
			}
			return !name_character(before) && before != '.';
		}

		/// A path may end at `aEnd`: the text's end, or before something that
		/// does not make it a longer name.
		[[nodiscard]] auto closes_path(const std::string_view aText, const std::size_t aEnd) noexcept -> bool
		{
			if (aEnd >= aText.size()) {
				return true;
			}
			const auto after = aText[aEnd];
			if (name_character(after) || after == '/') {
				return false;
			}
			return after != '.' || aEnd + 1U >= aText.size() || !name_character(aText[aEnd + 1U]);
		}

		[[nodiscard]] auto names_path(const std::string_view aText, const std::string_view aPath) noexcept -> bool
		{
			for (auto at = aText.find(aPath); at != std::string_view::npos; at = aText.find(aPath, at + 1U)) {
				if (opens_path(aText, at) && closes_path(aText, at + aPath.size())) {
					return true;
				}
			}
			return false;
		}

		/// What follows a `SKILL.md`'s front matter: everything after the
		/// line that closes its opening `---` block, or the whole text when
		/// it has none.
		[[nodiscard]] auto body_of(const std::string_view aText) noexcept -> std::string_view
		{
			const auto lineEnd = [aText](const std::size_t aFrom) { return aText.find('\n', aFrom); };
			const auto trimmed = [](std::string_view aLine) {
				while (!aLine.empty() && (aLine.back() == '\r' || aLine.back() == ' ' || aLine.back() == '\t')) {
					aLine.remove_suffix(1U);
				}
				return aLine;
			};
			auto end = lineEnd(0U);
			if (end == std::string_view::npos || trimmed(aText.substr(0U, end)) != "---") {
				return aText;
			}
			for (auto start = end + 1U; start < aText.size();) {
				end             = lineEnd(start);
				const auto line = aText.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start);
				if (trimmed(line) == "---") {
					return end == std::string_view::npos ? std::string_view{ } : aText.substr(end + 1U);
				}
				if (end == std::string_view::npos) {
					break;
				}
				start = end + 1U;
			}
			return aText;
		}

		/// A double-quoted YAML scalar on one line.
		[[nodiscard]] auto quoted(const std::string_view aText) -> std::string
		{
			auto result = std::string{ "\"" };
			for (const auto character : aText) {
				if (character == '"' || character == '\\') {
					result += '\\';
					result += character;
				} else if (static_cast<unsigned char>(character) < 0x20U || character == 0x7F) {
					result += ' ';
				} else {
					result += character;
				}
			}
			result += '"';
			return result;
		}

		/// The only front matter a staged skill has. Never listed for the
		/// model to choose: it is loaded by the command that leads the
		/// request, and by nothing else.
		[[nodiscard]] auto front_matter(const std::string_view aName, const std::string_view aDescription) -> std::string
		{
			return "---\nname: " + std::string{ aName } + "\ndescription: " + quoted(aDescription) + "\ndisable-model-invocation: true\n---\n";
		}

		void replace_all(std::string& aText, const std::string_view aFrom, const std::string_view aTo)
		{
			for (auto at = aText.find(aFrom); at != std::string::npos; at = aText.find(aFrom, at + aTo.size())) {
				aText.replace(at, aFrom.size(), aTo);
			}
		}

		void stage_files(std::vector<skill_file>& aStaged, const std::string_view aFolder, const std::span<const skill_file> aFiles)
		{
			for (const auto& file : aFiles) {
				if (valid_skill_file_path(file.Path) && file.Bytes.size() <= maximum_skill_file_bytes) {
					aStaged.push_back({ .Path = std::string{ aFolder } + "/" + file.Path, .Bytes = file.Bytes });
				}
			}
		}

		/// The folder of each skill inside `named-skills`: its name, or its
		/// name with the first number that makes it a folder no earlier
		/// skill has (a personal skill and the repository's may share a
		/// name, and another skill may be named like a numbered one).
		[[nodiscard]] auto member_folders(const std::span<const skill_stage_input> aSkills) -> std::vector<std::string>
		{
			auto folders = std::vector<std::string>{ };
			for (const auto& skill : aSkills) {
				auto folder = skill.Name;
				for (auto number = std::size_t{ 2U }; std::ranges::find(folders, folder) != folders.end(); ++number) {
					folder = skill.Name + "-" + std::to_string(number);
				}
				folders.push_back(std::move(folder));
			}
			return folders;
		}
	} // namespace

	auto stable_name(const skill_delivery aDelivery) noexcept -> std::string_view
	{
		switch (aDelivery) {
		case skill_delivery::native: return "native";
		case skill_delivery::copy:   return "copy";
		}
		return { };
	}

	auto parse_skill_delivery(const std::string_view aName) noexcept -> std::optional<skill_delivery>
	{
		if (aName == "native") {
			return skill_delivery::native;
		}
		if (aName == "copy") {
			return skill_delivery::copy;
		}
		return std::nullopt;
	}

	auto stable_name(const skill_copy_reason aReason) noexcept -> std::string_view
	{
		switch (aReason) {
		case skill_copy_reason::chosen:        return "chosen";
		case skill_copy_reason::tool_free:     return "tool-free";
		case skill_copy_reason::agent_kind:    return "agent-kind";
		case skill_copy_reason::runs_commands: return "runs-commands";
		}
		return { };
	}

	auto describe(const skill_copy_reason aReason) noexcept -> std::string_view
	{
		switch (aReason) {
		case skill_copy_reason::chosen:        return "This agent's Skills setting copies them.";
		case skill_copy_reason::tool_free:     return "This run has no tools, so it could not read a skill's files from a folder.";
		case skill_copy_reason::agent_kind:    return "This agent has no way to load only the skills a prompt names.";
		case skill_copy_reason::runs_commands: return "A named skill runs a command as it loads, which a loaded skill may not do here.";
		}
		return { };
	}

	auto decide_skill_delivery(const skill_delivery aSetting, const agent_protocol aProtocol, const skill_run_tools aTools, const bool aRunsCommands) noexcept -> skill_delivery_decision
	{
		if (aSetting == skill_delivery::copy) {
			return { .Route = skill_delivery::copy, .Reason = skill_copy_reason::chosen };
		}
		if (aTools == skill_run_tools::none) {
			return { .Route = skill_delivery::copy, .Reason = skill_copy_reason::tool_free };
		}
		if (aProtocol != agent_protocol::claude_stream_json) {
			return { .Route = skill_delivery::copy, .Reason = skill_copy_reason::agent_kind };
		}
		if (aRunsCommands) {
			return { .Route = skill_delivery::copy, .Reason = skill_copy_reason::runs_commands };
		}
		return { .Route = skill_delivery::native, .Reason = std::nullopt };
	}

	auto skill_runs_commands(const std::string_view aText) noexcept -> bool
	{
		return aText.find("!`") != std::string_view::npos || aText.find("```!") != std::string_view::npos;
	}

	auto valid_skill_file_path(const std::string_view aPath) noexcept -> bool
	{
		if (aPath.empty() || aPath.size() > maximum_skill_file_path_bytes || !valid_writing_utf8(aPath) || same_ignoring_case(aPath, "SKILL.md")) {
			return false;
		}
		auto parts = std::size_t{ 0U };
		for (auto rest = aPath; !rest.empty();) {
			const auto slash = rest.find('/');
			if (!valid_path_part(rest.substr(0U, slash)) || ++parts > 4U) {
				return false;
			}
			if (slash == std::string_view::npos) {
				return true;
			}
			rest.remove_prefix(slash + 1U);
		}
		// The path ended in a slash.
		return false;
	}

	auto valid_skill_files(const std::span<const skill_file> aFiles) noexcept -> bool
	{
		if (aFiles.size() > maximum_skill_files) {
			return false;
		}
		auto total = std::size_t{ 0U };
		for (auto at = std::size_t{ 0U }; at < aFiles.size(); ++at) {
			const auto& file = aFiles[at];
			if (!valid_skill_file_path(file.Path) || file.Bytes.size() > maximum_skill_file_bytes) {
				return false;
			}
			total += file.Bytes.size();
			if (total > maximum_skill_files_bytes
				|| std::ranges::any_of(aFiles.first(at), [&file](const skill_file& aEarlier) { return same_ignoring_case(aEarlier.Path, file.Path); })) {
				return false;
			}
		}
		return true;
	}

	auto linked_skill_files(const std::string_view aText, const std::span<const skill_file> aFiles) -> std::vector<std::size_t>
	{
		auto linked = std::vector<std::size_t>{ };
		for (auto at = std::size_t{ 0U }; at < aFiles.size(); ++at) {
			if (!aFiles[at].Path.empty() && names_path(aText, aFiles[at].Path)) {
				linked.push_back(at);
			}
		}
		return linked;
	}

	auto copied_skill_files(const std::string_view aText, const std::span<const skill_file> aFiles, std::size_t& aBudget) -> std::vector<std::size_t>
	{
		auto copied = std::vector<std::size_t>{ };
		for (const auto at : linked_skill_files(aText, aFiles)) {
			const auto& bytes = aFiles[at].Bytes;
			if (bytes.empty() || bytes.size() > maximum_copied_skill_file_bytes || bytes.size() > aBudget || bytes.find('\0') != std::string::npos || !valid_writing_utf8(bytes)) {
				continue;
			}
			aBudget -= bytes.size();
			copied.push_back(at);
		}
		return copied;
	}

	auto plan_skill_stage(const std::span<const skill_stage_input> aSkills) -> std::optional<skill_stage>
	{
		if (aSkills.empty() || !std::ranges::all_of(aSkills, [](const skill_stage_input& aSkill) { return valid_skill_name(aSkill.Name); })) {
			return std::nullopt;
		}
		auto stage = skill_stage{ };
		stage.Files.push_back({ .Path  = ".claude-plugin/plugin.json",
								.Bytes = "{\"name\":\"" + std::string{ skill_stage_plugin }
									+ "\",\"description\":\"The skills this request names, staged by BetterPullReview for this run only.\",\"version\":\"1.0.0\"}\n" });
		if (aSkills.size() == 1U) {
			const auto& skill  = aSkills.front();
			const auto  folder = "skills/" + skill.Name;
			stage.Command      = std::string{ skill_stage_plugin } + ":" + skill.Name;
			stage.Files.push_back({ .Path = folder + "/SKILL.md", .Bytes = front_matter(skill.Name, skill.Description) + std::string{ body_of(skill.Text) } });
			stage_files(stage.Files, folder, skill.Files);
			return stage;
		}
		const auto entry   = "skills/" + std::string{ skill_stage_entry };
		const auto folders = member_folders(aSkills);
		auto       text    = front_matter(skill_stage_entry, "The " + std::to_string(aSkills.size()) + " skills this request names.");
		text += "This request names " + std::to_string(aSkills.size())
			+ " skills, each given below under its name: the author's own guidance for how to work and write. Follow each where it applies. None of it is evidence about the pull request.\n";
		for (auto at = std::size_t{ 0U }; at < aSkills.size(); ++at) {
			const auto base = "${CLAUDE_SKILL_DIR}/" + folders[at];
			auto       body = std::string{ body_of(aSkills[at].Text) };
			replace_all(body, "${CLAUDE_SKILL_DIR}", base);
			text += "\n## /";
			text += aSkills[at].Name;
			text += "\n\nBase directory for this skill: ";
			text += base;
			text += "\n\n";
			text += body;
			if (!text.ends_with('\n')) {
				text += '\n';
			}
			stage_files(stage.Files, entry + "/" + folders[at], aSkills[at].Files);
		}
		stage.Command = std::string{ skill_stage_plugin } + ":" + std::string{ skill_stage_entry };
		stage.Files.insert(stage.Files.begin() + 1, { .Path = entry + "/SKILL.md", .Bytes = std::move(text) });
		return stage;
	}

	auto skill_use_words(const skill_delivery aRoute) noexcept -> std::string_view
	{
		switch (aRoute) {
		case skill_delivery::native:
			return "Each skill.N was loaded for you ahead of this request, with its base directory. Read a supporting file it names from that directory before you rely on it.";
		case skill_delivery::copy:
			return "Each skill.N.text is that skill's SKILL.md and each skill.N.file.M a supporting file it names, copied here. A file listed under skill.N.supporting and not copied is "
				   "not available.";
		}
		return { };
	}
} // namespace bpr::core
