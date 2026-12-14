#include "bpr/application/agent_setup_host.hpp"
#include "bpr/application/agent_run_diagnosis.hpp"
#include "bpr/application/agent_scratch_folder.hpp"
#include "bpr/application/antigravity_settings_folder.hpp"
#include "bpr/application/operation_diagnostics.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <random>
#include <stop_token>
#include <utility>

namespace bpr::application {
	namespace {
		[[nodiscard]] auto found_how(const core::agent_found_in aOrigin) noexcept -> core::agent_found_how
		{
			return aOrigin == core::agent_found_in::path ? core::agent_found_how::on_path : core::agent_found_how::usual_folder;
		}

		[[nodiscard]] auto bounded(std::string aText) -> std::string
		{
			if (aText.size() > maximum_agent_check_detail_bytes) {
				aText.erase(0U, aText.size() - maximum_agent_check_detail_bytes);
			}
			return aText;
		}

		/// [[BPR-2348]]. What a custom agent's check ran: its program by path
		/// and its arguments as the entry lists them, then, when the check
		/// added its own, that it did. Nothing here is not already in the entry.
		[[nodiscard]] auto ran_words(const std::string& aProgram, const std::vector<std::string>& aArguments, const bool aCheckAdds) -> std::string
		{
			auto words = "Ran: " + aProgram;
			for (const auto& argument : aArguments) {
				words += ' ';
				words += argument;
			}
			if (aCheckAdds) {
				words += " …and the check's own";
			}
			return words;
		}

		/// The details: what ran first, then the run's own, bounded together.
		[[nodiscard]] auto ran_with(std::string aRan, std::string aDetail) -> std::string
		{
			if (aRan.size() + 1U >= maximum_agent_check_detail_bytes) {
				aRan.resize(maximum_agent_check_detail_bytes / 2U);
			}
			const auto room = maximum_agent_check_detail_bytes - aRan.size() - 1U;
			if (aDetail.size() > room) {
				aDetail.erase(0U, aDetail.size() - room);
			}
			return aDetail.empty() ? aRan : aRan + "\n" + aDetail;
		}

		[[nodiscard]] auto detail_of(const agent_run_result& aResult) -> std::string
		{
			auto outcome = std::string{ name(aResult.Outcome) };
			if (aResult.ExitCode) {
				outcome += " (exit " + std::to_string(*aResult.ExitCode) + ")";
			}
			auto output = std::string{ };
			for (const auto& event : aResult.Events) {
				output += '\n';
				output += bounded(event.Text);
				output = bounded(std::move(output));
			}
			if (!aResult.StandardError.empty()) {
				output += "\nstderr:\n";
				output += bounded(aResult.StandardError);
				output = bounded(std::move(output));
			}
			const auto available = maximum_agent_check_detail_bytes - outcome.size();
			return outcome + output.substr(output.size() > available ? output.size() - available : 0U);
		}

		/// [[BPR-1828]]. What a check's last process run said, for its
		/// diagnostic line: counts and an exit code, never its output.
		struct check_run
		{
			core::operation_process Process = core::operation_process::none;
			std::optional<int>      ExitCode;
			std::uint32_t           Runs                     = 0U;
			bool                    VerifiedWorkingDirectory = false;
		};

		[[nodiscard]] auto run_of(const agent_run_result& aResult, const std::uint32_t aRuns) -> check_run
		{
			return { .Process = operation_process_of(aResult.Outcome), .ExitCode = aResult.ExitCode, .Runs = aRuns, .VerifiedWorkingDirectory = aResult.Outcome == agent_run_outcome::success && !aResult.ReportedWorkingDirectory.empty() };
		}

		/// [[BPR-2305]]. What a custom Codex JSONL agent's instructions probe
		/// runs with; [[BPR-2320]] and a custom Claude agent's stream JSON
		/// turn.
		struct codex_probe
		{
			core::agent_profile              Profile;
			std::string                      Program;
			std::vector<std::string>         Leading;
			core::agent_instruction_delivery Delivery = core::agent_instruction_delivery::system_prompt;
			environment_reader               Parent;
			agent_run_checks                 Checks = agent_run_checks::strict;
			// RFC-BPR-0134 ([[BPR-2480]], [[BPR-2481]]). The entry's own launch
			// profile, which its runs render through.
			std::optional<core::launch_profile> Launch;
		};

		/// [[BPR-2305]]. A model answers in about this long; more is a check
		/// that did not answer.
		constexpr auto codex_probe_timeout_milliseconds = 120'000;

		constexpr auto catalog_retry_interval_milliseconds = 60'000;

		[[nodiscard]] auto same_catalog_program(const core::agent_entry& aFirst, const core::agent_entry& aSecond) -> bool
		{
			return aFirst.Protocol == aSecond.Protocol && aFirst.Program == aSecond.Program && aFirst.Arguments == aSecond.Arguments;
		}

		[[nodiscard]] auto codex_catalog(const agent_run_result& aResult) -> agent_harness_catalog
		{
			auto catalog = agent_harness_catalog{ .Models = decode_agent_model_catalog(aResult) };
			for (const auto& model : catalog.Models) {
				for (const auto& effort : model.Efforts) {
					if (!std::ranges::contains(catalog.Efforts, effort) && catalog.Efforts.size() < maximum_catalog_efforts) {
						catalog.Efforts.push_back(effort);
					}
				}
			}
			return catalog;
		}

		/// The first line a check printed, bounded: a launcher's version.
		[[nodiscard]] auto first_line_of(const agent_run_result& aResult) -> std::string
		{
			for (const auto& event : aResult.Events) {
				const auto text = std::string_view{ event.Text };
				const auto line = text.substr(0U, text.find('\n'));
				if (!line.empty()) {
					return std::string{ line.substr(0U, 120U) };
				}
			}
			return { };
		}

		struct probe_answer
		{
			core::setup_check Check;
			std::string       Detail;
			check_run         Run;
		};

		[[nodiscard]] auto working_directory_refusal_detail(const agent_run_result& aResult) -> std::optional<std::string>
		{
			if (aResult.Outcome != agent_run_outcome::protocol_failure) {
				return std::nullopt;
			}
			if (aResult.ProtocolFailure == agent_protocol_failure::working_directory_unreported) {
				return std::string{ agent_working_directory_unreported_words } + "\n" + detail_of(aResult);
			}
			if (aResult.ProtocolFailure == agent_protocol_failure::working_directory_mismatch) {
				const auto reported = aResult.ReportedWorkingDirectory.empty() ? std::string{ } : "reported_cwd: " + aResult.ReportedWorkingDirectory + "\n";
				return reported + detail_of(aResult);
			}
			return std::nullopt;
		}

		/// What a check run that did not answer means for the agent row.
		[[nodiscard]] auto unanswered(const agent_run_outcome aOutcome) -> std::optional<core::agent_setup_failure>
		{
			switch (aOutcome) {
			case agent_run_outcome::success:
			case agent_run_outcome::nonzero_exit:            return std::nullopt;
			case agent_run_outcome::timeout:                 return core::agent_setup_failure::timed_out;
			case agent_run_outcome::workspace_unavailable:   return core::agent_setup_failure::workspace_unavailable;
			case agent_run_outcome::cancelled:
			case agent_run_outcome::failed_to_start:
			case agent_run_outcome::protocol_failure:
			case agent_run_outcome::private_storage_failure:
			case agent_run_outcome::stale_result:            return core::agent_setup_failure::failed_to_start;
			}
			return core::agent_setup_failure::failed_to_start;
		}

		/// [[BPR-2305]]. Asks a custom Codex JSONL agent the probe's question
		/// with the rule given as its Instructions setting says. Followed: the
		/// check passes. An answer that is not Codex's JSON lines is a program
		/// that runs Codex under a terminal (a launcher before its pipe mode),
		/// named with the version its own check printed. Ignored as developer
		/// instructions: asked again with the rule at the start of the prompt,
		/// and when that is followed the check says so (`instructions_dropped`)
		/// so setup can offer the switch.
		[[nodiscard]] auto probe_codex_instructions(agent_process_port& aProcess, const codex_probe& aProbe, const std::string& aVersion, const std::stop_token& aStop) -> probe_answer
		{
			const auto run = [&](const core::agent_instruction_delivery aDelivery) {
				return aProcess.run(build_codex_instructions_probe(aProbe.Profile, aProbe.Program, aProbe.Leading, aDelivery, aProbe.Parent, aProbe.Launch), codex_probe_timeout_milliseconds, { }, aStop);
			};
			const auto first = run(aProbe.Delivery);
			auto       ran   = run_of(first, 1U);
			if (auto directory = working_directory_refusal_detail(first)) {
				return { .Check = core::fail_check(core::agent_setup_failure::working_directory_mismatch), .Detail = std::move(*directory), .Run = ran };
			}
			if (codex_instructions_followed(first)) {
				return { .Check = core::setup_check{ .State = core::setup_check_state::passed, .Version = aVersion }, .Run = ran };
			}
			if (first.Outcome == agent_run_outcome::protocol_failure
				&& (first.ProtocolFailure == agent_protocol_failure::malformed_frame || first.ProtocolFailure == agent_protocol_failure::incomplete_frame)) {
				return { .Check = core::fail_check(core::agent_setup_failure::output_unreadable), .Detail = (aVersion.empty() ? std::string{ } : "version: " + aVersion + "\n") + detail_of(first), .Run = ran };
			}
			if (first.Outcome != agent_run_outcome::success) {
				return { .Check = core::fail_check(unanswered(first.Outcome).value_or(core::agent_setup_failure::status_unreadable)), .Detail = detail_of(first), .Run = ran };
			}
			if (aProbe.Delivery == core::agent_instruction_delivery::system_prompt && !aStop.stop_requested()) {
				const auto second = run(core::agent_instruction_delivery::message);
				ran               = run_of(second, 2U);
				if (auto directory = working_directory_refusal_detail(second)) {
					return { .Check = core::fail_check(core::agent_setup_failure::working_directory_mismatch), .Detail = std::move(*directory), .Run = ran };
				}
				if (codex_instructions_followed(second)) {
					return { .Check = core::fail_check(core::agent_setup_failure::instructions_dropped), .Detail = detail_of(first), .Run = ran };
				}
			}
			return { .Check = core::fail_check(core::agent_setup_failure::instructions_not_followed), .Detail = detail_of(first), .Run = ran };
		}

		/// [[BPR-2320]]. Asks a custom Claude agent one short tool-free turn
		/// through its program. It passes only when the answer arrives as
		/// stream JSON with Claude's init frame. A program that writes
		/// nothing, or text that is not the protocol (a double-click entry
		/// that opens a terminal, a launcher's banner), is named with the
		/// first line it wrote and the version its own check printed.
		[[nodiscard]] auto probe_claude_stream(agent_process_port& aProcess, const codex_probe& aProbe, const std::string& aVersion, const std::stop_token& aStop) -> probe_answer
		{
			const auto answer = aProcess.run(build_claude_stream_probe(aProbe.Profile, aProbe.Program, aProbe.Leading, aProbe.Parent, aProbe.Checks, aProbe.Launch), codex_probe_timeout_milliseconds, { }, aStop);
			const auto ran    = run_of(answer, 1U);
			if (claude_stream_answered(answer)) {
				// [[BPR-2178]]. With no check command, or one refused as a `-p`
				// run, the version is the one Claude's init frame named.
				return { .Check = core::setup_check{ .State = core::setup_check_state::passed, .Version = aVersion.empty() ? claude_init_version(answer) : aVersion }, .Run = ran };
			}
			// [[BPR-2440]]. A launcher that started Claude in another folder
			// (such as a fixed repository) cannot read a pull request's
			// checkout; fail Check rather than appearing set up.
			if (auto directory = working_directory_refusal_detail(answer)) {
				return { .Check = core::fail_check(core::agent_setup_failure::working_directory_mismatch), .Detail = std::move(*directory), .Run = ran };
			}
			// [[BPR-2178]]. A failed sign-in is said as one, not as a turn
			// that did not start.
			if (answer.Outcome == agent_run_outcome::protocol_failure && answer.ProtocolFailure == agent_protocol_failure::not_signed_in) {
				return { .Check = core::fail_check(core::agent_setup_failure::not_signed_in), .Detail = detail_of(answer), .Run = ran };
			}
			const auto unreadable = answer.Outcome == agent_run_outcome::success
				|| (answer.Outcome == agent_run_outcome::protocol_failure
					&& (answer.ProtocolFailure == agent_protocol_failure::malformed_frame || answer.ProtocolFailure == agent_protocol_failure::incomplete_frame));
			if (!unreadable) {
				return { .Check = core::fail_check(unanswered(answer.Outcome).value_or(core::agent_setup_failure::status_unreadable)), .Detail = detail_of(answer), .Run = ran };
			}
			auto wrote = answer.RejectedOutputLine.empty() ? first_line_of(answer) : answer.RejectedOutputLine.substr(0U, 120U);
			std::ranges::replace(wrote, '\n', ' ');
			auto detail = aVersion.empty() ? std::string{ } : "version: " + aVersion + "\n";
			detail += "wrote: " + (wrote.empty() ? std::string{ "nothing" } : wrote) + "\n";
			return { .Check = core::fail_check(core::agent_setup_failure::output_unreadable), .Detail = detail + detail_of(answer), .Run = ran };
		}

