#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_SKILL_DELIVERY_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_SKILL_DELIVERY_HPP

#include "bpr/core/agent_profile.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief [[BPR-2463]]. How a skill a prompt names reaches a run: loaded by
/// the agent itself from a folder staged for that run, or copied into the
/// request.
///
/// \details Owner, 2026-12-01: "Lets make native skill loading the default
/// and keep copying as a deprecated fallback setting in case the agent
/// doesn't support it." It supersedes the 2026-11-06 choice of copying for
/// every run ([[BPR-1916]]). Everything here is a value and a pure decision:
/// which route a run takes and why, what the staged folder holds, and which
/// of a skill's supporting files its `SKILL.md` names. The host reads the
/// files and makes the folder; it decides nothing.
namespace bpr::core {
	/// \brief An agent's Skills setting.
	enum class skill_delivery : std::uint8_t {
		/// The agent loads each named skill itself, from a folder staged
		/// for the run, with the skill's supporting files beside it. The
		/// default.
		native,
		/// Deprecated: each named skill's `SKILL.md`, and the supporting
		/// files it names, are copied into the request. For an agent whose
		/// launcher does not load a staged skill.
		copy,
	};
	[[nodiscard]] auto stable_name(skill_delivery aDelivery) noexcept -> std::string_view;
	[[nodiscard]] auto parse_skill_delivery(std::string_view aName) noexcept -> std::optional<skill_delivery>;

	/// \brief What a run may do, as far as reading a skill's files goes.
	enum class skill_run_tools : std::uint8_t {
		/// A tool-free writing run: nothing can read a file.
		none,
		/// A read-only run ([[BPR-1900]]).
		read_only,
		/// The Agent tab's run, with the agent's own tools.
		full,
	};

	/// \brief Why a run copies its skills although loading them was asked,
	/// or because copying was asked.
	enum class skill_copy_reason : std::uint8_t {
		/// The agent's Skills setting says so.
		chosen,
		/// The run has no tools, so it could not read a skill's supporting
		/// files from a folder.
		tool_free,
		/// The agent has no way to load only the skills a prompt names:
		/// Codex offers its model every installed skill and takes no folder
		/// of its own for a run, and the plain-text harness has no skills.
		agent_kind,
		/// A named skill runs a command as it loads (`` !`command` ``).
		/// Loaded natively, that command would run before the agent is
		/// asked anything and outside every allowlist; copied, it is text.
		runs_commands,
	};
	[[nodiscard]] auto stable_name(skill_copy_reason aReason) noexcept -> std::string_view;
	/// \brief One sentence for the person, ending in a full stop.
	[[nodiscard]] auto describe(skill_copy_reason aReason) noexcept -> std::string_view;

	/// \brief The route one run takes, and why it copies when it does.
	struct skill_delivery_decision
	{
		skill_delivery                   Route = skill_delivery::native;
		std::optional<skill_copy_reason> Reason;

		auto operator<=>(const skill_delivery_decision&) const = default;
	};

	/// \brief Decides the route for one run.
	///
	/// \details Native only for Claude Code's stream JSON with tools, a
	/// native setting and no named skill that runs a command as it loads.
	/// The reasons are checked in the order of `skill_copy_reason`, so a
	/// person who chose copying is told that and nothing else.
	[[nodiscard]] auto decide_skill_delivery(skill_delivery aSetting, agent_protocol aProtocol, skill_run_tools aTools, bool aRunsCommands) noexcept -> skill_delivery_decision;

	/// \brief Whether a `SKILL.md` runs a command as it loads: it holds
	/// `` !` `` or a fence opened as `` ```! ``. Deliberately wider than
	/// Claude Code's own syntax: a staged skill never holds either.
	[[nodiscard]] auto skill_runs_commands(std::string_view aText) noexcept -> bool;

	/// \brief One file of a skill folder other than its `SKILL.md`.
	struct skill_file
	{
		/// Relative to the skill's folder, with `/` between its parts.
		std::string Path;
		/// The file's bytes, which need not be text.
		std::string Bytes;

		auto operator<=>(const skill_file&) const = default;
	};

