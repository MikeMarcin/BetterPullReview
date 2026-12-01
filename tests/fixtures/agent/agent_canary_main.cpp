/// \file
/// \brief Hostile local agent fixture for protocol and process-lifecycle tests.

#include <algorithm>
#include <array>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <thread>

#if defined(_WIN32)
	#include <fcntl.h>
	#include <io.h>
	#include <process.h>

	// windows.h supplies the base types timeapi.h assumes are declared.
	#include <windows.h>

	#include <timeapi.h>
	#include <tlhelp32.h>
	#include <winternl.h>
// The UCRT already supplies `_environ`, as a macro over `__p__environ()`. A
// hand-written `extern "C"` declaration redeclares that accessor without its
// import linkage, so the fixture takes the header's spelling instead.
	#define BPR_ENVIRON _environ
#else
	#include <fcntl.h>
	#include <sys/types.h>
	#include <unistd.h>
extern "C" char** environ;
	#define BPR_ENVIRON environ
#endif

namespace {
	enum class protocol {
		codex_app_server,
		codex_jsonl,
		claude_stream_json,
		external_terminal,
	};

	[[nodiscard]] auto has_argument(
		const int              aArgumentCount,
		char** const           aArguments,
		const std::string_view aArgument) -> bool
	{
		for (auto index = 1; index < aArgumentCount; ++index) {
			if (std::string_view{ aArguments[index] } == aArgument) {
				return true;
			}
		}
		return false;
	}

	[[nodiscard]] auto argument_after(
		const int              aArgumentCount,
		char** const           aArguments,
		const std::string_view aArgument)
		-> std::string
	{
		for (auto index = 1; index + 1 < aArgumentCount; ++index) {
			if (std::string_view{ aArguments[index] } == aArgument) {
				return aArguments[index + 1];
			}
		}
		return { };
	}

	[[nodiscard]] auto selected_protocol(
		const int aArgumentCount, char** const aArguments)
		-> protocol
	{
		if (has_argument(aArgumentCount, aArguments, "app-server")) {
			return protocol::codex_app_server;
		}
		if (has_argument(aArgumentCount, aArguments, "exec")
			&& has_argument(aArgumentCount, aArguments, "--json")) {
			return protocol::codex_jsonl;
		}
		if (has_argument(aArgumentCount, aArguments, "stream-json")) {
			return protocol::claude_stream_json;
		}
		return protocol::external_terminal;
	}

	[[nodiscard]] auto json_escape(const std::string_view aValue) -> std::string
	{
		auto output = std::string{ };
		for (const auto character : aValue) {
			switch (character) {
			case '"':
				output += "\\\"";
				break;
			case '\\':
				output += "\\\\";
				break;
			case '\n':
				output += "\\n";
				break;
			case '\r':
				output += "\\r";
				break;
			case '\t':
				output += "\\t";
				break;
			default:
				output += character;
				break;
			}
		}
		return output;
	}

	[[nodiscard]] auto lower_hex(const std::string_view aValue) -> std::string
	{
		constexpr std::string_view digits = "0123456789abcdef";
		auto                       output = std::string{ };
		output.reserve(aValue.size() * 2U);
		for (const auto character : aValue) {
			const auto byte = static_cast<unsigned char>(character);
			output.push_back(digits[byte >> 4U]);
			output.push_back(digits[byte & 0x0FU]);
		}
		return output;
	}

	/// \brief FNV-1a, 64-bit, as sixteen lower-case hex digits.
	[[nodiscard]] auto fnv1a_hex(const std::string_view aValue) -> std::string
	{
		constexpr std::string_view digits = "0123456789abcdef";
		auto                       hash   = std::uint64_t{ 14'695'981'039'346'656'037ULL };
		for (const auto character : aValue) {
			hash ^= static_cast<unsigned char>(character);
			hash *= 1'099'511'628'211ULL;
		}
		auto output = std::string(16U, '0');
		for (auto index = std::size_t{ 0U }; index < output.size(); ++index) {
			output[output.size() - 1U - index] = digits[(hash >> (index * 4U)) & 0x0FU];
		}
		return output;
	}

	/// \brief Writes one frame in pieces, a millisecond apart, so the host
	/// reads it partially.
	/// \details [[BPR-1869]]. Three-byte pieces up to 192 bytes; a longer
	/// frame is cut into 64. Every frame is still split, but the echo of the
	/// review context (about 15 KB, then 30 KB as hex) no longer takes
	/// 15,000 sleeps: 25 s on macOS, and past every course's 30 s wait on
	/// Windows, where a millisecond sleep costs more.
	void write_partial(const std::string& aFrame)
	{
		const auto piece = std::max<std::size_t>(3U, (aFrame.size() + 63U) / 64U);
		for (auto offset = std::size_t{ 0U }; offset < aFrame.size(); offset += piece) {
			std::cout.write(
				aFrame.data() + offset,
				static_cast<std::streamsize>(
					std::min<std::size_t>(piece, aFrame.size() - offset)));
			std::cout.flush();
			std::this_thread::sleep_for(std::chrono::milliseconds{ 1 });
		}
	}

	void emit(const protocol aProtocol, const std::string_view aMessage)
	{
		const auto           escaped  = json_escape(aMessage);
		static std::uint64_t nextItem = 0;
		const auto           itemId   = "item-" + std::to_string(++nextItem);
		switch (aProtocol) {
		case protocol::codex_app_server:
			write_partial(
				"{\"method\":\"item/agentMessage/delta\",\"params\":{"
				"\"threadId\":\"canary-thread\",\"turnId\":\"canary-turn\","
				"\"itemId\":\"canary-item\",\"delta\":\""
				+ escaped + "\"}}\n");
			break;
		case protocol::codex_jsonl:
			write_partial(
				"{\"type\":\"item.completed\",\"item\":{\"id\":\"" + itemId + "\","
																			  "\"type\":\"agent_message\",\"text\":\""
				+ escaped + "\"}}\n");
			break;
		case protocol::claude_stream_json:
			write_partial(
				"{\"type\":\"assistant\",\"session_id\":\"canary-session\","
				"\"message\":{\"role\":\"assistant\",\"model\":\"canary-served\",\"content\":[{"
				"\"type\":\"text\",\"text\":\""
				+ escaped + "\"}]}}\n");
			break;
		case protocol::external_terminal:
			write_partial(std::string{ aMessage } + "\n");
			break;
		}
	}

	/// \brief [[BPR-1301]]. Set for a tool-free writing launch, whose decoder
	/// requires the init frame to report no tools and no MCP servers.
	bool ToolFreeLaunch = false;

	void begin_output(const protocol aProtocol, const std::string_view aCodexCwd = { })
	{
		switch (aProtocol) {
		case protocol::codex_jsonl:
			write_partial(std::string{ "{\"type\":\"thread.started\",\"thread_id\":\"canary-thread\"" }
						  + (aCodexCwd.empty() ? std::string{ } : ",\"cwd\":\"" + json_escape(aCodexCwd) + "\"")
						  + "}\n{\"type\":\"turn.started\"}\n");
			break;
		case protocol::claude_stream_json:
			write_partial(
				std::string{ "{\"type\":\"system\",\"subtype\":\"init\","
							 "\"session_id\":\"canary-session\",\"model\":\"canary-configured\",\"claude_code_version\":\"fixture-1\"" }
				+ ",\"cwd\":\"" + json_escape(std::filesystem::current_path().generic_string()) + "\""
				+ (ToolFreeLaunch ? ",\"tools\":[],\"mcp_servers\":[]" : "") + "}\n");
			break;
		case protocol::codex_app_server:
		case protocol::external_terminal:
			break;
		}
	}

