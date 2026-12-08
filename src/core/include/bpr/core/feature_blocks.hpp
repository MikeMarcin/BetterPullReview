#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_FEATURE_BLOCKS_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_FEATURE_BLOCKS_HPP

#include "bpr/core/local_comment.hpp"
#include "bpr/core/markdown_code.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief [[BPR-2222]], RFC-BPR-0129. The blocks a Feature's contract asks
/// for, read out of an answer, and the action each unlocks.
///
/// \details Feature trust: a block is honoured only when its request
/// declared its Feature. An undeclared block is plain code and unlocks
/// nothing, so neither the agent nor material it read can bring in an
/// action the person's prompt did not ask for. A declared block that does
/// not parse unlocks nothing either; the rest of the Result still presents,
/// and the Feature is listed as missing so its surface can say the agent
/// gave none. Nothing here acts: Draft comment and Copy each wait for a
/// press, and Apply stays disabled with its reason (Q4).
namespace bpr::core {
	/// \brief A block's place: a file and lines numbered as the head has
	/// them, first to last.
	struct feature_block_place
	{
		std::string   Path;
		std::uint32_t First = 0U;
		std::uint32_t Last  = 0U;

		auto operator<=>(const feature_block_place&) const = default;
	};

	/// \brief What one block unlocks.
	enum class feature_block_action : std::uint8_t {
		/// Plain code: undeclared, or declared and malformed.
		none,
		/// Suggested comment: a draft whose body is the block's text, at the
		/// block's place, or on the pull request or the conversation asked
		/// about when it names none.
		draft_comment,
		/// Suggested change: a draft comment's suggestion at its lines.
		draft_suggestion,
		/// Proposed fix: the patch, shown as a diff to copy.
		copy_patch,
	};
	[[nodiscard]] auto stable_name(feature_block_action aAction) noexcept -> std::string_view;

	/// \brief Why a block unlocks nothing.
	enum class feature_block_problem : std::uint8_t {
		none,
		/// The request did not declare its Feature.
		undeclared,
		/// The fence is never closed.
		unclosed,
		/// It holds nothing.
		empty,
		/// A place that does not read as `path:line` or `path:first-last`.
		bad_place,
		/// A Suggested change with no place of its own or from its item.
		no_place,
		/// A Proposed fix that is not a unified diff.
		not_a_patch,
	};
	[[nodiscard]] auto stable_name(feature_block_problem aProblem) noexcept -> std::string_view;

	/// \brief One fenced block whose info string names a Feature's block.
	struct feature_block
	{
		/// The Feature's name.
		std::string Feature;
		/// The bytes of the whole block in the answer, fences included.
		std::size_t Begin = 0U;
		std::size_t End   = 0U;
		/// What the block holds, without its fences.
		std::string                        Text;
		std::optional<feature_block_place> Place;
		/// The request declared its Feature.
		bool                  Declared = false;
		feature_block_action  Action   = feature_block_action::none;
		feature_block_problem Problem  = feature_block_problem::none;

		auto operator<=>(const feature_block&) const = default;
	};

	/// \brief An answer's Feature blocks.
	struct feature_blocks
	{
		/// In the answer's order.
		std::vector<feature_block> Blocks;
		/// Each declared block Feature the answer gave no usable block for,
		/// in declared order: its surface says the agent gave none.
		std::vector<std::string> Missing;

		auto operator<=>(const feature_blocks&) const = default;
	};

	/// \brief The longest answer read for blocks; past it nothing is read.
	inline constexpr std::size_t maximum_feature_answer_bytes = 512U * 1024U;

	/// \brief Reads every Feature block of `aAnswer`.
	///
	/// \details A block is a code fence of three or more backticks or tildes,
	/// closed by the same character at least as many times. Its info
	/// string's first word names the Feature's block (`feature_of_block`);
	/// the rest of the info string is its place, bare or in backticks. A
	/// Suggested change with no place takes the place line of the report
	/// item it sits under: a line that is only a place in backticks, since
	/// the item's last heading. The contents of every fenced block are
	/// skipped, so a block inside a comment's block is part of that comment.
	/// \param aDeclared The block Features the request declared, by name.
	[[nodiscard]] auto read_feature_blocks(std::string_view aAnswer, std::span<const std::string> aDeclared) -> feature_blocks;

	/// \brief Reads `path:line` or `path:first-last`, bare or in backticks.
	[[nodiscard]] auto read_feature_block_place(std::string_view aText) -> std::optional<feature_block_place>;

	/// \brief Why a Proposed fix's Apply is disabled (Q4): the app has no
	/// folder it may write to until RFC-BPR-0115's local-draft worktree.
	[[nodiscard]] auto proposed_fix_apply_refusal() noexcept -> std::string_view;

	/// \brief The keep action of a Suggested comment or Suggested change
	/// block (`decide_keep`'s rule over the host's facts about its place),
	/// or none for a block that unlocks no draft.
	[[nodiscard]] auto feature_block_keep(const feature_block& aBlock, const keep_facts& aFacts) noexcept -> std::optional<keep_choice>;

	/// \brief [[BPR-2227]]. Which of `aBlocks` each fenced block a reader
	/// drew of `aFences` is, by the fence's ordinal: the k-th fence whose
	/// info string names a Feature's block is that Feature's k-th block when
	/// its text is the block's. A fence that is no Feature block, or whose
	/// text differs, is none, and shows as plain code.
	[[nodiscard]] auto feature_blocks_by_fence(const feature_blocks& aBlocks, std::span<const markdown_fenced_code> aFences) -> std::vector<std::optional<std::size_t>>;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_FEATURE_BLOCKS_HPP
