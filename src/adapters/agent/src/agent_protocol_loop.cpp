#include "agent_protocol_loop.hpp"

#include "bpr/application/antigravity_settings_folder.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace bpr::adapters::agent::detail {
	namespace {
		constexpr auto protocol_buffer_bytes = std::size_t{ 16U * 1024U };

		class protocol_loop final
		{
		public:
			protocol_loop(
				const application::agent_launch_request&           aRequest,
				const application::agent_output_sink&              aSink,
				agent_protocol_transport&                          aTransport,
				std::optional<application::agent_protocol_decoder> aDecoder = std::nullopt)
				: Request{ aRequest }
				, Sink{ aSink }
				, Transport{ aTransport }
				, Result{ .Session = aRequest.Session, .Run = aRequest.Run }
				, Decoder{ aDecoder ? std::move(*aDecoder) : application::agent_protocol_decoder{ aRequest.Protocol, aRequest.WritingOnly, aRequest.Purpose, aRequest.ReadOnlyTools, aRequest.RunChecks } }
				, IsAppServer{
					aRequest.Protocol == core::agent_protocol::codex_app_server
				}
				, IsAcp{ aRequest.Protocol == core::agent_protocol::antigravity_acp }
			{
				Decoder.expect_native_handle(Request.NativeHandle);
				Decoder.expect_response(Request.NativeTurn);
				if (!Request.ExpectedWorkingDirectories.empty()) {
					Decoder.expect_working_directories(Request.ExpectedWorkingDirectories);
				}
				Decoder.report_activity(Request.ReportActivity);
				// [[BPR-2463]]. A run that stages its skills must be told by
				// the agent that their command is there.
				if (Request.SkillStage) {
					Decoder.expect_skill_command(Request.SkillStage->Command);
				}
				if (Request.NativeConnected) {
					Decoder.continue_native(Request.NativeHandle, Request.NativeTurn);
					AppServerPhase = IsAppServer ? 2U : 0U;
				}
				// RFC-BPR-0131 ([[BPR-2424]]). What the ACP turn writes once
				// its session is open: the folder, the message and the model
				// and effort it asks for (requested over configured).
				if (IsAcp) {
					const auto& settings = Request.Metadata;
					Decoder.plan_acp_turn({ .WorkingDirectory = Request.WorkingDirectory,
											.Prompt           = Request.DeferredContext,
											.Wanted           = { settings.Requested.Model ? settings.Requested.Model : settings.Configured.Model,
																  settings.Requested.Effort ? settings.Requested.Effort : settings.Configured.Effort },
											.Qualification    = Request.Qualification });
					// RFC-BPR-0134 AC18 ([[BPR-2488]]). A new process's start
					// is checked once its session opens: the log it wrote in
					// BetterPullReview's own folder since the settings were
					// written for this launch, in booleans.
					const auto* const folder = Request.Rendered && Request.Rendered->Intent.SettingsFolder ? &*Request.Rendered->Intent.SettingsFolder : nullptr;
					if (!Request.NativeConnected && Request.Qualification && folder != nullptr) {
						const auto path  = std::filesystem::path{ *folder };
						const auto since = application::antigravity_launch_began(path);
						Decoder.plan_acp_start_check([path, since, record = *Request.Qualification]() {
							return since ? application::observe_antigravity_start_log(path, *since, record) : core::antigravity_start_log_facts{ };
						});
					}
				}
			}

			[[nodiscard]] auto run() -> application::agent_run_result
			{
				if (const auto admitted = application::admit_agent_input(Request); !admitted) {
					record_protocol_failure(admitted.error() == application::agent_launch_failure::input_too_large ? application::agent_protocol_failure::input_too_large : application::agent_protocol_failure::invalid_runtime_metadata);
				} else {
					Result.Metadata = Request.Metadata;
					// [[BPR-2424]]. An ACP run's review material is its prompt,
					// written once its session is open; a kept connection's
					// turn starts from the session's options.
					if (!IsAcp) {
						write_input(Request.Input, !IsAppServer || Request.NativeConnected);
					} else if (!Request.NativeConnected) {
						write_input(Request.Input);
					} else if (auto started = Decoder.start_acp_turn(); !started) {
						record_protocol_failure(started.error());
					} else {
						process_messages(*started);
					}
				}
				if (!IsAppServer && !IsAcp && !has_cause() && !native()) {
					Transport.close_input();
				}

				while (!has_cause() && !ProcessExit) {
					drain_available();
					report_tool_version();
					hand_off_steers();
					expire_overdue_steer_replies();
					abandon_overdue_successor();
					abandon_overdue_report_back();
					if (IsAppServer && !native() && !has_cause() && Decoder.turn_complete() && !InputClosed) {
						// Modern App Server treats EOF as cancellation. Retain stdin
						// until this explicit one-shot turn has actually completed.
						Transport.close_input();
						InputClosed = true;
					}
					// An ACP turn settles on its prompt's response, kept
					// connection or not: `agy acp` serves until it is ended.
					if ((native() || IsAcp) && !has_cause() && Decoder.turn_complete()) {
						finish_protocol();
						ClassifiedOutcome = application::agent_run_outcome::success;
						break;
					}
					if (!has_cause()) {
						record_wait(Transport.wait());
					}
				}
				if (IsAcp && ForcedOutcome == application::agent_run_outcome::cancelled && !ProcessExit && Decoder.acp_prompt_open()) {
					cancel_cooperatively();
				}

				if (ProcessExit && !has_cause()) {
					drain_available();
					finish_protocol();
					// [[BPR-1827]]. A child that exits with an error before
					// finishing its transcript is reported by its exit, which
					// says more than the unfinished frame it left.
					const auto exitedWithError = !ProcessExit->ExitedNormally || ProcessExit->ExitCode != 0;
					if (exitedWithError && ProtocolFailure == application::agent_protocol_failure::incomplete_frame && !ForcedOutcome) {
						ProtocolFailure.reset();
					}
					if (!has_cause()) {
						Result.ExitCode = ProcessExit->ExitCode;
						ClassifiedOutcome
							= ProcessExit->ExitedNormally
								&& ProcessExit->ExitCode == 0
							? application::agent_run_outcome::success
							: application::agent_run_outcome::nonzero_exit;
						// [[BPR-2178]]. A Claude launcher that failed its sign-in
						// and said so only on standard error ("API Error: 401
						// ... Session exited with code 1") failed a sign-in.
						if (ClassifiedOutcome == application::agent_run_outcome::nonzero_exit && Request.Protocol == core::agent_protocol::claude_stream_json
							&& application::names_agent_sign_in_failure(Result.StandardError)) {
							record_protocol_failure(application::agent_protocol_failure::not_signed_in);
						}
					}
				}

				const auto terminated = native() && ((!has_cause() && ClassifiedOutcome == application::agent_run_outcome::success) || CooperativelySettled) ? true : Transport.terminate();
				if (
					!terminated && !has_cause()
					&& ClassifiedOutcome
						== application::agent_run_outcome::success) {
					record_protocol_failure(
						application::agent_protocol_failure::malformed_frame);
					Result.ExitCode.reset();
				}

				if (Request.PrivateInputClaim) {
					Request.PrivateInputClaim->release();
				}
				complete_result();
				return std::move(Result);
			}

			/// \brief Drains bounded idle notifications through the completed turn's decoder.
			[[nodiscard]] auto idle() -> bool
			{
				for (const auto stream : { application::agent_protocol_event_kind::output, application::agent_protocol_event_kind::usage_report }) {
					while (true) {
						const auto read = stream == application::agent_protocol_event_kind::output ? Transport.read_standard_output(Buffer) : Transport.read_standard_error(Buffer);
						if (!valid_read(read) || read.Status == agent_protocol_pipe_read_status::failed || read.Status == agent_protocol_pipe_read_status::closed) {
							return false;
						}
						if (read.Status == agent_protocol_pipe_read_status::no_data) {
							break;
						}
						if (read.Count > 64U * 1024U - IdleBytes) {
							return false;
						}
						IdleBytes += read.Count;
						if (stream == application::agent_protocol_event_kind::output) {
							const auto events = Decoder.push({ Buffer.data(), read.Count });
							if (!events || std::ranges::any_of(*events, [](const application::agent_protocol_event& aEvent) { return aEvent.Kind != application::agent_protocol_event_kind::session_title; })) {
								return false;
							}
							process_messages(*events);
						}
					}
				}
				return true;
			}

			[[nodiscard]] auto reusable() const noexcept -> bool { return Decoder.native_connection_reusable(); }

			/// \brief [[BPR-2424]]. Stop settled the ACP prompt as cancelled
			/// within its grace: the connection may take another turn.
			[[nodiscard]] auto settled_cooperatively() const noexcept -> bool { return CooperativelySettled; }

			[[nodiscard]] auto accepts_next_turn() const noexcept -> bool { return Decoder.turn_complete(); }

			[[nodiscard]] auto release_decoder() -> application::agent_protocol_decoder { return std::move(Decoder); }

		private:
			[[nodiscard]] auto native() const noexcept -> bool { return !Request.NativeConversation.empty() || Request.NativeConnection != nullptr; }

			/// \brief RFC-BPR-0131 ([[BPR-2424]]). Stop on an ACP prompt that
			/// was written: every permission request not yet answered is
			/// answered cancelled, one `session/cancel` goes, and the prompt
			/// has `acp_cancel_grace_milliseconds` to settle. Settled as
			/// cancelled, the connection is kept; otherwise (a stalled
			/// server, a transport that grants no grace) the run ends here and
			/// its process tree is terminated. Either way the run is
			/// cancelled, unless it answered first. Nothing is resent.
			void cancel_cooperatively()
			{
				if (!Transport.begin_grace(application::acp_cancel_grace_milliseconds)) {
					return;
				}
				ForcedOutcome.reset();
				auto cancelling = Decoder.begin_acp_cancel();
				process_messages(cancelling);
				while (!has_cause() && !ProcessExit) {
					drain_available();
					if (has_cause() || Decoder.turn_complete()) {
						break;
					}
					record_wait(Transport.wait());
				}
				Transport.end_grace();
				CooperativelySettled = !has_cause() && !ProcessExit && Decoder.acp_cancel_settled() && Decoder.turn_complete();
				ProtocolFailure.reset();
				ForcedOutcome = application::agent_run_outcome::cancelled;
			}
			[[nodiscard]] auto has_cause() const noexcept -> bool
			{
				return ForcedOutcome.has_value() || ProtocolFailure.has_value();
			}

			void record_protocol_failure(
				const application::agent_protocol_failure aFailure) noexcept
			{
				if (!has_cause()) {
					ProtocolFailure = aFailure;
				}
			}

			void record_forced_outcome(
				const application::agent_run_outcome aOutcome) noexcept
			{
				if (!has_cause()) {
					ForcedOutcome = aOutcome;
				}
			}

			void write_input(std::string_view aBytes, bool aPrivate = false)
			{
				if (aBytes.size() > application::maximum_agent_input_bytes - InputBytes) {
					record_protocol_failure(application::agent_protocol_failure::input_too_large);
					return;
				}
				if (aPrivate && Request.PrivateInputClaim && !Request.PrivateInputClaim->permitted()) {
					record_forced_outcome(application::agent_run_outcome::cancelled);
					Request.PrivateInputClaim->release();
					return;
				}
				InputBytes += aBytes.size();
				record_write(Transport.write(aBytes));
				if (aPrivate && Request.PrivateInputClaim) {
					Request.PrivateInputClaim->release();
				}
			}

			/// \brief [[BPR-2153]], RFC-BPR-0126 Q14. Writes each correction the
			/// host admitted for this run, once and in order, while its turn
			/// runs; answers each as sent or as never written and why.
			///
			/// \details A correction for another run, or one the decoder will
			/// not frame (the turn has not started or has answered, the driver
			/// or its version is not qualified, the run's corrections are used
			/// up), is never written. A write that failed part-way is still
			/// sent: it may have been taken, so it is never retried, and the
			/// run's own failure retires the connection.
			void hand_off_steers()
			{
				auto* const connection = Request.NativeConnection;
				if (connection == nullptr) {
					return;
				}
				while (!has_cause()) {
					auto pending = connection->take_steer();
					if (!pending) {
						return;
					}
					auto receipt = application::agent_steer_receipt{ };
					if (pending->Request.Run != Request.Run || pending->Request.NativeTurn != Request.NativeTurn) {
						receipt.Support = core::agent_steer_support::other_run;
					} else if (auto frame = Decoder.steer(pending->Request.Text, true); !frame) {
						receipt.Support = frame.error();
					} else {
						write_input(frame->Frame);
						if (!SteerReplyDue && Decoder.awaiting_steer_reply()) {
							SteerReplyDue = std::chrono::steady_clock::now() + std::chrono::milliseconds{ application::agent_steer_reply_deadline_milliseconds };
						}
						receipt = { .Identity = frame->Identity, .Disposition = core::agent_steer_disposition::sent, .Support = core::agent_steer_support::available };
						record_steered(std::move(frame->Identity), pending->Request.Text);
					}
					try {
						if (pending->Answer) {
							pending->Answer(receipt);
						}
					} catch (...) { }
				}
			}

			/// \brief [[BPR-2152]] (AC06). A run held for the successor turn of
			/// an open correction waits a bounded time for its first frame;
			/// then the correction is unknown and the turn ends, so the run is
			/// retired with its connection rather than holding its lease.
			void abandon_overdue_successor()
			{
				if (!Decoder.awaiting_successor()) {
					SuccessorDue.reset();
					return;
				}
				const auto now = std::chrono::steady_clock::now();
				if (!SuccessorDue) {
					SuccessorDue = now + std::chrono::milliseconds{ std::max(Request.SteerSuccessorMilliseconds, 0) };
				}
				if (now >= *SuccessorDue) {
					Decoder.abandon_successor();
					SuccessorDue.reset();
				}
			}

			/// \brief [[BPR-2261]], RFC-BPR-0103. A native turn that answered
			/// with every helper ended, held for the part that answers a
			/// report back, waits a bounded time for it; then it ends on its
			/// answer. A turn is never held for ever, and how long it was held,
			/// and the bound, go to the run's result for its diagnosis.
			void abandon_overdue_report_back()
			{
				const auto now = std::chrono::steady_clock::now();
				if (!Decoder.awaiting_report_back()) {
					close_held(now);
					return;
				}
				const auto bound = std::chrono::milliseconds{ std::max(Request.HeldTurnMilliseconds, 0) };
				if (!HeldSince) {
					HeldSince          = now;
					Result.HeldBoundMs = static_cast<std::uint64_t>(bound.count());
				}
				// A run its process ends (stdin closed) is ended by that.
				if (native() && now - *HeldSince >= bound) {
					Decoder.abandon_report_back();
					Result.HeldOut = true;
					close_held(now);
				}
			}

			/// \brief [[BPR-2261]]. Adds the hold that ends at \p aNow, if any.
			void close_held(const std::chrono::steady_clock::time_point aNow)
			{
				if (!HeldSince) {
					return;
				}
				Result.HeldMs = Result.HeldMs.value_or(0U) + static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(aNow - *HeldSince).count());
				HeldSince.reset();
			}

			/// \brief [[BPR-2153]]. A `turn/steer` the server has not answered
			/// in time is unknown, so a dropped answer cannot hold the turn and
			/// its workspace lease; nothing is resent.
			void expire_overdue_steer_replies()
			{
				if (!SteerReplyDue) {
					return;
				}
				if (!Decoder.awaiting_steer_reply()) {
					SteerReplyDue.reset();
				} else if (std::chrono::steady_clock::now() >= *SteerReplyDue) {
					Decoder.expire_steer_replies();
					SteerReplyDue.reset();
				}
			}

			/// \brief [[BPR-2153]]. Tells the kept connection the version its
			/// runtime reported, once, so Steer's support is read from it.
			void report_tool_version()
			{
				if (Request.NativeConnection == nullptr) {
					return;
				}
				if (auto version = Decoder.observed_tool_version(); !version.empty() && version != ReportedToolVersion) {
					ReportedToolVersion = std::move(version);
					Request.NativeConnection->observe_tool_version(ReportedToolVersion);
				}
			}

			[[nodiscard]] static auto agent_step(const core::agent_doing aDoing) noexcept -> bool
			{
				return aDoing == core::agent_doing::reading || aDoing == core::agent_doing::searching || aDoing == core::agent_doing::running || aDoing == core::agent_doing::editing
					|| aDoing == core::agent_doing::using_tool;
			}

			/// \brief [[BPR-2153]]. A correction written to the turn joins the
			/// run's record and is told to the sink, so the reviewer sees their
			/// own words in the turn where they went in.
			void record_steered(std::string aIdentity, const std::string& aText)
			{
				auto input = application::agent_steered_input{ .Identity = std::move(aIdentity), .Text = aText, .AfterItems = Decoder.assistant_items().size(), .AfterSteps = Steps };
				Result.SteeredInputs.push_back(input);
				if (!Sink) {
					return;
				}
				auto event     = application::agent_stream_event{ };
				event.Session  = Request.Session;
				event.Sequence = Sequence++;
				event.Run      = Request.Run;
				event.Kind     = application::agent_stream_kind::steered;
				event.Text     = aText;
				event.Steered  = std::move(input);
				try {
					Sink(event);
				} catch (...) { }
			}

			void record_write(const agent_protocol_write_status aStatus) noexcept
			{
				switch (aStatus) {
				case agent_protocol_write_status::success:
					return;
				case agent_protocol_write_status::cancelled:
					record_forced_outcome(application::agent_run_outcome::cancelled);
					return;
				case agent_protocol_write_status::timeout:
					record_forced_outcome(application::agent_run_outcome::timeout);
					return;
				case agent_protocol_write_status::process_exited:
				case agent_protocol_write_status::failed:
					record_protocol_failure(
						application::agent_protocol_failure::malformed_frame);
					return;
				}
			}

			void record_wait(const agent_protocol_wait_result& aWait) noexcept
			{
				switch (aWait.Status) {
				case agent_protocol_wait_status::running:
					return;
				case agent_protocol_wait_status::exited:
					ProcessExit = aWait;
					return;
				case agent_protocol_wait_status::cancelled:
					record_forced_outcome(application::agent_run_outcome::cancelled);
					return;
				case agent_protocol_wait_status::timeout:
					record_forced_outcome(application::agent_run_outcome::timeout);
					return;
				case agent_protocol_wait_status::failed:
					record_protocol_failure(
						application::agent_protocol_failure::malformed_frame);
					return;
				}
			}

			[[nodiscard]] auto valid_read(
				const agent_protocol_pipe_read_result& aRead) noexcept -> bool
			{
				const auto validData
					= aRead.Status == agent_protocol_pipe_read_status::data
					&& aRead.Count > 0U && aRead.Count <= Buffer.size();
				const auto validEmpty
					= aRead.Status != agent_protocol_pipe_read_status::data
					&& aRead.Count == 0U && aRead.BatchComplete;
				if (!validData && !validEmpty) {
					record_protocol_failure(
						application::agent_protocol_failure::malformed_frame);
					return false;
				}
				return true;
			}

			void drain_standard_error()
			{
				while (!has_cause()) {
					const auto read = Transport.read_standard_error(Buffer);
					if (!valid_read(read)) {
						return;
					}
					switch (read.Status) {
					case agent_protocol_pipe_read_status::no_data:
					case agent_protocol_pipe_read_status::closed:
						return;
					case agent_protocol_pipe_read_status::failed:
						record_protocol_failure(
							application::agent_protocol_failure::malformed_frame);
						return;
					case agent_protocol_pipe_read_status::data:
						break;
					}
					const auto remaining = application::maximum_agent_stderr_bytes
						- Result.StandardError.size();
					if (read.Count > remaining) {
						record_protocol_failure(
							application::agent_protocol_failure::output_too_large);
						return;
					}
					Result.StandardError.append(Buffer.data(), read.Count);
				}
			}

			/// [[BPR-2004]]. An activity, a heartbeat or a cost ([[BPR-2252]]) goes to the sink only:
			/// it is never part of the turn's answer.
			[[nodiscard]] auto signal(const application::agent_stream_kind aKind, std::optional<core::agent_activity_update> aActivity = std::nullopt, std::string aText = { }) -> bool
			{
				Signalled = true;
				if (!Sink) {
					return true;
				}
				auto event     = application::agent_stream_event{ };
				event.Session  = Request.Session;
				event.Sequence = Sequence++;
				event.Run      = Request.Run;
				event.Kind     = aKind;
				event.Activity = std::move(aActivity);
				event.Text     = std::move(aText);
				try {
					Sink(event);
				} catch (...) {
					return false;
				}
				return true;
			}

			/// [[BPR-2004]]. Bytes arrived: the silence before them is measured.
			void note_frame()
			{
				const auto now = std::chrono::steady_clock::now();
				Result.LongestSilenceMs
					= std::max<std::uint64_t>(Result.LongestSilenceMs, static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now - LastFrame).count()));
				LastFrame = now;
			}

			[[nodiscard]] auto publish(
				const application::agent_protocol_event& aMessage) -> bool
			{
				Signalled  = true;
				auto event = application::agent_stream_event{
					.Session  = Request.Session,
					.Sequence = Sequence++,
					.Text     = aMessage.Text,
					.Run      = Request.Run,
				};
				Result.Events.push_back(event);
				if (Sink) {
					try {
						Sink(event);
					} catch (...) {
						return false;
					}
				}
				return true;
			}

			void process_control(
				const application::agent_protocol_event& aMessage)
			{
				const auto expectedPhase
					= aMessage.Kind
						== application::agent_protocol_event_kind::initialization_complete
					? 0U
					: 1U;
				if (!IsAppServer || AppServerPhase != expectedPhase) {
					record_protocol_failure(
						application::agent_protocol_failure::malformed_frame);
					return;
				}
				const auto followup
					= application::build_agent_protocol_followup(Request, aMessage);
				if (!followup) {
					record_protocol_failure(followup.error());
					return;
				}
				if (native() && aMessage.Kind == application::agent_protocol_event_kind::context_channel_ready && Request.SaveNativeHandle && !(*Request.SaveNativeHandle)(aMessage.Text)) {
					record_forced_outcome(application::agent_run_outcome::private_storage_failure);
					return;
				}
				write_input(*followup, aMessage.Kind == application::agent_protocol_event_kind::context_channel_ready);
				if (has_cause()) {
					return;
				}
				const auto acknowledged
					= Decoder.acknowledge_followup(aMessage.Kind);
				if (!acknowledged) {
					record_protocol_failure(acknowledged.error());
					return;
				}
				++AppServerPhase;
			}

			/// \brief Turns one lifted payload into this run's findings, once.
			///
			/// \details This is where a completed turn's bytes become
			/// `core::agent_finding` values, and it lives in the shared loop so
			/// that the POSIX and Windows transports get it once and neither
			/// reimplements it. The loop holds no core store, no snapshot, and
			/// no verdict: whether an anchor holds is decided later, by the
			/// host, against the session's frozen snapshot.
			void process_finding_payload(
				const application::agent_protocol_event& aMessage)
			{
				if (Result.Findings.has_value()) {
					// One completed turn returns one payload. A second is not
					// merged with the first, because merging would let a later
					// frame append findings to an answer already given.
					record_protocol_failure(
						application::agent_protocol_failure::
							malformed_finding_payload);
					return;
				}
				auto decoded = application::decode_agent_finding_payload(
					Request.Protocol, aMessage.Text, Request.Session);
				if (!decoded) {
					record_protocol_failure(decoded.error());
					return;
				}
				Result.Findings = std::move(*decoded);
			}

			void process_messages(
				const std::span<const application::agent_protocol_event> aMessages)
			{
				for (const auto& message : aMessages) {
					if (message.Kind == application::agent_protocol_event_kind::session_title) {
						if (native() && Request.SaveNativeTitle) {
							try {
								(*Request.SaveNativeTitle)(message.Item, message.Text);
							} catch (...) {
								// Optional display metadata cannot fail or resend a turn.
							}
						}
					} else if (message.Kind == application::agent_protocol_event_kind::output) {
						if (!publish(message)) {
							record_protocol_failure(
								application::agent_protocol_failure::malformed_frame);
							return;
						}
					} else if (
						message.Kind
						== application::agent_protocol_event_kind::finding_payload) {
						process_finding_payload(message);
						if (has_cause()) {
							return;
						}
					} else if (message.Kind == application::agent_protocol_event_kind::usage_report) {
						// [[BPR-2153]] AC07. A steered run may end in more than
						// one result; its figure covers every part once, and a
						// figure that went down leaves it unknown.
						CostReading = core::read_run_cost_report(CostReading, core::parse_agent_cost(message.Text));
						if (CostReading.Unknown) {
							Result.ReportedCostUsd.reset();
						} else {
							Result.ReportedCostUsd = message.Text;
						}
						// [[BPR-2252]]. The running line says the figure while
						// the turn goes on (a part with helpers out, a steered
						// part); the run's end still settles it.
						if (Request.ReportActivity && !signal(application::agent_stream_kind::cost, std::nullopt, Result.ReportedCostUsd.value_or(std::string{ }))) {
							record_protocol_failure(application::agent_protocol_failure::malformed_frame);
							return;
						}
					} else if (message.Kind == application::agent_protocol_event_kind::plugins_reported) {
						// [[BPR-1891]]. Named in diagnostics, never refused.
						Result.ReportedPlugins = message.Text;
					} else if (message.Kind == application::agent_protocol_event_kind::auto_memory_reported) {
						// [[BPR-1896]]. Named in diagnostics, never refused.
						Result.ReportedAutoMemory = true;
					} else if (message.Kind == application::agent_protocol_event_kind::thinking_reported) {
						// [[BPR-1899]]. Named in diagnostics; the content was never kept.
						Result.ReportedThinking = true;
					} else if (message.Kind == application::agent_protocol_event_kind::tool_activity) {
						// [[BPR-1900]]. For the tour session's transcript, bounded.
						if (Result.ToolActivity.size() < application::maximum_agent_tool_activity) {
							Result.ToolActivity.emplace_back(message.Text, message.Item);
						}
					} else if (message.Kind == application::agent_protocol_event_kind::outside_list_ran) {
						// [[BPR-1912]]. Reported, never refused.
						++Result.OutsideListCommands;
					} else if (message.Kind == application::agent_protocol_event_kind::check_relaxed) {
						// [[BPR-1918]]. Counted by check; its activity names it.
						for (std::size_t check = 0U; check < application::relaxed_check_count; ++check) {
							if (message.Text == application::relaxed_check_name(static_cast<application::relaxed_check>(check))) {
								++Result.RelaxedCounts[check];
							}
						}
					} else if (message.Kind == application::agent_protocol_event_kind::activity) {
						// [[BPR-2004]]. For the running block. [[BPR-2153]]: the
						// agent's own steps are counted, so a steered message
						// says which one it went in after.
						if (message.Activity && message.Activity->Kind == core::agent_activity_kind::doing && agent_step(message.Activity->Doing)) {
							++Steps;
						}
						if (!signal(application::agent_stream_kind::activity, message.Activity)) {
							record_protocol_failure(application::agent_protocol_failure::malformed_frame);
							return;
						}
					} else if (message.Kind == application::agent_protocol_event_kind::harness_warning) {
						// [[BPR-2305]]. A warning, never a failure: kept for the
						// turn's activity, counted for the diagnostic.
						++Result.HarnessWarningCount;
						if (Result.HarnessWarnings.size() < application::maximum_agent_harness_warnings) {
							Result.HarnessWarnings.push_back(message.Text);
						}
					} else if (message.Kind == application::agent_protocol_event_kind::file_change_result) {
						// [[BPR-2305]]. Which file changes failed, for the turn's ending.
						if (message.Item == "completed") {
							++Result.CompletedWriteCount;
						} else {
							++Result.FailedWriteCount;
							if (Result.FailedWrites.size() < application::maximum_agent_failed_writes) {
								Result.FailedWrites.push_back(message.Text);
							}
						}
					} else if (message.Kind == application::agent_protocol_event_kind::protocol_write) {
						// [[BPR-2424]]. The prompt carries the review material
						// and its input claim; an answer settles its request.
						write_input(message.Text, message.Item == "prompt");
						if (has_cause()) {
							return;
						}
						Decoder.acp_written(message.Item);
					} else if (IsAcp && message.Kind == application::agent_protocol_event_kind::context_channel_ready) {
						// The session's handle is stored before its first prompt.
						if (native() && Request.SaveNativeHandle && SavedNativeHandle != message.Text) {
							if (!(*Request.SaveNativeHandle)(message.Text)) {
								record_forced_outcome(application::agent_run_outcome::private_storage_failure);
								return;
							}
							SavedNativeHandle = message.Text;
						}
					} else if (message.Kind == application::agent_protocol_event_kind::model_catalog) {
						// Owner look v006: a catalog run ends once its list is in.
						// [[BPR-2426]]. An ACP session check still writes its
						// `session/close`, and ends when that settles.
						Result.ModelCatalog = message.Text;
						if (!IsAcp) {
							Transport.close_input();
							InputClosed = true;
						}
					} else {
						process_control(message);
						if (has_cause()) {
							return;
						}
					}
				}
			}

			void drain_standard_output()
			{
				auto batchMessages
					= std::vector<application::agent_protocol_event>{ };
				auto batchPending = false;
				while (!has_cause()) {
					const auto read = Transport.read_standard_output(Buffer);
					if (!valid_read(read)) {
						return;
					}
					switch (read.Status) {
					case agent_protocol_pipe_read_status::no_data:
					case agent_protocol_pipe_read_status::closed:
						if (batchPending) {
							record_protocol_failure(
								application::agent_protocol_failure::malformed_frame);
						}
						return;
					case agent_protocol_pipe_read_status::failed:
						record_protocol_failure(
							application::agent_protocol_failure::malformed_frame);
						return;
					case agent_protocol_pipe_read_status::data:
						break;
					}
					note_frame();
					const auto decoded = Decoder.push(
						std::string_view{ Buffer.data(), read.Count });
					if (!decoded) {
						record_protocol_failure(decoded.error());
						return;
					}
					// Claude announces its session before its first answer. Save
					// that identity immediately, including when the turn is later
					// interrupted; uncertainty must not lose the only resume ID.
					if (native() && Request.Protocol == core::agent_protocol::claude_stream_json
						&& Request.SaveNativeHandle && !Decoder.native_handle().empty()
						&& SavedNativeHandle != Decoder.native_handle()) {
						if (!(*Request.SaveNativeHandle)(Decoder.native_handle())) {
							record_forced_outcome(application::agent_run_outcome::private_storage_failure);
							return;
						}
						SavedNativeHandle = Decoder.native_handle();
					}
					batchMessages.insert(
						batchMessages.end(),
						std::make_move_iterator(decoded->begin()),
						std::make_move_iterator(decoded->end()));
					batchPending = !read.BatchComplete;
					if (read.BatchComplete) {
						Signalled = false;
						process_messages(batchMessages);
						batchMessages.clear();
						// [[BPR-2004]]. A frame that showed nothing still
						// says the runtime is alive.
						if (!has_cause() && !Signalled && Request.ReportActivity && !signal(application::agent_stream_kind::heartbeat)) {
							record_protocol_failure(application::agent_protocol_failure::malformed_frame);
							return;
						}
					}
				}
			}

			void drain_available()
			{
				drain_standard_error();
				if (!has_cause()) {
					drain_standard_output();
				}
			}

			void finish_protocol()
			{
				const auto trailing = Decoder.finish();
				if (!trailing) {
					record_protocol_failure(trailing.error());
					return;
				}
				// A catalog run writes one follow-up, a conversation two.
				if (IsAppServer && AppServerPhase != (Request.Purpose == application::agent_launch_purpose::model_catalog ? 1U : 2U)) {
					record_protocol_failure(
						application::agent_protocol_failure::malformed_frame);
					return;
				}
				for (const auto& message : *trailing) {
					if (
						message.Kind != application::agent_protocol_event_kind::output
						|| !publish(message)) {
						record_protocol_failure(
							application::agent_protocol_failure::malformed_frame);
						return;
					}
				}
			}

			void complete_result()
			{
				Result.NativeHandle = Decoder.native_handle();
				if (native()) {
					Result.NativeProcess = Transport.process_identity();
				}
				// [[BPR-2153]]. A correction the run never correlated is
				// unknown: kept identifiable, never resent.
				Decoder.settle_steers();
				Result.Steers               = Decoder.steer_tally();
				Result.SteerDeliveryUnknown = Result.Steers.Unknown > 0U;
				for (auto& steered : Result.SteeredInputs) {
					const auto found    = std::ranges::find(Decoder.steers(), steered.Identity, &application::agent_steer_record::Identity);
					steered.Disposition = found == Decoder.steers().end() ? core::agent_steer_disposition::unknown : found->Disposition;
				}
				Result.AssistantItems      = Decoder.assistant_items();
				Result.StandardOutputBytes = Decoder.pushed_bytes();
				// [[BPR-2424]]. What the decoder said about its refusal (an
				// option the session does not offer, a session it no longer
				// has) is the reviewer's to read.
				if (ProtocolFailure && Result.RefusalReason.empty()) {
					Result.RefusalReason = Decoder.refusal_reason();
				}
				Result.StartRefusal = Decoder.acp_start_refusal();
				if (ProtocolFailure) {
					// [[BPR-2320]]. A run that refused no line names the
					// first it read past: a program's plain text.
					Result.RejectedOutputLine = Decoder.rejected_line().empty() ? Decoder.skipped_line() : Decoder.rejected_line();
				}
				for (const auto& report : Decoder.metadata().ProtocolReported) {
					auto appended = core::append_runtime_report(Result.Metadata, report);
					if (!appended) {
						record_protocol_failure(application::agent_protocol_failure::invalid_runtime_metadata);
						break;
					}
					Result.Metadata = std::move(*appended);
				}
				if (const auto conflicts = core::inspect_runtime_metadata(Result.Metadata)) {
					Result.ProvenanceConflicts = *conflicts;
				}
				Result.ReportedWorkingDirectory   = Decoder.reported_working_directory();
				Result.WorkingDirectoryUnverified = Request.Protocol == core::agent_protocol::codex_jsonl_exec
					&& !Request.ExpectedWorkingDirectories.empty() && Result.ReportedWorkingDirectory.empty();

				// [[BPR-2004]], RFC-BPR-0103. The helpers, and how the turn
				// left those still out.
				const auto& helpers = Decoder.helpers();
				Result.Helpers      = helpers.Tally;
				Result.Helpers.Abandoned += static_cast<std::uint32_t>(helpers.Running.size());
				for (const auto& [identity, description] : helpers.Running) {
					static_cast<void>(identity);
					if (Result.UnfinishedHelpers.size() < 8U) {
						Result.UnfinishedHelpers.push_back(description);
					}
				}
				for (const auto& type : helpers.ReadPast) {
					Result.ReadPast += (Result.ReadPast.empty() ? "" : ",") + type;
				}
				close_held(std::chrono::steady_clock::now());
				// [[BPR-2261]], RFC-BPR-0103. A run stopped after it answered,
				// with no helper still out (the app quit, the reviewer
				// stopped it, its time ran out while the turn was held), stands
				// as the answer it gave. Its connection is retired all the same.
				if (ForcedOutcome && (*ForcedOutcome == application::agent_run_outcome::cancelled || *ForcedOutcome == application::agent_run_outcome::timeout) && Decoder.answered()
					&& helpers.Running.empty()) {
					Result.StoppedAfterAnswer = true;
					ForcedOutcome.reset();
					ClassifiedOutcome = application::agent_run_outcome::success;
				}
				if (ForcedOutcome) {
					Result.Outcome = *ForcedOutcome;
				} else if (ProtocolFailure) {
					Result.Outcome         = application::agent_run_outcome::protocol_failure;
					Result.ProtocolFailure = ProtocolFailure;
					// [[BPR-2142]], RFC-BPR-0103. A failed sign-in is said as
					// one, never as an answer in a form the app can't read.
					if (*ProtocolFailure == application::agent_protocol_failure::not_signed_in && Result.RefusalReason.empty()) {
						Result.RefusalReason = std::string{ application::agent_sign_in_failure_words };
					}
					if (*ProtocolFailure == application::agent_protocol_failure::usage_limit && Result.RefusalReason.empty()) {
						Result.RefusalReason = std::string{ application::agent_usage_limit_words };
					}
					if (*ProtocolFailure == application::agent_protocol_failure::working_directory_mismatch) {
						Result.StartedIn = application::agent_start_folder_of(Result.ReportedWorkingDirectory, Request.Grant ? std::string_view{ Request.Grant->ScratchFolder } : std::string_view{ }, Request.SkillStageFolder);
					}
					if (*ProtocolFailure == application::agent_protocol_failure::working_directory_mismatch && Result.RefusalReason.empty()) {
						Result.RefusalReason = application::agent_working_directory_mismatch_reason(Result.ReportedWorkingDirectory, Request.Grant ? std::string_view{ Request.Grant->ScratchFolder } : std::string_view{ }, Request.SkillStageFolder);
					}
					if (*ProtocolFailure == application::agent_protocol_failure::skills_not_loaded && Result.RefusalReason.empty()) {
						Result.RefusalReason = std::string{ application::agent_skills_not_loaded_words };
					}
					if (*ProtocolFailure == application::agent_protocol_failure::working_directory_unreported && Result.RefusalReason.empty()) {
						Result.RefusalReason = application::agent_working_directory_unreported_words;
					}
				} else {
					Result.Outcome = ClassifiedOutcome.value_or(
						application::agent_run_outcome::protocol_failure);
					if (!ClassifiedOutcome) {
						Result.ProtocolFailure
							= application::agent_protocol_failure::malformed_frame;
					}
				}
				// [[BPR-2004]]. A turn the runtime left under its helpers keeps
				// what arrived: it is said as an error, never lost.
				const auto keptUnfinished = Result.ProtocolFailure == application::agent_protocol_failure::helpers_unfinished;
				if (Result.Outcome != application::agent_run_outcome::success && !keptUnfinished) {
					Result.Events.clear();
					// A run that failed did not complete a turn, so whatever it
					// wrote is not a turn's answer. Staleness is the one reason
					// a payload survives an unsuccessful result, and staleness
					// is decided by the host rather than here.
					Result.Findings.reset();
				}
			}

			const application::agent_launch_request&             Request;
			const application::agent_output_sink&                Sink;
			agent_protocol_transport&                            Transport;
			application::agent_run_result                        Result;
			application::agent_protocol_decoder                  Decoder;
			std::string                                          SavedNativeHandle;
			core::agent_run_cost_reading                         CostReading;
			std::optional<std::chrono::steady_clock::time_point> SteerReplyDue;
			std::optional<std::chrono::steady_clock::time_point> SuccessorDue;
			std::optional<std::chrono::steady_clock::time_point> HeldSince;
			std::uint32_t                                        Steps = 0U;
			std::string                                          ReportedToolVersion;
			std::array<char, protocol_buffer_bytes>              Buffer{ };
			bool                                                 InputClosed          = false;
			std::size_t                                          IdleBytes            = 0U;
			std::size_t                                          InputBytes           = 0;
			std::uint64_t                                        Sequence             = 0U;
			std::uint8_t                                         AppServerPhase       = 0U;
			bool                                                 Signalled            = false;
			std::chrono::steady_clock::time_point                LastFrame            = std::chrono::steady_clock::now();
			bool                                                 IsAppServer          = false;
			bool                                                 IsAcp                = false;
			bool                                                 CooperativelySettled = false;
			std::optional<application::agent_protocol_failure>   ProtocolFailure;
			std::optional<application::agent_run_outcome>        ForcedOutcome;
			std::optional<application::agent_run_outcome>        ClassifiedOutcome;
			std::optional<agent_protocol_wait_result>            ProcessExit;
		};
	} // namespace

	auto run_agent_protocol_loop(
		const application::agent_launch_request& aRequest,
		const application::agent_output_sink&    aSink,
		agent_protocol_transport&                aTransport)
		-> application::agent_run_result
	{
		if (aRequest.NativeConnection == nullptr) {
			return protocol_loop{ aRequest, aSink, aTransport }.run();
		}
		auto* const connection = aRequest.NativeConnection;
		auto        request    = aRequest;
		auto        last       = application::agent_run_result{ };
		auto        decoder    = std::optional<application::agent_protocol_decoder>{ };
		while (true) {
			auto loop = protocol_loop{ request, aSink, aTransport, std::move(decoder) };
			last      = loop.run();
			// [[BPR-2424]]. An ACP turn Stop settled cooperatively keeps its
			// connection, as an answered one does.
			const auto success  = last.Outcome == application::agent_run_outcome::success || (last.Outcome == application::agent_run_outcome::cancelled && loop.settled_cooperatively());
			const auto handle   = last.NativeHandle;
			const auto reusable = loop.reusable();
			if (!success || !reusable) {
				// An uncorrelated terminal is safe only as this transport's sole
				// turn. Retire before releasing its caller, never select/resend work.
				connection->retire();
				if (success) {
					static_cast<void>(aTransport.terminate());
				}
			}
			connection->complete(last);
			if (!success || !reusable) {
				return last;
			}
			aTransport.begin_turn(std::numeric_limits<int>::max());
			const auto idleEnd = std::chrono::steady_clock::now() + std::chrono::minutes{ 5 };
			while (true) {
				if (connection->cancelled() || !loop.idle() || std::chrono::steady_clock::now() >= idleEnd) {
					static_cast<void>(aTransport.terminate());
					return last;
				}
				if (auto next = loop.accepts_next_turn() ? connection->next() : std::nullopt) {
					next->NativeHandle     = handle;
					next->NativeConnection = connection;
					auto prepared          = application::prepare_native_agent_turn(std::move(*next), true);
					if (!prepared) {
						connection->complete({ .Session = request.Session, .Outcome = application::agent_run_outcome::protocol_failure });
						static_cast<void>(aTransport.terminate());
						return last;
					}
					decoder = loop.release_decoder();
					request = std::move(*prepared);
					aTransport.begin_turn(connection->timeout_milliseconds());
					break;
				}
				if (aTransport.wait().Status != agent_protocol_wait_status::running) {
					static_cast<void>(aTransport.terminate());
					return last;
				}
			}
		}
	}

	auto agent_protocol_read_ahead_limit(const agent_protocol_stream aStream) noexcept
		-> std::size_t
	{
		// Standard output's ceiling is the one the decoder the loop drives
		// applies to the whole stream; standard error's is drain_standard_error's.
		switch (aStream) {
		case agent_protocol_stream::standard_output:
			return application::maximum_agent_stdout_bytes + 1U;
		case agent_protocol_stream::standard_error:
			return application::maximum_agent_stderr_bytes + 1U;
		}
		return 0U;
	}
} // namespace bpr::adapters::agent::detail