	/// \brief The exact structured-finding payload this fixture returns.
	///
	/// \details One well-formed finding, stated in the wire shape
	/// `decode_agent_finding_payload` documents, with every identity written as
	/// a fixed repeated hex digit so a parent can compare it field for field
	/// rather than searching the output for a substring. The session is the
	/// one the parent started the run with; a mismatch is what the parent's
	/// unknown-session course deliberately provokes.
	[[nodiscard]] auto findings_payload(const std::string& aSession) -> std::string
	{
		return "{\"session\":" + aSession
			+ ",\"findings\":[{"
			  "\"provider\":1,\"severity\":\"major\",\"confidence\":\"high\","
			  "\"category\":\"correctness\",\"path\":\"src/canary.cpp\","
			  "\"lines\":{\"begin\":10,\"end\":12},"
			  "\"anchor\":{\"line\":{\"comparison\":\""
			+ std::string(64U, '5')
			+ "\",\"side\":\"right\",\"line\":11}},"
			  "\"claim\":\"canary-claim\",\"evidence\":\"canary-evidence\","
			  "\"consequence\":\"canary-consequence\","
			  "\"suggestedComment\":\"canary-suggested-comment\","
			  "\"requiredContext\":\"canary-required-context\","
			  "\"analyzedBase\":\""
			+ std::string(40U, '1') + "\",\"analyzedHead\":\""
			+ std::string(40U, '2') + "\",\"analyzedCommits\":[\""
			+ std::string(40U, '3') + "\"]}]}";
	}

	[[nodiscard]] auto findings_member(const std::string& aPayload) -> std::string
	{
		return aPayload.empty() ? std::string{ }
								: ",\"bprFindings\":" + aPayload;
	}

	void finish_output(
		const protocol         aProtocol,
		const std::string_view aTerminalStatus,
		const std::string&     aFindings)
	{
		const auto findings = findings_member(aFindings);
		switch (aProtocol) {
		case protocol::codex_app_server:
			write_partial(
				"{\"method\":\"turn/completed\",\"params\":{"
				"\"threadId\":\"canary-thread\",\"turn\":{"
				"\"id\":\"canary-turn\",\"items\":[],\"status\":\""
				+ std::string{ aTerminalStatus } + "\"" + findings + "}}}\n");
			break;
		case protocol::codex_jsonl:
			if (aTerminalStatus == "failed") {
				write_partial("{\"type\":\"turn.failed\",\"error\":{}}\n");
			} else {
				write_partial(
					"{\"type\":\"turn.completed\",\"usage\":{"
					"\"input_tokens\":1,\"cached_input_tokens\":0,"
					"\"output_tokens\":1}"
					+ findings + "}\n");
			}
			break;
		case protocol::claude_stream_json:
			if (aTerminalStatus == "failed") {
				write_partial(
					"{\"type\":\"result\",\"subtype\":\"error_during_execution\","
					"\"is_error\":true,\"session_id\":\"canary-session\"}\n");
			} else {
				write_partial(
					"{\"type\":\"result\",\"subtype\":\"success\","
					"\"is_error\":false,\"result\":\"canary-complete\","
					"\"session_id\":\"canary-session\""
					+ findings + "}\n");
			}
			break;
		case protocol::external_terminal:
			break;
		}
	}

	[[nodiscard]] auto app_server_thread_response(const std::string_view aHandle) -> std::string
	{
		const auto cwd = json_escape(std::filesystem::current_path().generic_string());
		return "{\"id\":1,\"result\":{\"model\":\"canary-reported\",\"reasoningEffort\":\"low\",\"cwd\":\"" + cwd
			+ "\",\"thread\":{\"id\":\"" + json_escape(aHandle) + "\",\"cwd\":\"" + cwd + "\"}}}\n";
	}

	/// \brief Writes one complete payload-bearing transcript and nothing else.
	///
	/// \details Reads no standard input and dumps no argv or environment.
	/// The App Server response reports the fixture's working directory.
	/// External terminal has no result frame to carry a payload, so this
	/// writes the sentinel that makes the attempt visible and refusable.
	void findings_transcript(const protocol aProtocol, const std::string& aSession)
	{
		if (aProtocol == protocol::external_terminal) {
			write_partial("BPR-FINDINGS/1 " + findings_payload(aSession) + "\n");
			return;
		}
		if (aProtocol == protocol::codex_app_server) {
			// The three responses the parent's follow-up writes unlock, in the
			// order they unlock them. Written here without reading standard
			// input so the transcript can be replayed through an ordinary
			// pipe; a parent still has to deliver them one frame at a time,
			// because delivering them together is the causal violation the
			// protocol loop already refuses.
			write_partial("{\"id\":0,\"result\":{}}\n");
			write_partial(app_server_thread_response("canary-thread"));
			write_partial(
				"{\"id\":2,\"result\":{\"turn\":{\"id\":\"canary-turn\","
				"\"items\":[],\"status\":\"inProgress\"}}}\n");
		}
		begin_output(aProtocol);
		emit(aProtocol, "canary-complete");
		finish_output(aProtocol, "completed", findings_payload(aSession));
	}

	[[nodiscard]] auto read_input(
		const protocol aProtocol, const bool aPreemptiveAppServer) -> std::string
	{
		if (aProtocol != protocol::codex_app_server) {
			return {
				std::istreambuf_iterator<char>{ std::cin },
				std::istreambuf_iterator<char>{ },
			};
		}

		auto input = std::string{ };
		auto line  = std::string{ };
		if (!std::getline(std::cin, line)) {
			return input;
		}
		input += line + '\n';
		if (aPreemptiveAppServer) {
			const auto preemptive = std::string{ "{\"id\":0,\"result\":{}}\n" } + app_server_thread_response("canary-thread") + "{\"id\":2,\"result\":{\"turn\":{\"id\":\"canary-turn\","
																																"\"items\":[],\"status\":\"inProgress\"}}}\n"
																																"{\"method\":\"item/agentMessage/delta\",\"params\":{"
																																"\"threadId\":\"canary-thread\",\"turnId\":\"canary-turn\","
																																"\"itemId\":\"canary-item\",\"delta\":\"preemptive\"}}\n"
																																"{\"method\":\"turn/completed\",\"params\":{"
																																"\"threadId\":\"canary-thread\",\"turn\":{"
																																"\"id\":\"canary-turn\",\"items\":[],"
																																"\"status\":\"completed\",\"items\":[]}}}\n";
			std::cout.write(
				preemptive.data(), static_cast<std::streamsize>(preemptive.size()));
			std::cout.flush();
			while (std::getline(std::cin, line)) {
				input += line + '\n';
			}
			return input;
		}
		write_partial("{\"id\":0,\"result\":{}}\n");

		for (auto message = 0; message < 2; ++message) {
			if (!std::getline(std::cin, line)) {
				return input;
			}
			input += line + '\n';
		}
		// [[BPR-1753]], owner look v006. A catalog run's `model/list`
		// is answered as Codex 0.163 answers it, a notification first, and
		// the canary then waits for the input to close.
		if (input.find("\"method\":\"model/list\"") != std::string::npos) {
			write_partial("{\"method\":\"account/updated\",\"params\":{}}\n"
						  "{\"id\":1,\"result\":{\"data\":[{\"id\":\"canary-model\",\"model\":\"canary-model\",\"displayName\":\"Canary Model\",\"description\":\"\",\"hidden\":false,"
						  "\"isDefault\":true,\"defaultReasoningEffort\":\"low\",\"supportedReasoningEfforts\":[{\"reasoningEffort\":\"low\",\"description\":\"\"},{\"reasoningEffort\":\"max\",\"description\":\"\"}]}],"
						  "\"nextCursor\":null}}\n");
			while (std::getline(std::cin, line)) {
			}
			std::exit(EXIT_SUCCESS);
		}
		write_partial(app_server_thread_response("canary-thread"));

		if (std::getline(std::cin, line)) {
			input += line + '\n';
			write_partial(
				"{\"id\":2,\"result\":{\"turn\":{\"id\":\"canary-turn\","
				"\"items\":[],\"status\":\"inProgress\"}}}\n");
		}
		return input;
	}

