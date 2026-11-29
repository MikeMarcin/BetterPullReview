/// \file
/// \brief RFC-BPR-0131 ([[BPR-2424]], [[BPR-2425]]). The Antigravity ACP
/// decoder on its own frames: the requests it writes and in what order (no
/// MCP server, the handle before the prompt, resume or load by the exact
/// handle and never a new session for one), the responses it correlates,
/// load replay kept out of the turn under a bound of its own, a stale
/// session's update, a sign-in failure, and what Stop writes for a pending
/// permission request.

#include "bpr/application/agent_launch.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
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

	[[nodiscard]] auto decoder(const std::string& aHandle = { }) -> application::agent_protocol_decoder
	{
		auto decoded = application::agent_protocol_decoder{ core::agent_protocol::antigravity_acp };
		decoded.expect_native_handle(aHandle);
		decoded.expect_response(2U);
		decoded.plan_acp_turn({ .WorkingDirectory = "/work/space", .Prompt = "Review this.", .Wanted = { } });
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
	constexpr auto loadOnly    = std::string_view{ R"({"jsonrpc":"2.0","id":0,"result":{"protocolVersion":1,"agentCapabilities":{"loadSession":true}}})"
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
		expect(!later && later.error() == application::agent_protocol_failure::remote_failed && version.refusal_reason().find("version of ACP") != std::string::npos, "another ACP version is refused, said");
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
		auto cant = none.push(R"({"jsonrpc":"2.0","id":0,"result":{"protocolVersion":1,"agentCapabilities":{}}})"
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
} // namespace

auto main() -> int
{
	test_a_fresh_turn();
	test_settling_and_staleness();
	test_reopening();
	test_sign_in_and_stop();
	std::cout << "antigravity-acp-decoder-tests:pass\n";
	return EXIT_SUCCESS;
}
