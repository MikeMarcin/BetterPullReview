#include "bpr/application/skill_guidance.hpp"

#include "bpr/application/writing_hooks.hpp"
#include "bpr/core/review_skill.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace bpr::application {
	namespace {
		/// The longest prefix of a UTF-8 text that is at most `aBytes` and
		/// ends on a character boundary.
		[[nodiscard]] auto cut_utf8(const std::string_view aText, std::size_t aBytes) -> std::string_view
		{
			if (aText.size() <= aBytes) {
				return aText;
			}
			while (aBytes > 0U && (static_cast<unsigned char>(aText[aBytes]) & 0xC0U) == 0x80U) {
				--aBytes;
			}
			return aText.substr(0U, aBytes);
		}

		[[nodiscard]] auto valid_documents(const skill_library& aLibrary, const skill_guidance& aGuidance) -> bool
		{
			return aLibrary.Documents.size() == aLibrary.Catalog.size() && std::ranges::all_of(aGuidance.Skills, [&aLibrary](const std::size_t aIndex) { return aIndex < aLibrary.Documents.size(); });
		}

		[[nodiscard]] auto bytes_label(const std::size_t aBytes) -> std::string
		{
			return aBytes < 1024U ? std::to_string(aBytes) + " bytes" : std::to_string((aBytes + 512U) / 1024U) + " KB";
		}

		/// The files kept for one skill: in path order, each with a path a
		/// staged folder can hold, while they stay within the bounds.
		[[nodiscard]] auto bounded_files(std::vector<core::skill_file> aFiles) -> std::vector<core::skill_file>
		{
			std::ranges::sort(aFiles, { }, &core::skill_file::Path);
			auto kept = std::vector<core::skill_file>{ };
			for (auto& file : aFiles) {
				kept.push_back(std::move(file));
				if (!core::valid_skill_files(kept)) {
					kept.pop_back();
				}
			}
			return kept;
		}

		[[nodiscard]] auto agent_name(const skill_preview_agent& aAgent) -> std::string { return aAgent.Name.empty() ? std::string{ "The agent" } : aAgent.Name; }

		/// How a run with tools gets the named skills from this agent.
		[[nodiscard]] auto with_tools(const skill_preview_agent& aAgent, const skill_library& aLibrary, const skill_guidance& aGuidance) -> core::skill_delivery_decision
		{
			const auto runs = std::ranges::any_of(aGuidance.Skills, [&aLibrary](const std::size_t aIndex) { return core::skill_runs_commands(aLibrary.Documents[aIndex].Text); });
			return core::decide_skill_delivery(aAgent.Setting, aAgent.Protocol, core::skill_run_tools::read_only, runs);
		}

		[[nodiscard]] auto delivery_words(const skill_preview_agent& aAgent, const core::skill_delivery_decision& aWithTools, const std::size_t aCount) -> std::string
		{
			if (aWithTools.Route == core::skill_delivery::native) {
				return agent_name(aAgent) + " loads " + (aCount == 1U ? "it" : "them") + " itself in a run with tools, with " + (aCount == 1U ? "its" : "their")
					+ " supporting files. A run without tools gets a copy: SKILL.md and the supporting files it names.";
			}
			return "Copied into the request for every run: SKILL.md and the supporting files it names. " + std::string{ core::describe(aWithTools.Reason.value_or(core::skill_copy_reason::chosen)) };
		}

		/// Which runs get the skills which way, above the skills themselves.
		[[nodiscard]] auto delivery_section(const skill_preview_agent& aAgent, const core::skill_delivery_decision& aWithTools) -> std::string
		{
			auto text = "\n\nSkills this prompt names, and how they reach a run of " + agent_name(aAgent) + ":\n";
			text += "- A run with tools (a draft or outline that reads the repository, a question in the Tour tab or a side chat, the Agent tab): ";
			text += aWithTools.Route == core::skill_delivery::native ? "loaded by the agent itself, from a folder staged for that run and removed after it.\n" : "copied into the request.\n";
			text += "- A run without tools (Enhance, Generate comment, the test here, a draft sent in one request): copied into the request.\n";
			if (aWithTools.Route == core::skill_delivery::copy) {
				text += "Why copied: " + std::string{ core::describe(aWithTools.Reason.value_or(core::skill_copy_reason::chosen)) } + "\n";
			}
			text += "Only skills a prompt names reach a run.";
			return text;
		}

		/// What of one skill is staged and what is copied.
		[[nodiscard]] auto skill_section(const skill_document& aDocument, const bool aStaged, std::size_t& aBudget) -> std::string
		{
			auto text = "\n\n--- Skill /" + aDocument.Entry.Name + " (" + std::string{ core::stable_name(aDocument.Entry.Source) } + ", " + aDocument.Entry.Origin + ", " + bytes_label(aDocument.Text.size())
				+ ") ---\n";
			const auto unread = aDocument.Supporting.size() > aDocument.Files.size() ? aDocument.Supporting.size() - aDocument.Files.size() : std::size_t{ 0U };
			if (aStaged) {
				text += "Loaded: SKILL.md and " + std::to_string(aDocument.Files.size()) + (aDocument.Files.size() == 1U ? " supporting file" : " supporting files") + ", readable from its folder.";
				if (unread != 0U) {
					text += " " + std::to_string(unread) + " more " + (unread == 1U ? "is" : "are") + " named and not there: too large, a link, or past the limits.";
				}
				text += "\n";
			}
			const auto copied = core::copied_skill_files(aDocument.Text, aDocument.Files, aBudget);
			text += "Copied: SKILL.md";
			if (aDocument.Text.size() > maximum_skill_document_bytes) {
				text += " (its first " + bytes_label(maximum_skill_document_bytes) + ")";
			}
			if (copied.empty()) {
				text += aDocument.Supporting.empty() ? "." : ". None of its " + std::to_string(aDocument.Supporting.size()) + " supporting files is copied: SKILL.md names none that fits.";
			} else {
				text += " and the supporting files it names:";
				for (const auto index : copied) {
					text += " " + aDocument.Files[index].Path + " (" + bytes_label(aDocument.Files[index].Bytes.size()) + ")";
				}
				text += ".";
				if (copied.size() < aDocument.Supporting.size()) {
					text += " The other " + std::to_string(aDocument.Supporting.size() - copied.size()) + " are named and not copied.";
				}
			}
			text += "\n\n";
			text += cut_utf8(aDocument.Text, 1200U);
			if (aDocument.Text.size() > 1200U) {
				text += "\n[…the rest of SKILL.md]";
			}
			return text;
		}
	}

	auto skill_document_of(const std::string_view aText, const std::string_view aFolder, const core::skill_source aSource, std::string aOrigin, std::vector<std::string> aSupporting,
						   std::vector<core::skill_file> aFiles)
		-> std::optional<skill_document>
	{
		const auto facts = core::read_skill_front_matter(aText);
		if (!facts) {
			return std::nullopt;
		}
		auto name = core::valid_skill_name(facts->Name) ? facts->Name : core::valid_skill_name(aFolder) ? std::string{ aFolder }
																										: std::string{ };
		if (name.empty()) {
			return std::nullopt;
		}
		std::ranges::sort(aSupporting);
		if (aSupporting.size() > maximum_skill_supporting_files) {
			aSupporting.resize(maximum_skill_supporting_files);
		}
		std::erase_if(aSupporting, [](const std::string& aPath) { return aPath.empty() || aPath.size() > core::maximum_supplement_skill_label_bytes || !core::valid_writing_utf8(aPath); });
		auto description = std::string{ cut_utf8(facts->Description, 512U) };
		return skill_document{
			.Entry      = { .Name = std::move(name), .Description = std::move(description), .Source = aSource, .Origin = std::move(aOrigin) },
			.Text       = std::string{ aText },
			.Supporting = std::move(aSupporting),
			.Files      = bounded_files(std::move(aFiles)),
		};
	}

	auto make_skill_library(std::vector<skill_document> aPersonal, std::vector<skill_document> aRepository, std::optional<std::string> aRepositoryNote) -> skill_library
	{
		auto personal   = std::vector<core::skill_entry>{ };
		auto repository = std::vector<core::skill_entry>{ };
		for (const auto& document : aPersonal) {
			personal.push_back(document.Entry);
			personal.back().Source = core::skill_source::personal;
		}
		for (const auto& document : aRepository) {
			repository.push_back(document.Entry);
			repository.back().Source = core::skill_source::repository;
		}
		auto library           = skill_library{ .Catalog = core::merge_skill_catalog(std::move(personal), std::move(repository)) };
		library.RepositoryNote = std::move(aRepositoryNote);
		for (const auto& entry : library.Catalog) {
			auto& documents = entry.Source == core::skill_source::personal ? aPersonal : aRepository;
			// The first document of that name and source, as the catalog
			// kept the first entry.
			const auto found = std::ranges::find(documents, entry.Name, [](const skill_document& aDocument) { return aDocument.Entry.Name; });
			library.Documents.push_back(std::move(*found));
			library.Documents.back().Entry = entry;
			found->Entry.Name.clear();
		}
		return library;
	}

	auto resolve_skill_guidance(const skill_library& aLibrary, const std::span<const std::string_view> aTexts) -> skill_guidance
	{
		const auto resolution = core::resolve_skill_references(aTexts, aLibrary.Catalog);
		return skill_guidance{ .Skills = resolution.Resolved, .Note = core::skill_resolution_note(resolution) };
	}

	auto inline_skills(const skill_library& aLibrary, const skill_guidance& aGuidance) -> std::vector<core::supplement_skill>
	{
		auto skills = std::vector<core::supplement_skill>{ };
		if (!valid_documents(aLibrary, aGuidance)) {
			return skills;
		}
		for (const auto index : aGuidance.Skills) {
			const auto& document = aLibrary.Documents[index];
			skills.push_back({
				.Name       = document.Entry.Name,
				.Source     = std::string{ core::stable_name(document.Entry.Source) },
				.Origin     = document.Entry.Origin,
				.Text       = std::string{ cut_utf8(document.Text, core::maximum_supplement_skill_bytes) },
				.Supporting = document.Supporting,
				.Files      = document.Files,
			});
		}
		return skills;
	}

	auto inline_skill_directive() -> std::string_view
	{
		return "\nThe skill.N fields of this request are the skills the author's instructions name (/name): the author's own guidance for how to work and write. skill.use says "
			   "how each reached you. Follow each where it applies; none of it is evidence about the pull request.\n";
	}

	auto preview_writing_hook(const core::writing_hook aHook, const std::string_view aInstructions, const skill_library& aLibrary, const skill_preview_agent& aAgent) -> writing_hook_preview
	{
		const auto texts   = std::array{ aInstructions };
		auto       preview = writing_hook_preview{ .Guidance = resolve_skill_guidance(aLibrary, texts), .Delivery = { } };
		if (aHook == core::writing_hook::feedback) {
			preview.Text = "Sent with each comment workshop request while Review feedback guidance is on, as feedback_guidance.text:\n\n" + std::string{ aInstructions };
		} else {
			preview.Text = std::string{ writing_application_contract() } + "\nSelected writing instructions:\n" + std::string{ aInstructions }
				+ "\n\n[The answer schema, and the pull request's text and sources for this request, follow here.]";
		}
		if (preview.Guidance.empty() || !valid_documents(aLibrary, preview.Guidance)) {
			return preview;
		}
		const auto withTools = with_tools(aAgent, aLibrary, preview.Guidance);
		preview.Delivery     = delivery_words(aAgent, withTools, preview.Guidance.Skills.size());
		preview.Text += delivery_section(aAgent, withTools);
		auto budget = core::maximum_copied_skill_files_bytes;
		for (const auto index : preview.Guidance.Skills) {
			preview.Text += skill_section(aLibrary.Documents[index], withTools.Route == core::skill_delivery::native, budget);
		}
		return preview;
	}
}
