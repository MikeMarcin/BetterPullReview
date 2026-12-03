/// \file
/// \brief [[BPR-2178]]. Claude runs and Check through a stand-in for the
/// owner's sandbox launcher, through the real process launcher.
///
/// \details The stand-in (`tests/fixtures/agent/sandbox_wrapper_stub_main.cpp`)
/// refuses every argument order but `-p` first with a 401 that looks like an
/// expired token, and fails `--version` and `--help` as a launcher that always
/// adds `-p` does. A chat run and a resumed run answer through it; Check
/// passes with the version its init frame names, or with the version unknown
/// when that turn fails too; a failed sign-in ends a run at its first retry
/// and Check says it is a sign-in failure. Nothing here starts a real Claude
/// Code or the real launcher.

#include "../support/plain_agent_launch.hpp"
#include "../support/scratch_directory.hpp"
#include "../support/test_expectation.hpp"
#include "bpr/adapters/agent/agent_process_launcher.hpp"
#include "bpr/application/agent_launch.hpp"
#include "bpr/application/agent_setup_host.hpp"
#include "bpr/application/claude_process_wrapper.hpp"
#include "bpr/application/manual_executor.hpp"

#include <QCoreApplication>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr;
	using bpr::tests::expect;

	[[nodiscard]] auto text(const std::filesystem::path& aPath) -> std::string
	{
		const auto bytes = aPath.u8string();
		return { reinterpret_cast<const char*>(bytes.data()), bytes.size() };
	}

	/// The stand-in under a name of its own; the name picks its variant.
	[[nodiscard]] auto copy_stub(const std::filesystem::path& aRoot, const std::string_view aStem) -> std::filesystem::path
	{
#if defined(_WIN32)
		const auto target = aRoot / (std::string{ aStem } + ".exe");
#else
		const auto target = aRoot / std::string{ aStem };
#endif
		std::filesystem::copy_file(BPR_SANDBOX_WRAPPER_STUB_EXECUTABLE, target, std::filesystem::copy_options::overwrite_existing);
		std::filesystem::permissions(target, std::filesystem::perms::owner_all);
		return target;
	}

	[[nodiscard]] auto no_parent(const std::string&) -> std::optional<std::string> { return std::nullopt; }

	/// Everything a run said as text, in order.
	[[nodiscard]] auto said(const application::agent_run_result& aResult) -> std::string
	{
		auto all = std::string{ };
		for (const auto& event : aResult.Events) {
			all += event.Text;
		}
		for (const auto& item : aResult.AssistantItems) {
			all += item;
		}
		return all;
	}

	/// Forwards to the real launcher and keeps every request and result.
	class recording_port final : public application::agent_process_port
	{
	public:
		explicit recording_port(application::agent_process_port& aInner)
			: Inner{ aInner }
		{ }
		[[nodiscard]] auto run(const application::agent_launch_request& aRequest, const int aTimeout, const application::agent_output_sink& aSink = { }, std::stop_token aStop = { })
			-> application::agent_run_result override
		{
			Requests.push_back(aRequest);
			auto result = Inner.run(aRequest, aTimeout, aSink, std::move(aStop));
			Results.push_back(result);
			return result;
		}
		void cancel() noexcept override { Inner.cancel(); }

		std::vector<application::agent_launch_request> Requests;
		std::vector<application::agent_run_result>     Results;

	private:
		application::agent_process_port& Inner;
	};

	struct setup_fixture
	{
		application::manual_executor                       Effects;
		application::manual_executor                       Checks;
		application::manual_executor                       Decision;
		adapters::agent::agent_process_launcher            Launcher;
		recording_port                                     Process{ Launcher };
		std::shared_ptr<application::agent_program_source> Programs = std::make_shared<application::agent_program_source>();
		std::unique_ptr<application::agent_setup_host>     Host;

		setup_fixture()
		{
			Host = std::make_unique<application::agent_setup_host>(application::agent_setup_dependencies{
				.Process  = &Process,
				.Locate   = [](core::agent_program) { return std::optional<core::agent_search_candidate>{ }; },
				.Inspect  = [](const std::string_view aPath) { return adapters::agent::inspect_claude_process_wrapper(aPath); },
				.Programs = Programs,
				.Parent   = no_parent,
				.Profiles = core::built_in_agent_profiles(),
				.Effects  = &Effects,
				.Checks   = &Checks,
				.Decision = &Decision,
			});
			Host->observe_policy(core::built_in_agent_policy(core::git_host_id{ 2U }, core::built_in_agent_host_kind::explicit_ghes));
			Host->load();
			settle();
		}
		setup_fixture(const setup_fixture&)                    = delete;
		auto operator=(const setup_fixture&) -> setup_fixture& = delete;
		~setup_fixture()
		{
			Host->shutdown();
			settle();
		}

		void settle()
		{
			for (auto turns = 0; turns < 64 && (Effects.pending() != 0U || Checks.pending() != 0U || Decision.pending() != 0U); ++turns) {
				Effects.drain();
				Checks.drain();
				Decision.drain();
			}
		}

		void check()
		{
			Host->detect();
			settle();
			Host->check();
			settle();
		}

		[[nodiscard]] auto state() const -> application::agent_setup_projection { return Host->projection(); }

		/// The requests that were stream JSON turns.
		[[nodiscard]] auto turns() const -> std::vector<application::agent_launch_request>
		{
			auto found = std::vector<application::agent_launch_request>{ };
			std::ranges::copy_if(Process.Requests, std::back_inserter(found), [](const application::agent_launch_request& aRequest) { return aRequest.Protocol == core::agent_protocol::claude_stream_json; });
			return found;
		}
	};

	/// The Claude Code profile as it ships, run through the saved launcher.
	[[nodiscard]] auto shipped_claude() -> core::agent_profile { return core::built_in_agent_profiles().at(2U); }

	/// A chat run and the run that resumes it answer through the launcher;
	/// the order before [[BPR-2306]] fails as the launcher fails it.
	void test_a_chat_and_a_resumed_run_answer(const std::filesystem::path& aRoot)
	{
		const auto stub   = copy_stub(aRoot, "sandbox-wrapper");
		auto       source = std::make_shared<application::claude_process_wrapper_source>();
		source->set(text(stub));
		auto launcher = adapters::agent::agent_process_launcher{ };
		auto wrapped  = application::wrapped_claude_process{ launcher, source, &adapters::agent::inspect_claude_process_wrapper };
		auto first    = tests::plain_agent_launch(shipped_claude(), "Please look at retry().\n", text(aRoot), no_parent);
		expect(first.has_value() && first->Protocol == core::agent_protocol::claude_stream_json && first->Arguments.front() == "-p", "the chat run builds with -p first");
		const auto chat = wrapped.run(*first, 20'000);
		expect(chat.Outcome == application::agent_run_outcome::success && said(chat).find("sandbox answered fresh after a message") != std::string::npos,
			   "a chat run answers through the launcher: " + said(chat) + chat.StandardError);
		expect(chat.NativeHandle == "sandbox-session-1", "and names its session");

		auto next         = *first;
		next.NativeHandle = chat.NativeHandle;
		next.NativeTurn   = 2U;
		const auto resume = application::prepare_native_agent_turn(next, false);
		expect(resume.has_value() && resume->Arguments.front() == "-p" && std::ranges::find(resume->Arguments, "--resume") != resume->Arguments.end(),
			   "the resumed run keeps -p first and names the session");
		const auto resumed = wrapped.run(*resume, 20'000);
		expect(resumed.Outcome == application::agent_run_outcome::success && said(resumed).find("sandbox answered resumed") != std::string::npos,
			   "the resumed run answers in its session: " + said(resumed) + resumed.StandardError);

		// Failing-before control: -p after everything else, as before BPR-2306.
		auto late = *first;
		std::erase(late.Arguments, std::string{ "-p" });
		late.Arguments.emplace_back("-p");
		const auto refused = wrapped.run(late, 20'000);
		expect(refused.Outcome == application::agent_run_outcome::protocol_failure && refused.ProtocolFailure == application::agent_protocol_failure::not_signed_in,
			   "the launcher's 401 for -p late, said only on standard error, is a failed sign-in");
		expect(refused.RefusalReason == application::agent_sign_in_failure_words, "and is said as one");
	}

	/// The Claude Code row with the launcher saved as its program: Check
	/// passes with the version the init frame names, whether `auth status`
	/// answered or was refused too, and with the version unknown when that
	/// turn fails as well.
	void test_check_of_the_claude_code_row(const std::filesystem::path& aRoot)
	{
		struct course
		{
			std::string_view Stem;
			std::string_view Version;
			std::string_view What;
		};
		for (const auto& each : { course{ "sandbox-wrapper", "2.1.314", "auth status answers, --version refused" },
								  course{ "sandbox-wrapper-no-status", "2.1.314", "auth status and --version refused" },
								  course{ "sandbox-wrapper-silent", "", "--version refused and the turn writes nothing" } }) {
			const auto stub = copy_stub(aRoot, each.Stem);
			auto       f    = setup_fixture{ };
			f.Host->add_agent(core::preset_agent_entry(core::setup_agent::claude_code, core::codex_protocol_choice::app_server, text(stub)), true);
			f.settle();
			f.check();
			const auto state = f.state();
			expect(state.ChecksWrapper && state.State.AgentCheck.State == core::setup_check_state::passed, std::string{ each.What } + ": Check passes: " + state.CheckDetail);
			expect(state.State.AgentCheck.Version == each.Version, std::string{ each.What } + ": the version is " + (each.Version.empty() ? "unknown" : std::string{ each.Version }) + ", got " + state.State.AgentCheck.Version);
			const auto turns = f.turns();
			expect(turns.size() == 1U && turns.front().Arguments.front() == "-p" && turns.front().WritingOnly, std::string{ each.What } + ": one tool-free -p turn stands in");
			const auto help = std::ranges::find_if(f.Process.Requests, [](const application::agent_launch_request& aRequest) { return std::ranges::find(aRequest.Arguments, "--help") != aRequest.Arguments.end(); });
			if (help != f.Process.Requests.end()) {
				const auto& ran = f.Process.Results.at(static_cast<std::size_t>(help - f.Process.Requests.begin()));
				expect(application::refused_as_print_run(ran) && application::decode_agent_help_efforts(ran).empty(), "--help is refused as a -p run and lists no effort");
			}
		}
	}

	/// An added Claude agent with the launcher as its program and
	/// `--version` as its check command passes on its test turn, with the
	/// init frame's version.
	void test_check_of_an_added_claude_agent(const std::filesystem::path& aRoot)
	{
		const auto stub = copy_stub(aRoot, "sandbox-wrapper-added");
		auto       f    = setup_fixture{ };
		f.Host->add_agent({ .Name = "Sandbox Claude", .Protocol = core::agent_protocol::claude_stream_json, .Program = text(stub), .CheckArguments = { "--version" } }, true);
		f.settle();
		f.check();
		const auto state = f.state();
		expect(state.State.AgentCheck.State == core::setup_check_state::passed && state.CheckStep == application::agent_check_step::protocol_probe,
			   "a check command refused as a -p run leaves Check to the test turn, which passes: " + state.CheckDetail);
		expect(state.State.AgentCheck.Version == "2.1.314", "with the version the init frame named: " + state.State.AgentCheck.Version);
	}

	/// A launcher that cannot sign in: a run ends at its first sign-in
	/// retry, long before the second, and Check says it is not signed in.
	void test_a_failed_sign_in_ends_at_the_first_retry(const std::filesystem::path& aRoot)
	{
		const auto stub   = copy_stub(aRoot, "sandbox-wrapper-signed-out");
		auto       source = std::make_shared<application::claude_process_wrapper_source>();
		source->set(text(stub));
		auto       launcher = adapters::agent::agent_process_launcher{ };
		auto       wrapped  = application::wrapped_claude_process{ launcher, source, &adapters::agent::inspect_claude_process_wrapper };
		const auto launch   = tests::plain_agent_launch(shipped_claude(), "Please look at retry().\n", text(aRoot), no_parent);
		expect(launch.has_value(), "the chat run builds");
		const auto started = std::chrono::steady_clock::now();
		const auto ran     = wrapped.run(*launch, 60'000);
		const auto elapsed = std::chrono::steady_clock::now() - started;
		expect(ran.Outcome == application::agent_run_outcome::protocol_failure && ran.ProtocolFailure == application::agent_protocol_failure::not_signed_in
				   && ran.RefusalReason == application::agent_sign_in_failure_words,
			   "the first authentication_failed retry ends the run as a failed sign-in");
		// The stand-in waits 45 seconds before its second retry.
		expect(elapsed < std::chrono::seconds{ 20 }, "within one retry: the run did not wait for the next");

		auto f = setup_fixture{ };
		f.Host->add_agent({ .Name = "Signed-out Claude", .Protocol = core::agent_protocol::claude_stream_json, .Program = text(stub) }, true);
		f.settle();
		f.check();
		const auto state = f.state();
		expect(state.State.AgentCheck.State == core::setup_check_state::failed && state.State.AgentCheck.Failure == core::agent_setup_failure::not_signed_in,
			   "an added agent's test turn that fails its sign-in fails Check as not signed in: " + state.CheckDetail);
	}

	/// [[BPR-2440]]. A sandbox launcher that ignores BetterPullReview's
	/// working directory and starts Claude in another repo fails fast at init
	/// on both a chat turn and Check (added agent and wrapped Claude Code).
	void test_wrong_working_directory_is_refused(const std::filesystem::path& aRoot)
	{
		const auto stub   = copy_stub(aRoot, "sandbox-wrapper-wrong-cwd");
		auto       source = std::make_shared<application::claude_process_wrapper_source>();
		source->set(text(stub));
		auto       launcher = adapters::agent::agent_process_launcher{ };
		auto       wrapped  = application::wrapped_claude_process{ launcher, source, &adapters::agent::inspect_claude_process_wrapper };
		const auto launch   = tests::plain_agent_launch(shipped_claude(), "Please review this pull request.\n", text(aRoot), no_parent);
		expect(launch.has_value(), "the chat run builds");
		const auto ran = wrapped.run(*launch, 20'000);
		expect(ran.Outcome == application::agent_run_outcome::protocol_failure
				   && ran.ProtocolFailure == application::agent_protocol_failure::working_directory_mismatch,
			   "a launcher that starts in another folder fails fast with working_directory_mismatch");
		expect(ran.ReportedWorkingDirectory == "/sandbox/unrelated-repo", "the reported folder is kept on the result");
		expect(ran.RefusalReason.find("/sandbox/unrelated-repo") != std::string::npos, "the refusal reason names the wrong folder");
		expect(ran.Events.empty() && ran.AssistantItems.empty() && ran.NativeHandle.empty(),
			   "no misleading answer or session handle survives a wrong-folder run");

		// Added Claude agent: Check catches the working-directory mismatch.
		{
			auto f = setup_fixture{ };
			f.Host->add_agent({ .Name = "Wrong-Folder Sandbox Claude", .Protocol = core::agent_protocol::claude_stream_json, .Program = text(stub), .CheckArguments = { "--version" } }, true);
			f.settle();
			f.check();
			const auto state = f.state();
			expect(state.State.AgentCheck.State == core::setup_check_state::failed
					   && state.State.AgentCheck.Failure == core::agent_setup_failure::working_directory_mismatch,
				   "Check catches a custom Claude launcher that ignores BetterPullReview's folder: " + state.CheckDetail);
			expect(state.CheckDetail.find("reported_cwd: /sandbox/unrelated-repo\n") != std::string::npos,
				   "Check detail names the folder the launcher started in: " + state.CheckDetail);
		}
		// Wrapped Claude Code row: Check also catches it when --version falls back to the probe turn.
		{
			auto f = setup_fixture{ };
			f.Host->add_agent(core::preset_agent_entry(core::setup_agent::claude_code, core::codex_protocol_choice::app_server, text(stub)), true);
			f.settle();
			f.check();
			const auto state = f.state();
			expect(state.State.AgentCheck.State == core::setup_check_state::failed
					   && state.State.AgentCheck.Failure == core::agent_setup_failure::working_directory_mismatch,
				   "Check catches a wrapped Claude Code launcher that ignores BetterPullReview's folder: " + state.CheckDetail);
		}
	}
} // namespace

auto main(int argc, char** argv) -> int
try {
	QCoreApplication                application{ argc, argv };
	const auto                      root = bpr::tests::make_scratch_directory("bpr-sandbox-launcher");
	const bpr::tests::scratch_guard owned{ root };
	test_a_chat_and_a_resumed_run_answer(root);
	test_check_of_the_claude_code_row(root);
	test_check_of_an_added_claude_agent(root);
	test_a_failed_sign_in_ends_at_the_first_retry(root);
	test_wrong_working_directory_is_refused(root);
	std::cout << "sandbox-wrapper-tests:pass\n";
	return EXIT_SUCCESS;
} catch (...) {
	return bpr::tests::failing_exit();
}
