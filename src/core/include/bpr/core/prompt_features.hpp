#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_PROMPT_FEATURES_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_PROMPT_FEATURES_HPP

#include "bpr/core/review_preparation.hpp"
#include "bpr/core/skill_references.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief [[BPR-2264]], ahead of RFC-BPR-0129. Features: named, built-in
/// add-ons a prompt or a skill names as `/bpr:<name>`.
///
/// \details The owner, 2026-11-18: "there should be mostly immutable
/// features but we can have some editable features using the prompt library
/// to edit them." Every Feature is immutable unless this registry marks it
/// editable; an editable Feature's text is one of the profile's prompt
/// overrides (`Hook`), edited in Settings › Prompts. `writing-style` is the
/// first Feature; [[BPR-2270]] `comment-labels` is the second. A reference stays in the text as
/// written; the Feature's text rides after the request's own instructions,
/// once however often it is named. Only the person's own text (a template,
/// an override, a skill they installed) can name one: values substituted
/// from pull request data are never read for references.
namespace bpr::core {
	/// \brief The Writing style Feature's name.
	inline constexpr std::string_view writing_style_feature = "writing-style";
	/// \brief [[BPR-2270]]. The Comment labels Feature's name.
	/// \details Owner, 2026-11-18: "Maybe the comment tag is another editable
	/// feature defaulted to our conventional comments".
	inline constexpr std::string_view comment_labels_feature = "comment-labels";

	/// \brief [[BPR-2222]], RFC-BPR-0129. The Suggested comment Feature's name.
	inline constexpr std::string_view suggested_comment_feature = "suggested-comment";
	/// \brief [[BPR-2222]]. The Suggested change Feature's name.
	inline constexpr std::string_view suggested_change_feature = "suggested-change";
	/// \brief [[BPR-2222]]. The Proposed fix Feature's name.
	inline constexpr std::string_view proposed_fix_feature = "proposed-fix";

	/// \brief [[BPR-2222]]. How a Feature comes to ride on a request.
	enum class prompt_feature_attachment : std::uint8_t {
		/// By who reads the answer (`application::prompt_features_for`), and
		/// also when own text names it: the two editable Features.
		audience,
		/// Only when the prompt's own text or the person's typed words name
		/// it (`/bpr:<name>`): the three block Features. Its contract is
		/// fixed, and its block is honoured only when the request declared it.
		referenced,
	};

	/// \brief One Feature.
	struct prompt_feature
	{
		std::string_view Name;
		/// The person may change its text in Settings › Prompts.
		bool Editable = false;
		/// Where an editable Feature's text is kept: one of the profile's
		/// prompt overrides. None for an immutable Feature.
		std::optional<writing_hook> Hook;
		/// [[BPR-2270]]. A blank override (`writing_blank`, not empty) turns
		/// the Feature off, so nothing is sent for it; empty is the shipped
		/// text. Owner, 2026-11-18: "could be a user just blanks that out
		/// because they want all plain comments".
		bool BlankTurnsOff = false;
		/// [[BPR-2222]]. How it is attached.
		prompt_feature_attachment Attachment = prompt_feature_attachment::audience;
		/// [[BPR-2222]]. What the product calls it ("Suggested comment").
		/// Never "skill".
		std::string_view Label;
		/// [[BPR-2222]]. One line on what it unlocks, for the picker and the
		/// export's guide.
		std::string_view Description;
		/// [[BPR-2222]]. An immutable Feature's contract, appended verbatim
		/// after the Result's (class 4); empty for an editable Feature, whose
		/// text is its override or its shipped text.
		std::string_view Contract;
		/// [[BPR-2222]]. The contract's revision.
		std::uint32_t Revision = 1U;
		/// [[BPR-2222]]. The info string's first word that opens its block
		/// after a code fence. Empty for an editable Feature, which writes no
		/// block.
		std::string_view Block;
	};

	/// \brief [[BPR-2270]]. What a Feature that `BlankTurnsOff` keeps when the
	/// person clears its text: blank, so it is not the empty override that
	/// means the shipped text.
	inline constexpr std::string_view blank_feature_override = "\n";

	/// \brief Every Feature, in the order the Prompts library lists them.
	[[nodiscard]] auto prompt_features() noexcept -> std::span<const prompt_feature>;
	/// \brief The Feature a name (without `bpr:`) names, or none.
	[[nodiscard]] auto find_prompt_feature(std::string_view aName) noexcept -> const prompt_feature*;
	/// \brief The Feature whose text a prompt override keeps, or none.
	[[nodiscard]] auto feature_of_hook(writing_hook aHook) noexcept -> const prompt_feature*;
	/// \brief The Features the texts name, each once, in first-reference
	/// order. A `/bpr:<name>` that no Feature answers is left out.
	[[nodiscard]] auto referenced_features(std::span<const std::string_view> aTexts) -> std::vector<std::string>;
	/// \brief [[BPR-2222]]. The Feature whose block an info string's first
	/// word opens, or none.
	[[nodiscard]] auto feature_of_block(std::string_view aInfoWord) noexcept -> const prompt_feature*;
}

#endif
