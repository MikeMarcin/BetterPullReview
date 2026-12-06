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
/// [[BPR-2485]] (AC08, AC09): each course whose failure the command line's
/// shape causes then takes the remedy step. The failure names the setting
/// (`application::offered_launch_remedies`), Try this fix runs once with
/// that edit and answers, the agent's next plain run still fails, and Keep
/// this fix saves the edit with the agent's identity. A course whose fix is
/// not a shape edit shows that no Fix is offered. Nothing here starts a
/// real Claude Code, Codex or Antigravity CLI.
///
///     launch_quirk_courses FIXTURE_AGENT_FOLDER

#include "../support/plain_agent_launch.hpp"
#include "../support/scratch_directory.hpp"
#include "bpr/adapters/agent/agent_process_launcher.hpp"
#include "bpr/application/agent_program_resolution.hpp"
#include "bpr/application/antigravity_settings_folder.hpp"
#include "bpr/application/launch_options.hpp"
#include "bpr/core/agent_configuration.hpp"
#include "bpr/core/agent_entry.hpp"
#include "bpr/core/antigravity_review_scope.hpp"
#include "bpr/core/launch_profile.hpp"
#include "bpr/core/skill_references.hpp"

#include <QCoreApplication>

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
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
	using tests::expect;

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
		/// [[BPR-2488]]. The fixture as `agy`.
		std::string Agy;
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

		[[nodiscard]] auto build(const course_run& aRun) -> application::agent_launch_request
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
			auto options = aRun.Options;
			// [[BPR-2485]]. Try this fix: the run reads its delivery from the
			// tried entry and carries its profile; the list keeps the entry.
			const auto& delivery  = Tried ? *Tried : Entry;
			options.Instructions  = delivery.Instructions;
			options.SkillDelivery = delivery.Skills;
			if (Tried) {
				options.TriedLaunch = core::entry_launch_profile(*Tried);
			}
			options.WebSearch = Entry.WebSearch;
			if (aRun.ReportMarker) {
				options.SystemInstructions = std::string{ course_instructions };
			}
			auto built = application::build_agent_launch(profile, *supplement, no_parent, options);
			expect(built.has_value(), "the course's launch is built");
			// [[BPR-2488]]. An Antigravity launch goes under its record, in
			// BetterPullReview's own settings folder written for this start,
			// as the review host puts it.
			if (Entry.Protocol == core::agent_protocol::antigravity_acp && Record) {
				prepare_fixture_settings();
				expect(application::apply_antigravity_qualification(*built, *Record, settings().string()), "the launch goes under its record");
			}
			if (!options.WritingOnly) {
				built->WorkingDirectory           = workspace();
				built->ExpectedWorkingDirectories = { workspace() };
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

		/// RFC-BPR-0134 ([[BPR-2485]], AC09). Try this fix: one run of
		/// \p aEntry, which stays the list's entry, with \p aTried's edit.
		[[nodiscard]] auto try_fix(const core::agent_entry& aEntry, const core::agent_entry& aTried, const course_run& aRun) -> application::agent_run_result
		{
			Tried       = aTried;
			auto result = run(aEntry, aRun);
			Tried.reset();
			return result;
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

		/// RFC-BPR-0134 ([[BPR-2484]]). Test this agent for \p aEntry, as
		/// the setup host makes it: one launch of a review's shape in an
		/// empty workspace and a scratch folder, its row decided by the core.
		struct tested
		{
			application::launch_test_launch Launch;
			application::agent_run_result   Result;
			core::launch_test_row           Row;
		};
		[[nodiscard]] auto test(const core::agent_entry& aEntry) -> tested
		{
			const auto platform = application::current_agent_host_platform();
#if defined(_WIN32)
			const auto scratch = std::filesystem::path{ };
#else
			const auto scratch = tests::make_scratch_directory("bpr-launch-test");
#endif
			const auto owned = tests::scratch_guard{ scratch };
			// [[BPR-2495]]. An Antigravity test starts under its record, in
			// the settings BetterPullReview wrote for this start.
			if (Record) {
				prepare_fixture_settings();
			}
			const auto folders = application::launch_test_folders{ .Workspace           = workspace(),
																   .Scratch             = scratch.string(),
																   .AntigravitySettings = settings().string() };
			const auto records = Record ? std::vector{ *Record } : std::vector<core::antigravity_qualification>{ };
			auto       launch  = application::build_launch_test(aEntry, aEntry.Program, folders, "MARIGOLD", "LANTERN", no_parent, records, platform);
			expect(launch.has_value(), "the test launch is built");
			launch->Request.Environment.emplace_back("BPR_FIXTURE_AGENT_STEERABLE", "0");
			launch->Request.Environment.emplace_back("BPR_FIXTURE_AGENT_PAUSE_MS", "1");
			Seen.clear();
			auto result = Launcher.run(launch->Request, 60'000, [this](const application::agent_stream_event& aEvent) { Seen.push_back(aEvent); });
			auto row    = core::decide_launch_test(application::observe_launch_test(result, *launch), *core::entry_launch_profile(aEntry));
			return { .Launch = std::move(*launch), .Result = std::move(result), .Row = row };
		}

		/// [[BPR-2488]]. The record an Antigravity launch runs under.
		std::optional<core::antigravity_qualification> Record;
		[[nodiscard]] auto                             settings() const -> const std::filesystem::path& { return AntigravitySettings; }

		/// The agent as the course made it: on its Standard.
		[[nodiscard]] auto entry() const -> const core::agent_entry& { return Base; }
		[[nodiscard]] auto workspace() const -> std::string { return Workspace.generic_string(); }
		/// What the last run streamed.
		[[nodiscard]] auto seen() const -> const std::vector<application::agent_stream_event>& { return Seen; }

	private:
		void prepare_fixture_settings()
		{
			// Consecutive starts can share a filesystem timestamp. Keep their
			// intentional log failures separate inside the owned course root.
			AntigravitySettings = tests::make_scratch_directory(Workspace / ".bpr-antigravity-v1");
			expect(application::prepare_antigravity_settings_folder(AntigravitySettings), "the settings folder is written for this start");
		}

		const std::filesystem::path                      Workspace = tests::make_scratch_directory("bpr-launch-quirks");
		const tests::scratch_guard                       Owned{ Workspace };
		std::filesystem::path                            AntigravitySettings = Workspace / ".bpr-antigravity-v1";
		adapters::agent::agent_process_launcher          Launcher;
		std::shared_ptr<application::agent_entry_source> Entries;
		application::agent_entry_process                 Process;
		core::agent_entry                                Base;
		/// The agent the next launch is built for.
		core::agent_entry Entry;
		/// Try this fix's agent for the next launch only.
		std::optional<core::agent_entry>             Tried;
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

	/// RFC-BPR-0134 ([[BPR-2485]], AC08, AC09). The remedy step of a Shape
	/// course: the failure \p aOld names (or \p aFailure, what only a test
	/// sees) offers \p aExpected first, the setting the failure card names;
	/// Try this fix runs once with that edit and answers; the agent's next
	/// plain run still fails, since nothing was saved; Keep this fix saves
	/// the edit with the agent's identity, and its runs answer.
	void remedy_step(course& aCourse, const core::agent_entry& aFailing, const course_run& aRun, const std::optional<core::launch_failure> aFailure, const core::launch_remedy aExpected,
					 const std::string& aCard, const std::function<bool(const application::agent_run_result&)>& aStillFails)
	{
		expect(aFailure.has_value(), aCard + ": the run's failure is one the command line's shape causes");
		const auto offered = application::offered_launch_remedies(aFailing, *aFailure);
		std::cout << aCard << " remedy: " << core::stable_name(*aFailure) << " -> " << (offered.empty() ? std::string{ "none" } : std::string{ core::stable_name(offered.front()) }) << '\n';
		expect(!offered.empty() && offered.front() == aExpected && core::launch_remedy_edits(aExpected), aCard + ": the failure names the setting " + std::string{ core::stable_name(aExpected) });
		const auto kept = core::entry_with_launch_remedy(aFailing, aExpected);
		expect(kept.has_value() && !application::inspect_entry_launches(*kept), aCard + ": the edit is one the editor could save");
		const auto tried = aCourse.try_fix(aFailing, *kept, aRun);
		expect(answered(tried), aCard + ": with Try this fix the run answers: " + said(tried));
		expect(aStillFails(aCourse.run(aFailing, aRun)), aCard + ": Try this fix changed that run only");
		expect(core::keeps_agent_identity(aFailing, *kept), aCard + ": Keep this fix keeps the agent's identity, so its conversation continues");
		const auto saved = aCourse.run(*kept, aRun);
		expect(answered(saved), aCard + ": kept, its runs answer: " + said(saved));
	}

	/// [[BPR-2467]] (Shape, spelling). A launcher that starts Claude in the
	/// first folder given as a separate `--add-dir PATH`: the spelling
	/// before the fix starts the run in its scratch folder, `--add-dir=PATH`
	/// (Standard) answers.
	void course_bpr_2467(const fixture_agents& aAgents)
	{
		auto       c       = course{ aAgents.Claude, core::agent_protocol::claude_stream_json, quirk("separate-folder-is-start") };
		const auto scratch = tests::make_scratch_directory("bpr-launch-grant");
		const auto owned   = tests::scratch_guard{ scratch };
		const auto folder  = scratch.generic_string();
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
		remedy_step(c, before, run, application::launch_failure_of(old), core::launch_remedy::write_folders_joined, "BPR-2467",
					[](const application::agent_run_result& aResult) { return aResult.ProtocolFailure == application::agent_protocol_failure::working_directory_mismatch; });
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
		remedy_step(c, with_launch(c.entry(), launch), run, application::launch_failure_of(old), core::launch_remedy::print_first, "BPR-2306", signed_out);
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
		// RFC-BPR-0134 AC04 ([[BPR-2483]]). Edit agent refuses to save it:
		// rendered for every kind of run, the rule and the argument are named.
		const auto refusal = application::inspect_entry_launches(old);
		expect(refusal.has_value() && !refusal->Rule.empty() && !refusal->Words.empty() && refusal->Argument.has_value(),
			   "BPR-2142: the profile cannot be saved; the refusal names the rule and the argument");
		std::cout << "BPR-2142 save refused: " << refusal->Rule << " at argument " << *refusal->Argument << " (" << application::stable_name(refusal->Kind) << "): " << refusal->Words << '\n';
		expect(!application::inspect_entry_launches(with_launch(c.entry(), claude_launcher())).has_value(), "BPR-2142: its Standard may be saved");
		const auto byHand = c.run_as_written(c.rendered(old, run));
		std::cout << "BPR-2142 before, by hand: " << said(byHand) << '\n';
		expect(!answered(byHand) && byHand.StandardError.find("Input must be provided") != std::string::npos, "BPR-2142: started anyway, the open list takes the launcher's argument");
		remedy_step(c, old, run, application::launch_failure_of(byHand), core::launch_remedy::rules_before_print, "BPR-2142", [](const application::agent_run_result& aResult) { return !answered(aResult); });
		const auto fixed = c.run(with_launch(c.entry(), claude_launcher()), run);
		expect(answered(fixed), "BPR-2142: on Standard each list is closed and the run answers: " + said(fixed));
	}

	[[nodiscard]] auto marks(const core::launch_test_row& aRow) -> std::string
	{
		auto words = std::string{ };
		for (auto index = std::size_t{ 0U }; index < core::launch_test_check_count; ++index) {
			const auto mark = aRow.Marks.at(index);
			words += std::string{ core::stable_name(static_cast<core::launch_test_check>(index)) } + (mark == core::launch_test_mark::passed ? "=pass " : mark == core::launch_test_mark::failed ? "=fail "
																																																 : "=- ");
		}
		return words + "remedy=" + std::string{ core::stable_name(aRow.Remedy) };
	}

	/// RFC-BPR-0134 AC07 ([[BPR-2484]]). Test this agent through the
	/// fixture agent: on Standard every check passes in one launch; through
	/// a launcher of each Shape card it stops at the check the launcher
	/// breaks and names the setting that fixes it. AC03: the launch it makes
	/// is the review the Launch Options tab shows, host-made values aside.
	void course_test_this_agent(const fixture_agents& aAgents)
	{
		{
			auto       c      = course{ aAgents.Claude, core::agent_protocol::claude_stream_json, { } };
			const auto passed = c.test(c.entry());
			std::cout << "Test this agent, Standard: " << marks(passed.Row) << ' ' << said(passed.Result) << '\n';
			expect(passed.Row.passed() && passed.Launch.SkillsAsked, "Test this agent: on Standard every check passes, the skill among them");
			const auto  preview = application::preview_entry_launch(c.entry(), application::launch_run_kind::review, { }, application::current_agent_host_platform());
			const auto& ran     = passed.Launch.Request.Arguments;
			auto        same    = preview.Arguments.size() == ran.size() && !preview.Refusal;
			for (auto index = std::size_t{ 0U }; same && index < ran.size(); ++index) {
				same = preview.Arguments[index] == ran[index] || preview.Arguments[index].find("\u2039") != std::string::npos;
				if (!same) {
					std::cout << "preview differs at " << index << ": " << preview.Arguments[index] << " / " << ran[index] << '\n';
				}
			}
			expect(same, "AC03: the tab's review is the list the test started, host-made values aside");
		}
		{
			auto       c    = course{ aAgents.Claude, core::agent_protocol::claude_stream_json, quirk("drops-system-prompt") };
			const auto lost = c.test(c.entry());
			std::cout << "Test this agent, drops-system-prompt: " << marks(lost.Row) << '\n';
			expect(lost.Row.FirstFailure == core::launch_test_check::instructions && lost.Row.Remedy == core::launch_remedy::instructions_in_message,
				   "Test this agent: instructions that never arrive fail Instructions and name the message");
			auto message         = c.entry();
			message.Instructions = core::agent_instruction_delivery::message;
			expect(c.test(message).Row.passed(), "Test this agent: in the message every check passes");
		}
#if defined(_WIN32)
		{
			auto       c     = course{ aAgents.Claude, core::agent_protocol::claude_stream_json, quirk("enters-its-own-folder") };
			const auto moved = c.test(c.entry());
			expect(moved.Launch.Request.ReadOnlyTools && !moved.Launch.Request.Grant
					   && moved.Launch.Request.ExpectedWorkingDirectories == std::vector{ c.workspace() }
					   && moved.Row.FirstFailure == core::launch_test_check::folder
					   && moved.Result.ProtocolFailure == application::agent_protocol_failure::working_directory_mismatch,
				   "Test this agent: the Windows read-only launch fails Folder when the launcher reports a different workspace");
			auto needsScratch          = c.entry();
			needsScratch.Launch        = claude_launcher();
			needsScratch.Launch->Yours = { { .After = core::launch_part::print, .Arguments = { "--workdir={scratch}" } } };
			const auto refused         = c.test(needsScratch);
			expect(refused.Result.Outcome == application::agent_run_outcome::failed_to_start
					   && refused.Result.StandardError == "the folder this launch names is unavailable",
				   "Test this agent: a Windows launch requiring a scratch grant is refused before it starts");
		}
#else
		{
			auto c           = course{ aAgents.Claude, core::agent_protocol::claude_stream_json, quirk("separate-folder-is-start") };
			auto separate    = c.entry();
			separate.Launch  = core::launch_profile{ .Base = core::launch_standard::claude_launcher, .Folders = core::launch_value_form::separate };
			const auto moved = c.test(separate);
			std::cout << "Test this agent, separate-folder-is-start: " << marks(moved.Row) << '\n';
			expect(moved.Row.FirstFailure == core::launch_test_check::folder && moved.Row.Remedy == core::launch_remedy::write_folders_joined,
				   "Test this agent: a run started in its scratch folder fails Folder and names --add-dir=PATH");
			// [[BPR-2485]]. Find a command line that works: the offered edits
			// tried in order, a launch each, stopping at the row that passes.
			auto       launches = std::size_t{ 1U };
			const auto rows     = application::find_working_launch(separate, application::observe_launch_test(moved.Result, moved.Launch), [&c, &launches](const core::agent_entry& aTried) {
				++launches;
				const auto tested = c.test(aTried);
				return std::optional{ application::observe_launch_test(tested.Result, tested.Launch) };
			});
			std::cout << "Find a command line that works, separate-folder-is-start: " << rows.size() << " row(s), first " << (rows.empty() ? "none" : std::string{ core::stable_name(rows.front().Remedy) }) << '\n';
			expect(rows.size() == 1U && rows.front().Remedy == core::launch_remedy::write_folders_joined && rows.front().Row.passed() && launches <= core::launch_find_most_requests,
				   "Find a command line that works: --add-dir=PATH passes and the search stops there");
			expect(rows.front().Entry.Identity == separate.Identity && !rows.front().Entry.Launch.has_value(), "Use this saves Standard for a launcher, with the agent's identity");
		}
#endif
		{
			auto c     = course{ aAgents.Claude, core::agent_protocol::claude_stream_json, quirk("print-first") };
			auto order = core::resolved_launch_order(claude_launcher());
			std::erase(order, core::launch_part::print);
			order.insert(std::ranges::find(order, core::launch_part::settings_read), core::launch_part::print);
			auto launch     = claude_launcher();
			launch.Order    = order;
			const auto late = c.test(with_launch(c.entry(), launch));
			std::cout << "Test this agent, print-first: " << marks(late.Row) << '\n';
			expect(late.Row.FirstFailure == core::launch_test_check::signed_in && late.Row.Remedy == core::launch_remedy::print_first,
				   "Test this agent: print mode late fails Signed in and names print first");
		}
		{
			auto       c       = course{ aAgents.Claude, core::agent_protocol::claude_stream_json, quirk("drops-plugin-folder") };
			const auto dropped = c.test(c.entry());
			std::cout << "Test this agent, drops-plugin-folder: " << marks(dropped.Row) << '\n';
			expect(dropped.Row.FirstFailure == core::launch_test_check::skills && dropped.Row.Remedy == core::launch_remedy::skills_copied,
				   "Test this agent: a skill that never loads fails Skills and names the copy");
		}
		{
			auto       c     = course{ aAgents.Codex, core::agent_protocol::codex_jsonl_exec, { } };
			const auto codex = c.test(c.entry());
			std::cout << "Test this agent, Codex: " << marks(codex.Row) << ' ' << said(codex.Result) << '\n';
			expect(codex.Row.passed(), "Test this agent: Codex on its Standard passes");
		}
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
		const auto lost = [](const application::agent_run_result& aResult) { return answer_text(aResult).find("No instruction marker arrived.") != std::string::npos; };
		remedy_step(c, c.entry(), run, core::launch_failure::instructions_missing, core::launch_remedy::instructions_in_message, "BPR-2140", lost);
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
		remedy_step(c, c.entry(), run, core::launch_failure::instructions_missing, core::launch_remedy::instructions_in_message, "BPR-2305",
					[](const application::agent_run_result& aResult) { return answer_text(aResult).find("No instruction marker arrived.") != std::string::npos; });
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
		remedy_step(c, c.entry(), run, application::launch_failure_of(old), core::launch_remedy::skills_copied, "BPR-2463",
					[](const application::agent_run_result& aResult) { return aResult.ProtocolFailure == application::agent_protocol_failure::skills_not_loaded; });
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
		remedy_step(c, with_launch(c.entry(), sends), writing, application::launch_failure_of(old), core::launch_remedy::writing_settings_not_sent, "BPR-2259", signed_out);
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
		// [[BPR-2485]], AC10. The fix is the reviewer's own argument taken
		// out; no edit of the profile's shape is offered.
		const auto bare = application::offered_launch_remedies(with_launch(c.entry(), launch), *application::launch_failure_of(old));
		expect(std::ranges::none_of(bare, core::launch_remedy_edits), "BPR-1375: no Fix is offered");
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
		remedy_step(c, c.entry(), run, application::launch_failure_of(old), core::launch_remedy::work_folder_joined, "BPR-2441",
					[](const application::agent_run_result& aResult) { return !answered(aResult); });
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
		expect(!application::launch_failure_of(byHand), "BPR-2437: a search is no launch failure; no Fix is offered");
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
		// [[BPR-2485]]. Started in some other folder: no one-press fix, only
		// the pointer to the reviewer's own {workspace} option.
		expect(application::launch_failure_of(old) == core::launch_failure::started_elsewhere
				   && application::offered_launch_remedies(c.entry(), core::launch_failure::started_elsewhere) == std::vector{ core::launch_remedy::workspace_option },
			   "BPR-2440: no Fix; the words point at an option with {workspace}");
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

	/// RFC-BPR-0134 AC16, AC18, AC19 ([[BPR-2488]]). A custom agent that
	/// speaks Antigravity's ACP, whose Program is a launcher (the fixture as
	/// `agy`, in a folder of its own, recording what it read) and whose own
	/// arguments choose the fall back it logs: it starts on Standard
	/// (Antigravity ACP), is not qualified as written, and each start is
	/// checked after its session opens and before anything is sent.
	void course_bpr_2488(const fixture_agents& aAgents)
	{
		const auto copies   = tests::make_scratch_directory("bpr-launch-antigravity");
		const auto owned    = tests::scratch_guard{ copies };
		const auto launcher = copies / std::filesystem::path{ aAgents.Agy }.filename();
		std::filesystem::copy_file(aAgents.Agy, launcher);
		{
			auto record = std::ofstream{ launcher.parent_path() / "acp-record" };
			record << "record\n";
		}
		const auto received = [&launcher] {
			auto in = std::ifstream{ launcher.parent_path() / "acp-received.log", std::ios::binary };
			return std::string{ std::istreambuf_iterator<char>{ in }, std::istreambuf_iterator<char>{ } };
		};
		const auto record  = core::antigravity_qualification{ .Platform          = application::current_agent_host_platform(),
															  .Scope             = core::agent_review_scope::review_context,
															  .Versions          = { "1.5.20-fixture" },
															  .LaunchArguments   = { "--fixture-no-customizations", "--agent=bpr-review" },
															  .OwnSettingsFolder = true };
		auto       here    = course{ launcher.string(), core::agent_protocol::antigravity_acp, { } };
		here.Record        = record;
		const auto& custom = here.entry();
		expect(!custom.Preset && core::entry_launch_profile(custom) && core::entry_launch_profile(custom)->Base == core::launch_standard::antigravity_acp, "a custom agent that speaks Antigravity's ACP starts on Standard (Antigravity ACP)");
		const auto records = std::vector<core::antigravity_qualification>{ record };
		const auto preview = application::preview_entry_launch(custom, application::launch_run_kind::question, records, record.Platform);
		expect(!preview.Refusal && preview.Standing == core::antigravity_launch_standing::not_qualified_as_written, "and is not qualified as written, a launcher not being the program a course ran");
		const auto plain = here.run(custom, { });
		expect(answered(plain), "its start says what was set up, and it answers: " + said(plain));
		expect(std::filesystem::exists(here.settings() / "antigravity-cli" / "log"), "it wrote its start log in BetterPullReview's folder");

		const auto refused = [&](const std::string_view aQuirk, const core::antigravity_start_refusal aExpected) {
			std::filesystem::remove(launcher.parent_path() / "acp-received.log");
			const auto previousSettings = here.settings();
			auto       entry            = custom;
			entry.Arguments             = quirk(aQuirk);
			const auto result           = here.run(entry, { });
			expect(here.settings() != previousSettings, "each negative start uses its own settings tree");
			expect(result.Outcome == application::agent_run_outcome::protocol_failure && result.ProtocolFailure == application::agent_protocol_failure::start_refused
					   && result.RefusalReason.starts_with(core::antigravity_start_refusal_words(aExpected).substr(0U, 40U)),
				   std::string{ aQuirk } + ": refused with the fact named: " + said(result) + " refusal=" + result.RefusalReason);
			const auto log = received();
			expect(log.find("session/new") != std::string::npos && log.find("session/prompt") == std::string::npos, std::string{ aQuirk } + ": the session opened and nothing was sent");
			expect(result.RefusalReason.find("example.invalid") == std::string::npos && result.StandardError.find("example.invalid") == std::string::npos,
				   std::string{ aQuirk } + ": no line of the log leaves the reader");
			// AC16, AC18: the launch report says the standing and the fact.
			const auto report = application::launch_report(entry, application::launch_report_facts_of(result, application::launch_run_kind::question), false);
			expect(report.find("Check at start: " + std::string{ core::stable_name(aExpected) } + "\n") != std::string::npos && report.find("Antigravity launch: ") != std::string::npos
					   && report.find("the qualified launch for") == std::string::npos && report.find("example.invalid") == std::string::npos,
				   std::string{ aQuirk } + ": the launch report says which fact, and the standing: " + report);
		};
		refused("relative-settings-folder-falls-back", core::antigravity_start_refusal::folder_not_used);
		refused("settings-fail-to-load", core::antigravity_start_refusal::settings_not_loaded);
		refused("unknown-agent-falls-back", core::antigravity_start_refusal::agent_not_loaded);
		refused("drops-agent-option", core::antigravity_start_refusal::agent_not_loaded);
		refused("starts-in-auto", core::antigravity_start_refusal::auto_mode);

		// AC16: the reviewer's own argument naming a second agent cannot be
		// saved, and a launch whose rendering does not say what the record
		// says is not started: the entry process renders each launch again,
		// and each rendering is checked against the record.
		auto contradicting   = custom;
		auto launch          = *core::entry_launch_profile(custom);
		launch.Yours         = { core::launch_yours{ .After = core::launch_part::review_agent, .Arguments = { "--agent=default" } } };
		contradicting.Launch = launch;
		expect(core::inspect_agent_entry(contradicting).has_value(), "a profile that contradicts the record cannot be saved");
		auto request = here.build({ });
		expect(request.Qualification && application::render_agent_launch(request), "the launch the record admitted renders");
		request.Rendered->Intent.ReviewAgent = { "--agent=default" };
		expect(!application::render_agent_launch(request), "and one that no longer says what the record says is not started");
		// The version admission it shares with Antigravity CLI added as itself.
		auto other     = record;
		other.Versions = { "1.5.21" };
		here.Record    = other;
		std::filesystem::remove(launcher.parent_path() / "acp-received.log");
		const auto unadmitted = here.run(custom, { });
		expect(unadmitted.ProtocolFailure == application::agent_protocol_failure::unsupported_version && received().find("session/new") == std::string::npos,
			   "a version no record names opens no session: " + said(unadmitted));
	}

	/// RFC-BPR-0134 ([[BPR-2495]]). The remedies for Antigravity's check at
	/// start, and Test this agent's Restrictions column, through a custom
	/// agent whose Program is a launcher (the fixture as `agy`) that passes
	/// the settings folder on only directly after `acp`, or `--agent` only
	/// last. A command line that moved either is refused at start with the
	/// fact named; the failure offers the move back (Try this fix answers
	/// once, Keep this fix keeps it with the agent's identity); the test
	/// fails Restrictions and Find a command line that works finds the same
	/// move. On Standard nothing is left to offer.
	void course_bpr_2495(const fixture_agents& aAgents)
	{
		const auto copies   = tests::make_scratch_directory("bpr-antigravity-launch-test");
		const auto owned    = tests::scratch_guard{ copies };
		const auto launcher = copies / std::filesystem::path{ aAgents.Agy }.filename();
		std::filesystem::copy_file(aAgents.Agy, launcher);
		{
			auto record = std::ofstream{ launcher.parent_path() / "acp-record" };
			record << "record\n";
		}
		const auto received = [&launcher] {
			auto in = std::ifstream{ launcher.parent_path() / "acp-received.log", std::ios::binary };
			return std::string{ std::istreambuf_iterator<char>{ in }, std::istreambuf_iterator<char>{ } };
		};
		const auto record  = core::antigravity_qualification{ .Platform          = application::current_agent_host_platform(),
															  .Scope             = core::agent_review_scope::review_context,
															  .Versions          = { "1.5.20-fixture" },
															  .LaunchArguments   = { "--fixture-no-customizations", "--agent=bpr-review" },
															  .OwnSettingsFolder = true };
		const auto refused = [](const application::agent_run_result& aResult) {
			return aResult.Outcome == application::agent_run_outcome::protocol_failure && aResult.ProtocolFailure == application::agent_protocol_failure::start_refused;
		};
		const auto standard = core::standard_launch_profile(core::launch_standard::antigravity_acp);
		const auto moved    = [&standard](std::vector<core::launch_part> aOrder) {
			auto profile  = standard;
			profile.Order = std::move(aOrder);
			return profile;
		};
		using part = core::launch_part;

		// The folder after the restrictions, through a launcher that reads it
		// only directly after `acp`.
		{
			auto here         = course{ launcher.string(), core::agent_protocol::antigravity_acp, quirk("folder-must-follow-acp") };
			here.Record       = record;
			const auto late   = with_launch(here.entry(), moved({ part::subcommand, part::restrictions, part::settings_folder, part::review_agent }));
			const auto before = here.run(late, { });
			std::cout << "BPR-2495 folder late: " << said(before) << " refusal=" << before.RefusalReason << '\n';
			expect(refused(before) && before.StartRefusal == core::antigravity_start_refusal::folder_not_used && received().find("session/prompt") == std::string::npos,
				   "BPR-2495: the folder written late is not used, refused at start with nothing sent");
			remedy_step(here, late, { }, application::launch_failure_of(before), core::launch_remedy::settings_folder_first, "BPR-2495 folder", refused);
			// On Standard the folder is already first: no edit, and the card
			// says why.
			expect(application::offered_launch_remedies(here.entry(), core::launch_failure::antigravity_folder_not_used).empty(), "BPR-2495: on Standard nothing is left to offer for the folder");

			// Test this agent: Restrictions fails with the fact, Find finds the move.
			const auto tested = here.test(late);
			std::cout << "Test this agent, folder late: " << marks(tested.Row) << ' ' << said(tested.Result) << '\n';
			expect(tested.Launch.RestrictionsAsked && tested.Row.FirstFailure == core::launch_test_check::restrictions && tested.Row.Remedy == core::launch_remedy::settings_folder_first,
				   "Test this agent: a start the check refuses fails Restrictions and names the folder first");
			auto       launches = std::size_t{ 1U };
			const auto rows     = application::find_working_launch(late, application::observe_launch_test(tested.Result, tested.Launch), [&here, &launches](const core::agent_entry& aTried) {
				++launches;
				const auto again = here.test(aTried);
				return std::optional{ application::observe_launch_test(again.Result, again.Launch) };
			});
			expect(rows.size() == 1U && rows.front().Remedy == core::launch_remedy::settings_folder_first && rows.front().Row.passed() && launches <= core::launch_find_most_requests,
				   "Find a command line that works: the folder first passes and the search stops there");
			const auto good = here.test(here.entry());
			std::cout << "Test this agent, Antigravity Standard: " << marks(good.Row) << ' ' << said(good.Result) << '\n';
			expect(good.Row.passed() && good.Row.Marks.at(static_cast<std::size_t>(core::launch_test_check::restrictions)) == core::launch_test_mark::passed
					   && good.Row.Marks.at(static_cast<std::size_t>(core::launch_test_check::folder)) == core::launch_test_mark::not_reached,
				   "Test this agent: on Standard the check at start passes in one launch, the folder a dash");
		}
		// The agent before the restrictions, through a launcher that passes
		// `--agent` on only last.
		{
			auto here         = course{ launcher.string(), core::agent_protocol::antigravity_acp, quirk("agent-must-be-last") };
			here.Record       = record;
			const auto early  = with_launch(here.entry(), moved({ part::subcommand, part::settings_folder, part::review_agent, part::restrictions }));
			const auto before = here.run(early, { });
			std::cout << "BPR-2495 agent early: " << said(before) << " refusal=" << before.RefusalReason << '\n';
			expect(refused(before) && before.StartRefusal == core::antigravity_start_refusal::agent_not_loaded, "BPR-2495: the agent written early does not load, refused at start");
			remedy_step(here, early, { }, application::launch_failure_of(before), core::launch_remedy::review_agent_last, "BPR-2495 agent", refused);
		}
		// Settings that did not load: not an edit.
		{
			auto here         = course{ launcher.string(), core::agent_protocol::antigravity_acp, quirk("settings-fail-to-load") };
			here.Record       = record;
			const auto result = here.run(here.entry(), { });
			const auto fact   = application::launch_failure_of(result);
			expect(refused(result) && fact == core::launch_failure::antigravity_settings_not_applied && application::offered_launch_remedies(here.entry(), *fact).empty(),
				   "BPR-2495: settings that did not load offer no Fix");
			const auto tested = here.test(here.entry());
			expect(tested.Row.FirstFailure == core::launch_test_check::restrictions && tested.Row.Remedy == core::launch_remedy::none,
				   "Test this agent: settings that did not load fail Restrictions with nothing to change");
		}
	}
} // namespace

auto main(int argc, char** argv) -> int
try {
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
	const auto agents = fixture_agents{ .Claude = (folder / ("claude" + suffix)).string(), .Codex = (folder / ("codex" + suffix)).string(), .Agy = (folder / ("agy" + suffix)).string() };
	expect(std::filesystem::is_regular_file(agents.Claude) && std::filesystem::is_regular_file(agents.Codex) && std::filesystem::is_regular_file(agents.Agy), "the fixture agent is built as claude, codex and agy");
	course_bpr_2467(agents);
	course_bpr_2306(agents);
	course_bpr_2142(agents);
	course_test_this_agent(agents);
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
	course_bpr_2488(agents);
	course_bpr_2495(agents);
	std::cout << "launch-quirk-courses:pass\n";
	return EXIT_SUCCESS;
} catch (...) {
	return bpr::tests::failing_exit();
}
