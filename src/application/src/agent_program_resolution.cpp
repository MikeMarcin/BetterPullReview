#include "bpr/application/agent_program_resolution.hpp"

#include <utility>

namespace bpr::application {
	namespace {
		/// The shipped profiles name their program with no folder; a test
		/// profile, or anything else that names its program by path, is left
		/// as it is.
		[[nodiscard]] auto bare_program(const std::string_view aExecutable) noexcept -> bool
		{
			return !aExecutable.empty() && aExecutable.find_first_of("/\\") == std::string_view::npos;
		}

		[[nodiscard]] auto refused(const agent_launch_request& aRequest, std::string aMessage) -> agent_run_result
		{
			return { .Session = aRequest.Session, .Outcome = agent_run_outcome::failed_to_start, .StandardError = std::move(aMessage), .Run = aRequest.Run, .Metadata = aRequest.Metadata };
		}

	} // namespace

	auto describe_program_refusal(const core::setup_agent aAgent, const std::string_view aPath, const core::agent_wrapper_refusal aRefusal) -> std::string
	{
		const auto* const owner = aAgent == core::setup_agent::codex ? "Codex program " : "Plain-text harness program ";
		return owner + std::string{ aPath } + ": " + std::string{ core::describe(aRefusal) };
	}

	void agent_program_source::set(const core::setup_agent aAgent, std::string aPath)
	{
		const std::scoped_lock lock{ Mutex };
		if (aAgent == core::setup_agent::codex) {
			Codex = std::move(aPath);
		} else if (aAgent == core::setup_agent::plain_text_harness) {
			PlainText = std::move(aPath);
		}
	}

	auto agent_program_source::current(const core::setup_agent aAgent) const -> std::string
	{
		const std::scoped_lock lock{ Mutex };
		if (aAgent == core::setup_agent::codex) {
			return Codex;
		}
		if (aAgent == core::setup_agent::plain_text_harness) {
			return PlainText;
		}
		return { };
	}

	located_agent_process::located_agent_process(agent_process_port& aInner, std::shared_ptr<const agent_program_source> aSource, agent_wrapper_inspector aInspect,
												 agent_program_locator aLocate)
		: Inner{ aInner }
		, Source{ std::move(aSource) }
		, Inspect{ std::move(aInspect) }
		, Locate{ std::move(aLocate) }
	{ }

	auto located_agent_process::run(const agent_launch_request& aRequest, const int aTimeoutMilliseconds, const agent_output_sink& aSink, std::stop_token aStop)
		-> agent_run_result
	{
		const auto agent = core::setup_agent_of(aRequest.Protocol);
		if (agent == core::setup_agent::claude_code || !bare_program(aRequest.Executable)) {
			return Inner.run(aRequest, aTimeoutMilliseconds, aSink, std::move(aStop));
		}
		auto saved = Source ? Source->current(agent) : std::string{ };
		if (!saved.empty()) {
			// Inspected again at every launch: a program removed or no longer
			// runnable since it was saved ends the request and starts nothing.
			auto refusal = std::optional{ core::agent_wrapper_refusal::missing };
			try {
				if (Inspect) {
					refusal = Inspect(saved);
				}
			} catch (...) { }
			if (refusal) {
				return refused(aRequest, describe_program_refusal(agent, saved, *refusal));
			}
			auto located       = aRequest;
			located.Executable = std::move(saved);
			return Inner.run(located, aTimeoutMilliseconds, aSink, std::move(aStop));
		}
		if (agent == core::setup_agent::plain_text_harness) {
			return refused(aRequest, std::string{ plain_text_harness_unset_message });
		}
		// Looked for again at every launch: a `codex` (or [[BPR-2423]]
		// Antigravity's `agy`) removed or replaced since setup found it is not
		// the one that runs.
		const auto antigravity = agent == core::setup_agent::antigravity_cli;
		auto       found       = std::optional<core::agent_search_candidate>{ };
		try {
			if (Locate) {
				found = Locate(antigravity ? core::agent_program::antigravity : core::agent_program::codex);
			}
		} catch (...) { }
		if (!found) {
			return refused(aRequest, std::string{ antigravity ? antigravity_not_found_message : codex_not_found_message });
		}
		auto located       = aRequest;
		located.Executable = std::move(found->Path);
		return Inner.run(located, aTimeoutMilliseconds, aSink, std::move(aStop));
	}

	void located_agent_process::cancel() noexcept { Inner.cancel(); }

	void agent_entry_source::set(std::vector<core::agent_entry> aEntries)
	{
		const std::scoped_lock lock{ Mutex };
		Entries = std::move(aEntries);
	}

	auto agent_entry_source::current() const -> std::vector<core::agent_entry>
	{
		const std::scoped_lock lock{ Mutex };
		return Entries;
	}

	agent_entry_process::agent_entry_process(agent_process_port& aDirect, agent_process_port& aOthers, std::shared_ptr<const agent_entry_source> aSource,
											 agent_wrapper_inspector aInspect, claude_locator aClaude, agent_program_locator aLocate)
		: Direct{ aDirect }
		, Others{ aOthers }
		, Source{ std::move(aSource) }
		, Inspect{ std::move(aInspect) }
		, Claude{ std::move(aClaude) }
		, Locate{ std::move(aLocate) }
	{ }

