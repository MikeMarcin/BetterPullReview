/// \file
/// \brief [[BPR-2673]]. Revealing a worktree file in the file manager, without
/// Qt or a process: the action's words on each platform, which items are
/// offered it, the path it names, and the launch each platform runs. Windows
/// and Linux are checked here by their launch arguments alone.

#include "bpr/core/file_manager_reveal.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr;
	using core::file_manager;
	using core::reveal_refusal;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	void the_action_is_named_as_each_platform_names_it()
	{
		expect(core::reveal_action_text(file_manager::finder) == "Reveal in Finder", "macOS: Reveal in Finder");
		expect(core::reveal_action_text(file_manager::explorer) == "Show in Explorer", "Windows: Show in Explorer");
		expect(core::reveal_action_text(file_manager::freedesktop) == "Show in File Manager", "Linux: Show in File Manager");
	}

	void only_a_bound_worktrees_admitted_paths_are_offered()
	{
		expect(core::reveal_offered(true, "src/main.cpp"), "a file of the bound worktree is offered");
		expect(core::reveal_offered(true, ""), "the worktree folder itself is offered");
		expect(!core::reveal_offered(false, "src/main.cpp"), "no worktree of the author's: nothing is offered");
		expect(!core::reveal_offered(true, "src/gone.cpp", true), "a file deleted from the worktree is not offered");
		for (const auto* const path : { "../outside", "src/../../outside", "/etc/passwd", "src//main.cpp", "src/./main.cpp", "src/", "src\\main.cpp", ".." }) {
			expect(!core::reveal_offered(true, path), std::string{ "not offered: " } + path);
		}
		expect(!core::admit_reveal_path(std::string_view{ "a\0b", 3U }), "a NUL is refused");
		expect(!core::admit_reveal_path(std::string(core::maximum_reveal_path_bytes + 1U, 'a')), "an over-long path is refused");
		expect(core::admit_reveal_path(".github/workflows/ci.yml") && core::admit_reveal_path("a..b/c"), "dots inside a name are a name");
		expect(core::admit_reveal_path("notes/a:b.txt"), "a colon is a name outside Windows");
	}

	void the_path_is_the_worktree_root_plus_the_relative_path()
	{
		const auto file = core::decide_reveal_target(file_manager::finder, "/work/engine/", "src/main.cpp");
		expect(file.has_value() && file->Root == "/work/engine" && file->Path == "src/main.cpp", "the root's trailing separator is dropped");
		expect(core::reveal_native_path(file_manager::finder, *file) == "/work/engine/src/main.cpp", "the item is the root and the path");
		expect(core::reveal_containing_folder(file_manager::finder, *file) == "/work/engine/src", "its folder");
		const auto top = core::decide_reveal_target(file_manager::freedesktop, "/work/engine", "README.md");
		expect(top && core::reveal_containing_folder(file_manager::freedesktop, *top) == "/work/engine", "a file at the top is in the root");
		const auto folder = core::decide_reveal_target(file_manager::finder, "/work/engine", "");
		expect(folder && core::reveal_native_path(file_manager::finder, *folder) == "/work/engine", "the empty path is the worktree folder");
		const auto slash = core::decide_reveal_target(file_manager::finder, "/", "a");
		expect(slash && slash->Root == "/" && core::reveal_native_path(file_manager::finder, *slash) == "/a", "a root of / keeps its separator");

		const auto windows = core::decide_reveal_target(file_manager::explorer, "C:/Users/me/engine\\", "src/main.cpp");
		expect(windows && core::reveal_native_path(file_manager::explorer, *windows) == "C:\\Users\\me\\engine\\src\\main.cpp", "Windows: backslashes throughout");
		expect(core::reveal_containing_folder(file_manager::explorer, *windows) == "C:\\Users\\me\\engine\\src", "Windows: its folder");
		const auto drive = core::decide_reveal_target(file_manager::explorer, "D:\\", "x.txt");
		expect(drive && drive->Root == "D:\\" && core::reveal_native_path(file_manager::explorer, *drive) == "D:\\x.txt", "a drive root keeps its separator");
		const auto share = core::decide_reveal_target(file_manager::explorer, "\\\\server\\share\\engine", "a/b");
		expect(share && core::reveal_native_path(file_manager::explorer, *share) == "\\\\server\\share\\engine\\a\\b", "a UNC root");

		expect(core::decide_reveal_target(file_manager::finder, "", "a").error() == reveal_refusal::no_worktree, "no root: no worktree");
		expect(core::decide_reveal_target(file_manager::finder, "work/engine", "a").error() == reveal_refusal::unusable_root, "a relative root is refused");
		expect(core::decide_reveal_target(file_manager::explorer, "/work/engine", "a").error() == reveal_refusal::unusable_root, "Windows wants a drive or a share");
		expect(core::decide_reveal_target(file_manager::finder, "C:\\engine", "a").error() == reveal_refusal::unusable_root, "macOS wants a leading /");
		expect(core::decide_reveal_target(file_manager::finder, "/work/engine", "../secret").error() == reveal_refusal::unsafe_path, "a path out of the root is refused");
		expect(core::decide_reveal_target(file_manager::explorer, "C:\\engine", "a:b").error() == reveal_refusal::unsafe_path, "Windows refuses a colon, a drive or a stream");
		expect(core::decide_reveal_target(file_manager::finder, "/work/engine", "a:b").has_value(), "macOS takes a colon in a name");
	}

	void each_platform_launches_its_own_file_manager()
	{
		const auto target = core::reveal_target{ .Root = "/work/my engine", .Path = "src/a,b.cpp" };
		const auto finder = core::plan_reveal(file_manager::finder, target, false);
		expect(finder.Command && finder.Command->Program == "/usr/bin/open" && finder.Command->Arguments == std::vector<std::string>{ "-R", "/work/my engine/src/a,b.cpp" }
				   && finder.Command->NativeArguments.empty() && finder.Fallback.empty(),
			   "macOS: open -R selects the item in Finder, one argument per word");

		const auto windowsTarget = core::reveal_target{ .Root = "C:\\Users\\me\\my engine", .Path = "src/main.cpp" };
		const auto explorer      = core::plan_reveal(file_manager::explorer, windowsTarget, false, "C:\\Windows\\");
		expect(explorer.Command && explorer.Command->Program == "C:\\Windows\\explorer.exe" && explorer.Command->Arguments.empty()
				   && explorer.Command->NativeArguments == "/select,\"C:\\Users\\me\\my engine\\src\\main.cpp\"" && explorer.Fallback.empty(),
			   "Windows: the Windows directory's explorer.exe with /select,\"item\" as its command line");
		expect(!core::plan_reveal(file_manager::explorer, windowsTarget, false, "").Command, "Windows: no Windows directory, no Explorer named");
		expect(!core::plan_reveal(file_manager::explorer, core::reveal_target{ .Root = "C:\\a\"b", .Path = "" }, true, "C:\\Windows").Command, "Windows: a quote in the item names no Explorer");

		const auto showItems = core::plan_reveal(file_manager::freedesktop, target, false);
		expect(showItems.Command && showItems.Command->Program == "/usr/bin/dbus-send"
				   && showItems.Command->Arguments
					   == std::vector<std::string>{ "--session", "--print-reply", "--dest=org.freedesktop.FileManager1", "--type=method_call", "/org/freedesktop/FileManager1",
													"org.freedesktop.FileManager1.ShowItems", "array:string:file:///work/my%20engine/src/a%2Cb.cpp", "string:" },
			   "Linux: ShowItems over the session bus, its address with no comma or space to split on");
		expect(showItems.Fallback == "/work/my engine/src", "Linux: without ShowItems the containing folder is opened");
		const auto showFolder = core::plan_reveal(file_manager::freedesktop, core::reveal_target{ .Root = "/work/engine", .Path = "" }, true);
		expect(showFolder.Item == "/work/engine" && showFolder.Fallback == "/work/engine", "Linux: the worktree folder itself is opened as the fallback");
		expect(core::file_address("/a b/é") == "file:///a%20b/%C3%A9", "the address percent-encodes every other byte");
	}

	void every_refusal_says_why()
	{
		for (const auto refusal : { reveal_refusal::no_worktree, reveal_refusal::unusable_root, reveal_refusal::unsafe_path, reveal_refusal::missing, reveal_refusal::link,
									reveal_refusal::unsupported, reveal_refusal::unreadable, reveal_refusal::launch_failed }) {
			const auto words = core::reveal_refusal_text(refusal);
			expect(!words.empty() && words.back() == '.', "a refusal is a sentence");
		}
		expect(core::reveal_refusal_text(reveal_refusal::link).find("link") != std::string_view::npos, "a link says link");
	}
}

auto main() -> int
{
	the_action_is_named_as_each_platform_names_it();
	only_a_bound_worktrees_admitted_paths_are_offered();
	the_path_is_the_worktree_root_plus_the_relative_path();
	each_platform_launches_its_own_file_manager();
	every_refusal_says_why();
	std::cout << "file-manager-reveal-tests:pass\n";
	return EXIT_SUCCESS;
}