	/// \brief The largest supporting file kept for one skill.
	inline constexpr std::size_t maximum_skill_file_bytes = 64U * 1024U;
	/// \brief The most bytes of supporting files kept for one skill.
	inline constexpr std::size_t maximum_skill_files_bytes = 256U * 1024U;
	/// \brief The most supporting files kept for one skill.
	inline constexpr std::size_t maximum_skill_files = 24U;
	/// \brief The longest supporting file path.
	inline constexpr std::size_t maximum_skill_file_path_bytes = 512U;
	/// \brief [[BPR-1916]]. The most of one `SKILL.md` a request copies.
	inline constexpr std::size_t maximum_copied_skill_bytes = 32U * 1024U;
	/// \brief The largest supporting file copied into a request.
	inline constexpr std::size_t maximum_copied_skill_file_bytes = 16U * 1024U;
	/// \brief The most bytes of supporting files one request copies, over
	/// all its skills.
	inline constexpr std::size_t maximum_copied_skill_files_bytes = 64U * 1024U;

	/// \brief Whether a supporting file may be written under a staged
	/// folder by this path: relative, at most four parts, each a plain name
	/// (no `.`, `..`, empty part, backslash, colon or control character),
	/// not `SKILL.md` itself, and within `maximum_skill_file_path_bytes`.
	[[nodiscard]] auto valid_skill_file_path(std::string_view aPath) noexcept -> bool;

	/// \brief Whether a skill's files are within every bound above and each
	/// has a valid path, once.
	[[nodiscard]] auto valid_skill_files(std::span<const skill_file> aFiles) noexcept -> bool;

	/// \brief The files a `SKILL.md` names: those whose path stands in its
	/// text, in the order given. A path counts only where it is not part of
	/// a longer path or word.
	[[nodiscard]] auto linked_skill_files(std::string_view aText, std::span<const skill_file> aFiles) -> std::vector<std::size_t>;

	/// \brief The linked files a request copies: text only (UTF-8, no NUL),
	/// each at most `maximum_copied_skill_file_bytes`, until `aBudget`
	/// (what is left of `maximum_copied_skill_files_bytes`) is spent. The
	/// budget is reduced by what is taken.
	[[nodiscard]] auto copied_skill_files(std::string_view aText, std::span<const skill_file> aFiles, std::size_t& aBudget) -> std::vector<std::size_t>;

	/// \brief The plugin a staged folder is, as Claude Code names it.
	inline constexpr std::string_view skill_stage_plugin = "bpr-skills";
	/// \brief The staged skill that carries several named skills at once.
	inline constexpr std::string_view skill_stage_entry = "named-skills";
	/// \brief Stands in a launch's arguments where the staged folder's path
	/// goes; the agent adapter makes the folder and puts its path there.
	inline constexpr std::string_view skill_stage_placeholder = "{bpr-skill-stage}";

	/// \brief One named skill, as it is staged.
	struct skill_stage_input
	{
		std::string Name;
		std::string Description;
		/// The whole `SKILL.md`.
		std::string             Text;
		std::vector<skill_file> Files;

		auto operator<=>(const skill_stage_input&) const = default;
	};

	/// \brief A folder staged for one run: a Claude Code plugin that holds
	/// only the skills the run's prompt names.
	struct skill_stage
	{
		/// The command that loads them, without its slash:
		/// `bpr-skills:NAME`, or `bpr-skills:named-skills` for several.
		std::string Command;
		/// Every file of the folder, relative to it.
		std::vector<skill_file> Files;

		auto operator<=>(const skill_stage&) const = default;
	};

	/// \brief Plans the staged folder for the named skills, or nothing when
	/// there are none or a name is not a skill name.
	///
	/// \details One skill is staged as itself, so its own relative paths
	/// resolve against the base directory Claude Code reports for it.
	/// Several are staged as one skill, `named-skills`, whose text holds
	/// each skill's text under its name and folder, because only one
	/// command can lead a message. Every staged `SKILL.md` gets front
	/// matter made here, holding only its name, its description and
	/// `disable-model-invocation`: whatever the original granted or asked
	/// for (`allowed-tools`, hooks, a model, a forked context) is not
	/// carried. A file with an invalid path is left out.
	[[nodiscard]] auto plan_skill_stage(std::span<const skill_stage_input> aSkills) -> std::optional<skill_stage>;

	/// \brief What a run is told about its skills, as the request's
	/// `skill.delivery` and `skill.use` fields.
	[[nodiscard]] auto skill_use_words(skill_delivery aRoute) noexcept -> std::string_view;
}

#endif