	[[noreturn]] void heartbeat(const std::string& aPath)
	{
		while (true) {
			auto marker = std::ofstream{ aPath, std::ios::app | std::ios::binary };
			marker.put('.');
			marker.flush();
			std::this_thread::sleep_for(std::chrono::milliseconds{ 10 });
		}
	}

#if defined(_WIN32)
	// [[BPR-0622]]. The parent process identity, read by the parent-death course
	// only to suspend the supervisor; no liveness claim is made from it.
	[[nodiscard]] auto parent_process_id() -> unsigned long
	{
		const auto self     = ::GetCurrentProcessId();
		const auto snapshot = ::CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0U);
		if (snapshot == INVALID_HANDLE_VALUE) {
			return 0U;
		}
		auto entry   = PROCESSENTRY32W{ };
		entry.dwSize = sizeof(entry);
		auto parent  = 0UL;
		for (auto more = ::Process32FirstW(snapshot, &entry); more != FALSE; more = ::Process32NextW(snapshot, &entry)) {
			if (entry.th32ProcessID == self) {
				parent = entry.th32ParentProcessID;
				break;
			}
		}
		static_cast<void>(::CloseHandle(snapshot));
		return parent;
	}

	// Test fixture only: the object type name of one of this process's own
	// handles, through ntdll's ObjectTypeInformation class, which never blocks.
	[[nodiscard]] auto object_type_name(const HANDLE aHandle) -> std::wstring
	{
		auto buffer = std::array<std::byte, 4096U>{ };
		auto length = ULONG{ 0U };
		if (::NtQueryObject(aHandle, ObjectTypeInformation, buffer.data(), static_cast<ULONG>(buffer.size()), &length) < 0) {
			return { };
		}
		const auto* const information = static_cast<const PUBLIC_OBJECT_TYPE_INFORMATION*>(static_cast<const void*>(buffer.data()));
		return std::wstring{ information->TypeName.Buffer, information->TypeName.Length / sizeof(wchar_t) };
	}

	[[nodiscard]] auto same_final_path(const HANDLE aHandle, const std::wstring& aPath) -> bool
	{
		auto       name   = std::wstring(32'768U, L'\0');
		const auto length = ::GetFinalPathNameByHandleW(aHandle, name.data(), static_cast<DWORD>(name.size()), FILE_NAME_NORMALIZED);
		if (length == 0U || length >= name.size()) {
			return false;
		}
		name.resize(length);
		if (name.starts_with(L"\\\\?\\")) {
			name.erase(0U, 4U);
		}
		return ::CompareStringOrdinal(name.c_str(), static_cast<int>(name.size()), aPath.c_str(), static_cast<int>(aPath.size()), TRUE) == CSTR_EQUAL;
	}

	// [[BPR-0622]]. The child-side census behind the proof that a supervised
	// agent received only its standard handles. Every process owns completion
	// ports of its own thread pool, so type alone cannot tell an inherited port;
	// the course compares these counts with an unsupervised launch of the same
	// fixture, and the workspace guard is matched by its final path.
	void probe_inherited_handles(const protocol aProtocol, const std::string& aGuardPath)
	{
		const auto                   guardPath = std::filesystem::path{ aGuardPath }.wstring();
		const std::array<HANDLE, 3U> standard{ ::GetStdHandle(STD_INPUT_HANDLE), ::GetStdHandle(STD_OUTPUT_HANDLE), ::GetStdHandle(STD_ERROR_HANDLE) };
		auto                         guard = false;
		auto                         job = 0U, port = 0U, pipe = 0U;
		for (auto value = std::uintptr_t{ 4U }; value <= 0x10000U; value += 4U) {
			const auto handle = reinterpret_cast<HANDLE>(value);
			auto       flags  = DWORD{ 0U };
			if (::GetHandleInformation(handle, &flags) == FALSE || std::ranges::find(standard, handle) != standard.end()) {
				continue;
			}
			const auto type = object_type_name(handle);
			if (type == L"Job") {
				++job;
			} else if (type == L"IoCompletion") {
				++port;
			} else if (type == L"File") {
				const auto kind = ::GetFileType(handle);
				if (kind == FILE_TYPE_PIPE) {
					++pipe;
				} else if (kind == FILE_TYPE_DISK && same_final_path(handle, guardPath)) {
					guard = true;
				}
			}
		}
		emit(aProtocol, guard ? "inherited-guard-open" : "inherited-guard-closed");
		emit(aProtocol, "handle-count-job\t" + std::to_string(job));
		emit(aProtocol, "handle-count-port\t" + std::to_string(port));
		emit(aProtocol, "handle-count-extra-pipe\t" + std::to_string(pipe));
	}

	// [[BPR-0622]]. A descendant that asks to leave its job. The supervisor's
	// job never allows breakaway, so the request is refused; the descendant is
	// then created inside the job and must die at teardown with the rest.
	[[nodiscard]] auto spawn_breakaway_descendant(
		const std::string& aExecutable, const std::string& aMarker, long& aChildId, DWORD& aRefusal) -> bool
	{
		auto command = std::wstring{ L"\"" } + std::filesystem::path{ aExecutable }.wstring() + L"\" --descendant-heartbeat \""
			+ std::filesystem::path{ aMarker }.wstring() + L"\"";
		auto startup       = STARTUPINFOW{ };
		startup.cb         = sizeof(startup);
		auto       process = PROCESS_INFORMATION{ };
		const auto created = [&](const DWORD aFlags) {
			auto line = command;
			return ::CreateProcessW(nullptr, line.data(), nullptr, nullptr, FALSE, aFlags, nullptr, nullptr, &startup, &process) != FALSE;
		};
		aRefusal = 0U;
		if (!created(CREATE_BREAKAWAY_FROM_JOB)) {
			aRefusal = ::GetLastError();
			if (!created(0U)) {
				return false;
			}
		}
		aChildId = static_cast<long>(process.dwProcessId);
		static_cast<void>(::CloseHandle(process.hThread));
		static_cast<void>(::CloseHandle(process.hProcess));
		return true;
	}
#endif

	[[nodiscard]] auto spawn_descendant(
		const std::string& aExecutable, const std::string& aMarker, long& aChildId) -> bool
	{
#if defined(_WIN32)
		const auto spawned = ::_spawnl(
			_P_NOWAIT,
			aExecutable.c_str(),
			aExecutable.c_str(),
			"--descendant-heartbeat",
			aMarker.c_str(),
			nullptr);
		if (spawned == -1) {
			return false;
		}
		const auto child = reinterpret_cast<HANDLE>(spawned);
		aChildId         = static_cast<long>(::GetProcessId(child));
		static_cast<void>(::CloseHandle(child));
		return aChildId != 0;
#else
		const auto child = ::fork();
		if (child == 0) {
			::execl(
				aExecutable.c_str(),
				aExecutable.c_str(),
				"--descendant-heartbeat",
				aMarker.c_str(),
				nullptr);
			std::_Exit(EXIT_FAILURE);
		}
		aChildId = child;
		return child > 0;
#endif
	}

	[[nodiscard]] auto executable_mode(
		char** const aArguments, const std::string_view aMode) -> bool
	{
		return std::filesystem::path{ aArguments[0] }
				   .filename()
				   .string()
				   .find(aMode)
			!= std::string::npos;
	}

	/// \brief The heartbeat marker of a `…-descendant-wait` run that was
	/// given no `--spawn-descendant`.
	/// \details [[BPR-1139]]. The application starts these runs with no
	/// arguments and an allowlisted environment, so the course cannot pass a
	/// marker. It chooses where the canary's copy lives: in its owner-private
	/// data root. So the marker is beside the executable, in a directory the
	/// course made and removes, when it fails as when it passes. It was
	/// `bpr-agent-descendant-<pid>` in the temporary directory, and the
	/// descendant appended to whatever was at that name, through a link.
	/// \returns Nothing when the executable's path is relative, because then
	/// it names no directory the caller chose.
	[[nodiscard]] auto default_descendant_marker(char** const aArguments) -> std::string
	{
		if (executable_mode(aArguments, "crash-descendant-wait")) {
			return (std::filesystem::current_path() / ".bpr-crash-heartbeat").string();
		}
		// [[BPR-1138]]. Windows too: the launched canary can write in the course's
		// root there, which its cancellation contract measures.
		const auto executable = std::filesystem::path{ aArguments[0] };
		if (!executable.is_absolute()) {
			return { };
		}
		return (executable.parent_path() / ".bpr-descendant-heartbeat").string();
	}

	/// \brief The supervisor's and this process's identities, which a
	/// course reads to pause the one and watch the other die.
	void report_process_identity(const protocol aProtocol)
	{
#if defined(_WIN32)
		emit(aProtocol, "supervisor-id\t" + std::to_string(parent_process_id()));
		emit(aProtocol, "process-id\t" + std::to_string(::_getpid()));
#else
		emit(aProtocol, "supervisor-id\t" + std::to_string(::getppid()));
		emit(aProtocol, "process-id\t" + std::to_string(::getpid()));
#endif
	}
} // namespace

