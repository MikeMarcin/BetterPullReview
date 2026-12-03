/// \file
/// \brief [[BPR-2153]], RFC-BPR-0126 AC05 and AC07. Native steering through
/// the real launcher, its kept connection and protocol loop, against the
/// fixture agent run as Claude Code: a correction written while the turn
/// works is taken after its current tool call, settled by the result's
/// `user_message_uuids` and counted once; an agent that reports no
/// qualified version keeps Queue, and nothing is written to it. No network,
/// no inference, no cost.
///
/// [[BPR-2467]]. And a Claude run given folders (staged skills, the scratch
/// grant) through the real launcher against the fixture agent playing the
/// launcher wrapper that starts Claude in the first separate `--add-dir PATH`
/// (its `separate-folder-is-start` quirk, [[BPR-2482]]):
/// as the launch is built it starts in the workspace and answers; with its
/// folders given the old spaced way it ends in `working_directory_mismatch`,
/// named as the folder BetterPullReview made.
///
///     agent_steering_fixture_tests FIXTURE_AGENT_FOLDER

#include "../support/plain_agent_launch.hpp"
#include "bpr/adapters/agent/agent_process_launcher.hpp"
#include "bpr/core/skill_references.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QTemporaryDir>
#include <QThread>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <initializer_list>
#include <iostream>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	[[nodiscard]] auto answer_text(const application::agent_run_result& aResult) -> std::string
	{
		auto text = std::string{ };
		for (const auto& item : aResult.AssistantItems) {
			text += item;
		}
		return text;
	}

	struct steered_run
	{
		application::agent_run_result    Result;
		application::agent_steer_receipt Receipt;
		std::uint64_t                    NativeTurn = 0U;
	};

	/// One slow native turn of the fixture agent, steered until a correction
	/// is answered by something other than "not running yet".
	[[nodiscard]] auto run_and_steer(const std::filesystem::path& aClaude, const bool aSteerable) -> steered_run
	{
		auto workspace = QTemporaryDir{ };
		expect(workspace.isValid(), "a scratch workspace");
		auto profiles      = core::built_in_agent_profiles();
		auto profile       = *std::ranges::find(profiles, core::agent_protocol::claude_stream_json, &core::agent_profile::Protocol);
		profile.Executable = aClaude.string();
		auto launch        = tests::plain_agent_launch(profile, "Take your time, then say what you read.", workspace.path().toStdString(), [](const std::string&) { return std::optional<std::string>{ }; });
		expect(launch.has_value(), "the fixture's launch is built as Claude's");
		launch->NativeConversation = aSteerable ? "steered-fixture" : "unqualified-fixture";
		launch->Run                = core::agent_run_id{ 7U };
		launch->Path               = core::agent_run_path::agent_tab;
		// As the Agent tab's runs do: activity is reported, so steps count.
		launch->ReportActivity = true;
		launch->Environment.emplace_back("BPR_FIXTURE_AGENT_SLOW_STEP_MS", "60");
		launch->Environment.emplace_back("BPR_FIXTURE_AGENT_PAUSE_MS", "1");
		launch->Environment.emplace_back("BPR_FIXTURE_AGENT_STEERABLE", aSteerable ? "1" : "0");
		auto launcher = adapters::agent::agent_process_launcher{ };
		auto result   = application::agent_run_result{ };
		auto runner   = std::thread{ [&launcher, &launch, &result] { result = launcher.run(*launch, 60000); } };
		auto mutex    = std::mutex{ };
		auto receipt  = std::optional<application::agent_steer_receipt>{ };
		auto waited   = QElapsedTimer{ };
		waited.start();
		while (waited.elapsed() < 20000) {
			auto answered = std::optional<application::agent_steer_receipt>{ };
			launcher.steer({ .Conversation = launch->NativeConversation, .Run = launch->Run, .NativeTurn = launch->NativeTurn, .Text = "Look at b.cpp instead" },
						   [&mutex, &receipt](const application::agent_steer_receipt& aReceipt) {
							   const auto lock = std::scoped_lock{ mutex };
							   receipt         = aReceipt;
						   });
			while (!answered && waited.elapsed() < 20000) {
				{
					const auto lock = std::scoped_lock{ mutex };
					answered        = std::exchange(receipt, std::nullopt);
				}
				QThread::msleep(1);
			}
			// Before the turn has started, or before its init, it is not yet
			// running: never written, so asking again sends nothing twice.
			const auto early = answered && answered->Disposition == core::agent_steer_disposition::unsent && (answered->Support == core::agent_steer_support::not_running || answered->Support == core::agent_steer_support::no_connection);
			if (answered && !early) {
				runner.join();
				launcher.cancel();
				return { .Result = std::move(result), .Receipt = *answered, .NativeTurn = launch->NativeTurn };
			}
			QThread::msleep(20);
		}
		runner.join();
		std::cerr << "run: " << application::name(result.Outcome) << " protocol=" << (result.ProtocolFailure ? application::name(*result.ProtocolFailure) : "none") << " stderr=" << result.StandardError
				  << " refusal=" << result.RefusalReason << '\n';
		expect(false, "a correction was answered while the turn ran");
		return { };
	}

	void test_the_fixture_takes_a_correction_after_its_tool_call(const std::filesystem::path& aClaude)
	{
		const auto run = run_and_steer(aClaude, true);
		std::cout << "steerable: disposition=" << static_cast<int>(run.Receipt.Disposition) << " support=" << static_cast<int>(run.Receipt.Support) << " identity=" << run.Receipt.Identity
				  << " outcome=" << application::name(run.Result.Outcome) << " consumed=" << run.Result.Steers.Consumed << " unknown=" << run.Result.Steers.Unknown << '\n';
		expect(run.Receipt.Disposition == core::agent_steer_disposition::sent && run.Receipt.Identity == core::agent_steer_identity(run.NativeTurn, 0U),
			   "the correction was written to the running turn, under the identity of its native turn");
		expect(run.Result.Outcome == application::agent_run_outcome::success, "the steered run succeeds");
		expect(run.Result.Steers == core::agent_steer_tally{ .Consumed = 1U }, "the result names the correction: consumed, once");
		const auto text = answer_text(run.Result);
		expect(text.find("Took your correction after step") != std::string::npos, "the agent took it after a tool call, in the same turn");
		// Steered as soon as the turn runs, so before its first step; the
		// window course steers mid-turn and sees the step.
		expect(run.Result.SteeredInputs.size() == 1U && run.Result.SteeredInputs.front().Text == "Look at b.cpp instead"
				   && run.Result.SteeredInputs.front().Disposition == core::agent_steer_disposition::consumed,
			   "the run's result keeps the steered message, consumed");
		expect(run.Result.ReportedCostUsd == "0", "the run reports one figure for all its parts");
	}

	/// [[BPR-2252]]. A turn with a helper reports a figure before it ends:
	/// the real launcher streams it while the helper is still out, and the
	/// run's last figure settles the turn.
	void test_a_helper_turn_streams_its_cost_while_it_runs(const std::filesystem::path& aClaude)
	{
		auto workspace = QTemporaryDir{ };
		expect(workspace.isValid(), "a scratch workspace");
		auto profiles      = core::built_in_agent_profiles();
		auto profile       = *std::ranges::find(profiles, core::agent_protocol::claude_stream_json, &core::agent_profile::Protocol);
		profile.Executable = aClaude.string();
		auto launch        = tests::plain_agent_launch(profile, "FIXTURE_HELPER then say what you read.", workspace.path().toStdString(), [](const std::string&) { return std::optional<std::string>{ }; });
		expect(launch.has_value(), "the fixture's launch is built as Claude's");
		launch->NativeConversation = "helper-fixture";
		launch->Run                = core::agent_run_id{ 8U };
		launch->Path               = core::agent_run_path::agent_tab;
		launch->ReportActivity     = true;
		launch->Environment.emplace_back("BPR_FIXTURE_AGENT_SLOW_STEP_MS", "20");
		launch->Environment.emplace_back("BPR_FIXTURE_AGENT_PAUSE_MS", "1");
		auto seen    = std::vector<std::pair<std::string, bool>>{ };
		auto helpers = 0;
		auto mutex   = std::mutex{ };
		auto sink    = [&seen, &helpers, &mutex](const application::agent_stream_event& aEvent) {
			const auto lock = std::scoped_lock{ mutex };
			if (aEvent.Kind == application::agent_stream_kind::activity && aEvent.Activity) {
				helpers += aEvent.Activity->Kind == core::agent_activity_kind::helper_started ? 1 : aEvent.Activity->Kind == core::agent_activity_kind::helper_ended ? -1
																																									 : 0;
			}
			if (aEvent.Kind == application::agent_stream_kind::cost) {
				seen.emplace_back(aEvent.Text, helpers > 0);
			}
		};
		auto       launcher = adapters::agent::agent_process_launcher{ };
		const auto result   = launcher.run(*launch, 60000, sink);
		launcher.cancel();
		expect(result.Outcome == application::agent_run_outcome::success && result.ReportedCostUsd == "0.0587", "the turn ends once, at the run's last figure");
		expect(seen.size() == 2U && seen[0] == std::pair<std::string, bool>{ "0.0412", true } && seen[1] == std::pair<std::string, bool>{ "0.0587", false },
			   "the first figure is streamed while the helper is out, the last as the turn ends");
	}

	/// [[BPR-2467]]. Each `OPTION=PATH` argument given back as the separate
	/// `OPTION PATH` pair the launch wrote before.
	[[nodiscard]] auto spaced(const std::vector<std::string>& aArguments) -> std::vector<std::string>
	{
		auto result = std::vector<std::string>{ };
		for (const auto& argument : aArguments) {
			auto split = false;
			for (const auto option : { std::string_view{ "--add-dir" }, std::string_view{ "--plugin-dir" } }) {
				if (!split && argument.size() > option.size() && argument.starts_with(option) && argument[option.size()] == '=') {
					result.emplace_back(option);
					result.push_back(argument.substr(option.size() + 1U));
					split = true;
				}
			}
			if (!split) {
				result.push_back(argument);
			}
		}
		return result;
	}

	/// [[BPR-2467]]. One Agent tab run with the scratch grant, and staged
	/// skills when `aSkills`, through the real launcher. The fixture agent
	/// reports the first separate `--add-dir PATH` as where it started.
	[[nodiscard]] auto run_with_folders(const std::filesystem::path& aClaude, const bool aSkills, const bool aSpaced, std::string& aScratch) -> application::agent_run_result
	{
		auto workspace = QTemporaryDir{ };
		auto scratch   = QTemporaryDir{ };
		expect(workspace.isValid() && scratch.isValid(), "a workspace and a scratch folder");
		auto profiles      = core::built_in_agent_profiles();
		auto profile       = *std::ranges::find(profiles, core::agent_protocol::claude_stream_json, &core::agent_profile::Protocol);
		profile.Executable = aClaude.string();
		auto supplement    = tests::plain_prompt_supplement(profile.Id);
		expect(supplement.has_value(), "a supplement");
		if (aSkills) {
			supplement->Skills.push_back({ .Name = "fixture-voice", .Source = std::string{ core::stable_name(core::skill_source::personal) }, .Origin = "~/.claude/skills", .Text = "---\nname: fixture-voice\ndescription: \"Fixture.\"\n---\nFIXTURE_STAGED_GUIDANCE.\n" });
		}
		aScratch = QDir{ scratch.path() }.canonicalPath().toStdString();
		// Use the same grant admission as the host. Native Windows paths
		// do not fit the permission rule, but staged skills still load.
		const auto grant  = application::valid_agent_grant_path(aScratch) ? std::optional{ application::agent_launch_grant{ .ScratchFolder = aScratch } } : std::nullopt;
		auto       launch = application::build_agent_launch(profile, *supplement, [](const std::string&) { return std::optional<std::string>{ }; }, { .Grant = grant });
		expect(launch.has_value() && launch->SkillStage.has_value() == aSkills, "the fixture's launch is built as Claude's");
		expect(std::ranges::none_of(launch->Arguments, [](const std::string& aArgument) { return aArgument == "--add-dir" || aArgument == "--plugin-dir"; }), "AC2: no folder is a separate argument");
		if (aSpaced) {
			launch->Arguments = spaced(launch->Arguments);
		}
		// RFC-BPR-0134 ([[BPR-2482]]). The wrapper is the fixture's quirk.
		launch->Arguments.insert(launch->Arguments.begin(), { "--fixture-quirk", "separate-folder-is-start" });
		launch->WorkingDirectory           = workspace.path().toStdString();
		launch->ExpectedWorkingDirectories = { workspace.path().toStdString(), QDir{ workspace.path() }.canonicalPath().toStdString() };
		launch->Run                        = core::agent_run_id{ 9U };
		launch->Environment.emplace_back("BPR_FIXTURE_AGENT_STEERABLE", "0");
		launch->Environment.emplace_back("BPR_FIXTURE_AGENT_PAUSE_MS", "1");
		auto launcher = adapters::agent::agent_process_launcher{ };
		auto result   = launcher.run(*launch, 60000);
		launcher.cancel();
		std::cout << "folders: skills=" << aSkills << " spaced=" << aSpaced << " outcome=" << application::name(result.Outcome)
				  << " protocol=" << (result.ProtocolFailure ? application::name(*result.ProtocolFailure) : "none") << " cwd=" << result.ReportedWorkingDirectory << '\n';
		return result;
	}

	void test_a_run_given_folders_starts_in_its_workspace(const std::filesystem::path& aClaude)
	{
		auto       scratch = std::string{ };
		const auto staged  = run_with_folders(aClaude, true, false, scratch);
		expect(staged.Outcome == application::agent_run_outcome::success && answer_text(staged).find("Loaded /bpr-skills:fixture-voice from its staged folder.") != std::string::npos,
			   "AC1: with staged skills and the scratch grant, the run starts in the workspace, loads the staged skill and answers");
		// The regression, without the wrapper: the folders given the spaced way.
		const auto movedToSkills = run_with_folders(aClaude, true, true, scratch);
		expect(movedToSkills.Outcome == application::agent_run_outcome::protocol_failure && movedToSkills.ProtocolFailure == application::agent_protocol_failure::working_directory_mismatch
				   && movedToSkills.RefusalReason.starts_with("The agent started in the folder BetterPullReview gave it for this request's skills,"),
			   "the spaced form starts the run in the staged skills folder, and the reason says the launcher started it there");
		if (!application::valid_agent_grant_path(scratch)) {
			return;
		}
		const auto granted = run_with_folders(aClaude, false, false, scratch);
		expect(granted.Outcome == application::agent_run_outcome::success, "with the scratch grant alone it answers too");
		const auto movedToScratch = run_with_folders(aClaude, false, true, scratch);
		expect(movedToScratch.Outcome == application::agent_run_outcome::protocol_failure && movedToScratch.ProtocolFailure == application::agent_protocol_failure::working_directory_mismatch
				   && movedToScratch.ReportedWorkingDirectory == scratch
				   && movedToScratch.RefusalReason == "The agent started in the folder BetterPullReview gave it for scratch files, not in this pull request's workspace. Its launcher treats that folder as where to start.",
			   "AC3: a run moved to its scratch folder says so");
	}

	void test_an_unqualified_agent_keeps_queue(const std::filesystem::path& aClaude)
	{
		const auto run = run_and_steer(aClaude, false);
		expect(run.Receipt.Disposition == core::agent_steer_disposition::unsent && run.Receipt.Support == core::agent_steer_support::version_unknown, "an agent that reports no version is never written to, and says why");
		expect(run.Result.Outcome == application::agent_run_outcome::success && run.Result.Steers == core::agent_steer_tally{ }, "its run is unchanged");
	}
} // namespace

auto main(int argc, char** argv) -> int
{
	QCoreApplication application{ argc, argv };
	if (argc != 2) {
		std::cerr << "usage: agent_steering_fixture_tests FIXTURE_AGENT_FOLDER\n";
		return EXIT_FAILURE;
	}
	// [[BPR-2205]]. The build copies the fixture in as `claude.exe` on
	// Windows (src/app/CMakeLists.txt).
#if defined(_WIN32)
	const auto claude = std::filesystem::path{ argv[1] } / "claude.exe";
#else
	const auto claude = std::filesystem::path{ argv[1] } / "claude";
#endif
	expect(std::filesystem::is_regular_file(claude), "the fixture agent is built as claude");
	test_the_fixture_takes_a_correction_after_its_tool_call(claude);
	test_an_unqualified_agent_keeps_queue(claude);
	test_a_helper_turn_streams_its_cost_while_it_runs(claude);
	test_a_run_given_folders_starts_in_its_workspace(claude);
	std::cout << "agent-steering-fixture-tests:pass\n";
	return EXIT_SUCCESS;
}
