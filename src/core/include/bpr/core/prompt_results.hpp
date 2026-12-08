#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_PROMPT_RESULTS_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_PROMPT_RESULTS_HPP

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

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
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_PROMPT_RESULTS_HPP