	auto agent_entry_process::run(const agent_launch_request& aRequest, const int aTimeoutMilliseconds, const agent_output_sink& aSink, std::stop_token aStop)
		-> agent_run_result
	{
		if (!core::is_agent_entry_profile(aRequest.Profile)) {
			return Others.run(aRequest, aTimeoutMilliseconds, aSink, std::move(aStop));
		}
		const auto  entries = Source ? Source->current() : std::vector<core::agent_entry>{ };
		const auto* entry   = core::entry_of_profile(entries, aRequest.Profile);
		if (entry == nullptr || entry->Protocol != aRequest.Protocol) {
			return refused(aRequest, std::string{ agent_entry_removed_message });
		}
		auto program = entry->Program;
		if (program.empty()) {
			// A popular agent's own program, looked for again at every launch.
			try {
				if (entry->Preset == core::setup_agent::claude_code && Claude) {
					if (auto found = Claude()) {
						program = std::move(found->Path);
					}
				} else if (entry->Preset == core::setup_agent::codex && Locate) {
					if (auto found = Locate(core::agent_program::codex)) {
						program = std::move(found->Path);
					}
				} else if (entry->Preset == core::setup_agent::antigravity_cli && Locate) {
					// [[BPR-2423]]. Antigravity's own `agy`, never Codex's.
					if (auto found = Locate(core::agent_program::antigravity)) {
						program = std::move(found->Path);
					}
				}
			} catch (...) { }
			if (program.empty()) {
				return refused(aRequest, entry->Preset == core::setup_agent::claude_code ? std::string{ claude_not_found_message } : entry->Preset == core::setup_agent::antigravity_cli ? std::string{ antigravity_not_found_message }
																																														 : std::string{ codex_not_found_message });
			}
		} else {
			auto refusal = std::optional{ core::agent_wrapper_refusal::missing };
			try {
				if (Inspect) {
					refusal = Inspect(program);
				}
			} catch (...) { }
			if (refusal) {
				return refused(aRequest, entry->Name + " program " + program + ": " + std::string{ core::describe(*refusal) });
			}
		}
		auto launched       = aRequest;
		launched.Executable = std::move(program);
		// [[BPR-2259]] (owner, 2026-11-18: Enhance said Claude isn't signed in
		// although their custom agent had just drafted the comment). Claude
		// keeps only the last `--settings` it is given, and a custom agent's
		// sign-in can ride in its own: in its arguments, which come first, or
		// in a wrapper that puts its own before the ones it passes on. This
		// app's writing settings then replaced it, and the run got a 401. A
		// custom agent's writing and read-only runs keep its own settings, as
		// its Agent tab runs do; the tool and MCP checks still read Claude's
		// init frame, and auto-memory stays off through the environment.
		// RFC-BPR-0134 ([[BPR-2480]]): that is now the entry's Standard,
		// Standard for a launcher, which does not send the writing settings.
		// [[BPR-2481]]: or the entry's own launch profile, which differs from
		// it. The entry's own arguments are the rendering's first part, and
		// the argument checks read the list as it is started.
		if (launched.Rendered) {
			if (auto launch = core::entry_launch_profile(*entry); launch && core::protocol_of(launch->Base) == launched.Protocol) {
				// RFC-BPR-0134 ([[BPR-2485]], AC09). Try this fix: one run on
				// the entry's own Standard with one edit, checked as a
				// saved profile is; the entry is not changed.
				if (const auto& tried = launched.Rendered->Tried; tried && tried->Base == launch->Base) {
					if (core::inspect_launch_profile(*tried)) {
						return refused(aRequest, std::string{ agent_launch_unsafe_message });
					}
					launch = *tried;
				}
				launched.Rendered->Profile = std::move(*launch);
			}
			launched.Rendered->Fixed = entry->Arguments;
			if (!render_agent_launch(launched)) {
				return refused(aRequest, std::string{ agent_launch_unsafe_message });
			}
		} else {
			launched.Arguments.insert(launched.Arguments.begin(), entry->Arguments.begin(), entry->Arguments.end());
		}
		auto result = Direct.run(launched, aTimeoutMilliseconds, aSink, std::move(aStop));
		// RFC-BPR-0134 ([[BPR-2484]]). A failure whose startup report names
		// another version than the agent's last test adds one line: it costs
		// nothing and is usually the news.
		if (entry->LastTest && result.Outcome != agent_run_outcome::success && result.Outcome != agent_run_outcome::cancelled && !result.RefusalReason.empty()) {
			if (const auto reported = claude_init_version(result); core::launch_test_version_changed(*entry->LastTest, reported)) {
				result.RefusalReason += " " + agent_version_changed_words(entry->LastTest->Version, reported);
			}
		}
		return result;
	}

	auto agent_version_changed_words(const std::string_view aTested, const std::string_view aReported) -> std::string
	{
		return "Its version changed since it was last tested (" + std::string{ aTested } + " to " + std::string{ aReported } + ").";
	}

	void agent_entry_process::cancel() noexcept { Others.cancel(); }
} // namespace bpr::application