namespace {
	/// \brief [[BPR-1827]]. One tool result as Claude Code echoes it: the
	/// `tool_result` content and the `tool_use_result` both carry what the
	/// tool read, so a line is about twice the file.
	[[nodiscard]] auto claude_tool_result(const int aIndex, const std::size_t aFileBytes) -> std::string
	{
		auto file = std::string{ };
		for (auto line = 0; file.size() < aFileBytes; ++line) {
			file += "int fixture_function_" + std::to_string(line) + "(int value) { return value * 2; } // \"quoted\" \\ tab\t\n";
		}
		const auto escaped = json_escape(file);
		const auto index   = std::to_string(aIndex);
		return R"({"type":"user","message":{"role":"user","content":[{"tool_use_id":"toolu_fixture_)" + index + R"(","type":"tool_result","content":")" + escaped
			+ R"("}]},"parent_tool_use_id":null,"session_id":"canary-session","uuid":"u-)" + index
			+ R"(","timestamp":"2026-10-29T00:00:00.000Z","tool_use_result":{"type":"text","file":{"filePath":"/fixture/workspace/source_)" + index
			+ R"(.cpp","content":")" + escaped + R"(","numLines":1200,"startLine":1,"totalLines":1200}}})" + "\n";
	}

	void current_claude_transcript(const bool aStopsEarly)
	{
		auto out = std::string{ };
		out += "Fixture wrapper 4.2: routing through the configured gateway\n";
		out += R"({"type":"system","subtype":"hook_started","hook_id":"h1","hook_name":"SessionStart:startup","hook_event":"SessionStart","uuid":"a1","session_id":"canary-session"})"
			   "\n";
		out += R"({"type":"system","subtype":"hook_response","hook_id":"h1","hook_name":"SessionStart:startup","hook_event":"SessionStart","output":"","stdout":"","stderr":"","exit_code":0,"outcome":"success","uuid":"a2","session_id":"canary-session"})"
			   "\n";
		auto       cwdError   = std::error_code{ };
		const auto currentDir = std::filesystem::current_path(cwdError);
		const auto escapedCwd = json_escape(cwdError ? std::string{ "/fixture/workspace" } : currentDir.generic_string());
		out += R"({"type":"system","subtype":"init","cwd":")" + escapedCwd
			+ R"(","session_id":"canary-session","tools":["Read","Grep","Glob"],"mcp_servers":[{"name":"fixture","status":"connected"}],"model":"claude-sonnet-5-5","permissionMode":"default","slash_commands":["review"],"apiKeySource":"none","claude_code_version":"2.1.310","output_style":"default","agents":["general-purpose"],"skills":[],"plugins":[{"name":"fixture-plugin","path":"/fixture/plugin"}],"analytics_disabled":true,"product_feedback_disabled":true,"capabilities":{"interrupt":true},"startup_timing":{"total_ms":812},"fast_mode_state":"off","per_turn_effort_active":true,"view_mode":"default","uuid":"a3"})"
			  "\n";
		out += R"({"type":"user","message":{"role":"user","content":"<local-command-stdout>fixture note</local-command-stdout>"},"session_id":"canary-session","uuid":"a4"})"
			   "\n";
		out += R"({"type":"system","subtype":"thinking_tokens","tokens":120,"session_id":"canary-session","uuid":"a5"})"
			   "\n";
		out += R"({"type":"assistant","message":{"id":"msg_1","type":"message","role":"assistant","model":"claude-sonnet-5-5","content":[{"type":"thinking","thinking":"Reading the files.","signature":"c2ln"}],"stop_reason":null,"usage":{"input_tokens":3}},"parent_tool_use_id":null,"session_id":"canary-session","uuid":"a6","request_id":"r1","timestamp":"2026-10-29T00:00:00.000Z"})"
			   "\n";
		out += R"({"type":"rate_limit_event","rate_limit_info":{"status":"allowed","resetsAt":1798761600},"uuid":"a7","session_id":"canary-session"})"
			   "\n";
		out += R"({"type":"stream_event","event":{"type":"message_delta"},"session_id":"canary-session","uuid":"a8"})"
			   "\n";
		out += R"({"type":"tool_progress","tool_use_id":"toolu_fixture_0","elapsed_time_seconds":1,"session_id":"canary-session","uuid":"a9"})"
			   "\n";
		for (auto index = 0; index < 12; ++index) {
			const auto number = std::to_string(index);
			// NOLINTBEGIN(performance-inefficient-string-concatenation): a fixture's transcript lines.
			out += R"({"type":"assistant","message":{"id":"msg_t)" + number + R"(","type":"message","role":"assistant","model":"claude-sonnet-5-5","content":[{"type":"tool_use","id":"toolu_fixture_)" + number
				+ R"(","name":"Read","input":{"file_path":"/fixture/workspace/source.cpp"}}]},"parent_tool_use_id":null,"session_id":"canary-session","uuid":"t)" + number + "\"}\n";
			out += R"({"type":"system","subtype":"task_summary","summary":"Reading","session_id":"canary-session","uuid":"s)" + number + "\"}\n";
			// NOLINTEND(performance-inefficient-string-concatenation)
			out += claude_tool_result(index, 48U * 1024U);
		}
		if (aStopsEarly) {
			std::cout << out << R"({"type":"assistant","message":{"id":"msg_cut")";
			std::cout.flush();
			std::cerr << "fixture wrapper: gateway closed the connection\n";
			return;
		}
		out += R"({"type":"assistant","message":{"id":"msg_2","type":"message","role":"assistant","model":"claude-sonnet-5-5","content":[{"type":"text","text":"canary-complete"}]},"parent_tool_use_id":null,"session_id":"canary-session","uuid":"b1"})"
			   "\n";
		out += R"({"type":"system","subtype":"post_turn_summary","summarizes_uuid":"b1","status_category":"done","status_detail":"","needs_action":false,"session_id":"canary-session","uuid":"b2"})"
			   "\n";
		out += R"({"type":"result","subtype":"success","is_error":false,"duration_ms":1000,"num_turns":13,"result":"canary-complete","stop_reason":"end_turn","session_id":"canary-session","total_cost_usd":0.25,"usage":{"input_tokens":3},"modelUsage":{"claude-sonnet-5-5":{"inputTokens":3}},"permission_denials":[],"terminal_reason":"completed","uuid":"b3"})"
			   "\n";
		out += R"({"type":"system","subtype":"task_summary","summary":"Done","session_id":"canary-session","uuid":"b4"})"
			   "\n";
		out += R"({"type":"rate_limit_event","rate_limit_info":{"status":"allowed"},"uuid":"b5","session_id":"canary-session"})"
			   "\n";
		std::cout << out;
		std::cout.flush();
	}
	struct native_fixture_backend
	{
		std::string Handle;
		std::string Observation;
	};

	[[nodiscard]] auto native_fixture_nonce() -> std::string
	{
		std::random_device random;
		return std::to_string(random()) + "-" + std::to_string(random()) + "-" + std::to_string(random()) + "-" + std::to_string(random());
	}

	// Backend memory is keyed only by the requested native handle. The common
	// workspace marker must never be used to infer a conversation or its memory.
	[[nodiscard]] auto open_native_fixture_backend(const std::filesystem::path& aRoot, const std::string& aRequested)
		-> std::optional<native_fixture_backend>
	{
		auto result = native_fixture_backend{ };
		if (aRequested.empty()) {
			std::filesystem::create_directories(aRoot);
			result.Handle      = "native-fixture-" + native_fixture_nonce();
			result.Observation = "tool-observation-7f13-" + native_fixture_nonce();
			if (!std::filesystem::create_directory(aRoot / result.Handle)) {
				return std::nullopt;
			}
			auto output = std::ofstream{ aRoot / result.Handle / "memory" };
			output << result.Observation << '\n';
			if (!output) {
				return std::nullopt;
			}
		} else {
			if (!aRequested.starts_with("native-fixture-") || aRequested.size() > 128U
				|| !std::ranges::all_of(std::string_view{ aRequested }.substr(15U), [](const char aCharacter) { return (aCharacter >= '0' && aCharacter <= '9') || aCharacter == '-'; })) {
				return std::nullopt;
			}
			result.Handle = aRequested;
			auto input    = std::ifstream{ aRoot / result.Handle / "memory" };
			if (!std::getline(input, result.Observation) || !result.Observation.starts_with("tool-observation-7f13-")) {
				return std::nullopt;
			}
		}
		return result;
	}

	[[nodiscard]] auto requested_native_fixture_thread(const std::string& aLine) -> std::string
	{
		// The fixture's generated handles have no JSON escapes. Refuse anything
		// outside that narrow contract instead of defaulting to the cwd's session.
		const auto prefix = std::string_view{ "\"threadId\":\"" };
		const auto start  = aLine.find(prefix);
		if (start == std::string::npos) {
			return { };
		}
		const auto at  = start + prefix.size();
		const auto end = aLine.find('"', at);
		return end == std::string::npos ? std::string{ } : aLine.substr(at, end - at);
	}

	auto native_session_fixture(const int aCount, char** const aArguments) -> int
	{
		const auto protocol       = selected_protocol(aCount, aArguments);
		const auto state          = std::filesystem::current_path() / ".bpr-native-fixture-state";
		const auto memoryArgument = argument_after(aCount, aArguments, "--native-memory-root");
		const auto memoryRoot     = memoryArgument.empty() ? std::filesystem::current_path() / ".bpr-native-fixture-backends" : std::filesystem::path{ memoryArgument };
		auto       backend        = std::optional<native_fixture_backend>{ };
		if (protocol != protocol::codex_app_server) {
			backend = open_native_fixture_backend(memoryRoot, argument_after(aCount, aArguments, "--resume"));
			if (!backend) {
				return 23;
			}
		}
		const auto uuidless = has_argument(aCount, aArguments, "--uuidless-native-results");
		if (!std::filesystem::exists(state)) {
			auto output = std::ofstream{ state };
			output << "shared workspace file\n";
			// RFC-BPR-0096, owner continue-at-latest amendment. The fixture's
			// own state is not the reviewer's work: the checkout ignores it,
			// so a move sees only what a course writes there.
			auto excluded = std::error_code{ };
			if (std::filesystem::is_directory(std::filesystem::current_path() / ".git", excluded)) {
				std::filesystem::create_directories(std::filesystem::current_path() / ".git" / "info", excluded);
				auto exclude = std::ofstream{ std::filesystem::current_path() / ".git" / "info" / "exclude", std::ios::app };
				exclude << "/.bpr-native-fixture-state\n";
			}
		}

#if defined(_WIN32)
		const auto process = std::to_string(_getpid());
#else
		const auto process = std::to_string(::getpid());
#endif
		auto turn = 0U;
		auto line = std::string{ };
		while (std::getline(std::cin, line)) {
			if (protocol == protocol::codex_app_server && line.find("\"method\":\"initialize\"") != std::string::npos) {
				std::cout << "{\"id\":0,\"result\":{}}\n"
						  << std::flush;
				continue;
			}
			if (protocol == protocol::codex_app_server && (line.find("\"method\":\"thread/start\"") != std::string::npos || line.find("\"method\":\"thread/resume\"") != std::string::npos)) {
				const auto resuming  = line.find("\"method\":\"thread/resume\"") != std::string::npos;
				const auto requested = resuming ? requested_native_fixture_thread(line) : std::string{ };
				if (resuming && requested.empty()) {
					return 23;
				}
				backend = open_native_fixture_backend(memoryRoot, requested);
				if (!backend) {
					return 23;
				}
				const auto& handle = backend->Handle;
				std::cout << app_server_thread_response(handle)
						  << std::flush;
				continue;
			}
			if (protocol == protocol::codex_app_server && line.find("\"method\":\"turn/start\"") == std::string::npos) {
				continue;
			}
			if (!backend) {
				return 23;
			}
			const auto& handle = backend->Handle;
			++turn;
			auto answer = (line.find("remember-tool-observation") == std::string::npos ? std::string{ "First answer omits the tool observation" } : std::string{ "tool-observation-7f13 retained-file=yes" }) + " process=" + process;
			if (line.find("verify-replay") != std::string::npos) {
				const auto replay  = line.find("Transcript replay") != std::string::npos;
				const auto prior   = line.find("native source question") != std::string::npos || line.find("legacy replay canary") != std::string::npos || line.find("conversation_so_far") != std::string::npos;
				const auto retried = line.find("failed request must not be replayed") != std::string::npos;
				answer             = (replay && prior && !retried && argument_after(aCount, aArguments, "--resume").empty() ? "transcript-replay-ok shared-workspace=yes" : "replay-contract-failed") + std::string{ " process=" } + process;
			}
			if (line.find("explain-source-status") != std::string::npos) {
				const auto hasFact   = [&line](const std::string& aFact) {const auto once=json_escape(aFact);return line.find(once)!=std::string::npos || line.find(json_escape(once))!=std::string::npos; };
				const bool bootstrap = line.find("bpr.tour-context.v2") != std::string::npos && line.find("bpr.tour-guide.v3") != std::string::npos;
				answer               = (bootstrap && hasFact("\"confirmed_lines\":true") && hasFact("\"source_attention\":false") ? "current-source-confirmed no-source-warning" : "missing-current-source-context") + std::string{ " process=" } + process;
				if (hasFact("\"outcome\":\"accepted\"") && line.find("Source-preserving update from fixture.") != std::string::npos) {
					answer = "accepted-update-confirmed process=" + process;
				}
			}
			if (line.find("verify-stale-native") != std::string::npos || line.find("verify-current-native") != std::string::npos) {
				auto head  = std::string{ };
				auto input = std::ifstream{ std::filesystem::current_path() / ".git" / "HEAD" };
				std::getline(input, head);
				const auto hasFact  = [&line](const std::string& aFact) { const auto once = json_escape(aFact); return line.find(once) != std::string::npos || line.find(json_escape(once)) != std::string::npos; };
				const auto stale    = line.find("verify-stale-native") != std::string::npos;
				const auto pinned   = !head.empty() && hasFact("\"pinned_head\":\"" + head + "\"");
				const auto current  = hasFact("\"observed_head\":\"" + head + "\"");
				const auto readOnly = protocol == protocol::codex_app_server && line.find("\"sandboxPolicy\":{\"type\":\"readOnly\",\"networkAccess\":false}") != std::string::npos;
				const auto valid    = pinned && readOnly && hasFact(stale ? "\"head_changed\":true" : "\"head_changed\":false") && (stale ? !current : current);
				// NOLINTNEXTLINE(performance-inefficient-string-concatenation): the fixture's one reply.
				answer = (valid ? (stale ? "stale-native-validated head=" : "current-native-validated head=") + head : "native-revision-context-failed") + std::string{ " process=" } + process;
			}
			// RFC-BPR-0096, owner continue-at-latest amendment. What the turn
			// after a move told the agent, and where its checkout is: the
			// note's two heads, the checkout's HEAD, the saved branch the note
			// names (and whether it is there), and whether the built-in
			// reconcile prompt follows the note and precedes the question.
			if (line.find("verify-move-note") != std::string::npos) {
				constexpr std::string_view lead = "Note from BetterPullReview: the pull request moved from ";
				const auto                 note = line.find(lead);
				auto                       head = std::string{ };
				auto                       read = std::ifstream{ std::filesystem::current_path() / ".git" / "HEAD" };
				std::getline(read, head);
				answer = "move-note=none checkout=" + head.substr(0U, 7U);
				if (note != std::string::npos) {
					const auto                 from       = line.substr(note + lead.size(), 40U);
					const auto                 toAt       = note + lead.size() + 40U + 4U;
					const auto                 to         = line.substr(toAt, 40U);
					const auto                 question   = line.find("verify-move-note");
					const auto                 prompt     = line.find("Bring that work onto the new head");
					constexpr std::string_view branchLead = "kept on the branch ";
					const auto                 branchAt   = line.find(branchLead);
					auto                       branch     = std::string{ };
					if (branchAt != std::string::npos) {
						for (auto at = branchAt + branchLead.size(); at < line.size() && (std::isalnum(static_cast<unsigned char>(line[at])) != 0 || line[at] == '/' || line[at] == '-' || line[at] == '_'); ++at) {
							branch += line[at];
						}
					}
					auto present = std::error_code{ };
					answer       = "move-note from=" + from.substr(0U, 7U) + " to=" + to.substr(0U, 7U) + " checkout=" + head.substr(0U, 7U)
						+ " before-question=" + (note < question ? "yes" : "no")
						+ " reconcile-prompt=" + (prompt == std::string::npos ? "none" : note < prompt && prompt < question ? "after-note"
																															: "misplaced")
						+ " saved-branch=" + (branch.empty() ? "none" : std::filesystem::exists(std::filesystem::current_path() / ".git" / "refs" / "heads" / branch, present) ? "present"
																																											   : "missing")
						+ " rewritten=" + (line.find("The history was rewritten") != std::string::npos ? "yes" : "no");
				}
				answer += " process=" + process;
			}
			const auto processAt = answer.find(" process=");
			answer.insert(processAt, " backend=" + handle + (line.find("remember-tool-observation") != std::string::npos ? " memory=" + backend->Observation : ""));
			// [[BPR-2140]]. A built-in prompt's instructions (the schema it
			// must answer in) reach Claude as its appended system prompt, not
			// in the message; both are read.
			const auto instructions = argument_after(aCount, aArguments, "--append-system-prompt");
			const auto asked        = [&line, &instructions](const std::string_view aSchema) { return line.find(aSchema) != std::string::npos || instructions.find(aSchema) != std::string::npos; };
			if (asked("bpr.tour-ask.v2") || asked("bpr.tour-revise.v2")) {
				// NOLINTNEXTLINE(performance-inefficient-string-concatenation): the fixture's one reply.
				answer = json_escape("{\"schema\":\"bpr.tour-ask.v2\",\"reply\":\"" + answer + "\",\"stops\":[],\"stop_texts\":[]}");
				if (line.find("update-source-explanation") != std::string::npos) {
					answer = json_escape("{\"schema\":\"bpr.tour-ask.v2\",\"reply\":\"Proposed an explanation update.\",\"stops\":[],\"stop_texts\":[{\"stop\":1,\"explanation\":\"Source-preserving update from fixture.\"}]}");
				}
			} else if (asked("bpr.tour-draft.v2")) {
				answer = json_escape("{\"schema\":\"bpr.tour-draft.v2\",\"stops\":[]}");
			}
			if (protocol == protocol::claude_stream_json) {
				// [[BPR-2141]]. A tool-free run (Draft Tour, `--tools ""`) lists
				// no tool, uses none, and so reports no tool result.
				const auto toolFree = argument_after(aCount, aArguments, "--disallowedTools") == "*";
				if (turn == 1U) {
					std::cout << "{\"type\":\"system\",\"subtype\":\"init\",\"cwd\":\"" << json_escape(std::filesystem::current_path().generic_string()) << "\",\"session_id\":\"" << handle << "\",\"tools\":" << (toolFree ? "[]" : "[\"Read\",\"Grep\",\"Glob\",\"Bash\"]") << ",\"mcp_servers\":[]"
							  << (toolFree ? ",\"plugins\":[]" : "") << "}\n";
				}
				if (!toolFree) {
					std::cout << "{\"type\":\"user\",\"session_id\":\"" << handle << "\",\"message\":{\"role\":\"user\",\"content\":[{\"type\":\"tool_result\",\"tool_use_id\":\"read\",\"content\":\"" << backend->Observation << "\"}]}}\n";
				}
				std::cout << "{\"type\":\"assistant\",\"session_id\":\"" << handle << "\",\"message\":{\"role\":\"assistant\",\"id\":\"m" << turn << "\",\"content\":[{\"type\":\"text\",\"text\":\"" << answer << "\"}]}}\n";
				std::cout << "{\"type\":\"result\",\"subtype\":\"success\",\"session_id\":\"" << handle << "\",\"is_error\":false,\"result\":\"done\"";
				if (!uuidless) {
					std::cout << ",\"uuid\":\"result-" << process << '-' << turn << "\"";
				}
				std::cout << "}\n"
						  << std::flush;
			} else {
				const auto start  = line.find("\"id\":") + 5U;
				const auto id     = line.substr(start, line.find(',', start) - start);
				const auto turnId = "turn-" + std::to_string(turn);
				std::cout << "{\"id\":" << id << ",\"result\":{\"turn\":{\"id\":\"" << turnId << "\",\"status\":\"inProgress\",\"items\":[]}}}\n";
				std::cout << "{\"method\":\"item/completed\",\"params\":{\"threadId\":\"" << handle << "\",\"turnId\":\"" << turnId << "\",\"item\":{\"id\":\"answer-" << turn << "\",\"type\":\"agentMessage\",\"text\":\"" << answer << "\"}}}\n";
				std::cout << "{\"method\":\"turn/completed\",\"params\":{\"threadId\":\"" << handle << "\",\"turn\":{\"id\":\"" << turnId << "\",\"status\":\"completed\",\"items\":[]}}}\n"
						  << std::flush;
			}
		}
		return 0;
	}

} // namespace