		/// RFC-BPR-0131 ([[BPR-2426]]). What an Antigravity check answered,
		/// and the catalog its session offered when it opened one.
		struct antigravity_answer
		{
			probe_answer          Answer;
			agent_harness_catalog Catalog;
		};

		/// [[BPR-2426]]. Redacted: what the check learned, in its own words,
		/// never the agent's output or standard error, which can hold paths
		/// and account details.
		[[nodiscard]] auto antigravity_detail(const std::string& aVersion, const agent_run_result& aRun) -> std::string
		{
			auto detail = aVersion.empty() ? std::string{ } : "version: " + aVersion + "\n";
			detail += "outcome: " + std::string{ name(aRun.Outcome) };
			if (aRun.ExitCode) {
				detail += " (exit " + std::to_string(*aRun.ExitCode) + ")";
			}
			if (aRun.ProtocolFailure) {
				detail += "\nprotocol: " + std::string{ name(*aRun.ProtocolFailure) };
			}
			if (!aRun.RefusalReason.empty()) {
				detail += "\n" + aRun.RefusalReason;
			}
			if (!aRun.StandardError.empty()) {
				detail += "\nstderr: " + std::to_string(aRun.StandardError.size()) + " bytes, not shown";
			}
			return bounded(std::move(detail));
		}

		/// [[BPR-2426]]. Antigravity CLI's Check, all within
		/// `agent_status_timeout_milliseconds`: its version command (when
		/// `aVersion`), then a bounded ACP `initialize` and `session/new` in
		/// an empty folder of its own, closed when the agent advertises
		/// `session/close`. It never sends a prompt. A session is ready; a
		/// sign-in the agent asks for, a version older than ACP or another ACP
		/// version, a program that does not start and any other protocol error
		/// are each said apart.
		/// [[BPR-2427]]. Why a Check of Antigravity started no `agy acp`: no
		/// recorded qualification here, or one that does not name the version
		/// its command reported. `agent_setup_view` says it from this prefix.
		constexpr auto antigravity_unqualified_detail = std::string_view{ "qualification: " };
		/// [[BPR-2495]]. No record admits an Antigravity test here.
		constexpr auto antigravity_unqualified_test
			= std::string_view{ "No qualified launch of Antigravity CLI on this computer covers this agent's Web search setting, so it wasn't started." };

		/// [[BPR-2495]]. What an Antigravity test starts under: the records
		/// this build carries, this platform and BetterPullReview's own
		/// settings folder, the one its runs use.
		struct launch_test_antigravity
		{
			std::vector<core::antigravity_qualification> Records;
			core::agent_host_platform                    Platform = core::agent_host_platform::other;
			std::filesystem::path                        SettingsFolder;
		};
		/// The first line of a signed-out Check's detail: the sign-in command.
		constexpr auto antigravity_sign_in_detail = std::string_view{ "sign in: " };

		[[nodiscard]] auto check_antigravity(agent_process_port& aProcess, const core::agent_profile& aProfile, const std::string& aProgram, const std::vector<std::string>& aLeading,
											 const environment_reader& aParent, const bool aVersion, const std::optional<core::antigravity_qualification>& aRecord,
											 const std::filesystem::path& aSettingsFolder, const core::agent_host_platform aPlatform, const std::stop_token& aStop)
			-> antigravity_answer
		{
			const auto started = std::chrono::steady_clock::now();
			auto       version = std::string{ };
			auto       runs    = std::uint32_t{ 0U };
			if (aVersion) {
				auto asked        = agent_launch_request{ };
				asked.Protocol    = core::agent_protocol::external_terminal;
				asked.Session     = core::agent_session_id{ 1U };
				asked.Executable  = aProgram;
				asked.Arguments   = aLeading;
				asked.WritingOnly = true;
				asked.Path        = core::agent_run_path::agent_check;
				asked.Environment = materialize_agent_environment(aProfile, aParent);
				asked.Arguments.emplace_back("--version");
				const auto said = aProcess.run(asked, agent_status_timeout_milliseconds, { }, aStop);
				runs            = 1U;
				if (said.Outcome != agent_run_outcome::success) {
					const auto failure = unanswered(said.Outcome).value_or(core::agent_setup_failure::failed_to_start);
					return { .Answer = { .Check = core::fail_check(failure), .Detail = "agy --version\n" + antigravity_detail({ }, said), .Run = run_of(said, runs) } };
				}
				version = core::antigravity_version_of(first_line_of(said)).value_or(std::string{ });
				if (!version.empty() && !core::antigravity_version_supported(version)) {
					return { .Answer = { .Check  = core::fail_check(core::agent_setup_failure::unsupported_version),
										 .Detail = "version: " + version + "\nAntigravity CLI " + std::string{ core::minimum_antigravity_version } + " or later speaks ACP.",
										 .Run    = run_of(said, runs) } };
				}
			}
			// RFC-BPR-0131 ([[BPR-2427]]). `agy acp` starts only under a
			// recorded qualification of this platform, and of the version its
			// command reported when it reported one; `initialize` is checked
			// against the record again.
			if (!aRecord || (!version.empty() && !core::admit_antigravity_runtime(*aRecord, version))) {
				return { .Answer = { .Check  = core::fail_check(core::agent_setup_failure::unsupported_version),
									 .Detail = std::string{ antigravity_unqualified_detail } + (version.empty() ? std::string{ "unknown" } : version),
									 .Run    = { .Runs = runs } } };
			}
			const auto spent = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
			const auto left  = agent_status_timeout_milliseconds - static_cast<int>(std::min<std::int64_t>(spent, agent_status_timeout_milliseconds));
			if (left <= 0 || aStop.stop_requested()) {
				return { .Answer = { .Check = core::fail_check(aStop.stop_requested() ? core::agent_setup_failure::failed_to_start : core::agent_setup_failure::timed_out), .Run = { .Runs = runs } } };
			}
			auto probe = build_antigravity_session_check_launch(aProfile, aProgram, aLeading, aParent);
			// RFC-BPR-0131 amendment of 2026-11-29 ([[BPR-2429]]). A record
			// naming BetterPullReview's own settings folder checks under it, as
			// a review would start.
			if ((aRecord->OwnSettingsFolder && !prepare_antigravity_settings_folder(aSettingsFolder))
				|| !apply_antigravity_qualification(probe, *aRecord, aSettingsFolder.string())) {
				return { .Answer = { .Check = core::fail_check(core::agent_setup_failure::failed_to_start), .Run = { .Runs = runs } } };
			}
			const auto session = aProcess.run(probe, left, { }, aStop);
			++runs;
			auto answer       = antigravity_answer{ };
			answer.Answer.Run = run_of(session, runs);
			if (version.empty()) {
				// The version the agent itself reported, when its command named none.
				for (const auto& reported : session.Metadata.ProtocolReported) {
					if (reported.ToolVersion) {
						version = *reported.ToolVersion;
					}
				}
			}
			if (session.Outcome == agent_run_outcome::success) {
				answer.Answer.Check = core::setup_check{ .State = core::setup_check_state::passed, .Version = version.size() <= core::maximum_agent_version_bytes ? version : std::string{ } };
				answer.Catalog      = decode_antigravity_session_catalog(session);
				return answer;
			}
			auto failure = unanswered(session.Outcome).value_or(core::agent_setup_failure::failed_to_start);
			if (session.Outcome == agent_run_outcome::protocol_failure) {
				failure = session.ProtocolFailure == agent_protocol_failure::not_signed_in   ? core::agent_setup_failure::not_signed_in
					: session.ProtocolFailure == agent_protocol_failure::unsupported_version ? core::agent_setup_failure::unsupported_version
																							 : core::agent_setup_failure::status_unreadable;
			}
			answer.Answer.Check  = core::fail_check(failure);
			answer.Answer.Detail = antigravity_detail(version, session);
			if (failure == core::agent_setup_failure::not_signed_in) {
				// The exact command that signs in for the folder the review
				// names (on macOS, the user's own shared Keychain sign-in).
				answer.Answer.Detail = std::string{ antigravity_sign_in_detail }
					+ core::antigravity_sign_in_command(aProgram, aRecord->OwnSettingsFolder ? aSettingsFolder.string() : std::string{ }, aPlatform) + "\n" + answer.Answer.Detail;
			}
			return answer;
		}
	} // namespace

	namespace {
		auto mint_agent_identity() -> std::string
		{
			auto           random   = std::random_device{ };
			auto           identity = std::string{ };
			constexpr auto digits   = std::string_view{ "0123456789abcdef" };
			for (auto index = 0U; index < 32U; ++index) {
				identity += digits[random() & 15U];
			}
			return identity;
		}
	}

	struct agent_setup_host::implementation final : std::enable_shared_from_this<implementation>
	{
		explicit implementation(agent_setup_dependencies aDependencies)
			: Dependencies{ std::move(aDependencies) }
		{
			Projection.PolicyPending = true;
			const auto platform      = Dependencies.Platform;
			if (platform == core::agent_host_platform::linux_x86_64 || platform == core::agent_host_platform::linux_arm64) {
				const auto record = core::antigravity_check_qualification(Dependencies.AntigravityQualifications, platform);
				if (record && record->OwnSettingsFolder) {
					Projection.SeparateAntigravityLogin = agent_setup_projection::login_location{ platform, Dependencies.AntigravitySettingsFolder.string() };
				}
			}
		}

		/// [[BPR-2495]]. What an Antigravity test starts under here.
		[[nodiscard]] auto test_antigravity() const -> launch_test_antigravity
		{
			return { .Records = Dependencies.AntigravityQualifications, .Platform = Dependencies.Platform, .SettingsFolder = Dependencies.AntigravitySettingsFolder };
		}

		/// Runs `aTask` on `aLane`, then `aSettle` with its answer on the
		/// decision lane, unless the host has shut down. Counted, so the host
		/// is quiescent only when nothing is waiting to settle. False when
		/// nothing was posted.
		template <typename Task, typename Settle>
		auto off_lane(effect_executor* const aLane, Task aTask, Settle aSettle) -> bool
		{
			if (Closing || aLane == nullptr || Dependencies.Decision == nullptr) {
				return false;
			}
			++Outstanding;
			try {
				aLane->post([self = shared_from_this(), task = std::move(aTask), settle = std::move(aSettle)]() mutable {
					if (self->Closing) {
						--self->Outstanding;
						return;
					}
					auto result = std::optional<decltype(task())>{ };
					try {
						result.emplace(task());
					} catch (...) { }
					try {
						self->Dependencies.Decision->post([owner = self, reply = std::move(settle), answer = std::move(result)]() mutable {
							--owner->Outstanding;
							if (!owner->Closing && answer) {
								reply(std::move(*answer));
							}
						});
					} catch (...) {
						--self->Outstanding;
					}
				});
			} catch (...) {
				--Outstanding;
				return false;
			}
			return true;
		}

		/// The rows, choice and step from what was found and saved.
		void derive()
		{
			auto& state              = Projection.State;
			state.Rows               = core::agent_setup_rows(Found, Dependencies.Profiles, Policy, Projection.Preferences.CodexProtocol);
			const auto saved         = Picked ? Picked : Projection.Preferences.Chosen;
			state.Chosen             = core::choose_setup_agent(state.Rows, saved);
			const auto* const row    = chosen_row();
			const auto* const entry  = preferred_entry();
			Projection.ChecksSignIn  = row != nullptr && row->Agent != core::setup_agent::plain_text_harness && (entry == nullptr || entry->Preset.has_value());
			Projection.ChecksWrapper = row != nullptr && row->Agent == core::setup_agent::claude_code && row->How == core::agent_found_how::saved_program
				&& (entry == nullptr || entry->Preset);
			Projection.Searched = core::searched_setup_agents(Dependencies.Profiles, Policy, Projection.Preferences.CodexProtocol);
			Projection.Step     = core::current_setup_step(state);
			Projection.Names    = Dependencies.Names;
			// Owner report: the Agent step shows the agent list as it is now,
			// whichever surface changed it.
			Projection.Choices = core::agent_setup_choices({
				.Entries   = Projection.Preferences.Agents,
				.Preferred = Projection.Preferences.PreferredAgent,
				.Chosen    = state.Chosen,
				.Found     = Found,
				.Located   = Located,
				.Profiles  = Dependencies.Profiles,
				.Policy    = Policy,
				.Codex     = Projection.Preferences.CodexProtocol,
			});
		}

		[[nodiscard]] auto steady_milliseconds() const -> std::int64_t
		{
			return Dependencies.SteadyMilliseconds ? Dependencies.SteadyMilliseconds()
												   : std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
		}

		void publish()
		{
			derive();
			// [[BPR-2215]]. A running workspace check keeps the instant it
			// started across every projection until it ends.
			if (Projection.State.WorkspaceCheck.State != core::setup_check_state::running) {
				Projection.WorkspaceCheckStartedMs.reset();
			} else if (!Projection.WorkspaceCheckStartedMs) {
				Projection.WorkspaceCheckStartedMs = steady_milliseconds();
			}
			++Projection.Generation;
			if (Dependencies.Publish) {
				try {
					Dependencies.Publish(Projection);
				} catch (...) { }
			}
		}

