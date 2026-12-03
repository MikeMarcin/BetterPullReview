/// \file
/// \brief RFC-BPR-0134 AC01 ([[BPR-2479]], [[BPR-2480]]). Every kind of
/// Claude, Codex and Antigravity launch, under every Web search value its
/// protocol offers, writes the arguments the build before RFC-BPR-0134
/// wrote, in the same order.
///
/// \details The expected lists in `agent_launch_equivalence_golden.inc`
/// were captured from `build_agent_launch`, the entry process and the
/// probes at `c85a5a5a5`,
/// before the launch profile renderer existed, by running this program
/// with `BPR_LAUNCH_EQUIVALENCE_PRINT=1`. They are never regenerated to
/// make a change pass: a launch whose order or spelling changes is a
/// change to a Standard and needs its own card.

#include "bpr/application/agent_launch.hpp"
#include "bpr/application/agent_program_resolution.hpp"
#include "bpr/core/agent_entry.hpp"
#include "bpr/core/antigravity_review_scope.hpp"

#include <cstdlib>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;

	using argument_list = std::vector<std::string>;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	[[nodiscard]] auto golden() -> const std::map<std::string, argument_list, std::less<>>&
	{
		static const auto lists = std::map<std::string, argument_list, std::less<>>{
#include "agent_launch_equivalence_golden.inc"
		};
		return lists;
	}

	[[nodiscard]] auto profile(const core::agent_protocol aProtocol) -> core::agent_profile
	{
		return { .Id = core::agent_profile_id{ 1U }, .DisplayName = "Canary", .Executable = "/opt/agents/canary", .Protocol = aProtocol };
	}

	[[nodiscard]] auto supplement(const bool aSkill = false) -> core::agent_context_supplement
	{
		auto value    = core::agent_context_supplement{ };
		value.Session = core::agent_session{ .Id = core::agent_session_id{ 1U }, .Profile = core::agent_profile_id{ 1U } };
		value.Message = "What does this change do?";
		if (aSkill) {
			value.Skills.push_back({ .Name = "humanizer", .Source = "user", .Text = "---\nname: humanizer\ndescription: Plain words.\n---\nWrite plainly.\n" });
		}
		return value;
	}

	[[nodiscard]] auto reader() -> application::environment_reader
	{
		return [](const std::string&) -> std::optional<std::string> { return std::nullopt; };
	}

	/// One captured kind of run.
	struct launch_case
	{
		std::string                    Name;
		std::function<argument_list()> Arguments;
	};

	[[nodiscard]] auto web_name(const core::agent_web_search aValue) -> std::string
	{
		return std::string{ core::stable_name(aValue) };
	}

	/// The folder a launch's process is started in, as the host names it.
	constexpr auto run_folder = std::string_view{ "/work/run" };

	/// What the process is given: the agent adapter binds what the launch
	/// left for it. Captured before RFC-BPR-0134, when the adapter inserted
	/// Codex's `--cd FOLDER` after `exec --json` by index; now it binds the
	/// `{workspace}` the rendering leaves there.
	[[nodiscard]] auto as_launched(application::agent_launch_request aRequest) -> argument_list
	{
		aRequest.WorkingDirectory = std::string{ run_folder };
		if (!application::bind_launch_placeholders(aRequest)) {
			return { "<unbound>" };
		}
		return aRequest.Arguments;
	}

	[[nodiscard]] auto built(const core::agent_protocol aProtocol, const application::agent_launch_options& aOptions, const bool aSkill = false) -> argument_list
	{
		const auto launch = application::build_agent_launch(profile(aProtocol), supplement(aSkill), reader(), aOptions);
		return launch ? as_launched(*launch) : argument_list{ "<refused>" };
	}

	[[nodiscard]] auto resumed(const core::agent_protocol aProtocol, const application::agent_launch_options& aOptions) -> argument_list
	{
		auto launch = application::build_agent_launch(profile(aProtocol), supplement(), reader(), aOptions);
		if (!launch) {
			return { "<refused>" };
		}
		launch->NativeHandle = "session-1";
		launch->NativeTurn   = 2U;
		const auto turn      = application::prepare_native_agent_turn(*launch, false);
		return turn ? as_launched(*turn) : argument_list{ "<refused>" };
	}

	/// Keeps the last request it was asked to start, and starts nothing.
	class capturing_port final : public application::agent_process_port
	{
	public:
		[[nodiscard]] auto run(const application::agent_launch_request& aRequest, int, const application::agent_output_sink&, std::stop_token) -> application::agent_run_result override
		{
			Last = aRequest;
			return { .Session = aRequest.Session, .Outcome = application::agent_run_outcome::success };
		}
		void cancel() noexcept override { }

		std::optional<application::agent_launch_request> Last;
	};

	/// What an added agent's process is given: its program and its own
	/// arguments first, through the entry process every entry runs through.
	[[nodiscard]] auto through_entry(const core::agent_entry& aEntry, const application::agent_launch_options& aOptions, const bool aSkill = false) -> argument_list
	{
		auto       entries = *core::add_agent_entry({ }, aEntry);
		auto       source  = std::make_shared<application::agent_entry_source>();
		const auto slot    = core::entry_profile_id(entries.front());
		source->set(entries);
		auto direct           = capturing_port{ };
		auto others           = capturing_port{ };
		auto port             = application::agent_entry_process{ direct, others, source, [](const std::string_view) { return std::optional<core::agent_wrapper_refusal>{ }; },
																  [] { return std::optional<core::claude_search_candidate>{ core::claude_search_candidate{ .Path = "/usr/local/bin/claude" } }; },
																  [](core::agent_program) { return std::optional<core::agent_search_candidate>{ core::agent_search_candidate{ .Path = "/usr/local/bin/codex" } }; } };
		auto profiled         = profile(aEntry.Protocol);
		profiled.Id           = slot;
		auto given            = supplement(aSkill);
		given.Session.Profile = slot;
		const auto launch     = application::build_agent_launch(profiled, given, reader(), aOptions);
		if (!launch) {
			return { "<refused>" };
		}
		static_cast<void>(port.run(*launch, 1));
		return direct.Last ? as_launched(*direct.Last) : argument_list{ "<not started>" };
	}

	[[nodiscard]] auto cases() -> std::vector<launch_case>
	{
		using path          = core::agent_run_path;
		using protocol      = core::agent_protocol;
		using web           = core::agent_web_search;
		auto       list     = std::vector<launch_case>{ };
		const auto add      = [&list](std::string aName, std::function<argument_list()> aArguments) { list.push_back({ std::move(aName), std::move(aArguments) }); };
		const auto checkout = std::vector<std::string>{ "/work/pr" };
		const auto scratch  = application::agent_launch_grant{ .ScratchFolder = "/work/scratch" };
		const auto both     = application::agent_launch_grant{ .ScratchFolder = "/work/scratch", .BuildWorkspace = "/work/pr" };
		const auto full     = application::agent_launch_grant{ .ScratchFolder = "/work/scratch", .ScratchFull = true };
		const auto model    = core::agent_setting_facts{ .Model = "opus", .Effort = "high" };

		for (const auto value : { web::off, web::search_only, web::own }) {
			const auto w = web_name(value);
			// Claude stream JSON: every kind of run.
			add("claude.chat." + w, [=] { return built(protocol::claude_stream_json, { .Path = path::agent_tab, .McpServers = core::agent_mcp_servers::own, .WebSearch = value }); });
			add("claude.chat.mcp_off." + w, [=] { return built(protocol::claude_stream_json, { .Path = path::agent_tab, .WebSearch = value }); });
			add("claude.chat.checkout." + w, [=] {
				return built(protocol::claude_stream_json, { .PullRequestCheckout = checkout, .Path = path::agent_tab, .WebSearch = value, .SystemInstructions = "Be brief." });
			});
			add("claude.chat.scratch." + w, [=] { return built(protocol::claude_stream_json, { .Grant = scratch, .Path = path::agent_tab, .WebSearch = value }); });
			add("claude.chat.scratch_full." + w, [=] { return built(protocol::claude_stream_json, { .Grant = full, .Path = path::agent_tab, .WebSearch = value }); });
			add("claude.chat.granted_checkout_skills." + w, [=] {
				return built(protocol::claude_stream_json,
							 { .Requested = model, .Grant = both, .PullRequestCheckout = checkout, .Path = path::agent_tab, .WebSearch = value, .SystemInstructions = "Be brief.", .WritingStyle = "Plain." },
							 true);
			});
			add("claude.chat.instructions_in_message." + w, [=] {
				return built(protocol::claude_stream_json, { .Path = path::agent_tab, .WebSearch = value, .SystemInstructions = "Be brief.", .Instructions = core::agent_instruction_delivery::message });
			});
			add("claude.fresh." + w, [=] { return built(protocol::claude_stream_json, { .Path = path::assistance_first_answer, .WebSearch = value }); });
			add("claude.fresh.checkout_skills." + w, [=] {
				return built(protocol::claude_stream_json, { .PullRequestCheckout = checkout, .Path = path::assistance_first_answer, .WebSearch = value }, true);
			});
			add("claude.writing.fresh." + w, [=] {
				return built(protocol::claude_stream_json, { .WritingOnly = true, .Path = path::enhance_writing, .WebSearch = value, .SystemInstructions = "Be brief." });
			});
			add("claude.writing.resumed." + w, [=] { return built(protocol::claude_stream_json, { .WritingOnly = true, .Path = path::local_draft_discussion, .WebSearch = value }); });
			add("claude.writing.skills." + w, [=] { return built(protocol::claude_stream_json, { .WritingOnly = true, .Path = path::enhance_writing, .WebSearch = value }, true); });
			add("claude.read_only." + w, [=] { return built(protocol::claude_stream_json, { .ReadOnlyTools = true, .Path = path::draft_tour_first_draft, .WebSearch = value }); });
			add("claude.read_only.skills_model." + w, [=] {
				return built(protocol::claude_stream_json, { .Requested = model, .ReadOnlyTools = true, .Path = path::draft_tour_first_draft, .WebSearch = value }, true);
			});
			add("claude.read_only.resumed." + w, [=] { return resumed(protocol::claude_stream_json, { .ReadOnlyTools = true, .Path = path::tour_conversation, .WebSearch = value }); });
			add("claude.chat.resumed." + w, [=] {
				return resumed(protocol::claude_stream_json, { .PullRequestCheckout = checkout, .Path = path::agent_tab, .WebSearch = value });
			});
			add("claude.writing.resumed_native." + w, [=] { return resumed(protocol::claude_stream_json, { .WritingOnly = true, .Path = path::local_draft_discussion, .WebSearch = value }); });

			// Codex `exec --json`.
			add("codex_exec.chat." + w, [=] { return built(protocol::codex_jsonl_exec, { .Path = path::agent_tab, .McpServers = core::agent_mcp_servers::own, .WebSearch = value }); });
			add("codex_exec.chat.mcp_off_instructions." + w, [=] {
				return built(protocol::codex_jsonl_exec, { .Requested = model, .Path = path::agent_tab, .WebSearch = value, .SystemInstructions = "Be \"brief\".\n" });
			});
			add("codex_exec.chat.in_message." + w, [=] {
				return built(protocol::codex_jsonl_exec, { .Path = path::agent_tab, .WebSearch = value, .SystemInstructions = "Be brief.", .Instructions = core::agent_instruction_delivery::message });
			});
			add("codex_exec.granted." + w, [=] { return built(protocol::codex_jsonl_exec, { .Grant = both, .PullRequestCheckout = checkout, .Path = path::agent_tab, .WebSearch = value }); });
			add("codex_exec.granted_full." + w, [=] { return built(protocol::codex_jsonl_exec, { .Grant = full, .PullRequestCheckout = checkout, .Path = path::agent_tab, .WebSearch = value }); });
			add("codex_exec.launcher_sandbox." + w, [=] {
				return built(protocol::codex_jsonl_exec, { .Grant = scratch, .RelyOnLauncherSandbox = true, .PullRequestCheckout = checkout, .Path = path::agent_tab, .WebSearch = value });
			});
			add("codex_exec.fresh." + w, [=] { return built(protocol::codex_jsonl_exec, { .Path = path::assistance_first_answer, .WebSearch = value }); });
			add("codex_exec.read_only." + w, [=] {
				return built(protocol::codex_jsonl_exec, { .ReadOnlyTools = true, .PullRequestCheckout = checkout, .Path = path::draft_tour_first_draft, .WebSearch = value });
			});
			add("codex_exec.resumed." + w, [=] { return resumed(protocol::codex_jsonl_exec, { .PullRequestCheckout = checkout, .Path = path::agent_tab, .WebSearch = value }); });

			// Codex App Server.
			add("codex_app.chat." + w, [=] { return built(protocol::codex_app_server, { .Path = path::agent_tab, .McpServers = core::agent_mcp_servers::own, .WebSearch = value }); });
			add("codex_app.chat.mcp_off." + w, [=] { return built(protocol::codex_app_server, { .PullRequestCheckout = checkout, .Path = path::agent_tab, .WebSearch = value }); });
			add("codex_app.granted." + w, [=] { return built(protocol::codex_app_server, { .Grant = both, .PullRequestCheckout = checkout, .Path = path::agent_tab, .WebSearch = value }); });
			add("codex_app.launcher_sandbox." + w, [=] {
				return built(protocol::codex_app_server, { .Grant = scratch, .RelyOnLauncherSandbox = true, .PullRequestCheckout = checkout, .Path = path::agent_tab, .WebSearch = value });
			});
			add("codex_app.read_only." + w, [=] { return built(protocol::codex_app_server, { .ReadOnlyTools = true, .Path = path::draft_tour_first_draft, .WebSearch = value }); });

			// Antigravity ACP: the launch and each shipped record placed after it.
			add("antigravity.chat." + w, [=] { return built(protocol::antigravity_acp, { .Path = path::agent_tab, .WebSearch = value }); });
		}
		auto ordinal = 0;
		for (const auto& record : core::shipped_antigravity_qualifications()) {
			const auto name = "antigravity.qualified." + std::to_string(ordinal++) + "." + std::string{ core::stable_name(record.Platform) } + "." + web_name(record.WebSearch);
			add(name, [record] {
				auto launch = application::build_agent_launch(profile(core::agent_protocol::antigravity_acp), supplement(), reader(), { .Path = core::agent_run_path::agent_tab, .WebSearch = record.WebSearch });
				if (!launch || !application::apply_antigravity_qualification(*launch, record, "/home/reviewer/.bpr/antigravity")) {
					return argument_list{ "<refused>" };
				}
				return as_launched(*launch);
			});
			add(name + ".session_check", [record] {
				auto probe = application::build_antigravity_session_check_launch(profile(core::agent_protocol::antigravity_acp), "/opt/agy", { "--launcher-option" }, reader());
				if (!application::apply_antigravity_qualification(probe, record, "/home/reviewer/.bpr/antigravity")) {
					return argument_list{ "<refused>" };
				}
				return as_launched(probe);
			});
		}

		// Added agents: a launcher's own argument first; a custom Claude
		// agent keeps its own settings ([[BPR-2259]]).
		const auto custom      = core::agent_entry{ .Name = "Work Claude", .Protocol = protocol::claude_stream_json, .Program = "/opt/work/wrapper", .Arguments = { "--launcher-option" } };
		const auto preset      = core::preset_agent_entry(core::setup_agent::claude_code, core::codex_protocol_choice::app_server, { });
		const auto customCodex = core::agent_entry{ .Name = "Work Codex", .Protocol = protocol::codex_jsonl_exec, .Program = "/opt/work/wrapper", .Arguments = { "--codex" } };
		for (const auto& [label, entry] : { std::pair{ std::string{ "custom_claude" }, custom }, std::pair{ std::string{ "claude_code" }, preset } }) {
			add("entry." + label + ".chat", [=] { return through_entry(entry, { .PullRequestCheckout = checkout, .Path = path::agent_tab }); });
			add("entry." + label + ".writing", [=] { return through_entry(entry, { .WritingOnly = true, .Path = path::enhance_writing }); });
			add("entry." + label + ".read_only_skills", [=] { return through_entry(entry, { .ReadOnlyTools = true, .Path = path::draft_tour_first_draft }, true); });
		}
		add("entry.custom_codex.granted", [=] { return through_entry(customCodex, { .Grant = scratch, .PullRequestCheckout = checkout, .Path = path::agent_tab }); });
		add("entry.custom_codex.read_only", [=] { return through_entry(customCodex, { .ReadOnlyTools = true, .Path = path::draft_tour_first_draft }); });

		// Setup's checks and the model catalogue request, a launcher's own
		// argument first.
		const auto leading = std::vector<std::string>{ "--launcher-option" };
		add("probe.claude_stream", [=] { return as_launched(application::build_claude_stream_probe(profile(protocol::claude_stream_json), "/opt/claude", leading, reader(), application::agent_run_checks::strict)); });
		add("probe.codex_instructions.system_prompt", [=] {
			return as_launched(application::build_codex_instructions_probe(profile(protocol::codex_jsonl_exec), "/opt/codex", leading, core::agent_instruction_delivery::system_prompt, reader()));
		});
		add("probe.codex_instructions.message", [=] {
			return as_launched(application::build_codex_instructions_probe(profile(protocol::codex_jsonl_exec), "/opt/codex", leading, core::agent_instruction_delivery::message, reader()));
		});
		add("probe.codex_model_catalog", [=] { return as_launched(application::build_agent_model_catalog_launch(profile(protocol::codex_app_server), "/opt/codex", leading, reader())); });
		return list;
	}

	void print_literal(const std::string_view aText)
	{
		std::cout << "R\"bpr(" << aText << ")bpr\"";
	}

	void print_golden(const std::vector<launch_case>& aCases)
	{
		for (const auto& entry : aCases) {
			std::cout << "{ ";
			print_literal(entry.Name);
			std::cout << ", {";
			auto first = true;
			for (const auto& argument : entry.Arguments()) {
				std::cout << (first ? " " : ", ");
				print_literal(argument);
				first = false;
			}
			std::cout << " } },\n";
		}
	}

	void test_every_kind_of_launch_is_written_as_before(const std::vector<launch_case>& aCases)
	{
		expect(golden().size() == aCases.size(), "every captured kind of launch is still a case, and no case is missing a captured list");
		for (const auto& entry : aCases) {
			const auto found = golden().find(entry.Name);
			expect(found != golden().end(), "a captured list exists for " + entry.Name);
			const auto arguments = entry.Arguments();
			if (arguments != found->second) {
				std::cerr << "  " << entry.Name << " now writes:\n";
				for (const auto& argument : arguments) {
					std::cerr << "    " << argument << '\n';
				}
			}
			expect(arguments == found->second, entry.Name + " writes the same arguments in the same order as the build before RFC-BPR-0134");
		}
	}
} // namespace

auto main() -> int
{
	const auto all = cases();
	// Read once, before anything else runs. The MSVC CRT deprecates the
	// portable read; the suppression covers exactly it (BPR-0519).
#if defined(_MSC_VER)
	#pragma warning(push)
	#pragma warning(disable : 4996)
#endif
	const char* const print = std::getenv("BPR_LAUNCH_EQUIVALENCE_PRINT"); // NOLINT(concurrency-mt-unsafe)
#if defined(_MSC_VER)
	#pragma warning(pop)
#endif
	if (print != nullptr && std::string_view{ print } == "1") {
		print_golden(all);
		return EXIT_SUCCESS;
	}
	test_every_kind_of_launch_is_written_as_before(all);
	std::cout << "agent-launch-equivalence-tests:pass\n";
	return EXIT_SUCCESS;
}