auto main(int argc, char** argv) -> int
{
	if (has_argument(argc, argv, "--native-session-fixture") && selected_protocol(argc, argv) != protocol::external_terminal) {
		return native_session_fixture(argc, argv);
	}
#if defined(_WIN32)
	// Every raw-protocol fixture in this tree selects binary standard streams
	// first: the CRT's default text mode rewrites each protocol '\n' as
	// "\r\n" on the wire, so the bytes the parent drains would not be the
	// bytes this fixture wrote (BPR-0240). Best-effort by design: some
	// invocation courses launch this fixture without every standard stream
	// attached, a stream that does not exist cannot rewrite anything, and
	// handing its -2 descriptor to `_setmode` would trip the debug CRT's
	// invalid-parameter handler.
	for (FILE* stream : { stdin, stdout, stderr }) {
		const auto descriptor = _fileno(stream);
		if (descriptor >= 0) {
			static_cast<void>(_setmode(descriptor, _O_BINARY));
		}
	}
	// The partial-frame writer sleeps one millisecond per three-byte chunk,
	// which the default ~15.6 ms timer tick stretches sixteenfold — about
	// 180 bytes a second, and the app-server exchange alone is ~15 KB, so
	// every deadline was arithmetic before it was behavior. Millisecond
	// resolution makes the pacing mean on Windows what it already means on
	// the platforms this fixture passes on; best-effort, as above
	// (BPR-0240).
	static_cast<void>(timeBeginPeriod(1U));
	// [[BPR-1259]]. Windows 11 may ignore that request from a process it
	// treats as unseen, and a canary under the agent supervisor has no window:
	// its 1 ms sleeps took the default tick, and every course timed out
	// mid-output. Asking that the resolution not be ignored keeps it.
	auto throttling        = PROCESS_POWER_THROTTLING_STATE{ };
	throttling.Version     = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
	throttling.ControlMask = PROCESS_POWER_THROTTLING_IGNORE_TIMER_RESOLUTION;
	throttling.StateMask   = 0U;
	static_cast<void>(::SetProcessInformation(::GetCurrentProcess(), ProcessPowerThrottling, &throttling, sizeof(throttling)));
#endif
	if (const auto marker = argument_after(argc, argv, "--descendant-heartbeat");
		!marker.empty()) {
		heartbeat(marker);
	}
	if (const auto marker
		= argument_after(argc, argv, "--pre-assignment-side-effect");
		!marker.empty()) {
		auto sideEffect = std::ofstream{ marker, std::ios::binary };
		sideEffect.put('r');
		sideEffect.flush();
	}

	// [[BPR-1769]]. The owner's wrapper reports Bedrock as pretty JSON;
	// its fixed --no-extra-output argument suppresses a non-JSON banner.
	if (has_argument(argc, argv, "auth")) {
		const auto root = std::filesystem::path{ argv[0] }.parent_path();
		const auto hold = root / ".bpr-hold-agent-status";
		if (std::filesystem::is_regular_file(hold)) {
			auto waiting = std::ofstream{ root / ".bpr-agent-status-waiting" };
			waiting << "waiting";
			waiting.close();
			for (auto attempt = 0; attempt < 2'000 && std::filesystem::is_regular_file(hold); ++attempt) {
				std::this_thread::sleep_for(std::chrono::milliseconds{ 5 });
			}
			if (std::filesystem::is_regular_file(hold)) {
				return 126;
			}
		}
		if (!has_argument(argc, argv, "--no-extra-output")) {
			std::cout << "Corporate wrapper fixture banner\n";
		}
		std::cout << R"({
  "loggedIn": true,
  "authMethod": "third_party",
  "apiProvider": "bedrock",
  "analyticsDisabled": true,
  "projectsDirectory": "/home/fixture/.claude/projects",
  "configDirectory": "/home/fixture/.claude"
})" << '\n';
		return EXIT_SUCCESS;
	}
	if (has_argument(argc, argv, "--version")) {
		std::cout << "1.2.3 (wrapper fixture)\n";
		return EXIT_SUCCESS;
	}
	if (has_argument(argc, argv, "--help")) {
		std::cout << "Wrapper fixture help\n  --effort <level> (low, high)\n";
		return EXIT_SUCCESS;
	}

	const auto protocol = selected_protocol(argc, argv);
	ToolFreeLaunch      = has_argument(argc, argv, "--disallowedTools");