		/// [[BPR-2254]]. While the saved settings cannot be read, nothing is
		/// written over them and no change is kept.
		[[nodiscard]] auto settings_unreadable() const noexcept -> bool { return Projection.SettingsUnreadable; }

		void save()
		{
			if (Dependencies.Store == nullptr || settings_unreadable() || !valid(Projection.Preferences)) {
				return;
			}
			off_lane(
				Dependencies.Effects, [store = Dependencies.Store, preferences = Projection.Preferences] { return store->store(preferences); }, [](bool) { });
		}

		/// [[BPR-1753]]. Agents are a list. Settings kept before they were
		/// are not read into it (owner, 2026-11-20: no legacy support): an
		/// unmoved profile starts with the list it has.
		void move_into_list()
		{
			auto& preferences       = Projection.Preferences;
			auto  changed           = !preferences.AgentsMoved;
			preferences.AgentsMoved = true;
			for (auto& entry : preferences.Agents) {
				if (entry.Identity.empty()) {
					entry.Identity = mint_agent_identity();
					changed        = true;
				}
			}
			if (changed) {
				save();
			}
		}

		/// The entry setup chose, when there is one; while Check all runs,
		/// the entry it checks now.
		[[nodiscard]] auto preferred_entry() const -> const core::agent_entry*
		{
			const auto& agents = Projection.Preferences.Agents;
			if (CheckingOverride && Projection.CheckingEntry) {
				const auto checking = std::ranges::find(agents, *Projection.CheckingEntry, &core::agent_entry::Id);
				return checking == agents.end() ? nullptr : &*checking;
			}
			const auto found = std::ranges::find(agents, Projection.Preferences.PreferredAgent, &core::agent_entry::Id);
			if (Projection.Preferences.PreferredAgent != 0U && found != agents.end()) {
				return &*found;
			}
			// [[BPR-1769]]. Detection can choose the sole installed agent
			// before a preferred entry was saved (including a migrated wrapper).
			// Its existing preset is still the effective program and arguments.
			const auto chosen = Projection.State.Chosen ? Projection.State.Chosen : Projection.Preferences.Chosen;
			return chosen ? core::find_preset_entry(agents, *chosen) : nullptr;
		}

		void apply_programs()
		{
			if (Dependencies.Programs) {
				Dependencies.Programs->set(core::setup_agent::codex, Projection.Preferences.CodexProgram);
				Dependencies.Programs->set(core::setup_agent::plain_text_harness, Projection.Preferences.HarnessProgram);
			}
		}

		void reset_checks()
		{
			// [[BPR-1828]]. A check still running is cancelled here; one
			// still waiting for the agents to be looked for never began.
			if (Projection.Checking && !PendingCheck) {
				record_operation(Dependencies.Log.get(), { .Action = CheckAction, .Failure = core::operation_failure::cancelled, .DurationMilliseconds = CheckWatch.milliseconds() });
			}
			++CheckGeneration;
			PendingCheck     = false;
			CheckingOverride = false;
			CheckQueue.clear();
			Projection.CheckingEntry.reset();
			Projection.CheckedEntry.reset();
			Projection.VerifiedWorkingDirectoryEntry.reset();
			Projection.CheckStep        = agent_check_step::unknown;
			Projection.State.AgentCheck = { };
			Projection.Checking         = false;
			Projection.CheckDetail.clear();
		}

		[[nodiscard]] auto chosen_row() const -> const core::agent_setup_row*
		{
			const auto& state = Projection.State;
			auto        agent = state.Chosen;
			// [[BPR-2051]]. Check all checks each entry's own kind of agent.
			if (CheckingOverride) {
				const auto* const entry = preferred_entry();
				agent                   = entry == nullptr ? std::nullopt : std::optional{ entry->Preset ? *entry->Preset : core::setup_agent_of(entry->Protocol) };
			}
			if (!agent) {
				return nullptr;
			}
			const auto row = std::ranges::find(state.Rows, *agent, &core::agent_setup_row::Agent);
			return row == state.Rows.end() || !row->Verdict.Permitted ? nullptr : &*row;
		}

		/// \brief [[BPR-2348]]. The entry being checked when it names its own
		/// Program and its host's policy permits it: it is checked with that
		/// Program, whatever detection found for its kind. None otherwise, and
		/// the check takes the program found for the entry's kind.
		[[nodiscard]] auto own_program_entry() const -> const core::agent_entry*
		{
			const auto* const entry = preferred_entry();
			if (entry == nullptr || entry->Program.empty()) {
				return nullptr;
			}
			const auto choice = std::ranges::find(Projection.Choices, entry->Id, &core::agent_setup_choice::Entry);
			return choice != Projection.Choices.end() && choice->Verdict.Permitted ? entry : nullptr;
		}

		/// [[BPR-1828]]. A check's start: its kind and its stopwatch.
		void begin_check(const core::operation_action aAction)
		{
			CheckAction = aAction;
			CheckWatch  = operation_stopwatch{ };
			record_operation(Dependencies.Log.get(), { .Action = aAction }, true);
		}

		/// [[BPR-2254]]. A check while the saved settings cannot be read
		/// checks nothing: none of the reviewer's agents is known, so it says
		/// that, naming the file, instead of an agent that is not found.
		void refuse_check()
		{
			CheckQueue.clear();
			CheckingOverride = false;
			Projection.CheckingEntry.reset();
			const auto generation = ++CheckGeneration;
			const auto agent      = Picked ? *Picked : Projection.Preferences.Chosen.value_or(core::setup_agent::claude_code);
			begin_check(core::operation_action::agent_status_check);
			settle_check(generation, agent, core::fail_check(core::agent_setup_failure::settings_unreadable), Projection.SettingsFile, { }, agent_check_step::unknown);
		}

		void settle_check(const std::uint64_t aGeneration, const core::setup_agent aAgent, core::setup_check aCheck, std::string aDetail, const check_run aRun = { },
						  const agent_check_step aStep = agent_check_step::sign_in)
		{
			if (aGeneration != CheckGeneration) {
				return;
			}
			const auto failure = aCheck.State == core::setup_check_state::passed ? core::operation_failure::none
																				 : operation_failure_of(aCheck.Failure.value_or(core::agent_setup_failure::failed_to_start));
			record_operation(Dependencies.Log.get(), { .Action = CheckAction, .Failure = failure, .Process = aRun.Process, .ExitCode = aRun.Process == core::operation_process::none ? std::nullopt : aRun.ExitCode, .DurationMilliseconds = CheckWatch.milliseconds(), .Count = aRun.Runs });
			Projection.Checking         = false;
			Projection.State.AgentCheck = std::move(aCheck);
			Projection.CheckDetail      = Projection.State.AgentCheck.State == core::setup_check_state::passed ? std::string{ } : std::move(aDetail);
			// [[BPR-2051]]. The entry's last check is kept across restarts.
			// [[BPR-2320]]. The result names the entry it checked.
			Projection.CheckStep = aStep;
			Projection.CheckedEntry.reset();
			Projection.VerifiedWorkingDirectoryEntry.reset();
			if (const auto* const entry = preferred_entry(); entry != nullptr) {
				keep_entry_check(entry->Id, Projection.State.AgentCheck);
				Projection.CheckedEntry = entry->Id;
				if (aRun.VerifiedWorkingDirectory && Projection.State.AgentCheck.State == core::setup_check_state::passed) {
					Projection.VerifiedWorkingDirectoryEntry = entry->Id;
				}
			}
			if (CheckingOverride) {
				if (!CheckQueue.empty()) {
					Projection.CheckingEntry = CheckQueue.front();
					CheckQueue.erase(CheckQueue.begin());
					publish();
					start_check();
					return;
				}
				// Check all is done: the chosen agent's own result again.
				CheckingOverride = false;
				Projection.CheckingEntry.reset();
				const auto* const chosen = preferred_entry();
				const auto* const kept   = chosen != nullptr ? entry_check(Projection.Preferences, chosen->Id) : nullptr;
				if (kept != nullptr) {
					Projection.State.AgentCheck = *kept;
					Projection.CheckedEntry     = chosen->Id;
					Projection.CheckStep        = agent_check_step::unknown;
				}
				publish();
				return;
			}
			Projection.CheckingEntry.reset();
			if (Projection.State.AgentCheck.State == core::setup_check_state::passed) {
				const auto* const entry     = preferred_entry();
				const auto        preferred = entry != nullptr ? entry->Id : Projection.Preferences.PreferredAgent;
				if (Projection.Preferences.Chosen != aAgent || Projection.Preferences.PreferredAgent != preferred) {
					Projection.Preferences.Chosen         = aAgent;
					Projection.Preferences.PreferredAgent = preferred;
					save();
				}
			}
			publish();
		}

		/// [[BPR-2051]]. Keeps an entry's settled check; a running or
		/// unrun check is not a result.
		void keep_entry_check(const std::uint32_t aId, core::setup_check aCheck)
		{
			if (aCheck.State != core::setup_check_state::passed && aCheck.State != core::setup_check_state::failed) {
				return;
			}
			if (aCheck.State == core::setup_check_state::passed) {
				aCheck.Failure.reset();
			} else if (!aCheck.Failure) {
				aCheck.Failure = core::agent_setup_failure::status_unreadable;
			}
			if (aCheck.Version.size() > maximum_agent_check_version_bytes) {
				aCheck.Version.resize(maximum_agent_check_version_bytes);
				while (!aCheck.Version.empty() && (static_cast<unsigned char>(aCheck.Version.back()) & 0xC0U) == 0x80U) {
					aCheck.Version.pop_back();
				}
				if (!aCheck.Version.empty() && (static_cast<unsigned char>(aCheck.Version.back()) & 0x80U) != 0U) {
					aCheck.Version.pop_back();
				}
			}
			auto&      records = Projection.Preferences.EntryChecks;
			const auto found   = std::ranges::find(records, aId, &agent_entry_check_record::Id);
			if (found != records.end()) {
				if (found->Check == aCheck) {
					return;
				}
				found->Check = std::move(aCheck);
			} else {
				records.push_back({ .Id = aId, .Check = std::move(aCheck) });
				std::ranges::sort(records, { }, &agent_entry_check_record::Id);
			}
			save();
		}

		/// Runs Check it works' agent row on what was found.
		void start_check();

		/// Setup chooses the entry `aId`: its kind is the pick and the checks
		/// start over. A running check is stopped first.
		void prefer_entry(const std::uint32_t aId)
		{
			const auto& agents = Projection.Preferences.Agents;
			const auto  found  = std::ranges::find(agents, aId, &core::agent_entry::Id);
			if (found == agents.end()) {
				return;
			}
			CheckStop.request_stop();
			if (Projection.Checking && Dependencies.Process != nullptr) {
				Dependencies.Process->cancel();
			}
			Projection.Preferences.PreferredAgent = aId;
			Picked                                = core::setup_agent_of(found->Protocol);
			Projection.Preferences.Chosen         = Picked;
			reset_checks();
		}

