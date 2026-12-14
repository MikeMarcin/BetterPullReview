#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_PROMPT_RESULTS_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_PROMPT_RESULTS_HPP

#include "bpr/core/review_preparation.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief RFC-BPR-0129 milestone 1 ([[BPR-2222]]). The Result catalog: what
/// a prompt produces, as a fixed output contract plus the app action it
/// unlocks.
///
/// \details The owner, 2026-11-16: "It's confusing to call these skills."
/// A prompt has exactly one Result, a field of its own beside its text. The
/// application defines every Result; people cannot author their own (owner,
/// "built-in only"). Each Result belongs to one family, whose read-only
/// contract every run of that family carries, and names the Features its
/// output can carry. Where a Result may be placed is decided in
/// `prompt_macro.hpp` (`prompt_result_allowed`), beside the places.
namespace bpr::core {
	inline constexpr std::string_view shorten_instructions = "Make this text shorter. Remove repetition and filler. Keep the author's meaning, tone, technical details, code and links intact. Return the original if it is already concise.";

	/// \brief The read-only rules shared by every run of one family.
	enum class prompt_family : std::uint8_t {
		agent_tab,
		writing,
		tour,
		local_draft,
	};
	inline constexpr std::size_t prompt_family_count = 4U;
	/// \brief `agent-tab`, `writing`, `tour`, `local-draft`.
	[[nodiscard]] auto stable_name(prompt_family aFamily) noexcept -> std::string_view;

	/// \brief What a prompt produces. The owner's eight and the six added by
	/// O1, so every shape the application parses has a contract.
	enum class prompt_result : std::uint8_t {
		answer,
		findings_report,
		report,
		thread_claims,
		line_suggestion,
		tour_reply,
		tour_draft,
		tour_outline,
		tour_stop_comment,
		rewrite_text,
		description,
		commit_message,
		draft_proposals,
		check_plan_report,
	};
	inline constexpr std::size_t prompt_result_count = 14U;
	/// \brief The Result's stable name: `answer`, `findings-report`, ...
	[[nodiscard]] auto stable_name(prompt_result aResult) noexcept -> std::string_view;
	/// \brief The Result a stable name names, or none.
	[[nodiscard]] auto find_prompt_result(std::string_view aName) noexcept -> std::optional<prompt_result>;

	/// \brief One Result of the catalog.
	struct prompt_result_entry
	{
		prompt_result Result = prompt_result::answer;
		/// What the product calls it ("Findings report"). Never "skill".
		std::string_view Label;
		/// One line on what it produces, for the export's guide.
		std::string_view Description;
		prompt_family    Family = prompt_family::agent_tab;
		/// The contract's identity: what the application parses.
		std::string_view Contract;
		/// The contract's revision. A contract is not a prompt's text: a
		/// new revision reaches every prompt at once.
		std::uint32_t Revision = 1U;
		/// The output is one JSON object, which can carry no Feature block.
		bool Json = false;
		/// The Features whose blocks its output can carry, by name, in the
		/// catalog's order.
		std::span<const std::string_view> Features;
		/// Where its output opens, in words.
		std::string_view OpensAs;
	};

	/// \brief Every Result, in `prompt_result` order.
	[[nodiscard]] auto prompt_results() noexcept -> std::span<const prompt_result_entry>;
	/// \brief The catalog entry of one Result.
	[[nodiscard]] auto result_entry(prompt_result aResult) noexcept -> const prompt_result_entry&;
	/// \brief Whether the Result's output can carry the Feature's block.
	[[nodiscard]] auto result_carries_feature(prompt_result aResult, std::string_view aFeature) noexcept -> bool;

	/// \brief Why a Feature cannot be named in a prompt with a Result, for
	/// the picker's disabled row and the editor's refusal.
	enum class feature_refusal : std::uint8_t {
		/// No Feature has that name.
		unknown,
		/// The Result answers one JSON object, which carries no block.
		json_result,
		/// The Result's output has no place for that Feature's block.
		not_carried,
	};
	/// \brief `unknown`, `json-result`, `not-carried`.
	[[nodiscard]] auto stable_name(feature_refusal aRefusal) noexcept -> std::string_view;
	/// \brief Why `aFeature` may not be named with `aResult`, or none when it
	/// may. An editable Feature (attached by audience) may be named with any
	/// Result that is not JSON; a block Feature only with a Result that
	/// carries it.
	[[nodiscard]] auto feature_refusal_for(prompt_result aResult, std::string_view aFeature) noexcept -> std::optional<feature_refusal>;
	/// \brief The refusal in words, naming the Feature and the Result: the
	/// picker row's tooltip and accessible description.
	[[nodiscard]] auto feature_refusal_text(feature_refusal aRefusal, prompt_result aResult, std::string_view aFeature) -> std::string;

	/// \brief [[BPR-2223]], RFC-BPR-0129 AC05. One Feature row of the `/`
	/// picker, beside the person's and the repository's skills.
	struct feature_completion
	{
		/// What replaces the typed text after the slash: `bpr:<name>`.
		std::string Insert;
		/// The Feature's name in the registry (`prompt_features.hpp`).
		std::string_view Name;
		/// Why it cannot be named with the Result: the row is listed
		/// disabled and says `feature_refusal_text`. None: it may be chosen.
		std::optional<feature_refusal> Refusal;

		auto operator<=>(const feature_completion&) const = default;
	};
	/// \brief The Feature rows for a typed prefix (after the slash), in the
	/// registry's order: every Feature whose name starts with it, or with
	/// what follows `bpr:`. An empty prefix and any start of `bpr:` list them
	/// all, so `/bpr:` narrows the picker to Features; a `repo:` or
	/// `personal:` prefix lists none. With a Result, a Feature it cannot
	/// carry is listed with its refusal (every Feature, for a JSON Result
	/// such as a tour chat's Tour reply); with none, every row may be chosen.
	[[nodiscard]] auto complete_feature_references(std::string_view aPrefix, std::optional<prompt_result> aResult) -> std::vector<feature_completion>;

	/// \brief [[BPR-2223]]. The Result a system prompt's flow reads, fixed
	/// (RFC-BPR-0129, "Every prompt, by ID"): what Settings › Prompts shows
	/// read-only above its text, and what its `/` picker checks Features
	/// against. None for the two editable Features' texts, which are not
	/// prompts.
	[[nodiscard]] auto result_of_hook(writing_hook aHook) noexcept -> std::optional<prompt_result>;

	/// \brief [[BPR-2224]] A shipped prompt has one fixed Result. A former
	/// hook identifies the action whose presses now read this prompt.
	struct flow_definition
	{
		flow_prompt                 Key;
		std::string_view            Id;
		std::string_view            Name;
		prompt_result               Result;
		std::optional<writing_hook> Action;
		bool                        SuggestedComment = false;
	};
	[[nodiscard]] auto           flow_definitions() noexcept -> std::span<const flow_definition>;
	[[nodiscard]] auto           find_flow(std::string_view aId) noexcept -> std::optional<flow_prompt>;
	[[nodiscard]] auto           flow_of_hook(writing_hook aAction) noexcept -> std::optional<flow_prompt>;
	[[nodiscard]] constexpr auto feature_hook(const writing_hook aHook) noexcept -> bool
	{
		return aHook == writing_hook::writing_style || aHook == writing_hook::comment_labels;
	}
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_PROMPT_RESULTS_HPP
