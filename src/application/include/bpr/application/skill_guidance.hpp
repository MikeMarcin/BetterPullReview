#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_SKILL_GUIDANCE_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_SKILL_GUIDANCE_HPP

#include "bpr/core/agent_context_supplement.hpp"
#include "bpr/core/agent_profile.hpp"
#include "bpr/core/review_preparation.hpp"
#include "bpr/core/skill_delivery.hpp"
#include "bpr/core/skill_references.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief [[BPR-1916]], [[BPR-2463]], RFC-BPR-0092 amendment. How a skill a
/// prompt names reaches the run.
///
/// \details Recorded in the
/// [AI agent boundary](../../../../../docs/architecture/ai-agent-boundary.md#skills-a-prompt-names-bpr-1916).
/// The host reads each skill the prompt names, with its supporting files,
/// and hands them to the launch, which decides the route
/// (`core::decide_skill_delivery`; owner, 2026-12-01, superseding the
/// 2026-11-06 choice of copying everywhere): the agent loads them itself
/// from a folder staged for the run where it can, and they are copied into
/// the request's `skill.N.*` fields where it cannot or the agent's Skills
/// setting says so. No run gets the `Skill` tool. Only skills the prompt
/// names are carried; a skill no prompt names never reaches a run, whatever
/// its description says.
namespace bpr::application {
	/// \brief The most of one `SKILL.md` a request copies.
	inline constexpr std::size_t maximum_skill_document_bytes = core::maximum_copied_skill_bytes;
	/// \brief The most supporting files one skill lists.
	inline constexpr std::size_t maximum_skill_supporting_files = 24U;

	/// \brief One skill as the host read it.
	struct skill_document
	{
		core::skill_entry Entry;
		/// The whole `SKILL.md`, at most `core::maximum_review_skill_bytes`.
		std::string Text;
		/// The skill folder's other files, relative to it, sorted.
		std::vector<std::string> Supporting;
		/// [[BPR-2463]]. Those of them the host read, within
		/// `core::valid_skill_files`, sorted by path.
		std::vector<core::skill_file> Files;

		auto operator<=>(const skill_document&) const = default;
	};

	/// \brief A skill document from one `SKILL.md`, or nothing when its front
	/// matter names no skill. The name is the front matter's when it is a
	/// valid skill name, otherwise the folder's when that is. Files outside
	/// `core::valid_skill_files`' bounds are left out, in path order.
	[[nodiscard]] auto skill_document_of(std::string_view aText, std::string_view aFolder, core::skill_source aSource, std::string aOrigin, std::vector<std::string> aSupporting,
										 std::vector<core::skill_file> aFiles = { })
		-> std::optional<skill_document>;

	/// \brief Every skill a prompt can name: `Catalog` is
	/// `core::merge_skill_catalog`'s order and `Documents` is parallel to it.
	struct skill_library
	{
		std::vector<core::skill_entry> Catalog;
		std::vector<skill_document>    Documents;
		/// Why the repository's skills are missing, when they are.
		std::optional<std::string> RepositoryNote;

		auto operator<=>(const skill_library&) const = default;
	};
	[[nodiscard]] auto make_skill_library(std::vector<skill_document> aPersonal, std::vector<skill_document> aRepository, std::optional<std::string> aRepositoryNote = std::nullopt)
		-> skill_library;

	/// \brief The skills some prompt texts name, and the note for names that
	/// matched none.
	struct skill_guidance
	{
		std::vector<std::size_t>   Skills;
		std::optional<std::string> Note;

		[[nodiscard]] auto empty() const noexcept -> bool { return Skills.empty(); }
		auto               operator<=>(const skill_guidance&) const = default;
	};
	[[nodiscard]] auto resolve_skill_guidance(const skill_library& aLibrary, std::span<const std::string_view> aTexts) -> skill_guidance;

	/// \brief The named skills as a launch takes them: each whole `SKILL.md`
	/// and the supporting files the host read. The launch stages them or
	/// copies them (`build_agent_launch`).
	[[nodiscard]] auto inline_skills(const skill_library& aLibrary, const skill_guidance& aGuidance) -> std::vector<core::supplement_skill>;
	/// \brief The line a prompt that names skills ends with, telling the run
	/// what the `skill.N` fields are, whichever way the skills reach it.
	[[nodiscard]] auto inline_skill_directive() -> std::string_view;

	/// \brief [[BPR-2463]]. The agent a prompt's run would use, for the
	/// settings preview: its name as the agent menus show it, what it
	/// speaks, and its Skills setting.
	struct skill_preview_agent
	{
		std::string          Name;
		core::agent_protocol Protocol = core::agent_protocol::claude_stream_json;
		core::skill_delivery Setting  = core::skill_delivery::native;

		auto operator<=>(const skill_preview_agent&) const = default;
	};

	/// \brief [[BPR-1917]]. What a writing hook's run receives, for the
	/// settings preview: the contract, the instructions, the skills they name
	/// as the run would get them, and where the request's evidence goes.
	struct writing_hook_preview
	{
		std::string    Text;
		skill_guidance Guidance;
		/// [[BPR-2463]]. How the named skills reach a run of the agent, in
		/// one or two sentences: which runs load them and which get a copy,
		/// and why. Empty when none is named.
		std::string Delivery;
		auto        operator<=>(const writing_hook_preview&) const = default;
	};
	/// Editor rendering of the same flow and conditions used by the request.
	[[nodiscard]] auto preview_flow_prompt(const core::writing_hook_settings& aSettings, core::flow_prompt aKey, std::string_view aText, const skill_library& aLibrary, const skill_preview_agent& aAgent) -> writing_hook_preview;
	[[nodiscard]] auto preview_writing_hook(core::writing_hook aHook, std::string_view aInstructions, const skill_library& aLibrary, const skill_preview_agent& aAgent = { })
		-> writing_hook_preview;
}

#endif
