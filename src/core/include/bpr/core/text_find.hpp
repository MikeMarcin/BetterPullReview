#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_TEXT_FIND_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_TEXT_FIND_HPP

#include "bpr/core/diff_compute.hpp"
#include "bpr/core/source_search.hpp"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief [[BPR-2672]]. Find and replace in the text an editor holds.
///
/// \details The owner, 2026-12-18, of Author's Edit view: "Doesn't have find
/// and replace or just find in file." The matching is the source search's own
/// (`compile_source_match`, `scan_source_match`), so a query finds in the file
/// being edited exactly what it finds in a pane: the same case rule, the same
/// Whole Word edges and the same bounds. The query is always literal here: a
/// replacement has no pattern language, and a find that could match what its
/// replace cannot describe would be two rules. What a replace changes is an
/// edit of the editing model (`replace_ranges`), so it is one step of undo.
namespace bpr::core {
	/// \brief The matches of a query in a text, in order and apart.
	struct text_find_result
	{
		/// `complete` with every match; `result_limit` with the first
		/// `maximum_source_search_matches`; `idle` for an empty query;
		/// `invalid_input` for a query too long or not UTF-8; otherwise the
		/// matcher's refusal, with no match.
		source_search_status   Status = source_search_status::idle;
		std::vector<byte_span> Matches;
		auto                   operator==(const text_find_result&) const -> bool = default;
	};

	/// \brief Finds a literal query in a text. Regular expressions are never
	/// read here, whatever `aOptions` says.
	[[nodiscard]] auto find_in_text(std::string_view aText, std::string_view aQuery, source_search_options aOptions) -> text_find_result;

	/// \brief The match a find begins at: the first one starting at or after
	/// byte `aFrom`, and the first of all when none does. Nothing with no match.
	[[nodiscard]] auto first_match_from(std::span<const byte_span> aMatches, std::size_t aFrom) noexcept -> std::optional<std::size_t>;

	/// \brief Where Next or Previous goes.
	struct text_find_step
	{
		std::optional<std::size_t> At;
		/// The step passed the text's end (or, backward, its start).
		bool Wrapped                                         = false;
		auto operator==(const text_find_step&) const -> bool = default;
	};

	/// \brief The match Next or Previous goes to.
	/// \details From the match in front while `aSelection` is still that
	/// match: its neighbour, the first again after the last. Once the caret
	/// has been put elsewhere, from the caret: forward, the first match
	/// starting at or after the selection's start; backward, the last one
	/// starting before it. Nothing with no match.
	[[nodiscard]] auto step_text_find(std::span<const byte_span> aMatches, std::optional<std::size_t> aCurrent, byte_span aSelection, bool aForward) noexcept -> text_find_step;

	/// \brief Replace: the ranges one press changes, which is the match in
	/// front alone, or nothing with none in front.
	/// \details The editing model leaves the caret after the replacement
	/// (`replace_ranges`), and Find goes on from there, so a replacement that
	/// holds the query is not found again by the same press.
	[[nodiscard]] auto plan_replace(std::span<const byte_span> aMatches, std::optional<std::size_t> aCurrent) -> std::vector<byte_span>;

	/// \brief Replace All: every match.
	[[nodiscard]] auto plan_replace_all(std::span<const byte_span> aMatches) -> std::vector<byte_span>;

	/// \brief What the bar says after Replace All: "Replaced 12 matches",
	/// "Replaced 1 match".
	[[nodiscard]] auto replaced_words(std::size_t aCount) -> std::string;
}

#endif
