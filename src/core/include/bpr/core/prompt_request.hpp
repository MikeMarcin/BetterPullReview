#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_PROMPT_REQUEST_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_PROMPT_REQUEST_HPP

#include "bpr/core/prompt_macro.hpp"
#include "bpr/core/prompt_results.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief [[BPR-2222]], RFC-BPR-0129 ("Nothing the agent is told is
/// hidden"). One request's instructions as one value: its classes 1 to 7,
/// in the order they are sent, which the prompt editor renders and the host
/// routes.
///
/// \details The prompt's text comes first, then its family's contract, its
/// Result's, and each Feature it declares, each once. Contracts are always
/// appended, so deleting every word of format guidance from the text cannot
/// stop the output from parsing. A Feature is declared only by the prompt's
/// own text or the person's typed words: never by a value substituted from
/// pull request data, and never by material (the brief, the diff, a
/// thread), which is not an input here at all. Class 8 (material) is listed
/// by field name and class 9 (the frame and the route) is documented once,
/// in `docs/architecture/ai-agent-boundary.md`.
namespace bpr::core {
	/// \brief The nine classes a request's bytes fall into.
	enum class prompt_request_class : std::uint8_t {
		/// 1. The prompt's text, editable.
		text = 1U,
		/// 2. The family contract, read-only.
		family_contract,
		/// 3. The Result's contract, read-only.
		result_contract,
		/// 4. Each Feature's contract (or an editable Feature's text).
		feature_contract,
		/// 5. The skills directive and each inlined skill.
		skills,
		/// 6. Text added for one agent kind.
		agent_addendum,
		/// 7. Text added while a grant is on.
		grant_addendum,
		/// 8. The run's material, listed by field name, never instruction.
		material,
		/// 9. Field names, separators, the envelope and the route.
		frame,
	};
	/// \brief `text`, `family-contract`, ... `frame`.
	[[nodiscard]] auto stable_name(prompt_request_class aClass) noexcept -> std::string_view;

	/// \brief One named piece of a request.
	struct prompt_request_part
	{
		prompt_request_class Class = prompt_request_class::text;
		/// What it is: the contract's identity, a Feature or skill name, the
		/// agent kind or the grant's condition. Empty for the text.
		std::string Name;
		/// Its revision, for a contract; zero otherwise.
		std::uint32_t Revision = 0U;
		std::string   Text;

		auto operator<=>(const prompt_request_part&) const = default;
	};

	/// \brief A named piece the host supplies: an editable Feature's text, a
	/// skill, an addendum.
	struct prompt_request_piece
	{
		std::string Name;
		std::string Text;

		auto operator<=>(const prompt_request_piece&) const = default;
	};

	/// \brief What one request is assembled from.
	struct prompt_request_input
	{
		prompt_result Result = prompt_result::answer;
		/// Class 1: the prompt's text as it is sent, references as written.
		std::string Text;
		/// The bytes of `Text` that values filled in
		/// (`prompt_expansion::Values`): never read for a Feature.
		std::vector<prompt_value_span> Values;
		/// The person's typed words, read for Features as the text is.
		std::string Typed;
		/// Class 2 and class 3 texts, as the host reads them from resources;
		/// a Result whose contract is the family's alone leaves it empty.
		std::string FamilyContract;
		std::string ResultContract;
		/// Class 4: the editable Features the request's audience brings, in
		/// order, after the block Features the text declares.
		std::vector<prompt_request_piece> AudienceFeatures;
		/// Class 5: the directive, then each inlined skill by name.
		std::string                       SkillsDirective;
		std::vector<prompt_request_piece> Skills;
		/// Class 6, by agent kind; class 7, by condition.
		std::vector<prompt_request_piece> AgentAddenda;
		std::vector<prompt_request_piece> GrantAddenda;
		/// Class 8: the material's field names, never their values.
		std::vector<std::string> Material;
		/// The text's own bound (RFC-BPR-0129, "Sizes"): 8 KiB for a macro or
		/// a former writing hook, 64 KiB for the typed question's prompt.
		std::size_t TextBound = maximum_prompt_template_bytes;
	};

