#ifndef BPR_CORE_MERGE_CONFLICT_CHECK_HPP
#define BPR_CORE_MERGE_CONFLICT_CHECK_HPP

#include "bpr/core/epoch_model.hpp"

#include <compare>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief [[BPR-2328]]. The files a local merge check of a pull request's
/// base tip and head finds conflicting.
///
/// \details GitHub's API does not report which files conflict. The review's
/// Git cache can, when it holds both sides: `git merge-tree --write-tree
/// --name-only --no-messages -z <base> <head>` merges them without a working
/// tree and names each conflicting path once. The host runs it; this reads
/// its answer, refusing anything that is not exactly that shape.
namespace bpr::core {
	/// \brief The most conflicting paths a check reports. More is refused
	/// rather than cut short: a partial list would read as the whole.
	inline constexpr std::size_t maximum_merge_check_paths = 1000U;
	/// \brief The longest path accepted, as Git tree entries are bounded.
	inline constexpr std::size_t maximum_merge_check_path_bytes = 4096U;
	/// \brief The most output a check may write: the tree name and every
	/// path at their limits, with separators.
	inline constexpr std::size_t maximum_merge_check_output_bytes = 65U + maximum_merge_check_paths * (maximum_merge_check_path_bytes + 1U);

	/// \brief What a merge check found: no conflict, or the conflicting
	/// paths in byte order, each once.
	struct merge_check_result
	{
		bool                     Conflicted = false;
		std::vector<std::string> Paths;

		auto operator<=>(const merge_check_result&) const = default;
	};

	enum class merge_check_refusal : std::uint8_t {
		/// The output is not one tree name and NUL-terminated paths, or a
		/// path is empty, absolute, or names `.`, `..` or an empty component.
		malformed,
		/// More paths, or a longer path, than the limits above.
		exceeded,
	};

	/// \brief Reads `git merge-tree --write-tree --name-only --no-messages -z`.
	///
	/// \details `aConflicted` is Git's exit status: 1 for a conflict, 0 for a
	/// clean merge. The output is the merged tree's name in `aAlgorithm`, a
	/// NUL, and, only for a conflict, at least one path each followed by a
	/// NUL. Paths come back sorted; a repeated path is malformed, since Git
	/// names each once.
	[[nodiscard]] auto parse_merge_check_output(
		std::string_view   aOutput,
		git_hash_algorithm aAlgorithm,
		bool               aConflicted) -> std::expected<merge_check_result, merge_check_refusal>;
} // namespace bpr::core

#endif // BPR_CORE_MERGE_CONFLICT_CHECK_HPP
