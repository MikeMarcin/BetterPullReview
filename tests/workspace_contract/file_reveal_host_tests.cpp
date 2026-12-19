/// \file
/// \brief [[BPR-2673]]. The reveal host on a real worktree folder, read by the
/// shipped read-only workspace source, with a stand-in file manager that only
/// records what it was asked: nothing is shown and no process starts. A file
/// and a folder are revealed with the core's launch; a link (to a file inside
/// or a folder outside), a missing file, a path out of the root and a
/// relative root are each refused with their reason and launch nothing; a
/// failed launch says so. The host plans for this platform's file manager, as
/// the application composes it: a worktree's root is `C:\\...` on Windows,
/// which Finder's planning would refuse as no full path.

#include "../sqlite_contract/scratch_root.hpp"
#include "workspace_fixture.hpp"

#include "bpr/adapters/workspace/local_workspace_source.hpp"
#include "bpr/application/file_reveal.hpp"
#include "bpr/core/file_manager_reveal.hpp"

#include <algorithm>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using bpr::tests::expect;

namespace {
	using namespace bpr;
	using tests::workspace_contract::try_symlink;
	using tests::workspace_contract::write_file;
	namespace fs = std::filesystem;

	/// \brief Runs what was posted only when asked, so the lanes are seen apart.
	class manual_lane final : public application::effect_executor, public application::decision_executor
	{
	public:
		void post(std::function<void()> aTask) override { Tasks.push_back(std::move(aTask)); }
		void run()
		{
			while (!Tasks.empty()) {
				auto task = std::move(Tasks.front());
				Tasks.pop_front();
				task();
			}
		}
		[[nodiscard]] auto waiting() const -> bool { return !Tasks.empty(); }

	private:
		std::deque<std::function<void()>> Tasks;
	};

	/// \brief Records each plan; shows it unless told to fail.
	class recording_manager final : public application::file_manager_port
	{
	public:
		auto reveal(const core::reveal_plan& aPlan) -> application::file_manager_launch override
		{
			Plans.push_back(aPlan);
			if (Fail) {
				return { .Detail = "exit 1" };
			}
			return { .Shown = true };
		}
		std::vector<core::reveal_plan> Plans;
		bool                           Fail = false;
	};

	/// \brief The platform's file manager, which the application composes.
	const auto native = application::native_file_manager();

	/// \brief The Windows directory Explorer is named from; empty elsewhere,
	/// as the application passes it.
	[[nodiscard]] auto windows_directory() -> std::string { return native == core::file_manager::explorer ? std::string{ "C:\\Windows" } : std::string{ }; }

	/// \brief A path as the file manager is given it, in native separators.
	[[nodiscard]] auto native_path(fs::path aPath) -> std::string { return aPath.make_preferred().string(); }

	/// \brief Whether the plan's launch names `aItem` as its manager takes it.
	[[nodiscard]] auto launch_names(const core::reveal_plan& aPlan, const std::string& aItem) -> bool
	{
		if (!aPlan.Command || aPlan.Item != aItem) {
			return false;
		}
		switch (aPlan.Manager) {
		case core::file_manager::finder:      return aPlan.Command->Arguments == std::vector<std::string>{ "-R", aItem };
		case core::file_manager::explorer:    return aPlan.Command->NativeArguments == "/select,\"" + aItem + "\"";
		case core::file_manager::freedesktop: return std::ranges::find(aPlan.Command->Arguments, "array:string:" + core::file_address(aItem)) != aPlan.Command->Arguments.end();
		}
		return false;
	}

	struct course
	{
		std::unique_ptr<application::workspace_source_port> Source = adapters::workspace::make_local_workspace_source();
		recording_manager                                   Manager;
		manual_lane                                         Effects;
		manual_lane                                         Decisions;
		application::file_reveal_host                       Host{ *Source, Manager, native, windows_directory(), Effects, Decisions };
		std::vector<application::file_reveal_outcome>       Outcomes;

		course()
		{
			Host.observe([this](const application::file_reveal_outcome& aOutcome) { Outcomes.push_back(aOutcome); });
		}