	/// \brief A request's instructions, assembled.
	struct prompt_request
	{
		/// Classes 1 to 7, in the order sent.
		std::vector<prompt_request_part> Parts;
		/// The block Features declared, each once, in first-reference order.
		std::vector<std::string> Features;
		/// `/bpr:` names no Feature answers, each once: a composer sends them
		/// as typed text; the editor refuses to save.
		std::vector<std::string> UnknownFeatures;
		/// Features the Result cannot carry, each once: named but not
		/// declared, so their blocks unlock nothing.
		std::vector<std::string> RefusedFeatures;
		/// Class 8, by field name.
		std::vector<std::string> Material;
		/// The text is over its own bound.
		bool TextTooLong = false;
		/// Bytes of classes 2 to 7: what counts toward the request.
		std::size_t AppendedBytes = 0U;

		auto operator<=>(const prompt_request&) const = default;
	};

	/// \brief The Features `aText` names in its own words, skipping every
	/// reference a value touches, as skills are (`prompt_skill_text`).
	[[nodiscard]] auto own_feature_references(std::string_view aText, std::span<const prompt_value_span> aValues) -> std::vector<std::string>;

	/// \brief [[BPR-2223]]. What the prompt editor marks on a `/bpr:` reference.
	enum class feature_mark : std::uint8_t {
		/// No Feature has the name: the editor refuses to save, naming it; a
		/// composer sends it as typed text.
		unknown,
		/// The Feature was named before in the same text: it adds nothing,
		/// its contract is sent once.
		repeated,
		/// The Result cannot carry it: named, not declared, so its block
		/// unlocks nothing (`Refusal` says why).
		refused,
	};
	/// \brief `unknown`, `repeated`, `refused`.
	[[nodiscard]] auto stable_name(feature_mark aMark) noexcept -> std::string_view;

	/// \brief One marked `/bpr:` reference: the bytes it spans, from the slash.
	struct feature_reference_mark
	{
		std::size_t                    Begin = 0U;
		std::size_t                    End   = 0U;
		std::string                    Name;
		feature_mark                   Mark = feature_mark::unknown;
		std::optional<feature_refusal> Refusal;

		auto operator<=>(const feature_reference_mark&) const = default;
	};
	/// \brief Every `/bpr:` reference in a prompt's own text that the editor
	/// marks, in order: an unknown name each time it appears, a known one
	/// from its second time, and one `aResult` cannot carry (its first time).
	[[nodiscard]] auto feature_reference_marks(std::string_view aText, prompt_result aResult) -> std::vector<feature_reference_mark>;

	/// \brief Assembles one request's classes 1 to 7. Pure: equal inputs give
	/// equal requests.
	[[nodiscard]] auto assemble_prompt_request(const prompt_request_input& aInput) -> prompt_request;

	/// \brief The parts of `aRequest` from `aFrom` to `aTo`, inclusive, each
	/// separated by a blank line: what one route sends as one value.
	[[nodiscard]] auto render_prompt_request(const prompt_request& aRequest, prompt_request_class aFrom, prompt_request_class aTo) -> std::string;

	/// \brief The appended contracts of a request: classes 2 to 4, the
	/// instruction value an Agent tab turn sends after its text.
	[[nodiscard]] auto appended_contracts(const prompt_request& aRequest) -> std::string;

	/// \brief The Agent tab family contract's identity and revision.
	inline constexpr std::string_view agent_tab_contract_identity = "bpr.family.agent-tab";
	inline constexpr std::uint32_t    agent_tab_contract_revision = 1U;
	/// \brief The Agent tab family contract (owner, O2): the boundary, the
	/// `brief.*` legend, the conversation rule, "always answer in words" and
	/// no publishing. Every Agent tab turn carries it, whatever its text says.
	[[nodiscard]] auto agent_tab_contract() noexcept -> std::string_view;
	/// \brief [[BPR-2227]], RFC-BPR-0129 (AC03). The class 3 contract an
	/// Agent tab turn carries for its Result, so a prompt whose text says
	/// nothing of its form still answers in it: a Findings report's verdict,
	/// findings and findings block, a Report's shape (both in the shape
	/// brief.report_format gives) and Thread claims' claim words; empty for an
	/// Answer and every other Result.
	[[nodiscard]] auto agent_tab_result_contract(prompt_result aResult) noexcept -> std::string_view;
	/// \brief The family contract's identity.
	[[nodiscard]] auto family_contract_identity(prompt_family aFamily) noexcept -> std::string_view;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_PROMPT_REQUEST_HPP