		void detect()
		{
			auto&      host           = *this;
			const auto generation     = ++host.DetectGeneration;
			host.Projection.Detecting = true;
			host.publish();
			struct inputs
			{
				std::string             Wrapper;
				std::string             Codex;
				std::string             Harness;
				std::string             Antigravity;
				agent_wrapper_inspector Inspect;
				agent_program_locator   Locate;
			};
			// Assigned member by member: GCC's optimized build reports a
			// designated-initializer temporary's defaulted strings as
			// maybe-uninitialized once it is moved.
			auto snapshot = inputs{ };
			// [[BPR-1769]]. The list (including an empty reset list) decides
			// whether a saved wrapper exists.
			const auto* const claude = core::find_preset_entry(host.Projection.Preferences.Agents, core::setup_agent::claude_code);
			snapshot.Wrapper         = claude != nullptr ? claude->Program : std::string{ };
			// [[BPR-2426]]. Antigravity's saved program is its entry's own.
			const auto* const antigravity = core::find_preset_entry(host.Projection.Preferences.Agents, core::setup_agent::antigravity_cli);
			snapshot.Antigravity          = antigravity != nullptr ? antigravity->Program : std::string{ };
			snapshot.Codex                = host.Projection.Preferences.CodexProgram;
			snapshot.Harness              = host.Projection.Preferences.HarnessProgram;
			snapshot.Inspect              = host.Dependencies.Inspect;
			snapshot.Locate               = host.Dependencies.Locate;
			// [[BPR-1753]]. A chosen entry with its own program is the
			// program setup checks for its kind, as a saved wrapper was.
			if (const auto* const entry = host.preferred_entry(); entry != nullptr && !entry->Program.empty()) {
				switch (core::setup_agent_of(entry->Protocol)) {
				case core::setup_agent::claude_code:        snapshot.Wrapper = entry->Program; break;
				case core::setup_agent::codex:              snapshot.Codex = entry->Program; break;
				case core::setup_agent::plain_text_harness: snapshot.Harness = entry->Program; break;
				case core::setup_agent::antigravity_cli:    snapshot.Antigravity = entry->Program; break;
				}
			}
			host.off_lane(
				host.Dependencies.Effects,
				[given = std::move(snapshot)] {
					auto       found       = std::vector<core::agent_detection>{ };
					auto       searchedFor = std::vector<core::agent_detection>{ };
					const auto runnable    = [&given](const std::string& aPath) { return given.Inspect && !given.Inspect(aPath); };
					const auto searched    = [&given, &found](const core::setup_agent aAgent, const core::agent_program aProgram) {
						if (!given.Locate) {
							return;
						}
						if (const auto located = given.Locate(aProgram)) {
							found.push_back({ .Agent = aAgent, .Path = located->Path, .How = found_how(located->Origin) });
						}
					};
					if (!given.Wrapper.empty()) {
						// A saved wrapper always wins; a refused one is not replaced
						// by a search, exactly as at launch.
						if (runnable(given.Wrapper)) {
							found.push_back({ .Agent = core::setup_agent::claude_code, .Path = given.Wrapper, .How = core::agent_found_how::saved_program });
						}
					} else {
						searched(core::setup_agent::claude_code, core::agent_program::claude);
					}
					if (!given.Codex.empty()) {
						if (runnable(given.Codex)) {
							found.push_back({ .Agent = core::setup_agent::codex, .Path = given.Codex, .How = core::agent_found_how::saved_program });
						}
					} else {
						searched(core::setup_agent::codex, core::agent_program::codex);
					}
					// RFC-BPR-0131 ([[BPR-2426]]). The saved `agy` first, then
					// `PATH`, then the installer's folder.
					if (!given.Antigravity.empty()) {
						if (runnable(given.Antigravity)) {
							found.push_back({ .Agent = core::setup_agent::antigravity_cli, .Path = given.Antigravity, .How = core::agent_found_how::saved_program });
						}
					} else {
						searched(core::setup_agent::antigravity_cli, core::agent_program::antigravity);
					}
					if (!given.Harness.empty() && runnable(given.Harness)) {
						found.push_back({ .Agent = core::setup_agent::plain_text_harness, .Path = given.Harness, .How = core::agent_found_how::saved_program });
					}
					// Where each popular agent's own program is, for the Agent
					// step's cards, whatever program its kind is checked with.
					for (const auto& [agent, program] : { std::pair{ core::setup_agent::claude_code, core::agent_program::claude }, std::pair{ core::setup_agent::codex, core::agent_program::codex },
														  std::pair{ core::setup_agent::antigravity_cli, core::agent_program::antigravity } }) {
						const auto searchedAlready = std::ranges::find_if(found, [agent](const core::agent_detection& aFound) {
							return aFound.Agent == agent && aFound.How != core::agent_found_how::saved_program;
						});
						if (searchedAlready != found.end()) {
							searchedFor.push_back(*searchedAlready);
						} else if (given.Locate) {
							if (const auto candidate = given.Locate(program)) {
								searchedFor.push_back({ .Agent = agent, .Path = candidate->Path, .How = found_how(candidate->Origin) });
							}
						}
					}
					return std::pair{ std::move(found), std::move(searchedFor) };
				},
				[self = shared_from_this(), generation](std::pair<std::vector<core::agent_detection>, std::vector<core::agent_detection>> aFound) {
					if (generation != self->DetectGeneration) {
						return;
					}
					self->Found                = std::move(aFound.first);
					self->Located              = std::move(aFound.second);
					self->Projection.Detecting = false;
					self->Projection.Detected  = true;
					// [[BPR-1859]]. A check asked for before the agents were
					// looked for runs now, on what was found.
					if (std::exchange(self->PendingCheck, false)) {
						self->Projection.Checking         = false;
						self->Projection.State.AgentCheck = { };
						self->derive();
						self->start_check();
						return;
					}
					self->publish();
				});
		}

		/// Invalidate a previous command without freeing its slot until its
		/// worker settles. An edit can supersede several commands in a row.
		void forget_catalog(const std::uint32_t aEntry)
		{
			Projection.Catalogs.erase(aEntry);
			Projection.CatalogFailures.erase(aEntry);
			if (const auto running = CatalogStops.find(aEntry); running != CatalogStops.end()) {
				running->second.request_stop();
			}
		}

		/// \p aProbed: the catalog came from the harness itself (Codex's
		/// `model/list`, Antigravity's session options), so an empty one is a
		/// failed probe, retried after a while.
		void settle_catalog(const std::uint32_t aEntry, const std::stop_token& aStop, const bool aProbed, agent_harness_catalog aCatalog)
		{
			CatalogStops.erase(aEntry);
			std::erase(Projection.Cataloguing, aEntry);
			if (aStop.stop_requested()) {
				static_cast<void>(start_catalog(aEntry, true));
			} else if (aProbed && aCatalog.Models.empty()) {
				Projection.CatalogFailures[aEntry] = steady_milliseconds();
			} else {
				Projection.Catalogs[aEntry] = std::move(aCatalog);
				Projection.CatalogFailures.erase(aEntry);
			}
			publish();
		}

		[[nodiscard]] auto start_catalog(const std::uint32_t aEntry, const bool aCodexOnly) -> bool
		{
			const auto& agents = Projection.Preferences.Agents;
			const auto  entry  = std::ranges::find(agents, aEntry, &core::agent_entry::Id);
			if (entry == agents.end() || Projection.Catalogs.contains(aEntry) || CatalogStops.contains(aEntry)
				|| Closing || Dependencies.Process == nullptr || Dependencies.Checks == nullptr || Dependencies.Decision == nullptr) {
				return false;
			}
			const auto program = core::entry_settings_program(entry->Protocol);
			const auto profile = std::ranges::find(Dependencies.Profiles, entry->Protocol, &core::agent_profile::Protocol);
			if (!program || profile == Dependencies.Profiles.end() || (aCodexOnly && *program != core::agent_program::codex)) {
				return false;
			}
			const auto failure = Projection.CatalogFailures.find(aEntry);
			if (failure != Projection.CatalogFailures.end() && steady_milliseconds() - failure->second < catalog_retry_interval_milliseconds) {
				return false;
			}
			// RFC-BPR-0131 ([[BPR-2426]]). Antigravity's catalog is its ACP
			// session's options: asked for when its picker opens, never as the
			// app starts, by the same bounded session Check opens.
			if (*program == core::agent_program::antigravity) {
				return start_antigravity_catalog(*entry, *profile);
			}

			const auto codex = *program == core::agent_program::codex;
			auto       path  = entry->Program;
			if (!codex && path.empty()) {
				const auto row = std::ranges::find(Found, core::setup_agent_of(entry->Protocol), &core::agent_detection::Agent);
				if (row == Found.end() || row->Path.empty()) {
					return false;
				}
				path = row->Path;
			}
			const auto stop = CatalogStops.try_emplace(aEntry).first->second.get_token();
			Projection.Cataloguing.push_back(aEntry);
			off_lane(
				Dependencies.Checks,
				[this, settingsProfile = *profile, executable = std::move(path), arguments = entry->Arguments, codex, stop]() mutable {
					auto catalog = agent_harness_catalog{ };
					try {
						if (codex && executable.empty() && Dependencies.Locate) {
							if (auto found = Dependencies.Locate(core::agent_program::codex)) {
								executable = std::move(found->Path);
							}
						}
						// [[BPR-2423]]. Every catalog program passes the host's
						// admission, whichever agent it is for.
						if (!executable.empty() && Dependencies.AdmitCatalogProgram) {
							executable = Dependencies.AdmitCatalogProgram(executable).value_or(std::string{ });
						}
						if (executable.empty() || stop.stop_requested()) {
							return catalog;
						}
						const auto launch = codex ? build_agent_model_catalog_launch(settingsProfile, std::move(executable), std::move(arguments), Dependencies.Parent)
												  : build_agent_help_launch(settingsProfile, std::move(executable), std::move(arguments), Dependencies.Parent);
						const auto watch  = operation_stopwatch{ };
						auto       ran    = agent_run_result{ .Outcome = agent_run_outcome::failed_to_start };
						try {
							ran = Dependencies.Process->run(launch, agent_status_timeout_milliseconds, { }, stop);
						} catch (...) { }
						const auto elapsed = watch.milliseconds();
						if (codex) {
							catalog = codex_catalog(ran);
							record_agent_catalog(Dependencies.Log.get(), settingsProfile.Protocol, ran, elapsed, catalog.Models.size());
						} else {
							catalog.Efforts = decode_agent_help_efforts(ran);
						}
					} catch (...) { }
					return catalog;
				},
				[this, aEntry, stop, codex](agent_harness_catalog aCatalog) {
					settle_catalog(aEntry, stop, codex, std::move(aCatalog));
				});
			return true;
		}

		[[nodiscard]] auto start_antigravity_catalog(const core::agent_entry& aEntry, const core::agent_profile& aProfile) -> bool
		{
			auto path = aEntry.Program;
			if (path.empty()) {
				const auto row = std::ranges::find(Found, core::setup_agent::antigravity_cli, &core::agent_detection::Agent);
				if (row == Found.end() || row->Path.empty()) {
					return false;
				}
				path = row->Path;
			}
			const auto id   = aEntry.Id;
			const auto stop = CatalogStops.try_emplace(id).first->second.get_token();
			Projection.Cataloguing.push_back(id);
			off_lane(
				Dependencies.Checks,
				[process = Dependencies.Process, inspect = Dependencies.Inspect, admit = Dependencies.AdmitAntigravityProgram, parent = Dependencies.Parent, settings = aProfile,
				 executable = std::move(path), leading = aEntry.Arguments, record = core::antigravity_check_qualification(Dependencies.AntigravityQualifications, Dependencies.Platform),
				 folder = Dependencies.AntigravitySettingsFolder, platform = Dependencies.Platform, stop]() mutable {
					try {
						if ((inspect && inspect(executable)) || stop.stop_requested()) {
							return agent_harness_catalog{ };
						}
						if (admit) {
							auto admitted = admit(executable);
							if (!admitted) {
								return agent_harness_catalog{ };
							}
							executable = std::move(*admitted);
						}
						return check_antigravity(*process, settings, executable, leading, parent, false, record, folder, platform, stop).Catalog;
					} catch (...) { }
					return agent_harness_catalog{ };
				},
				[this, id, stop](agent_harness_catalog aCatalog) { settle_catalog(id, stop, true, std::move(aCatalog)); });
			return true;
		}

		agent_setup_dependencies               Dependencies;
		agent_setup_projection                 Projection;
		std::optional<core::agent_host_policy> Policy;
		std::vector<core::agent_detection>     Found;
		/// Where each popular agent's own program was found by searching.
		std::vector<core::agent_detection> Located;
		/// The reviewer's own pick in this window, before or after it is saved.
		std::optional<core::setup_agent> Picked;
		std::uint64_t                    DetectGeneration  = 0U;
		std::uint64_t                    CheckGeneration   = 0U;
		std::uint64_t                    ProgramGeneration = 0U;
		std::stop_source                 CheckStop;
		/// [[BPR-2484]]. Test this agent's run, while one is.
		std::stop_source TestStop;
		bool             Testing = false;
		/// [[BPR-1859]]. A check waits for the agents to be looked for.
		bool PendingCheck = false;
		/// [[BPR-2051]]. Check all: the entries still to check after the one
		/// `Projection.CheckingEntry` names, which a check of one entry
		/// sets too ("CheckingAlone").
		std::vector<std::uint32_t> CheckQueue;
		bool                       CheckingOverride = false;
		/// [[BPR-1828]]. The running check's kind and when it started.
		core::operation_action                    CheckAction = core::operation_action::agent_status_check;
		operation_stopwatch                       CheckWatch;
		std::map<std::uint32_t, std::stop_source> CatalogStops;
		/// While the profile's saved settings are being read. An agent added
		/// meanwhile is added once they land: the read replaces the list, so
		/// an entry added before it would be dropped.
		bool                               Loading = false;
		std::vector<std::function<void()>> AfterLoad;
		std::atomic_bool                   Closing{ false };
		std::atomic_size_t                 Outstanding{ 0U };
	};

	auto separate_antigravity_login(const agent_setup_projection& aSetup, const std::optional<std::uint32_t> aEntry) -> std::string
	{
		if (!aSetup.SeparateAntigravityLogin) {
			return { };
		}
		const auto& [platform, folder] = *aSetup.SeparateAntigravityLogin;
		if (!folder.starts_with('/') || !core::valid_antigravity_settings_folder(folder)) {
			return { };
		}
		// Use only a permitted program, never the check detail or stderr.
		auto program = std::string_view{ };
		if (aEntry) {
			const auto& entries = aSetup.Preferences.Agents;
			const auto  entry   = std::ranges::find(entries, *aEntry, &core::agent_entry::Id);
			if (entry == entries.end() || entry->Protocol != core::agent_protocol::antigravity_acp) {
				return { };
			}
			const auto choice = std::ranges::find(aSetup.Choices, *aEntry, &core::agent_setup_choice::Entry);
			if (choice == aSetup.Choices.end() || !choice->Verdict.Permitted) {
				return { };
			}
			program = entry->Program;
		}
		if (program.empty()) {
			const auto row = std::ranges::find(aSetup.State.Rows, core::setup_agent::antigravity_cli, &core::agent_setup_row::Agent);
			if (row == aSetup.State.Rows.end() || !row->Verdict.Permitted) {
				return { };
			}
			program = row->Path;
		}
		if (program.empty() || std::ranges::any_of(program, [](const unsigned char aByte) { return aByte < 0x20U || aByte == 0x7fU; })) {
			return { };
		}
		return core::antigravity_sign_in_command(program, folder, platform);
	}