		/// \brief One reveal, run to its outcome.
		auto reveal(const std::string& aRoot, const std::string& aPath) -> application::file_reveal_outcome
		{
			const auto before = Outcomes.size();
			Host.reveal({ .Root = aRoot, .Path = aPath });
			expect(Outcomes.size() > before || Effects.waiting(), "a reveal is either refused at once or goes to the effect lane");
			expect(Outcomes.size() > before || !Decisions.waiting(), "nothing is published before the effect runs");
			Effects.run();
			Decisions.run();
			expect(Outcomes.size() == before + 1U && Host.quiescent(), "one outcome per reveal, and the host is quiet after it");
			return Outcomes.back();
		}
	};
}

auto main() -> int
{
	using namespace bpr;
	tests::sqlite_contract::scratch_root scratch{ "file-reveal" };
	const auto                           worktree = scratch.path() / "engine";
	write_file(worktree / "src/main.cpp", "int main() {}\n");
	write_file(worktree / "README.md", "engine\n");
	write_file(scratch.path() / "outside/secret.txt", "not the worktree's\n");
	const auto root = worktree.string();

	auto run = course{ };
	expect(run.Host.manager() == native, "the host reveals in the file manager it was given");

	// A file: the core's launch, the file selected.
	{
		const auto outcome = run.reveal(root, "src/main.cpp");
		expect(outcome.Revealed && !outcome.Refusal && outcome.Path == "src/main.cpp", "a file of the worktree is revealed");
		expect(run.Manager.Plans.size() == 1U && run.Manager.Plans.back() == core::plan_reveal(native, { .Root = root, .Path = "src/main.cpp" }, false, windows_directory()),
			   "with the core's own plan for that file");
		expect(launch_names(run.Manager.Plans.back(), native_path(worktree / "src" / "main.cpp")), "the launch names the worktree's file");
	}
	// The worktree folder and a folder in it.
	{
		expect(run.reveal(root, "").Revealed && launch_names(run.Manager.Plans.back(), native_path(worktree)), "the worktree folder itself is revealed");
		expect(run.reveal(root, "src").Revealed && launch_names(run.Manager.Plans.back(), native_path(worktree / "src")), "a folder of the worktree is revealed");
	}
	const auto launched = run.Manager.Plans.size();
	// Refusals: each says why and launches nothing.
	{
		const auto missing = run.reveal(root, "src/gone.cpp");
		expect(!missing.Revealed && missing.Refusal == core::reveal_refusal::missing, "a missing file: not in the worktree");
		const auto escape = run.reveal(root, "../outside/secret.txt");
		expect(escape.Refusal == core::reveal_refusal::unsafe_path, "a path out of the root is refused before anything is read");
		const auto relative = run.reveal("engine", "README.md");
		expect(relative.Refusal == core::reveal_refusal::unusable_root, "a relative root is refused");
		const auto none = run.reveal("", "README.md");
		expect(none.Refusal == core::reveal_refusal::no_worktree, "no worktree: nothing to reveal");
		if (try_symlink(scratch.path() / "outside", worktree / "linked-out", true) && try_symlink(worktree / "README.md", worktree / "linked-readme", false)) {
			const auto out = run.reveal(root, "linked-out/secret.txt");
			expect(out.Refusal == core::reveal_refusal::link, "a file beyond a folder link that leaves the worktree is refused as a link");
			const auto folderLink = run.reveal(root, "linked-out");
			expect(folderLink.Refusal == core::reveal_refusal::link, "the folder link itself is refused, not followed");
			const auto fileLink = run.reveal(root, "linked-readme");
			expect(fileLink.Refusal == core::reveal_refusal::link, "a link to a file inside is not followed either");
		} else {
			std::cout << "file-reveal-host: links not made here; the link cases are skipped\n";
		}
		expect(run.Manager.Plans.size() == launched, "no refused reveal launched anything");
	}
	// A launch that fails says so.
	{
		run.Manager.Fail   = true;
		const auto failure = run.reveal(root, "README.md");
		expect(!failure.Revealed && failure.Refusal == core::reveal_refusal::launch_failed && failure.Detail == "exit 1", "a failed launch is the file manager's failure, with its words");
	}
	// Shut down: a reveal under way ends, and publishes nothing.
	{
		run.Manager.Fail = false;
		run.Host.reveal({ .Root = root, .Path = "README.md" });
		const auto seen = run.Outcomes.size();
		run.Host.shutdown();
		run.Effects.run();
		run.Decisions.run();
		expect(run.Outcomes.size() == seen && run.Host.quiescent(), "after shutdown nothing more is published, and the host is quiet");
	}
	std::cout << "file-reveal-host:pass\n";
	return EXIT_SUCCESS;
}