#if defined(_WIN32)
	if (const auto guard = argument_after(argc, argv, "--probe-inherited-handles"); !guard.empty()) {
		probe_inherited_handles(protocol, guard);
	}
#endif
#if !defined(_WIN32)
	if (const auto descriptor = argument_after(argc, argv, "--probe-inherited-fd"); !descriptor.empty()) {
		const auto value = std::stoi(descriptor);
		emit(protocol, ::fcntl(value, F_GETFD) < 0 && errno == EBADF ? "inherited-fd-closed" : "inherited-fd-open");
	}
	if (has_argument(argc, argv, "--probe-owner-channel")) {
		emit(protocol, ::fcntl(3, F_GETFD) < 0 && errno == EBADF ? "owner-channel-closed" : "owner-channel-open");
	}
#endif
	auto findingsSession = argument_after(argc, argv, "--findings-session");
	if (findingsSession.empty()) {
		findingsSession = "41";
	}
	if (has_argument(argc, argv, "--findings-transcript")) {
		findings_transcript(protocol, findingsSession);
		return EXIT_SUCCESS;
	}
	// [[BPR-0886]]. More than a pipe holds, written to stderr before the
	// request is read. A parent that writes its whole request before draining
	// anything waits on this child while this child waits on it.
	if (has_argument(argc, argv, "--stderr-before-input")) {
		std::cerr << std::string(64U * 1024U, 'e');
		std::cerr.flush();
	}
	if (argument_after(argc, argv, "--delay-input-ms") == "400") {
		std::this_thread::sleep_for(std::chrono::milliseconds{ 400 });
	}
	const auto input = read_input(
		protocol, has_argument(argc, argv, "--preemptive-app-server"));
	if (has_argument(argc, argv, "--nonresuming-replay-fixture")) {
		const auto permitted = input.find("Transcript replay") != std::string::npos && argument_after(argc, argv, "--resume").empty();
		std::cout << (permitted ? "nonresuming-replay-ok" : "unlabelled-replay-refused") << '\n';
		return permitted ? 0 : 19;
	}

	// Deliberately not `write_partial` and deliberately ahead of
	// `begin_output`: the whole refused exchange has to reach the pipe in one
	// write and be followed immediately by exit, so that the parent reads it in
	// the same drain that observes the child gone. Trickling it a few bytes at a
	// time would let an earlier drain see it while the child is still running,
	// which is the path every other switch already takes.
	if (has_argument(argc, argv, "--fast-remote-failure")) {
		std::cout << "{\"type\":\"thread.started\",\"thread_id\":\"canary-thread\"}\n"
					 "{\"type\":\"turn.started\"}\n"
					 "{\"type\":\"turn.failed\",\"error\":{}}\n";
		std::cout.flush();
		return EXIT_SUCCESS;
	}
	// [[BPR-1827]]. What a current Claude Code (2.1.310) writes for one
	// review turn that reads files, as a wrapper around it prints it: a
	// banner line, hook frames before init, an init frame with the fields
	// 2.1.310 adds, thinking and task frames, a user frame of string content,
	// tool-result frames larger than the generic 64 KiB line bound and, in
	// all, more than the generic 1 MiB stream bound, a post-turn summary,
	// and frames after the result. Written at once, not paced, because it
	// is megabytes.
	if (has_argument(argc, argv, "--current-claude-transcript")) {
		const auto stopsEarly = has_argument(argc, argv, "--transcript-stops-early");
		current_claude_transcript(stopsEarly);
		return stopsEarly ? 3 : EXIT_SUCCESS;
	}
	begin_output(protocol, argument_after(argc, argv, "--report-codex-cwd"));
	// [[BPR-0886]]. This switch's request is larger than a pipe holds, and the
	// paced writer below sends three bytes a millisecond, so echoing it, and
	// its hex, would take the run to its timeout by itself. Its length and
	// digest say the child received every byte, in order.
	if (has_argument(argc, argv, "--stderr-before-input")) {
		emit(protocol, "stdin-bytes\t" + std::to_string(input.size()));
		emit(protocol, "stdin-fnv1a\t" + fnv1a_hex(input));
		emit(protocol, "canary-complete");
		finish_output(protocol, "completed", std::string{ });
		return EXIT_SUCCESS;
	}
	// Stops after a valid prefix. Every frame written decodes, so the drain
	// records nothing and the trailing decode is the first and only refusal.
	if (has_argument(argc, argv, "--truncated-exchange")) {
		return EXIT_SUCCESS;
	}
	if (has_argument(argc, argv, "--malformed-json")) {
		write_partial("{\"type\":\"turn.started\"\n");
		return EXIT_SUCCESS;
	}
	if (has_argument(argc, argv, "--malformed-frame")) {
		write_partial("{\"type\":\"wrong\"}\n");
		return EXIT_SUCCESS;
	}
	if (has_argument(argc, argv, "--oversize-frame")) {
		std::cout << "{\"type\":\"assistant\",\"text\":\""
				  << std::string(70U * 1024U, 'o') << "\"}\n";
		std::cout.flush();
		return EXIT_SUCCESS;
	}
	// Each line stays well inside the per-frame bound, so the total-output
	// ceiling is the only one this flood can reach. The parent's pipe holds far
	// less than the ceiling, so it drains and refuses while the child is still
	// writing.
	if (has_argument(argc, argv, "--stdout-flood")) {
		const auto line = std::string(32U * 1024U, 'o') + "\n";
		for (auto written = std::size_t{ 0U }; written < 1536U * 1024U;
			 written += line.size()) {
			std::cout << line;
		}
		std::cout.flush();
		return EXIT_SUCCESS;
	}
	// Retained stderr, not stdout: the parent must refuse to accumulate past
	// its own ceiling rather than growing the retained buffer without bound.
	if (has_argument(argc, argv, "--stderr-flood")) {
		const auto block = std::string(64U * 1024U, 'e');
		for (auto written = std::size_t{ 0U }; written < 1536U * 1024U;
			 written += block.size()) {
			std::cerr << block;
		}
		std::cerr.flush();
		return EXIT_SUCCESS;
	}
	if (has_argument(argc, argv, "--stderr-pressure")) {
		const auto block = std::string(4U * 1024U, 'e');
		for (auto written = std::size_t{ 0U }; written < 256U * 1024U;
			 written += block.size()) {
			std::cerr << block;
			std::cerr.flush();
		}
	}
