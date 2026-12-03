/// \file
/// \brief [[BPR-1748]], RFC-BPR-0092. The agent setup's rows, its
/// choice without asking, the status check's effect and the step order.

#include "bpr/core/agent_setup.hpp"

#include <cstdlib>
#include <iostream>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr;
	using core::agent_detection;
	using core::agent_found_how;
	using core::agent_setup_failure;
	using core::agent_setup_row;
	using core::codex_protocol_choice;
	using core::setup_agent;
	using core::setup_check_state;
	using core::setup_step;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	[[nodiscard]] auto github_com() -> core::agent_host_policy
	{
		return core::built_in_agent_policy(core::git_host_id{ 1U }, core::built_in_agent_host_kind::github_com);
	}

	[[nodiscard]] auto ghes() -> core::agent_host_policy
	{
		return core::built_in_agent_policy(core::git_host_id{ 2U }, core::built_in_agent_host_kind::explicit_ghes);
	}

	/// A host that maps a policy without Codex: what explicit GHES was before
	/// [[BPR-2305]], kept to prove a refused agent still has its row.
	[[nodiscard]] auto without_codex() -> core::agent_host_policy
	{
		return core::agent_host_policy{ .Host = core::git_host_id{ 3U }, .Allowed = { core::claude_stream_json_profile_id, core::external_terminal_profile_id } };
	}

	[[nodiscard]] auto agents(const std::vector<agent_setup_row>& aRows) -> std::vector<setup_agent>
	{
		auto result = std::vector<setup_agent>{ };
		for (const auto& row : aRows) {
			result.push_back(row.Agent);
		}
		return result;
	}

	void test_names_and_profiles()
	{
		expect(core::plain_name(setup_agent::claude_code) == "Claude Code", "Claude by its plain name (Q4)");
		expect(core::plain_name(setup_agent::codex) == "Codex", "Codex by its plain name (Q4)");
		expect(core::plain_name(setup_agent::plain_text_harness) == "A harness that reads plain text", "the external terminal protocol, said plainly");
		expect(core::setup_agent_of(core::agent_protocol::codex_app_server) == setup_agent::codex
				   && core::setup_agent_of(core::agent_protocol::codex_jsonl_exec) == setup_agent::codex,
			   "both Codex protocols are one agent");
		expect(core::setup_agent_of(core::agent_protocol::external_terminal) == setup_agent::plain_text_harness, "the external terminal is the plain-text harness");
		expect(core::setup_profile(setup_agent::codex, codex_protocol_choice::app_server) == core::codex_app_server_profile_id, "App Server is Codex's default profile");
		expect(core::setup_profile(setup_agent::codex, codex_protocol_choice::jsonl) == core::codex_jsonl_profile_id, "JSONL when chosen in Settings");
		expect(core::setup_profile(setup_agent::claude_code, codex_protocol_choice::jsonl) == core::claude_stream_json_profile_id, "the Codex choice leaves Claude alone");
		auto names = std::set<std::string_view>{ };
		for (const auto agent : { setup_agent::claude_code, setup_agent::codex, setup_agent::plain_text_harness, setup_agent::antigravity_cli }) {
			names.insert(core::stable_name(agent));
		}
		expect(names.size() == core::setup_agent_count, "each setup agent has its own stable name");
	}

	void test_rows()
	{
		const auto profiles = core::built_in_agent_profiles();
		const auto found    = std::vector<agent_detection>{
			{ .Agent = setup_agent::codex, .Path = "/Users/me/.local/bin/codex", .How = agent_found_how::usual_folder },
			{ .Agent = setup_agent::plain_text_harness, .Path = "/opt/harness", .How = agent_found_how::on_path },
			{ .Agent = setup_agent::claude_code, .Path = "/opt/homebrew/bin/claude", .How = agent_found_how::on_path },
			{ .Agent = setup_agent::claude_code, .Path = "/usr/local/bin/claude", .How = agent_found_how::usual_folder },
		};
		const auto rows = core::agent_setup_rows(found, profiles, github_com(), codex_protocol_choice::app_server);
		expect(agents(rows) == std::vector{ setup_agent::claude_code, setup_agent::codex }, "Claude Code first, then Codex; a searched-for plain-text harness is dropped");
		expect(rows.front().Path == "/opt/homebrew/bin/claude" && rows.front().How == agent_found_how::on_path, "an agent's first detection is its row");
		expect(rows.back().Profile == core::codex_app_server_profile_id, "Codex launches its chosen protocol's profile");
		expect(rows.front().Verdict.Permitted && rows.back().Verdict.Permitted, "github.com permits both");

		const auto jsonl = core::agent_setup_rows(found, profiles, github_com(), codex_protocol_choice::jsonl);
		expect(jsonl.back().Profile == core::codex_jsonl_profile_id, "the Codex row follows the protocol setting");

		const auto saved     = std::vector<agent_detection>{ { .Agent = setup_agent::plain_text_harness, .Path = "/opt/harness", .How = agent_found_how::saved_program } };
		const auto harnessed = core::agent_setup_rows(saved, profiles, github_com(), codex_protocol_choice::app_server);
		expect(agents(harnessed) == std::vector{ setup_agent::plain_text_harness }, "the plain-text harness is offered once its program is chosen");

		// [[BPR-2305]] (owner, 2026-11-19). Explicit GHES permits Codex.
		const auto onGhes = core::agent_setup_rows(found, profiles, ghes(), codex_protocol_choice::app_server);
		expect(agents(onGhes) == std::vector{ setup_agent::claude_code, setup_agent::codex } && onGhes.front().Verdict.Permitted && onGhes.back().Verdict.Permitted,
			   "explicit GHES permits Claude and Codex");
		const auto ghesJsonl = core::agent_setup_rows(found, profiles, ghes(), codex_protocol_choice::jsonl);
		expect(ghesJsonl.back().Profile == core::codex_jsonl_profile_id && ghesJsonl.back().Verdict.Permitted, "and Codex JSONL there");
		const auto refusing = core::agent_setup_rows(found, profiles, without_codex(), codex_protocol_choice::app_server);
		expect(agents(refusing) == std::vector{ setup_agent::claude_code, setup_agent::codex }, "a forbidden agent keeps its row");
		expect(!refusing.back().Verdict.Permitted && refusing.back().Verdict.Refusal == core::agent_invocation_refusal::profile_forbidden_on_host,
			   "a host that forbids Codex refuses it and says why");
		expect(core::agent_setup_rows(found, profiles, std::nullopt, codex_protocol_choice::app_server).front().Verdict.Refusal == core::agent_invocation_refusal::host_not_mapped,
			   "an unmapped host permits nothing");

		const auto bad = std::vector<agent_detection>{ { .Agent = setup_agent::claude_code, .Path = "" },
													   { .Agent = setup_agent::codex, .Path = std::string(core::maximum_agent_text_bytes + 1U, 'a') } };
		expect(core::agent_setup_rows(bad, profiles, github_com(), codex_protocol_choice::app_server).empty(), "an empty or over-long path is not a row");
		expect(core::agent_setup_rows(found, { }, github_com(), codex_protocol_choice::app_server).empty(), "an agent whose profile is not installed is not a row");
	}

	void test_choice()
	{
		const auto profiles = core::built_in_agent_profiles();
		const auto claude   = agent_detection{ .Agent = setup_agent::claude_code, .Path = "/opt/homebrew/bin/claude" };
		const auto codex    = agent_detection{ .Agent = setup_agent::codex, .Path = "/opt/homebrew/bin/codex" };
		const auto one      = core::agent_setup_rows(std::vector{ claude }, profiles, github_com(), codex_protocol_choice::app_server);
		const auto both     = core::agent_setup_rows(std::vector{ claude, codex }, profiles, github_com(), codex_protocol_choice::app_server);
		expect(core::choose_setup_agent(one, std::nullopt) == setup_agent::claude_code, "one found agent is chosen without asking");
		expect(!core::choose_setup_agent(both, std::nullopt), "two found agents wait for the reviewer");
		expect(core::choose_setup_agent(both, setup_agent::codex) == setup_agent::codex, "a saved choice that is still found wins");
		expect(core::choose_setup_agent(one, setup_agent::codex) == setup_agent::claude_code, "a saved choice that is gone gives way to the only found agent");
		expect(!core::choose_setup_agent({ }, setup_agent::claude_code), "nothing found chooses nothing");
		const auto refusing = core::agent_setup_rows(std::vector{ claude, codex }, profiles, without_codex(), codex_protocol_choice::app_server);
		expect(core::choose_setup_agent(refusing, std::nullopt) == setup_agent::claude_code, "the only permitted agent is chosen; a forbidden one never is");
		expect(core::choose_setup_agent(refusing, setup_agent::codex) == setup_agent::claude_code, "a saved forbidden choice is not taken");
		// [[BPR-2305]]. On explicit GHES a saved Codex is taken like any other.
		const auto onGhes = core::agent_setup_rows(std::vector{ claude, codex }, profiles, ghes(), codex_protocol_choice::app_server);
		expect(core::choose_setup_agent(onGhes, setup_agent::codex) == setup_agent::codex, "a saved Codex choice is taken on explicit GHES");

		// [[BPR-2426]]. Antigravity CLI is looked for after them.
		expect(core::searched_setup_agents(profiles, github_com(), codex_protocol_choice::app_server) == std::vector{ setup_agent::claude_code, setup_agent::codex, setup_agent::antigravity_cli },
			   "github.com looks for Claude, Codex and Antigravity");
		expect(core::searched_setup_agents(profiles, ghes(), codex_protocol_choice::app_server) == std::vector{ setup_agent::claude_code, setup_agent::codex, setup_agent::antigravity_cli },
			   "explicit GHES looks for all three too");
		expect(core::searched_setup_agents(profiles, without_codex(), codex_protocol_choice::app_server) == std::vector{ setup_agent::claude_code },
			   "a host looks only for what it permits");
	}

	void test_checks_and_steps()
	{
		auto signedIn = core::apply_status_check({ .Status = core::agent_status::signed_in, .Version = "2.1.296" });
		expect(signedIn.State == setup_check_state::passed && signedIn.Version == "2.1.296" && !signedIn.Failure, "signed in passes with its version");
		expect(core::apply_status_check({ .Status = core::agent_status::signed_in, .Version = std::string(core::maximum_agent_version_bytes + 1U, '1') }).Version.empty(),
			   "an over-long version is not kept");
		expect(core::apply_status_check({ .Status = core::agent_status::not_signed_in }).Failure == agent_setup_failure::not_signed_in, "not signed in is its own failure");
		expect(core::apply_status_check({ .Status = core::agent_status::unreadable }).Failure == agent_setup_failure::status_unreadable,
			   "an unreadable answer is not taken as signed in");
		auto failureNames = std::set<std::string_view>{ };
		for (const auto failure :
			 { agent_setup_failure::agent_not_found, agent_setup_failure::program_refused, agent_setup_failure::no_program_chosen, agent_setup_failure::not_signed_in,
			   agent_setup_failure::failed_to_start, agent_setup_failure::status_unreadable, agent_setup_failure::timed_out, agent_setup_failure::workspace_unavailable,
			   agent_setup_failure::settings_unreadable, agent_setup_failure::instructions_dropped, agent_setup_failure::instructions_not_followed, agent_setup_failure::output_unreadable,
			   agent_setup_failure::working_directory_mismatch }) {
			failureNames.insert(core::stable_name(failure));
			expect(core::fail_check(failure).State == setup_check_state::failed && core::fail_check(failure).Failure == failure, "a failure is kept with its reason");
		}
		expect(failureNames.size() == 13U, "each failure has its own stable name");

		const auto profiles = core::built_in_agent_profiles();
		auto       state    = core::agent_setup_state{ };
		expect(core::current_setup_step(state) == setup_step::agent, "nothing chosen: the Agent step");
		state.Rows   = core::agent_setup_rows(std::vector{ agent_detection{ .Agent = setup_agent::claude_code, .Path = "/opt/homebrew/bin/claude" } }, profiles,
											  github_com(), codex_protocol_choice::app_server);
		state.Chosen = setup_agent::codex;
		expect(core::current_setup_step(state) == setup_step::agent, "a chosen agent with no row is not a choice");
		state.Chosen = core::choose_setup_agent(state.Rows, std::nullopt);
		expect(core::current_setup_step(state) == setup_step::repository, "an agent chosen: the Repository step");
		state.RepositoryChosen = true;
		expect(core::current_setup_step(state) == setup_step::check, "a repository chosen: Check it works");
		state.AgentCheck = signedIn;
		expect(core::current_setup_step(state) == setup_step::check, "one passed row is not a passed check");
		state.WorkspaceCheck = core::fail_check(agent_setup_failure::workspace_unavailable);
		expect(core::current_setup_step(state) == setup_step::check, "a failed row keeps the check open");
		state.WorkspaceCheck = { .State = setup_check_state::passed };
		expect(core::current_setup_step(state) == setup_step::ready, "both rows passed: Ready");
		state.Rows = core::agent_setup_rows(std::vector{ agent_detection{ .Agent = setup_agent::claude_code, .Path = "/opt/homebrew/bin/claude" } }, profiles, ghes(),
											codex_protocol_choice::app_server);
		expect(core::current_setup_step(state) == setup_step::ready, "a permitted agent stays ready on GHES");
	}
	/// [[BPR-1859]]. Settings' Check agent: offered, running, or why not.
	void test_check_offer()
	{
		using core::agent_check_offer;
		auto facts = core::agent_check_facts{ .AgentsAdded = true, .Detected = true, .Chosen = true, .SavedChoice = true };
		expect(core::decide_agent_check(facts) == core::agent_check_decision{ .Offer = agent_check_offer::available, .ChecksWorkspace = false },
			   "a chosen agent with no review open: the agent row alone");
		facts.ReviewOpen = true;
		expect(core::decide_agent_check(facts) == core::agent_check_decision{ .Offer = agent_check_offer::available, .ChecksWorkspace = true }, "with a review open the workspace is made too, as in the setup");
		facts.AgentChecking = true;
		expect(core::decide_agent_check(facts) == core::agent_check_decision{ .Offer = agent_check_offer::running }, "a running agent check is not started again");
		facts.AgentChecking     = false;
		facts.WorkspaceChecking = true;
		expect(core::decide_agent_check(facts).Offer == agent_check_offer::running, "nor while the workspace row runs");
		facts.WorkspaceChecking = false;
		facts.AgentsAdded       = false;
		expect(core::decide_agent_check(facts) == core::agent_check_decision{ .Offer = agent_check_offer::no_agent }, "no agent added: nothing to check");
		facts.AgentsAdded = true;
		facts.Chosen      = false;
		facts.SavedChoice = false;
		expect(core::decide_agent_check(facts).Offer == agent_check_offer::not_chosen, "several found, none picked: choose first");
		facts.SavedChoice    = true;
		facts.SavedForbidden = true;
		expect(core::decide_agent_check(facts).Offer == agent_check_offer::forbidden, "the saved agent forbidden by the open review's host");
		facts.SavedForbidden = false;
		expect(core::decide_agent_check(facts) == core::agent_check_decision{ .Offer = agent_check_offer::available, .ChecksWorkspace = true },
			   "a saved agent no longer found is checked, so the check says so");
		facts.Detected    = false;
		facts.SavedChoice = false;
		expect(core::decide_agent_check(facts).Offer == agent_check_offer::available, "not looked for yet: the host looks first");
		auto names = std::set<std::string_view>{ };
		for (const auto offer : { agent_check_offer::available, agent_check_offer::running, agent_check_offer::no_agent, agent_check_offer::not_chosen, agent_check_offer::forbidden }) {
			names.insert(core::stable_name(offer));
		}
		expect(names.size() == 5U, "each offer has its own stable name");
	}
}

auto main() -> int
{
	test_names_and_profiles();
	test_rows();
	test_choice();
	test_checks_and_steps();
	test_check_offer();
	std::cout << "agent-setup-tests:pass\n";
	return EXIT_SUCCESS;
}