	auto agent_check_facts_of(const agent_setup_projection& aProjection, const bool aReviewOpen) -> core::agent_check_facts
	{
		const auto& state       = aProjection.State;
		const auto  saved       = aProjection.Preferences.Chosen;
		const auto  row         = [&state](const core::setup_agent aAgent) { return std::ranges::find(state.Rows, aAgent, &core::agent_setup_row::Agent); };
		const auto  savedAt     = saved ? row(*saved) : state.Rows.end();
		auto        facts       = core::agent_check_facts{ };
		facts.AgentsAdded       = !aProjection.Preferences.Agents.empty();
		facts.Detected          = aProjection.Detected;
		facts.Chosen            = state.Chosen && row(*state.Chosen) != state.Rows.end() && row(*state.Chosen)->Verdict.Permitted;
		facts.SavedChoice       = saved.has_value();
		facts.SavedForbidden    = savedAt != state.Rows.end() && !savedAt->Verdict.Permitted;
		facts.AgentChecking     = aProjection.Checking;
		facts.WorkspaceChecking = state.WorkspaceCheck.State == core::setup_check_state::running;
		facts.ReviewOpen        = aReviewOpen;
		return facts;
	}

	agent_setup_host::agent_setup_host(agent_setup_dependencies aDependencies)
		: Implementation{ std::make_shared<implementation>(std::move(aDependencies)) }
	{ }

	agent_setup_host::~agent_setup_host() { shutdown(); }

	void agent_setup_host::load()
	{
		auto& host = *Implementation;
		if (host.Dependencies.Store == nullptr) {
			host.publish();
			return;
		}
		// Set first: a lane that settles at once clears it again.
		host.Loading      = true;
		const auto posted = host.off_lane(
			host.Dependencies.Effects, [store = host.Dependencies.Store] { return store->load(); },
			[self = Implementation](std::optional<agent_setup_preferences> aLoaded) {
				self->Loading = false;
				if (aLoaded && valid(*aLoaded)) {
					for (const auto& previous : self->Projection.Preferences.Agents) {
						const auto current = std::ranges::find(aLoaded->Agents, previous.Id, &core::agent_entry::Id);
						if (current == aLoaded->Agents.end() || current->Identity != previous.Identity || !same_catalog_program(*current, previous)) {
							self->forget_catalog(previous.Id);
						}
					}
					self->Projection.Preferences = std::move(*aLoaded);
				} else {
					// [[BPR-2254]]. Not a fresh profile: the defaults stand in
					// for settings that exist and could not be read.
					self->Projection.SettingsUnreadable = true;
					self->Projection.SettingsFile       = self->Dependencies.StoreFile;
				}
				const auto searched = self->Projection.Detecting || self->Projection.Detected;
				if (!self->settings_unreadable()) {
					self->move_into_list();
					for (const auto& entry : self->Projection.Preferences.Agents) {
						static_cast<void>(self->start_catalog(entry.Id, true));
					}
				}
				self->apply_programs();
				if (searched) {
					// A first look may have snapshotted the legacy/default values
					// while this read was pending. Only loaded settings may land.
					self->detect();
				} else {
					self->publish();
				}
				for (auto& added : std::exchange(self->AfterLoad, { })) {
					added();
				}
			});
		if (!posted) {
			host.Loading = false;
		}
	}

	void agent_setup_host::observe_policy(std::optional<core::agent_host_policy> aPolicy)
	{
		auto& host = *Implementation;
		if (!host.Projection.PolicyPending && host.Policy == aPolicy) {
			return;
		}
		host.Projection.PolicyPending = false;
		host.Policy                   = std::move(aPolicy);
		host.publish();
	}

	void agent_setup_host::forget_policy()
	{
		auto& host = *Implementation;
		if (host.Projection.PolicyPending && !host.Policy) {
			return;
		}
		host.Projection.PolicyPending = true;
		host.Policy.reset();
		host.publish();
	}

	void agent_setup_host::detect() { Implementation->detect(); }

	void agent_setup_host::choose(const core::setup_agent aAgent)
	{
		auto& host = *Implementation;
		if (host.settings_unreadable()) {
			return;
		}
		const auto* const current  = host.preferred_entry();
		const auto        previous = current != nullptr ? current->Id : 0U;
		// Another entry of the same kind (a custom agent) is not this popular
		// agent: picking the popular one still switches to it.
		const auto popular = current == nullptr || current->Preset == aAgent
			|| (aAgent == core::setup_agent::plain_text_harness && current->Protocol == core::agent_protocol::external_terminal && current->Program == host.Projection.Preferences.HarnessProgram);
		if (host.Picked == aAgent && host.Projection.Preferences.Chosen == aAgent && popular) {
			return;
		}
		const auto kindChanged             = host.Projection.State.Chosen != aAgent;
		host.Picked                        = aAgent;
		host.Projection.Preferences.Chosen = aAgent;
		// [[BPR-1753]]. Picking a popular agent adds it to the list once
		// and chooses that entry; a harness is the entry with its program.
		auto&       preferences = host.Projection.Preferences;
		const auto* entry       = aAgent == core::setup_agent::plain_text_harness
			? [&preferences]() -> const core::agent_entry* {
			const auto found = std::ranges::find_if(preferences.Agents, [&preferences](const core::agent_entry& aEntry) {
				return aEntry.Protocol == core::agent_protocol::external_terminal && aEntry.Program == preferences.HarnessProgram;
			});
			return found == preferences.Agents.end() ? nullptr : &*found;
		}()
			: core::find_preset_entry(preferences.Agents, aAgent);
		if (entry == nullptr && (aAgent != core::setup_agent::plain_text_harness || !preferences.HarnessProgram.empty())) {
			auto preset     = core::preset_agent_entry(aAgent, preferences.CodexProtocol, aAgent == core::setup_agent::plain_text_harness ? preferences.HarnessProgram : std::string{ });
			preset.Identity = mint_agent_identity();
			if (auto added = core::add_agent_entry(preferences.Agents, std::move(preset))) {
				preferences.Agents = std::move(*added);
				entry              = &preferences.Agents.back();
				static_cast<void>(host.start_catalog(entry->Id, true));
			}
		}
		preferences.PreferredAgent = entry != nullptr ? entry->Id : 0U;
		// A different entry's program is what setup checks now: the checks
		// start over and, once setup has looked, the agents are looked for
		// again with it.
		const auto switched = previous != 0U && previous != preferences.PreferredAgent;
		if (kindChanged || switched) {
			host.reset_checks();
		}
		host.save();
		host.publish();
		if (switched && (host.Projection.Detected || host.Projection.Detecting)) {
			host.detect();
		}
	}

	void agent_setup_host::choose_entry(const std::uint32_t aId)
	{
		auto& host = *Implementation;
		if (host.settings_unreadable()) {
			return;
		}
		const auto&       agents  = host.Projection.Preferences.Agents;
		const auto        found   = std::ranges::find(agents, aId, &core::agent_entry::Id);
		const auto* const current = host.preferred_entry();
		if (found == agents.end()
			|| (current != nullptr && current->Id == aId && host.Projection.Preferences.PreferredAgent == aId && host.Projection.State.Chosen == core::setup_agent_of(found->Protocol))) {
			return;
		}
		host.prefer_entry(aId);
		host.save();
		host.publish();
		host.detect();
	}

	void agent_setup_host::add_agent(core::agent_entry aEntry, const bool aPrefer, agent_entry_answer aAnswered)
	{
		auto& host = *Implementation;
		if (host.settings_unreadable()) {
			if (aAnswered) {
				aAnswered(core::agent_entry_refusal::settings_unreadable);
			}
			return;
		}
		// RFC-BPR-0134 ([[BPR-2483]], AC04). A command line a check refuses
		// for any kind of run is not kept.
		if (inspect_entry_launches(aEntry)) {
			if (aAnswered) {
				aAnswered(core::agent_entry_refusal::launch_breaks_checks);
			}
			return;
		}
		// Added after the saved list, not into the defaults the read replaces.
		if (host.Loading) {
			host.AfterLoad.emplace_back([this, entry = std::move(aEntry), aPrefer, answer = std::move(aAnswered)]() mutable { add_agent(std::move(entry), aPrefer, std::move(answer)); });
			return;
		}
		aEntry.Identity = mint_agent_identity();
		auto added      = core::add_agent_entry(host.Projection.Preferences.Agents, std::move(aEntry));
		if (!added) {
			if (aAnswered) {
				aAnswered(added.error());
			}
			return;
		}
		host.Projection.Preferences.Agents = std::move(*added);
		const auto id                      = host.Projection.Preferences.Agents.back().Id;
		if (aPrefer) {
			host.prefer_entry(id);
		}
		static_cast<void>(host.start_catalog(id, true));
		host.save();
		host.publish();
		if (aPrefer) {
			host.detect();
		}
		if (aAnswered) {
			aAnswered(std::nullopt);
		}
	}

	void agent_setup_host::update_agent(core::agent_entry aEntry, agent_entry_answer aAnswered)
	{
		auto& host = *Implementation;
		if (host.settings_unreadable()) {
			if (aAnswered) {
				aAnswered(core::agent_entry_refusal::settings_unreadable);
			}
			return;
		}
		if (inspect_entry_launches(aEntry)) {
			if (aAnswered) {
				aAnswered(core::agent_entry_refusal::launch_breaks_checks);
			}
			return;
		}
		const auto* const current   = host.preferred_entry();
		const auto        preferred = current != nullptr && current->Id == aEntry.Id;
		const auto        original  = std::ranges::find(host.Projection.Preferences.Agents, aEntry.Id, &core::agent_entry::Id);
		if (original != host.Projection.Preferences.Agents.end()) {
			aEntry.Identity = original->Protocol == aEntry.Protocol && original->Program == aEntry.Program && original->Arguments == aEntry.Arguments
					&& original->StrictRunChecks == aEntry.StrictRunChecks
				? original->Identity
				: mint_agent_identity();
		}
		const auto id             = aEntry.Id;
		const auto changedProgram = original != host.Projection.Preferences.Agents.end() && !same_catalog_program(*original, aEntry);
		auto       updated        = core::update_agent_entry(host.Projection.Preferences.Agents, std::move(aEntry));
		if (!updated) {
			if (aAnswered) {
				aAnswered(updated.error());
			}
			return;
		}
		host.Projection.Preferences.Agents = std::move(*updated);
		if (changedProgram) {
			if (host.Projection.VerifiedWorkingDirectoryEntry == id) {
				host.Projection.VerifiedWorkingDirectoryEntry.reset();
			}
			host.forget_catalog(id);
			static_cast<void>(host.start_catalog(id, true));
		}
		if (preferred) {
			host.CheckStop.request_stop();
			if (host.Projection.Checking && host.Dependencies.Process != nullptr) {
				host.Dependencies.Process->cancel();
			}
			host.reset_checks();
		}
		host.save();
		host.publish();
		if (preferred) {
			host.detect();
		}
		if (aAnswered) {
			aAnswered(std::nullopt);
		}
	}

	namespace {
		struct launch_test_root
		{
			const std::filesystem::path& Path;

			~launch_test_root()
			{
				auto ignored = std::error_code{ };
				std::filesystem::remove_all(Path, ignored);
			}
		};