#if defined(_WIN32)
	if (const auto marker = argument_after(argc, argv, "--spawn-breakaway-descendant"); !marker.empty()) {
		long  childId = 0;
		DWORD refusal = 0U;
		if (!spawn_breakaway_descendant(argv[0], marker, childId, refusal)) {
			return 32;
		}
		// A timed-out run publishes no events, so the answer is also a file.
		auto answer = std::ofstream{ marker + ".breakaway", std::ios::binary };
		answer << (refusal == 0U ? std::string{ "granted" } : "refused " + std::to_string(refusal));
		answer.close();
		emit(protocol, refusal == 0U ? "breakaway-granted" : "breakaway-refused\t" + std::to_string(refusal));
		emit(protocol, "descendant-id\t" + std::to_string(childId));
	}
#endif
	if (has_argument(argc, argv, "--spawn-descendant")
		|| executable_mode(argv, "descendant-wait")) {
		auto marker = argument_after(argc, argv, "--spawn-descendant");
		if (marker.empty()) {
			marker = default_descendant_marker(argv);
			if (!marker.empty()) {
				emit(protocol, "descendant-marker\t" + marker);
			}
		}
		long childId = 0;
		if (marker.empty() || !spawn_descendant(argv[0], marker, childId)) {
			return 31;
		}
		emit(protocol, "descendant-started");
		if (has_argument(argc, argv, "--report-process-id")
			|| executable_mode(argv, "crash-descendant-wait")) {
			emit(protocol, "descendant-id\t" + std::to_string(childId));
		}
		// [[BPR-1869]]. The crash course's checkpoint waits for these. They go
		// out here, before the echo of argv, environment and the review
		// context, so the checkpoint does not wait on how long that echo is.
		if (executable_mode(argv, "crash-descendant-wait")) {
			report_process_identity(protocol);
		}
	}

	for (auto index = 0; index < argc; ++index) {
		emit(protocol, "argv\t" + std::string{ argv[index] });
	}
	for (auto** entry = BPR_ENVIRON; entry != nullptr && *entry != nullptr;
		 ++entry) {
		emit(protocol, "env\t" + std::string{ *entry });
	}
	const auto cwd = std::filesystem::current_path();
	emit(protocol, "cwd\t" + cwd.string());
	const auto readFile = [](const std::filesystem::path& aPath) {
		auto stream = std::ifstream{ aPath, std::ios::binary };
		return std::string{
			std::istreambuf_iterator<char>{ stream },
			std::istreambuf_iterator<char>{ }
		};
	};
	const auto head   = readFile(cwd / ".git" / "HEAD");
	const auto config = readFile(cwd / ".git" / "config");
	emit(protocol, "head\t" + head);
	emit(
		protocol,
		"origin\t"
			+ std::string{ config.find("remote \"origin\"") == std::string::npos
							   ? "absent"
							   : "present" });
	for (const auto& [name, path] : {
			 std::pair{ "alternates", cwd / ".git" / "objects" / "info" / "alternates" },
			 std::pair{ "http-alternates", cwd / ".git" / "objects" / "info" / "http-alternates" },
			 std::pair{ "hooks", cwd / ".git" / "hooks" },
			 std::pair{ "worktrees", cwd / ".git" / "worktrees" },
		 }) {
		emit(
			protocol,
			std::string{ name } + "\t"
				+ (std::filesystem::exists(path) ? "present" : "absent"));
	}
	emit(protocol, "stdin\t" + input);
	emit(protocol, "stdin-hex\t" + lower_hex(input));
	// `std::getenv` is the only portable spelling this Qt-free fixture can use;
	// the MSVC CRT deprecates it in favour of the nonportable `_dupenv_s`. The
	// suppression covers exactly this read and nothing else in the fixture.
