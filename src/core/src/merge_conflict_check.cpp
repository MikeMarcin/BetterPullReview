#include "bpr/core/merge_conflict_check.hpp"

#include <algorithm>
#include <utility>

namespace bpr::core {
	namespace {
		/// \brief A repository-relative path Git could name in a tree.
		[[nodiscard]] auto relative_tree_path(const std::string_view aPath) noexcept -> bool
		{
			if (aPath.empty() || aPath.front() == '/' || aPath.back() == '/') {
				return false;
			}
			auto rest = aPath;
			while (true) {
				const auto slash     = rest.find('/');
				const auto component = rest.substr(0U, slash);
				if (component.empty() || component == "." || component == "..") {
					return false;
				}
				if (slash == std::string_view::npos) {
					return true;
				}
				rest.remove_prefix(slash + 1U);
			}
		}
	} // namespace

	auto parse_merge_check_output(
		const std::string_view   aOutput,
		const git_hash_algorithm aAlgorithm,
		const bool               aConflicted) -> std::expected<merge_check_result, merge_check_refusal>
	{
		if (aOutput.size() > maximum_merge_check_output_bytes) {
			return std::unexpected{ merge_check_refusal::exceeded };
		}
		if (aOutput.empty() || aOutput.back() != '\0') {
			return std::unexpected{ merge_check_refusal::malformed };
		}
		auto       rest = aOutput;
		const auto take = [&rest] {
			const auto end    = rest.find('\0');
			const auto record = rest.substr(0U, end);
			rest.remove_prefix(end + 1U);
			return record;
		};
		const auto treeName = take();
		const auto tree     = parse_git_tree_oid(treeName);
		if (!tree.has_value() || tree->algorithm() != aAlgorithm || canonical_hex(*tree).view() != treeName) {
			return std::unexpected{ merge_check_refusal::malformed };
		}
		auto result = merge_check_result{ .Conflicted = aConflicted, .Paths = { } };
		while (!rest.empty()) {
			const auto path = take();
			if (path.size() > maximum_merge_check_path_bytes || result.Paths.size() == maximum_merge_check_paths) {
				return std::unexpected{ merge_check_refusal::exceeded };
			}
			if (!relative_tree_path(path)) {
				return std::unexpected{ merge_check_refusal::malformed };
			}
			result.Paths.emplace_back(path);
		}
		if (aConflicted == result.Paths.empty()) {
			return std::unexpected{ merge_check_refusal::malformed };
		}
		std::ranges::sort(result.Paths);
		if (std::ranges::adjacent_find(result.Paths) != result.Paths.end()) {
			return std::unexpected{ merge_check_refusal::malformed };
		}
		return result;
	}
} // namespace bpr::core