		/// RFC-BPR-0134 ([[BPR-2484]]). One test launch of \p aEntry as
		/// \p aPath, in temporary folders of its own removed afterwards, on
		/// the lane that runs checks.
		[[nodiscard]] auto run_launch_test(agent_process_port& aProcess, const agent_wrapper_inspector& aInspect, const environment_reader& aParent, const core::agent_entry& aEntry,
										   const std::string& aPath, const launch_test_antigravity& aAntigravity, const std::stop_token& aStop) -> launch_test_outcome
		{
			auto       random  = std::random_device{ };
			auto       digits  = std::uniform_int_distribution<int>{ 10000, 99999 };
			const auto marker  = "MARIGOLD-" + std::to_string(digits(random));
			const auto nonce   = "LANTERN-" + std::to_string(digits(random));
			auto       outcome = launch_test_outcome{ };
			const auto now     = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
			outcome.Record     = core::launch_test_record{ .Profile = core::entry_launch_profile(aEntry).value_or(core::launch_profile{ }), .TestedAt = now };
			const auto fail    = [&outcome](std::string aWhy) {
				outcome.Observation = { .Stopped = core::launch_test_observation::stop::did_not_start };
				outcome.Row         = core::decide_launch_test(outcome.Observation, outcome.Record.Profile);
				outcome.Refusal     = std::move(aWhy);
				return outcome;
			};
			if (!aEntry.Program.empty()) {
				auto refusal = std::optional{ core::agent_wrapper_refusal::missing };
				try {
					if (aInspect) {
						refusal = aInspect(aPath);
					}
				} catch (...) { }
				if (refusal) {
					return fail(aEntry.Name + " program " + aPath + ": " + std::string{ core::describe(*refusal) });
				}
			}
			// Own a fresh temporary root before creating or removing anything.
			auto       error = std::error_code{ };
			const auto temp  = std::filesystem::temp_directory_path(error);
			const auto root  = temp / ("bpr-agent-test-" + nonce + "-" + marker);
			if (error || !temp.is_absolute() || !std::filesystem::create_directory(root, error)) {
				return fail("Its temporary folders could not be made.");
			}
			const auto owned   = launch_test_root{ root };
			const auto windows = aAntigravity.Platform == core::agent_host_platform::windows_x86_64 || aAntigravity.Platform == core::agent_host_platform::windows_arm64;
#if !defined(_WIN32)
			std::filesystem::permissions(root, std::filesystem::perms::owner_all, std::filesystem::perm_options::replace, error);
			if (error) {
				return fail("Its temporary folders could not be made private.");
			}
#endif
			if (!std::filesystem::create_directory(root / "workspace", error)) {
				return fail("Its temporary folders could not be made.");
			}
			if (!windows && !std::filesystem::create_directory(root / "scratch", error)) {
				return fail("Its temporary folders could not be made.");
			}
			auto canonical = std::filesystem::canonical(root, error);
			if (error && !windows) {
				return fail("Its temporary folders could not be resolved.");
			}
			// The handle-based path check below also works when a Windows
			// AppContainer cannot canonicalize its temporary path's ancestors.
			const auto workspace = ((error ? root : canonical) / "workspace").string();
			auto       spellings = agent_checkout_spellings(workspace);
			if (!spellings) {
				return fail("Its temporary workspace could not be resolved.");
			}
			const auto folders = launch_test_folders{ .Workspace           = workspace,
													  .Scratch             = windows ? std::string{ } : (canonical / "scratch").string(),
													  .AntigravitySettings = aAntigravity.SettingsFolder.string() };
			auto       launch  = build_launch_test(aEntry, aPath, folders, marker, nonce, aParent, aAntigravity.Records, aAntigravity.Platform);
			// [[BPR-2495]]. An Antigravity launch starts in the settings
			// BetterPullReview wrote for this start, as a review's does.
			const auto settings = launch && launch->Request.Rendered && launch->Request.Rendered->Intent.SettingsFolder;
			if (launch && settings && !prepare_antigravity_settings_folder(aAntigravity.SettingsFolder)) {
				return fail("BetterPullReview's settings folder for Antigravity could not be written.");
			}
			if (!launch) {
				return fail(launch.error() == agent_launch_failure::unsafe_arguments                   ? std::string{ agent_launch_unsafe_message }
								: launch.error() == agent_launch_failure::unsupported_runtime_settings ? std::string{ antigravity_unqualified_test }
																									   : std::string{ "Its test launch could not be made from this agent's settings." });
			}
			launch->Request.ExpectedWorkingDirectories = std::move(*spellings);
			const auto result                          = aProcess.run(launch->Request, codex_probe_timeout_milliseconds, { }, aStop);
			outcome.Requests                           = result.Outcome == agent_run_outcome::failed_to_start ? 0U : 1U;
			outcome.Observation                        = observe_launch_test(result, *launch);
			outcome.Row                                = core::decide_launch_test(outcome.Observation, outcome.Record.Profile);
			auto version                               = claude_init_version(result);
			// [[BPR-2495]]. Antigravity reports its version in `initialize`.
			for (const auto& reported : result.Metadata.ProtocolReported) {
				if (version.empty() && reported.Basis.starts_with("antigravity_acp") && reported.ToolVersion) {
					version = *reported.ToolVersion;
				}
			}
			outcome.Record.Version = version.substr(0U, core::maximum_launch_test_version_bytes);
			outcome.Record.Passed  = outcome.Row.passed();
			if (result.Outcome == agent_run_outcome::cancelled) {
				outcome.Refusal = "Stopped.";
			} else if (outcome.Row.FirstFailure == core::launch_test_check::starts) {
				outcome.Refusal = result.RefusalReason.empty() ? std::string{ name(result.Outcome) } : result.RefusalReason;
			}
			return outcome;
		}
	} // namespace

	auto agent_setup_host::test_program(const core::agent_entry& aEntry, launch_test_answer& aAnswered) -> std::optional<std::string>
	{
		auto& host   = *Implementation;
		auto  refuse = [&aAnswered](std::string aWhy) {
			if (aAnswered) {
				aAnswered(launch_test_outcome{ .Row     = core::decide_launch_test({ .Stopped = core::launch_test_observation::stop::did_not_start }, core::standard_launch_profile(core::launch_standard::claude_code)),
											   .Refusal = std::move(aWhy) });
			}
			return std::nullopt;
		};
		if (host.Testing || host.Projection.Checking) {
			return refuse("Another check or test is running. Try again when it ends.");
		}
		if (host.Dependencies.Process == nullptr || host.Dependencies.Checks == nullptr) {
			return refuse("Agents can't be started here.");
		}
		// The entry's own Program, or the program found for its kind, as
		// its runs and its check take it.
		auto program = aEntry.Program;
		if (program.empty() && aEntry.Preset) {
			const auto& rows = host.Projection.State.Rows;
			if (const auto row = std::ranges::find(rows, *aEntry.Preset, &core::agent_setup_row::Agent); row != rows.end() && row->Verdict.Permitted) {
				program = row->Path;
			}
		}
		if (program.empty()) {
			return refuse("This agent's program wasn't found on this computer.");
		}
		return program;
	}

	void agent_setup_host::test_entry(core::agent_entry aEntry, launch_test_answer aAnswered)
	{
		auto& host    = *Implementation;
		auto  program = test_program(aEntry, aAnswered);
		if (!program) {
			return;
		}
		host.Testing  = true;
		host.TestStop = std::stop_source{ };
		host.off_lane(
			host.Dependencies.Checks,
			[process = host.Dependencies.Process, inspect = host.Dependencies.Inspect, parent = host.Dependencies.Parent, entry = std::move(aEntry), path = std::move(*program),
			 antigravity = host.test_antigravity(), stop = host.TestStop.get_token()]() { return run_launch_test(*process, inspect, parent, entry, path, antigravity, stop); },
			[self = Implementation, answered = std::move(aAnswered)](launch_test_outcome aOutcome) {
				self->Testing = false;
				if (answered) {
					answered(std::move(aOutcome));
				}
			});
	}

	void agent_setup_host::find_command_line(core::agent_entry aEntry, core::launch_test_observation aFirst, launch_find_answer aAnswered)
	{
		auto& host       = *Implementation;
		auto  unanswered = launch_test_answer{ };
		auto  program    = test_program(aEntry, unanswered);
		if (!program) {
			if (aAnswered) {
				aAnswered({ });
			}
			return;
		}
		host.Testing  = true;
		host.TestStop = std::stop_source{ };
		host.off_lane(
			host.Dependencies.Checks,
			[process = host.Dependencies.Process, inspect = host.Dependencies.Inspect, parent = host.Dependencies.Parent, entry = std::move(aEntry), path = std::move(*program), first = aFirst,
			 antigravity = host.test_antigravity(), stop = host.TestStop.get_token()]() {
				return find_working_launch(entry, first, [&](const core::agent_entry& aTried) -> std::optional<core::launch_test_observation> {
					if (stop.stop_requested()) {
						return std::nullopt;
					}
					const auto outcome = run_launch_test(*process, inspect, parent, aTried, path, antigravity, stop);
					if (outcome.Requests == 0U || stop.stop_requested()) {
						return std::nullopt;
					}
					return outcome.Observation;
				});
			},
			[self = Implementation, answered = std::move(aAnswered)](std::vector<launch_find_row> aRows) {
				self->Testing = false;
				if (answered) {
					answered(std::move(aRows));
				}
			});
	}

	void agent_setup_host::stop_test()
	{
		auto& host = *Implementation;
		if (!host.Testing) {
			return;
		}
		host.TestStop.request_stop();
		if (host.Dependencies.Process != nullptr) {
			host.Dependencies.Process->cancel();
		}
	}

	void agent_setup_host::remove_agent(const std::uint32_t aId)
	{
		if (Implementation->settings_unreadable()) {
			return;
		}
		auto& host    = *Implementation;
		auto  removed = core::remove_agent_entry(host.Projection.Preferences.Agents, aId);
		if (!removed) {
			return;
		}
		const auto* const current          = host.preferred_entry();
		const auto        preferred        = current != nullptr && current->Id == aId;
		host.Projection.Preferences.Agents = std::move(*removed);
		if (host.Projection.VerifiedWorkingDirectoryEntry == aId) {
			host.Projection.VerifiedWorkingDirectoryEntry.reset();
		}
		host.forget_catalog(aId);
		if (host.Projection.Preferences.PreferredAgent == aId) {
			host.Projection.Preferences.PreferredAgent = 0U;
		}
		std::erase_if(host.Projection.Preferences.EntryChecks, [aId](const agent_entry_check_record& aRecord) { return aRecord.Id == aId; });
		// The agent setup chose is gone: its program is no longer what the
		// check runs, so the check starts over and the agents are looked for
		// again, as after an edit.
		if (preferred) {
			host.CheckStop.request_stop();
			if (host.Projection.Checking && host.Dependencies.Process != nullptr) {
				host.Dependencies.Process->cancel();
			}
			host.reset_checks();
		}
		host.save();
		host.publish();
		if (preferred) {
			host.detect();
		}
	}

	void agent_setup_host::move_agent(const std::uint32_t aId, const int aDelta)
	{
		if (Implementation->settings_unreadable()) {
			return;
		}
		auto& host  = *Implementation;
		auto  moved = core::move_agent_entry(host.Projection.Preferences.Agents, aId, aDelta);
		if (!moved || *moved == host.Projection.Preferences.Agents) {
			return;
		}
		host.Projection.Preferences.Agents = std::move(*moved);
		host.save();
		host.publish();
	}

	auto agent_setup_host::set_run_limit(const std::uint32_t aMinutes) -> bool
	{
		auto& host = *Implementation;
		if (host.settings_unreadable()) {
			return false;
		}
		if (aMinutes > maximum_run_limit_minutes) {
			return false;
		}
		if (host.Projection.Preferences.RunLimitMinutes != aMinutes) {
			host.Projection.Preferences.RunLimitMinutes = aMinutes;
			host.save();
			host.publish();
		}
		return true;
	}

	auto agent_setup_host::set_scratch_policy(const std::uint32_t aLimitMiB, const std::uint32_t aKeepDays) -> bool
	{
		auto& host = *Implementation;
		if (host.settings_unreadable()) {
			return false;
		}
		if (aLimitMiB < core::minimum_agent_scratch_limit_mib || aLimitMiB > core::maximum_agent_scratch_limit_mib || aKeepDays > core::maximum_agent_scratch_keep_days) {
			return false;
		}
		auto& preferences = host.Projection.Preferences;
		if (preferences.ScratchLimitMiB != aLimitMiB || preferences.ScratchKeepDays != aKeepDays) {
			preferences.ScratchLimitMiB = aLimitMiB;
			preferences.ScratchKeepDays = aKeepDays;
			host.save();
			host.publish();
		}
		return true;
	}

	auto agent_setup_host::set_workspace_policy(const std::uint32_t aKeepDays, const std::uint32_t aCapGb) -> bool
	{
		auto& host = *Implementation;
		if (host.settings_unreadable()) {
			return false;
		}
		if (aKeepDays > core::maximum_agent_workspace_keep_days || aCapGb < core::minimum_agent_workspace_cap_gb || aCapGb > core::maximum_agent_workspace_cap_gb) {
			return false;
		}
		auto& preferences = host.Projection.Preferences;
		if (preferences.WorkspaceKeepDays != aKeepDays || preferences.WorkspaceCapGb != aCapGb) {
			preferences.WorkspaceKeepDays = aKeepDays;
			preferences.WorkspaceCapGb    = aCapGb;
			host.save();
			host.publish();
		}
		return true;
	}

	auto agent_setup_host::set_pull_request_cleanup(const core::agent_cleanup_policy aPolicy) -> bool
	{
		auto& host = *Implementation;
		if (host.settings_unreadable()) {
			return false;
		}
		auto& policy = host.Projection.Preferences.PullRequestCleanup;
		if (policy != aPolicy) {
			policy = aPolicy;
			host.save();
			host.publish();
		}
		return true;
	}

	void agent_setup_host::set_suggestions_hidden(const bool aHidden)
	{
		auto& host = *Implementation;
		if (host.settings_unreadable()) {
			return;
		}
		if (host.Projection.Preferences.SuggestionsHidden != aHidden) {
			host.Projection.Preferences.SuggestionsHidden = aHidden;
			host.save();
			host.publish();
		}
	}

	void agent_setup_host::set_follow_up_steer(const bool aSteer)
	{
		auto& host = *Implementation;
		if (host.settings_unreadable()) {
			return;
		}
		if (host.Projection.Preferences.FollowUpSteer != aSteer) {
			host.Projection.Preferences.FollowUpSteer = aSteer;
			host.save();
			host.publish();
		}
	}

	void agent_setup_host::load_catalog(const std::uint32_t aEntry)
	{
		auto& host = *Implementation;
		if (host.start_catalog(aEntry, false)) {
			host.publish();
		}
	}