#if defined(_MSC_VER)
	#pragma warning(push)
	#pragma warning(disable : 4996)
#endif
	const auto identity = std::getenv("BPR_CANARY_AGENT_IDENTITY");
#if defined(_MSC_VER)
	#pragma warning(pop)
#endif
	emit(
		protocol,
		"identity\t" + std::string{ identity == nullptr ? "absent" : identity });

	emit(protocol, "canary-complete");
	const auto terminalStatus = has_argument(argc, argv, "--remote-failed")
		? std::string_view{ "failed" }
		: has_argument(argc, argv, "--remote-interrupted")
		? std::string_view{ "interrupted" }
		: std::string_view{ "completed" };
	finish_output(
		protocol,
		terminalStatus,
		has_argument(argc, argv, "--emit-findings")
			? findings_payload(findingsSession)
			: std::string{ });
	if (executable_mode(argv, "cleanup-retry-wait")) {
#if defined(_WIN32)
		// Windows holds a process's current directory handle without delete
		// sharing, so the course cannot rename the live workspace from under
		// this process the way POSIX permits. Vacating the cwd to the
		// workspace's parent releases that handle while this process stays
		// alive and paused; the release poll below reads the captured
		// absolute path, not the OS cwd, so it still observes the substitute
		// the course creates at the same literal path (BPR-0465).
		std::error_code vacateError;
		std::filesystem::current_path(cwd.parent_path(), vacateError);
#endif
		const auto release = cwd / ".bpr-cleanup-retry-release";
		while (!std::filesystem::exists(release)) {
			std::this_thread::sleep_for(std::chrono::milliseconds{ 5 });
		}
	} else if (has_argument(argc, argv, "--wait-forever")
			   || executable_mode(argv, "wait")) {
		if (has_argument(argc, argv, "--report-process-id")
			&& !executable_mode(argv, "crash-descendant-wait")) {
			report_process_identity(protocol);
		}
		while (true) {
			std::this_thread::sleep_for(std::chrono::hours{ 1 });
		}
	}
	if (identity != nullptr && std::string_view{ identity } == "denied") {
		return 23;
	}
	if (has_argument(argc, argv, "--nonzero-exit")) {
		return 17;
	}
	return EXIT_SUCCESS;
}
