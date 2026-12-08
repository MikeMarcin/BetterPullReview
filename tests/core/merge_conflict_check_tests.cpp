// [[BPR-2328]]. The conflicting files a local merge check reports.
#include "bpr/core/merge_conflict_check.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr;
	using core::git_hash_algorithm;
	using core::merge_check_refusal;

	auto expect(const bool aCondition, const std::string_view aMessage) -> void
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	[[nodiscard]] auto sha1_tree() -> std::string { return std::string(40U, 'a'); }
	[[nodiscard]] auto sha256_tree() -> std::string { return std::string(64U, 'b'); }

	[[nodiscard]] auto output(const std::string& aTree, const std::vector<std::string>& aPaths) -> std::string
	{
		auto text = aTree;
		text.push_back('\0');
		for (const auto& path : aPaths) {
			text += path;
			text.push_back('\0');
		}
		return text;
	}

	void test_a_clean_merge_names_no_file()
	{
		const auto clean = core::parse_merge_check_output(output(sha1_tree(), { }), git_hash_algorithm::sha1, false);
		expect(clean && !clean->Conflicted && clean->Paths.empty(), "a clean merge is the tree name alone");
		const auto wide = core::parse_merge_check_output(output(sha256_tree(), { }), git_hash_algorithm::sha256, false);
		expect(wide && !wide->Conflicted, "a SHA-256 tree name is read for a SHA-256 repository");
	}

	void test_a_conflict_names_each_file_once_in_byte_order()
	{
		const auto paths = std::vector<std::string>{ "src/z.cpp", "README.md", "docs/a b.md", "bin/\xC3\xA9.dat" };
		const auto found = core::parse_merge_check_output(output(sha1_tree(), paths), git_hash_algorithm::sha1, true);
		expect(found && found->Conflicted, "a conflict is read");
		expect(found->Paths == std::vector<std::string>{ "README.md", "bin/\xC3\xA9.dat", "docs/a b.md", "src/z.cpp" }, "the paths are sorted by byte");
		const auto newline = core::parse_merge_check_output(output(sha1_tree(), { "odd\nname" }), git_hash_algorithm::sha1, true);
		expect(newline && newline->Paths.front() == "odd\nname", "NUL separation keeps a newline inside a name");
	}

	void test_anything_else_is_refused()
	{
		using enum merge_check_refusal;
		const auto refused = [](const std::string& aText, const bool aConflicted, const merge_check_refusal aWhy, const git_hash_algorithm aAlgorithm = git_hash_algorithm::sha1) {
			const auto parsed = core::parse_merge_check_output(aText, aAlgorithm, aConflicted);
			return !parsed && parsed.error() == aWhy;
		};
		expect(refused("", false, malformed), "empty output");
		expect(refused(sha1_tree(), false, malformed), "a tree name without its NUL");
		expect(refused(output(sha1_tree(), { "a" }).substr(0U, 42U), true, malformed), "a path without its NUL");
		expect(refused(output(std::string(40U, 'A'), { }), false, malformed), "an uppercase tree name");
		expect(refused(output(std::string(39U, 'a'), { }), false, malformed), "a short tree name");
		expect(refused(output(sha256_tree(), { }), false, malformed), "a SHA-256 name for a SHA-1 repository");
		expect(refused(output(sha1_tree(), { }), true, malformed), "a conflict that names no file");
		expect(refused(output(sha1_tree(), { "a.txt" }), false, malformed), "a clean merge that names a file");
		expect(refused(output(sha1_tree(), { "a.txt", "a.txt" }), true, malformed), "a file named twice");
		for (const auto* const path : { "", "/abs", "dir/", "a//b", "./a", "a/../b", "..", "a/." }) {
			expect(refused(output(sha1_tree(), { path }), true, malformed), "a path Git cannot name in a tree");
		}
		expect(refused(output(sha1_tree(), { std::string(core::maximum_merge_check_path_bytes + 1U, 'p') }), true, exceeded), "an overlong path");
		auto many = std::vector<std::string>{ };
		for (std::size_t index = 0U; index <= core::maximum_merge_check_paths; ++index) {
			many.push_back("f" + std::to_string(index));
		}
		expect(refused(output(sha1_tree(), many), true, exceeded), "more paths than the limit, never a partial list");
		many.pop_back();
		expect(core::parse_merge_check_output(output(sha1_tree(), many), git_hash_algorithm::sha1, true).has_value(), "exactly the limit is read");
		expect(refused(std::string(core::maximum_merge_check_output_bytes + 1U, 'x'), true, exceeded), "output past its bound");
	}
} // namespace

auto main() -> int
{
	test_a_clean_merge_names_no_file();
	test_a_conflict_names_each_file_once_in_byte_order();
	test_anything_else_is_refused();
	return EXIT_SUCCESS;
}