	void agent_setup_host::reset()
	{
		auto& host = *Implementation;
		if (host.settings_unreadable()) {
			return;
		}
		if (host.Projection.Checking) {
			stop();
		}
		// The list stays moved: the old settings are not read into it again.
		auto fresh        = agent_setup_preferences{ };
		fresh.AgentsMoved = true;
		for (const auto& entry : host.Projection.Preferences.Agents) {
			host.forget_catalog(entry.Id);
		}
		host.Projection.Preferences = std::move(fresh);
		++host.DetectGeneration;
		host.Found.clear();
		host.Located.clear();
		host.Projection.Detecting = false;
		host.Projection.Detected  = false;
		host.Projection.WorkspaceDetail.clear();
		host.Picked.reset();
		host.reset_checks();
		host.apply_programs();
		host.save();
		host.publish();
	}

	void agent_setup_host::prefer_agent(const std::uint32_t aId)
	{
		auto& host = *Implementation;
		if (host.settings_unreadable()) {
			return;
		}
		if (host.Projection.Preferences.PreferredAgent == aId || std::ranges::find(host.Projection.Preferences.Agents, aId, &core::agent_entry::Id) == host.Projection.Preferences.Agents.end()) {
			return;
		}
		host.Projection.Preferences.PreferredAgent = aId;
		host.save();
		host.publish();
	}

	void agent_setup_host::check()
	{
		auto& host = *Implementation;
		if (host.Projection.Checking) {
			return;
		}
		if (host.settings_unreadable()) {
			host.refuse_check();
			return;
		}
		// [[BPR-1859]]. Settings may ask before the Agent tab looked for the
		// agents: look first, then check what was found.
		if (!host.Projection.Detected) {
			++host.CheckGeneration;
			host.PendingCheck                = true;
			host.Projection.Checking         = true;
			host.Projection.State.AgentCheck = { .State = core::setup_check_state::running };
			host.Projection.CheckDetail.clear();
			if (host.Projection.Detecting) {
				host.publish();
			} else {
				host.detect();
			}
			return;
		}
		host.start_check();
	}

	void agent_setup_host::check_all()
	{
		auto& host = *Implementation;
		if (host.Projection.Checking || host.Projection.Preferences.Agents.empty()) {
			return;
		}
		auto ids = std::vector<std::uint32_t>{ };
		for (const auto& entry : host.Projection.Preferences.Agents) {
			ids.push_back(entry.Id);
		}
		host.CheckQueue.assign(ids.begin() + 1, ids.end());
		host.CheckingOverride         = true;
		host.Projection.CheckingEntry = ids.front();
		if (!host.Projection.Detected) {
			// Looked for first, as Check agent does, then checked in turn.
			++host.CheckGeneration;
			host.PendingCheck                = true;
			host.Projection.Checking         = true;
			host.Projection.State.AgentCheck = { .State = core::setup_check_state::running };
			host.Projection.CheckDetail.clear();
			if (host.Projection.Detecting) {
				host.publish();
			} else {
				host.detect();
			}
			return;
		}
		host.start_check();
	}

	void agent_setup_host::check_entry(const std::uint32_t aId)
	{
		auto& host = *Implementation;
		if (host.Projection.Checking || std::ranges::find(host.Projection.Preferences.Agents, aId, &core::agent_entry::Id) == host.Projection.Preferences.Agents.end()) {
			return;
		}
		host.CheckQueue.clear();
		host.CheckingOverride         = true;
		host.Projection.CheckingEntry = aId;
		if (!host.Projection.Detected) {
			++host.CheckGeneration;
			host.PendingCheck                = true;
			host.Projection.Checking         = true;
			host.Projection.State.AgentCheck = { .State = core::setup_check_state::running };
			host.Projection.CheckDetail.clear();
			if (host.Projection.Detecting) {
				host.publish();
			} else {
				host.detect();
			}
			return;
		}
		host.start_check();
	}

	void agent_setup_host::implementation::start_check()
	{
		auto& host = *this;
		if (host.settings_unreadable()) {
			host.refuse_check();
			return;
		}
		// [[BPR-2348]]. An entry with its own Program is checked with that
		// Program and its arguments, as `agent_entry_process` runs its turns:
		// not the program detection found for its kind, which may be another
		// install or a shim on the app's PATH, and which may be none.
		const auto* const own = host.own_program_entry();
		const auto* const row = own != nullptr ? nullptr : host.chosen_row();
		if (own == nullptr && row == nullptr && host.CheckingOverride) {
			// [[BPR-2051]]. An entry whose agent was not found here, or is not
			// allowed: its check says so, and Check all goes on.
			const auto* const entry      = host.preferred_entry();
			const auto        agent      = entry == nullptr ? core::setup_agent::claude_code : entry->Preset ? *entry->Preset
																											 : core::setup_agent_of(entry->Protocol);
			const auto        generation = ++host.CheckGeneration;
			host.begin_check(core::operation_action::agent_status_check);
			host.settle_check(generation, agent, core::fail_check(core::agent_setup_failure::agent_not_found), { }, { }, agent_check_step::unknown);
			return;
		}
		if (own == nullptr && row == nullptr) {
			// [[BPR-1859]]. The saved agent is not found any more: the check
			// says so, with what to do. Any other missing choice is the
			// offer's to explain; nothing runs.
			const auto saved = host.Picked ? host.Picked : host.Projection.Preferences.Chosen;
			if (saved && std::ranges::find(host.Projection.State.Rows, *saved, &core::agent_setup_row::Agent) == host.Projection.State.Rows.end()) {
				const auto generation = ++host.CheckGeneration;
				host.begin_check(core::operation_action::agent_status_check);
				host.settle_check(generation, *saved, core::fail_check(core::agent_setup_failure::agent_not_found), { }, { }, agent_check_step::unknown);
				return;
			}
			host.publish();
			return;
		}
		const auto generation            = ++host.CheckGeneration;
		const auto agent                 = own != nullptr ? (own->Preset ? *own->Preset : core::setup_agent_of(own->Protocol)) : row->Agent;
		const auto path                  = own != nullptr ? own->Program : row->Path;
		host.CheckStop                   = std::stop_source{ };
		host.Projection.Checking         = true;
		host.Projection.State.AgentCheck = { .State = core::setup_check_state::running };
		if (!host.CheckingOverride) {
			const auto* const checked     = host.preferred_entry();
			host.Projection.CheckingEntry = checked != nullptr ? std::optional{ checked->Id } : std::nullopt;
		}
		host.Projection.CheckDetail.clear();
		host.Projection.InstructionsSwitch.reset();
		host.publish();
		// RFC-BPR-0131 ([[BPR-2426]]). Antigravity CLI, popular or custom: its
		// version command and a bounded ACP session, never a prompt. What the
		// session offers is the entry's catalog.
		if (agent == core::setup_agent::antigravity_cli) {
			const auto* const entry   = host.preferred_entry();
			const auto        profile = std::ranges::find(host.Dependencies.Profiles, core::antigravity_acp_profile_id, &core::agent_profile::Id);
			auto              fixed   = entry != nullptr && core::setup_agent_of(entry->Protocol) == agent ? entry->Arguments : std::vector<std::string>{ };
			const auto        checked = entry != nullptr ? std::optional{ entry->Id } : std::nullopt;
			host.begin_check(core::operation_action::agent_status_check);
			if (profile == host.Dependencies.Profiles.end() || host.Dependencies.Process == nullptr) {
				host.settle_check(generation, agent, core::fail_check(core::agent_setup_failure::failed_to_start), std::string{ "status_launch_unavailable" }, { }, agent_check_step::acp_session);
				return;
			}
			host.off_lane(
				host.Dependencies.Checks,
				[process = host.Dependencies.Process, inspect = host.Dependencies.Inspect, admit = host.Dependencies.AdmitAntigravityProgram, parent = host.Dependencies.Parent, settings = *profile,
				 path, leading = std::move(fixed), record = core::antigravity_check_qualification(host.Dependencies.AntigravityQualifications, host.Dependencies.Platform),
				 folder = host.Dependencies.AntigravitySettingsFolder, platform = host.Dependencies.Platform, stop = host.CheckStop.get_token()] {
					if (const auto refusal = inspect ? inspect(path) : std::optional{ core::agent_wrapper_refusal::missing }) {
						return antigravity_answer{ .Answer = { .Check = core::fail_check(core::agent_setup_failure::program_refused), .Detail = path + ": " + std::string{ core::describe(*refusal) } } };
					}
					auto program = path;
					if (admit) {
						auto admitted = admit(path);
						if (!admitted) {
							return antigravity_answer{ .Answer = { .Check = core::fail_check(core::agent_setup_failure::failed_to_start), .Detail = "A tests-on build runs only the fixture agent; this program was not started." } };
						}
						program = std::move(*admitted);
					}
					return check_antigravity(*process, settings, program, leading, parent, true, record, folder, platform, stop);
				},
				[self = shared_from_this(), generation, agent, checked](antigravity_answer aAnswer) {
					if (generation == self->CheckGeneration && checked && (!aAnswer.Catalog.Models.empty() || !aAnswer.Catalog.Efforts.empty())) {
						self->Projection.Catalogs[*checked] = std::move(aAnswer.Catalog);
						self->Projection.CatalogFailures.erase(*checked);
					}
					self->settle_check(generation, agent, std::move(aAnswer.Answer.Check), std::move(aAnswer.Answer.Detail), aAnswer.Answer.Run, agent_check_step::acp_session);
				});
			return;
		}
		// Owner decision 2026-10-23. A custom agent's check is that its
		// program can be launched and, when it names one, that its own check
		// exits 0; a popular agent keeps its sign-in status check.
		if (const auto* const entry = host.preferred_entry(); entry != nullptr && !entry->Preset && (entry == own || core::setup_agent_of(entry->Protocol) == agent)) {
			const auto profile  = std::ranges::find(host.Dependencies.Profiles, entry->Protocol, &core::agent_profile::Protocol);
			auto       ownCheck = std::optional<agent_launch_request>{ };
			if (!entry->CheckArguments.empty() && profile != host.Dependencies.Profiles.end()) {
				ownCheck              = agent_launch_request{ };
				ownCheck->Protocol    = core::agent_protocol::external_terminal;
				ownCheck->Session     = core::agent_session_id{ 1U };
				ownCheck->Executable  = path;
				ownCheck->Arguments   = entry->CheckArguments;
				ownCheck->WritingOnly = true;
				ownCheck->Path        = core::agent_run_path::agent_check;
				ownCheck->Environment = materialize_agent_environment(*profile, host.Dependencies.Parent);
			}
			// [[BPR-2305]]. A custom Codex JSONL agent is also asked one short
			// question with a rule, given the way its Instructions setting
			// says, to show the rule reaches the model through its program.
			// [[BPR-2320]]. A custom Claude agent is asked one short turn, to
			// show its program answers in stream JSON.
			auto       instructionsProbe = std::optional<codex_probe>{ };
			const auto probed            = entry->Protocol == core::agent_protocol::codex_jsonl_exec || entry->Protocol == core::agent_protocol::claude_stream_json;
			if (probed && profile != host.Dependencies.Profiles.end()) {
				instructionsProbe = codex_probe{ .Profile  = *profile,
												 .Program  = path,
												 .Leading  = entry->Arguments,
												 .Delivery = entry->Instructions,
												 .Parent   = host.Dependencies.Parent,
												 .Checks   = entry->StrictRunChecks ? agent_run_checks::strict : agent_run_checks::relaxed,
												 .Launch   = core::entry_launch_profile(*entry) };
			}
			struct custom
			{
				core::setup_check Check;
				std::string       Detail;
				check_run         Run;
				agent_check_step  Step = agent_check_step::program;
			};
			host.begin_check(core::operation_action::agent_custom_check);
			host.off_lane(
				host.Dependencies.Checks,
				[inspect = host.Dependencies.Inspect, process = host.Dependencies.Process, path, probeRan = ran_words(path, entry->Arguments, true), check = std::move(ownCheck), probe = std::move(instructionsProbe), stop = host.CheckStop.get_token()]() mutable {
					const auto refusal = inspect ? inspect(path) : std::optional{ core::agent_wrapper_refusal::missing };
					if (refusal) {
						// [[BPR-2348]]. Refused by name: the path, then why.
						return custom{ .Check = core::fail_check(core::agent_setup_failure::program_refused), .Detail = path + ": " + std::string{ core::describe(*refusal) } };
					}
					if (process == nullptr || (!check && !probe)) {
						return custom{ .Check = core::setup_check{ .State = core::setup_check_state::passed } };
					}
					auto said = std::string{ };
					auto runs = std::uint32_t{ 0U };
					auto last = check_run{ };
					if (check) {
						const auto ran = process->run(*check, agent_status_timeout_milliseconds, { }, stop);
						runs           = 1U;
						last           = run_of(ran, runs);
						// [[BPR-2178]]. A check command a launcher ran as a Claude
						// `-p` run (`--version` through one that always adds `-p`)
						// leaves the answer to the stream JSON turn, whose init
						// frame names the version.
						const auto printRun = probe && probe->Profile.Protocol == core::agent_protocol::claude_stream_json && refused_as_print_run(ran);
						if (ran.Outcome != agent_run_outcome::success && !printRun) {
							return custom{ .Check = core::fail_check(unanswered(ran.Outcome).value_or(core::agent_setup_failure::status_unreadable)), .Detail = ran_with(ran_words(check->Executable, check->Arguments, false), detail_of(ran)), .Run = last, .Step = agent_check_step::check_command };
						}
						said = printRun ? std::string{ } : first_line_of(ran);
					}
					if (!probe || stop.stop_requested()) {
						return custom{ .Check = core::setup_check{ .State = core::setup_check_state::passed }, .Run = last, .Step = check ? agent_check_step::check_command : agent_check_step::program };
					}
					const auto claude = probe->Profile.Protocol == core::agent_protocol::claude_stream_json;
					auto       answer = claude ? probe_claude_stream(*process, *probe, said, stop) : probe_codex_instructions(*process, *probe, said, stop);
					answer.Run.Runs += runs;
					return custom{ .Check = std::move(answer.Check), .Detail = ran_with(probeRan, std::move(answer.Detail)), .Run = answer.Run, .Step = claude ? agent_check_step::protocol_probe : agent_check_step::instructions_probe };
				},
				[self = shared_from_this(), generation, agent, id = entry->Id](custom aAnswer) {
					if (generation == self->CheckGeneration) {
						self->Projection.InstructionsSwitch = aAnswer.Check.Failure == core::agent_setup_failure::instructions_dropped ? std::optional{ id } : std::nullopt;
					}
					self->settle_check(generation, agent, std::move(aAnswer.Check), std::move(aAnswer.Detail), aAnswer.Run, aAnswer.Step);
				});
			return;
		}
		if (agent == core::setup_agent::plain_text_harness) {
			// No status command: the check is that its program can run now.
			host.begin_check(core::operation_action::agent_program_check);
			host.off_lane(
				host.Dependencies.Effects, [inspect = host.Dependencies.Inspect, path] { return inspect ? inspect(path) : std::optional{ core::agent_wrapper_refusal::missing }; },
				[self = shared_from_this(), generation, agent](std::optional<core::agent_wrapper_refusal> aRefusal) {
					self->settle_check(generation, agent, aRefusal ? core::fail_check(core::agent_setup_failure::program_refused) : core::setup_check{ .State = core::setup_check_state::passed },
									   aRefusal ? std::string{ core::describe(*aRefusal) } : std::string{ }, { }, agent_check_step::program);
				});
			return;
		}
		const auto profile = std::ranges::find(host.Dependencies.Profiles, core::setup_profile(agent, host.Projection.Preferences.CodexProtocol), &core::agent_profile::Id);
		auto       built   = profile == host.Dependencies.Profiles.end() ? std::nullopt : build_agent_status_launches(agent, *profile, path, host.Dependencies.Parent);
		auto       leading = std::vector<std::string>{ };
		// [[BPR-1753]]. The chosen entry's fixed arguments come first,
		// as they do at every launch.
		if (const auto* const entry = host.preferred_entry(); built && entry != nullptr && core::setup_agent_of(entry->Protocol) == agent && !entry->Arguments.empty()) {
			leading = entry->Arguments;
			built->Status.Arguments.insert(built->Status.Arguments.begin(), entry->Arguments.begin(), entry->Arguments.end());
			built->Version.Arguments.insert(built->Version.Arguments.begin(), entry->Arguments.begin(), entry->Arguments.end());
		}
		// [[BPR-2178]]. Through a launcher that always runs Claude with `-p`,
		// `--version` (and `auth status`) fail for want of a prompt: one
		// short stream JSON turn stands in, its init frame naming the
		// version and its answer, or its failed sign-in, the status.
		auto printProbe = std::optional<agent_launch_request>{ };
		if (built && agent == core::setup_agent::claude_code && profile->Protocol == core::agent_protocol::claude_stream_json) {
			const auto* const entry  = host.preferred_entry();
			const auto        launch = entry != nullptr && entry->Protocol == core::agent_protocol::claude_stream_json ? core::entry_launch_profile(*entry) : std::nullopt;
			printProbe               = build_claude_stream_probe(*profile, path, leading, host.Dependencies.Parent, agent_run_checks::strict, launch);
		}
		host.begin_check(core::operation_action::agent_status_check);
		if (!built || host.Dependencies.Process == nullptr) {
			host.settle_check(generation, agent, core::fail_check(core::agent_setup_failure::failed_to_start), std::string{ "status_launch_unavailable" });
			return;
		}
		struct answer
		{
			core::setup_check Check;
			std::string       Detail;
			check_run         Run;
		};
		host.off_lane(
			host.Dependencies.Checks,
			[process = host.Dependencies.Process, launches = std::move(*built), agent, probe = std::move(printProbe), stop = host.CheckStop.get_token()]() mutable {
				const auto status = process->run(launches.Status, agent_status_timeout_milliseconds, { }, stop);
				if (const auto failure = unanswered(status.Outcome)) {
					return answer{ .Check = core::fail_check(*failure), .Detail = detail_of(status), .Run = run_of(status, 1U) };
				}
				// The version is asked only of a signed-in agent.
				auto decoded = decode_agent_status(agent, status, agent_run_result{ });
				auto run     = run_of(status, 1U);
				if (probe && decoded.Status == core::agent_status::unreadable && refused_as_print_run(status) && !stop.stop_requested()) {
					const auto turn = process->run(*probe, codex_probe_timeout_milliseconds, { }, stop);
					run             = run_of(turn, 2U);
					if (claude_stream_answered(turn)) {
						return answer{ .Check = core::apply_status_check({ .Status = core::agent_status::signed_in, .Version = claude_init_version(turn) }), .Detail = detail_of(status), .Run = run };
					}
					if (auto directory = working_directory_refusal_detail(turn)) {
						return answer{ .Check = core::fail_check(core::agent_setup_failure::working_directory_mismatch), .Detail = std::move(*directory), .Run = run };
					}
					const auto signedOut = turn.ProtocolFailure == agent_protocol_failure::not_signed_in;
					return answer{ .Check = core::fail_check(signedOut ? core::agent_setup_failure::not_signed_in : core::agent_setup_failure::status_unreadable), .Detail = detail_of(turn), .Run = run };
				}
				if (decoded.Status == core::agent_status::signed_in && !stop.stop_requested()) {
					const auto version = process->run(launches.Version, agent_status_timeout_milliseconds, { }, stop);
					decoded            = decode_agent_status(agent, status, version);
					run                = run_of(version, 2U);
					if (probe && decoded.Version.empty() && refused_as_print_run(version) && !stop.stop_requested()) {
						// Version unknown when this fails too; Check still passes,
						// unless the launcher ignored the working directory.
						const auto turn = process->run(*probe, codex_probe_timeout_milliseconds, { }, stop);
						run             = run_of(turn, 3U);
						if (auto directory = working_directory_refusal_detail(turn)) {
							return answer{ .Check = core::fail_check(core::agent_setup_failure::working_directory_mismatch), .Detail = std::move(*directory), .Run = run };
						}
						decoded.Version = claude_init_version(turn);
					}
				}
				return answer{ .Check = core::apply_status_check(decoded), .Detail = detail_of(status), .Run = run };
			},
			[self = shared_from_this(), generation, agent](answer aAnswer) { self->settle_check(generation, agent, std::move(aAnswer.Check), std::move(aAnswer.Detail), aAnswer.Run); });
	}

