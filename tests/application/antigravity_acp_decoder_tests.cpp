/// \file
/// \brief RFC-BPR-0131 ([[BPR-2424]], [[BPR-2425]]). The Antigravity ACP
/// decoder on its own frames: the requests it writes and in what order (no
/// MCP server, the handle before the prompt, resume or load by the exact
/// handle and never a new session for one), the responses it correlates,
/// load replay kept out of the turn under a bound of its own, a stale
/// session's update, a sign-in failure, and what Stop writes for a pending
/// permission request. [[BPR-2427]]: a runtime the launch's qualification
/// does not name opens no session; permission requests are correlated with
/// the session and the open prompt and refused, stale, malformed or in the
/// turn, with the agent's reject_once, else the turn ends; a qualification's
/// launch arguments follow `acp`.

#include "bpr/application/agent_launch.hpp"
#include "bpr/application/antigravity_settings_folder.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;
	using application::agent_protocol_event_kind;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	/// The record a test launch runs under: the version the frames report.
	[[nodiscard]] auto qualified(const core::agent_review_scope aScope = core::agent_review_scope::review_context) -> core::antigravity_qualification
	{
		return { .Platform = core::agent_host_platform::macos_arm64, .Scope = aScope, .Versions = { "1.5.20" }, .LaunchArguments = { "--fixture-no-customizations" } };
	}

	[[nodiscard]] auto decoder(const std::string& aHandle = { }) -> application::agent_protocol_decoder
	{
		auto decoded = application::agent_protocol_decoder{ core::agent_protocol::antigravity_acp };
		decoded.expect_native_handle(aHandle);
		decoded.expect_response(2U);
		decoded.plan_acp_turn({ .WorkingDirectory = "/work/space", .Prompt = "Review this.", .Wanted = { }, .Qualification = qualified() });
		return decoded;
	}

	[[nodiscard]] auto writes(const std::vector<application::agent_protocol_event>& aEvents) -> std::vector<std::string>
	{
		auto written = std::vector<std::string>{ };
		for (const auto& event : aEvents) {
			if (event.Kind == agent_protocol_event_kind::protocol_write) {
				written.push_back(event.Text);
			}
		}
		return written;
	}

	constexpr auto initialized = std::string_view{ R"({"jsonrpc":"2.0","id":0,"result":{"protocolVersion":1,"agentCapabilities":{"loadSession":true,"sessionCapabilities":{"resume":{}}},"agentInfo":{"name":"antigravity","version":"1.5.20"}}})"
												   "\n" };
	constexpr auto loadOnly    = std::string_view{ R"({"jsonrpc":"2.0","id":0,"result":{"protocolVersion":1,"agentCapabilities":{"loadSession":true},"agentInfo":{"version":"1.5.20"}}})"
												   "\n" };
	constexpr auto opened      = std::string_view{ R"({"jsonrpc":"2.0","id":1,"result":{"sessionId":"s-1","configOptions":[{"id":"model","category":"model","currentValue":"gemini-pro","options":[{"value":"gemini-pro","name":"Pro"}]}]}})"
												   "\n" };

	void test_a_fresh_turn()
	{
		auto decoded = decoder();
		auto first   = decoded.push(initialized);
		expect(first && writes(*first).size() == 1U && writes(*first).front().find(R"("method":"session/new","params":{"cwd":"/work/space","mcpServers":[]})") != std::string::npos,
			   "initialize answered, session/new goes with no MCP server");
		auto session = decoded.push(opened);
		expect(session && session->size() == 2U && session->front().Kind == agent_protocol_event_kind::context_channel_ready && session->front().Text == "s-1"
				   && session->back().Item == "prompt" && session->back().Text.find(R"("method":"session/prompt","params":{"sessionId":"s-1","prompt":[{"type":"text","text":"Review this."}]})") != std::string::npos,
			   "the handle is told before the prompt is written");
		expect(!decoded.acp_prompt_open(), "a prompt not yet written is not open");
		decoded.acp_written("prompt");
		expect(decoded.acp_prompt_open(), "once written, it is");
		auto chunk = decoded.push(R"({"jsonrpc":"2.0","method":"session/update","params":{"sessionId":"s-1","update":{"sessionUpdate":"agent_message_chunk","content":{"type":"text","text":"Looks right."}}}})"
								  "\n");
		expect(chunk && chunk->size() == 1U && chunk->front().Kind == agent_protocol_event_kind::output && chunk->front().Text == "Looks right.", "a message chunk is answer text");
		auto stray = decoded.push(R"({"jsonrpc":"2.0","id":7,"result":{"stopReason":"end_turn"}})"
								  "\n");
		expect(!stray && stray.error() == application::agent_protocol_failure::causal_violation, "a response to no request outstanding is refused");
	}

	void test_settling_and_staleness()
	{
		auto decoded = decoder();
		static_cast<void>(decoded.push(initialized));
		static_cast<void>(decoded.push(opened));
		decoded.acp_written("prompt");
		auto done = decoded.push(R"({"jsonrpc":"2.0","id":2,"result":{"stopReason":"end_turn"}})"
								 "\n");
		expect(done && decoded.turn_complete() && decoded.answered() && decoded.native_connection_reusable() && decoded.native_handle() == "s-1", "the turn settles on its own prompt's response");
		auto stale = decoder();
		static_cast<void>(stale.push(initialized));
		static_cast<void>(stale.push(opened));
		stale.acp_written("prompt");
		auto other = stale.push(R"({"jsonrpc":"2.0","method":"session/update","params":{"sessionId":"s-0","update":{"sessionUpdate":"agent_message_chunk","content":{"type":"text","text":"x"}}}})"
								"\n");
		expect(!other && other.error() == application::agent_protocol_failure::malformed_frame, "an update for another session is refused");
		auto version = decoder();
		auto later   = version.push(R"({"jsonrpc":"2.0","id":0,"result":{"protocolVersion":2}})"
									"\n");
		expect(!later && later.error() == application::agent_protocol_failure::unsupported_version && version.refusal_reason().find("version of ACP") != std::string::npos,
			   "another ACP version is refused as an unsupported version, said ([[BPR-2426]])");
	}

	void test_reopening()
	{
		auto resumed = decoder("s-9");
		auto first   = resumed.push(initialized);
		expect(first && writes(*first).size() == 1U && writes(*first).front().find(R"("method":"session/resume","params":{"sessionId":"s-9","cwd":"/work/space","mcpServers":[]})") != std::string::npos,
			   "a kept conversation resumes its own handle, where resume is advertised");
		auto missing = resumed.push(R"({"jsonrpc":"2.0","id":1,"error":{"code":-32002,"message":"Session not found"}})"
									"\n");
		expect(!missing && missing.error() == application::agent_protocol_failure::remote_failed && resumed.refusal_reason().find("no longer has this conversation's session") != std::string::npos,
			   "a handle the agent no longer has is refused; no other session is opened");

		auto loaded = decoder("s-9");
		auto load   = loaded.push(loadOnly);
		expect(load && writes(*load).front().find(R"("method":"session/load","params":{"sessionId":"s-9")") != std::string::npos, "else session/load");
		// Replay, before the load answers: read past, bounded apart from the turn.
		const auto chunk = std::string{ R"({"jsonrpc":"2.0","method":"session/update","params":{"sessionId":"s-9","update":{"sessionUpdate":"agent_message_chunk","content":{"type":"text","text":")" } + std::string(512U * 1024U, 'r') + "\"}}}}\n";
		for (auto index = 0; index < 4; ++index) {
			auto replayed = loaded.push(chunk);
			expect(replayed && replayed->empty(), "replay is no part of the turn");
		}
		auto reopened = loaded.push(R"({"jsonrpc":"2.0","id":1,"result":{}})"
									"\n");
		expect(reopened && reopened->front().Kind == agent_protocol_event_kind::context_channel_ready && reopened->front().Text == "s-9" && loaded.assistant_items().empty(),
			   "the load's answer opens the turn with nothing of the replay in it");
		auto bounded = decoder("s-9");
		static_cast<void>(bounded.push(loadOnly));
		auto failed = false;
		for (auto index = 0; index < 40 && !failed; ++index) {
			failed = !bounded.push(chunk);
		}
		expect(failed, "a replay past its own bound ends the run");

		auto none = decoder("s-9");
		auto cant = none.push(R"({"jsonrpc":"2.0","id":0,"result":{"protocolVersion":1,"agentCapabilities":{},"agentInfo":{"version":"1.5.20"}}})"
							  "\n");
		expect(!cant && cant.error() == application::agent_protocol_failure::remote_failed && none.refusal_reason().find("cannot reopen") != std::string::npos,
			   "an agent that can neither resume nor load never gets a new session for a kept conversation");
	}

	void test_sign_in_and_stop()
	{
		auto signedOut = decoder();
		static_cast<void>(signedOut.push(initialized));
		auto refused = signedOut.push(R"({"jsonrpc":"2.0","id":1,"error":{"code":-32000,"message":"Authentication required"}})"
									  "\n");
		expect(!refused && refused.error() == application::agent_protocol_failure::not_signed_in, "a signed-out session/new is a sign-in failure, as agy 1.5.20 answered");

		auto stopped = decoder();
		static_cast<void>(stopped.push(initialized));
		static_cast<void>(stopped.push(opened));
		stopped.acp_written("prompt");
		auto asked = stopped.push(R"({"jsonrpc":"2.0","id":"p-1","method":"session/request_permission","params":{"sessionId":"s-1","toolCall":{"toolCallId":"e-1","title":"Edit a.cpp"},"options":[{"optionId":"no","kind":"reject_once"}]}})"
								  "\n");
		expect(asked && writes(*asked).size() == 1U && writes(*asked).front().find(R"("id":"p-1","result":{"outcome":{"outcome":"selected","optionId":"no"}})") != std::string::npos,
			   "a permission request is refused with the agent's reject_once option");
		// The refusal never reached the agent (Stop came first): it is answered cancelled.
		const auto cancelling = writes(stopped.begin_acp_cancel());
		expect(cancelling.size() == 2U && cancelling[0].find(R"("id":"p-1","result":{"outcome":{"outcome":"cancelled"}})") != std::string::npos
				   && cancelling[1].find(R"("method":"session/cancel","params":{"sessionId":"s-1"})") != std::string::npos,
			   "Stop answers a pending permission request cancelled, then sends one session/cancel");
		expect(writes(stopped.begin_acp_cancel()).empty(), "and only once");
		auto settled = stopped.push(R"({"jsonrpc":"2.0","id":2,"result":{"stopReason":"cancelled"}})"
									"\n");
		expect(settled && stopped.acp_cancel_settled() && stopped.turn_complete() && !stopped.answered(), "the prompt settles as cancelled, cooperatively");
	}

	/// [[BPR-2426]], AC01. Check's session: `initialize`, `session/new`,
	/// `session/close` when advertised, and never a prompt; the options it
	/// reports are its catalog.
	void test_session_check()
	{
		const auto check = [] {
			auto decoded = application::agent_protocol_decoder{ core::agent_protocol::antigravity_acp, true, application::agent_launch_purpose::session_check };
			decoded.plan_acp_turn({ .WorkingDirectory = "/tmp/bpr-writing-1", .Qualification = qualified() });
			return decoded;
		};
		constexpr auto closing = std::string_view{ R"({"jsonrpc":"2.0","id":0,"result":{"protocolVersion":1,"agentCapabilities":{"loadSession":true,"sessionCapabilities":{"resume":{},"close":{}}},"agentInfo":{"version":"1.5.20"}}})"
												   "\n" };
		auto           decoded = check();
		auto           first   = decoded.push(closing);
		expect(first && writes(*first).size() == 1U && writes(*first).front().find(R"("method":"session/new","params":{"cwd":"/tmp/bpr-writing-1","mcpServers":[]})") != std::string::npos,
			   "a check opens a new session in its own empty folder, naming no MCP server");
		auto offered = decoded.push(R"({"jsonrpc":"2.0","id":1,"result":{"sessionId":"s-7","configOptions":[{"id":"model","category":"model","currentValue":"gemini-pro","options":[{"value":"gemini-pro","name":"Gemini Pro"},{"value":"gemini-flash","name":"Gemini Flash"}]},{"id":"thought_level","category":"thought_level","currentValue":"high","options":[{"value":"low","name":"Low"},{"value":"high","name":"High"}]}]}})"
									"\n");
		expect(offered && offered->size() == 2U && offered->front().Kind == agent_protocol_event_kind::model_catalog && offered->front().Text.find("configOptions") != std::string::npos,
			   "the session's options are the catalog, and no handle is kept");
		const auto closed = writes(*offered);
		expect(closed.size() == 1U && closed.front().find(R"("method":"session/close","params":{"sessionId":"s-7"})") != std::string::npos && closed.front().find("session/prompt") == std::string::npos,
			   "then the session is closed; no prompt is written");
		expect(!decoded.turn_complete(), "the check waits for the close to answer");
		const auto id     = closed.front().substr(closed.front().find("\"id\":") + 5U, closed.front().find(",\"method\"") - closed.front().find("\"id\":") - 5U);
		auto       answer = decoded.push(R"({"jsonrpc":"2.0","id":)" + id + R"(,"result":{}})" + "\n");
		expect(answer && answer->empty() && decoded.turn_complete(), "and settles once it has");

		auto open = check();
		static_cast<void>(open.push(R"({"jsonrpc":"2.0","id":0,"result":{"protocolVersion":1,"agentCapabilities":{"sessionCapabilities":{}},"agentInfo":{"version":"1.5.20"}}})"
									"\n"));
		auto kept = open.push(R"({"jsonrpc":"2.0","id":1,"result":{"sessionId":"s-8"}})"
							  "\n");
		expect(kept && writes(*kept).empty() && open.turn_complete(), "an agent that cannot close a session is left to the process's end, and nothing else is written");

		auto refused = check();
		static_cast<void>(refused.push(closing));
		auto signedOut = refused.push(R"({"jsonrpc":"2.0","id":1,"error":{"code":-32000,"message":"Authentication required"}})"
									  "\n");
		expect(!signedOut && signedOut.error() == application::agent_protocol_failure::not_signed_in, "a signed-out check is a sign-in failure");
		auto other = check();
		static_cast<void>(other.push(closing));
		auto failing = other.push(R"({"jsonrpc":"2.0","id":1,"error":{"code":-32603,"message":"Internal error"}})"
								  "\n");
		expect(!failing && failing.error() == application::agent_protocol_failure::remote_failed, "any other refusal is a protocol error");

		// What the catalog holds.
		auto run         = application::agent_run_result{ .Outcome = application::agent_run_outcome::success };
		run.ModelCatalog = offered->front().Text;
		const auto said  = application::decode_antigravity_session_catalog(run);
		expect(said.Models.size() == 2U && said.Models[0].Model == "gemini-pro" && said.Models[0].DisplayName == "Gemini Pro" && said.Models[0].IsDefault
				   && said.Models[0].Efforts == std::vector<std::string>{ "low", "high" } && !said.Models[1].IsDefault && said.Models[1].Efforts.empty(),
			   "each model by value and name; the current one is the default and carries the levels its session offers");
		expect(said.Efforts == std::vector<std::string>{ "low", "high" }, "and those levels are the catalog's");
		run.Outcome = application::agent_run_outcome::protocol_failure;
		expect(application::decode_antigravity_session_catalog(run) == application::agent_harness_catalog{ }, "a check that failed offers nothing");
		const auto profiles = core::built_in_agent_profiles();
		const auto launch   = application::build_antigravity_session_check_launch(*std::ranges::find(profiles, core::antigravity_acp_profile_id, &core::agent_profile::Id), "/opt/agy", { "--flag" }, [](const std::string&) { return std::optional<std::string>{ }; });
		expect(launch.Protocol == core::agent_protocol::antigravity_acp && launch.Purpose == application::agent_launch_purpose::session_check && launch.WritingOnly
				   && launch.Arguments == std::vector<std::string>{ "--flag", "acp" } && launch.Input.find(R"("method":"initialize")") != std::string::npos
				   && launch.Input.find(R"("terminal":false)") != std::string::npos && launch.DeferredContext.empty(),
			   "the launch: agy acp after its fixed arguments, offering no filesystem or terminal, with no context");
	}

	/// [[BPR-2427]]. Only a qualified runtime gets a session.
	void test_qualification()
	{
		auto unrecorded = decoder();
		auto refused    = unrecorded.push(R"({"jsonrpc":"2.0","id":0,"result":{"protocolVersion":1,"agentCapabilities":{"loadSession":true},"agentInfo":{"version":"1.5.21"}}})"
										  "\n");
		expect(!refused && refused.error() == application::agent_protocol_failure::unsupported_version && unrecorded.refusal_reason().find("Antigravity CLI 1.5.21 is not a version") != std::string::npos
				   && unrecorded.refusal_reason().find("nothing was sent") != std::string::npos,
			   "a version the record does not name opens no session, said by its version");
		auto unnamed = decoder();
		auto silent  = unnamed.push(R"({"jsonrpc":"2.0","id":0,"result":{"protocolVersion":1,"agentCapabilities":{}}})"
									"\n");
		expect(!silent && silent.error() == application::agent_protocol_failure::unsupported_version, "a runtime that reports no version is not one a record names");
		auto bare = application::agent_protocol_decoder{ core::agent_protocol::antigravity_acp };
		bare.plan_acp_turn({ .WorkingDirectory = "/work/space", .Prompt = "Review this." });
		auto none = bare.push(initialized);
		expect(!none && none.error() == application::agent_protocol_failure::unsupported_version, "a launch under no record opens no session");

		const auto profiles = core::built_in_agent_profiles();
		auto       launch   = application::build_antigravity_session_check_launch(*std::ranges::find(profiles, core::antigravity_acp_profile_id, &core::agent_profile::Id), "/opt/agy", { "--flag" }, [](const std::string&) { return std::optional<std::string>{ }; });
		expect(application::apply_antigravity_qualification(launch, qualified()) && launch.Arguments == std::vector<std::string>{ "--flag", "acp", "--fixture-no-customizations" } && launch.Qualification == qualified(),
			   "a record's launch arguments follow acp, and the launch carries the record");
		auto invalid     = qualified();
		invalid.Versions = { };
		auto other       = launch;
		expect(!application::apply_antigravity_qualification(other, invalid) && other == launch, "an invalid record is not applied");
		auto claude     = application::agent_launch_request{ };
		claude.Protocol = core::agent_protocol::claude_stream_json;
		expect(!application::apply_antigravity_qualification(claude, qualified()) && !claude.Qualification, "nor to another agent's launch");

		// [[BPR-2429]]. A record naming BetterPullReview's own folder.
		auto owned              = qualified();
		owned.OwnSettingsFolder = true;
		auto fresh              = application::build_antigravity_session_check_launch(*std::ranges::find(profiles, core::antigravity_acp_profile_id, &core::agent_profile::Id), "/opt/agy", { }, [](const std::string&) { return std::optional<std::string>{ }; });
		auto unset              = fresh;
		expect(!application::apply_antigravity_qualification(unset, owned) && unset == fresh, "a record naming a folder starts nothing without one");
		expect(!application::apply_antigravity_qualification(unset, owned, "relative/antigravity-v1") && unset == fresh, "nor with a relative one");
		expect(application::apply_antigravity_qualification(fresh, owned, "/data/My Profile/antigravity-v1")
				   && fresh.Arguments == std::vector<std::string>{ "acp", "--gemini-dir=/data/My Profile/antigravity-v1", "--fixture-no-customizations" },
			   "the host's folder is named first after acp, one argument with its space");
	}

	/// [[BPR-2429]]. The host writes BetterPullReview's settings before a launch.
	void test_settings_folder()
	{
		const auto root = std::filesystem::temp_directory_path() / ("bpr-antigravity-settings-" + std::to_string(std::random_device{ }()));
		std::filesystem::remove_all(root);
		const auto folder = application::antigravity_settings_folder_of(root / "Profile Data");
		expect(folder == root / "Profile Data" / "antigravity-v1" && application::antigravity_settings_folder_of({ }).empty(), "the folder is in the profile folder");
		const auto file      = folder / "antigravity-cli" / "settings.json";
		const auto agentFile = folder / "config" / "agents" / "bpr-review" / "agent.md";
		const auto read      = [](const std::filesystem::path& aPath) {
			auto in = std::ifstream{ aPath, std::ios::binary };
			return std::string{ std::istreambuf_iterator<char>{ in }, std::istreambuf_iterator<char>{ } };
		};
		expect(application::prepare_antigravity_settings_folder(folder) && read(file) == core::antigravity_settings_document() && read(agentFile) == core::antigravity_review_agent_document(),
			   "the folder is made and the settings and review agent are written");
		{
			auto out = std::ofstream{ file, std::ios::binary | std::ios::trunc };
			out << R"({"toolPermission": "always-proceed"})";
		}
		{
			auto out = std::ofstream{ agentFile, std::ios::binary | std::ios::trunc };
			out << "---\nname: bpr-review\ntools:\n  - search_web\n---\n";
		}
		expect(application::prepare_antigravity_settings_folder(folder) && read(file) == core::antigravity_settings_document() && read(agentFile) == core::antigravity_review_agent_document(),
			   "whatever was there is replaced before the next start");
#if !defined(_WIN32)
		const auto perms = std::filesystem::status(folder).permissions();
		expect((perms & (std::filesystem::perms::group_all | std::filesystem::perms::others_all)) == std::filesystem::perms::none, "the folder is the owner's only");
#endif
		expect(!std::filesystem::exists(file.parent_path() / "settings.json.bpr-partial") && !std::filesystem::exists(agentFile.parent_path() / "agent.md.bpr-partial"), "no partial file is left");
		expect(!application::prepare_antigravity_settings_folder("relative/antigravity-v1"), "a relative folder is refused");
#if !defined(_WIN32)
		std::filesystem::create_directories(root / "elsewhere");
		std::filesystem::create_directory_symlink(root / "elsewhere", root / "linked");
		expect(!application::prepare_antigravity_settings_folder(root / "linked"), "a linked folder is refused");
		const auto linkedAgent = root / "linked-agent-parent";
		std::filesystem::create_directories(linkedAgent);
		std::filesystem::create_directory_symlink(root / "elsewhere", linkedAgent / "config");
		expect(!application::prepare_antigravity_settings_folder(linkedAgent), "a linked config folder inside it is refused");
#endif
		std::filesystem::remove_all(root);
	}

	/// [[BPR-2427]]. Every permission request is refused, after correlating it.
	void test_permission_correlation()
	{
		const auto turn = [] {
			auto decoded = decoder();
			static_cast<void>(decoded.push(initialized));
			static_cast<void>(decoded.push(opened));
			decoded.acp_written("prompt");
			return decoded;
		};
		const auto activity = [](const std::vector<application::agent_protocol_event>& aEvents) {
			auto said = std::string{ };
			for (const auto& event : aEvents) {
				if (event.Kind == agent_protocol_event_kind::harness_warning) {
					said += event.Text;
				}
			}
			return said;
		};
		constexpr auto reject = std::string_view{ R"([{"optionId":"ok","kind":"allow_always"},{"optionId":"no","kind":"reject_once"}])" };

		auto other = turn();
		auto stale = other.push(R"({"jsonrpc":"2.0","id":5,"method":"session/request_permission","params":{"sessionId":"s-0","toolCall":{"toolCallId":"e-1","title":"Edit a.cpp"},"options":)" + std::string{ reject } + "}}\n");
		expect(stale && writes(*stale).size() == 1U && writes(*stale).front().find(R"("id":5,"result":{"outcome":{"outcome":"selected","optionId":"no"}})") != std::string::npos
				   && activity(*stale).find("Refused: Edit a.cpp (not this turn's)") != std::string::npos,
			   "another session's request is refused with reject_once, and the activity says so");
		auto later = turn();
		static_cast<void>(later.push(R"({"jsonrpc":"2.0","id":2,"result":{"stopReason":"end_turn"}})"
									 "\n"));
		auto settled = later.push(R"({"jsonrpc":"2.0","id":6,"method":"session/request_permission","params":{"sessionId":"s-1","toolCall":{"toolCallId":"e-2","title":"Run make"},"options":)" + std::string{ reject } + "}}\n");
		expect(settled && writes(*settled).front().find(R"("optionId":"no")") != std::string::npos && activity(*settled).find("(not this turn's)") != std::string::npos,
			   "one after the prompt settled is stale, and refused");
		auto shapeless = turn();
		auto malformed = shapeless.push(R"({"jsonrpc":"2.0","id":7,"method":"session/request_permission","params":{"sessionId":"s-1","options":)" + std::string{ reject } + "}}\n");
		expect(malformed && writes(*malformed).front().find(R"("optionId":"no")") != std::string::npos && activity(*malformed).find("a malformed permission request") != std::string::npos,
			   "one with no tool call is malformed, and refused with the offered reject_once");
		auto inTurn = turn();
		auto asked  = inTurn.push(R"({"jsonrpc":"2.0","id":8,"method":"session/request_permission","params":{"sessionId":"s-1","toolCall":{"toolCallId":"e-3","title":"Fetch https://example.com/","kind":"fetch"},"options":)" + std::string{ reject } + "}}\n");
		expect(asked && writes(*asked).front().find(R"("optionId":"no")") != std::string::npos && writes(*asked).front().find(R"("optionId":"ok")") == std::string::npos
				   && activity(*asked) == "Refused: Fetch https://example.com/",
			   "the turn's own request is refused too, though the agent offered allow_always: nothing is granted");
		auto unrefusable = turn();
		auto retired     = unrefusable.push(R"({"jsonrpc":"2.0","id":9,"method":"session/request_permission","params":{"sessionId":"s-0","toolCall":{"toolCallId":"e-4","title":"Write b.cpp"},"options":[{"optionId":"ok","kind":"allow_once"}]}})"
											"\n");
		expect(!retired && retired.error() == application::agent_protocol_failure::tool_refused && unrefusable.refusal_reason().find("offered no way to refuse it") != std::string::npos,
			   "with no way to refuse, even a stale request ends the turn and retires the connection");
		auto unanswerable = turn();
		auto noIdentity   = unanswerable.push(R"({"jsonrpc":"2.0","id":{"x":1},"method":"session/request_permission","params":{}})"
											  "\n");
		expect(!noIdentity && noIdentity.error() == application::agent_protocol_failure::malformed_frame, "a request that cannot be answered retires the connection");
		auto tooling = turn();
		auto fs      = tooling.push(R"({"jsonrpc":"2.0","id":10,"method":"fs/write_text_file","params":{"sessionId":"s-1","path":"/etc/x","content":"y"}})"
									"\n");
		expect(fs && writes(*fs).front().find(R"("id":10,"error":{"code":-32601)") != std::string::npos && activity(*fs) == "Refused: fs/write_text_file",
			   "a filesystem or terminal request, never offered, is refused in the activity");
	}
	/// RFC-BPR-0131 amendment of 2026-11-29 ([[BPR-2429]]). Antigravity 1.5.20
	/// ends its own turn when a request is refused and reports end_turn with
	/// no answer: the turn stops with the reason said.
	void test_turn_ended_by_a_refusal()
	{
		const auto turn = [] {
			auto decoded = decoder();
			static_cast<void>(decoded.push(initialized));
			static_cast<void>(decoded.push(opened));
			decoded.acp_written("prompt");
			return decoded;
		};
		const auto ask  = std::string{ R"({"jsonrpc":"2.0","id":8,"method":"session/request_permission","params":{"sessionId":"s-1","toolCall":{"toolCallId":"e-3","title":"File NEW.txt","kind":"edit"},"options":[{"optionId":"no","kind":"reject_once"}]}})"
									   "\n" };
		const auto text = [](const std::string_view aWords) {
			return std::string{ R"({"jsonrpc":"2.0","method":"session/update","params":{"sessionId":"s-1","update":{"sessionUpdate":"agent_message_chunk","content":{"type":"text","text":")" } + std::string{ aWords } + "\"}}}}\n";
		};
		constexpr auto ended = std::string_view{ R"({"jsonrpc":"2.0","id":2,"result":{"stopReason":"end_turn"}})"
												 "\n" };

		auto silent = turn();
		expect(silent.push(ask).has_value(), "the request is refused");
		auto stopped = silent.push(ended);
		expect(!stopped && stopped.error() == application::agent_protocol_failure::tool_refused
				   && silent.refusal_reason().starts_with("Stopped: Antigravity tried an action this review doesn't allow"),
			   "no answer after a refusal stops the turn with its reason");

		auto blank = turn();
		static_cast<void>(blank.push(text("\\n")));
		static_cast<void>(blank.push(ask));
		auto onlySpace = blank.push(ended);
		expect(!onlySpace && onlySpace.error() == application::agent_protocol_failure::tool_refused, "white space is no answer");

		auto partial = turn();
		static_cast<void>(partial.push(text("The change is in renderFrame.")));
		static_cast<void>(partial.push(ask));
		auto kept = partial.push(ended);
		expect(kept && std::ranges::any_of(*kept, [](const application::agent_protocol_event& aEvent) {
				   return aEvent.Kind == agent_protocol_event_kind::harness_warning && aEvent.Text.find("may be incomplete") != std::string::npos;
			   }),
			   "an answer cut short by a refusal is kept, with a note");

		auto plain = turn();
		auto empty = plain.push(ended);
		expect(empty && std::ranges::none_of(*empty, [](const application::agent_protocol_event& aEvent) { return aEvent.Kind == agent_protocol_event_kind::harness_warning; }),
			   "with no refusal, an empty end is the agent's own");

		auto stale = turn();
		static_cast<void>(stale.push(R"({"jsonrpc":"2.0","id":5,"method":"session/request_permission","params":{"sessionId":"s-0","toolCall":{"toolCallId":"e-1","title":"Edit a.cpp"},"options":[{"optionId":"no","kind":"reject_once"}]}})"
									 "\n"));
		expect(stale.push(ended).has_value(), "another session's refused request does not stop this turn");
	}

	/// RFC-BPR-0132 ([[BPR-2437]]). An ACP search_web tool call surfaces its
	/// query from `rawInput.query` in both doing activity and tool_activity.
	void test_search_web_query_activity()
	{
		auto decoded = decoder();
		decoded.report_activity(true);
		expect(decoded.push(initialized).has_value() && decoded.push(opened).has_value(), "session opens");
		decoded.acp_written("prompt");
		const auto events = decoded.push(R"({"jsonrpc":"2.0","method":"session/update","params":{"sessionId":"s-1","update":{"sessionUpdate":"tool_call","toolCallId":"ws-1","title":"search_web","kind":"search","rawInput":{"query":"RFC 9110 caching"}}}})"
										 "\n");
		expect(events.has_value()
				   && std::ranges::any_of(*events, [](const application::agent_protocol_event& aEvent) {
						  return aEvent.Kind == agent_protocol_event_kind::activity && aEvent.Activity && aEvent.Activity->Doing == core::agent_doing::searching
							  && aEvent.Activity->Subject.find("RFC 9110 caching") != std::string::npos;
					  })
				   && std::ranges::any_of(*events, [](const application::agent_protocol_event& aEvent) {
						  return aEvent.Kind == agent_protocol_event_kind::tool_activity && aEvent.Text.find("RFC 9110 caching") != std::string::npos;
					  }),
			   "search_web tool_call carries rawInput.query in doing and tool_activity");
	}

	/// RFC-BPR-0134 AC18 ([[BPR-2488]]). The check at each start: after the
	/// session opens and before the prompt, on the start log's booleans and
	/// the mode the session reported; nothing more is written when it fails.
	void test_start_check()
	{
		auto owned              = qualified();
		owned.OwnSettingsFolder = true;
		owned.LaunchArguments   = { "--sandbox", "--agent=bpr-review" };
		const auto started      = [&owned](const core::antigravity_start_log_facts aLog, const std::string_view aOpened) {
			auto decoded = application::agent_protocol_decoder{ core::agent_protocol::antigravity_acp };
			decoded.expect_response(2U);
			decoded.plan_acp_turn({ .WorkingDirectory = "/work/space", .Prompt = "Review this.", .Wanted = { }, .Qualification = owned });
			auto reads = std::make_shared<int>(0);
			decoded.plan_acp_start_check([aLog, reads] {
				++*reads;
				return aLog;
			});
			static_cast<void>(decoded.push(initialized));
			expect(*reads == 0, "the log is read only once the session opened");
			auto events = decoded.push(aOpened);
			expect(*reads == 1, "and read once");
			return std::pair{ std::move(decoded), std::move(events) };
		};
		const auto good = core::antigravity_start_log_facts{ .Written = true, .AgentLoaded = true };
		{
			auto [decoded, events] = started(good, opened);
			expect(events && writes(*events).size() == 1U && events->back().Item == "prompt" && !decoded.acp_start_refusal(), "a start that says what was set up goes on to its prompt");
		}
		const auto refusedWith = [&started](const core::antigravity_start_log_facts aLog, const std::string_view aOpened, const core::antigravity_start_refusal aExpected, const std::string_view aWords) {
			auto [decoded, events] = started(aLog, aOpened);
			expect(!events && events.error() == application::agent_protocol_failure::start_refused && decoded.acp_start_refusal() == aExpected && decoded.refusal_reason().starts_with(aWords),
				   "the start is refused with the fact named: " + std::string{ aWords });
		};
		refusedWith({ }, opened, core::antigravity_start_refusal::folder_not_used, "Antigravity did not use BetterPullReview's settings folder");
		refusedWith({ .Written = true, .FolderFellBack = true, .AgentLoaded = true }, opened, core::antigravity_start_refusal::folder_not_used, "Antigravity did not use BetterPullReview's settings folder");
		refusedWith({ .Written = true, .SettingsNotLoaded = true, .AgentLoaded = true }, opened, core::antigravity_start_refusal::settings_not_loaded, "Antigravity did not load BetterPullReview's settings");
		refusedWith({ .Written = true, .AgentLoaded = true, .AgentFellBack = true }, opened, core::antigravity_start_refusal::agent_not_loaded, "Antigravity did not load BetterPullReview's review agent");
		constexpr auto inAuto = std::string_view{ R"({"jsonrpc":"2.0","id":1,"result":{"sessionId":"s-1","configOptions":[{"id":"mode","category":"mode","currentValue":"auto","options":[{"value":"default","name":"Default"},{"value":"auto","name":"Auto"}]}]}})"
												  "\n" };
		refusedWith(good, inAuto, core::antigravity_start_refusal::auto_mode, "Antigravity started in a mode that approves on its own");
		// No reader planned: a record naming the folder finds no log.
		auto bare = application::agent_protocol_decoder{ core::agent_protocol::antigravity_acp };
		bare.plan_acp_turn({ .WorkingDirectory = "/work/space", .Prompt = "Review this.", .Wanted = { }, .Qualification = owned });
		static_cast<void>(bare.push(initialized));
		const auto none = bare.push(opened);
		expect(!none && none.error() == application::agent_protocol_failure::start_refused, "with no reader, nothing is sent");
		expect(application::name(application::agent_protocol_failure::start_refused) == "start_refused", "the failure has its stable name");
	}

	/// RFC-BPR-0134 AC18 ([[BPR-2488]]). The host's reader: the start logs in
	/// the folder written since the launch began, bounded, booleans only.
	void test_start_log_reader()
	{
		const auto root = std::filesystem::temp_directory_path() / ("bpr-antigravity-start-log-" + std::to_string(std::random_device{ }()));
		std::filesystem::remove_all(root);
		const auto folder = root / "antigravity-v1";
		expect(!application::antigravity_launch_began(folder), "no settings: no time the launch began");
		expect(application::prepare_antigravity_settings_folder(folder), "the folder is prepared");
		const auto since = application::antigravity_launch_began(folder);
		expect(since.has_value(), "the settings' writing is when the launch began");
		expect(application::read_antigravity_start_log(folder, *since) == core::antigravity_start_log_facts{ }, "no log: nothing written");
		const auto logs = folder / "antigravity-cli" / "log";
		std::filesystem::create_directories(logs);
		const auto write = [&logs](const std::string& aName, const std::string_view aText) {
			auto out = std::ofstream{ logs / aName, std::ios::binary | std::ios::trunc };
			out << aText;
		};
		write("acp-server-1.log", "I signed in as someone@example.invalid\nI Loaded CLI settings\nI Loaded custom agent bpr-review agentScript=true\n");
		write("other.txt", "Failed to load CLI settings\n");
		auto facts = application::read_antigravity_start_log(folder, *since);
		expect(facts == core::antigravity_start_log_facts{ .Written = true, .AgentLoaded = true }, "a good start log reads as one; another file is not a start log");
		write("acp-server-2.log", "W Custom agent bpr-review not found, falling back to default\n");
		facts = application::read_antigravity_start_log(folder, *since);
		expect(facts.AgentFellBack && !facts.FolderFellBack, "an agent's fall back is not the folder's");
		write("acp-server-3.log", "W Failed to resolve GeminiDir, falling back to default\nE Failed to load CLI settings\n");
		facts = application::read_antigravity_start_log(folder, *since);
		expect(facts.FolderFellBack && facts.SettingsNotLoaded, "the folder's fall back and settings that did not load");
		// A log from before the launch began is not read.
		const auto old = root / "old";
		std::filesystem::create_directories(old / "antigravity-cli" / "log");
		{
			auto out = std::ofstream{ old / "antigravity-cli" / "log" / "acp-server-0.log" };
			out << "E Failed to load CLI settings\n";
		}
		std::filesystem::last_write_time(old / "antigravity-cli" / "log" / "acp-server-0.log", *since - std::chrono::hours{ 1 });
		expect(application::read_antigravity_start_log(old, *since) == core::antigravity_start_log_facts{ }, "a log older than the launch is not this start's");
#if !defined(_WIN32)
		const auto linked = root / "linked";
		std::filesystem::create_directories(linked / "antigravity-cli" / "log");
		std::filesystem::create_symlink(logs / "acp-server-1.log", linked / "antigravity-cli" / "log" / "acp-server-9.log");
		expect(!application::read_antigravity_start_log(linked, *since).Written, "a linked log is not followed");
#endif
		// The observer waits, bounded, for a log that has not settled.
		auto record              = qualified();
		record.OwnSettingsFolder = true;
		record.LaunchArguments   = { "--agent=bpr-review" };
		const auto empty         = root / "empty";
		std::filesystem::create_directories(empty);
		const auto before   = std::chrono::steady_clock::now();
		const auto observed = application::observe_antigravity_start_log(empty, *since, record, std::chrono::milliseconds{ 200 });
		expect(!observed.Written && std::chrono::steady_clock::now() - before >= std::chrono::milliseconds{ 200 }, "a log never written is waited for, to the bound");
		const auto quick = std::chrono::steady_clock::now();
		expect(application::observe_antigravity_start_log(folder, *since, record, std::chrono::seconds{ 10 }).FolderFellBack && std::chrono::steady_clock::now() - quick < std::chrono::seconds{ 5 },
			   "a stated fall back answers at once");
		std::filesystem::remove_all(root);
	}
} // namespace

auto main() -> int
{
	test_a_fresh_turn();
	test_settling_and_staleness();
	test_reopening();
	test_sign_in_and_stop();
	test_session_check();
	test_qualification();
	test_settings_folder();
	test_permission_correlation();
	test_turn_ended_by_a_refusal();
	test_search_web_query_activity();
	test_start_check();
	test_start_log_reader();
	std::cout << "antigravity-acp-decoder-tests:pass\n";
	return EXIT_SUCCESS;
}
