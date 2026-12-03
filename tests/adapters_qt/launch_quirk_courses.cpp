/// \file
/// \brief RFC-BPR-0134 ([[BPR-2482]], AC08). One course per Shape card of
/// the RFC's inventory: an added agent whose Program is the fixture agent
/// and whose fixed arguments choose the launcher quirk the card was about,
/// launched the way the application launches an added agent
/// (`application::agent_entry_process` over the real
/// `adapters::agent::agent_process_launcher`). Each runs the command line
/// that shipped before the card's fix, as a launch profile where the
/// catalogue can say it, and sees the failure the launcher caused; then the
/// profile the fix needs, and sees the run answer. Where no profile can say
/// the old command line (a part a release changed), the core's checks are
/// shown to refuse it and the old list run by hand shows the failure.
///
/// The remedies that name the setting and the Try this fix press are
/// [[BPR-2485]]'s; these courses gain that step there. Nothing here starts a
/// real Claude Code, Codex or Antigravity CLI.
///
///     launch_quirk_courses FIXTURE_AGENT_FOLDER

#include "../support/plain_agent_launch.hpp"
#include "bpr/adapters/agent/agent_process_launcher.hpp"
#include "bpr/application/agent_program_resolution.hpp"
#include "bpr/core/agent_entry.hpp"
#include "bpr/core/antigravity_review_scope.hpp"
#include "bpr/core/launch_profile.hpp"
#include "bpr/core/skill_references.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QTemporaryDir>

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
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

	[[nodiscard]] auto no_parent(const std::string&) -> std::optional<std::string> { return std::nullopt; }

	[[nodiscard]] auto answer_text(const application::agent_run_result& aResult) -> std::string
	{
		auto text = std::string{ };
		for (const auto& item : aResult.AssistantItems) {
			text += item;
		}
		return text;
	}

	[[nodiscard]] auto said(const application::agent_run_result& aResult) -> std::string
	{
		return "outcome=" + std::string{ application::name(aResult.Outcome) } + " protocol=" + (aResult.ProtocolFailure ? std::string{ application::name(*aResult.ProtocolFailure) } : std::string{ "none" })
			+ " cwd=" + aResult.ReportedWorkingDirectory + " answer=" + answer_text(aResult) + " stderr=" + aResult.StandardError;
	}

	/// The fixture agent's folder, as the build copies it.
	struct fixture_agents
	{
		std::string Claude;
		std::string Codex;
	};

	/// What one course run is: the run kind's options, and what it is about.
	struct course_run
	{
		application::agent_launch_options Options;
		/// A named skill the run carries ([[BPR-2463]]).
		bool Skill = false;
		/// Asks whether the instructions arrived (`FIXTURE_REPORT_MARKER`).
		bool ReportMarker = false;
	};

	inline constexpr std::string_view course_instructions = "Answer briefly. FIXTURE_MARKER=course-kept";

	/// An added agent whose Program is the fixture agent, whose own
	/// arguments choose \p aQuirk, launched through the entry process.
	class course
	{
	public:
		course(std::string aProgram, const core::agent_protocol aProtocol, std::vector<std::string> aOwn)
			: Entries{ std::make_shared<application::agent_entry_source>() }
			, Process{ Launcher, Launcher, Entries, [](const std::string_view aPath) { return adapters::agent::inspect_claude_process_wrapper(aPath); }, { }, { } }
		{
			Base  = { .Id = 1U, .Name = "Fixture launcher", .Protocol = aProtocol, .Program = std::move(aProgram), .Arguments = std::move(aOwn) };
			Entry = Base;
			expect(Workspace.isValid(), "a workspace");
		}
		course(const course&)                    = delete;
		auto operator=(const course&) -> course& = delete;
		~course() { Launcher.cancel(); }

		/// Keeps \p aEntry as the agent list's one entry, as the store
		/// would: only what `core::inspect_agent_entry` takes.
		void keep(const core::agent_entry& aEntry)
		{
			const auto refusal = core::inspect_agent_entry(aEntry);
			expect(!refusal, "the course's agent can be saved: " + std::string{ refusal ? core::stable_name(*refusal) : "" });
			Entries->set({ aEntry });
		}

		[[nodiscard]] auto build(const course_run& aRun) const -> application::agent_launch_request
		{
			const auto profile    = core::entry_profile(Entry);
			auto       supplement = tests::plain_prompt_supplement(profile.Id);
			expect(supplement.has_value(), "a supplement");
			if (aRun.ReportMarker) {
				supplement->Message = "FIXTURE_REPORT_MARKER";
			}
			if (aRun.Skill) {
				supplement->Skills.push_back({ .Name = "fixture-voice", .Source = std::string{ core::stable_name(core::skill_source::personal) }, .Origin = "~/.claude/skills", .Text = "---\nname: fixture-voice\ndescription: \"Fixture.\"\n---\nFIXTURE_STAGED_GUIDANCE.\n" });
			}
			auto options          = aRun.Options;
			options.Instructions  = Entry.Instructions;
			options.SkillDelivery = Entry.Skills;
			options.WebSearch     = Entry.WebSearch;
			if (aRun.ReportMarker) {
				options.SystemInstructions = std::string{ course_instructions };
			}
			auto built = application::build_agent_launch(profile, *supplement, no_parent, options);
			expect(built.has_value(), "the course's launch is built");
			if (!options.WritingOnly) {
				built->WorkingDirectory           = workspace();
				built->ExpectedWorkingDirectories = { workspace(), QDir{ Workspace.path() }.canonicalPath().toStdString() };
			}
			built->Run = core::agent_run_id{ 7U };
			built->Environment.emplace_back("BPR_FIXTURE_AGENT_STEERABLE", "0");
			built->Environment.emplace_back("BPR_FIXTURE_AGENT_PAUSE_MS", "1");
			built->ReportActivity = true;
			return *built;
		}

		/// One run of \p aEntry as the application launches an added agent.
		[[nodiscard]] auto run(const core::agent_entry& aEntry, const course_run& aRun) -> application::agent_run_result
		{
			keep(aEntry);
			Entry = aEntry;
			Seen.clear();
			return Process.run(build(aRun), 60'000, [this](const application::agent_stream_event& aEvent) { Seen.push_back(aEvent); });
		}

		/// The arguments \p aEntry's launch is started with, rendered as
		/// the entry process renders them, with no check.
		[[nodiscard]] auto rendered(const core::agent_entry& aEntry, const course_run& aRun) -> application::agent_launch_request
		{
			Entry        = aEntry;
			auto request = build(aRun);
			expect(request.Rendered.has_value(), "the launch is rendered");
			request.Rendered->Profile = *core::entry_launch_profile(aEntry);
			request.Rendered->Fixed   = aEntry.Arguments;
			request.Arguments         = core::render_launch_arguments(request.Rendered->Profile, request.Rendered->Intent, request.Rendered->Fixed).Arguments;
			request.Executable        = aEntry.Program;
			return request;
		}

		/// Starts \p aRequest as written, as a launch built by hand before
		/// the checks would.
		[[nodiscard]] auto run_as_written(application::agent_launch_request aRequest) -> application::agent_run_result
		{
			aRequest.Rendered.reset();
			Seen.clear();
			return Launcher.run(aRequest, 60'000, [this](const application::agent_stream_event& aEvent) { Seen.push_back(aEvent); });
		}

		/// The agent as the course made it: on its Standard.
		[[nodiscard]] auto entry() const -> const core::agent_entry& { return Base; }
		[[nodiscard]] auto workspace() const -> std::string { return Workspace.path().toStdString(); }
		/// What the last run streamed.
		[[nodiscard]] auto seen() const -> const std::vector<application::agent_stream_event>& { return Seen; }

	private:
		QTemporaryDir                                    Workspace;
		adapters::agent::agent_process_launcher          Launcher;
		std::shared_ptr<application::agent_entry_source> Entries;
		application::agent_entry_process                 Process;
		core::agent_entry                                Base;
		/// The agent the next launch is built for.
		core::agent_entry                            Entry;
		std::vector<application::agent_stream_event> Seen;
	};

	[[nodiscard]] auto quirk(const std::string_view aName) -> std::vector<std::string> { return { "--fixture-quirk", std::string{ aName } }; }

	[[nodiscard]] auto with_launch(core::agent_entry aEntry, core::launch_profile aLaunch) -> core::agent_entry
	{
		aEntry.Launch = std::move(aLaunch);
		return aEntry;
	}

	[[nodiscard]] auto claude_launcher() -> core::launch_profile { return core::standard_launch_profile(core::launch_standard::claude_launcher); }

	[[nodiscard]] auto answered(const application::agent_run_result& aResult) -> bool { return aResult.Outcome == application::agent_run_outcome::success; }

	[[nodiscard]] auto signed_out(const application::agent_run_result& aResult) -> bool
	{
		return aResult.Outcome == application::agent_run_outcome::protocol_failure && aResult.ProtocolFailure == application::agent_protocol_failure::not_signed_in;
	}

	/// [[BPR-2467]] (Shape, spelling). A launcher that starts Claude in the
	/// first folder given as a separate `--add-dir PATH`: the spelling
	/// before the fix starts the run in its scratch folder, `--add-dir=PATH`
	/// (Standard) answers.
	void course_bpr_2467(const fixture_agents& aAgents)
	{
		auto c       = course{ aAgents.Claude, core::agent_protocol::claude_stream_json, quirk("separate-folder-is-start") };
		auto scratch = QTemporaryDir{ };
		expect(scratch.isValid(), "a scratch folder");
		const auto folder = QDir{ scratch.path() }.canonicalPath().toStdString();
		if (!application::valid_agent_grant_path(folder)) {
			std::cout << "BPR-2467: skipped, the scratch folder cannot be named in a grant here\n";
			return;
		}
		const auto run    = course_run{ .Options = { .Grant = application::agent_launch_grant{ .ScratchFolder = folder } } };
		auto       before = c.entry();
		before.Launch     = core::launch_profile{ .Base = core::launch_standard::claude_launcher, .Folders = core::launch_value_form::separate };
		const auto old    = c.run(before, run);
		std::cout << "BPR-2467 before: " << said(old) << '\n';
		expect(old.Outcome == application::agent_run_outcome::protocol_failure && old.ProtocolFailure == application::agent_protocol_failure::working_directory_mismatch && old.ReportedWorkingDirectory == folder,
			   "BPR-2467: folders written --add-dir PATH start the run in its scratch folder");
		auto after       = before;
		after.Launch     = std::nullopt;
		const auto fixed = c.run(after, run);
		expect(answered(fixed), "BPR-2467: on Standard, --add-dir=PATH, the run answers: " + said(fixed));
	}

	/// [[BPR-2306]], [[BPR-2178]] (Shape, order). A launcher that needs `-p`
	/// first: print mode after the model, as before the fix, is not signed
	/// in; Standard, `-p` first, answers.
	void course_bpr_2306(const fixture_agents& aAgents)
	{
		auto       c     = course{ aAgents.Claude, core::agent_protocol::claude_stream_json, quirk("print-first") };
		const auto run   = course_run{ };
		auto       order = core::resolved_launch_order(claude_launcher());
		std::erase(order, core::launch_part::print);
		order.insert(std::ranges::find(order, core::launch_part::settings_read), core::launch_part::print);
		auto launch    = claude_launcher();
		launch.Order   = order;
		const auto old = c.run(with_launch(c.entry(), launch), run);
		std::cout << "BPR-2306 before: " << said(old) << '\n';
		expect(signed_out(old), "BPR-2306: print mode late is a failed sign-in through this launcher");
		const auto fixed = c.run(with_launch(c.entry(), claude_launcher()), run);
		expect(answered(fixed), "BPR-2306: print mode first answers: " + said(fixed));
	}

	/// [[BPR-2142]] (Shape, order). A launcher that adds an argument of its
	/// own: the rules last leave a list open, which the core refuses before
	/// anything starts; written by hand the launcher's argument is taken and
	/// the run fails "Input must be provided"; Standard answers.
	void course_bpr_2142(const fixture_agents& aAgents)
	{
		auto       c     = course{ aAgents.Claude, core::agent_protocol::claude_stream_json, quirk("appends-argument") };
		const auto run   = course_run{ };
		auto       order = core::resolved_launch_order(claude_launcher());
		std::erase(order, core::launch_part::tool_rules);
		order.insert(std::ranges::find(order, core::launch_part::resume), core::launch_part::tool_rules);
		auto launch     = claude_launcher();
		launch.Order    = order;
		const auto old  = with_launch(c.entry(), launch);
		const auto kept = c.run(old, run);
		expect(kept.Outcome == application::agent_run_outcome::failed_to_start && kept.StandardError == application::agent_launch_unsafe_message,
			   "BPR-2142: the rules left open last are refused before the launch starts: " + said(kept));
		const auto byHand = c.run_as_written(c.rendered(old, run));
		std::cout << "BPR-2142 before, by hand: " << said(byHand) << '\n';
		expect(!answered(byHand) && byHand.StandardError.find("Input must be provided") != std::string::npos, "BPR-2142: started anyway, the open list takes the launcher's argument");
		const auto fixed = c.run(with_launch(c.entry(), claude_launcher()), run);
		expect(answered(fixed), "BPR-2142: on Standard each list is closed and the run answers: " + said(fixed));
	}

	/// [[BPR-2140]] (Shape, delivery). A launcher that drops the system
	/// prompt: the instructions never arrive; delivered in the message they
	/// do.
	void course_bpr_2140(const fixture_agents& aAgents)
	{
		auto       c   = course{ aAgents.Claude, core::agent_protocol::claude_stream_json, quirk("drops-system-prompt") };
		const auto run = course_run{ .ReportMarker = true };
		const auto old = c.run(c.entry(), run);
		expect(answered(old) && answer_text(old).find("No instruction marker arrived.") != std::string::npos, "BPR-2140: as a system prompt the instructions never arrive: " + said(old));
		auto message         = c.entry();
		message.Instructions = core::agent_instruction_delivery::message;
		expect(core::entry_launch_profile(message)->Instructions == core::agent_instruction_delivery::message, "the profile's Delivery is the message");
		const auto fixed = c.run(message, run);
		expect(answered(fixed) && answer_text(fixed).find("Instruction marker arrived: course-kept.") != std::string::npos, "BPR-2140: in the message they arrive: " + said(fixed));
	}

	/// [[BPR-2305]] (Shape, delivery). The same for a Codex launcher that
	/// drops `developer_instructions`.
	void course_bpr_2305(const fixture_agents& aAgents)
	{
		auto       c   = course{ aAgents.Codex, core::agent_protocol::codex_jsonl_exec, quirk("drops-developer-instructions") };
		const auto run = course_run{ .ReportMarker = true };
		const auto old = c.run(c.entry(), run);
		expect(answered(old) && answer_text(old).find("No instruction marker arrived.") != std::string::npos, "BPR-2305: as developer instructions they never arrive: " + said(old));
		auto message         = c.entry();
		message.Instructions = core::agent_instruction_delivery::message;
		const auto fixed     = c.run(message, run);
		expect(answered(fixed) && answer_text(fixed).find("Instruction marker arrived: course-kept.") != std::string::npos, "BPR-2305: at the start of the prompt they arrive: " + said(fixed));
	}

	/// [[BPR-1916]], [[BPR-2463]] (Shape, delivery). A launcher that drops
	/// the plugin folder: the named skill is not loaded; copied into the
	/// request the run answers.
	void course_bpr_2463(const fixture_agents& aAgents)
	{
		auto       c   = course{ aAgents.Claude, core::agent_protocol::claude_stream_json, quirk("drops-plugin-folder") };
		const auto run = course_run{ .Skill = true };
		const auto old = c.run(c.entry(), run);
		expect(old.Outcome == application::agent_run_outcome::protocol_failure && old.ProtocolFailure == application::agent_protocol_failure::skills_not_loaded,
			   "BPR-2463: loaded by the agent, the skill never loads through this launcher: " + said(old));
		auto copied      = c.entry();
		copied.Skills    = core::skill_delivery::copy;
		const auto fixed = c.run(copied, run);
		expect(answered(fixed), "BPR-2463: copied into the request the run answers: " + said(fixed));
	}

	/// [[BPR-2259]], [[BPR-1896]] (Shape, hardening option). A launcher whose
	/// sign-in rides in its own `--settings`: this app's writing settings
	/// replace it on a writing run; Standard for a launcher does not send
	/// them and answers.
	void course_bpr_2259(const fixture_agents& aAgents)
	{
		auto       c          = course{ aAgents.Claude, core::agent_protocol::claude_stream_json, quirk("last-settings-win") };
		const auto writing    = course_run{ .Options = { .WritingOnly = true } };
		auto       sends      = claude_launcher();
		sends.WritingSettings = true;
		const auto old        = c.run(with_launch(c.entry(), sends), writing);
		expect(signed_out(old), "BPR-2259: this app's settings sent, the writing run is not signed in: " + said(old));
		const auto fixed = c.run(c.entry(), writing);
		expect(answered(fixed), "BPR-2259: Standard for a launcher sends none and answers: " + said(fixed));
	}

	/// [[BPR-2242]] (Shape, option value). A launcher that keeps the sign-in
	/// in the user's settings: today the core requires `user` among the
	/// sources, so no profile can say `""`; the old list is refused by the
	/// check and, started by hand, is not signed in. Standard answers.
	void course_bpr_2242(const fixture_agents& aAgents)
	{
		auto       c       = course{ aAgents.Claude, core::agent_protocol::claude_stream_json, quirk("sign-in-in-user-settings") };
		const auto writing = course_run{ .Options = { .WritingOnly = true } };
		auto       old     = c.rendered(c.entry(), writing);
		const auto source  = std::ranges::find(old.Arguments, std::string{ "--setting-sources" });
		expect(source != old.Arguments.end() && std::next(source) != old.Arguments.end() && *std::next(source) == "user", "Standard names the user's settings");
		*std::next(source) = "";
		const auto own     = std::span{ old.Arguments }.subspan(c.entry().Arguments.size());
		expect(core::inspect_claude_arguments(own, *old.Rendered->Claude) == core::claude_argument_problem::settings_not_user_only, "BPR-2242: the core refuses no settings source");
		expect(signed_out(c.run_as_written(old)), "BPR-2242: started anyway, the sign-in is hidden");
		const auto fixed = c.run(c.entry(), writing);
		expect(answered(fixed), "BPR-2242: Standard reads the user's settings and answers: " + said(fixed));
	}

	/// [[BPR-1375]] (Shape, hardening option). `--bare` reads no account
	/// sign-in. Written as the reviewer's own argument it is not signed in;
	/// without it the run answers.
	void course_bpr_1375(const fixture_agents& aAgents)
	{
		auto       c      = course{ aAgents.Claude, core::agent_protocol::claude_stream_json, quirk("bare-needs-a-key") };
		const auto run    = course_run{ };
		auto       launch = claude_launcher();
		launch.Yours      = { { .After = core::launch_part::print, .Arguments = { "--bare" } } };
		const auto old    = c.run(with_launch(c.entry(), launch), run);
		expect(signed_out(old), "BPR-1375: under --bare the run is not logged in: " + said(old));
		expect(answered(c.run(c.entry(), run)), "BPR-1375: on Standard it answers");
	}

	/// [[BPR-2441]] (Shape, option). A Codex launcher that refuses a
	/// separate `--cd`: Standard exits naming it; `--cd=PATH` answers.
	void course_bpr_2441(const fixture_agents& aAgents)
	{
		auto       c   = course{ aAgents.Codex, core::agent_protocol::codex_jsonl_exec, quirk("refuses-cd") };
		const auto run = course_run{ };
		const auto old = c.run(c.entry(), run);
		expect(!answered(old) && old.StandardError.find("'--cd'") != std::string::npos, "BPR-2441: --cd PATH exits naming it: " + said(old));
		const auto fixed = c.run(with_launch(c.entry(), core::launch_profile{ .Base = core::launch_standard::codex_jsonl, .WorkFolder = core::launch_value_form::joined }), run);
		expect(answered(fixed), "BPR-2441: --cd=PATH answers: " + said(fixed));
	}

	[[nodiscard]] auto searched(const course& aCourse) -> bool
	{
		return std::ranges::any_of(aCourse.seen(), [](const application::agent_stream_event& aEvent) {
			return aEvent.Text.find("fixture launcher search") != std::string::npos
				|| (aEvent.Activity && aEvent.Activity->Subject.find("fixture launcher search") != std::string::npos);
		});
	}

	/// [[BPR-2437]], Codex (Shape, hardening option). The reviewer's own
	/// `web_search = "live"` searches under `tools.web_search=false` alone:
	/// the old list is refused by the check and, started by hand, searches;
	/// Standard does not. The reviewer's own tightening argument is
	/// accepted and does not search either; no Fix is offered.
	void course_bpr_2437(const fixture_agents& aAgents)
	{
		auto       c   = course{ aAgents.Codex, core::agent_protocol::codex_jsonl_exec, quirk("user-web-search-live") };
		const auto run = course_run{ };
		auto       old = c.rendered(c.entry(), run);
		for (auto at = old.Arguments.begin(); at != old.Arguments.end(); ++at) {
			if (*at == "web_search=\"disabled\"" && at != old.Arguments.begin()) {
				old.Arguments.erase(std::prev(at), std::next(at));
				break;
			}
		}
		const auto own = std::span{ old.Arguments }.subspan(c.entry().Arguments.size());
		expect(core::inspect_codex_web_search_arguments(own, core::agent_web_search::off) == core::codex_web_search_problem::search_not_disabled, "BPR-2437: the core refuses one override alone");
		const auto byHand = c.run_as_written(old);
		expect(answered(byHand) && searched(c), "BPR-2437: started anyway, it searches: " + said(byHand));
		const auto fixed = c.run(c.entry(), run);
		expect(answered(fixed) && !searched(c), "BPR-2437: Standard carries both overrides and does not search: " + said(fixed));
		auto tighter       = core::standard_launch_profile(core::launch_standard::codex_jsonl);
		tighter.Yours      = { { .After = core::launch_part::model, .Arguments = { "-c", "web_search=\"disabled\"" } } };
		const auto stopgap = c.run(with_launch(c.entry(), tighter), run);
		expect(answered(stopgap) && !searched(c), "BPR-2437: the reviewer's own tightening argument is accepted: " + said(stopgap));
	}

	/// [[BPR-2440]] (Reading; the setting that reaches it is Shape). A
	/// launcher that enters a folder of its own: Standard reports another
	/// folder and the run is refused; the reviewer's own `--workdir=` with
	/// `{workspace}` answers.
	void course_bpr_2440(const fixture_agents& aAgents)
	{
		auto       c   = course{ aAgents.Claude, core::agent_protocol::claude_stream_json, quirk("enters-its-own-folder") };
		const auto run = course_run{ };
		const auto old = c.run(c.entry(), run);
		expect(old.Outcome == application::agent_run_outcome::protocol_failure && old.ProtocolFailure == application::agent_protocol_failure::working_directory_mismatch
				   && old.ReportedWorkingDirectory == "/sandbox/unrelated-repo",
			   "BPR-2440: the launcher's own folder is refused: " + said(old));
		auto launch      = claude_launcher();
		launch.Yours     = { { .After = core::launch_part::print, .Arguments = { "--workdir={workspace}" } } };
		const auto fixed = c.run(with_launch(c.entry(), launch), run);
		expect(answered(fixed) && fixed.ReportedWorkingDirectory == c.workspace(), "BPR-2440: told --workdir={workspace}, it starts in the workspace: " + said(fixed));
	}

	/// [[BPR-2348]] (One path). A launcher that needs its own option first
	/// and once: the entry's own arguments come first, once, at every
	/// launch.
	void course_bpr_2348(const fixture_agents& aAgents)
	{
		auto own = quirk("own-option-first");
		own.emplace_back("--own-option");
		auto       c     = course{ aAgents.Claude, core::agent_protocol::claude_stream_json, own };
		const auto fixed = c.run(c.entry(), course_run{ });
		expect(answered(fixed), "BPR-2348: the entry's own option is first and once: " + said(fixed));
	}

	/// [[BPR-2429]] (Shape, option value). No edit is offered: a relative
	/// settings folder cannot be written, so the launch that shipped before
	/// the fix is refused before a session. The check at each start that
	/// reads Antigravity's own log is [[BPR-2488]]'s.
	void course_bpr_2429()
	{
		const auto records = core::shipped_antigravity_qualifications();
		expect(!records.empty(), "a shipped Antigravity record");
		const auto& record   = records.front();
		const auto  relative = std::string{ "antigravity-settings" };
		auto        intent   = core::launch_intent{ .Protocol = core::agent_protocol::antigravity_acp, .SettingsFolder = relative };
		for (const auto& argument : record.LaunchArguments) {
			if (argument.starts_with("--agent")) {
				intent.ReviewAgent.push_back(argument);
			} else if (!argument.starts_with("--gemini-dir")) {
				intent.Restrictions.push_back(argument);
			}
		}
		const auto rendering = core::render_launch_arguments(core::standard_launch_profile(core::launch_standard::antigravity_acp), intent);
		expect(!core::valid_antigravity_settings_folder(relative) && core::inspect_antigravity_arguments(rendering.Arguments, record, relative).has_value(),
			   "BPR-2429: a relative settings folder is refused before a session");
	}
} // namespace

auto main(int argc, char** argv) -> int
{
	QCoreApplication application{ argc, argv };
	if (argc != 2) {
		std::cerr << "usage: launch_quirk_courses FIXTURE_AGENT_FOLDER\n";
		return EXIT_FAILURE;
	}
#if defined(_WIN32)
	const auto suffix = std::string{ ".exe" };
#else
	const auto suffix = std::string{ };
#endif
	const auto folder = std::filesystem::absolute(std::filesystem::path{ argv[1] });
	const auto agents = fixture_agents{ .Claude = (folder / ("claude" + suffix)).string(), .Codex = (folder / ("codex" + suffix)).string() };
	expect(std::filesystem::is_regular_file(agents.Claude) && std::filesystem::is_regular_file(agents.Codex), "the fixture agent is built as claude and codex");
	course_bpr_2467(agents);
	course_bpr_2306(agents);
	course_bpr_2142(agents);
	course_bpr_2140(agents);
	course_bpr_2305(agents);
	course_bpr_2463(agents);
	course_bpr_2259(agents);
	course_bpr_2242(agents);
	course_bpr_1375(agents);
	course_bpr_2441(agents);
	course_bpr_2437(agents);
	course_bpr_2440(agents);
	course_bpr_2348(agents);
	course_bpr_2429();
	std::cout << "launch-quirk-courses:pass\n";
	return EXIT_SUCCESS;
}
