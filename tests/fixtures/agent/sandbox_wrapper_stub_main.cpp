/// \file
/// \brief [[BPR-2178]]. A stand-in for the corporate sandbox launcher of the
/// owner's 2026-11-13 harness audit, with the Claude Code it runs behind it.
///
/// \details Never the real launcher and never an installed Claude: it runs
/// no model and reaches no network. It does what the audit saw:
///
/// - It always runs Claude in print mode, so `--version` and `--help` fail
///   with Claude's "Input must be provided ..." and exit 1.
/// - It needs `-p` as the first argument. Any other order fails with a 401
///   that looks like an expired token, said on standard error with
///   "Session exited with code 1".
/// - `auth status --json` answers that it is signed in.
/// - With `-p` first it reads one stream JSON user message from standard
///   input and answers it in stream JSON: an init frame naming
///   `claude_code_version`, one assistant message and a result. With
///   `--resume ID` it answers in that session and says it resumed.
///
/// Its file name chooses a variant, as the courses copy it under each name:
///
/// - `signed-out`: a `-p` run reports init, then its first sign-in retry,
///   and waits a long time before the next one, as the owner's wrapper did.
/// - `no-status`: `auth status` fails as `--version` does.
/// - `silent`: a `-p` run writes nothing and exits 3, so no init arrives.
/// - `wrong-cwd`: a `-p` run reports an unrelated `cwd` in its init frame,
///   like a sandbox launcher that enters a pre-configured repo path instead of
///   the process working directory BetterPullReview asked for.

#include <chrono>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <vector>

#if defined(_WIN32)
	#include <fcntl.h>
	#include <io.h>
#endif

namespace {
	/// What the audit saw Claude say to `-p --version` through the launcher.
	constexpr std::string_view print_without_input = "Error: Input must be provided either through stdin or as a prompt argument when using --print";

	/// The version the stand-in's init frame reports.
	constexpr std::string_view stub_version = "2.1.314";

	/// How long the signed-out variant waits before its second retry: far
	/// past any course's bound, so a run that waits for it fails the course.
	constexpr auto second_retry_after = std::chrono::seconds{ 45 };

	[[nodiscard]] auto contains(const std::vector<std::string>& aArguments, const std::string_view aArgument) -> bool
	{
		for (const auto& argument : aArguments) {
			if (argument == aArgument) {
				return true;
			}
		}
		return false;
	}

	[[nodiscard]] auto value_after(const std::vector<std::string>& aArguments, const std::string_view aOption) -> std::string
	{
		for (auto index = std::size_t{ 0U }; index + 1U < aArguments.size(); ++index) {
			if (aArguments[index] == aOption) {
				return aArguments[index + 1U];
			}
		}
		return { };
	}

	auto refuse_without_input() -> int
	{
		std::cerr << print_without_input << '\n'
				  << std::flush;
		return 1;
	}

	auto answer_status(const std::string_view aName) -> int
	{
		if (aName.find("no-status") != std::string_view::npos) {
			return refuse_without_input();
		}
		std::cout << R"({"loggedIn":true,"authMethod":"sandbox","apiProvider":"sandbox"})" << '\n'
				  << std::flush;
		return 0;
	}

	[[nodiscard]] auto json_escape(const std::string_view aText) -> std::string
	{
		auto escaped = std::string{ };
		escaped.reserve(aText.size());
		for (const auto character : aText) {
			if (character == '\\' || character == '"') {
				escaped.push_back('\\');
			}
			escaped.push_back(character);
		}
		return escaped;
	}

	/// \brief One stream JSON turn, as Claude answers through the launcher.
	auto answer_turn(const std::vector<std::string>& aArguments, const std::string_view aName) -> int
	{
		if (aName.find("silent") != std::string_view::npos) {
			return 3;
		}
		auto message = std::string{ };
		static_cast<void>(std::getline(std::cin, message));
		const auto resumed = value_after(aArguments, "--resume");
		const auto session = resumed.empty() ? std::string{ "sandbox-session-1" } : resumed;
		auto       cwd     = std::string{ "/sandbox/unrelated-repo" };
		if (aName.find("wrong-cwd") == std::string_view::npos) {
			auto       error = std::error_code{ };
			const auto path  = std::filesystem::current_path(error);
			cwd              = error ? std::string{ } : path.generic_string();
		}
		std::cout << R"({"type":"system","subtype":"init","cwd":")" << json_escape(cwd) << R"(","session_id":")" << session
				  << R"(","tools":[],"mcp_servers":[],"model":"claude-sandbox-stub","apiKeySource":"none","claude_code_version":")" << stub_version << "\"}\n"
				  << std::flush;
		if (aName.find("signed-out") != std::string_view::npos) {
			std::cout << R"({"type":"system","subtype":"api_retry","attempt":1,"max_retries":10,"retry_delay_ms":547,"error_status":401,"error":"authentication_failed","session_id":")" << session << "\"}\n"
					  << std::flush;
			std::this_thread::sleep_for(second_retry_after);
			std::cout << R"({"type":"system","subtype":"api_retry","attempt":2,"max_retries":10,"retry_delay_ms":1094,"error_status":401,"error":"authentication_failed","session_id":")" << session << "\"}\n"
					  << std::flush;
			return 1;
		}
		const auto said = message.empty() ? std::string_view{ "nothing" } : std::string_view{ "a message" };
		std::cout << R"({"type":"assistant","session_id":")" << session << R"(","message":{"id":"m1","model":"claude-sandbox-stub","role":"assistant","content":[{"type":"text","text":"sandbox answered )"
				  << (resumed.empty() ? "fresh" : "resumed") << " after " << said << R"("}]}})" << '\n';
		std::cout << R"({"type":"result","subtype":"success","session_id":")" << session << R"(","is_error":false,"result":"sandbox answered"})" << '\n'
				  << std::flush;
		return 0;
	}
} // namespace

auto main(int aCount, char** aArguments) -> int
{
#if defined(_WIN32)
	// Protocol lines are LF on the wire; the CRT's text mode would add CR.
	for (FILE* stream : { stdin, stdout, stderr }) {
		if (const auto descriptor = _fileno(stream); descriptor >= 0) {
			static_cast<void>(_setmode(descriptor, _O_BINARY));
		}
	}
#endif
	// The variant is the file's own name, not the folder it is in.
	auto name = aCount > 0 ? std::string{ aArguments[0] } : std::string{ };
	if (const auto slash = name.find_last_of("/\\"); slash != std::string::npos) {
		name.erase(0U, slash + 1U);
	}
	auto arguments = std::vector<std::string>{ };
	for (auto index = 1; index < aCount; ++index) {
		arguments.emplace_back(aArguments[index]);
	}
	if (arguments.empty()) {
		return refuse_without_input();
	}
	if (arguments.front() == "-p") {
		if (contains(arguments, "--version") || contains(arguments, "--help")) {
			return refuse_without_input();
		}
		return answer_turn(arguments, name);
	}
	// The launcher puts `-p` ahead of whatever it was given.
	if (contains(arguments, "--version") || contains(arguments, "--help")) {
		return refuse_without_input();
	}
	if (arguments.size() >= 2U && arguments[0] == "auth" && arguments[1] == "status") {
		return answer_status(name);
	}
	std::cerr << R"(API Error: 401 {"type":"error","error":{"type":"authentication_error","message":"OAuth token has expired"}})" << '\n'
			  << "Session exited with code 1\n"
			  << std::flush;
	return 1;
}