	void agent_setup_host::stop()
	{
		auto& host = *Implementation;
		if (!host.Projection.Checking) {
			return;
		}
		host.CheckStop.request_stop();
		if (host.Dependencies.Process != nullptr) {
			host.Dependencies.Process->cancel();
		}
		host.reset_checks();
		host.publish();
	}

	void agent_setup_host::set_program(const core::setup_agent aAgent, std::string aPath, std::function<void(std::optional<core::agent_wrapper_refusal>)> aAnswered)
	{
		auto& host = *Implementation;
		if (aAgent == core::setup_agent::claude_code || host.settings_unreadable()) {
			return;
		}
		const auto generation = ++host.ProgramGeneration;
		const auto apply      = [self = Implementation, aAgent](std::string aSaved) {
			auto& preferences                                                                            = self->Projection.Preferences;
			(aAgent == core::setup_agent::codex ? preferences.CodexProgram : preferences.HarnessProgram) = std::move(aSaved);
			self->apply_programs();
			self->save();
			self->publish();
		};
		if (aPath.empty()) {
			apply({ });
			if (aAnswered) {
				aAnswered(std::nullopt);
			}
			host.detect();
			return;
		}
		if (!core::storable_agent_wrapper(aPath)) {
			if (aAnswered) {
				aAnswered(core::inspect_agent_wrapper_text(aPath, core::agent_wrapper_platform::posix));
			}
			return;
		}
		// The inspection's own copy, made before either lambda is built.
		auto inspected = aPath;
		host.off_lane(
			host.Dependencies.Effects,
			[inspect = host.Dependencies.Inspect, path = std::move(inspected)] { return inspect ? inspect(path) : std::optional{ core::agent_wrapper_refusal::missing }; },
			[self = Implementation, generation, apply, path = std::move(aPath), answered = std::move(aAnswered)](std::optional<core::agent_wrapper_refusal> aRefusal) mutable {
				if (generation != self->ProgramGeneration) {
					return;
				}
				if (!aRefusal) {
					apply(std::move(path));
				}
				if (answered) {
					answered(aRefusal);
				}
				if (!aRefusal) {
					self->detect();
				}
			});
	}

	void agent_setup_host::set_codex_protocol(const core::codex_protocol_choice aChoice)
	{
		auto& host = *Implementation;
		if (host.settings_unreadable()) {
			return;
		}
		if (host.Projection.Preferences.CodexProtocol == aChoice) {
			return;
		}
		host.Projection.Preferences.CodexProtocol = aChoice;
		host.save();
		host.publish();
	}

	auto agent_setup_host::set_run_settings(const core::setup_agent aAgent, std::string aModel, std::string aEffort) -> bool
	{
		auto& host = *Implementation;
		if (host.settings_unreadable()) {
			return false;
		}
		auto next = host.Projection.Preferences;
		switch (aAgent) {
		case core::setup_agent::claude_code:
			next.ClaudeEffort = std::move(aEffort);
			break;
		case core::setup_agent::codex:
			next.CodexModel  = std::move(aModel);
			next.CodexEffort = std::move(aEffort);
			break;
		case core::setup_agent::plain_text_harness:
		// [[BPR-2422]]. Antigravity's model and effort live on its entry.
		case core::setup_agent::antigravity_cli:
			return false;
		}
		if (!valid(next)) {
			return false;
		}
		if (next == host.Projection.Preferences) {
			return true;
		}
		host.Projection.Preferences = std::move(next);
		host.save();
		host.publish();
		return true;
	}

	void agent_setup_host::set_repository_chosen(const bool aChosen)
	{
		auto& host = *Implementation;
		if (host.Projection.State.RepositoryChosen == aChosen) {
			return;
		}
		host.Projection.State.RepositoryChosen = aChosen;
		host.publish();
	}

	void agent_setup_host::set_workspace_check(core::setup_check aCheck, std::string aDetail)
	{
		auto& host = *Implementation;
		aDetail    = aCheck.State == core::setup_check_state::failed ? bounded(std::move(aDetail)) : std::string{ };
		if (host.Projection.State.WorkspaceCheck == aCheck && host.Projection.WorkspaceDetail == aDetail) {
			return;
		}
		host.Projection.State.WorkspaceCheck = std::move(aCheck);
		host.Projection.WorkspaceDetail      = std::move(aDetail);
		host.publish();
	}

	void agent_setup_host::settle_workspace_check(const std::string& aKey, core::setup_check aCheck, std::string aDetail)
	{
		auto&      host   = *Implementation;
		auto&      kept   = host.Projection.Preferences.WorkspaceChecks;
		const auto before = kept;
		if (!aKey.empty() && aKey.size() <= maximum_workspace_check_key_bytes && (aCheck.State == core::setup_check_state::passed || aCheck.State == core::setup_check_state::failed)) {
			std::erase(kept, aKey);
			if (aCheck.State == core::setup_check_state::passed) {
				kept.push_back(aKey);
				if (kept.size() > maximum_kept_workspace_checks) {
					kept.erase(kept.begin(), kept.end() - static_cast<std::ptrdiff_t>(maximum_kept_workspace_checks));
				}
			}
		}
		if (kept != before) {
			host.save();
		}
		set_workspace_check(std::move(aCheck), std::move(aDetail));
	}

	void agent_setup_host::restore_workspace_check(const std::string& aKey)
	{
		auto& host = *Implementation;
		if (host.Projection.State.WorkspaceCheck.State != core::setup_check_state::not_run || std::ranges::find(host.Projection.Preferences.WorkspaceChecks, aKey) == host.Projection.Preferences.WorkspaceChecks.end()) {
			return;
		}
		set_workspace_check({ .State = core::setup_check_state::passed });
	}

	void agent_setup_host::restart()
	{
		auto& host = *Implementation;
		host.reset_checks();
		host.Projection.State.WorkspaceCheck = { };
		host.Projection.WorkspaceDetail.clear();
		host.detect();
	}

	auto agent_setup_host::projection() const -> agent_setup_projection { return Implementation->Projection; }

	void agent_setup_host::shutdown() noexcept
	{
		auto& host   = *Implementation;
		host.Closing = true;
		host.AfterLoad.clear();
		host.CheckStop.request_stop();
		if (host.Dependencies.Process != nullptr) {
			host.Dependencies.Process->cancel();
		}
	}

	auto agent_setup_host::is_quiescent() const noexcept -> bool { return Implementation->Outstanding == 0U; }
} // namespace bpr::application
