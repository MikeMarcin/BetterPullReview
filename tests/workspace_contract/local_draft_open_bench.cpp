#include "../git_contract/windows_system_root.hpp"
#include "../sqlite_contract/scratch_root.hpp"
#include "../support/test_expectation.hpp"
#include "bpr/adapters/git/installed_git_publication.hpp"
#include "bpr/adapters/sqlite/storage_root.hpp"
#include "bpr/adapters/workspace/local_workspace_source.hpp"
#include "bpr/application/local_draft_discovery.hpp"
#include "counting_workspace_source.hpp"
#include "workspace_fixture.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief [[BPR-2593]]. Measures opening a found worktree: reading it the way
/// accepting it and then opening its draft did (every file read and hashed,
/// twice), against reading it once with Git's index vouching for unchanged
/// files. Reports numbers; asserts only that both list the same edits, never
/// a wall-clock threshold. Run by hand (target `bench_local_draft_open`):
/// `build/dev/tests/workspace_contract/local_draft_open --git GIT [--files N] [--bytes B]`.
namespace {
	using namespace bpr;
	using clock_type = std::chrono::steady_clock;
	using tests::expect;
	using tests::workspace_contract::write_file;

	struct run
	{
		double                                     Milliseconds = 0.0;
		tests::workspace_contract::workspace_reads Reads;
		application::local_draft_discovery         Discovery;
	};

	auto option(const int aArgc, char** aArgv, const std::string_view aName, const std::uint64_t aDefault) -> std::uint64_t
	{
		for (int index = 1; index + 1 < aArgc; ++index) {
			if (std::string_view{ aArgv[index] } == aName) {
				return std::stoull(aArgv[index + 1]);
			}
		}
		return aDefault;
	}
}

auto main(int argc, char** argv) -> int
{
	const auto git = tests::workspace_contract::git_from(argc, argv);
	if (!git) {
		std::cout << "local-draft-open-bench:skipped (no Git)\n";
		return EXIT_SUCCESS;
	}
	const auto files   = option(argc, argv, "--files", 5'000U);
	const auto bytes   = option(argc, argv, "--bytes", 8'192U);
	auto       scratch = tests::sqlite_contract::scratch_root{ "local-draft-open-bench" };
	const auto root    = std::filesystem::canonical(scratch.path());
	const auto clone   = root / "large";
	std::filesystem::create_directories(clone);
	(*git)(clone, { "init", "--quiet", "-b", "feature" });
	for (std::uint64_t index = 0; index < files; ++index) {
		write_file(clone / ("dir-" + std::to_string(index / 100U)) / ("file-" + std::to_string(index) + ".txt"), std::string(bytes, static_cast<char>('a' + (index % 26U))));
	}
	(*git)(clone, { "add", "-A" });
	(*git)(clone, { "commit", "--quiet", "-m", "large" });
	(*git)(clone, { "remote", "add", "origin", "https://github.com/acme/large.git" });
	// Checked out an hour ago; Git has since refreshed its index, as any
	// `git status` does.
	const auto past = std::chrono::floor<std::chrono::seconds>(std::filesystem::file_time_type::clock::now() - std::chrono::hours{ 1 });
	for (auto entry = std::filesystem::recursive_directory_iterator{ clone }; entry != std::filesystem::recursive_directory_iterator{ }; ++entry) {
		if (entry->path().filename() == ".git") {
			entry.disable_recursion_pending();
		} else if (entry->is_regular_file()) {
			std::filesystem::last_write_time(entry->path(), past);
		}
	}
	(*git)(clone, { "update-index", "-q", "--refresh" });
	write_file(clone / "dir-0" / "file-0.txt", "edited\n");

	const auto isolation = root / "reader";
	expect(adapters::sqlite::create_storage_root_owner_private(isolation), "the reader's private root");
	auto reader = adapters::git::make_installed_git_local_draft_reader({
		.GitExecutable     = std::filesystem::canonical(std::filesystem::path{ argv[2] }),
		.IsolationRoot     = std::filesystem::canonical(isolation),
		.WindowsSystemRoot = tests::git_contract::windows_system_root(),
	});
	expect(reader.has_value(), "installed Git local draft reader");
	auto source = adapters::workspace::make_local_workspace_source();

	const auto measure = [&](const bool aBlind) {
		auto       counting   = tests::workspace_contract::counting_workspace_source{ *source, aBlind };
		const auto started    = clock_type::now();
		auto       discovered = application::discover_local_draft(counting, **reader, clone.string(), std::nullopt, { });
		const auto elapsed    = std::chrono::duration<double, std::milli>(clock_type::now() - started).count();
		expect(discovered.has_value() && !discovered->ScanIncomplete, "the worktree is read");
		return run{ .Milliseconds = elapsed, .Reads = std::move(counting.Reads), .Discovery = std::move(*discovered) };
	};
	const auto median = [&](const bool aBlind) {
		auto runs = std::vector<run>{ };
		for (int repeat = 0; repeat < 5; ++repeat) {
			runs.push_back(measure(aBlind));
		}
		std::ranges::sort(runs, { }, &run::Milliseconds);
		return runs[2];
	};
	const auto before = median(true);
	const auto after  = median(false);
	expect(before.Discovery.Working == after.Discovery.Working && after.Discovery.Working.size() == 1U, "both list the one edit");
	// Before: accepting the worktree read it, then opening its draft read it again.
	std::cout << "files " << files << " of " << bytes << " bytes\n";
	std::cout << "before: 2 scans, " << 2U * before.Reads.Files.size() << " files read, " << 2U * before.Reads.Bytes << " bytes, " << 2.0 * before.Milliseconds << " ms ("
			  << before.Milliseconds << " ms a scan)\n";
	std::cout << "after:  1 scan, " << after.Reads.Files.size() << " files read, " << after.Reads.Bytes << " bytes, " << after.Milliseconds << " ms; " << after.Discovery.Vouched
			  << " vouched by the index\n";
	std::cout << "local-draft-open-bench:done\n";
	return EXIT_SUCCESS;
}
